#include "xu_cn_keywords.h"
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
结构体 界面主题 // 主题结构
{
    整数 id = 0; // 序号
    QString nameZh; // 中文名
    QString nameEn; // 英文名
    布尔 dark = 假; // 是否深色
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
    整数 radius = 12; // 圆角半径
};

// 全部主题
常量 std::vector<界面主题>& 界面主题列表(); // 主题列表

// 取指定序号的
常量 界面主题& 取界面主题(整数 index); // 取主题

// 生成 Qt 样式表：玻璃透明度由 glassOpacity（0..100）控制
QString 构建样式表(常量 界面主题& theme, 整数 glassOpacity); // 样式表

// 把颜色变成 CSS rgba() 字符串
QString 样式颜色(常量 QColor& color); // CSS 颜色

#endif // XU_THEME_H                                                            // 结束包含保护