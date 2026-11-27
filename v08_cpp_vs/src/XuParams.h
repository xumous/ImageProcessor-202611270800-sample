// -----------------------------------------------------------------------------
// XuParams.h —— 全部可调参数的统一数据模型
// 作者：徐某
// 徐某说：原图是一张底片，参数才是暗房里的手。只要参数表还在，
// 照片就永远不会被“改坏”，撤销和预设也只是把这只手换个姿势。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuCommon.h"                                                          // 公共工具（clampd/unitToByte）
#include "XuJson.h"                                                            // JSON 序列化

namespace xu
{
    // 进入命名空间

    // 曲线控制点：x 为输入，y 为输出，范围都是 0..1。
    struct CurvePoint // 曲线点
    {
        double x = 0.0; // 输入
        double y = 0.0; // 输出
    };

    // 曲线组：主 RGB + 红/绿/蓝三条通道。
    struct CurveSet // 曲线集合
    {
        bool enabled = false; // 总开关
        std::vector<CurvePoint> rgb = {{0.0, 0.0}, {1.0, 1.0}}; // 主曲线
        std::vector<CurvePoint> red = {{0.0, 0.0}, {1.0, 1.0}}; // 红
        std::vector<CurvePoint> green = {{0.0, 0.0}, {1.0, 1.0}}; // 绿
        std::vector<CurvePoint> blue = {{0.0, 0.0}, {1.0, 1.0}}; // 蓝
        void reset(); // 复位为线性
    };

    // 八色区：红橙黄绿青蓝紫洋红。
    constexpr int XU_HSL_BANDS = 8; // 色区数

    // 单个色区的 HSL 调整。
    struct HslBand // 色区
    {
        double hue = 0.0; // 色相 -100..100
        double saturation = 0.0; // 饱和 -100..100
        double luminance = 0.0; // 明度 -100..100
    };

    // 特效枚举。
    enum EffectType // 特效
    {
        EffectNone = 0, EffectBlur, EffectMotionBlur, EffectRadialBlur, EffectPixelate,
        EffectPosterize, EffectPseudoColor, EffectSobel, EffectThreshold, EffectEmboss,
        EffectSoftGlow, EffectDuotone, EffectSketch, EffectInvert, EffectCount
    };

    // CV 函数变换枚举。
    enum ToneFunction // 函数变换
    {
        ToneLog = 0, ToneNegative, ToneContrastStretch, TonePosterize, TonePseudoColor, ToneCount
    };

    // 水印位置枚举。
    enum WatermarkPosition // 水印位置
    {
        WmTopLeft = 0, WmTopCenter, WmTopRight, WmMiddleLeft, WmCenter, WmMiddleRight,
        WmBottomLeft, WmBottomCenter, WmBottomRight, WmTiled
    };

    // 主参数表。
    struct Params // 参数集合
    {
        // 几何
        int quarterTurns = 0; // 90° 次数
        double straighten = 0.0; // 校正角度
        bool flipH = false; // 水平翻转
        bool flipV = false; // 垂直翻转
        bool cropEnabled = false; // 裁剪
        double cropX = 0.0; // 左
        double cropY = 0.0; // 上
        double cropW = 1.0; // 宽
        double cropH = 1.0; // 高
        bool resizeEnabled = false; // 输出缩放
        int resizeWidth = 0; // 目标宽
        int resizeHeight = 0; // 目标高
        bool resizeKeepAspect = true; // 保持比例
        std::string colorSpace = "sRGB"; // 色彩空间

        // 白平衡
        double temperature = 6500.0; // 色温
        double tint = 0.0; // 色调
        bool wbEnabled = true; // 白平衡开关
        double wbShiftR = 0.0; // 红微调
        double wbShiftG = 0.0; // 绿微调
        double wbShiftB = 0.0; // 蓝微调

        // 明暗
        double exposure = 0.0; // 曝光
        double contrast = 0.0; // 对比
        double highlights = 0.0; // 高光
        double shadows = 0.0; // 阴影
        double whites = 0.0; // 白色
        double blacks = 0.0; // 黑色
        double brightness = 0.0; // 亮度
        double gamma = 1.0; // 伽马
        double blackPoint = 0.0; // 黑场
        double whitePoint = 1.0; // 白场
        CurveSet curve; // 曲线

        // 颜色
        double saturation = 0.0; // 饱和
        double vibrance = 0.0; // 自然饱和
        double hueShift = 0.0; // 色相
        double colorBalanceShadow[3] = {0, 0, 0}; // 阴影平衡
        double colorBalanceMid[3] = {0, 0, 0}; // 中间调平衡
        double colorBalanceHigh[3] = {0, 0, 0}; // 高光平衡
        bool splitToneEnabled = false; // 分离色调
        double splitShadowHue = 220.0; // 阴影色相
        double splitShadowSat = 0.0; // 阴影饱和
        double splitHighlightHue = 45.0; // 高光色相
        double splitHighlightSat = 0.0; // 高光饱和
        double splitBalance = 0.0; // 平衡
        HslBand hsl[XU_HSL_BANDS]; // 八色区

        // 细节
        double clarity = 0.0; // 清晰度
        double dehaze = 0.0; // 去雾
        double texture = 0.0; // 纹理
        double sharpenAmount = 0.0; // 锐化强度
        double sharpenRadius = 1.0; // 锐化半径
        double sharpenThreshold = 0.0; // 锐化阈值
        double denoiseLuma = 0.0; // 亮度降噪
        double denoiseChroma = 0.0; // 色度降噪

        // 胶片
        std::string filmStock = "none"; // 胶片
        double filmStrength = 1.0; // 强度
        double filmExposure = 0.0; // 胶片曝光
        bool autoExposure = false; // 自动测光
        std::string printStock = "none"; // 相纸
        double printExposure = 0.0; // 放大曝光
        double printY = 0.0; // 黄滤镜
        double printM = 0.0; // 洋红滤镜
        double preflash = 0.0; // 预闪
        bool grainEnabled = false; // 颗粒开关
        double grainAmount = 25.0; // 颗粒强度
        double grainSize = 1.0; // 颗粒大小
        double grainRoughness = 50.0; // 粗糙度
        double grainColor = 0.0; // 彩色颗粒
        bool halationEnabled = false; // 光晕
        double halationAmount = 40.0; // 光晕强度
        double halationScale = 1.0; // 光晕范围
        double halationProtect = 4.0; // 高光保护
        bool glareEnabled = false; // 眩光
        double glareAmount = 20.0; // 眩光强度
        double glareThreshold = 70.0; // 眩光阈值
        bool diffusionEnabled = false; // 柔光镜
        int diffusionType = 0; // 柔光类型
        double diffusionStrength = 35.0; // 柔光强度
        bool contrastMaskEnabled = false; // 对比遮罩
        double contrastMaskHighlights = 0.0; // 高光扩展
        double contrastMaskShadows = 0.0; // 阴影压缩
        bool sceneLatitudeEnabled = false; // 宽容度
        double sceneHighRoom = 0.0; // 高光容纳
        double sceneShadowRoom = 0.0; // 阴影容纳
        double sceneRolloff = 2.0; // 过渡
        double lensBlur = 0.0; // 镜头柔化
        bool edrEnabled = false; // EDR
        bool vignetteEnabled = false; // 暗角
        double vignetteAmount = 0.0; // 暗角强度
        double vignetteMidpoint = 50.0; // 中点
        double vignetteFeather = 60.0; // 羽化

        // 特效
        int effectType = EffectNone; // 类型
        double effectAmount = 50.0; // 强度
        double effectRadius = 8.0; // 半径
        double effectAngle = 0.0; // 角度
        int posterizeLevels = 8; // 级数
        int thresholdValue = 128; // 阈值
        bool thresholdAdaptive = false; // 自适应
        bool sobelOverlay = false; // 叠加
        double pixelSize = 12.0; // 像素块
        uint32_t duotoneShadow = 0xFF182654; // 双色暗部
        uint32_t duotoneHighlight = 0xFFF4C678; // 双色亮部
        double softGlowThreshold = 60.0; // 柔光阈值

        // CV
        bool cvEnabled = false; // CV 开关
        bool cvUseGray = true; // 灰度化
        int grayWeightR = 1; // 权重 R
        int grayWeightG = 1; // 权重 G
        int grayWeightB = 1; // 权重 B
        int meanRadius = 0; // 均值半径
        double cvGamma = 1.0; // CV 伽马
        int cvToneFunction = ToneLog; // 函数
        int cvToneParam = 50; // 参数
        bool faceDetectEnabled = false; // 人脸定位
        bool faceEnhance = false; // 人脸增强

        // 水印
        bool wmEnabled = false; // 开关
        std::string wmText; // 文本（UTF-8）
        std::string wmFontFamily = "Microsoft YaHei"; // 字体
        double wmSize = 4.0; // 字号%
        uint32_t wmColor = 0xD2FFFFFF; // 颜色 ARGB
        double wmOpacity = 70.0; // 不透明度
        int wmPosition = WmBottomRight; // 位置
        double wmRotation = 0.0; // 旋转
        double wmMargin = 3.0; // 边距%
        bool wmTile = false; // 平铺
        std::string wmImagePath; // 图片水印
        double wmImageScale = 15.0; // 图片比例

        // 导出
        int exportQuality = 95; // 质量
        std::string exportFormat = "jpg"; // 格式
        bool exportKeepMetadata = true; // 保留元数据
        std::string exportFileNamePattern = "%name%_%film%"; // 文件名模板

        // 恢复默认。
        void reset(); // 重置
        // 转 JSON。
        Json toJson() const; // 序列化
        // 从 JSON 读取。
        void fromJson(const Json& object); // 反序列化
        // 比较。
        bool equals(const Params& other) const; // 参数比较
        // 二进制风格序列化（这里用紧凑 JSON 文本，撤销栈足够小）。
        std::string toBytes() const; // 转字节
        void fromBytes(const std::string& bytes); // 从字节恢复
    };

    // 曲线工具。
    void normalizeCurve(std::vector<CurvePoint> & points); // 规范化
    double sampleCurve(const std::vector<CurvePoint>& points, double x); // 单点采样
    void buildCurveLut(const std::vector<CurvePoint>& points, int lut[256]); // 生成 LUT
} // namespace xu                                                              // 命名空间结束