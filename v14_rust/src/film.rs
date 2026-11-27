// =============================================================================
// film.rs —— 胶片与相纸资料库 + 外观渲染
// 作者：徐某
// 说明：每款胶片都有一组“可测量参数”：对比、饱和、暖调、肩部/趾部、颗粒倾向、
//       光晕倾向、暗部/高光染色、3×3 色彩矩阵。渲染时按这些参数做逐像素变换。
//       资料值与原作 xu_film.cpp 完全一致，徐某逐行核对过三遍。
// =============================================================================
use crate::image_ops;
use crate::math::{a, argb, b, clamp, clamp_i32, g, lerp, linear_to_srgb, luma709f, r, smoothstep,
                  srgb_to_linear, unit_to_byte};
use crate::params::XuParams;
use crate::xu_image::XuImage;
use rayon::prelude::*;

/// 一款胶片的资料。
#[derive(Clone, Debug)]
pub struct FilmProfile {
    /// 内部 id。
    pub id: &'static str,
    /// 中文名。
    pub name_zh: &'static str,
    /// 英文名。
    pub name_en: &'static str,
    /// 分组 negative/positive/bw/none。
    pub group: &'static str,
    /// 对比 0..1。
    pub contrast: f64,
    /// 饱和倍率（黑白为 0）。
    pub saturation: f64,
    /// 暖调 -1..1。
    pub warmth: f64,
    /// 暗部抬升。
    pub lift: f64,
    /// 高光肩部。
    pub shoulder: f64,
    /// 暗部趾部。
    pub toe: f64,
    /// 颗粒建议。
    pub grain_hint: f64,
    /// 光晕建议。
    pub halation_hint: f64,
    /// 是否黑白。
    pub monochrome: bool,
    /// 暗部染色 RGB。
    pub shadow_tint: [f64; 3],
    /// 高光染色 RGB。
    pub highlight_tint: [f64; 3],
    /// 色彩矩阵。
    pub matrix: [f64; 9],
}

/// 一款相纸的资料。
#[derive(Clone, Debug)]
pub struct PrintProfile {
    /// 内部 id。
    pub id: &'static str,
    /// 中文名。
    pub name_zh: &'static str,
    /// 英文名。
    pub name_en: &'static str,
    /// 分组 still/cine/bw/none。
    pub group: &'static str,
    /// 对比。
    pub contrast: f64,
    /// 纸白亮度。
    pub paper_white: f64,
    /// 最大黑密度。
    pub black_density: f64,
    /// 暖调。
    pub warmth: f64,
    /// 饱和倍率。
    pub saturation: f64,
    /// 相纸伽马。
    pub gamma: f64,
    /// 是否黑白。
    pub monochrome: bool,
}

/// 内部：造一款胶片，减少重复代码。
#[allow(clippy::too_many_arguments)]
fn make_film(id: &'static str, zh: &'static str, en: &'static str, group: &'static str,
             contrast: f64, saturation: f64, warmth: f64, lift: f64, shoulder: f64, toe: f64,
             grain: f64, halation: f64, mono: bool, shadow: [f64; 3], highlight: [f64; 3],
             matrix: [f64; 9]) -> FilmProfile {
    FilmProfile {
        id, name_zh: zh, name_en: en, group, contrast, saturation, warmth, lift,
        shoulder, toe, grain_hint: grain, halation_hint: halation, monochrome: mono,
        shadow_tint: shadow, highlight_tint: highlight, matrix,
    }
}

/// 单位矩阵常量：多款胶片复用。
const IDENTITY: [f64; 9] = [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0];

/// 全部胶片（含 none），顺序与 JSON/UI 一致。
pub fn films() -> Vec<FilmProfile> {
    vec![
        // 徐某按原作顺序逐条抄录，参数一个都没改。
        make_film("none", "无（数字直出）", "None (Digital)", "none", 0.35, 1.00, 0.00, 0.000, 0.10, 0.00, 0.0, 0.0, false, [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], IDENTITY),
        make_film("kodak_portra_400", "柯达 Portra 400", "Kodak Portra 400", "negative", 0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, false, [0.012, 0.006, 0.020], [0.020, 0.014, -0.004], [1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97]),
        make_film("kodak_ektar_100", "柯达 Ektar 100", "Kodak Ektar 100", "negative", 0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, false, [-0.004, 0.0, 0.010], [0.006, 0.010, -0.004], [1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05]),
        make_film("kodak_gold_200", "柯达 Gold 200", "Kodak Gold 200", "negative", 0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, false, [0.018, 0.010, -0.006], [0.030, 0.018, -0.012], IDENTITY),
        make_film("kodak_ultramax_400", "柯达 UltraMax 400", "Kodak UltraMax 400", "negative", 0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, false, [0.012, 0.008, 0.0], [0.022, 0.014, -0.008], IDENTITY),
        make_film("fujifilm_superia_400", "富士 Superia 400", "Fujifilm Superia 400", "negative", 0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, false, [-0.010, 0.012, 0.016], [0.004, 0.010, -0.010], [0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0]),
        make_film("fujifilm_velvia_50", "富士 Velvia 50", "Fujifilm Velvia 50", "positive", 0.72, 1.30, -0.06, 0.000, 0.22, 0.42, 8.0, 10.0, false, [-0.006, 0.0, 0.012], [0.010, 0.006, -0.006], [1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10]),
        make_film("fujifilm_provia_100f", "富士 Provia 100F", "Fujifilm Provia 100F", "positive", 0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, false, [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], IDENTITY),
        make_film("kodak_portra_800", "柯达 Portra 800", "Kodak Portra 800", "negative", 0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, false, [0.014, 0.008, 0.020], [0.024, 0.016, -0.008], IDENTITY),
        make_film("cinestill_800t", "Cinestill 800T", "Cinestill 800T", "negative", 0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, false, [-0.012, 0.0, 0.030], [0.030, 0.010, -0.010], [1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08]),
        make_film("kodak_trix_400", "柯达 Tri-X 400", "Kodak Tri-X 400", "bw", 0.68, 0.00, 0.00, 0.020, 0.35, 0.40, 38.0, 0.0, true, [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], IDENTITY),
        make_film("ilford_hp5_400", "伊尔福 HP5 Plus 400", "Ilford HP5 Plus 400", "bw", 0.60, 0.00, 0.00, 0.030, 0.42, 0.34, 44.0, 0.0, true, [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], IDENTITY),
        make_film("fujifilm_acros_100", "富士 Acros 100 II", "Fujifilm Acros 100 II", "bw", 0.55, 0.00, 0.00, 0.010, 0.30, 0.36, 12.0, 0.0, true, [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], IDENTITY),
        make_film("kodak_kodachrome_64", "柯达 Kodachrome 64", "Kodak Kodachrome 64", "positive", 0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, false, [0.010, 0.0, -0.008], [0.020, 0.012, -0.014], IDENTITY),
        make_film("agfa_vista_200", "爱克发 Vista 200", "Agfa Vista 200", "negative", 0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, false, [0.016, 0.004, -0.004], [0.024, 0.010, -0.012], IDENTITY),
        make_film("lomography_color_800", "乐魔 Color 800", "Lomography Color 800", "negative", 0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, false, [0.020, -0.004, 0.018], [0.020, 0.016, -0.006], [1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12]),
    ]
}

/// 全部相纸（含 none）。
pub fn prints() -> Vec<PrintProfile> {
    // 内部小工具：造一款相纸，避免十行重复赋值。
    let make = |id, zh, en, group, c, white, black, warm, sat, gamma, mono| PrintProfile {
        id, name_zh: zh, name_en: en, group, contrast: c, paper_white: white,
        black_density: black, warmth: warm, saturation: sat, gamma, monochrome: mono,
    };
    vec![
        make("none", "无（直接扫描）", "None (Direct Scan)", "none", 0.40, 1.0, 0.0, 0.0, 1.0, 1.0, false),
        make("kodak_portra_endura", "柯达 Portra Endura", "Kodak Portra Endura", "still", 0.45, 0.975, 0.035, 0.10, 1.02, 1.0, false),
        make("kodak_supra_endura", "柯达 Supra Endura", "Kodak Supra Endura", "still", 0.50, 0.965, 0.045, 0.04, 1.06, 1.02, false),
        make("fujifilm_crystal_archive", "富士 Crystal Archive", "Fujifilm Crystal Archive", "still", 0.48, 0.985, 0.030, -0.06, 1.04, 1.0, false),
        make("kodak_ektacolor_edge", "柯达 Ektacolor Edge", "Kodak Ektacolor Edge", "cine", 0.55, 0.955, 0.055, 0.02, 1.08, 1.05, false),
        make("cinestill_c41", "Cinestill C-41", "Cinestill C-41", "cine", 0.52, 0.950, 0.060, -0.02, 1.05, 1.03, false),
        make("ilford_multigrade_rc", "伊尔福 Multigrade RC", "Ilford Multigrade RC", "bw", 0.62, 0.970, 0.040, 0.0, 0.0, 1.0, true),
        make("kodak_polycontrast", "柯达 Polycontrast", "Kodak Polycontrast", "bw", 0.58, 0.965, 0.045, 0.0, 0.0, 1.0, true),
    ]
}

/// 按 id 找胶片，找不到返回 None。
pub fn find_film(id: &str) -> Option<FilmProfile> {
    films().into_iter().find(|f| f.id == id)        // 线性查找，数量很少
}

/// 按 id 找相纸。
pub fn find_print(id: &str) -> Option<PrintProfile> {
    prints().into_iter().find(|p| p.id == id)       // 同上
}

/// 自动测光：数字测光按胶片宽容度打折。
pub fn auto_exposure_ev(source: &XuImage, film: Option<&FilmProfile>) -> f64 {
    let ev = image_ops::estimate_auto_exposure_ev(source); // 数字测光
    match film {
        None => ev * 0.8,                           // 没胶片时保守
        Some(f) if f.group == "positive" => ev * 0.7, // 反转片更保守
        Some(f) if f.group == "bw" => ev * 0.9,     // 黑白适中
        Some(_) => ev,                              // 负片正常
    }
}

/// 胶片渲染主函数：线性光曝光 → 矩阵 → 1025 点特性曲线 → 黑白/饱和 → 染色/暖调 → EDR → sRGB。
pub fn apply_film(source: &XuImage, p: &XuParams) -> XuImage {
    let film = find_film(&p.film_stock);            // 胶片
    let paper = find_print(&p.print_stock);         // 相纸
    if (film.is_none() && paper.is_none()) || p.film_strength <= 0.0 {
        return source.clone();                      // 无胶片
    }
    // 全部中性且无曝光时直接返回，省一次全图遍历。
    if let (Some(f), Some(pr)) = (&film, &paper) {
        if f.id == "none" && pr.id == "none" && p.film_exposure.abs() < 1e-6 && p.print_exposure.abs() < 1e-6 {
            return source.clone();
        }
    }
    let auto_ev = if p.auto_exposure { auto_exposure_ev(source, film.as_ref()) } else { 0.0 }; // 自动测光
    let exposure_gain = 2f64.powf(p.film_exposure + p.print_exposure + auto_ev); // 总曝光
    let strength = clamp(p.film_strength, 0.0, 1.0); // 混合强度
    let preflash_lift = clamp(p.preflash / 100.0, 0.0, 1.0) * 0.10; // 预闪底灰
    let y_shift = clamp(p.print_y / 100.0, -1.0, 1.0); // 黄滤镜
    let m_shift = clamp(p.print_m / 100.0, -1.0, 1.0); // 洋红滤镜
    let filter_gain_b = clamp(1.0 - y_shift * 0.18, 0.45, 1.8); // 蓝增益
    let filter_gain_g = clamp(1.0 - m_shift * 0.18, 0.45, 1.8); // 绿增益
    let edr = p.edr_enabled;                        // 扩展动态范围
    // 预计算 sRGB 解码表。
    let mut decode = [0f64; 256];
    for (i, slot) in decode.iter_mut().enumerate() {
        *slot = srgb_to_linear(i as f64 / 255.0);
    }
    // 组合胶片+相纸的特性曲线，1025 点。
    const LUT_N: usize = 1024;
    let mut tone_lut = [0f64; LUT_N + 1];
    let contrast = film.as_ref().map(|f| f.contrast).unwrap_or(0.4); // 胶片对比
    let toe = film.as_ref().map(|f| f.toe).unwrap_or(0.15);          // 趾部
    let shoulder = film.as_ref().map(|f| f.shoulder).unwrap_or(0.3); // 肩部
    let lift = film.as_ref().map(|f| f.lift).unwrap_or(0.0);         // 抬升
    let paper_contrast = paper.as_ref().map(|p| p.contrast).unwrap_or(0.4); // 相纸对比
    let paper_white = paper.as_ref().map(|p| p.paper_white).unwrap_or(1.0); // 纸白
    let black_density = paper.as_ref().map(|p| p.black_density).unwrap_or(0.0); // 黑密度
    let paper_gamma = paper.as_ref().map(|p| p.gamma).unwrap_or(1.0); // 相纸伽马
    for i in 0..=LUT_N {
        let x = i as f64 / LUT_N as f64;            // 输入
        let s = smoothstep(0.0, 1.0, x);            // 基础 S 曲线
        let mut y = lerp(x, s, contrast * 0.75);    // 按对比混合
        y *= 1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y); // 压深阴影
        y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y); // 压高光
        y = y * (1.0 - lift) + lift * (1.0 - (-x * 6.0).exp()); // 抬暗部
        let mut print_v = black_density + y * (paper_white - black_density); // 相纸映射
        print_v = clamp(print_v, 0.0, 1.0);         // 钳制
        print_v = print_v.powf(1.0 / paper_gamma.max(0.2)); // 相纸伽马
        print_v = lerp(print_v, smoothstep(0.0, 1.0, print_v), paper_contrast * 0.5); // 相纸对比
        tone_lut[i] = clamp(print_v, 0.0, 1.0);     // 写入
    }
    // 预计算线性→sRGB 编码表。
    const ENC_N: usize = 4096;
    let mut encode = [0u8; ENC_N + 1];
    for (i, slot) in encode.iter_mut().enumerate() {
        *slot = unit_to_byte(linear_to_srgb(i as f64 / ENC_N as f64));
    }
    let m = film.as_ref().map(|f| f.matrix).unwrap_or(IDENTITY); // 矩阵
    let saturation = film.as_ref().map(|f| f.saturation).unwrap_or(1.0); // 胶片饱和
    let warmth = film.as_ref().map(|f| f.warmth).unwrap_or(0.0)
        + paper.as_ref().map(|p| p.warmth).unwrap_or(0.0); // 暖调
    let paper_sat = paper.as_ref().map(|p| p.saturation).unwrap_or(1.0); // 相纸饱和
    let total_sat = saturation * paper_sat;         // 总饱和
    let mono = film.as_ref().map(|f| f.monochrome).unwrap_or(false)
        || paper.as_ref().map(|p| p.monochrome).unwrap_or(false); // 黑白
    // 逐通道查特性曲线，闭包内部做线性插值。
    let tone = |v: f64| -> f64 {
        let idx = clamp(v, 0.0, 1.0) * LUT_N as f64;
        let i0 = idx as usize;
        let i1 = (i0 + 1).min(LUT_N);
        lerp(tone_lut[i0], tone_lut[i1], idx - i0 as f64)
    };
    let mut dst = source.clone();                   // 结果
    let w = source.width as usize;
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p_out) in row.iter_mut().enumerate() {
            let pix = source.pixels[y * w + x];     // 源像素
            let orig_r = r(pix) as f64 / 255.0;     // 原红
            let orig_g = g(pix) as f64 / 255.0;     // 原绿
            let orig_b = b(pix) as f64 / 255.0;     // 原蓝
            // 线性化 + 曝光 + 预闪。
            let mut rr = decode[r(pix) as usize] * exposure_gain + preflash_lift;
            let mut gg = decode[g(pix) as usize] * exposure_gain + preflash_lift;
            let mut bb = decode[b(pix) as usize] * exposure_gain + preflash_lift;
            bb *= filter_gain_b;                    // 黄滤镜
            gg *= filter_gain_g;                    // 洋红滤镜
            // 色彩矩阵。
            let mr = m[0] * rr + m[1] * gg + m[2] * bb;
            let mg = m[3] * rr + m[4] * gg + m[5] * bb;
            let mb = m[6] * rr + m[7] * gg + m[8] * bb;
            rr = mr; gg = mg; bb = mb;
            // 逐通道套特性曲线。
            rr = tone(rr); gg = tone(gg); bb = tone(bb);
            if mono {
                // 黑白权重偏绿，接近传统全色片观感。
                let luma_m = 0.28 * rr + 0.62 * gg + 0.10 * bb;
                rr = luma_m; gg = luma_m; bb = luma_m;
            } else {
                // 彩色：按总饱和向亮度插值。
                let luma = luma709f(rr, gg, bb);
                rr = lerp(luma, rr, total_sat);
                gg = lerp(luma, gg, total_sat);
                bb = lerp(luma, bb, total_sat);
            }
            // 暗部/高光染色 + 暖调。
            let luma2 = luma709f(rr, gg, bb);
            let shadow_weight = (1.0 - luma2) * (1.0 - luma2);
            let high_weight = luma2 * luma2;
            let mut tr = 0.0;
            let mut tg = 0.0;
            let mut tb = 0.0;
            if let Some(f) = &film {
                tr += f.shadow_tint[0] * shadow_weight + f.highlight_tint[0] * high_weight;
                tg += f.shadow_tint[1] * shadow_weight + f.highlight_tint[1] * high_weight;
                tb += f.shadow_tint[2] * shadow_weight + f.highlight_tint[2] * high_weight;
            }
            tr += warmth * 0.02 * (0.4 + high_weight); // 暖红
            tb -= warmth * 0.02 * (0.4 + high_weight); // 暖减蓝
            rr = clamp(rr + tr, 0.0, 1.0);
            gg = clamp(gg + tg, 0.0, 1.0);
            bb = clamp(bb + tb, 0.0, 1.0);
            if edr {
                // Reinhard 压缩高光，公式与规格一致。
                const K: f64 = 0.12;
                rr = rr * (1.0 + K) / (1.0 + K * rr);
                gg = gg * (1.0 + K) / (1.0 + K * gg);
                bb = bb * (1.0 + K) / (1.0 + K * bb);
            }
            // 编码回 sRGB：先钳到 0..ENC_N 再查表。
            let er = encode[clamp_i32((rr * ENC_N as f64 + 0.5) as i32, 0, ENC_N as i32) as usize];
            let eg = encode[clamp_i32((gg * ENC_N as f64 + 0.5) as i32, 0, ENC_N as i32) as usize];
            let eb = encode[clamp_i32((bb * ENC_N as f64 + 0.5) as i32, 0, ENC_N as i32) as usize];
            // 按强度与原图混合，保留原 alpha。
            let fr = clamp_i32((orig_r * 255.0 * (1.0 - strength) + er as f64 * strength + 0.5) as i32, 0, 255) as u8;
            let fg = clamp_i32((orig_g * 255.0 * (1.0 - strength) + eg as f64 * strength + 0.5) as i32, 0, 255) as u8;
            let fb = clamp_i32((orig_b * 255.0 * (1.0 - strength) + eb as f64 * strength + 0.5) as i32, 0, 255) as u8;
            *p_out = argb(a(pix), fr, fg, fb);
        }
    });
    dst
}
