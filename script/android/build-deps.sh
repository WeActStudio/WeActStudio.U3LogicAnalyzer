#!/usr/bin/env bash
# Builds the Android dependency stack for one ABI.
# Usage: ./build-deps.sh x86_64|arm64
set -e
# meson, ninja and the Windows build Python come from PATH. On a machine
# whose Python is not on the default PATH, point PYTHON_HOME at the
# directory that holds it.
export PATH="/mingw64/bin:/usr/bin:$PATH"
if [ -n "${PYTHON_HOME:-}" ]; then
	export PATH="$PYTHON_HOME:$PYTHON_HOME/Scripts:$PATH"
fi

# Toolchain locations, overridable from the environment. The defaults are
# the layout of the machine the Android build was set up on.
ANDROID_ROOT=${ANDROID_ROOT:-/j/android}
SDK=${ANDROID_SDK_ROOT:-$ANDROID_ROOT/sdk}
NDK_VERSION=${NDK_VERSION:-26.3.11579264}
NDK=${ANDROID_NDK_ROOT:-$SDK/ndk/$NDK_VERSION}

ABI=${1:?usage: build-deps.sh x86_64|arm64}
case "$ABI" in
x86_64) TRIPLE=x86_64-linux-android; NDK_ABI=x86_64; DEPS=${ANDROID_DEPS:-$ANDROID_ROOT/deps-x86_64}; BUILD=${ANDROID_BUILD_DIR:-$ANDROID_ROOT/build-x86_64} ;;
arm64)  TRIPLE=aarch64-linux-android; NDK_ABI=arm64-v8a; DEPS=${ANDROID_DEPS:-$ANDROID_ROOT/deps}; BUILD=${ANDROID_BUILD_DIR:-$ANDROID_ROOT/build} ;;
*) echo "unknown abi $ABI" >&2; exit 2 ;;
esac

TC=$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin
API=28
SRC=${ANDROID_SRC_DIR:-$ANDROID_ROOT/src}
JOBS=${JOBS:-8}
REPO=$(cd "$(dirname "$0")/../.." && pwd)

# meson and CMake want Windows paths for the compiler and prefix directories.
DEPSW=$(cygpath -m "$DEPS")

CC=$TC/$TRIPLE$API-clang
CXX=$TC/$TRIPLE$API-clang++
AR=$TC/llvm-ar
RANLIB=$TC/llvm-ranlib
STRIP=$TC/llvm-strip
READELF=$TC/llvm-readelf

mkdir -p "$DEPS" "$BUILD"

python "$SRC/gen_pkgconfig.py" "$DEPS" "$SRC/pkgconfig-$ABI.cmd"

# meson cross file: meson runs under the Windows python and only accepts
# drive-letter paths for the compiler binaries.
TCW=$(cygpath -m "$TC")
cat > "$SRC/cross-$ABI.ini" <<EOF
[binaries]
c = '$TCW/$TRIPLE$API-clang.cmd'
cpp = '$TCW/$TRIPLE$API-clang++.cmd'
ar = '$TCW/llvm-ar.exe'
strip = '$TCW/llvm-strip.exe'
pkg-config = '$(cygpath -m "$SRC")/pkgconfig-$ABI.cmd'
EOF

cat >> "$SRC/cross-$ABI.ini" <<EOF

[host_machine]
system = 'android'
cpu_family = '$([ "$ABI" = x86_64 ] && echo x86_64 || echo aarch64)'
cpu = '$([ "$ABI" = x86_64 ] && echo x86_64 || echo armv8-a)'
endian = 'little'

[built-in options]
c_args = ['-I$DEPSW/include', '-fPIC', '-Wno-error=format-security', '-Wno-error=format-nonliteral', '-Wno-error=incompatible-function-pointer-types', '-Wno-error=cast-function-type', '-Wno-error=unused-command-line-argument']
c_link_args = ['-L$DEPSW/lib', '-Wl,-z,max-page-size=16384', '-Wl,-z,common-page-size=16384']
default_library = 'static'
EOF

fix_pc()
{
	for f in "$DEPS"/lib/pkgconfig/*.pc; do
		[ -f "$f" ] || continue
		sed -i "s|^prefix=.*|prefix=$DEPSW|" "$f"
	done
}

cd "$SRC"

# ---- libffi ----
if [ ! -f "$DEPS/lib/libffi.a" ]; then
	cd "$SRC/libffi-3.4.7"
	make distclean >/dev/null 2>&1 || true
	CC=$CC AR=$AR RANLIB=$RANLIB ./configure \
		--host=$TRIPLE$API --prefix=$DEPS --disable-shared --enable-static
	make -j$JOBS && make install
fi

# ---- pcre2 ----
if [ ! -f "$DEPS/lib/libpcre2-8.a" ]; then
	cd "$SRC/pcre2-10.45"
	make distclean >/dev/null 2>&1 || true
	CC=$CC AR=$AR RANLIB=$RANLIB ./configure \
		--host=$TRIPLE$API --prefix=$DEPS --disable-shared --enable-static \
		--enable-pcre2-8 --disable-pcre2-16 --disable-pcre2-32
	make -j$JOBS && make install
fi

# ---- glib ----
# Shared, not static: libsigrok and libsigrokcxx each statically linking their
# own glib puts two copies of the type/quark system in one process and the
# second glib_init() aborts on g_assert (quark_seq_id == 0).
if [ ! -f "$DEPS/lib/libglib-2.0.so" ]; then
	rm -rf "$SRC/glib-2.82.2/subprojects/proxy-libintl"
	cp -r "$REPO/script/android/proxy-libintl" "$SRC/glib-2.82.2/subprojects/proxy-libintl"
	cd "$SRC/glib-2.82.2"
	rm -rf "$BUILD/glib"
	meson setup "$BUILD/glib" --cross-file "$SRC/cross-$ABI.ini" \
		-Ddefault_library=shared \
		-Dtests=false -Dintrospection=disabled -Dman-pages=disabled \
		-Ddocumentation=false -Dlibmount=disabled -Dselinux=disabled \
		-Dlibelf=disabled -Dglib_debug=disabled >/dev/null
	ninja -C "$BUILD/glib"
	meson install -C "$BUILD/glib" --destdir "$DEPS" >/dev/null
	fix_pc
fi

# ---- libusb ----
if [ ! -f "$DEPS/lib/libusb-1.0.a" ]; then
	cd "$SRC/libusb-1.0.27"
	make distclean >/dev/null 2>&1 || true
	CC=$CC AR=$AR RANLIB=$RANLIB STRIP=$STRIP ./configure \
		--host=$TRIPLE$API --prefix=$DEPS --disable-udev --enable-static --disable-shared
	make -j$JOBS && make install
fi

# ---- libzip ----
if [ ! -f "$DEPS/lib/libzip.a" ]; then
	cmake -S "$SRC/libzip-1.11.2" -B "$BUILD/libzip" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
		-DANDROID_ABI=$NDK_ABI -DANDROID_PLATFORM=android-$API \
		-DCMAKE_INSTALL_PREFIX=$DEPS -DCMAKE_BUILD_TYPE=Release \
		-DBUILD_SHARED_LIBS=OFF -DBUILD_TOOLS=OFF -DBUILD_REGRESS=OFF \
		-DBUILD_EXAMPLES=OFF -DBUILD_DOC=OFF >/dev/null
	ninja -C "$BUILD/libzip" && ninja -C "$BUILD/libzip" install >/dev/null
fi

# ---- hidapi ----
if [ ! -f "$DEPS/lib/libhidapi-libusb.a" ]; then
	cmake -S "$SRC/hidapi" -B "$BUILD/hidapi" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
		-DANDROID_ABI=$NDK_ABI -DANDROID_PLATFORM=android-$API \
		-DCMAKE_INSTALL_PREFIX=$DEPS -DCMAKE_PREFIX_PATH=$DEPS \
		-DPKG_CONFIG_EXECUTABLE=$SRC/pkgconfig-$ABI.cmd \
		-DHIDAPI_WITH_LIBUSB=ON -DBUILD_SHARED_LIBS=OFF -DHIDAPI_WITH_TESTS=OFF >/dev/null
	ninja -C "$BUILD/hidapi" && ninja -C "$BUILD/hidapi" install >/dev/null
fi

# ---- libsigc++ 2.12 ----
if [ ! -f "$DEPS/lib/libsigc-2.0.a" ]; then
	cd "$SRC/libsigc++-2.12.1"
	meson setup "$BUILD/sigcpp" --cross-file "$SRC/cross-$ABI.ini" \
		-Dbuild-examples=false -Dbuild-tests=false -Dbuild-documentation=false >/dev/null
	ninja -C "$BUILD/sigcpp"
	meson install -C "$BUILD/sigcpp" --destdir "$DEPS" >/dev/null
	fix_pc
fi

# ---- libsigc++ 3.0 ----
if [ ! -f "$DEPS/lib/libsigc-3.0.a" ]; then
	cd "$SRC/libsigc++-3.0.7"
	meson setup "$BUILD/sigcpp3" --cross-file "$SRC/cross-$ABI.ini" \
		-Dbuild-examples=false -Dbuild-documentation=false >/dev/null
	ninja -C "$BUILD/sigcpp3"
	meson install -C "$BUILD/sigcpp3" --destdir "$DEPS" >/dev/null
	fix_pc
fi

# ---- glibmm 2.66 ----
if [ ! -f "$DEPS/lib/libglibmm-2.4.a" ]; then
	cd "$SRC/glibmm-2.66.7"
	meson setup "$BUILD/glibmm" --cross-file "$SRC/cross-$ABI.ini" \
		-Dbuild-examples=false -Dbuild-documentation=false -Dbuild-tests=false >/dev/null
	ninja -C "$BUILD/glibmm"
	meson install -C "$BUILD/glibmm" --destdir "$DEPS" >/dev/null
	fix_pc
fi

# Android carries pthread in libc; glib still asks to link a separate one.
if [ ! -f "$DEPS/lib/libpthread.a" ]; then
	printf 'void pthread_stub_marker(void) { }\n' > "$SRC/pthread_stub.c"
	$CC -c "$SRC/pthread_stub.c" -o "$SRC/pthread_stub_$ABI.o"
	$AR rcs "$DEPSW/lib/libpthread.a" "$SRC/pthread_stub_$ABI.o"
fi

# ---- CPython ----
if [ ! -f "$DEPS/lib/libpython3.13.a" ]; then
	cd "$SRC/Python-3.13.9"
	make distclean >/dev/null 2>&1 || true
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
EOF
	CC=$CC CXX=$CXX AR=$AR RANLIB=$RANLIB READELF=$READELF STRIP=$STRIP \
	CFLAGS="-fPIC -O2 -I$DEPSW/include" \
	LDFLAGS="-L$DEPSW/lib" \
	./configure --host=$TRIPLE$API --build=x86_64-w64-mingw32 \
		--with-build-python=$SRC/py313/tools/python.exe \
		--prefix=$DEPS --disable-shared --without-ensurepip --disable-test-modules \
		--without-doc-strings ac_cv_file__dev_ptmx=no ac_cv_file__dev_ptc=no >/dev/null
	printf 'build/lib.cpython-313-%s-%s\n' "$ABI" "$TRIPLE" > pybuilddir.txt
	# make install runs checksharedmods, which the Windows host python cannot
	# parse; the library and headers are copied by hand instead.
	make -j$JOBS libpython3.13.a || make -j$JOBS
	mkdir -p "$DEPS/include/python3.13"
	cp -r Include/* "$DEPS/include/python3.13/"
	cp pyconfig.h "$DEPS/include/python3.13/"
	cp libpython3.13.a "$DEPS/lib/"
fi

# python pkg-config aliases
for name in python3.13 python3-embed python3; do
	cat > "$DEPS/lib/pkgconfig/$name.pc" <<EOF
prefix=$DEPSW
exec_prefix=\${prefix}
libdir=\${exec_prefix}/lib
includedir=\${prefix}/include

Name: Python
Description: Python library
Version: 3.13
Libs: -L\${libdir} -lpython3.13
Libs.private: -lpthread -ldl -lm
Cflags: -I\${includedir}/python3.13
EOF
done

# ---- libsigrok ----
if [ ! -f "$DEPS/lib/libsigrok.so" ]; then
	rm -rf "$BUILD/libsigrok"
	cmake -S "$REPO/libsigrok" -B "$BUILD/libsigrok" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
		-DANDROID_ABI=$NDK_ABI -DANDROID_PLATFORM=android-$API \
		-DCMAKE_INSTALL_PREFIX=$DEPS -DCMAKE_PREFIX_PATH=$DEPS \
		-DPKG_CONFIG_EXECUTABLE=$SRC/pkgconfig-$ABI.cmd \
		-DDISABLE_WERROR=ON \
		-DCMAKE_SHARED_LINKER_FLAGS="-L$DEPSW/lib -lz -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384" \
		-DCMAKE_EXE_LINKER_FLAGS="-L$DEPSW/lib -lz -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384" >/dev/null
	ninja -C "$BUILD/libsigrok" && ninja -C "$BUILD/libsigrok" install >/dev/null
	fix_pc
fi

# ---- libsigrokcxx ----
if [ ! -f "$DEPS/lib/libsigrokcxx.so" ]; then
	rm -rf "$BUILD/sigrokcxx"
	cmake -S "$REPO/libsigrok/bindings/cxx" -B "$BUILD/sigrokcxx" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
		-DANDROID_ABI=$NDK_ABI -DANDROID_PLATFORM=android-$API \
		-DCMAKE_INSTALL_PREFIX=$DEPS -DCMAKE_PREFIX_PATH=$DEPS \
		-DPKG_CONFIG_EXECUTABLE=$SRC/pkgconfig-$ABI.cmd \
		-DCMAKE_CXX_FLAGS="-Wno-error" \
		-DCMAKE_SHARED_LINKER_FLAGS="-Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384" >/dev/null
	ninja -C "$BUILD/sigrokcxx" && ninja -C "$BUILD/sigrokcxx" install >/dev/null
	fix_pc
fi

# ---- libsigrokdecode ----
if [ ! -f "$DEPS/lib/libsigrokdecode.so" ]; then
	rm -rf "$BUILD/sigrokdecode"
	cmake -S "$REPO/libsigrokdecode" -B "$BUILD/sigrokdecode" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
		-DANDROID_ABI=$NDK_ABI -DANDROID_PLATFORM=android-$API \
		-DCMAKE_INSTALL_PREFIX=$DEPS -DCMAKE_PREFIX_PATH=$DEPS \
		-DPKG_CONFIG_EXECUTABLE=$SRC/pkgconfig-$ABI.cmd \
		-DDISABLE_WERROR=ON \
		-DCMAKE_SHARED_LINKER_FLAGS="-L$DEPSW/lib -lz -llog -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384" >/dev/null
	ninja -C "$BUILD/sigrokdecode" && ninja -C "$BUILD/sigrokdecode" install >/dev/null
	fix_pc
fi

echo "done: $DEPS"
