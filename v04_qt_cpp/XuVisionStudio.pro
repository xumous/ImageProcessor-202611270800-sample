# -----------------------------------------------------------------------------
# 徐某·光影工坊 XuVision Studio —— Qt 6 静态单文件图像处理器工程文件
# 作者：徐某（仅代码署名，界面里只在“关于”中显示）
# 说明：本工程使用 qmake 构建，Release + 静态 Qt + 静态运行库，最终只产出一个 exe
# -----------------------------------------------------------------------------

# 需要用到的基础 Qt 模块：核心、界面、控件、并行计算（多线程硬件加速）
QT += core gui widgets concurrent

# 让 qmake 在 Qt6 下也生成窗口程序（Qt5 兼容写法）
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# 使用 C++17：结构化绑定、std::optional 等特性可用
CONFIG += c++17

# 关闭 debug 与 release 同时生成的模式，只保留 Release，缩短构建时间
CONFIG -= debug_and_release
CONFIG += release

# 生成的目标可执行文件名（英文名，避免任何命令行/打包工具出现编码问题）
TARGET = XuVisionStudio

# 工程类型：桌面应用程序
TEMPLATE = app

# 允许使用已废弃 API 时会给出警告，但这里主动关闭，保持构建输出干净
DEFINES += QT_DEPRECATED_WARNINGS

# ---------------- LibRaw 完整 RAW 解码（静态库，随 exe 一起分发） ----------------
# 源码与静态库位于 third_party/libraw，构建命令见 README
DEFINES += XU_HAVE_LIBRAW
INCLUDEPATH += $$PWD/third_party/libraw/LibRaw-0.21.2
LIBS += "$$PWD/third_party/libraw/LibRaw-0.21.2/buildfiles/release-x86_64/liblibraw.a"

# 源文件列表：每个模块单独成对（.h/.cpp），便于逐模块调试与维护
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

# 头文件列表（qmake 只用于依赖跟踪，moc 会自动处理需要元对象的类）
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

# Qt Designer 界面文件（.ui）：主窗口由 Designer 生成，其余对话框用代码构建
# 这样既保留 Qt Creator 可视化编辑主界面的能力，又避免大量 XML 带来的维护成本
FORMS += \
    ui/mainwindow.ui

# 资源文件：应用图标等内容编译进 exe，运行时无需外部文件
RESOURCES += \
    res/resources.qrc

# Windows 可执行文件图标（RC_ICONS 会生成 .rc 资源并链接进 exe）
RC_ICONS = res/app.ico

# 需要链接的系统库：DWM 亚克力模糊、COM、Shell 等
win32: LIBS += -ldwmapi -lole32 -lshell32 -luuid -luser32 -lgdi32 -lcomdlg32

# 只在静态 Qt 配置下启用的设置：把插件与运行库全部静态链接进单一 exe
contains(QT_CONFIG, static) {
    # 告诉代码当前是静态构建，方便显式导入平台/图片插件
    DEFINES += QT_STATIC_APP
    # MinGW 的 libgcc / libstdc++ / winpthread 也静态链接
    QMAKE_LFLAGS += -static
    # 显式请求需要的插件：Windows 平台、现代风格、JPEG/GIF/ICO 图片格式
    QTPLUGIN += qwindows qmodernwindowsstyle qjpeg qgif qico
}

# Release 优化选项：-O3 提升像素循环速度，-fno-math-errno 允许数学函数更激进优化
QMAKE_CXXFLAGS_RELEASE += -O3 -fno-math-errno

# 关闭严格别名优化风险（图像处理中存在大量指针重解释），保证正确性优先
QMAKE_CXXFLAGS_RELEASE += -fno-strict-aliasing

# 源文件与头文件的默认编码为 UTF-8（MinGW 默认即是，这里显式声明避免歧义）
QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8

# 输出目录整理：中间文件放到 build 下，最终 exe 直接放在工程根目录
CONFIG(debug, debug|release) {
    DESTDIR = $$PWD/build/debug
} else {
    DESTDIR = $$PWD
}
OBJECTS_DIR = $$PWD/build/obj
MOC_DIR = $$PWD/build/moc
RCC_DIR = $$PWD/build/rcc
UI_DIR = $$PWD/build/ui
