# XuVision Studio — JSP MVC Edition

> Standard WAR + bundled Tomcat + jlink runtime — usage, build and release manual  
> Edition: JSP 2.3 / Servlet 3.1 / JSTL 1.2 / Tomcat 9.0.98 / JDK 17 (jlink) / 手写逐像素算法  
> Author: 徐某

## 1. Overview

XuVision Studio is a parametric, non-destructive image processor for photographers. It covers the full workflow:
import → RAW decode → film simulation → basic and local adjustments → effects → CV tools → watermark → export/batch. The
original image is never modified; undo, presets, batch and JSON all operate on a parameter set only. This edition is an
independent implementation in JSP 2.3 / Servlet 3.1 / JSTL 1.2 / Tomcat 9.0.98 / JDK 17 (jlink) / 手写逐像素算法; every
pixel algorithm is hand-written and the UI, features and algorithm chain match the reference.

## 2. Main Window

![main](docs/assets/main.png)

*Main window: ten parameter tabs (Film tab), viewer and filmstrip, histogram and curves (real Edge screenshot with demo
image)*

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
# 1) 下载 Apache Tomcat 9.0.98（Windows x64，归档地址实测可用）
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$url='https://archive.apache.org/dist/tomcat/tomcat-9/v9.0.98/bin/apache-tomcat-9.0.98-windows-x64.zip'
Invoke-WebRequest -Uri $url -OutFile tools\tomcat9.zip -UseBasicParsing
Expand-Archive tools\tomcat9.zip -DestinationPath tools\tomcat9_tmp -Force
Move-Item (Get-ChildItem tools\tomcat9_tmp | Select-Object -First 1).FullName tools\tomcat9
# 2) JDK 17（本机固定路径）
$env:JAVA_HOME='C:\jdk17-tmp\jdk-17.0.21+9'
$env:PATH="$env:JAVA_HOME\bin;$env:PATH"
java -version; javac -version; jlink --version
# 3) 一条命令完成：编译 → WAR → jlink → 发布目录 → csc → HTTP 自检 → ZIP
powershell -ExecutionPolicy Bypass -File versions\v10_jsp_mvc\build.ps1
# 编译参数（脚本内部实际执行）：
javac -encoding UTF-8 -source 17 -target 17 -cp tools\tomcat9\lib\servlet-api.jar -d build\classes src\model\xuvision\*.java src\controller\xuvision\web\*.java
jar --create --file build\XuVisionStudio.war -C webapp .
jlink --add-modules java.base,java.desktop,java.instrument,java.logging,java.management,java.naming,java.prefs,java.rmi,java.security.jgss,java.security.sasl,java.sql,java.sql.rowset,java.transaction.xa,java.xml,jdk.crypto.ec,jdk.unsupported,jdk.zipfs --strip-debug --no-header-files --no-man-pages --compress=2 --output dist\XuVisionStudio_JSP_release\runtime
csc /nologo /codepage:65001 /target:exe /platform:anycpu /optimize+ /win32icon:app.ico /out:dist\XuVisionStudio_JSP.exe versions\v10_jsp_mvc\launcher\XuJspLauncher.cs
# 产物：dist\XuVisionStudio_JSP.exe（322560 字节）+ dist\XuVisionStudio_JSP_release\ + dist\XuVisionStudio_JSP.zip（约 45.2 MB / 43.1 MiB）
```

## 6. Single-file and Zero-dependency Verification

```powershell
# 1) 启动发布版（只启服务不开浏览器），等待健康检查 200
Start-Process dist\XuVisionStudio_JSP.exe -ArgumentList '--no-browser','--port','18080'
Invoke-WebRequest http://127.0.0.1:18080/XuVisionStudio/api/health -UseBasicParsing
# 2) 真实 HTTP 往返（build.ps1 已自动执行并写入 build.log）
#    GET  /                       -> 200，含“光影工坊”
#    POST /api/upload (multipart) -> id=fe62f0bd5cc0445d
#    POST /api/preview            -> JPEG 32461 字节
#    POST /api/export jpg/png     -> 54861 / 683112 字节
#    POST /api/export tif bit16   -> 5760152 字节
#    POST /api/export cube        -> 970388 字节，LUT_3D_SIZE 33
#    POST /api/preset 往返        -> 保存/列表/取回/删除全部成功
# 3) 启动器无界面自检
dist\XuVisionStudio_JSP.exe --self-test versions\v10_jsp_mvc\webapp\data\demo.png selftest.jpg
dist\XuVisionStudio_JSP.exe --self-test versions\v10_jsp_mvc\webapp\data\demo.png selftest16.tif --16bit
dist\XuVisionStudio_JSP.exe --lut-test selftest.cube
dist\XuVisionStudio_JSP.exe --server-test
# 4) 汇总检查
python shared\scripts\verify_all.py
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

- 会话数据：<catalina.base>/XuVisionStudioJsp/sessions/<sessionId>/ 下的 uploads、exports、presets；30 分钟无操作随会话回收。
- 默认端口 18080；启动器会检测占用并自动顺延，也可用 --port 指定。
- 主题、预览长边、撤销层数保存在服务端会话与浏览器 localStorage 两份。
- 设置项：8 套主题、预览长边 320–3200、撤销层数 10–500、玻璃透明度、导出默认参数。
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log；Tomcat 自身日志在 <catalina.base>/logs。
- 内置 8 个预设不可删除；用户预设以 JSON 存在会话目录，含 author=徐某。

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
versions/v10_jsp_mvc/
  build.ps1                  一键构建与验证脚本（实测入口）
  docs_config.json           七语文档配置
  docs/assets/main.png       真实浏览器截图
  docs/assets/arch.png       MVC 架构图
  src/model/xuvision/        模型层：XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuLog/XuSessionStore
  src/controller/xuvision/web/ 控制器：XuApiServlet、XuSelfTest
  webapp/                    标准 WAR 根
    index.jsp                JSP 视图（JSTL/EL 渲染 10 页签骨架）
    css/styles.css           8 套主题与三栏布局
    js/app.js                前端交互（逐行中文注释）
    WEB-INF/web.xml          Servlet 映射与会话配置
    WEB-INF/lib/jstl-1.2.jar JSTL 标签库
    WEB-INF/classes/         编译产物
    data/demo.png            演示图
  launcher/XuJspLauncher.cs  C# 原生启动器
  launcher/screenshot.py     Playwright 截图脚本（本机 Edge）
  launcher/make_arch_v10.py  MVC 架构图生成脚本
dist/XuVisionStudio_JSP.exe 单文件启动器（带 app.ico）
dist/XuVisionStudio_JSP_release/ runtime + tomcat9 + lib/classes + war
dist/XuVisionStudio_JSP.zip  完整可部署包
```

## 12. Notes for This Edition

本版严格 MVC：Model 复用 Java 引擎（XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuLog，逐行中文注释）并新增
XuSessionStore；View 是 index.jsp + JSTL/EL + app.js + styles.css；Controller 是 XuApiServlet 与 XuSelfTest。功能与桌面版一致：15
胶片 + 7 相纸、全部参数、曲线、特效 0..13、视觉工具、水印、几何、导出 JPG/PNG/BMP/TIFF(8/16 位)/33³ .cube、预设、撤销、8
主题、快捷键、拖放、对比、缩放平移、吸管、直方图与 RGB/R/G/B 曲线。诚实限制：标准 EXIF 字段未解析（ImageIO 不提供）；RAW 依赖内嵌
JPEG 兜底；截图由 Playwright 驱动本机 Edge 生成；Tomcat 版本为 9.0.98。

---

**Executable**: XuVisionStudio_JSP.exe