# XuVision Studio

> Processeur d’images professionnel en fichier unique · Guide d’utilisation, de compilation et de diffusion  
> Version 1.0.0 · Auteur : Xu Mou (la signature n’apparaît que dans « À propos » et les commentaires du code)

![Fenêtre principale](docs/assets/main.png)

*Fenêtre principale*

## 1. Aperçu

XuVision Studio est un processeur d’images de bureau pour photographes : importation → décodage RAW → simulation
argentique → réglages de base et locaux → effets → filigrane → export / traitement par lot.

Écrit entièrement en C++17 avec Qt 6 Widgets : la fenêtre principale vient de mainwindow.ui (Qt Designer), les panneaux,
la visionneuse, l’histogramme et l’éditeur de courbes sont construits en code. Tous les algorithmes pixel sont écrits à
la main, sans OpenCV.

L’interface utilise un vrai verre transparent : fenêtre sans bord transparente, flou acrylique/Mica de Windows DWM sur
le bureau, panneaux semi-transparents et liserés lumineux. Huit thèmes, opacité et flou réglables.

Les boucles lourdes sont parallélisées par lignes/colonnes avec QtConcurrent et restent compatibles SIMD. L’aperçu est
rendu en basse résolution, l’export en pleine résolution. Les RAW sont décodés par LibRaw statique, avec secours sur
l’aperçu JPEG intégré.

Livrable : un seul EXE (Qt statique + runtime MinGW statique) fonctionnant sur un Windows 10/11 x64 sans Qt.

## 2. Interface

La fenêtre comprend une barre de titre, un panneau chambre noire à 10 onglets, une visionneuse avec pellicule, un
histogramme et un éditeur de courbes, et une barre d’état. La capture montre l’interface réelle avec le préréglage «
Cinéma teal & orange ».

![Onglet Film](docs/assets/film.png)

*Onglet Film*

![À propos](docs/assets/about.png)

*À propos*

## 3. Fonctionnalités

Chaque fonction possède ses paramètres, ses contrôles et sa persistance ; aperçu et export partagent le même pipeline.

|                     |                                                                                                                                                                                                                                                                                             |
|---------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Fichiers**        | Ouvrir un/plusieurs fichiers ou un dossier, glisser-déposer, coller, fichiers récents, EXIF. JPG/PNG/BMP/GIF/ICO/TGA/PNM ; RAW ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF (LibRaw complet, secours aperçu intégré).                                                                                |
| **Argentique**      | 15 films (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800), 7 papiers ; intensité, exposition, mesure auto, exposition de tirage, filtres Y/M, pré-flash, EDR. |
| **Effets spatiaux** | Grain (quantité/taille/rugosité/couleur), halation (quantité/échelle/protection), flare, diffusion (black/white mist/pearl), latitude de scène, masque de contraste, adoucissement optique, vignettage.                                                                                     |
| **Tonalité**        | Exposition, luminosité, contraste, hautes lumières, ombres, blancs, noirs, gamma, points noir/blanc ; courbe RVB + courbes R/V/B (interpolation cubique monotone).                                                                                                                          |
| **Couleur**         | Balance des blancs (2000–12000 K, teinte, corrections RVB, automatique monde gris), saturation, vibrance, teinte, HSL 8 bandes, balance ombres/moyens/hautes lumières, virage partiel.                                                                                                      |
| **Détail**          | Clarté, texture, dévoilement, netteté (quantité/rayon/seuil), réduction du bruit luminance/chrominance ; convolution, bilatéral approché, canal sombre, tout écrit à la main.                                                                                                               |
| **Effets**          | Flou gaussien/motion/radial, pixellisation, postérisation, pseudo-couleur, Sobel, seuil fixe/adaptatif, relief, halo doux, bichromie, croquis, inversion.                                                                                                                                   |
| **Outils vision**   | Poids de gris, filtre moyen, gamma, cinq fonctions tonales, seuil fixe/adaptatif, superposition Sobel, détection de visage par peau, adoucissement/éclaircissement du visage.                                                                                                               |
| **Géométrie**       | Rotations 90°, redressement libre (coins transparents rognés), miroir H/V, recadrage (libre/1:1/4:3/3:2/16:9/5:4), redimensionnement, espaces colorimétriques (sRGB/AdobeRGB/ProPhoto/P3/Rec2020).                                                                                          |
| **Filigrane**       | Texte ou image ; positions 3×3 et mosaïque ; police, taille, couleur, opacité, rotation, marge, largeur d’image.                                                                                                                                                                            |
| **Export**          | JPG/PNG/BMP/TIFF (8/16 bits)/ICO ; qualité, taille, modèle de nom, LUT .cube 33³ optionnelle.                                                                                                                                                                                               |
| **Lot**             | Ajout de fichiers/dossiers, préréglage, dossier/format/qualité communs, progression et journal.                                                                                                                                                                                             |
| **UI/réglages**     | 8 thèmes, flou, opacité, taille d’aperçu, threads, profondeur d’annulation, alertes de clipping, export par défaut, géométrie, fichiers récents — persistants.                                                                                                                              |
| **Édition**         | Annuler/rétablir (fusion 500 ms), copier/coller les réglages, tout réinitialiser, préréglages (sauver/supprimer/importer/exporter), comparaison avant/après, zoom/pan, raccourcis, glisser-déposer.                                                                                         |

## 4. Modules

L’interface modifie les paramètres, le moteur les lit pour rendre l’image. Le schéma et le tableau donnent les
responsabilités.

![4. Modules](docs/assets/arch_fr.png)

|                              |                                                                                                                                                                                       |
|------------------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **main.cpp**                 | Entrée ; métadonnées, plugins statiques, police, journal ; modes capture/autotest.                                                                                                    |
| **xu_mainwindow**            | Fenêtre principale : mainwindow.ui, panneaux, actions/raccourcis, fichiers, annulation, ordonnancement, import/export, lot, thèmes.                                                   |
| **xu_params**                | XuParams : géométrie, balance, tonalité, couleur, détail, film, effets, vision, filigrane, export ; JSON/binaire ; courbes.                                                           |
| **xu_engine**                | Moteur : géométrie → balance → exposition → film → effets spatiaux → tonalité/courbes → couleur → détail → effets → vision → grain/filigrane → espace/redimensionnement ; cache, LUT. |
| **xu_image**                 | Opérateurs écrits à la main : exposition, flous, netteté, débruitage, dévoilement, Sobel, seuils, pseudo-couleur, relief, croquis, HSL, balance, histogramme, espaces.                |
| **xu_film**                  | Bibliothèque films/papiers et rendu : courbes, matrices, teintes, pré-flash, filtres Y/M, mesure auto.                                                                                |
| **xu_face**                  | Détection de visage manuscrite : peau sur vignette, morphologie, composantes, score.                                                                                                  |
| **xu_io / xu_exif**          | E/S : Qt + LibRaw + aperçu intégré + TIFF 8/16 bits écrit à la main ; EXIF.                                                                                                           |
| **xu_settings / xu_presets** | QSettings ; préréglages intégrés/utilisateur JSON.                                                                                                                                    |
| **xu_theme / xu_glass**      | 8 thèmes et feuille de style ; flou DWM, coins arrondis, barre sombre.                                                                                                                |
| **xu_widgets**               | Visionneuse, histogramme, courbes, groupe en verre, lignes de réglage, pellicule.                                                                                                     |
| **xu_dialogs / xu_batch**    | Dialogues À propos, réglages, export, filigrane, redimensionnement ; lot et progression.                                                                                              |

### 4.1 Chaînes d’appel

- Import : openPath → xuLoadImage → setSource → aperçu → rendu planifié.
- Édition : callback → XuParams → markChanged → annulation + anti-rebond 110 ms → rendu en arrière-plan → affichage.
- Export : quickExport → dialogue → rendu pleine taille → LUT optionnelle → xuSaveImage.
- Lot : dialogue → XuBatchRunner::run → chargement → rendu → chemin → sauvegarde.
- Préréglages : recherche → applyParams → reconstruction → rendu ; annuler/rétablir = instantanés complets.

## 5. Compilation

Vérifié sous Windows 10/11 x64 avec Qt 6.8.1 statique, MinGW GCC 13.1 et LibRaw 0.21.2 fourni.

**Étape 1 : bibliothèque LibRaw statique**

```powershell
qmake libraw.pro "CONFIG-=debug_and_release" "CONFIG+=release" "CONFIG+=staticlib"
mingw32-make -j8
# produces release-x86_64\liblibraw.a
```

**Étape 2 : application**

```powershell
$env:PATH="C:\Qt\6.8.1\static-mingw\bin;C:\Qt\Tools\mingw1310_64\bin;"+$env:PATH
qmake XuVisionStudio.pro
mingw32-make -j8
# produces XuVisionStudio.exe (~24.6 MB)
```

La branche CONFIG += static du .pro ajoute -static, QTPLUGIN et QT_STATIC_APP : aucune DLL à copier.

### 5.1 Matrice de compilation 3 plateformes

Une seule source adaptée par qmake ; chaque artefact est un fichier unique sans Qt, Ministro ni bibliothèque
d’exécution.

|                            |                                                                                                            |
|----------------------------|------------------------------------------------------------------------------------------------------------|
| **Windows 10/11 x64**      | Qt 6.8.1 static MinGW + GCC 13.1 → dist/windows/XuVisionStudio_x64.exe                                     |
| **Windows 10/11 x86**      | Qt 5.14.2 static i686 + GCC 7.3 → dist/windows/XuVisionStudio_x86.exe                                      |
| **Linux x86_64**           | Qt 5.14.2 static cross build (NDK Clang 9 + musl) → dist/linux/XuVisionStudio (static ELF, linuxfb or VNC) |
| **Android 9+ arm64-v8a**   | Qt 5.14.2 Android + NDK r21e + JDK 11 → XuVisionStudio_arm64-v8a.apk (signed v1+v2)                        |
| **Android 9+ armeabi-v7a** | Same, 32-bit ABI → XuVisionStudio_armeabi-v7a.apk (signed v1+v2)                                           |

```powershell
# ---------- 0) Dependencies (skip if installed; fetch.py ships in tools/) ----------
python tools\fetch.py https://master.qt.io/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz deps\qtbase.tar.xz
python tools\fetch.py https://dl.google.com/android/repository/android-ndk-r21e-windows-x86_64.zip deps\android-ndk-r21e.zip
python tools\fetch.py https://mirrors.huaweicloud.com/gradle/gradle-5.5.1-bin.zip C:\dev\gradle-5.5.1-bin.zip
# JDK 11: use Android Studio's bundled jbr (C:\Program Files\Android\Android Studio\jbr)
# Linux device mkspec and launcher shipped inside the project
Copy-Item XuVisionStudio\platform\linux-musl-zig-g++ C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\mkspecs\devices\ -Recurse -Force
C:\Qt\Tools\mingw1310_64\bin\gcc.exe -O2 XuVisionStudio\tools\linux_launcher.c -o XuVisionStudio\tools\linux_launcher.exe
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcc_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcxx_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxlink_launcher.exe -Force

# ---------- Windows x64 (Qt 6.8.1 static) ----------
$env:Path="C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.1\static-mingw\bin;"+$env:Path
mkdir build-win64; cd build-win64
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Windows x86 (Qt 5.14.2 static i686) ----------
$env:Path="C:\Qt\Qt5.14.2\Tools\mingw730_32\bin;C:\Qt\5.14.2-static-mingw73_32\bin;"+$env:Path
mkdir build-win32; cd build-win32
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Linux x86_64 (Qt 5.14.2 static musl, NDK Clang cross build) ----------
mkdir C:\qtbuild\qtlinux; cd C:\qtbuild\qtlinux
C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\configure.bat -prefix C:/Qt/5.14.2-static-musl -static -release -opensource -confirm-license -device linux-musl-zig-g++ -device-option CROSS_COMPILE=x86_64-linux-musl- -nomake examples -nomake tests -no-opengl -no-icu -no-dbus -no-xcb -no-eglfs -no-cups -no-gtk -no-pkg-config -no-strip
mingw32-make -j8; mingw32-make install
mkdir build-linux; cd build-linux
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec devices/linux-musl-zig-g++ CONFIG+=release
mingw32-make -j8

# ---------- Android (Qt 5.14.2 Android + NDK r21e) ----------
$env:ANDROID_NDK_ROOT="C:\Android\android-ndk-r21e"
$env:ANDROID_SDK_ROOT="C:\Users\Happy\AppData\Local\Android\Sdk"
$env:JAVA_HOME="C:\Program Files\Android\Android Studio\jbr"
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec android-clang "ANDROID_ABIS=arm64-v8a" CONFIG+=release
mingw32-make -j8
androiddeployqt --input android-XuVisionStudio-deployment-settings.json --output android-build --apk dist\XuVisionStudio_arm64-v8a.apk --android-platform android-28 --release
java -jar apksigner.jar sign --ks XuVisionStudio.keystore --ks-pass pass:xumou2026 --ks-key-alias xumou --key-pass pass:xumou2026 --v1-signing-enabled true --v2-signing-enabled true --out dist\XuVisionStudio_arm64-v8a.apk dist\XuVisionStudio_arm64-v8a_unsigned.apk
```

```bash
# ---------- Linux: static ELF / zero dependency ----------
chmod +x dist/linux/XuVisionStudio
file dist/linux/XuVisionStudio
ldd dist/linux/XuVisionStudio          # must print: not a dynamic executable
./dist/linux/XuVisionStudio --self-test DSC09175.JPG out.jpg
sudo ./dist/linux/XuVisionStudio -platform linuxfb   # run from a text console (Ctrl+Alt+F3)
./dist/linux/XuVisionStudio -platform vnc:size=1500x920:port=5900   # GUI over VNC, no X11 needed

# ---------- Android: signature, ABI, no Ministro ----------
aapt dump badging dist\android\XuVisionStudio_arm64-v8a.apk | findstr sdkVersion
java -jar apksigner.jar verify --verbose dist\android\XuVisionStudio_arm64-v8a.apk
adb install -r dist\android\XuVisionStudio_arm64-v8a.apk
```

## 6. Fichier unique et zéro dépendance

L’EXE lie statiquement Qt6Core/Gui/Widgets/Concurrent, LibRaw, les runtimes MinGW, les plugins JPEG/GIF/ICO et la
plateforme Windows.

Vérification 1 : objdump -p XuVisionStudio.exe | findstr "DLL Name" ne doit lister que des DLL système (KERNEL32,
USER32, GDI32, SHELL32, ADVAPI32, ole32, dwmapi…), sans Qt6*.dll, libgcc, libstdc++ ni libwinpthread.

Vérification 2 : copier l’EXE seul sur une VM Windows 10/11 x64 sans Qt ni compilateur, l’ouvrir, éditer et exporter.

Vérification 3 : XuVisionStudio.exe --self-test photo.jpg sortie.jpg doit afficher SELF_TEST_OK ; --lut-test sortie.cube
vérifie la LUT.

```powershell
objdump -p .\XuVisionStudio.exe | findstr "DLL Name"
.\XuVisionStudio.exe --self-test .\photo.jpg .\out.jpg
.\XuVisionStudio.exe --self-test .\photo.jpg .\out16.tif --16bit
.\XuVisionStudio.exe --lut-test .\look.cube
```

## 7. Utilisation

1. Cliquez sur « Ouvrir » ou déposez des fichiers. Plusieurs fichiers sont acceptés ; la pellicule affiche les
   vignettes.
2. Onglets gauches : Rapide, Film, Tonalité, Couleur, Détail, Effets, Vision, Préréglages.
3. L’histogramme est en temps réel ; l’éditeur de courbes gère RVB/R/V/B (glisser, cliquer pour ajouter, clic droit pour
   supprimer).
4. Antislash pour la comparaison avant/après ; W pour la pipette de balance des blancs.
5. Ctrl+E pour exporter (TIFF 16 bits, taille, filigrane, LUT .cube 33³).
6. Ctrl+B pour le traitement par lot avec les réglages courants ou un préréglage.

### 7.1 Raccourcis

|                            |                                 |
|----------------------------|---------------------------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | Ouvrir / Enregistrer / Exporter |
| `Ctrl+B`                   | Traitement par lot              |
| `Ctrl+Z / Ctrl+Y`          | Annuler / Rétablir              |
| `Ctrl+0 / Ctrl+1`          | Ajuster / 100 %                 |
| `Ctrl++ / Ctrl+-`          | Zoom avant / arrière            |
| `\`                        | Comparaison avant/après         |
| `W / F`                    | Pipette balance / visage        |
| `← / →`                    | Image précédente / suivante     |
| `F11 / Ctrl+,`             | Plein écran / Préférences       |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | Copier / coller les réglages    |

## 8. Configuration

- Les réglages sont stockés par QSettings dans HKEY_CURRENT_USER\Software\XuMou Studio\XuVisionStudio.
- Préréglages utilisateur : %APPDATA%\XuMou Studio\XuVisionStudio\presets (JSON).
- Journaux : %USERPROFILE%\XuVisionStudio\logs\xu_vision.log ; les exceptions non capturées y sont consignées.
- Géométrie, thème, opacité, aperçu, threads, annulations, export et fichiers récents sont restaurés au lancement.

## 9. Dépannage

- RAW impossible : LibRaw d’abord, puis aperçu JPEG intégré ; sinon convertir le fichier en DNG/TIFF.
- Pas de flou : activez Windows → Personnalisation → Couleurs → Effets de transparence. Le Bureau à distance et
  certaines VM ne prennent pas en charge le flou DWM ; la transparence reste réelle.
- TIFF non reconnu : TIFF RVB non compressé standard 8/16 bits ; utilisez PNG si besoin.
- Export lent : le rendu pleine taille est un algorithme CPU par pixel ; ~10 s pour 24 MP est normal.
- Texte flou : gardez la mise à l’échelle Windows entre 100 % et 150 %.
- Plantage : consultez le journal (arguments, erreurs, étapes).

## 10. Licence

- Projet sous GPL-3.0-or-later ; Qt étant lié statiquement, l’ensemble est distribué de façon compatible GPL, sources
  fournies.
- Qt 6.8.1 : LGPL-3.0 / GPL-3.0 ; distribution GPL en raison du lien statique.
- LibRaw 0.21.2 : LGPL-2.1 / CDDL-1.0, lié statiquement.
- Les noms de films/papiers décrivent des styles ; les marques appartiennent à leurs propriétaires.
- Signature : Xu Mou, uniquement dans « À propos » et les commentaires, comme demandé.

## 11. Deux versions

- Version 1 XuVisionStudio : identifiants anglais ; EXE XuVisionStudio.exe.
- Version 2 XuVisionStudio-ZH : identifiants, mots-clés et types chinois via xu_cn_keywords.h ; fonctionnalités
  identiques ; EXE XuVisionStudioZH.exe.
- Les deux se compilent séparément en EXE uniques et coexistent ; réglages et préréglages indépendants.

> Ce document concerne l’édition XuVisionStudio-ZH. Les commandes sont identiques ; seuls le nom de l’EXE et les
> identifiants changent.

## 12. Arborescence

- src/ : sources C++.
- ui/mainwindow.ui : squelette Qt Designer.
- res/ : app.ico et ressources.
- third_party/libraw/ : LibRaw 0.21.2 et bibliothèque statique.
- docs/assets/ : captures et schémas.
- tools/ : générateurs (version chinoise, documentation).
- README*.md / README*.docx / README*.ppt : documentation en 7 langues.

---

Merci d’utiliser XuVision Studio. Puissiez-vous transformer ce que vous voyez en la photographie que vous souhaitez.
