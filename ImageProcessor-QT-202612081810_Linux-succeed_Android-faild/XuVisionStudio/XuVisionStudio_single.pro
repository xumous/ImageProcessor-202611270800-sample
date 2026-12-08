# -----------------------------------------------------------------------------
# XuVisionStudio_single.pro —— 单文件（单翻译单元）构建工程
# 说明：只编译 XuVisionStudio_single.cpp 一个源文件，配合静态 Qt 与静态 LibRaw，
#       最终在工程根目录产出不依赖任何外部 DLL 的 XuVisionStudio_single.exe。
# -----------------------------------------------------------------------------

QT += core gui widgets concurrent
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17
CONFIG -= debug_and_release
CONFIG += release

TARGET = XuVisionStudio_single
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

# ---------------- LibRaw 静态库（链接期并入 exe，无运行时依赖） ----------------
DEFINES += XU_HAVE_LIBRAW
INCLUDEPATH += $$PWD/third_party/libraw/LibRaw-0.21.2
LIBS += "$$PWD/third_party/libraw/LibRaw-0.21.2/buildfiles/release-x86_64/liblibraw.a"

# ---------------- 唯一的工程源文件 ----------------
SOURCES += XuVisionStudio_single.cpp

# 头文件与界面定义均已物理内联进上面的单文件源码，无需再参与构建

RESOURCES += res/resources.qrc
RC_ICONS = res/app.ico

win32: LIBS += -ldwmapi -lole32 -lshell32 -luuid -luser32 -lgdi32 -lcomdlg32

# 静态 Qt：静态链接 MinGW 运行库并显式导入所需插件
contains(QT_CONFIG, static) {
    DEFINES += QT_STATIC_APP
    QMAKE_LFLAGS += -static
    QTPLUGIN += qwindows qmodernwindowsstyle qjpeg qgif qico
}

QMAKE_CXXFLAGS_RELEASE += -O3 -fno-math-errno
QMAKE_CXXFLAGS_RELEASE += -fno-strict-aliasing
QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8

CONFIG(debug, debug|release) {
    DESTDIR = $$PWD/build/single/debug
} else {
    DESTDIR = $$PWD
}
OBJECTS_DIR = $$PWD/build/single/obj
MOC_DIR = $$PWD/build/single/moc
RCC_DIR = $$PWD/build/single/rcc
UI_DIR = $$PWD/build/single/ui
