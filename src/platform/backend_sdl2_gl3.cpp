// SDL2 + ImGui OpenGL3 backend: shared by Linux desktop and Android.
// Compiled only when PLF_SDL2 is defined by the build system.
//   Linux:   SDL2 + desktop GL  (needs backends/imgui_impl_sdl2.cpp, imgui_impl_opengl3.cpp)
//   Android: SDL2 for Android + GLES 3.0, entry point android_main below.
#include "platform.h"

#if defined(PLF_SDL2)

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include "imgui.h"

extern ImFont* g_error_font;
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
// The framebuffer clear in gui_present() is the only direct GL call in this
// backend, and GL 1.1/GLES 3.0 export glClear and glClearColor as ordinary
// entry points, so no loader header is pulled in.
#ifdef __ANDROID__
	#include <GLES3/gl3.h>
#else
	#include <GL/gl.h>
#endif

#include <atomic>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
#ifndef _WIN32
	#include <unistd.h>
#endif

#ifdef __ANDROID__
	#include <android/native_activity.h>
	#include <android/asset_manager.h>
	#include <android/log.h>
	#define PLF_LOG(...) __android_log_print(ANDROID_LOG_INFO, "ProjectSimulation", __VA_ARGS__)
	// main.cpp is compiled into the same .so and keeps a normal main(), which
	// SDL_main() below forwards to.
	extern int main(int argc, char** argv);
#else
	#define PLF_LOG(...) ((void)0)
#endif

#include "i18n.h"

namespace {
	struct PlfSdl {
		SDL_Window*     window = nullptr;
		SDL_GLContext   gl_ctx = nullptr;
		bool            running = false;
		bool            want_quit = false;
		float           scale = 1.0f;
		bool            touch = false;
		int             fb_w = 0, fb_h = 0;
		ImFont*         font_small = nullptr;
		ImFont*         font_main = nullptr;
		std::vector<unsigned char> font_file;   // android: assets are not paths
		plf::ExitHook   exit_hook = nullptr;
	};
	PlfSdl g_sdl;

	// Keyboard: the game asks with the Windows VK_* numbers it was written against.
	int vk_to_scancode(int code) {
		static int map[256];
		static bool built = false;
		if (!built) {
			for (int i = 0; i < 256; i++) map[i] = -1;
			map[K_BACK] = SDL_SCANCODE_BACKSPACE;
			map[K_TAB] = SDL_SCANCODE_TAB;
			map[K_RETURN] = SDL_SCANCODE_RETURN;
			map[K_SHIFT] = SDL_SCANCODE_LSHIFT;
			map[K_CONTROL] = SDL_SCANCODE_LCTRL;
			map[K_MENU] = SDL_SCANCODE_LALT;
			map[K_ESCAPE] = SDL_SCANCODE_ESCAPE;
			map[K_SPACE] = SDL_SCANCODE_SPACE;
			map[K_PRIOR] = SDL_SCANCODE_PAGEUP;
			map[K_NEXT] = SDL_SCANCODE_PAGEDOWN;
			map[K_END] = SDL_SCANCODE_END;
			map[K_HOME] = SDL_SCANCODE_HOME;
			map[K_LEFT] = SDL_SCANCODE_LEFT;
			map[K_UP] = SDL_SCANCODE_UP;
			map[K_RIGHT] = SDL_SCANCODE_RIGHT;
			map[K_DOWN] = SDL_SCANCODE_DOWN;
			for (int c = K_0; c <= K_9; c++) map[c] = SDL_SCANCODE_0 + (c - K_0);
			for (int c = K_A; c <= K_Z; c++) map[c] = SDL_SCANCODE_A + (c - K_A);
			map[K_OEM_MINUS] = SDL_SCANCODE_MINUS;
			map[K_OEM_PERIOD] = SDL_SCANCODE_PERIOD;
			built = true;
		}
		int sc = (code >= 0 && code < 256) ? map[code] : -1;
		return sc;
	}

	// A font that covers the current language. consola.ttf has no CJK glyphs,
	// so zh/ja fall back to a system CJK face (Noto / WenQuanYi / Droid).
	struct FontCandidate { const char* path; };

	bool try_add_font(ImGuiIO& io, const char* path, float size, ImFont** out,
	                  ImFontConfig* cfg = nullptr) {
		ImFont* f = io.Fonts->AddFontFromFileTTF(path, size, cfg);
		if (f) { *out = f; return true; }
		return false;
	}

	void load_fonts(ImGuiIO& io) {
		// tech_document.txt (12/1-12/4) item 93: -2px for the Latin languages, CJK unchanged.
		const float base = (g_lang == Lang::Chinese || g_lang == Lang::Japanese ? 15.0f : 13.0f) * g_sdl.scale;
		const ImWchar* ranges_zh = io.Fonts->GetGlyphRangesChineseFull();
		const ImWchar* ranges_ja = io.Fonts->GetGlyphRangesJapanese();
		static const char* cjk_paths[] = {
#ifdef __ANDROID__
			"/system/fonts/NotoSansCJK-Regular.ttc",
			"/system/fonts/DroidSansFallback.ttf",
#else
			"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
			"/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
			"/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
			"/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
			"/usr/share/fonts/TTF/NotoSansCJK-Regular.ttc",
#endif
			nullptr
		};
		// Not static: asset_path() returns a temporary, and a static table would
		// keep a pointer into it after the string is destroyed.
		const std::string consola = plf::asset_path("consola.ttf");
		const char* latin_paths[] = {
			consola.c_str(), "consola.ttf",
			"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
			"/system/fonts/Roboto-Regular.ttf", nullptr
		};

		bool cjk_needed = (g_lang == Lang::Chinese || g_lang == Lang::Japanese);
		ImFont* main_font = nullptr;

		if (cjk_needed) {
			for (int i = 0; cjk_paths[i] && !main_font; i++) {
				ImFontConfig cfg; cfg.SizePixels = base;
				const ImWchar* ranges = (g_lang == Lang::Japanese) ? ranges_ja : ranges_zh;
				main_font = io.Fonts->AddFontFromFileTTF(cjk_paths[i], base, &cfg, ranges);
			}
		}
		if (!main_font) {
			for (int i = 0; latin_paths[i] && !main_font; i++)
				main_font = io.Fonts->AddFontFromFileTTF(latin_paths[i], base);
		}
		if (!main_font)
			for (int i = 0; cjk_paths[i] && !main_font; i++)
				main_font = io.Fonts->AddFontFromFileTTF(cjk_paths[i], base);
		if (!main_font) {
			PLF_LOG("no ttf font found, using ImGui default (no CJK glyphs)");
		}
		g_sdl.font_main = main_font;
		io.FontDefault = main_font;
		g_error_font = nullptr;
		if(!try_add_font(io, consola.c_str(), base, &g_error_font) &&
		   !try_add_font(io, "consola.ttf", base, &g_error_font))
			g_error_font = main_font;
		// The picker names every language in its own script, so even in a Latin
		// mode the atlas needs those few CJK codepoints; merging them in costs
		// seven glyphs instead of the whole Chinese range.
		if (main_font && !cjk_needed) {
			static const ImWchar picker_glyphs[] = { 0x7B80, 0x4F53, 0x4E2D, 0x6587,
			                                         0x65E5, 0x672C, 0x8A9E, 0 };
			ImFont* merged = nullptr;
			for (int i = 0; cjk_paths[i] && !merged; i++) {
				ImFontConfig cfg;
				cfg.SizePixels = base;
				cfg.MergeMode = true;
				cfg.DstFont = main_font;
				merged = io.Fonts->AddFontFromFileTTF(cjk_paths[i], base, &cfg, picker_glyphs);
			}
		}
		g_sdl.font_small = nullptr;
		if (main_font) {
			// The multiplier-breakdown tree pushes this font, so in zh/ja it has to
			// come from the same CJK face as the main font -- a Latin-only face turns
			// every translated line of that tab into '?'. Same order of preference as
			// the main font: CJK when the language needs it, Latin otherwise.
			const float small = 10.0f * g_sdl.scale;
			if (cjk_needed) {
				for (int i = 0; cjk_paths[i] && !g_sdl.font_small; i++) {
					ImFontConfig cfg; cfg.SizePixels = small;
					const ImWchar* ranges = (g_lang == Lang::Japanese) ? ranges_ja : ranges_zh;
					g_sdl.font_small = io.Fonts->AddFontFromFileTTF(cjk_paths[i], small, &cfg, ranges);
				}
			}
			if (!g_sdl.font_small)
				for (int i = 0; latin_paths[i] && !g_sdl.font_small; i++)
					g_sdl.font_small = io.Fonts->AddFontFromFileTTF(latin_paths[i], small);
		}
	}

	// Phones are tall; scale from the short side so a 1080x2400 portrait screen
	// gets the same logical content as a 1280x800 desktop window.
	float compute_scale(int fb_w, int fb_h) {
		if (fb_w <= 0 || fb_h <= 0) return 1.0f;
		int short_side = fb_w < fb_h ? fb_w : fb_h;
		float s = (float)short_side / 800.0f;
		if (s < 0.8f) s = 0.8f;
		if (s > 3.0f) s = 3.0f;
		return s;
	}
}

namespace plf {

bool gui_available() { return true; }
bool gui_running() { return g_sdl.running; }
void request_exit() { g_sdl.want_quit = true; }
void register_exit_hook(ExitHook h) { g_sdl.exit_hook = h; }

bool gui_init(int width, int height, const char* title) {
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0) {
		PLF_LOG("SDL_Init failed: %s", SDL_GetError());
		return false;
	}
#ifdef __ANDROID__
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#endif
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);

	Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_RESIZABLE;
	g_sdl.window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
	                                width, height, flags);
	if (!g_sdl.window) { PLF_LOG("CreateWindow: %s", SDL_GetError()); return false; }
	g_sdl.gl_ctx = SDL_GL_CreateContext(g_sdl.window);
	if (!g_sdl.gl_ctx) { PLF_LOG("GL context: %s", SDL_GetError()); return false; }
	SDL_GL_MakeCurrent(g_sdl.window, g_sdl.gl_ctx);
#ifdef __ANDROID__
	SDL_GL_SetSwapInterval(1);          // vsync replaces the desktop Sleep(20)
#else
	if (SDL_GL_SetSwapInterval(1) < 0) SDL_GL_SetSwapInterval(0);
#endif

	int fb_w = width, fb_h = height;
	SDL_GL_GetDrawableSize(g_sdl.window, &fb_w, &fb_h);
	g_sdl.fb_w = fb_w; g_sdl.fb_h = fb_h;
	g_sdl.scale = compute_scale(fb_w, fb_h);
#ifdef __ANDROID__
	g_sdl.touch = true;
#else
	g_sdl.touch = (SDL_GetNumTouchDevices() > 0);
#endif

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::StyleColorsDark();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;               // no writable cwd on Android
	load_fonts(io);

	ImGui_ImplSDL2_InitForOpenGL(g_sdl.window, g_sdl.gl_ctx);
#ifdef __ANDROID__
	ImGui_ImplOpenGL3_Init("#version 300 es");
#else
	ImGui_ImplOpenGL3_Init("#version 130");
#endif
	g_sdl.running = true;
	return true;
}

void gui_shutdown() {
	if (!g_sdl.running) return;
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplSDL2_Shutdown();
	ImGui::DestroyContext();
	if (g_sdl.gl_ctx) SDL_GL_DeleteContext(g_sdl.gl_ctx);
	if (g_sdl.window) SDL_DestroyWindow(g_sdl.window);
	g_sdl.gl_ctx = nullptr;
	g_sdl.window = nullptr;
	g_sdl.running = false;
	SDL_Quit();
}

bool pump_events() {
	SDL_Event e;
	while (SDL_PollEvent(&e)) {
		ImGui_ImplSDL2_ProcessEvent(&e);
		if (e.type == SDL_QUIT) { g_sdl.want_quit = true; return false; }
		if (e.type == SDL_WINDOWEVENT &&
		    (e.window.event == SDL_WINDOWEVENT_RESIZED || e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
			int fb_w = 0, fb_h = 0;
			SDL_GL_GetDrawableSize(g_sdl.window, &fb_w, &fb_h);
			// Orientation flip on a phone: recompute the whole UI scale.
			float s2 = compute_scale(fb_w, fb_h);
			if (s2 != g_sdl.scale) { g_sdl.scale = s2; fonts_rebuild(); }
			g_sdl.fb_w = fb_w; g_sdl.fb_h = fb_h;
		}
#ifdef __ANDROID__
		// Android lifecycle: the OS may kill us at any time, so persist now.
		if (e.type == SDL_APP_TERMINATING || e.type == SDL_APP_LOWMEMORY) {
			if (g_sdl.exit_hook) g_sdl.exit_hook();
		}
		if (e.type == SDL_APP_WILLENTERBACKGROUND && g_sdl.exit_hook) g_sdl.exit_hook();
#endif
	}
	if (g_sdl.want_quit) { g_sdl.running = false; return false; }
	return g_sdl.running;
}

void gui_new_frame() {
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplSDL2_NewFrame();
	ImGui::NewFrame();
}

void gui_present(float r, float g, float b, float a) {
	ImGui::Render();
	theme_text_fade();
	glClearColor(r, g, b, a);
	glClear(GL_COLOR_BUFFER_BIT);
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	if (g_sdl.window) SDL_GL_SwapWindow(g_sdl.window);
}

void gui_size(float* w, float* h) { if (w) *w = (float)g_sdl.fb_w; if (h) *h = (float)g_sdl.fb_h; }
float ui_scale() { return g_sdl.scale; }
bool  touch_ui() { return g_sdl.touch; }

// Textures need an image decoder that is not vendored here (stb_image); the
// splash is simply skipped on this backend rather than drawn with a wrong handle.
// main.cpp calls all three, so they have to exist even when they do nothing --
// declaring them in platform.h without a definition here is an undefined
// reference at link time on Linux, which -fsyntax-only cannot see.
ImTextureID load_texture(const std::string&) { return (ImTextureID)0; }
void        release_texture(ImTextureID) {}
bool  splash_draw(ImTextureID* tex, double* alpha) { (void)tex; (void)alpha; return false; }

ImFont* font_small() { return g_sdl.font_small; }

long double now_ms() { return (long double)SDL_GetTicks() * 1.0L; }
void sleep_ms(int ms) { SDL_Delay((Uint32)ms); }

bool key_down(int code) {
	if (ImGui::GetCurrentContext()) {
		const ImGuiIO& io = ImGui::GetIO();
		// WantTextInput only: keyboard navigation holds WantCaptureKeyboard true,
		// which used to mute every hotkey on this path too.
		if (io.MouseDown[0] || io.MouseDown[1] || io.MouseDown[2] || io.WantTextInput) return false;
	}
	// No keyboard-presence query here on purpose: SDL_HasKeyboard() is SDL 3.2
	// only, and a real libSDL2-2.0.so.0 has no such export (undefined reference
	// at link time). SDL_GetKeyboardState() below returns an all-zero array on a
	// device without a keyboard, which is the answer we wanted anyway.
	int sc = vk_to_scancode(code);
	if (sc < 0) return false;
	int nb = 0;
	const Uint8* state = SDL_GetKeyboardState(&nb);
	// LSHIFT/LSMETA count as "shift", LCTRL as "control" for the game's shortcuts.
	if (code == K_SHIFT)
		return (sc < nb && state[sc]) || (SDL_SCANCODE_RSHIFT < nb && state[SDL_SCANCODE_RSHIFT]);
	if (code == K_CONTROL)
		return (sc < nb && state[sc]) || (SDL_SCANCODE_RCTRL < nb && state[SDL_SCANCODE_RCTRL]);
	return (sc < nb) ? (state[sc] != 0) : false;
}

bool caps_lock_on() { return (SDL_GetModState() & KMOD_CAPS) != 0; }

bool flush_file(FILE* f) {
	if (!f) return false;
	if (fflush(f) != 0) return false;
#if defined(_WIN32)
	return _commit(_fileno(f)) == 0;
#else
	return fsync(fileno(f)) == 0;
#endif
}

// mp3 playback needs SDL2_mixer, which is not a dependency of this backend;
// the facade keeps the call sites platform-free, sound is a no-op here.
void bgm_play(const std::string& file, int) { PLF_LOG("bgm (not implemented): %s", file.c_str()); }
void bgm_stop() {}
void bgm_set_volume(int) {}
void bgm_reconcile_volume() {}

std::string user_save_dir() {
	char* p = SDL_GetPrefPath("project-simulation", "Project Simulation");
	std::string dir = p ? std::string(p) : std::string("./");
	if (p) SDL_free(p);
	if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') dir += "/";
	return dir;
}

std::string data_path(const std::string& name) { return user_save_dir() + name; }

std::string asset_path(const std::string& name) {
	char* base = SDL_GetBasePath();
	std::string dir = base ? std::string(base) : std::string("./");
	if (base) SDL_free(base);
	if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') dir += "/";
	return dir + name;
}

bool clipboard_set(const std::string& text) { return SDL_SetClipboardText(text.c_str()) == 0; }
std::string clipboard_get() {
	char* t = SDL_GetClipboardText();
	std::string r = t ? t : "";
	if (t) SDL_free(t);
	return r;
}

void fonts_rebuild() {
	ImGuiIO& io = ImGui::GetIO();
	// Clear() and not ClearTexData(): the vendored imgui_impl backends all set
	// RendererHasTextures, and a dynamic atlas asserts on a bare ClearTexData().
	io.Fonts->Clear();
	load_fonts(io);
	io.Fonts->Build();
}

} // namespace plf

#ifdef __ANDROID__
// libSDL2main supplies android_main() for the NativeActivity and calls
// SDL_main(); defining our own android_main here would collide with it.
// main.cpp keeps a plain main(), so bridge the two names.
extern "C" int SDL_main(int argc, char* argv[]) { return main(argc, argv); }
#endif

#endif // PLF_SDL2
