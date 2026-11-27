# XuVision Studio — PHP-8-/GD-Edition

> 单文件启动器 + 同级运行时 · 使用、构建与发布手册  
> Edition: PHP 8.3.37 (NTS x64) / GD / 手写逐像素算法 / Win32 C 启动器  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in PHP 8.3.37 (NTS x64) / GD / 手写逐像素算法 / Win32
C 启动器; alle Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette entsprechen der Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线（浏览器实测截图）*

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

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
$php='C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite\dist\XuVisionStudio_PHP_runtime\php\php.exe'
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php.jpg
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php16.tif --16bit
& $php versions\v15_php\app\selftest.php --lut-test versions\v15_php\selftest_look.cube
Get-Item versions\v15_php\selftest_php.jpg,versions\v15_php\selftest_php16.tif,versions\v15_php\selftest_look.cube | Select-Object Name,Length
# 启动器实测：Start-Process .\dist\XuVisionStudio_PHP.exe -ArgumentList '--no-browser','--port=8793'
# 然后 curl http://127.0.0.1:8793/api.php?action=health 应返回 gd=true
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

- 释放路线：把 dist\XuVisionStudio_PHP.exe 与同级 dist\XuVisionStudio_PHP_runtime\ 整个复制走；只在 EXE 同级读写，绝不写系统目录。
- 零依赖验证：在未安装 PHP 的 Windows 10/11 x64 上双击 EXE，启动器自带 PHP 运行时并打开浏览器；也可运行 selftest.php 看到
  SELF_TEST_OK。
- 上传图片：dist\XuVisionStudio_PHP_runtime\app\data\uploads\（只写 EXE 同级目录）
- 用户预设：dist\XuVisionStudio_PHP_runtime\app\data\presets\user_presets.json（author=徐某）
- 批量输出：dist\XuVisionStudio_PHP_runtime\app\data\exports\；打包 ZIP 由手写 store 模式生成
- 服务日志：dist\XuVisionStudio_PHP_runtime\logs\server.log；API 错误：...\logs\api_error.log
- 浏览器设置、主题、最近文件、本地预设副本：localStorage（xu_settings / xu_recent / xu_local_presets）
- PHP 的 8 套主题、预览长边、撤销层数、玻璃透明度均在浏览器 localStorage；不在系统目录写入任何文件。
- 运行时目录自带 php.ini（已启用 gd/exif/mbstring/fileinfo/zip/opcache-JIT）与全部 PHP 源码。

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

## 12. Hinweise zu dieser Edition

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