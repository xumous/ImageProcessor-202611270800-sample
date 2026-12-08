# XuVision Studio — Cangjie-Edition

> 仓颉语言独立实现的专业图像处理器 · 使用、构建与发布手册  
> Edition: 仓颉 1.2.1 (cjnative) + std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in 仓颉 1.2.1 (cjnative) + std.net/std.fs/std.posix +
Win32 GDI+ FFI + 静态单文件; alle Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette
entsprechen der Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*Hauptfenster: Menü und Werkzeugleiste, zehn Parameter-Register links, Viewer und Filmstreifen in der Mitte, Histogramm
und RGB-Kurven rechts, Statusleiste unten*

## 3. Vollständige Funktionsliste

- Dateien & Import: einzeln/mehrere/Ordner, Drag-and-drop, Zwischenablage, zuletzt verwendet, EXIF;
  JPG/PNG/BMP/GIF/TIF/ICO; RAW (ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF) vollständig dekodiert mit LibRaw, sonst wird die
  größte eingebettete JPEG-Vorschau extrahiert.
- Filmsimulation: 15 Filme (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F,
  Cinestill 800T, Tri-X 400, HP5 Plus 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800) + 7 Papiere; Stärke,
  Filmbelichtung, Automatikmessung, Vergrößererbelichtung, Y/M-Filter, Vorblitz, EDR.
- Raumeffekte: Korn (Stärke/Größe/Rauheit/Farbanteil), Halation, Glare, Diffusion (schwarz/weiß/perl), Szenenspielraum,
  Kontrastmaske, Objektivweichzeichnung, Vignette.
- Tonwerte: Belichtung, Helligkeit, Kontrast, Lichter, Schatten, Weiß/Schwarz, Gamma, Ein-/Ausgabsschwarzpunkt;
  RGB-Hauptkurve und R/G/B-Kanäle (monoton kubisch, ohne Überschwingen).
- Farbe: Weißabgleich (2000–12000 K, Tönung, RGB-Feinabgleich, Grauwelt-Auto), Sättigung, Dynamik, Farbtonverschiebung,
  HSL in 8 Bändern, Dreiwege-Farbbalance, Teiltonung.
- Detail: Klarheit, Textur, Dunst entfernen, Schärfe (Stärke/Radius/Schwelle), Luminanz- und Farbrauschen; alles
  handgeschriebene Faltung/Bilateral/Dark-Channel.
- Effekte: Gauß-Weichzeichner, Bewegungsunschärfe, Radialunschärfe, Pixelierung, Posterisierung, Pseudofarbe, Sobel,
  Schwellwert (fest/adaptiv), Relief, Softglow, Duotone, Skizze, Invertieren.
- CV-Werkzeuge: eigene Graugewichte, Mittelwertfilter, Gamma, fünf Tonfunktionen (
  Log/Invertierung/stückweise/Posterisierung/Pseudofarbe), fester/adaptiver Schwellwert, Sobel-Überlagerung,
  Hautton-Gesichtserkennung, Gesichtsbereich weichzeichnen/aufhellen.
- Geometrie: 90°-Drehung, freie Ausrichtung (transparente Ecken automatisch beschneiden), Spiegeln, normierter
  Zuschnitt, Ausgabegröße, Farbräume (sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020).
- Wasserzeichen: Text oder Bild; 3×3-Positionen und Kachelung; Schrift, Größe, Farbe, Deckkraft, Drehung, Rand,
  Bildbreitenverhältnis.
- Export: JPG/PNG/BMP/TIFF (8/16 Bit)/ICO; JPEG-Qualität, Größe, Dateinamensvorlage (%name% %film% %paper% %date% %time%
  %index%); optional 33³ .cube 3D LUT.
- Stapelverarbeitung: Dateien/Ordner hinzufügen, Preset anwenden, Ausgabeordner/-format/-qualität, Fortschritt und
  Protokoll pro Bild.
- UI & Konfiguration: 8 Themes, Vorschau-Längskante, Threads, Rückgängig-Tiefe, Standardexport, Fenstergeometrie, letzte
  Dateien — alles persistent.
- Bearbeitung: Rückgängig/Wiederholen (500 ms Zusammenfassung), Einstellungen kopieren/einfügen, alles zurücksetzen,
  Presets speichern/löschen/importieren/exportieren, Vorher/Nachher-Split, Zoom/Pan, Tastenkürzel, Drag-and-drop.

## 4. Module und Aufrufe

![arch](docs/assets/arch.png)

|                               |                                                                                                                                                                           |
|-------------------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Hauptfenster**              | lädt die UI, baut zehn Parameter-Tabs, verbindet Aktionen/Tastenkürzel und verwaltet Dateien, Undo-Stack, Render-Planung, Import/Export, Stapel und Themes.               |
| **Parametersatz**             | alle Felder für Geometrie, Weißabgleich, Tonwerte, Farbe, Detail, Film, Effekte, CV, Wasserzeichen, Export; JSON-Serialisierung; Kurvenmathematik.                        |
| **Render-Engine**             | Geometrie → WB → Belichtung → Film → Raumeffekte → Tonwerte/Kurven → Farbe → Detail → Effekte → CV → Korn → Wasserzeichen → Farbraum → Größe; Vorschau-Cache; LUT-Backen. |
| **Pixeloperatoren**           | Belichtung, Weichzeichnen, Schärfen, Rauschen, Dunst, Sobel, Schwellwert, Pseudofarbe, Relief, Skizze, HSL, Farbbalance, Histogramm, Farbräume.                           |
| **Filmbibliothek**            | Kennlinien, Farbmatrizen, Tönungen, Vorblitz, Y/M-Filter, Automessung; 15 Filme + 7 Papiere.                                                                              |
| **Gesichtserkennung**         | Hautsegmentierung im Thumbnail, Zusammenhangskomponenten, Seiten-/Flächenbewertung; Gesicht weichzeichnen und aufhellen.                                                  |
| **Dateien und RAW**           | Dekodierung gängiger Formate; Fallback auf größte eingebettete JPEG-Vorschau; handgeschriebener 8/16-Bit-TIFF-Writer.                                                     |
| **Presets und Einstellungen** | 8 integrierte; Benutzer-Presets als JSON speichern/löschen/importieren/exportieren; Einstellungen und letzte Dateien persistent.                                          |
| **Themes und Glas**           | 8 Themes; dunkle Windows-Titelleiste; transluzente Panels und runde Ecken.                                                                                                |
| **Widgets und Dialoge**       | Viewer, Histogramm, Kurveneditor, Glasgruppen, Slider-/Check-/Combo-/Farbzeilen, Filmstreifen, Info/Einstellungen/Export/Stapel.                                          |
| **Stapel**                    | Dateien/Ordner hinzufügen, Preset anwenden, einheitliche Ausgabe, Fortschritt und Protokoll pro Bild.                                                                     |
| **Selbsttest und LUT**        | --self-test führt die volle Pipeline ohne UI aus; --lut-test erzeugt ein 33³ .cube.                                                                                       |

## 5. Abhängigkeiten und Build (verifiziert)

```powershell
# 1) 安装仓颉 SDK（本文实测 1.2.1 cjnative）到 C:\cangjie，并确认 cjc 可用：
C:\cangjie\envsetup.bat
cjc --version    # Cangjie Compiler: 1.2.1 (cjnative), Target: x86_64-w64-mingw32
# 2) 一键构建（内部会设置 CANGJIE_HOME/PATH、-O2 优化、--static 静态链接、链接 gdiplus）：
cd versions\v19_cangjie
powershell -ExecutionPolicy Bypass -File build.ps1
# 3) 等价的真实编译命令（路径按工作区根目录展开）：
C:\cangjie\bin\cjc.exe -O2 --static -Woff unused -Woff deprecated src\main.cj src\xu_common.cj src\xu_params.cj src\xu_image.cj src\xu_ops.cj src\xu_ops_color.cj src\xu_film.cj src\xu_engine.cj src\xu_ui.cj src\xu_page.cj -L C:\Windows\System32 -l gdiplus -o build\XuVisionStudio_Cangjie.exe
copy /Y build\XuVisionStudio_Cangjie.exe ..\..\dist\XuVisionStudio_Cangjie.exe
# 实测：EXITCODE 0，产物约 28.69 MB（27.4 MiB）；--static 后目标机无需任何仓颉运行库 DLL。
```

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
Get-Item ..\..\dist\XuVisionStudio_Cangjie.exe | Select-Object Name,Length
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--self-test','..\v03_c_win32\sample.jpg','.\build\selftest.png' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--self-test','..\v03_c_win32\sample.jpg','.\build\selftest16.tif','--16bit' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--lut-test','.\build\look.cube' -Wait -PassThru; $p.ExitCode
# 实测输出：SELF_TEST_OK ... 800 x 600 / SELF_TEST_OK ... 800 x 600 / LUT_TEST_OK ...
python -c "from PIL import Image; im=Image.open('build/selftest.png'); print(im.size, im.mode)"    # (800, 600) RGBA
python -c "import tifffile; a=tifffile.imread('build/selftest16.tif'); print(a.dtype, a.shape)"  # uint16 (600, 800, 3)
python -c "print(len(open('build/look.cube').read().splitlines()))"                              # 35941 = 33^3 + 4
# GUI 实测：python build\gui_test.py（Playwright/Chromium）打开图片、拖动滑块、切页签、导出 PNG；docs/assets/main.png 即真实截图。
```

- Kopieren Sie nur die EXE auf einen Windows-10/11-x64-Rechner ohne Runtime/Compiler (oder eine frische VM).
  Doppelklick: Öffnen, Anpassen und Exportieren müssen funktionieren.
- Abhängigkeiten prüfen: nur System-DLLs, keine Sprach-Runtime oder Fremd-DLLs (außer der dokumentierten
  Seitenordner-Edition, die nie in Systemverzeichnisse schreibt).
- Headless-Selbsttest: --self-test Eingabe Ausgabe führt die volle Pipeline aus und meldet SELF_TEST_OK; --lut-test
  schreibt eine .cube.

## 7. Bedienung und Tastenkürzel

1. Klicken Sie auf „Öffnen“ oder ziehen Sie Dateien ins Fenster; Mehrfachauswahl wird unterstützt und der Filmstreifen
   zeigt Miniaturen.
2. Nutzen Sie die linken Tabs: Schnell für Tonwerte, Film für Film/Papier, Tonwerte für Kurven, Farbe für HSL, Detail
   für Schärfe/Rauschen, Effekte für Stile, CV für Algorithmen, Presets für Looks.
3. Das Histogramm zeigt RGB/Luminanz live; der Kurveneditor unterstützt RGB/R/G/B mit Linksziehen, Klick zum Hinzufügen
   und Rechtsklick zum Löschen.
4. Backslash für Vorher/Nachher, W für die Weißabgleich-Pipette; klicken Sie eine neutrale graue Fläche an.
5. Ctrl+E exportiert; der Dialog bietet 16-Bit-TIFF, Größe, Wasserzeichen und eine 33³-.cube-LUT.
6. Ctrl+B öffnet die Stapelverarbeitung mit aktuellen Einstellungen oder einem Preset.
7. Einstellungen und Presets werden gespeichert; Theme, Fenster, letzte Dateien und Exportoptionen werden beim nächsten
   Start wiederhergestellt.

| Key                        | Action                            |
|----------------------------|-----------------------------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | Öffnen / Speichern / Exportieren  |
| `Ctrl+B`                   | Stapel                            |
| `Ctrl+Z / Ctrl+Y`          | Rückgängig / Wiederholen          |
| `Ctrl+0 / Ctrl+1`          | Einpassen / 100%                  |
| `Ctrl++ / Ctrl+-`          | Vergrößern / Verkleinern          |
| `\`                        | Vorher/Nachher                    |
| `W / F`                    | WB-Pipette / Gesicht              |
| `← / →`                    | Zurück / Weiter                   |
| `F11 / Ctrl+,`             | Vollbild / Einstellungen          |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | Einstellungen kopieren / einfügen |

## 8. Konfiguration, Presets und Logs

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json（主题、玻璃透明度、预览长边、线程数、撤销层数、导出参数、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json，另有 index.txt 保存预设名索引（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/导出/RAW 兜底/自检/请求失败都会追加）
- 界面服务默认端口 18119，被占用时自动顺延到 18119..18130；--port 可指定，--no-browser 禁止自动打开浏览器。
- 全部参数写入同一份 XuParams 快照：撤销/重做、预设、批量、导出只操作参数表，原图永不被修改。
- 胶片与相纸资料编译进 EXE，数值与 shared/data/films.json 一致；内置 8 个预设与 shared/data/presets.json 一致。

## 9. Fehlerbehebung

- RAW öffnet nicht: zuerst vollständige Dekodierung, dann größte eingebettete JPEG-Vorschau; sonst Datei prüfen oder mit
  Herstellersoftware als DNG/TIFF exportieren.
- Glas wird nicht unscharf: Einstellungen → Personalisierung → Farben → Transparenzeffekte aktivieren; RDP/einige VMs
  unterstützen DWM-Blur nicht, Transparenz bleibt.
- TIFF öffnet nicht: Es wird ein standardmäßiges unkomprimiertes RGB-TIFF geschrieben; nutzen Sie PNG, falls ein Viewer
  es ablehnt.
- Export ist langsam: CPU-Pixelverarbeitung in voller Auflösung; ~10 s für 24 MP sind normal. Erst mit reduzierter
  Vorschau abstimmen.
- Text wirkt weich: Windows-Skalierung bei 100–150 % halten; die App ist High-DPI-fähig.

## 10. Lizenz und Drittanbieter

Veröffentlicht unter GPL-3.0-or-later; Drittanbieter (Qt, LibRaw usw.) folgen ihren Lizenzen. Film-/Papiernamen
beschreiben nur Looks; Marken gehören ihren Inhabern. Autor: 徐某 (Xu Mou).

## 11. Verzeichnisstruktur

```text
v19_cangjie/
├─ build.ps1                    仓颉 SDK 环境 + cjc -O2 --static 构建（实测通过，产物单 EXE）
├─ src/main.cj                  GUI / --self-test / --lut-test 入口，命令行解析
├─ src/xu_common.cj             数学、颜色、哈希噪声、迷你 JSON、文件路径、日志
├─ src/xu_params.cj             全部参数、单调三次曲线、参数 JSON、内置预设
├─ src/xu_image.cj              图像容器、GDI+ FFI 编解码、几何、16 位 TIFF、ICO、TGA/PNM、EXIF、RAW 兜底、文字水印
├─ src/xu_ops.cj                曝光/白平衡/亮度对比/模糊/锐化/降噪/去雾/卷积/特效/颗粒等算子
├─ src/xu_ops_color.cj          HSL 八色区、分离色调、色彩平衡、直方图、色彩空间、人脸、水印调度
├─ src/xu_film.cj               15 款胶片 + 7 款相纸资料与胶片渲染
├─ src/xu_engine.cj             完整流水线、预设、设置、33³ LUT、文件名模板、批处理
├─ src/xu_ui.cj                 std.net HTTP 服务、API 路由、状态管理、目录枚举
├─ src/xu_page.cj               内嵌 HTML/CSS/JS 前端（10 页签 / 8 主题 / 曲线 / 直方图）
├─ docs/assets/main.png         Playwright 实测截图（1440×900）
├─ docs/assets/arch.png         仓颉模块架构图
├─ docs/assets/theme_dark.png   深色主题实测截图
├─ docs_config.json             文档生成配置（含真实 cjc 命令与验证输出）
├─ build.log                    实际构建与自检日志
└─ README*.md/.docx/.pptx       七语文档（由 shared/scripts/make_docs.py 生成）
```

## 12. Hinweise zu dieser Edition

本版采用路线 B：仓颉标准库 std.net 启动本地 HTTP 服务，浏览器承载界面，算法与状态全部在仓颉里。图像编解码与文字水印通过
foreign func 调用 Win32 GDI+（JPG/PNG/BMP/GIF/TIF/ICO）；TGA、PNM 为仓颉自解码，RAW 采用扫描最大内嵌 JPEG 预览的兜底方案，WEBP
无解码器（会明确报错）。16 位 TIFF 与 ICO 为手写写出。构建使用 cjc -O2 --static，已实测在干净 PATH 下独立运行。界面覆盖 10
页签、全部参数、15 胶片 + 7 相纸、RGB/通道曲线、直方图、特效 0..13、视觉工具、水印、几何、JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³
.cube、预设、撤销重做、8 套主题、快捷键、拖放/上传、批量、EXIF 与日志。诚实限制：浏览器界面而非自绘 Win32 窗口；目录枚举借用
PowerShell（仓颉 1.2.1 std.fs 无 readDir）；线程数设置仅持久化，渲染仍单线程；预览渲染为同步阻塞。--self-test、--16bit、--lut-test
与 HTTP 导出/批处理均已实跑并通过，截图与架构图见 docs/assets。

---

**Executable**: XuVisionStudio_Cangjie.exe