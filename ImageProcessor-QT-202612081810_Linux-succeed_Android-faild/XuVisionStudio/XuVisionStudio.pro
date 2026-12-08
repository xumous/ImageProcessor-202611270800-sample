# -----------------------------------------------------------------------------
# 徐某·光影工坊 XuVision Studio —— 跨平台静态单文件图像处理器工程文件
# 作者：徐某（代码署名；界面“关于”中显示）
#
# 一份工程，四种构建目标：
#   1) Windows x64  Release + Qt6 静态 + MinGW 静态运行库 -> 单文件 EXE
#   2) Windows x86  Release + Qt5 静态 + MinGW 静态运行库 -> 单文件 EXE
#   3) Linux x86_64 Release + Qt5 静态 + musl/glibc 静态运行库 -> 单文件 ELF
#   4) Android    Release + Qt5 动态库打包 -> 单文件 APK（arm64-v8a / armeabi-v7a）
#
# 构建命令见 README（中/英/日/法/韩/德/俄）。
# -----------------------------------------------------------------------------

# 基础 Qt 模块：核心、界面、控件、并行（多核像素处理）
QT += core gui widgets concurrent

# Qt5 需要显式声明 widgets；Qt6 下重复声明无害
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# C++17：结构化绑定、std::optional、if constexpr
CONFIG += c++17

# 只构建 Release，避免 debug/release 双份中间文件
CONFIG -= debug_and_release
CONFIG += release

# 目标名使用纯英文，避免打包工具编码问题
TARGET = XuVisionStudio
TEMPLATE = app

# 保留弃用 API 警告，便于跨 Qt5/Qt6 发现兼容问题
DEFINES += QT_DEPRECATED_WARNINGS

# ---------------- LibRaw 完整 RAW 解码（静态库） ----------------
# 源码：third_party/libraw/LibRaw-0.21.2
# 各平台静态库由 tools/build_libraw_*.ps1 / .sh 生成，README 中有完整命令。
LIBRAW_ROOT = $$PWD/third_party/libraw/LibRaw-0.21.2
INCLUDEPATH += $$LIBRAW_ROOT

win32 {
    # Windows 系统库：DWM 亚克力/圆角、COM、Shell、对话框
    LIBS += -ldwmapi -lole32 -lshell32 -luuid -luser32 -lgdi32 -lcomdlg32 -lws2_32
    # 按目标架构选择 LibRaw 静态库
    contains(QT_ARCH, x86_64) {
        LIBRAW_LIB = $$PWD/third_party/libraw/LibRaw-0.21.2/buildfiles/release-x86_64/liblibraw.a
    } else {
        LIBRAW_LIB = $$PWD/third_party/libraw/LibRaw-0.21.2/buildfiles/release-x86_32/liblibraw.a
    }
}

unix:!android {
    # Linux：pthread/dl 用于线程池与动态加载
    LIBS += -lpthread -ldl
    LIBRAW_LIB = $$PWD/third_party/libraw/LibRaw-0.21.2/buildfiles/release-linux-x86_64/liblibraw.a
    # 静态 xcb 桌面平台插件：解决 Kali/Ubuntu/CentOS 上缺少 xcb 导致窗口一闪而过
    include($$PWD/platform/linux-xcb/linux-xcb.pri)
}

android {
    # Android：每个 ABI 单独编译 LibRaw，路径包含 ABI 名
    LIBRAW_LIB = $$PWD/third_party/libraw/LibRaw-0.21.2/buildfiles/release-android-$$ANDROID_TARGET_ARCH/liblibraw.a
}

# LibRaw 缺失时直接报错，绝不静默降级（RAW 是核心功能）
!exists($$LIBRAW_LIB) {
    error("缺少 LibRaw 静态库：$$LIBRAW_LIB。请先运行 tools/build_libraw_*.ps1 / .sh 生成。")
}
DEFINES += XU_HAVE_LIBRAW
LIBS += "$$LIBRAW_LIB"
# LibRaw 的字节序函数需要 Winsock 库；放在静态库之后以满足链接顺序
win32: LIBS += -lws2_32

# ---------------- 源文件 / 头文件 / 界面 / 资源 ----------------
SOURCES += \
    src/main.cpp \
    src/xu_common.cpp \
    src/xu_params.cpp \
    src/xu_image.cpp \
    src/xu_film.cpp \
    src/xu_engine.cpp \
    src/xu_face.cpp \
    src/xu_io.cpp \
    src/xu_exif.cpp \
    src/xu_settings.cpp \
    src/xu_presets.cpp \
    src/xu_glass.cpp \
    src/xu_theme.cpp \
    src/xu_widgets.cpp \
    src/xu_dialogs.cpp \
    src/xu_batch.cpp \
    src/xu_mainwindow.cpp

HEADERS += \
    src/xu_common.h \
    src/xu_params.h \
    src/xu_image.h \
    src/xu_film.h \
    src/xu_engine.h \
    src/xu_face.h \
    src/xu_io.h \
    src/xu_exif.h \
    src/xu_settings.h \
    src/xu_presets.h \
    src/xu_glass.h \
    src/xu_theme.h \
    src/xu_widgets.h \
    src/xu_dialogs.h \
    src/xu_batch.h \
    src/xu_mainwindow.h

FORMS += ui/mainwindow.ui
RESOURCES += res/resources.qrc

# Windows 可执行文件图标（app.ico）
win32: RC_ICONS = res/app.ico

# ---------------- 静态 Qt：插件与运行库全部进单文件 ----------------
contains(QT_CONFIG, static) {
    DEFINES += QT_STATIC_APP

    win32 {
        # MinGW 的 libgcc / libstdc++ / winpthread 也静态链接
        QMAKE_LFLAGS += -static
        # 静态插件：Windows 平台、JPEG/GIF/ICO；现代风格插件仅 Qt6 提供
        QTPLUGIN += qwindows qjpeg qgif qico
        greaterThan(QT_MAJOR_VERSION, 5): QTPLUGIN += qmodernwindowsstyle
    }

    unix:!android {
        # Linux 静态可执行文件；平台插件 linuxfb / offscreen 由静态 Qt 提供
        QMAKE_LFLAGS += -static
        QTPLUGIN += qlinuxfb qoffscreen qvnc qjpeg qgif qico
    }
}

# ---------------- 编译优化：像素循环优先 ----------------
QMAKE_CXXFLAGS_RELEASE += -O3 -fno-math-errno
# 图像处理存在大量指针重解释，关闭严格别名优化保证正确性
QMAKE_CXXFLAGS_RELEASE += -fno-strict-aliasing

# UTF-8 源码/执行字符集（仅 GCC/Clang 系编译器）
win32-g++|unix: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8

# ---------------- 输出目录：全部放影子构建目录，避免污染源码 ----------------
# Android 下保持 DESTDIR 为空：qmake 的 object_script 名称不能包含目录，
# 否则 Windows 版 qmake 会生成非法文件名；.so 直接放在构建根目录即可。
android: DESTDIR =
else: DESTDIR = $$OUT_PWD/bin
OBJECTS_DIR = $$OUT_PWD/build/obj
MOC_DIR = $$OUT_PWD/build/moc
RCC_DIR = $$OUT_PWD/build/rcc
UI_DIR = $$OUT_PWD/build/ui

# ---------------- Android 打包配置 ----------------
android {
    # Android 需要 QtAndroidExtras 申请存储权限
    QT += androidextras
    # 工程自带的 AndroidManifest.xml、图标与资源
    ANDROID_PACKAGE_SOURCE_DIR = $$PWD/android
    # Android 9 (API 28) 起步；64 位与 32 位 APK 分别构建
    ANDROID_MIN_SDK_VERSION = 28
    ANDROID_TARGET_SDK_VERSION = 28
    ANDROID_VERSION_CODE = 1
    ANDROID_VERSION_NAME = 1.0.0
    # 把应用图标与启动图打包进 APK
    DISTFILES += \
        android/AndroidManifest.xml \
        android/res/values/libs.xml \
        android/res/mipmap-hdpi/ic_launcher.png \
        android/res/mipmap-xhdpi/ic_launcher.png \
        android/res/mipmap-xxhdpi/ic_launcher.png \
        android/res/mipmap-xxxhdpi/ic_launcher.png
}
