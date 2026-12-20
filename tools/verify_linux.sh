#!/usr/bin/env bash
# The acceptance test that this Windows box cannot run: configure, build and
# boot the SDL2 target on a real Linux machine, then prove that what got built
# is a Linux binary that finds a real SDL2.
#
# Run it from anywhere; it always works on the folder it lives in, so it can be
# copied straight out of the "Project Simulation" compile folder.
#
# Exit codes: 0 every stage passed, 1 a stage failed, 2 not a Linux box (the
# guard fires before anything is touched, so running this by accident on
# Windows or in WSL1 says so instead of half-configuring a build tree).
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

fails=0
step() { printf '\n=== %s ===\n' "$1"; }
ok()   { printf 'PASS  %s\n' "$1"; }
bad()  { printf 'FAIL  %s\n' "$1"; fails=$((fails + 1)); }

if [ "$(uname -s)" != Linux ]; then
	echo "not a Linux box: uname -s = $(uname -s)"
	echo "this script only checks the SDL2/Linux target; on Windows use BUILD_MANUAL.md section 1."
	exit 2
fi

step "0. the toolchain and the two packages"
for t in cmake g++; do
	command -v "$t" >/dev/null 2>&1 && ok "$t -> $(command -v "$t")" || bad "$t is not installed"
done
# pkg-config is how the CMake SDL branch finds SDL2, so a missing libsdl2-dev
# shows up as "requested module 'sdl2' not found" rather than a cryptic link error.
if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists sdl2; then
	ok "pkg-config sdl2 -> $(pkg-config --modversion sdl2)"
else
	bad "SDL2 development package missing (sudo apt install libsdl2-dev libgl-dev; Fedora: SDL2-devel mesa-libGL-devel)"
fi

step "1. configure (AUTO would already resolve to SDL, naming it keeps the log honest)"
rm -rf build
if cmake -S . -B build -DPLF_TARGET=SDL > /tmp/linux_cfg.log 2>&1; then
	ok "cmake configure"
	grep -iE "PLF_TARGET|backend" /tmp/linux_cfg.log | head -4
else
	bad "cmake configure | $(tail -5 /tmp/linux_cfg.log | tr '\n' ' ')"
fi

step "2. compile. -j2 because main.cpp is one 12,000-line translation unit"
# A bare -j uses every core, and several g++ processes compiling that one TU at
# once is how the Windows build ran out of memory. Two is slower and never
# swaps; raise it only if this box has the RAM to spare.
if [ $fails -eq 0 ]; then
	if cmake --build build -j 2 > /tmp/linux_build.log 2>&1; then
		ok "cmake --build"
	else
		bad "cmake --build | $(grep -m3 'error:' /tmp/linux_build.log | tr '\n' ' ')"
	fi
else
	echo "SKIP  compile | configure failed"
fi

step "3. the artifact must be an ELF, and linked against a real libSDL2"
exe=$(ls build/Project* 2>/dev/null | head -1)
exe=${exe:-build/ProjectSimulation}
if [ -f "$exe" ]; then
	magic=$(head -c 4 "$exe" | od -An -tx1 | tr -d ' ')
	if [ "$magic" = "7f454c46" ]; then
		ok "$exe is ELF ($(stat -c %s "$exe") bytes)"
	else
		bad "$exe is not an ELF (first 4 bytes $magic)"
	fi
	ldd "$exe" | grep -E "SDL2|libGL|libdl|not found" || bad "$exe has no SDL2 in its dependency list"
	if ldd "$exe" | grep -q "not found"; then
		bad "$exe has unresolved shared libraries"
	fi
else
	bad "no $exe"
fi

step "4. boot it. On a machine with no display, override DISPLAY or use 'weston --'"
if [ -f "$exe" ]; then
	# 25 seconds is long enough for load_fonts(), the first frame and one
	# autosave; the exit codes that matter are 124 (still running = it booted)
	# and anything else (crash on the first frame).
	timeout 25 "$exe" > /tmp/linux_run.log 2>&1
	rc=$?
	if [ $rc -eq 124 ]; then
		ok "ran 25 s until the timeout killed it (a crash would have exited on its own)"
	elif [ $rc -eq 0 ]; then
		ok "exited cleanly"
	else
		bad "exit code $rc | $(tail -5 /tmp/linux_run.log | tr '\n' ' ')"
	fi
	tail -3 /tmp/linux_run.log
else
	echo "SKIP  run | nothing was built"
fi

step "5. where the save went (SDL_GetPrefPath, never the current directory)"
pref="$HOME/.local/share/project-simulation/Project Simulation"
if [ -e "$pref" ]; then
	ok "$pref exists:"
	ls -l "$pref" | tail -4
else
	echo "NOTE  $pref does not exist yet - it appears once the game has saved at least once."
fi

step "6. the CJK fonts, because Chinese and Japanese render as '?' without them"
if fc-list 2>/dev/null | grep -qiE "noto.*cjk|wqy|source han"; then
	ok "a CJK font is installed: $(fc-list | grep -iE 'noto.*cjk|wqy|source han' | head -1)"
else
	bad "no CJK font found (sudo apt install fonts-noto-cjk) - zh/ja UI text will render as '?'"
fi

echo
if [ $fails -eq 0 ]; then
	echo "PASS: the Linux/SDL2 target configures, compiles, boots and links against a real libSDL2."
else
	echo "$fails stage(s) failed on Linux; see the FAIL lines above."
fi
exit $fails
