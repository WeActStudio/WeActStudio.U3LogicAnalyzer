#!/bin/sh
# Builds pv_touch for the device. Run from anywhere; the output lands next to
# this script.
#
#   ./build-touch.sh [arm64|x86_64]
#
# The binary needs nothing but /dev/uinput, which is why it is built for the
# device rather than shipped in the APK: it is a test instrument, not part of
# the application.
set -eu

NDK=${NDK:-${ANDROID_ROOT:-/j/android}/sdk/ndk/${NDK_VERSION:-26.3.11579264}}
ABI=${1:-arm64}

case "$ABI" in
arm64) TARGET=aarch64-linux-android26 ;;
x86_64) TARGET=x86_64-linux-android26 ;;
*) echo "unknown abi: $ABI" >&2; exit 2 ;;
esac

HERE=$(cd "$(dirname "$0")" && pwd)
CC=$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/$TARGET-clang

# clang is a native Windows binary here and does not understand an msys path
# like /h/Work/...; hand it the drive letter form instead.
winpath()
{
	printf '%s' "$1" | sed 's|^/\([a-z]\)/|\U\1:/|'
}

[ -x "$CC" ] || { echo "no compiler at $CC" >&2; exit 2; }

OUT=$(winpath "$HERE")/pv_touch.$ABI
"$CC" -O2 -Wall -o "$OUT" "$(winpath "$HERE")/pv_touch.c"
printf '%s\n' "$OUT: $(wc -c <"$OUT") bytes"
