// -----------------------------------------------------------------------------
// xu_image.h —— 像素级图像算子库（全部手写，不依赖任何第三方图像库）
// 作者：徐某
// 说明：所有函数都接受并返回 QImage，内部统一按 ARGB32 处理；
//       大图运算通过 xuParallelRows 分条带并行，充分发挥多核性能。
// -----------------------------------------------------------------------------
#ifndef XU_IMAGE_H                                                              // 防止重复包含
#define XU_IMAGE_H                                                              // 包含标记

#include <QImage>                                                               // 图像
#include <QSize>                                                                // 尺寸
#include <QVector>                                                              // 数组
#include <functional>                                                           // 回调

// 直方图数据：256 级，R/G/B/亮度四条曲线
struct XuHistogramData // 直方图结构
{
    int red[256] = {0}; // 红色分布
    int green[256] = {0}; // 绿色分布
    int blue[256] = {0}; // 蓝色分布
    int luma[256] = {0}; // 亮度分布
    int maxCount = 1; // 最大计数（用于归一化绘图）
};

// 图像算子命名空间：全部是自由函数，方便组合与测试
namespace XuImageOps // 算子集合
{
    // 把图像缩放到“长边不超过 maxEdge”，用于实时预览加速
    QImage fitPreview(const QImage& source, int maxEdge); // 预览缩放

    // 高质量缩放（平滑插值）
    QImage resample(const QImage& source, int width, int height); // 缩放

    // 90 度旋转，turns 取 0..3
    QImage rotateQuarter(const QImage& source, int turns); // 旋转

    // 任意角度旋转（度），空白区域填充透明
    QImage rotateFree(const QImage& source, double degrees); // 自由旋转

    // 水平/垂直翻转
    QImage flip(const QImage& source, bool horizontal, bool vertical); // 翻转

    // 归一化矩形裁剪：x/y/w/h 都在 0..1
    QImage cropNormalized(const QImage& source, double x, double y, double w, double h); // 裁剪

    // 曝光补偿：EV 为档数，在线性光空间里乘 2^EV
    QImage applyExposure(const QImage& source, double ev); // 曝光

    // 亮度/对比度（线性近似，速度快，滑块实时）
    QImage applyBrightnessContrast(const QImage& source, double brightness, double contrast); // 亮度对比

    // 高光/阴影恢复：先提取亮度掩膜，再分别提亮/压暗
    QImage applyHighlightsShadows(const QImage& source, double highlights, double shadows); // 高光阴影

    // 白平衡：temp/tint 以 6500K/0 为基准，叠加三通道微调
    QImage applyWhiteBalance(const QImage& source, double temperature, double tint,
                             double shiftR, double shiftG, double shiftB); // 白平衡

    // 饱和度/自然饱和度/色相偏移
    QImage applyColorAdjust(const QImage& source, double saturation, double vibrance, double hueShift); // 颜色调整

    // 对图像应用 256 项通道查找表（三条 LUT 可不同）
    QImage applyChannelLuts(const QImage& source, const int lutR[256], const int lutG[256], const int lutB[256]); // LUT

    // 应用伽马：f(x) = 255 * (x/255)^gamma
    QImage applyGamma(const QImage& source, double gamma); // 伽马

    // 黑白灰度化：按三个整数权重加权平均
    QImage toGrayscale(const QImage& source, int weightR, int weightG, int weightB); // 灰度

    // 均值滤波：半径 0 表示不处理
    QImage meanFilter(const QImage& source, int radius); // 均值滤波

    // 盒式模糊（滑动窗口，O(1)/像素），用于各类空间特效的基础
    QImage boxBlur(const QImage& source, int radius); // 盒式模糊

    // 高斯模糊（三级盒式近似）
    QImage gaussianBlur(const QImage& source, double sigma); // 高斯模糊

    // 动感模糊：沿给定角度做线性卷积
    QImage motionBlur(const QImage& source, double angleDegrees, int length); // 动感模糊

    // 径向模糊：从中心向外缩放采样
    QImage radialBlur(const QImage& source, int strength); // 径向模糊

    // 反锐化掩模：radius 为模糊半径，amount 为强度（0..2），threshold 为最小差异
    QImage unsharpMask(const QImage& source, double radius, double amount, double threshold); // 锐化

    // 边缘保留降噪：luma/chroma 取 0..100
    QImage denoise(const QImage& source, double luma, double chroma); // 降噪

    // 局部对比（清晰度）：radius 为局部窗口，amount 取 -1..1
    QImage clarity(const QImage& source, double amount, int radius); // 清晰度

    // 去雾：暗通道先验的简化实现
    QImage dehaze(const QImage& source, double amount); // 去雾

    // 3x3 卷积（卷积核按行展开 9 个数），用于 Sobel/浮雕等
    QImage convolve3x3(const QImage& source, const double kernel[9], double bias, bool grayResult); // 卷积

    // Sobel 边缘强度图（灰度）
    QImage sobel(const QImage& source); // 边缘检测

    // 把边缘图以红色叠加到原图
    QImage sobelOverlay(const QImage& source, int threshold, double opacity); // 边缘叠加

    // 固定阈值二值化（先灰度化）
    QImage thresholdFixed(const QImage& source, int threshold); // 固定阈值

    // 自适应阈值：按整幅图平均亮度自动取阈值，返回实际阈值
    QImage thresholdAdaptive(const QImage& source, int& usedThreshold); // 自适应阈值

    // 色调分离：levels 取 2..32
    QImage posterize(const QImage& source, int levels); // 色调分离

    // 伪彩色：灰度按彩虹色带映射
    QImage pseudoColor(const QImage& source); // 伪彩色

    // 对数变换：提亮暗部
    QImage toneLog(const QImage& source, double strength); // 对数变换

    // 反色
    QImage invert(const QImage& source); // 反色

    // 分段线性拉伸：param 取 0..100，控制拐点
    QImage contrastStretch(const QImage& source, int param); // 对比拉伸

    // 像素化/马赛克：block 为方块边长
    QImage pixelate(const QImage& source, int block); // 像素化

    // 浮雕
    QImage emboss(const QImage& source); // 浮雕

    // 素描效果
    QImage sketch(const QImage& source); // 素描

    // 双色调：暗部/亮部映射到两种颜色
    QImage duotone(const QImage& source, const QColor& shadow, const QColor& highlight); // 双色调

    // 暗角：amount -100..100，midpoint/feather 0..100
    QImage vignette(const QImage& source, double amount, double midpoint, double feather); // 暗角

    // 柔光：高光区域模糊后叠加，threshold 0..100
    QImage softGlow(const QImage& source, double threshold, double amount, double radius); // 柔光

    // 光晕（Halation）：高光溢出到周围并偏红，模拟胶片背面反射
    QImage halation(const QImage& source, double amount, double scale, double protectEv); // 光晕

    // 眩光/辉光（Glare）：大面积高光泛白
    QImage glare(const QImage& source, double amount, double threshold); // 眩光

    // 柔光镜（Diffusion）：类型 0 黑柔、1 白柔、2 珠光
    QImage diffusion(const QImage& source, int type, double strength); // 柔光镜

    // 场景宽容度映射：压缩高光/阴影两端，保留中间调
    QImage sceneLatitude(const QImage& source, double highlightRoom, double shadowRoom, double rolloff); // 宽容度

    // 对比遮罩：大半径模糊提取局部对比，再拉开层次
    QImage contrastMask(const QImage& source, double highlights, double shadows); // 对比遮罩

    // 胶片颗粒：amount 0..100，size 0.5..4，colorRatio 0..100
    QImage filmGrain(const QImage& source, double amount, double size, double roughness, double colorRatio); // 颗粒

    // 色相/饱和度/明度八色区调整
    QImage applyHslBands(const QImage& source, const double hue[8], const double sat[8], const double lum[8]); // HSL

    // 分离色调
    QImage applySplitTone(const QImage& source, double shadowHue, double shadowSat,
                          double highlightHue, double highlightSat, double balance); // 分离色调

    // 三色调平衡（阴影/中间调/高光各三个 RGB 偏移）
    QImage applyColorBalance(const QImage& source, const double shadow[3], const double mid[3],
                             const double high[3]); // 颜色平衡

    // 自动白平衡：灰世界算法，返回建议的 RGB 增益
    void estimateGrayWorld(const QImage& source, double& gainR, double& gainG, double& gainB); // 灰世界

    // 自动曝光：按亮度中位数计算需要的 EV
    double estimateAutoExposureEv(const QImage& source); // 自动曝光

    // 计算直方图
    XuHistogramData histogram(const QImage& source); // 直方图

    // 计算图像平均颜色（用于界面信息）
    QColor averageColor(const QImage& source); // 平均色

    // 色彩空间转换：支持 sRGB / AdobeRGB / ProPhoto / DisplayP3 / Rec2020
    QImage convertColorSpace(const QImage& source, const QString& targetSpace); // 色彩空间
}

#endif // XU_IMAGE_H                                                           // 结束包含保护