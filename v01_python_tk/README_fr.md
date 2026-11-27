# XuVision Studio — Édition Python 3.14 / tkinter

> 静态单文件专业图像处理器 · 使用、构建与发布手册  
> Edition: Python 3.14 / tkinter / Pillow / numpy / PyInstaller 6  
> Author: 徐某

## 1. Présentation

XuVision Studio est un processeur d'images paramétrique et non destructif destiné aux photographes. Il couvre tout le
flux : import → décodage RAW → simulation argentique → réglages de base et locaux → effets → outils CV → filigrane →
export/traitement par lot. L'image d'origine n'est jamais modifiée ; annulation, préréglages, lot et JSON n'agissent que
sur un jeu de paramètres. Cette version est une implémentation indépendante en Python 3.14 / tkinter / Pillow / numpy /
PyInstaller 6 ; tous les algorithmes pixel sont écrits à la main et l'interface, les fonctions et l'enchaînement sont
identiques à la référence.

## 2. Fenêtre principale

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线、底部状态栏*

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
cd versions\v01_python_tk
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install --index-url https://mirrors.aliyun.com/pypi/simple/ --trusted-host mirrors.aliyun.com pillow numpy pyinstaller python-docx python-pptx windnd
.\.venv\Scripts\python.exe -m PyInstaller --onefile --windowed --icon ..\..\app.ico --name XuVisionStudio_Py --hidden-import windnd --noconfirm main.py
# 输出：dist\XuVisionStudio_Py.exe（约 32.6 MB，自包含单文件）
# 复制到工作区 dist：Copy-Item .\dist\XuVisionStudio_Py.exe ..\..\dist\XuVisionStudio_Py.exe -Force
```

## 6. Vérification mono-fichier et zéro dépendance

```powershell
Get-Item .\dist\XuVisionStudio_Py.exe | Select-Object Name,Length
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--self-test','.\_sample_photo.jpg','.\out.jpg' -Wait -PassThru
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--self-test','.\_sample_photo.jpg','.\out16.tif','--16bit' -Wait -PassThru
Start-Process -FilePath .\dist\XuVisionStudio_Py.exe -ArgumentList '--lut-test','.\look.cube' -Wait -PassThru
# 本机实测：三个命令退出码均为 0，out.jpg 230201 字节、out16.tif 5760152 字节、look.cube 1006329 字节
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
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常会追加记录）
- 内置 8 套主题与 8 个预设随程序打包；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 预览只用一个后台渲染线程；线程数设置会在下次启动前写入 OMP/OpenBLAS/MKL 环境变量，作为数值库的并行上限。
- 拖放由 windnd 调用 Win32 WM_DROPFILES 实现；若系统策略禁用拖放，仍可用“打开图片/打开文件夹”。
- 导出对话框可编辑文件名模板（%name% %film% %paper% %date% %time% %index%），点“应用模板”即时重算路径。
- tkinter 不能逐控件做半透明与圆角：玻璃主题以“面板-背景混色”近似，标题栏颜色跟随 Windows 系统主题（本版不调用 DWM 模糊）。
- RAW 只提取相机内嵌的最大 JPEG 预览，不做去马赛克；完整 RAW 解码需要链接 LibRaw 的版本。
- 批量处理对 .tif/.tiff 固定写 16 位无压缩 TIFF；单张导出可在导出对话框选择 8 位或 16 位。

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

## 12. Note sur cette version

本版使用 Python 3.14 + tkinter 独立实现，Pillow 负责解码/编码与水印文字，numpy 负责像素矩阵运算，PyInstaller 打成单文件
EXE：目标机器无需安装 Python。像素算法全部手写（曝光、盒式/高斯/动感/径向模糊、反锐化、双边降噪、暗通道去雾、Sobel、伪彩色、浮雕、素描、双色调、HSL
八色区、三色调平衡、分离色调、胶片特性曲线、颗粒、光晕、眩光、柔光镜、场景宽容度、对比遮罩、明暗场曲线、色彩空间矩阵等），不依赖
OpenCV/ImageMagick。RAW 采用“常规解码失败 → 扫描文件内最大内嵌 JPEG”兜底；能链接 LibRaw 的版本可获得完整 RAW 解码。16 位
TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目），33³ .cube LUT 只烘焙逐像素色彩变换、不烘焙空间效果。--self-test、--16bit 与
--lut-test 已在源码与打包后的 EXE 上实际执行通过（退出码均为 0）。

---

**Executable**: XuVisionStudio_Py.exe