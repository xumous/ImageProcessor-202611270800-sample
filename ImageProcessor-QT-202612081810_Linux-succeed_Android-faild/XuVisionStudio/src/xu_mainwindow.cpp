// -----------------------------------------------------------------------------
// xu_mainwindow.cpp —— 主窗口实现
// 作者：徐某
// 说明：本文件把界面、参数、渲染、导出串成完整工作流，并处理无边框窗口的
//       拖动/缩放、真实玻璃背景、主题切换、拖放导入、撤销重做等交互细节。
// -----------------------------------------------------------------------------
#include "xu_mainwindow.h" // 自身接口
#include "ui_mainwindow.h" // Designer 界面

#include "xu_batch.h"    // 批处理
#include "xu_common.h"   // 公共工具
#include "xu_dialogs.h"  // 对话框
#include "xu_face.h"     // 人脸
#include "xu_film.h"     // 胶片资料
#include "xu_glass.h"    // 玻璃
#include "xu_image.h"    // 图像算子
#include "xu_io.h"       // 读写
#include "xu_presets.h"  // 预设
#include "xu_settings.h" // 设置
#include "xu_theme.h"    // 主题
#include "xu_widgets.h"  // 自定义控件

#include <QAction>                   // 动作
#include <QApplication>              // 应用
#include <QCheckBox>                 // 复选框
#include <QClipboard>                // 剪贴板
#include <QCloseEvent>               // 关闭事件
#include <QComboBox>                 // 下拉
#include <QCursor>                   // 光标
#include <QDialog>                   // 对话框（统一主题）
#include <QDir>                      // 目录
#include <QDoubleSpinBox>            // 数值框（界面缩放时同步宽度）
#include <QDragEnterEvent>           // 拖入
#include <QDropEvent>                // 放下
#include <QFileDialog>               // 文件对话框
#include <QFileInfo>                 // 文件信息
#include <QFont>                     // 字体（界面缩放）
#include <QFrame>                    // 框架（参数卡片）
#include <QGuiApplication>           // 全局鼠标状态
#include <QHBoxLayout>               // 水平布局
#include <QInputDialog>              // 输入框
#include <QIcon>                     // 图标
#include <QLabel>                    // 标签
#include <QListWidget>               // 列表
#include <QMenu>                     // 菜单
#include <QMessageBox>               // 消息框
#include <QMimeData>                 // MIME
#include <QMouseEvent>               // 鼠标
#include <QPixmap>                   // 位图
#include <QPushButton>               // 按钮
#include <QScrollArea>               // 滚动区
#include <QScreen>                   // 屏幕
#include <QSlider>                   // 滑块
#include <QThreadPool>               // 线程池
#include <QToolButton>               // 工具按钮
#include <QUrl>                      // URL
#include <QVBoxLayout>               // 垂直布局
#include <QWindowStateChangeEvent>   // 状态变化
#include <QtConcurrent/QtConcurrent> // 并行
#include <cmath>                     // 数学

#ifdef Q_OS_WIN       // Windows
#ifndef NOMINMAX      // 防止宏
#define NOMINMAX      // 定义
#endif                // 结束
#include <windows.h>  // Win32
#include <windowsx.h> // 坐标宏
#endif                // 结束

// 清空布局（删除所有子控件）
static void clearLayout(QLayout* layout) // 清空
{
    if (!layout) // 空
        return; // 返回
    while (QLayoutItem* item = layout->takeAt(0)) // 逐个取出
    {
        if (QWidget* widget = item->widget()) // 子控件
            delete widget; // 删除
        if (QLayout* child = item->layout()) // 子布局
            clearLayout(child); // 递归清空
        delete item; // 删除项
    }
}

// 查找胶片中文名
static QString filmNameOf(const QString& id) // 胶片名
{
    const XuFilmProfile* profile = xuFindFilm(id); // 查找
    return profile ? profile->nameZh : QStringLiteral("无"); // 返回
}

// 查找相纸中文名
static QString paperNameOf(const QString& id) // 相纸名
{
    const XuPrintProfile* profile = xuFindPrint(id); // 查找
    return profile ? profile->nameZh : QStringLiteral("无"); // 返回
}

// 判断后缀是否为可打开图片
static bool isSupportedImage(const QString& path) // 判断
{
    const QString suffix = QFileInfo(path).suffix().toLower(); // 后缀
    static const QStringList supported = {
        // 支持列表
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), // 常用
        QStringLiteral("bmp"), QStringLiteral("gif"), QStringLiteral("ico"), // 常用
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("tga"), // 其它
        QStringLiteral("ppm"), QStringLiteral("pgm"), QStringLiteral("pnm"), // 便携格式
        QStringLiteral("wbmp"), QStringLiteral("xbm"), QStringLiteral("xpm") // 位图
    };
    return supported.contains(suffix) || xuIsRawExtension(path); // 常用或 RAW
}

// 构造
XuMainWindow::XuMainWindow(QWidget* parent) // 构造
    : QMainWindow(parent) // 基类
      ,
      ui(new Ui::MainWindow) // 界面
{
    ui->setupUi(this); // 加载 .ui
    // 左侧页签使用单字标题，避免 10 个中文页签在 300 像素宽度里被挤掉
    ui->leftTabs->setTabText(0, QStringLiteral("快")); // 快速
    ui->leftTabs->setTabText(1, QStringLiteral("胶")); // 胶片
    ui->leftTabs->setTabText(2, QStringLiteral("明")); // 明暗
    ui->leftTabs->setTabText(3, QStringLiteral("色")); // 颜色
    ui->leftTabs->setTabText(4, QStringLiteral("细")); // 细节
    ui->leftTabs->setTabText(5, QStringLiteral("效")); // 特效
    ui->leftTabs->setTabText(6, QStringLiteral("形")); // 几何
    ui->leftTabs->setTabText(7, QStringLiteral("视")); // 视觉
    ui->leftTabs->setTabText(8, QStringLiteral("预")); // 预设
    ui->leftTabs->setTabText(9, QStringLiteral("导")); // 导入
    ui->leftTabs->setTabToolTip(0, QStringLiteral("快速调整")); // 提示
    ui->leftTabs->setTabToolTip(1, QStringLiteral("胶片模拟")); // 提示
    ui->leftTabs->setTabToolTip(2, QStringLiteral("明暗与曲线")); // 提示
    ui->leftTabs->setTabToolTip(3, QStringLiteral("颜色与 HSL")); // 提示
    ui->leftTabs->setTabToolTip(4, QStringLiteral("锐化与降噪")); // 提示
    ui->leftTabs->setTabToolTip(5, QStringLiteral("内置特效")); // 提示
    ui->leftTabs->setTabToolTip(6, QStringLiteral("旋转裁剪缩放")); // 提示
    ui->leftTabs->setTabToolTip(7, QStringLiteral("视觉算法")); // 提示
    ui->leftTabs->setTabToolTip(8, QStringLiteral("预设管理")); // 提示
    ui->leftTabs->setTabToolTip(9, QStringLiteral("导入与最近文件")); // 提示
    // 无边框 + 透明背景，让 DWM 亚克力真正透出来
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window); // 无边框
#ifdef Q_OS_ANDROID // Android 没有桌面合成器：透明窗口会让上一页/上一个对话框的画面透出来
    setAttribute(Qt::WA_TranslucentBackground, false); // 关闭透明
    setAttribute(Qt::WA_NoSystemBackground, false); // 允许系统/自绘背景
    setAttribute(Qt::WA_OpaquePaintEvent, true); // 主窗口完全不透明
    setAutoFillBackground(true); // 自动填充背景，避免残影
#else // 桌面端保留玻璃效果
    setAttribute(Qt::WA_TranslucentBackground, true); // 透明背景
    setAttribute(Qt::WA_NoSystemBackground, true); // 不画系统背景
#endif // 结束平台判断
    setAcceptDrops(true); // 接受拖放
    ui->menuBar->setVisible(false); // 隐藏原生菜单栏
    // 读取设置
    m_themeIndex = xuClampInt(xuSettingInt(XuKeys::Theme, 0), 0, int(xuThemes().size()) - 1); // 主题
    m_blurEnabled = xuSettingBool(XuKeys::BlurEnabled, true); // 模糊
    m_glassOpacity = xuClampInt(xuSettingInt(XuKeys::GlassOpacity, 88), 15, 100); // 透明度
    m_previewEdge = xuClampInt(xuSettingInt(XuKeys::PreviewEdge, 1600), 600, 3600); // 预览
    m_maxUndo = xuClampInt(xuSettingInt(XuKeys::MaxUndo, 80), 10, 300); // 撤销
    // 构建
    buildUi(); // 界面
    buildPanels(); // 参数面板
    applyPreviewSettings(); // 预览/线程/主题
    applyUiScale(); // 应用整体缩放（Android 自动放大，桌面可手动调）
    // 渲染防抖与异步
    m_renderTimer.setSingleShot(true); // 单次
    connect(&m_renderTimer, &QTimer::timeout, this, [this]()
    {
        startRenderNow();
    }); // 超时渲染
    connect(&m_renderWatcher, &QFutureWatcher<XuRenderResult>::finished, this, [this]()
    {
        // 渲染完成
        m_rendering = false; // 标记空闲
        const XuRenderResult result = m_renderWatcher.result(); // 取结果
        if (m_activeGeneration == m_renderGeneration) // 代次一致
            displayResult(result); // 显示
        if (m_pendingRender) // 有后续请求
        {
            m_pendingRender = false; // 清除
            startRenderNow(); // 再渲染
        }
    });
    m_historyAnchor = m_params; // 历史锚点
    m_undoTimer.start(); // 计时开始
    // 全局事件过滤：所有对话框/独立窗口都按当前主题套用透明玻璃，避免出现“主窗口白、弹窗黑”
    qApp->installEventFilter(this); // 全局过滤
    // 拖拽标题栏
    ui->titleBar->installEventFilter(this); // 安装过滤器
    ui->brandLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true); // 文字不挡鼠标
    ui->brandSubLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true); // 文字不挡鼠标
    ui->logoLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true); // 图标不挡鼠标
    // 恢复窗口几何
    const QByteArray geometry = xuSettings().value(QLatin1String(XuKeys::WindowGeometry)).toByteArray(); // 几何
    const QRect available = screen() ? screen()->availableGeometry() : QRect(0, 0, 1500, 920); // 可用桌面
    if (!geometry.isEmpty()) // 有记录
    {
        restoreGeometry(geometry); // 恢复
        // 防止上次在更大屏幕上保存的位置落到当前屏幕之外
        QRect frame = frameGeometry(); // 当前窗口矩形
        if (!available.intersects(frame)) // 完全在屏幕外
            move(available.center() - rect().center()); // 拉回中心
    }
    else // 没记录
    {
        resize(std::max(900, std::min(1500, available.width() - 60)),
               std::max(600, std::min(920, available.height() - 60))); // 适配当前屏幕
        move(available.center() - rect().center()); // 居中
    }
    updateTitle(); // 标题
    showMessage(QStringLiteral("拖入照片或点击“打开图片”开始")); // 提示
}

// 析构
XuMainWindow::~XuMainWindow() // 析构
{
    if (m_renderWatcher.isRunning()) // 还有渲染
        m_renderWatcher.waitForFinished(); // 等待结束
    delete ui; // 删除界面
}

// 外部打开
void XuMainWindow::openExternal(const QString& path) // 打开
{
    openPath(path); // 复用
}

// 外部应用预设
void XuMainWindow::applyPresetExternal(const QString& name) // 应用预设
{
    applyPresetByName(name); // 复用
}

// 选择左侧页签
void XuMainWindow::selectToolTab(int index) // 选择页签
{
    if (ui&& ui


    
    ->
    leftTabs
    ) // 有效
    ui->leftTabs->setCurrentIndex(xuClampInt(index, 0, ui->leftTabs->count() - 1)); // 设置
}

// 构建界面
void XuMainWindow::buildUi() // 构建
{
    // 图标
    ui->logoLabel->setPixmap(QPixmap(QStringLiteral(":/icons/app.ico"))
        .scaled(32, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation)); // 图标
    setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico"))); // 窗口图标
    // 查看器
    QVBoxLayout* viewerLayout = new QVBoxLayout(ui->viewerHost); // 查看器布局
    viewerLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_viewer = new XuViewer(ui->viewerHost); // 创建
    viewerLayout->addWidget(m_viewer); // 加入
    // 直方图
    QVBoxLayout* histLayout = new QVBoxLayout(ui->histogramHost); // 直方图布局
    histLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_histogram = new XuHistogramWidget(ui->histogramHost); // 创建
    histLayout->addWidget(m_histogram); // 加入
    // 曲线
    buildRightPanel(); // 右侧面板
    // 胶片条
    QVBoxLayout* stripLayout = new QVBoxLayout(ui->filmstripHost); // 胶片条布局
    stripLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_filmstrip = new XuFilmstrip(ui->filmstripHost); // 创建
    stripLayout->addWidget(m_filmstrip); // 加入
    m_filmstrip->onSelected = [this](int index)
    {
        // 选择回调
        if (!m_loading && index >= 0 && index != m_currentIndex) // 有效
            openIndex(index); // 打开
    };
    // 查看器回调
    m_viewer->onZoomChanged = [this](double zoom)
    {
        // 缩放
        ui->statusZoom->setText(m_viewer->isFit()
                                    ? QStringLiteral("适应")
                                    : QStringLiteral("%1%").arg(int(std::lround(zoom * 100)))); // 显示
    };
    m_viewer->onImageClicked = [this](QPointF unit)
    {
        // 点击
        if (m_wbPicking) // 取色模式
            pickWhiteBalance(unit); // 取白平衡
    };
    // 裁剪框拖动：实时写回参数；预览显示未裁剪图，不需要重新渲染
    m_viewer->onCropChanged = [this](const QRectF& rect)
    {
        m_params.cropEnabled = true; // 启用
        m_params.cropX = rect.x(); // 左
        m_params.cropY = rect.y(); // 上
        m_params.cropW = rect.width(); // 宽
        m_params.cropH = rect.height(); // 高
    };
    // 裁剪结束：记录一次历史并同步手调滑块
    m_viewer->onCropFinished = [this]()
    {
        recordUndo(); // 历史
        QTimer::singleShot(0, this, [this]() { buildPanels(); }); // 同步
    };
    // 标题栏菜单
    buildTitleMenus(); // 菜单
    // 窗口按钮
    connect(ui->btnMin, &QToolButton::clicked, this, &XuMainWindow::showMinimized); // 最小化
    connect(ui->btnMax, &QToolButton::clicked, this, [this]()
    {
        // 最大化/还原
        if (isMaximized()) // 已最大化
            showNormal(); // 还原
        else // 否则
            showMaximized(); // 最大化
    });
    connect(ui->btnClose, &QToolButton::clicked, this, &XuMainWindow::close); // 关闭
    // 右侧快捷按钮
    connect(ui->btnExportQuick, &QPushButton::clicked, this, [this]()
    {
        quickExport();
    }); // 导出
    connect(ui->btnBatchQuick, &QPushButton::clicked, this, [this]()
    {
        showBatchDialog();
    }); // 批处理
    // 文件动作
    connect(ui->actionOpen, &QAction::triggered, this, [this]()
    {
        openFileDialog();
    }); // 打开
    connect(ui->actionOpenFolder, &QAction::triggered, this, [this]()
    {
        openFolderDialog();
    }); // 文件夹
    connect(ui->actionPaste, &QAction::triggered, this, [this]()
    {
        pasteFromClipboard();
    }); // 粘贴
    connect(ui->actionSave, &QAction::triggered, this, [this]()
    {
        saveImageDialog(false);
    }); // 保存
    connect(ui->actionSaveAs, &QAction::triggered, this, [this]()
    {
        saveImageDialog(true);
    }); // 另存
    connect(ui->actionExport, &QAction::triggered, this, [this]()
    {
        quickExport();
    }); // 导出
    connect(ui->actionBatch, &QAction::triggered, this, [this]()
    {
        showBatchDialog();
    }); // 批处理
    connect(ui->actionQuit, &QAction::triggered, this, &XuMainWindow::close); // 退出
    // 编辑动作
    connect(ui->actionUndo, &QAction::triggered, this, [this]()
    {
        undo();
    }); // 撤销
    connect(ui->actionRedo, &QAction::triggered, this, [this]()
    {
        redo();
    }); // 重做
    connect(ui->actionCopySettings, &QAction::triggered, this, [this]()
    {
        copySettings();
    }); // 复制设置
    connect(ui->actionPasteSettings, &QAction::triggered, this, [this]()
    {
        pasteSettings();
    }); // 粘贴设置
    connect(ui->actionReset, &QAction::triggered, this, [this]()
    {
        resetAll();
    }); // 重置
    connect(ui->actionSettings, &QAction::triggered, this, [this]()
    {
        // 设置
        if (xuShowSettingsDialog(this)) // 修改了
        {
            applyPreviewSettings(); // 应用
            // 事件循环下一轮再整体刷新一次，确保样式表、调色板与 DWM 模糊一次性完全生效
            QTimer::singleShot(60, this, [this]()
            {
                applyTheme(); // 再套用一次
                if (m_viewer) m_viewer->update(); // 重绘
                if (m_histogram) m_histogram->update(); // 重绘
                if (m_curve) m_curve->update(); // 重绘
            });
            showMessage(QStringLiteral("设置已保存")); // 提示
        }
    });
    // 视图动作
    connect(ui->actionZoomIn, &QAction::triggered, this, [this]()
    {
        m_viewer->zoomIn();
    }); // 放大
    connect(ui->actionZoomOut, &QAction::triggered, this, [this]()
    {
        m_viewer->zoomOut();
    }); // 缩小
    connect(ui->actionFit, &QAction::triggered, this, [this]()
    {
        m_viewer->fitToWindow();
    }); // 适应
    connect(ui->actionActual, &QAction::triggered, this, [this]()
    {
        m_viewer->setZoom(1.0);
    }); // 100%
    connect(ui->actionCompare, &QAction::triggered, this, [this]()
    {
        toggleCompare();
    }); // 对比
    connect(ui->actionHistogram, &QAction::toggled, this,
            [this](bool on)
            {
                ui->histogramHost->setVisible(on);
            }); // 直方图
    connect(ui->actionFilmstrip, &QAction::toggled, this,
            [this](bool on)
            {
                ui->filmstripHost->setVisible(on);
            }); // 胶片条
    connect(ui->actionFullscreen, &QAction::triggered, this, [this]()
    {
        // 全屏
        if (isFullScreen())
            showNormal();
        else
            showFullScreen(); // 切换
    });
    connect(ui->actionAbout, &QAction::triggered, this, [this]()
    {
        xuShowAboutDialog(this);
    }); // 关于
    connect(ui->actionAboutQt, &QAction::triggered, this, [this]()
    {
        QMessageBox::aboutQt(this);
    }); // 关于 Qt
    connect(ui->actionPrev, &QAction::triggered, this, [this]()
    {
        if (m_currentIndex > 0) openIndex(m_currentIndex - 1);
    }); // 上一张
    connect(ui->actionNext, &QAction::triggered, this, [this]()
    {
        if (m_currentIndex + 1 < m_files.size()) openIndex(m_currentIndex + 1);
    }); // 下一张
    connect(ui->actionWbPick, &QAction::triggered, this, [this]()
    {
        // 白平衡吸管
        m_wbPicking = !m_wbPicking; // 切换
        m_viewer->setCursor(m_wbPicking ? Qt::CrossCursor : Qt::ArrowCursor); // 光标
        showMessage(m_wbPicking
                        ? QStringLiteral("在白平衡吸管模式下点击画面中性灰区域")
                        : QStringLiteral("已退出白平衡吸管")); // 提示
    });
    connect(ui->actionFaceDetect, &QAction::triggered, this, [this]()
    {
        // 人脸
        m_params.faceDetectEnabled = true; // 打开
        detectFaces(); // 检测
    });
    // 快捷键也挂到窗口
    addAction(ui->actionPrev); // 上一张
    addAction(ui->actionNext); // 下一张
    addAction(ui->actionWbPick); // 白平衡
    addAction(ui->actionFaceDetect); // 人脸
}

// 标题栏菜单
void XuMainWindow::buildTitleMenus() // 菜单
{
    ui->btnMenuFile->setMenu(ui->menuFile); // 文件
    ui->btnMenuFile->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuEdit->setMenu(ui->menuEdit); // 编辑
    ui->btnMenuEdit->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuView->setMenu(ui->menuView); // 视图
    ui->btnMenuView->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    // 界面整体缩放：Android 默认已经放大，桌面端也可以手动调大，解决“界面太小不能整体放大”
    QMenu* scaleMenu = ui->menuView->addMenu(QStringLiteral("界面缩放")); // 子菜单
    static const int scalePercents[] = {100, 125, 150, 175, 200}; // 可选比例
    for (const int percent : scalePercents) // 逐个添加
    {
        QAction* action = scaleMenu->addAction(QStringLiteral("%1%").arg(percent)); // 菜单项
        action->setCheckable(true); // 可勾选
        action->setChecked(int(std::lround(xuUiScale() * 100.0)) == percent); // 当前比例
        connect(action, &QAction::triggered, this, [this, scaleMenu, percent]()
        {
            // 切换缩放
            xuSetUiScale(percent / 100.0); // 更新全局系数
            xuSetSetting(XuKeys::UiScale, percent); // 持久化
            for (QAction* other : scaleMenu->actions()) // 更新勾选状态
                other->setChecked(other->text() == QStringLiteral("%1%").arg(percent)); // 只勾当前
            applyUiScale(); // 立即应用
        });
    }
    ui->btnMenuFilter->setMenu(ui->menuView); // 占位，下面替换为真正的滤镜菜单
    QMenu* filterMenu = new QMenu(ui->btnMenuFilter); // 滤镜菜单
    for (const XuPreset& preset : xuBuiltinPresets()) // 把内置预设放进菜单
    {
        QAction* action = filterMenu->addAction(preset.name); // 新建动作
        connect(action, &QAction::triggered, this, [this, preset]()
        {
            // 点击应用
            applyPresetByName(preset.name); // 应用预设
        });
    }
    filterMenu->addSeparator(); // 分隔线
    filterMenu->addAction(QStringLiteral("重置全部调整"), this, [this]()
    {
        resetAll();
    }); // 重置
    ui->btnMenuFilter->setMenu(filterMenu); // 使用滤镜菜单
    ui->btnMenuFilter->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuHelp->setMenu(ui->menuHelp); // 帮助
    ui->btnMenuHelp->setPopupMode(QToolButton::InstantPopup); // 点击弹出
}

// 重建所有参数面板
void XuMainWindow::buildPanels() // 面板
{
    // 通用：为页面创建滚动区并回调构建函数
    auto setup = [&](QWidget* page, const std::function<void(QVBoxLayout *)>& builder)
    {
        // 内部函数
        QLayout* pageLayout = page->layout(); // 页面布局
        if (!pageLayout) // 没有布局
        {
            pageLayout = new QVBoxLayout(page); // 新建
            pageLayout->setContentsMargins(0, 0, 0, 0); // 无边距
        }
        clearLayout(pageLayout); // 清空
        QVBoxLayout* inner = nullptr; // 内容布局
        QWidget* scroll = xuMakeScrollPanel(page, &inner); // 滚动面板
        pageLayout->addWidget(scroll); // 加入
        builder(inner); // 构建
    };
    setup(ui->tabImport, [this](QVBoxLayout* l)
    {
        buildImportPanel(l);
    }); // 导入
    setup(ui->tabQuick, [this](QVBoxLayout* l)
    {
        buildQuickPanel(l);
    }); // 快速
    setup(ui->tabFilm, [this](QVBoxLayout* l)
    {
        buildFilmPanel(l);
    }); // 胶片
    setup(ui->tabTone, [this](QVBoxLayout* l)
    {
        buildTonePanel(l);
    }); // 明暗
    setup(ui->tabColor, [this](QVBoxLayout* l)
    {
        buildColorPanel(l);
    }); // 颜色
    setup(ui->tabDetail, [this](QVBoxLayout* l)
    {
        buildDetailPanel(l);
    }); // 细节
    setup(ui->tabEffects, [this](QVBoxLayout* l)
    {
        buildEffectsPanel(l);
    }); // 特效
    setup(ui->tabGeometry, [this](QVBoxLayout* l)
    {
        buildGeometryPanel(l);
    }); // 几何
    setup(ui->tabCv, [this](QVBoxLayout* l)
    {
        buildCvPanel(l);
    }); // 视觉
    setup(ui->tabPresets, [this](QVBoxLayout* l)
    {
        buildPresetPanel(l);
    }); // 预设
    // 新建的参数卡片立即套用当前主题配色（深色主题下重建面板也不会闪回浅色）
    const XuTheme& theme = xuThemeAt(m_themeIndex); // 当前主题
    QColor card = theme.well; // 卡片底色
    card.setAlpha(xuClampInt(theme.well.alpha() * m_glassOpacity / 100, 22, 255)); // 跟随透明度
    for (QFrame* frame : findChildren<QFrame*>()) // 所有框架
        if (frame->objectName() == QStringLiteral("sectionBox")) // 参数卡片
            static_cast<XuSectionBox*>(frame)->setColors(card, theme.panelBorder, theme.titleText); // 套用主题
    if (m_curve) // 曲线
        m_curve->setCurveSet(m_params.curve); // 同步
}

// ------------------------------- 面板构建辅助 -------------------------------

// 新建一个分组并返回内容布局
static QVBoxLayout* addSection(QVBoxLayout* parent, const QString& title, bool collapsed = false) // 分组
{
    XuSectionBox* box = new XuSectionBox(title, parent->parentWidget()); // 创建
    box->setCollapsed(collapsed); // 折叠状态
    parent->addWidget(box); // 加入
    return box->contentLayout(); // 返回内容布局
}

// 添加滑块行
static void addSlider(QVBoxLayout* parent, const QString& label, double minimum, double maximum,
                      double value, double step, int decimals,
                      const std::function<void(double)>& callback) // 滑块
{
    const XuSliderRow row = xuMakeSliderRow(parent->parentWidget(), label, minimum, maximum,
                                            value, step, decimals, callback); // 创建
    parent->addWidget(row.widget); // 加入
}

// ------------------------------- 导入页 -------------------------------------

// 导入页
void XuMainWindow::buildImportPanel(QVBoxLayout* layout) // 导入
{
    QVBoxLayout* content = addSection(layout, QStringLiteral("导入照片")); // 分组
    content->addWidget(xuMakeButton(content->parentWidget(), QStringLiteral("打开图片…"), true,
                                    [this]()
                                    {
                                        openFileDialog();
                                    })); // 打开
    content->addWidget(xuMakeButton(content->parentWidget(), QStringLiteral("打开文件夹…"), false,
                                    [this]()
                                    {
                                        openFolderDialog();
                                    })); // 文件夹
    content->addWidget(xuMakeButton(content->parentWidget(), QStringLiteral("从剪贴板粘贴"), false,
                                    [this]()
                                    {
                                        pasteFromClipboard();
                                    })); // 粘贴
    QLabel* hint = new QLabel(QStringLiteral("支持 JPG/PNG/BMP/GIF/ICO/TGA/TIFF，\n"
                                  "以及 ARW/NEF/DNG/CR2 等 RAW（优先完整解码，失败时提取内嵌预览）。\n"
                                  "也可以直接把文件或文件夹拖进窗口。"),
                              content->parentWidget()); // 提示
    hint->setWordWrap(true); // 换行
    hint->setObjectName(QStringLiteral("hintLabel")); // 样式
    content->addWidget(hint); // 加入
    QVBoxLayout* recent = addSection(layout, QStringLiteral("最近打开")); // 最近
    QListWidget* recentList = new QListWidget(recent->parentWidget()); // 列表
    recentList->addItems(xuRecentFiles()); // 填充
    recentList->setMaximumHeight(180); // 高度
    recent->addWidget(recentList); // 加入
    connect(recentList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item)
    {
        // 双击
        if (item)
            openPath(item->text()); // 打开
    });
    QPushButton* clearRecent = xuMakeButton(recent->parentWidget(), QStringLiteral("清空最近记录"), false,
                                            [this, recentList]()
                                            {
                                                xuClearRecentFiles(); // 清空设置
                                                recentList->clear(); // 清空界面
                                            });
    recent->addWidget(clearRecent); // 加入
    layout->addStretch(1); // 底部弹簧
}

// ------------------------------- 快速页 -------------------------------------

// 快速页
void XuMainWindow::buildQuickPanel(QVBoxLayout* layout) // 快速
{
    QVBoxLayout* tone = addSection(layout, QStringLiteral("影调")); // 影调
    addSlider(tone, QStringLiteral("曝光 (EV)"), -5.0, 5.0, m_params.exposure, 0.05, 2, [this](double v)
    {
        m_params.exposure = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("对比度"), -100, 100, m_params.contrast, 1, 0, [this](double v)
    {
        m_params.contrast = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("高光"), -100, 100, m_params.highlights, 1, 0, [this](double v)
    {
        m_params.highlights = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("阴影"), -100, 100, m_params.shadows, 1, 0, [this](double v)
    {
        m_params.shadows = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("白色色阶"), -100, 100, m_params.whites, 1, 0, [this](double v)
    {
        m_params.whites = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("黑色色阶"), -100, 100, m_params.blacks, 1, 0, [this](double v)
    {
        m_params.blacks = v;
        markChanged();
    });
    QVBoxLayout* color = addSection(layout, QStringLiteral("色彩")); // 色彩
    addSlider(color, QStringLiteral("饱和度"), -100, 100, m_params.saturation, 1, 0, [this](double v)
    {
        m_params.saturation = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("自然饱和度"), -100, 100, m_params.vibrance, 1, 0, [this](double v)
    {
        m_params.vibrance = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("色温 (K)"), 2000, 12000, m_params.temperature, 10, 0, [this](double v)
    {
        m_params.temperature = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("色调"), -100, 100, m_params.tint, 1, 0, [this](double v)
    {
        m_params.tint = v;
        markChanged();
    });
    QVBoxLayout* detail = addSection(layout, QStringLiteral("细节")); // 细节
    addSlider(detail, QStringLiteral("清晰度"), -100, 100, m_params.clarity, 1, 0, [this](double v)
    {
        m_params.clarity = v;
        markChanged();
    });
    addSlider(detail, QStringLiteral("去雾"), -100, 100, m_params.dehaze, 1, 0, [this](double v)
    {
        m_params.dehaze = v;
        markChanged();
    });
    addSlider(detail, QStringLiteral("锐化"), 0, 200, m_params.sharpenAmount, 1, 0, [this](double v)
    {
        m_params.sharpenAmount = v;
        markChanged();
    });
    QVBoxLayout* actions = addSection(layout, QStringLiteral("一键动作")); // 动作
    actions->addWidget(xuMakeButton(actions->parentWidget(), QStringLiteral("自动曝光"), false,
                                    [this]()
                                    {
                                        autoExposure();
                                    }));
    actions->addWidget(xuMakeButton(actions->parentWidget(), QStringLiteral("自动白平衡"), false,
                                    [this]()
                                    {
                                        autoWhiteBalance();
                                    }));
    actions->addWidget(xuMakeButton(actions->parentWidget(), QStringLiteral("前后对比"), false,
                                    [this]()
                                    {
                                        toggleCompare();
                                    }));
    // 人脸定位做成开关：开→检测，关→清除人脸框
    QPushButton* faceButton = new QPushButton(QStringLiteral("人脸定位"), actions->parentWidget()); // 人脸开关
    faceButton->setCheckable(true); // 可开关
    faceButton->setChecked(m_params.faceDetectEnabled); // 当前状态
    faceButton->setCursor(Qt::PointingHandCursor); // 手型
    connect(faceButton, &QPushButton::clicked, this, [this, faceButton]()
    {
        if (faceButton->isChecked()) // 打开
        {
            m_params.faceDetectEnabled = true; // 启用
            detectFaces(); // 立即检测
        }
        else // 关闭
        {
            m_params.faceDetectEnabled = false; // 关闭
            m_faces.clear(); // 清空人脸框
            if (m_viewer) m_viewer->setFaces(m_faces); // 更新视图
            updateInfo(); // 更新信息
            markChanged(); // 刷新
            showMessage(QStringLiteral("已关闭人脸定位")); // 提示
        }
        // 同步视觉页里的“启用肤色人脸定位”复选框
        QTimer::singleShot(0, this, [this]() { buildPanels(); });
    });
    actions->addWidget(faceButton);
    actions->addWidget(xuMakeButton(actions->parentWidget(), QStringLiteral("重置全部调整"), false,
                                    [this]()
                                    {
                                        resetAll();
                                    }));
    QVBoxLayout* preset = addSection(layout, QStringLiteral("快速风格")); // 快速风格
    QComboBox* presetCombo = new QComboBox(preset->parentWidget()); // 下拉
    presetCombo->addItem(QStringLiteral("选择风格…")); // 占位
    presetCombo->addItems(xuPresetNames()); // 预设
    preset->addWidget(presetCombo); // 加入
    connect(presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, presetCombo](int index)
    {
        // 选择
        if (index > 0) // 有效
        {
            applyPresetByName(presetCombo->currentText()); // 应用
            presetCombo->setCurrentIndex(0); // 回占位
        }
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 胶片页 -------------------------------------

// 胶片页
void XuMainWindow::buildFilmPanel(QVBoxLayout* layout) // 胶片
{
    QStringList filmNames, filmIds; // 名称与 id
    for (const XuFilmProfile& p : xuFilmProfiles()) // 遍历
    {
        filmNames << p.nameZh; // 名称
        filmIds << p.id; // id
    }
    int filmIndex = filmIds.indexOf(m_params.filmStock); // 当前
    if (filmIndex < 0)
        filmIndex = 0; // 默认
    QStringList printNames, printIds; // 相纸
    for (const XuPrintProfile& p : xuPrintProfiles()) // 遍历
    {
        printNames << p.nameZh; // 名称
        printIds << p.id; // id
    }
    int printIndex = printIds.indexOf(m_params.printStock); // 当前
    if (printIndex < 0)
        printIndex = 0; // 默认
    QVBoxLayout* film = addSection(layout, QStringLiteral("胶片与相纸")); // 分组
    film->addWidget(xuMakeComboRow(film->parentWidget(), QStringLiteral("胶片"), filmNames, filmIndex,
                                   [this, filmIds](int index)
                                   {
                                       m_params.filmStock = filmIds.value(index, QStringLiteral("none")); // 设置
                                       markChanged(); // 刷新
                                   }));
    addSlider(film, QStringLiteral("胶片强度"), 0, 100, m_params.filmStrength * 100.0, 1, 0, [this](double v)
    {
        m_params.filmStrength = v / 100.0;
        markChanged();
    });
    addSlider(film, QStringLiteral("胶片曝光 (EV)"), -4, 4, m_params.filmExposure, 0.05, 2, [this](double v)
    {
        m_params.filmExposure = v;
        markChanged();
    });
    film->addWidget(xuMakeSwitchRow(film->parentWidget(), QStringLiteral("自动测光"), m_params.autoExposure, [this](bool on)
    {
        m_params.autoExposure = on;
        markChanged();
    }));
    film->addWidget(xuMakeComboRow(film->parentWidget(), QStringLiteral("相纸"), printNames, printIndex,
                                   [this, printIds](int index)
                                   {
                                       m_params.printStock = printIds.value(index, QStringLiteral("none")); // 设置
                                       markChanged(); // 刷新
                                   }));
    addSlider(film, QStringLiteral("放大曝光 (档)"), -2, 2, m_params.printExposure, 0.02, 2, [this](double v)
    {
        m_params.printExposure = v;
        markChanged();
    });
    addSlider(film, QStringLiteral("黄滤镜偏移"), -100, 100, m_params.printY, 1, 0, [this](double v)
    {
        m_params.printY = v;
        markChanged();
    });
    addSlider(film, QStringLiteral("洋红滤镜偏移"), -100, 100, m_params.printM, 1, 0, [this](double v)
    {
        m_params.printM = v;
        markChanged();
    });
    addSlider(film, QStringLiteral("预闪"), 0, 100, m_params.preflash, 1, 0, [this](double v)
    {
        m_params.preflash = v;
        markChanged();
    });
    QVBoxLayout* grain = addSection(layout, QStringLiteral("颗粒")); // 颗粒
    grain->addWidget(xuMakeSwitchRow(grain->parentWidget(), QStringLiteral("启用颗粒"), m_params.grainEnabled,
                                     [this](bool on)
                                     {
                                         m_params.grainEnabled = on;
                                         markChanged();
                                     }));
    addSlider(grain, QStringLiteral("颗粒强度"), 0, 100, m_params.grainAmount, 1, 0, [this](double v)
    {
        m_params.grainAmount = v;
        markChanged();
    });
    addSlider(grain, QStringLiteral("颗粒大小"), 0.5, 4.0, m_params.grainSize, 0.1, 1, [this](double v)
    {
        m_params.grainSize = v;
        markChanged();
    });
    addSlider(grain, QStringLiteral("粗糙度"), 0, 100, m_params.grainRoughness, 1, 0, [this](double v)
    {
        m_params.grainRoughness = v;
        markChanged();
    });
    addSlider(grain, QStringLiteral("彩色颗粒"), 0, 100, m_params.grainColor, 1, 0, [this](double v)
    {
        m_params.grainColor = v;
        markChanged();
    });
    QVBoxLayout* halation = addSection(layout, QStringLiteral("光晕 Halation")); // 光晕
    halation->addWidget(xuMakeSwitchRow(halation->parentWidget(), QStringLiteral("启用光晕"), m_params.halationEnabled,
                                        [this](bool on)
                                        {
                                            m_params.halationEnabled = on;
                                            markChanged();
                                        }));
    addSlider(halation, QStringLiteral("光晕强度"), 0, 100, m_params.halationAmount, 1, 0, [this](double v)
    {
        m_params.halationAmount = v;
        markChanged();
    });
    addSlider(halation, QStringLiteral("扩散范围"), 0.2, 3.0, m_params.halationScale, 0.05, 2, [this](double v)
    {
        m_params.halationScale = v;
        markChanged();
    });
    addSlider(halation, QStringLiteral("高光保护 (EV)"), 0, 10, m_params.halationProtect, 0.1, 1, [this](double v)
    {
        m_params.halationProtect = v;
        markChanged();
    });
    QVBoxLayout* glare = addSection(layout, QStringLiteral("眩光 Glare")); // 眩光
    glare->addWidget(xuMakeSwitchRow(glare->parentWidget(), QStringLiteral("启用眩光"), m_params.glareEnabled,
                                     [this](bool on)
                                     {
                                         m_params.glareEnabled = on;
                                         markChanged();
                                     }));
    addSlider(glare, QStringLiteral("眩光强度"), 0, 100, m_params.glareAmount, 1, 0, [this](double v)
    {
        m_params.glareAmount = v;
        markChanged();
    });
    addSlider(glare, QStringLiteral("眩光阈值"), 0, 100, m_params.glareThreshold, 1, 0, [this](double v)
    {
        m_params.glareThreshold = v;
        markChanged();
    });
    QVBoxLayout* diffusion = addSection(layout, QStringLiteral("柔光镜")); // 柔光镜
    diffusion->addWidget(xuMakeSwitchRow(diffusion->parentWidget(), QStringLiteral("启用柔光镜"), m_params.diffusionEnabled,
                                         [this](bool on)
                                         {
                                             m_params.diffusionEnabled = on;
                                             markChanged();
                                         }));
    diffusion->addWidget(xuMakeComboRow(diffusion->parentWidget(), QStringLiteral("类型"),
                                        {
                                            QStringLiteral("黑柔 Black Mist"), QStringLiteral("白柔 White Mist"),
                                            QStringLiteral("珠光 Pearl")
                                        },
                                        m_params.diffusionType, [this](int index)
                                        {
                                            m_params.diffusionType = index;
                                            markChanged();
                                        }));
    addSlider(diffusion, QStringLiteral("强度"), 0, 100, m_params.diffusionStrength, 1, 0, [this](double v)
    {
        m_params.diffusionStrength = v;
        markChanged();
    });
    QVBoxLayout* mask = addSection(layout, QStringLiteral("对比遮罩与宽容度")); // 遮罩
    mask->addWidget(xuMakeSwitchRow(mask->parentWidget(), QStringLiteral("对比遮罩"), m_params.contrastMaskEnabled,
                                    [this](bool on)
                                    {
                                        m_params.contrastMaskEnabled = on;
                                        markChanged();
                                    }));
    addSlider(mask, QStringLiteral("高光扩展"), -100, 100, m_params.contrastMaskHighlights, 1, 0, [this](double v)
    {
        m_params.contrastMaskHighlights = v;
        markChanged();
    });
    addSlider(mask, QStringLiteral("阴影压缩"), -100, 100, m_params.contrastMaskShadows, 1, 0, [this](double v)
    {
        m_params.contrastMaskShadows = v;
        markChanged();
    });
    mask->addWidget(xuMakeSwitchRow(mask->parentWidget(), QStringLiteral("场景宽容度映射"), m_params.sceneLatitudeEnabled,
                                    [this](bool on)
                                    {
                                        m_params.sceneLatitudeEnabled = on;
                                        markChanged();
                                    }));
    addSlider(mask, QStringLiteral("高光容纳 (档)"), 0, 6, m_params.sceneHighRoom, 0.1, 1, [this](double v)
    {
        m_params.sceneHighRoom = v;
        markChanged();
    });
    addSlider(mask, QStringLiteral("阴影容纳 (档)"), 0, 6, m_params.sceneShadowRoom, 0.1, 1, [this](double v)
    {
        m_params.sceneShadowRoom = v;
        markChanged();
    });
    addSlider(mask, QStringLiteral("过渡柔和度"), 1, 4, m_params.sceneRolloff, 0.1, 1, [this](double v)
    {
        m_params.sceneRolloff = v;
        markChanged();
    });
    QVBoxLayout* lens = addSection(layout, QStringLiteral("镜头与暗角")); // 镜头
    addSlider(lens, QStringLiteral("镜头柔化"), 0, 20, m_params.lensBlur, 0.1, 1, [this](double v)
    {
        m_params.lensBlur = v;
        markChanged();
    });
    lens->addWidget(xuMakeSwitchRow(lens->parentWidget(), QStringLiteral("扩展动态范围 (EDR)"), m_params.edrEnabled,
                                    [this](bool on)
                                    {
                                        m_params.edrEnabled = on;
                                        markChanged();
                                    }));
    lens->addWidget(xuMakeSwitchRow(lens->parentWidget(), QStringLiteral("启用暗角"), m_params.vignetteEnabled,
                                    [this](bool on)
                                    {
                                        m_params.vignetteEnabled = on;
                                        markChanged();
                                    }));
    addSlider(lens, QStringLiteral("暗角强度"), -100, 100, m_params.vignetteAmount, 1, 0, [this](double v)
    {
        m_params.vignetteAmount = v;
        markChanged();
    });
    addSlider(lens, QStringLiteral("暗角中心"), 0, 100, m_params.vignetteMidpoint, 1, 0, [this](double v)
    {
        m_params.vignetteMidpoint = v;
        markChanged();
    });
    addSlider(lens, QStringLiteral("暗角羽化"), 1, 100, m_params.vignetteFeather, 1, 0, [this](double v)
    {
        m_params.vignetteFeather = v;
        markChanged();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 明暗页 -------------------------------------

// 明暗页
void XuMainWindow::buildTonePanel(QVBoxLayout* layout) // 明暗
{
    QVBoxLayout* basic = addSection(layout, QStringLiteral("基础明暗")); // 基础
    addSlider(basic, QStringLiteral("曝光 (EV)"), -5, 5, m_params.exposure, 0.05, 2, [this](double v)
    {
        m_params.exposure = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("亮度"), -100, 100, m_params.brightness, 1, 0, [this](double v)
    {
        m_params.brightness = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("对比度"), -100, 100, m_params.contrast, 1, 0, [this](double v)
    {
        m_params.contrast = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("高光"), -100, 100, m_params.highlights, 1, 0, [this](double v)
    {
        m_params.highlights = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("阴影"), -100, 100, m_params.shadows, 1, 0, [this](double v)
    {
        m_params.shadows = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("白色色阶"), -100, 100, m_params.whites, 1, 0, [this](double v)
    {
        m_params.whites = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("黑色色阶"), -100, 100, m_params.blacks, 1, 0, [this](double v)
    {
        m_params.blacks = v;
        markChanged();
    });
    QVBoxLayout* levels = addSection(layout, QStringLiteral("色阶与伽马")); // 色阶
    addSlider(levels, QStringLiteral("伽马"), 0.2, 3.0, m_params.gamma, 0.01, 2, [this](double v)
    {
        m_params.gamma = v;
        markChanged();
    });
    addSlider(levels, QStringLiteral("输入黑场"), 0, 0.5, m_params.blackPoint, 0.005, 3, [this](double v)
    {
        m_params.blackPoint = v;
        markChanged();
    });
    addSlider(levels, QStringLiteral("输入白场"), 0.5, 1.0, m_params.whitePoint, 0.005, 3, [this](double v)
    {
        m_params.whitePoint = v;
        markChanged();
    });
    QVBoxLayout* curve = addSection(layout, QStringLiteral("曲线")); // 曲线
    curve->addWidget(xuMakeSwitchRow(curve->parentWidget(), QStringLiteral("启用曲线"), m_params.curve.enabled,
                                     [this](bool on)
                                     {
                                         m_params.curve.enabled = on; // 设置
                                         if (m_curve)
                                             m_curve->setCurveSet(m_params.curve); // 同步编辑器
                                         markChanged(); // 刷新
                                     }));
    curve->addWidget(xuMakeButton(curve->parentWidget(), QStringLiteral("重置曲线"), false, [this]()
    {
        m_params.curve.reset(); // 重置
        m_params.curve.enabled = true; // 启用
        if (m_curve)
            m_curve->setCurveSet(m_params.curve); // 同步
        markChanged(); // 刷新
    }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 颜色页 -------------------------------------

// 颜色页
void XuMainWindow::buildColorPanel(QVBoxLayout* layout) // 颜色
{
    QVBoxLayout* wb = addSection(layout, QStringLiteral("白平衡")); // 白平衡
    wb->addWidget(xuMakeSwitchRow(wb->parentWidget(), QStringLiteral("启用白平衡"), m_params.wbEnabled, [this](bool on)
    {
        m_params.wbEnabled = on;
        markChanged();
    }));
    addSlider(wb, QStringLiteral("色温 (K)"), 2000, 12000, m_params.temperature, 10, 0, [this](double v)
    {
        m_params.temperature = v;
        markChanged();
    });
    addSlider(wb, QStringLiteral("色调"), -100, 100, m_params.tint, 1, 0, [this](double v)
    {
        m_params.tint = v;
        markChanged();
    });
    addSlider(wb, QStringLiteral("红微调"), -100, 100, m_params.wbShiftR, 1, 0, [this](double v)
    {
        m_params.wbShiftR = v;
        markChanged();
    });
    addSlider(wb, QStringLiteral("绿微调"), -100, 100, m_params.wbShiftG, 1, 0, [this](double v)
    {
        m_params.wbShiftG = v;
        markChanged();
    });
    addSlider(wb, QStringLiteral("蓝微调"), -100, 100, m_params.wbShiftB, 1, 0, [this](double v)
    {
        m_params.wbShiftB = v;
        markChanged();
    });
    wb->addWidget(xuMakeButton(wb->parentWidget(), QStringLiteral("自动白平衡（灰世界）"), false,
                               [this]()
                               {
                                   autoWhiteBalance();
                               }));
    QVBoxLayout* color = addSection(layout, QStringLiteral("整体色彩")); // 色彩
    addSlider(color, QStringLiteral("饱和度"), -100, 100, m_params.saturation, 1, 0, [this](double v)
    {
        m_params.saturation = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("自然饱和度"), -100, 100, m_params.vibrance, 1, 0, [this](double v)
    {
        m_params.vibrance = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("色相偏移"), -180, 180, m_params.hueShift, 1, 0, [this](double v)
    {
        m_params.hueShift = v;
        markChanged();
    });
    // 八色区 HSL
    static const char* bandNames[8] = {"红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"}; // 名称
    QVBoxLayout* hsl = addSection(layout, QStringLiteral("HSL 八色区")); // HSL
    for (int i = 0; i < XU_HSL_BANDS; ++i) // 逐色区
    {
        XuSectionBox* band = new XuSectionBox(QString::fromUtf8(bandNames[i]), hsl->parentWidget()); // 子分组
        band->setCollapsed(true); // 默认折叠
        hsl->addWidget(band); // 加入
        addSlider(band->contentLayout(), QStringLiteral("色相"), -100, 100, m_params.hsl[i].hue, 1, 0, [this, i](double v)
        {
            m_params.hsl[i].hue = v;
            markChanged();
        });
        addSlider(band->contentLayout(), QStringLiteral("饱和度"), -100, 100, m_params.hsl[i].saturation, 1, 0,
                  [this, i](double v)
                  {
                      m_params.hsl[i].saturation = v;
                      markChanged();
                  });
        addSlider(band->contentLayout(), QStringLiteral("明度"), -100, 100, m_params.hsl[i].luminance, 1, 0,
                  [this, i](double v)
                  {
                      m_params.hsl[i].luminance = v;
                      markChanged();
                  });
    }
    QVBoxLayout* balance = addSection(layout, QStringLiteral("三色调平衡")); // 平衡
    const char* channelNames[3] = {"红", "绿", "蓝"}; // 通道
    for (int i = 0; i < 3; ++i) // 阴影
        addSlider(balance, QStringLiteral("阴影 ") + QString::fromUtf8(channelNames[i]), -100, 100,
                  m_params.colorBalanceShadow[i], 1, 0, [this, i](double v)
                  {
                      m_params.colorBalanceShadow[i] = v;
                      markChanged();
                  });
    for (int i = 0; i < 3; ++i) // 中间调
        addSlider(balance, QStringLiteral("中间调 ") + QString::fromUtf8(channelNames[i]), -100, 100,
                  m_params.colorBalanceMid[i], 1, 0, [this, i](double v)
                  {
                      m_params.colorBalanceMid[i] = v;
                      markChanged();
                  });
    for (int i = 0; i < 3; ++i) // 高光
        addSlider(balance, QStringLiteral("高光 ") + QString::fromUtf8(channelNames[i]), -100, 100,
                  m_params.colorBalanceHigh[i], 1, 0, [this, i](double v)
                  {
                      m_params.colorBalanceHigh[i] = v;
                      markChanged();
                  });
    QVBoxLayout* split = addSection(layout, QStringLiteral("分离色调")); // 分离
    split->addWidget(xuMakeSwitchRow(split->parentWidget(), QStringLiteral("启用分离色调"), m_params.splitToneEnabled,
                                     [this](bool on)
                                     {
                                         m_params.splitToneEnabled = on;
                                         markChanged();
                                     }));
    addSlider(split, QStringLiteral("阴影色相"), 0, 360, m_params.splitShadowHue, 1, 0, [this](double v)
    {
        m_params.splitShadowHue = v;
        markChanged();
    });
    addSlider(split, QStringLiteral("阴影饱和度"), 0, 100, m_params.splitShadowSat, 1, 0, [this](double v)
    {
        m_params.splitShadowSat = v;
        markChanged();
    });
    addSlider(split, QStringLiteral("高光色相"), 0, 360, m_params.splitHighlightHue, 1, 0, [this](double v)
    {
        m_params.splitHighlightHue = v;
        markChanged();
    });
    addSlider(split, QStringLiteral("高光饱和度"), 0, 100, m_params.splitHighlightSat, 1, 0, [this](double v)
    {
        m_params.splitHighlightSat = v;
        markChanged();
    });
    addSlider(split, QStringLiteral("平衡"), -100, 100, m_params.splitBalance, 1, 0, [this](double v)
    {
        m_params.splitBalance = v;
        markChanged();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 细节页 -------------------------------------

// 细节页
void XuMainWindow::buildDetailPanel(QVBoxLayout* layout) // 细节
{
    QVBoxLayout* local = addSection(layout, QStringLiteral("局部对比")); // 局部
    addSlider(local, QStringLiteral("清晰度"), -100, 100, m_params.clarity, 1, 0, [this](double v)
    {
        m_params.clarity = v;
        markChanged();
    });
    addSlider(local, QStringLiteral("纹理"), -100, 100, m_params.texture, 1, 0, [this](double v)
    {
        m_params.texture = v;
        markChanged();
    });
    addSlider(local, QStringLiteral("去雾"), -100, 100, m_params.dehaze, 1, 0, [this](double v)
    {
        m_params.dehaze = v;
        markChanged();
    });
    QVBoxLayout* sharpen = addSection(layout, QStringLiteral("锐化")); // 锐化
    addSlider(sharpen, QStringLiteral("强度"), 0, 200, m_params.sharpenAmount, 1, 0, [this](double v)
    {
        m_params.sharpenAmount = v;
        markChanged();
    });
    addSlider(sharpen, QStringLiteral("半径"), 0.3, 10, m_params.sharpenRadius, 0.1, 1, [this](double v)
    {
        m_params.sharpenRadius = v;
        markChanged();
    });
    addSlider(sharpen, QStringLiteral("阈值"), 0, 100, m_params.sharpenThreshold, 1, 0, [this](double v)
    {
        m_params.sharpenThreshold = v;
        markChanged();
    });
    QVBoxLayout* noise = addSection(layout, QStringLiteral("降噪")); // 降噪
    addSlider(noise, QStringLiteral("亮度降噪"), 0, 100, m_params.denoiseLuma, 1, 0, [this](double v)
    {
        m_params.denoiseLuma = v;
        markChanged();
    });
    addSlider(noise, QStringLiteral("色彩降噪"), 0, 100, m_params.denoiseChroma, 1, 0, [this](double v)
    {
        m_params.denoiseChroma = v;
        markChanged();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 特效页 -------------------------------------

// 特效页
void XuMainWindow::buildEffectsPanel(QVBoxLayout* layout) // 特效
{
    static const char* effectNames[] = {
        "无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离",
        "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"
    }; // 名称
    QVBoxLayout* effect = addSection(layout, QStringLiteral("内置特效")); // 分组
    effect->addWidget(xuMakeComboRow(effect->parentWidget(), QStringLiteral("特效"), [&]()
                                     {
                                         QStringList names;
                                         for (int i = 0; i < XuEffectCount; ++i)
                                             names << QString::fromUtf8(
                                                 effectNames[i]);
                                         return names;
                                     }(), m_params.effectType, [this](int index)
                                     {
                                         m_params.effectType = index;
                                         markChanged();
                                     }));
    addSlider(effect, QStringLiteral("强度"), 0, 100, m_params.effectAmount, 1, 0, [this](double v)
    {
        m_params.effectAmount = v;
        markChanged();
    });
    addSlider(effect, QStringLiteral("半径"), 0.5, 60, m_params.effectRadius, 0.5, 1, [this](double v)
    {
        m_params.effectRadius = v;
        markChanged();
    });
    addSlider(effect, QStringLiteral("动感角度"), -180, 180, m_params.effectAngle, 1, 0, [this](double v)
    {
        m_params.effectAngle = v;
        markChanged();
    });
    addSlider(effect, QStringLiteral("像素块大小"), 2, 80, m_params.pixelSize, 1, 0, [this](double v)
    {
        m_params.pixelSize = v;
        markChanged();
    });
    addSlider(effect, QStringLiteral("色调分离级数"), 2, 32, m_params.posterizeLevels, 1, 0, [this](double v)
    {
        m_params.posterizeLevels = int(v);
        markChanged();
    });
    QVBoxLayout* threshold = addSection(layout, QStringLiteral("二值化与边缘")); // 阈值
    addSlider(threshold, QStringLiteral("阈值"), 0, 255, m_params.thresholdValue, 1, 0, [this](double v)
    {
        m_params.thresholdValue = int(v);
        markChanged();
    });
    threshold->addWidget(xuMakeSwitchRow(threshold->parentWidget(), QStringLiteral("自适应阈值"), m_params.thresholdAdaptive,
                                         [this](bool on)
                                         {
                                             if (on && !m_originalPreview.isNull()) // 打开时把实际阈值写回手调区域
                                             {
                                                 int used = m_params.thresholdValue;
                                                 XuImageOps::thresholdAdaptive(m_originalPreview, used);
                                                 m_params.thresholdValue = used;
                                             }
                                             m_params.thresholdAdaptive = on;
                                             markChanged();
                                             QTimer::singleShot(0, this, [this]() { buildPanels(); }); // 同步阈值滑块
                                         }));
    threshold->addWidget(xuMakeSwitchRow(threshold->parentWidget(), QStringLiteral("边缘叠加到彩图"), m_params.sobelOverlay,
                                         [this](bool on)
                                         {
                                             m_params.sobelOverlay = on;
                                             markChanged();
                                         }));
    QVBoxLayout* tone = addSection(layout, QStringLiteral("双色调与柔光")); // 双色
    tone->addWidget(xuMakeColorRow(tone->parentWidget(), QStringLiteral("暗部颜色"), m_params.duotoneShadow,
                                   [this](const QColor& c)
                                   {
                                       m_params.duotoneShadow = c;
                                       markChanged();
                                   }));
    tone->addWidget(xuMakeColorRow(tone->parentWidget(), QStringLiteral("亮部颜色"), m_params.duotoneHighlight,
                                   [this](const QColor& c)
                                   {
                                       m_params.duotoneHighlight = c;
                                       markChanged();
                                   }));
    addSlider(tone, QStringLiteral("柔光阈值"), 0, 100, m_params.softGlowThreshold, 1, 0, [this](double v)
    {
        m_params.softGlowThreshold = v;
        markChanged();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 几何页 -------------------------------------

// 几何页
void XuMainWindow::buildGeometryPanel(QVBoxLayout* layout) // 几何
{
    QVBoxLayout* rotate = addSection(layout, QStringLiteral("旋转与翻转")); // 旋转
    QHBoxLayout* rotateButtons = new QHBoxLayout(); // 按钮行
    rotateButtons->addWidget(xuMakeButton(rotate->parentWidget(), QStringLiteral("逆时针 90°"), false, [this]()
    {
        m_params.quarterTurns = (m_params.quarterTurns + 3) % 4;
        markChanged(); // 逆时针
    }));
    rotateButtons->addWidget(xuMakeButton(rotate->parentWidget(), QStringLiteral("顺时针 90°"), false, [this]()
    {
        m_params.quarterTurns = (m_params.quarterTurns + 1) % 4;
        markChanged(); // 顺时针
    }));
    rotateButtons->addWidget(xuMakeButton(rotate->parentWidget(), QStringLiteral("180°"), false, [this]()
    {
        m_params.quarterTurns = (m_params.quarterTurns + 2) % 4;
        markChanged(); // 180
    }));
    rotate->addLayout(rotateButtons); // 加入
    addSlider(rotate, QStringLiteral("校正角度"), -45, 45, m_params.straighten, 0.1, 1, [this](double v)
    {
        m_params.straighten = v;
        markChanged();
    });
    rotate->addWidget(xuMakeSwitchRow(rotate->parentWidget(), QStringLiteral("水平翻转"), m_params.flipH, [this](bool on)
    {
        m_params.flipH = on;
        markChanged();
    }));
    rotate->addWidget(xuMakeSwitchRow(rotate->parentWidget(), QStringLiteral("垂直翻转"), m_params.flipV, [this](bool on)
    {
        m_params.flipV = on;
        markChanged();
    }));
    QVBoxLayout* crop = addSection(layout, QStringLiteral("裁剪")); // 裁剪
    // 只更新取景遮罩，不重新渲染（预览显示未裁剪的完整画面，导出时才裁切）
    auto syncCropOverlay = [this]()
    {
        if (m_viewer)
            m_viewer->setCropOverlay(m_params.cropEnabled,
                                     QRectF(m_params.cropX, m_params.cropY, m_params.cropW, m_params.cropH));
    };
    crop->addWidget(xuMakeSwitchRow(crop->parentWidget(), QStringLiteral("启用裁剪"), m_params.cropEnabled,
                                    [this, syncCropOverlay](bool on)
                                    {
                                        m_params.cropEnabled = on; // 开关
                                        recordUndo(); // 历史
                                        syncCropOverlay(); // 更新取景框
                                    }));
    // 裁剪滑块：拖动边缘时保持对边不动，逻辑与 ACR 一致
    auto makeCropSlider = [&](const QString& label, double minimum, double maximum, double value,
                              const std::function<void(double)>& onChange)
    {
        XuSliderRow row = xuMakeSliderRow(crop->parentWidget(), label, minimum, maximum,
                                          value, 0.005, 3, onChange);
        crop->addWidget(row.widget);
        QObject::connect(row.slider, &QSlider::sliderReleased, this, [this]()
        {
            QTimer::singleShot(0, this, [this]() { buildPanels(); });
        });
        return row;
    };
    makeCropSlider(QStringLiteral("左边界"), 0.0, 1.0, m_params.cropX, [this, syncCropOverlay](double v)
    {
        const double right = m_params.cropX + m_params.cropW; // 固定右边界
        m_params.cropX = xuClamp(v, 0.0, std::max(0.0, right - 0.02));
        m_params.cropW = right - m_params.cropX;
        m_params.cropEnabled = true;
        recordUndo();
        syncCropOverlay();
    });
    makeCropSlider(QStringLiteral("上边界"), 0.0, 1.0, m_params.cropY, [this, syncCropOverlay](double v)
    {
        const double bottom = m_params.cropY + m_params.cropH; // 固定下边界
        m_params.cropY = xuClamp(v, 0.0, std::max(0.0, bottom - 0.02));
        m_params.cropH = bottom - m_params.cropY;
        m_params.cropEnabled = true;
        recordUndo();
        syncCropOverlay();
    });
    makeCropSlider(QStringLiteral("宽度"), 0.0, 1.0, m_params.cropW, [this, syncCropOverlay](double v)
    {
        m_params.cropW = xuClamp(v, 0.02, 1.0 - m_params.cropX);
        m_params.cropEnabled = true;
        recordUndo();
        syncCropOverlay();
    });
    makeCropSlider(QStringLiteral("高度"), 0.0, 1.0, m_params.cropH, [this, syncCropOverlay](double v)
    {
        m_params.cropH = xuClamp(v, 0.02, 1.0 - m_params.cropY);
        m_params.cropEnabled = true;
        recordUndo();
        syncCropOverlay();
    });
    // 常用比例
    QComboBox* aspectCombo = new QComboBox(crop->parentWidget()); // 比例
    aspectCombo->addItems({
        QStringLiteral("自由"), QStringLiteral("1:1 方形"), QStringLiteral("4:3"),
        QStringLiteral("3:2"), QStringLiteral("16:9"), QStringLiteral("5:4")
    }); // 选项
    static const double ratios[6] = {0.0, 1.0, 4.0 / 3.0, 3.0 / 2.0, 16.0 / 9.0, 5.0 / 4.0}; // 比例表
    int currentRatio = 0; // 当前比例项
    for (int i = 0; i < 6; ++i)
        if (std::fabs(m_cropRatio - ratios[i]) < 1e-3) currentRatio = i;
    aspectCombo->setCurrentIndex(currentRatio); // 恢复选择
    crop->addWidget(aspectCombo); // 加入
    if (m_viewer) m_viewer->setCropRatio(m_cropRatio); // 同步比例锁
    connect(aspectCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, aspectCombo, syncCropOverlay](int index)
            {
                const double ratio = ratios[index]; // 目标比例（0 = 自由）
                m_cropRatio = ratio; // 保存
                if (m_viewer) m_viewer->setCropRatio(ratio); // 同步
                if (index == 0) // 自由：保持现有框
                {
                    syncCropOverlay();
                    return;
                }
                // 以当前中心为基准，生成能放下的最大比例框
                double imageW = m_originalPreview.isNull() ? 1.0 : m_originalPreview.width();
                double imageH = m_originalPreview.isNull() ? 1.0 : m_originalPreview.height();
                const double k = ratio * imageH / std::max(1.0, imageW); // 归一化宽高比
                double w = 0.9, h = w / k; // 先按宽
                if (h > 0.9)
                {
                    h = 0.9;
                    w = h * k;
                }
                const double cx = m_params.cropX + m_params.cropW / 2.0; // 当前中心
                const double cy = m_params.cropY + m_params.cropH / 2.0;
                m_params.cropEnabled = true;
                m_params.cropW = xuClamp(w, 0.02, 1.0);
                m_params.cropH = xuClamp(h, 0.02, 1.0);
                m_params.cropX = xuClamp(cx - m_params.cropW / 2.0, 0.0, 1.0 - m_params.cropW);
                m_params.cropY = xuClamp(cy - m_params.cropH / 2.0, 0.0, 1.0 - m_params.cropH);
                recordUndo();
                syncCropOverlay();
                QTimer::singleShot(0, this, [this]() { buildPanels(); }); // 同步滑块
            });
    QVBoxLayout* resize = addSection(layout, QStringLiteral("输出尺寸")); // 尺寸
    resize->addWidget(xuMakeSwitchRow(resize->parentWidget(), QStringLiteral("启用输出缩放"), m_params.resizeEnabled,
                                      [this](bool on)
                                      {
                                          m_params.resizeEnabled = on;
                                          markChanged();
                                      }));
    resize->addWidget(xuMakeButton(resize->parentWidget(), QStringLiteral("设置输出尺寸…"), false, [this]()
    {
        int w = m_params.resizeWidth > 0
                    ? m_params.resizeWidth
                    : (m_originalPreview.isNull() ? 0 : m_originalPreview.width()); // 宽
        int h = m_params.resizeHeight > 0
                    ? m_params.resizeHeight
                    : (m_originalPreview.isNull() ? 0 : m_originalPreview.height()); // 高
        bool keep = m_params.resizeKeepAspect; // 比例
        QSize size = m_originalPreview.isNull() ? QSize(1, 1) : m_originalPreview.size(); // 源尺寸
        if (xuShowResizeDialog(this, size, w, h, keep)) // 对话框
        {
            m_params.resizeEnabled = true; // 启用
            m_params.resizeWidth = w; // 宽
            m_params.resizeHeight = h; // 高
            m_params.resizeKeepAspect = keep; // 比例
            markChanged(); // 刷新
        }
    }));
    resize->addWidget(xuMakeComboRow(resize->parentWidget(), QStringLiteral("输出色彩空间"),
                                     {
                                         QStringLiteral("sRGB"), QStringLiteral("AdobeRGB"), QStringLiteral("ProPhoto"),
                                         QStringLiteral("DisplayP3"), QStringLiteral("Rec2020")
                                     },
                                     0, [this](int index)
                                     {
                                         static const char* spaces[] = {
                                             "sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"
                                         }; // 空间
                                         m_params.colorSpace = QString::fromLatin1(spaces[index]); // 设置
                                         markChanged(); // 刷新
                                     }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 视觉页 -------------------------------------

// 视觉页
void XuMainWindow::buildCvPanel(QVBoxLayout* layout) // 视觉
{
    QVBoxLayout* cv = addSection(layout, QStringLiteral("计算机视觉工具")); // 分组
    cv->addWidget(xuMakeSwitchRow(cv->parentWidget(), QStringLiteral("启用视觉工具链"), m_params.cvEnabled, [this](bool on)
    {
        m_params.cvEnabled = on;
        markChanged();
    }));
    cv->addWidget(xuMakeSwitchRow(cv->parentWidget(), QStringLiteral("先灰度化"), m_params.cvUseGray, [this](bool on)
    {
        m_params.cvUseGray = on;
        markChanged();
    }));
    addSlider(cv, QStringLiteral("红权重"), 0, 10, m_params.grayWeightR, 1, 0, [this](double v)
    {
        m_params.grayWeightR = int(v);
        markChanged();
    });
    addSlider(cv, QStringLiteral("绿权重"), 0, 10, m_params.grayWeightG, 1, 0, [this](double v)
    {
        m_params.grayWeightG = int(v);
        markChanged();
    });
    addSlider(cv, QStringLiteral("蓝权重"), 0, 10, m_params.grayWeightB, 1, 0, [this](double v)
    {
        m_params.grayWeightB = int(v);
        markChanged();
    });
    addSlider(cv, QStringLiteral("均值滤波半径"), 0, 10, m_params.meanRadius, 1, 0, [this](double v)
    {
        m_params.meanRadius = int(v);
        markChanged();
    });
    addSlider(cv, QStringLiteral("伽马"), 0.2, 3.0, m_params.cvGamma, 0.01, 2, [this](double v)
    {
        m_params.cvGamma = v;
        markChanged();
    });
    cv->addWidget(xuMakeComboRow(cv->parentWidget(), QStringLiteral("函数变换"),
                                 {
                                     QStringLiteral("对数变换"), QStringLiteral("反色"), QStringLiteral("分段线性拉伸"),
                                     QStringLiteral("色调分离"), QStringLiteral("伪彩色")
                                 },
                                 m_params.cvToneFunction, [this](int index)
                                 {
                                     m_params.cvToneFunction = index;
                                     markChanged();
                                 }));
    addSlider(cv, QStringLiteral("函数参数"), 0, 100, m_params.cvToneParam, 1, 0, [this](double v)
    {
        m_params.cvToneParam = int(v);
        markChanged();
    });
    QVBoxLayout* face = addSection(layout, QStringLiteral("人脸")); // 人脸
    face->addWidget(xuMakeSwitchRow(face->parentWidget(), QStringLiteral("启用肤色人脸定位"), m_params.faceDetectEnabled,
                                    [this](bool on)
                                    {
                                        m_params.faceDetectEnabled = on; // 设置
                                        if (on)
                                            detectFaces(); // 立即检测
                                    }));
    face->addWidget(xuMakeSwitchRow(face->parentWidget(), QStringLiteral("人脸区域柔化提亮"), m_params.faceEnhance,
                                    [this](bool on)
                                    {
                                        m_params.faceEnhance = on; // 设置
                                        if (on && !m_params.cvEnabled) // 需要 CV
                                            m_params.cvEnabled = true; // 自动打开
                                        markChanged(); // 刷新
                                    }));
    face->addWidget(xuMakeButton(face->parentWidget(), QStringLiteral("立即检测人脸"), false, [this]()
    {
        detectFaces();
    }));
    face->addWidget(xuMakeButton(face->parentWidget(), QStringLiteral("清除人脸框"), false, [this]()
    {
        m_faces.clear(); // 清空
        if (m_viewer)
            m_viewer->setFaces(m_faces); // 更新视图
        updateInfo(); // 更新信息
    }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 预设页 -------------------------------------

// 预设页
void XuMainWindow::buildPresetPanel(QVBoxLayout* layout) // 预设
{
    QVBoxLayout* preset = addSection(layout, QStringLiteral("风格预设")); // 分组
    QListWidget* list = new QListWidget(preset->parentWidget()); // 列表
    list->addItems(xuPresetNames()); // 填充
    preset->addWidget(list); // 加入
    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item)
    {
        if (item)
            applyPresetByName(item->text()); // 双击应用
    });
    preset->addWidget(xuMakeButton(preset->parentWidget(), QStringLiteral("应用选中预设"), true, [this, list]()
    {
        if (list->currentItem())
            applyPresetByName(list->currentItem()->text()); // 应用
    }));
    preset->addWidget(xuMakeButton(preset->parentWidget(), QStringLiteral("保存当前为预设…"), false, [this]()
    {
        saveCurrentPreset(); // 保存
    }));
    preset->addWidget(xuMakeButton(preset->parentWidget(), QStringLiteral("删除选中用户预设"), false, [this, list]()
    {
        if (!list->currentItem()) return; // 没有选中
        QString error; // 错误
        if (!xuDeletePreset(list->currentItem()->text(), &error)) // 删除
            QMessageBox::information(this, QStringLiteral("预设"), error); // 提示
        else // 成功
        {
            QTimer::singleShot(0, this, [this]() { buildPanels(); }); // 延迟重建
            showMessage(QStringLiteral("预设已删除")); // 提示
        }
    }));
    QVBoxLayout* clipboard = addSection(layout, QStringLiteral("设置剪贴板")); // 剪贴板
    clipboard->addWidget(xuMakeButton(clipboard->parentWidget(), QStringLiteral("复制当前设置"), false,
                                      [this]()
                                      {
                                          copySettings();
                                      }));
    clipboard->addWidget(xuMakeButton(clipboard->parentWidget(), QStringLiteral("粘贴设置"), false,
                                      [this]()
                                      {
                                          pasteSettings();
                                      }));
    QVBoxLayout* files = addSection(layout, QStringLiteral("预设文件")); // 文件
    files->addWidget(xuMakeButton(files->parentWidget(), QStringLiteral("从文件导入预设…"), false, [this]()
    {
        const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("导入预设"), QString(),
                                                          QStringLiteral("预设 (*.json);;所有文件 (*.*)")); // 选择
        if (file.isEmpty())
            return; // 取消
        QString name, error; // 名称/错误
        XuParams params; // 参数
        if (!xuImportPresetFile(file, name, params, &error)) // 导入
        {
            QMessageBox::warning(this, QStringLiteral("导入预设"), error); // 失败
            return; // 返回
        }
        applyParams(params); // 应用
        QString saveError; // 保存错误
        xuSavePreset(name, params, &saveError); // 自动保存到用户预设
        QTimer::singleShot(0, this, [this]()
        {
            buildPanels();
        }); // 延迟重建
        showMessage(QStringLiteral("已导入预设：") + name); // 提示
    }));
    files->addWidget(xuMakeButton(files->parentWidget(), QStringLiteral("导出当前预设…"), false, [this]()
    {
        const QString file = QFileDialog::getSaveFileName(this, QStringLiteral("导出预设"),
                                                          QStringLiteral("my_preset.json"),
                                                          QStringLiteral("预设 (*.json)")); // 选择
        if (file.isEmpty())
            return; // 取消
        QString error; // 错误
        if (!xuExportPresetFile(QStringLiteral("导出的预设"), m_params, file, &error)) // 导出
            QMessageBox::warning(this, QStringLiteral("导出预设"), error); // 失败
        else // 成功
            showMessage(QStringLiteral("预设已导出")); // 提示
    }));
    layout->addStretch(1); // 弹簧
}

// 右侧面板
void XuMainWindow::buildRightPanel() // 右侧
{
    QVBoxLayout* layout = qobject_cast<QVBoxLayout*>(ui->curveHost->layout()); // 现有布局
    if (!layout) // 没有
    {
        layout = new QVBoxLayout(ui->curveHost); // 新建
        layout->setContentsMargins(0, 0, 0, 0); // 无边距
    }
    clearLayout(layout); // 清空
    QHBoxLayout* channels = new QHBoxLayout(); // 通道按钮行
    const QStringList channelNames = {
        QStringLiteral("RGB"), QStringLiteral("红"), QStringLiteral("绿"), QStringLiteral("蓝")
    }; // 名称
    QPushButton* buttons[4] = {nullptr, nullptr, nullptr, nullptr}; // 按钮数组
    for (int i = 0; i < 4; ++i) // 创建
    {
        buttons[i] = new QPushButton(channelNames[i], ui->curveHost); // 按钮
        buttons[i]->setCheckable(true); // 可选中
        buttons[i]->setChecked(i == 0); // 默认 RGB
        channels->addWidget(buttons[i]); // 加入
    }
    // 必须等四个按钮全部创建完再绑定信号，否则按值捕获的数组里会有空指针
    for (int i = 0; i < 4; ++i) // 绑定
    {
        connect(buttons[i], &QPushButton::clicked, this, [this, i, buttons]()
        {
            // 点击
            for (int k = 0; k < 4; ++k)
                if (buttons[k]) buttons[k]->setChecked(k == i); // 单选（跳过空指针）
            if (m_curve) m_curve->setChannel(i); // 切通道
        });
    }
    layout->addLayout(channels); // 加入
    m_curve = new XuCurveEditor(ui->curveHost); // 曲线编辑器
    m_curve->setCurveSet(m_params.curve); // 初始曲线
    layout->addWidget(m_curve, 1); // 加入
    m_curve->onCurveChanged = [this]()
    {
        // 曲线变化
        m_params.curve = m_curve->curveSet(); // 同步
        m_params.curve.enabled = true; // 启用
        markChanged(); // 刷新
    };
    QPushButton* resetCurve = new QPushButton(QStringLiteral("重置当前水平/通道"), ui->curveHost); // 重置
    layout->addWidget(resetCurve); // 加入
    connect(resetCurve, &QPushButton::clicked, this, [this]()
    {
        // 点击
        m_params.curve.reset(); // 重置
        m_params.curve.enabled = true; // 启用
        m_curve->setCurveSet(m_params.curve); // 同步
        markChanged(); // 刷新
    });
}

// ------------------------------- 文件操作 -----------------------------------

// 计算“打开图片”的起始目录（Android 不再落在应用私有沙盒）
static QString xuOpenStartDirectory() // 起始目录
{
    QString start = xuSettingString(XuKeys::LastDir, QString()); // 上次目录
#ifdef Q_OS_ANDROID // Android：公共存储才算有效
    const bool publicPath = start.startsWith(QStringLiteral("/storage")) // 新式公共存储
        || start.startsWith(QStringLiteral("/sdcard")); // 旧式公共存储
    if (start.isEmpty() || !publicPath || !QDir(start).exists()) // 无效或仍在应用私有目录
        start = xuDefaultPictureDirectory(); // 改用相册目录
#else // 桌面
    if (start.isEmpty() || !QDir(start).exists()) // 无效
        start = xuDefaultPictureDirectory(); // 改用系统图片目录
#endif // 结束平台判断
    return start; // 返回
}

// 打开文件对话框
void XuMainWindow::openFileDialog() // 打开
{
    const QString start = xuOpenStartDirectory(); // 起始目录
    const QStringList files = QFileDialog::getOpenFileNames(this, QStringLiteral("打开图片"), start, xuOpenFileFilter());
    // 选择
    if (files.isEmpty()) // 取消
        return; // 返回
    xuSetSetting(XuKeys::LastDir, QFileInfo(files.first()).absolutePath()); // 记住目录
    appendFiles(files); // 追加
    openPath(files.first()); // 打开第一张
}

// 打开文件夹
void XuMainWindow::openFolderDialog() // 文件夹
{
    const QString start = xuOpenStartDirectory(); // 起始
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("打开文件夹"), start); // 选择
    if (dir.isEmpty()) // 取消
        return; // 返回
    xuSetSetting(XuKeys::LastDir, dir); // 记住
    const QDir directory(dir); // 目录
    const QStringList filters = {
        QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
        QStringLiteral("*.bmp"), QStringLiteral("*.gif"), QStringLiteral("*.ico"),
        QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
        QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
        QStringLiteral("*.cr2"), QStringLiteral("*.cr3"), QStringLiteral("*.raf"),
        QStringLiteral("*.orf"), QStringLiteral("*.rw2"), QStringLiteral("*.pef")
    }; // 过滤
    QStringList files; // 结果
    for (const QFileInfo& info : directory.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
        files << info.absoluteFilePath(); // 加入
    if (files.isEmpty()) // 没有图片
    {
        QMessageBox::information(this, QStringLiteral("打开文件夹"), QStringLiteral("该文件夹里没有支持的图片")); // 提示
        return; // 返回
    }
    appendFiles(files); // 追加
    openPath(files.first()); // 打开第一张
}

// 打开指定文件
void XuMainWindow::openPath(const QString& path, bool addToList) // 打开
{
    if (path.isEmpty()) // 空路径
        return; // 返回
    QString error; // 错误
    const QImage image = xuLoadImage(path, &error); // 读取
    if (image.isNull()) // 失败
    {
        QMessageBox::warning(this, QStringLiteral("无法打开图片"),
                             QStringLiteral("%1\n\n%2").arg(path, error)); // 提示
        return; // 返回
    }
    m_loading = true; // 载入中
    ++m_renderGeneration; // 作废旧渲染结果
    m_currentPath = path; // 当前路径
    m_exif = xuReadExif(path); // EXIF
    m_originalPreview = XuImageOps::fitPreview(image, m_previewEdge); // 原图预览
    m_engine.setSource(image); // 传给引擎
    // 换图时重置几何，保留调色参数
    m_params.quarterTurns = 0; // 旋转
    m_params.straighten = 0.0; // 校正
    m_params.flipH = false; // 翻转
    m_params.flipV = false; // 翻转
    m_params.cropEnabled = false; // 裁剪
    m_params.cropX = 0.0;
    m_params.cropY = 0.0;
    m_params.cropW = 1.0;
    m_params.cropH = 1.0; // 裁剪
    m_cropRatio = 0.0; // 自由比例
    m_params.resizeEnabled = false; // 缩放
    // 自动测光
    if (xuSettingBool(XuKeys::AutoExposure, false)) // 设置开启
        m_params.exposure = XuImageOps::estimateAutoExposureEv(m_originalPreview); // 自动曝光
    // 文件名列表
    if (addToList && !m_files.contains(path)) // 需要加入
    {
        m_files.append(path); // 追加
        m_currentIndex = m_files.size() - 1; // 索引
    }
    else // 已在列表
    {
        m_currentIndex = m_files.indexOf(path); // 查索引
        if (m_currentIndex < 0) // 不在
        {
            m_files.append(path); // 追加
            m_currentIndex = m_files.size() - 1; // 索引
        }
    }
    refreshFilmstrip(); // 刷新胶片条
    xuAddRecentFile(path); // 记录最近
    m_viewer->setOriginal(m_originalPreview); // 对比原图
    m_viewer->setImage(QImage()); // 先清空
    m_viewer->fitToWindow(); // 适应
    m_faces.clear(); // 清人脸
    m_viewer->setFaces(m_faces); // 更新
    if (m_params.faceDetectEnabled) // 需要人脸
        detectFaces(); // 检测
    m_historyAnchor = m_params; // 历史锚点
    m_undoStack.clear(); // 清撤销
    m_redoStack.clear(); // 清重做
    updateInfo(); // 信息
    updateTitle(); // 标题
    m_loading = false; // 结束载入
    scheduleRender(true); // 立即渲染
}

// 打开列表中的图片
void XuMainWindow::openIndex(int index) // 打开索引
{
    if (index < 0 || index >= m_files.size()) // 越界
        return; // 返回
    openPath(m_files[index], false); // 打开
}

// 追加文件
void XuMainWindow::appendFiles(const QStringList& files) // 追加
{
    for (const QString& file : files) // 遍历
    {
        if (QFileInfo(file).isDir()) // 目录
        {
            const QDir dir(file); // 目录
            const QStringList filters = {
                QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
                QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
                QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
                QStringLiteral("*.cr2"), QStringLiteral("*.raf"), QStringLiteral("*.orf")
            }; // 过滤
            for (const QFileInfo& info : dir.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
                if (!m_files.contains(info.absoluteFilePath()))
                    m_files.append(info.absoluteFilePath()); // 追加
        }
        else if (isSupportedImage(file) && !m_files.contains(file)) // 支持的文件
            m_files.append(file); // 追加
    }
    refreshFilmstrip(); // 刷新
}

// 刷新胶片条
void XuMainWindow::refreshFilmstrip() // 刷新
{
    if (!m_filmstrip) // 没有控件
        return; // 返回
    const bool wasLoading = m_loading; // 记录状态
    m_loading = true; // 阻止回调
    m_filmstrip->setThumbnails(m_files); // 重建
    m_filmstrip->setCurrentIndexSafe(m_currentIndex); // 选中
    m_loading = wasLoading; // 恢复
}

// 从剪贴板粘贴
void XuMainWindow::pasteFromClipboard() // 粘贴
{
    const QImage image = QApplication::clipboard()->image(); // 读图
    if (image.isNull()) // 没有图片
    {
        QMessageBox::information(this, QStringLiteral("粘贴"), QStringLiteral("剪贴板里没有图片")); // 提示
        return; // 返回
    }
    m_loading = true; // 载入中
    m_currentPath.clear(); // 无路径
    m_exif = XuExifInfo(); // 无 EXIF
    m_originalPreview = XuImageOps::fitPreview(image, m_previewEdge); // 预览
    m_engine.setSource(image); // 源图
    m_params.cropEnabled = false; // 重置裁剪
    m_params.cropX = 0.0;
    m_params.cropY = 0.0;
    m_params.cropW = 1.0;
    m_params.cropH = 1.0;
    m_cropRatio = 0.0; // 自由比例
    m_faces.clear(); // 清人脸
    m_viewer->setFaces(m_faces); // 更新
    m_viewer->setOriginal(m_originalPreview); // 对比图
    m_viewer->fitToWindow(); // 适应
    m_historyAnchor = m_params; // 锚点
    m_undoStack.clear(); // 清撤销
    m_redoStack.clear(); // 清重做
    m_loading = false; // 完成
    updateInfo(); // 信息
    updateTitle(); // 标题
    scheduleRender(true); // 渲染
}

// ------------------------------- 渲染 ---------------------------------------

// 安排渲染
void XuMainWindow::scheduleRender(bool immediate) // 安排
{
    if (m_engine.source().isNull()) // 没有源图
        return; // 返回
    if (immediate) // 立即
        startRenderNow(); // 直接
    else // 防抖
        m_renderTimer.start(70); // 70ms
}

// 开始渲染
void XuMainWindow::startRenderNow() // 立即渲染
{
    if (m_engine.source().isNull()) // 没有图
        return; // 返回
    if (m_rendering) // 正在渲染
    {
        m_pendingRender = true; // 标记
        return; // 返回
    }
    m_rendering = true; // 标记
    m_activeGeneration = ++m_renderGeneration; // 代次
    XuParams params = m_params; // 复制参数
    // ACR 风格：裁剪时预览显示完整画面，裁剪框只作为取景遮罩，导出时才真正裁切
    params.cropEnabled = false;
    // 关键修复：预览长边必须在每次渲染中保持完全一致。
    // 旧实现会在按住鼠标拖动滑块时把预览长边减半，松开后再恢复；
    // 图片一旦处于放大（非适应窗口）状态，显示尺寸 = 图像像素 × 缩放比例，
    // 因此半尺寸预览会瞬间缩小一半，松开后又跳回原尺寸，造成“调色时大小反复跳”。
    // 这里始终使用固定长边，只让渲染耗时略有增加，彻底消除尺寸抖动。
    const int edge = m_previewEdge; // 固定预览尺寸
    setProperty("xuDraftFrame", false); // 不再区分草稿帧，直方图每次都刷新
    m_renderWatcher.setFuture(QtConcurrent::run([this, params, edge]() -> XuRenderResult
    {
        // 后台渲染
        try // 异常保护
        {
            return m_engine.render(params, true, edge); // 渲染
        }
        catch (const std::exception& e) // 标准异常
        {
            XuRenderResult result; // 结果
            result.note = QString::fromUtf8(e.what()); // 错误信息
            return result; // 返回
        }
        catch (...) // 其它异常
        {
            XuRenderResult result; // 结果
            result.note = QStringLiteral("渲染时发生未知错误"); // 信息
            return result; // 返回
        }
    }));
}

// 显示渲染结果
void XuMainWindow::displayResult(const XuRenderResult& result) // 显示
{
    if (result.image.isNull()) // 渲染失败
    {
        if (!result.note.isEmpty()) // 有信息
            showMessage(result.note, true); // 提示
        return; // 返回
    }
    m_viewer->setImage(result.image); // 显示
    m_viewer->setOriginal(m_originalPreview); // 对比图
    m_viewer->setSplitEnabled(m_compare); // 分屏
    m_viewer->setCropOverlay(m_params.cropEnabled,
                             QRectF(m_params.cropX, m_params.cropY, m_params.cropW, m_params.cropH)); // 裁剪
    m_viewer->setFaces(m_faces); // 人脸
    if (!property("xuDraftFrame").toBool()) // 草稿帧不算直方图
        updateHistogram(result.image); // 直方图
    ui->statusRender->setText(QStringLiteral("%1 ms").arg(result.elapsedMs, 0, 'f', 1)); // 耗时
    if (m_curve)
        m_curve->setCurveSet(m_params.curve); // 同步曲线
}

// 更新直方图
void XuMainWindow::updateHistogram(const QImage& image) // 直方图
{
    if (!m_histogram || image.isNull()) // 无效
        return; // 返回
    m_histogram->setData(XuImageOps::histogram(image)); // 计算并设置
}

// ------------------------------- 历史 ---------------------------------------

// 记录撤销点（带 500ms 合并，避免拖动滑块产生上百条历史）
void XuMainWindow::recordUndo() // 记录
{
    if (!m_undoTimer.isValid() || m_undoTimer.elapsed() > 500) // 新的一次操作
    {
        m_undoStack.append(m_historyAnchor); // 压入改动前状态
        while (m_undoStack.size() > m_maxUndo) // 限制
            m_undoStack.removeFirst(); // 删除最旧
        m_redoStack.clear(); // 清重做
    }
    m_undoTimer.restart(); // 重置计时
    m_historyAnchor = m_params; // 更新锚点
}

// 参数变化入口
void XuMainWindow::markChanged(const char*) // 变化
{
    recordUndo(); // 历史
    scheduleRender(); // 渲染
    updateInfo(); // 信息（胶片名等）
}

// 撤销
void XuMainWindow::undo() // 撤销
{
    if (m_undoStack.isEmpty()) // 没有历史
        return; // 返回
    m_redoStack.append(m_params); // 当前存入重做
    m_params = m_undoStack.takeLast(); // 取上一个
    m_historyAnchor = m_params; // 锚点
    m_undoTimer.restart(); // 计时
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    }); // 下一轮事件循环重建，避免删除正在发信号的控件
    scheduleRender(true); // 渲染
    showMessage(QStringLiteral("已撤销")); // 提示
}

// 重做
void XuMainWindow::redo() // 重做
{
    if (m_redoStack.isEmpty()) // 没有
        return; // 返回
    m_undoStack.append(m_params); // 当前存入撤销
    m_params = m_redoStack.takeLast(); // 取重做
    m_historyAnchor = m_params; // 锚点
    m_undoTimer.restart(); // 计时
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    }); // 延迟重建
    scheduleRender(true); // 渲染
    showMessage(QStringLiteral("已重做")); // 提示
}

// 应用一组参数
void XuMainWindow::applyParams(const XuParams& params, bool remember) // 应用
{
    if (remember) // 记录
    {
        m_undoStack.append(m_historyAnchor); // 旧状态
        while (m_undoStack.size() > m_maxUndo)
            m_undoStack.removeFirst(); // 限制
        m_redoStack.clear(); // 清重做
    }
    m_params = params; // 设置
    m_historyAnchor = m_params; // 锚点
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    }); // 延迟重建，避免在回调中删除自身
    scheduleRender(true); // 渲染
    updateInfo(); // 信息
}

// 重置
void XuMainWindow::resetAll() // 重置
{
    applyParams(XuParams()); // 默认参数
    m_faces.clear(); // 清人脸
    if (m_viewer)
        m_viewer->setFaces(m_faces); // 更新
    showMessage(QStringLiteral("已重置全部调整")); // 提示
}

// ------------------------------- 导出 ---------------------------------------

// 导出对话框
void XuMainWindow::quickExport() // 导出
{
    if (m_engine.source().isNull()) // 没有图
    {
        QMessageBox::information(this, QStringLiteral("导出"), QStringLiteral("请先打开一张图片")); // 提示
        return; // 返回
    }
    XuExportOptions options; // 选项
    options.format = xuSettingString(XuKeys::ExportFormat, QStringLiteral("jpg")); // 格式
    options.quality = xuSettingInt(XuKeys::ExportQuality, 95); // 质量
    options.directory = xuSettingString(XuKeys::ExportDir,
                                        QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport")); // 目录
    options.pattern = xuSettingString(XuKeys::ExportPattern, QStringLiteral("%name%_%film%")); // 模板
    options.width = m_engine.source().width(); // 宽
    options.height = m_engine.source().height(); // 高
    if (!xuShowExportDialog(this, m_engine.source().size(), options)) // 对话框
        return; // 取消
    const XuFilmProfile* film = xuFindFilm(m_params.filmStock); // 胶片
    const XuPrintProfile* paper = xuFindPrint(m_params.printStock); // 相纸
    const QString path = xuBuildExportPath(options.directory, m_currentPath,
                                           options.pattern,
                                           film ? film->nameEn : QStringLiteral("digital"),
                                           paper ? paper->nameEn : QStringLiteral("paper"),
                                           std::max(0, m_currentIndex), options.format); // 路径
    if (exportToFile(path, options.format, options.quality, options.includeWatermark,
                     options.resize ? options.width : 0, options.resize ? options.height : 0,
                     options.sixteenBit)) // 导出
    {
        if (options.exportLut) // 同时导出 LUT
        {
            QString lutError; // 错误
            const QString lutPath = QFileInfo(path).absolutePath() + QStringLiteral("/") + QFileInfo(path).
                completeBaseName() + QStringLiteral(".cube"); // LUT 路径
            if (xuExportCubeLut(m_params, lutPath, 33, &lutError)) // 导出
                showMessage(QStringLiteral("已导出：") + path + QStringLiteral(" 与 ") + QFileInfo(lutPath).fileName());
                // 提示
            else // 失败
                showMessage(QStringLiteral("图片已导出，但 LUT 失败：") + lutError, true); // 提示
        }
        else // 只导出图片
            showMessage(QStringLiteral("已导出：") + path); // 提示
    }
}

// 保存
void XuMainWindow::saveImageDialog(bool saveAs) // 保存
{
    if (m_engine.source().isNull()) // 没有图
    {
        QMessageBox::information(this, QStringLiteral("保存"), QStringLiteral("请先打开一张图片")); // 提示
        return; // 返回
    }
    QString defaultPath; // 默认路径
    if (!m_currentPath.isEmpty() && !saveAs) // 当前路径
        defaultPath = QFileInfo(m_currentPath).absolutePath() + QStringLiteral("/_xu/") + QFileInfo(m_currentPath).
            completeBaseName() + QStringLiteral("_edit.jpg"); // 生成
    else // 另存
        defaultPath = xuSettingString(XuKeys::ExportDir, QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport"))
            + QStringLiteral("/") + (m_currentPath.isEmpty()
                                         ? QStringLiteral("untitled")
                                         : QFileInfo(m_currentPath).completeBaseName()) + QStringLiteral("_edit.jpg");
    // 生成
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("保存图片"), defaultPath, xuSaveFileFilter());
    // 选择
    if (path.isEmpty()) // 取消
        return; // 返回
    const QString format = QFileInfo(path).suffix().toLower(); // 格式
    if (exportToFile(path, format, m_params.exportQuality, true, 0, 0)) // 保存
        showMessage(QStringLiteral("已保存：") + path); // 提示
}

// 实际导出
bool XuMainWindow::exportToFile(const QString& path, const QString& format, int quality,
                                bool includeWatermark, int resizeW, int resizeH, bool sixteenBit)
{
    if (m_engine.source().isNull()) // 没图
        return false; // 失败
    QApplication::setOverrideCursor(Qt::WaitCursor); // 等待光标
    XuParams params = m_params; // 复制
    if (!includeWatermark) // 不加水印
        params.wmEnabled = false; // 关闭
    if (resizeW > 0 && resizeH > 0) // 缩放
    {
        params.resizeEnabled = true; // 开启
        params.resizeWidth = resizeW; // 宽
        params.resizeHeight = resizeH; // 高
        params.resizeKeepAspect = false; // 精确尺寸
    }
    QImage full; // 全尺寸图
    try // 异常保护
    {
        full = XuEngine::renderPipeline(m_engine.source(), params, false); // 渲染
    }
    catch (...) // 异常
    {
        QApplication::restoreOverrideCursor(); // 恢复光标
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("渲染时发生错误")); // 提示
        return false; // 失败
    }
    QString error; // 错误
    const bool ok = xuSaveImage(full, path, quality, &error, sixteenBit && format.startsWith(QStringLiteral("tif")),
                                m_params.exportKeepMetadata); // 保存
    if (ok && m_params.exportKeepMetadata
        && (format == QStringLiteral("jpg") || format == QStringLiteral("jpeg"))) // 需要保留拍摄信息
    {
        QString exifError; // EXIF 错误
        if (!xuEmbedExif(path, m_currentPath, &exifError)) // 复制 EXIF
            showMessage(QStringLiteral("EXIF 写入失败：") + exifError, true); // 提示
    }
    QApplication::restoreOverrideCursor(); // 恢复光标
    if (!ok) // 失败
        QMessageBox::warning(this, QStringLiteral("导出失败"), error); // 提示
    return ok; // 返回
}

// 批处理
void XuMainWindow::showBatchDialog() // 批处理
{
    xuShowBatchDialog(this, m_files, m_params); // 打开对话框
}

// ------------------------------- 主题与设置 ---------------------------------

// 应用主题
void XuMainWindow::applyTheme() // 主题
{
    const XuTheme& theme = xuThemeAt(m_themeIndex); // 取主题
    qApp->setStyleSheet(xuBuildStyleSheet(theme, m_glassOpacity)); // 全局样式
    QPalette palette = qApp->palette(); // 调色板
    palette.setColor(QPalette::WindowText, theme.text); // 窗口文字
    palette.setColor(QPalette::Text, theme.text); // 文本
    palette.setColor(QPalette::ButtonText, theme.text); // 按钮文字
    palette.setColor(QPalette::Base, theme.input); // 输入背景
#ifdef Q_OS_ANDROID // Android 主窗口必须不透明，否则上一页会透出来
    QColor androidWindow = theme.dialog; // 使用主题对话框底色
    androidWindow.setAlpha(255); // 完全不透明
    palette.setColor(QPalette::Window, androidWindow); // 不透明窗口
#else // 桌面端继续透明，让 DWM 模糊可见
    palette.setColor(QPalette::Window, Qt::transparent); // 窗口透明
#endif // 结束平台判断
    palette.setColor(QPalette::Highlight, theme.accent); // 高亮
    palette.setColor(QPalette::HighlightedText, Qt::white); // 高亮文字
    palette.setColor(QPalette::ToolTipBase, theme.menu); // 提示底色
    palette.setColor(QPalette::ToolTipText, theme.text); // 提示文字
    palette.setColor(QPalette::Disabled, QPalette::WindowText, theme.subText); // 禁用文字
    palette.setColor(QPalette::Disabled, QPalette::Text, theme.subText); // 禁用文本
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, theme.subText); // 禁用按钮
    qApp->setPalette(palette); // 应用
    // 参数卡片：与任务9的玻璃分组框一致的半透明底色 + 描边
    QColor card = theme.well; // 卡片底色
    card.setAlpha(xuClampInt(theme.well.alpha() * m_glassOpacity / 100, 22, 255)); // 跟随透明度
    for (QFrame* frame : findChildren<QFrame*>()) // 所有框架
        if (frame->objectName() == QStringLiteral("sectionBox")) // 参数卡片
            static_cast<XuSectionBox*>(frame)->setColors(card, theme.panelBorder, theme.titleText); // 套用主题
    // 主窗口
    XuGlass::applyBlur(this, theme.blurTint, m_blurEnabled, theme.dark); // 系统模糊
    XuGlass::applyRoundedCorners(this); // 圆角
    XuGlass::removeSystemBorder(this); // 去边框
    // 已经打开的对话框也立即换色，保持不透明，避免出现半透明残影
    for (QWidget* widget : qApp->topLevelWidgets()) // 所有顶层窗口
    {
        if (!widget || widget == this || !widget->isVisible()) // 跳过自身/未显示
            continue; // 下一个
        if (!qobject_cast<QDialog*>(widget) && !qobject_cast<QMainWindow*>(widget)) // 只处理窗口
            continue; // 下一个
        widget->setAttribute(Qt::WA_TranslucentBackground, false); // 关闭透明背景
        QPalette dialogPalette = widget->palette(); // 调色板
        QColor background = theme.dialog; // 对话框底色
        background.setAlpha(255); // 强制不透明
        dialogPalette.setColor(QPalette::Window, background); // 窗口底色
        widget->setPalette(dialogPalette); // 应用
        widget->update(); // 重绘
    }
    if (m_viewer)
        m_viewer->update(); // 重绘
    if (m_histogram)
        m_histogram->update(); // 重绘
    if (m_curve)
        m_curve->update(); // 重绘
}

// 应用界面整体缩放：字体、内边距由样式表按 xuUiScale() 生成，
// 这里额外调整标题栏/状态栏/图标等固定尺寸，并重新套用主题。
void XuMainWindow::applyUiScale() // 界面缩放
{
    const double scale = xuUiScale(); // 当前系数
    QFont font(xuUiFontFamily()); // 统一字体
#ifdef Q_OS_ANDROID // Android 触屏字号
    font.setPointSizeF(11.0 * scale); // 跟随整体缩放
#else // 桌面
    font.setPointSizeF(9.5 * scale); // 跟随整体缩放
#endif // 结束平台判断
    QApplication::setFont(font); // 应用到全局
    // 固定高度的栏位同步放大，避免字号变大后被裁切
    ui->titleBar->setMinimumHeight(int(std::lround(46.0 * scale))); // 标题栏最小
    ui->titleBar->setMaximumHeight(int(std::lround(46.0 * scale))); // 标题栏最大
    ui->bottomBar->setMinimumHeight(int(std::lround(34.0 * scale))); // 底栏最小
    ui->bottomBar->setMaximumHeight(int(std::lround(34.0 * scale))); // 底栏最大
    // 左上角图标同步放大
    const int logo = int(std::lround(32.0 * scale)); // 图标边长
    ui->logoLabel->setMinimumSize(logo, logo); // 最小
    ui->logoLabel->setMaximumSize(logo, logo); // 最大
    ui->logoLabel->setPixmap(QPixmap(QStringLiteral(":/icons/app.ico"))
        .scaled(logo, logo, Qt::KeepAspectRatio, Qt::SmoothTransformation)); // 重新缩放图标
    // 参数行右侧的数值框按比例加宽，避免 150% 时 “0.00” 被压成 “0 00”
    const int spinWidth = int(std::lround(76.0 * scale)); // 数值框宽度
    for (QDoubleSpinBox* spin : findChildren<QDoubleSpinBox*>()) // 所有双精度数值框
        if (spin) // 有效
            spin->setFixedWidth(spinWidth); // 同步宽度
    applyTheme(); // 重新生成样式表
    if (m_viewer)
        m_viewer->update(); // 查看器重绘
    if (m_histogram)
        m_histogram->update(); // 直方图重绘
    if (m_curve)
        m_curve->update(); // 曲线重绘
    ui->centralWidget->updateGeometry(); // 重新布局
}

// 应用预览与线程等设置
void XuMainWindow::applyPreviewSettings() // 设置
{
    m_themeIndex = xuClampInt(xuSettingInt(XuKeys::Theme, 0), 0, int(xuThemes().size()) - 1); // 主题
    m_blurEnabled = xuSettingBool(XuKeys::BlurEnabled, true); // 模糊
    m_glassOpacity = xuClampInt(xuSettingInt(XuKeys::GlassOpacity, 88), 15, 100); // 透明度
    m_previewEdge = xuClampInt(xuSettingInt(XuKeys::PreviewEdge, 1600), 600, 3600); // 预览
    m_maxUndo = xuClampInt(xuSettingInt(XuKeys::MaxUndo, 80), 10, 300); // 撤销
    const int threads = xuClampInt(xuSettingInt(XuKeys::Threads, xuHardwareThreads()), 1, xuHardwareThreads() * 2);
    // 线程
    QThreadPool::globalInstance()->setMaxThreadCount(threads); // 设置线程池
    ui->statusBackend->setText(QStringLiteral("SIMD · %1 线程").arg(threads)); // 状态栏
    applyTheme(); // 主题
    if (m_histogram)
        m_histogram->setShowClipping(xuSettingBool(XuKeys::ShowClipping, true)); // 剪切
    if (!m_originalPreview.isNull()) // 有图时
        scheduleRender(true); // 重新渲染
}

// ------------------------------- 工具 ---------------------------------------

// 更新信息
void XuMainWindow::updateInfo() // 信息
{
    QString info; // 内容
    if (m_engine.source().isNull()) // 没有图
    {
        info = QStringLiteral("等待载入照片…"); // 空状态
    }
    else // 有图
    {
        const QImage& image = m_engine.source(); // 源图
        info += QStringLiteral("<b>%1</b><br>").arg(QFileInfo(m_currentPath).fileName().isEmpty()
                                                        ? QStringLiteral("剪贴板图像")
                                                        : QFileInfo(m_currentPath).fileName()); // 文件名
        info += QStringLiteral("尺寸：%1 × %2<br>").arg(image.width()).arg(image.height()); // 尺寸
        info += QStringLiteral("胶片：%1　相纸：%2<br>").arg(filmNameOf(m_params.filmStock), paperNameOf(m_params.printStock));
        // 胶片
        if (!m_exif.isEmpty()) // EXIF
            info += QStringLiteral("拍摄：%1<br>").arg(m_exif.summary().toHtmlEscaped()); // 摘要
        if (m_params.faceDetectEnabled) // 人脸
            info += QStringLiteral("人脸：检测到 %1 个<br>").arg(m_faces.size()); // 数量
        info += QStringLiteral("输出：%1<br>").arg(m_params.colorSpace.toHtmlEscaped()); // 色彩空间
    }
    ui->infoLabel->setText(info); // 设置
}

// 更新标题
void XuMainWindow::updateTitle() // 标题
{
    const QString name = m_currentPath.isEmpty() ? QStringLiteral("未命名") : QFileInfo(m_currentPath).fileName(); // 名称
    setWindowTitle(name + QStringLiteral(" — 光影工坊 XuVision Studio")); // 标题
}

// 状态提示
void XuMainWindow::showMessage(const QString& message, bool error) // 提示
{
    ui->statusInfo->setText(message); // 状态栏
    ui->statusInfo->setStyleSheet(error ? QStringLiteral("color:#ff8080;") : QString()); // 错误色
    xuLog(message); // 日志
}

// 人脸检测
void XuMainWindow::detectFaces() // 人脸
{
    if (m_originalPreview.isNull()) // 没有图
    {
        showMessage(QStringLiteral("请先打开照片"), true); // 提示
        return; // 返回
    }
    XuFaceFinder finder; // 检测器
    const XuFaceResult result = finder.detect(m_originalPreview); // 检测
    m_faces = result.faces; // 结果
    if (m_viewer)
        m_viewer->setFaces(m_faces); // 显示
    updateInfo(); // 信息
    showMessage(QStringLiteral("人脸定位：%1 个").arg(m_faces.size())); // 提示
}

// 白平衡吸管
void XuMainWindow::pickWhiteBalance(const QPointF& unit) // 取色
{
    if (m_originalPreview.isNull()) // 没有图
        return; // 返回
    const int x = xuClampInt(int(unit.x() * m_originalPreview.width()), 0, m_originalPreview.width() - 1); // x
    const int y = xuClampInt(int(unit.y() * m_originalPreview.height()), 0, m_originalPreview.height() - 1); // y
    long long r = 0, g = 0, b = 0; // 累加
    int count = 0; // 计数
    for (int dy = -2; dy <= 2; ++dy) // 5×5
    {
        const int yy = xuClampInt(y + dy, 0, m_originalPreview.height() - 1); // y
        const QRgb* line = reinterpret_cast<const QRgb*>(m_originalPreview.constScanLine(yy)); // 行
        for (int dx = -2; dx <= 2; ++dx) // 列
        {
            const int xx = xuClampInt(x + dx, 0, m_originalPreview.width() - 1); // x
            r += qRed(line[xx]);
            g += qGreen(line[xx]);
            b += qBlue(line[xx]);
            ++count; // 累加
        }
    }
    if (count == 0) // 无样本
        return; // 返回
    const double avgR = std::max(1.0, double(r) / count); // 平均红
    const double avgG = std::max(1.0, double(g) / count); // 平均绿
    const double avgB = std::max(1.0, double(b) / count); // 平均蓝
    const double gray = (avgR + avgG + avgB) / 3.0; // 目标灰
    m_params.wbShiftR = xuClamp(100.0 * std::log(gray / avgR), -100.0, 100.0); // 红偏移
    m_params.wbShiftG = xuClamp(100.0 * std::log(gray / avgG), -100.0, 100.0); // 绿偏移
    m_params.wbShiftB = xuClamp(100.0 * std::log(gray / avgB), -100.0, 100.0); // 蓝偏移
    m_params.wbEnabled = true; // 启用
    m_wbPicking = false; // 退出取色
    m_viewer->setCursor(Qt::ArrowCursor); // 恢复光标
    markChanged(); // 刷新
    // 把取样结果同步回手调区域
    QTimer::singleShot(0, this, [this]() { buildPanels(); });
    showMessage(QStringLiteral("白平衡已按取样点校正")); // 提示
}

// 自动白平衡
void XuMainWindow::autoWhiteBalance() // 自动白平衡
{
    if (m_originalPreview.isNull()) // 没有图
        return; // 返回
    double gainR = 1.0, gainG = 1.0, gainB = 1.0; // 增益
    XuImageOps::estimateGrayWorld(m_originalPreview, gainR, gainG, gainB); // 估计
    m_params.wbShiftR = xuClamp(100.0 * std::log(gainR), -100.0, 100.0); // 红
    m_params.wbShiftG = xuClamp(100.0 * std::log(gainG), -100.0, 100.0); // 绿
    m_params.wbShiftB = xuClamp(100.0 * std::log(gainB), -100.0, 100.0); // 蓝
    m_params.wbEnabled = true; // 启用
    m_params.temperature = 6500.0; // 中性色温
    m_params.tint = 0.0; // 中性色调
    markChanged(); // 刷新
    // 把自动白平衡结果同步回手调区域
    QTimer::singleShot(0, this, [this]() { buildPanels(); });
    showMessage(QStringLiteral("自动白平衡完成")); // 提示
}

// 自动曝光
void XuMainWindow::autoExposure() // 自动曝光
{
    if (m_originalPreview.isNull()) // 没有图
        return; // 返回
    const double ev = XuImageOps::estimateAutoExposureEv(m_originalPreview); // 计算
    m_params.exposure = ev; // 设置
    markChanged(); // 刷新
    // 把自动测光结果同步回手调区域
    QTimer::singleShot(0, this, [this]() { buildPanels(); });
    showMessage(QStringLiteral("自动曝光：%1 EV").arg(ev, 0, 'f', 2)); // 提示
}

// 前后对比
void XuMainWindow::toggleCompare() // 对比
{
    m_compare = !m_compare; // 切换
    if (m_viewer) // 有查看器
    {
        m_viewer->setSplitEnabled(m_compare); // 分屏
        m_viewer->setOriginal(m_originalPreview); // 原图
    }
    if (ui->actionCompare->isChecked() != m_compare) // 同步菜单
        ui->actionCompare->setChecked(m_compare); // 设置
    showMessage(m_compare
                    ? QStringLiteral("前后对比已开启：左侧原图 / 右侧效果")
                    : QStringLiteral("前后对比已关闭")); // 提示
}

// 应用预设
void XuMainWindow::applyPresetByName(const QString& name) // 预设
{
    bool found = false; // 是否找到
    const XuParams params = xuPresetByName(name, &found); // 读取
    if (!found) // 没找到
    {
        QMessageBox::information(this, QStringLiteral("预设"), QStringLiteral("找不到该预设")); // 提示
        return; // 返回
    }
    applyParams(params); // 应用
    showMessage(QStringLiteral("已应用预设：") + name); // 提示
}

// 保存预设
void XuMainWindow::saveCurrentPreset() // 保存
{
    bool ok = false; // 输入结果
    const QString name = QInputDialog::getText(this, QStringLiteral("保存预设"),
                                               QStringLiteral("预设名称："), QLineEdit::Normal,
                                               QStringLiteral("我的风格"), &ok); // 输入
    if (!ok || name.trimmed().isEmpty()) // 取消
        return; // 返回
    QString error; // 错误
    if (!xuSavePreset(name.trimmed(), m_params, &error)) // 保存
    {
        QMessageBox::warning(this, QStringLiteral("保存预设"), error); // 失败
        return; // 返回
    }
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    }); // 下一轮事件循环刷新列表
    showMessage(QStringLiteral("预设已保存：") + name); // 提示
}

// 复制设置
void XuMainWindow::copySettings() // 复制
{
    m_clipboardParams = m_params; // 保存
    m_hasClipboard = true; // 有效
    showMessage(QStringLiteral("已复制当前调整设置")); // 提示
}

// 粘贴设置
void XuMainWindow::pasteSettings() // 粘贴
{
    if (!m_hasClipboard) // 没有
    {
        showMessage(QStringLiteral("设置剪贴板为空"), true); // 提示
        return; // 返回
    }
    XuParams params = m_clipboardParams; // 读取
    // 保留当前几何
    params.quarterTurns = m_params.quarterTurns; // 旋转
    params.straighten = m_params.straighten; // 校正
    params.flipH = m_params.flipH; // 翻转
    params.flipV = m_params.flipV; // 翻转
    params.cropEnabled = m_params.cropEnabled; // 裁剪
    params.cropX = m_params.cropX;
    params.cropY = m_params.cropY; // 裁剪
    params.cropW = m_params.cropW;
    params.cropH = m_params.cropH; // 裁剪
    params.resizeEnabled = m_params.resizeEnabled; // 缩放
    params.resizeWidth = m_params.resizeWidth; // 宽
    params.resizeHeight = m_params.resizeHeight; // 高
    applyParams(params); // 应用
    showMessage(QStringLiteral("已粘贴调整设置")); // 提示
}

// ------------------------------- 事件 ---------------------------------------

// 事件过滤：标题栏拖动
bool XuMainWindow::eventFilter(QObject* watched, QEvent* event) // 过滤
{
    static QPoint dragOffset; // 拖动偏移
    static bool dragging = false; // 拖动中
    // 顶层窗口：主窗口保留玻璃效果，对话框/消息框保持不透明，避免半透明残影
    if (event->type() == QEvent::Polish || event->type() == QEvent::Show) // 窗口生命周期
    {
        QWidget* widget = qobject_cast<QWidget*>(watched); // 转控件
        if (widget && widget != this && widget->isWindow() // 是独立窗口
            && (qobject_cast<QDialog*>(widget) || qobject_cast<QMainWindow*>(widget))) // 只处理对话框/其它主窗口
        {
            widget->setAttribute(Qt::WA_TranslucentBackground, false); // 关闭透明背景
            widget->setAttribute(Qt::WA_NoSystemBackground, false); // 允许擦除背景
            const XuTheme& theme = xuThemeAt(m_themeIndex); // 当前主题
            QPalette dialogPalette = widget->palette(); // 调色板
            QColor background = theme.dialog; // 对话框底色
            background.setAlpha(255); // 强制不透明
            dialogPalette.setColor(QPalette::Window, background); // 窗口底色
            widget->setPalette(dialogPalette); // 应用
            widget->update(); // 重绘
        }
    }
    if (event->type() == QEvent::MouseButtonRelease && property("xuDraftFrame").toBool()) // 拖动结束
    {
        setProperty("xuDraftFrame", false); // 清除草稿标记
        QTimer::singleShot(0, this, [this]() { scheduleRender(true); }); // 补一次全质量渲染
    }
    if (watched == ui->titleBar) // 标题栏
    {
        if (event->type() == QEvent::MouseButtonPress) // 按下
        {
            QMouseEvent* mouse = static_cast<QMouseEvent*>(event); // 鼠标
            if (mouse->button() == Qt::LeftButton) // 左键
            {
                if (isMaximized()) // 最大化时
                {
                    const double ratio = xuPointerPos(mouse).x() / std::max(1, width()); // 比例
                    showNormal(); // 还原
                    const int newX = int(xuPointerGlobalPos(mouse).x() - width() * ratio); // 新 x
                    move(newX, int(xuPointerGlobalPos(mouse).y() - 20)); // 移动
                }
                dragOffset = xuPointerGlobalPos(mouse).toPoint() - frameGeometry().topLeft(); // 偏移
                dragging = true; // 标记
            }
        }
        else if (event->type() == QEvent::MouseMove) // 移动
        {
            if (dragging) // 拖动中
            {
                QMouseEvent* mouse = static_cast<QMouseEvent*>(event); // 鼠标
                move(xuPointerGlobalPos(mouse).toPoint() - dragOffset); // 移动窗口
            }
        }
        else if (event->type() == QEvent::MouseButtonRelease) // 松开
        {
            dragging = false; // 结束
        }
        else if (event->type() == QEvent::MouseButtonDblClick) // 双击
        {
            if (isMaximized())
                showNormal();
            else
                showMaximized(); // 切换
        }
    }
    return QMainWindow::eventFilter(watched, event); // 基类
}

// 无边框缩放
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)                                     // Qt6：qintptr 版本
bool XuMainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result)
#else                                                                            // Qt5：Windows 上为 long*
bool XuMainWindow::nativeEvent(const QByteArray& eventType, void* message, long* result)
#endif                                                                           // 结束版本判断
{
#ifdef Q_OS_WIN                             // Windows
    if (eventType == "windows_generic_MSG") // Windows 消息
    {
        MSG* msg = static_cast<MSG*>(message); // 消息
        if (msg->message == WM_NCHITTEST && !isMaximized()) // 命中测试
        {
            RECT rc; // 原生窗口矩形（物理像素）
            GetWindowRect(msg->hwnd, &rc); // 取真实窗口范围
            const double dpr = devicePixelRatioF() > 0.0 ? devicePixelRatioF() : 1.0; // 屏幕缩放
            const int border = std::max(6, int(std::lround(8.0 * dpr))); // 边框宽度（物理像素）
            const int x = GET_X_LPARAM(msg->lParam); // 全局 x
            const int y = GET_Y_LPARAM(msg->lParam); // 全局 y
            const bool left = x >= rc.left && x < rc.left + border; // 左
            const bool right = x < rc.right && x >= rc.right - border; // 右
            const bool top = y >= rc.top && y < rc.top + border; // 上
            const bool bottom = y < rc.bottom && y >= rc.bottom - border; // 下
            if (top && left)
            {
                *result = HTTOPLEFT;
                return true;
            } // 左上
            if (top && right)
            {
                *result = HTTOPRIGHT;
                return true;
            } // 右上
            if (bottom && left)
            {
                *result = HTBOTTOMLEFT;
                return true;
            } // 左下
            if (bottom && right)
            {
                *result = HTBOTTOMRIGHT;
                return true;
            } // 右下
            if (left)
            {
                *result = HTLEFT;
                return true;
            } // 左
            if (right)
            {
                *result = HTRIGHT;
                return true;
            } // 右
            if (top)
            {
                *result = HTTOP;
                return true;
            } // 上
            if (bottom)
            {
                *result = HTBOTTOM;
                return true;
            } // 下
        }
    }
#endif                                                           // 结束
    return QMainWindow::nativeEvent(eventType, message, result); // 基类
}

// 关闭
void XuMainWindow::closeEvent(QCloseEvent* event) // 关闭
{
    if (m_renderWatcher.isRunning()) // 正在渲染
        m_renderWatcher.waitForFinished(); // 等它结束
    xuSettings().setValue(QLatin1String(XuKeys::WindowGeometry), saveGeometry()); // 保存几何
    xuSettings().sync(); // 立即写入
    event->accept(); // 接受
}

// 拖入
void XuMainWindow::dragEnterEvent(QDragEnterEvent* event) // 拖入
{
    if (event->mimeData()->hasUrls()) // 有 URL
    {
        for (const QUrl& url : event->mimeData()->urls()) // 遍历
        {
            if (url.isLocalFile() && (isSupportedImage(url.toLocalFile()) || QFileInfo(url.toLocalFile()).isDir()))
            // 支持
            {
                event->acceptProposedAction(); // 接受
                return; // 返回
            }
        }
    }
    event->ignore(); // 忽略
}

// 放下
void XuMainWindow::dropEvent(QDropEvent* event) // 放下
{
    QStringList files; // 文件
    for (const QUrl& url : event->mimeData()->urls()) // 遍历
    {
        if (!url.isLocalFile()) // 非本地
            continue; // 跳过
        const QString path = url.toLocalFile(); // 路径
        if (QFileInfo(path).isDir()) // 文件夹
        {
            const QDir dir(path); // 目录
            const QStringList filters = {
                QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
                QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
                QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
                QStringLiteral("*.cr2"), QStringLiteral("*.raf"), QStringLiteral("*.orf")
            }; // 过滤
            for (const QFileInfo& info : dir.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
                files << info.absoluteFilePath(); // 加入
        }
        else if (isSupportedImage(path)) // 图片
            files << path; // 加入
    }
    if (files.isEmpty()) // 没有
    {
        event->ignore(); // 忽略
        return; // 返回
    }
    appendFiles(files); // 追加
    openPath(files.first()); // 打开第一张
    event->acceptProposedAction(); // 接受
}

// 状态变化
void XuMainWindow::changeEvent(QEvent* event) // 状态
{
    QMainWindow::changeEvent(event); // 基类
    if (event->type() == QEvent::WindowStateChange) // 窗口状态
    {
        ui->btnMax->setText(isMaximized() ? QStringLiteral("❐") : QStringLiteral("□")); // 按钮图标
    }
}