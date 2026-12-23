# Building for Android

[中文](building-android.zh_CN.md) · [Back to README](../README.md)

This document records how the Android (arm64) target is built, the environment it needs, and the
points that are easy to get wrong. The desktop build is covered in [Building](building.md).

## Current state

The build works end to end. `script/android/build-apk.sh arm64` configures the project, compiles
`libU3LogicAnalyzer_arm64-v8a.so`, assembles the package, patches the generated Gradle project and
runs `gradlew assembleDebug`. The result is a debug APK of about 58 MB under
`$BUILD/android-build/build/outputs/apk/debug/` (see [Packaging the APK](#packaging-the-apk)),
with the waveform viewer, device access through `UsbManager`, the protocol decoders and the
Chinese/English interface.

The dependency stack is built by `script/android/build-deps.sh` up to libsigrokdecode. Boost 1.85.0
is not in that script and is built separately with the same toolchain, and the decoder-facing
CPython modules are added afterwards by `script/android/rebuild-python.sh`.

Dependencies:

| Library | Version | Notes |
|---|---|---|
| libffi | 3.4.7 | required by glib |
| pcre2 | 10.45 | regular expressions in glib |
| glib | 2.82.2 | gio, gobject, gmodule included; built shared |
| libusb | 1.0.27 | device access, udev disabled |
| libzip | 1.11.2 | session files |
| hidapi | 0.16.0 | IAP firmware upgrade |
| Boost | 1.85.0 | filesystem, serialization |
| libsigc++ | 2.12.1 / 3.0.7 | both are required by glibmm |
| glibmm | 2.66.7 | provides `glibmm-2.4` |
| CPython | 3.13.9 | embedded in libsigrokdecode, must be built with `-fPIC` |
| libsigrok | in tree | includes the wch-ch32h417 driver |
| libsigrokcxx | in tree | C++ bindings |
| libsigrokdecode | in tree | 0.6.0, embeds CPython |
| libsigrokandroidutils | 0.1.0 | the C++ part is merged into the tree |

## Environment

The versions below are the combination verified on the build machine:

| Component | Version | Location |
|---|---|---|
| JDK | Temurin 21.0.13.1 | any |
| Android SDK | cmdline-tools 11076708 | any |
| Android NDK | 26.3.11579264 (r26d) | `$SDK/ndk/26.3.11579264` |
| build-tools | 34.0.0 and 36.0.0 | `$SDK/build-tools` |
| platforms | android-34 and android-36 | `$SDK/platforms` |
| Qt for Android | 6.12.1, arm64-v8a | `$ANDROID_ROOT/qt/6.12.1/android_arm64_v8a` |
| meson | 1.12.1 | PATH |
| ninja | 1.13.2 | PATH |
| CMake | 4.x | PATH |

The minimum API level is 28. At 21, glib cannot find `iconv`, which bionic only provides from 28.
The compile SDK must be 36: `androidx.core` 1.17.0 rejects a lower value at build time.

SDK component installation (accept the licences first):

```bash
sdkmanager --sdk_root=$SDK "platform-tools" "platforms;android-34" "platforms;android-36" \
           "build-tools;34.0.0" "build-tools;36.0.0" "ndk;26.3.11579264"
```

Qt for Android 6.12.1 is installed under `$ANDROID_ROOT/qt/6.12.1/android_arm64_v8a` from the
`qtbase`, `qttools`, `qtsvg` and `qttranslations` packages of the official release, unpacked into
the same directory. `androiddeployqt` comes from the desktop static Qt 6.12.1 build (see
[Building](building.md#static-qt-for-windows)); the default `QT_HOST_PATH` points at
`/d/msys64/mingw64/qt6-static-6.12.1`, and the host Qt has to be the same version as the Android
one.

The scripts take their toolchain locations from the environment and fall back to the layout of
the machine the Android build was set up on. In `build-apk.sh` these are `ANDROID_ROOT` (the
directory holding `sdk/`, `qt/`, `src/` and `deps/`), `ANDROID_BUILD_ROOT` (the drive the build
directories `la_android` and `la_android_x86` are made on, or `ANDROID_BUILD_DIR` for the
directory itself), `ANDROID_JAVA_HOME` (exported as `JAVA_HOME`), `GRADLE_USER_HOME`,
`GRADLE_TMPDIR`, `QT_VERSION` (6.12.1 by default), `QT_HOST_PATH` (the desktop Qt that supplies
`androiddeployqt`, `/d/msys64/mingw64/qt6-static-6.12.1` by default) and
`ANDROID_SDK_ROOT` / `ANDROID_NDK_ROOT`; `build-deps.sh` and `rebuild-python.sh` use the same
`ANDROID_ROOT`, `ANDROID_SDK_ROOT`, `ANDROID_NDK_ROOT` and `ANDROID_DEPS`. Set the ones the machine
differs in before running the scripts; the defaults are documented at the top of each script.

## Building the dependencies

```bash
# MSYS-style path to the directory that holds sdk/, qt/, src/ and deps/
export ANDROID_ROOT=/path/to/android
export ANDROID_SDK_ROOT=$ANDROID_ROOT/sdk
export ANDROID_NDK_ROOT=$ANDROID_SDK_ROOT/ndk/26.3.11579264

./script/android/build-deps.sh arm64
```

The script downloads sources into `$ANDROID_ROOT/src` and installs the results into
`$ANDROID_ROOT/deps`. Limit the parallelism with `JOBS` on machines with little memory.

### CPython cross-compilation

`build-deps.sh` builds CPython 3.13.9 with `--disable-shared` and `-fPIC`. Three prerequisites
matter:

1. **The build Python must be 3.13 with headers.** The Python bundled with WorkBuddy is an
   embedded build without `pyconfig.h`, which configure rejects. Use the NuGet package
   (`https://www.nuget.org/api/v2/package/python/3.13.9`, extracted under `tools/`) and pass it as
   `--with-build-python`.
2. **`-fPIC` is mandatory.** Otherwise `libsigrokdecode.so` fails to link with
   `relocation R_AARCH64_ADR_PREL_PG_HI21 cannot be used against symbol '_Py_TrueStruct'`.
3. **Unavailable modules are disabled.** Android has no bz2, lzma, readline, curses, dbm or ssl;
   `Modules/Setup.local` lists them under `*disabled*` (see `build-deps.sh`).

`make install` runs `checksharedmods`, which the Windows host Python cannot parse; the library and
headers are copied by hand instead, and three pkg-config aliases (`python3.13`, `python3-embed`,
`python3`) are written to `$DEPS/lib/pkgconfig`.

The first CPython build only contains the core modules. `script/android/rebuild-python.sh` rebuilds
the interpreter with the modules the decoders import (`_struct`, `math`, `binascii`, `zlib`,
`_ctypes`, `_json`, `_pickle` and others) as static modules; run it once before packaging.

### pkg-config wrapper and path fixes

- **pkg-config must be wrapped.** meson and CMake ignore `PKG_CONFIG_LIBDIR`, and on Windows
  pkg-config falls back to the MSYS2 prefix, where it finds the host glib and libffi and fails
  with `archive member 'win64.o'`. `script/android/pkgconfig-android.cmd` pins the search path to
  `$DEPS`.
- **`.pc` prefixes are rewritten.** meson installs MSYS-style `/c/...`-like paths that Windows
  tools cannot use; `fix_pc` in `build-deps.sh` rewrites them to drive-letter paths (`C:/...`)
  after every install.
- **glib needs a gettext stand-in.** bionic has no gettext. `script/android/proxy-libintl`
  provides a meson subproject that returns every string unchanged.
- **pthread stub.** Android has no `libpthread`, but glib's `.pc` asks for it; the script creates
  an empty `libpthread.a`.

### Link flags

- libsigrokdecode links with `-llog` and `-lz`.
- Every CMake project needs `-DPKG_CONFIG_EXECUTABLE=<wrapper>`.
- Every shared library is linked with `-Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384`.
  Android 15/16 on 16 KB pages refuses to install a package in which any library still has
  4 KB aligned `LOAD` segments. `build-apk.sh` checks every `.so` and stops before Gradle if one
  is wrong.

## Packaging the APK

```bash
./script/android/build-apk.sh arm64
```

This is the only supported entry point. Running ninja by hand skips the 16 KB page alignment
check, the sigrok and glib libraries, the IR protocol engine, the Python runtime and the Gradle
patches, and produces a package that either does not install or starts with every decoder failing
to load.

The script uses `$ANDROID_BUILD_ROOT/la_android` as its build directory for arm64
(`$ANDROID_BUILD_ROOT/la_android_x86` for x86_64, which is not verified). Its steps are:

1. **Configure and compile** with the Qt Android toolchain file and the Ninja generator. The target
   is named `U3LogicAnalyzer`, so the output is `libU3LogicAnalyzer_arm64-v8a.so`.
2. **Generate the Gradle project.** `androiddeployqt` is run under `timeout 25` and its Java
   process is killed afterwards. (Neither `--apk` nor `--debug` is passed: `--apk` takes a path
   argument in Qt 6, not a flag, and `--debug` is not an option of the tool at all - the Gradle
   build below is what makes the package.) It writes `build.gradle`, `gradle.properties` and
   `AndroidManifest.xml` within a second, but then hands over to a Gradle daemon that would hold
   the cache lock for the real build below. CMake writes `deployment-settings.json` through
   `qt_add_executable` + `qt_android_generate_deployment_settings`, which androiddeployqt reads.
3. **Add the shared libraries.** `libsigrok`, `libsigrokcxx`, `libsigrokdecode`, the shared glib
   libraries (`libglib-2.0`, `libgobject-2.0`, `libgio-2.0`, `libgmodule-2.0`, `libgthread-2.0`)
   and `libc++_shared.so` are copied into `libs/arm64-v8a/`. File names stay as they are: the
   `NEEDED` entries say `libsigrok.so` without an ABI suffix.
4. **Build the IR engine.** `script/android/build-irmp.sh` produces `libirmp.so`; the `ir_irmp`
   decoder loads it through ctypes by name, so it has to sit beside the other libraries.
5. **Check 16 KB alignment** of every `.so`.
6. **Add Java sources and resources.** `androiddeployqt` copies the package source directory
   (`QT_ANDROID_PACKAGE_SOURCE_DIR`, that is `pulseview/android`: the manifest, `res/` with its
   layouts, colours, themes, icons and strings) into the generated project; the script copies
   `pulseview/android/src/` and `res/xml/device_filter.xml` on top of it. `qtprovider_paths.xml`
   is copied only for Qt versions before 6.12: Qt 6.12 ships `@xml/qtprovider_paths` itself (in
   `res/xml` and `res/xml-v30`), and a second copy fails the resource merge with "Duplicate
   resources". `device_filter.xml` contains the WCH entries (`6790:21815`, `6790:57352`) and the
   other supported devices, and is tracked by Git; it is read by `PulseViewActivity` to build the
   `UsbManager` filter.
7. **Add documents and translations.** Both usage-guide PDFs go to `assets/doc/`; Qt's
   `qtbase_*.qm` for zh_CN, de, es and ru plus `qt_zh_CN.qm` go to `assets/translations/`.
8. **Add the Python runtime and decoders.** `script/android/make-python-runtime.py` builds
   `python313.zip` (the standard library, stored uncompressed because the embedded interpreter
   is built without zlib and zipimport cannot read deflated entries; a fixed timestamp keeps the
   archive identical between builds), copies the decoders and writes `decoders.id`, a SHA-256
   digest of the decoder files. The app compares this digest with the one it unpacked to decide
   whether to unpack again, so reinstalling a package with new decoders takes effect without
   uninstalling the app first. The archive and scripts are packed from
   `$DEPS/share/libsigrokdecode/decoders`, not from the source tree: after changing a decoder in
   the repository, copy it there first.
9. **Patch the generated project** with `script/android/patch-apk-project.py`. Everything it
   changes is regenerated on every run, so the fixes cannot live in Qt's templates:
   - `build.gradle`: repositories replaced with Aliyun mirrors; `useLegacyPackaging = false`
     (Android 16 rejects a compressed legacy payload as not 16 KB aligned); `resConfig "en"`
     replaced with `resourceConfigurations += ['en', 'zh']` (templates up to Qt 6.11, which
     otherwise drop the Chinese application name; the Qt 6.12 template sets no locale
     restriction, so there only the check that the line is absent applies).
   - `gradle.properties`: `androidCompileSdkVersion=android-36` and
     `androidPackageName=com.weactstudio.u3logicanalyzer`.
   - `AndroidManifest.xml`: the `package` attribute is removed (AGP 9 takes it from `namespace`
     in `build.gradle`).
   - `gradle-wrapper.properties`: the Gradle distribution URL is replaced with the Tencent mirror.
   - Each edit is read back and verified; a silent miss stops the script.
10. **Run Gradle.** `:compressDebugAssets` is tried up to three times first, because the asset
    compressor fails on its first pass after the project is regenerated and succeeds when asked
    again. `assembleDebug` is then run with a private `java.io.tmpdir` (`GRADLE_TMPDIR`) and
    `--no-daemon`.

The finished APK is the single `*.apk` under
`$BUILD/android-build/build/outputs/apk/debug/`.

### About the Python runtime

There are two directories a build can leave behind. The packaging step copies the decoders and the
standard library from the outputs of `make-python-runtime.py`; the app unpacks them on first run
into its private directory, and re-unpacks the decoders whenever `decoders.id` changes.
`rebuild-python.sh` is only needed when the list of static modules changes.

## Android project layout

sigrok-androidutils is carried in the tree; no external checkout is required:

```
pulseview/android/
├── AndroidManifest.xml
├── assetreader.{cpp,hpp}          sigrok resource reader backed by the APK assets
├── loghandler.{cpp,hpp}           routes libsigrok/libsigrokdecode logs to logcat
├── res/
│   ├── layout/splash_view.xml     cover shown while Qt starts
│   ├── mipmap-*/ic_launcher.png   launcher icon (transparent PNG, no adaptive icon)
│   ├── values{,-night}/colors.xml splash colours for the light and dark schemes
│   ├── values{-de,-es,-ru,-zh}/strings-pv.xml   application name, splash texts
│   ├── values{,-v29,-v31}/themes.xml   PvTheme, the theme the activity starts in
│   └── xml/{device_filter,qtprovider_paths}.xml
├── src/com/weactstudio/u3logicanalyzer/
│   ├── PulseViewActivity.java     activity, edge-to-edge, USB permission prompt
│   ├── PulseViewApplication.java  application object
│   ├── MousePointerView.java      on-screen pointer view
│   └── Haptics.java               short vibration on a long press
├── src/org/sigrok/androidutils/   six Java classes of sigrok-androidutils
└── utils/lib/                     C++ part: envsetup.cpp, jvm_glue.cpp
```

The C++ files are compiled into the main library through `android/utils/lib/`; `JNI_OnLoad` and
`srau_init_environment` are linked directly instead of building a separate static library.

The platform-specific C++ code lives under `pulseview/pv/android/`:
`android_platform.cpp` (all `pv::platform::*` hooks), `androidusb.cpp`, `cursor_bridge.cpp`,
`density.cpp`. Shared code calls only `pv::platform::*` from `pv/platform_hooks.hpp`; the desktop
build links `pv/platform_desktop.cpp` with empty implementations instead.

Java sources must be under `src/`: Gradle's `java.srcDirs` only reads that directory, and code
placed elsewhere compiles nowhere and shows up as `ClassNotFoundException` at start.

## Manifest notes

The upstream `AndroidManifest.xml` dates from 2014 and modern toolchains reject it or behave
incorrectly. The changes are:

| Item | Original | Current | Reason |
|---|---|---|---|
| `<uses-sdk>` | min 12 / target 14 | removed | AGP 9 does not allow SDK versions in the manifest; Gradle sets `qtMinSdkVersion=28` |
| activity `exported` | absent | `true` | components with an intent filter must declare it when targetSdk >= 31 |
| `android:icon` | `@drawable/logo` | `@mipmap/ic_launcher` | the drawable does not exist; aapt fails |
| `android:roundIcon` | present | removed | round icon used an adaptive-icon container that renders an opaque background on Android 8+ |
| Ministro meta-data (3) | present | removed | Qt 5 on-demand loading; Qt 6 packs all libraries into the package |
| `bundled_libs_resource_id` | present | removed | pointed at a nonexistent array resource |
| `android:pageSizeCompat` | absent | `enabled` | allows the remaining 4 KB libraries to load on 16 KB page devices |
| activity `android:theme` | absent | `@style/PvTheme` | the window background and the system splash screen take the colour of the start-up cover instead of the platform default |

`pulseview/CMakeLists.txt` sets `QT_ANDROID_PACKAGE_SOURCE_DIR` to `pulseview/android`. Without
it androiddeployqt builds from Qt's own template manifest, starts `QtActivity` and never runs the
USB permission prompt in `PulseViewActivity`: the package installs and starts but sees no device.

To check that the built manifest is the project's:

```bash
python -c "
import zipfile
d = zipfile.ZipFile('android-build-debug.apk').read('AndroidManifest.xml')
s = d.decode('utf-16-le', errors='ignore')
print('PulseViewActivity:', s.count('PulseViewActivity'))
"
```

## Touch test tool

`script/android/touch/` contains a test instrument, not part of the APK. `adb shell input` and
`monkey` are refused by MIUI with `SecurityException: Injecting input events requires
INJECT_EVENTS`; `/dev/uinput` is not behind that check, so `pv_touch.c` declares a touchscreen and
the input core delivers the touches like a real panel. `build-touch.sh` compiles it with the NDK
(the binary is ignored by Git), `pv-touch.sh` pushes it to `/data/local/tmp` and issues
`tap x y [hold_ms]`, `swipe x1 y1 x2 y2 [steps]` and `hold [ms]` in screenshot pixels, and
`pvtouch.py` wraps the same commands together with screenshot comparison for the landscape
window. The binary has to be rebuilt and pushed again after `pv_touch.c` changes.

## Known limitations

- Only arm64-v8a (`aarch64`) is verified. The x86_64 emulator target is not tested.
- libsigrok needs `-DDISABLE_WERROR=ON`; the NDK clang is stricter than the desktop compiler and
  turns a few warnings in `vcd.c` and the demo driver into errors.
- `build-apk.sh` deletes and regenerates `$BUILD/android-build` on every run; a file there that
  another process keeps open makes `rm -rf` stop the script.
