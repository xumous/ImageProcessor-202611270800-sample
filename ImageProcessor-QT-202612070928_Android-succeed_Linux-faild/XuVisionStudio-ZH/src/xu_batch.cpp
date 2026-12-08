#include "xu_cn_keywords.h"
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
布尔 批量执行器::run(常量 批量任务& job,
              常量 std::function<空类型(常量 批量进度 &)>& progress,
              QString* error) // 执行
{
    如果(job.文件集合.isEmpty()) // 没有文件
    {
        如果(error) * error = QStringLiteral("没有待处理的文件"); // 错误
        返回 假; // 失败
    }
    整数 success = 0; // 成功数
    对于(整数 i = 0;
    i < job.文件集合.size();
    ++i
    ) // 逐个
    {
        批量进度 p; // 进度
        p.index = i; // 序号
        p.total = job.文件集合.size(); // 总数
        p.file = job.文件集合[i]; // 文件
        如果(progress) // 回调
        progress(p); // 开始
        QString loadError; // 读取错误
        QImage image = 载入图像(job.文件集合[i], &loadError); // 读取
        如果(image.isNull()) // 失败
        {
            p.message = loadError; // 记录
            如果(progress)
            progress(p); // 通知
            继续; // 下一个
        }
        参数集合 params = job.params; // 复制参数
        如果(job.resize) // 批量缩放覆盖
        {
            params.缩放启用 = 真; // 开启
            params.缩放宽 = job.width; // 宽
            params.缩放高 = job.height; // 高
            params.缩放保持比例 = 真; // 保持比例
        }
        QImage result = 渲染引擎::渲染流水线(image, params, 假); // 渲染
        // 输出路径
        常量 胶片资料* 胶片 = 查找胶片(params.胶片型号); // 胶片
        常量 相纸资料* 相纸 = 查找相纸(params.相纸型号); // 相纸
        常量 QString filmName = 胶片 ? 胶片->nameEn : QStringLiteral("digital"); // 胶片名
        常量 QString paperName = 相纸 ? 相纸->nameEn : QStringLiteral("paper"); // 相纸名
        常量 QString out = 构建导出路径(job.outputDir, job.文件集合[i], job.模板,
                                filmName, paperName, i, job.format); // 路径
        QString saveError; // 保存错误
        常量 布尔 ok = 保存图像(result, out, job.质量, &saveError); // 保存
        如果(ok && params.导出保留信息 && job.format.startsWith(QStringLiteral("jpg"))) // 保留拍摄信息
        嵌入EXIF(out, job.文件集合[i], 空); // 复制 EXIF
        p.ok = ok; // 结果
        p.output = out; // 路径
        p.message = ok ? QStringLiteral("完成") : saveError; // 信息
        如果(ok) // 成功


        
        ++success; // 计数
        如果(progress) // 回调
        progress(p); // 通知
        QApplication::processEvents(); // 保持界面响应
    }
    如果(error && success == 0) // 全部失败
        * error = QStringLiteral("所有文件都处理失败"); // 错误
    返回 success
    >
    0; // 至少成功一个
}

// 批处理对话框
空类型 显示批处理对话框(QWidget* parent, 常量 QStringList& initialFiles, 常量 参数集合& params)
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("批量处理")); // 标题
    dialog.resize(720, 560); // 尺寸
    QVBoxLayout *layout = 新 QVBoxLayout(&dialog); // 主布局
    layout->setSpacing(8); // 间距
    layout->addWidget(新 QLabel(QStringLiteral("待处理文件（可拖入或添加）："), &dialog)); // 说明
    QListWidget *list = 新 QListWidget(&dialog); // 文件列表
    list->setSelectionMode(QAbstractItemView::ExtendedSelection); // 多选
    对于(常量 QString & file: initialFiles) // 初始文件
    list->addItem(file); // 加入
    layout->addWidget(list, 1); // 加入布局
    // 文件操作按钮
    QHBoxLayout *fileButtons = 新 QHBoxLayout(); // 布局
    QPushButton *addFiles = 新 QPushButton(QStringLiteral("添加文件…"), &dialog); // 添加
    QPushButton * addFolder = 新
    QPushButton(QStringLiteral("添加文件夹…"), &dialog); // 文件夹
    QPushButton * remove = 新
    QPushButton(QStringLiteral("移除选中"), &dialog); // 移除
    QPushButton * clear = 新
    QPushButton(QStringLiteral("清空"), &dialog); // 清空
    fileButtons->addWidget(addFiles); // 加入
    fileButtons->addWidget(addFolder); // 加入
    fileButtons->addWidget(remove); // 加入
    fileButtons->addStretch(1); // 弹簧
    fileButtons->addWidget(clear); // 加入
    layout->addLayout(fileButtons); // 加入
    // 参数区
    QFormLayout *form = 新 QFormLayout(); // 表单
    QComboBox *presetCombo = 新 QComboBox(&dialog); // 预设
    presetCombo->addItem(QStringLiteral("使用当前调整")); // 当前
    presetCombo->addItems(预设名称列表()); // 内置与用户预设
    QLineEdit *outputDir = 新 QLineEdit(QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport"), &dialog); // 输出目录
    QHBoxLayout * dirRow = 新
    QHBoxLayout(); // 目录行
    QPushButton * browse = 新
    QPushButton(QStringLiteral("浏览…"), &dialog); // 浏览
    dirRow->addWidget(outputDir, 1); // 输入
    dirRow->addWidget(browse); // 按钮
    QComboBox * formatCombo = 新
    QComboBox(&dialog); // 格式
    formatCombo->addItems({
        QStringLiteral("jpg"), QStringLiteral("png"), QStringLiteral("bmp"), QStringLiteral("tiff")
    }); // 格式列表
    QSpinBox *质量 = 新 QSpinBox(&dialog); // 质量
    质量->setRange(1, 100); // 范围
    质量->setValue(params.导出质量); // 默认
    QLineEdit * 模板 = 新
    QLineEdit(params.导出文件名模板, &dialog); // 模板
    form->addRow(QStringLiteral("使用预设："), presetCombo); // 加入
    form->addRow(QStringLiteral("输出目录："), dirRow); // 加入
    form->addRow(QStringLiteral("输出格式："), formatCombo); // 加入
    form->addRow(QStringLiteral("JPEG 质量："), 质量); // 加入
    form->addRow(QStringLiteral("文件名模板："), 模板); // 加入
    layout->addLayout(form); // 加入
    QProgressBar *progressBar = 新 QProgressBar(&dialog); // 进度条
    progressBar->setRange(0, 100); // 范围
    progressBar->setValue(0); // 初值
    layout->addWidget(progressBar); // 加入
    QLabel *logLabel = 新 QLabel(QStringLiteral("准备就绪"), &dialog); // 日志
    logLabel->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(logLabel); // 加入
    // 底部按钮
    QDialogButtonBox *box = 新 QDialogButtonBox(QDialogButtonBox::Close, &dialog); // 关闭
    QPushButton * start = box->addButton(QStringLiteral("开始处理"), QDialogButtonBox::AcceptRole); // 开始
    layout->addWidget(box); // 加入
    // 文件操作连接
    QObject::connect(addFiles, &QPushButton::clicked, &dialog, [&]()
    {
        // 添加文件
        常量 QStringList 文件集合 = QFileDialog::getOpenFileNames(&dialog, QStringLiteral("选择图片"),
                                                            QString(), 打开文件过滤器()); // 选择
        对于(常量 QString & f: 文件集合)
        如果(list->findItems(f, Qt::MatchExactly).isEmpty())
        list->addItem(f); // 去重加入
    });
    QObject::connect(addFolder, &QPushButton::clicked, &dialog, [&]()
    {
        // 添加文件夹
        常量 QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择文件夹")); // 选择
        如果(dir.isEmpty())
        返回; // 取消
        常量 QDir d(dir); // 目录
        常量 QStringList filters = {
            QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
            QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
            QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef")
        }; // 过滤
        对于(常量 QFileInfo & info: d.entryInfoList(filters, QDir::Files)) // 遍历
        list->addItem(info.absoluteFilePath()); // 加入
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&]()
    {
        // 移除
        对于(QListWidgetItem * item: list->selectedItems()) // 选中项
        删除 item; // 删除
    });
    QObject::connect(clear, &QPushButton::clicked, &dialog, [&]() { list->clear(); }); // 清空
    QObject::connect(browse, &QPushButton::clicked, &dialog, [&]()
    {
        // 浏览输出目录
        常量 QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择输出目录"), outputDir->text()); // 选择
        如果(!dir.isEmpty())
        outputDir->setText(dir); // 设置
    });
    // 开始处理
    QObject::connect(start, &QPushButton::clicked, &dialog, [&]()
    {
        // 点击
        如果(list->count() == 0) // 没有文件
        {
            QMessageBox::information(&dialog, QStringLiteral("批处理"), QStringLiteral("请先添加文件")); // 提示
            返回; // 返回
        }
        批量任务 job; // 任务
        对于(整数 i = 0;
        i < list->count();
        ++i
        ) // 收集文件
        job.文件集合 << list->item(i)->text(); // 路径
        job.params = params; // 当前参数
        布尔 found = 假; // 找预设
        如果(presetCombo->currentIndex() > 0) // 选了预设
        {
            常量 QString name = presetCombo->currentText(); // 名称
            常量 参数集合 preset = 按名称取预设(name, &found); // 读取
            如果(found)
            job.params = preset; // 覆盖
        }
        job.outputDir = outputDir->text(); // 输出目录
        job.format = formatCombo->currentText(); // 格式
        job.质量 = 质量->value(); // 质量
        job.模板 = 模板->text(); // 模板
        start->setEnabled(假); // 禁用按钮
        QString error; // 错误
        批量执行器::run(job, [&](常量 批量进度& p)
        {
            // 执行
            progressBar->setValue(整数(100.0 * (p.index + 1) / std::max(1, p.total))); // 进度
            logLabel->setText(QStringLiteral("[%1/%2] %3 → %4")
                              .arg(p.index + 1).arg(p.total)
                              .arg(QFileInfo(p.file).fileName(), p.message)); // 日志
            QApplication::processEvents(); // 刷新界面
        }, &error);
        start->setEnabled(真); // 恢复按钮
        如果(!error.isEmpty()) // 有错误
        QMessageBox::warning(&dialog, QStringLiteral("批处理"), error); // 提示
        否则 // 成功
            QMessageBox::information(&dialog, QStringLiteral("批处理"), QStringLiteral("全部处理完成")); // 提示
    });
    dialog.exec(); // 显示
}