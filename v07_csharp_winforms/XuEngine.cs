// =============================================================================
// XuEngine.cs —— 渲染引擎：参数表 → 最终图像
// 作者：徐某
// 说明：预览与导出共用同一条流水线，保证“所见即所得”。顺序绝对不能乱：
//       几何 → 白平衡 → 曝光 → 胶片/空间 → 明暗/曲线 → 颜色 → 细节 → 特效
//       → 视觉工具 → 颗粒 → 水印 → 色彩空间 → 缩放。
// =============================================================================
using System;                                   // 基础
using System.Collections.Generic;               // List
using System.Drawing;                           // Graphics/Font
using System.Drawing.Drawing2D;                 // 高质量插值
using System.Drawing.Imaging;                   // ImageAttributes
using System.Drawing.Text;                      // 文本渲染提示
using System.IO;                                // 文件
using System.Text;                              // StringBuilder
using System.Threading.Tasks;                   // 并行

namespace XuVision                            // 命名空间
{
    /// <summary>渲染结果：图像 + 耗时 + 源尺寸 + 错误说明。</summary>
    public class XuRenderResult
    {
        /// <summary>渲染后的图像。</summary>
        public XuBitmap Image;
        /// <summary>耗时毫秒。</summary>
        public double ElapsedMs;
        /// <summary>源图尺寸。</summary>
        public Size SourceSize;
        /// <summary>是否预览。</summary>
        public bool Preview;
        /// <summary>附加说明（错误信息）。</summary>
        public string Note = "";
    }

    /// <summary>徐某的渲染引擎。</summary>
    public static class XuEngine
    {
        /// <summary>几何变换：90° 旋转、翻转、任意角校正（自动裁透明角）、裁剪。</summary>
        public static XuBitmap ApplyGeometry(XuBitmap source, XuParams p)
        {
            XuBitmap image = source;                                  // 当前图像
            if (p.QuarterTurns % 4 != 0) image = image.RotateQuarter(p.QuarterTurns); // 90 度
            if (p.FlipH || p.FlipV) image = image.Flip(p.FlipH, p.FlipV);              // 翻转
            if (Math.Abs(p.Straighten) > 1e-6) image = image.RotateFree(p.Straighten); // 自由旋转并裁边
            if (p.CropEnabled)                                        // 裁剪
            {
                double x = XuMath.Clamp(p.CropX, 0, 0.999);
                double y = XuMath.Clamp(p.CropY, 0, 0.999);
                double w = XuMath.Clamp(p.CropW, 0.001, 1 - x);
                double h = XuMath.Clamp(p.CropH, 0.001, 1 - y);
                int sx = XuMath.ClampInt((int)Math.Round(x * image.Width), 0, image.Width - 1);
                int sy = XuMath.ClampInt((int)Math.Round(y * image.Height), 0, image.Height - 1);
                int sw = XuMath.ClampInt((int)Math.Round(w * image.Width), 1, image.Width - sx);
                int sh = XuMath.ClampInt((int)Math.Round(h * image.Height), 1, image.Height - sy);
                image = image.Crop(sx, sy, sw, sh);                   // 裁剪
            }
            return image;                                             // 返回
        }

        /// <summary>明暗/胶片/颜色/细节（Layer 2）。</summary>
        public static XuBitmap ApplyAdjustments(XuBitmap source, XuParams p)
        {
            XuBitmap image = source;                                  // 当前图
            if (p.WbEnabled)                                          // 白平衡
                image = XuImageOps.ApplyWhiteBalance(image, p.Temperature, p.Tint, p.WbShiftR, p.WbShiftG, p.WbShiftB);
            if (Math.Abs(p.Exposure) > 1e-6)                          // 曝光
                image = XuImageOps.ApplyExposure(image, p.Exposure);
            image = XuFilm.Apply(image, p);                           // 胶片
            if (p.SceneLatitudeEnabled)                               // 宽容度
                image = XuImageOps.SceneLatitude(image, p.SceneHighRoom, p.SceneShadowRoom, p.SceneRolloff);
            if (p.LensBlur > 0)                                       // 镜头柔化
                image = XuImageOps.GaussianBlur(image, Math.Max(0.4, p.LensBlur * 0.15));
            if (p.ContrastMaskEnabled)                                // 对比遮罩
                image = XuImageOps.ContrastMask(image, p.ContrastMaskHighlights, p.ContrastMaskShadows);
            if (p.HalationEnabled)                                    // 光晕
                image = XuImageOps.Halation(image, p.HalationAmount, p.HalationScale, p.HalationProtect);
            if (p.GlareEnabled)                                       // 眩光
                image = XuImageOps.Glare(image, p.GlareAmount, p.GlareThreshold);
            if (p.DiffusionEnabled)                                   // 柔光镜
                image = XuImageOps.Diffusion(image, p.DiffusionType, p.DiffusionStrength);
            image = XuImageOps.ApplyBrightnessContrast(image, p.Brightness, p.Contrast); // 亮度对比
            image = XuImageOps.ApplyHighlightsShadows(image, p.Highlights, p.Shadows);   // 高光阴影
            // 黑场/白场/伽马/曲线：合成三条 LUT，一次遍历完成。
            if (Math.Abs(p.BlackPoint) > 1e-6 || Math.Abs(p.WhitePoint - 1) > 1e-6
                || Math.Abs(p.Gamma - 1) > 1e-6 || Math.Abs(p.Whites) > 1e-6 || Math.Abs(p.Blacks) > 1e-6
                || p.Curve.Enabled)
            {
                int[] baseLut = new int[256];                         // 基础映射
                for (int i = 0; i < 256; i++)
                {
                    double v = i / 255.0;                              // 归一
                    v = (v - p.BlackPoint) / Math.Max(1e-4, p.WhitePoint - p.BlackPoint); // 黑白场
                    v = XuMath.Clamp(v, 0, 1);                         // 钳制
                    v += (p.Whites / 100.0) * 0.35 * v * v * v;        // 白色色阶
                    v += (p.Blacks / 100.0) * 0.35 * (1 - v) * (1 - v) * (1 - v); // 黑色色阶
                    v = XuMath.Clamp(v, 0, 1);                         // 再钳制
                    if (Math.Abs(p.Gamma - 1) > 1e-6) v = Math.Pow(v, 1.0 / Math.Max(0.05, p.Gamma)); // 伽马
                    baseLut[i] = XuMath.UnitToByte(v);                 // 写表
                }
                int[] redLut, greenLut, blueLut;                       // 三条通道表
                if (p.Curve.Enabled)                                   // 曲线启用
                {
                    int[] master = XuParams.BuildCurveLut(p.Curve.Rgb); // 主曲线
                    int[] red = XuParams.BuildCurveLut(p.Curve.Red);    // 红曲线
                    int[] green = XuParams.BuildCurveLut(p.Curve.Green);// 绿曲线
                    int[] blue = XuParams.BuildCurveLut(p.Curve.Blue);  // 蓝曲线
                    redLut = new int[256]; greenLut = new int[256]; blueLut = new int[256]; // 组合结果
                    for (int i = 0; i < 256; i++)
                    {
                        // 必须先写临时数组，原地上覆盖会导致曲线被反复套用（原作踩过的坑）。
                        redLut[i] = red[master[baseLut[i]]];
                        greenLut[i] = green[master[baseLut[i]]];
                        blueLut[i] = blue[master[baseLut[i]]];
                    }
                }
                else                                                   // 不启用曲线
                {
                    redLut = (int[])baseLut.Clone(); greenLut = (int[])baseLut.Clone(); blueLut = (int[])baseLut.Clone();
                }
                image = XuImageOps.ApplyChannelLuts(image, redLut, greenLut, blueLut); // 应用
            }
            image = XuImageOps.ApplyColorAdjust(image, p.Saturation, p.Vibrance, p.HueShift); // 饱和/色相
            // 八色区 HSL：只有真正调整过才跑，省时间。
            bool anyHsl = false;
            for (int i = 0; i < 8; i++)
                if (Math.Abs(p.Hsl[i].Hue) > 1e-6 || Math.Abs(p.Hsl[i].Saturation) > 1e-6 || Math.Abs(p.Hsl[i].Luminance) > 1e-6) anyHsl = true;
            if (anyHsl)
            {
                double[] hue = new double[8], sat = new double[8], lum = new double[8];
                for (int i = 0; i < 8; i++) { hue[i] = p.Hsl[i].Hue; sat[i] = p.Hsl[i].Saturation; lum[i] = p.Hsl[i].Luminance; }
                image = XuImageOps.ApplyHslBands(image, hue, sat, lum);
            }
            double balanceSum = 0;                                    // 颜色平衡是否非零
            foreach (double v in p.ColorBalanceShadow) balanceSum += Math.Abs(v);
            foreach (double v in p.ColorBalanceMid) balanceSum += Math.Abs(v);
            foreach (double v in p.ColorBalanceHigh) balanceSum += Math.Abs(v);
            if (balanceSum > 1e-6)
                image = XuImageOps.ApplyColorBalance(image, p.ColorBalanceShadow, p.ColorBalanceMid, p.ColorBalanceHigh);
            if (p.SplitToneEnabled)                                   // 分离色调
                image = XuImageOps.ApplySplitTone(image, p.SplitShadowHue, p.SplitShadowSat, p.SplitHighlightHue, p.SplitHighlightSat, p.SplitBalance);
            // 细节层。
            if (Math.Abs(p.Dehaze) > 1e-6) image = XuImageOps.Dehaze(image, p.Dehaze); // 去雾
            if (Math.Abs(p.Clarity) > 1e-6) image = XuImageOps.Clarity(image, p.Clarity, Math.Max(3, Math.Min(image.Width, image.Height) / 60)); // 清晰度
            if (Math.Abs(p.Texture) > 1e-6) image = XuImageOps.UnsharpMask(image, 1.2, p.Texture / 100.0, 0); // 纹理
            if (p.SharpenAmount > 0) image = XuImageOps.UnsharpMask(image, p.SharpenRadius, p.SharpenAmount / 100.0 * 1.5, p.SharpenThreshold); // 锐化
            if (p.DenoiseLuma > 0 || p.DenoiseChroma > 0) image = XuImageOps.Denoise(image, p.DenoiseLuma, p.DenoiseChroma); // 降噪
            if (p.VignetteEnabled) image = XuImageOps.Vignette(image, p.VignetteAmount, p.VignetteMidpoint, p.VignetteFeather); // 暗角
            return image;                                             // 返回
        }

        /// <summary>内置特效分发。</summary>
        public static XuBitmap ApplyEffects(XuBitmap source, XuParams p)
        {
            if (p.EffectType == XuEffectType.None) return source;     // 无特效
            double amount = XuMath.Clamp(p.EffectAmount, 0, 100) / 100.0; // 强度
            switch (p.EffectType)
            {
                case XuEffectType.Blur: return XuImageOps.GaussianBlur(source, Math.Max(0.5, p.EffectRadius * amount * 3.0)); // 高斯
                case XuEffectType.MotionBlur: return XuImageOps.MotionBlur(source, p.EffectAngle, (int)Math.Max(2.0, p.EffectRadius * amount * 4.0)); // 动感
                case XuEffectType.RadialBlur: return XuImageOps.RadialBlur(source, (int)p.EffectAmount); // 径向
                case XuEffectType.Pixelate: return XuImageOps.Pixelate(source, (int)Math.Max(2.0, p.PixelSize)); // 像素
                case XuEffectType.Posterize: return XuImageOps.Posterize(source, p.PosterizeLevels); // 色调分离
                case XuEffectType.PseudoColor: return XuImageOps.PseudoColor(source); // 伪彩
                case XuEffectType.Sobel: return p.SobelOverlay ? XuImageOps.SobelOverlay(source, p.ThresholdValue, 0.85) : XuImageOps.Sobel(source); // 边缘
                case XuEffectType.Threshold: return p.ThresholdAdaptive ? XuImageOps.ThresholdAdaptive(source, out _) : XuImageOps.ThresholdFixed(source, p.ThresholdValue); // 二值
                case XuEffectType.Emboss: return XuImageOps.Emboss(source); // 浮雕
                case XuEffectType.SoftGlow: return XuImageOps.SoftGlow(source, p.SoftGlowThreshold, p.EffectAmount, Math.Max(2.0, p.EffectRadius)); // 柔光
                case XuEffectType.Duotone: return XuImageOps.Duotone(source, p.DuotoneShadow, p.DuotoneHighlight); // 双色调
                case XuEffectType.Sketch: return XuImageOps.Sketch(source); // 素描
                case XuEffectType.Invert: return XuImageOps.Invert(source); // 反色
                default: return source;                                 // 其它
            }
        }

        /// <summary>视觉工具：灰度、均值、伽马、函数变换、人脸增强。</summary>
        public static XuBitmap ApplyCvTools(XuBitmap source, XuParams p, out Rectangle faceRect)
        {
            faceRect = Rectangle.Empty;                               // 人脸区域
            XuBitmap image = source;
            if (!p.CvEnabled) return image;                            // 未启用
            if (p.CvUseGray) image = XuImageOps.ToGrayscale(image, p.GrayWeightR, p.GrayWeightG, p.GrayWeightB); // 灰度
            if (p.MeanRadius > 0) image = XuImageOps.MeanFilter(image, p.MeanRadius); // 均值
            if (Math.Abs(p.CvGamma - 1) > 1e-6) image = XuImageOps.ApplyGamma(image, p.CvGamma); // 伽马
            switch (p.CvToneFunction)                                  // 函数变换
            {
                case XuToneFunction.Log: image = XuImageOps.ToneLog(image, Math.Max(0.01, p.CvToneParam / 100.0)); break;
                case XuToneFunction.Negative: image = XuImageOps.Invert(image); break;
                case XuToneFunction.ContrastStretch: image = XuImageOps.ContrastStretch(image, p.CvToneParam); break;
                case XuToneFunction.Posterize: image = XuImageOps.Posterize(image, Math.Max(2, p.CvToneParam / 10)); break;
                case XuToneFunction.PseudoColor: image = XuImageOps.PseudoColor(image); break;
            }
            if (p.FaceDetectEnabled || p.FaceEnhance)                  // 人脸
            {
                Rectangle face = DetectLargestFace(image);             // 检测
                faceRect = face;
                if (p.FaceEnhance && face.Width > 4 && face.Height > 4) // 增强
                {
                    XuBitmap region = image.Crop(face.X, face.Y, face.Width, face.Height); // 抠脸
                    region = XuImageOps.Denoise(region, 28, 18);       // 轻柔降噪
                    region = XuImageOps.SoftGlow(region, 45, 18, Math.Max(2.0, face.Width / 30.0)); // 柔光
                    DoubleBlend(image, region, face.X, face.Y, 0.85);  // 85% 混合
                }
            }
            return image;                                              // 返回
        }

        // 内部：把处理过的人脸区域按比例混回原图。
        private static void DoubleBlend(XuBitmap dst, XuBitmap patch, int ox, int oy, double opacity)
        {
            int w = dst.Width;
            Parallel.For(0, patch.Height, y =>
            {
                int ty = oy + y;
                if (ty < 0 || ty >= dst.Height) return;
                for (int x = 0; x < patch.Width; x++)
                {
                    int tx = ox + x;
                    if (tx < 0 || tx >= dst.Width) continue;
                    int pp = patch.Pixels[y * patch.Width + x], dp = dst.Pixels[ty * w + tx];
                    int r = (int)(((pp >> 16) & 0xFF) * opacity + ((dp >> 16) & 0xFF) * (1 - opacity));
                    int g = (int)(((pp >> 8) & 0xFF) * opacity + ((dp >> 8) & 0xFF) * (1 - opacity));
                    int b = (int)((pp & 0xFF) * opacity + (dp & 0xFF) * (1 - opacity));
                    dst.Pixels[ty * w + tx] = XuMath.Argb((dp >> 24) & 0xFF, r, g, b);
                }
            });
        }

        /// <summary>
        /// 纯手写人脸定位：缩小图 → 肤色掩膜 → 连通域 → 按面积与长宽比打分。
        /// 不追求识别率，只求在常见人像上稳定给出一个可信区域。
        /// </summary>
        public static Rectangle DetectLargestFace(XuBitmap image)
        {
            int sw = Math.Min(160, image.Width), sh = Math.Min(160, image.Height); // 缩略尺寸
            XuBitmap small = image.Resample(sw, sh);                    // 缩小
            bool[] mask = new bool[sw * sh];                            // 肤色掩膜
            for (int y = 0; y < sh; y++)
                for (int x = 0; x < sw; x++)
                {
                    int p = small.Pixels[y * sw + x];
                    double r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
                    // 经典 YCbCr 肤色范围，光照鲁棒性尚可。
                    double cb = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b;
                    double cr = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b;
                    mask[y * sw + x] = cb >= 77 && cb <= 127 && cr >= 133 && cr <= 173 && r > 60 && g > 30; // 肤色
                }
            bool[] visited = new bool[sw * sh];                         // 访问标记
            int bestArea = 0; int bx = 0, by = 0, bw = 0, bh = 0;       // 最佳框
            Queue<int> queue = new Queue<int>();                        // BFS 队列
            for (int i = 0; i < mask.Length; i++)
            {
                if (!mask[i] || visited[i]) continue;                   // 跳过
                queue.Clear(); queue.Enqueue(i); visited[i] = true;     // 起点
                int minX = sw, minY = sh, maxX = 0, maxY = 0, area = 0; // 统计
                while (queue.Count > 0)
                {
                    int cur = queue.Dequeue(); int cx = cur % sw, cy = cur / sw; // 坐标
                    area++; minX = Math.Min(minX, cx); maxX = Math.Max(maxX, cx); // 更新
                    minY = Math.Min(minY, cy); maxY = Math.Max(maxY, cy);
                    for (int dy = -1; dy <= 1; dy++)                    // 8 邻域
                        for (int dx = -1; dx <= 1; dx++)
                        {
                            int nx = cx + dx, ny = cy + dy;             // 邻域坐标
                            if (nx < 0 || ny < 0 || nx >= sw || ny >= sh) continue;
                            int ni = ny * sw + nx;
                            if (mask[ni] && !visited[ni]) { visited[ni] = true; queue.Enqueue(ni); } // 入队
                        }
                }
                int ww = maxX - minX + 1, hh = maxY - minY + 1;         // 长宽
                double aspect = (double)ww / Math.Max(1, hh);           // 长宽比
                // 人脸大致是 0.6~1.0 的长宽比，面积越大越可信。
                if (area > bestArea && area > 40 && aspect > 0.45 && aspect < 1.3 && hh >= ww * 0.7)
                {
                    bestArea = area; bx = minX; by = minY; bw = ww; bh = hh;
                }
            }
            if (bestArea == 0) return Rectangle.Empty;                  // 没找到
            // 放大回原图坐标，并适度扩边。
            int scaleX = image.Width / sw, scaleY = image.Height / sh;
            int fx = bx * scaleX, fy = by * scaleY, fw = bw * scaleX, fh = bh * scaleY;
            fx = XuMath.ClampInt(fx - fw / 10, 0, image.Width - 1);
            fy = XuMath.ClampInt(fy - fh / 10, 0, image.Height - 1);
            fw = XuMath.ClampInt(fw + fw / 5, 1, image.Width - fx);
            fh = XuMath.ClampInt(fh + fh / 5, 1, image.Height - fy);
            return new Rectangle(fx, fy, fw, fh);                       // 返回
        }

        /// <summary>水印：文字或图片，九宫格/平铺，旋转、边距、透明度。</summary>
        public static XuBitmap ApplyWatermark(XuBitmap source, XuParams p)
        {
            if (!p.WmEnabled) return source;                            // 未启用
            bool hasText = !string.IsNullOrWhiteSpace(p.WmText);       // 有文字
            XuBitmap wmImage = null;                                    // 图片水印
            if (!string.IsNullOrEmpty(p.WmImagePath) && File.Exists(p.WmImagePath))
            {
                try { wmImage = XuBitmap.FromFile(p.WmImagePath); } catch { wmImage = null; } // 读取
            }
            if (!hasText && wmImage == null) return source;             // 没内容
            int w = source.Width, h = source.Height;                    // 尺寸
            int shortEdge = Math.Max(1, Math.Min(w, h));                // 短边
            int margin = (int)(p.WmMargin / 100.0 * shortEdge);         // 边距
            double opacity = XuMath.Clamp(p.WmOpacity / 100.0, 0, 1);   // 不透明度
            Bitmap bmp = source.ToBitmap();                              // 转 GDI+
            using (Graphics g = Graphics.FromImage(bmp))                 // 画笔
            {
                g.SmoothingMode = SmoothingMode.AntiAlias;               // 抗锯齿
                g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit; // 文字抗锯齿
                if (hasText)                                             // 文字水印
                {
                    float pixel = Math.Max(6, (float)(shortEdge * p.WmSize / 100.0)); // 字号
                    using Font font = new Font(p.WmFontFamily, pixel, FontStyle.Bold, GraphicsUnit.Pixel); // 字体
                    int alpha = XuMath.ClampInt((int)(255 * opacity * (((p.WmColor >> 24) & 0xFF) / 255.0)), 0, 255); // alpha
                    Color color = Color.FromArgb(alpha, (p.WmColor >> 16) & 0xFF, (p.WmColor >> 8) & 0xFF, p.WmColor & 0xFF); // 颜色
                    using SolidBrush brush = new SolidBrush(color);       // 刷子
                    SizeF ts = g.MeasureString(p.WmText, font);           // 文字尺寸
                    if (p.WmTile)                                         // 平铺
                    {
                        int stepX = (int)ts.Width + shortEdge / 18;        // 水平间距
                        int stepY = (int)(ts.Height * 3);                  // 垂直间距
                        int span = (int)Math.Sqrt((double)w * w + (double)h * h); // 对角线
                        GraphicsState state = g.Save();                    // 保存状态
                        g.TranslateTransform(w / 2f, h / 2f);              // 移中心
                        g.RotateTransform((float)p.WmRotation);            // 旋转
                        for (int y = -span; y <= span; y += stepY)         // 逐行
                            for (int x = -span; x <= span; x += stepX)     // 逐列
                                g.DrawString(p.WmText, font, brush, x, y);  // 绘制
                        g.Restore(state);                                  // 恢复
                    }
                    else                                                   // 单点
                    {
                        int x = margin, y = margin;                        // 初始左上
                        int pos = (int)p.WmPosition;                       // 位置
                        if (pos == 1 || pos == 4 || pos == 7) x = (int)((w - ts.Width) / 2); // 居中
                        else if (pos == 2 || pos == 5 || pos == 8) x = (int)(w - ts.Width - margin); // 靠右
                        if (pos == 3 || pos == 4 || pos == 5) y = (int)((h - ts.Height) / 2); // 垂直居中
                        else if (pos == 6 || pos == 7 || pos == 8) y = (int)(h - ts.Height - margin); // 靠下
                        GraphicsState state = g.Save();                    // 保存
                        g.TranslateTransform(x + ts.Width / 2f, y + ts.Height / 2f); // 移到文字中心
                        g.RotateTransform((float)p.WmRotation);            // 旋转
                        g.DrawString(p.WmText, font, brush, -ts.Width / 2f, -ts.Height / 2f); // 绘制
                        g.Restore(state);                                  // 恢复
                    }
                }
                if (wmImage != null)                                       // 图片水印
                {
                    int targetW = Math.Max(8, (int)(w * p.WmImageScale / 100.0)); // 目标宽
                    int targetH = Math.Max(1, (int)((double)wmImage.Height * targetW / wmImage.Width)); // 目标高
                    XuBitmap scaled = wmImage.Resample(targetW, targetH);   // 缩放
                    using Bitmap wmBmp = scaled.ToBitmap();                 // 转 GDI+
                    int x = margin, y = margin;                            // 位置
                    int pos = (int)p.WmPosition;                           // 枚举
                    if (pos == 1 || pos == 4 || pos == 7) x = (w - targetW) / 2; // 居中
                    else if (pos == 2 || pos == 5 || pos == 8) x = w - targetW - margin; // 靠右
                    if (pos == 3 || pos == 4 || pos == 5) y = (h - targetH) / 2; // 垂直居中
                    else if (pos == 6 || pos == 7 || pos == 8) y = h - targetH - margin; // 靠下
                    // 用颜色矩阵做透明度。
                    ColorMatrix cm = new ColorMatrix { Matrix33 = (float)opacity };
                    using ImageAttributes attr = new ImageAttributes();
                    attr.SetColorMatrix(cm);
                    g.DrawImage(wmBmp, new Rectangle(x, y, targetW, targetH), 0, 0, targetW, targetH, GraphicsUnit.Pixel, attr); // 绘制
                }
            }
            XuBitmap result = XuBitmap.FromBitmap(bmp);                    // 转回数组
            bmp.Dispose();                                                 // 释放 GDI+
            return result;                                                 // 返回
        }

        /// <summary>完整流水线（预览与导出共用）。</summary>
        public static XuBitmap RenderPipeline(XuBitmap source, XuParams p, bool preview, out Rectangle faceRect)
        {
            faceRect = Rectangle.Empty;                                  // 初始化
            XuBitmap image = ApplyGeometry(source, p);                   // 1 几何
            image = ApplyAdjustments(image, p);                          // 2 明暗/胶片/颜色/细节
            image = ApplyEffects(image, p);                              // 3 特效
            image = ApplyCvTools(image, p, out faceRect);                // 4 视觉工具
            if (p.GrainEnabled)                                          // 5 颗粒
                image = XuImageOps.FilmGrain(image, p.GrainAmount, p.GrainSize, p.GrainRoughness, p.GrainColor);
            image = ApplyWatermark(image, p);                            // 6 水印
            if (!string.IsNullOrEmpty(p.ColorSpace) && !p.ColorSpace.Equals("sRGB", StringComparison.OrdinalIgnoreCase))
                image = XuImageOps.ConvertColorSpace(image, p.ColorSpace); // 7 色彩空间
            if (p.ResizeEnabled)                                         // 8 缩放
            {
                int tw = p.ResizeWidth, th = p.ResizeHeight;            // 目标
                if (p.ResizeKeepAspect)
                {
                    if (tw > 0 && th <= 0) th = (int)((double)image.Height * tw / image.Width); // 按宽算高
                    else if (th > 0 && tw <= 0) tw = (int)((double)image.Width * th / image.Height); // 按高算宽
                    else if (tw > 0 && th > 0) th = (int)((double)image.Height * tw / image.Width); // 以宽为准
                }
                if (tw > 0 || th > 0)
                {
                    if (tw <= 0) tw = image.Width;
                    if (th <= 0) th = image.Height;
                    image = image.Resample(tw, th);                     // 缩放
                }
            }
            return image;                                               // 返回
        }

        /// <summary>导出 33³ .cube LUT：只烘焙逐像素色彩变换，不烘焙空间效果。</summary>
        public static bool ExportCubeLut(XuParams p, string path, int size, out string error)
        {
            error = null;
            int n = XuMath.ClampInt(size, 2, 64);                       // LUT 边长
            XuBitmap grid = new XuBitmap(n * n, n);                     // 网格图
            for (int b = 0; b < n; b++)
                for (int gg = 0; gg < n; gg++)
                    for (int r = 0; r < n; r++)
                    {
                        int vr = (int)Math.Round(255.0 * r / (n - 1));   // 红
                        int vg = (int)Math.Round(255.0 * gg / (n - 1));  // 绿
                        int vb = (int)Math.Round(255.0 * b / (n - 1));   // 蓝
                        grid.Pixels[gg * (n * n) + b * n + r] = XuMath.Argb(255, vr, vg, vb); // 写入
                    }
            XuParams q = p.Clone();                                     // 只保留逐像素参数
            q.QuarterTurns = 0; q.Straighten = 0; q.FlipH = false; q.FlipV = false; q.CropEnabled = false;
            q.ResizeEnabled = false; q.GrainEnabled = false; q.HalationEnabled = false; q.GlareEnabled = false;
            q.DiffusionEnabled = false; q.ContrastMaskEnabled = false; q.SceneLatitudeEnabled = false;
            q.VignetteEnabled = false; q.LensBlur = 0; q.SharpenAmount = 0; q.DenoiseLuma = 0; q.DenoiseChroma = 0;
            q.Clarity = 0; q.Texture = 0; q.Dehaze = 0; q.WmEnabled = false; q.EffectType = XuEffectType.None;
            q.CvEnabled = false; q.ColorSpace = "sRGB";
            XuBitmap rendered = RenderPipeline(grid, q, false, out _);  // 跑管线
            try
            {
                StringBuilder sb = new StringBuilder();                 // 文本
                sb.AppendLine("TITLE \"XuVision Studio LUT\"");         // 标题
                sb.AppendLine("LUT_3D_SIZE " + n);                      // 尺寸
                sb.AppendLine("DOMAIN_MIN 0.0 0.0 0.0");                // 输入范围
                sb.AppendLine("DOMAIN_MAX 1.0 1.0 1.0");                // 输入范围
                for (int b = 0; b < n; b++)
                    for (int gg = 0; gg < n; gg++)
                        for (int r = 0; r < n; r++)
                        {
                            int pix = rendered.Pixels[gg * (n * n) + b * n + r]; // 结果
                            sb.AppendLine(((pix >> 16 & 0xFF) / 255.0).ToString("F6") + " " +
                                          ((pix >> 8 & 0xFF) / 255.0).ToString("F6") + " " +
                                          ((pix & 0xFF) / 255.0).ToString("F6")); // 红变化最快
                        }
                File.WriteAllText(path, sb.ToString());                 // 写文件
                return true;
            }
            catch (Exception ex) { error = ex.Message; return false; }
        }

        /// <summary>手写 16 位未压缩 RGB TIFF（小端），保证导出不依赖第三方库。</summary>
        public static void SaveTiff16(XuBitmap image, string path)
        {
            int w = image.Width, h = image.Height;                      // 尺寸
            int dataSize = w * h * 3 * 2;                               // 数据字节数
            int entries = 11;                                           // IFD 条目数
            int ifdOffset = 8;                                          // IFD 偏移
            int extraOffset = ifdOffset + 2 + entries * 12 + 4;         // 附加数据起点
            int bitsOffset = extraOffset;                               // BitsPerSample 数组位置（6 字节）
            int stripOffset = bitsOffset + 6;                           // 像素数据起点
            using FileStream fs = new FileStream(path, FileMode.Create, FileAccess.Write); // 文件
            using BinaryWriter bw = new BinaryWriter(fs);               // 二进制写
            bw.Write((byte)'I'); bw.Write((byte)'I');                   // 小端标记
            bw.Write((ushort)42);                                       // TIFF 魔数
            bw.Write((uint)ifdOffset);                                  // IFD 偏移
            bw.Write((ushort)entries);                                  // 条目数
            // 小工具：写一个 IFD 条目（tag, type, count, value）。
            void Entry(ushort tag, ushort type, uint count, uint value)
            {
                bw.Write(tag); bw.Write(type); bw.Write(count); bw.Write(value);
            }
            Entry(256, 4, 1, (uint)w);                                  // 宽
            Entry(257, 4, 1, (uint)h);                                  // 高
            Entry(258, 3, 3, (uint)bitsOffset);                         // 每样本位数（3 个 SHORT）
            Entry(259, 3, 1, 1);                                        // 不压缩
            Entry(262, 3, 1, 2);                                        // RGB
            Entry(273, 4, 1, (uint)stripOffset);                        // 数据偏移
            Entry(277, 3, 1, 3);                                        // 三样本
            Entry(278, 4, 1, (uint)h);                                  // 每带行数
            Entry(279, 4, 1, (uint)dataSize);                           // 数据字节数
            Entry(284, 3, 1, 1);                                        // 平面配置
            Entry(274, 3, 1, 1);                                        // 方向：正常
            bw.Write((uint)0);                                          // 下一个 IFD
            bw.Write((ushort)16); bw.Write((ushort)16); bw.Write((ushort)16); // BitsPerSample
            for (int y = 0; y < h; y++)                                 // 逐行写像素
                for (int x = 0; x < w; x++)
                {
                    int p = image.Pixels[y * w + x];                    // 像素
                    // 8 位扩展成 16 位：v*257 恰好把 0..255 映射到 0..65535。
                    bw.Write((ushort)(((p >> 16) & 0xFF) * 257));       // 红
                    bw.Write((ushort)(((p >> 8) & 0xFF) * 257));        // 绿
                    bw.Write((ushort)((p & 0xFF) * 257));               // 蓝
                }
        }

        /// <summary>按模板生成导出文件名。</summary>
        public static string BuildExportFileName(string pattern, string sourcePath, XuParams p, int index)
        {
            string name = Path.GetFileNameWithoutExtension(sourcePath); // 原文件名
            XuFilmProfile film = XuFilm.FindFilm(p.FilmStock);          // 胶片
            XuPrintProfile paper = XuFilm.FindPrint(p.PrintStock);      // 相纸
            string result = pattern ?? "%name%";                        // 模板
            result = result.Replace("%name%", name);                    // 原名
            result = result.Replace("%film%", film != null ? film.Id : "none"); // 胶片
            result = result.Replace("%paper%", paper != null ? paper.Id : "none"); // 相纸
            result = result.Replace("%date%", DateTime.Now.ToString("yyyyMMdd")); // 日期
            result = result.Replace("%time%", DateTime.Now.ToString("HHmmss"));   // 时间
            result = result.Replace("%index%", index.ToString("D4"));             // 序号
            return result;                                                        // 返回
        }
    }
}
