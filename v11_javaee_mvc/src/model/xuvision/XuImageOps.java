package xuvision.model; // 徐某把全部手写像素算子放进同一个文件，方便一页页对照原作

import java.util.ArrayList;   // 自动曝光采样用列表
import java.util.Collections; // 排序求中位
import java.util.List;        // 采样列表接口
import java.util.stream.IntStream; // 徐某用并行流把多核吃干抹净

/**
 * XuImageOps —— 手写像素算子库（作者：徐某）。
 * 这里的算法没有一行调用 OpenCV/ImageMagick，全是徐某照着原作逐行翻译、逐张图对过的。
 * 大循环统一用 IntStream.parallel 按行并行，循环体保持简单，方便 CPU 预取。
 * 所有函数输入输出都是 XuBitmap，内部按 0xAARRGGBB 处理。
 */
public final class XuImageOps { // 纯静态工具，徐某不许 new

    /**
     * 私有构造。
     */
    private XuImageOps() {
    }

    /**
     * 内部：取三通道 Rec.709 亮度（0..255）。
     */
    private static double luma(int p) { // 徐某的常用小抄
        return XuMath.luma709((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF); // 加权
    }

    /**
     * 应用三条 256 项通道 LUT（一次遍历完成三通道映射）。
     */
    public static XuBitmap applyChannelLuts(XuBitmap src, int[] lr, int[] lg, int[] lb) { // 通道查表
        XuBitmap dst = src.copy();                     // 复制，保留 alpha
        int w = src.width;                             // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 逐行并行
            int row = y * w;                           // 行起点
            for (int x = 0; x < w; x++) {              // 逐列
                int p = dst.pixels[row + x];           // 原像素
                int a = (p >> 24) & 0xFF;              // 透明
                dst.pixels[row + x] = XuMath.argb(a, lr[(p >> 16) & 0xFF], lg[(p >> 8) & 0xFF], lb[p & 0xFF]); // 查表
            }
        });
        return dst;                                    // 返回
    }

    /**
     * 曝光补偿：在线性光空间乘 2^EV，再编码回 sRGB。
     */
    public static XuBitmap applyExposure(XuBitmap src, double ev) { // 曝光
        if (Math.abs(ev) < 1e-6) {                    // 无需处理
            return src.copy();                        // 复制
        }
        double gain = Math.pow(2.0, ev);              // 线性增益
        int[] lut = new int[256];                     // 单通道表
        for (int i = 0; i < 256; i++) {               // 构建
            lut[i] = XuMath.unitToByte(XuMath.linearToSrgb(XuMath.srgbToLinear(i / 255.0) * gain)); // 物理正确
        }
        return applyChannelLuts(src, lut, lut, lut);  // 应用
    }

    /**
     * 亮度/对比度：围绕 0.5 中灰线性拉伸，再叠加亮度偏移。
     */
    public static XuBitmap applyBrightnessContrast(XuBitmap src, double brightness, double contrast) { // 亮度对比
        double b = brightness / 100.0;      // 亮度归一
        double c = 1.0 + contrast / 100.0;  // 对比系数
        int[] lut = new int[256];           // 表
        for (int i = 0; i < 256; i++) {     // 构建
            double v = i / 255.0;           // 归一
            v = (v - 0.5) * c + 0.5 + b * 0.5; // 公式
            lut[i] = XuMath.unitToByte(v);  // 转字节
        }
        return applyChannelLuts(src, lut, lut, lut); // 应用
    }

    /**
     * 高光/阴影恢复：按亮度掩膜分别加减。
     */
    public static XuBitmap applyHighlightsShadows(XuBitmap src, double highlights, double shadows) { // 高光阴影
        if (Math.abs(highlights) < 1e-6 && Math.abs(shadows) < 1e-6) { // 无需
            return src.copy(); // 复制
        }
        XuBitmap dst = src.copy();          // 结果
        double hi = highlights / 100.0;     // 高光系数
        double sh = shadows / 100.0;        // 阴影系数
        int w = src.width;                  // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                // 行
            for (int x = 0; x < w; x++) {   // 逐列
                int p = dst.pixels[row + x]; // 像素
                double r = ((p >> 16) & 0xFF) / 255.0; // 红
                double g = ((p >> 8) & 0xFF) / 255.0;  // 绿
                double bl = (p & 0xFF) / 255.0;        // 蓝
                double l = XuMath.luma709f(r, g, bl);  // 亮度
                double delta = hi * l * l * 0.45 + sh * (1 - l) * (1 - l) * 0.45; // 增量
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte(r + delta), XuMath.unitToByte(g + delta), XuMath.unitToByte(bl + delta)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 白平衡：以 6500K 为基准算三通道增益，叠加色调与微调。
     */
    public static XuBitmap applyWhiteBalance(XuBitmap src, double temperature, double tint, double sR, double sG, double sB) { // 白平衡
        double[] base = XuMath.kelvinToRgb(6500.0);       // 基准白点
        double[] target = XuMath.kelvinToRgb(temperature); // 目标白点
        double gainR = target[0] > 1e-4 ? base[0] / target[0] : 4.0; // 红增益
        double gainG = target[1] > 1e-4 ? base[1] / target[1] : 4.0; // 绿增益
        double gainB = target[2] > 1e-4 ? base[2] / target[2] : 4.0; // 蓝增益
        gainG *= 1.0 / (1.0 + tint / 200.0);              // 色调：正=洋红
        gainR *= Math.exp(sR / 100.0);                    // 红微调
        gainG *= Math.exp(sG / 100.0);                    // 绿微调
        gainB *= Math.exp(sB / 100.0);                    // 蓝微调
        gainR = XuMath.clamp(gainR, 0.2, 5.0);            // 限制
        gainG = XuMath.clamp(gainG, 0.2, 5.0);            // 限制
        gainB = XuMath.clamp(gainB, 0.2, 5.0);            // 限制
        XuBitmap dst = src.copy();                        // 结果
        int w = src.width;                                // 宽
        double fr = gainR, fg = gainG, fb = gainB;        // 捕获到 final 供并行
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                              // 行
            for (int x = 0; x < w; x++) {                 // 逐列
                int p = dst.pixels[row + x];              // 像素
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte(((p >> 16) & 0xFF) / 255.0 * fr),
                        XuMath.unitToByte(((p >> 8) & 0xFF) / 255.0 * fg),
                        XuMath.unitToByte((p & 0xFF) / 255.0 * fb)); // 三通道乘增益
            }
        });
        return dst; // 返回
    }

    /**
     * 饱和度/自然饱和度/色相偏移：低饱和区域自然饱和度增强更多。
     */
    public static XuBitmap applyColorAdjust(XuBitmap src, double saturation, double vibrance, double hueShift) { // 颜色调整
        if (Math.abs(saturation) < 1e-6 && Math.abs(vibrance) < 1e-6 && Math.abs(hueShift) < 1e-6) { // 无需
            return src.copy(); // 复制
        }
        XuBitmap dst = src.copy();                     // 结果
        double satFactor = 1.0 + saturation / 100.0;   // 饱和系数
        double vibFactor = vibrance / 100.0;           // 自然饱和系数
        boolean doHue = Math.abs(hueShift) > 1e-6;     // 是否转 HSV
        int w = src.width;                             // 宽
        double hue = hueShift;                         // 捕获到 final
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                           // 行
            for (int x = 0; x < w; x++) {              // 逐列
                int p = dst.pixels[row + x];           // 像素
                double r = ((p >> 16) & 0xFF) / 255.0; // 红
                double g = ((p >> 8) & 0xFF) / 255.0;  // 绿
                double b = (p & 0xFF) / 255.0;         // 蓝
                if (doHue) {                           // 色相旋转
                    double[] hsv = XuMath.rgbToHsv(r, g, b); // 转 HSV
                    double h = (hsv[0] + hue + 360.0) % 360.0; // 旋转
                    double[] rgb = XuMath.hsvToRgb(h, hsv[1], hsv[2]); // 转回
                    r = rgb[0];
                    g = rgb[1];
                    b = rgb[2]; // 取回
                }
                double l = XuMath.luma709f(r, g, b);   // 亮度
                r = XuMath.lerp(l, r, satFactor);      // 饱和
                g = XuMath.lerp(l, g, satFactor);      // 饱和
                b = XuMath.lerp(l, b, satFactor);      // 饱和
                double maxC = Math.max(r, Math.max(g, b)); // 最大通道
                double minC = Math.min(r, Math.min(g, b)); // 最小通道
                double curSat = maxC <= 1e-6 ? 0 : (maxC - minC) / maxC; // 当前饱和
                double vib = vibFactor * (1.0 - curSat) * 0.8; // 低饱和增强更多
                r = XuMath.lerp(l, r, 1.0 + vib);      // 自然饱和
                g = XuMath.lerp(l, g, 1.0 + vib);      // 自然饱和
                b = XuMath.lerp(l, b, 1.0 + vib);      // 自然饱和
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF, XuMath.unitToByte(r), XuMath.unitToByte(g), XuMath.unitToByte(b)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 伽马：f(x)=(x/255)^(1/gamma)。
     */
    public static XuBitmap applyGamma(XuBitmap src, double gamma) { // 伽马
        if (Math.abs(gamma - 1.0) < 1e-6) { // 无需
            return src.copy(); // 复制
        }
        int[] lut = new int[256];                       // 表
        double inv = 1.0 / Math.max(0.01, gamma);       // 指数
        for (int i = 0; i < 256; i++) {                 // 构建
            lut[i] = XuMath.unitToByte(Math.pow(i / 255.0, inv)); // 幂
        }
        return applyChannelLuts(src, lut, lut, lut);    // 应用
    }

    /**
     * 灰度化：按三个整数权重加权平均（可为负权重）。
     */
    public static XuBitmap toGrayscale(XuBitmap src, int wr, int wg, int wb) { // 灰度
        XuBitmap dst = src.copy();                       // 结果
        int sum = Math.max(1, Math.abs(wr) + Math.abs(wg) + Math.abs(wb)); // 权重和
        int w = src.width;                               // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                             // 行
            for (int x = 0; x < w; x++) {                // 逐列
                int p = dst.pixels[row + x];             // 像素
                int gray = XuMath.clampInt((((p >> 16) & 0xFF) * wr + ((p >> 8) & 0xFF) * wg + (p & 0xFF) * wb) / sum, 0, 255); // 加权
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF, gray, gray, gray); // 写灰
            }
        });
        return dst; // 返回
    }

    /**
     * 单通道盒式模糊：行列两遍前缀和，O(1)/像素，徐某最得意的优化之一。
     */
    private static int[] blurPlane(int[] plane, int w, int h, int r) { // 单通道模糊
        int[] tmp = new int[plane.length];                     // 横向结果
        IntStream.range(0, h).parallel().forEach(y -> {        // 每行独立
            int[] prefix = new int[w + 1];                     // 行前缀和
            int row = y * w;                                   // 行起点
            for (int x = 0; x < w; x++) {                      // 构建前缀
                prefix[x + 1] = prefix[x] + plane[row + x];    // 累加
            }
            for (int x = 0; x < w; x++) {                      // 逐列
                int l = Math.max(0, x - r);                    // 左界
                int rr = Math.min(w - 1, x + r);               // 右界
                tmp[row + x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 均值
            }
        });
        int[] out = new int[plane.length];                     // 纵向结果
        IntStream.range(0, w).parallel().forEach(x -> {        // 每列独立
            int[] prefix = new int[h + 1];                     // 列前缀和
            for (int y = 0; y < h; y++) {                      // 构建前缀
                prefix[y + 1] = prefix[y] + tmp[y * w + x];    // 累加
            }
            for (int y = 0; y < h; y++) {                      // 逐行
                int t = Math.max(0, y - r);                    // 上界
                int b = Math.min(h - 1, y + r);                // 下界
                out[y * w + x] = (prefix[b + 1] - prefix[t]) / (b - t + 1); // 均值
            }
        });
        return out; // 返回
    }

    // ---------------------------------------------------------------------
    // 模糊族
    // ---------------------------------------------------------------------

    /**
     * 盒式模糊（均值滤波），三个通道分别处理，保留 alpha。
     */
    public static XuBitmap boxBlur(XuBitmap src, int radius) { // 盒式模糊
        if (radius <= 0) {                                     // 半径非法
            return src.copy();                                 // 复制
        }
        int w = src.width;                                     // 宽
        int h = src.height;                                    // 高
        int r = Math.min(radius, Math.max(1, Math.max(w, h) / 2)); // 限幅
        XuBitmap dst = src.copy();                             // 结果
        int n = w * h;                                         // 像素数
        for (int ch = 0; ch < 3; ch++) {                       // 三个通道
            int shift = ch == 0 ? 16 : ch == 1 ? 8 : 0;        // 通道位偏移
            int[] plane = new int[n];                          // 单通道平面
            final int shiftFinal = shift;                      // 供 lambda
            IntStream.range(0, h).parallel().forEach(y -> {    // 提取
                int row = y * w;                               // 行
                for (int x = 0; x < w; x++) {                  // 逐列
                    plane[row + x] = (dst.pixels[row + x] >> shiftFinal) & 0xFF; // 取通道
                }
            });
            int[] blurred = blurPlane(plane, w, h, r);          // 模糊
            final int chFinal = ch;                            // 供 lambda
            IntStream.range(0, h).parallel().forEach(y -> {    // 写回
                int row = y * w;                               // 行
                for (int x = 0; x < w; x++) {                  // 逐列
                    int p = dst.pixels[row + x];               // 原像素
                    int rr = chFinal == 0 ? blurred[row + x] : (p >> 16) & 0xFF; // 红
                    int gg = chFinal == 1 ? blurred[row + x] : (p >> 8) & 0xFF;  // 绿
                    int bb = chFinal == 2 ? blurred[row + x] : p & 0xFF;         // 蓝
                    dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF, rr, gg, bb); // 合成
                }
            });
        }
        return dst; // 返回
    }

    /**
     * 均值滤波：半径 0 不处理，否则就是盒式模糊。
     */
    public static XuBitmap meanFilter(XuBitmap src, int radius) { // 均值
        return radius <= 0 ? src.copy() : boxBlur(src, radius);   // 复用
    }

    /**
     * 高斯模糊：三次盒式近似（σ 越大越平滑）。
     */
    public static XuBitmap gaussianBlur(XuBitmap src, double sigma) { // 高斯
        if (sigma <= 0.1) {                       // 太小
            return src.copy();                    // 复制
        }
        int r1 = Math.max(1, (int) Math.round(sigma * 0.75)); // 第一次半径
        int r2 = Math.max(1, (int) Math.round(sigma * 0.6));  // 第二次
        XuBitmap result = boxBlur(src, r1);       // 第一次
        result = boxBlur(result, r2);             // 第二次
        result = boxBlur(result, r1);             // 第三次
        return result;                            // 返回
    }

    /**
     * 动感模糊：沿角度方向做线性卷积。
     */
    public static XuBitmap motionBlur(XuBitmap src, double angleDegrees, int length) { // 动感模糊
        if (length <= 1) {                          // 无需
            return src.copy();                      // 复制
        }
        int w = src.width;                          // 宽
        int h = src.height;                         // 高
        double rad = angleDegrees * XuMath.DEG2RAD; // 转弧度
        double dx = Math.cos(rad);                  // 方向 x
        double dy = Math.sin(rad);                  // 方向 y
        int half = Math.max(1, length / 2);         // 半长
        XuBitmap dst = new XuBitmap(w, h);          // 输出
        IntStream.range(0, h).parallel().forEach(y -> { // 并行
            for (int x = 0; x < w; x++) {           // 逐列
                double r = 0, g = 0, b = 0, a = 0;  // 累加器
                for (int k = -half; k <= half; k++) { // 沿方向采样
                    int p = src.sampleBilinear(x + dx * k, y + dy * k); // 双线性
                    a += (p >> 24) & 0xFF;
                    r += (p >> 16) & 0xFF;
                    g += (p >> 8) & 0xFF;
                    b += p & 0xFF; // 累加
                }
                double n = half * 2 + 1;            // 样本数
                dst.pixels[y * w + x] = XuMath.argb((int) (a / n + 0.5), (int) (r / n + 0.5), (int) (g / n + 0.5), (int) (b / n + 0.5)); // 平均
            }
        });
        return dst; // 返回
    }

    /**
     * 径向模糊：从中心向外缩放采样，产生速度感。
     */
    public static XuBitmap radialBlur(XuBitmap src, int strength) { // 径向模糊
        if (strength <= 0) {                        // 无需
            return src.copy();                      // 复制
        }
        int w = src.width;                          // 宽
        int h = src.height;                         // 高
        double cx = (w - 1) / 2.0;                  // 中心 x
        double cy = (h - 1) / 2.0;                  // 中心 y
        int samples = Math.min(24, Math.max(4, strength)); // 采样数
        XuBitmap dst = new XuBitmap(w, h);          // 输出
        IntStream.range(0, h).parallel().forEach(y -> { // 并行
            for (int x = 0; x < w; x++) {           // 逐列
                double r = 0, g = 0, b = 0, a = 0;  // 累加
                for (int k = 0; k < samples; k++) { // 径向采样
                    double t = 1.0 - (double) k / samples * (strength / 100.0); // 缩放比例
                    int p = src.sampleBilinear(cx + (x - cx) * t, cy + (y - cy) * t); // 采样
                    a += (p >> 24) & 0xFF;
                    r += (p >> 16) & 0xFF;
                    g += (p >> 8) & 0xFF;
                    b += p & 0xFF; // 累加
                }
                dst.pixels[y * w + x] = XuMath.argb((int) (a / samples + 0.5), (int) (r / samples + 0.5), (int) (g / samples + 0.5), (int) (b / samples + 0.5)); // 平均
            }
        });
        return dst; // 返回
    }

    /**
     * 反锐化掩模：p + (p-blur)*amount，带最小差异阈值。
     */
    public static XuBitmap unsharpMask(XuBitmap src, double radius, double amount, double threshold) { // 锐化
        if (Math.abs(amount) <= 1e-6) {                 // 无需
            return src.copy();                          // 复制
        }
        XuBitmap blurred = gaussianBlur(src, Math.max(0.3, radius)); // 模糊版
        XuBitmap dst = src.copy();                      // 结果
        double thr = threshold * 2.55;                  // 阈值换算
        int w = src.width;                              // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                            // 行
            for (int x = 0; x < w; x++) {               // 逐列
                int p = dst.pixels[row + x];            // 原
                int bp = blurred.pixels[row + x];       // 模糊
                int dr = ((p >> 16) & 0xFF) - ((bp >> 16) & 0xFF); // 红差
                int dg = ((p >> 8) & 0xFF) - ((bp >> 8) & 0xFF);   // 绿差
                int db = (p & 0xFF) - (bp & 0xFF);                   // 蓝差
                int maxDiff = Math.max(Math.abs(dr), Math.max(Math.abs(dg), Math.abs(db))); // 最大差
                if (maxDiff < thr) {                    // 低于阈值
                    continue;                           // 不锐化
                }
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.clampInt((int) (((p >> 16) & 0xFF) + dr * amount), 0, 255),
                        XuMath.clampInt((int) (((p >> 8) & 0xFF) + dg * amount), 0, 255),
                        XuMath.clampInt((int) ((p & 0xFF) + db * amount), 0, 255)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 边缘保留降噪：3×3 双边权重，随后可做色度降噪。
     */
    public static XuBitmap denoise(XuBitmap src, double lumaAmount, double chroma) { // 降噪
        if (lumaAmount <= 0 && chroma <= 0) {           // 无需
            return src.copy();                          // 复制
        }
        int w = src.width;                              // 宽
        int h = src.height;                             // 高
        double sigma = Math.max(1.0, lumaAmount / 100.0 * 55.0); // 相似度阈值
        XuBitmap tmp = new XuBitmap(w, h);              // 中间结果
        IntStream.range(0, h).parallel().forEach(y -> { // 并行
            for (int x = 0; x < w; x++) {               // 逐列
                int center = src.pixels[y * w + x];     // 中心像素
                double sumR = 0, sumG = 0, sumB = 0, sumW = 0; // 加权
                for (int dy = -1; dy <= 1; dy++) {      // 3×3
                    for (int dx = -1; dx <= 1; dx++) {  // 3×3
                        int p = src.get(x + dx, y + dy); // 邻域
                        double diff = Math.abs(((p >> 16) & 0xFF) - ((center >> 16) & 0xFF))
                                + Math.abs(((p >> 8) & 0xFF) - ((center >> 8) & 0xFF))
                                + Math.abs((p & 0xFF) - (center & 0xFF)); // 颜色差
                        double weight = Math.exp(-(diff * diff) / (2 * sigma * sigma + 1e-6)); // 高斯权重
                        sumR += ((p >> 16) & 0xFF) * weight;
                        sumG += ((p >> 8) & 0xFF) * weight;
                        sumB += (p & 0xFF) * weight;
                        sumW += weight; // 累加
                    }
                }
                double keep = 1.0 - lumaAmount / 200.0; // 保留中心比例
                tmp.pixels[y * w + x] = XuMath.argb((center >> 24) & 0xFF,
                        XuMath.clampInt((int) (((center >> 16) & 0xFF) * keep + sumR / sumW * (1 - keep)), 0, 255),
                        XuMath.clampInt((int) (((center >> 8) & 0xFF) * keep + sumG / sumW * (1 - keep)), 0, 255),
                        XuMath.clampInt((int) ((center & 0xFF) * keep + sumB / sumW * (1 - keep)), 0, 255)); // 写入
            }
        });
        if (chroma > 0) {                               // 色度降噪
            XuBitmap blurred = boxBlur(tmp, 1);         // 轻微模糊
            double mix = chroma / 100.0 * 0.7;          // 混合比例
            XuBitmap out = tmp.copy();                  // 结果
            IntStream.range(0, h).parallel().forEach(y -> { // 并行
                int row = y * w;                        // 行
                for (int x = 0; x < w; x++) {           // 逐列
                    int p = tmp.pixels[row + x];        // 原
                    int bp = blurred.pixels[row + x];   // 模糊
                    double y0 = luma(p);                // 原亮度
                    double y1 = luma(bp);               // 模糊亮度
                    double dr = (((bp >> 16) & 0xFF) - y1) - (((p >> 16) & 0xFF) - y0); // 红色度差
                    double dg = (((bp >> 8) & 0xFF) - y1) - (((p >> 8) & 0xFF) - y0);   // 绿色度差
                    double db = ((bp & 0xFF) - y1) - ((p & 0xFF) - y0);                 // 蓝色度差
                    out.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                            XuMath.clampInt((int) (((p >> 16) & 0xFF) + dr * mix), 0, 255),
                            XuMath.clampInt((int) (((p >> 8) & 0xFF) + dg * mix), 0, 255),
                            XuMath.clampInt((int) ((p & 0xFF) + db * mix), 0, 255)); // 写入
                }
            });
            return out; // 返回色度结果
        }
        return tmp; // 返回亮度结果
    }

    /**
     * 清晰度/局部对比：大半径反锐化掩模。
     */
    public static XuBitmap clarity(XuBitmap src, double amount, int radius) { // 清晰度
        return Math.abs(amount) < 1e-6 ? src.copy() : unsharpMask(src, Math.max(2, radius), amount / 100.0 * 0.9, 0); // 复用
    }

    /**
     * 去雾：暗通道先验简化版；负值则加雾。
     */
    public static XuBitmap dehaze(XuBitmap src, double amount) { // 去雾
        if (Math.abs(amount) < 1e-6) {                // 无需
            return src.copy();                        // 复制
        }
        int w = src.width;                            // 宽
        int h = src.height;                           // 高
        int radius = Math.max(2, Math.min(w, h) / 40); // 雾估计半径
        XuBitmap veil = boxBlur(src, radius);         // 雾层
        double k = amount / 100.0;                    // 强度
        XuBitmap dst = src.copy();                    // 结果
        if (k < 0) {                                  // 加雾
            double mix = Math.min(1.0, -k) * 0.85;    // 混合比例
            IntStream.range(0, h).parallel().forEach(y -> { // 并行
                int row = y * w;                      // 行
                for (int x = 0; x < w; x++) {         // 逐列
                    int p = dst.pixels[row + x];      // 原
                    int v = veil.pixels[row + x];     // 雾
                    double tr = ((v >> 16) & 0xFF) * 0.55 + 245 * 0.45; // 目标雾色
                    double tg = ((v >> 8) & 0xFF) * 0.55 + 245 * 0.45;  // 目标雾色
                    double tb = (v & 0xFF) * 0.55 + 245 * 0.45;         // 目标雾色
                    dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                            XuMath.clampInt((int) (((p >> 16) & 0xFF) * (1 - mix) + tr * mix), 0, 255),
                            XuMath.clampInt((int) (((p >> 8) & 0xFF) * (1 - mix) + tg * mix), 0, 255),
                            XuMath.clampInt((int) ((p & 0xFF) * (1 - mix) + tb * mix), 0, 255)); // 写入
                }
            });
            return dst; // 返回
        }
        IntStream.range(0, h).parallel().forEach(y -> { // 去雾
            int row = y * w;                          // 行
            for (int x = 0; x < w; x++) {             // 逐列
                int p = dst.pixels[row + x];          // 原
                int v = veil.pixels[row + x];         // 雾
                int dark = Math.min((v >> 16) & 0xFF, Math.min((v >> 8) & 0xFF, v & 0xFF)); // 暗通道
                double t = XuMath.clamp(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0); // 透射率
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte((((p >> 16) & 0xFF) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15),
                        XuMath.unitToByte((((p >> 8) & 0xFF) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15),
                        XuMath.unitToByte(((p & 0xFF) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 3×3 卷积；grayResult 表示输出灰度。
     */
    public static XuBitmap convolve3x3(XuBitmap src, double[] kernel, double bias, boolean grayResult) { // 卷积
        int w = src.width;                          // 宽
        int h = src.height;                         // 高
        XuBitmap dst = new XuBitmap(w, h);          // 输出
        IntStream.range(0, h).parallel().forEach(y -> { // 并行
            for (int x = 0; x < w; x++) {           // 逐列
                double sumR = 0, sumG = 0, sumB = 0; // 累加
                for (int ky = -1; ky <= 1; ky++) {  // 核行
                    for (int kx = -1; kx <= 1; kx++) { // 核列
                        int p = src.get(x + kx, y + ky); // 邻域
                        double k = kernel[(ky + 1) * 3 + (kx + 1)]; // 系数
                        sumR += ((p >> 16) & 0xFF) * k;
                        sumG += ((p >> 8) & 0xFF) * k;
                        sumB += (p & 0xFF) * k; // 累加
                    }
                }
                int alpha = (src.pixels[y * w + x] >> 24) & 0xFF; // alpha
                if (grayResult) {                   // 灰度输出
                    int g = XuMath.clampInt((int) ((sumR + sumG + sumB) / 3.0 + bias + 0.5), 0, 255); // 平均
                    dst.pixels[y * w + x] = XuMath.argb(alpha, g, g, g); // 写灰
                } else {                            // 彩色输出
                    dst.pixels[y * w + x] = XuMath.argb(alpha,
                            XuMath.clampInt((int) (sumR + bias + 0.5), 0, 255),
                            XuMath.clampInt((int) (sumG + bias + 0.5), 0, 255),
                            XuMath.clampInt((int) (sumB + bias + 0.5), 0, 255)); // 写彩
                }
            }
        });
        return dst; // 返回
    }

    // ---------------------------------------------------------------------
    // 卷积/边缘/阈值
    // ---------------------------------------------------------------------

    /**
     * Sobel 边缘强度图（灰度）。
     */
    public static XuBitmap sobel(XuBitmap src) { // Sobel
        XuBitmap gray = toGrayscale(src, 1, 1, 1); // 先灰度
        int w = src.width;                         // 宽
        int h = src.height;                        // 高
        XuBitmap dst = new XuBitmap(w, h);         // 输出
        int[] kx = {-1, 0, 1, -2, 0, 2, -1, 0, 1}; // 横向核
        int[] ky = {-1, -2, -1, 0, 0, 0, 1, 2, 1}; // 纵向核
        IntStream.range(0, h).parallel().forEach(y -> { // 并行
            for (int x = 0; x < w; x++) {          // 逐列
                int gx = 0, gy = 0;                // 梯度
                for (int j = -1; j <= 1; j++) {    // 邻域行
                    for (int i = -1; i <= 1; i++) { // 邻域列
                        int v = (gray.get(x + i, y + j) >> 16) & 0xFF; // 灰度值
                        int idx = (j + 1) * 3 + (i + 1); // 核下标
                        gx += v * kx[idx];
                        gy += v * ky[idx]; // 累加梯度
                    }
                }
                int mag = XuMath.clampInt((int) Math.sqrt(gx * gx + gy * gy), 0, 255); // 幅值
                dst.pixels[y * w + x] = XuMath.argb(255, mag, mag, mag); // 写灰
            }
        });
        return dst; // 返回
    }

    /**
     * 把红色边缘叠加到彩图。
     */
    public static XuBitmap sobelOverlay(XuBitmap src, int threshold, double opacity) { // Sobel 叠加
        XuBitmap edges = sobel(src);                  // 边缘图
        XuBitmap dst = src.copy();                    // 结果
        double a = XuMath.clamp(opacity, 0, 1);       // 不透明度
        int w = src.width;                            // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                          // 行
            for (int x = 0; x < w; x++) {             // 逐列
                int e = (edges.pixels[row + x] >> 16) & 0xFF; // 边缘强度
                if (e < threshold) {                  // 低于阈值
                    continue;                         // 跳过
                }
                int p = dst.pixels[row + x];          // 原像素
                int r = XuMath.clampInt((int) (((p >> 16) & 0xFF) * (1 - a) + 255 * a), 0, 255); // 红
                int g = XuMath.clampInt((int) (((p >> 8) & 0xFF) * (1 - a) * 0.6 + ((p >> 8) & 0xFF) * 0.4), 0, 255); // 压绿
                int b = XuMath.clampInt((int) ((p & 0xFF) * (1 - a) * 0.6 + (p & 0xFF) * 0.4), 0, 255); // 压蓝
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF, r, g, b); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 固定阈值二值化（先灰度）。
     */
    public static XuBitmap thresholdFixed(XuBitmap src, int threshold) { // 二值化
        XuBitmap gray = toGrayscale(src, 1, 1, 1); // 灰度
        int w = src.width;                         // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                       // 行
            for (int x = 0; x < w; x++) {          // 逐列
                int p = gray.pixels[row + x];      // 像素
                int v = ((p >> 16) & 0xFF) > threshold ? 255 : 0; // 二值
                gray.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF, v, v, v); // 写入
            }
        });
        return gray; // 返回
    }

    /**
     * 自适应阈值：隔点采样求平均亮度作为阈值；usedThreshold[0] 回传阈值。
     */
    public static XuBitmap thresholdAdaptive(XuBitmap src, int[] usedThreshold) { // 自适应阈值
        XuBitmap gray = toGrayscale(src, 1, 1, 1); // 灰度
        long sum = 0;                              // 累加
        int count = 0;                             // 计数
        for (int y = 0; y < gray.height; y += 2) { // 隔行
            for (int x = 0; x < gray.width; x += 2) { // 隔列
                sum += (gray.pixels[y * gray.width + x] >> 16) & 0xFF; // 累加
                count++;                           // 计数
            }
        }
        int t = count > 0 ? (int) (sum / count) : 128; // 平均
        if (usedThreshold != null && usedThreshold.length > 0) { // 回传
            usedThreshold[0] = t;              // 写回
        }
        return thresholdFixed(gray, t);        // 复用
    }

    /**
     * 色调分离：把 256 级压成 levels 级。
     */
    public static XuBitmap posterize(XuBitmap src, int levels) { // 色调分离
        int n = XuMath.clampInt(levels, 2, 32); // 级数
        int[] lut = new int[256];               // 表
        for (int i = 0; i < 256; i++) {         // 构建
            int level = (int) Math.round(i / 255.0 * (n - 1)); // 量化
            lut[i] = (int) Math.round((double) level / (n - 1) * 255.0); // 反量化
        }
        return applyChannelLuts(src, lut, lut, lut); // 应用
    }

    /**
     * 伪彩色：亮度映射到紫→红→黄→绿→青。
     */
    public static XuBitmap pseudoColor(XuBitmap src) { // 伪彩色
        XuBitmap dst = src.copy();                     // 结果
        int w = src.width;                             // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                           // 行
            for (int x = 0; x < w; x++) {              // 逐列
                int p = dst.pixels[row + x];           // 像素
                double l = luma(p) / 255.0;            // 亮度
                double hue = 270.0 - 270.0 * l;        // 色相
                double[] rgb = XuMath.hsvToRgb(hue, 0.85, XuMath.clamp(0.25 + l * 0.9, 0, 1)); // HSV
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF, XuMath.unitToByte(rgb[0]), XuMath.unitToByte(rgb[1]), XuMath.unitToByte(rgb[2])); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 对数变换：提亮暗部，参数控制与线性混合比例。
     */
    public static XuBitmap toneLog(XuBitmap src, double strength) { // 对数
        double k = XuMath.clamp(strength, 0, 1);       // 强度
        double denom = Math.log(1.0 + 255.0);          // 归一化分母
        int[] lut = new int[256];                      // 表
        for (int i = 0; i < 256; i++) {                // 构建
            double logV = Math.log(1.0 + i) / denom * 255.0; // 对数曲线
            lut[i] = XuMath.unitToByte(XuMath.lerp(i / 255.0, logV / 255.0, k)); // 混合
        }
        return applyChannelLuts(src, lut, lut, lut);   // 应用
    }

    /**
     * 反色。
     */
    public static XuBitmap invert(XuBitmap src) { // 反色
        int[] lut = new int[256];                 // 表
        for (int i = 0; i < 256; i++) {           // 构建
            lut[i] = 255 - i;                     // 反相
        }
        return applyChannelLuts(src, lut, lut, lut); // 应用
    }

    /**
     * 分段线性对比拉伸。
     */
    public static XuBitmap contrastStretch(XuBitmap src, int param) { // 拉伸
        double knee = XuMath.clamp(param / 100.0, 0.05, 0.45); // 拐点
        int[] lut = new int[256];                              // 表
        for (int i = 0; i < 256; i++) {                        // 构建
            double x = i / 255.0;                              // 输入
            double y;                                          // 输出
            if (x < knee) {                                    // 暗部
                y = x * 0.5;                                   // 压暗
            } else if (x > 1.0 - knee) {                       // 亮部
                y = 1.0 - (1.0 - x) * 0.5;                     // 提亮
            } else {                                           // 中间
                y = 0.5 + (x - 0.5) * 1.6;                     // 拉开
            }
            lut[i] = XuMath.unitToByte(y);                     // 写入
        }
        return applyChannelLuts(src, lut, lut, lut);           // 应用
    }

    /**
     * 像素化：块内取平均色。
     */
    public static XuBitmap pixelate(XuBitmap src, int block) { // 像素化
        int b = XuMath.clampInt(block, 2, 256); // 块大小
        int w = src.width;                      // 宽
        int h = src.height;                     // 高
        XuBitmap dst = new XuBitmap(w, h);      // 输出
        for (int by = 0; by < h; by += b) {     // 逐块行
            for (int bx = 0; bx < w; bx += b) { // 逐块列
                int x1 = Math.min(w, bx + b);   // 块右界
                int y1 = Math.min(h, by + b);   // 块下界
                long r = 0, g = 0, bl = 0, a = 0, n = 0; // 累加
                for (int y = by; y < y1; y++) { // 块内行
                    for (int x = bx; x < x1; x++) { // 块内列
                        int p = src.pixels[y * w + x]; // 像素
                        r += (p >> 16) & 0xFF;
                        g += (p >> 8) & 0xFF;
                        bl += p & 0xFF;
                        a += (p >> 24) & 0xFF;
                        n++; // 累加
                    }
                }
                int avg = XuMath.argb((int) (a / n), (int) (r / n), (int) (g / n), (int) (bl / n)); // 平均色
                for (int y = by; y < y1; y++) { // 块内行
                    for (int x = bx; x < x1; x++) { // 块内列
                        dst.pixels[y * w + x] = avg; // 填充
                    }
                }
            }
        }
        return dst; // 返回
    }

    /**
     * 浮雕。
     */
    public static XuBitmap emboss(XuBitmap src) { // 浮雕
        return convolve3x3(src, new double[]{-2, -1, 0, -1, 1, 1, 0, 1, 2}, 128.0, true); // 经典核
    }

    /**
     * 素描：灰度反相模糊后做颜色减淡。
     */
    public static XuBitmap sketch(XuBitmap src) { // 素描
        XuBitmap gray = toGrayscale(src, 1, 1, 1); // 灰度
        XuBitmap inv = invert(gray);               // 反相
        XuBitmap blurred = gaussianBlur(inv, 6.0); // 大模糊
        int w = src.width;                         // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                       // 行
            for (int x = 0; x < w; x++) {          // 逐列
                int g = (gray.pixels[row + x] >> 16) & 0xFF; // 灰度
                int b = (blurred.pixels[row + x] >> 16) & 0xFF; // 模糊
                int dodge = b >= 255 ? 255 : Math.min(255, (int) (g * 255.0 / (255 - b + 1))); // 颜色减淡
                gray.pixels[row + x] = XuMath.argb((gray.pixels[row + x] >> 24) & 0xFF, dodge, dodge, dodge); // 写入
            }
        });
        return gray; // 返回
    }

    /**
     * 双色调：按亮度在两种颜色间插值。
     */
    public static XuBitmap duotone(XuBitmap src, int shadow, int highlight) { // 双色调
        XuBitmap dst = src.copy(); // 结果
        int sr = (shadow >> 16) & 0xFF, sg = (shadow >> 8) & 0xFF, sb = shadow & 0xFF; // 暗部色
        int hr = (highlight >> 16) & 0xFF, hg = (highlight >> 8) & 0xFF, hb = highlight & 0xFF; // 亮部色
        int w = src.width; // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w; // 行
            for (int x = 0; x < w; x++) { // 逐列
                int p = dst.pixels[row + x]; // 像素
                double t = luma(p) / 255.0;  // 亮度
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        (int) (sr + (hr - sr) * t), (int) (sg + (hg - sg) * t), (int) (sb + (hb - sb) * t)); // 插值
            }
        });
        return dst; // 返回
    }

    /**
     * 暗角：smoothstep 径向遮罩，正数压暗负数提亮。
     */
    public static XuBitmap vignette(XuBitmap src, double amount, double midpoint, double feather) { // 暗角
        if (Math.abs(amount) < 1e-6) { // 无需
            return src.copy();         // 复制
        }
        int w = src.width;             // 宽
        int h = src.height;            // 高
        double cx = (w - 1) / 2.0;     // 中心 x
        double cy = (h - 1) / 2.0;     // 中心 y
        double maxDist = Math.sqrt(cx * cx + cy * cy); // 最大距离
        double mid = XuMath.clamp(midpoint / 100.0, 0.05, 0.95); // 起始
        double featherK = XuMath.clamp(feather / 100.0, 0.01, 1.0); // 羽化
        double strength = amount / 100.0; // 强度
        XuBitmap dst = src.copy();     // 结果
        IntStream.range(0, h).parallel().forEach(y -> { // 并行
            int row = y * w;           // 行
            for (int x = 0; x < w; x++) { // 逐列
                double dx = (x - cx) / maxDist; // 归一 x
                double dy = (y - cy) / maxDist; // 归一 y
                double dist = Math.sqrt(dx * dx + dy * dy); // 距离
                double t = XuMath.smoothStep(mid, mid + featherK, dist); // 遮罩
                double factor = 1.0 + strength * t; // 增益
                int p = dst.pixels[row + x]; // 像素
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte(((p >> 16) & 0xFF) / 255.0 * factor),
                        XuMath.unitToByte(((p >> 8) & 0xFF) / 255.0 * factor),
                        XuMath.unitToByte((p & 0xFF) / 255.0 * factor)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 柔光：高光模糊后屏幕叠加。
     */
    public static XuBitmap softGlow(XuBitmap src, double threshold, double amount, double radius) { // 柔光
        if (amount <= 0) {                            // 无强度
            return src.copy();                        // 复制
        }
        XuBitmap blurred = gaussianBlur(src, Math.max(2.0, radius)); // 模糊
        double thr = XuMath.clamp(threshold / 100.0, 0, 1); // 阈值
        double k = XuMath.clamp(amount / 100.0, 0, 1);      // 强度
        XuBitmap dst = src.copy();                          // 结果
        int w = src.width;                                  // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                                // 行
            for (int x = 0; x < w; x++) {                   // 逐列
                int p = dst.pixels[row + x];                // 原
                int b = blurred.pixels[row + x];            // 模糊
                double mask = XuMath.smoothStep(thr, 1.0, luma(b) / 255.0); // 高光掩膜
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte((((p >> 16) & 0xFF) + ((b >> 16) & 0xFF) * mask * k * 0.6) / 255.0),
                        XuMath.unitToByte((((p >> 8) & 0xFF) + ((b >> 8) & 0xFF) * mask * k * 0.6) / 255.0),
                        XuMath.unitToByte(((p & 0xFF) + (b & 0xFF) * mask * k * 0.6) / 255.0)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 光晕：高光溢出偏红。
     */
    public static XuBitmap halation(XuBitmap src, double amount, double scale, double protectEv) { // 光晕
        if (amount <= 0) { // 无强度
            return src.copy(); // 复制
        }
        double k = XuMath.clamp(amount / 100.0, 0, 1); // 强度
        double sigma = Math.max(2.0, Math.min(src.width, src.height) / 90.0 * scale); // 扩散
        XuBitmap blurred = gaussianBlur(src, sigma);   // 模糊高光
        double protect = XuMath.clamp(1.0 - protectEv / 10.0, 0.15, 1.0); // 保护
        XuBitmap dst = src.copy();                     // 结果
        int w = src.width;                             // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;                           // 行
            for (int x = 0; x < w; x++) {              // 逐列
                int p = dst.pixels[row + x];           // 原
                int b = blurred.pixels[row + x];       // 模糊
                double mask = XuMath.smoothStep(0.55, 1.0, luma(b) / 255.0) * protect; // 掩膜
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.clampInt((int) (((p >> 16) & 0xFF) + 200 * mask * k), 0, 255),
                        XuMath.clampInt((int) (((p >> 8) & 0xFF) + 70 * mask * k), 0, 255),
                        XuMath.clampInt((int) ((p & 0xFF) + 25 * mask * k), 0, 255)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 眩光：大面积高光泛白。
     */
    public static XuBitmap glare(XuBitmap src, double amount, double threshold) { // 眩光
        if (amount <= 0) { // 无强度
            return src.copy(); // 复制
        }
        double k = XuMath.clamp(amount / 100.0, 0, 1); // 强度
        XuBitmap blurred = gaussianBlur(src, Math.max(6.0, Math.min(src.width, src.height) / 25.0)); // 大模糊
        double thr = XuMath.clamp(threshold / 100.0, 0, 1); // 阈值
        XuBitmap dst = src.copy(); // 结果
        int w = src.width; // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w; // 行
            for (int x = 0; x < w; x++) { // 逐列
                int p = dst.pixels[row + x]; // 原
                int b = blurred.pixels[row + x]; // 模糊
                double mask = XuMath.smoothStep(thr, 1.0, luma(b) / 255.0); // 掩膜
                int add = (int) (255 * mask * k * 0.5); // 泛白量
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.clampInt(((p >> 16) & 0xFF) + add, 0, 255),
                        XuMath.clampInt(((p >> 8) & 0xFF) + add, 0, 255),
                        XuMath.clampInt((p & 0xFF) + add, 0, 255)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 柔光镜：模糊混合 + 类型色偏。
     */
    public static XuBitmap diffusion(XuBitmap src, int type, double strength) { // 柔光镜
        if (strength <= 0) { // 无强度
            return src.copy(); // 复制
        }
        double k = XuMath.clamp(strength / 100.0, 0, 1); // 强度
        XuBitmap blurred = gaussianBlur(src, Math.max(2.0, Math.min(src.width, src.height) / 120.0)); // 模糊
        double tr, tg, tb; // 色偏
        if (type == 0) { // 黑柔偏暖
            tr = 1.05;
            tg = 1.00;
            tb = 0.94; // 赋值
        } else if (type == 1) { // 白柔
            tr = 1.02;
            tg = 1.02;
            tb = 1.02; // 赋值
        } else { // 珠光
            tr = 1.04;
            tg = 0.98;
            tb = 1.06; // 赋值
        }
        XuBitmap dst = src.copy(); // 结果
        int w = src.width; // 宽
        double ftr = tr, ftg = tg, ftb = tb; // 捕获
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w; // 行
            for (int x = 0; x < w; x++) { // 逐列
                int p = dst.pixels[row + x]; // 原
                int b = blurred.pixels[row + x]; // 模糊
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte((((p >> 16) & 0xFF) * (1 - k * 0.6) + ((b >> 16) & 0xFF) * k * 0.6 * ftr) / 255.0),
                        XuMath.unitToByte((((p >> 8) & 0xFF) * (1 - k * 0.6) + ((b >> 8) & 0xFF) * k * 0.6 * ftg) / 255.0),
                        XuMath.unitToByte(((p & 0xFF) * (1 - k * 0.6) + (b & 0xFF) * k * 0.6 * ftb) / 255.0)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 场景宽容度映射：压缩高光/阴影两端。
     */
    public static XuBitmap sceneLatitude(XuBitmap src, double highlightRoom, double shadowRoom, double rolloff) { // 宽容度
        if (Math.abs(highlightRoom) < 1e-6 && Math.abs(shadowRoom) < 1e-6) { // 无需
            return src.copy(); // 复制
        }
        double m = Math.max(1.0, rolloff); // 过渡指数
        XuBitmap dst = src.copy();         // 结果
        int w = src.width;                 // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;               // 行
            for (int x = 0; x < w; x++) {  // 逐列
                int p = dst.pixels[row + x]; // 像素
                double r = ((p >> 16) & 0xFF) / 255.0; // 红
                double g = ((p >> 8) & 0xFF) / 255.0;  // 绿
                double b = (p & 0xFF) / 255.0;         // 蓝
                double l = XuMath.luma709f(r, g, b);   // 亮度
                double mapped = l;                     // 映射值
                if (highlightRoom > 0 && l > 0.5) {    // 高光压缩
                    mapped = 0.5 + 0.5 * Math.pow((l - 0.5) / 0.5, 1.0 / (1.0 + highlightRoom * 0.25)); // 公式
                }
                if (shadowRoom > 0 && l < 0.5) {       // 阴影提亮
                    mapped = 0.5 - 0.5 * Math.pow((0.5 - l) / 0.5, 1.0 + shadowRoom * 0.25); // 公式
                }
                double ratio = l > 1e-5 ? mapped / l : 1.0; // 比例
                double scaled = 1.0 + (ratio - 1.0) / m;   // rolloff 调整
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte(r * scaled), XuMath.unitToByte(g * scaled), XuMath.unitToByte(b * scaled)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 对比遮罩：低频亮度掩膜拉开层次。
     */
    public static XuBitmap contrastMask(XuBitmap src, double highlights, double shadows) { // 对比遮罩
        if (Math.abs(highlights) < 1e-6 && Math.abs(shadows) < 1e-6) { // 无需
            return src.copy(); // 复制
        }
        XuBitmap baseBlur = gaussianBlur(src, Math.max(8.0, Math.min(src.width, src.height) / 18.0)); // 低频
        double hi = highlights / 100.0;    // 高光系数
        double sh = shadows / 100.0;       // 阴影系数
        XuBitmap dst = src.copy();         // 结果
        int w = src.width;                 // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w;               // 行
            for (int x = 0; x < w; x++) {  // 逐列
                int p = dst.pixels[row + x]; // 原
                int bp = baseBlur.pixels[row + x]; // 低频
                double local = luma(bp) / 255.0; // 局部亮度
                double highMask = XuMath.smoothStep(0.5, 1.0, local); // 高光权重
                double delta = hi * highMask * 55.0 + sh * (1 - highMask) * 55.0; // 增益
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.clampInt((int) (((p >> 16) & 0xFF) + delta), 0, 255),
                        XuMath.clampInt((int) (((p >> 8) & 0xFF) + delta), 0, 255),
                        XuMath.clampInt((int) ((p & 0xFF) + delta), 0, 255)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 胶片颗粒：哈希噪声，中间调最明显。
     */
    public static XuBitmap filmGrain(XuBitmap src, double amount, double size, double roughness, double colorRatio) { // 颗粒
        if (amount <= 0) { // 无强度
            return src.copy(); // 复制
        }
        int w = src.width; // 宽
        int h = src.height; // 高
        double k = XuMath.clamp(amount / 100.0, 0, 1) * 42.0; // 基础幅度
        double block = XuMath.clamp(size, 0.5, 4.0);         // 颗粒尺寸
        double rough = XuMath.clamp(roughness / 100.0, 0, 1); // 粗糙度
        double color = XuMath.clamp(colorRatio / 100.0, 0, 1); // 彩色比例
        int step = Math.max(1, (int) Math.round(block * 1.5)); // 采样步长
        XuBitmap dst = src.copy(); // 结果
        IntStream.range(0, h).parallel().forEach(y -> { // 并行
            int row = y * w; // 行
            for (int x = 0; x < w; x++) { // 逐列
                int p = dst.pixels[row + x]; // 像素
                double l = luma(p) / 255.0;  // 亮度
                double weight = 0.35 + 0.65 * (1.0 - Math.abs(l - 0.5) * 2.0); // 中间调最明显
                double n0 = XuMath.noiseHash(x / step, y / step, 1337); // 单色噪声
                double n1 = XuMath.noiseHash(x / step, y / step, 7331); // 彩色噪声
                double n2 = XuMath.noiseHash(x / step, y / step, 4242); // 彩色噪声
                double mono = n0 * k * weight * (1.0 - rough * 0.3); // 单色颗粒
                double cr = XuMath.lerp(mono, n1 * k * weight, color); // 红
                double cg = XuMath.lerp(mono, n2 * k * weight, color); // 绿
                double cb = XuMath.lerp(mono, n0 * k * weight, color); // 蓝
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.clampInt((int) (((p >> 16) & 0xFF) + cr), 0, 255),
                        XuMath.clampInt((int) (((p >> 8) & 0xFF) + cg), 0, 255),
                        XuMath.clampInt((int) ((p & 0xFF) + cb), 0, 255)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 八色区 HSL：45 度一区，环形距离权重。
     */
    public static XuBitmap applyHslBands(XuBitmap src, double[] hue, double[] sat, double[] lum) { // HSL 八区
        XuBitmap dst = src.copy(); // 结果
        int w = src.width; // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w; // 行
            for (int x = 0; x < w; x++) { // 逐列
                int p = dst.pixels[row + x]; // 像素
                double r = ((p >> 16) & 0xFF) / 255.0; // 红
                double g = ((p >> 8) & 0xFF) / 255.0;  // 绿
                double b = (p & 0xFF) / 255.0;         // 蓝
                double[] hsv = XuMath.rgbToHsv(r, g, b); // HSV
                double h = hsv[0]; // 色相
                double s = hsv[1]; // 饱和
                double v = hsv[2]; // 明度
                int band = XuMath.clampInt((int) (h / 45.0), 0, 7); // 色区
                double center = band * 45.0 + 22.5; // 中心
                double distance = Math.abs(h - center); // 距离
                if (distance > 180) { // 环形
                    distance = 360 - distance; // 取另一边
                }
                double weight = Math.max(0, 1.0 - distance / 30.0); // 权重
                if (weight > 0) { // 有效
                    h = (h + hue[band] * 0.3 * weight + 360) % 360; // 色相
                    s = XuMath.clamp(s * (1 + sat[band] / 100.0 * weight), 0, 1); // 饱和
                    v = XuMath.clamp(v * (1 + lum[band] / 100.0 * weight), 0, 1); // 明度
                    double[] rgb = XuMath.hsvToRgb(h, s, v); // 转回
                    r = rgb[0];
                    g = rgb[1];
                    b = rgb[2]; // 取回
                }
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF, XuMath.unitToByte(r), XuMath.unitToByte(g), XuMath.unitToByte(b)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 分离色调：阴影/高光各染一种色相。
     */
    public static XuBitmap applySplitTone(XuBitmap src, double shadowHue, double shadowSat, double highlightHue, double highlightSat, double balance) { // 分离色调
        if (shadowSat <= 0 && highlightSat <= 0) { // 无需
            return src.copy(); // 复制
        }
        double[] sc = XuMath.hsvToRgb(shadowHue, 1, 1);    // 阴影色
        double[] hc = XuMath.hsvToRgb(highlightHue, 1, 1); // 高光色
        double split = XuMath.clamp(0.5 + balance / 200.0, 0, 1); // 分界
        double sAmount = XuMath.clamp(shadowSat / 100.0, 0, 1) * 0.35; // 阴影强度
        double hAmount = XuMath.clamp(highlightSat / 100.0, 0, 1) * 0.35; // 高光强度
        XuBitmap dst = src.copy(); // 结果
        int w = src.width; // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w; // 行
            for (int x = 0; x < w; x++) { // 逐列
                int p = dst.pixels[row + x]; // 像素
                double l = luma(p) / 255.0; // 亮度
                double shadowMask = (1 - XuMath.smoothStep(0, split, l)) * sAmount; // 阴影权重
                double highMask = XuMath.smoothStep(split, 1, l) * hAmount;        // 高光权重
                double r = ((p >> 16) & 0xFF) * (1 - shadowMask - highMask) + sc[0] * 255 * shadowMask + hc[0] * 255 * highMask; // 红
                double g = ((p >> 8) & 0xFF) * (1 - shadowMask - highMask) + sc[1] * 255 * shadowMask + hc[1] * 255 * highMask;  // 绿
                double b = (p & 0xFF) * (1 - shadowMask - highMask) + sc[2] * 255 * shadowMask + hc[2] * 255 * highMask;          // 蓝
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.clampInt((int) r, 0, 255), XuMath.clampInt((int) g, 0, 255), XuMath.clampInt((int) b, 0, 255)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 三色调平衡：阴影/中间调/高光各加 RGB 偏移。
     */
    public static XuBitmap applyColorBalance(XuBitmap src, double[] shadow, double[] mid, double[] high) { // 颜色平衡
        XuBitmap dst = src.copy(); // 结果
        int w = src.width; // 宽
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w; // 行
            for (int x = 0; x < w; x++) { // 逐列
                int p = dst.pixels[row + x]; // 像素
                double l = luma(p) / 255.0; // 亮度
                double sw = (1 - l) * (1 - l); // 阴影权重
                double mw = 1 - Math.abs(l - 0.5) * 2; // 中间调权重
                double hw = l * l; // 高光权重
                double r = ((p >> 16) & 0xFF) + (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2; // 红偏移
                double g = ((p >> 8) & 0xFF) + (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2;  // 绿偏移
                double b = (p & 0xFF) + (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2;          // 蓝偏移
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte(r / 255.0), XuMath.unitToByte(g / 255.0), XuMath.unitToByte(b / 255.0)); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 灰世界白平衡：返回三通道增益 {r,g,b}。
     */
    public static double[] estimateGrayWorld(XuBitmap src) { // 灰世界
        long sumR = 0, sumG = 0, sumB = 0, count = 0; // 累加
        int stepX = Math.max(1, src.width / 320);      // 横向步长
        int stepY = Math.max(1, src.height / 240);     // 纵向步长
        for (int y = 0; y < src.height; y += stepY) {  // 隔行
            for (int x = 0; x < src.width; x += stepX) { // 隔列
                int p = src.pixels[y * src.width + x]; // 像素
                int l = (int) luma(p);                // 亮度
                if (l < 20 || l > 240) {              // 排除极黑极白
                    continue;                         // 跳过
                }
                sumR += (p >> 16) & 0xFF;
                sumG += (p >> 8) & 0xFF;
                sumB += p & 0xFF;
                count++; // 累加
            }
        }
        double avgR = count > 0 ? (double) sumR / count : 128; // 平均
        double avgG = count > 0 ? (double) sumG / count : 128; // 平均
        double avgB = count > 0 ? (double) sumB / count : 128; // 平均
        double gray = (avgR + avgG + avgB) / 3.0;              // 目标灰
        return new double[]{ // 返回三增益
                XuMath.clamp(gray / Math.max(1.0, avgR), 0.4, 2.5), // 红
                XuMath.clamp(gray / Math.max(1.0, avgG), 0.4, 2.5), // 绿
                XuMath.clamp(gray / Math.max(1.0, avgB), 0.4, 2.5)  // 蓝
        };
    }

    /**
     * 自动曝光：中位亮度 → EV。
     */
    public static double estimateAutoExposureEv(XuBitmap src) { // 自动曝光
        int stepX = Math.max(1, src.width / 400); // 横向步长
        int stepY = Math.max(1, src.height / 300); // 纵向步长
        List<Integer> samples = new ArrayList<>(); // 样本
        for (int y = 0; y < src.height; y += stepY) { // 隔行
            for (int x = 0; x < src.width; x += stepX) { // 隔列
                samples.add((int) luma(src.pixels[y * src.width + x])); // 收集亮度
            }
        }
        if (samples.isEmpty()) { // 无样本
            return 0;            // 不调整
        }
        Collections.sort(samples); // 排序
        double median = Math.max(1.0, samples.get(samples.size() / 2)); // 中位
        return XuMath.clamp(Math.log(0.46 * 255.0 / median) / Math.log(2.0), -3, 3); // EV
    }

    /**
     * 统计直方图。
     */
    public static Histogram histogram(XuBitmap src) { // 直方图
        Histogram hg = new Histogram(); // 结果
        int w = src.width;             // 宽
        int h = src.height;            // 高
        int threads = Math.max(1, Runtime.getRuntime().availableProcessors()); // 线程数
        int[][] local = new int[threads * 4][256]; // 每个线程四条曲线
        IntStream.range(0, h).parallel().forEach(y -> { // 并行行
            int tid = (int) (Thread.currentThread().getId() % threads); // 线程槽位
            int rBase = tid * 4; // 四条曲线的基址
            int row = y * w; // 行
            int[] lr = local[rBase];     // 红
            int[] lg = local[rBase + 1]; // 绿
            int[] lb = local[rBase + 2]; // 蓝
            int[] ll = local[rBase + 3]; // 亮度
            for (int x = 0; x < w; x++) { // 逐列
                int p = src.pixels[row + x]; // 像素
                lr[(p >> 16) & 0xFF]++; // 红计数
                lg[(p >> 8) & 0xFF]++;  // 绿计数
                lb[p & 0xFF]++;         // 蓝计数
                ll[XuMath.clampInt((int) luma(p), 0, 255)]++; // 亮度计数
            }
        });
        for (int t = 0; t < threads; t++) { // 合并
            int base = t * 4; // 基址
            for (int i = 0; i < 256; i++) { // 256 桶
                hg.red[i] += local[base][i];     // 红
                hg.green[i] += local[base + 1][i]; // 绿
                hg.blue[i] += local[base + 2][i];  // 蓝
                hg.luma[i] += local[base + 3][i];  // 亮度
            }
        }
        for (int i = 0; i < 256; i++) { // 求最大值
            hg.maxCount = Math.max(hg.maxCount, Math.max(hg.red[i], Math.max(hg.green[i], hg.blue[i]))); // 更新
        }
        return hg; // 返回
    }

    /**
     * 平均颜色（采样加速）。
     */
    public static int averageColor(XuBitmap src) { // 平均色
        long r = 0, g = 0, b = 0, n = 0; // 累加
        int stepX = Math.max(1, src.width / 200); // 步长
        int stepY = Math.max(1, src.height / 200); // 步长
        for (int y = 0; y < src.height; y += stepY) { // 隔行
            for (int x = 0; x < src.width; x += stepX) { // 隔列
                int p = src.pixels[y * src.width + x]; // 像素
                r += (p >> 16) & 0xFF;
                g += (p >> 8) & 0xFF;
                b += p & 0xFF;
                n++; // 累加
            }
        }
        return n > 0 ? XuMath.argb(255, (int) (r / n), (int) (g / n), (int) (b / n)) : 0; // 平均
    }

    /**
     * 色彩空间转换：sRGB → 目标空间（矩阵 + 目标 gamma）。
     */
    public static XuBitmap convertColorSpace(XuBitmap src, String targetSpace) { // 色彩空间
        String space = (targetSpace == null ? "sRGB" : targetSpace).trim(); // 目标
        if (space.isEmpty() || space.equalsIgnoreCase("sRGB")) { // 无需
            return src.copy(); // 复制
        }
        double[] target; // 目标矩阵
        double gamma;    // 目标伽马
        if (space.equalsIgnoreCase("AdobeRGB")) { // AdobeRGB
            target = new double[]{0.5767309, 0.1855540, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085}; // 矩阵
            gamma = 2.19921875; // 伽马
        } else if (space.equalsIgnoreCase("ProPhoto") || space.equalsIgnoreCase("ProPhoto RGB")) { // ProPhoto
            target = new double[]{0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.8252100}; // 矩阵
            gamma = 1.8; // 伽马
        } else if (space.equalsIgnoreCase("DisplayP3") || space.equalsIgnoreCase("P3")) { // P3
            target = new double[]{0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444}; // 矩阵
            gamma = 2.2; // 伽马
        } else if (space.equalsIgnoreCase("Rec2020") || space.equalsIgnoreCase("BT.2020")) { // 2020
            target = new double[]{0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851}; // 矩阵
            gamma = 2.2; // 伽马
        } else { // 未知空间
            return src.copy(); // 不转
        }
        double[] srgb = {0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920, 0.9503041}; // sRGB→XYZ
        double[] inv = invert3x3(target); // 目标逆矩阵
        double[] combo = new double[9];   // 组合矩阵
        for (int i = 0; i < 3; i++) {     // 行
            for (int j = 0; j < 3; j++) { // 列
                combo[i * 3 + j] = 0;       // 清零
                for (int k = 0; k < 3; k++) { // 累乘
                    combo[i * 3 + j] += inv[i * 3 + k] * srgb[k * 3 + j]; // 矩阵乘
                }
            }
        }
        XuBitmap dst = src.copy(); // 结果
        int w = src.width; // 宽
        double fg = gamma; // 捕获
        IntStream.range(0, src.height).parallel().forEach(y -> { // 并行
            int row = y * w; // 行
            for (int x = 0; x < w; x++) { // 逐列
                int p = dst.pixels[row + x]; // 像素
                double r = XuMath.srgbToLinear(((p >> 16) & 0xFF) / 255.0); // 线性化
                double g = XuMath.srgbToLinear(((p >> 8) & 0xFF) / 255.0);  // 线性化
                double b = XuMath.srgbToLinear((p & 0xFF) / 255.0);         // 线性化
                double rr = combo[0] * r + combo[1] * g + combo[2] * b; // 目标红
                double gg = combo[3] * r + combo[4] * g + combo[5] * b; // 目标绿
                double bb = combo[6] * r + combo[7] * g + combo[8] * b; // 目标蓝
                dst.pixels[row + x] = XuMath.argb((p >> 24) & 0xFF,
                        XuMath.unitToByte(Math.pow(XuMath.clamp(rr, 0, 1), 1.0 / fg)),
                        XuMath.unitToByte(Math.pow(XuMath.clamp(gg, 0, 1), 1.0 / fg)),
                        XuMath.unitToByte(Math.pow(XuMath.clamp(bb, 0, 1), 1.0 / fg))); // 写入
            }
        });
        return dst; // 返回
    }

    /**
     * 内部：3×3 求逆。
     */
    private static double[] invert3x3(double[] m) { // 矩阵求逆
        double det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]); // 行列式
        if (Math.abs(det) < 1e-12) { // 奇异
            return new double[]{1, 0, 0, 0, 1, 0, 0, 0, 1}; // 单位矩阵
        }
        double id = 1.0 / det; // 逆行列式
        return new double[]{ // 伴随矩阵乘逆行列式
                (m[4] * m[8] - m[5] * m[7]) * id, (m[2] * m[7] - m[1] * m[8]) * id, (m[1] * m[5] - m[2] * m[4]) * id,
                (m[5] * m[6] - m[3] * m[8]) * id, (m[0] * m[8] - m[2] * m[6]) * id, (m[2] * m[3] - m[0] * m[5]) * id,
                (m[3] * m[7] - m[4] * m[6]) * id, (m[1] * m[6] - m[0] * m[7]) * id, (m[0] * m[4] - m[1] * m[3]) * id
        };
    }

    /**
     * 直方图数据：RGB + 亮度四条 256 桶曲线。
     */
    public static class Histogram { // 直方图容器
        /**
         * 红通道计数。
         */
        public final int[] red = new int[256]; // 256 桶
        /**
         * 绿通道计数。
         */
        public final int[] green = new int[256]; // 256 桶
        /**
         * 蓝通道计数。
         */
        public final int[] blue = new int[256]; // 256 桶
        /**
         * 亮度计数。
         */
        public final int[] luma = new int[256]; // 256 桶
        /**
         * 最大计数，绘图归一化用。
         */
        public int maxCount = 1; // 至少 1 防除零
    }
}
