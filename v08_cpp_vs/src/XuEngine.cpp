// -----------------------------------------------------------------------------
// XuEngine.cpp —— 渲染引擎与完整流水线
// 作者：徐某
// 徐某在便签上画过一张流程图，箭头从“几何”一直指到“缩放”，中间写着：
// “顺序不可乱，缓存键要带预览标记，水印永远最后画——因为它是脸面。”
// -----------------------------------------------------------------------------
#include "XuEngine.h"                                                          // 自身声明
#include "XuFace.h"                                                            // 人脸
#include "XuIO.h"                                                              // 水印图片读取

#include <cstdio>                                                             // snprintf
#include <cstring>                                                            // memcpy

namespace xu
{
    // 进入命名空间

    // 内部：去掉自由旋转产生的透明边。
    static Bitmap trimTransparent(const Bitmap& image) // 裁透明边
    {
        if (image.empty()) // 空图
            return image; // 返回
        int minX = image.width, minY = image.height, maxX = -1, maxY = -1; // 边界
        for (int y = 0; y < image.height; ++y) // 每行
        {
            const uint32_t* row = image.line(y); // 行
            for (int x = 0; x < image.width; ++x) // 每列
                if (pixA(row[x]) > 8) // 不透明
                {
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x); // 横向
                    minY = std::min(minY, y);
                    maxY = std::max(maxY, y); // 纵向
                }
        }
        if (maxX < minX || maxY < minY) // 全透明
            return image; // 原图
        if (minX == 0 && minY == 0 && maxX == image.width - 1 && maxY == image.height - 1) // 无透明边
            return image; // 原图
        Bitmap out(maxX - minX + 1, maxY - minY + 1); // 输出
        for (int y = 0; y < out.height; ++y) // 每行
            std::memcpy(out.line(y), image.line(minY + y) + minX, size_t(out.width) * 4); // 复制
        return out; // 返回
    }

    // 设置源图。
    void Engine::setSource(const Bitmap& source) // 设置源
    {
        m_source = source; // 复制
        clearCache(); // 清缓存
    }

    // 清缓存。
    void Engine::clearCache() // 清缓存
    {
        m_cachePreview = Bitmap(); // 清预览
        m_cacheFull = Bitmap(); // 清全尺寸
        m_previewKey.clear(); // 清键
        m_fullKey.clear(); // 清键
    }

    // 渲染入口：带缓存。
    RenderResult Engine::render(const Params& params, bool preview, int previewMaxEdge) // 渲染
    {
        RenderResult result; // 结果
        if (m_source.empty()) // 无源图
        {
            result.note = L"尚未加载图像"; // 说明
            return result; // 返回
        }
        result.sourceWidth = m_source.width; // 源尺寸
        result.sourceHeight = m_source.height; // 源尺寸
        result.preview = preview; // 预览标记
        std::string key = params.toBytes(); // 参数键
        key.push_back(preview ? '\1' : '\0'); // 预览标记
        key += std::to_string(previewMaxEdge); // 尺寸
        if (preview && !m_cachePreview.empty() && key == m_previewKey) // 命中预览
        {
            result.image = m_cachePreview; // 取缓存
            return result; // 返回
        }
        if (!preview && !m_cacheFull.empty() && key == m_fullKey) // 命中全尺寸
        {
            result.image = m_cacheFull; // 取缓存
            return result; // 返回
        }
        Timer timer; // 计时
        Bitmap input = preview ? ops::fitPreview(m_source, std::max(320, previewMaxEdge)) : m_source; // 缩小
        Bitmap output = renderPipeline(input, params, preview); // 流水线
        result.image = output; // 保存
        result.elapsedMs = timer.elapsedMs(); // 耗时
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

    // 几何变换。
    Bitmap applyGeometry(const Bitmap& source, const Params& params) // 几何
    {
        if (source.empty()) // 空图
            return source; // 返回
        Bitmap image = source; // 输入
        image = ops::rotateQuarter(image, params.quarterTurns); // 90° 旋转
        if (params.flipH || params.flipV) // 翻转
            image = ops::flip(image, params.flipH, params.flipV); // 执行
        if (std::fabs(params.straighten) > 1e-6) // 校正
        {
            image = ops::rotateFree(image, params.straighten); // 自由旋转
            image = trimTransparent(image); // 去透明边
        }
        if (params.cropEnabled) // 裁剪
        {
            const double x = clampd(params.cropX, 0.0, 0.999); // 左
            const double y = clampd(params.cropY, 0.0, 0.999); // 上
            const double w = clampd(params.cropW, 0.001, 1.0 - x); // 宽
            const double h = clampd(params.cropH, 0.001, 1.0 - y); // 高
            image = ops::cropNormalized(image, x, y, w, h); // 裁剪
        }
        return image; // 返回
    }

    // 基础调整：严格按规格顺序。
    Bitmap applyAdjustments(const Bitmap& source, const Params& params) // 调整
    {
        if (source.empty()) // 空图
            return source; // 返回
        Bitmap image = source; // 输入
        if (params.wbEnabled) // 白平衡
            image = ops::applyWhiteBalance(image, params.temperature, params.tint,
                                           params.wbShiftR, params.wbShiftG, params.wbShiftB); // 白平衡
        if (std::fabs(params.exposure) > 1e-6) // 曝光
            image = ops::applyExposure(image, params.exposure); // 曝光
        image = applyFilm(image, params); // 胶片
        if (params.sceneLatitudeEnabled) // 宽容度
            image = ops::sceneLatitude(image, params.sceneHighRoom, params.sceneShadowRoom, params.sceneRolloff); // 应用
        if (params.lensBlur > 0.0) // 镜头柔化
            image = ops::gaussianBlur(image, std::max(0.4, params.lensBlur * 0.15)); // 柔化
        if (params.contrastMaskEnabled) // 对比遮罩
            image = ops::contrastMask(image, params.contrastMaskHighlights, params.contrastMaskShadows); // 应用
        if (params.halationEnabled) // 光晕
            image = ops::halation(image, params.halationAmount, params.halationScale, params.halationProtect); // 应用
        if (params.glareEnabled) // 眩光
            image = ops::glare(image, params.glareAmount, params.glareThreshold); // 应用
        if (params.diffusionEnabled) // 柔光镜
            image = ops::diffusion(image, params.diffusionType, params.diffusionStrength); // 应用
        image = ops::applyBrightnessContrast(image, params.brightness, params.contrast); // 亮度对比
        image = ops::applyHighlightsShadows(image, params.highlights, params.shadows); // 高光阴影
        // 黑白场/伽马/白黑色阶/曲线合成到三条 LUT。
        if (std::fabs(params.blackPoint) > 1e-6 || std::fabs(params.whitePoint - 1.0) > 1e-6
            || std::fabs(params.gamma - 1.0) > 1e-6 || std::fabs(params.whites) > 1e-6
            || std::fabs(params.blacks) > 1e-6 || params.curve.enabled) // 需要 LUT
        {
            int masterLut[256], redLut[256], greenLut[256], blueLut[256], baseLut[256]; // 表
            for (int i = 0; i < 256; ++i) // 逐级
            {
                double v = i / 255.0; // 归一化
                v = (v - params.blackPoint) / std::max(1e-4, params.whitePoint - params.blackPoint); // 黑白场
                v = clampd(v, 0.0, 1.0); // 钳制
                v += (params.whites / 100.0) * 0.35 * v * v * v; // 白色
                v += (params.blacks / 100.0) * 0.35 * (1 - v) * (1 - v) * (1 - v); // 黑色
                v = clampd(v, 0.0, 1.0); // 钳制
                if (std::fabs(params.gamma - 1.0) > 1e-6) // 伽马
                    v = std::pow(v, 1.0 / std::max(0.05, params.gamma)); // 幂
                baseLut[i] = unitToByte(v); // 基础表
            }
            if (params.curve.enabled) // 曲线
            {
                buildCurveLut(params.curve.rgb, masterLut); // 主
                buildCurveLut(params.curve.red, redLut); // 红
                buildCurveLut(params.curve.green, greenLut); // 绿
                buildCurveLut(params.curve.blue, blueLut); // 蓝
                int outR[256], outG[256], outB[256]; // 临时数组（禁止原地覆盖）
                for (int i = 0; i < 256; ++i) // 组合
                {
                    outR[i] = redLut[masterLut[baseLut[i]]]; // 红
                    outG[i] = greenLut[masterLut[baseLut[i]]]; // 绿
                    outB[i] = blueLut[masterLut[baseLut[i]]]; // 蓝
                }
                for (int i = 0; i < 256; ++i) // 写回
                {
                    redLut[i] = outR[i];
                    greenLut[i] = outG[i];
                    blueLut[i] = outB[i]; // 写
                }
            }
            else // 不用曲线
            {
                for (int i = 0; i < 256; ++i)
                {
                    redLut[i] = baseLut[i];
                    greenLut[i] = baseLut[i];
                    blueLut[i] = baseLut[i];
                } // 复制
            }
            image = ops::applyChannelLuts(image, redLut, greenLut, blueLut); // 应用
        }
        image = ops::applyColorAdjust(image, params.saturation, params.vibrance, params.hueShift); // 颜色
        {
            double hue[8], sat[8], lum[8]; // 八色区
            bool any = false; // 是否有调整
            for (int i = 0; i < XU_HSL_BANDS; ++i) // 复制
            {
                hue[i] = params.hsl[i].hue;
                sat[i] = params.hsl[i].saturation;
                lum[i] = params.hsl[i].luminance; // 取值
                if (std::fabs(hue[i]) > 1e-6 || std::fabs(sat[i]) > 1e-6 || std::fabs(lum[i]) > 1e-6) any = true; // 标记
            }
            if (any) // 有调整
                image = ops::applyHslBands(image, hue, sat, lum); // 应用
        }
        const double balanceSum = std::fabs(params.colorBalanceShadow[0]) + std::fabs(params.colorBalanceShadow[1])
            + std::fabs(params.colorBalanceShadow[2]) + std::fabs(params.colorBalanceMid[0])
            + std::fabs(params.colorBalanceMid[1]) + std::fabs(params.colorBalanceMid[2])
            + std::fabs(params.colorBalanceHigh[0]) + std::fabs(params.colorBalanceHigh[1])
            + std::fabs(params.colorBalanceHigh[2]); // 总和
        if (balanceSum > 1e-6) // 有平衡
            image = ops::applyColorBalance(image, params.colorBalanceShadow, params.colorBalanceMid,
                                           params.colorBalanceHigh); // 应用
        if (params.splitToneEnabled) // 分离色调
            image = ops::applySplitTone(image, params.splitShadowHue, params.splitShadowSat,
                                        params.splitHighlightHue, params.splitHighlightSat, params.splitBalance); // 应用
        if (std::fabs(params.dehaze) > 1e-6) // 去雾
            image = ops::dehaze(image, params.dehaze); // 应用
        if (std::fabs(params.clarity) > 1e-6) // 清晰度
            image = ops::clarity(image, params.clarity, std::max(3, std::min(image.width, image.height) / 60)); // 应用
        if (std::fabs(params.texture) > 1e-6) // 纹理
            image = ops::unsharpMask(image, 1.2, params.texture / 100.0, 0.0); // 应用
        if (params.sharpenAmount > 0.0) // 锐化
            image = ops::unsharpMask(image, params.sharpenRadius, params.sharpenAmount / 100.0 * 1.5,
                                     params.sharpenThreshold); // 应用
        if (params.denoiseLuma > 0.0 || params.denoiseChroma > 0.0) // 降噪
            image = ops::denoise(image, params.denoiseLuma, params.denoiseChroma); // 应用
        if (params.vignetteEnabled) // 暗角
            image = ops::vignette(image, params.vignetteAmount, params.vignetteMidpoint, params.vignetteFeather); // 应用
        return image; // 返回
    }

    // 特效。
    Bitmap applyEffects(const Bitmap& source, const Params& params) // 特效
    {
        if (source.empty() || params.effectType == EffectNone) // 无特效
            return source; // 返回
        const double amount = clampd(params.effectAmount, 0.0, 100.0) / 100.0; // 强度
        switch (params.effectType) // 分派
        {
        case EffectBlur: return ops::gaussianBlur(source, std::max(0.5, params.effectRadius * amount * 3.0)); // 高斯
        case EffectMotionBlur: return ops::motionBlur(source, params.effectAngle,
                                                      int(std::max(2.0, params.effectRadius * amount * 4.0))); // 动感
        case EffectRadialBlur: return ops::radialBlur(source, int(params.effectAmount)); // 径向
        case EffectPixelate: return ops::pixelate(source, int(std::max(2.0, params.pixelSize))); // 像素
        case EffectPosterize: return ops::posterize(source, params.posterizeLevels); // 分离
        case EffectPseudoColor: return ops::pseudoColor(source); // 伪彩
        case EffectSobel: return params.sobelOverlay
                                     ? ops::sobelOverlay(source, params.thresholdValue, 0.85)
                                     : ops::sobel(source); // 边缘
        case EffectThreshold: // 二值化
            if (params.thresholdAdaptive)
            {
                int used = params.thresholdValue;
                return ops::thresholdAdaptive(source, used);
            } // 自适应
            return ops::thresholdFixed(source, params.thresholdValue); // 固定
        case EffectEmboss: return ops::emboss(source); // 浮雕
        case EffectSoftGlow: return ops::softGlow(source, params.softGlowThreshold, params.effectAmount,
                                                  std::max(2.0, params.effectRadius)); // 柔光
        case EffectDuotone: return ops::duotone(source, params.duotoneShadow, params.duotoneHighlight); // 双色
        case EffectSketch: return ops::sketch(source); // 素描
        case EffectInvert: return ops::invert(source); // 反色
        default: return source; // 其它
        }
    }

    // CV 工具。
    Bitmap applyCvTools(const Bitmap& source, const Params& params) // 视觉
    {
        if (source.empty() || !params.cvEnabled) // 未启用
            return source; // 返回
        Bitmap image = source; // 输入
        if (params.cvUseGray) // 灰度
            image = ops::toGrayscale(image, params.grayWeightR, params.grayWeightG, params.grayWeightB); // 灰度
        if (params.meanRadius > 0) // 均值
            image = ops::meanFilter(image, params.meanRadius); // 滤波
        if (std::fabs(params.cvGamma - 1.0) > 1e-6) // 伽马
            image = ops::applyGamma(image, params.cvGamma); // 应用
        switch (params.cvToneFunction) // 函数
        {
        case ToneLog: image = ops::toneLog(image, std::max(0.01, params.cvToneParam / 100.0));
            break; // 对数
        case ToneNegative: image = ops::invert(image);
            break; // 反色
        case ToneContrastStretch: image = ops::contrastStretch(image, params.cvToneParam);
            break; // 拉伸
        case TonePosterize: image = ops::posterize(image, std::max(2, params.cvToneParam / 10));
            break; // 分离
        case TonePseudoColor: image = ops::pseudoColor(image);
            break; // 伪彩
        default: break; // 不处理
        }
        if (params.faceEnhance) // 人脸增强
        {
            FaceFinder finder; // 检测器
            const RECT face = finder.detectLargest(image); // 检测
            const int fw = face.right - face.left; // 宽
            const int fh = face.bottom - face.top; // 高
            if (fw > 4 && fh > 4) // 找到
            {
                Bitmap region(fw, fh); // 抠图
                for (int y = 0; y < fh; ++y) // 每行
                    std::memcpy(region.line(y), image.line(face.top + y) + face.left, size_t(fw) * 4); // 复制
                region = ops::denoise(region, 28.0, 18.0); // 降噪
                region = ops::softGlow(region, 45.0, 18.0, std::max(2.0, fw / 30.0)); // 柔光
                const double opacity = 0.85; // 混合比例
                for (int y = 0; y < fh; ++y) // 每行
                {
                    uint32_t* dst = image.line(face.top + y) + face.left; // 目标行
                    const uint32_t* src = region.line(y); // 源行
                    for (int x = 0; x < fw; ++x) // 每列
                    {
                        const uint32_t p = dst[x]; // 原像素
                        const uint32_t q = src[x]; // 新像素
                        dst[x] = makePixel(int(pixR(p) * (1 - opacity) + pixR(q) * opacity),
                                           int(pixG(p) * (1 - opacity) + pixG(q) * opacity),
                                           int(pixB(p) * (1 - opacity) + pixB(q) * opacity), pixA(p)); // 混合
                    }
                }
            }
        }
        return image; // 返回
    }

    // 内部：把一张 RGBA 图按不透明度混合到目标上。
    static void blendImage(Bitmap& dst, const Bitmap& src, int x, int y, double opacity) // 混合
    {
        const double op = clampd(opacity, 0.0, 1.0); // 透明度
        for (int sy = 0; sy < src.height; ++sy) // 每行
        {
            const int dy = y + sy; // 目标 y
            if (dy < 0 || dy >= dst.height) // 越界
                continue; // 跳过
            uint32_t* drow = dst.line(dy); // 目标行
            const uint32_t* srow = src.line(sy); // 源行
            for (int sx = 0; sx < src.width; ++sx) // 每列
            {
                const int dx = x + sx; // 目标 x
                if (dx < 0 || dx >= dst.width) // 越界
                    continue; // 跳过
                const uint32_t p = srow[sx]; // 源像素
                const double a = (pixA(p) / 255.0) * op; // 有效 alpha
                if (a <= 0.0) // 全透明
                    continue; // 跳过
                const uint32_t d = drow[dx]; // 目标像素
                const int r = int(pixR(p) * a + pixR(d) * (1 - a) + 0.5); // 红
                const int g = int(pixG(p) * a + pixG(d) * (1 - a) + 0.5); // 绿
                const int b = int(pixB(p) * a + pixB(d) * (1 - a) + 0.5); // 蓝
                const int al = int(255 * a + pixA(d) * (1 - a) + 0.5); // alpha
                drow[dx] = makePixel(r, g, b, al); // 写
            }
        }
    }

    // 水印：文字用 GDI+ 排版，图片用逐像素混合。
    Bitmap applyWatermark(const Bitmap& source, const Params& params) // 水印
    {
        if (source.empty() || !params.wmEnabled) // 未启用
            return source; // 返回
        const bool hasText = !params.wmText.empty(); // 文字
        Bitmap wmImage; // 图片水印
        if (!params.wmImagePath.empty()) // 有图片
        {
            std::wstring error; // 错误
            wmImage = loadImage(utf8ToWide(params.wmImagePath), &error); // 读取
        }
        if (!hasText && wmImage.empty()) // 没内容
            return source; // 原样
        Bitmap image = source; // 输出
        const int w = image.width; // 宽
        const int h = image.height; // 高
        const int shortEdge = std::max(1, std::min(w, h)); // 短边
        const int margin = int(params.wmMargin / 100.0 * shortEdge); // 边距
        const double opacity = clampd(params.wmOpacity / 100.0, 0.0, 1.0); // 不透明度
        if (hasText) // 文字水印
        {
            using namespace Gdiplus; // 使用 GDI+
            Gdiplus::Bitmap canvas(w, h, w * 4, PixelFormat32bppARGB, reinterpret_cast<BYTE*>(image.px.data())); // 借用像素
            Gdiplus::Graphics graphics(&canvas); // 绘图
            graphics.SetSmoothingMode(SmoothingModeAntiAlias); // 抗锯齿
            graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit); // 文字抗锯齿
            const std::wstring family = utf8ToWide(params.wmFontFamily); // 字体
            const std::wstring text = utf8ToWide(params.wmText); // 文本
            const float pixelSize = float(std::max(6, int(shortEdge * params.wmSize / 100.0))); // 字号
            Font font(family.c_str(), pixelSize, FontStyleBold, UnitPixel); // 字体
            const int baseAlpha = int((params.wmColor >> 24) & 0xFF); // 原 alpha
            const int alpha = clampi(int(baseAlpha * opacity), 0, 255); // 合成 alpha
            Color color(alpha, int((params.wmColor >> 16) & 0xFF), int((params.wmColor >> 8) & 0xFF),
                        int(params.wmColor & 0xFF)); // 颜色
            SolidBrush brush(color); // 画刷
            StringFormat format; // 格式
            format.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces); // 不换行
            RectF bounds; // 测量框
            graphics.MeasureString(text.c_str(), int(text.size()), &font, PointF(0, 0), &format, &bounds); // 测量
            const float tw = bounds.Width; // 文字宽
            const float th = bounds.Height; // 文字高
            if (params.wmTile) // 平铺
            {
                GraphicsState state = graphics.Save(); // 保存状态
                graphics.TranslateTransform(w / 2.0f, h / 2.0f); // 移到中心
                graphics.RotateTransform(float(params.wmRotation)); // 旋转
                const float stepX = tw + shortEdge / 18.0f; // 水平间距
                const float stepY = th * 3.0f; // 垂直间距
                const float span = float(std::hypot(double(w), double(h))); // 覆盖对角线
                for (float ty = -span; ty <= span; ty += stepY) // 逐行
                    for (float tx = -span; tx <= span; tx += stepX) // 逐列
                        graphics.DrawString(text.c_str(), int(text.size()), &font, PointF(tx, ty), &brush); // 绘制
                graphics.Restore(state); // 恢复
            }
            else // 单点
            {
                float x = float(margin), y = float(margin); // 初始
                const int pos = params.wmPosition; // 位置
                if (pos == WmTopCenter || pos == WmCenter || pos == WmBottomCenter) x = (w - tw) * 0.5f; // 居中
                else if (pos == WmTopRight || pos == WmMiddleRight || pos == WmBottomRight) x = float(w) - tw - margin;
                // 右
                if (pos == WmMiddleLeft || pos == WmCenter || pos == WmMiddleRight) y = (h - th) * 0.5f; // 垂直居中
                else if (pos == WmBottomLeft || pos == WmBottomCenter || pos == WmBottomRight) y = float(h) - th -
                    margin; // 下
                GraphicsState state = graphics.Save(); // 保存
                graphics.TranslateTransform(x + tw / 2.0f, y + th / 2.0f); // 中心
                graphics.RotateTransform(float(params.wmRotation)); // 旋转
                graphics.TranslateTransform(-tw / 2.0f, -th / 2.0f); // 回到左上
                graphics.DrawString(text.c_str(), int(text.size()), &font, PointF(0, 0), &brush); // 绘制
                graphics.Restore(state); // 恢复
            }
        }
        if (!wmImage.empty()) // 图片水印
        {
            const int targetW = std::max(8, int(w * params.wmImageScale / 100.0)); // 目标宽
            const int targetH = std::max(1, int(double(wmImage.height) * targetW / wmImage.width)); // 目标高
            Bitmap scaled = ops::resample(wmImage, targetW, targetH); // 缩放
            int x = margin, y = margin; // 初始
            const int pos = params.wmPosition; // 位置
            if (pos == WmTopCenter || pos == WmCenter || pos == WmBottomCenter) x = (w - targetW) / 2; // 居中
            else if (pos == WmTopRight || pos == WmMiddleRight || pos == WmBottomRight) x = w - targetW - margin; // 右
            if (pos == WmMiddleLeft || pos == WmCenter || pos == WmMiddleRight) y = (h - targetH) / 2; // 中
            else if (pos == WmBottomLeft || pos == WmBottomCenter || pos == WmBottomRight) y = h - targetH - margin;
            // 下
            blendImage(image, scaled, x, y, opacity); // 混合
        }
        return image; // 返回
    }

    // 完整流水线。
    Bitmap Engine::renderPipeline(const Bitmap& source, const Params& params, bool preview) // 流水线
    {
        if (source.empty()) // 空图
            return source; // 返回
        Bitmap image = applyGeometry(source, params); // 1 几何
        image = applyAdjustments(image, params); // 2 明暗/胶片/颜色/细节
        image = applyEffects(image, params); // 3 特效
        image = applyCvTools(image, params); // 4 CV
        if (params.grainEnabled) // 5 颗粒
            image = ops::filmGrain(image, params.grainAmount, params.grainSize, params.grainRoughness,
                                   params.grainColor); // 颗粒
        image = applyWatermark(image, params); // 6 水印
        if (params.colorSpace != "sRGB") // 7 色彩空间
            image = ops::convertColorSpace(image, params.colorSpace); // 转换
        if (params.resizeEnabled) // 8 缩放
        {
            int targetW = params.resizeWidth; // 目标宽
            int targetH = params.resizeHeight; // 目标高
            if (params.resizeKeepAspect) // 保持比例
            {
                if (targetW > 0 && targetH <= 0) targetH = int(double(image.height) * targetW / image.width); // 算高
                else if (targetH > 0 && targetW <= 0) targetW = int(double(image.width) * targetH / image.height); // 算宽
                else if (targetW > 0 && targetH > 0) targetH = int(double(image.height) * targetW / image.width);
                // 以宽为准
            }
            if (targetW <= 0) targetW = image.width; // 补宽
            if (targetH <= 0) targetH = image.height; // 补高
            if (targetW != image.width || targetH != image.height) // 需要缩放
                image = ops::resample(image, targetW, targetH); // 缩放
        }
        (void)preview; // 预览标记目前只用于缓存
        return image; // 返回
    }

    // 导出 33³ .cube。
    bool exportCubeLut(const Params& params, const std::wstring& path, int size, std::wstring* error) // LUT
    {
        const int n = clampi(size, 2, 64); // 边长
        Bitmap grid(n * n, n); // 网格图
        for (int b = 0; b < n; ++b) // 蓝轴
            for (int g = 0; g < n; ++g) // 绿轴
            {
                uint32_t* row = grid.line(g); // 行
                for (int r = 0; r < n; ++r) // 红轴
                {
                    const int vr = int(std::lround(255.0 * r / (n - 1))); // 红值
                    const int vg = int(std::lround(255.0 * g / (n - 1))); // 绿值
                    const int vb = int(std::lround(255.0 * b / (n - 1))); // 蓝值
                    row[b * n + r] = makePixel(vr, vg, vb, 255); // 写入
                }
            }
        Params pointwise = params; // 只保留逐像素
        pointwise.quarterTurns = 0;
        pointwise.straighten = 0.0; // 不旋转
        pointwise.flipH = false;
        pointwise.flipV = false; // 不翻转
        pointwise.cropEnabled = false;
        pointwise.resizeEnabled = false; // 不裁剪/缩放
        pointwise.grainEnabled = false;
        pointwise.halationEnabled = false; // 不烘焙颗粒
        pointwise.glareEnabled = false;
        pointwise.diffusionEnabled = false; // 不烘焙空间效果
        pointwise.contrastMaskEnabled = false;
        pointwise.sceneLatitudeEnabled = false; // 不烘焙
        pointwise.vignetteEnabled = false;
        pointwise.lensBlur = 0.0; // 不烘焙
        pointwise.sharpenAmount = 0.0;
        pointwise.denoiseLuma = 0.0;
        pointwise.denoiseChroma = 0.0; // 不烘焙
        pointwise.clarity = 0.0;
        pointwise.texture = 0.0;
        pointwise.dehaze = 0.0; // 不烘焙
        pointwise.wmEnabled = false;
        pointwise.effectType = EffectNone; // 不烘焙水印/特效
        pointwise.cvEnabled = false;
        pointwise.colorSpace = "sRGB"; // 不烘焙 CV/空间
        const Bitmap rendered = Engine::renderPipeline(grid, pointwise, false); // 跑一次
        if (rendered.empty()) // 失败
        {
            if (error) *error = L"LUT 网格渲染失败"; // 错误
            return false; // 失败
        }
        std::string text; // 文本
        text += "TITLE \"XuVision Studio LUT\"\n"; // 标题
        text += "LUT_3D_SIZE " + std::to_string(n) + "\n"; // 尺寸
        text += "DOMAIN_MIN 0.0 0.0 0.0\n"; // 输入范围
        text += "DOMAIN_MAX 1.0 1.0 1.0\n"; // 输入范围
        char buf[64]; // 缓冲
        for (int b = 0; b < n; ++b) // 蓝
            for (int g = 0; g < n; ++g) // 绿
            {
                const uint32_t* row = rendered.line(g); // 行
                for (int r = 0; r < n; ++r) // 红（变化最快）
                {
                    const uint32_t p = row[b * n + r]; // 像素
                    std::snprintf(buf, sizeof(buf), "%.6f %.6f %.6f\n", pixR(p) / 255.0, pixG(p) / 255.0,
                                  pixB(p) / 255.0); // 格式化
                    text += buf; // 追加
                }
            }
        if (!writeFileText(path, text)) // 写文件
        {
            if (error) *error = L"无法写入 LUT 文件"; // 错误
            return false; // 失败
        }
        return true; // 成功
    }
} // namespace xu                                                              // 命名空间结束