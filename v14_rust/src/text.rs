// =============================================================================
// text.rs —— 水印文字栅格化与旋转合成
// 作者：徐某
// 说明：egui 只负责界面文字，水印必须“烧”进像素图，所以徐某请来 fontdue 这个
//       轻量纯 Rust 字体栅格器，从系统字体目录读取中文字体，逐字画到 RGBA 缓冲。
//       没有字体时返回 None，界面会记录一条日志，不会让整张图导出失败。
// =============================================================================
use crate::math::{a, argb, b, clamp, clamp_i32, g, r};
use crate::xu_image::XuImage;

/// 候选字体文件：优先黑体 TTF（fontdue 对 TTC 支持不稳），再退到等线、楷体。
const FONT_CANDIDATES: [&str; 5] = [
    "C:\\Windows\\Fonts\\simhei.ttf",              // 黑体，中文最稳
    "C:\\Windows\\Fonts\\Deng.ttf",                // 等线
    "C:\\Windows\\Fonts\\simkai.ttf",              // 楷体
    "C:\\Windows\\Fonts\\msyh.ttc",                // 微软雅黑（部分版本可解析）
    "C:\\Windows\\Fonts\\simsun.ttc",              // 宋体（同理）
];

/// 已加载的字型：把字体数据缓存起来，避免每帧重复读盘。
pub struct TextRenderer {
    /// fontdue 字体对象，成功加载才有值。
    font: Option<fontdue::Font>,
    /// 实际使用的字体路径，日志展示用。
    pub path: String,
}

impl TextRenderer {
    /// 构造：按候选顺序尝试加载，失败则进入“无字体”模式。
    /// 徐某会根据参数里的字体名调整优先级：黑体 / 楷体 / 其余走默认黑体。
    pub fn load(family: &str) -> Self {
        let f = family.to_lowercase();              // 统一小写比较
        let mut candidates: Vec<&str> = Vec::new();
        if f.contains("kai") || f.contains("楷") {
            candidates.push("C:\\Windows\\Fonts\\simkai.ttf"); // 楷体优先
        }
        if f.contains("hei") || f.contains("黑") || f.contains("yahei") || f.contains("雅黑") {
            candidates.push("C:\\Windows\\Fonts\\simhei.ttf"); // 黑体优先
        }
        candidates.extend(FONT_CANDIDATES.iter().copied()); // 其余兜底
        for candidate in candidates {
            // 徐某不迷信字体名，直接试文件：Windows 自带哪套就用哪套。
            if let Ok(bytes) = std::fs::read(candidate) {
                if let Ok(font) = fontdue::Font::from_bytes(bytes, fontdue::FontSettings::default()) {
                    return Self { font: Some(font), path: candidate.to_string() };
                }
            }
        }
        Self { font: None, path: String::new() }     // 全失败：无字体
    }

    /// 是否有可用字体。
    pub fn available(&self) -> bool {
        self.font.is_some()                        // 只判断 Option，不碰字体内容
    }

    /// 把多行文字渲染成 RGBA 缓冲，颜色由参数给出（alpha 已乘好）。
    /// 返回 (宽, 高, RGBA 字节)。
    pub fn render(&self, text: &str, px: f32, color: u32) -> Option<(u32, u32, Vec<u8>)> {
        let font = self.font.as_ref()?;               // 没字体直接放弃
        let px = px.max(6.0);                         // 字号下限 6，太小看不见
        let target_alpha = a(color) as f64 / 255.0;   // 目标透明度
        let (cr, cg, cb) = (r(color), g(color), b(color)); // 目标颜色
        let line_metrics = font.horizontal_line_metrics(px)?; // 行高信息
        let ascent = line_metrics.ascent;             // 基线以上高度
        let line_height = (line_metrics.ascent - line_metrics.descent + line_metrics.line_gap).max(px);
        let lines: Vec<&str> = text.split('\n').collect(); // 支持多行
        let mut line_widths: Vec<f32> = Vec::with_capacity(lines.len()); // 每行宽度
        // 先量宽：逐字取 advance_width 累加，顺便记录最大高度。
        for line in &lines {
            let mut w = 0.0f32;
            for ch in line.chars() {
                let metrics = font.metrics(ch, px);   // 字符度量
                w += metrics.advance_width;
            }
            line_widths.push(w);
        }
        let total_w = line_widths.iter().cloned().fold(0.0f32, f32::max).ceil().max(1.0) as u32 + 4; // 加一点边
        let total_h = (line_height * lines.len() as f32).ceil().max(1.0) as u32 + 4; // 行数乘行高
        let mut rgba = vec![0u8; (total_w * total_h * 4) as usize]; // RGBA 缓冲
        // 逐行逐字栅格化。
        let mut baseline = ascent + 2.0;
        for (li, line) in lines.iter().enumerate() {
            let mut pen_x = 2.0f32;
            for ch in line.chars() {
                let metrics = font.metrics(ch, px);   // 度量
                let (bm_metrics, bitmap) = font.rasterize(ch, px); // 覆盖率位图
                // 位图左上角在 pen_x + bounds.xmin，baseline - bounds.ymax。
                let ox = pen_x + bm_metrics.bounds.xmin;
                let oy = baseline - (bm_metrics.bounds.ymin + bm_metrics.bounds.height);
                for by in 0..bm_metrics.height {
                    for bx in 0..bm_metrics.width {
                        let cov = bitmap[by * bm_metrics.width + bx] as f64 / 255.0; // 覆盖率
                        if cov <= 0.0 {
                            continue;
                        }
                        let px_x = ox as i32 + bx as i32;
                        let px_y = oy as i32 + by as i32;
                        if px_x < 0 || px_y < 0 || px_x >= total_w as i32 || px_y >= total_h as i32 {
                            continue;             // 越界跳过
                        }
                        let idx = ((px_y as u32 * total_w + px_x as u32) * 4) as usize;
                        let src_a = target_alpha * cov; // 源 alpha
                        // 简单的 over 混合：已有像素与当前字形叠加。
                        let dst_a = rgba[idx + 3] as f64 / 255.0;
                        let out_a = src_a + dst_a * (1.0 - src_a);
                        if out_a > 1e-6 {
                            rgba[idx] = ((cr as f64 * src_a + rgba[idx] as f64 * dst_a * (1.0 - src_a)) / out_a) as u8;
                            rgba[idx + 1] = ((cg as f64 * src_a + rgba[idx + 1] as f64 * dst_a * (1.0 - src_a)) / out_a) as u8;
                            rgba[idx + 2] = ((cb as f64 * src_a + rgba[idx + 2] as f64 * dst_a * (1.0 - src_a)) / out_a) as u8;
                            rgba[idx + 3] = (out_a * 255.0) as u8;
                        }
                    }
                }
                pen_x += metrics.advance_width;       // 前进
            }
            baseline += line_height;                  // 下一行
            let _ = li;                               // 行号只用于调试，显式消费
        }
        Some((total_w, total_h, rgba))            // 返回缓冲
    }
}

/// 把 RGBA 缓冲转成 XuImage（方便旋转与合成）。
pub fn rgba_to_image(w: u32, h: u32, rgba: &[u8]) -> XuImage {
    let mut img = XuImage::new(w, h);               // 目标容器
    for i in 0..(w * h) as usize {
        let o = i * 4;
        if o + 3 < rgba.len() {
            img.pixels[i] = argb(rgba[o + 3], rgba[o], rgba[o + 1], rgba[o + 2]); // 拼 ARGB
        }
    }
    img
}

/// 旋转 RGBA 图层：绕自身中心旋转，画布扩到能容下，透明填充。
/// 徐某用它处理“文字水印旋转”和“平铺整体旋转”。
pub fn rotate_image(img: &XuImage, degrees: f64) -> XuImage {
    if degrees.abs() < 1e-6 {
        return img.clone();                         // 0 度直接复制
    }
    let rad = degrees * crate::math::DEG2RAD;       // 转弧度
    let (sin, cos) = rad.sin_cos();                 // 三角函数
    let cw = (img.width as f64 * cos).abs() + (img.height as f64 * sin).abs(); // 包围盒宽
    let ch = (img.width as f64 * sin).abs() + (img.height as f64 * cos).abs(); // 包围盒高
    let nw = cw.ceil().max(1.0) as u32;             // 新宽
    let nh = ch.ceil().max(1.0) as u32;             // 新高
    let mut out = XuImage::new(nw, nh);             // 新画布
    let cx = (img.width as f64 - 1.0) / 2.0;        // 原中心
    let cy = (img.height as f64 - 1.0) / 2.0;
    let ncx = (nw as f64 - 1.0) / 2.0;              // 新中心
    let ncy = (nh as f64 - 1.0) / 2.0;
    for y in 0..nh {
        for x in 0..nw {
            let dx = x as f64 - ncx;                // 相对新中心
            let dy = y as f64 - ncy;
            let sx = dx * cos + dy * sin + cx;      // 逆变换
            let sy = -dx * sin + dy * cos + cy;
            if sx >= 0.0 && sy >= 0.0 && sx <= img.width as f64 - 1.0 && sy <= img.height as f64 - 1.0 {
                out.pixels[(y * nw + x) as usize] = img.sample_bilinear(sx, sy); // 采样
            }
        }
    }
    out
}

/// 按九宫格计算放置坐标：position 0 左上、1 上中、2 右上 … 8 右下。
pub fn grid_position(pos: i32, canvas_w: u32, canvas_h: u32, item_w: u32, item_h: u32, margin: i32) -> (i32, i32) {
    let pos = clamp_i32(pos, 0, 8);                 // 限制范围
    let col = pos % 3;                              // 列 0 左 1 中 2 右
    let row = pos / 3;                              // 行 0 上 1 中 2 下
    let x = match col {
        0 => margin,                                // 左
        1 => (canvas_w as i32 - item_w as i32) / 2, // 中
        _ => canvas_w as i32 - item_w as i32 - margin, // 右
    };
    let y = match row {
        0 => margin,                                // 上
        1 => (canvas_h as i32 - item_h as i32) / 2, // 中
        _ => canvas_h as i32 - item_h as i32 - margin, // 下
    };
    (x, y)                                         // 返回左上角
}
