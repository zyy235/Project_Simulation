#!/bin/bash
# compile_exe.sh -- build the Windows .exe from the sources in this folder.
#
#   ./compile_exe.sh                 incremental build (only what changed)
#   ./compile_exe.sh --clean         remove the objects first
#   ./compile_exe.sh --strict        add -Wall -Wextra the way Makefile.win does
#                                    (its objects live in build_obj_strict/)
#   MINGW_BIN=/e/other/bin ./compile_exe.sh
#
# It needs only a MinGW-w64 whose g++ accepts -std=c++20, Dear ImGui (vendored in
# this folder) and the Windows SDK libraries that ship with MinGW. No network, no
# CMake, no make. Nothing outside build_obj*/ and the .exe is written.
#
# WHY ONE AT A TIME: main.cpp is a single 21000-line translation unit and its
# cc1plus peaks above 1 GB. Two of those at once make the compiler die with
# "cc1plus.exe: out of memory allocating 65536 bytes", and a build system reports
# that as a bare "Error 1" with no error: line anywhere. So this script never
# runs more than one g++ at a time, whatever the machine.
#
# The Android and POSIX paths are not this script's business:
#   tools/build_apk.sh          the Android APK
#   tools/check_posix_build.sh  the Linux/SDL build audit
set -u

cd "$(dirname "$0")" || exit 1

CLEAN=0
STRICT=0
for a in "$@"; do
	case "$a" in
		--clean)  CLEAN=1 ;;
		--strict) STRICT=1 ;;
		-h|--help) sed -n '2,22p' "$0"; exit 0 ;;
		*) echo "unknown option: $a" >&2; exit 2 ;;
	esac
done

# ---- 1. find the compiler -------------------------------------------------
GXX=""
for d in ${MINGW_BIN:-} /d/MinGW64/bin /c/MinGW64/bin /c/MinGW/bin \
         "/c/Program Files (x86)/Dev-Cpp/MinGW64/bin" ; do
	[ -n "$d" ] && [ -x "$d/g++.exe" ] && { GXX="$d/g++.exe"; WINDRES="$d/windres.exe"; break; }
done
if [ -z "${GXX}" ]; then
	GXX="$(command -v g++ || true)"
	WINDRES="$(command -v windres || true)"
fi
[ -n "${GXX}" ] || { echo "FAIL: no g++ found; set MINGW_BIN to the bin folder of a MinGW-w64." >&2; exit 1; }
echo "compiler: ${GXX}"
"${GXX}" --version | head -1

# ---- 2. the source list, exactly as Makefile.win links it -----------------
SRCS="main.cpp
src/i18n/i18n.cpp
src/i18n/lang_zh.cpp
src/i18n/lang_ja.cpp
src/i18n/lang_fr.cpp
src/i18n/lang_ui_extra.cpp
src/i18n/lang_bulk.cpp
src/i18n/lang_todo_ach.cpp
src/i18n/lang_todo_early.cpp
src/i18n/lang_todo_late.cpp
src/i18n/lang_todo_ui.cpp
src/platform/backend_win32_dx11.cpp
imgui.cpp
imgui_draw.cpp
imgui_tables.cpp
imgui_widgets.cpp
backends/imgui_impl_win32.cpp
backends/imgui_impl_dx11.cpp"

CXXFLAGS="-std=c++20 -O2 -Iinclude -I. -fmax-include-depth=1000"
[ "$STRICT" = 1 ] && CXXFLAGS="$CXXFLAGS -Wall -Wextra"
LIBS="-static-libgcc -lole32 -ld3dcompiler_47 -ldwmapi -ld3d11 -ldxgi \
      -lwindowscodecs -luser32 -lgdi32 -limm32 -lwinmm -lcomdlg32 -loleaut32 -mwindows"
OUT=build_obj
# -Wall -Wextra changes the object code, so a strict build gets its own object dir;
# sharing one would let a previous plain build report every object up to date and
# silently link an unstrict binary.
[ "$STRICT" = 1 ] && OUT=build_obj_strict
BIN="Project Simulation - The Ephemeral Assurance.exe"
[ "$CLEAN" = 1 ] && rm -rf "$OUT"
mkdir -p "$OUT"

# main.cpp's version stamp is bumped by the same tool the Makefile runs, so the
# number inside the .exe always identifies the binary that was just linked.
if [ -x "$(command -v python || command -v python.exe)" ]; then
	"$(command -v python || command -v python.exe)" tools/bump_build.py >/dev/null 2>&1 ||
		echo "note: tools/bump_build.py did not run; the build stamp keeps its old value"
fi

# ---- 3. compile ------------------------------------------------------------
OBJS=""
FAILED=0
START=$(date +%s)
for s in $SRCS; do
	o="$OUT/$(basename "${s%.*}").o"
	OBJS="$OBJS $o"
	if [ -f "$o" ] && [ "$o" -nt "$s" ]; then
		echo "up to date: $s"
		continue
	fi
	echo -n "compiling $s ... "
	if "${GXX}" -c "$s" -o "$o" $CXXFLAGS 2>"$OUT/$(basename "$s").log"; then
		echo "ok"
	else
		echo "FAILED"
		sed -n '1,40p' "$OUT/$(basename "$s").log"
		FAILED=1
		break
	fi
done
[ "$FAILED" = 0 ] || { echo "FAIL: $s did not compile"; exit 1; }

# ---- 4. the version resource, optional ------------------------------------
RES=""
if [ -n "${WINDRES:-}" ] && [ -x "$WINDRES" ] && [ -f Project_Simulation_private.rc ]; then
	"$WINDRES" -i Project_Simulation_private.rc --input-format=rc \
	           -o "$OUT/Project_Simulation_private.res" -O coff 2>"$OUT/rc.log" \
	&& RES="$OUT/Project_Simulation_private.res" \
	|| { echo "note: the .res could not be built, linking without it"; sed -n '1,10p' "$OUT/rc.log"; }
fi

# ---- 5. link ---------------------------------------------------------------
echo -n "linking $BIN ... "
# shellcheck disable=SC2086
if "${GXX}" $OBJS $RES -o "$BIN" $LIBS 2>"$OUT/link.log"; then
	echo "ok"
else
	echo "FAILED"
	sed -n '1,40p' "$OUT/link.log"
	exit 1
fi
echo "PASS: $BIN built in $(( $(date +%s) - START )) s, one translation unit at a time -- $(ls -l "$BIN" | awk '{print $5}') bytes"
echo "Run it from a folder that may hold its save1.txt, never from a checkout you"
echo "care about: the game writes save1.txt and options.txt into its own directory."
