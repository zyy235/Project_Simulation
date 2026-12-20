#!/usr/bin/env bash
# Direct NDK build of the Android APK native library, without CMake or Gradle:
#   bash tools/build_android.sh                      arm64-v8a
#   ABI=x86_64 bash tools/build_android.sh
#   ABI=arm64-v8a ABI=x86_64 bash tools/build_android.sh   # several in one run
# Needs only the NDK that Android Studio installed; $ANDROID_NDK_HOME overrides
# the default search. Output: build_android/lib_<ABI>/libmain.so, which is the
# name android.app.NativeActivity loads (see android/app/ and CMakeLists.txt's
# OUTPUT_NAME "main"). Re-running only recompiles what changed.
set -euo pipefail
cd "$(dirname "$0")/.."

ABIS=${ABI:-arm64-v8a}
API=${API:-24}
target_for() {
	case "$1" in
		arm64-v8a|aarch64|arm64) echo aarch64-linux-android ;;
		x86_64)                   echo x86_64-linux-android ;;
		armeabi-v7a)              echo arm-linux-androideabi ;;
		x86)                      echo i686-linux-android ;;
		*) echo "unsupported ABI $1" >&2; return 1 ;;
	esac
}

find_ndk() {
	if [ -n "${ANDROID_NDK_HOME:-}" ] && [ -d "$ANDROID_NDK_HOME" ]; then echo "$ANDROID_NDK_HOME"; return; fi
	local sdk="${ANDROID_HOME:-$HOME/AppData/Local/Android/Sdk}"
	ls -d "$sdk"/ndk/* 2>/dev/null | sort -V | tail -1
}
NDK=$(find_ndk)
[ -n "$NDK" ] && [ -d "$NDK" ] || { echo "no NDK found (set ANDROID_NDK_HOME)" >&2; exit 1; }
BIN="$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin"
CXX="$BIN/clang++.exe"
CC="$BIN/clang.exe"
[ -x "$CXX" ] || { echo "no $CXX in $NDK" >&2; exit 1; }

GLUE="$NDK/sources/android/native_app_glue"

DEFINES="-DPLF_ANDROID_NATIVE -DIMGUI_IMPL_OPENGL_ES3"
INC="-Iinclude -I. -I$GLUE"
CXXFLAGS="$INC $DEFINES -std=c++20 -O2 -Wall -Wextra -fPIC"
CFLAGS="$INC $DEFINES -std=gnu11 -O2 -Wall -fPIC"

# Same translation units as Makefile.win, plus the Android platform/renderer
# backends and the native_app_glue C file from the NDK.
SRC_CXX=(
	main.cpp
	src/platform/backend_android_native.cpp
	src/i18n/i18n.cpp src/i18n/lang_zh.cpp src/i18n/lang_ja.cpp
	src/i18n/lang_fr.cpp src/i18n/lang_ui_extra.cpp src/i18n/lang_bulk.cpp
	src/i18n/lang_todo_ach.cpp src/i18n/lang_todo_early.cpp src/i18n/lang_todo_late.cpp src/i18n/lang_todo_ui.cpp
	imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp
	backends/imgui_impl_android.cpp backends/imgui_impl_opengl3.cpp
)
SRC_C=("$GLUE/android_native_app_glue.c")

obj_of() { echo "$OUT/${1##*/}"; }   # caller replaces the extension

for ABI in $ABIS; do
	TARGET=$(target_for "$ABI")
	# The API level is part of the object directory: an .o built for android-24
	# must not be silently reused by a run that asks for android-21.
	OUT=build_android/obj_${ABI}_api${API}
	mkdir -p "$OUT"

	PIDS=()
	compile() {   # compile <src> <compiler> <flags> <objname>
		local src=$1 cxx=$2 flags=$3 obj=$OUT/$4
		if [ -f "$obj" ] && [ "$obj" -nt "$src" ]; then return; fi
		echo "  $src"
		$cxx $flags "--target=$TARGET$API" -c "$src" -o "$obj" &
		PIDS+=($!)
	}

	echo "[ndk] $NDK"
	echo "[target] $TARGET$API ($ABI)"
	for s in "${SRC_CXX[@]}"; do
		compile "$s" "$CXX" "$CXXFLAGS" "$(sed 's/\.[ch]pp$/.o/' <<<"${s##*/}")"
	done
	for s in "${SRC_C[@]}"; do
		compile "$s" "$CC" "$CFLAGS" "$(sed 's/\.c$/.o/' <<<"${s##*/}")"
	done

	fail=0
	for p in "${PIDS[@]+${PIDS[@]}}"; do wait "$p" || fail=1; done
	[ $fail -eq 0 ] || { echo "compile failed" >&2; exit 1; }

	DEST=build_android/lib_$ABI
	mkdir -p "$DEST"
	LINK="$DEST/libmain.so"
	echo "[link] $LINK"
	"$CXX" $(ls "$OUT"/*.o) --target=$TARGET$API -std=c++20 \
		-shared -o "$LINK" -lEGL -lGLESv3 -landroid -llog -latomic -lm
	ls -l "$LINK"
done
