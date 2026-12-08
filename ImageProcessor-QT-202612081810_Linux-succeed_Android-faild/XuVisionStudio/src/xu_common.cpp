// -----------------------------------------------------------------------------
// xu_common.cpp —— 公共基础工具实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_common.h"                                                          // 引入本模块头文件

#include <QDebug>                                                               // 调试输出
#include <QDir>                                                                 // 目录操作
#include <QFile>                                                                // 文件操作
#include <QFontDatabase>                                                        // 字体数据库（内嵌中文字体）
#include <QGuiApplication>                                                      // 应用与屏幕信息
#include <QMutex>                                                               // 互斥锁
#include <QMutexLocker>                                                         // 自动锁
#include <QPainter>                                                             // 绘图
#include <QPixmap>                                                              // 位图
#include <QScreen>                                                              // 屏幕 DPI
#include <QStandardPaths>                                                       // 系统标准目录
#include <QThread>                                                              // 线程信息
#include <QDateTime>                                                            // 时间戳

// 全局界面缩放系数：默认 1.0（桌面），Android 在 main() 里会根据屏幕 DPI 设置。
// 使用静态变量而不是设置键，保证样式表生成时随时能读到最新值。
static double g_uiScale = 1.0;

// 日志文件互斥锁：保证多线程写日志不会互相踩踏
static QMutex g_logMutex; // 全局日志锁

// 返回界面统一字体：内嵌 Noto Sans SC，保证 Windows/Linux/Android 都有完整中文字形
QString xuUiFontFamily() // 字体家族查询
{
    static QString cached; // 只加载一次并缓存
    if (cached.isEmpty()) // 尚未加载
    {
        const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/NotoSansSC-Regular.ttf")); // 注册内嵌字体
        const QStringList families = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList(); // 取家族名
        cached = families.isEmpty() ? QStringLiteral("Microsoft YaHei UI") : families.first(); // 回退到雅黑
    }
    return cached; // 返回缓存结果
}

// 读取界面缩放系数
double xuUiScale() // 当前缩放
{
    return g_uiScale; // 直接返回全局值
}

// 设置界面缩放系数：限制在 0.8..3.0，避免用户误操作把界面缩到看不见
void xuSetUiScale(double scale) // 设置缩放
{
    g_uiScale = xuClamp(scale, 0.8, 3.0); // 安全钳制
}

// 返回打开图片的默认目录：Android 公共相册优先，桌面用系统图片目录
QString xuDefaultPictureDirectory() // 默认图片目录
{
#ifdef Q_OS_ANDROID // Android 公共存储
    // 不同厂商的相册目录略有差异，按常见顺序逐个检查
    const QStringList candidates = {
        QStringLiteral("/storage/emulated/0/DCIM/Camera"), // 相机
        QStringLiteral("/storage/emulated/0/DCIM"), // DCIM
        QStringLiteral("/storage/emulated/0/Pictures"), // 图片
        QStringLiteral("/sdcard/DCIM/Camera"), // 旧式挂载点
        QStringLiteral("/sdcard/Pictures"), // 旧式挂载点
        QStringLiteral("/storage/emulated/0") // 外部存储根
    };
    for (const QString& path : candidates) // 逐个检查
        if (QDir(path).exists()) // 存在
            return path; // 返回第一个可用目录
#endif // 结束 Android
    // 桌面端：优先系统“图片”目录（Windows 为“图片”库，Linux 为 ~/图片 或 ~/Pictures）
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (!pictures.isEmpty() && QDir(pictures).exists()) // 可用
        return pictures; // 返回
    return QDir::homePath(); // 最后回退到用户主目录
}

// 日志函数实现：控制台输出 + 追加写入用户目录下的日志文件
void xuLog(const QString& message) // 实现日志函数
{
    QMutexLocker locker(&g_logMutex); // 先加锁，保证线程安全
    qDebug().noquote() << message; // 输出到调试控制台
    const QString dir = QDir::homePath() + QStringLiteral("/XuVisionStudio/logs"); // 日志目录
    QDir().mkpath(dir); // 自动创建目录（已存在则忽略）
    QFile file(dir + QStringLiteral("/xu_vision.log")); // 日志文件
    if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) // 以追加方式打开
    {
        const QString line = QDateTime::currentDateTime().toString(Qt::ISODate) // 当前时间
            + QStringLiteral("  ") + message + QLatin1Char('\n'); // 拼成一行
        file.write(line.toUtf8()); // 写入 UTF-8 内容
        file.close(); // 关闭文件
    }
}

// 统一转 ARGB32：所有滤镜都假设像素是 0xAARRGGBB 布局
// 这里强制深拷贝：多个滤镜会并行写像素，浅拷贝会让多个线程同时触发 Qt 的写时复制
// （detach），从而产生数据竞争甚至崩溃，深拷贝是正确性的前提。
QImage xuToArgb32(const QImage& source) // 实现格式转换
{
    if (source.isNull()) // 空图
        return QImage(); // 直接返回
    return source.convertToFormat(QImage::Format_ARGB32).copy(); // 转换并深拷贝
}

// 生成棋盘格背景：透明图预览时用，让用户一眼看出哪里是透明
QPixmap xuCheckerboard(int width, int height, int tile, const QColor& a, const QColor& b)
{
    const int w = std::max(1, width); // 宽度至少 1
    const int h = std::max(1, height); // 高度至少 1
    const int t = std::max(4, tile); // 格子尺寸至少 4
    QPixmap pixmap(w, h); // 创建位图
    pixmap.fill(a); // 先铺底色 A
    QPainter painter(&pixmap); // 创建画笔
    painter.setPen(Qt::NoPen); // 不要边框
    painter.setBrush(b); // 使用颜色 B
    for (int y = 0; y < h; y += t) // 逐行扫描格子
    {
        const int offset = ((y / t) % 2 == 0) ? 0 : t; // 奇偶行错位
        for (int x = offset; x < w; x += t * 2) // 逐列画格子
            painter.drawRect(x, y, t, t); // 画一个小方块
    }
    painter.end(); // 结束绘制
    return pixmap; // 返回棋盘格
}

// 并行按行处理：大图处理时显著缩短等待时间
void xuParallelRows(int height, const std::function<void(int, int)>& fn, int bandsHint)
{
    if (height <= 0 || !fn) // 参数无效直接返回
        return; // 空任务
    const int threads = xuHardwareThreads(); // 获取硬件线程数
    int bands = bandsHint > 0 ? bandsHint : threads * 2; // 默认每条线程两段
    bands = xuClampInt(bands, 1, std::max(1, height)); // 段数不能超过行数
    if (bands == 1 || height < 64) // 图太小时并行反而更慢
    {
        fn(0, height); // 直接单线程跑完
        return; // 结束
    }
    QList<int> indices; // 段索引列表
    indices.reserve(bands); // 预分配
    for (int i = 0; i < bands; ++i) // 填充段索引
        indices.append(i); // 追加一个索引
    QtConcurrent::blockingMap(indices, [&](int index)
    {
        // 并行映射
        const int y0 = int(qint64(height) * index / bands); // 该段起始行
        const int y1 = int(qint64(height) * (index + 1) / bands); // 该段结束行（不含）
        fn(y0, y1); // 执行用户任务
    });
}

// 并行处理一维区间
void xuParallelFor(int count, const std::function<void(int, int)>& fn, int bandsHint)
{
    xuParallelRows(count, fn, bandsHint); // 与按行处理逻辑一致
}

// 查询硬件线程数：Qt6 用 idealThreadCount
int xuHardwareThreads() // 实现线程数查询
{
    const int n = QThread::idealThreadCount(); // 系统建议线程数
    return n > 0 ? n : 1; // 至少返回 1
}