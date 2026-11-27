# XuVision Studio — Kotlin-/JVM-/Swing-Edition

> Kotlin 重写 UI、原样复用 Java 引擎的桌面图像处理器 · 使用、构建与发布手册  
> Edition: Kotlin 2.1.20 / JVM 17 / Swing(AWT) / Java 引擎互操作  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in Kotlin 2.1.20 / JVM 17 / Swing(AWT) / Java 引擎互操作;
alle Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette entsprechen der Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*主界面：左侧竖排 10 个参数页签、中央查看器与胶片条、右侧直方图/四通道曲线/信息、底部状态栏*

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

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
$R = "C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite"
& "$R\dist\XuVisionStudio_Kotlin.exe" --self-test "$R\docs_assets_csharp\main_crop.png" "$R\versions\v09_kotlin\build\selftest.jpg"
& "$R\dist\XuVisionStudio_Kotlin.exe" --self-test "$R\docs_assets_csharp\main_crop.png" "$R\versions\v09_kotlin\build\selftest16.tif" --16bit
& "$R\dist\XuVisionStudio_Kotlin.exe" --lut-test "$R\versions\v09_kotlin\build\look.cube"
Start-Process -FilePath "$R\dist\XuVisionStudio_Kotlin.exe"   # 无参数进入 GUI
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

- 设置与最近文件：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json（若 %APPDATA% 不可用则退回用户主目录）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/保存/导出与未处理异常追加记录）
- 启动链：dist\XuVisionStudio_Kotlin.exe → XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe → runtime\bin\java(w)
  .exe -cp app\XuVisionStudio_Kotlin.jar xuvision.MainKt
- 命令行模式下内层启动器调用 java.exe 并等待，--self-test / --lut-test 的输出与退出码会原样回传终端；GUI 模式调用
  javaw.exe 并隐藏控制台。
- 运行时由 jlink 裁剪（java.base/java.desktop/java.logging/java.xml/java.prefs/jdk.unsupported），约 44 MB，全部位于 EXE 同级的
  XuVisionStudio_Kotlin_release 文件夹，不写系统目录与注册表。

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

## 12. Hinweise zu dieser Edition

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