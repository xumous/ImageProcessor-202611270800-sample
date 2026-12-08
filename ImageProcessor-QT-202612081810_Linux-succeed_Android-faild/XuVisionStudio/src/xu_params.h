// -----------------------------------------------------------------------------
// xu_params.h —— 全部可调参数的统一数据模型
// 作者：徐某
// 设计要点：所有编辑都是“参数化”的，原图永远不改动；
// 撤销/重做、预设、批量处理、JSON 保存都只需要保存这一份参数表。
// -----------------------------------------------------------------------------
#ifndef XU_PARAMS_H                                                             // 防止重复包含
#define XU_PARAMS_H                                                             // 包含标记

#include <QByteArray>                                                           // 字节数组
#include <QColor>                                                               // 颜色
#include <QJsonObject>                                                          // JSON 对象
#include <QPointF>                                                              // 浮点坐标（曲线控制点）
#include <QString>                                                              // 字符串
#include <QVector>                                                              // 动态数组

// 曲线控制点：x 为输入（0..1），y 为输出（0..1）
using XuCurvePoints = QVector<QPointF>; // 曲线点列表别名

// 曲线组：RGB 主曲线 + 红/绿/蓝三条通道曲线
struct XuCurveSet // 曲线集合
{
    bool enabled = false; // 是否启用曲线
    XuCurvePoints rgb; // 主 RGB 曲线
    XuCurvePoints red; // 红通道曲线
    XuCurvePoints green; // 绿通道曲线
    XuCurvePoints blue; // 蓝通道曲线

    void reset() // 恢复默认（不影响 enabled）
    {
        rgb = {{0.0, 0.0}, {1.0, 1.0}}; // 主曲线默认线性
        red = {{0.0, 0.0}, {1.0, 1.0}}; // 红通道默认线性
        green = {{0.0, 0.0}, {1.0, 1.0}}; // 绿通道默认线性
        blue = {{0.0, 0.0}, {1.0, 1.0}}; // 蓝通道默认线性
    }
};

// 八色相区：红、橙、黄、绿、青、蓝、紫、洋红
constexpr int XU_HSL_BANDS = 8; // 色相分区数量

// 单个色相区的 HSL 调整量，范围均为 -100..100
struct XuHslBand // 单色区参数
{
    double hue = 0.0; // 色相偏移
    double saturation = 0.0; // 饱和度调整
    double luminance = 0.0; // 明度调整
};

// 内置特效类型枚举
enum XuEffectType // 特效种类
{
    XuEffectNone = 0, // 无特效
    XuEffectBlur, // 高斯模糊
    XuEffectMotionBlur, // 动感模糊
    XuEffectRadialBlur, // 径向模糊
    XuEffectPixelate, // 像素化/马赛克
    XuEffectPosterize, // 色调分离
    XuEffectPseudoColor, // 伪彩色
    XuEffectSobel, // Sobel 边缘检测
    XuEffectThreshold, // 二值化
    XuEffectEmboss, // 浮雕
    XuEffectSoftGlow, // 柔光
    XuEffectDuotone, // 双色调
    XuEffectSketch, // 素描
    XuEffectInvert, // 反色
    XuEffectCount // 数量（哨兵）
};

// 函数变换类型（参考任务 9 的五种像素函数）
enum XuToneFunction // 函数变换种类
{
    XuToneLog = 0, // 对数变换
    XuToneNegative, // 反色
    XuToneContrastStretch, // 分段线性拉伸
    XuTonePosterize, // 色调分离
    XuTonePseudoColor, // 伪彩色
    XuToneCount // 数量（哨兵）
};

// 水印位置枚举：九宫格
enum XuWatermarkPosition // 水印位置
{
    XuWmTopLeft = 0, // 左上
    XuWmTopCenter, // 上中
    XuWmTopRight, // 右上
    XuWmMiddleLeft, // 左中
    XuWmCenter, // 正中
    XuWmMiddleRight, // 右中
    XuWmBottomLeft, // 左下
    XuWmBottomCenter, // 下中
    XuWmBottomRight, // 右下
    XuWmTiled // 平铺
};

// 主参数表：包含界面上的每一个可调项
struct XuParams // 参数集合
{
    // ---------------- 几何 ----------------
    int quarterTurns = 0; // 90 度旋转次数（0..3）
    double straighten = 0.0; // 任意角度校正（-45..45 度）
    bool flipH = false; // 水平翻转
    bool flipV = false; // 垂直翻转
    bool cropEnabled = false; // 是否启用裁剪
    double cropX = 0.0; // 裁剪左边界（0..1 归一化）
    double cropY = 0.0; // 裁剪上边界（0..1 归一化）
    double cropW = 1.0; // 裁剪宽度（0..1 归一化）
    double cropH = 1.0; // 裁剪高度（0..1 归一化）
    bool resizeEnabled = false; // 是否启用输出缩放
    int resizeWidth = 0; // 目标宽度（0 表示跟随比例）
    int resizeHeight = 0; // 目标高度（0 表示跟随比例）
    bool resizeKeepAspect = true; // 保持宽高比
    QString colorSpace = QStringLiteral("sRGB"); // 输出色彩空间

    // ---------------- 白平衡 ----------------
    double temperature = 6500.0; // 色温（开尔文）
    double tint = 0.0; // 色调（绿-洋红，-100..100）
    bool wbEnabled = true; // 是否启用白平衡
    double wbShiftR = 0.0; // 白平衡红通道微调
    double wbShiftG = 0.0; // 白平衡绿通道微调
    double wbShiftB = 0.0; // 白平衡蓝通道微调

    // ---------------- 明暗与色调 ----------------
    double exposure = 0.0; // 曝光补偿（EV，-5..+5）
    double contrast = 0.0; // 对比度（-100..100）
    double highlights = 0.0; // 高光（-100..100）
    double shadows = 0.0; // 阴影（-100..100）
    double whites = 0.0; // 白色色阶（-100..100）
    double blacks = 0.0; // 黑色色阶（-100..100）
    double brightness = 0.0; // 亮度（-100..100）
    double gamma = 1.0; // 伽马（0.1..3.0）
    double blackPoint = 0.0; // 输入黑场（0..0.5）
    double whitePoint = 1.0; // 输入白场（0.5..1）
    XuCurveSet curve; // 曲线

    // ---------------- 颜色 ----------------
    double saturation = 0.0; // 饱和度（-100..100）
    double vibrance = 0.0; // 自然饱和度（-100..100）
    double hueShift = 0.0; // 全局色相偏移（-180..180）
    double colorBalanceShadow[3] = {0.0, 0.0, 0.0}; // 阴影 RGB 平衡
    double colorBalanceMid[3] = {0.0, 0.0, 0.0}; // 中间调 RGB 平衡
    double colorBalanceHigh[3] = {0.0, 0.0, 0.0}; // 高光 RGB 平衡
    bool splitToneEnabled = false; // 分离色调开关
    double splitShadowHue = 220.0; // 阴影色相
    double splitShadowSat = 0.0; // 阴影饱和度
    double splitHighlightHue = 45.0; // 高光色相
    double splitHighlightSat = 0.0; // 高光饱和度
    double splitBalance = 0.0; // 分离平衡（-100..100）
    XuHslBand hsl[XU_HSL_BANDS]; // 八色区 HSL 调整

    // ---------------- 细节 ----------------
    double clarity = 0.0; // 清晰度/局部对比（-100..100）
    double dehaze = 0.0; // 去雾（-100..100）
    double texture = 0.0; // 纹理（-100..100）
    double sharpenAmount = 0.0; // 锐化强度（0..200）
    double sharpenRadius = 1.0; // 锐化半径（像素，0.3..10）
    double sharpenThreshold = 0.0; // 锐化阈值（0..100）
    double denoiseLuma = 0.0; // 亮度降噪（0..100）
    double denoiseChroma = 0.0; // 色彩降噪（0..100）

    // ---------------- 胶片模拟（Layer 1） ----------------
    QString filmStock = QStringLiteral("none"); // 胶片型号 id
    double filmStrength = 1.0; // 胶片效果强度（0..1）
    double filmExposure = 0.0; // 胶片曝光（EV）
    bool autoExposure = false; // 自动测光（渲染时重新计算）
    QString printStock = QStringLiteral("none"); // 相纸型号 id
    double printExposure = 0.0; // 放大机曝光（档）
    double printY = 0.0; // 黄滤镜偏移
    double printM = 0.0; // 洋红滤镜偏移
    double preflash = 0.0; // 预闪曝光
    bool grainEnabled = false; // 颗粒开关
    double grainAmount = 25.0; // 颗粒强度（0..100）
    double grainSize = 1.0; // 颗粒大小（0.5..4）
    double grainRoughness = 50.0; // 颗粒粗糙度（0..100）
    double grainColor = 0.0; // 彩色颗粒比例（0..100）
    bool halationEnabled = false; // 光晕开关
    double halationAmount = 40.0; // 光晕强度（0..100）
    double halationScale = 1.0; // 光晕扩散范围（0.2..3）
    double halationProtect = 4.0; // 高光保护（EV）
    bool glareEnabled = false; // 眩光/辉光开关
    double glareAmount = 20.0; // 眩光强度（0..100）
    double glareThreshold = 70.0; // 眩光阈值（0..100）
    bool diffusionEnabled = false; // 柔光镜开关
    int diffusionType = 0; // 柔光镜类型（0 黑柔/1 白柔/2 珠光）
    double diffusionStrength = 35.0; // 柔光强度（0..100）
    bool contrastMaskEnabled = false; // 对比遮罩开关
    double contrastMaskHighlights = 0.0; // 高光扩展
    double contrastMaskShadows = 0.0; // 阴影压缩
    bool sceneLatitudeEnabled = false; // 场景宽容度映射开关
    double sceneHighRoom = 0.0; // 高光容纳（档）
    double sceneShadowRoom = 0.0; // 阴影容纳（档）
    double sceneRolloff = 2.0; // 过渡柔和度
    double lensBlur = 0.0; // 镜头柔化（微米尺度近似）
    bool edrEnabled = false; // 扩展动态范围渲染
    bool vignetteEnabled = false; // 暗角开关
    double vignetteAmount = 0.0; // 暗角强度（-100..100）
    double vignetteMidpoint = 50.0; // 暗角中心位置
    double vignetteFeather = 60.0; // 暗角羽化

    // ---------------- 内置特效 ----------------
    int effectType = XuEffectNone; // 当前特效
    double effectAmount = 50.0; // 特效强度
    double effectRadius = 8.0; // 模糊半径等
    double effectAngle = 0.0; // 动感模糊角度
    int posterizeLevels = 8; // 色调分离级数
    int thresholdValue = 128; // 二值化阈值
    bool thresholdAdaptive = false; // 是否自适应阈值
    bool sobelOverlay = false; // 边缘是否叠加到彩图
    double pixelSize = 12.0; // 像素块大小
    QColor duotoneShadow = QColor(24, 38, 84); // 双色调暗部颜色
    QColor duotoneHighlight = QColor(244, 198, 120); // 双色调亮部颜色
    double softGlowThreshold = 60.0; // 柔光阈值

    // ---------------- 参考任务 9 的计算机视觉工具 ----------------
    bool cvEnabled = false; // 是否启用 CV 工具链
    bool cvUseGray = true; // 是否先灰度化
    int grayWeightR = 1; // 灰度权重 R
    int grayWeightG = 1; // 灰度权重 G
    int grayWeightB = 1; // 灰度权重 B
    int meanRadius = 0; // 均值滤波半径（0 关闭）
    double cvGamma = 1.0; // CV 伽马
    int cvToneFunction = XuToneLog; // CV 函数变换
    int cvToneParam = 50; // CV 函数参数
    bool faceDetectEnabled = false; // 人脸检测开关
    bool faceEnhance = false; // 人脸区域提亮/柔化

    // ---------------- 水印 ----------------
    bool wmEnabled = false; // 水印开关
    QString wmText; // 文字水印内容
    QString wmFontFamily = QStringLiteral("Microsoft YaHei"); // 水印字体
    double wmSize = 4.0; // 字号（相对短边百分比）
    QColor wmColor = QColor(255, 255, 255, 210); // 水印颜色（含透明度）
    double wmOpacity = 70.0; // 不透明度（0..100）
    int wmPosition = XuWmBottomRight; // 水印位置
    double wmRotation = 0.0; // 旋转角度
    double wmMargin = 3.0; // 边距（百分比）
    bool wmTile = false; // 是否平铺
    QString wmImagePath; // 图片水印路径
    double wmImageScale = 15.0; // 图片水印宽度（百分比）

    // ---------------- 导出 ----------------
    int exportQuality = 95; // JPEG 质量
    QString exportFormat = QStringLiteral("jpg"); // 默认导出格式
    bool exportKeepMetadata = true; // 保留元数据（尽力而为）
    QString exportFileNamePattern = QStringLiteral("%name%_%film%"); // 文件名模板

    // 构造函数：初始化曲线默认值
    XuParams(); // 声明构造函数（实现在 cpp）

    // 恢复出厂默认参数
    void reset(); // 重置所有字段

    // 序列化：保存预设、设置、历史记录都会用到
    QJsonObject toJson() const; // 转 JSON
    void fromJson(const QJsonObject& object); // 从 JSON 读取（缺省字段保持默认）

    // 判断是否与另一组参数完全相同（用于减少无意义的重新渲染）
    bool equals(const XuParams& other) const; // 参数比较

    // 二进制打包（体积小，用于撤销栈，避免 QJson 开销）
    QByteArray toBytes() const; // 二进制序列化
    void fromBytes(const QByteArray& bytes); // 二进制反序列化
};

// 曲线工具：把控制点整理成合法顺序（至少两个点，x 递增）
void xuNormalizeCurve(XuCurvePoints& points); // 声明曲线规范化

// 曲线采样：给定归一化输入 x，返回曲线输出 y
double xuSampleCurve(const XuCurvePoints& points, double x); // 声明单点采样

// 曲线生成查找表：输出 256 项，值域 0..255
void xuBuildCurveLut(const XuCurvePoints& points, int lut[256]); // 声明 LUT 构建

#endif // XU_PARAMS_H                                                           // 结束包含保护