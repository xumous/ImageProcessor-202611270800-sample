# XuVision Studio — Java-17-/Swing-Edition

> 零第三方库的 Java 桌面图像处理器 · 使用、构建与发布手册  
> Edition: Java 17 / Swing / Java2D / 纯 JDK 标准库  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in Java 17 / Swing / Java2D / 纯 JDK 标准库; alle
Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette entsprechen der Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*主界面：左侧竖排 10 个参数页签、中央查看器与胶片条、右侧直方图/曲线/信息、底部状态栏*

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

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest.jpg
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest16.tif --16bit
java -cp build\classes xuvision.Main --lut-test build\look.cube
..\..\dist\XuVisionStudio_Java.exe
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

- 设置与最近文件：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与打开/保存/导出动作会追加记录）
- 内置 8 套主题与 8 个预设随程序编译；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 高 DPI：启动参数固定 -Dsun.java2d.uiScale=1.0 与 -Dsun.java2d.dpiaware=true，保证 125%/150% 缩放下窗口不被裁剪。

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

## 12. Hinweise zu dieser Edition

本版为纯 JDK 标准库实现（Swing + AWT + ImageIO），不引入任何第三方库：TIFF 8/16 位写出、ICO 写出、RAW 内嵌最大 JPEG
提取、Fritsch-Carlson 单调三次曲线、全部像素算法均为手写并支持多线程。构建与打包已实际执行：javac 编译通过，--self-test 输出
SELF_TEST_OK 1065x801，--16bit 输出标准小端 RGB TIFF（II 42 / 11 个 IFD 条目），--lut-test 输出 35941 行 33³
.cube。释放路线：jpackage 生成的自包含运行时镜像全部放在仓库根 dist\XuVisionStudio_Java_release\ 文件夹内；极小的原生启动器
dist\XuVisionStudio_Java.exe 只负责转交参数并拉起 release\XuVisionStudio_Java.exe。所有运行时只放在 EXE 同级的
XuVisionStudio_Java_release 文件夹，绝不写入系统目录，卸载只需删除 EXE 与该文件夹。启动器已实测成功拉起打包版窗口（进程
XuVisionStudio_Java，窗口标题含 XuVision Studio）。

---

**Executable**: XuVisionStudio_Java.exe