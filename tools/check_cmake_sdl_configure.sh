#!/usr/bin/env bash
# Execute the PLF_TARGET=SDL branch of CMakeLists.txt on a machine with no SDL2
# and no Linux. `cmake --build` for that target has never been run here, so the
# branch's own logic (backend lookup, the three-way SDL2 discovery, the FATAL_ERROR
# hints) is otherwise untested. Two configure-only passes:
#
#   A  -DCMAKE_PREFIX_PATH=<stub>        -> find_package(SDL2 CONFIG) path
#   B  -DCMAKE_PREFIX_PATH=<stub inc/lib> -> find_path/find_library fallback
#
# Neither pass builds anything, so this proves the CMake script is correct and
# the error messages are reachable -- not that a Linux compile succeeds.
set -uo pipefail
cd "$(dirname "$0")/.."
REPO=$(pwd -W 2>/dev/null || pwd)
STUB=${STUB:-/tmp/cm_sdl2_stub}
OUT=${OUT:-/tmp/cm_sdl_cfg}
fails=0

# The stub SDL2 CMake package is generated here so the tool runs on a fresh tree
# with nothing prepared. It is an INTERFACE target with only include dirs: pass A
# needs find_package(CONFIG) to resolve, nothing more.
mkdir -p "$STUB/cmake/SDL2" "$STUB/include/SDL2" "$STUB/lib"
cat > "$STUB/cmake/SDL2/SDL2Config.cmake" <<'STUBPKG'
get_filename_component(_stub_dir "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
add_library(SDL2::SDL2 INTERFACE IMPORTED)
set_target_properties(SDL2::SDL2 PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${_stub_dir}/include")
STUBPKG
cp -f tools/sdl2_stub_include/SDL2/SDL.h "$STUB/include/SDL2/" 2>/dev/null || true
: > "$STUB/lib/libSDL2.a"

run() { # run <label> <extra cmake args...>
	local label=$1; shift
	rm -rf "$OUT/$label"
	echo "=== pass $label ==="
	if cmake -S "$REPO" -B "$OUT/$label" -G "MinGW Makefiles" \
	         -DCMAKE_BUILD_TYPE=Release -DPLF_TARGET=SDL "$@" > "$OUT/$label.log" 2>&1; then
		echo "configure OK [$label]: $(grep -c '^-- ' "$OUT/$label.log") status lines, backend = $(sed -n 's/.*platform backend = \(.*\)/\1/p' "$OUT/$label.log" | head -1)"
	else
		echo "FAIL [$label]: cmake configure exited non-zero"; tail -20 "$OUT/$label.log"; fails=$((fails + 1))
	fi
}

mkdir -p "$OUT"
# cmake.exe does not understand the shell's /tmp, so hand it real Windows paths.
w() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
run A "-DCMAKE_PREFIX_PATH=$(w "$STUB")"
# Pass B must not see the config package, so point the prefix at the headers and
# the import library only.
run B "-DCMAKE_PREFIX_PATH=$(w "$STUB/include");$(w "$STUB")" '-DCMAKE_DISABLE_FIND_PACKAGE(SDL2)=ON'

# Negative control: with no SDL2 anywhere the branch must stop and print the
# apt/dnf hint. Without this, passes A and B could be passing because the branch
# quietly fell through to something else.
echo "=== pass C (expected to fail) ==="
mkdir -p "$OUT/empty"
rm -rf "$OUT/C"
if cmake -S "$REPO" -B "$OUT/C" -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release \
        -DPLF_TARGET=SDL -DCMAKE_PREFIX_PATH="$(w "$OUT/empty")" \
        '-DCMAKE_DISABLE_FIND_PACKAGE(SDL2)=ON' > "$OUT/C.log" 2>&1; then
	echo "FAIL [C]: configure succeeded with no SDL2 at all -- the FATAL_ERROR guard is dead code"
	fails=$((fails + 1))
elif grep -q "SDL2 development files not found" "$OUT/C.log"; then
	echo "pass C: no SDL2 -> cmake stops with the apt/dnf hint, as designed"
else
	echo "FAIL [C]: configure failed, but not for the reason we claim:"; tail -8 "$OUT/C.log"
	fails=$((fails + 1))
fi

# Which discovery path did each pass take? Assert it from the logs instead of
# trusting that the right `if` arm ran.
echo "=== which SDL2 discovery path ran ==="
if grep -rq "cm_sdl2_stub" "$OUT/A/CMakeFiles" 2>/dev/null; then
	echo "pass A: found the SDL2::SDL2 CMake package"
else
	echo "FAIL [A]: no trace of the stub package in pass A"; fails=$((fails + 1))
fi
if grep -rq "libSDL2.a" "$OUT/B/CMakeFiles" 2>/dev/null; then
	echo "pass B: found SDL2 through find_path/find_library"
else
	echo "FAIL [B]: no trace of the stub import library in pass B"; fails=$((fails + 1))
fi

# Configure succeeding is not enough: the point of the branch is that it puts the
# SDL backend and the two imgui_impl_* files into the target and links GL. Assert
# that from the generated makefiles, so a branch that silently selected a
# different backend cannot pass.
echo "=== the SDL branch really ran ==="
for p in A B; do
	d="$OUT/$p/CMakeFiles/ProjectSimulation.dir"
	bm="$d/build.make"
	[ -f "$bm" ] || bm=$(find "$OUT/$p" -name build.make | head -1)
	missing=""
	for unit in backend_sdl2_gl3 imgui_impl_sdl2 imgui_impl_opengl3; do
		grep -q "$unit\.cpp" "$bm" 2>/dev/null || missing="$missing $unit"
	done
	libs=$(find "$OUT/$p" -name 'link*.txt' -o -name 'link*.rsp' | tr '\n' ' ')
	line=$(cat $libs 2>/dev/null)
	gl=$(printf '%s' "$line" | grep -c -- '-lGL')
	sdl=$(printf '%s' "$line" | grep -c -i 'SDL2')
	if [ -z "$missing" ] && [ "$gl" -ge 1 ]; then
		echo "pass $p compiles the 3 SDL units, links -lGL $([ "$sdl" -ge 1 ] && echo '(and SDL2)')"
	else
		echo "FAIL [pass $p]: missing sources:$missing -lGL hits=$gl SDL2 hits=$sdl"
		fails=$((fails + 1))
	fi
done

[ $fails -eq 0 ] && echo "PASS: PLF_TARGET=SDL configures both with a CMake package and with the find_path/find_library fallback"
exit $fails
