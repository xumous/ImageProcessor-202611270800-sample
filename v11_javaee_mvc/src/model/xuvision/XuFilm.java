package xuvision.model; // 徐某把胶片库和渲染器一起放在 xuvision 里，像把底片和放大机摆在同一条暗房长桌上

import java.util.ArrayList; // 胶片表用 ArrayList
import java.util.List;      // 对外返回 List
import java.util.stream.IntStream; // 逐像素并行

/**
 * XuFilm —— 胶片与相纸资料库 + 外观渲染（作者：徐某）。
 * 每款胶片都有一组“可测量参数”：对比、饱和、暖调、肩部/趾部、颗粒倾向、
 * 光晕倾向、暗部/高光染色、3×3 色彩矩阵。渲染时按这些参数做逐像素变换。
 * 资料值与原作 xu_film.cpp 完全一致，徐某逐行核对过三遍，连小数点都不敢抖。
 */
public final class XuFilm { // 纯静态工具类

    /**
     * 私有构造：纯静态库。
     */
    private XuFilm() {
    }

    /**
     * 内部：造一款胶片，减少重复代码。
     */
    private static FilmProfile make(String id, String zh, String en, String group,
                                    double contrast, double saturation, double warmth, double lift,
                                    double shoulder, double toe, double grain, double halation, boolean mono,
                                    double[] shadowTint, double[] highlightTint, double[] matrix) { // 徐某的工厂方法
        FilmProfile p = new FilmProfile(); // 结果
        p.id = id;
        p.nameZh = zh;
        p.nameEn = en;
        p.group = group; // 基本项
        p.contrast = contrast;
        p.saturation = saturation;
        p.warmth = warmth;
        p.lift = lift; // 影调项
        p.shoulder = shoulder;
        p.toe = toe;
        p.grainHint = grain;
        p.halationHint = halation;
        p.monochrome = mono; // 特性项
        p.shadowTint = shadowTint;
        p.highlightTint = highlightTint;
        p.matrix = matrix; // 染色与矩阵
        return p; // 返回
    }

    /**
     * 单位矩阵常量，供多款胶片复用。
     */
    private static double[] identity() { // 单位矩阵
        return new double[]{1, 0, 0, 0, 1, 0, 0, 0, 1}; // 对角线为 1
    }

    /**
     * 全部胶片（含 none），顺序与 JSON/UI 一致。
     */
    public static List<FilmProfile> films() { // 胶片表
        List<FilmProfile> list = new ArrayList<>(); // 结果
        // 徐某按原作顺序逐条抄录，参数一个都没改。
        list.add(make("none", "无（数字直出）", "None (Digital)", "none", 0.35, 1.00, 0.00, 0.000, 0.10, 0.00, 0.0, 0.0, false, new double[]{0, 0, 0}, new double[]{0, 0, 0}, identity())); // 无
        list.add(make("kodak_portra_400", "柯达 Portra 400", "Kodak Portra 400", "negative", 0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, false, new double[]{0.012, 0.006, 0.020}, new double[]{0.020, 0.014, -0.004}, new double[]{1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97})); // Portra 400
        list.add(make("kodak_ektar_100", "柯达 Ektar 100", "Kodak Ektar 100", "negative", 0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, false, new double[]{-0.004, 0.0, 0.010}, new double[]{0.006, 0.010, -0.004}, new double[]{1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05})); // Ektar 100
        list.add(make("kodak_gold_200", "柯达 Gold 200", "Kodak Gold 200", "negative", 0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, false, new double[]{0.018, 0.010, -0.006}, new double[]{0.030, 0.018, -0.012}, identity())); // Gold 200
        list.add(make("kodak_ultramax_400", "柯达 UltraMax 400", "Kodak UltraMax 400", "negative", 0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, false, new double[]{0.012, 0.008, 0.0}, new double[]{0.022, 0.014, -0.008}, identity())); // UltraMax
        list.add(make("fujifilm_superia_400", "富士 Superia 400", "Fujifilm Superia 400", "negative", 0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, false, new double[]{-0.010, 0.012, 0.016}, new double[]{0.004, 0.010, -0.010}, new double[]{0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0})); // Superia
        list.add(make("fujifilm_velvia_50", "富士 Velvia 50", "Fujifilm Velvia 50", "positive", 0.72, 1.30, -0.06, 0.000, 0.22, 0.42, 8.0, 10.0, false, new double[]{-0.006, 0.0, 0.012}, new double[]{0.010, 0.006, -0.006}, new double[]{1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10})); // Velvia
        list.add(make("fujifilm_provia_100f", "富士 Provia 100F", "Fujifilm Provia 100F", "positive", 0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, false, new double[]{0, 0, 0}, new double[]{0, 0, 0}, identity())); // Provia
        list.add(make("kodak_portra_800", "柯达 Portra 800", "Kodak Portra 800", "negative", 0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, false, new double[]{0.014, 0.008, 0.020}, new double[]{0.024, 0.016, -0.008}, identity())); // Portra 800
        list.add(make("cinestill_800t", "Cinestill 800T", "Cinestill 800T", "negative", 0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, false, new double[]{-0.012, 0.0, 0.030}, new double[]{0.030, 0.010, -0.010}, new double[]{1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08})); // Cinestill
        list.add(make("kodak_trix_400", "柯达 Tri-X 400", "Kodak Tri-X 400", "bw", 0.68, 0.00, 0.00, 0.020, 0.35, 0.40, 38.0, 0.0, true, new double[]{0, 0, 0}, new double[]{0, 0, 0}, identity())); // Tri-X
        list.add(make("ilford_hp5_400", "伊尔福 HP5 Plus 400", "Ilford HP5 Plus 400", "bw", 0.60, 0.00, 0.00, 0.030, 0.42, 0.34, 44.0, 0.0, true, new double[]{0, 0, 0}, new double[]{0, 0, 0}, identity())); // HP5
        list.add(make("fujifilm_acros_100", "富士 Acros 100 II", "Fujifilm Acros 100 II", "bw", 0.55, 0.00, 0.00, 0.010, 0.30, 0.36, 12.0, 0.0, true, new double[]{0, 0, 0}, new double[]{0, 0, 0}, identity())); // Acros
        list.add(make("kodak_kodachrome_64", "柯达 Kodachrome 64", "Kodak Kodachrome 64", "positive", 0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, false, new double[]{0.010, 0.0, -0.008}, new double[]{0.020, 0.012, -0.014}, identity())); // Kodachrome
        list.add(make("agfa_vista_200", "爱克发 Vista 200", "Agfa Vista 200", "negative", 0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, false, new double[]{0.016, 0.004, -0.004}, new double[]{0.024, 0.010, -0.012}, identity())); // Vista
        list.add(make("lomography_color_800", "乐魔 Color 800", "Lomography Color 800", "negative", 0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, false, new double[]{0.020, -0.004, 0.018}, new double[]{0.020, 0.016, -0.006}, new double[]{1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12})); // Lomo
        return list; // 返回
    }

    /**
     * 全部相纸（含 none）。
     */
    public static List<PrintProfile> prints() { // 相纸表
        List<PrintProfile> list = new ArrayList<>(); // 结果
        list.add(makePrint("none", "无（直接扫描）", "None (Direct Scan)", "none", 0.40, 1.0, 0.0, 0.0, 1.0, 1.0, false)); // 无
        list.add(makePrint("kodak_portra_endura", "柯达 Portra Endura", "Kodak Portra Endura", "still", 0.45, 0.975, 0.035, 0.10, 1.02, 1.0, false)); // Portra Endura
        list.add(makePrint("kodak_supra_endura", "柯达 Supra Endura", "Kodak Supra Endura", "still", 0.50, 0.965, 0.045, 0.04, 1.06, 1.02, false)); // Supra Endura
        list.add(makePrint("fujifilm_crystal_archive", "富士 Crystal Archive", "Fujifilm Crystal Archive", "still", 0.48, 0.985, 0.030, -0.06, 1.04, 1.0, false)); // Crystal
        list.add(makePrint("kodak_ektacolor_edge", "柯达 Ektacolor Edge", "Kodak Ektacolor Edge", "cine", 0.55, 0.955, 0.055, 0.02, 1.08, 1.05, false)); // Ektacolor
        list.add(makePrint("cinestill_c41", "Cinestill C-41", "Cinestill C-41", "cine", 0.52, 0.950, 0.060, -0.02, 1.05, 1.03, false)); // Cinestill
        list.add(makePrint("ilford_multigrade_rc", "伊尔福 Multigrade RC", "Ilford Multigrade RC", "bw", 0.62, 0.970, 0.040, 0.0, 0.0, 1.0, true)); // Multigrade
        list.add(makePrint("kodak_polycontrast", "柯达 Polycontrast", "Kodak Polycontrast", "bw", 0.58, 0.965, 0.045, 0.0, 0.0, 1.0, true)); // Polycontrast
        return list; // 返回
    }

    /**
     * 内部：造一款相纸。
     */
    private static PrintProfile makePrint(String id, String zh, String en, String group, double c, double white, double black, double warm, double sat, double gamma, boolean mono) { // 相纸工厂
        PrintProfile p = new PrintProfile(); // 结果
        p.id = id;
        p.nameZh = zh;
        p.nameEn = en;
        p.group = group; // 基本项
        p.contrast = c;
        p.paperWhite = white;
        p.blackDensity = black; // 纸性
        p.warmth = warm;
        p.saturation = sat;
        p.gamma = gamma;
        p.monochrome = mono; // 其余
        return p; // 返回
    }

    /**
     * 按 id 找胶片，找不到返回 null。
     */
    public static FilmProfile findFilm(String id) { // 查胶片
        for (FilmProfile p : films()) { // 遍历
            if (p.id.equals(id)) {      // 命中
                return p;               // 返回
            }
        }
        return null; // 未找到
    }

    /**
     * 按 id 找相纸。
     */
    public static PrintProfile findPrint(String id) { // 查相纸
        for (PrintProfile p : prints()) { // 遍历
            if (p.id.equals(id)) {        // 命中
                return p;                 // 返回
            }
        }
        return null; // 未找到
    }

    /**
     * 自动测光：数字测光按胶片宽容度打折。
     */
    public static double autoExposureEv(XuBitmap source, FilmProfile film) { // 自动测光
        double ev = XuImageOps.estimateAutoExposureEv(source); // 数字测光
        if (film == null) {                    // 没胶片
            return ev * 0.8;                   // 保守
        }
        if ("positive".equals(film.group)) {   // 反转片
            return ev * 0.7;                   // 更保守
        }
        if ("bw".equals(film.group)) {         // 黑白
            return ev * 0.9;                   // 适中
        }
        return ev;                             // 负片正常
    }

    /**
     * 胶片渲染主函数：线性光曝光 → 矩阵 → 1025 点特性曲线 → 黑白/饱和 → 染色/暖调 → EDR → sRGB。
     */
    public static XuBitmap apply(XuBitmap source, XuParams p) { // 胶片外观
        FilmProfile film = findFilm(p.filmStock);     // 胶片
        PrintProfile paper = findPrint(p.printStock); // 相纸
        if ((film == null && paper == null) || p.filmStrength <= 0) { // 无胶片
            return source.copy(); // 原样
        }
        if (film != null && "none".equals(film.id) && paper != null && "none".equals(paper.id)
                && Math.abs(p.filmExposure) < 1e-6 && Math.abs(p.printExposure) < 1e-6) { // 全中性
            return source.copy(); // 省一次全图遍历
        }
        double autoEv = p.autoExposure ? autoExposureEv(source, film) : 0.0; // 自动测光
        double exposureGain = Math.pow(2.0, p.filmExposure + p.printExposure + autoEv); // 总曝光
        double strength = XuMath.clamp(p.filmStrength, 0, 1); // 混合强度
        double preflashLift = XuMath.clamp(p.preflash / 100.0, 0, 1) * 0.10; // 预闪底灰
        double yShift = XuMath.clamp(p.printY / 100.0, -1, 1); // 黄滤镜
        double mShift = XuMath.clamp(p.printM / 100.0, -1, 1); // 洋红滤镜
        double filterGainB = XuMath.clamp(1.0 - yShift * 0.18, 0.45, 1.8); // 蓝增益
        double filterGainG = XuMath.clamp(1.0 - mShift * 0.18, 0.45, 1.8); // 绿增益
        boolean edr = p.edrEnabled; // 扩展动态范围
        double[] decode = new double[256]; // sRGB 解码表
        for (int i = 0; i < 256; i++) {    // 预计算
            decode[i] = XuMath.srgbToLinear(i / 255.0); // 线性化
        }
        final int LUTN = 1024; // 曲线采样数
        double[] toneLut = new double[LUTN + 1]; // 特性曲线
        double contrast = film != null ? film.contrast : 0.4;   // 胶片对比
        double toe = film != null ? film.toe : 0.15;            // 趾部
        double shoulder = film != null ? film.shoulder : 0.3;   // 肩部
        double lift = film != null ? film.lift : 0.0;           // 抬升
        double paperContrast = paper != null ? paper.contrast : 0.4;    // 相纸对比
        double paperWhite = paper != null ? paper.paperWhite : 1.0;     // 纸白
        double blackDensity = paper != null ? paper.blackDensity : 0.0; // 黑密度
        double paperGamma = paper != null ? paper.gamma : 1.0;          // 相纸伽马
        for (int i = 0; i <= LUTN; i++) { // 构建曲线
            double x = (double) i / LUTN; // 输入
            double s = XuMath.smoothStep(0, 1, x); // 基础 S 曲线
            double y = XuMath.lerp(x, s, contrast * 0.75); // 按对比混合
            y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)); // 压深阴影
            y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y); // 压高光
            y = y * (1.0 - lift) + lift * (1.0 - Math.exp(-x * 6.0)); // 抬暗部
            double printV = blackDensity + y * (paperWhite - blackDensity); // 相纸映射
            printV = XuMath.clamp(printV, 0, 1); // 钳制
            printV = Math.pow(printV, 1.0 / Math.max(0.2, paperGamma)); // 相纸伽马
            printV = XuMath.lerp(printV, XuMath.smoothStep(0, 1, printV), paperContrast * 0.5); // 相纸对比
            toneLut[i] = XuMath.clamp(printV, 0, 1); // 写入
        }
        final int ENCN = 4096; // 编码表分辨率
        int[] encode = new int[ENCN + 1]; // 编码表
        for (int i = 0; i <= ENCN; i++) { // 预计算
            encode[i] = XuMath.unitToByte(XuMath.linearToSrgb((double) i / ENCN)); // 线性→sRGB
        }
        double[] m = film != null ? film.matrix : identity(); // 矩阵
        double saturation = film != null ? film.saturation : 1.0; // 胶片饱和
        double warmth = (film != null ? film.warmth : 0) + (paper != null ? paper.warmth : 0); // 暖调
        double paperSat = paper != null ? paper.saturation : 1.0; // 相纸饱和
        double totalSat = saturation * paperSat; // 总饱和
        boolean mono = (film != null && film.monochrome) || (paper != null && paper.monochrome); // 黑白
        double[] shadowTint = film != null ? film.shadowTint : new double[3]; // 暗部染色
        double[] highlightTint = film != null ? film.highlightTint : new double[3]; // 高光染色
        XuBitmap dst = source.copy(); // 结果
        int w = source.width; // 宽
        double fGain = exposureGain, fPre = preflashLift, fB = filterGainB, fG = filterGainG; // 捕获
        double fStrength = strength, fWarmth = warmth, fTotalSat = totalSat; // 捕获
        boolean fEdr = edr, fMono = mono; // 捕获
        final double[] fTone = toneLut; // 捕获曲线
        final int[] fEnc = encode; // 捕获编码表
        final double[] fMat = m; // 捕获矩阵
        IntStream.range(0, source.height).parallel().forEach(yy -> { // 并行逐行
            int row = yy * w; // 行起点
            for (int x = 0; x < w; x++) { // 逐列
                int pix = dst.pixels[row + x]; // 原像素
                double origR = ((pix >> 16) & 0xFF) / 255.0; // 原红
                double origG = ((pix >> 8) & 0xFF) / 255.0;  // 原绿
                double origB = (pix & 0xFF) / 255.0;         // 原蓝
                double r = decode[(pix >> 16) & 0xFF] * fGain + fPre; // 线性化+曝光+预闪
                double g = decode[(pix >> 8) & 0xFF] * fGain + fPre;  // 同上
                double b = decode[pix & 0xFF] * fGain + fPre;         // 同上
                b *= fB; // 黄滤镜
                g *= fG; // 洋红滤镜
                double mr = fMat[0] * r + fMat[1] * g + fMat[2] * b; // 矩阵红
                double mg = fMat[3] * r + fMat[4] * g + fMat[5] * b; // 矩阵绿
                double mb = fMat[6] * r + fMat[7] * g + fMat[8] * b; // 矩阵蓝
                r = mr;
                g = mg;
                b = mb; // 写回
                r = tone(fTone, r, LUTN); // 套曲线
                g = tone(fTone, g, LUTN); // 套曲线
                b = tone(fTone, b, LUTN); // 套曲线
                if (fMono) { // 黑白
                    double lumaM = 0.28 * r + 0.62 * g + 0.10 * b; // 黑白权重
                    r = lumaM;
                    g = lumaM;
                    b = lumaM; // 三通道相等
                } else { // 彩色
                    double luma = XuMath.luma709f(r, g, b); // 亮度
                    r = XuMath.lerp(luma, r, fTotalSat); // 饱和
                    g = XuMath.lerp(luma, g, fTotalSat); // 饱和
                    b = XuMath.lerp(luma, b, fTotalSat); // 饱和
                }
                double luma2 = XuMath.luma709f(r, g, b); // 再算亮度
                double shadowWeight = (1 - luma2) * (1 - luma2); // 阴影权重
                double highWeight = luma2 * luma2;               // 高光权重
                double tR = shadowTint[0] * shadowWeight + highlightTint[0] * highWeight; // 红染色
                double tG = shadowTint[1] * shadowWeight + highlightTint[1] * highWeight; // 绿染色
                double tB = shadowTint[2] * shadowWeight + highlightTint[2] * highWeight; // 蓝染色
                tR += fWarmth * 0.02 * (0.4 + highWeight); // 暖红
                tB -= fWarmth * 0.02 * (0.4 + highWeight); // 暖减蓝
                r = XuMath.clamp(r + tR, 0, 1); // 加染色
                g = XuMath.clamp(g + tG, 0, 1); // 加染色
                b = XuMath.clamp(b + tB, 0, 1); // 加染色
                if (fEdr) { // 扩展动态范围
                    r = edrCurve(r); // Reinhard 红
                    g = edrCurve(g); // Reinhard 绿
                    b = edrCurve(b); // Reinhard 蓝
                }
                int er = fEnc[XuMath.clampInt((int) (r * ENCN + 0.5), 0, ENCN)]; // 编码红
                int eg = fEnc[XuMath.clampInt((int) (g * ENCN + 0.5), 0, ENCN)]; // 编码绿
                int eb = fEnc[XuMath.clampInt((int) (b * ENCN + 0.5), 0, ENCN)]; // 编码蓝
                int fr = XuMath.clampInt((int) (origR * 255 * (1 - fStrength) + er * fStrength + 0.5), 0, 255); // 混合红
                int fg = XuMath.clampInt((int) (origG * 255 * (1 - fStrength) + eg * fStrength + 0.5), 0, 255); // 混合绿
                int fb = XuMath.clampInt((int) (origB * 255 * (1 - fStrength) + eb * fStrength + 0.5), 0, 255); // 混合蓝
                dst.pixels[row + x] = XuMath.argb((pix >> 24) & 0xFF, fr, fg, fb); // 写回
            }
        });
        return dst; // 返回
    }

    /**
     * 内部：曲线查表（带线性插值）。
     */
    private static double tone(double[] lut, double v, int n) { // 查特性曲线
        double idx = XuMath.clamp(v, 0, 1) * n; // 索引
        int i0 = (int) idx;                     // 低索引
        int i1 = Math.min(n, i0 + 1);           // 高索引
        return XuMath.lerp(lut[i0], lut[i1], idx - i0); // 插值
    }

    /**
     * 内部：Reinhard 高光压缩。
     */
    private static double edrCurve(double v) { // EDR
        final double k = 0.12; // 压缩常数
        return v * (1 + k) / (1 + k * v); // 公式
    }

    /**
     * 一款胶片的资料。
     */
    public static class FilmProfile { // 胶片档案
        /**
         * 内部 id。
         */
        public String id;
        /**
         * 中文名。
         */
        public String nameZh;
        /**
         * 英文名。
         */
        public String nameEn;
        /**
         * 分组 negative/positive/bw/none。
         */
        public String group;
        /**
         * 对比 0..1。
         */
        public double contrast;
        /**
         * 饱和倍率（黑白为 0）。
         */
        public double saturation;
        /**
         * 暖调 -1..1。
         */
        public double warmth;
        /**
         * 暗部抬升。
         */
        public double lift;
        /**
         * 高光肩部。
         */
        public double shoulder;
        /**
         * 暗部趾部。
         */
        public double toe;
        /**
         * 颗粒建议。
         */
        public double grainHint;
        /**
         * 光晕建议。
         */
        public double halationHint;
        /**
         * 是否黑白。
         */
        public boolean monochrome;
        /**
         * 暗部染色 RGB。
         */
        public double[] shadowTint = new double[3];
        /**
         * 高光染色 RGB。
         */
        public double[] highlightTint = new double[3];
        /**
         * 色彩矩阵。
         */
        public double[] matrix = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    }

    /**
     * 一款相纸的资料。
     */
    public static class PrintProfile { // 相纸档案
        /**
         * 内部 id。
         */
        public String id;
        /**
         * 中文名。
         */
        public String nameZh;
        /**
         * 英文名。
         */
        public String nameEn;
        /**
         * 分组 still/cine/bw/none。
         */
        public String group;
        /**
         * 对比。
         */
        public double contrast;
        /**
         * 纸白亮度。
         */
        public double paperWhite;
        /**
         * 最大黑密度。
         */
        public double blackDensity;
        /**
         * 暖调。
         */
        public double warmth;
        /**
         * 饱和倍率。
         */
        public double saturation;
        /**
         * 相纸伽马。
         */
        public double gamma;
        /**
         * 是否黑白。
         */
        public boolean monochrome;
    }
}
