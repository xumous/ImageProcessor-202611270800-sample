# 光影工坊 XuVision Studio

> 静态单文件专业图像处理器 · 使用、构建与发布手册  
> 版本 1.0.0 · 作者：徐某（署名仅出现在“关于”对话框和源码注释中）

![主界面（快速调整页）](docs/assets/main.png)

*主界面（快速调整页）*

## 1. 项目简介

光影工坊是一款面向摄影师的桌面图像处理器，覆盖“导入 → RAW 解码 → 胶片模拟 → 基础与局部调整 → 特效 → 水印 → 导出 /
批处理”的完整工作流。

程序完全使用 C++17 与 Qt 6 Widgets 编写：主窗口来自 Qt Designer 的
mainwindow.ui，参数面板、查看器、直方图、曲线编辑器等由代码构建。所有像素算法均为手写实现，不依赖 OpenCV 等第三方图像库。

界面采用真实透明玻璃：窗口本身透明，通过 Windows DWM 的亚克力/云母模糊透出下层桌面，再叠加半透明面板与高光描边；内置 8
套主题，可调玻璃不透明度和模糊开关。

性能方面：所有重循环通过 QtConcurrent 按行/按列并行，循环体保持 SIMD 友好；预览使用缩小图实时渲染，导出使用原始分辨率；RAW 使用
LibRaw 静态库完整解码，失败时自动提取内嵌 JPEG 预览兜底。

最终交付为单个 EXE（静态 Qt + 静态 MinGW 运行库），在没有任何 Qt 环境的 Windows 10/11 x64 上双击即可运行。

## 1.1 本次跨平台修复（v1.0.0 修订）

本版本针对 Windows / Linux / Android 三端反馈的实际问题做了以下修复，并重新构建了对应产物：

- **缩放后调色尺寸反复跳**：预览渲染固定使用同一个预览长边，取消了“拖动时半分辨率、松开后恢复”的临时降采样。
  旧逻辑会让放大后的图像在调节颜色的过程中瞬间缩小一半再跳回，现在任何参数变化都不会改变显示尺寸。
- **Linux 桌面缺少 xcb 平台插件**：把 Qt 5.14.2 的 `qxcb` 平台插件源码、xcb 扩展以及 musl 版
  `libxcb/libxkbcommon/libXau/libXdmcp` 静态库一起编译进可执行文件。程序启动时按环境自动选择：
  有 `DISPLAY` 用 `xcb`，无显示用 `linuxfb`，也可显式 `-platform xcb/linuxfb/vnc`。
  仍保持单文件、无外部 Qt 依赖。
- **Linux 字体目录报错**：启动前把 `QT_QPA_FONTDIR` 指向 `/usr/share/fonts` 等真实目录，
  不再出现 `.../C:/Qt/5.14.2-static-musl/lib/fonts` 这种 Windows 前缀路径；内嵌 Noto Sans SC 仍然生效。
- **Android 透明叠加**：Android 没有桌面合成器，主窗口改为完全不透明背景，切换面板/对话框时
  上一页不会再透出来；桌面端继续保留 DWM 玻璃效果。
- **Android 打开图片落在程序目录**：默认起始目录改为公共相册
  `/storage/emulated/0/DCIM/Camera`、`/DCIM`、`/Pictures`，并显式声明读写外部存储权限。
- **Android 界面太小**：清单开启 `android.app.auto_screen_scale_factor=true`，让 Qt 按屏幕密度缩放；
  同时新增“视图 → 界面缩放”（100%/125%/150%/175%/200%），可整体放大字体、内边距与图标。
  页签字号保持固定，避免放大后最后两个页签被挤出左栏。

## 2. 界面与截图

主界面分为标题栏、左侧暗房工作台（10 个页签）、中央查看器与胶片条、右侧直方图与曲线、底部状态栏。下图是应用“电影青橙”预设后的实际界面。

![胶片页：胶片/相纸、颗粒、光晕、眩光、柔光镜](docs/assets/film.png)

*胶片页：胶片/相纸、颗粒、光晕、眩光、柔光镜*

![“关于”对话框：唯一显示作者署名的地方](docs/assets/about.png)

*“关于”对话框：唯一显示作者署名的地方*

## 3. 完整功能清单

下表按模块列出全部可用功能。所有功能都有对应的参数、界面控件和持久化字段，导出与预览共用同一条渲染流水线。

|           |                                                                                                                                                                                                                    |
|-----------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **文件与导入** | 单张/多张/文件夹打开、拖放、剪贴板粘贴、最近文件、EXIF 显示；JPG/PNG/BMP/GIF/ICO/TGA/PNM 等常用格式；ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF 等 RAW（LibRaw 完整解码，失败时自动提取内嵌预览）。                                                                            |
| **胶片模拟**  | 15 款胶片：Portra 400/800、Ektar 100、Gold 200、UltraMax 400、Superia 400、Velvia 50、Provia 100F、Cinestill 800T、Tri-X 400、HP5 Plus 400、Acros 100 II、Kodachrome 64、Vista 200、Lomo 800；7 款相纸；强度、胶片曝光、自动测光、放大曝光、黄/洋红滤镜、预闪、EDR。 |
| **空间效果**  | 颗粒（强度/大小/粗糙度/彩色比例）、光晕 Halation（强度/范围/高光保护）、眩光 Glare、柔光镜（黑柔/白柔/珠光）、场景宽容度映射、对比遮罩、镜头柔化、暗角（强度/中心/羽化）。                                                                                                                  |
| **明暗**    | 曝光、亮度、对比度、高光、阴影、白色色阶、黑色色阶、伽马、输入黑场/白场；RGB 主曲线与红/绿/蓝通道曲线（单调三次插值，无过冲）。                                                                                                                                                |
| **颜色**    | 白平衡（色温 2000–12000K、色调、RGB 微调、灰世界自动白平衡）、饱和度、自然饱和度、色相偏移、HSL 八色区（每区色相/饱和/明度）、阴影/中间调/高光三色调平衡、分离色调。                                                                                                                     |
| **细节**    | 清晰度、纹理、去雾、锐化（强度/半径/阈值）、亮度降噪、色彩降噪；全部为手写卷积/双边近似/暗通道算法。                                                                                                                                                               |
| **特效**    | 高斯模糊、动感模糊、径向模糊、像素化、色调分离、伪彩色、Sobel 边缘、二值化（固定/自适应）、浮雕、柔光、双色调、素描、反色。                                                                                                                                                  |
| **视觉工具**  | 自定义灰度权重、均值滤波、伽马、对数/反色/分段线性拉伸/色调分离/伪彩色五种函数变换、固定/自适应阈值、Sobel 叠加、肤色人脸定位、人脸区域柔化提亮。                                                                                                                                     |
| **几何**    | 90° 旋转、任意角度校正（自动裁掉透明角）、水平/垂直翻转、裁剪（自由/1:1/4:3/3:2/16:9/5:4）、输出缩放、色彩空间（sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020）。                                                                                                    |
| **水印**    | 文字或图片水印；九宫格位置与平铺；字体、字号、颜色、透明度、旋转、边距、图片宽度比例。                                                                                                                                                                        |
| **导出**    | JPG/PNG/BMP/TIFF（8 位或 16 位）/ICO；JPEG 质量、输出尺寸、文件名模板（%name% %film% %paper% %date% %time% %index%）；可选同时导出 33³ .cube 3D LUT。                                                                                           |
| **批量处理**  | 文件/文件夹批量加入、预设套用、输出目录/格式/质量统一设置、逐张进度与日志。                                                                                                                                                                            |
| **界面与配置** | 8 套主题（浅色/深色/亚克力灰/蓝紫霓虹/森林翡翠/玫瑰金/极简纯白/极简深空）、模糊开关、玻璃不透明度、预览长边、线程数、撤销层数、剪切提示、默认导出参数、窗口几何、最近文件，全部持久化。                                                                                                                   |
| **编辑体验**  | 撤销/重做（带 500ms 合并）、复制/粘贴设置、重置全部、预设保存/删除/导入/导出、前后对比分屏、缩放/平移、快捷键、拖放。                                                                                                                                                  |

## 4. 模块与调用关系

所有模块通过“参数集合”解耦：界面只修改参数并发出“已修改”通知，引擎读取参数完成渲染。下图与下表说明各模块的职责和调用方向。

![4. 模块与调用关系](docs/assets/arch_zh.png)

|                              |                                                                                             |
|------------------------------|---------------------------------------------------------------------------------------------|
| **main.cpp**                 | 程序入口；初始化应用元信息、静态插件、字体、日志；处理命令行参数与截图/自检模式。                                                   |
| **xu_mainwindow**            | 主窗口：加载 mainwindow.ui、构建全部参数面板、连接动作与快捷键、管理文件列表/撤销栈/渲染调度/导入导出/批处理/主题。                         |
| **xu_params**                | 参数集合 XuParams：几何、白平衡、明暗、颜色、细节、胶片、特效、视觉、水印、导出等全部字段；JSON/二进制序列化；曲线数学。                         |
| **xu_engine**                | 渲染引擎：几何 → 白平衡 → 曝光 → 胶片 → 空间效果 → 明暗/曲线 → 颜色 → 细节 → 特效 → 视觉工具 → 颗粒/水印 → 色彩空间/缩放；预览缓存；LUT 烘焙。 |
| **xu_image**                 | 手写图像算子：曝光、模糊、锐化、降噪、去雾、Sobel、阈值、伪彩色、浮雕、素描、HSL、颜色平衡、直方图、色彩空间等。                                |
| **xu_film**                  | 胶片/相纸资料库与外观渲染：特性曲线、色彩矩阵、染色、预闪、Y/M 滤镜、自动测光。                                                  |
| **xu_face**                  | 纯手写人脸定位：缩略图肤色分割、形态学闭运算、连通域、长宽比/面积打分。                                                        |
| **xu_io / xu_exif**          | 图像读写：Qt + LibRaw + 内嵌 JPEG 预览 + 手写 8/16 位 TIFF 写出；EXIF 常用字段解析。                              |
| **xu_settings / xu_presets** | QSettings 持久化；内置与用户预设的 JSON 读写、导入导出、删除。                                                     |
| **xu_theme / xu_glass**      | 8 套主题与样式表；DWM 亚克力/云母模糊、圆角、深色标题栏。                                                            |
| **xu_widgets**               | 自定义控件：查看器、直方图、曲线编辑器、玻璃分组框、滑块行/下拉/开关/颜色控件、胶片条。                                               |
| **xu_dialogs / xu_batch**    | 关于、设置、导出、水印、缩放对话框；批量任务执行器与进度界面。                                                             |

### 4.1 关键调用链

- 导入：openPath → xuLoadImage（LibRaw / 内嵌预览 / Qt）→ XuEngine::setSource → 生成预览 → 安排渲染。
- 实时编辑：控件回调 → 修改 XuParams → markChanged → recordUndo + 110ms 防抖 → XuEngine::render（后台线程）→
  displayResult → 查看器/直方图。
- 导出：quickExport → xuShowExportDialog → XuEngine::renderPipeline（原始分辨率）→ 可选 xuExportCubeLut →
  xuSaveImage（JPG/PNG/BMP/TIFF 8/16 位）。
- 批量：xuShowBatchDialog → XuBatchRunner::run → 逐张 xuLoadImage → renderPipeline → xuBuildExportPath → xuSaveImage。
- 预设：xuPresetByName → applyParams → 延迟重建面板 → 渲染；撤销/重做保存完整参数快照。

## 5. 依赖获取与静态构建（已实际验证）

本工程在 Windows 10/11 x64 上使用以下工具链验证通过：Qt 6.8.1 静态构建（C:\Qt\6.8.1\static-mingw）、MinGW-w64 GCC 13.1（C:
\Qt\Tools\mingw1310_64）、LibRaw 0.21.2 源码（已随工程附带）。

**第一步：构建 LibRaw 静态库（third_party\libraw\LibRaw-0.21.2\buildfiles）**

```powershell
qmake libraw.pro "CONFIG-=debug_and_release" "CONFIG+=release" "CONFIG+=staticlib"
mingw32-make -j8
# 生成 release-x86_64\liblibraw.a
```

**第二步：构建主程序（Release，静态 Qt）**

```powershell
$env:PATH="C:\Qt\6.8.1\static-mingw\bin;C:\Qt\Tools\mingw1310_64\bin;"+$env:PATH
qmake XuVisionStudio.pro
mingw32-make -j8
# 输出 XuVisionStudio.exe（约 24.6 MB）
```

工程文件中的 CONFIG += static 分支会自动加上 -static、QTPLUGIN（qwindows/qmodernwindowsstyle/qjpeg/qgif/qico）并定义
QT_STATIC_APP，因此无需手工复制任何 DLL。

### 5.1 三平台五种产物构建矩阵（全部实测通过）

同一份源码通过 qmake 条件分支适配：Windows x64 使用 Qt 6.8.1 静态库，Windows x86 / Linux / Android 使用 Qt
5.14.2。所有产物均为单文件，目标机器无需安装 Qt、Ministro 或任何运行库。命令在项目根目录执行。

|                                      |                                                                                                                 |
|--------------------------------------|-----------------------------------------------------------------------------------------------------------------|
| **Windows 10/11 x64**                | Qt 6.8.1 静态 MinGW + GCC 13.1 → dist/windows/XuVisionStudio_x64.exe（静态单文件）                                       |
| **Windows 10/11 x86**                | Qt 5.14.2 静态 i686 + MSYS2 mingw-w64-i686-gcc 16 → dist/windows/XuVisionStudio_x86.exe（静态单文件）                    |
| **Linux x86_64（CentOS/Kali/Ubuntu）** | Qt 5.14.2 静态交叉编译（NDK Clang 18 + musl）+ 内置静态 `qxcb` → dist/linux/XuVisionStudio（X11 桌面 / linuxfb 控制台 / VNC 三种入口） |
| **Android 9+ arm64-v8a**             | Qt 5.14.2 Android + NDK r27 + JDK 11 → XuVisionStudio_arm64-v8a.apk（v2 签名，minSdk/targetSdk 28）                  |
| **Android 9+ armeabi-v7a**           | 同上，32 位 ABI → XuVisionStudio_armeabi-v7a.apk（v2 签名，minSdk/targetSdk 28）                                         |

```powershell
# ---------- 0) 依赖获取（已安装可跳过；fetch.py 已在工程 tools/ 内） ----------
python tools\fetch.py https://master.qt.io/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz deps\qtbase.tar.xz
python tools\fetch.py https://dl.google.com/android/repository/android-ndk-r21e-windows-x86_64.zip deps\android-ndk-r21e.zip
python tools\fetch.py https://mirrors.huaweicloud.com/gradle/gradle-5.5.1-bin.zip C:\dev\gradle-5.5.1-bin.zip
# JDK 11 可直接使用 Android Studio 自带的 jbr（C:\Program Files\Android\Android Studio\jbr）
# Linux 交叉编译所需的设备 mkspec 与启动器（工程内自带）
Copy-Item XuVisionStudio\platform\linux-musl-zig-g++ C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\mkspecs\devices\ -Recurse -Force
C:\Qt\Tools\mingw1310_64\bin\gcc.exe -O2 XuVisionStudio\tools\linux_launcher.c -o XuVisionStudio\tools\linux_launcher.exe
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcc_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcxx_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxlink_launcher.exe -Force

# ---------- Windows x64（Qt 6.8.1 静态） ----------
$env:Path="C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.1\static-mingw\bin;"+$env:Path
mkdir build-win64; cd build-win64
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Windows x86（Qt 5.14.2 静态 i686） ----------
# 32 位工具链：MSYS2 的 mingw-w64-i686-gcc（pacman -S mingw-w64-i686-gcc）
$env:Path="C:\msys64\mingw32\bin;C:\Qt\5.14.2-static-mingw73_32\bin;C:\Qt\Tools\mingw1310_64\bin;"+$env:Path
mkdir build-win32; cd build-win32
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Linux x86_64（Qt 5.14.2 静态 musl + 内置静态 qxcb） ----------
# 静态 Qt 本身用 -no-xcb 构建；xcb 平台插件由工程自带的源码 + third_party/linux-musl-xcb 静态库编译
# （libxcb / libxkbcommon / libXau / libXdmcp），最终一起链进单文件 ELF。
python tools\make_linux_wrappers.py
mkdir C:\qtbuild\qtlinux; cd C:\qtbuild\qtlinux
C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\configure.bat -prefix C:/Qt/5.14.2-static-musl -static -release -opensource -confirm-license -device linux-musl-zig-g++ -device-option CROSS_COMPILE=x86_64-linux-musl- -nomake examples -nomake tests -no-opengl -no-icu -no-dbus -no-xcb -no-eglfs -no-cups -no-gtk -no-pkg-config -no-strip
mingw32-make -j8; mingw32-make install
mkdir build-linux; cd build-linux
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec devices/linux-musl-zig-g++ CONFIG+=release
mingw32-make -j8

# ---------- Android（Qt 5.14.2 Android + NDK r27 + JDK 11） ----------
$env:ANDROID_NDK_ROOT="C:\Users\Happy\AppData\Local\Android\Sdk\ndk\27.0.12077973"
$env:ANDROID_NDK_PLATFORM="android-28"
$env:ANDROID_SDK_ROOT="C:\Users\Happy\AppData\Local\Android\Sdk"
$env:JAVA_HOME="C:\jdk11\jdk-11.0.2"
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec android-clang "ANDROID_ABIS=arm64-v8a" CONFIG+=release
mingw32-make -j8
# androiddeployqt 生成 Gradle 工程；若它把 compileSdkVersion 写成 SDK 里最高的预览版，
# 把 android-build/gradle.properties 的 androidCompileSdkVersion 改为 28，再用 gradlew assembleRelease。
androiddeployqt --input android-XuVisionStudio-deployment-settings.json --output android-build --apk dist\XuVisionStudio_arm64-v8a.apk --android-platform android-28 --release
# 用 1000 年有效期密钥签名（arm64 与 armeabi-v7a 各签一次）
java -jar apksigner.jar sign --ks XuVisionStudio.keystore --ks-pass pass:xumou2026 --ks-key-alias xumou --key-pass pass:xumou2026 --v1-signing-enabled true --v2-signing-enabled true --out dist\XuVisionStudio_arm64-v8a.apk dist\XuVisionStudio_arm64-v8a_unsigned.apk
```

```bash
# ---------- Linux: static ELF / zero dependency ----------
chmod +x dist/linux/XuVisionStudio
file dist/linux/XuVisionStudio
ldd dist/linux/XuVisionStudio          # must print: not a dynamic executable
./dist/linux/XuVisionStudio --self-test DSC09175.JPG out.jpg
./dist/linux/XuVisionStudio                       # 有 DISPLAY 时自动使用内置 xcb，直接出现桌面窗口
./dist/linux/XuVisionStudio -platform xcb         # 显式指定 X11（Kali/Ubuntu/CentOS 桌面）
sudo ./dist/linux/XuVisionStudio -platform linuxfb   # run from a text console (Ctrl+Alt+F3)
./dist/linux/XuVisionStudio -platform vnc:size=1500x920:port=5900   # GUI over VNC, no X11 needed

# ---------- Android: signature, ABI, no Ministro ----------
aapt dump badging dist\android\XuVisionStudio_arm64-v8a.apk | findstr sdkVersion
java -jar apksigner.jar verify --verbose dist\android\XuVisionStudio_arm64-v8a.apk
adb install -r dist\android\XuVisionStudio_arm64-v8a.apk
```

## 6. 静态单文件与零依赖验证

最终 EXE 静态链接了 Qt6Core/Gui/Widgets/Concurrent、LibRaw、MinGW 的 libgcc/libstdc++/winpthread，以及 JPEG/GIF/ICO 图片插件与
Windows 平台插件。

验证方法一（依赖表）：在 PowerShell 执行 objdump -p XuVisionStudio.exe | findstr "DLL Name"，输出中只应出现
KERNEL32.dll、USER32.dll、GDI32.dll、SHELL32.dll、ADVAPI32.dll、ole32.dll、dwmapi.dll 等系统 DLL，不应出现 Qt6*.dll、libgcc_s_*
.dll、libstdc++-6.dll、libwinpthread-1.dll。

验证方法二（干净机器）：把 EXE 单独复制到一台没有安装 Qt、没有编译器的 Windows 10/11 x64 机器（或全新虚拟机），双击运行，能正常打开图片、调整、导出即通过。

验证方法三（自检）：命令行执行 XuVisionStudio.exe --self-test 照片.jpg 输出.jpg，程序会无界面完成一次完整胶片渲染并输出
SELF_TEST_OK；同理 --lut-test 输出.cube 可验证 LUT 烘焙。

```powershell
objdump -p .\XuVisionStudio.exe | findstr "DLL Name"
.\XuVisionStudio.exe --self-test .\photo.jpg .\out.jpg
.\XuVisionStudio.exe --self-test .\photo.jpg .\out16.tif --16bit
.\XuVisionStudio.exe --lut-test .\look.cube
```

## 7. 使用指南与快捷键

1. 点击“打开图片”或把文件拖入窗口；可一次选择多张，胶片条会显示缩略图。
2. 在左侧选择页签：快速调影调、胶片页挑胶片/相纸、明暗页调曲线、颜色页调 HSL、细节页锐化降噪、特效页加风格、视觉页跑算法、预设页套用风格。
3. 右侧直方图实时显示 RGB 与亮度分布；曲线编辑器支持 RGB/红/绿/蓝四通道，左键拖动、空白处点击新增点、右键删除点。
4. 按反斜杠开启前后对比分屏；按 W 进入白平衡吸管，点击画面中性灰区域即可校正。
5. 按 Ctrl+E 导出；在导出对话框中可设置 16 位 TIFF、尺寸、水印与 33³ .cube LUT。
6. 按 Ctrl+B 打开批处理，可对整组照片套用当前调整或任意预设。

### 7.1 快捷键

|                            |              |
|----------------------------|--------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | 打开 / 保存 / 导出 |
| `Ctrl+B`                   | 批处理          |
| `Ctrl+Z / Ctrl+Y`          | 撤销 / 重做      |
| `Ctrl+0 / Ctrl+1`          | 适应窗口 / 100%  |
| `Ctrl++ / Ctrl+-`          | 放大 / 缩小      |
| `\（反斜杠）`                   | 前后对比         |
| `W / F`                    | 白平衡吸管 / 人脸定位 |
| `← / →`                    | 上一张 / 下一张    |
| `F11 / Ctrl+,`             | 全屏 / 首选项     |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | 复制设置 / 粘贴设置  |

## 8. 配置、预设与日志

- 所有界面与渲染设置通过 QSettings 保存在注册表 HKEY_CURRENT_USER\Software\XuMou Studio\XuVisionStudio。
- 用户预设保存在 %APPDATA%\XuMou Studio\XuVisionStudio\presets（JSON，含作者字段），内置预设随程序编译。
- 日志写入 %USERPROFILE%\XuVisionStudio\logs\xu_vision.log；程序对未捕获异常安装兜底处理并记录。
- 窗口几何、主题、玻璃透明度、预览长边、线程数、撤销层数、导出目录/格式/质量/模板、最近文件都会在下次启动时恢复。

## 9. 故障排查

- RAW 打不开：程序会先尝试 LibRaw 完整解码，失败后自动扫描文件中的最大 JPEG 预览；若仍失败，请确认文件未损坏，或先用相机厂商软件导出
  DNG/TIFF。
- 玻璃不模糊：系统“设置 → 个性化 → 颜色 → 透明效果”需开启；远程桌面/部分虚拟机不支持 DWM 模糊，此时仍保持真实透明，只是不模糊。
- TIFF 打不开：导出的是标准无压缩 RGB TIFF，8 位或 16 位；如某些软件不识别，请改用 PNG。
- 导出很慢：全尺寸渲染是逐像素 CPU 算法，24MP 约十余秒属于正常；可先缩小预览调好参数，再导出。
- 界面文字发虚：请在 Windows 显示设置中保持 100%–150% 缩放；程序支持高 DPI。
- 程序异常：查看日志文件；日志中记录了启动参数、错误信息与关键步骤。

## 10. 许可与第三方

- 本项目以 GPL-3.0-or-later 发布；由于静态链接 Qt，整体按 GPL 兼容方式分发，源代码随本目录提供。
- Qt 6.8.1：LGPL-3.0 / GPL-3.0 双重许可；本程序使用静态链接，因此按 GPL 分发。
- LibRaw 0.21.2：LGPL-2.1 / CDDL-1.0 双重许可，静态链接于本程序。
- 所有胶片/相纸名称仅用于描述外观风格，商标归各自权利人所有。
- 作者署名：徐某。按需求，该署名只出现在“关于”对话框和源代码注释中，不出现在其它界面。

## 11. 两个版本

- 版本一 XuVisionStudio：英文标识符，便于跨平台阅读与二次开发；EXE 为 XuVisionStudio.exe。
- 版本二 XuVisionStudio-ZH：把类名、函数名、成员名、参数字段、C++ 关键字与基本类型全部替换为中文（通过 xu_cn_keywords.h
  宏实现），功能、界面、算法与版本一完全一致；EXE 为 XuVisionStudioZH.exe。
- 两个版本各自独立编译、独立生成单文件 EXE，可同时安装使用，设置与预设互不干扰。

> 本文档对应 XuVisionStudio 版本；构建命令相同，仅 EXE 名称与源码标识符不同。

## 12. 目录结构

- src/：全部 C++ 源码（公共工具、参数、图像算子、胶片、引擎、人脸、IO、EXIF、设置、预设、主题、玻璃、控件、对话框、批处理、主窗口）。
- ui/mainwindow.ui：Qt Designer 主界面骨架。
- res/：app.ico 与资源文件（编译进 EXE）。
- third_party/libraw/：LibRaw 0.21.2 源码与已编译静态库。
- docs/assets/：文档截图与架构图。
- tools/：中文版生成脚本、文档生成脚本。
- README*.md / README*.docx / README*.ppt：七种语言文档。

---

感谢使用光影工坊。愿它帮你把看到的画面，变成想要的照片。
