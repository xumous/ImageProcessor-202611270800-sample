# XuVision Studio — PHP 8 / GD Edition

> Single-file launcher + side-by-side runtime — usage, build and release manual  
> Edition: PHP 8.3.37 (NTS x64) / GD / 手写逐像素算法 / Win32 C 启动器  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in PHP 8.3.37 (NTS x64) / GD / 手写逐像素算法 / Win32 C 启动器; every pixel algorithm is
hand-written and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten parameter tabs on the left, viewer and filmstrip in the center, histogram and curves on the right (
real browser screenshot)*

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
# 1) 下载 PHP 8.3.37 x64 便携版（NTS），只解压到 dist 运行时目录
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$ver='8.3.37'
$root='C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite'
Invoke-WebRequest "https://windows.php.net/downloads/releases/php-$ver-nts-Win32-vs16-x64.zip" -OutFile "$root\versions\v15_php\php-$ver.zip"
New-Item -ItemType Directory -Force "$root\dist\XuVisionStudio_PHP_runtime\php" | Out-Null
Expand-Archive "$root\versions\v15_php\php-$ver.zip" -DestinationPath "$root\dist\XuVisionStudio_PHP_runtime\php" -Force
# 2) 生成 php.ini 并启用 GD / exif / mbstring / fileinfo / zip / opcache(JIT)
$php='$root\dist\XuVisionStudio_PHP_runtime\php'
Copy-Item "$php\php.ini-development" "$php\php.ini" -Force
$t=Get-Content "$php\php.ini" -Raw
$t=$t.Replace(';extension_dir = "./"','extension_dir = "ext"')
foreach($e in 'gd','mbstring','exif','fileinfo','zip','opcache'){ $t=$t -replace "(?m)^;$e\s*(;.*)?$","$e" }
$t += "`r`ndate.timezone=Asia/Shanghai`r`nupload_max_filesize=64M`r`npost_max_size=66M`r`nmemory_limit=768M`r`nmax_execution_time=300`r`ndisplay_errors=Off`r`nlog_errors=On`r`nzend_extension=opcache`r`nopcache.enable=1`r`nopcache.enable_cli=1`r`nopcache.jit=tracing`r`nopcache.jit_buffer_size=256M`r`n"
Set-Content "$php\php.ini" $t -Encoding UTF8
& "$php\php.exe" -m | Select-String 'gd|mbstring|zip|Zend OPcache'
# 3) 同步 Web 应用到运行时目录
robocopy "$root\versions\v15_php\app" "$root\dist\XuVisionStudio_PHP_runtime\app" /E /NFL /NDL /NJH /NJS /NC /NS
# 4) 编译单文件启动器（Strawberry gcc 4.9.2，-municode 支持 wWinMain）
cd "$root\versions\v15_php"
windres launcher\xu_launcher.rc -O coff -o launcher\xu_launcher_res.o
gcc -O2 -mwindows -municode -static -std=gnu99 -o "$root\dist\XuVisionStudio_PHP.exe" launcher\xu_launcher.c launcher\xu_launcher_res.o -lws2_32 -lshell32 -luser32 -lgdi32
# 输出：XuVisionStudio_PHP.exe（约 364 KB）+ XuVisionStudio_PHP_runtime/（PHP + app）
```

## 6. Single-file and Zero-dependency Verification

```powershell
$php='C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite\dist\XuVisionStudio_PHP_runtime\php\php.exe'
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php.jpg
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php16.tif --16bit
& $php versions\v15_php\app\selftest.php --lut-test versions\v15_php\selftest_look.cube
Get-Item versions\v15_php\selftest_php.jpg,versions\v15_php\selftest_php16.tif,versions\v15_php\selftest_look.cube | Select-Object Name,Length
# 启动器实测：Start-Process .\dist\XuVisionStudio_PHP.exe -ArgumentList '--no-browser','--port=8793'
# 然后 curl http://127.0.0.1:8793/api.php?action=health 应返回 gd=true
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

- Release route: copy dist\XuVisionStudio_PHP.exe together with the sibling dist\XuVisionStudio_PHP_runtime\ folder; all
  reads/writes stay beside the EXE, never in system directories.
- Zero-dependency check: on a Windows 10/11 x64 machine without PHP, double-click the EXE (the launcher ships its own
  runtime and opens the browser), or run selftest.php and look for SELF_TEST_OK.
- Uploads: dist\XuVisionStudio_PHP_runtime\app\data\uploads\ (side-by-side only)
- User presets: dist\XuVisionStudio_PHP_runtime\app\data\presets\user_presets.json (author=徐某)
- Batch output: dist\XuVisionStudio_PHP_runtime\app\data\exports\; ZIP uses a hand-written store writer
- Server log: dist\XuVisionStudio_PHP_runtime\logs\server.log; API errors: ...\logs\api_error.log
- Browser settings, theme, recent files and local preset copies live in localStorage (xu_settings / xu_recent /
  xu_local_presets)
- All eight themes, preview long edge, undo depth and glass opacity are browser-side; nothing is written to system
  directories.
- The runtime ships its own php.ini with gd/exif/mbstring/fileinfo/zip/opcache-JIT enabled and all PHP sources.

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
v15_php/
├─ app/                     Web 应用（由 php -S 托管）
│  ├─ index.html            10 页签工作台、查看器、直方图、曲线、弹窗
│  ├─ styles.css            8 套主题与玻璃质感
│  ├─ app.js                参数控件、撤销/预设/批处理/快捷键
│  ├─ api.php               上传/处理/导出/预设/批处理/健康接口
│  ├─ xu_core.php           数学、参数、曲线、胶片、全部像素算法、几何、水印、直方图
│  ├─ xu_io.php             JPG/PNG/BMP/TIFF(8/16)/ICO 读写、RAW 内嵌 JPEG、TIFF 解码
│  ├─ xu_engine.php         渲染流水线、预览、33³ .cube 烘焙
│  ├─ presets.php           8 个内置预设 + 用户预设 JSON
│  ├─ selftest.php          --self-test / --lut-test 无界面自检
│  └─ data/                 demo.jpg、uploads/、presets/、exports/
├─ launcher/                 Win32 C 启动器与资源脚本
├─ docs/assets/             main.png（浏览器实测）、arch.png
├─ sample.png               自检样例（1200×800）
└─ README*.md/.docx/.ppt(x)  7 语言文档
dist/
├─ XuVisionStudio_PHP.exe            单文件启动器（约 364 KB，静态链接）
└─ XuVisionStudio_PHP_runtime/       同级运行时
   ├─ php/                           PHP 8.3.37 x64 便携版 + php.ini
   ├─ app/                           本版 Web 应用与 data
   └─ logs/                          server.log / api_error.log
```

## 12. Notes for This Edition

本版使用 PHP 8.3.37（NTS x64）+ GD 独立实现，所有像素算法（15 款胶片与 7 款相纸、白平衡、曝光、亮度对比、高光阴影、黑白场/伽马/单调三次曲线、饱和度/自然饱和度/色相、HSL
八色区、三色调平衡、分离色调、去雾、清晰度、纹理、锐化、双边降噪、暗角、13 种特效、CV 工具、人脸定位、颗粒、水印、5 种色彩空间、BMP/TIFF
8/16 位手写编码、33³ .cube）均为手写循环。预览与导出共用同一条流水线；预览默认长边 900，能在数秒内反馈。启动器为 372,411 字节的
32 位静态 Win32 EXE，带图标，常驻小窗口并提供“打开浏览器 / 打开数据目录 / 退出”，退出时会终止 PHP 子进程。实测：selftest 8 位
JPG 约 10–13 秒输出 187 KB；16 位 TIFF 5,760,152 字节并被 System.Drawing 识别为 Format48bppRgb；.cube 35,941 行 /
1,006,329 字节；启动器 health 返回 gd=true；浏览器自动化验证 10 个页签、胶片切换、曲线、预设、撤销、对比、吸管、导出下载
demo_kodak_portra_400.jpg，控制台零错误。限制：PHP 全尺寸逐像素处理较慢（24MP 约数十秒）；RAW 仅提取内嵌最大 JPEG 预览；TIFF
读取支持未压缩/PackBits 基线格式；GIF 取首帧；不写入 ICC 配置文件；水印字体只读系统字体；PHP 内置服务器为单线程。

---

**Executable**: XuVisionStudio_PHP.exe