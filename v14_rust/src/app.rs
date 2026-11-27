// =============================================================================
// app.rs —— 主窗口：把导入、10 页签、查看器、撤销、导出、批处理、主题粘起来
// 作者：徐某
// 说明：界面结构完全按规格：顶部菜单/工具栏 + 左侧 10 页签 + 中央查看器/胶片条
//       + 右侧直方图/曲线/信息 + 底部状态栏。所有控件回调只改参数，然后统一走
//       before_change() → 改参数 → schedule_render()，保证撤销与渲染逻辑集中在一处。
// =============================================================================
use crate::engine::{self, RectI};
use crate::math::{a, argb, b, clamp, clamp_i32, g, r};
use crate::params::{self, XuParams};
use crate::presets;
use crate::settings::{self, SettingsData};
use crate::text::TextRenderer;
use crate::theme;
use crate::xu_image::XuImage;
use eframe::egui::{self, Align2, Color32, FontId, Rect, RichText, Sense, Stroke, TextureHandle,
                   TextureOptions, Vec2};
use std::sync::mpsc::{self, Receiver};
use std::time::{Duration, Instant};

/// 参数滑块宏：统一“先记撤销、再写字段、最后排渲染”的三步舞。
/// 徐某把它放在文件最前面，因为宏必须先定义后使用。
macro_rules! pslider {
    ($self:ident, $ui:ident, $label:expr, $field:expr, $min:expr, $max:expr, $dec:expr, $step:expr) => {{
        let mut __v = $field;                       // 读当前值
        if xu_slider($ui, $label, &mut __v, $min, $max, $dec, $step) {
            $self.before_change();                  // 记撤销
            $field = __v;                           // 写回
            $self.schedule_render();                // 排渲染
        }
    }};
}

/// 整数滑块宏。
macro_rules! pislider {
    ($self:ident, $ui:ident, $label:expr, $field:expr, $min:expr, $max:expr, $step:expr) => {{
        let mut __v = $field;                       // 读当前值
        if xu_islider($ui, $label, &mut __v, $min, $max, $step) {
            $self.before_change();
            $field = __v;
            $self.schedule_render();
        }
    }};
}

/// 开关宏。
macro_rules! pcheck {
    ($self:ident, $ui:ident, $label:expr, $field:expr) => {{
        let mut __v = $field;                       // 读当前值
        if $ui.checkbox(&mut __v, $label).changed() {
            $self.before_change();
            $field = __v;
            $self.schedule_render();
        }
    }};
}

/// 查看器状态：缩放、平移、对比、吸管、全屏。
struct ViewerState {
    zoom: f32,
    offset: Vec2,
    compare: bool,
    pick: bool,
    fullscreen: bool,
    fit_pending: bool,
}

/// 导出对话框状态：与 C# 版字段一一对应。
struct ExportDialog {
    path: String,
    format: String,
    quality: i32,
    sixteen: bool,
    resize: bool,
    width: i32,
    height: i32,
    keep: bool,
    export_lut: bool,
    lut_path: String,
}

/// 批处理消息：子线程用它汇报进度。
enum BatchMsg {
    Status(usize, usize, String),
    Done(String),
}

/// 批处理对话框状态。
struct BatchDialog {
    files: Vec<String>,
    preset_names: Vec<String>,
    preset_index: usize,
    output_dir: String,
    format: String,
    quality: i32,
    progress: usize,
    total: usize,
    log: String,
    errors: String,
    running: bool,
    rx: Option<Receiver<BatchMsg>>,
}

/// 预设命名输入框。
struct PromptState {
    title: String,
    label: String,
    value: String,
}

/// 主应用状态。
pub struct App {
    // ---------------- 持久化与参数 ----------------
    settings: SettingsData,                         // 设置
    settings_edit: Option<SettingsData>,            // 设置对话框临时副本
    params: XuParams,                               // 当前参数
    // ---------------- 图像与文件 ----------------
    source: Option<XuImage>,                        // 原始全尺寸图
    preview_source: Option<XuImage>,                // 预览尺寸源图
    rendered: Option<XuImage>,                      // 最近一次渲染的预览
    files: Vec<String>,                             // 文件列表
    thumbs: Vec<Option<XuImage>>,                   // 缩略图
    thumb_textures: Vec<Option<TextureHandle>>,     // 缩略图纹理
    index: i32,                                     // 当前文件索引
    exif_text: String,                              // EXIF 文本
    info_text: String,                              // 右侧信息文本
    // ---------------- 撤销 ----------------
    undo: Vec<XuParams>,                            // 撤销栈
    redo: Vec<XuParams>,                            // 重做栈
    last_undo: Instant,                             // 上次入栈时间
    applying: bool,                                 // 正在程序化应用参数
    clipboard_params: Option<XuParams>,             // 复制设置
    // ---------------- 显示 ----------------
    viewer: ViewerState,                            // 查看器
    current_texture: Option<TextureHandle>,         // 当前效果纹理
    original_texture: Option<TextureHandle>,        // 原图纹理（对比用）
    histogram: crate::image_ops::XuHistogram,       // 直方图
    curve_channel: usize,                           // 当前曲线通道 0 RGB 1 R 2 G 3 B
    curve_drag: Option<usize>,                      // 正在拖动的曲线点
    face_rect: RectI,                               // 人脸区域
    // ---------------- 页签与渲染 ----------------
    tab: usize,                                     // 当前页签
    theme_index: i32,                               // 主题索引（随设置）
    render_dirty: bool,                             // 需要重新渲染
    last_change: Instant,                           // 上次参数变化时间
    last_render_key: String,                        // 渲染缓存键
    render_ms: f64,                                 // 最近渲染耗时
    text_renderer: TextRenderer,                    // 水印字体
    pool: Option<rayon::ThreadPool>,                // 自定义线程池
    // ---------------- 提示与日志 ----------------
    status: String,                                 // 状态栏文本
    notice: Option<String>,                         // 提示弹窗
    logs: Vec<String>,                              // 界面日志（最近 50 条）
    // ---------------- 对话框 ----------------
    export_dlg: Option<ExportDialog>,               // 导出对话框
    batch: Option<BatchDialog>,                     // 批处理对话框
    prompt: Option<PromptState>,                    // 预设命名
    preset_names: Vec<String>,                      // 预设名缓存
    preset_sel: usize,                              // 预设选中下标
    show_about: bool,                               // 关于
    // ---------------- 其它 ----------------
    pending_initial: Option<String>,                // 启动时待打开文件
    drag_hover: bool,                               // 是否有文件悬停在窗口上
}

/// 把 XuImage 上传成 egui 纹理：渲染结果、原图、缩略图共用。
fn make_texture(ctx: &egui::Context, name: &str, img: &XuImage) -> TextureHandle {
    let rgba = img.to_rgba8();                      // RGBA 字节
    let color = egui::ColorImage::from_rgba_unmultiplied(
        [img.width as usize, img.height as usize], &rgba); // egui 图像
    ctx.load_texture(name, color, TextureOptions::LINEAR) // 上传
}

/// 把 ARGB 整数转 egui 颜色。
fn argb_color(v: i32) -> Color32 {
    let u = v as u32;
    Color32::from_rgba_unmultiplied(r(u), g(u), b(u), a(u)) // 拆通道
}

/// 把 egui 颜色转 ARGB 整数。
fn color_argb(c: Color32) -> i32 {
    argb(c.a(), c.r(), c.g(), c.b()) as i32           // 拼 ARGB
}

/// 一行滑块：标题 + 数值条。所有页签都靠它拼装。
fn xu_slider(ui: &mut egui::Ui, label: &str, v: &mut f64, min: f64, max: f64,
             decimals: usize, step: f64) -> bool {
    let mut changed = false;                        // 是否变化
    ui.horizontal(|ui| {
        ui.add_sized([116.0, 18.0], egui::Label::new(RichText::new(label).size(12.0))); // 标题
        let width = (ui.available_width() - 2.0).max(70.0); // 剩余宽度
        let resp = ui.add_sized([width, 18.0],
            egui::Slider::new(v, min..=max)
                .fixed_decimals(decimals)
                .step_by(step)
                .show_value(true));                // 滑块
        changed |= resp.changed();                  // 记录
    });
    changed
}

/// 整数滑块：内部按 f64 拖动，松手后四舍五入写回。
fn xu_islider(ui: &mut egui::Ui, label: &str, v: &mut i32, min: i32, max: i32, step: f64) -> bool {
    let mut f = *v as f64;                          // 临时值
    if xu_slider(ui, label, &mut f, min as f64, max as f64, 0, step) {
        *v = clamp_i32(f.round() as i32, min, max); // 写回
        true
    } else {
        false
    }
}

/// 下拉框：标题 + 选项。返回是否变化。
fn xu_combo(ui: &mut egui::Ui, label: &str, items: &[&str], index: &mut usize) -> bool {
    let mut changed = false;                        // 是否变化
    let idx = (*index).min(items.len().saturating_sub(1)); // 安全下标
    ui.horizontal(|ui| {
        ui.add_sized([100.0, 18.0], egui::Label::new(RichText::new(label).size(12.0))); // 标题
        egui::ComboBox::from_id_salt(label)
            .selected_text(items.get(idx).copied().unwrap_or(""))
            .width(190.0)
            .show_ui(ui, |ui| {
                for (i, item) in items.iter().enumerate() {
                    if ui.selectable_label(idx == i, *item).clicked() {
                        *index = i;             // 更新
                        changed = true;
                    }
                }
            });
    });
    changed
}

/// 颜色选择按钮：标题 + 色块。返回是否变化。
fn xu_color(ui: &mut egui::Ui, label: &str, value: &mut i32) -> bool {
    let mut c = argb_color(*value);                 // 当前颜色
    let mut changed = false;
    ui.horizontal(|ui| {
        ui.add_sized([116.0, 18.0], egui::Label::new(RichText::new(label).size(12.0)));
        if ui.color_edit_button_srgba(&mut c).changed() {
            *value = color_argb(c);                 // 写回 ARGB
            changed = true;
        }
    });
    changed
}

/// 页签小标题。
fn header(ui: &mut egui::Ui, text: &str) {
    ui.add_space(6.0);
    ui.label(RichText::new(text).size(13.0).strong().color(Color32::from_rgb(120, 190, 255)));
}

/// 段落提示。
fn hint(ui: &mut egui::Ui, text: &str) {
    ui.label(RichText::new(text).size(11.5).color(Color32::from_rgb(150, 170, 190)));
}

/// 读取 EXIF：挑常用标签显示，失败返回空串。
fn read_exif(path: &str) -> String {
    let Ok(file) = std::fs::File::open(path) else { return String::new() }; // 打开
    let mut reader = std::io::BufReader::new(&file); // 缓冲读
    let Ok(exif) = exif::Reader::new().read_from_container(&mut reader) else { return String::new() }; // 解析
    let mut lines: Vec<String> = Vec::new();        // 结果
    for field in exif.fields() {
        let name = field.tag.to_string();           // 标签名
        // 只展示常用拍摄信息，避免信息面板被几十个技术标签塞满。
        if matches!(name.as_str(),
            "Make" | "Model" | "LensModel" | "DateTimeOriginal" | "ExposureTime"
            | "FNumber" | "ISOSpeedRatings" | "PhotographicSensitivity" | "FocalLength") {
            lines.push(format!("{}: {}", name, field.display_value().with_unit(&exif)));
        }
    }
    lines.join("\n")                                // 拼接
}

impl App {
    /// 构造应用：读设置、装字体、建线程池、应用主题。
    pub fn new(cc: &eframe::CreationContext<'_>, settings: SettingsData, initial: Option<String>) -> Self {
        let theme_index = settings.theme;            // 先记住主题索引，后面 settings 会被移动
        install_fonts(&cc.egui_ctx);                // 先装中文字体，否则全是方框
        theme::apply(&cc.egui_ctx, settings.theme, settings.glass_opacity); // 主题
        let pool = build_pool(settings.threads);    // 线程池
        let text_renderer = TextRenderer::load("Microsoft YaHei"); // 水印字体
        let mut app = Self {
            settings,                               // 设置
            settings_edit: None,
            params: XuParams::default(),            // 默认参数
            source: None,
            preview_source: None,
            rendered: None,
            files: Vec::new(),
            thumbs: Vec::new(),
            thumb_textures: Vec::new(),
            index: -1,
            exif_text: String::new(),
            info_text: "未打开图片".into(),
            undo: Vec::new(),
            redo: Vec::new(),
            last_undo: Instant::now() - Duration::from_secs(2), // 允许立即入栈
            applying: false,
            clipboard_params: None,
            viewer: ViewerState { zoom: 1.0, offset: Vec2::ZERO, compare: false,
                                  pick: false, fullscreen: false, fit_pending: false },
            current_texture: None,
            original_texture: None,
            histogram: Default::default(),
            curve_channel: 0,
            curve_drag: None,
            face_rect: RectI::default(),
            tab: 0,
            theme_index,
            render_dirty: false,
            last_change: Instant::now(),
            last_render_key: String::new(),
            render_ms: 0.0,
            text_renderer,
            pool,
            status: "就绪".into(),
            notice: None,
            logs: Vec::new(),
            export_dlg: None,
            batch: None,
            prompt: None,
            preset_names: presets::preset_names(),
            preset_sel: 0,
            show_about: false,
            pending_initial: initial,
            drag_hover: false,
        };
        app.settings_edit = None;
        // 把持久化的导出参数灌进默认参数表，保证下次启动沿用上次选择。
        app.params.export_format = app.settings.export_format.clone();
        app.params.export_quality = app.settings.export_quality;
        app.params.export_keep_metadata = app.settings.export_keep_metadata;
        app.params.export_file_name_pattern = app.settings.export_file_name_pattern.clone();
        app.refresh_info();                         // 初始化信息
        app.log("应用启动");                        // 日志
        app
    }

    // ---------------------------------------------------------------------
    // 撤销 / 渲染调度
    // ---------------------------------------------------------------------

    /// 改动前调用：按 500ms 合并规则压入撤销栈。
    fn before_change(&mut self) {
        if self.applying {
            return;                                 // 程序化应用不记撤销
        }
        if self.last_undo.elapsed().as_millis() > 500 {
            self.undo.push(self.params.clone());    // 入栈
            let limit = self.settings.undo_levels.max(5) as usize; // 层数
            while self.undo.len() > limit {
                self.undo.remove(0);                // 超出丢弃最旧
            }
            self.redo.clear();                      // 新改动清空重做
            self.last_undo = Instant::now();        // 记录时间
        }
    }

    /// 安排渲染（防抖 110ms）。
    fn schedule_render(&mut self) {
        self.render_dirty = true;                   // 标记
        self.last_change = Instant::now();          // 重置防抖
    }

    /// 撤销。
    fn undo(&mut self) {
        if self.undo.is_empty() {
            self.status = "没有可撤销的操作".into();
            return;
        }
        self.redo.push(self.params.clone());        // 当前进重做
        let p = self.undo.pop().unwrap();           // 取上一个
        self.params = p;                            // 应用
        self.last_undo = Instant::now() - Duration::from_secs(2); // 允许立即入栈
        self.schedule_render();
        self.refresh_info();
        self.status = "已撤销".into();
    }

    /// 重做。
    fn redo(&mut self) {
        if self.redo.is_empty() {
            self.status = "没有可重做的操作".into();
            return;
        }
        self.undo.push(self.params.clone());        // 当前进撤销
        let p = self.redo.pop().unwrap();           // 取重做
        self.params = p;
        self.last_undo = Instant::now() - Duration::from_secs(2);
        self.schedule_render();
        self.refresh_info();
        self.status = "已重做".into();
    }

    /// 重置全部参数。
    fn reset_all(&mut self) {
        self.before_change();                       // 记撤销
        self.params = XuParams::default();          // 默认
        self.schedule_render();
        self.refresh_info();
        self.status = "已重置全部参数".into();
    }

    /// 复制设置。
    fn copy_settings(&mut self) {
        self.clipboard_params = Some(self.params.clone()); // 深拷贝
        self.status = "已复制当前设置".into();
    }

    /// 粘贴设置。
    fn paste_settings(&mut self) {
        if let Some(p) = self.clipboard_params.clone() {
            self.before_change();
            self.params = p;
            self.schedule_render();
            self.refresh_info();
            self.status = "已粘贴设置".into();
        } else {
            self.status = "剪贴板里没有设置".into();
        }
    }

    /// 追加一条界面日志，同时写文件。
    fn log(&mut self, message: &str) {
        let line = format!("{}  {}", chrono::Local::now().format("%H:%M:%S"), message); // 时间戳
        self.logs.push(line);                       // 界面日志
        if self.logs.len() > 50 {
            self.logs.remove(0);                    // 只留最近 50 条
        }
        settings::log_line(message);                // 写文件
    }

    // ---------------------------------------------------------------------
    // 文件与图片
    // ---------------------------------------------------------------------

    /// 把文件加入列表并刷新缩略图。
    fn add_files(&mut self, ctx: &egui::Context, paths: Vec<String>) {
        for path in paths {
            if !is_image(&path) {
                continue;                           // 只认图片
            }
            if !self.files.contains(&path) {
                self.files.push(path.clone());      // 加入
                self.settings.add_recent(&path);    // 最近文件
            }
        }
        self.ensure_thumbs(ctx);                    // 补缩略图
        if self.source.is_none() && !self.files.is_empty() {
            self.open_index(ctx, 0);                // 首次自动打开
        }
    }

    /// 打开指定文件（加入列表并显示）。
    fn open_path(&mut self, ctx: &egui::Context, path: &str) {
        if !self.files.iter().any(|p| p == path) {
            self.files.push(path.to_string());      // 加入
        }
        self.settings.add_recent(path);             // 最近
        self.ensure_thumbs(ctx);
        if let Some(idx) = self.files.iter().position(|p| p == path) {
            self.open_index(ctx, idx);              // 打开
        }
    }

    /// 打开列表中的第 index 张。
    fn open_index(&mut self, ctx: &egui::Context, index: usize) {
        if index >= self.files.len() {
            return;                                 // 越界
        }
        let path = self.files[index].clone();       // 路径
        self.status = format!("正在读取 {} …", file_name(&path)); // 状态
        match XuImage::from_file(&path) {
            Ok(src) => {
                self.preview_source = Some(src.fit_preview(self.settings.preview_edge)); // 预览
                self.source = Some(src);            // 原图
                self.index = index as i32;          // 索引
                self.exif_text = read_exif(&path);  // EXIF
                self.face_rect = RectI::default();  // 清人脸
                self.rendered = None;               // 清旧渲染
                self.current_texture = None;        // 清纹理
                self.last_render_key.clear();       // 清缓存键
                self.viewer.fit_pending = true;     // 请求适应窗口
                if let Some(preview) = &self.preview_source {
                    self.original_texture = Some(make_texture(ctx, "original", preview)); // 原图纹理
                }
                self.ensure_thumbs(ctx);            // 缩略图
                self.schedule_render();             // 渲染
                self.refresh_info();                // 信息
                self.status = format!("已打开 {}（{}×{}）", file_name(&path),
                    self.source.as_ref().map(|s| s.width).unwrap_or(0),
                    self.source.as_ref().map(|s| s.height).unwrap_or(0)); // 状态
                self.log(&format!("打开 {}", path)); // 日志
            }
            Err(err) => {
                self.notice = Some(format!("打开失败：{}\n\n提示：若为 RAW 文件，程序会尝试提取内嵌 JPEG 预览；失败则请先导出为 DNG/TIFF。", err));
                self.log(&format!("打开失败 {}：{}", path, err));
            }
        }
    }

    /// 补齐缩略图与纹理；只在文件变化时调用，避免每帧读盘。
    fn ensure_thumbs(&mut self, ctx: &egui::Context) {
        while self.thumbs.len() < self.files.len() {
            self.thumbs.push(None);                 // 对齐长度
            self.thumb_textures.push(None);
        }
        for i in 0..self.files.len() {
            if self.thumbs[i].is_none() {
                // 读图失败就给一个 10×10 占位，界面不会崩。
                self.thumbs[i] = XuImage::from_file(&self.files[i]).ok().map(|img| img.fit_preview(140));
            }
            if self.thumb_textures[i].is_none() {
                if let Some(thumb) = &self.thumbs[i] {
                    self.thumb_textures[i] = Some(make_texture(ctx, &format!("thumb{}", i), thumb));
                }
            }
        }
    }

    /// 从剪贴板粘贴图片。
    fn paste_clipboard(&mut self, ctx: &egui::Context) {
        match arboard::Clipboard::new().and_then(|mut c| c.get_image()) {
            Ok(img) => {
                // arboard 给的是 RGBA8，直接转容器。
                let xu = XuImage::from_rgba8(img.width as u32, img.height as u32, &img.bytes);
                let thumb = xu.fit_preview(140);    // 剪贴板也要有缩略图
                self.preview_source = Some(xu.fit_preview(self.settings.preview_edge));
                self.source = Some(xu);
                self.files.push("clipboard.png".into()); // 占位文件名
                self.thumbs.push(Some(thumb));
                self.thumb_textures.push(None);
                self.index = self.files.len() as i32 - 1;
                self.rendered = None;
                self.current_texture = None;
                self.last_render_key.clear();
                self.viewer.fit_pending = true;
                if let Some(preview) = &self.preview_source {
                    self.original_texture = Some(make_texture(ctx, "original", preview));
                }
                self.ensure_thumbs(ctx);
                self.schedule_render();
                self.refresh_info();
                self.status = "已从剪贴板粘贴图片".into();
                self.log("剪贴板粘贴");
            }
            Err(err) => {
                self.notice = Some(format!("剪贴板里没有可用的图片：{}", err));
            }
        }
    }

    /// 刷新右侧信息文本。
    fn refresh_info(&mut self) {
        let Some(src) = &self.source else {
            self.info_text = "未打开图片".into();
            return;
        };
        let preview = self.preview_source.as_ref(); // 预览
        let avg = preview.map(|p| crate::image_ops::average_color(p)).unwrap_or(0); // 平均色
        let film_name = crate::film::find_film(&self.params.film_stock).map(|f| f.name_zh.to_string()).unwrap_or_else(|| "无".into()); // 胶片
        let paper_name = crate::film::find_print(&self.params.print_stock).map(|f| f.name_zh.to_string()).unwrap_or_else(|| "无".into()); // 相纸
        let face = if self.face_rect.is_empty() { "未检测".to_string() } else {
            format!("{},{} {}×{}", self.face_rect.x, self.face_rect.y, self.face_rect.w, self.face_rect.h)
        };                                          // 人脸
        let name = self.files.get(self.index.max(0) as usize).map(|p| file_name(p)).unwrap_or_default(); // 文件名
        let mut text = format!(
            "文件：{}\n尺寸：{} × {}\n预览：{} × {}\n平均色：R{} G{} B{}\n胶片：{}\n相纸：{}\n人脸：{}\n索引：{} / {}",
            name, src.width, src.height,
            preview.map(|p| p.width).unwrap_or(0), preview.map(|p| p.height).unwrap_or(0),
            r(avg), g(avg), b(avg), film_name, paper_name, face,
            self.index + 1, self.files.len()
        );
        if !self.exif_text.is_empty() {
            text.push_str("\n\nEXIF：\n");          // EXIF 段
            text.push_str(&self.exif_text);
        }
        text.push_str("\n\n最近日志：\n");           // 日志段
        for line in self.logs.iter().rev().take(6) {
            text.push_str(line);
            text.push('\n');
        }
        self.info_text = text;                      // 保存
    }

    // ---------------------------------------------------------------------
    // 渲染
    // ---------------------------------------------------------------------

    /// 真正渲染预览；由 update 在防抖结束后调用。
    fn render_now(&mut self, ctx: &egui::Context) {
        let Some(src) = self.preview_source.clone() else { return; }; // 无图
        let key = self.params.cache_key(true, src.width, src.height); // 缓存键
        if key == self.last_render_key && self.current_texture.is_some() {
            self.render_dirty = false;
            return;                                 // 参数没变，跳过
        }
        let p = self.params.clone();                // 参数快照
        let result = {
            let tr = &self.text_renderer;           // 字体
            if let Some(pool) = &self.pool {
                pool.install(|| engine::render_pipeline(&src, &p, tr)) // 线程池渲染
            } else {
                engine::render_pipeline(&src, &p, tr)
            }
        };
        self.histogram = engine::compute_histogram(&result.image); // 直方图
        self.current_texture = Some(make_texture(ctx, "current", &result.image)); // 纹理
        self.rendered = Some(result.image);         // 保存渲染图（吸管取样）
        self.render_ms = result.elapsed_ms;         // 耗时
        self.face_rect = result.face;               // 人脸
        self.last_render_key = key;                 // 缓存键
        self.render_dirty = false;                  // 清除标记
        let threads = self.pool.as_ref().map(|p| p.current_num_threads())
            .unwrap_or_else(rayon::current_num_threads); // 线程数
        let (w, h) = self.rendered.as_ref().map(|i| (i.width, i.height)).unwrap_or((0, 0));
        self.status = format!("渲染 {:.0} ms · 预览 {}×{} · 线程 {}", self.render_ms, w, h, threads); // 状态
        self.refresh_info();                        // 信息
    }

    // ---------------------------------------------------------------------
    // 工具
    // ---------------------------------------------------------------------

    /// 灰世界自动白平衡：把三通道增益折算成 shift。
    fn auto_white_balance(&mut self) {
        let Some(preview) = &self.preview_source else {
            self.status = "请先打开图片".into();
            return;
        };
        let (gr, gg, gb) = crate::image_ops::estimate_gray_world(preview); // 估计
        self.before_change();
        self.params.wb_enabled = true;
        self.params.wb_shift_r = clamp(gr.ln() * 100.0, -100.0, 100.0); // 红
        self.params.wb_shift_g = clamp(gg.ln() * 100.0, -100.0, 100.0); // 绿
        self.params.wb_shift_b = clamp(gb.ln() * 100.0, -100.0, 100.0); // 蓝
        self.schedule_render();
        self.status = format!("自动白平衡：增益 R{:.2} G{:.2} B{:.2}", gr, gg, gb);
    }

    /// 自动曝光：按中位亮度给 EV。
    fn auto_exposure(&mut self) {
        let Some(preview) = &self.preview_source else {
            self.status = "请先打开图片".into();
            return;
        };
        let ev = crate::image_ops::estimate_auto_exposure_ev(preview); // 估计
        self.before_change();
        self.params.exposure = clamp(self.params.exposure + ev, -5.0, 5.0); // 叠加
        self.schedule_render();
        self.status = format!("自动曝光：{:.2} EV", ev);
    }

    /// 吸管取样白平衡。
    fn apply_pick_color(&mut self, color: Color32) {
        if color.r() as i32 + color.g() as i32 + (color.b() as i32) < 30 {
            self.status = "取样过暗，换一个中性区域".into();
            return;
        }
        let target = (color.r() as f64 + color.g() as f64 + color.b() as f64) / 3.0; // 目标灰
        self.before_change();
        self.params.wb_enabled = true;
        self.params.wb_shift_r = clamp((target / (color.r() as f64).max(1.0)).ln() * 100.0, -100.0, 100.0);
        self.params.wb_shift_g = clamp((target / (color.g() as f64).max(1.0)).ln() * 100.0, -100.0, 100.0);
        self.params.wb_shift_b = clamp((target / (color.b() as f64).max(1.0)).ln() * 100.0, -100.0, 100.0);
        self.schedule_render();
        self.status = format!("吸管白平衡：取样 RGB({},{},{})", color.r(), color.g(), color.b());
    }

    /// 人脸定位。
    fn detect_face(&mut self) {
        let Some(preview) = &self.preview_source else {
            self.status = "请先打开图片".into();
            return;
        };
        let rect = engine::detect_largest_face(preview); // 检测
        self.face_rect = rect;
        self.refresh_info();
        self.status = if rect.is_empty() {
            "未检测到可信人脸区域".into()
        } else {
            format!("人脸区域：{}×{} @ {},{}", rect.w, rect.h, rect.x, rect.y)
        };
    }

    /// 前后对比开关。
    fn toggle_compare(&mut self) {
        self.viewer.compare = !self.viewer.compare;
        self.status = if self.viewer.compare { "对比模式：左原图 / 右效果".into() } else { "普通模式".into() };
    }

    /// 吸管模式开关。
    fn toggle_pick(&mut self) {
        self.viewer.pick = !self.viewer.pick;
        self.status = if self.viewer.pick { "吸管模式：点击画面中性灰区域".into() } else { "普通模式".into() };
    }

    /// 全屏切换。
    fn toggle_fullscreen(&mut self, ctx: &egui::Context) {
        self.viewer.fullscreen = !self.viewer.fullscreen;
        ctx.send_viewport_cmd(egui::ViewportCommand::Fullscreen(self.viewer.fullscreen)); // 发送命令
    }

    /// 重新生成预览源（设置里的预览长边改变时）。
    fn rebuild_preview(&mut self, ctx: &egui::Context) {
        if let Some(src) = &self.source {
            let preview = src.fit_preview(self.settings.preview_edge);
            self.original_texture = Some(make_texture(ctx, "original", &preview)); // 更新原图纹理
            self.preview_source = Some(preview);
            self.current_texture = None;
            self.last_render_key.clear();
            self.viewer.fit_pending = true;
            self.schedule_render();
        }
    }

    /// 保存（false=覆盖当前，true=另存为）。
    fn save_image(&mut self, save_as: bool) {
        let Some(_) = &self.source else {
            self.notice = Some("请先打开图片。".into());
            return;
        };
        let current = self.files.get(self.index.max(0) as usize).cloned().unwrap_or_default();
        let path = if save_as || current == "clipboard.png" {
            let Some(p) = rfd::FileDialog::new()
                .add_filter("JPEG", &["jpg", "jpeg"])
                .add_filter("PNG", &["png"])
                .add_filter("BMP", &["bmp"])
                .add_filter("TIFF", &["tif", "tiff"])
                .set_file_name("xu_export.jpg")
                .save_file() else { return; };       // 用户取消
            p.to_string_lossy().to_string()
        } else {
            let p = std::path::Path::new(&current);
            let dir = p.parent().map(|d| d.to_path_buf()).unwrap_or_default();
            let stem = p.file_stem().and_then(|s| s.to_str()).unwrap_or("image");
            dir.join(format!("{}_xu.jpg", stem)).to_string_lossy().to_string()
        };
        self.save_full_to(&path, None);             // 全尺寸渲染并保存
    }

    /// 全尺寸渲染并保存到指定路径；format 为 None 时按扩展名。
    fn save_full_to(&mut self, path: &str, format: Option<&str>) {
        let Some(src) = self.source.clone() else { return; };
        let p = self.params.clone();
        let tr = &self.text_renderer;
        let result = if let Some(pool) = &self.pool {
            pool.install(|| engine::render_pipeline(&src, &p, tr))
        } else {
            engine::render_pipeline(&src, &p, tr)
        };
        let fmt = format.map(|s| s.to_string()).unwrap_or_else(|| {
            std::path::Path::new(path).extension().and_then(|e| e.to_str()).unwrap_or("png").to_lowercase()
        });                                          // 格式
        let save_result = if fmt == "tif" || fmt == "tiff" {
            engine::save_tiff16(&result.image, path) // 16 位 TIFF
        } else {
            result.image.save(path, &fmt, p.export_quality) // 常规
        };
        match save_result {
            Ok(()) => {
                self.status = format!("已保存 {}", path);
                self.log(&format!("保存 {}", path));
            }
            Err(err) => {
                self.notice = Some(format!("保存失败：{}", err));
                self.log(&format!("保存失败 {}：{}", path, err));
            }
        }
    }

    /// 打开导出对话框。
    fn open_export_dialog(&mut self) {
        let Some(_) = &self.source else {
            self.notice = Some("请先打开图片。".into());
            return;
        };
        let dir = if self.settings.export_dir.is_empty() {
            pictures_dir()
        } else {
            self.settings.export_dir.clone()
        };
        let current = self.files.get(self.index.max(0) as usize).cloned().unwrap_or_else(|| "image.jpg".into());
        let base = engine::build_export_file_name(&self.params.export_file_name_pattern, &current, &self.params, 1);
        let base = if base.trim().is_empty() { "image".into() } else { base };
        let fmt = self.params.export_format.clone();
        let path = std::path::Path::new(&dir).join(format!("{}.{}", base, fmt)).to_string_lossy().to_string();
        self.export_dlg = Some(ExportDialog {
            path,
            format: fmt,
            quality: self.params.export_quality,
            sixteen: false,
            resize: false,
            width: 0,
            height: 0,
            keep: true,
            export_lut: false,
            lut_path: std::path::Path::new(&dir).join(format!("{}.cube", base)).to_string_lossy().to_string(),
        });
    }

    /// 执行导出。
    fn run_export(&mut self, dlg: ExportDialog) {
        let Some(src) = self.source.clone() else { return; };
        let mut p = self.params.clone();            // 快照
        if dlg.resize {
            p.resize_enabled = true;
            p.resize_width = dlg.width;
            p.resize_height = dlg.height;
            p.resize_keep_aspect = dlg.keep;
        }
        let tr = &self.text_renderer;
        let result = if let Some(pool) = &self.pool {
            pool.install(|| engine::render_pipeline(&src, &p, tr))
        } else {
            engine::render_pipeline(&src, &p, tr)
        };
        let save_result = if dlg.sixteen {
            engine::save_tiff16(&result.image, &dlg.path) // 16 位 TIFF
        } else {
            result.image.save(&dlg.path, &dlg.format, dlg.quality)
        };
        match save_result {
            Ok(()) => {
                if let Some(parent) = std::path::Path::new(&dlg.path).parent() {
                    self.settings.export_dir = parent.to_string_lossy().to_string();
                }
                // 记住本次导出格式与质量，下次启动继续沿用。
                self.settings.export_format = dlg.format.clone();
                self.settings.export_quality = dlg.quality;
                self.settings.save();
                let mut msg = format!("导出完成：\n{}", dlg.path);
                if dlg.export_lut {
                    match engine::export_cube_lut(&p, &dlg.lut_path, 33, &self.text_renderer) {
                        Ok(()) => msg.push_str(&format!("\nLUT：{}", dlg.lut_path)),
                        Err(err) => msg.push_str(&format!("\nLUT 导出失败：{}", err)),
                    }
                }
                self.notice = Some(msg);
                self.status = format!("已导出 {}", dlg.path);
                self.log(&format!("导出 {}", dlg.path));
            }
            Err(err) => {
                self.notice = Some(format!("导出失败：{}", err));
                self.log(&format!("导出失败：{}", err));
            }
        }
    }

    /// 打开批处理对话框。
    fn open_batch(&mut self) {
        let dir = if self.settings.export_dir.is_empty() { pictures_dir() } else { self.settings.export_dir.clone() };
        let mut preset_names = vec!["（使用当前调整）".to_string()]; // 第一项
        preset_names.extend(presets::preset_names()); // 其余预设
        self.batch = Some(BatchDialog {
            files: Vec::new(),
            preset_names,
            preset_index: 0,
            output_dir: dir,
            format: self.params.export_format.clone(),
            quality: self.params.export_quality,
            progress: 0,
            total: 0,
            log: "加入文件后点“开始处理”".into(),
            errors: String::new(),
            running: false,
            rx: None,
        });
    }

    /// 启动批处理线程。
    fn start_batch(&mut self) {
        let Some(batch) = &mut self.batch else { return; };
        if batch.files.is_empty() {
            batch.log = "请先加入文件".into();
            return;
        }
        let params = if batch.preset_index > 0 {
            let name = batch.preset_names.get(batch.preset_index).cloned().unwrap_or_default();
            presets::by_name(&name).unwrap_or_else(|| self.params.clone()) // 套预设
        } else {
            self.params.clone()                     // 当前调整
        };
        let files = batch.files.clone();            // 待处理
        let total = files.len();
        let dir = batch.output_dir.clone();
        let format = batch.format.clone();
        let quality = batch.quality;
        let (tx, rx) = mpsc::channel::<BatchMsg>(); // 通道
        batch.rx = Some(rx);
        batch.running = true;
        batch.progress = 0;
        batch.total = total;
        self.log(&format!("批量开始：{} 张 → {}", total, dir));
        let _ = std::fs::create_dir_all(&dir);      // 确保目录存在
        std::thread::spawn(move || {
            use std::sync::mpsc::Sender;
            let tx: Sender<BatchMsg> = tx;          // 发送端
            let tr = TextRenderer::load("Microsoft YaHei"); // 子线程自带字体
            for (i, file) in files.iter().enumerate() {
                let _ = tx.send(BatchMsg::Status(i, total, format!("处理 {} …", file_name(file)))); // 进度
                match XuImage::from_file(file) {
                    Ok(src) => {
                        let out = engine::render_pipeline(&src, &params, &tr).image; // 渲染
                        let name = engine::build_export_file_name(&params.export_file_name_pattern, file, &params, (i + 1) as i32);
                        let path = std::path::Path::new(&dir).join(format!("{}.{}", name, format)); // 路径
                        let path_str = path.to_string_lossy().to_string();
                        if format == "tif" || format == "tiff" {
                            if let Err(err) = engine::save_tiff16(&out, &path_str) {
                                let _ = tx.send(BatchMsg::Status(i, total, format!("失败 {}：{}", file_name(file), err)));
                            }
                        } else if let Err(err) = out.save(&path_str, &format, quality) {
                            let _ = tx.send(BatchMsg::Status(i, total, format!("失败 {}：{}", file_name(file), err)));
                        }
                    }
                    Err(err) => {
                        let _ = tx.send(BatchMsg::Status(i, total, format!("失败 {}：{}", file_name(file), err)));
                    }
                }
                let _ = tx.send(BatchMsg::Status(i + 1, total, format!("已完成 {}/{}", i + 1, total)));
            }
            let _ = tx.send(BatchMsg::Done(format!("批量完成：共 {} 张，输出到 {}", total, dir))); // 完成
        });
    }

    /// 轮询批处理消息。
    fn poll_batch(&mut self) {
        let mut done: Option<String> = None;
        if let Some(batch) = &mut self.batch {
            if let Some(rx) = &batch.rx {
                while let Ok(msg) = rx.try_recv() {
                    match msg {
                        BatchMsg::Status(p, total, text) => {
                            batch.progress = p;
                            batch.total = total;
                            if text.starts_with("失败") {
                                // 失败信息单独累计，避免被后续进度覆盖。
                                if !batch.errors.is_empty() {
                                    batch.errors.push('\n');
                                }
                                batch.errors.push_str(&text);
                            } else {
                                batch.log = text;
                            }
                        }
                        BatchMsg::Done(text) => {
                            batch.log = text.clone();
                            batch.running = false;
                            done = Some(text);
                        }
                    }
                }
            }
        }
        if let Some(text) = done {
            if let Some(batch) = &mut self.batch {
                batch.rx = None;                    // 关闭通道
            }
            self.log(&text);
            self.status = text;
        }
    }

    /// 保存当前参数为预设。
    fn save_preset(&mut self, name: &str) {
        if name.trim().is_empty() {
            self.notice = Some("预设名称不能为空。".into());
            return;
        }
        match presets::save(name, &self.params) {
            Ok(()) => {
                self.preset_names = presets::preset_names();
                self.status = format!("已保存预设：{}", name);
                self.log(&format!("保存预设 {}", name));
            }
            Err(err) => self.notice = Some(format!("保存失败：{}", err)),
        }
    }

    /// 套用预设。
    fn apply_preset(&mut self, name: &str) {
        if let Some(mut p) = presets::by_name(name) {
            self.before_change();
            // 保留水印设置，避免套预设把用户水印弄丢（与 C# 版一致）。
            p.wm_enabled = self.params.wm_enabled;
            p.wm_text = self.params.wm_text.clone();
            self.params = p;
            self.schedule_render();
            self.refresh_info();
            self.status = format!("已套用预设：{}", name);
        } else {
            self.notice = Some(format!("找不到预设：{}", name));
        }
    }

    // ---------------------------------------------------------------------
    // 快捷键与拖放
    // ---------------------------------------------------------------------

    /// 处理拖放：egui 在每帧的 raw input 里给出 dropped_files。
    fn handle_drag_drop(&mut self, ctx: &egui::Context) {
        let dropped: Vec<String> = ctx.input(|i| {
            i.raw.dropped_files.iter()
                .filter_map(|f| f.path.as_ref().map(|p| p.to_string_lossy().to_string()))
                .collect()
        });
        self.drag_hover = ctx.input(|i| !i.raw.hovered_files.is_empty()); // 是否悬停
        if !dropped.is_empty() {
            self.add_files(ctx, dropped);           // 加入
        }
    }

    /// 处理快捷键；有输入框获得焦点时不抢键。
    fn handle_shortcuts(&mut self, ctx: &egui::Context) {
        if ctx.wants_keyboard_input() {
            return;                                 // 正在输入文字
        }
        let (ctrl, alt) = ctx.input(|i| (i.modifiers.ctrl, i.modifiers.alt)); // 修饰键
        let key = |k: egui::Key| ctx.input(|i| i.key_pressed(k)); // 按键查询
        if ctrl && key(egui::Key::O) {
            self.open_file_dialog(ctx);             // 打开
        } else if ctrl && key(egui::Key::S) {
            self.save_image(false);                 // 保存
        } else if ctrl && key(egui::Key::E) {
            self.open_export_dialog();              // 导出
        } else if ctrl && key(egui::Key::B) {
            self.open_batch();                      // 批处理
        } else if ctrl && key(egui::Key::Z) {
            self.undo();                            // 撤销
        } else if ctrl && key(egui::Key::Y) {
            self.redo();                            // 重做
        } else if ctrl && key(egui::Key::Num0) {
            self.viewer.fit_pending = true;         // 适应窗口
        } else if ctrl && key(egui::Key::Num1) {
            self.viewer.zoom = 1.0;                 // 100%
            self.viewer.offset = Vec2::ZERO;
        } else if ctrl && (key(egui::Key::Plus) || key(egui::Key::Equals)) {
            self.viewer.zoom = (self.viewer.zoom * 1.2).min(40.0); // 放大
        } else if ctrl && key(egui::Key::Minus) {
            self.viewer.zoom = (self.viewer.zoom / 1.2).max(0.03); // 缩小
        } else if ctrl && key(egui::Key::Comma) {
            self.settings_edit = Some(self.settings.clone()); // 首选项
        } else if ctrl && alt && key(egui::Key::C) {
            self.copy_settings();                   // 复制设置
        } else if ctrl && alt && key(egui::Key::V) {
            self.paste_settings();                  // 粘贴设置
        } else if key(egui::Key::F11) {
            self.toggle_fullscreen(ctx);            // 全屏
        } else if key(egui::Key::Backslash) {
            self.toggle_compare();                  // 对比
        } else if key(egui::Key::W) {
            self.toggle_pick();                     // 吸管
        } else if key(egui::Key::F) {
            self.detect_face();                     // 人脸
        } else if key(egui::Key::ArrowLeft) {
            if self.index > 0 {
                self.open_index(ctx, (self.index - 1) as usize); // 上一张
            }
        } else if key(egui::Key::ArrowRight) {
            if self.index >= 0 && (self.index as usize) + 1 < self.files.len() {
                self.open_index(ctx, (self.index + 1) as usize); // 下一张
            }
        }
        // F11 在 egui 里是功能键，单独处理；Ctrl+0/1 上面已覆盖。
    }

    /// 打开文件对话框。
    fn open_file_dialog(&mut self, ctx: &egui::Context) {
        if let Some(paths) = rfd::FileDialog::new()
            .add_filter("图片", &["jpg", "jpeg", "png", "bmp", "tif", "tiff", "gif", "ico", "webp", "tga", "pnm",
                                  "arw", "nef", "dng", "cr2", "cr3", "raf", "orf", "rw2", "pef"])
            .pick_files() {
            let list: Vec<String> = paths.into_iter().map(|p| p.to_string_lossy().to_string()).collect(); // 转字符串
            self.add_files(ctx, list);              // 加入
        }
    }

    /// 打开文件夹里所有图片。
    fn open_folder_dialog(&mut self, ctx: &egui::Context) {
        if let Some(dir) = rfd::FileDialog::new().pick_folder() {
            let mut list: Vec<String> = Vec::new();
            if let Ok(entries) = std::fs::read_dir(dir) {
                for entry in entries.flatten() {
                    let path = entry.path();
                    if path.is_file() {
                        let s = path.to_string_lossy().to_string();
                        if is_image(&s) {
                            list.push(s);           // 只取图片
                        }
                    }
                }
            }
            list.sort();                            // 排序，顺序稳定
            self.add_files(ctx, list);
        }
    }
}

/// 完整路径转文件名。
fn file_name(path: &str) -> String {
    // 取出最后一段路径；拿不到就原样返回，宁丑勿崩。
    std::path::Path::new(path).file_name().and_then(|s| s.to_str()).unwrap_or(path).to_string()
}

/// 判断常见图片扩展名（含 RAW）。
fn is_image(path: &str) -> bool {
    // 扩展名统一小写，避免 .JPG / .Jpg 漏判。
    let ext = std::path::Path::new(path).extension().and_then(|e| e.to_str()).unwrap_or("").to_lowercase();
    matches!(ext.as_str(),
        "jpg" | "jpeg" | "png" | "bmp" | "tif" | "tiff" | "gif" | "ico" | "webp" | "tga" | "pnm"
        | "arw" | "nef" | "dng" | "cr2" | "cr3" | "raf" | "orf" | "rw2" | "pef")
}

/// 默认图片目录。
fn pictures_dir() -> String {
    // 用户主目录下的 Pictures；环境变量缺失时退到当前目录。
    let home = std::env::var("USERPROFILE").unwrap_or_else(|_| ".".into());
    std::path::Path::new(&home).join("Pictures").to_string_lossy().to_string()
}

/// 建线程池：0 表示走 rayon 全局池。
fn build_pool(threads: i32) -> Option<rayon::ThreadPool> {
    if threads > 0 {
        rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().ok() // 自定义
    } else {
        None                                    // 全局
    }
}

/// 安装中文字体：egui 默认字体没有 CJK，必须从系统目录借一套。
fn install_fonts(ctx: &egui::Context) {
    for path in ["C:\\Windows\\Fonts\\simhei.ttf", "C:\\Windows\\Fonts\\Deng.ttf", "C:\\Windows\\Fonts\\simkai.ttf"] {
        if let Ok(bytes) = std::fs::read(path) {
            let mut fonts = egui::FontDefinitions::default(); // 默认字体表
            fonts.font_data.insert("xu_cjk".to_owned(), std::sync::Arc::new(egui::FontData::from_owned(bytes))); // 插入
            fonts.families.entry(egui::FontFamily::Proportional).or_default().insert(0, "xu_cjk".to_owned()); // 比例字体优先
            fonts.families.entry(egui::FontFamily::Monospace).or_default().push("xu_cjk".to_owned()); // 等宽兜底
            ctx.set_fonts(fonts);                   // 应用
            return;
        }
    }
}

// =============================================================================
// eframe::App 实现：所有面板与对话框都在这里
// =============================================================================
impl eframe::App for App {
    /// 每帧入口。
    fn update(&mut self, ctx: &egui::Context, _frame: &mut eframe::Frame) {
        // 记录窗口尺寸，退出时持久化。
        if let Some(rect) = ctx.input(|i| i.viewport().inner_rect) {
            self.settings.window_width = rect.width();
            self.settings.window_height = rect.height();
        }
        // 启动文件延迟到第一帧打开（此时 ctx 可用）。
        if let Some(path) = self.pending_initial.take() {
            self.open_path(ctx, &path);
        }
        self.handle_drag_drop(ctx);                 // 拖放
        self.handle_shortcuts(ctx);                 // 快捷键
        self.poll_batch();                          // 批处理消息

        // 顶部菜单。
        egui::TopBottomPanel::top("menu_bar").show(ctx, |ui| {
            ui.horizontal(|ui| {
                ui.menu_button("文件", |ui| {
                    if ui.button("打开图片… (Ctrl+O)").clicked() { ui.close_menu(); self.open_file_dialog(ctx); }
                    if ui.button("打开文件夹…").clicked() { ui.close_menu(); self.open_folder_dialog(ctx); }
                    if ui.button("从剪贴板粘贴").clicked() { ui.close_menu(); self.paste_clipboard(ctx); }
                    ui.separator();
                    if ui.button("保存 (Ctrl+S)").clicked() { ui.close_menu(); self.save_image(false); }
                    if ui.button("另存为…").clicked() { ui.close_menu(); self.save_image(true); }
                    if ui.button("导出… (Ctrl+E)").clicked() { ui.close_menu(); self.open_export_dialog(); }
                    if ui.button("批处理… (Ctrl+B)").clicked() { ui.close_menu(); self.open_batch(); }
                    ui.separator();
                    if ui.button("退出").clicked() { ctx.send_viewport_cmd(egui::ViewportCommand::Close); }
                });
                ui.menu_button("编辑", |ui| {
                    if ui.button("撤销 (Ctrl+Z)").clicked() { ui.close_menu(); self.undo(); }
                    if ui.button("重做 (Ctrl+Y)").clicked() { ui.close_menu(); self.redo(); }
                    if ui.button("复制设置 (Ctrl+Alt+C)").clicked() { ui.close_menu(); self.copy_settings(); }
                    if ui.button("粘贴设置 (Ctrl+Alt+V)").clicked() { ui.close_menu(); self.paste_settings(); }
                    if ui.button("重置全部").clicked() { ui.close_menu(); self.reset_all(); }
                });
                ui.menu_button("视图", |ui| {
                    if ui.button("适应窗口 (Ctrl+0)").clicked() { ui.close_menu(); self.viewer.fit_pending = true; }
                    if ui.button("100% (Ctrl+1)").clicked() { ui.close_menu(); self.viewer.zoom = 1.0; self.viewer.offset = Vec2::ZERO; }
                    if ui.button("前后对比 (\\)").clicked() { ui.close_menu(); self.toggle_compare(); }
                    if ui.button("全屏 (F11)").clicked() { ui.close_menu(); self.toggle_fullscreen(ctx); }
                });
                ui.menu_button("工具", |ui| {
                    if ui.button("自动白平衡").clicked() { ui.close_menu(); self.auto_white_balance(); }
                    if ui.button("自动曝光").clicked() { ui.close_menu(); self.auto_exposure(); }
                    if ui.button("人脸定位 (F)").clicked() { ui.close_menu(); self.detect_face(); }
                    if ui.button("首选项… (Ctrl+,)").clicked() { ui.close_menu(); self.settings_edit = Some(self.settings.clone()); }
                });
                ui.menu_button("帮助", |ui| {
                    if ui.button("快捷键").clicked() { ui.close_menu(); self.notice = Some(
                        "Ctrl+O 打开 / Ctrl+S 保存 / Ctrl+E 导出 / Ctrl+B 批处理\nCtrl+Z 撤销 / Ctrl+Y 重做 / \\ 对比 / W 吸管 / F 人脸\nCtrl+0 适应 / Ctrl+1 100% / Ctrl++ 放大 / Ctrl+- 缩小\n← → 上一张/下一张 / F11 全屏 / Ctrl+, 首选项".into()); }
                    if ui.button("关于").clicked() { ui.close_menu(); self.show_about = true; }
                });
            });
        });

        // 工具栏。
        egui::TopBottomPanel::top("toolbar").show(ctx, |ui| {
            ui.horizontal_wrapped(|ui| {
                if ui.button("打开").clicked() { self.open_file_dialog(ctx); }
                if ui.button("保存").clicked() { self.save_image(false); }
                if ui.button("导出").clicked() { self.open_export_dialog(); }
                if ui.button("批处理").clicked() { self.open_batch(); }
                ui.separator();
                if ui.button("撤销").clicked() { self.undo(); }
                if ui.button("重做").clicked() { self.redo(); }
                ui.separator();
                if ui.button("对比").clicked() { self.toggle_compare(); }
                if ui.button("适应").clicked() { self.viewer.fit_pending = true; }
                if ui.button("100%").clicked() { self.viewer.zoom = 1.0; self.viewer.offset = Vec2::ZERO; }
                if ui.button("吸管").clicked() { self.toggle_pick(); }
                if ui.button("人脸").clicked() { self.detect_face(); }
                ui.separator();
                ui.label("主题");
                let mut idx = self.theme_index.clamp(0, 7) as usize;
                let names: Vec<&str> = theme::THEMES.iter().map(|t| t.name).collect(); // 主题名
                egui::ComboBox::from_id_salt("theme_combo")
                    .selected_text(names[idx])
                    .width(130.0)
                    .show_ui(ui, |ui| {
                        for (i, name) in names.iter().enumerate() {
                            if ui.selectable_label(idx == i, *name).clicked() {
                                idx = i;            // 选中
                                self.theme_index = i as i32;
                                self.settings.theme = i as i32;
                                self.settings.save(); // 持久化
                                theme::apply(ctx, i as i32, self.settings.glass_opacity); // 应用
                            }
                        }
                    });
                if ui.button("关于").clicked() { self.show_about = true; }
            });
        });

        // 状态栏。
        egui::TopBottomPanel::bottom("status_bar").show(ctx, |ui| {
            ui.horizontal(|ui| {
                ui.label(RichText::new(&self.status).size(11.5)); // 状态
                ui.separator();
                let (sw, sh) = self.source.as_ref().map(|s| (s.width, s.height)).unwrap_or((0, 0));
                ui.label(RichText::new(format!("源 {}×{}", sw, sh)).size(11.0)); // 源尺寸
                ui.label(RichText::new(format!("缩放 {:.0}%", self.viewer.zoom * 100.0)).size(11.0)); // 缩放
                let threads = self.pool.as_ref().map(|p| p.current_num_threads())
                    .unwrap_or_else(rayon::current_num_threads);
                ui.label(RichText::new(format!("线程 {}", threads)).size(11.0)); // 线程
                ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                    ui.label(RichText::new(format!("XuVision Studio · Rust · 徐某")).size(11.0).weak());
                });
            });
        });

        // 左侧 10 页签。
        egui::SidePanel::left("left_panel").exact_width(348.0).resizable(false).show(ctx, |ui| {
            self.ui_left(ui);
        });

        // 右侧直方图/曲线/信息。
        egui::SidePanel::right("right_panel").exact_width(310.0).resizable(false).show(ctx, |ui| {
            self.ui_right(ui, ctx);
        });

        // 中央查看器 + 胶片条。
        egui::CentralPanel::default().show(ctx, |ui| {
            self.ui_center(ui, ctx);
        });

        // 拖放悬停提示。
        if self.drag_hover {
            egui::Area::new(egui::Id::new("drag_overlay"))
                .anchor(Align2::CENTER_CENTER, [0.0, 0.0])
                .show(ctx, |ui| {
                    egui::Frame::popup(ui.style()).show(ui, |ui| {
                        ui.label(RichText::new("松开以打开图片").size(18.0).color(Color32::WHITE));
                    });
                });
        }

        // 对话框。
        self.ui_dialogs(ctx);

        // 防抖渲染：参数停止变化 110ms 后跑一次。
        if self.render_dirty && self.last_change.elapsed() >= Duration::from_millis(110) {
            self.render_now(ctx);
        }
        if self.render_dirty || self.batch.as_ref().map(|b| b.running).unwrap_or(false) {
            ctx.request_repaint_after(Duration::from_millis(50)); // 继续刷新
        }
    }

}

impl Drop for App {
    /// 析构时把设置落盘：主题、窗口、最近文件都靠它记住。
    fn drop(&mut self) {
        self.settings.save();                       // 最后保存一次
    }
}

impl App {
    // ---------------------------------------------------------------------
    // 左侧页签
    // ---------------------------------------------------------------------

    /// 左侧面板：两行页签 + 滚动内容。
    fn ui_left(&mut self, ui: &mut egui::Ui) {
        let tabs = ["导入", "快速", "胶片", "明暗", "颜色", "细节", "特效", "几何", "视觉", "预设"]; // 10 个
        ui.horizontal_wrapped(|ui| {
            for (i, name) in tabs.iter().enumerate() {
                if ui.selectable_label(self.tab == i, RichText::new(*name).size(12.5)).clicked() {
                    self.tab = i;                   // 切换
                }
            }
        });
        ui.separator();
        egui::ScrollArea::vertical().auto_shrink([false, false]).show(ui, |ui| {
            match self.tab {
                0 => self.tab_import(ui),
                1 => self.tab_quick(ui),
                2 => self.tab_film(ui),
                3 => self.tab_tone(ui),
                4 => self.tab_color(ui),
                5 => self.tab_detail(ui),
                6 => self.tab_effects(ui),
                7 => self.tab_geometry(ui),
                8 => self.tab_cv(ui),
                _ => self.tab_preset(ui),
            }
        });
    }

    /// 导入页。
    fn tab_import(&mut self, ui: &mut egui::Ui) {
        header(ui, "文件与导入");
        if ui.add_sized([300.0, 26.0], egui::Button::new("打开图片…")).clicked() {
            self.open_file_dialog(ui.ctx());
        }
        if ui.add_sized([300.0, 26.0], egui::Button::new("打开文件夹…")).clicked() {
            self.open_folder_dialog(ui.ctx());
        }
        if ui.add_sized([300.0, 26.0], egui::Button::new("从剪贴板粘贴")).clicked() {
            self.paste_clipboard(ui.ctx());
        }
        header(ui, "最近文件");
        let recent = self.settings.recent.clone();  // 克隆避免借用冲突
        let mut open_recent: Option<String> = None;
        egui::ScrollArea::vertical().max_height(190.0).show(ui, |ui| {
            for r in &recent {
                if ui.add_sized([300.0, 20.0], egui::Button::new(RichText::new(file_name(r)).size(11.5)))
                    .on_hover_text(r).clicked() {
                    open_recent = Some(r.clone());  // 记录
                }
            }
        });
        if let Some(path) = open_recent {
            self.open_path(ui.ctx(), &path);        // 打开最近
        }
        header(ui, "当前图片信息");
        ui.label(RichText::new(&self.info_text).size(11.5));
    }

    /// 快速页。
    fn tab_quick(&mut self, ui: &mut egui::Ui) {
        header(ui, "一键工具");
        ui.horizontal(|ui| {
            if ui.button("自动白平衡").clicked() { self.auto_white_balance(); }
            if ui.button("自动曝光").clicked() { self.auto_exposure(); }
            if ui.button("重置全部").clicked() { self.reset_all(); }
        });
        header(ui, "基础影调");
        pslider!(self, ui, "曝光 EV", self.params.exposure, -5.0, 5.0, 2, 0.01);
        pslider!(self, ui, "对比度", self.params.contrast, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "高光", self.params.highlights, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "阴影", self.params.shadows, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "白色色阶", self.params.whites, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "黑色色阶", self.params.blacks, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "亮度", self.params.brightness, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "伽马", self.params.gamma, 0.1, 3.0, 2, 0.01);
        header(ui, "颜色与细节");
        pslider!(self, ui, "饱和度", self.params.saturation, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "自然饱和度", self.params.vibrance, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "清晰度", self.params.clarity, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "锐化", self.params.sharpen_amount, 0.0, 200.0, 0, 1.0);
        pslider!(self, ui, "亮度降噪", self.params.denoise_luma, 0.0, 100.0, 0, 1.0);
        pcheck!(self, ui, "启用暗角", self.params.vignette_enabled);
        pslider!(self, ui, "暗角强度", self.params.vignette_amount, -100.0, 100.0, 0, 1.0);
    }

    /// 胶片页。
    fn tab_film(&mut self, ui: &mut egui::Ui) {
        header(ui, "胶片与相纸");
        let films = crate::film::films();           // 胶片表
        let film_names: Vec<&str> = films.iter().map(|f| f.name_zh).collect(); // 名称
        let mut film_idx = films.iter().position(|f| f.id == self.params.film_stock).unwrap_or(0); // 当前
        if xu_combo(ui, "胶片", &film_names, &mut film_idx) {
            self.before_change();
            self.params.film_stock = films[film_idx].id.to_string(); // 写入 id
            self.schedule_render();
        }
        let prints = crate::film::prints();         // 相纸表
        let print_names: Vec<&str> = prints.iter().map(|f| f.name_zh).collect();
        let mut print_idx = prints.iter().position(|f| f.id == self.params.print_stock).unwrap_or(0);
        if xu_combo(ui, "相纸", &print_names, &mut print_idx) {
            self.before_change();
            self.params.print_stock = prints[print_idx].id.to_string();
            self.schedule_render();
        }
        pslider!(self, ui, "胶片强度", self.params.film_strength, 0.0, 1.0, 2, 0.01);
        pslider!(self, ui, "胶片曝光", self.params.film_exposure, -3.0, 3.0, 2, 0.01);
        pslider!(self, ui, "放大曝光", self.params.print_exposure, -3.0, 3.0, 2, 0.01);
        pslider!(self, ui, "黄滤镜", self.params.print_y, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "洋红滤镜", self.params.print_m, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "预闪", self.params.preflash, 0.0, 100.0, 0, 1.0);
        pcheck!(self, ui, "自动测光", self.params.auto_exposure);
        pcheck!(self, ui, "扩展动态范围 EDR", self.params.edr_enabled);
        header(ui, "颗粒");
        pcheck!(self, ui, "启用颗粒", self.params.grain_enabled);
        pslider!(self, ui, "颗粒强度", self.params.grain_amount, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "颗粒大小", self.params.grain_size, 0.5, 4.0, 1, 0.1);
        pslider!(self, ui, "颗粒粗糙度", self.params.grain_roughness, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "彩色颗粒", self.params.grain_color, 0.0, 100.0, 0, 1.0);
        header(ui, "空间效果");
        pcheck!(self, ui, "光晕 Halation", self.params.halation_enabled);
        pslider!(self, ui, "光晕强度", self.params.halation_amount, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "光晕范围", self.params.halation_scale, 0.2, 3.0, 2, 0.05);
        pslider!(self, ui, "高光保护", self.params.halation_protect, 0.0, 10.0, 1, 0.1);
        pcheck!(self, ui, "眩光 Glare", self.params.glare_enabled);
        pslider!(self, ui, "眩光强度", self.params.glare_amount, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "眩光阈值", self.params.glare_threshold, 0.0, 100.0, 0, 1.0);
        pcheck!(self, ui, "柔光镜 Diffusion", self.params.diffusion_enabled);
        {
            let names = ["黑柔", "白柔", "珠光"]; // 类型
            let mut idx = clamp_i32(self.params.diffusion_type, 0, 2) as usize;
            if xu_combo(ui, "柔光类型", &names, &mut idx) {
                self.before_change();
                self.params.diffusion_type = idx as i32;
                self.schedule_render();
            }
        }
        pslider!(self, ui, "柔光强度", self.params.diffusion_strength, 0.0, 100.0, 0, 1.0);
        pcheck!(self, ui, "对比遮罩", self.params.contrast_mask_enabled);
        pslider!(self, ui, "高光扩展", self.params.contrast_mask_highlights, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "阴影压缩", self.params.contrast_mask_shadows, -100.0, 100.0, 0, 1.0);
        pcheck!(self, ui, "场景宽容度", self.params.scene_latitude_enabled);
        pslider!(self, ui, "高光容纳", self.params.scene_high_room, 0.0, 4.0, 1, 0.1);
        pslider!(self, ui, "阴影容纳", self.params.scene_shadow_room, 0.0, 4.0, 1, 0.1);
        pslider!(self, ui, "过渡柔和", self.params.scene_rolloff, 1.0, 6.0, 1, 0.1);
        pslider!(self, ui, "镜头柔化", self.params.lens_blur, 0.0, 100.0, 0, 1.0);
    }

    /// 明暗页。
    fn tab_tone(&mut self, ui: &mut egui::Ui) {
        header(ui, "曲线");
        pcheck!(self, ui, "启用曲线", self.params.curve.enabled);
        if ui.button("曲线复位为线性").clicked() {
            self.before_change();
            self.params.curve.reset();
            self.schedule_render();
        }
        hint(ui, "在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。");
        header(ui, "黑白场与伽马");
        pslider!(self, ui, "输入黑场", self.params.black_point, 0.0, 0.5, 3, 0.001);
        pslider!(self, ui, "输入白场", self.params.white_point, 0.5, 1.0, 3, 0.001);
        pslider!(self, ui, "伽马", self.params.gamma, 0.1, 3.0, 2, 0.01);
        pslider!(self, ui, "白色色阶", self.params.whites, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "黑色色阶", self.params.blacks, -100.0, 100.0, 0, 1.0);
    }

    /// 颜色页。
    fn tab_color(&mut self, ui: &mut egui::Ui) {
        header(ui, "白平衡");
        pcheck!(self, ui, "启用白平衡", self.params.wb_enabled);
        pslider!(self, ui, "色温 K", self.params.temperature, 2000.0, 12000.0, 0, 10.0);
        pslider!(self, ui, "色调", self.params.tint, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "红微调", self.params.wb_shift_r, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "绿微调", self.params.wb_shift_g, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "蓝微调", self.params.wb_shift_b, -100.0, 100.0, 0, 1.0);
        if ui.button("灰世界自动白平衡").clicked() { self.auto_white_balance(); }
        header(ui, "全局颜色");
        pslider!(self, ui, "饱和度", self.params.saturation, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "自然饱和度", self.params.vibrance, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "色相偏移", self.params.hue_shift, -180.0, 180.0, 0, 1.0);
        header(ui, "HSL 八色区");
        for i in 0..8 {
            header(ui, &format!("{}色区", params::HSL_BAND_NAMES[i]));
            let mut h = self.params.hsl[i].hue;
            if xu_slider(ui, "  色相", &mut h, -100.0, 100.0, 0, 1.0) {
                self.before_change();
                self.params.hsl[i].hue = h;
                self.schedule_render();
            }
            let mut s = self.params.hsl[i].saturation;
            if xu_slider(ui, "  饱和", &mut s, -100.0, 100.0, 0, 1.0) {
                self.before_change();
                self.params.hsl[i].saturation = s;
                self.schedule_render();
            }
            let mut l = self.params.hsl[i].luminance;
            if xu_slider(ui, "  明度", &mut l, -100.0, 100.0, 0, 1.0) {
                self.before_change();
                self.params.hsl[i].luminance = l;
                self.schedule_render();
            }
        }
        header(ui, "三色调平衡");
        let rgb_names = ["红", "绿", "蓝"];
        for ch in 0..3 {
            let mut v = self.params.color_balance_shadow[ch];
            if xu_slider(ui, &format!("阴影 {}", rgb_names[ch]), &mut v, -100.0, 100.0, 0, 1.0) {
                self.before_change();
                self.params.color_balance_shadow[ch] = v;
                self.schedule_render();
            }
            let mut v = self.params.color_balance_mid[ch];
            if xu_slider(ui, &format!("中间调 {}", rgb_names[ch]), &mut v, -100.0, 100.0, 0, 1.0) {
                self.before_change();
                self.params.color_balance_mid[ch] = v;
                self.schedule_render();
            }
            let mut v = self.params.color_balance_high[ch];
            if xu_slider(ui, &format!("高光 {}", rgb_names[ch]), &mut v, -100.0, 100.0, 0, 1.0) {
                self.before_change();
                self.params.color_balance_high[ch] = v;
                self.schedule_render();
            }
        }
        header(ui, "分离色调");
        pcheck!(self, ui, "启用分离色调", self.params.split_tone_enabled);
        pslider!(self, ui, "阴影色相", self.params.split_shadow_hue, 0.0, 360.0, 0, 1.0);
        pslider!(self, ui, "阴影饱和", self.params.split_shadow_sat, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "高光色相", self.params.split_highlight_hue, 0.0, 360.0, 0, 1.0);
        pslider!(self, ui, "高光饱和", self.params.split_highlight_sat, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "平衡", self.params.split_balance, -100.0, 100.0, 0, 1.0);
    }

    /// 细节页。
    fn tab_detail(&mut self, ui: &mut egui::Ui) {
        header(ui, "局部对比与锐化");
        pslider!(self, ui, "清晰度", self.params.clarity, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "纹理", self.params.texture, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "去雾", self.params.dehaze, -100.0, 100.0, 0, 1.0);
        pslider!(self, ui, "锐化强度", self.params.sharpen_amount, 0.0, 200.0, 0, 1.0);
        pslider!(self, ui, "锐化半径", self.params.sharpen_radius, 0.3, 10.0, 1, 0.1);
        pslider!(self, ui, "锐化阈值", self.params.sharpen_threshold, 0.0, 100.0, 0, 1.0);
        header(ui, "降噪");
        pslider!(self, ui, "亮度降噪", self.params.denoise_luma, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "色彩降噪", self.params.denoise_chroma, 0.0, 100.0, 0, 1.0);
    }

    /// 特效页 + 水印。
    fn tab_effects(&mut self, ui: &mut egui::Ui) {
        header(ui, "内置特效");
        {
            let mut idx = (self.params.effect_type as usize).min(params::effect::NAMES.len() - 1);
            if xu_combo(ui, "特效", &params::effect::NAMES, &mut idx) {
                self.before_change();
                self.params.effect_type = idx as u8;
                self.schedule_render();
            }
        }
        pslider!(self, ui, "强度", self.params.effect_amount, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "半径/长度", self.params.effect_radius, 0.0, 64.0, 1, 0.1);
        pslider!(self, ui, "角度", self.params.effect_angle, -180.0, 180.0, 0, 1.0);
        pislider!(self, ui, "色调分离级数", self.params.posterize_levels, 2, 32, 1.0);
        pislider!(self, ui, "二值化阈值", self.params.threshold_value, 0, 255, 1.0);
        pcheck!(self, ui, "自适应阈值", self.params.threshold_adaptive);
        pcheck!(self, ui, "Sobel 叠加到彩图", self.params.sobel_overlay);
        pslider!(self, ui, "像素块大小", self.params.pixel_size, 2.0, 128.0, 0, 1.0);
        pslider!(self, ui, "柔光阈值", self.params.soft_glow_threshold, 0.0, 100.0, 0, 1.0);
        if xu_color(ui, "双色调暗部", &mut self.params.duotone_shadow) { self.before_change(); self.schedule_render(); }
        if xu_color(ui, "双色调亮部", &mut self.params.duotone_highlight) { self.before_change(); self.schedule_render(); }
        header(ui, "水印");
        pcheck!(self, ui, "启用水印", self.params.wm_enabled);
        let mut text = self.params.wm_text.clone();
        ui.horizontal(|ui| {
            ui.label("水印文字");
            if ui.add_sized([190.0, 20.0], egui::TextEdit::singleline(&mut text)).changed() {
                self.before_change();
                self.params.wm_text = text.clone();
                self.schedule_render();
            }
        });
        let mut font = self.params.wm_font_family.clone();
        ui.horizontal(|ui| {
            ui.label("字体");
            if ui.add_sized([190.0, 20.0], egui::TextEdit::singleline(&mut font)).changed() {
                self.before_change();
                self.params.wm_font_family = font.clone();
                self.text_renderer = TextRenderer::load(&font); // 立即换字体
                self.schedule_render();
            }
        });
        {
            let names = ["左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下"];
            let mut idx = clamp_i32(self.params.wm_position, 0, 8) as usize;
            if xu_combo(ui, "位置", &names, &mut idx) {
                self.before_change();
                self.params.wm_position = idx as i32;
                self.schedule_render();
            }
        }
        pslider!(self, ui, "字号%短边", self.params.wm_size, 1.0, 20.0, 1, 0.1);
        pslider!(self, ui, "不透明度", self.params.wm_opacity, 0.0, 100.0, 0, 1.0);
        pslider!(self, ui, "旋转角度", self.params.wm_rotation, -90.0, 90.0, 0, 1.0);
        pslider!(self, ui, "边距%", self.params.wm_margin, 0.0, 20.0, 1, 0.1);
        pcheck!(self, ui, "平铺", self.params.wm_tile);
        pslider!(self, ui, "图片水印宽度%", self.params.wm_image_scale, 1.0, 100.0, 0, 1.0);
        if ui.button("选择图片水印…").clicked() {
            if let Some(path) = rfd::FileDialog::new()
                .add_filter("图片", &["png", "jpg", "jpeg", "bmp", "gif"]).pick_file() {
                self.before_change();
                self.params.wm_image_path = path.to_string_lossy().to_string(); // 路径
                self.schedule_render();
            }
        }
        if xu_color(ui, "水印颜色", &mut self.params.wm_color) { self.before_change(); self.schedule_render(); }
    }

    /// 几何页。
    fn tab_geometry(&mut self, ui: &mut egui::Ui) {
        header(ui, "旋转与翻转");
        ui.horizontal(|ui| {
            if ui.button("向左旋转 90°").clicked() {
                self.before_change();
                self.params.quarter_turns = (self.params.quarter_turns + 3) % 4;
                self.schedule_render();
            }
            if ui.button("向右旋转 90°").clicked() {
                self.before_change();
                self.params.quarter_turns = (self.params.quarter_turns + 1) % 4;
                self.schedule_render();
            }
        });
        pslider!(self, ui, "任意角度校正", self.params.straighten, -45.0, 45.0, 1, 0.1);
        pcheck!(self, ui, "水平翻转", self.params.flip_h);
        pcheck!(self, ui, "垂直翻转", self.params.flip_v);
        header(ui, "裁剪（归一化坐标）");
        pcheck!(self, ui, "启用裁剪", self.params.crop_enabled);
        pslider!(self, ui, "左边界", self.params.crop_x, 0.0, 0.99, 3, 0.001);
        pslider!(self, ui, "上边界", self.params.crop_y, 0.0, 0.99, 3, 0.001);
        pslider!(self, ui, "宽度", self.params.crop_w, 0.01, 1.0, 3, 0.001);
        pslider!(self, ui, "高度", self.params.crop_h, 0.01, 1.0, 3, 0.001);
        header(ui, "缩放与色彩空间");
        pcheck!(self, ui, "启用输出缩放", self.params.resize_enabled);
        pislider!(self, ui, "目标宽度", self.params.resize_width, 0, 8000, 1.0);
        pislider!(self, ui, "目标高度", self.params.resize_height, 0, 8000, 1.0);
        pcheck!(self, ui, "保持宽高比", self.params.resize_keep_aspect);
        {
            let spaces = ["sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"];
            let mut idx = spaces.iter().position(|s| *s == self.params.color_space).unwrap_or(0);
            if xu_combo(ui, "输出色彩空间", &spaces, &mut idx) {
                self.before_change();
                self.params.color_space = spaces[idx].to_string();
                self.schedule_render();
            }
        }
    }

    /// 视觉工具页。
    fn tab_cv(&mut self, ui: &mut egui::Ui) {
        header(ui, "计算机视觉工具");
        pcheck!(self, ui, "启用 CV 工具链", self.params.cv_enabled);
        pcheck!(self, ui, "先灰度化", self.params.cv_use_gray);
        pislider!(self, ui, "灰度权重 R", self.params.gray_weight_r, 0, 10, 1.0);
        pislider!(self, ui, "灰度权重 G", self.params.gray_weight_g, 0, 10, 1.0);
        pislider!(self, ui, "灰度权重 B", self.params.gray_weight_b, 0, 10, 1.0);
        pislider!(self, ui, "均值滤波半径", self.params.mean_radius, 0, 20, 1.0);
        pslider!(self, ui, "CV 伽马", self.params.cv_gamma, 0.1, 3.0, 2, 0.01);
        {
            let mut idx = (self.params.cv_tone_function as usize).min(params::tone_fn::NAMES.len() - 1);
            if xu_combo(ui, "函数变换", &params::tone_fn::NAMES, &mut idx) {
                self.before_change();
                self.params.cv_tone_function = idx as u8;
                self.schedule_render();
            }
        }
        pislider!(self, ui, "函数参数", self.params.cv_tone_param, 0, 100, 1.0);
        pcheck!(self, ui, "人脸定位", self.params.face_detect_enabled);
        pcheck!(self, ui, "人脸区域柔化提亮", self.params.face_enhance);
        if ui.button("立即检测人脸").clicked() { self.detect_face(); }
        header(ui, "说明");
        hint(ui, "人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。");
    }

    /// 预设页。
    fn tab_preset(&mut self, ui: &mut egui::Ui) {
        header(ui, "预设");
        let names = self.preset_names.clone();      // 克隆，避免迭代时借 self
        egui::ScrollArea::vertical().max_height(210.0).show(ui, |ui| {
            for (i, name) in names.iter().enumerate() {
                if ui.add_sized([300.0, 20.0],
                    egui::Button::new(RichText::new(name).size(12.0))
                        .fill(if self.preset_sel == i { Color32::from_rgb(58, 96, 146) } else { Color32::TRANSPARENT }))
                    .clicked() {
                    self.preset_sel = i;            // 选中
                }
            }
        });
        if ui.add_sized([300.0, 26.0], egui::Button::new("套用所选预设")).clicked() {
            if let Some(name) = self.preset_names.get(self.preset_sel).cloned() {
                self.apply_preset(&name);
            }
        }
        if ui.add_sized([300.0, 26.0], egui::Button::new("保存当前为预设…")).clicked() {
            self.prompt = Some(PromptState { title: "保存预设".into(), label: "请输入预设名称：".into(), value: "我的预设".into() });
        }
        if ui.add_sized([300.0, 26.0], egui::Button::new("删除所选预设")).clicked() {
            if let Some(name) = self.preset_names.get(self.preset_sel).cloned() {
                match presets::delete(&name) {
                    Ok(()) => {
                        self.preset_names = presets::preset_names();
                        self.preset_sel = 0;
                        self.status = format!("已删除预设：{}", name);
                    }
                    Err(err) => self.notice = Some(err),
                }
            }
        }
        if ui.add_sized([300.0, 26.0], egui::Button::new("导入预设文件…")).clicked() {
            if let Some(path) = rfd::FileDialog::new().add_filter("预设 JSON", &["json"]).pick_file() {
                match presets::import_file(&path.to_string_lossy()) {
                    Ok((name, p)) => {
                        match presets::save(&name, &p) {
                            Ok(()) => {
                                self.preset_names = presets::preset_names();
                                self.status = format!("已导入预设：{}", name);
                            }
                            Err(err) => self.notice = Some(format!("导入后保存失败：{}", err)),
                        }
                    }
                    Err(err) => self.notice = Some(format!("导入失败：{}", err)),
                }
            }
        }
        if ui.add_sized([300.0, 26.0], egui::Button::new("导出所选预设…")).clicked() {
            if let Some(name) = self.preset_names.get(self.preset_sel).cloned() {
                if let Some(p) = presets::by_name(&name) {
                    if let Some(path) = rfd::FileDialog::new().add_filter("预设 JSON", &["json"])
                        .set_file_name(format!("{}.json", name)).save_file() {
                        match presets::export_file(&name, &p, &path.to_string_lossy()) {
                            Ok(()) => self.status = format!("已导出预设：{}", path.display()),
                            Err(err) => self.notice = Some(format!("导出失败：{}", err)),
                        }
                    }
                }
            }
        }
        header(ui, "编辑");
        if ui.add_sized([300.0, 26.0], egui::Button::new("复制设置")).clicked() { self.copy_settings(); }
        if ui.add_sized([300.0, 26.0], egui::Button::new("粘贴设置")).clicked() { self.paste_settings(); }
        if ui.add_sized([300.0, 26.0], egui::Button::new("重置全部")).clicked() { self.reset_all(); }
    }

    // ---------------------------------------------------------------------
    // 右侧：直方图 + 曲线 + 信息
    // ---------------------------------------------------------------------

    /// 右侧面板。
    fn ui_right(&mut self, ui: &mut egui::Ui, _ctx: &egui::Context) {
        header(ui, "直方图");
        self.draw_histogram(ui);
        ui.add_space(4.0);
        ui.horizontal(|ui| {
            let names = ["RGB", "R", "G", "B"]; // 四个通道
            for (i, name) in names.iter().enumerate() {
                if ui.selectable_label(self.curve_channel == i, *name).clicked() {
                    self.curve_channel = i;         // 切换通道
                }
            }
        });
        self.draw_curve_editor(ui);
        ui.separator();
        egui::ScrollArea::vertical().auto_shrink([false, false]).show(ui, |ui| {
            ui.label(RichText::new(&self.info_text).size(11.0)); // 信息
        });
    }

    /// 画直方图：RGB 三条半透明曲线 + 亮度。
    fn draw_histogram(&mut self, ui: &mut egui::Ui) {
        let width = ui.available_width();
        let (rect, _) = ui.allocate_exact_size(egui::vec2(width, 130.0), Sense::hover()); // 区域
        let painter = ui.painter_at(rect);          // 画笔
        painter.rect_filled(rect, 6.0, Color32::from_rgb(22, 26, 34)); // 背景
        let max = self.histogram.max_count.max(1) as f32; // 归一化
        let draw = |painter: &egui::Painter, data: &[u32; 256], color: Color32| {
            let mut pts: Vec<egui::Pos2> = Vec::with_capacity(width as usize);
            for x in 0..width as usize {
                let idx = (x * 256 / width.max(1.0) as usize).min(255); // 对应桶
                let value = (data[idx] as f32 / max).min(1.0); // 归一
                pts.push(egui::pos2(rect.left() + x as f32,
                    rect.bottom() - 2.0 - value * (rect.height() - 8.0))); // 坐标
            }
            painter.add(egui::Shape::line(pts, Stroke::new(1.3, color))); // 折线
        };
        draw(&painter, &self.histogram.red, Color32::from_rgba_unmultiplied(255, 90, 90, 210)); // 红
        draw(&painter, &self.histogram.green, Color32::from_rgba_unmultiplied(90, 240, 120, 210)); // 绿
        draw(&painter, &self.histogram.blue, Color32::from_rgba_unmultiplied(100, 160, 255, 210)); // 蓝
        draw(&painter, &self.histogram.luma, Color32::from_rgba_unmultiplied(220, 220, 220, 120)); // 亮度
    }

    /// 曲线编辑器：四通道、拖动控制点、右键删除、空白点击新增。
    fn draw_curve_editor(&mut self, ui: &mut egui::Ui) {
        let width = ui.available_width();
        let (rect, response) = ui.allocate_exact_size(egui::vec2(width, 210.0), Sense::click_and_drag()); // 区域
        let painter = ui.painter_at(rect);
        painter.rect_filled(rect, 6.0, Color32::from_rgb(22, 26, 34)); // 背景
        let pad = 8.0;
        let plot = Rect::from_min_max(egui::pos2(rect.left() + pad, rect.top() + pad),
                                      egui::pos2(rect.right() - pad, rect.bottom() - pad)); // 绘图区
        // 网格。
        for i in 0..=4 {
            let t = i as f32 / 4.0;
            let x = plot.left() + plot.width() * t;
            let y = plot.top() + plot.height() * t;
            painter.line_segment([egui::pos2(x, plot.top()), egui::pos2(x, plot.bottom())],
                Stroke::new(1.0, Color32::from_rgba_unmultiplied(255, 255, 255, 45)));
            painter.line_segment([egui::pos2(plot.left(), y), egui::pos2(plot.right(), y)],
                Stroke::new(1.0, Color32::from_rgba_unmultiplied(255, 255, 255, 45)));
        }
        let mut curves = self.params.curve.clone(); // 克隆后编辑，便于撤销
        let pts: &mut Vec<params::CurvePoint> = match self.curve_channel {
            1 => &mut curves.red,
            2 => &mut curves.green,
            3 => &mut curves.blue,
            _ => &mut curves.rgb,
        };
        let color = match self.curve_channel {
            1 => Color32::from_rgb(255, 90, 90),
            2 => Color32::from_rgb(90, 240, 120),
            3 => Color32::from_rgb(100, 160, 255),
            _ => Color32::WHITE,
        };
        // 曲线本体：采样 128 段。
        let mut line: Vec<egui::Pos2> = Vec::with_capacity(129);
        for i in 0..=128 {
            let x = i as f64 / 128.0;
            let y = params::sample_curve(pts, x);
            line.push(egui::pos2(plot.left() + plot.width() * x as f32,
                plot.bottom() - plot.height() * y as f32));
        }
        painter.add(egui::Shape::line(line, Stroke::new(1.8, color))); // 画曲线
        // 控制点。
        for p in pts.iter() {
            let pos = egui::pos2(plot.left() + plot.width() * p.x as f32,
                plot.bottom() - plot.height() * p.y as f32);
            painter.circle_filled(pos, 3.5, Color32::WHITE); // 白点
        }
        // 通道名。
        painter.text(egui::pos2(rect.left() + 14.0, rect.top() + 12.0), Align2::LEFT_TOP,
            ["RGB", "R", "G", "B"][self.curve_channel.min(3)], FontId::proportional(13.0), Color32::GRAY);
        // 交互。
        let to_unit = |pos: egui::Pos2| -> params::CurvePoint {
            params::CurvePoint::new(
                ((pos.x - plot.left()) / plot.width()).clamp(0.0, 1.0) as f64,
                (1.0 - (pos.y - plot.top()) / plot.height()).clamp(0.0, 1.0) as f64) // 归一坐标
        };
        let mut changed = false;
        if let Some(pos) = response.interact_pointer_pos() {
            // 找最近的点。
            let mut hit: Option<usize> = None;
            for (i, p) in pts.iter().enumerate() {
                let sp = egui::pos2(plot.left() + plot.width() * p.x as f32,
                    plot.bottom() - plot.height() * p.y as f32);
                if (sp - pos).length() <= 8.0 {
                    hit = Some(i);
                    break;
                }
            }
            if response.secondary_clicked() {
                // 右键删除中间点，保留两端。
                if let Some(i) = hit {
                    if i > 0 && i + 1 < pts.len() {
                        pts.remove(i);
                        changed = true;
                    }
                }
            } else {
                if response.drag_started() {
                    self.curve_drag = hit;          // 开始拖动
                }
                if response.clicked() && hit.is_none() {
                    // 空白处新增点。
                    let mut p = to_unit(pos);
                    p.x = p.x.clamp(0.0, 1.0);
                    p.y = p.y.clamp(0.0, 1.0);
                    pts.push(p);
                    params::normalize_curve(pts);   // 排序
                    changed = true;
                }
                if response.dragged() {
                    if let Some(i) = self.curve_drag {
                        if i < pts.len() {
                            let mut p = to_unit(pos);
                            if i == 0 {
                                p.x = 0.0;          // 端点只改 Y
                            } else if i + 1 == pts.len() {
                                p.x = 1.0;
                            } else {
                                p.x = p.x.clamp(pts[i - 1].x + 0.005, pts[i + 1].x - 0.005); // 保持顺序
                            }
                            pts[i] = p;
                            changed = true;
                        }
                    }
                }
            }
        }
        if !response.is_pointer_button_down_on() {
            self.curve_drag = None;                 // 松手结束拖动
        }
        if changed {
            self.before_change();                   // 先记旧参数
            curves.enabled = true;                  // 动曲线自动启用
            self.params.curve = curves;             // 写回
            self.schedule_render();
        }
    }

    // ---------------------------------------------------------------------
    // 中央：查看器 + 胶片条
    // ---------------------------------------------------------------------

    /// 中央区域。
    fn ui_center(&mut self, ui: &mut egui::Ui, ctx: &egui::Context) {
        let filmstrip_h = 84.0;                     // 胶片条高度
        let viewer_h = (ui.available_height() - filmstrip_h - 6.0).max(80.0); // 查看器高度
        let (viewer_rect, _) = ui.allocate_exact_size(egui::vec2(ui.available_width(), viewer_h), Sense::hover());
        self.ui_viewer(ui, viewer_rect);
        ui.separator();
        self.ui_filmstrip(ui, ctx);
    }

    /// 查看器：缩放、平移、对比分屏、吸管、人脸框。
    fn ui_viewer(&mut self, ui: &mut egui::Ui, rect: Rect) {
        let response = ui.interact(rect, ui.id().with("viewer"), Sense::click_and_drag()); // 交互区
        let painter = ui.painter_at(rect);          // 画笔
        painter.rect_filled(rect, 0.0, Color32::from_rgb(14, 16, 22)); // 背景
        if self.preview_source.is_none() {
            painter.text(rect.center(), Align2::CENTER_CENTER,
                "把照片拖进来，或按 Ctrl+O 打开", FontId::proportional(16.0), Color32::GRAY);
            return;                                 // 没有图就只显示提示
        }
        // 显示尺寸以“最近一次渲染结果”为准；还没渲染时退回预览源尺寸。
        let (img_w, img_h) = if let Some(r) = &self.rendered {
            (r.width as f32, r.height as f32)
        } else if let Some(p) = &self.preview_source {
            (p.width as f32, p.height as f32)
        } else {
            (1.0, 1.0)
        };
        if self.viewer.fit_pending {
            // 适应窗口：取横纵比例较小者，留 24px 边。
            self.viewer.zoom = ((rect.width() - 24.0) / img_w).min((rect.height() - 24.0) / img_h).clamp(0.03, 40.0);
            self.viewer.offset = Vec2::ZERO;
            self.viewer.fit_pending = false;
        }
        // 滚轮缩放。
        if response.hovered() {
            let scroll = ui.input(|i| i.smooth_scroll_delta.y);
            if scroll.abs() > 0.1 {
                let factor = (scroll * 0.0015).exp();
                let pointer = ui.input(|i| i.pointer.hover_pos()).unwrap_or(rect.center());
                let center = rect.center();
                let before = (pointer - center - self.viewer.offset) / self.viewer.zoom; // 鼠标下的图坐标
                self.viewer.zoom = (self.viewer.zoom * factor).clamp(0.03, 40.0);
                self.viewer.offset = pointer - center - before * self.viewer.zoom; // 保持鼠标点不动
            }
        }
        // 拖动平移。
        if response.dragged() {
            self.viewer.offset += response.drag_delta();
        }
        // 双击适应。
        if response.double_clicked() {
            self.viewer.fit_pending = true;
        }
        let size = egui::vec2(img_w * self.viewer.zoom, img_h * self.viewer.zoom); // 显示尺寸
        let image_rect = Rect::from_center_size(rect.center() + self.viewer.offset, size); // 图像矩形
        let uv = Rect::from_min_max(egui::pos2(0.0, 0.0), egui::pos2(1.0, 1.0)); // 全图
        if self.viewer.compare {
            // 左右分屏：左原图，右效果。
            if let (Some(orig), Some(cur)) = (&self.original_texture, &self.current_texture) {
                let split = image_rect.center().x;
                let left_clip = Rect::from_min_max(image_rect.min, egui::pos2(split, image_rect.max.y));
                let right_clip = Rect::from_min_max(egui::pos2(split, image_rect.min.y), image_rect.max);
                painter.with_clip_rect(left_clip.intersect(rect)).image(
                    orig.id(), image_rect, uv, Color32::WHITE);
                painter.with_clip_rect(right_clip.intersect(rect)).image(
                    cur.id(), image_rect, uv, Color32::WHITE);
                painter.line_segment([egui::pos2(split, image_rect.top()), egui::pos2(split, image_rect.bottom())],
                    Stroke::new(1.5, Color32::WHITE));
            }
        } else if let Some(tex) = &self.current_texture {
            painter.image(tex.id(), image_rect, uv, Color32::WHITE); // 普通显示
        } else if let Some(tex) = &self.original_texture {
            painter.image(tex.id(), image_rect, uv, Color32::WHITE); // 尚未渲染时先显示原图
        }
        // 人脸框。
        if !self.face_rect.is_empty() {
            let f = self.face_rect;
            let r = Rect::from_min_size(
                image_rect.min + egui::vec2(f.x as f32, f.y as f32) * self.viewer.zoom,
                egui::vec2(f.w as f32, f.h as f32) * self.viewer.zoom);
            painter.rect_stroke(r, 2.0, Stroke::new(1.5, Color32::from_rgb(255, 160, 60)), egui::StrokeKind::Inside);
        }
        // 吸管取样。
        let mut sampled: Option<Color32> = None;
        if self.viewer.pick && response.clicked() {
            if let Some(pos) = response.interact_pointer_pos() {
                let local = (pos - image_rect.min) / self.viewer.zoom;
                if local.x >= 0.0 && local.y >= 0.0 && local.x < img_w && local.y < img_h {
                    if let Some(rendered) = &self.rendered {
                        let p = rendered.get(local.x as i32, local.y as i32); // 取样
                        sampled = Some(Color32::from_rgb(r(p), g(p), b(p)));  // 先存起来
                    }
                }
            }
        }
        if let Some(c) = sampled {
            self.apply_pick_color(c);               // 借用结束后再改参数
        }
        // 左上角提示。
        painter.text(egui::pos2(rect.left() + 12.0, rect.top() + 10.0), Align2::LEFT_TOP,
            format!("{:.0}%", self.viewer.zoom * 100.0), FontId::proportional(12.0),
            Color32::from_rgba_unmultiplied(255, 255, 255, 160));
    }

    /// 胶片条：横向缩略图列表，点击切换。
    fn ui_filmstrip(&mut self, ui: &mut egui::Ui, _ctx: &egui::Context) {
        let mut clicked: Option<usize> = None;
        egui::ScrollArea::horizontal().max_height(80.0).show(ui, |ui| {
            ui.horizontal(|ui| {
                // 上一张 / 下一张：满足规格里胶片条的导航按钮。
                if ui.small_button("◀").clicked() && self.index > 0 {
                    clicked = Some((self.index - 1) as usize);
                }
                if ui.small_button("▶").clicked() && self.index >= 0
                    && (self.index as usize) + 1 < self.files.len() {
                    clicked = Some((self.index + 1) as usize);
                }
                for i in 0..self.files.len() {
                    let (rect, response) = ui.allocate_exact_size(egui::vec2(78.0, 62.0), Sense::click()); // 格
                    let painter = ui.painter_at(rect);
                    painter.rect_filled(rect, 2.0, Color32::from_rgb(20, 24, 32)); // 背景
                    if let Some(tex) = &self.thumb_textures.get(i).and_then(|t| t.as_ref()) {
                        // 等比缩放，居中。
                        let [tw, th] = tex.size();
                        let scale = (rect.width() / tw as f32).min(rect.height() / th as f32);
                        let size = egui::vec2(tw as f32 * scale, th as f32 * scale);
                        let img_rect = Rect::from_center_size(rect.center(), size);
                        painter.image(tex.id(), img_rect, Rect::from_min_max(egui::pos2(0.0, 0.0), egui::pos2(1.0, 1.0)), Color32::WHITE);
                    }
                    let selected = self.index == i as i32; // 选中
                    painter.rect_stroke(rect, 2.0, Stroke::new(if selected { 2.0 } else { 1.0 },
                        if selected { Color32::from_rgb(120, 190, 255) } else { Color32::from_rgb(60, 70, 86) }), egui::StrokeKind::Inside);
                    if response.clicked() {
                        clicked = Some(i);          // 记录
                    }
                }
                if self.files.is_empty() {
                    ui.label(RichText::new("胶片条：打开图片后这里显示缩略图").size(11.5).color(Color32::GRAY));
                }
            });
        });
        if let Some(i) = clicked {
            self.open_index(ui.ctx(), i);           // 切换
        }
    }

    // ---------------------------------------------------------------------
    // 对话框
    // ---------------------------------------------------------------------

    /// 所有弹窗：设置、关于、导出、批处理、预设命名、提示。
    fn ui_dialogs(&mut self, ctx: &egui::Context) {
        // 首选项。
        if let Some(mut edit) = self.settings_edit.clone() {
            let mut open = true;
            egui::Window::new("首选项").collapsible(false).resizable(false)
                .anchor(Align2::CENTER_CENTER, [0.0, 0.0])
                .show(ctx, |ui| {
                    ui.horizontal(|ui| { ui.label("主题"); let mut t = edit.theme.clamp(0, 7) as usize;
                        let names: Vec<&str> = theme::THEMES.iter().map(|x| x.name).collect();
                        egui::ComboBox::from_id_salt("settings_theme").selected_text(names[t]).show_ui(ui, |ui| {
                            for (i, n) in names.iter().enumerate() { if ui.selectable_label(t == i, *n).clicked() { t = i; } }
                        });
                        edit.theme = t as i32;
                    });
                    ui.horizontal(|ui| { ui.label("预览长边"); ui.add(egui::DragValue::new(&mut edit.preview_edge).range(320..=6000).speed(10)); });
                    ui.horizontal(|ui| { ui.label("线程数(0=自动)"); ui.add(egui::DragValue::new(&mut edit.threads).range(0..=128)); });
                    ui.horizontal(|ui| { ui.label("撤销层数"); ui.add(egui::DragValue::new(&mut edit.undo_levels).range(10..=300)); });
                    ui.horizontal(|ui| { ui.label("玻璃不透明度"); ui.add(egui::Slider::new(&mut edit.glass_opacity, 30..=100)); });
                    ui.separator();
                    ui.horizontal(|ui| {
                        ui.label("默认导出格式");
                        let formats = ["jpg", "png", "bmp", "tif", "ico"];
                        let mut fi = formats.iter().position(|f| *f == edit.export_format).unwrap_or(0);
                        egui::ComboBox::from_id_salt("settings_fmt").selected_text(formats[fi]).show_ui(ui, |ui| {
                            for (i, f) in formats.iter().enumerate() {
                                if ui.selectable_label(fi == i, *f).clicked() { fi = i; }
                            }
                        });
                        edit.export_format = formats[fi].to_string();
                        ui.label("质量");
                        ui.add(egui::DragValue::new(&mut edit.export_quality).range(1..=100));
                        ui.checkbox(&mut edit.export_keep_metadata, "保留元数据");
                    });
                    ui.horizontal(|ui| {
                        ui.label("文件名模板");
                        ui.add_sized([240.0, 20.0], egui::TextEdit::singleline(&mut edit.export_file_name_pattern));
                    });
                    ui.separator();
                    ui.horizontal(|ui| {
                        if ui.button("确定").clicked() {
                            let preview_changed = edit.preview_edge != self.settings.preview_edge; // 预览是否变
                            let threads_changed = edit.threads != self.settings.threads; // 线程是否变
                            self.settings = edit.clone();
                            self.settings.save();
                            // 同步导出参数到当前参数表，下一次导出立即生效。
                            self.params.export_format = self.settings.export_format.clone();
                            self.params.export_quality = self.settings.export_quality;
                            self.params.export_keep_metadata = self.settings.export_keep_metadata;
                            self.params.export_file_name_pattern = self.settings.export_file_name_pattern.clone();
                            self.theme_index = edit.theme;
                            theme::apply(ctx, edit.theme, edit.glass_opacity);
                            if threads_changed { self.pool = build_pool(self.settings.threads); }
                            if preview_changed { self.rebuild_preview(ctx); }
                            self.settings_edit = None;
                        }
                        if ui.button("取消").clicked() { self.settings_edit = None; }
                    });
                });
            if !open { self.settings_edit = None; }
            else if self.settings_edit.is_some() { self.settings_edit = Some(edit); } // 记住本帧修改
        }

        // 关于。
        if self.show_about {
            let mut open = true;
            egui::Window::new("关于 光影工坊 XuVision Studio（Rust 版）").collapsible(false).resizable(false)
                .anchor(Align2::CENTER_CENTER, [0.0, 0.0]).show(ctx, |ui| {
                    ui.label(RichText::new("光影工坊 XuVision Studio").size(22.0).strong());
                    ui.label(RichText::new("作者：徐某").size(14.0).color(Color32::from_rgb(120, 190, 255)));
                    ui.separator();
                    ui.label("版本 1.0.0（Rust / egui / 单文件版）");
                    ui.label("参数化、非破坏性专业图像处理器：");
                    ui.label("RAW 预览兜底 · 15 款胶片/7 款相纸 · 曲线 · HSL 八色区");
                    ui.label("光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印");
                    ui.label("批处理 · 预设 · 8 套主题 · 33³ .cube LUT 导出");
                    ui.label("零第三方图像算法：全部像素算子为手写实现。");
                    ui.label("设置与预设目录：%APPDATA%\\XuMou Studio\\XuVisionStudio");
                    ui.label("快捷键：Ctrl+O/S/E/B/Z/Y，\\ 对比，W 吸管，F 人脸，F11 全屏。");
                    ui.label("免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。");
                    ui.separator();
                    if ui.button("知道了").clicked() { self.show_about = false; }
                });
            if !open { self.show_about = false; }
        }

        // 导出。
        if let Some(mut dlg) = self.export_dlg.take() {
            let mut open = true;
            let mut do_export = false;
            egui::Window::new("导出").collapsible(false).resizable(false)
                .anchor(Align2::CENTER_CENTER, [0.0, 0.0]).show(ctx, |ui| {
                    ui.horizontal(|ui| {
                        ui.add_sized([330.0, 20.0], egui::TextEdit::singleline(&mut dlg.path)); // 路径
                        if ui.button("浏览…").clicked() {
                            if let Some(p) = rfd::FileDialog::new()
                                .add_filter("JPEG", &["jpg", "jpeg"]).add_filter("PNG", &["png"])
                                .add_filter("BMP", &["bmp"]).add_filter("TIFF", &["tif", "tiff"])
                                .set_file_name(std::path::Path::new(&dlg.path).file_name().and_then(|s| s.to_str()).unwrap_or("out.jpg"))
                                .save_file() {
                                dlg.path = p.to_string_lossy().to_string();
                            }
                        }
                    });
                    ui.horizontal(|ui| {
                        ui.label("格式");
                        let formats = ["jpg", "png", "bmp", "tif", "ico"]; // 含 ICO
                        egui::ComboBox::from_id_salt("export_fmt").selected_text(dlg.format.clone()).show_ui(ui, |ui| {
                            for f in formats { if ui.selectable_label(dlg.format == f, f).clicked() { dlg.format = f.into(); } }
                        });
                        ui.label("质量");
                        ui.add(egui::Slider::new(&mut dlg.quality, 1..=100));
                        ui.checkbox(&mut dlg.sixteen, "16 位 TIFF");
                    });
                    ui.horizontal(|ui| {
                        ui.checkbox(&mut dlg.resize, "输出尺寸");
                        ui.add(egui::DragValue::new(&mut dlg.width).range(0..=30000));
                        ui.add(egui::DragValue::new(&mut dlg.height).range(0..=30000));
                        ui.checkbox(&mut dlg.keep, "保持比例");
                    });
                    ui.horizontal(|ui| {
                        ui.checkbox(&mut dlg.export_lut, "同时导出 33³ .cube LUT");
                        ui.add_sized([220.0, 20.0], egui::TextEdit::singleline(&mut dlg.lut_path));
                    });
                    ui.label(RichText::new("水印设置请到左侧“特效”页签底部；导出会沿用当前参数。").size(11.0).color(Color32::GRAY));
                    ui.separator();
                    ui.horizontal(|ui| {
                        if ui.button("导出").clicked() { do_export = true; }
                        if ui.button("取消").clicked() { open = false; }
                    });
                });
            if do_export {
                self.run_export(dlg);               // 执行
            } else if open {
                self.export_dlg = Some(dlg);        // 保持打开
            }
        }

        // 批处理。
        if let Some(mut batch) = self.batch.take() {
            let mut open = true;
            let mut start = false;
            let mut add_files = false;
            let mut add_folder = false;
            let mut clear = false;
            egui::Window::new("批量处理").collapsible(false).resizable(false)
                .anchor(Align2::CENTER_CENTER, [0.0, 0.0])
                .default_width(620.0).show(ctx, |ui| {
                    egui::ScrollArea::vertical().max_height(160.0).show(ui, |ui| {
                        for f in &batch.files { ui.label(file_name(f)); } // 文件列表
                    });
                    ui.horizontal(|ui| {
                        if ui.button("加入文件…").clicked() { add_files = true; }
                        if ui.button("加入文件夹…").clicked() { add_folder = true; }
                        if ui.button("清空").clicked() { clear = true; }
                    });
                    ui.horizontal(|ui| {
                        ui.label("套用预设");
                        egui::ComboBox::from_id_salt("batch_preset")
                            .selected_text(batch.preset_names.get(batch.preset_index).cloned().unwrap_or_default())
                            .width(200.0)
                            .show_ui(ui, |ui| {
                                for (i, n) in batch.preset_names.iter().enumerate() {
                                    if ui.selectable_label(batch.preset_index == i, n).clicked() { batch.preset_index = i; }
                                }
                            });
                        if ui.button("…").clicked() {
                            if let Some(dir) = rfd::FileDialog::new().pick_folder() {
                                batch.output_dir = dir.to_string_lossy().to_string(); // 输出目录
                            }
                        }
                        ui.label("输出目录");
                    });
                    ui.horizontal(|ui| {
                        ui.label("目录");
                        ui.add_sized([260.0, 20.0], egui::TextEdit::singleline(&mut batch.output_dir));
                        ui.label("格式");
                        let formats = ["jpg", "png", "bmp", "tif", "ico"]; // 含 ICO
                        egui::ComboBox::from_id_salt("batch_fmt").selected_text(batch.format.clone()).show_ui(ui, |ui| {
                            for f in formats { if ui.selectable_label(batch.format == f, f).clicked() { batch.format = f.into(); } }
                        });
                        ui.add(egui::Slider::new(&mut batch.quality, 1..=100));
                    });
                    let frac = if batch.total > 0 { batch.progress as f32 / batch.total as f32 } else { 0.0 };
                    ui.add(egui::ProgressBar::new(frac).text(format!("{}/{}", batch.progress, batch.total)));
                    ui.label(RichText::new(&batch.log).size(11.5).color(Color32::from_rgb(150, 200, 240)));
                    if !batch.errors.is_empty() {
                        ui.label(RichText::new(&batch.errors).size(11.0).color(Color32::from_rgb(240, 120, 120)));
                    }
                    ui.separator();
                    ui.horizontal(|ui| {
                        if ui.button("开始处理").clicked() { start = true; }
                        if ui.button("关闭").clicked() { open = false; }
                    });
                });
            if add_files {
                if let Some(paths) = rfd::FileDialog::new()
                    .add_filter("图片", &["jpg", "jpeg", "png", "bmp", "tif", "tiff", "gif"]).pick_files() {
                    batch.files.extend(paths.into_iter().map(|p| p.to_string_lossy().to_string())); // 加入
                }
            }
            if add_folder {
                if let Some(dir) = rfd::FileDialog::new().pick_folder() {
                    if let Ok(entries) = std::fs::read_dir(dir) {
                        for entry in entries.flatten() {
                            let s = entry.path().to_string_lossy().to_string();
                            if is_image(&s) { batch.files.push(s); }
                        }
                    }
                }
            }
            if clear { batch.files.clear(); }
            if start { self.batch = Some(batch); self.start_batch(); }
            else if open { self.batch = Some(batch); }
        }

        // 预设命名。
        if let Some(mut prompt) = self.prompt.take() {
            let mut open = true;
            let mut confirm = false;
            egui::Window::new(&prompt.title).collapsible(false).resizable(false)
                .anchor(Align2::CENTER_CENTER, [0.0, 0.0]).show(ctx, |ui| {
                    ui.label(&prompt.label);
                    ui.add_sized([260.0, 22.0], egui::TextEdit::singleline(&mut prompt.value));
                    ui.horizontal(|ui| {
                        if ui.button("确定").clicked() { confirm = true; }
                        if ui.button("取消").clicked() { open = false; }
                    });
                });
            if confirm {
                self.save_preset(&prompt.value);    // 保存
            } else if open {
                self.prompt = Some(prompt);         // 保持
            }
        }

        // 通用提示。
        if let Some(text) = self.notice.clone() {
            let mut open = true;
            egui::Window::new("提示").collapsible(false).resizable(false)
                .anchor(Align2::CENTER_CENTER, [0.0, 0.0]).show(ctx, |ui| {
                    ui.label(text.clone());
                    ui.separator();
                    if ui.button("知道了").clicked() { self.notice = None; }
                });
            if !open { self.notice = None; }
        }
    }
}



