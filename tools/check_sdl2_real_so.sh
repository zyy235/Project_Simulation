#!/usr/bin/env bash
# Cross-check every SDL2 symbol the Linux backend calls against the exports of a
# REAL libSDL2-2.0.so.0, because tools/sdl2_stub_include/SDL2/SDL.h is written by
# the same hand as the backend: a function invented there compiles, links in the
# audit and then fails on a real box. That is not hypothetical -- SDL_HasKeyboard()
# (SDL 3.2 only, absent from every SDL2 release) sat in backend_sdl2_gl3.cpp until
# this script caught it.
#
#   SDL2_SO=/path/to/libSDL2-2.0.so.0 bash tools/check_sdl2_real_so.sh
#
# Without SDL2_SO the script searches a few places a shipped Linux SDL2 turns up
# (game bundles included) and exits 0 with SKIP if there is none, so the other
# audits stay runnable on a machine with only Windows libraries.
set -u
cd "$(dirname "$0")/.." || exit 1

NM="${NM:-}"
if [ -z "$NM" ]; then
	for c in \
		"$HOME/AppData/Local/Android/Sdk/ndk"/*/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-nm.exe \
		"$HOME/AppData/Local/Android/Sdk/ndk"/*/toolchains/llvm/prebuilt/*/bin/llvm-nm \
		/usr/bin/nm /usr/bin/llvm-nm
	do
		[ -x "$c" ] && NM="$c" && break
	done
fi

EXPORTS="${TMPDIR:-/tmp}/plf_sdl2_exports.txt"

read_exports() { "$NM" -D --defined-only "$1" 2>/dev/null | awk '{print $NF}' | sort -u > "$EXPORTS"; }

# A Windows SDL2.dll is never a candidate: llvm-nm cannot read a PE, and even a PE
# export table would not answer the question this script asks -- what does the Linux
# library provide? Discovery used to accept "SDL2.dll" and take whatever the drive
# scan hit first, which on this machine is a PE with zero readable symbols. So each
# candidate now has to prove itself: ELF magic, a non-empty dynamic symbol table and
# SDL_CreateWindow inside it. Anything else is reported and skipped.
is_elf_so() {
	[ -f "$1" ] && [ "$(head -c 4 "$1" 2>/dev/null | od -An -tx1 | tr -d ' \n')" = "7f454c46" ]
}

pick_library() {
	local cand
	# one candidate per line, here-string (not a pipe) so the loop keeps the shell's
	# variables -- these paths carry spaces, so they are never word-split.
	while IFS= read -r cand; do
		[ -n "$cand" ] || continue
		if [ ! -f "$cand" ]; then echo "[sdl2so] not a file, skipped: $cand"; continue; fi
		if ! is_elf_so "$cand"; then echo "[sdl2so] not an ELF shared object, skipped: $cand"; continue; fi
		read_exports "$cand"
		if [ -s "$EXPORTS" ] && grep -qx SDL_CreateWindow "$EXPORTS"; then
			SO="$cand"
			return 0
		fi
		echo "[sdl2so] no usable SDL2 export table, skipped: $cand"
	done <<< "$1"
	return 1
}

SO="${SDL2_SO:-}"
if [ -n "$SO" ]; then
	if ! is_elf_so "$SO"; then
		echo "FAIL [sdl2so]: SDL2_SO=$SO is not an ELF shared object"
		exit 1
	fi
	if ! pick_library "$SO"; then
		echo "FAIL [sdl2so]: SDL2_SO=$SO does not export SDL_CreateWindow -- wrong file?"
		exit 1
	fi
else
	# Standard system locations first (cheap), then a bounded scan of the fixed
	# drives -- on a Windows box that is where someone else's Linux build has landed,
	# e.g. a game shipping the library next to its own binaries.
	candidates="$(ls /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so* /usr/lib64/libSDL2-2.0.so* \
		/lib/x86_64-linux-gnu/libSDL2-2.0.so* 2>/dev/null)"
	for root in /d /f /c; do
		[ -d "$root" ] || continue
		candidates="$candidates
$(find "$root" -maxdepth 6 -name 'libSDL2-2.0.so*' -type f -print 2>/dev/null | head -4)"
		if pick_library "$candidates"; then break; fi
		candidates=""
	done
fi

if [ -z "$SO" ] || [ ! -f "$SO" ]; then
	echo "SKIP: no libSDL2-2.0.so found (set SDL2_SO=/path/to/libSDL2-2.0.so.0)"
	exit 0
fi
if [ -z "$NM" ]; then
	echo "SKIP: no nm/llvm-nm available (set NM=...)"
	exit 0
fi
echo "[sdl2so] library : $SO"
echo "[sdl2so] reader   : $NM"
read_exports "$SO"
echo "[sdl2so] exports  : $(wc -l < "$EXPORTS") symbols"

SOURCES=(src/platform/backend_sdl2_gl3.cpp backends/imgui_impl_sdl2.cpp)

# Strip // comments so prose about a function we deliberately do not call is not
# mistaken for a call. Block comments are not stripped; none of them name an SDL_
# function today.
used_symbols() {
	local file="$1"
	sed 's://.*::' "$file" \
		| grep -oE '\bSDL_[A-Za-z0-9_]+\s*\(' \
		| tr -d ' (' \
		| sort -u
}

missing=0
total=0
for src in "${SOURCES[@]}"; do
	[ -f "$src" ] || { echo "FAIL [sdl2so]: $src is gone"; exit 1; }
	while read -r sym; do
		[ -n "$sym" ] || continue
		# SDL_main is defined here, never called into the library.
		[ "$sym" = "SDL_main" ] && continue
		total=$((total + 1))
		if ! grep -qx "$sym" "$EXPORTS"; then
			echo "MISSING from the real library: $sym  (used in $src)"
			missing=$((missing + 1))
		fi
	done < <(used_symbols "$src")
done

echo "[sdl2so] checked  : $total SDL_ calls"

# Self-test: plant a call to a function SDL2 does not have and require the check
# to report it. Without this a broken grep would print a green "0 missing".
PLANT="${TMPDIR:-/tmp}/plf_sdl2_plant.cpp"
sed 's://.*::' src/platform/backend_sdl2_gl3.cpp \
	| sed '0,/SDL_GetModState/s//SDL_HasKeyboard(\&SDL_GetModState/' > "$PLANT"
if used_symbols "$PLANT" | grep -qx SDL_HasKeyboard; then
	if grep -qx SDL_HasKeyboard "$EXPORTS"; then
		echo "FAIL [sdl2so]: self-test, $SO unexpectedly exports SDL_HasKeyboard"
		exit 1
	fi
	echo "[sdl2so] self-test: a planted SDL3-only call is reported, as it must be"
else
	echo "FAIL [sdl2so]: self-test, the planted call was not detected -- scanner is broken"
	exit 1
fi
rm -f "$PLANT"

if [ "$missing" -ne 0 ]; then
	echo "FAIL [sdl2so]: $missing SDL_ call(s) absent from $SO"
	exit 1
fi
echo "[sdl2so] source stage: every SDL_ call in the Linux backend exists in a real libSDL2"

# ---- stage 2: the same question asked of the compiled objects ---------------
# The grep above reads what the author typed. tools/check_posix_link.sh leaves
# behind the actual x86_64 ELF objects, whose undefined-symbol table is what a
# Linux linker really has to satisfy -- so a reference coming from a header
# macro or a template, one nobody wrote as a call, is caught here as well. The
# decision is made by the vendor library's export table, not by the hand-written
# manifest, which is the point: the manifest and the stub header were both
# written by the same hand as the backend, and that is exactly how
# SDL_HasKeyboard survived three audits.
LINK_OUT="${LINK_OUT:-${TMPDIR:-/tmp}/plf_link_gui}"
OBJ_TOTAL=0
OBJ_MISSING=0
if ! ls "$LINK_OUT"/*.o >/dev/null 2>&1; then
	echo "[sdl2so] object stage: SKIP -- no objects in $LINK_OUT (run tools/check_posix_link.sh first)"
else
	REFS="${TMPDIR:-/tmp}/plf_sdl2_objrefs.txt"
	"$NM" -u "$LINK_OUT"/*.o 2>/dev/null | grep -oE '\bSDL_[A-Za-z0-9_]+$' | sort -u > "$REFS"
	while read -r sym; do
		[ -n "$sym" ] || continue
		[ "$sym" = "SDL_main" ] && continue   # defined here, never pulled from the library
		OBJ_TOTAL=$((OBJ_TOTAL + 1))
		if ! grep -qx "$sym" "$EXPORTS"; then
			echo "MISSING from the real library: $sym  (undefined in $LINK_OUT)"
			OBJ_MISSING=$((OBJ_MISSING + 1))
		fi
	done < "$REFS"
	if [ "$OBJ_TOTAL" -lt 20 ]; then
		echo "FAIL [sdl2so]: object stage collected only $OBJ_TOTAL SDL_ references -- re-run tools/check_posix_link.sh, the objects in $LINK_OUT are not the current build"
		rm -f "$REFS"
		exit 1
	fi
	# The objects are whatever the last check_posix_link.sh run left behind, so
	# they can be older than the sources. Stage 1 above always reads the current
	# files; say out loud when stage 2 graded a stale snapshot instead of letting
	# it pass silently.
	newest_src=$(ls -t src/platform/backend_sdl2_gl3.cpp backends/imgui_impl_sdl2.cpp | head -1)
	newest_obj=$(ls -t "$LINK_OUT"/*.o | head -1)
	[ "$newest_src" -nt "$newest_obj" ] && \
		echo "[sdl2so] WARNING: $newest_src is newer than the objects ($newest_obj) -- re-run tools/check_posix_link.sh before trusting the object stage"
	# Counter-check on the matcher itself: a name that only exists in this script
	# must be reported absent, and a name the library certainly has must be found.
	if grep -qx "SDL_ZZZNotARealSymbolZZZ" "$EXPORTS"; then
		echo "FAIL [sdl2so]: the export matcher is broken (a fabricated symbol matched $SO)"
		rm -f "$REFS"
		exit 1
	fi
	if ! grep -qx "SDL_CreateWindow" "$EXPORTS"; then
		echo "FAIL [sdl2so]: the export matcher is broken (SDL_CreateWindow was not found in $SO)"
		rm -f "$REFS"
		exit 1
	fi
	# And on the extractor: one line of nm-shaped input naming a symbol the
	# library does not have has to arrive at the matcher as a reported miss.
	if ! printf '         U SDL_ZZZNotARealSymbolZZZ\n' | grep -oE '\bSDL_[A-Za-z0-9_]+$' \
		| { read -r probe; [ "$probe" = "SDL_ZZZNotARealSymbolZZZ" ] && ! grep -qx "$probe" "$EXPORTS"; }; then
		echo "FAIL [sdl2so]: object-stage extractor is vacuous"
		rm -f "$REFS"
		exit 1
	fi
	echo "[sdl2so] object stage: $OBJ_TOTAL undefined SDL_ references in $(ls "$LINK_OUT"/*.o | wc -l) objects, $OBJ_MISSING absent from the library"
	rm -f "$REFS"
	if [ "$OBJ_MISSING" -ne 0 ]; then
		echo "FAIL [sdl2so]: $OBJ_MISSING SDL_ symbol(s) the Linux link needs are not exported by $SO"
		exit 1
	fi
fi

echo "PASS [sdl2so]: every SDL_ reference -- typed in the backend and emitted in the objects -- exists in a real libSDL2"
