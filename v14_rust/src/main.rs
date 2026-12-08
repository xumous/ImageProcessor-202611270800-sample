// =============================================================================
// main.rs —— 程序入口：GUI / 自检 / LUT 烘焙 三种模式
// 作者：徐某
// 说明：带 --self-test 时无界面跑完整胶片管线，方便在没有显示器的机器上验证；
//       带 --lut-test 时生成 .cube；否则正常打开主窗口。
// =============================================================================
// 徐某把模块一个个登记在这里，像给剧组点名：少一个都开不了机。
mod app;                                            // 主窗口与全部界面
mod engine;                                         // 渲染流水线、水印、LUT、16 位 TIFF
mod film;                                           // 15 款胶片 + 7 款相纸
mod image_ops;                                      // 手写像素算子与直方图
mod math;                                           // 公共数学
mod params;                                         // 参数表与曲线数学
mod presets;                                        // 内置/用户预设
mod raw;                                            // RAW 内嵌 JPEG 兜底
mod settings;                                       // 设置持久化与日志
mod text;                                           // 水印文字栅格化
mod theme;                                          // 8 套主题
mod xu_image;                                       // 位图容器

use app::App;
use params::XuParams;
use settings::SettingsData;
use text::TextRenderer;
use xu_image::XuImage;

/// 自检参数：电影青橙预设 + 完整胶片链，用来验证整条流水线。
fn self_test_params() -> XuParams {
    let mut p = XuParams::default();                // 默认
    p.contrast = 18.0;                              // 对比
    p.highlights = -25.0;                           // 高光
    p.shadows = 18.0;                               // 阴影
    p.saturation = -8.0;                            // 饱和
    p.film_stock = "kodak_portra_400".into();       // 胶片
    p.film_strength = 0.6;                          // 强度
    p.grain_enabled = true;                         // 颗粒
    p.grain_amount = 14.0;
    p.vignette_enabled = true;                      // 暗角
    p.vignette_amount = 22.0;
    p.split_tone_enabled = true;                    // 分离色调
    p.split_shadow_hue = 200.0;
    p.split_shadow_sat = 22.0;
    p.split_highlight_hue = 35.0;
    p.split_highlight_sat = 18.0;
    p
}

/// 自检模式：读入 → 完整管线 → 保存，成功打印 SELF_TEST_OK。
fn run_self_test(input: &str, output: &str, sixteen: bool) -> i32 {
    let src = match XuImage::from_file(input) {
        Ok(img) => img,                             // 读入
        Err(err) => {
            println!("SELF_TEST_FAIL {}", err);     // 失败标记
            return 2;
        }
    };
    let params = self_test_params();                // 自检参数
    let tr = TextRenderer::load("Microsoft YaHei"); // 字体
    let result = engine::render_pipeline(&src, &params, &tr); // 渲染
    let save = if sixteen {
        engine::save_tiff16(&result.image, output)  // 16 位 TIFF
    } else {
        let ext = std::path::Path::new(output).extension().and_then(|e| e.to_str()).unwrap_or("png").to_lowercase();
        result.image.save(output, &ext, 95)         // 常规
    };
    match save {
        Ok(()) => {
            println!("SELF_TEST_OK {} {}x{} {:.1}ms", output, result.image.width, result.image.height, result.elapsed_ms);
            0                                       // 成功
        }
        Err(err) => {
            println!("SELF_TEST_FAIL {}", err);
            2
        }
    }
}

/// LUT 模式：烘焙 33³ .cube，成功打印 LUT_TEST_OK。
fn run_lut_test(output: &str) -> i32 {
    let params = self_test_params();                // 参数
    let tr = TextRenderer::load("Microsoft YaHei"); // 字体
    match engine::export_cube_lut(&params, output, 33, &tr) {
        Ok(()) => {
            println!("LUT_TEST_OK {}", output);     // 成功
            0
        }
        Err(err) => {
            println!("LUT_TEST_FAIL {}", err);
            1
        }
    }
}

/// 尝试创建一个“软件光栅兜底”的 wgpu 设备：没有独显时用 WARP/DX12。
/// 成功返回 Existing，失败返回 None（随后走普通枚举）。
fn try_fallback_wgpu_setup() -> Option<eframe::egui_wgpu::WgpuSetupExisting> {
    use eframe::wgpu;                            // eframe 重导出的 wgpu
    // 实例只开 DX12/Vulkan：WARP 属于 DX12 的软件适配器。
    let instance = wgpu::Instance::new(&wgpu::InstanceDescriptor {
        backends: wgpu::Backends::DX12 | wgpu::Backends::VULKAN,
        ..Default::default()
    });
    // 先强制软件适配器，再退回普通枚举。
    let options = [
        wgpu::RequestAdapterOptions {
            power_preference: wgpu::PowerPreference::LowPower,
            compatible_surface: None,
            force_fallback_adapter: true,
        },
        wgpu::RequestAdapterOptions {
            power_preference: wgpu::PowerPreference::LowPower,
            compatible_surface: None,
            force_fallback_adapter: false,
        },
    ];
    for opt in options {
        if let Some(adapter) = pollster::block_on(instance.request_adapter(&opt)) {
            let desc = wgpu::DeviceDescriptor {
                label: Some("XuVision software fallback"),
                required_features: wgpu::Features::empty(),
                required_limits: wgpu::Limits {
                    max_texture_dimension_2d: 8192,
                    ..wgpu::Limits::default()
                },
                memory_hints: wgpu::MemoryHints::default(),
            };
            if let Ok((device, queue)) = pollster::block_on(adapter.request_device(&desc, None)) {
                settings::log_line(&format!("wgpu 兜底适配器：{:?}", adapter.get_info()));
                return Some(eframe::egui_wgpu::WgpuSetupExisting { instance, adapter, device, queue });
            }
        }
    }
    None                                         // 没有可用适配器
}

/// 程序入口。
fn main() {
    // 安装 panic 钩子：即使界面线程崩溃，也把原因写进日志，方便事后排查。
    std::panic::set_hook(Box::new(|info| {
        settings::log_line(&format!("未处理异常：{}", info));
        eprintln!("未处理异常：{}", info);
    }));
    // 先拿到命令行参数；args[0] 是 exe 自己，从 1 开始看。
    let args: Vec<String> = std::env::args().collect();
    if args.len() >= 4 && args[1] == "--self-test" {
        // 无界面自检：输入、输出、可选 --16bit。
        let sixteen = args.len() >= 5 && args[4] == "--16bit";
        std::process::exit(run_self_test(&args[2], &args[3], sixteen)); // 输入、输出
    }
    if args.len() >= 3 && args[1] == "--lut-test" {
        // 无界面 LUT 烘焙。
        std::process::exit(run_lut_test(&args[2]));
    }
    // 正常 GUI：启动文件（如果给了且存在）。
    let initial = args.iter().skip(1)
        .find(|a| std::path::Path::new(a.as_str()).exists()) // 找到第一个存在的路径
        .cloned();
    let settings = SettingsData::load();            // 读设置
    let width = settings.window_width.clamp(900.0, 10000.0); // 窗口宽
    let height = settings.window_height.clamp(520.0, 10000.0); // 窗口高
    let mut wgpu_options = eframe::egui_wgpu::WgpuConfiguration::default(); // wgpu 配置
    // 先尝试自带“软件光栅兜底”：没有独显/基本显示适配器的机器也能出界面。
    if let Some(existing) = try_fallback_wgpu_setup() {
        wgpu_options.wgpu_setup = eframe::egui_wgpu::WgpuSetup::Existing(existing);
    } else if let eframe::egui_wgpu::WgpuSetup::CreateNew(create) = &mut wgpu_options.wgpu_setup {
        // 没有软件兜底时，退回自动枚举，并记录可用适配器便于排障。
        create.native_adapter_selector = Some(std::sync::Arc::new(|adapters, surface| {
            let info: Vec<String> = adapters.iter().map(|a| format!("{:?}", a.get_info())).collect();
            let _ = std::fs::write("wgpu_adapters.txt", info.join("\n"));
            for a in adapters {
                if surface.map(|s| a.is_surface_supported(s)).unwrap_or(true) {
                    return Ok(a.clone());
                }
            }
            adapters.first().cloned().ok_or_else(|| "没有可用的 wgpu 适配器".to_string())
        }));
    }
    let options = eframe::NativeOptions {
        renderer: eframe::Renderer::Wgpu,           // 先试 DX12
        wgpu_options,                               // 自定义适配器选择
        viewport: eframe::egui::ViewportBuilder::default()
            .with_inner_size([width, height])       // 恢复尺寸
            .with_min_inner_size([900.0, 520.0])    // 最小尺寸
            .with_title("光影工坊 XuVision Studio · Rust 版 · 徐某"),
        ..Default::default()
    };
    // 先跑 wgpu；失败则换 glow（OpenGL）再试一次，覆盖更多机器。
    let mut result = eframe::run_native(
        "XuVision Studio Rust",
        options.clone(),
        Box::new({
            let settings = settings.clone();
            let initial = initial.clone();
            move |cc| Ok(Box::new(App::new(cc, settings, initial))) // 第一次尝试
        }),
    );
    if result.is_err() {
        settings::log_line("wgpu 启动失败，改用 OpenGL(glow) 后端重试");
        let mut glow_options = options.clone();
        glow_options.renderer = eframe::Renderer::Glow; // 退回 OpenGL
        result = eframe::run_native(
            "XuVision Studio Rust",
            glow_options,
            Box::new({
                let settings = settings.clone();
                move |cc| Ok(Box::new(App::new(cc, settings, initial)))
            }),
        );
    }
    if let Err(err) = result {
        eprintln!("启动失败：{}", err);             // 图形环境失败时给出提示
        std::process::exit(1);
    }
}

// =============================================================================
// 压力测试：把所有特效、胶片、空间效果、CV、水印、色彩空间都跑一遍。
// 徐某用它确认“没有画面也要能证明算法链不 panic”，随 cargo test 执行。
// =============================================================================
#[cfg(test)]
mod stress_tests {
    use super::*;

    /// 造一张彩色渐变测试图。
    fn test_image() -> XuImage {
        let mut img = XuImage::new(96, 72);
        for y in 0..img.height {
            for x in 0..img.width {
                let r = (x * 255 / img.width) as u8;
                let g = (y * 255 / img.height) as u8;
                let b = ((x + y) * 255 / (img.width + img.height)) as u8;
                img.pixels[(y * img.width + x) as usize] = crate::math::argb(255, r, g, b);
            }
        }
        img
    }

    /// 全链路不崩溃测试。
    #[test]
    fn all_pipelines_run() {
        let src = test_image();
        let tr = TextRenderer::load("Microsoft YaHei");
        // 1) 13 种特效逐个跑。
        for e in 0..=13u8 {
            let mut p = XuParams::default();
            p.effect_type = e;
            p.effect_amount = 60.0;
            p.sobel_overlay = true;
            p.threshold_adaptive = true;
            p.posterize_levels = 6;
            let out = engine::render_pipeline(&src, &p, &tr).image;
            assert_eq!((out.width, out.height), (src.width, src.height));
        }
        // 2) 15 款胶片 + 相纸逐个跑。
        for f in film::films() {
            let mut p = XuParams::default();
            p.film_stock = f.id.into();
            p.film_strength = 0.8;
            p.print_stock = "kodak_portra_endura".into();
            p.edr_enabled = true;
            let _ = engine::render_pipeline(&src, &p, &tr);
        }
        // 3) 空间效果、CV、水印、几何、色彩空间、缩放一起上。
        let mut p = XuParams::default();
        p.scene_latitude_enabled = true;
        p.scene_high_room = 1.0;
        p.scene_shadow_room = 1.0;
        p.contrast_mask_enabled = true;
        p.contrast_mask_highlights = 20.0;
        p.contrast_mask_shadows = -10.0;
        p.halation_enabled = true;
        p.glare_enabled = true;
        p.diffusion_enabled = true;
        p.diffusion_type = 2;
        p.grain_enabled = true;
        p.vignette_enabled = true;
        p.cv_enabled = true;
        p.face_detect_enabled = true;
        p.face_enhance = true;
        p.mean_radius = 2;
        p.cv_tone_function = crate::params::tone_fn::PSEUDO_COLOR;
        p.wm_enabled = true;
        p.wm_text = "徐某 XuVision 2026".into();
        p.wm_tile = true;
        p.wm_rotation = 20.0;
        p.color_space = "DisplayP3".into();
        p.quarter_turns = 1;
        p.flip_h = true;
        p.straighten = 3.0;
        p.crop_enabled = true;
        p.crop_x = 0.1;
        p.crop_y = 0.1;
        p.crop_w = 0.7;
        p.crop_h = 0.7;
        p.resize_enabled = true;
        p.resize_width = 64;
        p.resize_keep_aspect = true;
        let out = engine::render_pipeline(&src, &p, &tr).image;
        assert!(out.width > 0 && out.height > 0);
        // 4) 直方图与平均色。
        let h = engine::compute_histogram(&out);
        assert!(h.max_count > 0);
        let _ = crate::image_ops::average_color(&out);
        // 5) 33³ LUT 烘焙。
        let cube = std::env::temp_dir().join("xu_vision_stress.cube");
        engine::export_cube_lut(&p, cube.to_string_lossy().as_ref(), 33, &tr).unwrap();
        assert!(cube.exists());
        // 6) 8/16 位与 ICO 保存。
        let dir = std::env::temp_dir();
        for (name, fmt) in [("t.jpg", "jpg"), ("t.png", "png"), ("t.bmp", "bmp"), ("t.tif", "tif"), ("t.ico", "ico")] {
            let path = dir.join(format!("xu_vision_{}", name));
            out.save(path.to_string_lossy().as_ref(), fmt, 90).unwrap();
            assert!(path.exists());
        }
        let tif16 = dir.join("xu_vision_t16.tif");
        engine::save_tiff16(&out, tif16.to_string_lossy().as_ref()).unwrap();
        assert!(tif16.exists());
    }
}
