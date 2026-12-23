#!/usr/bin/env bash
# Assembles a debug APK for one ABI from an existing dependency build.
#
# Everything androiddeployqt regenerates on every run (build.gradle,
# gradle.properties, AndroidManifest.xml) is patched after it runs and before
# gradle starts. Steps print a marker so a long run can be followed.
#
# Usage: ./build-apk.sh x86_64
#
set -e
# cmake, ninja and python live in the MSYS2 mingw64 prefix; a plain
# `bash -lc` does not put it on PATH.
export PATH="/mingw64/bin:$PATH"

# Toolchain locations. The defaults are the layout of the machine the
# Android build was set up on; every one of them can be pointed elsewhere
# from the environment.
ANDROID_ROOT=${ANDROID_ROOT:-/j/android}
ANDROID_BUILD_ROOT=${ANDROID_BUILD_ROOT:-/i}
SDK=${ANDROID_SDK_ROOT:-$ANDROID_ROOT/sdk}
NDK_VERSION=${NDK_VERSION:-26.3.11579264}
NDK=${ANDROID_NDK_ROOT:-$SDK/ndk/$NDK_VERSION}
QT_VERSION=${QT_VERSION:-6.12.1}
QT_HOST_PATH=${QT_HOST_PATH:-/d/msys64/mingw64/qt6-static-6.12.1}

ABI=${1:?usage: build-apk.sh x86_64|arm64 [debug|release]}
BUILD_TYPE=${2:-debug}
case "$ABI" in
x86_64) QT_ABI_DIR=android_x86_64; DEPS=${ANDROID_DEPS:-$ANDROID_ROOT/deps-x86_64}; BUILD=${ANDROID_BUILD_DIR:-$ANDROID_BUILD_ROOT/la_android_x86}; NDK_ABI=x86_64 ;;
arm64)  QT_ABI_DIR=android_arm64_v8a; DEPS=${ANDROID_DEPS:-$ANDROID_ROOT/deps}; BUILD=${ANDROID_BUILD_DIR:-$ANDROID_BUILD_ROOT/la_android}; NDK_ABI=arm64-v8a ;;
*) echo "unknown abi $ABI" >&2; exit 2 ;;
esac
case "$BUILD_TYPE" in
debug|release) ;;
*) echo "unknown build type $BUILD_TYPE (debug|release)" >&2; exit 2 ;;
esac

QT=${ANDROID_QT:-$ANDROID_ROOT/qt/$QT_VERSION/$QT_ABI_DIR}
APK_DIR=$BUILD/android-build
REPO=$(cd "$(dirname "$0")/../.." && pwd)

export JAVA_HOME=${ANDROID_JAVA_HOME:-I:/android/jdk}
export ANDROID_HOME="$SDK"
export ANDROID_SDK_ROOT="$SDK"
export GRADLE_USER_HOME=${GRADLE_USER_HOME:-I:/android/gradle}

# cmake and androiddeployqt want Windows paths; this script is written in
# MSYS style.
winpath()
{
	cygpath -m "$1"
}

step()
{
	printf '[%s] %s\n' "$(date +%H:%M:%S)" "$*"
}

step "configure $ABI"
cmake -S "$REPO/pulseview" -B "$BUILD" -G Ninja \
	-DCMAKE_TOOLCHAIN_FILE="$(winpath "$QT")/lib/cmake/Qt6/qt.toolchain.cmake" \
	-DQT_HOST_PATH="$(winpath "$QT_HOST_PATH")" \
	-DANDROID_SDK_ROOT="$(winpath "$SDK")" -DANDROID_NDK_ROOT="$(winpath "$NDK")" \
	-DANDROID_ABI=$NDK_ABI -DANDROID_PLATFORM=android-28 \
	-DCMAKE_PREFIX_PATH="$(winpath "$DEPS");$(winpath "$QT")" \
	-DPKG_CONFIG_EXECUTABLE="$(winpath "$ANDROID_ROOT/src/pkgconfig-$ABI.cmd")" \
	-DBoost_INCLUDE_DIR=$DEPS/include \
	-DBoost_FILESYSTEM_LIBRARY=$DEPS/lib/libboost_filesystem.a \
	-DBoost_SERIALIZATION_LIBRARY=$DEPS/lib/libboost_serialization.a \
	-DBoost_NO_SYSTEM_PATHS=ON >/dev/null

step "compile library"
ninja -C "$BUILD" "libU3LogicAnalyzer_$NDK_ABI.so"

step "generate package project"
rm -rf "$APK_DIR"
mkdir -p "$APK_DIR/libs/$NDK_ABI"
cp "$BUILD/libU3LogicAnalyzer_$NDK_ABI.so" "$APK_DIR/libs/$NDK_ABI/"
# The project files are on disk within a second, then androiddeployqt hands
# over to gradle. Cut that handover short and kill the java it spawned, or the
# orphan gradle keeps running with the unpatched project and holds the cache
# lock that the real build below needs.
# --apk takes a path, not a flag: "`--apk --debug`" once copied the APK to a
# file named --debug in the working directory. The Gradle build below is
# the one that produces the package, so androiddeployqt only has to write
# the project.
timeout 25 "$QT_HOST_PATH/bin/androiddeployqt.exe" \
	--input "$(ls "$BUILD"/android-*-deployment-settings.json | head -1)" \
	--output "$APK_DIR" > "$APK_DIR/androiddeployqt.log" 2>&1 || true
taskkill //F //IM java.exe > /dev/null 2>&1 || true
[ -f "$APK_DIR/build.gradle" ] || { echo "androiddeployqt did not write the gradle project" >&2; exit 3; }

step "add sigrok libraries"
for lib in libsigrok libsigrokcxx libsigrokdecode; do
	cp "$DEPS/lib/$lib.so" "$APK_DIR/libs/$NDK_ABI/"
done
# glib is shared so that both sigrok libraries use one copy; see build-deps.sh.
for lib in libglib-2.0 libgobject-2.0 libgio-2.0 libgmodule-2.0 libgthread-2.0; do
	cp "$DEPS/lib/$lib.so" "$APK_DIR/libs/$NDK_ABI/"
done
# NDK r26 ships a 4 KB aligned libc++; Android 16 rejects a mixed payload.
cp "$DEPS/lib/libc++_shared.so" "$APK_DIR/libs/$NDK_ABI/"

# The IR decoder reaches its protocol engine through ctypes, and that engine is
# a shared library of its own; it is looked up by name, so it has to sit beside
# the other libraries of the package.
"$REPO/script/android/build-irmp.sh" "$ABI" "$BUILD/irmp"
cp "$BUILD/irmp/libirmp.so" "$APK_DIR/libs/$NDK_ABI/"

# Android 15/16 devices with 16 KB pages will not install a payload in which a
# single library still has 4 KB aligned LOAD segments, and a library that is
# built or relinked outside this script silently falls back to the default.
# The whole set is checked here, before gradle spends minutes packaging it.
step "check 16 KB page alignment"
ALIGN_BAD=0
for so in "$APK_DIR/libs/$NDK_ABI"/*.so; do
	aligns=$("$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-readelf" -l "$so" \
		| awk '/^  LOAD/{print $NF}' | sort -u)
	case "$aligns" in
	*0x1000*) printf '  4 KB: %s (%s)\n' "$(basename "$so")" "$(echo $aligns)"; ALIGN_BAD=1 ;;
	esac
done
[ "$ALIGN_BAD" = "0" ] || {
	echo "16 KB alignment broken - relink the library listed above with" >&2
	echo "  -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384" >&2
	exit 5
}

step "add java sources and usb filter"
mkdir -p "$APK_DIR/src"
cp -r "$REPO/pulseview/android/src/"* "$APK_DIR/src/"
mkdir -p "$APK_DIR/res/xml"
cp "$REPO/pulseview/android/res/xml/device_filter.xml" "$APK_DIR/res/xml/"
# Qt 6.12 ships @xml/qtprovider_paths itself (res/xml and res/xml-v30); up to
# 6.11 it did not, and the provider declared in the manifest pointed at the
# copy kept here. Copying that one on top of 6.12 gives "Duplicate resources".
if [ ! -f "$QT/src/android/java/res/xml/qtprovider_paths.xml" ]; then
	cp "$REPO/pulseview/android/res/xml/qtprovider_paths.xml" "$APK_DIR/res/xml/"
fi

# The guide and Qt's own translations travel with the package: a phone has no
# directory beside the binary to install them into, and without the
# translations the standard buttons stay in English.
step "add documents and translations"
mkdir -p "$APK_DIR/assets/doc" "$APK_DIR/assets/translations"
cp "$REPO/doc/U3LogicAnalyzer-UsageGuide.pdf" 	"$REPO/doc/U3LogicAnalyzer-UsageGuide.zh_CN.pdf" "$APK_DIR/assets/doc/"
QT_TR="$QT/translations"
for lang in zh_CN de es ru; do
	cp "$QT_TR/qtbase_$lang.qm" "$APK_DIR/assets/translations/" 2>/dev/null || true
done
cp "$QT_TR/qt_zh_CN.qm" "$APK_DIR/assets/translations/" 2>/dev/null || true
ls "$APK_DIR/assets/translations" | wc -l

# The FX2 based boards (fx2lafw) have no firmware of their own: the driver
# uploads one of these into the chip whenever the board enumerates without it.
# The resource reader of the Android build looks for them under assets/.
step "add fx2lafw firmware"
mkdir -p "$APK_DIR/assets/sigrok-firmware"
cp "$REPO"/firmware/fx2lafw-*.fw "$APK_DIR/assets/sigrok-firmware/"
ls "$APK_DIR/assets/sigrok-firmware" | wc -l

# The protocol decoders run on the Python interpreter linked into
# libsigrokdecode; what it cannot carry is the standard library and the .py
# files. Both are packed as assets and unpacked on the first run.
step "add python runtime and decoders"
RUNTIME=$BUILD/python-runtime
python "$REPO/script/android/make-python-runtime.py" \
	--lib "${PYTHON_SRC:-$ANDROID_ROOT/src/Python-3.13.9}/Lib" \
	--decoders "$DEPS/share/libsigrokdecode/decoders" \
	--out "$RUNTIME"
mkdir -p "$APK_DIR/assets/python"
cp "$RUNTIME/python313.zip" "$APK_DIR/assets/python/"
rm -rf "$APK_DIR/assets/python/decoders"
cp -r "$RUNTIME/decoders" "$APK_DIR/assets/python/decoders"
# The app unpacks the scripts once and keeps them; this is what tells it that
# a new package brought new ones. The standard library keeps its size across
# such an update, so its size cannot.
cp "$RUNTIME/decoders.id" "$APK_DIR/assets/python/decoders.id"

step "patch generated gradle project"
python "$REPO/script/android/patch-apk-project.py" "$APK_DIR"

if [ "$BUILD_TYPE" = release ]; then
	GRADLE_TASK=assembleRelease
	COMPRESS_TASK=:compressReleaseAssets
else
	GRADLE_TASK=assembleDebug
	COMPRESS_TASK=:compressDebugAssets
fi

step "gradle $GRADLE_TASK"
cd "$APK_DIR"
# The asset compressor fails on the first pass after the project has been
# regenerated - it reports a temporary file it can no longer open, one line per
# asset - and the very same task goes through when it is asked again a moment
# later. Asking for it first, on its own and until it takes, leaves the
# packaging step below nothing to compress.
# The compressor makes a temporary file per asset; the directory it puts them
# in comes from the build JVM, and a JVM started without one falls back to the
# Windows directory, which nothing may write to. The directory is named here
# rather than inherited.
TMP_FOR_GRADLE=${GRADLE_TMPDIR:-I:/android/tmp}
mkdir -p "$TMP_FOR_GRADLE"
GRADLE_TMP="-Dorg.gradle.jvmargs=-Xmx3200m -Djava.io.tmpdir=$TMP_FOR_GRADLE"
for attempt in 1 2 3; do
	./gradlew "$GRADLE_TMP" "$COMPRESS_TASK" --no-daemon --console=plain > compress.log 2>&1 && break
	sleep 8
done
# Release builds run lintVital first, which fetches the lint-gradle jar from
# the network; the build has to work offline like the debug one, so the lint
# tasks are left out.
GRADLE_EXTRA=
[ "$BUILD_TYPE" = release ] && GRADLE_EXTRA="-x lintVitalAnalyzeRelease -x lintVitalReportRelease -x lintVitalRelease"
# Keep the full log; the summary is only useful once the build succeeded.
./gradlew "$GRADLE_TMP" "$GRADLE_TASK" $GRADLE_EXTRA --no-daemon --console=plain > gradle.log 2>&1 \
	|| ./gradlew "$GRADLE_TMP" "$GRADLE_TASK" $GRADLE_EXTRA --no-daemon --console=plain > gradle.log 2>&1 \
	|| { echo "gradle failed, see $APK_DIR/gradle.log" >&2; tail -25 gradle.log >&2; exit 4; }
grep -E "^> Task :(compile|package|assemble)|^BUILD" gradle.log | tail -6

if [ "$BUILD_TYPE" = release ]; then
	# The template has no signing config, so gradle leaves the release
	# package unsigned and it cannot be installed. Align and sign it here.
	OUT_DIR=$APK_DIR/build/outputs/apk/release
	UNSIGNED=$(find "$OUT_DIR" -name "*-unsigned.apk" | head -1)
	[ -n "$UNSIGNED" ] || { echo "no unsigned release apk found in $OUT_DIR" >&2; exit 5; }
	SIGNED=$OUT_DIR/android-build-release-signed.apk
	# The Android debug keystore is the key the debug packages carry, so a
	# release package signed with it installs over a debug one in place.
	# Point ANDROID_RELEASE_STORE / _PASS / _KEY_ALIAS / _KEY_PASS at another
	# keystore to sign with a proper release key instead.
	STORE=${ANDROID_RELEASE_STORE:-$(cygpath -m "$USERPROFILE/.android/debug.keystore")}
	STORE_PASS=${ANDROID_RELEASE_STORE_PASS:-android}
	KEY_ALIAS=${ANDROID_RELEASE_KEY_ALIAS:-androiddebugkey}
	KEY_PASS=${ANDROID_RELEASE_KEY_PASS:-android}
	BUILD_TOOLS=$(ls "$SDK/build-tools" | sort -V | tail -1)
	ZIPALIGN=$SDK/build-tools/$BUILD_TOOLS/zipalign.exe
	APKSIGNER=$SDK/build-tools/$BUILD_TOOLS/apksigner.bat
	[ -f "$STORE" ] || { echo "keystore not found: $STORE" >&2; exit 5; }
	[ -x "$ZIPALIGN" ] && [ -f "$APKSIGNER" ] || { echo "build-tools $BUILD_TOOLS lack zipalign/apksigner" >&2; exit 5; }
	rm -f "$SIGNED" "$SIGNED.aligned"
	"$ZIPALIGN" -f -p 4 "$UNSIGNED" "$SIGNED.aligned" || { echo "zipalign failed" >&2; exit 6; }
	"$APKSIGNER" sign --ks "$STORE" --ks-pass "pass:$STORE_PASS" \
		--ks-key-alias "$KEY_ALIAS" --key-pass "pass:$KEY_PASS" \
		--out "$SIGNED" "$SIGNED.aligned" > sign.log 2>&1 \
		|| { echo "apksigner failed, see $APK_DIR/sign.log" >&2; tail -15 sign.log >&2; exit 6; }
	rm -f "$SIGNED.aligned"
	"$APKSIGNER" verify --print-certs "$SIGNED" > sign.log 2>&1 \
		|| { echo "apksigner verify failed, see $APK_DIR/sign.log" >&2; tail -15 sign.log >&2; exit 6; }
	grep -m1 "certificate DN" sign.log
	APK=$SIGNED
else
	APK=$(find "$APK_DIR/build/outputs/apk" -name "*.apk" | head -1)
fi
step "done: $APK"
ls -lh "$APK" | awk '{print $5}'
