# Building

[中文](building.zh_CN.md) · [Back to README](../README.md)

The three libraries (libsigrok, libsigrokcxx, libsigrokdecode), the u3logicanalyzer-cli tool,
the MCP server and the U3LogicAnalyzer application are all built by CMake through one script, in six
steps. Using the application is covered in [Usage](usage.md); the Android (arm64) target has its own notes in [Building for Android](building-android.md).

## Requirements

| Platform | State | Dependencies |
|---|---|---|
| Windows 10/11 + MSYS2 MINGW64 | supported | `./setup_env.sh` |
| Linux (Debian / Ubuntu) | supported | `./setup_env_linux.sh` (apt) |
| macOS 13 or newer | supported | `./setup_env_macos.sh` (Homebrew, Qt 6) |

> `setup_env_macos.sh` installs the dependencies with Homebrew and defaults to Qt 6; `--qt5` is
> available. Capturing from the hardware has been verified on an Apple Silicon machine.

## Windows (MSYS2 MINGW64)

The **MSYS2 MINGW64** shell is required (Start menu → MSYS2 MINGW64); cmd and PowerShell cannot
build this.

```bash
# one-shot setup (Qt 6 by default)
./setup_env.sh

# or by hand
pacman -S --needed --noconfirm \
    mingw-w64-x86_64-{gcc,cmake,ninja,pkgconf,gdb} \
    mingw-w64-x86_64-{glib2,glibmm,libusb,hidapi,libzip} \
    mingw-w64-x86_64-{boost,qt6-static,python}
```

`setup_env.sh` takes `--qt5` / `--qt6` (Qt 6 by default, matching `build.sh`):

| Option | Static Qt package |
|---|---|
| `--qt6` (default) | `mingw-w64-x86_64-qt6-static` |
| `--qt5` | `mingw-w64-x86_64-qt5-static` |

> `qtN-static` drops out of the mingw64 repository while a Qt release is rebuilt, so the script
> installs it on its own: missing that one package does not abort the rest of the setup, and a
> note is printed instead.

### Static Qt for Windows

The `mingw-w64-x86_64-qt6-static` package in MSYS2 is still on Qt 6.11. The Windows build here
uses Qt 6.12.1 instead: a static Qt built locally and installed into the MSYS2 prefix
`/mingw64/qt6-static-6.12.1` (`D:\msys64\mingw64\qt6-static-6.12.1`). `build.sh` uses that prefix
automatically when the directory exists, and `PV_QT_PREFIX` names another one:

```bash
PV_QT_PREFIX=/mingw64/qt6-static-6.12.1 ./build.sh --static --package
```

The build itself follows the [Linux static Qt](#static-qt-optional) description: `qtbase`
configured with `-static -release`, then `qtsvg` through `qt-configure-module` into the same
prefix. The Android package takes its `androiddeployqt` from the same build (`QT_HOST_PATH`, see
[Building for Android](building-android.md)).

## Linux (Debian / Ubuntu)

```bash
./setup_env_linux.sh            # Qt 6 by default
./setup_env_linux.sh --qt5      # Qt 5 instead
sudo ./install_udev_rules.sh    # open the device without root (once)
```

apt installs `qt6-base-dev` / `qt6-base-dev-tools` / `qt6-svg-dev` / `qt6-tools-dev` /
`qt6-l10n-tools` (`qtbase5-dev` and friends with `--qt5`), together with the development packages
of glibmm, libusb, hidapi, libzip and boost. The system Qt is used by default.

### Static Qt (optional)

No distribution ships a static Qt, so one has to be built once. On four cores that takes about
fifteen minutes and installs into a prefix of its own. `build.sh --static` then links the
application against it: the binary carries QtCore/QtGui/QtWidgets/QtSvg and the target machine
needs no `libqt6*` packages at all.

```bash
sudo apt install build-essential cmake libx11-xcb-dev libxcb1-dev libxcb-cursor-dev \
    libxcb-icccm4-dev libxcb-image0-dev libxcb-keysyms1-dev libxcb-randr0-dev \
    libxcb-render-util0-dev libxcb-render0-dev libxcb-shape0-dev libxcb-shm0-dev \
    libxcb-sync-dev libxcb-util-dev libxcb-xfixes0-dev libxcb-xinerama0-dev \
    libxcb-xkb-dev libxkbcommon-dev libxkbcommon-x11-dev libfontconfig1-dev \
    libfreetype-dev libgl1-mesa-dev

wget https://download.qt.io/official_releases/qt/6.10/6.10.2/submodules/qtbase-everywhere-src-6.10.2.tar.xz
tar xf qtbase-everywhere-src-6.10.2.tar.xz && cd qtbase-everywhere-src-6.10.2
./configure -static -release -opensource -confirm-license \
    -prefix "$HOME/qt6-static" -nomake examples -nomake tests \
    -qt-zlib -qt-pcre -qt-libpng -qt-libjpeg -qt-harfbuzz -qt-doubleconversion -qt-sqlite \
    -system-freetype -fontconfig \
    -no-icu -no-cups -no-dbus -no-glib -no-openssl -no-feature-vulkan \
    -no-eglfs -no-linuxfb -no-kms -xcb
cmake --build . --parallel && cmake --install .

# QtSvg is a separate module and has to be built against the installed tree.
wget https://download.qt.io/official_releases/qt/6.10/6.10.2/submodules/qtsvg-everywhere-src-6.10.2.tar.xz
tar xf qtsvg-everywhere-src-6.10.2.tar.xz
mkdir qtsvg-build && cd qtsvg-build
"$HOME/qt6-static/bin/qt-configure-module" ../qtsvg-everywhere-src-6.10.2
cmake --build . --parallel && cmake --install .
```

Then build and package with the prefix named:

```bash
PV_QT_PREFIX=$HOME/qt6-static ./build.sh --static --package
PV_QT_PREFIX=$HOME/qt6-static ./package_installer.sh --static --qt6
```

What changes in the result:

- `ldd U3LogicAnalyzer | grep libQt` prints nothing. The remaining dynamic dependencies are glib,
  glibmm, sigc++, boost, libusb, hidapi, libzip, Python, X11/xcb and glibc; none of them come from
  Qt, and all of them are present on any desktop distribution.
- The package gets a `qt.conf` next to the executable. A static Qt resolves its catalogues against
  the prefix it was configured with, which is the build machine's path; the file points it at
  `share/qt6/translations` inside the package instead.
- The deb no longer depends on `libqt6widgets6` / `libqt6svg6` / `libqt6dbus6`.

Two configuration details matter, and both were paid for once already:

- `-system-freetype -fontconfig` is required. With the bundled FreeType (`-qt-freetype`) Qt turns
  Fontconfig off, finds no fonts at all, and every glyph in the interface disappears.
- `-no-glib` keeps Qt from pulling a second copy of glib into the process; the application uses
  the system glib through glibmm.

The `.so` files of libsigrok/libsigrokcxx/libsigrokdecode are still shared libraries and travel in
the package as before; making them static would mean changing their `add_library(... SHARED)`
calls.

## macOS

```bash
./setup_env_macos.sh            # Homebrew, Qt 6 by default
./setup_env_macos.sh --qt5      # Qt 5 instead
```

Homebrew installs `cmake`, `ninja`, `pkg-config`, `glib`, `glibmm@2.66`, `libsigc++@2`, `libusb`,
`hidapi`, `libzip`, `boost`, `qtbase`/`qtsvg`/`qttools`/`qttranslations`, `python@3.12` and
`gettext`. Homebrew's default `glibmm` (2.88) is not used, because PulseView depends on the
`glibmm-2.4` series. Qt is used as a dynamic build, not a static one.

The minimum system version is decided by `build.sh`: 13.0 by default, but it first reads
`LC_BUILD_VERSION minos` from the `QtCore.framework` in use and **takes Qt's value when that is
higher**, then sets `MACOSX_DEPLOYMENT_TARGET` and the `LSMinimumSystemVersion` in `Info.plist`
accordingly.

> **Note:** Homebrew's `qtbase` is currently 6.12, with `minos` **14.4**. Packaging with it raises
> the minimum system version of the application to 14.4, which keeps macOS 13 users from installing
> it. A 13.0 build needs a Qt compiled against 13.0 (built locally, or taken from an older system),
> selected through `PV_QT_PREFIX`:
>
> ```bash
> PV_QT_PREFIX=$HOME/Qt/6.11.1/macos ./build.sh
> ```
>
> A self-built Qt that was compiled against an older sysroot also accepts `PV_SYSROOT=<dir>`. Check
> the result after packaging with:
>
> ```bash
> otool -l <app>/Contents/Frameworks/QtCore.framework/Versions/A/QtCore | grep -A3 LC_BUILD_VERSION
> /usr/libexec/PlistBuddy -c "Print :LSMinimumSystemVersion" <app>/Contents/Info.plist
> ```

## Building

```bash
./build.sh                 # incremental build (Qt 6 by default)
./build.sh --qt5           # build against Qt 5
./build.sh --clean         # throw the build directory away first
./build.sh --package       # build and fill dist/U3LogicAnalyzer/
./build.sh --static        # link Qt statically (Linux, needs PV_QT_PREFIX)
./build.sh --prefix <dir>  # install prefix (default: ./install)
```

Results:

| Path | What it is |
|---|---|
| `build_cmake/logicanalyzer_build/U3LogicAnalyzer` (`.exe` on Windows) | the application |
| `build_cmake/cli_build/u3logicanalyzer-cli` (`.exe` on Windows) | the command line tool shipped in the packages |
| `build_cmake/mcp_server_build/u3logicanalyzer_mcp_server` (`.exe` on Windows) | the MCP server shipped in the packages |
| `install/` | libsigrok + libsigrokcxx + libsigrokdecode and the 132 decoders |

> `U3_BUILD_DIR` moves the build tree to another disk, e.g. `U3_BUILD_DIR=/path/to/build ./build.sh`;
> a debug build uses `${U3_BUILD_DIR}_debug`.
>
> Delete the build directory when switching between Qt majors: the cached Qt paths do not follow.

## Running

The build result needs a few environment variables, so `./start_pv.sh` is the easy way. By hand:

```bash
# Windows (MSYS2 MINGW64)
export PYTHONHOME=/mingw64
export SIGROKDECODE_DIR=install/share/libsigrokdecode/decoders
cd build_cmake/logicanalyzer_build && ./U3LogicAnalyzer.exe

# Linux (system Python, no PYTHONHOME)
export SIGROKDECODE_DIR=install/share/libsigrokdecode/decoders
export LD_LIBRARY_PATH=install/lib:$LD_LIBRARY_PATH
cd build_cmake/logicanalyzer_build && ./U3LogicAnalyzer
```

> Put these into `~/.bashrc` to keep them. An installed deb, archive or AppImage does not need any
> of them.

On macOS just run `./start_pv.sh`: the script sets `SIGROKDECODE_DIR` and the Python path in the same
branch. The application needs a logged-in graphical session; a plain SSH session without a desktop
cannot open a window. If a `libsigrok*.dylib` cannot be found, add `install/lib` to
`DYLD_LIBRARY_PATH`.

## Packaging

### Windows

```bash
./build.sh --package       # portable: dist/U3LogicAnalyzer/
./package_installer.sh     # installer: dist/U3LogicAnalyzer_Setup.exe
```

The portable directory holds the executable, every DLL it needs, `libsigrok*.dll`, `decoders/`,
a portable Python and the driver directory, and can be copied anywhere. The NSIS installer adds a
start menu entry and a desktop shortcut and can be removed from the control panel.

All three platforms carry the user guide PDFs (`doc/U3LogicAnalyzer-UsageGuide{,.zh_CN}.pdf`):
`doc/` inside the installation directory on Windows and Linux, `usr/share/doc/u3logicanalyzer/`
in the AppImage, and `Contents/Resources/doc/` in the macOS bundle. Help → User Guide opens the
book that matches the interface language. The PDFs are generated from `doc/usage*.md` by
`packaging/make_usage_pdf.py`, which needs markdown, PyMuPDF and Chrome; they are committed, so a
normal build does not run it.

### Linux

```bash
./package_installer.sh              # build and package (Qt 6)
./package_installer.sh --qt5        # the same, built against Qt 5
./package_installer.sh --skip-build # package the existing dist/ as it is
./package_installer.sh --no-clean   # reuse the existing build directory
```

| Result | What it is |
|---|---|
| `U3LogicAnalyzer-<ver>-linux-<arch>.tar.gz` | archive with `install.sh` / `uninstall.sh` |
| `U3LogicAnalyzer-<ver>-linux-<arch>.deb` | `sudo apt install ./<file>.deb`, removed with `sudo apt remove u3logicanalyzer` |
| `U3LogicAnalyzer-<ver>-<arch>.AppImage` | runs without installing, comes with a `.run.sh` next to it |

A Qt 6 build carries a `-qt6` tag in the file names, so the packages of the two Qt versions do not
overwrite each other. The archive and the deb install the application into `/opt/U3LogicAnalyzer`
(as root) or `~/.local/opt/U3LogicAnalyzer` (as a normal user), together with the menu entry, a
hicolor icon tree and AppStream metadata - without that metadata a software centre reads nothing
about the app and shows a placeholder tile.

> A deb installed from a file does not come from a software source, so a software centre does not
> list it as installed and cannot remove it either. Use `apt` / `dpkg` (or Synaptic).

**Notes on the AppImage**

- Ubuntu 24.04 and later ship no `libfuse2`, so starting it directly fails with
  `dlopen(): error loading libfuse.so.2`. Use `<file>.run.sh` (recommended: no root, no FUSE),
  `--appimage-extract-and-run`, or install `libfuse2`.
- Dropping `uruntime-<arch>` into `dist/` before packaging produces an AppImage that needs no FUSE.
- On the first run `AppRun` registers the launcher and the icons under `~/.local/share`, which is
  what makes the shell show the application by name and icon. Set `U3LA_NO_INTEGRATION=1` to skip it.

### macOS

```bash
./package_installer.sh              # build + package (Qt 6)
./package_installer.sh --no-clean   # reuse the existing build directory
```

The result is `dist/U3LogicAnalyzer-<version>-git-<revision>-macos-<arch>.dmg`, holding the `.app`
and a link to `/Applications`; the application is installed by dragging it into that folder.

- The volume name and the file name both carry the version and the revision. Two images of the same
  name make Finder reuse the window size it remembered (`FXRecentFolders` takes precedence over the
  `WindowBounds` in `.DS_Store`); the suffix prevents that reuse.
- The background image, the icon positions and the window size of the installer come from
  `packaging/macos/dmg-settings.py`; the background image itself is produced by
  `packaging/macos/make-dmg-background.py`. Both are part of the repository.
- `dmgbuild` is required: `pip install 'dmgbuild==1.6.1'`. Newer versions call
  `diskutil image --plist`, which macOS 13 does not support, and packaging fails. Without dmgbuild
  the script falls back to `hdiutil`: the image is still produced, but without background or icon
  layout. The script looks for `dmgbuild` on `PATH` and in `${PV_SYSROOT}/bin`; set `DMGBUILD_BIN`
  to the full path when it lives elsewhere.
- The application is ad-hoc signed and not notarised, so the first launch has to be started with
  right-click → Open.
- Do not run the application from `dist/` before packaging, and do not modify files inside the
  bundle. Both break the seal of the code signature, and packaging then reports
  `a sealed resource is missing`. The script runs `codesign --verify --deep --strict` beforehand and
  asks for a rebuild when it fails.

## udev rules (Linux, without root)

By default the `/dev/bus/usb/*` nodes belong to root, so libusb fails with `LIBUSB_ERROR_ACCESS`:
`lsusb` lists the device while the application cannot find it.

```bash
sudo ./install_udev_rules.sh            # install
sudo ./install_udev_rules.sh --remove   # remove again
```

| Rule file | Devices |
|---|---|
| `99-weact-ch32h417.rules` | `1a86:5537` (runtime interfaces) and `1a86:fe17` (the HID interface used by the IAP update) |
| `99-fx2lafw.rules` | `1d50:608c` / `1d50:608d`, the FX2 based 8- and 16-channel boards |

Unplug and replug the device afterwards. Installing the deb puts the rules into
`/etc/udev/rules.d/` as part of the package.

## FX2 firmware

`fx2lafw` drives the analyzers built on a Cypress FX2 that run the open source fx2lafw firmware
(Saleae Logic and its clones, the USBee AX/DX family, the sigrok fx2grok boards). An FX2 has no
flash of its own: the firmware is downloaded into its RAM by the driver and is gone as soon as the
board loses power, which is why the files have to be there every time.

The files are in `firmware/` (`fx2lafw-*.fw`) and the build installs them to
`share/sigrok-firmware/`. The application also points `SIGROK_FIRMWARE_DIR` at its own copy; a
value coming from the environment wins.

## Adding a driver of your own

1. Create `your-device/` under `libsigrok/src/hardware/`
2. Write `api.c` (required), `protocol.c`, `protocol.h`
3. Add the sources to `LIBSIGROK_SOURCES` in `libsigrok/CMakeLists.txt`
4. Add `#define HAVE_HW_YOUR_DEVICE 1` to `libsigrok/config.h.cmake`
5. Add `set(HAVE_HW_YOUR_DEVICE 1)` to `libsigrok/CMakeLists.txt`
6. Run `./build.sh` again

> The two drivers that are there share the device protocol but no translation unit: every global
> symbol carries a prefix such as `ch32h417_libusb_`, so that building both cannot end up with
> duplicate definitions. Re-run the CMake configure after adding sources (the file list is a GLOB).

## Build problems

**`collect2: ld returned 1`, the exe cannot be written**
- A previous instance is still running and holds it. Close the application
  (Windows: `taskkill /F /IM U3LogicAnalyzer.exe`) and build again.

**libsigrok changed but the application behaves the same**
- libsigrok installs into `install/` and the application links against that copy. Install again and
  copy `install/bin/libsigrok*.dll` into `build_cmake/logicanalyzer_build/` (Windows).

**A pile of odd errors after switching Qt major**
- The CMake cache still points at the old Qt. Delete `build_cmake/` (or `$U3_BUILD_DIR`) and start over.

**An incremental build after a dependency upgrade only links, it does not recompile**
- pacman stores headers with the timestamps from the package, so a new header can be "older" than
  the existing `.obj` and ninja sees no reason to rebuild. Touch the upgraded headers
  (`glib.h`, `glibconfig.h`, `zip.h`, `boost/version.hpp`, `Python.h`) or use `--clean`.

**Python fails with `Failed to import encodings module`**
- `PYTHONHOME` is missing or wrong. On Windows it must be `/mingw64`, and no outside `PYTHONPATH`
  should be set.

**The macOS dmg reports an unsupported system version on macOS 13**
- The Qt in use has a `minos` above 13.0 and `build.sh` follows it when raising
  `LSMinimumSystemVersion`. Use a Qt built against 13.0 and point `PV_QT_PREFIX` at it, see the
  macOS section above.

**macOS reports `a sealed resource is missing`**
- The seal of the `.app` is broken, usually because the application was run from `dist/` before
  packaging (Python writes `__pycache__` into the framework) or because files inside the bundle were
  edited. Rebuild a clean application with `./build.sh --package` and package again.

**`dmgbuild` fails with `diskutil: unrecognized option --plist`**
- The installed dmgbuild is too new. Pin it: `pip install 'dmgbuild==1.6.1'`.
