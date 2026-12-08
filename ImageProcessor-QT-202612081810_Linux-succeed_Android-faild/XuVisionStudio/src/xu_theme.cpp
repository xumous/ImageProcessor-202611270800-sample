// -----------------------------------------------------------------------------
// xu_theme.cpp —— 主题定义与样式表生成
// 作者：徐某
// 说明：配色与控件样式对齐“任务9”的透明玻璃风格：窗口本身完全透明，由系统
//       DWM 模糊桌面作为背景，面板、按钮、输入框只铺一层很淡的半透明玻璃。
// -----------------------------------------------------------------------------
#include "xu_theme.h"                                                           // 自身接口
#include "xu_common.h"                                                          // 钳制

// CSS 颜色：把 QColor 转成 rgba(...)
QString xuCssColor(const QColor& color) // CSS 颜色
{
    return QStringLiteral("rgba(%1, %2, %3, %4%)") // 模板
           .arg(color.red()) // 红
           .arg(color.green()) // 绿
           .arg(color.blue()) // 蓝
           .arg(color.alpha() * 100 / 255); // 不透明度百分比
}

// 构造一个主题（辅助函数）
static XuTheme makeTheme(int id, const QString& zh, const QString& en, bool dark,
                         const QColor& text, const QColor& sub, const QColor& accent,
                         const QColor& panel, const QColor& border,
                         const QColor& well, const QColor& wellBorder,
                         const QColor& input, const QColor& button,
                         const QColor& dialog, const QColor& blur) // 构造主题
{
    XuTheme t; // 结果
    t.id = id; // 序号
    t.nameZh = zh; // 中文名
    t.nameEn = en; // 英文名
    t.dark = dark; // 深浅
    t.text = text; // 主文字
    t.subText = sub; // 次文字
    t.titleText = text; // 标题
    t.accent = accent; // 强调
    t.accentSoft = QColor(accent.red(), accent.green(), accent.blue(), 65); // 柔和强调
    t.panel = panel; // 面板
    t.panelBorder = border; // 描边
    t.well = well; // 凹槽
    t.wellBorder = wellBorder; // 凹槽描边
    t.input = input; // 输入
    t.inputBorder = wellBorder; // 输入描边
    t.dialog = dialog; // 对话框
    t.button = button; // 按钮
    t.buttonHover = QColor(std::min(255, button.red() + 20), std::min(255, button.green() + 20),
                           std::min(255, button.blue() + 20), std::min(255, button.alpha() + 28)); // 悬停
    t.buttonBorder = border; // 按钮描边
    t.menu = QColor(panel.red(), panel.green(), panel.blue(), dark ? 232 : 244); // 菜单
    t.status = QColor(panel.red(), panel.green(), panel.blue(), dark ? 150 : 60); // 状态栏
    t.scroll = QColor(border.red(), border.green(), border.blue(), dark ? 130 : 110); // 滚动条
    t.blurTint = blur; // 模糊染色
    return t; // 返回
}

// 主题列表：前 3 套与任务9完全一致的玻璃配色，后面几套为同风格的变体
const std::vector<XuTheme>& xuThemes() // 主题列表
{
    static std::vector<XuTheme> list; // 静态列表
    if (!list.empty()) // 已初始化
        return list; // 返回
    // 0. 透明模糊浅色（对应任务9 GlassLight）
    list.push_back(makeTheme(0, QStringLiteral("透明浅玻璃"), QStringLiteral("Glass Light"), false,
                             QColor(32, 44, 60), QColor(84, 102, 124), QColor(80, 132, 204),
                             QColor(255, 255, 255, 60), QColor(255, 255, 255, 130),
                             QColor(255, 255, 255, 40), QColor(255, 255, 255, 110),
                             QColor(255, 255, 255, 140), QColor(255, 255, 255, 80),
                             QColor(255, 255, 255, 226), QColor(246, 249, 253, 88))); // 浅色玻璃
    // 1. 透明模糊深色（对应任务9 GlassDark）
    list.push_back(makeTheme(1, QStringLiteral("午夜深玻璃"), QStringLiteral("Glass Dark"), true,
                             QColor(232, 240, 250), QColor(160, 178, 200), QColor(110, 168, 240),
                             QColor(18, 26, 38, 90), QColor(255, 255, 255, 45),
                             QColor(8, 13, 20, 70), QColor(255, 255, 255, 35),
                             QColor(12, 18, 28, 140), QColor(50, 68, 92, 110),
                             QColor(22, 30, 43, 222), QColor(22, 30, 43, 130))); // 深色玻璃
    // 2. 透明模糊简约浅色（对应任务9 SimpleLight）
    list.push_back(makeTheme(2, QStringLiteral("简约浅玻璃"), QStringLiteral("Simple Light"), false,
                             QColor(33, 45, 58), QColor(96, 110, 128), QColor(70, 125, 200),
                             QColor(255, 255, 255, 50), QColor(255, 255, 255, 110),
                             QColor(255, 255, 255, 35), QColor(255, 255, 255, 90),
                             QColor(255, 255, 255, 130), QColor(255, 255, 255, 70),
                             QColor(250, 252, 255, 228), QColor(246, 248, 252, 80))); // 简约浅色
    // 3. 玫瑰晨光（浅色暖调）
    list.push_back(makeTheme(3, QStringLiteral("玫瑰晨光"), QStringLiteral("Rose Light"), false,
                             QColor(52, 34, 40), QColor(122, 92, 104), QColor(214, 112, 132),
                             QColor(255, 244, 246, 62), QColor(255, 255, 255, 132),
                             QColor(255, 255, 255, 42), QColor(255, 255, 255, 108),
                             QColor(255, 255, 255, 142), QColor(255, 255, 255, 82),
                             QColor(255, 248, 250, 228), QColor(255, 246, 248, 76))); // 玫瑰
    // 4. 森林翡翠（深色绿调）
    list.push_back(makeTheme(4, QStringLiteral("森林翡翠"), QStringLiteral("Emerald"), true,
                             QColor(232, 248, 240), QColor(160, 196, 180), QColor(46, 196, 138),
                             QColor(14, 34, 28, 96), QColor(120, 230, 190, 50),
                             QColor(8, 24, 20, 74), QColor(120, 230, 190, 38),
                             QColor(10, 28, 22, 145), QColor(38, 82, 66, 120),
                             QColor(16, 38, 32, 224), QColor(16, 38, 32, 122))); // 绿色
    // 5. 极简纯白（接近不透明）
    list.push_back(makeTheme(5, QStringLiteral("极简纯白"), QStringLiteral("Minimal White"), false,
                             QColor(32, 36, 42), QColor(96, 104, 116), QColor(0, 122, 204),
                             QColor(250, 250, 252, 242), QColor(0, 0, 0, 34),
                             QColor(242, 244, 248, 255), QColor(0, 0, 0, 26),
                             QColor(255, 255, 255, 255), QColor(238, 240, 244, 255),
                             QColor(250, 250, 252, 250), QColor(250, 250, 252, 230))); // 纯白
    // 6. 极简深空（接近不透明深色）
    list.push_back(makeTheme(6, QStringLiteral("极简深空"), QStringLiteral("Minimal Dark"), true,
                             QColor(230, 234, 240), QColor(150, 158, 170), QColor(90, 160, 255),
                             QColor(28, 30, 34, 246), QColor(255, 255, 255, 26),
                             QColor(20, 22, 26, 255), QColor(255, 255, 255, 22),
                             QColor(24, 26, 30, 255), QColor(40, 44, 50, 255),
                             QColor(28, 30, 34, 248), QColor(24, 26, 30, 235))); // 深空
    return list; // 返回
}

// 取主题
const XuTheme& xuThemeAt(int index) // 取主题
{
    const std::vector<XuTheme>& list = xuThemes(); // 列表
    if (index < 0 || index >= int(list.size())) // 越界
        return list.front(); // 返回第一个
    return list[size_t(index)]; // 返回指定
}

// 生成样式表
QString xuBuildStyleSheet(const XuTheme& theme, int glassOpacity) // 样式表
{
    const int alpha = xuClampInt(glassOpacity, 15, 100); // 玻璃强度
    // 面板/按钮/凹槽允许非常透明，真正的可读性由 DWM 模糊与文字颜色保证
    QColor panel = theme.panel; // 面板颜色
    panel.setAlpha(xuClampInt(theme.panel.alpha() * alpha / 100, 28, 255)); // 按设置缩放
    QColor button = theme.button; // 按钮
    button.setAlpha(xuClampInt(theme.button.alpha() * alpha / 100, 36, 255)); // 按设置缩放
    QColor well = theme.well; // 凹槽
    well.setAlpha(xuClampInt(theme.well.alpha() * alpha / 100, 22, 255)); // 按设置缩放
    QColor wellBorder = theme.wellBorder; // 凹槽描边
    wellBorder.setAlpha(xuClampInt(theme.wellBorder.alpha() * alpha / 100, 40, 255)); // 描边保持可见
    QColor input = theme.input; // 输入框
    input.setAlpha(xuClampInt(theme.input.alpha() * alpha / 100, 120, 255)); // 保证可读
    const QColor menu = theme.menu; // 菜单保持较实
    QColor dialog = theme.dialog; // 对话框底色
    dialog.setAlpha(255); // 对话框完全不透明，避免半透明残影
    const QString radius = QString::number(theme.radius); // 圆角
    // 界面缩放：Android 高 DPI 设备需要整体放大，桌面端保持 1.0 不变
    const double uiScale = xuUiScale(); // 当前缩放
    const int fontPx = std::max(9, int(std::lround(12.0 * uiScale))); // 正文字号
    const int padY = std::max(3, int(std::lround(5.0 * uiScale))); // 按钮纵向内边距
    const int padX = std::max(6, int(std::lround(10.0 * uiScale))); // 按钮横向内边距
    const int buttonMinH = std::max(18, int(std::lround(18.0 * uiScale))); // 按钮最小高度
    const int inputPadX = std::max(5, int(std::lround(8.0 * uiScale))); // 输入框内边距
    const int tabPadY = std::max(4, int(std::lround(5.0 * uiScale))); // 页签内边距
    const int tabPadX = std::max(6, int(std::lround(8.0 * uiScale))); // 页签内边距
    const int handle = std::max(12, int(std::lround(14.0 * uiScale))); // 滑块手柄
    const int indicator = std::max(14, int(std::lround(14.0 * uiScale))); // 复选框尺寸
    QString qss; // 结果
    // ------------------------------ 全局 -------------------------------------
    qss += QStringLiteral(
               "QWidget { color: %1; font-family: 'Noto Sans SC','Microsoft YaHei UI','Segoe UI'; font-size: %2px; }")
           .arg(xuCssColor(theme.text)).arg(fontPx);
#ifdef Q_OS_ANDROID // Android 没有桌面合成器，主窗口必须完全不透明，否则上一页会透出来
    QColor androidBackground = theme.dialog; // 用对话框底色作为主窗口底色
    androidBackground.setAlpha(255); // 强制不透明
    qss += QStringLiteral("QMainWindow { background: %1; }").arg(xuCssColor(androidBackground));
    qss += QStringLiteral("#centralWidget, #contentWidget { background: %1; }").arg(xuCssColor(androidBackground));
#else // 桌面端继续使用透明玻璃，由 DWM/合成器提供背景
    qss += QStringLiteral("QMainWindow { background: transparent; }");
#endif // 结束平台判断
    qss += QStringLiteral("QDialog { background-color: %1; border: 1px solid %2; border-radius: 10px; }").arg(
        xuCssColor(dialog), xuCssColor(theme.panelBorder));
    qss += QStringLiteral(
            "QToolTip { background: %1; color: %2; border: 1px solid %3; border-radius: 6px; padding: 4px 6px; }")
        .arg(xuCssColor(menu), xuCssColor(theme.text), xuCssColor(theme.panelBorder));
    // ------------------------------ 容器 -------------------------------------
    qss += QStringLiteral(
            "#leftPanel, #rightPanel, #titleBar, #bottomBar, #glassPanel { background: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(xuCssColor(panel), xuCssColor(theme.panelBorder), radius);
    qss += QStringLiteral("#sectionBox { background: transparent; border: none; }");
    qss += QStringLiteral(
        "#centralWidget, #contentWidget, #centerPanel, #viewerHost, #filmstripHost, #histogramHost, #curveHost, #rightActions, #scrollContent { background: transparent; }");
    qss += QStringLiteral("QLabel { background: transparent; }");
    qss += QStringLiteral("QLabel:disabled { color: %1; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("#brandTitle { font-size: 15px; font-weight: 700; color: %1; }").arg(
        xuCssColor(theme.titleText));
    qss += QStringLiteral("#brandSub { font-size: 10px; color: %1; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("#sectionTitle { font-weight: 700; color: %1; }").arg(xuCssColor(theme.titleText));
    qss += QStringLiteral("#hintLabel { color: %1; font-size: 11px; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("#valueLabel { color: %1; font-size: 11px; }").arg(xuCssColor(theme.accent));
    // ------------------------------ 按钮 -------------------------------------
    qss += QStringLiteral(
               "QPushButton, QToolButton { background: %1; border: 1px solid %2; border-radius: 8px; padding: %3px %4px; min-height: %5px; }")
           .arg(xuCssColor(button), xuCssColor(theme.buttonBorder)).arg(padY).arg(padX).arg(buttonMinH);
    qss += QStringLiteral("QPushButton:hover, QToolButton:hover { background: %1; border-color: %2; }").arg(
        xuCssColor(theme.buttonHover), xuCssColor(theme.accent));
    qss += QStringLiteral("QPushButton:pressed, QToolButton:pressed { background: %1; }").arg(
        xuCssColor(theme.accentSoft));
    qss += QStringLiteral("QPushButton:checked, QToolButton:checked { background: %1; border-color: %2; }").arg(
        xuCssColor(theme.accentSoft), xuCssColor(theme.accent));
    qss += QStringLiteral("QPushButton:disabled, QToolButton:disabled { color: %1; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("QPushButton#accentButton { background: %1; color: white; border: none; font-weight: 600; }").
        arg(
            xuCssColor(theme.accent));
    qss += QStringLiteral("#titleBar QToolButton { background: transparent; border: none; padding: 4px 8px; }");
    qss += QStringLiteral("#titleBar QToolButton:hover { background: %1; border-radius: 6px; }").arg(
        xuCssColor(theme.accentSoft));
    qss += QStringLiteral(
        "QToolButton#windowButton { background: transparent; border: none; border-radius: 6px; padding: 4px 9px; }");
    qss += QStringLiteral("QToolButton#windowButton:hover { background: %1; }").arg(xuCssColor(theme.buttonHover));
    qss += QStringLiteral(
        "QToolButton#closeButton { background: transparent; border: none; border-radius: 6px; padding: 4px 9px; }");
    qss += QStringLiteral("QToolButton#closeButton:hover { background: #e81123; color: white; }");
    // ------------------------------ 输入 -------------------------------------
    qss += QStringLiteral(
               "QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTextBrowser, QTextEdit, QPlainTextEdit { background: %1; color: %2; border: 1px solid %3; border-radius: 7px; padding: %5px %6px; selection-background-color: %4; selection-color: white; }")
           .arg(xuCssColor(input), xuCssColor(theme.text), xuCssColor(wellBorder), xuCssColor(theme.accent)).arg(padY)
           .arg(inputPadX);
    qss += QStringLiteral(
            "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QTextBrowser:focus { border: 1px solid %1; }")
        .arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QComboBox::drop-down { border: none; width: 18px; }");
    qss += QStringLiteral(
            "QComboBox QAbstractItemView { background: %1; color: %2; border: 1px solid %3; selection-background-color: %4; selection-color: %2; outline: 0; }")
        .arg(xuCssColor(menu), xuCssColor(theme.text), xuCssColor(theme.panelBorder), xuCssColor(theme.accentSoft));
    qss += QStringLiteral(
        "QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { width: 15px; border: none; background: transparent; }");
    qss += QStringLiteral("QTextBrowser { padding: 6px; }");
    // ------------------------------ 滑块 -------------------------------------
    qss += QStringLiteral("QSlider::groove:horizontal { height: 4px; background: %1; border-radius: 2px; }").arg(
        xuCssColor(wellBorder));
    qss += QStringLiteral("QSlider::sub-page:horizontal { background: %1; border-radius: 2px; }").arg(
        xuCssColor(theme.accent));
    qss += QStringLiteral("QSlider::add-page:horizontal { background: %1; border-radius: 2px; }").arg(
        xuCssColor(wellBorder));
    qss += QStringLiteral(
               "QSlider::handle:horizontal { width: %1px; height: %1px; margin: -%2px 0; border-radius: %3px; background: #ffffff; border: 1px solid %4; }")
           .arg(handle).arg(std::max(4, handle / 2 - 1)).arg(handle / 2).arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QSlider::handle:horizontal:hover { background: %1; }").arg(xuCssColor(theme.accentSoft));
    // ------------------------------ 选项卡 -----------------------------------
    qss += QStringLiteral("QTabWidget::pane { border: none; background: transparent; }");
    // 页签是 10 个单字标题，宽度非常紧张：字号和内边距不跟随整体缩放，
    // 否则 125%/150% 时最后两个页签会被挤出左栏（实测会出现“预/导”页签消失）。
    qss += QStringLiteral(
               "QTabBar::tab { background: transparent; color: %1; font-size: 12px; padding: %2px %3px; border: none; border-bottom: 2px solid transparent; }")
           .arg(xuCssColor(theme.subText)).arg(std::min(tabPadY, 6)).arg(std::min(tabPadX, 8));
    qss += QStringLiteral("QTabBar::tab:selected { color: %1; border-bottom: 2px solid %2; }").arg(
        xuCssColor(theme.text), xuCssColor(theme.accent));
    qss += QStringLiteral("QTabBar::tab:hover { color: %1; }").arg(xuCssColor(theme.text));
    // ------------------------------ 列表 -------------------------------------
    qss += QStringLiteral(
            "QListWidget, QListView, QTreeView, QTableWidget { background: %1; border: 1px solid %2; border-radius: 8px; outline: none; }")
        .arg(xuCssColor(well), xuCssColor(wellBorder));
    qss += QStringLiteral("QListWidget::item { padding: 4px; border-radius: 5px; }");
    qss += QStringLiteral("QListWidget::item:selected { background: %1; color: white; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QListWidget::item:hover { background: %1; }").arg(xuCssColor(theme.accentSoft));
    // ------------------------------ 滚动条 -----------------------------------
    qss += QStringLiteral("QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; border: none; }");
    qss += QStringLiteral("QScrollBar::handle:vertical { background: %1; border-radius: 3px; min-height: 26px; }").arg(
        xuCssColor(theme.scroll));
    qss += QStringLiteral("QScrollBar::handle:vertical:hover { background: %1; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }");
    qss += QStringLiteral("QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }");
    qss += QStringLiteral(
        "QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; border: none; }");
    qss += QStringLiteral("QScrollBar::handle:horizontal { background: %1; border-radius: 3px; min-width: 26px; }").arg(
        xuCssColor(theme.scroll));
    qss += QStringLiteral("QScrollBar::handle:horizontal:hover { background: %1; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }");
    qss += QStringLiteral(
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }");
    qss += QStringLiteral("QScrollArea { background: transparent; border: none; }");
    qss += QStringLiteral("QScrollArea > QWidget > QWidget { background: transparent; }");
    // ------------------------------ 菜单 -------------------------------------
    qss += QStringLiteral(
            "QMenu { background-color: %1; color: %2; border: 1px solid %3; border-radius: 8px; padding: 6px; }")
        .arg(xuCssColor(menu), xuCssColor(theme.text), xuCssColor(theme.panelBorder));
    qss += QStringLiteral("QMenu::item { padding: 5px 24px 5px 20px; border-radius: 4px; }");
    qss += QStringLiteral("QMenu::item:selected { background: %1; color: %2; }").arg(
        xuCssColor(theme.accentSoft), xuCssColor(theme.text));
    qss += QStringLiteral("QMenu::item:disabled { color: %1; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("QMenu::separator { height: 1px; background: %1; margin: 5px 8px; }").arg(
        xuCssColor(wellBorder));
    // ------------------------------ 复选/单选 --------------------------------
    qss += QStringLiteral("QCheckBox, QRadioButton { background: transparent; spacing: 6px; }");
    qss += QStringLiteral(
               "QCheckBox::indicator { width: %1px; height: %1px; border-radius: 4px; border: 1px solid %2; background: %3; }")
           .arg(indicator).arg(xuCssColor(theme.inputBorder), xuCssColor(input));
    qss += QStringLiteral("QCheckBox::indicator:hover { border-color: %1; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QCheckBox::indicator:checked { background: %1; border-color: %1; }").arg(
        xuCssColor(theme.accent));
    qss += QStringLiteral(
               "QRadioButton::indicator { width: %1px; height: %1px; border-radius: %2px; border: 1px solid %3; background: %4; }")
           .arg(indicator).arg(indicator / 2).arg(xuCssColor(theme.inputBorder), xuCssColor(input));
    qss += QStringLiteral("QRadioButton::indicator:hover { border-color: %1; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral(
            "QRadioButton::indicator:checked { border: 1px solid %1; background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5, stop:0 %1, stop:0.55 %1, stop:0.65 %2, stop:1 %2); }")
        .arg(xuCssColor(theme.accent), xuCssColor(input));
    // ------------------------------ 分组框/按钮盒 ----------------------------
    qss += QStringLiteral(
        "QGroupBox { border: 1px solid %1; border-radius: 10px; margin-top: 14px; padding-top: 8px; }").arg(
        xuCssColor(wellBorder));
    qss += QStringLiteral(
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: %1; font-weight: 600; }").arg(
        xuCssColor(theme.titleText));
    qss += QStringLiteral("QDialogButtonBox QPushButton { min-width: 76px; }");
    // ------------------------------ 其它 -------------------------------------
    qss += QStringLiteral(
            "QProgressBar { background: %1; border: none; border-radius: 5px; height: 8px; text-align: center; font-size: 9px; }")
        .arg(
            xuCssColor(well));
    qss += QStringLiteral("QProgressBar::chunk { background: %1; border-radius: 5px; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QStatusBar { background: %1; border-top: 1px solid %2; color: %3; }").arg(
        xuCssColor(theme.status), xuCssColor(wellBorder), xuCssColor(theme.text));
    qss += QStringLiteral("QStatusBar::item { border: none; }");
    qss += QStringLiteral("QSplitter::handle { background: transparent; width: 6px; }");
    qss += QStringLiteral("QMenuBar { background: transparent; color: %1; }").arg(xuCssColor(theme.text));
    qss += QStringLiteral("QMenuBar::item:selected { background: %1; border-radius: 4px; }").arg(
        xuCssColor(theme.accentSoft));
    return qss; // 返回
}