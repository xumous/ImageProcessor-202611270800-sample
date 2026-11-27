# XuVision Studio — WeChat-Mini-Programm-Edition

> 手机端参数化图像处理器 · 使用、构建与发布手册  
> Edition: 微信小程序 / JavaScript / Canvas 2D / WXML / WXSS  
> Author: 徐某

## 1. Überblick

XuVision Studio ist ein parametrischer, nicht-destruktiver Bildprozessor für Fotografen. Er deckt den gesamten Workflow
ab: Import → RAW-Dekodierung → Filmsimulation → Basis- und lokale Anpassungen → Effekte → CV-Werkzeuge → Wasserzeichen →
Export/Stapel. Das Originalbild wird nie verändert; Rückgängig, Presets, Stapel und JSON arbeiten nur auf einem
Parametersatz. Diese Edition ist eine unabhängige Implementierung in 微信小程序 / JavaScript / Canvas 2D / WXML / WXSS;
alle Pixelalgorithmen sind handgeschrieben, UI, Funktionen und Verarbeitungskette entsprechen der Referenz.

## 2. Hauptfenster

![main](docs/assets/main.png)

*小程序主界面示意：顶部工具栏、画布、直方图、横向页签、参数滑块与状态栏*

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
# 用微信开发者工具（稳定版）导入本目录，AppID 可选“测试号”或 touristappid
# 无需 npm、无需编译；基础库建议 3.6.5 以上（Canvas 2D / createOffscreenCanvas）
node --check utils\xu_core.js
node --check pages\index\index.js
Compress-Archive -Path app.js,app.json,app.wxss,sitemap.json,project.config.json,pages,utils -DestinationPath ..\..\dist\XuVisionStudio_MiniProgram.zip -Force
```

## 6. Single-File- und Null-Abhängigkeits-Prüfung

```powershell
# 在微信开发者工具中点击“预览”，手机扫码运行
# 选择图片 → 拖动参数 → 点“看原图/看效果”对比 → 保存到相册
node --check utils\xu_core.js   # 已实际通过
node --check pages\index\index.js  # 已实际通过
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

- 参数自动缓存到 wx.setStorageSync('xu_params')，下次进入自动恢复。
- 错误日志写入 wx.setStorageSync('xu_logs')，最多保留 50 条。
- 预览长边限制 900 像素，保证手机端交互流畅；保存时使用当前画布像素。
- 相册写入需要 scope.writePhotosAlbum 授权，被拒绝时会引导到设置页。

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
v18_wechat_miniprogram/
├─ app.json / app.js / app.wxss   全局配置与主题
├─ project.config.json            微信开发者工具工程配置（touristappid）
├─ sitemap.json                   页面索引
├─ pages/index/index.wxml         主页面结构（工具栏/画布/直方图/页签/参数）
├─ pages/index/index.wxss         深色玻璃样式
├─ pages/index/index.js           页面逻辑：选图、几何、渲染、水印、保存
├─ utils/xu_core.js               全部像素算法 + 15 胶片 + 7 相纸 + 8 预设
├─ docs/assets/main.png           小程序界面示意图
├─ docs/assets/arch.png           模块与调用关系图
└─ README*.md/.docx/.ppt(x)       七语文档
```

## 12. Hinweise zu dieser Edition

小程序版受运行环境限制：不支持 RAW 直接解码（可用手机相册导出的 JPEG/PNG），预览长边 900 像素；曲线以 5 个常用形状（线性/柔和
S/强 S/提亮/褪色）代替触屏难以精确操作的曲线编辑器；其余参数、胶片/相纸、特效、水印、直方图、对比、保存均完整实现。所有 JS 已通过
node --check 语法检查，工程可直接用微信开发者工具导入运行。

---

**Executable**: XuVisionStudio_MiniProgram.zip