#!/usr/bin/env bash
# Build and run tools/hyper_check.cpp -- the console self-test that checks
# a ^ b, a ^~ b and a ^~~ b against a.pow(b), a.dilate(b) and a.tetrate(b).
#
#   PATH=/d/MinGW64/bin:$PATH bash tools/hyper_check.sh
#
# Windows/MinGW only: the test needs the GUI half of main.cpp, and on _WIN32 the
# facade always selects it (include/platform.h:17), so there is no headless path
# to run against here. On any other machine it exits 0 as SKIP.
set -u
cd "$(dirname "$0")/.." || exit 1

CXX="${CXX:-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
	echo "SKIP: $CXX not on PATH (this check builds a Windows console test)"
	exit 0
fi
# The support objects come from Makefile.win, which is a MinGW makefile. Without
# that guard a Linux box -- where g++ is always on PATH -- would take the build
# branch, fail on the missing mingw32-make and report FAIL for a test that simply
# does not apply there.
if ! command -v mingw32-make >/dev/null 2>&1; then
	echo "SKIP: mingw32-make not on PATH (Makefile.win is MinGW-only; see BUILD_MANUAL.md 4.1)"
	exit 0
fi

OBJS="imgui.o imgui_draw.o imgui_tables.o imgui_widgets.o \
      imgui_impl_win32.o imgui_impl_dx11.o \
      src/i18n/i18n.o src/i18n/lang_zh.o src/i18n/lang_ja.o src/i18n/lang_fr.o \
      src/i18n/lang_ui_extra.o src/i18n/lang_bulk.o \
      src/i18n/lang_todo_ach.o src/i18n/lang_todo_early.o \
      src/i18n/lang_todo_late.o src/i18n/lang_todo_ui.o \
      src/platform/backend_win32_dx11.o"

# Build only what is missing; main.o is deliberately not among them, because the
# test TU compiles main.cpp itself and would collide with it at link time.
if ! mingw32-make -f Makefile.win $OBJS >/dev/null 2>&1; then
	echo "FAIL [hyper]: could not build the support objects (run Makefile.win first)"
	exit 1
fi

WORK="${TMPDIR:-/tmp}/plf_hyper_$$"
mkdir -p "$WORK" || exit 1
trap 'rm -rf "$WORK"' EXIT

LIBS="-lole32 -ld3dcompiler_47 -ldwmapi -ld3d11 -ldxgi -lwindowscodecs -luser32 \
      -lgdi32 -limm32 -lwinmm -lcomdlg32 -loleaut32"

if ! $CXX -c tools/hyper_check.cpp -o "$WORK/hyper_check.o" -Iinclude -I. -std=c++20 -O2; then
	echo "FAIL [hyper]: tools/hyper_check.cpp does not compile"
	exit 1
fi
# No -mwindows: this one has to keep its console.
if ! $CXX "$WORK/hyper_check.o" $OBJS -o "$WORK/hyper_check.exe" $LIBS; then
	echo "FAIL [hyper]: link"
	exit 1
fi

# Run from the scratch directory: plf::data_path() is cwd-relative on Windows, so
# a stray save or options file must never land in the repository.
cd "$WORK" || exit 1
./hyper_check.exe
rc=$?
[ "$rc" -eq 0 ] || echo "FAIL [hyper]: the self-test exited with $rc"
exit "$rc"
