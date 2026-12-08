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
#include "xu_settings.h"                                                        // 设置（界面缩放等）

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
#include <QtPlugin>                                                             // 静态插件导入
#include <algorithm>                                                            // 最小值
#include <cstdio>                                                               // 标准输出
#include <cstdlib>                                                              // abort
#include <exception>                                                            // 异常

#ifdef Q_OS_ANDROID                                                             // Android
#include <QtAndroid>                                                            // 权限申请
#endif                                                                          // 结束

// 静态插件由 qmake 的 QTPLUGIN 自动生成导入文件（见构建目录 *_plugin_import.cpp），
// 因此这里不再手写 Q_IMPORT_PLUGIN，避免 Qt5/Qt6 与各平台插件类名差异。
#ifdef XU_HAVE_XCB                                                              // Linux 静态 xcb 插件
Q_IMPORT_PLUGIN (QXcbIntegrationPlugin) // 把 xcb 平台插件注册进应用
#endif                                                                          // 结束 Linux xcb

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

// -----------------------------------------------------------------------------
// Linux 启动环境修正
// 旧版静态 Qt 的编译前缀是 Windows 路径（C:/Qt/5.14.2-static-musl），
// 在 Linux 上 Qt 会拼出 /root/文档/C:/Qt/.../fonts 这种不存在的字体目录并报警。
// 这里在创建 QApplication 之前把字体目录指向系统真实目录，并按桌面环境选择平台插件：
//   - 有 X11（DISPLAY）  -> xcb（桌面窗口，必须有静态 qxcb 插件）
//   - 无显示（纯控制台） -> linuxfb（开发板/控制台）
// 用户显式传 -platform 时完全尊重用户选择，不覆盖。
// -----------------------------------------------------------------------------
#ifdef Q_OS_LINUX // 仅 Linux
static bool xuHasPlatformArgument(int argc, char* argv[]) // 是否显式指定平台
{
    for (int i = 1; i < argc; ++i) // 遍历参数
    {
        if (QString::fromLocal8Bit(argv[i]) == QStringLiteral("-platform")) // 找到 -platform
            return true; // 已指定
        if (QString::fromLocal8Bit(argv[i]).startsWith(QStringLiteral("-platform="))) // 等号形式
            return true; // 已指定
    }
    return false; // 未指定
}

static void xuPrepareLinuxEnvironment(int argc, char* argv[]) // Linux 环境准备
{
    // 1) 字体目录：选择第一个真实存在的系统字体目录
    if (qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR")) // 用户未指定
    {
        const QStringList fontDirs = {
            QStringLiteral("/usr/share/fonts"), // 发行版标准
            QStringLiteral("/usr/local/share/fonts"), // 本地安装
            QStringLiteral("/usr/share/X11/fonts"), // X11 核心字体
            QDir::homePath() + QStringLiteral("/.fonts"), // 用户字体
            QDir::homePath() + QStringLiteral("/.local/share/fonts") // 用户字体
        };
        for (const QString& dir : fontDirs) // 逐个检查
        {
            if (QDir(dir).exists()) // 存在
            {
                qputenv("QT_QPA_FONTDIR", dir.toUtf8()); // 设置 Qt 字体目录
                break; // 结束
            }
        }
    }
    // 2) 平台插件：用户没有显式指定时按显示环境自动选择
    if (!xuHasPlatformArgument(argc, argv) && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) // 未指定
    {
        if (!qEnvironmentVariableIsEmpty("DISPLAY")) // X11 桌面
            qputenv("QT_QPA_PLATFORM", "xcb"); // 使用 xcb 窗口插件
        else if (!qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) // Wayland 桌面
            qputenv("QT_QPA_PLATFORM", "wayland"); // 若构建了 wayland 插件则可用
        else // 纯控制台/开发板
            qputenv("QT_QPA_PLATFORM", "linuxfb"); // 帧缓冲
    }
}
#endif // 结束 Linux

// 程序入口
int main(int argc, char* argv[]) // 入口
{
    std::set_terminate(xuTerminateHandler); // 安装兜底
#ifdef Q_OS_LINUX // Linux 字体与平台
    xuPrepareLinuxEnvironment(argc, argv); // 在 QApplication 之前修正
#endif // 结束 Linux
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0) // Qt5 高 DPI
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling); // 按屏幕密度缩放
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps); // 高清图标
#endif // 结束 Qt5
    QApplication app(argc, argv); // 创建应用
    QApplication::setOrganizationName(QStringLiteral("XuMou Studio")); // 组织
    QApplication::setOrganizationDomain(QStringLiteral("xumou.studio")); // 域名
    QApplication::setApplicationName(QStringLiteral("XuVisionStudio")); // 应用名
    QApplication::setApplicationVersion(QStringLiteral("1.0.0")); // 版本
    QApplication::setApplicationDisplayName(QStringLiteral("光影工坊")); // 显示名
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico"))); // 图标
    QApplication::setStyle(QStringLiteral("Fusion")); // 统一风格
    // 界面整体缩放：默认 1.0。Android 的高 DPI 由清单里的
    // android.app.auto_screen_scale_factor=true 交给 Qt 自动按屏幕密度缩放，
    // 这里不再重复放大，避免左右面板被挤出屏幕。
    // 用户仍可在“视图 → 界面缩放”里手动调大，或用环境变量 XU_UI_SCALE 覆盖。
    const int defaultScalePercent = 100; // 默认原尺寸
    const int savedScalePercent = xuClampInt(xuSettingInt(XuKeys::UiScale, defaultScalePercent), 80, 200); // 读取设置
    xuSetUiScale(savedScalePercent / 100.0); // 应用
    bool okScale = false; // 环境变量解析结果
    const double envScale = qEnvironmentVariable("XU_UI_SCALE").toDouble(&okScale); // 环境变量覆盖
    if (okScale && envScale > 0.0) // 有效
        xuSetUiScale(envScale); // 使用环境变量
    QFont font(xuUiFontFamily()); // 字体
#ifdef Q_OS_ANDROID                                                             // Android 触屏字号
    font.setPointSizeF(11.0 * xuUiScale()); // 随整体缩放
#else                                                                            // 桌面
    font.setPointSizeF(9.5 * xuUiScale()); // 随整体缩放
#endif                                                                           // 结束
    QApplication::setFont(font); // 应用
#ifdef Q_OS_ANDROID                                                             // Android 运行时权限
    QtAndroid::requestPermissionsSync(QStringList() // 同步申请
        << QStringLiteral("android.permission.READ_EXTERNAL_STORAGE") // 读取照片
        << QStringLiteral("android.permission.WRITE_EXTERNAL_STORAGE") // 导出照片
        << QStringLiteral("android.permission.READ_MEDIA_IMAGES")); // Android 13+ 相册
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