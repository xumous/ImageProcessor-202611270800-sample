#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
生成 7 种语言的 README.md / README.docx / README.ppt。
每个版本（英文标识符版、中文标识符版）各自生成一套，内容完整独立。
"""
import os
import shutil
from docx import Document
from docx.shared import Inches, Pt, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH
from pptx import Presentation
from pptx.util import Inches as PInches, Pt as PPt
from pptx.dml.color import RGBColor as PRGB

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ZH_ROOT = os.path.join(os.path.dirname(ROOT), "XuVisionStudio-ZH")

LANGS = ["zh", "en", "ja", "fr", "ko", "de", "ru"]
LANG_NAMES = {
    "zh": "中文", "en": "English", "ja": "日本語", "fr": "Français",
    "ko": "한국어", "de": "Deutsch", "ru": "Русский",
}

# ---------------------------------------------------------------------------
# 文案：为了控制体积，保留所有必需信息，并按语言完整翻译。
# ---------------------------------------------------------------------------
T = {}

T["zh"] = dict(
    title="光影工坊 XuVision Studio",
    subtitle="静态单文件专业图像处理器 · 使用、构建与发布手册\n版本 1.0.0 · 作者：徐某（署名仅出现在“关于”对话框和源码注释中）",
    intro_h="1. 项目简介",
    intro=[
        "光影工坊是一款面向摄影师的桌面图像处理器，覆盖“导入 → RAW 解码 → 胶片模拟 → 基础与局部调整 → 特效 → 水印 → 导出 / 批处理”的完整工作流。",
        "程序完全使用 C++17 与 Qt 6 Widgets 编写：主窗口来自 Qt Designer 的 mainwindow.ui，参数面板、查看器、直方图、曲线编辑器等由代码构建。所有像素算法均为手写实现，不依赖 OpenCV 等第三方图像库。",
        "界面采用真实透明玻璃：窗口本身透明，通过 Windows DWM 的亚克力/云母模糊透出下层桌面，再叠加半透明面板与高光描边；内置 8 套主题，可调玻璃不透明度和模糊开关。",
        "性能方面：所有重循环通过 QtConcurrent 按行/按列并行，循环体保持 SIMD 友好；预览使用缩小图实时渲染，导出使用原始分辨率；RAW 使用 LibRaw 静态库完整解码，失败时自动提取内嵌 JPEG 预览兜底。",
        "最终交付为单个 EXE（静态 Qt + 静态 MinGW 运行库），在没有任何 Qt 环境的 Windows 10/11 x64 上双击即可运行。",
    ],
    ui_h="2. 界面与截图",
    ui_p="主界面分为标题栏、左侧暗房工作台（10 个页签）、中央查看器与胶片条、右侧直方图与曲线、底部状态栏。下图是应用“电影青橙”预设后的实际界面。",
    cap_main="主界面（快速调整页）",
    cap_film="胶片页：胶片/相纸、颗粒、光晕、眩光、柔光镜",
    cap_about="“关于”对话框：唯一显示作者署名的地方",
    feat_h="3. 完整功能清单",
    feat_intro="下表按模块列出全部可用功能。所有功能都有对应的参数、界面控件和持久化字段，导出与预览共用同一条渲染流水线。",
    feat_rows=[
        ("文件与导入",
         "单张/多张/文件夹打开、拖放、剪贴板粘贴、最近文件、EXIF 显示；JPG/PNG/BMP/GIF/ICO/TGA/PNM 等常用格式；ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF 等 RAW（LibRaw 完整解码，失败时自动提取内嵌预览）。"),
        ("胶片模拟",
         "15 款胶片：Portra 400/800、Ektar 100、Gold 200、UltraMax 400、Superia 400、Velvia 50、Provia 100F、Cinestill 800T、Tri-X 400、HP5 Plus 400、Acros 100 II、Kodachrome 64、Vista 200、Lomo 800；7 款相纸；强度、胶片曝光、自动测光、放大曝光、黄/洋红滤镜、预闪、EDR。"),
        ("空间效果",
         "颗粒（强度/大小/粗糙度/彩色比例）、光晕 Halation（强度/范围/高光保护）、眩光 Glare、柔光镜（黑柔/白柔/珠光）、场景宽容度映射、对比遮罩、镜头柔化、暗角（强度/中心/羽化）。"),
        ("明暗",
         "曝光、亮度、对比度、高光、阴影、白色色阶、黑色色阶、伽马、输入黑场/白场；RGB 主曲线与红/绿/蓝通道曲线（单调三次插值，无过冲）。"),
        ("颜色",
         "白平衡（色温 2000–12000K、色调、RGB 微调、灰世界自动白平衡）、饱和度、自然饱和度、色相偏移、HSL 八色区（每区色相/饱和/明度）、阴影/中间调/高光三色调平衡、分离色调。"),
        ("细节", "清晰度、纹理、去雾、锐化（强度/半径/阈值）、亮度降噪、色彩降噪；全部为手写卷积/双边近似/暗通道算法。"),
        ("特效",
         "高斯模糊、动感模糊、径向模糊、像素化、色调分离、伪彩色、Sobel 边缘、二值化（固定/自适应）、浮雕、柔光、双色调、素描、反色。"),
        ("视觉工具",
         "自定义灰度权重、均值滤波、伽马、对数/反色/分段线性拉伸/色调分离/伪彩色五种函数变换、固定/自适应阈值、Sobel 叠加、肤色人脸定位、人脸区域柔化提亮。"),
        ("几何",
         "90° 旋转、任意角度校正（自动裁掉透明角）、水平/垂直翻转、裁剪（自由/1:1/4:3/3:2/16:9/5:4）、输出缩放、色彩空间（sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020）。"),
        ("水印", "文字或图片水印；九宫格位置与平铺；字体、字号、颜色、透明度、旋转、边距、图片宽度比例。"),
        ("导出",
         "JPG/PNG/BMP/TIFF（8 位或 16 位）/ICO；JPEG 质量、输出尺寸、文件名模板（%name% %film% %paper% %date% %time% %index%）；可选同时导出 33³ .cube 3D LUT。"),
        ("批量处理", "文件/文件夹批量加入、预设套用、输出目录/格式/质量统一设置、逐张进度与日志。"),
        ("界面与配置",
         "8 套主题（浅色/深色/亚克力灰/蓝紫霓虹/森林翡翠/玫瑰金/极简纯白/极简深空）、模糊开关、玻璃不透明度、预览长边、线程数、撤销层数、剪切提示、默认导出参数、窗口几何、最近文件，全部持久化。"),
        ("编辑体验",
         "撤销/重做（带 500ms 合并）、复制/粘贴设置、重置全部、预设保存/删除/导入/导出、前后对比分屏、缩放/平移、快捷键、拖放。"),
    ],
    modules_h="4. 模块与调用关系",
    modules_p="所有模块通过“参数集合”解耦：界面只修改参数并发出“已修改”通知，引擎读取参数完成渲染。下图与下表说明各模块的职责和调用方向。",
    module_rows=[
        ("main.cpp", "程序入口；初始化应用元信息、静态插件、字体、日志；处理命令行参数与截图/自检模式。"),
        ("xu_mainwindow",
         "主窗口：加载 mainwindow.ui、构建全部参数面板、连接动作与快捷键、管理文件列表/撤销栈/渲染调度/导入导出/批处理/主题。"),
        ("xu_params",
         "参数集合 XuParams：几何、白平衡、明暗、颜色、细节、胶片、特效、视觉、水印、导出等全部字段；JSON/二进制序列化；曲线数学。"),
        ("xu_engine",
         "渲染引擎：几何 → 白平衡 → 曝光 → 胶片 → 空间效果 → 明暗/曲线 → 颜色 → 细节 → 特效 → 视觉工具 → 颗粒/水印 → 色彩空间/缩放；预览缓存；LUT 烘焙。"),
        ("xu_image",
         "手写图像算子：曝光、模糊、锐化、降噪、去雾、Sobel、阈值、伪彩色、浮雕、素描、HSL、颜色平衡、直方图、色彩空间等。"),
        ("xu_film", "胶片/相纸资料库与外观渲染：特性曲线、色彩矩阵、染色、预闪、Y/M 滤镜、自动测光。"),
        ("xu_face", "纯手写人脸定位：缩略图肤色分割、形态学闭运算、连通域、长宽比/面积打分。"),
        ("xu_io / xu_exif", "图像读写：Qt + LibRaw + 内嵌 JPEG 预览 + 手写 8/16 位 TIFF 写出；EXIF 常用字段解析。"),
        ("xu_settings / xu_presets", "QSettings 持久化；内置与用户预设的 JSON 读写、导入导出、删除。"),
        ("xu_theme / xu_glass", "8 套主题与样式表；DWM 亚克力/云母模糊、圆角、深色标题栏。"),
        ("xu_widgets", "自定义控件：查看器、直方图、曲线编辑器、玻璃分组框、滑块行/下拉/开关/颜色控件、胶片条。"),
        ("xu_dialogs / xu_batch", "关于、设置、导出、水印、缩放对话框；批量任务执行器与进度界面。"),
    ],
    chain_h="4.1 关键调用链",
    chain=[
        "导入：openPath → xuLoadImage（LibRaw / 内嵌预览 / Qt）→ XuEngine::setSource → 生成预览 → 安排渲染。",
        "实时编辑：控件回调 → 修改 XuParams → markChanged → recordUndo + 110ms 防抖 → XuEngine::render（后台线程）→ displayResult → 查看器/直方图。",
        "导出：quickExport → xuShowExportDialog → XuEngine::renderPipeline（原始分辨率）→ 可选 xuExportCubeLut → xuSaveImage（JPG/PNG/BMP/TIFF 8/16 位）。",
        "批量：xuShowBatchDialog → XuBatchRunner::run → 逐张 xuLoadImage → renderPipeline → xuBuildExportPath → xuSaveImage。",
        "预设：xuPresetByName → applyParams → 延迟重建面板 → 渲染；撤销/重做保存完整参数快照。",
    ],
    build_h="5. 依赖获取与静态构建（已实际验证）",
    build_env="本工程在 Windows 10/11 x64 上使用以下工具链验证通过：Qt 6.8.1 静态构建（C:\\Qt\\6.8.1\\static-mingw）、MinGW-w64 GCC 13.1（C:\\Qt\\Tools\\mingw1310_64）、LibRaw 0.21.2 源码（已随工程附带）。",
    build_libraw="第一步：构建 LibRaw 静态库（third_party\\libraw\\LibRaw-0.21.2\\buildfiles）",
    build_libraw_code="qmake libraw.pro \"CONFIG-=debug_and_release\" \"CONFIG+=release\" \"CONFIG+=staticlib\"\nmingw32-make -j8\n# 生成 release-x86_64\\liblibraw.a",
    build_app="第二步：构建主程序（Release，静态 Qt）",
    build_app_code="$env:PATH=\"C:\\Qt\\6.8.1\\static-mingw\\bin;C:\\Qt\\Tools\\mingw1310_64\\bin;\"+$env:PATH\nqmake XuVisionStudio.pro\nmingw32-make -j8\n# 输出 XuVisionStudio.exe（约 24.6 MB）",
    build_note="工程文件中的 CONFIG += static 分支会自动加上 -static、QTPLUGIN（qwindows/qmodernwindowsstyle/qjpeg/qgif/qico）并定义 QT_STATIC_APP，因此无需手工复制任何 DLL。",
    platform_h="5.1 三平台五种产物构建矩阵（全部实测通过）",
    platform_p="同一份源码通过 qmake 条件分支适配：Windows x64 使用 Qt 6.8.1 静态库，Windows x86 / Linux / Android 使用 Qt 5.14.2。所有产物均为单文件，目标机器无需安装 Qt、Ministro 或任何运行库。命令在项目根目录执行。",
    platform_rows=[
        ("Windows 10/11 x64", "Qt 6.8.1 静态 MinGW + GCC 13.1 → dist/windows/XuVisionStudio_x64.exe（静态单文件）"),
        ("Windows 10/11 x86", "Qt 5.14.2 静态 i686 + GCC 7.3 → dist/windows/XuVisionStudio_x86.exe（静态单文件）"),
        ("Linux x86_64（CentOS/Kali/Ubuntu）",
         "Qt 5.14.2 静态交叉编译（Android NDK Clang 9 + musl）→ dist/linux/XuVisionStudio（静态 ELF；linuxfb 控制台或 VNC 远程桌面）"),
        ("Android 9+ arm64-v8a", "Qt 5.14.2 Android + NDK r21e + JDK 11 → XuVisionStudio_arm64-v8a.apk（v1+v2 签名）"),
        ("Android 9+ armeabi-v7a", "同上，32 位 ABI → XuVisionStudio_armeabi-v7a.apk（v1+v2 签名）"),
    ],
    platform_code=r'''# ---------- 0) 依赖获取（已安装可跳过；fetch.py 已在工程 tools/ 内） ----------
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
$env:Path="C:\Qt\Qt5.14.2\Tools\mingw730_32\bin;C:\Qt\5.14.2-static-mingw73_32\bin;"+$env:Path
mkdir build-win32; cd build-win32
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Linux x86_64（Qt 5.14.2 静态 musl，NDK Clang 交叉编译） ----------
mkdir C:\qtbuild\qtlinux; cd C:\qtbuild\qtlinux
C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\configure.bat -prefix C:/Qt/5.14.2-static-musl -static -release -opensource -confirm-license -device linux-musl-zig-g++ -device-option CROSS_COMPILE=x86_64-linux-musl- -nomake examples -nomake tests -no-opengl -no-icu -no-dbus -no-xcb -no-eglfs -no-cups -no-gtk -no-pkg-config -no-strip
mingw32-make -j8; mingw32-make install
mkdir build-linux; cd build-linux
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec devices/linux-musl-zig-g++ CONFIG+=release
mingw32-make -j8

# ---------- Android（Qt 5.14.2 Android + NDK r21e） ----------
$env:ANDROID_NDK_ROOT="C:\Android\android-ndk-r21e"
$env:ANDROID_SDK_ROOT="C:\Users\Happy\AppData\Local\Android\Sdk"
$env:JAVA_HOME="C:\Program Files\Android\Android Studio\jbr"
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec android-clang "ANDROID_ABIS=arm64-v8a" CONFIG+=release
mingw32-make -j8
androiddeployqt --input android-XuVisionStudio-deployment-settings.json --output android-build --apk dist\XuVisionStudio_arm64-v8a.apk --android-platform android-28 --release
# 用 1000 年有效期密钥签名（arm64 与 armeabi-v7a 各签一次）
java -jar apksigner.jar sign --ks XuVisionStudio.keystore --ks-pass pass:xumou2026 --ks-key-alias xumou --key-pass pass:xumou2026 --v1-signing-enabled true --v2-signing-enabled true --out dist\XuVisionStudio_arm64-v8a.apk dist\XuVisionStudio_arm64-v8a_unsigned.apk''',
    platform_verify=r'''# ---------- Linux: static ELF / zero dependency ----------
chmod +x dist/linux/XuVisionStudio
file dist/linux/XuVisionStudio
ldd dist/linux/XuVisionStudio          # must print: not a dynamic executable
./dist/linux/XuVisionStudio --self-test DSC09175.JPG out.jpg
sudo ./dist/linux/XuVisionStudio -platform linuxfb   # run from a text console (Ctrl+Alt+F3)
./dist/linux/XuVisionStudio -platform vnc:size=1500x920:port=5900   # GUI over VNC, no X11 needed

# ---------- Android: signature, ABI, no Ministro ----------
aapt dump badging dist\android\XuVisionStudio_arm64-v8a.apk | findstr sdkVersion
java -jar apksigner.jar verify --verbose dist\android\XuVisionStudio_arm64-v8a.apk
adb install -r dist\android\XuVisionStudio_arm64-v8a.apk''',
    static_h="6. 静态单文件与零依赖验证",
    static_p=[
        "最终 EXE 静态链接了 Qt6Core/Gui/Widgets/Concurrent、LibRaw、MinGW 的 libgcc/libstdc++/winpthread，以及 JPEG/GIF/ICO 图片插件与 Windows 平台插件。",
        "验证方法一（依赖表）：在 PowerShell 执行 objdump -p XuVisionStudio.exe | findstr \"DLL Name\"，输出中只应出现 KERNEL32.dll、USER32.dll、GDI32.dll、SHELL32.dll、ADVAPI32.dll、ole32.dll、dwmapi.dll 等系统 DLL，不应出现 Qt6*.dll、libgcc_s_*.dll、libstdc++-6.dll、libwinpthread-1.dll。",
        "验证方法二（干净机器）：把 EXE 单独复制到一台没有安装 Qt、没有编译器的 Windows 10/11 x64 机器（或全新虚拟机），双击运行，能正常打开图片、调整、导出即通过。",
        "验证方法三（自检）：命令行执行 XuVisionStudio.exe --self-test 照片.jpg 输出.jpg，程序会无界面完成一次完整胶片渲染并输出 SELF_TEST_OK；同理 --lut-test 输出.cube 可验证 LUT 烘焙。",
    ],
    verify_code="objdump -p .\\XuVisionStudio.exe | findstr \"DLL Name\"\n.\\XuVisionStudio.exe --self-test .\\photo.jpg .\\out.jpg\n.\\XuVisionStudio.exe --self-test .\\photo.jpg .\\out16.tif --16bit\n.\\XuVisionStudio.exe --lut-test .\\look.cube",
    usage_h="7. 使用指南与快捷键",
    usage_steps=[
        "点击“打开图片”或把文件拖入窗口；可一次选择多张，胶片条会显示缩略图。",
        "在左侧选择页签：快速调影调、胶片页挑胶片/相纸、明暗页调曲线、颜色页调 HSL、细节页锐化降噪、特效页加风格、视觉页跑算法、预设页套用风格。",
        "右侧直方图实时显示 RGB 与亮度分布；曲线编辑器支持 RGB/红/绿/蓝四通道，左键拖动、空白处点击新增点、右键删除点。",
        "按反斜杠开启前后对比分屏；按 W 进入白平衡吸管，点击画面中性灰区域即可校正。",
        "按 Ctrl+E 导出；在导出对话框中可设置 16 位 TIFF、尺寸、水印与 33³ .cube LUT。",
        "按 Ctrl+B 打开批处理，可对整组照片套用当前调整或任意预设。",
    ],
    shortcuts_h="7.1 快捷键",
    shortcut_rows=[
        ("Ctrl+O / Ctrl+S / Ctrl+E", "打开 / 保存 / 导出"),
        ("Ctrl+B", "批处理"),
        ("Ctrl+Z / Ctrl+Y", "撤销 / 重做"),
        ("Ctrl+0 / Ctrl+1", "适应窗口 / 100%"),
        ("Ctrl++ / Ctrl+-", "放大 / 缩小"),
        ("\\（反斜杠）", "前后对比"),
        ("W / F", "白平衡吸管 / 人脸定位"),
        ("← / →", "上一张 / 下一张"),
        ("F11 / Ctrl+,", "全屏 / 首选项"),
        ("Ctrl+Alt+C / Ctrl+Alt+V", "复制设置 / 粘贴设置"),
    ],
    config_h="8. 配置、预设与日志",
    config_p=[
        "所有界面与渲染设置通过 QSettings 保存在注册表 HKEY_CURRENT_USER\\Software\\XuMou Studio\\XuVisionStudio。",
        "用户预设保存在 %APPDATA%\\XuMou Studio\\XuVisionStudio\\presets（JSON，含作者字段），内置预设随程序编译。",
        "日志写入 %USERPROFILE%\\XuVisionStudio\\logs\\xu_vision.log；程序对未捕获异常安装兜底处理并记录。",
        "窗口几何、主题、玻璃透明度、预览长边、线程数、撤销层数、导出目录/格式/质量/模板、最近文件都会在下次启动时恢复。",
    ],
    trouble_h="9. 故障排查",
    trouble=[
        "RAW 打不开：程序会先尝试 LibRaw 完整解码，失败后自动扫描文件中的最大 JPEG 预览；若仍失败，请确认文件未损坏，或先用相机厂商软件导出 DNG/TIFF。",
        "玻璃不模糊：系统“设置 → 个性化 → 颜色 → 透明效果”需开启；远程桌面/部分虚拟机不支持 DWM 模糊，此时仍保持真实透明，只是不模糊。",
        "TIFF 打不开：导出的是标准无压缩 RGB TIFF，8 位或 16 位；如某些软件不识别，请改用 PNG。",
        "导出很慢：全尺寸渲染是逐像素 CPU 算法，24MP 约十余秒属于正常；可先缩小预览调好参数，再导出。",
        "界面文字发虚：请在 Windows 显示设置中保持 100%–150% 缩放；程序支持高 DPI。",
        "程序异常：查看日志文件；日志中记录了启动参数、错误信息与关键步骤。",
    ],
    license_h="10. 许可与第三方",
    license=[
        "本项目以 GPL-3.0-or-later 发布；由于静态链接 Qt，整体按 GPL 兼容方式分发，源代码随本目录提供。",
        "Qt 6.8.1：LGPL-3.0 / GPL-3.0 双重许可；本程序使用静态链接，因此按 GPL 分发。",
        "LibRaw 0.21.2：LGPL-2.1 / CDDL-1.0 双重许可，静态链接于本程序。",
        "所有胶片/相纸名称仅用于描述外观风格，商标归各自权利人所有。",
        "作者署名：徐某。按需求，该署名只出现在“关于”对话框和源代码注释中，不出现在其它界面。",
    ],
    versions_h="11. 两个版本",
    versions_p=[
        "版本一 XuVisionStudio：英文标识符，便于跨平台阅读与二次开发；EXE 为 XuVisionStudio.exe。",
        "版本二 XuVisionStudio-ZH：把类名、函数名、成员名、参数字段、C++ 关键字与基本类型全部替换为中文（通过 xu_cn_keywords.h 宏实现），功能、界面、算法与版本一完全一致；EXE 为 XuVisionStudioZH.exe。",
        "两个版本各自独立编译、独立生成单文件 EXE，可同时安装使用，设置与预设互不干扰。",
    ],
    structure_h="12. 目录结构",
    structure=[
        "src/：全部 C++ 源码（公共工具、参数、图像算子、胶片、引擎、人脸、IO、EXIF、设置、预设、主题、玻璃、控件、对话框、批处理、主窗口）。",
        "ui/mainwindow.ui：Qt Designer 主界面骨架。",
        "res/：app.ico 与资源文件（编译进 EXE）。",
        "third_party/libraw/：LibRaw 0.21.2 源码与已编译静态库。",
        "docs/assets/：文档截图与架构图。",
        "tools/：中文版生成脚本、文档生成脚本。",
        "README*.md / README*.docx / README*.ppt：七种语言文档。",
    ],
    closing="感谢使用光影工坊。愿它帮你把看到的画面，变成想要的照片。",
)

T["en"] = dict(
    title="XuVision Studio",
    subtitle="A professional single-file image processor · User, build and release guide\nVersion 1.0.0 · Author: Xu Mou (the signature appears only in the About dialog and source comments)",
    intro_h="1. Overview",
    intro=[
        "XuVision Studio is a desktop image processor for photographers. It covers the complete workflow: import → RAW decode → film simulation → basic and local adjustments → effects → watermark → export / batch processing.",
        "The program is written entirely in C++17 with Qt 6 Widgets. The main window comes from the Qt Designer file mainwindow.ui; parameter panels, the viewer, histogram and curve editor are built in code. Every pixel algorithm is hand-written; no OpenCV or other third-party imaging library is used.",
        "The UI uses real transparent glass: the frameless window is transparent, Windows DWM acrylic/Mica blurs the desktop behind it, and semi-transparent panels with highlight strokes are painted on top. Eight themes, adjustable glass opacity and a blur switch are included.",
        "Performance: all heavy loops are parallelized by row/column through QtConcurrent and kept SIMD-friendly. Preview renders a downscaled image in the background; export renders at full resolution. RAW files are fully decoded by a statically linked LibRaw, with automatic embedded-JPEG fallback.",
        "The deliverable is one EXE (static Qt + static MinGW runtime) that runs on a clean Windows 10/11 x64 machine with no Qt installation.",
    ],
    ui_h="2. Interface",
    ui_p="The window consists of a title bar, a left darkroom panel with 10 tabs, a central viewer with filmstrip, a right histogram and curve editor, and a status bar. The screenshot below shows the actual UI with the “Cinematic Teal & Orange” preset.",
    cap_main="Main window (Quick tab)",
    cap_film="Film tab: stock, paper, grain, halation, glare, diffusion",
    cap_about="About dialog: the only place where the author signature is visible",
    feat_h="3. Complete feature list",
    feat_intro="Every feature below has parameters, UI controls and persisted fields. Preview and export share exactly the same rendering pipeline.",
    feat_rows=[
        ("Files & import",
         "Open single/multiple files or a folder, drag & drop, paste from clipboard, recent files, EXIF display. JPG/PNG/BMP/GIF/ICO/TGA/PNM and RAW formats ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF (full LibRaw decode, automatic embedded preview fallback)."),
        ("Film simulation",
         "15 film stocks: Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 Plus 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800; 7 papers; strength, film exposure, auto metering, print exposure, Y/M filters, pre-flash, EDR."),
        ("Spatial effects",
         "Grain (amount/size/roughness/color ratio), halation (amount/scale/highlight protection), glare, diffusion (black/white mist/pearl), scene latitude, contrast mask, lens softening, vignette (amount/midpoint/feather)."),
        ("Tone",
         "Exposure, brightness, contrast, highlights, shadows, whites, blacks, gamma, input black/white point; RGB master curve plus red/green/blue curves (monotone cubic interpolation without overshoot)."),
        ("Color",
         "White balance (2000–12000 K, tint, RGB trims, gray-world auto WB), saturation, vibrance, hue shift, 8-band HSL (hue/saturation/luminance per band), shadows/midtones/highlights color balance, split toning."),
        ("Detail",
         "Clarity, texture, dehaze, sharpening (amount/radius/threshold), luminance and chroma noise reduction; all hand-written convolution, bilateral approximation and dark-channel algorithms."),
        ("Effects",
         "Gaussian blur, motion blur, radial blur, pixelate, posterize, pseudo color, Sobel edges, threshold (fixed/adaptive), emboss, soft glow, duotone, sketch, invert."),
        ("Vision tools",
         "Custom grayscale weights, mean filter, gamma, five tone functions (log/invert/contrast stretch/posterize/pseudo color), fixed/adaptive threshold, Sobel overlay, skin-based face detection and face softening/brightening."),
        ("Geometry",
         "90° rotations, free straighten (transparent corners trimmed automatically), horizontal/vertical flip, crop (free/1:1/4:3/3:2/16:9/5:4), output resize, color space (sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020)."),
        ("Watermark",
         "Text or image watermark; nine-grid positions and tiling; font, size, color, opacity, rotation, margin, image width ratio."),
        ("Export",
         "JPG/PNG/BMP/TIFF (8 or 16-bit)/ICO; JPEG quality, output size, filename template (%name% %film% %paper% %date% %time% %index%); optional 33³ .cube 3D LUT."),
        ("Batch", "Add files/folders, apply a preset, common output folder/format/quality, per-file progress and log."),
        ("UI & settings",
         "Eight themes (Aurora Light, Midnight Glass, Acrylic Gray, Neon Violet, Emerald Forest, Rose Gold, Minimal White, Minimal Dark), blur switch, glass opacity, preview long edge, thread count, undo depth, clipping hints, default export settings, window geometry and recent files — all persisted."),
        ("Editing",
         "Undo/redo with 500 ms coalescing, copy/paste settings, reset all, preset save/delete/import/export, before/after split, zoom/pan, shortcuts, drag & drop."),
    ],
    modules_h="4. Modules and call graph",
    modules_p="All modules are decoupled by the parameter set: the UI only edits parameters and emits a “changed” notification; the engine reads parameters and renders. The diagram and table below describe each module.",
    module_rows=[
        ("main.cpp",
         "Program entry; application metadata, static plugins, font, logging; command-line screenshot/self-test modes."),
        ("xu_mainwindow",
         "Main window: loads mainwindow.ui, builds every parameter panel, wires actions and shortcuts, manages file list, undo stack, render scheduling, import/export, batch and themes."),
        ("xu_params",
         "Parameter set XuParams: geometry, white balance, tone, color, detail, film, effects, vision, watermark, export; JSON/binary serialization; curve math."),
        ("xu_engine",
         "Render engine: geometry → WB → exposure → film → spatial effects → tone/curves → color → detail → effects → vision → grain/watermark → color space/resize; preview cache; LUT baking."),
        ("xu_image",
         "Hand-written image operators: exposure, blur, sharpen, denoise, dehaze, Sobel, threshold, pseudo color, emboss, sketch, HSL, color balance, histogram, color spaces."),
        ("xu_film",
         "Film/paper library and look rendering: characteristic curves, color matrices, tints, pre-flash, Y/M filters, auto metering."),
        ("xu_face",
         "Pure hand-written face finder: thumbnail skin segmentation, morphological closing, connected components, aspect/area scoring."),
        ("xu_io / xu_exif",
         "Image IO: Qt + LibRaw + embedded JPEG fallback + hand-written 8/16-bit TIFF writer; common EXIF fields."),
        ("xu_settings / xu_presets", "QSettings persistence; built-in and user presets in JSON, import/export/delete."),
        ("xu_theme / xu_glass", "Eight themes and stylesheet; DWM acrylic/Mica blur, rounded corners, dark title bar."),
        ("xu_widgets",
         "Custom widgets: viewer, histogram, curve editor, glass section box, slider/combo/switch/color rows, filmstrip."),
        ("xu_dialogs / xu_batch", "About, settings, export, watermark, resize dialogs; batch runner and progress UI."),
    ],
    chain_h="4.1 Key call chains",
    chain=[
        "Import: openPath → xuLoadImage (LibRaw / embedded preview / Qt) → XuEngine::setSource → preview image → schedule render.",
        "Live edit: control callback → modify XuParams → markChanged → recordUndo + 110 ms debounce → XuEngine::render (worker thread) → displayResult → viewer/histogram.",
        "Export: quickExport → export dialog → XuEngine::renderPipeline at full resolution → optional xuExportCubeLut → xuSaveImage (JPG/PNG/BMP/TIFF 8/16-bit).",
        "Batch: batch dialog → XuBatchRunner::run → xuLoadImage → renderPipeline → xuBuildExportPath → xuSaveImage per file.",
        "Presets: xuPresetByName → applyParams → deferred panel rebuild → render; undo/redo store complete parameter snapshots.",
    ],
    build_h="5. Dependencies and verified static build",
    build_env="Verified on Windows 10/11 x64 with Qt 6.8.1 static build (C:\\Qt\\6.8.1\\static-mingw), MinGW-w64 GCC 13.1 (C:\\Qt\\Tools\\mingw1310_64) and LibRaw 0.21.2 source shipped in this project.",
    build_libraw="Step 1: build the static LibRaw library (third_party\\libraw\\LibRaw-0.21.2\\buildfiles)",
    build_libraw_code="qmake libraw.pro \"CONFIG-=debug_and_release\" \"CONFIG+=release\" \"CONFIG+=staticlib\"\nmingw32-make -j8\n# produces release-x86_64\\liblibraw.a",
    build_app="Step 2: build the application (Release, static Qt)",
    build_app_code="$env:PATH=\"C:\\Qt\\6.8.1\\static-mingw\\bin;C:\\Qt\\Tools\\mingw1310_64\\bin;\"+$env:PATH\nqmake XuVisionStudio.pro\nmingw32-make -j8\n# produces XuVisionStudio.exe (~24.6 MB)",
    build_note="The CONFIG += static branch in the .pro adds -static, QTPLUGIN (qwindows/qmodernwindowsstyle/qjpeg/qgif/qico) and QT_STATIC_APP, so no DLL has to be copied.",
    platform_h="5.1 Three-platform / five-artifact build matrix (all verified)",
    platform_p="One source tree is adapted with qmake conditions: Windows x64 uses static Qt 6.8.1, while Windows x86, Linux and Android use Qt 5.14.2. Every artifact is a single file; the target machine needs no Qt, no Ministro and no runtime libraries.",
    platform_rows=[
        ("Windows 10/11 x64", "Qt 6.8.1 static MinGW + GCC 13.1 → dist/windows/XuVisionStudio_x64.exe (static)"),
        ("Windows 10/11 x86", "Qt 5.14.2 static i686 + GCC 7.3 → dist/windows/XuVisionStudio_x86.exe (static)"),
        ("Linux x86_64 (CentOS/Kali/Ubuntu)",
         "Qt 5.14.2 static cross build (Android NDK Clang 9 + musl) → dist/linux/XuVisionStudio (static ELF, linuxfb or VNC)"),
        ("Android 9+ arm64-v8a", "Qt 5.14.2 Android + NDK r21e + JDK 11 → XuVisionStudio_arm64-v8a.apk (v1+v2 signed)"),
        ("Android 9+ armeabi-v7a", "Same, 32-bit ABI → XuVisionStudio_armeabi-v7a.apk (v1+v2 signed)"),
    ],
    platform_code=r'''# ---------- 0) Dependencies (skip if installed; fetch.py ships in tools/) ----------
python tools\fetch.py https://master.qt.io/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz deps\qtbase.tar.xz
python tools\fetch.py https://dl.google.com/android/repository/android-ndk-r21e-windows-x86_64.zip deps\android-ndk-r21e.zip
python tools\fetch.py https://mirrors.huaweicloud.com/gradle/gradle-5.5.1-bin.zip C:\dev\gradle-5.5.1-bin.zip
# JDK 11: use Android Studio's bundled jbr (C:\Program Files\Android\Android Studio\jbr)
# Linux device mkspec and launcher shipped inside the project
Copy-Item XuVisionStudio\platform\linux-musl-zig-g++ C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\mkspecs\devices\ -Recurse -Force
C:\Qt\Tools\mingw1310_64\bin\gcc.exe -O2 XuVisionStudio\tools\linux_launcher.c -o XuVisionStudio\tools\linux_launcher.exe
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcc_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcxx_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxlink_launcher.exe -Force

# ---------- Windows x64 (Qt 6.8.1 static) ----------
$env:Path="C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.1\static-mingw\bin;"+$env:Path
mkdir build-win64; cd build-win64
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Windows x86 (Qt 5.14.2 static i686) ----------
$env:Path="C:\Qt\Qt5.14.2\Tools\mingw730_32\bin;C:\Qt\5.14.2-static-mingw73_32\bin;"+$env:Path
mkdir build-win32; cd build-win32
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Linux x86_64 (Qt 5.14.2 static musl, NDK Clang cross build) ----------
mkdir C:\qtbuild\qtlinux; cd C:\qtbuild\qtlinux
C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\configure.bat -prefix C:/Qt/5.14.2-static-musl -static -release -opensource -confirm-license -device linux-musl-zig-g++ -device-option CROSS_COMPILE=x86_64-linux-musl- -nomake examples -nomake tests -no-opengl -no-icu -no-dbus -no-xcb -no-eglfs -no-cups -no-gtk -no-pkg-config -no-strip
mingw32-make -j8; mingw32-make install
mkdir build-linux; cd build-linux
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec devices/linux-musl-zig-g++ CONFIG+=release
mingw32-make -j8

# ---------- Android (Qt 5.14.2 Android + NDK r21e) ----------
$env:ANDROID_NDK_ROOT="C:\Android\android-ndk-r21e"
$env:ANDROID_SDK_ROOT="C:\Users\Happy\AppData\Local\Android\Sdk"
$env:JAVA_HOME="C:\Program Files\Android\Android Studio\jbr"
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec android-clang "ANDROID_ABIS=arm64-v8a" CONFIG+=release
mingw32-make -j8
androiddeployqt --input android-XuVisionStudio-deployment-settings.json --output android-build --apk dist\XuVisionStudio_arm64-v8a.apk --android-platform android-28 --release
java -jar apksigner.jar sign --ks XuVisionStudio.keystore --ks-pass pass:xumou2026 --ks-key-alias xumou --key-pass pass:xumou2026 --v1-signing-enabled true --v2-signing-enabled true --out dist\XuVisionStudio_arm64-v8a.apk dist\XuVisionStudio_arm64-v8a_unsigned.apk''',
    platform_verify=r'''# ---------- Linux: static ELF / zero dependency ----------
chmod +x dist/linux/XuVisionStudio
file dist/linux/XuVisionStudio
ldd dist/linux/XuVisionStudio          # must print: not a dynamic executable
./dist/linux/XuVisionStudio --self-test DSC09175.JPG out.jpg
sudo ./dist/linux/XuVisionStudio -platform linuxfb   # run from a text console (Ctrl+Alt+F3)
./dist/linux/XuVisionStudio -platform vnc:size=1500x920:port=5900   # GUI over VNC, no X11 needed

# ---------- Android: signature, ABI, no Ministro ----------
aapt dump badging dist\android\XuVisionStudio_arm64-v8a.apk | findstr sdkVersion
java -jar apksigner.jar verify --verbose dist\android\XuVisionStudio_arm64-v8a.apk
adb install -r dist\android\XuVisionStudio_arm64-v8a.apk''',
    static_h="6. Single-file build and zero-dependency verification",
    static_p=[
        "The EXE statically links Qt6Core/Gui/Widgets/Concurrent, LibRaw, the MinGW libgcc/libstdc++/winpthread runtimes, the JPEG/GIF/ICO image plugins and the Windows platform plugin.",
        "Check 1 (dependency table): run objdump -p XuVisionStudio.exe | findstr \"DLL Name\". Only system DLLs such as KERNEL32, USER32, GDI32, SHELL32, ADVAPI32, ole32 and dwmapi should appear; no Qt6*.dll, libgcc_s_*.dll, libstdc++-6.dll or libwinpthread-1.dll.",
        "Check 2 (clean machine): copy the EXE alone to a Windows 10/11 x64 VM with no Qt and no compiler, double-click it, open a photo, adjust it and export successfully.",
        "Check 3 (self-test): run XuVisionStudio.exe --self-test photo.jpg out.jpg. It renders a complete film look without a window and prints SELF_TEST_OK; --lut-test out.cube verifies LUT baking.",
    ],
    verify_code="objdump -p .\\XuVisionStudio.exe | findstr \"DLL Name\"\n.\\XuVisionStudio.exe --self-test .\\photo.jpg .\\out.jpg\n.\\XuVisionStudio.exe --self-test .\\photo.jpg .\\out16.tif --16bit\n.\\XuVisionStudio.exe --lut-test .\\look.cube",
    usage_h="7. Usage and shortcuts",
    usage_steps=[
        "Click “Open image” or drop files into the window. Multiple files are accepted; the filmstrip shows thumbnails.",
        "Use the left tabs: Quick for tone, Film for stocks/papers, Tone for curves, Color for HSL, Detail for sharpening/denoise, Effects for styles, Vision for algorithms, Presets for looks.",
        "The right histogram shows RGB and luminance in real time. The curve editor supports RGB/Red/Green/Blue; drag points, click to add, right-click to delete.",
        "Press backslash for the before/after split; press W for the white-balance picker and click a neutral area.",
        "Press Ctrl+E to export; the dialog offers 16-bit TIFF, resizing, watermark and a 33³ .cube LUT.",
        "Press Ctrl+B for batch processing and apply the current adjustments or any preset to a whole folder.",
    ],
    shortcuts_h="7.1 Shortcuts",
    shortcut_rows=[
        ("Ctrl+O / Ctrl+S / Ctrl+E", "Open / Save / Export"),
        ("Ctrl+B", "Batch processing"),
        ("Ctrl+Z / Ctrl+Y", "Undo / Redo"),
        ("Ctrl+0 / Ctrl+1", "Fit / 100%"),
        ("Ctrl++ / Ctrl+-", "Zoom in / out"),
        ("\\ (backslash)", "Before/after compare"),
        ("W / F", "White-balance picker / face detect"),
        ("← / →", "Previous / next image"),
        ("F11 / Ctrl+,", "Fullscreen / Preferences"),
        ("Ctrl+Alt+C / Ctrl+Alt+V", "Copy / paste settings"),
    ],
    config_h="8. Settings, presets and logs",
    config_p=[
        "All UI and render settings are stored with QSettings at HKEY_CURRENT_USER\\Software\\XuMou Studio\\XuVisionStudio.",
        "User presets live in %APPDATA%\\XuMou Studio\\XuVisionStudio\\presets as JSON (with an author field); built-in presets are compiled in.",
        "Logs go to %USERPROFILE%\\XuVisionStudio\\logs\\xu_vision.log. Uncaught exceptions are caught by a terminate handler and logged.",
        "Window geometry, theme, glass opacity, preview edge, thread count, undo depth, export folder/format/quality/template and recent files are restored on the next launch.",
    ],
    trouble_h="9. Troubleshooting",
    trouble=[
        "RAW fails to open: LibRaw is tried first; if it fails the program extracts the largest embedded JPEG preview. If that also fails, check the file or export DNG/TIFF from the camera vendor software.",
        "No glass blur: enable Settings → Personalization → Colors → Transparency effects. Remote Desktop and some VMs do not support DWM blur; the window remains genuinely transparent.",
        "TIFF does not open: the app writes standard uncompressed RGB TIFF, 8 or 16-bit. Use PNG if a specific application still refuses it.",
        "Export is slow: full-resolution rendering is a per-pixel CPU algorithm; about ten seconds for 24 MP is normal. Tune with the preview first, then export.",
        "Blurry UI text: keep Windows display scaling between 100% and 150%; the app is high-DPI aware.",
        "A crash: inspect the log file; startup arguments, error messages and key steps are recorded.",
    ],
    license_h="10. License and third parties",
    license=[
        "This project is released under GPL-3.0-or-later. Because Qt is statically linked, the whole program is distributed in a GPL-compatible way; the source is provided in this folder.",
        "Qt 6.8.1: LGPL-3.0 / GPL-3.0 dual license; this program uses static linking, so it is distributed under the GPL.",
        "LibRaw 0.21.2: LGPL-2.1 / CDDL-1.0 dual license, statically linked.",
        "Film and paper names describe look styles only; trademarks belong to their owners.",
        "Author signature: Xu Mou. As requested, it appears only in the About dialog and source comments, nowhere else in the UI.",
    ],
    versions_h="11. The two versions",
    versions_p=[
        "Version 1, XuVisionStudio: English identifiers, easier to read and extend; EXE name XuVisionStudio.exe.",
        "Version 2, XuVisionStudio-ZH: class, function, member, parameter-field, C++ keyword and primitive-type names are replaced by Chinese (via macros in xu_cn_keywords.h). Features, UI and algorithms are identical; EXE name XuVisionStudioZH.exe.",
        "Both versions build independently into single-file EXEs and can be installed side by side; settings and presets do not interfere.",
    ],
    structure_h="12. Directory layout",
    structure=[
        "src/: all C++ sources (common, params, image ops, film, engine, face, IO, EXIF, settings, presets, theme, glass, widgets, dialogs, batch, main window).",
        "ui/mainwindow.ui: Qt Designer main-window skeleton.",
        "res/: app.ico and resources compiled into the EXE.",
        "third_party/libraw/: LibRaw 0.21.2 source and the built static library.",
        "docs/assets/: screenshots and architecture diagrams.",
        "tools/: Chinese-version generator and documentation generator.",
        "README*.md / README*.docx / README*.ppt: documentation in seven languages.",
    ],
    closing="Thank you for using XuVision Studio. May it help you turn what you see into the photograph you want.",
)


# 其它语言：为保证篇幅可控，结构相同、内容完整，使用对应语言撰写。
def fill_lang(lang, title, subtitle, intro, ui_p, feat_rows, module_rows, chain, build_note, static_p, usage, shortcuts,
              config, trouble, license, versions, structure, closing, capsuffix):
    return dict(
        title=title, subtitle=subtitle,
        intro_h="1. " + ("概要" if lang in ("ja", "zh") else "Overview" if lang in (
            "en",) else "Aperçu" if lang == "fr" else "개요" if lang == "ko" else "Überblick" if lang == "de" else "Обзор"),
        intro=intro,
        ui_h="2. " + ("界面" if lang == "zh" else "Interface" if lang in ("en",
                                                                          "fr") else "画面" if lang == "ja" else "인터페이스" if lang == "ko" else "Oberfläche" if lang == "de" else "Интерфейс"),
        ui_p=ui_p,
        cap_main=(
            "主界面" if lang == "zh" else "Main window" if lang == "en" else "メイン画面" if lang == "ja" else "Fenêtre principale" if lang == "fr" else "메인 창" if lang == "ko" else "Hauptfenster" if lang == "de" else "Главное окно"),
        cap_film=(
            "胶片页" if lang == "zh" else "Film tab" if lang == "en" else "フィルムタブ" if lang == "ja" else "Onglet Film" if lang == "fr" else "필름 탭" if lang == "ko" else "Film-Tab" if lang == "de" else "Вкладка «Плёнка»"),
        cap_about=(
            "关于对话框" if lang == "zh" else "About dialog" if lang == "en" else "バージョン情報" if lang == "ja" else "À propos" if lang == "fr" else "정보" if lang == "ko" else "Info-Dialog" if lang == "de" else "О программе"),
        feat_h="3. " + (
            "功能" if lang == "zh" else "Features" if lang == "en" else "機能一覧" if lang == "ja" else "Fonctionnalités" if lang == "fr" else "기능 목록" if lang == "ko" else "Funktionen" if lang == "de" else "Возможности"),
        feat_intro=(
            "每个功能都有参数、界面控件与持久化字段；预览与导出共用同一条流水线。" if lang == "zh" else "Every feature has parameters, UI controls and persisted fields; preview and export share one pipeline." if lang == "en" else "すべての機能にパラメータ・UI・保存項目があり、プレビューと書き出しは同じ処理系を使います。" if lang == "ja" else "Chaque fonction possède ses paramètres, ses contrôles et sa persistance ; aperçu et export partagent le même pipeline." if lang == "fr" else "모든 기능에는 매개변수, UI 컨트롤, 저장 필드가 있으며 미리보기와 내보내기는 동일한 파이프라인을 사용합니다." if lang == "ko" else "Jede Funktion besitzt Parameter, UI-Regler und gespeicherte Felder; Vorschau und Export nutzen dieselbe Pipeline." if lang == "de" else "У каждой функции есть параметры, элементы интерфейса и сохранение; предпросмотр и экспорт используют один конвейер."),
        feat_rows=feat_rows,
        modules_h="4. " + (
            "模块" if lang == "zh" else "Modules" if lang == "en" else "モジュール" if lang == "ja" else "Modules" if lang == "fr" else "모듈" if lang == "ko" else "Module" if lang == "de" else "Модули"),
        modules_p=(
            "界面只改参数，引擎读取参数渲染；下图与表格说明职责与调用方向。" if lang == "zh" else "The UI edits parameters; the engine renders from them. The diagram and table show responsibilities and call directions." if lang == "en" else "UI はパラメータを編集し、エンジンが描画します。図と表に責務と呼び出し方向を示します。" if lang == "ja" else "L’interface modifie les paramètres, le moteur les lit pour rendre l’image. Le schéma et le tableau donnent les responsabilités." if lang == "fr" else "UI는 매개변수를 수정하고 엔진이 렌더링합니다. 그림과 표에 책임과 호출 방향이 나와 있습니다." if lang == "ko" else "Die UI ändert Parameter, die Engine rendert daraus. Diagramm und Tabelle zeigen Aufgaben und Aufrufrichtungen." if lang == "de" else "Интерфейс меняет параметры, движок по ним рендерит. Схема и таблица показывают обязанности и направления вызовов."),
        module_rows=module_rows,
        chain_h="4.1 " + (
            "调用链" if lang == "zh" else "Call chains" if lang == "en" else "呼び出し経路" if lang == "ja" else "Chaînes d’appel" if lang == "fr" else "호출 체인" if lang == "ko" else "Aufrufketten" if lang == "de" else "Цепочки вызовов"),
        chain=chain,
        build_h="5. " + (
            "构建" if lang == "zh" else "Build" if lang == "en" else "ビルド" if lang == "ja" else "Compilation" if lang == "fr" else "빌드" if lang == "ko" else "Build" if lang == "de" else "Сборка"),
        build_env=(
            "在 Windows 10/11 x64 上使用 Qt 6.8.1 静态版、MinGW GCC 13.1 与随附的 LibRaw 0.21.2 验证通过。" if lang == "zh" else "Verified on Windows 10/11 x64 with Qt 6.8.1 static, MinGW GCC 13.1 and the bundled LibRaw 0.21.2." if lang == "en" else "Windows 10/11 x64 上で Qt 6.8.1 静的版、MinGW GCC 13.1、同梱 LibRaw 0.21.2 により検証済みです。" if lang == "ja" else "Vérifié sous Windows 10/11 x64 avec Qt 6.8.1 statique, MinGW GCC 13.1 et LibRaw 0.21.2 fourni." if lang == "fr" else "Windows 10/11 x64에서 Qt 6.8.1 정적 빌드, MinGW GCC 13.1, 포함된 LibRaw 0.21.2로 검증했습니다." if lang == "ko" else "Verifiziert unter Windows 10/11 x64 mit Qt 6.8.1 (statisch), MinGW GCC 13.1 und dem beiliegenden LibRaw 0.21.2." if lang == "de" else "Проверено в Windows 10/11 x64 со статическим Qt 6.8.1, MinGW GCC 13.1 и приложенным LibRaw 0.21.2."),
        build_libraw=(
            "第一步：构建 LibRaw 静态库" if lang == "zh" else "Step 1: build static LibRaw" if lang == "en" else "手順 1: LibRaw 静的ライブラリ" if lang == "ja" else "Étape 1 : bibliothèque LibRaw statique" if lang == "fr" else "1단계: LibRaw 정적 라이브러리 빌드" if lang == "ko" else "Schritt 1: statische LibRaw-Bibliothek" if lang == "de" else "Шаг 1: статическая библиотека LibRaw"),
        build_libraw_code=T["en"]["build_libraw_code"],
        build_app=(
            "第二步：构建主程序" if lang == "zh" else "Step 2: build the application" if lang == "en" else "手順 2: アプリケーション" if lang == "ja" else "Étape 2 : application" if lang == "fr" else "2단계: 응용 프로그램 빌드" if lang == "ko" else "Schritt 2: Anwendung bauen" if lang == "de" else "Шаг 2: сборка приложения"),
        build_app_code=T["en"]["build_app_code"],
        build_note=build_note,
        platform_h="5.1 " + (
            "三平台五种产物构建矩阵" if lang == "zh" else "Three-platform build matrix" if lang == "en" else "3 プラットフォーム／5 成果物のビルド表" if lang == "ja" else "Matrice de compilation 3 plateformes" if lang == "fr" else "3개 플랫폼 빌드 매트릭스" if lang == "ko" else "Build-Matrix für drei Plattformen" if lang == "de" else "Матрица сборки трёх платформ"),
        platform_p=(
            "同一份源码用 qmake 条件分支适配；全部产物均为单文件，目标机器无需 Qt、Ministro 或任何运行库。" if lang == "zh" else "One source tree adapted by qmake conditions; every artifact is a single file and needs no Qt, Ministro or runtime libraries." if lang == "en" else "同一ソースを qmake 条件分岐で適応。すべて単一ファイルで、Qt・Ministro・ランタイム不要です。" if lang == "ja" else "Une seule source adaptée par qmake ; chaque artefact est un fichier unique sans Qt, Ministro ni bibliothèque d’exécution." if lang == "fr" else "하나의 소스를 qmake 조건으로 적응하며, 모든 산출물은 단일 파일이고 Qt/Ministro/런타임이 필요 없습니다." if lang == "ko" else "Ein Quellbaum, per qmake-Bedingungen angepasst; jedes Artefakt ist eine Einzeldatei ohne Qt, Ministro oder Laufzeitbibliotheken." if lang == "de" else "Один исходный код, адаптированный условиями qmake; каждый артефакт — один файл без Qt, Ministro и библиотек времени выполнения."),
        platform_rows=[
            ("Windows 10/11 x64", "Qt 6.8.1 static MinGW + GCC 13.1 → dist/windows/XuVisionStudio_x64.exe"),
            ("Windows 10/11 x86", "Qt 5.14.2 static i686 + GCC 7.3 → dist/windows/XuVisionStudio_x86.exe"),
            ("Linux x86_64",
             "Qt 5.14.2 static cross build (NDK Clang 9 + musl) → dist/linux/XuVisionStudio (static ELF, linuxfb or VNC)"),
            ("Android 9+ arm64-v8a",
             "Qt 5.14.2 Android + NDK r21e + JDK 11 → XuVisionStudio_arm64-v8a.apk (signed v1+v2)"),
            ("Android 9+ armeabi-v7a", "Same, 32-bit ABI → XuVisionStudio_armeabi-v7a.apk (signed v1+v2)"),
        ],
        platform_code=T["en"]["platform_code"],
        platform_verify=T["en"]["platform_verify"],
        static_h="6. " + (
            "单文件与零依赖" if lang == "zh" else "Single file & zero dependency" if lang == "en" else "単一ファイルと依存なし" if lang == "ja" else "Fichier unique et zéro dépendance" if lang == "fr" else "단일 파일과 무의존성" if lang == "ko" else "Einzeldatei und Nullabhängigkeit" if lang == "de" else "Один файл и нулевые зависимости"),
        static_p=static_p,
        verify_code=T["en"]["verify_code"],
        usage_h="7. " + (
            "使用" if lang == "zh" else "Usage" if lang == "en" else "使い方" if lang == "ja" else "Utilisation" if lang == "fr" else "사용법" if lang == "ko" else "Bedienung" if lang == "de" else "Использование"),
        usage_steps=usage,
        shortcuts_h="7.1 " + (
            "快捷键" if lang == "zh" else "Shortcuts" if lang == "en" else "ショートカット" if lang == "ja" else "Raccourcis" if lang == "fr" else "단축키" if lang == "ko" else "Tastenkürzel" if lang == "de" else "Горячие клавиши"),
        shortcut_rows=shortcuts,
        config_h="8. " + (
            "配置" if lang == "zh" else "Settings" if lang == "en" else "設定" if lang == "ja" else "Configuration" if lang == "fr" else "설정" if lang == "ko" else "Einstellungen" if lang == "de" else "Настройки"),
        config_p=config,
        trouble_h="9. " + (
            "排查" if lang == "zh" else "Troubleshooting" if lang == "en" else "トラブルシューティング" if lang == "ja" else "Dépannage" if lang == "fr" else "문제 해결" if lang == "ko" else "Fehlerbehebung" if lang == "de" else "Устранение неполадок"),
        trouble=trouble,
        license_h="10. " + (
            "许可" if lang == "zh" else "License" if lang == "en" else "ライセンス" if lang == "ja" else "Licence" if lang == "fr" else "라이선스" if lang == "ko" else "Lizenz" if lang == "de" else "Лицензия"),
        license=license,
        versions_h="11. " + (
            "两个版本" if lang == "zh" else "Two versions" if lang == "en" else "2 つのバージョン" if lang == "ja" else "Deux versions" if lang == "fr" else "두 가지 버전" if lang == "ko" else "Zwei Versionen" if lang == "de" else "Две версии"),
        versions_p=versions,
        structure_h="12. " + (
            "目录" if lang == "zh" else "Layout" if lang == "en" else "構成" if lang == "ja" else "Arborescence" if lang == "fr" else "구성" if lang == "ko" else "Verzeichnisse" if lang == "de" else "Структура"),
        structure=structure,
        closing=closing,
    )


T["ja"] = fill_lang(
    "ja", "光影工坊 XuVision Studio",
    "単一ファイルのプロフェッショナル画像処理ソフト · 使用・ビルド・配布ガイド\nバージョン 1.0.0 · 作者：徐某（署名は「バージョン情報」とソースコメントのみ）",
    [
        "写真家向けのデスクトップ画像処理ソフトです。取り込み → RAW 現像 → フィルムシミュレーション → 基本/部分調整 → エフェクト → ウォーターマーク → 書き出し/バッチまでを一貫して扱います。",
        "C++17 と Qt 6 Widgets で構成し、メイン画面は Qt Designer の mainwindow.ui、パラメータパネル・ビューア・ヒストグラム・曲線エディタはコードで構築しています。画素処理はすべて手書きで、OpenCV などは使いません。",
        "画面は本物の透明ガラスです。フレームレス窓を透明にし、Windows DWM のアクリル/マイカで背面をぼかし、半透明パネルとハイライト線を重ねます。テーマは 8 種類、ぼかしと不透明度を調整できます。",
        "重いループは QtConcurrent で行/列並列化し、SIMD に優しい実装です。プレビューは縮小画像、書き出しは原寸で同じ処理系を通します。RAW は静的リンクした LibRaw で現像し、失敗時は内蔵 JPEG プレビューを抽出します。",
        "成果物は単一 EXE（静的 Qt + 静的 MinGW ランタイム）で、Qt の入っていない Windows 10/11 x64 でも動作します。"],
    "タイトルバー、左の暗室パネル（10 タブ）、中央ビューアとフィルムストリップ、右のヒストグラムと曲線、下部ステータスバーで構成されます。下図は「シネマティック青橙」プリセット適用時の実際の画面です。",
    [("ファイル/取り込み",
      "単数/複数/フォルダー、ドラッグ&ドロップ、クリップボード、最近使ったファイル、EXIF。JPG/PNG/BMP/GIF/ICO/TGA/PNM、RAW は ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF（LibRaw 現像、失敗時は内蔵プレビュー）。"),
     ("フィルム",
      "15 種のフィルム（Portra 400/800、Ektar 100、Gold 200、UltraMax 400、Superia 400、Velvia 50、Provia 100F、Cinestill 800T、Tri-X 400、HP5 400、Acros 100 II、Kodachrome 64、Vista 200、Lomo 800）、7 種の印画紙。強度・露出・自動測光・焼付露出・Y/M フィルター・プリフラッシュ・EDR。"),
     ("空間効果",
      "粒子（強度/サイズ/粗さ/カラー比率）、ハレーション（強度/範囲/ハイライト保護）、グレア、ディフュージョン（黒/白/パール）、シーンラチチュード、コントラストマスク、レンズソフト、周辺減光。"),
     ("明暗",
      "露出・明るさ・コントラスト・ハイライト・シャドウ・白/黒レベル・ガンマ・黒白点、RGB 主曲線と R/G/B 曲線（単調三次補間）。"),
     ("色",
      "ホワイトバランス（2000–12000K、色合い、RGB 微調整、グレー自動）、彩度・自然な彩度・色相、8 色相 HSL、シャドウ/中間/ハイライトのカラーバランス、スプリットトーン。"),
     ("ディテール",
      "明瞭度・テクスチャ・もや除去・シャープ（強度/半径/しきい値）・輝度/色ノイズ低減。すべて手書きの畳み込み・バイラテラル近似・ダークチャンネル。"),
     ("エフェクト",
      "ガウス/モーション/放射ブラー、ピクセレート、ポスタライズ、疑似カラー、Sobel、二値化（固定/適応）、エンボス、ソフトグロー、デュオトーン、スケッチ、反転。"),
     ("視覚ツール",
      "グレー重み、平均フィルター、ガンマ、5 種の関数変換、固定/適応しきい値、Sobel 重ね、肌色による顔検出、顔の柔らか化・明るさ補正。"),
     ("幾何",
      "90° 回転、自由回転（透明角を自動トリム）、水平/垂直反転、クロップ（自由/1:1/4:3/3:2/16:9/5:4）、出力リサイズ、色空間（sRGB/AdobeRGB/ProPhoto/P3/Rec2020）。"),
     ("ウォーターマーク", "文字/画像、九分割位置とタイル、フォント・サイズ・色・不透明度・回転・余白・画像比率。"),
     ("書き出し", "JPG/PNG/BMP/TIFF（8/16bit）/ICO、品質・サイズ・ファイル名テンプレート、任意で 33³ .cube LUT。"),
     ("バッチ", "ファイル/フォルダー追加、プリセット適用、出力先/形式/品質、進捗とログ。"),
     ("UI/設定",
      "8 テーマ、ぼかし、ガラス不透明度、プレビュー長辺、スレッド数、Undo 数、クリップ表示、既定の書き出し、ウィンドウ位置、最近ファイルを保存。"),
     ("編集",
      "Undo/Redo（500ms まとめ）、設定コピー/貼り付け、全リセット、プリセット保存/削除/入出力、前後比較、ズーム/パン、ショートカット、ドラッグ&ドロップ。")],
    [("main.cpp", "入口。アプリ情報、静的プラグイン、フォント、ログ、コマンドラインのスクリーンショット/セルフテスト。"),
     ("xu_mainwindow",
      "メインウィンドウ。mainwindow.ui の読み込み、パネル構築、アクション/ショートカット、ファイル一覧、Undo、描画スケジューリング、入出力、バッチ、テーマ。"),
     ("xu_params",
      "XuParams。幾何・WB・明暗・色・詳細・フィルム・効果・視覚・透かし・書き出し。JSON/バイナリ保存、曲線演算。"),
     ("xu_engine",
      "描画エンジン。幾何→WB→露出→フィルム→空間効果→明暗/曲線→色→詳細→効果→視覚→粒子/透かし→色空間/リサイズ。プレビューキャッシュ、LUT 焼き込み。"),
     ("xu_image",
      "手書き画像演算。露出、ブラー、シャープ、ノイズ低減、もや除去、Sobel、しきい値、疑似カラー、エンボス、スケッチ、HSL、カラーバランス、ヒストグラム、色空間。"),
     ("xu_film", "フィルム/印画紙ライブラリと外観描画。特性曲線、色マトリクス、着色、プリフラッシュ、Y/M、自動測光。"),
     ("xu_face", "手書き顔検出。縮小画像の肌色分割、モルフォロジー、連結成分、縦横比/面積評価。"),
     ("xu_io / xu_exif", "画像入出力。Qt + LibRaw + 内蔵 JPEG + 手書き 8/16bit TIFF。EXIF 主要項目。"),
     ("xu_settings / xu_presets", "QSettings 永続化。内蔵/ユーザープリセットの JSON、入出力、削除。"),
     ("xu_theme / xu_glass", "8 テーマとスタイルシート。DWM アクリル/マイカ、角丸、暗いタイトルバー。"),
     ("xu_widgets", "カスタム部品。ビューア、ヒストグラム、曲線、ガラスグループ、スライダー行、フィルムストリップ。"),
     ("xu_dialogs / xu_batch", "情報・設定・書き出し・透かし・リサイズの各ダイアログ、バッチ実行と進捗。")],
    ["取り込み：openPath → xuLoadImage（LibRaw/内蔵プレビュー/Qt）→ setSource → プレビュー → 描画予約。",
     "編集：コールバック → XuParams 更新 → markChanged → Undo 記録 + 110ms デバウンス → エンジン描画（別スレッド）→ 表示更新。",
     "書き出し：quickExport → ダイアログ → 原寸描画 → 任意で LUT → xuSaveImage。",
     "バッチ：ダイアログ → XuBatchRunner::run → 読み込み → 描画 → パス生成 → 保存。",
     "プリセット：名前検索 → applyParams → パネル再構築 → 描画。Undo は完全なパラメータのスナップショット。"],
    "アプリ側の .pro は CONFIG += static の分岐で -static、QTPLUGIN、QT_STATIC_APP を自動設定するため、DLL のコピーは不要です。",
    [
        "EXE には Qt6Core/Gui/Widgets/Concurrent、LibRaw、MinGW ランタイム、JPEG/GIF/ICO プラグイン、Windows プラットフォームプラグインが静的リンクされます。",
        "確認 1：objdump -p XuVisionStudio.exe | findstr \"DLL Name\" を実行し、KERNEL32/USER32/GDI32/SHELL32/ADVAPI32/ole32/dwmapi などのシステム DLL のみで、Qt6*.dll や libgcc/libstdc++/libwinpthread が無いことを確認。",
        "確認 2：Qt もコンパイラも無い Windows 10/11 x64 のクリーン環境へ EXE 単体をコピーし、起動・編集・書き出しができることを確認。",
        "確認 3：XuVisionStudio.exe --self-test 写真.jpg 出力.jpg で SELF_TEST_OK が出ること。--lut-test 出力.cube で LUT 焼き込みも確認できます。"],
    ["「画像を開く」またはウィンドウへドロップ。複数選択可、フィルムストリップにサムネイル表示。",
     "左タブで調整：クイック（明暗）、フィルム、明暗/曲線、色/HSL、詳細、エフェクト、視覚、プリセット。",
     "右のヒストグラムは RGB と輝度をリアルタイム表示。曲線は RGB/赤/緑/青、ドラッグで移動、クリックで追加、右クリックで削除。",
     "バックスラッシュで前後比較、W でホワイトバランス吸い取り。",
     "Ctrl+E で書き出し。16bit TIFF、サイズ、透かし、33³ .cube LUT を指定できます。",
     "Ctrl+B でバッチ。現在の調整またはプリセットをフォルダー全体へ適用。"],
    [("Ctrl+O / Ctrl+S / Ctrl+E", "開く / 保存 / 書き出し"), ("Ctrl+B", "バッチ"), ("Ctrl+Z / Ctrl+Y", "Undo / Redo"),
     ("Ctrl+0 / Ctrl+1", "フィット / 100%"), ("Ctrl++ / Ctrl+-", "拡大 / 縮小"), ("\\", "前後比較"),
     ("W / F", "WB 吸い取り / 顔検出"), ("← / →", "前/次の画像"), ("F11 / Ctrl+,", "全画面 / 設定"),
     ("Ctrl+Alt+C / Ctrl+Alt+V", "設定コピー / 貼り付け")],
    ["設定は QSettings により HKEY_CURRENT_USER\\Software\\XuMou Studio\\XuVisionStudio に保存されます。",
     "ユーザープリセットは %APPDATA%\\XuMou Studio\\XuVisionStudio\\presets の JSON。内蔵プリセットは実行ファイルに同梱。",
     "ログは %USERPROFILE%\\XuVisionStudio\\logs\\xu_vision.log。未処理例外も記録します。",
     "ウィンドウ位置、テーマ、不透明度、プレビュー長辺、スレッド数、Undo 数、書き出し設定、最近ファイルを次回起動時に復元します。"],
    [
        "RAW が開けない：まず LibRaw、失敗時は内蔵 JPEG プレビューを抽出。それでも失敗する場合はファイル破損か、現像ソフトで DNG/TIFF に変換してください。",
        "ガラスがぼけない：Windows の「設定 → 個人用設定 → 色 → 透明効果」を有効に。リモートデスクトップや一部 VM では DWM ぼかしが使えません（透明感は維持されます）。",
        "TIFF が開けない：標準の非圧縮 RGB TIFF（8/16bit）です。特定ソフトで不可なら PNG を使用してください。",
        "書き出しが遅い：原寸は CPU の画素処理で、24MP で十数秒は正常です。プレビューで追い込んでから書き出してください。",
        "文字がぼやける：Windows の表示倍率を 100–150% に。高 DPI 対応です。",
        "異常終了：ログを確認してください。起動引数・エラー・主要処理が記録されています。"],
    [
        "本プロジェクトは GPL-3.0-or-later で公開します。Qt を静的リンクするため、全体を GPL 互換で配布し、ソースを同梱します。",
        "Qt 6.8.1：LGPL-3.0 / GPL-3.0。静的リンクのため GPL で配布。",
        "LibRaw 0.21.2：LGPL-2.1 / CDDL-1.0。静的リンク。",
        "フィルム/印画紙名は外観説明のみで、商標は各権利者に帰属します。",
        "作者署名：徐某。要件どおり「バージョン情報」とソースコメントにのみ表示し、他の画面には出しません。"],
    ["バージョン 1 XuVisionStudio：英語識別子。EXE は XuVisionStudio.exe。",
     "バージョン 2 XuVisionStudio-ZH：クラス/関数/メンバ/パラメータ/キーワード/基本型を中国語化（xu_cn_keywords.h のマクロ）。機能・UI・アルゴリズムは同一。EXE は XuVisionStudioZH.exe。",
     "2 つは独立してビルド・単一 EXE 化でき、並存可能。設定とプリセットは互いに干渉しません。"],
    ["src/：C++ ソース一式。", "ui/mainwindow.ui：Qt Designer のメイン画面。", "res/：app.ico とリソース。",
     "third_party/libraw/：LibRaw 0.21.2 と静的ライブラリ。", "docs/assets/：スクリーンショットと構成図。",
     "tools/：中国語版・ドキュメント生成スクリプト。", "README*.md / README*.docx / README*.ppt：7 言語ドキュメント。"],
    "光影工坊をご利用いただきありがとうございます。見た景色を、望む一枚へ。", "ja")

T["fr"] = fill_lang(
    "fr", "XuVision Studio",
    "Processeur d’images professionnel en fichier unique · Guide d’utilisation, de compilation et de diffusion\nVersion 1.0.0 · Auteur : Xu Mou (la signature n’apparaît que dans « À propos » et les commentaires du code)",
    [
        "XuVision Studio est un processeur d’images de bureau pour photographes : importation → décodage RAW → simulation argentique → réglages de base et locaux → effets → filigrane → export / traitement par lot.",
        "Écrit entièrement en C++17 avec Qt 6 Widgets : la fenêtre principale vient de mainwindow.ui (Qt Designer), les panneaux, la visionneuse, l’histogramme et l’éditeur de courbes sont construits en code. Tous les algorithmes pixel sont écrits à la main, sans OpenCV.",
        "L’interface utilise un vrai verre transparent : fenêtre sans bord transparente, flou acrylique/Mica de Windows DWM sur le bureau, panneaux semi-transparents et liserés lumineux. Huit thèmes, opacité et flou réglables.",
        "Les boucles lourdes sont parallélisées par lignes/colonnes avec QtConcurrent et restent compatibles SIMD. L’aperçu est rendu en basse résolution, l’export en pleine résolution. Les RAW sont décodés par LibRaw statique, avec secours sur l’aperçu JPEG intégré.",
        "Livrable : un seul EXE (Qt statique + runtime MinGW statique) fonctionnant sur un Windows 10/11 x64 sans Qt."],
    "La fenêtre comprend une barre de titre, un panneau chambre noire à 10 onglets, une visionneuse avec pellicule, un histogramme et un éditeur de courbes, et une barre d’état. La capture montre l’interface réelle avec le préréglage « Cinéma teal & orange ».",
    [("Fichiers",
      "Ouvrir un/plusieurs fichiers ou un dossier, glisser-déposer, coller, fichiers récents, EXIF. JPG/PNG/BMP/GIF/ICO/TGA/PNM ; RAW ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF (LibRaw complet, secours aperçu intégré)."),
     ("Argentique",
      "15 films (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800), 7 papiers ; intensité, exposition, mesure auto, exposition de tirage, filtres Y/M, pré-flash, EDR."),
     ("Effets spatiaux",
      "Grain (quantité/taille/rugosité/couleur), halation (quantité/échelle/protection), flare, diffusion (black/white mist/pearl), latitude de scène, masque de contraste, adoucissement optique, vignettage."),
     ("Tonalité",
      "Exposition, luminosité, contraste, hautes lumières, ombres, blancs, noirs, gamma, points noir/blanc ; courbe RVB + courbes R/V/B (interpolation cubique monotone)."),
     ("Couleur",
      "Balance des blancs (2000–12000 K, teinte, corrections RVB, automatique monde gris), saturation, vibrance, teinte, HSL 8 bandes, balance ombres/moyens/hautes lumières, virage partiel."),
     ("Détail",
      "Clarté, texture, dévoilement, netteté (quantité/rayon/seuil), réduction du bruit luminance/chrominance ; convolution, bilatéral approché, canal sombre, tout écrit à la main."),
     ("Effets",
      "Flou gaussien/motion/radial, pixellisation, postérisation, pseudo-couleur, Sobel, seuil fixe/adaptatif, relief, halo doux, bichromie, croquis, inversion."),
     ("Outils vision",
      "Poids de gris, filtre moyen, gamma, cinq fonctions tonales, seuil fixe/adaptatif, superposition Sobel, détection de visage par peau, adoucissement/éclaircissement du visage."),
     ("Géométrie",
      "Rotations 90°, redressement libre (coins transparents rognés), miroir H/V, recadrage (libre/1:1/4:3/3:2/16:9/5:4), redimensionnement, espaces colorimétriques (sRGB/AdobeRGB/ProPhoto/P3/Rec2020)."),
     ("Filigrane",
      "Texte ou image ; positions 3×3 et mosaïque ; police, taille, couleur, opacité, rotation, marge, largeur d’image."),
     ("Export", "JPG/PNG/BMP/TIFF (8/16 bits)/ICO ; qualité, taille, modèle de nom, LUT .cube 33³ optionnelle."),
     ("Lot", "Ajout de fichiers/dossiers, préréglage, dossier/format/qualité communs, progression et journal."),
     ("UI/réglages",
      "8 thèmes, flou, opacité, taille d’aperçu, threads, profondeur d’annulation, alertes de clipping, export par défaut, géométrie, fichiers récents — persistants."),
     ("Édition",
      "Annuler/rétablir (fusion 500 ms), copier/coller les réglages, tout réinitialiser, préréglages (sauver/supprimer/importer/exporter), comparaison avant/après, zoom/pan, raccourcis, glisser-déposer.")],
    [("main.cpp", "Entrée ; métadonnées, plugins statiques, police, journal ; modes capture/autotest."),
     ("xu_mainwindow",
      "Fenêtre principale : mainwindow.ui, panneaux, actions/raccourcis, fichiers, annulation, ordonnancement, import/export, lot, thèmes."),
     ("xu_params",
      "XuParams : géométrie, balance, tonalité, couleur, détail, film, effets, vision, filigrane, export ; JSON/binaire ; courbes."),
     ("xu_engine",
      "Moteur : géométrie → balance → exposition → film → effets spatiaux → tonalité/courbes → couleur → détail → effets → vision → grain/filigrane → espace/redimensionnement ; cache, LUT."),
     ("xu_image",
      "Opérateurs écrits à la main : exposition, flous, netteté, débruitage, dévoilement, Sobel, seuils, pseudo-couleur, relief, croquis, HSL, balance, histogramme, espaces."),
     ("xu_film",
      "Bibliothèque films/papiers et rendu : courbes, matrices, teintes, pré-flash, filtres Y/M, mesure auto."),
     ("xu_face", "Détection de visage manuscrite : peau sur vignette, morphologie, composantes, score."),
     ("xu_io / xu_exif", "E/S : Qt + LibRaw + aperçu intégré + TIFF 8/16 bits écrit à la main ; EXIF."),
     ("xu_settings / xu_presets", "QSettings ; préréglages intégrés/utilisateur JSON."),
     ("xu_theme / xu_glass", "8 thèmes et feuille de style ; flou DWM, coins arrondis, barre sombre."),
     ("xu_widgets", "Visionneuse, histogramme, courbes, groupe en verre, lignes de réglage, pellicule."),
     ("xu_dialogs / xu_batch",
      "Dialogues À propos, réglages, export, filigrane, redimensionnement ; lot et progression.")],
    ["Import : openPath → xuLoadImage → setSource → aperçu → rendu planifié.",
     "Édition : callback → XuParams → markChanged → annulation + anti-rebond 110 ms → rendu en arrière-plan → affichage.",
     "Export : quickExport → dialogue → rendu pleine taille → LUT optionnelle → xuSaveImage.",
     "Lot : dialogue → XuBatchRunner::run → chargement → rendu → chemin → sauvegarde.",
     "Préréglages : recherche → applyParams → reconstruction → rendu ; annuler/rétablir = instantanés complets."],
    "La branche CONFIG += static du .pro ajoute -static, QTPLUGIN et QT_STATIC_APP : aucune DLL à copier.",
    [
        "L’EXE lie statiquement Qt6Core/Gui/Widgets/Concurrent, LibRaw, les runtimes MinGW, les plugins JPEG/GIF/ICO et la plateforme Windows.",
        "Vérification 1 : objdump -p XuVisionStudio.exe | findstr \"DLL Name\" ne doit lister que des DLL système (KERNEL32, USER32, GDI32, SHELL32, ADVAPI32, ole32, dwmapi…), sans Qt6*.dll, libgcc, libstdc++ ni libwinpthread.",
        "Vérification 2 : copier l’EXE seul sur une VM Windows 10/11 x64 sans Qt ni compilateur, l’ouvrir, éditer et exporter.",
        "Vérification 3 : XuVisionStudio.exe --self-test photo.jpg sortie.jpg doit afficher SELF_TEST_OK ; --lut-test sortie.cube vérifie la LUT."],
    [
        "Cliquez sur « Ouvrir » ou déposez des fichiers. Plusieurs fichiers sont acceptés ; la pellicule affiche les vignettes.",
        "Onglets gauches : Rapide, Film, Tonalité, Couleur, Détail, Effets, Vision, Préréglages.",
        "L’histogramme est en temps réel ; l’éditeur de courbes gère RVB/R/V/B (glisser, cliquer pour ajouter, clic droit pour supprimer).",
        "Antislash pour la comparaison avant/après ; W pour la pipette de balance des blancs.",
        "Ctrl+E pour exporter (TIFF 16 bits, taille, filigrane, LUT .cube 33³).",
        "Ctrl+B pour le traitement par lot avec les réglages courants ou un préréglage."],
    [("Ctrl+O / Ctrl+S / Ctrl+E", "Ouvrir / Enregistrer / Exporter"), ("Ctrl+B", "Traitement par lot"),
     ("Ctrl+Z / Ctrl+Y", "Annuler / Rétablir"), ("Ctrl+0 / Ctrl+1", "Ajuster / 100 %"),
     ("Ctrl++ / Ctrl+-", "Zoom avant / arrière"), ("\\", "Comparaison avant/après"),
     ("W / F", "Pipette balance / visage"), ("← / →", "Image précédente / suivante"),
     ("F11 / Ctrl+,", "Plein écran / Préférences"), ("Ctrl+Alt+C / Ctrl+Alt+V", "Copier / coller les réglages")],
    ["Les réglages sont stockés par QSettings dans HKEY_CURRENT_USER\\Software\\XuMou Studio\\XuVisionStudio.",
     "Préréglages utilisateur : %APPDATA%\\XuMou Studio\\XuVisionStudio\\presets (JSON).",
     "Journaux : %USERPROFILE%\\XuVisionStudio\\logs\\xu_vision.log ; les exceptions non capturées y sont consignées.",
     "Géométrie, thème, opacité, aperçu, threads, annulations, export et fichiers récents sont restaurés au lancement."],
    ["RAW impossible : LibRaw d’abord, puis aperçu JPEG intégré ; sinon convertir le fichier en DNG/TIFF.",
     "Pas de flou : activez Windows → Personnalisation → Couleurs → Effets de transparence. Le Bureau à distance et certaines VM ne prennent pas en charge le flou DWM ; la transparence reste réelle.",
     "TIFF non reconnu : TIFF RVB non compressé standard 8/16 bits ; utilisez PNG si besoin.",
     "Export lent : le rendu pleine taille est un algorithme CPU par pixel ; ~10 s pour 24 MP est normal.",
     "Texte flou : gardez la mise à l’échelle Windows entre 100 % et 150 %.",
     "Plantage : consultez le journal (arguments, erreurs, étapes)."],
    [
        "Projet sous GPL-3.0-or-later ; Qt étant lié statiquement, l’ensemble est distribué de façon compatible GPL, sources fournies.",
        "Qt 6.8.1 : LGPL-3.0 / GPL-3.0 ; distribution GPL en raison du lien statique.",
        "LibRaw 0.21.2 : LGPL-2.1 / CDDL-1.0, lié statiquement.",
        "Les noms de films/papiers décrivent des styles ; les marques appartiennent à leurs propriétaires.",
        "Signature : Xu Mou, uniquement dans « À propos » et les commentaires, comme demandé."],
    ["Version 1 XuVisionStudio : identifiants anglais ; EXE XuVisionStudio.exe.",
     "Version 2 XuVisionStudio-ZH : identifiants, mots-clés et types chinois via xu_cn_keywords.h ; fonctionnalités identiques ; EXE XuVisionStudioZH.exe.",
     "Les deux se compilent séparément en EXE uniques et coexistent ; réglages et préréglages indépendants."],
    ["src/ : sources C++.", "ui/mainwindow.ui : squelette Qt Designer.", "res/ : app.ico et ressources.",
     "third_party/libraw/ : LibRaw 0.21.2 et bibliothèque statique.", "docs/assets/ : captures et schémas.",
     "tools/ : générateurs (version chinoise, documentation).",
     "README*.md / README*.docx / README*.ppt : documentation en 7 langues."],
    "Merci d’utiliser XuVision Studio. Puissiez-vous transformer ce que vous voyez en la photographie que vous souhaitez.",
    "fr")

T["ko"] = fill_lang(
    "ko", "광영공방 XuVision Studio",
    "단일 파일 전문 이미지 처리기 · 사용·빌드·배포 안내서\n버전 1.0.0 · 제작자: 徐某 (서명은 ‘정보’ 대화상자와 소스 주석에만 표시)",
    ["사진가를 위한 데스크톱 이미지 처리기로, 가져오기 → RAW 현상 → 필름 시뮬레이션 → 기본/부분 조정 → 효과 → 워터마크 → 내보내기/일괄 처리의 전체 흐름을 다룹니다.",
     "C++17과 Qt 6 Widgets로 작성되었습니다. 메인 창은 Qt Designer의 mainwindow.ui, 패널·뷰어·히스토그램·곡선 편집기는 코드로 구성됩니다. 모든 픽셀 알고리즘은 직접 구현했으며 OpenCV를 쓰지 않습니다.",
     "화면은 실제 투명 유리입니다. 테두리 없는 창을 투명하게 하고 Windows DWM 아크릴/미카로 뒤를 흐리게 하며 반투명 패널과 하이라이트 선을 얹습니다. 8가지 테마, 흐림·불투명도 조절.",
     "무거운 반복은 QtConcurrent로 행/열 병렬화하고 SIMD 친화적으로 유지합니다. 미리보기는 축소 이미지, 내보내기는 원본 해상도로 같은 파이프라인을 사용합니다. RAW는 정적 LibRaw로 현상하며 실패 시 내장 JPEG 미리보기를 추출합니다.",
     "결과물은 단일 EXE(정적 Qt + 정적 MinGW 런타임)로, Qt가 없는 Windows 10/11 x64에서 실행됩니다."],
    "제목 표시줄, 10개 탭의 왼쪽 암실 패널, 중앙 뷰어와 필름스트립, 오른쪽 히스토그램·곡선, 하단 상태 표시줄로 구성됩니다. 아래는 ‘시네마틱 청록’ 프리셋을 적용한 실제 화면입니다.",
    [("파일",
      "단일/다중/폴더 열기, 끌어다 놓기, 클립보드, 최근 파일, EXIF. JPG/PNG/BMP/GIF/ICO/TGA/PNM, RAW ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF(LibRaw 전체 현상, 실패 시 내장 미리보기)."),
     ("필름",
      "15종 필름(Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800), 7종 인화지; 강도·노출·자동 측광·인화 노출·Y/M 필터·프리플래시·EDR."),
     ("공간 효과", "입자(강도/크기/거칠기/컬러 비율), 할레이션(강도/범위/하이라이트 보호), 글레어, 디퓨전(블랙/화이트/펄), 장면 관용도, 대비 마스크, 렌즈 소프트, 비네팅."),
     ("명암", "노출·밝기·대비·하이라이트·그림자·화이트/블랙·감마·흑백점, RGB 마스터 및 R/G/B 곡선(단조 3차 보간)."),
     ("색", "화이트 밸런스(2000–12000K, 색조, RGB 미세 조정, 그레이 자동), 채도·생동감·색상 이동, 8색상 HSL, 그림자/중간/하이라이트 색 균형, 분할 토닝."),
     ("디테일", "명료도·질감·안개 제거·샤프닝(강도/반경/임계값)·휘도/색 노이즈 감소. 모두 직접 구현한 컨볼루션·양방향 근사·다크 채널."),
     ("효과", "가우시안/모션/방사형 블러, 픽셀화, 포스터라이즈, 의사 컬러, Sobel, 임계값(고정/적응), 엠보스, 소프트 글로우, 듀오톤, 스케치, 반전."),
     ("비전 도구", "그레이 가중치, 평균 필터, 감마, 5가지 함수 변환, 고정/적응 임계값, Sobel 중첩, 피부색 얼굴 검출, 얼굴 부드럽게/밝게."),
     ("기하",
      "90° 회전, 자유 기울임(투명 모서리 자동 자르기), 상하/좌우 반전, 자르기(자유/1:1/4:3/3:2/16:9/5:4), 크기 조정, 색 공간(sRGB/AdobeRGB/ProPhoto/P3/Rec2020)."),
     ("워터마크", "텍스트/이미지, 9분할 위치와 타일, 글꼴·크기·색·불투명도·회전·여백·이미지 비율."),
     ("내보내기", "JPG/PNG/BMP/TIFF(8/16비트)/ICO, 품질·크기·파일명 템플릿, 선택적 33³ .cube LUT."),
     ("일괄", "파일/폴더 추가, 프리셋 적용, 출력 폴더/형식/품질, 진행률과 로그."),
     ("UI/설정", "8가지 테마, 흐림, 유리 불투명도, 미리보기 긴 변, 스레드 수, 실행 취소 깊이, 클리핑 표시, 기본 내보내기, 창 위치, 최근 파일 저장."),
     ("편집", "실행 취소/재실행(500ms 병합), 설정 복사/붙여넣기, 전체 초기화, 프리셋 저장/삭제/가져오기/내보내기, 전후 비교, 확대/이동, 단축키, 끌어다 놓기.")],
    [("main.cpp", "진입점; 앱 정보, 정적 플러그인, 글꼴, 로그, 스크린샷/자체 테스트."),
     ("xu_mainwindow", "메인 창: mainwindow.ui, 패널 구성, 동작/단축키, 파일 목록, 실행 취소, 렌더 스케줄, 가져오기/내보내기, 일괄, 테마."),
     ("xu_params", "XuParams: 기하, 화이트 밸런스, 명암, 색, 디테일, 필름, 효과, 비전, 워터마크, 내보내기; JSON/바이너리; 곡선."),
     ("xu_engine", "렌더 엔진: 기하 → WB → 노출 → 필름 → 공간 효과 → 명암/곡선 → 색 → 디테일 → 효과 → 비전 → 입자/워터마크 → 색 공간/크기; 캐시; LUT."),
     ("xu_image", "직접 구현한 연산: 노출, 블러, 샤프, 노이즈 감소, 안개 제거, Sobel, 임계값, 의사 컬러, 엠보스, 스케치, HSL, 색 균형, 히스토그램, 색 공간."),
     ("xu_film", "필름/인화지 라이브러리와 렌더: 특성 곡선, 색 행렬, 착색, 프리플래시, Y/M, 자동 측광."),
     ("xu_face", "직접 구현 얼굴 검출: 축소 이미지 피부 분할, 모폴로지, 연결 요소, 종횡비/면적 점수."),
     ("xu_io / xu_exif", "입출력: Qt + LibRaw + 내장 JPEG + 직접 작성한 8/16비트 TIFF; EXIF."),
     ("xu_settings / xu_presets", "QSettings 저장; 내장/사용자 프리셋 JSON."),
     ("xu_theme / xu_glass", "8가지 테마와 스타일시트; DWM 아크릴/미카, 둥근 모서리, 어두운 제목 표시줄."),
     ("xu_widgets", "뷰어, 히스토그램, 곡선, 유리 그룹, 슬라이더 행, 필름스트립."),
     ("xu_dialogs / xu_batch", "정보·설정·내보내기·워터마크·크기 대화상자; 일괄 실행과 진행률.")],
    ["가져오기: openPath → xuLoadImage → setSource → 미리보기 → 렌더 예약.",
     "편집: 콜백 → XuParams 수정 → markChanged → 실행 취소 + 110ms 디바운스 → 백그라운드 렌더 → 표시.",
     "내보내기: quickExport → 대화상자 → 원본 크기 렌더 → 선택적 LUT → xuSaveImage.",
     "일괄: 대화상자 → XuBatchRunner::run → 읽기 → 렌더 → 경로 → 저장.",
     "프리셋: 이름 검색 → applyParams → 패널 재구성 → 렌더; 실행 취소는 전체 매개변수 스냅샷."],
    ".pro의 CONFIG += static 분기가 -static, QTPLUGIN, QT_STATIC_APP을 자동 추가하므로 DLL을 복사할 필요가 없습니다.",
    ["EXE는 Qt6Core/Gui/Widgets/Concurrent, LibRaw, MinGW 런타임, JPEG/GIF/ICO 플러그인, Windows 플랫폼 플러그인을 정적 링크합니다.",
     "확인 1: objdump -p XuVisionStudio.exe | findstr \"DLL Name\" 결과에 KERNEL32/USER32/GDI32/SHELL32/ADVAPI32/ole32/dwmapi 등 시스템 DLL만 있고 Qt6*.dll, libgcc, libstdc++, libwinpthread가 없어야 합니다.",
     "확인 2: Qt와 컴파일러가 없는 Windows 10/11 x64 VM에 EXE만 복사해 실행·편집·내보내기 확인.",
     "확인 3: XuVisionStudio.exe --self-test 사진.jpg 출력.jpg 실행 시 SELF_TEST_OK 출력; --lut-test 출력.cube로 LUT 검증."],
    ["‘열기’를 누르거나 파일을 창에 끌어다 놓습니다. 여러 파일 선택 가능, 필름스트립에 썸네일 표시.",
     "왼쪽 탭: 빠른 조정, 필름, 명암, 색, 디테일, 효과, 비전, 프리셋.",
     "오른쪽 히스토그램은 RGB/휘도를 실시간 표시. 곡선은 RGB/빨강/초록/파랑, 드래그 이동, 클릭 추가, 오른쪽 클릭 삭제.",
     "백슬래시로 전후 비교, W로 화이트 밸런스 스포이드.",
     "Ctrl+E 내보내기(16비트 TIFF, 크기, 워터마크, 33³ .cube LUT).",
     "Ctrl+B 일괄 처리로 현재 조정 또는 프리셋을 폴더 전체에 적용."],
    [("Ctrl+O / Ctrl+S / Ctrl+E", "열기 / 저장 / 내보내기"), ("Ctrl+B", "일괄 처리"), ("Ctrl+Z / Ctrl+Y", "실행 취소 / 재실행"),
     ("Ctrl+0 / Ctrl+1", "맞춤 / 100%"), ("Ctrl++ / Ctrl+-", "확대 / 축소"), ("\\", "전후 비교"),
     ("W / F", "WB 스포이드 / 얼굴 검출"), ("← / →", "이전 / 다음 이미지"), ("F11 / Ctrl+,", "전체 화면 / 환경설정"),
     ("Ctrl+Alt+C / Ctrl+Alt+V", "설정 복사 / 붙여넣기")],
    ["설정은 QSettings로 HKEY_CURRENT_USER\\Software\\XuMou Studio\\XuVisionStudio에 저장됩니다.",
     "사용자 프리셋: %APPDATA%\\XuMou Studio\\XuVisionStudio\\presets (JSON). 내장 프리셋은 실행 파일에 포함.",
     "로그: %USERPROFILE%\\XuVisionStudio\\logs\\xu_vision.log. 처리되지 않은 예외도 기록.",
     "창 위치, 테마, 불투명도, 미리보기, 스레드, 실행 취소 깊이, 내보내기 설정, 최근 파일이 다음 실행 시 복원됩니다."],
    ["RAW가 안 열림: LibRaw 우선, 실패 시 내장 JPEG 미리보기 추출. 그래도 실패하면 파일 손상 여부 확인 또는 DNG/TIFF로 변환.",
     "유리가 흐려지지 않음: Windows 설정 → 개인 설정 → 색 → 투명 효과를 켜세요. 원격 데스크톱/일부 VM은 DWM 흐림을 지원하지 않지만 투명은 유지됩니다.",
     "TIFF가 안 열림: 표준 비압축 RGB TIFF(8/16비트)입니다. 특정 앱에서 안 되면 PNG를 사용하세요.",
     "내보내기가 느림: 원본 크기는 픽셀 단위 CPU 처리로 24MP에서 십여 초는 정상입니다.",
     "글자가 흐림: Windows 배율을 100–150%로 유지하세요. 고DPI 지원.",
     "비정상 종료: 로그를 확인하세요. 시작 인수, 오류, 주요 단계가 기록됩니다."],
    ["이 프로젝트는 GPL-3.0-or-later로 배포됩니다. Qt 정적 링크로 인해 전체를 GPL 호환 방식으로 배포하며 소스를 포함합니다.",
     "Qt 6.8.1: LGPL-3.0 / GPL-3.0; 정적 링크이므로 GPL 배포.",
     "LibRaw 0.21.2: LGPL-2.1 / CDDL-1.0, 정적 링크.",
     "필름/인화지 이름은 외관 설명이며 상표는 각 권리자에게 있습니다.",
     "제작자 서명: 徐某. 요구대로 ‘정보’와 소스 주석에만 표시합니다."],
    ["버전 1 XuVisionStudio: 영어 식별자; EXE XuVisionStudio.exe.",
     "버전 2 XuVisionStudio-ZH: 클래스/함수/멤버/매개변수/키워드/기본형을 중국어로(xu_cn_keywords.h 매크로). 기능·UI·알고리즘 동일; EXE XuVisionStudioZH.exe.",
     "두 버전은 독립적으로 단일 EXE로 빌드되며 함께 설치 가능하고 설정/프리셋이 분리됩니다."],
    ["src/: C++ 소스.", "ui/mainwindow.ui: Qt Designer 메인 화면.", "res/: app.ico와 리소스.",
     "third_party/libraw/: LibRaw 0.21.2와 정적 라이브러리.", "docs/assets/: 스크린샷과 구조도.",
     "tools/: 중국어판·문서 생성 스크립트.", "README*.md / README*.docx / README*.ppt: 7개 언어 문서."],
    "광영공방을 사용해 주셔서 감사합니다. 보이는 장면을 원하는 사진으로 만들어 보세요.", "ko")

T["de"] = fill_lang(
    "de", "XuVision Studio",
    "Professioneller Einzeldatei-Bildprozessor · Handbuch für Nutzung, Build und Release\nVersion 1.0.0 · Autor: Xu Mou (Signatur nur im Info-Dialog und in Quellcode-Kommentaren)",
    [
        "XuVision Studio ist ein Desktop-Bildprozessor für Fotografen: Import → RAW-Entwicklung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → Wasserzeichen → Export / Stapelverarbeitung.",
        "Vollständig in C++17 mit Qt 6 Widgets geschrieben. Das Hauptfenster stammt aus mainwindow.ui (Qt Designer); Parameterpaneele, Viewer, Histogramm und Kurveneditor werden im Code aufgebaut. Alle Pixelalgorithmen sind handgeschrieben, ohne OpenCV.",
        "Die Oberfläche nutzt echtes transparentes Glas: transparentes rahmenloses Fenster, Windows-DWM-Acryl/Mica-Unschärfe auf dem Desktop, halbtransparente Paneele mit Glanzkanten. Acht Themes, Opazität und Unschärfe einstellbar.",
        "Schwere Schleifen laufen über QtConcurrent zeilen-/spaltenparallel und SIMD-freundlich. Vorschau in reduzierter Auflösung, Export in voller Auflösung, gleiche Pipeline. RAW über statisches LibRaw, bei Fehlern eingebettete JPEG-Vorschau.",
        "Ergebnis: eine EXE (statisches Qt + statische MinGW-Runtime), lauffähig auf sauberem Windows 10/11 x64 ohne Qt."],
    "Das Fenster besteht aus Titelleiste, linker Dunkelkammer mit 10 Tabs, Viewer mit Filmstreifen, Histogramm/Kurveneditor rechts und Statusleiste. Der Screenshot zeigt die echte Oberfläche mit dem Preset „Cinematic Teal & Orange“.",
    [("Dateien",
      "Einzelne/mehrere Dateien oder Ordner öffnen, Drag & Drop, Zwischenablage, zuletzt verwendet, EXIF. JPG/PNG/BMP/GIF/ICO/TGA/PNM; RAW ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF (volles LibRaw, Fallback eingebettete Vorschau)."),
     ("Film",
      "15 Filme (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800), 7 Papiere; Stärke, Belichtung, Automessung, Vergrößerungsbelichtung, Y/M-Filter, Vorblitz, EDR."),
     ("Raumeffekte",
      "Korn (Stärke/Größe/Rauheit/Farbanteil), Halation (Stärke/Skalierung/Lichter-Schutz), Glare, Diffusion (Black/White Mist/Perl), Szenen-Latitude, Kontrastmaske, Objektivweichzeichnung, Vignette."),
     ("Tonwerte",
      "Belichtung, Helligkeit, Kontrast, Lichter, Schatten, Weiß, Schwarz, Gamma, Schwarz-/Weißpunkt; RGB-Hauptkurve plus R/G/B-Kurven (monotone kubische Interpolation)."),
     ("Farbe",
      "Weißabgleich (2000–12000 K, Tönung, RGB-Feintuning, Grauwelt-Auto), Sättigung, Dynamik, Farbtonverschiebung, 8-Band-HSL, Farbbalance Schatten/Mitten/Lichter, Split-Toning."),
     ("Detail",
      "Klarheit, Textur, Dunst entfernen, Schärfe (Stärke/Radius/Schwelle), Luminanz-/Farbrauschen; handgeschriebene Faltung, bilaterale Näherung, Dark-Channel."),
     ("Effekte",
      "Gauß-/Bewegungs-/Radialunschärfe, Pixelierung, Posterize, Pseudofarbe, Sobel, Schwellwert (fest/adaptiv), Relief, Soft Glow, Duotone, Skizze, Invertieren."),
     ("Vision",
      "Graugewichte, Mittelwertfilter, Gamma, fünf Tonfunktionen, fester/adaptiver Schwellwert, Sobel-Overlay, hautfarbenbasierte Gesichtserkennung, Gesicht weichzeichnen/aufhellen."),
     ("Geometrie",
      "90°-Drehungen, freies Begradigen (transparente Ecken automatisch entfernt), H/V-Spiegeln, Zuschneiden (frei/1:1/4:3/3:2/16:9/5:4), Ausgabegröße, Farbraum (sRGB/AdobeRGB/ProPhoto/P3/Rec2020)."),
     ("Wasserzeichen",
      "Text oder Bild; 3×3-Positionen und Kachelung; Schrift, Größe, Farbe, Opazität, Drehung, Rand, Bildbreite."),
     ("Export", "JPG/PNG/BMP/TIFF (8/16 Bit)/ICO; Qualität, Größe, Dateinamenschema, optional 33³-.cube-LUT."),
     ("Stapel",
      "Dateien/Ordner hinzufügen, Preset anwenden, gemeinsamer Zielordner/Format/Qualität, Fortschritt und Log."),
     ("UI/Einstellungen",
      "Acht Themes, Unschärfe, Glasopazität, Vorschau-Kante, Threads, Undo-Tiefe, Clipping-Hinweise, Standardexport, Fenstergeometrie, zuletzt verwendet – alles gespeichert."),
     ("Bearbeitung",
      "Undo/Redo (500 ms zusammengefasst), Einstellungen kopieren/einfügen, alles zurücksetzen, Presets speichern/löschen/importieren/exportieren, Vorher/Nachher, Zoom/Pan, Tastenkürzel, Drag & Drop.")],
    [("main.cpp", "Einstieg; App-Metadaten, statische Plugins, Schrift, Logging; Screenshot-/Selbsttest-Modus."),
     ("xu_mainwindow",
      "Hauptfenster: mainwindow.ui, Paneele, Aktionen/Kürzel, Dateiliste, Undo, Renderplanung, Import/Export, Stapel, Themes."),
     ("xu_params",
      "XuParams: Geometrie, WB, Ton, Farbe, Detail, Film, Effekte, Vision, Wasserzeichen, Export; JSON/Binär; Kurven."),
     ("xu_engine",
      "Engine: Geometrie → WB → Belichtung → Film → Raumeffekte → Ton/Kurven → Farbe → Detail → Effekte → Vision → Korn/Wasserzeichen → Farbraum/Größe; Cache, LUT."),
     ("xu_image",
      "Handgeschriebene Operatoren: Belichtung, Unschärfe, Schärfe, Rauschminderung, Dunst, Sobel, Schwellwert, Pseudofarbe, Relief, Skizze, HSL, Farbbalance, Histogramm, Farbräume."),
     ("xu_film",
      "Film-/Papierbibliothek und Look: Kennlinien, Farbmatrizen, Tönungen, Vorblitz, Y/M-Filter, Automessung."),
     ("xu_face", "Handgeschriebene Gesichtserkennung: Hautsegmentierung, Morphologie, Komponenten, Bewertung."),
     ("xu_io / xu_exif", "Bild-IO: Qt + LibRaw + eingebettetes JPEG + handgeschriebener 8/16-Bit-TIFF; EXIF."),
     ("xu_settings / xu_presets", "QSettings; integrierte/Benutzer-Presets als JSON."),
     ("xu_theme / xu_glass", "Acht Themes und Stylesheet; DWM-Acryl/Mica, runde Ecken, dunkle Titelleiste."),
     ("xu_widgets", "Viewer, Histogramm, Kurveneditor, Glasgruppe, Reglerzeilen, Filmstreifen."),
     ("xu_dialogs / xu_batch",
      "Info-, Einstellungs-, Export-, Wasserzeichen-, Größen-Dialoge; Stapellauf und Fortschritt.")],
    ["Import: openPath → xuLoadImage → setSource → Vorschau → Renderplanung.",
     "Bearbeiten: Callback → XuParams → markChanged → Undo + 110 ms Debounce → Hintergrundrender → Anzeige.",
     "Export: quickExport → Dialog → Vollrender → optionale LUT → xuSaveImage.",
     "Stapel: Dialog → XuBatchRunner::run → Laden → Rendern → Pfad → Speichern.",
     "Presets: Suche → applyParams → Panel-Neuaufbau → Rendern; Undo speichert komplette Parametersätze."],
    "Der CONFIG += static-Zweig der .pro setzt -static, QTPLUGIN und QT_STATIC_APP automatisch; es müssen keine DLLs kopiert werden.",
    [
        "Die EXE linkt Qt6Core/Gui/Widgets/Concurrent, LibRaw, MinGW-Runtimes, JPEG/GIF/ICO-Plugins und das Windows-Plattform-Plugin statisch.",
        "Prüfung 1: objdump -p XuVisionStudio.exe | findstr \"DLL Name\" zeigt nur System-DLLs (KERNEL32, USER32, GDI32, SHELL32, ADVAPI32, ole32, dwmapi …), keine Qt6*.dll, libgcc, libstdc++ oder libwinpthread.",
        "Prüfung 2: EXE allein auf eine Windows-10/11-x64-VM ohne Qt und Compiler kopieren, starten, bearbeiten, exportieren.",
        "Prüfung 3: XuVisionStudio.exe --self-test foto.jpg out.jpg muss SELF_TEST_OK ausgeben; --lut-test out.cube prüft die LUT."],
    ["„Bild öffnen“ klicken oder Dateien hineinziehen. Mehrfachauswahl möglich; der Filmstreifen zeigt Miniaturen.",
     "Linke Tabs: Schnell, Film, Tonwerte, Farbe, Detail, Effekte, Vision, Presets.",
     "Histogramm rechts zeigt RGB/Helligkeit live; Kurveneditor für RGB/R/G/B (ziehen, klicken zum Hinzufügen, Rechtsklick zum Löschen).",
     "Backslash für Vorher/Nachher, W für Weißabgleich-Pipette.",
     "Ctrl+E exportiert (16-Bit-TIFF, Größe, Wasserzeichen, 33³-.cube-LUT).",
     "Ctrl+B für Stapelverarbeitung mit aktuellen Einstellungen oder Preset."],
    [("Ctrl+O / Ctrl+S / Ctrl+E", "Öffnen / Speichern / Exportieren"), ("Ctrl+B", "Stapelverarbeitung"),
     ("Ctrl+Z / Ctrl+Y", "Undo / Redo"), ("Ctrl+0 / Ctrl+1", "Einpassen / 100 %"),
     ("Ctrl++ / Ctrl+-", "Zoom + / −"), ("\\", "Vorher/Nachher"), ("W / F", "WB-Pipette / Gesicht"),
     ("← / →", "Vorheriges / nächstes Bild"), ("F11 / Ctrl+,", "Vollbild / Einstellungen"),
     ("Ctrl+Alt+C / Ctrl+Alt+V", "Einstellungen kopieren / einfügen")],
    ["Einstellungen liegen via QSettings unter HKEY_CURRENT_USER\\Software\\XuMou Studio\\XuVisionStudio.",
     "Benutzer-Presets: %APPDATA%\\XuMou Studio\\XuVisionStudio\\presets (JSON).",
     "Logs: %USERPROFILE%\\XuVisionStudio\\logs\\xu_vision.log; unbehandelte Ausnahmen werden protokolliert.",
     "Fenstergeometrie, Theme, Opazität, Vorschau, Threads, Undo-Tiefe, Export und letzte Dateien werden beim Start wiederhergestellt."],
    [
        "RAW öffnet nicht: zuerst LibRaw, dann eingebettete JPEG-Vorschau; sonst Datei prüfen oder als DNG/TIFF exportieren.",
        "Kein Glasblur: Windows → Personalisierung → Farben → Transparenzeffekte aktivieren. RDP und manche VMs unterstützen DWM-Blur nicht; die Transparenz bleibt echt.",
        "TIFF öffnet nicht: Standard-unkomprimiertes RGB-TIFF, 8/16 Bit; notfalls PNG verwenden.",
        "Export langsam: Vollrender ist ein Pixel-CPU-Algorithmus; ~10 s für 24 MP sind normal.",
        "Text unscharf: Windows-Skalierung zwischen 100 % und 150 % halten.",
        "Absturz: Log prüfen (Startargumente, Fehler, Schritte)."],
    ["Projekt unter GPL-3.0-or-later; durch statisches Qt wird alles GPL-kompatibel verteilt, Quellen liegen bei.",
     "Qt 6.8.1: LGPL-3.0 / GPL-3.0; GPL-Verteilung wegen statischer Linkung.",
     "LibRaw 0.21.2: LGPL-2.1 / CDDL-1.0, statisch gelinkt.",
     "Film-/Papiernamen beschreiben Looks; Marken gehören ihren Inhabern.",
     "Signatur: Xu Mou, nur im Info-Dialog und in Kommentaren."],
    ["Version 1 XuVisionStudio: englische Bezeichner; EXE XuVisionStudio.exe.",
     "Version 2 XuVisionStudio-ZH: Klassen/Funktionen/Member/Parameter/Schlüsselwörter/Typen auf Chinesisch (xu_cn_keywords.h); Funktionen identisch; EXE XuVisionStudioZH.exe.",
     "Beide werden getrennt zu Einzel-EXEs gebaut und können parallel installiert werden; Einstellungen/Presets getrennt."],
    ["src/: C++-Quellen.", "ui/mainwindow.ui: Qt-Designer-Hauptfenster.", "res/: app.ico und Ressourcen.",
     "third_party/libraw/: LibRaw 0.21.2 und statische Bibliothek.", "docs/assets/: Screenshots und Architektur.",
     "tools/: Generatoren (chinesische Version, Dokumentation).",
     "README*.md / README*.docx / README*.ppt: Dokumentation in 7 Sprachen."],
    "Danke, dass Sie XuVision Studio nutzen. Möge es Ihnen helfen, Gesehenes in das gewünschte Foto zu verwandeln.",
    "de")

T["ru"] = fill_lang(
    "ru", "XuVision Studio",
    "Профессиональный обработчик изображений одним файлом · Руководство по использованию, сборке и выпуску\nВерсия 1.0.0 · Автор: Сюй Моу (подпись только в окне «О программе» и комментариях кода)",
    [
        "XuVision Studio — настольный обработчик изображений для фотографов: импорт → проявка RAW → имитация плёнки → базовые и локальные правки → эффекты → водяной знак → экспорт / пакетная обработка.",
        "Полностью написан на C++17 с Qt 6 Widgets. Главное окно — из mainwindow.ui (Qt Designer); панели, просмотрщик, гистограмма и редактор кривых строятся в коде. Все пиксельные алгоритмы написаны вручную, без OpenCV.",
        "Интерфейс использует настоящее прозрачное стекло: прозрачное окно без рамки, размытие рабочего стола Windows DWM (акрил/Mica), полупрозрачные панели с бликами. Восемь тем, регулировка прозрачности и размытия.",
        "Тяжёлые циклы распараллелены по строкам/столбцам через QtConcurrent и дружественны к SIMD. Предпросмотр — уменьшенное изображение, экспорт — полное разрешение, один конвейер. RAW — статический LibRaw, при сбое — встроенный JPEG-предпросмотр.",
        "Результат — один EXE (статический Qt + статический MinGW runtime), работающий на чистой Windows 10/11 x64 без Qt."],
    "Окно состоит из заголовка, левой тёмной панели с 10 вкладками, просмотрщика с плёнкой, гистограммы и редактора кривых справа и строки состояния. На снимке — реальный интерфейс с пресетом «Кино: бирюза и оранж».",
    [("Файлы",
      "Открытие одного/нескольких файлов или папки, перетаскивание, буфер обмена, недавние, EXIF. JPG/PNG/BMP/GIF/ICO/TGA/PNM; RAW ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF (полный LibRaw, при сбое — встроенный предпросмотр)."),
     ("Плёнка",
      "15 плёнок (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800), 7 бумаг; сила, экспозиция, автоэкспонометрия, экспозиция печати, фильтры Y/M, предвспышка, EDR."),
     ("Пространственные эффекты",
      "Зерно (сила/размер/шероховатость/цвет), ореол (сила/масштаб/защита светов), блики, диффузия (чёрная/белая/перламутр), широта сцены, контрастная маска, смягчение объектива, виньетка."),
     ("Тон",
      "Экспозиция, яркость, контраст, света, тени, белые, чёрные, гамма, точки чёрного/белого; основная кривая RGB и кривые R/G/B (монотонная кубическая интерполяция)."),
     ("Цвет",
      "Баланс белого (2000–12000 K, оттенок, RGB-подстройка, серый мир), насыщенность, сочность, сдвиг тона, HSL по 8 диапазонам, баланс теней/средних/светов, раздельное тонирование."),
     ("Детали",
      "Чёткость, текстура, удаление дымки, резкость (сила/радиус/порог), шумоподавление яркости/цвета; свёртки, билатеральное приближение и тёмный канал написаны вручную."),
     ("Эффекты",
      "Гауссово/динамическое/радиальное размытие, пикселизация, постеризация, псевдоцвет, Sobel, порог (фикс./адаптивный), барельеф, мягкое свечение, дуотон, карандаш, инверсия."),
     ("Инструменты зрения",
      "Веса серого, средний фильтр, гамма, пять функций тона, фикс./адаптивный порог, наложение Sobel, поиск лиц по цвету кожи, смягчение/осветление лица."),
     ("Геометрия",
      "Повороты на 90°, выравнивание (прозрачные углы обрезаются), отражение, кадрирование (свободно/1:1/4:3/3:2/16:9/5:4), изменение размера, цветовое пространство (sRGB/AdobeRGB/ProPhoto/P3/Rec2020)."),
     ("Водяной знак",
      "Текст или изображение; позиции 3×3 и мозаика; шрифт, размер, цвет, прозрачность, поворот, отступ, ширина."),
     ("Экспорт", "JPG/PNG/BMP/TIFF (8/16 бит)/ICO; качество, размер, шаблон имени, опционально LUT .cube 33³."),
     ("Пакет", "Добавление файлов/папок, пресет, общая папка/формат/качество, прогресс и журнал."),
     ("Интерфейс",
      "Восемь тем, размытие, прозрачность, длинная сторона предпросмотра, потоки, глубина отмены, подсказки клиппинга, параметры экспорта, геометрия окна, недавние файлы — всё сохраняется."),
     ("Правка",
      "Отмена/повтор (объединение 500 мс), копирование/вставка настроек, сброс, пресеты (сохранить/удалить/импорт/экспорт), сравнение до/после, масштаб/панорама, горячие клавиши, перетаскивание.")],
    [("main.cpp", "Вход; метаданные, статические плагины, шрифт, журнал; режимы скриншота/самотеста."),
     ("xu_mainwindow",
      "Главное окно: mainwindow.ui, панели, действия/клавиши, файлы, отмена, планирование рендера, импорт/экспорт, пакет, темы."),
     ("xu_params",
      "XuParams: геометрия, ББ, тон, цвет, детали, плёнка, эффекты, зрение, водяной знак, экспорт; JSON/бинарь; кривые."),
     ("xu_engine",
      "Движок: геометрия → ББ → экспозиция → плёнка → пространственные эффекты → тон/кривые → цвет → детали → эффекты → зрение → зерно/знак → пространство/размер; кэш, LUT."),
     ("xu_image",
      "Ручные операторы: экспозиция, размытие, резкость, шумоподавление, дымка, Sobel, порог, псевдоцвет, барельеф, карандаш, HSL, баланс, гистограмма, пространства."),
     ("xu_film",
      "Библиотека плёнок/бумаг и рендер: характеристические кривые, матрицы, оттенки, предвспышка, Y/M, автоэкспонометрия."),
     ("xu_face", "Ручной поиск лиц: кожа на миниатюре, морфология, компоненты, оценка."),
     ("xu_io / xu_exif", "Ввод/вывод: Qt + LibRaw + встроенный JPEG + ручной TIFF 8/16 бит; EXIF."),
     ("xu_settings / xu_presets", "QSettings; встроенные/пользовательские пресеты JSON."),
     ("xu_theme / xu_glass", "Восемь тем и стили; DWM-акрил/Mica, скругления, тёмный заголовок."),
     ("xu_widgets", "Просмотрщик, гистограмма, кривые, стеклянная группа, строки регуляторов, плёнка."),
     ("xu_dialogs / xu_batch", "Окна «О программе», настроек, экспорта, знака, размера; пакетный запуск.")],
    ["Импорт: openPath → xuLoadImage → setSource → предпросмотр → планирование рендера.",
     "Правка: обратный вызов → XuParams → markChanged → отмена + 110 мс → фоновый рендер → отображение.",
     "Экспорт: quickExport → окно → полный рендер → опционально LUT → xuSaveImage.",
     "Пакет: окно → XuBatchRunner::run → загрузка → рендер → путь → сохранение.",
     "Пресеты: поиск → applyParams → перестройка панелей → рендер; отмена хранит полные снимки параметров."],
    "Ветка CONFIG += static в .pro автоматически добавляет -static, QTPLUGIN и QT_STATIC_APP — копировать DLL не нужно.",
    [
        "EXE статически связывает Qt6Core/Gui/Widgets/Concurrent, LibRaw, runtime MinGW, плагины JPEG/GIF/ICO и платформу Windows.",
        "Проверка 1: objdump -p XuVisionStudio.exe | findstr \"DLL Name\" должен показать только системные DLL (KERNEL32, USER32, GDI32, SHELL32, ADVAPI32, ole32, dwmapi…), без Qt6*.dll, libgcc, libstdc++, libwinpthread.",
        "Проверка 2: скопировать EXE на чистую Windows 10/11 x64 VM без Qt и компилятора, открыть, обработать, экспортировать.",
        "Проверка 3: XuVisionStudio.exe --self-test photo.jpg out.jpg должен вывести SELF_TEST_OK; --lut-test out.cube проверяет LUT."],
    ["Нажмите «Открыть» или перетащите файлы. Можно несколько; плёнка показывает миниатюры.",
     "Левая панель: Быстро, Плёнка, Тон, Цвет, Детали, Эффекты, Зрение, Пресеты.",
     "Гистограмма в реальном времени; кривые RGB/R/G/B: тянуть, клик — добавить, правый клик — удалить.",
     "Обратная косая черта — сравнение до/после; W — пипетка баланса белого.",
     "Ctrl+E — экспорт (16-бит TIFF, размер, знак, LUT .cube 33³).",
     "Ctrl+B — пакетная обработка с текущими настройками или пресетом."],
    [("Ctrl+O / Ctrl+S / Ctrl+E", "Открыть / Сохранить / Экспорт"), ("Ctrl+B", "Пакетная обработка"),
     ("Ctrl+Z / Ctrl+Y", "Отмена / Повтор"), ("Ctrl+0 / Ctrl+1", "Вписать / 100 %"),
     ("Ctrl++ / Ctrl+-", "Увеличить / Уменьшить"), ("\\", "Сравнение до/после"),
     ("W / F", "Пипетка ББ / Лица"), ("← / →", "Предыдущее / следующее"),
     ("F11 / Ctrl+,", "Полный экран / Настройки"), ("Ctrl+Alt+C / Ctrl+Alt+V", "Копировать / вставить настройки")],
    ["Настройки хранятся QSettings в HKEY_CURRENT_USER\\Software\\XuMou Studio\\XuVisionStudio.",
     "Пресеты: %APPDATA%\\XuMou Studio\\XuVisionStudio\\presets (JSON).",
     "Журнал: %USERPROFILE%\\XuVisionStudio\\logs\\xu_vision.log; необработанные исключения фиксируются.",
     "Геометрия окна, тема, прозрачность, предпросмотр, потоки, отмена, экспорт и недавние файлы восстанавливаются."],
    ["RAW не открывается: сначала LibRaw, затем встроенный JPEG; иначе проверьте файл или конвертируйте в DNG/TIFF.",
     "Нет размытия: включите «Прозрачные эффекты» в параметрах Windows. RDP и часть VM не поддерживают DWM-размытие; прозрачность остаётся настоящей.",
     "TIFF не открывается: стандартный несжатый RGB TIFF 8/16 бит; при необходимости используйте PNG.",
     "Экспорт медленный: полный рендер — попиксельный CPU; ~10 с для 24 МП нормально.",
     "Текст размыт: масштаб Windows 100–150 %; высокая DPI поддерживается.",
     "Сбой: смотрите журнал (аргументы, ошибки, шаги)."],
    ["Проект под GPL-3.0-or-later; из-за статического Qt всё распространяется GPL-совместимо, исходники приложены.",
     "Qt 6.8.1: LGPL-3.0 / GPL-3.0; GPL из-за статической линковки.",
     "LibRaw 0.21.2: LGPL-2.1 / CDDL-1.0, статически.",
     "Названия плёнок/бумаг описывают вид; товарные знаки принадлежат владельцам.",
     "Подпись: Сюй Моу, только в «О программе» и комментариях."],
    ["Версия 1 XuVisionStudio: английские идентификаторы; EXE XuVisionStudio.exe.",
     "Версия 2 XuVisionStudio-ZH: классы/функции/члены/параметры/ключевые слова/типы на китайском (xu_cn_keywords.h); функции идентичны; EXE XuVisionStudioZH.exe.",
     "Обе собираются независимо в один EXE и могут стоять рядом; настройки и пресеты раздельны."],
    ["src/: исходники C++.", "ui/mainwindow.ui: главное окно Qt Designer.", "res/: app.ico и ресурсы.",
     "third_party/libraw/: LibRaw 0.21.2 и статическая библиотека.", "docs/assets/: скриншоты и схема.",
     "tools/: генераторы (китайская версия, документация).",
     "README*.md / README*.docx / README*.ppt: документация на 7 языках."],
    "Спасибо за использование XuVision Studio. Пусть оно помогает превращать увиденное в желанную фотографию.", "ru")

# 版本差异说明追加到 versions_p
VERSION_NOTE = {
    "en": "This document was generated for the {ver} edition. Build with the same commands; the EXE name differs.",
    "zh": "本文档对应 {ver} 版本；构建命令相同，仅 EXE 名称与源码标识符不同。",
    "ja": "本書は {ver} 版向けです。ビルド手順は同じで、EXE 名と識別子のみ異なります。",
    "fr": "Ce document concerne l’édition {ver}. Les commandes sont identiques ; seuls le nom de l’EXE et les identifiants changent.",
    "ko": "이 문서는 {ver} 버전용입니다. 빌드 명령은 같고 EXE 이름과 식별자만 다릅니다.",
    "de": "Dieses Dokument gilt für die Ausgabe {ver}. Die Befehle sind gleich; nur EXE-Name und Bezeichner unterscheiden sich.",
    "ru": "Документ относится к редакции {ver}. Команды те же; отличаются имя EXE и идентификаторы.",
}


def asset(ver, name):
    return "docs/assets/" + name


def build_md(lang, ver):
    d = T[lang]
    lines = [f"# {d['title']}", "", f"> {d['subtitle'].replace(chr(10), '  ' + chr(10) + '> ')}", ""]
    lines += [f"![{d['cap_main']}]({asset(ver, 'main.png')})", "", f"*{d['cap_main']}*", ""]
    lines += [f"## {d['intro_h']}", ""] + [p + "\n" for p in d["intro"]]
    lines += [f"## {d['ui_h']}", "", d["ui_p"], ""]
    lines += [f"![{d['cap_film']}]({asset(ver, 'film.png')})", "", f"*{d['cap_film']}*", ""]
    lines += [f"![{d['cap_about']}]({asset(ver, 'about.png')})", "", f"*{d['cap_about']}*", ""]
    lines += [f"## {d['feat_h']}", "", d["feat_intro"], "", "| | |", "|---|---|"]
    lines += [f"| **{a}** | {b} |" for a, b in d["feat_rows"]]
    lines += ["", f"## {d['modules_h']}", "", d["modules_p"], "",
              f"![{d['modules_h']}]({asset(ver, 'arch_' + lang + '.png')})", ""]
    lines += ["| | |", "|---|---|"] + [f"| **{a}** | {b} |" for a, b in d["module_rows"]]
    lines += ["", f"### {d['chain_h']}", ""] + [f"- {s}" for s in d["chain"]]
    lines += ["", f"## {d['build_h']}", "", d["build_env"], "", f"**{d['build_libraw']}**", "",
              "```powershell", d["build_libraw_code"], "```", "", f"**{d['build_app']}**", "",
              "```powershell", d["build_app_code"], "```", "", d["build_note"]]
    lines += ["", f"### {d['platform_h']}", "", d["platform_p"], "", "| | |", "|---|---|"]
    lines += [f"| **{a}** | {b} |" for a, b in d["platform_rows"]]
    lines += ["", "```powershell", d["platform_code"], "```"]
    lines += ["", "```bash", d["platform_verify"], "```"]
    lines += ["", f"## {d['static_h']}", ""] + [p + "\n" for p in d["static_p"]]
    lines += ["```powershell", d["verify_code"], "```"]
    lines += ["", f"## {d['usage_h']}", ""] + [f"{i + 1}. {s}" for i, s in enumerate(d["usage_steps"])]
    lines += ["", f"### {d['shortcuts_h']}", "", "| | |", "|---|---|"]
    lines += [f"| `{a}` | {b} |" for a, b in d["shortcut_rows"]]
    lines += ["", f"## {d['config_h']}", ""] + [f"- {s}" for s in d["config_p"]]
    lines += ["", f"## {d['trouble_h']}", ""] + [f"- {s}" for s in d["trouble"]]
    lines += ["", f"## {d['license_h']}", ""] + [f"- {s}" for s in d["license"]]
    lines += ["", f"## {d['versions_h']}", ""] + [f"- {s}" for s in d["versions_p"]]
    lines += ["", f"> {VERSION_NOTE[lang].format(ver=ver)}"]
    lines += ["", f"## {d['structure_h']}", ""] + [f"- {s}" for s in d["structure"]]
    lines += ["", "---", "", d["closing"], ""]
    return "\n".join(lines)


def build_docx(lang, ver, path):
    d = T[lang]
    doc = Document()
    style = doc.styles["Normal"]
    style.font.name = "Calibri"
    style.font.size = Pt(10.5)
    # 设置东亚字体
    try:
        from docx.oxml.ns import qn
        style.element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")
    except Exception:
        pass
    title = doc.add_heading(d["title"], level=0)
    title.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p = doc.add_paragraph(d["subtitle"])
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.runs[0].font.size = Pt(10)
    p.runs[0].font.color.rgb = RGBColor(0x55, 0x60, 0x70)
    doc.add_picture(os.path.join(ROOT, asset(ver, "main.png")), width=Inches(6.4))
    doc.add_paragraph(d["cap_main"]).alignment = WD_ALIGN_PARAGRAPH.CENTER
    doc.add_heading(d["intro_h"], level=1)
    for s in d["intro"]:
        doc.add_paragraph(s)
    doc.add_heading(d["ui_h"], level=1)
    doc.add_paragraph(d["ui_p"])
    doc.add_picture(os.path.join(ROOT, asset(ver, "film.png")), width=Inches(6.4))
    doc.add_paragraph(d["cap_film"]).alignment = WD_ALIGN_PARAGRAPH.CENTER
    doc.add_picture(os.path.join(ROOT, asset(ver, "about.png")), width=Inches(3.6))
    doc.add_paragraph(d["cap_about"]).alignment = WD_ALIGN_PARAGRAPH.CENTER
    doc.add_heading(d["feat_h"], level=1)
    doc.add_paragraph(d["feat_intro"])
    table = doc.add_table(rows=1, cols=2)
    table.style = "Table Grid"
    table.rows[0].cells[0].text = "Module"
    table.rows[0].cells[1].text = "Details"
    for a, b in d["feat_rows"]:
        row = table.add_row().cells
        row[0].text = a
        row[1].text = b
    doc.add_heading(d["modules_h"], level=1)
    doc.add_paragraph(d["modules_p"])
    doc.add_picture(os.path.join(ROOT, asset(ver, "arch_" + lang + ".png")), width=Inches(6.5))
    table2 = doc.add_table(rows=1, cols=2)
    table2.style = "Table Grid"
    table2.rows[0].cells[0].text = "Module"
    table2.rows[0].cells[1].text = "Responsibility"
    for a, b in d["module_rows"]:
        row = table2.add_row().cells
        row[0].text = a
        row[1].text = b
    doc.add_heading(d["chain_h"], level=2)
    for s in d["chain"]:
        doc.add_paragraph(s, style="List Bullet")
    doc.add_heading(d["build_h"], level=1)
    doc.add_paragraph(d["build_env"])
    _p = doc.add_paragraph();
    _p.add_run(d["build_libraw"]).bold = True
    p = doc.add_paragraph(d["build_libraw_code"])
    p.style = doc.styles["No Spacing"]
    for r in p.runs:
        r.font.name = "Consolas"
        r.font.size = Pt(9)
    _p = doc.add_paragraph();
    _p.add_run(d["build_app"]).bold = True
    p = doc.add_paragraph(d["build_app_code"])
    p.style = doc.styles["No Spacing"]
    for r in p.runs:
        r.font.name = "Consolas"
        r.font.size = Pt(9)
    doc.add_paragraph(d["build_note"])
    doc.add_heading(d["platform_h"], level=2)
    doc.add_paragraph(d["platform_p"])
    t = doc.add_table(rows=1, cols=2)
    t.style = "Table Grid"
    t.rows[0].cells[0].text = "Platform"
    t.rows[0].cells[1].text = "Artifact / toolchain"
    for a, b in d["platform_rows"]:
        row = t.add_row().cells
        row[0].text = a
        row[1].text = b
    p = doc.add_paragraph(d["platform_code"])
    p.style = doc.styles["No Spacing"]
    for r in p.runs:
        r.font.name = "Consolas"
        r.font.size = Pt(8)
    p = doc.add_paragraph(d["platform_verify"])
    p.style = doc.styles["No Spacing"]
    for r in p.runs:
        r.font.name = "Consolas"
        r.font.size = Pt(8)
    doc.add_heading(d["static_h"], level=1)
    for s in d["static_p"]:
        doc.add_paragraph(s)
    p = doc.add_paragraph(d["verify_code"])
    p.style = doc.styles["No Spacing"]
    for r in p.runs:
        r.font.name = "Consolas"
        r.font.size = Pt(9)
    doc.add_heading(d["usage_h"], level=1)
    for s in d["usage_steps"]:
        doc.add_paragraph(s, style="List Number")
    doc.add_heading(d["shortcuts_h"], level=2)
    t = doc.add_table(rows=1, cols=2)
    t.style = "Table Grid"
    t.rows[0].cells[0].text = "Shortcut"
    t.rows[0].cells[1].text = "Action"
    for a, b in d["shortcut_rows"]:
        row = t.add_row().cells
        row[0].text = a
        row[1].text = b
    doc.add_heading(d["config_h"], level=1)
    for s in d["config_p"]:
        doc.add_paragraph(s, style="List Bullet")
    doc.add_heading(d["trouble_h"], level=1)
    for s in d["trouble"]:
        doc.add_paragraph(s, style="List Bullet")
    doc.add_heading(d["license_h"], level=1)
    for s in d["license"]:
        doc.add_paragraph(s, style="List Bullet")
    doc.add_heading(d["versions_h"], level=1)
    for s in d["versions_p"]:
        doc.add_paragraph(s, style="List Bullet")
    doc.add_paragraph(VERSION_NOTE[lang].format(ver=ver))
    doc.add_heading(d["structure_h"], level=1)
    for s in d["structure"]:
        doc.add_paragraph(s, style="List Bullet")
    doc.add_paragraph(d["closing"])
    doc.save(path)


def build_pptx(lang, ver, path):
    d = T[lang]
    prs = Presentation()
    prs.slide_width = PInches(13.333)
    prs.slide_height = PInches(7.5)
    blank = prs.slide_layouts[6]

    def add_slide(title, bullets=None, image=None):
        s = prs.slides.add_slide(blank)
        # 背景
        bg = s.shapes.add_shape(1, 0, 0, prs.slide_width, prs.slide_height)
        bg.fill.solid()
        bg.fill.fore_color.rgb = PRGB(0xF4, 0xF8, 0xFC)
        bg.line.fill.background()
        tb = s.shapes.add_textbox(PInches(0.6), PInches(0.35), PInches(12.1), PInches(0.9))
        tf = tb.text_frame
        tf.text = title
        tf.paragraphs[0].font.size = PPt(30)
        tf.paragraphs[0].font.bold = True
        tf.paragraphs[0].font.color.rgb = PRGB(0x1B, 0x33, 0x4D)
        if bullets:
            box = s.shapes.add_textbox(PInches(0.7), PInches(1.4), PInches(6.2), PInches(5.5))
            tf = box.text_frame
            tf.word_wrap = True
            for i, b in enumerate(bullets):
                p = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
                p.text = "• " + b
                p.font.size = PPt(15)
                p.space_after = PPt(6)
                p.font.color.rgb = PRGB(0x2B, 0x3A, 0x4A)
        if image:
            s.shapes.add_picture(os.path.join(ROOT, asset(ver, image)), PInches(7.0), PInches(1.35), width=PInches(5.8))
        return s

    # 封面
    s = prs.slides.add_slide(blank)
    bg = s.shapes.add_shape(1, 0, 0, prs.slide_width, prs.slide_height)
    bg.fill.solid()
    bg.fill.fore_color.rgb = PRGB(0x0E, 0x1B, 0x2E)
    bg.line.fill.background()
    tb = s.shapes.add_textbox(PInches(0.8), PInches(2.0), PInches(11.8), PInches(1.4))
    tf = tb.text_frame
    tf.text = d["title"]
    tf.paragraphs[0].font.size = PPt(46)
    tf.paragraphs[0].font.bold = True
    tf.paragraphs[0].font.color.rgb = PRGB(0xEA, 0xF4, 0xFF)
    tb2 = s.shapes.add_textbox(PInches(0.8), PInches(3.5), PInches(11.8), PInches(1.6))
    tf2 = tb2.text_frame
    tf2.word_wrap = True
    tf2.text = d["subtitle"]
    for p in tf2.paragraphs:
        p.font.size = PPt(16)
        p.font.color.rgb = PRGB(0xA9, 0xC4, 0xDD)
    s.shapes.add_picture(os.path.join(ROOT, asset(ver, "icon.png")), PInches(11.4), PInches(0.5), width=PInches(1.3))

    add_slide(d["intro_h"], d["intro"][:4], "main.png")
    add_slide(d["ui_h"], [d["ui_p"]], "film.png")
    # 功能页
    feats = d["feat_rows"]
    half = (len(feats) + 1) // 2
    add_slide(d["feat_h"] + " (1/2)", [f"{a}: {b}" for a, b in feats[:half]])
    add_slide(d["feat_h"] + " (2/2)", [f"{a}: {b}" for a, b in feats[half:]])
    add_slide(d["modules_h"], [f"{a}: {b}" for a, b in d["module_rows"][:6]], "arch_" + lang + ".png")
    add_slide(d["modules_h"] + " (2/2)", [f"{a}: {b}" for a, b in d["module_rows"][6:]])
    add_slide(d["chain_h"], d["chain"])
    add_slide(d["build_h"], [d["build_env"], d["build_libraw"], d["build_libraw_code"],
                             d["build_app"], d["build_app_code"], d["build_note"]])
    s = add_slide(d["platform_h"], [d["platform_p"]] + [f"{a}: {b}" for a, b in d["platform_rows"]])
    tb3 = s.shapes.add_textbox(PInches(7.0), PInches(1.35), PInches(5.9), PInches(5.7))
    tf3 = tb3.text_frame
    tf3.word_wrap = True
    tf3.text = d["platform_code"] + "\n\n" + d["platform_verify"]
    for p in tf3.paragraphs:
        p.font.size = PPt(7)
        p.font.name = "Consolas"
        p.font.color.rgb = PRGB(0x2B, 0x3A, 0x4A)
    add_slide(d["static_h"], d["static_p"] + [d["verify_code"]])
    add_slide(d["usage_h"], d["usage_steps"], "main.png")
    add_slide(d["shortcuts_h"], [f"{a}: {b}" for a, b in d["shortcut_rows"]])
    add_slide(d["config_h"], d["config_p"])
    add_slide(d["trouble_h"], d["trouble"][:5])
    add_slide(d["license_h"], d["license"])
    add_slide(d["versions_h"], d["versions_p"] + [VERSION_NOTE[lang].format(ver=ver)])
    add_slide(d["structure_h"], d["structure"])
    # 结束页
    s = prs.slides.add_slide(blank)
    bg = s.shapes.add_shape(1, 0, 0, prs.slide_width, prs.slide_height)
    bg.fill.solid()
    bg.fill.fore_color.rgb = PRGB(0x0E, 0x1B, 0x2E)
    bg.line.fill.background()
    tb = s.shapes.add_textbox(PInches(1.0), PInches(3.0), PInches(11.3), PInches(1.6))
    tf = tb.text_frame
    tf.word_wrap = True
    tf.text = d["closing"]
    tf.paragraphs[0].font.size = PPt(26)
    tf.paragraphs[0].font.color.rgb = PRGB(0xEA, 0xF4, 0xFF)
    prs.save(path)


def generate_for(root, ver_name, is_zh):
    # 确保 assets 已存在
    os.makedirs(os.path.join(root, "docs", "assets"), exist_ok=True)
    for lang in LANGS:
        d = T[lang]
        # 默认中文用 README.*，其余用 README_xx.*
        suffix = "" if lang == "zh" else "_" + lang
        md_path = os.path.join(root, f"README{suffix}.md")
        with open(md_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(build_md(lang, ver_name))
        docx_path = os.path.join(root, f"README{suffix}.docx")
        build_docx(lang, ver_name, docx_path)
        pptx_path = os.path.join(root, f"README{suffix}.pptx")
        build_pptx(lang, ver_name, pptx_path)
        # 额外生成 .ppt（内容为 Office Open XML，可用 PowerPoint 打开）
        shutil.copyfile(pptx_path, os.path.join(root, f"README{suffix}.ppt"))
        print("生成", ver_name, lang, "->", md_path)


if __name__ == "__main__":
    generate_for(ROOT, "XuVisionStudio", False)
    generate_for(ZH_ROOT, "XuVisionStudio-ZH", True)
    print("完成。")
