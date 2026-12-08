#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_common.cpp —— 公共基础工具实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_common.h"                                                          // 引入本模块头文件

#include <QDebug>                                                               // 调试输出
#include <QDir>                                                                 // 目录操作
#include <QFile>                                                                // 文件操作
#include <QMutex>                                                               // 互斥锁
#include <QMutexLocker>                                                         // 自动锁
#include <QPainter>                                                             // 绘图
#include <QPixmap>                                                              // 位图
#include <QThread>                                                              // 线程信息
#include <QDateTime>                                                            // 时间戳

// 日志文件互斥锁：保证多线程写日志不会互相踩踏
静态 QMutex g_logMutex; // 全局日志锁

// 日志函数实现：控制台输出 + 追加写入用户目录下的日志文件
空类型 写日志(常量 QString& message) // 实现日志函数
{
    QMutexLocker locker(&g_logMutex); // 先加锁，保证线程安全
    qDebug().noquote() << message; // 输出到调试控制台
    常量 QString dir = QDir::homePath() + QStringLiteral("/XuVisionStudio/logs"); // 日志目录
    QDir().mkpath(dir); // 自动创建目录（已存在则忽略）
    QFile file(dir + QStringLiteral("/xu_vision.log")); // 日志文件
    如果(file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) // 以追加方式打开
    {
        常量 QString line = QDateTime::currentDateTime().toString(Qt::ISODate) // 当前时间
            + QStringLiteral("  ") + message + QLatin1Char('\n'); // 拼成一行
        file.write(line.toUtf8()); // 写入 UTF-8 内容
        file.close(); // 关闭文件
    }
}

// 统一转 ARGB32：所有滤镜都假设像素是 0xAARRGGBB 布局
// 这里强制深拷贝：多个滤镜会并行写像素，浅拷贝会让多个线程同时触发 Qt 的写时复制
// （detach），从而产生数据竞争甚至崩溃，深拷贝是正确性的前提。
QImage 转ARGB32(常量 QImage& 源图) // 实现格式转换
{
    如果(源图.isNull()) // 空图
    返回 QImage(); // 直接返回
    返回
    源图.convertToFormat(QImage::Format_ARGB32).copy(); // 转换并深拷贝
}

// 生成棋盘格背景：透明图预览时用，让用户一眼看出哪里是透明
QPixmap 棋盘格(整数 width, 整数 height, 整数 tile, 常量 QColor& a, 常量 QColor& b)
{
    常量 整数 w = std::max(1, width); // 宽度至少 1
    常量 整数 h = std::max(1, height); // 高度至少 1
    常量 整数 t = std::max(4, tile); // 格子尺寸至少 4
    QPixmap pixmap(w, h); // 创建位图
    pixmap.fill(a); // 先铺底色 A
    QPainter painter(&pixmap); // 创建画笔
    painter.setPen(Qt::NoPen); // 不要边框
    painter.setBrush(b); // 使用颜色 B
    对于(整数 y = 0;
    y < h;
    y += t
    ) // 逐行扫描格子
    {
        常量 整数 offset = ((y / t) % 2 == 0) ? 0 : t; // 奇偶行错位
        对于(整数 x = offset;
        x < w;
        x += t * 2
        ) // 逐列画格子
        painter.drawRect(x, y, t, t); // 画一个小方块
    }
    painter.end(); // 结束绘制
    返回 pixmap; // 返回棋盘格
}

// 并行按行处理：大图处理时显著缩短等待时间
空类型 并行按行(整数 height, 常量 std::function<空类型(整数, 整数)>& fn, 整数 bandsHint)
{
    如果(height <= 0 || !fn) // 参数无效直接返回
    返回; // 空任务
    常量 整数 threads = 硬件线程数(); // 获取硬件线程数
    整数 bands = bandsHint > 0 ? bandsHint : threads * 2; // 默认每条线程两段
    bands = 钳制整数(bands, 1, std::max(1, height)); // 段数不能超过行数
    如果(bands == 1 || height < 64) // 图太小时并行反而更慢
    {
        fn(0, height); // 直接单线程跑完
        返回; // 结束
    }
    QList<整数> indices; // 段索引列表
    indices.reserve(bands); // 预分配
    对于(整数 i = 0;
    i < bands;
    ++i
    ) // 填充段索引
    indices.append(i); // 追加一个索引
    QtConcurrent::blockingMap(indices, [&](整数 index)
    {
        // 并行映射
        常量 整数 y0 = 整数(qint64(height) * index / bands); // 该段起始行
        常量 整数 y1 = 整数(qint64(height) * (index + 1) / bands); // 该段结束行（不含）
        fn(y0, y1); // 执行用户任务
    });
}

// 并行处理一维区间
空类型 并行循环(整数 count, 常量 std::function<空类型(整数, 整数)>& fn, 整数 bandsHint)
{
    并行按行(count, fn, bandsHint); // 与按行处理逻辑一致
}

// 查询硬件线程数：Qt6 用 idealThreadCount
整数 硬件线程数() // 实现线程数查询
{
    常量 整数 n = QThread::idealThreadCount(); // 系统建议线程数
    返回 n
    >
    0 ? n : 1; // 至少返回 1
}