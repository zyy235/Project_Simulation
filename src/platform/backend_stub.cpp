// Headless backend: used when the target has no ImGui backend compiled in.
// Everything reports "no GUI", and main() falls back to the console loop.
#include "platform.h"
#include <chrono>
#include <cstdio>
#include <thread>
#if !defined(_WIN32)
	#include <unistd.h>
#endif

#if !PLF_GUI

namespace plf {

static ExitHook g_exit_hook = nullptr;

bool gui_init(int, int, const char*) { return false; }
void gui_shutdown() {}
bool gui_available() { return false; }
bool pump_events() { return true; }
bool gui_running() { return true; }
void request_exit() {}
void gui_new_frame() {}
void gui_present(float, float, float, float) {}
void gui_size(float* w, float* h) { if (w) *w = 0; if (h) *h = 0; }
float ui_scale() { return 1.0f; }
bool  touch_ui() { return false; }
bool  splash_draw(ImTextureID* tex, double* alpha) { (void)tex; (void)alpha; return false; }

long double now_ms() {
	using namespace std::chrono;
	return (long double)duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count() / 1000.0L;
}
void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

bool key_down(int) { return false; }
bool caps_lock_on() { return false; }

bool flush_file(FILE* f) {
	if (!f) return false;
	if (fflush(f) != 0) return false;
#if defined(_WIN32)
	return _commit(_fileno(f)) == 0;
#else
	return fsync(fileno(f)) == 0;
#endif
}

void bgm_play(const std::string&, int) {}
void bgm_stop() {}
void bgm_set_volume(int) {}
void bgm_reconcile_volume() {}

std::string data_path(const std::string& n) { return n; }
std::string user_save_dir() { return "./"; }
std::string asset_path(const std::string& n) { return n; }

bool clipboard_set(const std::string&) { return false; }
std::string clipboard_get() { return std::string(); }

void register_exit_hook(ExitHook h) { g_exit_hook = h; }
void fonts_rebuild() {}

} // namespace plf

#endif
