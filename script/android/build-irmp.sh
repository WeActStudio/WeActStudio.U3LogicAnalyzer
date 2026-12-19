#!/usr/bin/env bash
# Builds libirmp.so for Android, the library the ir_irmp decoder loads through
# ctypes. The decoder ships with the package, but the library it needs is a
# native one and has to be built for the phone.
#
# Usage: ./build-irmp.sh arm64 <output-dir>
set -e

ANDROID_ROOT=${ANDROID_ROOT:-/j/android}
SDK=${ANDROID_SDK_ROOT:-$ANDROID_ROOT/sdk}
NDK_VERSION=${NDK_VERSION:-26.3.11579264}
NDK=${ANDROID_NDK_ROOT:-$SDK/ndk/$NDK_VERSION}

ABI=${1:-arm64}
case "$ABI" in
x86_64) TRIPLE=x86_64-linux-android; NDK_ABI=x86_64; DEPS=${ANDROID_DEPS:-$ANDROID_ROOT/deps-x86_64} ;;
arm64)  TRIPLE=aarch64-linux-android; NDK_ABI=arm64-v8a; DEPS=${ANDROID_DEPS:-$ANDROID_ROOT/deps} ;;
*) echo "unknown abi $ABI" >&2; exit 2 ;;
esac

TC=$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin
API=28
CC=$TC/$TRIPLE$API-clang
OUT=${2:?usage: build-irmp.sh <abi> <output-dir>}
REPO=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$REPO/libsigrokdecode/irmp
PYINC=$DEPS/include/python3.13
GLIBINC=$DEPS/include/glib-2.0
GLIBCONF=$DEPS/lib/glib-2.0/include

mkdir -p "$OUT"

# The source takes the interpreter's lock around each call. The decoder calls
# it from the thread that already holds the lock, so the two calls are answered
# here instead of pulling a second copy of the interpreter into the library.
cat > "$OUT/gil_stub.c" <<'EOF'
typedef int PyGILState_STATE;
PyGILState_STATE PyGILState_Ensure(void) { return 0; }
void PyGILState_Release(PyGILState_STATE state) { (void)state; }
EOF

$CC -c -fPIC -O2 -I"$SRC" -I"$PYINC" -I"$GLIBINC" -I"$GLIBCONF" \
	"$SRC/irmp-main-sharedlib.c" -o "$OUT/irmp-main-sharedlib.o"
$CC -c -fPIC -O2 "$OUT/gil_stub.c" -o "$OUT/gil_stub.o"
# Android 15/16 devices with 16 KB pages refuse a library whose LOAD segments
# are still 4 KB aligned, and one such library in the package is enough to
# break it at install. Every other library here is linked with these flags.
$CC -shared -o "$OUT/libirmp.so" \
	-Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384 \
	"$OUT/irmp-main-sharedlib.o" "$OUT/gil_stub.o" \
	-L"$DEPS/lib" -lglib-2.0

echo "libirmp.so ($NDK_ABI): $(ls -la "$OUT/libirmp.so" | awk '{print $5}') bytes"
