# XuVision Studio — Python 3.14 / tkinter Edition

> Single-file professional image processor — usage, build and release manual  
> Edition: Python 3.14 / tkinter / Pillow / numpy / PyInstaller 6  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in Python 3.14 / tkinter / Pillow / numpy / PyInstaller 6; every pixel algorithm is
hand-written and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten parameter tabs on the left, viewer and filmstrip in the center, histogram and curves on the right,
status bar at the bottom*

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
cd versions\v01_python_tk
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install --index-url https://mirrors.aliyun.com/pypi/simple/ --trusted-host mirrors.aliyun.com pillow numpy pyinstaller python-docx python-pptx windnd
.\.venv\Scripts\python.exe -m PyInstaller --onefile --windowed --icon ..\..\app.ico --name XuVisionStudio_Py --hidden-import windnd --noconfirm main.py
# 输出：dist\XuVisionStudio_Py.exe（约 32.6 MB，自包含单文件）
# 复制到工作区 dist：Copy-Item .\dist\XuVisionStudio_Py.exe ..\..\dist\XuVisionStudio_Py.exe -Force
```

## 6. Single-file and Zero-dependency Verification

```powershell
Get-Item .\dist\XuVisionStudio_Py.exe | Select-Object Name,Length
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--self-test','.\_sample_photo.jpg','.\out.jpg' -Wait -PassThru
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--self-test','.\_sample_photo.jpg','.\out16.tif','--16bit' -Wait -PassThru
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--lut-test','.\look.cube' -Wait -PassThru
# 本机实测：三个命令退出码均为 0，out.jpg 230201 字节、out16.tif 5760152 字节、look.cube 1006329 字节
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
- 内置 8 套主题与 8 个预设随程序打包；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 预览只用一个后台渲染线程；线程数设置会在下次启动前写入 OMP/OpenBLAS/MKL 环境变量，作为数值库的并行上限。
- 拖放由 windnd 调用 Win32 WM_DROPFILES 实现；若系统策略禁用拖放，仍可用“打开图片/打开文件夹”。
- 导出对话框可编辑文件名模板（%name% %film% %paper% %date% %time% %index%），点“应用模板”即时重算路径。
- tkinter 不能逐控件做半透明与圆角：玻璃主题以“面板-背景混色”近似，标题栏颜色跟随 Windows 系统主题（本版不调用 DWM 模糊）。
- RAW 只提取相机内嵌的最大 JPEG 预览，不做去马赛克；完整 RAW 解码需要链接 LibRaw 的版本。
- 批量处理对 .tif/.tiff 固定写 16 位无压缩 TIFF；单张导出可在导出对话框选择 8 位或 16 位。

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
v01_python_tk/
├─ main.py                  入口：GUI / --self-test / --lut-test / --screenshot
├─ xu_math.py               公共数学：钳制/插值/sRGB/HSV/色温/噪声/矩阵求逆
├─ xu_params.py             参数表、曲线数学、JSON 序列化
├─ xu_bitmap.py             位图容器、缩放/旋转/裁剪/保存/alpha 合成
├─ xu_raw.py                RAW 内嵌最大 JPEG 预览提取
├─ xu_imageops.py           全部手写像素算子 + 直方图
├─ xu_film.py               15 款胶片 + 7 款相纸资料与渲染
├─ xu_engine.py             渲染流水线、水印、人脸、LUT、16 位 TIFF
├─ xu_presets.py            内置/用户预设的保存、删除、导入、导出
├─ xu_settings.py           设置持久化、目录约定、崩溃日志
├─ xu_widgets.py            主题、滚动区、滑块、直方图、曲线、查看器、胶片条
├─ xu_main.py               主窗口：10 页签、撤销、渲染调度、导入导出、快捷键
├─ xu_dialogs.py            关于/设置/导出/批量对话框
├─ docs/assets/             main.png 与 arch.png（文档配图）
├─ README*.md               七语 Markdown 文档
├─ README*.docx             七语 Word 文档
└─ README*.ppt(x)           七语 PPT 文档
```

## 12. Notes for This Edition

本版使用 Python 3.14 + tkinter 独立实现，Pillow 负责解码/编码与水印文字，numpy 负责像素矩阵运算，PyInstaller 打成单文件
EXE：目标机器无需安装 Python。像素算法全部手写（曝光、盒式/高斯/动感/径向模糊、反锐化、双边降噪、暗通道去雾、Sobel、伪彩色、浮雕、素描、双色调、HSL
八色区、三色调平衡、分离色调、胶片特性曲线、颗粒、光晕、眩光、柔光镜、场景宽容度、对比遮罩、明暗场曲线、色彩空间矩阵等），不依赖
OpenCV/ImageMagick。RAW 采用“常规解码失败 → 扫描文件内最大内嵌 JPEG”兜底；能链接 LibRaw 的版本可获得完整 RAW 解码。16 位
TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目），33³ .cube LUT 只烘焙逐像素色彩变换、不烘焙空间效果。--self-test、--16bit 与
--lut-test 已在源码与打包后的 EXE 上实际执行通过（退出码均为 0）。

---

**Executable**: XuVisionStudio_Py.exe