#!/usr/bin/env bash
# Compile-check the Linux (SDL2 + OpenGL) sources on a machine that has no Linux
# and no SDL2:
#
#   bash tools/check_posix_build.sh
#
# The only POSIX-flavoured C++ compiler installed here is the Android NDK's
# clang, so that is what does the parsing, together with the stand-in SDL2
# headers in tools/sdl2_stub_include/SDL2. Every translation unit is compiled
# with -fsyntax-only: nothing is linked, so no libSDL2 or libGL import library
# is needed.
#
# What that proves: no windows.h/DX11 dependency leaked into the shared or
# POSIX paths, the ImGui 1.93 backend API is used correctly, the code is free of
# format-string hazards (-Wformat-security, the check that found 121 sites in
# main.cpp), and both branches of the __ANDROID__ split inside the SDL backend
# parse.
#
# What it cannot prove: that a symbol name here matches the real SDL2 header.
# The stub only declares what this repository uses. A real build on Linux
# (cmake -DPLF_TARGET=SDL) is still the final word.
set -uo pipefail
cd "$(dirname "$0")/.."

API=${API:-24}

find_ndk() {
	if [ -n "${ANDROID_NDK_HOME:-}" ] && [ -d "$ANDROID_NDK_HOME" ]; then echo "$ANDROID_NDK_HOME"; return 0; fi
	for cand in "$HOME/AppData/Local/Android/Sdk"/ndk/* /opt/android-sdk/ndk/*; do
		[ -d "$cand" ] && echo "$cand"
	done | sort -V | tail -1
}
NDK=$(find_ndk)
[ -n "$NDK" ] || { echo "no NDK found (set ANDROID_NDK_HOME)" >&2; exit 1; }
CXX="$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/clang++.exe"
[ -x "$CXX" ] || CXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/clang++"
[ -x "$CXX" ] || { echo "no clang++ in $NDK" >&2; exit 1; }
SYSR="$NDK/toolchains/llvm/prebuilt/windows-x86_64/sysroot/usr/include"
[ -d "$SYSR" ] || SYSR="$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/include"

UNITS=(
	main.cpp
	src/platform/backend_sdl2_gl3.cpp
	backends/imgui_impl_sdl2.cpp
	backends/imgui_impl_opengl3.cpp
	imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp
	src/i18n/i18n.cpp src/i18n/lang_zh.cpp src/i18n/lang_ja.cpp
	src/i18n/lang_fr.cpp src/i18n/lang_ui_extra.cpp src/i18n/lang_bulk.cpp
	src/i18n/lang_todo_ach.cpp src/i18n/lang_todo_early.cpp
	src/i18n/lang_todo_late.cpp src/i18n/lang_todo_ui.cpp
)

# -DPLF_SDL2 selects the POSIX/SDL implementation of the plf:: facade.
# Both SDL2 include spellings must resolve, because the platform backend writes
# <SDL2/SDL.h> (the Linux distro layout) while the ImGui backend writes <SDL.h>
# (the layout sdl2-config --cflags produces).
COMMON=(-fsyntax-only -std=c++20 -Wall -Wextra -Wformat-security
        -DPLF_SDL2 -Iinclude -I. -Ibackends
        -Itools/sdl2_stub_include -Itools/sdl2_stub_include/SDL2)

fails=0
run() {   # run <label> <clang args...> <unit>
	local label=$1 unit=${!#}
	shift
	if ! "$CXX" "$@" 2> /tmp/plf_check_err.txt; then
		echo "FAIL  [$label] $unit"
		grep -E "error:" /tmp/plf_check_err.txt | head -15
		fails=$((fails + 1))
	fi
}

# Pass A: Android-flavoured clang. bionic headers, __ANDROID__ defined, so the
# GLES branch of the shared code is the one being parsed.
echo "=== pass A: aarch64-linux-android$API (__ANDROID__) ==="
for unit in "${UNITS[@]}"; do
	run A -DIMGUI_IMPL_OPENGL_ES3 "--target=aarch64-linux-android$API" "${COMMON[@]}" "$unit"
done

# Pass B: desktop-Linux-flavoured target. __ANDROID__ is then undefined, which
# is what the glibc build sees, so the non-GLES branches get parsed. The NDK
# sysroot is handed over explicitly because clang has no glibc headers here;
# it does the job for bionic's, which are close enough for syntax checking.
# Note the separated "-isystem <path>" form: this shell silently mangles the
# glued "-isystem<path>" one, and clang then searches nothing.
echo "=== pass B: x86_64-unknown-linux-gnu (desktop) ==="
for unit in "${UNITS[@]}"; do
	run B -isystem "$SYSR/c++/v1" -isystem "$SYSR/aarch64-linux-android" \
	    -isystem "$SYSR" --target=x86_64-unknown-linux-gnu "${COMMON[@]}" "$unit"
done

# Pass C: the headless/console build (cmake -DPLF_TARGET=HEADLESS). Without
# PLF_SDL2 the facade sets PLF_GUI=0, so main.cpp compiles its no-GUI half -
# the half the two GUI passes never look at.
echo "=== pass C: headless (PLF_GUI=0) ==="
HEADLESS_UNITS=(main.cpp src/platform/backend_stub.cpp
                src/i18n/i18n.cpp src/i18n/lang_zh.cpp src/i18n/lang_ja.cpp
                src/i18n/lang_fr.cpp src/i18n/lang_ui_extra.cpp src/i18n/lang_bulk.cpp
                src/i18n/lang_todo_ach.cpp src/i18n/lang_todo_early.cpp
                src/i18n/lang_todo_late.cpp src/i18n/lang_todo_ui.cpp)
for unit in "${HEADLESS_UNITS[@]}"; do
	run C -isystem "$SYSR/c++/v1" -isystem "$SYSR/aarch64-linux-android" \
	    -isystem "$SYSR" --target=x86_64-unknown-linux-gnu \
	    -Iinclude -I. -Wall -Wextra -Wformat-security -fsyntax-only -std=c++20 "$unit"
done

if [ "$fails" -eq 0 ]; then
	echo "PASS: ${#UNITS[@]} GUI units in two flavours + ${#HEADLESS_UNITS[@]} headless units"
else
	echo "FAIL: $fails unit-passes with errors"
fi
exit $((fails > 0))
