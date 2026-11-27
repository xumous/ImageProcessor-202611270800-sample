# XuVision Studio

> A professional single-file image processor · User, build and release guide  
> Version 1.0.0 · Author: Xu Mou (the signature appears only in the About dialog and source comments)

![Main window (Quick tab)](docs/assets/main.png)

*Main window (Quick tab)*

## 1. Overview

XuVision Studio is a desktop image processor for photographers. It covers the complete workflow: import → RAW decode →
film simulation → basic and local adjustments → effects → watermark → export / batch processing.

The program is written entirely in C++17 with Qt 6 Widgets. The main window comes from the Qt Designer file
mainwindow.ui; parameter panels, the viewer, histogram and curve editor are built in code. Every pixel algorithm is
hand-written; no OpenCV or other third-party imaging library is used.

The UI uses real transparent glass: the frameless window is transparent, Windows DWM acrylic/Mica blurs the desktop
behind it, and semi-transparent panels with highlight strokes are painted on top. Eight themes, adjustable glass opacity
and a blur switch are included.

Performance: all heavy loops are parallelized by row/column through QtConcurrent and kept SIMD-friendly. Preview renders
a downscaled image in the background; export renders at full resolution. RAW files are fully decoded by a statically
linked LibRaw, with automatic embedded-JPEG fallback.

The deliverable is one EXE (static Qt + static MinGW runtime) that runs on a clean Windows 10/11 x64 machine with no Qt
installation.

## 2. Interface

The window consists of a title bar, a left darkroom panel with 10 tabs, a central viewer with filmstrip, a right
histogram and curve editor, and a status bar. The screenshot below shows the actual UI with the “Cinematic Teal &
Orange” preset.

![Film tab: stock, paper, grain, halation, glare, diffusion](docs/assets/film.png)

*Film tab: stock, paper, grain, halation, glare, diffusion*

![About dialog: the only place where the author signature is visible](docs/assets/about.png)

*About dialog: the only place where the author signature is visible*

## 3. Complete feature list

Every feature below has parameters, UI controls and persisted fields. Preview and export share exactly the same
rendering pipeline.

|                     |                                                                                                                                                                                                                                                                                                     |
|---------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Files & import**  | Open single/multiple files or a folder, drag & drop, paste from clipboard, recent files, EXIF display. JPG/PNG/BMP/GIF/ICO/TGA/PNM and RAW formats ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF (full LibRaw decode, automatic embedded preview fallback).                                                   |
| **Film simulation** | 15 film stocks: Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 Plus 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800; 7 papers; strength, film exposure, auto metering, print exposure, Y/M filters, pre-flash, EDR.   |
| **Spatial effects** | Grain (amount/size/roughness/color ratio), halation (amount/scale/highlight protection), glare, diffusion (black/white mist/pearl), scene latitude, contrast mask, lens softening, vignette (amount/midpoint/feather).                                                                              |
| **Tone**            | Exposure, brightness, contrast, highlights, shadows, whites, blacks, gamma, input black/white point; RGB master curve plus red/green/blue curves (monotone cubic interpolation without overshoot).                                                                                                  |
| **Color**           | White balance (2000–12000 K, tint, RGB trims, gray-world auto WB), saturation, vibrance, hue shift, 8-band HSL (hue/saturation/luminance per band), shadows/midtones/highlights color balance, split toning.                                                                                        |
| **Detail**          | Clarity, texture, dehaze, sharpening (amount/radius/threshold), luminance and chroma noise reduction; all hand-written convolution, bilateral approximation and dark-channel algorithms.                                                                                                            |
| **Effects**         | Gaussian blur, motion blur, radial blur, pixelate, posterize, pseudo color, Sobel edges, threshold (fixed/adaptive), emboss, soft glow, duotone, sketch, invert.                                                                                                                                    |
| **Vision tools**    | Custom grayscale weights, mean filter, gamma, five tone functions (log/invert/contrast stretch/posterize/pseudo color), fixed/adaptive threshold, Sobel overlay, skin-based face detection and face softening/brightening.                                                                          |
| **Geometry**        | 90° rotations, free straighten (transparent corners trimmed automatically), horizontal/vertical flip, crop (free/1:1/4:3/3:2/16:9/5:4), output resize, color space (sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020).                                                                                      |
| **Watermark**       | Text or image watermark; nine-grid positions and tiling; font, size, color, opacity, rotation, margin, image width ratio.                                                                                                                                                                           |
| **Export**          | JPG/PNG/BMP/TIFF (8 or 16-bit)/ICO; JPEG quality, output size, filename template (%name% %film% %paper% %date% %time% %index%); optional 33³ .cube 3D LUT.                                                                                                                                          |
| **Batch**           | Add files/folders, apply a preset, common output folder/format/quality, per-file progress and log.                                                                                                                                                                                                  |
| **UI & settings**   | Eight themes (Aurora Light, Midnight Glass, Acrylic Gray, Neon Violet, Emerald Forest, Rose Gold, Minimal White, Minimal Dark), blur switch, glass opacity, preview long edge, thread count, undo depth, clipping hints, default export settings, window geometry and recent files — all persisted. |
| **Editing**         | Undo/redo with 500 ms coalescing, copy/paste settings, reset all, preset save/delete/import/export, before/after split, zoom/pan, shortcuts, drag & drop.                                                                                                                                           |

## 4. Modules and call graph

All modules are decoupled by the parameter set: the UI only edits parameters and emits a “changed” notification; the
engine reads parameters and renders. The diagram and table below describe each module.

![4. Modules and call graph](docs/assets/arch_en.png)

|                              |                                                                                                                                                                                       |
|------------------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **main.cpp**                 | Program entry; application metadata, static plugins, font, logging; command-line screenshot/self-test modes.                                                                          |
| **xu_mainwindow**            | Main window: loads mainwindow.ui, builds every parameter panel, wires actions and shortcuts, manages file list, undo stack, render scheduling, import/export, batch and themes.       |
| **xu_params**                | Parameter set XuParams: geometry, white balance, tone, color, detail, film, effects, vision, watermark, export; JSON/binary serialization; curve math.                                |
| **xu_engine**                | Render engine: geometry → WB → exposure → film → spatial effects → tone/curves → color → detail → effects → vision → grain/watermark → color space/resize; preview cache; LUT baking. |
| **xu_image**                 | Hand-written image operators: exposure, blur, sharpen, denoise, dehaze, Sobel, threshold, pseudo color, emboss, sketch, HSL, color balance, histogram, color spaces.                  |
| **xu_film**                  | Film/paper library and look rendering: characteristic curves, color matrices, tints, pre-flash, Y/M filters, auto metering.                                                           |
| **xu_face**                  | Pure hand-written face finder: thumbnail skin segmentation, morphological closing, connected components, aspect/area scoring.                                                         |
| **xu_io / xu_exif**          | Image IO: Qt + LibRaw + embedded JPEG fallback + hand-written 8/16-bit TIFF writer; common EXIF fields.                                                                               |
| **xu_settings / xu_presets** | QSettings persistence; built-in and user presets in JSON, import/export/delete.                                                                                                       |
| **xu_theme / xu_glass**      | Eight themes and stylesheet; DWM acrylic/Mica blur, rounded corners, dark title bar.                                                                                                  |
| **xu_widgets**               | Custom widgets: viewer, histogram, curve editor, glass section box, slider/combo/switch/color rows, filmstrip.                                                                        |
| **xu_dialogs / xu_batch**    | About, settings, export, watermark, resize dialogs; batch runner and progress UI.                                                                                                     |

### 4.1 Key call chains

- Import: openPath → xuLoadImage (LibRaw / embedded preview / Qt) → XuEngine::setSource → preview image → schedule
  render.
- Live edit: control callback → modify XuParams → markChanged → recordUndo + 110 ms debounce → XuEngine::render (worker
  thread) → displayResult → viewer/histogram.
- Export: quickExport → export dialog → XuEngine::renderPipeline at full resolution → optional xuExportCubeLut →
  xuSaveImage (JPG/PNG/BMP/TIFF 8/16-bit).
- Batch: batch dialog → XuBatchRunner::run → xuLoadImage → renderPipeline → xuBuildExportPath → xuSaveImage per file.
- Presets: xuPresetByName → applyParams → deferred panel rebuild → render; undo/redo store complete parameter snapshots.

## 5. Dependencies and verified static build

Verified on Windows 10/11 x64 with Qt 6.8.1 static build (C:\Qt\6.8.1\static-mingw), MinGW-w64 GCC 13.1 (C:
\Qt\Tools\mingw1310_64) and LibRaw 0.21.2 source shipped in this project.

**Step 1: build the static LibRaw library (third_party\libraw\LibRaw-0.21.2\buildfiles)**

```powershell
qmake libraw.pro "CONFIG-=debug_and_release" "CONFIG+=release" "CONFIG+=staticlib"
mingw32-make -j8
# produces release-x86_64\liblibraw.a
```

**Step 2: build the application (Release, static Qt)**

```powershell
$env:PATH="C:\Qt\6.8.1\static-mingw\bin;C:\Qt\Tools\mingw1310_64\bin;"+$env:PATH
qmake XuVisionStudio.pro
mingw32-make -j8
# produces XuVisionStudio.exe (~24.6 MB)
```

The CONFIG += static branch in the .pro adds -static, QTPLUGIN (qwindows/qmodernwindowsstyle/qjpeg/qgif/qico) and
QT_STATIC_APP, so no DLL has to be copied.

## 6. Single-file build and zero-dependency verification

The EXE statically links Qt6Core/Gui/Widgets/Concurrent, LibRaw, the MinGW libgcc/libstdc++/winpthread runtimes, the
JPEG/GIF/ICO image plugins and the Windows platform plugin.

Check 1 (dependency table): run objdump -p XuVisionStudio.exe | findstr "DLL Name". Only system DLLs such as KERNEL32,
USER32, GDI32, SHELL32, ADVAPI32, ole32 and dwmapi should appear; no Qt6*.dll, libgcc_s_*.dll, libstdc++-6.dll or
libwinpthread-1.dll.

Check 2 (clean machine): copy the EXE alone to a Windows 10/11 x64 VM with no Qt and no compiler, double-click it, open
a photo, adjust it and export successfully.

Check 3 (self-test): run XuVisionStudio.exe --self-test photo.jpg out.jpg. It renders a complete film look without a
window and prints SELF_TEST_OK; --lut-test out.cube verifies LUT baking.

```powershell
objdump -p .\XuVisionStudio.exe | findstr "DLL Name"
.\XuVisionStudio.exe --self-test .\photo.jpg .\out.jpg
.\XuVisionStudio.exe --self-test .\photo.jpg .\out16.tif --16bit
.\XuVisionStudio.exe --lut-test .\look.cube
```

## 7. Usage and shortcuts

1. Click “Open image” or drop files into the window. Multiple files are accepted; the filmstrip shows thumbnails.
2. Use the left tabs: Quick for tone, Film for stocks/papers, Tone for curves, Color for HSL, Detail for
   sharpening/denoise, Effects for styles, Vision for algorithms, Presets for looks.
3. The right histogram shows RGB and luminance in real time. The curve editor supports RGB/Red/Green/Blue; drag points,
   click to add, right-click to delete.
4. Press backslash for the before/after split; press W for the white-balance picker and click a neutral area.
5. Press Ctrl+E to export; the dialog offers 16-bit TIFF, resizing, watermark and a 33³ .cube LUT.
6. Press Ctrl+B for batch processing and apply the current adjustments or any preset to a whole folder.

### 7.1 Shortcuts

|                            |                                    |
|----------------------------|------------------------------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | Open / Save / Export               |
| `Ctrl+B`                   | Batch processing                   |
| `Ctrl+Z / Ctrl+Y`          | Undo / Redo                        |
| `Ctrl+0 / Ctrl+1`          | Fit / 100%                         |
| `Ctrl++ / Ctrl+-`          | Zoom in / out                      |
| `\ (backslash)`            | Before/after compare               |
| `W / F`                    | White-balance picker / face detect |
| `← / →`                    | Previous / next image              |
| `F11 / Ctrl+,`             | Fullscreen / Preferences           |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | Copy / paste settings              |

## 8. Settings, presets and logs

- All UI and render settings are stored with QSettings at HKEY_CURRENT_USER\Software\XuMou Studio\XuVisionStudio.
- User presets live in %APPDATA%\XuMou Studio\XuVisionStudio\presets as JSON (with an author field); built-in presets
  are compiled in.
- Logs go to %USERPROFILE%\XuVisionStudio\logs\xu_vision.log. Uncaught exceptions are caught by a terminate handler and
  logged.
- Window geometry, theme, glass opacity, preview edge, thread count, undo depth, export folder/format/quality/template
  and recent files are restored on the next launch.

## 9. Troubleshooting

- RAW fails to open: LibRaw is tried first; if it fails the program extracts the largest embedded JPEG preview. If that
  also fails, check the file or export DNG/TIFF from the camera vendor software.
- No glass blur: enable Settings → Personalization → Colors → Transparency effects. Remote Desktop and some VMs do not
  support DWM blur; the window remains genuinely transparent.
- TIFF does not open: the app writes standard uncompressed RGB TIFF, 8 or 16-bit. Use PNG if a specific application
  still refuses it.
- Export is slow: full-resolution rendering is a per-pixel CPU algorithm; about ten seconds for 24 MP is normal. Tune
  with the preview first, then export.
- Blurry UI text: keep Windows display scaling between 100% and 150%; the app is high-DPI aware.
- A crash: inspect the log file; startup arguments, error messages and key steps are recorded.

## 10. License and third parties

- This project is released under GPL-3.0-or-later. Because Qt is statically linked, the whole program is distributed in
  a GPL-compatible way; the source is provided in this folder.
- Qt 6.8.1: LGPL-3.0 / GPL-3.0 dual license; this program uses static linking, so it is distributed under the GPL.
- LibRaw 0.21.2: LGPL-2.1 / CDDL-1.0 dual license, statically linked.
- Film and paper names describe look styles only; trademarks belong to their owners.
- Author signature: Xu Mou. As requested, it appears only in the About dialog and source comments, nowhere else in the
  UI.

## 11. The two versions

- Version 1, XuVisionStudio: English identifiers, easier to read and extend; EXE name XuVisionStudio.exe.
- Version 2, XuVisionStudio-ZH: class, function, member, parameter-field, C++ keyword and primitive-type names are
  replaced by Chinese (via macros in xu_cn_keywords.h). Features, UI and algorithms are identical; EXE name
  XuVisionStudioZH.exe.
- Both versions build independently into single-file EXEs and can be installed side by side; settings and presets do not
  interfere.

> This document was generated for the XuVisionStudio edition. Build with the same commands; the EXE name differs.

## 12. Directory layout

- src/: all C++ sources (common, params, image ops, film, engine, face, IO, EXIF, settings, presets, theme, glass,
  widgets, dialogs, batch, main window).
- ui/mainwindow.ui: Qt Designer main-window skeleton.
- res/: app.ico and resources compiled into the EXE.
- third_party/libraw/: LibRaw 0.21.2 source and the built static library.
- docs/assets/: screenshots and architecture diagrams.
- tools/: Chinese-version generator and documentation generator.
- README*.md / README*.docx / README*.ppt: documentation in seven languages.

---

Thank you for using XuVision Studio. May it help you turn what you see into the photograph you want.
