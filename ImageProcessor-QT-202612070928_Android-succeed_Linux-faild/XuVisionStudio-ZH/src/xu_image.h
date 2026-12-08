#include "xu_cn_keywords.h"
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
结构体 直方图数据 // 直方图结构
{
    整数 red[256] = {0}; // 红色分布
    整数 green[256] = {0}; // 绿色分布
    整数 blue[256] = {0}; // 蓝色分布
    整数 luma[256] = {0}; // 亮度分布
    整数 maxCount = 1; // 最大计数（用于归一化绘图）
};

// 图像算子命名空间：全部是自由函数，方便组合与测试
命名空间 XuImageOps // 算子集合
{
    // 把图像缩放到“长边不超过 maxEdge”，用于实时预览加速
    QImage fitPreview(常量 QImage& 源图, 整数 maxEdge); // 预览缩放

    // 高质量缩放（平滑插值）
    QImage resample(常量 QImage& 源图, 整数 width, 整数 height); // 缩放

    // 90 度旋转，turns 取 0..3
    QImage rotateQuarter(常量 QImage& 源图, 整数 turns); // 旋转

    // 任意角度旋转（度），空白区域填充透明
    QImage rotateFree(常量 QImage& 源图, 双精度 degrees); // 自由旋转

    // 水平/垂直翻转
    QImage flip(常量 QImage& 源图, 布尔 horizontal, 布尔 vertical); // 翻转

    // 归一化矩形裁剪：x/y/w/h 都在 0..1
    QImage cropNormalized(常量 QImage& 源图, 双精度 x, 双精度 y, 双精度 w, 双精度 h); // 裁剪

    // 曝光补偿：EV 为档数，在线性光空间里乘 2^EV
    QImage applyExposure(常量 QImage& 源图, 双精度 ev); // 曝光

    // 亮度/对比度（线性近似，速度快，滑块实时）
    QImage applyBrightnessContrast(常量 QImage& 源图, 双精度 亮度, 双精度 对比度); // 亮度对比

    // 高光/阴影恢复：先提取亮度掩膜，再分别提亮/压暗
    QImage applyHighlightsShadows(常量 QImage& 源图, 双精度 高光, 双精度 阴影); // 高光阴影

    // 白平衡：temp/tint 以 6500K/0 为基准，叠加三通道微调
    QImage applyWhiteBalance(常量 QImage& 源图, 双精度 色温, 双精度 色调,
                             双精度 shiftR, 双精度 shiftG, 双精度 shiftB); // 白平衡

    // 饱和度/自然饱和度/色相偏移
    QImage applyColorAdjust(常量 QImage& 源图, 双精度 饱和度, 双精度 自然饱和度, 双精度 色相偏移); // 颜色调整

    // 对图像应用 256 项通道查找表（三条 LUT 可不同）
    QImage applyChannelLuts(常量 QImage& 源图, 常量 整数 lutR[256], 常量 整数 lutG[256], 常量 整数 lutB[256]); // LUT

    // 应用伽马：f(x) = 255 * (x/255)^gamma
    QImage applyGamma(常量 QImage& 源图, 双精度 伽马); // 伽马

    // 黑白灰度化：按三个整数权重加权平均
    QImage toGrayscale(常量 QImage& 源图, 整数 weightR, 整数 weightG, 整数 weightB); // 灰度

    // 均值滤波：半径 0 表示不处理
    QImage meanFilter(常量 QImage& 源图, 整数 radius); // 均值滤波

    // 盒式模糊（滑动窗口，O(1)/像素），用于各类空间特效的基础
    QImage boxBlur(常量 QImage& 源图, 整数 radius); // 盒式模糊

    // 高斯模糊（三级盒式近似）
    QImage gaussianBlur(常量 QImage& 源图, 双精度 sigma); // 高斯模糊

    // 动感模糊：沿给定角度做线性卷积
    QImage motionBlur(常量 QImage& 源图, 双精度 angleDegrees, 整数 length); // 动感模糊

    // 径向模糊：从中心向外缩放采样
    QImage radialBlur(常量 QImage& 源图, 整数 strength); // 径向模糊

    // 反锐化掩模：radius 为模糊半径，amount 为强度（0..2），threshold 为最小差异
    QImage unsharpMask(常量 QImage& 源图, 双精度 radius, 双精度 amount, 双精度 threshold); // 锐化

    // 边缘保留降噪：luma/chroma 取 0..100
    QImage denoise(常量 QImage& 源图, 双精度 luma, 双精度 chroma); // 降噪

    // 局部对比（清晰度）：radius 为局部窗口，amount 取 -1..1
    QImage 清晰度(常量 QImage& 源图, 双精度 amount, 整数 radius); // 清晰度

    // 去雾：暗通道先验的简化实现
    QImage 去雾(常量 QImage& 源图, 双精度 amount); // 去雾

    // 3x3 卷积（卷积核按行展开 9 个数），用于 Sobel/浮雕等
    QImage convolve3x3(常量 QImage& 源图, 常量 双精度 kernel[9], 双精度 bias, 布尔 grayResult); // 卷积

    // Sobel 边缘强度图（灰度）
    QImage sobel(常量 QImage& 源图); // 边缘检测

    // 把边缘图以红色叠加到原图
    QImage 边缘叠加(常量 QImage& 源图, 整数 threshold, 双精度 opacity); // 边缘叠加

    // 固定阈值二值化（先灰度化）
    QImage thresholdFixed(常量 QImage& 源图, 整数 threshold); // 固定阈值

    // 自适应阈值：按整幅图平均亮度自动取阈值，返回实际阈值
    QImage 自适应阈值(常量 QImage& 源图, 整数& usedThreshold); // 自适应阈值

    // 色调分离：levels 取 2..32
    QImage posterize(常量 QImage& 源图, 整数 levels); // 色调分离

    // 伪彩色：灰度按彩虹色带映射
    QImage pseudoColor(常量 QImage& 源图); // 伪彩色

    // 对数变换：提亮暗部
    QImage toneLog(常量 QImage& 源图, 双精度 strength); // 对数变换

    // 反色
    QImage invert(常量 QImage& 源图); // 反色

    // 分段线性拉伸：param 取 0..100，控制拐点
    QImage contrastStretch(常量 QImage& 源图, 整数 param); // 对比拉伸

    // 像素化/马赛克：block 为方块边长
    QImage pixelate(常量 QImage& 源图, 整数 block); // 像素化

    // 浮雕
    QImage emboss(常量 QImage& 源图); // 浮雕

    // 素描效果
    QImage sketch(常量 QImage& 源图); // 素描

    // 双色调：暗部/亮部映射到两种颜色
    QImage duotone(常量 QImage& 源图, 常量 QColor& shadow, 常量 QColor& highlight); // 双色调

    // 暗角：amount -100..100，midpoint/feather 0..100
    QImage vignette(常量 QImage& 源图, 双精度 amount, 双精度 midpoint, 双精度 feather); // 暗角

    // 柔光：高光区域模糊后叠加，threshold 0..100
    QImage softGlow(常量 QImage& 源图, 双精度 threshold, 双精度 amount, 双精度 radius); // 柔光

    // 光晕（Halation）：高光溢出到周围并偏红，模拟胶片背面反射
    QImage halation(常量 QImage& 源图, 双精度 amount, 双精度 scale, 双精度 protectEv); // 光晕

    // 眩光/辉光（Glare）：大面积高光泛白
    QImage glare(常量 QImage& 源图, 双精度 amount, 双精度 threshold); // 眩光

    // 柔光镜（Diffusion）：类型 0 黑柔、1 白柔、2 珠光
    QImage diffusion(常量 QImage& 源图, 整数 type, 双精度 strength); // 柔光镜

    // 场景宽容度映射：压缩高光/阴影两端，保留中间调
    QImage sceneLatitude(常量 QImage& 源图, 双精度 highlightRoom, 双精度 shadowRoom, 双精度 rolloff); // 宽容度

    // 对比遮罩：大半径模糊提取局部对比，再拉开层次
    QImage contrastMask(常量 QImage& 源图, 双精度 高光, 双精度 阴影); // 对比遮罩

    // 胶片颗粒：amount 0..100，size 0.5..4，colorRatio 0..100
    QImage filmGrain(常量 QImage& 源图, 双精度 amount, 双精度 size, 双精度 roughness, 双精度 colorRatio); // 颗粒

    // 色相/饱和度/明度八色区调整
    QImage applyHslBands(常量 QImage& 源图, 常量 双精度 hue[8], 常量 双精度 sat[8], 常量 双精度 lum[8]); // HSL

    // 分离色调
    QImage applySplitTone(常量 QImage& 源图, 双精度 shadowHue, 双精度 shadowSat,
                          双精度 highlightHue, 双精度 highlightSat, 双精度 balance); // 分离色调

    // 三色调平衡（阴影/中间调/高光各三个 RGB 偏移）
    QImage applyColorBalance(常量 QImage& 源图, 常量 双精度 shadow[3], 常量 双精度 mid[3], 常量 双精度 high[3]); // 颜色平衡

    // 自动白平衡：灰世界算法，返回建议的 RGB 增益
    空类型 estimateGrayWorld(常量 QImage& 源图, 双精度& gainR, 双精度& gainG, 双精度& gainB); // 灰世界

    // 自动曝光：按亮度中位数计算需要的 EV
    双精度 estimateAutoExposureEv(常量 QImage& 源图); // 自动曝光

    // 计算直方图
    直方图数据 histogram(常量 QImage& 源图); // 直方图

    // 计算图像平均颜色（用于界面信息）
    QColor averageColor(常量 QImage& 源图); // 平均色

    // 色彩空间转换：支持 sRGB / AdobeRGB / ProPhoto / DisplayP3 / Rec2020
    QImage convertColorSpace(常量 QImage& 源图, 常量 QString& targetSpace); // 色彩空间
}

#endif // XU_IMAGE_H                                                           // 结束包含保护