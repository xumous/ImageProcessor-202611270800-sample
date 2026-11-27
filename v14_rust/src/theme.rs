// =============================================================================
// theme.rs —— 8 套主题与 egui 视觉样式
// 作者：徐某
// 说明：规格要求 8 套主题：透明浅玻璃、午夜深玻璃、简约浅玻璃、玫瑰晨光、
//       森林翡翠、极简纯白、极简深空、蓝紫霓虹。egui 没有 DWM 模糊，但徐某
//       用半透明面板 + 圆角 + 阴影做出等价的“暗房玻璃”观感。
// =============================================================================
use eframe::egui::{self, Color32, CornerRadius, Stroke};

/// 一套主题：背景、面板、文字、强调色、是否深色。
#[derive(Clone, Copy)]
pub struct Theme {
    /// 主题中文名。
    pub name: &'static str,
    /// 窗口背景。
    pub back: Color32,
    /// 面板底色（会叠加玻璃不透明度）。
    pub panel: Color32,
    /// 正文颜色。
    pub text: Color32,
    /// 强调色（按钮、选中）。
    pub accent: Color32,
    /// 是否是深色主题（决定标题栏与控件配色）。
    pub dark: bool,
}

/// 8 套主题的固定配色，顺序与工具栏下拉框一致。
pub const THEMES: [Theme; 8] = [
    Theme { name: "透明浅玻璃", back: Color32::from_rgb(238, 244, 250), panel: Color32::from_rgb(255, 255, 255), text: Color32::from_rgb(32, 44, 60), accent: Color32::from_rgb(58, 120, 200), dark: false },
    Theme { name: "午夜深玻璃", back: Color32::from_rgb(20, 26, 36), panel: Color32::from_rgb(28, 34, 46), text: Color32::from_rgb(232, 240, 250), accent: Color32::from_rgb(90, 160, 230), dark: true },
    Theme { name: "简约浅玻璃", back: Color32::from_rgb(244, 247, 251), panel: Color32::from_rgb(255, 255, 255), text: Color32::from_rgb(33, 45, 58), accent: Color32::from_rgb(70, 110, 160), dark: false },
    Theme { name: "玫瑰晨光", back: Color32::from_rgb(252, 244, 247), panel: Color32::from_rgb(255, 250, 252), text: Color32::from_rgb(52, 34, 40), accent: Color32::from_rgb(190, 90, 120), dark: false },
    Theme { name: "森林翡翠", back: Color32::from_rgb(18, 30, 26), panel: Color32::from_rgb(24, 40, 34), text: Color32::from_rgb(232, 248, 240), accent: Color32::from_rgb(70, 180, 130), dark: true },
    Theme { name: "极简纯白", back: Color32::from_rgb(250, 250, 252), panel: Color32::from_rgb(255, 255, 255), text: Color32::from_rgb(32, 36, 42), accent: Color32::from_rgb(70, 100, 140), dark: false },
    Theme { name: "极简深空", back: Color32::from_rgb(24, 26, 30), panel: Color32::from_rgb(32, 34, 40), text: Color32::from_rgb(230, 234, 240), accent: Color32::from_rgb(120, 150, 190), dark: true },
    Theme { name: "蓝紫霓虹", back: Color32::from_rgb(22, 18, 34), panel: Color32::from_rgb(30, 24, 48), text: Color32::from_rgb(225, 220, 255), accent: Color32::from_rgb(160, 100, 255), dark: true },
];

/// 取主题，越界时钳制到 0..7。
pub fn theme(index: i32) -> Theme {
    THEMES[index.clamp(0, 7) as usize] // 安全索引
}

/// 把主题与玻璃不透明度应用到 egui 上下文。
pub fn apply(ctx: &egui::Context, index: i32, glass_opacity: i32) {
    let t = theme(index);                           // 取主题
    let mut visuals = if t.dark { egui::Visuals::dark() } else { egui::Visuals::light() }; // 明暗基底
    // 玻璃不透明度：把面板 alpha 压在 30..100 之间，值越小越透。
    let alpha = (glass_opacity.clamp(30, 100) as f32 / 100.0 * 255.0) as u8;
    let panel = Color32::from_rgba_unmultiplied(t.panel.r(), t.panel.g(), t.panel.b(), alpha);
    let hover = Color32::from_rgba_unmultiplied(t.accent.r(), t.accent.g(), t.accent.b(), 70);
    let active = Color32::from_rgba_unmultiplied(t.accent.r(), t.accent.g(), t.accent.b(), 110);
    visuals.window_fill = panel;                    // 窗口底色
    visuals.panel_fill = panel;                     // 面板底色
    visuals.extreme_bg_color = Color32::from_rgba_unmultiplied(t.back.r(), t.back.g(), t.back.b(), 235); // 输入框
    visuals.faint_bg_color = Color32::from_rgba_unmultiplied(t.back.r(), t.back.g(), t.back.b(), 90);  // 斑马纹
    visuals.override_text_color = Some(t.text);     // 统一文字
    visuals.widgets.noninteractive.bg_fill = panel; // 非交互底色
    visuals.widgets.noninteractive.fg_stroke = Stroke::new(1.0, t.text);
    visuals.widgets.inactive.bg_fill = Color32::from_rgba_unmultiplied(t.panel.r(), t.panel.g(), t.panel.b(), 180);
    visuals.widgets.inactive.fg_stroke = Stroke::new(1.0, t.text);
    visuals.widgets.hovered.bg_fill = hover;        // 悬停
    visuals.widgets.hovered.fg_stroke = Stroke::new(1.2, t.text);
    visuals.widgets.active.bg_fill = active;        // 按下
    visuals.widgets.active.fg_stroke = Stroke::new(1.4, Color32::WHITE);
    visuals.selection.bg_fill = Color32::from_rgba_unmultiplied(t.accent.r(), t.accent.g(), t.accent.b(), 150); // 选中
    visuals.selection.stroke = Stroke::new(1.0, Color32::WHITE);
    visuals.window_stroke = Stroke::new(1.0, Color32::from_rgba_unmultiplied(255, 255, 255, 40));
    visuals.window_corner_radius = CornerRadius::same(10);   // 圆角玻璃
    visuals.menu_corner_radius = CornerRadius::same(8);
    ctx.set_visuals(visuals);                       // 应用
    // 让所有控件圆角与间距稍大，接近“工坊”气质。
    let mut style = (*ctx.style()).clone();
    style.spacing.item_spacing = egui::vec2(6.0, 5.0);
    style.spacing.slider_width = 150.0;
    style.spacing.interact_size.y = 20.0;
    style.visuals.widgets.inactive.corner_radius = CornerRadius::same(6);
    style.visuals.widgets.hovered.corner_radius = CornerRadius::same(6);
    style.visuals.widgets.active.corner_radius = CornerRadius::same(6);
    ctx.set_style(style);
}
