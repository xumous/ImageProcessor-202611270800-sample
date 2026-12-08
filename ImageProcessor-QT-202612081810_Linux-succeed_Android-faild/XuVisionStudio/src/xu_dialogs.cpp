// -----------------------------------------------------------------------------
// xu_dialogs.cpp —— 各类对话框实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_dialogs.h"                                                         // 自身接口
#include "xu_common.h"                                                          // 公共工具
#include "xu_film.h"                                                            // 胶片名称
#include "xu_io.h"                                                              // 文件过滤
#include "xu_settings.h"                                                        // 设置
#include "xu_theme.h"                                                           // 主题
#include "xu_widgets.h"                                                         // 控件工厂

#include <QCheckBox>                                                            // 复选框
#include <QColorDialog>                                                         // 颜色
#include <QComboBox>                                                            // 下拉
#include <QDialog>                                                              // 对话框
#include <QDialogButtonBox>                                                     // 按钮盒
#include <QDir>                                                                 // 目录
#include <QFileDialog>                                                          // 文件对话框
#include <QFileInfo>                                                            // 文件信息
#include <QFont>                                                                // 字体
#include <QFontComboBox>                                                        // 字体下拉
#include <QFormLayout>                                                          // 表单
#include <QHBoxLayout>                                                          // 水平布局
#include <QLabel>                                                               // 标签
#include <QLineEdit>                                                            // 输入
#include <QPixmap>                                                              // 位图
#include <QPushButton>                                                          // 按钮
#include <QSignalBlocker>                                                       // 信号阻断
#include <QSpinBox>                                                             // 数值
#include <QTextBrowser>                                                         // 富文本
#include <QVBoxLayout>                                                          // 垂直布局

// ------------------------------- 关于 --------------------------------------

// 关于对话框
void xuShowAboutDialog(QWidget* parent) // 关于
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("关于 光影工坊")); // 标题
    dialog.resize(560, 620); // 尺寸（足够显示许可信息）
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 布局
    layout->setSpacing(10); // 间距
    // 图标
    QLabel* logo = new QLabel(&dialog); // 图标标签
    const QPixmap icon(QStringLiteral(":/icons/app.ico")); // 读取图标
    logo->setPixmap(icon.scaled(88, 88, Qt::KeepAspectRatio, Qt::SmoothTransformation)); // 缩放
    logo->setAlignment(Qt::AlignCenter); // 居中
    layout->addWidget(logo); // 加入
    // 名称
    QLabel* name = new QLabel(QStringLiteral("光影工坊 · XuVision Studio"), &dialog); // 名称
    name->setObjectName(QStringLiteral("brandTitle")); // 样式
    name->setAlignment(Qt::AlignCenter); // 居中
    layout->addWidget(name); // 加入
    QLabel* version = new QLabel(QStringLiteral("版本 1.0.0 · 静态单文件构建"), &dialog); // 版本
    version->setObjectName(QStringLiteral("hintLabel")); // 样式
    version->setAlignment(Qt::AlignCenter); // 居中
    layout->addWidget(version); // 加入
    // 正文
    QTextBrowser* browser = new QTextBrowser(&dialog); // 富文本
    browser->setOpenExternalLinks(true); // 外链可点
    const QString html = QStringLiteral(
        "<h3>作者：徐某</h3>"
        "<p>一款面向摄影爱好者的高性能图像处理器：从导入、RAW 预览提取、胶片模拟、"
        "基础与局部调整、几何与裁剪、特效与视觉算法，一直到批量导出，全流程覆盖。</p>"
        "<p><b>核心技术</b></p>"
        "<ul>"
        "<li>纯手写像素流水线，多核并行 + 向量化友好循环</li>"
        "<li>真实 DWM 亚克力/云母透明玻璃界面，7 套主题</li>"
        "<li>胶片/相纸资料库（Portra、Ektar、Gold、Velvia、Cinestill、Tri-X 等）</li>"
        "<li>光晕、颗粒、眩光、柔光镜、对比遮罩、场景宽容度映射</li>"
        "<li>曲线、HSL、分离色调、颜色平衡、清晰度、去雾、降噪、锐化</li>"
        "<li>Sobel、阈值、伪彩色、浮雕、素描等视觉工具与人脸定位</li>"
        "<li>批量处理、预设、完整参数持久化</li>"
        "</ul>"
        "<p><b>运行环境</b>：Windows 10/11 x64，单文件 EXE，无需安装 Qt 或任何运行库。</p>"
        "<p><b>开源许可</b>：本项目以 GPL-3.0-or-later 发布；Qt 以 LGPL/GPL 双重许可，"
        "本程序采用静态链接，故整体按 GPL-3.0-or-later 分发。</p>"
        "<p>感谢 Qt 项目以及所有开源社区贡献者。</p>"); // HTML 内容
    browser->setHtml(html); // 设置
    layout->addWidget(browser, 1); // 加入
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok, &dialog); // 按钮
    layout->addWidget(box); // 加入
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 关闭
    dialog.exec(); // 执行
}

// ------------------------------- 设置 --------------------------------------

// 设置对话框
bool xuShowSettingsDialog(QWidget* parent) // 设置
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("首选项")); // 标题
    dialog.resize(620, 640); // 尺寸
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 主布局
    QFormLayout* form = new QFormLayout(); // 表单
    form->setLabelAlignment(Qt::AlignRight); // 标签右对齐
    // 主题
    QComboBox* themeCombo = new QComboBox(&dialog); // 主题
    for (const XuTheme& theme : xuThemes()) // 遍历
        themeCombo->addItem(theme.nameZh); // 加入名称
    themeCombo->setCurrentIndex(xuClampInt(xuSettingInt(XuKeys::Theme, 0), 0, int(xuThemes().size()) - 1)); // 当前
    // 模糊与透明度
    QCheckBox* blurCheck = new QCheckBox(QStringLiteral("启用系统亚克力模糊（真实透到桌面）"), &dialog); // 模糊
    blurCheck->setChecked(xuSettingBool(XuKeys::BlurEnabled, true)); // 当前值
    XuSliderRow opacity = xuMakeSliderRow(&dialog, QStringLiteral("玻璃不透明度"), 15, 100,
                                          xuSettingInt(XuKeys::GlassOpacity, 88), 1, 0, [](double)
                                          {
                                          }); // 透明度
    // 预览
    QComboBox* previewCombo = new QComboBox(&dialog); // 预览长边
    previewCombo->addItems({
        QStringLiteral("800"), QStringLiteral("1200"), QStringLiteral("1600"),
        QStringLiteral("2000"), QStringLiteral("2400"), QStringLiteral("3200")
    }); // 选项
    const int currentPreview = xuSettingInt(XuKeys::PreviewEdge, 1600); // 当前
    previewCombo->setCurrentIndex(xuClampInt((currentPreview - 800) / 400, 0, 5)); // 索引
    // 线程
    QSpinBox* threadsSpin = new QSpinBox(&dialog); // 线程
    threadsSpin->setRange(1, std::max(1, xuHardwareThreads() * 2)); // 范围
    threadsSpin->setValue(xuSettingInt(XuKeys::Threads, xuHardwareThreads())); // 当前
    // 撤销层数
    QSpinBox* undoSpin = new QSpinBox(&dialog); // 撤销
    undoSpin->setRange(10, 300); // 范围
    undoSpin->setValue(xuSettingInt(XuKeys::MaxUndo, 80)); // 当前
    // 棋盘格
    QSpinBox* checkerSpin = new QSpinBox(&dialog); // 棋盘格
    checkerSpin->setRange(6, 32); // 范围
    checkerSpin->setValue(xuSettingInt(XuKeys::CheckerSize, 12)); // 当前
    // 打开时自动曝光
    QCheckBox* autoExposureCheck = new QCheckBox(QStringLiteral("打开图片时自动测光"), &dialog); // 自动曝光
    autoExposureCheck->setChecked(xuSettingBool(XuKeys::AutoExposure, false)); // 当前
    // 剪切提示
    QCheckBox* clippingCheck = new QCheckBox(QStringLiteral("直方图显示剪切提示"), &dialog); // 剪切
    clippingCheck->setChecked(xuSettingBool(XuKeys::ShowClipping, true)); // 当前
    // 导出默认值
    QComboBox* formatCombo = new QComboBox(&dialog); // 格式
    formatCombo->addItems({
        QStringLiteral("jpg"), QStringLiteral("png"), QStringLiteral("bmp"), QStringLiteral("tiff")
    }); // 选项
    const QString currentFormat = xuSettingString(XuKeys::ExportFormat, QStringLiteral("jpg")); // 当前
    formatCombo->setCurrentIndex(std::max(0, formatCombo->findText(currentFormat))); // 设置
    QSpinBox* qualitySpin = new QSpinBox(&dialog); // 质量
    qualitySpin->setRange(1, 100); // 范围
    qualitySpin->setValue(xuSettingInt(XuKeys::ExportQuality, 95)); // 当前
    QLineEdit* dirEdit = new QLineEdit(
        xuSettingString(XuKeys::ExportDir, QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport")),
        &dialog); // 目录
    QPushButton* dirBrowse = new QPushButton(QStringLiteral("浏览…"), &dialog); // 浏览
    QHBoxLayout* dirRow = new QHBoxLayout(); // 行
    dirRow->addWidget(dirEdit, 1); // 输入
    dirRow->addWidget(dirBrowse); // 按钮
    QLineEdit* patternEdit = new QLineEdit(xuSettingString(XuKeys::ExportPattern, QStringLiteral("%name%_%film%")),
                                           &dialog); // 模板
    // 加入表单
    form->addRow(QStringLiteral("界面主题："), themeCombo); // 主题
    form->addRow(QString(), blurCheck); // 模糊
    form->addRow(QString(), opacity.widget); // 透明度
    form->addRow(QStringLiteral("预览长边（像素）："), previewCombo); // 预览
    form->addRow(QStringLiteral("并行线程数："), threadsSpin); // 线程
    form->addRow(QStringLiteral("撤销历史层数："), undoSpin); // 撤销
    form->addRow(QStringLiteral("透明棋盘格大小："), checkerSpin); // 棋盘格
    form->addRow(QString(), autoExposureCheck); // 自动曝光
    form->addRow(QString(), clippingCheck); // 剪切
    form->addRow(QStringLiteral("默认导出格式："), formatCombo); // 格式
    form->addRow(QStringLiteral("默认 JPEG 质量："), qualitySpin); // 质量
    form->addRow(QStringLiteral("默认导出目录："), dirRow); // 目录
    form->addRow(QStringLiteral("文件名模板："), patternEdit); // 模板
    layout->addLayout(form); // 加入
    // 说明
    QLabel* hint = new QLabel(QStringLiteral("模板可用占位符：%name% 原名、%film% 胶片、%paper% 相纸、"
                                  "%date% 日期、%time% 时间、%index% 序号。"), &dialog); // 提示
    hint->setWordWrap(true); // 自动换行
    hint->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(hint); // 加入
    layout->addStretch(1); // 弹簧
    // 底部按钮
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); // 按钮
    QPushButton* resetButton = box->addButton(QStringLiteral("恢复默认"), QDialogButtonBox::ResetRole); // 重置
    layout->addWidget(box); // 加入
    QObject::connect(dirBrowse, &QPushButton::clicked, &dialog, [&]()
    {
        // 浏览
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择导出目录"), dirEdit->text()); // 选择
        if (!dir.isEmpty()) dirEdit->setText(dir); // 设置
    });
    QObject::connect(resetButton, &QPushButton::clicked, &dialog, [&]()
    {
        // 恢复默认
        themeCombo->setCurrentIndex(0); // 主题
        blurCheck->setChecked(true); // 模糊
        opacity.slider->setValue(int((88 - 15) / 85.0 * 1000)); // 透明度
        previewCombo->setCurrentIndex(2); // 1600
        threadsSpin->setValue(xuHardwareThreads()); // 线程
        undoSpin->setValue(80); // 撤销
        checkerSpin->setValue(12); // 棋盘格
        autoExposureCheck->setChecked(false); // 自动曝光
        clippingCheck->setChecked(true); // 剪切
        formatCombo->setCurrentIndex(0); // jpg
        qualitySpin->setValue(95); // 质量
        dirEdit->setText(QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport")); // 目录
        patternEdit->setText(QStringLiteral("%name%_%film%")); // 模板
    });
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 确定
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); // 取消
    if (dialog.exec() != QDialog::Accepted) // 取消
        return false; // 未修改
    // 写入设置
    xuSetSetting(XuKeys::Theme, themeCombo->currentIndex()); // 主题
    xuSetSetting(XuKeys::BlurEnabled, blurCheck->isChecked()); // 模糊
    xuSetSetting(XuKeys::GlassOpacity, int(std::lround(opacity.spin->value()))); // 透明度
    xuSetSetting(XuKeys::PreviewEdge, previewCombo->currentText().toInt()); // 预览
    xuSetSetting(XuKeys::Threads, threadsSpin->value()); // 线程
    xuSetSetting(XuKeys::MaxUndo, undoSpin->value()); // 撤销
    xuSetSetting(XuKeys::CheckerSize, checkerSpin->value()); // 棋盘格
    xuSetSetting(XuKeys::AutoExposure, autoExposureCheck->isChecked()); // 自动曝光
    xuSetSetting(XuKeys::ShowClipping, clippingCheck->isChecked()); // 剪切
    xuSetSetting(XuKeys::ExportFormat, formatCombo->currentText()); // 格式
    xuSetSetting(XuKeys::ExportQuality, qualitySpin->value()); // 质量
    xuSetSetting(XuKeys::ExportDir, dirEdit->text()); // 目录
    xuSetSetting(XuKeys::ExportPattern, patternEdit->text()); // 模板
    return true; // 已修改
}

// ------------------------------- 导出 --------------------------------------

// 导出对话框
bool xuShowExportDialog(QWidget* parent, const QSize& sourceSize, XuExportOptions& options)
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("导出成片")); // 标题
    dialog.resize(600, 460); // 尺寸
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 布局
    QFormLayout* form = new QFormLayout(); // 表单
    QComboBox* formatCombo = new QComboBox(&dialog); // 格式
    formatCombo->addItems({
        QStringLiteral("jpg"), QStringLiteral("png"), QStringLiteral("bmp"),
        QStringLiteral("tiff"), QStringLiteral("ico")
    }); // 选项
    formatCombo->setCurrentText(options.format); // 当前
    QSpinBox* qualitySpin = new QSpinBox(&dialog); // 质量
    qualitySpin->setRange(1, 100); // 范围
    qualitySpin->setValue(options.quality); // 当前
    QLineEdit* dirEdit = new QLineEdit(options.directory.isEmpty()
                                           ? xuSettingString(XuKeys::ExportDir,
                                                             QDir::homePath() + QStringLiteral(
                                                                 "/Pictures/XuVisionExport"))
                                           : options.directory, &dialog); // 目录
    QPushButton* dirBrowse = new QPushButton(QStringLiteral("浏览…"), &dialog); // 浏览
    QHBoxLayout* dirRow = new QHBoxLayout(); // 行
    dirRow->addWidget(dirEdit, 1); // 输入
    dirRow->addWidget(dirBrowse); // 按钮
    QLineEdit* patternEdit = new QLineEdit(options.pattern, &dialog); // 模板
    QCheckBox* resizeCheck = new QCheckBox(QStringLiteral("调整输出尺寸"), &dialog); // 缩放
    resizeCheck->setChecked(options.resize); // 当前
    QSpinBox* widthSpin = new QSpinBox(&dialog); // 宽
    widthSpin->setRange(16, 30000); // 范围
    widthSpin->setValue(options.width > 0 ? options.width : sourceSize.width()); // 当前
    QSpinBox* heightSpin = new QSpinBox(&dialog); // 高
    heightSpin->setRange(16, 30000); // 范围
    heightSpin->setValue(options.height > 0 ? options.height : sourceSize.height()); // 当前
    QCheckBox* watermarkCheck = new QCheckBox(QStringLiteral("包含水印（如已设置）"), &dialog); // 水印
    watermarkCheck->setChecked(options.includeWatermark); // 当前
    QCheckBox* sixteenCheck = new QCheckBox(QStringLiteral("16 位 TIFF（仅 TIFF 生效）"), &dialog); // 16 位
    sixteenCheck->setChecked(options.sixteenBit); // 当前
    QCheckBox* lutCheck = new QCheckBox(QStringLiteral("同时导出 33³ .cube 调色 LUT"), &dialog); // LUT
    lutCheck->setChecked(options.exportLut); // 当前
    QHBoxLayout* sizeRow = new QHBoxLayout(); // 尺寸行
    sizeRow->addWidget(new QLabel(QStringLiteral("宽"), &dialog)); // 标签
    sizeRow->addWidget(widthSpin); // 宽
    sizeRow->addWidget(new QLabel(QStringLiteral("高"), &dialog)); // 标签
    sizeRow->addWidget(heightSpin); // 高
    sizeRow->addStretch(1); // 弹簧
    form->addRow(QStringLiteral("输出格式："), formatCombo); // 格式
    form->addRow(QStringLiteral("JPEG 质量："), qualitySpin); // 质量
    form->addRow(QStringLiteral("输出目录："), dirRow); // 目录
    form->addRow(QStringLiteral("文件名模板："), patternEdit); // 模板
    form->addRow(QString(), resizeCheck); // 缩放
    form->addRow(QString(), sizeRow); // 尺寸
    form->addRow(QString(), watermarkCheck); // 水印
    form->addRow(QString(), sixteenCheck); // 16 位
    form->addRow(QString(), lutCheck); // LUT
    layout->addLayout(form); // 加入
    QLabel* sizeInfo = new QLabel(QStringLiteral("源图尺寸：%1 × %2").arg(sourceSize.width()).arg(sourceSize.height()),
                                  &dialog); // 信息
    sizeInfo->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(sizeInfo); // 加入
    QLabel* pathInfo = new QLabel(&dialog); // 路径预览
    pathInfo->setObjectName(QStringLiteral("valueLabel")); // 样式
    pathInfo->setWordWrap(true); // 换行
    layout->addWidget(pathInfo); // 加入
    layout->addStretch(1); // 弹簧
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); // 按钮
    layout->addWidget(box); // 加入
    // 实时更新路径预览
    auto refreshPath = [&]()
    {
        // 刷新
        const QString preview = xuBuildExportPath(dirEdit->text(), QStringLiteral("示例文件名.jpg"),
                                                  patternEdit->text(), QStringLiteral("Kodak Portra 400"),
                                                  QStringLiteral("Kodak Portra Endura"), 0,
                                                  formatCombo->currentText()); // 生成
        pathInfo->setText(QStringLiteral("将保存为：") + preview); // 显示
    };
    refreshPath(); // 初次
    QObject::connect(dirEdit, &QLineEdit::textChanged, &dialog, [&]() { refreshPath(); }); // 目录变化
    QObject::connect(patternEdit, &QLineEdit::textChanged, &dialog, [&]() { refreshPath(); }); // 模板变化
    QObject::connect(formatCombo, &QComboBox::currentTextChanged, &dialog, [&]() { refreshPath(); }); // 格式变化
    QObject::connect(dirBrowse, &QPushButton::clicked, &dialog, [&]()
    {
        // 浏览
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择导出目录"), dirEdit->text()); // 选择
        if (!dir.isEmpty()) dirEdit->setText(dir); // 设置
    });
    QObject::connect(resizeCheck, &QCheckBox::toggled, &dialog, [&](bool on)
    {
        // 缩放开关
        widthSpin->setEnabled(on); // 启用宽
        heightSpin->setEnabled(on); // 启用高
    });
    widthSpin->setEnabled(options.resize); // 初始状态
    heightSpin->setEnabled(options.resize); // 初始状态
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 确定
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); // 取消
    if (dialog.exec() != QDialog::Accepted) // 取消
        return false; // 返回
    options.format = formatCombo->currentText(); // 格式
    options.quality = qualitySpin->value(); // 质量
    options.directory = dirEdit->text(); // 目录
    options.pattern = patternEdit->text(); // 模板
    options.resize = resizeCheck->isChecked(); // 缩放
    options.width = widthSpin->value(); // 宽
    options.height = heightSpin->value(); // 高
    options.includeWatermark = watermarkCheck->isChecked(); // 水印
    options.sixteenBit = sixteenCheck->isChecked(); // 16 位
    options.exportLut = lutCheck->isChecked(); // LUT
    xuSetSetting(XuKeys::ExportDir, options.directory); // 记住目录
    xuSetSetting(XuKeys::ExportPattern, options.pattern); // 记住模板
    xuSetSetting(XuKeys::ExportFormat, options.format); // 记住格式
    xuSetSetting(XuKeys::ExportQuality, options.quality); // 记住质量
    return true; // 成功
}

// ------------------------------- 水印 --------------------------------------

// 水印对话框
bool xuShowWatermarkDialog(QWidget* parent, XuParams& params) // 水印
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("水印设置")); // 标题
    dialog.resize(600, 660); // 尺寸
    XuParams edit = params; // 编辑副本
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 布局
    QFormLayout* form = new QFormLayout(); // 表单
    QCheckBox* enableCheck = new QCheckBox(QStringLiteral("启用水印"), &dialog); // 开关
    enableCheck->setChecked(edit.wmEnabled); // 当前
    QLineEdit* textEdit = new QLineEdit(edit.wmText, &dialog); // 文字
    textEdit->setPlaceholderText(QStringLiteral("例如：© 2026 光影工坊  /  XuVision")); // 占位
    QFontComboBox* fontCombo = new QFontComboBox(&dialog); // 字体
    fontCombo->setCurrentFont(QFont(edit.wmFontFamily)); // 当前
    XuSliderRow sizeRow = xuMakeSliderRow(&dialog, QStringLiteral("字号（短边百分比）"), 1, 20, edit.wmSize, 0.5, 1,
                                          [&](double v) { edit.wmSize = v; }); // 字号
    XuSliderRow opacityRow = xuMakeSliderRow(&dialog, QStringLiteral("不透明度"), 0, 100, edit.wmOpacity, 1, 0,
                                             [&](double v) { edit.wmOpacity = v; }); // 不透明度
    QPushButton* colorButton = new QPushButton(QStringLiteral("选择颜色"), &dialog); // 颜色按钮
    QColor watermarkColor = edit.wmColor; // 当前颜色
    auto refreshColor = [&]()
    {
        // 刷新
        colorButton->setStyleSheet(QStringLiteral("background:%1;color:%2;")
            .arg(xuCssColor(watermarkColor),
                 watermarkColor.lightness() > 128 ? QStringLiteral("#111") : QStringLiteral("#fff"))); // 样式
        edit.wmColor = watermarkColor; // 同步
    };
    refreshColor(); // 初始
    QComboBox* positionCombo = new QComboBox(&dialog); // 位置
    positionCombo->addItems({
        QStringLiteral("左上"), QStringLiteral("上中"), QStringLiteral("右上"),
        QStringLiteral("左中"), QStringLiteral("正中"), QStringLiteral("右中"),
        QStringLiteral("左下"), QStringLiteral("下中"), QStringLiteral("右下"),
        QStringLiteral("平铺")
    }); // 九宫格+平铺
    positionCombo->setCurrentIndex(xuClampInt(edit.wmPosition, 0, 9)); // 当前
    XuSliderRow rotationRow = xuMakeSliderRow(&dialog, QStringLiteral("旋转角度"), -90, 90, edit.wmRotation, 1, 0,
                                              [&](double v) { edit.wmRotation = v; }); // 旋转
    XuSliderRow marginRow = xuMakeSliderRow(&dialog, QStringLiteral("边距（百分比）"), 0, 20, edit.wmMargin, 0.5, 1,
                                            [&](double v) { edit.wmMargin = v; }); // 边距
    QLineEdit* imageEdit = new QLineEdit(edit.wmImagePath, &dialog); // 图片路径
    QPushButton* imageBrowse = new QPushButton(QStringLiteral("选择图片水印…"), &dialog); // 浏览
    XuSliderRow imageScaleRow = xuMakeSliderRow(&dialog, QStringLiteral("图片宽度（百分比）"), 2, 80, edit.wmImageScale, 1, 0,
                                                [&](double v) { edit.wmImageScale = v; }); // 图片比例
    QCheckBox* tileCheck = new QCheckBox(QStringLiteral("平铺（覆盖整张照片）"), &dialog); // 平铺
    tileCheck->setChecked(edit.wmTile); // 当前
    form->addRow(QString(), enableCheck); // 开关
    form->addRow(QStringLiteral("文字："), textEdit); // 文字
    form->addRow(QStringLiteral("字体："), fontCombo); // 字体
    form->addRow(QString(), sizeRow.widget); // 字号
    form->addRow(QString(), opacityRow.widget); // 不透明度
    form->addRow(QStringLiteral("颜色："), colorButton); // 颜色
    form->addRow(QStringLiteral("位置："), positionCombo); // 位置
    form->addRow(QString(), rotationRow.widget); // 旋转
    form->addRow(QString(), marginRow.widget); // 边距
    form->addRow(QStringLiteral("图片水印："), imageEdit); // 图片
    form->addRow(QString(), imageBrowse); // 浏览
    form->addRow(QString(), imageScaleRow.widget); // 图片比例
    form->addRow(QString(), tileCheck); // 平铺
    layout->addLayout(form); // 加入
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); // 按钮
    layout->addWidget(box); // 加入
    QObject::connect(colorButton, &QPushButton::clicked, &dialog, [&]()
    {
        // 选色
        const QColor picked = QColorDialog::getColor(watermarkColor, &dialog, QStringLiteral("水印颜色"),
                                                     QColorDialog::ShowAlphaChannel); // 选择
        if (picked.isValid())
        {
            watermarkColor = picked;
            refreshColor();
        } // 更新
    });
    QObject::connect(imageBrowse, &QPushButton::clicked, &dialog, [&]()
    {
        // 选图
        const QString file = QFileDialog::getOpenFileName(&dialog, QStringLiteral("选择水印图片"), QString(),
                                                          QStringLiteral(
                                                              "图片 (*.png *.jpg *.jpeg *.bmp *.ico);;所有文件 (*.*)")); // 选择
        if (!file.isEmpty()) imageEdit->setText(file); // 设置
    });
    QObject::connect(tileCheck, &QCheckBox::toggled, &dialog, [&](bool on)
    {
        // 平铺开关
        positionCombo->setEnabled(!on); // 平铺时禁用位置
    });
    positionCombo->setEnabled(!tileCheck->isChecked()); // 初始
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 确定
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); // 取消
    if (dialog.exec() != QDialog::Accepted) // 取消
        return false; // 返回
    edit.wmEnabled = enableCheck->isChecked(); // 开关
    edit.wmText = textEdit->text(); // 文字
    edit.wmFontFamily = fontCombo->currentFont().family(); // 字体
    edit.wmColor = watermarkColor; // 颜色
    edit.wmPosition = positionCombo->currentIndex(); // 位置
    edit.wmImagePath = imageEdit->text(); // 图片
    edit.wmTile = tileCheck->isChecked(); // 平铺
    params = edit; // 写回
    return true; // 成功
}

// ------------------------------- 缩放 --------------------------------------

// 缩放对话框
bool xuShowResizeDialog(QWidget* parent, const QSize& sourceSize,
                        int& width, int& height, bool& keepAspect) // 缩放
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("调整图像尺寸")); // 标题
    dialog.resize(420, 240); // 尺寸
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 布局
    QFormLayout* form = new QFormLayout(); // 表单
    QSpinBox* widthSpin = new QSpinBox(&dialog); // 宽
    widthSpin->setRange(16, 30000); // 范围
    widthSpin->setValue(width > 0 ? width : sourceSize.width()); // 当前
    QSpinBox* heightSpin = new QSpinBox(&dialog); // 高
    heightSpin->setRange(16, 30000); // 范围
    heightSpin->setValue(height > 0 ? height : sourceSize.height()); // 当前
    QCheckBox* aspectCheck = new QCheckBox(QStringLiteral("保持宽高比"), &dialog); // 比例
    aspectCheck->setChecked(keepAspect); // 当前
    form->addRow(QStringLiteral("宽度："), widthSpin); // 加入
    form->addRow(QStringLiteral("高度："), heightSpin); // 加入
    form->addRow(QString(), aspectCheck); // 加入
    layout->addLayout(form); // 加入
    QLabel* hint = new QLabel(QStringLiteral("源图尺寸：%1 × %2").arg(sourceSize.width()).arg(sourceSize.height()),
                              &dialog); // 提示
    hint->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(hint); // 加入
    layout->addStretch(1); // 弹簧
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); // 按钮
    layout->addWidget(box); // 加入
    // 宽高联动
    double ratio = sourceSize.height() > 0 ? double(sourceSize.width()) / sourceSize.height() : 1.0; // 比例
    QObject::connect(widthSpin, QOverload<int>::of(&QSpinBox::valueChanged), &dialog, [&](int value)
    {
        // 宽变化
        if (aspectCheck->isChecked() && ratio > 1e-6) // 保持比例
        {
            QSignalBlocker blocker(heightSpin); // 阻止回环
            heightSpin->setValue(int(std::lround(value / ratio))); // 计算高
        }
    });
    QObject::connect(heightSpin, QOverload<int>::of(&QSpinBox::valueChanged), &dialog, [&](int value)
    {
        // 高变化
        if (aspectCheck->isChecked() && ratio > 1e-6) // 保持比例
        {
            QSignalBlocker blocker(widthSpin); // 阻止回环
            widthSpin->setValue(int(std::lround(value * ratio))); // 计算宽
        }
    });
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 确定
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); // 取消
    if (dialog.exec() != QDialog::Accepted) // 取消
        return false; // 返回
    width = widthSpin->value(); // 宽
    height = heightSpin->value(); // 高
    keepAspect = aspectCheck->isChecked(); // 比例
    return true; // 成功
}