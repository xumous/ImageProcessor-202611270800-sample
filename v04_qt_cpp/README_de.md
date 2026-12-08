# XuVision Studio

> Professioneller Einzeldatei-Bildprozessor · Handbuch für Nutzung, Build und Release  
> Version 1.0.0 · Autor: Xu Mou (Signatur nur im Info-Dialog und in Quellcode-Kommentaren)

![Hauptfenster](docs/assets/main.png)

*Hauptfenster*

## 1. Überblick

XuVision Studio ist ein Desktop-Bildprozessor für Fotografen: Import → RAW-Entwicklung → Filmsimulation → Basis- und
lokale Anpassungen → Effekte → Wasserzeichen → Export / Stapelverarbeitung.

Vollständig in C++17 mit Qt 6 Widgets geschrieben. Das Hauptfenster stammt aus mainwindow.ui (Qt Designer);
Parameterpaneele, Viewer, Histogramm und Kurveneditor werden im Code aufgebaut. Alle Pixelalgorithmen sind
handgeschrieben, ohne OpenCV.

Die Oberfläche nutzt echtes transparentes Glas: transparentes rahmenloses Fenster, Windows-DWM-Acryl/Mica-Unschärfe auf
dem Desktop, halbtransparente Paneele mit Glanzkanten. Acht Themes, Opazität und Unschärfe einstellbar.

Schwere Schleifen laufen über QtConcurrent zeilen-/spaltenparallel und SIMD-freundlich. Vorschau in reduzierter
Auflösung, Export in voller Auflösung, gleiche Pipeline. RAW über statisches LibRaw, bei Fehlern eingebettete
JPEG-Vorschau.

Ergebnis: eine EXE (statisches Qt + statische MinGW-Runtime), lauffähig auf sauberem Windows 10/11 x64 ohne Qt.

## 2. Oberfläche

Das Fenster besteht aus Titelleiste, linker Dunkelkammer mit 10 Tabs, Viewer mit Filmstreifen, Histogramm/Kurveneditor
rechts und Statusleiste. Der Screenshot zeigt die echte Oberfläche mit dem Preset „Cinematic Teal & Orange“.

![Film-Tab](docs/assets/film.png)

*Film-Tab*

![Info-Dialog](docs/assets/about.png)

*Info-Dialog*

## 3. Funktionen

Jede Funktion besitzt Parameter, UI-Regler und gespeicherte Felder; Vorschau und Export nutzen dieselbe Pipeline.

|                      |                                                                                                                                                                                                                                                                                          |
|----------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Dateien**          | Einzelne/mehrere Dateien oder Ordner öffnen, Drag & Drop, Zwischenablage, zuletzt verwendet, EXIF. JPG/PNG/BMP/GIF/ICO/TGA/PNM; RAW ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF (volles LibRaw, Fallback eingebettete Vorschau).                                                                 |
| **Film**             | 15 Filme (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800), 7 Papiere; Stärke, Belichtung, Automessung, Vergrößerungsbelichtung, Y/M-Filter, Vorblitz, EDR. |
| **Raumeffekte**      | Korn (Stärke/Größe/Rauheit/Farbanteil), Halation (Stärke/Skalierung/Lichter-Schutz), Glare, Diffusion (Black/White Mist/Perl), Szenen-Latitude, Kontrastmaske, Objektivweichzeichnung, Vignette.                                                                                         |
| **Tonwerte**         | Belichtung, Helligkeit, Kontrast, Lichter, Schatten, Weiß, Schwarz, Gamma, Schwarz-/Weißpunkt; RGB-Hauptkurve plus R/G/B-Kurven (monotone kubische Interpolation).                                                                                                                       |
| **Farbe**            | Weißabgleich (2000–12000 K, Tönung, RGB-Feintuning, Grauwelt-Auto), Sättigung, Dynamik, Farbtonverschiebung, 8-Band-HSL, Farbbalance Schatten/Mitten/Lichter, Split-Toning.                                                                                                              |
| **Detail**           | Klarheit, Textur, Dunst entfernen, Schärfe (Stärke/Radius/Schwelle), Luminanz-/Farbrauschen; handgeschriebene Faltung, bilaterale Näherung, Dark-Channel.                                                                                                                                |
| **Effekte**          | Gauß-/Bewegungs-/Radialunschärfe, Pixelierung, Posterize, Pseudofarbe, Sobel, Schwellwert (fest/adaptiv), Relief, Soft Glow, Duotone, Skizze, Invertieren.                                                                                                                               |
| **Vision**           | Graugewichte, Mittelwertfilter, Gamma, fünf Tonfunktionen, fester/adaptiver Schwellwert, Sobel-Overlay, hautfarbenbasierte Gesichtserkennung, Gesicht weichzeichnen/aufhellen.                                                                                                           |
| **Geometrie**        | 90°-Drehungen, freies Begradigen (transparente Ecken automatisch entfernt), H/V-Spiegeln, Zuschneiden (frei/1:1/4:3/3:2/16:9/5:4), Ausgabegröße, Farbraum (sRGB/AdobeRGB/ProPhoto/P3/Rec2020).                                                                                           |
| **Wasserzeichen**    | Text oder Bild; 3×3-Positionen und Kachelung; Schrift, Größe, Farbe, Opazität, Drehung, Rand, Bildbreite.                                                                                                                                                                                |
| **Export**           | JPG/PNG/BMP/TIFF (8/16 Bit)/ICO; Qualität, Größe, Dateinamenschema, optional 33³-.cube-LUT.                                                                                                                                                                                              |
| **Stapel**           | Dateien/Ordner hinzufügen, Preset anwenden, gemeinsamer Zielordner/Format/Qualität, Fortschritt und Log.                                                                                                                                                                                 |
| **UI/Einstellungen** | Acht Themes, Unschärfe, Glasopazität, Vorschau-Kante, Threads, Undo-Tiefe, Clipping-Hinweise, Standardexport, Fenstergeometrie, zuletzt verwendet – alles gespeichert.                                                                                                                   |
| **Bearbeitung**      | Undo/Redo (500 ms zusammengefasst), Einstellungen kopieren/einfügen, alles zurücksetzen, Presets speichern/löschen/importieren/exportieren, Vorher/Nachher, Zoom/Pan, Tastenkürzel, Drag & Drop.                                                                                         |

## 4. Module

Die UI ändert Parameter, die Engine rendert daraus. Diagramm und Tabelle zeigen Aufgaben und Aufrufrichtungen.

![4. Module](docs/assets/arch_de.png)

|                              |                                                                                                                                                                                |
|------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **main.cpp**                 | Einstieg; App-Metadaten, statische Plugins, Schrift, Logging; Screenshot-/Selbsttest-Modus.                                                                                    |
| **xu_mainwindow**            | Hauptfenster: mainwindow.ui, Paneele, Aktionen/Kürzel, Dateiliste, Undo, Renderplanung, Import/Export, Stapel, Themes.                                                         |
| **xu_params**                | XuParams: Geometrie, WB, Ton, Farbe, Detail, Film, Effekte, Vision, Wasserzeichen, Export; JSON/Binär; Kurven.                                                                 |
| **xu_engine**                | Engine: Geometrie → WB → Belichtung → Film → Raumeffekte → Ton/Kurven → Farbe → Detail → Effekte → Vision → Korn/Wasserzeichen → Farbraum/Größe; Cache, LUT.                   |
| **xu_image**                 | Handgeschriebene Operatoren: Belichtung, Unschärfe, Schärfe, Rauschminderung, Dunst, Sobel, Schwellwert, Pseudofarbe, Relief, Skizze, HSL, Farbbalance, Histogramm, Farbräume. |
| **xu_film**                  | Film-/Papierbibliothek und Look: Kennlinien, Farbmatrizen, Tönungen, Vorblitz, Y/M-Filter, Automessung.                                                                        |
| **xu_face**                  | Handgeschriebene Gesichtserkennung: Hautsegmentierung, Morphologie, Komponenten, Bewertung.                                                                                    |
| **xu_io / xu_exif**          | Bild-IO: Qt + LibRaw + eingebettetes JPEG + handgeschriebener 8/16-Bit-TIFF; EXIF.                                                                                             |
| **xu_settings / xu_presets** | QSettings; integrierte/Benutzer-Presets als JSON.                                                                                                                              |
| **xu_theme / xu_glass**      | Acht Themes und Stylesheet; DWM-Acryl/Mica, runde Ecken, dunkle Titelleiste.                                                                                                   |
| **xu_widgets**               | Viewer, Histogramm, Kurveneditor, Glasgruppe, Reglerzeilen, Filmstreifen.                                                                                                      |
| **xu_dialogs / xu_batch**    | Info-, Einstellungs-, Export-, Wasserzeichen-, Größen-Dialoge; Stapellauf und Fortschritt.                                                                                     |

### 4.1 Aufrufketten

- Import: openPath → xuLoadImage → setSource → Vorschau → Renderplanung.
- Bearbeiten: Callback → XuParams → markChanged → Undo + 110 ms Debounce → Hintergrundrender → Anzeige.
- Export: quickExport → Dialog → Vollrender → optionale LUT → xuSaveImage.
- Stapel: Dialog → XuBatchRunner::run → Laden → Rendern → Pfad → Speichern.
- Presets: Suche → applyParams → Panel-Neuaufbau → Rendern; Undo speichert komplette Parametersätze.

## 5. Build

Verifiziert unter Windows 10/11 x64 mit Qt 6.8.1 (statisch), MinGW GCC 13.1 und dem beiliegenden LibRaw 0.21.2.

**Schritt 1: statische LibRaw-Bibliothek**

```powershell
qmake libraw.pro "CONFIG-=debug_and_release" "CONFIG+=release" "CONFIG+=staticlib"
mingw32-make -j8
# produces release-x86_64\liblibraw.a
```

**Schritt 2: Anwendung bauen**

```powershell
$env:PATH="C:\Qt\6.8.1\static-mingw\bin;C:\Qt\Tools\mingw1310_64\bin;"+$env:PATH
qmake XuVisionStudio.pro
mingw32-make -j8
# produces XuVisionStudio.exe (~24.6 MB)
```

Der CONFIG += static-Zweig der .pro setzt -static, QTPLUGIN und QT_STATIC_APP automatisch; es müssen keine DLLs kopiert
werden.

## 6. Einzeldatei und Nullabhängigkeit

Die EXE linkt Qt6Core/Gui/Widgets/Concurrent, LibRaw, MinGW-Runtimes, JPEG/GIF/ICO-Plugins und das
Windows-Plattform-Plugin statisch.

Prüfung 1: objdump -p XuVisionStudio.exe | findstr "DLL Name" zeigt nur System-DLLs (KERNEL32, USER32, GDI32, SHELL32,
ADVAPI32, ole32, dwmapi …), keine Qt6*.dll, libgcc, libstdc++ oder libwinpthread.

Prüfung 2: EXE allein auf eine Windows-10/11-x64-VM ohne Qt und Compiler kopieren, starten, bearbeiten, exportieren.

Prüfung 3: XuVisionStudio.exe --self-test foto.jpg out.jpg muss SELF_TEST_OK ausgeben; --lut-test out.cube prüft die
LUT.

```powershell
objdump -p .\XuVisionStudio.exe | findstr "DLL Name"
.\XuVisionStudio.exe --self-test .\photo.jpg .\out.jpg
.\XuVisionStudio.exe --self-test .\photo.jpg .\out16.tif --16bit
.\XuVisionStudio.exe --lut-test .\look.cube
```

## 7. Bedienung

1. „Bild öffnen“ klicken oder Dateien hineinziehen. Mehrfachauswahl möglich; der Filmstreifen zeigt Miniaturen.
2. Linke Tabs: Schnell, Film, Tonwerte, Farbe, Detail, Effekte, Vision, Presets.
3. Histogramm rechts zeigt RGB/Helligkeit live; Kurveneditor für RGB/R/G/B (ziehen, klicken zum Hinzufügen, Rechtsklick
   zum Löschen).
4. Backslash für Vorher/Nachher, W für Weißabgleich-Pipette.
5. Ctrl+E exportiert (16-Bit-TIFF, Größe, Wasserzeichen, 33³-.cube-LUT).
6. Ctrl+B für Stapelverarbeitung mit aktuellen Einstellungen oder Preset.

### 7.1 Tastenkürzel

|                            |                                   |
|----------------------------|-----------------------------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | Öffnen / Speichern / Exportieren  |
| `Ctrl+B`                   | Stapelverarbeitung                |
| `Ctrl+Z / Ctrl+Y`          | Undo / Redo                       |
| `Ctrl+0 / Ctrl+1`          | Einpassen / 100 %                 |
| `Ctrl++ / Ctrl+-`          | Zoom + / −                        |
| `\`                        | Vorher/Nachher                    |
| `W / F`                    | WB-Pipette / Gesicht              |
| `← / →`                    | Vorheriges / nächstes Bild        |
| `F11 / Ctrl+,`             | Vollbild / Einstellungen          |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | Einstellungen kopieren / einfügen |

## 8. Einstellungen

- Einstellungen liegen via QSettings unter HKEY_CURRENT_USER\Software\XuMou Studio\XuVisionStudio.
- Benutzer-Presets: %APPDATA%\XuMou Studio\XuVisionStudio\presets (JSON).
- Logs: %USERPROFILE%\XuVisionStudio\logs\xu_vision.log; unbehandelte Ausnahmen werden protokolliert.
- Fenstergeometrie, Theme, Opazität, Vorschau, Threads, Undo-Tiefe, Export und letzte Dateien werden beim Start
  wiederhergestellt.

## 9. Fehlerbehebung

- RAW öffnet nicht: zuerst LibRaw, dann eingebettete JPEG-Vorschau; sonst Datei prüfen oder als DNG/TIFF exportieren.
- Kein Glasblur: Windows → Personalisierung → Farben → Transparenzeffekte aktivieren. RDP und manche VMs unterstützen
  DWM-Blur nicht; die Transparenz bleibt echt.
- TIFF öffnet nicht: Standard-unkomprimiertes RGB-TIFF, 8/16 Bit; notfalls PNG verwenden.
- Export langsam: Vollrender ist ein Pixel-CPU-Algorithmus; ~10 s für 24 MP sind normal.
- Text unscharf: Windows-Skalierung zwischen 100 % und 150 % halten.
- Absturz: Log prüfen (Startargumente, Fehler, Schritte).

## 10. Lizenz

- Projekt unter GPL-3.0-or-later; durch statisches Qt wird alles GPL-kompatibel verteilt, Quellen liegen bei.
- Qt 6.8.1: LGPL-3.0 / GPL-3.0; GPL-Verteilung wegen statischer Linkung.
- LibRaw 0.21.2: LGPL-2.1 / CDDL-1.0, statisch gelinkt.
- Film-/Papiernamen beschreiben Looks; Marken gehören ihren Inhabern.
- Signatur: Xu Mou, nur im Info-Dialog und in Kommentaren.

## 11. Zwei Versionen

- Version 1 XuVisionStudio: englische Bezeichner; EXE XuVisionStudio.exe.
- Version 2 XuVisionStudio-ZH: Klassen/Funktionen/Member/Parameter/Schlüsselwörter/Typen auf Chinesisch (
  xu_cn_keywords.h); Funktionen identisch; EXE XuVisionStudioZH.exe.
- Beide werden getrennt zu Einzel-EXEs gebaut und können parallel installiert werden; Einstellungen/Presets getrennt.

> Dieses Dokument gilt für die Ausgabe XuVisionStudio. Die Befehle sind gleich; nur EXE-Name und Bezeichner
> unterscheiden sich.

## 12. Verzeichnisse

- src/: C++-Quellen.
- ui/mainwindow.ui: Qt-Designer-Hauptfenster.
- res/: app.ico und Ressourcen.
- third_party/libraw/: LibRaw 0.21.2 und statische Bibliothek.
- docs/assets/: Screenshots und Architektur.
- tools/: Generatoren (chinesische Version, Dokumentation).
- README*.md / README*.docx / README*.ppt: Dokumentation in 7 Sprachen.

---

Danke, dass Sie XuVision Studio nutzen. Möge es Ihnen helfen, Gesehenes in das gewünschte Foto zu verwandeln.
