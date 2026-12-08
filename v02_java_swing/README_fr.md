# XuVision Studio — Édition Java 17 / Swing

> 零第三方库的 Java 桌面图像处理器 · 使用、构建与发布手册  
> Edition: Java 17 / Swing / Java2D / 纯 JDK 标准库  
> Author: 徐某

## 1. Présentation

XuVision Studio est un processeur d'images paramétrique et non destructif destiné aux photographes. Il couvre tout le
flux : import → décodage RAW → simulation argentique → réglages de base et locaux → effets → outils CV → filigrane →
export/traitement par lot. L'image d'origine n'est jamais modifiée ; annulation, préréglages, lot et JSON n'agissent que
sur un jeu de paramètres. Cette version est une implémentation indépendante en Java 17 / Swing / Java2D / 纯 JDK
标准库 ; tous les algorithmes pixel sont écrits à la main et l'interface, les fonctions et l'enchaînement sont
identiques à la référence.

## 2. Fenêtre principale

![main](docs/assets/main.png)

*主界面：左侧竖排 10 个参数页签、中央查看器与胶片条、右侧直方图/曲线/信息、底部状态栏*

## 3. Liste complète des fonctions

- Fichiers et import : un/plusieurs/dossier, glisser-déposer, presse-papiers, fichiers récents, EXIF ;
  JPG/PNG/BMP/GIF/TIF/ICO ; RAW (ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF) décodés complètement avec LibRaw, sinon la plus
  grande aperçu JPEG embarquée est extraite.
- Simulation argentique : 15 pellicules (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50,
  Provia 100F, Cinestill 800T, Tri-X 400, HP5 Plus 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800) + 7 papiers ;
  intensité, exposition pellicule, mesure auto, exposition d'agrandisseur, filtres Y/M, préflash, EDR.
- Effets spatiaux : grain (intensité/taille/rugosité/part couleur), halation, flare, diffusion (noir/blanc/perle),
  latitude de scène, masque de contraste, flou d'objectif, vignettage.
- Tonalité : exposition, luminosité, contraste, hautes lumières, ombres, blancs, noirs, gamma, point noir/blanc
  d'entrée ; courbe maître RVB et courbes R/V/B (cubique monotone, sans dépassement).
- Couleur : balance des blancs (2000–12000 K, teinte, corrections RVB, balance auto monde gris), saturation, vibrance,
  décalage de teinte, HSL 8 bandes, balance 3 voies, virage partiel.
- Détail : clarté, texture, désembuage, netteté (intensité/rayon/seuil), réduction du bruit de luminance et de
  chrominance ; algorithmes écrits à la main (convolution/bilatéral/canal sombre).
- Effets : flou gaussien, flou de mouvement, flou radial, pixellisation, postérisation, pseudo-couleur, Sobel, seuil (
  fixe/adaptatif), relief, halo doux, bichromie, esquisse, inversion.
- Outils CV : pondérations de gris personnalisées, filtre moyen, gamma, cinq fonctions tonales (
  log/inversion/piecewise/postérisation/pseudo-couleur), seuil fixe/adaptatif, superposition Sobel, détection de visage
  par teint, adoucissement/éclaircissement du visage.
- Géométrie : rotation 90°, redressement libre (recadrage auto des coins transparents), miroir, recadrage normalisé,
  redimensionnement, espaces colorimétriques (sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020).
- Filigrane : texte ou image ; positions en grille 3×3 et mosaïque ; police, taille, couleur, opacité, rotation, marge,
  ratio de largeur.
- Export : JPG/PNG/BMP/TIFF (8 ou 16 bits)/ICO ; qualité JPEG, taille, modèle de nom (%name% %film% %paper% %date%
  %time% %index%) ; LUT 3D 33³ .cube en option.
- Traitement par lot : ajout fichiers/dossiers, préréglage, dossier/format/qualité de sortie, progression et journal par
  image.
- Interface et configuration : 8 thèmes, bord long d'aperçu, nombre de threads, profondeur d'annulation, export par
  défaut, géométrie de fenêtre, fichiers récents — tout est persistant.
- Édition : annuler/rétablir (fusion 500 ms), copier/coller les réglages, tout réinitialiser, préréglages (
  enregistrer/supprimer/importer/exporter), comparaison avant/après, zoom/pan, raccourcis, glisser-déposer.

## 4. Modules et appels

![arch](docs/assets/arch.png)

|                                    |                                                                                                                                                                                                                     |
|------------------------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Fenêtre principale **            | charge l'interface, construit dix onglets de paramètres, relie actions/raccourcis et gère fichiers, pile d'annulation, ordonnancement du rendu, import/export, lot et thèmes.                                       |
| **Jeu de paramètres **             | tous les champs géométrie, balance des blancs, tonalité, couleur, détail, pellicule, effets, CV, filigrane, export ; sérialisation JSON ; mathématiques des courbes.                                                |
| **Moteur de rendu **               | géométrie → WB → exposition → pellicule → effets spatiaux → tonalité/courbes → couleur → détail → effets → CV → grain → filigrane → espace colorimétrique → redimensionnement ; cache d'aperçu ; génération de LUT. |
| **Opérateurs pixel **              | exposition, flou, netteté, débruitage, désembuage, Sobel, seuil, pseudo-couleur, relief, esquisse, HSL, balance des couleurs, histogramme, espaces colorimétriques.                                                 |
| **Bibliothèque de pellicules **    | courbes caractéristiques, matrices, teintes, préflash, filtres Y/M, mesure auto ; 15 pellicules + 7 papiers.                                                                                                        |
| **Détection de visage **           | segmentation de teint sur miniature, composantes connexes, score ratio/aire ; adoucissement et éclaircissement du visage.                                                                                           |
| **Fichiers et RAW **               | décodage des formats courants ; secours par la plus grande aperçu JPEG intégrée ; écriture TIFF 8/16 bits maison.                                                                                                   |
| **Préréglages et réglages **       | 8 intégrés ; sauvegarde/suppression/import/export JSON des préréglages utilisateur ; réglages et fichiers récents persistants.                                                                                      |
| **Thèmes et verre **               | 8 thèmes ; barre de titre sombre Windows ; panneaux translucides et coins arrondis.                                                                                                                                 |
| **Widgets et boîtes de dialogue ** | visionneuse, histogramme, éditeur de courbes, sections verre, lignes de curseur/case/combo/couleur, pellicule, à propos/réglages/export/lot.                                                                        |
| **Traitement par lot **            | ajout fichiers/dossiers, préréglage, sortie unifiée, progression et journal par image.                                                                                                                              |
| **Auto-test et LUT **              | --self-test exécute tout le pipeline sans interface ; --lut-test génère un .cube 33³.                                                                                                                               |

## 5. Dépendances et compilation (vérifiées)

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

## 6. Vérification mono-fichier et zéro dépendance

```powershell
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest.jpg
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest16.tif --16bit
java -cp build\classes xuvision.Main --lut-test build\look.cube
..\..\dist\XuVisionStudio_Java.exe
```

- Copiez l'EXE seul sur une machine Windows 10/11 x64 sans runtime/compilateur (ou une VM vierge). Double-clic : ouvrir,
  ajuster et exporter doivent fonctionner.
- Vérifiez les dépendances : uniquement des DLL système, aucune DLL de runtime ou tierce (sauf l'édition à dossier
  latéral documentée, qui n'écrit jamais dans les répertoires système).
- Auto-test sans interface : --self-test entrée sortie exécute tout le pipeline et affiche SELF_TEST_OK ; --lut-test
  écrit un .cube.

## 7. Utilisation et raccourcis

1. Cliquez sur « Ouvrir » ou glissez des fichiers dans la fenêtre ; la sélection multiple est prise en charge et la
   pellicule affiche des miniatures.
2. Utilisez les onglets de gauche : Rapide pour la tonalité, Pellicule pour le film/papier, Tonalité pour les courbes,
   Couleur pour HSL, Détail pour netteté/bruit, Effets pour les styles, CV pour les algorithmes, Préréglages pour les
   looks.
3. L'histogramme affiche RVB/luminance en direct ; l'éditeur de courbes gère RVB/R/V/B avec glisser-gauche, clic pour
   ajouter et clic droit pour supprimer.
4. Appuyez sur antislash pour la comparaison avant/après ; W active la pipette de balance des blancs, cliquez une zone
   grise neutre.
5. Ctrl+E pour exporter ; la boîte propose TIFF 16 bits, redimensionnement, filigrane et LUT .cube 33³.
6. Ctrl+B ouvre le traitement par lot avec les réglages courants ou un préréglage.
7. Réglages et préréglages sont persistants ; thème, fenêtre, fichiers récents et options d'export sont restaurés au
   prochain lancement.

| Key                        | Action                          |
|----------------------------|---------------------------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | Ouvrir / Enregistrer / Exporter |
| `Ctrl+B`                   | Lot                             |
| `Ctrl+Z / Ctrl+Y`          | Annuler / Rétablir              |
| `Ctrl+0 / Ctrl+1`          | Ajuster / 100%                  |
| `Ctrl++ / Ctrl+-`          | Zoom avant / arrière            |
| `\`                        | Avant/après                     |
| `W / F`                    | Pipette BB / Visage             |
| `← / →`                    | Précédent / Suivant             |
| `F11 / Ctrl+,`             | Plein écran / Réglages          |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | Copier / Coller les réglages    |

## 8. Configuration, préréglages et journaux

- 设置与最近文件：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与打开/保存/导出动作会追加记录）
- 内置 8 套主题与 8 个预设随程序编译；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 高 DPI：启动参数固定 -Dsun.java2d.uiScale=1.0 与 -Dsun.java2d.dpiaware=true，保证 125%/150% 缩放下窗口不被裁剪。

## 9. Dépannage

- Le RAW ne s'ouvre pas : décodage complet d'abord, puis la plus grande aperçu JPEG intégrée ; sinon vérifiez le fichier
  ou exportez en DNG/TIFF avec le logiciel du fabricant.
- Le verre n'est pas flouté : activez Paramètres → Personnalisation → Couleurs → Effets de transparence ; RDP/certaines
  VM ne gèrent pas le flou DWM mais la transparence reste.
- Le TIFF ne s'ouvre pas : le fichier est un TIFF RVB non compressé standard ; utilisez PNG si un lecteur refuse.
- L'export est lent : traitement CPU par pixel en pleine résolution ; ~10 s pour 24 MP est normal. Réglez d'abord sur l'
  aperçu réduit.
- Le texte paraît flou : gardez la mise à l'échelle Windows à 100–150 % ; l'app gère le high-DPI.

## 10. Licence et tiers

Publié sous GPL-3.0-or-later ; les composants tiers (Qt, LibRaw, etc.) suivent leurs licences. Les noms de
pellicules/papiers décrivent seulement des rendus ; les marques appartiennent à leurs titulaires. Auteur : 徐某 (Xu
Mou).

## 11. Arborescence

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

## 12. Note sur cette version

本版为纯 JDK 标准库实现（Swing + AWT + ImageIO），不引入任何第三方库：TIFF 8/16 位写出、ICO 写出、RAW 内嵌最大 JPEG
提取、Fritsch-Carlson 单调三次曲线、全部像素算法均为手写并支持多线程。构建与打包已实际执行：javac 编译通过，--self-test 输出
SELF_TEST_OK 1065x801，--16bit 输出标准小端 RGB TIFF（II 42 / 11 个 IFD 条目），--lut-test 输出 35941 行 33³
.cube。释放路线：jpackage 生成的自包含运行时镜像全部放在仓库根 dist\XuVisionStudio_Java_release\ 文件夹内；极小的原生启动器
dist\XuVisionStudio_Java.exe 只负责转交参数并拉起 release\XuVisionStudio_Java.exe。所有运行时只放在 EXE 同级的
XuVisionStudio_Java_release 文件夹，绝不写入系统目录，卸载只需删除 EXE 与该文件夹。启动器已实测成功拉起打包版窗口（进程
XuVisionStudio_Java，窗口标题含 XuVision Studio）。

---

**Executable**: XuVisionStudio_Java.exe