// =============================================================================
// settings.rs —— 设置持久化与日志
// 作者：徐某
// 说明：设置存 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json；
//       日志追加到 %USERPROFILE%\XuVisionStudio\logs\xu_vision.log。
//       徐某把这两件事放一起，是因为它们都属于“程序运行足迹”。
// =============================================================================
use serde::{Deserialize, Serialize};
use std::fs;
use std::io::Write;
use std::path::{Path, PathBuf};

/// 持久化设置：主题、玻璃透明度、预览长边、线程、撤销层数、导出参数、窗口几何、最近文件。
#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(default, rename_all = "camelCase")]
pub struct SettingsData {
    /// 主题索引 0..7。
    pub theme: i32,
    /// 玻璃不透明度 30..100。
    pub glass_opacity: i32,
    /// 预览长边。
    pub preview_edge: u32,
    /// 线程数（0=自动）。
    pub threads: i32,
    /// 撤销层数。
    pub undo_levels: i32,
    /// 默认导出目录。
    pub export_dir: String,
    /// 默认导出格式。
    pub export_format: String,
    /// 默认 JPEG 质量。
    pub export_quality: i32,
    /// 是否保留元数据。
    pub export_keep_metadata: bool,
    /// 文件名模板。
    pub export_file_name_pattern: String,
    /// 最近文件。
    pub recent: Vec<String>,
    /// 窗口宽。
    pub window_width: f32,
    /// 窗口高。
    pub window_height: f32,
}

impl Default for SettingsData {
    /// 出厂设置：深玻璃主题、1400 预览、自动线程、60 层撤销。
    fn default() -> Self {
        Self {
            theme: 1,
            glass_opacity: 82,
            preview_edge: 1400,
            threads: 0,
            undo_levels: 60,
            export_dir: String::new(),
            export_format: "jpg".into(),
            export_quality: 95,
            export_keep_metadata: true,
            export_file_name_pattern: "%name%_%film%".into(),
            recent: Vec::new(),
            window_width: 1360.0,
            window_height: 860.0,
        }
    }
}

/// 设置目录：%APPDATA%\XuMou Studio\XuVisionStudio。
pub fn settings_directory() -> PathBuf {
    let base = std::env::var("APPDATA").unwrap_or_else(|_| {
        std::env::var("USERPROFILE").unwrap_or_else(|_| ".".into()) // 兜底
    });
    let dir = Path::new(&base).join("XuMou Studio").join("XuVisionStudio"); // 目录
    let _ = fs::create_dir_all(&dir);               // 确保存在
    dir
}

impl SettingsData {
    /// 设置文件路径。
    pub fn file_path() -> PathBuf {
        settings_directory().join("settings.json") // settings.json
    }

    /// 读取设置；失败返回默认。
    pub fn load() -> Self {
        let path = Self::file_path();               // 路径
        if !path.exists() {
            return Self::default();                 // 不存在
        }
        fs::read_to_string(path)
            .ok()
            .and_then(|t| serde_json::from_str(&t).ok())
            .unwrap_or_default()                    // 解析失败给默认
    }

    /// 保存设置。
    pub fn save(&self) {
        if let Ok(text) = serde_json::to_string_pretty(self) {
            let _ = fs::write(Self::file_path(), text); // 写文件，失败不影响使用
        }
    }

    /// 加入最近文件：去重、插到最前、限制 12 个。
    pub fn add_recent(&mut self, path: &str) {
        self.recent.retain(|p| p != path);          // 去重
        self.recent.insert(0, path.to_string());    // 插到最前
        self.recent.truncate(12);                   // 限制数量
        self.save();                                // 立即保存
    }
}

/// 日志文件路径：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log。
pub fn log_path() -> PathBuf {
    let base = std::env::var("USERPROFILE").unwrap_or_else(|_| ".".into()); // 用户目录
    let dir = Path::new(&base).join("XuVisionStudio").join("logs");         // 日志目录
    let _ = fs::create_dir_all(&dir);               // 确保存在
    dir.join("xu_vision.log")                       // 文件
}

/// 追加一行日志：时间 + 内容。徐某让所有模块都能调用这个全局函数。
pub fn log_line(message: &str) {
    let now = chrono::Local::now().format("%Y-%m-%d %H:%M:%S"); // 本地时间
    if let Ok(mut file) = fs::OpenOptions::new().create(true).append(true).open(log_path()) {
        let _ = writeln!(file, "{}  {}", now, message); // 追加
    }
}
