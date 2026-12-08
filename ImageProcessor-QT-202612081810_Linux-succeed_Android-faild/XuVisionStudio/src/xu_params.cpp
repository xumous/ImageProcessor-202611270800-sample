// -----------------------------------------------------------------------------
// xu_params.cpp —— 参数模型的序列化、曲线数学与默认值
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_params.h"                                                          // 引入自身头文件

#include <QJsonArray>                                                           // JSON 数组
#include <QJsonDocument>                                                        // JSON 文档
#include <QJsonValue>                                                           // JSON 值
#include <QByteArray>                                                           // 字节数组
#include <algorithm>                                                            // 排序等算法
#include <cmath>                                                                // 数学函数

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
        if (v.isDouble()) target = v.toDouble(); // 类型正确才覆盖
    };
    auto readInt = [&](const char* key, int& target)
    {
        // 读整数
        const QJsonValue v = o.value(QLatin1String(key)); // 取值
        if (v.isDouble()) target = v.toInt(); // 覆盖
    };
    auto readBool = [&](const char* key, bool& target)
    {
        // 读布尔
        const QJsonValue v = o.value(QLatin1String(key)); // 取值
        if (v.isBool()) target = v.toBool(); // 覆盖
    };
    auto readString = [&](const char* key, QString& target)
    {
        // 读字符串
        const QJsonValue v = o.value(QLatin1String(key)); // 取值
        if (v.isString()) target = v.toString(); // 覆盖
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
        if (!v.isArray()) return; // 非数组跳过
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
        if (v.isString()) duotoneShadow = xuColorFromString(v.toString(), duotoneShadow);
        const QJsonValue v2 = o.value(QStringLiteral("duotoneHighlight")); // 读取亮部颜色
        if (v2.isString()) duotoneHighlight = xuColorFromString(v2.toString(), duotoneHighlight);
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
        if (v.isString()) wmColor = xuColorFromString(v.toString(), wmColor);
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