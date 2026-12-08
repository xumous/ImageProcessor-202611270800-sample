// 徐某：QtXkbCommonSupport 私有头文件的转发垫片。
// 静态 Qt 在没有检测到 xkbcommon 时不会安装该模块的头文件；
// 我们在 Linux 构建里自带 xkbcommon 静态库，并把真正的 qxkbcommon_p.h
// 放在 third_party/qt-xcb-plugin/xkbcommon 目录（已加入 INCLUDEPATH），
// 这里只是让 qxcb 源码里的
// #include <QtXkbCommonSupport/private/qxkbcommon_p.h> 能找到它。
#include <qxkbcommon_p.h>