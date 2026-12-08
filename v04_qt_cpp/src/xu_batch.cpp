// -----------------------------------------------------------------------------
// xu_batch.cpp —— 批量处理实现与对话框
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_batch.h"                                                           // 自身接口
#include "xu_common.h"                                                          // 公共工具
#include "xu_engine.h"                                                          // 渲染引擎
#include "xu_film.h"                                                            // 胶片名称
#include "xu_io.h"                                                              // 读写
#include "xu_presets.h"                                                         // 预设

#include <QComboBox>                                                            // 下拉
#include <QDialog>                                                              // 对话框
#include <QDialogButtonBox>                                                     // 按钮盒
#include <QDir>                                                                 // 目录
#include <QFileDialog>                                                          // 文件对话框
#include <QFileInfo>                                                            // 文件信息
#include <QFormLayout>                                                          // 表单布局
#include <QHBoxLayout>                                                          // 水平布局
#include <QLabel>                                                               // 标签
#include <QLineEdit>                                                            // 输入框
#include <QListWidget>                                                          // 列表
#include <QMessageBox>                                                          // 消息框
#include <QProgressBar>                                                         // 进度条
#include <QPushButton>                                                          // 按钮
#include <QSpinBox>                                                             // 数值框
#include <QApplication>                                                         // 应用
#include <QVBoxLayout>                                                          // 垂直布局

// 批量执行
bool XuBatchRunner::run(const XuBatchJob& job,
                        const std::function<void(const XuBatchProgress &)>& progress,
                        QString* error) // 执行
{
    if (job.files.isEmpty()) // 没有文件
    {
        if (error) *error = QStringLiteral("没有待处理的文件"); // 错误
        return false; // 失败
    }
    int success = 0; // 成功数
    for (int i = 0; i < job.files.size(); ++i) // 逐个
    {
        XuBatchProgress p; // 进度
        p.index = i; // 序号
        p.total = job.files.size(); // 总数
        p.file = job.files[i]; // 文件
        if (progress) // 回调
            progress(p); // 开始
        QString loadError; // 读取错误
        QImage image = xuLoadImage(job.files[i], &loadError); // 读取
        if (image.isNull()) // 失败
        {
            p.message = loadError; // 记录
            if (progress) progress(p); // 通知
            continue; // 下一个
        }
        XuParams params = job.params; // 复制参数
        if (job.resize) // 批量缩放覆盖
        {
            params.resizeEnabled = true; // 开启
            params.resizeWidth = job.width; // 宽
            params.resizeHeight = job.height; // 高
            params.resizeKeepAspect = true; // 保持比例
        }
        QImage result = XuEngine::renderPipeline(image, params, false); // 渲染
        // 输出路径
        const XuFilmProfile* film = xuFindFilm(params.filmStock); // 胶片
        const XuPrintProfile* paper = xuFindPrint(params.printStock); // 相纸
        const QString filmName = film ? film->nameEn : QStringLiteral("digital"); // 胶片名
        const QString paperName = paper ? paper->nameEn : QStringLiteral("paper"); // 相纸名
        const QString out = xuBuildExportPath(job.outputDir, job.files[i], job.pattern,
                                              filmName, paperName, i, job.format); // 路径
        QString saveError; // 保存错误
        const bool ok = xuSaveImage(result, out, job.quality, &saveError); // 保存
        if (ok && params.exportKeepMetadata && job.format.startsWith(QStringLiteral("jpg"))) // 保留拍摄信息
            xuEmbedExif(out, job.files[i], nullptr); // 复制 EXIF
        p.ok = ok; // 结果
        p.output = out; // 路径
        p.message = ok ? QStringLiteral("完成") : saveError; // 信息
        if (ok) // 成功
            ++success; // 计数
        if (progress) // 回调
            progress(p); // 通知
        QApplication::processEvents(); // 保持界面响应
    }
    if (error && success == 0) // 全部失败
        *error = QStringLiteral("所有文件都处理失败"); // 错误
    return success > 0; // 至少成功一个
}

// 批处理对话框
void xuShowBatchDialog(QWidget* parent, const QStringList& initialFiles, const XuParams& params)
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("批量处理")); // 标题
    dialog.resize(720, 560); // 尺寸
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 主布局
    layout->setSpacing(8); // 间距
    layout->addWidget(new QLabel(QStringLiteral("待处理文件（可拖入或添加）："), &dialog)); // 说明
    QListWidget* list = new QListWidget(&dialog); // 文件列表
    list->setSelectionMode(QAbstractItemView::ExtendedSelection); // 多选
    for (const QString& file : initialFiles) // 初始文件
        list->addItem(file); // 加入
    layout->addWidget(list, 1); // 加入布局
    // 文件操作按钮
    QHBoxLayout* fileButtons = new QHBoxLayout(); // 布局
    QPushButton* addFiles = new QPushButton(QStringLiteral("添加文件…"), &dialog); // 添加
    QPushButton* addFolder = new QPushButton(QStringLiteral("添加文件夹…"), &dialog); // 文件夹
    QPushButton* remove = new QPushButton(QStringLiteral("移除选中"), &dialog); // 移除
    QPushButton* clear = new QPushButton(QStringLiteral("清空"), &dialog); // 清空
    fileButtons->addWidget(addFiles); // 加入
    fileButtons->addWidget(addFolder); // 加入
    fileButtons->addWidget(remove); // 加入
    fileButtons->addStretch(1); // 弹簧
    fileButtons->addWidget(clear); // 加入
    layout->addLayout(fileButtons); // 加入
    // 参数区
    QFormLayout* form = new QFormLayout(); // 表单
    QComboBox* presetCombo = new QComboBox(&dialog); // 预设
    presetCombo->addItem(QStringLiteral("使用当前调整")); // 当前
    presetCombo->addItems(xuPresetNames()); // 内置与用户预设
    QLineEdit* outputDir = new QLineEdit(QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport"), &dialog);
    // 输出目录
    QHBoxLayout* dirRow = new QHBoxLayout(); // 目录行
    QPushButton* browse = new QPushButton(QStringLiteral("浏览…"), &dialog); // 浏览
    dirRow->addWidget(outputDir, 1); // 输入
    dirRow->addWidget(browse); // 按钮
    QComboBox* formatCombo = new QComboBox(&dialog); // 格式
    formatCombo->addItems({
        QStringLiteral("jpg"), QStringLiteral("png"), QStringLiteral("bmp"), QStringLiteral("tiff")
    }); // 格式列表
    QSpinBox* quality = new QSpinBox(&dialog); // 质量
    quality->setRange(1, 100); // 范围
    quality->setValue(params.exportQuality); // 默认
    QLineEdit* pattern = new QLineEdit(params.exportFileNamePattern, &dialog); // 模板
    form->addRow(QStringLiteral("使用预设："), presetCombo); // 加入
    form->addRow(QStringLiteral("输出目录："), dirRow); // 加入
    form->addRow(QStringLiteral("输出格式："), formatCombo); // 加入
    form->addRow(QStringLiteral("JPEG 质量："), quality); // 加入
    form->addRow(QStringLiteral("文件名模板："), pattern); // 加入
    layout->addLayout(form); // 加入
    QProgressBar* progressBar = new QProgressBar(&dialog); // 进度条
    progressBar->setRange(0, 100); // 范围
    progressBar->setValue(0); // 初值
    layout->addWidget(progressBar); // 加入
    QLabel* logLabel = new QLabel(QStringLiteral("准备就绪"), &dialog); // 日志
    logLabel->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(logLabel); // 加入
    // 底部按钮
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Close, &dialog); // 关闭
    QPushButton* start = box->addButton(QStringLiteral("开始处理"), QDialogButtonBox::AcceptRole); // 开始
    layout->addWidget(box); // 加入
    // 文件操作连接
    QObject::connect(addFiles, &QPushButton::clicked, &dialog, [&]()
    {
        // 添加文件
        const QStringList files = QFileDialog::getOpenFileNames(&dialog, QStringLiteral("选择图片"),
                                                                QString(), xuOpenFileFilter()); // 选择
        for (const QString& f : files) if (list->findItems(f, Qt::MatchExactly).isEmpty()) list->addItem(f); // 去重加入
    });
    QObject::connect(addFolder, &QPushButton::clicked, &dialog, [&]()
    {
        // 添加文件夹
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择文件夹")); // 选择
        if (dir.isEmpty()) return; // 取消
        const QDir d(dir); // 目录
        const QStringList filters = {
            QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
            QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
            QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef")
        }; // 过滤
        for (const QFileInfo& info : d.entryInfoList(filters, QDir::Files)) // 遍历
            list->addItem(info.absoluteFilePath()); // 加入
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&]()
    {
        // 移除
        for (QListWidgetItem* item : list->selectedItems()) // 选中项
            delete item; // 删除
    });
    QObject::connect(clear, &QPushButton::clicked, &dialog, [&]() { list->clear(); }); // 清空
    QObject::connect(browse, &QPushButton::clicked, &dialog, [&]()
    {
        // 浏览输出目录
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择输出目录"), outputDir->text());
        // 选择
        if (!dir.isEmpty()) outputDir->setText(dir); // 设置
    });
    // 开始处理
    QObject::connect(start, &QPushButton::clicked, &dialog, [&]()
    {
        // 点击
        if (list->count() == 0) // 没有文件
        {
            QMessageBox::information(&dialog, QStringLiteral("批处理"), QStringLiteral("请先添加文件")); // 提示
            return; // 返回
        }
        XuBatchJob job; // 任务
        for (int i = 0; i < list->count(); ++i) // 收集文件
            job.files << list->item(i)->text(); // 路径
        job.params = params; // 当前参数
        bool found = false; // 找预设
        if (presetCombo->currentIndex() > 0) // 选了预设
        {
            const QString name = presetCombo->currentText(); // 名称
            const XuParams preset = xuPresetByName(name, &found); // 读取
            if (found) job.params = preset; // 覆盖
        }
        job.outputDir = outputDir->text(); // 输出目录
        job.format = formatCombo->currentText(); // 格式
        job.quality = quality->value(); // 质量
        job.pattern = pattern->text(); // 模板
        start->setEnabled(false); // 禁用按钮
        QString error; // 错误
        XuBatchRunner::run(job, [&](const XuBatchProgress& p)
        {
            // 执行
            progressBar->setValue(int(100.0 * (p.index + 1) / std::max(1, p.total))); // 进度
            logLabel->setText(QStringLiteral("[%1/%2] %3 → %4")
                              .arg(p.index + 1).arg(p.total)
                              .arg(QFileInfo(p.file).fileName(), p.message)); // 日志
            QApplication::processEvents(); // 刷新界面
        }, &error);
        start->setEnabled(true); // 恢复按钮
        if (!error.isEmpty()) // 有错误
            QMessageBox::warning(&dialog, QStringLiteral("批处理"), error); // 提示
        else // 成功
            QMessageBox::information(&dialog, QStringLiteral("批处理"), QStringLiteral("全部处理完成")); // 提示
    });
    dialog.exec(); // 显示
}