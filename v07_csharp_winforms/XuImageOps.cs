// =============================================================================
// XuImageOps.cs —— 手写像素算子库（C# 版）
// 作者：徐某
// 说明：本文件的每个算法都是徐某照着原作逐行翻译的，没有调用 OpenCV；
//       大循环用 Parallel.For 按行并行，循环体保持简单，方便 CPU 预取。
//       所有函数输入输出都是 XuBitmap，内部按 0xAARRGGBB 处理。
// =============================================================================
using System;                                   // 基础
using System.Threading.Tasks;                   // Parallel
using System.Collections.Generic;               // List

namespace XuVision                            // 命名空间
{
    /// <summary>直方图数据：RGB + 亮度四条 256 桶曲线。</summary>
    public class XuHistogram
    {
        /// <summary>红通道计数。</summary>
        public int[] Red = new int[256];
        /// <summary>绿通道计数。</summary>
        public int[] Green = new int[256];
        /// <summary>蓝通道计数。</summary>
        public int[] Blue = new int[256];
        /// <summary>亮度计数。</summary>
        public int[] Luma = new int[256];
        /// <summary>最大计数，用于绘图归一化。</summary>
        public int MaxCount = 1;
    }

    /// <summary>徐某的像素算子集合。</summary>
    public static class XuImageOps
    {
        // ---------------------------------------------------------------------
        // 基础工具
        // ---------------------------------------------------------------------

        /// <summary>取三个通道的 Rec.709 亮度（0..255）。</summary>
        private static double Luma(int p) { return XuMath.Luma709((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF); }

        /// <summary>应用三条 256 项通道 LUT（一次遍历完成三通道映射）。</summary>
        public static XuBitmap ApplyChannelLuts(XuBitmap src, int[] lr, int[] lg, int[] lb)
        {
            XuBitmap dst = src.Clone();                      // 复制，保留 alpha
            int w = src.Width;                              // 宽
            Parallel.For(0, src.Height, y =>                // 逐行并行
            {
                int row = y * w;                            // 行起点
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];            // 原像素
                    int a = (p >> 24) & 0xFF;               // 透明
                    dst.Pixels[row + x] = XuMath.Argb(a, lr[(p >> 16) & 0xFF], lg[(p >> 8) & 0xFF], lb[p & 0xFF]); // 查表
                }
            });
            return dst;                                      // 返回
        }

        /// <summary>曝光补偿：在线性光空间乘 2^EV，再编码回 sRGB。</summary>
        public static XuBitmap ApplyExposure(XuBitmap src, double ev)
        {
            if (Math.Abs(ev) < 1e-6) return src.Clone();    // 无需处理
            double gain = Math.Pow(2.0, ev);                // 线性增益
            int[] lut = new int[256];                       // 单通道表
            for (int i = 0; i < 256; i++)                   // 构建
                lut[i] = XuMath.UnitToByte(XuMath.LinearToSrgb(XuMath.SrgbToLinear(i / 255.0) * gain)); // 物理正确
            return ApplyChannelLuts(src, lut, lut, lut);    // 应用
        }

        /// <summary>亮度/对比度：围绕 0.5 中灰线性拉伸，再叠加亮度偏移。</summary>
        public static XuBitmap ApplyBrightnessContrast(XuBitmap src, double brightness, double contrast)
        {
            double b = brightness / 100.0;                  // 亮度归一
            double c = 1.0 + contrast / 100.0;              // 对比系数
            int[] lut = new int[256];                       // 表
            for (int i = 0; i < 256; i++)                   // 构建
            {
                double v = i / 255.0;                       // 归一
                v = (v - 0.5) * c + 0.5 + b * 0.5;          // 公式
                lut[i] = XuMath.UnitToByte(v);              // 转字节
            }
            return ApplyChannelLuts(src, lut, lut, lut);    // 应用
        }

        /// <summary>高光/阴影恢复：按亮度掩膜分别加/减。</summary>
        public static XuBitmap ApplyHighlightsShadows(XuBitmap src, double highlights, double shadows)
        {
            if (Math.Abs(highlights) < 1e-6 && Math.Abs(shadows) < 1e-6) return src.Clone(); // 无需
            XuBitmap dst = src.Clone();                     // 结果
            double hi = highlights / 100.0;                 // 高光系数
            double sh = shadows / 100.0;                    // 阴影系数
            int w = src.Width;                              // 宽
            Parallel.For(0, src.Height, y =>                // 并行
            {
                int row = y * w;                            // 行
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];            // 像素
                    double r = ((p >> 16) & 0xFF) / 255.0;  // 红
                    double g = ((p >> 8) & 0xFF) / 255.0;   // 绿
                    double bl = (p & 0xFF) / 255.0;         // 蓝
                    double luma = XuMath.Luma709f(r, g, bl); // 亮度
                    double delta = hi * luma * luma * 0.45 + sh * (1 - luma) * (1 - luma) * 0.45; // 增量
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte(r + delta), XuMath.UnitToByte(g + delta), XuMath.UnitToByte(bl + delta)); // 写入
                }
            });
            return dst;                                     // 返回
        }

        /// <summary>白平衡：以 6500K 为基准算三通道增益，叠加色调与微调。</summary>
        public static XuBitmap ApplyWhiteBalance(XuBitmap src, double temperature, double tint, double sR, double sG, double sB)
        {
            XuMath.KelvinToRgb(6500.0, out double baseR, out double baseG, out double baseB); // 基准白点
            XuMath.KelvinToRgb(temperature, out double tR, out double tG, out double tB);     // 目标白点
            double gainR = tR > 1e-4 ? baseR / tR : 4.0;  // 红增益
            double gainG = tG > 1e-4 ? baseG / tG : 4.0;  // 绿增益
            double gainB = tB > 1e-4 ? baseB / tB : 4.0;  // 蓝增益
            gainG *= 1.0 / (1.0 + tint / 200.0);          // 色调：正=洋红
            gainR *= Math.Exp(sR / 100.0);                // 红微调
            gainG *= Math.Exp(sG / 100.0);                // 绿微调
            gainB *= Math.Exp(sB / 100.0);                // 蓝微调
            gainR = XuMath.Clamp(gainR, 0.2, 5.0);        // 限制
            gainG = XuMath.Clamp(gainG, 0.2, 5.0);        // 限制
            gainB = XuMath.Clamp(gainB, 0.2, 5.0);        // 限制
            XuBitmap dst = src.Clone();                   // 结果
            int w = src.Width;                            // 宽
            Parallel.For(0, src.Height, y =>              // 并行
            {
                int row = y * w;                          // 行
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];          // 像素
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte(((p >> 16) & 0xFF) / 255.0 * gainR),
                        XuMath.UnitToByte(((p >> 8) & 0xFF) / 255.0 * gainG),
                        XuMath.UnitToByte((p & 0xFF) / 255.0 * gainB)); // 三通道乘增益
                }
            });
            return dst;                                   // 返回
        }

        /// <summary>饱和度/自然饱和度/色相偏移：低饱和区域自然饱和度增强更多。</summary>
        public static XuBitmap ApplyColorAdjust(XuBitmap src, double saturation, double vibrance, double hueShift)
        {
            if (Math.Abs(saturation) < 1e-6 && Math.Abs(vibrance) < 1e-6 && Math.Abs(hueShift) < 1e-6) return src.Clone(); // 无需
            XuBitmap dst = src.Clone();                   // 结果
            double satFactor = 1.0 + saturation / 100.0;  // 饱和系数
            double vibFactor = vibrance / 100.0;          // 自然饱和系数
            bool doHue = Math.Abs(hueShift) > 1e-6;       // 是否转 HSV
            int w = src.Width;                            // 宽
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;                          // 行
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];          // 像素
                    double r = ((p >> 16) & 0xFF) / 255.0;// 红
                    double g = ((p >> 8) & 0xFF) / 255.0; // 绿
                    double b = (p & 0xFF) / 255.0;        // 蓝
                    if (doHue)                            // 色相旋转
                    {
                        XuMath.RgbToHsv(r, g, b, out double h, out double s, out double v); // 转 HSV
                        h = (h + hueShift + 360.0) % 360.0; // 旋转
                        XuMath.HsvToRgb(h, s, v, out r, out g, out b); // 转回
                    }
                    double luma = XuMath.Luma709f(r, g, b); // 亮度
                    r = XuMath.Lerp(luma, r, satFactor);  // 饱和
                    g = XuMath.Lerp(luma, g, satFactor);  // 饱和
                    b = XuMath.Lerp(luma, b, satFactor);  // 饱和
                    double maxC = Math.Max(r, Math.Max(g, b)); // 最大通道
                    double minC = Math.Min(r, Math.Min(g, b)); // 最小通道
                    double curSat = maxC <= 1e-6 ? 0 : (maxC - minC) / maxC; // 当前饱和
                    double vib = vibFactor * (1.0 - curSat) * 0.8; // 低饱和增强更多
                    r = XuMath.Lerp(luma, r, 1.0 + vib);  // 自然饱和
                    g = XuMath.Lerp(luma, g, 1.0 + vib);  // 自然饱和
                    b = XuMath.Lerp(luma, b, 1.0 + vib);  // 自然饱和
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF, XuMath.UnitToByte(r), XuMath.UnitToByte(g), XuMath.UnitToByte(b));
                }
            });
            return dst;                                   // 返回
        }

        /// <summary>伽马：f(x)=(x/255)^(1/gamma)。</summary>
        public static XuBitmap ApplyGamma(XuBitmap src, double gamma)
        {
            if (Math.Abs(gamma - 1.0) < 1e-6) return src.Clone(); // 无需
            int[] lut = new int[256];                     // 表
            double inv = 1.0 / Math.Max(0.01, gamma);     // 指数
            for (int i = 0; i < 256; i++) lut[i] = XuMath.UnitToByte(Math.Pow(i / 255.0, inv)); // 构建
            return ApplyChannelLuts(src, lut, lut, lut);  // 应用
        }

        /// <summary>灰度化：按三个整数权重加权平均（可为负权重）。</summary>
        public static XuBitmap ToGrayscale(XuBitmap src, int wr, int wg, int wb)
        {
            XuBitmap dst = src.Clone();                   // 结果
            int sum = Math.Max(1, Math.Abs(wr) + Math.Abs(wg) + Math.Abs(wb)); // 权重和
            int w = src.Width;                            // 宽
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;                          // 行
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];          // 像素
                    int gray = XuMath.ClampInt((((p >> 16) & 0xFF) * wr + ((p >> 8) & 0xFF) * wg + (p & 0xFF) * wb) / sum, 0, 255); // 加权
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF, gray, gray, gray); // 写灰度
                }
            });
            return dst;                                   // 返回
        }

        // ---------------------------------------------------------------------
        // 模糊族
        // ---------------------------------------------------------------------

        // 单通道盒式模糊：用行/列前缀和做到 O(1)/像素，徐某最得意的优化之一。
        private static int[] BlurPlane(int[] plane, int w, int h, int r)
        {
            int[] tmp = new int[plane.Length];            // 横向结果
            Parallel.For(0, h, y =>                       // 每行独立
            {
                int[] prefix = new int[w + 1];            // 行前缀和
                int row = y * w;                          // 行起点
                for (int x = 0; x < w; x++) prefix[x + 1] = prefix[x] + plane[row + x]; // 构建
                for (int x = 0; x < w; x++)
                {
                    int l = Math.Max(0, x - r);           // 左边界
                    int rr = Math.Min(w - 1, x + r);      // 右边界
                    tmp[row + x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 均值
                }
            });
            int[] outp = new int[plane.Length];           // 纵向结果
            Parallel.For(0, w, x =>                       // 每列独立
            {
                int[] prefix = new int[h + 1];            // 列前缀和
                for (int y = 0; y < h; y++) prefix[y + 1] = prefix[y] + tmp[y * w + x]; // 构建
                for (int y = 0; y < h; y++)
                {
                    int t = Math.Max(0, y - r);           // 上边界
                    int b = Math.Min(h - 1, y + r);       // 下边界
                    outp[y * w + x] = (prefix[b + 1] - prefix[t]) / (b - t + 1); // 均值
                }
            });
            return outp;                                  // 返回
        }

        /// <summary>盒式模糊（均值滤波），三个通道分别处理，保留 alpha。</summary>
        public static XuBitmap BoxBlur(XuBitmap src, int radius)
        {
            if (radius <= 0) return src.Clone();          // 半径非法
            int w = src.Width, h = src.Height;            // 尺寸
            int r = Math.Min(radius, Math.Max(1, Math.Max(w, h) / 2)); // 限幅
            XuBitmap dst = src.Clone();                   // 结果
            int n = w * h;                                // 像素数
            for (int ch = 0; ch < 3; ch++)                // 三个通道
            {
                int shift = ch == 0 ? 16 : ch == 1 ? 8 : 0; // 通道位偏移
                int[] plane = new int[n];                 // 单通道平面
                Parallel.For(0, h, y =>                   // 提取
                {
                    int row = y * w;
                    for (int x = 0; x < w; x++) plane[row + x] = (dst.Pixels[row + x] >> shift) & 0xFF;
                });
                int[] blurred = BlurPlane(plane, w, h, r); // 模糊
                Parallel.For(0, h, y =>                    // 写回
                {
                    int row = y * w;
                    for (int x = 0; x < w; x++)
                    {
                        int p = dst.Pixels[row + x];      // 原像素
                        int rr = ch == 0 ? blurred[row + x] : (p >> 16) & 0xFF; // 红
                        int gg = ch == 1 ? blurred[row + x] : (p >> 8) & 0xFF;  // 绿
                        int bb = ch == 2 ? blurred[row + x] : p & 0xFF;         // 蓝
                        dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF, rr, gg, bb); // 合成
                    }
                });
            }
            return dst;                                   // 返回
        }

        /// <summary>均值滤波：半径 0 不处理，否则就是盒式模糊。</summary>
        public static XuBitmap MeanFilter(XuBitmap src, int radius)
        {
            return radius <= 0 ? src.Clone() : BoxBlur(src, radius); // 复用
        }

        /// <summary>高斯模糊：三次盒式近似（σ 越大越平滑）。</summary>
        public static XuBitmap GaussianBlur(XuBitmap src, double sigma)
        {
            if (sigma <= 0.1) return src.Clone();         // 太小
            int r1 = Math.Max(1, (int)Math.Round(sigma * 0.75)); // 第一次半径
            int r2 = Math.Max(1, (int)Math.Round(sigma * 0.6));  // 第二次
            XuBitmap result = BoxBlur(src, r1);           // 第一次
            result = BoxBlur(result, r2);                 // 第二次
            result = BoxBlur(result, r1);                 // 第三次
            return result;                                // 返回
        }

        /// <summary>动感模糊：沿角度方向做线性卷积。</summary>
        public static XuBitmap MotionBlur(XuBitmap src, double angleDegrees, int length)
        {
            if (length <= 1) return src.Clone();           // 无需
            int w = src.Width, h = src.Height;             // 尺寸
            double rad = angleDegrees * XuMath.Deg2Rad;    // 转弧度
            double dx = Math.Cos(rad), dy = Math.Sin(rad); // 方向
            int half = Math.Max(1, length / 2);            // 半长
            XuBitmap dst = new XuBitmap(w, h);             // 输出
            Parallel.For(0, h, y =>
            {
                for (int x = 0; x < w; x++)
                {
                    double r = 0, g = 0, b = 0, a = 0;     // 累加器
                    for (int k = -half; k <= half; k++)    // 沿方向采样
                    {
                        int p = src.SampleBilinear(x + dx * k, y + dy * k); // 双线性
                        a += (p >> 24) & 0xFF; r += (p >> 16) & 0xFF; g += (p >> 8) & 0xFF; b += p & 0xFF;
                    }
                    double n = half * 2 + 1;               // 样本数
                    dst.Pixels[y * w + x] = XuMath.Argb((int)(a / n + 0.5), (int)(r / n + 0.5), (int)(g / n + 0.5), (int)(b / n + 0.5)); // 平均
                }
            });
            return dst;                                    // 返回
        }

        /// <summary>径向模糊：从中心向外缩放采样，产生速度感。</summary>
        public static XuBitmap RadialBlur(XuBitmap src, int strength)
        {
            if (strength <= 0) return src.Clone();         // 无需
            int w = src.Width, h = src.Height;             // 尺寸
            double cx = (w - 1) / 2.0, cy = (h - 1) / 2.0; // 中心
            int samples = Math.Min(24, Math.Max(4, strength)); // 采样数
            XuBitmap dst = new XuBitmap(w, h);             // 输出
            Parallel.For(0, h, y =>
            {
                for (int x = 0; x < w; x++)
                {
                    double r = 0, g = 0, b = 0, a = 0;     // 累加
                    for (int k = 0; k < samples; k++)      // 径向采样
                    {
                        double t = 1.0 - (double)k / samples * (strength / 100.0); // 缩放比例
                        int p = src.SampleBilinear(cx + (x - cx) * t, cy + (y - cy) * t); // 采样
                        a += (p >> 24) & 0xFF; r += (p >> 16) & 0xFF; g += (p >> 8) & 0xFF; b += p & 0xFF;
                    }
                    dst.Pixels[y * w + x] = XuMath.Argb((int)(a / samples + 0.5), (int)(r / samples + 0.5), (int)(g / samples + 0.5), (int)(b / samples + 0.5)); // 平均
                }
            });
            return dst;                                    // 返回
        }

        /// <summary>反锐化掩模：p + (p-blur)*amount，带最小差异阈值。</summary>
        public static XuBitmap UnsharpMask(XuBitmap src, double radius, double amount, double threshold)
        {
            if (Math.Abs(amount) <= 1e-6) return src.Clone(); // 无需
            XuBitmap blurred = GaussianBlur(src, Math.Max(0.3, radius)); // 模糊版
            XuBitmap dst = src.Clone();                    // 结果
            double thr = threshold * 2.55;                 // 阈值换算
            int w = src.Width;                             // 宽
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;                           // 行
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];           // 原
                    int bp = blurred.Pixels[row + x];      // 模糊
                    int dr = ((p >> 16) & 0xFF) - ((bp >> 16) & 0xFF); // 红差
                    int dg = ((p >> 8) & 0xFF) - ((bp >> 8) & 0xFF);   // 绿差
                    int db = (p & 0xFF) - (bp & 0xFF);                  // 蓝差
                    int maxDiff = Math.Max(Math.Abs(dr), Math.Max(Math.Abs(dg), Math.Abs(db))); // 最大差
                    if (maxDiff < thr) continue;           // 低于阈值不锐化
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.ClampInt((int)(((p >> 16) & 0xFF) + dr * amount), 0, 255),
                        XuMath.ClampInt((int)(((p >> 8) & 0xFF) + dg * amount), 0, 255),
                        XuMath.ClampInt((int)((p & 0xFF) + db * amount), 0, 255));
                }
            });
            return dst;                                    // 返回
        }

        /// <summary>边缘保留降噪：3×3 双边权重，随后可做色度降噪。</summary>
        public static XuBitmap Denoise(XuBitmap src, double luma, double chroma)
        {
            if (luma <= 0 && chroma <= 0) return src.Clone(); // 无需
            int w = src.Width, h = src.Height;                // 尺寸
            double sigma = Math.Max(1.0, luma / 100.0 * 55.0); // 相似度阈值
            XuBitmap tmp = new XuBitmap(w, h);                // 中间结果
            Parallel.For(0, h, y =>
            {
                for (int x = 0; x < w; x++)
                {
                    int center = src.Pixels[y * w + x];       // 中心像素
                    double sumR = 0, sumG = 0, sumB = 0, sumW = 0; // 加权
                    for (int dy = -1; dy <= 1; dy++)          // 3×3
                        for (int dx = -1; dx <= 1; dx++)
                        {
                            int p = src.Get(x + dx, y + dy);  // 邻域
                            double diff = Math.Abs(((p >> 16) & 0xFF) - ((center >> 16) & 0xFF))
                                        + Math.Abs(((p >> 8) & 0xFF) - ((center >> 8) & 0xFF))
                                        + Math.Abs((p & 0xFF) - (center & 0xFF)); // 颜色差
                            double weight = Math.Exp(-(diff * diff) / (2 * sigma * sigma + 1e-6)); // 高斯权重
                            sumR += ((p >> 16) & 0xFF) * weight; sumG += ((p >> 8) & 0xFF) * weight; sumB += (p & 0xFF) * weight; sumW += weight;
                        }
                    double keep = 1.0 - luma / 200.0;         // 保留中心比例
                    tmp.Pixels[y * w + x] = XuMath.Argb((center >> 24) & 0xFF,
                        XuMath.ClampInt((int)(((center >> 16) & 0xFF) * keep + sumR / sumW * (1 - keep)), 0, 255),
                        XuMath.ClampInt((int)(((center >> 8) & 0xFF) * keep + sumG / sumW * (1 - keep)), 0, 255),
                        XuMath.ClampInt((int)((center & 0xFF) * keep + sumB / sumW * (1 - keep)), 0, 255));
                }
            });
            if (chroma > 0)                                   // 色度降噪
            {
                XuBitmap blurred = BoxBlur(tmp, 1);           // 轻微模糊
                double mix = chroma / 100.0 * 0.7;            // 混合比例
                XuBitmap outBmp = tmp.Clone();                // 结果
                Parallel.For(0, h, y =>
                {
                    int row = y * w;
                    for (int x = 0; x < w; x++)
                    {
                        int p = tmp.Pixels[row + x];          // 原
                        int bp = blurred.Pixels[row + x];     // 模糊
                        double y0 = Luma(p), y1 = Luma(bp);   // 两个亮度
                        double dr = (((bp >> 16) & 0xFF) - y1) - (((p >> 16) & 0xFF) - y0); // 红色度差
                        double dg = (((bp >> 8) & 0xFF) - y1) - (((p >> 8) & 0xFF) - y0);   // 绿色度差
                        double db = ((bp & 0xFF) - y1) - ((p & 0xFF) - y0);                 // 蓝色度差
                        outBmp.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                            XuMath.ClampInt((int)(((p >> 16) & 0xFF) + dr * mix), 0, 255),
                            XuMath.ClampInt((int)(((p >> 8) & 0xFF) + dg * mix), 0, 255),
                            XuMath.ClampInt((int)((p & 0xFF) + db * mix), 0, 255));
                    }
                });
                return outBmp;                               // 返回
            }
            return tmp;                                      // 返回
        }

        /// <summary>清晰度/局部对比：大半径反锐化掩模。</summary>
        public static XuBitmap Clarity(XuBitmap src, double amount, int radius)
        {
            return Math.Abs(amount) < 1e-6 ? src.Clone() : UnsharpMask(src, Math.Max(2, radius), amount / 100.0 * 0.9, 0); // 复用
        }

        /// <summary>去雾：暗通道先验简化版；负值则加雾。</summary>
        public static XuBitmap Dehaze(XuBitmap src, double amount)
        {
            if (Math.Abs(amount) < 1e-6) return src.Clone(); // 无需
            int w = src.Width, h = src.Height;               // 尺寸
            int radius = Math.Max(2, Math.Min(w, h) / 40);   // 雾估计半径
            XuBitmap veil = BoxBlur(src, radius);            // 雾层
            double k = amount / 100.0;                       // 强度
            XuBitmap dst = src.Clone();                      // 结果
            if (k < 0)                                       // 加雾
            {
                double mix = Math.Min(1.0, -k) * 0.85;       // 混合比例
                Parallel.For(0, h, y =>
                {
                    int row = y * w;
                    for (int x = 0; x < w; x++)
                    {
                        int p = dst.Pixels[row + x];          // 原
                        int v = veil.Pixels[row + x];         // 雾
                        double tr = ((v >> 16) & 0xFF) * 0.55 + 245 * 0.45; // 目标雾色
                        double tg = ((v >> 8) & 0xFF) * 0.55 + 245 * 0.45;
                        double tb = (v & 0xFF) * 0.55 + 245 * 0.45;
                        dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                            XuMath.ClampInt((int)(((p >> 16) & 0xFF) * (1 - mix) + tr * mix), 0, 255),
                            XuMath.ClampInt((int)(((p >> 8) & 0xFF) * (1 - mix) + tg * mix), 0, 255),
                            XuMath.ClampInt((int)((p & 0xFF) * (1 - mix) + tb * mix), 0, 255));
                    }
                });
                return dst;                                   // 返回
            }
            Parallel.For(0, h, y =>                           // 去雾
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];              // 原
                    int v = veil.Pixels[row + x];             // 雾
                    int dark = Math.Min((v >> 16) & 0xFF, Math.Min((v >> 8) & 0xFF, v & 0xFF)); // 暗通道
                    double t = XuMath.Clamp(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0); // 透射率
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte((((p >> 16) & 0xFF) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15),
                        XuMath.UnitToByte((((p >> 8) & 0xFF) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15),
                        XuMath.UnitToByte(((p & 0xFF) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15));
                }
            });
            return dst;                                       // 返回
        }

        // ---------------------------------------------------------------------
        // 卷积/边缘/阈值
        // ---------------------------------------------------------------------

        /// <summary>3×3 卷积；grayResult 表示输出灰度。</summary>
        public static XuBitmap Convolve3x3(XuBitmap src, double[] kernel, double bias, bool grayResult)
        {
            int w = src.Width, h = src.Height;               // 尺寸
            XuBitmap dst = new XuBitmap(w, h);               // 输出
            Parallel.For(0, h, y =>
            {
                for (int x = 0; x < w; x++)
                {
                    double sumR = 0, sumG = 0, sumB = 0;     // 累加
                    for (int ky = -1; ky <= 1; ky++)
                        for (int kx = -1; kx <= 1; kx++)
                        {
                            int p = src.Get(x + kx, y + ky); // 邻域
                            double k = kernel[(ky + 1) * 3 + (kx + 1)]; // 系数
                            sumR += ((p >> 16) & 0xFF) * k; sumG += ((p >> 8) & 0xFF) * k; sumB += (p & 0xFF) * k;
                        }
                    int alpha = (src.Pixels[y * w + x] >> 24) & 0xFF; // alpha
                    if (grayResult)                          // 灰度输出
                    {
                        int g = XuMath.ClampInt((int)((sumR + sumG + sumB) / 3.0 + bias + 0.5), 0, 255);
                        dst.Pixels[y * w + x] = XuMath.Argb(alpha, g, g, g);
                    }
                    else                                     // 彩色输出
                    {
                        dst.Pixels[y * w + x] = XuMath.Argb(alpha,
                            XuMath.ClampInt((int)(sumR + bias + 0.5), 0, 255),
                            XuMath.ClampInt((int)(sumG + bias + 0.5), 0, 255),
                            XuMath.ClampInt((int)(sumB + bias + 0.5), 0, 255));
                    }
                }
            });
            return dst;                                      // 返回
        }

        /// <summary>Sobel 边缘强度图（灰度）。</summary>
        public static XuBitmap Sobel(XuBitmap src)
        {
            XuBitmap gray = ToGrayscale(src, 1, 1, 1);       // 先灰度
            int w = src.Width, h = src.Height;               // 尺寸
            XuBitmap dst = new XuBitmap(w, h);               // 输出
            int[] kx = { -1, 0, 1, -2, 0, 2, -1, 0, 1 };     // 横向核
            int[] ky = { -1, -2, -1, 0, 0, 0, 1, 2, 1 };     // 纵向核
            Parallel.For(0, h, y =>
            {
                for (int x = 0; x < w; x++)
                {
                    int gx = 0, gy = 0;                      // 梯度
                    for (int j = -1; j <= 1; j++)
                        for (int i = -1; i <= 1; i++)
                        {
                            int v = (gray.Get(x + i, y + j) >> 16) & 0xFF; // 灰度值
                            int idx = (j + 1) * 3 + (i + 1); // 核下标
                            gx += v * kx[idx]; gy += v * ky[idx];
                        }
                    int mag = XuMath.ClampInt((int)Math.Sqrt(gx * gx + gy * gy), 0, 255); // 幅值
                    dst.Pixels[y * w + x] = XuMath.Argb(255, mag, mag, mag);
                }
            });
            return dst;                                      // 返回
        }

        /// <summary>把红色边缘叠加到彩图。</summary>
        public static XuBitmap SobelOverlay(XuBitmap src, int threshold, double opacity)
        {
            XuBitmap edges = Sobel(src);                     // 边缘图
            XuBitmap dst = src.Clone();                      // 结果
            double a = XuMath.Clamp(opacity, 0, 1);          // 不透明度
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int e = (edges.Pixels[row + x] >> 16) & 0xFF; // 边缘强度
                    if (e < threshold) continue;                  // 低于阈值跳过
                    int p = dst.Pixels[row + x];                  // 原像素
                    int r = XuMath.ClampInt((int)(((p >> 16) & 0xFF) * (1 - a) + 255 * a), 0, 255); // 红
                    int g = XuMath.ClampInt((int)(((p >> 8) & 0xFF) * (1 - a) * 0.6 + ((p >> 8) & 0xFF) * 0.4), 0, 255); // 压绿
                    int b = XuMath.ClampInt((int)((p & 0xFF) * (1 - a) * 0.6 + (p & 0xFF) * 0.4), 0, 255); // 压蓝
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF, r, g, b);
                }
            });
            return dst;                                       // 返回
        }

        /// <summary>固定阈值二值化（先灰度）。</summary>
        public static XuBitmap ThresholdFixed(XuBitmap src, int threshold)
        {
            XuBitmap gray = ToGrayscale(src, 1, 1, 1);        // 灰度
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = gray.Pixels[row + x];             // 像素
                    int v = ((p >> 16) & 0xFF) > threshold ? 255 : 0; // 二值
                    gray.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF, v, v, v);
                }
            });
            return gray;                                     // 返回
        }

        /// <summary>自适应阈值：隔点采样求平均亮度作为阈值。</summary>
        public static XuBitmap ThresholdAdaptive(XuBitmap src, out int usedThreshold)
        {
            XuBitmap gray = ToGrayscale(src, 1, 1, 1);        // 灰度
            long sum = 0; int count = 0;                     // 累加
            for (int y = 0; y < gray.Height; y += 2)          // 隔行
                for (int x = 0; x < gray.Width; x += 2)       // 隔列
                {
                    sum += (gray.Pixels[y * gray.Width + x] >> 16) & 0xFF; // 累加
                    count++;
                }
            usedThreshold = count > 0 ? (int)(sum / count) : 128; // 平均
            return ThresholdFixed(gray, usedThreshold);       // 复用
        }

        /// <summary>色调分离：把 256 级压成 levels 级。</summary>
        public static XuBitmap Posterize(XuBitmap src, int levels)
        {
            int n = XuMath.ClampInt(levels, 2, 32);           // 级数
            int[] lut = new int[256];                         // 表
            for (int i = 0; i < 256; i++)
            {
                int level = (int)Math.Round(i / 255.0 * (n - 1)); // 量化
                lut[i] = (int)Math.Round((double)level / (n - 1) * 255.0); // 反量化
            }
            return ApplyChannelLuts(src, lut, lut, lut);      // 应用
        }

        /// <summary>伪彩色：亮度映射到紫→红→黄→绿→青。</summary>
        public static XuBitmap PseudoColor(XuBitmap src)
        {
            XuBitmap dst = src.Clone();                       // 结果
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];              // 像素
                    double luma = Luma(p) / 255.0;            // 亮度
                    double hue = 270.0 - 270.0 * luma;        // 色相
                    XuMath.HsvToRgb(hue, 0.85, XuMath.Clamp(0.25 + luma * 0.9, 0, 1), out double r, out double g, out double b); // HSV
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF, XuMath.UnitToByte(r), XuMath.UnitToByte(g), XuMath.UnitToByte(b));
                }
            });
            return dst;                                        // 返回
        }

        /// <summary>对数变换：提亮暗部，参数控制与线性混合比例。</summary>
        public static XuBitmap ToneLog(XuBitmap src, double strength)
        {
            double k = XuMath.Clamp(strength, 0, 1);           // 强度
            double denom = Math.Log(1.0 + 255.0);              // 归一化分母
            int[] lut = new int[256];                          // 表
            for (int i = 0; i < 256; i++)
            {
                double logV = Math.Log(1.0 + i) / denom * 255.0; // 对数曲线
                lut[i] = XuMath.UnitToByte(XuMath.Lerp(i / 255.0, logV / 255.0, k)); // 混合
            }
            return ApplyChannelLuts(src, lut, lut, lut);       // 应用
        }

        /// <summary>反色。</summary>
        public static XuBitmap Invert(XuBitmap src)
        {
            int[] lut = new int[256];                          // 表
            for (int i = 0; i < 256; i++) lut[i] = 255 - i;    // 反相
            return ApplyChannelLuts(src, lut, lut, lut);       // 应用
        }

        /// <summary>分段线性对比拉伸。</summary>
        public static XuBitmap ContrastStretch(XuBitmap src, int param)
        {
            double knee = XuMath.Clamp(param / 100.0, 0.05, 0.45); // 拐点
            int[] lut = new int[256];                          // 表
            for (int i = 0; i < 256; i++)
            {
                double x = i / 255.0;                          // 输入
                double y;
                if (x < knee) y = x * 0.5;                     // 暗部压暗
                else if (x > 1.0 - knee) y = 1.0 - (1.0 - x) * 0.5; // 亮部提亮
                else y = 0.5 + (x - 0.5) * 1.6;                // 中间拉开
                lut[i] = XuMath.UnitToByte(y);                 // 写入
            }
            return ApplyChannelLuts(src, lut, lut, lut);       // 应用
        }

        /// <summary>像素化：块内取平均色。</summary>
        public static XuBitmap Pixelate(XuBitmap src, int block)
        {
            int b = XuMath.ClampInt(block, 2, 256);            // 块大小
            int w = src.Width, h = src.Height;
            XuBitmap dst = new XuBitmap(w, h);                 // 输出
            for (int by = 0; by < h; by += b)                  // 逐块行
                for (int bx = 0; bx < w; bx += b)              // 逐块列
                {
                    int x1 = Math.Min(w, bx + b), y1 = Math.Min(h, by + b); // 块边界
                    long r = 0, g = 0, bl = 0, a = 0, n = 0;   // 累加
                    for (int y = by; y < y1; y++)
                        for (int x = bx; x < x1; x++)
                        {
                            int p = src.Pixels[y * w + x];     // 像素
                            r += (p >> 16) & 0xFF; g += (p >> 8) & 0xFF; bl += p & 0xFF; a += (p >> 24) & 0xFF; n++;
                        }
                    int avg = XuMath.Argb((int)(a / n), (int)(r / n), (int)(g / n), (int)(bl / n)); // 平均色
                    for (int y = by; y < y1; y++)
                        for (int x = bx; x < x1; x++) dst.Pixels[y * w + x] = avg; // 填充
                }
            return dst;                                        // 返回
        }

        /// <summary>浮雕。</summary>
        public static XuBitmap Emboss(XuBitmap src)
        {
            return Convolve3x3(src, new double[] { -2, -1, 0, -1, 1, 1, 0, 1, 2 }, 128.0, true); // 经典核
        }

        /// <summary>素描：灰度反相模糊后做颜色减淡。</summary>
        public static XuBitmap Sketch(XuBitmap src)
        {
            XuBitmap gray = ToGrayscale(src, 1, 1, 1);        // 灰度
            XuBitmap inv = Invert(gray);                       // 反相
            XuBitmap blurred = GaussianBlur(inv, 6.0);         // 大模糊
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int g = (gray.Pixels[row + x] >> 16) & 0xFF; // 灰度
                    int b = (blurred.Pixels[row + x] >> 16) & 0xFF; // 模糊
                    int dodge = b >= 255 ? 255 : Math.Min(255, (int)(g * 255.0 / (255 - b + 1))); // 颜色减淡
                    gray.Pixels[row + x] = XuMath.Argb((gray.Pixels[row + x] >> 24) & 0xFF, dodge, dodge, dodge);
                }
            });
            return gray;                                       // 返回
        }

        /// <summary>双色调：按亮度在两种颜色间插值。</summary>
        public static XuBitmap Duotone(XuBitmap src, int shadow, int highlight)
        {
            XuBitmap dst = src.Clone();                        // 结果
            int sr = (shadow >> 16) & 0xFF, sg = (shadow >> 8) & 0xFF, sb = shadow & 0xFF; // 暗部色
            int hr = (highlight >> 16) & 0xFF, hg = (highlight >> 8) & 0xFF, hb = highlight & 0xFF; // 亮部色
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];               // 像素
                    double t = Luma(p) / 255.0;                // 亮度
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        (int)(sr + (hr - sr) * t), (int)(sg + (hg - sg) * t), (int)(sb + (hb - sb) * t)); // 插值
                }
            });
            return dst;                                        // 返回
        }

        /// <summary>暗角：smoothstep 径向遮罩，正数压暗负数提亮。</summary>
        public static XuBitmap Vignette(XuBitmap src, double amount, double midpoint, double feather)
        {
            if (Math.Abs(amount) < 1e-6) return src.Clone();   // 无需
            int w = src.Width, h = src.Height;                 // 尺寸
            double cx = (w - 1) / 2.0, cy = (h - 1) / 2.0;     // 中心
            double maxDist = Math.Sqrt(cx * cx + cy * cy);     // 最大距离
            double mid = XuMath.Clamp(midpoint / 100.0, 0.05, 0.95); // 起始
            double featherK = XuMath.Clamp(feather / 100.0, 0.01, 1.0); // 羽化
            double strength = amount / 100.0;                  // 强度
            XuBitmap dst = src.Clone();                        // 结果
            Parallel.For(0, h, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    double dx = (x - cx) / maxDist, dy = (y - cy) / maxDist; // 归一化距离
                    double dist = Math.Sqrt(dx * dx + dy * dy); // 距离
                    double t = XuMath.SmoothStep(mid, mid + featherK, dist); // 遮罩
                    double factor = 1.0 + strength * t;        // 增益
                    int p = dst.Pixels[row + x];               // 像素
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte(((p >> 16) & 0xFF) / 255.0 * factor),
                        XuMath.UnitToByte(((p >> 8) & 0xFF) / 255.0 * factor),
                        XuMath.UnitToByte((p & 0xFF) / 255.0 * factor));
                }
            });
            return dst;                                        // 返回
        }

        /// <summary>柔光：高光模糊后屏幕叠加。</summary>
        public static XuBitmap SoftGlow(XuBitmap src, double threshold, double amount, double radius)
        {
            if (amount <= 0) return src.Clone();                // 无强度
            XuBitmap blurred = GaussianBlur(src, Math.Max(2.0, radius)); // 模糊
            double thr = XuMath.Clamp(threshold / 100.0, 0, 1); // 阈值
            double k = XuMath.Clamp(amount / 100.0, 0, 1);      // 强度
            XuBitmap dst = src.Clone();                         // 结果
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];                // 原
                    int b = blurred.Pixels[row + x];            // 模糊
                    double mask = XuMath.SmoothStep(thr, 1.0, Luma(b) / 255.0); // 高光掩膜
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte((((p >> 16) & 0xFF) + ((b >> 16) & 0xFF) * mask * k * 0.6) / 255.0),
                        XuMath.UnitToByte((((p >> 8) & 0xFF) + ((b >> 8) & 0xFF) * mask * k * 0.6) / 255.0),
                        XuMath.UnitToByte(((p & 0xFF) + (b & 0xFF) * mask * k * 0.6) / 255.0));
                }
            });
            return dst;                                         // 返回
        }

        /// <summary>光晕：高光溢出偏红。</summary>
        public static XuBitmap Halation(XuBitmap src, double amount, double scale, double protectEv)
        {
            if (amount <= 0) return src.Clone();                 // 无强度
            double k = XuMath.Clamp(amount / 100.0, 0, 1);       // 强度
            double sigma = Math.Max(2.0, Math.Min(src.Width, src.Height) / 90.0 * scale); // 扩散
            XuBitmap blurred = GaussianBlur(src, sigma);         // 模糊高光
            double protect = XuMath.Clamp(1.0 - protectEv / 10.0, 0.15, 1.0); // 保护
            XuBitmap dst = src.Clone();                          // 结果
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];                 // 原
                    int b = blurred.Pixels[row + x];             // 模糊
                    double mask = XuMath.SmoothStep(0.55, 1.0, Luma(b) / 255.0) * protect; // 掩膜
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.ClampInt((int)(((p >> 16) & 0xFF) + 200 * mask * k), 0, 255),
                        XuMath.ClampInt((int)(((p >> 8) & 0xFF) + 70 * mask * k), 0, 255),
                        XuMath.ClampInt((int)((p & 0xFF) + 25 * mask * k), 0, 255));
                }
            });
            return dst;                                          // 返回
        }

        /// <summary>眩光：大面积高光泛白。</summary>
        public static XuBitmap Glare(XuBitmap src, double amount, double threshold)
        {
            if (amount <= 0) return src.Clone();                 // 无强度
            double k = XuMath.Clamp(amount / 100.0, 0, 1);        // 强度
            XuBitmap blurred = GaussianBlur(src, Math.Max(6.0, Math.Min(src.Width, src.Height) / 25.0)); // 大模糊
            double thr = XuMath.Clamp(threshold / 100.0, 0, 1);   // 阈值
            XuBitmap dst = src.Clone();                           // 结果
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];                  // 原
                    int b = blurred.Pixels[row + x];              // 模糊
                    double mask = XuMath.SmoothStep(thr, 1.0, Luma(b) / 255.0); // 掩膜
                    int add = (int)(255 * mask * k * 0.5);        // 泛白量
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.ClampInt(((p >> 16) & 0xFF) + add, 0, 255),
                        XuMath.ClampInt(((p >> 8) & 0xFF) + add, 0, 255),
                        XuMath.ClampInt((p & 0xFF) + add, 0, 255));
                }
            });
            return dst;                                           // 返回
        }

        /// <summary>柔光镜：模糊混合 + 类型色偏。</summary>
        public static XuBitmap Diffusion(XuBitmap src, int type, double strength)
        {
            if (strength <= 0) return src.Clone();                // 无强度
            double k = XuMath.Clamp(strength / 100.0, 0, 1);       // 强度
            XuBitmap blurred = GaussianBlur(src, Math.Max(2.0, Math.Min(src.Width, src.Height) / 120.0)); // 模糊
            double tr = 1.0, tg = 1.0, tb = 1.0;                  // 色偏
            if (type == 0) { tr = 1.05; tg = 1.0; tb = 0.94; }     // 黑柔偏暖
            else if (type == 1) { tr = 1.02; tg = 1.02; tb = 1.02; } // 白柔
            else { tr = 1.04; tg = 0.98; tb = 1.06; }             // 珠光
            XuBitmap dst = src.Clone();
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x], b = blurred.Pixels[row + x];
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte((((p >> 16) & 0xFF) * (1 - k * 0.6) + ((b >> 16) & 0xFF) * k * 0.6 * tr) / 255.0),
                        XuMath.UnitToByte((((p >> 8) & 0xFF) * (1 - k * 0.6) + ((b >> 8) & 0xFF) * k * 0.6 * tg) / 255.0),
                        XuMath.UnitToByte(((p & 0xFF) * (1 - k * 0.6) + (b & 0xFF) * k * 0.6 * tb) / 255.0));
                }
            });
            return dst;                                            // 返回
        }

        /// <summary>场景宽容度映射：压缩高光/阴影两端。</summary>
        public static XuBitmap SceneLatitude(XuBitmap src, double highlightRoom, double shadowRoom, double rolloff)
        {
            if (Math.Abs(highlightRoom) < 1e-6 && Math.Abs(shadowRoom) < 1e-6) return src.Clone(); // 无需
            double m = Math.Max(1.0, rolloff);                     // 过渡指数
            XuBitmap dst = src.Clone();
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];
                    double r = ((p >> 16) & 0xFF) / 255.0, g = ((p >> 8) & 0xFF) / 255.0, b = (p & 0xFF) / 255.0;
                    double luma = XuMath.Luma709f(r, g, b);         // 亮度
                    double mapped = luma;                           // 映射值
                    if (highlightRoom > 0 && luma > 0.5)            // 高光压缩
                        mapped = 0.5 + 0.5 * Math.Pow((luma - 0.5) / 0.5, 1.0 / (1.0 + highlightRoom * 0.25));
                    if (shadowRoom > 0 && luma < 0.5)               // 阴影提亮
                        mapped = 0.5 - 0.5 * Math.Pow((0.5 - luma) / 0.5, 1.0 + shadowRoom * 0.25);
                    double ratio = luma > 1e-5 ? mapped / luma : 1.0; // 比例
                    double scaled = 1.0 + (ratio - 1.0) / m;        // rolloff 调整
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte(r * scaled), XuMath.UnitToByte(g * scaled), XuMath.UnitToByte(b * scaled));
                }
            });
            return dst;                                             // 返回
        }

        /// <summary>对比遮罩：低频亮度掩膜拉开层次。</summary>
        public static XuBitmap ContrastMask(XuBitmap src, double highlights, double shadows)
        {
            if (Math.Abs(highlights) < 1e-6 && Math.Abs(shadows) < 1e-6) return src.Clone(); // 无需
            XuBitmap baseBlur = GaussianBlur(src, Math.Max(8.0, Math.Min(src.Width, src.Height) / 18.0)); // 低频
            double hi = highlights / 100.0, sh = shadows / 100.0;    // 系数
            XuBitmap dst = src.Clone();
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x], bp = baseBlur.Pixels[row + x];
                    double local = Luma(bp) / 255.0;                 // 局部亮度
                    double highMask = XuMath.SmoothStep(0.5, 1.0, local); // 高光权重
                    double delta = hi * highMask * 55.0 + sh * (1 - highMask) * 55.0; // 增益
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.ClampInt((int)(((p >> 16) & 0xFF) + delta), 0, 255),
                        XuMath.ClampInt((int)(((p >> 8) & 0xFF) + delta), 0, 255),
                        XuMath.ClampInt((int)((p & 0xFF) + delta), 0, 255));
                }
            });
            return dst;                                              // 返回
        }

        /// <summary>胶片颗粒：哈希噪声，中间调最明显。</summary>
        public static XuBitmap FilmGrain(XuBitmap src, double amount, double size, double roughness, double colorRatio)
        {
            if (amount <= 0) return src.Clone();                      // 无强度
            int w = src.Width, h = src.Height;                        // 尺寸
            double k = XuMath.Clamp(amount / 100.0, 0, 1) * 42.0;     // 基础幅度
            double block = XuMath.Clamp(size, 0.5, 4.0);              // 颗粒尺寸
            double rough = XuMath.Clamp(roughness / 100.0, 0, 1);     // 粗糙度
            double color = XuMath.Clamp(colorRatio / 100.0, 0, 1);    // 彩色比例
            int step = Math.Max(1, (int)Math.Round(block * 1.5));     // 采样步长
            XuBitmap dst = src.Clone();
            Parallel.For(0, h, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];                       // 像素
                    double luma = Luma(p) / 255.0;                    // 亮度
                    double weight = 0.35 + 0.65 * (1.0 - Math.Abs(luma - 0.5) * 2.0); // 中间调最明显
                    double n0 = XuMath.NoiseHash(x / step, y / step, 1337); // 单色噪声
                    double n1 = XuMath.NoiseHash(x / step, y / step, 7331); // 彩色噪声
                    double n2 = XuMath.NoiseHash(x / step, y / step, 4242); // 彩色噪声
                    double mono = n0 * k * weight * (1.0 - rough * 0.3); // 单色颗粒
                    double cr = XuMath.Lerp(mono, n1 * k * weight, color); // 红
                    double cg = XuMath.Lerp(mono, n2 * k * weight, color); // 绿
                    double cb = XuMath.Lerp(mono, n0 * k * weight, color); // 蓝
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.ClampInt((int)(((p >> 16) & 0xFF) + cr), 0, 255),
                        XuMath.ClampInt((int)(((p >> 8) & 0xFF) + cg), 0, 255),
                        XuMath.ClampInt((int)((p & 0xFF) + cb), 0, 255));
                }
            });
            return dst;                                               // 返回
        }

        /// <summary>八色区 HSL：45 度一区，环形距离权重。</summary>
        public static XuBitmap ApplyHslBands(XuBitmap src, double[] hue, double[] sat, double[] lum)
        {
            XuBitmap dst = src.Clone();
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];
                    double r = ((p >> 16) & 0xFF) / 255.0, g = ((p >> 8) & 0xFF) / 255.0, b = (p & 0xFF) / 255.0;
                    XuMath.RgbToHsv(r, g, b, out double h, out double s, out double v); // HSV
                    int band = XuMath.ClampInt((int)(h / 45.0), 0, 7); // 色区
                    double center = band * 45.0 + 22.5;               // 中心
                    double distance = Math.Abs(h - center);           // 距离
                    if (distance > 180) distance = 360 - distance;     // 环形
                    double weight = Math.Max(0, 1.0 - distance / 30.0); // 权重
                    if (weight > 0)
                    {
                        h = (h + hue[band] * 0.3 * weight + 360) % 360; // 色相
                        s = XuMath.Clamp(s * (1 + sat[band] / 100.0 * weight), 0, 1); // 饱和
                        v = XuMath.Clamp(v * (1 + lum[band] / 100.0 * weight), 0, 1); // 明度
                        XuMath.HsvToRgb(h, s, v, out r, out g, out b); // 转回
                    }
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF, XuMath.UnitToByte(r), XuMath.UnitToByte(g), XuMath.UnitToByte(b));
                }
            });
            return dst;                                               // 返回
        }

        /// <summary>分离色调：阴影/高光各染一种色相。</summary>
        public static XuBitmap ApplySplitTone(XuBitmap src, double shadowHue, double shadowSat, double highlightHue, double highlightSat, double balance)
        {
            if (shadowSat <= 0 && highlightSat <= 0) return src.Clone(); // 无需
            XuMath.HsvToRgb(shadowHue, 1, 1, out double sr, out double sg, out double sb); // 阴影色
            XuMath.HsvToRgb(highlightHue, 1, 1, out double hr, out double hg, out double hb); // 高光色
            double split = XuMath.Clamp(0.5 + balance / 200.0, 0, 1);    // 分界
            double sAmount = XuMath.Clamp(shadowSat / 100.0, 0, 1) * 0.35; // 阴影强度
            double hAmount = XuMath.Clamp(highlightSat / 100.0, 0, 1) * 0.35; // 高光强度
            XuBitmap dst = src.Clone();
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];
                    double luma = Luma(p) / 255.0;                        // 亮度
                    double shadowMask = (1 - XuMath.SmoothStep(0, split, luma)) * sAmount; // 阴影权重
                    double highMask = XuMath.SmoothStep(split, 1, luma) * hAmount;          // 高光权重
                    double r = ((p >> 16) & 0xFF) * (1 - shadowMask - highMask) + sr * 255 * shadowMask + hr * 255 * highMask;
                    double g = ((p >> 8) & 0xFF) * (1 - shadowMask - highMask) + sg * 255 * shadowMask + hg * 255 * highMask;
                    double b = (p & 0xFF) * (1 - shadowMask - highMask) + sb * 255 * shadowMask + hb * 255 * highMask;
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.ClampInt((int)r, 0, 255), XuMath.ClampInt((int)g, 0, 255), XuMath.ClampInt((int)b, 0, 255));
                }
            });
            return dst;                                                    // 返回
        }

        /// <summary>三色调平衡：阴影/中间调/高光各加 RGB 偏移。</summary>
        public static XuBitmap ApplyColorBalance(XuBitmap src, double[] shadow, double[] mid, double[] high)
        {
            XuBitmap dst = src.Clone();
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];
                    double luma = Luma(p) / 255.0;                    // 亮度
                    double sw = (1 - luma) * (1 - luma);              // 阴影权重
                    double mw = 1 - Math.Abs(luma - 0.5) * 2;          // 中间调权重
                    double hw = luma * luma;                           // 高光权重
                    double r = ((p >> 16) & 0xFF) + (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2;
                    double g = ((p >> 8) & 0xFF) + (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2;
                    double b = (p & 0xFF) + (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2;
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte(r / 255.0), XuMath.UnitToByte(g / 255.0), XuMath.UnitToByte(b / 255.0));
                }
            });
            return dst;                                                // 返回
        }

        /// <summary>灰世界白平衡：返回三通道增益。</summary>
        public static void EstimateGrayWorld(XuBitmap src, out double gainR, out double gainG, out double gainB)
        {
            long sumR = 0, sumG = 0, sumB = 0, count = 0;              // 累加
            int stepX = Math.Max(1, src.Width / 320), stepY = Math.Max(1, src.Height / 240); // 步长
            for (int y = 0; y < src.Height; y += stepY)
                for (int x = 0; x < src.Width; x += stepX)
                {
                    int p = src.Pixels[y * src.Width + x];             // 像素
                    int luma = (int)Luma(p);                           // 亮度
                    if (luma < 20 || luma > 240) continue;             // 排除极黑极白
                    sumR += (p >> 16) & 0xFF; sumG += (p >> 8) & 0xFF; sumB += p & 0xFF; count++;
                }
            double avgR = count > 0 ? (double)sumR / count : 128;      // 平均
            double avgG = count > 0 ? (double)sumG / count : 128;
            double avgB = count > 0 ? (double)sumB / count : 128;
            double gray = (avgR + avgG + avgB) / 3.0;                  // 目标灰
            gainR = XuMath.Clamp(gray / Math.Max(1.0, avgR), 0.4, 2.5); // 红增益
            gainG = XuMath.Clamp(gray / Math.Max(1.0, avgG), 0.4, 2.5); // 绿增益
            gainB = XuMath.Clamp(gray / Math.Max(1.0, avgB), 0.4, 2.5); // 蓝增益
        }

        /// <summary>自动曝光：中位亮度 → EV。</summary>
        public static double EstimateAutoExposureEv(XuBitmap src)
        {
            int stepX = Math.Max(1, src.Width / 400), stepY = Math.Max(1, src.Height / 300); // 步长
            List<int> samples = new List<int>();                       // 样本
            for (int y = 0; y < src.Height; y += stepY)
                for (int x = 0; x < src.Width; x += stepX)
                    samples.Add((int)Luma(src.Pixels[y * src.Width + x])); // 收集亮度
            if (samples.Count == 0) return 0;                           // 无样本
            samples.Sort();                                             // 排序求中位
            double median = Math.Max(1.0, samples[samples.Count / 2]);   // 中位数
            return XuMath.Clamp(Math.Log(0.46 * 255.0 / median, 2), -3, 3); // EV
        }

        /// <summary>统计直方图。</summary>
        public static XuHistogram Histogram(XuBitmap src)
        {
            XuHistogram h = new XuHistogram();                          // 结果
            int[] lr = new int[256], lg = new int[256], lb = new int[256], ll = new int[256]; // 线程安全靠 Parallel 的局部变量
            object gate = new object();                                 // 合并锁
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int[] r2 = new int[256], g2 = new int[256], b2 = new int[256], l2 = new int[256]; // 线程局部队列
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = src.Pixels[row + x];                        // 像素
                    r2[(p >> 16) & 0xFF]++; g2[(p >> 8) & 0xFF]++; b2[p & 0xFF]++; l2[XuMath.ClampInt((int)Luma(p), 0, 255)]++;
                }
                lock (gate)                                             // 合并
                {
                    for (int i = 0; i < 256; i++) { lr[i] += r2[i]; lg[i] += g2[i]; lb[i] += b2[i]; ll[i] += l2[i]; }
                }
            });
            for (int i = 0; i < 256; i++)
            {
                h.Red[i] = lr[i]; h.Green[i] = lg[i]; h.Blue[i] = lb[i]; h.Luma[i] = ll[i];
                h.MaxCount = Math.Max(h.MaxCount, Math.Max(lr[i], Math.Max(lg[i], lb[i])));
            }
            return h;                                                   // 返回
        }

        /// <summary>平均颜色（采样加速）。</summary>
        public static int AverageColor(XuBitmap src)
        {
            long r = 0, g = 0, b = 0, n = 0;                            // 累加
            int stepX = Math.Max(1, src.Width / 200), stepY = Math.Max(1, src.Height / 200);
            for (int y = 0; y < src.Height; y += stepY)
                for (int x = 0; x < src.Width; x += stepX)
                {
                    int p = src.Pixels[y * src.Width + x];
                    r += (p >> 16) & 0xFF; g += (p >> 8) & 0xFF; b += p & 0xFF; n++;
                }
            return n > 0 ? XuMath.Argb(255, (int)(r / n), (int)(g / n), (int)(b / n)) : 0; // 平均
        }

        /// <summary>色彩空间转换：sRGB → 目标空间（矩阵 + 目标 gamma）。</summary>
        public static XuBitmap ConvertColorSpace(XuBitmap src, string targetSpace)
        {
            string space = (targetSpace ?? "sRGB").Trim();                // 目标
            if (space.Length == 0 || space.Equals("sRGB", StringComparison.OrdinalIgnoreCase)) return src.Clone(); // 无需
            double[] target = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };              // 默认单位矩阵
            double gamma = 2.2;                                            // 默认 gamma
            if (space.Equals("AdobeRGB", StringComparison.OrdinalIgnoreCase))
            {
                target = new double[] { 0.5767309, 0.1855540, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085 };
                gamma = 2.19921875;
            }
            else if (space.Equals("ProPhoto", StringComparison.OrdinalIgnoreCase) || space.Equals("ProPhoto RGB", StringComparison.OrdinalIgnoreCase))
            {
                target = new double[] { 0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.8252100 };
                gamma = 1.8;
            }
            else if (space.Equals("DisplayP3", StringComparison.OrdinalIgnoreCase) || space.Equals("P3", StringComparison.OrdinalIgnoreCase))
            {
                target = new double[] { 0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444 };
                gamma = 2.2;
            }
            else if (space.Equals("Rec2020", StringComparison.OrdinalIgnoreCase) || space.Equals("BT.2020", StringComparison.OrdinalIgnoreCase))
            {
                target = new double[] { 0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851 };
                gamma = 2.2;
            }
            else return src.Clone();                                       // 未知空间不转
            double[] srgb = { 0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920, 0.9503041 }; // sRGB→XYZ
            double[] inv = Invert3x3(target);                              // 目标逆矩阵
            double[] combo = new double[9];                                // 组合矩阵
            for (int i = 0; i < 3; i++)
                for (int j = 0; j < 3; j++)
                {
                    combo[i * 3 + j] = 0;
                    for (int k = 0; k < 3; k++) combo[i * 3 + j] += inv[i * 3 + k] * srgb[k * 3 + j]; // 矩阵乘
                }
            XuBitmap dst = src.Clone();
            int w = src.Width;
            Parallel.For(0, src.Height, y =>
            {
                int row = y * w;
                for (int x = 0; x < w; x++)
                {
                    int p = dst.Pixels[row + x];
                    double r = XuMath.SrgbToLinear(((p >> 16) & 0xFF) / 255.0); // 线性化
                    double g = XuMath.SrgbToLinear(((p >> 8) & 0xFF) / 255.0);
                    double b = XuMath.SrgbToLinear((p & 0xFF) / 255.0);
                    double rr = combo[0] * r + combo[1] * g + combo[2] * b;      // 目标红
                    double gg = combo[3] * r + combo[4] * g + combo[5] * b;      // 目标绿
                    double bb = combo[6] * r + combo[7] * g + combo[8] * b;      // 目标蓝
                    dst.Pixels[row + x] = XuMath.Argb((p >> 24) & 0xFF,
                        XuMath.UnitToByte(Math.Pow(XuMath.Clamp(rr, 0, 1), 1.0 / gamma)),
                        XuMath.UnitToByte(Math.Pow(XuMath.Clamp(gg, 0, 1), 1.0 / gamma)),
                        XuMath.UnitToByte(Math.Pow(XuMath.Clamp(bb, 0, 1), 1.0 / gamma)));
                }
            });
            return dst;                                                    // 返回
        }

        // 内部：3×3 求逆。
        private static double[] Invert3x3(double[] m)
        {
            double det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]); // 行列式
            if (Math.Abs(det) < 1e-12) return new double[] { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; // 奇异矩阵返回单位
            double id = 1.0 / det;                                          // 逆行列式
            return new double[]
            {
                (m[4]*m[8]-m[5]*m[7])*id, (m[2]*m[7]-m[1]*m[8])*id, (m[1]*m[5]-m[2]*m[4])*id,
                (m[5]*m[6]-m[3]*m[8])*id, (m[0]*m[8]-m[2]*m[6])*id, (m[2]*m[3]-m[0]*m[5])*id,
                (m[3]*m[7]-m[4]*m[6])*id, (m[1]*m[6]-m[0]*m[7])*id, (m[0]*m[4]-m[1]*m[3])*id
            };
        }
    }
}
