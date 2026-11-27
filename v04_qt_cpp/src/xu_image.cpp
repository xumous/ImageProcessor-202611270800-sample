// -----------------------------------------------------------------------------
// xu_image.cpp —— 手写图像算子库实现
// 作者：徐某
// 说明：本文件里的所有算法都是逐像素/逐窗口手写，没有调用 OpenCV 等第三方库；
//       多核并行由 xuParallelRows 提供，重循环内部尽量使用整数/浮点混合运算以兼顾速度与画质。
// -----------------------------------------------------------------------------
#include "xu_image.h"                                                           // 引入自身接口
#include "xu_common.h"                                                          // 公共工具

#include <QColor>                                                               // 颜色
#include <QMutex>                                                               // 互斥锁
#include <QMutexLocker>                                                         // 自动锁
#include <QPainter>                                                             // 绘制
#include <QTransform>                                                           // 几何变换
#include <cstring>                                                              // memset 等
#include <random>                                                               // 随机数
#include <vector>                                                               // 动态数组

// --------------------------- 内部辅助函数 -----------------------------------

// 双线性采样：坐标超出边界时钳制到边缘
static inline QRgb sampleBilinear(const QImage& image, double x, double y) // 双线性采样
{
    const int w = image.width(); // 宽度
    const int h = image.height(); // 高度
    const double cx = xuClamp(x, 0.0, double(w - 1)); // 钳制 x
    const double cy = xuClamp(y, 0.0, double(h - 1)); // 钳制 y
    const int x0 = int(std::floor(cx)); // 左上整数坐标
    const int y0 = int(std::floor(cy)); // 左上整数坐标
    const int x1 = std::min(x0 + 1, w - 1); // 右下坐标
    const int y1 = std::min(y0 + 1, h - 1); // 右下坐标
    const double fx = cx - x0; // 横向权重
    const double fy = cy - y0; // 纵向权重
    const QRgb p00 = reinterpret_cast<const QRgb*>(image.constScanLine(y0))[x0]; // 左上像素
    const QRgb p10 = reinterpret_cast<const QRgb*>(image.constScanLine(y0))[x1]; // 右上像素
    const QRgb p01 = reinterpret_cast<const QRgb*>(image.constScanLine(y1))[x0]; // 左下像素
    const QRgb p11 = reinterpret_cast<const QRgb*>(image.constScanLine(y1))[x1]; // 右下像素
    const double r = (1 - fx) * (1 - fy) * qRed(p00) + fx * (1 - fy) * qRed(p10)
        + (1 - fx) * fy * qRed(p01) + fx * fy * qRed(p11); // 红通道插值
    const double g = (1 - fx) * (1 - fy) * qGreen(p00) + fx * (1 - fy) * qGreen(p10)
        + (1 - fx) * fy * qGreen(p01) + fx * fy * qGreen(p11); // 绿通道插值
    const double b = (1 - fx) * (1 - fy) * qBlue(p00) + fx * (1 - fy) * qBlue(p10)
        + (1 - fx) * fy * qBlue(p01) + fx * fy * qBlue(p11); // 蓝通道插值
    const double a = (1 - fx) * (1 - fy) * qAlpha(p00) + fx * (1 - fy) * qAlpha(p10)
        + (1 - fx) * fy * qAlpha(p01) + fx * fy * qAlpha(p11); // 透明度插值
    return qRgba(xuClampInt(int(r + 0.5), 0, 255), xuClampInt(int(g + 0.5), 0, 255),
                 xuClampInt(int(b + 0.5), 0, 255), xuClampInt(int(a + 0.5), 0, 255)); // 合成像素
}

// 噪声哈希：给定坐标与种子，返回 -1..1 的确定性随机数
static inline double noiseHash(int x, int y, int seed) // 哈希噪声
{
    uint32_t v = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 2246822519u;
    v = (v ^ (v >> 13)) * 1274126177u; // 混淆
    v ^= v >> 16; // 再混淆
    return double(v & 0xFFFFu) / 32767.5 - 1.0; // 映射到 -1..1
}

namespace XuImageOps // 开始算子实现
{
    // 预览缩放：长边限制，保持比例
    QImage fitPreview(const QImage& source, int maxEdge) // 预览缩放
    {
        if (source.isNull() || maxEdge <= 0) // 空图或非法尺寸
            return source; // 原样返回
        const int longEdge = std::max(source.width(), source.height()); // 原图长边
        if (longEdge <= maxEdge) // 已经足够小
            return xuToArgb32(source); // 只统一格式
        const double scale = double(maxEdge) / double(longEdge); // 缩放比例
        const int w = std::max(1, int(std::lround(source.width() * scale))); // 目标宽
        const int h = std::max(1, int(std::lround(source.height() * scale))); // 目标高
        return xuToArgb32(source.scaled(w, h, Qt::KeepAspectRatio, Qt::SmoothTransformation)); // 平滑缩放
    }

    // 高质量缩放
    QImage resample(const QImage& source, int width, int height) // 缩放
    {
        if (source.isNull() || width <= 0 || height <= 0) // 参数非法
            return source; // 原样返回
        return xuToArgb32(source.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)); // 平滑缩放
    }

    // 90 度旋转
    QImage rotateQuarter(const QImage& source, int turns) // 旋转
    {
        const int t = ((turns % 4) + 4) % 4; // 归一到 0..3
        if (t == 0 || source.isNull()) // 不旋转
            return xuToArgb32(source); // 统一格式返回
        QTransform transform; // 变换对象
        transform.rotate(90.0 * t); // 按 90 度倍数旋转
        return xuToArgb32(source.transformed(transform, Qt::FastTransformation)); // 整数旋转不需要插值
    }

    // 任意角度旋转：扩展画布、透明填充
    QImage rotateFree(const QImage& source, double degrees) // 自由旋转
    {
        if (source.isNull() || std::fabs(degrees) < 1e-6) // 不需要旋转
            return xuToArgb32(source); // 原样返回
        QTransform transform; // 变换对象
        transform.rotate(-degrees); // 屏幕坐标系里顺时针为正
        const QImage rotated = source.transformed(transform, Qt::SmoothTransformation); // 平滑旋转
        QImage result(rotated.size(), QImage::Format_ARGB32); // 新画布
        result.fill(Qt::transparent); // 透明填充
        QPainter painter(&result); // 画笔
        painter.drawImage(0, 0, rotated); // 绘制
        painter.end(); // 结束
        return result; // 返回
    }

    // 翻转
    QImage flip(const QImage& source, bool horizontal, bool vertical) // 翻转
    {
        return xuToArgb32(source.mirrored(horizontal, vertical)); // Qt 内置镜像
    }

    // 归一化裁剪
    QImage cropNormalized(const QImage& source, double x, double y, double w, double h) // 裁剪
    {
        if (source.isNull()) // 空图
            return source; // 返回
        const int sx = xuClampInt(int(std::lround(x * source.width())), 0, source.width() - 1); // 左
        const int sy = xuClampInt(int(std::lround(y * source.height())), 0, source.height() - 1); // 上
        const int sw = xuClampInt(int(std::lround(w * source.width())), 1, source.width() - sx); // 宽
        const int sh = xuClampInt(int(std::lround(h * source.height())), 1, source.height() - sy); // 高
        return xuToArgb32(source.copy(sx, sy, sw, sh)); // 复制区域
    }

    // 曝光补偿
    QImage applyExposure(const QImage& source, double ev) // 曝光
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || std::fabs(ev) < 1e-6) // 无需处理
            return image; // 直接返回
        const double gain = std::pow(2.0, ev); // 线性增益
        int lut[256]; // 单通道查找表
        for (int i = 0; i < 256; ++i) // 构建 LUT
        {
            const double linear = xuSrgbToLinear(double(i) / 255.0) * gain; // 线性空间乘增益
            lut[i] = xuUnitToByte(xuLinearToSrgb(linear)); // 编码回 sRGB
        }
        const int w = image.width(); // 宽度
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行处理
            for (int y = y0; y < y1; ++y) // 逐行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                for (int x = 0; x < w; ++x) // 逐像素
                {
                    const QRgb p = line[x]; // 原像素
                    line[x] = qRgba(lut[qRed(p)], lut[qGreen(p)], lut[qBlue(p)], qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回结果
    }

    // 亮度/对比度
    QImage applyBrightnessContrast(const QImage& source, double brightness, double contrast) // 亮度对比
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull()) // 空图
            return image; // 返回
        const double b = brightness / 100.0; // 亮度归一化
        const double c = 1.0 + contrast / 100.0; // 对比度系数
        int lut[256]; // 查找表
        for (int i = 0; i < 256; ++i) // 构建 LUT
        {
            double v = double(i) / 255.0; // 归一化
            v = (v - 0.5) * c + 0.5 + b * 0.5; // 对比度围绕中灰，亮度叠加
            lut[i] = xuUnitToByte(v); // 写回字节
        }
        const int w = image.width(); // 宽度
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    line[x] = qRgba(lut[qRed(p)], lut[qGreen(p)], lut[qBlue(p)], qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 高光/阴影恢复
    QImage applyHighlightsShadows(const QImage& source, double highlights, double shadows) // 高光阴影
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || (std::fabs(highlights) < 1e-6 && std::fabs(shadows) < 1e-6)) // 无需处理
            return image; // 返回
        const double hi = highlights / 100.0; // 高光系数
        const double sh = shadows / 100.0; // 阴影系数
        const int w = image.width(); // 宽度
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const double r = qRed(p) / 255.0; // 红
                    const double g = qGreen(p) / 255.0; // 绿
                    const double b = qBlue(p) / 255.0; // 蓝
                    const double luma = xuLuma709f(r, g, b); // 亮度
                    const double highMask = luma * luma; // 高光权重
                    const double lowMask = (1.0 - luma) * (1.0 - luma); // 阴影权重
                    const double delta = hi * highMask * 0.45 + sh * lowMask * 0.45; // 增量
                    line[x] = qRgba(xuUnitToByte(r + delta), xuUnitToByte(g + delta),
                                    xuUnitToByte(b + delta), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 白平衡
    QImage applyWhiteBalance(const QImage& source, double temperature, double tint,
                             double shiftR, double shiftG, double shiftB) // 白平衡
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull()) // 空图
            return image; // 返回
        double baseR = 1.0, baseG = 1.0, baseB = 1.0; // 6500K 基准
        double tempR = 1.0, tempG = 1.0, tempB = 1.0; // 当前色温
        xuKelvinToRgb(6500.0, baseR, baseG, baseB); // 基准白点
        xuKelvinToRgb(temperature, tempR, tempG, tempB); // 目标白点
        double gainR = (tempR > 1e-4) ? baseR / tempR : 4.0; // 红增益
        double gainG = (tempG > 1e-4) ? baseG / tempG : 4.0; // 绿增益
        double gainB = (tempB > 1e-4) ? baseB / tempB : 4.0; // 蓝增益
        gainG *= 1.0 / (1.0 + tint / 200.0); // 色调：正值偏洋红
        gainR *= std::exp(shiftR / 100.0); // 红微调
        gainG *= std::exp(shiftG / 100.0); // 绿微调
        gainB *= std::exp(shiftB / 100.0); // 蓝微调
        gainR = xuClamp(gainR, 0.2, 5.0); // 限制范围
        gainG = xuClamp(gainG, 0.2, 5.0); // 限制范围
        gainB = xuClamp(gainB, 0.2, 5.0); // 限制范围
        const int w = image.width(); // 宽度
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const int r = xuUnitToByte(qRed(p) / 255.0 * gainR); // 红增益
                    const int g = xuUnitToByte(qGreen(p) / 255.0 * gainG); // 绿增益
                    const int b = xuUnitToByte(qBlue(p) / 255.0 * gainB); // 蓝增益
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 颜色调整
    QImage applyColorAdjust(const QImage& source, double saturation, double vibrance, double hueShift) // 颜色
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || (std::fabs(saturation) < 1e-6 && std::fabs(vibrance) < 1e-6 && std::fabs(hueShift) <
            1e-6)) // 无需处理
            return image; // 返回
        const double satFactor = 1.0 + saturation / 100.0; // 饱和度系数
        const double vibFactor = vibrance / 100.0; // 自然饱和度系数
        const bool doHue = std::fabs(hueShift) > 1e-6; // 是否需要转 HSV
        const int w = image.width(); // 宽度
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                for (int x = 0; x < w; ++x) // 每像素
                {
                    QRgb p = line[x]; // 原像素
                    double r = qRed(p) / 255.0; // 红
                    double g = qGreen(p) / 255.0; // 绿
                    double b = qBlue(p) / 255.0; // 蓝
                    if (doHue) // 需要色相偏移
                    {
                        double h = 0.0, s = 0.0, v = 0.0; // HSV
                        xuRgbToHsv(r, g, b, h, s, v); // 转 HSV
                        h = std::fmod(h + hueShift + 360.0, 360.0); // 色相偏移
                        xuHsvToRgb(h, s, v, r, g, b); // 转回 RGB
                    }
                    const double luma = xuLuma709f(r, g, b); // 亮度
                    r = xuLerp(luma, r, satFactor); // 饱和度插值
                    g = xuLerp(luma, g, satFactor); // 饱和度插值
                    b = xuLerp(luma, b, satFactor); // 饱和度插值
                    const double maxC = std::max(r, std::max(g, b)); // 最大通道
                    const double minC = std::min(r, std::min(g, b)); // 最小通道
                    const double currentSat = maxC <= 1e-6 ? 0.0 : (maxC - minC) / maxC; // 当前饱和度
                    const double vib = vibFactor * (1.0 - currentSat) * 0.8; // 低饱和区域增强更多
                    r = xuLerp(luma, r, 1.0 + vib); // 自然饱和度
                    g = xuLerp(luma, g, 1.0 + vib); // 自然饱和度
                    b = xuLerp(luma, b, 1.0 + vib); // 自然饱和度
                    line[x] = qRgba(xuUnitToByte(r), xuUnitToByte(g), xuUnitToByte(b), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 三通道 LUT
    QImage applyChannelLuts(const QImage& source, const int lutR[256], const int lutG[256], const int lutB[256])
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull()) // 空图
            return image; // 返回
        const int w = image.width(); // 宽度
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    line[x] = qRgba(lutR[qRed(p)], lutG[qGreen(p)], lutB[qBlue(p)], qAlpha(p)); // 查表
                }
            }
        });
        return image; // 返回
    }

    // 伽马
    QImage applyGamma(const QImage& source, double gamma) // 伽马
    {
        if (std::fabs(gamma - 1.0) < 1e-6) // 1.0 无需处理
            return xuToArgb32(source); // 返回
        int lut[256]; // 查找表
        const double inv = 1.0 / std::max(0.01, gamma); // 指数
        for (int i = 0; i < 256; ++i) // 构建
            lut[i] = xuUnitToByte(std::pow(double(i) / 255.0, inv)); // 幂函数
        return applyChannelLuts(source, lut, lut, lut); // 复用 LUT
    }

    // 灰度化
    QImage toGrayscale(const QImage& source, int weightR, int weightG, int weightB) // 灰度
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull()) // 空图
            return image; // 返回
        const int sum = std::max(1, std::abs(weightR) + std::abs(weightG) + std::abs(weightB)); // 权重和
        const int wr = weightR, wg = weightG, wb = weightB; // 复制权重
        const int w = image.width(); // 宽度
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const int gray = xuClampInt((qRed(p) * wr + qGreen(p) * wg + qBlue(p) * wb) / sum, 0, 255); // 加权
                    line[x] = qRgba(gray, gray, gray, qAlpha(p)); // 写入灰度
                }
            }
        });
        return image; // 返回
    }

    // 均值滤波
    QImage meanFilter(const QImage& source, int radius) // 均值
    {
        if (radius <= 0) // 半径非正
            return xuToArgb32(source); // 原样
        return boxBlur(source, radius); // 盒式模糊即均值滤波
    }

    // 盒式模糊
    QImage boxBlur(const QImage& source, int radius) // 盒式模糊
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || radius <= 0) // 参数无效
            return image; // 返回
        const int w = image.width(); // 宽度
        const int h = image.height(); // 高度
        const int r = std::min(radius, std::max(1, std::max(w, h) / 2)); // 限制半径
        std::vector<int> planeR(size_t(w) * h), planeG(size_t(w) * h), planeB(size_t(w) * h); // 通道平面
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行提取通道
            for (int y = y0; y < y1; ++y) // 每行
            {
                const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y)); // 行指针
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const size_t index = size_t(y) * w + x; // 平面下标
                    planeR[index] = qRed(p); // 红
                    planeG[index] = qGreen(p); // 绿
                    planeB[index] = qBlue(p); // 蓝
                }
            }
        });
        // 横向滑动求和（用前缀和保证 O(1)/像素）
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行横向
            std::vector<int> prefix(w + 1); // 行前缀和
            for (int y = y0; y < y1; ++y) // 每行
            {
                int* pr = planeR.data() + size_t(y) * w; // 红行指针
                int* pg = planeG.data() + size_t(y) * w; // 绿行指针
                int* pb = planeB.data() + size_t(y) * w; // 蓝行指针
                prefix[0] = 0; // 前缀初值
                for (int x = 0; x < w; ++x) // 构建红前缀
                    prefix[x + 1] = prefix[x] + pr[x]; // 累加
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const int l = std::max(0, x - r); // 左边界
                    const int rr = std::min(w - 1, x + r); // 右边界
                    pr[x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 红均值
                }
                prefix[0] = 0; // 重置前缀
                for (int x = 0; x < w; ++x) // 绿色前缀
                    prefix[x + 1] = prefix[x] + pg[x]; // 累加
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const int l = std::max(0, x - r); // 左
                    const int rr = std::min(w - 1, x + r); // 右
                    pg[x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 绿均值
                }
                prefix[0] = 0; // 重置
                for (int x = 0; x < w; ++x) // 蓝色前缀
                    prefix[x + 1] = prefix[x] + pb[x]; // 累加
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const int l = std::max(0, x - r); // 左
                    const int rr = std::min(w - 1, x + r); // 右
                    pb[x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 蓝均值
                }
            }
        });
        // 纵向滑动求和（按列并行）
        xuParallelFor(w, [&](int x0, int x1)
        {
            // 并行纵向
            std::vector<int> prefix(h + 1); // 列前缀和
            for (int x = x0; x < x1; ++x) // 每列
            {
                prefix[0] = 0; // 重置
                for (int y = 0; y < h; ++y) // 红前缀
                    prefix[y + 1] = prefix[y] + planeR[size_t(y) * w + x]; // 累加
                for (int y = 0; y < h; ++y) // 每像素
                {
                    const int t = std::max(0, y - r); // 上边界
                    const int bb = std::min(h - 1, y + r); // 下边界
                    const int sum = prefix[bb + 1] - prefix[t]; // 窗口和
                    const int avg = sum / (bb - t + 1); // 均值
                    QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 输出行
                    QRgb p = line[x]; // 原像素
                    line[x] = qRgba(avg, qGreen(p), qBlue(p), qAlpha(p)); // 写红
                }
                prefix[0] = 0; // 重置
                for (int y = 0; y < h; ++y) // 绿前缀
                    prefix[y + 1] = prefix[y] + planeG[size_t(y) * w + x]; // 累加
                for (int y = 0; y < h; ++y) // 每像素
                {
                    const int t = std::max(0, y - r); // 上
                    const int bb = std::min(h - 1, y + r); // 下
                    const int avg = (prefix[bb + 1] - prefix[t]) / (bb - t + 1); // 均值
                    QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                    QRgb p = line[x]; // 像素
                    line[x] = qRgba(qRed(p), avg, qBlue(p), qAlpha(p)); // 写绿
                }
                prefix[0] = 0; // 重置
                for (int y = 0; y < h; ++y) // 蓝前缀
                    prefix[y + 1] = prefix[y] + planeB[size_t(y) * w + x]; // 累加
                for (int y = 0; y < h; ++y) // 每像素
                {
                    const int t = std::max(0, y - r); // 上
                    const int bb = std::min(h - 1, y + r); // 下
                    const int avg = (prefix[bb + 1] - prefix[t]) / (bb - t + 1); // 均值
                    QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                    QRgb p = line[x]; // 像素
                    line[x] = qRgba(qRed(p), qGreen(p), avg, qAlpha(p)); // 写蓝
                }
            }
        });
        return image; // 返回结果
    }

    // 高斯模糊（三次盒式近似）
    QImage gaussianBlur(const QImage& source, double sigma) // 高斯模糊
    {
        if (sigma <= 0.1) // 很小
            return xuToArgb32(source); // 原样
        const int r1 = std::max(1, int(std::lround(sigma * 0.75))); // 第一次半径
        const int r2 = std::max(1, int(std::lround(sigma * 0.6))); // 第二次
        QImage result = boxBlur(source, r1); // 第一次
        result = boxBlur(result, r2); // 第二次
        result = boxBlur(result, r1); // 第三次
        return result; // 返回
    }

    // 动感模糊
    QImage motionBlur(const QImage& source, double angleDegrees, int length) // 动感模糊
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || length <= 1) // 无需处理
            return image; // 返回
        const int w = image.width(); // 宽
        const int h = image.height(); // 高
        const double rad = angleDegrees * XU_DEG2RAD; // 弧度
        const double dx = std::cos(rad); // 方向 x
        const double dy = std::sin(rad); // 方向 y
        const int half = std::max(1, length / 2); // 半长
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    double r = 0, g = 0, b = 0, a = 0; // 累加器
                    for (int k = -half; k <= half; ++k) // 沿方向采样
                    {
                        const QRgb p = sampleBilinear(image, x + dx * k, y + dy * k); // 采样
                        r += qRed(p); // 红
                        g += qGreen(p); // 绿
                        b += qBlue(p); // 蓝
                        a += qAlpha(p); // 透明
                    }
                    const double n = double(half * 2 + 1); // 样本数
                    outLine[x] = qRgba(xuClampInt(int(r / n + 0.5), 0, 255), xuClampInt(int(g / n + 0.5), 0, 255),
                                       xuClampInt(int(b / n + 0.5), 0, 255),
                                       xuClampInt(int(a / n + 0.5), 0, 255)); // 写入
                }
            }
        });
        return output; // 返回
    }

    // 径向模糊
    QImage radialBlur(const QImage& source, int strength) // 径向模糊
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || strength <= 0) // 无需处理
            return image; // 返回
        const int w = image.width(); // 宽
        const int h = image.height(); // 高
        const double cx = (w - 1) / 2.0; // 中心 x
        const double cy = (h - 1) / 2.0; // 中心 y
        const int samples = std::min(24, std::max(4, strength)); // 采样数
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    double r = 0, g = 0, b = 0, a = 0; // 累加
                    for (int k = 0; k < samples; ++k) // 沿径向采样
                    {
                        const double t = 1.0 - double(k) / samples * (strength / 100.0); // 缩放
                        const QRgb p = sampleBilinear(image, cx + (x - cx) * t, cy + (y - cy) * t); // 采样
                        r += qRed(p); // 红
                        g += qGreen(p); // 绿
                        b += qBlue(p); // 蓝
                        a += qAlpha(p); // 透明
                    }
                    outLine[x] = qRgba(xuClampInt(int(r / samples + 0.5), 0, 255),
                                       xuClampInt(int(g / samples + 0.5), 0, 255),
                                       xuClampInt(int(b / samples + 0.5), 0, 255),
                                       xuClampInt(int(a / samples + 0.5), 0, 255)); // 写入
                }
            }
        });
        return output; // 返回
    }

    // 反锐化掩模
    QImage unsharpMask(const QImage& source, double radius, double amount, double threshold) // 锐化
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || std::fabs(amount) <= 1e-6) // 无需处理（负值表示柔化）
            return image; // 返回
        const QImage blurred = gaussianBlur(image, std::max(0.3, radius)); // 模糊版本
        const int w = image.width(); // 宽
        const double thr = threshold * 2.55; // 阈值换算到 0..255
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                const QRgb* blurLine = reinterpret_cast<const QRgb*>(blurred.constScanLine(y)); // 模糊行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const QRgb bp = blurLine[x]; // 模糊像素
                    const int dr = qRed(p) - qRed(bp); // 红差异
                    const int dg = qGreen(p) - qGreen(bp); // 绿差异
                    const int db = qBlue(p) - qBlue(bp); // 蓝差异
                    const int maxDiff = std::max(std::abs(dr), std::max(std::abs(dg), std::abs(db))); // 最大差异
                    if (maxDiff < thr) // 小于阈值不锐化
                        continue; // 保留原样
                    const int r = xuClampInt(int(qRed(p) + dr * amount), 0, 255); // 增强红
                    const int g = xuClampInt(int(qGreen(p) + dg * amount), 0, 255); // 增强绿
                    const int b = xuClampInt(int(qBlue(p) + db * amount), 0, 255); // 增强蓝
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 边缘保留降噪
    QImage denoise(const QImage& source, double luma, double chroma) // 降噪
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || (luma <= 0.0 && chroma <= 0.0)) // 无需处理
            return image; // 返回
        const int w = image.width(); // 宽
        const int h = image.height(); // 高
        const double sigma = std::max(1.0, luma / 100.0 * 55.0); // 亮度相似度阈值
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb center = reinterpret_cast<const QRgb*>(image.constScanLine(y))[x]; // 中心
                    double sumR = 0, sumG = 0, sumB = 0, sumW = 0; // 加权累加
                    for (int dy = -1; dy <= 1; ++dy) // 3x3 窗口
                    {
                        const int yy = xuClampInt(y + dy, 0, h - 1); // 邻域 y
                        const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(yy)); // 邻域行
                        for (int dx = -1; dx <= 1; ++dx) // 邻域 x
                        {
                            const int xx = xuClampInt(x + dx, 0, w - 1); // 邻域坐标
                            const QRgb p = line[xx]; // 邻域像素
                            const double diff = std::abs(qRed(p) - qRed(center)) + std::abs(qGreen(p) - qGreen(center))
                                + std::abs(qBlue(p) - qBlue(center)); // 颜色差
                            const double weight = std::exp(-(diff * diff) / (2.0 * sigma * sigma + 1e-6)); // 高斯权重
                            sumR += qRed(p) * weight; // 红加权
                            sumG += qGreen(p) * weight; // 绿加权
                            sumB += qBlue(p) * weight; // 蓝加权
                            sumW += weight; // 权重和
                        }
                    }
                    const double keep = 1.0 - luma / 200.0; // 保留中心的比例
                    const int r = xuClampInt(int(qRed(center) * keep + (sumR / sumW) * (1.0 - keep)), 0, 255); // 混合
                    const int g = xuClampInt(int(qGreen(center) * keep + (sumG / sumW) * (1.0 - keep)), 0, 255);
                    const int b = xuClampInt(int(qBlue(center) * keep + (sumB / sumW) * (1.0 - keep)), 0, 255);
                    outLine[x] = qRgba(r, g, b, qAlpha(center)); // 写入
                }
            }
        });
        QImage result = output; // 先处理亮度
        if (chroma > 0.0) // 色彩降噪
        {
            const QImage blurred = boxBlur(result, 1); // 轻微模糊
            const double mix = chroma / 100.0 * 0.7; // 混合比例
            xuParallelRows(h, [&](int y0, int y1)
            {
                // 并行
                for (int y = y0; y < y1; ++y) // 每行
                {
                    QRgb* line = reinterpret_cast<QRgb*>(result.scanLine(y)); // 行
                    const QRgb* bLine = reinterpret_cast<const QRgb*>(blurred.constScanLine(y)); // 模糊行
                    for (int x = 0; x < w; ++x) // 每像素
                    {
                        const QRgb p = line[x]; // 原像素
                        const QRgb bp = bLine[x]; // 模糊
                        // 用 YCbCr 近似，只混合色度，保留亮度
                        const double y0v = xuLuma709(qRed(p), qGreen(p), qBlue(p)); // 亮度
                        const double y1v = xuLuma709(qRed(bp), qGreen(bp), qBlue(bp)); // 模糊亮度
                        const double dr = (qRed(bp) - y1v) - (qRed(p) - y0v); // 红色度差
                        const double dg = (qGreen(bp) - y1v) - (qGreen(p) - y0v); // 绿色度差
                        const double db = (qBlue(bp) - y1v) - (qBlue(p) - y0v); // 蓝色度差
                        const int r = xuClampInt(int(qRed(p) + dr * mix), 0, 255); // 混入色度
                        const int g = xuClampInt(int(qGreen(p) + dg * mix), 0, 255);
                        const int b = xuClampInt(int(qBlue(p) + db * mix), 0, 255);
                        line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                    }
                }
            });
        }
        return result; // 返回
    }

    // 清晰度
    QImage clarity(const QImage& source, double amount, int radius) // 清晰度
    {
        if (std::fabs(amount) < 1e-6) // 无需处理
            return xuToArgb32(source); // 返回
        const double factor = amount / 100.0 * 0.9; // 强度
        return unsharpMask(source, std::max(2, radius), factor, 0.0); // 用大半径锐化模拟局部对比
    }

    // 去雾
    QImage dehaze(const QImage& source, double amount) // 去雾
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || std::fabs(amount) < 1e-6) // 无需处理
            return image; // 返回
        const int w = image.width(); // 宽
        const int h = image.height(); // 高
        const int radius = std::max(2, std::min(w, h) / 40); // 雾霾估计半径
        const QImage veil = boxBlur(image, radius); // 雾霾层估计
        const double k = amount / 100.0; // 强度
        if (k < 0.0) // 负值：增加雾感，降低通透度
        {
            const double mix = std::min(1.0, -k) * 0.85; // 混合比例
            xuParallelRows(h, [&](int y0, int y1)
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                    const QRgb* veilLine = reinterpret_cast<const QRgb*>(veil.constScanLine(y)); // 雾行
                    for (int x = 0; x < w; ++x) // 每像素
                    {
                        const QRgb p = line[x]; // 原像素
                        const QRgb v = veilLine[x]; // 模糊层
                        // 雾的目标色：模糊层与浅灰混合，模拟空气中的散射光
                        const double tr = qRed(v) * 0.55 + 245.0 * 0.45; // 红
                        const double tg = qGreen(v) * 0.55 + 245.0 * 0.45; // 绿
                        const double tb = qBlue(v) * 0.55 + 245.0 * 0.45; // 蓝
                        line[x] = qRgba(xuClampInt(int(qRed(p) * (1.0 - mix) + tr * mix), 0, 255),
                                        xuClampInt(int(qGreen(p) * (1.0 - mix) + tg * mix), 0, 255),
                                        xuClampInt(int(qBlue(p) * (1.0 - mix) + tb * mix), 0, 255),
                                        qAlpha(p)); // 写入
                    }
                }
            });
            return image; // 返回
        }
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                const QRgb* veilLine = reinterpret_cast<const QRgb*>(veil.constScanLine(y)); // 雾行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const QRgb v = veilLine[x]; // 雾像素
                    const int dark = std::min(qRed(v), std::min(qGreen(v), qBlue(v))); // 暗通道
                    const double t = xuClamp(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0); // 透射率
                    const int r = xuUnitToByte((qRed(p) / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15); // 去雾
                    const int g = xuUnitToByte((qGreen(p) / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15);
                    const int b = xuUnitToByte((qBlue(p) / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15);
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 3x3 卷积
    QImage convolve3x3(const QImage& source, const double kernel[9], double bias, bool grayResult) // 卷积
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull()) // 空图
            return image; // 返回
        const int w = image.width(); // 宽
        const int h = image.height(); // 高
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    double sumR = 0, sumG = 0, sumB = 0; // 累加
                    for (int ky = -1; ky <= 1; ++ky) // 3x3
                    {
                        const int yy = xuClampInt(y + ky, 0, h - 1); // 邻域 y
                        const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(yy)); // 邻域行
                        for (int kx = -1; kx <= 1; ++kx) // 3x3
                        {
                            const int xx = xuClampInt(x + kx, 0, w - 1); // 邻域 x
                            const QRgb p = line[xx]; // 邻域像素
                            const double kv = kernel[(ky + 1) * 3 + (kx + 1)]; // 卷积核系数
                            sumR += qRed(p) * kv; // 红
                            sumG += qGreen(p) * kv; // 绿
                            sumB += qBlue(p) * kv; // 蓝
                        }
                    }
                    const QRgb p = reinterpret_cast<const QRgb*>(image.constScanLine(y))[x]; // 原像素
                    if (grayResult) // 输出灰度
                    {
                        const int gray = xuClampInt(int((sumR + sumG + sumB) / 3.0 + bias + 0.5), 0, 255); // 平均
                        outLine[x] = qRgba(gray, gray, gray, qAlpha(p)); // 写入
                    }
                    else // 输出彩色
                    {
                        outLine[x] = qRgba(xuClampInt(int(sumR + bias + 0.5), 0, 255),
                                           xuClampInt(int(sumG + bias + 0.5), 0, 255),
                                           xuClampInt(int(sumB + bias + 0.5), 0, 255), qAlpha(p)); // 写入
                    }
                }
            }
        });
        return output; // 返回
    }

    // Sobel
    QImage sobel(const QImage& source) // 边缘检测
    {
        QImage gray = toGrayscale(source, 1, 1, 1); // 先灰度
        const int w = gray.width(); // 宽
        const int h = gray.height(); // 高
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    int gx = 0, gy = 0; // 梯度
                    const int kx[9] = {-1, 0, 1, -2, 0, 2, -1, 0, 1}; // 横向核
                    const int ky[9] = {-1, -2, -1, 0, 0, 0, 1, 2, 1}; // 纵向核
                    for (int j = -1; j <= 1; ++j) // 3x3
                    {
                        const int yy = xuClampInt(y + j, 0, h - 1); // 邻域 y
                        const QRgb* line = reinterpret_cast<const QRgb*>(gray.constScanLine(yy)); // 行
                        for (int i = -1; i <= 1; ++i) // 3x3
                        {
                            const int xx = xuClampInt(x + i, 0, w - 1); // 邻域 x
                            const int v = qRed(line[xx]); // 灰度
                            const int idx = (j + 1) * 3 + (i + 1); // 核下标
                            gx += v * kx[idx]; // 横向梯度
                            gy += v * ky[idx]; // 纵向梯度
                        }
                    }
                    const int magnitude = xuClampInt(int(std::sqrt(double(gx * gx + gy * gy))), 0, 255); // 幅值
                    outLine[x] = qRgba(magnitude, magnitude, magnitude, 255); // 写成灰度
                }
            }
        });
        return output; // 返回
    }

    // 边缘叠加
    QImage sobelOverlay(const QImage& source, int threshold, double opacity) // 边缘叠加
    {
        QImage image = xuToArgb32(source); // 统一格式
        const QImage edges = sobel(image); // 边缘图
        const int w = image.width(); // 宽
        const double a = xuClamp(opacity, 0.0, 1.0); // 不透明度
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                const QRgb* edgeLine = reinterpret_cast<const QRgb*>(edges.constScanLine(y)); // 边缘行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const int e = qRed(edgeLine[x]); // 边缘强度
                    if (e < threshold) // 低于阈值
                        continue; // 跳过
                    const QRgb p = line[x]; // 原像素
                    const int r = xuClampInt(int(qRed(p) * (1 - a) + 255 * a), 0, 255); // 红色叠加
                    const int g = xuClampInt(int(qGreen(p) * (1 - a) * 0.6 + qGreen(p) * 0.4), 0, 255); // 压暗绿
                    const int b = xuClampInt(int(qBlue(p) * (1 - a) * 0.6 + qBlue(p) * 0.4), 0, 255); // 压暗蓝
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 固定阈值
    QImage thresholdFixed(const QImage& source, int threshold) // 固定阈值
    {
        QImage gray = toGrayscale(source, 1, 1, 1); // 灰度
        const int w = gray.width(); // 宽
        xuParallelRows(gray.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(gray.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const int v = qRed(p) > threshold ? 255 : 0; // 二值化
                    line[x] = qRgba(v, v, v, qAlpha(p)); // 写入
                }
            }
        });
        return gray; // 返回
    }

    // 自适应阈值
    QImage thresholdAdaptive(const QImage& source, int& usedThreshold) // 自适应阈值
    {
        QImage gray = toGrayscale(source, 1, 1, 1); // 灰度
        long long sum = 0; // 亮度总和
        long long count = 0; // 像素数
        for (int y = 0; y < gray.height(); y += 2) // 隔行采样加速
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(gray.constScanLine(y)); // 行
            for (int x = 0; x < gray.width(); x += 2) // 隔列采样
            {
                sum += qRed(line[x]); // 累加
                ++count; // 计数
            }
        }
        usedThreshold = count > 0 ? int(sum / count) : 128; // 平均亮度作阈值
        return thresholdFixed(gray, usedThreshold); // 复用固定阈值
    }

    // 色调分离
    QImage posterize(const QImage& source, int levels) // 色调分离
    {
        QImage image = xuToArgb32(source); // 统一格式
        const int n = xuClampInt(levels, 2, 32); // 级数限制
        int lut[256]; // LUT
        for (int i = 0; i < 256; ++i) // 构建
        {
            const int level = int(std::lround(double(i) / 255.0 * (n - 1))); // 量化
            lut[i] = int(std::lround(double(level) / (n - 1) * 255.0)); // 反量化
        }
        return applyChannelLuts(image, lut, lut, lut); // 应用
    }

    // 伪彩色
    QImage pseudoColor(const QImage& source) // 伪彩色
    {
        QImage image = xuToArgb32(source); // 统一格式
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const double luma = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    const double hue = 270.0 - 270.0 * luma; // 紫→红→黄→绿→青 的映射
                    double r = 0, g = 0, b = 0; // RGB
                    xuHsvToRgb(hue, 0.85, xuClamp(0.25 + luma * 0.9, 0.0, 1.0), r, g, b); // HSV→RGB
                    line[x] = qRgba(xuUnitToByte(r), xuUnitToByte(g), xuUnitToByte(b), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 对数变换
    QImage toneLog(const QImage& source, double strength) // 对数
    {
        QImage image = xuToArgb32(source); // 统一格式
        const double k = xuClamp(strength, 0.0, 1.0); // 强度
        const double denom = std::log(1.0 + 255.0); // 归一化分母
        int lut[256]; // LUT
        for (int i = 0; i < 256; ++i) // 构建
        {
            const double logV = std::log(1.0 + i) / denom * 255.0; // 对数曲线
            lut[i] = xuUnitToByte(xuLerp(i / 255.0, logV / 255.0, k)); // 与线性混合
        }
        return applyChannelLuts(image, lut, lut, lut); // 应用
    }

    // 反色
    QImage invert(const QImage& source) // 反色
    {
        QImage image = xuToArgb32(source); // 统一格式
        int lut[256]; // LUT
        for (int i = 0; i < 256; ++i) // 构建
            lut[i] = 255 - i; // 反相
        return applyChannelLuts(image, lut, lut, lut); // 应用
    }

    // 对比拉伸
    QImage contrastStretch(const QImage& source, int param) // 对比拉伸
    {
        QImage image = xuToArgb32(source); // 统一格式
        const double knee = xuClamp(param / 100.0, 0.05, 0.45); // 拐点
        int lut[256]; // LUT
        for (int i = 0; i < 256; ++i) // 构建
        {
            const double x = i / 255.0; // 输入
            double y = 0.0; // 输出
            if (x < knee) // 暗部
                y = x * (knee / std::max(1e-4, knee)) * 0.5; // 压暗
            else if (x > 1.0 - knee) // 亮部
                y = 1.0 - (1.0 - x) * 0.5; // 提亮
            else // 中间
                y = 0.5 + (x - 0.5) * 1.6; // 拉开对比
            lut[i] = xuUnitToByte(y); // 写入
        }
        return applyChannelLuts(image, lut, lut, lut); // 应用
    }

    // 像素化
    QImage pixelate(const QImage& source, int block) // 像素化
    {
        QImage image = xuToArgb32(source); // 统一格式
        const int b = xuClampInt(block, 2, 256); // 块大小
        const int w = image.width(); // 宽
        const int h = image.height(); // 高
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        for (int by = 0; by < h; by += b) // 逐块行
        {
            for (int bx = 0; bx < w; bx += b) // 逐块列
            {
                const int x1 = std::min(w, bx + b); // 块右
                const int y1 = std::min(h, by + b); // 块下
                long long r = 0, g = 0, bl = 0, a = 0, n = 0; // 累加
                for (int y = by; y < y1; ++y) // 块内行
                {
                    const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y)); // 行
                    for (int x = bx; x < x1; ++x) // 块内列
                    {
                        const QRgb p = line[x]; // 像素
                        r += qRed(p);
                        g += qGreen(p);
                        bl += qBlue(p);
                        a += qAlpha(p);
                        ++n; // 累加
                    }
                }
                const QRgb avg = qRgba(int(r / n), int(g / n), int(bl / n), int(a / n)); // 平均色
                for (int y = by; y < y1; ++y) // 填充块
                {
                    QRgb* line = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                    for (int x = bx; x < x1; ++x) // 块内列
                        line[x] = avg; // 写平均色
                }
            }
        }
        return output; // 返回
    }

    // 浮雕
    QImage emboss(const QImage& source) // 浮雕
    {
        const double kernel[9] = {-2, -1, 0, -1, 1, 1, 0, 1, 2}; // 浮雕核
        QImage result = convolve3x3(source, kernel, 128.0, true); // 卷积
        return result; // 返回
    }

    // 素描
    QImage sketch(const QImage& source) // 素描
    {
        QImage gray = toGrayscale(source, 1, 1, 1); // 灰度
        QImage inverted = invert(gray); // 反相
        QImage blurred = gaussianBlur(inverted, 6.0); // 大模糊
        const int w = gray.width(); // 宽
        xuParallelRows(gray.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(gray.scanLine(y)); // 灰度行
                const QRgb* bLine = reinterpret_cast<const QRgb*>(blurred.constScanLine(y)); // 模糊行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const int g = qRed(line[x]); // 灰度值
                    const int b = qRed(bLine[x]); // 模糊值
                    const int dodge = b >= 255 ? 255 : std::min(255, int(g * 255.0 / (255 - b + 1))); // 颜色减淡
                    line[x] = qRgba(dodge, dodge, dodge, qAlpha(line[x])); // 写入
                }
            }
        });
        return gray; // 返回
    }

    // 双色调
    QImage duotone(const QImage& source, const QColor& shadow, const QColor& highlight) // 双色调
    {
        QImage image = xuToArgb32(source); // 统一格式
        const int w = image.width(); // 宽
        const int sr = shadow.red(), sg = shadow.green(), sb = shadow.blue(); // 暗部颜色
        const int hr = highlight.red(), hg = highlight.green(), hb = highlight.blue(); // 亮部颜色
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const double t = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    line[x] = qRgba(int(sr + (hr - sr) * t), int(sg + (hg - sg) * t),
                                    int(sb + (hb - sb) * t), qAlpha(p)); // 插值
                }
            }
        });
        return image; // 返回
    }

    // 暗角
    QImage vignette(const QImage& source, double amount, double midpoint, double feather) // 暗角
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull() || std::fabs(amount) < 1e-6) // 无需处理
            return image; // 返回
        const int w = image.width(); // 宽
        const int h = image.height(); // 高
        const double cx = (w - 1) / 2.0; // 中心
        const double cy = (h - 1) / 2.0; // 中心
        const double maxDist = std::sqrt(cx * cx + cy * cy); // 最大距离
        const double mid = xuClamp(midpoint / 100.0, 0.05, 0.95); // 起始位置
        const double featherK = xuClamp(feather / 100.0, 0.01, 1.0); // 羽化
        const double strength = amount / 100.0; // 强度
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const double dx = (x - cx) / maxDist; // 归一化距离 x
                    const double dy = (y - cy) / maxDist; // 归一化距离 y
                    const double dist = std::sqrt(dx * dx + dy * dy); // 距离
                    const double t = xuSmoothStep(mid, mid + featherK, dist); // 平滑遮罩
                    const double factor = 1.0 + strength * t; // 正数压暗，负数提亮
                    const QRgb p = line[x]; // 像素
                    line[x] = qRgba(xuUnitToByte(qRed(p) / 255.0 * factor),
                                    xuUnitToByte(qGreen(p) / 255.0 * factor),
                                    xuUnitToByte(qBlue(p) / 255.0 * factor), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 柔光
    QImage softGlow(const QImage& source, double threshold, double amount, double radius) // 柔光
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (amount <= 0.0) // 无强度
            return image; // 返回
        const QImage blurred = gaussianBlur(image, std::max(2.0, radius)); // 模糊
        const double thr = xuClamp(threshold / 100.0, 0.0, 1.0); // 阈值
        const double k = xuClamp(amount / 100.0, 0.0, 1.0); // 强度
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                const QRgb* bLine = reinterpret_cast<const QRgb*>(blurred.constScanLine(y)); // 模糊行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const QRgb b = bLine[x]; // 模糊像素
                    const double luma = xuLuma709(qRed(b), qGreen(b), qBlue(b)) / 255.0; // 模糊亮度
                    const double mask = xuSmoothStep(thr, 1.0, luma); // 只让高光溢出
                    const double r = qRed(p) + qRed(b) * mask * k * 0.6; // 红
                    const double g = qGreen(p) + qGreen(b) * mask * k * 0.6; // 绿
                    const double bl = qBlue(p) + qBlue(b) * mask * k * 0.6; // 蓝
                    line[x] = qRgba(xuUnitToByte(r / 255.0), xuUnitToByte(g / 255.0),
                                    xuUnitToByte(bl / 255.0), qAlpha(p)); // 写入（屏幕混合）
                }
            }
        });
        return image; // 返回
    }

    // 光晕
    QImage halation(const QImage& source, double amount, double scale, double protectEv) // 光晕
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (amount <= 0.0) // 无强度
            return image; // 返回
        const double k = xuClamp(amount / 100.0, 0.0, 1.0); // 强度
        const double sigma = std::max(2.0, std::min(image.width(), image.height()) / 90.0 * scale); // 扩散半径
        const QImage blurred = gaussianBlur(image, sigma); // 模糊高光
        const double protect = xuClamp(1.0 - protectEv / 10.0, 0.15, 1.0); // 高光保护
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                const QRgb* bLine = reinterpret_cast<const QRgb*>(blurred.constScanLine(y)); // 模糊行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const QRgb b = bLine[x]; // 模糊
                    const double luma = xuLuma709(qRed(b), qGreen(b), qBlue(b)) / 255.0; // 亮度
                    const double mask = xuSmoothStep(0.55, 1.0, luma) * protect; // 高光掩膜
                    const int r = xuClampInt(int(qRed(p) + 200 * mask * k), 0, 255); // 红溢出最多
                    const int g = xuClampInt(int(qGreen(p) + 70 * mask * k), 0, 255); // 绿少量
                    const int bl = xuClampInt(int(qBlue(p) + 25 * mask * k), 0, 255); // 蓝极少
                    line[x] = qRgba(r, g, bl, qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 眩光
    QImage glare(const QImage& source, double amount, double threshold) // 眩光
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (amount <= 0.0) // 无强度
            return image; // 返回
        const double k = xuClamp(amount / 100.0, 0.0, 1.0); // 强度
        const QImage blurred = gaussianBlur(image, std::max(6.0, std::min(image.width(), image.height()) / 25.0));
        // 大范围模糊
        const double thr = xuClamp(threshold / 100.0, 0.0, 1.0); // 阈值
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                const QRgb* bLine = reinterpret_cast<const QRgb*>(blurred.constScanLine(y)); // 模糊行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const QRgb b = bLine[x]; // 模糊
                    const double luma = xuLuma709(qRed(b), qGreen(b), qBlue(b)) / 255.0; // 亮度
                    const double mask = xuSmoothStep(thr, 1.0, luma); // 高光掩膜
                    const int r = xuClampInt(int(qRed(p) + 255 * mask * k * 0.5), 0, 255); // 泛白
                    const int g = xuClampInt(int(qGreen(p) + 255 * mask * k * 0.5), 0, 255);
                    const int bl = xuClampInt(int(qBlue(p) + 255 * mask * k * 0.5), 0, 255);
                    line[x] = qRgba(r, g, bl, qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 柔光镜
    QImage diffusion(const QImage& source, int type, double strength) // 柔光镜
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (strength <= 0.0) // 无强度
            return image; // 返回
        const double k = xuClamp(strength / 100.0, 0.0, 1.0); // 强度
        const QImage blurred = gaussianBlur(image, std::max(2.0, std::min(image.width(), image.height()) / 120.0));
        // 模糊
        const int w = image.width(); // 宽
        double tintR = 1.0, tintG = 1.0, tintB = 1.0; // 颜色倾向
        if (type == 0)
        {
            tintR = 1.05;
            tintG = 1.0;
            tintB = 0.94;
        } // 黑柔偏暖
        else if (type == 1)
        {
            tintR = 1.02;
            tintG = 1.02;
            tintB = 1.02;
        } // 白柔中性
        else
        {
            tintR = 1.04;
            tintG = 0.98;
            tintB = 1.06;
        } // 珠光偏洋红
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                const QRgb* bLine = reinterpret_cast<const QRgb*>(blurred.constScanLine(y)); // 模糊行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 原像素
                    const QRgb b = bLine[x]; // 模糊
                    const double r = qRed(p) * (1 - k * 0.6) + qRed(b) * k * 0.6 * tintR; // 混合
                    const double g = qGreen(p) * (1 - k * 0.6) + qGreen(b) * k * 0.6 * tintG;
                    const double bl = qBlue(p) * (1 - k * 0.6) + qBlue(b) * k * 0.6 * tintB;
                    line[x] = qRgba(xuUnitToByte(r / 255.0), xuUnitToByte(g / 255.0),
                                    xuUnitToByte(bl / 255.0), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 场景宽容度
    QImage sceneLatitude(const QImage& source, double highlightRoom, double shadowRoom, double rolloff) // 宽容度
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (std::fabs(highlightRoom) < 1e-6 && std::fabs(shadowRoom) < 1e-6) // 无需处理
            return image; // 返回
        const double m = std::max(1.0, rolloff); // 过渡指数
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const double r = qRed(p) / 255.0; // 红
                    const double g = qGreen(p) / 255.0; // 绿
                    const double b = qBlue(p) / 255.0; // 蓝
                    const double luma = xuLuma709f(r, g, b); // 亮度
                    double mapped = luma; // 映射后亮度
                    if (highlightRoom > 0.0 && luma > 0.5) // 高光压缩
                    {
                        const double xNorm = (luma - 0.5) / 0.5; // 归一化
                        mapped = 0.5 + 0.5 * std::pow(xNorm, 1.0 / (1.0 + highlightRoom * 0.25)); // 软压缩
                    }
                    if (shadowRoom > 0.0 && luma < 0.5) // 阴影提亮
                    {
                        const double xNorm = (0.5 - luma) / 0.5; // 归一化
                        mapped = 0.5 - 0.5 * std::pow(xNorm, 1.0 + shadowRoom * 0.25); // 软提升
                    }
                    const double ratio = luma > 1e-5 ? mapped / luma : 1.0; // 亮度比例
                    const double scaled = 1.0 + (ratio - 1.0) * (1.0 / m); // 用 rolloff 调整混合
                    line[x] = qRgba(xuUnitToByte(r * scaled), xuUnitToByte(g * scaled),
                                    xuUnitToByte(b * scaled), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 对比遮罩
    QImage contrastMask(const QImage& source, double highlights, double shadows) // 对比遮罩
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (std::fabs(highlights) < 1e-6 && std::fabs(shadows) < 1e-6) // 无需处理
            return image; // 返回
        const QImage base = gaussianBlur(image, std::max(8.0, std::min(image.width(), image.height()) / 18.0)); // 低频
        const double hi = highlights / 100.0; // 高光
        const double sh = shadows / 100.0; // 阴影
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                const QRgb* bLine = reinterpret_cast<const QRgb*>(base.constScanLine(y)); // 低频行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const QRgb bp = bLine[x]; // 低频
                    const double local = xuLuma709(qRed(bp), qGreen(bp), qBlue(bp)) / 255.0; // 局部亮度
                    const double highMask = xuSmoothStep(0.5, 1.0, local); // 高光权重
                    const double lowMask = 1.0 - highMask; // 阴影权重
                    const double delta = hi * highMask * 55.0 + sh * lowMask * 55.0; // 增益
                    line[x] = qRgba(xuClampInt(int(qRed(p) + delta), 0, 255),
                                    xuClampInt(int(qGreen(p) + delta), 0, 255),
                                    xuClampInt(int(qBlue(p) + delta), 0, 255), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 胶片颗粒
    QImage filmGrain(const QImage& source, double amount, double size, double roughness, double colorRatio) // 颗粒
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (amount <= 0.0) // 无强度
            return image; // 返回
        const int w = image.width(); // 宽
        const int h = image.height(); // 高
        const double k = xuClamp(amount / 100.0, 0.0, 1.0) * 42.0; // 基础幅度
        const double block = xuClamp(size, 0.5, 4.0); // 颗粒尺寸
        const double rough = xuClamp(roughness / 100.0, 0.0, 1.0); // 粗糙度
        const double color = xuClamp(colorRatio / 100.0, 0.0, 1.0); // 彩色比例
        const int step = std::max(1, int(std::lround(block * 1.5))); // 采样步长
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const double luma = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    const double weight = 0.35 + 0.65 * (1.0 - std::fabs(luma - 0.5) * 2.0); // 中间调颗粒最明显
                    const double n0 = noiseHash(x / step, y / step, 1337); // 颗粒噪声
                    const double n1 = noiseHash(x / step, y / step, 7331); // 彩色噪声 1
                    const double n2 = noiseHash(x / step, y / step, 4242); // 彩色噪声 2
                    const double mono = n0 * k * weight * (1.0 - rough * 0.3); // 单色颗粒
                    const double cr = xuLerp(mono, n1 * k * weight, color); // 彩色红
                    const double cg = xuLerp(mono, n2 * k * weight, color); // 彩色绿
                    const double cb = xuLerp(mono, n0 * k * weight, color); // 彩色蓝
                    line[x] = qRgba(xuClampInt(int(qRed(p) + cr), 0, 255),
                                    xuClampInt(int(qGreen(p) + cg), 0, 255),
                                    xuClampInt(int(qBlue(p) + cb), 0, 255), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 八色区 HSL
    QImage applyHslBands(const QImage& source, const double hue[8], const double sat[8], const double lum[8]) // HSL
    {
        QImage image = xuToArgb32(source); // 统一格式
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    QRgb p = line[x]; // 像素
                    double r = qRed(p) / 255.0; // 红
                    double g = qGreen(p) / 255.0; // 绿
                    double b = qBlue(p) / 255.0; // 蓝
                    double h = 0, s = 0, v = 0; // HSV
                    xuRgbToHsv(r, g, b, h, s, v); // 转 HSV
                    const int band = xuClampInt(int(h / 45.0), 0, 7); // 45 度一个区
                    const double center = band * 45.0 + 22.5; // 区中心
                    double distance = std::fabs(h - center); // 距中心
                    if (distance > 180.0) distance = 360.0 - distance; // 环形距离
                    const double weight = std::max(0.0, 1.0 - distance / 30.0); // 平滑权重
                    if (weight > 0.0) // 只影响本区
                    {
                        h = std::fmod(h + hue[band] * 0.3 * weight + 360.0, 360.0); // 色相
                        s = xuClamp(s * (1.0 + sat[band] / 100.0 * weight), 0.0, 1.0); // 饱和
                        v = xuClamp(v * (1.0 + lum[band] / 100.0 * weight), 0.0, 1.0); // 明度
                        xuHsvToRgb(h, s, v, r, g, b); // 转回 RGB
                    }
                    line[x] = qRgba(xuUnitToByte(r), xuUnitToByte(g), xuUnitToByte(b), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 分离色调
    QImage applySplitTone(const QImage& source, double shadowHue, double shadowSat,
                          double highlightHue, double highlightSat, double balance) // 分离色调
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (shadowSat <= 0.0 && highlightSat <= 0.0) // 无需处理
            return image; // 返回
        double sr = 0, sg = 0, sb = 0, hr = 0, hg = 0, hb = 0; // 两端颜色
        xuHsvToRgb(shadowHue, 1.0, 1.0, sr, sg, sb); // 阴影颜色
        xuHsvToRgb(highlightHue, 1.0, 1.0, hr, hg, hb); // 高光颜色
        const double split = xuClamp(0.5 + balance / 200.0, 0.0, 1.0); // 分界
        const double sAmount = xuClamp(shadowSat / 100.0, 0.0, 1.0) * 0.35; // 阴影强度
        const double hAmount = xuClamp(highlightSat / 100.0, 0.0, 1.0) * 0.35; // 高光强度
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const double luma = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    const double shadowMask = (1.0 - xuSmoothStep(0.0, split, luma)) * sAmount; // 阴影权重
                    const double highMask = xuSmoothStep(split, 1.0, luma) * hAmount; // 高光权重
                    const int r = xuClampInt(
                        int(qRed(p) * (1 - shadowMask - highMask) + sr * 255 * shadowMask + hr * 255 * highMask), 0,
                        255); // 红
                    const int g = xuClampInt(
                        int(qGreen(p) * (1 - shadowMask - highMask) + sg * 255 * shadowMask + hg * 255 * highMask), 0,
                        255); // 绿
                    const int b = xuClampInt(
                        int(qBlue(p) * (1 - shadowMask - highMask) + sb * 255 * shadowMask + hb * 255 * highMask), 0,
                        255); // 蓝
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 三色调平衡
    QImage applyColorBalance(const QImage& source, const double shadow[3], const double mid[3],
                             const double high[3]) // 颜色平衡
    {
        QImage image = xuToArgb32(source); // 统一格式
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const double luma = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    const double sw = (1.0 - luma) * (1.0 - luma); // 阴影权重
                    const double mw = 1.0 - std::fabs(luma - 0.5) * 2.0; // 中间调权重
                    const double hw = luma * luma; // 高光权重
                    const double r = qRed(p) + (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2; // 红偏移
                    const double g = qGreen(p) + (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2; // 绿偏移
                    const double b = qBlue(p) + (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2; // 蓝偏移
                    line[x] = qRgba(xuUnitToByte(r / 255.0), xuUnitToByte(g / 255.0),
                                    xuUnitToByte(b / 255.0), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }

    // 灰世界白平衡
    void estimateGrayWorld(const QImage& source, double& gainR, double& gainG, double& gainB) // 灰世界
    {
        long long sumR = 0, sumG = 0, sumB = 0, count = 0; // 累加器
        const int stepX = std::max(1, source.width() / 320); // 采样步长
        const int stepY = std::max(1, source.height() / 240); // 采样步长
        for (int y = 0; y < source.height(); y += stepY) // 逐行采样
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(source.constScanLine(y)); // 行
            for (int x = 0; x < source.width(); x += stepX) // 逐列采样
            {
                const QRgb p = line[x]; // 像素
                const int luma = int(xuLuma709(qRed(p), qGreen(p), qBlue(p))); // 亮度
                if (luma < 20 || luma > 240) // 排除过黑过白
                    continue; // 跳过
                sumR += qRed(p); // 红
                sumG += qGreen(p); // 绿
                sumB += qBlue(p); // 蓝
                ++count; // 计数
            }
        }
        const double avgR = count ? double(sumR) / count : 128.0; // 平均红
        const double avgG = count ? double(sumG) / count : 128.0; // 平均绿
        const double avgB = count ? double(sumB) / count : 128.0; // 平均蓝
        const double gray = (avgR + avgG + avgB) / 3.0; // 目标灰
        gainR = xuClamp(gray / std::max(1.0, avgR), 0.4, 2.5); // 红增益
        gainG = xuClamp(gray / std::max(1.0, avgG), 0.4, 2.5); // 绿增益
        gainB = xuClamp(gray / std::max(1.0, avgB), 0.4, 2.5); // 蓝增益
    }

    // 自动曝光
    double estimateAutoExposureEv(const QImage& source) // 自动曝光
    {
        const int stepX = std::max(1, source.width() / 400); // 采样步长
        const int stepY = std::max(1, source.height() / 300); // 采样步长
        std::vector<int> samples; // 亮度样本
        samples.reserve(size_t(source.width() / stepX + 1) * size_t(source.height() / stepY + 1)); // 预分配
        for (int y = 0; y < source.height(); y += stepY) // 逐行
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(source.constScanLine(y)); // 行
            for (int x = 0; x < source.width(); x += stepX) // 逐列
            {
                const QRgb p = line[x]; // 像素
                samples.push_back(int(xuLuma709(qRed(p), qGreen(p), qBlue(p)))); // 收集亮度
            }
        }
        if (samples.empty()) // 没有样本
            return 0.0; // 不调整
        std::nth_element(samples.begin(), samples.begin() + samples.size() / 2, samples.end()); // 中位数
        const double median = std::max(1.0, double(samples[samples.size() / 2])); // 中位亮度
        const double target = 0.46 * 255.0; // 目标中灰
        return xuClamp(std::log2(target / median), -3.0, 3.0); // 计算 EV
    }

    // 直方图
    XuHistogramData histogram(const QImage& source) // 直方图
    {
        XuHistogramData data; // 结果
        const int w = source.width(); // 宽
        const int h = source.height(); // 高
        if (w <= 0 || h <= 0) // 空图
            return data; // 返回
        std::vector<int> red(256, 0), green(256, 0), blue(256, 0), luma(256, 0); // 四条曲线
        xuParallelRows(h, [&](int y0, int y1)
        {
            // 并行统计
            std::vector<int> lr(256, 0), lg(256, 0), lb(256, 0), ll(256, 0); // 线程局部
            for (int y = y0; y < y1; ++y) // 每行
            {
                const QRgb* line = reinterpret_cast<const QRgb*>(source.constScanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    ++lr[qRed(p)]; // 红
                    ++lg[qGreen(p)]; // 绿
                    ++lb[qBlue(p)]; // 蓝
                    ++ll[xuClampInt(int(xuLuma709(qRed(p), qGreen(p), qBlue(p))), 0, 255)]; // 亮度
                }
            }
            // 合并到全局（加锁会拖慢，直接分区间并不安全，因此用临界区）
            static QMutex mergeMutex; // 合并锁
            QMutexLocker locker(&mergeMutex); // 加锁
            for (int i = 0; i < 256; ++i) // 合并通道
            {
                red[i] += lr[i]; // 红
                green[i] += lg[i]; // 绿
                blue[i] += lb[i]; // 蓝
                luma[i] += ll[i]; // 亮度
            }
        });
        for (int i = 0; i < 256; ++i) // 复制结果
        {
            data.red[i] = red[i]; // 红
            data.green[i] = green[i]; // 绿
            data.blue[i] = blue[i]; // 蓝
            data.luma[i] = luma[i]; // 亮度
            data.maxCount = std::max(data.maxCount, std::max(red[i], std::max(green[i], blue[i]))); // 最大值
        }
        return data; // 返回
    }

    // 平均颜色
    QColor averageColor(const QImage& source) // 平均色
    {
        long long r = 0, g = 0, b = 0, n = 0; // 累加器
        const int stepX = std::max(1, source.width() / 200); // 步长
        const int stepY = std::max(1, source.height() / 200); // 步长
        for (int y = 0; y < source.height(); y += stepY) // 逐行
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(source.constScanLine(y)); // 行
            for (int x = 0; x < source.width(); x += stepX) // 逐列
            {
                const QRgb p = line[x]; // 像素
                r += qRed(p);
                g += qGreen(p);
                b += qBlue(p);
                ++n; // 累加
            }
        }
        return n > 0 ? QColor(int(r / n), int(g / n), int(b / n)) : QColor(0, 0, 0); // 返回平均值
    }

    // 色彩空间转换
    QImage convertColorSpace(const QImage& source, const QString& targetSpace) // 色彩空间
    {
        QImage image = xuToArgb32(source); // 统一格式
        if (image.isNull()) // 空图
            return image; // 返回
        const QString space = targetSpace.trimmed(); // 目标空间
        if (space.isEmpty() || space.compare(QStringLiteral("sRGB"), Qt::CaseInsensitive) == 0) // 默认空间
            return image; // 无需转换
        // 输入 sRGB 的线性化 + 矩阵，这里以 sRGB→目标 的近似矩阵实现
        double targetMatrix[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 目标空间 RGB→XYZ
        double gamma = 2.2; // 目标传递函数近似
        if (space.compare(QStringLiteral("AdobeRGB"), Qt::CaseInsensitive) == 0)
        {
            const double m[9] = {
                0.5767309, 0.1855540, 0.1881852,
                0.2973769, 0.6273491, 0.0752741,
                0.0270343, 0.0706872, 0.9911085
            }; // AdobeRGB 矩阵
            std::memcpy(targetMatrix, m, sizeof(m)); // 复制
            gamma = 2.19921875; // Adobe 伽马
        }
        else if (space.compare(QStringLiteral("ProPhoto"), Qt::CaseInsensitive) == 0
            || space.compare(QStringLiteral("ProPhoto RGB"), Qt::CaseInsensitive) == 0)
        {
            const double m[9] = {
                0.7976749, 0.1351917, 0.0313534,
                0.2880402, 0.7118741, 0.0000857,
                0.0000000, 0.0000000, 0.8252100
            }; // ProPhoto 矩阵
            std::memcpy(targetMatrix, m, sizeof(m)); // 复制
            gamma = 1.8; // ProPhoto 伽马
        }
        else if (space.compare(QStringLiteral("DisplayP3"), Qt::CaseInsensitive) == 0
            || space.compare(QStringLiteral("P3"), Qt::CaseInsensitive) == 0)
        {
            const double m[9] = {
                0.4865709, 0.2656677, 0.1982173,
                0.2289746, 0.6917385, 0.0792869,
                0.0000000, 0.0451134, 1.0439444
            }; // P3 矩阵
            std::memcpy(targetMatrix, m, sizeof(m)); // 复制
            gamma = 2.2; // P3 使用 sRGB 曲线，近似 2.2
        }
        else if (space.compare(QStringLiteral("Rec2020"), Qt::CaseInsensitive) == 0
            || space.compare(QStringLiteral("BT.2020"), Qt::CaseInsensitive) == 0)
        {
            const double m[9] = {
                0.6369580, 0.1446169, 0.1688810,
                0.2627002, 0.6779981, 0.0593017,
                0.0000000, 0.0280727, 1.0609851
            }; // Rec2020 矩阵
            std::memcpy(targetMatrix, m, sizeof(m)); // 复制
            gamma = 2.2; // 近似
        }
        else
            return image; // 未知空间不转换
        // 计算 sRGB→XYZ 矩阵
        const double srgb[9] = {
            0.4124564, 0.3575761, 0.1804375,
            0.2126729, 0.7151522, 0.0721750,
            0.0193339, 0.1191920, 0.9503041
        }; // sRGB→XYZ
        // 计算目标 RGB→XYZ 的逆矩阵（XYZ→目标 RGB）
        auto invert3x3 = [](const double m[9], double out[9])
        {
            // 3x3 求逆
            const double det = m[0] * (m[4] * m[8] - m[5] * m[7])
                - m[1] * (m[3] * m[8] - m[5] * m[6])
                + m[2] * (m[3] * m[7] - m[4] * m[6]); // 行列式
            if (std::fabs(det) < 1e-12) // 奇异矩阵
            {
                out[0] = 1;
                out[1] = 0;
                out[2] = 0;
                out[3] = 0;
                out[4] = 1;
                out[5] = 0;
                out[6] = 0;
                out[7] = 0;
                out[8] = 1; // 单位矩阵
                return; // 返回
            }
            const double id = 1.0 / det; // 逆行列式
            out[0] = (m[4] * m[8] - m[5] * m[7]) * id; // 逆矩阵各项
            out[1] = (m[2] * m[7] - m[1] * m[8]) * id; // ...
            out[2] = (m[1] * m[5] - m[2] * m[4]) * id; // ...
            out[3] = (m[5] * m[6] - m[3] * m[8]) * id; // ...
            out[4] = (m[0] * m[8] - m[2] * m[6]) * id; // ...
            out[5] = (m[2] * m[3] - m[0] * m[5]) * id; // ...
            out[6] = (m[3] * m[7] - m[4] * m[6]) * id; // ...
            out[7] = (m[1] * m[6] - m[0] * m[7]) * id; // ...
            out[8] = (m[0] * m[4] - m[1] * m[3]) * id; // ...
        };
        double targetInv[9]; // 目标逆矩阵
        invert3x3(targetMatrix, targetInv); // 求逆
        // 组合矩阵：sRGB→XYZ→目标 RGB
        double combo[9]; // 组合结果
        for (int i = 0; i < 3; ++i) // 行
            for (int j = 0; j < 3; ++j) // 列
            {
                combo[i * 3 + j] = 0.0; // 清零
                for (int k = 0; k < 3; ++k) // 累加
                    combo[i * 3 + j] += targetInv[i * 3 + k] * srgb[k * 3 + j]; // 矩阵乘法
            }
        const int w = image.width(); // 宽
        xuParallelRows(image.height(), [&](int y0, int y1)
        {
            // 并行
            for (int y = y0; y < y1; ++y) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                for (int x = 0; x < w; ++x) // 每像素
                {
                    const QRgb p = line[x]; // 像素
                    const double r = xuSrgbToLinear(qRed(p) / 255.0); // 线性红
                    const double g = xuSrgbToLinear(qGreen(p) / 255.0); // 线性绿
                    const double b = xuSrgbToLinear(qBlue(p) / 255.0); // 线性蓝
                    double rr = combo[0] * r + combo[1] * g + combo[2] * b; // 目标红
                    double gg = combo[3] * r + combo[4] * g + combo[5] * b; // 目标绿
                    double bb = combo[6] * r + combo[7] * g + combo[8] * b; // 目标蓝
                    rr = std::pow(xuClamp(rr, 0.0, 1.0), 1.0 / gamma); // 目标编码
                    gg = std::pow(xuClamp(gg, 0.0, 1.0), 1.0 / gamma); // 目标编码
                    bb = std::pow(xuClamp(bb, 0.0, 1.0), 1.0 / gamma); // 目标编码
                    line[x] = qRgba(xuUnitToByte(rr), xuUnitToByte(gg), xuUnitToByte(bb), qAlpha(p)); // 写入
                }
            }
        });
        return image; // 返回
    }
}