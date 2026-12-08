// =============================================================================
// image_ops.rs —— 手写像素算子库
// 作者：徐某
// 说明：每个算法都照着原作逐行翻译，没有调用 OpenCV；行循环用 rayon 自动并行。
// 所有函数输入输出都是 XuImage，按 0xAARRGGBB 处理，保留 alpha 通道。
// =============================================================================
use crate::math::{a, argb, b, clamp, clamp_i32, g, hsv_to_rgb, lerp, linear_to_srgb, luma709,
                  luma709f, noise_hash, r, rgb_to_hsv, smoothstep, srgb_to_linear, unit_to_byte};
use crate::xu_image::XuImage;
use rayon::prelude::*;

/// 直方图数据：RGB + 亮度四条 256 桶曲线。
#[derive(Clone)]
pub struct XuHistogram {
    /// 红通道计数。
    pub red: [u32; 256],
    /// 绿通道计数。
    pub green: [u32; 256],
    /// 蓝通道计数。
    pub blue: [u32; 256],
    /// 亮度计数。
    pub luma: [u32; 256],
    /// 最大计数，用于绘图归一化。
    pub max_count: u32,
}

impl Default for XuHistogram {
    /// 全零直方图；max_count 至少 1，避免绘图除零。
    fn default() -> Self {
        Self { red: [0; 256], green: [0; 256], blue: [0; 256], luma: [0; 256], max_count: 1 }
    }
}

/// 内部：取一个像素的 Rec.709 亮度（0..255）。
#[inline]
fn luma_of(p: u32) -> f64 {
    luma709(r(p) as i32, g(p) as i32, b(p) as i32) // 标准亮度公式
}

/// 应用三条 256 项通道 LUT：一次遍历完成三通道映射。
pub fn apply_channel_luts(src: &XuImage, lr: &[u8; 256], lg: &[u8; 256], lb: &[u8; 256]) -> XuImage {
    let mut dst = src.clone();                      // 复制，保留 alpha
    let w = src.width as usize;                     // 行宽
    dst.pixels.par_chunks_mut(w).for_each(|row| {   // 逐行并行
        for p in row.iter_mut() {
            let alpha = a(*p);                      // 保留透明
            *p = argb(alpha, lr[r(*p) as usize], lg[g(*p) as usize], lb[b(*p) as usize]); // 查表
        }
    });
    dst
}

/// 曝光补偿：在线性光空间乘 2^EV，再编码回 sRGB。
pub fn apply_exposure(src: &XuImage, ev: f64) -> XuImage {
    if ev.abs() < 1e-6 {
        return src.clone();                         // 无需处理
    }
    let gain = 2f64.powf(ev);                       // 线性增益
    let mut lut = [0u8; 256];                       // 单通道表
    for (i, slot) in lut.iter_mut().enumerate() {
        *slot = unit_to_byte(linear_to_srgb(srgb_to_linear(i as f64 / 255.0) * gain)); // 物理正确
    }
    apply_channel_luts(src, &lut, &lut, &lut)       // 三通道共用
}

/// 亮度/对比度：围绕 0.5 中灰线性拉伸，再叠加亮度偏移。
pub fn apply_brightness_contrast(src: &XuImage, brightness: f64, contrast: f64) -> XuImage {
    let bb = brightness / 100.0;                    // 亮度归一
    let cc = 1.0 + contrast / 100.0;                // 对比系数
    let mut lut = [0u8; 256];                       // 表
    for (i, slot) in lut.iter_mut().enumerate() {
        let v = i as f64 / 255.0;                   // 归一
        *slot = unit_to_byte((v - 0.5) * cc + 0.5 + bb * 0.5); // 公式
    }
    apply_channel_luts(src, &lut, &lut, &lut)       // 应用
}

/// 高光/阴影恢复：按亮度掩膜分别加/减。
pub fn apply_highlights_shadows(src: &XuImage, highlights: f64, shadows: f64) -> XuImage {
    if highlights.abs() < 1e-6 && shadows.abs() < 1e-6 {
        return src.clone();                         // 无需
    }
    let hi = highlights / 100.0;                    // 高光系数
    let sh = shadows / 100.0;                       // 阴影系数
    let mut dst = src.clone();                      // 结果
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let rr = r(*p) as f64 / 255.0;          // 红
            let gg = g(*p) as f64 / 255.0;          // 绿
            let bb = b(*p) as f64 / 255.0;          // 蓝
            let luma = luma709f(rr, gg, bb);        // 亮度
            // 高光按 luma² 加权、阴影按 (1-luma)² 加权，避免中灰被误伤。
            let delta = hi * luma * luma * 0.45 + sh * (1.0 - luma) * (1.0 - luma) * 0.45;
            *p = argb(a(*p), unit_to_byte(rr + delta), unit_to_byte(gg + delta), unit_to_byte(bb + delta));
        }
    });
    dst
}

/// 白平衡：以 6500K 为基准算三通道增益，叠加色调与微调。
pub fn apply_white_balance(src: &XuImage, temperature: f64, tint: f64, sr: f64, sg: f64, sb: f64) -> XuImage {
    let (base_r, base_g, base_b) = crate::math::kelvin_to_rgb(6500.0); // 基准白点
    let (tr, tg, tb) = crate::math::kelvin_to_rgb(temperature);        // 目标白点
    let mut gain_r = if tr > 1e-4 { base_r / tr } else { 4.0 };         // 红增益
    let mut gain_g = if tg > 1e-4 { base_g / tg } else { 4.0 };         // 绿增益
    let mut gain_b = if tb > 1e-4 { base_b / tb } else { 4.0 };         // 蓝增益
    gain_g *= 1.0 / (1.0 + tint / 200.0);           // 色调：正=洋红
    gain_r *= (sr / 100.0).exp();                   // 红微调
    gain_g *= (sg / 100.0).exp();                   // 绿微调
    gain_b *= (sb / 100.0).exp();                   // 蓝微调
    gain_r = clamp(gain_r, 0.2, 5.0);               // 限制极端值
    gain_g = clamp(gain_g, 0.2, 5.0);
    gain_b = clamp(gain_b, 0.2, 5.0);
    let mut dst = src.clone();                      // 结果
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            *p = argb(a(*p),
                unit_to_byte(r(*p) as f64 / 255.0 * gain_r),
                unit_to_byte(g(*p) as f64 / 255.0 * gain_g),
                unit_to_byte(b(*p) as f64 / 255.0 * gain_b)); // 三通道乘增益
        }
    });
    dst
}

/// 饱和度/自然饱和度/色相偏移：低饱和区域自然饱和度增强更多。
pub fn apply_color_adjust(src: &XuImage, saturation: f64, vibrance: f64, hue_shift: f64) -> XuImage {
    if saturation.abs() < 1e-6 && vibrance.abs() < 1e-6 && hue_shift.abs() < 1e-6 {
        return src.clone();                         // 无需
    }
    let sat_factor = 1.0 + saturation / 100.0;      // 饱和系数
    let vib_factor = vibrance / 100.0;              // 自然饱和系数
    let do_hue = hue_shift.abs() > 1e-6;            // 是否需要转 HSV
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let mut rr = r(*p) as f64 / 255.0;      // 红
            let mut gg = g(*p) as f64 / 255.0;      // 绿
            let mut bb = b(*p) as f64 / 255.0;      // 蓝
            if do_hue {
                // 色相旋转走 HSV，保证亮度不变。
                let (mut h, s, v) = rgb_to_hsv(rr, gg, bb);
                h = (h + hue_shift + 360.0) % 360.0;
                let (nr, ng, nb) = hsv_to_rgb(h, s, v);
                rr = nr; gg = ng; bb = nb;
            }
            let luma = luma709f(rr, gg, bb);        // 亮度
            rr = lerp(luma, rr, sat_factor);        // 全局饱和
            gg = lerp(luma, gg, sat_factor);
            bb = lerp(luma, bb, sat_factor);
            let max_c = rr.max(gg).max(bb);         // 最大通道
            let min_c = rr.min(gg).min(bb);         // 最小通道
            let cur_sat = if max_c <= 1e-6 { 0.0 } else { (max_c - min_c) / max_c }; // 当前饱和
            let vib = vib_factor * (1.0 - cur_sat) * 0.8; // 低饱和增强更多
            rr = lerp(luma, rr, 1.0 + vib);         // 自然饱和
            gg = lerp(luma, gg, 1.0 + vib);
            bb = lerp(luma, bb, 1.0 + vib);
            *p = argb(a(*p), unit_to_byte(rr), unit_to_byte(gg), unit_to_byte(bb));
        }
    });
    dst
}

/// 伽马：f(x)=(x/255)^(1/gamma)。
pub fn apply_gamma(src: &XuImage, gamma: f64) -> XuImage {
    if (gamma - 1.0).abs() < 1e-6 {
        return src.clone();                         // 无需
    }
    let inv = 1.0 / gamma.max(0.01);                // 指数
    let mut lut = [0u8; 256];
    for (i, slot) in lut.iter_mut().enumerate() {
        *slot = unit_to_byte((i as f64 / 255.0).powf(inv)); // 构建
    }
    apply_channel_luts(src, &lut, &lut, &lut)       // 应用
}

/// 灰度化：按三个整数权重加权平均（允许负权重）。
pub fn to_grayscale(src: &XuImage, wr: i32, wg: i32, wb: i32) -> XuImage {
    let sum = (wr.abs() + wg.abs() + wb.abs()).max(1); // 权重和，防除零
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let gray = (((r(*p) as i32 * wr) + (g(*p) as i32 * wg) + (b(*p) as i32 * wb)) / sum)
                .clamp(0, 255) as u8;               // 加权平均
            *p = argb(a(*p), gray, gray, gray);     // 写灰度
        }
    });
    dst
}

/// 单通道盒式模糊：用行/列前缀和做到 O(1)/像素，徐某最得意的优化之一。
fn blur_plane(plane: &[i32], w: usize, h: usize, radius: usize) -> Vec<i32> {
    let mut tmp = vec![0i32; plane.len()];          // 横向结果
    tmp.par_chunks_mut(w).enumerate().for_each(|(y, out_row)| {
        let mut prefix = vec![0i32; w + 1];         // 行前缀和
        let row = y * w;                            // 行起点
        for x in 0..w {
            prefix[x + 1] = prefix[x] + plane[row + x]; // 构建前缀和
        }
        for x in 0..w {
            let l = x.saturating_sub(radius);       // 左边界
            let rr = (x + radius).min(w - 1);       // 右边界
            out_row[x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1) as i32; // 区间均值
        }
    });
    let mut out = vec![0i32; plane.len()];          // 纵向结果
    // 列方向不能直接 par_chunks，用 (0..w) 并行，每个任务处理一列。
    let results: Vec<Vec<i32>> = (0..w).into_par_iter().map(|x| {
        let mut col = vec![0i32; h];                // 单列输出
        let mut prefix = vec![0i32; h + 1];         // 列前缀和
        for y in 0..h {
            prefix[y + 1] = prefix[y] + tmp[y * w + x]; // 构建
        }
        for y in 0..h {
            let t = y.saturating_sub(radius);       // 上边界
            let btm = (y + radius).min(h - 1);      // 下边界
            col[y] = (prefix[btm + 1] - prefix[t]) / (btm - t + 1) as i32; // 均值
        }
        col
    }).collect();
    for (x, col) in results.into_iter().enumerate() {
        for y in 0..h {
            out[y * w + x] = col[y];                // 回填
        }
    }
    out
}

/// 盒式模糊（均值滤波），三个通道分别处理，保留 alpha。
pub fn box_blur(src: &XuImage, radius: i32) -> XuImage {
    if radius <= 0 {
        return src.clone();                         // 半径非法
    }
    let w = src.width as usize;
    let h = src.height as usize;
    let rr = (radius as usize).min((w.max(h) / 2).max(1)); // 限幅
    let mut dst = src.clone();                      // 结果
    let n = w * h;                                  // 像素数
    for ch in 0..3 {
        // 0=红 1=绿 2=蓝，逐通道抽平面、模糊、写回。
        let shift = match ch { 0 => 16, 1 => 8, _ => 0 };
        let mut plane = vec![0i32; n];              // 单通道平面
        for (i, p) in dst.pixels.iter().enumerate() {
            plane[i] = ((p >> shift) & 0xFF) as i32; // 抽取
        }
        let blurred = blur_plane(&plane, w, h, rr); // 模糊
        for (i, p) in dst.pixels.iter_mut().enumerate() {
            let alpha = a(*p);                      // 保留 alpha
            let red = if ch == 0 { blurred[i] as u8 } else { r(*p) }; // 红
            let green = if ch == 1 { blurred[i] as u8 } else { g(*p) }; // 绿
            let blue = if ch == 2 { blurred[i] as u8 } else { b(*p) };  // 蓝
            *p = argb(alpha, red, green, blue);     // 合成
        }
    }
    dst
}

/// 均值滤波：半径 0 不处理，否则就是盒式模糊。
pub fn mean_filter(src: &XuImage, radius: i32) -> XuImage {
    if radius <= 0 { src.clone() } else { box_blur(src, radius) } // 复用
}

/// 高斯模糊：三次盒式近似（σ 越大越平滑），与规格完全一致。
pub fn gaussian_blur(src: &XuImage, sigma: f64) -> XuImage {
    if sigma <= 0.1 {
        return src.clone();                         // 太小
    }
    let r1 = ((sigma * 0.75).round() as i32).max(1); // 第一次半径
    let r2 = ((sigma * 0.6).round() as i32).max(1);  // 第二次半径
    let result = box_blur(src, r1);                 // 第一次
    let result = box_blur(&result, r2);             // 第二次
    box_blur(&result, r1)                           // 第三次
}

/// 动感模糊：沿角度方向做线性卷积，双线性采样。
pub fn motion_blur(src: &XuImage, angle_degrees: f64, length: i32) -> XuImage {
    if length <= 1 {
        return src.clone();                         // 无需
    }
    let w = src.width as usize;
    let rad = angle_degrees * crate::math::DEG2RAD; // 转弧度
    let (sin, cos) = rad.sin_cos();                 // 方向
    let dx = cos;
    let dy = sin;
    let half = (length / 2).max(1);                 // 半长
    let n = (half * 2 + 1) as f64;                  // 样本数
    let mut dst = XuImage::new(src.width, src.height);
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for x in 0..w {
            let (mut ar, mut ag, mut ab, mut aa) = (0f64, 0f64, 0f64, 0f64); // 累加器
            for k in -half..=half {
                // 沿方向采样，k 为偏移量。
                let p = src.sample_bilinear(x as f64 + dx * k as f64, y as f64 + dy * k as f64);
                aa += a(p) as f64; ar += r(p) as f64; ag += g(p) as f64; ab += b(p) as f64;
            }
            row[x] = argb((aa / n + 0.5) as u8, (ar / n + 0.5) as u8,
                          (ag / n + 0.5) as u8, (ab / n + 0.5) as u8); // 平均
        }
    });
    dst
}

/// 径向模糊：从中心向外缩放采样，产生速度感。
pub fn radial_blur(src: &XuImage, strength: i32) -> XuImage {
    if strength <= 0 {
        return src.clone();                         // 无需
    }
    let w = src.width as usize;
    let cx = (src.width as f64 - 1.0) / 2.0;        // 中心 x
    let cy = (src.height as f64 - 1.0) / 2.0;       // 中心 y
    let samples = strength.clamp(4, 24);            // 采样数
    let k_strength = strength as f64 / 100.0;       // 强度归一
    let mut dst = XuImage::new(src.width, src.height);
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for x in 0..w {
            let (mut ar, mut ag, mut ab, mut aa) = (0f64, 0f64, 0f64, 0f64);
            for k in 0..samples {
                let t = 1.0 - (k as f64 / samples as f64) * k_strength; // 缩放比例
                let p = src.sample_bilinear(cx + (x as f64 - cx) * t, cy + (y as f64 - cy) * t); // 采样
                aa += a(p) as f64; ar += r(p) as f64; ag += g(p) as f64; ab += b(p) as f64;
            }
            let n = samples as f64;
            row[x] = argb((aa / n + 0.5) as u8, (ar / n + 0.5) as u8,
                          (ag / n + 0.5) as u8, (ab / n + 0.5) as u8); // 平均
        }
    });
    dst
}

/// 反锐化掩模：p + (p-blur)*amount，带最小差异阈值。
pub fn unsharp_mask(src: &XuImage, radius: f64, amount: f64, threshold: f64) -> XuImage {
    if amount.abs() <= 1e-6 {
        return src.clone();                         // 无需
    }
    let blurred = gaussian_blur(src, radius.max(0.3)); // 模糊版
    let mut dst = src.clone();                      // 结果
    let thr = threshold * 2.55;                     // 阈值换算到 0..255
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let bp = blurred.pixels[y * w + x];     // 模糊像素
            let dr = r(*p) as f64 - r(bp) as f64;   // 红差
            let dg = g(*p) as f64 - g(bp) as f64;   // 绿差
            let db = b(*p) as f64 - b(bp) as f64;   // 蓝差
            let max_diff = dr.abs().max(dg.abs()).max(db.abs()); // 最大差
            if max_diff < thr {
                continue;                           // 低于阈值不锐化
            }
            *p = argb(a(*p),
                clamp_i32((r(*p) as f64 + dr * amount) as i32, 0, 255) as u8,
                clamp_i32((g(*p) as f64 + dg * amount) as i32, 0, 255) as u8,
                clamp_i32((b(*p) as f64 + db * amount) as i32, 0, 255) as u8);
        }
    });
    dst
}

/// 边缘保留降噪：3×3 双边权重，随后可做色度降噪。
pub fn denoise(src: &XuImage, luma: f64, chroma: f64) -> XuImage {
    if luma <= 0.0 && chroma <= 0.0 {
        return src.clone();                         // 无需
    }
    let w = src.width as usize;
    let h = src.height as usize;
    let sigma = (luma / 100.0 * 55.0).max(1.0);     // 相似度阈值
    let mut tmp = XuImage::new(src.width, src.height); // 中间结果
    tmp.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for x in 0..w {
            let center = src.pixels[y * w + x];     // 中心像素
            let (mut sum_r, mut sum_g, mut sum_b, mut sum_w) = (0f64, 0f64, 0f64, 0f64);
            for dy in -1..=1 {
                for dx in -1..=1 {
                    let p = src.get(x as i32 + dx, y as i32 + dy); // 邻域
                    let diff = (r(p) as f64 - r(center) as f64).abs()
                        + (g(p) as f64 - g(center) as f64).abs()
                        + (b(p) as f64 - b(center) as f64).abs(); // 颜色差
                    let weight = (-(diff * diff) / (2.0 * sigma * sigma + 1e-6)).exp(); // 高斯权重
                    sum_r += r(p) as f64 * weight;
                    sum_g += g(p) as f64 * weight;
                    sum_b += b(p) as f64 * weight;
                    sum_w += weight;
                }
            }
            let keep = 1.0 - luma / 200.0;          // 保留中心比例
            row[x] = argb(a(center),
                clamp_i32((r(center) as f64 * keep + sum_r / sum_w * (1.0 - keep)) as i32, 0, 255) as u8,
                clamp_i32((g(center) as f64 * keep + sum_g / sum_w * (1.0 - keep)) as i32, 0, 255) as u8,
                clamp_i32((b(center) as f64 * keep + sum_b / sum_w * (1.0 - keep)) as i32, 0, 255) as u8);
        }
    });
    if chroma > 0.0 {
        // 色度降噪：用亮度-色度差做轻微模糊，只动颜色不动明暗。
        let blurred = box_blur(&tmp, 1);
        let mix = chroma / 100.0 * 0.7;             // 混合比例
        let mut out = tmp.clone();
        let ww = w;
        out.pixels.par_chunks_mut(ww).enumerate().for_each(|(y, row)| {
            for x in 0..ww {
                let p = tmp.pixels[y * ww + x];     // 原
                let bp = blurred.pixels[y * ww + x]; // 模糊
                let y0 = luma_of(p);
                let y1 = luma_of(bp);
                let dr = (r(bp) as f64 - y1) - (r(p) as f64 - y0); // 红色度差
                let dg = (g(bp) as f64 - y1) - (g(p) as f64 - y0); // 绿色度差
                let db = (b(bp) as f64 - y1) - (b(p) as f64 - y0); // 蓝色度差
                row[x] = argb(a(p),
                    clamp_i32((r(p) as f64 + dr * mix) as i32, 0, 255) as u8,
                    clamp_i32((g(p) as f64 + dg * mix) as i32, 0, 255) as u8,
                    clamp_i32((b(p) as f64 + db * mix) as i32, 0, 255) as u8);
            }
        });
        return out;
    }
    tmp
}

/// 清晰度/局部对比：大半径反锐化掩模。
pub fn clarity(src: &XuImage, amount: f64, radius: i32) -> XuImage {
    if amount.abs() < 1e-6 {
        src.clone()
    } else {
        unsharp_mask(src, radius.max(2) as f64, amount / 100.0 * 0.9, 0.0) // 复用
    }
}

/// 去雾：暗通道先验简化版；负值则加雾。
pub fn dehaze(src: &XuImage, amount: f64) -> XuImage {
    if amount.abs() < 1e-6 {
        return src.clone();                         // 无需
    }
    let w = src.width as usize;
    let h = src.height as usize;
    let radius = ((w.min(h) / 40).max(2)) as i32;   // 雾估计半径
    let veil = box_blur(src, radius);               // 雾层
    let k = amount / 100.0;                         // 强度
    let mut dst = src.clone();                      // 结果
    if k < 0.0 {
        // 负值：往“雾色”方向混合。
        let mix = (-k).min(1.0) * 0.85;             // 混合比例
        dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
            for (x, p) in row.iter_mut().enumerate() {
                let v = veil.pixels[y * w + x];     // 雾像素
                let tr = r(v) as f64 * 0.55 + 245.0 * 0.45; // 目标雾色
                let tg = g(v) as f64 * 0.55 + 245.0 * 0.45;
                let tb = b(v) as f64 * 0.55 + 245.0 * 0.45;
                *p = argb(a(*p),
                    clamp_i32((r(*p) as f64 * (1.0 - mix) + tr * mix) as i32, 0, 255) as u8,
                    clamp_i32((g(*p) as f64 * (1.0 - mix) + tg * mix) as i32, 0, 255) as u8,
                    clamp_i32((b(*p) as f64 * (1.0 - mix) + tb * mix) as i32, 0, 255) as u8);
            }
        });
        return dst;
    }
    // 正值：估计透射率，反解无雾图像。
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let v = veil.pixels[y * w + x];         // 雾像素
            let dark = r(v).min(g(v)).min(b(v)) as f64; // 暗通道
            let t = clamp(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0); // 透射率
            let fix = |c: u8| -> u8 {
                unit_to_byte(((c as f64 / 255.0 - 0.9 * (1.0 - t)) / t) + (1.0 - t) * 0.15) // 反解
            };
            *p = argb(a(*p), fix(r(*p)), fix(g(*p)), fix(b(*p)));
        }
    });
    dst
}

/// 3×3 卷积；gray_result 表示输出灰度。
pub fn convolve3x3(src: &XuImage, kernel: &[f64; 9], bias: f64, gray_result: bool) -> XuImage {
    let w = src.width as usize;
    let mut dst = XuImage::new(src.width, src.height);
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for x in 0..w {
            let (mut sr, mut sg, mut sb) = (0f64, 0f64, 0f64); // 累加
            for ky in -1..=1 {
                for kx in -1..=1 {
                    let p = src.get(x as i32 + kx, y as i32 + ky); // 邻域
                    let k = kernel[((ky + 1) * 3 + (kx + 1)) as usize]; // 系数
                    sr += r(p) as f64 * k;
                    sg += g(p) as f64 * k;
                    sb += b(p) as f64 * k;
                }
            }
            let alpha = a(src.pixels[y * w + x]);   // 保留 alpha
            if gray_result {
                let val = clamp_i32(((sr + sg + sb) / 3.0 + bias + 0.5) as i32, 0, 255) as u8;
                row[x] = argb(alpha, val, val, val); // 灰度输出
            } else {
                row[x] = argb(alpha,
                    clamp_i32((sr + bias + 0.5) as i32, 0, 255) as u8,
                    clamp_i32((sg + bias + 0.5) as i32, 0, 255) as u8,
                    clamp_i32((sb + bias + 0.5) as i32, 0, 255) as u8); // 彩色输出
            }
        }
    });
    dst
}

/// Sobel 边缘强度图（灰度）。
pub fn sobel(src: &XuImage) -> XuImage {
    let gray = to_grayscale(src, 1, 1, 1);          // 先灰度
    let w = src.width as usize;
    let kx = [-1, 0, 1, -2, 0, 2, -1, 0, 1];        // 横向核
    let ky = [-1, -2, -1, 0, 0, 0, 1, 2, 1];        // 纵向核
    let mut dst = XuImage::new(src.width, src.height);
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for x in 0..w {
            let mut gx = 0i32;
            let mut gy = 0i32;
            for j in -1..=1 {
                for i in -1..=1 {
                    let v = r(gray.get(x as i32 + i, y as i32 + j)) as i32; // 灰度值
                    let idx = ((j + 1) * 3 + (i + 1)) as usize; // 核下标
                    gx += v * kx[idx];
                    gy += v * ky[idx];
                }
            }
            let mag = clamp_i32(((gx * gx + gy * gy) as f64).sqrt() as i32, 0, 255) as u8; // 幅值
            row[x] = argb(255, mag, mag, mag);
        }
    });
    dst
}

/// 把红色边缘叠加到彩图。
pub fn sobel_overlay(src: &XuImage, threshold: i32, opacity: f64) -> XuImage {
    let edges = sobel(src);                         // 边缘图
    let mut dst = src.clone();
    let alpha = clamp(opacity, 0.0, 1.0);           // 不透明度
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let e = r(edges.pixels[y * w + x]) as i32; // 边缘强度
            if e < threshold {
                continue;                           // 低于阈值跳过
            }
            let rr = clamp_i32((r(*p) as f64 * (1.0 - alpha) + 255.0 * alpha) as i32, 0, 255) as u8;
            let gg = clamp_i32((g(*p) as f64 * (1.0 - alpha) * 0.6 + g(*p) as f64 * 0.4) as i32, 0, 255) as u8;
            let bb = clamp_i32((b(*p) as f64 * (1.0 - alpha) * 0.6 + b(*p) as f64 * 0.4) as i32, 0, 255) as u8;
            *p = argb(a(*p), rr, gg, bb);           // 红色叠加并压暗绿蓝
        }
    });
    dst
}

/// 固定阈值二值化（先灰度）。
pub fn threshold_fixed(src: &XuImage, threshold: i32) -> XuImage {
    let gray = to_grayscale(src, 1, 1, 1);          // 灰度
    let mut out = gray.clone();
    for p in out.pixels.iter_mut() {
        let v = if r(*p) as i32 > threshold { 255 } else { 0 }; // 二值
        *p = argb(a(*p), v, v, v);
    }
    out
}

/// 自适应阈值：隔点采样求平均亮度作为阈值，返回图像与阈值。
pub fn threshold_adaptive(src: &XuImage) -> (XuImage, i32) {
    let gray = to_grayscale(src, 1, 1, 1);          // 灰度
    let mut sum = 0i64;
    let mut count = 0i64;
    let mut y = 0u32;
    while y < gray.height {
        let mut x = 0u32;
        while x < gray.width {
            sum += r(gray.pixels[(y * gray.width + x) as usize]) as i64; // 累加
            count += 1;
            x += 2;                                 // 隔列
        }
        y += 2;                                     // 隔行
    }
    let used = if count > 0 { (sum / count) as i32 } else { 128 }; // 平均
    (threshold_fixed(&gray, used), used)            // 复用固定阈值
}

/// 色调分离：把 256 级压成 levels 级。
pub fn posterize(src: &XuImage, levels: i32) -> XuImage {
    let n = levels.clamp(2, 32);                    // 级数
    let mut lut = [0u8; 256];
    for (i, slot) in lut.iter_mut().enumerate() {
        let level = (i as f64 / 255.0 * (n - 1) as f64).round(); // 量化
        *slot = ((level / (n - 1) as f64) * 255.0).round() as u8; // 反量化
    }
    apply_channel_luts(src, &lut, &lut, &lut)       // 应用
}

/// 伪彩色：亮度映射到紫→红→黄→绿→青。
pub fn pseudo_color(src: &XuImage) -> XuImage {
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let luma = luma_of(*p) / 255.0;         // 亮度
            let hue = 270.0 - 270.0 * luma;         // 色相
            let (rr, gg, bb) = hsv_to_rgb(hue, 0.85, clamp(0.25 + luma * 0.9, 0.0, 1.0)); // HSV
            *p = argb(a(*p), unit_to_byte(rr), unit_to_byte(gg), unit_to_byte(bb));
        }
    });
    dst
}

/// 对数变换：提亮暗部，参数控制与线性混合比例。
pub fn tone_log(src: &XuImage, strength: f64) -> XuImage {
    let k = clamp(strength, 0.0, 1.0);              // 强度
    let denom = (1.0f64 + 255.0).ln();              // 归一化分母
    let mut lut = [0u8; 256];
    for (i, slot) in lut.iter_mut().enumerate() {
        let log_v = (1.0 + i as f64).ln() / denom * 255.0; // 对数曲线
        *slot = unit_to_byte(lerp(i as f64 / 255.0, log_v / 255.0, k)); // 混合
    }
    apply_channel_luts(src, &lut, &lut, &lut)       // 应用
}

/// 反色：255-x，一次查表搞定。
pub fn invert(src: &XuImage) -> XuImage {
    let mut lut = [0u8; 256];
    for (i, slot) in lut.iter_mut().enumerate() {
        *slot = 255 - i as u8;                      // 反相
    }
    apply_channel_luts(src, &lut, &lut, &lut)       // 应用
}

/// 分段线性对比拉伸。
pub fn contrast_stretch(src: &XuImage, param: i32) -> XuImage {
    let knee = clamp(param as f64 / 100.0, 0.05, 0.45); // 拐点
    let mut lut = [0u8; 256];
    for (i, slot) in lut.iter_mut().enumerate() {
        let x = i as f64 / 255.0;                   // 输入
        let y = if x < knee {
            x * 0.5                                // 暗部压暗
        } else if x > 1.0 - knee {
            1.0 - (1.0 - x) * 0.5                  // 亮部提亮
        } else {
            0.5 + (x - 0.5) * 1.6                  // 中间拉开
        };
        *slot = unit_to_byte(y);                    // 写入
    }
    apply_channel_luts(src, &lut, &lut, &lut)       // 应用
}

/// 像素化：块内取平均色。
pub fn pixelate(src: &XuImage, block: i32) -> XuImage {
    let bsz = block.clamp(2, 256) as u32;           // 块大小
    let w = src.width;
    let h = src.height;
    let mut dst = XuImage::new(w, h);
    let mut by = 0u32;
    while by < h {
        let mut bx = 0u32;
        while bx < w {
            let x1 = (bx + bsz).min(w);
            let y1 = (by + bsz).min(h);
            let (mut rr, mut gg, mut bb, mut aa, mut n) = (0u64, 0u64, 0u64, 0u64, 0u64);
            for y in by..y1 {
                for x in bx..x1 {
                    let p = src.pixels[(y * w + x) as usize];
                    rr += r(p) as u64; gg += g(p) as u64; bb += b(p) as u64; aa += a(p) as u64; n += 1;
                }
            }
            let avg = argb((aa / n) as u8, (rr / n) as u8, (gg / n) as u8, (bb / n) as u8); // 平均色
            for y in by..y1 {
                for x in bx..x1 {
                    dst.pixels[(y * w + x) as usize] = avg; // 填充
                }
            }
            bx += bsz;
        }
        by += bsz;
    }
    dst
}

/// 浮雕：经典核 {-2,-1,0,-1,1,1,0,1,2} 加 128 偏置。
pub fn emboss(src: &XuImage) -> XuImage {
    convolve3x3(src, &[-2.0, -1.0, 0.0, -1.0, 1.0, 1.0, 0.0, 1.0, 2.0], 128.0, true)
}

/// 素描：灰度反相模糊后做颜色减淡。
pub fn sketch(src: &XuImage) -> XuImage {
    let gray = to_grayscale(src, 1, 1, 1);          // 灰度
    let inv = invert(&gray);                        // 反相
    let blurred = gaussian_blur(&inv, 6.0);         // 大模糊
    let mut out = gray.clone();
    let w = src.width as usize;
    out.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let gv = r(gray.pixels[y * w + x]) as i32; // 灰度
            let bv = r(blurred.pixels[y * w + x]) as i32; // 模糊
            let dodge = if bv >= 255 { 255 } else { ((gv * 255) / (255 - bv + 1)).min(255) }; // 颜色减淡
            *p = argb(a(*p), dodge as u8, dodge as u8, dodge as u8);
        }
    });
    out
}

/// 双色调：按亮度在两种颜色间插值。
pub fn duotone(src: &XuImage, shadow: i32, highlight: i32) -> XuImage {
    let s = shadow as u32;
    let h = highlight as u32;
    let (sr, sg, sb) = (r(s) as f64, g(s) as f64, b(s) as f64); // 暗部色
    let (hr, hg, hb) = (r(h) as f64, g(h) as f64, b(h) as f64); // 亮部色
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let t = luma_of(*p) / 255.0;            // 亮度
            *p = argb(a(*p),
                (sr + (hr - sr) * t) as u8,
                (sg + (hg - sg) * t) as u8,
                (sb + (hb - sb) * t) as u8);        // 插值
        }
    });
    dst
}

/// 暗角：smoothstep 径向遮罩，正数压暗负数提亮。
pub fn vignette(src: &XuImage, amount: f64, midpoint: f64, feather: f64) -> XuImage {
    if amount.abs() < 1e-6 {
        return src.clone();                         // 无需
    }
    let w = src.width as usize;
    let h = src.height as usize;
    let cx = (src.width as f64 - 1.0) / 2.0;        // 中心
    let cy = (src.height as f64 - 1.0) / 2.0;
    let max_dist = (cx * cx + cy * cy).sqrt();      // 最大距离
    let mid = clamp(midpoint / 100.0, 0.05, 0.95);  // 起始
    let feather_k = clamp(feather / 100.0, 0.01, 1.0); // 羽化
    let strength = amount / 100.0;                  // 强度
    let mut dst = src.clone();
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let dx = (x as f64 - cx) / max_dist;    // 归一化距离
            let dy = (y as f64 - cy) / max_dist;
            let dist = (dx * dx + dy * dy).sqrt();  // 距离
            let t = smoothstep(mid, mid + feather_k, dist); // 遮罩
            let factor = 1.0 + strength * t;        // 增益
            *p = argb(a(*p),
                unit_to_byte(r(*p) as f64 / 255.0 * factor),
                unit_to_byte(g(*p) as f64 / 255.0 * factor),
                unit_to_byte(b(*p) as f64 / 255.0 * factor));
        }
    });
    dst
}

/// 柔光：高光模糊后屏幕叠加。
pub fn soft_glow(src: &XuImage, threshold: f64, amount: f64, radius: f64) -> XuImage {
    if amount <= 0.0 {
        return src.clone();                         // 无强度
    }
    let blurred = gaussian_blur(src, radius.max(2.0)); // 模糊
    let thr = clamp(threshold / 100.0, 0.0, 1.0);   // 阈值
    let k = clamp(amount / 100.0, 0.0, 1.0);        // 强度
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let bp = blurred.pixels[y * w + x];     // 模糊像素
            let mask = smoothstep(thr, 1.0, luma_of(bp) / 255.0); // 高光掩膜
            *p = argb(a(*p),
                unit_to_byte((r(*p) as f64 + r(bp) as f64 * mask * k * 0.6) / 255.0),
                unit_to_byte((g(*p) as f64 + g(bp) as f64 * mask * k * 0.6) / 255.0),
                unit_to_byte((b(*p) as f64 + b(bp) as f64 * mask * k * 0.6) / 255.0));
        }
    });
    dst
}

/// 光晕：高光溢出偏红，模拟胶片 Halation。
pub fn halation(src: &XuImage, amount: f64, scale: f64, protect_ev: f64) -> XuImage {
    if amount <= 0.0 {
        return src.clone();                         // 无强度
    }
    let k = clamp(amount / 100.0, 0.0, 1.0);        // 强度
    let sigma = ((src.width.min(src.height) as f64 / 90.0) * scale).max(2.0); // 扩散
    let blurred = gaussian_blur(src, sigma);        // 模糊高光
    let protect = clamp(1.0 - protect_ev / 10.0, 0.15, 1.0); // 保护
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let bp = blurred.pixels[y * w + x];     // 模糊像素
            let mask = smoothstep(0.55, 1.0, luma_of(bp) / 255.0) * protect; // 掩膜
            *p = argb(a(*p),
                clamp_i32((r(*p) as f64 + 200.0 * mask * k) as i32, 0, 255) as u8,
                clamp_i32((g(*p) as f64 + 70.0 * mask * k) as i32, 0, 255) as u8,
                clamp_i32((b(*p) as f64 + 25.0 * mask * k) as i32, 0, 255) as u8);
        }
    });
    dst
}

/// 眩光：大面积高光泛白。
pub fn glare(src: &XuImage, amount: f64, threshold: f64) -> XuImage {
    if amount <= 0.0 {
        return src.clone();                         // 无强度
    }
    let k = clamp(amount / 100.0, 0.0, 1.0);        // 强度
    let blurred = gaussian_blur(src, (src.width.min(src.height) as f64 / 25.0).max(6.0)); // 大模糊
    let thr = clamp(threshold / 100.0, 0.0, 1.0);   // 阈值
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let bp = blurred.pixels[y * w + x];     // 模糊像素
            let mask = smoothstep(thr, 1.0, luma_of(bp) / 255.0); // 掩膜
            let add = (255.0 * mask * k * 0.5) as i32; // 泛白量
            *p = argb(a(*p),
                clamp_i32(r(*p) as i32 + add, 0, 255) as u8,
                clamp_i32(g(*p) as i32 + add, 0, 255) as u8,
                clamp_i32(b(*p) as i32 + add, 0, 255) as u8);
        }
    });
    dst
}

/// 柔光镜：模糊混合 + 类型色偏。
pub fn diffusion(src: &XuImage, kind: i32, strength: f64) -> XuImage {
    if strength <= 0.0 {
        return src.clone();                         // 无强度
    }
    let k = clamp(strength / 100.0, 0.0, 1.0);      // 强度
    let blurred = gaussian_blur(src, (src.width.min(src.height) as f64 / 120.0).max(2.0)); // 模糊
    let (tr, tg, tb) = if kind == 0 {
        (1.05, 1.0, 0.94)                           // 黑柔偏暖
    } else if kind == 1 {
        (1.02, 1.02, 1.02)                          // 白柔
    } else {
        (1.04, 0.98, 1.06)                          // 珠光
    };
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let bp = blurred.pixels[y * w + x];     // 模糊像素
            *p = argb(a(*p),
                unit_to_byte((r(*p) as f64 * (1.0 - k * 0.6) + r(bp) as f64 * k * 0.6 * tr) / 255.0),
                unit_to_byte((g(*p) as f64 * (1.0 - k * 0.6) + g(bp) as f64 * k * 0.6 * tg) / 255.0),
                unit_to_byte((b(*p) as f64 * (1.0 - k * 0.6) + b(bp) as f64 * k * 0.6 * tb) / 255.0));
        }
    });
    dst
}

/// 场景宽容度映射：压缩高光/阴影两端。
pub fn scene_latitude(src: &XuImage, highlight_room: f64, shadow_room: f64, rolloff: f64) -> XuImage {
    if highlight_room.abs() < 1e-6 && shadow_room.abs() < 1e-6 {
        return src.clone();                         // 无需
    }
    let m = rolloff.max(1.0);                       // 过渡指数
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let rr = r(*p) as f64 / 255.0;          // 红
            let gg = g(*p) as f64 / 255.0;          // 绿
            let bb = b(*p) as f64 / 255.0;          // 蓝
            let luma = luma709f(rr, gg, bb);        // 亮度
            let mut mapped = luma;                  // 映射值
            if highlight_room > 0.0 && luma > 0.5 {
                mapped = 0.5 + 0.5 * ((luma - 0.5) / 0.5).powf(1.0 / (1.0 + highlight_room * 0.25)); // 高光压缩
            }
            if shadow_room > 0.0 && luma < 0.5 {
                mapped = 0.5 - 0.5 * ((0.5 - luma) / 0.5).powf(1.0 + shadow_room * 0.25); // 阴影提亮
            }
            let ratio = if luma > 1e-5 { mapped / luma } else { 1.0 }; // 比例
            let scaled = 1.0 + (ratio - 1.0) / m;   // rolloff 调整
            *p = argb(a(*p), unit_to_byte(rr * scaled), unit_to_byte(gg * scaled), unit_to_byte(bb * scaled));
        }
    });
    dst
}

/// 对比遮罩：低频亮度掩膜拉开层次。
pub fn contrast_mask(src: &XuImage, highlights: f64, shadows: f64) -> XuImage {
    if highlights.abs() < 1e-6 && shadows.abs() < 1e-6 {
        return src.clone();                         // 无需
    }
    let base_blur = gaussian_blur(src, (src.width.min(src.height) as f64 / 18.0).max(8.0)); // 低频
    let hi = highlights / 100.0;                    // 高光系数
    let sh = shadows / 100.0;                       // 阴影系数
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let bp = base_blur.pixels[y * w + x];   // 低频像素
            let local = luma_of(bp) / 255.0;        // 局部亮度
            let high_mask = smoothstep(0.5, 1.0, local); // 高光权重
            let delta = hi * high_mask * 55.0 + sh * (1.0 - high_mask) * 55.0; // 增益
            *p = argb(a(*p),
                clamp_i32((r(*p) as f64 + delta) as i32, 0, 255) as u8,
                clamp_i32((g(*p) as f64 + delta) as i32, 0, 255) as u8,
                clamp_i32((b(*p) as f64 + delta) as i32, 0, 255) as u8);
        }
    });
    dst
}

/// 胶片颗粒：哈希噪声，中间调最明显。
pub fn film_grain(src: &XuImage, amount: f64, size: f64, roughness: f64, color_ratio: f64) -> XuImage {
    if amount <= 0.0 {
        return src.clone();                         // 无强度
    }
    let w = src.width as usize;
    let h = src.height as usize;
    let k = clamp(amount / 100.0, 0.0, 1.0) * 42.0; // 基础幅度
    let block = clamp(size, 0.5, 4.0);              // 颗粒尺寸
    let rough = clamp(roughness / 100.0, 0.0, 1.0); // 粗糙度
    let color = clamp(color_ratio / 100.0, 0.0, 1.0); // 彩色比例
    let step = ((block * 1.5).round() as i32).max(1); // 采样步长
    let mut dst = src.clone();
    dst.pixels.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        for (x, p) in row.iter_mut().enumerate() {
            let luma = luma_of(*p) / 255.0;         // 亮度
            let weight = 0.35 + 0.65 * (1.0 - (luma - 0.5).abs() * 2.0); // 中间调最明显
            let n0 = noise_hash(x as i32 / step, y as i32 / step, 1337); // 单色噪声
            let n1 = noise_hash(x as i32 / step, y as i32 / step, 7331); // 彩色噪声
            let n2 = noise_hash(x as i32 / step, y as i32 / step, 4242); // 彩色噪声
            let mono = n0 * k * weight * (1.0 - rough * 0.3); // 单色颗粒
            let cr = lerp(mono, n1 * k * weight, color); // 红
            let cg = lerp(mono, n2 * k * weight, color); // 绿
            let cb = lerp(mono, n0 * k * weight, color); // 蓝
            *p = argb(a(*p),
                clamp_i32((r(*p) as f64 + cr) as i32, 0, 255) as u8,
                clamp_i32((g(*p) as f64 + cg) as i32, 0, 255) as u8,
                clamp_i32((b(*p) as f64 + cb) as i32, 0, 255) as u8);
        }
    });
    let _ = h;                                       // 高度在闭包里按 chunks 推导，这里显式消费避免警告
    dst
}

/// 八色区 HSL：45 度一区，环形距离权重。
pub fn apply_hsl_bands(src: &XuImage, hue: &[f64; 8], sat: &[f64; 8], lum: &[f64; 8]) -> XuImage {
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let mut rr = r(*p) as f64 / 255.0;      // 红
            let mut gg = g(*p) as f64 / 255.0;      // 绿
            let mut bb = b(*p) as f64 / 255.0;      // 蓝
            let (h, s, v) = rgb_to_hsv(rr, gg, bb); // 转 HSV
            let band = clamp_i32((h / 45.0) as i32, 0, 7) as usize; // 色区
            let center = band as f64 * 45.0 + 22.5; // 中心
            let mut distance = (h - center).abs();  // 距离
            if distance > 180.0 {
                distance = 360.0 - distance;        // 环形最短距离
            }
            let weight = (1.0 - distance / 30.0).max(0.0); // 权重
            if weight > 0.0 {
                let nh = (h + hue[band] * 0.3 * weight + 360.0) % 360.0; // 色相
                let ns = clamp(s * (1.0 + sat[band] / 100.0 * weight), 0.0, 1.0); // 饱和
                let nv = clamp(v * (1.0 + lum[band] / 100.0 * weight), 0.0, 1.0); // 明度
                let (nr, ng, nb) = hsv_to_rgb(nh, ns, nv); // 转回
                rr = nr; gg = ng; bb = nb;
            }
            *p = argb(a(*p), unit_to_byte(rr), unit_to_byte(gg), unit_to_byte(bb));
        }
    });
    dst
}

/// 分离色调：阴影/高光各染一种色相。
pub fn apply_split_tone(src: &XuImage, shadow_hue: f64, shadow_sat: f64,
                       highlight_hue: f64, highlight_sat: f64, balance: f64) -> XuImage {
    if shadow_sat <= 0.0 && highlight_sat <= 0.0 {
        return src.clone();                         // 无需
    }
    let (sr, sg, sb) = hsv_to_rgb(shadow_hue, 1.0, 1.0); // 阴影色
    let (hr, hg, hb) = hsv_to_rgb(highlight_hue, 1.0, 1.0); // 高光色
    let split = clamp(0.5 + balance / 200.0, 0.0, 1.0); // 分界
    let s_amount = clamp(shadow_sat / 100.0, 0.0, 1.0) * 0.35; // 阴影强度
    let h_amount = clamp(highlight_sat / 100.0, 0.0, 1.0) * 0.35; // 高光强度
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let luma = luma_of(*p) / 255.0;         // 亮度
            let shadow_mask = (1.0 - smoothstep(0.0, split, luma)) * s_amount; // 阴影权重
            let high_mask = smoothstep(split, 1.0, luma) * h_amount; // 高光权重
            let base = 1.0 - shadow_mask - high_mask; // 原图权重
            let rr = r(*p) as f64 * base + sr * 255.0 * shadow_mask + hr * 255.0 * high_mask;
            let gg = g(*p) as f64 * base + sg * 255.0 * shadow_mask + hg * 255.0 * high_mask;
            let bb = b(*p) as f64 * base + sb * 255.0 * shadow_mask + hb * 255.0 * high_mask;
            *p = argb(a(*p), clamp_i32(rr as i32, 0, 255) as u8,
                clamp_i32(gg as i32, 0, 255) as u8, clamp_i32(bb as i32, 0, 255) as u8);
        }
    });
    dst
}

/// 三色调平衡：阴影/中间调/高光各加 RGB 偏移。
pub fn apply_color_balance(src: &XuImage, shadow: &[f64; 3], mid: &[f64; 3], high: &[f64; 3]) -> XuImage {
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let luma = luma_of(*p) / 255.0;         // 亮度
            let sw = (1.0 - luma) * (1.0 - luma);   // 阴影权重
            let mw = 1.0 - (luma - 0.5).abs() * 2.0; // 中间调权重
            let hw = luma * luma;                   // 高光权重
            let rr = r(*p) as f64 + (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2;
            let gg = g(*p) as f64 + (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2;
            let bb = b(*p) as f64 + (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2;
            *p = argb(a(*p), unit_to_byte(rr / 255.0), unit_to_byte(gg / 255.0), unit_to_byte(bb / 255.0));
        }
    });
    dst
}

/// 灰世界白平衡：返回三通道增益。
pub fn estimate_gray_world(src: &XuImage) -> (f64, f64, f64) {
    let step_x = (src.width / 320).max(1) as usize; // 横向步长
    let step_y = (src.height / 240).max(1) as usize; // 纵向步长
    let mut sum_r = 0u64;
    let mut sum_g = 0u64;
    let mut sum_b = 0u64;
    let mut count = 0u64;
    let mut y = 0u32;
    while y < src.height {
        let mut x = 0u32;
        while x < src.width {
            let p = src.pixels[(y * src.width + x) as usize]; // 像素
            let luma = luma_of(p) as i32;            // 亮度
            if luma >= 20 && luma <= 240 {
                // 排除极黑极白，避免死黑/死白污染平均值。
                sum_r += r(p) as u64;
                sum_g += g(p) as u64;
                sum_b += b(p) as u64;
                count += 1;
            }
            x += step_x as u32;
        }
        y += step_y as u32;
    }
    let avg_r = if count > 0 { sum_r as f64 / count as f64 } else { 128.0 }; // 平均
    let avg_g = if count > 0 { sum_g as f64 / count as f64 } else { 128.0 };
    let avg_b = if count > 0 { sum_b as f64 / count as f64 } else { 128.0 };
    let gray = (avg_r + avg_g + avg_b) / 3.0;       // 目标灰
    (clamp(gray / avg_r.max(1.0), 0.4, 2.5),
     clamp(gray / avg_g.max(1.0), 0.4, 2.5),
     clamp(gray / avg_b.max(1.0), 0.4, 2.5))        // 三通道增益
}

/// 自动曝光：中位亮度 → EV。
pub fn estimate_auto_exposure_ev(src: &XuImage) -> f64 {
    let step_x = (src.width / 400).max(1) as usize; // 横向步长
    let step_y = (src.height / 300).max(1) as usize; // 纵向步长
    let mut samples: Vec<i32> = Vec::new();         // 样本
    let mut y = 0u32;
    while y < src.height {
        let mut x = 0u32;
        while x < src.width {
            samples.push(luma_of(src.pixels[(y * src.width + x) as usize]) as i32); // 收集亮度
            x += step_x as u32;
        }
        y += step_y as u32;
    }
    if samples.is_empty() {
        return 0.0;                                 // 无样本
    }
    samples.sort_unstable();                        // 排序求中位
    let median = (samples[samples.len() / 2].max(1)) as f64; // 中位数
    clamp((0.46 * 255.0 / median).log2(), -3.0, 3.0) // EV
}

/// 统计直方图：四通道一起扫，rayon 归并。
pub fn histogram(src: &XuImage) -> XuHistogram {
    let w = src.width as usize;
    // 每个行块返回局部直方图，最后 reduce 相加，避免锁竞争。
    let partial = src.pixels.par_chunks(w).map(|row| {
        let mut h = XuHistogram::default();
        for &p in row {
            h.red[r(p) as usize] += 1;
            h.green[g(p) as usize] += 1;
            h.blue[b(p) as usize] += 1;
            h.luma[clamp_i32(luma_of(p) as i32, 0, 255) as usize] += 1;
        }
        h
    }).reduce(XuHistogram::default, |mut a, b| {
        for i in 0..256 {
            a.red[i] += b.red[i];
            a.green[i] += b.green[i];
            a.blue[i] += b.blue[i];
            a.luma[i] += b.luma[i];
        }
        a
    });
    let mut result = partial;                       // 合并结果
    for i in 0..256 {
        result.max_count = result.max_count.max(result.red[i]).max(result.green[i])
            .max(result.blue[i]).max(result.luma[i]).max(1); // 归一化上限（含亮度）
    }
    result
}

/// 平均颜色（采样加速）。
pub fn average_color(src: &XuImage) -> u32 {
    let step_x = (src.width / 200).max(1);          // 步长
    let step_y = (src.height / 200).max(1);
    let mut rr = 0u64;
    let mut gg = 0u64;
    let mut bb = 0u64;
    let mut n = 0u64;
    let mut y = 0u32;
    while y < src.height {
        let mut x = 0u32;
        while x < src.width {
            let p = src.pixels[(y * src.width + x) as usize];
            rr += r(p) as u64;
            gg += g(p) as u64;
            bb += b(p) as u64;
            n += 1;
            x += step_x;
        }
        y += step_y;
    }
    if n > 0 {
        argb(255, (rr / n) as u8, (gg / n) as u8, (bb / n) as u8)
    } else {
        0
    }
}

/// 色彩空间转换：sRGB → 目标空间（矩阵 + 目标 gamma）。
pub fn convert_color_space(src: &XuImage, target_space: &str) -> XuImage {
    let space = target_space.trim();                // 目标
    if space.is_empty() || space.eq_ignore_ascii_case("sRGB") {
        return src.clone();                         // 无需
    }
    // 目标 RGB→XYZ 矩阵与 gamma，数值来自原作。
    let (target, gamma) = if space.eq_ignore_ascii_case("AdobeRGB") {
        ([0.5767309, 0.1855540, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085], 2.19921875)
    } else if space.eq_ignore_ascii_case("ProPhoto") || space.eq_ignore_ascii_case("ProPhoto RGB") {
        ([0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.8252100], 1.8)
    } else if space.eq_ignore_ascii_case("DisplayP3") || space.eq_ignore_ascii_case("P3") {
        ([0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444], 2.2)
    } else if space.eq_ignore_ascii_case("Rec2020") || space.eq_ignore_ascii_case("BT.2020") {
        ([0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851], 2.2)
    } else {
        return src.clone();                         // 未知空间不转
    };
    let srgb = [0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750,
                0.0193339, 0.1191920, 0.9503041]; // sRGB→XYZ
    let inv = invert3x3(&target);                    // 目标逆矩阵
    let mut combo = [0f64; 9];                       // 组合矩阵
    for i in 0..3 {
        for j in 0..3 {
            let mut sum = 0.0;
            for k in 0..3 {
                sum += inv[i * 3 + k] * srgb[k * 3 + j]; // 矩阵乘
            }
            combo[i * 3 + j] = sum;
        }
    }
    let mut dst = src.clone();
    let w = src.width as usize;
    dst.pixels.par_chunks_mut(w).for_each(|row| {
        for p in row.iter_mut() {
            let rr = srgb_to_linear(r(*p) as f64 / 255.0); // 线性化
            let gg = srgb_to_linear(g(*p) as f64 / 255.0);
            let bb = srgb_to_linear(b(*p) as f64 / 255.0);
            let tr = combo[0] * rr + combo[1] * gg + combo[2] * bb; // 目标红
            let tg = combo[3] * rr + combo[4] * gg + combo[5] * bb; // 目标绿
            let tb = combo[6] * rr + combo[7] * gg + combo[8] * bb; // 目标蓝
            *p = argb(a(*p),
                unit_to_byte(clamp(tr, 0.0, 1.0).powf(1.0 / gamma)),
                unit_to_byte(clamp(tg, 0.0, 1.0).powf(1.0 / gamma)),
                unit_to_byte(clamp(tb, 0.0, 1.0).powf(1.0 / gamma)));
        }
    });
    dst
}

/// 内部：3×3 求逆。
fn invert3x3(m: &[f64; 9]) -> [f64; 9] {
    let det = m[0] * (m[4] * m[8] - m[5] * m[7])
        - m[1] * (m[3] * m[8] - m[5] * m[6])
        + m[2] * (m[3] * m[7] - m[4] * m[6]);       // 行列式
    if det.abs() < 1e-12 {
        return [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]; // 奇异矩阵返回单位
    }
    let id = 1.0 / det;                              // 逆行列式
    [
        (m[4] * m[8] - m[5] * m[7]) * id,
        (m[2] * m[7] - m[1] * m[8]) * id,
        (m[1] * m[5] - m[2] * m[4]) * id,
        (m[5] * m[6] - m[3] * m[8]) * id,
        (m[0] * m[8] - m[2] * m[6]) * id,
        (m[2] * m[3] - m[0] * m[5]) * id,
        (m[3] * m[7] - m[4] * m[6]) * id,
        (m[1] * m[6] - m[0] * m[7]) * id,
        (m[0] * m[4] - m[1] * m[3]) * id,
    ]
}
