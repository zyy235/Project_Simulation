#pragma once
// =====================================================================
//  game_hooks - the single entry point through which game logic reaches
//  platform services (a thin wrapper).
//  Migration idea: route the platform calls scattered through the game code
//  through here, so the game itself never touches an OS API directly.
//  Status: kept for reference only. It is included solely by the abandoned
//  legacy_skeleton/ tree and is not part of any build (Makefile.win,
//  CMakeLists.txt, Gradle); "platform/i_platform.h" lives in that tree.
// =====================================================================
#include <string>
#include "platform/i_platform.h"

extern IPlatform* g_platform;   // defined in platform_factory.cpp

namespace game {
	// Clock: replaces _get_time() in the old split main_10.cpp (line 1690).
	inline long double nowMs() { return g_platform ? g_platform->nowMs() : 0.0L; }
	// Save/config path: replaces the bare "save1.txt"/"options.txt"/"debug.log"
	// (lines 182/5840/8140/8277/8414).
	inline std::string file(const std::string& name) {
		return g_platform ? g_platform->prefFile(name) : name;
	}
	// Input: replaces GetAsyncKeyState(VK_SHIFT)/('1') (lines 2336/7374).
	inline bool keyDown(Key k) { return g_platform && g_platform->isKeyDown(k); }
	// Yield the CPU: replaces Sleep(20) (line 8742).
	inline void sleepMs(int ms) { if (g_platform) g_platform->sleepMs(ms); }
	// BGM: replaces the mciSendStringW calls in play_bgm/stop_bgm (lines 4623-4648).
	inline void playBgm(const std::string& p, int v) { if (g_platform) g_platform->playBgm(p, v); }
	inline void stopBgm()  { if (g_platform) g_platform->stopBgm(); }
}

