// =============================================================================
// xu_image.rs —— 位图容器与几何/文件操作
// 作者：徐某
// 为什么自建容器：把图像统一成 Vec<u32>（0xAARRGGBB），所有算法都在数组上跑，
// 比逐像素访问图像库对象快得多，也便于 rayon 按块并行。读写时才转成 RGBA。
// =============================================================================
use crate::math::{a, argb, b, clamp, clamp_i32, g, r};
use crate::raw;
use std::fs::File;
use std::io::BufWriter;
use std::path::Path;

/// 徐某的图像容器：宽、高、0xAARRGGBB 像素数组。
#[derive(Clone)]
pub struct XuImage {
    /// 宽度（像素），至少 1。
    pub width: u32,
    /// 高度（像素），至少 1。
    pub height: u32,
    /// 像素数组，长度 = width*height，行优先，格式 0xAARRGGBB。
    pub pixels: Vec<u32>,
}

impl XuImage {
    /// 构造空图（全透明黑）：尺寸非法时至少 1×1，避免后续除零。
    pub fn new(width: u32, height: u32) -> Self {
        let w = width.max(1);                       // 宽至少 1
        let h = height.max(1);                      // 高至少 1
        Self { width: w, height: h, pixels: vec![0; (w * h) as usize] } // 分配像素
    }

    /// 从 RGBA8 字节构造：文件解码后用这个入口。
    pub fn from_rgba8(width: u32, height: u32, rgba: &[u8]) -> Self {
        let w = width.max(1);                       // 防零宽
        let h = height.max(1);                      // 防零高
        let mut img = Self::new(w, h);              // 先分配
        let count = (w * h) as usize;               // 像素总数
        for i in 0..count {
            // 每个像素 4 字节，拼成 u32；越界时补透明黑，防止坏文件把程序带崩。
            let o = i * 4;
            if o + 3 < rgba.len() {
                img.pixels[i] = argb(rgba[o + 3], rgba[o], rgba[o + 1], rgba[o + 2]);
            }
        }
        img                                         // 返回容器
    }

    /// 导出成 RGBA8 字节：上传纹理、保存文件都靠它。
    pub fn to_rgba8(&self) -> Vec<u8> {
        let mut out = Vec::with_capacity(self.pixels.len() * 4); // 预分配
        for &p in &self.pixels {
            out.push(r(p));                         // 红
            out.push(g(p));                         // 绿
            out.push(b(p));                         // 蓝
            out.push(a(p));                         // alpha
        }
        out                                         // 返回
    }

    /// 从文件读取：先常规解码，失败再扫描 RAW 内嵌最大 JPEG。
    /// 徐某把兜底逻辑放在这里，界面层只需要一句 from_file。
    pub fn from_file(path: &str) -> Result<Self, String> {
        match image::open(path) {
            Ok(dynimg) => {
                // 常规解码成功：统一转 RGBA8，保留透明通道。
                let rgba = dynimg.to_rgba8();
                Ok(Self::from_rgba8(rgba.width(), rgba.height(), rgba.as_raw()))
            }
            Err(err) => {
                // 常规解码失败：尝试 RAW 内嵌预览；找不到就把原始错误抛给界面。
                if let Some(img) = raw::try_extract_embedded_preview(path) {
                    Ok(img)
                } else {
                    Err(format!("无法解码：{}（RAW 兜底也未找到内嵌 JPEG）", err))
                }
            }
        }
    }

    /// 从内存字节读取：剪贴板、RAW 预览复用。
    pub fn from_bytes(bytes: &[u8]) -> Result<Self, String> {
        let dynimg = image::load_from_memory(bytes).map_err(|e| e.to_string())?; // 解码
        let rgba = dynimg.to_rgba8();               // 统一像素格式
        Ok(Self::from_rgba8(rgba.width(), rgba.height(), rgba.as_raw())) // 转容器
    }

    /// 取像素：越界钳制到边缘，算法里省去大量边界判断。
    #[inline]
    pub fn get(&self, x: i32, y: i32) -> u32 {
        let xx = clamp_i32(x, 0, self.width as i32 - 1) as u32; // 钳制 x
        let yy = clamp_i32(y, 0, self.height as i32 - 1) as u32; // 钳制 y
        self.pixels[(yy * self.width + xx) as usize] // 行优先下标
    }

    /// 写像素：越界直接忽略，避免崩溃。
    #[inline]
    pub fn set(&mut self, x: i32, y: i32, value: u32) {
        if x < 0 || y < 0 || x >= self.width as i32 || y >= self.height as i32 {
            return;                                 // 越界不写
        }
        let idx = (y as u32 * self.width + x as u32) as usize; // 行优先下标
        self.pixels[idx] = value;                   // 写入
    }

    /// 双线性采样：坐标可为小数，越界钳制；旋转、缩放、动感模糊共用。
    pub fn sample_bilinear(&self, x: f64, y: f64) -> u32 {
        let cx = clamp(x, 0.0, self.width as f64 - 1.0);   // 钳制 x
        let cy = clamp(y, 0.0, self.height as f64 - 1.0);  // 钳制 y
        let x0 = cx.floor() as i32;                 // 左上整数坐标
        let y0 = cy.floor() as i32;                 // 左上整数坐标
        let x1 = (x0 + 1).min(self.width as i32 - 1); // 右下
        let y1 = (y0 + 1).min(self.height as i32 - 1); // 右下
        let fx = cx - x0 as f64;                    // 横向权重
        let fy = cy - y0 as f64;                    // 纵向权重
        let p00 = self.pixels[(y0 as u32 * self.width + x0 as u32) as usize]; // 左上
        let p10 = self.pixels[(y0 as u32 * self.width + x1 as u32) as usize]; // 右上
        let p01 = self.pixels[(y1 as u32 * self.width + x0 as u32) as usize]; // 左下
        let p11 = self.pixels[(y1 as u32 * self.width + x1 as u32) as usize]; // 右下
        // 一个小闭包负责“任意通道”的双线性插值，避免四个通道写四遍。
        let ch = |shift: u32| -> u8 {
            let v = (1.0 - fx) * (1.0 - fy) * (((p00 >> shift) & 0xFF) as f64)
                + fx * (1.0 - fy) * (((p10 >> shift) & 0xFF) as f64)
                + (1.0 - fx) * fy * (((p01 >> shift) & 0xFF) as f64)
                + fx * fy * (((p11 >> shift) & 0xFF) as f64);
            clamp_i32((v + 0.5) as i32, 0, 255) as u8 // 四舍五入
        };
        argb(ch(24), ch(16), ch(8), ch(0))          // 拼回 ARGB
    }

    /// 平滑缩放（双线性），目标尺寸任意。
    pub fn resample(&self, width: u32, height: u32) -> Self {
        let w = width.max(1);                       // 目标宽至少 1
        let h = height.max(1);                      // 目标高至少 1
        let mut dst = Self::new(w, h);              // 目标容器
        let sx = self.width as f64 / w as f64;      // 横向比例
        let sy = self.height as f64 / h as f64;     // 纵向比例
        for y in 0..h {
            let src_y = (y as f64 + 0.5) * sy - 0.5; // 对齐像素中心
            let row = (y * w) as usize;             // 目标行起点
            for x in 0..w {
                let src_x = (x as f64 + 0.5) * sx - 0.5; // 对齐像素中心
                dst.pixels[row + x as usize] = self.sample_bilinear(src_x, src_y); // 采样
            }
        }
        dst                                         // 返回
    }

    /// 按长边限制缩放，用于预览加速：原图太大时先缩到 previewEdge。
    pub fn fit_preview(&self, max_edge: u32) -> Self {
        let long_edge = self.width.max(self.height); // 原长边
        if long_edge <= max_edge {
            return self.clone();                    // 已经够小就复制
        }
        let scale = max_edge as f64 / long_edge as f64; // 比例
        self.resample(
            (self.width as f64 * scale).round() as u32,
            (self.height as f64 * scale).round() as u32,
        )                                           // 缩放
    }

    /// 90 度旋转，turns 取 0..3。
    pub fn rotate_quarter(&self, turns: i32) -> Self {
        let t = ((turns % 4) + 4) % 4;              // 归一到 0..3
        if t == 0 {
            return self.clone();                    // 不转
        }
        if t == 2 {
            // 180 度：尺寸不变，对角翻转。
            let mut out = Self::new(self.width, self.height);
            for y in 0..self.height {
                for x in 0..self.width {
                    let src = self.pixels[(y * self.width + x) as usize];
                    let nx = self.width - 1 - x;
                    let ny = self.height - 1 - y;
                    out.pixels[(ny * self.width + nx) as usize] = src;
                }
            }
            return out;
        }
        // 90 或 270 度：宽高互换，注意新坐标算法。
        let mut out = Self::new(self.height, self.width);
        for y in 0..self.height {
            for x in 0..self.width {
                let src = self.pixels[(y * self.width + x) as usize];
                let nx = if t == 1 { self.height - 1 - y } else { y };
                let ny = if t == 1 { x } else { self.width - 1 - x };
                out.pixels[(ny * out.width + nx) as usize] = src;
            }
        }
        out
    }

    /// 水平/垂直翻转：两者可以同时成立，等于旋转 180 度的镜像组合。
    pub fn flip(&self, horizontal: bool, vertical: bool) -> Self {
        let mut out = Self::new(self.width, self.height);
        for y in 0..self.height {
            for x in 0..self.width {
                let src = self.pixels[(y * self.width + x) as usize];
                let nx = if horizontal { self.width - 1 - x } else { x };
                let ny = if vertical { self.height - 1 - y } else { y };
                out.pixels[(ny * self.width + nx) as usize] = src;
            }
        }
        out
    }

    /// 任意角度旋转：扩画布、透明填充，旋转后自动裁掉透明角。
    /// 徐某用的是“逆变换 + 双线性采样”，比正向映射没有空洞。
    pub fn rotate_free(&self, degrees: f64) -> Self {
        let rad = degrees * crate::math::DEG2RAD;   // 转弧度
        let (sin, cos) = rad.sin_cos();             // 三角函数一次算好
        let cw = (self.width as f64 * cos).abs() + (self.height as f64 * sin).abs(); // 包围盒宽
        let ch = (self.width as f64 * sin).abs() + (self.height as f64 * cos).abs(); // 包围盒高
        let nw = cw.ceil().max(1.0) as u32;         // 新宽
        let nh = ch.ceil().max(1.0) as u32;         // 新高
        let mut out = Self::new(nw, nh);            // 新画布，默认全透明
        let cx = (self.width as f64 - 1.0) / 2.0;   // 原中心
        let cy = (self.height as f64 - 1.0) / 2.0;  // 原中心
        let ncx = (nw as f64 - 1.0) / 2.0;          // 新中心
        let ncy = (nh as f64 - 1.0) / 2.0;          // 新中心
        for y in 0..nh {
            for x in 0..nw {
                let dx = x as f64 - ncx;            // 相对新中心
                let dy = y as f64 - ncy;            // 相对新中心
                let sx = dx * cos + dy * sin + cx;  // 逆变换回原图 x
                let sy = -dx * sin + dy * cos + cy; // 逆变换回原图 y
                if sx >= 0.0 && sy >= 0.0 && sx <= self.width as f64 - 1.0 && sy <= self.height as f64 - 1.0 {
                    out.pixels[(y * nw + x) as usize] = self.sample_bilinear(sx, sy); // 有效区采样
                }
            }
        }
        out.trim_transparent()                      // 裁掉透明边
    }

    /// 裁掉全透明边缘（旋转后常见）。
    pub fn trim_transparent(&self) -> Self {
        let mut min_x = self.width;
        let mut min_y = self.height;
        let mut max_x = 0i32;
        let mut max_y = 0i32;
        for y in 0..self.height {
            for x in 0..self.width {
                if a(self.pixels[(y * self.width + x) as usize]) > 8 {
                    // 不透明像素参与包围盒。
                    min_x = min_x.min(x);
                    min_y = min_y.min(y);
                    max_x = max_x.max(x as i32);
                    max_y = max_y.max(y as i32);
                }
            }
        }
        if max_x < min_x as i32 || (min_x == 0 && min_y == 0 && max_x as u32 == self.width - 1 && max_y as u32 == self.height - 1) {
            return self.clone();                    // 没有可裁的边，复制返回
        }
        self.crop(min_x, min_y, (max_x as u32 - min_x + 1), (max_y as u32 - min_y + 1)) // 裁剪
    }

    /// 像素级裁剪：所有参数都会被钳制到合法范围。
    pub fn crop(&self, x: u32, y: u32, w: u32, h: u32) -> Self {
        let ww = w.clamp(1, self.width);            // 宽
        let hh = h.clamp(1, self.height);           // 高
        let xx = x.min(self.width - ww);            // 左
        let yy = y.min(self.height - hh);           // 上
        let mut out = Self::new(ww, hh);            // 结果
        for j in 0..hh {
            let src_start = ((yy + j) * self.width + xx) as usize; // 源行起点
            let dst_start = (j * ww) as usize;      // 目标行起点
            out.pixels[dst_start..dst_start + ww as usize]
                .copy_from_slice(&self.pixels[src_start..src_start + ww as usize]); // 整行复制
        }
        out
    }

    /// 保存为常见格式；quality 只对 JPEG 生效。
    /// 徐某把编码细节集中在这里，引擎层只管调用。
    pub fn save(&self, path: &str, format: &str, quality: i32) -> Result<(), String> {
        let fmt = format.to_lowercase();            // 统一小写
        let p = Path::new(path);                    // 目标路径
        // 确保父目录存在，用户手输深层路径时不会失败。
        if let Some(parent) = p.parent() {
            if !parent.as_os_str().is_empty() {
                std::fs::create_dir_all(parent).map_err(|e| e.to_string())?;
            }
        }
        let rgba = self.to_rgba8();                 // 统一像素字节
        match fmt.as_str() {
            "jpg" | "jpeg" => {
                // JPEG 有损：用质量参数创建编码器；JPEG 不支持 alpha，转成 RGB8。
                let mut rgb = Vec::with_capacity(self.pixels.len() * 3);
                for &p in &self.pixels {
                    rgb.push(r(p));                 // 红
                    rgb.push(g(p));                 // 绿
                    rgb.push(b(p));                 // 蓝
                }
                let file = File::create(p).map_err(|e| e.to_string())?;
                let mut writer = BufWriter::new(file);
                let enc = image::codecs::jpeg::JpegEncoder::new_with_quality(
                    &mut writer,
                    clamp_i32(quality, 1, 100) as u8,
                );
                use image::ImageEncoder;        // 引入 trait 才能 write_image
                enc.write_image(&rgb, self.width, self.height, image::ExtendedColorType::Rgb8)
                    .map_err(|e| e.to_string())?; // 写 JPEG
                Ok(())
            }
            "ico" => {
                // ICO：单边最大 256；超出时等比缩到 256 以内，避免编码器拒绝。
                let ico = if self.width <= 256 && self.height <= 256 {
                    self.clone()
                } else {
                    let scale = (256.0 / self.width as f64).min(256.0 / self.height as f64);
                    self.resample((self.width as f64 * scale) as u32, (self.height as f64 * scale) as u32)
                };
                let ico_rgba = ico.to_rgba8(); // ICO 需要 RGBA
                let file = File::create(p).map_err(|e| e.to_string())?;
                let writer = BufWriter::new(file);
                use image::ImageEncoder;
                image::codecs::ico::IcoEncoder::new(writer)
                    .write_image(&ico_rgba, ico.width, ico.height, image::ExtendedColorType::Rgba8)
                    .map_err(|e| e.to_string())?; // 写 ICO
                Ok(())
            }
            "bmp" => {
                image::save_buffer_with_format(p, &rgba, self.width, self.height,
                    image::ColorType::Rgba8, image::ImageFormat::Bmp).map_err(|e| e.to_string()) // BMP
            }
            "gif" => {
                image::save_buffer_with_format(p, &rgba, self.width, self.height,
                    image::ColorType::Rgba8, image::ImageFormat::Gif).map_err(|e| e.to_string()) // GIF
            }
            "tif" | "tiff" => {
                image::save_buffer_with_format(p, &rgba, self.width, self.height,
                    image::ColorType::Rgba8, image::ImageFormat::Tiff).map_err(|e| e.to_string()) // 8 位 TIFF
            }
            "webp" => {
                image::save_buffer_with_format(p, &rgba, self.width, self.height,
                    image::ColorType::Rgba8, image::ImageFormat::WebP).map_err(|e| e.to_string()) // WEBP
            }
            _ => {
                image::save_buffer_with_format(p, &rgba, self.width, self.height,
                    image::ColorType::Rgba8, image::ImageFormat::Png).map_err(|e| e.to_string()) // 默认 PNG
            }
        }
    }

    /// 把一张图合成到本图指定位置（水印用），opacity 为 0..1。
    pub fn draw_bitmap(&mut self, src: &XuImage, ox: i32, oy: i32, opacity: f64) {
        let global = clamp_i32((opacity * 255.0) as i32, 0, 255); // 全局不透明度
        for j in 0..src.height {
            let ty = oy + j as i32;                 // 目标行
            if ty < 0 || ty >= self.height as i32 {
                continue;                           // 越界跳过
            }
            for i in 0..src.width {
                let tx = ox + i as i32;             // 目标列
                if tx < 0 || tx >= self.width as i32 {
                    continue;                       // 越界跳过
                }
                let sp = src.pixels[(j * src.width + i) as usize]; // 源像素
                let sa = a(sp) as i32 * global / 255; // 源透明 × 全局
                if sa <= 0 {
                    continue;                       // 全透明跳过
                }
                let idx = (ty as u32 * self.width + tx as u32) as usize; // 目标下标
                let dp = self.pixels[idx];          // 目标像素
                // 标准 over 混合：源乘 alpha，目标乘 (255-alpha)。
                let rr = ((r(sp) as i32 * sa + r(dp) as i32 * (255 - sa)) / 255) as u8;
                let gg = ((g(sp) as i32 * sa + g(dp) as i32 * (255 - sa)) / 255) as u8;
                let bb = ((b(sp) as i32 * sa + b(dp) as i32 * (255 - sa)) / 255) as u8;
                let da = a(dp).max(sa as u8);       // 目标透明度取大
                self.pixels[idx] = argb(da, rr, gg, bb); // 写回
            }
        }
    }
}
