#!/usr/bin/env bash
# Build a debug-signed, installable APK using only what Android Studio already
# installed - no Gradle and no network:
#
#   bash tools/build_apk.sh                       # arm64-v8a
#   ABI="arm64-v8a x86_64" bash tools/build_apk.sh
#
# Output: build_apk/ProjectSimulation-debug.apk
# $ANDROID_HOME overrides the default SDK search, $NDK_HOME the NDK inside it.
set -euo pipefail
cd "$(dirname "$0")/.."

ABIS=${ABI:-arm64-v8a}
API=${API:-21}                       # native build level
MIN_SDK=${MIN_SDK:-21}
TARGET_SDK=${TARGET_SDK:-36}
OUT=build_apk

# AndroidManifest.xml carries no version at all (AGP takes it from the Gradle namespace block),
# so this script is the only place the no-Gradle path can learn it. Reading it out of
# android/app/build.gradle keeps the two ways of producing the same APK stamped the same;
# hard-coded defaults here silently shipped a 1.2.0 binary as versionName 0.1.
gradle_ver() {   # gradle_ver <key> <fallback>
	local got
	got=$(sed -n "s/^[[:space:]]*$1[[:space:]]\{1,\}\(.*\)$/\1/p" android/app/build.gradle 2>/dev/null |
		head -1 | tr -d " '") || got=
	if [ -n "$got" ]; then printf '%s\n' "$got"; else printf '%s\n' "$2"; fi
}
VERSION_CODE=${VERSION_CODE:-$(gradle_ver versionCode 1)}
VERSION_NAME=${VERSION_NAME:-$(gradle_ver versionName 0.1)}

find_dir() {   # find_dir <env-var> <candidate>...   (pipefail: never a failed ls)
	local var=$1; shift
	if [ -n "${!var:-}" ] && [ -d "${!var}" ]; then echo "${!var}"; return 0; fi
	local cand
	for cand in "$@"; do
		[ -d "$cand" ] && { echo "$cand"; return 0; }
	done
	return 1
}
SDK=$(find_dir ANDROID_HOME "$HOME/AppData/Local/Android/Sdk" /opt/android-sdk) || {
	echo "no Android SDK (set ANDROID_HOME)" >&2; exit 1; }
BT=$(ls -d "$SDK"/build-tools/* 2>/dev/null | sort -V | tail -1)
PLATFORM="$SDK/platforms/android-$TARGET_SDK"
ANDROID_JAR="$PLATFORM/android.jar"
[ -x "$BT/aapt2.exe" ] || { echo "no aapt2 in $BT (install build-tools)" >&2; exit 1; }
[ -f "$ANDROID_JAR" ] || { echo "no $ANDROID_JAR (install platform $TARGET_SDK)" >&2; exit 1; }
NDK=$(find_dir NDK_HOME "$SDK"/ndk/*) || { echo "no NDK under $SDK (set NDK_HOME)" >&2; exit 1; }
NDK=$(ls -d "$NDK" 2>/dev/null | sort -V | tail -1)
STLROOT="$NDK/toolchains/llvm/prebuilt/windows-x86_64/sysroot/usr/lib"

# javac and apksigner.bat both need a JDK. ANDROID_HOME's JBR is not a JDK on
# PATH, and JAVA_HOME is often left pointing at a directory that no longer exists.
java_home_valid() { [ -n "${JAVA_HOME:-}" ] && [ -x "$JAVA_HOME/bin/javac.exe" ]; }
if ! java_home_valid; then
	for cand in "/c/Program Files/Android/Android Studio/jbr" \
	            "/c/Program Files/Java/latest/jbr" \
	            /c/Program\ Files/Java/jdk-* \
	            /c/Program\ Files/Java/latest/jdk-*; do
		if [ -x "$cand/bin/javac.exe" ]; then
			export JAVA_HOME="$cand"
			break
		fi
	done
fi
java_home_valid || echo "no JDK: the APK will be left unsigned and without classes.dex" >&2

triplet_for() {
	case "$1" in
		arm64-v8a)     echo aarch64-linux-android ;;
		armeabi-v7a)   echo arm-linux-androideabi ;;
		x86_64)        echo x86_64-linux-android ;;
		x86)           echo i686-linux-android ;;
		*) echo "unsupported ABI $1" >&2; return 1 ;;
	esac
}

mkdir -p "$OUT"

# ---- 1. native libraries ----------------------------------------------------
STAGE=()
for abi in $ABIS; do
	ABI=$abi API=$API bash tools/build_android.sh > "$OUT/build_$abi.log" 2>&1 || {
		echo "native build failed for $abi, see $OUT/build_$abi.log" >&2
		exit 1
	}
	lib="build_android/lib_$abi/libmain.so"
	[ -f "$lib" ] || { echo "no $lib" >&2; exit 1; }
	STAGE+=("lib/$abi/libmain.so=$lib")
	# -DANDROID_STL is the toolchain default (c++_shared), so every ABI needs its
	# own copy of the runtime next to libmain.so or the load fails at startup.
	stl="$STLROOT/$(triplet_for "$abi")/libc++_shared.so"
	[ -f "$stl" ] && STAGE+=("lib/$abi/libc++_shared.so=$stl")
done

# ---- 2. manifest and resources ----------------------------------------------
# There are no res/ files: the theme and the launcher icon come from the
# framework, so aapt2 only has to compile the manifest into binary form.
#
# AndroidManifest.xml deliberately has no package attribute (AGP 8+ rejects it
# and takes it from the Gradle namespace), but a bare aapt2 needs one, so the
# staged copy gets it injected.
APP_ID=${APP_ID:-com.zyybug.projectsimulation}
sed 's|<manifest |<manifest package="'"$APP_ID"'" |' \
	android/app/src/main/AndroidManifest.xml > "$OUT/AndroidManifest.xml"
grep -q 'package="' "$OUT/AndroidManifest.xml" || {
	echo "could not inject package= into the manifest" >&2; exit 1; }

"$BT/aapt2.exe" link \
	--manifest "$OUT/AndroidManifest.xml" \
	-I "$ANDROID_JAR" \
	--min-sdk-version "$MIN_SDK" \
	--target-sdk-version "$TARGET_SDK" \
	--version-code "$VERSION_CODE" \
	--version-name "$VERSION_NAME" \
	-o "$OUT/unpacked.apk"

# ---- 2b. the one Java class Android 14 insists on ---------------------------
# InstallPackageHelper.assertPackageIsValid() refuses a non-system APK without
# dex code ("... base.apk code is missing"), so the pure-native app still ships
# the NativeActivity subclass in android/app/src/main/java.
if java_home_valid; then
	CLASSES="$OUT/classes"
	rm -rf "$CLASSES"; mkdir -p "$CLASSES"
	"$JAVA_HOME/bin/javac.exe" -nowarn -source 1.8 -target 1.8 \
		-bootclasspath "$ANDROID_JAR" -d "$CLASSES" \
		"android/app/src/main/java/${APP_ID//.//}/MainActivity.java"
	"$BT/d8.bat" --release --lib "$ANDROID_JAR" --min-api "$MIN_SDK" \
		--output "$OUT" "$CLASSES/${APP_ID//.//}"/*.class
	[ -f "$OUT/classes.dex" ] || { echo "d8 produced no classes.dex" >&2; exit 1; }
	STAGE+=("classes.dex=$OUT/classes.dex")
fi

# ---- 3. game assets ---------------------------------------------------------
# plf::asset_path() reads these through the AAssetManager; the save files are
# written to internalDataPath instead, which is writable.
for pat in 'consola*.ttf' '*.png' '*.mp3' 'LORE.txt'; do
	for f in $pat; do
		[ -f "$f" ] && STAGE+=("assets/$f=$f")
	done
done

python tools/pack_apk.py "$OUT/unpacked.apk" "$OUT/packed.apk" "${STAGE[@]}"

# ---- 4. align and sign ------------------------------------------------------
# JAVA_HOME was resolved in the preamble, where the dex step needed it too.

# -p only puts the uncompressed .so entries on a 4096-byte page boundary, which is what
# android:extractNativeLibs="false" needed up to 4 KB kernels. On 16 KB page devices
# (Android 15+ and the Xiaomi/HyperOS images shipping now) the linker maps libmain.so
# straight out of the APK and requires the entry to start on a 16384-byte boundary;
# a 4 KB-aligned one dies at startup with dlopen's "must be aligned to 16 KB page
# boundary" UnsatisfiedLinkError. -P <kb> (build-tools >= 35) does that; older
# build-tools only know -p, and apksigner 35+ happens to realign as a side effect,
# so do not rely on that on the no-keystore path below. Verify after aligning.
if "$BT/zipalign.exe" -P 16 -f 4 "$OUT/packed.apk" "$OUT/aligned.apk" 2>/dev/null; then
	:
else
	echo "zipalign -P 16 unsupported by $BT (needs build-tools >= 35): falling back to -p" >&2
	"$BT/zipalign.exe" -p -f 4 "$OUT/packed.apk" "$OUT/aligned.apk"
fi
if ! "$BT/zipalign.exe" -c -P 16 4 "$OUT/aligned.apk" >/dev/null 2>&1; then
	echo "WARNING: $OUT/aligned.apk is NOT 16 KB page-aligned; it will not start on 16 KB devices" >&2
fi

KEYSTORE=${DEBUG_KEYSTORE:-"$HOME/.android/debug.keystore"}
if [ -f "$KEYSTORE" ] && java_home_valid; then
	"$BT/apksigner.bat" sign \
		--ks "$KEYSTORE" --ks-pass pass:android --key-pass pass:android \
		--ks-key-alias androiddebugkey \
		--out "$OUT/ProjectSimulation-debug.apk" "$OUT/aligned.apk"
else
	echo "no debug keystore at $KEYSTORE: leaving $OUT/aligned.apk unsigned" >&2
	cp "$OUT/aligned.apk" "$OUT/ProjectSimulation-debug.apk"
fi

# ---- 5. what came out -------------------------------------------------------
"$BT/aapt.exe" dump badging "$OUT/ProjectSimulation-debug.apk" \
	| grep -E "^package|^application-label|^native-code|launchable-activity" || true
ls -l "$OUT/ProjectSimulation-debug.apk"
