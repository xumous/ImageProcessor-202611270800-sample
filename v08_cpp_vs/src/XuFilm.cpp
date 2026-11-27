// -----------------------------------------------------------------------------
// XuFilm.cpp —— 胶片资料与渲染实现
// 作者：徐某
// 徐某把每一款胶片当成一位老朋友：Portra 温和，Velvia 张扬，Tri-X 沉默。
// 渲染时先在线性光里曝光，再套矩阵与一条 1025 点的特性曲线，最后叠染色。
// -----------------------------------------------------------------------------
#include "XuFilm.h"                                                            // 自身声明

#include <cmath>                                                               // 数学
#include <cstring>                                                             // memcpy

namespace xu
{
    // 进入命名空间

    // 内部：构造胶片。
    static FilmProfile makeFilm(const char* id, const char* zh, const char* en, const char* group,
                                double contrast, double saturation, double warmth, double lift,
                                double shoulder, double toe, double grain, double halation,
                                bool mono) // 构造
    {
        FilmProfile p; // 结果
        p.id = id;
        p.nameZh = zh;
        p.nameEn = en;
        p.group = group; // 字符串
        p.contrast = contrast;
        p.saturation = saturation;
        p.warmth = warmth; // 色彩
        p.lift = lift;
        p.shoulder = shoulder;
        p.toe = toe; // 曲线
        p.grainHint = grain;
        p.halationHint = halation;
        p.monochrome = mono; // 倾向
        return p; // 返回
    }

    // 内部：设置矩阵。
    static void setMatrix(FilmProfile& p, double rr, double rg, double rb,
                          double gr, double gg, double gb, double br, double bg, double bb) // 矩阵
    {
        p.matrix[0] = rr;
        p.matrix[1] = rg;
        p.matrix[2] = rb; // 第一行
        p.matrix[3] = gr;
        p.matrix[4] = gg;
        p.matrix[5] = gb; // 第二行
        p.matrix[6] = br;
        p.matrix[7] = bg;
        p.matrix[8] = bb; // 第三行
    }

    // 内部：设置染色。
    static void setTints(FilmProfile& p, double sr, double sg, double sb, double hr, double hg, double hb) // 染色
    {
        p.shadowTint[0] = sr;
        p.shadowTint[1] = sg;
        p.shadowTint[2] = sb; // 暗部
        p.highlightTint[0] = hr;
        p.highlightTint[1] = hg;
        p.highlightTint[2] = hb; // 高光
    }

    // 胶片列表：延迟初始化一次。
    const std::vector<FilmProfile>& filmProfiles() // 胶片列表
    {
        static std::vector<FilmProfile> list; // 静态列表
        if (!list.empty()) // 已初始化
            return list; // 返回
        list.push_back(makeFilm("none", "无（数字直出）", "None (Digital)", "none",
                                0.35, 1.0, 0.0, 0.0, 0.10, 0.0, 0.0, 0.0, false)); // 中性
        FilmProfile portra = makeFilm("kodak_portra_400", "柯达 Portra 400", "Kodak Portra 400", "negative",
                                      0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, false); // Portra
        setMatrix(portra, 1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97); // 矩阵
        setTints(portra, 0.012, 0.006, 0.020, 0.020, 0.014, -0.004); // 染色
        list.push_back(portra); // 加入
        FilmProfile ektar = makeFilm("kodak_ektar_100", "柯达 Ektar 100", "Kodak Ektar 100", "negative",
                                     0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, false); // Ektar
        setMatrix(ektar, 1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05); // 矩阵
        setTints(ektar, -0.004, 0.0, 0.010, 0.006, 0.010, -0.004); // 染色
        list.push_back(ektar); // 加入
        FilmProfile gold = makeFilm("kodak_gold_200", "柯达 Gold 200", "Kodak Gold 200", "negative",
                                    0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, false); // Gold
        setTints(gold, 0.018, 0.010, -0.006, 0.030, 0.018, -0.012); // 染色
        list.push_back(gold); // 加入
        FilmProfile ultra = makeFilm("kodak_ultramax_400", "柯达 UltraMax 400", "Kodak UltraMax 400", "negative",
                                     0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, false); // UltraMax
        setTints(ultra, 0.012, 0.008, 0.0, 0.022, 0.014, -0.008); // 染色
        list.push_back(ultra); // 加入
        FilmProfile superia = makeFilm("fujifilm_superia_400", "富士 Superia 400", "Fujifilm Superia 400", "negative",
                                       0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, false); // Superia
        setMatrix(superia, 0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0); // 矩阵
        setTints(superia, -0.010, 0.012, 0.016, 0.004, 0.010, -0.010); // 染色
        list.push_back(superia); // 加入
        FilmProfile velvia = makeFilm("fujifilm_velvia_50", "富士 Velvia 50", "Fujifilm Velvia 50", "positive",
                                      0.72, 1.30, -0.06, 0.0, 0.22, 0.42, 8.0, 10.0, false); // Velvia
        setMatrix(velvia, 1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10); // 矩阵
        setTints(velvia, -0.006, 0.0, 0.012, 0.010, 0.006, -0.006); // 染色
        list.push_back(velvia); // 加入
        list.push_back(makeFilm("fujifilm_provia_100f", "富士 Provia 100F", "Fujifilm Provia 100F", "positive",
                                0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, false)); // Provia
        FilmProfile portra800 = makeFilm("kodak_portra_800", "柯达 Portra 800", "Kodak Portra 800", "negative",
                                         0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, false); // Portra 800
        setTints(portra800, 0.014, 0.008, 0.020, 0.024, 0.016, -0.008); // 染色
        list.push_back(portra800); // 加入
        FilmProfile cinestill = makeFilm("cinestill_800t", "Cinestill 800T", "Cinestill 800T", "negative",
                                         0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, false); // Cinestill
        setMatrix(cinestill, 1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08); // 矩阵
        setTints(cinestill, -0.012, 0.0, 0.030, 0.030, 0.010, -0.010); // 染色
        list.push_back(cinestill); // 加入
        list.push_back(makeFilm("kodak_trix_400", "柯达 Tri-X 400", "Kodak Tri-X 400", "bw",
                                0.68, 0.0, 0.0, 0.020, 0.35, 0.40, 38.0, 0.0, true)); // Tri-X
        list.push_back(makeFilm("ilford_hp5_400", "伊尔福 HP5 Plus 400", "Ilford HP5 Plus 400", "bw",
                                0.60, 0.0, 0.0, 0.030, 0.42, 0.34, 44.0, 0.0, true)); // HP5
        list.push_back(makeFilm("fujifilm_acros_100", "富士 Acros 100 II", "Fujifilm Acros 100 II", "bw",
                                0.55, 0.0, 0.0, 0.010, 0.30, 0.36, 12.0, 0.0, true)); // Acros
        FilmProfile kchrome = makeFilm("kodak_kodachrome_64", "柯达 Kodachrome 64", "Kodak Kodachrome 64", "positive",
                                       0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, false); // Kodachrome
        setTints(kchrome, 0.010, 0.0, -0.008, 0.020, 0.012, -0.014); // 染色
        list.push_back(kchrome); // 加入
        FilmProfile vista = makeFilm("agfa_vista_200", "爱克发 Vista 200", "Agfa Vista 200", "negative",
                                     0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, false); // Vista
        setTints(vista, 0.016, 0.004, -0.004, 0.024, 0.010, -0.012); // 染色
        list.push_back(vista); // 加入
        FilmProfile lomo = makeFilm("lomography_color_800", "乐魔 Color 800", "Lomography Color 800", "negative",
                                    0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, false); // Lomo
        setMatrix(lomo, 1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12); // 矩阵
        setTints(lomo, 0.020, -0.004, 0.018, 0.020, 0.016, -0.006); // 染色
        list.push_back(lomo); // 加入
        return list; // 返回
    }

    // 相纸列表。
    const std::vector<PrintProfile>& printProfiles() // 相纸列表
    {
        static std::vector<PrintProfile> list; // 静态
        if (!list.empty()) // 已初始化
            return list; // 返回
        auto makePrint = [](const char* id, const char* zh, const char* en, const char* group,
                            double contrast, double white, double black, double warmth,
                            double saturation, double gamma, bool mono) // 构造
        {
            PrintProfile p; // 结果
            p.id = id;
            p.nameZh = zh;
            p.nameEn = en;
            p.group = group; // 字符串
            p.contrast = contrast;
            p.paperWhite = white;
            p.blackDensity = black; // 影调
            p.warmth = warmth;
            p.saturation = saturation;
            p.gamma = gamma; // 色彩
            p.monochrome = mono; // 黑白
            return p; // 返回
        };
        list.push_back(makePrint("none", "无（直接扫描）", "None (Direct Scan)", "none",
                                 0.40, 1.0, 0.0, 0.0, 1.0, 1.0, false)); // 无
        list.push_back(makePrint("kodak_portra_endura", "柯达 Portra Endura", "Kodak Portra Endura", "still",
                                 0.45, 0.975, 0.035, 0.10, 1.02, 1.0, false)); // 人像
        list.push_back(makePrint("kodak_supra_endura", "柯达 Supra Endura", "Kodak Supra Endura", "still",
                                 0.50, 0.965, 0.045, 0.04, 1.06, 1.02, false)); // 高饱和
        list.push_back(makePrint("fujifilm_crystal_archive", "富士 Crystal Archive", "Fujifilm Crystal Archive", "still",
                                 0.48, 0.985, 0.030, -0.06, 1.04, 1.0, false)); // 富士
        list.push_back(makePrint("kodak_ektacolor_edge", "柯达 Ektacolor Edge", "Kodak Ektacolor Edge", "cine",
                                 0.55, 0.955, 0.055, 0.02, 1.08, 1.05, false)); // 电影
        list.push_back(makePrint("cinestill_c41", "Cinestill C-41", "Cinestill C-41", "cine",
                                 0.52, 0.950, 0.060, -0.02, 1.05, 1.03, false)); // C41
        list.push_back(makePrint("ilford_multigrade_rc", "伊尔福 Multigrade RC", "Ilford Multigrade RC", "bw",
                                 0.62, 0.970, 0.040, 0.0, 0.0, 1.0, true)); // 黑白
        list.push_back(makePrint("kodak_polycontrast", "柯达 Polycontrast", "Kodak Polycontrast", "bw",
                                 0.58, 0.965, 0.045, 0.0, 0.0, 1.0, true)); // 黑白
        return list; // 返回
    }

    // 查找胶片。
    const FilmProfile* findFilm(const std::string& id) // 查找
    {
        for (const FilmProfile& p : filmProfiles()) // 遍历
            if (p.id == id) return &p; // 匹配
        return nullptr; // 未找到
    }

    // 查找相纸。
    const PrintProfile* findPrint(const std::string& id) // 查找
    {
        for (const PrintProfile& p : printProfiles()) // 遍历
            if (p.id == id) return &p; // 匹配
        return nullptr; // 未找到
    }

    // 自动测光：反转片保守、黑白适中、负片正常。
    double filmAutoExposureEv(const Bitmap& src, const FilmProfile* film) // 自动曝光
    {
        const double ev = ops::estimateAutoExposureEv(src); // 数字测光
        if (!film) // 无胶片
            return ev * 0.8; // 轻微
        if (film->group == "positive") return ev * 0.7; // 反转片
        if (film->group == "bw") return ev * 0.9; // 黑白
        return ev; // 负片
    }

    // 胶片渲染：曝光→预闪→滤镜→矩阵→特性曲线→饱和/染色→EDR→编码→混合。
    Bitmap applyFilm(const Bitmap& src, const Params& params) // 渲染
    {
        if (src.empty()) // 空图
            return src; // 返回
        const FilmProfile* film = findFilm(params.filmStock); // 胶片
        const PrintProfile* paper = findPrint(params.printStock); // 相纸
        if ((!film && !paper) || params.filmStrength <= 0.0) // 无任何资料
            return src; // 原样
        if (film && film->id == "none" && paper && paper->id == "none"
            && std::fabs(params.filmExposure) < 1e-6 && std::fabs(params.printExposure) < 1e-6) // 全中性
            return src; // 原样
        double autoEv = params.autoExposure ? filmAutoExposureEv(src, film) : 0.0; // 自动曝光
        const double exposureGain = std::pow(2.0, params.filmExposure + params.printExposure + autoEv); // 总增益
        const double strength = clampd(params.filmStrength, 0.0, 1.0); // 混合
        const double preflashLift = clampd(params.preflash / 100.0, 0.0, 1.0) * 0.10; // 预闪
        const double yShift = clampd(params.printY / 100.0, -1.0, 1.0); // 黄滤镜
        const double mShift = clampd(params.printM / 100.0, -1.0, 1.0); // 洋红
        const double filterGainB = clampd(1.0 - yShift * 0.18, 0.45, 1.8); // 蓝增益
        const double filterGainG = clampd(1.0 - mShift * 0.18, 0.45, 1.8); // 绿增益
        double decode[256]; // sRGB 解码
        for (int i = 0; i < 256; ++i) decode[i] = srgbToLinear(i / 255.0); // 建表
        const int LUT_N = 1024; // 曲线表长
        std::vector<double> toneLut(size_t(LUT_N) + 1); // 曲线表
        const double contrast = film ? film->contrast : 0.4; // 对比
        const double toe = film ? film->toe : 0.15; // 趾部
        const double shoulder = film ? film->shoulder : 0.3; // 肩部
        const double lift = film ? film->lift : 0.0; // 抬升
        const double paperContrast = paper ? paper->contrast : 0.4; // 相纸对比
        const double paperWhite = paper ? paper->paperWhite : 1.0; // 纸白
        const double blackDensity = paper ? paper->blackDensity : 0.0; // 黑密度
        const double paperGamma = paper ? paper->gamma : 1.0; // 相纸伽马
        for (int i = 0; i <= LUT_N; ++i) // 建曲线
        {
            const double x = double(i) / LUT_N; // 输入
            double s = smoothstep(0.0, 1.0, x); // S 曲线
            double y = lerpd(x, s, contrast * 0.75); // 混合
            y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)); // 趾部
            y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y); // 肩部
            y = y * (1.0 - lift) + lift * (1.0 - std::exp(-x * 6.0)); // 抬升
            double printV = blackDensity + y * (paperWhite - blackDensity); // 相纸映射
            printV = clampd(printV, 0.0, 1.0); // 钳制
            printV = std::pow(printV, 1.0 / std::max(0.2, paperGamma)); // 伽马
            printV = lerpd(printV, smoothstep(0.0, 1.0, printV), paperContrast * 0.5); // 相纸对比
            toneLut[size_t(i)] = clampd(printV, 0.0, 1.0); // 写表
        }
        const int ENC_N = 4096; // 编码表长
        std::vector<int> encode(size_t(ENC_N) + 1); // 编码表
        for (int i = 0; i <= ENC_N; ++i) encode[size_t(i)] = unitToByte(linearToSrgb(double(i) / ENC_N)); // 建表
        double m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 默认矩阵
        if (film) // 有胶片
            for (int i = 0; i < 9; ++i) m[i] = film->matrix[i]; // 复制
        const double saturation = film ? film->saturation : 1.0; // 饱和
        const double warmth = (film ? film->warmth : 0.0) + (paper ? paper->warmth : 0.0); // 暖调
        const double paperSat = paper ? paper->saturation : 1.0; // 相纸饱和
        const double totalSat = saturation * paperSat; // 总饱和
        const bool mono = (film && film->monochrome) || (paper && paper->monochrome); // 黑白
        const bool edr = params.edrEnabled; // EDR
        Bitmap out = src; // 输出
        parallelRows(out.height, [&](int y0, int y1) // 并行
        {
            for (int y = y0; y < y1; ++y) // 每行
            {
                uint32_t* row = out.line(y); // 行
                for (int x = 0; x < out.width; ++x) // 每列
                {
                    const uint32_t p = row[x]; // 像素
                    const double origR = pixR(p) / 255.0; // 原红
                    const double origG = pixG(p) / 255.0; // 原绿
                    const double origB = pixB(p) / 255.0; // 原蓝
                    double r = decode[pixR(p)] * exposureGain + preflashLift; // 线性红
                    double g = decode[pixG(p)] * exposureGain + preflashLift; // 线性绿
                    double b = decode[pixB(p)] * exposureGain + preflashLift; // 线性蓝
                    b *= filterGainB; // 黄滤镜
                    g *= filterGainG; // 洋红滤镜
                    const double mr = m[0] * r + m[1] * g + m[2] * b; // 新红
                    const double mg = m[3] * r + m[4] * g + m[5] * b; // 新绿
                    const double mb = m[6] * r + m[7] * g + m[8] * b; // 新蓝
                    r = mr;
                    g = mg;
                    b = mb; // 写回
                    auto tone = [&](double v) // 曲线
                    {
                        const double idx = clampd(v, 0.0, 1.0) * LUT_N; // 下标
                        const int i0 = int(idx); // 下界
                        const int i1 = std::min(LUT_N, i0 + 1); // 上界
                        return lerpd(toneLut[size_t(i0)], toneLut[size_t(i1)], idx - i0); // 插值
                    };
                    r = tone(r);
                    g = tone(g);
                    b = tone(b); // 逐通道
                    if (mono) // 黑白
                    {
                        const double luma = 0.28 * r + 0.62 * g + 0.10 * b; // 权重
                        r = g = b = luma; // 同值
                    }
                    else // 彩色
                    {
                        const double luma = luma709f(r, g, b); // 亮度
                        r = lerpd(luma, r, totalSat); // 饱和
                        g = lerpd(luma, g, totalSat); // 饱和
                        b = lerpd(luma, b, totalSat); // 饱和
                    }
                    const double luma2 = luma709f(r, g, b); // 当前亮度
                    const double sw = (1.0 - luma2) * (1.0 - luma2); // 暗部权重
                    const double hw = luma2 * luma2; // 高光权重
                    double tintR = 0, tintG = 0, tintB = 0; // 染色
                    if (film) // 胶片染色
                    {
                        tintR += film->shadowTint[0] * sw + film->highlightTint[0] * hw; // 红
                        tintG += film->shadowTint[1] * sw + film->highlightTint[1] * hw; // 绿
                        tintB += film->shadowTint[2] * sw + film->highlightTint[2] * hw; // 蓝
                    }
                    tintR += warmth * 0.02 * (0.4 + hw); // 暖调红
                    tintB -= warmth * 0.02 * (0.4 + hw); // 暖调蓝
                    r = clampd(r + tintR, 0.0, 1.0); // 写红
                    g = clampd(g + tintG, 0.0, 1.0); // 写绿
                    b = clampd(b + tintB, 0.0, 1.0); // 写蓝
                    if (edr) // EDR
                    {
                        auto edrCurve = [](double v)
                        {
                            const double k = 0.12;
                            return (v * (1.0 + k)) / (1.0 + k * v);
                        }; // Reinhard
                        r = edrCurve(r);
                        g = edrCurve(g);
                        b = edrCurve(b); // 逐通道
                    }
                    const int er = encode[size_t(clampi(int(r * ENC_N + 0.5), 0, ENC_N))]; // 编码红
                    const int eg = encode[size_t(clampi(int(g * ENC_N + 0.5), 0, ENC_N))]; // 编码绿
                    const int eb = encode[size_t(clampi(int(b * ENC_N + 0.5), 0, ENC_N))]; // 编码蓝
                    const int fr = int(origR * 255 * (1 - strength) + er * strength + 0.5); // 混合红
                    const int fg = int(origG * 255 * (1 - strength) + eg * strength + 0.5); // 混合绿
                    const int fb = int(origB * 255 * (1 - strength) + eb * strength + 0.5); // 混合蓝
                    row[x] = makePixel(clampi(fr, 0, 255), clampi(fg, 0, 255), clampi(fb, 0, 255), pixA(p)); // 写
                }
            }
        }, 0); // 默认线程
        return out; // 返回
    }
} // namespace xu                                                              // 命名空间结束