# XuVision Studio — Go / lxn/walk Edition

> Single-file professional image processor — usage, build and release manual  
> Edition: Go 1.23.6 / github.com/lxn/walk / 纯 Go（无 cgo）  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in Go 1.23.6 / github.com/lxn/walk / 纯 Go（无 cgo）; every pixel algorithm is hand-written and
the UI, features and algorithm chain match the reference.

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
$env:PATH='C:\Tools\go\bin;'+$env:PATH
$env:GOPATH='C:\Tools\gopath'; $env:GOCACHE='C:\Tools\gocache'
$env:GOTOOLCHAIN='local'
cd versions\v13_go
rsrc.exe -manifest xu.manifest -ico app.ico -o rsrc.syso -arch amd64
go build -ldflags "-H windowsgui -s -w" -o XuVisionStudio_Go.exe .
# 输出：XuVisionStudio_Go.exe（约 7.4 MB，纯 Go 单文件，无 cgo、无运行时）
Copy-Item .\XuVisionStudio_Go.exe ..\..\dist\XuVisionStudio_Go.exe -Force
```

## 6. Single-file and Zero-dependency Verification

```powershell
Start-Process .\XuVisionStudio_Go.exe -ArgumentList '--self-test','sample.png','out.jpg' -Wait
Start-Process .\XuVisionStudio_Go.exe -ArgumentList '--self-test','sample.png','out16.tif','--16bit' -Wait
Start-Process .\XuVisionStudio_Go.exe -ArgumentList '--lut-test','look.cube' -Wait
Get-Item out.jpg,out16.tif,look.cube | Select-Object Name,Length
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
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常会追加记录）
- 内置 8 套主题与 8 个预设随程序编译；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 依赖已 vendor 到 vendor/ 目录，离线执行 go build 也能完成编译。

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
v13_go/
├─ main.go                入口：GUI / --self-test / --lut-test
├─ xu_math.go             公共数学：钳制/插值/色彩空间/HSV/噪声
├─ xu_params.go           参数表、曲线数学、JSON 序列化
├─ xu_bitmap.go           位图容器、缩放/旋转/裁剪/编解码、ICO 写出
├─ xu_raw.go              RAW 内嵌最大 JPEG 预览提取、剪贴板 DIB 解码
├─ xu_imageops.go         全部手写像素算子 + 直方图
├─ xu_film.go             15 款胶片 + 7 款相纸资料与渲染
├─ xu_engine.go           渲染流水线、水印、人脸、LUT、16 位 TIFF
├─ xu_presets.go          内置/用户预设、设置持久化、日志
├─ xu_widgets.go          直方图、曲线编辑器、查看器、胶片条（自绘）
├─ xu_mainform.go         主窗口：10 页签、撤销、渲染调度、导入导出
├─ xu_dialogs.go          关于/设置/导出/批量/颜色/输入框
├─ xu.manifest            Common Controls v6 + 高 DPI 清单
├─ rsrc.syso              rsrc 生成的图标与清单资源
├─ app.ico                应用图标
├─ vendor/                lxn/walk、lxn/win、x/image 等依赖源码
├─ docs/assets/           main.png 与 arch.png（文档配图）
├─ README*.md             七语 Markdown 文档
├─ README*.docx           七语 Word 文档
└─ README*.ppt(x)         七语 PPT 文档
```

## 12. Notes for This Edition

本版使用 Go 1.23.6 + github.com/lxn/walk 独立实现，编译参数 -H windowsgui -s -w，目标机器无需安装任何运行时或第三方
DLL。全部像素算法（曝光、模糊、锐化、降噪、去雾、Sobel、阈值、伪彩色、浮雕、素描、HSL、颜色平衡、直方图、色彩空间、16 位 TIFF、33³ .cube
LUT）均为手写，不依赖 OpenCV/ImageMagick。RAW 采用“常规解码 → 内嵌最大 JPEG 预览”的兜底策略。界面 10 个页签、8
套主题、撤销重做、预设管理、批处理、拖放与剪贴板粘贴全部实现。由于少数精简系统/无桌面会话下 Win32 的 TTM_ADDTOOL 会返回失败，本版对
vendor 中的 walk 提示气泡做了“失败即降级、不阻断控件创建”的兼容处理（不影响任何编辑与导出功能）。--self-test 与 --lut-test
已在本机实际执行并通过（SELF_TEST_OK / LUT_TEST_OK）。

---

**Executable**: XuVisionStudio_Go.exe