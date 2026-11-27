// -----------------------------------------------------------------------------
// XuParams.cpp —— 参数默认值、曲线数学与 JSON 序列化
// 作者：徐某
// 徐某在稿纸边缘写：曲线不是装饰，它是把“亮部不要太亮、暗部不要太黑”
// 翻译成数学的方式；所以这里的插值必须单调，不能让曲线自己长出假细节。
// -----------------------------------------------------------------------------
#include "XuParams.h"                                                          // 自身声明

#include <algorithm>                                                           // 排序
#include <cmath>                                                               // fabs/pow
#include <cstdio>                                                              // sscanf/snprintf
#include <cstring>                                                             // memcmp

namespace xu
{
    // 进入命名空间

    // 曲线复位为线性。
    void CurveSet::reset() // 复位
    {
        rgb = {{0.0, 0.0}, {1.0, 1.0}}; // 主曲线
        red = {{0.0, 0.0}, {1.0, 1.0}}; // 红
        green = {{0.0, 0.0}, {1.0, 1.0}}; // 绿
        blue = {{0.0, 0.0}, {1.0, 1.0}}; // 蓝
    }

    // 曲线规范化：至少两点、x 升序、去重、范围钳制。
    void normalizeCurve(std::vector<CurvePoint>& points) // 规范化
    {
        if (points.size() < 2) // 点数不足
        {
            points = {{0.0, 0.0}, {1.0, 1.0}}; // 退回线性
            return; // 结束
        }
        for (CurvePoint& p : points) // 钳制
        {
            p.x = clampd(p.x, 0.0, 1.0); // x
            p.y = clampd(p.y, 0.0, 1.0); // y
        }
        std::sort(points.begin(), points.end(), [](const CurvePoint& a, const CurvePoint& b) // 排序
        {
            return a.x < b.x; // 按 x 升序
        });
        std::vector<CurvePoint> filtered; // 过滤结果
        for (const CurvePoint& p : points) // 遍历
        {
            if (filtered.empty() || std::fabs(p.x - filtered.back().x) > 1e-4) // 去重
                filtered.push_back(p); // 保留
        }
        if (filtered.size() < 2) // 仍不足
            filtered = {{0.0, 0.0}, {1.0, 1.0}}; // 线性
        points.swap(filtered); // 写回
    }

    // 单调三次 Hermite（Fritsch-Carlson）：切线在某段斜率为 0 时归零，防止过冲。
    static double monotoneCurve(const std::vector<CurvePoint>& pts, double x) // 求值
    {
        const int n = int(pts.size()); // 点数
        if (n == 0) return x; // 空曲线恒等
        if (n == 1) return pts[0].y; // 单点
        if (x <= pts[0].x) return pts[0].y; // 左外
        if (x >= pts[n - 1].x) return pts[n - 1].y; // 右外
        int i = 0; // 区间
        while (i < n - 2 && x > pts[i + 1].x) ++i; // 找区间
        const double x0 = pts[i].x, x1 = pts[i + 1].x; // 端点 x
        const double y0 = pts[i].y, y1 = pts[i + 1].y; // 端点 y
        const double h = std::max(1e-6, x1 - x0); // 宽度
        const double t = (x - x0) / h; // 归一化
        const double d0 = (i > 0) ? (y0 - pts[i - 1].y) / std::max(1e-6, x0 - pts[i - 1].x) : (y1 - y0) / h; // 左切线
        const double d1 = (i + 2 < n) ? (pts[i + 2].y - y1) / std::max(1e-6, pts[i + 2].x - x1) : (y1 - y0) / h; // 右切线
        const double slope = (y1 - y0) / h; // 平均斜率
        const double m0 = (d0 * slope <= 0.0) ? 0.0 : d0; // 限制左切线
        const double m1 = (d1 * slope <= 0.0) ? 0.0 : d1; // 限制右切线
        const double t2 = t * t, t3 = t2 * t; // 幂
        const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0; // 基函数
        const double h10 = t3 - 2.0 * t2 + t; // 基函数
        const double h01 = -2.0 * t3 + 3.0 * t2; // 基函数
        const double h11 = t3 - t2; // 基函数
        return clampd(h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1, 0.0, 1.0); // 求值并钳制
    }

    // 单点采样。
    double sampleCurve(const std::vector<CurvePoint>& points, double x) // 采样
    {
        std::vector<CurvePoint> copy = points; // 复制
        normalizeCurve(copy); // 规范化
        return monotoneCurve(copy, clampd(x, 0.0, 1.0)); // 求值
    }

    // 生成 256 项 LUT。
    void buildCurveLut(const std::vector<CurvePoint>& points, int lut[256]) // LUT
    {
        std::vector<CurvePoint> copy = points; // 复制
        normalizeCurve(copy); // 规范化
        for (int i = 0; i < 256; ++i) // 逐级
        {
            const double y = monotoneCurve(copy, i / 255.0); // 求值
            lut[i] = unitToByte(y); // 写表
        }
    }

    // 恢复默认：直接重新赋值一个默认对象。
    void Params::reset() // 重置
    {
        *this = Params(); // 覆盖
    }

    // 内部：颜色转 #AARRGGBB。
    static std::string colorToText(uint32_t color) // 颜色转文本
    {
        char buf[16]; // 缓冲
        std::snprintf(buf, sizeof(buf), "#%08X", color); // 格式化
        return std::string(buf); // 返回
    }

    // 内部：文本转颜色，失败给默认。
    static uint32_t colorFromText(const std::string& text, uint32_t fallback) // 文本转颜色
    {
        unsigned int value = 0; // 结果
        const char* s = text.c_str(); // 指针
        if (s[0] == '#') ++s; // 跳过 #
        if (std::sscanf(s, "%8x", &value) == 1) // 解析
            return uint32_t(value); // 返回
        return fallback; // 默认
    }

    // 内部：曲线转 JSON 数组。
    static Json curveToJson(const std::vector<CurvePoint>& points) // 曲线转 JSON
    {
        Json array = Json::array(); // 数组
        for (const CurvePoint& p : points) // 遍历
        {
            Json item = Json::object(); // 点对象
            item.set("x", Json(p.x)); // x
            item.set("y", Json(p.y)); // y
            array.push(item); // 加入
        }
        return array; // 返回
    }

    // 内部：JSON 数组转曲线。
    static std::vector<CurvePoint> curveFromJson(const Json& value) // JSON 转曲线
    {
        std::vector<CurvePoint> result; // 结果
        if (!value.isArray()) // 非数组
            return {{0.0, 0.0}, {1.0, 1.0}}; // 线性
        for (const Json& item : value.m_array) // 遍历
        {
            if (!item.isObject()) // 非对象
                continue; // 跳过
            CurvePoint p; // 点
            p.x = item.getNumber("x", 0.0); // x
            p.y = item.getNumber("y", 0.0); // y
            result.push_back(p); // 加入
        }
        if (result.size() < 2) // 点数不足
            return {{0.0, 0.0}, {1.0, 1.0}}; // 线性
        return result; // 返回
    }

    // 序列化：键名保持英文，跨版本可读。
    Json Params::toJson() const // 序列化
    {
        Json o = Json::object(); // 对象
        // 几何
        o.set("quarterTurns", Json(quarterTurns)); // 旋转
        o.set("straighten", Json(straighten)); // 校正
        o.set("flipH", Json(flipH)); // 水平翻转
        o.set("flipV", Json(flipV)); // 垂直翻转
        o.set("cropEnabled", Json(cropEnabled)); // 裁剪
        o.set("cropX", Json(cropX)); // 左
        o.set("cropY", Json(cropY)); // 上
        o.set("cropW", Json(cropW)); // 宽
        o.set("cropH", Json(cropH)); // 高
        o.set("resizeEnabled", Json(resizeEnabled)); // 缩放
        o.set("resizeWidth", Json(resizeWidth)); // 宽
        o.set("resizeHeight", Json(resizeHeight)); // 高
        o.set("resizeKeepAspect", Json(resizeKeepAspect)); // 比例
        o.set("colorSpace", Json(colorSpace)); // 色彩空间
        // 白平衡
        o.set("temperature", Json(temperature)); // 色温
        o.set("tint", Json(tint)); // 色调
        o.set("wbEnabled", Json(wbEnabled)); // 开关
        o.set("wbShiftR", Json(wbShiftR)); // 红
        o.set("wbShiftG", Json(wbShiftG)); // 绿
        o.set("wbShiftB", Json(wbShiftB)); // 蓝
        // 明暗
        o.set("exposure", Json(exposure)); // 曝光
        o.set("contrast", Json(contrast)); // 对比
        o.set("highlights", Json(highlights)); // 高光
        o.set("shadows", Json(shadows)); // 阴影
        o.set("whites", Json(whites)); // 白
        o.set("blacks", Json(blacks)); // 黑
        o.set("brightness", Json(brightness)); // 亮度
        o.set("gamma", Json(gamma)); // 伽马
        o.set("blackPoint", Json(blackPoint)); // 黑场
        o.set("whitePoint", Json(whitePoint)); // 白场
        Json curveObject = Json::object(); // 曲线对象
        curveObject.set("enabled", Json(curve.enabled)); // 开关
        curveObject.set("rgb", curveToJson(curve.rgb)); // 主
        curveObject.set("red", curveToJson(curve.red)); // 红
        curveObject.set("green", curveToJson(curve.green)); // 绿
        curveObject.set("blue", curveToJson(curve.blue)); // 蓝
        o.set("curve", curveObject); // 写入
        // 颜色
        o.set("saturation", Json(saturation)); // 饱和
        o.set("vibrance", Json(vibrance)); // 自然饱和
        o.set("hueShift", Json(hueShift)); // 色相
        Json shadow = Json::array();
        shadow.push(Json(colorBalanceShadow[0]));
        shadow.push(Json(colorBalanceShadow[1]));
        shadow.push(Json(colorBalanceShadow[2]));
        Json mid = Json::array();
        mid.push(Json(colorBalanceMid[0]));
        mid.push(Json(colorBalanceMid[1]));
        mid.push(Json(colorBalanceMid[2]));
        Json high = Json::array();
        high.push(Json(colorBalanceHigh[0]));
        high.push(Json(colorBalanceHigh[1]));
        high.push(Json(colorBalanceHigh[2]));
        o.set("colorBalanceShadow", shadow); // 阴影
        o.set("colorBalanceMid", mid); // 中间
        o.set("colorBalanceHigh", high); // 高光
        o.set("splitToneEnabled", Json(splitToneEnabled)); // 分离色调
        o.set("splitShadowHue", Json(splitShadowHue)); // 阴影色相
        o.set("splitShadowSat", Json(splitShadowSat)); // 阴影饱和
        o.set("splitHighlightHue", Json(splitHighlightHue)); // 高光色相
        o.set("splitHighlightSat", Json(splitHighlightSat)); // 高光饱和
        o.set("splitBalance", Json(splitBalance)); // 平衡
        Json hslArray = Json::array(); // 八色区
        for (int i = 0; i < XU_HSL_BANDS; ++i) // 遍历
        {
            Json band = Json::array(); // 单区
            band.push(Json(hsl[i].hue)); // 色相
            band.push(Json(hsl[i].saturation)); // 饱和
            band.push(Json(hsl[i].luminance)); // 明度
            hslArray.push(band); // 加入
        }
        o.set("hsl", hslArray); // 写入
        // 细节
        o.set("clarity", Json(clarity)); // 清晰度
        o.set("dehaze", Json(dehaze)); // 去雾
        o.set("texture", Json(texture)); // 纹理
        o.set("sharpenAmount", Json(sharpenAmount)); // 锐化
        o.set("sharpenRadius", Json(sharpenRadius)); // 半径
        o.set("sharpenThreshold", Json(sharpenThreshold)); // 阈值
        o.set("denoiseLuma", Json(denoiseLuma)); // 亮度降噪
        o.set("denoiseChroma", Json(denoiseChroma)); // 色度降噪
        // 胶片
        o.set("filmStock", Json(filmStock)); // 胶片
        o.set("filmStrength", Json(filmStrength)); // 强度
        o.set("filmExposure", Json(filmExposure)); // 曝光
        o.set("autoExposure", Json(autoExposure)); // 自动
        o.set("printStock", Json(printStock)); // 相纸
        o.set("printExposure", Json(printExposure)); // 放大曝光
        o.set("printY", Json(printY)); // 黄
        o.set("printM", Json(printM)); // 洋红
        o.set("preflash", Json(preflash)); // 预闪
        o.set("grainEnabled", Json(grainEnabled)); // 颗粒
        o.set("grainAmount", Json(grainAmount)); // 量
        o.set("grainSize", Json(grainSize)); // 大小
        o.set("grainRoughness", Json(grainRoughness)); // 粗糙
        o.set("grainColor", Json(grainColor)); // 彩色
        o.set("halationEnabled", Json(halationEnabled)); // 光晕
        o.set("halationAmount", Json(halationAmount)); // 量
        o.set("halationScale", Json(halationScale)); // 范围
        o.set("halationProtect", Json(halationProtect)); // 保护
        o.set("glareEnabled", Json(glareEnabled)); // 眩光
        o.set("glareAmount", Json(glareAmount)); // 量
        o.set("glareThreshold", Json(glareThreshold)); // 阈值
        o.set("diffusionEnabled", Json(diffusionEnabled)); // 柔光镜
        o.set("diffusionType", Json(diffusionType)); // 类型
        o.set("diffusionStrength", Json(diffusionStrength)); // 强度
        o.set("contrastMaskEnabled", Json(contrastMaskEnabled)); // 对比遮罩
        o.set("contrastMaskHighlights", Json(contrastMaskHighlights)); // 高光
        o.set("contrastMaskShadows", Json(contrastMaskShadows)); // 阴影
        o.set("sceneLatitudeEnabled", Json(sceneLatitudeEnabled)); // 宽容度
        o.set("sceneHighRoom", Json(sceneHighRoom)); // 高光
        o.set("sceneShadowRoom", Json(sceneShadowRoom)); // 阴影
        o.set("sceneRolloff", Json(sceneRolloff)); // 过渡
        o.set("lensBlur", Json(lensBlur)); // 镜头柔化
        o.set("edrEnabled", Json(edrEnabled)); // EDR
        o.set("vignetteEnabled", Json(vignetteEnabled)); // 暗角
        o.set("vignetteAmount", Json(vignetteAmount)); // 强度
        o.set("vignetteMidpoint", Json(vignetteMidpoint)); // 中点
        o.set("vignetteFeather", Json(vignetteFeather)); // 羽化
        // 特效
        o.set("effectType", Json(effectType)); // 类型
        o.set("effectAmount", Json(effectAmount)); // 强度
        o.set("effectRadius", Json(effectRadius)); // 半径
        o.set("effectAngle", Json(effectAngle)); // 角度
        o.set("posterizeLevels", Json(posterizeLevels)); // 级数
        o.set("thresholdValue", Json(thresholdValue)); // 阈值
        o.set("thresholdAdaptive", Json(thresholdAdaptive)); // 自适应
        o.set("sobelOverlay", Json(sobelOverlay)); // 叠加
        o.set("pixelSize", Json(pixelSize)); // 像素块
        o.set("duotoneShadow", Json(colorToText(duotoneShadow))); // 暗部
        o.set("duotoneHighlight", Json(colorToText(duotoneHighlight))); // 亮部
        o.set("softGlowThreshold", Json(softGlowThreshold)); // 柔光阈值
        // CV
        o.set("cvEnabled", Json(cvEnabled)); // 开关
        o.set("cvUseGray", Json(cvUseGray)); // 灰度
        o.set("grayWeightR", Json(grayWeightR)); // 红
        o.set("grayWeightG", Json(grayWeightG)); // 绿
        o.set("grayWeightB", Json(grayWeightB)); // 蓝
        o.set("meanRadius", Json(meanRadius)); // 均值
        o.set("cvGamma", Json(cvGamma)); // 伽马
        o.set("cvToneFunction", Json(cvToneFunction)); // 函数
        o.set("cvToneParam", Json(cvToneParam)); // 参数
        o.set("faceDetectEnabled", Json(faceDetectEnabled)); // 检测
        o.set("faceEnhance", Json(faceEnhance)); // 增强
        // 水印
        o.set("wmEnabled", Json(wmEnabled)); // 开关
        o.set("wmText", Json(wmText)); // 文本
        o.set("wmFontFamily", Json(wmFontFamily)); // 字体
        o.set("wmSize", Json(wmSize)); // 字号
        o.set("wmColor", Json(colorToText(wmColor))); // 颜色
        o.set("wmOpacity", Json(wmOpacity)); // 不透明度
        o.set("wmPosition", Json(wmPosition)); // 位置
        o.set("wmRotation", Json(wmRotation)); // 旋转
        o.set("wmMargin", Json(wmMargin)); // 边距
        o.set("wmTile", Json(wmTile)); // 平铺
        o.set("wmImagePath", Json(wmImagePath)); // 图片
        o.set("wmImageScale", Json(wmImageScale)); // 比例
        // 导出
        o.set("exportQuality", Json(exportQuality)); // 质量
        o.set("exportFormat", Json(exportFormat)); // 格式
        o.set("exportKeepMetadata", Json(exportKeepMetadata)); // 元数据
        o.set("exportFileNamePattern", Json(exportFileNamePattern)); // 模板
        return o; // 返回
    }

    // 反序列化：缺字段保持默认。
    void Params::fromJson(const Json& o) // 反序列化
    {
        auto rd = [&](const char* key, double& target)
        {
            if (o.has(key) && o.get(key).isNumber()) target = o.get(key).asNumber();
        }; // 读 double
        auto ri = [&](const char* key, int& target)
        {
            if (o.has(key) && o.get(key).isNumber()) target = o.get(key).asInt();
        }; // 读 int
        auto rb = [&](const char* key, bool& target)
        {
            if (o.has(key) && o.get(key).isBool()) target = o.get(key).asBool();
        }; // 读 bool
        auto rs = [&](const char* key, std::string& target)
        {
            if (o.has(key) && o.get(key).isString()) target = o.get(key).asString();
        }; // 读串
        rd("straighten", straighten); // 校正
        ri("quarterTurns", quarterTurns); // 旋转
        rb("flipH", flipH);
        rb("flipV", flipV); // 翻转
        rb("cropEnabled", cropEnabled); // 裁剪
        rd("cropX", cropX);
        rd("cropY", cropY);
        rd("cropW", cropW);
        rd("cropH", cropH); // 裁剪框
        rb("resizeEnabled", resizeEnabled); // 缩放
        ri("resizeWidth", resizeWidth);
        ri("resizeHeight", resizeHeight); // 尺寸
        rb("resizeKeepAspect", resizeKeepAspect); // 比例
        rs("colorSpace", colorSpace); // 色彩空间
        rd("temperature", temperature);
        rd("tint", tint); // 白平衡
        rb("wbEnabled", wbEnabled); // 开关
        rd("wbShiftR", wbShiftR);
        rd("wbShiftG", wbShiftG);
        rd("wbShiftB", wbShiftB); // 微调
        rd("exposure", exposure);
        rd("contrast", contrast); // 曝光对比
        rd("highlights", highlights);
        rd("shadows", shadows); // 高光阴影
        rd("whites", whites);
        rd("blacks", blacks); // 黑白场
        rd("brightness", brightness);
        rd("gamma", gamma); // 亮度伽马
        rd("blackPoint", blackPoint);
        rd("whitePoint", whitePoint); // 输入场
        if (o.has("curve") && o.get("curve").isObject()) // 曲线
        {
            const Json& c = o.get("curve"); // 对象
            curve.enabled = c.getBool("enabled", curve.enabled); // 开关
            curve.rgb = curveFromJson(c.get("rgb")); // 主
            curve.red = curveFromJson(c.get("red")); // 红
            curve.green = curveFromJson(c.get("green")); // 绿
            curve.blue = curveFromJson(c.get("blue")); // 蓝
        }
        rd("saturation", saturation);
        rd("vibrance", vibrance);
        rd("hueShift", hueShift); // 颜色
        auto triple = [&](const char* key, double target[3]) // 三元素
        {
            const Json& v = o.get(key); // 取
            if (v.isArray() && v.m_array.size() >= 3) // 至少三个
                for (int i = 0; i < 3; ++i) target[i] = v.m_array[i].asNumber(); // 逐个
        };
        triple("colorBalanceShadow", colorBalanceShadow); // 阴影
        triple("colorBalanceMid", colorBalanceMid); // 中间
        triple("colorBalanceHigh", colorBalanceHigh); // 高光
        rb("splitToneEnabled", splitToneEnabled); // 分离
        rd("splitShadowHue", splitShadowHue);
        rd("splitShadowSat", splitShadowSat); // 阴影
        rd("splitHighlightHue", splitHighlightHue);
        rd("splitHighlightSat", splitHighlightSat); // 高光
        rd("splitBalance", splitBalance); // 平衡
        if (o.has("hsl") && o.get("hsl").isArray()) // HSL
        {
            const Json& arr = o.get("hsl"); // 数组
            for (int i = 0; i < XU_HSL_BANDS && i < int(arr.m_array.size()); ++i) // 遍历
            {
                const Json& band = arr.m_array[i]; // 单区
                if (band.isArray() && band.m_array.size() >= 3) // 三值
                {
                    hsl[i].hue = band.m_array[0].asNumber(); // 色相
                    hsl[i].saturation = band.m_array[1].asNumber(); // 饱和
                    hsl[i].luminance = band.m_array[2].asNumber(); // 明度
                }
            }
        }
        rd("clarity", clarity);
        rd("dehaze", dehaze);
        rd("texture", texture); // 细节
        rd("sharpenAmount", sharpenAmount);
        rd("sharpenRadius", sharpenRadius); // 锐化
        rd("sharpenThreshold", sharpenThreshold); // 阈值
        rd("denoiseLuma", denoiseLuma);
        rd("denoiseChroma", denoiseChroma); // 降噪
        rs("filmStock", filmStock);
        rd("filmStrength", filmStrength); // 胶片
        rd("filmExposure", filmExposure);
        rb("autoExposure", autoExposure); // 曝光
        rs("printStock", printStock);
        rd("printExposure", printExposure); // 相纸
        rd("printY", printY);
        rd("printM", printM);
        rd("preflash", preflash); // 滤镜
        rb("grainEnabled", grainEnabled);
        rd("grainAmount", grainAmount); // 颗粒
        rd("grainSize", grainSize);
        rd("grainRoughness", grainRoughness); // 大小
        rd("grainColor", grainColor); // 彩色
        rb("halationEnabled", halationEnabled);
        rd("halationAmount", halationAmount); // 光晕
        rd("halationScale", halationScale);
        rd("halationProtect", halationProtect); // 范围
        rb("glareEnabled", glareEnabled);
        rd("glareAmount", glareAmount); // 眩光
        rd("glareThreshold", glareThreshold); // 阈值
        rb("diffusionEnabled", diffusionEnabled);
        ri("diffusionType", diffusionType); // 柔光
        rd("diffusionStrength", diffusionStrength); // 强度
        rb("contrastMaskEnabled", contrastMaskEnabled); // 对比遮罩
        rd("contrastMaskHighlights", contrastMaskHighlights); // 高光
        rd("contrastMaskShadows", contrastMaskShadows); // 阴影
        rb("sceneLatitudeEnabled", sceneLatitudeEnabled); // 宽容度
        rd("sceneHighRoom", sceneHighRoom);
        rd("sceneShadowRoom", sceneShadowRoom); // 容纳
        rd("sceneRolloff", sceneRolloff);
        rd("lensBlur", lensBlur); // 过渡/镜头
        rb("edrEnabled", edrEnabled); // EDR
        rb("vignetteEnabled", vignetteEnabled);
        rd("vignetteAmount", vignetteAmount); // 暗角
        rd("vignetteMidpoint", vignetteMidpoint);
        rd("vignetteFeather", vignetteFeather); // 暗角
        ri("effectType", effectType);
        rd("effectAmount", effectAmount); // 特效
        rd("effectRadius", effectRadius);
        rd("effectAngle", effectAngle); // 半径角度
        ri("posterizeLevels", posterizeLevels);
        ri("thresholdValue", thresholdValue); // 分离/阈值
        rb("thresholdAdaptive", thresholdAdaptive);
        rb("sobelOverlay", sobelOverlay); // 开关
        rd("pixelSize", pixelSize); // 像素块
        if (o.has("duotoneShadow")) duotoneShadow = colorFromText(o.get("duotoneShadow").asString(), duotoneShadow);
        // 暗部
        if (o.has("duotoneHighlight")) duotoneHighlight = colorFromText(o.get("duotoneHighlight").asString(),
                                                                        duotoneHighlight); // 亮部
        rd("softGlowThreshold", softGlowThreshold); // 柔光阈值
        rb("cvEnabled", cvEnabled);
        rb("cvUseGray", cvUseGray); // CV
        ri("grayWeightR", grayWeightR);
        ri("grayWeightG", grayWeightG);
        ri("grayWeightB", grayWeightB); // 权重
        ri("meanRadius", meanRadius);
        rd("cvGamma", cvGamma); // 均值/伽马
        ri("cvToneFunction", cvToneFunction);
        ri("cvToneParam", cvToneParam); // 函数
        rb("faceDetectEnabled", faceDetectEnabled);
        rb("faceEnhance", faceEnhance); // 人脸
        rb("wmEnabled", wmEnabled);
        rs("wmText", wmText);
        rs("wmFontFamily", wmFontFamily); // 水印
        rd("wmSize", wmSize); // 字号
        if (o.has("wmColor")) wmColor = colorFromText(o.get("wmColor").asString(), wmColor); // 颜色
        rd("wmOpacity", wmOpacity);
        ri("wmPosition", wmPosition); // 透明/位置
        rd("wmRotation", wmRotation);
        rd("wmMargin", wmMargin); // 旋转/边距
        rb("wmTile", wmTile);
        rs("wmImagePath", wmImagePath); // 平铺/图片
        rd("wmImageScale", wmImageScale); // 比例
        ri("exportQuality", exportQuality);
        rs("exportFormat", exportFormat); // 导出
        rb("exportKeepMetadata", exportKeepMetadata); // 元数据
        rs("exportFileNamePattern", exportFileNamePattern); // 模板
    }

    // 比较：序列化后比较，简单可靠。
    bool Params::equals(const Params& other) const // 比较
    {
        return toBytes() == other.toBytes(); // 比字节
    }

    // 转字节：紧凑 JSON。
    std::string Params::toBytes() const // 转字节
    {
        return toJson().dump(false); // 紧凑输出
    }

    // 从字节恢复。
    void Params::fromBytes(const std::string& bytes) // 从字节
    {
        if (bytes.empty()) // 空
            return; // 返回
        std::string error; // 错误
        Json value = Json::parse(bytes, &error); // 解析
        if (!error.empty() || !value.isObject()) // 失败
            return; // 保持当前
        fromJson(value); // 应用
    }
} // namespace xu                                                              // 命名空间结束