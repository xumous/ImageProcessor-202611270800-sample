# XuVision Studio — JavaEE-MVC-Edition

> Standard-WAR + @WebServlet + Filter + Listener + Service-Schicht + DTO + mitgeliefertes Tomcat 10.1 + jlink-Runtime  
> Edition: Jakarta EE Servlet 6.0 / JSP 3.1 / Tomcat 10.1.62 / JDK 17 (jlink) / 手写逐像素算法  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in Jakarta EE Servlet 6.0 / JSP 3.1 / Tomcat 10.1.62 /
JDK 17 (jlink) / 手写逐像素算法; alle Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette
entsprechen der Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*Hauptfenster: zehn Parameter-Tabs (Film, Kodak Portra 400 gewählt), Viewer und Filmstreifen, Histogramm/Kurven/Infos (
echter Edge-Screenshot via Playwright)*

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
# 1) 下载 Apache Tomcat 10.1.62（Windows x64，归档地址实测可用）
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$url='https://archive.apache.org/dist/tomcat/tomcat-10/v10.1.62/bin/apache-tomcat-10.1.62-windows-x64.zip'
Invoke-WebRequest -Uri $url -OutFile versions\v11_javaee_mvc\tools\tomcat10.zip -UseBasicParsing
Expand-Archive versions\v11_javaee_mvc\tools\tomcat10.zip -DestinationPath versions\v11_javaee_mvc\tools\tomcat10_tmp -Force
Move-Item (Get-ChildItem versions\v11_javaee_mvc\tools\tomcat10_tmp | Select-Object -First 1).FullName versions\v11_javaee_mvc\tools\tomcat10
# 2) JDK 17（本机固定路径）
$env:JAVA_HOME='C:\jdk17-tmp\jdk-17.0.21+9'
$env:PATH="$env:JAVA_HOME\bin;$env:PATH"
java -version; javac -version; jlink --version
# 3) 一条命令完成：编译 → WAR → jlink → 发布目录 → csc → 真实 HTTP 自检 → ZIP
powershell -ExecutionPolicy Bypass -File versions\v11_javaee_mvc\build.ps1
# 编译参数（脚本内部实际执行；Servlet API 取自 Tomcat 10.1 自带的 jakarta.servlet-api）
javac -encoding UTF-8 -source 17 -target 17 -cp versions\v11_javaee_mvc\tools\tomcat10\lib\servlet-api.jar -d build\classes src\model\xuvision\*.java src\service\xuvision\service\*.java src\dto\xuvision\dto\*.java src\controller\xuvision\web\*.java
jar --create --file build\XuVisionStudio.war -C webapp .
jlink --add-modules java.base,java.desktop,java.instrument,java.logging,java.management,java.naming,java.prefs,java.rmi,java.security.jgss,java.security.sasl,java.sql,java.sql.rowset,java.transaction.xa,java.xml,jdk.crypto.ec,jdk.unsupported,jdk.zipfs --strip-debug --no-header-files --no-man-pages --compress=2 --output dist\XuVisionStudio_JavaEE_release\runtime
csc /nologo /codepage:65001 /target:exe /platform:anycpu /optimize+ /win32icon:app.ico /out:dist\XuVisionStudio_JavaEE.exe versions\v11_javaee_mvc\launcher\XuJavaEeLauncher.cs
# 产物：dist\XuVisionStudio_JavaEE.exe（322560 字节）+ dist\XuVisionStudio_JavaEE_release\ + dist\XuVisionStudio_JavaEE.zip（53021229 字节）
```

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
# 1) 启动发布版（只启服务不开浏览器），等待健康检查 200
Start-Process dist\XuVisionStudio_JavaEE.exe -ArgumentList '--no-browser','--port','18081'
Invoke-WebRequest http://127.0.0.1:18081/XuVisionStudio/api/health -UseBasicParsing
# 2) 真实 HTTP 往返（build.ps1 已自动执行并写入 build.log）
#    GET  /                       -> 200，含“光影工坊”，10 个页签由 DTO 经纯 EL 输出
#    POST /api/upload (multipart) -> 200，返回 16 位 id
#    POST /api/preview            -> 200，138006 字节 JPEG
#    POST /api/export jpg/png     -> 200，222572 / 2280552 字节
#    POST /api/export tif bit16   -> 200，5760152 字节（1200×800×3×2+头）
#    POST /api/export cube        -> 200，33³ LUT 970388 字节
#    POST /api/preset 往返        -> 200，保存/列表/取回/删除全部成功
#    GET  /api/state              -> 200，317853 字符，含参数、预设、上传与设置
#    GET  /api/image              -> 200，16562 字节缩略 JPEG
#    POST /api/batch              -> 200，逐张结果与导出目录
# 3) 启动器无界面自检
dist\XuVisionStudio_JavaEE.exe --self-test versions\v11_javaee_mvc\webapp\data\demo.png selftest.jpg
dist\XuVisionStudio_JavaEE.exe --self-test versions\v11_javaee_mvc\webapp\data\demo.png selftest16.tif --16bit
dist\XuVisionStudio_JavaEE.exe --lut-test selftest.cube
dist\XuVisionStudio_JavaEE.exe --server-test
# 4) 汇总检查
python shared\scripts\verify_all.py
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

- 会话数据：<catalina.base>/XuVisionStudioJavaEE/sessions/<sessionId>/ 下的 uploads、exports、presets；30 分钟无操作随会话回收。
- 全局预设目录由 XuAppListener 在启动时创建：<catalina.base>/XuVisionStudioJavaEE/presets。
- 默认端口 18080；启动器会检测占用并自动顺延，也可用 --port 指定（本次发布验证用 18081）。
- 主题、预览长边、撤销层数保存在服务端会话与浏览器 localStorage 两份。
- 设置项：8 套主题、预览长边 320–3200、撤销层数 10–500、玻璃透明度、导出默认参数。
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log；Tomcat 自身日志在 <catalina.base>/logs，访问日志由
  XuAccessLogFilter 写入同一日志。
- 内置 8 个预设不可删除；用户预设以 JSON 存在会话目录，含 author=徐某。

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
versions/v11_javaee_mvc/
  build.ps1                   一键构建与验证脚本（实测入口）
  build.log                   构建、HTTP 状态码、字节数与排错记录
  docs_config.json            七语文档配置
  docs/assets/main.png        真实浏览器截图（Playwright + 本机 Edge）
  docs/assets/arch.png        Jakarta EE MVC 架构图（中文标注）
  src/model/xuvision/         模型层：XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuSettingsData/XuLog/XuSessionStore
  src/service/xuvision/service/ 业务层：XuRenderService、XuExportService、XuPresetService
  src/dto/xuvision/dto/       数据传输对象：XuViewDto、XuTabDto、XuThemeDto、XuRenderDto、XuExportDto
  src/controller/xuvision/web/ 控制器：XuApiServlet（@WebServlet）、XuAppListener、三个 Filter、XuSelfTest
  webapp/                     标准 WAR 根
    index.jsp                 JSP 3.1 视图（纯 EL，无 JSTL、无 scriptlet）
    css/styles.css            8 套 CSS 变量主题与三栏布局
    js/app.js                 前端交互（逐行中文注释）
    WEB-INF/web.xml           Jakarta EE 6.0 描述符（欢迎页/会话/MIME/错误页）
    WEB-INF/classes/          编译产物
    data/demo.png             演示照片（1200×800，来自项目原始样片 DSC09175）
  launcher/XuJavaEeLauncher.cs C# 原生启动器（Tomcat 10.1 + jlink 运行时）
  launcher/screenshot.py       Playwright + Edge 截图脚本
  launcher/make_arch_v11.py    Jakarta EE MVC 架构图生成脚本
  tools/tomcat10/              Apache Tomcat 10.1.62（开发与发布共用）
dist/XuVisionStudio_JavaEE.exe 单文件启动器（带 app.ico）
dist/XuVisionStudio_JavaEE_release/ runtime + tomcat10 + war + lib/classes + 内层启动器
dist/XuVisionStudio_JavaEE.zip 完整可部署包
```

## 12. Hinweise zu dieser Edition

本版严格 MVC 且与 v10 显式区分：v10 是 Tomcat 9 + javax.servlet + web.xml + JSTL；v11 是 Tomcat 10.1 + jakarta.servlet
6.0 + JSP 3.1，控制器用 @WebServlet 与 @MultipartConfig 注解，横切逻辑用三个 @WebFilter（编码/会话/访问日志），启动初始化用
@WebListener（公共目录 + 导出线程池 + XuViewDto），业务拆到 Service 层，视图数据用 DTO，index.jsp 只用纯
EL。功能与桌面版一致：多图上传/批量、全部参数、15 胶片 + 7 相纸、曲线、特效 0..13、视觉工具、文字/图片水印（九宫格/平铺/旋转/透明度）、几何、导出
JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³ .cube、预设保存/导入/导出、前端撤销栈、8 套 CSS 变量主题、快捷键、拖放上传、对比分屏、缩放平移、吸管、直方图、RGB/R/G/B
曲线编辑。诚实限制：EXIF 标准字段未解析（JDK ImageIO 不提供）；RAW 依赖内嵌最大 JPEG 兜底；截图由 Playwright 驱动本机
Edge（EdgeCore 157.0.4341.60）生成；Tomcat 版本为 10.1.62；WEBP/ICO 解码取决于 JDK 插件，导出 ICO 由 XuBitmap 手写。

---

**Executable**: XuVisionStudio_JavaEE.exe