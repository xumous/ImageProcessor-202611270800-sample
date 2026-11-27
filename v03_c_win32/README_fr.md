# XuVision Studio — Édition C pur / Win32 / GDI+

> 零依赖静态单文件专业图像处理器 · 使用、构建与发布手册  
> Edition: C11 / Win32 API / GDI+ / MSVC /MT 静态单文件  
> Author: 徐某

## 1. Présentation

XuVision Studio est un processeur d'images paramétrique et non destructif destiné aux photographes. Il couvre tout le
flux : import → décodage RAW → simulation argentique → réglages de base et locaux → effets → outils CV → filigrane →
export/traitement par lot. L'image d'origine n'est jamais modifiée ; annulation, préréglages, lot et JSON n'agissent que
sur un jeu de paramètres. Cette version est une implémentation indépendante en C11 / Win32 API / GDI+ / MSVC /MT
静态单文件 ; tous les algorithmes pixel sont écrits à la main et l'interface, les fonctions et l'enchaînement sont
identiques à la référence.

## 2. Fenêtre principale

![main](docs/assets/main.png)

*Fenêtre principale : dix onglets de paramètres à gauche, visionneuse et pellicule au centre, histogramme et courbes à
droite*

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
# 以下构建命令在 cmd / Developer Command Prompt 中执行（README 的 PowerShell 代码块仅作展示）
cd versions\v03_c_win32
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
cl /nologo /std:c11 /utf-8 /MT /O2 /DUNICODE /D_UNICODE /W3 src\xu_common.c src\xu_image.c src\xu_params.c src\xu_film.c src\xu_ops.c src\xu_ops_color.c src\xu_engine.c src\xu_ui.c src\xu_ui_paint.c src\xu_ui_dialogs.c src\main.c /Fe:build\XuVisionStudio_C.exe /link /SUBSYSTEM:WINDOWS gdiplus.lib comdlg32.lib shell32.lib dwmapi.lib ole32.lib user32.lib gdi32.lib comctl32.lib shlwapi.lib msimg32.lib advapi32.lib uxtheme.lib
copy /Y build\XuVisionStudio_C.exe ..\..\dist\XuVisionStudio_C.exe
# 也可以直接运行 build.bat（内部就是上面这条 cl 命令），输出：build\XuVisionStudio_C.exe（约 443 KB）
```

## 6. Vérification mono-fichier et zéro dépendance

```powershell
Get-Item .\build\XuVisionStudio_C.exe | Select-Object Name,Length
$p = Start-Process .\build\XuVisionStudio_C.exe -ArgumentList '--self-test','.\sample.jpg','.\out.jpg' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_C.exe -ArgumentList '--self-test','.\sample.jpg','.\out16.tif','--16bit' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_C.exe -ArgumentList '--lut-test','.\look.cube' -Wait -PassThru; $p.ExitCode
Get-Item .\out.jpg, .\out16.tif, .\look.cube | Select-Object Name,Length
# 实测：SELF_TEST_OK / LUT_TEST_OK；out16.tif 可被 GDI+ 识别为 Format48bppRgb；look.cube 为 33³（35941 行）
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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.ini（主题、玻璃透明度、预览长边、线程数、撤销层数、导出参数、窗口几何、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某；同名覆盖内置）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/保存/导出/RAW 兜底/自检都会追加）
- 胶片与相纸资料编译进 EXE，值与 shared/data/films.json 完全一致；内置 8 个预设与 shared/data/presets.json 一致。
- 界面参数全部写入同一份 XuParams 快照，撤销/重做/预设/批量/导出都只操作参数表，原图永不被修改。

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
v03_c_win32/
├─ build.bat                  静态 /MT 单 EXE 构建脚本（实测通过）
├─ src/xu_common.h/.c         数学、像素打包、UTF-8、迷你 JSON、INI、日志、路径
├─ src/xu_gdiplus.h           GDI+ 扁平 C 接口声明（纯 C 可调用 gdiplus.dll）
├─ src/xu_image.h/.c          图像容器、JPG/PNG/BMP/GIF/TIF 编解码、RAW 内嵌 JPEG 兜底、几何、16 位 TIFF
├─ src/xu_params.h/.c         全部参数、单调三次曲线、参数 JSON 读写
├─ src/xu_film.h/.c           15 款胶片 + 7 款相纸资料与胶片渲染
├─ src/xu_ops.h/.c            基础/模糊/卷积/风格/氛围像素算子
├─ src/xu_ops_color.c         颜色分区、统计、色彩空间、人脸定位、水印
├─ src/xu_engine.h/.c         流水线、预设、设置、33³ LUT、文件名模板、保存
├─ src/xu_ui_internal.h       界面共享状态与声明
├─ src/xu_ui.c                主窗口、10 页签、工具栏、命令、撤销、文件操作、渲染调度
├─ src/xu_ui_paint.c          自绘预览、胶片条、直方图、RGB 曲线
├─ src/xu_ui_dialogs.c        导出/批处理/设置/预设命名/颜色/关于
├─ src/main.c                 GUI / --self-test / --lut-test 入口
├─ docs/assets/main.png       实际启动截图（1378×932）
├─ docs/assets/arch.png       架构图
├─ docs_config.json           文档生成配置（含真实 cl 命令）
├─ sample.jpg                 自检/演示用测试图（800×600）
└─ README*.md/.docx/.pptx     七语文档（由 shared/scripts/make_docs.py 生成）
```

## 12. Note sur cette version

本版是纯 C11 + Win32 API + GDI+ 的独立实现：界面全部用 CreateWindowEx 手工搭建，10
个页签与参数控件齐全；预览、胶片条、直方图、曲线编辑器全部自绘。像素算法（曝光、白平衡、胶片特性曲线、模糊、锐化、降噪、特效、HSL、分离色调、色彩空间、人脸、水印）逐条手写，不依赖
OpenCV/ImageMagick。GDI+ 在 C 里通过自声明的扁平 API 调用，只负责编解码与文字水印；16 位 TIFF 完全手写。构建使用 MSVC /MT
静态运行库，单 EXE 零依赖。--self-test、--16bit、--lut-test 均已实际运行并通过，导出对话框也完成了自动化端到端验证（生成 JPEG
文件）。

---

**Executable**: XuVisionStudio_C.exe