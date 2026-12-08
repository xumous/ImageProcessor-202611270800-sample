#include "xu_cn_keywords.h"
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
#include <QDragEnterEvent>           // 拖入
#include <QDropEvent>                // 放下
#include <QFileDialog>               // 文件对话框
#include <QFileInfo>                 // 文件信息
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
静态 空类型 clearLayout(QLayout* layout) // 清空
{
    如果(!layout) // 空
    返回; // 返回
    当(QLayoutItem * item = layout->takeAt(0)) // 逐个取出
    {
        如果(QWidget * widget = item->widget()) // 子控件
        删除 widget; // 删除
        如果(QLayout * child = item->layout()) // 子布局
        clearLayout(child); // 递归清空
        删除 item; // 删除项
    }
}

// 查找胶片中文名
静态 QString filmNameOf(常量 QString & id) // 胶片名
{
    常量 胶片资料 * profile = 查找胶片(id); // 查找
    返回 profile
    ?
    profile->nameZh
    :
    QStringLiteral("无"); // 返回
}

// 查找相纸中文名
静态 QString paperNameOf(常量 QString & id) // 相纸名
{
    常量 相纸资料 * profile = 查找相纸(id); // 查找
    返回 profile
    ?
    profile->nameZh
    :
    QStringLiteral("无"); // 返回
}

// 判断后缀是否为可打开图片
静态 布尔 isSupportedImage(常量 QString & path) // 判断
{
    常量 QString suffix = QFileInfo(path).suffix().toLower(); // 后缀
    静态 常量 QStringList supported = {
        // 支持列表
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), // 常用
        QStringLiteral("bmp"), QStringLiteral("gif"), QStringLiteral("ico"), // 常用
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("tga"), // 其它
        QStringLiteral("ppm"), QStringLiteral("pgm"), QStringLiteral("pnm"), // 便携格式
        QStringLiteral("wbmp"), QStringLiteral("xbm"), QStringLiteral("xpm") // 位图
    };
    返回
    supported.contains(suffix) || 是否RAW扩展名(path); // 常用或 RAW
}

// 构造
主窗口::主窗口(QWidget* parent) // 构造
    : QMainWindow(parent) // 基类
      ,
      ui(新 Ui::MainWindow) // 界面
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
    setAttribute(Qt::WA_TranslucentBackground, 真); // 透明背景
    setAttribute(Qt::WA_NoSystemBackground, 真); // 不画系统背景
    setAcceptDrops(真); // 接受拖放
    ui->menuBar->setVisible(假); // 隐藏原生菜单栏
    // 读取设置
    m_主题序号 = 钳制整数(读取整数设置(XuKeys::主题, 0), 0, 整数(界面主题列表().size()) - 1); // 主题
    m_模糊启用 = 读取布尔设置(XuKeys::模糊启用键, 真); // 模糊
    m_玻璃不透明度 = 钳制整数(读取整数设置(XuKeys::玻璃透明度键, 88), 15, 100); // 透明度
    m_预览长边 = 钳制整数(读取整数设置(XuKeys::预览长边键, 1600), 600, 3600); // 预览
    m_最大撤销 = 钳制整数(读取整数设置(XuKeys::最大撤销键, 80), 10, 300); // 撤销
    // 构建
    构建界面(); // 界面
    构建参数面板(); // 参数面板
    应用预览设置(); // 预览/线程/主题
    // 渲染防抖与异步
    m_渲染防抖定时器.setSingleShot(真); // 单次
    connect(&m_渲染防抖定时器, &QTimer::timeout, this, [this]()
    {
        立即渲染();
    }); // 超时渲染
    connect(&m_渲染监视器, &QFutureWatcher<渲染结果>::finished, this, [this]()
    {
        // 渲染完成
        m_渲染中 = 假; // 标记空闲
        常量 渲染结果 result = m_渲染监视器.result(); // 取结果
        如果(m_活动代次 == m_渲染代次) // 代次一致
        显示渲染结果(result); // 显示
        如果(m_待渲染) // 有后续请求
        {
            m_待渲染 = 假; // 清除
            立即渲染(); // 再渲染
        }
    });
    m_历史锚点 = m_参数; // 历史锚点
    m_撤销计时.start(); // 计时开始
    // 全局事件过滤：所有对话框/独立窗口都按当前主题套用透明玻璃，避免出现“主窗口白、弹窗黑”
    qApp->installEventFilter(this); // 全局过滤
    // 拖拽标题栏
    ui->titleBar->installEventFilter(this); // 安装过滤器
    ui->brandLabel->setAttribute(Qt::WA_TransparentForMouseEvents, 真); // 文字不挡鼠标
    ui->brandSubLabel->setAttribute(Qt::WA_TransparentForMouseEvents, 真); // 文字不挡鼠标
    ui->logoLabel->setAttribute(Qt::WA_TransparentForMouseEvents, 真); // 图标不挡鼠标
    // 恢复窗口几何
    常量 QByteArray geometry = 全局设置().value(QLatin1String(XuKeys::窗口几何)).toByteArray(); // 几何
    常量 QRect available = screen() ? screen()->availableGeometry() : QRect(0, 0, 1500, 920); // 可用桌面
    如果(!geometry.isEmpty()) // 有记录
    {
        restoreGeometry(geometry); // 恢复
        // 防止上次在更大屏幕上保存的位置落到当前屏幕之外
        QRect frame = frameGeometry(); // 当前窗口矩形
        如果(!available.intersects(frame)) // 完全在屏幕外
        move(available.center() - rect().center()); // 拉回中心
    }
    否则 // 没记录
    {
        resize(std::max(900, std::min(1500, available.width() - 60)),
               std::max(600, std::min(920, available.height() - 60))); // 适配当前屏幕
        move(available.center() - rect().center());                    // 居中


    
    }
    更新标题(); // 标题
    显示状态消息(QStringLiteral("拖入照片或点击“打开图片”开始")); // 提示
}

// 析构
主窗口::~主窗口() // 析构
{
    如果(m_渲染监视器.isRunning()) // 还有渲染
    m_渲染监视器.waitForFinished(); // 等待结束
    删除 ui; // 删除界面
}

// 外部打开
空类型 主窗口::外部打开(常量 QString & path) // 打开
{
    打开路径(path); // 复用
}

// 外部应用预设
空类型 主窗口::外部应用预设(常量 QString & name) // 应用预设
{
    按名称应用预设(name); // 复用
}

// 选择左侧页签
空类型 主窗口::selectToolTab(整数 index) // 选择页签
{
    如果(ui && ui->leftTabs) // 有效
    ui->leftTabs->setCurrentIndex(钳制整数(index, 0, ui->leftTabs->count() - 1)); // 设置
}

// 构建界面
空类型 主窗口::构建界面() // 构建
{
    // 图标
    ui->logoLabel->setPixmap(QPixmap(QStringLiteral(":/icons/app.ico"))
        .scaled(32, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation)); // 图标
    setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico"))); // 窗口图标
    // 查看器
    QVBoxLayout *viewerLayout = 新 QVBoxLayout(ui->viewerHost); // 查看器布局
    viewerLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_查看器 = 新
    影像查看器(ui->viewerHost); // 创建
    viewerLayout->addWidget(m_查看器); // 加入
    // 直方图
    QVBoxLayout * histLayout = 新
    QVBoxLayout(ui->histogramHost); // 直方图布局
    histLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_直方图 = 新
    直方图控件(ui->histogramHost); // 创建
    histLayout->addWidget(m_直方图); // 加入
    // 曲线
    构建右侧面板(); // 右侧面板
    // 胶片条
    QVBoxLayout * stripLayout = 新
    QVBoxLayout(ui->filmstripHost); // 胶片条布局
    stripLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_胶片条 = 新
    胶片条控件(ui->filmstripHost); // 创建
    stripLayout->addWidget(m_胶片条); // 加入
    m_胶片条->onSelected = [this](整数 index)
    {
        // 选择回调
        如果(!m_载入中 && index >= 0 && index != m_当前序号) // 有效
        打开索引(index); // 打开
    };
    // 查看器回调
    m_查看器->onZoomChanged = [this](双精度 zoom)
    {
        // 缩放
        ui->statusZoom->setText(m_查看器->是否适应()
                                    ? QStringLiteral("适应")
                                    : QStringLiteral("%1%").arg(整数(std::lround(zoom * 100)))); // 显示
    };
    m_查看器->onImageClicked = [this](QPointF unit)
    {
        // 点击
        如果(m_白平衡取色中) // 取色模式
        拾取白平衡(unit); // 取白平衡
    };
    // 裁剪框拖动：实时写回参数；预览显示未裁剪图，不需要重新渲染
    m_查看器->onCropChanged = [this](常量 QRectF& rect)
    {
        m_参数.裁剪启用 = 真; // 启用
        m_参数.裁剪左 = rect.x(); // 左
        m_参数.裁剪上 = rect.y(); // 上
        m_参数.裁剪宽 = rect.width(); // 宽
        m_参数.裁剪高 = rect.height(); // 高
    };
    // 裁剪结束：记录一次历史并同步手调滑块
    m_查看器->onCropFinished = [this]()
    {
        记录撤销点(); // 历史
        QTimer::singleShot(0, this, [this]() { 构建参数面板(); }); // 同步
    };
    // 标题栏菜单
    构建标题菜单(); // 菜单
    // 窗口按钮
    connect(ui->btnMin, &QToolButton::clicked, this, &主窗口::showMinimized); // 最小化
    connect(ui->btnMax, &QToolButton::clicked, this, [this]()
    {
        // 最大化/还原
        如果(isMaximized()) // 已最大化
        showNormal(); // 还原
        否则 // 否则
            showMaximized(); // 最大化
    });
    connect(ui->btnClose, &QToolButton::clicked, this, &主窗口::close); // 关闭
    // 右侧快捷按钮
    connect(ui->btnExportQuick, &QPushButton::clicked, this, [this]()
    {
        快速导出();
    }); // 导出
    connect(ui->btnBatchQuick, &QPushButton::clicked, this, [this]()
    {
        显示批处理窗口();
    }); // 批处理
    // 文件动作
    connect(ui->actionOpen, &QAction::triggered, this, [this]()
    {
        打开文件对话框();
    }); // 打开
    connect(ui->actionOpenFolder, &QAction::triggered, this, [this]()
    {
        打开文件夹对话框();
    }); // 文件夹
    connect(ui->actionPaste, &QAction::triggered, this, [this]()
    {
        从剪贴板粘贴();
    }); // 粘贴
    connect(ui->actionSave, &QAction::triggered, this, [this]()
    {
        保存图像对话框(假);
    }); // 保存
    connect(ui->actionSaveAs, &QAction::triggered, this, [this]()
    {
        保存图像对话框(真);
    }); // 另存
    connect(ui->actionExport, &QAction::triggered, this, [this]()
    {
        快速导出();
    }); // 导出
    connect(ui->actionBatch, &QAction::triggered, this, [this]()
    {
        显示批处理窗口();
    }); // 批处理
    connect(ui->actionQuit, &QAction::triggered, this, &主窗口::close); // 退出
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
        复制设置();
    }); // 复制设置
    connect(ui->actionPasteSettings, &QAction::triggered, this, [this]()
    {
        粘贴设置();
    }); // 粘贴设置
    connect(ui->actionReset, &QAction::triggered, this, [this]()
    {
        重置全部();
    }); // 重置
    connect(ui->actionSettings, &QAction::triggered, this, [this]()
    {
        // 设置
        如果(显示设置对话框(this)) // 修改了
        {
            应用预览设置(); // 应用
            // 事件循环下一轮再整体刷新一次，确保样式表、调色板与 DWM 模糊一次性完全生效
            QTimer::singleShot(60, this, [this]()
            {
                应用主题(); // 再套用一次
                如果(m_查看器)
                m_查看器->update(); // 重绘
                如果(m_直方图)
                m_直方图->update(); // 重绘
                如果(m_曲线)
                m_曲线->update(); // 重绘
            });
            显示状态消息(QStringLiteral("设置已保存")); // 提示
        }
    });
    // 视图动作
    connect(ui->actionZoomIn, &QAction::triggered, this, [this]()
    {
        m_查看器->放大();
    }); // 放大
    connect(ui->actionZoomOut, &QAction::triggered, this, [this]()
    {
        m_查看器->缩小();
    }); // 缩小
    connect(ui->actionFit, &QAction::triggered, this, [this]()
    {
        m_查看器->适应窗口();
    }); // 适应
    connect(ui->actionActual, &QAction::triggered, this, [this]()
    {
        m_查看器->设置缩放(1.0);
    }); // 100%
    connect(ui->actionCompare, &QAction::triggered, this, [this]()
    {
        切换前后对比();
    }); // 对比
    connect(ui->actionHistogram, &QAction::toggled, this, [this](布尔 on)
    {
        ui->histogramHost->setVisible(on);
    }); // 直方图
    connect(ui->actionFilmstrip, &QAction::toggled, this, [this](布尔 on)
    {
        ui->filmstripHost->setVisible(on);
    }); // 胶片条
    connect(ui->actionFullscreen, &QAction::triggered, this, [this]()
    {
        // 全屏
        如果(isFullScreen())
        showNormal();
        否则 showFullScreen(); // 切换
    });
    connect(ui->actionAbout, &QAction::triggered, this, [this]()
    {
        显示关于对话框(this);
    }); // 关于
    connect(ui->actionAboutQt, &QAction::triggered, this, [this]()
    {
        QMessageBox::aboutQt(this);
    }); // 关于 Qt
    connect(ui->actionPrev, &QAction::triggered, this, [this]()
    {
        如果(m_当前序号 > 0)
        打开索引(m_当前序号 - 1);
    }); // 上一张
    connect(ui->actionNext, &QAction::triggered, this, [this]()
    {
        如果(m_当前序号 + 1 < m_文件列表.size())
        打开索引(m_当前序号 + 1);
    }); // 下一张
    connect(ui->actionWbPick, &QAction::triggered, this, [this]()
    {
        // 白平衡吸管
        m_白平衡取色中 = !m_白平衡取色中; // 切换
        m_查看器->setCursor(m_白平衡取色中 ? Qt::CrossCursor : Qt::ArrowCursor); // 光标
        显示状态消息(m_白平衡取色中
                   ? QStringLiteral("在白平衡吸管模式下点击画面中性灰区域")
                   : QStringLiteral("已退出白平衡吸管")); // 提示
    });
    connect(ui->actionFaceDetect, &QAction::triggered, this, [this]()
    {
        // 人脸
        m_参数.人脸检测启用 = 真; // 打开
        检测人脸(); // 检测
    });
    // 快捷键也挂到窗口
    addAction(ui->actionPrev); // 上一张
    addAction(ui->actionNext); // 下一张
    addAction(ui->actionWbPick); // 白平衡
    addAction(ui->actionFaceDetect); // 人脸
}

// 标题栏菜单
空类型 主窗口::构建标题菜单() // 菜单
{
    ui->btnMenuFile->setMenu(ui->menuFile); // 文件
    ui->btnMenuFile->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuEdit->setMenu(ui->menuEdit); // 编辑
    ui->btnMenuEdit->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuView->setMenu(ui->menuView); // 视图
    ui->btnMenuView->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuFilter->setMenu(ui->menuView); // 占位，下面替换为真正的滤镜菜单
    QMenu *filterMenu = 新 QMenu(ui->btnMenuFilter); // 滤镜菜单
    对于(常量 风格预设 & preset: 内置预设列表()) // 把内置预设放进菜单
    {
        QAction* action = filterMenu->addAction(preset.name); // 新建动作
        connect(action, &QAction::triggered, this, [this, preset]()
        {
            // 点击应用
            按名称应用预设(preset.name); // 应用预设
        });
    }
    filterMenu->addSeparator(); // 分隔线
    filterMenu->addAction(QStringLiteral("重置全部调整"), this, [this]()
    {
        重置全部();
    }); // 重置
    ui->btnMenuFilter->setMenu(filterMenu); // 使用滤镜菜单
    ui->btnMenuFilter->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuHelp->setMenu(ui->menuHelp); // 帮助
    ui->btnMenuHelp->setPopupMode(QToolButton::InstantPopup); // 点击弹出
}

// 重建所有参数面板
空类型 主窗口::构建参数面板() // 面板
{
    // 通用：为页面创建滚动区并回调构建函数
    自动 setup = [&](QWidget* page, 常量 std::function<空类型(QVBoxLayout *)> & builder)
    {
        // 内部函数
        QLayout* pageLayout = page->layout(); // 页面布局
        如果(!pageLayout) // 没有布局
        {
            pageLayout = 新
            QVBoxLayout(page); // 新建
            pageLayout->setContentsMargins(0, 0, 0, 0); // 无边距
        }
        clearLayout(pageLayout); // 清空
        QVBoxLayout* inner = 空; // 内容布局
        QWidget* scroll = 创建滚动面板(page, &inner); // 滚动面板
        pageLayout->addWidget(scroll); // 加入
        builder(inner); // 构建
    };
    setup(ui->tabImport, [this](QVBoxLayout* l)
    {
        构建导入面板(l);
    }); // 导入
    setup(ui->tabQuick, [this](QVBoxLayout* l)
    {
        构建快速面板(l);
    }); // 快速
    setup(ui->tabFilm, [this](QVBoxLayout* l)
    {
        构建胶片面板(l);
    }); // 胶片
    setup(ui->tabTone, [this](QVBoxLayout* l)
    {
        构建明暗面板(l);
    }); // 明暗
    setup(ui->tabColor, [this](QVBoxLayout* l)
    {
        构建颜色面板(l);
    }); // 颜色
    setup(ui->tabDetail, [this](QVBoxLayout* l)
    {
        构建细节面板(l);
    }); // 细节
    setup(ui->tabEffects, [this](QVBoxLayout* l)
    {
        构建特效面板(l);
    }); // 特效
    setup(ui->tabGeometry, [this](QVBoxLayout* l)
    {
        构建几何面板(l);
    }); // 几何
    setup(ui->tabCv, [this](QVBoxLayout* l)
    {
        构建视觉面板(l);
    }); // 视觉
    setup(ui->tabPresets, [this](QVBoxLayout* l)
    {
        构建预设面板(l);
    }); // 预设
    // 新建的参数卡片立即套用当前主题配色（深色主题下重建面板也不会闪回浅色）
    常量 界面主题 & theme = 取界面主题(m_主题序号); // 当前主题
    QColor card = theme.well; // 卡片底色
    card.setAlpha(钳制整数(theme.well.alpha() * m_玻璃不透明度 / 100, 22, 255)); // 跟随透明度
    对于(QFrame * frame: findChildren<QFrame*>()) // 所有框架
    如果(frame->objectName() == QStringLiteral("sectionBox")) // 参数卡片
    static_cast<玻璃分组框*>(frame)->设置配色(card, theme.panelBorder, theme.titleText); // 套用主题
    如果(m_曲线) // 曲线
    m_曲线->设置曲线(m_参数.曲线); // 同步
}

// ------------------------------- 面板构建辅助 -------------------------------

// 新建一个分组并返回内容布局
静态 QVBoxLayout* addSection(QVBoxLayout* parent, 常量 QString & title, 布尔 collapsed = 假) // 分组
{
    玻璃分组框 *box = 新 玻璃分组框(title, parent->parentWidget()); // 创建
    box->设置折叠(collapsed); // 折叠状态
    parent->addWidget(box); // 加入
    返回
    box->内容布局(); // 返回内容布局
}

// 添加滑块行
静态 空类型 addSlider(QVBoxLayout* parent, 常量 QString & label, 双精度 minimum, 双精度 maximum,
                 双精度 value, 双精度 step, 整数 decimals,
                 常量 std::function<空类型(双精度)> & callback) // 滑块
{
    常量 滑块行组件 row = 创建滑块行(parent->parentWidget(), label, minimum, maximum,
                         value, step, decimals, callback); // 创建
    parent->addWidget(row.widget); // 加入
}

// ------------------------------- 导入页 -------------------------------------

// 导入页
空类型 主窗口::构建导入面板(QVBoxLayout* layout) // 导入
{
    QVBoxLayout* content = addSection(layout, QStringLiteral("导入照片")); // 分组
    content->addWidget(创建按钮(content->parentWidget(), QStringLiteral("打开图片…"), 真,
                            [this]()
                            {
                                打开文件对话框();
                            })); // 打开
    content->addWidget(创建按钮(content->parentWidget(), QStringLiteral("打开文件夹…"), 假,
                            [this]()
                            {
                                打开文件夹对话框();
                            })); // 文件夹
    content->addWidget(创建按钮(content->parentWidget(), QStringLiteral("从剪贴板粘贴"), 假,
                            [this]()
                            {
                                从剪贴板粘贴();
                            })); // 粘贴
    QLabel *hint = 新 QLabel(QStringLiteral("支持 JPG/PNG/BMP/GIF/ICO/TGA/TIFF，\n"
                                "以及 ARW/NEF/DNG/CR2 等 RAW（优先完整解码，失败时提取内嵌预览）。\n"
                                "也可以直接把文件或文件夹拖进窗口。"),
                            content->parentWidget()); // 提示
    hint->setWordWrap(真); // 换行
    hint->setObjectName(QStringLiteral("hintLabel")); // 样式
    content->addWidget(hint); // 加入
    QVBoxLayout* recent = addSection(layout, QStringLiteral("最近打开")); // 最近
    QListWidget *recentList = 新 QListWidget(recent->parentWidget()); // 列表
    recentList->addItems(最近文件()); // 填充
    recentList->setMaximumHeight(180); // 高度
    recent->addWidget(recentList); // 加入
    connect(recentList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item)
    {
        // 双击
        如果(item)
        打开路径(item->text()); // 打开
    });
    QPushButton* clearRecent = 创建按钮(recent->parentWidget(), QStringLiteral("清空最近记录"), 假, [this, recentList]()
    {
        清空最近文件(); // 清空设置
        recentList->clear(); // 清空界面
    });
    recent->addWidget(clearRecent); // 加入
    layout->addStretch(1); // 底部弹簧
}

// ------------------------------- 快速页 -------------------------------------

// 快速页
空类型 主窗口::构建快速面板(QVBoxLayout* layout) // 快速
{
    QVBoxLayout* tone = addSection(layout, QStringLiteral("影调")); // 影调
    addSlider(tone, QStringLiteral("曝光 (EV)"), -5.0, 5.0, m_参数.曝光, 0.05, 2, [this](双精度 v)
    {
        m_参数.曝光 = v;
        标记已修改();
    });
    addSlider(tone, QStringLiteral("对比度"), -100, 100, m_参数.对比度, 1, 0, [this](双精度 v)
    {
        m_参数.对比度 = v;
        标记已修改();
    });
    addSlider(tone, QStringLiteral("高光"), -100, 100, m_参数.高光, 1, 0, [this](双精度 v)
    {
        m_参数.高光 = v;
        标记已修改();
    });
    addSlider(tone, QStringLiteral("阴影"), -100, 100, m_参数.阴影, 1, 0, [this](双精度 v)
    {
        m_参数.阴影 = v;
        标记已修改();
    });
    addSlider(tone, QStringLiteral("白色色阶"), -100, 100, m_参数.白色色阶, 1, 0, [this](双精度 v)
    {
        m_参数.白色色阶 = v;
        标记已修改();
    });
    addSlider(tone, QStringLiteral("黑色色阶"), -100, 100, m_参数.黑色色阶, 1, 0, [this](双精度 v)
    {
        m_参数.黑色色阶 = v;
        标记已修改();
    });
    QVBoxLayout* color = addSection(layout, QStringLiteral("色彩")); // 色彩
    addSlider(color, QStringLiteral("饱和度"), -100, 100, m_参数.饱和度, 1, 0, [this](双精度 v)
    {
        m_参数.饱和度 = v;
        标记已修改();
    });
    addSlider(color, QStringLiteral("自然饱和度"), -100, 100, m_参数.自然饱和度, 1, 0, [this](双精度 v)
    {
        m_参数.自然饱和度 = v;
        标记已修改();
    });
    addSlider(color, QStringLiteral("色温 (K)"), 2000, 12000, m_参数.色温, 10, 0, [this](双精度 v)
    {
        m_参数.色温 = v;
        标记已修改();
    });
    addSlider(color, QStringLiteral("色调"), -100, 100, m_参数.色调, 1, 0, [this](双精度 v)
    {
        m_参数.色调 = v;
        标记已修改();
    });
    QVBoxLayout* detail = addSection(layout, QStringLiteral("细节")); // 细节
    addSlider(detail, QStringLiteral("清晰度"), -100, 100, m_参数.清晰度, 1, 0, [this](双精度 v)
    {
        m_参数.清晰度 = v;
        标记已修改();
    });
    addSlider(detail, QStringLiteral("去雾"), -100, 100, m_参数.去雾, 1, 0, [this](双精度 v)
    {
        m_参数.去雾 = v;
        标记已修改();
    });
    addSlider(detail, QStringLiteral("锐化"), 0, 200, m_参数.锐化强度, 1, 0, [this](双精度 v)
    {
        m_参数.锐化强度 = v;
        标记已修改();
    });
    QVBoxLayout* actions = addSection(layout, QStringLiteral("一键动作")); // 动作
    actions->addWidget(创建按钮(actions->parentWidget(), QStringLiteral("自动曝光"), 假, [this]()
    {
        自动测光();
    }));
    actions->addWidget(创建按钮(actions->parentWidget(), QStringLiteral("自动白平衡"), 假, [this]()
    {
        自动白平衡();
    }));
    actions->addWidget(创建按钮(actions->parentWidget(), QStringLiteral("前后对比"), 假, [this]()
    {
        切换前后对比();
    }));
    // 人脸定位做成开关：开→检测，关→清除人脸框
    QPushButton *faceButton = 新 QPushButton(QStringLiteral("人脸定位"), actions->parentWidget()); // 人脸开关
    faceButton->setCheckable(真); // 可开关
    faceButton->setChecked(m_参数.人脸检测启用); // 当前状态
    faceButton->setCursor(Qt::PointingHandCursor); // 手型
    connect(faceButton, &QPushButton::clicked, this, [this, faceButton]()
    {
        如果(faceButton->isChecked()) // 打开
        {
            m_参数.人脸检测启用 = 真; // 启用
            检测人脸(); // 立即检测
        }
        否则 // 关闭
        {
            m_参数.人脸检测启用 = 假; // 关闭
            m_人脸框.clear(); // 清空人脸框
            如果(m_查看器) m_查看器->设置人脸框(m_人脸框); // 更新视图
            更新信息(); // 更新信息
            标记已修改(); // 刷新
            显示状态消息(QStringLiteral("已关闭人脸定位")); // 提示


        
        }
        // 同步视觉页里的“启用肤色人脸定位”复选框
        QTimer::singleShot(0, this, [this]() { 构建参数面板(); });
    });
    actions->addWidget(faceButton);
    actions->addWidget(创建按钮(actions->parentWidget(), QStringLiteral("重置全部调整"), 假, [this]()
    {
        重置全部();
    }));
    QVBoxLayout* preset = addSection(layout, QStringLiteral("快速风格")); // 快速风格
    QComboBox *presetCombo = 新 QComboBox(preset->parentWidget()); // 下拉
    presetCombo->addItem(QStringLiteral("选择风格…")); // 占位
    presetCombo->addItems(预设名称列表()); // 预设
    preset->addWidget(presetCombo); // 加入
    connect(presetCombo, QOverload<整数>::of(&QComboBox::currentIndexChanged), this, [this, presetCombo](整数 index)
    {
        // 选择
        如果(index > 0) // 有效
        {
            按名称应用预设(presetCombo->currentText()); // 应用
            presetCombo->setCurrentIndex(0); // 回占位
        }
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 胶片页 -------------------------------------

// 胶片页
空类型 主窗口::构建胶片面板(QVBoxLayout* layout) // 胶片
{
    QStringList filmNames, filmIds; // 名称与 id
    对于(常量 胶片资料 & p: 胶片资料列表()) // 遍历
    {
        filmNames << p.nameZh; // 名称
        filmIds << p.id; // id
    }
    整数 filmIndex = filmIds.indexOf(m_参数.胶片型号); // 当前
    如果(filmIndex < 0)
    filmIndex = 0; // 默认
    QStringList printNames, printIds; // 相纸
    对于(常量 相纸资料 & p: 相纸资料列表()) // 遍历
    {
        printNames << p.nameZh; // 名称
        printIds << p.id; // id
    }
    整数 printIndex = printIds.indexOf(m_参数.相纸型号); // 当前
    如果(printIndex < 0)
    printIndex = 0; // 默认
    QVBoxLayout* 胶片 = addSection(layout, QStringLiteral("胶片与相纸")); // 分组
    胶片->addWidget(创建下拉行(胶片->parentWidget(), QStringLiteral("胶片"), filmNames, filmIndex, [this, filmIds](整数 index)
    {
        m_参数.胶片型号 = filmIds.value(index, QStringLiteral("none")); // 设置
        标记已修改(); // 刷新
    }));
    addSlider(胶片, QStringLiteral("胶片强度"), 0, 100, m_参数.胶片强度 * 100.0, 1, 0, [this](双精度 v)
    {
        m_参数.胶片强度 = v / 100.0;
        标记已修改();
    });
    addSlider(胶片, QStringLiteral("胶片曝光 (EV)"), -4, 4, m_参数.胶片曝光, 0.05, 2, [this](双精度 v)
    {
        m_参数.胶片曝光 = v;
        标记已修改();
    });
    胶片->addWidget(创建开关行(胶片->parentWidget(), QStringLiteral("自动测光"), m_参数.自动测光, [this](布尔 on)
    {
        m_参数.自动测光 = on;
        标记已修改();
    }));
    胶片->addWidget(创建下拉行(胶片->parentWidget(), QStringLiteral("相纸"), printNames, printIndex, [this, printIds](整数 index)
    {
        m_参数.相纸型号 = printIds.value(index, QStringLiteral("none")); // 设置
        标记已修改(); // 刷新
    }));
    addSlider(胶片, QStringLiteral("放大曝光 (档)"), -2, 2, m_参数.放大曝光, 0.02, 2, [this](双精度 v)
    {
        m_参数.放大曝光 = v;
        标记已修改();
    });
    addSlider(胶片, QStringLiteral("黄滤镜偏移"), -100, 100, m_参数.黄滤镜, 1, 0, [this](双精度 v)
    {
        m_参数.黄滤镜 = v;
        标记已修改();
    });
    addSlider(胶片, QStringLiteral("洋红滤镜偏移"), -100, 100, m_参数.洋红滤镜, 1, 0, [this](双精度 v)
    {
        m_参数.洋红滤镜 = v;
        标记已修改();
    });
    addSlider(胶片, QStringLiteral("预闪"), 0, 100, m_参数.预闪, 1, 0, [this](双精度 v)
    {
        m_参数.预闪 = v;
        标记已修改();
    });
    QVBoxLayout* 颗粒 = addSection(layout, QStringLiteral("颗粒")); // 颗粒
    颗粒->addWidget(创建开关行(颗粒->parentWidget(), QStringLiteral("启用颗粒"), m_参数.颗粒启用, [this](布尔 on)
    {
        m_参数.颗粒启用 = on;
        标记已修改();
    }));
    addSlider(颗粒, QStringLiteral("颗粒强度"), 0, 100, m_参数.颗粒强度, 1, 0, [this](双精度 v)
    {
        m_参数.颗粒强度 = v;
        标记已修改();
    });
    addSlider(颗粒, QStringLiteral("颗粒大小"), 0.5, 4.0, m_参数.颗粒大小, 0.1, 1, [this](双精度 v)
    {
        m_参数.颗粒大小 = v;
        标记已修改();
    });
    addSlider(颗粒, QStringLiteral("粗糙度"), 0, 100, m_参数.颗粒粗糙度, 1, 0, [this](双精度 v)
    {
        m_参数.颗粒粗糙度 = v;
        标记已修改();
    });
    addSlider(颗粒, QStringLiteral("彩色颗粒"), 0, 100, m_参数.彩色颗粒, 1, 0, [this](双精度 v)
    {
        m_参数.彩色颗粒 = v;
        标记已修改();
    });
    QVBoxLayout* halation = addSection(layout, QStringLiteral("光晕 Halation")); // 光晕
    halation->addWidget(创建开关行(halation->parentWidget(), QStringLiteral("启用光晕"), m_参数.光晕启用, [this](布尔 on)
    {
        m_参数.光晕启用 = on;
        标记已修改();
    }));
    addSlider(halation, QStringLiteral("光晕强度"), 0, 100, m_参数.光晕强度, 1, 0, [this](双精度 v)
    {
        m_参数.光晕强度 = v;
        标记已修改();
    });
    addSlider(halation, QStringLiteral("扩散范围"), 0.2, 3.0, m_参数.光晕范围, 0.05, 2, [this](双精度 v)
    {
        m_参数.光晕范围 = v;
        标记已修改();
    });
    addSlider(halation, QStringLiteral("高光保护 (EV)"), 0, 10, m_参数.光晕高光保护, 0.1, 1, [this](双精度 v)
    {
        m_参数.光晕高光保护 = v;
        标记已修改();
    });
    QVBoxLayout* glare = addSection(layout, QStringLiteral("眩光 Glare")); // 眩光
    glare->addWidget(创建开关行(glare->parentWidget(), QStringLiteral("启用眩光"), m_参数.眩光启用, [this](布尔 on)
    {
        m_参数.眩光启用 = on;
        标记已修改();
    }));
    addSlider(glare, QStringLiteral("眩光强度"), 0, 100, m_参数.眩光强度, 1, 0, [this](双精度 v)
    {
        m_参数.眩光强度 = v;
        标记已修改();
    });
    addSlider(glare, QStringLiteral("眩光阈值"), 0, 100, m_参数.眩光阈值, 1, 0, [this](双精度 v)
    {
        m_参数.眩光阈值 = v;
        标记已修改();
    });
    QVBoxLayout* diffusion = addSection(layout, QStringLiteral("柔光镜")); // 柔光镜
    diffusion->addWidget(创建开关行(diffusion->parentWidget(), QStringLiteral("启用柔光镜"), m_参数.柔光镜启用, [this](布尔 on)
    {
        m_参数.柔光镜启用 = on;
        标记已修改();
    }));
    diffusion->addWidget(创建下拉行(diffusion->parentWidget(), QStringLiteral("类型"),
                               {
                                   QStringLiteral("黑柔 Black Mist"), QStringLiteral("白柔 White Mist"),
                                   QStringLiteral("珠光 Pearl")
                               },
                               m_参数.柔光镜类型, [this](整数 index)
                               {
                                   m_参数.柔光镜类型 = index;
                                   标记已修改();
                               }));
    addSlider(diffusion, QStringLiteral("强度"), 0, 100, m_参数.柔光镜强度, 1, 0, [this](双精度 v)
    {
        m_参数.柔光镜强度 = v;
        标记已修改();
    });
    QVBoxLayout* mask = addSection(layout, QStringLiteral("对比遮罩与宽容度")); // 遮罩
    mask->addWidget(创建开关行(mask->parentWidget(), QStringLiteral("对比遮罩"), m_参数.对比遮罩启用, [this](布尔 on)
    {
        m_参数.对比遮罩启用 = on;
        标记已修改();
    }));
    addSlider(mask, QStringLiteral("高光扩展"), -100, 100, m_参数.对比遮罩高光, 1, 0, [this](双精度 v)
    {
        m_参数.对比遮罩高光 = v;
        标记已修改();
    });
    addSlider(mask, QStringLiteral("阴影压缩"), -100, 100, m_参数.对比遮罩阴影, 1, 0, [this](双精度 v)
    {
        m_参数.对比遮罩阴影 = v;
        标记已修改();
    });
    mask->addWidget(创建开关行(mask->parentWidget(), QStringLiteral("场景宽容度映射"), m_参数.宽容度启用, [this](布尔 on)
    {
        m_参数.宽容度启用 = on;
        标记已修改();
    }));
    addSlider(mask, QStringLiteral("高光容纳 (档)"), 0, 6, m_参数.高光容纳, 0.1, 1, [this](双精度 v)
    {
        m_参数.高光容纳 = v;
        标记已修改();
    });
    addSlider(mask, QStringLiteral("阴影容纳 (档)"), 0, 6, m_参数.阴影容纳, 0.1, 1, [this](双精度 v)
    {
        m_参数.阴影容纳 = v;
        标记已修改();
    });
    addSlider(mask, QStringLiteral("过渡柔和度"), 1, 4, m_参数.宽容度过渡, 0.1, 1, [this](双精度 v)
    {
        m_参数.宽容度过渡 = v;
        标记已修改();
    });
    QVBoxLayout* lens = addSection(layout, QStringLiteral("镜头与暗角")); // 镜头
    addSlider(lens, QStringLiteral("镜头柔化"), 0, 20, m_参数.镜头柔化, 0.1, 1, [this](双精度 v)
    {
        m_参数.镜头柔化 = v;
        标记已修改();
    });
    lens->addWidget(创建开关行(lens->parentWidget(), QStringLiteral("扩展动态范围 (EDR)"), m_参数.动态范围扩展, [this](布尔 on)
    {
        m_参数.动态范围扩展 = on;
        标记已修改();
    }));
    lens->addWidget(创建开关行(lens->parentWidget(), QStringLiteral("启用暗角"), m_参数.暗角启用, [this](布尔 on)
    {
        m_参数.暗角启用 = on;
        标记已修改();
    }));
    addSlider(lens, QStringLiteral("暗角强度"), -100, 100, m_参数.暗角强度, 1, 0, [this](双精度 v)
    {
        m_参数.暗角强度 = v;
        标记已修改();
    });
    addSlider(lens, QStringLiteral("暗角中心"), 0, 100, m_参数.暗角中心, 1, 0, [this](双精度 v)
    {
        m_参数.暗角中心 = v;
        标记已修改();
    });
    addSlider(lens, QStringLiteral("暗角羽化"), 1, 100, m_参数.暗角羽化, 1, 0, [this](双精度 v)
    {
        m_参数.暗角羽化 = v;
        标记已修改();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 明暗页 -------------------------------------

// 明暗页
空类型 主窗口::构建明暗面板(QVBoxLayout* layout) // 明暗
{
    QVBoxLayout* basic = addSection(layout, QStringLiteral("基础明暗")); // 基础
    addSlider(basic, QStringLiteral("曝光 (EV)"), -5, 5, m_参数.曝光, 0.05, 2, [this](双精度 v)
    {
        m_参数.曝光 = v;
        标记已修改();
    });
    addSlider(basic, QStringLiteral("亮度"), -100, 100, m_参数.亮度, 1, 0, [this](双精度 v)
    {
        m_参数.亮度 = v;
        标记已修改();
    });
    addSlider(basic, QStringLiteral("对比度"), -100, 100, m_参数.对比度, 1, 0, [this](双精度 v)
    {
        m_参数.对比度 = v;
        标记已修改();
    });
    addSlider(basic, QStringLiteral("高光"), -100, 100, m_参数.高光, 1, 0, [this](双精度 v)
    {
        m_参数.高光 = v;
        标记已修改();
    });
    addSlider(basic, QStringLiteral("阴影"), -100, 100, m_参数.阴影, 1, 0, [this](双精度 v)
    {
        m_参数.阴影 = v;
        标记已修改();
    });
    addSlider(basic, QStringLiteral("白色色阶"), -100, 100, m_参数.白色色阶, 1, 0, [this](双精度 v)
    {
        m_参数.白色色阶 = v;
        标记已修改();
    });
    addSlider(basic, QStringLiteral("黑色色阶"), -100, 100, m_参数.黑色色阶, 1, 0, [this](双精度 v)
    {
        m_参数.黑色色阶 = v;
        标记已修改();
    });
    QVBoxLayout* levels = addSection(layout, QStringLiteral("色阶与伽马")); // 色阶
    addSlider(levels, QStringLiteral("伽马"), 0.2, 3.0, m_参数.伽马, 0.01, 2, [this](双精度 v)
    {
        m_参数.伽马 = v;
        标记已修改();
    });
    addSlider(levels, QStringLiteral("输入黑场"), 0, 0.5, m_参数.黑场, 0.005, 3, [this](双精度 v)
    {
        m_参数.黑场 = v;
        标记已修改();
    });
    addSlider(levels, QStringLiteral("输入白场"), 0.5, 1.0, m_参数.白场, 0.005, 3, [this](双精度 v)
    {
        m_参数.白场 = v;
        标记已修改();
    });
    QVBoxLayout* 曲线 = addSection(layout, QStringLiteral("曲线")); // 曲线
    曲线->addWidget(创建开关行(曲线->parentWidget(), QStringLiteral("启用曲线"), m_参数.曲线.enabled, [this](布尔 on)
    {
        m_参数.曲线.enabled = on; // 设置
        如果(m_曲线)
        m_曲线->设置曲线(m_参数.曲线); // 同步编辑器
        标记已修改(); // 刷新
    }));
    曲线->addWidget(创建按钮(曲线->parentWidget(), QStringLiteral("重置曲线"), 假, [this]()
    {
        m_参数.曲线.恢复默认(); // 重置
        m_参数.曲线.enabled = 真; // 启用
        如果(m_曲线)
        m_曲线->设置曲线(m_参数.曲线); // 同步
        标记已修改(); // 刷新
    }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 颜色页 -------------------------------------

// 颜色页
空类型 主窗口::构建颜色面板(QVBoxLayout* layout) // 颜色
{
    QVBoxLayout* wb = addSection(layout, QStringLiteral("白平衡")); // 白平衡
    wb->addWidget(创建开关行(wb->parentWidget(), QStringLiteral("启用白平衡"), m_参数.白平衡启用, [this](布尔 on)
    {
        m_参数.白平衡启用 = on;
        标记已修改();
    }));
    addSlider(wb, QStringLiteral("色温 (K)"), 2000, 12000, m_参数.色温, 10, 0, [this](双精度 v)
    {
        m_参数.色温 = v;
        标记已修改();
    });
    addSlider(wb, QStringLiteral("色调"), -100, 100, m_参数.色调, 1, 0, [this](双精度 v)
    {
        m_参数.色调 = v;
        标记已修改();
    });
    addSlider(wb, QStringLiteral("红微调"), -100, 100, m_参数.白平衡红偏移, 1, 0, [this](双精度 v)
    {
        m_参数.白平衡红偏移 = v;
        标记已修改();
    });
    addSlider(wb, QStringLiteral("绿微调"), -100, 100, m_参数.白平衡绿偏移, 1, 0, [this](双精度 v)
    {
        m_参数.白平衡绿偏移 = v;
        标记已修改();
    });
    addSlider(wb, QStringLiteral("蓝微调"), -100, 100, m_参数.白平衡蓝偏移, 1, 0, [this](双精度 v)
    {
        m_参数.白平衡蓝偏移 = v;
        标记已修改();
    });
    wb->addWidget(创建按钮(wb->parentWidget(), QStringLiteral("自动白平衡（灰世界）"), 假, [this]()
    {
        自动白平衡();
    }));
    QVBoxLayout* color = addSection(layout, QStringLiteral("整体色彩")); // 色彩
    addSlider(color, QStringLiteral("饱和度"), -100, 100, m_参数.饱和度, 1, 0, [this](双精度 v)
    {
        m_参数.饱和度 = v;
        标记已修改();
    });
    addSlider(color, QStringLiteral("自然饱和度"), -100, 100, m_参数.自然饱和度, 1, 0, [this](双精度 v)
    {
        m_参数.自然饱和度 = v;
        标记已修改();
    });
    addSlider(color, QStringLiteral("色相偏移"), -180, 180, m_参数.色相偏移, 1, 0, [this](双精度 v)
    {
        m_参数.色相偏移 = v;
        标记已修改();
    });
    // 八色区 HSL
    静态 常量 字符 * bandNames[8] = {"红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"}; // 名称
    QVBoxLayout* hsl = addSection(layout, QStringLiteral("HSL 八色区")); // HSL
    对于(整数 i = 0;
    i < 色区数量;
    ++i
    ) // 逐色区
    {
        玻璃分组框 *band = 新 玻璃分组框(QString::fromUtf8(bandNames[i]), hsl->parentWidget()); // 子分组
        band->设置折叠(真); // 默认折叠
        hsl->addWidget(band); // 加入
        addSlider(band->内容布局(), QStringLiteral("色相"), -100, 100, m_参数.hsl[i].hue, 1, 0, [this, i](双精度 v)
        {
            m_参数.hsl[i].hue = v;
            标记已修改();
        });
        addSlider(band->内容布局(), QStringLiteral("饱和度"), -100, 100, m_参数.hsl[i].饱和度, 1, 0, [this, i](双精度 v)
        {
            m_参数.hsl[i].饱和度 = v;
            标记已修改();
        });
        addSlider(band->内容布局(), QStringLiteral("明度"), -100, 100, m_参数.hsl[i].luminance, 1, 0, [this, i](双精度 v)
        {
            m_参数.hsl[i].luminance = v;
            标记已修改();
        });
    }
    QVBoxLayout* balance = addSection(layout, QStringLiteral("三色调平衡")); // 平衡
    常量 字符 * channelNames[3] = {"红", "绿", "蓝"}; // 通道
    对于(整数 i = 0;
    i < 3;
    ++i
    ) // 阴影
    addSlider(balance, QStringLiteral("阴影 ") + QString::fromUtf8(channelNames[i]), -100, 100, m_参数.阴影颜色平衡[i], 1, 0, [
                  this, i](双精度 v)
              {
                  m_参数.阴影颜色平衡[i] = v;
                  标记已修改();
              });
    对于(整数 i = 0;
    i < 3;
    ++i
    ) // 中间调
    addSlider(balance, QStringLiteral("中间调 ") + QString::fromUtf8(channelNames[i]), -100, 100, m_参数.中间调颜色平衡[i], 1, 0, [
                  this, i](双精度 v)
              {
                  m_参数.中间调颜色平衡[i] = v;
                  标记已修改();
              });
    对于(整数 i = 0;
    i < 3;
    ++i
    ) // 高光
    addSlider(balance, QStringLiteral("高光 ") + QString::fromUtf8(channelNames[i]), -100, 100, m_参数.高光颜色平衡[i], 1, 0, [
                  this, i](双精度 v)
              {
                  m_参数.高光颜色平衡[i] = v;
                  标记已修改();
              });
    QVBoxLayout* split = addSection(layout, QStringLiteral("分离色调")); // 分离
    split->addWidget(创建开关行(split->parentWidget(), QStringLiteral("启用分离色调"), m_参数.分离色调启用, [this](布尔 on)
    {
        m_参数.分离色调启用 = on;
        标记已修改();
    }));
    addSlider(split, QStringLiteral("阴影色相"), 0, 360, m_参数.分离阴影色相, 1, 0, [this](双精度 v)
    {
        m_参数.分离阴影色相 = v;
        标记已修改();
    });
    addSlider(split, QStringLiteral("阴影饱和度"), 0, 100, m_参数.分离阴影饱和, 1, 0, [this](双精度 v)
    {
        m_参数.分离阴影饱和 = v;
        标记已修改();
    });
    addSlider(split, QStringLiteral("高光色相"), 0, 360, m_参数.分离高光色相, 1, 0, [this](双精度 v)
    {
        m_参数.分离高光色相 = v;
        标记已修改();
    });
    addSlider(split, QStringLiteral("高光饱和度"), 0, 100, m_参数.分离高光饱和, 1, 0, [this](双精度 v)
    {
        m_参数.分离高光饱和 = v;
        标记已修改();
    });
    addSlider(split, QStringLiteral("平衡"), -100, 100, m_参数.分离平衡, 1, 0, [this](双精度 v)
    {
        m_参数.分离平衡 = v;
        标记已修改();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 细节页 -------------------------------------

// 细节页
空类型 主窗口::构建细节面板(QVBoxLayout* layout) // 细节
{
    QVBoxLayout* local = addSection(layout, QStringLiteral("局部对比")); // 局部
    addSlider(local, QStringLiteral("清晰度"), -100, 100, m_参数.清晰度, 1, 0, [this](双精度 v)
    {
        m_参数.清晰度 = v;
        标记已修改();
    });
    addSlider(local, QStringLiteral("纹理"), -100, 100, m_参数.纹理, 1, 0, [this](双精度 v)
    {
        m_参数.纹理 = v;
        标记已修改();
    });
    addSlider(local, QStringLiteral("去雾"), -100, 100, m_参数.去雾, 1, 0, [this](双精度 v)
    {
        m_参数.去雾 = v;
        标记已修改();
    });
    QVBoxLayout* sharpen = addSection(layout, QStringLiteral("锐化")); // 锐化
    addSlider(sharpen, QStringLiteral("强度"), 0, 200, m_参数.锐化强度, 1, 0, [this](双精度 v)
    {
        m_参数.锐化强度 = v;
        标记已修改();
    });
    addSlider(sharpen, QStringLiteral("半径"), 0.3, 10, m_参数.锐化半径, 0.1, 1, [this](双精度 v)
    {
        m_参数.锐化半径 = v;
        标记已修改();
    });
    addSlider(sharpen, QStringLiteral("阈值"), 0, 100, m_参数.锐化阈值, 1, 0, [this](双精度 v)
    {
        m_参数.锐化阈值 = v;
        标记已修改();
    });
    QVBoxLayout* noise = addSection(layout, QStringLiteral("降噪")); // 降噪
    addSlider(noise, QStringLiteral("亮度降噪"), 0, 100, m_参数.亮度降噪, 1, 0, [this](双精度 v)
    {
        m_参数.亮度降噪 = v;
        标记已修改();
    });
    addSlider(noise, QStringLiteral("色彩降噪"), 0, 100, m_参数.色彩降噪, 1, 0, [this](双精度 v)
    {
        m_参数.色彩降噪 = v;
        标记已修改();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 特效页 -------------------------------------

// 特效页
空类型 主窗口::构建特效面板(QVBoxLayout* layout) // 特效
{
    静态 常量 字符 * effectNames[] = {
        "无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离",
        "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"
    }; // 名称
    QVBoxLayout* effect = addSection(layout, QStringLiteral("内置特效")); // 分组
    effect->addWidget(创建下拉行(effect->parentWidget(), QStringLiteral("特效"), [&]()
                            {
                                QStringList names;
                                对于(整数 i = 0;
                                i < 特效数量;
                                ++i
                                )
                                names << QString::fromUtf8(effectNames[i]);
                                返回 names;
                            }(), m_参数.特效类型, [this](整数 index)
                            {
                                m_参数.特效类型 = index;
                                标记已修改();
                            }));
    addSlider(effect, QStringLiteral("强度"), 0, 100, m_参数.特效强度, 1, 0, [this](双精度 v)
    {
        m_参数.特效强度 = v;
        标记已修改();
    });
    addSlider(effect, QStringLiteral("半径"), 0.5, 60, m_参数.特效半径, 0.5, 1, [this](双精度 v)
    {
        m_参数.特效半径 = v;
        标记已修改();
    });
    addSlider(effect, QStringLiteral("动感角度"), -180, 180, m_参数.特效角度, 1, 0, [this](双精度 v)
    {
        m_参数.特效角度 = v;
        标记已修改();
    });
    addSlider(effect, QStringLiteral("像素块大小"), 2, 80, m_参数.像素块大小, 1, 0, [this](双精度 v)
    {
        m_参数.像素块大小 = v;
        标记已修改();
    });
    addSlider(effect, QStringLiteral("色调分离级数"), 2, 32, m_参数.色调分离级数, 1, 0, [this](双精度 v)
    {
        m_参数.色调分离级数 = 整数(v);
        标记已修改();
    });
    QVBoxLayout* threshold = addSection(layout, QStringLiteral("二值化与边缘")); // 阈值
    addSlider(threshold, QStringLiteral("阈值"), 0, 255, m_参数.阈值, 1, 0, [this](双精度 v)
    {
        m_参数.阈值 = 整数(v);
        标记已修改();
    });
    threshold->addWidget(创建开关行(threshold->parentWidget(), QStringLiteral("自适应阈值"), m_参数.自适应阈值, [this](布尔 on)
    {
        如果(on && !m_原图预览.isNull()) // 打开时把实际阈值写回手调区域
        {
            整数 used = m_参数.阈值;
            XuImageOps::自适应阈值(m_原图预览, used);
            m_参数.阈值 = used;
        }
        m_参数.自适应阈值 = on;
        标记已修改();
        QTimer::singleShot(0, this, [this]() { 构建参数面板(); }); // 同步阈值滑块
    }));
    threshold->addWidget(创建开关行(threshold->parentWidget(), QStringLiteral("边缘叠加到彩图"), m_参数.边缘叠加, [this](布尔 on)
    {
        m_参数.边缘叠加 = on;
        标记已修改();
    }));
    QVBoxLayout* tone = addSection(layout, QStringLiteral("双色调与柔光")); // 双色
    tone->addWidget(创建颜色行(tone->parentWidget(), QStringLiteral("暗部颜色"), m_参数.双色调暗部, [this](常量 QColor & c)
    {
        m_参数.双色调暗部 = c;
        标记已修改();
    }));
    tone->addWidget(创建颜色行(tone->parentWidget(), QStringLiteral("亮部颜色"), m_参数.双色调亮部, [this](常量 QColor & c)
    {
        m_参数.双色调亮部 = c;
        标记已修改();
    }));
    addSlider(tone, QStringLiteral("柔光阈值"), 0, 100, m_参数.柔光阈值, 1, 0, [this](双精度 v)
    {
        m_参数.柔光阈值 = v;
        标记已修改();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 几何页 -------------------------------------

// 几何页
空类型 主窗口::构建几何面板(QVBoxLayout* layout) // 几何
{
    QVBoxLayout* rotate = addSection(layout, QStringLiteral("旋转与翻转")); // 旋转
    QHBoxLayout *rotateButtons = 新 QHBoxLayout(); // 按钮行
    rotateButtons->addWidget(创建按钮(rotate->parentWidget(), QStringLiteral("逆时针 90°"), 假, [this]()
    {
        m_参数.四分之一转 = (m_参数.四分之一转 + 3) % 4;
        标记已修改(); // 逆时针
    }));
    rotateButtons->addWidget(创建按钮(rotate->parentWidget(), QStringLiteral("顺时针 90°"), 假, [this]()
    {
        m_参数.四分之一转 = (m_参数.四分之一转 + 1) % 4;
        标记已修改(); // 顺时针
    }));
    rotateButtons->addWidget(创建按钮(rotate->parentWidget(), QStringLiteral("180°"), 假, [this]()
    {
        m_参数.四分之一转 = (m_参数.四分之一转 + 2) % 4;
        标记已修改(); // 180
    }));
    rotate->addLayout(rotateButtons); // 加入
    addSlider(rotate, QStringLiteral("校正角度"), -45, 45, m_参数.校正角度, 0.1, 1, [this](双精度 v)
    {
        m_参数.校正角度 = v;
        标记已修改();
    });
    rotate->addWidget(创建开关行(rotate->parentWidget(), QStringLiteral("水平翻转"), m_参数.水平翻转, [this](布尔 on)
    {
        m_参数.水平翻转 = on;
        标记已修改();
    }));
    rotate->addWidget(创建开关行(rotate->parentWidget(), QStringLiteral("垂直翻转"), m_参数.垂直翻转, [this](布尔 on)
    {
        m_参数.垂直翻转 = on;
        标记已修改();
    }));
    QVBoxLayout* crop = addSection(layout, QStringLiteral("裁剪")); // 裁剪
    // 只更新取景遮罩，不重新渲染（预览显示未裁剪的完整画面，导出时才裁切）
    自动 同步裁剪遮罩 = [this]()
    {
        如果(m_查看器)
        m_查看器->设置裁剪遮罩(m_参数.裁剪启用,
                      QRectF(m_参数.裁剪左, m_参数.裁剪上, m_参数.裁剪宽, m_参数.裁剪高));
    };
    crop->addWidget(创建开关行(crop->parentWidget(), QStringLiteral("启用裁剪"), m_参数.裁剪启用, [this, 同步裁剪遮罩](布尔 on)
    {
        m_参数.裁剪启用 = on; // 开关
        记录撤销点(); // 历史
        同步裁剪遮罩(); // 更新取景框
    }));
    // 裁剪滑块：拖动边缘时保持对边不动，逻辑与 ACR 一致
    自动 makeCropSlider = [&](常量 QString& label, 双精度 minimum, 双精度 maximum, 双精度 value,
                            常量 std::function<空类型(双精度)>& onChange)
    {
        滑块行组件 row = 创建滑块行(crop->parentWidget(), label, minimum, maximum,
                          value, 0.005, 3, onChange);
        crop->addWidget(row.widget);
        // 松开滑块后重建面板，刷新数值框与动态范围
        QObject::connect(row.slider, &QSlider::sliderReleased, this, [this]()
        {
            QTimer::singleShot(0, this, [this]() { 构建参数面板(); });
        });
        返回 row;
    };
    makeCropSlider(QStringLiteral("左边界"), 0.0, 1.0, m_参数.裁剪左, [this, 同步裁剪遮罩](双精度 v)
    {
        常量 双精度 right = m_参数.裁剪左 + m_参数.裁剪宽; // 固定右边界
        m_参数.裁剪左 = 钳制(v, 0.0, std::max(0.0, right - 0.02));
        m_参数.裁剪宽 = right - m_参数.裁剪左;
        m_参数.裁剪启用 = 真;
        记录撤销点();
        同步裁剪遮罩();
    });
    makeCropSlider(QStringLiteral("上边界"), 0.0, 1.0, m_参数.裁剪上, [this, 同步裁剪遮罩](双精度 v)
    {
        常量 双精度 bottom = m_参数.裁剪上 + m_参数.裁剪高; // 固定下边界
        m_参数.裁剪上 = 钳制(v, 0.0, std::max(0.0, bottom - 0.02));
        m_参数.裁剪高 = bottom - m_参数.裁剪上;
        m_参数.裁剪启用 = 真;
        记录撤销点();
        同步裁剪遮罩();
    });
    makeCropSlider(QStringLiteral("宽度"), 0.0, 1.0, m_参数.裁剪宽, [this, 同步裁剪遮罩](双精度 v)
    {
        m_参数.裁剪宽 = 钳制(v, 0.02, 1.0 - m_参数.裁剪左);
        m_参数.裁剪启用 = 真;
        记录撤销点();
        同步裁剪遮罩();
    });
    makeCropSlider(QStringLiteral("高度"), 0.0, 1.0, m_参数.裁剪高, [this, 同步裁剪遮罩](双精度 v)
    {
        m_参数.裁剪高 = 钳制(v, 0.02, 1.0 - m_参数.裁剪上);
        m_参数.裁剪启用 = 真;
        记录撤销点();
        同步裁剪遮罩();
    });
    // 常用比例
    QComboBox *aspectCombo = 新 QComboBox(crop->parentWidget()); // 比例
    aspectCombo->addItems({
        QStringLiteral("自由"), QStringLiteral("1:1 方形"), QStringLiteral("4:3"),
        QStringLiteral("3:2"), QStringLiteral("16:9"), QStringLiteral("5:4")
    }); // 选项
    静态 常量 双精度 ratios[6] = {0.0, 1.0, 4.0 / 3.0, 3.0 / 2.0, 16.0 / 9.0, 5.0 / 4.0}; // 比例表
    整数 currentRatio = 0; // 当前比例项
    对于(整数 i = 0;
    i < 6;
    ++i
    )
    如果(std::fabs(m_裁剪比例 - ratios[i]) < 1e-3)
    currentRatio = i;
    aspectCombo->setCurrentIndex(currentRatio); // 恢复选择
    crop->addWidget(aspectCombo); // 加入
    如果(m_查看器)
    m_查看器->设置裁剪比例(m_裁剪比例); // 同步比例锁
    connect(aspectCombo, QOverload<整数>::of(&QComboBox::currentIndexChanged), this,
            [this, aspectCombo, 同步裁剪遮罩](整数 index)
            {
                常量 双精度 ratio = ratios[index]; // 目标比例（0 = 自由）
                m_裁剪比例 = ratio; // 保存
                如果(m_查看器)
                m_查看器->设置裁剪比例(ratio); // 同步
                如果(index == 0) // 自由：保持现有框
                {
                    同步裁剪遮罩();
                    返回;
                }
                // 以当前中心为基准，生成能放下的最大比例框
                双精度 imageW = m_原图预览.isNull() ? 1.0 : m_原图预览.width();
                双精度 imageH = m_原图预览.isNull() ? 1.0 : m_原图预览.height();
                常量 双精度 k = ratio * imageH / std::max(1.0, imageW); // 归一化宽高比
                双精度 w = 0.9, h = w / k; // 先按宽
                如果(h > 0.9)
                {
                    h = 0.9;
                    w = h * k;
                }
                常量 双精度 cx = m_参数.裁剪左 + m_参数.裁剪宽 / 2.0; // 当前中心
                常量 双精度 cy = m_参数.裁剪上 + m_参数.裁剪高 / 2.0;
                m_参数.裁剪启用 = 真;
                m_参数.裁剪宽 = 钳制(w, 0.02, 1.0);
                m_参数.裁剪高 = 钳制(h, 0.02, 1.0);
                m_参数.裁剪左 = 钳制(cx - m_参数.裁剪宽 / 2.0, 0.0, 1.0 - m_参数.裁剪宽);
                m_参数.裁剪上 = 钳制(cy - m_参数.裁剪高 / 2.0, 0.0, 1.0 - m_参数.裁剪高);
                记录撤销点();
                同步裁剪遮罩();
                QTimer::singleShot(0, this, [this]() { 构建参数面板(); }); // 同步滑块
            });
    QVBoxLayout* resize = addSection(layout, QStringLiteral("输出尺寸")); // 尺寸
    resize->addWidget(创建开关行(resize->parentWidget(), QStringLiteral("启用输出缩放"), m_参数.缩放启用, [this](布尔 on)
    {
        m_参数.缩放启用 = on;
        标记已修改();
    }));
    resize->addWidget(创建按钮(resize->parentWidget(), QStringLiteral("设置输出尺寸…"), 假, [this]()
    {
        整数 w = m_参数.缩放宽 > 0 ? m_参数.缩放宽 : (m_原图预览.isNull() ? 0 : m_原图预览.width()); // 宽
        整数 h = m_参数.缩放高 > 0 ? m_参数.缩放高 : (m_原图预览.isNull() ? 0 : m_原图预览.height()); // 高
        布尔 keep = m_参数.缩放保持比例; // 比例
        QSize size = m_原图预览.isNull() ? QSize(1, 1) : m_原图预览.size(); // 源尺寸
        如果(显示缩放对话框(this, size, w, h, keep)) // 对话框
        {
            m_参数.缩放启用 = 真; // 启用
            m_参数.缩放宽 = w; // 宽
            m_参数.缩放高 = h; // 高
            m_参数.缩放保持比例 = keep; // 比例
            标记已修改(); // 刷新
        }
    }));
    resize->addWidget(创建下拉行(resize->parentWidget(), QStringLiteral("输出色彩空间"),
                            {
                                QStringLiteral("sRGB"), QStringLiteral("AdobeRGB"), QStringLiteral("ProPhoto"),
                                QStringLiteral("DisplayP3"), QStringLiteral("Rec2020")
                            },
                            0, [this](整数 index)
                            {
                                静态 常量 字符 * spaces[] = {"sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"}; // 空间
                                m_参数.色彩空间 = QString::fromLatin1(spaces[index]); // 设置
                                标记已修改(); // 刷新
                            }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 视觉页 -------------------------------------

// 视觉页
空类型 主窗口::构建视觉面板(QVBoxLayout* layout) // 视觉
{
    QVBoxLayout* cv = addSection(layout, QStringLiteral("计算机视觉工具")); // 分组
    cv->addWidget(创建开关行(cv->parentWidget(), QStringLiteral("启用视觉工具链"), m_参数.视觉工具启用, [this](布尔 on)
    {
        m_参数.视觉工具启用 = on;
        标记已修改();
    }));
    cv->addWidget(创建开关行(cv->parentWidget(), QStringLiteral("先灰度化"), m_参数.视觉先灰度, [this](布尔 on)
    {
        m_参数.视觉先灰度 = on;
        标记已修改();
    }));
    addSlider(cv, QStringLiteral("红权重"), 0, 10, m_参数.灰度红权重, 1, 0, [this](双精度 v)
    {
        m_参数.灰度红权重 = 整数(v);
        标记已修改();
    });
    addSlider(cv, QStringLiteral("绿权重"), 0, 10, m_参数.灰度绿权重, 1, 0, [this](双精度 v)
    {
        m_参数.灰度绿权重 = 整数(v);
        标记已修改();
    });
    addSlider(cv, QStringLiteral("蓝权重"), 0, 10, m_参数.灰度蓝权重, 1, 0, [this](双精度 v)
    {
        m_参数.灰度蓝权重 = 整数(v);
        标记已修改();
    });
    addSlider(cv, QStringLiteral("均值滤波半径"), 0, 10, m_参数.均值半径, 1, 0, [this](双精度 v)
    {
        m_参数.均值半径 = 整数(v);
        标记已修改();
    });
    addSlider(cv, QStringLiteral("伽马"), 0.2, 3.0, m_参数.视觉伽马, 0.01, 2, [this](双精度 v)
    {
        m_参数.视觉伽马 = v;
        标记已修改();
    });
    cv->addWidget(创建下拉行(cv->parentWidget(), QStringLiteral("函数变换"),
                        {
                            QStringLiteral("对数变换"), QStringLiteral("反色"), QStringLiteral("分段线性拉伸"),
                            QStringLiteral("色调分离"), QStringLiteral("伪彩色")
                        },
                        m_参数.视觉函数, [this](整数 index)
                        {
                            m_参数.视觉函数 = index;
                            标记已修改();
                        }));
    addSlider(cv, QStringLiteral("函数参数"), 0, 100, m_参数.视觉函数参数, 1, 0, [this](双精度 v)
    {
        m_参数.视觉函数参数 = 整数(v);
        标记已修改();
    });
    QVBoxLayout* face = addSection(layout, QStringLiteral("人脸")); // 人脸
    face->addWidget(创建开关行(face->parentWidget(), QStringLiteral("启用肤色人脸定位"), m_参数.人脸检测启用, [this](布尔 on)
    {
        m_参数.人脸检测启用 = on; // 设置
        如果(on)
        检测人脸(); // 立即检测
    }));
    face->addWidget(创建开关行(face->parentWidget(), QStringLiteral("人脸区域柔化提亮"), m_参数.人脸增强, [this](布尔 on)
    {
        m_参数.人脸增强 = on; // 设置
        如果(on && !m_参数.视觉工具启用) // 需要 CV
        m_参数.视觉工具启用 = 真; // 自动打开
        标记已修改(); // 刷新
    }));
    face->addWidget(创建按钮(face->parentWidget(), QStringLiteral("立即检测人脸"), 假, [this]()
    {
        检测人脸();
    }));
    face->addWidget(创建按钮(face->parentWidget(), QStringLiteral("清除人脸框"), 假, [this]()
    {
        m_人脸框.clear(); // 清空
        如果(m_查看器)
        m_查看器->设置人脸框(m_人脸框); // 更新视图
        更新信息(); // 更新信息
    }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 预设页 -------------------------------------

// 预设页
空类型 主窗口::构建预设面板(QVBoxLayout* layout) // 预设
{
    QVBoxLayout* preset = addSection(layout, QStringLiteral("风格预设")); // 分组
    QListWidget *list = 新 QListWidget(preset->parentWidget()); // 列表
    list->addItems(预设名称列表()); // 填充
    preset->addWidget(list); // 加入
    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item)
    {
        如果(item)
        按名称应用预设(item->text()); // 双击应用
    });
    preset->addWidget(创建按钮(preset->parentWidget(), QStringLiteral("应用选中预设"), 真, [this, list]()
    {
        如果(list->currentItem())
        按名称应用预设(list->currentItem()->text()); // 应用
    }));
    preset->addWidget(创建按钮(preset->parentWidget(), QStringLiteral("保存当前为预设…"), 假, [this]()
    {
        保存当前预设(); // 保存
    }));
    preset->addWidget(创建按钮(preset->parentWidget(), QStringLiteral("删除选中用户预设"), 假, [this, list]()
    {
        如果(!list->currentItem())
        返回; // 没有选中
        QString error; // 错误
        如果(!删除预设(list->currentItem()->text(), &error)) // 删除
        QMessageBox::information(this, QStringLiteral("预设"), error); // 提示
        否则 // 成功
        {
            QTimer::singleShot(0, this, [this]() { 构建参数面板(); });           // 延迟重建
            显示状态消息(QStringLiteral("预设已删除"));                            // 提示


        
        }
    }));
    QVBoxLayout* clipboard = addSection(layout, QStringLiteral("设置剪贴板")); // 剪贴板
    clipboard->addWidget(创建按钮(clipboard->parentWidget(), QStringLiteral("复制当前设置"), 假, [this]()
    {
        复制设置();
    }));
    clipboard->addWidget(创建按钮(clipboard->parentWidget(), QStringLiteral("粘贴设置"), 假, [this]()
    {
        粘贴设置();
    }));
    QVBoxLayout* 文件集合 = addSection(layout, QStringLiteral("预设文件")); // 文件
    文件集合->addWidget(创建按钮(文件集合->parentWidget(), QStringLiteral("从文件导入预设…"), 假, [this]()
    {
        常量 QString file = QFileDialog::getOpenFileName(this, QStringLiteral("导入预设"), QString(),
                                                       QStringLiteral("预设 (*.json);;所有文件 (*.*)")); // 选择
        如果(file.isEmpty())
        返回; // 取消
        QString name, error; // 名称/错误
        参数集合 params; // 参数
        如果(!导入预设文件(file, name, params, &error)) // 导入
        {
            QMessageBox::warning(this, QStringLiteral("导入预设"), error); // 失败
            返回; // 返回
        }
        应用参数(params); // 应用
        QString saveError; // 保存错误
        保存预设(name, params, &saveError); // 自动保存到用户预设
        QTimer::singleShot(0, this, [this]()
        {
            构建参数面板();
        }); // 延迟重建
        显示状态消息(QStringLiteral("已导入预设：") + name); // 提示
    }));
    文件集合->addWidget(创建按钮(文件集合->parentWidget(), QStringLiteral("导出当前预设…"), 假, [this]()
    {
        常量 QString file = QFileDialog::getSaveFileName(this, QStringLiteral("导出预设"), QStringLiteral("my_preset.json"),
                                                       QStringLiteral("预设 (*.json)")); // 选择
        如果(file.isEmpty())
        返回; // 取消
        QString error; // 错误
        如果(!导出预设文件(QStringLiteral("导出的预设"), m_参数, file, &error)) // 导出
        QMessageBox::warning(this, QStringLiteral("导出预设"), error); // 失败
        否则 // 成功
            显示状态消息(QStringLiteral("预设已导出")); // 提示
    }));
    layout->addStretch(1); // 弹簧
}

// 右侧面板
空类型 主窗口::构建右侧面板() // 右侧
{
    QVBoxLayout* layout = qobject_cast<QVBoxLayout*>(ui->curveHost->layout()); // 现有布局
    如果(!layout) // 没有
    {
        layout = 新
        QVBoxLayout(ui->curveHost); // 新建
        layout->setContentsMargins(0, 0, 0, 0); // 无边距
    }
    clearLayout(layout); // 清空
    QHBoxLayout *channels = 新 QHBoxLayout(); // 通道按钮行
    常量 QStringList channelNames = {
        QStringLiteral("RGB"), QStringLiteral("红"), QStringLiteral("绿"), QStringLiteral("蓝")
    }; // 名称
    QPushButton* buttons[4] = {空, 空, 空, 空}; // 按钮数组
    对于(整数 i = 0;
    i < 4;
    ++i
    ) // 创建
    {
        buttons[i] = 新
        QPushButton(channelNames[i], ui->curveHost); // 按钮
        buttons[i]->setCheckable(真); // 可选中
        buttons[i]->setChecked(i == 0); // 默认 RGB
        channels->addWidget(buttons[i]); // 加入
    }
    // 必须等四个按钮全部创建完再绑定信号，否则按值捕获的数组里会有空指针
    对于(整数 i = 0;
    i < 4;
    ++i
    ) // 绑定
    {
        connect(buttons[i], &QPushButton::clicked, this, [this, i, buttons]()
        {
            // 点击
            对于(整数 k = 0;
            k < 4;
            ++k
            )
            如果(buttons[k])
            buttons[k]->setChecked(k == i); // 单选（跳过空指针）
            如果(m_曲线)
            m_曲线->设置通道(i); // 切通道
        });
    }
    layout->addLayout(channels); // 加入
    m_曲线 = 新
    曲线编辑器(ui->curveHost); // 曲线编辑器
    m_曲线->设置曲线(m_参数.曲线); // 初始曲线
    layout->addWidget(m_曲线, 1); // 加入
    m_曲线->onCurveChanged = [this]()
    {
        // 曲线变化
        m_参数.曲线 = m_曲线->取曲线(); // 同步
        m_参数.曲线.enabled = 真; // 启用
        标记已修改(); // 刷新
    };
    QPushButton *resetCurve = 新 QPushButton(QStringLiteral("重置当前水平/通道"), ui->curveHost); // 重置
    layout->addWidget(resetCurve); // 加入
    connect(resetCurve, &QPushButton::clicked, this, [this]()
    {
        // 点击
        m_参数.曲线.恢复默认(); // 重置
        m_参数.曲线.enabled = 真; // 启用
        m_曲线->设置曲线(m_参数.曲线); // 同步
        标记已修改(); // 刷新
    });
}

// ------------------------------- 文件操作 -----------------------------------

// 打开文件对话框
空类型 主窗口::打开文件对话框() // 打开
{
    常量 QString start = 读取字符串设置(XuKeys::上次目录, QDir::homePath()); // 起始目录
    常量 QStringList 文件集合 = QFileDialog::getOpenFileNames(this, QStringLiteral("打开图片"), start, 打开文件过滤器()); // 选择
    如果(文件集合.isEmpty()) // 取消
    返回; // 返回
    写入设置(XuKeys::上次目录, QFileInfo(文件集合.first()).absolutePath()); // 记住目录
    追加文件(文件集合); // 追加
    打开路径(文件集合.first()); // 打开第一张
}

// 打开文件夹
空类型 主窗口::打开文件夹对话框() // 文件夹
{
    常量 QString start = 读取字符串设置(XuKeys::上次目录, QDir::homePath()); // 起始
    常量 QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("打开文件夹"), start); // 选择
    如果(dir.isEmpty()) // 取消
    返回; // 返回
    写入设置(XuKeys::上次目录, dir); // 记住
    常量 QDir 目录(dir); // 目录
    常量 QStringList filters = {
        QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
        QStringLiteral("*.bmp"), QStringLiteral("*.gif"), QStringLiteral("*.ico"),
        QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
        QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
        QStringLiteral("*.cr2"), QStringLiteral("*.cr3"), QStringLiteral("*.raf"),
        QStringLiteral("*.orf"), QStringLiteral("*.rw2"), QStringLiteral("*.pef")
    }; // 过滤
    QStringList 文件集合; // 结果
    对于(常量 QFileInfo & info: 目录.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
    文件集合 << info.absoluteFilePath(); // 加入
    如果(文件集合.isEmpty()) // 没有图片
    {
        QMessageBox::information(this, QStringLiteral("打开文件夹"), QStringLiteral("该文件夹里没有支持的图片")); // 提示
        返回; // 返回
    }
    追加文件(文件集合); // 追加
    打开路径(文件集合.first()); // 打开第一张
}

// 打开指定文件
空类型 主窗口::打开路径(常量 QString & path, 布尔 addToList) // 打开
{
    如果(path.isEmpty()) // 空路径
    返回; // 返回
    QString error; // 错误
    常量 QImage image = 载入图像(path, &error); // 读取
    如果(image.isNull()) // 失败
    {
        QMessageBox::warning(this, QStringLiteral("无法打开图片"),
                             QStringLiteral("%1\n\n%2").arg(path, error)); // 提示
        返回; // 返回
    }
    m_载入中 = 真; // 载入中
    ++m_渲染代次; // 作废旧渲染结果
    m_当前路径 = path; // 当前路径
    m_拍摄信息 = 读取拍摄信息(path); // EXIF
    m_原图预览 = XuImageOps::fitPreview(image, m_预览长边); // 原图预览
    m_引擎.设置源图(image); // 传给引擎
    // 换图时重置几何，保留调色参数
    m_参数.四分之一转 = 0; // 旋转
    m_参数.校正角度 = 0.0; // 校正
    m_参数.水平翻转 = 假; // 翻转
    m_参数.垂直翻转 = 假; // 翻转
    m_参数.裁剪启用 = 假; // 裁剪
    m_参数.裁剪左 = 0.0;
    m_参数.裁剪上 = 0.0;
    m_参数.裁剪宽 = 1.0;
    m_参数.裁剪高 = 1.0; // 裁剪
    m_裁剪比例 = 0.0; // 自由比例
    m_参数.缩放启用 = 假; // 缩放
    // 自动测光
    如果(读取布尔设置(XuKeys::自动曝光键, 假)) // 设置开启
    m_参数.曝光 = XuImageOps::estimateAutoExposureEv(m_原图预览); // 自动曝光
    // 文件名列表
    如果(addToList && !m_文件列表.contains(path)) // 需要加入
    {
        m_文件列表.append(path); // 追加
        m_当前序号 = m_文件列表.size() - 1; // 索引
    }
    否则 // 已在列表
    {
        m_当前序号 = m_文件列表.indexOf(path); // 查索引
        如果(m_当前序号 < 0) // 不在
        {
            m_文件列表.append(path);            // 追加
            m_当前序号 = m_文件列表.size() - 1; // 索引


        
        }
    }
    刷新胶片条(); // 刷新胶片条
    添加最近文件(path); // 记录最近
    m_查看器->设置原图(m_原图预览); // 对比原图
    m_查看器->设置图像(QImage()); // 先清空
    m_查看器->适应窗口(); // 适应
    m_人脸框.clear(); // 清人脸
    m_查看器->设置人脸框(m_人脸框); // 更新
    如果(m_参数.人脸检测启用) // 需要人脸
    检测人脸(); // 检测
    m_历史锚点 = m_参数; // 历史锚点
    m_撤销栈.clear(); // 清撤销
    m_重做栈.clear(); // 清重做
    更新信息(); // 信息
    更新标题(); // 标题
    m_载入中 = 假; // 结束载入
    安排渲染(真); // 立即渲染
}

// 打开列表中的图片
空类型 主窗口::打开索引(整数 index) // 打开索引
{
    如果(index < 0 || index >= m_文件列表.size()) // 越界
    返回; // 返回
    打开路径(m_文件列表[index], 假); // 打开
}

// 追加文件
空类型 主窗口::追加文件(常量 QStringList & 文件集合) // 追加
{
    对于(常量 QString & file: 文件集合) // 遍历
    {
        如果(QFileInfo(file).isDir()) // 目录
        {
            常量 QDir dir(file); // 目录
            常量 QStringList filters = {
                QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
                QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
                QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
                QStringLiteral("*.cr2"), QStringLiteral("*.raf"), QStringLiteral("*.orf")
            }; // 过滤
            对于(常量 QFileInfo & info: dir.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
            如果(!m_文件列表.contains(info.absoluteFilePath()))
            m_文件列表.append(info.absoluteFilePath()); // 追加
        }
        否则 如果(isSupportedImage(file) && !m_文件列表.contains(file)) // 支持的文件
        m_文件列表.append(file); // 追加
    }
    刷新胶片条(); // 刷新
}

// 刷新胶片条
空类型 主窗口::刷新胶片条() // 刷新
{
    如果(!m_胶片条) // 没有控件
    返回; // 返回
    常量 布尔 wasLoading = m_载入中; // 记录状态
    m_载入中 = 真; // 阻止回调
    m_胶片条->设置缩略图(m_文件列表); // 重建
    m_胶片条->安全设置当前项(m_当前序号); // 选中
    m_载入中 = wasLoading; // 恢复
}

// 从剪贴板粘贴
空类型 主窗口::从剪贴板粘贴() // 粘贴
{
    常量 QImage image = QApplication::clipboard()->image(); // 读图
    如果(image.isNull()) // 没有图片
    {
        QMessageBox::information(this, QStringLiteral("粘贴"), QStringLiteral("剪贴板里没有图片")); // 提示
        返回; // 返回
    }
    m_载入中 = 真; // 载入中
    m_当前路径.clear(); // 无路径
    m_拍摄信息 = 拍摄信息(); // 无 EXIF
    m_原图预览 = XuImageOps::fitPreview(image, m_预览长边); // 预览
    m_引擎.设置源图(image); // 源图
    m_参数.裁剪启用 = 假; // 重置裁剪
    m_参数.裁剪左 = 0.0;
    m_参数.裁剪上 = 0.0;
    m_参数.裁剪宽 = 1.0;
    m_参数.裁剪高 = 1.0;
    m_裁剪比例 = 0.0; // 自由比例
    m_人脸框.clear(); // 清人脸
    m_查看器->设置人脸框(m_人脸框); // 更新
    m_查看器->设置原图(m_原图预览); // 对比图
    m_查看器->适应窗口(); // 适应
    m_历史锚点 = m_参数; // 锚点
    m_撤销栈.clear(); // 清撤销
    m_重做栈.clear(); // 清重做
    m_载入中 = 假; // 完成
    更新信息(); // 信息
    更新标题(); // 标题
    安排渲染(真); // 渲染
}

// ------------------------------- 渲染 ---------------------------------------

// 安排渲染
空类型 主窗口::安排渲染(布尔 immediate) // 安排
{
    如果(m_引擎.源图().isNull()) // 没有源图
    返回; // 返回
    如果(immediate) // 立即
    立即渲染(); // 直接
    否则 // 防抖
    m_渲染防抖定时器.start(70); // 70ms
}

// 开始渲染
空类型 主窗口::立即渲染() // 立即渲染
{
    如果(m_引擎.源图().isNull()) // 没有图
    返回; // 返回
    如果(m_渲染中) // 正在渲染
    {
        m_待渲染 = 真; // 标记
        返回; // 返回
    }
    m_渲染中 = 真; // 标记
    m_活动代次 = ++m_渲染代次; // 代次
    参数集合 params = m_参数; // 复制参数
    // ACR 风格：裁剪时预览显示完整画面，裁剪框只作为取景遮罩，导出时才真正裁切
    params.裁剪启用 = 假;
    // 拖动滑块期间用半分辨率草稿，松开鼠标后再补一次全质量渲染
    整数 edge = m_预览长边; // 预览尺寸
    常量 布尔 拖动中 = QGuiApplication::mouseButtons() != Qt::NoButton; // 鼠标是否按下
    如果(拖动中 && edge > 1000) // 拖动中降采样
    {
        edge = std::max(900, edge / 2); // 半尺寸
        setProperty("xuDraftFrame", 真); // 记录草稿帧
    }
    否则 // 非拖动
        setProperty("xuDraftFrame", 假); // 清除草稿帧
    m_渲染监视器.setFuture(QtConcurrent::run([this, params, edge]() -> 渲染结果
    {
        // 后台渲染
        尝试 // 异常保护
        {
            返回 m_引擎.渲染(params, 真, edge); // 渲染


        
        }
        捕获(常量 std::exception & e) // 标准异常
        {
            渲染结果 result; // 结果
            result.note = QString::fromUtf8(e.what()); // 错误信息
            返回 result; // 返回
        }
        捕获(...) // 其它异常
        {
            渲染结果 result; // 结果
            result.note = QStringLiteral("渲染时发生未知错误"); // 信息
            返回 result; // 返回
        }
    }));
}

// 显示渲染结果
空类型 主窗口::显示渲染结果(常量 渲染结果 & result) // 显示
{
    如果(result.image.isNull()) // 渲染失败
    {
        如果(!result.note.isEmpty()) // 有信息
        显示状态消息(result.note, 真); // 提示
        返回; // 返回
    }
    m_查看器->设置图像(result.image); // 显示
    m_查看器->设置原图(m_原图预览); // 对比图
    m_查看器->设置对比开关(m_前后对比); // 分屏
    m_查看器->设置裁剪遮罩(m_参数.裁剪启用, QRectF(m_参数.裁剪左, m_参数.裁剪上, m_参数.裁剪宽, m_参数.裁剪高)); // 裁剪
    m_查看器->设置人脸框(m_人脸框); // 人脸
    如果(!property("xuDraftFrame").toBool()) // 草稿帧不算直方图
    更新直方图(result.image); // 直方图
    ui->statusRender->setText(QStringLiteral("%1 ms").arg(result.elapsedMs, 0, 'f', 1)); // 耗时
    如果(m_曲线)
    m_曲线->设置曲线(m_参数.曲线); // 同步曲线
}

// 更新直方图
空类型 主窗口::更新直方图(常量 QImage & image) // 直方图
{
    如果(!m_直方图 || image.isNull()) // 无效
    返回; // 返回
    m_直方图->setData(XuImageOps::histogram(image)); // 计算并设置
}

// ------------------------------- 历史 ---------------------------------------

// 记录撤销点（带 500ms 合并，避免拖动滑块产生上百条历史）
空类型 主窗口::记录撤销点() // 记录
{
    如果(!m_撤销计时.isValid() || m_撤销计时.elapsed() > 500) // 新的一次操作
    {
        m_撤销栈.append(m_历史锚点); // 压入改动前状态
        当(m_撤销栈.size() > m_最大撤销) // 限制
        m_撤销栈.removeFirst(); // 删除最旧
        m_重做栈.clear(); // 清重做
    }
    m_撤销计时.restart(); // 重置计时
    m_历史锚点 = m_参数; // 更新锚点
}

// 参数变化入口
空类型 主窗口::标记已修改(常量 字符 *) // 变化
{
    记录撤销点(); // 历史
    安排渲染(); // 渲染
    更新信息(); // 信息（胶片名等）
}

// 撤销
空类型 主窗口::undo() // 撤销
{
    如果(m_撤销栈.isEmpty()) // 没有历史
    返回; // 返回
    m_重做栈.append(m_参数); // 当前存入重做
    m_参数 = m_撤销栈.takeLast(); // 取上一个
    m_历史锚点 = m_参数; // 锚点
    m_撤销计时.restart(); // 计时
    QTimer::singleShot(0, this, [this]()
    {
        构建参数面板();
    }); // 下一轮事件循环重建，避免删除正在发信号的控件
    安排渲染(真); // 渲染
    显示状态消息(QStringLiteral("已撤销")); // 提示
}

// 重做
空类型 主窗口::redo() // 重做
{
    如果(m_重做栈.isEmpty()) // 没有
    返回; // 返回
    m_撤销栈.append(m_参数); // 当前存入撤销
    m_参数 = m_重做栈.takeLast(); // 取重做
    m_历史锚点 = m_参数; // 锚点
    m_撤销计时.restart(); // 计时
    QTimer::singleShot(0, this, [this]()
    {
        构建参数面板();
    }); // 延迟重建
    安排渲染(真); // 渲染
    显示状态消息(QStringLiteral("已重做")); // 提示
}

// 应用一组参数
空类型 主窗口::应用参数(常量 参数集合 & params, 布尔 remember) // 应用
{
    如果(remember) // 记录
    {
        m_撤销栈.append(m_历史锚点); // 旧状态
        当(m_撤销栈.size() > m_最大撤销)
        m_撤销栈.removeFirst(); // 限制
        m_重做栈.clear(); // 清重做
    }
    m_参数 = params; // 设置
    m_历史锚点 = m_参数; // 锚点
    QTimer::singleShot(0, this, [this]()
    {
        构建参数面板();
    }); // 延迟重建，避免在回调中删除自身
    安排渲染(真); // 渲染
    更新信息(); // 信息
}

// 重置
空类型 主窗口::重置全部() // 重置
{
    应用参数(参数集合()); // 默认参数
    m_人脸框.clear(); // 清人脸
    如果(m_查看器)
    m_查看器->设置人脸框(m_人脸框); // 更新
    显示状态消息(QStringLiteral("已重置全部调整")); // 提示
}

// ------------------------------- 导出 ---------------------------------------

// 导出对话框
空类型 主窗口::快速导出() // 导出
{
    如果(m_引擎.源图().isNull()) // 没有图
    {
        QMessageBox::information(this, QStringLiteral("导出"), QStringLiteral("请先打开一张图片")); // 提示
        返回; // 返回
    }
    导出选项 options; // 选项
    options.format = 读取字符串设置(XuKeys::ExportFormat, QStringLiteral("jpg")); // 格式
    options.质量 = 读取整数设置(XuKeys::ExportQuality, 95); // 质量
    options.目录 = 读取字符串设置(XuKeys::导出目录, QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport")); // 目录
    options.模板 = 读取字符串设置(XuKeys::导出模板, QStringLiteral("%name%_%film%")); // 模板
    options.width = m_引擎.源图().width(); // 宽
    options.height = m_引擎.源图().height(); // 高
    如果(!显示导出对话框(this, m_引擎.源图().size(), options)) // 对话框
    返回; // 取消
    常量 胶片资料 * 胶片 = 查找胶片(m_参数.胶片型号); // 胶片
    常量 相纸资料 * 相纸 = 查找相纸(m_参数.相纸型号); // 相纸
    常量 QString path = 构建导出路径(options.目录, m_当前路径,
                             options.模板,
                             胶片 ? 胶片->nameEn : QStringLiteral("digital"),
                             相纸 ? 相纸->nameEn : QStringLiteral("paper"),
                             std::max(0, m_当前序号), options.format); // 路径
    如果(导出到文件(path, options.format, options.质量, options.includeWatermark,
             options.resize ? options.width : 0, options.resize ? options.height : 0,
             options.sixteenBit)) // 导出
    {
        如果(options.exportLut) // 同时导出 LUT
        {
            QString lutError; // 错误
            常量 QString lutPath = QFileInfo(path).absolutePath() + QStringLiteral("/") + QFileInfo(path).
                completeBaseName() + QStringLiteral(".cube"); // LUT 路径
            如果(xuExportCubeLut(m_参数, lutPath, 33, &lutError)) // 导出
            显示状态消息(QStringLiteral("已导出：") + path + QStringLiteral(" 与 ") + QFileInfo(lutPath).fileName()); // 提示
            否则 // 失败
                显示状态消息(QStringLiteral("图片已导出，但 LUT 失败：") + lutError, 真); // 提示
        }
        否则 // 只导出图片
            显示状态消息(QStringLiteral("已导出：") + path); // 提示
    }
}

// 保存
空类型 主窗口::保存图像对话框(布尔 saveAs) // 保存
{
    如果(m_引擎.源图().isNull()) // 没有图
    {
        QMessageBox::information(this, QStringLiteral("保存"), QStringLiteral("请先打开一张图片")); // 提示
        返回; // 返回
    }
    QString defaultPath; // 默认路径
    如果(!m_当前路径.isEmpty() && !saveAs) // 当前路径
    defaultPath = QFileInfo(m_当前路径).absolutePath() + QStringLiteral("/_xu/") + QFileInfo(m_当前路径).completeBaseName() +
        QStringLiteral("_edit.jpg"); // 生成
    否则 // 另存
        defaultPath = 读取字符串设置(XuKeys::导出目录, QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport")) +
            QStringLiteral("/") + (m_当前路径.isEmpty() ? QStringLiteral("untitled") : QFileInfo(m_当前路径).completeBaseName())
            + QStringLiteral("_edit.jpg"); // 生成
    常量 QString path = QFileDialog::getSaveFileName(this, QStringLiteral("保存图片"), defaultPath, 保存文件过滤器()); // 选择
    如果(path.isEmpty()) // 取消
    返回; // 返回
    常量 QString format = QFileInfo(path).suffix().toLower(); // 格式
    如果(导出到文件(path, format, m_参数.导出质量, 真, 0, 0)) // 保存
    显示状态消息(QStringLiteral("已保存：") + path); // 提示
}

// 实际导出
布尔 主窗口::导出到文件(常量 QString & path, 常量 QString & format, 整数 质量,
              布尔 includeWatermark, 整数 resizeW, 整数 resizeH, 布尔 sixteenBit)
{
    如果(m_引擎.源图().isNull()) // 没图
    返回 假; // 失败
    QApplication::setOverrideCursor(Qt::WaitCursor); // 等待光标
    参数集合 params = m_参数; // 复制
    如果(!includeWatermark) // 不加水印
    params.水印启用 = 假; // 关闭
    如果(resizeW > 0 && resizeH > 0) // 缩放
    {
        params.缩放启用 = 真; // 开启
        params.缩放宽 = resizeW; // 宽
        params.缩放高 = resizeH; // 高
        params.缩放保持比例 = 假; // 精确尺寸
    }
    QImage full; // 全尺寸图
    尝试 // 异常保护
    {
        full = 渲染引擎::渲染流水线(m_引擎.源图(), params, 假); // 渲染


    
    }
    捕获(...) // 异常
    {
        QApplication::restoreOverrideCursor(); // 恢复光标
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("渲染时发生错误")); // 提示
        返回 假; // 失败
    }
    QString error; // 错误
    常量 布尔 ok = 保存图像(full, path, 质量, &error, sixteenBit && format.startsWith(QStringLiteral("tif")),
                    m_参数.导出保留信息); // 保存
    如果(ok && m_参数.导出保留信息
        && (format == QStringLiteral("jpg") || format == QStringLiteral("jpeg"))) // 需要保留拍摄信息
    {
        QString exifError; // EXIF 错误
        如果(!嵌入EXIF(path, m_当前路径, &exifError)) // 复制 EXIF
        显示状态消息(QStringLiteral("EXIF 写入失败：") + exifError, 真); // 提示
    }
    QApplication::restoreOverrideCursor(); // 恢复光标
    如果(!ok) // 失败
    QMessageBox::warning(this, QStringLiteral("导出失败"), error); // 提示
    返回 ok; // 返回
}

// 批处理
空类型 主窗口::显示批处理窗口() // 批处理
{
    显示批处理对话框(this, m_文件列表, m_参数); // 打开对话框
}

// ------------------------------- 主题与设置 ---------------------------------

// 应用主题
空类型 主窗口::应用主题() // 主题
{
    常量 界面主题 & theme = 取界面主题(m_主题序号); // 取主题
    qApp->setStyleSheet(构建样式表(theme, m_玻璃不透明度)); // 全局样式
    QPalette palette = qApp->palette(); // 调色板
    palette.setColor(QPalette::WindowText, theme.text); // 窗口文字
    palette.setColor(QPalette::Text, theme.text); // 文本
    palette.setColor(QPalette::ButtonText, theme.text); // 按钮文字
    palette.setColor(QPalette::Base, theme.input); // 输入背景
    palette.setColor(QPalette::Window, Qt::transparent); // 窗口透明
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
    card.setAlpha(钳制整数(theme.well.alpha() * m_玻璃不透明度 / 100, 22, 255)); // 跟随透明度
    对于(QFrame * frame: findChildren<QFrame*>()) // 所有框架
    如果(frame->objectName() == QStringLiteral("sectionBox")) // 参数卡片
    static_cast<玻璃分组框*>(frame)->设置配色(card, theme.panelBorder, theme.titleText); // 套用主题
    // 主窗口
    XuGlass::applyBlur(this, theme.blurTint, m_模糊启用, theme.dark); // 系统模糊
    XuGlass::applyRoundedCorners(this); // 圆角
    XuGlass::removeSystemBorder(this); // 去边框
    // 已经打开的对话框也立即换色，保持不透明，避免出现半透明残影
    对于(QWidget * widget: qApp->topLevelWidgets()) // 所有顶层窗口
    {
        如果(!widget || widget == this || !widget->isVisible()) // 跳过自身/未显示
        继续; // 下一个
        如果(!qobject_cast<QDialog*>(widget) && !qobject_cast<QMainWindow*>(widget)) // 只处理窗口
        继续; // 下一个
        widget->setAttribute(Qt::WA_TranslucentBackground, 假); // 关闭透明背景
        QPalette dialogPalette = widget->palette(); // 调色板
        QColor background = theme.dialog; // 对话框底色
        background.setAlpha(255); // 强制不透明
        dialogPalette.setColor(QPalette::Window, background); // 窗口底色
        widget->setPalette(dialogPalette); // 应用
        widget->update(); // 重绘
    }
    如果(m_查看器)
    m_查看器->update(); // 重绘
    如果(m_直方图)
    m_直方图->update(); // 重绘
    如果(m_曲线)
    m_曲线->update(); // 重绘
}

// 应用预览与线程等设置
空类型 主窗口::应用预览设置() // 设置
{
    m_主题序号 = 钳制整数(读取整数设置(XuKeys::主题, 0), 0, 整数(界面主题列表().size()) - 1); // 主题
    m_模糊启用 = 读取布尔设置(XuKeys::模糊启用键, 真); // 模糊
    m_玻璃不透明度 = 钳制整数(读取整数设置(XuKeys::玻璃透明度键, 88), 15, 100); // 透明度
    m_预览长边 = 钳制整数(读取整数设置(XuKeys::预览长边键, 1600), 600, 3600); // 预览
    m_最大撤销 = 钳制整数(读取整数设置(XuKeys::最大撤销键, 80), 10, 300); // 撤销
    常量 整数 threads = 钳制整数(读取整数设置(XuKeys::线程数, 硬件线程数()), 1, 硬件线程数() * 2); // 线程
    QThreadPool::globalInstance()->setMaxThreadCount(threads); // 设置线程池
    ui->statusBackend->setText(QStringLiteral("SIMD · %1 线程").arg(threads)); // 状态栏
    应用主题(); // 主题
    如果(m_直方图)
    m_直方图->设置剪切提示(读取布尔设置(XuKeys::显示剪切键, 真)); // 剪切
    如果(!m_原图预览.isNull()) // 有图时
    安排渲染(真); // 重新渲染
}

// ------------------------------- 工具 ---------------------------------------

// 更新信息
空类型 主窗口::更新信息() // 信息
{
    QString info; // 内容
    如果(m_引擎.源图().isNull()) // 没有图
    {
        info = QStringLiteral("等待载入照片…"); // 空状态
    }
    否则 // 有图
    {
        常量 QImage & image = m_引擎.源图()
;                                                                                                                        // 源图
        info += QStringLiteral("<b>%1</b><br>").arg(QFileInfo(m_当前路径).fileName().isEmpty()
                                                        ? QStringLiteral("剪贴板图像")
                                                        : QFileInfo(m_当前路径).fileName()); // 文件名
        info += QStringLiteral("尺寸：%1 × %2<br>").arg(image.width()).arg(image.height())
;                                                                        // 尺寸
        info += QStringLiteral("胶片：%1　相纸：%2<br>").arg(filmNameOf(m_参数.胶片型号), paperNameOf(m_参数.相纸型号))
;                                           // 胶片
        如果(!m_拍摄信息.isEmpty()) // EXIF
        info += QStringLiteral("拍摄：%1<br>").arg(m_拍摄信息.summary().toHtmlEscaped())
;                                                                          // 摘要
        如果(m_参数.人脸检测启用) // 人脸
        info += QStringLiteral("人脸：检测到 %1 个<br>").arg(m_人脸框.size())
;                                                                                     // 数量
        info += QStringLiteral("输出：%1<br>").arg(m_参数.色彩空间.toHtmlEscaped())
;                                                                               // 色彩空间


    
    }
    ui->infoLabel->setText(info); // 设置
}

// 更新标题
空类型 主窗口::更新标题() // 标题
{
    常量 QString name = m_当前路径.isEmpty() ? QStringLiteral("未命名") : QFileInfo(m_当前路径).fileName(); // 名称
    setWindowTitle(name + QStringLiteral(" — 光影工坊 XuVision Studio")); // 标题
}

// 状态提示
空类型 主窗口::显示状态消息(常量 QString & message, 布尔 error) // 提示
{
    ui->statusInfo->setText(message); // 状态栏
    ui->statusInfo->setStyleSheet(error ? QStringLiteral("color:#ff8080;") : QString()); // 错误色
    写日志(message); // 日志
}

// 人脸检测
空类型 主窗口::检测人脸() // 人脸
{
    如果(m_原图预览.isNull()) // 没有图
    {
        显示状态消息(QStringLiteral("请先打开照片"), 真); // 提示
        返回; // 返回
    }
    人脸定位器 finder; // 检测器
    常量 人脸检测结果 result = finder.detect(m_原图预览); // 检测
    m_人脸框 = result.faces; // 结果
    如果(m_查看器)
    m_查看器->设置人脸框(m_人脸框); // 显示
    更新信息(); // 信息
    显示状态消息(QStringLiteral("人脸定位：%1 个").arg(m_人脸框.size())); // 提示
}

// 白平衡吸管
空类型 主窗口::拾取白平衡(常量 QPointF & unit) // 取色
{
    如果(m_原图预览.isNull()) // 没有图
    返回; // 返回
    常量 整数 x = 钳制整数(整数(unit.x() * m_原图预览.width()), 0, m_原图预览.width() - 1); // x
    常量 整数 y = 钳制整数(整数(unit.y() * m_原图预览.height()), 0, m_原图预览.height() - 1); // y
    长整型 长整型 r = 0, g = 0, b = 0; // 累加
    整数 count = 0; // 计数
    对于(整数 dy = -2;
    dy <= 2;
    ++dy
    ) // 5×5
    {
        常量 整数 yy = 钳制整数(y + dy, 0, m_原图预览.height() - 1); // y
        常量 QRgb * line = reinterpret_cast<常量QRgb*>(m_原图预览.constScanLine(yy)); // 行
        对于(整数 dx = -2;
        dx <= 2;
        ++dx
        ) // 列
        {
            常量 整数 xx = 钳制整数(x + dx, 0, m_原图预览.width() - 1); // x
            r += qRed(line[xx]);
            g += qGreen(line[xx]);
            b += qBlue(line[xx]);
            ++count; // 累加
        }
    }
    如果(count == 0) // 无样本
    返回; // 返回
    常量 双精度 avgR = std::max(1.0, 双精度(r) / count); // 平均红
    常量 双精度 avgG = std::max(1.0, 双精度(g) / count); // 平均绿
    常量 双精度 avgB = std::max(1.0, 双精度(b) / count); // 平均蓝
    常量 双精度 gray = (avgR + avgG + avgB) / 3.0; // 目标灰
    m_参数.白平衡红偏移 = 钳制(100.0 * std::log(gray / avgR), -100.0, 100.0); // 红偏移
    m_参数.白平衡绿偏移 = 钳制(100.0 * std::log(gray / avgG), -100.0, 100.0); // 绿偏移
    m_参数.白平衡蓝偏移 = 钳制(100.0 * std::log(gray / avgB), -100.0, 100.0); // 蓝偏移
    m_参数.白平衡启用 = 真; // 启用
    m_白平衡取色中 = 假; // 退出取色
    m_查看器->setCursor(Qt::ArrowCursor); // 恢复光标
    标记已修改(); // 刷新
    // 把取样结果同步回手调区域
    QTimer::singleShot(0, this, [this]() { 构建参数面板(); });
    显示状态消息(QStringLiteral("白平衡已按取样点校正")); // 提示
}

// 自动白平衡
空类型 主窗口::自动白平衡() // 自动白平衡
{
    如果(m_原图预览.isNull()) // 没有图
    返回; // 返回
    双精度 gainR = 1.0, gainG = 1.0, gainB = 1.0; // 增益
    XuImageOps::estimateGrayWorld(m_原图预览, gainR, gainG, gainB); // 估计
    m_参数.白平衡红偏移 = 钳制(100.0 * std::log(gainR), -100.0, 100.0); // 红
    m_参数.白平衡绿偏移 = 钳制(100.0 * std::log(gainG), -100.0, 100.0); // 绿
    m_参数.白平衡蓝偏移 = 钳制(100.0 * std::log(gainB), -100.0, 100.0); // 蓝
    m_参数.白平衡启用 = 真; // 启用
    m_参数.色温 = 6500.0; // 中性色温
    m_参数.色调 = 0.0; // 中性色调
    标记已修改(); // 刷新
    // 把自动白平衡结果同步回手调区域
    QTimer::singleShot(0, this, [this]() { 构建参数面板(); });
    显示状态消息(QStringLiteral("自动白平衡完成")); // 提示
}

// 自动曝光
空类型 主窗口::自动测光() // 自动曝光
{
    如果(m_原图预览.isNull()) // 没有图
    返回; // 返回
    常量 双精度 ev = XuImageOps::estimateAutoExposureEv(m_原图预览); // 计算
    m_参数.曝光 = ev; // 设置
    标记已修改(); // 刷新
    // 把自动测光结果同步回手调区域
    QTimer::singleShot(0, this, [this]() { 构建参数面板(); });
    显示状态消息(QStringLiteral("自动曝光：%1 EV").arg(ev, 0, 'f', 2)); // 提示
}

// 前后对比
空类型 主窗口::切换前后对比() // 对比
{
    m_前后对比 = !m_前后对比; // 切换
    如果(m_查看器) // 有查看器
    {
        m_查看器->设置对比开关(m_前后对比); // 分屏
        m_查看器->设置原图(m_原图预览); // 原图
    }
    如果(ui->actionCompare->isChecked() != m_前后对比) // 同步菜单
    ui->actionCompare->setChecked(m_前后对比); // 设置
    显示状态消息(m_前后对比
               ? QStringLiteral("前后对比已开启：左侧原图 / 右侧效果")
               : QStringLiteral("前后对比已关闭")); // 提示
}

// 应用预设
空类型 主窗口::按名称应用预设(常量 QString & name) // 预设
{
    布尔 found = 假; // 是否找到
    常量 参数集合 params = 按名称取预设(name, &found); // 读取
    如果(!found) // 没找到
    {
        QMessageBox::information(this, QStringLiteral("预设"), QStringLiteral("找不到该预设")); // 提示
        返回; // 返回
    }
    应用参数(params); // 应用
    显示状态消息(QStringLiteral("已应用预设：") + name); // 提示
}

// 保存预设
空类型 主窗口::保存当前预设() // 保存
{
    布尔 ok = 假; // 输入结果
    常量 QString name = QInputDialog::getText(this, QStringLiteral("保存预设"),
                                            QStringLiteral("预设名称："), QLineEdit::Normal,
                                            QStringLiteral("我的风格"), &ok); // 输入
    如果(!ok || name.trimmed().isEmpty()) // 取消
    返回; // 返回
    QString error; // 错误
    如果(!保存预设(name.trimmed(), m_参数, &error)) // 保存
    {
        QMessageBox::warning(this, QStringLiteral("保存预设"), error); // 失败
        返回; // 返回
    }
    QTimer::singleShot(0, this, [this]()
    {
        构建参数面板();
    }); // 下一轮事件循环刷新列表
    显示状态消息(QStringLiteral("预设已保存：") + name); // 提示
}

// 复制设置
空类型 主窗口::复制设置() // 复制
{
    m_剪贴板参数 = m_参数; // 保存
    m_有剪贴板 = 真; // 有效
    显示状态消息(QStringLiteral("已复制当前调整设置")); // 提示
}

// 粘贴设置
空类型 主窗口::粘贴设置() // 粘贴
{
    如果(!m_有剪贴板) // 没有
    {
        显示状态消息(QStringLiteral("设置剪贴板为空"), 真); // 提示
        返回; // 返回
    }
    参数集合 params = m_剪贴板参数; // 读取
    // 保留当前几何
    params.四分之一转 = m_参数.四分之一转; // 旋转
    params.校正角度 = m_参数.校正角度; // 校正
    params.水平翻转 = m_参数.水平翻转; // 翻转
    params.垂直翻转 = m_参数.垂直翻转; // 翻转
    params.裁剪启用 = m_参数.裁剪启用; // 裁剪
    params.裁剪左 = m_参数.裁剪左;
    params.裁剪上 = m_参数.裁剪上; // 裁剪
    params.裁剪宽 = m_参数.裁剪宽;
    params.裁剪高 = m_参数.裁剪高; // 裁剪
    params.缩放启用 = m_参数.缩放启用; // 缩放
    params.缩放宽 = m_参数.缩放宽; // 宽
    params.缩放高 = m_参数.缩放高; // 高
    应用参数(params); // 应用
    显示状态消息(QStringLiteral("已粘贴调整设置")); // 提示
}

// ------------------------------- 事件 ---------------------------------------

// 事件过滤：标题栏拖动
布尔 主窗口::eventFilter(QObject* watched, QEvent* event) // 过滤
{
    静态 QPoint dragOffset; // 拖动偏移
    静态 布尔 dragging = 假; // 拖动中
    // 顶层窗口：主窗口保留玻璃效果，对话框/消息框保持不透明，避免半透明残影
    如果(event->type() == QEvent::Polish || event->type() == QEvent::Show) // 窗口生命周期
    {
        QWidget* widget = qobject_cast<QWidget*>(watched); // 转控件
        如果(widget && widget != this && widget->isWindow() // 是独立窗口
            && (qobject_cast<QDialog*>(widget) || qobject_cast<QMainWindow*>(widget))) // 只处理对话框/其它主窗口
        {
            widget->setAttribute(Qt::WA_TranslucentBackground, 假); // 关闭透明背景
            widget->setAttribute(Qt::WA_NoSystemBackground, 假); // 允许擦除背景
            常量 界面主题 & theme = 取界面主题(m_主题序号); // 当前主题
            QPalette dialogPalette = widget->palette(); // 调色板
            QColor background = theme.dialog; // 对话框底色
            background.setAlpha(255); // 强制不透明
            dialogPalette.setColor(QPalette::Window, background); // 窗口底色
            widget->setPalette(dialogPalette); // 应用
            widget->update(); // 重绘
        }
    }
    如果(event->type() == QEvent::MouseButtonRelease && property("xuDraftFrame").toBool()) // 拖动结束
    {
        setProperty("xuDraftFrame", 假); // 清除草稿标记
        QTimer::singleShot(0, this, [this]() { 安排渲染(真); }); // 补一次全质量渲染
    }
    如果(watched == ui->titleBar) // 标题栏
    {
        如果(event->type() == QEvent::MouseButtonPress) // 按下
        {
            QMouseEvent* mouse = static_cast<QMouseEvent*>(event); // 鼠标
            如果(mouse->button() == Qt::LeftButton) // 左键
            {
                如果(isMaximized()) // 最大化时
                {
                    常量 双精度 ratio = mouse->position().x() / std::max(1, width()); // 比例
                    showNormal(); // 还原
                    常量 整数 newX = 整数(xuPointerGlobalPos(mouse).x() - width() * ratio); // 新 x
                    move(newX, 整数(xuPointerGlobalPos(mouse).y() - 20)); // 移动
                }
                dragOffset = xuPointerGlobalPos(mouse).toPoint() - frameGeometry().topLeft(); // 偏移
                dragging = 真; // 标记
            }
        }
        否则 如果(event->type() == QEvent::MouseMove) // 移动
        {
            如果(dragging) // 拖动中
            {
                QMouseEvent* mouse = static_cast<QMouseEvent*>(event); // 鼠标
                move(xuPointerGlobalPos(mouse).toPoint() - dragOffset); // 移动窗口
            }
        }
        否则 如果(event->type() == QEvent::MouseButtonRelease) // 松开
        {
            dragging = 假; // 结束
        }
        否则 如果(event->type() == QEvent::MouseButtonDblClick) // 双击
        {
            如果(isMaximized())
            showNormal();
            否则 showMaximized(); // 切换
        }
    }
    返回 QMainWindow::eventFilter(watched, event); // 基类
}

// 无边框缩放
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)                                     // Qt6：qintptr 版本
布尔 主窗口::nativeEvent(常量 QByteArray & eventType, 空类型* message, qintptr* result)
#else                                                                            // Qt5：Windows 上为 long*
布尔 主窗口::nativeEvent(常量 QByteArray & eventType, 空类型* message, 长整型* result)
#endif                                                                           // 结束版本判断
{
#ifdef Q_OS_WIN                              // Windows
    如果(eventType == "windows_generic_MSG") // Windows 消息
    {
        MSG* msg = static_cast<MSG*>(message); // 消息
        如果(msg->message == WM_NCHITTEST && !isMaximized()) // 命中测试
        {
            RECT rc; // 原生窗口矩形（物理像素）
            GetWindowRect(msg->hwnd, &rc); // 取真实窗口范围
            常量 双精度 dpr = devicePixelRatioF() > 0.0 ? devicePixelRatioF() : 1.0; // 屏幕缩放
            常量 整数 border = std::max(6, 整数(std::lround(8.0 * dpr))); // 边框宽度（物理像素）
            常量 整数 x = GET_X_LPARAM(msg->lParam); // 全局 x
            常量 整数 y = GET_Y_LPARAM(msg->lParam); // 全局 y
            常量 布尔 left = x >= rc.left && x < rc.left + border; // 左
            常量 布尔 right = x < rc.right && x >= rc.right - border; // 右
            常量 布尔 top = y >= rc.top && y < rc.top + border; // 上
            常量 布尔 bottom = y < rc.bottom && y >= rc.bottom - border; // 下
            如果(top && left)
            {
                *result = HTTOPLEFT;
                返回 真;
            } // 左上
            如果(top && right)
            {
                *result = HTTOPRIGHT;
                返回 真;
            } // 右上
            如果(bottom && left)
            {
                *result = HTBOTTOMLEFT;
                返回 真;
            } // 左下
            如果(bottom && right)
            {
                *result = HTBOTTOMRIGHT;
                返回 真;
            } // 右下
            如果(left)
            {
                *result = HTLEFT;
                返回 真;
            } // 左
            如果(right)
            {
                *result = HTRIGHT;
                返回 真;
            } // 右
            如果(top)
            {
                *result = HTTOP;
                返回 真;
            } // 上
            如果(bottom)
            {
                *result = HTBOTTOM;
                返回 真;
            } // 下
        }
    }
#endif                                                         // 结束
    返回 QMainWindow::nativeEvent(eventType, message, result); // 基类
}

// 关闭
空类型 主窗口::closeEvent(QCloseEvent* event) // 关闭
{
    如果(m_渲染监视器.isRunning()) // 正在渲染
    m_渲染监视器.waitForFinished(); // 等它结束
    全局设置().setValue(QLatin1String(XuKeys::窗口几何), saveGeometry()); // 保存几何
    全局设置().sync(); // 立即写入
    event->accept(); // 接受
}

// 拖入
空类型 主窗口::dragEnterEvent(QDragEnterEvent* event) // 拖入
{
    如果(event->mimeData()->hasUrls()) // 有 URL
    {
        对于(常量 QUrl & url: event->mimeData()->urls()) // 遍历
        {
            如果(url.isLocalFile() && (isSupportedImage(url.toLocalFile()) || QFileInfo(url.toLocalFile()).isDir())) // 支持
            {
                event->acceptProposedAction(); // 接受
                返回; // 返回
            }
        }
    }
    event->ignore(); // 忽略
}

// 放下
空类型 主窗口::dropEvent(QDropEvent* event) // 放下
{
    QStringList 文件集合; // 文件
    对于(常量 QUrl & url: event->mimeData()->urls()) // 遍历
    {
        如果(!url.isLocalFile()) // 非本地
        继续; // 跳过
        常量 QString path = url.toLocalFile(); // 路径
        如果(QFileInfo(path).isDir()) // 文件夹
        {
            常量 QDir dir(path); // 目录
            常量 QStringList filters = {
                QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
                QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
                QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
                QStringLiteral("*.cr2"), QStringLiteral("*.raf"), QStringLiteral("*.orf")
            }; // 过滤
            对于(常量 QFileInfo & info: dir.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
            文件集合 << info.absoluteFilePath(); // 加入
        }
        否则 如果(isSupportedImage(path)) // 图片
        文件集合
            << path; // 加入
    }
    如果(文件集合.isEmpty()) // 没有
    {
        event->ignore(); // 忽略
        返回; // 返回
    }
    追加文件(文件集合); // 追加
    打开路径(文件集合.first()); // 打开第一张
    event->acceptProposedAction(); // 接受
}

// 状态变化
空类型 主窗口::changeEvent(QEvent* event) // 状态
{
    QMainWindow::changeEvent(event); // 基类
    如果(event->type() == QEvent::WindowStateChange) // 窗口状态
    {
        ui->btnMax->setText(isMaximized() ? QStringLiteral("❐") : QStringLiteral("□")); // 按钮图标
    }
}