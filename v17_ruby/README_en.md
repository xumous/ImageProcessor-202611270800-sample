# XuVision Studio — Ruby 3.3 / Local Web UI Edition

> Single-folder desktop image processor — usage, build and release manual  
> Edition: Ruby 3.3.6 (RubyInstaller) / 本地 HTTP 服务 / GDI+ (fiddle) / C# 启动器 (csc)  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in Ruby 3.3.6 (RubyInstaller) / 本地 HTTP 服务 / GDI+ (fiddle) / C# 启动器 (csc); every pixel
algorithm is hand-written and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten parameter tabs on the left, viewer and filmstrip in the center, histogram and curves on the right,
status bar at the bottom (Ruby service + local web UI)*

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
# 1) 安装 Ruby 3.3（只需一次；RubyInstaller 静默安装到 C:\ruby33）
Start-Process -FilePath .\rubyinstaller-3.3.6-1-x64.exe -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/DIR="C:\ruby33"' -Wait
C:\ruby33\bin\ruby.exe -v
# 2) 构建：复制 Ruby 运行时 + 源码 + 图标，再用 csc 编译启动器
cd versions\v17_ruby
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
# 输出：dist\XuVisionStudio_Ruby.exe（311,808 字节）与 dist\XuVisionStudio_Ruby_release\（约 39.4 MB）
# Ruby 代码无需编译；启动器由 C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe 编译。
```

## 6. Single-file and Zero-dependency Verification

```powershell
& .\dist\XuVisionStudio_Ruby.exe --self-test .\versions\v01_python_tk\_sample_photo.jpg .\versions\v17_ruby\build\exe_selftest.jpg
# SELF_TEST_OK ... 1200x800；PIL：JPEG 1200×800，178,784 字节
& .\dist\XuVisionStudio_Ruby.exe --self-test .\versions\v01_python_tk\_sample_photo.jpg .\versions\v17_ruby\build\exe_selftest16.tif --16bit
# SELF_TEST_OK ... 1200x800；PIL：RGB、BitsPerSample=(16,16,16)、不压缩，5,760,152 字节
& .\dist\XuVisionStudio_Ruby.exe --lut-test .\versions\v17_ruby\build\exe_look.cube
# LUT_TEST_OK；1,006,329 字节，LUT_3D_SIZE 33
Start-Process .\dist\XuVisionStudio_Ruby.exe -ArgumentList '.\versions\v01_python_tk\_sample_photo.jpg'
# 数秒后出现 Chromium 应用窗口（Edge / Chrome / Playwright Chromium），标题：光影工坊 XuVision Studio · Ruby 版 · 徐某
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
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与 HTTP/渲染失败会追加）
- 内置 8 套主题与 8 个预设随程序发布；撤销层数、预览长边、导出参数、窗口/最近文件均可持久化。
- 界面采用“Ruby 本地服务 + 浏览器应用窗口”：RubyInstaller 默认不带 Tk，按交付规则允许的路线改用等价本地 Web UI；服务只监听
  127.0.0.1 随机端口。
- 预览长边在 Ruby 版上限 480 像素（纯 Ruby CPU 逐像素），导出始终使用原图；胶片在预览里烘焙为 33³ LUT，导出使用逐像素公式。
- 图像编解码调用系统 gdiplus.dll（JPG/PNG/BMP/GIF/TIFF/ICO）；不安装任何第三方图像库。
- RAW 只提取相机内嵌的最大 JPEG 预览，不做去马赛克；完整 RAW 解码需要 LibRaw 版本。
- 16 位 TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目）；33³ .cube 只烘焙逐像素色彩变换，不烘焙空间效果。
- 打包采用“单 EXE + 同级 release 目录”的释放路线：运行时只放在 dist\XuVisionStudio_Ruby_release，不写系统目录、不写注册表。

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
v17_ruby/
├─ main.rb                  入口：GUI / --self-test / --lut-test / 打开浏览器
├─ lib/xu_math.rb           钳制/插值/sRGB/HSV/色温/哈希噪声/矩阵求逆
├─ lib/xu_params.rb         128 个参数、曲线数学、JSON、10 页签界面描述
├─ lib/xu_bitmap.rb         RGBA 字节串、双线性缩放/旋转/裁剪/PNG 编码
├─ lib/xu_gdi.rb            fiddle 调 GDI+：解码/编码/文字水印/剪贴板/对话框
├─ lib/xu_ops.rb            手写像素算子：模糊/锐化/降噪/去雾/Sobel/HSL…
├─ lib/xu_film.rb           15 胶片 + 7 相纸、特性曲线、33³ 预览 LUT
├─ lib/xu_engine.rb         渲染流水线、水印、人脸、16 位 TIFF、.cube
├─ lib/xu_presets.rb        内置/用户预设的保存、删除、导入、导出
├─ lib/xu_settings.rb       设置持久化、目录约定、日志
├─ lib/xu_server.rb         本地 HTTP 服务、状态机、渲染线程、批处理
├─ ui/index.html            ｜ 10 页签 / 查看器 / 直方图 / 曲线 / 模态框
├─ ui/app.js                ｜ 控件生成、预览取图、交互与快捷键
├─ ui/style.css             ｜ 8 套主题、玻璃面板、响应式布局
├─ launcher/Launcher.cs     原生启动器源码（csc 编译）
├─ build.ps1                打包脚本
├─ docs/assets/             main.png（真实 GUI 截图）与 arch.png（架构图）
├─ build/                   自检产物（selftest.jpg / selftest16.tif / look.cube）
└─ README*.md/docx/ppt(x)    七语文档
```

## 12. Notes for This Edition

本版使用 Ruby 3.3.6 独立实现。RubyInstaller 默认不带 Tk，因此按规格允许的“Ruby 服务 + 本地网页 UI”路线实现桌面界面：Ruby
负责全部像素算法、参数、撤销、预设、导出与批处理，网页只做控件与画布渲染，浏览器以 --app 应用窗口运行。图像编解码通过 fiddle
调用系统 gdiplus.dll（JPG/PNG/BMP/GIF/TIFF/ICO），文字水印也由 GDI+
绘制；所有像素算法（曝光、盒式/高斯/动感/径向模糊、反锐化、双边降噪、暗通道去雾、Sobel、伪彩色、浮雕、素描、双色调、HSL
八色区、三色调平衡、分离色调、胶片特性曲线、颗粒、光晕、眩光、柔光镜、场景宽容度、对比遮罩、黑场/白场/曲线、色彩空间矩阵等）均为手写
Ruby，不依赖 OpenCV/ImageMagick。预览把胶片烘焙为 33³ LUT 并限制长边 480 像素以保证响应，导出使用原图与逐像素公式。RAW
采用“常规解码失败 → 扫描文件内最大内嵌 JPEG”兜底。16 位 TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目），33³ .cube
只烘焙逐像素色彩变换。--self-test、--16bit、--lut-test 已在源码与打包后的 EXE 上实际执行通过（输出见 build.log 与 verify
命令）。打包采用单 EXE + 同级 release 目录，不写系统目录/注册表。

---

**Executable**: XuVisionStudio_Ruby.exe