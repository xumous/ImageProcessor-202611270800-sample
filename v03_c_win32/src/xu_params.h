/* =============================================================================
 * xu_params.h —— 全部可调参数、曲线数学、JSON 读写
 * 作者：徐某
 * 界面只改这份表，引擎只读这份表；撤销、预设、批量、缓存键全部围绕它。
 * 字段顺序按界面页签排列，方便一边看 UI 一边核对，徐某就是这样防止漏项的。
 * ========================================================================== */
#ifndef XU_PARAMS_H
#define XU_PARAMS_H

#include "xu_common.h"

/* 一条单调三次曲线：控制点按 X 升序存放，坐标都是 0..1。 */
typedef struct XuCurve
{
    int count; /* 控制点数量 */
    double x[XU_MAX_CURVE_POINTS]; /* 横坐标 */
    double y[XU_MAX_CURVE_POINTS]; /* 纵坐标 */
} XuCurve;

/* 一组曲线：主 RGB + 红绿蓝三条通道曲线。 */
typedef struct XuCurveSet
{
    BOOL enabled; /* 总开关 */
    XuCurve rgb; /* 主曲线 */
    XuCurve red; /* 红通道 */
    XuCurve green; /* 绿通道 */
    XuCurve blue; /* 蓝通道 */
} XuCurveSet;

/* 单个色相区的 HSL 调整量。 */
typedef struct XuHslBand
{
    double hue; /* 色相偏移 -100..100 */
    double saturation; /* 饱和调整 -100..100 */
    double luminance; /* 明度调整 -100..100 */
} XuHslBand;

/* 主参数表：与规格逐字段对应。 */
typedef struct XuParams
{
    /* ---------------- 几何 ---------------- */
    int quarterTurns; /* 90 度旋转次数 0..3 */
    double straighten; /* 任意角校正 -45..45 */
    BOOL flipH; /* 水平翻转 */
    BOOL flipV; /* 垂直翻转 */
    BOOL cropEnabled; /* 裁剪开关 */
    double cropX, cropY, cropW, cropH; /* 归一化裁剪框 */
    BOOL resizeEnabled; /* 输出缩放开关 */
    int resizeWidth, resizeHeight; /* 目标宽高，0 表示跟随 */
    BOOL resizeKeepAspect; /* 保持宽高比 */
    wchar_t colorSpace[32]; /* sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020 */

    /* ---------------- 白平衡 ---------------- */
    double temperature; /* 色温 2000..12000K */
    double tint; /* 色调 -100..100 */
    BOOL wbEnabled; /* 白平衡开关 */
    double wbShiftR, wbShiftG, wbShiftB; /* 三通道微调 */

    /* ---------------- 明暗 ---------------- */
    double exposure; /* 曝光 EV -5..5 */
    double contrast; /* 对比 -100..100 */
    double highlights; /* 高光 -100..100 */
    double shadows; /* 阴影 -100..100 */
    double whites; /* 白色色阶 */
    double blacks; /* 黑色色阶 */
    double brightness; /* 亮度 */
    double gamma; /* 伽马 0.1..3 */
    double blackPoint; /* 输入黑场 0..0.5 */
    double whitePoint; /* 输入白场 0.5..1 */
    XuCurveSet curve; /* 曲线集合 */

    /* ---------------- 颜色 ---------------- */
    double saturation; /* 饱和度 */
    double vibrance; /* 自然饱和度 */
    double hueShift; /* 全局色相 */
    double colorBalanceShadow[3]; /* 阴影 RGB 平衡 */
    double colorBalanceMid[3]; /* 中间调 RGB 平衡 */
    double colorBalanceHigh[3]; /* 高光 RGB 平衡 */
    BOOL splitToneEnabled; /* 分离色调开关 */
    double splitShadowHue, splitShadowSat; /* 阴影色相/饱和 */
    double splitHighlightHue, splitHighlightSat; /* 高光色相/饱和 */
    double splitBalance; /* 分离平衡 */
    XuHslBand hsl[XU_HSL_BANDS]; /* 八色区 */

    /* ---------------- 细节 ---------------- */
    double clarity; /* 清晰度 */
    double dehaze; /* 去雾 */
    double texture; /* 纹理 */
    double sharpenAmount; /* 锐化强度 0..200 */
    double sharpenRadius; /* 锐化半径 0.3..10 */
    double sharpenThreshold; /* 锐化阈值 0..100 */
    double denoiseLuma; /* 亮度降噪 */
    double denoiseChroma; /* 色彩降噪 */

    /* ---------------- 胶片 ---------------- */
    wchar_t filmStock[64]; /* 胶片 id */
    double filmStrength; /* 胶片强度 0..1 */
    double filmExposure; /* 胶片曝光 -3..3 */
    BOOL autoExposure; /* 自动测光 */
    wchar_t printStock[64]; /* 相纸 id */
    double printExposure; /* 放大曝光 */
    double printY, printM; /* 黄/洋红滤镜 */
    double preflash; /* 预闪 */
    BOOL grainEnabled; /* 颗粒开关 */
    double grainAmount, grainSize; /* 颗粒强度/大小 */
    double grainRoughness, grainColor; /* 粗糙度/彩色比例 */
    BOOL halationEnabled; /* 光晕开关 */
    double halationAmount, halationScale, halationProtect; /* 光晕参数 */
    BOOL glareEnabled; /* 眩光开关 */
    double glareAmount, glareThreshold; /* 眩光参数 */
    BOOL diffusionEnabled; /* 柔光镜开关 */
    int diffusionType; /* 0 黑柔 1 白柔 2 珠光 */
    double diffusionStrength; /* 柔光强度 */
    BOOL contrastMaskEnabled; /* 对比遮罩开关 */
    double contrastMaskHighlights, contrastMaskShadows; /* 对比遮罩参数 */
    BOOL sceneLatitudeEnabled; /* 场景宽容度开关 */
    double sceneHighRoom, sceneShadowRoom, sceneRolloff; /* 宽容度参数 */
    double lensBlur; /* 镜头柔化 */
    BOOL edrEnabled; /* 扩展动态范围 */
    BOOL vignetteEnabled; /* 暗角开关 */
    double vignetteAmount, vignetteMidpoint, vignetteFeather; /* 暗角参数 */

    /* ---------------- 特效 ---------------- */
    int effectType; /* 0..13 */
    double effectAmount; /* 强度 */
    double effectRadius; /* 半径/长度 */
    double effectAngle; /* 动感模糊角度 */
    int posterizeLevels; /* 色调分离级数 */
    int thresholdValue; /* 二值化阈值 */
    BOOL thresholdAdaptive; /* 自适应阈值 */
    BOOL sobelOverlay; /* Sobel 叠加彩图 */
    double pixelSize; /* 像素块大小 */
    XuPixel duotoneShadow; /* 双色调暗部色 */
    XuPixel duotoneHighlight; /* 双色调亮部色 */
    double softGlowThreshold; /* 柔光阈值 */

    /* ---------------- 视觉 ---------------- */
    BOOL cvEnabled; /* CV 总开关 */
    BOOL cvUseGray; /* 是否灰度化 */
    int grayWeightR, grayWeightG, grayWeightB; /* 灰度权重 */
    int meanRadius; /* 均值滤波半径 */
    double cvGamma; /* CV 伽马 */
    int cvToneFunction; /* 0 对数 1 反色 2 分段 3 色调分离 4 伪彩 */
    int cvToneParam; /* 函数参数 */
    BOOL faceDetectEnabled, faceEnhance; /* 人脸检测/增强 */

    /* ---------------- 水印 ---------------- */
    BOOL wmEnabled; /* 水印开关 */
    wchar_t wmText[256]; /* 水印文字 */
    wchar_t wmFontFamily[64]; /* 字体族 */
    double wmSize; /* 字号（短边百分比） */
    XuPixel wmColor; /* 颜色 ARGB */
    double wmOpacity; /* 不透明度 */
    int wmPosition; /* 0..8 九宫格 */
    double wmRotation; /* 旋转角度 */
    double wmMargin; /* 边距百分比 */
    BOOL wmTile; /* 平铺 */
    wchar_t wmImagePath[XU_MAX_PATH]; /* 图片水印路径 */
    double wmImageScale; /* 图片宽度百分比 */

    /* ---------------- 导出 ---------------- */
    int exportQuality; /* JPEG 质量 1..100 */
    wchar_t exportFormat[16]; /* jpg/png/bmp/tif */
    BOOL exportKeepMetadata; /* 保留元数据 */
    wchar_t exportFileNamePattern[128]; /* 文件名模板 */
} XuParams;

/* 构造/重置/复制。 */
void xu_params_default(XuParams* p); /* 恢复出厂默认 */
void xu_params_copy(XuParams* dst, const XuParams* src); /* 深拷贝 */
int xu_params_equal(const XuParams* a, const XuParams* b); /* 序列化比较 */

/* 曲线数学。 */
void xu_curve_reset(XuCurve* c); /* 复位为线性 */
void xu_curve_normalize(XuCurve* c); /* 钳制、排序、去重 */
double xu_curve_sample(const XuCurve* c, double x); /* 单调三次求值 */
void xu_curve_lut(const XuCurve* c, int lut[256]); /* 展开成 256 项表 */
void xu_curve_set_reset(XuCurveSet* set); /* 四条曲线全部复位 */

/* JSON。 */
void xu_params_to_json(const XuParams* p, XuStr* out); /* 写参数对象 */
void xu_params_from_json(XuParams* p, const XuJson* obj); /* 从对象读，缺失字段保留默认 */

#endif /* XU_PARAMS_H */