# 在 Android 上构建

[English](building-android.md) · [返回 README](../README_zh_CN.md)

本文记录 Android（arm64）目标的构建方法、环境要求，以及几处容易出错的地方。桌面平台的构建见[构建说明](building.zh_CN.md)。

## 当前状态

构建流程已完整可用。`script/android/build-apk.sh arm64` 完成配置、编译 `libU3LogicAnalyzer_arm64-v8a.so`、组装工程、修补生成的 Gradle 工程并执行 `gradlew assembleDebug`，产物是约 58 MB 的调试版 APK，位于 `$BUILD/android-build/build/outputs/apk/debug/`（见[打包 APK](#打包-apk)），包含波形显示、经 `UsbManager` 访问设备、协议解码以及中英文界面。

依赖栈由 `script/android/build-deps.sh` 构建到 libsigrokdecode。Boost 1.85.0 不在该脚本内，需要用同一套工具链单独构建；供解码器使用的 CPython 模块由 `script/android/rebuild-python.sh` 随后补齐。

依赖清单：

| 库 | 版本 | 说明 |
|---|---|---|
| libffi | 3.4.7 | glib 的依赖 |
| pcre2 | 10.45 | glib 的正则 |
| glib | 2.82.2 | 含 gio、gobject、gmodule，按共享库构建 |
| libusb | 1.0.27 | 设备访问，关闭 udev |
| libzip | 1.11.2 | 会话文件 |
| hidapi | 0.16.0 | IAP 固件升级 |
| Boost | 1.85.0 | filesystem、serialization |
| libsigc++ | 2.12.1 / 3.0.7 | glibmm 的依赖，两套都要 |
| glibmm | 2.66.7 | 提供 `glibmm-2.4` |
| CPython | 3.13.9 | libsigrokdecode 嵌入用，必须带 `-fPIC` |
| libsigrok | 仓库内 | 含 wch-ch32h417 驱动 |
| libsigrokcxx | 仓库内 | C++ 绑定 |
| libsigrokdecode | 仓库内 | 0.6.0，嵌入 CPython |
| libsigrokandroidutils | 0.1.0 | C++ 部分已并入仓库 |

## 环境要求

以下版本是本机实际验证过的组合：

| 组件 | 版本 | 位置 |
|---|---|---|
| JDK | Temurin 21.0.13.1 | 任意 |
| Android SDK | cmdline-tools 11076708 | 任意 |
| Android NDK | 26.3.11579264（r26d） | `$SDK/ndk/26.3.11579264` |
| build-tools | 34.0.0 与 36.0.0 | `$SDK/build-tools` |
| platforms | android-34 与 android-36 | `$SDK/platforms` |
| Qt for Android | 6.12.1，arm64-v8a | `$ANDROID_ROOT/qt/6.12.1/android_arm64_v8a` |
| meson | 1.12.1 | PATH |
| ninja | 1.13.2 | PATH |
| CMake | 4.x | PATH |

最低 API 定为 28。降到 21 时 glib 找不到 `iconv`，bionic 从 28 才提供。编译 SDK 必须是 36，`androidx.core` 1.17.0 在构建时会拒绝更低的版本。

SDK 组件的安装命令（需先接受许可）：

```bash
sdkmanager --sdk_root=$SDK "platform-tools" "platforms;android-34" "platforms;android-36" \
           "build-tools;34.0.0" "build-tools;36.0.0" "ndk;26.3.11579264"
```

Qt for Android 6.12.1 安装在 `$ANDROID_ROOT/qt/6.12.1/android_arm64_v8a`，由官方发布包的 `qtbase`、`qttools`、`qtsvg`、`qttranslations` 四个包解压到同一目录。`androiddeployqt` 取自桌面版静态 Qt 6.12.1 构建（见[构建说明](building.zh_CN.md#windows-静态-qt)），`QT_HOST_PATH` 默认为 `/d/msys64/mingw64/qt6-static-6.12.1`；主机 Qt 与 Android Qt 的版本必须一致。

脚本的工具链位置都取自环境变量，未设置时回退到搭建 Android 构建的那台机器的布局。`build-apk.sh` 用到的有 `ANDROID_ROOT`（含 `sdk/`、`qt/`、`src/`、`deps/` 的目录）、`ANDROID_BUILD_ROOT`（构建目录 `la_android`、`la_android_x86` 所在的盘，也可用 `ANDROID_BUILD_DIR` 直接指定目录）、`ANDROID_JAVA_HOME`（导出为 `JAVA_HOME`）、`GRADLE_USER_HOME`、`GRADLE_TMPDIR`、`QT_VERSION`（默认 6.12.1）、`QT_HOST_PATH`（提供 `androiddeployqt` 的桌面 Qt，默认 `/d/msys64/mingw64/qt6-static-6.12.1`）以及 `ANDROID_SDK_ROOT` / `ANDROID_NDK_ROOT`；`build-deps.sh` 与 `rebuild-python.sh` 使用同样的 `ANDROID_ROOT`、`ANDROID_SDK_ROOT`、`ANDROID_NDK_ROOT` 与 `ANDROID_DEPS`。机器不同时在运行脚本前设置对应变量，各脚本顶部的默认值即为说明。

## 构建依赖

```bash
# 含 sdk/、qt/、src/、deps/ 的目录，MSYS 风格路径
export ANDROID_ROOT=/path/to/android
export ANDROID_SDK_ROOT=$ANDROID_ROOT/sdk
export ANDROID_NDK_ROOT=$ANDROID_SDK_ROOT/ndk/26.3.11579264

./script/android/build-deps.sh arm64
```

脚本将源码下载到 `$ANDROID_ROOT/src`，产物安装到 `$ANDROID_ROOT/deps`。内存不足时用 `JOBS` 限制并行度。

### CPython 交叉编译

`build-deps.sh` 以 `--disable-shared` 和 `-fPIC` 构建 CPython 3.13.9，有三项前提：

1. **宿主 Python 必须是 3.13 且带头文件。** WorkBuddy 自带的 Python 是嵌入版，没有 `pyconfig.h`，configure 会拒绝。使用 NuGet 的 `python` 包（`https://www.nuget.org/api/v2/package/python/3.13.9`，解压后 `tools/` 内是完整安装），通过 `--with-build-python` 传入。
2. **必须带 `-fPIC`。** 否则链接 `libsigrokdecode.so` 时报 `relocation R_AARCH64_ADR_PREL_PG_HI21 cannot be used against symbol '_Py_TrueStruct'`。
3. **不可用的模块要禁用。** Android 没有 bz2、lzma、readline、curses、dbm 与 ssl，`Modules/Setup.local` 将它们列在 `*disabled*` 下（见 `build-deps.sh`）。

`make install` 会运行 `checksharedmods`，Windows 宿主 Python 无法解析，因此库与头文件改为手工复制，并向 `$DEPS/lib/pkgconfig` 写入 `python3.13`、`python3-embed`、`python3` 三个别名。

首次构建的 CPython 只含核心模块。`script/android/rebuild-python.sh` 以静态模块方式补上解码器会导入的模块（`_struct`、`math`、`binascii`、`zlib`、`_ctypes`、`_json`、`_pickle` 等），打包前运行一次。

### pkg-config 包装与路径修正

- **pkg-config 必须包一层。** meson 与 CMake 不读 `PKG_CONFIG_LIBDIR`，Windows 上的 pkg-config 会回退到 MSYS2 前缀，找到宿主 glib 与 libffi，报出 `archive member 'win64.o'`。`script/android/pkgconfig-android.cmd` 将搜索路径固定在 `$DEPS`。
- **`.pc` 前缀要改写。** meson 安装时写入 Windows 无法识别的 MSYS 风格路径（`/c/...` 之类），`build-deps.sh` 的 `fix_pc` 在每次安装后改为盘符路径（`C:/...`）。
- **glib 需要 gettext 替身。** bionic 没有 gettext，`script/android/proxy-libintl` 提供 meson 子项目，把每个字符串原样返回。
- **pthread 占位库。** Android 没有 `libpthread`，glib 的 `.pc` 却要求链接它，脚本生成一个空的 `libpthread.a`。

### 链接参数

- libsigrokdecode 需要 `-llog` 与 `-lz`。
- 所有 CMake 工程都需要 `-DPKG_CONFIG_EXECUTABLE=<wrapper>`。
- 所有共享库都带 `-Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384`。Android 15/16 在 16 KB 页设备上拒绝安装任一库仍有 4 KB 对齐 `LOAD` 段的包，`build-apk.sh` 检查每个 `.so`，不合规时在 Gradle 之前停止。

## 打包 APK

```bash
./script/android/build-apk.sh arm64
```

这是唯一入口。手工运行 ninja 会跳过 16 KB 页对齐检查、sigrok 与 glib 库的复制、IR 协议引擎、Python 运行时和 Gradle 工程修补，得到的包要么装不上，要么启动后解码器全部加载失败。

脚本在 arm64 下使用 `$ANDROID_BUILD_ROOT/la_android` 作为构建目录（x86_64 用 `$ANDROID_BUILD_ROOT/la_android_x86`，未验证），步骤为：

1. **配置并编译。** 使用 Qt 的 Android 工具链文件和 Ninja 生成器。目标名为 `U3LogicAnalyzer`，产物是 `libU3LogicAnalyzer_arm64-v8a.so`。
2. **生成 Gradle 工程。** `androiddeployqt` 在 `timeout 25` 内运行，随后结束它启动的 Java 进程。它在一秒内写出 `build.gradle`、`gradle.properties` 和 `AndroidManifest.xml`，之后交给 Gradle 守护进程，该进程会占用缓存锁，影响下面的正式构建。（不传 `--apk` 和 `--debug`：Qt 6 的 `--apk` 要一个路径参数而不是开关，`--debug` 更不是这个工具的选项——真正打包的是下面的 Gradle 构建。）CMake 通过 `qt_add_executable` 与 `qt_android_generate_deployment_settings` 生成 `deployment-settings.json`，androiddeployqt 直接读取。
3. **加入共享库。** 将 `libsigrok`、`libsigrokcxx`、`libsigrokdecode`、共享 glib（`libglib-2.0`、`libgobject-2.0`、`libgio-2.0`、`libgmodule-2.0`、`libgthread-2.0`）与 `libc++_shared.so` 复制到 `libs/arm64-v8a/`。文件名保持原样，`NEEDED` 中写的是不带 ABI 后缀的 `libsigrok.so`。
4. **构建 IR 引擎。** `script/android/build-irmp.sh` 生成 `libirmp.so`，`ir_irmp` 解码器通过 ctypes 按名字加载它，因此它必须与其他库放在一起。
5. **检查 16 KB 对齐**，逐个 `.so`。
6. **加入 Java 源码与资源。** `androiddeployqt` 把包源目录（`QT_ANDROID_PACKAGE_SOURCE_DIR`，即 `pulseview/android`：清单、`res/` 下的布局、配色、主题、图标与字符串）复制进生成的工程；脚本再覆盖复制 `pulseview/android/src/` 与 `res/xml/device_filter.xml`。`qtprovider_paths.xml` 只在 Qt 6.12 以前复制：Qt 6.12 自带 `@xml/qtprovider_paths`（`res/xml` 与 `res/xml-v30`），再复制一份会报 “Duplicate resources”。`device_filter.xml` 含 WCH 条目（`6790:21815`、`6790:57352`）及其他支持的设备，已纳入 Git 管理，由 `PulseViewActivity` 读取以建立 `UsbManager` 过滤。
7. **加入文档与译文。** 两份使用说明 PDF 复制到 `assets/doc/`；Qt 自带的 zh_CN、de、es、ru `qtbase_*.qm` 与 `qt_zh_CN.qm` 复制到 `assets/translations/`。
8. **加入 Python 运行时与解码器。** `script/android/make-python-runtime.py` 生成 `python313.zip`（标准库，以不压缩方式存储，因为嵌入的解释器没有 zlib，zipimport 无法读取 deflate 条目；固定时间戳使归档在两次构建间保持一致）、复制解码器并写出 `decoders.id`（解码器文件的 SHA-256 摘要）。应用将该摘要与上次解包的摘要比较，以决定是否重新解包，因此重装带新解码器的包无需先卸载。归档与脚本取自 `$DEPS/share/libsigrokdecode/decoders`，不是源码树；修改仓库中的解码器后要先复制过去。
9. **修补生成的工程**，由 `script/android/patch-apk-project.py` 完成。其中所有改动每次都会被重新生成，因此不能写在 Qt 模板里：
   - `build.gradle`：仓库替换为阿里云镜像；`useLegacyPackaging = false`（Android 16 将压缩的旧格式负载判为未按 16 KB 对齐）；`resConfig "en"` 替换为 `resourceConfigurations += ['en', 'zh']`（Qt 6.11 及更早的模板有此行，不替换则中文应用名在打包时被丢弃；Qt 6.12 的模板不再限制语言，那里只校验该行不存在）。
   - `gradle.properties`：`androidCompileSdkVersion=android-36` 与 `androidPackageName=com.weactstudio.u3logicanalyzer`。
   - `AndroidManifest.xml`：删除 `package` 属性（AGP 9 从 `build.gradle` 的 `namespace` 读取）。
   - `gradle-wrapper.properties`：Gradle 分发包地址替换为腾讯镜像。
   - 每项修改都会回读校验，静默失效时脚本直接失败。
10. **运行 Gradle。** 先最多尝试三次 `:compressDebugAssets`，因为工程重新生成后资源压缩器首次执行会失败、稍后重试即通过；再以私有的 `java.io.tmpdir`（`GRADLE_TMPDIR`）和 `--no-daemon` 执行 `assembleDebug`。

产物是 `$BUILD/android-build/build/outputs/apk/debug/` 下唯一的 `*.apk`。

### 关于 Python 运行时

构建目录里可能同时存在两份解码器与标准库：打包步骤从 `make-python-runtime.py` 的产物复制，应用在首次运行时解包到自己的私有目录，并在 `decoders.id` 变化时重新解包解码器。只有静态模块清单变化时才需要重新运行 `rebuild-python.sh`。

## 安卓工程结构

sigrok-androidutils 已并入仓库，不依赖外部检出：

```
pulseview/android/
├── AndroidManifest.xml
├── assetreader.{cpp,hpp}          基于 APK assets 的 sigrok 资源读取器
├── loghandler.{cpp,hpp}           将 libsigrok/libsigrokdecode 日志转到 logcat
├── res/
│   ├── layout/splash_view.xml     启动画面（Qt 启动期间的覆盖页）
│   ├── mipmap-*/ic_launcher.png   启动图标（透明 PNG，不使用自适应图标）
│   ├── values{,-night}/colors.xml 启动画面配色（浅色 / 深色主题）
│   ├── values{-de,-es,-ru,-zh}/strings-pv.xml   应用名、启动画面文字
│   ├── values{,-v29,-v31}/themes.xml   PvTheme：Activity 启动时使用的主题
│   └── xml/{device_filter,qtprovider_paths}.xml
├── src/com/weactstudio/u3logicanalyzer/
│   ├── PulseViewActivity.java     Activity、edge-to-edge、USB 权限申请
│   ├── PulseViewApplication.java  Application 对象
│   ├── MousePointerView.java      屏幕上的指针视图
│   └── Haptics.java               长按时的短振动
├── src/org/sigrok/androidutils/   sigrok-androidutils 的六个 Java 类
└── utils/lib/                     C++ 部分：envsetup.cpp、jvm_glue.cpp
```

C++ 文件通过 `android/utils/lib/` 编入主库，`JNI_OnLoad` 与 `srau_init_environment` 直接链接，不再单独编静态库。

平台相关的 C++ 代码在 `pulseview/pv/android/`：`android_platform.cpp`（全部 `pv::platform::*` 钩子）、`androidusb.cpp`、`cursor_bridge.cpp`、`density.cpp`。共享代码只调用 `pv/platform_hooks.hpp` 中的 `pv::platform::*`；桌面构建链接提供空实现的 `pv/platform_desktop.cpp`。

Java 源码必须放在 `src/` 下：Gradle 的 `java.srcDirs` 只认这个目录，放在别处不会参与编译，表现为启动时 `ClassNotFoundException`。

## 清单中的改动

上游的 `AndroidManifest.xml` 写于 2014 年，现代工具链会拒绝或行为不对：

| 位置 | 原值 | 现值 | 原因 |
|---|---|---|---|
| `<uses-sdk>` | min 12 / target 14 | 删除 | AGP 9 不允许在清单里控制 SDK 版本，改由 Gradle 的 `qtMinSdkVersion=28` 控制 |
| Activity 的 `exported` | 无 | `true` | targetSdk ≥ 31 时带 intent-filter 的组件必须显式声明 |
| `android:icon` | `@drawable/logo` | `@mipmap/ic_launcher` | 该 drawable 不存在，aapt 报错 |
| `android:roundIcon` | 有 | 删除 | 圆形图标使用自适应图标容器，Android 8+ 会渲染出不透明底色 |
| Ministro 的三个 meta-data | 有 | 删除 | Qt 5 的按需加载机制，Qt 6 已把库全部打进包 |
| `bundled_libs_resource_id` | 有 | 删除 | 指向不存在的 array 资源 |
| `android:pageSizeCompat` | 无 | `enabled` | 允许仍为 4 KB 对齐的库在 16 KB 页设备上加载 |
| Activity 的 `android:theme` | 无 | `@style/PvTheme` | 窗口背景和系统启动画面取启动覆盖页的底色，不用平台默认的白色 |

`pulseview/CMakeLists.txt` 通过 `QT_ANDROID_PACKAGE_SOURCE_DIR` 指向 `pulseview/android`。不设置的话 androiddeployqt 使用 Qt 自带的模板清单，启动 `QtActivity`，`PulseViewActivity` 中的 USB 权限申请永远不会执行：包能装能开，但认不到设备。

验证产物中的清单是否来自项目：

```bash
python -c "
import zipfile
d = zipfile.ZipFile('android-build-debug.apk').read('AndroidManifest.xml')
s = d.decode('utf-16-le', errors='ignore')
print('PulseViewActivity:', s.count('PulseViewActivity'))
"
```

## 触摸测试工具

`script/android/touch/` 是测试工具，不进入 APK。MIUI 拒绝 `adb shell input` 与 `monkey`，报 `SecurityException: Injecting input events requires INJECT_EVENTS`；`/dev/uinput` 不受该检查限制，因此 `pv_touch.c` 声明一块触摸屏，由输入核心像真实面板一样投递触摸。`build-touch.sh` 用 NDK 编译（产物已被 Git 忽略），`pv-touch.sh` 将其推送到 `/data/local/tmp`，以截图像素为单位执行 `tap x y [hold_ms]`、`swipe x1 y1 x2 y2 [steps]` 与 `hold [ms]`；`pvtouch.py` 封装同样的命令，并附带横屏窗口的截图比对。`pv_touch.c` 改动后必须重新编译并再次推送。

## 已知限制

- 只验证 arm64-v8a（`aarch64`），x86_64 模拟器目标未测试。
- libsigrok 需要 `-DDISABLE_WERROR=ON`，NDK 的 clang 比桌面编译器严格，`vcd.c` 与 demo 驱动中有几处警告会被当作错误。
- `build-apk.sh` 每次都会删除并重新生成 `$BUILD/android-build`，其中若存在被其他进程占用的文件，`rm -rf` 会让脚本中止。
