# XuVision Studio — VB.NET / .NET 10 WinForms Edition

> Single-file professional image processor — usage, build and release manual  
> Edition: VB.NET 16 / .NET 10 / WinForms / GDI+  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in VB.NET 16 / .NET 10 / WinForms / GDI+; every pixel algorithm is hand-written and the UI,
features and algorithm chain match the reference.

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
dotnet build -c Release
dotnet publish -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:EnableCompressionInSingleFile=true -o publish
# 输出：publish\XuVisionStudio_VB.exe（52,752,844 字节，自包含单文件）
```

## 6. Single-file and Zero-dependency Verification

```powershell
Get-Item .\publish\XuVisionStudio_VB.exe | Select-Object Name,Length
.\publish\XuVisionStudio_VB.exe --self-test .\sample.jpg .\out.jpg
.\publish\XuVisionStudio_VB.exe --self-test .\sample.jpg .\out16.tif --16bit
.\publish\XuVisionStudio_VB.exe --lut-test .\look.cube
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

- Settings and recent files: %APPDATA%\XuMou Studio\XuVisionStudio\settings.json
- User presets: %APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json (with author=徐某)
- Logs: %USERPROFILE%\XuVisionStudio\logs\xu_vision.log (unhandled exceptions are appended)
- Eight themes and eight built-in presets are compiled in; undo depth, preview edge, thread count and window geometry
  are persisted.
- Film/paper data matches the shared films.json and is embedded at build time, so the runtime has zero external
  dependencies.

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
v12_vb_winforms/
├─ XuVision.VB.vbproj        VB 工程文件（单文件发布配置、图标、嵌入资源）
├─ Program.vb                入口：GUI / --self-test / --lut-test
├─ XuMath.vb                 公共数学：钳制/插值/色彩空间/HSV/噪声
├─ XuParams.vb               参数表、曲线数学、JSON 序列化
├─ XuBitmap.vb               位图容器、缩放/旋转/裁剪/保存/混合
├─ XuRaw.vb                  RAW 内嵌最大 JPEG 预览提取
├─ XuImageOps.vb             全部手写像素算子 + 直方图
├─ XuFilm.vb                 15 款胶片 + 7 款相纸资料与渲染
├─ XuEngine.vb               渲染流水线、水印、人脸、LUT、16 位 TIFF
├─ XuPresets.vb              内置/用户预设的保存、删除、导入、导出
├─ XuWidgets.vb              直方图、曲线编辑器、查看器、胶片条、滑块行
├─ XuMainForm.vb             主窗口：10 页签、撤销、渲染调度、导入导出
├─ XuDialogs.vb              关于/设置/导出/批量 + 设置持久化
├─ docs/assets/              main.png 与 arch.png（文档配图）
├─ sample.jpg                自检用测试图（1600×1000）
├─ README*.md                七语 Markdown 文档
├─ README*.docx              七语 Word 文档
└─ README*.ppt(x)            七语 PPT 文档
```

## 12. Notes for This Edition

本版是 C# 参考实现的逐函数 VB.NET 翻译：10 个页签、全部参数、15 款胶片/7 款相纸、13 种特效、曲线、HSL 八色区、人脸定位、水印、批处理、预设、8
套主题、33³ .cube LUT 与 16 位 TIFF 全部保留。每行 VB 代码都带中文注释并署名徐某（小说口吻）。使用 .NET 10 自包含单文件发布，目标机器无需安装
.NET 运行时；界面全部由代码构建，像素算法全部手写，不依赖 OpenCV/ImageMagick。自检与 LUT
命令已在本机实际执行并通过（SELF_TEST_OK / LUT_TEST_OK）。

---

**Executable**: XuVisionStudio_VB.exe