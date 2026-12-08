# XuVision Studio — Java 17 / Swing Edition

> Zero-dependency Java desktop image processor — usage, build and release manual  
> Edition: Java 17 / Swing / Java2D / 纯 JDK 标准库  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in Java 17 / Swing / Java2D / 纯 JDK 标准库; every pixel algorithm is hand-written and the
UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten vertical parameter tabs at left, viewer and filmstrip in the center, histogram/curves/info at right,
status bar below*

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
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
New-Item -ItemType Directory -Force build\classes, build\jarinput, ..\..\dist | Out-Null
javac -encoding UTF-8 -d build\classes (Get-ChildItem src\xuvision\*.java).FullName
jar --create --file build\jarinput\XuVisionStudio_Java.jar --main-class xuvision.Main -C build\classes .
jpackage --type app-image --name XuVisionStudio_Java --input build\jarinput --main-jar XuVisionStudio_Java.jar --main-class xuvision.Main --java-options "-Dsun.java2d.uiScale=1.0" --java-options "-Dsun.java2d.dpiaware=true" --icon ..\..\app.ico --dest ..\..\dist --app-version 1.0.0 --vendor "徐某" --description "光影工坊 XuVision Studio（Java Swing）"
Move-Item ..\..\dist\XuVisionStudio_Java ..\..\dist\XuVisionStudio_Java_release
C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /codepage:65001 /target:winexe /out:..\..\dist\XuVisionStudio_Java.exe /reference:System.Windows.Forms.dll launcher\Launcher.cs
# 产物（仓库根 dist）：XuVisionStudio_Java.exe（启动器约 5 KB） + XuVisionStudio_Java_release\（自包含运行时镜像约 130 MB）
```

## 6. Single-file and Zero-dependency Verification

```powershell
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest.jpg
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest16.tif --16bit
java -cp build\classes xuvision.Main --lut-test build\look.cube
..\..\dist\XuVisionStudio_Java.exe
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
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与打开/保存/导出动作会追加记录）
- 内置 8 套主题与 8 个预设随程序编译；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 高 DPI：启动参数固定 -Dsun.java2d.uiScale=1.0 与 -Dsun.java2d.dpiaware=true，保证 125%/150% 缩放下窗口不被裁剪。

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
v02_java_swing/
├─ src/xuvision/Main.java          入口：GUI / --self-test / --lut-test，DPI 与日志初始化
├─ src/xuvision/XuMath.java        公共数学：钳制/插值/色彩空间/HSV/噪声
├─ src/xuvision/XuJson.java        手写 JSON 解析与输出
├─ src/xuvision/XuParams.java      参数表、曲线数学、JSON 序列化
├─ src/xuvision/XuBitmap.java      位图容器、缩放/旋转/裁剪/保存/ICO/16 位 TIFF 辅助
├─ src/xuvision/XuRaw.java         RAW 内嵌最大 JPEG 预览提取
├─ src/xuvision/XuImageOps.java    全部手写像素算子 + 直方图
├─ src/xuvision/XuFilm.java        15 款胶片 + 7 款相纸资料与渲染
├─ src/xuvision/XuEngine.java      渲染流水线、水印、人脸、LUT、16 位 TIFF
├─ src/xuvision/XuPresets.java     内置/用户预设的保存、删除、导入、导出
├─ src/xuvision/XuSettingsData.java 设置持久化
├─ src/xuvision/XuLog.java         日志写入
├─ src/xuvision/XuTheme.java       8 套主题与递归换肤
├─ src/xuvision/XuWidgets.java     直方图、曲线编辑器、查看器、胶片条、滑块行
├─ src/xuvision/XuDialogs.java     关于/设置/导出/批量
├─ src/xuvision/XuMainFrame.java   主窗口：10 页签、撤销、渲染调度、导入导出
├─ launcher/Launcher.cs            极简启动器源码（编译为仓库根 dist/XuVisionStudio_Java.exe）
├─ docs/assets/                    main.png 与 arch.png（文档配图，实拍 + 生成）
├─ README*.md                      七语 Markdown 文档
├─ README*.docx                    七语 Word 文档
├─ README*.ppt(x)                  七语 PPT 文档
└─ 仓库根 dist/                    XuVisionStudio_Java.exe + XuVisionStudio_Java_release/（最终交付）
```

## 12. Notes for This Edition

本版为纯 JDK 标准库实现（Swing + AWT + ImageIO），不引入任何第三方库：TIFF 8/16 位写出、ICO 写出、RAW 内嵌最大 JPEG
提取、Fritsch-Carlson 单调三次曲线、全部像素算法均为手写并支持多线程。构建与打包已实际执行：javac 编译通过，--self-test 输出
SELF_TEST_OK 1065x801，--16bit 输出标准小端 RGB TIFF（II 42 / 11 个 IFD 条目），--lut-test 输出 35941 行 33³
.cube。释放路线：jpackage 生成的自包含运行时镜像全部放在仓库根 dist\XuVisionStudio_Java_release\ 文件夹内；极小的原生启动器
dist\XuVisionStudio_Java.exe 只负责转交参数并拉起 release\XuVisionStudio_Java.exe。所有运行时只放在 EXE 同级的
XuVisionStudio_Java_release 文件夹，绝不写入系统目录，卸载只需删除 EXE 与该文件夹。启动器已实测成功拉起打包版窗口（进程
XuVisionStudio_Java，窗口标题含 XuVision Studio）。

---

**Executable**: XuVisionStudio_Java.exe