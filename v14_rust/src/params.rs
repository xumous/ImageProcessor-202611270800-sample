// =============================================================================
// params.rs —— 全部可调参数的统一数据模型 + 曲线数学
// 作者：徐某
// 设计要点：界面只改参数，引擎只读参数；撤销、预设、批量、保存全都只动这一份表。
// 徐某把字段按界面页签顺序排列，方便一边看 UI 一边核对，少漏项。
// JSON 字段名与 C# 参考实现逐一对齐（camelCase），这样预设文件可以跨版本互通。
// =============================================================================
use crate::math::{clamp, unit_to_byte};
use serde::{Deserialize, Serialize};

/// 曲线上的一个控制点：X 输入、Y 输出，都是 0..1。
/// 徐某特意用 f64：曲线插值对精度敏感，f32 在端点附近会抖。
#[derive(Clone, Copy, Debug, Serialize, Deserialize, PartialEq)]
pub struct CurvePoint {
    /// 横坐标（输入亮度）。
    pub x: f64,
    /// 纵坐标（输出亮度）。
    pub y: f64,
}

impl CurvePoint {
    /// 带参构造：代码里建点更方便，省得写两行赋值。
    pub fn new(x: f64, y: f64) -> Self {
        Self { x, y }                           // 直接打包
    }
}

/// 一组曲线：RGB 主曲线 + 红/绿/蓝三条通道曲线。
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct CurveSet {
    /// 是否启用曲线；关闭时通道曲线也不生效（与规格一致）。
    pub enabled: bool,
    /// 主 RGB 曲线。
    pub rgb: Vec<CurvePoint>,
    /// 红通道曲线。
    pub red: Vec<CurvePoint>,
    /// 绿通道曲线。
    pub green: Vec<CurvePoint>,
    /// 蓝通道曲线。
    pub blue: Vec<CurvePoint>,
}

impl Default for CurveSet {
    /// 默认四条都是 (0,0)→(1,1) 的线性曲线，开关关闭。
    fn default() -> Self {
        Self {
            enabled: false,                     // 徐某默认不动曲线，避免“打开就偏色”
            rgb: linear_curve(),                // 主曲线线性
            red: linear_curve(),                // 红线性
            green: linear_curve(),              // 绿线性
            blue: linear_curve(),               // 蓝线性
        }
    }
}

impl CurveSet {
    /// 恢复四条曲线为线性（不动 Enabled）：界面“曲线复位”按钮用。
    pub fn reset(&mut self) {
        self.rgb = linear_curve();              // 主曲线复位
        self.red = linear_curve();              // 红复位
        self.green = linear_curve();            // 绿复位
        self.blue = linear_curve();             // 蓝复位
    }
}

/// 生成一条从 (0,0) 到 (1,1) 的线性曲线：两个端点就够。
pub fn linear_curve() -> Vec<CurvePoint> {
    vec![CurvePoint::new(0.0, 0.0), CurvePoint::new(1.0, 1.0)]
}

/// 单个色相区的 HSL 调整量（-100..100）。
#[derive(Clone, Copy, Debug, Serialize, Deserialize, PartialEq, Default)]
pub struct HslBand {
    /// 色相偏移。
    pub hue: f64,
    /// 饱和度调整。
    pub saturation: f64,
    /// 明度调整。
    pub luminance: f64,
}

/// 特效枚举取值（0..13）。
/// 徐某用常量而不是 Rust enum，是为了和 JSON 里的整数、下拉框下标完全一一对应。
pub mod effect {
    pub const NONE: u8 = 0;                     // 无
    pub const BLUR: u8 = 1;                     // 高斯模糊
    pub const MOTION_BLUR: u8 = 2;              // 动感模糊
    pub const RADIAL_BLUR: u8 = 3;              // 径向模糊
    pub const PIXELATE: u8 = 4;                 // 像素化
    pub const POSTERIZE: u8 = 5;                // 色调分离
    pub const PSEUDO_COLOR: u8 = 6;             // 伪彩色
    pub const SOBEL: u8 = 7;                    // Sobel 边缘
    pub const THRESHOLD: u8 = 8;                // 二值化
    pub const EMBOSS: u8 = 9;                   // 浮雕
    pub const SOFT_GLOW: u8 = 10;               // 柔光
    pub const DUOTONE: u8 = 11;                 // 双色调
    pub const SKETCH: u8 = 12;                  // 素描
    pub const INVERT: u8 = 13;                  // 反色
    /// 中文名，下拉框直接取用，顺序与常量一致。
    pub const NAMES: [&str; 14] = [
        "无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离",
        "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色",
    ];
}

/// CV 函数变换类型取值。
pub mod tone_fn {
    pub const LOG: u8 = 0;                      // 对数
    pub const NEGATIVE: u8 = 1;                 // 反色
    pub const CONTRAST_STRETCH: u8 = 2;         // 分段线性
    pub const POSTERIZE: u8 = 3;                // 色调分离
    pub const PSEUDO_COLOR: u8 = 4;             // 伪彩色
    /// 下拉框名称。
    pub const NAMES: [&str; 5] = ["对数变换", "反色", "分段线性拉伸", "色调分离", "伪彩色"];
}

/// 八色区中文名，UI 与日志共用。
pub const HSL_BAND_NAMES: [&str; 8] = ["红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"];

/// 主参数表：规格里一百多个字段一个不落地搬进 Rust。
/// 任何界面控件都应对应这里的某个字段，反之亦然；徐某用 serde 默认值保证旧 JSON 仍能读。
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
#[serde(default, rename_all = "camelCase")]
pub struct XuParams {
    // ---------------- 几何 ----------------
    /// 90° 旋转次数 0..3。
    pub quarter_turns: i32,
    /// 任意角度校正 -45..45 度。
    pub straighten: f64,
    /// 水平翻转。
    pub flip_h: bool,
    /// 垂直翻转。
    pub flip_v: bool,
    /// 裁剪开关。
    pub crop_enabled: bool,
    /// 裁剪左边界（0..1）。
    pub crop_x: f64,
    /// 裁剪上边界（0..1）。
    pub crop_y: f64,
    /// 裁剪宽度（0..1）。
    pub crop_w: f64,
    /// 裁剪高度（0..1）。
    pub crop_h: f64,
    /// 输出缩放开关。
    pub resize_enabled: bool,
    /// 目标宽度，0 表示跟随比例。
    pub resize_width: i32,
    /// 目标高度，0 表示跟随比例。
    pub resize_height: i32,
    /// 保持宽高比。
    pub resize_keep_aspect: bool,
    /// 输出色彩空间。
    pub color_space: String,

    // ---------------- 白平衡 ----------------
    /// 色温 2000..12000K。
    pub temperature: f64,
    /// 色调 -100..100（正=洋红）。
    pub tint: f64,
    /// 白平衡开关。
    pub wb_enabled: bool,
    /// 红通道微调。
    pub wb_shift_r: f64,
    /// 绿通道微调。
    pub wb_shift_g: f64,
    /// 蓝通道微调。
    pub wb_shift_b: f64,

    // ---------------- 明暗 ----------------
    /// 曝光补偿 EV。
    pub exposure: f64,
    /// 对比度 -100..100。
    pub contrast: f64,
    /// 高光 -100..100。
    pub highlights: f64,
    /// 阴影 -100..100。
    pub shadows: f64,
    /// 白色色阶。
    pub whites: f64,
    /// 黑色色阶。
    pub blacks: f64,
    /// 亮度。
    pub brightness: f64,
    /// 伽马 0.1..3.0。
    pub gamma: f64,
    /// 输入黑场 0..0.5。
    pub black_point: f64,
    /// 输入白场 0.5..1。
    pub white_point: f64,
    /// 曲线集合。
    pub curve: CurveSet,

    // ---------------- 颜色 ----------------
    /// 饱和度。
    pub saturation: f64,
    /// 自然饱和度。
    pub vibrance: f64,
    /// 全局色相偏移。
    pub hue_shift: f64,
    /// 阴影 RGB 平衡。
    pub color_balance_shadow: [f64; 3],
    /// 中间调 RGB 平衡。
    pub color_balance_mid: [f64; 3],
    /// 高光 RGB 平衡。
    pub color_balance_high: [f64; 3],
    /// 分离色调开关。
    pub split_tone_enabled: bool,
    /// 阴影色相。
    pub split_shadow_hue: f64,
    /// 阴影饱和。
    pub split_shadow_sat: f64,
    /// 高光色相。
    pub split_highlight_hue: f64,
    /// 高光饱和。
    pub split_highlight_sat: f64,
    /// 分离平衡。
    pub split_balance: f64,
    /// 八色区 HSL。
    pub hsl: [HslBand; 8],

    // ---------------- 细节 ----------------
    /// 清晰度。
    pub clarity: f64,
    /// 去雾。
    pub dehaze: f64,
    /// 纹理。
    pub texture: f64,
    /// 锐化强度。
    pub sharpen_amount: f64,
    /// 锐化半径。
    pub sharpen_radius: f64,
    /// 锐化阈值。
    pub sharpen_threshold: f64,
    /// 亮度降噪。
    pub denoise_luma: f64,
    /// 色彩降噪。
    pub denoise_chroma: f64,

    // ---------------- 胶片 ----------------
    /// 胶片 id。
    pub film_stock: String,
    /// 胶片强度 0..1。
    pub film_strength: f64,
    /// 胶片曝光。
    pub film_exposure: f64,
    /// 自动测光。
    pub auto_exposure: bool,
    /// 相纸 id。
    pub print_stock: String,
    /// 放大机曝光。
    pub print_exposure: f64,
    /// 黄滤镜偏移。
    pub print_y: f64,
    /// 洋红滤镜偏移。
    pub print_m: f64,
    /// 预闪。
    pub preflash: f64,
    /// 扩展动态范围。
    pub edr_enabled: bool,
    /// 颗粒开关。
    pub grain_enabled: bool,
    /// 颗粒强度。
    pub grain_amount: f64,
    /// 颗粒大小。
    pub grain_size: f64,
    /// 颗粒粗糙度。
    pub grain_roughness: f64,
    /// 彩色颗粒比例。
    pub grain_color: f64,
    /// 光晕开关。
    pub halation_enabled: bool,
    /// 光晕强度。
    pub halation_amount: f64,
    /// 光晕范围。
    pub halation_scale: f64,
    /// 高光保护。
    pub halation_protect: f64,
    /// 眩光开关。
    pub glare_enabled: bool,
    /// 眩光强度。
    pub glare_amount: f64,
    /// 眩光阈值。
    pub glare_threshold: f64,
    /// 柔光镜开关。
    pub diffusion_enabled: bool,
    /// 柔光镜类型 0 黑柔 1 白柔 2 珠光。
    pub diffusion_type: i32,
    /// 柔光强度。
    pub diffusion_strength: f64,
    /// 对比遮罩开关。
    pub contrast_mask_enabled: bool,
    /// 高光扩展。
    pub contrast_mask_highlights: f64,
    /// 阴影压缩。
    pub contrast_mask_shadows: f64,
    /// 场景宽容度开关。
    pub scene_latitude_enabled: bool,
    /// 高光容纳。
    pub scene_high_room: f64,
    /// 阴影容纳。
    pub scene_shadow_room: f64,
    /// 过渡柔和度。
    pub scene_rolloff: f64,
    /// 镜头柔化。
    pub lens_blur: f64,
    /// 暗角开关。
    pub vignette_enabled: bool,
    /// 暗角强度。
    pub vignette_amount: f64,
    /// 暗角中心。
    pub vignette_midpoint: f64,
    /// 暗角羽化。
    pub vignette_feather: f64,

    // ---------------- 特效 ----------------
    /// 特效类型 0..13。
    pub effect_type: u8,
    /// 特效强度。
    pub effect_amount: f64,
    /// 模糊半径等。
    pub effect_radius: f64,
    /// 动感模糊角度。
    pub effect_angle: f64,
    /// 色调分离级数。
    pub posterize_levels: i32,
    /// 二值化阈值。
    pub threshold_value: i32,
    /// 自适应阈值。
    pub threshold_adaptive: bool,
    /// Sobel 叠加。
    pub sobel_overlay: bool,
    /// 像素块大小。
    pub pixel_size: f64,
    /// 双色调暗部颜色（0xAARRGGBB，按 i32 存以兼容 JSON 负数）。
    pub duotone_shadow: i32,
    /// 双色调亮部颜色。
    pub duotone_highlight: i32,
    /// 柔光阈值。
    pub soft_glow_threshold: f64,

    // ---------------- 视觉工具 ----------------
    /// CV 总开关。
    pub cv_enabled: bool,
    /// 是否灰度化。
    pub cv_use_gray: bool,
    /// 灰度权重 R。
    pub gray_weight_r: i32,
    /// 灰度权重 G。
    pub gray_weight_g: i32,
    /// 灰度权重 B。
    pub gray_weight_b: i32,
    /// 均值滤波半径。
    pub mean_radius: i32,
    /// CV 伽马。
    pub cv_gamma: f64,
    /// CV 函数变换 0..4。
    pub cv_tone_function: u8,
    /// CV 函数参数。
    pub cv_tone_param: i32,
    /// 人脸检测开关。
    pub face_detect_enabled: bool,
    /// 人脸增强开关。
    pub face_enhance: bool,

    // ---------------- 水印 ----------------
    /// 水印开关。
    pub wm_enabled: bool,
    /// 文字水印内容。
    pub wm_text: String,
    /// 水印字体。
    pub wm_font_family: String,
    /// 字号（短边百分比）。
    pub wm_size: f64,
    /// 水印颜色（0xAARRGGBB，i32）。
    pub wm_color: i32,
    /// 不透明度 0..100。
    pub wm_opacity: f64,
    /// 水印位置 0..8 九宫格（0 左上 … 8 右下）。
    pub wm_position: i32,
    /// 旋转角度。
    pub wm_rotation: f64,
    /// 边距百分比。
    pub wm_margin: f64,
    /// 是否平铺。
    pub wm_tile: bool,
    /// 图片水印路径。
    pub wm_image_path: String,
    /// 图片水印宽度百分比。
    pub wm_image_scale: f64,

    // ---------------- 导出 ----------------
    /// JPEG 质量。
    pub export_quality: i32,
    /// 默认导出格式。
    pub export_format: String,
    /// 保留元数据。
    pub export_keep_metadata: bool,
    /// 文件名模板。
    pub export_file_name_pattern: String,
}

impl Default for XuParams {
    /// 出厂默认值：逐字段按规格写死，徐某在这里不敢偷懒。
    fn default() -> Self {
        Self {
            // 几何
            quarter_turns: 0,
            straighten: 0.0,
            flip_h: false,
            flip_v: false,
            crop_enabled: false,
            crop_x: 0.0,
            crop_y: 0.0,
            crop_w: 1.0,
            crop_h: 1.0,
            resize_enabled: false,
            resize_width: 0,
            resize_height: 0,
            resize_keep_aspect: true,
            color_space: "sRGB".into(),         // 默认标准色域
            // 白平衡
            temperature: 6500.0,
            tint: 0.0,
            wb_enabled: true,
            wb_shift_r: 0.0,
            wb_shift_g: 0.0,
            wb_shift_b: 0.0,
            // 明暗
            exposure: 0.0,
            contrast: 0.0,
            highlights: 0.0,
            shadows: 0.0,
            whites: 0.0,
            blacks: 0.0,
            brightness: 0.0,
            gamma: 1.0,
            black_point: 0.0,
            white_point: 1.0,
            curve: CurveSet::default(),
            // 颜色
            saturation: 0.0,
            vibrance: 0.0,
            hue_shift: 0.0,
            color_balance_shadow: [0.0, 0.0, 0.0],
            color_balance_mid: [0.0, 0.0, 0.0],
            color_balance_high: [0.0, 0.0, 0.0],
            split_tone_enabled: false,
            split_shadow_hue: 220.0,
            split_shadow_sat: 0.0,
            split_highlight_hue: 45.0,
            split_highlight_sat: 0.0,
            split_balance: 0.0,
            hsl: [HslBand::default(); 8],       // 八个空色区
            // 细节
            clarity: 0.0,
            dehaze: 0.0,
            texture: 0.0,
            sharpen_amount: 0.0,
            sharpen_radius: 1.0,
            sharpen_threshold: 0.0,
            denoise_luma: 0.0,
            denoise_chroma: 0.0,
            // 胶片
            film_stock: "none".into(),
            film_strength: 1.0,
            film_exposure: 0.0,
            auto_exposure: false,
            print_stock: "none".into(),
            print_exposure: 0.0,
            print_y: 0.0,
            print_m: 0.0,
            preflash: 0.0,
            edr_enabled: false,
            grain_enabled: false,
            grain_amount: 25.0,
            grain_size: 1.0,
            grain_roughness: 50.0,
            grain_color: 0.0,
            halation_enabled: false,
            halation_amount: 40.0,
            halation_scale: 1.0,
            halation_protect: 4.0,
            glare_enabled: false,
            glare_amount: 20.0,
            glare_threshold: 70.0,
            diffusion_enabled: false,
            diffusion_type: 0,
            diffusion_strength: 35.0,
            contrast_mask_enabled: false,
            contrast_mask_highlights: 0.0,
            contrast_mask_shadows: 0.0,
            scene_latitude_enabled: false,
            scene_high_room: 0.0,
            scene_shadow_room: 0.0,
            scene_rolloff: 2.0,
            lens_blur: 0.0,
            vignette_enabled: false,
            vignette_amount: 0.0,
            vignette_midpoint: 50.0,
            vignette_feather: 60.0,
            // 特效
            effect_type: effect::NONE,
            effect_amount: 50.0,
            effect_radius: 8.0,
            effect_angle: 0.0,
            posterize_levels: 8,
            threshold_value: 128,
            threshold_adaptive: false,
            sobel_overlay: false,
            pixel_size: 12.0,
            duotone_shadow: 0xFF182654u32 as i32,   // 深蓝
            duotone_highlight: 0xFFF4C678u32 as i32, // 金橙
            soft_glow_threshold: 60.0,
            // 视觉工具
            cv_enabled: false,
            cv_use_gray: true,
            gray_weight_r: 1,
            gray_weight_g: 1,
            gray_weight_b: 1,
            mean_radius: 0,
            cv_gamma: 1.0,
            cv_tone_function: tone_fn::LOG,
            cv_tone_param: 50,
            face_detect_enabled: false,
            face_enhance: false,
            // 水印
            wm_enabled: false,
            wm_text: String::new(),
            wm_font_family: "Microsoft YaHei".into(),
            wm_size: 4.0,
            wm_color: 0xD2FFFFFFu32 as i32,         // 半透明白
            wm_opacity: 70.0,
            wm_position: 8,                          // 默认右下
            wm_rotation: 0.0,
            wm_margin: 3.0,
            wm_tile: false,
            wm_image_path: String::new(),
            wm_image_scale: 15.0,
            // 导出
            export_quality: 95,
            export_format: "jpg".into(),
            export_keep_metadata: true,
            export_file_name_pattern: "%name%_%film%".into(),
        }
    }
}

impl XuParams {
    /// 深拷贝：撤销栈要互不影响，徐某直接交给 Clone。
    pub fn clone_deep(&self) -> Self {
        self.clone()                                // derive 的 Clone 已是深拷贝（Vec/String 都复制）
    }

    /// 转成 JSON 值：预设、设置、缓存键都用它。
    pub fn to_json(&self) -> serde_json::Value {
        serde_json::to_value(self).unwrap_or(serde_json::Value::Null) // 序列化失败给 Null，不 panic
    }

    /// 从 JSON 值读取；缺失字段保持默认（serde default 兜底）。
    pub fn from_json(value: &serde_json::Value) -> Self {
        serde_json::from_value(value.clone()).unwrap_or_default() // 坏 JSON 直接回默认，不让界面崩
    }

    /// 参数是否完全相等：用于跳过无意义渲染。
    pub fn same_as(&self, other: &Self) -> bool {
        self == other                               // derive PartialEq 足够
    }

    /// 计算缓存键：参数序列化 + 预览标记 + 预览尺寸。
    pub fn cache_key(&self, preview: bool, w: u32, h: u32) -> String {
        // 徐某把 JSON 压成一行，再拼上标记与尺寸，作为“这张图是否已经算过”的指纹。
        format!("{}|{}|{}x{}", serde_json::to_string(self).unwrap_or_default(), preview, w, h)
    }
}

/// 规范化曲线：钳制、按 X 排序、去掉重复点、不足两点则退回线性。
pub fn normalize_curve(points: &mut Vec<CurvePoint>) {
    if points.len() < 2 {
        *points = linear_curve();                   // 点太少直接给线性
        return;
    }
    for p in points.iter_mut() {
        p.x = clamp(p.x, 0.0, 1.0);                 // 横坐标钳制
        p.y = clamp(p.y, 0.0, 1.0);                 // 纵坐标钳制
    }
    points.sort_by(|a, b| a.x.partial_cmp(&b.x).unwrap_or(std::cmp::Ordering::Equal)); // 按 X 升序
    let mut filtered: Vec<CurvePoint> = Vec::with_capacity(points.len()); // 去重结果
    for p in points.iter() {
        // 与上一个点 X 差太小就丢弃，避免后续切线计算除零。
        if filtered.last().map(|q: &CurvePoint| (p.x - q.x).abs() > 1e-4).unwrap_or(true) {
            filtered.push(*p);
        }
    }
    if filtered.len() < 2 {
        filtered = linear_curve();                  // 过滤后不够两点，退回线性
    }
    *points = filtered;                             // 写回
}

/// Fritsch-Carlson 单调三次 Hermite 求值，保证不过冲。
pub fn sample_curve(points: &[CurvePoint], x: f64) -> f64 {
    let mut pts = points.to_vec();                  // 复制一份再规范化，绝不改原数据
    normalize_curve(&mut pts);                      // 排序去重
    monotone_curve(&pts, clamp(x, 0.0, 1.0))        // 求值前先钳制输入
}

/// 内部：真正的 Hermite 插值。
fn monotone_curve(pts: &[CurvePoint], x: f64) -> f64 {
    let n = pts.len();                              // 点数
    if n == 0 {
        return x;                                   // 空曲线等价线性
    }
    if n == 1 {
        return pts[0].y;                            // 单点恒定
    }
    if x <= pts[0].x {
        return pts[0].y;                            // 左端点外沿用端值
    }
    if x >= pts[n - 1].x {
        return pts[n - 1].y;                        // 右端点外沿用端值
    }
    let mut i = 0usize;                             // 区间左端索引
    while i < n - 2 && x > pts[i + 1].x {
        i += 1;                                     // 线性找区间，点数很少，无需二分
    }
    let (x0, x1) = (pts[i].x, pts[i + 1].x);        // 区间横坐标
    let (y0, y1) = (pts[i].y, pts[i + 1].y);        // 区间纵坐标
    let h = (x1 - x0).max(1e-6);                    // 区间宽度，防除零
    let t = (x - x0) / h;                           // 归一化位置
    let d0 = if i > 0 {
        (y0 - pts[i - 1].y) / (x0 - pts[i - 1].x).max(1e-6)
    } else {
        (y1 - y0) / h                               // 左端点用平均斜率
    };
    let d1 = if i + 2 < n {
        (pts[i + 2].y - y1) / (pts[i + 2].x - x1).max(1e-6)
    } else {
        (y1 - y0) / h                               // 右端点用平均斜率
    };
    let slope = (y1 - y0) / h;                      // 平均斜率
    // Fritsch-Carlson 的核心：斜率反号时把切线置 0，防止曲线冲出 0..1。
    let m0 = if d0 * slope <= 0.0 { 0.0 } else { d0 };
    let m1 = if d1 * slope <= 0.0 { 0.0 } else { d1 };
    let t2 = t * t;                                 // t²
    let t3 = t2 * t;                                // t³
    let h00 = 2.0 * t3 - 3.0 * t2 + 1.0;            // Hermite 基函数 h00
    let h10 = t3 - 2.0 * t2 + t;                    // 基函数 h10
    let h01 = -2.0 * t3 + 3.0 * t2;                 // 基函数 h01
    let h11 = t3 - t2;                              // 基函数 h11
    let value = h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1; // 插值
    clamp(value, 0.0, 1.0)                          // 输出再钳制一次，双保险
}

/// 把曲线展开成 256 项 LUT：引擎一次遍历就能套曲线。
pub fn build_curve_lut(points: &[CurvePoint]) -> [u8; 256] {
    let mut lut = [0u8; 256];                       // 结果表
    for i in 0..256 {
        // 输入 i/255，采样后乘 255 转字节；徐某不用浮点表，整数查表更快。
        lut[i] = unit_to_byte(sample_curve(points, i as f64 / 255.0));
    }
    lut
}
