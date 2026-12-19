#!/usr/bin/env bash
# Rebuilds the CPython static library for Android with the modules a protocol
# decoder uses. The build in build-deps.sh only makes the core: _struct, math,
# binascii and the rest are left to setup.py, which a cross build never runs,
# so the decoders that import them cannot load.
#
# Usage: ./rebuild-python.sh [arm64|x86_64]
set -e

# Toolchain locations, overridable from the environment. The defaults are
# the layout of the machine the Android build was set up on.
ANDROID_ROOT=${ANDROID_ROOT:-/j/android}
SDK=${ANDROID_SDK_ROOT:-$ANDROID_ROOT/sdk}
NDK_VERSION=${NDK_VERSION:-26.3.11579264}
NDK=${ANDROID_NDK_ROOT:-$SDK/ndk/$NDK_VERSION}
BUILD=${ANDROID_BUILD_DIR:-$ANDROID_ROOT/build}
LOG=${ANDROID_LOG_DIR:-$ANDROID_ROOT/logs}

ABI=${1:-arm64}
case "$ABI" in
x86_64) TRIPLE=x86_64-linux-android; NDK_ABI=x86_64; DEPS=${ANDROID_DEPS:-$ANDROID_ROOT/deps-x86_64} ;;
arm64)  TRIPLE=aarch64-linux-android; NDK_ABI=arm64-v8a; DEPS=${ANDROID_DEPS:-$ANDROID_ROOT/deps} ;;
*) echo "unknown abi $ABI" >&2; exit 2 ;;
esac

TC=$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin
API=28
NINJA=${NINJA:-$(command -v ninja || echo /d/msys64/mingw64/bin/ninja.exe)}
NINJA_WIN=$(cygpath -m "$NINJA")
SRC=${ANDROID_SRC_DIR:-$ANDROID_ROOT/src}
JOBS=${JOBS:-8}

DEPSW=$(cygpath -m "$DEPS")
mkdir -p "$LOG"

CC=$TC/$TRIPLE$API-clang
CXX=$TC/$TRIPLE$API-clang++
AR=$TC/llvm-ar
RANLIB=$TC/llvm-ranlib
STRIP=$TC/llvm-strip
READELF=$TC/llvm-readelf

cd "$SRC/Python-3.13.9"

make distclean >/dev/null 2>&1 || true

# Modules a decoder reaches for. Everything is static: there is no
# lib-dynload directory in the package, and a shared module would need one.
cat > Modules/Setup.local <<'EOF'
*disabled*
_bz2
_lzma
readline
_curses
_curses_panel
tkinter
_dbm
_gdbm
_blake2
_sha3
_ssl
_hashlib
_uuid
_sqlite3
_decimal

*static*
array arraymodule.c
_bisect _bisectmodule.c
_contextvars _contextvarsmodule.c
_csv _csv.c
_heapq _heapqmodule.c
_json _json.c
_opcode _opcode.c
_pickle _pickle.c
_random _randommodule.c
_struct _struct.c
math mathmodule.c
cmath cmathmodule.c
_datetime _datetimemodule.c
binascii binascii.c
_posixsubprocess _posixsubprocess.c
select selectmodule.c
zlib zlibmodule.c -lz
_ctypes _ctypes/_ctypes.c _ctypes/callbacks.c _ctypes/callproc.c _ctypes/stgdict.c _ctypes/cfield.c -lffi
EOF

CC=$CC CXX=$CXX AR=$AR RANLIB=$RANLIB READELF=$READELF STRIP=$STRIP \
CFLAGS="-fPIC -O2 -I$DEPSW/include -save-temps=obj" \
LDFLAGS="-L$DEPSW/lib" \
./configure --host=$TRIPLE$API --build=x86_64-w64-mingw32 \
	--with-build-python=$SRC/py313/tools/python.exe \
	--prefix=$DEPS --disable-shared --without-ensurepip --disable-test-modules \
	--without-doc-strings ac_cv_file__dev_ptmx=no ac_cv_file__dev_ptc=no > "$LOG/pyconf.log" 2>&1

# configure answers the ctypes question for a shared module as well; the
# package has no lib-dynload directory, so only the entry that is built into
# the interpreter is kept.
sed -i '/^_ctypes /d' Modules/Setup.stdlib

printf 'build/lib.cpython-313-%s-%s\n' "$NDK_ABI" "$TRIPLE" > pybuilddir.txt

# The configure run needs -save-temps=obj: its compiler tests compile and link
# in one step, and a one-step call cannot make its temporary file on this
# machine. The build itself compiles each file into an object and needs no
# temporary file, so it runs without the flag and is several times faster.
make -j$JOBS CFLAGS="-fPIC -O2 -I$DEPSW/include" \
	libpython3.13.a > "$LOG/pymake.log" 2>&1 || {
	tail -30 "$LOG/pymake.log" >&2
	exit 3
}

cp -r Include/* "$DEPS/include/python3.13/"
cp pyconfig.h "$DEPS/include/python3.13/"
cp libpython3.13.a "$DEPS/lib/"

echo "libpython3.13.a rebuilt: $(ls -la "$DEPS/lib/libpython3.13.a" | awk '{print $5}') bytes"

# The interpreter is linked statically into libsigrokdecode, and the modules
# just added are part of the archive - the installed library still holds the
# previous interpreter until it is linked again. Relinking by hand is how the
# packing flags get lost, so the relink is done here with the same flags the
# dependency build uses.
SIGROKDECODE_BUILD=$BUILD/sigrokdecode
if [ -f "$SIGROKDECODE_BUILD/build.ninja" ]; then
	# A cached build records the make program that configured it; that copy is
	# gone, and cmake then refuses to regenerate the build files.
	sed -i "s|^CMAKE_MAKE_PROGRAM:UNINITIALIZED=.*|CMAKE_MAKE_PROGRAM=$NINJA_WIN|" \
		"$SIGROKDECODE_BUILD/CMakeCache.txt"
	rm -f "$SIGROKDECODE_BUILD/libsigrokdecode.so"
	"$NINJA" -C "$SIGROKDECODE_BUILD" libsigrokdecode.so > "$LOG/srdrelink.log" 2>&1 || {
		tail -20 "$LOG/srdrelink.log" >&2
		exit 4
	}
	cp "$SIGROKDECODE_BUILD/libsigrokdecode.so" "$DEPS/lib/libsigrokdecode.so"

	# A single 4 KB aligned LOAD segment makes Android 15/16 refuse the whole
	# package at install time, and the failure is reported against the package,
	# not against the library that caused it.
	aligns=$("$READELF" -l "$DEPS/lib/libsigrokdecode.so" | awk '/^  LOAD/{print $NF}' | sort -u)
	case "$aligns" in
	*0x1000*) echo "libsigrokdecode.so is not 16 KB aligned ($aligns)" >&2; exit 5 ;;
	esac
	echo "libsigrokdecode.so relinked: $(ls -la "$DEPS/lib/libsigrokdecode.so" | awk '{print $5}') bytes, LOAD align $(echo $aligns)"
else
	echo "no sigrokdecode build at $SIGROKDECODE_BUILD - relink it before packaging" >&2
	exit 6
fi
