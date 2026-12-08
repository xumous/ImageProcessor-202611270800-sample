// -----------------------------------------------------------------------------
// xu_theme.h —— 界面主题（多套玻璃/简约配色）
// 作者：徐某
// 说明：主题只描述颜色与透明度；真正的“透到桌面”的模糊由 xu_glass 调 DWM 实现。
// -----------------------------------------------------------------------------
#ifndef XU_THEME_H                                                              // 防止重复包含
#define XU_THEME_H                                                              // 包含标记

#include <QColor>                                                               // 颜色
#include <QString>                                                              // 字符串
#include <vector>                                                               // 数组

// 一套主题的全部颜色槽位
struct XuTheme // 主题结构
{
    int id = 0; // 序号
    QString nameZh; // 中文名
    QString nameEn; // 英文名
    bool dark = false; // 是否深色
    QColor text; // 主文字
    QColor subText; // 次要文字
    QColor titleText; // 标题文字
    QColor accent; // 强调色
    QColor accentSoft; // 强调色柔和版
    QColor panel; // 面板底色（含透明度）
    QColor panelBorder; // 面板描边
    QColor well; // 凹槽/输入区
    QColor wellBorder; // 凹槽描边（滑块轨道等）
    QColor input; // 输入框
    QColor inputBorder; // 输入框描边
    QColor dialog; // 对话框底色（半透明玻璃）
    QColor button; // 按钮
    QColor buttonHover; // 按钮悬停
    QColor buttonBorder; // 按钮描边
    QColor menu; // 菜单
    QColor status; // 状态栏
    QColor scroll; // 滚动条
    QColor blurTint; // 系统模糊层染色（含 alpha）
    int radius = 12; // 圆角半径
};

// 全部主题
const std::vector<XuTheme>& xuThemes(); // 主题列表

// 取指定序号的
const XuTheme& xuThemeAt(int index); // 取主题

// 生成 Qt 样式表：玻璃透明度由 glassOpacity（0..100）控制
QString xuBuildStyleSheet(const XuTheme& theme, int glassOpacity); // 样式表

// 把颜色变成 CSS rgba() 字符串
QString xuCssColor(const QColor& color); // CSS 颜色

#endif // XU_THEME_H                                                            // 结束包含保护