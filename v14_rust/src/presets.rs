// =============================================================================
// presets.rs —— 内置/用户预设
// 作者：徐某
// 说明：预设就是一份完整的 XuParams 快照。内置 8 个随程序发布；用户预设存 JSON，
//       文件名做非法字符替换，内容包含 author=徐某 字段，方便溯源。
// =============================================================================
use crate::params::XuParams;
use std::fs;
use std::path::{Path, PathBuf};

/// 一个预设：名称 + 是否内置 + 参数。
#[derive(Clone)]
pub struct Preset {
    /// 预设名。
    pub name: String,
    /// 是否内置（内置不可删除）。
    pub builtin: bool,
    /// 参数快照。
    pub params: XuParams,
}

/// 用户预设目录：%APPDATA%\XuMou Studio\XuVisionStudio\presets。
pub fn preset_directory() -> PathBuf {
    let base = std::env::var("APPDATA").unwrap_or_else(|_| {
        // 极端情况下没有 APPDATA，就退到用户主目录。
        std::env::var("USERPROFILE").unwrap_or_else(|_| ".".into())
    });
    let dir = Path::new(&base).join("XuMou Studio").join("XuVisionStudio").join("presets"); // 子目录
    let _ = fs::create_dir_all(&dir);               // 自动创建
    dir                                             // 返回
}

/// 内置 8 个预设，参数与原作 xu_presets.cpp 一致。
pub fn builtin_presets() -> Vec<Preset> {
    let mut list: Vec<Preset> = Vec::new();         // 结果
    // 1. 自然通透
    let mut p1 = XuParams::default();
    p1.exposure = 0.15; p1.contrast = 12.0; p1.highlights = -18.0; p1.shadows = 22.0;
    p1.saturation = 6.0; p1.vibrance = 18.0; p1.clarity = 10.0; p1.sharpen_amount = 35.0;
    p1.denoise_luma = 10.0; p1.vignette_enabled = true; p1.vignette_amount = 12.0;
    list.push(Preset { name: "自然通透".into(), builtin: true, params: p1 });
    // 2. 电影青橙
    let mut p2 = XuParams::default();
    p2.contrast = 18.0; p2.highlights = -25.0; p2.shadows = 18.0; p2.saturation = -8.0;
    p2.color_balance_shadow[1] = 4.0; p2.color_balance_shadow[2] = 14.0;
    p2.color_balance_high[0] = 12.0; p2.color_balance_high[1] = 4.0;
    p2.split_tone_enabled = true; p2.split_shadow_hue = 200.0; p2.split_shadow_sat = 22.0;
    p2.split_highlight_hue = 35.0; p2.split_highlight_sat = 18.0;
    p2.film_stock = "kodak_portra_400".into(); p2.film_strength = 0.6;
    p2.grain_enabled = true; p2.grain_amount = 14.0; p2.vignette_enabled = true; p2.vignette_amount = 22.0;
    list.push(Preset { name: "电影青橙".into(), builtin: true, params: p2 });
    // 3. 黑白经典
    let mut p3 = XuParams::default();
    p3.saturation = -100.0; p3.contrast = 26.0; p3.highlights = -20.0; p3.shadows = 14.0;
    p3.clarity = 22.0; p3.film_stock = "kodak_trix_400".into(); p3.film_strength = 0.85;
    p3.grain_enabled = true; p3.grain_amount = 30.0; p3.grain_size = 1.2;
    p3.vignette_enabled = true; p3.vignette_amount = 28.0;
    list.push(Preset { name: "黑白经典".into(), builtin: true, params: p3 });
    // 4. 暖阳胶片
    let mut p4 = XuParams::default();
    p4.temperature = 5600.0; p4.tint = 6.0; p4.exposure = 0.25; p4.contrast = 10.0; p4.saturation = 10.0;
    p4.film_stock = "kodak_gold_200".into(); p4.film_strength = 0.9;
    p4.halation_enabled = true; p4.halation_amount = 26.0;
    p4.grain_enabled = true; p4.grain_amount = 20.0;
    p4.glare_enabled = true; p4.glare_amount = 12.0;
    list.push(Preset { name: "暖阳胶片".into(), builtin: true, params: p4 });
    // 5. 冷调风光
    let mut p5 = XuParams::default();
    p5.temperature = 7200.0; p5.contrast = 20.0; p5.highlights = -30.0; p5.shadows = 26.0;
    p5.vibrance = 24.0; p5.clarity = 26.0; p5.dehaze = 18.0;
    p5.film_stock = "fujifilm_velvia_50".into(); p5.film_strength = 0.55;
    p5.vignette_enabled = true; p5.vignette_amount = 16.0;
    list.push(Preset { name: "冷调风光".into(), builtin: true, params: p5 });
    // 6. 高对比街拍
    let mut p6 = XuParams::default();
    p6.contrast = 34.0; p6.highlights = -35.0; p6.shadows = 10.0; p6.blacks = -25.0;
    p6.clarity = 30.0; p6.saturation = -5.0; p6.grain_enabled = true; p6.grain_amount = 22.0;
    p6.film_stock = "cinestill_800t".into(); p6.film_strength = 0.4;
    p6.vignette_enabled = true; p6.vignette_amount = 30.0;
    list.push(Preset { name: "高对比街拍".into(), builtin: true, params: p6 });
    // 7. 柔光人像
    let mut p7 = XuParams::default();
    p7.exposure = 0.2; p7.highlights = -12.0; p7.shadows = 16.0; p7.vibrance = 10.0; p7.clarity = -8.0;
    p7.diffusion_enabled = true; p7.diffusion_type = 0; p7.diffusion_strength = 28.0;
    p7.film_stock = "kodak_portra_400".into(); p7.film_strength = 0.75; p7.face_enhance = true;
    list.push(Preset { name: "柔光人像".into(), builtin: true, params: p7 });
    // 8. 赛博霓虹
    let mut p8 = XuParams::default();
    p8.contrast = 22.0; p8.saturation = 30.0; p8.vibrance = 20.0;
    p8.color_balance_shadow[0] = 10.0; p8.color_balance_shadow[2] = 25.0; p8.color_balance_high[2] = 15.0;
    p8.split_tone_enabled = true; p8.split_shadow_hue = 280.0; p8.split_shadow_sat = 30.0;
    p8.split_highlight_hue = 190.0; p8.split_highlight_sat = 25.0;
    p8.glare_enabled = true; p8.glare_amount = 30.0; p8.grain_enabled = true; p8.grain_amount = 18.0;
    list.push(Preset { name: "赛博霓虹".into(), builtin: true, params: p8 });
    list                                            // 返回
}

/// 全部预设：内置 + 用户（同名时用户覆盖内置）。
pub fn all_presets() -> Vec<Preset> {
    let mut list = builtin_presets();               // 先放内置
    if let Ok(entries) = fs::read_dir(preset_directory()) {
        for entry in entries.flatten() {
            let path = entry.path();                // 文件路径
            if path.extension().and_then(|e| e.to_str()) != Some("json") {
                continue;                           // 只认 JSON
            }
            let Ok(text) = fs::read_to_string(&path) else { continue }; // 读失败跳过
            let Ok(value) = serde_json::from_str::<serde_json::Value>(&text) else { continue }; // 解析失败跳过
            let name = value.get("name").and_then(|v| v.as_str())
                .map(|s| s.to_string())
                .unwrap_or_else(|| path.file_stem().and_then(|s| s.to_str()).unwrap_or("preset").to_string()); // 名称
            let params = value.get("params").map(XuParams::from_json).unwrap_or_default(); // 参数
            let preset = Preset { name: name.clone(), builtin: false, params };
            // 同名覆盖内置；否则追加。
            if let Some(slot) = list.iter_mut().find(|p| p.name == name) {
                *slot = preset;
            } else {
                list.push(preset);
            }
        }
    }
    list                                            // 返回
}

/// 只取名称列表，供 UI 下拉框。
pub fn preset_names() -> Vec<String> {
    all_presets().into_iter().map(|p| p.name).collect() // 取名字
}

/// 按名称取参数；找不到返回默认参数。
pub fn by_name(name: &str) -> Option<XuParams> {
    all_presets().into_iter().find(|p| p.name == name).map(|p| p.params) // 命中即返回
}

/// 内部：把名称里的非法字符换成下划线。
fn safe_name(name: &str) -> String {
    let mut safe: String = name.trim().chars().map(|ch| {
        if "\\/:*?\"<>|".contains(ch) { '_' } else { ch } // 非法字符替换
    }).collect();
    if safe.is_empty() {
        safe = "preset".into();                     // 防空
    }
    safe
}

/// 保存用户预设。
pub fn save(name: &str, parameters: &XuParams) -> Result<(), String> {
    if name.trim().is_empty() {
        return Err("预设名称不能为空".into());      // 校验
    }
    let mut root = serde_json::Map::new();          // 根对象
    root.insert("name".into(), serde_json::Value::String(name.trim().into())); // 名称
    root.insert("author".into(), serde_json::Value::String("徐某".into()));    // 署名
    root.insert("version".into(), serde_json::Value::from(1));                 // 版本
    root.insert("params".into(), parameters.to_json());                        // 参数
    let text = serde_json::to_string_pretty(&serde_json::Value::Object(root))
        .map_err(|e| e.to_string())?;               // 美化输出
    let path = preset_directory().join(format!("{}.json", safe_name(name)));   // 路径
    fs::write(path, text).map_err(|e| e.to_string()) // 写文件
}

/// 删除用户预设（内置不可删）。
pub fn delete(name: &str) -> Result<(), String> {
    if builtin_presets().iter().any(|p| p.name == name) {
        return Err("内置预设不可删除".into());     // 保护内置
    }
    let path = preset_directory().join(format!("{}.json", safe_name(name))); // 路径
    if !path.exists() {
        return Err("找不到该预设".into());          // 不存在
    }
    fs::remove_file(path).map_err(|e| e.to_string()) // 删除
}

/// 导出预设到指定路径。
pub fn export_file(name: &str, parameters: &XuParams, path: &str) -> Result<(), String> {
    let mut root = serde_json::Map::new();          // 根对象
    root.insert("name".into(), serde_json::Value::String(name.into()));
    root.insert("author".into(), serde_json::Value::String("徐某".into()));
    root.insert("params".into(), parameters.to_json());
    let text = serde_json::to_string_pretty(&serde_json::Value::Object(root))
        .map_err(|e| e.to_string())?;               // 美化
    fs::write(path, text).map_err(|e| e.to_string()) // 写
}

/// 从文件导入预设：返回 (名称, 参数)。
pub fn import_file(path: &str) -> Result<(String, XuParams), String> {
    let text = fs::read_to_string(path).map_err(|e| e.to_string())?; // 读
    let value: serde_json::Value = serde_json::from_str(&text).map_err(|e| e.to_string())?; // 解析
    let name = value.get("name").and_then(|v| v.as_str())
        .map(|s| s.to_string())
        .unwrap_or_else(|| Path::new(path).file_stem().and_then(|s| s.to_str()).unwrap_or("导入预设").to_string()); // 名称
    let params = value.get("params").map(XuParams::from_json).unwrap_or_default(); // 参数
    Ok((name, params))                              // 返回
}
