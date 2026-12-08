// -----------------------------------------------------------------------------
// XuImage.h —— 像素级图像算子库（全部手写，不依赖 OpenCV/ImageMagick）
// 作者：徐某
// 徐某说：图像不过是一张写满数字的方格纸，只要肯一格一格看，就没有魔法。
// 这里统一用 XuBitmap（32 位 BGRA，0xAARRGGBB），方便与 GDI+ 互通。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuCommon.h"                                                          // 公共工具与 Win32 类型

namespace xu
{
    // 进入命名空间

    // 32 位位图容器：宽、高、像素数组；像素顺序与 Qt 的 ARGB32 一致。
    struct Bitmap // 位图
    {
        int width = 0; // 宽
        int height = 0; // 高
        std::vector<uint32_t> px; // 像素数组

        // 默认构造。
        Bitmap() = default; // 默认
        // 构造并分配。
        Bitmap(int w, int h) : width(w), height(h), px(size_t(w > 0 ? w : 0) * size_t(h > 0 ? h : 0), 0u)
        {
        } // 分配
        // 是否为空。
        bool empty() const { return width <= 0 || height <= 0 || px.empty(); } // 判断
        // 行指针。
        uint32_t* line(int y) { return px.data() + size_t(y) * size_t(width); } // 可写行
        const uint32_t* line(int y) const { return px.data() + size_t(y) * size_t(width); } // 只读行
        // 取像素。
        uint32_t at(int x, int y) const { return line(y)[x]; } // 读取
        // 写像素。
        void put(int x, int y, uint32_t p) { line(y)[x] = p; } // 写入
        // 填充颜色。
        void fill(uint32_t p) { std::fill(px.begin(), px.end(), p); } // 填充
    };

    // 直方图：R/G/B/亮度四条 256 桶。
    struct Histogram // 直方图
    {
        int red[256] = {0}; // 红
        int green[256] = {0}; // 绿
        int blue[256] = {0}; // 蓝
        int luma[256] = {0}; // 亮度
        int maxCount = 1; // 最大值（绘图归一化）
    };

    // 图像算子：全部是自由函数，方便组合与测试。
    namespace ops
    {
        // 算子集合

        Bitmap fitPreview(const Bitmap& src, int maxEdge); // 预览缩放（长边限制）
        Bitmap resample(const Bitmap& src, int w, int h); // 双线性缩放
        Bitmap rotateQuarter(const Bitmap& src, int turns); // 90° 旋转
        Bitmap rotateFree(const Bitmap& src, double degrees); // 任意角旋转
        Bitmap flip(const Bitmap& src, bool horizontal, bool vertical); // 翻转
        Bitmap cropNormalized(const Bitmap& src, double x, double y, double w, double h); // 归一化裁剪

        Bitmap applyExposure(const Bitmap& src, double ev); // 曝光
        Bitmap applyBrightnessContrast(const Bitmap& src, double brightness, double contrast); // 亮度对比
        Bitmap applyHighlightsShadows(const Bitmap& src, double highlights, double shadows); // 高光阴影
        Bitmap applyWhiteBalance(const Bitmap& src, double temperature, double tint,
                                 double shiftR, double shiftG, double shiftB); // 白平衡
        Bitmap applyColorAdjust(const Bitmap& src, double saturation, double vibrance, double hueShift); // 颜色
        Bitmap applyChannelLuts(const Bitmap& src, const int lutR[256], const int lutG[256], const int lutB[256]);
        // LUT
        Bitmap applyGamma(const Bitmap& src, double gamma); // 伽马
        Bitmap toGrayscale(const Bitmap& src, int wr, int wg, int wb); // 灰度
        Bitmap meanFilter(const Bitmap& src, int radius); // 均值滤波（盒式）
        Bitmap boxBlur(const Bitmap& src, int radius); // 盒式模糊
        Bitmap gaussianBlur(const Bitmap& src, double sigma); // 高斯模糊（三级盒式）
        Bitmap motionBlur(const Bitmap& src, double angle, int length); // 动感模糊
        Bitmap radialBlur(const Bitmap& src, int strength); // 径向模糊
        Bitmap unsharpMask(const Bitmap& src, double radius, double amount, double threshold); // 锐化
        Bitmap denoise(const Bitmap& src, double luma, double chroma); // 降噪
        Bitmap clarity(const Bitmap& src, double amount, int radius); // 清晰度
        Bitmap dehaze(const Bitmap& src, double amount); // 去雾
        Bitmap convolve3x3(const Bitmap& src, const double kernel[9], double bias, bool grayResult); // 卷积
        Bitmap sobel(const Bitmap& src); // Sobel
        Bitmap sobelOverlay(const Bitmap& src, int threshold, double opacity); // Sobel 叠加
        Bitmap thresholdFixed(const Bitmap& src, int threshold); // 固定阈值
        Bitmap thresholdAdaptive(const Bitmap& src, int& used); // 自适应阈值
        Bitmap posterize(const Bitmap& src, int levels); // 色调分离
        Bitmap pseudoColor(const Bitmap& src); // 伪彩色
        Bitmap toneLog(const Bitmap& src, double strength); // 对数变换
        Bitmap invert(const Bitmap& src); // 反色
        Bitmap contrastStretch(const Bitmap& src, int param); // 对比拉伸
        Bitmap pixelate(const Bitmap& src, int block); // 像素化
        Bitmap emboss(const Bitmap& src); // 浮雕
        Bitmap sketch(const Bitmap& src); // 素描
        Bitmap duotone(const Bitmap& src, uint32_t shadow, uint32_t highlight); // 双色调
        Bitmap vignette(const Bitmap& src, double amount, double midpoint, double feather); // 暗角
        Bitmap softGlow(const Bitmap& src, double threshold, double amount, double radius); // 柔光
        Bitmap halation(const Bitmap& src, double amount, double scale, double protectEv); // 光晕
        Bitmap glare(const Bitmap& src, double amount, double threshold); // 眩光
        Bitmap diffusion(const Bitmap& src, int type, double strength); // 柔光镜
        Bitmap sceneLatitude(const Bitmap& src, double highlightRoom, double shadowRoom, double rolloff); // 宽容度
        Bitmap contrastMask(const Bitmap& src, double highlights, double shadows); // 对比遮罩
        Bitmap filmGrain(const Bitmap& src, double amount, double size, double roughness, double colorRatio); // 颗粒
        Bitmap applyHslBands(const Bitmap& src, const double hue[8], const double sat[8], const double lum[8]); // HSL
        Bitmap applySplitTone(const Bitmap& src, double shadowHue, double shadowSat,
                              double highlightHue, double highlightSat, double balance); // 分离色调
        Bitmap applyColorBalance(const Bitmap& src, const double shadow[3], const double mid[3],
                                 const double high[3]); // 颜色平衡
        void estimateGrayWorld(const Bitmap& src, double& gainR, double& gainG, double& gainB); // 灰世界
        double estimateAutoExposureEv(const Bitmap& src); // 自动曝光
        Histogram histogram(const Bitmap& src); // 直方图
        uint32_t averageColor(const Bitmap& src); // 平均色
        Bitmap convertColorSpace(const Bitmap& src, const std::string& targetSpace); // 色彩空间
    } // namespace ops                                                              // 算子结束
} // namespace xu                                                              // 命名空间结束