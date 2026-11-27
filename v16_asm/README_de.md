# XuVision Studio — x86-64-Assembler-Version (MASM ml64)

> Professioneller Einzeldatei-Bildprozessor ohne Abhängigkeiten — Handbuch zu Nutzung, Build und Release  
> Edition: x86-64 MASM（ml64）/ Win32 API / GDI+ / 无 CRT 单文件  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in x86-64 MASM（ml64）/ Win32 API / GDI+ / 无 CRT 单文件;
alle Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette entsprechen der Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*Hauptfenster: Werkzeugleiste oben, zehn Parameter-Register und Schieberegler links, Viewer und Filmstreifen in der
Mitte, Histogramm und Kurven rechts*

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
# 以下命令在 cmd / Developer Command Prompt 中执行；直接运行 build.bat 即可完成全部三步
cd versions\v16_asm
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
rc /nologo /fo build\xu.res resources.rc
cd src
ml64 /nologo /c /W3 /Zi xu_common.asm xu_image.asm xu_ops.asm xu_ops_color.asm xu_film.asm xu_params.asm xu_engine.asm xu_ui.asm main.asm
cd ..
link /nologo /SUBSYSTEM:WINDOWS /ENTRY:XuMainEntry /NODEFAULTLIB /OPT:REF /DEBUG /PDB:build\xu.pdb /MAP:build\xu.map /OUT:build\XuVisionStudio_ASM.exe build\xu.res src\xu_common.obj src\xu_image.obj src\xu_ops.obj src\xu_ops_color.obj src\xu_film.obj src\xu_params.obj src\xu_engine.obj src\xu_ui.obj src\main.obj kernel32.lib user32.lib gdi32.lib gdiplus.lib comdlg32.lib shell32.lib shlwapi.lib dwmapi.lib ole32.lib comctl32.lib advapi32.lib msimg32.lib uxtheme.lib
copy /Y build\XuVisionStudio_ASM.exe ..\..\dist\XuVisionStudio_ASM.exe
# 实测输出：Assembling 九个模块后 BUILD_OK；EXE 1,027,072 字节
```

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--self-test','.\sample.jpg','.\out.jpg' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--self-test','.\sample.jpg','.\out16.tif','--16bit' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--lut-test','.\look.cube' -Wait -PassThru; $p.ExitCode
Get-Item .\out.jpg, .\out16.tif, .\look.cube | Select-Object Name,Length
# 实测：SELF_TEST_OK out.jpg x 800 / SELF_TEST_OK out16.tif x 800 / LUT_TEST_OK look.cube，退出码均为 0
# 实测字节：out.jpg 29,083；out16.tif 2,880,152（TIFF BitsPerSample=(16,16,16)）；look.cube 1,009,915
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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.ini（主题、玻璃透明度、预览长边、线程数、撤销层数、导出质量、窗口几何、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某；同名覆盖内置）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开、保存、导出自检都会追加）
- 胶片与相纸资料以汇编数据表编译进 EXE，值与 shared/data/films.json 一致；参数与曲线结构见 src/xu_defs.inc。
- 界面所有参数写入同一份参数快照 g_params（6400 字节），撤销/重做/预设/导出都只操作参数表，原图永不被修改。
- 源码全部为 UTF-8 无 BOM（ml64 遇 BOM 会报 A2044）；修改请保持该编码。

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
v16_asm/
├─ build.bat                  MASM x64 单 EXE 构建脚本（rc + ml64 + link，实测通过）
├─ build.log                  真实构建/自检/GUI 验证日志与本轮修复摘要
├─ resources.rc              图标与版本信息（VS_VERSION_INFO，作者徐某）
├─ src/xu_defs.inc           全局常量、结构偏移、XENTER/XLEAVE 栈帧宏
├─ src/xu_common.asm         数学/颜色打包/UTF-8/字符串/数字格式化/迷你 JSON/INI/日志/路径
├─ src/xu_image.asm          XuImage 引用计数、JPG/PNG/BMP/GIF/TIFF/ICO 编解码、几何、16 位 TIFF
├─ src/xu_params.asm         全部参数、单调三次曲线 LUT、参数 JSON 读写
├─ src/xu_film.asm           15 款胶片 + 7 款相纸资料与胶片渲染
├─ src/xu_ops.asm            曝光/曲线/模糊/锐化/降噪/HSL/分离色调/暗角等像素算子
├─ src/xu_ops_color.asm      色彩分区、统计与直方图、色彩空间、人脸定位、水印
├─ src/xu_engine.asm         流水线、预设、设置、33³ LUT、保存
├─ src/xu_ui.asm             主窗口、工具栏、10 页签、滑块、自绘查看器/直方图/曲线/胶片条
├─ src/xu_slidetab.inc       参数控件表（181 条，56 字节/条）
├─ src/xu_filmtab.inc       胶片/相纸数据表
├─ src/xu_ftab.inc          滤镜/预设数据表
├─ src/main.asm             XuMainEntry：GUI / --self-test / --16bit / --lut-test
├─ docs/assets/main.png      实际启动截图（1342×813，客户区）
├─ docs/assets/arch.png      汇编模块架构图
├─ docs_config.json          文档生成配置（含真实 ml64/link 命令）
├─ sample.jpg                自检/演示用测试图（800×600）
├─ out.jpg / out16.tif       命令行自检产物（JPEG / 16 位 TIFF）
├─ look.cube                 --lut-test 产物（33³ HALD CLUT）
├─ sample_export.jpg         GUI 导出动作实测产物（800×600 JPEG）
└─ README*.md/.docx/.ppt/.pptx 七语文档（由 shared/scripts/make_docs.py 生成）
```

## 12. Hinweise zu dieser Edition

本版是 x86-64 纯汇编实现的独立版本：UI 全部由 user32/gdi32 手工绘制，主窗口、工具栏、10 个参数页签、181
条参数控件、查看器、直方图、曲线与胶片条均为自绘；像素算法（曝光、白平衡、胶片特性曲线、模糊、锐化、降噪、HSL、分离色调、色彩空间、人脸定位、水印）逐条手写，不依赖
OpenCV/ImageMagick。GDI+ 仅通过手写扁平接口负责编解码与文字水印，16 位 TIFF 完全手写。链接时 /NODEFAULTLIB，不引入任何 C
运行库，最终得到零依赖单 EXE。构建使用 VS 的 ml64 + link，命令行 --self-test、--16bit、--lut-test 均实际运行并通过；GUI
侧通过消息驱动自动化实测了页签切换、滑块拖动重绘、导出 JPEG 与正常关闭。

---

**Executable**: XuVisionStudio_ASM.exe