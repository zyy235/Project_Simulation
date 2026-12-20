# Build manual — Project Simulation

Everything here is what the three build paths actually consume today; the
longer verification log lives in `README_PORT.md` (Chinese).

- One translation unit holds the game and the whole UI: `main.cpp`.
- Everything that touches an OS goes through the `plf::` facade in
  `include/platform.h`; exactly one `src/platform/backend_*.cpp` defines it.
  A backend file also self-guards on its own macros, so picking the wrong one
  compiles to nothing instead of confusing you with link errors.
- Dear ImGui is vendored, so there is no dependency to download for the UI.

The platform is chosen by the `PLF_TARGET` cache variable:
`AUTO | WINDOWS | SDL | ANDROID | HEADLESS`. `AUTO` follows the compiler
(Windows -> `WINDOWS`, Linux -> `SDL`, Android toolchain -> `ANDROID`), so you
only need to set it when you want a headless build or an explicit override.

---

## 1. Windows

### 1.1 With CLion (recommended)

1. `File > Open` the folder that contains `CMakeLists.txt`. CLion reads the
   project, configures it and shows `Project Simulation: platform backend = WINDOWS`
   in the CMake output.
2. `File > Settings > Build, Execution, Deployment > CMake` — for the profile
   you use, add `-DPLF_TARGET=AUTO` only if you want to be explicit. Nothing
   else is required: the default profile builds the Win32 + DX11 backend.
3. Pick the `ProjectSimulation` run configuration and press Build. The binary
   lands in `cmake-build-debug/Project Simulation - The Ephemeral Assurance.exe`
   (12/7 item 19: `CMakeLists.txt` sets that `OUTPUT_NAME` only inside
   `if(NOT ANDROID)`, so the Android target stays `libmain.so`).
4. Run **from that build directory**, never from the repository root: the game
   reads and writes `save1.txt` / `options.txt` relative to its working
   directory, and CMake's POST_BUILD step has already copied the assets next to
   the exe. Running the root copy overwrites the save in the checkout.

Toolchain: any MinGW-w64 whose g++ accepts `-std=c++20` (this repo was verified
with TDM-GCC 10.3.0). MSVC works too — see 1.3.

If the IDE build stops with `cc1plus.exe: out of memory allocating 65536
bytes` and no `error:` line anywhere, that is the machine, not the source:
CLion starts one g++ per core and `main.cpp` alone wants about a gigabyte. Open
CLion's own terminal (Alt+F12) and cap the jobs —
`cmake --build cmake-build-debug -j 2` — or export
`CMAKE_BUILD_PARALLEL_LEVEL=2` before starting CLion.

### 1.1a Pure Windows batch build (no Dev-C++)

Run `compile.bat` from a Windows command prompt. It uses
`F:\Dev-Cpp\MinGW64\bin\g++.exe`, compiles every translation unit one at a time,
builds the version resource, and links **`Project Simulation - The Ephemeral
Assurance.exe`** in the project folder (line 42). It runs `tools/bump_build.py`
first, so the executable and the Dev-C++ project share an automatically
incremented build stamp. No CMake, make, Bash or Dev-C++ IDE is required.

`Makefile.win` does the same thing through the phony `bump_build` target
(line 90), and the stamp is taken before the link rather than after it. A build
that fails at the link therefore consumes its number: the pair 1.2.0.1467 and
1.2.0.1468 in the port log is one retry after `ld.exe: cannot open output file
... Permission denied`, not two binaries. A gap in the stamp sequence means a
build was thrown away, never that one was skipped.

### 1.2 Command line, three flavours

```sh
# CMake
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_MAKE_PROGRAM=<mingw>/bin/mingw32-make.exe
cmake --build build -j 8
build/"Project Simulation - The Ephemeral Assurance.exe"

# or the plain makefile, same source list, no CMake
mingw32-make -f Makefile.win

# or one shell script, same source list, no CMake and no make either
./compile_exe.sh
```

`compile_exe.sh` is the one to hand somebody who only has a MinGW-w64 and this
folder. It takes no arguments (`--clean` throws the objects away first,
`--strict` adds `-Wall -Wextra` the way `Makefile.win` does and builds into its
own `build_obj_strict/`, so a plain build cannot report its objects up to date
and silently link an unstrict binary), finds `g++` by
looking in `$MINGW_BIN`, `D:\MinGW64\bin` and then `PATH`, writes every object
into `build_obj/`, and links `Project Simulation - The Ephemeral Assurance.exe`
(`BIN` on line 81) in the project directory
with the same library list as the makefile. It compiles strictly one
translation unit at a time — see the paragraph below for why that is the
default here rather than an option — and prints `PASS: Project Simulation - The
Ephemeral Assurance.exe built in N s` when the link succeeded, or the compiler's own first 40 lines of
the unit that failed. `tools/bump_build.py` runs first, so the build stamp
inside the `.exe` still identifies the binary that was just linked; without
`python` on `PATH` the script says so and keeps the old stamp.

Measured on this machine (g++ 10.3.0 tdm64, 14 units): `--clean` 101 s, a
no-change re-run 6 s (every unit reports `up to date`, only the link runs),
`--strict --clean` 94 s with zero warnings. The 1.2.0.1358 `.exe` is 7,078,470
bytes and starts normally from a scratch folder; the 1.2.0.1468 `.exe` built on
2026-12-18 is 7,861,582 bytes, the 1.2.0.1479 `.exe` built on 2026-12-19 is
7,932,751, the 1.2.0.1488 `.exe` linked that evening is 7,995,562 and the
1.2.0.1489 close-out link is 7,997,094, the 1.2.0.1491 items 61-62 link is
7,998,126 and the 1.2.0.1493 item 61 close-out link is 7,999,724, the 1.2.0.1497
Insanity-vertex link is 8,009,792, the 1.2.0.1506 item 31 link is 8,013,416, the
1.2.0.1508 items 63-68 link is 8,014,716 — the 1.2.0.1507 link between them (8,015,422)
carried the temporary wrap-edge probe and was never shipped — and the
1.2.0.1512 items 1-15 plus patch P1-P6 link is 8,028,778; the 1.2.0.1511 number was
consumed by a run that died compiling `src/i18n/lang_todo_ui.cpp` and never linked, which
is the standing behaviour described below.
The growth
being the translation tables,
the Ellighter ladder and the Condense layer rather than the toolchain. Both links
ran through `Makefile.win` at `-j1`, which is the standing recipe on this box —
`-j4` and up die in `cc1plus` on the big units (the `-j` paragraph below) — and
each stamped its own resource, so `FileVersion` now reads `1.2.0.1512` in
`Project_Simulation_private.h:8,14,21` and in `Project_Simulation_private.rc`.
One link served the whole 50-item batch: `bump_build` runs as part of that link,
so a build that fails to link consumes its number and nothing else raises the
stamp. The 1489, 1491 and 1493 links each logged 168 warnings and 0 errors, 142 of them
`-Wmissing-field-initializers` in the number scaffolding.

`-j 8` is the fast option, not the safe one. g++ wants roughly a gigabyte per
job on `main.cpp`, and on a machine that is already busy the parallel compile
stops with `cc1plus.exe: out of memory allocating 65536 bytes` on an ImGui
unit — no `error:` line anywhere, which reads like a source break until you
look for "out of memory". Lower the job count (`-j 2`, then `-j 1`) before
touching anything else; the same tree that fails at `-j 4` builds clean at
`-j 2` a minute later.

A link must not start before `main.cpp` finishes compiling. On 2026-12-20 the 1.2.0.1507 link
ran while the compiler was still on `main.cpp`, so `build_obj/main.o` was the previous
revision's object and the `.exe` mixed old code with the new translation tables. Nothing
complained — the gate is green and the resource stamp is correct — and three unrelated fixes
looked like three failed fixes. `compile.bat` runs its units in order for a reason: if you
start the link yourself, wait for the compile to exit, and only then read the `.exe`.

### 1.3 MSVC

```sh
cmake -S . -B build_msvc            # CMake picks Visual Studio by default
cmake --build build_msvc --config Release
build_msvc/Release/"Project Simulation - The Ephemeral Assurance.exe"
```

`CMakeLists.txt` adds `/utf-8` (the sources contain literal UTF-8 translation
tables), links `d3dcompiler` or `d3dcompiler_47` depending on the compiler, and
uses `/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup` so MSVC behaves like MinGW's
`-mwindows` (no console behind the window).

### 1.4 Dev-C++ (`Project Simulation.dev`)

Dev-C++ 5.11 is installed at `F:\Dev-Cpp` and its bundled compiler is TDM-GCC
10.3.0, so this project file is built in the IDE itself, not only replayed.
Open `Project Simulation.dev` and press F11: that compiles the project and then
runs the exe. The file lists the 14 Windows translation units plus 7 headers
(21 units - the `.rc` is deliberately *not* one of them, see below), each
source with an explicit build command that writes its `.o` flat into the
project directory, which is what `ObjectOutput=.` makes the IDE link.
Since the 12/7 batch the file pins the release binary name in
`OverrideOutputName=` and `OriginalFilename=` (lines 22 and 47), both
`Project Simulation - The Ephemeral Assurance.exe`.

`python tools/check_dev_project.py` checks the file against the rest of the
Windows recipe; add `--build` to replay it (compile every unit and link, in a
scratch copy under `%TEMP%\devcheck\tree`).

Four fields are load-bearing, and every one of them was learned from the
makefile the IDE generated for this project rather than from the format's
documentation:

- `[Project] Libs=` is the "directories when searching for libraries" box: the
  IDE emits every entry as `-L"<entry>"`. The import libraries therefore do
  not belong there - as `-lole32` they turn into `-L"-lole32"` and nothing
  links. They live in `Linker=` instead.
- `[Project] Linker=` is the "commands when linking" box and is emitted
  verbatim, so it carries `-lole32 ... -mwindows`. It must carry **no** object
  files: the units already contribute theirs, and the same `.o` twice is a
  hard `multiple definition` from ld.
- `Project_Simulation_private.rc` may only be named by `PrivateResource=`.
  Listed as a unit as well, the IDE writes `#include
  "Project_Simulation_private.rc"` into that very script - a recursive include
  that stops windres (tech_document.txt 11/9 item 51).
- `[VersionInfo]` must equal the `VER_*` defines in
  `Project_Simulation_private.h`. With `IncludeVersionInfo=1` the IDE
  regenerates that header and the `.rc` from its own copy of the numbers, so a
  stale block silently resets the stamp `tools/bump_build.py` owns - the file
  sat at `1.1.0.1031` through the whole 1.2.0 line. `AutoIncBuildNr=1` is
  deliberate: the IDE writes its own makefile and never runs `bump_build`, so
  in this path the counter can only come from Dev-C++; keeping the block in
  step makes it continue from the current number instead of restarting.

Two more effects of letting the IDE drive are worth knowing: it injects
`-Wall -Wextra` itself (from `CompilerSettings=`), so repeating them in
`CppCompiler=` only doubles them, and its compiler set adds its own
`-std=c++14` and a few `-l` flags before the project's - the later
`-std=c++20` wins, so the build is fine but the generated makefile is noisy.
And building there **overwrites `Makefile.win`**: the generated copy has no
`bump_build` target and no `src/i18n/*.o` rules, which `tools/hyper_check.sh`
and `tools/release_probe.sh` ask for by name. Restore it with
`git checkout -- Makefile.win` after an IDE build.

One requirement to know before you try it: the flags are
`-std=c++20 -O2 -Wall -Wextra -Iinclude -I. -fmax-include-depth=1000`, and
`-std=c++20` needs **GCC 10 or newer**. The `Real` / `Number` comparison layer
uses the three-way comparison operator (`std::partial_ordering operator<=>`,
`main.cpp:324`, `main.cpp:471`, `main.cpp:1204-1215`), which GCC first provides
in 10.1. Stock Dev-C++ bundles TDM-GCC 6.3 / 9.2: it rejects the value
`-std=c++20` outright, and `-std=c++2a` on those compilers still has no `<=>`,
so switching the flag is not a way forward. The only way is

- Options > General / the compiler set -> point Dev-C++ at a MinGW-w64 whose
  `g++ --version` is 10 or above. The one installed here is
  `F:\Dev-Cpp\MinGW64` (TDM64 GCC 10.3.0), which is why the project builds.

The `.dev` also expects `imgui_impl_win32.h` / `imgui_impl_dx11.h` to be
reachable from `-I.`, which is why copies of the backend headers sit in the
project root as well as in `backends/` — the same thing `Makefile.win` relies
on (`INCLUDES = -Iinclude -I.`). Delete the root copies and the Dev-C++ build
fails on `src/platform/backend_win32_dx11.cpp:29`.

Verified in the IDE, not only replayed. On 2026-11-13 Dev-C++ 5.11 opened this
project file, showed all 21 units in the manager tree, compiled
`Project_Simulation_private.rc` once the self-include went away, and rewrote
`Makefile.win`; running that generated makefile with `F:\Dev-Cpp\MinGW64\bin`
on PATH links `Project Simulation.exe` - 6,102,058 bytes, version resource
`1.2.0.1072`.

`tools/check_dev_project.py --build` covers the same ground without the IDE: it
parses the `.ini`-style file, expands `_@@_` in `CppCompiler=` into
`$(CXXFLAGS)`, substitutes `$(CPP)` / `$(WINDRES)` in each unit's `BuildCmd`,
compiles every unit in a scratch copy of the tree, runs windres on
`PrivateResource=` and links the object list derived from the units. The replay
link line is built the way the IDE builds it: the derived objects, then one
`-L` per non-empty `Libs=` entry, then `Linker=` verbatim - an earlier replay
dropped `Linker=` and passed an empty argument when `Libs=` was blank, which is
why it reported `g++.exe: error: : No such file or directory` on a project file
that builds in the IDE. Last replayed 2026-11-21: 14 units plus the resource OK,
6,820,258 bytes - the same size as `compile_exe.sh`'s binary in the repo root.

### 1.5 What you need installed

MinGW-w64 **or** Visual Studio 2019+ with the C++ workload and the Windows 10
SDK. DirectX 11 headers ship with the SDK; no other library.

---

## 2. Linux (SDL2 + OpenGL 3)

```sh
sudo apt install build-essential cmake libsdl2-dev libgl-dev
# Fedora: SDL2-devel mesa-libGL-devel
cmake -S . -B build -DPLF_TARGET=SDL
cmake --build build -j
./build/Project\ Simulation\ -\ The\ Ephemeral\ Assurance
```

Or let `bash tools/verify_linux.sh` run all of it and grade the result: it checks
the toolchain and `pkg-config sdl2`, configures `PLF_TARGET=SDL`, builds with
`-j 2`, proves the artifact starts with the ELF magic (the same test correctly
rejects a `Project Simulation.exe`, which starts with `MZ`), lists its `ldd`
dependencies, boots it for 25 seconds under `timeout` (a crash exits on its own;
surviving to the timeout counts as a boot), reports where `SDL_GetPrefPath()`
put the save and looks for a CJK font. It refuses to do anything when `uname -s`
is not Linux, exiting 2 before it can delete or configure a build tree, so
running it by accident on Windows is harmless. Save your own progress before
step 4 if the game will autosave over a save you care about.

- `backends/imgui_impl_sdl2.cpp` is vendored in the repo, so SDL2 is the only
  external package besides OpenGL.
- CJK text: `consola.ttf` has no CJK glyphs, so `load_fonts()` picks the first
  file that exists from a candidate list (`/usr/share/fonts/.../NotoSansCJK-Regular.ttc`
  and friends). Install `fonts-noto-cjk`; without it Chinese and Japanese
  render as `?`.
- Saves and `options.txt` go to `SDL_GetPrefPath()`, i.e.
  `~/.local/share/project-simulation/Project Simulation/`.
- In CLion this is just the same project on a Linux machine: no extra CMake
  variable is needed because `AUTO` resolves to `SDL`.
- Any SDL2 release works, but **no SDL3 API**. The two are easy to mix by
  accident — `SDL_HasKeyboard()` is SDL 3.2 and is not in any SDL2 build, and
  it compiled and "linked" here until a real `libSDL2-2.0.so` said otherwise.
  `bash tools/check_sdl2_real_so.sh` (with `SDL2_SO=` pointing at a shipped
  `libSDL2-2.0.so.0`) checks two lists against that library's export table: the
  `SDL_` calls written in the Linux backend, and the undefined `SDL_` symbols in
  the x86_64 objects left by `tools/check_posix_link.sh` — the latter is what a
  real linker has to satisfy, so a reference produced by a macro or a template
  is caught too. Either stage refuses a name SDL2 does not have.
- Run without `SDL2_SO=` the script finds the library itself, and only accepts
  ELF shared objects: each candidate has to carry the `\x7fELF` magic, a
  non-empty dynamic symbol table and `SDL_CreateWindow` inside it, otherwise it
  is reported and skipped (`SDL2.dll` is a PE, `llvm-nm` reads nothing from it,
  and a Windows export table would not answer the question anyway). An explicit
  `SDL2_SO=` that fails those checks is a hard FAIL, never a silent SKIP.

Status: the sources compile clean and the link line is audited by
`tools/check_posix_link.sh`, which builds the real objects with the NDK
clang, links them with `ld.lld -m elf_x86_64 --no-undefined` and produces an
ELF, then checks that every leftover symbol group (SDL2 / OpenGL / libdl) is
declared by `tools/sdl2_stub_include/` and linked by the `PLF_TARGET=SDL`
branch of `CMakeLists.txt`; `tools/check_sdl2_real_so.sh` adds the step the
stub cannot provide by cross-checking the 30 SDL2 symbols against a genuine
Linux `libSDL2-2.0.so.0`. **A `cmake --build` and a run on a real Linux box
have not been done** — this machine has no Linux (`wsl.exe -l` reports no
installed distribution, and installing one plus `libsdl2-dev` needs the network
that is not available here). Treat the first real run as the remaining
acceptance test, and run it as `bash tools/verify_linux.sh` so the answer is one
exit code rather than something to eyeball.

---

## 3. Android (NativeActivity + EGL + GLES3, no SDL)

### 3.1 Fastest path: the two shell scripts, no Gradle, no network

They need only the SDK/NDK that Android Studio already installed
(`ANDROID_NDK_HOME` / `ANDROID_HOME` override the autodetection):

```sh
ABI=x86_64 bash tools/build_android.sh   # -> build_android/lib_x86_64/libmain.so
ABI=x86_64 bash tools/build_apk.sh       # -> build_apk/ProjectSimulation-debug.apk
adb install -r -g build_apk/ProjectSimulation-debug.apk
adb shell am start -n com.projectsimulation/.MainActivity
```

`ABI=arm64-v8a` in both commands gives the device build (it is also the default
when `ABI=` is left unset, and an arm64-only `native-code:` list does not match
the x86_64 emulator, so a test run there needs the variable spelled out).
`build_apk.sh` runs
aapt2, javac, d8, zipalign and apksigner, so it needs a JDK on PATH.

### 3.2 Gradle

`android/` is a NativeActivity project (`com.projectsimulation/.MainActivity`,
`android.app.NativeActivity`, `libmain.so`). Point it at the NDK through
`android/local.properties` and build `:app:assembleDebug` as usual.

### 3.3 CMake directly (what Gradle drives)

```sh
cmake -S . -B build_android -DPLF_TARGET=ANDROID -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24
cmake --build build_android -j
```

### 3.4 UI notes worth knowing before you change layout code

`plf::touch_ui()` is hardcoded true in `src/platform/backend_android_native.cpp`
and false on the other backends; the UI branches on that predicate, never on a
platform macro. `UX(d)` scales from the **short** viewport edge, which is why a
portrait phone and a landscape tablet disagree about how many cards fit.
The phone list is Antimatter Dimensions style: one card per line, full width,
each Buy button on the line below its text — see `README_PORT.md` §3.5.

To reproduce the desktop check without a phone, drag the Windows window narrow:
below one `UX(300)` per row the same stacked branch runs.

---

## 4. Headless / console build

```sh
cmake -S . -B build_console -DPLF_TARGET=HEADLESS
cmake --build build_console -j
```

`src/platform/backend_stub.cpp` answers the facade, `main.cpp` skips the GUI
half (`#if PLF_GUI`). Used by the POSIX syntax/link audits on a machine with no
display.

### 4.1 `tools/hyper_check.sh` — the `^` / `^~` / `^~~` operators

```sh
bash tools/hyper_check.sh      # Windows + MinGW only; prints SKIP elsewhere
```

The game exposes the hyper-operation tower as operators — `a ^ b` is
`a.pow(b)`, `a ^~ b` is `a.dilate(b)` and `a ^~~ b` is `a.tetrate(b)`. The
requested `a^^b` spelling cannot compile (C++ has no `^^` token and
`[over.unary]` forbids overloading a unary `operator^`), so each extra level is
spelled with one `~`: `a ^ ~b` parses as `a ^ (~b)`, unary `operator~` tags the
right-hand operand with the rung, binary `operator^` runs it. Both operands must
be `Number` — `a ^ ~2` would fold to `a ^ (-2)`. See the comment at
`main.cpp:1486-1519`. `tools/hyper_check.cpp` reaches the operators without a window
by `#define main plf_game_main_unused` and `#include`-ing `main.cpp`, so the
test `main()` sees the file-local `NumHyper`, the operators and `N2S()`.

The wrapper builds the 13 support objects with `mingw32-make -f Makefile.win`
(deliberately not `main.o`, which would collide with the test's own `main`),
links the test **without** `-mwindows` so it stays a console program, and runs
it from a temporary directory — `plf::data_path()` is cwd-relative on Windows,
so a stray `save1.txt` must never land in the checkout. It leaves those 13 `.o`
files in the tree, which are ordinary build products and safe to delete.
It asserts the three
operators match their methods, that `dilate` and `tetrate` are the identity
below their thresholds (10 and 10^10, which is what pins Beta Decay's matter),
that the rungs order strictly above them, and that a planted mismatch is
reported. Current run:

```
PASS [hyper]: ^, ^~ and ^~~ match pow, dilate and tetrate
```

---

## 5. Files to upload to the repository

### 5.1 Required to compile

| Path | Why |
| --- | --- |
| `CMakeLists.txt` | the supported entry point for all four targets |
| `Makefile.win` | direct MinGW build, kept in sync with CMake |
| `compile_exe.sh` | MinGW build with neither CMake nor make (section 1.2) |
| `main.cpp` | game + UI, the whole application |
| `include/platform.h` `include/i18n.h` `include/game_hooks.h` | the facades |
| `src/platform/backend_win32_dx11.cpp` | Windows backend |
| `src/platform/backend_sdl2_gl3.cpp` | Linux/SDL backend |
| `src/platform/backend_android_native.cpp` | Android backend |
| `src/platform/backend_stub.cpp` | headless backend |
| `src/i18n/i18n.cpp` | translation lookup |
| `src/i18n/lang_zh.cpp` `lang_ja.cpp` `lang_fr.cpp` `lang_ui_extra.cpp` `lang_bulk.cpp` `lang_todo_ach.cpp` `lang_todo_early.cpp` `lang_todo_late.cpp` `lang_todo_ui.cpp` | the four-language tables |
| `imgui.cpp` `imgui_draw.cpp` `imgui_tables.cpp` `imgui_widgets.cpp` | vendored ImGui core |
| `imgui.h` `imgui_internal.h` `imconfig.h` `imstb_rectpack.h` `imstb_textedit.h` `imstb_truetype.h` | ImGui headers |
| `backends/imgui_impl_win32.cpp/.h` `imgui_impl_dx11.cpp/.h` | Windows backends |
| `backends/imgui_impl_sdl2.cpp/.h` `imgui_impl_opengl3.cpp` `imgui_impl_opengl3_loader.h` | SDL/GL backend (vendored, no upstream fetch) |
| `backends/imgui_impl_android.cpp` `imgui_impl_android.h` | Android backend |
| `Project_Simulation_private.rc` `Project_Simulation_private.h` | Windows icon/version resource |
| `android/` (minus `.gradle/`, `local.properties`) | the Gradle project |
| `tools/build_android.sh` `tools/build_apk.sh` | the no-Gradle Android pipeline |
| `Project Simulation.dev` | the Dev-C++ project (section 1.4) |
| `tools/check_dev_project.py` | checks and replays that project file |

### 5.2 Required to run (CMake copies these next to the binary)

`consola.ttf` `consolab.ttf` `consolai.ttf` `consolaz.ttf` · `start.png` ·
`The Beginning.mp3` `Stars.mp3` `Les Route.mp3` · `LORE.txt`
(`help.txt` is gone: the How to Play page is written into the binary from
`how_to_play.txt` (item 107), and `story.txt` / `achievement.txt` are the specs
item 80 was worked from — none of the three is a runtime asset)

### 5.3 Recommended (checks and documentation)

`README_PORT.md` · `README.txt` · `tech_document.txt` (every gameplay mechanic,
kept in step with the formulas it cites as `main.cpp:LINE`) · `TODO.txt` · `TODO_legacy.txt` (every past
TODO batch, kept as the spec for content that is still unimplemented) ·
`BUILD_MANUAL.md` (this file) ·
`tools/check_posix_build.sh` `check_posix_link.sh` `check_cmake_sdl_configure.sh`
`check_sdl2_real_so.sh` `verify_linux.sh` (the one-command Linux acceptance
test from section 2) `hyper_check.sh` (with `tools/hyper_check.cpp`)
`release_probe.sh` (with `tools/release_probe.cpp`, the pre-release invariant check over the
retuned formulas: Am softcap, drop-price softening, Bm empower, the four Time/Tickspeed cost
ladders, the simulator price table and every Amplifier/Intensifier buy path)
`i18n_*.py` `i18n_check.cpp` `noun_probe.cpp` `check_i18n_all.sh` (the one
command that runs every localization gate, including the two C++ probes)
`check_save_roundtrip.py` (compares the labels `save_game_state()` writes against the branches
`load_game_state()` reads, so a field cannot be saved and silently dropped on load)
`ui_scale_pass.py` `platform_phase*.py`
`pack_apk.py` `fix_load_options.py` · `tools/sdl2_stub_include/` (the stub
`SDL2/SDL.h` and `GL/gl.h` the audits compile against)

### 5.4 Do not upload

Build output and caches: `build_android/` (75 MB) · `build_apk/` (245 MB) ·
`cmake-build-debug/` · `cmake-build-verify/` · `build/` · `node/` (215 MB) ·
`build_obj/` and `build_obj_strict/` (the object dirs `compile_exe.sh` writes
into) · every `*.o` (`main.o`, `imgui*.o`, `lang_*.o`, `i18n.o`,
`backend_win32_dx11.o` in the root and `src/i18n/*.o`) · `Project_Simulation_private.res` ·
`*.exe` in the root
(`Project Simulation.exe`, the `Project Simulation - The Ephemeral
Assurance.exe` that `Makefile.win` and `compile_exe.sh` now link,
`build_i18n_check.exe`, `build_noun_probe.exe`) ·
`tools/__pycache__/` · `imgui.ini` · `debug.log` · `android/.gradle/` · `.idea/` ·
`Project Simulation.layout` (Dev-C++'s per-user window layout; the project file
`Project Simulation.dev` next to it is source and does belong in the repo).

Scanner dumps, each regenerated by the tool named in 5.3: `i18n_keys.json` ·
`i18n_format_keys.json` · `i18n_report.tsv` · `i18n_gap_{zh,ja,fr}.txt` ·
`i18n_todo{,_zh,_ja,_fr}.txt` · `i18n_unchanged_{zh,ja,fr}.txt` ·
`linux_link_{sdl2,gl,dl}.txt` (the symbol lists `check_sdl2_real_so.sh` reads).

Old code kept for reference and never compiled: `main_legacy.cpp` ·
`legacy_skeleton/` · `Number - legacy.txt` · `pow_sum_legacy.txt` ·
`result.txt` · `supplementary.cpp` (the pre-facade Direct3D 9 backend) ·
`src/i18n/*.bak_*`.

Old snapshots of `main.cpp` and the translation tables: `main - Copy.cpp` ·
`main_pre_*.bak.cpp` ·
`backup_bdsent_20261026/` · `.backup`.

Design scratch that is not read by the build: `01.png` … `06.png` (34 MB of
screenshots) · `start01.png` `start02.png` `start03.png` `func.png` (19 MB;
nothing in `main.cpp`, a backend, `CMakeLists.txt`, `Makefile.win` or an Android
file names them — only `start.png` is loaded, as the splash texture) ·
`Icon.blend` `Icon.blend1` `Start.blend` `Start.blend1` ·
`Int. Effect List.xlsx` · `breakdown.png` `breakdownful.png` `breakdown.txt` ·
`Number - legacy.txt` · `Makefile.txt` · `CMakeList.txt` (the old typo'd file;
`CMakeLists.txt` is the live one) · `Project_Simulation_2026-10-26_23-36.md`
(17 MB chat export) · `project-simulation/` (the unrelated web version).

Suggested `.gitignore`:

```
build/ build-*/ cmake-build-*/ build_android/ build_apk/
*.o *.obj *.res.user Project Simulation*.exe
.idea/ *.layout android/.gradle/ android/local.properties android/app/build/
save*.txt options.txt save-*.txt *.tmp *.backup debug.log
```

`save1.txt` and `options.txt` are the author's play progress, not source.
Keep them out of the repo.

### 5.5 Minimum set for a stranger to build the game

`CMakeLists.txt`, `main.cpp`, `include/`, `src/`, the ImGui core files and
headers at the root, `backends/`, `Project_Simulation_private.{rc,h}`,
`android/`, `tools/build_android.sh`, `tools/build_apk.sh`, plus the runtime
assets of 5.2. That is roughly 4 MB of source and 16 MB of assets.

---

## 6. `F:\Project Simulation` — the ready-made folder

The list above is already materialised in a sibling folder of the repository,
`F:\Project Simulation`: 110 files, 24.39 MB without the two release binaries
and 73.95 MB with them — no build caches, no
`.o`, no saves, no backups. `diff -rq` against the repository reports
no differing file; the only entries it lists are the ones section 5.4 says not
to upload.

The audit itself is `mirror_sync.sh` (skills folder, read-only without `--apply`)
and its verdict after the 1.2.0.1512 refresh is `identical=109 differs=0
blocked=0 protected=1`, reached by syncing eleven files (`main.cpp`, the exe, the `.dev`,
both resource stamps, three tables, `how_to_play.txt`, `README.txt`, `README_PORT.md` and
`tech_document.txt`): the one divergent file is `TODO.txt`, which is the
hand-over copy plus the appended status notes and is never overwritten by a sync.
`achievement.txt` and `story.txt` joined the allowlist with `--add` on 2026-12-20, which is
what carries item 62's regenerated documents to the hand-over copy.
`tech_document.txt` had to be brought in with `--add` on 2026-12-19 — section 5.3
lists it, but the mirror is a curated allowlist of the files already in it, so a
file that was never there stays missing silently. `how_to_play.txt` needed the
same `--add` on this refresh for the same reason.

That refresh started with two `BLOCK` rows, and both were stale mirror snapshots
rather than hand edits, which is what the gate is meant to catch.
`Project_Simulation_private.h` was 23 B larger purely because the mirror copy
carried CRLF endings from an older Dev-C++ write, and read `1.2.0.1479`;
`src/i18n/lang_ui_extra.cpp` was 38 B larger because it predates the
Amplifier-to-Ellighter rename and has no `Ellighter effect and cost` row. Both
were resolved by `cp -p` of the repository file and a `cmp`, not by editing the
mirror, and the audit then reported `blocked=0`. The 1.2.0.1508 refresh started with one
`BLOCK` row and it was the same shape again: `src/i18n/lang_ui_extra.cpp` was 1 B larger on the
mirror because that copy still carried the pre-item-65 Japanese Condense row
(`%s ^ %s = %s CM%d/秒 を生産`) while the repository had rewritten it to lead with 生産：. `cp -p`
plus `cmp` cleared it; the gate cannot tell a stale snapshot from a hand edit, so read the
`diff` before resolving.

The 1.2.0.1512 refresh started with two `BLOCK` rows again, and again both were the mirror
holding the previous revision rather than anyone editing it. `src/i18n/lang_todo_ach.cpp`
was 7 B larger on six rows that still spelled Prestige in Latin (lines 28, 88, 91, 129, 150,
175) where the repository had applied item 1's 声望 rename, and
`src/i18n/lang_ui_extra.cpp` was 188 B larger because it still carried the retired
`You are at %s Simulation level.` key three times and the three `3rd Alpha Matter effect`
rows that patch P2 deleted. Both line counts and both diffs pointed one way, so `cp -p` of
the repository file plus `cmp` cleared them and the audit went to `blocked=0`.

The one exception is the 1.2.0 release binaries, copied in on 2026-10-31 so the
hand-over is runnable without a toolchain and refreshed with every later build:

```
F:\Project Simulation\Project Simulation - The Ephemeral Assurance.exe   8,028,778 B  (1.2.0.1512)
F:\Project Simulation\build_apk\ProjectSimulation-debug.apk            43,943,417 B  (arm64-v8a)
```

Both were copied with `cp -p` and re-checked with `cmp`, so their mtimes and
bytes match the repository originals; keep doing that when refreshing them, or
the sync audit will read the mirror as newer than the repo. They are still
excluded from the git upload set of 5.4 — the mirror carries them, the commit
does not. The APK is the hand-over copy and is never overwritten by a repo
build; only the exe is refreshed. The exe carries the long name because that is
what `Makefile.win` links, and 1.2.0.1479 is the first refresh that copied it
under that name rather than as `Project Simulation.exe`.

It was verified by deleting every artifact and rebuilding from nothing:

```
cd "F:\Project Simulation"
PATH=/d/MinGW64/bin:$PATH mingw32-make -f Makefile.win -j4
→ Project Simulation.exe (5,884,109 B), which then boots to the Production tab
```

That run is 2026-10-27 02:38 with the coined-noun tables in place; the window
was screenshotted (`n09_deliverable.png`: `Amplifier 1 (A1)`,
`Buy Max Intensifier 8 (I8)`, the softcap line).

The CMake path of section 1.2 was verified against the same folder after the
portrait-header wrap fix, which is the current `main.cpp`:

```
cd "F:\Project Simulation"
PATH=/d/MinGW64/bin:$PATH cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_MAKE_PROGRAM="D:/MinGW64/bin/mingw32-make.exe"
→ Project Simulation: platform backend = WINDOWS
PATH=/d/MinGW64/bin:$PATH cmake --build build -j 2
→ build/Project Simulation.exe (6,048,183 B) + the 5.2 assets copied beside it
```

Run from `build/` as section 1.1 step 4 says: the fresh `save1.txt` and
`options.txt` land there, not in the sources. The window came up on the
Production tab with `Amplifier 1 (A1)` cards and the `^0.500000` GIM exponent
(`deliv_top.png`, 2026-10-27 05:03). `-j 4` OOMed on this box during that
check — see 1.2 — so the folder itself is fine, the job count was not.

Delete `build/` (and `main.o`, `*.exe` if you used `Makefile.win`) before
uploading or copying the folder on: it ships as sources only.

The only things not carried over are `start01-03.png`/`func.png` (unreferenced,
19 MB) and the caches listed in 5.4. Copy the folder anywhere, run section 1, 2
or 3 from it, and it builds without the repository being present.

