# XuVision Studio — C++17 / Win32 Native Edition

> Single-file professional image processor — usage, build and release manual  
> Edition: C++17 / Win32 / GDI+ / MSVC 14.50 / MT 静态运行库  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in C++17 / Win32 / GDI+ / MSVC 14.50 / MT 静态运行库; every pixel algorithm is hand-written
and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten parameter tabs on the left, viewer and filmstrip in the center, histogram and curves on the right,
status bar at the bottom (real screenshot)*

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
cd versions\v08_cpp_vs
.\build.bat
# 或者使用 Visual Studio 工程（实测通过）：
"C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" XuVision.vcxproj /p:Configuration=Release /p:Platform=x64 /m
copy /Y build\XuVisionStudio_CPP.exe ..\..\dist\XuVisionStudio_CPP.exe
# 输出：build\XuVisionStudio_CPP.exe（约 1.26 MB，/MT 单文件，无第三方 DLL）
```

## 6. Single-file and Zero-dependency Verification

```powershell
Get-Item .\build\XuVisionStudio_CPP.exe | Select-Object Name,Length
.\build\XuVisionStudio_CPP.exe --self-test ..\v02_java_swing\build\selftest.jpg .\build\final_selftest.jpg
.\build\XuVisionStudio_CPP.exe --self-test ..\v02_java_swing\build\selftest.jpg .\build\final_selftest16.tif --16bit
.\build\XuVisionStudio_CPP.exe --lut-test .\build\final_look.cube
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

- 设置与最近文件：%USERPROFILE%\XuVisionStudio\settings.json
- 用户预设：%USERPROFILE%\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log
- 内置 8 套主题、8 个预设、15 款胶片与 7 款相纸随程序编译；撤销层数、预览长边、线程数、窗口几何均可持久化。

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
v08_cpp_vs/
├─ XuVision.vcxproj        Visual Studio 工程（Release x64，/MT，单 EXE）
├─ build.bat               命令行一键构建（vcvars64 + cl + link）
├─ resources.rc            图标与版本信息
├─ src/XuCommon.h/.cpp     钳制/插值/色彩空间/HSV/日志/并行/路径/计时
├─ src/XuJson.h/.cpp       徐某手写 JSON 解析与序列化
├─ src/XuParams.h/.cpp     参数表、单调三次曲线、JSON 持久化
├─ src/XuImage.h/.cpp      全部手写像素算子与直方图
├─ src/XuFilm.h/.cpp       15 款胶片 + 7 款相纸资料与渲染
├─ src/XuFace.h/.cpp       肤色分割 + 连通域人脸定位
├─ src/XuEngine.h/.cpp     流水线、水印、LUT 烘焙
├─ src/XuIO.h/.cpp         GDI+ 读写、RAW 预览兜底、手写 16 位 TIFF、EXIF
├─ src/XuPresets.h/.cpp    内置/用户预设保存、删除、导入、导出
├─ src/XuSettings.h/.cpp   设置持久化与最近文件
├─ src/XuTheme.h/.cpp      8 套主题配色
├─ src/XuUi.h/.cpp         主窗口、自绘控件、对话框与全部交互
├─ src/main.cpp            入口：GUI / --self-test / --lut-test
├─ docs/assets/            main.png（真实截图）与 arch.png
└─ README*.md/.docx/.pptx  七语文档
```

## 12. Notes for This Edition

本版使用 Visual Studio 18（MSVC 14.50）+ C++17，Win32 API 自绘界面，GDI+ 负责 JPG/PNG/BMP/GIF/TIF 读写，16 位 TIFF
为手写小端未压缩格式。图像算法全部手写，不依赖 OpenCV/ImageMagick/任何第三方库；JSON 也是手写实现。RAW 采用“常规解码失败→扫描最大内嵌
JPEG 预览”的兜底。自检与 LUT 命令已在本机实际执行并通过（SELF_TEST_OK / LUT_TEST_OK）。GUI 已实际启动并完成：打开图片 →
调整滑块 → 撤销 → 套用预设 → 导出。

---

**Executable**: XuVisionStudio_CPP.exe