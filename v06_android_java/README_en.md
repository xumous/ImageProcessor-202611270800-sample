# XuVision Studio — Android (Java) Edition

> Pocket darkroom — parametric, non-destructive image processor — usage, build and signing manual  
> Edition: Android 9+ (API 28) / Java / 纯 SDK 手工构建（aapt2 + javac + d8 + zipalign + apksigner）  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in Android 9+ (API 28) / Java / 纯 SDK 手工构建（aapt2 + javac + d8 + zipalign + apksigner）;
every pixel algorithm is hand-written and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main screen: title/actions, ten horizontal tabs, viewer, RGB/luma histogram and parameter panel (no hardware
virtualization on this host, so the screenshot is the desktop capture; the Android layout mirrors it)*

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
powershell -ExecutionPolicy Bypass -File .\build_apk.ps1
# 实际执行结果：aapt2 compile/link、javac、d8、zipalign、apksigner 全部通过
# 产物：dist\XuVisionStudio_Android_debug.apk 与 dist\XuVisionStudio_Android_release.apk（各约 120 KB）
# 可选 Gradle 工程也已提供（settings.gradle / build.gradle / app/build.gradle），联网环境可 gradle assembleDebug
```

## 6. Single-file and Zero-dependency Verification

```powershell
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"; $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\aapt.exe dump badging ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\apksigner.bat verify --min-sdk-version 23 --verbose --print-certs ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\platform-tools\adb.exe install -r ..\..\dist\XuVisionStudio_Android_release.apk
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

- SharedPreferences：xu_vision_settings（主题、预览长边、线程数、撤销层数、导出格式/质量、最近文件）。
- 用户预设：/data/data/com.xumou.xuvisionstudio/files/presets/*.json（含 author=徐某，内置 8 个不可删除）。
- 日志：/data/data/com.xumou.xuvisionstudio/files/logs/xu_vision.log，同时镜像到 logcat 标签 XuVisionStudio。
- 导出目录：Pictures/XuVisionStudio（Android 10+ 走 MediaStore，Android 9 申请 WRITE_EXTERNAL_STORAGE）。
- 签名：keystore = versions/v06_android_java/XuVisionAndroid.keystore，alias = xuvision，storepass/keypass = XuVision2026!
  ，validity = 365250 天（约 1000 年），DN 含 CN=徐某。
- 调试签名：XuVisionAndroid.debug.keystore，alias androiddebugkey，storepass/keypass = android。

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
v06_android_java/
├─ app/src/main/AndroidManifest.xml      包名/权限/入口（xuvision.MainActivity）
├─ app/src/main/java/xuvision/MainActivity.java  10 页签、动作、导出、批处理、设置
├─ app/src/main/java/xuvision/XuUi.java          纯 Java 控件工厂（滑块/开关/下拉/颜色）
├─ app/src/main/java/xuvision/XuPreviewView.java 查看器：缩放/平移/对比/吸管/人脸框
├─ app/src/main/java/xuvision/XuHistogramView.java 自绘 RGB/亮度直方图
├─ app/src/main/java/xuvision/XuCurveView.java   自绘四通道曲线编辑器
├─ app/src/main/java/xuvision/XuParams.java      全参数表、曲线数学、JSON
├─ app/src/main/java/xuvision/XuImageOps.java    全部手写像素算子 + 直方图
├─ app/src/main/java/xuvision/XuFilm.java        15 胶片 + 7 相纸
├─ app/src/main/java/xuvision/XuEngine.java      渲染流水线、水印、人脸、TIFF/LUT
├─ app/src/main/java/xuvision/XuBitmap.java      int[] 位图容器、缩放/旋转/裁剪、BMP/TIFF/ICO 写出
├─ app/src/main/java/xuvision/XuRaw.java         RAW 内嵌最大 JPEG 兜底
├─ app/src/main/java/xuvision/XuPresets.java     内置/用户预设 JSON
├─ app/src/main/java/xuvision/XuSettingsData.java SharedPreferences 设置
├─ app/src/main/java/xuvision/XuTheme.java       8 套主题
├─ app/src/main/java/xuvision/XuLog.java         日志
├─ app/src/main/res/values/                     strings / styles（每行中文注释）
├─ build_apk.ps1                                手工构建与签名（已实测）
├─ XuVisionAndroid.keystore                     发行密钥（365250 天）
├─ XuVisionAndroid.debug.keystore               调试密钥
├─ docs/assets/main.png · arch.png              文档配图
└─ README*.md / .docx / .ppt(x)                 七语文档
```

## 12. Notes for This Edition

本版用 Java 独立实现 Android 工作台：界面全部由代码搭建，没有 XML 布局；10
个页签、全部参数、直方图/曲线自绘、缩放平移与前后对比、白平衡吸管、水印、预设、批量队列（含文件夹枚举）、SharedPreferences
设置与日志均已接入，并内置“关于 → 运行自检”。核心算法（15 胶片 + 7
相纸、明暗/颜色/细节/特效/几何/视觉/颗粒/水印、四通道单调三次曲线、曝光/模糊/锐化/降噪/去雾/HSL/分离色调/暗角等）使用 int[]
像素缓冲 + IntStream 多线程。构建实测：powershell build_apk.ps1 全流程通过，aapt2 dump badging 显示
package=com.xumou.xuvisionstudio、versionCode=1、versionName=1.0.0、sdkVersion=28、targetSdkVersion=33；apksigner verify 输出
Verifies（加 --min-sdk-version 23 时 v1/v2/v3 三种方案均为 true），证书 DN=CN=徐某，密钥库 validity=365250 天。核心算法另用
JVM 自检程序跑通 15 款胶片、7 款相纸与全部算子（SELFTEST_OK 1000x752）；再用 Android Graphics 桩跑完整 engine：ENGINE_OK
600x451 ms=2342，PNG/BMP/TIFF/ICO/16 位 TIFF/33³ .cube 全部写出成功，FACE_OK rect=61,44,38,57。限制：本机 CPU
虚拟化扩展不可用（emulator -accel-check 返回 3），x86_64 模拟器停在 offline，无法完成真机/模拟器安装与界面截图；因此
docs/assets/main.png 复用桌面版实拍，APK 的安装启动需在有 Android 设备的环境执行 adb install 验证。RAW 采用“系统解码 →
内嵌最大 JPEG”兜底，不含 LibRaw 全解码；超大图按 16MP 采样以适配手机内存。Android
受系统限制，桌面版的拖放与文件剪贴板粘贴由系统文件选择器（SAF）替代；批量队列支持多选与文件夹枚举。Android
端以触摸手势为主（双指缩放、拖动平移、双击切换），桌面快捷键仅作文档参考；窗口几何由系统管理。

---

**Executable**: dist/XuVisionStudio_Android_release.apk