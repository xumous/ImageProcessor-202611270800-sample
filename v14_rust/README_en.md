# XuVision Studio — Rust / eframe / egui Edition

> Single-file professional image processor — usage, build and release manual  
> Edition: Rust 1.100 / eframe 0.31 / egui / image 0.25 / 静态 CRT  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in Rust 1.100 / eframe 0.31 / egui / image 0.25 / 静态 CRT; every pixel algorithm is
hand-written and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten parameter tabs on the left, viewer and filmstrip in the center, histogram and curves on the right*

## 3. Complete Feature List

- Files & import: single/multiple/folder, drag-and-drop, clipboard paste, recent files, EXIF; JPG/PNG/BMP/GIF/TIF/ICO;
  RAW (ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF) fully decoded where LibRaw is available, otherwise the largest embedded JPEG
  preview is extracted.
- Film simulation: 15 films (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F,
  Cinestill 800T, Tri-X 400, HP5 Plus 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800) + 7 papers; strength, film
  exposure, auto metering, enlarger exposure, Y/M filters, preflash, EDR.
- Spatial effects: grain (amount/size/roughness/color ratio), halation, glare, diffusion (black/white/pearl), scene
  latitude, contrast mask, lens blur, vignette.
- Tone: exposure, brightness, contrast, highlights, shadows, whites, blacks, gamma, input black/white point; RGB master
  and R/G/B curves (monotone cubic, no overshoot).
- Color: white balance (2000–12000K, tint, RGB trims, gray-world auto WB), saturation, vibrance, hue shift, 8-band HSL,
  three-way color balance, split toning.
- Detail: clarity, texture, dehaze, sharpen (amount/radius/threshold), luminance denoise, chroma denoise; all
  hand-written convolution/bilateral/dark-channel algorithms.
- Effects: Gaussian blur, motion blur, radial blur, pixelate, posterize, pseudo-color, Sobel, threshold (
  fixed/adaptive), emboss, soft glow, duotone, sketch, invert.
- CV tools: custom gray weights, mean filter, gamma, five tone functions (log/invert/piecewise/posterize/pseudo-color),
  fixed/adaptive threshold, Sobel overlay, skin-tone face detection, face-region soften & brighten.
- Geometry: 90° rotation, free-angle straighten (auto-trim transparent corners), flip, crop (normalized), output resize,
  color spaces (sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020).
- Watermark: text or image; nine-grid positions and tiling; font, size, color, opacity, rotation, margin, image width
  ratio.
- Export: JPG/PNG/BMP/TIFF (8 or 16 bit)/ICO; JPEG quality, output size, filename template (%name% %film% %paper% %date%
  %time% %index%); optional 33³ .cube 3D LUT.
- Batch: add files/folders, apply preset, output folder/format/quality, per-image progress and log.
- UI & configuration: 8 themes, preview long edge, thread count, undo depth, default export settings, window geometry,
  recent files — all persisted.
- Editing: undo/redo (500 ms merge), copy/paste settings, reset all, preset save/delete/import/export, before/after
  split, zoom/pan, shortcuts, drag-and-drop.

## 4. Modules and Call Relations

![arch](docs/assets/arch.png)

|                          |                                                                                                                                                                        |
|--------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Main window**          | loads the UI, builds ten parameter tabs, wires actions/shortcuts, and manages files, undo stack, render scheduling, import/export, batch and themes.                   |
| **Parameter set**        | all fields for geometry, WB, tone, color, detail, film, effects, CV, watermark, export; JSON serialization; curve math.                                                |
| **Render engine**        | geometry → WB → exposure → film → spatial effects → tone/curves → color → detail → effects → CV → grain → watermark → color space → resize; preview cache; LUT baking. |
| **Pixel operators**      | exposure, blur, sharpen, denoise, dehaze, Sobel, threshold, pseudo-color, emboss, sketch, HSL, color balance, histogram, color spaces.                                 |
| **Film library**         | characteristic curves, color matrices, tints, preflash, Y/M filters, auto metering; 15 films + 7 papers.                                                               |
| **Face detection**       | thumbnail skin segmentation, connected components, aspect/area scoring; face soften & brighten.                                                                        |
| **Files and RAW**        | common format decoding; largest embedded JPEG fallback for RAW; hand-written 8/16-bit TIFF writer.                                                                     |
| **Presets and settings** | 8 built-ins; user preset JSON save/delete/import/export; persistent settings and recent files.                                                                         |
| **Themes and glass**     | 8 themes; Windows dark title bar; translucent panels and rounded corners.                                                                                              |
| **Widgets and dialogs**  | viewer, histogram, curve editor, glass sections, slider rows/check/combo/color, filmstrip, about/settings/export/batch.                                                |
| **Batch**                | add files/folders, apply preset, unified output, per-image progress and log.                                                                                           |
| **Self-test and LUT**    | --self-test runs the full pipeline headlessly; --lut-test bakes a 33³ .cube.                                                                                           |

## 5. Dependencies and Build (Verified)

```powershell
cargo build --release
# 静态 CRT 已由 .cargo/config.toml 中的 target-feature=+crt-static 固定
# 输出：target\x86_64-pc-windows-msvc\release\xuvision_studio.exe
Copy-Item .\target\x86_64-pc-windows-msvc\release\xuvision_studio.exe ..\..\dist\XuVisionStudio_Rust.exe -Force
```

## 6. Single-file and Zero-dependency Verification

```powershell
Get-Item .\target\x86_64-pc-windows-msvc\release\xuvision_studio.exe | Select-Object Name,Length
.\target\x86_64-pc-windows-msvc\release\xuvision_studio.exe --self-test .\docs\assets\main.png .\out.jpg
.\target\x86_64-pc-windows-msvc\release\xuvision_studio.exe --self-test .\docs\assets\main.png .\out16.tif --16bit
.\target\x86_64-pc-windows-msvc\release\xuvision_studio.exe --lut-test .\look.cube
```

- Copy the EXE alone to a Windows 10/11 x64 machine without any runtime/compiler (or a fresh VM). Double-click: opening,
  adjusting and exporting must work.
- Inspect dependencies: only system DLLs should appear, no language runtime or third-party DLLs (except editions using
  the documented side-folder release, which never write to system directories).
- Headless self-test: run --self-test input output; it completes the full pipeline and prints SELF_TEST_OK; --lut-test
  writes a .cube.

## 7. Usage and Shortcuts

1. Click “Open” or drag files into the window; multi-select is supported and the filmstrip shows thumbnails.
2. Use the left tabs: Quick for tone, Film for stock/paper, Tone for curves, Color for HSL, Detail for sharpen/denoise,
   Effects for styles, CV for algorithms, Presets for looks.
3. The histogram shows live RGB/luma; the curve editor supports RGB/R/G/B with left-drag, click-to-add and
   right-click-to-delete.
4. Press backslash for before/after split; press W for the white-balance picker and click a neutral gray area.
5. Press Ctrl+E to export; the dialog offers 16-bit TIFF, resizing, watermark and a 33³ .cube LUT.
6. Press Ctrl+B for batch processing with the current adjustments or any preset.
7. Settings and presets persist; theme, window, recent files and export options are restored on next launch.

| Key                        | Action                  |
|----------------------------|-------------------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | Open / Save / Export    |
| `Ctrl+B`                   | Batch                   |
| `Ctrl+Z / Ctrl+Y`          | Undo / Redo             |
| `Ctrl+0 / Ctrl+1`          | Fit / 100%              |
| `Ctrl++ / Ctrl+-`          | Zoom in / out           |
| `\`                        | Before/after            |
| `W / F`                    | WB picker / Face detect |
| `← / →`                    | Previous / Next         |
| `F11 / Ctrl+,`             | Fullscreen / Settings   |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | Copy / Paste settings   |

## 8. Configuration, Presets and Logs

- 设置与最近文件：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与操作都会追加）
- 内置 8 套主题与 8 个预设随程序编译；撤销层数、预览长边、线程数、窗口几何、导出目录均可持久化。
- 预览缓存键 = 参数 JSON + 预览标记 + 预览尺寸，参数未变时不会重复渲染。
- 图形后端：优先 wgpu（DX12/Vulkan），失败自动退回 OpenGL(glow)；两者都不可用时程序给出“启动失败”提示。

## 9. Troubleshooting

- RAW will not open: full decode is tried first, then the largest embedded JPEG; if both fail, verify the file or export
  DNG/TIFF with vendor software.
- Glass is not blurred: enable Settings → Personalization → Colors → Transparency effects; RDP/some VMs do not support
  DWM blur but transparency remains.
- TIFF will not open: the writer produces standard uncompressed RGB TIFF; use PNG if a viewer refuses it.
- Export is slow: full-resolution CPU per-pixel processing; ~10 s for 24 MP is normal. Tune with the reduced preview
  first.
- Text looks soft: keep Windows scaling at 100%–150%; the app is high-DPI aware.

## 10. License and Third-party

Released under GPL-3.0-or-later; third-party components (Qt, LibRaw, etc.) follow their own licenses. Film/paper names
describe looks only; trademarks belong to their owners. Author: 徐某 (Xu Mou).

## 11. Directory Structure

```text
v14_rust/
├─ Cargo.toml                工程清单：eframe/egui、image、serde、rfd、fontdue、exif、rayon、chrono、arboard
├─ .cargo/config.toml        固定 x86_64-pc-windows-msvc + 静态 CRT（零依赖单 EXE）
├─ src/main.rs               入口：GUI / --self-test / --lut-test
├─ src/math.rs               公共数学：钳制/插值/色彩空间/HSV/色温/噪声
├─ src/params.rs             参数表、曲线数学、JSON 序列化与缓存键
├─ src/xu_image.rs           位图容器、缩放/旋转/裁剪/保存/混合
├─ src/raw.rs                RAW 内嵌最大 JPEG 预览提取
├─ src/image_ops.rs          全部手写像素算子 + 直方图
├─ src/film.rs               15 款胶片 + 7 款相纸资料与渲染
├─ src/engine.rs             渲染流水线、水印、人脸、LUT、16 位 TIFF
├─ src/text.rs               水印文字栅格化与旋转合成（fontdue）
├─ src/presets.rs            内置/用户预设的保存、删除、导入、导出
├─ src/settings.rs           设置持久化与日志
├─ src/theme.rs              8 套主题与 egui 视觉样式
├─ src/app.rs                主窗口：10 页签、撤销、渲染调度、导入导出、批处理
├─ docs/assets/              main.png 与 arch.png（文档配图）
├─ README*.md                七语 Markdown 文档
├─ README*.docx              七语 Word 文档
└─ README*.ppt(x)            七语 PPT 文档
```

## 12. Notes for This Edition

本版使用 Rust 1.100 与 MSVC 目标，.cargo/config.toml 强制静态 CRT，产物是单个 EXE：目标机器无需安装 VC++ 运行库或任何 Rust
组件。界面用 eframe/egui 从零搭建（无设计器、无 WebView），全部像素算法为手写实现，没有 OpenCV/ImageMagick。RAW
解码采用“常规解码 → 内嵌最大 JPEG 预览”的兜底策略；能接入 LibRaw 的版本可获得完整 RAW 解码。自检与 LUT
命令已在本机实际执行并通过（SELF_TEST_OK / LUT_TEST_OK）。

---

**Executable**: XuVisionStudio_Rust.exe