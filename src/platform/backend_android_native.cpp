// Android backend without SDL: NativeActivity (native_app_glue) + EGL + OpenGL ES 3
// + ImGui's imgui_impl_android platform backend + imgui_impl_opengl3 renderer.
//
// Compiled only when PLF_ANDROID_NATIVE is defined by the build system, which is
// what CMakeLists.txt selects for -DPLF_TARGET=ANDROID. It exists because SDL2 for
// Android is a separate download; with these files the whole APK toolchain is the
// NDK that Android Studio already installed.
//
// Thread model: main.cpp keeps its normal blocking game loop, and android_main()
// calls it on the app's main (and only GL-capable) thread once the surface exists.
// pump_events() then drains the ALooper with a zero timeout each frame.
#include "platform.h"

#if defined(PLF_ANDROID_NATIVE)

#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <android/configuration.h>
#include <android/input.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <jni.h>
#include <sys/time.h>
#include <unistd.h>
#include <android/log.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "imgui.h"

extern ImFont* g_error_font;
#include "imgui_impl_android.h"
#include "imgui_impl_opengl3.h"
#include "i18n.h"

#define PLF_LOG(...) __android_log_print(ANDROID_LOG_INFO, "ProjectSimulation", __VA_ARGS__)

namespace {

	struct PlfAnd {
		android_app* app = nullptr;

		EGLDisplay dpy = EGL_NO_DISPLAY;
		EGLContext ctx = EGL_NO_CONTEXT;
		EGLSurface surf = EGL_NO_SURFACE;

		bool  have_gui = false;      // ImGui + backends initialised
		bool  running = false;       // game loop may run
		bool  want_quit = false;
		bool  touch = true;
		int   fb_w = 0, fb_h = 0;
		float scale = 1.0f;

		ImFont* font_main = nullptr;
		ImFont* font_small = nullptr;
		// Font bytes read out of the APK assets: ImGui keeps a pointer into these.
		std::vector<unsigned char> font_bytes;

		plf::ExitHook exit_hook = nullptr;
	};
	PlfAnd g_and;

	// ---- EGL ---------------------------------------------------------------
	bool egl_create(ANativeWindow* window) {
		g_and.dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
		if (g_and.dpy == EGL_NO_DISPLAY) return false;
		EGLint maj = 0, mnr = 0;
		if (eglInitialize(g_and.dpy, &maj, &mnr) != EGL_TRUE) return false;

		const EGLint attribs[] = {
			EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
			EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,   // ES3 contexts come from the same config
			EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
			EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0,
			EGL_NONE
		};
		EGLConfig cfg = nullptr;
		EGLint n_cfg = 0;
		if (eglChooseConfig(g_and.dpy, attribs, &cfg, 1, &n_cfg) != EGL_TRUE || n_cfg == 0)
			return false;

		const EGLint ctx_attribs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
		g_and.ctx = eglCreateContext(g_and.dpy, cfg, EGL_NO_CONTEXT, ctx_attribs);
		if (g_and.ctx == EGL_NO_CONTEXT) {
			// Devices that only expose ES2: fall back so the build still runs.
			const EGLint ctx2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
			g_and.ctx = eglCreateContext(g_and.dpy, cfg, EGL_NO_CONTEXT, ctx2);
		}
		if (g_and.ctx == EGL_NO_CONTEXT) return false;

		g_and.surf = eglCreateWindowSurface(g_and.dpy, cfg, window, nullptr);
		if (g_and.surf == EGL_NO_SURFACE) return false;
		if (eglMakeCurrent(g_and.dpy, g_and.surf, g_and.surf, g_and.ctx) != EGL_TRUE)
			return false;
		eglSwapInterval(g_and.dpy, 1);
		return true;
	}

	void egl_destroy() {
		if (g_and.dpy != EGL_NO_DISPLAY) {
			eglMakeCurrent(g_and.dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
			if (g_and.surf != EGL_NO_SURFACE) eglDestroySurface(g_and.dpy, g_and.surf);
			if (g_and.ctx != EGL_NO_CONTEXT) eglDestroyContext(g_and.dpy, g_and.ctx);
			eglTerminate(g_and.dpy);
		}
		g_and.dpy = EGL_NO_DISPLAY;
		g_and.ctx = EGL_NO_CONTEXT;
		g_and.surf = EGL_NO_SURFACE;
	}

	// ---- fonts -------------------------------------------------------------
	// consola.ttf ships inside the APK, so it has to be read through the asset
	// manager; the CJK faces are system files and can be opened by path.
	bool read_asset(const char* name, std::vector<unsigned char>& out) {
		if (!g_and.app || !g_and.app->activity || !g_and.app->activity->assetManager)
			return false;
		AAsset* a = AAssetManager_open(g_and.app->activity->assetManager, name,
		                               AASSET_MODE_BUFFER);
		if (!a) return false;
		const off_t len = AAsset_getLength(a);
		if (len <= 0) { AAsset_close(a); out.clear(); return false; }
		out.resize((size_t)len);
		size_t done = 0;
		while (done < out.size()) {
			const int rd = AAsset_read(a, out.data() + done, out.size() - done);
			if (rd <= 0) break;
			done += (size_t)rd;
		}
		AAsset_close(a);
		if (done != out.size()) {
			PLF_LOG("short asset read: %s (%zu/%zu bytes)", name, done, out.size());
			out.clear();
			return false;
		}
		return true;
	}

	bool font_data_valid(const std::vector<unsigned char>& data) {
		if (data.size() < 12) return false;
		const unsigned char* p = data.data();
		if (p[0] == 0x00 && p[1] == 0x01 && p[2] == 0x00 && p[3] == 0x00) return true;
		return std::memcmp(p, "OTTO", 4) == 0 || std::memcmp(p, "true", 4) == 0 ||
		       std::memcmp(p, "typ1", 4) == 0 || std::memcmp(p, "ttcf", 4) == 0;
	}

	void load_fonts(ImGuiIO& io) {
		// tech_document.txt (12/1-12/4) item 93: -2px for the Latin languages, CJK unchanged.
		const float base = (g_lang == Lang::Chinese || g_lang == Lang::Japanese ? 15.0f : 13.0f) * g_and.scale;
		const ImWchar* ranges_zh = io.Fonts->GetGlyphRangesChineseFull();
		const ImWchar* ranges_ja = io.Fonts->GetGlyphRangesJapanese();
		static const char* cjk_paths[] = {
			"/system/fonts/NotoSansCJK-Regular.ttc",
			"/system/fonts/NotoSansCJKsc-Regular.otf",
			"/system/fonts/DroidSansFallback.ttf",
			nullptr
		};
		static const char* latin_paths[] = {
			"/system/fonts/Roboto-Regular.ttf",
			nullptr
		};

		const bool cjk_needed = (g_lang == Lang::Chinese || g_lang == Lang::Japanese);
		ImFont* main_font = nullptr;

		auto add_cjk = [&](float size, ImFont** out) {
			for (int i = 0; cjk_paths[i] && !*out; i++) {
				ImFontConfig cfg;
				cfg.SizePixels = size;
				const ImWchar* ranges = (g_lang == Lang::Japanese) ? ranges_ja : ranges_zh;
				*out = io.Fonts->AddFontFromFileTTF(cjk_paths[i], size, &cfg, ranges);
			}
		};

		// consola.ttf is Latin-only, so it must not win the race when the
		// language needs CJK: the system face (NotoSansCJK also carries Latin)
		// is tried first, exactly as the Win32 backend orders its lists.
		if (cjk_needed) add_cjk(base, &main_font);

		// The packaged face wins otherwise: it is the desktop look.
		g_and.font_bytes.clear();
		read_asset("consola.ttf", g_and.font_bytes);
		if (!font_data_valid(g_and.font_bytes)) {
			if (!g_and.font_bytes.empty()) PLF_LOG("invalid font asset: consola.ttf");
			g_and.font_bytes.clear();
		}
		if (!main_font && !g_and.font_bytes.empty()) {
			ImFontConfig cfg;
			cfg.FontDataOwnedByAtlas = false;
			main_font = io.Fonts->AddFontFromMemoryTTF(g_and.font_bytes.data(),
			                                           (int)g_and.font_bytes.size(),
			                                           base, &cfg);
		}
		if (!main_font)
			for (int i = 0; latin_paths[i] && !main_font; i++)
				main_font = io.Fonts->AddFontFromFileTTF(latin_paths[i], base);
		if (!main_font && cjk_needed)
			for (int i = 0; cjk_paths[i] && !main_font; i++)
				main_font = io.Fonts->AddFontFromFileTTF(cjk_paths[i], base);
		if (!main_font) PLF_LOG("no font found: ImGui default atlas has no CJK glyphs");

		g_and.font_main = main_font;
		io.FontDefault = main_font;
		g_error_font = nullptr;
		if(!g_and.font_bytes.empty()) {
			ImFontConfig cfg;
			cfg.FontDataOwnedByAtlas = false;
			g_error_font = io.Fonts->AddFontFromMemoryTTF(g_and.font_bytes.data(),
			                                           (int)g_and.font_bytes.size(), base, &cfg);
		}
		if(!g_error_font) g_error_font = main_font;

		// The picker names every language in its own script, so even in a Latin
		// mode the atlas needs those few CJK codepoints; merging them in costs
		// seven glyphs instead of the whole Chinese range.
		if (!cjk_needed && main_font) {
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

		g_and.font_small = nullptr;
		if (cjk_needed) add_cjk(10.0f * g_and.scale, &g_and.font_small);
		if (!g_and.font_small && !g_and.font_bytes.empty()) {
			ImFontConfig cfg;
			cfg.FontDataOwnedByAtlas = false;
			g_and.font_small = io.Fonts->AddFontFromMemoryTTF(
			    g_and.font_bytes.data(), (int)g_and.font_bytes.size(), 10.0f * g_and.scale,
			    &cfg);
		}
		if (!g_and.font_small)
			for (int i = 0; latin_paths[i] && !g_and.font_small; i++)
				g_and.font_small = io.Fonts->AddFontFromFileTTF(latin_paths[i],
				                                                10.0f * g_and.scale);
	}

	// Phones are held closer to the eye than a desktop window and are tapped with a
	// finger, so the same screen is laid out on a narrower design width (700 instead of
	// the desktop 800) and never scales below 1.0: text, buttons and cards all come out
	// of UX(), so one number makes the whole interface bigger.
	float compute_scale(int w, int h) {
		if (w <= 0 || h <= 0) return 1.0f;
		int short_side = w < h ? w : h;
		float s = (float)short_side / 700.0f;
		if (s < 1.0f) s = 1.0f;
		if (s > 3.0f) s = 3.0f;
		return s;
	}

	void refresh_size() {
		if (!g_and.app || !g_and.app->window) return;
		ANativeWindow* w = g_and.app->window;
		int nw = ANativeWindow_getWidth(w);
		int nh = ANativeWindow_getHeight(w);
		if (nw <= 0 || nh <= 0) return;
		if (nw == g_and.fb_w && nh == g_and.fb_h) return;
		g_and.fb_w = nw;
		g_and.fb_h = nh;
		float s2 = compute_scale(nw, nh);
		if (s2 != g_and.scale) {
			g_and.scale = s2;
			if (g_and.have_gui) plf::fonts_rebuild();
		}
	}

	// ---- input -------------------------------------------------------------
	// The game asks with Windows VK_* numbers; imgui_impl_android feeds ImGui
	// ADB keycodes converted to ImGuiKey_*, so translate VK -> ImGuiKey here.
	ImGuiKey vk_to_imgui_key(int code) {
		switch (code) {
		case K_BACK:    return ImGuiKey_Backspace;
		case K_TAB:     return ImGuiKey_Tab;
		case K_RETURN:  return ImGuiKey_Enter;
		case K_SHIFT:   return ImGuiKey_LeftShift;
		case K_CONTROL: return ImGuiKey_LeftCtrl;
		case K_MENU:    return ImGuiKey_LeftAlt;
		case K_ESCAPE:  return ImGuiKey_Escape;
		case K_SPACE:   return ImGuiKey_Space;
		case K_PRIOR:   return ImGuiKey_PageUp;
		case K_NEXT:    return ImGuiKey_PageDown;
		case K_END:     return ImGuiKey_End;
		case K_HOME:    return ImGuiKey_Home;
		case K_LEFT:    return ImGuiKey_LeftArrow;
		case K_UP:      return ImGuiKey_UpArrow;
		case K_RIGHT:   return ImGuiKey_RightArrow;
		case K_DOWN:    return ImGuiKey_DownArrow;
		default: break;
		}
		if (code >= K_0 && code <= K_9) return (ImGuiKey)(ImGuiKey_0 + (code - K_0));
		if (code >= K_A && code <= K_Z) return (ImGuiKey)(ImGuiKey_A + (code - K_A));
		if (code == K_OEM_MINUS) return ImGuiKey_Minus;
		if (code == K_OEM_PERIOD) return ImGuiKey_Period;
		return ImGuiKey_None;
	}

	int32_t on_input_event(struct android_app* app, AInputEvent* event) {
		(void)app;
		if (!g_and.have_gui) return 0;
		if (ImGui_ImplAndroid_HandleInputEvent(event) != 0) return 1;
		return 0;
	}

	// ---- lifecycle ---------------------------------------------------------
	void start_gui() {
		if (g_and.have_gui) return;
		ANativeWindow* win = g_and.app->window;
		if (!win) return;
		if (!egl_create(win)) { PLF_LOG("EGL setup failed: 0x%x", (int)eglGetError()); return; }

		refresh_size();

		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGui::StyleColorsDark();
		ImGuiIO& io = ImGui::GetIO();
		io.IniFilename = nullptr;             // no writable cwd on Android
		load_fonts(io);

		if (!ImGui_ImplAndroid_Init(win)) { PLF_LOG("ImGui_ImplAndroid_Init failed"); return; }
		if (!ImGui_ImplOpenGL3_Init("#version 300 es")) { PLF_LOG("GL3 backend init failed"); return; }

		g_and.have_gui = true;
		g_and.running = true;
	}

	void stop_gui() {
		if (!g_and.have_gui) return;
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplAndroid_Shutdown();
		ImGui::DestroyContext();
		g_and.have_gui = false;
		egl_destroy();
	}

	void app_cmd(struct android_app* app, int32_t cmd) {
		g_and.app = app;
		switch (cmd) {
		case APP_CMD_INIT_WINDOW:
			start_gui();
			break;
		case APP_CMD_TERM_WINDOW:
			// The surface is gone; save before tearing the renderer down.
			if (g_and.exit_hook) g_and.exit_hook();
			stop_gui();
			break;
		case APP_CMD_RESUME:
			refresh_size();
			break;
		case APP_CMD_CONFIG_CHANGED:
			refresh_size();
			break;
		case APP_CMD_WINDOW_RESIZED:
			refresh_size();
			break;
		case APP_CMD_DESTROY:
			if (g_and.exit_hook) g_and.exit_hook();
			g_and.want_quit = true;
			g_and.running = false;
			break;
		case APP_CMD_LOW_MEMORY:
			if (g_and.exit_hook) g_and.exit_hook();
			break;
		default:
			break;
		}
	}

	// Drain the ALooper. native_app_glue registers an android_poll_source for both
	// the activity callback pipe and the input queue; calling its process() is the
	// documented way to dispatch, and it is what invokes app_cmd/on_input_event.
	// ALooper_pollAll is obsoleted on Android (it can swallow wake-ups), so poll
	// once per event and let the first timeout end the loop.
	void pump_looper(int timeout_ms) {
		if (!g_and.app) return;
		for (;;) {
			int events = 0;
			void* data = nullptr;
			if (ALooper_pollOnce(timeout_ms, nullptr, &events, &data) < 0) return;
			if (data) {
				android_poll_source* src = (android_poll_source*)data;
				src->process(g_and.app, src);
			}
			if (g_and.app->destroyRequested) {
				g_and.want_quit = true;
				g_and.running = false;
				return;
			}
			timeout_ms = 0;   // the first poll may block, later ones only drain
		}
	}

} // namespace

namespace plf {

bool gui_available() { return true; }
bool gui_running() { return g_and.running && g_and.have_gui; }
void request_exit() {
	g_and.want_quit = true;
	if (g_and.app && g_and.app->activity) ANativeActivity_finish(g_and.app->activity);
}
void register_exit_hook(ExitHook h) { g_and.exit_hook = h; }

bool gui_init(int width, int height, const char* title) {
	// On Android the window is created by the system, so this only records the
	// requested size in case start_gui() has not seen a surface yet.
	(void)title;
	if (!g_and.have_gui) {
		if (g_and.fb_w <= 0) g_and.fb_w = width;
		if (g_and.fb_h <= 0) g_and.fb_h = height;
		g_and.scale = compute_scale(g_and.fb_w, g_and.fb_h);
		if (!g_and.app || !g_and.app->window) return false;
		start_gui();
	}
	return g_and.have_gui;
}

void gui_shutdown() { stop_gui(); }

bool pump_events() {
	pump_looper(0);
	if (g_and.want_quit) { g_and.running = false; return false; }
	return g_and.running && g_and.have_gui;
}

void gui_new_frame() {
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplAndroid_NewFrame();
	ImGui::NewFrame();
}

void gui_present(float r, float g, float b, float a) {
	ImGui::Render();
	theme_text_fade();
	glClearColor(r, g, b, a);
	glClear(GL_COLOR_BUFFER_BIT);
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	if (g_and.dpy != EGL_NO_DISPLAY && g_and.surf != EGL_NO_SURFACE)
		eglSwapBuffers(g_and.dpy, g_and.surf);
}

void gui_size(float* w, float* h) { if (w) *w = (float)g_and.fb_w; if (h) *h = (float)g_and.fb_h; }
float ui_scale() { return g_and.scale; }
bool  touch_ui() { return g_and.touch; }

// No image decoder is vendored for this target, so the splash art and the drop
// icons are skipped; the UI has vector fallbacks for both.
bool splash_draw(ImTextureID* tex, double* alpha) { (void)tex; (void)alpha; return false; }
ImTextureID load_texture(const std::string&) { return (ImTextureID)0; }
void        release_texture(ImTextureID) {}
ImFont*     font_small() { return g_and.font_small; }

long double now_ms() {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (long double)ts.tv_sec * 1000.0L + (long double)ts.tv_nsec / 1000000.0L;
}
void sleep_ms(int ms) {
	// vsync already paces the render loop; this is only used by the console path.
	struct timespec ts { ms / 1000, (long)(ms % 1000) * 1000000L };
	nanosleep(&ts, nullptr);
}

bool key_down(int code) {
	if (!g_and.have_gui) return false;
	const ImGuiIO& io = ImGui::GetIO();
	// Touch is reported to ImGui as mouse events, so a finger holding the screen
	// means ImGui owns that input; the game's hotkeys stay inactive then.
	// WantTextInput, not WantCaptureKeyboard: keyboard navigation keeps the latter
	// true and would silence every hotkey.
	if (ImGui::IsAnyMouseDown() || io.WantTextInput) return false;
	if (code == K_CONTROL) return io.KeyCtrl;
	if (code == K_SHIFT)   return io.KeyShift;
	if (code == K_MENU)    return io.KeyAlt;
	ImGuiKey k = vk_to_imgui_key(code);
	if (k == ImGuiKey_None) return false;
	return ImGui::IsKeyDown(k);
}

// imgui_impl_android reports AMETA_CAPS_ON through the modifier state only, and
// ImGui has no caps-lock key; the game uses this for the input hint line.
bool caps_lock_on() { return false; }

bool flush_file(FILE* f) {
	if (!f) return false;
	if (fflush(f) != 0) return false;
	return fsync(fileno(f)) == 0;
}

// Music would need OpenSL ES / AAudio plus an mp3 decoder; the desktop build
// plays it through mci and this backend stays silent instead of half-working.
void bgm_play(const std::string& file, int) { PLF_LOG("bgm (not implemented): %s", file.c_str()); }
void bgm_stop() {}
void bgm_set_volume(int) {}
void bgm_reconcile_volume() {}

std::string user_save_dir() {
	std::string dir;
	if (g_and.app && g_and.app->activity && g_and.app->activity->internalDataPath)
		dir = g_and.app->activity->internalDataPath;
	else
		dir = "/data/local/tmp";
	if (!dir.empty() && dir.back() != '/') dir += "/";
	return dir;
}

std::string data_path(const std::string& name) { return user_save_dir() + name; }

// Assets inside the APK have no path on this platform: load_fonts() reads them
// through AAssetManager, so callers that fopen() a file simply do not find one.
std::string asset_path(const std::string& name) { return name; }

// ---- clipboard over JNI ----------------------------------------------------
// The Activity's ClipboardManager is the only NDK-visible clipboard on Android.
// Every call attaches to the VM the activity runs on.
namespace {
	JNIEnv* jni_env(bool* did_attach) {
		*did_attach = false;
		if (!g_and.app || !g_and.app->activity || !g_and.app->activity->vm) return nullptr;
		JNIEnv* env = nullptr;
	 jint get = g_and.app->activity->vm->GetEnv((void**)&env, JNI_VERSION_1_6);
	 if (get == JNI_OK) return env;
	 if (get != JNI_EDETACHED) return nullptr;
	 if (g_and.app->activity->vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return nullptr;
	 *did_attach = true;
	 return env;
	}
	void jni_detach(bool did_attach) {
		if (did_attach && g_and.app && g_and.app->activity && g_and.app->activity->vm)
			g_and.app->activity->vm->DetachCurrentThread();
	}

	// Returns the ClipboardManager service object, or null. Caller keeps the env
	// attached for as long as it uses the returned local reference.
	jobject clipboard_manager(JNIEnv* env) {
		jobject activity = g_and.app->activity->clazz;
		jclass act_cls = env->GetObjectClass(activity);
		jmethodID get_sys = env->GetMethodID(act_cls, "getSystemService",
		                                     "(Ljava/lang/String;)Ljava/lang/Object;");
		jstring name = env->NewStringUTF("clipboard");
		jobject cm = get_sys ? env->CallObjectMethod(activity, get_sys, name) : nullptr;
		env->DeleteLocalRef(name);
		env->DeleteLocalRef(act_cls);
		return cm;
	}
}

bool clipboard_set(const std::string& text) {
	bool attach = false;
	JNIEnv* env = jni_env(&attach);
	if (!env) return false;
	bool ok = false;
	jobject cm = clipboard_manager(env);
	if (cm) {
		jclass cm_cls = env->GetObjectClass(cm);
		jclass clipdata_cls = env->FindClass("android/content/ClipData");
		jmethodID new_plain = clipdata_cls
		    ? env->GetStaticMethodID(clipdata_cls, "newPlainText",
		                             "(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)"
		                             "Landroid/content/ClipData;")
		    : nullptr;
		jstring label = env->NewStringUTF("Project Simulation");
		jstring data = env->NewStringUTF(text.c_str());
		jobject clip = (new_plain && data)
		    ? env->CallStaticObjectMethod(clipdata_cls, new_plain, label, data) : nullptr;
		jmethodID set_text = cm_cls ? env->GetMethodID(cm_cls, "setText",
		                                              "(Landroid/content/ClipData;)V") : nullptr;
		if (clip && set_text) { env->CallVoidMethod(cm, set_text, clip); ok = true; }
		env->DeleteLocalRef(label);
		env->DeleteLocalRef(data);
		env->DeleteLocalRef(clip);
		env->DeleteLocalRef(cm_cls);
		env->DeleteLocalRef(clipdata_cls);
		env->DeleteLocalRef(cm);
	}
	jni_detach(attach);
	return ok;
}

std::string clipboard_get() {
	bool attach = false;
	JNIEnv* env = jni_env(&attach);
	if (!env) return "";
	std::string result;
	jobject cm = clipboard_manager(env);
	if (cm) {
		jclass cm_cls = env->GetObjectClass(cm);
		jmethodID get_text = cm_cls ? env->GetMethodID(cm_cls, "getText",
		                                               "()Landroid/content/ClipData;") : nullptr;
		jobject clip = get_text ? env->CallObjectMethod(cm, get_text) : nullptr;
		if (clip) {
			jclass clipdata_cls = env->GetObjectClass(clip);
			jmethodID get_item = env->GetMethodID(clipdata_cls, "getItemAt",
			                                     "(I)Landroid/content/ClipData$Item;");
			jobject item = get_item ? env->CallObjectMethod(clip, get_item, 0) : nullptr;
			if (item) {
				jclass item_cls = env->GetObjectClass(item);
				jmethodID get_text_m = env->GetMethodID(item_cls, "getText",
				                                        "()Ljava/lang/CharSequence;");
				jobject seq = get_text_m ? env->CallObjectMethod(item, get_text_m) : nullptr;
				if (seq) {
					jclass obj_cls = env->GetObjectClass(seq);
					jmethodID to_string = env->GetMethodID(obj_cls, "toString",
					                                        "()Ljava/lang/String;");
					jstring jstr = to_string
					    ? (jstring)env->CallObjectMethod(seq, to_string) : nullptr;
					if (jstr) {
						const char* c = env->GetStringUTFChars(jstr, nullptr);
						if (c) { result = c; env->ReleaseStringUTFChars(jstr, c); }
					}
					env->DeleteLocalRef(obj_cls);
				}
				env->DeleteLocalRef(item_cls);
				env->DeleteLocalRef(item);
			}
			env->DeleteLocalRef(clipdata_cls);
			env->DeleteLocalRef(clip);
		}
		env->DeleteLocalRef(cm_cls);
		env->DeleteLocalRef(cm);
	}
	jni_detach(attach);
	return result;
}

void fonts_rebuild() {
	if (!g_and.have_gui) return;
	ImGuiIO& io = ImGui::GetIO();
	// Clear() and not ClearTexData(): the dynamic atlas asserts on a bare
	// ClearTexData() now that the renderer owns the texture. RenderDrawLists
	// uploads the rebuilt atlas by itself (ImTextureStatus_WantCreate), so the
	// device objects stay untouched - destroying them mid-frame would take the
	// shader program down with them.
	io.Fonts->Clear();
	load_fonts(io);
	io.Fonts->Build();
}

} // namespace plf

// ---- APK entry point -------------------------------------------------------
// main.cpp keeps its game loop in game_main(); the plain main() it also defines
// is compiled out on Android, so android_main() has to call game_main directly.
int game_main(int argc, char** argv);

extern "C" void android_main(struct android_app* app) {
	g_and.app = app;
	app->userData = &g_and;
	app->onAppCmd = app_cmd;
	app->onInputEvent = on_input_event;

	// EGL has nothing to draw into before the surface exists, so block in the
	// glue's callback pipe until APP_CMD_INIT_WINDOW has run start_gui().
	while (app->window == nullptr && !g_and.want_quit && !app->destroyRequested)
		pump_looper(-1);
	if (!g_and.have_gui) start_gui();

	// The game loop is main.cpp's own; it calls pump_events()/gui_present()
	// each frame, which keeps this thread's ALooper fed.
	game_main(0, nullptr);

	g_and.running = false;
	stop_gui();
	if (app->activity) ANativeActivity_finish(app->activity);
}

#endif // PLF_ANDROID_NATIVE
