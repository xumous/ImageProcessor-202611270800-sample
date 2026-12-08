# -----------------------------------------------------------------------------
# 徐某：Linux 静态 XCB 平台插件构建片段
#
# 背景：官方预编译的静态 Qt（linux-musl）只带 linuxfb/offscreen/vnc，没有 xcb。
# 在 Kali/Ubuntu/CentOS 的 X11 桌面上运行时会报：
#   qt.qpa.plugin: Could not find the Qt platform plugin "xcb" in ""
# 表现为窗口一闪而过或根本不出界面。
#
# 解决办法：把 Qt 5.14.2 的 xcb 平台插件源码、Qt 自带的 xcb 扩展源码，
# 以及 musl 版 libxcb / libxkbcommon / libXau / libXdmcp 静态库一起编译进
# 最终的可执行文件。这样桌面端就能正常打开窗口，同时仍然保持“单文件、零依赖”。
#
# 依赖文件位置：third_party/linux-musl-xcb
#   lib/libxcb.a lib/libxkbcommon.a lib/libXau.a lib/libXdmcp.a
#   include/xcb/*.h include/xkbcommon/*.h include/X11/*.h
# 生成方法见 README 的“Linux 静态 XCB 依赖”一节。
# -----------------------------------------------------------------------------

XU_ROOT = $$PWD/../..
XU_XCB_DEPS = $$XU_ROOT/third_party/linux-musl-xcb
XU_XCB_SRC = $$XU_ROOT/third_party/qt-xcb-plugin
XU_XCB_3RDPARTY = $$XU_ROOT/third_party/qt-xcb-3rdparty

exists($$XU_XCB_DEPS/lib/libxcb.a) {
    DEFINES += XU_HAVE_XCB QT_BUILD_XCB_PLUGIN QT_STATICPLUGIN
    # 预编译的静态 Qt 没有配置 XCB 子特性，QT_CONFIG() 会因为宏未定义而除以零。
    # 这里显式关闭用不到的扩展：XInput2、会话管理、XKB 扩展（只用 xkbcommon 核心）。
    DEFINES += QT_FEATURE_xcb_xinput=-1 QT_FEATURE_xcb_sm=-1 QT_FEATURE_xkb=-1
    DEFINES += QT_FEATURE_xcb_native_painting=-1

    # Qt 私有头文件（QXcbConnection 等依赖）
    QT += core-private gui-private
    QT += edid_support-private fontdatabase_support-private service_support-private theme_support-private
    INCLUDEPATH += $$[QT_INSTALL_HEADERS]/QtPlatformHeaders

    INCLUDEPATH += \
        $$XU_XCB_DEPS/include \
        $$XU_XCB_DEPS/include/X11 \
        $$XU_XCB_SRC \
        $$XU_XCB_SRC/gl_integrations \
        $$XU_XCB_SRC/xkbcommon \
        $$PWD/shim \
        $$XU_XCB_3RDPARTY/include \
        $$XU_XCB_3RDPARTY/sysinclude \
        $$XU_XCB_3RDPARTY/include/xcb

    # Qt xcb 平台插件主体（qxcb）
    SOURCES += \
        $$XU_XCB_SRC/qxcbatom.cpp \
        $$XU_XCB_SRC/qxcbbackingstore.cpp \
        $$XU_XCB_SRC/qxcbclipboard.cpp \
        $$XU_XCB_SRC/qxcbconnection.cpp \
        $$XU_XCB_SRC/qxcbconnection_basic.cpp \
        $$XU_XCB_SRC/qxcbconnection_screens.cpp \
        $$XU_XCB_SRC/qxcbcursor.cpp \
        $$XU_XCB_SRC/qxcbdrag.cpp \
        $$XU_XCB_SRC/qxcbeventdispatcher.cpp \
        $$XU_XCB_SRC/qxcbeventqueue.cpp \
        $$XU_XCB_SRC/qxcbimage.cpp \
        $$XU_XCB_SRC/qxcbintegration.cpp \
        $$XU_XCB_SRC/qxcbkeyboard.cpp \
        $$XU_XCB_SRC/qxcbmain.cpp \
        $$XU_XCB_SRC/qxcbmime.cpp \
        $$XU_XCB_SRC/qxcbnativeinterface.cpp \
        $$XU_XCB_SRC/qxcbscreen.cpp \
        $$XU_XCB_SRC/qxcbsystemtraytracker.cpp \
        $$XU_XCB_SRC/qxcbwindow.cpp \
        $$XU_XCB_SRC/qxcbwmsupport.cpp \
        $$XU_XCB_SRC/qxcbxsettings.cpp \
        $$XU_XCB_SRC/gl_integrations/qxcbglintegration.cpp \
        $$XU_XCB_SRC/gl_integrations/qxcbglintegrationfactory.cpp \
        $$XU_XCB_SRC/gl_integrations/qxcbnativeinterfacehandler.cpp \
        $$XU_XCB_SRC/xkbcommon/qxkbcommon.cpp \
        $$XU_XCB_SRC/xkbcommon/qxkbcommon_3rdparty.cpp

    HEADERS += \
        $$XU_XCB_SRC/qxcbatom.h \
        $$XU_XCB_SRC/qxcbbackingstore.h \
        $$XU_XCB_SRC/qxcbclipboard.h \
        $$XU_XCB_SRC/qxcbconnection.h \
        $$XU_XCB_SRC/qxcbconnection_basic.h \
        $$XU_XCB_SRC/qxcbcursor.h \
        $$XU_XCB_SRC/qxcbdrag.h \
        $$XU_XCB_SRC/qxcbeventdispatcher.h \
        $$XU_XCB_SRC/qxcbeventqueue.h \
        $$XU_XCB_SRC/qxcbexport.h \
        $$XU_XCB_SRC/qxcbimage.h \
        $$XU_XCB_SRC/qxcbintegration.h \
        $$XU_XCB_SRC/qxcbkeyboard.h \
        $$XU_XCB_SRC/qxcbmime.h \
        $$XU_XCB_SRC/qxcbnativeinterface.h \
        $$XU_XCB_SRC/qxcbobject.h \
        $$XU_XCB_SRC/qxcbscreen.h \
        $$XU_XCB_SRC/qxcbsystemtraytracker.h \
        $$XU_XCB_SRC/qxcbwindow.h \
        $$XU_XCB_SRC/qxcbwmsupport.h \
        $$XU_XCB_SRC/qxcbxsettings.h \
        $$XU_XCB_SRC/gl_integrations/qxcbglintegration.h \
        $$XU_XCB_SRC/gl_integrations/qxcbglintegrationfactory.h \
        $$XU_XCB_SRC/gl_integrations/qxcbglintegrationplugin.h \
        $$XU_XCB_SRC/gl_integrations/qxcbnativeinterfacehandler.h \
        $$XU_XCB_SRC/xkbcommon/qxkbcommon_p.h

    # xcb-util 辅助实现（协议扩展本身直接使用 Alpine 预编译静态库）
    SOURCES += \
        $$XU_XCB_3RDPARTY/xcb-util/xcb_aux.c \
        $$XU_XCB_3RDPARTY/xcb-util/atoms.c \
        $$XU_XCB_3RDPARTY/xcb-util/event.c \
        $$XU_XCB_3RDPARTY/xcb-util-image/xcb_image.c \
        $$XU_XCB_3RDPARTY/xcb-util-keysyms/keysyms.c \
        $$XU_XCB_3RDPARTY/xcb-util-renderutil/util.c \
        $$XU_XCB_3RDPARTY/xcb-util-wm/icccm.c

    # 第三方 C 源码对警告比较敏感，只对本目录关闭部分告警；
    # atoms.c 使用了 vsnprintf 却没有包含 stdio.h（老编译器允许隐式声明），
    # 这里统一预包含常用 C 头，避免 Clang 18 把它当成错误。
    QMAKE_CFLAGS += -w -include stdio.h -include string.h -include stdlib.h

    # 静态依赖：顺序很重要（扩展库 → libxcb 核心 → Xau/Xdmcp）
    LIBS += \
        $$XU_XCB_DEPS/lib/libxcb-render.a \
        $$XU_XCB_DEPS/lib/libxcb-randr.a \
        $$XU_XCB_DEPS/lib/libxcb-shm.a \
        $$XU_XCB_DEPS/lib/libxcb-sync.a \
        $$XU_XCB_DEPS/lib/libxcb-shape.a \
        $$XU_XCB_DEPS/lib/libxcb-xfixes.a \
        $$XU_XCB_DEPS/lib/libxcb-xinerama.a \
        $$XU_XCB_DEPS/lib/libxcb-xinput.a \
        $$XU_XCB_DEPS/lib/libxcb-xkb.a \
        $$XU_XCB_DEPS/lib/libxcb.a \
        $$XU_XCB_DEPS/lib/libxkbcommon.a \
        $$XU_XCB_DEPS/lib/libXau.a \
        $$XU_XCB_DEPS/lib/libXdmcp.a \
        -ldl -lpthread -lm
} else {
    message("未找到 third_party/linux-musl-xcb/lib/libxcb.a，Linux 版将只包含 linuxfb/offscreen/vnc 平台。")
}
