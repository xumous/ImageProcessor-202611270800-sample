// -----------------------------------------------------------------------------
// XuImage.cpp —— 手写图像算子实现
// 作者：徐某
// 徐某把这台电脑的风扇声当作节拍器：每写完一个算子，就停下来听一会儿，
// 确认没有越界、没有漏掉 alpha，也没有把线性光当成 sRGB 直接用。
// -----------------------------------------------------------------------------
#include "XuImage.h"                                                           // 自身声明

#include <cstring>                                                             // memset/memcpy
#include <random>                                                             // 随机（目前未直接用，留给未来）

namespace xu
{
    // 进入命名空间

    // 内部：双线性采样，越界钳制到边缘像素。
    static uint32_t sampleBilinear(const Bitmap& image, double x, double y) // 双线性采样
    {
        if (image.empty()) // 空图
            return 0; // 透明黑
        const int w = image.width; // 宽
        const int h = image.height; // 高
        const double cx = clampd(x, 0.0, double(w - 1)); // 钳制 x
        const double cy = clampd(y, 0.0, double(h - 1)); // 钳制 y
        const int x0 = int(std::floor(cx)); // 左上 x
        const int y0 = int(std::floor(cy)); // 左上 y
        const int x1 = std::min(x0 + 1, w - 1); // 右下 x
        const int y1 = std::min(y0 + 1, h - 1); // 右下 y
        const double fx = cx - x0; // 横向权重
        const double fy = cy - y0; // 纵向权重
        const uint32_t p00 = image.at(x0, y0); // 四角像素
        const uint32_t p10 = image.at(x1, y0); // 右上
        const uint32_t p01 = image.at(x0, y1); // 左下
        const uint32_t p11 = image.at(x1, y1); // 右下
        const double w00 = (1 - fx) * (1 - fy); // 权重
        const double w10 = fx * (1 - fy); // 权重
        const double w01 = (1 - fx) * fy; // 权重
        const double w11 = fx * fy; // 权重
        const int r = int(pixR(p00) * w00 + pixR(p10) * w10 + pixR(p01) * w01 + pixR(p11) * w11 + 0.5); // 红插值
        const int g = int(pixG(p00) * w00 + pixG(p10) * w10 + pixG(p01) * w01 + pixG(p11) * w11 + 0.5); // 绿插值
        const int b = int(pixB(p00) * w00 + pixB(p10) * w10 + pixB(p01) * w01 + pixB(p11) * w11 + 0.5); // 蓝插值
        const int a = int(pixA(p00) * w00 + pixA(p10) * w10 + pixA(p01) * w01 + pixA(p11) * w11 + 0.5); // 透明度插值
        return makePixel(r, g, b, a); // 合成
    }

    // 内部：确定性哈希噪声，返回 -1..1。
    static inline double noiseHash(int x, int y, int seed) // 哈希噪声
    {
        uint32_t v = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 2246822519u; // 混合
        v = (v ^ (v >> 13)) * 1274126177u; // 混淆一
        v ^= v >> 16; // 混淆二
        return double(v & 0xFFFFu) / 32767.5 - 1.0; // 映射到 -1..1
    }

    namespace ops
    {
        // 开始实现算子

        // 预览缩放：长边限制，保持比例。
        Bitmap fitPreview(const Bitmap& src, int maxEdge) // 预览缩放
        {
            if (src.empty() || maxEdge <= 0) // 参数无效
                return src; // 原样返回
            const int longEdge = std::max(src.width, src.height); // 原长边
            if (longEdge <= maxEdge) // 已经够小
                return src; // 原样返回
            const double scale = double(maxEdge) / double(longEdge); // 比例
            const int w = std::max(1, int(std::lround(src.width * scale))); // 目标宽
            const int h = std::max(1, int(std::lround(src.height * scale))); // 目标高
            return resample(src, w, h); // 双线性缩放
        }

        // 双线性缩放。
        Bitmap resample(const Bitmap& src, int w, int h) // 缩放
        {
            if (src.empty() || w <= 0 || h <= 0) // 参数无效
                return src; // 原样
            Bitmap out(w, h); // 输出
            const double sx = w > 1 ? double(src.width - 1) / double(w - 1) : 0.0; // 横向映射
            const double sy = h > 1 ? double(src.height - 1) / double(h - 1) : 0.0; // 纵向映射
            parallelRows(h, [&](int y0, int y1) // 按行并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 输出行
                    const double fy = y * sy; // 源 y
                    for (int x = 0; x < w; ++x) // 每列
                        dst[x] = sampleBilinear(src, x * sx, fy); // 双线性采样
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 90° 旋转。
        Bitmap rotateQuarter(const Bitmap& src, int turns) // 旋转
        {
            const int t = ((turns % 4) + 4) % 4; // 归一到 0..3
            if (src.empty() || t == 0) // 不旋转
                return src; // 原样
            const int w = src.width; // 原宽
            const int h = src.height; // 原高
            Bitmap out(t == 2 ? w : h, t == 2 ? h : w); // 输出尺寸
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 输出行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        int sx = 0, sy = 0; // 源坐标
                        if (t == 1)
                        {
                            sx = y;
                            sy = h - 1 - x;
                        } // 顺时针 90
                        else if (t == 2)
                        {
                            sx = w - 1 - x;
                            sy = h - 1 - y;
                        } // 180
                        else
                        {
                            sx = w - 1 - y;
                            sy = x;
                        } // 逆时针 90
                        dst[x] = src.at(sx, sy); // 复制像素
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 任意角度旋转：扩展画布、双线性采样、外部透明。
        Bitmap rotateFree(const Bitmap& src, double degrees) // 自由旋转
        {
            if (src.empty() || std::fabs(degrees) < 1e-6) // 无需旋转
                return src; // 原样
            const double rad = degrees * XU_DEG2RAD; // 弧度
            const double c = std::cos(rad); // 余弦
            const double s = std::sin(rad); // 正弦
            const int w = src.width; // 原宽
            const int h = src.height; // 原高
            const int outW = std::max(1, int(std::ceil(std::fabs(w * c) + std::fabs(h * s)))); // 新宽
            const int outH = std::max(1, int(std::ceil(std::fabs(w * s) + std::fabs(h * c)))); // 新高
            Bitmap out(outW, outH); // 输出
            out.fill(0); // 透明填充
            const double cx = (w - 1) * 0.5; // 源中心
            const double cy = (h - 1) * 0.5; // 源中心
            const double ox = (outW - 1) * 0.5; // 输出中心
            const double oy = (outH - 1) * 0.5; // 输出中心
            parallelRows(outH, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 行
                    const double dy = y - oy; // 相对 y
                    for (int x = 0; x < outW; ++x) // 每列
                    {
                        const double dx = x - ox; // 相对 x
                        const double sx = cx + dx * c + dy * s; // 逆变换 x
                        const double sy = cy - dx * s + dy * c; // 逆变换 y
                        if (sx < -0.5 || sy < -0.5 || sx > w - 0.5 || sy > h - 0.5) // 画布外
                            continue; // 保持透明
                        dst[x] = sampleBilinear(src, sx, sy); // 采样
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 翻转。
        Bitmap flip(const Bitmap& src, bool horizontal, bool vertical) // 翻转
        {
            if (src.empty() || (!horizontal && !vertical)) // 无需处理
                return src; // 原样
            Bitmap out(src.width, src.height); // 输出
            parallelRows(src.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 输出行
                    const int sy = vertical ? src.height - 1 - y : y; // 源行
                    const uint32_t* srow = src.line(sy); // 源行指针
                    for (int x = 0; x < src.width; ++x) // 每列
                        dst[x] = srow[horizontal ? src.width - 1 - x : x]; // 复制
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 归一化裁剪。
        Bitmap cropNormalized(const Bitmap& src, double x, double y, double w, double h) // 裁剪
        {
            if (src.empty()) // 空图
                return src; // 返回
            const int sx = clampi(int(std::lround(x * src.width)), 0, src.width - 1); // 左
            const int sy = clampi(int(std::lround(y * src.height)), 0, src.height - 1); // 上
            const int sw = clampi(int(std::lround(w * src.width)), 1, src.width - sx); // 宽
            const int sh = clampi(int(std::lround(h * src.height)), 1, src.height - sy); // 高
            Bitmap out(sw, sh); // 输出
            for (int row = 0; row < sh; ++row) // 每行
                std::memcpy(out.line(row), src.line(sy + row) + sx, size_t(sw) * 4); // 复制整行
            return out; // 返回
        }

        // 曝光补偿：在线性空间乘 2^EV。
        Bitmap applyExposure(const Bitmap& src, double ev) // 曝光
        {
            if (src.empty() || std::fabs(ev) < 1e-6) // 无需处理
                return src; // 原样
            Bitmap out = src; // 复制
            const double gain = std::pow(2.0, ev); // 增益
            int lut[256]; // 查找表
            for (int i = 0; i < 256; ++i) // 构建
                lut[i] = unitToByte(linearToSrgb(srgbToLinear(i / 255.0) * gain)); // 线性→增益→编码
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 原像素
                        row[x] = makePixel(lut[pixR(p)], lut[pixG(p)], lut[pixB(p)], pixA(p)); // 查表
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 亮度/对比度。
        Bitmap applyBrightnessContrast(const Bitmap& src, double brightness, double contrast) // 亮度对比
        {
            if (src.empty()) // 空图
                return src; // 返回
            Bitmap out = src; // 复制
            const double b = brightness / 100.0; // 亮度
            const double c = 1.0 + contrast / 100.0; // 对比系数
            int lut[256]; // LUT
            for (int i = 0; i < 256; ++i) // 构建
            {
                const double v = (i / 255.0 - 0.5) * c + 0.5 + b * 0.5; // 公式
                lut[i] = unitToByte(v); // 写表
            }
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        row[x] = makePixel(lut[pixR(p)], lut[pixG(p)], lut[pixB(p)], pixA(p)); // 查表
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 高光/阴影。
        Bitmap applyHighlightsShadows(const Bitmap& src, double highlights, double shadows) // 高光阴影
        {
            if (src.empty() || (std::fabs(highlights) < 1e-6 && std::fabs(shadows) < 1e-6)) // 无需处理
                return src; // 原样
            Bitmap out = src; // 复制
            const double hi = highlights / 100.0; // 高光
            const double sh = shadows / 100.0; // 阴影
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const double r = pixR(p) / 255.0; // 红
                        const double g = pixG(p) / 255.0; // 绿
                        const double b = pixB(p) / 255.0; // 蓝
                        const double luma = luma709f(r, g, b); // 亮度
                        const double delta = hi * luma * luma * 0.45 + sh * (1 - luma) * (1 - luma) * 0.45; // 增量
                        row[x] = makePixel(unitToByte(r + delta), unitToByte(g + delta), unitToByte(b + delta),
                                           pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 白平衡。
        Bitmap applyWhiteBalance(const Bitmap& src, double temperature, double tint,
                                 double shiftR, double shiftG, double shiftB) // 白平衡
        {
            if (src.empty()) // 空图
                return src; // 返回
            Bitmap out = src; // 复制
            double baseR = 1, baseG = 1, baseB = 1; // 6500K 基准
            double tempR = 1, tempG = 1, tempB = 1; // 目标色温
            kelvinToRgb(6500.0, baseR, baseG, baseB); // 基准
            kelvinToRgb(temperature, tempR, tempG, tempB); // 目标
            double gainR = tempR > 1e-4 ? baseR / tempR : 4.0; // 红增益
            double gainG = tempG > 1e-4 ? baseG / tempG : 4.0; // 绿增益
            double gainB = tempB > 1e-4 ? baseB / tempB : 4.0; // 蓝增益
            gainG *= 1.0 / (1.0 + tint / 200.0); // 色调
            gainR *= std::exp(shiftR / 100.0); // 红微调
            gainG *= std::exp(shiftG / 100.0); // 绿微调
            gainB *= std::exp(shiftB / 100.0); // 蓝微调
            gainR = clampd(gainR, 0.2, 5.0); // 钳制
            gainG = clampd(gainG, 0.2, 5.0); // 钳制
            gainB = clampd(gainB, 0.2, 5.0); // 钳制
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        row[x] = makePixel(unitToByte(pixR(p) / 255.0 * gainR), // 红
                                           unitToByte(pixG(p) / 255.0 * gainG), // 绿
                                           unitToByte(pixB(p) / 255.0 * gainB), pixA(p)); // 蓝
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 饱和度/自然饱和度/色相。
        Bitmap applyColorAdjust(const Bitmap& src, double saturation, double vibrance, double hueShift) // 颜色
        {
            if (src.empty() || (std::fabs(saturation) < 1e-6 && std::fabs(vibrance) < 1e-6 && std::fabs(hueShift) <
                1e-6)) // 无需
                return src; // 原样
            Bitmap out = src; // 复制
            const double satFactor = 1.0 + saturation / 100.0; // 饱和度系数
            const double vibFactor = vibrance / 100.0; // 自然饱和度
            const bool doHue = std::fabs(hueShift) > 1e-6; // 是否转 HSV
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        double r = pixR(p) / 255.0; // 红
                        double g = pixG(p) / 255.0; // 绿
                        double b = pixB(p) / 255.0; // 蓝
                        if (doHue) // 色相偏移
                        {
                            double h = 0, s = 0, v = 0; // HSV
                            rgbToHsv(r, g, b, h, s, v); // 转 HSV
                            h = std::fmod(h + hueShift + 360.0, 360.0); // 偏移
                            hsvToRgb(h, s, v, r, g, b); // 转回
                        }
                        const double luma = luma709f(r, g, b); // 亮度
                        r = lerpd(luma, r, satFactor); // 饱和
                        g = lerpd(luma, g, satFactor); // 饱和
                        b = lerpd(luma, b, satFactor); // 饱和
                        const double maxC = std::max(r, std::max(g, b)); // 最大
                        const double minC = std::min(r, std::min(g, b)); // 最小
                        const double currentSat = maxC <= 1e-6 ? 0.0 : (maxC - minC) / maxC; // 当前饱和
                        const double vib = vibFactor * (1.0 - currentSat) * 0.8; // 自然饱和增量
                        r = lerpd(luma, r, 1.0 + vib); // 应用
                        g = lerpd(luma, g, 1.0 + vib); // 应用
                        b = lerpd(luma, b, 1.0 + vib); // 应用
                        row[x] = makePixel(unitToByte(r), unitToByte(g), unitToByte(b), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 三通道 LUT。
        Bitmap applyChannelLuts(const Bitmap& src, const int lutR[256], const int lutG[256], const int lutB[256]) // LUT
        {
            if (src.empty()) // 空图
                return src; // 返回
            Bitmap out = src; // 复制
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        row[x] = makePixel(lutR[pixR(p)], lutG[pixG(p)], lutB[pixB(p)], pixA(p)); // 查表
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 伽马。
        Bitmap applyGamma(const Bitmap& src, double gamma) // 伽马
        {
            if (std::fabs(gamma - 1.0) < 1e-6) // 无需处理
                return src; // 原样
            int lut[256]; // LUT
            const double inv = 1.0 / std::max(0.01, gamma); // 指数
            for (int i = 0; i < 256; ++i) // 构建
                lut[i] = unitToByte(std::pow(i / 255.0, inv)); // 幂
            return applyChannelLuts(src, lut, lut, lut); // 应用
        }

        // 灰度。
        Bitmap toGrayscale(const Bitmap& src, int wr, int wg, int wb) // 灰度
        {
            if (src.empty()) // 空图
                return src; // 返回
            Bitmap out = src; // 复制
            const int sum = std::max(1, std::abs(wr) + std::abs(wg) + std::abs(wb)); // 权重和
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const int gray = clampi((pixR(p) * wr + pixG(p) * wg + pixB(p) * wb) / sum, 0, 255); // 加权
                        row[x] = makePixel(gray, gray, gray, pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 均值滤波。
        Bitmap meanFilter(const Bitmap& src, int radius) // 均值
        {
            if (radius <= 0) // 非正
                return src; // 原样
            return boxBlur(src, radius); // 盒式即均值
        }

        // 盒式模糊：先行后列，前缀和让每个像素 O(1)。
        Bitmap boxBlur(const Bitmap& src, int radius) // 盒式模糊
        {
            if (src.empty() || radius <= 0) // 参数无效
                return src; // 返回
            Bitmap out = src; // 输出
            const int w = src.width; // 宽
            const int h = src.height; // 高
            const int r = std::min(radius, std::max(1, std::max(w, h) / 2)); // 限制半径
            std::vector<int> planeR(size_t(w) * h), planeG(size_t(w) * h), planeB(size_t(w) * h); // 通道平面
            parallelRows(h, [&](int y0, int y1) // 提取通道
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    const uint32_t* row = src.line(y); // 源行
                    for (int x = 0; x < w; ++x) // 每列
                    {
                        const size_t index = size_t(y) * w + x; // 下标
                        planeR[index] = pixR(row[x]); // 红
                        planeG[index] = pixG(row[x]); // 绿
                        planeB[index] = pixB(row[x]); // 蓝
                    }
                }
            }, 0); // 默认线程
            parallelRows(h, [&](int y0, int y1) // 横向
            {
                std::vector<int> prefix(size_t(w) + 1); // 前缀
                for (int y = y0; y < y1; ++y) // 每行
                {
                    int* pr = planeR.data() + size_t(y) * w; // 红行
                    int* pg = planeG.data() + size_t(y) * w; // 绿行
                    int* pb = planeB.data() + size_t(y) * w; // 蓝行
                    for (int pass = 0; pass < 3; ++pass) // 三个通道
                    {
                        int* plane = pass == 0 ? pr : (pass == 1 ? pg : pb); // 当前平面
                        prefix[0] = 0; // 重置
                        for (int x = 0; x < w; ++x) prefix[x + 1] = prefix[x] + plane[x]; // 构建前缀
                        for (int x = 0; x < w; ++x) // 每列
                        {
                            const int l = std::max(0, x - r); // 左
                            const int rr = std::min(w - 1, x + r); // 右
                            plane[x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 均值
                        }
                    }
                }
            }, 0); // 默认线程
            parallelRows(w, [&](int x0, int x1) // 纵向（按列并行）
            {
                std::vector<int> prefix(size_t(h) + 1); // 前缀
                for (int x = x0; x < x1; ++x) // 每列
                {
                    for (int pass = 0; pass < 3; ++pass) // 三个通道
                    {
                        std::vector<int>& plane = pass == 0 ? planeR : (pass == 1 ? planeG : planeB); // 平面
                        prefix[0] = 0; // 重置
                        for (int y = 0; y < h; ++y) prefix[y + 1] = prefix[y] + plane[size_t(y) * w + x]; // 前缀
                        for (int y = 0; y < h; ++y) // 每行
                        {
                            const int t = std::max(0, y - r); // 上
                            const int bb = std::min(h - 1, y + r); // 下
                            const int avg = (prefix[bb + 1] - prefix[t]) / (bb - t + 1); // 均值
                            uint32_t p = out.at(x, y); // 原像素
                            if (pass == 0) p = makePixel(avg, pixG(p), pixB(p), pixA(p)); // 红
                            else if (pass == 1) p = makePixel(pixR(p), avg, pixB(p), pixA(p)); // 绿
                            else p = makePixel(pixR(p), pixG(p), avg, pixA(p)); // 蓝
                            out.put(x, y, p); // 写入
                        }
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 高斯模糊：三次盒式近似。
        Bitmap gaussianBlur(const Bitmap& src, double sigma) // 高斯模糊
        {
            if (sigma <= 0.1) // 很小
                return src; // 原样
            const int r1 = std::max(1, int(std::lround(sigma * 0.75))); // 半径一
            const int r2 = std::max(1, int(std::lround(sigma * 0.6))); // 半径二
            Bitmap result = boxBlur(src, r1); // 第一次
            result = boxBlur(result, r2); // 第二次
            result = boxBlur(result, r1); // 第三次
            return result; // 返回
        }

        // 动感模糊。
        Bitmap motionBlur(const Bitmap& src, double angle, int length) // 动感
        {
            if (src.empty() || length <= 1) // 无需处理
                return src; // 原样
            Bitmap out(src.width, src.height); // 输出
            const double rad = angle * XU_DEG2RAD; // 弧度
            const double dx = std::cos(rad); // 方向 x
            const double dy = std::sin(rad); // 方向 y
            const int half = std::max(1, length / 2); // 半长
            parallelRows(src.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 输出行
                    for (int x = 0; x < src.width; ++x) // 每列
                    {
                        double r = 0, g = 0, b = 0, a = 0; // 累加
                        for (int k = -half; k <= half; ++k) // 采样
                        {
                            const uint32_t p = sampleBilinear(src, x + dx * k, y + dy * k); // 采样
                            r += pixR(p);
                            g += pixG(p);
                            b += pixB(p);
                            a += pixA(p); // 累加
                        }
                        const double n = double(half * 2 + 1); // 数量
                        dst[x] = makePixel(int(r / n + 0.5), int(g / n + 0.5), int(b / n + 0.5), int(a / n + 0.5)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 径向模糊。
        Bitmap radialBlur(const Bitmap& src, int strength) // 径向
        {
            if (src.empty() || strength <= 0) // 无需处理
                return src; // 原样
            Bitmap out(src.width, src.height); // 输出
            const double cx = (src.width - 1) * 0.5; // 中心 x
            const double cy = (src.height - 1) * 0.5; // 中心 y
            const int samples = std::min(24, std::max(4, strength)); // 采样数
            parallelRows(src.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 行
                    for (int x = 0; x < src.width; ++x) // 每列
                    {
                        double r = 0, g = 0, b = 0, a = 0; // 累加
                        for (int k = 0; k < samples; ++k) // 采样
                        {
                            const double t = 1.0 - double(k) / samples * (strength / 100.0); // 缩放
                            const uint32_t p = sampleBilinear(src, cx + (x - cx) * t, cy + (y - cy) * t); // 采样
                            r += pixR(p);
                            g += pixG(p);
                            b += pixB(p);
                            a += pixA(p); // 累加
                        }
                        dst[x] = makePixel(int(r / samples + 0.5), int(g / samples + 0.5), int(b / samples + 0.5),
                                           int(a / samples + 0.5)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 反锐化掩模。
        Bitmap unsharpMask(const Bitmap& src, double radius, double amount, double threshold) // 锐化
        {
            if (src.empty() || std::fabs(amount) <= 1e-6) // 无需处理
                return src; // 原样
            Bitmap out = src; // 输出
            const Bitmap blurred = gaussianBlur(src, std::max(0.3, radius)); // 模糊
            const double thr = threshold * 2.55; // 阈值换算
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    const uint32_t* brow = blurred.line(y); // 模糊行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 原像素
                        const uint32_t bp = brow[x]; // 模糊
                        const int dr = pixR(p) - pixR(bp); // 差
                        const int dg = pixG(p) - pixG(bp); // 差
                        const int db = pixB(p) - pixB(bp); // 差
                        const int maxDiff = std::max(std::abs(dr), std::max(std::abs(dg), std::abs(db))); // 最大差
                        if (maxDiff < thr) // 小于阈值
                            continue; // 跳过
                        row[x] = makePixel(clampi(int(pixR(p) + dr * amount), 0, 255), // 红
                                           clampi(int(pixG(p) + dg * amount), 0, 255), // 绿
                                           clampi(int(pixB(p) + db * amount), 0, 255), pixA(p)); // 蓝
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 边缘保留降噪。
        Bitmap denoise(const Bitmap& src, double luma, double chroma) // 降噪
        {
            if (src.empty() || (luma <= 0.0 && chroma <= 0.0)) // 无需处理
                return src; // 原样
            Bitmap out(src.width, src.height); // 输出
            const double sigma = std::max(1.0, luma / 100.0 * 55.0); // 相似度阈值
            parallelRows(src.height, [&](int y0, int y1) // 亮度降噪
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 输出行
                    for (int x = 0; x < src.width; ++x) // 每列
                    {
                        const uint32_t center = src.at(x, y); // 中心
                        double sumR = 0, sumG = 0, sumB = 0, sumW = 0; // 累加
                        for (int dy = -1; dy <= 1; ++dy) // 3x3
                        {
                            const int yy = clampi(y + dy, 0, src.height - 1); // 邻域 y
                            for (int dx = -1; dx <= 1; ++dx) // 3x3
                            {
                                const int xx = clampi(x + dx, 0, src.width - 1); // 邻域 x
                                const uint32_t p = src.at(xx, yy); // 邻域像素
                                const double diff = std::abs(pixR(p) - pixR(center)) + std::abs(pixG(p) - pixG(center))
                                    + std::abs(pixB(p) - pixB(center)); // 差异
                                const double weight = std::exp(-(diff * diff) / (2.0 * sigma * sigma + 1e-6)); // 权重
                                sumR += pixR(p) * weight; // 红
                                sumG += pixG(p) * weight; // 绿
                                sumB += pixB(p) * weight; // 蓝
                                sumW += weight; // 权重和
                            }
                        }
                        const double keep = 1.0 - luma / 200.0; // 保留比例
                        dst[x] = makePixel(clampi(int(pixR(center) * keep + (sumR / sumW) * (1 - keep)), 0, 255),
                                           clampi(int(pixG(center) * keep + (sumG / sumW) * (1 - keep)), 0, 255),
                                           clampi(int(pixB(center) * keep + (sumB / sumW) * (1 - keep)), 0, 255),
                                           pixA(center)); // 写
                    }
                }
            }, 0); // 默认线程
            Bitmap result = out; // 接着做色度
            if (chroma > 0.0) // 需要色度降噪
            {
                const Bitmap blurred = boxBlur(result, 1); // 轻微模糊
                const double mix = chroma / 100.0 * 0.7; // 混合比例
                parallelRows(result.height, [&](int y0, int y1) // 并行
                {
                    for (int y = y0; y < y1; ++y) // 每行
                    {
                        uint32_t* row = result.line(y); // 行
                        const uint32_t* brow = blurred.line(y); // 模糊行
                        for (int x = 0; x < result.width; ++x) // 每列
                        {
                            const uint32_t p = row[x]; // 像素
                            const uint32_t bp = brow[x]; // 模糊
                            const double y0v = luma709(pixR(p), pixG(p), pixB(p)); // 亮度
                            const double y1v = luma709(pixR(bp), pixG(bp), pixB(bp)); // 模糊亮度
                            const double dr = (pixR(bp) - y1v) - (pixR(p) - y0v); // 红色度差
                            const double dg = (pixG(bp) - y1v) - (pixG(p) - y0v); // 绿色度差
                            const double db = (pixB(bp) - y1v) - (pixB(p) - y0v); // 蓝色度差
                            row[x] = makePixel(clampi(int(pixR(p) + dr * mix), 0, 255),
                                               clampi(int(pixG(p) + dg * mix), 0, 255),
                                               clampi(int(pixB(p) + db * mix), 0, 255), pixA(p)); // 写
                        }
                    }
                }, 0); // 默认线程
            }
            return result; // 返回
        }

        // 清晰度。
        Bitmap clarity(const Bitmap& src, double amount, int radius) // 清晰度
        {
            if (std::fabs(amount) < 1e-6) // 无需处理
                return src; // 原样
            const double factor = amount / 100.0 * 0.9; // 强度
            return unsharpMask(src, std::max(2, radius), factor, 0.0); // 大半径锐化
        }

        // 去雾。
        Bitmap dehaze(const Bitmap& src, double amount) // 去雾
        {
            if (src.empty() || std::fabs(amount) < 1e-6) // 无需处理
                return src; // 原样
            Bitmap out = src; // 输出
            const int radius = std::max(2, std::min(src.width, src.height) / 40); // 半径
            const Bitmap veil = boxBlur(src, radius); // 雾层
            const double k = amount / 100.0; // 强度
            if (k < 0.0) // 负值加雾
            {
                const double mix = std::min(1.0, -k) * 0.85; // 混合
                parallelRows(out.height, [&](int y0, int y1) // 并行
                {
                    for (int y = y0; y < y1; ++y) // 每行
                    {
                        uint32_t* row = out.line(y); // 行
                        const uint32_t* vrow = veil.line(y); // 雾行
                        for (int x = 0; x < out.width; ++x) // 每列
                        {
                            const uint32_t p = row[x]; // 像素
                            const uint32_t v = vrow[x]; // 雾
                            const double tr = pixR(v) * 0.55 + 245.0 * 0.45; // 雾色红
                            const double tg = pixG(v) * 0.55 + 245.0 * 0.45; // 雾色绿
                            const double tb = pixB(v) * 0.55 + 245.0 * 0.45; // 雾色蓝
                            row[x] = makePixel(clampi(int(pixR(p) * (1 - mix) + tr * mix), 0, 255),
                                               clampi(int(pixG(p) * (1 - mix) + tg * mix), 0, 255),
                                               clampi(int(pixB(p) * (1 - mix) + tb * mix), 0, 255), pixA(p)); // 写
                        }
                    }
                }, 0); // 默认线程
                return out; // 返回
            }
            parallelRows(out.height, [&](int y0, int y1) // 正去雾
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    const uint32_t* vrow = veil.line(y); // 雾行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const uint32_t v = vrow[x]; // 雾
                        const int dark = std::min(pixR(v), std::min(pixG(v), pixB(v))); // 暗通道
                        const double t = clampd(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0); // 透射率
                        row[x] = makePixel(unitToByte((pixR(p) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15),
                                           unitToByte((pixG(p) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15),
                                           unitToByte((pixB(p) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15),
                                           pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 3x3 卷积。
        Bitmap convolve3x3(const Bitmap& src, const double kernel[9], double bias, bool grayResult) // 卷积
        {
            if (src.empty()) // 空图
                return src; // 返回
            Bitmap out(src.width, src.height); // 输出
            parallelRows(src.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 行
                    for (int x = 0; x < src.width; ++x) // 每列
                    {
                        double sumR = 0, sumG = 0, sumB = 0; // 累加
                        for (int ky = -1; ky <= 1; ++ky) // 3x3
                        {
                            const int yy = clampi(y + ky, 0, src.height - 1); // 邻域 y
                            for (int kx = -1; kx <= 1; ++kx) // 3x3
                            {
                                const int xx = clampi(x + kx, 0, src.width - 1); // 邻域 x
                                const uint32_t p = src.at(xx, yy); // 邻域像素
                                const double kv = kernel[(ky + 1) * 3 + (kx + 1)]; // 系数
                                sumR += pixR(p) * kv; // 红
                                sumG += pixG(p) * kv; // 绿
                                sumB += pixB(p) * kv; // 蓝
                            }
                        }
                        const uint32_t p = src.at(x, y); // 原像素
                        if (grayResult) // 灰度输出
                        {
                            const int gray = clampi(int((sumR + sumG + sumB) / 3.0 + bias + 0.5), 0, 255); // 平均
                            dst[x] = makePixel(gray, gray, gray, pixA(p)); // 写
                        }
                        else // 彩色输出
                        {
                            dst[x] = makePixel(clampi(int(sumR + bias + 0.5), 0, 255),
                                               clampi(int(sumG + bias + 0.5), 0, 255),
                                               clampi(int(sumB + bias + 0.5), 0, 255), pixA(p)); // 写
                        }
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // Sobel。
        Bitmap sobel(const Bitmap& src) // 边缘
        {
            const Bitmap gray = toGrayscale(src, 1, 1, 1); // 灰度
            Bitmap out(gray.width, gray.height); // 输出
            const int kx[9] = {-1, 0, 1, -2, 0, 2, -1, 0, 1}; // 横向核
            const int ky[9] = {-1, -2, -1, 0, 0, 0, 1, 2, 1}; // 纵向核
            parallelRows(gray.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* dst = out.line(y); // 行
                    for (int x = 0; x < gray.width; ++x) // 每列
                    {
                        int gx = 0, gy = 0; // 梯度
                        for (int j = -1; j <= 1; ++j) // 3x3
                        {
                            const int yy = clampi(y + j, 0, gray.height - 1); // 邻域 y
                            for (int i = -1; i <= 1; ++i) // 3x3
                            {
                                const int xx = clampi(x + i, 0, gray.width - 1); // 邻域 x
                                const int v = pixR(gray.at(xx, yy)); // 灰度
                                const int idx = (j + 1) * 3 + (i + 1); // 下标
                                gx += v * kx[idx]; // 横
                                gy += v * ky[idx]; // 纵
                            }
                        }
                        const int mag = clampi(int(std::sqrt(double(gx * gx + gy * gy))), 0, 255); // 幅值
                        dst[x] = makePixel(mag, mag, mag, 255); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // Sobel 叠加。
        Bitmap sobelOverlay(const Bitmap& src, int threshold, double opacity) // 叠加
        {
            Bitmap out = src; // 输出
            const Bitmap edges = sobel(src); // 边缘
            const double a = clampd(opacity, 0.0, 1.0); // 不透明度
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    const uint32_t* erow = edges.line(y); // 边缘行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const int e = pixR(erow[x]); // 强度
                        if (e < threshold) // 低于阈值
                            continue; // 跳过
                        const uint32_t p = row[x]; // 像素
                        row[x] = makePixel(clampi(int(pixR(p) * (1 - a) + 255 * a), 0, 255),
                                           clampi(int(pixG(p) * (1 - a) * 0.6 + pixG(p) * 0.4), 0, 255),
                                           clampi(int(pixB(p) * (1 - a) * 0.6 + pixB(p) * 0.4), 0, 255), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 固定阈值。
        Bitmap thresholdFixed(const Bitmap& src, int threshold) // 阈值
        {
            Bitmap gray = toGrayscale(src, 1, 1, 1); // 灰度
            parallelRows(gray.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = gray.line(y); // 行
                    for (int x = 0; x < gray.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const int v = pixR(p) > threshold ? 255 : 0; // 二值
                        row[x] = makePixel(v, v, v, pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return gray; // 返回
        }

        // 自适应阈值。
        Bitmap thresholdAdaptive(const Bitmap& src, int& used) // 自适应
        {
            Bitmap gray = toGrayscale(src, 1, 1, 1); // 灰度
            long long sum = 0, count = 0; // 累加
            for (int y = 0; y < gray.height; y += 2) // 隔行
                for (int x = 0; x < gray.width; x += 2) // 隔列
                {
                    sum += pixR(gray.at(x, y)); // 累加
                    ++count; // 计数
                }
            used = count > 0 ? int(sum / count) : 128; // 平均
            return thresholdFixed(gray, used); // 复用
        }

        // 色调分离。
        Bitmap posterize(const Bitmap& src, int levels) // 分离
        {
            const int n = clampi(levels, 2, 32); // 级数
            int lut[256]; // LUT
            for (int i = 0; i < 256; ++i) // 构建
            {
                const int level = int(std::lround(i / 255.0 * (n - 1))); // 量化
                lut[i] = int(std::lround(double(level) / (n - 1) * 255.0)); // 反量化
            }
            return applyChannelLuts(src, lut, lut, lut); // 应用
        }

        // 伪彩色。
        Bitmap pseudoColor(const Bitmap& src) // 伪彩
        {
            Bitmap out = src; // 输出
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const double luma = luma709(pixR(p), pixG(p), pixB(p)) / 255.0; // 亮度
                        const double hue = 270.0 - 270.0 * luma; // 色相
                        double r = 0, g = 0, b = 0; // RGB
                        hsvToRgb(hue, 0.85, clampd(0.25 + luma * 0.9, 0.0, 1.0), r, g, b); // 转换
                        row[x] = makePixel(unitToByte(r), unitToByte(g), unitToByte(b), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 对数变换。
        Bitmap toneLog(const Bitmap& src, double strength) // 对数
        {
            const double k = clampd(strength, 0.0, 1.0); // 强度
            const double denom = std::log(1.0 + 255.0); // 分母
            int lut[256]; // LUT
            for (int i = 0; i < 256; ++i) // 构建
            {
                const double logV = std::log(1.0 + i) / denom * 255.0; // 对数
                lut[i] = unitToByte(lerpd(i / 255.0, logV / 255.0, k)); // 混合
            }
            return applyChannelLuts(src, lut, lut, lut); // 应用
        }

        // 反色。
        Bitmap invert(const Bitmap& src) // 反色
        {
            int lut[256]; // LUT
            for (int i = 0; i < 256; ++i) // 构建
                lut[i] = 255 - i; // 反相
            return applyChannelLuts(src, lut, lut, lut); // 应用
        }

        // 对比拉伸。
        Bitmap contrastStretch(const Bitmap& src, int param) // 拉伸
        {
            const double knee = clampd(param / 100.0, 0.05, 0.45); // 拐点
            int lut[256]; // LUT
            for (int i = 0; i < 256; ++i) // 构建
            {
                const double x = i / 255.0; // 输入
                double y = 0.0; // 输出
                if (x < knee) y = x * 0.5; // 暗部
                else if (x > 1.0 - knee) y = 1.0 - (1.0 - x) * 0.5; // 亮部
                else y = 0.5 + (x - 0.5) * 1.6; // 中间
                lut[i] = unitToByte(y); // 写
            }
            return applyChannelLuts(src, lut, lut, lut); // 应用
        }

        // 像素化。
        Bitmap pixelate(const Bitmap& src, int block) // 像素化
        {
            if (src.empty()) // 空图
                return src; // 返回
            const int b = clampi(block, 2, 256); // 块大小
            Bitmap out(src.width, src.height); // 输出
            for (int by = 0; by < src.height; by += b) // 块行
                for (int bx = 0; bx < src.width; bx += b) // 块列
                {
                    const int x1 = std::min(src.width, bx + b); // 右
                    const int y1 = std::min(src.height, by + b); // 下
                    long long r = 0, g = 0, bl = 0, a = 0, n = 0; // 累加
                    for (int y = by; y < y1; ++y) // 块内行
                        for (int x = bx; x < x1; ++x) // 块内列
                        {
                            const uint32_t p = src.at(x, y); // 像素
                            r += pixR(p);
                            g += pixG(p);
                            bl += pixB(p);
                            a += pixA(p); // 累加
                            ++n; // 计数
                        }
                    const uint32_t avg = makePixel(int(r / n), int(g / n), int(bl / n), int(a / n)); // 平均
                    for (int y = by; y < y1; ++y) // 填充
                        for (int x = bx; x < x1; ++x) // 填充
                            out.put(x, y, avg); // 写
                }
            return out; // 返回
        }

        // 浮雕。
        Bitmap emboss(const Bitmap& src) // 浮雕
        {
            const double kernel[9] = {-2, -1, 0, -1, 1, 1, 0, 1, 2}; // 核
            return convolve3x3(src, kernel, 128.0, true); // 卷积
        }

        // 素描。
        Bitmap sketch(const Bitmap& src) // 素描
        {
            Bitmap gray = toGrayscale(src, 1, 1, 1); // 灰度
            const Bitmap inverted = invert(gray); // 反相
            const Bitmap blurred = gaussianBlur(inverted, 6.0); // 模糊
            parallelRows(gray.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = gray.line(y); // 行
                    const uint32_t* brow = blurred.line(y); // 模糊行
                    for (int x = 0; x < gray.width; ++x) // 每列
                    {
                        const int g = pixR(row[x]); // 灰度
                        const int b = pixR(brow[x]); // 模糊
                        const int dodge = b >= 255 ? 255 : std::min(255, int(g * 255.0 / (255 - b + 1))); // 减淡
                        row[x] = makePixel(dodge, dodge, dodge, pixA(row[x])); // 写
                    }
                }
            }, 0); // 默认线程
            return gray; // 返回
        }

        // 双色调。
        Bitmap duotone(const Bitmap& src, uint32_t shadow, uint32_t highlight) // 双色
        {
            Bitmap out = src; // 输出
            const int sr = pixR(shadow), sg = pixG(shadow), sb = pixB(shadow); // 暗部
            const int hr = pixR(highlight), hg = pixG(highlight), hb = pixB(highlight); // 亮部
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const double t = luma709(pixR(p), pixG(p), pixB(p)) / 255.0; // 亮度
                        row[x] = makePixel(int(sr + (hr - sr) * t), int(sg + (hg - sg) * t),
                                           int(sb + (hb - sb) * t), pixA(p)); // 插值
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 暗角。
        Bitmap vignette(const Bitmap& src, double amount, double midpoint, double feather) // 暗角
        {
            if (src.empty() || std::fabs(amount) < 1e-6) // 无需处理
                return src; // 原样
            Bitmap out = src; // 输出
            const double cx = (src.width - 1) * 0.5; // 中心 x
            const double cy = (src.height - 1) * 0.5; // 中心 y
            const double maxDist = std::sqrt(cx * cx + cy * cy); // 最大距离
            const double mid = clampd(midpoint / 100.0, 0.05, 0.95); // 中点
            const double featherK = clampd(feather / 100.0, 0.01, 1.0); // 羽化
            const double strength = amount / 100.0; // 强度
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const double dx = (x - cx) / maxDist; // 归一化 x
                        const double dy = (y - cy) / maxDist; // 归一化 y
                        const double dist = std::sqrt(dx * dx + dy * dy); // 距离
                        const double t = smoothstep(mid, mid + featherK, dist); // 遮罩
                        const double factor = 1.0 + strength * t; // 系数
                        const uint32_t p = row[x]; // 像素
                        row[x] = makePixel(unitToByte(pixR(p) / 255.0 * factor),
                                           unitToByte(pixG(p) / 255.0 * factor),
                                           unitToByte(pixB(p) / 255.0 * factor), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 柔光。
        Bitmap softGlow(const Bitmap& src, double threshold, double amount, double radius) // 柔光
        {
            if (amount <= 0.0) // 无强度
                return src; // 原样
            Bitmap out = src; // 输出
            const Bitmap blurred = gaussianBlur(src, std::max(2.0, radius)); // 模糊
            const double thr = clampd(threshold / 100.0, 0.0, 1.0); // 阈值
            const double k = clampd(amount / 100.0, 0.0, 1.0); // 强度
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    const uint32_t* brow = blurred.line(y); // 模糊行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 原像素
                        const uint32_t b = brow[x]; // 模糊
                        const double luma = luma709(pixR(b), pixG(b), pixB(b)) / 255.0; // 亮度
                        const double mask = smoothstep(thr, 1.0, luma); // 高光掩膜
                        row[x] = makePixel(unitToByte(clampd(pixR(p) + pixR(b) * mask * k * 0.6, 0, 255) / 255.0),
                                           unitToByte(clampd(pixG(p) + pixG(b) * mask * k * 0.6, 0, 255) / 255.0),
                                           unitToByte(clampd(pixB(p) + pixB(b) * mask * k * 0.6, 0, 255) / 255.0),
                                           pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 光晕。
        Bitmap halation(const Bitmap& src, double amount, double scale, double protectEv) // 光晕
        {
            if (amount <= 0.0) // 无强度
                return src; // 原样
            Bitmap out = src; // 输出
            const double k = clampd(amount / 100.0, 0.0, 1.0); // 强度
            const double sigma = std::max(2.0, std::min(src.width, src.height) / 90.0 * scale); // 扩散
            const Bitmap blurred = gaussianBlur(src, sigma); // 模糊
            const double protect = clampd(1.0 - protectEv / 10.0, 0.15, 1.0); // 高光保护
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    const uint32_t* brow = blurred.line(y); // 模糊行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 原像素
                        const uint32_t b = brow[x]; // 模糊
                        const double luma = luma709(pixR(b), pixG(b), pixB(b)) / 255.0; // 亮度
                        const double mask = smoothstep(0.55, 1.0, luma) * protect; // 掩膜
                        row[x] = makePixel(clampi(int(pixR(p) + 200 * mask * k), 0, 255),
                                           clampi(int(pixG(p) + 70 * mask * k), 0, 255),
                                           clampi(int(pixB(p) + 25 * mask * k), 0, 255), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 眩光。
        Bitmap glare(const Bitmap& src, double amount, double threshold) // 眩光
        {
            if (amount <= 0.0) // 无强度
                return src; // 原样
            Bitmap out = src; // 输出
            const double k = clampd(amount / 100.0, 0.0, 1.0); // 强度
            const Bitmap blurred = gaussianBlur(src, std::max(6.0, std::min(src.width, src.height) / 25.0)); // 模糊
            const double thr = clampd(threshold / 100.0, 0.0, 1.0); // 阈值
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    const uint32_t* brow = blurred.line(y); // 模糊行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const uint32_t b = brow[x]; // 模糊
                        const double luma = luma709(pixR(b), pixG(b), pixB(b)) / 255.0; // 亮度
                        const double mask = smoothstep(thr, 1.0, luma); // 掩膜
                        row[x] = makePixel(clampi(int(pixR(p) + 255 * mask * k * 0.5), 0, 255),
                                           clampi(int(pixG(p) + 255 * mask * k * 0.5), 0, 255),
                                           clampi(int(pixB(p) + 255 * mask * k * 0.5), 0, 255), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 柔光镜。
        Bitmap diffusion(const Bitmap& src, int type, double strength) // 柔光镜
        {
            if (strength <= 0.0) // 无强度
                return src; // 原样
            Bitmap out = src; // 输出
            const double k = clampd(strength / 100.0, 0.0, 1.0); // 强度
            const Bitmap blurred = gaussianBlur(src, std::max(2.0, std::min(src.width, src.height) / 120.0)); // 模糊
            double tintR = 1.0, tintG = 1.0, tintB = 1.0; // 色偏
            if (type == 0)
            {
                tintR = 1.05;
                tintG = 1.0;
                tintB = 0.94;
            } // 黑柔
            else if (type == 1)
            {
                tintR = 1.02;
                tintG = 1.02;
                tintB = 1.02;
            } // 白柔
            else
            {
                tintR = 1.04;
                tintG = 0.98;
                tintB = 1.06;
            } // 珠光
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    const uint32_t* brow = blurred.line(y); // 模糊行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const uint32_t b = brow[x]; // 模糊
                        const double r = pixR(p) * (1 - k * 0.6) + pixR(b) * k * 0.6 * tintR; // 红
                        const double g = pixG(p) * (1 - k * 0.6) + pixG(b) * k * 0.6 * tintG; // 绿
                        const double bl = pixB(p) * (1 - k * 0.6) + pixB(b) * k * 0.6 * tintB; // 蓝
                        row[x] = makePixel(unitToByte(r / 255.0), unitToByte(g / 255.0), unitToByte(bl / 255.0),
                                           pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 场景宽容度。
        Bitmap sceneLatitude(const Bitmap& src, double highlightRoom, double shadowRoom, double rolloff) // 宽容度
        {
            if (std::fabs(highlightRoom) < 1e-6 && std::fabs(shadowRoom) < 1e-6) // 无需处理
                return src; // 原样
            Bitmap out = src; // 输出
            const double m = std::max(1.0, rolloff); // 过渡指数
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const double r = pixR(p) / 255.0; // 红
                        const double g = pixG(p) / 255.0; // 绿
                        const double b = pixB(p) / 255.0; // 蓝
                        const double luma = luma709f(r, g, b); // 亮度
                        double mapped = luma; // 映射
                        if (highlightRoom > 0.0 && luma > 0.5) // 高光
                        {
                            const double xn = (luma - 0.5) / 0.5; // 归一化
                            mapped = 0.5 + 0.5 * std::pow(xn, 1.0 / (1.0 + highlightRoom * 0.25)); // 压缩
                        }
                        if (shadowRoom > 0.0 && luma < 0.5) // 阴影
                        {
                            const double xn = (0.5 - luma) / 0.5; // 归一化
                            mapped = 0.5 - 0.5 * std::pow(xn, 1.0 + shadowRoom * 0.25); // 提升
                        }
                        const double ratio = luma > 1e-5 ? mapped / luma : 1.0; // 比例
                        const double scaled = 1.0 + (ratio - 1.0) * (1.0 / m); // 柔和混合
                        row[x] = makePixel(unitToByte(r * scaled), unitToByte(g * scaled), unitToByte(b * scaled),
                                           pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 对比遮罩。
        Bitmap contrastMask(const Bitmap& src, double highlights, double shadows) // 对比遮罩
        {
            if (std::fabs(highlights) < 1e-6 && std::fabs(shadows) < 1e-6) // 无需处理
                return src; // 原样
            Bitmap out = src; // 输出
            const Bitmap base = gaussianBlur(src, std::max(8.0, std::min(src.width, src.height) / 18.0)); // 低频
            const double hi = highlights / 100.0; // 高光
            const double sh = shadows / 100.0; // 阴影
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    const uint32_t* brow = base.line(y); // 低频行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const uint32_t bp = brow[x]; // 低频
                        const double local = luma709(pixR(bp), pixG(bp), pixB(bp)) / 255.0; // 局部亮度
                        const double highMask = smoothstep(0.5, 1.0, local); // 高光权重
                        const double lowMask = 1.0 - highMask; // 阴影权重
                        const double delta = hi * highMask * 55.0 + sh * lowMask * 55.0; // 增益
                        row[x] = makePixel(clampi(int(pixR(p) + delta), 0, 255),
                                           clampi(int(pixG(p) + delta), 0, 255),
                                           clampi(int(pixB(p) + delta), 0, 255), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 胶片颗粒。
        Bitmap filmGrain(const Bitmap& src, double amount, double size, double roughness, double colorRatio) // 颗粒
        {
            if (amount <= 0.0) // 无强度
                return src; // 原样
            Bitmap out = src; // 输出
            const double k = clampd(amount / 100.0, 0.0, 1.0) * 42.0; // 幅度
            const double block = clampd(size, 0.5, 4.0); // 尺寸
            const double rough = clampd(roughness / 100.0, 0.0, 1.0); // 粗糙
            const double color = clampd(colorRatio / 100.0, 0.0, 1.0); // 彩色比例
            const int step = std::max(1, int(std::lround(block * 1.5))); // 步长
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const double luma = luma709(pixR(p), pixG(p), pixB(p)) / 255.0; // 亮度
                        const double weight = 0.35 + 0.65 * (1.0 - std::fabs(luma - 0.5) * 2.0); // 中间调
                        const double n0 = noiseHash(x / step, y / step, 1337); // 噪声
                        const double n1 = noiseHash(x / step, y / step, 7331); // 彩色 1
                        const double n2 = noiseHash(x / step, y / step, 4242); // 彩色 2
                        const double mono = n0 * k * weight * (1.0 - rough * 0.3); // 单色
                        const double cr = lerpd(mono, n1 * k * weight, color); // 红
                        const double cg = lerpd(mono, n2 * k * weight, color); // 绿
                        const double cb = lerpd(mono, n0 * k * weight, color); // 蓝
                        row[x] = makePixel(clampi(int(pixR(p) + cr), 0, 255),
                                           clampi(int(pixG(p) + cg), 0, 255),
                                           clampi(int(pixB(p) + cb), 0, 255), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 八色区 HSL。
        Bitmap applyHslBands(const Bitmap& src, const double hue[8], const double sat[8], const double lum[8]) // HSL
        {
            Bitmap out = src; // 输出
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        double r = pixR(p) / 255.0; // 红
                        double g = pixG(p) / 255.0; // 绿
                        double b = pixB(p) / 255.0; // 蓝
                        double h = 0, s = 0, v = 0; // HSV
                        rgbToHsv(r, g, b, h, s, v); // 转 HSV
                        const int band = clampi(int(h / 45.0), 0, 7); // 色区
                        const double center = band * 45.0 + 22.5; // 中心
                        double distance = std::fabs(h - center); // 距离
                        if (distance > 180.0) distance = 360.0 - distance; // 环形
                        const double weight = std::max(0.0, 1.0 - distance / 30.0); // 权重
                        if (weight > 0.0) // 有影响
                        {
                            h = std::fmod(h + hue[band] * 0.3 * weight + 360.0, 360.0); // 色相
                            s = clampd(s * (1.0 + sat[band] / 100.0 * weight), 0.0, 1.0); // 饱和
                            v = clampd(v * (1.0 + lum[band] / 100.0 * weight), 0.0, 1.0); // 明度
                            hsvToRgb(h, s, v, r, g, b); // 转回
                        }
                        row[x] = makePixel(unitToByte(r), unitToByte(g), unitToByte(b), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 分离色调。
        Bitmap applySplitTone(const Bitmap& src, double shadowHue, double shadowSat,
                              double highlightHue, double highlightSat, double balance) // 分离色调
        {
            if (shadowSat <= 0.0 && highlightSat <= 0.0) // 无需处理
                return src; // 原样
            Bitmap out = src; // 输出
            double sr = 0, sg = 0, sb = 0, hr = 0, hg = 0, hb = 0; // 两端颜色
            hsvToRgb(shadowHue, 1.0, 1.0, sr, sg, sb); // 阴影
            hsvToRgb(highlightHue, 1.0, 1.0, hr, hg, hb); // 高光
            const double split = clampd(0.5 + balance / 200.0, 0.0, 1.0); // 分界
            const double sAmount = clampd(shadowSat / 100.0, 0.0, 1.0) * 0.35; // 阴影量
            const double hAmount = clampd(highlightSat / 100.0, 0.0, 1.0) * 0.35; // 高光量
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const double luma = luma709(pixR(p), pixG(p), pixB(p)) / 255.0; // 亮度
                        const double sm = (1.0 - smoothstep(0.0, split, luma)) * sAmount; // 阴影
                        const double hm = smoothstep(split, 1.0, luma) * hAmount; // 高光
                        row[x] = makePixel(clampi(int(pixR(p) * (1 - sm - hm) + sr * 255 * sm + hr * 255 * hm), 0, 255),
                                           clampi(int(pixG(p) * (1 - sm - hm) + sg * 255 * sm + hg * 255 * hm), 0, 255),
                                           clampi(int(pixB(p) * (1 - sm - hm) + sb * 255 * sm + hb * 255 * hm), 0, 255),
                                           pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 颜色平衡。
        Bitmap applyColorBalance(const Bitmap& src, const double shadow[3], const double mid[3],
                                 const double high[3]) // 平衡
        {
            Bitmap out = src; // 输出
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const double luma = luma709(pixR(p), pixG(p), pixB(p)) / 255.0; // 亮度
                        const double sw = (1.0 - luma) * (1.0 - luma); // 阴影
                        const double mw = 1.0 - std::fabs(luma - 0.5) * 2.0; // 中间
                        const double hw = luma * luma; // 高光
                        const double r = pixR(p) + (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2; // 红
                        const double g = pixG(p) + (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2; // 绿
                        const double b = pixB(p) + (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2; // 蓝
                        row[x] = makePixel(unitToByte(r / 255.0), unitToByte(g / 255.0), unitToByte(b / 255.0),
                                           pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }

        // 灰世界。
        void estimateGrayWorld(const Bitmap& src, double& gainR, double& gainG, double& gainB) // 灰世界
        {
            long long sumR = 0, sumG = 0, sumB = 0, count = 0; // 累加
            const int stepX = std::max(1, src.width / 320); // 步长
            const int stepY = std::max(1, src.height / 240); // 步长
            for (int y = 0; y < src.height; y += stepY) // 每行
                for (int x = 0; x < src.width; x += stepX) // 每列
                {
                    const uint32_t p = src.at(x, y); // 像素
                    const int luma = int(luma709(pixR(p), pixG(p), pixB(p))); // 亮度
                    if (luma < 20 || luma > 240) // 排除极端
                        continue; // 跳过
                    sumR += pixR(p);
                    sumG += pixG(p);
                    sumB += pixB(p); // 累加
                    ++count; // 计数
                }
            const double avgR = count ? double(sumR) / count : 128.0; // 红
            const double avgG = count ? double(sumG) / count : 128.0; // 绿
            const double avgB = count ? double(sumB) / count : 128.0; // 蓝
            const double gray = (avgR + avgG + avgB) / 3.0; // 目标灰
            gainR = clampd(gray / std::max(1.0, avgR), 0.4, 2.5); // 红增益
            gainG = clampd(gray / std::max(1.0, avgG), 0.4, 2.5); // 绿增益
            gainB = clampd(gray / std::max(1.0, avgB), 0.4, 2.5); // 蓝增益
        }

        // 自动曝光。
        double estimateAutoExposureEv(const Bitmap& src) // 自动曝光
        {
            const int stepX = std::max(1, src.width / 400); // 步长
            const int stepY = std::max(1, src.height / 300); // 步长
            std::vector<int> samples; // 样本
            for (int y = 0; y < src.height; y += stepY) // 每行
                for (int x = 0; x < src.width; x += stepX) // 每列
                {
                    const uint32_t p = src.at(x, y); // 像素
                    samples.push_back(int(luma709(pixR(p), pixG(p), pixB(p)))); // 收集
                }
            if (samples.empty()) // 无样本
                return 0.0; // 不调整
            std::nth_element(samples.begin(), samples.begin() + samples.size() / 2, samples.end()); // 中位数
            const double median = std::max(1.0, double(samples[samples.size() / 2])); // 中位亮度
            return clampd(std::log2(0.46 * 255.0 / median), -3.0, 3.0); // EV
        }

        // 直方图。
        Histogram histogram(const Bitmap& src) // 直方图
        {
            Histogram data; // 结果
            if (src.empty()) // 空图
                return data; // 返回
            int red[256] = {0}, green[256] = {0}, blue[256] = {0}, luma[256] = {0}; // 四条
            for (int y = 0; y < src.height; ++y) // 每行
            {
                const uint32_t* row = src.line(y); // 行
                for (int x = 0; x < src.width; ++x) // 每列
                {
                    const uint32_t p = row[x]; // 像素
                    ++red[pixR(p)]; // 红
                    ++green[pixG(p)]; // 绿
                    ++blue[pixB(p)]; // 蓝
                    ++luma[clampi(int(luma709(pixR(p), pixG(p), pixB(p))), 0, 255)]; // 亮度
                }
            }
            for (int i = 0; i < 256; ++i) // 复制
            {
                data.red[i] = red[i]; // 红
                data.green[i] = green[i]; // 绿
                data.blue[i] = blue[i]; // 蓝
                data.luma[i] = luma[i]; // 亮度
                data.maxCount = std::max(data.maxCount, std::max(red[i], std::max(green[i], blue[i]))); // 最大
            }
            return data; // 返回
        }

        // 平均色。
        uint32_t averageColor(const Bitmap& src) // 平均色
        {
            long long r = 0, g = 0, b = 0, n = 0; // 累加
            const int stepX = std::max(1, src.width / 200); // 步长
            const int stepY = std::max(1, src.height / 200); // 步长
            for (int y = 0; y < src.height; y += stepY) // 每行
                for (int x = 0; x < src.width; x += stepX) // 每列
                {
                    const uint32_t p = src.at(x, y); // 像素
                    r += pixR(p);
                    g += pixG(p);
                    b += pixB(p); // 累加
                    ++n; // 计数
                }
            return n > 0 ? makePixel(int(r / n), int(g / n), int(b / n), 255) : makePixel(0, 0, 0, 255); // 返回
        }

        // 色彩空间转换。
        Bitmap convertColorSpace(const Bitmap& src, const std::string& targetSpace) // 色彩空间
        {
            if (src.empty()) // 空图
                return src; // 返回
            if (targetSpace.empty() || targetSpace == "sRGB") // 默认
                return src; // 无需转换
            double matrix[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 目标矩阵
            double gamma = 2.2; // 伽马
            if (targetSpace == "AdobeRGB") // AdobeRGB
            {
                const double m[9] = {
                    0.5767309, 0.1855540, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085
                };
                std::memcpy(matrix, m, sizeof(m));
                gamma = 2.19921875; // 矩阵与伽马
            }
            else if (targetSpace == "ProPhoto" || targetSpace == "ProPhoto RGB") // ProPhoto
            {
                const double m[9] = {
                    0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.8252100
                };
                std::memcpy(matrix, m, sizeof(m));
                gamma = 1.8; // 矩阵
            }
            else if (targetSpace == "DisplayP3" || targetSpace == "P3") // P3
            {
                const double m[9] = {
                    0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444
                };
                std::memcpy(matrix, m, sizeof(m));
                gamma = 2.2; // 矩阵
            }
            else if (targetSpace == "Rec2020" || targetSpace == "BT.2020") // Rec2020
            {
                const double m[9] = {
                    0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851
                };
                std::memcpy(matrix, m, sizeof(m));
                gamma = 2.2; // 矩阵
            }
            else // 未知
                return src; // 不转换
            const double srgb[9] = {
                0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920, 0.9503041
            }; // sRGB→XYZ
            auto invert3x3 = [](const double m[9], double out[9]) // 求逆
            {
                const double det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6])
                    + m[2] * (m[3] * m[7] - m[4] * m[6]); // 行列式
                if (std::fabs(det) < 1e-12) // 奇异
                {
                    out[0] = 1;
                    out[1] = 0;
                    out[2] = 0;
                    out[3] = 0;
                    out[4] = 1;
                    out[5] = 0;
                    out[6] = 0;
                    out[7] = 0;
                    out[8] = 1;
                    return; // 单位矩阵
                }
                const double id = 1.0 / det; // 逆行列式
                out[0] = (m[4] * m[8] - m[5] * m[7]) * id; // 逐项
                out[1] = (m[2] * m[7] - m[1] * m[8]) * id; // 逐项
                out[2] = (m[1] * m[5] - m[2] * m[4]) * id; // 逐项
                out[3] = (m[5] * m[6] - m[3] * m[8]) * id; // 逐项
                out[4] = (m[0] * m[8] - m[2] * m[6]) * id; // 逐项
                out[5] = (m[2] * m[3] - m[0] * m[5]) * id; // 逐项
                out[6] = (m[3] * m[7] - m[4] * m[6]) * id; // 逐项
                out[7] = (m[1] * m[6] - m[0] * m[7]) * id; // 逐项
                out[8] = (m[0] * m[4] - m[1] * m[3]) * id; // 逐项
            };
            double inv[9]; // 逆矩阵
            invert3x3(matrix, inv); // 求逆
            double combo[9]; // 组合矩阵
            for (int i = 0; i < 3; ++i) // 行
                for (int j = 0; j < 3; ++j) // 列
                {
                    combo[i * 3 + j] = 0.0; // 清零
                    for (int k = 0; k < 3; ++k) // 累加
                        combo[i * 3 + j] += inv[i * 3 + k] * srgb[k * 3 + j]; // 乘
                }
            Bitmap out = src; // 输出
            parallelRows(out.height, [&](int y0, int y1) // 并行
            {
                for (int y = y0; y < y1; ++y) // 每行
                {
                    uint32_t* row = out.line(y); // 行
                    for (int x = 0; x < out.width; ++x) // 每列
                    {
                        const uint32_t p = row[x]; // 像素
                        const double r = srgbToLinear(pixR(p) / 255.0); // 线性红
                        const double g = srgbToLinear(pixG(p) / 255.0); // 线性绿
                        const double b = srgbToLinear(pixB(p) / 255.0); // 线性蓝
                        double rr = combo[0] * r + combo[1] * g + combo[2] * b; // 目标红
                        double gg = combo[3] * r + combo[4] * g + combo[5] * b; // 目标绿
                        double bb = combo[6] * r + combo[7] * g + combo[8] * b; // 目标蓝
                        rr = std::pow(clampd(rr, 0.0, 1.0), 1.0 / gamma); // 编码
                        gg = std::pow(clampd(gg, 0.0, 1.0), 1.0 / gamma); // 编码
                        bb = std::pow(clampd(bb, 0.0, 1.0), 1.0 / gamma); // 编码
                        row[x] = makePixel(unitToByte(rr), unitToByte(gg), unitToByte(bb), pixA(p)); // 写
                    }
                }
            }, 0); // 默认线程
            return out; // 返回
        }
    } // namespace ops                                                              // 算子结束
} // namespace xu                                                              // 命名空间结束