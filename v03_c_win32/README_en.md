# XuVision Studio — Pure C / Win32 / GDI+ Edition

> Zero-dependency single-file professional image processor — usage, build and release manual  
> Edition: C11 / Win32 API / GDI+ / MSVC /MT 静态单文件  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in C11 / Win32 API / GDI+ / MSVC /MT 静态单文件; every pixel algorithm is hand-written and
the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten parameter tabs on the left, viewer and filmstrip in the centre, histogram and curve editor on the
right*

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
# 以下构建命令在 cmd / Developer Command Prompt 中执行（README 的 PowerShell 代码块仅作展示）
cd versions\v03_c_win32
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
cl /nologo /std:c11 /utf-8 /MT /O2 /DUNICODE /D_UNICODE /W3 src\xu_common.c src\xu_image.c src\xu_params.c src\xu_film.c src\xu_ops.c src\xu_ops_color.c src\xu_engine.c src\xu_ui.c src\xu_ui_paint.c src\xu_ui_dialogs.c src\main.c /Fe:build\XuVisionStudio_C.exe /link /SUBSYSTEM:WINDOWS gdiplus.lib comdlg32.lib shell32.lib dwmapi.lib ole32.lib user32.lib gdi32.lib comctl32.lib shlwapi.lib msimg32.lib advapi32.lib uxtheme.lib
copy /Y build\XuVisionStudio_C.exe ..\..\dist\XuVisionStudio_C.exe
# 也可以直接运行 build.bat（内部就是上面这条 cl 命令），输出：build\XuVisionStudio_C.exe（约 443 KB）
```

## 6. Single-file and Zero-dependency Verification

```powershell
Get-Item .\build\XuVisionStudio_C.exe | Select-Object Name,Length
$p = Start-Process .\build\XuVisionStudio_C.exe -ArgumentList '--self-test','.\sample.jpg','.\out.jpg' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_C.exe -ArgumentList '--self-test','.\sample.jpg','.\out16.tif','--16bit' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_C.exe -ArgumentList '--lut-test','.\look.cube' -Wait -PassThru; $p.ExitCode
Get-Item .\out.jpg, .\out16.tif, .\look.cube | Select-Object Name,Length
# 实测：SELF_TEST_OK / LUT_TEST_OK；out16.tif 可被 GDI+ 识别为 Format48bppRgb；look.cube 为 33³（35941 行）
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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.ini（主题、玻璃透明度、预览长边、线程数、撤销层数、导出参数、窗口几何、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某；同名覆盖内置）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/保存/导出/RAW 兜底/自检都会追加）
- 胶片与相纸资料编译进 EXE，值与 shared/data/films.json 完全一致；内置 8 个预设与 shared/data/presets.json 一致。
- 界面参数全部写入同一份 XuParams 快照，撤销/重做/预设/批量/导出都只操作参数表，原图永不被修改。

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
v03_c_win32/
├─ build.bat                  静态 /MT 单 EXE 构建脚本（实测通过）
├─ src/xu_common.h/.c         数学、像素打包、UTF-8、迷你 JSON、INI、日志、路径
├─ src/xu_gdiplus.h           GDI+ 扁平 C 接口声明（纯 C 可调用 gdiplus.dll）
├─ src/xu_image.h/.c          图像容器、JPG/PNG/BMP/GIF/TIF 编解码、RAW 内嵌 JPEG 兜底、几何、16 位 TIFF
├─ src/xu_params.h/.c         全部参数、单调三次曲线、参数 JSON 读写
├─ src/xu_film.h/.c           15 款胶片 + 7 款相纸资料与胶片渲染
├─ src/xu_ops.h/.c            基础/模糊/卷积/风格/氛围像素算子
├─ src/xu_ops_color.c         颜色分区、统计、色彩空间、人脸定位、水印
├─ src/xu_engine.h/.c         流水线、预设、设置、33³ LUT、文件名模板、保存
├─ src/xu_ui_internal.h       界面共享状态与声明
├─ src/xu_ui.c                主窗口、10 页签、工具栏、命令、撤销、文件操作、渲染调度
├─ src/xu_ui_paint.c          自绘预览、胶片条、直方图、RGB 曲线
├─ src/xu_ui_dialogs.c        导出/批处理/设置/预设命名/颜色/关于
├─ src/main.c                 GUI / --self-test / --lut-test 入口
├─ docs/assets/main.png       实际启动截图（1378×932）
├─ docs/assets/arch.png       架构图
├─ docs_config.json           文档生成配置（含真实 cl 命令）
├─ sample.jpg                 自检/演示用测试图（800×600）
└─ README*.md/.docx/.pptx     七语文档（由 shared/scripts/make_docs.py 生成）
```

## 12. Notes for This Edition

本版是纯 C11 + Win32 API + GDI+ 的独立实现：界面全部用 CreateWindowEx 手工搭建，10
个页签与参数控件齐全；预览、胶片条、直方图、曲线编辑器全部自绘。像素算法（曝光、白平衡、胶片特性曲线、模糊、锐化、降噪、特效、HSL、分离色调、色彩空间、人脸、水印）逐条手写，不依赖
OpenCV/ImageMagick。GDI+ 在 C 里通过自声明的扁平 API 调用，只负责编解码与文字水印；16 位 TIFF 完全手写。构建使用 MSVC /MT
静态运行库，单 EXE 零依赖。--self-test、--16bit、--lut-test 均已实际运行并通过，导出对话框也完成了自动化端到端验证（生成 JPEG
文件）。

---

**Executable**: XuVisionStudio_C.exe