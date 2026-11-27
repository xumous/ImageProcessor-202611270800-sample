# XuVision Studio — Python-3.14-/tkinter-Edition

> 静态单文件专业图像处理器 · 使用、构建与发布手册  
> Edition: Python 3.14 / tkinter / Pillow / numpy / PyInstaller 6  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in Python 3.14 / tkinter / Pillow / numpy /
PyInstaller 6; alle Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette entsprechen der
Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线、底部状态栏*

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
cd versions\v01_python_tk
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install --index-url https://mirrors.aliyun.com/pypi/simple/ --trusted-host mirrors.aliyun.com pillow numpy pyinstaller python-docx python-pptx windnd
.\.venv\Scripts\python.exe -m PyInstaller --onefile --windowed --icon ..\..\app.ico --name XuVisionStudio_Py --hidden-import windnd --noconfirm main.py
# 输出：dist\XuVisionStudio_Py.exe（约 32.6 MB，自包含单文件）
# 复制到工作区 dist：Copy-Item .\dist\XuVisionStudio_Py.exe ..\..\dist\XuVisionStudio_Py.exe -Force
```

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
Get-Item .\dist\XuVisionStudio_Py.exe | Select-Object Name,Length
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--self-test','.\_sample_photo.jpg','.\out.jpg' -Wait -PassThru
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--self-test','.\_sample_photo.jpg','.\out16.tif','--16bit' -Wait -PassThru
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--lut-test','.\look.cube' -Wait -PassThru
# 本机实测：三个命令退出码均为 0，out.jpg 230201 字节、out16.tif 5760152 字节、look.cube 1006329 字节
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
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常会追加记录）
- 内置 8 套主题与 8 个预设随程序打包；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 预览只用一个后台渲染线程；线程数设置会在下次启动前写入 OMP/OpenBLAS/MKL 环境变量，作为数值库的并行上限。
- 拖放由 windnd 调用 Win32 WM_DROPFILES 实现；若系统策略禁用拖放，仍可用“打开图片/打开文件夹”。
- 导出对话框可编辑文件名模板（%name% %film% %paper% %date% %time% %index%），点“应用模板”即时重算路径。
- tkinter 不能逐控件做半透明与圆角：玻璃主题以“面板-背景混色”近似，标题栏颜色跟随 Windows 系统主题（本版不调用 DWM 模糊）。
- RAW 只提取相机内嵌的最大 JPEG 预览，不做去马赛克；完整 RAW 解码需要链接 LibRaw 的版本。
- 批量处理对 .tif/.tiff 固定写 16 位无压缩 TIFF；单张导出可在导出对话框选择 8 位或 16 位。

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
v01_python_tk/
├─ main.py                  入口：GUI / --self-test / --lut-test / --screenshot
├─ xu_math.py               公共数学：钳制/插值/sRGB/HSV/色温/噪声/矩阵求逆
├─ xu_params.py             参数表、曲线数学、JSON 序列化
├─ xu_bitmap.py             位图容器、缩放/旋转/裁剪/保存/alpha 合成
├─ xu_raw.py                RAW 内嵌最大 JPEG 预览提取
├─ xu_imageops.py           全部手写像素算子 + 直方图
├─ xu_film.py               15 款胶片 + 7 款相纸资料与渲染
├─ xu_engine.py             渲染流水线、水印、人脸、LUT、16 位 TIFF
├─ xu_presets.py            内置/用户预设的保存、删除、导入、导出
├─ xu_settings.py           设置持久化、目录约定、崩溃日志
├─ xu_widgets.py            主题、滚动区、滑块、直方图、曲线、查看器、胶片条
├─ xu_main.py               主窗口：10 页签、撤销、渲染调度、导入导出、快捷键
├─ xu_dialogs.py            关于/设置/导出/批量对话框
├─ docs/assets/             main.png 与 arch.png（文档配图）
├─ README*.md               七语 Markdown 文档
├─ README*.docx             七语 Word 文档
└─ README*.ppt(x)           七语 PPT 文档
```

## 12. Hinweise zu dieser Edition

本版使用 Python 3.14 + tkinter 独立实现，Pillow 负责解码/编码与水印文字，numpy 负责像素矩阵运算，PyInstaller 打成单文件
EXE：目标机器无需安装 Python。像素算法全部手写（曝光、盒式/高斯/动感/径向模糊、反锐化、双边降噪、暗通道去雾、Sobel、伪彩色、浮雕、素描、双色调、HSL
八色区、三色调平衡、分离色调、胶片特性曲线、颗粒、光晕、眩光、柔光镜、场景宽容度、对比遮罩、明暗场曲线、色彩空间矩阵等），不依赖
OpenCV/ImageMagick。RAW 采用“常规解码失败 → 扫描文件内最大内嵌 JPEG”兜底；能链接 LibRaw 的版本可获得完整 RAW 解码。16 位
TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目），33³ .cube LUT 只烘焙逐像素色彩变换、不烘焙空间效果。--self-test、--16bit 与
--lut-test 已在源码与打包后的 EXE 上实际执行通过（退出码均为 0）。

---

**Executable**: XuVisionStudio_Py.exe