# XuVision Studio — Cangjie Edition

> A professional image processor implemented in Cangjie — usage, build and release manual  
> Edition: 仓颉 1.2.1 (cjnative) + std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in 仓颉 1.2.1 (cjnative) + std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件; every
pixel algorithm is hand-written and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: menu and toolbar, ten parameter tabs on the left, viewer and filmstrip in the centre, histogram and RGB
curves on the right, status bar at the bottom*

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
# 1) 安装仓颉 SDK（本文实测 1.2.1 cjnative）到 C:\cangjie，并确认 cjc 可用：
C:\cangjie\envsetup.bat
cjc --version    # Cangjie Compiler: 1.2.1 (cjnative), Target: x86_64-w64-mingw32
# 2) 一键构建（内部会设置 CANGJIE_HOME/PATH、-O2 优化、--static 静态链接、链接 gdiplus）：
cd versions\v19_cangjie
powershell -ExecutionPolicy Bypass -File build.ps1
# 3) 等价的真实编译命令（路径按工作区根目录展开）：
C:\cangjie\bin\cjc.exe -O2 --static -Woff unused -Woff deprecated src\main.cj src\xu_common.cj src\xu_params.cj src\xu_image.cj src\xu_ops.cj src\xu_ops_color.cj src\xu_film.cj src\xu_engine.cj src\xu_ui.cj src\xu_page.cj -L C:\Windows\System32 -l gdiplus -o build\XuVisionStudio_Cangjie.exe
copy /Y build\XuVisionStudio_Cangjie.exe ..\..\dist\XuVisionStudio_Cangjie.exe
# 实测：EXITCODE 0，产物约 28.69 MB（27.4 MiB）；--static 后目标机无需任何仓颉运行库 DLL。
```

## 6. Single-file and Zero-dependency Verification

```powershell
Get-Item ..\..\dist\XuVisionStudio_Cangjie.exe | Select-Object Name,Length
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--self-test','..\v03_c_win32\sample.jpg','.\build\selftest.png' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--self-test','..\v03_c_win32\sample.jpg','.\build\selftest16.tif','--16bit' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--lut-test','.\build\look.cube' -Wait -PassThru; $p.ExitCode
# 实测输出：SELF_TEST_OK ... 800 x 600 / SELF_TEST_OK ... 800 x 600 / LUT_TEST_OK ...
python -c "from PIL import Image; im=Image.open('build/selftest.png'); print(im.size, im.mode)"    # (800, 600) RGBA
python -c "import tifffile; a=tifffile.imread('build/selftest16.tif'); print(a.dtype, a.shape)"  # uint16 (600, 800, 3)
python -c "print(len(open('build/look.cube').read().splitlines()))"                              # 35941 = 33^3 + 4
# GUI 实测：python build\gui_test.py（Playwright/Chromium）打开图片、拖动滑块、切页签、导出 PNG；docs/assets/main.png 即真实截图。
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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json（主题、玻璃透明度、预览长边、线程数、撤销层数、导出参数、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json，另有 index.txt 保存预设名索引（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/导出/RAW 兜底/自检/请求失败都会追加）
- 界面服务默认端口 18119，被占用时自动顺延到 18119..18130；--port 可指定，--no-browser 禁止自动打开浏览器。
- 全部参数写入同一份 XuParams 快照：撤销/重做、预设、批量、导出只操作参数表，原图永不被修改。
- 胶片与相纸资料编译进 EXE，数值与 shared/data/films.json 一致；内置 8 个预设与 shared/data/presets.json 一致。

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
v19_cangjie/
├─ build.ps1                    仓颉 SDK 环境 + cjc -O2 --static 构建（实测通过，产物单 EXE）
├─ src/main.cj                  GUI / --self-test / --lut-test 入口，命令行解析
├─ src/xu_common.cj             数学、颜色、哈希噪声、迷你 JSON、文件路径、日志
├─ src/xu_params.cj             全部参数、单调三次曲线、参数 JSON、内置预设
├─ src/xu_image.cj              图像容器、GDI+ FFI 编解码、几何、16 位 TIFF、ICO、TGA/PNM、EXIF、RAW 兜底、文字水印
├─ src/xu_ops.cj                曝光/白平衡/亮度对比/模糊/锐化/降噪/去雾/卷积/特效/颗粒等算子
├─ src/xu_ops_color.cj          HSL 八色区、分离色调、色彩平衡、直方图、色彩空间、人脸、水印调度
├─ src/xu_film.cj               15 款胶片 + 7 款相纸资料与胶片渲染
├─ src/xu_engine.cj             完整流水线、预设、设置、33³ LUT、文件名模板、批处理
├─ src/xu_ui.cj                 std.net HTTP 服务、API 路由、状态管理、目录枚举
├─ src/xu_page.cj               内嵌 HTML/CSS/JS 前端（10 页签 / 8 主题 / 曲线 / 直方图）
├─ docs/assets/main.png         Playwright 实测截图（1440×900）
├─ docs/assets/arch.png         仓颉模块架构图
├─ docs/assets/theme_dark.png   深色主题实测截图
├─ docs_config.json             文档生成配置（含真实 cjc 命令与验证输出）
├─ build.log                    实际构建与自检日志
└─ README*.md/.docx/.pptx       七语文档（由 shared/scripts/make_docs.py 生成）
```

## 12. Notes for This Edition

本版采用路线 B：仓颉标准库 std.net 启动本地 HTTP 服务，浏览器承载界面，算法与状态全部在仓颉里。图像编解码与文字水印通过
foreign func 调用 Win32 GDI+（JPG/PNG/BMP/GIF/TIF/ICO）；TGA、PNM 为仓颉自解码，RAW 采用扫描最大内嵌 JPEG 预览的兜底方案，WEBP
无解码器（会明确报错）。16 位 TIFF 与 ICO 为手写写出。构建使用 cjc -O2 --static，已实测在干净 PATH 下独立运行。界面覆盖 10
页签、全部参数、15 胶片 + 7 相纸、RGB/通道曲线、直方图、特效 0..13、视觉工具、水印、几何、JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³
.cube、预设、撤销重做、8 套主题、快捷键、拖放/上传、批量、EXIF 与日志。诚实限制：浏览器界面而非自绘 Win32 窗口；目录枚举借用
PowerShell（仓颉 1.2.1 std.fs 无 readDir）；线程数设置仅持久化，渲染仍单线程；预览渲染为同步阻塞。--self-test、--16bit、--lut-test
与 HTTP 导出/批处理均已实跑并通过，截图与架构图见 docs/assets。

---

**Executable**: XuVisionStudio_Cangjie.exe