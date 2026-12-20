#!/usr/bin/env bash
# Link-completeness audit for the POSIX targets, on a machine that has no Linux:
#
#   bash tools/check_posix_link.sh              # SDL2 + OpenGL (Linux) build
#   MODE=headless bash tools/check_posix_link.sh # PLF_GUI=0 console build
#
# tools/check_posix_build.sh parses every unit with -fsyntax-only. Parsing cannot
# see a function that is declared in include/platform.h, called from main.cpp and
# never defined by the backend it is supposed to come from -- that is an undefined
# reference, and it only shows up when the linker runs. This script gets as close
# to a linker as a Windows box can, in two stages:
#
#   1. compile each unit all the way down to a real x86_64 object file with the
#      NDK's clang, then report every symbol the objects still want that none of
#      the objects provides, filtered to the ones that look like project code
#      rather than libc/libm/libstdc++/SDL2/GL;
#   2. feed those same objects to ld.lld -- the linker CMake would call -- with
#      --no-undefined, closing only the leftover system/SDL2/GL names with
#      --defsym stubs, and link a real ELF64 executable. A duplicate global
#      definition, a missing vtable or a bad relocation fails here and is
#      invisible to stage 1.
#      The script then links once more against an object that deliberately calls
#      an undefined plf:: function and requires that link to be refused, so the
#      check cannot rot into passing vacuously.
#
# What that proves: the object files of a target agree with each other and the
# linker accepts the whole set, so a `cmake --build` on Linux cannot fail on a
# missing plf:: definition or a duplicate symbol.
# What it cannot prove: that the ABI matches a real glibc/libstdc++/SDL2 (the
# objects here reference the NDK's libc++ names, and the SDL2/GL symbols are
# stubs, not the libraries), or that the program behaves once started.
# A real `cmake -S . -B build -DPLF_TARGET=SDL && cmake --build build` is still
# the final word.
set -uo pipefail
cd "$(dirname "$0")/.."
MODE=${MODE:-gui}
OUT=${OUT:-/tmp/plf_link_$MODE}

find_ndk() {
	if [ -n "${ANDROID_NDK_HOME:-}" ] && [ -d "$ANDROID_NDK_HOME" ]; then echo "$ANDROID_NDK_HOME"; return 0; fi
	for cand in "$HOME/AppData/Local/Android/Sdk"/ndk/* /opt/android-sdk/ndk/*; do
		[ -d "$cand" ] && echo "$cand"
	done | sort -V | tail -1
}
NDK=$(find_ndk)
[ -n "$NDK" ] || { echo "no NDK found (set ANDROID_NDK_HOME)" >&2; exit 1; }
for pre in windows-x86_64 linux-x86_64; do
	[ -x "$NDK/toolchains/llvm/prebuilt/$pre/bin/clang++" ] || [ -x "$NDK/toolchains/llvm/prebuilt/$pre/bin/clang++.exe" ] || continue
	BIN="$NDK/toolchains/llvm/prebuilt/$pre/bin"
	SYSR="$NDK/toolchains/llvm/prebuilt/$pre/sysroot/usr/include"
	break
done
[ -n "${BIN:-}" ] || { echo "no clang++ in $NDK" >&2; exit 1; }
exe() { [ -x "$BIN/$1.exe" ] && echo "$BIN/$1.exe" || echo "$BIN/$1"; }
CXX=$(exe clang++); NM=$(exe llvm-nm); FILT=$(exe llvm-cxxfilt)
LD=$(exe ld.lld); READELF=$(exe llvm-readelf)

# The unit list mirrors the SDL branch of CMakeLists.txt: the common sources plus
# the backend and the two imgui_impl_* files that branch pulls in.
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
DEFINES=(-DPLF_SDL2)
if [ "$MODE" = headless ]; then
	UNITS=(main.cpp src/platform/backend_stub.cpp
	       src/i18n/i18n.cpp src/i18n/lang_zh.cpp src/i18n/lang_ja.cpp
	       src/i18n/lang_fr.cpp src/i18n/lang_ui_extra.cpp src/i18n/lang_bulk.cpp
	       src/i18n/lang_todo_ach.cpp src/i18n/lang_todo_early.cpp
	       src/i18n/lang_todo_late.cpp src/i18n/lang_todo_ui.cpp)
	DEFINES=()
fi

mkdir -p "$OUT"
FLAGS=(-target x86_64-unknown-linux-gnu -std=c++20 -O0 -c -w
       "${DEFINES[@]}" -Iinclude -I. -Ibackends
       -Itools/sdl2_stub_include -Itools/sdl2_stub_include/SDL2
       -isystem "$SYSR/c++/v1" -isystem "$SYSR/aarch64-linux-android" -isystem "$SYSR")

fails=0
OBJS=()
for unit in "${UNITS[@]}"; do
	o="$OUT/$(echo "$unit" | tr '/.' '__').o"
	if ! "$CXX" "${FLAGS[@]}" "$unit" -o "$o" 2> "$OUT/err.txt"; then
		echo "FAIL compile $unit"; head -10 "$OUT/err.txt"; fails=$((fails + 1)); continue
	fi
	OBJS+=("$o")
done
[ "$fails" -eq 0 ] || { echo "FAIL: $fails unit(s) did not compile to an object" >&2; exit 1; }
echo "[$MODE] compiled ${#OBJS[@]}/${#UNITS[@]} units to x86_64 objects"

# extern-only: internal (static/anonymous) symbols cannot be missed by another TU.
"$NM" --defined-only --extern-only "${OBJS[@]}" | sed -E 's/^[0-9a-f]+ [A-Za-z] //' | sort -u > "$OUT/defined.txt"
"$NM" --undefined-only "${OBJS[@]}" | sed -E 's/^ *U +//' | sort -u > "$OUT/undefined.txt"
comm -23 "$OUT/undefined.txt" "$OUT/defined.txt" > "$OUT/unresolved.txt"
"$FILT" < "$OUT/unresolved.txt" > "$OUT/unresolved_demangled.txt"

# Everything the objects still want that no object defines, minus the symbols a
# real system (libc/libm/libstdc++) or an external library (SDL2/GL) provides.
# The precise rule: a facade function is declared in include/platform.h inside
# namespace plf, so any unresolved plf:: symbol is a backend that forgot to
# define something main.cpp calls -- exactly the bug this script was written to
# catch. The rest of the list goes to a file for eyeballing.
grep "^plf::" "$OUT/unresolved_demangled.txt" > "$OUT/project_unresolved.txt" || true
n=$(wc -l < "$OUT/project_unresolved.txt")
echo "[$MODE] $(wc -l < "$OUT/defined.txt") symbols defined, $(wc -l < "$OUT/unresolved.txt") left for the system libraries (full list: $OUT/unresolved_demangled.txt)"
if [ "$n" -gt 0 ]; then
	echo "FAIL [$MODE]: $n plf:: symbol(s) referenced but not defined by any object:"
	cat "$OUT/project_unresolved.txt"
fi

# ---- stage 2: the actual link editor ---------------------------------------
# The nm diff above compares sets; it cannot see two objects both strongly
# defining the same global, a missing vtable, or a bad relocation, and it never
# runs the thing that decides whether `cmake --build` succeeds. So hand the same
# objects to ld.lld, the linker CMake would use, and make it link for real.
#
# A Linux box would satisfy the leftover symbols from libc/libstdc++/SDL2/GL.
# Here each one is closed with --defsym=NAME=0, an absolute symbol of no
# particular type, so --no-undefined still has to be satisfied by the project's
# own objects for every symbol the project refers to. If ld.lld exits 0, the
# link graph of this target closes.
DEFSTAR=()
while read -r s; do
	[ -n "$s" ] && DEFSTAR+=("--defsym=$s=0")
done < "$OUT/unresolved.txt"
elf="$OUT/plf_$MODE.elf"
if ! "$LD" -m elf_x86_64 --no-undefined --entry=main "${DEFSTAR[@]}" \
       "${OBJS[@]}" -o "$elf" 2> "$OUT/lld_err.txt"; then
	echo "FAIL [$MODE]: ld.lld refused the link (this is what Linux would hit):"
	head -20 "$OUT/lld_err.txt"
	exit 1
fi
echo "[$MODE] linked $(basename "$elf"): $("$READELF" -h "$elf" | sed -n 's/^ *Machine: *//p'), $(wc -c < "$elf") bytes"

# Stage 2 is only worth anything if it can fail. Link the same set again with one
# extra object that calls a plf:: function nothing defines; the link MUST be
# refused. If it ever succeeds, --no-undefined has stopped biting and a missing
# backend definition would pass this script silently -- so that case is an error.
cat > "$OUT/probe.cpp" <<'PROBE'
namespace plf { long probe_missing(int); }
long plf_probe_entry() { return plf::probe_missing(0); }
PROBE
"$CXX" -target x86_64-unknown-linux-gnu -std=c++20 -O0 -c -w \
       -isystem "$SYSR/c++/v1" -isystem "$SYSR/aarch64-linux-android" -isystem "$SYSR" \
       "$OUT/probe.cpp" -o "$OUT/probe.o" || { echo "FAIL [$MODE]: probe.cpp did not compile" >&2; exit 1; }
if "$LD" -m elf_x86_64 --no-undefined --entry=main "${DEFSTAR[@]}" \
        "${OBJS[@]}" "$OUT/probe.o" -o "$OUT/probe.elf" 2> "$OUT/lld_probe.txt"; then
	echo "FAIL [$MODE]: the self-test linked -- an undefined plf:: symbol is not being caught" >&2
	exit 1
fi
grep -q "undefined symbol: plf::probe_missing" "$OUT/lld_probe.txt" || {
	echo "FAIL [$MODE]: ld.lld rejected the self-test for the wrong reason:" >&2
	head -5 "$OUT/lld_probe.txt" >&2; exit 1; }
echo "[$MODE] self-test: a fabricated undefined plf:: symbol is refused by the linker, as it must be"

# ---- stage 3: what a real Linux box actually has to provide -----------------
# --defsym closes a name without checking that any library exports it, so a
# successful link proves the project's own graph closes -- not that libsdl2-dev
# has the function. Split the leftovers by provider and keep each half as a
# manifest: on a real box, `nm -D --defined-only /usr/lib/x86_64-linux-gnu/libSDL2.so`
# (and libGL.so) has to cover every line of these two files.
#
# Every manifest name is also required to be declared by tools/sdl2_stub_include,
# the only SDL2/GL header this compile can see. A name called but never declared
# would mean the call site invented an API the stub does not model, and the stub
# and a real SDL2 would then disagree with nothing here noticing. The check is a
# function and is probed in both directions -- one fabricated name must be
# reported, two real ones must not be. (An earlier revision of this stage had a
# literal backspace inside its grep pattern: it called all 31 SDL names missing,
# and still exited 0 because the terminal PASS only looked at the plf:: count.)
sed -E 's/^_+//' "$OUT/unresolved.txt" | sort -u > "$OUT/plain_names.txt"
grep -E '^SDL_' "$OUT/plain_names.txt" > "$OUT/linux_sdl2_symbols.txt" || true
grep -E '^(gl[A-Z]|GLU_|glfw)' "$OUT/plain_names.txt" > "$OUT/linux_gl_symbols.txt" || true
sdl_n=$(wc -l < "$OUT/linux_sdl2_symbols.txt")
gl_n=$(wc -l < "$OUT/linux_gl_symbols.txt")
if [ "$MODE" = "gui" ] && [ "$sdl_n" -eq 0 ]; then
	echo "FAIL [$MODE]: no SDL_* symbol in the leftovers -- the filter stopped matching, so this stage proves nothing"
	fails=$((fails + 1))
fi

undeclared() { # <manifest> -> one line per name tools/sdl2_stub_include never declares
	while read -r sym; do
		[ -n "$sym" ] || continue
		grep -rqw -- "$sym" tools/sdl2_stub_include/ || echo "$sym"
	done < "$1"
}

# the probe runs before the real manifests, so a broken pattern cannot hide behind
# a manifest that happens to be empty (headless mode has none at all).
printf 'SDL_ThisNameDoesNotExist\n' > "$OUT/decl_probe_bad.txt"
printf 'SDL_CreateWindow\nglClear\n' > "$OUT/decl_probe_good.txt"
undeclared "$OUT/decl_probe_bad.txt" > "$OUT/decl_probe_bad_hits.txt"
undeclared "$OUT/decl_probe_good.txt" > "$OUT/decl_probe_good_hits.txt"
if [ "$(wc -l < "$OUT/decl_probe_bad_hits.txt")" -ne 1 ] || [ "$(wc -l < "$OUT/decl_probe_good_hits.txt")" -ne 0 ]; then
	echo "FAIL [$MODE]: the stub-header declaration check is vacuous (fabricated name reported: $(wc -l < "$OUT/decl_probe_bad_hits.txt")/1, real name wrongly reported: $(wc -l < "$OUT/decl_probe_good_hits.txt")/0)" >&2
	exit 1
fi
echo "[$MODE] declaration check self-probed: an invented SDL_ name is reported, SDL_CreateWindow and glClear are not"

# Missing file is an error, not a silently empty loop: an earlier revision spelled
# the SDL2 half linux_sdl_symbols.txt here, checked nothing, and still said
# "every one declared".
check_manifest() { # <symbols-file> <undeclared-file>
	[ -f "$OUT/$1" ] || { echo "FAIL [$MODE]: $1 was never written -- the declaration check has nothing to grade" >&2; exit 1; }
	undeclared "$OUT/$1" > "$OUT/$2"
	while read -r sym; do
		[ -n "$sym" ] || continue
		echo "FAIL [$MODE]: $sym is referenced by the objects but declared nowhere in tools/sdl2_stub_include"
	done < "$OUT/$2"
	fails=$((fails + $(wc -l < "$OUT/$2")))
}
check_manifest linux_sdl2_symbols.txt linux_sdl2_undeclared.txt
check_manifest linux_gl_symbols.txt linux_gl_undeclared.txt

# ---- stage 3b: does CMakeLists.txt promise what the manifest asks for? -------
# The manifest says what a Linux box has to provide; the SDL branch of
# CMakeLists.txt is where those libraries get promised. Cross-check the two, or a
# `cmake --build` there fails with an undefined reference nothing here predicted.
# This is what caught dlopen/dlsym/dlclose: backends/imgui_impl_opengl3.cpp calls
# them, --defsym shut the linker up about them, and glibc only folded libdl into
# libc at 2.34 -- Ubuntu 20.04 and Debian 11 (glibc 2.31) still need -ldl, which
# the link line did not have.
# Comment lines are dropped on purpose: a paragraph that merely *mentions* -ldl
# must not satisfy a check whose job is to notice that nothing links it.
sed -n '/STREQUAL "SDL"/,/^else()/p' CMakeLists.txt | grep -v '^[[:space:]]*#' > "$OUT/cmake_sdl_branch.txt"
if [ ! -s "$OUT/cmake_sdl_branch.txt" ]; then
	echo "FAIL [$MODE]: the PLF_TARGET=SDL branch could not be extracted from CMakeLists.txt -- the provider check would grade nothing" >&2
	exit 1
fi
grep -E '^dl' "$OUT/plain_names.txt" > "$OUT/linux_dl_symbols.txt" || true
dl_n=$(wc -l < "$OUT/linux_dl_symbols.txt")

group_missing() { # <symbol-count> <ERE> -> success when a non-empty group is unmatched
	[ "$1" -gt 0 ] || return 1
	grep -Eq "$2" "$OUT/cmake_sdl_branch.txt" && return 1
	return 0
}
require_link() { # <group label> <symbol-count> <ERE the SDL branch must contain>
	if group_missing "$2" "$3"; then
		echo "FAIL [$MODE]: $1 symbols are referenced ($2 of them) but the SDL branch matches none of /$3/"
		fails=$((fails + 1))
	fi
}
# probe all three branches of group_missing before trusting it with the real groups
group_probe_ok=1
group_missing 1 "SDL_ZZZNothingLinksThisZZZ" || group_probe_ok=0
group_missing "$sdl_n" "SDL2|sdl2" && group_probe_ok=0
group_missing 0 "SDL_ZZZNothingLinksThisZZZ" && group_probe_ok=0
if [ "$group_probe_ok" != 1 ]; then
	echo "FAIL [$MODE]: group_missing is vacuous -- one of its three branches (non-empty+unmatched must report, non-empty+matched must not, empty must not) is wrong" >&2
	exit 1
fi
echo "[$MODE] provider check self-probed: an unmatched group is reported, a matched one and an empty one are not"

require_link "SDL2" "$sdl_n" "SDL2|sdl2"
require_link "OpenGL" "$gl_n" "PRIVATE GL([^A-Za-z0-9_]|$)|OpenGL::GL"
require_link "libdl" "$dl_n" "CMAKE_DL_LIBS|PRIVATE dl([^A-Za-z0-9_]|$)"
if [ "$MODE" = "gui" ] && [ "$fails" -eq 0 ]; then
	echo "[$MODE] providers: $sdl_n SDL2 + $gl_n OpenGL + $dl_n libdl symbols, and the SDL branch of CMakeLists.txt links all three groups"
fi
if [ "$MODE" = "gui" ]; then
	cp "$OUT/linux_sdl2_symbols.txt" linux_link_sdl2.txt
	cp "$OUT/linux_gl_symbols.txt" linux_link_gl.txt
	cp "$OUT/linux_dl_symbols.txt" linux_link_dl.txt
	if [ "$fails" -eq 0 ]; then
		echo "[$MODE] manifest for the Linux box: $sdl_n SDL2 symbols (linux_link_sdl2.txt) + $gl_n OpenGL symbols (linux_link_gl.txt) + $dl_n libdl symbols (linux_link_dl.txt), every one declared by tools/sdl2_stub_include"
	fi
fi

if [ "$n" -eq 0 ] && [ "$fails" -eq 0 ]; then
	echo "PASS [$MODE]: $(wc -l < "$OUT/defined.txt") symbols defined, $(wc -l < "$OUT/unresolved.txt") stubbed as system-supplied, ld.lld links the whole set with --no-undefined"
else
	echo "FAIL [$MODE]: link audit is not clean ($n undefined plf:: symbol(s), $fails further issue(s) -- see the FAIL lines above)" >&2
	exit 1
fi
exit 0
