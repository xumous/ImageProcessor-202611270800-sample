/* =============================================================================
 * xu_film.c —— 胶片/相纸资料表与胶片渲染
 * 作者：徐某
 * 资料值是“死的”，渲染流程是“活的”。徐某把这两部分写在一起，方便边看表边
 * 核对：线性光曝光 → 矩阵 → 1025 点特性曲线 → 黑白/饱和 → 染色/暖调 → EDR。
 * ========================================================================== */
#include "xu_film.h"
#include "xu_ops.h"

/* 平移：取较小值的小工具，避免依赖 fmin 的宏。 */
static double xu_min_d(double a, double b) { return a < b ? a : b; }

/* 单位矩阵快捷写法。 */
#define XU_IDENT9 1,0,0, 0,1,0, 0,0,1

/* 16 款胶片（含 none），顺序与 shared/data/films.json 完全一致。 */
static const XuFilmProfile g_films[] = {
    {
        L"none", L"无（数字直出）", L"None (Digital)", L"none", 0.35, 1.00, 0.00, 0.000, 0.10, 0.00, 0.0, 0.0, FALSE,
        {0, 0, 0}, {0, 0, 0}, {XU_IDENT9}
    },
    {
        L"kodak_portra_400", L"柯达 Portra 400", L"Kodak Portra 400", L"negative", 0.42, 0.98, 0.22, 0.020, 0.45, 0.18,
        18.0, 28.0, FALSE,
        {0.012, 0.006, 0.020}, {0.020, 0.014, -0.004}, {1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97}
    },
    {
        L"kodak_ektar_100", L"柯达 Ektar 100", L"Kodak Ektar 100", L"negative", 0.58, 1.16, -0.04, 0.004, 0.30, 0.30,
        10.0, 16.0, FALSE,
        {-0.004, 0.0, 0.010}, {0.006, 0.010, -0.004}, {1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05}
    },
    {
        L"kodak_gold_200", L"柯达 Gold 200", L"Kodak Gold 200", L"negative", 0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0,
        22.0, FALSE,
        {0.018, 0.010, -0.006}, {0.030, 0.018, -0.012}, {XU_IDENT9}
    },
    {
        L"kodak_ultramax_400", L"柯达 UltraMax 400", L"Kodak UltraMax 400", L"negative", 0.47, 1.04, 0.18, 0.030, 0.40,
        0.24, 30.0, 26.0, FALSE,
        {0.012, 0.008, 0.0}, {0.022, 0.014, -0.008}, {XU_IDENT9}
    },
    {
        L"fujifilm_superia_400", L"富士 Superia 400", L"Fujifilm Superia 400", L"negative", 0.50, 1.08, -0.10, 0.018,
        0.38, 0.26, 28.0, 20.0, FALSE,
        {-0.010, 0.012, 0.016}, {0.004, 0.010, -0.010}, {0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0}
    },
    {
        L"fujifilm_velvia_50", L"富士 Velvia 50", L"Fujifilm Velvia 50", L"positive", 0.72, 1.30, -0.06, 0.000, 0.22,
        0.42, 8.0, 10.0, FALSE,
        {-0.006, 0.0, 0.012}, {0.010, 0.006, -0.006}, {1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10}
    },
    {
        L"fujifilm_provia_100f", L"富士 Provia 100F", L"Fujifilm Provia 100F", L"positive", 0.56, 1.10, -0.02, 0.006,
        0.32, 0.28, 12.0, 12.0, FALSE,
        {0, 0, 0}, {0, 0, 0}, {XU_IDENT9}
    },
    {
        L"kodak_portra_800", L"柯达 Portra 800", L"Kodak Portra 800", L"negative", 0.44, 0.98, 0.26, 0.035, 0.52, 0.18,
        34.0, 34.0, FALSE,
        {0.014, 0.008, 0.020}, {0.024, 0.016, -0.008}, {XU_IDENT9}
    },
    {
        L"cinestill_800t", L"Cinestill 800T", L"Cinestill 800T", L"negative", 0.48, 1.02, -0.24, 0.030, 0.46, 0.20,
        32.0, 82.0, FALSE,
        {-0.012, 0.0, 0.030}, {0.030, 0.010, -0.010}, {1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08}
    },
    {
        L"kodak_trix_400", L"柯达 Tri-X 400", L"Kodak Tri-X 400", L"bw", 0.68, 0.00, 0.00, 0.020, 0.35, 0.40, 38.0, 0.0,
        TRUE,
        {0, 0, 0}, {0, 0, 0}, {XU_IDENT9}
    },
    {
        L"ilford_hp5_400", L"伊尔福 HP5 Plus 400", L"Ilford HP5 Plus 400", L"bw", 0.60, 0.00, 0.00, 0.030, 0.42, 0.34,
        44.0, 0.0, TRUE,
        {0, 0, 0}, {0, 0, 0}, {XU_IDENT9}
    },
    {
        L"fujifilm_acros_100", L"富士 Acros 100 II", L"Fujifilm Acros 100 II", L"bw", 0.55, 0.00, 0.00, 0.010, 0.30, 0.36,
        12.0, 0.0, TRUE,
        {0, 0, 0}, {0, 0, 0}, {XU_IDENT9}
    },
    {
        L"kodak_kodachrome_64", L"柯达 Kodachrome 64", L"Kodak Kodachrome 64", L"positive", 0.66, 1.14, 0.12, 0.008, 0.30,
        0.38, 14.0, 14.0, FALSE,
        {0.010, 0.0, -0.008}, {0.020, 0.012, -0.014}, {XU_IDENT9}
    },
    {
        L"agfa_vista_200", L"爱克发 Vista 200", L"Agfa Vista 200", L"negative", 0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0,
        24.0, FALSE,
        {0.016, 0.004, -0.004}, {0.024, 0.010, -0.012}, {XU_IDENT9}
    },
    {
        L"lomography_color_800", L"乐魔 Color 800", L"Lomography Color 800", L"negative", 0.58, 1.22, 0.10, 0.040, 0.48,
        0.30, 40.0, 30.0, FALSE,
        {0.020, -0.004, 0.018}, {0.020, 0.016, -0.006}, {1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12}
    }
};

/* 8 款相纸（含 none）。 */
static const XuPrintProfile g_prints[] = {
    {L"none", L"无（直接扫描）", L"None (Direct Scan)", L"none", 0.40, 1.000, 0.000, 0.00, 1.00, 1.00, FALSE},
    {
        L"kodak_portra_endura", L"柯达 Portra Endura", L"Kodak Portra Endura", L"still", 0.45, 0.975, 0.035, 0.10, 1.02,
        1.00, FALSE
    },
    {
        L"kodak_supra_endura", L"柯达 Supra Endura", L"Kodak Supra Endura", L"still", 0.50, 0.965, 0.045, 0.04, 1.06,
        1.02, FALSE
    },
    {
        L"fujifilm_crystal_archive", L"富士 Crystal Archive", L"Fujifilm Crystal Archive", L"still", 0.48, 0.985, 0.030,
        -0.06, 1.04, 1.00, FALSE
    },
    {
        L"kodak_ektacolor_edge", L"柯达 Ektacolor Edge", L"Kodak Ektacolor Edge", L"cine", 0.55, 0.955, 0.055, 0.02, 1.08,
        1.05, FALSE
    },
    {L"cinestill_c41", L"Cinestill C-41", L"Cinestill C-41", L"cine", 0.52, 0.950, 0.060, -0.02, 1.05, 1.03, FALSE},
    {
        L"ilford_multigrade_rc", L"伊尔福 Multigrade RC", L"Ilford Multigrade RC", L"bw", 0.62, 0.970, 0.040, 0.00, 0.00,
        1.00, TRUE
    },
    {
        L"kodak_polycontrast", L"柯达 Polycontrast", L"Kodak Polycontrast", L"bw", 0.58, 0.965, 0.045, 0.00, 0.00, 1.00,
        TRUE
    }
};

/* 资料库访问实现。 */
int xu_film_count(void) { return (int)(sizeof(g_films) / sizeof(g_films[0])); } /* 胶片数量 */
const XuFilmProfile* xu_film_at(int index)
{
    return (index >= 0 && index < xu_film_count()) ? &g_films[index] : NULL;
} /* 按序取 */
const XuFilmProfile* xu_film_find(const wchar_t* id)
{
    /* 按 id 找 */
    if (!id) return NULL; /* 空 */
    for (int i = 0; i < xu_film_count(); ++i) /* 遍历 */
        if (_wcsicmp(g_films[i].id, id) == 0) return &g_films[i]; /* 命中 */
    return NULL; /* 未找到 */
}

int xu_print_count(void) { return (int)(sizeof(g_prints) / sizeof(g_prints[0])); } /* 相纸数量 */
const XuPrintProfile* xu_print_at(int index)
{
    return (index >= 0 && index < xu_print_count()) ? &g_prints[index] : NULL;
} /* 按序取 */
const XuPrintProfile* xu_print_find(const wchar_t* id)
{
    /* 按 id 找 */
    if (!id) return NULL; /* 空 */
    for (int i = 0; i < xu_print_count(); ++i) /* 遍历 */
        if (_wcsicmp(g_prints[i].id, id) == 0) return &g_prints[i]; /* 命中 */
    return NULL; /* 未找到 */
}

/* 自动测光：数字测光按胶片宽容度打折。 */
static double xu_film_auto_ev(const XuImage* src, const XuFilmProfile* film)
{
    double ev = xu_ops_auto_exposure_ev(src); /* 数字测光 */
    if (!film) return ev * 0.8; /* 没胶片保守 */
    if (wcscmp(film->group, L"positive") == 0) return ev * 0.7; /* 反转片更保守 */
    if (wcscmp(film->group, L"bw") == 0) return ev * 0.9; /* 黑白适中 */
    return ev; /* 负片正常 */
}

/* 特性曲线查表：线性插值。 */
static double xu_film_tone(const double* lut, double v)
{
    double idx = xu_clamp(v, 0.0, 1.0) * 1024.0; /* 映射到 0..1024 */
    int i0 = (int)idx; /* 下界 */
    int i1 = i0 < 1024 ? i0 + 1 : 1024; /* 上界 */
    return xu_lerp(lut[i0], lut[i1], idx - i0); /* 插值 */
}

/* 胶片渲染主函数。 */
XuImage* xu_film_apply(const XuImage* src, const XuParams* p)
{
    if (!src || !p) return NULL; /* 防空 */
    const XuFilmProfile* film = xu_film_find(p->filmStock); /* 胶片 */
    const XuPrintProfile* paper = xu_print_find(p->printStock); /* 相纸 */
    if ((!film && !paper) || p->filmStrength <= 1e-9) return xu_image_clone(src); /* 无胶片 */
    if (film && wcscmp(film->id, L"none") == 0 && paper && wcscmp(paper->id, L"none") == 0
        && fabs(p->filmExposure) < 1e-9 && fabs(p->printExposure) < 1e-9)
        return xu_image_clone(src); /* 全中性直接返回 */
    double autoEv = p->autoExposure ? xu_film_auto_ev(src, film) : 0.0; /* 自动测光 */
    double exposureGain = pow(2.0, p->filmExposure + p->printExposure + autoEv); /* 总曝光 */
    double strength = xu_clamp(p->filmStrength, 0.0, 1.0); /* 混合强度 */
    double preflashLift = xu_clamp(p->preflash / 100.0, 0.0, 1.0) * 0.10; /* 预闪底灰 */
    double yShift = xu_clamp(p->printY / 100.0, -1.0, 1.0); /* 黄滤镜 */
    double mShift = xu_clamp(p->printM / 100.0, -1.0, 1.0); /* 洋红滤镜 */
    double filterGainB = xu_clamp(1.0 - yShift * 0.18, 0.45, 1.8); /* 蓝增益 */
    double filterGainG = xu_clamp(1.0 - mShift * 0.18, 0.45, 1.8); /* 绿增益 */
    int edr = p->edrEnabled; /* 扩展动态范围 */
    double decode[256]; /* sRGB 解码表 */
    for (int i = 0; i < 256; ++i) decode[i] = xu_srgb_to_linear(i / 255.0); /* 预计算 */
    const int LUTN = 1024; /* 曲线点数 */
    double toneLut[1025]; /* 特性曲线 */
    double contrast = film ? film->contrast : 0.4; /* 胶片对比 */
    double toe = film ? film->toe : 0.15; /* 趾部 */
    double shoulder = film ? film->shoulder : 0.3; /* 肩部 */
    double lift = film ? film->lift : 0.0; /* 抬升 */
    double paperContrast = paper ? paper->contrast : 0.4; /* 相纸对比 */
    double paperWhite = paper ? paper->paperWhite : 1.0; /* 纸白 */
    double blackDensity = paper ? paper->blackDensity : 0.0; /* 黑密度 */
    double paperGamma = paper ? paper->gamma : 1.0; /* 相纸伽马 */
    for (int i = 0; i <= LUTN; ++i)
    {
        /* 逐点构造 */
        double x = (double)i / LUTN; /* 输入 */
        double s = xu_smoothstep(0.0, 1.0, x); /* 基础 S 曲线 */
        double y = xu_lerp(x, s, contrast * 0.75); /* 按对比混合 */
        y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)); /* 压深阴影 */
        y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y); /* 压高光 */
        y = y * (1.0 - lift) + lift * (1.0 - exp(-x * 6.0)); /* 抬暗部 */
        double printV = blackDensity + y * (paperWhite - blackDensity); /* 相纸映射 */
        printV = xu_clamp(printV, 0.0, 1.0); /* 钳制 */
        printV = pow(printV, 1.0 / (paperGamma > 0.2 ? paperGamma : 0.2)); /* 相纸伽马 */
        printV = xu_lerp(printV, xu_smoothstep(0.0, 1.0, printV), paperContrast * 0.5); /* 相纸对比 */
        toneLut[i] = xu_clamp(printV, 0.0, 1.0); /* 写入 */
    }
    const int ENCN = 4096; /* 编码表点数 */
    int encode[4097]; /* 线性→sRGB */
    for (int i = 0; i <= ENCN; ++i) encode[i] = xu_unit_to_byte(xu_linear_to_srgb((double)i / ENCN)); /* 预计算 */
    const double* m = film ? film->matrix : g_films[0].matrix; /* 矩阵 */
    double saturation = film ? film->saturation : 1.0; /* 胶片饱和 */
    double warmth = (film ? film->warmth : 0.0) + (paper ? paper->warmth : 0.0); /* 暖调 */
    double paperSat = paper ? paper->saturation : 1.0; /* 相纸饱和 */
    double totalSat = saturation * paperSat; /* 总饱和 */
    int mono = (film && film->monochrome) || (paper && paper->monochrome); /* 黑白 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 分配失败 */
    int w = src->w; /* 宽 */
    for (int y = 0; y < src->h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            XuPixel pix = dst->px[(size_t)y * w + x]; /* 原像素 */
            double origR = XU_R(pix) / 255.0; /* 原红 */
            double origG = XU_G(pix) / 255.0; /* 原绿 */
            double origB = XU_B(pix) / 255.0; /* 原蓝 */
            double r = decode[XU_R(pix)] * exposureGain + preflashLift; /* 线性化+曝光+预闪 */
            double g = decode[XU_G(pix)] * exposureGain + preflashLift; /* 绿 */
            double b = decode[XU_B(pix)] * exposureGain + preflashLift; /* 蓝 */
            b *= filterGainB; /* 黄滤镜 */
            g *= filterGainG; /* 洋红滤镜 */
            double mr = m[0] * r + m[1] * g + m[2] * b; /* 矩阵红 */
            double mg = m[3] * r + m[4] * g + m[5] * b; /* 矩阵绿 */
            double mb = m[6] * r + m[7] * g + m[8] * b; /* 矩阵蓝 */
            r = mr;
            g = mg;
            b = mb; /* 写回 */
            r = xu_film_tone(toneLut, r); /* 红特性曲线 */
            g = xu_film_tone(toneLut, g); /* 绿特性曲线 */
            b = xu_film_tone(toneLut, b); /* 蓝特性曲线 */
            if (mono)
            {
                /* 黑白 */
                double lumaM = 0.28 * r + 0.62 * g + 0.10 * b; /* 黑白权重 */
                r = g = b = lumaM; /* 三通道相同 */
            }
            else
            {
                /* 彩色饱和 */
                double luma = xu_luma709f(r, g, b); /* 亮度 */
                r = xu_lerp(luma, r, totalSat); /* 红 */
                g = xu_lerp(luma, g, totalSat); /* 绿 */
                b = xu_lerp(luma, b, totalSat); /* 蓝 */
            }
            double luma2 = xu_luma709f(r, g, b); /* 染色用亮度 */
            double shadowWeight = (1.0 - luma2) * (1.0 - luma2); /* 阴影权重 */
            double highWeight = luma2 * luma2; /* 高光权重 */
            double tR = 0, tG = 0, tB = 0; /* 染色量 */
            if (film)
            {
                /* 胶片染色 */
                tR += film->shadowTint[0] * shadowWeight + film->highlightTint[0] * highWeight; /* 红 */
                tG += film->shadowTint[1] * shadowWeight + film->highlightTint[1] * highWeight; /* 绿 */
                tB += film->shadowTint[2] * shadowWeight + film->highlightTint[2] * highWeight; /* 蓝 */
            }
            tR += warmth * 0.02 * (0.4 + highWeight); /* 暖调加红 */
            tB -= warmth * 0.02 * (0.4 + highWeight); /* 暖调减蓝 */
            r = xu_clamp(r + tR, 0.0, 1.0); /* 红钳制 */
            g = xu_clamp(g + tG, 0.0, 1.0); /* 绿钳制 */
            b = xu_clamp(b + tB, 0.0, 1.0); /* 蓝钳制 */
            if (edr)
            {
                /* 扩展动态范围 */
                const double k = 0.12; /* Reinhard 系数 */
                r = r * (1.0 + k) / (1.0 + k * r); /* 红 */
                g = g * (1.0 + k) / (1.0 + k * g); /* 绿 */
                b = b * (1.0 + k) / (1.0 + k * b); /* 蓝 */
            }
            int er = encode[xu_clamp_i((int)(r * ENCN + 0.5), 0, ENCN)]; /* 编码红 */
            int eg = encode[xu_clamp_i((int)(g * ENCN + 0.5), 0, ENCN)]; /* 编码绿 */
            int eb = encode[xu_clamp_i((int)(b * ENCN + 0.5), 0, ENCN)]; /* 编码蓝 */
            int fr = xu_clamp_i((int)(origR * 255.0 * (1.0 - strength) + er * strength + 0.5), 0, 255); /* 混合红 */
            int fg = xu_clamp_i((int)(origG * 255.0 * (1.0 - strength) + eg * strength + 0.5), 0, 255); /* 混合绿 */
            int fb = xu_clamp_i((int)(origB * 255.0 * (1.0 - strength) + eb * strength + 0.5), 0, 255); /* 混合蓝 */
            dst->px[(size_t)y * w + x] = XU_ARGB(XU_A(pix), fr, fg, fb); /* 写回保留 alpha */
        }
    }
    return dst; /* 返回 */
}