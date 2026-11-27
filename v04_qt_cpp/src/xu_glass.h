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
namespace XuGlass // 命名空间
{
    // 给窗口应用系统模糊/亚克力；enabled=false 时关闭
    void applyBlur(QWidget* window, const QColor& tint, bool enabled, bool dark); // 应用模糊

    // 应用 Win11 圆角（失败时无害）
    void applyRoundedCorners(QWidget * window); // 圆角

    // 设置标题栏深色模式
    void setDarkTitleBar(QWidget* window, bool dark); // 深色标题栏

    // 去掉系统边框阴影（无边框窗口用）
    void removeSystemBorder(QWidget * window); // 去边框

    // 绘制一层玻璃高光（供自定义面板调用）
    void paintGlass(QWidget* widget, const QColor& panel, const QColor& border, int radius); // 绘制玻璃
}

#endif // XU_GLASS_H                                                             // 结束包含保护