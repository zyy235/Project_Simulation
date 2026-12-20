#!/usr/bin/env bash
# Build and run tools/release_probe.cpp -- the console invariant check over the formulas this
# development period retuned (Am softcap, drop-price softening, Bm empower, the four Time /
# Tickspeed cost ladders, the Am effects and the simulator price table).
#
#   PATH=/d/MinGW64/bin:$PATH bash tools/release_probe.sh
#
# Same shape as tools/hyper_check.sh: Windows/MinGW only, SKIP (exit 0) anywhere else, because
# the support objects come from Makefile.win.
set -u
cd "$(dirname "$0")/.." || exit 1

CXX="${CXX:-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
	echo "SKIP: $CXX not on PATH (this check builds a Windows console test)"
	exit 0
fi
if ! command -v mingw32-make >/dev/null 2>&1; then
	echo "SKIP: mingw32-make not on PATH (Makefile.win is MinGW-only; see BUILD_MANUAL.md 4.1)"
	exit 0
fi

# Item 28: the seven version stamps have to agree before anything is built from them.
if command -v python >/dev/null 2>&1; then
	if ! python tools/bump_build.py --check; then
		echo "FAIL [release-probe]: version stamps disagree (see tools/bump_build.py --check)"
		exit 1
	fi
else
	echo "SKIP: python not on PATH, build-number stamps not checked"
fi

OBJS="imgui.o imgui_draw.o imgui_tables.o imgui_widgets.o \
      imgui_impl_win32.o imgui_impl_dx11.o \
      src/i18n/i18n.o src/i18n/lang_zh.o src/i18n/lang_ja.o src/i18n/lang_fr.o \
      src/i18n/lang_ui_extra.o src/i18n/lang_bulk.o \
      src/i18n/lang_todo_ach.o src/i18n/lang_todo_early.o \
      src/i18n/lang_todo_late.o src/i18n/lang_todo_ui.o \
      src/platform/backend_win32_dx11.o"

# Build only what is missing; main.o is deliberately not among them, because the probe TU
# compiles main.cpp itself and would collide with it at link time.
if ! mingw32-make -f Makefile.win $OBJS >/dev/null 2>&1; then
	echo "FAIL [release-probe]: could not build the support objects (run Makefile.win first)"
	exit 1
fi

# A Windows-native scratch directory, not MSYS /tmp: the exe has to be launched from here, and
# an msys-mounted /tmp path makes CreateProcess fail with "Permission denied".
BASE="${LOCALAPPDATA:-}"
BASE="${BASE//\\//}"
[ -n "$BASE" ] || BASE=/tmp
WORK="$BASE/Temp/plf_release_probe_$$"
mkdir -p "$WORK" || exit 1
trap 'rm -rf "$WORK"' EXIT

LIBS="-lole32 -ld3dcompiler_47 -ldwmapi -ld3d11 -ldxgi -lwindowscodecs -luser32 \
      -lgdi32 -limm32 -lwinmm -lcomdlg32 -loleaut32"

if ! $CXX -c tools/release_probe.cpp -o "$WORK/release_probe.o" -Iinclude -I. -std=c++20 -O2; then
	echo "FAIL [release-probe]: tools/release_probe.cpp does not compile"
	exit 1
fi
# No -mwindows: this one has to keep its console.
if ! $CXX "$WORK/release_probe.o" $OBJS -o "$WORK/release_probe.exe" $LIBS; then
	echo "FAIL [release-probe]: link"
	exit 1
fi

# Run from the scratch directory: plf::data_path() is cwd-relative on Windows, so a stray save
# or options file must never land in the repository.
cd "$WORK" || exit 1
# Item 22 moved the saves to %LOCALAPPDATA%\Project Simulation. Redirect that too, or a probe
# run would seed the real user's save slot and be loaded ahead of their actual progress.
export LOCALAPPDATA="$WORK/appdata"
mkdir -p "$LOCALAPPDATA" || exit 1
./release_probe.exe
