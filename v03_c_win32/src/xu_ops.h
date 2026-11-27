/* =============================================================================
 * xu_ops.h —— 全部手写像素算子
 * 作者：徐某
 * 这里没有 OpenCV、没有 ImageMagick，每一个函数都是徐某按规格第 3 节逐条翻译。
 * 所有函数都吃 XuImage、吐出新的 XuImage，绝不原地破坏输入（水印除外）。
 * ========================================================================== */
#ifndef XU_OPS_H
#define XU_OPS_H

#include "xu_image.h"
#include "xu_params.h"

/* 直方图：RGB + 亮度四条 256 桶。 */
typedef struct XuHistogram
{
    int red[256]; /* 红通道计数 */
    int green[256]; /* 绿通道计数 */
    int blue[256]; /* 蓝通道计数 */
    int luma[256]; /* 亮度计数 */
    int maxCount; /* 最大计数，绘图归一化 */
} XuHistogram;

/* 人脸矩形；empty=1 表示未检测到。 */
typedef struct XuRect
{
    int x, y, w, h; /* 位置尺寸 */
    int empty; /* 是否为空 */
} XuRect;

/* 基础 LUT / 通道。 */
XuImage* xu_ops_apply_channel_luts(const XuImage* src, const int lr[256], const int lg[256], const int lb[256]);
/* 三通道查表 */
XuImage* xu_ops_exposure(const XuImage* src, double ev); /* 曝光 */
XuImage* xu_ops_brightness_contrast(const XuImage* src, double b, double c); /* 亮度对比 */
XuImage* xu_ops_highlights_shadows(const XuImage* src, double hi, double sh); /* 高光阴影 */
XuImage* xu_ops_white_balance(const XuImage* src, double temp, double tint, double sR, double sG, double sB); /* 白平衡 */
XuImage* xu_ops_color_adjust(const XuImage* src, double sat, double vib, double hue); /* 饱和/自然饱和/色相 */
XuImage* xu_ops_gamma(const XuImage* src, double gamma); /* 伽马 */
XuImage* xu_ops_grayscale(const XuImage* src, int wr, int wg, int wb); /* 灰度 */

/* 模糊族。 */
XuImage* xu_ops_box_blur(const XuImage* src, int radius); /* 盒式模糊 */
XuImage* xu_ops_mean_filter(const XuImage* src, int radius); /* 均值滤波 */
XuImage* xu_ops_gaussian_blur(const XuImage* src, double sigma); /* 高斯近似 */
XuImage* xu_ops_motion_blur(const XuImage* src, double angle, int len); /* 动感模糊 */
XuImage* xu_ops_radial_blur(const XuImage* src, int strength); /* 径向模糊 */
XuImage* xu_ops_unsharp_mask(const XuImage* src, double radius, double amount, double threshold); /* 反锐化 */
XuImage* xu_ops_denoise(const XuImage* src, double luma, double chroma); /* 双边降噪 */
XuImage* xu_ops_clarity(const XuImage* src, double amount, int radius); /* 清晰度 */
XuImage* xu_ops_dehaze(const XuImage* src, double amount); /* 去雾 */

/* 卷积/边缘/阈值/风格。 */
XuImage* xu_ops_convolve3x3(const XuImage* src, const double kernel[9], double bias, int gray); /* 3x3 卷积 */
XuImage* xu_ops_sobel(const XuImage* src); /* Sobel */
XuImage* xu_ops_sobel_overlay(const XuImage* src, int threshold, double opacity); /* Sobel 叠加 */
XuImage* xu_ops_threshold_fixed(const XuImage* src, int threshold); /* 固定阈值 */
XuImage* xu_ops_threshold_adaptive(const XuImage* src, int* used); /* 自适应阈值 */
XuImage* xu_ops_posterize(const XuImage* src, int levels); /* 色调分离 */
XuImage* xu_ops_pseudocolor(const XuImage* src); /* 伪彩色 */
XuImage* xu_ops_tone_log(const XuImage* src, double strength); /* 对数变换 */
XuImage* xu_ops_invert(const XuImage* src); /* 反色 */
XuImage* xu_ops_contrast_stretch(const XuImage* src, int param); /* 分段拉伸 */
XuImage* xu_ops_pixelate(const XuImage* src, int block); /* 像素化 */
XuImage* xu_ops_emboss(const XuImage* src); /* 浮雕 */
XuImage* xu_ops_sketch(const XuImage* src); /* 素描 */
XuImage* xu_ops_duotone(const XuImage* src, XuPixel shadow, XuPixel highlight); /* 双色调 */

/* 空间氛围。 */
XuImage* xu_ops_vignette(const XuImage* src, double amount, double mid, double feather); /* 暗角 */
XuImage* xu_ops_soft_glow(const XuImage* src, double threshold, double amount, double radius); /* 柔光 */
XuImage* xu_ops_halation(const XuImage* src, double amount, double scale, double protectEv); /* 光晕 */
XuImage* xu_ops_glare(const XuImage* src, double amount, double threshold); /* 眩光 */
XuImage* xu_ops_diffusion(const XuImage* src, int type, double strength); /* 柔光镜 */
XuImage* xu_ops_scene_latitude(const XuImage* src, double hiRoom, double shRoom, double rolloff); /* 宽容度 */
XuImage* xu_ops_contrast_mask(const XuImage* src, double highlights, double shadows); /* 对比遮罩 */
XuImage* xu_ops_film_grain(const XuImage* src, double amount, double size, double roughness, double colorRatio);
/* 颗粒 */

/* 颜色分区。 */
XuImage* xu_ops_hsl_bands(const XuImage* src, const double hue[8], const double sat[8], const double lum[8]); /* 八色区 */
XuImage* xu_ops_split_tone(const XuImage* src, double shHue, double shSat, double hiHue, double hiSat, double balance);
/* 分离色调 */
XuImage* xu_ops_color_balance(const XuImage* src, const double shadow[3], const double mid[3], const double high[3]);
/* 色彩平衡 */

/* 统计。 */
void xu_ops_estimate_gray_world(const XuImage* src, double* gr, double* gg, double* gb); /* 灰世界增益 */
double xu_ops_auto_exposure_ev(const XuImage* src); /* 自动曝光 EV */
void xu_ops_histogram(const XuImage* src, XuHistogram* out); /* 直方图 */
XuPixel xu_ops_average_color(const XuImage* src); /* 平均色 */
XuImage* xu_ops_convert_color_space(const XuImage* src, const wchar_t* space); /* 色彩空间转换 */

/* 人脸与水印。 */
void xu_ops_detect_face(const XuImage* src, XuRect* out); /* 纯手写人脸定位 */
XuImage* xu_ops_watermark(const XuImage* src, const XuParams* p); /* 文字/图片水印 */

#endif /* XU_OPS_H */