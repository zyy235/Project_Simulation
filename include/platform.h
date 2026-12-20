#ifndef PLATFORM_H
#define PLATFORM_H
// ============================================================================
//  plf:: - the only way game/UI code touches the operating system.
//
//  Backends (one compiled per target):
//    src/platform/backend_win32_dx11.cpp      Windows: Win32 window + DX11 + WIC + mci
//    src/platform/backend_android_native.cpp  Android: NativeActivity + EGL + GLES3 (no SDL)
//    src/platform/backend_sdl2_gl3.cpp        Linux desktop: SDL2 + OpenGL3
//    src/platform/backend_stub.cpp            no GUI at all (console/headless build)
//  Game code never includes windows.h / SDL.h; it calls the functions below.
// ============================================================================
#include <cstdio>
#include <string>
#include "imgui.h"

#if defined(_WIN32)
	#define PLF_GUI 1
	#define PLF_WINDOWS 1
#elif defined(PLF_ANDROID_NATIVE)
	#define PLF_GUI 1
	#define PLF_POSIX_GUI 1
	#define PLF_ANDROID 1
#elif defined(PLF_SDL2)
	#define PLF_GUI 1
	#define PLF_POSIX_GUI 1
	#if defined(__ANDROID__)
		#define PLF_ANDROID 1
	#else
		#define PLF_LINUX 1
	#endif
#else
	#define PLF_GUI 0
#endif

// Portable key codes: same numeric values as the Windows VK_* constants the
// game was written against, so shared code stays free of #ifdefs.
enum PlfKey {
	K_BACK = 0x08, K_TAB = 0x09, K_RETURN = 0x0D, K_SHIFT = 0x10, K_CONTROL = 0x11,
	K_MENU = 0x12, K_CAPITAL = 0x14, K_ESCAPE = 0x1B, K_SPACE = 0x20,
	K_PRIOR = 0x21, K_NEXT = 0x22, K_END = 0x23, K_HOME = 0x24,
	K_LEFT = 0x25, K_UP = 0x26, K_RIGHT = 0x27, K_DOWN = 0x28,
	K_0 = 0x30, K_9 = 0x39, K_A = 0x41, K_Z = 0x5A,
	K_OEM_MINUS = 0xBD, K_OEM_PERIOD = 0xBE
};

namespace plf {

	// ---- lifecycle -----------------------------------------------------
	// gui_init creates window + device + ImGui context + fonts. Returns false
	// when there is no GUI on this target, and the caller falls back to console.
	bool  gui_init(int width, int height, const char* title);
	void  gui_shutdown();
	bool  gui_available();
	// Drain the OS event queue. Returns false once the user asked to quit.
	bool  pump_events();
	bool  gui_running();
	void  request_exit();

	// ---- per-frame ------------------------------------------------------
	void  gui_new_frame();
	void  gui_present(float r, float g, float b, float a);
	// Implemented by main.cpp, not by the backend: the theme pass over the draw data ImGui has
	// just built. gui_present() calls it between ImGui::Render() and the submit, and it does
	// nothing unless the selected theme asks for it (tech_document.txt (12/6) item 3).
	void  theme_text_fade();
	// Viewport in pixels; used for the aspect-ratio-dependent layout.
	void  gui_size(float* w, float* h);
	// >1 on tablets/phones, 1 on desktop: every fixed pixel size goes through UX().
	float ui_scale();
	bool  touch_ui();                 // true => no hover, larger hit targets needed
	// Splash image owned by the backend; true while it should be drawn.
	bool  splash_draw(ImTextureID* tex, double* alpha);
	// 0 when the file is missing or the backend has no image decoder.
	ImTextureID load_texture(const std::string& path);
	void        release_texture(ImTextureID tex);
	// Small face of the loaded atlas (may be null; UI has a fallback).
	ImFont*     font_small();

	// ---- time / sleep ---------------------------------------------------
	long double now_ms();
	void  sleep_ms(int ms);

	// ---- input ----------------------------------------------------------
	// Only while our window has focus and ImGui is not capturing the keyboard.
	bool  key_down(int plf_key);
	// Caps-lock toggle state, not a key-down test.
	bool  caps_lock_on();

	// ---- audio ----------------------------------------------------------
	void  bgm_play(const std::string& file, int volume);
	void  bgm_stop();
	void  bgm_set_volume(int volume);
	// tech_document.txt (12/13) item 20: switching the system's output device moves this process to a
	// fresh render session on the new endpoint, and a fresh session opens at 100%. The game's slider
	// did not move, so nothing re-applies it. This puts the level the platform was last asked for back
	// on the session, and rate limits itself so a per-frame call stays cheap.
	void  bgm_reconcile_volume();

	// ---- filesystem -----------------------------------------------------
	// Writable per-user directory (sandbox dir on Android, cwd elsewhere).
	std::string data_path(const std::string& name);
	// Directory that owns the save files: %LOCALAPPDATA%\Project Simulation\ on
	// Windows, SDL_GetPrefPath elsewhere. Created on demand, trailing separator.
	std::string user_save_dir();
	// Readable asset directory (apk assets on Android, cwd elsewhere).
	std::string asset_path(const std::string& name);
	// fflush() + ask the OS to commit the buffer to disk. Used by save files.
	bool  flush_file(FILE* f);

	// ---- clipboard ------------------------------------------------------
	bool        clipboard_set(const std::string& text);
	std::string clipboard_get();

	// ---- shutdown hooks (Ctrl+C on Windows, APP_TERM on Android) --------
	typedef void (*ExitHook)();
	void  register_exit_hook(ExitHook hook);

	// ---- text -----------------------------------------------------------
	// Reload the font atlas after a language change so CJK glyphs are present.
	void  fonts_rebuild();
}

#endif
