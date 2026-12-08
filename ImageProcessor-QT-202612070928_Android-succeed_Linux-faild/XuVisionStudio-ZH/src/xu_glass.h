#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_glass.h —— 真实透明玻璃背景（Windows DWM 亚克力模糊）
// 作者：徐某
// 说明：窗口本身设置 WA_TranslucentBackground，再把 DWM 的亚克力/模糊效果
//       打开，就能真正“透到桌面”。Win11 优先使用系统云母/亚克力，Win10 回退。
// -----------------------------------------------------------------------------
#ifndef XU_GLASS_H                                                              // 防止重复包含
#define XU_GLASS_H                                                              // 包含标记

#include <QColor>                                                               // 颜色
#include <QWidget>                                                              // 控件

// 玻璃效果工具
命名空间 XuGlass // 命名空间
{
    // 给窗口应用系统模糊/亚克力；enabled=false 时关闭
    空类型 applyBlur(QWidget* window, 常量 QColor& 色调, 布尔 enabled, 布尔 dark); // 应用模糊

    // 应用 Win11 圆角（失败时无害）
    空类型 applyRoundedCorners(QWidget * window); // 圆角

    // 设置标题栏深色模式
    空类型 setDarkTitleBar(QWidget* window, 布尔 dark); // 深色标题栏

    // 去掉系统边框阴影（无边框窗口用）
    空类型 removeSystemBorder(QWidget * window); // 去边框

    // 绘制一层玻璃高光（供自定义面板调用）
    空类型 paintGlass(QWidget* widget, 常量 QColor& panel, 常量 QColor& border, 整数 radius); // 绘制玻璃
}

#endif // XU_GLASS_H                                                             // 结束包含保护