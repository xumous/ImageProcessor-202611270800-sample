# XuVision Studio — C++17 / Win32 Native Edition

> Professioneller Einzeldatei-Bildprozessor — Handbuch für Nutzung, Build und Release  
> Edition: C++17 / Win32 / GDI+ / MSVC 14.50 / MT 静态运行库  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in C++17 / Win32 / GDI+ / MSVC 14.50 / MT 静态运行库;
alle Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette entsprechen der Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*Hauptfenster: zehn Parameter-Tabs links, Viewer und Filmstreifen in der Mitte, Histogramm und Kurven rechts,
Statusleiste unten (echter Screenshot)*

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
cd versions\v08_cpp_vs
.\build.bat
# 或者使用 Visual Studio 工程（实测通过）：
"C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" XuVision.vcxproj /p:Configuration=Release /p:Platform=x64 /m
copy /Y build\XuVisionStudio_CPP.exe ..\..\dist\XuVisionStudio_CPP.exe
# 输出：build\XuVisionStudio_CPP.exe（约 1.26 MB，/MT 单文件，无第三方 DLL）
```

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
Get-Item .\build\XuVisionStudio_CPP.exe | Select-Object Name,Length
.\build\XuVisionStudio_CPP.exe --self-test ..\v02_java_swing\build\selftest.jpg .\build\final_selftest.jpg
.\build\XuVisionStudio_CPP.exe --self-test ..\v02_java_swing\build\selftest.jpg .\build\final_selftest16.tif --16bit
.\build\XuVisionStudio_CPP.exe --lut-test .\build\final_look.cube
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

- 设置与最近文件：%USERPROFILE%\XuVisionStudio\settings.json
- 用户预设：%USERPROFILE%\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log
- 内置 8 套主题、8 个预设、15 款胶片与 7 款相纸随程序编译；撤销层数、预览长边、线程数、窗口几何均可持久化。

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
v08_cpp_vs/
├─ XuVision.vcxproj        Visual Studio 工程（Release x64，/MT，单 EXE）
├─ build.bat               命令行一键构建（vcvars64 + cl + link）
├─ resources.rc            图标与版本信息
├─ src/XuCommon.h/.cpp     钳制/插值/色彩空间/HSV/日志/并行/路径/计时
├─ src/XuJson.h/.cpp       徐某手写 JSON 解析与序列化
├─ src/XuParams.h/.cpp     参数表、单调三次曲线、JSON 持久化
├─ src/XuImage.h/.cpp      全部手写像素算子与直方图
├─ src/XuFilm.h/.cpp       15 款胶片 + 7 款相纸资料与渲染
├─ src/XuFace.h/.cpp       肤色分割 + 连通域人脸定位
├─ src/XuEngine.h/.cpp     流水线、水印、LUT 烘焙
├─ src/XuIO.h/.cpp         GDI+ 读写、RAW 预览兜底、手写 16 位 TIFF、EXIF
├─ src/XuPresets.h/.cpp    内置/用户预设保存、删除、导入、导出
├─ src/XuSettings.h/.cpp   设置持久化与最近文件
├─ src/XuTheme.h/.cpp      8 套主题配色
├─ src/XuUi.h/.cpp         主窗口、自绘控件、对话框与全部交互
├─ src/main.cpp            入口：GUI / --self-test / --lut-test
├─ docs/assets/            main.png（真实截图）与 arch.png
└─ README*.md/.docx/.pptx  七语文档
```

## 12. Hinweise zu dieser Edition

本版使用 Visual Studio 18（MSVC 14.50）+ C++17，Win32 API 自绘界面，GDI+ 负责 JPG/PNG/BMP/GIF/TIF 读写，16 位 TIFF
为手写小端未压缩格式。图像算法全部手写，不依赖 OpenCV/ImageMagick/任何第三方库；JSON 也是手写实现。RAW 采用“常规解码失败→扫描最大内嵌
JPEG 预览”的兜底。自检与 LUT 命令已在本机实际执行并通过（SELF_TEST_OK / LUT_TEST_OK）。GUI 已实际启动并完成：打开图片 →
调整滑块 → 撤销 → 套用预设 → 导出。

---

**Executable**: XuVisionStudio_CPP.exe