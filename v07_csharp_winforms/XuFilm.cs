// =============================================================================
// XuFilm.cs —— 胶片与相纸资料库 + 外观渲染
// 作者：徐某
// 说明：每款胶片都有一组“可测量参数”：对比、饱和、暖调、肩部/趾部、颗粒倾向、
//       光晕倾向、暗部/高光染色、3×3 色彩矩阵。渲染时按这些参数做逐像素变换。
//       资料值与原作 xu_film.cpp 完全一致，徐某逐行核对过三遍。
// =============================================================================
using System;                                   // 基础
using System.Collections.Generic;               // List
using System.Threading.Tasks;                   // Parallel

namespace XuVision                            // 命名空间
{
    /// <summary>一款胶片的资料。</summary>
    public class XuFilmProfile
    {
        /// <summary>内部 id。</summary>
        public string Id;
        /// <summary>中文名。</summary>
        public string NameZh;
        /// <summary>英文名。</summary>
        public string NameEn;
        /// <summary>分组 negative/positive/bw/none。</summary>
        public string Group;
        /// <summary>对比 0..1。</summary>
        public double Contrast;
        /// <summary>饱和倍率（黑白为 0）。</summary>
        public double Saturation;
        /// <summary>暖调 -1..1。</summary>
        public double Warmth;
        /// <summary>暗部抬升。</summary>
        public double Lift;
        /// <summary>高光肩部。</summary>
        public double Shoulder;
        /// <summary>暗部趾部。</summary>
        public double Toe;
        /// <summary>颗粒建议。</summary>
        public double GrainHint;
        /// <summary>光晕建议。</summary>
        public double HalationHint;
        /// <summary>是否黑白。</summary>
        public bool Monochrome;
        /// <summary>暗部染色 RGB。</summary>
        public double[] ShadowTint = new double[3];
        /// <summary>高光染色 RGB。</summary>
        public double[] HighlightTint = new double[3];
        /// <summary>色彩矩阵。</summary>
        public double[] Matrix = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
    }

    /// <summary>一款相纸的资料。</summary>
    public class XuPrintProfile
    {
        /// <summary>内部 id。</summary>
        public string Id;
        /// <summary>中文名。</summary>
        public string NameZh;
        /// <summary>英文名。</summary>
        public string NameEn;
        /// <summary>分组 still/cine/bw/none。</summary>
        public string Group;
        /// <summary>对比。</summary>
        public double Contrast;
        /// <summary>纸白亮度。</summary>
        public double PaperWhite;
        /// <summary>最大黑密度。</summary>
        public double BlackDensity;
        /// <summary>暖调。</summary>
        public double Warmth;
        /// <summary>饱和倍率。</summary>
        public double Saturation;
        /// <summary>相纸伽马。</summary>
        public double Gamma;
        /// <summary>是否黑白。</summary>
        public bool Monochrome;
    }

    /// <summary>胶片库与渲染器。</summary>
    public static class XuFilm
    {
        // 内部：造一款胶片，减少重复代码。
        private static XuFilmProfile Make(string id, string zh, string en, string group,
            double contrast, double saturation, double warmth, double lift,
            double shoulder, double toe, double grain, double halation, bool mono,
            double[] shadowTint, double[] highlightTint, double[] matrix)
        {
            XuFilmProfile p = new XuFilmProfile();       // 结果
            p.Id = id; p.NameZh = zh; p.NameEn = en; p.Group = group;
            p.Contrast = contrast; p.Saturation = saturation; p.Warmth = warmth; p.Lift = lift;
            p.Shoulder = shoulder; p.Toe = toe; p.GrainHint = grain; p.HalationHint = halation; p.Monochrome = mono;
            p.ShadowTint = shadowTint; p.HighlightTint = highlightTint; p.Matrix = matrix;
            return p;                                     // 返回
        }

        // 单位矩阵常量，供多款胶片复用。
        private static double[] Identity() { return new double[] { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; }

        /// <summary>全部胶片（含 none），顺序与 JSON/UI 一致。</summary>
        public static List<XuFilmProfile> Films()
        {
            List<XuFilmProfile> list = new List<XuFilmProfile>(); // 结果
            // 徐某按原作顺序逐条抄录，参数一个都没改。
            list.Add(Make("none", "无（数字直出）", "None (Digital)", "none", 0.35, 1.00, 0.00, 0.000, 0.10, 0.00, 0.0, 0.0, false, new double[] { 0, 0, 0 }, new double[] { 0, 0, 0 }, Identity()));
            list.Add(Make("kodak_portra_400", "柯达 Portra 400", "Kodak Portra 400", "negative", 0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, false, new double[] { 0.012, 0.006, 0.020 }, new double[] { 0.020, 0.014, -0.004 }, new double[] { 1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97 }));
            list.Add(Make("kodak_ektar_100", "柯达 Ektar 100", "Kodak Ektar 100", "negative", 0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, false, new double[] { -0.004, 0.0, 0.010 }, new double[] { 0.006, 0.010, -0.004 }, new double[] { 1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05 }));
            list.Add(Make("kodak_gold_200", "柯达 Gold 200", "Kodak Gold 200", "negative", 0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, false, new double[] { 0.018, 0.010, -0.006 }, new double[] { 0.030, 0.018, -0.012 }, Identity()));
            list.Add(Make("kodak_ultramax_400", "柯达 UltraMax 400", "Kodak UltraMax 400", "negative", 0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, false, new double[] { 0.012, 0.008, 0.0 }, new double[] { 0.022, 0.014, -0.008 }, Identity()));
            list.Add(Make("fujifilm_superia_400", "富士 Superia 400", "Fujifilm Superia 400", "negative", 0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, false, new double[] { -0.010, 0.012, 0.016 }, new double[] { 0.004, 0.010, -0.010 }, new double[] { 0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0 }));
            list.Add(Make("fujifilm_velvia_50", "富士 Velvia 50", "Fujifilm Velvia 50", "positive", 0.72, 1.30, -0.06, 0.000, 0.22, 0.42, 8.0, 10.0, false, new double[] { -0.006, 0.0, 0.012 }, new double[] { 0.010, 0.006, -0.006 }, new double[] { 1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10 }));
            list.Add(Make("fujifilm_provia_100f", "富士 Provia 100F", "Fujifilm Provia 100F", "positive", 0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, false, new double[] { 0, 0, 0 }, new double[] { 0, 0, 0 }, Identity()));
            list.Add(Make("kodak_portra_800", "柯达 Portra 800", "Kodak Portra 800", "negative", 0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, false, new double[] { 0.014, 0.008, 0.020 }, new double[] { 0.024, 0.016, -0.008 }, Identity()));
            list.Add(Make("cinestill_800t", "Cinestill 800T", "Cinestill 800T", "negative", 0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, false, new double[] { -0.012, 0.0, 0.030 }, new double[] { 0.030, 0.010, -0.010 }, new double[] { 1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08 }));
            list.Add(Make("kodak_trix_400", "柯达 Tri-X 400", "Kodak Tri-X 400", "bw", 0.68, 0.00, 0.00, 0.020, 0.35, 0.40, 38.0, 0.0, true, new double[] { 0, 0, 0 }, new double[] { 0, 0, 0 }, Identity()));
            list.Add(Make("ilford_hp5_400", "伊尔福 HP5 Plus 400", "Ilford HP5 Plus 400", "bw", 0.60, 0.00, 0.00, 0.030, 0.42, 0.34, 44.0, 0.0, true, new double[] { 0, 0, 0 }, new double[] { 0, 0, 0 }, Identity()));
            list.Add(Make("fujifilm_acros_100", "富士 Acros 100 II", "Fujifilm Acros 100 II", "bw", 0.55, 0.00, 0.00, 0.010, 0.30, 0.36, 12.0, 0.0, true, new double[] { 0, 0, 0 }, new double[] { 0, 0, 0 }, Identity()));
            list.Add(Make("kodak_kodachrome_64", "柯达 Kodachrome 64", "Kodak Kodachrome 64", "positive", 0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, false, new double[] { 0.010, 0.0, -0.008 }, new double[] { 0.020, 0.012, -0.014 }, Identity()));
            list.Add(Make("agfa_vista_200", "爱克发 Vista 200", "Agfa Vista 200", "negative", 0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, false, new double[] { 0.016, 0.004, -0.004 }, new double[] { 0.024, 0.010, -0.012 }, Identity()));
            list.Add(Make("lomography_color_800", "乐魔 Color 800", "Lomography Color 800", "negative", 0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, false, new double[] { 0.020, -0.004, 0.018 }, new double[] { 0.020, 0.016, -0.006 }, new double[] { 1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12 }));
            return list;                                   // 返回
        }

        /// <summary>全部相纸（含 none）。</summary>
        public static List<XuPrintProfile> Prints()
        {
            List<XuPrintProfile> list = new List<XuPrintProfile>(); // 结果
            // 内部小工具：造一款相纸。
            XuPrintProfile MakePrint(string id, string zh, string en, string group, double c, double white, double black, double warm, double sat, double gamma, bool mono)
            {
                return new XuPrintProfile { Id = id, NameZh = zh, NameEn = en, Group = group, Contrast = c, PaperWhite = white, BlackDensity = black, Warmth = warm, Saturation = sat, Gamma = gamma, Monochrome = mono };
            }
            list.Add(MakePrint("none", "无（直接扫描）", "None (Direct Scan)", "none", 0.40, 1.0, 0.0, 0.0, 1.0, 1.0, false));
            list.Add(MakePrint("kodak_portra_endura", "柯达 Portra Endura", "Kodak Portra Endura", "still", 0.45, 0.975, 0.035, 0.10, 1.02, 1.0, false));
            list.Add(MakePrint("kodak_supra_endura", "柯达 Supra Endura", "Kodak Supra Endura", "still", 0.50, 0.965, 0.045, 0.04, 1.06, 1.02, false));
            list.Add(MakePrint("fujifilm_crystal_archive", "富士 Crystal Archive", "Fujifilm Crystal Archive", "still", 0.48, 0.985, 0.030, -0.06, 1.04, 1.0, false));
            list.Add(MakePrint("kodak_ektacolor_edge", "柯达 Ektacolor Edge", "Kodak Ektacolor Edge", "cine", 0.55, 0.955, 0.055, 0.02, 1.08, 1.05, false));
            list.Add(MakePrint("cinestill_c41", "Cinestill C-41", "Cinestill C-41", "cine", 0.52, 0.950, 0.060, -0.02, 1.05, 1.03, false));
            list.Add(MakePrint("ilford_multigrade_rc", "伊尔福 Multigrade RC", "Ilford Multigrade RC", "bw", 0.62, 0.970, 0.040, 0.0, 0.0, 1.0, true));
            list.Add(MakePrint("kodak_polycontrast", "柯达 Polycontrast", "Kodak Polycontrast", "bw", 0.58, 0.965, 0.045, 0.0, 0.0, 1.0, true));
            return list;                                   // 返回
        }

        /// <summary>按 id 找胶片，找不到返回 null。</summary>
        public static XuFilmProfile FindFilm(string id)
        {
            foreach (XuFilmProfile p in Films())           // 遍历
                if (p.Id == id) return p;                  // 命中
            return null;                                   // 未找到
        }

        /// <summary>按 id 找相纸。</summary>
        public static XuPrintProfile FindPrint(string id)
        {
            foreach (XuPrintProfile p in Prints())         // 遍历
                if (p.Id == id) return p;                  // 命中
            return null;                                   // 未找到
        }

        /// <summary>自动测光：数字测光按胶片宽容度打折。</summary>
        public static double AutoExposureEv(XuBitmap source, XuFilmProfile film)
        {
            double ev = XuImageOps.EstimateAutoExposureEv(source); // 数字测光
            if (film == null) return ev * 0.8;             // 没胶片时保守
            if (film.Group == "positive") return ev * 0.7; // 反转片更保守
            if (film.Group == "bw") return ev * 0.9;       // 黑白适中
            return ev;                                     // 负片正常
        }

        /// <summary>
        /// 胶片渲染主函数：线性光曝光 → 矩阵 → 1025 点特性曲线 → 黑白/饱和 → 染色/暖调 → EDR → sRGB。
        /// </summary>
        public static XuBitmap Apply(XuBitmap source, XuParams p)
        {
            XuFilmProfile film = FindFilm(p.FilmStock);    // 胶片
            XuPrintProfile paper = FindPrint(p.PrintStock);// 相纸
            if ((film == null && paper == null) || p.FilmStrength <= 0) return source.Clone(); // 无胶片
            // 全部中性且无曝光时直接返回，省一次全图遍历。
            if (film != null && film.Id == "none" && paper != null && paper.Id == "none"
                && Math.Abs(p.FilmExposure) < 1e-6 && Math.Abs(p.PrintExposure) < 1e-6)
                return source.Clone();
            double autoEv = p.AutoExposure ? AutoExposureEv(source, film) : 0.0; // 自动测光
            double exposureGain = Math.Pow(2.0, p.FilmExposure + p.PrintExposure + autoEv); // 总曝光
            double strength = XuMath.Clamp(p.FilmStrength, 0, 1); // 混合强度
            double preflashLift = XuMath.Clamp(p.Preflash / 100.0, 0, 1) * 0.10; // 预闪底灰
            double yShift = XuMath.Clamp(p.PrintY / 100.0, -1, 1); // 黄滤镜
            double mShift = XuMath.Clamp(p.PrintM / 100.0, -1, 1); // 洋红滤镜
            double filterGainB = XuMath.Clamp(1.0 - yShift * 0.18, 0.45, 1.8); // 蓝增益
            double filterGainG = XuMath.Clamp(1.0 - mShift * 0.18, 0.45, 1.8); // 绿增益
            bool edr = p.EdrEnabled;                        // 扩展动态范围
            // 预计算 sRGB 解码表。
            double[] decode = new double[256];
            for (int i = 0; i < 256; i++) decode[i] = XuMath.SrgbToLinear(i / 255.0);
            // 组合胶片+相纸的特性曲线，1025 点。
            const int LUTN = 1024;
            double[] toneLut = new double[LUTN + 1];
            double contrast = film != null ? film.Contrast : 0.4; // 胶片对比
            double toe = film != null ? film.Toe : 0.15;         // 趾部
            double shoulder = film != null ? film.Shoulder : 0.3;// 肩部
            double lift = film != null ? film.Lift : 0.0;        // 抬升
            double paperContrast = paper != null ? paper.Contrast : 0.4; // 相纸对比
            double paperWhite = paper != null ? paper.PaperWhite : 1.0;  // 纸白
            double blackDensity = paper != null ? paper.BlackDensity : 0.0; // 黑密度
            double paperGamma = paper != null ? paper.Gamma : 1.0;       // 相纸伽马
            for (int i = 0; i <= LUTN; i++)
            {
                double x = (double)i / LUTN;                 // 输入
                double s = XuMath.SmoothStep(0, 1, x);       // 基础 S 曲线
                double y = XuMath.Lerp(x, s, contrast * 0.75); // 按对比混合
                y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)); // 压深阴影
                y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y); // 压高光
                y = y * (1.0 - lift) + lift * (1.0 - Math.Exp(-x * 6.0)); // 抬暗部
                double printV = blackDensity + y * (paperWhite - blackDensity); // 相纸映射
                printV = XuMath.Clamp(printV, 0, 1);          // 钳制
                printV = Math.Pow(printV, 1.0 / Math.Max(0.2, paperGamma)); // 相纸伽马
                printV = XuMath.Lerp(printV, XuMath.SmoothStep(0, 1, printV), paperContrast * 0.5); // 相纸对比
                toneLut[i] = XuMath.Clamp(printV, 0, 1);      // 写入
            }
            // 预计算线性→sRGB 编码表。
            const int ENCN = 4096;
            int[] encode = new int[ENCN + 1];
            for (int i = 0; i <= ENCN; i++) encode[i] = XuMath.UnitToByte(XuMath.LinearToSrgb((double)i / ENCN));
            double[] m = film != null ? film.Matrix : Identity(); // 矩阵
            double saturation = film != null ? film.Saturation : 1.0; // 胶片饱和
            double warmth = (film != null ? film.Warmth : 0) + (paper != null ? paper.Warmth : 0); // 暖调
            double paperSat = paper != null ? paper.Saturation : 1.0; // 相纸饱和
            double totalSat = saturation * paperSat;                  // 总饱和
            bool mono = (film != null && film.Monochrome) || (paper != null && paper.Monochrome); // 黑白
            XuBitmap dst = source.Clone();                            // 结果
            int w = source.Width;
            Parallel.For(0, source.Height, yy =>
            {
                int row = yy * w;
                for (int x = 0; x < w; x++)
                {
                    int pix = dst.Pixels[row + x];                    // 原像素
                    double origR = ((pix >> 16) & 0xFF) / 255.0;      // 原红
                    double origG = ((pix >> 8) & 0xFF) / 255.0;       // 原绿
                    double origB = (pix & 0xFF) / 255.0;              // 原蓝
                    // 线性化 + 曝光 + 预闪。
                    double r = decode[(pix >> 16) & 0xFF] * exposureGain + preflashLift;
                    double g = decode[(pix >> 8) & 0xFF] * exposureGain + preflashLift;
                    double b = decode[pix & 0xFF] * exposureGain + preflashLift;
                    b *= filterGainB;                                 // 黄滤镜
                    g *= filterGainG;                                 // 洋红滤镜
                    // 色彩矩阵。
                    double mr = m[0] * r + m[1] * g + m[2] * b;
                    double mg = m[3] * r + m[4] * g + m[5] * b;
                    double mb = m[6] * r + m[7] * g + m[8] * b;
                    r = mr; g = mg; b = mb;
                    // 逐通道套特性曲线（线性插值查表）。
                    double Tone(double v)
                    {
                        double idx = XuMath.Clamp(v, 0, 1) * LUTN;
                        int i0 = (int)idx;
                        int i1 = Math.Min(LUTN, i0 + 1);
                        return XuMath.Lerp(toneLut[i0], toneLut[i1], idx - i0);
                    }
                    r = Tone(r); g = Tone(g); b = Tone(b);
                    if (mono)                                         // 黑白
                    {
                        double lumaM = 0.28 * r + 0.62 * g + 0.10 * b; // 黑白权重
                        r = g = b = lumaM;
                    }
                    else                                              // 彩色饱和
                    {
                        double luma = XuMath.Luma709f(r, g, b);
                        r = XuMath.Lerp(luma, r, totalSat);
                        g = XuMath.Lerp(luma, g, totalSat);
                        b = XuMath.Lerp(luma, b, totalSat);
                    }
                    // 暗部/高光染色 + 暖调。
                    double luma2 = XuMath.Luma709f(r, g, b);
                    double shadowWeight = (1 - luma2) * (1 - luma2);
                    double highWeight = luma2 * luma2;
                    double tR = 0, tG = 0, tB = 0;
                    if (film != null)
                    {
                        tR += film.ShadowTint[0] * shadowWeight + film.HighlightTint[0] * highWeight;
                        tG += film.ShadowTint[1] * shadowWeight + film.HighlightTint[1] * highWeight;
                        tB += film.ShadowTint[2] * shadowWeight + film.HighlightTint[2] * highWeight;
                    }
                    tR += warmth * 0.02 * (0.4 + highWeight);          // 暖红
                    tB -= warmth * 0.02 * (0.4 + highWeight);          // 暖减蓝
                    r = XuMath.Clamp(r + tR, 0, 1);
                    g = XuMath.Clamp(g + tG, 0, 1);
                    b = XuMath.Clamp(b + tB, 0, 1);
                    if (edr)                                           // 扩展动态范围
                    {
                        double Edr(double v) { const double k = 0.12; return v * (1 + k) / (1 + k * v); } // Reinhard
                        r = Edr(r); g = Edr(g); b = Edr(b);
                    }
                    // 编码回 sRGB。
                    int er = encode[XuMath.ClampInt((int)(r * ENCN + 0.5), 0, ENCN)];
                    int eg = encode[XuMath.ClampInt((int)(g * ENCN + 0.5), 0, ENCN)];
                    int eb = encode[XuMath.ClampInt((int)(b * ENCN + 0.5), 0, ENCN)];
                    // 按强度与原图混合，保留原 alpha。
                    int fr = XuMath.ClampInt((int)(origR * 255 * (1 - strength) + er * strength + 0.5), 0, 255);
                    int fg = XuMath.ClampInt((int)(origG * 255 * (1 - strength) + eg * strength + 0.5), 0, 255);
                    int fb = XuMath.ClampInt((int)(origB * 255 * (1 - strength) + eb * strength + 0.5), 0, 255);
                    dst.Pixels[row + x] = XuMath.Argb((pix >> 24) & 0xFF, fr, fg, fb);
                }
            });
            return dst;                                                // 返回
        }
    }
}
