// Windows backend: Win32 window + DirectX 11 + ImGui, WIC for PNGs, winmm/mci
// for the mp3 background music. This is the only translation unit that may
// include <windows.h>; everything else goes through plf::.
#include "platform.h"

#if defined(_WIN32)

#include <windows.h>
#include <mmsystem.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <wincodec.h>
#include <shellapi.h>
#include <io.h>
#include <direct.h>
// WASAPI session control, used for the BGM volume slider. initguid.h first so the
// IID_* / CLSID_* constants below are emitted in this translation unit rather than
// left for a uuid library the MinGW and MSVC link lines spell differently.
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <filesystem>
#include <cstdio>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include "i18n.h"

extern ImFont* g_error_font;

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "Gdi32.lib")
#pragma comment(lib, "dwmapi.lib")

#pragma GCC diagnostic ignored "-Wdeprecated"

// imgui_impl_win32.h keeps this behind `#if 0` on purpose; the app declares it
// at global scope so it matches the definition in imgui_impl_win32.cpp.
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {
	struct PlfWin {
		ID3D11Device*           device = nullptr;
		ID3D11DeviceContext*    context = nullptr;
		IDXGISwapChain*         swapchain = nullptr;
		ID3D11RenderTargetView* rt_view = nullptr;
		HWND                    hwnd = nullptr;
		UINT                    resize_w = 0, resize_h = 0;
		bool                    running = false;
		bool                    active = false;
		bool                    want_quit = false;
		ImFont*                 font_small = nullptr;
		float                   scale = 1.0f;
		plf::ExitHook           exit_hook = nullptr;
		std::vector<std::wstring> owned_textures;   // alias keys for release
	};
	PlfWin g_w;

	std::wstring utf8_to_w(const std::string& s) {
		if (s.empty()) return std::wstring();
		int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
		std::wstring w(n, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
		return w;
	}
	std::string w_to_utf8(const wchar_t* w) {
		int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
		if (n <= 0) return std::string();
		std::string s(n - 1, '\0');
		WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
		return s;
	}

	BOOL WINAPI ConsoleCtrlHandler(DWORD type) {
		switch (type) {
			case CTRL_C_EVENT:
			case CTRL_BREAK_EVENT:
			case CTRL_CLOSE_EVENT:
			case CTRL_LOGOFF_EVENT:
			case CTRL_SHUTDOWN_EVENT:
				if (g_w.exit_hook) g_w.exit_hook();
				return TRUE;
		}
		return FALSE;
	}

	void CreateRenderTarget() {
		ID3D11Texture2D* back = nullptr;
		g_w.swapchain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back);
		if (back) {
			g_w.device->CreateRenderTargetView(back, nullptr, &g_w.rt_view);
			back->Release();
		}
	}
	void CleanupRenderTarget() {
		if (g_w.rt_view) { g_w.rt_view->Release(); g_w.rt_view = nullptr; }
	}

	bool CreateDeviceD3D(HWND hWnd) {
		DXGI_SWAP_CHAIN_DESC sd;
		ZeroMemory(&sd, sizeof(sd));
		sd.BufferCount = 2;
		sd.BufferDesc.Width = 0;
		sd.BufferDesc.Height = 0;
		sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		sd.BufferDesc.RefreshRate.Numerator = 60;
		sd.BufferDesc.RefreshRate.Denominator = 1;
		sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
		sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		sd.OutputWindow = hWnd;
		sd.SampleDesc.Count = 1;
		sd.SampleDesc.Quality = 0;
		sd.Windowed = TRUE;
		sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

		UINT create_flags = 0;
		D3D_FEATURE_LEVEL feature_level;
		const D3D_FEATURE_LEVEL levels[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
		HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
			create_flags, levels, 2, D3D11_SDK_VERSION, &sd, &g_w.swapchain,
			&g_w.device, &feature_level, &g_w.context);
		if (FAILED(hr)) {
			hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_REFERENCE, nullptr,
				create_flags, levels, 2, D3D11_SDK_VERSION, &sd, &g_w.swapchain,
				&g_w.device, &feature_level, &g_w.context);
		}
		if (FAILED(hr)) return false;
		CreateRenderTarget();
		return true;
	}

	void CleanupDeviceD3D() {
		CleanupRenderTarget();
		if (g_w.swapchain) { g_w.swapchain->Release(); g_w.swapchain = nullptr; }
		if (g_w.context) { g_w.context->Release(); g_w.context = nullptr; }
		if (g_w.device) { g_w.device->Release(); g_w.device = nullptr; }
	}

	// Decode any WIC-readable image (png/jpg) into a shader resource view.
	ID3D11ShaderResourceView* DecodeWithWIC(const wchar_t* path, unsigned& out_w, unsigned& out_h) {
		out_w = out_h = 0;
		if (!g_w.device) return nullptr;
		CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		IWICImagingFactory* factory = nullptr;
		if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
		                           IID_PPV_ARGS(&factory)))) return nullptr;

		IWICBitmapDecoder*      decoder  = nullptr;
		IWICBitmapFrameDecode*  frame    = nullptr;
		IWICFormatConverter*    converter = nullptr;
		ID3D11ShaderResourceView* srv    = nullptr;

		if (SUCCEEDED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
		                 WICDecodeMetadataCacheOnLoad, &decoder)) &&
		    SUCCEEDED(decoder->GetFrame(0, &frame)) &&
		    SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
		    SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
		                    WICBitmapDitherTypeNone, nullptr, 0.0,
		                    WICBitmapPaletteTypeCustom))) {
			UINT w = 0, h = 0;
			converter->GetSize(&w, &h);
			std::vector<BYTE> pixels((size_t)w * h * 4);
			if (SUCCEEDED(converter->CopyPixels(nullptr, w * 4,
			           (UINT)pixels.size(), pixels.data()))) {
				D3D11_TEXTURE2D_DESC desc = {};
				desc.Width = w;
				desc.Height = h;
				desc.MipLevels = 1;
				desc.ArraySize = 1;
				desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
				desc.SampleDesc.Count = 1;
				desc.Usage = D3D11_USAGE_DEFAULT;
				desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

				D3D11_SUBRESOURCE_DATA sub = {};
				sub.pSysMem = pixels.data();
				sub.SysMemPitch = w * 4;

				ID3D11Texture2D* tex = nullptr;
				if (SUCCEEDED(g_w.device->CreateTexture2D(&desc, &sub, &tex))) {
					D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
					srv_desc.Format = desc.Format;
					srv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
					srv_desc.Texture2D.MipLevels = 1;
					if (SUCCEEDED(g_w.device->CreateShaderResourceView(tex, &srv_desc, &srv))) {
						out_w = w;
						out_h = h;
					}
					tex->Release();
				}
			}
		}
		if (converter) converter->Release();
		if (frame) frame->Release();
		if (decoder) decoder->Release();
		factory->Release();
		return srv;
	}

	// Fonts: the shipped consola.ttf has no CJK glyphs, so zh/ja load a system
	// face. Candidates are tried in order until one loads.
	void load_fonts(ImGuiIO& io, float scale) {
		// tech_document.txt (12/5) item 14: one size for everything but Chinese, and larger than the
		// (12/1-12/4) item 93 pair was -- the cards were never short of room, the text was short of size.
		// tech_document.txt (12/20) item 67: Japanese joins Chinese at 19, which is what the Android and
		// SDL2 backends already do.
		const float base = (g_lang == Lang::Chinese || g_lang == Lang::Japanese ? 19.0f : 17.0f) * scale;
		static const char* latin[] = { "consola.ttf", "C:\\Windows\\Fonts\\consola.ttf",
		                               "C:\\Windows\\Fonts\\segoeui.ttf", nullptr };
		static const char* zh[]    = { "C:\\Windows\\Fonts\\msyh.ttc",
		                               "C:\\Windows\\Fonts\\simhei.ttf",
		                               "C:\\Windows\\Fonts\\simsun.ttc", nullptr };
		static const char* ja[]    = { "C:\\Windows\\Fonts\\meiryo.ttc",
		                               "C:\\Windows\\Fonts\\YuGothR.ttc",
		                               "C:\\Windows\\Fonts\\msgothic.ttc",
		                               "C:\\Windows\\Fonts\\msyh.ttc", nullptr };

		auto add = [&](const char** list, float size, const ImWchar* ranges, ImFont** out) {
			for (int i = 0; list[i] && !*out; i++) {
				if (!std::filesystem::exists(list[i])) continue;
				ImFontConfig cfg; cfg.SizePixels = size;
				*out = io.Fonts->AddFontFromFileTTF(list[i], size, &cfg, ranges);
			}
		};

		ImFont* main_font = nullptr;
		if (g_lang == Lang::Chinese)
			add(zh, base, io.Fonts->GetGlyphRangesChineseFull(), &main_font);
		else if (g_lang == Lang::Japanese)
			add(ja, base, io.Fonts->GetGlyphRangesJapanese(), &main_font);
		if (!main_font) add(latin, base, nullptr, &main_font);
		if (!main_font) add(zh, base, nullptr, &main_font);
		io.FontDefault = main_font;

		g_error_font = nullptr;
		static const char* error_fonts[] = { "consola.ttf", "C:\\Windows\\Fonts\\consola.ttf", nullptr };
		for(int i = 0; error_fonts[i] && !g_error_font; ++i) {
			if(!std::filesystem::exists(error_fonts[i])) continue;
			ImFontConfig cfg; cfg.SizePixels = base;
			g_error_font = io.Fonts->AddFontFromFileTTF(error_fonts[i], base, &cfg);
		}
		if(!g_error_font) g_error_font = main_font;

		// The picker names every language in its own script, so even in a Latin
		// mode the atlas needs those few CJK codepoints; merging them in costs
		// seven glyphs instead of the whole Chinese range.
		if (main_font && g_lang != Lang::Chinese && g_lang != Lang::Japanese) {
			static const ImWchar picker_glyphs[] = { 0x7B80, 0x4F53, 0x4E2D, 0x6587,
			                                         0x65E5, 0x672C, 0x8A9E, 0 };
			ImFont* merged = nullptr;
			const char* const* faces[] = { zh, ja, nullptr };
			for (int f = 0; faces[f] && !merged; f++)
				for (int i = 0; faces[f][i] && !merged; i++) {
					if (!std::filesystem::exists(faces[f][i])) continue;
					ImFontConfig cfg;
					cfg.SizePixels = base;
					cfg.MergeMode = true;
					cfg.DstFont = main_font;
					merged = io.Fonts->AddFontFromFileTTF(faces[f][i], base, &cfg, picker_glyphs);
				}
		}

		g_w.font_small = nullptr;
		if (g_lang == Lang::Chinese) add(zh, 11.0f * scale, io.Fonts->GetGlyphRangesChineseFull(), &g_w.font_small);
		else if (g_lang == Lang::Japanese) add(ja, 10.0f * scale, io.Fonts->GetGlyphRangesJapanese(), &g_w.font_small);
		if (!g_w.font_small) add(latin, 10.0f * scale, nullptr, &g_w.font_small);
	}

	LRESULT CALLBACK WndProcImpl(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
		if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
		switch (msg) {
			case WM_SIZE:
				if (g_w.device && wParam != SIZE_MINIMIZED) {
					CleanupRenderTarget();
					g_w.swapchain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam),
					                             DXGI_FORMAT_UNKNOWN, 0);
					CreateRenderTarget();
				}
				return 0;
			case WM_SYSCOMMAND:
				if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
				break;
			case WM_CLOSE:
				if (g_w.exit_hook) g_w.exit_hook();
				break;
			case WM_DESTROY:
				g_w.want_quit = true;
				::PostQuitMessage(0);
				return 0;
			case WM_PAINT: {
				PAINTSTRUCT ps;
				HDC hdc = BeginPaint(hWnd, &ps);
				(void)hdc;
				EndPaint(hWnd, &ps);
				return 0;
			}
		}
		return ::DefWindowProcW(hWnd, msg, wParam, lParam);
	}
}

namespace plf {

// Alienation...
bool gui_available() { return true; }
bool gui_running() { return g_w.running; }
void request_exit() { g_w.want_quit = true; }
void register_exit_hook(ExitHook h) {
	g_w.exit_hook = h;
	SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);
}

bool gui_init(int width, int height, const char* title) {
	CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

	// tech_document.txt (12/7) item 86: icon.ico is compiled into the .exe, and the same
	// image becomes the title-bar and taskbar icon.  A build without the resource keeps
	// the stock Windows icon rather than failing to register the class.
	HICON hico = (HICON)::LoadImageW(GetModuleHandle(nullptr), MAKEINTRESOURCEW(1),
	                                 IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
	// IDI_APPLICATION is the ANSI spelling (a char*); the W call needs the wide one, which is
	// the same pointer under a different type.
	if(!hico) hico = ::LoadIconW(nullptr, reinterpret_cast<LPCWSTR>(IDI_APPLICATION));
	WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProcImpl, 0L, 0L,
	                   GetModuleHandle(nullptr), hico, nullptr, nullptr, nullptr,
	                   L"ProjectSimulation", hico };
	::RegisterClassExW(&wc);

	std::wstring wtitle = utf8_to_w(title);
	g_w.hwnd = ::CreateWindowW(wc.lpszClassName, wtitle.c_str(), WS_OVERLAPPEDWINDOW,
	                           100, 100, width, height, nullptr, nullptr, wc.hInstance, nullptr);
	if (!g_w.hwnd) return false;
	if (!CreateDeviceD3D(g_w.hwnd)) {
		CleanupDeviceD3D();
		::UnregisterClassW(wc.lpszClassName, wc.hInstance);
		::DestroyWindow(g_w.hwnd);
		g_w.hwnd = nullptr;
		return false;
	}
	// Dark title bar + no white flash on resize.
	BOOL dark = TRUE;
	DwmSetWindowAttribute(g_w.hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
	::ShowWindow(g_w.hwnd, SW_SHOWDEFAULT);
	::UpdateWindow(g_w.hwnd);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::StyleColorsDark();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = "imgui.ini";
	if (GetSystemMetrics(SM_CXSCREEN) < 1400 || GetSystemMetrics(SM_CYSCREEN) < 800)
		g_w.scale = 1.0f;
	load_fonts(io, g_w.scale);

	ImGui_ImplWin32_Init(g_w.hwnd);
	ImGui_ImplDX11_Init(g_w.device, g_w.context);
	g_w.running = true;
	g_w.active = true;
	return true;
}

void gui_shutdown() {
	if (!g_w.active) return;
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	CleanupDeviceD3D();
	g_w.active = false;
	g_w.running = false;
	if (g_w.hwnd) { DestroyWindow(g_w.hwnd); g_w.hwnd = nullptr; }
	SetConsoleCtrlHandler(ConsoleCtrlHandler, FALSE);
	CoUninitialize();
}

bool pump_events() {
	MSG msg;
	while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
		::TranslateMessage(&msg);
		::DispatchMessage(&msg);
		if (msg.message == WM_QUIT) g_w.want_quit = true;
	}
	if (g_w.want_quit) { g_w.running = false; return false; }
	return g_w.running;
}

void gui_new_frame() {
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
}

void gui_present(float r, float g, float b, float a) {
	ImGui::Render();
	theme_text_fade();
	const float clear[4] = { r, g, b, a };
	g_w.context->OMSetRenderTargets(1, &g_w.rt_view, nullptr);
	g_w.context->ClearRenderTargetView(g_w.rt_view, clear);
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
	g_w.swapchain->Present(1, 0);          // vsync: replaces the old Sleep(20)
}

void gui_size(float* w, float* h) {
	RECT rc{};
	if (g_w.hwnd && GetClientRect(g_w.hwnd, &rc)) {
		if (w) *w = (float)(rc.right - rc.left);
		if (h) *h = (float)(rc.bottom - rc.top);
	} else { if (w) *w = 0; if (h) *h = 0; }
}

float ui_scale() { return g_w.scale; }
bool  touch_ui() { return false; }

ImTextureID load_texture(const std::string& path) {
	std::wstring w = utf8_to_w(asset_path(path));
	unsigned tw = 0, th = 0;
	ID3D11ShaderResourceView* srv = DecodeWithWIC(w.c_str(), tw, th);
	return reinterpret_cast<ImTextureID>(srv);
}
void release_texture(ImTextureID tex) {
	auto* srv = reinterpret_cast<ID3D11ShaderResourceView*>(tex);
	if (srv) srv->Release();
}
ImFont* font_small() { return g_w.font_small; }

bool splash_draw(ImTextureID*, double*) { return false; }

long double now_ms() {
	// GetTickCount64 is missing from this MinGW's headers; QPC never rolls over.
	static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return (long double)t.QuadPart * 1000.0L / (long double)freq.QuadPart;
}
void sleep_ms(int ms) { Sleep((DWORD)ms); }

bool key_down(int code) {
	// WantTextInput, not WantCaptureKeyboard: keyboard navigation keeps the latter
	// true, and that used to mute every hotkey the game reads through here.
	if (ImGui::GetCurrentContext() && ImGui::GetIO().WantTextInput) return false;
	HWND fg = GetForegroundWindow();
	if (!fg) return false;
	DWORD pid = 0;
	GetWindowThreadProcessId(fg, &pid);
	if (pid != GetCurrentProcessId()) return false;
	return (GetAsyncKeyState(code) & 0x8000) != 0;
}

bool caps_lock_on() { return (GetKeyState(VK_CAPITAL) & 0x0001) != 0; }

bool flush_file(FILE* f) {
	if (!f) return false;
	if (fflush(f) != 0) return false;
	return _commit(_fileno(f)) == 0;
}

// The mpegvideo MCI driver answers error 259 for "set <alias> volume to N", so the
// slider has to attenuate this process's own WASAPI render session instead - per-stream,
// never the user's master volume. MinGW's audioclient.h spells the slots
// SetMasterVolume/GetMasterVolume; they sit at the documented SetVolume/GetVolume
// offsets, so the call lands on the right method either way.
static bool _bgm_set_session_volume(float level) {
	if (level < 0.0f) level = 0.0f;
	if (level > 1.0f) level = 1.0f;
	HRESULT ci = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if (FAILED(ci) && ci != RPC_E_CHANGED_MODE) return false;
	IMMDeviceEnumerator* en = nullptr;
	if (FAILED(CoCreateInstance(CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL,
	                           IID_IMMDeviceEnumerator, (void**)&en))) return false;
	IMMDevice* dev = nullptr;
	if (FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev))) { en->Release(); return false; }
	IAudioSessionManager2* mgr = nullptr;
	if (FAILED(dev->Activate(IID_IAudioSessionManager2, CLSCTX_ALL, nullptr, (void**)&mgr))) {
		dev->Release(); en->Release(); return false;
	}
	IAudioSessionEnumerator* se = nullptr;
	if (FAILED(mgr->GetSessionEnumerator(&se))) {
		mgr->Release(); dev->Release(); en->Release(); return false;
	}
	bool found = false;
	int count = 0;
	se->GetCount(&count);
	for (int i = 0; i < count; i++) {
		IAudioSessionControl* ctrl = nullptr;
		if (FAILED(se->GetSession(i, &ctrl))) continue;
		IAudioSessionControl2* c2 = nullptr;
		DWORD pid = 0;
		if (SUCCEEDED(ctrl->QueryInterface(IID_IAudioSessionControl2, (void**)&c2))) {
			c2->GetProcessId(&pid);
			c2->Release();
		}
		ISimpleAudioVolume* sav = nullptr;
		if (SUCCEEDED(ctrl->QueryInterface(IID_ISimpleAudioVolume, (void**)&sav))) {
			if (pid == GetCurrentProcessId()) {
				sav->SetMasterVolume(level, nullptr);
				found = true;
			}
			sav->Release();
		}
		ctrl->Release();
	}
	se->Release(); mgr->Release(); dev->Release(); en->Release();
	return found;
}

static int _bgm_clamp(int volume) { return volume < 0 ? 0 : (volume > 100 ? 100 : volume); }
static int g_bgm_volume = 100;

void bgm_play(const std::string& file, int volume) {
	g_bgm_volume = _bgm_clamp(volume);
	std::wstring path = utf8_to_w(asset_path(file));
	mciSendStringW(L"close bgm", nullptr, 0, nullptr);
	std::wstring open_cmd = L"open \"" + path + L"\" type mpegvideo alias bgm";
	if (mciSendStringW(open_cmd.c_str(), nullptr, 0, nullptr) != 0) return;
	mciSendStringW(L"play bgm repeat", nullptr, 0, nullptr);
	// The render session only exists once the stream has started.
	for (int attempt = 0; attempt < 5 && !_bgm_set_session_volume(g_bgm_volume / 100.0f); attempt++)
		Sleep(100);
}
void bgm_stop() { mciSendStringW(L"close bgm", nullptr, 0, nullptr); }
void bgm_set_volume(int volume) {
	g_bgm_volume = _bgm_clamp(volume);
	_bgm_set_session_volume(g_bgm_volume / 100.0f);
}

// tech_document.txt (12/13) item 20: the same walk as the setter, but it reads each of this
// process's sessions first and only writes the ones that disagree. A device switch is the case
// that matters: the stream is re-routed to the
// new default endpoint, its session is created wide open, and the game -- which never learned the
// endpoint moved -- goes on believing the level it set is still in force. Reading the figure back
// instead of listening for the switch means every other way a session can be rebuilt is covered too.
static void _bgm_reconcile_once() {
	const float want = _bgm_clamp(g_bgm_volume) / 100.0f;
	// Unlike the setter this runs on a timer, so COM is opened once for the process rather
	// than counted up on every walk. RPC_E_CHANGED_MODE also means the apartment is already
	// live, in a mode that is not ours to close.
	static bool com_open = false;
	if(!com_open) {
		HRESULT ci = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		if(FAILED(ci) && ci != RPC_E_CHANGED_MODE) return;
		com_open = true;
	}
	IMMDeviceEnumerator* en = nullptr;
	if (FAILED(CoCreateInstance(CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL,
	                           IID_IMMDeviceEnumerator, (void**)&en))) return;
	IMMDevice* dev = nullptr;
	if (FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev))) { en->Release(); return; }
	IAudioSessionManager2* mgr = nullptr;
	if (FAILED(dev->Activate(IID_IAudioSessionManager2, CLSCTX_ALL, nullptr, (void**)&mgr))) {
		dev->Release(); en->Release(); return;
	}
	IAudioSessionEnumerator* se = nullptr;
	if (FAILED(mgr->GetSessionEnumerator(&se))) {
		mgr->Release(); dev->Release(); en->Release(); return;
	}
	int count = 0;
	se->GetCount(&count);
	for (int i = 0; i < count; i++) {
		IAudioSessionControl* ctrl = nullptr;
		if (FAILED(se->GetSession(i, &ctrl))) continue;
		DWORD pid = 0;
		IAudioSessionControl2* c2 = nullptr;
		if (SUCCEEDED(ctrl->QueryInterface(IID_IAudioSessionControl2, (void**)&c2))) {
			c2->GetProcessId(&pid);
			c2->Release();
		}
		ISimpleAudioVolume* sav = nullptr;
		if (SUCCEEDED(ctrl->QueryInterface(IID_ISimpleAudioVolume, (void**)&sav))) {
			float got = 1.0f;
			if (pid == GetCurrentProcessId() && SUCCEEDED(sav->GetMasterVolume(&got))
			    && (got < want - 0.004f || got > want + 0.004f))
				sav->SetMasterVolume(want, nullptr);
			sav->Release();
		}
		ctrl->Release();
	}
	se->Release(); mgr->Release(); dev->Release(); en->Release();
}

void bgm_reconcile_volume() {
	static long double last = 0;
	const long double now = now_ms();
	if (last != 0 && now - last < 250.0L) return;
	last = now;
	_bgm_reconcile_once();
}

std::string data_path(const std::string& name) { return name; }

std::string user_save_dir() {
	// Wide API + wide path: a user profile name may not be ANSI-representable.
	wchar_t buf[MAX_PATH * 2] = L"";
	DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
	if (n == 0 || n >= sizeof(buf) / sizeof(buf[0]))
		n = GetEnvironmentVariableW(L"APPDATA", buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
	std::wstring base = (n > 0 && n < sizeof(buf) / sizeof(buf[0])) ? std::wstring(buf, n) : std::wstring(L".");
	std::filesystem::path dir = std::filesystem::path(base) / L"Project Simulation";
	std::error_code ec;
	std::filesystem::create_directories(dir, ec);   // ec: read-only profile -> keep the path, fopen fails later
	std::wstring out = dir.wstring();
	if (!out.empty() && out.back() != L'/' && out.back() != L'\\') out += L'\\';
	return w_to_utf8(out.c_str());
}
std::string asset_path(const std::string& name) {
	// Next to the executable beats the cwd, so double-clicking the .exe works.
	wchar_t mod[MAX_PATH] = L"";
	GetModuleFileNameW(nullptr, mod, MAX_PATH);
	std::string full = w_to_utf8(mod);
	size_t slash = full.find_last_of("/\\");
	if (slash == std::string::npos) return name;
	return full.substr(0, slash + 1) + name;
}

bool clipboard_set(const std::string& text) {
	if (!OpenClipboard(g_w.hwnd)) return false;
	if (!EmptyClipboard()) { CloseClipboard(); return false; }
	HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
	if (!h) { CloseClipboard(); return false; }
	memcpy(GlobalLock(h), text.c_str(), text.size() + 1);
	GlobalUnlock(h);
	if (!SetClipboardData(CF_TEXT, h)) { GlobalFree(h); CloseClipboard(); return false; }
	CloseClipboard();
	return true;
}
std::string clipboard_get() {
	if (!IsClipboardFormatAvailable(CF_TEXT) || !OpenClipboard(g_w.hwnd)) return std::string();
	std::string out;
	HANDLE h = GetClipboardData(CF_TEXT);
	if (h) {
		char* p = (char*)GlobalLock(h);
		if (p) { out = p; GlobalUnlock(h); }
	}
	CloseClipboard();
	return out;
}

void fonts_rebuild() {
	ImGuiIO& io = ImGui::GetIO();
	// Clear() and not ClearTexData(): the vendored imgui_impl renderers set
	// RendererHasTextures, and a dynamic atlas asserts on a bare ClearTexData().
	io.Fonts->Clear();
	load_fonts(io, g_w.scale);
	io.Fonts->Build();
}

} // namespace plf

#endif // _WIN32
