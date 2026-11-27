# XuVision Studio — Kotlin / JVM / Swing Edition

> A desktop image processor with Kotlin-rewritten UI and the original Java engine — usage, build and release manual  
> Edition: Kotlin 2.1.20 / JVM 17 / Swing(AWT) / Java 引擎互操作  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in Kotlin 2.1.20 / JVM 17 / Swing(AWT) / Java 引擎互操作; every pixel algorithm is
hand-written and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten vertical parameter tabs at left, viewer and filmstrip in the center, histogram/four-channel
curves/info at right, status bar below*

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
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"; $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
$env:JAVA_OPTS = "-Xmx1200M -Xms128M"   # kotlinc.bat 使用 JAVA_OPTS 控制编译器堆
# 一键构建（在仓库根执行，脚本内部完成下列全部步骤）
powershell -NoProfile -ExecutionPolicy Bypass -File versions\v09_kotlin\build.ps1
# 构建脚本内部实际执行的命令（可逐条复现）
javac -encoding UTF-8 -d versions\v09_kotlin\build\classes (Get-ChildItem versions\v09_kotlin\src\xuvision\*.java).FullName
versions\v09_kotlin\tools\kotlinc\bin\kotlinc.bat -jvm-target 17 -classpath versions\v09_kotlin\build\classes -d versions\v09_kotlin\build\classes (Get-ChildItem versions\v09_kotlin\src\xuvision\*.kt).FullName
jar xf versions\v09_kotlin\tools\kotlinc\lib\kotlin-stdlib.jar   # 在 build\classes 内执行，打成胖 jar
jar --create --file versions\v09_kotlin\build\jarinput\XuVisionStudio_Kotlin.jar --main-class xuvision.MainKt -C versions\v09_kotlin\build\classes .
jlink --add-modules java.base,java.desktop,java.logging,java.xml,java.prefs,jdk.unsupported --strip-debug --no-header-files --no-man-pages --compress=2 --output versions\v09_kotlin\build\runtime
C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /codepage:65001 /target:exe /main:XuVisionKotlin.ReleaseLauncher /out:dist\XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe /win32icon:app.ico /reference:System.Windows.Forms.dll versions\v09_kotlin\launcher\Launcher.cs
C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /codepage:65001 /target:exe /main:XuVisionKotlin.Launcher /out:dist\XuVisionStudio_Kotlin.exe /win32icon:app.ico /reference:System.Windows.Forms.dll versions\v09_kotlin\launcher\Launcher.cs
# 产物：dist\XuVisionStudio_Kotlin.exe（带 app.ico 的原生启动器） + dist\XuVisionStudio_Kotlin_release\（runtime + app jar + 内层启动器，约 44 MB）
```

## 6. Single-file and Zero-dependency Verification

```powershell
$R = "C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite"
& "$R\dist\XuVisionStudio_Kotlin.exe" --self-test "$R\docs_assets_csharp\main_crop.png" "$R\versions\v09_kotlin\build\selftest.jpg"
& "$R\dist\XuVisionStudio_Kotlin.exe" --self-test "$R\docs_assets_csharp\main_crop.png" "$R\versions\v09_kotlin\build\selftest16.tif" --16bit
& "$R\dist\XuVisionStudio_Kotlin.exe" --lut-test "$R\versions\v09_kotlin\build\look.cube"
Start-Process -FilePath "$R\dist\XuVisionStudio_Kotlin.exe"   # 无参数进入 GUI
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

- 设置与最近文件：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json（若 %APPDATA% 不可用则退回用户主目录）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/保存/导出与未处理异常追加记录）
- 启动链：dist\XuVisionStudio_Kotlin.exe → XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe → runtime\bin\java(w)
  .exe -cp app\XuVisionStudio_Kotlin.jar xuvision.MainKt
- 命令行模式下内层启动器调用 java.exe 并等待，--self-test / --lut-test 的输出与退出码会原样回传终端；GUI 模式调用
  javaw.exe 并隐藏控制台。
- 运行时由 jlink 裁剪（java.base/java.desktop/java.logging/java.xml/java.prefs/jdk.unsupported），约 44 MB，全部位于 EXE 同级的
  XuVisionStudio_Kotlin_release 文件夹，不写系统目录与注册表。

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
v09_kotlin/
├─ src/xuvision/Main.kt           入口：GUI / --self-test / --lut-test（Kotlin 重写，MainKt）
├─ src/xuvision/XuMainFrame.kt    主窗口：菜单/工具栏/10 页签/撤销/渲染调度/导入导出（Kotlin 重写）
├─ src/xuvision/XuWidgets.kt      自绘控件：滑块行/开关/下拉/直方图/曲线编辑器/查看器/胶片条（Kotlin 重写）
├─ src/xuvision/XuDialogs.kt      关于/首选项/导出/批量/输入框（Kotlin 重写）
├─ src/xuvision/XuMath.java       公共数学（原样复用，保留逐行注释）
├─ src/xuvision/XuJson.java       手写 JSON 解析与输出（原样复用）
├─ src/xuvision/XuParams.java     参数表、Fritsch-Carlson 曲线、JSON 序列化（原样复用）
├─ src/xuvision/XuBitmap.java     位图容器、缩放/旋转/裁剪/保存/ICO/16 位 TIFF 辅助（原样复用）
├─ src/xuvision/XuRaw.java        RAW 内嵌最大 JPEG 预览提取（原样复用）
├─ src/xuvision/XuImageOps.java   全部手写像素算子 + 直方图（原样复用）
├─ src/xuvision/XuFilm.java       15 款胶片 + 7 款相纸资料与渲染（原样复用）
├─ src/xuvision/XuEngine.java     渲染流水线、水印、人脸、LUT、16 位 TIFF（原样复用）
├─ src/xuvision/XuPresets.java    内置/用户预设的保存、删除、导入、导出（原样复用）
├─ src/xuvision/XuSettingsData.java 设置持久化（原样复用）
├─ src/xuvision/XuTheme.java      8 套主题与递归换肤（原样复用）
├─ src/xuvision/XuLog.java        日志写入（原样复用）
├─ launcher/Launcher.cs           两个原生启动器：dist 转发器 + release 内层 JVM 启动器
├─ tools/kotlinc/                 Kotlin 2.1.20 编译器（构建期使用，不随产物发布）
├─ build.ps1                      完整可复现构建脚本（javac→kotlinc→jar→jlink→csc）
├─ build.log                      最近一次构建的真实日志
├─ docs/assets/main.png           主界面截图（文档配图）
├─ docs/assets/arch.png           Kotlin 模块结构中文架构图
├─ README*.md / .docx / .ppt(x)   七语文档（zh 默认 + en/ja/fr/ko/de/ru）
└─ 仓库根 dist/                   XuVisionStudio_Kotlin.exe + XuVisionStudio_Kotlin_release/（最终交付）
```

## 12. Notes for This Edition

本版用 Kotlin 2.1.20 重写全部界面层（Main.kt / XuMainFrame.kt / XuWidgets.kt / XuDialogs.kt），Java
引擎（XuMath/XuJson/XuParams/XuBitmap/XuRaw/XuImageOps/XuFilm/XuEngine/XuPresets/XuSettingsData/XuTheme/XuLog）原样复用并保留逐行中文注释与徐某署名。构建链已实际执行：javac
编译 12 个 Java 引擎文件通过；kotlinc 以 -jvm-target 17、classpath 指向 javac 输出编译 4 个 Kotlin 文件通过；jar 打成含
kotlin-stdlib 的胖 jar（约 1.92 MB，Main-Class=xuvision.MainKt）；jlink 成功裁剪运行时约 44 MB；csc 两次编译 Launcher.cs 生成
dist 根启动器与 release 内层启动器（均带 app.ico）。实测 --self-test 输出 SELF_TEST_OK .../selftest.jpg 1065x801；--16bit 输出
SELF_TEST_OK .../selftest16.tif 1065x801（5,118,542 字节标准小端 RGB TIFF）；--lut-test 输出 LUT_TEST_OK
.../look.cube（970,388 字节，33³ 共 35937 行数据）；无参数启动后进程 javaw 存活、窗口标题为“光影工坊 XuVision Studio · Kotlin
版 · 徐某”、Responding=True，并用 PrintWindow 截图核对了 10 页签、查看器、胶片条、直方图、四通道曲线与状态栏。释放路线：dist
根启动器只负责把参数转交给同级 XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe；内层启动器再调用同文件夹内的
jlink runtime 与 app jar，绝不写系统目录与注册表。

---

**Executable**: XuVisionStudio_Kotlin.exe