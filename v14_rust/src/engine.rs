// =============================================================================
// engine.rs —— 渲染引擎：参数表 → 最终图像
// 作者：徐某
// 说明：预览与导出共用同一条流水线，保证“所见即所得”。顺序绝对不能乱：
//       几何 → 白平衡 → 曝光 → 胶片/空间 → 明暗/曲线 → 颜色 → 细节 → 特效
//       → 视觉工具 → 颗粒 → 水印 → 色彩空间 → 缩放。
// =============================================================================
use crate::film;
use crate::image_ops::{self, XuHistogram};
use crate::math::{a, argb, b, clamp, clamp_i32, g, r};
use crate::params::{self, XuParams};
use crate::text::{self, TextRenderer};
use crate::xu_image::XuImage;
use std::collections::VecDeque;
use std::io::Write;

/// 简单矩形：人脸区域、裁剪都用它；w/h 为 0 表示空。
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct RectI {
    pub x: i32,
    pub y: i32,
    pub w: i32,
    pub h: i32,
}

impl RectI {
    /// 是否为空区域。
    pub fn is_empty(&self) -> bool {
        self.w <= 0 || self.h <= 0
    }
}

/// 渲染结果：图像 + 耗时 + 源尺寸 + 人脸区域。
pub struct RenderResult {
    pub image: XuImage,
    pub elapsed_ms: f64,
    pub face: RectI,
}

/// 几何变换：90° 旋转、翻转、任意角校正（自动裁透明角）、裁剪。
pub fn apply_geometry(source: &XuImage, p: &XuParams) -> XuImage {
    let mut image = source.clone();                 // 当前图像（克隆，绝不改原图）
    if p.quarter_turns % 4 != 0 {
        image = image.rotate_quarter(p.quarter_turns); // 90 度旋转
    }
    if p.flip_h || p.flip_v {
        image = image.flip(p.flip_h, p.flip_v);      // 翻转
    }
    if p.straighten.abs() > 1e-6 {
        image = image.rotate_free(p.straighten);     // 自由旋转并裁边
    }
    if p.crop_enabled {
        let x = clamp(p.crop_x, 0.0, 0.999);        // 左边界
        let y = clamp(p.crop_y, 0.0, 0.999);        // 上边界
        let w = clamp(p.crop_w, 0.001, 1.0 - x);    // 宽度
        let h = clamp(p.crop_h, 0.001, 1.0 - y);    // 高度
        let sx = clamp_i32((x * image.width as f64).round() as i32, 0, image.width as i32 - 1) as u32;
        let sy = clamp_i32((y * image.height as f64).round() as i32, 0, image.height as i32 - 1) as u32;
        let sw = clamp_i32((w * image.width as f64).round() as i32, 1, image.width as i32 - sx as i32) as u32;
        let sh = clamp_i32((h * image.height as f64).round() as i32, 1, image.height as i32 - sy as i32) as u32;
        image = image.crop(sx, sy, sw, sh);         // 裁剪
    }
    image                                           // 返回
}

/// 明暗/胶片/颜色/细节（Layer 2）。
pub fn apply_adjustments(source: &XuImage, p: &XuParams) -> XuImage {
    let mut image = source.clone();                 // 当前图
    if p.wb_enabled {
        image = image_ops::apply_white_balance(&image, p.temperature, p.tint,
            p.wb_shift_r, p.wb_shift_g, p.wb_shift_b); // 白平衡
    }
    if p.exposure.abs() > 1e-6 {
        image = image_ops::apply_exposure(&image, p.exposure); // 曝光
    }
    image = film::apply_film(&image, p);            // 胶片
    if p.scene_latitude_enabled {
        image = image_ops::scene_latitude(&image, p.scene_high_room, p.scene_shadow_room, p.scene_rolloff); // 宽容度
    }
    if p.lens_blur > 0.0 {
        image = image_ops::gaussian_blur(&image, (p.lens_blur * 0.15).max(0.4)); // 镜头柔化
    }
    if p.contrast_mask_enabled {
        image = image_ops::contrast_mask(&image, p.contrast_mask_highlights, p.contrast_mask_shadows); // 对比遮罩
    }
    if p.halation_enabled {
        image = image_ops::halation(&image, p.halation_amount, p.halation_scale, p.halation_protect); // 光晕
    }
    if p.glare_enabled {
        image = image_ops::glare(&image, p.glare_amount, p.glare_threshold); // 眩光
    }
    if p.diffusion_enabled {
        image = image_ops::diffusion(&image, p.diffusion_type, p.diffusion_strength); // 柔光镜
    }
    image = image_ops::apply_brightness_contrast(&image, p.brightness, p.contrast); // 亮度对比
    image = image_ops::apply_highlights_shadows(&image, p.highlights, p.shadows);   // 高光阴影
    // 黑场/白场/伽马/曲线：合成三条 LUT，一次遍历完成。
    if p.black_point.abs() > 1e-6 || (p.white_point - 1.0).abs() > 1e-6
        || (p.gamma - 1.0).abs() > 1e-6 || p.whites.abs() > 1e-6 || p.blacks.abs() > 1e-6
        || p.curve.enabled
    {
        let mut base_lut = [0u8; 256];              // 基础映射
        for (i, slot) in base_lut.iter_mut().enumerate() {
            let mut v = i as f64 / 255.0;           // 归一
            v = (v - p.black_point) / (p.white_point - p.black_point).max(1e-4); // 黑白场
            v = clamp(v, 0.0, 1.0);                 // 钳制
            v += (p.whites / 100.0) * 0.35 * v * v * v; // 白色色阶
            v += (p.blacks / 100.0) * 0.35 * (1.0 - v) * (1.0 - v) * (1.0 - v); // 黑色色阶
            v = clamp(v, 0.0, 1.0);                 // 再钳制
            if (p.gamma - 1.0).abs() > 1e-6 {
                v = v.powf(1.0 / p.gamma.max(0.05)); // 伽马
            }
            *slot = clamp_i32((v * 255.0 + 0.5) as i32, 0, 255) as u8; // 写表
        }
        let (red_lut, green_lut, blue_lut);
        if p.curve.enabled {
            let master = params::build_curve_lut(&p.curve.rgb); // 主曲线
            let red = params::build_curve_lut(&p.curve.red);    // 红曲线
            let green = params::build_curve_lut(&p.curve.green);// 绿曲线
            let blue = params::build_curve_lut(&p.curve.blue);  // 蓝曲线
            let mut rl = [0u8; 256];
            let mut gl = [0u8; 256];
            let mut bl = [0u8; 256];
            for i in 0..256 {
                // 必须先读临时表再写结果，原地覆盖会让曲线被反复套用。
                let mid = master[base_lut[i] as usize] as usize;
                rl[i] = red[mid];
                gl[i] = green[mid];
                bl[i] = blue[mid];
            }
            red_lut = rl; green_lut = gl; blue_lut = bl;
        } else {
            red_lut = base_lut; green_lut = base_lut; blue_lut = base_lut;
        }
        image = image_ops::apply_channel_luts(&image, &red_lut, &green_lut, &blue_lut); // 应用
    }
    image = image_ops::apply_color_adjust(&image, p.saturation, p.vibrance, p.hue_shift); // 饱和/色相
    // 八色区 HSL：只有真正调整过才跑，省时间。
    let any_hsl = p.hsl.iter().any(|h| h.hue.abs() > 1e-6 || h.saturation.abs() > 1e-6 || h.luminance.abs() > 1e-6);
    if any_hsl {
        let mut hue = [0f64; 8];
        let mut sat = [0f64; 8];
        let mut lum = [0f64; 8];
        for i in 0..8 {
            hue[i] = p.hsl[i].hue;
            sat[i] = p.hsl[i].saturation;
            lum[i] = p.hsl[i].luminance;
        }
        image = image_ops::apply_hsl_bands(&image, &hue, &sat, &lum); // HSL
    }
    let balance_sum = p.color_balance_shadow.iter().map(|v| v.abs()).sum::<f64>()
        + p.color_balance_mid.iter().map(|v| v.abs()).sum::<f64>()
        + p.color_balance_high.iter().map(|v| v.abs()).sum::<f64>();
    if balance_sum > 1e-6 {
        image = image_ops::apply_color_balance(&image, &p.color_balance_shadow,
            &p.color_balance_mid, &p.color_balance_high); // 颜色平衡
    }
    if p.split_tone_enabled {
        image = image_ops::apply_split_tone(&image, p.split_shadow_hue, p.split_shadow_sat,
            p.split_highlight_hue, p.split_highlight_sat, p.split_balance); // 分离色调
    }
    // 细节层。
    if p.dehaze.abs() > 1e-6 {
        image = image_ops::dehaze(&image, p.dehaze); // 去雾
    }
    if p.clarity.abs() > 1e-6 {
        let radius = (image.width.min(image.height) / 60).clamp(3, 1000) as i32;
        image = image_ops::clarity(&image, p.clarity, radius); // 清晰度
    }
    if p.texture.abs() > 1e-6 {
        image = image_ops::unsharp_mask(&image, 1.2, p.texture / 100.0, 0.0); // 纹理
    }
    if p.sharpen_amount > 0.0 {
        image = image_ops::unsharp_mask(&image, p.sharpen_radius, p.sharpen_amount / 100.0 * 1.5, p.sharpen_threshold); // 锐化
    }
    if p.denoise_luma > 0.0 || p.denoise_chroma > 0.0 {
        image = image_ops::denoise(&image, p.denoise_luma, p.denoise_chroma); // 降噪
    }
    if p.vignette_enabled {
        image = image_ops::vignette(&image, p.vignette_amount, p.vignette_midpoint, p.vignette_feather); // 暗角
    }
    image                                           // 返回
}

/// 内置特效分发：0..13 一一对应。
pub fn apply_effects(source: &XuImage, p: &XuParams) -> XuImage {
    if p.effect_type == params::effect::NONE {
        return source.clone();                      // 无特效
    }
    let amount = clamp(p.effect_amount, 0.0, 100.0) / 100.0; // 强度
    match p.effect_type {
        params::effect::BLUR => image_ops::gaussian_blur(source, (p.effect_radius * amount * 3.0).max(0.5)),
        params::effect::MOTION_BLUR => image_ops::motion_blur(source, p.effect_angle,
            (p.effect_radius * amount * 4.0).max(2.0) as i32),
        params::effect::RADIAL_BLUR => image_ops::radial_blur(source, p.effect_amount as i32),
        params::effect::PIXELATE => image_ops::pixelate(source, p.pixel_size.max(2.0) as i32),
        params::effect::POSTERIZE => image_ops::posterize(source, p.posterize_levels),
        params::effect::PSEUDO_COLOR => image_ops::pseudo_color(source),
        params::effect::SOBEL => {
            if p.sobel_overlay {
                image_ops::sobel_overlay(source, p.threshold_value, 0.85)
            } else {
                image_ops::sobel(source)
            }
        }
        params::effect::THRESHOLD => {
            if p.threshold_adaptive {
                image_ops::threshold_adaptive(source).0
            } else {
                image_ops::threshold_fixed(source, p.threshold_value)
            }
        }
        params::effect::EMBOSS => image_ops::emboss(source),
        params::effect::SOFT_GLOW => image_ops::soft_glow(source, p.soft_glow_threshold,
            p.effect_amount, p.effect_radius.max(2.0)),
        params::effect::DUOTONE => image_ops::duotone(source, p.duotone_shadow, p.duotone_highlight),
        params::effect::SKETCH => image_ops::sketch(source),
        params::effect::INVERT => image_ops::invert(source),
        _ => source.clone(),                        // 未知类型原样返回
    }
}

/// 视觉工具：灰度、均值、伽马、函数变换、人脸增强。
pub fn apply_cv_tools(source: &XuImage, p: &XuParams) -> (XuImage, RectI) {
    let mut face_rect = RectI::default();           // 人脸区域
    let mut image = source.clone();
    if !p.cv_enabled {
        return (image, face_rect);                  // 未启用
    }
    if p.cv_use_gray {
        image = image_ops::to_grayscale(&image, p.gray_weight_r, p.gray_weight_g, p.gray_weight_b); // 灰度
    }
    if p.mean_radius > 0 {
        image = image_ops::mean_filter(&image, p.mean_radius); // 均值
    }
    if (p.cv_gamma - 1.0).abs() > 1e-6 {
        image = image_ops::apply_gamma(&image, p.cv_gamma); // 伽马
    }
    match p.cv_tone_function {
        params::tone_fn::LOG => image = image_ops::tone_log(&image, (p.cv_tone_param as f64 / 100.0).max(0.01)),
        params::tone_fn::NEGATIVE => image = image_ops::invert(&image),
        params::tone_fn::CONTRAST_STRETCH => image = image_ops::contrast_stretch(&image, p.cv_tone_param),
        params::tone_fn::POSTERIZE => image = image_ops::posterize(&image, (p.cv_tone_param / 10).max(2)),
        params::tone_fn::PSEUDO_COLOR => image = image_ops::pseudo_color(&image),
        _ => {}
    }
    if p.face_detect_enabled || p.face_enhance {
        let face = detect_largest_face(&image);     // 检测
        face_rect = face;
        if p.face_enhance && face.w > 4 && face.h > 4 {
            // 人脸区域轻柔降噪、柔光，再 85% 混回。
            let region = image.crop(face.x.max(0) as u32, face.y.max(0) as u32,
                face.w as u32, face.h as u32);
            let region = image_ops::denoise(&region, 28.0, 18.0);
            let region = image_ops::soft_glow(&region, 45.0, 18.0, (face.w as f64 / 30.0).max(2.0));
            double_blend(&mut image, &region, face.x, face.y, 0.85);
        }
    }
    (image, face_rect)                            // 返回
}

/// 内部：把处理过的人脸区域按比例混回原图。
fn double_blend(dst: &mut XuImage, patch: &XuImage, ox: i32, oy: i32, opacity: f64) {
    for y in 0..patch.height {
        let ty = oy + y as i32;                     // 目标行
        if ty < 0 || ty >= dst.height as i32 {
            continue;                               // 越界跳过
        }
        for x in 0..patch.width {
            let tx = ox + x as i32;                 // 目标列
            if tx < 0 || tx >= dst.width as i32 {
                continue;
            }
            let pp = patch.pixels[(y * patch.width + x) as usize]; // 合成像素
            let idx = (ty as u32 * dst.width + tx as u32) as usize;
            let dp = dst.pixels[idx];               // 目标像素
            let rr = (r(pp) as f64 * opacity + r(dp) as f64 * (1.0 - opacity)) as u8;
            let gg = (g(pp) as f64 * opacity + g(dp) as f64 * (1.0 - opacity)) as u8;
            let bb = (b(pp) as f64 * opacity + b(dp) as f64 * (1.0 - opacity)) as u8;
            dst.pixels[idx] = argb(a(dp), rr, gg, bb); // 写回
        }
    }
}

/// 纯手写人脸定位：缩小图 → 肤色掩膜 → 连通域 → 按面积与长宽比打分。
/// 不追求识别率，只求在常见人像上稳定给出一个可信区域。
pub fn detect_largest_face(image: &XuImage) -> RectI {
    let sw = image.width.min(160);                  // 缩略宽
    let sh = image.height.min(160);                 // 缩略高
    let small = image.resample(sw, sh);             // 缩小
    let mut mask = vec![false; (sw * sh) as usize]; // 肤色掩膜
    for y in 0..sh {
        for x in 0..sw {
            let p = small.pixels[(y * sw + x) as usize];
            let rr = r(p) as f64;
            let gg = g(p) as f64;
            let bb = b(p) as f64;
            // 经典 YCbCr 肤色范围，光照鲁棒性尚可。
            let cb = 128.0 - 0.168736 * rr - 0.331264 * gg + 0.5 * bb;
            let cr = 128.0 + 0.5 * rr - 0.418688 * gg - 0.081312 * bb;
            mask[(y * sw + x) as usize] = cb >= 77.0 && cb <= 127.0 && cr >= 133.0 && cr <= 173.0 && rr > 60.0 && gg > 30.0;
        }
    }
    let mut visited = vec![false; (sw * sh) as usize]; // 访问标记
    let mut best_area = 0i32;                       // 最佳面积
    let (mut bx, mut by, mut bw, mut bh) = (0i32, 0i32, 0i32, 0i32); // 最佳框
    let mut queue: VecDeque<usize> = VecDeque::new(); // BFS 队列
    for i in 0..mask.len() {
        if !mask[i] || visited[i] {
            continue;                               // 跳过
        }
        queue.clear();
        queue.push_back(i);
        visited[i] = true;                          // 起点
        let mut min_x = sw;
        let mut min_y = sh;
        let mut max_x = 0u32;
        let mut max_y = 0u32;
        let mut area = 0i32;
        while let Some(cur) = queue.pop_front() {
            let cx = (cur as u32) % sw;             // 当前 x
            let cy = (cur as u32) / sw;             // 当前 y
            area += 1;
            min_x = min_x.min(cx);
            max_x = max_x.max(cx);
            min_y = min_y.min(cy);
            max_y = max_y.max(cy);
            for dy in -1i32..=1 {
                for dx in -1i32..=1 {
                    let nx = cx as i32 + dx;        // 邻域 x
                    let ny = cy as i32 + dy;        // 邻域 y
                    if nx < 0 || ny < 0 || nx >= sw as i32 || ny >= sh as i32 {
                        continue;
                    }
                    let ni = (ny * sw as i32 + nx) as usize;
                    if mask[ni] && !visited[ni] {
                        visited[ni] = true;
                        queue.push_back(ni);        // 入队
                    }
                }
            }
        }
        let ww = (max_x - min_x + 1) as i32;        // 长
        let hh = (max_y - min_y + 1) as i32;        // 宽
        let aspect = ww as f64 / hh.max(1) as f64;  // 长宽比
        // 人脸大致是 0.6~1.0 的长宽比，面积越大越可信。
        if area > best_area && area > 40 && aspect > 0.45 && aspect < 1.3 && hh >= (ww as f64 * 0.7) as i32 {
            best_area = area;
            bx = min_x as i32;
            by = min_y as i32;
            bw = ww;
            bh = hh;
        }
    }
    if best_area == 0 {
        return RectI::default();                    // 没找到
    }
    // 放大回原图坐标，并适度扩边。
    let scale_x = (image.width / sw).max(1);
    let scale_y = (image.height / sh).max(1);
    let mut fx = bx * scale_x as i32;               // 原图 x
    let mut fy = by * scale_y as i32;               // 原图 y
    let mut fw = bw * scale_x as i32;               // 原图宽
    let mut fh = bh * scale_y as i32;               // 原图高
    fx = clamp_i32(fx - fw / 10, 0, image.width as i32 - 1);
    fy = clamp_i32(fy - fh / 10, 0, image.height as i32 - 1);
    fw = clamp_i32(fw + fw / 5, 1, image.width as i32 - fx);
    fh = clamp_i32(fh + fh / 5, 1, image.height as i32 - fy);
    RectI { x: fx, y: fy, w: fw, h: fh }
}

/// 水印：文字或图片，九宫格/平铺，旋转、边距、透明度。
pub fn apply_watermark(source: &XuImage, p: &XuParams, text_renderer: &TextRenderer) -> XuImage {
    if !p.wm_enabled {
        return source.clone();                      // 未启用
    }
    let has_text = !p.wm_text.trim().is_empty();    // 有文字
    let wm_image = if !p.wm_image_path.is_empty() {
        XuImage::from_file(&p.wm_image_path).ok()   // 图片水印（坏文件就忽略）
    } else {
        None
    };
    if !has_text && wm_image.is_none() {
        return source.clone();                      // 没内容
    }
    let mut canvas = source.clone();                // 结果画布
    let w = source.width;
    let h = source.height;
    let short_edge = w.min(h).max(1);               // 短边
    let margin = (p.wm_margin / 100.0 * short_edge as f64) as i32; // 边距
    let opacity = clamp(p.wm_opacity / 100.0, 0.0, 1.0); // 不透明度
    if has_text {
        // 字号按短边百分比，颜色 alpha 再乘总不透明度。
        let px = (short_edge as f64 * p.wm_size / 100.0).max(6.0) as f32;
        let color = p.wm_color as u32;
        let alpha = clamp_i32((a(color) as f64 * opacity) as i32, 0, 255) as u8;
        let text_color = argb(alpha, r(color), g(color), b(color));
        if let Some((tw, th, rgba)) = text_renderer.render(&p.wm_text, px, text_color) {
            let text_img = text::rgba_to_image(tw, th, &rgba); // 转图像
            if p.wm_tile {
                // 平铺：先铺满一张透明画布，再整体绕中心旋转，最后叠加。
                let mut overlay = XuImage::new(w, h);
                let step_x = (tw as f64 + short_edge as f64 / 18.0).max(2.0) as i32; // 水平间距
                let step_y = (th as f64 * 3.0).max(2.0) as i32; // 垂直间距
                let span = (((w * w + h * h) as f64).sqrt() / 2.0) as i32 + th as i32; // 覆盖对角线
                let mut y = -span;
                while y <= span {
                    let mut x = -span;
                    while x <= span {
                        overlay.draw_bitmap(&text_img, w as i32 / 2 + x, h as i32 / 2 + y, 1.0); // 铺一块
                        x += step_x;
                    }
                    y += step_y;
                }
                let rotated = text::rotate_image(&overlay, p.wm_rotation); // 整体旋转
                // 居中叠加，允许旋转后尺寸略大于画布。
                let ox = (w as i32 - rotated.width as i32) / 2;
                let oy = (h as i32 - rotated.height as i32) / 2;
                canvas.draw_bitmap(&rotated, ox, oy, 1.0);
            } else {
                let rotated = text::rotate_image(&text_img, p.wm_rotation); // 单块旋转
                let (ox, oy) = text::grid_position(p.wm_position, w, h,
                    rotated.width, rotated.height, margin); // 九宫格
                canvas.draw_bitmap(&rotated, ox, oy, 1.0);  // 叠加
            }
        } else {
            crate::settings::log_line("水印字体不可用，已跳过文字水印"); // 无字体时记录
        }
    }
    if let Some(img) = wm_image {
        // 图片水印：按画布宽度百分比缩放，再按九宫格放。
        let target_w = ((w as f64 * p.wm_image_scale / 100.0) as u32).max(8);
        let target_h = ((img.height as f64 * target_w as f64 / img.width.max(1) as f64) as u32).max(1);
        let scaled = img.resample(target_w, target_h);
        let (ox, oy) = text::grid_position(p.wm_position, w, h, target_w, target_h, margin);
        canvas.draw_bitmap(&scaled, ox, oy, opacity); // 按不透明度叠加
    }
    canvas                                          // 返回
}

/// 完整流水线（预览与导出共用）。
pub fn render_pipeline(source: &XuImage, p: &XuParams, text_renderer: &TextRenderer) -> RenderResult {
    let start = std::time::Instant::now();          // 计时
    let mut face = RectI::default();                // 人脸区域
    let mut image = apply_geometry(source, p);      // 1 几何
    image = apply_adjustments(&image, p);           // 2 明暗/胶片/颜色/细节
    image = apply_effects(&image, p);               // 3 特效
    let cv = apply_cv_tools(&image, p);             // 4 视觉工具
    image = cv.0;
    face = cv.1;
    if p.grain_enabled {
        image = image_ops::film_grain(&image, p.grain_amount, p.grain_size, p.grain_roughness, p.grain_color); // 5 颗粒
    }
    image = apply_watermark(&image, p, text_renderer); // 6 水印
    if !p.color_space.is_empty() && !p.color_space.eq_ignore_ascii_case("sRGB") {
        image = image_ops::convert_color_space(&image, &p.color_space); // 7 色彩空间
    }
    if p.resize_enabled {
        let mut tw = p.resize_width;
        let mut th = p.resize_height;
        if p.resize_keep_aspect {
            if tw > 0 && th <= 0 {
                th = (image.height as f64 * tw as f64 / image.width as f64) as i32; // 按宽算高
            } else if th > 0 && tw <= 0 {
                tw = (image.width as f64 * th as f64 / image.height as f64) as i32; // 按高算宽
            } else if tw > 0 && th > 0 {
                th = (image.height as f64 * tw as f64 / image.width as f64) as i32; // 以宽为准
            }
        }
        if tw > 0 || th > 0 {
            if tw <= 0 { tw = image.width as i32; }
            if th <= 0 { th = image.height as i32; }
            image = image.resample(tw as u32, th as u32); // 缩放
        }
    }
    RenderResult {
        image,                                      // 结果图
        elapsed_ms: start.elapsed().as_secs_f64() * 1000.0, // 耗时
        face,                                       // 人脸
    }
}

/// 导出 33³ .cube LUT：只烘焙逐像素色彩变换，不烘焙空间效果。
pub fn export_cube_lut(p: &XuParams, path: &str, size: i32, text_renderer: &TextRenderer) -> Result<(), String> {
    let n = size.clamp(2, 64);                      // LUT 边长
    let mut grid = XuImage::new((n * n) as u32, n as u32); // 网格图：宽 n²，高 n
    for bb in 0..n {
        for gg in 0..n {
            for rr in 0..n {
                let vr = (255.0 * rr as f64 / (n - 1) as f64).round() as u8; // 红
                let vg = (255.0 * gg as f64 / (n - 1) as f64).round() as u8; // 绿
                let vb = (255.0 * bb as f64 / (n - 1) as f64).round() as u8; // 蓝
                let idx = (gg * (n * n) + bb * n + rr) as usize; // 网格下标
                grid.pixels[idx] = argb(255, vr, vg, vb); // 写入
            }
        }
    }
    let mut q = p.clone();                          // 只保留逐像素参数
    q.quarter_turns = 0;
    q.straighten = 0.0;
    q.flip_h = false;
    q.flip_v = false;
    q.crop_enabled = false;
    q.resize_enabled = false;
    q.grain_enabled = false;
    q.halation_enabled = false;
    q.glare_enabled = false;
    q.diffusion_enabled = false;
    q.contrast_mask_enabled = false;
    q.scene_latitude_enabled = false;
    q.vignette_enabled = false;
    q.lens_blur = 0.0;
    q.sharpen_amount = 0.0;
    q.denoise_luma = 0.0;
    q.denoise_chroma = 0.0;
    q.clarity = 0.0;
    q.texture = 0.0;
    q.dehaze = 0.0;
    q.wm_enabled = false;
    q.effect_type = params::effect::NONE;
    q.cv_enabled = false;
    q.color_space = "sRGB".into();
    let rendered = render_pipeline(&grid, &q, text_renderer).image; // 跑管线
    let mut out = String::new();                    // 文本
    out.push_str("TITLE \"XuVision Studio LUT\"\n"); // 标题
    out.push_str(&format!("LUT_3D_SIZE {}\n", n));  // 尺寸
    out.push_str("DOMAIN_MIN 0.0 0.0 0.0\n");       // 输入范围
    out.push_str("DOMAIN_MAX 1.0 1.0 1.0\n");       // 输入范围
    for bb in 0..n {
        for gg in 0..n {
            for rr in 0..n {
                let pix = rendered.pixels[(gg * (n * n) + bb * n + rr) as usize]; // 结果
                // 红变化最快，符合 .cube 规范。
                out.push_str(&format!("{:.6} {:.6} {:.6}\n",
                    r(pix) as f64 / 255.0, g(pix) as f64 / 255.0, b(pix) as f64 / 255.0));
            }
        }
    }
    let mut file = std::fs::File::create(path).map_err(|e| e.to_string())?; // 创建文件
    file.write_all(out.as_bytes()).map_err(|e| e.to_string())?; // 写文件
    Ok(())
}

/// 手写 16 位未压缩 RGB TIFF（小端），保证导出不依赖第三方库。
pub fn save_tiff16(image: &XuImage, path: &str) -> Result<(), String> {
    if let Some(parent) = std::path::Path::new(path).parent() {
        if !parent.as_os_str().is_empty() {
            let _ = std::fs::create_dir_all(parent); // 自动建目录
        }
    }
    let w = image.width as u32;
    let h = image.height as u32;
    let data_size = w * h * 3 * 2;                  // 数据字节数
    let entries = 11u16;                            // IFD 条目数
    let ifd_offset = 8u32;                          // IFD 偏移
    let extra_offset = ifd_offset + 2 + entries as u32 * 12 + 4; // 附加数据起点
    let bits_offset = extra_offset;                 // BitsPerSample 数组位置（6 字节）
    let strip_offset = bits_offset + 6;             // 像素数据起点
    let mut buffer: Vec<u8> = Vec::with_capacity((strip_offset + data_size) as usize); // 全文件缓冲
    // 局部小函数：写小端 u16/u32，避免闭包互相借用的麻烦。
    fn push_u16(buf: &mut Vec<u8>, v: u16) {
        buf.extend_from_slice(&v.to_le_bytes());     // 小端字节
    }
    fn push_u32(buf: &mut Vec<u8>, v: u32) {
        buf.extend_from_slice(&v.to_le_bytes());     // 小端字节
    }
    fn entry(buf: &mut Vec<u8>, tag: u16, typ: u16, count: u32, value: u32) {
        push_u16(buf, tag);                          // 标签
        push_u16(buf, typ);                          // 类型
        push_u32(buf, count);                        // 数量
        push_u32(buf, value);                        // 值/偏移
    }
    buffer.extend_from_slice(b"II");                // 小端标记
    push_u16(&mut buffer, 42);                      // TIFF 魔数
    push_u32(&mut buffer, ifd_offset);              // IFD 偏移
    push_u16(&mut buffer, entries);                 // 条目数
    // 逐条写 IFD（tag, type, count, value）。
    entry(&mut buffer, 256, 4, 1, w);               // 宽
    entry(&mut buffer, 257, 4, 1, h);               // 高
    entry(&mut buffer, 258, 3, 3, bits_offset);     // 每样本位数
    entry(&mut buffer, 259, 3, 1, 1);               // 不压缩
    entry(&mut buffer, 262, 3, 1, 2);               // RGB
    entry(&mut buffer, 273, 4, 1, strip_offset);    // 数据偏移
    entry(&mut buffer, 277, 3, 1, 3);               // 三样本
    entry(&mut buffer, 278, 4, 1, h);               // 每带行数
    entry(&mut buffer, 279, 4, 1, data_size);       // 数据字节数
    entry(&mut buffer, 284, 3, 1, 1);               // 平面配置
    entry(&mut buffer, 274, 3, 1, 1);               // 方向：正常
    push_u32(&mut buffer, 0);                       // 下一个 IFD
    push_u16(&mut buffer, 16);                      // BitsPerSample R
    push_u16(&mut buffer, 16);                      // BitsPerSample G
    push_u16(&mut buffer, 16);                      // BitsPerSample B
    for y in 0..h {
        for x in 0..w {
            let p = image.pixels[(y * w + x) as usize]; // 像素
            // 8 位扩展成 16 位：v*257 恰好把 0..255 映射到 0..65535。
            push_u16(&mut buffer, r(p) as u16 * 257);   // 红
            push_u16(&mut buffer, g(p) as u16 * 257);   // 绿
            push_u16(&mut buffer, b(p) as u16 * 257);   // 蓝
        }
    }
    std::fs::write(path, buffer).map_err(|e| e.to_string()) // 写文件
}

/// 按模板生成导出文件名：支持 %name% %film% %paper% %date% %time% %index%。
pub fn build_export_file_name(pattern: &str, source_path: &str, p: &XuParams, index: i32) -> String {
    let name = std::path::Path::new(source_path)
        .file_stem()
        .and_then(|s| s.to_str())
        .unwrap_or("image");                        // 原文件名
    let film_id = film::find_film(&p.film_stock).map(|f| f.id.to_string()).unwrap_or_else(|| "none".into()); // 胶片
    let paper_id = film::find_print(&p.print_stock).map(|f| f.id.to_string()).unwrap_or_else(|| "none".into()); // 相纸
    let now = chrono::Local::now();                 // 本地时间
    let mut result = if pattern.is_empty() { "%name%".to_string() } else { pattern.to_string() }; // 模板
    result = result.replace("%name%", name);        // 原名
    result = result.replace("%film%", &film_id);    // 胶片
    result = result.replace("%paper%", &paper_id);  // 相纸
    result = result.replace("%date%", &now.format("%Y%m%d").to_string()); // 日期
    result = result.replace("%time%", &now.format("%H%M%S").to_string()); // 时间
    result = result.replace("%index%", &format!("{:04}", index)); // 序号
    result                                          // 返回
}

/// 直方图快捷入口：引擎层转发，界面不用直接依赖 image_ops。
pub fn compute_histogram(image: &XuImage) -> XuHistogram {
    image_ops::histogram(image)                     // 转调
}
