// =============================================================================
// XuMath.cs —— 公共数学工具箱
// 作者：徐某
// 这份文件只放“到处都要用”的小函数：钳制、插值、平滑阶梯、色彩空间换算、
// 色温转 RGB、HSV 互转。把它们写成 static 工具类，任何模块都能直接调，
// 也方便逐个函数单独验证（徐某当年就是靠先验证这些基础函数才少踩坑的）。
// =============================================================================
using System;                                   // 用到 Math 等基础类型

namespace XuVision                            // 统一命名空间，所有类都在里面
{
    /// <summary>徐某的数学工具箱：全是纯函数，不持有任何状态。</summary>
    public static class XuMath                  // 静态类，不能实例化
    {
        /// <summary>圆周率。写全精度，避免角度换算累积误差。</summary>
        public const double Pi = 3.14159265358979323846;
        /// <summary>度转弧度系数：角度 × 它 = 弧度。</summary>
        public const double Deg2Rad = Pi / 180.0;
        /// <summary>弧度转度系数：弧度 × 它 = 角度。</summary>
        public const double Rad2Deg = 180.0 / Pi;

        /// <summary>把浮点数 v 钳制到 [lo, hi]。徐某最常用的一句，防止越界崩溃。</summary>
        public static double Clamp(double v, double lo, double hi)
        {
            return v < lo ? lo : (v > hi ? hi : v); // 两个三目运算符一次判断上下界
        }

        /// <summary>整数版钳制。</summary>
        public static int ClampInt(int v, int lo, int hi)
        {
            return v < lo ? lo : (v > hi ? hi : v); // 同上，只是类型换成 int
        }

        /// <summary>线性插值：t=0 得 a，t=1 得 b。UI 数值与算法混合都靠它。</summary>
        public static double Lerp(double a, double b, double t)
        {
            return a + (b - a) * t;                 // 标准 lerp 公式，徐某在这里偷懒但正确
        }

        /// <summary>平滑阶梯：在 [e0,e1] 内把 0 平滑过渡到 1，两端导数为 0。</summary>
        public static double SmoothStep(double e0, double e1, double x)
        {
            double t = Clamp((x - e0) / (e1 - e0), 0.0, 1.0); // 先归一化并钳制，防除零由调用者保证
            return t * t * (3.0 - 2.0 * t);             // 经典 smoothstep 三次多项式
        }

        /// <summary>0..255 转 0..1。</summary>
        public static double ByteToUnit(int v)
        {
            return v / 255.0;                       // 除法即可，v 已在 0..255
        }

        /// <summary>0..1 转 0..255，四舍五入并钳制。所有像素写回都过这一关。</summary>
        public static int UnitToByte(double v)
        {
            return ClampInt((int)Math.Round(Clamp(v, 0.0, 1.0) * 255.0), 0, 255); // 先钳再乘再取整
        }

        /// <summary>sRGB 编码值（0..1）转线性光值。曝光、模糊必须在光空间做才物理正确。</summary>
        public static double SrgbToLinear(double v)
        {
            return v <= 0.04045 ? v / 12.92 : Math.Pow((v + 0.055) / 1.055, 2.4); // 分段公式
        }

        /// <summary>线性光值转 sRGB 编码值。</summary>
        public static double LinearToSrgb(double v)
        {
            return v <= 0.0031308 ? v * 12.92 : 1.055 * Math.Pow(v, 1.0 / 2.4) - 0.055; // 分段公式
        }

        /// <summary>Rec.709 亮度，输入 0..255。</summary>
        public static double Luma709(int r, int g, int b)
        {
            return 0.2126 * r + 0.7152 * g + 0.0722 * b; // 人眼对绿最敏感，所以绿权重最大
        }

        /// <summary>Rec.709 亮度，输入 0..1。</summary>
        public static double Luma709f(double r, double g, double b)
        {
            return 0.2126 * r + 0.7152 * g + 0.0722 * b; // 与上一版同式，只是值域不同
        }

        /// <summary>
        /// 色温（开尔文）转近似 RGB 乘数。用的是 Tanner Helland 的经典黑体近似，
        /// 徐某实测在 2000K~12000K 区间足够平滑，适合做白平衡。
        /// </summary>
        public static void KelvinToRgb(double kelvin, out double outR, out double outG, out double outB)
        {
            double k = Clamp(kelvin, 1000.0, 40000.0) / 100.0; // 先把色温缩到百位，公式要求
            double r = 255.0;                               // 红初值
            double g = 255.0;                               // 绿初值
            double b = 255.0;                               // 蓝初值
            if (k <= 66.0)                                 // 低温段
            {
                r = 255.0;                                 // 低温时红通道满值
                g = 99.4708025861 * Math.Log(k) - 161.1195681661; // 绿色对数近似
                b = (k <= 19.0) ? 0.0 : 138.5177312231 * Math.Log(k - 10.0) - 305.0447927307; // 蓝色，极低温为 0
            }
            else                                           // 高温段
            {
                r = 329.698727446 * Math.Pow(k - 60.0, -0.1332047592);  // 红色幂函数近似
                g = 288.1221695283 * Math.Pow(k - 60.0, -0.0755148492); // 绿色幂函数近似
                b = 255.0;                                 // 高温时蓝通道满值
            }
            outR = Clamp(r, 0.0, 255.0) / 255.0;           // 归一化并输出
            outG = Clamp(g, 0.0, 255.0) / 255.0;           // 归一化并输出
            outB = Clamp(b, 0.0, 255.0) / 255.0;           // 归一化并输出
        }

        /// <summary>RGB(0..1) 转 HSV：h∈0..360，s/v∈0..1。</summary>
        public static void RgbToHsv(double r, double g, double b, out double h, out double s, out double v)
        {
            double maxV = Math.Max(r, Math.Max(g, b));     // 最大通道决定明度
            double minV = Math.Min(r, Math.Min(g, b));     // 最小通道参与饱和度
            double delta = maxV - minV;                   // 色差
            v = maxV;                                     // 明度
            s = maxV <= 1e-9 ? 0.0 : delta / maxV;         // 饱和，防除零
            if (delta <= 1e-9)                            // 灰色没有色相
            {
                h = 0.0;                                  // 色相置零
                return;                                   // 直接返回
            }
            if (maxV == r)                                // 最大是红
                h = 60.0 * ((g - b) / delta % 6.0);        // 红区公式（C# 的 % 对负数返回负，后面修正）
            else if (maxV == g)                           // 最大是绿
                h = 60.0 * ((b - r) / delta + 2.0);        // 绿区公式
            else                                          // 最大是蓝
                h = 60.0 * ((r - g) / delta + 4.0);        // 蓝区公式
            if (h < 0.0)                                  // 处理负角度
                h += 360.0;                               // 拉回 0..360
        }

        /// <summary>HSV 转 RGB：h∈0..360，s/v∈0..1。</summary>
        public static void HsvToRgb(double h, double s, double v, out double r, out double g, out double b)
        {
            h %= 360.0;                                   // 色相归一化
            if (h < 0.0) h += 360.0;                      // 负角度修正
            double c = v * s;                             // 色度
            double x = c * (1.0 - Math.Abs(h / 60.0 % 2.0 - 1.0)); // 中间分量
            double m = v - c;                             // 提亮偏移
            double rr = 0, gg = 0, bb = 0;                // 临时通道
            if (h < 60.0) { rr = c; gg = x; bb = 0; }      // 红→黄
            else if (h < 120.0) { rr = x; gg = c; bb = 0; }// 黄→绿
            else if (h < 180.0) { rr = 0; gg = c; bb = x; }// 绿→青
            else if (h < 240.0) { rr = 0; gg = x; bb = c; }// 青→蓝
            else if (h < 300.0) { rr = x; gg = 0; bb = c; }// 蓝→洋红
            else { rr = c; gg = 0; bb = x; }               // 洋红→红
            r = rr + m;                                   // 加偏移
            g = gg + m;                                   // 加偏移
            b = bb + m;                                   // 加偏移
        }

        /// <summary>从 0xAARRGGBB 整数里取各通道；C# 位运算比属性调用快得多。</summary>
        public static int A(int argb) { return (argb >> 24) & 0xFF; } // 透明通道
        /// <summary>取红通道。</summary>
        public static int R(int argb) { return (argb >> 16) & 0xFF; } // 红
        /// <summary>取绿通道。</summary>
        public static int G(int argb) { return (argb >> 8) & 0xFF; }  // 绿
        /// <summary>取蓝通道。</summary>
        public static int B(int argb) { return argb & 0xFF; }         // 蓝

        /// <summary>把四个通道合成 0xAARRGGBB 整数。</summary>
        public static int Argb(int a, int r, int g, int b)
        {
            return (a << 24) | ((r & 0xFF) << 16) | ((g & 0xFF) << 8) | (b & 0xFF); // 位拼接
        }

        /// <summary>确定性哈希噪声：同一坐标永远得到同一值，用于胶片颗粒。</summary>
        public static double NoiseHash(int x, int y, int seed)
        {
            unchecked                                   // 允许整数溢出，哈希本来就要回绕
            {
                uint v = (uint)x * 374761393u + (uint)y * 668265263u + (uint)seed * 2246822519u; // 混合坐标
                v = (v ^ (v >> 13)) * 1274126177u;       // 混淆一次
                v ^= v >> 16;                            // 再混淆
                return (v & 0xFFFFu) / 32767.5 - 1.0;    // 映射到 -1..1
            }
        }
    }
}
