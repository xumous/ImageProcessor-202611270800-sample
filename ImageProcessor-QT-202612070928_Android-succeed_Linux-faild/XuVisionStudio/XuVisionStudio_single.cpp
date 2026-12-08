// -----------------------------------------------------------------------------
// XuVisionStudio_single.cpp —— 徐某·光影工坊 单文件合并源码（Amalgamation）
// 作者：徐某
// 说明：
//   本文件由工程内全部头文件、界面定义（mainwindow.ui 的 uic 产物）与实现文件
//   物理合并而成，是项目唯一的工程源码。
//   配合静态 Qt 6.9.2 与静态 LibRaw 链接，编译后只产出一个 exe，无任何外部 DLL 依赖。
// -----------------------------------------------------------------------------

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

// ===================== 头文件原文：src/xu_common.h =====================
// -----------------------------------------------------------------------------
// xu_common.h —— 徐某·光影工坊 公共基础工具头文件
// 作者：徐某
// 本文件只放“所有模块都会用到”的小工具：钳制、插值、色彩空间换算、
// 温度换算、并行按行处理、统一日志、时间统计等，避免每个模块重复造轮子。
// -----------------------------------------------------------------------------
#ifndef XU_COMMON_H // 防止头文件被重复包含
#define XU_COMMON_H // 定义包含标记

#include <QColor>                    // 颜色类型
#include <QImage>                    // 图像类型
#include <QString>                   // 字符串类型
#include <QElapsedTimer>             // 高精度计时器
#include <QtConcurrent/QtConcurrent> // Qt 并行计算框架（多核加速）
#include <algorithm>                 // 标准算法
#include <cmath>                     // 数学函数
#include <cstdint>                   // 定长整数
#include <functional>                // std::function
#include <vector>                    // 动态数组

// 全局常量：圆周率，供角度/弧度换算使用
constexpr double XU_PI = 3.14159265358979323846; // 圆周率常量
// 全局常量：把“度”转成“弧度”的系数
constexpr double XU_DEG2RAD = XU_PI / 180.0; // 度转弧度
// 全局常量：把“弧度”转成“度”的系数
constexpr double XU_RAD2DEG = 180.0 / XU_PI; // 弧度转度

// 数值钳制：把 v 限制在 [lo, hi] 区间内
inline double xuClamp(double v, double lo, double hi) // 双精度钳制
{
    return v < lo ? lo : (v > hi ? hi : v); // 三目运算一次完成上下界判断
}

// 整数钳制：把 v 限制在 [lo, hi] 区间内
inline int xuClampInt(int v, int lo, int hi) // 整数钳制
{
    return v < lo ? lo : (v > hi ? hi : v); // 返回钳制后的整数
}

// 线性插值：t=0 返回 a，t=1 返回 b
inline double xuLerp(double a, double b, double t) // 双精度线性插值
{
    return a + (b - a) * t; // 标准 lerp 公式
}

// 平滑阶梯函数：在 [e0, e1] 之间平滑地从 0 过渡到 1，两端导数为 0
inline double xuSmoothStep(double e0, double e1, double x) // 平滑阶梯
{
    const double t = xuClamp((x - e0) / (e1 - e0), 0.0, 1.0); // 先归一化并钳制
    return t * t * (3.0 - 2.0 * t); // 经典 smoothstep 多项式
}

// 把 0..255 的字节值转成 0..1 的浮点值
inline double xuByteToUnit(int v) // 字节转单位值
{
    return double(v) / 255.0; // 直接除以 255
}

// 把 0..1 的浮点值转成 0..255 的字节值（四舍五入并钳制）
inline int xuUnitToByte(double v) // 单位值转字节
{
    return xuClampInt(int(std::lround(xuClamp(v, 0.0, 1.0) * 255.0)), 0, 255); // 先钳制再四舍五入
}

// sRGB 编码值（0..1）转线性光值（0..1），用于曝光、模糊等物理运算
inline double xuSrgbToLinear(double v) // sRGB 解码
{
    return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); // 分段公式
}

// 线性光值（0..1）转 sRGB 编码值（0..1）
inline double xuLinearToSrgb(double v) // sRGB 编码
{
    return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055; // 分段公式
}

// 计算亮度（Rec.709 权重，输入为 0..255）
inline double xuLuma709(int r, int g, int b) // 亮度计算
{
    return 0.2126 * r + 0.7152 * g + 0.0722 * b; // Rec.709 亮度公式
}

// 计算亮度（输入为 0..1 浮点）
inline double xuLuma709f(double r, double g, double b) // 浮点亮度
{
    return 0.2126 * r + 0.7152 * g + 0.0722 * b; // Rec.709 亮度公式
}

// 把色温（开尔文）换算成近似 RGB 乘数：基于黑体辐射的经典近似公式
inline void xuKelvinToRgb(double kelvin, double& outR, double& outG, double& outB)
{
    const double k = xuClamp(kelvin, 1000.0, 40000.0) / 100.0; // 先把开尔文除以 100
    double r = 255.0; // 红色初值
    double g = 255.0; // 绿色初值
    double b = 255.0; // 蓝色初值
    if (k <= 66.0) // 低温段公式
    {
        r = 255.0; // 低温红通道保持满值
        g = 99.4708025861 * std::log(k) - 161.1195681661; // 绿色近似
        b = (k <= 19.0) ? 0.0 : 138.5177312231 * std::log(k - 10.0) - 305.0447927307; // 蓝色近似
    }
    else // 高温段公式
    {
        r = 329.698727446 * std::pow(k - 60.0, -0.1332047592); // 红色近似
        g = 288.1221695283 * std::pow(k - 60.0, -0.0755148492); // 绿色近似
        b = 255.0; // 高温蓝通道保持满值
    }
    outR = xuClamp(r, 0.0, 255.0) / 255.0; // 归一化红
    outG = xuClamp(g, 0.0, 255.0) / 255.0; // 归一化绿
    outB = xuClamp(b, 0.0, 255.0) / 255.0; // 归一化蓝
}

// RGB 转 HSV：h 取 0..360，s/v 取 0..1
inline void xuRgbToHsv(double r, double g, double b, double& h, double& s, double& v)
{
    const double maxV = std::max(r, std::max(g, b)); // 最大通道
    const double minV = std::min(r, std::min(g, b)); // 最小通道
    const double delta = maxV - minV; // 色差
    v = maxV; // 明度就是最大通道
    s = maxV <= 1e-9 ? 0.0 : delta / maxV; // 饱和度
    if (delta <= 1e-9) // 接近灰色时色相无定义
    {
        h = 0.0; // 色相置零
        return; // 直接返回
    }
    if (maxV == r) // 最大通道是红色
        h = 60.0 * std::fmod((g - b) / delta, 6.0); // 红区色相公式
    else if (maxV == g) // 最大通道是绿色
        h = 60.0 * ((b - r) / delta + 2.0); // 绿区色相公式
    else // 最大通道是蓝色
        h = 60.0 * ((r - g) / delta + 4.0); // 蓝区色相公式
    if (h < 0.0) // 处理负角度
        h += 360.0; // 转回 0..360
}

// HSV 转 RGB：输入 h 取 0..360，s/v 取 0..1
inline void xuHsvToRgb(double h, double s, double v, double& r, double& g, double& b)
{
    h = std::fmod(h, 360.0); // 色相归一化
    if (h < 0.0) // 处理负色相
        h += 360.0; // 转回正值
    const double c = v * s; // 色度
    const double x = c * (1.0 - std::fabs(std::fmod(h / 60.0, 2.0) - 1.0)); // 中间分量
    const double m = v - c; // 提亮偏移
    double rr = 0.0, gg = 0.0, bb = 0.0; // 临时通道
    if (h < 60.0)
    {
        rr = c;
        gg = x;
        bb = 0.0;
    } // 红到黄
    else if (h < 120.0)
    {
        rr = x;
        gg = c;
        bb = 0.0;
    } // 黄到绿
    else if (h < 180.0)
    {
        rr = 0.0;
        gg = c;
        bb = x;
    } // 绿到青
    else if (h < 240.0)
    {
        rr = 0.0;
        gg = x;
        bb = c;
    } // 青到蓝
    else if (h < 300.0)
    {
        rr = x;
        gg = 0.0;
        bb = c;
    } // 蓝到洋红
    else
    {
        rr = c;
        gg = 0.0;
        bb = x;
    } // 洋红到红
    r = rr + m; // 加偏移得到红
    g = gg + m; // 加偏移得到绿
    b = bb + m; // 加偏移得到蓝
}

// 统一日志函数：输出到调试控制台，同时可选写入外部日志文件
void xuLog(const QString& message); // 声明日志函数

// 把 QImage 强制转换为 ARGB32 格式（统一像素布局，后续指针运算才安全）
QImage xuToArgb32(const QImage& source); // 声明格式转换

// 生成棋盘格背景（用于透明图片预览），tile 为每格像素数
QPixmap xuCheckerboard(int width, int height, int tile, const QColor& a, const QColor& b);

// 并行按行处理：把高度拆成若干条带，交给 Qt 线程池同时执行
// fn 的签名是 void(int y0, int y1)，表示处理 [y0, y1) 行
void xuParallelRows(int height, const std::function<void(int, int)>& fn, int bandsHint = 0);

// 并行处理一维区间：把 [0, count) 拆成若干部份并行执行
void xuParallelFor(int count, const std::function<void(int, int)>& fn, int bandsHint = 0);

// 返回当前可用的硬件线程数（至少为 1）
int xuHardwareThreads(); // 声明线程数查询

// 一个简单的耗时统计助手：构造时开始计时，elapsedMs 返回毫秒
class XuTimer // 计时器类
{
public:
    XuTimer() { m_timer.start(); } // 构造即开始计时
    double elapsedMs() const { return double(m_timer.nsecsElapsed()) / 1e6; } // 返回已过毫秒数
private:
    QElapsedTimer m_timer; // 内部高精度计时器
};

#endif // XU_COMMON_H                                                           // 结束包含保护

// ===================== 头文件原文：src/xu_params.h =====================
// -----------------------------------------------------------------------------
// xu_params.h —— 全部可调参数的统一数据模型
// 作者：徐某
// 设计要点：所有编辑都是“参数化”的，原图永远不改动；
// 撤销/重做、预设、批量处理、JSON 保存都只需要保存这一份参数表。
// -----------------------------------------------------------------------------
#ifndef XU_PARAMS_H // 防止重复包含
#define XU_PARAMS_H // 包含标记

#include <QByteArray>  // 字节数组
#include <QColor>      // 颜色
#include <QJsonObject> // JSON 对象
#include <QPointF>     // 浮点坐标（曲线控制点）
#include <QString>     // 字符串
#include <QVector>     // 动态数组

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

// ===================== 头文件原文：src/xu_image.h =====================
// -----------------------------------------------------------------------------
// xu_image.h —— 像素级图像算子库（全部手写，不依赖任何第三方图像库）
// 作者：徐某
// 说明：所有函数都接受并返回 QImage，内部统一按 ARGB32 处理；
//       大图运算通过 xuParallelRows 分条带并行，充分发挥多核性能。
// -----------------------------------------------------------------------------
#ifndef XU_IMAGE_H // 防止重复包含
#define XU_IMAGE_H // 包含标记

#include <QImage>     // 图像
#include <QSize>      // 尺寸
#include <QVector>    // 数组
#include <functional> // 回调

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

// ===================== 头文件原文：src/xu_film.h =====================
// -----------------------------------------------------------------------------
// xu_film.h —— 胶片与相纸模拟资料库
// 作者：徐某
// 说明：资料库里的每一款胶片/相纸都带有一组“可测量的外观参数”：
//       对比、饱和、暖调、暗部染色、高光染色、颗粒倾向、光晕倾向等。
//       渲染时按这些参数做逐像素的色彩与密度变换，再叠加空间效果。
// -----------------------------------------------------------------------------
#ifndef XU_FILM_H // 防止重复包含
#define XU_FILM_H // 包含标记

#include <QImage>  // 图像
#include <QString> // 字符串
#include <vector>  // 动态数组

// 胶片资料：一款胶片对应一条记录
struct XuFilmProfile // 胶片资料
{
    QString id; // 内部 id（保存到参数）
    QString nameZh; // 中文名
    QString nameEn; // 英文名
    QString group; // 分组：negative/positive/bw
    double contrast = 0.5; // 对比强度 0..1
    double saturation = 1.0; // 饱和度倍率
    double warmth = 0.0; // 暖调 -1..1
    double lift = 0.0; // 暗部抬升 0..0.15
    double shoulder = 0.3; // 高光肩部压缩 0..1
    double toe = 0.2; // 暗部趾部压缩 0..1
    double redBias = 0.0; // 红通道偏置
    double greenBias = 0.0; // 绿通道偏置
    double blueBias = 0.0; // 蓝通道偏置
    bool monochrome = false; // 是否黑白胶片
    double grainHint = 0.0; // 默认颗粒建议 0..100
    double halationHint = 0.0; // 默认光晕建议 0..100
    double shadowTint[3] = {0.0, 0.0, 0.0}; // 暗部染色
    double highlightTint[3] = {0.0, 0.0, 0.0}; // 高光染色
    double matrix[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 色彩交叉矩阵
};

// 相纸资料：一款相纸对应一条记录
struct XuPrintProfile // 相纸资料
{
    QString id; // 内部 id
    QString nameZh; // 中文名
    QString nameEn; // 英文名
    QString group; // 分组：still/cine/bw
    double contrast = 0.5; // 相纸对比
    double paperWhite = 0.96; // 纸白亮度
    double blackDensity = 0.04; // 最大黑密度
    double warmth = 0.0; // 暖调
    double saturation = 1.0; // 饱和倍率
    double gamma = 1.0; // 相纸伽马
    bool monochrome = false; // 黑白相纸
};

// 获取全部胶片资料（只读）
const std::vector<XuFilmProfile>& xuFilmProfiles(); // 胶片列表

// 获取全部相纸资料（只读）
const std::vector<XuPrintProfile>& xuPrintProfiles(); // 相纸列表

// 按 id 查找胶片，找不到返回 nullptr
const XuFilmProfile* xuFindFilm(const QString& id); // 查找胶片

// 按 id 查找相纸，找不到返回 nullptr
const XuPrintProfile* xuFindPrint(const QString& id); // 查找相纸

// 胶片渲染器：把参数表里的胶片/相纸部分应用到图像上
QImage xuApplyFilm(const QImage& source, const XuParams& params); // 渲染胶片外观

// 自动测光：返回让画面中灰落到胶片中灰所需的 EV
double xuFilmAutoExposureEv(const QImage& source, const XuFilmProfile* film); // 自动测光

#endif // XU_FILM_H                                                             // 结束包含保护

// ===================== 头文件原文：src/xu_face.h =====================
// -----------------------------------------------------------------------------
// xu_face.h —— 人脸定位（纯手写，不依赖 OpenCV / 模型文件）
// 作者：徐某
// 说明：参考帧差 + YCbCr 肤色模型的思路，针对静态照片做了适配：
//       在缩略图上做肤色分割、形态学闭运算、连通域标记，再按面积/长宽比打分。
// -----------------------------------------------------------------------------
#ifndef XU_FACE_H // 防止重复包含
#define XU_FACE_H // 包含标记

#include <QImage>  // 图像
#include <QRect>   // 矩形
#include <QVector> // 数组

// 人脸检测结果
struct XuFaceResult // 单次检测结果
{
    QVector<QRect> faces; // 所有人脸框（原图坐标）
    QRect largest; // 最大人脸框
    QImage skinMask; // 肤色掩膜（缩略图尺寸）
    int skinPixels = 0; // 肤色像素数
};

// 人脸定位器
class XuFaceFinder // 检测器类
{
public:
    XuFaceFinder(); // 构造

    // 检测所有人脸
    XuFaceResult detect(const QImage& image) const; // 检测

    // 只取最大人脸，找不到返回空矩形
    QRect detectLargestFace(const QImage& image) const; // 最大人脸
};

#endif // XU_FACE_H                                                             // 结束包含保护

// ===================== 头文件原文：src/xu_engine.h =====================
// -----------------------------------------------------------------------------
// xu_engine.h —— 渲染引擎：把参数表变成最终图像
// 作者：徐某
// 说明：引擎是纯 CPU + 多线程 + SIMD 友好循环的实现，不依赖 GPU；
//       预览渲染会自动缩小图像，导出渲染使用原始分辨率，
//       两者共用完全相同的算法链，保证“所见即所得”。
// -----------------------------------------------------------------------------
#ifndef XU_ENGINE_H // 防止重复包含
#define XU_ENGINE_H // 包含标记

#include <QImage>  // 图像
#include <QMutex>  // 互斥锁
#include <QSize>   // 尺寸
#include <QString> // 字符串

// 渲染结果：图像 + 耗时 + 尺寸信息
struct XuRenderResult // 渲染结果
{
    QImage image; // 渲染后的图像
    double elapsedMs = 0.0; // 渲染耗时（毫秒）
    QSize sourceSize; // 源图尺寸
    bool preview = false; // 是否预览渲染
    QString note; // 附加说明（错误信息等）
};

// 渲染引擎
class XuEngine // 引擎类
{
public:
    XuEngine(); // 构造函数

    // 设置源图（会复制一份，调用者可以立即释放自己的引用）
    void setSource(const QImage& source); // 设置源图

    // 获取源图
    QImage source() const; // 返回源图

    // 是否有图
    bool hasSource() const; // 是否已加载

    // 渲染：preview=true 时按 previewMaxEdge 缩小以加快速度
    XuRenderResult render(const XuParams& params, bool preview, int previewMaxEdge);

    // 只应用几何变换（用于裁剪预览等交互，不跑完整链路）
    QImage applyGeometry(const QImage& source, const XuParams& params) const; // 几何变换

    // 完整静态流水线：不经过引擎缓存，供批量处理调用
    static QImage renderPipeline(const QImage& source, const XuParams& params, bool preview);

    // 清空缓存
    void clearCache(); // 清缓存

private:
    QImage m_source; // 源图
    QImage m_cachePreview; // 预览缓存
    QImage m_cacheFull; // 全尺寸缓存
    QByteArray m_previewKey; // 预览缓存键
    QByteArray m_fullKey; // 全尺寸缓存键
    mutable QMutex m_mutex; // 线程安全锁
};

// 把参数表里的几何变换应用到图像
QImage xuApplyGeometry(const QImage& source, const XuParams& params); // 几何

// 把“基础调整 + 细节 + 颜色”等 Layer 2 操作应用到图像
QImage xuApplyAdjustments(const QImage& source, const XuParams& params); // 调整

// 应用内置特效
QImage xuApplyEffects(const QImage& source, const XuParams& params); // 特效

// 应用计算机视觉工具（灰度、均值、阈值、Sobel、函数变换）
QImage xuApplyCvTools(const QImage& source, const XuParams& params); // CV 工具

// 应用水印
QImage xuApplyWatermark(const QImage& source, const XuParams& params); // 水印

// 把当前显色管线的“逐像素部分”烘焙成 33³ .cube 3D LUT
// 说明：颗粒、光晕、眩光、暗角、锐化、水印等与坐标相关的效果不会被烘焙，
//       这与电影调色软件里 LUT 只承载色彩变换的惯例一致。
bool xuExportCubeLut(const XuParams& params, const QString& path, int size = 33, QString* error = nullptr);

#endif // XU_ENGINE_H                                                           // 结束包含保护

// ===================== 头文件原文：src/xu_io.h =====================
// -----------------------------------------------------------------------------
// xu_io.h —— 图像读写与导出
// 作者：徐某
// 说明：支持 Qt 自带格式（JPG/PNG/BMP/GIF/ICO 等），并额外支持：
//       1) RAW 文件的嵌入预览提取（ARW/NEF/CR2/DNG 等）；
//       2) 若编译时启用了 LibRaw，则做完整 RAW 解码；
//       3) 手写无压缩 TIFF 写出，弥补静态 Qt 缺少 TIFF 插件的问题。
// -----------------------------------------------------------------------------
#ifndef XU_IO_H // 防止重复包含
#define XU_IO_H // 包含标记

#include <QImage>  // 图像
#include <QString> // 字符串

// 支持的打开文件过滤器（用于文件对话框）
QString xuOpenFileFilter(); // 打开过滤器

// 支持的保存文件过滤器
QString xuSaveFileFilter(); // 保存过滤器

// 根据扩展名判断是否为 RAW
bool xuIsRawExtension(const QString& path); // 是否 RAW

// 读取图像：自动处理 RAW 嵌入预览与 EXIF 方向
QImage xuLoadImage(const QString& path, QString* error = nullptr); // 读取

// 保存图像：根据扩展名自动选择编码器；sixteenBit 为真时 TIFF 写 16 位
bool xuSaveImage(const QImage& image, const QString& path, int quality, QString* error = nullptr,
                 bool sixteenBit = false, bool keepMetadata = false);

// 写出无压缩 TIFF：bits 取 8 或 16
bool xuWriteTiff(const QImage& image, const QString& path, QString* error = nullptr, int bits = 8); // TIFF

// 把源文件的 EXIF 段复制进目标 JPEG（Orientation 归一为 1，避免二次旋转）
bool xuEmbedExif(const QString& targetPath, const QString& sourcePath, QString* error = nullptr); // EXIF

// 生成导出路径：按模板替换 %name% / %film% / %paper% / %date% / %index%
QString xuBuildExportPath(const QString& directory, const QString& sourcePath,
                          const QString& pattern, const QString& filmName,
                          const QString& paperName, int index, const QString& extension);

// 从 RAW 文件里提取最大嵌入 JPEG 预览（找不到返回空图）
QImage xuExtractEmbeddedPreview(const QString& path, QString* error = nullptr); // 嵌入预览

// 把图像缩略到指定尺寸（保持比例，用于胶片条）
QImage xuMakeThumbnail(const QImage& source, int size); // 缩略图

#endif // XU_IO_H                                                               // 结束包含保护

// ===================== 头文件原文：src/xu_exif.h =====================
// -----------------------------------------------------------------------------
// xu_exif.h —— 轻量 EXIF 信息读取
// 作者：徐某
// 说明：只解析最常用的拍摄参数，用于界面信息面板；不依赖任何第三方库。
// -----------------------------------------------------------------------------
#ifndef XU_EXIF_H // 防止重复包含
#define XU_EXIF_H // 包含标记

#include <QString> // 字符串

// 常用 EXIF 信息
struct XuExifInfo // EXIF 结构
{
    int orientation = 1; // 方向 1..8
    QString make; // 相机厂商
    QString model; // 相机型号
    QString lens; // 镜头
    QString dateTime; // 拍摄时间
    QString exposure; // 快门
    QString aperture; // 光圈
    QString iso; // 感光度
    QString focal; // 焦距
    QString software; // 软件

    // 是否没有任何信息
    bool isEmpty() const { return make.isEmpty() && model.isEmpty() && dateTime.isEmpty(); }

    // 生成一行摘要
    QString summary() const; // 摘要
};

// 读取 EXIF（只支持 JPEG；其它格式返回空结构）
XuExifInfo xuReadExif(const QString& path); // 读取

#endif // XU_EXIF_H                                                             // 结束包含保护

// ===================== 头文件原文：src/xu_settings.h =====================
// -----------------------------------------------------------------------------
// xu_settings.h —— 设置持久化
// 作者：徐某
// 说明：使用 QSettings（Windows 下写入注册表）保存主题、模糊、预览尺寸、
//       导出参数、最近文件、窗口状态等；所有键名集中在这里，避免散落各处。
// -----------------------------------------------------------------------------
#ifndef XU_SETTINGS_H // 防止重复包含
#define XU_SETTINGS_H // 包含标记

#include <QSettings>   // 设置
#include <QStringList> // 字符串列表

// 设置键名常量
namespace XuKeys // 键名集合
{
    constexpr const char* Theme = "ui/theme"; // 界面主题
    constexpr const char* BlurEnabled = "ui/blurEnabled"; // 玻璃模糊
    constexpr const char* GlassOpacity = "ui/glassOpacity"; // 面板不透明度
    constexpr const char* LeftWidth = "ui/leftWidth"; // 左栏宽度
    constexpr const char* RightWidth = "ui/rightWidth"; // 右栏宽度
    constexpr const char* FilmstripVisible = "ui/filmstripVisible"; // 胶片条
    constexpr const char* Language = "ui/language"; // 界面语言
    constexpr const char* WindowGeometry = "ui/geometry"; // 窗口位置
    constexpr const char* PreviewEdge = "render/previewEdge"; // 预览长边
    constexpr const char* Threads = "render/threads"; // 线程数
    constexpr const char* MaxUndo = "render/maxUndo"; // 撤销层数
    constexpr const char* ExportFormat = "export/format"; // 默认格式
    constexpr const char* ExportQuality = "export/quality"; // 默认质量
    constexpr const char* ExportDir = "export/dir"; // 默认目录
    constexpr const char* ExportPattern = "export/pattern"; // 文件名模板
    constexpr const char* RecentFiles = "files/recent"; // 最近文件
    constexpr const char* LastDir = "files/lastDir"; // 上次目录
    constexpr const char* AutoExposure = "render/autoExposure"; // 打开时自动曝光
    constexpr const char* ShowClipping = "ui/showClipping"; // 剪切提示
    constexpr const char* CheckerSize = "ui/checkerSize"; // 透明棋盘格大小
}

// 获取全局 QSettings 引用
QSettings& xuSettings(); // 设置对象

// 读取整数设置（带默认值）
int xuSettingInt(const char* key, int defaultValue); // 读整数
// 读取布尔设置
bool xuSettingBool(const char* key, bool defaultValue); // 读布尔
// 读取字符串设置
QString xuSettingString(const char* key, const QString& defaultValue); // 读字符串

// 写入设置
void xuSetSetting(const char* key, const QVariant& value); // 写设置

// 最近文件列表
QStringList xuRecentFiles(); // 读取最近
void xuAddRecentFile(const QString& path, int maxCount = 12); // 添加最近
void xuClearRecentFiles(); // 清空最近

#endif // XU_SETTINGS_H                                                         // 结束包含保护

// ===================== 头文件原文：src/xu_presets.h =====================
// -----------------------------------------------------------------------------
// xu_presets.h —— 预设管理
// 作者：徐某
// 说明：预设就是一份完整参数表。内置若干常用风格，用户也可以把当前参数
//       保存成自己的预设（JSON 文件，放在用户目录）。
// -----------------------------------------------------------------------------
#ifndef XU_PRESETS_H // 防止重复包含
#define XU_PRESETS_H // 包含标记

#include <QString>     // 字符串
#include <QStringList> // 列表
#include <QVector>     // 数组

// 单条预设
struct XuPreset // 预设
{
    QString name; // 名称
    XuParams params; // 参数
    bool builtin = false; // 是否内置
};

// 用户预设目录
QString xuPresetDirectory(); // 目录

// 内置预设列表
QVector<XuPreset> xuBuiltinPresets(); // 内置

// 全部预设（内置 + 用户，用户可覆盖同名内置）
QVector<XuPreset> xuAllPresets(); // 全部

// 名称列表（用于下拉框）
QStringList xuPresetNames(); // 名称

// 按名称取预设
XuParams xuPresetByName(const QString& name, bool* found); // 查找

// 保存用户预设
bool xuSavePreset(const QString& name, const XuParams& params, QString* error); // 保存

// 删除用户预设（内置不可删）
bool xuDeletePreset(const QString& name, QString* error); // 删除

// 导出预设到指定文件
bool xuExportPresetFile(const QString& name, const XuParams& params, const QString& path, QString* error);

// 从文件导入预设
bool xuImportPresetFile(const QString& path, QString& name, XuParams& params, QString* error);

#endif // XU_PRESETS_H                                                          // 结束包含保护

// ===================== 头文件原文：src/xu_glass.h =====================
// -----------------------------------------------------------------------------
// xu_glass.h —— 真实透明玻璃背景（Windows DWM 亚克力模糊）
// 作者：徐某
// 说明：窗口本身设置 WA_TranslucentBackground，再把 DWM 的亚克力/模糊效果
//       打开，就能真正“透到桌面”。Win11 优先使用系统云母/亚克力，Win10 回退。
// -----------------------------------------------------------------------------
#ifndef XU_GLASS_H // 防止重复包含
#define XU_GLASS_H // 包含标记

#include <QColor>  // 颜色
#include <QWidget> // 控件

// 玻璃效果工具
namespace XuGlass // 命名空间
{
    // 给窗口应用系统模糊/亚克力；enabled=false 时关闭
    void applyBlur(QWidget* window, const QColor& tint, bool enabled, bool dark); // 应用模糊

    // 应用 Win11 圆角（失败时无害）
    void applyRoundedCorners(QWidget * window); // 圆角

    // 设置标题栏深色模式
    void setDarkTitleBar(QWidget* window, bool dark); // 深色标题栏

    // 去掉系统边框阴影（无边框窗口用）
    void removeSystemBorder(QWidget * window); // 去边框

    // 绘制一层玻璃高光（供自定义面板调用）
    void paintGlass(QWidget* widget, const QColor& panel, const QColor& border, int radius); // 绘制玻璃
}

#endif // XU_GLASS_H                                                             // 结束包含保护

// ===================== 头文件原文：src/xu_theme.h =====================
// -----------------------------------------------------------------------------
// xu_theme.h —— 界面主题（多套玻璃/简约配色）
// 作者：徐某
// 说明：主题只描述颜色与透明度；真正的“透到桌面”的模糊由 xu_glass 调 DWM 实现。
// -----------------------------------------------------------------------------
#ifndef XU_THEME_H // 防止重复包含
#define XU_THEME_H // 包含标记

#include <QColor>  // 颜色
#include <QString> // 字符串
#include <vector>  // 数组

// 一套主题的全部颜色槽位
struct XuTheme // 主题结构
{
    int id = 0; // 序号
    QString nameZh; // 中文名
    QString nameEn; // 英文名
    bool dark = false; // 是否深色
    QColor text; // 主文字
    QColor subText; // 次要文字
    QColor titleText; // 标题文字
    QColor accent; // 强调色
    QColor accentSoft; // 强调色柔和版
    QColor panel; // 面板底色（含透明度）
    QColor panelBorder; // 面板描边
    QColor well; // 凹槽/输入区
    QColor wellBorder; // 凹槽描边（滑块轨道等）
    QColor input; // 输入框
    QColor inputBorder; // 输入框描边
    QColor dialog; // 对话框底色（半透明玻璃）
    QColor button; // 按钮
    QColor buttonHover; // 按钮悬停
    QColor buttonBorder; // 按钮描边
    QColor menu; // 菜单
    QColor status; // 状态栏
    QColor scroll; // 滚动条
    QColor blurTint; // 系统模糊层染色（含 alpha）
    int radius = 12; // 圆角半径
};

// 全部主题
const std::vector<XuTheme>& xuThemes(); // 主题列表

// 取指定序号的
const XuTheme& xuThemeAt(int index); // 取主题

// 生成 Qt 样式表：玻璃透明度由 glassOpacity（0..100）控制
QString xuBuildStyleSheet(const XuTheme& theme, int glassOpacity); // 样式表

// 把颜色变成 CSS rgba() 字符串
QString xuCssColor(const QColor& color); // CSS 颜色

#endif // XU_THEME_H                                                            // 结束包含保护

// ===================== 头文件原文：src/xu_widgets.h =====================
// -----------------------------------------------------------------------------
// xu_widgets.h —— 自定义控件：图像查看器、直方图、曲线编辑器、玻璃分组框、控件工厂
// 作者：徐某
// 说明：这些控件全部不依赖 .ui 文件，直接在代码里绘制，保证玻璃质感与高性能；
//       所有交互都通过 std::function 回调通知主窗口，避免信号槽元对象依赖。
// -----------------------------------------------------------------------------
#ifndef XU_WIDGETS_H // 防止重复包含
#define XU_WIDGETS_H // 包含标记

#include <QColor>         // 颜色
#include <QFrame>         // 框架
#include <QImage>         // 图像
#include <QLabel>         // 标签
#include <QListWidget>    // 列表
#include <QPointF>        // 浮点坐标
#include <QRectF>         // 浮点矩形
#include <QSlider>        // 滑块
#include <QSpinBox>       // 数值框
#include <QDoubleSpinBox> // 浮点数值框
#include <QStringList>    // 字符串列表
#include <QVector>        // 数组
#include <QWidget>        // 控件
#include <functional>     // 回调

class QVBoxLayout; // 前置声明
class QPushButton; // 前置声明

// -----------------------------------------------------------------------------
// 图像查看器：支持缩放、平移、前后对比、裁剪框、人脸框
// -----------------------------------------------------------------------------
class XuViewer : public QWidget // 查看器
{
public:
    explicit XuViewer(QWidget* parent = nullptr); // 构造

    void setImage(const QImage& image); // 设置渲染结果
    void setOriginal(const QImage& image); // 设置原图（对比用）
    void setSplitEnabled(bool enabled); // 前后对比开关
    void setSplitPosition(double position); // 对比分割位置 0..1
    void setFaces(const QVector<QRect>& faces); // 人脸框（图像坐标）
    void setCropOverlay(bool enabled, const QRectF& normalizedRect); // 裁剪框
    void setCropRatio(double ratio); // 裁剪比例（0 = 自由）
    void setCheckerboard(bool enabled); // 透明棋盘格
    void setMessage(const QString& text); // 空状态提示

    void fitToWindow(); // 适应窗口
    void setZoom(double zoom); // 设置缩放
    void zoomIn(); // 放大
    void zoomOut(); // 缩小
    void resetView(); // 重置视图
    double zoom() const { return m_zoom; } // 当前缩放
    bool isFit() const { return m_fit; } // 是否适应模式

    // 回调
    std::function<void(double)> onZoomChanged; // 缩放变化
    std::function<void(QPointF)> onImageClicked; // 图像坐标点击（0..1）
    std::function<void()> onDoubleClicked; // 双击
    std::function<void(const QRectF &)> onCropChanged; // 裁剪框变化（归一化）
    std::function<void()> onCropFinished; // 裁剪框拖动结束

protected:
    void paintEvent(QPaintEvent* event) override; // 绘制
    void mousePressEvent(QMouseEvent* event) override; // 按下
    void mouseMoveEvent(QMouseEvent* event) override; // 移动
    void mouseReleaseEvent(QMouseEvent* event) override; // 松开
    void mouseDoubleClickEvent(QMouseEvent* event) override; // 双击
    void wheelEvent(QWheelEvent* event) override; // 滚轮
    void resizeEvent(QResizeEvent* event) override; // 尺寸变化

private:
    QRectF imageTargetRect() const; // 目标绘制矩形
    QPointF widgetToImage(const QPointF& point) const; // 控件坐标转图像坐标
    // 裁剪框交互
    enum CropOp // 拖动类型
    {
        CropNone,
        CropMove,
        CropLeft,
        CropRight,
        CropTop,
        CropBottom,
        CropTopLeft,
        CropTopRight,
        CropBottomLeft,
        CropBottomRight,
        CropNew
    };

    QRectF cropWidgetRect() const; // 裁剪框的控件坐标
    CropOp cropHitTest(const QPointF& point) const; // 命中测试
    void applyCropDrag(const QPointF& unit); // 按拖动更新裁剪框
    CropOp m_cropOp = CropNone; // 当前拖动
    QRectF m_cropStart; // 拖动开始时
    QPointF m_cropAnchor; // 拖动起点
    QPointF m_cropOffset; // 移动偏移
    double m_cropRatio = 0.0; // 宽高比（0 = 自由）

    QImage m_image; // 渲染图
    QImage m_original; // 原图
    bool m_showOriginal = false; // 是否按住显示原图
    bool m_splitEnabled = false; // 是否分屏对比
    double m_split = 0.5; // 分割位置
    bool m_dragSplit = false; // 正在拖分割线
    QVector<QRect> m_faces; // 人脸框
    bool m_cropEnabled = false; // 裁剪框
    QRectF m_cropRect = QRectF(0.1, 0.1, 0.8, 0.8); // 裁剪范围
    bool m_checker = true; // 棋盘格
    QString m_message; // 空状态文字
    double m_zoom = 1.0; // 缩放
    bool m_fit = true; // 适应窗口
    QPointF m_offset; // 平移偏移
    bool m_panning = false; // 拖动中
    QPointF m_lastMouse; // 上次鼠标位置
};

// -----------------------------------------------------------------------------
// 直方图控件
// -----------------------------------------------------------------------------
class XuHistogramWidget : public QWidget // 直方图
{
public:
    explicit XuHistogramWidget(QWidget* parent = nullptr); // 构造
    void setData(const XuHistogramData& data); // 设置数据
    void setShowClipping(bool show); // 剪切提示
protected:
    void paintEvent(QPaintEvent* event) override; // 绘制
private:
    XuHistogramData m_data; // 数据
    bool m_showClipping = true; // 剪切提示
};

// -----------------------------------------------------------------------------
// 曲线编辑器：RGB / 红 / 绿 / 蓝 四条曲线
// -----------------------------------------------------------------------------
class XuCurveEditor : public QWidget // 曲线
{
public:
    explicit XuCurveEditor(QWidget* parent = nullptr); // 构造
    void setCurveSet(const XuCurveSet& curve); // 设置曲线
    XuCurveSet curveSet() const { return m_curve; } // 取曲线
    void setChannel(int channel); // 0 主 / 1 红 / 2 绿 / 3 蓝
    int channel() const { return m_channel; } // 当前通道
    std::function<void()> onCurveChanged; // 曲线改变回调
protected:
    void paintEvent(QPaintEvent* event) override; // 绘制
    void mousePressEvent(QMouseEvent* event) override; // 按下
    void mouseMoveEvent(QMouseEvent* event) override; // 移动
    void mouseReleaseEvent(QMouseEvent* event) override; // 松开
    void mouseDoubleClickEvent(QMouseEvent* event) override; // 双击删除
private:
    XuCurvePoints* activePoints(); // 当前通道点集
    QRectF plotRect() const; // 绘图区
    QPointF toWidget(const QPointF& unit) const; // 单位坐标转控件
    QPointF toUnit(const QPointF& widget) const; // 控件坐标转单位
    XuCurveSet m_curve; // 曲线数据
    int m_channel = 0; // 当前通道
    int m_dragIndex = -1; // 拖动点索引
};

// -----------------------------------------------------------------------------
// 玻璃分组框：带标题、可折叠
// -----------------------------------------------------------------------------
class XuSectionBox : public QFrame // 分组框
{
public:
    explicit XuSectionBox(const QString& title, QWidget* parent = nullptr); // 构造
    QVBoxLayout* contentLayout() const { return m_contentLayout; } // 内容布局
    void setCollapsed(bool collapsed); // 折叠
    bool isCollapsed() const { return m_collapsed; } // 是否折叠
    void setTitle(const QString& title); // 改标题
    // 主题色：由主窗口在切换主题时写入，保持与任务9一致的玻璃卡片观感
    void setColors(const QColor& panel, const QColor& border, const QColor& title); // 配色
    void setTitleColor(const QColor& title); // 标题颜色
protected:
    void paintEvent(QPaintEvent* event) override; // 绘制
    void mousePressEvent(QMouseEvent* event) override; // 点击标题
private:
    QLabel* m_titleLabel = nullptr; // 标题
    QWidget* m_content = nullptr; // 内容容器
    QVBoxLayout* m_contentLayout = nullptr; // 内容布局
    bool m_collapsed = false; // 折叠状态
    QColor m_panelColor = QColor(255, 255, 255, 40); // 卡片底色
    QColor m_borderColor = QColor(255, 255, 255, 110); // 卡片描边
    QColor m_titleColor = QColor(32, 44, 60); // 标题颜色
};

// -----------------------------------------------------------------------------
// 控件工厂：一行“标签 + 滑块 + 数值框”，返回组合控件
// -----------------------------------------------------------------------------
struct XuSliderRow // 滑块行
{
    QWidget* widget = nullptr; // 组合控件
    QSlider* slider = nullptr; // 滑块
    QDoubleSpinBox* spin = nullptr; // 数值框
    QLabel* value = nullptr; // 数值标签（可选）
};

// 创建滑块行：value 回调会同时被滑块和数值框触发
XuSliderRow xuMakeSliderRow(QWidget* parent, const QString& label, double minimum, double maximum,
                            double value, double step, int decimals,
                            const std::function<void(double)>& onChange); // 滑块行

// 创建下拉行
QWidget* xuMakeComboRow(QWidget* parent, const QString& label, const QStringList& items,
                        int current, const std::function<void(int)>& onChange); // 下拉行

// 创建开关行
QWidget* xuMakeSwitchRow(QWidget* parent, const QString& label, bool checked,
                         const std::function<void(bool)>& onChange); // 开关行

// 创建颜色行
QWidget* xuMakeColorRow(QWidget* parent, const QString& label, const QColor& color,
                        const std::function<void(const QColor &)>& onChange); // 颜色行

// 创建小按钮
QPushButton* xuMakeButton(QWidget* parent, const QString& text, bool accent,
                          const std::function<void()>& onClick); // 按钮

// 创建标题标签
QLabel* xuMakeTitle(QWidget* parent, const QString& text); // 标题

// 创建一个带标题和内容布局的滚动面板
QWidget* xuMakeScrollPanel(QWidget * parent, QVBoxLayout * *outLayout); // 滚动面板

// 胶片条：显示已打开图片缩略图
class XuFilmstrip : public QListWidget // 胶片条
{
public:
    explicit XuFilmstrip(QWidget* parent = nullptr); // 构造
    void setThumbnails(const QStringList& paths); // 重建缩略图
    void setCurrentIndexSafe(int index); // 设置当前项
    std::function<void(int)> onSelected; // 选择回调
protected:
    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override; // 选择变化
};

#endif // XU_WIDGETS_H                                                          // 结束包含保护

// ===================== 头文件原文：src/xu_dialogs.h =====================
// -----------------------------------------------------------------------------
// xu_dialogs.h —— 关于 / 设置 / 导出 / 水印 / 缩放 对话框
// 作者：徐某
// -----------------------------------------------------------------------------
#ifndef XU_DIALOGS_H // 防止重复包含
#define XU_DIALOGS_H // 包含标记

#include <QSize>   // 尺寸
#include <QString> // 字符串
#include <QWidget> // 控件

// 导出选项
struct XuExportOptions // 导出参数
{
    QString format = QStringLiteral("jpg"); // 格式
    int quality = 95; // 质量
    QString directory; // 目录
    QString pattern = QStringLiteral("%name%_%film%"); // 文件名模板
    bool resize = false; // 是否缩放
    int width = 0; // 宽
    int height = 0; // 高
    bool includeWatermark = true; // 是否包含水印
    bool sixteenBit = false; // TIFF 是否 16 位
    bool exportLut = false; // 是否同时导出 3D LUT
};

// 显示关于对话框（“徐某”署名唯一可见的地方）
void xuShowAboutDialog(QWidget * parent); // 关于

// 显示设置对话框：点击确定后写入 QSettings，返回是否修改
bool xuShowSettingsDialog(QWidget * parent); // 设置

// 显示导出对话框
bool xuShowExportDialog(QWidget* parent, const QSize& sourceSize, XuExportOptions& options); // 导出

// 显示水印对话框：直接修改传入参数，返回是否确定
bool xuShowWatermarkDialog(QWidget * parent, XuParams & params); // 水印

// 显示缩放对话框
bool xuShowResizeDialog(QWidget* parent, const QSize& sourceSize,
                        int& width, int& height, bool& keepAspect); // 缩放

#endif // XU_DIALOGS_H                                                          // 结束包含保护

// ===================== 头文件原文：src/xu_batch.h =====================
// -----------------------------------------------------------------------------
// xu_batch.h —— 批量处理
// 作者：徐某
// 说明：批量任务 = 一组文件 + 一套参数 + 输出设置；逐个文件走与单张完全相同的
//       渲染流水线，保证批处理结果和手工导出一致。
// -----------------------------------------------------------------------------
#ifndef XU_BATCH_H // 防止重复包含
#define XU_BATCH_H // 包含标记

#include <QString>     // 字符串
#include <QStringList> // 列表
#include <functional>  // 回调

// 批量任务
struct XuBatchJob // 任务结构
{
    QStringList files; // 输入文件
    XuParams params; // 参数
    QString outputDir; // 输出目录
    QString format = QStringLiteral("jpg"); // 输出格式
    int quality = 95; // JPEG 质量
    QString pattern = QStringLiteral("%name%_%film%"); // 文件名模板
    bool resize = false; // 是否缩放
    int width = 0; // 目标宽
    int height = 0; // 目标高
};

// 单个文件的进度
struct XuBatchProgress // 进度
{
    int index = 0; // 第几个
    int total = 0; // 总数
    QString file; // 当前文件
    QString output; // 输出路径
    bool ok = false; // 是否成功
    QString message; // 信息
};

// 批量执行器
class XuBatchRunner // 执行器
{
public:
    // 同步执行；progress 会在每个文件处理前后被调用
    static bool run(const XuBatchJob& job,
                    const std::function<void(const XuBatchProgress&)>& progress,
                    QString* error); // 执行
};

// 显示批处理对话框
void xuShowBatchDialog(QWidget* parent, const QStringList& initialFiles, const XuParams& params); // 对话框

#endif // XU_BATCH_H                                                            // 结束包含保护

// ===================== 头文件原文：src/xu_mainwindow.h =====================
// -----------------------------------------------------------------------------
// xu_mainwindow.h —— 主窗口
// 作者：徐某
// 说明：主窗口负责把所有模块粘合起来：导入、参数面板、实时预览、撤销重做、
//       导出、批处理、主题与设置。界面骨架来自 mainwindow.ui，具体控件在代码里构建。
// -----------------------------------------------------------------------------
#ifndef XU_MAINWINDOW_H // 防止重复包含
#define XU_MAINWINDOW_H // 包含标记

#include <QElapsedTimer>  // 计时
#include <QFutureWatcher> // 异步渲染
#include <QImage>         // 图像
#include <QMainWindow>    // 主窗口
#include <QStringList>    // 列表
#include <QTimer>         // 定时器
#include <QVector>        // 数组

QT_BEGIN_NAMESPACE // Qt 命名空间




namespace Ui
{
    class MainWindow;
} // 前置声明
QT_END_NAMESPACE // 结束

class XuViewer; // 前置
class XuHistogramWidget; // 前置
class XuCurveEditor; // 前置
class XuFilmstrip; // 前置
class XuSectionBox; // 前置
class QVBoxLayout; // 前置

// 主窗口类
class XuMainWindow : public QMainWindow // 主窗口
{
public:
    explicit XuMainWindow(QWidget* parent = nullptr); // 构造
    ~XuMainWindow() override; // 析构

    // 供 main() 打开命令行传入的文件
    void openExternal(const QString& path); // 打开外部文件

    // 供 main() 在截图前应用预设/切换页签
    void applyPresetExternal(const QString& name); // 外部应用预设
    void selectToolTab(int index); // 选择左侧页签

protected:
    bool eventFilter(QObject* watched, QEvent* event) override; // 事件过滤（标题栏拖动）
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override; // 无边框缩放
    void closeEvent(QCloseEvent* event) override; // 关闭
    void dragEnterEvent(QDragEnterEvent* event) override; // 拖入
    void dropEvent(QDropEvent* event) override; // 放下
    void changeEvent(QEvent* event) override; // 状态变化

private:
    // 构建
    void buildUi(); // 构建界面
    void buildTitleMenus(); // 标题栏菜单
    void buildPanels(); // 重建所有参数面板
    void buildImportPanel(QVBoxLayout* layout); // 导入页
    void buildQuickPanel(QVBoxLayout* layout); // 快速页
    void buildFilmPanel(QVBoxLayout* layout); // 胶片页
    void buildTonePanel(QVBoxLayout* layout); // 明暗页
    void buildColorPanel(QVBoxLayout* layout); // 颜色页
    void buildDetailPanel(QVBoxLayout* layout); // 细节页
    void buildEffectsPanel(QVBoxLayout* layout); // 特效页
    void buildGeometryPanel(QVBoxLayout* layout); // 几何页
    void buildCvPanel(QVBoxLayout* layout); // 视觉页
    void buildPresetPanel(QVBoxLayout* layout); // 预设页
    void buildRightPanel(); // 右侧面板

    // 文件
    void openFileDialog(); // 打开文件
    void openFolderDialog(); // 打开文件夹
    void openPath(const QString& path, bool addToList = true); // 打开指定文件
    void openIndex(int index); // 打开列表中的第几张
    void pasteFromClipboard(); // 从剪贴板粘贴
    void appendFiles(const QStringList& files); // 追加到列表
    void refreshFilmstrip(); // 刷新胶片条
    void updateInfo(); // 更新信息面板

    // 渲染
    void scheduleRender(bool immediate = false); // 安排一次渲染
    void startRenderNow(); // 立即开始渲染
    void startFullRender(); // 全尺寸渲染（导出/保存用）
    void displayResult(const XuRenderResult& result); // 显示结果
    void updateHistogram(const QImage& image); // 更新直方图

    // 参数与历史
    void recordUndo(); // 记录撤销点
    void pushUndo(const XuParams& before); // 压栈
    void undo(); // 撤销
    void redo(); // 重做
    void applyParams(const XuParams& params, bool remember = true); // 应用参数
    void markChanged(const char* reason = nullptr); // 参数变化后的统一入口
    void resetAll(); // 重置全部

    // 导出
    void quickExport(); // 导出对话框
    void saveImageDialog(bool saveAs); // 保存
    bool exportToFile(const QString& path, const QString& format, int quality,
                      bool includeWatermark, int resizeW, int resizeH, bool sixteenBit = false); // 实际导出
    void showBatchDialog(); // 批处理

    // 工具
    void applyTheme(); // 应用主题
    void applyPreviewSettings(); // 应用预览设置
    void detectFaces(); // 人脸定位
    void pickWhiteBalance(const QPointF& unit); // 白平衡吸管
    void autoWhiteBalance(); // 自动白平衡
    void autoExposure(); // 自动曝光
    void toggleCompare(); // 前后对比
    void applyPresetByName(const QString& name); // 应用预设
    void saveCurrentPreset(); // 保存预设
    void copySettings(); // 复制设置
    void pasteSettings(); // 粘贴设置
    void updateTitle(); // 更新标题
    void showMessage(const QString& message, bool error = false); // 状态提示

    // 成员
    Ui::MainWindow* ui = nullptr; // Designer 界面
    XuViewer* m_viewer = nullptr; // 查看器
    XuHistogramWidget* m_histogram = nullptr; // 直方图
    XuCurveEditor* m_curve = nullptr; // 曲线
    XuFilmstrip* m_filmstrip = nullptr; // 胶片条
    XuEngine m_engine; // 渲染引擎
    XuParams m_params; // 当前参数
    XuParams m_clipboardParams; // 设置剪贴板
    bool m_hasClipboard = false; // 剪贴板有效
    QVector<XuParams> m_undoStack; // 撤销栈
    QVector<XuParams> m_redoStack; // 重做栈
    XuParams m_historyAnchor; // 历史锚点（上次提交的状态）
    QElapsedTimer m_undoTimer; // 撤销合并计时
    QStringList m_files; // 文件列表
    int m_currentIndex = -1; // 当前序号
    QString m_currentPath; // 当前路径
    QImage m_originalPreview; // 原图预览
    XuExifInfo m_exif; // EXIF
    QVector<QRect> m_faces; // 人脸框
    bool m_wbPicking = false; // 白平衡取色中
    bool m_compare = false; // 前后对比
    double m_cropRatio = 0.0; // 裁剪宽高比（0 = 自由）
    int m_themeIndex = 0; // 主题序号
    int m_glassOpacity = 88; // 玻璃不透明度
    bool m_blurEnabled = true; // 模糊开关
    int m_previewEdge = 1600; // 预览长边
    int m_maxUndo = 80; // 撤销上限
    QTimer m_renderTimer; // 渲染防抖
    QFutureWatcher<XuRenderResult> m_renderWatcher; // 异步渲染监视
    bool m_rendering = false; // 正在渲染
    bool m_pendingRender = false; // 待渲染
    quint64 m_renderGeneration = 0; // 渲染代次
    quint64 m_activeGeneration = 0; // 正在渲染的代次
    bool m_loading = false; // 正在载入
};

#endif // XU_MAINWINDOW_H                                                        // 结束包含保护

// ===================== 实现原文：src/xu_common.cpp =====================
// -----------------------------------------------------------------------------
// xu_common.cpp —— 公共基础工具实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QDebug>       // 调试输出
#include <QDir>         // 目录操作
#include <QFile>        // 文件操作
#include <QMutex>       // 互斥锁
#include <QMutexLocker> // 自动锁
#include <QPainter>     // 绘图
#include <QPixmap>      // 位图
#include <QThread>      // 线程信息
#include <QDateTime>    // 时间戳

// 日志文件互斥锁：保证多线程写日志不会互相踩踏
static QMutex g_logMutex; // 全局日志锁

// 日志函数实现：控制台输出 + 追加写入用户目录下的日志文件
void xuLog(const QString& message) // 实现日志函数
{
    QMutexLocker locker(&g_logMutex); // 先加锁，保证线程安全
    qDebug().noquote() << message; // 输出到调试控制台
    const QString dir = QDir::homePath() + QStringLiteral("/XuVisionStudio/logs"); // 日志目录
    QDir().mkpath(dir); // 自动创建目录（已存在则忽略）
    QFile file(dir + QStringLiteral("/xu_vision.log")); // 日志文件
    if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) // 以追加方式打开
    {
        const QString line = QDateTime::currentDateTime().toString(Qt::ISODate) // 当前时间
            + QStringLiteral("  ") + message + QLatin1Char('\n'); // 拼成一行
        file.write(line.toUtf8()); // 写入 UTF-8 内容
        file.close(); // 关闭文件
    }
}

// 统一转 ARGB32：所有滤镜都假设像素是 0xAARRGGBB 布局
// 这里强制深拷贝：多个滤镜会并行写像素，浅拷贝会让多个线程同时触发 Qt 的写时复制
// （detach），从而产生数据竞争甚至崩溃，深拷贝是正确性的前提。
QImage xuToArgb32(const QImage& source) // 实现格式转换
{
    if (source.isNull()) // 空图
        return QImage(); // 直接返回
    return source.convertToFormat(QImage::Format_ARGB32).copy(); // 转换并深拷贝
}

// 生成棋盘格背景：透明图预览时用，让用户一眼看出哪里是透明
QPixmap xuCheckerboard(int width, int height, int tile, const QColor& a, const QColor& b)
{
    const int w = std::max(1, width); // 宽度至少 1
    const int h = std::max(1, height); // 高度至少 1
    const int t = std::max(4, tile); // 格子尺寸至少 4
    QPixmap pixmap(w, h); // 创建位图
    pixmap.fill(a); // 先铺底色 A
    QPainter painter(&pixmap); // 创建画笔
    painter.setPen(Qt::NoPen); // 不要边框
    painter.setBrush(b); // 使用颜色 B
    for (int y = 0; y < h; y += t) // 逐行扫描格子
    {
        const int offset = ((y / t) % 2 == 0) ? 0 : t; // 奇偶行错位
        for (int x = offset; x < w; x += t * 2) // 逐列画格子
            painter.drawRect(x, y, t, t); // 画一个小方块
    }
    painter.end(); // 结束绘制
    return pixmap; // 返回棋盘格
}

// 并行按行处理：大图处理时显著缩短等待时间
void xuParallelRows(int height, const std::function<void(int, int)>& fn, int bandsHint)
{
    if (height <= 0 || !fn) // 参数无效直接返回
        return; // 空任务
    const int threads = xuHardwareThreads(); // 获取硬件线程数
    int bands = bandsHint > 0 ? bandsHint : threads * 2; // 默认每条线程两段
    bands = xuClampInt(bands, 1, std::max(1, height)); // 段数不能超过行数
    if (bands == 1 || height < 64) // 图太小时并行反而更慢
    {
        fn(0, height); // 直接单线程跑完
        return; // 结束
    }
    QList<int> indices; // 段索引列表
    indices.reserve(bands); // 预分配
    for (int i = 0; i < bands; ++i) // 填充段索引
        indices.append(i); // 追加一个索引
    QtConcurrent::blockingMap(indices, [&](int index)
    {
        // 并行映射
        const int y0 = int(qint64(height) * index / bands); // 该段起始行
        const int y1 = int(qint64(height) * (index + 1) / bands); // 该段结束行（不含）
        fn(y0, y1); // 执行用户任务
    });
}

// 并行处理一维区间
void xuParallelFor(int count, const std::function<void(int, int)>& fn, int bandsHint)
{
    xuParallelRows(count, fn, bandsHint); // 与按行处理逻辑一致
}

// 查询硬件线程数：Qt6 用 idealThreadCount
int xuHardwareThreads() // 实现线程数查询
{
    const int n = QThread::idealThreadCount(); // 系统建议线程数
    return n > 0 ? n : 1; // 至少返回 1
}

// ===================== 实现原文：src/xu_params.cpp =====================
// -----------------------------------------------------------------------------
// xu_params.cpp —— 参数模型的序列化、曲线数学与默认值
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QJsonArray>    // JSON 数组
#include <QJsonDocument> // JSON 文档
#include <QJsonValue>    // JSON 值
#include <QByteArray>    // 字节数组
#include <algorithm>     // 排序等算法
#include <cmath>         // 数学函数

// 构造函数：只做需要额外初始化的部分，其余字段在头文件里已给出默认值
XuParams::XuParams() // 构造函数实现
{
    curve.reset(); // 初始化曲线为线性
}

// 恢复默认参数：直接重新构造一个默认对象再赋值，保证不会漏掉任何字段
void XuParams::reset() // 重置实现
{
    *this = XuParams(); // 使用默认构造结果覆盖自身
}

// ------------------------------ 曲线数学 ------------------------------------

// 规范化曲线点：保证至少两个点、x 在 0..1、按 x 升序，并去掉过近的重复点
void xuNormalizeCurve(XuCurvePoints& points) // 曲线规范化
{
    if (points.size() < 2) // 点太少
    {
        points = {{0.0, 0.0}, {1.0, 1.0}}; // 退回线性曲线
        return; // 结束
    }
    for (QPointF& p : points) // 遍历每个点
    {
        p.setX(std::clamp(p.x(), 0.0, 1.0)); // 钳制输入
        p.setY(std::clamp(p.y(), 0.0, 1.0)); // 钳制输出
    }
    std::sort(points.begin(), points.end(), [](const QPointF& a, const QPointF& b)
    {
        return a.x() < b.x(); // 按 x 升序排序
    });
    XuCurvePoints filtered; // 过滤后的列表
    for (const QPointF& p : points) // 遍历排序结果
    {
        if (filtered.isEmpty() || std::fabs(p.x() - filtered.last().x()) > 1e-4) // 避免 x 重复
            filtered.append(p); // 保留有效点
    }
    if (filtered.size() < 2) // 过滤后仍不足两点
        filtered = {{0.0, 0.0}, {1.0, 1.0}}; // 退回线性
    points = filtered; // 写回
}

// 单调三次插值（Fritsch-Carlson）：曲线平滑且不会出现“过冲”造成的假细节
static double xuMonotoneCurve(const XuCurvePoints& pts, double x) // 单调曲线求值
{
    const int n = pts.size(); // 点数
    if (n == 0) // 空曲线
        return x; // 恒等映射
    if (n == 1) // 只有一个点
        return pts[0].y(); // 返回该点输出
    if (x <= pts[0].x()) // 左端外
        return pts[0].y(); // 取第一个点
    if (x >= pts[n - 1].x()) // 右端外
        return pts[n - 1].y(); // 取最后一个点
    int i = 0; // 区间索引
    while (i < n - 2 && x > pts[i + 1].x()) // 找到 x 所在区间
        ++i; // 向右移动
    const double x0 = pts[i].x(); // 区间左端 x
    const double x1 = pts[i + 1].x(); // 区间右端 x
    const double y0 = pts[i].y(); // 区间左端 y
    const double y1 = pts[i + 1].y(); // 区间右端 y
    const double h = std::max(1e-6, x1 - x0); // 区间宽度（防零除）
    const double t = (x - x0) / h; // 归一化位置
    // 用相邻斜率估计切线；端点使用单侧差分
    const double d0 = (i > 0) ? (y0 - pts[i - 1].y()) / std::max(1e-6, x0 - pts[i - 1].x()) : (y1 - y0) / h;
    const double d1 = (i + 2 < n) ? (pts[i + 2].y() - y1) / std::max(1e-6, pts[i + 2].x() - x1) : (y1 - y0) / h;
    const double slope = (y1 - y0) / h; // 当前区间平均斜率
    // 限制切线，保证单调性，避免 S 形曲线过冲
    const double m0 = (d0 * slope <= 0.0) ? 0.0 : d0; // 左切线
    const double m1 = (d1 * slope <= 0.0) ? 0.0 : d1; // 右切线
    const double t2 = t * t; // t 的平方
    const double t3 = t2 * t; // t 的立方
    // 三次 Hermite 基函数插值
    const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0; // 端点 0 基函数
    const double h10 = t3 - 2.0 * t2 + t; // 切线 0 基函数
    const double h01 = -2.0 * t3 + 3.0 * t2; // 端点 1 基函数
    const double h11 = t3 - t2; // 切线 1 基函数
    const double value = h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1; // Hermite 求值
    return std::clamp(value, 0.0, 1.0); // 输出钳制到合法范围
}

// 单点采样：规范曲线后求值
double xuSampleCurve(const XuCurvePoints& points, double x) // 单点采样实现
{
    XuCurvePoints copy = points; // 复制一份避免修改调用者数据
    xuNormalizeCurve(copy); // 先规范化
    return xuMonotoneCurve(copy, std::clamp(x, 0.0, 1.0)); // 求值并返回
}

// 构建 256 项查找表：把所有曲线点一次性展开，后续逐像素只查表
void xuBuildCurveLut(const XuCurvePoints& points, int lut[256]) // LUT 构建实现
{
    XuCurvePoints copy = points; // 复制并规范化
    xuNormalizeCurve(copy); // 规范化
    for (int i = 0; i < 256; ++i) // 遍历 256 个输入级别
    {
        const double x = double(i) / 255.0; // 归一化输入
        const double y = xuMonotoneCurve(copy, x); // 曲线求值
        lut[i] = int(std::lround(std::clamp(y, 0.0, 1.0) * 255.0)); // 转 0..255 整数
    }
}

// ------------------------------ JSON 序列化 ----------------------------------

// 内部工具：把颜色写成 "#AARRGGBB" 字符串
static QString xuColorToString(const QColor& color) // 颜色转字符串
{
    return color.name(QColor::HexArgb); // Qt 自带 ARGB 十六进制
}

// 内部工具：从字符串读颜色，非法时返回 fallback
static QColor xuColorFromString(const QString& text, const QColor& fallback) // 字符串转颜色
{
    const QColor color(text); // 尝试解析
    return color.isValid() ? color : fallback; // 解析失败用默认色
}

// 内部工具：曲线点转 JSON 数组
static QJsonArray xuCurveToJson(const XuCurvePoints& points) // 曲线转 JSON
{
    QJsonArray array; // 结果数组
    for (const QPointF& p : points) // 遍历控制点
    {
        QJsonObject item; // 单个点对象
        item.insert(QStringLiteral("x"), p.x()); // 写入 x
        item.insert(QStringLiteral("y"), p.y()); // 写入 y
        array.append(item); // 加入数组
    }
    return array; // 返回
}

// 内部工具：从 JSON 数组读取曲线点
static XuCurvePoints xuCurveFromJson(const QJsonValue& value, const XuCurvePoints& fallback)
{
    if (!value.isArray()) // 不是数组
        return fallback; // 使用默认曲线
    XuCurvePoints result; // 结果
    const QJsonArray array = value.toArray(); // 转数组
    for (const QJsonValue& item : array) // 遍历每一项
    {
        if (!item.isObject()) // 非法项
            continue; // 跳过
        const QJsonObject object = item.toObject(); // 转对象
        const double x = object.value(QStringLiteral("x")).toDouble(); // 读取 x
        const double y = object.value(QStringLiteral("y")).toDouble(); // 读取 y
        result.append(QPointF(x, y)); // 追加点
    }
    if (result.size() < 2) // 点数不足
        return fallback; // 用默认曲线
    return result; // 返回读取结果
}

// 序列化：把所有字段写入 JSON 对象（键名保持稳定的英文，兼容旧预设）
QJsonObject XuParams::toJson() const // 序列化实现
{
    QJsonObject o; // 结果对象
    // 几何
    o.insert(QStringLiteral("quarterTurns"), quarterTurns); // 90 度旋转次数
    o.insert(QStringLiteral("straighten"), straighten); // 校正角度
    o.insert(QStringLiteral("flipH"), flipH); // 水平翻转
    o.insert(QStringLiteral("flipV"), flipV); // 垂直翻转
    o.insert(QStringLiteral("cropEnabled"), cropEnabled); // 裁剪开关
    o.insert(QStringLiteral("cropX"), cropX); // 裁剪左
    o.insert(QStringLiteral("cropY"), cropY); // 裁剪上
    o.insert(QStringLiteral("cropW"), cropW); // 裁剪宽
    o.insert(QStringLiteral("cropH"), cropH); // 裁剪高
    o.insert(QStringLiteral("resizeEnabled"), resizeEnabled); // 缩放开关
    o.insert(QStringLiteral("resizeWidth"), resizeWidth); // 目标宽
    o.insert(QStringLiteral("resizeHeight"), resizeHeight); // 目标高
    o.insert(QStringLiteral("resizeKeepAspect"), resizeKeepAspect); // 保持比例
    o.insert(QStringLiteral("colorSpace"), colorSpace); // 色彩空间
    // 白平衡
    o.insert(QStringLiteral("temperature"), temperature); // 色温
    o.insert(QStringLiteral("tint"), tint); // 色调
    o.insert(QStringLiteral("wbEnabled"), wbEnabled); // 白平衡开关
    o.insert(QStringLiteral("wbShiftR"), wbShiftR); // 红微调
    o.insert(QStringLiteral("wbShiftG"), wbShiftG); // 绿微调
    o.insert(QStringLiteral("wbShiftB"), wbShiftB); // 蓝微调
    // 明暗
    o.insert(QStringLiteral("exposure"), exposure); // 曝光
    o.insert(QStringLiteral("contrast"), contrast); // 对比度
    o.insert(QStringLiteral("highlights"), highlights); // 高光
    o.insert(QStringLiteral("shadows"), shadows); // 阴影
    o.insert(QStringLiteral("whites"), whites); // 白色
    o.insert(QStringLiteral("blacks"), blacks); // 黑色
    o.insert(QStringLiteral("brightness"), brightness); // 亮度
    o.insert(QStringLiteral("gamma"), gamma); // 伽马
    o.insert(QStringLiteral("blackPoint"), blackPoint); // 黑场
    o.insert(QStringLiteral("whitePoint"), whitePoint); // 白场
    // 曲线
    QJsonObject curveObject; // 曲线对象
    curveObject.insert(QStringLiteral("enabled"), curve.enabled); // 开关
    curveObject.insert(QStringLiteral("rgb"), xuCurveToJson(curve.rgb)); // 主曲线
    curveObject.insert(QStringLiteral("red"), xuCurveToJson(curve.red)); // 红曲线
    curveObject.insert(QStringLiteral("green"), xuCurveToJson(curve.green)); // 绿曲线
    curveObject.insert(QStringLiteral("blue"), xuCurveToJson(curve.blue)); // 蓝曲线
    o.insert(QStringLiteral("curve"), curveObject); // 写入
    // 颜色
    o.insert(QStringLiteral("saturation"), saturation); // 饱和度
    o.insert(QStringLiteral("vibrance"), vibrance); // 自然饱和度
    o.insert(QStringLiteral("hueShift"), hueShift); // 色相偏移
    QJsonArray shadowArray{colorBalanceShadow[0], colorBalanceShadow[1], colorBalanceShadow[2]};
    o.insert(QStringLiteral("colorBalanceShadow"), shadowArray); // 阴影平衡
    QJsonArray midArray{colorBalanceMid[0], colorBalanceMid[1], colorBalanceMid[2]};
    o.insert(QStringLiteral("colorBalanceMid"), midArray); // 中间调平衡
    QJsonArray highArray{colorBalanceHigh[0], colorBalanceHigh[1], colorBalanceHigh[2]};
    o.insert(QStringLiteral("colorBalanceHigh"), highArray); // 高光平衡
    o.insert(QStringLiteral("splitToneEnabled"), splitToneEnabled); // 分离色调开关
    o.insert(QStringLiteral("splitShadowHue"), splitShadowHue); // 阴影色相
    o.insert(QStringLiteral("splitShadowSat"), splitShadowSat); // 阴影饱和度
    o.insert(QStringLiteral("splitHighlightHue"), splitHighlightHue); // 高光色相
    o.insert(QStringLiteral("splitHighlightSat"), splitHighlightSat); // 高光饱和度
    o.insert(QStringLiteral("splitBalance"), splitBalance); // 分离平衡
    QJsonArray hslArray; // 八色区数组
    for (int i = 0; i < XU_HSL_BANDS; ++i) // 遍历色区
    {
        QJsonArray band{hsl[i].hue, hsl[i].saturation, hsl[i].luminance}; // 单个色区三值
        hslArray.append(band); // 加入
    }
    o.insert(QStringLiteral("hsl"), hslArray); // 写入
    // 细节
    o.insert(QStringLiteral("clarity"), clarity); // 清晰度
    o.insert(QStringLiteral("dehaze"), dehaze); // 去雾
    o.insert(QStringLiteral("texture"), texture); // 纹理
    o.insert(QStringLiteral("sharpenAmount"), sharpenAmount); // 锐化强度
    o.insert(QStringLiteral("sharpenRadius"), sharpenRadius); // 锐化半径
    o.insert(QStringLiteral("sharpenThreshold"), sharpenThreshold); // 锐化阈值
    o.insert(QStringLiteral("denoiseLuma"), denoiseLuma); // 亮度降噪
    o.insert(QStringLiteral("denoiseChroma"), denoiseChroma); // 色彩降噪
    // 胶片
    o.insert(QStringLiteral("filmStock"), filmStock); // 胶片
    o.insert(QStringLiteral("filmStrength"), filmStrength); // 胶片强度
    o.insert(QStringLiteral("filmExposure"), filmExposure); // 胶片曝光
    o.insert(QStringLiteral("autoExposure"), autoExposure); // 自动曝光
    o.insert(QStringLiteral("printStock"), printStock); // 相纸
    o.insert(QStringLiteral("printExposure"), printExposure); // 放大曝光
    o.insert(QStringLiteral("printY"), printY); // 黄滤镜
    o.insert(QStringLiteral("printM"), printM); // 洋红滤镜
    o.insert(QStringLiteral("preflash"), preflash); // 预闪
    o.insert(QStringLiteral("grainEnabled"), grainEnabled); // 颗粒开关
    o.insert(QStringLiteral("grainAmount"), grainAmount); // 颗粒强度
    o.insert(QStringLiteral("grainSize"), grainSize); // 颗粒大小
    o.insert(QStringLiteral("grainRoughness"), grainRoughness); // 颗粒粗糙度
    o.insert(QStringLiteral("grainColor"), grainColor); // 彩色颗粒
    o.insert(QStringLiteral("halationEnabled"), halationEnabled); // 光晕开关
    o.insert(QStringLiteral("halationAmount"), halationAmount); // 光晕强度
    o.insert(QStringLiteral("halationScale"), halationScale); // 光晕范围
    o.insert(QStringLiteral("halationProtect"), halationProtect); // 高光保护
    o.insert(QStringLiteral("glareEnabled"), glareEnabled); // 眩光开关
    o.insert(QStringLiteral("glareAmount"), glareAmount); // 眩光强度
    o.insert(QStringLiteral("glareThreshold"), glareThreshold); // 眩光阈值
    o.insert(QStringLiteral("diffusionEnabled"), diffusionEnabled); // 柔光开关
    o.insert(QStringLiteral("diffusionType"), diffusionType); // 柔光类型
    o.insert(QStringLiteral("diffusionStrength"), diffusionStrength); // 柔光强度
    o.insert(QStringLiteral("contrastMaskEnabled"), contrastMaskEnabled); // 对比遮罩
    o.insert(QStringLiteral("contrastMaskHighlights"), contrastMaskHighlights); // 高光扩展
    o.insert(QStringLiteral("contrastMaskShadows"), contrastMaskShadows); // 阴影压缩
    o.insert(QStringLiteral("sceneLatitudeEnabled"), sceneLatitudeEnabled); // 宽容度开关
    o.insert(QStringLiteral("sceneHighRoom"), sceneHighRoom); // 高光容纳
    o.insert(QStringLiteral("sceneShadowRoom"), sceneShadowRoom); // 阴影容纳
    o.insert(QStringLiteral("sceneRolloff"), sceneRolloff); // 过渡柔和度
    o.insert(QStringLiteral("lensBlur"), lensBlur); // 镜头柔化
    o.insert(QStringLiteral("edrEnabled"), edrEnabled); // 动态范围
    o.insert(QStringLiteral("vignetteEnabled"), vignetteEnabled); // 暗角开关
    o.insert(QStringLiteral("vignetteAmount"), vignetteAmount); // 暗角强度
    o.insert(QStringLiteral("vignetteMidpoint"), vignetteMidpoint); // 暗角中心
    o.insert(QStringLiteral("vignetteFeather"), vignetteFeather); // 暗角羽化
    // 特效
    o.insert(QStringLiteral("effectType"), effectType); // 特效类型
    o.insert(QStringLiteral("effectAmount"), effectAmount); // 特效强度
    o.insert(QStringLiteral("effectRadius"), effectRadius); // 特效半径
    o.insert(QStringLiteral("effectAngle"), effectAngle); // 动感角度
    o.insert(QStringLiteral("posterizeLevels"), posterizeLevels); // 分离级数
    o.insert(QStringLiteral("thresholdValue"), thresholdValue); // 二值阈值
    o.insert(QStringLiteral("thresholdAdaptive"), thresholdAdaptive); // 自适应阈值
    o.insert(QStringLiteral("sobelOverlay"), sobelOverlay); // 边缘叠加
    o.insert(QStringLiteral("pixelSize"), pixelSize); // 像素块
    o.insert(QStringLiteral("duotoneShadow"), xuColorToString(duotoneShadow)); // 双色调暗部
    o.insert(QStringLiteral("duotoneHighlight"), xuColorToString(duotoneHighlight)); // 双色调亮部
    o.insert(QStringLiteral("softGlowThreshold"), softGlowThreshold); // 柔光阈值
    // CV
    o.insert(QStringLiteral("cvEnabled"), cvEnabled); // CV 总开关
    o.insert(QStringLiteral("cvUseGray"), cvUseGray); // 灰度化开关
    o.insert(QStringLiteral("grayWeightR"), grayWeightR); // 灰度权重 R
    o.insert(QStringLiteral("grayWeightG"), grayWeightG); // 灰度权重 G
    o.insert(QStringLiteral("grayWeightB"), grayWeightB); // 灰度权重 B
    o.insert(QStringLiteral("meanRadius"), meanRadius); // 均值滤波半径
    o.insert(QStringLiteral("cvGamma"), cvGamma); // CV 伽马
    o.insert(QStringLiteral("cvToneFunction"), cvToneFunction); // 函数变换
    o.insert(QStringLiteral("cvToneParam"), cvToneParam); // 函数参数
    o.insert(QStringLiteral("faceDetectEnabled"), faceDetectEnabled); // 人脸检测
    o.insert(QStringLiteral("faceEnhance"), faceEnhance); // 人脸增强
    // 水印
    o.insert(QStringLiteral("wmEnabled"), wmEnabled); // 水印开关
    o.insert(QStringLiteral("wmText"), wmText); // 水印文字
    o.insert(QStringLiteral("wmFontFamily"), wmFontFamily); // 水印字体
    o.insert(QStringLiteral("wmSize"), wmSize); // 字号
    o.insert(QStringLiteral("wmColor"), xuColorToString(wmColor)); // 水印颜色
    o.insert(QStringLiteral("wmOpacity"), wmOpacity); // 不透明度
    o.insert(QStringLiteral("wmPosition"), wmPosition); // 位置
    o.insert(QStringLiteral("wmRotation"), wmRotation); // 旋转
    o.insert(QStringLiteral("wmMargin"), wmMargin); // 边距
    o.insert(QStringLiteral("wmTile"), wmTile); // 平铺
    o.insert(QStringLiteral("wmImagePath"), wmImagePath); // 图片水印
    o.insert(QStringLiteral("wmImageScale"), wmImageScale); // 图片比例
    // 导出
    o.insert(QStringLiteral("exportQuality"), exportQuality); // 质量
    o.insert(QStringLiteral("exportFormat"), exportFormat); // 格式
    o.insert(QStringLiteral("exportKeepMetadata"), exportKeepMetadata); // 元数据
    o.insert(QStringLiteral("exportFileNamePattern"), exportFileNamePattern); // 文件名模板
    return o; // 返回完整对象
}

// 反序列化：缺省字段保持当前值/默认值，兼容未来新增字段
void XuParams::fromJson(const QJsonObject& o) // 反序列化实现
{
    // 小工具：读取 double/int/bool/string，字段不存在时保持原值
    auto readDouble = [&](const char* key, double& target)
    {
        // 读 double
        const QJsonValue v = o.value(QLatin1String(key)); // 取值
        if (v.isDouble())
            target = v.toDouble(); // 类型正确才覆盖
    };
    auto readInt = [&](const char* key, int& target)
    {
        // 读整数
        const QJsonValue v = o.value(QLatin1String(key)); // 取值
        if (v.isDouble())
            target = v.toInt(); // 覆盖
    };
    auto readBool = [&](const char* key, bool& target)
    {
        // 读布尔
        const QJsonValue v = o.value(QLatin1String(key)); // 取值
        if (v.isBool())
            target = v.toBool(); // 覆盖
    };
    auto readString = [&](const char* key, QString& target)
    {
        // 读字符串
        const QJsonValue v = o.value(QLatin1String(key)); // 取值
        if (v.isString())
            target = v.toString(); // 覆盖
    };
    // 几何
    readInt("quarterTurns", quarterTurns); // 旋转次数
    readDouble("straighten", straighten); // 校正角
    readBool("flipH", flipH); // 水平翻转
    readBool("flipV", flipV); // 垂直翻转
    readBool("cropEnabled", cropEnabled); // 裁剪开关
    readDouble("cropX", cropX); // 裁剪左
    readDouble("cropY", cropY); // 裁剪上
    readDouble("cropW", cropW); // 裁剪宽
    readDouble("cropH", cropH); // 裁剪高
    readBool("resizeEnabled", resizeEnabled); // 缩放开关
    readInt("resizeWidth", resizeWidth); // 目标宽
    readInt("resizeHeight", resizeHeight); // 目标高
    readBool("resizeKeepAspect", resizeKeepAspect); // 保持比例
    readString("colorSpace", colorSpace); // 色彩空间
    // 白平衡
    readDouble("temperature", temperature); // 色温
    readDouble("tint", tint); // 色调
    readBool("wbEnabled", wbEnabled); // 白平衡开关
    readDouble("wbShiftR", wbShiftR); // 红微调
    readDouble("wbShiftG", wbShiftG); // 绿微调
    readDouble("wbShiftB", wbShiftB); // 蓝微调
    // 明暗
    readDouble("exposure", exposure); // 曝光
    readDouble("contrast", contrast); // 对比度
    readDouble("highlights", highlights); // 高光
    readDouble("shadows", shadows); // 阴影
    readDouble("whites", whites); // 白色
    readDouble("blacks", blacks); // 黑色
    readDouble("brightness", brightness); // 亮度
    readDouble("gamma", gamma); // 伽马
    readDouble("blackPoint", blackPoint); // 黑场
    readDouble("whitePoint", whitePoint); // 白场
    // 曲线
    const QJsonValue curveValue = o.value(QStringLiteral("curve")); // 取曲线对象
    if (curveValue.isObject()) // 是对象才读取
    {
        const QJsonObject c = curveValue.toObject(); // 转对象
        curve.enabled = c.value(QStringLiteral("enabled")).toBool(curve.enabled); // 显式读取
        curve.rgb = xuCurveFromJson(c.value(QStringLiteral("rgb")), curve.rgb); // 主曲线
        curve.red = xuCurveFromJson(c.value(QStringLiteral("red")), curve.red); // 红曲线
        curve.green = xuCurveFromJson(c.value(QStringLiteral("green")), curve.green); // 绿曲线
        curve.blue = xuCurveFromJson(c.value(QStringLiteral("blue")), curve.blue); // 蓝曲线
    }
    // 颜色
    readDouble("saturation", saturation); // 饱和度
    readDouble("vibrance", vibrance); // 自然饱和度
    readDouble("hueShift", hueShift); // 色相偏移
    auto readTriple = [&](const char* key, double target[3])
    {
        // 读三元素数组
        const QJsonValue v = o.value(QLatin1String(key)); // 取值
        if (!v.isArray())
            return; // 非数组跳过
        const QJsonArray a = v.toArray(); // 转数组
        for (int i = 0; i < 3 && i < a.size(); ++i) // 最多三个
            target[i] = a.at(i).toDouble(); // 逐项覆盖
    };
    readTriple("colorBalanceShadow", colorBalanceShadow); // 阴影平衡
    readTriple("colorBalanceMid", colorBalanceMid); // 中间调平衡
    readTriple("colorBalanceHigh", colorBalanceHigh); // 高光平衡
    readBool("splitToneEnabled", splitToneEnabled); // 分离色调开关
    readDouble("splitShadowHue", splitShadowHue); // 阴影色相
    readDouble("splitShadowSat", splitShadowSat); // 阴影饱和
    readDouble("splitHighlightHue", splitHighlightHue); // 高光色相
    readDouble("splitHighlightSat", splitHighlightSat); // 高光饱和
    readDouble("splitBalance", splitBalance); // 分离平衡
    const QJsonValue hslValue = o.value(QStringLiteral("hsl")); // 取八色区
    if (hslValue.isArray()) // 是数组才读
    {
        const QJsonArray hslArray = hslValue.toArray(); // 转数组
        for (int i = 0; i < XU_HSL_BANDS && i < hslArray.size(); ++i) // 逐色区
        {
            const QJsonArray band = hslArray.at(i).toArray(); // 单个色区
            if (band.size() >= 3) // 至少三个值
            {
                hsl[i].hue = band.at(0).toDouble(); // 色相
                hsl[i].saturation = band.at(1).toDouble(); // 饱和度
                hsl[i].luminance = band.at(2).toDouble(); // 明度
            }
        }
    }
    // 细节
    readDouble("clarity", clarity); // 清晰度
    readDouble("dehaze", dehaze); // 去雾
    readDouble("texture", texture); // 纹理
    readDouble("sharpenAmount", sharpenAmount); // 锐化强度
    readDouble("sharpenRadius", sharpenRadius); // 锐化半径
    readDouble("sharpenThreshold", sharpenThreshold); // 锐化阈值
    readDouble("denoiseLuma", denoiseLuma); // 亮度降噪
    readDouble("denoiseChroma", denoiseChroma); // 色彩降噪
    // 胶片
    readString("filmStock", filmStock); // 胶片
    readDouble("filmStrength", filmStrength); // 胶片强度
    readDouble("filmExposure", filmExposure); // 胶片曝光
    readBool("autoExposure", autoExposure); // 自动曝光
    readString("printStock", printStock); // 相纸
    readDouble("printExposure", printExposure); // 放大曝光
    readDouble("printY", printY); // 黄滤镜
    readDouble("printM", printM); // 洋红滤镜
    readDouble("preflash", preflash); // 预闪
    readBool("grainEnabled", grainEnabled); // 颗粒开关
    readDouble("grainAmount", grainAmount); // 颗粒强度
    readDouble("grainSize", grainSize); // 颗粒大小
    readDouble("grainRoughness", grainRoughness); // 颗粒粗糙度
    readDouble("grainColor", grainColor); // 彩色颗粒
    readBool("halationEnabled", halationEnabled); // 光晕开关
    readDouble("halationAmount", halationAmount); // 光晕强度
    readDouble("halationScale", halationScale); // 光晕范围
    readDouble("halationProtect", halationProtect); // 高光保护
    readBool("glareEnabled", glareEnabled); // 眩光开关
    readDouble("glareAmount", glareAmount); // 眩光强度
    readDouble("glareThreshold", glareThreshold); // 眩光阈值
    readBool("diffusionEnabled", diffusionEnabled); // 柔光开关
    readInt("diffusionType", diffusionType); // 柔光类型
    readDouble("diffusionStrength", diffusionStrength); // 柔光强度
    readBool("contrastMaskEnabled", contrastMaskEnabled); // 对比遮罩
    readDouble("contrastMaskHighlights", contrastMaskHighlights); // 高光扩展
    readDouble("contrastMaskShadows", contrastMaskShadows); // 阴影压缩
    readBool("sceneLatitudeEnabled", sceneLatitudeEnabled); // 宽容度开关
    readDouble("sceneHighRoom", sceneHighRoom); // 高光容纳
    readDouble("sceneShadowRoom", sceneShadowRoom); // 阴影容纳
    readDouble("sceneRolloff", sceneRolloff); // 过渡柔和度
    readDouble("lensBlur", lensBlur); // 镜头柔化
    readBool("edrEnabled", edrEnabled); // 动态范围
    readBool("vignetteEnabled", vignetteEnabled); // 暗角开关
    readDouble("vignetteAmount", vignetteAmount); // 暗角强度
    readDouble("vignetteMidpoint", vignetteMidpoint); // 暗角中心
    readDouble("vignetteFeather", vignetteFeather); // 暗角羽化
    // 特效
    readInt("effectType", effectType); // 特效类型
    readDouble("effectAmount", effectAmount); // 强度
    readDouble("effectRadius", effectRadius); // 半径
    readDouble("effectAngle", effectAngle); // 角度
    readInt("posterizeLevels", posterizeLevels); // 分离级数
    readInt("thresholdValue", thresholdValue); // 阈值
    readBool("thresholdAdaptive", thresholdAdaptive); // 自适应
    readBool("sobelOverlay", sobelOverlay); // 边缘叠加
    readDouble("pixelSize", pixelSize); // 像素块
    {
        const QJsonValue v = o.value(QStringLiteral("duotoneShadow")); // 读取暗部颜色
        if (v.isString())
            duotoneShadow = xuColorFromString(v.toString(), duotoneShadow);
        const QJsonValue v2 = o.value(QStringLiteral("duotoneHighlight")); // 读取亮部颜色
        if (v2.isString())
            duotoneHighlight = xuColorFromString(v2.toString(), duotoneHighlight);
    }
    readDouble("softGlowThreshold", softGlowThreshold); // 柔光阈值
    // CV
    readBool("cvEnabled", cvEnabled); // CV 总开关
    readBool("cvUseGray", cvUseGray); // 灰度化
    readInt("grayWeightR", grayWeightR); // 权重 R
    readInt("grayWeightG", grayWeightG); // 权重 G
    readInt("grayWeightB", grayWeightB); // 权重 B
    readInt("meanRadius", meanRadius); // 均值滤波
    readDouble("cvGamma", cvGamma); // 伽马
    readInt("cvToneFunction", cvToneFunction); // 函数类型
    readInt("cvToneParam", cvToneParam); // 函数参数
    readBool("faceDetectEnabled", faceDetectEnabled); // 人脸检测
    readBool("faceEnhance", faceEnhance); // 人脸增强
    // 水印
    readBool("wmEnabled", wmEnabled); // 水印开关
    readString("wmText", wmText); // 文字
    readString("wmFontFamily", wmFontFamily); // 字体
    readDouble("wmSize", wmSize); // 字号
    {
        const QJsonValue v = o.value(QStringLiteral("wmColor")); // 颜色
        if (v.isString())
            wmColor = xuColorFromString(v.toString(), wmColor);
    }
    readDouble("wmOpacity", wmOpacity); // 不透明度
    readInt("wmPosition", wmPosition); // 位置
    readDouble("wmRotation", wmRotation); // 旋转
    readDouble("wmMargin", wmMargin); // 边距
    readBool("wmTile", wmTile); // 平铺
    readString("wmImagePath", wmImagePath); // 图片
    readDouble("wmImageScale", wmImageScale); // 图片比例
    // 导出
    readInt("exportQuality", exportQuality); // 质量
    readString("exportFormat", exportFormat); // 格式
    readBool("exportKeepMetadata", exportKeepMetadata); // 元数据
    readString("exportFileNamePattern", exportFileNamePattern); // 文件名模板
}

// 比较：直接比较序列化结果，JSON 键顺序由 QJsonObject 内部排序保证稳定
bool XuParams::equals(const XuParams& other) const // 比较实现
{
    return toBytes() == other.toBytes(); // 统一转二进制比较
}

// 二进制序列化：JSON → UTF-8 → zlib 压缩，体积小、读取快
QByteArray XuParams::toBytes() const // 序列化
{
    const QByteArray json = QJsonDocument(toJson()).toJson(QJsonDocument::Compact); // 紧凑 JSON
    return qCompress(json, 6); // 压缩级别 6
}

// 二进制反序列化：解压后按 JSON 读取
void XuParams::fromBytes(const QByteArray& bytes) // 反序列化
{
    const QByteArray json = qUncompress(bytes); // 解压
    if (json.isEmpty()) // 解压失败
        return; // 保持当前值
    const QJsonDocument document = QJsonDocument::fromJson(json); // 解析
    if (document.isObject()) // 必须是对象
        fromJson(document.object()); // 应用
}

// ===================== 实现原文：src/xu_image.cpp =====================
// -----------------------------------------------------------------------------
// xu_image.cpp —— 手写图像算子库实现
// 作者：徐某
// 说明：本文件里的所有算法都是逐像素/逐窗口手写，没有调用 OpenCV 等第三方库；
//       多核并行由 xuParallelRows 提供，重循环内部尽量使用整数/浮点混合运算以兼顾速度与画质。
// -----------------------------------------------------------------------------

#include <QColor>       // 颜色
#include <QMutex>       // 互斥锁
#include <QMutexLocker> // 自动锁
#include <QPainter>     // 绘制
#include <QTransform>   // 几何变换
#include <cstring>      // memset 等
#include <random>       // 随机数
#include <vector>       // 动态数组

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
    const double r = (1 - fx) * (1 - fy) * qRed(p00) + fx * (1 - fy) * qRed(p10) + (1 - fx) * fy * qRed(p01) + fx * fy *
        qRed(p11); // 红通道插值
    const double g = (1 - fx) * (1 - fy) * qGreen(p00) + fx * (1 - fy) * qGreen(p10) + (1 - fx) * fy * qGreen(p01) + fx
        * fy * qGreen(p11); // 绿通道插值
    const double b = (1 - fx) * (1 - fy) * qBlue(p00) + fx * (1 - fy) * qBlue(p10) + (1 - fx) * fy * qBlue(p01) + fx *
        fy * qBlue(p11); // 蓝通道插值
    const double a = (1 - fx) * (1 - fy) * qAlpha(p00) + fx * (1 - fy) * qAlpha(p10) + (1 - fx) * fy * qAlpha(p01) + fx
        * fy * qAlpha(p11); // 透明度插值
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
                    if (distance > 180.0)
                        distance = 360.0 - distance; // 环形距离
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
        else if (space.compare(QStringLiteral("ProPhoto"), Qt::CaseInsensitive) == 0 || space.compare(
            QStringLiteral("ProPhoto RGB"), Qt::CaseInsensitive) == 0)
        {
            const double m[9] = {
                0.7976749, 0.1351917, 0.0313534,
                0.2880402, 0.7118741, 0.0000857,
                0.0000000, 0.0000000, 0.8252100
            }; // ProPhoto 矩阵
            std::memcpy(targetMatrix, m, sizeof(m)); // 复制
            gamma = 1.8; // ProPhoto 伽马
        }
        else if (space.compare(QStringLiteral("DisplayP3"), Qt::CaseInsensitive) == 0 || space.compare(
            QStringLiteral("P3"), Qt::CaseInsensitive) == 0)
        {
            const double m[9] = {
                0.4865709, 0.2656677, 0.1982173,
                0.2289746, 0.6917385, 0.0792869,
                0.0000000, 0.0451134, 1.0439444
            }; // P3 矩阵
            std::memcpy(targetMatrix, m, sizeof(m)); // 复制
            gamma = 2.2; // P3 使用 sRGB 曲线，近似 2.2
        }
        else if (space.compare(QStringLiteral("Rec2020"), Qt::CaseInsensitive) == 0 || space.compare(
            QStringLiteral("BT.2020"), Qt::CaseInsensitive) == 0)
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
            const double det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] *
                m[7] - m[4] * m[6]); // 行列式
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

// ===================== 实现原文：src/xu_film.cpp =====================
// -----------------------------------------------------------------------------
// xu_film.cpp —— 胶片/相纸资料库与外观渲染
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QColor>  // 颜色
#include <cmath>   // 数学
#include <cstring> // 内存复制

// 内部工具：构造一条胶片资料，减少重复代码
static XuFilmProfile makeFilm(const QString& id, const QString& zh, const QString& en, const QString& group,
                              double contrast, double saturation, double warmth, double lift,
                              double shoulder, double toe, double grain, double halation,
                              bool mono, double rBias, double gBias, double bBias) // 构造胶片
{
    XuFilmProfile p; // 结果
    p.id = id; // id
    p.nameZh = zh; // 中文名
    p.nameEn = en; // 英文名
    p.group = group; // 分组
    p.contrast = contrast; // 对比
    p.saturation = saturation; // 饱和
    p.warmth = warmth; // 暖调
    p.lift = lift; // 暗部抬升
    p.shoulder = shoulder; // 肩部
    p.toe = toe; // 趾部
    p.grainHint = grain; // 颗粒
    p.halationHint = halation; // 光晕
    p.monochrome = mono; // 黑白
    p.redBias = rBias; // 红偏置
    p.greenBias = gBias; // 绿偏置
    p.blueBias = bBias; // 蓝偏置
    return p; // 返回
}

// 内部工具：设置色彩矩阵（单位矩阵 + 交叉项）
static void setMatrix(XuFilmProfile& p, double rr, double rg, double rb,
                      double gr, double gg, double gb, double br, double bg, double bb) // 设置矩阵
{
    p.matrix[0] = rr;
    p.matrix[1] = rg;
    p.matrix[2] = rb; // 第一行
    p.matrix[3] = gr;
    p.matrix[4] = gg;
    p.matrix[5] = gb; // 第二行
    p.matrix[6] = br;
    p.matrix[7] = bg;
    p.matrix[8] = bb; // 第三行
}

// 内部工具：设置染色
static void setTints(XuFilmProfile& p, double sr, double sg, double sb,
                     double hr, double hg, double hb) // 设置染色
{
    p.shadowTint[0] = sr;
    p.shadowTint[1] = sg;
    p.shadowTint[2] = sb; // 暗部
    p.highlightTint[0] = hr;
    p.highlightTint[1] = hg;
    p.highlightTint[2] = hb; // 高光
}

// 全部胶片资料：延迟初始化，只创建一次
const std::vector<XuFilmProfile>& xuFilmProfiles() // 胶片列表
{
    static std::vector<XuFilmProfile> list; // 静态列表
    if (!list.empty()) // 已初始化
        return list; // 直接返回
    // 中性（关闭胶片模拟）
    XuFilmProfile none = makeFilm(QStringLiteral("none"), QStringLiteral("无（数字直出）"),
                                  QStringLiteral("None (Digital)"), QStringLiteral("none"),
                                  0.35, 1.0, 0.0, 0.0, 0.1, 0.0, 0.0, 0.0, false, 0, 0, 0);
    list.push_back(none); // 加入
    // 柯达 Portra 400：肤色柔和、暖调、宽容度高
    XuFilmProfile portra = makeFilm(QStringLiteral("kodak_portra_400"), QStringLiteral("柯达 Portra 400"),
                                    QStringLiteral("Kodak Portra 400"), QStringLiteral("negative"),
                                    0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, false, 0.0, 0.0, 0.0);
    setMatrix(portra, 1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97); // 轻微暖矩阵
    setTints(portra, 0.012, 0.006, 0.020, 0.020, 0.014, -0.004); // 青暗部/暖高光
    list.push_back(portra); // 加入
    // 柯达 Ektar 100：高饱和、细颗粒、冷艳
    XuFilmProfile ektar = makeFilm(QStringLiteral("kodak_ektar_100"), QStringLiteral("柯达 Ektar 100"),
                                   QStringLiteral("Kodak Ektar 100"), QStringLiteral("negative"),
                                   0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, false, 0, 0, 0);
    setMatrix(ektar, 1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05); // 高饱和矩阵
    setTints(ektar, -0.004, 0.0, 0.010, 0.006, 0.010, -0.004); // 冷暗部
    list.push_back(ektar); // 加入
    // 柯达 Gold 200：金色暖调、颗粒明显
    XuFilmProfile gold = makeFilm(QStringLiteral("kodak_gold_200"), QStringLiteral("柯达 Gold 200"),
                                  QStringLiteral("Kodak Gold 200"), QStringLiteral("negative"),
                                  0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, false, 0, 0, 0);
    setTints(gold, 0.018, 0.010, -0.006, 0.030, 0.018, -0.012); // 金暖
    list.push_back(gold); // 加入
    // 柯达 UltraMax 400：日用万能卷
    XuFilmProfile ultra = makeFilm(QStringLiteral("kodak_ultramax_400"), QStringLiteral("柯达 UltraMax 400"),
                                   QStringLiteral("Kodak UltraMax 400"), QStringLiteral("negative"),
                                   0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, false, 0, 0, 0);
    setTints(ultra, 0.012, 0.008, 0.0, 0.022, 0.014, -0.008); // 暖调
    list.push_back(ultra); // 加入
    // 富士 Superia 400：绿调、冷色阴影
    XuFilmProfile superia = makeFilm(QStringLiteral("fujifilm_superia_400"), QStringLiteral("富士 Superia 400"),
                                     QStringLiteral("Fujifilm Superia 400"), QStringLiteral("negative"),
                                     0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, false, 0, 0, 0);
    setMatrix(superia, 0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0); // 绿调矩阵
    setTints(superia, -0.010, 0.012, 0.016, 0.004, 0.010, -0.010); // 青绿
    list.push_back(superia); // 加入
    // 富士 Velvia 50：风光反转片，极高饱和
    XuFilmProfile velvia = makeFilm(QStringLiteral("fujifilm_velvia_50"), QStringLiteral("富士 Velvia 50"),
                                    QStringLiteral("Fujifilm Velvia 50"), QStringLiteral("positive"),
                                    0.72, 1.30, -0.06, 0.0, 0.22, 0.42, 8.0, 10.0, false, 0, 0, 0);
    setMatrix(velvia, 1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10); // 强饱和矩阵
    setTints(velvia, -0.006, 0.0, 0.012, 0.010, 0.006, -0.006); // 冷暗部
    list.push_back(velvia); // 加入
    // 富士 Provia 100F：中性反转片
    XuFilmProfile provia = makeFilm(QStringLiteral("fujifilm_provia_100f"), QStringLiteral("富士 Provia 100F"),
                                    QStringLiteral("Fujifilm Provia 100F"), QStringLiteral("positive"),
                                    0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, false, 0, 0, 0);
    list.push_back(provia); // 加入
    // 柯达 Portra 800：高感、暖、宽容度极大
    XuFilmProfile portra800 = makeFilm(QStringLiteral("kodak_portra_800"), QStringLiteral("柯达 Portra 800"),
                                       QStringLiteral("Kodak Portra 800"), QStringLiteral("negative"),
                                       0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, false, 0, 0, 0);
    setTints(portra800, 0.014, 0.008, 0.020, 0.024, 0.016, -0.008); // 暖
    list.push_back(portra800); // 加入
    // Cinestill 800T：钨丝灯平衡、强烈红色光晕
    XuFilmProfile cinestill = makeFilm(QStringLiteral("cinestill_800t"), QStringLiteral("Cinestill 800T"),
                                       QStringLiteral("Cinestill 800T"), QStringLiteral("negative"),
                                       0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, false, 0, 0, 0);
    setMatrix(cinestill, 1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08); // 冷蓝
    setTints(cinestill, -0.012, 0.0, 0.030, 0.030, 0.010, -0.010); // 蓝青
    list.push_back(cinestill); // 加入
    // 柯达 Tri-X 400：经典黑白
    XuFilmProfile trix = makeFilm(QStringLiteral("kodak_trix_400"), QStringLiteral("柯达 Tri-X 400"),
                                  QStringLiteral("Kodak Tri-X 400"), QStringLiteral("bw"),
                                  0.68, 0.0, 0.0, 0.020, 0.35, 0.40, 38.0, 0.0, true, 0, 0, 0);
    list.push_back(trix); // 加入
    // 伊尔福 HP5 Plus 400：粗颗粒黑白
    XuFilmProfile hp5 = makeFilm(QStringLiteral("ilford_hp5_400"), QStringLiteral("伊尔福 HP5 Plus 400"),
                                 QStringLiteral("Ilford HP5 Plus 400"), QStringLiteral("bw"),
                                 0.60, 0.0, 0.0, 0.030, 0.42, 0.34, 44.0, 0.0, true, 0, 0, 0);
    list.push_back(hp5); // 加入
    // 富士 Acros 100：细腻黑白
    XuFilmProfile acros = makeFilm(QStringLiteral("fujifilm_acros_100"), QStringLiteral("富士 Acros 100 II"),
                                   QStringLiteral("Fujifilm Acros 100 II"), QStringLiteral("bw"),
                                   0.55, 0.0, 0.0, 0.010, 0.30, 0.36, 12.0, 0.0, true, 0, 0, 0);
    list.push_back(acros); // 加入
    // 柯达 Kodachrome 64：复古暖调、红黄突出
    XuFilmProfile kchrome = makeFilm(QStringLiteral("kodak_kodachrome_64"), QStringLiteral("柯达 Kodachrome 64"),
                                     QStringLiteral("Kodak Kodachrome 64"), QStringLiteral("positive"),
                                     0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, false, 0, 0, 0);
    setTints(kchrome, 0.010, 0.0, -0.008, 0.020, 0.012, -0.014); // 暖红
    list.push_back(kchrome); // 加入
    // 爱克发 Vista 200：欧洲暖调
    XuFilmProfile vista = makeFilm(QStringLiteral("agfa_vista_200"), QStringLiteral("爱克发 Vista 200"),
                                   QStringLiteral("Agfa Vista 200"), QStringLiteral("negative"),
                                   0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, false, 0, 0, 0);
    setTints(vista, 0.016, 0.004, -0.004, 0.024, 0.010, -0.012); // 暖
    list.push_back(vista); // 加入
    // 乐魔 Color 800：夸张色偏
    XuFilmProfile lomo = makeFilm(QStringLiteral("lomography_color_800"), QStringLiteral("乐魔 Color 800"),
                                  QStringLiteral("Lomography Color 800"), QStringLiteral("negative"),
                                  0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, false, 0, 0, 0);
    setMatrix(lomo, 1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12); // 夸张
    setTints(lomo, 0.020, -0.004, 0.018, 0.020, 0.016, -0.006); // 洋红
    list.push_back(lomo); // 加入
    return list; // 返回列表
}

// 全部相纸资料
const std::vector<XuPrintProfile>& xuPrintProfiles() // 相纸列表
{
    static std::vector<XuPrintProfile> list; // 静态列表
    if (!list.empty()) // 已初始化
        return list; // 返回
    auto makePrint = [](const QString& id, const QString& zh, const QString& en, const QString& group,
                        double contrast, double white, double black, double warmth,
                        double saturation, double gamma, bool mono)
    {
        // 构造相纸
        XuPrintProfile p; // 结果
        p.id = id;
        p.nameZh = zh;
        p.nameEn = en;
        p.group = group; // 基础字段
        p.contrast = contrast;
        p.paperWhite = white;
        p.blackDensity = black; // 影调
        p.warmth = warmth;
        p.saturation = saturation;
        p.gamma = gamma; // 色彩
        p.monochrome = mono; // 黑白
        return p; // 返回
    };
    list.push_back(makePrint(QStringLiteral("none"), QStringLiteral("无（直接扫描）"),
                             QStringLiteral("None (Direct Scan)"), QStringLiteral("none"),
                             0.40, 1.0, 0.0, 0.0, 1.0, 1.0, false)); // 无相纸
    list.push_back(makePrint(QStringLiteral("kodak_portra_endura"), QStringLiteral("柯达 Portra Endura"),
                             QStringLiteral("Kodak Portra Endura"), QStringLiteral("still"),
                             0.45, 0.975, 0.035, 0.10, 1.02, 1.0, false)); // 人像相纸
    list.push_back(makePrint(QStringLiteral("kodak_supra_endura"), QStringLiteral("柯达 Supra Endura"),
                             QStringLiteral("Kodak Supra Endura"), QStringLiteral("still"),
                             0.50, 0.965, 0.045, 0.04, 1.06, 1.02, false)); // 高饱和相纸
    list.push_back(makePrint(QStringLiteral("fujifilm_crystal_archive"), QStringLiteral("富士 Crystal Archive"),
                             QStringLiteral("Fujifilm Crystal Archive"), QStringLiteral("still"),
                             0.48, 0.985, 0.030, -0.06, 1.04, 1.0, false)); // 富士相纸
    list.push_back(makePrint(QStringLiteral("kodak_ektacolor_edge"), QStringLiteral("柯达 Ektacolor Edge"),
                             QStringLiteral("Kodak Ektacolor Edge"), QStringLiteral("cine"),
                             0.55, 0.955, 0.055, 0.02, 1.08, 1.05, false)); // 电影相纸
    list.push_back(makePrint(QStringLiteral("cinestill_c41"), QStringLiteral("Cinestill C-41"),
                             QStringLiteral("Cinestill C-41"), QStringLiteral("cine"),
                             0.52, 0.950, 0.060, -0.02, 1.05, 1.03, false)); // C41
    list.push_back(makePrint(QStringLiteral("ilford_multigrade_rc"), QStringLiteral("伊尔福 Multigrade RC"),
                             QStringLiteral("Ilford Multigrade RC"), QStringLiteral("bw"),
                             0.62, 0.970, 0.040, 0.0, 0.0, 1.0, true)); // 黑白相纸
    list.push_back(makePrint(QStringLiteral("kodak_polycontrast"), QStringLiteral("柯达 Polycontrast"),
                             QStringLiteral("Kodak Polycontrast"), QStringLiteral("bw"),
                             0.58, 0.965, 0.045, 0.0, 0.0, 1.0, true)); // 黑白相纸
    return list; // 返回
}

// 查找胶片
const XuFilmProfile* xuFindFilm(const QString& id) // 查找
{
    const std::vector<XuFilmProfile>& list = xuFilmProfiles(); // 列表
    for (const XuFilmProfile& p : list) // 遍历
    {
        if (p.id == id) // 匹配
            return &p; // 返回指针
    }
    return nullptr; // 未找到
}

// 查找相纸
const XuPrintProfile* xuFindPrint(const QString& id) // 查找
{
    const std::vector<XuPrintProfile>& list = xuPrintProfiles(); // 列表
    for (const XuPrintProfile& p : list) // 遍历
    {
        if (p.id == id) // 匹配
            return &p; // 返回
    }
    return nullptr; // 未找到
}

// 自动测光
double xuFilmAutoExposureEv(const QImage& source, const XuFilmProfile* film) // 自动测光
{
    const double ev = XuImageOps::estimateAutoExposureEv(source); // 数字测光
    if (!film) // 没有胶片
        return ev * 0.8; // 轻微调整
    // 反转片宽容度低，自动曝光更保守；负片宽容度高，允许更大调整
    if (film->group == QStringLiteral("positive")) // 反转片
        return ev * 0.7; // 保守
    if (film->group == QStringLiteral("bw")) // 黑白
        return ev * 0.9; // 适中
    return ev * 1.0; // 负片正常
}

// 胶片外观渲染
QImage xuApplyFilm(const QImage& source, const XuParams& params) // 渲染
{
    QImage image = xuToArgb32(source); // 统一格式
    if (image.isNull()) // 空图
        return image; // 返回
    const XuFilmProfile* film = xuFindFilm(params.filmStock); // 胶片
    const XuPrintProfile* paper = xuFindPrint(params.printStock); // 相纸
    if ((!film && !paper) || params.filmStrength <= 0.0) // 没有任何胶片
        return image; // 返回原图
    if (film && film->id == QStringLiteral("none") && paper && paper->id == QStringLiteral("none") &&
        std::fabs(params.filmExposure) < 1e-6 && std::fabs(params.printExposure) < 1e-6) // 全部中性
        return image; // 直接返回
    double autoEv = 0.0; // 自动曝光
    if (params.autoExposure) // 需要自动测光
        autoEv = xuFilmAutoExposureEv(image, film); // 计算
    const double exposureGain = std::pow(2.0, params.filmExposure + params.printExposure + autoEv); // 总曝光
    const double strength = xuClamp(params.filmStrength, 0.0, 1.0); // 混合强度
    const double preflashLift = xuClamp(params.preflash / 100.0, 0.0, 1.0) * 0.10; // 预闪：线性底灰抬升
    // 放大机黄/洋红滤镜：黄滤镜压蓝、洋红滤镜压绿，负值反向
    const double yShift = xuClamp(params.printY / 100.0, -1.0, 1.0); // 黄滤镜
    const double mShift = xuClamp(params.printM / 100.0, -1.0, 1.0); // 洋红滤镜
    const double filterGainB = xuClamp(1.0 - yShift * 0.18, 0.45, 1.8); // 蓝通道增益
    const double filterGainG = xuClamp(1.0 - mShift * 0.18, 0.45, 1.8); // 绿通道增益
    const bool edr = params.edrEnabled; // 扩展动态范围
    // 预计算 sRGB→线性 查找表
    double decode[256]; // 解码表
    for (int i = 0; i < 256; ++i) // 构建
        decode[i] = xuSrgbToLinear(i / 255.0); // sRGB 解码
    // 组合“胶片特性曲线 + 相纸映射”为一张 1025 项查找表
    const int LUT_N = 1024; // 表长
    std::vector<double> toneLut(LUT_N + 1); // 表
    const double contrast = film ? film->contrast : 0.4; // 对比
    const double toe = film ? film->toe : 0.15; // 趾部
    const double shoulder = film ? film->shoulder : 0.3; // 肩部
    const double lift = film ? film->lift : 0.0; // 抬升
    const double paperContrast = paper ? paper->contrast : 0.4; // 相纸对比
    const double paperWhite = paper ? paper->paperWhite : 1.0; // 纸白
    const double blackDensity = paper ? paper->blackDensity : 0.0; // 黑密度
    const double paperGamma = paper ? paper->gamma : 1.0; // 相纸伽马
    for (int i = 0; i <= LUT_N; ++i) // 构建查找表
    {
        double x = double(i) / LUT_N; // 输入
        // 胶片肩部/趾部：用两个 smoothstep 塑造 S 形
        double s = xuSmoothStep(0.0, 1.0, x); // 基础 S 曲线
        double y = xuLerp(x, s, contrast * 0.75); // 按对比混合
        y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)); // 压暗深阴影
        y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y); // 压缩高光
        y = y * (1.0 - lift) + lift * (1.0 - std::exp(-x * 6.0)); // 抬升暗部
        // 相纸映射：黑密度到纸白，再套相纸对比与伽马
        double printV = blackDensity + y * (paperWhite - blackDensity); // 映射
        printV = xuClamp(printV, 0.0, 1.0); // 钳制
        printV = std::pow(printV, 1.0 / std::max(0.2, paperGamma)); // 相纸伽马
        printV = xuLerp(printV, xuSmoothStep(0.0, 1.0, printV), paperContrast * 0.5); // 相纸对比
        toneLut[i] = xuClamp(printV, 0.0, 1.0); // 写入表
    }
    // 预计算线性→sRGB 编码表（4097 项，足够精度）
    const int ENC_N = 4096; // 编码表长
    std::vector<int> encode(ENC_N + 1); // 表
    for (int i = 0; i <= ENC_N; ++i) // 构建
        encode[i] = xuUnitToByte(xuLinearToSrgb(double(i) / ENC_N)); // 编码
    // 胶片色彩矩阵
    double m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 默认单位矩阵
    if (film) // 有胶片
    {
        for (int i = 0; i < 9; ++i) // 复制矩阵
            m[i] = film->matrix[i]; // 逐项
    }
    const double saturation = film ? film->saturation : 1.0; // 饱和
    const double warmth = (film ? film->warmth : 0.0) + (paper ? paper->warmth : 0.0); // 暖调
    const double paperSat = paper ? paper->saturation : 1.0; // 相纸饱和
    const double totalSat = saturation * paperSat; // 总饱和
    const bool mono = (film && film->monochrome) || (paper && paper->monochrome); // 黑白
    const int w = image.width(); // 宽
    const int h = image.height(); // 高
    xuParallelRows(h, [&](int y0, int y1)
    {
        // 并行
        for (int y = y0; y < y1; ++y) // 每行
        {
            QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
            for (int x = 0; x < w; ++x) // 每像素
            {
                const QRgb p = line[x]; // 原像素
                const double origR = qRed(p) / 255.0; // 原始红
                const double origG = qGreen(p) / 255.0; // 原始绿
                const double origB = qBlue(p) / 255.0; // 原始蓝
                double r = decode[qRed(p)] * exposureGain + preflashLift; // 线性红 + 曝光 + 预闪
                double g = decode[qGreen(p)] * exposureGain + preflashLift; // 线性绿
                double b = decode[qBlue(p)] * exposureGain + preflashLift; // 线性蓝
                b *= filterGainB; // 黄滤镜影响蓝
                g *= filterGainG; // 洋红滤镜影响绿
                // 色彩矩阵
                const double mr = m[0] * r + m[1] * g + m[2] * b; // 新红
                const double mg = m[3] * r + m[4] * g + m[5] * b; // 新绿
                const double mb = m[6] * r + m[7] * g + m[8] * b; // 新蓝
                r = mr;
                g = mg;
                b = mb; // 写回
                // 逐通道套用特性曲线
                auto applyTone = [&](double v)
                {
                    // 局部函数
                    const double idx = xuClamp(v, 0.0, 1.0) * LUT_N; // 表下标
                    const int i0 = int(idx); // 下界
                    const int i1 = std::min(LUT_N, i0 + 1); // 上界
                    const double frac = idx - i0; // 小数部分
                    return xuLerp(toneLut[i0], toneLut[i1], frac); // 线性插值
                };
                r = applyTone(r); // 红
                g = applyTone(g); // 绿
                b = applyTone(b); // 蓝
                if (mono) // 黑白胶片
                {
                    const double luma = 0.28 * r + 0.62 * g + 0.10 * b; // 黑白权重
                    r = g = b = luma; // 三通道相同
                }
                else // 彩色
                {
                    const double luma = xuLuma709f(r, g, b); // 亮度
                    r = xuLerp(luma, r, totalSat); // 饱和度
                    g = xuLerp(luma, g, totalSat); // 饱和度
                    b = xuLerp(luma, b, totalSat); // 饱和度
                }
                // 暖调与染色：暗部/高光分别加色
                const double luma2 = xuLuma709f(r, g, b); // 当前亮度
                const double shadowWeight = (1.0 - luma2) * (1.0 - luma2); // 暗部权重
                const double highWeight = luma2 * luma2; // 高光权重
                double tintR = 0.0, tintG = 0.0, tintB = 0.0; // 染色累加
                if (film) // 有胶片染色
                {
                    tintR += film->shadowTint[0] * shadowWeight + film->highlightTint[0] * highWeight;
                    tintG += film->shadowTint[1] * shadowWeight + film->highlightTint[1] * highWeight;
                    tintB += film->shadowTint[2] * shadowWeight + film->highlightTint[2] * highWeight;
                }
                tintR += warmth * 0.02 * (0.4 + highWeight); // 暖调红
                tintB -= warmth * 0.02 * (0.4 + highWeight); // 暖调蓝
                r = xuClamp(r + tintR, 0.0, 1.0); // 红染色
                g = xuClamp(g + tintG, 0.0, 1.0); // 绿染色
                b = xuClamp(b + tintB, 0.0, 1.0); // 蓝染色
                if (edr) // 扩展动态范围：软压缩高光、抬升暗部
                {
                    auto edrCurve = [](double v)
                    {
                        // 小型 Reinhard 曲线
                        const double k = 0.12; // 强度
                        return (v * (1.0 + k)) / (1.0 + k * v); // 保端点、压高光
                    };
                    r = edrCurve(r); // 红
                    g = edrCurve(g); // 绿
                    b = edrCurve(b); // 蓝
                }
                // 编码回 sRGB
                const int er = encode[xuClampInt(int(r * ENC_N + 0.5), 0, ENC_N)]; // 红编码
                const int eg = encode[xuClampInt(int(g * ENC_N + 0.5), 0, ENC_N)]; // 绿编码
                const int eb = encode[xuClampInt(int(b * ENC_N + 0.5), 0, ENC_N)]; // 蓝编码
                // 按强度与原图混合
                const int fr = int(origR * 255 * (1 - strength) + er * strength + 0.5); // 最终红
                const int fg = int(origG * 255 * (1 - strength) + eg * strength + 0.5); // 最终绿
                const int fb = int(origB * 255 * (1 - strength) + eb * strength + 0.5); // 最终蓝
                line[x] = qRgba(xuClampInt(fr, 0, 255), xuClampInt(fg, 0, 255), xuClampInt(fb, 0, 255),
                                qAlpha(p)); // 写入
            }
        }
    });
    return image; // 返回
}

// ===================== 实现原文：src/xu_face.cpp =====================
// -----------------------------------------------------------------------------
// xu_face.cpp —— 人脸定位实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <algorithm> // 算法
#include <cmath>     // 数学
#include <vector>    // 动态数组

namespace // 匿名命名空间，内部实现
{
    // 检测统一在 360 像素宽的缩略图上进行
    const int kProcessWidth = 360; // 处理宽度
    const int kSkinMinArea = 160; // 肤色块最小面积
    const int kMinFaceSize = 18; // 最小人脸边长

    // 掩膜膨胀：横向 + 纵向前缀和，复杂度与半径无关
    void maskDilate(std::vector<unsigned char>& mask, int w, int h, int radius)
    {
        if (radius < 1 || w < 1 || h < 1) // 参数无效
            return; // 返回
        std::vector<unsigned char> horizontal(mask.size(), 0); // 横向结果
        std::vector<int> prefix(w + 1, 0); // 行前缀
        for (int y = 0; y < h; ++y) // 逐行
        {
            prefix[0] = 0; // 重置
            for (int x = 0; x < w; ++x) // 构建前缀
                prefix[x + 1] = prefix[x] + (mask[y * w + x] ? 1 : 0); // 累加
            for (int x = 0; x < w; ++x) // 每列
            {
                const int left = std::max(0, x - radius); // 左边界
                const int right = std::min(w - 1, x + radius); // 右边界
                horizontal[y * w + x] = (prefix[right + 1] - prefix[left]) > 0 ? 1 : 0; // 有任意白点即白
            }
        }
        std::vector<unsigned char> vertical(mask.size(), 0); // 纵向结果
        std::vector<int> column(h + 1, 0); // 列前缀
        for (int x = 0; x < w; ++x) // 逐列
        {
            column[0] = 0; // 重置
            for (int y = 0; y < h; ++y) // 构建前缀
                column[y + 1] = column[y] + (horizontal[y * w + x] ? 1 : 0); // 累加
            for (int y = 0; y < h; ++y) // 每行
            {
                const int top = std::max(0, y - radius); // 上边界
                const int bottom = std::min(h - 1, y + radius); // 下边界
                vertical[y * w + x] = (column[bottom + 1] - column[top]) > 0 ? 1 : 0; // 有白点即白
            }
        }
        mask.swap(vertical); // 写回
    }

    // 掩膜腐蚀：反转 → 膨胀 → 反转
    void maskErode(std::vector<unsigned char>& mask, int w, int h, int radius)
    {
        for (unsigned char& value : mask) // 遍历
            value = value ? 0 : 1; // 反转
        maskDilate(mask, w, h, radius); // 膨胀
        for (unsigned char& value : mask) // 再反转
            value = value ? 0 : 1; // 恢复
    }

    // 连通域
    struct Blob // 连通块
    {
        QRect rect; // 外接矩形
        int area = 0; // 面积
    };

    // 四邻域连通域标记，返回面积不小于 minArea 的块
    std::vector<Blob> findBlobs(const std::vector<unsigned char>& mask, int w, int h, int minArea)
    {
        std::vector<Blob> blobs; // 结果
        std::vector<unsigned char> visited(mask.size(), 0); // 访问标记
        std::vector<int> stack; // 栈
        stack.reserve(2048); // 预分配
        const int dx[4] = {1, -1, 0, 0}; // 四邻域
        const int dy[4] = {0, 0, 1, -1}; // 四邻域
        for (int start = 0; start < w * h; ++start) // 扫描种子
        {
            if (!mask[start] || visited[start]) // 跳过
                continue; // 继续
            visited[start] = 1; // 标记
            stack.clear(); // 清栈
            stack.push_back(start); // 入栈
            int minX = w - 1, maxX = 0, minY = h - 1, maxY = 0, area = 0; // 边界与面积
            while (!stack.empty()) // 深度优先
            {
                const int index = stack.back(); // 取栈顶
                stack.pop_back(); // 弹出
                const int x = index % w; // 坐标 x
                const int y = index / w; // 坐标 y
                ++area; // 面积增加
                minX = std::min(minX, x);
                maxX = std::max(maxX, x); // 更新边界
                minY = std::min(minY, y);
                maxY = std::max(maxY, y); // 更新边界
                for (int k = 0; k < 4; ++k) // 四邻域
                {
                    const int nx = x + dx[k]; // 邻居 x
                    const int ny = y + dy[k]; // 邻居 y
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) // 越界
                        continue; // 跳过
                    const int next = ny * w + nx; // 下标
                    if (mask[next] && !visited[next]) // 未访问的肤色
                    {
                        visited[next] = 1; // 标记
                        stack.push_back(next); // 入栈
                    }
                }
            }
            if (area >= minArea) // 面积达标
            {
                Blob blob; // 构造块
                blob.rect = QRect(minX, minY, maxX - minX + 1, maxY - minY + 1); // 外接矩形
                blob.area = area; // 面积
                blobs.push_back(blob); // 加入
            }
        }
        return blobs; // 返回
    }

    // 肤色判定：YCbCr 范围 + RGB 约束
    inline bool isSkinColor(int r, int g, int b) // 肤色判断
    {
        const int y = (77 * r + 150 * g + 29 * b) >> 8; // 亮度
        if (y < 35) // 过暗
            return false; // 不是肤色
        const int cb = 128 + (-43 * r - 85 * g + 128 * b) / 256; // 蓝色差
        const int cr = 128 + (128 * r - 107 * g - 21 * b) / 256; // 红色差
        if (cb < 77 || cb > 127 || cr < 133 || cr > 173) // 色度范围
            return false; // 不是肤色
        const int maxV = std::max(r, std::max(g, b)); // 最大通道
        const int minV = std::min(r, std::min(g, b)); // 最小通道
        return r > 88 && g > 38 && b > 18 && maxV - minV > 15 && r - g > 10 && r - b > 15; // RGB 约束
    }

    // 掩膜转灰度图
    QImage maskToImage(const std::vector<unsigned char>& mask, int w, int h)
    {
        QImage image(w, h, QImage::Format_Grayscale8); // 灰度图
        for (int y = 0; y < h; ++y) // 逐行
            std::copy(mask.begin() + size_t(y) * w, mask.begin() + size_t(y) * w + w, image.scanLine(y)); // 复制
        return image; // 返回
    }
}

// 构造
XuFaceFinder::XuFaceFinder() // 构造
{
}

// 检测所有人脸
XuFaceResult XuFaceFinder::detect(const QImage& image) const // 检测
{
    XuFaceResult result; // 结果
    if (image.isNull() || image.width() < 32 || image.height() < 32) // 图太小
        return result; // 返回
    const QImage source = xuToArgb32(image); // 统一格式
    const int procW = std::min(kProcessWidth, source.width()); // 处理宽
    const int procH = std::max(1, int(std::lround(double(source.height()) * procW / source.width()))); // 处理高
    const QImage small = source.scaled(procW, procH, Qt::IgnoreAspectRatio, Qt::FastTransformation); // 缩略图
    std::vector<unsigned char> skin(size_t(procW) * procH, 0); // 肤色掩膜
    int skinCount = 0; // 肤色像素数
    for (int y = 0; y < procH; ++y) // 逐行
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(small.constScanLine(y)); // 行
        for (int x = 0; x < procW; ++x) // 逐列
        {
            const QRgb p = line[x]; // 像素
            if (isSkinColor(qRed(p), qGreen(p), qBlue(p))) // 是肤色
            {
                skin[size_t(y) * procW + x] = 1; // 标记
                ++skinCount; // 计数
            }
        }
    }
    result.skinPixels = skinCount; // 记录
    // 闭运算填补高光/阴影小洞
    maskDilate(skin, procW, procH, 2); // 膨胀
    maskErode(skin, procW, procH, 2); // 腐蚀
    result.skinMask = maskToImage(skin, procW, procH); // 保存掩膜
    const std::vector<Blob> blobs = findBlobs(skin, procW, procH, kSkinMinArea); // 连通域
    const double scaleX = double(source.width()) / procW; // 坐标缩放
    const double scaleY = double(source.height()) / procH; // 坐标缩放
    const int edgeX = std::max(2, procW / 60); // 边缘忽略
    const int edgeY = std::max(2, procH / 60); // 边缘忽略
    int bestArea = 0; // 最大面积
    for (const Blob& blob : blobs) // 遍历块
    {
        QRect candidate = blob.rect; // 候选框
        if (candidate.height() > candidate.width() * 3 / 2) // 过长
            candidate.setHeight(candidate.width() * 3 / 2); // 截断
        const double aspect = double(candidate.height()) / std::max(1, candidate.width()); // 长宽比
        if (aspect < 0.65 || aspect > 1.8) // 不像人脸
            continue; // 跳过
        if (candidate.width() < kMinFaceSize || candidate.height() < kMinFaceSize) // 太小
            continue; // 跳过
        if (candidate.left() <= edgeX || candidate.top() <= edgeY || candidate.right() >= procW - edgeX || candidate.
            bottom() >= procH - edgeY) // 贴边
            continue; // 跳过
        const QRect scaledRect(int(candidate.x() * scaleX), int(candidate.y() * scaleY),
                               int(candidate.width() * scaleX), int(candidate.height() * scaleY)); // 换算
        result.faces.append(scaledRect); // 加入
        if (blob.area > bestArea) // 更新最大
        {
            bestArea = blob.area; // 记录面积
            result.largest = scaledRect; // 记录矩形
        }
    }
    return result; // 返回
}

// 只取最大人脸
QRect XuFaceFinder::detectLargestFace(const QImage& image) const // 最大人脸
{
    return detect(image).largest; // 复用检测
}

// ===================== 实现原文：src/xu_engine.cpp =====================
// -----------------------------------------------------------------------------
// xu_engine.cpp —— 渲染引擎与完整流水线
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QFont>        // 字体
#include <QFontMetrics> // 字体度量
#include <QFile>        // 文件
#include <QTextStream>  // 文本流
#include <QImageReader> // 图片读取
#include <QPainter>     // 绘制
#include <QPixmap>      // 位图

// 构造函数
XuEngine::XuEngine() // 实现构造
{
}

// 设置源图：同时清空缓存，避免渲染出上一张图
void XuEngine::setSource(const QImage& source) // 设置源图
{
    QMutexLocker locker(&m_mutex); // 加锁
    m_source = xuToArgb32(source); // 统一格式并保存
    m_cachePreview = QImage(); // 清空预览缓存
    m_cacheFull = QImage(); // 清空全尺寸缓存
    m_previewKey.clear(); // 清空键
    m_fullKey.clear(); // 清空键
}

// 获取源图
QImage XuEngine::source() const // 返回源图
{
    QMutexLocker locker(&m_mutex); // 加锁
    return m_source; // 返回副本
}

// 是否有源图
bool XuEngine::hasSource() const // 是否已加载
{
    QMutexLocker locker(&m_mutex); // 加锁
    return !m_source.isNull(); // 判断
}

// 清空缓存
void XuEngine::clearCache() // 清缓存
{
    QMutexLocker locker(&m_mutex); // 加锁
    m_cachePreview = QImage(); // 清空
    m_cacheFull = QImage(); // 清空
    m_previewKey.clear(); // 清键
    m_fullKey.clear(); // 清键
}

// 渲染入口
XuRenderResult XuEngine::render(const XuParams& params, bool preview, int previewMaxEdge)
{
    XuRenderResult result; // 结果
    QMutexLocker locker(&m_mutex); // 加锁（同一时刻只允许一个渲染）
    if (m_source.isNull()) // 没有源图
    {
        result.note = QStringLiteral("尚未加载图像"); // 说明
        return result; // 返回空结果
    }
    result.sourceSize = m_source.size(); // 记录源尺寸
    result.preview = preview; // 记录是否预览
    // 计算缓存键：参数 + 预览设置
    QByteArray key = params.toBytes(); // 参数序列化
    key.append(preview ? char(1) : char(0)); // 预览标记
    key.append(reinterpret_cast<const char*>(&previewMaxEdge), sizeof(previewMaxEdge)); // 预览尺寸
    if (preview && !m_cachePreview.isNull() && key == m_previewKey) // 命中预览缓存
    {
        result.image = m_cachePreview; // 取缓存
        result.elapsedMs = 0.0; // 缓存命中视为 0 毫秒
        return result; // 返回
    }
    if (!preview && !m_cacheFull.isNull() && key == m_fullKey) // 命中全尺寸缓存
    {
        result.image = m_cacheFull; // 取缓存
        result.elapsedMs = 0.0; // 0 毫秒
        return result; // 返回
    }
    XuTimer timer; // 开始计时
    QImage input = m_source; // 输入
    if (preview) // 预览模式
        input = XuImageOps::fitPreview(m_source, std::max(320, previewMaxEdge)); // 缩小加速
    QImage output = renderPipeline(input, params, preview); // 执行完整流水线
    result.image = output; // 保存结果
    result.elapsedMs = timer.elapsedMs(); // 记录耗时
    if (preview) // 预览缓存
    {
        m_cachePreview = output; // 存图
        m_previewKey = key; // 存键
    }
    else // 全尺寸缓存
    {
        m_cacheFull = output; // 存图
        m_fullKey = key; // 存键
    }
    return result; // 返回
}

// 去掉旋转后产生的透明边缘：取不透明像素的外接矩形
static QImage xuTrimTransparent(const QImage& image) // 裁剪透明边
{
    if (image.isNull()) // 空图
        return image; // 返回
    int minX = image.width(), minY = image.height(), maxX = -1, maxY = -1; // 边界
    for (int y = 0; y < image.height(); ++y) // 逐行
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y)); // 行
        for (int x = 0; x < image.width(); ++x) // 逐像素
        {
            if (qAlpha(line[x]) > 8) // 不透明像素
            {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x); // 更新横向
                minY = std::min(minY, y);
                maxY = std::max(maxY, y); // 更新纵向
            }
        }
    }
    if (maxX < minX || maxY < minY) // 全透明
        return image; // 返回原图
    if (minX == 0 && minY == 0 && maxX == image.width() - 1 && maxY == image.height() - 1) // 没有透明边
        return image; // 返回原图
    return image.copy(minX, minY, maxX - minX + 1, maxY - minY + 1); // 裁掉透明边
}

// 几何变换
QImage xuApplyGeometry(const QImage& source, const XuParams& params) // 几何
{
    QImage image = xuToArgb32(source); // 统一格式
    if (image.isNull()) // 空图
        return image; // 返回
    image = XuImageOps::rotateQuarter(image, params.quarterTurns); // 90 度旋转
    if (params.flipH || params.flipV) // 翻转
        image = XuImageOps::flip(image, params.flipH, params.flipV); // 执行翻转
    if (std::fabs(params.straighten) > 1e-6) // 校正角度
    {
        image = XuImageOps::rotateFree(image, params.straighten); // 自由旋转
        image = xuTrimTransparent(image); // 去掉透明角
    }
    if (params.cropEnabled) // 裁剪
    {
        double x = xuClamp(params.cropX, 0.0, 0.999); // 左
        double y = xuClamp(params.cropY, 0.0, 0.999); // 上
        double w = xuClamp(params.cropW, 0.001, 1.0 - x); // 宽
        double h = xuClamp(params.cropH, 0.001, 1.0 - y); // 高
        image = XuImageOps::cropNormalized(image, x, y, w, h); // 裁剪
    }
    return image; // 返回
}

// 基色调整与胶片
QImage xuApplyAdjustments(const QImage& source, const XuParams& params) // 调整
{
    QImage image = xuToArgb32(source); // 统一格式
    if (image.isNull()) // 空图
        return image; // 返回
    // 白平衡
    if (params.wbEnabled) // 开关
        image = XuImageOps::applyWhiteBalance(image, params.temperature, params.tint,
                                              params.wbShiftR, params.wbShiftG, params.wbShiftB); // 白平衡
    // 数字曝光
    if (std::fabs(params.exposure) > 1e-6) // 曝光
        image = XuImageOps::applyExposure(image, params.exposure); // 应用
    // 胶片与相纸
    image = xuApplyFilm(image, params); // 胶片外观
    // 胶片侧空间效果：宽容度、镜头柔化、对比遮罩、光晕、眩光、柔光镜
    if (params.sceneLatitudeEnabled) // 宽容度
        image = XuImageOps::sceneLatitude(image, params.sceneHighRoom, params.sceneShadowRoom, params.sceneRolloff);
    if (params.lensBlur > 0.0) // 镜头柔化
        image = XuImageOps::gaussianBlur(image, std::max(0.4, params.lensBlur * 0.15)); // 柔化
    if (params.contrastMaskEnabled) // 对比遮罩
        image = XuImageOps::contrastMask(image, params.contrastMaskHighlights, params.contrastMaskShadows);
    if (params.halationEnabled) // 光晕
        image = XuImageOps::halation(image, params.halationAmount, params.halationScale, params.halationProtect);
    if (params.glareEnabled) // 眩光
        image = XuImageOps::glare(image, params.glareAmount, params.glareThreshold);
    if (params.diffusionEnabled) // 柔光镜
        image = XuImageOps::diffusion(image, params.diffusionType, params.diffusionStrength);
    // 明暗与层次
    image = XuImageOps::applyBrightnessContrast(image, params.brightness, params.contrast); // 亮度对比
    image = XuImageOps::applyHighlightsShadows(image, params.highlights, params.shadows); // 高光阴影
    // 黑场/白场/伽马/曲线：合成为三条 LUT，一次遍历完成
    if (std::fabs(params.blackPoint) > 1e-6 || std::fabs(params.whitePoint - 1.0) > 1e-6 ||
        std::fabs(params.gamma - 1.0) > 1e-6 ||
        std::fabs(params.whites) > 1e-6 || std::fabs(params.blacks) > 1e-6 ||
        params.curve.enabled) // 需要 LUT
    {
        int masterLut[256]; // 主曲线
        int redLut[256]; // 红曲线
        int greenLut[256]; // 绿曲线
        int blueLut[256]; // 蓝曲线
        int baseLut[256]; // 基础映射
        for (int i = 0; i < 256; ++i) // 逐级
        {
            double v = i / 255.0; // 归一化
            v = (v - params.blackPoint) / std::max(1e-4, params.whitePoint - params.blackPoint); // 黑白场
            v = xuClamp(v, 0.0, 1.0); // 钳制
            // 白色 / 黑色色阶：分别加权到高光与阴影，正负值都有明显效果
            v += (params.whites / 100.0) * 0.35 * v * v * v; // 正值提亮白场
            v += (params.blacks / 100.0) * 0.35 * (1.0 - v) * (1.0 - v) * (1.0 - v); // 正值提亮黑场
            v = xuClamp(v, 0.0, 1.0); // 再次钳制
            if (std::fabs(params.gamma - 1.0) > 1e-6) // 伽马
                v = std::pow(v, 1.0 / std::max(0.05, params.gamma)); // 幂函数
            baseLut[i] = xuUnitToByte(v); // 存基础值
        }
        if (params.curve.enabled) // 曲线启用
        {
            xuBuildCurveLut(params.curve.rgb, masterLut); // 主曲线
            xuBuildCurveLut(params.curve.red, redLut); // 红曲线
            xuBuildCurveLut(params.curve.green, greenLut); // 绿曲线
            xuBuildCurveLut(params.curve.blue, blueLut); // 蓝曲线
            // 注意：组合时必须写入临时数组。若直接在 redLut 上原地覆盖，
            // 当主曲线把 i 映射到更小的 j 时（曲线低于斜线），j 处的值已经被覆盖，
            // 等于反复套用曲线，画面会急剧变暗直至全黑。
            int outR[256], outG[256], outB[256]; // 组合结果
            for (int i = 0; i < 256; ++i) // 组合
            {
                outR[i] = redLut[masterLut[baseLut[i]]]; // 红=通道曲线(主曲线(基础))
                outG[i] = greenLut[masterLut[baseLut[i]]]; // 绿
                outB[i] = blueLut[masterLut[baseLut[i]]]; // 蓝
            }
            for (int i = 0; i < 256; ++i) // 写回
            {
                redLut[i] = outR[i]; // 红
                greenLut[i] = outG[i]; // 绿
                blueLut[i] = outB[i]; // 蓝
            }
        }
        else // 不启用曲线
        {
            for (int i = 0; i < 256; ++i) // 直接使用基础映射
            {
                redLut[i] = baseLut[i]; // 红
                greenLut[i] = baseLut[i]; // 绿
                blueLut[i] = baseLut[i]; // 蓝
            }
        }
        image = XuImageOps::applyChannelLuts(image, redLut, greenLut, blueLut); // 应用 LUT
    }
    // 颜色层
    image = XuImageOps::applyColorAdjust(image, params.saturation, params.vibrance, params.hueShift); // 饱和度/色相
    {
        double hue[8], sat[8], lum[8]; // 八色区
        bool any = false; // 是否有调整
        for (int i = 0; i < XU_HSL_BANDS; ++i) // 复制参数
        {
            hue[i] = params.hsl[i].hue; // 色相
            sat[i] = params.hsl[i].saturation; // 饱和
            lum[i] = params.hsl[i].luminance; // 明度
            if (std::fabs(hue[i]) > 1e-6 || std::fabs(sat[i]) > 1e-6 || std::fabs(lum[i]) > 1e-6) // 有调整
                any = true; // 标记
        }
        if (any) // 有调整才处理
            image = XuImageOps::applyHslBands(image, hue, sat, lum); // HSL 八色区
    }
    if (std::fabs(params.colorBalanceShadow[0]) + std::fabs(params.colorBalanceShadow[1]) +
        std::fabs(params.colorBalanceShadow[2]) + std::fabs(params.colorBalanceMid[0]) +
        std::fabs(params.colorBalanceMid[1]) + std::fabs(params.colorBalanceMid[2]) +
        std::fabs(params.colorBalanceHigh[0]) + std::fabs(params.colorBalanceHigh[1]) + std::fabs(
            params.colorBalanceHigh[2]) >
        1e-6) // 有颜色平衡
        image = XuImageOps::applyColorBalance(image, params.colorBalanceShadow, params.colorBalanceMid,
                                              params.colorBalanceHigh);
    if (params.splitToneEnabled) // 分离色调
        image = XuImageOps::applySplitTone(image, params.splitShadowHue, params.splitShadowSat,
                                           params.splitHighlightHue, params.splitHighlightSat, params.splitBalance);
    // 细节层
    if (std::fabs(params.dehaze) > 1e-6) // 去雾
        image = XuImageOps::dehaze(image, params.dehaze); // 应用
    if (std::fabs(params.clarity) > 1e-6) // 清晰度
        image = XuImageOps::clarity(image, params.clarity, std::max(3, std::min(image.width(), image.height()) / 60));
    if (std::fabs(params.texture) > 1e-6) // 纹理
        image = XuImageOps::unsharpMask(image, 1.2, params.texture / 100.0, 0.0);
    if (params.sharpenAmount > 0.0) // 锐化
        image = XuImageOps::unsharpMask(image, params.sharpenRadius, params.sharpenAmount / 100.0 * 1.5,
                                        params.sharpenThreshold);
    if (params.denoiseLuma > 0.0 || params.denoiseChroma > 0.0) // 降噪
        image = XuImageOps::denoise(image, params.denoiseLuma, params.denoiseChroma);
    if (params.vignetteEnabled) // 暗角
        image = XuImageOps::vignette(image, params.vignetteAmount, params.vignetteMidpoint, params.vignetteFeather);
    return image; // 返回
}

// 特效
QImage xuApplyEffects(const QImage& source, const XuParams& params) // 特效
{
    QImage image = xuToArgb32(source); // 统一格式
    if (image.isNull() || params.effectType == XuEffectNone) // 无特效
        return image; // 返回
    const double amount = xuClamp(params.effectAmount, 0.0, 100.0) / 100.0; // 强度
    switch (params.effectType) // 分发
    {
    case XuEffectBlur: // 高斯模糊
        return XuImageOps::gaussianBlur(image, std::max(0.5, params.effectRadius * amount * 3.0)); // 模糊
    case XuEffectMotionBlur: // 动感模糊
        return XuImageOps::motionBlur(image, params.effectAngle,
                                      int(std::max(2.0, params.effectRadius * amount * 4.0))); // 动感
    case XuEffectRadialBlur: // 径向模糊
        return XuImageOps::radialBlur(image, int(params.effectAmount)); // 径向
    case XuEffectPixelate: // 像素化
        return XuImageOps::pixelate(image, int(std::max(2.0, params.pixelSize))); // 像素
    case XuEffectPosterize: // 色调分离
        return XuImageOps::posterize(image, params.posterizeLevels); // 分离
    case XuEffectPseudoColor: // 伪彩色
        return XuImageOps::pseudoColor(image); // 伪彩
    case XuEffectSobel: // 边缘
        return params.sobelOverlay
                   ? XuImageOps::sobelOverlay(image, params.thresholdValue, 0.85)
                   : XuImageOps::sobel(image); // 边缘或叠加
    case XuEffectThreshold: // 二值化
        if (params.thresholdAdaptive) // 自适应
        {
            int used = params.thresholdValue; // 实际阈值
            return XuImageOps::thresholdAdaptive(image, used); // 自适应阈值
        }
        return XuImageOps::thresholdFixed(image, params.thresholdValue); // 固定阈值
    case XuEffectEmboss: // 浮雕
        return XuImageOps::emboss(image); // 浮雕
    case XuEffectSoftGlow: // 柔光
        return XuImageOps::softGlow(image, params.softGlowThreshold, params.effectAmount,
                                    std::max(2.0, params.effectRadius)); // 柔光
    case XuEffectDuotone: // 双色调
        return XuImageOps::duotone(image, params.duotoneShadow, params.duotoneHighlight); // 双色
    case XuEffectSketch: // 素描
        return XuImageOps::sketch(image); // 素描
    case XuEffectInvert: // 反色
        return XuImageOps::invert(image); // 反色
    default: // 其它
        return image; // 原图
    }
}

// CV 工具
QImage xuApplyCvTools(const QImage& source, const XuParams& params) // CV
{
    QImage image = xuToArgb32(source); // 统一格式
    if (image.isNull() || !params.cvEnabled) // 未启用
        return image; // 返回
    if (params.cvUseGray) // 灰度化
        image = XuImageOps::toGrayscale(image, params.grayWeightR, params.grayWeightG, params.grayWeightB);
    if (params.meanRadius > 0) // 均值滤波
        image = XuImageOps::meanFilter(image, params.meanRadius); // 滤波
    if (std::fabs(params.cvGamma - 1.0) > 1e-6) // 伽马
        image = XuImageOps::applyGamma(image, params.cvGamma); // 应用
    switch (params.cvToneFunction) // 函数变换
    {
    case XuToneLog: // 对数
        image = XuImageOps::toneLog(image, std::max(0.01, params.cvToneParam / 100.0)); // 对数
        break; // 结束
    case XuToneNegative: // 反色
        image = XuImageOps::invert(image); // 反色
        break; // 结束
    case XuToneContrastStretch: // 对比拉伸
        image = XuImageOps::contrastStretch(image, params.cvToneParam); // 拉伸
        break; // 结束
    case XuTonePosterize: // 色调分离
        image = XuImageOps::posterize(image, std::max(2, params.cvToneParam / 10)); // 分离
        break; // 结束
    case XuTonePseudoColor: // 伪彩色
        image = XuImageOps::pseudoColor(image); // 伪彩
        break; // 结束
    default: // 默认
        break; // 不处理
    }
    if (params.faceEnhance) // 人脸增强
    {
        XuFaceFinder finder; // 检测器
        const QRect face = finder.detectLargestFace(image); // 检测
        if (!face.isNull()) // 找到人脸
        {
            QImage region = image.copy(face); // 抠出人脸
            region = XuImageOps::denoise(region, 28.0, 18.0); // 轻柔降噪
            region = XuImageOps::softGlow(region, 45.0, 18.0, std::max(2.0, face.width() / 30.0)); // 柔光
            QPainter painter(&image); // 画笔
            painter.setOpacity(0.85); // 轻微混合
            painter.drawImage(face.topLeft(), region); // 绘制
            painter.end(); // 结束
        }
    }
    return image; // 返回
}

// 水印
QImage xuApplyWatermark(const QImage& source, const XuParams& params) // 水印
{
    QImage image = xuToArgb32(source); // 统一格式
    if (image.isNull() || !params.wmEnabled) // 未启用
        return image; // 返回
    const bool hasText = !params.wmText.trimmed().isEmpty(); // 是否有文字
    QImage wmImage; // 图片水印
    if (!params.wmImagePath.isEmpty()) // 有图片路径
    {
        QImageReader reader(params.wmImagePath); // 读取器
        wmImage = reader.read(); // 读取
        if (!wmImage.isNull()) // 读取成功
            wmImage = xuToArgb32(wmImage); // 统一格式
    }
    if (!hasText && wmImage.isNull()) // 没有内容
        return image; // 返回
    const int w = image.width(); // 宽度
    const int h = image.height(); // 高度
    const int shortEdge = std::max(1, std::min(w, h)); // 短边
    const int margin = int(params.wmMargin / 100.0 * shortEdge); // 边距
    const double opacity = xuClamp(params.wmOpacity / 100.0, 0.0, 1.0); // 不透明度
    QPainter painter(&image); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    painter.setRenderHint(QPainter::TextAntialiasing, true); // 文字抗锯齿
    if (hasText) // 文字水印
    {
        QFont font(params.wmFontFamily); // 字体
        font.setPixelSize(std::max(6, int(shortEdge * params.wmSize / 100.0))); // 字号
        font.setBold(true); // 粗体
        painter.setFont(font); // 设置字体
        QColor color = params.wmColor; // 颜色
        color.setAlpha(int(255 * opacity * color.alphaF())); // 叠加不透明度
        painter.setPen(color); // 画笔颜色
        const QFontMetrics metrics(font); // 度量
        const int textWidth = metrics.horizontalAdvance(params.wmText); // 文字宽
        const int textHeight = metrics.height(); // 文字高
        if (params.wmTile) // 平铺模式
        {
            painter.save(); // 保存状态
            painter.translate(w / 2.0, h / 2.0); // 移到中心
            painter.rotate(params.wmRotation); // 旋转
            const int stepX = textWidth + shortEdge / 18; // 水平间距
            const int stepY = textHeight * 3; // 垂直间距
            const int span = int(std::hypot(w, h)); // 覆盖对角线
            for (int y = -span; y <= span; y += stepY) // 逐行
                for (int x = -span; x <= span; x += stepX) // 逐列
                    painter.drawText(x, y, params.wmText); // 绘制
            painter.restore(); // 恢复
        }
        else // 单点位置
        {
            int x = margin, y = margin; // 初始左上
            const int pos = params.wmPosition; // 位置
            if (pos == XuWmTopCenter || pos == XuWmCenter || pos == XuWmBottomCenter) // 水平居中
                x = (w - textWidth) / 2; // 居中
            else if (pos == XuWmTopRight || pos == XuWmMiddleRight || pos == XuWmBottomRight) // 靠右
                x = w - textWidth - margin; // 右对齐
            if (pos == XuWmMiddleLeft || pos == XuWmCenter || pos == XuWmMiddleRight) // 垂直居中
                y = (h - textHeight) / 2 + metrics.ascent(); // 居中
            else if (pos == XuWmBottomLeft || pos == XuWmBottomCenter || pos == XuWmBottomRight) // 靠下
                y = h - margin; // 底部基线
            else // 靠上
                y = margin + metrics.ascent(); // 顶部基线
            painter.save(); // 保存状态
            painter.translate(x + textWidth / 2.0, y - metrics.ascent() + textHeight / 2.0); // 中心
            painter.rotate(params.wmRotation); // 旋转
            painter.drawText(-textWidth / 2, metrics.ascent() - textHeight / 2.0, params.wmText); // 绘制
            painter.restore(); // 恢复
        }
    }
    if (!wmImage.isNull()) // 图片水印
    {
        const int targetW = std::max(8, int(w * params.wmImageScale / 100.0)); // 目标宽
        const int targetH = std::max(1, int(double(wmImage.height()) * targetW / wmImage.width())); // 目标高
        QImage scaled = wmImage.scaled(targetW, targetH, Qt::KeepAspectRatio, Qt::SmoothTransformation); // 缩放
        painter.setOpacity(opacity); // 透明度
        int x = margin, y = margin; // 位置
        const int pos = params.wmPosition; // 枚举
        if (pos == XuWmTopCenter || pos == XuWmCenter || pos == XuWmBottomCenter) // 水平居中
            x = (w - targetW) / 2; // 居中
        else if (pos == XuWmTopRight || pos == XuWmMiddleRight || pos == XuWmBottomRight) // 靠右
            x = w - targetW - margin; // 右对齐
        if (pos == XuWmMiddleLeft || pos == XuWmCenter || pos == XuWmMiddleRight) // 垂直居中
            y = (h - targetH) / 2; // 居中
        else if (pos == XuWmBottomLeft || pos == XuWmBottomCenter || pos == XuWmBottomRight) // 靠下
            y = h - targetH - margin; // 底部
        painter.drawImage(x, y, scaled); // 绘制
        painter.setOpacity(1.0); // 恢复
    }
    painter.end(); // 结束
    return image; // 返回
}

// 完整流水线
QImage XuEngine::renderPipeline(const QImage& source, const XuParams& params, bool preview)
{
    if (source.isNull()) // 空图
        return source; // 返回
    QImage image = xuApplyGeometry(source, params); // 1. 几何
    image = xuApplyAdjustments(image, params); // 2. 明暗/胶片/颜色/细节
    image = xuApplyEffects(image, params); // 3. 特效
    image = xuApplyCvTools(image, params); // 4. CV 工具
    if (params.grainEnabled) // 5. 颗粒（最后叠加，保留细节）
        image = XuImageOps::filmGrain(image, params.grainAmount, params.grainSize,
                                      params.grainRoughness, params.grainColor); // 颗粒
    image = xuApplyWatermark(image, params); // 6. 水印
    if (params.colorSpace.compare(QStringLiteral("sRGB"), Qt::CaseInsensitive) != 0) // 7. 色彩空间
        image = XuImageOps::convertColorSpace(image, params.colorSpace); // 转换
    if (params.resizeEnabled) // 8. 缩放
    {
        int targetW = params.resizeWidth; // 目标宽
        int targetH = params.resizeHeight; // 目标高
        if (params.resizeKeepAspect) // 保持比例
        {
            if (targetW > 0 && targetH <= 0) // 只给宽
                targetH = int(double(image.height()) * targetW / image.width()); // 算高
            else if (targetH > 0 && targetW <= 0) // 只给高
                targetW = int(double(image.width()) * targetH / image.height()); // 算宽
            else if (targetW > 0 && targetH > 0) // 都给了
                targetH = int(double(image.height()) * targetW / image.width()); // 以宽为准
        }
        if (targetW > 0 || targetH > 0) // 有目标
        {
            if (targetW <= 0)
                targetW = image.width(); // 补宽
            if (targetH <= 0)
                targetH = image.height(); // 补高
            image = XuImageOps::resample(image, targetW, targetH); // 缩放
        }
    }
    if (preview) // 预览标识（预留）
        image.setText(QStringLiteral("xu.preview"), QStringLiteral("1")); // 打标记
    return image; // 返回
}

// 只应用几何
QImage XuEngine::applyGeometry(const QImage& source, const XuParams& params) const
{
    return xuApplyGeometry(source, params); // 调用自由函数
}

// 导出 3D LUT
bool xuExportCubeLut(const XuParams& params, const QString& path, int size, QString* error)
{
    const int n = xuClampInt(size, 2, 64); // LUT 边长
    // 构造一张“LUT 网格图”：宽 n*n，高 n；每个像素就是一个 (r,g,b) 采样点
    QImage grid(n * n, n, QImage::Format_ARGB32); // 网格图
    for (int b = 0; b < n; ++b) // 蓝轴
    {
        for (int g = 0; g < n; ++g) // 绿轴
        {
            QRgb* line = reinterpret_cast<QRgb*>(grid.scanLine(g)); // 行
            for (int r = 0; r < n; ++r) // 红轴
            {
                const int vr = int(std::lround(255.0 * r / (n - 1))); // 红值
                const int vg = int(std::lround(255.0 * g / (n - 1))); // 绿值
                const int vb = int(std::lround(255.0 * b / (n - 1))); // 蓝值
                line[b * n + r] = qRgba(vr, vg, vb, 255); // 写入网格
            }
        }
    }
    XuParams pointwise = params; // 只保留逐像素参数
    pointwise.quarterTurns = 0; // 不旋转
    pointwise.straighten = 0.0; // 不校正
    pointwise.flipH = false; // 不翻转
    pointwise.flipV = false; // 不翻转
    pointwise.cropEnabled = false; // 不裁剪
    pointwise.resizeEnabled = false; // 不缩放
    pointwise.grainEnabled = false; // 不烘焙颗粒
    pointwise.halationEnabled = false; // 不烘焙光晕
    pointwise.glareEnabled = false; // 不烘焙眩光
    pointwise.diffusionEnabled = false; // 不烘焙柔光镜
    pointwise.contrastMaskEnabled = false; // 不烘焙对比遮罩
    pointwise.sceneLatitudeEnabled = false; // 不烘焙宽容度
    pointwise.vignetteEnabled = false; // 不烘焙暗角
    pointwise.lensBlur = 0.0; // 不烘焙镜头柔化
    pointwise.sharpenAmount = 0.0; // 不烘焙锐化
    pointwise.denoiseLuma = 0.0; // 不烘焙降噪
    pointwise.denoiseChroma = 0.0; // 不烘焙降噪
    pointwise.clarity = 0.0; // 不烘焙清晰度
    pointwise.texture = 0.0; // 不烘焙纹理
    pointwise.dehaze = 0.0; // 不烘焙去雾
    pointwise.wmEnabled = false; // 不烘焙水印
    pointwise.effectType = XuEffectNone; // 不烘焙特效
    pointwise.cvEnabled = false; // 不烘焙视觉工具
    pointwise.colorSpace = QStringLiteral("sRGB"); // 固定 sRGB
    const QImage rendered = XuEngine::renderPipeline(grid, pointwise, false); // 跑一次管线
    if (rendered.isNull()) // 失败
    {
        if (error)
            *error = QStringLiteral("LUT 网格渲染失败"); // 错误
        return false; // 失败
    }
    QFile file(path); // 文件
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) // 打开
    {
        if (error)
            *error = file.errorString(); // 错误
        return false; // 失败
    }
    QTextStream stream(&file); // 文本流
    stream << "TITLE \"XuVision Studio LUT\"\n"; // 标题
    stream << "LUT_3D_SIZE " << n << "\n"; // 尺寸
    stream << "DOMAIN_MIN 0.0 0.0 0.0\n"; // 输入范围
    stream << "DOMAIN_MAX 1.0 1.0 1.0\n"; // 输入范围
    stream.setRealNumberPrecision(6); // 精度
    for (int b = 0; b < n; ++b) // 蓝
    {
        for (int g = 0; g < n; ++g) // 绿
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(rendered.constScanLine(g)); // 行
            for (int r = 0; r < n; ++r) // 红（红变化最快）
            {
                const QRgb p = line[b * n + r]; // 结果像素
                stream << QString::number(qRed(p) / 255.0, 'f', 6) << ' '
                    << QString::number(qGreen(p) / 255.0, 'f', 6) << ' '
                    << QString::number(qBlue(p) / 255.0, 'f', 6) << '\n'; // 写一行
            }
        }
    }
    file.close(); // 关闭
    return true; // 成功
}

// ===================== 实现原文：src/xu_io.cpp =====================
// -----------------------------------------------------------------------------
// xu_io.cpp —— 图像读写实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QBuffer>      // 内存缓冲
#include <QDateTime>    // 时间
#include <QDir>         // 目录
#include <QFile>        // 文件
#include <QFileInfo>    // 文件信息
#include <QImageReader> // 读取器
#include <QImageWriter> // 写入器
#include <QTransform>   // 几何变换
#include <algorithm>    // 算法
#include <cstring>      // memcpy
#include <string>       // std::wstring
#include <vector>       // 数组

// 如果构建系统定义了 XU_HAVE_LIBRAW，就启用完整 RAW 解码
#ifdef XU_HAVE_LIBRAW      // LibRaw 条件编译
#include <libraw/libraw.h> // LibRaw 头文件
#endif                     // 结束条件

// 打开文件过滤器
QString xuOpenFileFilter() // 过滤器
{
    return QStringLiteral(
        "所有支持的图像 (*.jpg *.jpeg *.png *.bmp *.gif *.ico *.tga *.ppm *.pgm *.pnm *.wbmp *.xbm *.xpm *.dng *.arw *.nef *.cr2 *.cr3 *.raf *.orf *.rw2 *.pef *.srw *.raw);;"
        "常用图片 (*.jpg *.jpeg *.png *.bmp *.gif *.ico);;"
        "RAW 相机文件 (*.dng *.arw *.nef *.cr2 *.cr3 *.raf *.orf *.rw2 *.pef *.srw *.raw);;"
        "所有文件 (*.*)"); // 返回过滤器字符串
}

// 保存文件过滤器
QString xuSaveFileFilter() // 过滤器
{
    return QStringLiteral("JPEG 图片 (*.jpg *.jpeg);;PNG 图片 (*.png);;BMP 图片 (*.bmp);;"
        "TIFF 图片 (*.tif *.tiff);;ICO 图标 (*.ico);;所有文件 (*.*)"); // 保存格式
}

// 是否 RAW 扩展名
bool xuIsRawExtension(const QString& path) // 判断
{
    const QString suffix = QFileInfo(path).suffix().toLower(); // 扩展名
    static const QStringList rawSuffixes = {
        // RAW 列表
        QStringLiteral("dng"), QStringLiteral("arw"), QStringLiteral("nef"), // 常见 RAW
        QStringLiteral("cr2"), QStringLiteral("cr3"), QStringLiteral("raf"), // 佳能/富士
        QStringLiteral("orf"), QStringLiteral("rw2"), QStringLiteral("pef"), // 奥林巴斯/松下/宾得
        QStringLiteral("srw"), QStringLiteral("raw"), QStringLiteral("3fr"), // 三星/哈苏
        QStringLiteral("erf"), QStringLiteral("mef"), QStringLiteral("mos"), // 其它
        QStringLiteral("mrw"), QStringLiteral("x3f") // 美能达/适马
    };
    return rawSuffixes.contains(suffix); // 是否在列表里
}

// 读取图像
QImage xuLoadImage(const QString& path, QString* error) // 读取
{
    if (path.isEmpty()) // 路径为空
    {
        if (error)
            *error = QStringLiteral("文件路径为空"); // 错误信息
        return QImage(); // 返回空图
    }
    const QFileInfo info(path); // 文件信息
    if (!info.exists() || !info.isFile()) // 文件不存在
    {
        if (error)
            *error = QStringLiteral("文件不存在：%1").arg(path); // 错误信息
        return QImage(); // 返回
    }
    QImage image; // 结果图
    if (xuIsRawExtension(path)) // RAW 文件
    {
#ifdef XU_HAVE_LIBRAW                        // 有 LibRaw
        libraw_data_t* raw = libraw_init(0); // 初始化
        if (raw) // 成功
        {
 


#ifdef _WIN32                                                                            // Windows 使用宽字符路径，支持中文文件名
        const std::wstring widePath = QDir::toNativeSeparators(path).toStdWString(); // 转宽字符
        const int openResult = libraw_open_wfile(raw, widePath.c_str()); // 打开
#else                                                                                    // 其它平台
        const int openResult = libraw_open_file(raw, path.toUtf8().constData()); // 打开
#endif                                                                                   // 结束
        if (openResult == LIBRAW_SUCCESS) // 打开成功
        {
            raw->params.output_bps = 8; // 8 位输出
            raw->params.use_camera_wb = 1; // 使用相机白平衡
            raw->params.no_auto_bright = 0; // 允许自动亮度
            raw->params.output_color = 1; // sRGB
            if (libraw_unpack(raw) == LIBRAW_SUCCESS) // 解包
            {
                if (libraw_dcraw_process(raw) == LIBRAW_SUCCESS) // 处理
                {
                    int rawError = 0; // LibRaw 错误码
                    libraw_processed_image_t* processed = libraw_dcraw_make_mem_image(raw, &rawError); // 取图像
                    if (processed && processed->type == LIBRAW_IMAGE_BITMAP) // 位图
                    {
                        image = QImage(processed->data, processed->width, processed->height,
                                       processed->width * processed->colors, QImage::Format_RGB888)
                            .copy(); // 构造
                        // 按 LibRaw 记录的翻转码纠正方向（3=180°，5=逆时针 90°，6=顺时针 90°）
                        const int flip = raw->sizes.flip; // 翻转码
                        if (flip == 3) // 180 度
                            image = image.mirrored(true, true); // 水平+垂直 = 180
                        else if (flip == 5) // 逆时针 90
                            image = image.transformed(QTransform().rotate(-90), Qt::SmoothTransformation); // 旋转
                        else if (flip == 6) // 顺时针 90
                            image = image.transformed(QTransform().rotate(90), Qt::SmoothTransformation); // 旋转
                    }
                    if (processed) // 释放
                        libraw_dcraw_clear_mem(processed); // 清理
                }
            }
        }
        libraw_close(raw); // 关闭
        }
#endif                                                     // 结束 LibRaw
        if (image.isNull()) // 仍然失败
            image = xuExtractEmbeddedPreview(path, error); // 提取嵌入预览
    }
    if (image.isNull()) // 普通文件或 RAW 失败
    {
        QImageReader reader(path); // 读取器
        reader.setAutoTransform(true); // 自动应用 EXIF 方向
        image = reader.read(); // 读取
        if (image.isNull() && reader.error() != QImageReader::UnknownError) // 读取失败
        {
            if (error)
                *error = reader.errorString(); // 记录错误
        }
        if (image.isNull()) // 再试嵌入预览
            image = xuExtractEmbeddedPreview(path, error); // 兜底
    }
    if (image.isNull()) // 最终失败
    {
        if (error && error->isEmpty()) // 没错误信息
            *error = QStringLiteral("无法识别的图像格式"); // 默认错误
        return QImage(); // 返回空图
    }
    return xuToArgb32(image); // 统一格式返回
}

// 保存图像
bool xuSaveImage(const QImage& image, const QString& path, int quality, QString* error,
                 bool sixteenBit, bool keepMetadata)
{
    if (image.isNull()) // 空图
    {
        if (error)
            *error = QStringLiteral("图像为空，无法保存"); // 错误
        return false; // 失败
    }
    const QString suffix = QFileInfo(path).suffix().toLower(); // 扩展名
    QDir().mkpath(QFileInfo(path).absolutePath()); // 确保目录存在
    if (suffix == QStringLiteral("tif") || suffix == QStringLiteral("tiff")) // TIFF
        return xuWriteTiff(image, path, error, sixteenBit ? 16 : 8); // 手写 TIFF
    QImageWriter writer(path); // 写入器
    if (!suffix.isEmpty()) // 有扩展名
        writer.setFormat(suffix.toUtf8()); // 指定格式
    if (suffix == QStringLiteral("jpg") || suffix == QStringLiteral("jpeg")) // JPEG 质量
    {
        writer.setQuality(xuClampInt(quality, 1, 100)); // 质量
        writer.setOptimizedWrite(true); // 优化编码
        if (keepMetadata) // 写入文本元数据
        {
            writer.setText(QStringLiteral("Software"), QStringLiteral("XuVision Studio 1.0")); // 软件
            writer.setText(QStringLiteral("Description"), image.text(QStringLiteral("Description"))); // 描述
        }
    }
    if (!writer.write(image)) // 写入失败
    {
        if (error)
            *error = writer.errorString(); // 记录错误
        return false; // 失败
    }
    return true; // 成功
}

// 手写无压缩 TIFF（小端，RGB，8/16 位）
bool xuWriteTiff(const QImage& image, const QString& path, QString* error, int bits) // TIFF
{
    QImage rgb = image.convertToFormat(QImage::Format_RGB32); // 转 RGB
    const int w = rgb.width(); // 宽
    const int h = rgb.height(); // 高
    const int sampleBits = (bits == 16) ? 16 : 8; // 位深
    const int bytesPerSample = sampleBits / 8; // 每样本字节
    if (w <= 0 || h <= 0) // 非法尺寸
    {
        if (error)
            *error = QStringLiteral("图像尺寸非法"); // 错误
        return false; // 失败
    }
    QFile file(path); // 文件
    if (!file.open(QIODevice::WriteOnly)) // 打开
    {
        if (error)
            *error = file.errorString(); // 错误
        return false; // 失败
    }
    // 小端写入助手
    auto writeU16 = [&](quint16 v)
    {
        file.write(reinterpret_cast<const char*>(&v), 2);
    }; // 16 位
    auto writeU32 = [&](quint32 v)
    {
        file.write(reinterpret_cast<const char*>(&v), 4);
    }; // 32 位
    file.write("II", 2); // 小端标识
    writeU16(42); // TIFF 魔数
    writeU32(8); // 第一个 IFD 偏移
    const int entryCount = 10; // 条目数
    writeU16(quint16(entryCount)); // 条目数
    const quint32 ifdEnd = 8 + 2 + entryCount * 12 + 4; // IFD 结束偏移
    const quint32 bitsOffset = ifdEnd; // BitsPerSample 数据偏移
    const quint32 stripOffset = bitsOffset + 6; // 像素数据偏移
    auto entry = [&](quint16 tag, quint16 type, quint32 count, quint32 value)
    {
        // 写条目
        writeU16(tag); // 标签
        writeU16(type); // 类型
        writeU32(count); // 数量
        writeU32(value); // 值/偏移
    };
    entry(256, 4, 1, quint32(w)); // 图像宽
    entry(257, 4, 1, quint32(h)); // 图像高
    entry(258, 3, 3, bitsOffset); // 位深（偏移）
    entry(259, 3, 1, 1); // 不压缩
    entry(262, 3, 1, 2); // RGB
    entry(273, 4, 1, stripOffset); // 像素数据偏移
    entry(277, 3, 1, 3); // 每像素 3 样本
    entry(278, 4, 1, quint32(h)); // 每条纹行数
    entry(279, 4, 1, quint32(w) * quint32(h) * 3 * quint32(bytesPerSample)); // 字节数
    entry(284, 3, 1, 1); // 平面配置
    writeU32(0); // 下一个 IFD 为空
    // 位深数据：8,8,8 或 16,16,16
    writeU16(quint16(sampleBits));
    writeU16(quint16(sampleBits));
    writeU16(quint16(sampleBits)); // 三个通道
    // 像素数据：RGB 顺序
    const size_t rowBytes = size_t(w) * 3 * size_t(bytesPerSample); // 行字节数
    std::vector<uchar> row(rowBytes); // 行缓冲
    for (int y = 0; y < h; ++y) // 逐行
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(rgb.constScanLine(y)); // 源行
        for (int x = 0; x < w; ++x) // 逐像素
        {
            const int r = qRed(line[x]); // 红
            const int g = qGreen(line[x]); // 绿
            const int b = qBlue(line[x]); // 蓝
            if (sampleBits == 8) // 8 位
            {
                row[size_t(x) * 3 + 0] = uchar(r); // 红
                row[size_t(x) * 3 + 1] = uchar(g); // 绿
                row[size_t(x) * 3 + 2] = uchar(b); // 蓝
            }
            else // 16 位（把 8 位值扩展到 16 位）
            {
                const quint16 vr = quint16(r * 257); // 红 16 位
                const quint16 vg = quint16(g * 257); // 绿 16 位
                const quint16 vb = quint16(b * 257); // 蓝 16 位
                std::memcpy(&row[size_t(x) * 6 + 0], &vr, 2); // 写入红
                std::memcpy(&row[size_t(x) * 6 + 2], &vg, 2); // 写入绿
                std::memcpy(&row[size_t(x) * 6 + 4], &vb, 2); // 写入蓝
            }
        }
        if (file.write(reinterpret_cast<const char*>(row.data()), qint64(row.size())) != qint64(row.size())) // 写入
        {
            if (error)
                *error = file.errorString(); // 错误
            file.close(); // 关闭
            return false; // 失败
        }
    }
    file.close(); // 关闭
    return true; // 成功
}

// ------------------------------ EXIF ----------------------------------------

// 从 JPEG 数据中提取 APP1（Exif）段，返回含 FF E1 标记与长度的完整段
static QByteArray xuExtractExifSegment(const QByteArray& jpeg) // 提取
{
    if (jpeg.size() < 4 || quint8(jpeg[0]) != 0xFF || quint8(jpeg[1]) != 0xD8) // 非 JPEG
        return QByteArray(); // 空
    int pos = 2; // 当前偏移
    while (pos + 4 <= jpeg.size()) // 遍历标记
    {
        if (quint8(jpeg[pos]) != 0xFF) // 对齐到标记
        {
            ++pos; // 前进
            continue; // 下一个
        }
        const int marker = quint8(jpeg[pos + 1]); // 标记类型
        if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) // 无长度字段
        {
            pos += 2; // 跳过
            continue; // 下一个
        }
        if (marker == 0xDA || marker == 0xD9) // 扫描数据或结束
            break; // 结束
        const int len = (quint8(jpeg[pos + 2]) << 8) | quint8(jpeg[pos + 3]); // 段长度
        if (len < 2 || pos + 2 + len > jpeg.size()) // 非法长度
            break; // 结束
        if (marker == 0xE1) // APP1
        {
            const QByteArray seg = jpeg.mid(pos, 2 + len); // 截取整段
            if (seg.mid(4, 6) == QByteArray("Exif\0\0", 6)) // 是 EXIF
                return seg; // 返回
        }
        pos += 2 + len; // 跳过该段
    }
    return QByteArray(); // 未找到
}

// 把 EXIF 的 Orientation 改为 1（导出像素已按方向摆正）
static void xuNormalizeExifOrientation(QByteArray& seg) // 方向
{
    const int tiff = 4 + 6; // TIFF 头在段内的偏移（标记2+长度2+"Exif\0\0"6）
    if (seg.size() < tiff + 8) // 太短
        return; // 结束
    const QByteArray order = seg.mid(tiff, 2); // 字节序
    const bool little = order == QByteArray("II", 2); // 小端
    if (!little && order != QByteArray("MM", 2)) // 非法
        return; // 结束
    auto read16 = [&](int p) -> int
    {
        const int a = quint8(seg[p]); // 低字节
        const int b = quint8(seg[p + 1]); // 高字节
        return little ? (a | (b << 8)) : ((a << 8) | b); // 按字节序
    };
    auto read32 = [&](int p) -> quint32
    {
        const quint32 a = quint8(seg[p]); // 字节 0
        const quint32 b = quint8(seg[p + 1]); // 字节 1
        const quint32 c = quint8(seg[p + 2]); // 字节 2
        const quint32 d = quint8(seg[p + 3]); // 字节 3
        return little
                   ? (a | (b << 8) | (c << 16) | (d << 24)) // 小端
                   : ((a << 24) | (b << 16) | (c << 8) | d); // 大端
    };
    const quint32 ifd0 = read32(tiff + 4); // IFD0 偏移
    int p = tiff + int(ifd0); // IFD0 位置
    if (p < 0 || p + 2 > seg.size()) // 越界
        return; // 结束
    const int count = read16(p); // 条目数
    p += 2; // 移到第一个条目
    for (int i = 0; i < count; ++i, p += 12) // 逐条查找
    {
        if (p + 12 > seg.size()) // 越界
            return; // 结束
        if (read16(p) == 0x0112) // Orientation
        {
            if (little) // 小端：01 00
            {
                seg[p + 8] = char(1);
                seg[p + 9] = char(0);
            }
            else // 大端：00 01
            {
                seg[p + 8] = char(0);
                seg[p + 9] = char(1);
            }
            return; // 完成
        }
    }
}

// 把源文件的 EXIF 写入目标 JPEG
bool xuEmbedExif(const QString& targetPath, const QString& sourcePath, QString* error) // 嵌入
{
    if (sourcePath.isEmpty() || !QFileInfo::exists(sourcePath)) // 没有源文件
        return true; // 跳过
    const QString suffix = QFileInfo(targetPath).suffix().toLower(); // 目标格式
    if (suffix != QStringLiteral("jpg") && suffix != QStringLiteral("jpeg")) // 只有 JPEG 支持
        return true; // 跳过
    QFile source(sourcePath); // 源文件
    if (!source.open(QIODevice::ReadOnly)) // 打不开
        return true; // 跳过
    const QByteArray sourceData = source.readAll(); // 读取源数据
    source.close(); // 关闭
    QByteArray segment = xuExtractExifSegment(sourceData); // 取 EXIF
    if (segment.isEmpty()) // 没有 EXIF
        return true; // 跳过
    xuNormalizeExifOrientation(segment); // 方向归一
    QFile target(targetPath); // 目标文件
    if (!target.open(QIODevice::ReadWrite)) // 打开
    {
        if (error)
            *error = target.errorString(); // 错误
        return false; // 失败
    }
    const QByteArray data = target.readAll(); // 读取已写入的 JPEG
    if (data.size() < 2 || quint8(data[0]) != 0xFF || quint8(data[1]) != 0xD8) // 非 JPEG
    {
        target.close(); // 关闭
        return true; // 跳过
    }
    QByteArray merged; // 合并结果
    merged.reserve(data.size() + segment.size()); // 预留
    merged.append(data.left(2)); // SOI
    merged.append(segment); // EXIF
    merged.append(data.mid(2)); // 其余段
    target.resize(0); // 清空
    target.seek(0); // 回到开头
    const bool ok = target.write(merged) == merged.size(); // 写入
    if (!ok && error)
        *error = target.errorString(); // 错误
    target.close(); // 关闭
    return ok; // 返回
}

// 生成导出路径
QString xuBuildExportPath(const QString& directory, const QString& sourcePath,
                          const QString& pattern, const QString& filmName,
                          const QString& paperName, int index, const QString& extension)
{
    const QFileInfo info(sourcePath); // 源文件信息
    QString name = pattern.isEmpty() ? QStringLiteral("%name%_%film%") : pattern; // 模板
    name.replace(QStringLiteral("%name%"), info.completeBaseName()); // 原始文件名
    name.replace(QStringLiteral("%film%"), filmName.isEmpty() ? QStringLiteral("digital") : filmName); // 胶片
    name.replace(QStringLiteral("%paper%"), paperName.isEmpty() ? QStringLiteral("paper") : paperName); // 相纸
    name.replace(QStringLiteral("%date%"), QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd"))); // 日期
    name.replace(QStringLiteral("%index%"), QStringLiteral("%1").arg(index + 1, 3, 10, QLatin1Char('0'))); // 序号
    name.replace(QStringLiteral("%time%"), QDateTime::currentDateTime().toString(QStringLiteral("HHmmss"))); // 时间
    // 清理文件名中的非法字符
    static const QString illegal = QStringLiteral("\\/:*?\"<>|"); // 非法字符
    for (const QChar& ch : illegal) // 逐个替换
        name.replace(ch, QLatin1Char('_')); // 替换为下划线
    QDir dir(directory); // 目标目录
    dir.mkpath(directory); // 创建目录
    QString ext = extension; // 扩展名
    if (ext.startsWith(QLatin1Char('.'))) // 去掉前导点
        ext.remove(0, 1); // 删除
    return dir.filePath(name + QLatin1Char('.') + ext); // 返回完整路径
}

// 提取 RAW 嵌入预览
QImage xuExtractEmbeddedPreview(const QString& path, QString* error) // 嵌入预览
{
    QFile file(path); // 文件
    if (!file.open(QIODevice::ReadOnly)) // 打开
    {
        if (error)
            *error = file.errorString(); // 错误
        return QImage(); // 返回
    }
    const qint64 size = std::min<qint64>(file.size(), 256LL * 1024 * 1024); // 最多读 256MB
    const QByteArray data = file.read(size); // 读取数据
    file.close(); // 关闭
    QImage best; // 最佳预览
    int bestArea = 0; // 最大面积
    int position = 0; // 扫描位置
    while (position + 3 < data.size()) // 扫描 JPEG 标记
    {
        const int soi = data.indexOf(QByteArray("\xFF\xD8\xFF", 3), position); // 查找 SOI
        if (soi < 0) // 没有了
            break; // 结束
        const int eoi = data.indexOf(QByteArray("\xFF\xD9", 2), soi + 3); // 查找 EOI
        if (eoi < 0) // 没有结尾
            break; // 结束
        const QByteArray jpeg = data.mid(soi, eoi + 2 - soi); // 截取 JPEG
        QBuffer buffer; // 内存缓冲
        buffer.setData(jpeg); // 设置数据
        buffer.open(QIODevice::ReadOnly); // 打开
        QImageReader jpegReader(&buffer); // JPEG 读取器
        jpegReader.setAutoTransform(true); // 应用 EXIF 方向
        QImage candidate = jpegReader.read(); // 解码
        buffer.close(); // 关闭
        if (!candidate.isNull()) // 解码成功
        {
            const int area = candidate.width() * candidate.height(); // 面积
            if (area > bestArea) // 更大
            {
                bestArea = area; // 记录
                best = candidate; // 保存
            }
        }
        position = eoi + 2; // 继续扫描
    }
    if (best.isNull() && error) // 没找到
        *error = QStringLiteral("RAW 文件中未找到可用的 JPEG 预览"); // 错误
    return best; // 返回
}

// 缩略图
QImage xuMakeThumbnail(const QImage& source, int size) // 缩略图
{
    if (source.isNull() || size <= 0) // 参数非法
        return QImage(); // 返回空
    return XuImageOps::fitPreview(source, size); // 复用预览缩放
}

// ===================== 实现原文：src/xu_exif.cpp =====================
// -----------------------------------------------------------------------------
// xu_exif.cpp —— JPEG EXIF 解析实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QFile>      // 文件
#include <QFileInfo>  // 文件信息
#include <QByteArray> // 字节数组
#include <cmath>      // 数学
#include <vector>     // 动态数组

// 生成摘要
QString XuExifInfo::summary() const // 摘要
{
    QStringList parts; // 片段
    if (!make.isEmpty() || !model.isEmpty()) // 相机
        parts << (make + QLatin1Char(' ') + model).trimmed(); // 拼接
    if (!lens.isEmpty()) // 镜头
        parts << lens; // 加入
    if (!exposure.isEmpty()) // 快门
        parts << exposure; // 加入
    if (!aperture.isEmpty()) // 光圈
        parts << aperture; // 加入
    if (!iso.isEmpty()) // ISO
        parts << (QStringLiteral("ISO ") + iso); // 加入
    if (!focal.isEmpty()) // 焦距
        parts << focal; // 加入
    if (!dateTime.isEmpty()) // 时间
        parts << dateTime; // 加入
    return parts.join(QStringLiteral(" · ")); // 用点连接
}

// 读取 EXIF
XuExifInfo xuReadExif(const QString& path) // 读取
{
    XuExifInfo info; // 结果
    QFile file(path); // 文件
    if (!file.open(QIODevice::ReadOnly)) // 打开
        return info; // 失败返回
    const QByteArray data = file.read(std::min<qint64>(file.size(), 64LL * 1024 * 1024)); // 最多 64MB
    file.close(); // 关闭
    if (data.size() < 4 || uchar(data[0]) != 0xFF || uchar(data[1]) != 0xD8) // 不是 JPEG
        return info; // 返回
    // 找到 APP1 Exif 段
    int offset = 2; // 从 SOI 后开始
    int tiffStart = -1; // TIFF 头位置
    while (offset + 4 < data.size()) // 遍历段
    {
        if (uchar(data[offset]) != 0xFF) // 段标记
            break; // 结束
        const int marker = uchar(data[offset + 1]); // 标记
        if (marker == 0xD8 || marker == 0xD9) // 无长度段
        {
            offset += 2; // 前进
            continue; // 继续
        }
        if (marker == 0xDA) // 图像数据开始
            break; // 结束
        const int length = (uchar(data[offset + 2]) << 8) | uchar(data[offset + 3]); // 段长度
        if (length < 2 || offset + 2 + length > data.size()) // 非法
            break; // 结束
        if (marker == 0xE1 && length > 8) // APP1
        {
            const QByteArray header = data.mid(offset + 4, 6); // 头
            if (header == QByteArray("Exif\0\0", 6)) // 是 Exif
            {
                tiffStart = offset + 10; // TIFF 头位置
                break; // 找到
            }
        }
        offset += 2 + length; // 下一段
    }
    if (tiffStart < 0 || tiffStart + 8 > data.size()) // 没找到
        return info; // 返回空
    // 判断字节序
    const bool little = data[tiffStart] == 'I'; // II 为小端
    auto readU16 = [&](int pos) -> quint16
    {
        // 读 16 位
        const uchar a = uchar(data[pos]); // 字节 a
        const uchar b = uchar(data[pos + 1]); // 字节 b
        return little ? quint16(a | (b << 8)) : quint16((a << 8) | b); // 按字节序
    };
    auto readU32 = [&](int pos) -> quint32
    {
        // 读 32 位
        const quint32 a = uchar(data[pos]); // 字节 0
        const quint32 b = uchar(data[pos + 1]); // 字节 1
        const quint32 c = uchar(data[pos + 2]); // 字节 2
        const quint32 d = uchar(data[pos + 3]); // 字节 3
        return little
                   ? (a | (b << 8) | (c << 16) | (d << 24))
                   : ((a << 24) | (b << 16) | (c << 8) | d); // 按字节序组合
    };
    if (readU16(tiffStart + 2) != 42) // 魔数
        return info; // 不是 TIFF
    const quint32 ifd0 = readU32(tiffStart + 4); // IFD0 偏移
    // 读取一个 IFD 里的条目
    struct Entry
    {
        quint16 tag;
        quint16 type;
        quint32 count;
        quint32 value;
        int valuePos;
        int entryPos;
    };
    auto readIfd = [&](quint32 ifdOffset, std::vector<Entry>& entries)
    {
        // 读取 IFD
        const int base = tiffStart + int(ifdOffset); // 绝对位置
        if (base < 0 || base + 2 > data.size()) // 越界
            return; // 返回
        const quint16 count = readU16(base); // 条目数
        for (int i = 0; i < count; ++i) // 遍历条目
        {
            const int pos = base + 2 + i * 12; // 条目录位置
            if (pos + 12 > data.size()) // 越界
                break; // 结束
            Entry e; // 条目
            e.tag = readU16(pos); // 标签
            e.type = readU16(pos + 2); // 类型
            e.count = readU32(pos + 4); // 数量
            e.value = readU32(pos + 8); // 值/偏移
            e.valuePos = int(e.value); // 值偏移（相对 TIFF 头）
            e.entryPos = pos; // 条目录位置（用于内联值）
            entries.push_back(e); // 加入
        }
    };
    std::vector<Entry> entries; // IFD0 条目
    readIfd(ifd0, entries); // 读取
    auto stringValue = [&](const Entry& e) -> QString
    {
        // 读 ASCII
        if (e.count == 0) // 空字符串
            return QString(); // 返回空
        int pos = 0; // 数据位置
        if (e.count <= 4) // 内联在条目里
            pos = e.entryPos + 8; // 条目值字段
        else // 使用偏移
            pos = tiffStart + e.valuePos; // 偏移位置
        if (pos < 0 || pos + int(e.count) > data.size()) // 越界
            return QString(); // 返回空
        return QString::fromUtf8(data.mid(pos, int(e.count)).constData()).trimmed(); // 转换
    };
    auto rationalValue = [&](const Entry& e, bool& ok) -> double
    {
        // 读有理数
        ok = false; // 默认失败
        const int pos = (e.count == 1) ? (tiffStart + int(e.value)) : (tiffStart + e.valuePos); // 位置
        if (pos < 0 || pos + 8 > data.size()) // 越界
            return 0.0; // 返回
        const quint32 num = readU32(pos); // 分子
        const quint32 den = readU32(pos + 4); // 分母
        if (den == 0) // 分母为 0
            return 0.0; // 返回
        ok = true; // 成功
        return double(num) / double(den); // 计算
    };
    quint32 exifIfd = 0; // Exif 子 IFD
    for (const Entry& e : entries) // 遍历 IFD0
    {
        switch (e.tag) // 按标签
        {
        case 0x010F:
            info.make = stringValue(e);
            break; // 厂商
        case 0x0110:
            info.model = stringValue(e);
            break; // 型号
        case 0x0112:
            info.orientation = int(e.value);
            break; // 方向
        case 0x0131:
            info.software = stringValue(e);
            break; // 软件
        case 0x0132:
            info.dateTime = stringValue(e);
            break; // 时间
        case 0x8769:
            exifIfd = e.value;
            break; // Exif 子 IFD
        default:
            break; // 其它忽略
        }
    }
    if (exifIfd != 0) // 读取 Exif 子 IFD
    {
        std::vector<Entry> exifEntries; // 子条目
        readIfd(exifIfd, exifEntries); // 读取
        for (const Entry& e : exifEntries) // 遍历
        {
            bool ok = false; // 有理数状态
            switch (e.tag) // 标签
            {
            case 0x829A: // 快门
                {
                    const double v = rationalValue(e, ok); // 读取
                    if (ok)
                        info.exposure = (v >= 1.0)
                                            ? QStringLiteral("%1 s").arg(v, 0, 'g', 3)
                                            : QStringLiteral("1/%1 s").arg(std::lround(1.0 / std::max(1e-6, v))); // 格式化
                    break; // 结束
                }
            case 0x829D: // 光圈
                {
                    const double v = rationalValue(e, ok); // 读取
                    if (ok)
                        info.aperture = QStringLiteral("f/%1").arg(v, 0, 'f', 1); // 格式化
                    break; // 结束
                }
            case 0x8827: // ISO
                info.iso = QString::number(e.value); // 直接数值
                break; // 结束
            case 0x920A: // 焦距
                {
                    const double v = rationalValue(e, ok); // 读取
                    if (ok)
                        info.focal = QStringLiteral("%1 mm").arg(v, 0, 'f', 0); // 格式化
                    break; // 结束
                }
            case 0x9003: // 拍摄时间
                info.dateTime = stringValue(e); // 字符串
                break; // 结束
            case 0xA434: // 镜头
                info.lens = stringValue(e); // 字符串
                break; // 结束
            default:
                break; // 其它忽略
            }
        }
    }
    return info; // 返回结果
}

// ===================== 实现原文：src/xu_settings.cpp =====================
// -----------------------------------------------------------------------------
// xu_settings.cpp —— 设置持久化实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QFileInfo> // 文件信息

// 全局设置对象
QSettings& xuSettings() // 设置对象
{
    static QSettings settings; // 静态实例（构造一次）
    return settings; // 返回引用
}

// 读整数
int xuSettingInt(const char* key, int defaultValue) // 读整数
{
    return xuSettings().value(QLatin1String(key), defaultValue).toInt(); // 带默认值
}

// 读布尔
bool xuSettingBool(const char* key, bool defaultValue) // 读布尔
{
    return xuSettings().value(QLatin1String(key), defaultValue).toBool(); // 带默认值
}

// 读字符串
QString xuSettingString(const char* key, const QString& defaultValue) // 读字符串
{
    return xuSettings().value(QLatin1String(key), defaultValue).toString(); // 带默认值
}

// 写设置
void xuSetSetting(const char* key, const QVariant& value) // 写设置
{
    xuSettings().setValue(QLatin1String(key), value); // 直接写入
}

// 读取最近文件
QStringList xuRecentFiles() // 最近文件
{
    return xuSettings().value(QLatin1String(XuKeys::RecentFiles)).toStringList(); // 读取列表
}

// 添加最近文件
void xuAddRecentFile(const QString& path, int maxCount) // 添加
{
    if (path.isEmpty()) // 空路径
        return; // 返回
    QStringList list = xuRecentFiles(); // 当前列表
    list.removeAll(path); // 去重
    list.prepend(path); // 放到最前
    while (list.size() > maxCount) // 限制数量
        list.removeLast(); // 删除最旧
    xuSettings().setValue(QLatin1String(XuKeys::RecentFiles), list); // 写回
}

// 清空最近文件
void xuClearRecentFiles() // 清空
{
    xuSettings().remove(QLatin1String(XuKeys::RecentFiles)); // 删除键
}

// ===================== 实现原文：src/xu_presets.cpp =====================
// -----------------------------------------------------------------------------
// xu_presets.cpp —— 预设实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QDir>           // 目录
#include <QFile>          // 文件
#include <QFileInfo>      // 文件信息
#include <QJsonDocument>  // JSON
#include <QJsonObject>    // JSON 对象
#include <QStandardPaths> // 标准路径

// 预设目录
QString xuPresetDirectory() // 目录
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); // 应用数据目录
    const QString dir = base + QStringLiteral("/presets"); // 预设子目录
    QDir().mkpath(dir); // 自动创建
    return dir; // 返回
}

// 内置预设
QVector<XuPreset> xuBuiltinPresets() // 内置
{
    QVector<XuPreset> list; // 结果
    // 1. 自然通透
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("自然通透"); // 名称
        p.builtin = true; // 内置
        p.params.exposure = 0.15; // 轻微提亮
        p.params.contrast = 12.0; // 轻对比
        p.params.highlights = -18.0; // 压高光
        p.params.shadows = 22.0; // 提阴影
        p.params.saturation = 6.0; // 轻饱和
        p.params.vibrance = 18.0; // 自然饱和
        p.params.clarity = 10.0; // 清晰度
        p.params.sharpenAmount = 35.0; // 锐化
        p.params.denoiseLuma = 10.0; // 轻降噪
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 12.0; // 轻暗角
        list.push_back(p); // 加入
    }
    // 2. 电影青橙
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("电影青橙"); // 名称
        p.builtin = true; // 内置
        p.params.contrast = 18.0; // 对比
        p.params.highlights = -25.0; // 高光
        p.params.shadows = 18.0; // 阴影
        p.params.saturation = -8.0; // 降饱和
        p.params.colorBalanceShadow[2] = 14.0; // 阴影加蓝
        p.params.colorBalanceShadow[1] = 4.0; // 阴影加绿
        p.params.colorBalanceHigh[0] = 12.0; // 高光加红
        p.params.colorBalanceHigh[1] = 4.0; // 高光加绿
        p.params.splitToneEnabled = true; // 分离色调
        p.params.splitShadowHue = 200.0; // 青
        p.params.splitShadowSat = 22.0; // 强度
        p.params.splitHighlightHue = 35.0; // 橙
        p.params.splitHighlightSat = 18.0; // 强度
        p.params.filmStock = QStringLiteral("kodak_portra_400"); // 胶片
        p.params.filmStrength = 0.6; // 胶片强度
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 14.0; // 颗粒量
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 22.0; // 强度
        list.push_back(p); // 加入
    }
    // 3. 黑白经典
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("黑白经典"); // 名称
        p.builtin = true; // 内置
        p.params.saturation = -100.0; // 完全去色
        p.params.contrast = 26.0; // 强对比
        p.params.highlights = -20.0; // 高光
        p.params.shadows = 14.0; // 阴影
        p.params.clarity = 22.0; // 清晰
        p.params.filmStock = QStringLiteral("kodak_trix_400"); // Tri-X
        p.params.filmStrength = 0.85; // 强度
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 30.0; // 颗粒量
        p.params.grainSize = 1.2; // 颗粒大小
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 28.0; // 强度
        list.push_back(p); // 加入
    }
    // 4. 暖阳胶片
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("暖阳胶片"); // 名称
        p.builtin = true; // 内置
        p.params.temperature = 5600.0; // 暖
        p.params.tint = 6.0; // 微洋红
        p.params.exposure = 0.25; // 提亮
        p.params.contrast = 10.0; // 对比
        p.params.saturation = 10.0; // 饱和
        p.params.filmStock = QStringLiteral("kodak_gold_200"); // Gold 200
        p.params.filmStrength = 0.9; // 强度
        p.params.halationEnabled = true; // 光晕
        p.params.halationAmount = 26.0; // 光晕量
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 20.0; // 颗粒量
        p.params.glareEnabled = true; // 眩光
        p.params.glareAmount = 12.0; // 眩光量
        list.push_back(p); // 加入
    }
    // 5. 冷调风光
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("冷调风光"); // 名称
        p.builtin = true; // 内置
        p.params.temperature = 7200.0; // 冷
        p.params.contrast = 20.0; // 对比
        p.params.highlights = -30.0; // 高光
        p.params.shadows = 26.0; // 阴影
        p.params.vibrance = 24.0; // 自然饱和
        p.params.clarity = 26.0; // 清晰
        p.params.dehaze = 18.0; // 去雾
        p.params.filmStock = QStringLiteral("fujifilm_velvia_50"); // Velvia
        p.params.filmStrength = 0.55; // 强度
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 16.0; // 强度
        list.push_back(p); // 加入
    }
    // 6. 高对比街拍
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("高对比街拍"); // 名称
        p.builtin = true; // 内置
        p.params.contrast = 34.0; // 强对比
        p.params.highlights = -35.0; // 压高光
        p.params.shadows = 10.0; // 阴影
        p.params.blacks = -25.0; // 压黑
        p.params.clarity = 30.0; // 清晰
        p.params.saturation = -5.0; // 微降饱和
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 22.0; // 颗粒量
        p.params.filmStock = QStringLiteral("cinestill_800t"); // Cinestill
        p.params.filmStrength = 0.4; // 强度
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 30.0; // 强度
        list.push_back(p); // 加入
    }
    // 7. 柔光人像
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("柔光人像"); // 名称
        p.builtin = true; // 内置
        p.params.exposure = 0.2; // 提亮
        p.params.highlights = -12.0; // 高光
        p.params.shadows = 16.0; // 阴影
        p.params.vibrance = 10.0; // 自然饱和
        p.params.clarity = -8.0; // 柔化
        p.params.diffusionEnabled = true; // 柔光镜
        p.params.diffusionType = 0; // 黑柔
        p.params.diffusionStrength = 28.0; // 强度
        p.params.filmStock = QStringLiteral("kodak_portra_400"); // Portra
        p.params.filmStrength = 0.75; // 强度
        p.params.faceEnhance = true; // 人脸增强（CV 开关打开时生效）
        list.push_back(p); // 加入
    }
    // 8. 赛博霓虹
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("赛博霓虹"); // 名称
        p.builtin = true; // 内置
        p.params.contrast = 22.0; // 对比
        p.params.saturation = 30.0; // 高饱和
        p.params.vibrance = 20.0; // 自然饱和
        p.params.colorBalanceShadow[0] = 10.0; // 阴影加红
        p.params.colorBalanceShadow[2] = 25.0; // 阴影加蓝
        p.params.colorBalanceHigh[2] = 15.0; // 高光加蓝
        p.params.splitToneEnabled = true; // 分离色调
        p.params.splitShadowHue = 280.0; // 紫
        p.params.splitShadowSat = 30.0; // 强度
        p.params.splitHighlightHue = 190.0; // 青
        p.params.splitHighlightSat = 25.0; // 强度
        p.params.glareEnabled = true; // 辉光
        p.params.glareAmount = 30.0; // 强度
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 18.0; // 颗粒
        list.push_back(p); // 加入
    }
    return list; // 返回
}

// 全部预设
QVector<XuPreset> xuAllPresets() // 全部
{
    QVector<XuPreset> list = xuBuiltinPresets(); // 先放内置
    const QDir dir(xuPresetDirectory()); // 用户目录
    const QStringList files = dir.entryList(QStringList() << QStringLiteral("*.json"), QDir::Files); // 文件
    for (const QString& file : files) // 遍历用户预设
    {
        QFile f(dir.filePath(file)); // 文件
        if (!f.open(QIODevice::ReadOnly)) // 打开
            continue; // 跳过
        const QJsonDocument document = QJsonDocument::fromJson(f.readAll()); // 解析
        f.close(); // 关闭
        if (!document.isObject()) // 非对象
            continue; // 跳过
        const QJsonObject object = document.object(); // 对象
        XuPreset p; // 预设
        p.name = object.value(QStringLiteral("name")).toString(QFileInfo(file).completeBaseName()); // 名称
        p.builtin = false; // 用户预设
        p.params.fromJson(object.value(QStringLiteral("params")).toObject()); // 参数
        // 同名覆盖内置
        bool replaced = false; // 是否替换
        for (int i = 0; i < list.size(); ++i) // 查找同名
        {
            if (list[i].name == p.name) // 找到
            {
                list[i] = p; // 覆盖
                replaced = true; // 标记
                break; // 结束
            }
        }
        if (!replaced) // 没找到
            list.push_back(p); // 追加
    }
    return list; // 返回
}

// 名称列表
QStringList xuPresetNames() // 名称
{
    QStringList names; // 结果
    for (const XuPreset& p : xuAllPresets()) // 遍历
        names << p.name; // 加入名称
    return names; // 返回
}

// 按名称取
XuParams xuPresetByName(const QString& name, bool* found) // 查找
{
    for (const XuPreset& p : xuAllPresets()) // 遍历
    {
        if (p.name == name) // 匹配
        {
            if (found)
                *found = true; // 标记
            return p.params; // 返回参数
        }
    }
    if (found)
        *found = false; // 未找到
    return XuParams(); // 返回默认
}

// 保存用户预设
bool xuSavePreset(const QString& name, const XuParams& params, QString* error) // 保存
{
    if (name.trimmed().isEmpty()) // 名称为空
    {
        if (error)
            *error = QStringLiteral("预设名称不能为空"); // 错误
        return false; // 失败
    }
    QString safe = name.trimmed(); // 安全名称
    static const QString illegal = QStringLiteral("\\/:*?\"<>|"); // 非法字符
    for (const QChar& ch : illegal) // 替换
        safe.replace(ch, QLatin1Char('_')); // 下划线
    QJsonObject object; // JSON 对象
    object.insert(QStringLiteral("name"), name.trimmed()); // 名称
    object.insert(QStringLiteral("author"), QStringLiteral("徐某")); // 作者署名
    object.insert(QStringLiteral("version"), 1); // 版本
    object.insert(QStringLiteral("params"), params.toJson()); // 参数
    QFile file(QDir(xuPresetDirectory()).filePath(safe + QStringLiteral(".json"))); // 文件
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) // 打开
    {
        if (error)
            *error = file.errorString(); // 错误
        return false; // 失败
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)); // 写入
    file.close(); // 关闭
    return true; // 成功
}

// 删除用户预设
bool xuDeletePreset(const QString& name, QString* error) // 删除
{
    for (const XuPreset& p : xuBuiltinPresets()) // 遍历内置
    {
        if (p.name == name) // 是内置
        {
            if (error)
                *error = QStringLiteral("内置预设不可删除"); // 错误
            return false; // 失败
        }
    }
    QString safe = name; // 安全名称
    static const QString illegal = QStringLiteral("\\/:*?\"<>|"); // 非法字符
    for (const QChar& ch : illegal) // 替换
        safe.replace(ch, QLatin1Char('_')); // 下划线
    const QString path = QDir(xuPresetDirectory()).filePath(safe + QStringLiteral(".json")); // 路径
    if (!QFile::exists(path)) // 不存在
    {
        if (error)
            *error = QStringLiteral("找不到该预设"); // 错误
        return false; // 失败
    }
    return QFile::remove(path); // 删除
}

// 导出预设文件
bool xuExportPresetFile(const QString& name, const XuParams& params, const QString& path, QString* error)
{
    QJsonObject object; // 对象
    object.insert(QStringLiteral("name"), name); // 名称
    object.insert(QStringLiteral("author"), QStringLiteral("徐某")); // 作者
    object.insert(QStringLiteral("params"), params.toJson()); // 参数
    QFile file(path); // 文件
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) // 打开
    {
        if (error)
            *error = file.errorString(); // 错误
        return false; // 失败
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)); // 写入
    file.close(); // 关闭
    return true; // 成功
}

// 导入预设文件
bool xuImportPresetFile(const QString& path, QString& name, XuParams& params, QString* error)
{
    QFile file(path); // 文件
    if (!file.open(QIODevice::ReadOnly)) // 打开
    {
        if (error)
            *error = file.errorString(); // 错误
        return false; // 失败
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll()); // 解析
    file.close(); // 关闭
    if (!document.isObject()) // 非法 JSON
    {
        if (error)
            *error = QStringLiteral("预设文件格式不正确"); // 错误
        return false; // 失败
    }
    const QJsonObject object = document.object(); // 对象
    name = object.value(QStringLiteral("name")).toString(QFileInfo(path).completeBaseName()); // 名称
    params = XuParams(); // 先重置
    params.fromJson(object.value(QStringLiteral("params")).toObject()); // 读取参数
    return true; // 成功
}

// ===================== 实现原文：src/xu_glass.cpp =====================
// -----------------------------------------------------------------------------
// xu_glass.cpp —— DWM 玻璃效果实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QLinearGradient> // 线性渐变
#include <QPainter>        // 绘制
#include <QPainterPath>    // 路径

#ifdef Q_OS_WIN      // 仅 Windows
#ifndef NOMINMAX     // 防止 min/max 宏
#define NOMINMAX     // 定义
#endif               // 结束
#include <windows.h> // Win32
#include <dwmapi.h>  // DWM
#endif               // 结束

// 未文档化的 SetWindowCompositionAttribute 声明
#ifdef Q_OS_WIN // Windows 下
namespace // 匿名
{
    // 强调策略结构（与系统 ABI 对应）
    struct AccentPolicy // 强调策略
    {
        int state; // 状态
        int flags; // 标志
        DWORD gradientColor; // 渐变颜色（AABBGGRR）
        int animationId; // 动画 id
    };

    // 组合数据
    struct CompositionData // 组合数据
    {
        int attribute; // 属性
        void* data; // 数据指针
        SIZE_T size; // 大小
    };

    // 函数指针类型
    using SetWindowCompositionAttributeFn = BOOL(WINAPI*)(HWND, CompositionData*); // 函数类型

    // 动态取函数地址
    SetWindowCompositionAttributeFn compositionFunction() // 获取函数
    {
        static SetWindowCompositionAttributeFn fn = // 静态缓存
            reinterpret_cast<SetWindowCompositionAttributeFn>(
                reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"),
                                                       "SetWindowCompositionAttribute"))); // 查找
        return fn; // 返回
    }
}
#endif // 结束 Windows

namespace XuGlass // 命名空间
{
    // 应用模糊
    void applyBlur(QWidget* window, const QColor& tint, bool enabled, bool dark) // 应用
    {
        if (!window) // 空指针
            return; // 返回
#ifdef Q_OS_WIN                                                    // Windows
        const HWND hwnd = reinterpret_cast<HWND>(window->winId()); // 窗口句柄
        if (!hwnd) // 无效
            return; // 返回
        if (!enabled) // 关闭模糊
        {
            AccentPolicy policy{0, 0, 0, 0}; // 状态 0 = 关闭
            CompositionData data{19, &policy, sizeof(policy)}; // WCA_ACCENT_POLICY
            if (compositionFunction()) // 有函数
                compositionFunction()(hwnd, &data); // 调用
            return; // 结束
        }
        // Win11：先尝试系统背景材质（3 = 亚克力/transient）
        int backdrop = 3; // 亚克力
        DwmSetWindowAttribute(hwnd, 38, &backdrop, sizeof(backdrop)); // 设置
        // 扩展边框到客户区，玻璃才能覆盖整个窗口
        MARGINS margins = {-1, -1, -1, -1}; // 全窗口
        DwmExtendFrameIntoClientArea(hwnd, &margins); // 调用
        // 设置深色标题栏
        BOOL darkMode = dark ? TRUE : FALSE; // 深色
        DwmSetWindowAttribute(hwnd, 20, &darkMode, sizeof(darkMode)); // 设置
        // 无论系统背景材质是否成功，都再叠一层传统亚克力策略：
        // 某些 Win11 机器关闭了“透明效果”，系统背景材质不会模糊，而这条路径仍能生效。
        AccentPolicy policy; // 策略
        policy.state = 4; // ACCENT_ENABLE_ACRYLICBLURBEHIND
        policy.flags = 2; // 允许颜色
        // 系统颜色格式为 0xAABBGGRR
        policy.gradientColor = (DWORD(tint.alpha()) << 24) | (DWORD(tint.blue()) << 16) | (DWORD(tint.green()) << 8) |
            DWORD(tint.red()); // 拼色
        policy.animationId = 0; // 无动画
        CompositionData data{19, &policy, sizeof(policy)}; // 数据
        if (compositionFunction()) // 有函数
            compositionFunction()(hwnd, &data); // 应用
        if (!compositionFunction()) // 没有函数
        {
            // 最后回退：老式模糊
            DWM_BLURBEHIND blur; // 模糊结构
            blur.dwFlags = DWM_BB_ENABLE; // 启用
            blur.fEnable = TRUE; // 打开
            blur.hRgnBlur = nullptr; // 全窗口
            blur.fTransitionOnMaximized = FALSE; // 不处理最大化
            DwmEnableBlurBehindWindow(hwnd, &blur); // 应用
        }
        // 设置窗口圆角（Win11）
        int corner = 2; // DWMWCP_ROUND
        DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner)); // 设置
#else                                                             // 非 Windows
        Q_UNUSED(tint) // 未使用
        Q_UNUSED(dark) // 未使用
#endif                                                            // 结束
    }

    // 圆角
    void applyRoundedCorners(QWidget* window) // 圆角
    {
#ifdef Q_OS_WIN                                                    // Windows
        if (!window) // 空
            return; // 返回
        const HWND hwnd = reinterpret_cast<HWND>(window->winId()); // 句柄
        int corner = 2; // 圆角
        DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner)); // 设置
#else                                                              // 非 Windows
        Q_UNUSED(window) // 未使用
#endif                                                             // 结束
    }

    // 深色标题栏
    void setDarkTitleBar(QWidget* window, bool dark) // 深色标题栏
    {
#ifdef Q_OS_WIN                                                    // Windows
        if (!window) // 空
            return; // 返回
        const HWND hwnd = reinterpret_cast<HWND>(window->winId()); // 句柄
        BOOL value = dark ? TRUE : FALSE; // 值
        DwmSetWindowAttribute(hwnd, 20, &value, sizeof(value)); // 设置
#else                                                              // 非 Windows
        Q_UNUSED(window) // 未使用
        Q_UNUSED(dark) // 未使用
#endif                                                             // 结束
    }

    // 去系统边框
    void removeSystemBorder(QWidget* window) // 去边框
    {
#ifdef Q_OS_WIN                                                    // Windows
        if (!window) // 空
            return; // 返回
        const HWND hwnd = reinterpret_cast<HWND>(window->winId()); // 句柄
        int border = 0; // 无边框颜色
        DwmSetWindowAttribute(hwnd, 34, &border, sizeof(border)); // DWMWA_BORDER_COLOR
#else                                                              // 非 Windows
        Q_UNUSED(window) // 未使用
#endif                                                             // 结束
    }

    // 绘制玻璃层
    void paintGlass(QWidget* widget, const QColor& panel, const QColor& border, int radius) // 绘制
    {
        if (!widget) // 空
            return; // 返回
        QPainter painter(widget); // 画笔
        painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
        QPainterPath path; // 路径
        const QRectF frame = QRectF(widget->rect()).adjusted(0.5, 0.5, -0.5, -0.5); // 内缩半像素
        path.addRoundedRect(frame, radius, radius); // 圆角矩形
        painter.fillPath(path, panel); // 半透明底色
        // 顶部高光
        QLinearGradient gradient(frame.topLeft(), frame.bottomLeft()); // 垂直渐变
        gradient.setColorAt(0.0, QColor(255, 255, 255, 40)); // 顶部亮
        gradient.setColorAt(0.35, QColor(255, 255, 255, 6)); // 中上部
        gradient.setColorAt(1.0, QColor(0, 0, 0, 10)); // 底部微暗
        painter.fillPath(path, gradient); // 填充
        painter.setPen(QPen(border, 1.0)); // 描边
        painter.drawPath(path); // 画描边
    }
}

// ===================== 实现原文：src/xu_theme.cpp =====================
// -----------------------------------------------------------------------------
// xu_theme.cpp —— 主题定义与样式表生成
// 作者：徐某
// 说明：配色与控件样式对齐“任务9”的透明玻璃风格：窗口本身完全透明，由系统
//       DWM 模糊桌面作为背景，面板、按钮、输入框只铺一层很淡的半透明玻璃。
// -----------------------------------------------------------------------------

// CSS 颜色：把 QColor 转成 rgba(...)
QString xuCssColor(const QColor& color) // CSS 颜色
{
    return QStringLiteral("rgba(%1, %2, %3, %4%)") // 模板
           .arg(color.red()) // 红
           .arg(color.green()) // 绿
           .arg(color.blue()) // 蓝
           .arg(color.alpha() * 100 / 255); // 不透明度百分比
}

// 构造一个主题（辅助函数）
static XuTheme makeTheme(int id, const QString& zh, const QString& en, bool dark,
                         const QColor& text, const QColor& sub, const QColor& accent,
                         const QColor& panel, const QColor& border,
                         const QColor& well, const QColor& wellBorder,
                         const QColor& input, const QColor& button,
                         const QColor& dialog, const QColor& blur) // 构造主题
{
    XuTheme t; // 结果
    t.id = id; // 序号
    t.nameZh = zh; // 中文名
    t.nameEn = en; // 英文名
    t.dark = dark; // 深浅
    t.text = text; // 主文字
    t.subText = sub; // 次文字
    t.titleText = text; // 标题
    t.accent = accent; // 强调
    t.accentSoft = QColor(accent.red(), accent.green(), accent.blue(), 65); // 柔和强调
    t.panel = panel; // 面板
    t.panelBorder = border; // 描边
    t.well = well; // 凹槽
    t.wellBorder = wellBorder; // 凹槽描边
    t.input = input; // 输入
    t.inputBorder = wellBorder; // 输入描边
    t.dialog = dialog; // 对话框
    t.button = button; // 按钮
    t.buttonHover = QColor(std::min(255, button.red() + 20), std::min(255, button.green() + 20),
                           std::min(255, button.blue() + 20), std::min(255, button.alpha() + 28)); // 悬停
    t.buttonBorder = border; // 按钮描边
    t.menu = QColor(panel.red(), panel.green(), panel.blue(), dark ? 232 : 244); // 菜单
    t.status = QColor(panel.red(), panel.green(), panel.blue(), dark ? 150 : 60); // 状态栏
    t.scroll = QColor(border.red(), border.green(), border.blue(), dark ? 130 : 110); // 滚动条
    t.blurTint = blur; // 模糊染色
    return t; // 返回
}

// 主题列表：前 3 套与任务9完全一致的玻璃配色，后面几套为同风格的变体
const std::vector<XuTheme>& xuThemes() // 主题列表
{
    static std::vector<XuTheme> list; // 静态列表
    if (!list.empty()) // 已初始化
        return list; // 返回
    // 0. 透明模糊浅色（对应任务9 GlassLight）
    list.push_back(makeTheme(0, QStringLiteral("透明浅玻璃"), QStringLiteral("Glass Light"), false,
                             QColor(32, 44, 60), QColor(84, 102, 124), QColor(80, 132, 204),
                             QColor(255, 255, 255, 60), QColor(255, 255, 255, 130),
                             QColor(255, 255, 255, 40), QColor(255, 255, 255, 110),
                             QColor(255, 255, 255, 140), QColor(255, 255, 255, 80),
                             QColor(255, 255, 255, 226), QColor(246, 249, 253, 88))); // 浅色玻璃
    // 1. 透明模糊深色（对应任务9 GlassDark）
    list.push_back(makeTheme(1, QStringLiteral("午夜深玻璃"), QStringLiteral("Glass Dark"), true,
                             QColor(232, 240, 250), QColor(160, 178, 200), QColor(110, 168, 240),
                             QColor(18, 26, 38, 90), QColor(255, 255, 255, 45),
                             QColor(8, 13, 20, 70), QColor(255, 255, 255, 35),
                             QColor(12, 18, 28, 140), QColor(50, 68, 92, 110),
                             QColor(22, 30, 43, 222), QColor(22, 30, 43, 130))); // 深色玻璃
    // 2. 透明模糊简约浅色（对应任务9 SimpleLight）
    list.push_back(makeTheme(2, QStringLiteral("简约浅玻璃"), QStringLiteral("Simple Light"), false,
                             QColor(33, 45, 58), QColor(96, 110, 128), QColor(70, 125, 200),
                             QColor(255, 255, 255, 50), QColor(255, 255, 255, 110),
                             QColor(255, 255, 255, 35), QColor(255, 255, 255, 90),
                             QColor(255, 255, 255, 130), QColor(255, 255, 255, 70),
                             QColor(250, 252, 255, 228), QColor(246, 248, 252, 80))); // 简约浅色
    // 3. 玫瑰晨光（浅色暖调）
    list.push_back(makeTheme(3, QStringLiteral("玫瑰晨光"), QStringLiteral("Rose Light"), false,
                             QColor(52, 34, 40), QColor(122, 92, 104), QColor(214, 112, 132),
                             QColor(255, 244, 246, 62), QColor(255, 255, 255, 132),
                             QColor(255, 255, 255, 42), QColor(255, 255, 255, 108),
                             QColor(255, 255, 255, 142), QColor(255, 255, 255, 82),
                             QColor(255, 248, 250, 228), QColor(255, 246, 248, 76))); // 玫瑰
    // 4. 森林翡翠（深色绿调）
    list.push_back(makeTheme(4, QStringLiteral("森林翡翠"), QStringLiteral("Emerald"), true,
                             QColor(232, 248, 240), QColor(160, 196, 180), QColor(46, 196, 138),
                             QColor(14, 34, 28, 96), QColor(120, 230, 190, 50),
                             QColor(8, 24, 20, 74), QColor(120, 230, 190, 38),
                             QColor(10, 28, 22, 145), QColor(38, 82, 66, 120),
                             QColor(16, 38, 32, 224), QColor(16, 38, 32, 122))); // 绿色
    // 5. 极简纯白（接近不透明）
    list.push_back(makeTheme(5, QStringLiteral("极简纯白"), QStringLiteral("Minimal White"), false,
                             QColor(32, 36, 42), QColor(96, 104, 116), QColor(0, 122, 204),
                             QColor(250, 250, 252, 242), QColor(0, 0, 0, 34),
                             QColor(242, 244, 248, 255), QColor(0, 0, 0, 26),
                             QColor(255, 255, 255, 255), QColor(238, 240, 244, 255),
                             QColor(250, 250, 252, 250), QColor(250, 250, 252, 230))); // 纯白
    // 6. 极简深空（接近不透明深色）
    list.push_back(makeTheme(6, QStringLiteral("极简深空"), QStringLiteral("Minimal Dark"), true,
                             QColor(230, 234, 240), QColor(150, 158, 170), QColor(90, 160, 255),
                             QColor(28, 30, 34, 246), QColor(255, 255, 255, 26),
                             QColor(20, 22, 26, 255), QColor(255, 255, 255, 22),
                             QColor(24, 26, 30, 255), QColor(40, 44, 50, 255),
                             QColor(28, 30, 34, 248), QColor(24, 26, 30, 235))); // 深空
    return list; // 返回
}

// 取主题
const XuTheme& xuThemeAt(int index) // 取主题
{
    const std::vector<XuTheme>& list = xuThemes(); // 列表
    if (index < 0 || index >= int(list.size())) // 越界
        return list.front(); // 返回第一个
    return list[size_t(index)]; // 返回指定
}

// 生成样式表
QString xuBuildStyleSheet(const XuTheme& theme, int glassOpacity) // 样式表
{
    const int alpha = xuClampInt(glassOpacity, 15, 100); // 玻璃强度
    // 面板/按钮/凹槽允许非常透明，真正的可读性由 DWM 模糊与文字颜色保证
    QColor panel = theme.panel; // 面板颜色
    panel.setAlpha(xuClampInt(theme.panel.alpha() * alpha / 100, 28, 255)); // 按设置缩放
    QColor button = theme.button; // 按钮
    button.setAlpha(xuClampInt(theme.button.alpha() * alpha / 100, 36, 255)); // 按设置缩放
    QColor well = theme.well; // 凹槽
    well.setAlpha(xuClampInt(theme.well.alpha() * alpha / 100, 22, 255)); // 按设置缩放
    QColor wellBorder = theme.wellBorder; // 凹槽描边
    wellBorder.setAlpha(xuClampInt(theme.wellBorder.alpha() * alpha / 100, 40, 255)); // 描边保持可见
    QColor input = theme.input; // 输入框
    input.setAlpha(xuClampInt(theme.input.alpha() * alpha / 100, 120, 255)); // 保证可读
    const QColor menu = theme.menu; // 菜单保持较实
    QColor dialog = theme.dialog; // 对话框底色
    dialog.setAlpha(255); // 对话框完全不透明，避免半透明残影
    const QString radius = QString::number(theme.radius); // 圆角
    QString qss; // 结果
    // ------------------------------ 全局 -------------------------------------
    qss += QStringLiteral("QWidget { color: %1; font-family: 'Microsoft YaHei UI','Segoe UI'; font-size: 12px; }").arg(
        xuCssColor(theme.text));
    qss += QStringLiteral("QMainWindow { background: transparent; }");
    qss += QStringLiteral("QDialog { background-color: %1; border: 1px solid %2; border-radius: 10px; }").arg(
        xuCssColor(dialog), xuCssColor(theme.panelBorder));
    qss += QStringLiteral(
            "QToolTip { background: %1; color: %2; border: 1px solid %3; border-radius: 6px; padding: 4px 6px; }")
        .arg(xuCssColor(menu), xuCssColor(theme.text), xuCssColor(theme.panelBorder));
    // ------------------------------ 容器 -------------------------------------
    qss += QStringLiteral(
            "#leftPanel, #rightPanel, #titleBar, #bottomBar, #glassPanel { background: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(xuCssColor(panel), xuCssColor(theme.panelBorder), radius);
    qss += QStringLiteral("#sectionBox { background: transparent; border: none; }");
    qss += QStringLiteral(
        "#centralWidget, #contentWidget, #centerPanel, #viewerHost, #filmstripHost, #histogramHost, #curveHost, #rightActions, #scrollContent { background: transparent; }");
    qss += QStringLiteral("QLabel { background: transparent; }");
    qss += QStringLiteral("QLabel:disabled { color: %1; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("#brandTitle { font-size: 15px; font-weight: 700; color: %1; }").arg(
        xuCssColor(theme.titleText));
    qss += QStringLiteral("#brandSub { font-size: 10px; color: %1; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("#sectionTitle { font-weight: 700; color: %1; }").arg(xuCssColor(theme.titleText));
    qss += QStringLiteral("#hintLabel { color: %1; font-size: 11px; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("#valueLabel { color: %1; font-size: 11px; }").arg(xuCssColor(theme.accent));
    // ------------------------------ 按钮 -------------------------------------
    qss += QStringLiteral(
            "QPushButton, QToolButton { background: %1; border: 1px solid %2; border-radius: 8px; padding: 5px 10px; min-height: 18px; }")
        .arg(xuCssColor(button), xuCssColor(theme.buttonBorder));
    qss += QStringLiteral("QPushButton:hover, QToolButton:hover { background: %1; border-color: %2; }").arg(
        xuCssColor(theme.buttonHover), xuCssColor(theme.accent));
    qss += QStringLiteral("QPushButton:pressed, QToolButton:pressed { background: %1; }").arg(
        xuCssColor(theme.accentSoft));
    qss += QStringLiteral("QPushButton:checked, QToolButton:checked { background: %1; border-color: %2; }").arg(
        xuCssColor(theme.accentSoft), xuCssColor(theme.accent));
    qss += QStringLiteral("QPushButton:disabled, QToolButton:disabled { color: %1; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("QPushButton#accentButton { background: %1; color: white; border: none; font-weight: 600; }").
        arg(xuCssColor(theme.accent));
    qss += QStringLiteral("#titleBar QToolButton { background: transparent; border: none; padding: 4px 8px; }");
    qss += QStringLiteral("#titleBar QToolButton:hover { background: %1; border-radius: 6px; }").arg(
        xuCssColor(theme.accentSoft));
    qss += QStringLiteral(
        "QToolButton#windowButton { background: transparent; border: none; border-radius: 6px; padding: 4px 9px; }");
    qss += QStringLiteral("QToolButton#windowButton:hover { background: %1; }").arg(xuCssColor(theme.buttonHover));
    qss += QStringLiteral(
        "QToolButton#closeButton { background: transparent; border: none; border-radius: 6px; padding: 4px 9px; }");
    qss += QStringLiteral("QToolButton#closeButton:hover { background: #e81123; color: white; }");
    // ------------------------------ 输入 -------------------------------------
    qss += QStringLiteral(
            "QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTextBrowser, QTextEdit, QPlainTextEdit { background: %1; color: %2; border: 1px solid %3; border-radius: 7px; padding: 3px 8px; selection-background-color: %4; selection-color: white; }")
        .arg(xuCssColor(input), xuCssColor(theme.text), xuCssColor(wellBorder), xuCssColor(theme.accent));
    qss += QStringLiteral(
            "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QTextBrowser:focus { border: 1px solid %1; }")
        .arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QComboBox::drop-down { border: none; width: 18px; }");
    qss += QStringLiteral(
            "QComboBox QAbstractItemView { background: %1; color: %2; border: 1px solid %3; selection-background-color: %4; selection-color: %2; outline: 0; }")
        .arg(xuCssColor(menu), xuCssColor(theme.text), xuCssColor(theme.panelBorder), xuCssColor(theme.accentSoft));
    qss += QStringLiteral(
        "QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { width: 15px; border: none; background: transparent; }");
    qss += QStringLiteral("QTextBrowser { padding: 6px; }");
    // ------------------------------ 滑块 -------------------------------------
    qss += QStringLiteral("QSlider::groove:horizontal { height: 4px; background: %1; border-radius: 2px; }").arg(
        xuCssColor(wellBorder));
    qss += QStringLiteral("QSlider::sub-page:horizontal { background: %1; border-radius: 2px; }").arg(
        xuCssColor(theme.accent));
    qss += QStringLiteral("QSlider::add-page:horizontal { background: %1; border-radius: 2px; }").arg(
        xuCssColor(wellBorder));
    qss += QStringLiteral(
            "QSlider::handle:horizontal { width: 14px; height: 14px; margin: -6px 0; border-radius: 7px; background: #ffffff; border: 1px solid %1; }")
        .arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QSlider::handle:horizontal:hover { background: %1; }").arg(xuCssColor(theme.accentSoft));
    // ------------------------------ 选项卡 -----------------------------------
    qss += QStringLiteral("QTabWidget::pane { border: none; background: transparent; }");
    qss += QStringLiteral(
            "QTabBar::tab { background: transparent; color: %1; padding: 5px 8px; border: none; border-bottom: 2px solid transparent; }")
        .arg(xuCssColor(theme.subText));
    qss += QStringLiteral("QTabBar::tab:selected { color: %1; border-bottom: 2px solid %2; }").arg(
        xuCssColor(theme.text), xuCssColor(theme.accent));
    qss += QStringLiteral("QTabBar::tab:hover { color: %1; }").arg(xuCssColor(theme.text));
    // ------------------------------ 列表 -------------------------------------
    qss += QStringLiteral(
            "QListWidget, QListView, QTreeView, QTableWidget { background: %1; border: 1px solid %2; border-radius: 8px; outline: none; }")
        .arg(xuCssColor(well), xuCssColor(wellBorder));
    qss += QStringLiteral("QListWidget::item { padding: 4px; border-radius: 5px; }");
    qss += QStringLiteral("QListWidget::item:selected { background: %1; color: white; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QListWidget::item:hover { background: %1; }").arg(xuCssColor(theme.accentSoft));
    // ------------------------------ 滚动条 -----------------------------------
    qss += QStringLiteral("QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; border: none; }");
    qss += QStringLiteral("QScrollBar::handle:vertical { background: %1; border-radius: 3px; min-height: 26px; }").arg(
        xuCssColor(theme.scroll));
    qss += QStringLiteral("QScrollBar::handle:vertical:hover { background: %1; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }");
    qss += QStringLiteral("QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }");
    qss += QStringLiteral(
        "QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; border: none; }");
    qss += QStringLiteral("QScrollBar::handle:horizontal { background: %1; border-radius: 3px; min-width: 26px; }").arg(
        xuCssColor(theme.scroll));
    qss += QStringLiteral("QScrollBar::handle:horizontal:hover { background: %1; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }");
    qss += QStringLiteral(
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }");
    qss += QStringLiteral("QScrollArea { background: transparent; border: none; }");
    qss += QStringLiteral("QScrollArea > QWidget > QWidget { background: transparent; }");
    // ------------------------------ 菜单 -------------------------------------
    qss += QStringLiteral(
            "QMenu { background-color: %1; color: %2; border: 1px solid %3; border-radius: 8px; padding: 6px; }")
        .arg(xuCssColor(menu), xuCssColor(theme.text), xuCssColor(theme.panelBorder));
    qss += QStringLiteral("QMenu::item { padding: 5px 24px 5px 20px; border-radius: 4px; }");
    qss += QStringLiteral("QMenu::item:selected { background: %1; color: %2; }").arg(
        xuCssColor(theme.accentSoft), xuCssColor(theme.text));
    qss += QStringLiteral("QMenu::item:disabled { color: %1; }").arg(xuCssColor(theme.subText));
    qss += QStringLiteral("QMenu::separator { height: 1px; background: %1; margin: 5px 8px; }").arg(
        xuCssColor(wellBorder));
    // ------------------------------ 复选/单选 --------------------------------
    qss += QStringLiteral("QCheckBox, QRadioButton { background: transparent; spacing: 6px; }");
    qss += QStringLiteral(
            "QCheckBox::indicator { width: 14px; height: 14px; border-radius: 4px; border: 1px solid %1; background: %2; }")
        .arg(xuCssColor(theme.inputBorder), xuCssColor(input));
    qss += QStringLiteral("QCheckBox::indicator:hover { border-color: %1; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QCheckBox::indicator:checked { background: %1; border-color: %1; }").arg(
        xuCssColor(theme.accent));
    qss += QStringLiteral(
            "QRadioButton::indicator { width: 14px; height: 14px; border-radius: 7px; border: 1px solid %1; background: %2; }")
        .arg(xuCssColor(theme.inputBorder), xuCssColor(input));
    qss += QStringLiteral("QRadioButton::indicator:hover { border-color: %1; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral(
            "QRadioButton::indicator:checked { border: 1px solid %1; background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5, stop:0 %1, stop:0.55 %1, stop:0.65 %2, stop:1 %2); }")
        .arg(xuCssColor(theme.accent), xuCssColor(input));
    // ------------------------------ 分组框/按钮盒 ----------------------------
    qss += QStringLiteral(
            "QGroupBox { border: 1px solid %1; border-radius: 10px; margin-top: 14px; padding-top: 8px; }")
        .arg(
            xuCssColor(wellBorder));
    qss += QStringLiteral(
            "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: %1; font-weight: 600; }")
        .arg(
            xuCssColor(theme.titleText));
    qss += QStringLiteral("QDialogButtonBox QPushButton { min-width: 76px; }");
    // ------------------------------ 其它 -------------------------------------
    qss += QStringLiteral(
            "QProgressBar { background: %1; border: none; border-radius: 5px; height: 8px; text-align: center; font-size: 9px; }")
        .arg(xuCssColor(well));
    qss += QStringLiteral("QProgressBar::chunk { background: %1; border-radius: 5px; }").arg(xuCssColor(theme.accent));
    qss += QStringLiteral("QStatusBar { background: %1; border-top: 1px solid %2; color: %3; }").arg(
        xuCssColor(theme.status), xuCssColor(wellBorder), xuCssColor(theme.text));
    qss += QStringLiteral("QStatusBar::item { border: none; }");
    qss += QStringLiteral("QSplitter::handle { background: transparent; width: 6px; }");
    qss += QStringLiteral("QMenuBar { background: transparent; color: %1; }").arg(xuCssColor(theme.text));
    qss += QStringLiteral("QMenuBar::item:selected { background: %1; border-radius: 4px; }").arg(
        xuCssColor(theme.accentSoft));
    return qss; // 返回
}

// ===================== 实现原文：src/xu_widgets.cpp =====================
// -----------------------------------------------------------------------------
// xu_widgets.cpp —— 自定义控件实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QCheckBox>      // 复选框
#include <QColorDialog>   // 颜色对话框
#include <QComboBox>      // 下拉框
#include <QHBoxLayout>    // 水平布局
#include <QImageReader>   // 图片读取
#include <QMouseEvent>    // 鼠标事件
#include <QPainter>       // 绘制
#include <QPainterPath>   // 路径
#include <QPushButton>    // 按钮
#include <QScrollArea>    // 滚动区
#include <QSignalBlocker> // 信号阻断
#include <QTimer>         // 定时器
#include <QVBoxLayout>    // 垂直布局
#include <QWheelEvent>    // 滚轮事件

// =============================== 图像查看器 ==================================

// 构造
XuViewer::XuViewer(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumSize(240, 200); // 最小尺寸
    setFocusPolicy(Qt::StrongFocus); // 可获取焦点
    setMouseTracking(true); // 鼠标跟踪
    setAttribute(Qt::WA_OpaquePaintEvent, false); // 允许透明
}

// 设置渲染图
void XuViewer::setImage(const QImage& image) // 设置图像
{
    m_image = image; // 保存
    if (m_fit) // 适应窗口模式
        m_offset = QPointF(); // 重置偏移
    update(); // 重绘
    if (onZoomChanged) // 有回调
        onZoomChanged(zoom()); // 通知缩放
}

// 设置原图
void XuViewer::setOriginal(const QImage& image) // 设置原图
{
    m_original = image; // 保存
    update(); // 重绘
}

// 前后对比
void XuViewer::setSplitEnabled(bool enabled) // 对比开关
{
    m_splitEnabled = enabled; // 保存
    if (!enabled)
        m_dragSplit = false; // 关闭时结束拖动
    update(); // 重绘
}

// 对比位置
void XuViewer::setSplitPosition(double position) // 对比位置
{
    m_split = xuClamp(position, 0.0, 1.0); // 钳制
    update(); // 重绘
}

// 人脸框
void XuViewer::setFaces(const QVector<QRect>& faces) // 人脸框
{
    m_faces = faces; // 保存
    update(); // 重绘
}

// 裁剪框
void XuViewer::setCropOverlay(bool enabled, const QRectF& normalizedRect) // 裁剪框
{
    m_cropEnabled = enabled; // 开关
    m_cropRect = normalizedRect; // 范围
    update(); // 重绘
}

// 裁剪比例（0 = 自由）
void XuViewer::setCropRatio(double ratio) // 比例
{
    m_cropRatio = std::max(0.0, ratio); // 保存
}

// 棋盘格
void XuViewer::setCheckerboard(bool enabled) // 棋盘格
{
    m_checker = enabled; // 保存
    update(); // 重绘
}

// 空状态文字
void XuViewer::setMessage(const QString& text) // 提示
{
    m_message = text; // 保存
    update(); // 重绘
}

// 适应窗口
void XuViewer::fitToWindow() // 适应
{
    m_fit = true; // 标记
    m_offset = QPointF(); // 重置偏移
    update(); // 重绘
    if (onZoomChanged) // 回调
        onZoomChanged(zoom()); // 通知
}

// 设置缩放
void XuViewer::setZoom(double zoom) // 设置缩放
{
    m_zoom = xuClamp(zoom, 0.02, 32.0); // 钳制
    m_fit = false; // 退出适应模式
    update(); // 重绘
    if (onZoomChanged) // 回调
        onZoomChanged(m_zoom); // 通知
}

// 放大
void XuViewer::zoomIn() // 放大
{
    setZoom(zoom() * 1.25); // 乘 1.25
}

// 缩小
void XuViewer::zoomOut() // 缩小
{
    setZoom(zoom() / 1.25); // 除 1.25
}

// 重置视图
void XuViewer::resetView() // 重置
{
    m_offset = QPointF(); // 偏移归零
    fitToWindow(); // 适应
}

// 目标绘制矩形
QRectF XuViewer::imageTargetRect() const // 图像矩形
{
    if (m_image.isNull()) // 没有图
        return QRectF(); // 返回空
    const QRectF avail = QRectF(rect()).adjusted(16, 16, -16, -16); // 可用区域
    double scale = m_zoom; // 缩放
    if (m_fit) // 适应模式
        scale = std::min(avail.width() / m_image.width(), avail.height() / m_image.height()); // 计算适应比例
    scale = std::max(0.01, scale); // 防止为零
    const double w = m_image.width() * scale; // 目标宽
    const double h = m_image.height() * scale; // 目标高
    const double cx = avail.center().x() + m_offset.x(); // 中心 x
    const double cy = avail.center().y() + m_offset.y(); // 中心 y
    return QRectF(cx - w / 2.0, cy - h / 2.0, w, h); // 目标矩形
}

// 控件坐标转图像归一化坐标
QPointF XuViewer::widgetToImage(const QPointF& point) const // 坐标转换
{
    const QRectF target = imageTargetRect(); // 目标矩形
    if (target.isEmpty()) // 空
        return QPointF(-1, -1); // 无效
    return QPointF((point.x() - target.x()) / target.width(),
                   (point.y() - target.y()) / target.height()); // 归一化
}

// 裁剪框在控件上的矩形
QRectF XuViewer::cropWidgetRect() const // 裁剪控件矩形
{
    const QRectF target = imageTargetRect(); // 图像区域
    return QRectF(target.x() + m_cropRect.x() * target.width(),
                  target.y() + m_cropRect.y() * target.height(),
                  m_cropRect.width() * target.width(),
                  m_cropRect.height() * target.height());
}

// 命中测试：返回鼠标落在哪个手柄/区域内
XuViewer::CropOp XuViewer::cropHitTest(const QPointF& point) const // 命中
{
    const QRectF crop = cropWidgetRect(); // 裁剪框
    const double grab = 10.0; // 手柄半径
    const QRectF outer = crop.adjusted(-grab, -grab, grab, grab); // 外扩
    if (!outer.contains(point)) // 框外
        return CropNew; // 新建
    const bool nearL = std::fabs(point.x() - crop.left()) <= grab; // 靠左
    const bool nearR = std::fabs(point.x() - crop.right()) <= grab; // 靠右
    const bool nearT = std::fabs(point.y() - crop.top()) <= grab; // 靠上
    const bool nearB = std::fabs(point.y() - crop.bottom()) <= grab; // 靠下
    if (nearL && nearT)
        return CropTopLeft;
    if (nearR && nearT)
        return CropTopRight;
    if (nearL && nearB)
        return CropBottomLeft;
    if (nearR && nearB)
        return CropBottomRight;
    if (nearL)
        return CropLeft;
    if (nearR)
        return CropRight;
    if (nearT)
        return CropTop;
    if (nearB)
        return CropBottom;
    return CropMove; // 内部移动
}

// 按拖动更新裁剪框
void XuViewer::applyCropDrag(const QPointF& unit) // 拖动
{
    const double minSize = 0.02; // 最小裁剪
    double l = m_cropStart.left(), t = m_cropStart.top();
    double r = m_cropStart.right(), b = m_cropStart.bottom();
    const double ux = xuClamp(unit.x(), 0.0, 1.0), uy = xuClamp(unit.y(), 0.0, 1.0);
    // 归一化坐标下的目标宽高比（宽度/高度）
    double k = 0.0;
    if (m_cropRatio > 0.0 && !m_image.isNull() && m_image.width() > 0)
        k = m_cropRatio * double(m_image.height()) / double(m_image.width());
    if (m_cropOp == CropMove) // 平移
    {
        double x = ux - m_cropOffset.x();
        double y = uy - m_cropOffset.y();
        x = xuClamp(x, 0.0, 1.0 - m_cropStart.width());
        y = xuClamp(y, 0.0, 1.0 - m_cropStart.height());
        m_cropRect = QRectF(x, y, m_cropStart.width(), m_cropStart.height());
        if (onCropChanged)
            onCropChanged(m_cropRect);
        update();
        return;
    }
    if (m_cropOp == CropNew) // 从空白处拖出新框
    {
        const double ax = xuClamp(m_cropAnchor.x(), 0.0, 1.0);
        const double ay = xuClamp(m_cropAnchor.y(), 0.0, 1.0);
        l = std::min(ax, ux);
        r = std::max(ax, ux);
        t = std::min(ay, uy);
        b = std::max(ay, uy);
        if (k > 0.0) // 保持比例
        {
            double w = std::max(minSize, r - l);
            double h = std::max(minSize, b - t);
            if (w / h > k)
                h = w / k;
            else
                w = h * k;
            if (ux < ax)
                l = r - w;
            else
                r = l + w;
            if (uy < ay)
                t = b - h;
            else
                b = t + h;
        }
    }
    else // 边/角
    {
        const bool leftEdge = m_cropOp == CropLeft || m_cropOp == CropTopLeft || m_cropOp == CropBottomLeft;
        const bool rightEdge = m_cropOp == CropRight || m_cropOp == CropTopRight || m_cropOp == CropBottomRight;
        const bool topEdge = m_cropOp == CropTop || m_cropOp == CropTopLeft || m_cropOp == CropTopRight;
        const bool bottomEdge = m_cropOp == CropBottom || m_cropOp == CropBottomLeft || m_cropOp == CropBottomRight;
        if (leftEdge)
            l = std::min(ux, r - minSize);
        if (rightEdge)
            r = std::max(ux, l + minSize);
        if (topEdge)
            t = std::min(uy, b - minSize);
        if (bottomEdge)
            b = std::max(uy, t + minSize);
        if (k > 0.0) // 保持比例
        {
            double w = r - l, h = b - t;
            if (leftEdge || rightEdge) // 以宽度为准，垂直居中
            {
                const double cy = (t + b) / 2.0;
                h = w / k;
                t = cy - h / 2.0;
                b = cy + h / 2.0;
            }
            else // 以高度为准，水平居中
            {
                const double cx = (l + r) / 2.0;
                w = h * k;
                l = cx - w / 2.0;
                r = cx + w / 2.0;
            }
        }
    }
    // 收进 0..1，必要时平移而非缩放
    QRectF rc(l, t, r - l, b - t);
    if (rc.width() > 1.0)
        rc.setWidth(1.0);
    if (rc.height() > 1.0)
        rc.setHeight(1.0);
    if (rc.width() < minSize)
        rc.setWidth(minSize);
    if (rc.height() < minSize)
        rc.setHeight(minSize);
    if (rc.left() < 0.0)
        rc.moveLeft(0.0);
    if (rc.top() < 0.0)
        rc.moveTop(0.0);
    if (rc.right() > 1.0)
        rc.moveRight(1.0);
    if (rc.bottom() > 1.0)
        rc.moveBottom(1.0);
    m_cropRect = rc;
    if (onCropChanged)
        onCropChanged(m_cropRect);
    update();
}

// 绘制
void XuViewer::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    painter.setRenderHint(QPainter::SmoothPixmapTransform, m_zoom < 1.0 || m_fit); // 缩小时平滑
    // 背景：跟随主题的半透明玻璃底（浅色主题为浅玻璃，深色主题为深玻璃）
    const QColor baseColor = palette().color(QPalette::Base); // 主题输入底色
    const QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    QPainterPath background; // 背景路径
    background.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14); // 圆角
    QColor plate = baseColor; // 背景色副本
    plate.setAlpha(170); // 半透明
    painter.fillPath(background, plate); // 玻璃底
    if (m_image.isNull()) // 没有图像
    {
        QColor hint = ink; // 提示文字
        hint.setAlpha(170); // 略淡
        painter.setPen(hint); // 文字颜色
        painter.drawText(rect(), Qt::AlignCenter,
                         m_message.isEmpty() ? QStringLiteral("拖入图片，或点击“打开”开始") : m_message); // 提示
        return; // 结束
    }
    const QRectF target = imageTargetRect(); // 目标矩形
    // 棋盘格（只在图像区域绘制）
    if (m_checker) // 开启
    {
        painter.save(); // 保存
        painter.setClipRect(target); // 裁剪到图像
        const int tile = 12; // 格子尺寸
        const bool lightPlate = baseColor.lightness() > 128; // 浅色主题
        const QColor tileA = lightPlate ? QColor(236, 238, 243) : QColor(52, 56, 62); // 亮格
        const QColor tileB = lightPlate ? QColor(218, 222, 229) : QColor(40, 44, 50); // 暗格
        for (int y = 0; y < int(target.height()); y += tile) // 逐行
        {
            for (int x = 0; x < int(target.width()); x += tile) // 逐列
            {
                const bool even = ((x / tile) + (y / tile)) % 2 == 0; // 奇偶
                painter.fillRect(QRectF(target.x() + x, target.y() + y, tile, tile),
                                 even ? tileA : tileB); // 画格
            }
        }
        painter.restore(); // 恢复
    }
    // 选择要绘制的图像
    const QImage& base = m_showOriginal && !m_original.isNull() ? m_original : m_image; // 当前图像
    // 左侧显示原图的区域（分屏对比时使用）
    const QRectF splitLeft(target.x(), target.y(), target.width() * m_split, target.height());
    painter.save(); // 保存
    painter.setClipRect(target); // 裁剪到图像
    painter.drawImage(target, base); // 绘制整图（默认是渲染效果）
    if (m_splitEnabled && !m_original.isNull() && !m_showOriginal) // 分屏对比
    {
        painter.setClipRect(splitLeft); // 只画左半
        painter.drawImage(target, m_original); // 左侧原图
        painter.setClipping(false); // 取消裁剪
        // 分割线
        const double lineX = target.x() + target.width() * m_split; // 线位置
        painter.setPen(QPen(QColor(255, 255, 255, 220), 2)); // 白线
        painter.drawLine(QPointF(lineX, target.top()), QPointF(lineX, target.bottom())); // 绘制
        // 中间圆形拖拽手柄
        painter.setBrush(QColor(255, 255, 255, 235)); // 白色圆点
        painter.setPen(QPen(QColor(24, 28, 34, 170), 1)); // 深色描边
        painter.drawEllipse(QPointF(lineX, target.center().y()), 7, 7); // 手柄
        painter.setBrush(Qt::NoBrush); // 复位
        // 标签
        painter.setPen(QColor(255, 255, 255, 230)); // 文字颜色
        painter.drawText(QRectF(target.left() + 8, target.top() + 8, 80, 20), Qt::AlignLeft,
                         QStringLiteral("原图")); // 左标签
        painter.drawText(QRectF(target.right() - 88, target.top() + 8, 80, 20), Qt::AlignRight,
                         QStringLiteral("效果")); // 右标签
    }
    painter.restore(); // 恢复
    // 图像外框
    QColor imageBorder = ink; // 外框颜色
    imageBorder.setAlpha(90); // 淡描边
    painter.setPen(QPen(imageBorder, 1)); // 描边
    painter.setBrush(Qt::NoBrush); // 无填充
    painter.drawRect(target); // 画框
    // 人脸框
    if (!m_faces.isEmpty()) // 有人脸
    {
        painter.setPen(QPen(QColor(255, 208, 80, 230), 2, Qt::DashLine)); // 黄色虚线
        for (const QRect& face : m_faces) // 遍历
        {
            const QRectF r(target.x() + double(face.x()) / m_image.width() * target.width(),
                           target.y() + double(face.y()) / m_image.height() * target.height(),
                           double(face.width()) / m_image.width() * target.width(),
                           double(face.height()) / m_image.height() * target.height()); // 映射
            painter.drawRoundedRect(r, 4, 4); // 画圆角框
        }
    }
    // 裁剪遮罩
    if (m_cropEnabled) // 开启
    {
        const QRectF crop(target.x() + m_cropRect.x() * target.width(),
                          target.y() + m_cropRect.y() * target.height(),
                          m_cropRect.width() * target.width(),
                          m_cropRect.height() * target.height()); // 裁剪区域
        QPainterPath outside; // 外部路径
        outside.addRect(target); // 整图
        QPainterPath inside; // 内部路径
        inside.addRect(crop); // 裁剪区
        painter.fillPath(outside.subtracted(inside), QColor(0, 0, 0, 130)); // 遮暗外部
        painter.setPen(QPen(QColor(255, 255, 255, 230), 1.5)); // 边框
        painter.drawRect(crop); // 画裁剪框
        // 三分线
        painter.setPen(QPen(QColor(255, 255, 255, 90), 1, Qt::DashLine)); // 辅助线
        for (int i = 1; i <= 2; ++i) // 两条线
        {
            painter.drawLine(QPointF(crop.left() + crop.width() * i / 3.0, crop.top()),
                             QPointF(crop.left() + crop.width() * i / 3.0, crop.bottom())); // 竖线
            painter.drawLine(QPointF(crop.left(), crop.top() + crop.height() * i / 3.0),
                             QPointF(crop.right(), crop.top() + crop.height() * i / 3.0)); // 横线
        }
        // 八个可拖拽手柄（ACR 风格）
        const double hs = 8.0; // 手柄边长
        auto drawHandle = [&](double x, double y)
        {
            painter.setPen(QPen(QColor(24, 28, 34, 210), 1)); // 深色描边
            painter.setBrush(QColor(255, 255, 255, 240)); // 白色手柄
            painter.drawRoundedRect(QRectF(x - hs / 2, y - hs / 2, hs, hs), 2, 2);
        };
        drawHandle(crop.left(), crop.top());
        drawHandle(crop.center().x(), crop.top());
        drawHandle(crop.right(), crop.top());
        drawHandle(crop.left(), crop.center().y());
        drawHandle(crop.right(), crop.center().y());
        drawHandle(crop.left(), crop.bottom());
        drawHandle(crop.center().x(), crop.bottom());
        drawHandle(crop.right(), crop.bottom());
    }
}

// 鼠标按下
void XuViewer::mousePressEvent(QMouseEvent* event) // 按下
{
    m_lastMouse = event->position(); // 记录位置
    if (event->button() != Qt::LeftButton) // 只处理左键
        return; // 结束
    // 裁剪模式：拖动裁剪框（移动 / 八个手柄 / 框外新建）
    if (m_cropEnabled && !m_image.isNull()) // 裁剪中
    {
        QRectF target = imageTargetRect(); // 图像区域
        if (!target.contains(event->position())) // 图像外
            return; // 结束
        m_cropOp = cropHitTest(event->position()); // 命中
        m_cropStart = m_cropRect; // 保存起点
        m_cropAnchor = widgetToImage(event->position()); // 起点
        m_cropOffset = m_cropAnchor - QPointF(m_cropRect.left(), m_cropRect.top()); // 移动偏移
        if (m_cropOp == CropNew) // 框外新建
            m_cropRect = QRectF(xuClamp(m_cropAnchor.x(), 0.0, 1.0),
                                xuClamp(m_cropAnchor.y(), 0.0, 1.0), 0.02, 0.02);
        update();
        return; // 不进入平移
    }
    // 前后对比：靠近分割线时拖动它
    if (m_splitEnabled && !m_image.isNull()) // 分屏模式
    {
        const QRectF target = imageTargetRect(); // 图像区域
        const double lineX = target.x() + target.width() * m_split; // 线位置
        if (target.contains(event->position()) && std::fabs(event->position().x() - lineX) <= 12.0) // 命中
        {
            m_dragSplit = true; // 开始拖动
            setCursor(Qt::SizeHorCursor); // 水平缩放光标
            return; // 结束
        }
    }
    if (event->modifiers() & Qt::AltModifier) // Alt+左键：按原图
    {
        m_showOriginal = true; // 显示原图
        update(); // 重绘
        return; // 结束
    }
    if (!m_image.isNull() && !m_splitEnabled) // 普通点击
    {
        const QPointF unit = widgetToImage(event->position()); // 转换坐标
        if (unit.x() >= 0 && unit.x() <= 1 && unit.y() >= 0 && unit.y() <= 1) // 在图内
        {
            if (onImageClicked) // 有回调
                onImageClicked(unit); // 通知（用于白平衡吸管）
        }
    }
    m_panning = true; // 允许平移
    setCursor(Qt::ClosedHandCursor); // 抓手光标
}

// 鼠标移动
void XuViewer::mouseMoveEvent(QMouseEvent* event) // 移动
{
    if (m_cropOp != CropNone) // 正在拖裁剪框
    {
        applyCropDrag(widgetToImage(event->position())); // 更新
        return; // 结束
    }
    if (m_dragSplit) // 拖动分割线
    {
        const QRectF target = imageTargetRect(); // 图像区域
        if (target.width() > 0.0) // 有效
        {
            m_split = xuClamp((event->position().x() - target.x()) / target.width(), 0.0, 1.0); // 新位置
            update(); // 重绘
        }
        return; // 结束
    }
    if (m_splitEnabled && !m_image.isNull()) // 分屏模式：靠近线时换光标
    {
        const QRectF target = imageTargetRect(); // 图像区域
        const double lineX = target.x() + target.width() * m_split; // 线位置
        if (std::fabs(event->position().x() - lineX) <= 12.0) // 靠近
            setCursor(Qt::SizeHorCursor); // 水平缩放光标
        else
            setCursor(Qt::ArrowCursor); // 普通
    }
    if (m_cropEnabled && !m_image.isNull()) // 裁剪模式：只更新光标
    {
        switch (cropHitTest(event->position())) // 命中
        {
        case CropTopLeft:
        case CropBottomRight:
            setCursor(Qt::SizeFDiagCursor); // 斜向
            break;
        case CropTopRight:
        case CropBottomLeft:
            setCursor(Qt::SizeBDiagCursor); // 反向斜向
            break;
        case CropLeft:
        case CropRight:
            setCursor(Qt::SizeHorCursor); // 水平
            break;
        case CropTop:
        case CropBottom:
            setCursor(Qt::SizeVerCursor); // 垂直
            break;
        case CropMove:
            setCursor(Qt::OpenHandCursor); // 移动
            break;
        default:
            setCursor(Qt::CrossCursor); // 新建
        }
        return; // 裁剪时不平移
    }
    if (m_panning) // 拖动中
    {
        const QPointF delta = event->position() - m_lastMouse; // 位移
        m_offset += delta; // 累加偏移
        m_lastMouse = event->position(); // 更新
        if (m_fit) // 适应模式下
        {
            m_fit = false; // 退出适应
            m_zoom = zoom(); // 锁定当前比例
        }
        update(); // 重绘
    }
}

// 鼠标松开
void XuViewer::mouseReleaseEvent(QMouseEvent* event) // 松开
{
    Q_UNUSED(event) // 未使用
    if (m_cropOp != CropNone) // 结束裁剪拖动
    {
        m_cropOp = CropNone; // 复位
        setCursor(m_cropEnabled ? Qt::CrossCursor : Qt::ArrowCursor); // 光标
        if (onCropFinished)
            onCropFinished(); // 通知
        update(); // 重绘
        return; // 结束
    }
    if (m_dragSplit) // 结束分割线拖动
    {
        m_dragSplit = false; // 复位
        setCursor(Qt::ArrowCursor); // 光标
        update(); // 重绘
        return; // 结束
    }
    m_panning = false; // 结束拖动
    m_showOriginal = false; // 恢复渲染图
    setCursor(Qt::ArrowCursor); // 恢复光标
    update(); // 重绘
}

// 双击
void XuViewer::mouseDoubleClickEvent(QMouseEvent* event) // 双击
{
    Q_UNUSED(event) // 未使用
    if (m_cropEnabled) // 裁剪时不缩放
        return; // 结束
    if (m_fit) // 当前适应
        setZoom(1.0); // 切到 100%
    else // 当前缩放
        fitToWindow(); // 回到适应
    if (onDoubleClicked) // 回调
        onDoubleClicked(); // 通知
}

// 滚轮缩放
void XuViewer::wheelEvent(QWheelEvent* event) // 滚轮
{
    if (m_image.isNull()) // 没有图
        return; // 返回
    const QPointF pos = event->position(); // 鼠标位置
    const QRectF oldTarget = imageTargetRect(); // 旧矩形
    const double oldScale = oldTarget.width() / m_image.width(); // 旧缩放
    const QPointF imagePoint((pos.x() - oldTarget.x()) / oldScale,
                             (pos.y() - oldTarget.y()) / oldScale); // 鼠标下的图像坐标
    const double factor = event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15; // 缩放系数
    const double newZoom = xuClamp(oldScale * factor, 0.02, 32.0); // 新缩放
    m_fit = false; // 退出适应
    m_zoom = newZoom; // 保存
    // 计算让鼠标下图像点保持在原位置所需的偏移
    const QRectF avail = QRectF(rect()).adjusted(16, 16, -16, -16); // 可用区域
    const double newW = m_image.width() * newZoom; // 新宽
    const double newH = m_image.height() * newZoom; // 新高
    const double cx = avail.center().x(); // 中心 x
    const double cy = avail.center().y(); // 中心 y
    const double baseLeft = cx - newW / 2.0; // 无偏移左上
    const double baseTop = cy - newH / 2.0; // 无偏移左上
    m_offset.setX(pos.x() - imagePoint.x() * newZoom - baseLeft); // 偏移 x
    m_offset.setY(pos.y() - imagePoint.y() * newZoom - baseTop); // 偏移 y
    update(); // 重绘
    if (onZoomChanged) // 回调
        onZoomChanged(newZoom); // 通知
}

// 尺寸变化
void XuViewer::resizeEvent(QResizeEvent* event) // 尺寸
{
    QWidget::resizeEvent(event); // 基类处理
    if (m_fit && onZoomChanged) // 适应模式
        onZoomChanged(zoom()); // 更新缩放显示
}

// =============================== 直方图 =====================================

// 构造
XuHistogramWidget::XuHistogramWidget(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumHeight(110); // 最小高度
}

// 设置数据
void XuHistogramWidget::setData(const XuHistogramData& data) // 设置数据
{
    m_data = data; // 保存
    update(); // 重绘
}

// 剪切提示
void XuHistogramWidget::setShowClipping(bool show) // 剪切提示
{
    m_showClipping = show; // 保存
    update(); // 重绘
}

// 绘制
void XuHistogramWidget::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    const QColor baseColor = palette().color(QPalette::Base); // 主题底色
    const QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    const QRectF area = QRectF(rect()).adjusted(6, 6, -6, -6); // 绘图区
    QPainterPath background; // 背景
    background.addRoundedRect(area, 8, 8); // 圆角
    QColor plate = baseColor; // 背景色
    plate.setAlpha(110); // 半透明
    painter.fillPath(background, plate); // 半透明底
    QColor grid = ink; // 网格颜色
    grid.setAlpha(35); // 很淡
    painter.setPen(QPen(grid, 1)); // 网格画笔
    for (int i = 1; i < 4; ++i) // 网格
    {
        const double y = area.top() + area.height() * i / 4.0; // 水平线
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y)); // 绘制
    }
    // 绘制四条曲线
    auto drawCurve = [&](const int values[256], const QColor& color, bool filled)
    {
        // 内部函数
        QPainterPath path; // 路径
        path.moveTo(area.left(), area.bottom()); // 起点
        for (int i = 0; i < 256; ++i) // 逐级
        {
            const double x = area.left() + area.width() * i / 255.0; // x
            const double norm = std::sqrt(double(values[i]) / std::max(1, m_data.maxCount)); // 开方让细节可见
            const double y = area.bottom() - area.height() * xuClamp(norm, 0.0, 1.0); // y
            path.lineTo(x, y); // 连线
        }
        path.lineTo(area.right(), area.bottom()); // 收尾
        path.closeSubpath(); // 闭合
        if (filled) // 填充模式
        {
            QColor fill = color; // 副本
            fill.setAlpha(60); // 半透明
            painter.fillPath(path, fill); // 填充
        }
        painter.setPen(QPen(color, 1.4)); // 线条颜色
        painter.setBrush(Qt::NoBrush); // 无填充
        painter.drawPath(path); // 绘制
    };
    // 亮度先画，作为底
    QColor lumaColor = ink; // 亮度颜色
    lumaColor.setAlpha(150); // 半透明
    drawCurve(m_data.luma, lumaColor, false); // 亮度曲线
    drawCurve(m_data.red, QColor(255, 92, 92, 220), false); // 红
    drawCurve(m_data.green, QColor(84, 220, 120, 220), false); // 绿
    drawCurve(m_data.blue, QColor(96, 150, 255, 220), false); // 蓝
    // 剪切提示：左右两端高柱
    if (m_showClipping) // 开启
    {
        const double leftShadow = double(m_data.luma[0]) / std::max(1, m_data.maxCount); // 暗部剪切
        const double rightShadow = double(m_data.luma[255]) / std::max(1, m_data.maxCount); // 高光剪切
        if (leftShadow > 0.02) // 有暗部剪切
            painter.fillRect(QRectF(area.left(), area.top(), 4, area.height()), QColor(80, 140, 255, 180)); // 蓝标
        if (rightShadow > 0.02) // 有高光剪切
            painter.fillRect(QRectF(area.right() - 4, area.top(), 4, area.height()), QColor(255, 90, 90, 180)); // 红标
    }
}

// =============================== 曲线编辑器 =================================

// 构造
XuCurveEditor::XuCurveEditor(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumHeight(210); // 最小高度
    m_curve.reset(); // 默认线性
}

// 设置曲线
void XuCurveEditor::setCurveSet(const XuCurveSet& curve) // 设置曲线
{
    m_curve = curve; // 保存
    update(); // 重绘
}

// 切换通道
void XuCurveEditor::setChannel(int channel) // 通道
{
    m_channel = xuClampInt(channel, 0, 3); // 限制
    update(); // 重绘
}

// 当前通道点集
XuCurvePoints* XuCurveEditor::activePoints() // 取点集
{
    switch (m_channel) // 分发
    {
    case 1:
        return &m_curve.red; // 红
    case 2:
        return &m_curve.green; // 绿
    case 3:
        return &m_curve.blue; // 蓝
    default:
        return &m_curve.rgb; // 主
    }
}

// 绘图区
QRectF XuCurveEditor::plotRect() const // 绘图区
{
    return QRectF(rect()).adjusted(10, 10, -10, -10); // 内缩
}

// 单位坐标转控件
QPointF XuCurveEditor::toWidget(const QPointF& unit) const // 转换
{
    const QRectF area = plotRect(); // 区域
    return QPointF(area.left() + unit.x() * area.width(), area.bottom() - unit.y() * area.height()); // 映射
}

// 控件坐标转单位
QPointF XuCurveEditor::toUnit(const QPointF& widget) const // 转换
{
    const QRectF area = plotRect(); // 区域
    return QPointF(xuClamp((widget.x() - area.left()) / area.width(), 0.0, 1.0),
                   xuClamp((area.bottom() - widget.y()) / area.height(), 0.0, 1.0)); // 映射
}

// 绘制
void XuCurveEditor::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    const QColor baseColor = palette().color(QPalette::Base); // 主题底色
    const QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    const QColor accent = palette().color(QPalette::Highlight); // 主题强调色
    const QRectF area = plotRect(); // 区域
    QPainterPath background; // 背景
    background.addRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 8, 8); // 圆角
    QColor plate = baseColor; // 背景色
    plate.setAlpha(110); // 半透明
    painter.fillPath(background, plate); // 半透明
    // 网格
    QColor grid = ink; // 网格颜色
    grid.setAlpha(35); // 很淡
    painter.setPen(QPen(grid, 1)); // 网格色
    for (int i = 0; i <= 4; ++i) // 5 条线
    {
        const double x = area.left() + area.width() * i / 4.0; // 竖线
        const double y = area.top() + area.height() * i / 4.0; // 横线
        painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom())); // 绘制
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y)); // 绘制
    }
    // 对角参考线
    QColor diagonal = ink; // 对角线颜色
    diagonal.setAlpha(90); // 淡虚线
    painter.setPen(QPen(diagonal, 1, Qt::DashLine)); // 虚线
    painter.drawLine(area.bottomLeft(), area.topRight()); // 对角线
    // 曲线
    const XuCurvePoints* points = nullptr; // 当前点
    QColor color = accent; // 主曲线颜色（跟随主题）
    if (m_channel == 1)
    {
        points = &m_curve.red;
        color = QColor(255, 100, 100);
    } // 红
    else if (m_channel == 2)
    {
        points = &m_curve.green;
        color = QColor(100, 230, 130);
    } // 绿
    else if (m_channel == 3)
    {
        points = &m_curve.blue;
        color = QColor(110, 160, 255);
    } // 蓝
    else
        points = &m_curve.rgb; // 主
    QPainterPath curvePath; // 曲线路径
    bool started = false; // 是否开始
    for (int i = 0; i <= 255; ++i) // 采样
    {
        const double x = i / 255.0; // 输入
        const double y = xuSampleCurve(*points, x); // 输出
        const QPointF p = toWidget(QPointF(x, y)); // 坐标
        if (!started)
        {
            curvePath.moveTo(p);
            started = true;
        } // 起点
        else
            curvePath.lineTo(p); // 连线
    }
    painter.setPen(QPen(QColor(0, 0, 0, 70), 3.0)); // 阴影
    painter.setBrush(Qt::NoBrush); // 无填充
    painter.drawPath(curvePath); // 绘制
    painter.setPen(QPen(color, 2.0)); // 主色
    painter.drawPath(curvePath); // 绘制
    // 控制点
    QColor pointFill = baseColor; // 点填充
    pointFill.setAlpha(255); // 不透明
    for (const QPointF& point : *points) // 遍历
    {
        const QPointF p = toWidget(point); // 坐标
        painter.setBrush(pointFill); // 点填充
        painter.setPen(QPen(color, 2)); // 点描边
        painter.drawEllipse(p, 4.5, 4.5); // 画点
    }
}

// 鼠标按下
void XuCurveEditor::mousePressEvent(QMouseEvent* event) // 按下
{
    if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton) // 只处理左右键
        return; // 返回
    XuCurvePoints* points = activePoints(); // 点集
    xuNormalizeCurve(*points); // 规范化
    // 查找最近点
    int nearest = -1; // 最近索引
    double best = 10.0; // 10 像素阈值
    for (int i = 0; i < points->size(); ++i) // 遍历
    {
        const QPointF p = toWidget((*points)[i]); // 坐标
        const double distance = std::hypot(p.x() - event->position().x(), p.y() - event->position().y()); // 距离
        if (distance < best) // 更近
        {
            best = distance; // 记录
            nearest = i; // 索引
        }
    }
    if (event->button() == Qt::RightButton) // 右键删除
    {
        if (nearest > 0 && nearest < points->size() - 1) // 不能删端点
        {
            points->removeAt(nearest); // 删除
            xuNormalizeCurve(*points); // 规范化
            update(); // 重绘
            if (onCurveChanged)
                onCurveChanged(); // 回调
        }
        return; // 结束
    }
    if (nearest < 0) // 没点到点
    {
        const QPointF unit = toUnit(event->position()); // 转单位
        points->append(unit); // 新增点
        xuNormalizeCurve(*points); // 规范化
        // 重新找索引
        for (int i = 0; i < points->size(); ++i) // 查找
            if (std::fabs((*points)[i].x() - unit.x()) < 1e-4) // 匹配
                nearest = i; // 记录
    }
    m_dragIndex = nearest; // 开始拖动
    update(); // 重绘
}

// 鼠标移动
void XuCurveEditor::mouseMoveEvent(QMouseEvent* event) // 移动
{
    if (m_dragIndex < 0) // 没在拖动
        return; // 返回
    XuCurvePoints* points = activePoints(); // 点集
    if (m_dragIndex >= points->size()) // 索引越界
        return; // 返回
    const QPointF unit = toUnit(event->position()); // 新位置
    const bool isFirst = m_dragIndex == 0; // 首点
    const bool isLast = m_dragIndex == points->size() - 1; // 末点
    double x = isFirst ? 0.0 : (isLast ? 1.0 : unit.x()); // 首末点固定 x
    // 限制在相邻点之间，保持 x 递增
    if (!isFirst && !isLast) // 中间点
    {
        const double left = (*points)[m_dragIndex - 1].x() + 0.005; // 左界
        const double right = (*points)[m_dragIndex + 1].x() - 0.005; // 右界
        x = xuClamp(x, left, right); // 钳制
    }
    (*points)[m_dragIndex] = QPointF(x, unit.y()); // 更新
    update(); // 重绘
    if (onCurveChanged)
        onCurveChanged(); // 回调
}

// 鼠标松开
void XuCurveEditor::mouseReleaseEvent(QMouseEvent* event) // 松开
{
    Q_UNUSED(event) // 未使用
    if (m_dragIndex >= 0) // 拖动过
    {
        m_dragIndex = -1; // 结束
        xuNormalizeCurve(*activePoints()); // 规范化
        update(); // 重绘
    }
}

// 双击删除
void XuCurveEditor::mouseDoubleClickEvent(QMouseEvent* event) // 双击
{
    Q_UNUSED(event) // 未使用
    // 双击交给按下逻辑处理（右键删除更明确）
}

// =============================== 玻璃分组框 =================================

// 构造
XuSectionBox::XuSectionBox(const QString& title, QWidget* parent) // 构造
    : QFrame(parent) // 基类
{
    setObjectName(QStringLiteral("sectionBox")); // 对象名（样式表用）
    QVBoxLayout* mainLayout = new QVBoxLayout(this); // 主布局
    mainLayout->setContentsMargins(10, 6, 10, 10); // 边距（对齐任务9的卡片内边距）
    mainLayout->setSpacing(6); // 间距
    m_titleLabel = new QLabel(QStringLiteral("▼ ") + title, this); // 标题（使用字体自带的三角符号）
    m_titleLabel->setObjectName(QStringLiteral("sectionTitle")); // 样式名
    m_titleLabel->setCursor(Qt::PointingHandCursor); // 手型光标
    mainLayout->addWidget(m_titleLabel); // 加入
    m_content = new QWidget(this); // 内容容器
    m_contentLayout = new QVBoxLayout(m_content); // 内容布局
    m_contentLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_contentLayout->setSpacing(6); // 间距
    mainLayout->addWidget(m_content); // 加入
    m_collapsed = false; // 默认展开
}

// 折叠
void XuSectionBox::setCollapsed(bool collapsed) // 折叠
{
    m_collapsed = collapsed; // 保存
    m_content->setVisible(!collapsed); // 控制可见
    const QString text = m_titleLabel->text(); // 当前文字
    const QString base = text.mid(2); // 去掉箭头
    m_titleLabel->setText((collapsed ? QStringLiteral("▶ ") : QStringLiteral("▼ ")) + base); // 更新箭头
}

// 改标题
void XuSectionBox::setTitle(const QString& title) // 标题
{
    m_titleLabel->setText((m_collapsed ? QStringLiteral("▶ ") : QStringLiteral("▼ ")) + title); // 更新
}

// 设置主题配色
void XuSectionBox::setColors(const QColor& panel, const QColor& border, const QColor& title) // 配色
{
    m_panelColor = panel; // 卡片底色
    m_borderColor = border; // 卡片描边
    setTitleColor(title); // 标题颜色
}

// 设置标题颜色
void XuSectionBox::setTitleColor(const QColor& title) // 标题颜色
{
    m_titleColor = title; // 保存
    if (m_titleLabel) // 有标题
        m_titleLabel->setStyleSheet(
            QStringLiteral("color: rgba(%1,%2,%3,%4%); font-weight: 700; background: transparent;")
            .arg(title.red())
            .arg(title.green())
            .arg(title.blue())
            .arg(title.alpha() * 100 / 255)); // 内联样式覆盖
    update(); // 重绘
}

// 绘制
void XuSectionBox::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    QPainterPath path; // 路径
    path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10); // 圆角
    painter.fillPath(path, m_panelColor); // 玻璃卡片底色
    painter.setPen(QPen(m_borderColor, 1)); // 描边
    painter.drawPath(path); // 绘制
}

// 点击标题折叠
void XuSectionBox::mousePressEvent(QMouseEvent* event) // 点击
{
    if (event->position().y() < 28) // 标题区域
        setCollapsed(!m_collapsed); // 切换折叠
    QFrame::mousePressEvent(event); // 基类
}

// =============================== 控件工厂 ===================================

// 滑块行
XuSliderRow xuMakeSliderRow(QWidget* parent, const QString& label, double minimum, double maximum,
                            double value, double step, int decimals,
                            const std::function<void(double)>& onChange) // 滑块行
{
    XuSliderRow row; // 结果
    row.widget = new QWidget(parent); // 容器
    QVBoxLayout* layout = new QVBoxLayout(row.widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    layout->setSpacing(2); // 间距
    QHBoxLayout* header = new QHBoxLayout(); // 顶部行
    QLabel* labelWidget = new QLabel(label, row.widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    row.value = new QLabel(QString::number(value, 'f', decimals), row.widget); // 数值
    row.value->setObjectName(QStringLiteral("valueLabel")); // 样式
    header->addWidget(labelWidget); // 左标签
    header->addStretch(1); // 弹簧
    header->addWidget(row.value); // 右数值
    row.value->setVisible(false); // 顶部数值隐藏（避免与右侧数值框重复）
    layout->addLayout(header); // 加入
    QHBoxLayout* body = new QHBoxLayout(); // 主体行
    row.slider = new QSlider(Qt::Horizontal, row.widget); // 滑块
    row.slider->setRange(0, 1000); // 0..1000 映射
    row.spin = new QDoubleSpinBox(row.widget); // 数值框
    row.spin->setRange(minimum, maximum); // 范围
    row.spin->setSingleStep(step); // 步长
    row.spin->setDecimals(decimals); // 小数位
    row.spin->setValue(value); // 初始值
    row.spin->setFixedWidth(76); // 固定宽
    row.spin->setButtonSymbols(QAbstractSpinBox::NoButtons); // 无按钮
    const double span = maximum - minimum; // 跨度
    const int sliderValue = span > 1e-9 ? int(std::lround((value - minimum) / span * 1000.0)) : 0; // 映射
    row.slider->setValue(xuClampInt(sliderValue, 0, 1000)); // 设置滑块
    body->addWidget(row.slider, 1); // 滑块占满
    body->addWidget(row.spin); // 数值框
    layout->addLayout(body); // 加入
    QObject::connect(row.slider, &QSlider::valueChanged, row.widget, [=](int v)
    {
        // 滑块变化
        const double actual = minimum + span * v / 1000.0; // 映射
        if (row.spin) // 有数值框
        {
            QSignalBlocker blocker(row.spin); // 阻止回环
            row.spin->setValue(actual); // 同步
        }
        if (row.value) // 数值标签
            row.value->setText(QString::number(actual, 'f', decimals)); // 显示
        if (onChange) // 回调
            onChange(actual); // 通知
    });
    QObject::connect(row.spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), row.widget, [=](double v)
    {
        // 数值框变化
        const int slider = span > 1e-9 ? int(std::lround((v - minimum) / span * 1000.0)) : 0; // 映射
        QSignalBlocker blocker(row.slider); // 阻止回环
        row.slider->setValue(xuClampInt(slider, 0, 1000)); // 同步滑块
        if (row.value) // 数值标签
            row.value->setText(QString::number(v, 'f', decimals)); // 显示
        if (onChange) // 回调
            onChange(v); // 通知
    });
    return row; // 返回
}

// 下拉行
QWidget* xuMakeComboRow(QWidget* parent, const QString& label, const QStringList& items,
                        int current, const std::function<void(int)>& onChange) // 下拉
{
    QWidget* widget = new QWidget(parent); // 容器
    QHBoxLayout* layout = new QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QLabel* labelWidget = new QLabel(label, widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    labelWidget->setMinimumWidth(76); // 固定宽
    QComboBox* combo = new QComboBox(widget); // 下拉
    combo->addItems(items); // 填充
    combo->setCurrentIndex(xuClampInt(current, 0, std::max(0, int(items.size()) - 1))); // 当前项
    layout->addWidget(labelWidget); // 加入标签
    layout->addWidget(combo, 1); // 下拉占满
    QObject::connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), widget, [=](int index)
    {
        // 变化
        if (onChange) // 有回调
            onChange(index); // 通知
    });
    return widget; // 返回
}

// 开关行
QWidget* xuMakeSwitchRow(QWidget* parent, const QString& label, bool checked,
                         const std::function<void(bool)>& onChange) // 开关
{
    QWidget* widget = new QWidget(parent); // 容器
    QHBoxLayout* layout = new QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QCheckBox* box = new QCheckBox(label, widget); // 复选框
    box->setChecked(checked); // 初始值
    layout->addWidget(box); // 加入
    layout->addStretch(1); // 弹簧
    QObject::connect(box, &QCheckBox::toggled, widget, [=](bool value)
    {
        // 变化
        if (onChange) // 有回调
            onChange(value); // 通知
    });
    return widget; // 返回
}

// 颜色行
QWidget* xuMakeColorRow(QWidget* parent, const QString& label, const QColor& color,
                        const std::function<void(const QColor &)>& onChange) // 颜色
{
    QWidget* widget = new QWidget(parent); // 容器
    QHBoxLayout* layout = new QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QLabel* labelWidget = new QLabel(label, widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    labelWidget->setMinimumWidth(76); // 宽度
    QPushButton* button = new QPushButton(QStringLiteral("选择颜色"), widget); // 按钮
    QColor current = color; // 当前颜色
    auto refresh = [=](const QColor& c)
    {
        // 刷新按钮颜色
        button->setStyleSheet(QStringLiteral("background:%1; color:%2;")
            .arg(xuCssColor(c),
                 c.lightness() > 128 ? QStringLiteral("#111") : QStringLiteral("#fff"))); // 设样式
    };
    refresh(current); // 初始刷新
    layout->addWidget(labelWidget); // 加入
    layout->addWidget(button, 1); // 按钮占满
    QObject::connect(button, &QPushButton::clicked, widget, [=]() mutable
    {
        // 点击
        const QColor picked = QColorDialog::getColor(current, widget, QStringLiteral("选择颜色"),
                                                     QColorDialog::ShowAlphaChannel); // 选择
        if (picked.isValid()) // 有效
        {
            current = picked; // 更新
            refresh(current); // 刷新
            if (onChange) // 回调
                onChange(current); // 通知
        }
    });
    return widget; // 返回
}

// 按钮
QPushButton* xuMakeButton(QWidget* parent, const QString& text, bool accent,
                          const std::function<void()>& onClick) // 按钮
{
    QPushButton* button = new QPushButton(text, parent); // 创建
    if (accent) // 强调
        button->setObjectName(QStringLiteral("accentButton")); // 样式名
    button->setCursor(Qt::PointingHandCursor); // 手型
    QObject::connect(button, &QPushButton::clicked, button, [=]()
    {
        // 点击
        if (onClick) // 有回调
            onClick(); // 通知
    });
    return button; // 返回
}

// 标题
QLabel* xuMakeTitle(QWidget* parent, const QString& text) // 标题
{
    QLabel* label = new QLabel(text, parent); // 标签
    label->setObjectName(QStringLiteral("sectionTitle")); // 样式
    return label; // 返回
}

// 滚动面板
QWidget* xuMakeScrollPanel(QWidget* parent, QVBoxLayout** outLayout) // 滚动面板
{
    QScrollArea* area = new QScrollArea(parent); // 滚动区
    area->setWidgetResizable(true); // 自适应
    area->setFrameShape(QFrame::NoFrame); // 无边框
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // 无横向滚动
    QWidget* content = new QWidget(area); // 内容
    content->setObjectName(QStringLiteral("scrollContent")); // 对象名
    QVBoxLayout* layout = new QVBoxLayout(content); // 内容布局
    layout->setContentsMargins(6, 6, 6, 6); // 边距
    layout->setSpacing(8); // 间距
    area->setWidget(content); // 设置内容
    if (outLayout) // 输出布局
        *outLayout = layout; // 返回
    return area; // 返回滚动区
}

// =============================== 胶片条 =====================================

// 构造
XuFilmstrip::XuFilmstrip(QWidget* parent) // 构造
    : QListWidget(parent) // 基类
{
    setViewMode(QListView::IconMode); // 图标模式
    setFlow(QListView::LeftToRight); // 横向排列
    setWrapping(false); // 不换行
    setResizeMode(QListView::Adjust); // 自适应
    setIconSize(QSize(76, 60)); // 图标大小
    setGridSize(QSize(88, 82)); // 格子大小
    setSpacing(3); // 间距
    setMovement(QListView::Static); // 不允许拖动
    setFixedHeight(96); // 固定高
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // 无竖向滚动
    setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel); // 平滑滚动
}

// 重建缩略图
void XuFilmstrip::setThumbnails(const QStringList& paths) // 设置列表
{
    clear(); // 清空
    for (const QString& path : paths) // 遍历
    {
        QImageReader reader(path); // 读取器
        reader.setAutoTransform(true); // 自动旋转
        const QSize size = reader.size(); // 原始尺寸
        if (size.isValid()) // 有效
        {
            const QSize target = size.scaled(76, 60, Qt::KeepAspectRatio); // 缩略尺寸
            reader.setScaledSize(target); // 设置缩放
        }
        const QImage thumb = reader.read(); // 读取缩略图
        QListWidgetItem* item = new QListWidgetItem(this); // 条目
        item->setIcon(QIcon(QPixmap::fromImage(thumb))); // 图标
        item->setText(QFileInfo(path).fileName()); // 文件名
        item->setToolTip(path); // 提示
        item->setData(Qt::UserRole, path); // 保存路径
    }
}

// 设置当前项
void XuFilmstrip::setCurrentIndexSafe(int index) // 当前项
{
    if (index >= 0 && index < count()) // 有效
        setCurrentRow(index); // 设置
}

// 选择变化
void XuFilmstrip::currentChanged(const QModelIndex& current, const QModelIndex& previous) // 选择
{
    QListWidget::currentChanged(current, previous); // 基类
    if (current.isValid() && onSelected) // 有效
        onSelected(current.row()); // 回调
}

// ===================== 实现原文：src/xu_dialogs.cpp =====================
// -----------------------------------------------------------------------------
// xu_dialogs.cpp —— 各类对话框实现
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QCheckBox>        // 复选框
#include <QColorDialog>     // 颜色
#include <QComboBox>        // 下拉
#include <QDialog>          // 对话框
#include <QDialogButtonBox> // 按钮盒
#include <QDir>             // 目录
#include <QFileDialog>      // 文件对话框
#include <QFileInfo>        // 文件信息
#include <QFont>            // 字体
#include <QFontComboBox>    // 字体下拉
#include <QFormLayout>      // 表单
#include <QHBoxLayout>      // 水平布局
#include <QLabel>           // 标签
#include <QLineEdit>        // 输入
#include <QPixmap>          // 位图
#include <QPushButton>      // 按钮
#include <QSignalBlocker>   // 信号阻断
#include <QSpinBox>         // 数值
#include <QTextBrowser>     // 富文本
#include <QVBoxLayout>      // 垂直布局

// ------------------------------- 关于 --------------------------------------

// 关于对话框
void xuShowAboutDialog(QWidget* parent) // 关于
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("关于 光影工坊")); // 标题
    dialog.resize(560, 620); // 尺寸（足够显示许可信息）
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 布局
    layout->setSpacing(10); // 间距
    // 图标
    QLabel* logo = new QLabel(&dialog); // 图标标签
    const QPixmap icon(QStringLiteral(":/icons/app.ico")); // 读取图标
    logo->setPixmap(icon.scaled(88, 88, Qt::KeepAspectRatio, Qt::SmoothTransformation)); // 缩放
    logo->setAlignment(Qt::AlignCenter); // 居中
    layout->addWidget(logo); // 加入
    // 名称
    QLabel* name = new QLabel(QStringLiteral("光影工坊 · XuVision Studio"), &dialog); // 名称
    name->setObjectName(QStringLiteral("brandTitle")); // 样式
    name->setAlignment(Qt::AlignCenter); // 居中
    layout->addWidget(name); // 加入
    QLabel* version = new QLabel(QStringLiteral("版本 1.0.0 · 静态单文件构建"), &dialog); // 版本
    version->setObjectName(QStringLiteral("hintLabel")); // 样式
    version->setAlignment(Qt::AlignCenter); // 居中
    layout->addWidget(version); // 加入
    // 正文
    QTextBrowser* browser = new QTextBrowser(&dialog); // 富文本
    browser->setOpenExternalLinks(true); // 外链可点
    const QString html = QStringLiteral(
        "<h3>作者：徐某</h3>"
        "<p>一款面向摄影爱好者的高性能图像处理器：从导入、RAW 预览提取、胶片模拟、"
        "基础与局部调整、几何与裁剪、特效与视觉算法，一直到批量导出，全流程覆盖。</p>"
        "<p><b>核心技术</b></p>"
        "<ul>"
        "<li>纯手写像素流水线，多核并行 + 向量化友好循环</li>"
        "<li>真实 DWM 亚克力/云母透明玻璃界面，7 套主题</li>"
        "<li>胶片/相纸资料库（Portra、Ektar、Gold、Velvia、Cinestill、Tri-X 等）</li>"
        "<li>光晕、颗粒、眩光、柔光镜、对比遮罩、场景宽容度映射</li>"
        "<li>曲线、HSL、分离色调、颜色平衡、清晰度、去雾、降噪、锐化</li>"
        "<li>Sobel、阈值、伪彩色、浮雕、素描等视觉工具与人脸定位</li>"
        "<li>批量处理、预设、完整参数持久化</li>"
        "</ul>"
        "<p><b>运行环境</b>：Windows 10/11 x64，单文件 EXE，无需安装 Qt 或任何运行库。</p>"
        "<p><b>开源许可</b>：本项目以 GPL-3.0-or-later 发布；Qt 以 LGPL/GPL 双重许可，"
        "本程序采用静态链接，故整体按 GPL-3.0-or-later 分发。</p>"
        "<p>感谢 Qt 项目以及所有开源社区贡献者。</p>"); // HTML 内容
    browser->setHtml(html); // 设置
    layout->addWidget(browser, 1); // 加入
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok, &dialog); // 按钮
    layout->addWidget(box); // 加入
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 关闭
    dialog.exec(); // 执行
}

// ------------------------------- 设置 --------------------------------------

// 设置对话框
bool xuShowSettingsDialog(QWidget* parent) // 设置
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("首选项")); // 标题
    dialog.resize(620, 640); // 尺寸
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 主布局
    QFormLayout* form = new QFormLayout(); // 表单
    form->setLabelAlignment(Qt::AlignRight); // 标签右对齐
    // 主题
    QComboBox* themeCombo = new QComboBox(&dialog); // 主题
    for (const XuTheme& theme : xuThemes()) // 遍历
        themeCombo->addItem(theme.nameZh); // 加入名称
    themeCombo->setCurrentIndex(xuClampInt(xuSettingInt(XuKeys::Theme, 0), 0, int(xuThemes().size()) - 1)); // 当前
    // 模糊与透明度
    QCheckBox* blurCheck = new QCheckBox(QStringLiteral("启用系统亚克力模糊（真实透到桌面）"), &dialog); // 模糊
    blurCheck->setChecked(xuSettingBool(XuKeys::BlurEnabled, true)); // 当前值
    XuSliderRow opacity = xuMakeSliderRow(&dialog, QStringLiteral("玻璃不透明度"), 15, 100,
                                          xuSettingInt(XuKeys::GlassOpacity, 88), 1, 0, [](double)
                                          {
                                          }); // 透明度
    // 预览
    QComboBox* previewCombo = new QComboBox(&dialog); // 预览长边
    previewCombo->addItems({
        QStringLiteral("800"), QStringLiteral("1200"), QStringLiteral("1600"),
        QStringLiteral("2000"), QStringLiteral("2400"), QStringLiteral("3200")
    }); // 选项
    const int currentPreview = xuSettingInt(XuKeys::PreviewEdge, 1600); // 当前
    previewCombo->setCurrentIndex(xuClampInt((currentPreview - 800) / 400, 0, 5)); // 索引
    // 线程
    QSpinBox* threadsSpin = new QSpinBox(&dialog); // 线程
    threadsSpin->setRange(1, std::max(1, xuHardwareThreads() * 2)); // 范围
    threadsSpin->setValue(xuSettingInt(XuKeys::Threads, xuHardwareThreads())); // 当前
    // 撤销层数
    QSpinBox* undoSpin = new QSpinBox(&dialog); // 撤销
    undoSpin->setRange(10, 300); // 范围
    undoSpin->setValue(xuSettingInt(XuKeys::MaxUndo, 80)); // 当前
    // 棋盘格
    QSpinBox* checkerSpin = new QSpinBox(&dialog); // 棋盘格
    checkerSpin->setRange(6, 32); // 范围
    checkerSpin->setValue(xuSettingInt(XuKeys::CheckerSize, 12)); // 当前
    // 打开时自动曝光
    QCheckBox* autoExposureCheck = new QCheckBox(QStringLiteral("打开图片时自动测光"), &dialog); // 自动曝光
    autoExposureCheck->setChecked(xuSettingBool(XuKeys::AutoExposure, false)); // 当前
    // 剪切提示
    QCheckBox* clippingCheck = new QCheckBox(QStringLiteral("直方图显示剪切提示"), &dialog); // 剪切
    clippingCheck->setChecked(xuSettingBool(XuKeys::ShowClipping, true)); // 当前
    // 导出默认值
    QComboBox* formatCombo = new QComboBox(&dialog); // 格式
    formatCombo->addItems({
        QStringLiteral("jpg"), QStringLiteral("png"), QStringLiteral("bmp"), QStringLiteral("tiff")
    }); // 选项
    const QString currentFormat = xuSettingString(XuKeys::ExportFormat, QStringLiteral("jpg")); // 当前
    formatCombo->setCurrentIndex(std::max(0, formatCombo->findText(currentFormat))); // 设置
    QSpinBox* qualitySpin = new QSpinBox(&dialog); // 质量
    qualitySpin->setRange(1, 100); // 范围
    qualitySpin->setValue(xuSettingInt(XuKeys::ExportQuality, 95)); // 当前
    QLineEdit* dirEdit = new QLineEdit(
        xuSettingString(XuKeys::ExportDir, QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport")),
        &dialog); // 目录
    QPushButton* dirBrowse = new QPushButton(QStringLiteral("浏览…"), &dialog); // 浏览
    QHBoxLayout* dirRow = new QHBoxLayout(); // 行
    dirRow->addWidget(dirEdit, 1); // 输入
    dirRow->addWidget(dirBrowse); // 按钮
    QLineEdit* patternEdit = new QLineEdit(xuSettingString(XuKeys::ExportPattern, QStringLiteral("%name%_%film%")),
                                           &dialog); // 模板
    // 加入表单
    form->addRow(QStringLiteral("界面主题："), themeCombo); // 主题
    form->addRow(QString(), blurCheck); // 模糊
    form->addRow(QString(), opacity.widget); // 透明度
    form->addRow(QStringLiteral("预览长边（像素）："), previewCombo); // 预览
    form->addRow(QStringLiteral("并行线程数："), threadsSpin); // 线程
    form->addRow(QStringLiteral("撤销历史层数："), undoSpin); // 撤销
    form->addRow(QStringLiteral("透明棋盘格大小："), checkerSpin); // 棋盘格
    form->addRow(QString(), autoExposureCheck); // 自动曝光
    form->addRow(QString(), clippingCheck); // 剪切
    form->addRow(QStringLiteral("默认导出格式："), formatCombo); // 格式
    form->addRow(QStringLiteral("默认 JPEG 质量："), qualitySpin); // 质量
    form->addRow(QStringLiteral("默认导出目录："), dirRow); // 目录
    form->addRow(QStringLiteral("文件名模板："), patternEdit); // 模板
    layout->addLayout(form); // 加入
    // 说明
    QLabel* hint = new QLabel(QStringLiteral("模板可用占位符：%name% 原名、%film% 胶片、%paper% 相纸、"
                                  "%date% 日期、%time% 时间、%index% 序号。"),
                              &dialog); // 提示
    hint->setWordWrap(true); // 自动换行
    hint->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(hint); // 加入
    layout->addStretch(1); // 弹簧
    // 底部按钮
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); // 按钮
    QPushButton* resetButton = box->addButton(QStringLiteral("恢复默认"), QDialogButtonBox::ResetRole); // 重置
    layout->addWidget(box); // 加入
    QObject::connect(dirBrowse, &QPushButton::clicked, &dialog, [&]()
    {
        // 浏览
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择导出目录"), dirEdit->text()); // 选择
        if (!dir.isEmpty())
            dirEdit->setText(dir); // 设置
    });
    QObject::connect(resetButton, &QPushButton::clicked, &dialog, [&]()
    {
        // 恢复默认
        themeCombo->setCurrentIndex(0); // 主题
        blurCheck->setChecked(true); // 模糊
        opacity.slider->setValue(int((88 - 15) / 85.0 * 1000)); // 透明度
        previewCombo->setCurrentIndex(2); // 1600
        threadsSpin->setValue(xuHardwareThreads()); // 线程
        undoSpin->setValue(80); // 撤销
        checkerSpin->setValue(12); // 棋盘格
        autoExposureCheck->setChecked(false); // 自动曝光
        clippingCheck->setChecked(true); // 剪切
        formatCombo->setCurrentIndex(0); // jpg
        qualitySpin->setValue(95); // 质量
        dirEdit->setText(QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport")); // 目录
        patternEdit->setText(QStringLiteral("%name%_%film%")); // 模板
    });
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 确定
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); // 取消
    if (dialog.exec() != QDialog::Accepted) // 取消
        return false; // 未修改
    // 写入设置
    xuSetSetting(XuKeys::Theme, themeCombo->currentIndex()); // 主题
    xuSetSetting(XuKeys::BlurEnabled, blurCheck->isChecked()); // 模糊
    xuSetSetting(XuKeys::GlassOpacity, int(std::lround(opacity.spin->value()))); // 透明度
    xuSetSetting(XuKeys::PreviewEdge, previewCombo->currentText().toInt()); // 预览
    xuSetSetting(XuKeys::Threads, threadsSpin->value()); // 线程
    xuSetSetting(XuKeys::MaxUndo, undoSpin->value()); // 撤销
    xuSetSetting(XuKeys::CheckerSize, checkerSpin->value()); // 棋盘格
    xuSetSetting(XuKeys::AutoExposure, autoExposureCheck->isChecked()); // 自动曝光
    xuSetSetting(XuKeys::ShowClipping, clippingCheck->isChecked()); // 剪切
    xuSetSetting(XuKeys::ExportFormat, formatCombo->currentText()); // 格式
    xuSetSetting(XuKeys::ExportQuality, qualitySpin->value()); // 质量
    xuSetSetting(XuKeys::ExportDir, dirEdit->text()); // 目录
    xuSetSetting(XuKeys::ExportPattern, patternEdit->text()); // 模板
    return true; // 已修改
}

// ------------------------------- 导出 --------------------------------------

// 导出对话框
bool xuShowExportDialog(QWidget* parent, const QSize& sourceSize, XuExportOptions& options)
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("导出成片")); // 标题
    dialog.resize(600, 460); // 尺寸
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 布局
    QFormLayout* form = new QFormLayout(); // 表单
    QComboBox* formatCombo = new QComboBox(&dialog); // 格式
    formatCombo->addItems({
        QStringLiteral("jpg"), QStringLiteral("png"), QStringLiteral("bmp"),
        QStringLiteral("tiff"), QStringLiteral("ico")
    }); // 选项
    formatCombo->setCurrentText(options.format); // 当前
    QSpinBox* qualitySpin = new QSpinBox(&dialog); // 质量
    qualitySpin->setRange(1, 100); // 范围
    qualitySpin->setValue(options.quality); // 当前
    QLineEdit* dirEdit = new QLineEdit(options.directory.isEmpty()
                                           ? xuSettingString(XuKeys::ExportDir,
                                                             QDir::homePath() + QStringLiteral(
                                                                 "/Pictures/XuVisionExport"))
                                           : options.directory,
                                       &dialog); // 目录
    QPushButton* dirBrowse = new QPushButton(QStringLiteral("浏览…"), &dialog); // 浏览
    QHBoxLayout* dirRow = new QHBoxLayout(); // 行
    dirRow->addWidget(dirEdit, 1); // 输入
    dirRow->addWidget(dirBrowse); // 按钮
    QLineEdit* patternEdit = new QLineEdit(options.pattern, &dialog); // 模板
    QCheckBox* resizeCheck = new QCheckBox(QStringLiteral("调整输出尺寸"), &dialog); // 缩放
    resizeCheck->setChecked(options.resize); // 当前
    QSpinBox* widthSpin = new QSpinBox(&dialog); // 宽
    widthSpin->setRange(16, 30000); // 范围
    widthSpin->setValue(options.width > 0 ? options.width : sourceSize.width()); // 当前
    QSpinBox* heightSpin = new QSpinBox(&dialog); // 高
    heightSpin->setRange(16, 30000); // 范围
    heightSpin->setValue(options.height > 0 ? options.height : sourceSize.height()); // 当前
    QCheckBox* watermarkCheck = new QCheckBox(QStringLiteral("包含水印（如已设置）"), &dialog); // 水印
    watermarkCheck->setChecked(options.includeWatermark); // 当前
    QCheckBox* sixteenCheck = new QCheckBox(QStringLiteral("16 位 TIFF（仅 TIFF 生效）"), &dialog); // 16 位
    sixteenCheck->setChecked(options.sixteenBit); // 当前
    QCheckBox* lutCheck = new QCheckBox(QStringLiteral("同时导出 33³ .cube 调色 LUT"), &dialog); // LUT
    lutCheck->setChecked(options.exportLut); // 当前
    QHBoxLayout* sizeRow = new QHBoxLayout(); // 尺寸行
    sizeRow->addWidget(new QLabel(QStringLiteral("宽"), &dialog)); // 标签
    sizeRow->addWidget(widthSpin); // 宽
    sizeRow->addWidget(new QLabel(QStringLiteral("高"), &dialog)); // 标签
    sizeRow->addWidget(heightSpin); // 高
    sizeRow->addStretch(1); // 弹簧
    form->addRow(QStringLiteral("输出格式："), formatCombo); // 格式
    form->addRow(QStringLiteral("JPEG 质量："), qualitySpin); // 质量
    form->addRow(QStringLiteral("输出目录："), dirRow); // 目录
    form->addRow(QStringLiteral("文件名模板："), patternEdit); // 模板
    form->addRow(QString(), resizeCheck); // 缩放
    form->addRow(QString(), sizeRow); // 尺寸
    form->addRow(QString(), watermarkCheck); // 水印
    form->addRow(QString(), sixteenCheck); // 16 位
    form->addRow(QString(), lutCheck); // LUT
    layout->addLayout(form); // 加入
    QLabel* sizeInfo = new QLabel(QStringLiteral("源图尺寸：%1 × %2").arg(sourceSize.width()).arg(sourceSize.height()),
                                  &dialog); // 信息
    sizeInfo->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(sizeInfo); // 加入
    QLabel* pathInfo = new QLabel(&dialog); // 路径预览
    pathInfo->setObjectName(QStringLiteral("valueLabel")); // 样式
    pathInfo->setWordWrap(true); // 换行
    layout->addWidget(pathInfo); // 加入
    layout->addStretch(1); // 弹簧
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); // 按钮
    layout->addWidget(box); // 加入
    // 实时更新路径预览
    auto refreshPath = [&]()
    {
        // 刷新
        const QString preview = xuBuildExportPath(dirEdit->text(), QStringLiteral("示例文件名.jpg"),
                                                  patternEdit->text(), QStringLiteral("Kodak Portra 400"),
                                                  QStringLiteral("Kodak Portra Endura"), 0,
                                                  formatCombo->currentText()); // 生成
        pathInfo->setText(QStringLiteral("将保存为：") + preview); // 显示
    };
    refreshPath(); // 初次
    QObject::connect(dirEdit, &QLineEdit::textChanged, &dialog, [&]()
    {
        refreshPath();
    }); // 目录变化
    QObject::connect(patternEdit, &QLineEdit::textChanged, &dialog, [&]()
    {
        refreshPath();
    }); // 模板变化
    QObject::connect(formatCombo, &QComboBox::currentTextChanged, &dialog, [&]()
    {
        refreshPath();
    }); // 格式变化
    QObject::connect(dirBrowse, &QPushButton::clicked, &dialog, [&]()
    {
        // 浏览
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择导出目录"), dirEdit->text()); // 选择
        if (!dir.isEmpty())
            dirEdit->setText(dir); // 设置
    });
    QObject::connect(resizeCheck, &QCheckBox::toggled, &dialog, [&](bool on)
    {
        // 缩放开关
        widthSpin->setEnabled(on); // 启用宽
        heightSpin->setEnabled(on); // 启用高
    });
    widthSpin->setEnabled(options.resize); // 初始状态
    heightSpin->setEnabled(options.resize); // 初始状态
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 确定
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); // 取消
    if (dialog.exec() != QDialog::Accepted) // 取消
        return false; // 返回
    options.format = formatCombo->currentText(); // 格式
    options.quality = qualitySpin->value(); // 质量
    options.directory = dirEdit->text(); // 目录
    options.pattern = patternEdit->text(); // 模板
    options.resize = resizeCheck->isChecked(); // 缩放
    options.width = widthSpin->value(); // 宽
    options.height = heightSpin->value(); // 高
    options.includeWatermark = watermarkCheck->isChecked(); // 水印
    options.sixteenBit = sixteenCheck->isChecked(); // 16 位
    options.exportLut = lutCheck->isChecked(); // LUT
    xuSetSetting(XuKeys::ExportDir, options.directory); // 记住目录
    xuSetSetting(XuKeys::ExportPattern, options.pattern); // 记住模板
    xuSetSetting(XuKeys::ExportFormat, options.format); // 记住格式
    xuSetSetting(XuKeys::ExportQuality, options.quality); // 记住质量
    return true; // 成功
}

// ------------------------------- 水印 --------------------------------------

// 水印对话框
bool xuShowWatermarkDialog(QWidget* parent, XuParams& params) // 水印
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("水印设置")); // 标题
    dialog.resize(600, 660); // 尺寸
    XuParams edit = params; // 编辑副本
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 布局
    QFormLayout* form = new QFormLayout(); // 表单
    QCheckBox* enableCheck = new QCheckBox(QStringLiteral("启用水印"), &dialog); // 开关
    enableCheck->setChecked(edit.wmEnabled); // 当前
    QLineEdit* textEdit = new QLineEdit(edit.wmText, &dialog); // 文字
    textEdit->setPlaceholderText(QStringLiteral("例如：© 2026 光影工坊  /  XuVision")); // 占位
    QFontComboBox* fontCombo = new QFontComboBox(&dialog); // 字体
    fontCombo->setCurrentFont(QFont(edit.wmFontFamily)); // 当前
    XuSliderRow sizeRow = xuMakeSliderRow(&dialog, QStringLiteral("字号（短边百分比）"), 1, 20, edit.wmSize, 0.5, 1,
                                          [&](double v)
                                          {
                                              edit.wmSize = v;
                                          }); // 字号
    XuSliderRow opacityRow = xuMakeSliderRow(&dialog, QStringLiteral("不透明度"), 0, 100, edit.wmOpacity, 1, 0,
                                             [&](double v)
                                             {
                                                 edit.wmOpacity = v;
                                             }); // 不透明度
    QPushButton* colorButton = new QPushButton(QStringLiteral("选择颜色"), &dialog); // 颜色按钮
    QColor watermarkColor = edit.wmColor; // 当前颜色
    auto refreshColor = [&]()
    {
        // 刷新
        colorButton->setStyleSheet(QStringLiteral("background:%1;color:%2;")
            .arg(xuCssColor(watermarkColor),
                 watermarkColor.lightness() > 128 ? QStringLiteral("#111") : QStringLiteral("#fff"))); // 样式
        edit.wmColor = watermarkColor; // 同步
    };
    refreshColor(); // 初始
    QComboBox* positionCombo = new QComboBox(&dialog); // 位置
    positionCombo->addItems({
        QStringLiteral("左上"), QStringLiteral("上中"), QStringLiteral("右上"),
        QStringLiteral("左中"), QStringLiteral("正中"), QStringLiteral("右中"),
        QStringLiteral("左下"), QStringLiteral("下中"), QStringLiteral("右下"),
        QStringLiteral("平铺")
    }); // 九宫格+平铺
    positionCombo->setCurrentIndex(xuClampInt(edit.wmPosition, 0, 9)); // 当前
    XuSliderRow rotationRow = xuMakeSliderRow(&dialog, QStringLiteral("旋转角度"), -90, 90, edit.wmRotation, 1, 0,
                                              [&](double v)
                                              {
                                                  edit.wmRotation = v;
                                              }); // 旋转
    XuSliderRow marginRow = xuMakeSliderRow(&dialog, QStringLiteral("边距（百分比）"), 0, 20, edit.wmMargin, 0.5, 1,
                                            [&](double v)
                                            {
                                                edit.wmMargin = v;
                                            }); // 边距
    QLineEdit* imageEdit = new QLineEdit(edit.wmImagePath, &dialog); // 图片路径
    QPushButton* imageBrowse = new QPushButton(QStringLiteral("选择图片水印…"), &dialog); // 浏览
    XuSliderRow imageScaleRow = xuMakeSliderRow(&dialog, QStringLiteral("图片宽度（百分比）"), 2, 80, edit.wmImageScale, 1, 0,
                                                [&](double v)
                                                {
                                                    edit.wmImageScale = v;
                                                }); // 图片比例
    QCheckBox* tileCheck = new QCheckBox(QStringLiteral("平铺（覆盖整张照片）"), &dialog); // 平铺
    tileCheck->setChecked(edit.wmTile); // 当前
    form->addRow(QString(), enableCheck); // 开关
    form->addRow(QStringLiteral("文字："), textEdit); // 文字
    form->addRow(QStringLiteral("字体："), fontCombo); // 字体
    form->addRow(QString(), sizeRow.widget); // 字号
    form->addRow(QString(), opacityRow.widget); // 不透明度
    form->addRow(QStringLiteral("颜色："), colorButton); // 颜色
    form->addRow(QStringLiteral("位置："), positionCombo); // 位置
    form->addRow(QString(), rotationRow.widget); // 旋转
    form->addRow(QString(), marginRow.widget); // 边距
    form->addRow(QStringLiteral("图片水印："), imageEdit); // 图片
    form->addRow(QString(), imageBrowse); // 浏览
    form->addRow(QString(), imageScaleRow.widget); // 图片比例
    form->addRow(QString(), tileCheck); // 平铺
    layout->addLayout(form); // 加入
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); // 按钮
    layout->addWidget(box); // 加入
    QObject::connect(colorButton, &QPushButton::clicked, &dialog, [&]()
    {
        // 选色
        const QColor picked = QColorDialog::getColor(watermarkColor, &dialog, QStringLiteral("水印颜色"),
                                                     QColorDialog::ShowAlphaChannel); // 选择
        if (picked.isValid())
        {
            watermarkColor = picked;
            refreshColor();
        } // 更新
    });
    QObject::connect(imageBrowse, &QPushButton::clicked, &dialog, [&]()
    {
        // 选图
        const QString file = QFileDialog::getOpenFileName(&dialog, QStringLiteral("选择水印图片"), QString(),
                                                          QStringLiteral(
                                                              "图片 (*.png *.jpg *.jpeg *.bmp *.ico);;所有文件 (*.*)")); // 选择
        if (!file.isEmpty())
            imageEdit->setText(file); // 设置
    });
    QObject::connect(tileCheck, &QCheckBox::toggled, &dialog, [&](bool on)
    {
        // 平铺开关
        positionCombo->setEnabled(!on); // 平铺时禁用位置
    });
    positionCombo->setEnabled(!tileCheck->isChecked()); // 初始
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 确定
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); // 取消
    if (dialog.exec() != QDialog::Accepted) // 取消
        return false; // 返回
    edit.wmEnabled = enableCheck->isChecked(); // 开关
    edit.wmText = textEdit->text(); // 文字
    edit.wmFontFamily = fontCombo->currentFont().family(); // 字体
    edit.wmColor = watermarkColor; // 颜色
    edit.wmPosition = positionCombo->currentIndex(); // 位置
    edit.wmImagePath = imageEdit->text(); // 图片
    edit.wmTile = tileCheck->isChecked(); // 平铺
    params = edit; // 写回
    return true; // 成功
}

// ------------------------------- 缩放 --------------------------------------

// 缩放对话框
bool xuShowResizeDialog(QWidget* parent, const QSize& sourceSize,
                        int& width, int& height, bool& keepAspect) // 缩放
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("调整图像尺寸")); // 标题
    dialog.resize(420, 240); // 尺寸
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 布局
    QFormLayout* form = new QFormLayout(); // 表单
    QSpinBox* widthSpin = new QSpinBox(&dialog); // 宽
    widthSpin->setRange(16, 30000); // 范围
    widthSpin->setValue(width > 0 ? width : sourceSize.width()); // 当前
    QSpinBox* heightSpin = new QSpinBox(&dialog); // 高
    heightSpin->setRange(16, 30000); // 范围
    heightSpin->setValue(height > 0 ? height : sourceSize.height()); // 当前
    QCheckBox* aspectCheck = new QCheckBox(QStringLiteral("保持宽高比"), &dialog); // 比例
    aspectCheck->setChecked(keepAspect); // 当前
    form->addRow(QStringLiteral("宽度："), widthSpin); // 加入
    form->addRow(QStringLiteral("高度："), heightSpin); // 加入
    form->addRow(QString(), aspectCheck); // 加入
    layout->addLayout(form); // 加入
    QLabel* hint = new QLabel(QStringLiteral("源图尺寸：%1 × %2").arg(sourceSize.width()).arg(sourceSize.height()),
                              &dialog); // 提示
    hint->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(hint); // 加入
    layout->addStretch(1); // 弹簧
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); // 按钮
    layout->addWidget(box); // 加入
    // 宽高联动
    double ratio = sourceSize.height() > 0 ? double(sourceSize.width()) / sourceSize.height() : 1.0; // 比例
    QObject::connect(widthSpin, QOverload<int>::of(&QSpinBox::valueChanged), &dialog, [&](int value)
    {
        // 宽变化
        if (aspectCheck->isChecked() && ratio > 1e-6) // 保持比例
        {
            QSignalBlocker blocker(heightSpin); // 阻止回环
            heightSpin->setValue(int(std::lround(value / ratio))); // 计算高
        }
    });
    QObject::connect(heightSpin, QOverload<int>::of(&QSpinBox::valueChanged), &dialog, [&](int value)
    {
        // 高变化
        if (aspectCheck->isChecked() && ratio > 1e-6) // 保持比例
        {
            QSignalBlocker blocker(widthSpin); // 阻止回环
            widthSpin->setValue(int(std::lround(value * ratio))); // 计算宽
        }
    });
    QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); // 确定
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); // 取消
    if (dialog.exec() != QDialog::Accepted) // 取消
        return false; // 返回
    width = widthSpin->value(); // 宽
    height = heightSpin->value(); // 高
    keepAspect = aspectCheck->isChecked(); // 比例
    return true; // 成功
}

// ===================== 实现原文：src/xu_batch.cpp =====================
// -----------------------------------------------------------------------------
// xu_batch.cpp —— 批量处理实现与对话框
// 作者：徐某
// -----------------------------------------------------------------------------

#include <QComboBox>        // 下拉
#include <QDialog>          // 对话框
#include <QDialogButtonBox> // 按钮盒
#include <QDir>             // 目录
#include <QFileDialog>      // 文件对话框
#include <QFileInfo>        // 文件信息
#include <QFormLayout>      // 表单布局
#include <QHBoxLayout>      // 水平布局
#include <QLabel>           // 标签
#include <QLineEdit>        // 输入框
#include <QListWidget>      // 列表
#include <QMessageBox>      // 消息框
#include <QProgressBar>     // 进度条
#include <QPushButton>      // 按钮
#include <QSpinBox>         // 数值框
#include <QApplication>     // 应用
#include <QVBoxLayout>      // 垂直布局

// 批量执行
bool XuBatchRunner::run(const XuBatchJob& job,
                        const std::function<void(const XuBatchProgress&)>& progress,
                        QString* error) // 执行
{
    if (job.files.isEmpty()) // 没有文件
    {
        if (error)
            *error = QStringLiteral("没有待处理的文件"); // 错误
        return false; // 失败
    }
    int success = 0; // 成功数
    for (int i = 0; i < job.files.size(); ++i) // 逐个
    {
        XuBatchProgress p; // 进度
        p.index = i; // 序号
        p.total = job.files.size(); // 总数
        p.file = job.files[i]; // 文件
        if (progress) // 回调
            progress(p); // 开始
        QString loadError; // 读取错误
        QImage image = xuLoadImage(job.files[i], &loadError); // 读取
        if (image.isNull()) // 失败
        {
            p.message = loadError; // 记录
            if (progress)
                progress(p); // 通知
            continue; // 下一个
        }
        XuParams params = job.params; // 复制参数
        if (job.resize) // 批量缩放覆盖
        {
            params.resizeEnabled = true; // 开启
            params.resizeWidth = job.width; // 宽
            params.resizeHeight = job.height; // 高
            params.resizeKeepAspect = true; // 保持比例
        }
        QImage result = XuEngine::renderPipeline(image, params, false); // 渲染
        // 输出路径
        const XuFilmProfile* film = xuFindFilm(params.filmStock); // 胶片
        const XuPrintProfile* paper = xuFindPrint(params.printStock); // 相纸
        const QString filmName = film ? film->nameEn : QStringLiteral("digital"); // 胶片名
        const QString paperName = paper ? paper->nameEn : QStringLiteral("paper"); // 相纸名
        const QString out = xuBuildExportPath(job.outputDir, job.files[i], job.pattern,
                                              filmName, paperName, i, job.format); // 路径
        QString saveError; // 保存错误
        const bool ok = xuSaveImage(result, out, job.quality, &saveError); // 保存
        if (ok && params.exportKeepMetadata && job.format.startsWith(QStringLiteral("jpg"))) // 保留拍摄信息
            xuEmbedExif(out, job.files[i], nullptr); // 复制 EXIF
        p.ok = ok; // 结果
        p.output = out; // 路径
        p.message = ok ? QStringLiteral("完成") : saveError; // 信息
        if (ok) // 成功
            ++success; // 计数
        if (progress) // 回调
            progress(p); // 通知
        QApplication::processEvents(); // 保持界面响应
    }
    if (error && success == 0) // 全部失败
        *error = QStringLiteral("所有文件都处理失败"); // 错误
    return success > 0; // 至少成功一个
}

// 批处理对话框
void xuShowBatchDialog(QWidget* parent, const QStringList& initialFiles, const XuParams& params)
{
    QDialog dialog(parent); // 对话框
    dialog.setWindowTitle(QStringLiteral("批量处理")); // 标题
    dialog.resize(720, 560); // 尺寸
    QVBoxLayout* layout = new QVBoxLayout(&dialog); // 主布局
    layout->setSpacing(8); // 间距
    layout->addWidget(new QLabel(QStringLiteral("待处理文件（可拖入或添加）："), &dialog)); // 说明
    QListWidget* list = new QListWidget(&dialog); // 文件列表
    list->setSelectionMode(QAbstractItemView::ExtendedSelection); // 多选
    for (const QString& file : initialFiles) // 初始文件
        list->addItem(file); // 加入
    layout->addWidget(list, 1); // 加入布局
    // 文件操作按钮
    QHBoxLayout* fileButtons = new QHBoxLayout(); // 布局
    QPushButton* addFiles = new QPushButton(QStringLiteral("添加文件…"), &dialog); // 添加
    QPushButton* addFolder = new QPushButton(QStringLiteral("添加文件夹…"), &dialog); // 文件夹
    QPushButton* remove = new QPushButton(QStringLiteral("移除选中"), &dialog); // 移除
    QPushButton* clear = new QPushButton(QStringLiteral("清空"), &dialog); // 清空
    fileButtons->addWidget(addFiles); // 加入
    fileButtons->addWidget(addFolder); // 加入
    fileButtons->addWidget(remove); // 加入
    fileButtons->addStretch(1); // 弹簧
    fileButtons->addWidget(clear); // 加入
    layout->addLayout(fileButtons); // 加入
    // 参数区
    QFormLayout* form = new QFormLayout(); // 表单
    QComboBox* presetCombo = new QComboBox(&dialog); // 预设
    presetCombo->addItem(QStringLiteral("使用当前调整")); // 当前
    presetCombo->addItems(xuPresetNames()); // 内置与用户预设
    QLineEdit* outputDir = new QLineEdit(QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport"), &dialog);
    // 输出目录
    QHBoxLayout* dirRow = new QHBoxLayout(); // 目录行
    QPushButton* browse = new QPushButton(QStringLiteral("浏览…"), &dialog); // 浏览
    dirRow->addWidget(outputDir, 1); // 输入
    dirRow->addWidget(browse); // 按钮
    QComboBox* formatCombo = new QComboBox(&dialog); // 格式
    formatCombo->addItems({
        QStringLiteral("jpg"), QStringLiteral("png"), QStringLiteral("bmp"), QStringLiteral("tiff")
    }); // 格式列表
    QSpinBox* quality = new QSpinBox(&dialog); // 质量
    quality->setRange(1, 100); // 范围
    quality->setValue(params.exportQuality); // 默认
    QLineEdit* pattern = new QLineEdit(params.exportFileNamePattern, &dialog); // 模板
    form->addRow(QStringLiteral("使用预设："), presetCombo); // 加入
    form->addRow(QStringLiteral("输出目录："), dirRow); // 加入
    form->addRow(QStringLiteral("输出格式："), formatCombo); // 加入
    form->addRow(QStringLiteral("JPEG 质量："), quality); // 加入
    form->addRow(QStringLiteral("文件名模板："), pattern); // 加入
    layout->addLayout(form); // 加入
    QProgressBar* progressBar = new QProgressBar(&dialog); // 进度条
    progressBar->setRange(0, 100); // 范围
    progressBar->setValue(0); // 初值
    layout->addWidget(progressBar); // 加入
    QLabel* logLabel = new QLabel(QStringLiteral("准备就绪"), &dialog); // 日志
    logLabel->setObjectName(QStringLiteral("hintLabel")); // 样式
    layout->addWidget(logLabel); // 加入
    // 底部按钮
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Close, &dialog); // 关闭
    QPushButton* start = box->addButton(QStringLiteral("开始处理"), QDialogButtonBox::AcceptRole); // 开始
    layout->addWidget(box); // 加入
    // 文件操作连接
    QObject::connect(addFiles, &QPushButton::clicked, &dialog, [&]()
    {
        // 添加文件
        const QStringList files = QFileDialog::getOpenFileNames(&dialog, QStringLiteral("选择图片"),
                                                                QString(), xuOpenFileFilter()); // 选择
        for (const QString& f : files)
            if (list->findItems(f, Qt::MatchExactly).isEmpty())
                list->addItem(f); // 去重加入
    });
    QObject::connect(addFolder, &QPushButton::clicked, &dialog, [&]()
    {
        // 添加文件夹
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择文件夹")); // 选择
        if (dir.isEmpty())
            return; // 取消
        const QDir d(dir); // 目录
        const QStringList filters = {
            QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
            QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
            QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef")
        }; // 过滤
        for (const QFileInfo& info : d.entryInfoList(filters, QDir::Files)) // 遍历
            list->addItem(info.absoluteFilePath()); // 加入
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&]()
    {
        // 移除
        for (QListWidgetItem* item : list->selectedItems()) // 选中项
            delete item; // 删除
    });
    QObject::connect(clear, &QPushButton::clicked, &dialog, [&]()
    {
        list->clear();
    }); // 清空
    QObject::connect(browse, &QPushButton::clicked, &dialog, [&]()
    {
        // 浏览输出目录
        const QString dir = QFileDialog::getExistingDirectory(&dialog, QStringLiteral("选择输出目录"), outputDir->text());
        // 选择
        if (!dir.isEmpty())
            outputDir->setText(dir); // 设置
    });
    // 开始处理
    QObject::connect(start, &QPushButton::clicked, &dialog, [&]()
    {
        // 点击
        if (list->count() == 0) // 没有文件
        {
            QMessageBox::information(&dialog, QStringLiteral("批处理"), QStringLiteral("请先添加文件")); // 提示
            return; // 返回
        }
        XuBatchJob job; // 任务
        for (int i = 0; i < list->count(); ++i) // 收集文件
            job.files << list->item(i)->text(); // 路径
        job.params = params; // 当前参数
        bool found = false; // 找预设
        if (presetCombo->currentIndex() > 0) // 选了预设
        {
            const QString name = presetCombo->currentText(); // 名称
            const XuParams preset = xuPresetByName(name, &found); // 读取
            if (found)
                job.params = preset; // 覆盖
        }
        job.outputDir = outputDir->text(); // 输出目录
        job.format = formatCombo->currentText(); // 格式
        job.quality = quality->value(); // 质量
        job.pattern = pattern->text(); // 模板
        start->setEnabled(false); // 禁用按钮
        QString error; // 错误
        XuBatchRunner::run(job, [&](const XuBatchProgress& p)
                           {
                               // 执行
                               progressBar->setValue(int(100.0 * (p.index + 1) / std::max(1, p.total))); // 进度
                               logLabel->setText(QStringLiteral("[%1/%2] %3 → %4")
                                                 .arg(p.index + 1)
                                                 .arg(p.total)
                                                 .arg(QFileInfo(p.file).fileName(), p.message)); // 日志
                               QApplication::processEvents(); // 刷新界面
                           },
                           &error);
        start->setEnabled(true); // 恢复按钮
        if (!error.isEmpty()) // 有错误
            QMessageBox::warning(&dialog, QStringLiteral("批处理"), error); // 提示
        else // 成功
            QMessageBox::information(&dialog, QStringLiteral("批处理"), QStringLiteral("全部处理完成")); // 提示
    });
    dialog.exec(); // 显示
}

// ===================== 实现原文：src/xu_mainwindow.cpp =====================
// -----------------------------------------------------------------------------
// xu_mainwindow.cpp —— 主窗口实现
// 作者：徐某
// 说明：本文件把界面、参数、渲染、导出串成完整工作流，并处理无边框窗口的
//       拖动/缩放、真实玻璃背景、主题切换、拖放导入、撤销重做等交互细节。
// -----------------------------------------------------------------------------
/********************************************************************************
** Form generated from reading UI file 'mainwindow.ui'
**
** Created by: Qt User Interface Compiler version 6.9.2
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QtCore/QVariant>
#include <QtGui/QAction>
#include <QtGui/QIcon>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_MainWindow
{
public:
    QAction* actionOpen;
    QAction* actionOpenFolder;
    QAction* actionPaste;
    QAction* actionSave;
    QAction* actionSaveAs;
    QAction* actionExport;
    QAction* actionBatch;
    QAction* actionQuit;
    QAction* actionUndo;
    QAction* actionRedo;
    QAction* actionCopySettings;
    QAction* actionPasteSettings;
    QAction* actionReset;
    QAction* actionSettings;
    QAction* actionZoomIn;
    QAction* actionZoomOut;
    QAction* actionFit;
    QAction* actionActual;
    QAction* actionCompare;
    QAction* actionHistogram;
    QAction* actionFilmstrip;
    QAction* actionFullscreen;
    QAction* actionAbout;
    QAction* actionAboutQt;
    QAction* actionPrev;
    QAction* actionNext;
    QAction* actionWbPick;
    QAction* actionFaceDetect;
    QWidget* centralWidget;
    QVBoxLayout* rootLayout;
    QWidget* titleBar;
    QHBoxLayout* titleLayout;
    QLabel* logoLabel;
    QLabel* brandLabel;
    QLabel* brandSubLabel;
    QSpacerItem* brandSpacer;
    QToolButton* btnMenuFile;
    QToolButton* btnMenuEdit;
    QToolButton* btnMenuView;
    QToolButton* btnMenuFilter;
    QToolButton* btnMenuHelp;
    QSpacerItem* titleSpacer;
    QToolButton* btnMin;
    QToolButton* btnMax;
    QToolButton* btnClose;
    QWidget* contentWidget;
    QHBoxLayout* contentLayout;
    QWidget* leftPanel;
    QVBoxLayout* leftLayout;
    QLabel* leftHeader;
    QTabWidget* leftTabs;
    QWidget* tabQuick;
    QVBoxLayout* tabQuickLayout;
    QWidget* tabFilm;
    QVBoxLayout* tabFilmLayout;
    QWidget* tabTone;
    QVBoxLayout* tabToneLayout;
    QWidget* tabColor;
    QVBoxLayout* tabColorLayout;
    QWidget* tabDetail;
    QVBoxLayout* tabDetailLayout;
    QWidget* tabEffects;
    QVBoxLayout* tabEffectsLayout;
    QWidget* tabGeometry;
    QVBoxLayout* tabGeometryLayout;
    QWidget* tabCv;
    QVBoxLayout* tabCvLayout;
    QWidget* tabPresets;
    QVBoxLayout* tabPresetsLayout;
    QWidget* tabImport;
    QVBoxLayout* tabImportLayout;
    QWidget* centerPanel;
    QVBoxLayout* centerLayout;
    QWidget* viewerHost;
    QWidget* filmstripHost;
    QWidget* rightPanel;
    QVBoxLayout* rightLayout;
    QLabel* rightHeader;
    QWidget* histogramHost;
    QWidget* curveHost;
    QLabel* infoLabel;
    QWidget* rightActions;
    QHBoxLayout* rightActionsLayout;
    QPushButton* btnExportQuick;
    QPushButton* btnBatchQuick;
    QSpacerItem* rightSpacer;
    QWidget* bottomBar;
    QHBoxLayout* bottomLayout;
    QLabel* statusInfo;
    QSpacerItem* bottomSpacer;
    QLabel* statusBackend;
    QLabel* statusZoom;
    QLabel* statusRender;
    QMenuBar* menuBar;
    QMenu* menuFile;
    QMenu* menuEdit;
    QMenu* menuView;
    QMenu* menuHelp;

    void setupUi(QMainWindow* MainWindow)
    {
        if (MainWindow->objectName().isEmpty())
            MainWindow->setObjectName("MainWindow");
        MainWindow->resize(1500, 920);
        QIcon icon;
        icon.addFile(QString::fromUtf8(":/icons/app.ico"), QSize(), QIcon::Mode::Normal, QIcon::State::Off);
        MainWindow->setWindowIcon(icon);
        actionOpen = new QAction(MainWindow);
        actionOpen->setObjectName("actionOpen");
        actionOpenFolder = new QAction(MainWindow);
        actionOpenFolder->setObjectName("actionOpenFolder");
        actionPaste = new QAction(MainWindow);
        actionPaste->setObjectName("actionPaste");
        actionSave = new QAction(MainWindow);
        actionSave->setObjectName("actionSave");
        actionSaveAs = new QAction(MainWindow);
        actionSaveAs->setObjectName("actionSaveAs");
        actionExport = new QAction(MainWindow);
        actionExport->setObjectName("actionExport");
        actionBatch = new QAction(MainWindow);
        actionBatch->setObjectName("actionBatch");
        actionQuit = new QAction(MainWindow);
        actionQuit->setObjectName("actionQuit");
        actionUndo = new QAction(MainWindow);
        actionUndo->setObjectName("actionUndo");
        actionRedo = new QAction(MainWindow);
        actionRedo->setObjectName("actionRedo");
        actionCopySettings = new QAction(MainWindow);
        actionCopySettings->setObjectName("actionCopySettings");
        actionPasteSettings = new QAction(MainWindow);
        actionPasteSettings->setObjectName("actionPasteSettings");
        actionReset = new QAction(MainWindow);
        actionReset->setObjectName("actionReset");
        actionSettings = new QAction(MainWindow);
        actionSettings->setObjectName("actionSettings");
        actionZoomIn = new QAction(MainWindow);
        actionZoomIn->setObjectName("actionZoomIn");
        actionZoomOut = new QAction(MainWindow);
        actionZoomOut->setObjectName("actionZoomOut");
        actionFit = new QAction(MainWindow);
        actionFit->setObjectName("actionFit");
        actionActual = new QAction(MainWindow);
        actionActual->setObjectName("actionActual");
        actionCompare = new QAction(MainWindow);
        actionCompare->setObjectName("actionCompare");
        actionCompare->setCheckable(true);
        actionHistogram = new QAction(MainWindow);
        actionHistogram->setObjectName("actionHistogram");
        actionHistogram->setCheckable(true);
        actionHistogram->setChecked(true);
        actionFilmstrip = new QAction(MainWindow);
        actionFilmstrip->setObjectName("actionFilmstrip");
        actionFilmstrip->setCheckable(true);
        actionFilmstrip->setChecked(true);
        actionFullscreen = new QAction(MainWindow);
        actionFullscreen->setObjectName("actionFullscreen");
        actionAbout = new QAction(MainWindow);
        actionAbout->setObjectName("actionAbout");
        actionAboutQt = new QAction(MainWindow);
        actionAboutQt->setObjectName("actionAboutQt");
        actionPrev = new QAction(MainWindow);
        actionPrev->setObjectName("actionPrev");
        actionNext = new QAction(MainWindow);
        actionNext->setObjectName("actionNext");
        actionWbPick = new QAction(MainWindow);
        actionWbPick->setObjectName("actionWbPick");
        actionFaceDetect = new QAction(MainWindow);
        actionFaceDetect->setObjectName("actionFaceDetect");
        centralWidget = new QWidget(MainWindow);
        centralWidget->setObjectName("centralWidget");
        rootLayout = new QVBoxLayout(centralWidget);
        rootLayout->setSpacing(8);
        rootLayout->setObjectName("rootLayout");
        rootLayout->setContentsMargins(10, 8, 10, 8);
        titleBar = new QWidget(centralWidget);
        titleBar->setObjectName("titleBar");
        titleBar->setMinimumSize(QSize(0, 46));
        titleBar->setMaximumSize(QSize(16777215, 46));
        titleLayout = new QHBoxLayout(titleBar);
        titleLayout->setSpacing(8);
        titleLayout->setObjectName("titleLayout");
        titleLayout->setContentsMargins(12, 4, 6, 4);
        logoLabel = new QLabel(titleBar);
        logoLabel->setObjectName("logoLabel");
        logoLabel->setMinimumSize(QSize(32, 32));
        logoLabel->setMaximumSize(QSize(32, 32));
        logoLabel->setScaledContents(true);

        titleLayout->addWidget(logoLabel);

        brandLabel = new QLabel(titleBar);
        brandLabel->setObjectName("brandLabel");
        brandLabel->setProperty("objectName", QVariant(QString::fromUtf8("brandTitle")));

        titleLayout->addWidget(brandLabel);

        brandSubLabel = new QLabel(titleBar);
        brandSubLabel->setObjectName("brandSubLabel");
        brandSubLabel->setProperty("objectName", QVariant(QString::fromUtf8("brandSub")));

        titleLayout->addWidget(brandSubLabel);

        brandSpacer = new QSpacerItem(20, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);

        titleLayout->addItem(brandSpacer);

        btnMenuFile = new QToolButton(titleBar);
        btnMenuFile->setObjectName("btnMenuFile");
        btnMenuFile->setToolButtonStyle(Qt::ToolButtonTextOnly);

        titleLayout->addWidget(btnMenuFile);

        btnMenuEdit = new QToolButton(titleBar);
        btnMenuEdit->setObjectName("btnMenuEdit");

        titleLayout->addWidget(btnMenuEdit);

        btnMenuView = new QToolButton(titleBar);
        btnMenuView->setObjectName("btnMenuView");

        titleLayout->addWidget(btnMenuView);

        btnMenuFilter = new QToolButton(titleBar);
        btnMenuFilter->setObjectName("btnMenuFilter");

        titleLayout->addWidget(btnMenuFilter);

        btnMenuHelp = new QToolButton(titleBar);
        btnMenuHelp->setObjectName("btnMenuHelp");

        titleLayout->addWidget(btnMenuHelp);

        titleSpacer = new QSpacerItem(12, 20, QSizePolicy::Policy::Fixed, QSizePolicy::Policy::Minimum);

        titleLayout->addItem(titleSpacer);

        btnMin = new QToolButton(titleBar);
        btnMin->setObjectName("btnMin");
        btnMin->setProperty("objectName", QVariant(QString::fromUtf8("windowButton")));

        titleLayout->addWidget(btnMin);

        btnMax = new QToolButton(titleBar);
        btnMax->setObjectName("btnMax");
        btnMax->setProperty("objectName", QVariant(QString::fromUtf8("windowButton")));

        titleLayout->addWidget(btnMax);

        btnClose = new QToolButton(titleBar);
        btnClose->setObjectName("btnClose");
        btnClose->setProperty("objectName", QVariant(QString::fromUtf8("closeButton")));

        titleLayout->addWidget(btnClose);

        rootLayout->addWidget(titleBar);

        contentWidget = new QWidget(centralWidget);
        contentWidget->setObjectName("contentWidget");
        contentLayout = new QHBoxLayout(contentWidget);
        contentLayout->setSpacing(8);
        contentLayout->setObjectName("contentLayout");
        contentLayout->setContentsMargins(0, 0, 0, 0);
        leftPanel = new QWidget(contentWidget);
        leftPanel->setObjectName("leftPanel");
        leftPanel->setMinimumSize(QSize(300, 0));
        leftPanel->setMaximumSize(QSize(380, 16777215));
        leftLayout = new QVBoxLayout(leftPanel);
        leftLayout->setSpacing(8);
        leftLayout->setObjectName("leftLayout");
        leftLayout->setContentsMargins(10, 10, 10, 10);
        leftHeader = new QLabel(leftPanel);
        leftHeader->setObjectName("leftHeader");
        leftHeader->setProperty("objectName", QVariant(QString::fromUtf8("sectionTitle")));

        leftLayout->addWidget(leftHeader);

        leftTabs = new QTabWidget(leftPanel);
        leftTabs->setObjectName("leftTabs");
        leftTabs->setDocumentMode(true);
        tabQuick = new QWidget();
        tabQuick->setObjectName("tabQuick");
        tabQuickLayout = new QVBoxLayout(tabQuick);
        tabQuickLayout->setObjectName("tabQuickLayout");
        tabQuickLayout->setContentsMargins(0, 0, 0, 0);
        leftTabs->addTab(tabQuick, QString());
        tabFilm = new QWidget();
        tabFilm->setObjectName("tabFilm");
        tabFilmLayout = new QVBoxLayout(tabFilm);
        tabFilmLayout->setObjectName("tabFilmLayout");
        leftTabs->addTab(tabFilm, QString());
        tabTone = new QWidget();
        tabTone->setObjectName("tabTone");
        tabToneLayout = new QVBoxLayout(tabTone);
        tabToneLayout->setObjectName("tabToneLayout");
        leftTabs->addTab(tabTone, QString());
        tabColor = new QWidget();
        tabColor->setObjectName("tabColor");
        tabColorLayout = new QVBoxLayout(tabColor);
        tabColorLayout->setObjectName("tabColorLayout");
        leftTabs->addTab(tabColor, QString());
        tabDetail = new QWidget();
        tabDetail->setObjectName("tabDetail");
        tabDetailLayout = new QVBoxLayout(tabDetail);
        tabDetailLayout->setObjectName("tabDetailLayout");
        leftTabs->addTab(tabDetail, QString());
        tabEffects = new QWidget();
        tabEffects->setObjectName("tabEffects");
        tabEffectsLayout = new QVBoxLayout(tabEffects);
        tabEffectsLayout->setObjectName("tabEffectsLayout");
        leftTabs->addTab(tabEffects, QString());
        tabGeometry = new QWidget();
        tabGeometry->setObjectName("tabGeometry");
        tabGeometryLayout = new QVBoxLayout(tabGeometry);
        tabGeometryLayout->setObjectName("tabGeometryLayout");
        leftTabs->addTab(tabGeometry, QString());
        tabCv = new QWidget();
        tabCv->setObjectName("tabCv");
        tabCvLayout = new QVBoxLayout(tabCv);
        tabCvLayout->setObjectName("tabCvLayout");
        leftTabs->addTab(tabCv, QString());
        tabPresets = new QWidget();
        tabPresets->setObjectName("tabPresets");
        tabPresetsLayout = new QVBoxLayout(tabPresets);
        tabPresetsLayout->setObjectName("tabPresetsLayout");
        leftTabs->addTab(tabPresets, QString());
        tabImport = new QWidget();
        tabImport->setObjectName("tabImport");
        tabImportLayout = new QVBoxLayout(tabImport);
        tabImportLayout->setObjectName("tabImportLayout");
        leftTabs->addTab(tabImport, QString());

        leftLayout->addWidget(leftTabs);

        contentLayout->addWidget(leftPanel);

        centerPanel = new QWidget(contentWidget);
        centerPanel->setObjectName("centerPanel");
        centerLayout = new QVBoxLayout(centerPanel);
        centerLayout->setSpacing(6);
        centerLayout->setObjectName("centerLayout");
        centerLayout->setContentsMargins(0, 0, 0, 0);
        viewerHost = new QWidget(centerPanel);
        viewerHost->setObjectName("viewerHost");
        QSizePolicy sizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Expanding);
        sizePolicy.setHorizontalStretch(1);
        sizePolicy.setVerticalStretch(1);
        sizePolicy.setHeightForWidth(viewerHost->sizePolicy().hasHeightForWidth());
        viewerHost->setSizePolicy(sizePolicy);

        centerLayout->addWidget(viewerHost);

        filmstripHost = new QWidget(centerPanel);
        filmstripHost->setObjectName("filmstripHost");
        filmstripHost->setMinimumSize(QSize(0, 100));
        filmstripHost->setMaximumSize(QSize(16777215, 104));

        centerLayout->addWidget(filmstripHost);

        contentLayout->addWidget(centerPanel);

        rightPanel = new QWidget(contentWidget);
        rightPanel->setObjectName("rightPanel");
        rightPanel->setMinimumSize(QSize(310, 0));
        rightPanel->setMaximumSize(QSize(400, 16777215));
        rightLayout = new QVBoxLayout(rightPanel);
        rightLayout->setSpacing(8);
        rightLayout->setObjectName("rightLayout");
        rightLayout->setContentsMargins(10, 10, 10, 10);
        rightHeader = new QLabel(rightPanel);
        rightHeader->setObjectName("rightHeader");
        rightHeader->setProperty("objectName", QVariant(QString::fromUtf8("sectionTitle")));

        rightLayout->addWidget(rightHeader);

        histogramHost = new QWidget(rightPanel);
        histogramHost->setObjectName("histogramHost");
        histogramHost->setMinimumSize(QSize(0, 120));
        histogramHost->setMaximumSize(QSize(16777215, 140));

        rightLayout->addWidget(histogramHost);

        curveHost = new QWidget(rightPanel);
        curveHost->setObjectName("curveHost");
        curveHost->setMinimumSize(QSize(0, 230));

        rightLayout->addWidget(curveHost);

        infoLabel = new QLabel(rightPanel);
        infoLabel->setObjectName("infoLabel");
        infoLabel->setAlignment(Qt::AlignLeading | Qt::AlignLeft | Qt::AlignTop);
        infoLabel->setWordWrap(true);
        infoLabel->setProperty("objectName", QVariant(QString::fromUtf8("hintLabel")));

        rightLayout->addWidget(infoLabel);

        rightActions = new QWidget(rightPanel);
        rightActions->setObjectName("rightActions");
        rightActionsLayout = new QHBoxLayout(rightActions);
        rightActionsLayout->setSpacing(6);
        rightActionsLayout->setObjectName("rightActionsLayout");
        btnExportQuick = new QPushButton(rightActions);
        btnExportQuick->setObjectName("btnExportQuick");
        btnExportQuick->setProperty("objectName", QVariant(QString::fromUtf8("accentButton")));

        rightActionsLayout->addWidget(btnExportQuick);

        btnBatchQuick = new QPushButton(rightActions);
        btnBatchQuick->setObjectName("btnBatchQuick");

        rightActionsLayout->addWidget(btnBatchQuick);

        rightLayout->addWidget(rightActions);

        rightSpacer = new QSpacerItem(20, 10, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        rightLayout->addItem(rightSpacer);

        contentLayout->addWidget(rightPanel);

        rootLayout->addWidget(contentWidget);

        bottomBar = new QWidget(centralWidget);
        bottomBar->setObjectName("bottomBar");
        bottomBar->setMinimumSize(QSize(0, 34));
        bottomBar->setMaximumSize(QSize(16777215, 34));
        bottomLayout = new QHBoxLayout(bottomBar);
        bottomLayout->setSpacing(10);
        bottomLayout->setObjectName("bottomLayout");
        bottomLayout->setContentsMargins(12, 2, 12, 2);
        statusInfo = new QLabel(bottomBar);
        statusInfo->setObjectName("statusInfo");
        statusInfo->setProperty("objectName", QVariant(QString::fromUtf8("hintLabel")));

        bottomLayout->addWidget(statusInfo);

        bottomSpacer = new QSpacerItem(20, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);

        bottomLayout->addItem(bottomSpacer);

        statusBackend = new QLabel(bottomBar);
        statusBackend->setObjectName("statusBackend");
        statusBackend->setProperty("objectName", QVariant(QString::fromUtf8("valueLabel")));

        bottomLayout->addWidget(statusBackend);

        statusZoom = new QLabel(bottomBar);
        statusZoom->setObjectName("statusZoom");
        statusZoom->setProperty("objectName", QVariant(QString::fromUtf8("valueLabel")));

        bottomLayout->addWidget(statusZoom);

        statusRender = new QLabel(bottomBar);
        statusRender->setObjectName("statusRender");
        statusRender->setProperty("objectName", QVariant(QString::fromUtf8("valueLabel")));

        bottomLayout->addWidget(statusRender);

        rootLayout->addWidget(bottomBar);

        MainWindow->setCentralWidget(centralWidget);
        menuBar = new QMenuBar(MainWindow);
        menuBar->setObjectName("menuBar");
        menuBar->setGeometry(QRect(0, 0, 1500, 0));
        menuBar->setVisible(false);
        menuFile = new QMenu(menuBar);
        menuFile->setObjectName("menuFile");
        menuEdit = new QMenu(menuBar);
        menuEdit->setObjectName("menuEdit");
        menuView = new QMenu(menuBar);
        menuView->setObjectName("menuView");
        menuHelp = new QMenu(menuBar);
        menuHelp->setObjectName("menuHelp");
        MainWindow->setMenuBar(menuBar);

        menuBar->addAction(menuFile->menuAction());
        menuBar->addAction(menuEdit->menuAction());
        menuBar->addAction(menuView->menuAction());
        menuBar->addAction(menuHelp->menuAction());
        menuFile->addAction(actionOpen);
        menuFile->addAction(actionOpenFolder);
        menuFile->addAction(actionPaste);
        menuFile->addSeparator();
        menuFile->addAction(actionSave);
        menuFile->addAction(actionSaveAs);
        menuFile->addAction(actionExport);
        menuFile->addAction(actionBatch);
        menuFile->addSeparator();
        menuFile->addAction(actionQuit);
        menuEdit->addAction(actionUndo);
        menuEdit->addAction(actionRedo);
        menuEdit->addSeparator();
        menuEdit->addAction(actionCopySettings);
        menuEdit->addAction(actionPasteSettings);
        menuEdit->addAction(actionReset);
        menuEdit->addSeparator();
        menuEdit->addAction(actionSettings);
        menuView->addAction(actionZoomIn);
        menuView->addAction(actionZoomOut);
        menuView->addAction(actionFit);
        menuView->addAction(actionActual);
        menuView->addSeparator();
        menuView->addAction(actionCompare);
        menuView->addAction(actionHistogram);
        menuView->addAction(actionFilmstrip);
        menuView->addSeparator();
        menuView->addAction(actionFullscreen);
        menuHelp->addAction(actionAbout);
        menuHelp->addAction(actionAboutQt);

        retranslateUi(MainWindow);

        leftTabs->setCurrentIndex(0);

        QMetaObject::connectSlotsByName(MainWindow);
    } // setupUi

    void retranslateUi(QMainWindow* MainWindow)
    {
        MainWindow->setWindowTitle(QCoreApplication::translate("MainWindow",
                                                               "\345\205\211\345\275\261\345\267\245\345\235\212 XuVision Studio",
                                                               nullptr));
        actionOpen->setText(QCoreApplication::translate("MainWindow",
                                                        "\346\211\223\345\274\200\345\233\276\347\211\207\342\200\246",
                                                        nullptr));
#if QT_CONFIG(shortcut)
        actionOpen->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+O", nullptr));
#endif // QT_CONFIG(shortcut)
        actionOpenFolder->setText(QCoreApplication::translate("MainWindow",
                                                              "\346\211\223\345\274\200\346\226\207\344\273\266\345\244\271\342\200\246",
                                                              nullptr));
        actionPaste->setText(QCoreApplication::translate("MainWindow",
                                                         "\344\273\216\345\211\252\350\264\264\346\235\277\347\262\230\350\264\264",
                                                         nullptr));
#if QT_CONFIG(shortcut)
        actionPaste->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Shift+V", nullptr));
#endif // QT_CONFIG(shortcut)
        actionSave->setText(QCoreApplication::translate("MainWindow", "\344\277\235\345\255\230", nullptr));
#if QT_CONFIG(shortcut)
        actionSave->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+S", nullptr));
#endif // QT_CONFIG(shortcut)
        actionSaveAs->setText(
            QCoreApplication::translate("MainWindow", "\345\217\246\345\255\230\344\270\272\342\200\246", nullptr));
#if QT_CONFIG(shortcut)
        actionSaveAs->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Shift+S", nullptr));
#endif // QT_CONFIG(shortcut)
        actionExport->setText(
            QCoreApplication::translate("MainWindow", "\345\257\274\345\207\272\342\200\246", nullptr));
#if QT_CONFIG(shortcut)
        actionExport->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+E", nullptr));
#endif // QT_CONFIG(shortcut)
        actionBatch->setText(
            QCoreApplication::translate("MainWindow", "\346\211\271\345\244\204\347\220\206\342\200\246", nullptr));
#if QT_CONFIG(shortcut)
        actionBatch->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+B", nullptr));
#endif // QT_CONFIG(shortcut)
        actionQuit->setText(QCoreApplication::translate("MainWindow", "\351\200\200\345\207\272", nullptr));
#if QT_CONFIG(shortcut)
        actionQuit->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Q", nullptr));
#endif // QT_CONFIG(shortcut)
        actionUndo->setText(QCoreApplication::translate("MainWindow", "\346\222\244\351\224\200", nullptr));
#if QT_CONFIG(shortcut)
        actionUndo->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Z", nullptr));
#endif // QT_CONFIG(shortcut)
        actionRedo->setText(QCoreApplication::translate("MainWindow", "\351\207\215\345\201\232", nullptr));
#if QT_CONFIG(shortcut)
        actionRedo->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Y", nullptr));
#endif // QT_CONFIG(shortcut)
        actionCopySettings->setText(
            QCoreApplication::translate("MainWindow", "\345\244\215\345\210\266\350\256\276\347\275\256", nullptr));
#if QT_CONFIG(shortcut)
        actionCopySettings->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Alt+C", nullptr));
#endif // QT_CONFIG(shortcut)
        actionPasteSettings->setText(
            QCoreApplication::translate("MainWindow", "\347\262\230\350\264\264\350\256\276\347\275\256", nullptr));
#if QT_CONFIG(shortcut)
        actionPasteSettings->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Alt+V", nullptr));
#endif // QT_CONFIG(shortcut)
        actionReset->setText(QCoreApplication::translate("MainWindow",
                                                         "\351\207\215\347\275\256\345\205\250\351\203\250\350\260\203\346\225\264",
                                                         nullptr));
#if QT_CONFIG(shortcut)
        actionReset->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Shift+R", nullptr));
#endif // QT_CONFIG(shortcut)
        actionSettings->setText(
            QCoreApplication::translate("MainWindow", "\351\246\226\351\200\211\351\241\271\342\200\246", nullptr));
#if QT_CONFIG(shortcut)
        actionSettings->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+,", nullptr));
#endif // QT_CONFIG(shortcut)
        actionZoomIn->setText(QCoreApplication::translate("MainWindow", "\346\224\276\345\244\247", nullptr));
#if QT_CONFIG(shortcut)
        actionZoomIn->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl++", nullptr));
#endif // QT_CONFIG(shortcut)
        actionZoomOut->setText(QCoreApplication::translate("MainWindow", "\347\274\251\345\260\217", nullptr));
#if QT_CONFIG(shortcut)
        actionZoomOut->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+-", nullptr));
#endif // QT_CONFIG(shortcut)
        actionFit->setText(QCoreApplication::translate("MainWindow", "\351\200\202\345\272\224\347\252\227\345\217\243",
                                                       nullptr));
#if QT_CONFIG(shortcut)
        actionFit->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+0", nullptr));
#endif // QT_CONFIG(shortcut)
        actionActual->setText(
            QCoreApplication::translate("MainWindow", "\345\256\236\351\231\205\345\244\247\345\260\217", nullptr));
#if QT_CONFIG(shortcut)
        actionActual->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+1", nullptr));
#endif // QT_CONFIG(shortcut)
        actionCompare->setText(
            QCoreApplication::translate("MainWindow", "\345\211\215\345\220\216\345\257\271\346\257\224", nullptr));
#if QT_CONFIG(shortcut)
        actionCompare->setShortcut(QCoreApplication::translate("MainWindow", "Backslash", nullptr));
#endif // QT_CONFIG(shortcut)
        actionHistogram->setText(QCoreApplication::translate("MainWindow",
                                                             "\346\230\276\347\244\272\347\233\264\346\226\271\345\233\276",
                                                             nullptr));
        actionFilmstrip->setText(QCoreApplication::translate("MainWindow",
                                                             "\346\230\276\347\244\272\350\203\266\347\211\207\346\235\241",
                                                             nullptr));
        actionFullscreen->setText(QCoreApplication::translate("MainWindow", "\345\205\250\345\261\217", nullptr));
#if QT_CONFIG(shortcut)
        actionFullscreen->setShortcut(QCoreApplication::translate("MainWindow", "F11", nullptr));
#endif // QT_CONFIG(shortcut)
        actionAbout->setText(QCoreApplication::translate("MainWindow",
                                                         "\345\205\263\344\272\216 \345\205\211\345\275\261\345\267\245\345\235\212\342\200\246",
                                                         nullptr));
        actionAboutQt->setText(
            QCoreApplication::translate("MainWindow", "\345\205\263\344\272\216 Qt\342\200\246", nullptr));
        actionPrev->setText(QCoreApplication::translate("MainWindow", "\344\270\212\344\270\200\345\274\240", nullptr));
#if QT_CONFIG(shortcut)
        actionPrev->setShortcut(QCoreApplication::translate("MainWindow", "Left", nullptr));
#endif // QT_CONFIG(shortcut)
        actionNext->setText(QCoreApplication::translate("MainWindow", "\344\270\213\344\270\200\345\274\240", nullptr));
#if QT_CONFIG(shortcut)
        actionNext->setShortcut(QCoreApplication::translate("MainWindow", "Right", nullptr));
#endif // QT_CONFIG(shortcut)
        actionWbPick->setText(QCoreApplication::translate("MainWindow",
                                                          "\347\231\275\345\271\263\350\241\241\345\220\270\347\256\241",
                                                          nullptr));
#if QT_CONFIG(shortcut)
        actionWbPick->setShortcut(QCoreApplication::translate("MainWindow", "W", nullptr));
#endif // QT_CONFIG(shortcut)
        actionFaceDetect->setText(
            QCoreApplication::translate("MainWindow", "\344\272\272\350\204\270\345\256\232\344\275\215", nullptr));
#if QT_CONFIG(shortcut)
        actionFaceDetect->setShortcut(QCoreApplication::translate("MainWindow", "F", nullptr));
#endif // QT_CONFIG(shortcut)
        brandLabel->setText(
            QCoreApplication::translate("MainWindow", "\345\205\211\345\275\261\345\267\245\345\235\212", nullptr));
        brandSubLabel->setText(QCoreApplication::translate("MainWindow",
                                                           "XuVision Studio \302\267 \350\203\266\347\211\207\344\270\216\346\225\260\345\255\227\346\232\227\346\210\277",
                                                           nullptr));
        btnMenuFile->setText(QCoreApplication::translate("MainWindow", "\346\226\207\344\273\266", nullptr));
        btnMenuEdit->setText(QCoreApplication::translate("MainWindow", "\347\274\226\350\276\221", nullptr));
        btnMenuView->setText(QCoreApplication::translate("MainWindow", "\350\247\206\345\233\276", nullptr));
        btnMenuFilter->setText(QCoreApplication::translate("MainWindow", "\346\273\244\351\225\234", nullptr));
        btnMenuHelp->setText(QCoreApplication::translate("MainWindow", "\345\270\256\345\212\251", nullptr));
        btnMin->setText(QCoreApplication::translate("MainWindow", "\342\200\224", nullptr));
        btnMax->setText(QCoreApplication::translate("MainWindow", "\342\226\241", nullptr));
        btnClose->setText(QCoreApplication::translate("MainWindow", "\342\234\225", nullptr));
        leftHeader->setText(QCoreApplication::translate("MainWindow",
                                                        "\346\232\227\346\210\277\345\267\245\344\275\234\345\217\260",
                                                        nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabQuick),
                             QCoreApplication::translate("MainWindow", "\345\277\253\351\200\237", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabFilm),
                             QCoreApplication::translate("MainWindow", "\350\203\266\347\211\207", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabTone),
                             QCoreApplication::translate("MainWindow", "\346\230\216\346\232\227", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabColor),
                             QCoreApplication::translate("MainWindow", "\351\242\234\350\211\262", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabDetail),
                             QCoreApplication::translate("MainWindow", "\347\273\206\350\212\202", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabEffects),
                             QCoreApplication::translate("MainWindow", "\347\211\271\346\225\210", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabGeometry),
                             QCoreApplication::translate("MainWindow", "\345\207\240\344\275\225", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabCv),
                             QCoreApplication::translate("MainWindow", "\350\247\206\350\247\211", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabPresets),
                             QCoreApplication::translate("MainWindow", "\351\242\204\350\256\276", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabImport),
                             QCoreApplication::translate("MainWindow", "\345\257\274\345\205\245", nullptr));
        rightHeader->setText(QCoreApplication::translate("MainWindow",
                                                         "\345\275\261\350\260\203\344\270\216\346\233\262\347\272\277",
                                                         nullptr));
        infoLabel->setText(QCoreApplication::translate("MainWindow",
                                                       "\347\255\211\345\276\205\350\275\275\345\205\245\347\205\247\347\211\207\342\200\246",
                                                       nullptr));
        btnExportQuick->setText(
            QCoreApplication::translate("MainWindow", "\345\257\274\345\207\272\346\210\220\347\211\207", nullptr));
        btnBatchQuick->setText(
            QCoreApplication::translate("MainWindow", "\346\211\271\345\244\204\347\220\206", nullptr));
        statusInfo->setText(QCoreApplication::translate("MainWindow", "\345\260\261\347\273\252", nullptr));
        statusBackend->setText(
            QCoreApplication::translate("MainWindow", "SIMD \302\267 \345\244\232\346\240\270", nullptr));
        statusZoom->setText(QCoreApplication::translate("MainWindow", "\351\200\202\345\272\224", nullptr));
        statusRender->setText(QCoreApplication::translate("MainWindow", "\342\200\224 ms", nullptr));
        menuFile->setTitle(QCoreApplication::translate("MainWindow", "\346\226\207\344\273\266", nullptr));
        menuEdit->setTitle(QCoreApplication::translate("MainWindow", "\347\274\226\350\276\221", nullptr));
        menuView->setTitle(QCoreApplication::translate("MainWindow", "\350\247\206\345\233\276", nullptr));
        menuHelp->setTitle(QCoreApplication::translate("MainWindow", "\345\270\256\345\212\251", nullptr));
    } // retranslateUi
};

namespace Ui
{
    class MainWindow : public Ui_MainWindow
    {
    };
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_MAINWINDOW_H



#include <QAction>                   // 动作
#include <QApplication>              // 应用
#include <QCheckBox>                 // 复选框
#include <QClipboard>                // 剪贴板
#include <QCloseEvent>               // 关闭事件
#include <QComboBox>                 // 下拉
#include <QCursor>                   // 光标
#include <QDir>                      // 目录
#include <QDragEnterEvent>           // 拖入
#include <QDropEvent>                // 放下
#include <QFileDialog>               // 文件对话框
#include <QFileInfo>                 // 文件信息
#include <QGuiApplication>           // 全局鼠标状态
#include <QHBoxLayout>               // 水平布局
#include <QInputDialog>              // 输入框
#include <QIcon>                     // 图标
#include <QLabel>                    // 标签
#include <QListWidget>               // 列表
#include <QMenu>                     // 菜单
#include <QMessageBox>               // 消息框
#include <QMimeData>                 // MIME
#include <QMouseEvent>               // 鼠标
#include <QPixmap>                   // 位图
#include <QPushButton>               // 按钮
#include <QScrollArea>               // 滚动区
#include <QScreen>                   // 屏幕
#include <QThreadPool>               // 线程池
#include <QToolButton>               // 工具按钮
#include <QUrl>                      // URL
#include <QVBoxLayout>               // 垂直布局
#include <QWindowStateChangeEvent>   // 状态变化
#include <QtConcurrent/QtConcurrent> // 并行
#include <cmath>                     // 数学

#ifdef Q_OS_WIN       // Windows
#ifndef NOMINMAX      // 防止宏
#define NOMINMAX      // 定义
#endif                // 结束
#include <windows.h>  // Win32
#include <windowsx.h> // 坐标宏
#endif                // 结束

// 清空布局（删除所有子控件）
static void clearLayout(QLayout* layout) // 清空
{
    if (!layout) // 空
        return; // 返回
    while (QLayoutItem* item = layout->takeAt(0)) // 逐个取出
    {
        if (QWidget* widget = item->widget()) // 子控件
            delete widget; // 删除
        if (QLayout* child = item->layout()) // 子布局
            clearLayout(child); // 递归清空
        delete item; // 删除项
    }
}

// 查找胶片中文名
static QString filmNameOf(const QString& id) // 胶片名
{
    const XuFilmProfile* profile = xuFindFilm(id); // 查找
    return profile ? profile->nameZh : QStringLiteral("无"); // 返回
}

// 查找相纸中文名
static QString paperNameOf(const QString& id) // 相纸名
{
    const XuPrintProfile* profile = xuFindPrint(id); // 查找
    return profile ? profile->nameZh : QStringLiteral("无"); // 返回
}

// 判断后缀是否为可打开图片
static bool isSupportedImage(const QString& path) // 判断
{
    const QString suffix = QFileInfo(path).suffix().toLower(); // 后缀
    static const QStringList supported = {
        // 支持列表
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), // 常用
        QStringLiteral("bmp"), QStringLiteral("gif"), QStringLiteral("ico"), // 常用
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("tga"), // 其它
        QStringLiteral("ppm"), QStringLiteral("pgm"), QStringLiteral("pnm"), // 便携格式
        QStringLiteral("wbmp"), QStringLiteral("xbm"), QStringLiteral("xpm") // 位图
    };
    return supported.contains(suffix) || xuIsRawExtension(path); // 常用或 RAW
}

// 构造
XuMainWindow::XuMainWindow(QWidget* parent) // 构造
    : QMainWindow(parent) // 基类
      ,
      ui(new Ui::MainWindow) // 界面
{
    ui->setupUi(this); // 加载 .ui
    // 左侧页签使用单字标题，避免 10 个中文页签在 300 像素宽度里被挤掉
    ui->leftTabs->setTabText(0, QStringLiteral("快")); // 快速
    ui->leftTabs->setTabText(1, QStringLiteral("胶")); // 胶片
    ui->leftTabs->setTabText(2, QStringLiteral("明")); // 明暗
    ui->leftTabs->setTabText(3, QStringLiteral("色")); // 颜色
    ui->leftTabs->setTabText(4, QStringLiteral("细")); // 细节
    ui->leftTabs->setTabText(5, QStringLiteral("效")); // 特效
    ui->leftTabs->setTabText(6, QStringLiteral("形")); // 几何
    ui->leftTabs->setTabText(7, QStringLiteral("视")); // 视觉
    ui->leftTabs->setTabText(8, QStringLiteral("预")); // 预设
    ui->leftTabs->setTabText(9, QStringLiteral("导")); // 导入
    ui->leftTabs->setTabToolTip(0, QStringLiteral("快速调整")); // 提示
    ui->leftTabs->setTabToolTip(1, QStringLiteral("胶片模拟")); // 提示
    ui->leftTabs->setTabToolTip(2, QStringLiteral("明暗与曲线")); // 提示
    ui->leftTabs->setTabToolTip(3, QStringLiteral("颜色与 HSL")); // 提示
    ui->leftTabs->setTabToolTip(4, QStringLiteral("锐化与降噪")); // 提示
    ui->leftTabs->setTabToolTip(5, QStringLiteral("内置特效")); // 提示
    ui->leftTabs->setTabToolTip(6, QStringLiteral("旋转裁剪缩放")); // 提示
    ui->leftTabs->setTabToolTip(7, QStringLiteral("视觉算法")); // 提示
    ui->leftTabs->setTabToolTip(8, QStringLiteral("预设管理")); // 提示
    ui->leftTabs->setTabToolTip(9, QStringLiteral("导入与最近文件")); // 提示
    // 无边框 + 透明背景，让 DWM 亚克力真正透出来
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window); // 无边框
    setAttribute(Qt::WA_TranslucentBackground, true); // 透明背景
    setAttribute(Qt::WA_NoSystemBackground, true); // 不画系统背景
    setAcceptDrops(true); // 接受拖放
    ui->menuBar->setVisible(false); // 隐藏原生菜单栏
    // 读取设置
    m_themeIndex = xuClampInt(xuSettingInt(XuKeys::Theme, 0), 0, int(xuThemes().size()) - 1); // 主题
    m_blurEnabled = xuSettingBool(XuKeys::BlurEnabled, true); // 模糊
    m_glassOpacity = xuClampInt(xuSettingInt(XuKeys::GlassOpacity, 88), 15, 100); // 透明度
    m_previewEdge = xuClampInt(xuSettingInt(XuKeys::PreviewEdge, 1600), 600, 3600); // 预览
    m_maxUndo = xuClampInt(xuSettingInt(XuKeys::MaxUndo, 80), 10, 300); // 撤销
    // 构建
    buildUi(); // 界面
    buildPanels(); // 参数面板
    applyPreviewSettings(); // 预览/线程/主题
    // 渲染防抖与异步
    m_renderTimer.setSingleShot(true); // 单次
    connect(&m_renderTimer, &QTimer::timeout, this, [this]()
    {
        startRenderNow();
    }); // 超时渲染
    connect(&m_renderWatcher, &QFutureWatcher<XuRenderResult>::finished, this, [this]()
    {
        // 渲染完成
        m_rendering = false; // 标记空闲
        const XuRenderResult result = m_renderWatcher.result(); // 取结果
        if (m_activeGeneration == m_renderGeneration) // 代次一致
            displayResult(result); // 显示
        if (m_pendingRender) // 有后续请求
        {
            m_pendingRender = false; // 清除
            startRenderNow(); // 再渲染
        }
    });
    m_historyAnchor = m_params; // 历史锚点
    m_undoTimer.start(); // 计时开始
    // 全局事件过滤：所有对话框/独立窗口都按当前主题套用透明玻璃，避免出现“主窗口白、弹窗黑”
    qApp->installEventFilter(this); // 全局过滤
    // 拖拽标题栏
    ui->titleBar->installEventFilter(this); // 安装过滤器
    ui->brandLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true); // 文字不挡鼠标
    ui->brandSubLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true); // 文字不挡鼠标
    ui->logoLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true); // 图标不挡鼠标
    // 恢复窗口几何
    const QByteArray geometry = xuSettings().value(QLatin1String(XuKeys::WindowGeometry)).toByteArray(); // 几何
    const QRect available = screen() ? screen()->availableGeometry() : QRect(0, 0, 1500, 920); // 可用桌面
    if (!geometry.isEmpty()) // 有记录
    {
        restoreGeometry(geometry); // 恢复
        // 防止上次在更大屏幕上保存的位置落到当前屏幕之外
        QRect frame = frameGeometry(); // 当前窗口矩形
        if (!available.intersects(frame)) // 完全在屏幕外
            move(available.center() - rect().center()); // 拉回中心
    }
    else // 没记录
    {
        resize(std::max(900, std::min(1500, available.width() - 60)),
               std::max(600, std::min(920, available.height() - 60))); // 适配当前屏幕
        move(available.center() - rect().center()); // 居中
    }
    updateTitle(); // 标题
    showMessage(QStringLiteral("拖入照片或点击“打开图片”开始")); // 提示
}

// 析构
XuMainWindow::~XuMainWindow() // 析构
{
    if (m_renderWatcher.isRunning()) // 还有渲染
        m_renderWatcher.waitForFinished(); // 等待结束
    delete ui; // 删除界面
}

// 外部打开
void XuMainWindow::openExternal(const QString& path) // 打开
{
    openPath(path); // 复用
}

// 外部应用预设
void XuMainWindow::applyPresetExternal(const QString& name) // 应用预设
{
    applyPresetByName(name); // 复用
}

// 选择左侧页签
void XuMainWindow::selectToolTab(int index) // 选择页签
{
    if (ui && ui->leftTabs) // 有效
        ui->leftTabs->setCurrentIndex(xuClampInt(index, 0, ui->leftTabs->count() - 1)); // 设置
}

// 构建界面
void XuMainWindow::buildUi() // 构建
{
    // 图标
    ui->logoLabel->setPixmap(QPixmap(QStringLiteral(":/icons/app.ico"))
        .scaled(32, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation)); // 图标
    setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico"))); // 窗口图标
    // 查看器
    QVBoxLayout* viewerLayout = new QVBoxLayout(ui->viewerHost); // 查看器布局
    viewerLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_viewer = new XuViewer(ui->viewerHost); // 创建
    viewerLayout->addWidget(m_viewer); // 加入
    // 直方图
    QVBoxLayout* histLayout = new QVBoxLayout(ui->histogramHost); // 直方图布局
    histLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_histogram = new XuHistogramWidget(ui->histogramHost); // 创建
    histLayout->addWidget(m_histogram); // 加入
    // 曲线
    buildRightPanel(); // 右侧面板
    // 胶片条
    QVBoxLayout* stripLayout = new QVBoxLayout(ui->filmstripHost); // 胶片条布局
    stripLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_filmstrip = new XuFilmstrip(ui->filmstripHost); // 创建
    stripLayout->addWidget(m_filmstrip); // 加入
    m_filmstrip->onSelected = [this](int index)
    {
        // 选择回调
        if (!m_loading && index >= 0 && index != m_currentIndex) // 有效
            openIndex(index); // 打开
    };
    // 查看器回调
    m_viewer->onZoomChanged = [this](double zoom)
    {
        // 缩放
        ui->statusZoom->setText(m_viewer->isFit()
                                    ? QStringLiteral("适应")
                                    : QStringLiteral("%1%").arg(int(std::lround(zoom * 100)))); // 显示
    };
    m_viewer->onImageClicked = [this](QPointF unit)
    {
        // 点击
        if (m_wbPicking) // 取色模式
            pickWhiteBalance(unit); // 取白平衡
    };
    // 裁剪框拖动：实时写回参数；预览显示未裁剪图，不需要重新渲染
    m_viewer->onCropChanged = [this](const QRectF& rect)
    {
        m_params.cropEnabled = true; // 启用
        m_params.cropX = rect.x(); // 左
        m_params.cropY = rect.y(); // 上
        m_params.cropW = rect.width(); // 宽
        m_params.cropH = rect.height(); // 高
    };
    // 裁剪结束：记录一次历史并同步手调滑块
    m_viewer->onCropFinished = [this]()
    {
        recordUndo(); // 历史
        QTimer::singleShot(0, this, [this]()
        {
            buildPanels();
        }); // 同步
    };
    // 标题栏菜单
    buildTitleMenus(); // 菜单
    // 窗口按钮
    connect(ui->btnMin, &QToolButton::clicked, this, &XuMainWindow::showMinimized); // 最小化
    connect(ui->btnMax, &QToolButton::clicked, this, [this]()
    {
        // 最大化/还原
        if (isMaximized()) // 已最大化
            showNormal(); // 还原
        else // 否则
            showMaximized(); // 最大化
    });
    connect(ui->btnClose, &QToolButton::clicked, this, &XuMainWindow::close); // 关闭
    // 右侧快捷按钮
    connect(ui->btnExportQuick, &QPushButton::clicked, this, [this]()
    {
        quickExport();
    }); // 导出
    connect(ui->btnBatchQuick, &QPushButton::clicked, this, [this]()
    {
        showBatchDialog();
    }); // 批处理
    // 文件动作
    connect(ui->actionOpen, &QAction::triggered, this, [this]()
    {
        openFileDialog();
    }); // 打开
    connect(ui->actionOpenFolder, &QAction::triggered, this, [this]()
    {
        openFolderDialog();
    }); // 文件夹
    connect(ui->actionPaste, &QAction::triggered, this, [this]()
    {
        pasteFromClipboard();
    }); // 粘贴
    connect(ui->actionSave, &QAction::triggered, this, [this]()
    {
        saveImageDialog(false);
    }); // 保存
    connect(ui->actionSaveAs, &QAction::triggered, this, [this]()
    {
        saveImageDialog(true);
    }); // 另存
    connect(ui->actionExport, &QAction::triggered, this, [this]()
    {
        quickExport();
    }); // 导出
    connect(ui->actionBatch, &QAction::triggered, this, [this]()
    {
        showBatchDialog();
    }); // 批处理
    connect(ui->actionQuit, &QAction::triggered, this, &XuMainWindow::close); // 退出
    // 编辑动作
    connect(ui->actionUndo, &QAction::triggered, this, [this]()
    {
        undo();
    }); // 撤销
    connect(ui->actionRedo, &QAction::triggered, this, [this]()
    {
        redo();
    }); // 重做
    connect(ui->actionCopySettings, &QAction::triggered, this, [this]()
    {
        copySettings();
    }); // 复制设置
    connect(ui->actionPasteSettings, &QAction::triggered, this, [this]()
    {
        pasteSettings();
    }); // 粘贴设置
    connect(ui->actionReset, &QAction::triggered, this, [this]()
    {
        resetAll();
    }); // 重置
    connect(ui->actionSettings, &QAction::triggered, this, [this]()
    {
        // 设置
        if (xuShowSettingsDialog(this)) // 修改了
        {
            applyPreviewSettings(); // 应用
            // 事件循环下一轮再整体刷新一次，确保样式表、调色板与 DWM 模糊一次性完全生效
            QTimer::singleShot(60, this, [this]()
            {
                applyTheme(); // 再套用一次
                if (m_viewer) m_viewer->update(); // 重绘
                if (m_histogram) m_histogram->update(); // 重绘
                if (m_curve) m_curve->update(); // 重绘
            });
            showMessage(QStringLiteral("设置已保存")); // 提示
        }
    });
    // 视图动作
    connect(ui->actionZoomIn, &QAction::triggered, this, [this]()
    {
        m_viewer->zoomIn();
    }); // 放大
    connect(ui->actionZoomOut, &QAction::triggered, this, [this]()
    {
        m_viewer->zoomOut();
    }); // 缩小
    connect(ui->actionFit, &QAction::triggered, this, [this]()
    {
        m_viewer->fitToWindow();
    }); // 适应
    connect(ui->actionActual, &QAction::triggered, this, [this]()
    {
        m_viewer->setZoom(1.0);
    }); // 100%
    connect(ui->actionCompare, &QAction::triggered, this, [this]()
    {
        toggleCompare();
    }); // 对比
    connect(ui->actionHistogram, &QAction::toggled, this, [this](bool on)
    {
        ui->histogramHost->setVisible(on);
    }); // 直方图
    connect(ui->actionFilmstrip, &QAction::toggled, this, [this](bool on)
    {
        ui->filmstripHost->setVisible(on);
    }); // 胶片条
    connect(ui->actionFullscreen, &QAction::triggered, this, [this]()
    {
        // 全屏
        if (isFullScreen())
            showNormal();
        else
            showFullScreen(); // 切换
    });
    connect(ui->actionAbout, &QAction::triggered, this, [this]()
    {
        xuShowAboutDialog(this);
    }); // 关于
    connect(ui->actionAboutQt, &QAction::triggered, this, [this]()
    {
        QMessageBox::aboutQt(this);
    }); // 关于 Qt
    connect(ui->actionPrev, &QAction::triggered, this, [this]()
    {
        if (m_currentIndex > 0) openIndex(m_currentIndex - 1);
    }); // 上一张
    connect(ui->actionNext, &QAction::triggered, this, [this]()
    {
        if (m_currentIndex + 1 < m_files.size()) openIndex(m_currentIndex + 1);
    }); // 下一张
    connect(ui->actionWbPick, &QAction::triggered, this, [this]()
    {
        // 白平衡吸管
        m_wbPicking = !m_wbPicking; // 切换
        m_viewer->setCursor(m_wbPicking ? Qt::CrossCursor : Qt::ArrowCursor); // 光标
        showMessage(m_wbPicking
                        ? QStringLiteral("在白平衡吸管模式下点击画面中性灰区域")
                        : QStringLiteral("已退出白平衡吸管")); // 提示
    });
    connect(ui->actionFaceDetect, &QAction::triggered, this, [this]()
    {
        // 人脸
        m_params.faceDetectEnabled = true; // 打开
        detectFaces(); // 检测
    });
    // 快捷键也挂到窗口
    addAction(ui->actionPrev); // 上一张
    addAction(ui->actionNext); // 下一张
    addAction(ui->actionWbPick); // 白平衡
    addAction(ui->actionFaceDetect); // 人脸
}

// 标题栏菜单
void XuMainWindow::buildTitleMenus() // 菜单
{
    ui->btnMenuFile->setMenu(ui->menuFile); // 文件
    ui->btnMenuFile->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuEdit->setMenu(ui->menuEdit); // 编辑
    ui->btnMenuEdit->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuView->setMenu(ui->menuView); // 视图
    ui->btnMenuView->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuFilter->setMenu(ui->menuView); // 占位，下面替换为真正的滤镜菜单
    QMenu* filterMenu = new QMenu(ui->btnMenuFilter); // 滤镜菜单
    for (const XuPreset& preset : xuBuiltinPresets()) // 把内置预设放进菜单
    {
        QAction* action = filterMenu->addAction(preset.name); // 新建动作
        connect(action, &QAction::triggered, this, [this, preset]()
        {
            // 点击应用
            applyPresetByName(preset.name); // 应用预设
        });
    }
    filterMenu->addSeparator(); // 分隔线
    filterMenu->addAction(QStringLiteral("重置全部调整"), this, [this]()
    {
        resetAll();
    }); // 重置
    ui->btnMenuFilter->setMenu(filterMenu); // 使用滤镜菜单
    ui->btnMenuFilter->setPopupMode(QToolButton::InstantPopup); // 点击弹出
    ui->btnMenuHelp->setMenu(ui->menuHelp); // 帮助
    ui->btnMenuHelp->setPopupMode(QToolButton::InstantPopup); // 点击弹出
}

// 重建所有参数面板
void XuMainWindow::buildPanels() // 面板
{
    // 通用：为页面创建滚动区并回调构建函数
    auto setup = [&](QWidget* page, const std::function<void(QVBoxLayout*)>& builder)
    {
        // 内部函数
        QLayout* pageLayout = page->layout(); // 页面布局
        if (!pageLayout) // 没有布局
        {
            pageLayout = new QVBoxLayout(page); // 新建
            pageLayout->setContentsMargins(0, 0, 0, 0); // 无边距
        }
        clearLayout(pageLayout); // 清空
        QVBoxLayout* inner = nullptr; // 内容布局
        QWidget* scroll = xuMakeScrollPanel(page, &inner); // 滚动面板
        pageLayout->addWidget(scroll); // 加入
        builder(inner); // 构建
    };
    setup(ui->tabImport, [this](QVBoxLayout* l)
    {
        buildImportPanel(l);
    }); // 导入
    setup(ui->tabQuick, [this](QVBoxLayout* l)
    {
        buildQuickPanel(l);
    }); // 快速
    setup(ui->tabFilm, [this](QVBoxLayout* l)
    {
        buildFilmPanel(l);
    }); // 胶片
    setup(ui->tabTone, [this](QVBoxLayout* l)
    {
        buildTonePanel(l);
    }); // 明暗
    setup(ui->tabColor, [this](QVBoxLayout* l)
    {
        buildColorPanel(l);
    }); // 颜色
    setup(ui->tabDetail, [this](QVBoxLayout* l)
    {
        buildDetailPanel(l);
    }); // 细节
    setup(ui->tabEffects, [this](QVBoxLayout* l)
    {
        buildEffectsPanel(l);
    }); // 特效
    setup(ui->tabGeometry, [this](QVBoxLayout* l)
    {
        buildGeometryPanel(l);
    }); // 几何
    setup(ui->tabCv, [this](QVBoxLayout* l)
    {
        buildCvPanel(l);
    }); // 视觉
    setup(ui->tabPresets, [this](QVBoxLayout* l)
    {
        buildPresetPanel(l);
    }); // 预设
    // 新建的参数卡片立即套用当前主题配色（深色主题下重建面板也不会闪回浅色）
    const XuTheme& theme = xuThemeAt(m_themeIndex); // 当前主题
    QColor card = theme.well; // 卡片底色
    card.setAlpha(xuClampInt(theme.well.alpha() * m_glassOpacity / 100, 22, 255)); // 跟随透明度
    for (QFrame* frame : findChildren<QFrame*>()) // 所有框架
        if (frame->objectName() == QStringLiteral("sectionBox")) // 参数卡片
            static_cast<XuSectionBox*>(frame)->setColors(card, theme.panelBorder, theme.titleText); // 套用主题
    if (m_curve) // 曲线
        m_curve->setCurveSet(m_params.curve); // 同步
}

// ------------------------------- 面板构建辅助 -------------------------------

// 新建一个分组并返回内容布局
static QVBoxLayout* addSection(QVBoxLayout* parent, const QString& title, bool collapsed = false) // 分组
{
    XuSectionBox* box = new XuSectionBox(title, parent->parentWidget()); // 创建
    box->setCollapsed(collapsed); // 折叠状态
    parent->addWidget(box); // 加入
    return box->contentLayout(); // 返回内容布局
}

// 添加滑块行
static void addSlider(QVBoxLayout* parent, const QString& label, double minimum, double maximum,
                      double value, double step, int decimals,
                      const std::function<void(double)>& callback) // 滑块
{
    const XuSliderRow row = xuMakeSliderRow(parent->parentWidget(), label, minimum, maximum,
                                            value, step, decimals, callback); // 创建
    parent->addWidget(row.widget); // 加入
}

// ------------------------------- 导入页 -------------------------------------

// 导入页
void XuMainWindow::buildImportPanel(QVBoxLayout* layout) // 导入
{
    QVBoxLayout* content = addSection(layout, QStringLiteral("导入照片")); // 分组
    content->addWidget(xuMakeButton(content->parentWidget(), QStringLiteral("打开图片…"), true,
                                    [this]()
                                    {
                                        openFileDialog();
                                    })); // 打开
    content->addWidget(xuMakeButton(content->parentWidget(), QStringLiteral("打开文件夹…"), false,
                                    [this]()
                                    {
                                        openFolderDialog();
                                    })); // 文件夹
    content->addWidget(xuMakeButton(content->parentWidget(), QStringLiteral("从剪贴板粘贴"), false,
                                    [this]()
                                    {
                                        pasteFromClipboard();
                                    })); // 粘贴
    QLabel* hint = new QLabel(QStringLiteral("支持 JPG/PNG/BMP/GIF/ICO/TGA/TIFF，\n"
                                  "以及 ARW/NEF/DNG/CR2 等 RAW（优先完整解码，失败时提取内嵌预览）。\n"
                                  "也可以直接把文件或文件夹拖进窗口。"),
                              content->parentWidget()); // 提示
    hint->setWordWrap(true); // 换行
    hint->setObjectName(QStringLiteral("hintLabel")); // 样式
    content->addWidget(hint); // 加入
    QVBoxLayout* recent = addSection(layout, QStringLiteral("最近打开")); // 最近
    QListWidget* recentList = new QListWidget(recent->parentWidget()); // 列表
    recentList->addItems(xuRecentFiles()); // 填充
    recentList->setMaximumHeight(180); // 高度
    recent->addWidget(recentList); // 加入
    connect(recentList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item)
    {
        // 双击
        if (item)
            openPath(item->text()); // 打开
    });
    QPushButton* clearRecent = xuMakeButton(recent->parentWidget(), QStringLiteral("清空最近记录"), false,
                                            [this, recentList]()
                                            {
                                                xuClearRecentFiles(); // 清空设置
                                                recentList->clear(); // 清空界面
                                            });
    recent->addWidget(clearRecent); // 加入
    layout->addStretch(1); // 底部弹簧
}

// ------------------------------- 快速页 -------------------------------------

// 快速页
void XuMainWindow::buildQuickPanel(QVBoxLayout* layout) // 快速
{
    QVBoxLayout* tone = addSection(layout, QStringLiteral("影调")); // 影调
    addSlider(tone, QStringLiteral("曝光 (EV)"), -5.0, 5.0, m_params.exposure, 0.05, 2, [this](double v)
    {
        m_params.exposure = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("对比度"), -100, 100, m_params.contrast, 1, 0, [this](double v)
    {
        m_params.contrast = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("高光"), -100, 100, m_params.highlights, 1, 0, [this](double v)
    {
        m_params.highlights = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("阴影"), -100, 100, m_params.shadows, 1, 0, [this](double v)
    {
        m_params.shadows = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("白色色阶"), -100, 100, m_params.whites, 1, 0, [this](double v)
    {
        m_params.whites = v;
        markChanged();
    });
    addSlider(tone, QStringLiteral("黑色色阶"), -100, 100, m_params.blacks, 1, 0, [this](double v)
    {
        m_params.blacks = v;
        markChanged();
    });
    QVBoxLayout* color = addSection(layout, QStringLiteral("色彩")); // 色彩
    addSlider(color, QStringLiteral("饱和度"), -100, 100, m_params.saturation, 1, 0, [this](double v)
    {
        m_params.saturation = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("自然饱和度"), -100, 100, m_params.vibrance, 1, 0, [this](double v)
    {
        m_params.vibrance = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("色温 (K)"), 2000, 12000, m_params.temperature, 10, 0, [this](double v)
    {
        m_params.temperature = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("色调"), -100, 100, m_params.tint, 1, 0, [this](double v)
    {
        m_params.tint = v;
        markChanged();
    });
    QVBoxLayout* detail = addSection(layout, QStringLiteral("细节")); // 细节
    addSlider(detail, QStringLiteral("清晰度"), -100, 100, m_params.clarity, 1, 0, [this](double v)
    {
        m_params.clarity = v;
        markChanged();
    });
    addSlider(detail, QStringLiteral("去雾"), -100, 100, m_params.dehaze, 1, 0, [this](double v)
    {
        m_params.dehaze = v;
        markChanged();
    });
    addSlider(detail, QStringLiteral("锐化"), 0, 200, m_params.sharpenAmount, 1, 0, [this](double v)
    {
        m_params.sharpenAmount = v;
        markChanged();
    });
    QVBoxLayout* actions = addSection(layout, QStringLiteral("一键动作")); // 动作
    actions->addWidget(xuMakeButton(actions->parentWidget(), QStringLiteral("自动曝光"), false, [this]()
    {
        autoExposure();
    }));
    actions->addWidget(xuMakeButton(actions->parentWidget(), QStringLiteral("自动白平衡"), false, [this]()
    {
        autoWhiteBalance();
    }));
    actions->addWidget(xuMakeButton(actions->parentWidget(), QStringLiteral("前后对比"), false, [this]()
    {
        toggleCompare();
    }));
    // 人脸定位做成开关：开→检测，关→清除人脸框
    QPushButton* faceButton = new QPushButton(QStringLiteral("人脸定位"), actions->parentWidget()); // 人脸开关
    faceButton->setCheckable(true); // 可开关
    faceButton->setChecked(m_params.faceDetectEnabled); // 当前状态
    faceButton->setCursor(Qt::PointingHandCursor); // 手型
    connect(faceButton, &QPushButton::clicked, this, [this, faceButton]()
    {
        if (faceButton->isChecked()) // 打开
        {
            m_params.faceDetectEnabled = true; // 启用
            detectFaces(); // 立即检测
        }
        else // 关闭
        {
            m_params.faceDetectEnabled = false; // 关闭
            m_faces.clear(); // 清空人脸框
            if (m_viewer) m_viewer->setFaces(m_faces); // 更新视图
            updateInfo(); // 更新信息
            markChanged(); // 刷新
            showMessage(QStringLiteral("已关闭人脸定位")); // 提示
        }
        // 同步视觉页里的“启用肤色人脸定位”复选框
        QTimer::singleShot(0, this, [this]() { buildPanels(); });
    });
    actions->addWidget(faceButton);
    actions->addWidget(xuMakeButton(actions->parentWidget(), QStringLiteral("重置全部调整"), false, [this]()
    {
        resetAll();
    }));
    QVBoxLayout* preset = addSection(layout, QStringLiteral("快速风格")); // 快速风格
    QComboBox* presetCombo = new QComboBox(preset->parentWidget()); // 下拉
    presetCombo->addItem(QStringLiteral("选择风格…")); // 占位
    presetCombo->addItems(xuPresetNames()); // 预设
    preset->addWidget(presetCombo); // 加入
    connect(presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, presetCombo](int index)
    {
        // 选择
        if (index > 0) // 有效
        {
            applyPresetByName(presetCombo->currentText()); // 应用
            presetCombo->setCurrentIndex(0); // 回占位
        }
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 胶片页 -------------------------------------

// 胶片页
void XuMainWindow::buildFilmPanel(QVBoxLayout* layout) // 胶片
{
    QStringList filmNames, filmIds; // 名称与 id
    for (const XuFilmProfile& p : xuFilmProfiles()) // 遍历
    {
        filmNames << p.nameZh; // 名称
        filmIds << p.id; // id
    }
    int filmIndex = filmIds.indexOf(m_params.filmStock); // 当前
    if (filmIndex < 0)
        filmIndex = 0; // 默认
    QStringList printNames, printIds; // 相纸
    for (const XuPrintProfile& p : xuPrintProfiles()) // 遍历
    {
        printNames << p.nameZh; // 名称
        printIds << p.id; // id
    }
    int printIndex = printIds.indexOf(m_params.printStock); // 当前
    if (printIndex < 0)
        printIndex = 0; // 默认
    QVBoxLayout* film = addSection(layout, QStringLiteral("胶片与相纸")); // 分组
    film->addWidget(xuMakeComboRow(film->parentWidget(), QStringLiteral("胶片"), filmNames, filmIndex,
                                   [this, filmIds](int index)
                                   {
                                       m_params.filmStock = filmIds.value(index, QStringLiteral("none")); // 设置
                                       markChanged(); // 刷新
                                   }));
    addSlider(film, QStringLiteral("胶片强度"), 0, 100, m_params.filmStrength * 100.0, 1, 0, [this](double v)
    {
        m_params.filmStrength = v / 100.0;
        markChanged();
    });
    addSlider(film, QStringLiteral("胶片曝光 (EV)"), -4, 4, m_params.filmExposure, 0.05, 2, [this](double v)
    {
        m_params.filmExposure = v;
        markChanged();
    });
    film->addWidget(xuMakeSwitchRow(film->parentWidget(), QStringLiteral("自动测光"), m_params.autoExposure, [this](bool on)
    {
        m_params.autoExposure = on;
        markChanged();
    }));
    film->addWidget(xuMakeComboRow(film->parentWidget(), QStringLiteral("相纸"), printNames, printIndex,
                                   [this, printIds](int index)
                                   {
                                       m_params.printStock = printIds.value(index, QStringLiteral("none")); // 设置
                                       markChanged(); // 刷新
                                   }));
    addSlider(film, QStringLiteral("放大曝光 (档)"), -2, 2, m_params.printExposure, 0.02, 2, [this](double v)
    {
        m_params.printExposure = v;
        markChanged();
    });
    addSlider(film, QStringLiteral("黄滤镜偏移"), -100, 100, m_params.printY, 1, 0, [this](double v)
    {
        m_params.printY = v;
        markChanged();
    });
    addSlider(film, QStringLiteral("洋红滤镜偏移"), -100, 100, m_params.printM, 1, 0, [this](double v)
    {
        m_params.printM = v;
        markChanged();
    });
    addSlider(film, QStringLiteral("预闪"), 0, 100, m_params.preflash, 1, 0, [this](double v)
    {
        m_params.preflash = v;
        markChanged();
    });
    QVBoxLayout* grain = addSection(layout, QStringLiteral("颗粒")); // 颗粒
    grain->addWidget(xuMakeSwitchRow(grain->parentWidget(), QStringLiteral("启用颗粒"), m_params.grainEnabled,
                                     [this](bool on)
                                     {
                                         m_params.grainEnabled = on;
                                         markChanged();
                                     }));
    addSlider(grain, QStringLiteral("颗粒强度"), 0, 100, m_params.grainAmount, 1, 0, [this](double v)
    {
        m_params.grainAmount = v;
        markChanged();
    });
    addSlider(grain, QStringLiteral("颗粒大小"), 0.5, 4.0, m_params.grainSize, 0.1, 1, [this](double v)
    {
        m_params.grainSize = v;
        markChanged();
    });
    addSlider(grain, QStringLiteral("粗糙度"), 0, 100, m_params.grainRoughness, 1, 0, [this](double v)
    {
        m_params.grainRoughness = v;
        markChanged();
    });
    addSlider(grain, QStringLiteral("彩色颗粒"), 0, 100, m_params.grainColor, 1, 0, [this](double v)
    {
        m_params.grainColor = v;
        markChanged();
    });
    QVBoxLayout* halation = addSection(layout, QStringLiteral("光晕 Halation")); // 光晕
    halation->addWidget(xuMakeSwitchRow(halation->parentWidget(), QStringLiteral("启用光晕"), m_params.halationEnabled,
                                        [this](bool on)
                                        {
                                            m_params.halationEnabled = on;
                                            markChanged();
                                        }));
    addSlider(halation, QStringLiteral("光晕强度"), 0, 100, m_params.halationAmount, 1, 0, [this](double v)
    {
        m_params.halationAmount = v;
        markChanged();
    });
    addSlider(halation, QStringLiteral("扩散范围"), 0.2, 3.0, m_params.halationScale, 0.05, 2, [this](double v)
    {
        m_params.halationScale = v;
        markChanged();
    });
    addSlider(halation, QStringLiteral("高光保护 (EV)"), 0, 10, m_params.halationProtect, 0.1, 1, [this](double v)
    {
        m_params.halationProtect = v;
        markChanged();
    });
    QVBoxLayout* glare = addSection(layout, QStringLiteral("眩光 Glare")); // 眩光
    glare->addWidget(xuMakeSwitchRow(glare->parentWidget(), QStringLiteral("启用眩光"), m_params.glareEnabled,
                                     [this](bool on)
                                     {
                                         m_params.glareEnabled = on;
                                         markChanged();
                                     }));
    addSlider(glare, QStringLiteral("眩光强度"), 0, 100, m_params.glareAmount, 1, 0, [this](double v)
    {
        m_params.glareAmount = v;
        markChanged();
    });
    addSlider(glare, QStringLiteral("眩光阈值"), 0, 100, m_params.glareThreshold, 1, 0, [this](double v)
    {
        m_params.glareThreshold = v;
        markChanged();
    });
    QVBoxLayout* diffusion = addSection(layout, QStringLiteral("柔光镜")); // 柔光镜
    diffusion->addWidget(xuMakeSwitchRow(diffusion->parentWidget(), QStringLiteral("启用柔光镜"), m_params.diffusionEnabled,
                                         [this](bool on)
                                         {
                                             m_params.diffusionEnabled = on;
                                             markChanged();
                                         }));
    diffusion->addWidget(xuMakeComboRow(diffusion->parentWidget(), QStringLiteral("类型"),
                                        {
                                            QStringLiteral("黑柔 Black Mist"), QStringLiteral("白柔 White Mist"),
                                            QStringLiteral("珠光 Pearl")
                                        },
                                        m_params.diffusionType, [this](int index)
                                        {
                                            m_params.diffusionType = index;
                                            markChanged();
                                        }));
    addSlider(diffusion, QStringLiteral("强度"), 0, 100, m_params.diffusionStrength, 1, 0, [this](double v)
    {
        m_params.diffusionStrength = v;
        markChanged();
    });
    QVBoxLayout* mask = addSection(layout, QStringLiteral("对比遮罩与宽容度")); // 遮罩
    mask->addWidget(xuMakeSwitchRow(mask->parentWidget(), QStringLiteral("对比遮罩"), m_params.contrastMaskEnabled,
                                    [this](bool on)
                                    {
                                        m_params.contrastMaskEnabled = on;
                                        markChanged();
                                    }));
    addSlider(mask, QStringLiteral("高光扩展"), -100, 100, m_params.contrastMaskHighlights, 1, 0, [this](double v)
    {
        m_params.contrastMaskHighlights = v;
        markChanged();
    });
    addSlider(mask, QStringLiteral("阴影压缩"), -100, 100, m_params.contrastMaskShadows, 1, 0, [this](double v)
    {
        m_params.contrastMaskShadows = v;
        markChanged();
    });
    mask->addWidget(xuMakeSwitchRow(mask->parentWidget(), QStringLiteral("场景宽容度映射"), m_params.sceneLatitudeEnabled,
                                    [this](bool on)
                                    {
                                        m_params.sceneLatitudeEnabled = on;
                                        markChanged();
                                    }));
    addSlider(mask, QStringLiteral("高光容纳 (档)"), 0, 6, m_params.sceneHighRoom, 0.1, 1, [this](double v)
    {
        m_params.sceneHighRoom = v;
        markChanged();
    });
    addSlider(mask, QStringLiteral("阴影容纳 (档)"), 0, 6, m_params.sceneShadowRoom, 0.1, 1, [this](double v)
    {
        m_params.sceneShadowRoom = v;
        markChanged();
    });
    addSlider(mask, QStringLiteral("过渡柔和度"), 1, 4, m_params.sceneRolloff, 0.1, 1, [this](double v)
    {
        m_params.sceneRolloff = v;
        markChanged();
    });
    QVBoxLayout* lens = addSection(layout, QStringLiteral("镜头与暗角")); // 镜头
    addSlider(lens, QStringLiteral("镜头柔化"), 0, 20, m_params.lensBlur, 0.1, 1, [this](double v)
    {
        m_params.lensBlur = v;
        markChanged();
    });
    lens->addWidget(xuMakeSwitchRow(lens->parentWidget(), QStringLiteral("扩展动态范围 (EDR)"), m_params.edrEnabled,
                                    [this](bool on)
                                    {
                                        m_params.edrEnabled = on;
                                        markChanged();
                                    }));
    lens->addWidget(xuMakeSwitchRow(lens->parentWidget(), QStringLiteral("启用暗角"), m_params.vignetteEnabled,
                                    [this](bool on)
                                    {
                                        m_params.vignetteEnabled = on;
                                        markChanged();
                                    }));
    addSlider(lens, QStringLiteral("暗角强度"), -100, 100, m_params.vignetteAmount, 1, 0, [this](double v)
    {
        m_params.vignetteAmount = v;
        markChanged();
    });
    addSlider(lens, QStringLiteral("暗角中心"), 0, 100, m_params.vignetteMidpoint, 1, 0, [this](double v)
    {
        m_params.vignetteMidpoint = v;
        markChanged();
    });
    addSlider(lens, QStringLiteral("暗角羽化"), 1, 100, m_params.vignetteFeather, 1, 0, [this](double v)
    {
        m_params.vignetteFeather = v;
        markChanged();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 明暗页 -------------------------------------

// 明暗页
void XuMainWindow::buildTonePanel(QVBoxLayout* layout) // 明暗
{
    QVBoxLayout* basic = addSection(layout, QStringLiteral("基础明暗")); // 基础
    addSlider(basic, QStringLiteral("曝光 (EV)"), -5, 5, m_params.exposure, 0.05, 2, [this](double v)
    {
        m_params.exposure = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("亮度"), -100, 100, m_params.brightness, 1, 0, [this](double v)
    {
        m_params.brightness = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("对比度"), -100, 100, m_params.contrast, 1, 0, [this](double v)
    {
        m_params.contrast = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("高光"), -100, 100, m_params.highlights, 1, 0, [this](double v)
    {
        m_params.highlights = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("阴影"), -100, 100, m_params.shadows, 1, 0, [this](double v)
    {
        m_params.shadows = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("白色色阶"), -100, 100, m_params.whites, 1, 0, [this](double v)
    {
        m_params.whites = v;
        markChanged();
    });
    addSlider(basic, QStringLiteral("黑色色阶"), -100, 100, m_params.blacks, 1, 0, [this](double v)
    {
        m_params.blacks = v;
        markChanged();
    });
    QVBoxLayout* levels = addSection(layout, QStringLiteral("色阶与伽马")); // 色阶
    addSlider(levels, QStringLiteral("伽马"), 0.2, 3.0, m_params.gamma, 0.01, 2, [this](double v)
    {
        m_params.gamma = v;
        markChanged();
    });
    addSlider(levels, QStringLiteral("输入黑场"), 0, 0.5, m_params.blackPoint, 0.005, 3, [this](double v)
    {
        m_params.blackPoint = v;
        markChanged();
    });
    addSlider(levels, QStringLiteral("输入白场"), 0.5, 1.0, m_params.whitePoint, 0.005, 3, [this](double v)
    {
        m_params.whitePoint = v;
        markChanged();
    });
    QVBoxLayout* curve = addSection(layout, QStringLiteral("曲线")); // 曲线
    curve->addWidget(xuMakeSwitchRow(curve->parentWidget(), QStringLiteral("启用曲线"), m_params.curve.enabled,
                                     [this](bool on)
                                     {
                                         m_params.curve.enabled = on; // 设置
                                         if (m_curve)
                                             m_curve->setCurveSet(m_params.curve); // 同步编辑器
                                         markChanged(); // 刷新
                                     }));
    curve->addWidget(xuMakeButton(curve->parentWidget(), QStringLiteral("重置曲线"), false, [this]()
    {
        m_params.curve.reset(); // 重置
        m_params.curve.enabled = true; // 启用
        if (m_curve)
            m_curve->setCurveSet(m_params.curve); // 同步
        markChanged(); // 刷新
    }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 颜色页 -------------------------------------

// 颜色页
void XuMainWindow::buildColorPanel(QVBoxLayout* layout) // 颜色
{
    QVBoxLayout* wb = addSection(layout, QStringLiteral("白平衡")); // 白平衡
    wb->addWidget(xuMakeSwitchRow(wb->parentWidget(), QStringLiteral("启用白平衡"), m_params.wbEnabled, [this](bool on)
    {
        m_params.wbEnabled = on;
        markChanged();
    }));
    addSlider(wb, QStringLiteral("色温 (K)"), 2000, 12000, m_params.temperature, 10, 0, [this](double v)
    {
        m_params.temperature = v;
        markChanged();
    });
    addSlider(wb, QStringLiteral("色调"), -100, 100, m_params.tint, 1, 0, [this](double v)
    {
        m_params.tint = v;
        markChanged();
    });
    addSlider(wb, QStringLiteral("红微调"), -100, 100, m_params.wbShiftR, 1, 0, [this](double v)
    {
        m_params.wbShiftR = v;
        markChanged();
    });
    addSlider(wb, QStringLiteral("绿微调"), -100, 100, m_params.wbShiftG, 1, 0, [this](double v)
    {
        m_params.wbShiftG = v;
        markChanged();
    });
    addSlider(wb, QStringLiteral("蓝微调"), -100, 100, m_params.wbShiftB, 1, 0, [this](double v)
    {
        m_params.wbShiftB = v;
        markChanged();
    });
    wb->addWidget(xuMakeButton(wb->parentWidget(), QStringLiteral("自动白平衡（灰世界）"), false, [this]()
    {
        autoWhiteBalance();
    }));
    QVBoxLayout* color = addSection(layout, QStringLiteral("整体色彩")); // 色彩
    addSlider(color, QStringLiteral("饱和度"), -100, 100, m_params.saturation, 1, 0, [this](double v)
    {
        m_params.saturation = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("自然饱和度"), -100, 100, m_params.vibrance, 1, 0, [this](double v)
    {
        m_params.vibrance = v;
        markChanged();
    });
    addSlider(color, QStringLiteral("色相偏移"), -180, 180, m_params.hueShift, 1, 0, [this](double v)
    {
        m_params.hueShift = v;
        markChanged();
    });
    // 八色区 HSL
    static const char* bandNames[8] = {"红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"}; // 名称
    QVBoxLayout* hsl = addSection(layout, QStringLiteral("HSL 八色区")); // HSL
    for (int i = 0; i < XU_HSL_BANDS; ++i) // 逐色区
    {
        XuSectionBox* band = new XuSectionBox(QString::fromUtf8(bandNames[i]), hsl->parentWidget()); // 子分组
        band->setCollapsed(true); // 默认折叠
        hsl->addWidget(band); // 加入
        addSlider(band->contentLayout(), QStringLiteral("色相"), -100, 100, m_params.hsl[i].hue, 1, 0, [this, i](double v)
        {
            m_params.hsl[i].hue = v;
            markChanged();
        });
        addSlider(band->contentLayout(), QStringLiteral("饱和度"), -100, 100, m_params.hsl[i].saturation, 1, 0,
                  [this, i](double v)
                  {
                      m_params.hsl[i].saturation = v;
                      markChanged();
                  });
        addSlider(band->contentLayout(), QStringLiteral("明度"), -100, 100, m_params.hsl[i].luminance, 1, 0,
                  [this, i](double v)
                  {
                      m_params.hsl[i].luminance = v;
                      markChanged();
                  });
    }
    QVBoxLayout* balance = addSection(layout, QStringLiteral("三色调平衡")); // 平衡
    const char* channelNames[3] = {"红", "绿", "蓝"}; // 通道
    for (int i = 0; i < 3; ++i) // 阴影
        addSlider(balance, QStringLiteral("阴影 ") + QString::fromUtf8(channelNames[i]), -100, 100,
                  m_params.colorBalanceShadow[i], 1, 0, [this, i](double v)
                  {
                      m_params.colorBalanceShadow[i] = v;
                      markChanged();
                  });
    for (int i = 0; i < 3; ++i) // 中间调
        addSlider(balance, QStringLiteral("中间调 ") + QString::fromUtf8(channelNames[i]), -100, 100,
                  m_params.colorBalanceMid[i], 1, 0, [this, i](double v)
                  {
                      m_params.colorBalanceMid[i] = v;
                      markChanged();
                  });
    for (int i = 0; i < 3; ++i) // 高光
        addSlider(balance, QStringLiteral("高光 ") + QString::fromUtf8(channelNames[i]), -100, 100,
                  m_params.colorBalanceHigh[i], 1, 0, [this, i](double v)
                  {
                      m_params.colorBalanceHigh[i] = v;
                      markChanged();
                  });
    QVBoxLayout* split = addSection(layout, QStringLiteral("分离色调")); // 分离
    split->addWidget(xuMakeSwitchRow(split->parentWidget(), QStringLiteral("启用分离色调"), m_params.splitToneEnabled,
                                     [this](bool on)
                                     {
                                         m_params.splitToneEnabled = on;
                                         markChanged();
                                     }));
    addSlider(split, QStringLiteral("阴影色相"), 0, 360, m_params.splitShadowHue, 1, 0, [this](double v)
    {
        m_params.splitShadowHue = v;
        markChanged();
    });
    addSlider(split, QStringLiteral("阴影饱和度"), 0, 100, m_params.splitShadowSat, 1, 0, [this](double v)
    {
        m_params.splitShadowSat = v;
        markChanged();
    });
    addSlider(split, QStringLiteral("高光色相"), 0, 360, m_params.splitHighlightHue, 1, 0, [this](double v)
    {
        m_params.splitHighlightHue = v;
        markChanged();
    });
    addSlider(split, QStringLiteral("高光饱和度"), 0, 100, m_params.splitHighlightSat, 1, 0, [this](double v)
    {
        m_params.splitHighlightSat = v;
        markChanged();
    });
    addSlider(split, QStringLiteral("平衡"), -100, 100, m_params.splitBalance, 1, 0, [this](double v)
    {
        m_params.splitBalance = v;
        markChanged();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 细节页 -------------------------------------

// 细节页
void XuMainWindow::buildDetailPanel(QVBoxLayout* layout) // 细节
{
    QVBoxLayout* local = addSection(layout, QStringLiteral("局部对比")); // 局部
    addSlider(local, QStringLiteral("清晰度"), -100, 100, m_params.clarity, 1, 0, [this](double v)
    {
        m_params.clarity = v;
        markChanged();
    });
    addSlider(local, QStringLiteral("纹理"), -100, 100, m_params.texture, 1, 0, [this](double v)
    {
        m_params.texture = v;
        markChanged();
    });
    addSlider(local, QStringLiteral("去雾"), -100, 100, m_params.dehaze, 1, 0, [this](double v)
    {
        m_params.dehaze = v;
        markChanged();
    });
    QVBoxLayout* sharpen = addSection(layout, QStringLiteral("锐化")); // 锐化
    addSlider(sharpen, QStringLiteral("强度"), 0, 200, m_params.sharpenAmount, 1, 0, [this](double v)
    {
        m_params.sharpenAmount = v;
        markChanged();
    });
    addSlider(sharpen, QStringLiteral("半径"), 0.3, 10, m_params.sharpenRadius, 0.1, 1, [this](double v)
    {
        m_params.sharpenRadius = v;
        markChanged();
    });
    addSlider(sharpen, QStringLiteral("阈值"), 0, 100, m_params.sharpenThreshold, 1, 0, [this](double v)
    {
        m_params.sharpenThreshold = v;
        markChanged();
    });
    QVBoxLayout* noise = addSection(layout, QStringLiteral("降噪")); // 降噪
    addSlider(noise, QStringLiteral("亮度降噪"), 0, 100, m_params.denoiseLuma, 1, 0, [this](double v)
    {
        m_params.denoiseLuma = v;
        markChanged();
    });
    addSlider(noise, QStringLiteral("色彩降噪"), 0, 100, m_params.denoiseChroma, 1, 0, [this](double v)
    {
        m_params.denoiseChroma = v;
        markChanged();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 特效页 -------------------------------------

// 特效页
void XuMainWindow::buildEffectsPanel(QVBoxLayout* layout) // 特效
{
    static const char* effectNames[] = {
        "无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离",
        "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"
    }; // 名称
    QVBoxLayout* effect = addSection(layout, QStringLiteral("内置特效")); // 分组
    effect->addWidget(xuMakeComboRow(effect->parentWidget(), QStringLiteral("特效"), [&]()
                                     {
                                         QStringList names;
                                         for (int i = 0; i < XuEffectCount; ++i)
                                             names << QString::fromUtf8(
                                                 effectNames[i]);
                                         return names;
                                     }(), m_params.effectType, [this](int index)
                                     {
                                         m_params.effectType = index;
                                         markChanged();
                                     }));
    addSlider(effect, QStringLiteral("强度"), 0, 100, m_params.effectAmount, 1, 0, [this](double v)
    {
        m_params.effectAmount = v;
        markChanged();
    });
    addSlider(effect, QStringLiteral("半径"), 0.5, 60, m_params.effectRadius, 0.5, 1, [this](double v)
    {
        m_params.effectRadius = v;
        markChanged();
    });
    addSlider(effect, QStringLiteral("动感角度"), -180, 180, m_params.effectAngle, 1, 0, [this](double v)
    {
        m_params.effectAngle = v;
        markChanged();
    });
    addSlider(effect, QStringLiteral("像素块大小"), 2, 80, m_params.pixelSize, 1, 0, [this](double v)
    {
        m_params.pixelSize = v;
        markChanged();
    });
    addSlider(effect, QStringLiteral("色调分离级数"), 2, 32, m_params.posterizeLevels, 1, 0, [this](double v)
    {
        m_params.posterizeLevels = int(v);
        markChanged();
    });
    QVBoxLayout* threshold = addSection(layout, QStringLiteral("二值化与边缘")); // 阈值
    addSlider(threshold, QStringLiteral("阈值"), 0, 255, m_params.thresholdValue, 1, 0, [this](double v)
    {
        m_params.thresholdValue = int(v);
        markChanged();
    });
    threshold->addWidget(xuMakeSwitchRow(threshold->parentWidget(), QStringLiteral("自适应阈值"), m_params.thresholdAdaptive,
                                         [this](bool on)
                                         {
                                             if (on && !m_originalPreview.isNull()) // 打开时把实际阈值写回手调区域
                                             {
                                                 int used = m_params.thresholdValue;
                                                 XuImageOps::thresholdAdaptive(m_originalPreview, used);
                                                 m_params.thresholdValue = used;
                                             }
                                             m_params.thresholdAdaptive = on;
                                             markChanged();
                                             QTimer::singleShot(0, this, [this]()
                                             {
                                                 buildPanels();
                                             }); // 同步阈值滑块
                                         }));
    threshold->addWidget(xuMakeSwitchRow(threshold->parentWidget(), QStringLiteral("边缘叠加到彩图"), m_params.sobelOverlay,
                                         [this](bool on)
                                         {
                                             m_params.sobelOverlay = on;
                                             markChanged();
                                         }));
    QVBoxLayout* tone = addSection(layout, QStringLiteral("双色调与柔光")); // 双色
    tone->addWidget(xuMakeColorRow(tone->parentWidget(), QStringLiteral("暗部颜色"), m_params.duotoneShadow,
                                   [this](const QColor& c)
                                   {
                                       m_params.duotoneShadow = c;
                                       markChanged();
                                   }));
    tone->addWidget(xuMakeColorRow(tone->parentWidget(), QStringLiteral("亮部颜色"), m_params.duotoneHighlight,
                                   [this](const QColor& c)
                                   {
                                       m_params.duotoneHighlight = c;
                                       markChanged();
                                   }));
    addSlider(tone, QStringLiteral("柔光阈值"), 0, 100, m_params.softGlowThreshold, 1, 0, [this](double v)
    {
        m_params.softGlowThreshold = v;
        markChanged();
    });
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 几何页 -------------------------------------

// 几何页
void XuMainWindow::buildGeometryPanel(QVBoxLayout* layout) // 几何
{
    QVBoxLayout* rotate = addSection(layout, QStringLiteral("旋转与翻转")); // 旋转
    QHBoxLayout* rotateButtons = new QHBoxLayout(); // 按钮行
    rotateButtons->addWidget(xuMakeButton(rotate->parentWidget(), QStringLiteral("逆时针 90°"), false, [this]()
    {
        m_params.quarterTurns = (m_params.quarterTurns + 3) % 4;
        markChanged(); // 逆时针
    }));
    rotateButtons->addWidget(xuMakeButton(rotate->parentWidget(), QStringLiteral("顺时针 90°"), false, [this]()
    {
        m_params.quarterTurns = (m_params.quarterTurns + 1) % 4;
        markChanged(); // 顺时针
    }));
    rotateButtons->addWidget(xuMakeButton(rotate->parentWidget(), QStringLiteral("180°"), false, [this]()
    {
        m_params.quarterTurns = (m_params.quarterTurns + 2) % 4;
        markChanged(); // 180
    }));
    rotate->addLayout(rotateButtons); // 加入
    addSlider(rotate, QStringLiteral("校正角度"), -45, 45, m_params.straighten, 0.1, 1, [this](double v)
    {
        m_params.straighten = v;
        markChanged();
    });
    rotate->addWidget(xuMakeSwitchRow(rotate->parentWidget(), QStringLiteral("水平翻转"), m_params.flipH, [this](bool on)
    {
        m_params.flipH = on;
        markChanged();
    }));
    rotate->addWidget(xuMakeSwitchRow(rotate->parentWidget(), QStringLiteral("垂直翻转"), m_params.flipV, [this](bool on)
    {
        m_params.flipV = on;
        markChanged();
    }));
    QVBoxLayout* crop = addSection(layout, QStringLiteral("裁剪")); // 裁剪
    // 只更新取景遮罩，不重新渲染（预览显示未裁剪的完整画面，导出时才裁切）
    auto syncCropOverlay = [this]()
    {
        if (m_viewer)
            m_viewer->setCropOverlay(m_params.cropEnabled,
                                     QRectF(m_params.cropX, m_params.cropY, m_params.cropW, m_params.cropH));
    };
    crop->addWidget(xuMakeSwitchRow(crop->parentWidget(), QStringLiteral("启用裁剪"), m_params.cropEnabled,
                                    [this, syncCropOverlay](bool on)
                                    {
                                        m_params.cropEnabled = on; // 开关
                                        recordUndo(); // 历史
                                        syncCropOverlay(); // 更新取景框
                                    }));
    // 裁剪滑块：拖动边缘时保持对边不动，逻辑与 ACR 一致
    auto makeCropSlider = [&](const QString& label, double minimum, double maximum, double value,
                              const std::function<void(double)>& onChange)
    {
        XuSliderRow row = xuMakeSliderRow(crop->parentWidget(), label, minimum, maximum,
                                          value, 0.005, 3, onChange);
        crop->addWidget(row.widget);
        QObject::connect(row.slider, &QSlider::sliderReleased, this, [this]()
        {
            QTimer::singleShot(0, this, [this]()
            {
                buildPanels();
            });
        });
        return row;
    };
    makeCropSlider(QStringLiteral("左边界"), 0.0, 1.0, m_params.cropX, [this, syncCropOverlay](double v)
    {
        const double right = m_params.cropX + m_params.cropW; // 固定右边界
        m_params.cropX = xuClamp(v, 0.0, std::max(0.0, right - 0.02));
        m_params.cropW = right - m_params.cropX;
        m_params.cropEnabled = true;
        recordUndo();
        syncCropOverlay();
    });
    makeCropSlider(QStringLiteral("上边界"), 0.0, 1.0, m_params.cropY, [this, syncCropOverlay](double v)
    {
        const double bottom = m_params.cropY + m_params.cropH; // 固定下边界
        m_params.cropY = xuClamp(v, 0.0, std::max(0.0, bottom - 0.02));
        m_params.cropH = bottom - m_params.cropY;
        m_params.cropEnabled = true;
        recordUndo();
        syncCropOverlay();
    });
    makeCropSlider(QStringLiteral("宽度"), 0.0, 1.0, m_params.cropW, [this, syncCropOverlay](double v)
    {
        m_params.cropW = xuClamp(v, 0.02, 1.0 - m_params.cropX);
        m_params.cropEnabled = true;
        recordUndo();
        syncCropOverlay();
    });
    makeCropSlider(QStringLiteral("高度"), 0.0, 1.0, m_params.cropH, [this, syncCropOverlay](double v)
    {
        m_params.cropH = xuClamp(v, 0.02, 1.0 - m_params.cropY);
        m_params.cropEnabled = true;
        recordUndo();
        syncCropOverlay();
    });
    // 常用比例
    QComboBox* aspectCombo = new QComboBox(crop->parentWidget()); // 比例
    aspectCombo->addItems({
        QStringLiteral("自由"), QStringLiteral("1:1 方形"), QStringLiteral("4:3"),
        QStringLiteral("3:2"), QStringLiteral("16:9"), QStringLiteral("5:4")
    }); // 选项
    static const double ratios[6] = {0.0, 1.0, 4.0 / 3.0, 3.0 / 2.0, 16.0 / 9.0, 5.0 / 4.0}; // 比例表
    int currentRatio = 0; // 当前比例项
    for (int i = 0; i < 6; ++i)
        if (std::fabs(m_cropRatio - ratios[i]) < 1e-3)
            currentRatio = i;
    aspectCombo->setCurrentIndex(currentRatio); // 恢复选择
    crop->addWidget(aspectCombo); // 加入
    if (m_viewer)
        m_viewer->setCropRatio(m_cropRatio); // 同步比例锁
    connect(aspectCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, aspectCombo, syncCropOverlay](int index)
            {
                const double ratio = ratios[index]; // 目标比例（0 = 自由）
                m_cropRatio = ratio; // 保存
                if (m_viewer)
                    m_viewer->setCropRatio(ratio); // 同步
                if (index == 0) // 自由：保持现有框
                {
                    syncCropOverlay();
                    return;
                }
                // 以当前中心为基准，生成能放下的最大比例框
                double imageW = m_originalPreview.isNull() ? 1.0 : m_originalPreview.width();
                double imageH = m_originalPreview.isNull() ? 1.0 : m_originalPreview.height();
                const double k = ratio * imageH / std::max(1.0, imageW); // 归一化宽高比
                double w = 0.9, h = w / k; // 先按宽
                if (h > 0.9)
                {
                    h = 0.9;
                    w = h * k;
                }
                const double cx = m_params.cropX + m_params.cropW / 2.0; // 当前中心
                const double cy = m_params.cropY + m_params.cropH / 2.0;
                m_params.cropEnabled = true;
                m_params.cropW = xuClamp(w, 0.02, 1.0);
                m_params.cropH = xuClamp(h, 0.02, 1.0);
                m_params.cropX = xuClamp(cx - m_params.cropW / 2.0, 0.0, 1.0 - m_params.cropW);
                m_params.cropY = xuClamp(cy - m_params.cropH / 2.0, 0.0, 1.0 - m_params.cropH);
                recordUndo();
                syncCropOverlay();
                QTimer::singleShot(0, this, [this]()
                {
                    buildPanels();
                }); // 同步滑块
            });
    QVBoxLayout* resize = addSection(layout, QStringLiteral("输出尺寸")); // 尺寸
    resize->addWidget(xuMakeSwitchRow(resize->parentWidget(), QStringLiteral("启用输出缩放"), m_params.resizeEnabled,
                                      [this](bool on)
                                      {
                                          m_params.resizeEnabled = on;
                                          markChanged();
                                      }));
    resize->addWidget(xuMakeButton(resize->parentWidget(), QStringLiteral("设置输出尺寸…"), false, [this]()
    {
        int w = m_params.resizeWidth > 0
                    ? m_params.resizeWidth
                    : (m_originalPreview.isNull() ? 0 : m_originalPreview.width()); // 宽
        int h = m_params.resizeHeight > 0
                    ? m_params.resizeHeight
                    : (m_originalPreview.isNull() ? 0 : m_originalPreview.height()); // 高
        bool keep = m_params.resizeKeepAspect; // 比例
        QSize size = m_originalPreview.isNull() ? QSize(1, 1) : m_originalPreview.size(); // 源尺寸
        if (xuShowResizeDialog(this, size, w, h, keep)) // 对话框
        {
            m_params.resizeEnabled = true; // 启用
            m_params.resizeWidth = w; // 宽
            m_params.resizeHeight = h; // 高
            m_params.resizeKeepAspect = keep; // 比例
            markChanged(); // 刷新
        }
    }));
    resize->addWidget(xuMakeComboRow(resize->parentWidget(), QStringLiteral("输出色彩空间"),
                                     {
                                         QStringLiteral("sRGB"), QStringLiteral("AdobeRGB"), QStringLiteral("ProPhoto"),
                                         QStringLiteral("DisplayP3"), QStringLiteral("Rec2020")
                                     },
                                     0, [this](int index)
                                     {
                                         static const char* spaces[] = {
                                             "sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"
                                         }; // 空间
                                         m_params.colorSpace = QString::fromLatin1(spaces[index]); // 设置
                                         markChanged(); // 刷新
                                     }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 视觉页 -------------------------------------

// 视觉页
void XuMainWindow::buildCvPanel(QVBoxLayout* layout) // 视觉
{
    QVBoxLayout* cv = addSection(layout, QStringLiteral("计算机视觉工具")); // 分组
    cv->addWidget(xuMakeSwitchRow(cv->parentWidget(), QStringLiteral("启用视觉工具链"), m_params.cvEnabled, [this](bool on)
    {
        m_params.cvEnabled = on;
        markChanged();
    }));
    cv->addWidget(xuMakeSwitchRow(cv->parentWidget(), QStringLiteral("先灰度化"), m_params.cvUseGray, [this](bool on)
    {
        m_params.cvUseGray = on;
        markChanged();
    }));
    addSlider(cv, QStringLiteral("红权重"), 0, 10, m_params.grayWeightR, 1, 0, [this](double v)
    {
        m_params.grayWeightR = int(v);
        markChanged();
    });
    addSlider(cv, QStringLiteral("绿权重"), 0, 10, m_params.grayWeightG, 1, 0, [this](double v)
    {
        m_params.grayWeightG = int(v);
        markChanged();
    });
    addSlider(cv, QStringLiteral("蓝权重"), 0, 10, m_params.grayWeightB, 1, 0, [this](double v)
    {
        m_params.grayWeightB = int(v);
        markChanged();
    });
    addSlider(cv, QStringLiteral("均值滤波半径"), 0, 10, m_params.meanRadius, 1, 0, [this](double v)
    {
        m_params.meanRadius = int(v);
        markChanged();
    });
    addSlider(cv, QStringLiteral("伽马"), 0.2, 3.0, m_params.cvGamma, 0.01, 2, [this](double v)
    {
        m_params.cvGamma = v;
        markChanged();
    });
    cv->addWidget(xuMakeComboRow(cv->parentWidget(), QStringLiteral("函数变换"),
                                 {
                                     QStringLiteral("对数变换"), QStringLiteral("反色"), QStringLiteral("分段线性拉伸"),
                                     QStringLiteral("色调分离"), QStringLiteral("伪彩色")
                                 },
                                 m_params.cvToneFunction, [this](int index)
                                 {
                                     m_params.cvToneFunction = index;
                                     markChanged();
                                 }));
    addSlider(cv, QStringLiteral("函数参数"), 0, 100, m_params.cvToneParam, 1, 0, [this](double v)
    {
        m_params.cvToneParam = int(v);
        markChanged();
    });
    QVBoxLayout* face = addSection(layout, QStringLiteral("人脸")); // 人脸
    face->addWidget(xuMakeSwitchRow(face->parentWidget(), QStringLiteral("启用肤色人脸定位"), m_params.faceDetectEnabled,
                                    [this](bool on)
                                    {
                                        m_params.faceDetectEnabled = on; // 设置
                                        if (on)
                                            detectFaces(); // 立即检测
                                    }));
    face->addWidget(xuMakeSwitchRow(face->parentWidget(), QStringLiteral("人脸区域柔化提亮"), m_params.faceEnhance,
                                    [this](bool on)
                                    {
                                        m_params.faceEnhance = on; // 设置
                                        if (on && !m_params.cvEnabled) // 需要 CV
                                            m_params.cvEnabled = true; // 自动打开
                                        markChanged(); // 刷新
                                    }));
    face->addWidget(xuMakeButton(face->parentWidget(), QStringLiteral("立即检测人脸"), false, [this]()
    {
        detectFaces();
    }));
    face->addWidget(xuMakeButton(face->parentWidget(), QStringLiteral("清除人脸框"), false, [this]()
    {
        m_faces.clear(); // 清空
        if (m_viewer)
            m_viewer->setFaces(m_faces); // 更新视图
        updateInfo(); // 更新信息
    }));
    layout->addStretch(1); // 弹簧
}

// ------------------------------- 预设页 -------------------------------------

// 预设页
void XuMainWindow::buildPresetPanel(QVBoxLayout* layout) // 预设
{
    QVBoxLayout* preset = addSection(layout, QStringLiteral("风格预设")); // 分组
    QListWidget* list = new QListWidget(preset->parentWidget()); // 列表
    list->addItems(xuPresetNames()); // 填充
    preset->addWidget(list); // 加入
    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item)
    {
        if (item)
            applyPresetByName(item->text()); // 双击应用
    });
    preset->addWidget(xuMakeButton(preset->parentWidget(), QStringLiteral("应用选中预设"), true, [this, list]()
    {
        if (list->currentItem())
            applyPresetByName(list->currentItem()->text()); // 应用
    }));
    preset->addWidget(xuMakeButton(preset->parentWidget(), QStringLiteral("保存当前为预设…"), false, [this]()
    {
        saveCurrentPreset(); // 保存
    }));
    preset->addWidget(xuMakeButton(preset->parentWidget(), QStringLiteral("删除选中用户预设"), false, [this, list]()
    {
        if (!list->currentItem()) return; // 没有选中
        QString error; // 错误
        if (!xuDeletePreset(list->currentItem()->text(), &error)) // 删除
            QMessageBox::information(this, QStringLiteral("预设"), error); // 提示
        else // 成功
        {
            QTimer::singleShot(0, this, [this]() { buildPanels(); }); // 延迟重建
            showMessage(QStringLiteral("预设已删除")); // 提示
        }
    }));
    QVBoxLayout* clipboard = addSection(layout, QStringLiteral("设置剪贴板")); // 剪贴板
    clipboard->addWidget(xuMakeButton(clipboard->parentWidget(), QStringLiteral("复制当前设置"), false, [this]()
    {
        copySettings();
    }));
    clipboard->addWidget(xuMakeButton(clipboard->parentWidget(), QStringLiteral("粘贴设置"), false, [this]()
    {
        pasteSettings();
    }));
    QVBoxLayout* files = addSection(layout, QStringLiteral("预设文件")); // 文件
    files->addWidget(xuMakeButton(files->parentWidget(), QStringLiteral("从文件导入预设…"), false, [this]()
    {
        const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("导入预设"), QString(),
                                                          QStringLiteral("预设 (*.json);;所有文件 (*.*)")); // 选择
        if (file.isEmpty())
            return; // 取消
        QString name, error; // 名称/错误
        XuParams params; // 参数
        if (!xuImportPresetFile(file, name, params, &error)) // 导入
        {
            QMessageBox::warning(this, QStringLiteral("导入预设"), error); // 失败
            return; // 返回
        }
        applyParams(params); // 应用
        QString saveError; // 保存错误
        xuSavePreset(name, params, &saveError); // 自动保存到用户预设
        QTimer::singleShot(0, this, [this]()
        {
            buildPanels();
        }); // 延迟重建
        showMessage(QStringLiteral("已导入预设：") + name); // 提示
    }));
    files->addWidget(xuMakeButton(files->parentWidget(), QStringLiteral("导出当前预设…"), false, [this]()
    {
        const QString file = QFileDialog::getSaveFileName(this, QStringLiteral("导出预设"),
                                                          QStringLiteral("my_preset.json"),
                                                          QStringLiteral("预设 (*.json)")); // 选择
        if (file.isEmpty())
            return; // 取消
        QString error; // 错误
        if (!xuExportPresetFile(QStringLiteral("导出的预设"), m_params, file, &error)) // 导出
            QMessageBox::warning(this, QStringLiteral("导出预设"), error); // 失败
        else // 成功
            showMessage(QStringLiteral("预设已导出")); // 提示
    }));
    layout->addStretch(1); // 弹簧
}

// 右侧面板
void XuMainWindow::buildRightPanel() // 右侧
{
    QVBoxLayout* layout = qobject_cast<QVBoxLayout*>(ui->curveHost->layout()); // 现有布局
    if (!layout) // 没有
    {
        layout = new QVBoxLayout(ui->curveHost); // 新建
        layout->setContentsMargins(0, 0, 0, 0); // 无边距
    }
    clearLayout(layout); // 清空
    QHBoxLayout* channels = new QHBoxLayout(); // 通道按钮行
    const QStringList channelNames = {
        QStringLiteral("RGB"), QStringLiteral("红"), QStringLiteral("绿"), QStringLiteral("蓝")
    }; // 名称
    QPushButton* buttons[4] = {nullptr, nullptr, nullptr, nullptr}; // 按钮数组
    for (int i = 0; i < 4; ++i) // 创建
    {
        buttons[i] = new QPushButton(channelNames[i], ui->curveHost); // 按钮
        buttons[i]->setCheckable(true); // 可选中
        buttons[i]->setChecked(i == 0); // 默认 RGB
        channels->addWidget(buttons[i]); // 加入
    }
    // 必须等四个按钮全部创建完再绑定信号，否则按值捕获的数组里会有空指针
    for (int i = 0; i < 4; ++i) // 绑定
    {
        connect(buttons[i], &QPushButton::clicked, this, [this, i, buttons]()
        {
            // 点击
            for (int k = 0; k < 4; ++k)
                if (buttons[k])
                    buttons[k]->setChecked(k == i); // 单选（跳过空指针）
            if (m_curve)
                m_curve->setChannel(i); // 切通道
        });
    }
    layout->addLayout(channels); // 加入
    m_curve = new XuCurveEditor(ui->curveHost); // 曲线编辑器
    m_curve->setCurveSet(m_params.curve); // 初始曲线
    layout->addWidget(m_curve, 1); // 加入
    m_curve->onCurveChanged = [this]()
    {
        // 曲线变化
        m_params.curve = m_curve->curveSet(); // 同步
        m_params.curve.enabled = true; // 启用
        markChanged(); // 刷新
    };
    QPushButton* resetCurve = new QPushButton(QStringLiteral("重置当前水平/通道"), ui->curveHost); // 重置
    layout->addWidget(resetCurve); // 加入
    connect(resetCurve, &QPushButton::clicked, this, [this]()
    {
        // 点击
        m_params.curve.reset(); // 重置
        m_params.curve.enabled = true; // 启用
        m_curve->setCurveSet(m_params.curve); // 同步
        markChanged(); // 刷新
    });
}

// ------------------------------- 文件操作 -----------------------------------

// 打开文件对话框
void XuMainWindow::openFileDialog() // 打开
{
    const QString start = xuSettingString(XuKeys::LastDir, QDir::homePath()); // 起始目录
    const QStringList files = QFileDialog::getOpenFileNames(this, QStringLiteral("打开图片"), start, xuOpenFileFilter());
    // 选择
    if (files.isEmpty()) // 取消
        return; // 返回
    xuSetSetting(XuKeys::LastDir, QFileInfo(files.first()).absolutePath()); // 记住目录
    appendFiles(files); // 追加
    openPath(files.first()); // 打开第一张
}

// 打开文件夹
void XuMainWindow::openFolderDialog() // 文件夹
{
    const QString start = xuSettingString(XuKeys::LastDir, QDir::homePath()); // 起始
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("打开文件夹"), start); // 选择
    if (dir.isEmpty()) // 取消
        return; // 返回
    xuSetSetting(XuKeys::LastDir, dir); // 记住
    const QDir directory(dir); // 目录
    const QStringList filters = {
        QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
        QStringLiteral("*.bmp"), QStringLiteral("*.gif"), QStringLiteral("*.ico"),
        QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
        QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
        QStringLiteral("*.cr2"), QStringLiteral("*.cr3"), QStringLiteral("*.raf"),
        QStringLiteral("*.orf"), QStringLiteral("*.rw2"), QStringLiteral("*.pef")
    }; // 过滤
    QStringList files; // 结果
    for (const QFileInfo& info : directory.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
        files << info.absoluteFilePath(); // 加入
    if (files.isEmpty()) // 没有图片
    {
        QMessageBox::information(this, QStringLiteral("打开文件夹"), QStringLiteral("该文件夹里没有支持的图片")); // 提示
        return; // 返回
    }
    appendFiles(files); // 追加
    openPath(files.first()); // 打开第一张
}

// 打开指定文件
void XuMainWindow::openPath(const QString& path, bool addToList) // 打开
{
    if (path.isEmpty()) // 空路径
        return; // 返回
    QString error; // 错误
    const QImage image = xuLoadImage(path, &error); // 读取
    if (image.isNull()) // 失败
    {
        QMessageBox::warning(this, QStringLiteral("无法打开图片"),
                             QStringLiteral("%1\n\n%2").arg(path, error)); // 提示
        return; // 返回
    }
    m_loading = true; // 载入中
    ++m_renderGeneration; // 作废旧渲染结果
    m_currentPath = path; // 当前路径
    m_exif = xuReadExif(path); // EXIF
    m_originalPreview = XuImageOps::fitPreview(image, m_previewEdge); // 原图预览
    m_engine.setSource(image); // 传给引擎
    // 换图时重置几何，保留调色参数
    m_params.quarterTurns = 0; // 旋转
    m_params.straighten = 0.0; // 校正
    m_params.flipH = false; // 翻转
    m_params.flipV = false; // 翻转
    m_params.cropEnabled = false; // 裁剪
    m_params.cropX = 0.0;
    m_params.cropY = 0.0;
    m_params.cropW = 1.0;
    m_params.cropH = 1.0; // 裁剪
    m_cropRatio = 0.0; // 自由比例
    m_params.resizeEnabled = false; // 缩放
    // 自动测光
    if (xuSettingBool(XuKeys::AutoExposure, false)) // 设置开启
        m_params.exposure = XuImageOps::estimateAutoExposureEv(m_originalPreview); // 自动曝光
    // 文件名列表
    if (addToList && !m_files.contains(path)) // 需要加入
    {
        m_files.append(path); // 追加
        m_currentIndex = m_files.size() - 1; // 索引
    }
    else // 已在列表
    {
        m_currentIndex = m_files.indexOf(path); // 查索引
        if (m_currentIndex < 0) // 不在
        {
            m_files.append(path); // 追加
            m_currentIndex = m_files.size() - 1; // 索引
        }
    }
    refreshFilmstrip(); // 刷新胶片条
    xuAddRecentFile(path); // 记录最近
    m_viewer->setOriginal(m_originalPreview); // 对比原图
    m_viewer->setImage(QImage()); // 先清空
    m_viewer->fitToWindow(); // 适应
    m_faces.clear(); // 清人脸
    m_viewer->setFaces(m_faces); // 更新
    if (m_params.faceDetectEnabled) // 需要人脸
        detectFaces(); // 检测
    m_historyAnchor = m_params; // 历史锚点
    m_undoStack.clear(); // 清撤销
    m_redoStack.clear(); // 清重做
    updateInfo(); // 信息
    updateTitle(); // 标题
    m_loading = false; // 结束载入
    scheduleRender(true); // 立即渲染
}

// 打开列表中的图片
void XuMainWindow::openIndex(int index) // 打开索引
{
    if (index < 0 || index >= m_files.size()) // 越界
        return; // 返回
    openPath(m_files[index], false); // 打开
}

// 追加文件
void XuMainWindow::appendFiles(const QStringList& files) // 追加
{
    for (const QString& file : files) // 遍历
    {
        if (QFileInfo(file).isDir()) // 目录
        {
            const QDir dir(file); // 目录
            const QStringList filters = {
                QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
                QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
                QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
                QStringLiteral("*.cr2"), QStringLiteral("*.raf"), QStringLiteral("*.orf")
            }; // 过滤
            for (const QFileInfo& info : dir.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
                if (!m_files.contains(info.absoluteFilePath()))
                    m_files.append(info.absoluteFilePath()); // 追加
        }
        else if (isSupportedImage(file) && !m_files.contains(file)) // 支持的文件
            m_files.append(file); // 追加
    }
    refreshFilmstrip(); // 刷新
}

// 刷新胶片条
void XuMainWindow::refreshFilmstrip() // 刷新
{
    if (!m_filmstrip) // 没有控件
        return; // 返回
    const bool wasLoading = m_loading; // 记录状态
    m_loading = true; // 阻止回调
    m_filmstrip->setThumbnails(m_files); // 重建
    m_filmstrip->setCurrentIndexSafe(m_currentIndex); // 选中
    m_loading = wasLoading; // 恢复
}

// 从剪贴板粘贴
void XuMainWindow::pasteFromClipboard() // 粘贴
{
    const QImage image = QApplication::clipboard()->image(); // 读图
    if (image.isNull()) // 没有图片
    {
        QMessageBox::information(this, QStringLiteral("粘贴"), QStringLiteral("剪贴板里没有图片")); // 提示
        return; // 返回
    }
    m_loading = true; // 载入中
    m_currentPath.clear(); // 无路径
    m_exif = XuExifInfo(); // 无 EXIF
    m_originalPreview = XuImageOps::fitPreview(image, m_previewEdge); // 预览
    m_engine.setSource(image); // 源图
    m_params.cropEnabled = false; // 重置裁剪
    m_params.cropX = 0.0;
    m_params.cropY = 0.0;
    m_params.cropW = 1.0;
    m_params.cropH = 1.0;
    m_cropRatio = 0.0; // 自由比例
    m_faces.clear(); // 清人脸
    m_viewer->setFaces(m_faces); // 更新
    m_viewer->setOriginal(m_originalPreview); // 对比图
    m_viewer->fitToWindow(); // 适应
    m_historyAnchor = m_params; // 锚点
    m_undoStack.clear(); // 清撤销
    m_redoStack.clear(); // 清重做
    m_loading = false; // 完成
    updateInfo(); // 信息
    updateTitle(); // 标题
    scheduleRender(true); // 渲染
}

// ------------------------------- 渲染 ---------------------------------------

// 安排渲染
void XuMainWindow::scheduleRender(bool immediate) // 安排
{
    if (m_engine.source().isNull()) // 没有源图
        return; // 返回
    if (immediate) // 立即
        startRenderNow(); // 直接
    else // 防抖
        m_renderTimer.start(70); // 70ms
}

// 开始渲染
void XuMainWindow::startRenderNow() // 立即渲染
{
    if (m_engine.source().isNull()) // 没有图
        return; // 返回
    if (m_rendering) // 正在渲染
    {
        m_pendingRender = true; // 标记
        return; // 返回
    }
    m_rendering = true; // 标记
    m_activeGeneration = ++m_renderGeneration; // 代次
    XuParams params = m_params; // 复制参数
    // ACR 风格：裁剪时预览显示完整画面，裁剪框只作为取景遮罩，导出时才真正裁切
    params.cropEnabled = false;
    // 拖动滑块期间用半分辨率草稿，松开鼠标后再补一次全质量渲染
    int edge = m_previewEdge; // 预览尺寸
    const bool draggingMouse = QGuiApplication::mouseButtons() != Qt::NoButton; // 鼠标是否按下
    if (draggingMouse && edge > 1000) // 拖动中降采样
    {
        edge = std::max(900, edge / 2); // 半尺寸
        setProperty("xuDraftFrame", true); // 记录草稿帧
    }
    else // 非拖动
        setProperty("xuDraftFrame", false); // 清除草稿帧
    m_renderWatcher.setFuture(QtConcurrent::run([this, params, edge]() -> XuRenderResult
    {
        // 后台渲染
        try // 异常保护
        {
            return m_engine.render(params, true, edge); // 渲染
        }
        catch (const std::exception& e) // 标准异常
        {
            XuRenderResult result; // 结果
            result.note = QString::fromUtf8(e.what()); // 错误信息
            return result; // 返回
        }
        catch (...) // 其它异常
        {
            XuRenderResult result; // 结果
            result.note = QStringLiteral("渲染时发生未知错误"); // 信息
            return result; // 返回
        }
    }));
}

// 显示渲染结果
void XuMainWindow::displayResult(const XuRenderResult& result) // 显示
{
    if (result.image.isNull()) // 渲染失败
    {
        if (!result.note.isEmpty()) // 有信息
            showMessage(result.note, true); // 提示
        return; // 返回
    }
    m_viewer->setImage(result.image); // 显示
    m_viewer->setOriginal(m_originalPreview); // 对比图
    m_viewer->setSplitEnabled(m_compare); // 分屏
    m_viewer->setCropOverlay(m_params.cropEnabled,
                             QRectF(m_params.cropX, m_params.cropY, m_params.cropW, m_params.cropH)); // 裁剪
    m_viewer->setFaces(m_faces); // 人脸
    if (!property("xuDraftFrame").toBool()) // 草稿帧不算直方图
        updateHistogram(result.image); // 直方图
    ui->statusRender->setText(QStringLiteral("%1 ms").arg(result.elapsedMs, 0, 'f', 1)); // 耗时
    if (m_curve)
        m_curve->setCurveSet(m_params.curve); // 同步曲线
}

// 更新直方图
void XuMainWindow::updateHistogram(const QImage& image) // 直方图
{
    if (!m_histogram || image.isNull()) // 无效
        return; // 返回
    m_histogram->setData(XuImageOps::histogram(image)); // 计算并设置
}

// ------------------------------- 历史 ---------------------------------------

// 记录撤销点（带 500ms 合并，避免拖动滑块产生上百条历史）
void XuMainWindow::recordUndo() // 记录
{
    if (!m_undoTimer.isValid() || m_undoTimer.elapsed() > 500) // 新的一次操作
    {
        m_undoStack.append(m_historyAnchor); // 压入改动前状态
        while (m_undoStack.size() > m_maxUndo) // 限制
            m_undoStack.removeFirst(); // 删除最旧
        m_redoStack.clear(); // 清重做
    }
    m_undoTimer.restart(); // 重置计时
    m_historyAnchor = m_params; // 更新锚点
}

// 参数变化入口
void XuMainWindow::markChanged(const char*) // 变化
{
    recordUndo(); // 历史
    scheduleRender(); // 渲染
    updateInfo(); // 信息（胶片名等）
}

// 撤销
void XuMainWindow::undo() // 撤销
{
    if (m_undoStack.isEmpty()) // 没有历史
        return; // 返回
    m_redoStack.append(m_params); // 当前存入重做
    m_params = m_undoStack.takeLast(); // 取上一个
    m_historyAnchor = m_params; // 锚点
    m_undoTimer.restart(); // 计时
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    }); // 下一轮事件循环重建，避免删除正在发信号的控件
    scheduleRender(true); // 渲染
    showMessage(QStringLiteral("已撤销")); // 提示
}

// 重做
void XuMainWindow::redo() // 重做
{
    if (m_redoStack.isEmpty()) // 没有
        return; // 返回
    m_undoStack.append(m_params); // 当前存入撤销
    m_params = m_redoStack.takeLast(); // 取重做
    m_historyAnchor = m_params; // 锚点
    m_undoTimer.restart(); // 计时
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    }); // 延迟重建
    scheduleRender(true); // 渲染
    showMessage(QStringLiteral("已重做")); // 提示
}

// 应用一组参数
void XuMainWindow::applyParams(const XuParams& params, bool remember) // 应用
{
    if (remember) // 记录
    {
        m_undoStack.append(m_historyAnchor); // 旧状态
        while (m_undoStack.size() > m_maxUndo)
            m_undoStack.removeFirst(); // 限制
        m_redoStack.clear(); // 清重做
    }
    m_params = params; // 设置
    m_historyAnchor = m_params; // 锚点
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    }); // 延迟重建，避免在回调中删除自身
    scheduleRender(true); // 渲染
    updateInfo(); // 信息
}

// 重置
void XuMainWindow::resetAll() // 重置
{
    applyParams(XuParams()); // 默认参数
    m_faces.clear(); // 清人脸
    if (m_viewer)
        m_viewer->setFaces(m_faces); // 更新
    showMessage(QStringLiteral("已重置全部调整")); // 提示
}

// ------------------------------- 导出 ---------------------------------------

// 导出对话框
void XuMainWindow::quickExport() // 导出
{
    if (m_engine.source().isNull()) // 没有图
    {
        QMessageBox::information(this, QStringLiteral("导出"), QStringLiteral("请先打开一张图片")); // 提示
        return; // 返回
    }
    XuExportOptions options; // 选项
    options.format = xuSettingString(XuKeys::ExportFormat, QStringLiteral("jpg")); // 格式
    options.quality = xuSettingInt(XuKeys::ExportQuality, 95); // 质量
    options.directory = xuSettingString(XuKeys::ExportDir,
                                        QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport")); // 目录
    options.pattern = xuSettingString(XuKeys::ExportPattern, QStringLiteral("%name%_%film%")); // 模板
    options.width = m_engine.source().width(); // 宽
    options.height = m_engine.source().height(); // 高
    if (!xuShowExportDialog(this, m_engine.source().size(), options)) // 对话框
        return; // 取消
    const XuFilmProfile* film = xuFindFilm(m_params.filmStock); // 胶片
    const XuPrintProfile* paper = xuFindPrint(m_params.printStock); // 相纸
    const QString path = xuBuildExportPath(options.directory, m_currentPath,
                                           options.pattern,
                                           film ? film->nameEn : QStringLiteral("digital"),
                                           paper ? paper->nameEn : QStringLiteral("paper"),
                                           std::max(0, m_currentIndex), options.format); // 路径
    if (exportToFile(path, options.format, options.quality, options.includeWatermark,
                     options.resize ? options.width : 0, options.resize ? options.height : 0,
                     options.sixteenBit)) // 导出
    {
        if (options.exportLut) // 同时导出 LUT
        {
            QString lutError; // 错误
            const QString lutPath = QFileInfo(path).absolutePath() + QStringLiteral("/") + QFileInfo(path).
                completeBaseName() + QStringLiteral(".cube"); // LUT 路径
            if (xuExportCubeLut(m_params, lutPath, 33, &lutError)) // 导出
                showMessage(QStringLiteral("已导出：") + path + QStringLiteral(" 与 ") + QFileInfo(lutPath).fileName());
                // 提示
            else // 失败
                showMessage(QStringLiteral("图片已导出，但 LUT 失败：") + lutError, true); // 提示
        }
        else // 只导出图片
            showMessage(QStringLiteral("已导出：") + path); // 提示
    }
}

// 保存
void XuMainWindow::saveImageDialog(bool saveAs) // 保存
{
    if (m_engine.source().isNull()) // 没有图
    {
        QMessageBox::information(this, QStringLiteral("保存"), QStringLiteral("请先打开一张图片")); // 提示
        return; // 返回
    }
    QString defaultPath; // 默认路径
    if (!m_currentPath.isEmpty() && !saveAs) // 当前路径
        defaultPath = QFileInfo(m_currentPath).absolutePath() + QStringLiteral("/_xu/") + QFileInfo(m_currentPath).
            completeBaseName() + QStringLiteral("_edit.jpg"); // 生成
    else // 另存
        defaultPath = xuSettingString(XuKeys::ExportDir, QDir::homePath() + QStringLiteral("/Pictures/XuVisionExport"))
            + QStringLiteral("/") + (m_currentPath.isEmpty()
                                         ? QStringLiteral("untitled")
                                         : QFileInfo(m_currentPath).completeBaseName()) + QStringLiteral("_edit.jpg");
    // 生成
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("保存图片"), defaultPath, xuSaveFileFilter());
    // 选择
    if (path.isEmpty()) // 取消
        return; // 返回
    const QString format = QFileInfo(path).suffix().toLower(); // 格式
    if (exportToFile(path, format, m_params.exportQuality, true, 0, 0)) // 保存
        showMessage(QStringLiteral("已保存：") + path); // 提示
}

// 实际导出
bool XuMainWindow::exportToFile(const QString& path, const QString& format, int quality,
                                bool includeWatermark, int resizeW, int resizeH, bool sixteenBit)
{
    if (m_engine.source().isNull()) // 没图
        return false; // 失败
    QApplication::setOverrideCursor(Qt::WaitCursor); // 等待光标
    XuParams params = m_params; // 复制
    if (!includeWatermark) // 不加水印
        params.wmEnabled = false; // 关闭
    if (resizeW > 0 && resizeH > 0) // 缩放
    {
        params.resizeEnabled = true; // 开启
        params.resizeWidth = resizeW; // 宽
        params.resizeHeight = resizeH; // 高
        params.resizeKeepAspect = false; // 精确尺寸
    }
    QImage full; // 全尺寸图
    try // 异常保护
    {
        full = XuEngine::renderPipeline(m_engine.source(), params, false); // 渲染
    }
    catch (...) // 异常
    {
        QApplication::restoreOverrideCursor(); // 恢复光标
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("渲染时发生错误")); // 提示
        return false; // 失败
    }
    QString error; // 错误
    const bool ok = xuSaveImage(full, path, quality, &error, sixteenBit && format.startsWith(QStringLiteral("tif")),
                                m_params.exportKeepMetadata); // 保存
    if (ok && m_params.exportKeepMetadata && (format == QStringLiteral("jpg") || format == QStringLiteral("jpeg")))
    // 需要保留拍摄信息
    {
        QString exifError; // EXIF 错误
        if (!xuEmbedExif(path, m_currentPath, &exifError)) // 复制 EXIF
            showMessage(QStringLiteral("EXIF 写入失败：") + exifError, true); // 提示
    }
    QApplication::restoreOverrideCursor(); // 恢复光标
    if (!ok) // 失败
        QMessageBox::warning(this, QStringLiteral("导出失败"), error); // 提示
    return ok; // 返回
}

// 批处理
void XuMainWindow::showBatchDialog() // 批处理
{
    xuShowBatchDialog(this, m_files, m_params); // 打开对话框
}

// ------------------------------- 主题与设置 ---------------------------------

// 应用主题
void XuMainWindow::applyTheme() // 主题
{
    const XuTheme& theme = xuThemeAt(m_themeIndex); // 取主题
    qApp->setStyleSheet(xuBuildStyleSheet(theme, m_glassOpacity)); // 全局样式
    QPalette palette = qApp->palette(); // 调色板
    palette.setColor(QPalette::WindowText, theme.text); // 窗口文字
    palette.setColor(QPalette::Text, theme.text); // 文本
    palette.setColor(QPalette::ButtonText, theme.text); // 按钮文字
    palette.setColor(QPalette::Base, theme.input); // 输入背景
    palette.setColor(QPalette::Window, Qt::transparent); // 窗口透明
    palette.setColor(QPalette::Highlight, theme.accent); // 高亮
    palette.setColor(QPalette::HighlightedText, Qt::white); // 高亮文字
    palette.setColor(QPalette::ToolTipBase, theme.menu); // 提示底色
    palette.setColor(QPalette::ToolTipText, theme.text); // 提示文字
    palette.setColor(QPalette::Disabled, QPalette::WindowText, theme.subText); // 禁用文字
    palette.setColor(QPalette::Disabled, QPalette::Text, theme.subText); // 禁用文本
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, theme.subText); // 禁用按钮
    qApp->setPalette(palette); // 应用
    // 参数卡片：与任务9的玻璃分组框一致的半透明底色 + 描边
    QColor card = theme.well; // 卡片底色
    card.setAlpha(xuClampInt(theme.well.alpha() * m_glassOpacity / 100, 22, 255)); // 跟随透明度
    for (QFrame* frame : findChildren<QFrame*>()) // 所有框架
        if (frame->objectName() == QStringLiteral("sectionBox")) // 参数卡片
            static_cast<XuSectionBox*>(frame)->setColors(card, theme.panelBorder, theme.titleText); // 套用主题
    // 主窗口
    XuGlass::applyBlur(this, theme.blurTint, m_blurEnabled, theme.dark); // 系统模糊
    XuGlass::applyRoundedCorners(this); // 圆角
    XuGlass::removeSystemBorder(this); // 去边框
    // 已经打开的对话框也立即换色，保持不透明，避免出现半透明残影
    for (QWidget* widget : qApp->topLevelWidgets()) // 所有顶层窗口
    {
        if (!widget || widget == this || !widget->isVisible()) // 跳过自身/未显示
            continue; // 下一个
        if (!qobject_cast<QDialog*>(widget) && !qobject_cast<QMainWindow*>(widget)) // 只处理窗口
            continue; // 下一个
        widget->setAttribute(Qt::WA_TranslucentBackground, false); // 关闭透明背景
        QPalette dialogPalette = widget->palette(); // 调色板
        QColor background = theme.dialog; // 对话框底色
        background.setAlpha(255); // 强制不透明
        dialogPalette.setColor(QPalette::Window, background); // 窗口底色
        widget->setPalette(dialogPalette); // 应用
        widget->update(); // 重绘
    }
    if (m_viewer)
        m_viewer->update(); // 重绘
    if (m_histogram)
        m_histogram->update(); // 重绘
    if (m_curve)
        m_curve->update(); // 重绘
}

// 应用预览与线程等设置
void XuMainWindow::applyPreviewSettings() // 设置
{
    m_themeIndex = xuClampInt(xuSettingInt(XuKeys::Theme, 0), 0, int(xuThemes().size()) - 1); // 主题
    m_blurEnabled = xuSettingBool(XuKeys::BlurEnabled, true); // 模糊
    m_glassOpacity = xuClampInt(xuSettingInt(XuKeys::GlassOpacity, 88), 15, 100); // 透明度
    m_previewEdge = xuClampInt(xuSettingInt(XuKeys::PreviewEdge, 1600), 600, 3600); // 预览
    m_maxUndo = xuClampInt(xuSettingInt(XuKeys::MaxUndo, 80), 10, 300); // 撤销
    const int threads = xuClampInt(xuSettingInt(XuKeys::Threads, xuHardwareThreads()), 1, xuHardwareThreads() * 2);
    // 线程
    QThreadPool::globalInstance()->setMaxThreadCount(threads); // 设置线程池
    ui->statusBackend->setText(QStringLiteral("SIMD · %1 线程").arg(threads)); // 状态栏
    applyTheme(); // 主题
    if (m_histogram)
        m_histogram->setShowClipping(xuSettingBool(XuKeys::ShowClipping, true)); // 剪切
    if (!m_originalPreview.isNull()) // 有图时
        scheduleRender(true); // 重新渲染
}

// ------------------------------- 工具 ---------------------------------------

// 更新信息
void XuMainWindow::updateInfo() // 信息
{
    QString info; // 内容
    if (m_engine.source().isNull()) // 没有图
    {
        info = QStringLiteral("等待载入照片…"); // 空状态
    }
    else // 有图
    {
        const QImage& image = m_engine.source(); // 源图
        info += QStringLiteral("<b>%1</b><br>").arg(QFileInfo(m_currentPath).fileName().isEmpty()
                                                        ? QStringLiteral("剪贴板图像")
                                                        : QFileInfo(m_currentPath).fileName()); // 文件名
        info += QStringLiteral("尺寸：%1 × %2<br>").arg(image.width()).arg(image.height()); // 尺寸
        info += QStringLiteral("胶片：%1　相纸：%2<br>").arg(filmNameOf(m_params.filmStock), paperNameOf(m_params.printStock));
        // 胶片
        if (!m_exif.isEmpty()) // EXIF
            info += QStringLiteral("拍摄：%1<br>").arg(m_exif.summary().toHtmlEscaped()); // 摘要
        if (m_params.faceDetectEnabled) // 人脸
            info += QStringLiteral("人脸：检测到 %1 个<br>").arg(m_faces.size()); // 数量
        info += QStringLiteral("输出：%1<br>").arg(m_params.colorSpace.toHtmlEscaped()); // 色彩空间
    }
    ui->infoLabel->setText(info); // 设置
}

// 更新标题
void XuMainWindow::updateTitle() // 标题
{
    const QString name = m_currentPath.isEmpty() ? QStringLiteral("未命名") : QFileInfo(m_currentPath).fileName(); // 名称
    setWindowTitle(name + QStringLiteral(" — 光影工坊 XuVision Studio")); // 标题
}

// 状态提示
void XuMainWindow::showMessage(const QString& message, bool error) // 提示
{
    ui->statusInfo->setText(message); // 状态栏
    ui->statusInfo->setStyleSheet(error ? QStringLiteral("color:#ff8080;") : QString()); // 错误色
    xuLog(message); // 日志
}

// 人脸检测
void XuMainWindow::detectFaces() // 人脸
{
    if (m_originalPreview.isNull()) // 没有图
    {
        showMessage(QStringLiteral("请先打开照片"), true); // 提示
        return; // 返回
    }
    XuFaceFinder finder; // 检测器
    const XuFaceResult result = finder.detect(m_originalPreview); // 检测
    m_faces = result.faces; // 结果
    if (m_viewer)
        m_viewer->setFaces(m_faces); // 显示
    updateInfo(); // 信息
    showMessage(QStringLiteral("人脸定位：%1 个").arg(m_faces.size())); // 提示
}

// 白平衡吸管
void XuMainWindow::pickWhiteBalance(const QPointF& unit) // 取色
{
    if (m_originalPreview.isNull()) // 没有图
        return; // 返回
    const int x = xuClampInt(int(unit.x() * m_originalPreview.width()), 0, m_originalPreview.width() - 1); // x
    const int y = xuClampInt(int(unit.y() * m_originalPreview.height()), 0, m_originalPreview.height() - 1); // y
    long long r = 0, g = 0, b = 0; // 累加
    int count = 0; // 计数
    for (int dy = -2; dy <= 2; ++dy) // 5×5
    {
        const int yy = xuClampInt(y + dy, 0, m_originalPreview.height() - 1); // y
        const QRgb* line = reinterpret_cast<const QRgb*>(m_originalPreview.constScanLine(yy)); // 行
        for (int dx = -2; dx <= 2; ++dx) // 列
        {
            const int xx = xuClampInt(x + dx, 0, m_originalPreview.width() - 1); // x
            r += qRed(line[xx]);
            g += qGreen(line[xx]);
            b += qBlue(line[xx]);
            ++count; // 累加
        }
    }
    if (count == 0) // 无样本
        return; // 返回
    const double avgR = std::max(1.0, double(r) / count); // 平均红
    const double avgG = std::max(1.0, double(g) / count); // 平均绿
    const double avgB = std::max(1.0, double(b) / count); // 平均蓝
    const double gray = (avgR + avgG + avgB) / 3.0; // 目标灰
    m_params.wbShiftR = xuClamp(100.0 * std::log(gray / avgR), -100.0, 100.0); // 红偏移
    m_params.wbShiftG = xuClamp(100.0 * std::log(gray / avgG), -100.0, 100.0); // 绿偏移
    m_params.wbShiftB = xuClamp(100.0 * std::log(gray / avgB), -100.0, 100.0); // 蓝偏移
    m_params.wbEnabled = true; // 启用
    m_wbPicking = false; // 退出取色
    m_viewer->setCursor(Qt::ArrowCursor); // 恢复光标
    markChanged(); // 刷新
    // 把取样结果同步回手调区域
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    });
    showMessage(QStringLiteral("白平衡已按取样点校正")); // 提示
}

// 自动白平衡
void XuMainWindow::autoWhiteBalance() // 自动白平衡
{
    if (m_originalPreview.isNull()) // 没有图
        return; // 返回
    double gainR = 1.0, gainG = 1.0, gainB = 1.0; // 增益
    XuImageOps::estimateGrayWorld(m_originalPreview, gainR, gainG, gainB); // 估计
    m_params.wbShiftR = xuClamp(100.0 * std::log(gainR), -100.0, 100.0); // 红
    m_params.wbShiftG = xuClamp(100.0 * std::log(gainG), -100.0, 100.0); // 绿
    m_params.wbShiftB = xuClamp(100.0 * std::log(gainB), -100.0, 100.0); // 蓝
    m_params.wbEnabled = true; // 启用
    m_params.temperature = 6500.0; // 中性色温
    m_params.tint = 0.0; // 中性色调
    markChanged(); // 刷新
    // 把自动白平衡结果同步回手调区域
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    });
    showMessage(QStringLiteral("自动白平衡完成")); // 提示
}

// 自动曝光
void XuMainWindow::autoExposure() // 自动曝光
{
    if (m_originalPreview.isNull()) // 没有图
        return; // 返回
    const double ev = XuImageOps::estimateAutoExposureEv(m_originalPreview); // 计算
    m_params.exposure = ev; // 设置
    markChanged(); // 刷新
    // 把自动测光结果同步回手调区域
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    });
    showMessage(QStringLiteral("自动曝光：%1 EV").arg(ev, 0, 'f', 2)); // 提示
}

// 前后对比
void XuMainWindow::toggleCompare() // 对比
{
    m_compare = !m_compare; // 切换
    if (m_viewer) // 有查看器
    {
        m_viewer->setSplitEnabled(m_compare); // 分屏
        m_viewer->setOriginal(m_originalPreview); // 原图
    }
    if (ui->actionCompare->isChecked() != m_compare) // 同步菜单
        ui->actionCompare->setChecked(m_compare); // 设置
    showMessage(m_compare
                    ? QStringLiteral("前后对比已开启：左侧原图 / 右侧效果")
                    : QStringLiteral("前后对比已关闭")); // 提示
}

// 应用预设
void XuMainWindow::applyPresetByName(const QString& name) // 预设
{
    bool found = false; // 是否找到
    const XuParams params = xuPresetByName(name, &found); // 读取
    if (!found) // 没找到
    {
        QMessageBox::information(this, QStringLiteral("预设"), QStringLiteral("找不到该预设")); // 提示
        return; // 返回
    }
    applyParams(params); // 应用
    showMessage(QStringLiteral("已应用预设：") + name); // 提示
}

// 保存预设
void XuMainWindow::saveCurrentPreset() // 保存
{
    bool ok = false; // 输入结果
    const QString name = QInputDialog::getText(this, QStringLiteral("保存预设"),
                                               QStringLiteral("预设名称："), QLineEdit::Normal,
                                               QStringLiteral("我的风格"), &ok); // 输入
    if (!ok || name.trimmed().isEmpty()) // 取消
        return; // 返回
    QString error; // 错误
    if (!xuSavePreset(name.trimmed(), m_params, &error)) // 保存
    {
        QMessageBox::warning(this, QStringLiteral("保存预设"), error); // 失败
        return; // 返回
    }
    QTimer::singleShot(0, this, [this]()
    {
        buildPanels();
    }); // 下一轮事件循环刷新列表
    showMessage(QStringLiteral("预设已保存：") + name); // 提示
}

// 复制设置
void XuMainWindow::copySettings() // 复制
{
    m_clipboardParams = m_params; // 保存
    m_hasClipboard = true; // 有效
    showMessage(QStringLiteral("已复制当前调整设置")); // 提示
}

// 粘贴设置
void XuMainWindow::pasteSettings() // 粘贴
{
    if (!m_hasClipboard) // 没有
    {
        showMessage(QStringLiteral("设置剪贴板为空"), true); // 提示
        return; // 返回
    }
    XuParams params = m_clipboardParams; // 读取
    // 保留当前几何
    params.quarterTurns = m_params.quarterTurns; // 旋转
    params.straighten = m_params.straighten; // 校正
    params.flipH = m_params.flipH; // 翻转
    params.flipV = m_params.flipV; // 翻转
    params.cropEnabled = m_params.cropEnabled; // 裁剪
    params.cropX = m_params.cropX;
    params.cropY = m_params.cropY; // 裁剪
    params.cropW = m_params.cropW;
    params.cropH = m_params.cropH; // 裁剪
    params.resizeEnabled = m_params.resizeEnabled; // 缩放
    params.resizeWidth = m_params.resizeWidth; // 宽
    params.resizeHeight = m_params.resizeHeight; // 高
    applyParams(params); // 应用
    showMessage(QStringLiteral("已粘贴调整设置")); // 提示
}

// ------------------------------- 事件 ---------------------------------------

// 事件过滤：标题栏拖动
bool XuMainWindow::eventFilter(QObject* watched, QEvent* event) // 过滤
{
    static QPoint dragOffset; // 拖动偏移
    static bool dragging = false; // 拖动中
    // 顶层窗口：主窗口保留玻璃效果，对话框/消息框保持不透明，避免半透明残影
    if (event->type() == QEvent::Polish || event->type() == QEvent::Show) // 窗口生命周期
    {
        QWidget* widget = qobject_cast<QWidget*>(watched); // 转控件
        if (widget && widget != this && widget->isWindow() // 是独立窗口
            && (qobject_cast<QDialog*>(widget) || qobject_cast<QMainWindow*>(widget))) // 只处理对话框/其它主窗口
        {
            widget->setAttribute(Qt::WA_TranslucentBackground, false); // 关闭透明背景
            widget->setAttribute(Qt::WA_NoSystemBackground, false); // 允许擦除背景
            const XuTheme& theme = xuThemeAt(m_themeIndex); // 当前主题
            QPalette dialogPalette = widget->palette(); // 调色板
            QColor background = theme.dialog; // 对话框底色
            background.setAlpha(255); // 强制不透明
            dialogPalette.setColor(QPalette::Window, background); // 窗口底色
            widget->setPalette(dialogPalette); // 应用
            widget->update(); // 重绘
        }
    }
    if (event->type() == QEvent::MouseButtonRelease && property("xuDraftFrame").toBool()) // 拖动结束
    {
        setProperty("xuDraftFrame", false); // 清除草稿标记
        QTimer::singleShot(0, this, [this]()
        {
            scheduleRender(true);
        }); // 补一次全质量渲染
    }
    if (watched == ui->titleBar) // 标题栏
    {
        if (event->type() == QEvent::MouseButtonPress) // 按下
        {
            QMouseEvent* mouse = static_cast<QMouseEvent*>(event); // 鼠标
            if (mouse->button() == Qt::LeftButton) // 左键
            {
                if (isMaximized()) // 最大化时
                {
                    const double ratio = mouse->position().x() / std::max(1, width()); // 比例
                    showNormal(); // 还原
                    const int newX = int(mouse->globalPosition().x() - width() * ratio); // 新 x
                    move(newX, int(mouse->globalPosition().y() - 20)); // 移动
                }
                dragOffset = mouse->globalPosition().toPoint() - frameGeometry().topLeft(); // 偏移
                dragging = true; // 标记
            }
        }
        else if (event->type() == QEvent::MouseMove) // 移动
        {
            if (dragging) // 拖动中
            {
                QMouseEvent* mouse = static_cast<QMouseEvent*>(event); // 鼠标
                move(mouse->globalPosition().toPoint() - dragOffset); // 移动窗口
            }
        }
        else if (event->type() == QEvent::MouseButtonRelease) // 松开
        {
            dragging = false; // 结束
        }
        else if (event->type() == QEvent::MouseButtonDblClick) // 双击
        {
            if (isMaximized())
                showNormal();
            else
                showMaximized(); // 切换
        }
    }
    return QMainWindow::eventFilter(watched, event); // 基类
}

// 无边框缩放
bool XuMainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result)
{
#ifdef Q_OS_WIN                             // Windows
    if (eventType == "windows_generic_MSG") // Windows 消息
    {
        MSG* msg = static_cast<MSG*>(message); // 消息
        if (msg->message == WM_NCHITTEST && !isMaximized()) // 命中测试
        {
            RECT rc; // 原生窗口矩形（物理像素）
            GetWindowRect(msg->hwnd, &rc); // 取真实窗口范围
            const double dpr = devicePixelRatioF() > 0.0 ? devicePixelRatioF() : 1.0; // 屏幕缩放
            const int border = std::max(6, int(std::lround(8.0 * dpr))); // 边框宽度（物理像素）
            const int x = GET_X_LPARAM(msg->lParam); // 全局 x
            const int y = GET_Y_LPARAM(msg->lParam); // 全局 y
            const bool left = x >= rc.left && x < rc.left + border; // 左
            const bool right = x < rc.right && x >= rc.right - border; // 右
            const bool top = y >= rc.top && y < rc.top + border; // 上
            const bool bottom = y < rc.bottom && y >= rc.bottom - border; // 下
            if (top && left)
            {
                *result = HTTOPLEFT;
                return true;
            } // 左上
            if (top && right)
            {
                *result = HTTOPRIGHT;
                return true;
            } // 右上
            if (bottom && left)
            {
                *result = HTBOTTOMLEFT;
                return true;
            } // 左下
            if (bottom && right)
            {
                *result = HTBOTTOMRIGHT;
                return true;
            } // 右下
            if (left)
            {
                *result = HTLEFT;
                return true;
            } // 左
            if (right)
            {
                *result = HTRIGHT;
                return true;
            } // 右
            if (top)
            {
                *result = HTTOP;
                return true;
            } // 上
            if (bottom)
            {
                *result = HTBOTTOM;
                return true;
            } // 下
        }
    }
#endif                                                           // 结束
    return QMainWindow::nativeEvent(eventType, message, result); // 基类
}

// 关闭
void XuMainWindow::closeEvent(QCloseEvent* event) // 关闭
{
    if (m_renderWatcher.isRunning()) // 正在渲染
        m_renderWatcher.waitForFinished(); // 等它结束
    xuSettings().setValue(QLatin1String(XuKeys::WindowGeometry), saveGeometry()); // 保存几何
    xuSettings().sync(); // 立即写入
    event->accept(); // 接受
}

// 拖入
void XuMainWindow::dragEnterEvent(QDragEnterEvent* event) // 拖入
{
    if (event->mimeData()->hasUrls()) // 有 URL
    {
        for (const QUrl& url : event->mimeData()->urls()) // 遍历
        {
            if (url.isLocalFile() && (isSupportedImage(url.toLocalFile()) || QFileInfo(url.toLocalFile()).isDir()))
            // 支持
            {
                event->acceptProposedAction(); // 接受
                return; // 返回
            }
        }
    }
    event->ignore(); // 忽略
}

// 放下
void XuMainWindow::dropEvent(QDropEvent* event) // 放下
{
    QStringList files; // 文件
    for (const QUrl& url : event->mimeData()->urls()) // 遍历
    {
        if (!url.isLocalFile()) // 非本地
            continue; // 跳过
        const QString path = url.toLocalFile(); // 路径
        if (QFileInfo(path).isDir()) // 文件夹
        {
            const QDir dir(path); // 目录
            const QStringList filters = {
                QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"),
                QStringLiteral("*.bmp"), QStringLiteral("*.tif"), QStringLiteral("*.tiff"),
                QStringLiteral("*.dng"), QStringLiteral("*.arw"), QStringLiteral("*.nef"),
                QStringLiteral("*.cr2"), QStringLiteral("*.raf"), QStringLiteral("*.orf")
            }; // 过滤
            for (const QFileInfo& info : dir.entryInfoList(filters, QDir::Files, QDir::Name)) // 遍历
                files << info.absoluteFilePath(); // 加入
        }
        else if (isSupportedImage(path)) // 图片
            files << path; // 加入
    }
    if (files.isEmpty()) // 没有
    {
        event->ignore(); // 忽略
        return; // 返回
    }
    appendFiles(files); // 追加
    openPath(files.first()); // 打开第一张
    event->acceptProposedAction(); // 接受
}

// 状态变化
void XuMainWindow::changeEvent(QEvent* event) // 状态
{
    QMainWindow::changeEvent(event); // 基类
    if (event->type() == QEvent::WindowStateChange) // 窗口状态
    {
        ui->btnMax->setText(isMaximized() ? QStringLiteral("❐") : QStringLiteral("□")); // 按钮图标
    }
}

// ===================== 实现原文：src/main.cpp =====================
// -----------------------------------------------------------------------------
// main.cpp —— 程序入口
// 作者：徐某
// 说明：初始化应用元信息、静态插件、字体与日志；支持：
//       --screenshot <png> [图片]   生成界面截图（用于文档）
//       --self-test <图片> <输出>   无界面自检渲染（用于自动化验证）
// -----------------------------------------------------------------------------

#include <QApplication>    // 应用
#include <QDir>            // 目录
#include <QElapsedTimer>   // 计时
#include <QEventLoop>      // 事件循环
#include <QFileInfo>       // 文件信息
#include <QFont>           // 字体
#include <QIcon>           // 图标
#include <QLinearGradient> // 渐变
#include <QPainter>        // 绘制
#include <QPainterPath>    // 路径
#include <QPixmap>         // 位图
#include <QScreen>         // 屏幕
#include <QSettings>       // 设置
#include <QSet>            // 集合
#include <QTimer>          // 定时器
#include <algorithm>       // 最小值
#include <cstdio>          // 标准输出
#include <cstdlib>         // abort
#include <exception>       // 异常

#ifdef QT_STATIC_APP                       // 静态构建
#include <QtPlugin>                        // 插件
Q_IMPORT_PLUGIN (QWindowsIntegrationPlugin) // Windows 平台插件
Q_IMPORT_PLUGIN (QModernWindowsStylePlugin) // 现代 Windows 风格
Q_IMPORT_PLUGIN (QJpegPlugin) // JPEG
Q_IMPORT_PLUGIN (QGifPlugin) // GIF
Q_IMPORT_PLUGIN (QICOPlugin) // ICO
#endif                                     // 结束

// 全局异常兜底：任何未捕获异常都写日志而不是直接崩溃
static void xuTerminateHandler() // 终止处理
{
    try // 尝试取异常
    {
        const std::exception_ptr current = std::current_exception(); // 当前异常
        if (current) // 有异常
        {
            try
            {
                std::rethrow_exception(current);
            } // 重新抛出
            catch (const std::exception& e) // 标准异常
            {
                xuLog(QStringLiteral("未捕获异常：") + QString::fromUtf8(e.what())); // 记录
            }
            catch (...) // 其它
            {
                xuLog(QStringLiteral("未捕获未知异常")); // 记录
            }
        }
    }
    catch (...) // 忽略
    {
    }
    std::abort(); // 终止（Qt 无法安全继续）
}

// -----------------------------------------------------------------------------
// 启动动画：仿 Photoshop 的启动画面，3 秒内解释从“快”到“导”的处理流程
// -----------------------------------------------------------------------------
namespace
{
    class XuSplashScreen : public QWidget
    {
    public:
        explicit XuSplashScreen(QWidget* parent = nullptr) : QWidget(parent)
        {
            setWindowFlags(Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint); // 无边框启动窗
            setAttribute(Qt::WA_TranslucentBackground, true); // 圆角透明
            setAttribute(Qt::WA_ShowWithoutActivating, true); // 不抢焦点
            setFixedSize(900, 560); // 固定尺寸
            m_background.load(QStringLiteral(":/images/splash.jpg")); // 背景图（资源内嵌）
            if (!m_background.isNull()) // 生成一次性缩放缓存
                m_scaled = m_background.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            if (QScreen* screen = QGuiApplication::primaryScreen()) // 居中
                move(screen->availableGeometry().center() - rect().center());
        }

        // 更新进度：0..100
        void setProgress(int percent)
        {
            m_progress = xuClampInt(percent, 0, 100);
            m_stage = std::min(9, m_progress * 10 / 100);
            update();
        }

    protected:
        void paintEvent(QPaintEvent* event) override
        {
            Q_UNUSED(event)
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            QPainterPath clip; // 圆角裁剪
            clip.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 16, 16);
            painter.setClipPath(clip);
            if (!m_scaled.isNull()) // 画背景
            {
                const double ox = -(m_scaled.width() - width()) / 2.0;
                const double oy = -(m_scaled.height() - height()) / 2.0;
                painter.drawPixmap(QPointF(ox, oy), m_scaled);
            }
            else
                painter.fillRect(rect(), QColor(20, 30, 44));
            // 压暗背景，保证白字可读
            QLinearGradient gradient(0, 0, 0, height());
            gradient.setColorAt(0.0, QColor(4, 10, 18, 80));
            gradient.setColorAt(0.45, QColor(4, 10, 18, 135));
            gradient.setColorAt(1.0, QColor(4, 10, 18, 225));
            painter.fillRect(rect(), gradient);
            // 标题
            QFont titleFont(QStringLiteral("Microsoft YaHei UI"));
            titleFont.setPixelSize(30);
            titleFont.setBold(true);
            painter.setFont(titleFont);
            painter.setPen(QColor(255, 255, 255, 246));
            painter.drawText(QRectF(48, 40, width() - 96, 44), Qt::AlignLeft | Qt::AlignVCenter,
                             QStringLiteral("光影工坊"));
            QFont subFont(QStringLiteral("Microsoft YaHei UI"));
            subFont.setPixelSize(13);
            painter.setFont(subFont);
            painter.setPen(QColor(220, 232, 246, 205));
            painter.drawText(QRectF(50, 84, width() - 100, 22), Qt::AlignLeft,
                             QStringLiteral("XuVision Studio · 胶片与数字暗房"));
            // 处理流程标题
            painter.setPen(QColor(210, 225, 242, 175));
            painter.drawText(QRectF(50, height() - 150, width() - 100, 22), Qt::AlignLeft,
                             QStringLiteral("处理流程　快 → 胶 → 明 → 色 → 细 → 效 → 形 → 视 → 预 → 导"));
            // 当前阶段说明
            static const char* stageTexts[10] = {
                "快 · 曝光、对比、高光、阴影、色彩与细节的一键快速调整",
                "胶 · 胶片与相纸模拟，叠加颗粒、光晕、眩光与柔光镜",
                "明 · 亮度对比、黑白场、伽马与曲线，重塑明暗层次",
                "色 · 白平衡、HSL 八色区、三色调平衡与分离色调",
                "细 · 清晰度、纹理、锐化与边缘保留降噪",
                "效 · 模糊、像素化、色调分离、边缘、伪彩色等特效",
                "形 · 旋转、校正、翻转、裁剪与输出尺寸",
                "视 · 灰度、二值化、Sobel、函数变换与人脸定位",
                "预 · 风格预设的保存、应用与设置剪贴板",
                "导 · 导入、最近文件、批量处理与成片导出"
            };
            QFont stageFont(QStringLiteral("Microsoft YaHei UI"));
            stageFont.setPixelSize(15);
            stageFont.setBold(true);
            painter.setFont(stageFont);
            painter.setPen(QColor(150, 198, 255, 245));
            painter.drawText(QRectF(50, height() - 122, width() - 100, 26), Qt::AlignLeft | Qt::AlignVCenter,
                             QString::fromUtf8(stageTexts[m_stage]));
            // 进度条
            const QRectF track(50, height() - 66, width() - 100, 6);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(255, 255, 255, 58));
            painter.drawRoundedRect(track, 3, 3);
            QRectF fill = track;
            fill.setWidth(track.width() * m_progress / 100.0);
            painter.setBrush(QColor(122, 176, 244, 235));
            painter.drawRoundedRect(fill, 3, 3);
            // 百分比与署名
            painter.setPen(QColor(215, 228, 244, 185));
            QFont smallFont(QStringLiteral("Microsoft YaHei UI"));
            smallFont.setPixelSize(11);
            painter.setFont(smallFont);
            painter.drawText(QRectF(50, height() - 52, width() - 100, 18), Qt::AlignRight,
                             QStringLiteral("正在载入图像处理引擎… %1%").arg(m_progress));
            painter.drawText(QRectF(50, height() - 52, width() - 100, 18), Qt::AlignLeft,
                             QStringLiteral("徐某 · 静态单文件构建"));
            // 外描边
            painter.setClipping(false);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor(255, 255, 255, 42), 1));
            painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 16, 16);
        }

    private:
        QPixmap m_background; // 原始背景
        QPixmap m_scaled; // 缩放缓存
        int m_progress = 0; // 0..100
        int m_stage = 0; // 0..9
    };
}

// 程序入口
int main(int argc, char* argv[]) // 入口
{
    std::set_terminate(xuTerminateHandler); // 安装兜底
    QApplication app(argc, argv); // 创建应用
    QApplication::setOrganizationName(QStringLiteral("XuMou Studio")); // 组织
    QApplication::setOrganizationDomain(QStringLiteral("xumou.studio")); // 域名
    QApplication::setApplicationName(QStringLiteral("XuVisionStudio")); // 应用名
    QApplication::setApplicationVersion(QStringLiteral("1.0.0")); // 版本
    QApplication::setApplicationDisplayName(QStringLiteral("光影工坊")); // 显示名
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico"))); // 图标
    QApplication::setStyle(QStringLiteral("Fusion")); // 统一风格
    QFont font(QStringLiteral("Microsoft YaHei UI")); // 字体
    font.setPointSizeF(9.5); // 字号
    QApplication::setFont(font); // 应用
    xuLog(QStringLiteral("光影工坊启动，版本 1.0.0")); // 日志
    // 命令行参数
    const QStringList arguments = QApplication::arguments(); // 参数
    xuLog(QStringLiteral("命令行参数：") + arguments.join(QStringLiteral(" | "))); // 记录参数
    // 自检模式：不开窗口，直接渲染
    const int selfTest = arguments.indexOf(QStringLiteral("--self-test")); // 查找
    if (selfTest >= 0 && selfTest + 2 < arguments.size()) // 有足够参数
    {
        const QString input = arguments[selfTest + 1]; // 输入
        const QString output = arguments[selfTest + 2]; // 输出
        QString error; // 错误
        const QImage image = xuLoadImage(input, &error); // 读取
        if (image.isNull()) // 失败
        {
            std::printf("LOAD_FAILED: %s\n", error.toUtf8().constData()); // 输出
            return 2; // 失败码
        }
        XuEngine engine; // 引擎
        engine.setSource(image); // 源图
        XuParams params; // 参数
        params.filmStock = QStringLiteral("kodak_portra_400"); // 胶片
        params.printStock = QStringLiteral("kodak_portra_endura"); // 相纸
        params.filmStrength = 0.8; // 强度
        params.grainEnabled = true; // 颗粒
        params.halationEnabled = true; // 光晕
        params.sharpenAmount = 40.0; // 锐化
        const XuRenderResult result = engine.render(params, false, 0); // 渲染
        if (result.image.isNull()) // 失败
        {
            std::printf("RENDER_FAILED: %s\n", result.note.toUtf8().constData()); // 输出
            return 3; // 失败码
        }
        QString saveError; // 保存错误
        const bool sixteen = arguments.contains(QStringLiteral("--16bit")) && output.endsWith(QStringLiteral(".tif"));
        // 16 位
        if (!xuSaveImage(result.image, output, 95, &saveError, sixteen, true)) // 保存
        {
            std::printf("SAVE_FAILED: %s\n", saveError.toUtf8().constData()); // 输出
            return 4; // 失败码
        }
        if (output.endsWith(QStringLiteral(".jpg")) || output.endsWith(QStringLiteral(".jpeg"))) // JPEG 保留 EXIF
            xuEmbedExif(output, input, nullptr); // 复制拍摄信息
        std::printf("SELF_TEST_OK %dx%d %.1fms -> %s\n", result.image.width(),
                    result.image.height(), result.elapsedMs, output.toUtf8().constData()); // 成功
        return 0; // 成功
    }
    // 截图模式
    const int shotIndex = arguments.indexOf(QStringLiteral("--screenshot")); // 查找
    // LUT 导出测试
    const int lutTest = arguments.indexOf(QStringLiteral("--lut-test")); // 查找
    if (lutTest >= 0 && lutTest + 1 < arguments.size()) // 有输出
    {
        XuParams params; // 参数
        params.filmStock = QStringLiteral("kodak_portra_400"); // 胶片
        params.printStock = QStringLiteral("kodak_portra_endura"); // 相纸
        QString error; // 错误
        if (!xuExportCubeLut(params, arguments[lutTest + 1], 33, &error)) // 导出
        {
            std::printf("LUT_FAILED: %s\n", error.toUtf8().constData()); // 输出
            return 5; // 失败
        }
        std::printf("LUT_OK -> %s\n", arguments[lutTest + 1].toUtf8().constData()); // 成功
        return 0; // 结束
    }
    // 关于对话框截图模式（用于文档）
    const int aboutShot = arguments.indexOf(QStringLiteral("--about-shot")); // 查找
    if (aboutShot >= 0 && aboutShot + 1 < arguments.size()) // 有输出
    {
        XuMainWindow window; // 创建主窗口
        window.show(); // 显示主窗口
        const QString output = arguments[aboutShot + 1]; // 输出路径
        QTimer::singleShot(1200, &app, [output]()
        {
            // 等对话框显示
            QWidget* modal = QApplication::activeModalWidget(); // 当前模态窗口
            if (modal) // 找到
                modal->grab().save(output); // 保存
            QApplication::quit(); // 退出
        });
        xuShowAboutDialog(&window); // 打开关于
        return 0; // 结束
    }
    // 打开命令行传入的第一个图片（先记录，稍后打开）
    QString startupFile; // 命令行图片
    if (arguments.size() > 1) // 有参数
    {
        QSet<QString> optionValues; // 所有选项的取值
        for (int i = 1; i + 1 < arguments.size(); ++i) // 扫描选项
            if (arguments[i].startsWith(QStringLiteral("--"))) // 是选项
                optionValues.insert(arguments[i + 1]); // 记录它的值
        for (int i = 1; i < arguments.size(); ++i) // 遍历
        {
            const QString arg = arguments[i]; // 参数
            if (arg.startsWith(QStringLiteral("--"))) // 选项本身
                continue; // 跳过
            if (optionValues.contains(arg)) // 选项的取值
                continue; // 跳过
            if (QFileInfo::exists(arg) && QFileInfo(arg).isFile()) // 文件存在
            {
                startupFile = arg; // 记录
                break; // 只开第一个
            }
        }
    }
    if (shotIndex >= 0 && shotIndex + 1 < arguments.size()) // 截图模式
    {
        XuMainWindow window; // 创建主窗口
        window.show(); // 显示
        const QString output = arguments[shotIndex + 1]; // 输出路径
        window.setGeometry(0, 0, 1500, 920); // 文档截图统一使用大尺寸
        // 截图前应用预设和页签，方便生成文档插图
        const int presetIndex = arguments.indexOf(QStringLiteral("--preset")); // 预设参数
        if (presetIndex >= 0 && presetIndex + 1 < arguments.size()) // 有预设
            window.applyPresetExternal(arguments[presetIndex + 1]); // 应用
        const int tabIndex = arguments.indexOf(QStringLiteral("--tab")); // 页签参数
        if (tabIndex >= 0 && tabIndex + 1 < arguments.size()) // 有页签
            window.selectToolTab(arguments[tabIndex + 1].toInt()); // 切换
        QTimer::singleShot(2500, &app, [&window, output]()
        {
            // 等界面稳定
            const QPixmap shot = window.grab(); // 抓取窗口
            shot.save(output); // 保存
            xuLog(QStringLiteral("截图已保存：") + output); // 日志
            QApplication::quit(); // 退出
        });
        return app.exec(); // 进入事件循环
    }
    // 正常启动：先显示启动画面，主窗口构造完成后再补足到约 3 秒的动画
    {
        XuSplashScreen splash; // 启动画面
        splash.show();
        splash.raise();
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents); // 先画出第一帧
        QElapsedTimer elapsed; // 计时
        elapsed.start();
        XuMainWindow window; // 在主窗口构造期间保持启动画面可见
        if (!startupFile.isEmpty()) // 延后打开命令行图片
            QTimer::singleShot(120, &app, [&window, startupFile]()
            {
                window.openExternal(startupFile);
            });
        // 总时长至少 3 秒；若主窗口构造较慢，则构造完成后再动画 1 秒收尾
        const qint64 totalMs = std::max<qint64>(3000, elapsed.elapsed() + 1000);
        QTimer timer; // 进度节拍
        QObject::connect(&timer, &QTimer::timeout, &app, [&]()
        {
            const double p = std::min(1.0, double(elapsed.elapsed()) / double(totalMs));
            splash.setProgress(int(p * 100.0 + 0.5));
            if (p >= 1.0) // 动画结束
            {
                timer.stop();
                splash.hide(); // 先隐藏启动画面，避免盖住主窗口
                window.show();
                window.raise();
                window.activateWindow();
            }
        });
        timer.start(50); // 50ms 一拍，动画更顺滑
        return app.exec(); // 进入事件循环
    }
}