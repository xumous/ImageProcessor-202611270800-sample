// -----------------------------------------------------------------------------
// xu_engine.cpp —— 渲染引擎与完整流水线
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_engine.h"                                                          // 自身接口
#include "xu_common.h"                                                          // 公共工具
#include "xu_image.h"                                                           // 图像算子
#include "xu_film.h"                                                            // 胶片渲染
#include "xu_face.h"                                                            // 人脸检测

#include <QFont>                                                                // 字体
#include <QFontMetrics>                                                         // 字体度量
#include <QFile>                                                                // 文件
#include <QTextStream>                                                          // 文本流
#include <QImageReader>                                                         // 图片读取
#include <QPainter>                                                             // 绘制
#include <QPixmap>                                                              // 位图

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
    if (std::fabs(params.blackPoint) > 1e-6 || std::fabs(params.whitePoint - 1.0) > 1e-6
        || std::fabs(params.gamma - 1.0) > 1e-6
        || std::fabs(params.whites) > 1e-6 || std::fabs(params.blacks) > 1e-6
        || params.curve.enabled) // 需要 LUT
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
    if (std::fabs(params.colorBalanceShadow[0]) + std::fabs(params.colorBalanceShadow[1])
        + std::fabs(params.colorBalanceShadow[2]) + std::fabs(params.colorBalanceMid[0])
        + std::fabs(params.colorBalanceMid[1]) + std::fabs(params.colorBalanceMid[2])
        + std::fabs(params.colorBalanceHigh[0]) + std::fabs(params.colorBalanceHigh[1])
        + std::fabs(params.colorBalanceHigh[2]) > 1e-6) // 有颜色平衡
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
            if (targetW <= 0) targetW = image.width(); // 补宽
            if (targetH <= 0) targetH = image.height(); // 补高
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
        if (error) *error = QStringLiteral("LUT 网格渲染失败"); // 错误
        return false; // 失败
    }
    QFile file(path); // 文件
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) // 打开
    {
        if (error) *error = file.errorString(); // 错误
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