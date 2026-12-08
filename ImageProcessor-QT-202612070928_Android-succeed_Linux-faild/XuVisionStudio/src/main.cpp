// -----------------------------------------------------------------------------
// main.cpp —— 程序入口
// 作者：徐某
// 说明：初始化应用元信息、静态插件、字体与日志；支持：
//       --screenshot <png> [图片]   生成界面截图（用于文档）
//       --self-test <图片> <输出>   无界面自检渲染（用于自动化验证）
// -----------------------------------------------------------------------------
#include "xu_common.h"                                                          // 公共工具
#include "xu_dialogs.h"                                                         // 对话框
#include "xu_engine.h"                                                          // 引擎
#include "xu_io.h"                                                              // 读写
#include "xu_mainwindow.h"                                                      // 主窗口

#include <QApplication>                                                         // 应用
#include <QDir>                                                                 // 目录
#include <QElapsedTimer>                                                        // 计时
#include <QEventLoop>                                                           // 事件循环
#include <QFileInfo>                                                            // 文件信息
#include <QFont>                                                                // 字体
#include <QIcon>                                                                // 图标
#include <QLinearGradient>                                                      // 渐变
#include <QPainter>                                                             // 绘制
#include <QPainterPath>                                                         // 路径
#include <QPixmap>                                                              // 位图
#include <QScreen>                                                              // 屏幕
#include <QSettings>                                                            // 设置
#include <QSet>                                                                 // 集合
#include <QTimer>                                                               // 定时器
#include <algorithm>                                                            // 最小值
#include <cstdio>                                                               // 标准输出
#include <cstdlib>                                                              // abort
#include <exception>                                                            // 异常

#ifdef Q_OS_ANDROID                                                             // Android
#include <QtAndroid>                                                            // 权限申请
#endif                                                                          // 结束

// 静态插件由 qmake 的 QTPLUGIN 自动生成导入文件（见构建目录 *_plugin_import.cpp），
// 因此这里不再手写 Q_IMPORT_PLUGIN，避免 Qt5/Qt6 与各平台插件类名差异。

// 全局异常兜底：任何未捕获异常都写日志而不是直接崩溃
static void xuTerminateHandler() // 终止处理
{
    try // 尝试取异常
    {
        const std::exception_ptr current = std::current_exception(); // 当前异常
        if (current) // 有异常
        {
            try { std::rethrow_exception(current); } // 重新抛出
            catch (const std::exception& e) // 标准异常
            {
                xuLog(QStringLiteral("未捕获异常：") + QString::fromUtf8(e.what())); // 记录
            }
            catch (...) // 其它
            {
                xuLog(QStringLiteral("未捕获未知异常")); // 记录
            }
        }
    }
    catch (...) // 忽略
    {
    }
    std::abort(); // 终止（Qt 无法安全继续）
}

// -----------------------------------------------------------------------------
// 启动动画：仿 Photoshop 的启动画面，3 秒内解释从“快”到“导”的处理流程
// -----------------------------------------------------------------------------
namespace
{
    class XuSplashScreen : public QWidget
    {
    public:
        explicit XuSplashScreen(QWidget* parent = nullptr) : QWidget(parent)
        {
            setWindowFlags(Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint); // 无边框启动窗
            setAttribute(Qt::WA_TranslucentBackground, true); // 圆角透明
            setAttribute(Qt::WA_ShowWithoutActivating, true); // 不抢焦点
            setFixedSize(900, 560); // 固定尺寸
            m_background.load(QStringLiteral(":/images/splash.jpg")); // 背景图（资源内嵌）
            if (!m_background.isNull()) // 生成一次性缩放缓存
                m_scaled = m_background.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            if (QScreen* screen = QGuiApplication::primaryScreen()) // 居中
                move(screen->availableGeometry().center() - rect().center());
        }

        // 更新进度：0..100
        void setProgress(int percent)
        {
            m_progress = xuClampInt(percent, 0, 100);
            m_stage = std::min(9, m_progress * 10 / 100);
            update();
        }

    protected:
        void paintEvent(QPaintEvent* event) override
        {
            Q_UNUSED(event)
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            QPainterPath clip; // 圆角裁剪
            clip.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 16, 16);
            painter.setClipPath(clip);
            if (!m_scaled.isNull()) // 画背景
            {
                const double ox = -(m_scaled.width() - width()) / 2.0;
                const double oy = -(m_scaled.height() - height()) / 2.0;
                painter.drawPixmap(QPointF(ox, oy), m_scaled);
            }
            else
                painter.fillRect(rect(), QColor(20, 30, 44));
            // 压暗背景，保证白字可读
            QLinearGradient gradient(0, 0, 0, height());
            gradient.setColorAt(0.0, QColor(4, 10, 18, 80));
            gradient.setColorAt(0.45, QColor(4, 10, 18, 135));
            gradient.setColorAt(1.0, QColor(4, 10, 18, 225));
            painter.fillRect(rect(), gradient);
            // 标题
            QFont titleFont(xuUiFontFamily());
            titleFont.setPixelSize(30);
            titleFont.setBold(true);
            painter.setFont(titleFont);
            painter.setPen(QColor(255, 255, 255, 246));
            painter.drawText(QRectF(48, 40, width() - 96, 44), Qt::AlignLeft | Qt::AlignVCenter,
                             QStringLiteral("光影工坊"));
            QFont subFont(xuUiFontFamily());
            subFont.setPixelSize(13);
            painter.setFont(subFont);
            painter.setPen(QColor(220, 232, 246, 205));
            painter.drawText(QRectF(50, 84, width() - 100, 22), Qt::AlignLeft,
                             QStringLiteral("XuVision Studio · 胶片与数字暗房"));
            // 处理流程标题
            painter.setPen(QColor(210, 225, 242, 175));
            painter.drawText(QRectF(50, height() - 150, width() - 100, 22), Qt::AlignLeft,
                             QStringLiteral("处理流程　快 → 胶 → 明 → 色 → 细 → 效 → 形 → 视 → 预 → 导"));
            // 当前阶段说明
            static const char* stageTexts[10] = {
                "快 · 曝光、对比、高光、阴影、色彩与细节的一键快速调整",
                "胶 · 胶片与相纸模拟，叠加颗粒、光晕、眩光与柔光镜",
                "明 · 亮度对比、黑白场、伽马与曲线，重塑明暗层次",
                "色 · 白平衡、HSL 八色区、三色调平衡与分离色调",
                "细 · 清晰度、纹理、锐化与边缘保留降噪",
                "效 · 模糊、像素化、色调分离、边缘、伪彩色等特效",
                "形 · 旋转、校正、翻转、裁剪与输出尺寸",
                "视 · 灰度、二值化、Sobel、函数变换与人脸定位",
                "预 · 风格预设的保存、应用与设置剪贴板",
                "导 · 导入、最近文件、批量处理与成片导出"
            };
            QFont stageFont(xuUiFontFamily());
            stageFont.setPixelSize(15);
            stageFont.setBold(true);
            painter.setFont(stageFont);
            painter.setPen(QColor(150, 198, 255, 245));
            painter.drawText(QRectF(50, height() - 122, width() - 100, 26), Qt::AlignLeft | Qt::AlignVCenter,
                             QString::fromUtf8(stageTexts[m_stage]));
            // 进度条
            const QRectF track(50, height() - 66, width() - 100, 6);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(255, 255, 255, 58));
            painter.drawRoundedRect(track, 3, 3);
            QRectF fill = track;
            fill.setWidth(track.width() * m_progress / 100.0);
            painter.setBrush(QColor(122, 176, 244, 235));
            painter.drawRoundedRect(fill, 3, 3);
            // 百分比与署名
            painter.setPen(QColor(215, 228, 244, 185));
            QFont smallFont(xuUiFontFamily());
            smallFont.setPixelSize(11);
            painter.setFont(smallFont);
            painter.drawText(QRectF(50, height() - 52, width() - 100, 18), Qt::AlignRight,
                             QStringLiteral("正在载入图像处理引擎… %1%").arg(m_progress));
            painter.drawText(QRectF(50, height() - 52, width() - 100, 18), Qt::AlignLeft,
                             QStringLiteral("徐某 · 静态单文件构建"));
            // 外描边
            painter.setClipping(false);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor(255, 255, 255, 42), 1));
            painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 16, 16);
        }

    private:
        QPixmap m_background; // 原始背景
        QPixmap m_scaled; // 缩放缓存
        int m_progress = 0; // 0..100
        int m_stage = 0; // 0..9
    };
}

// 程序入口
int main(int argc, char* argv[]) // 入口
{
    std::set_terminate(xuTerminateHandler); // 安装兜底
    QApplication app(argc, argv); // 创建应用
    QApplication::setOrganizationName(QStringLiteral("XuMou Studio")); // 组织
    QApplication::setOrganizationDomain(QStringLiteral("xumou.studio")); // 域名
    QApplication::setApplicationName(QStringLiteral("XuVisionStudio")); // 应用名
    QApplication::setApplicationVersion(QStringLiteral("1.0.0")); // 版本
    QApplication::setApplicationDisplayName(QStringLiteral("光影工坊")); // 显示名
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico"))); // 图标
    QApplication::setStyle(QStringLiteral("Fusion")); // 统一风格
    QFont font(xuUiFontFamily()); // 字体
#ifdef Q_OS_ANDROID                                                             // Android 触屏字号
    font.setPointSizeF(11.0); // 稍大，便于手指操作
#else                                                                            // 桌面
    font.setPointSizeF(9.5); // 桌面字号
#endif                                                                           // 结束
    QApplication::setFont(font); // 应用
#ifdef Q_OS_ANDROID                                                             // Android 运行时权限
    QtAndroid::requestPermissionsSync(QStringList() // 同步申请
        << QStringLiteral("android.permission.READ_EXTERNAL_STORAGE") // 读取照片
        << QStringLiteral("android.permission.WRITE_EXTERNAL_STORAGE")); // 导出照片
#endif                                                                          // 结束
    xuLog(QStringLiteral("光影工坊启动，版本 1.0.0")); // 日志
    // 命令行参数
    const QStringList arguments = QApplication::arguments(); // 参数
    xuLog(QStringLiteral("命令行参数：") + arguments.join(QStringLiteral(" | "))); // 记录参数
    // 自检模式：不开窗口，直接渲染
    const int selfTest = arguments.indexOf(QStringLiteral("--self-test")); // 查找
    if (selfTest >= 0 && selfTest + 2 < arguments.size()) // 有足够参数
    {
        const QString input = arguments[selfTest + 1]; // 输入
        const QString output = arguments[selfTest + 2]; // 输出
        QString error; // 错误
        const QImage image = xuLoadImage(input, &error); // 读取
        if (image.isNull()) // 失败
        {
            std::printf("LOAD_FAILED: %s\n", error.toUtf8().constData()); // 输出
            return 2; // 失败码
        }
        XuEngine engine; // 引擎
        engine.setSource(image); // 源图
        XuParams params; // 参数
        params.filmStock = QStringLiteral("kodak_portra_400"); // 胶片
        params.printStock = QStringLiteral("kodak_portra_endura"); // 相纸
        params.filmStrength = 0.8; // 强度
        params.grainEnabled = true; // 颗粒
        params.halationEnabled = true; // 光晕
        params.sharpenAmount = 40.0; // 锐化
        const XuRenderResult result = engine.render(params, false, 0); // 渲染
        if (result.image.isNull()) // 失败
        {
            std::printf("RENDER_FAILED: %s\n", result.note.toUtf8().constData()); // 输出
            return 3; // 失败码
        }
        QString saveError; // 保存错误
        const bool sixteen = arguments.contains(QStringLiteral("--16bit")) && output.endsWith(QStringLiteral(".tif"));
        // 16 位
        if (!xuSaveImage(result.image, output, 95, &saveError, sixteen, true)) // 保存
        {
            std::printf("SAVE_FAILED: %s\n", saveError.toUtf8().constData()); // 输出
            return 4; // 失败码
        }
        if (output.endsWith(QStringLiteral(".jpg")) || output.endsWith(QStringLiteral(".jpeg"))) // JPEG 保留 EXIF
            xuEmbedExif(output, input, nullptr); // 复制拍摄信息
        std::printf("SELF_TEST_OK %dx%d %.1fms -> %s\n", result.image.width(),
                    result.image.height(), result.elapsedMs, output.toUtf8().constData()); // 成功
        return 0; // 成功
    }
    // 截图模式
    const int shotIndex = arguments.indexOf(QStringLiteral("--screenshot")); // 查找
    // LUT 导出测试
    const int lutTest = arguments.indexOf(QStringLiteral("--lut-test")); // 查找
    if (lutTest >= 0 && lutTest + 1 < arguments.size()) // 有输出
    {
        XuParams params; // 参数
        params.filmStock = QStringLiteral("kodak_portra_400"); // 胶片
        params.printStock = QStringLiteral("kodak_portra_endura"); // 相纸
        QString error; // 错误
        if (!xuExportCubeLut(params, arguments[lutTest + 1], 33, &error)) // 导出
        {
            std::printf("LUT_FAILED: %s\n", error.toUtf8().constData()); // 输出
            return 5; // 失败
        }
        std::printf("LUT_OK -> %s\n", arguments[lutTest + 1].toUtf8().constData()); // 成功
        return 0; // 结束
    }
    // 关于对话框截图模式（用于文档）
    const int aboutShot = arguments.indexOf(QStringLiteral("--about-shot")); // 查找
    if (aboutShot >= 0 && aboutShot + 1 < arguments.size()) // 有输出
    {
        XuMainWindow window; // 创建主窗口
        window.show(); // 显示主窗口
        const QString output = arguments[aboutShot + 1]; // 输出路径
        QTimer::singleShot(1200, &app, [output]()
        {
            // 等对话框显示
            QWidget* modal = QApplication::activeModalWidget(); // 当前模态窗口
            if (modal) // 找到
                modal->grab().save(output); // 保存
            QApplication::quit(); // 退出
        });
        xuShowAboutDialog(&window); // 打开关于
        return 0; // 结束
    }
    // 打开命令行传入的第一个图片（先记录，稍后打开）
    QString startupFile; // 命令行图片
    if (arguments.size() > 1) // 有参数
    {
        QSet<QString> optionValues; // 所有选项的取值
        for (int i = 1; i + 1 < arguments.size(); ++i) // 扫描选项
            if (arguments[i].startsWith(QStringLiteral("--"))) // 是选项
                optionValues.insert(arguments[i + 1]); // 记录它的值
        for (int i = 1; i < arguments.size(); ++i) // 遍历
        {
            const QString arg = arguments[i]; // 参数
            if (arg.startsWith(QStringLiteral("--"))) // 选项本身
                continue; // 跳过
            if (optionValues.contains(arg)) // 选项的取值
                continue; // 跳过
            if (QFileInfo::exists(arg) && QFileInfo(arg).isFile()) // 文件存在
            {
                startupFile = arg; // 记录
                break; // 只开第一个
            }
        }
    }
    if (shotIndex >= 0 && shotIndex + 1 < arguments.size()) // 截图模式
    {
        XuMainWindow window; // 创建主窗口
        window.show(); // 显示
        const QString output = arguments[shotIndex + 1]; // 输出路径
        window.setGeometry(0, 0, 1500, 920); // 文档截图统一使用大尺寸
        // 截图前应用预设和页签，方便生成文档插图
        const int presetIndex = arguments.indexOf(QStringLiteral("--preset")); // 预设参数
        if (presetIndex >= 0 && presetIndex + 1 < arguments.size()) // 有预设
            window.applyPresetExternal(arguments[presetIndex + 1]); // 应用
        const int tabIndex = arguments.indexOf(QStringLiteral("--tab")); // 页签参数
        if (tabIndex >= 0 && tabIndex + 1 < arguments.size()) // 有页签
            window.selectToolTab(arguments[tabIndex + 1].toInt()); // 切换
        QTimer::singleShot(2500, &app, [&window, output]()
        {
            // 等界面稳定
            const QPixmap shot = window.grab(); // 抓取窗口
            shot.save(output); // 保存
            xuLog(QStringLiteral("截图已保存：") + output); // 日志
            QApplication::quit(); // 退出
        });
        return app.exec(); // 进入事件循环
    }
    // 正常启动：先显示启动画面，主窗口构造完成后再补足到约 3 秒的动画
    {
        XuSplashScreen splash; // 启动画面
        splash.show();
        splash.raise();
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents); // 先画出第一帧
        QElapsedTimer elapsed; // 计时
        elapsed.start();
        XuMainWindow window; // 在主窗口构造期间保持启动画面可见
        if (!startupFile.isEmpty()) // 延后打开命令行图片
            QTimer::singleShot(120, &app, [&window, startupFile]() { window.openExternal(startupFile); });
        // 总时长至少 3 秒；若主窗口构造较慢，则构造完成后再动画 1 秒收尾
        const qint64 totalMs = std::max<qint64>(3000, elapsed.elapsed() + 1000);
        QTimer timer; // 进度节拍
        QObject::connect(&timer, &QTimer::timeout, &app, [&]()
        {
            const double p = std::min(1.0, double(elapsed.elapsed()) / double(totalMs));
            splash.setProgress(int(p * 100.0 + 0.5));
            if (p >= 1.0) // 动画结束
            {
                timer.stop();
                splash.hide(); // 先隐藏启动画面，避免盖住主窗口
#ifdef Q_OS_ANDROID                                                             // Android 全屏
                window.showMaximized(); // 手机/平板最大化
#else                                                                            // 桌面
                window.show(); // 普通显示
#endif                                                                           // 结束
                window.raise();
                window.activateWindow();
            }
        });
        timer.start(50); // 50ms 一拍，动画更顺滑
        return app.exec(); // 进入事件循环
    }
}