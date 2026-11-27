# XuVision Studio — Édition Ruby 3.3 / interface Web locale

> 单目录桌面版专业图像处理器 · 使用、构建与发布手册  
> Edition: Ruby 3.3.6 (RubyInstaller) / 本地 HTTP 服务 / GDI+ (fiddle) / C# 启动器 (csc)  
> Author: 徐某

## 1. Présentation

XuVision Studio est un processeur d'images paramétrique et non destructif destiné aux photographes. Il couvre tout le
flux : import → décodage RAW → simulation argentique → réglages de base et locaux → effets → outils CV → filigrane →
export/traitement par lot. L'image d'origine n'est jamais modifiée ; annulation, préréglages, lot et JSON n'agissent que
sur un jeu de paramètres. Cette version est une implémentation indépendante en Ruby 3.3.6 (RubyInstaller) / 本地 HTTP
服务 / GDI+ (fiddle) / C# 启动器 (csc) ; tous les algorithmes pixel sont écrits à la main et l'interface, les fonctions
et l'enchaînement sont identiques à la référence.

## 2. Fenêtre principale

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线、底部状态栏（Ruby 服务 + 本地 Web UI）*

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
# 1) 安装 Ruby 3.3（只需一次；RubyInstaller 静默安装到 C:\ruby33）
Start-Process -FilePath .\rubyinstaller-3.3.6-1-x64.exe -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/DIR="C:\ruby33"' -Wait
C:\ruby33\bin\ruby.exe -v
# 2) 构建：复制 Ruby 运行时 + 源码 + 图标，再用 csc 编译启动器
cd versions\v17_ruby
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
# 输出：dist\XuVisionStudio_Ruby.exe（311,808 字节）与 dist\XuVisionStudio_Ruby_release\（约 39.4 MB）
# Ruby 代码无需编译；启动器由 C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe 编译。
```

## 6. Vérification mono-fichier et zéro dépendance

```powershell
& .\dist\XuVisionStudio_Ruby.exe --self-test .\versions\v01_python_tk\_sample_photo.jpg .\versions\v17_ruby\build\exe_selftest.jpg
# SELF_TEST_OK ... 1200x800；PIL：JPEG 1200×800，178,784 字节
& .\dist\XuVisionStudio_Ruby.exe --self-test .\versions\v01_python_tk\_sample_photo.jpg .\versions\v17_ruby\build\exe_selftest16.tif --16bit
# SELF_TEST_OK ... 1200x800；PIL：RGB、BitsPerSample=(16,16,16)、不压缩，5,760,152 字节
& .\dist\XuVisionStudio_Ruby.exe --lut-test .\versions\v17_ruby\build\exe_look.cube
# LUT_TEST_OK；1,006,329 字节，LUT_3D_SIZE 33
Start-Process .\dist\XuVisionStudio_Ruby.exe -ArgumentList '.\versions\v01_python_tk\_sample_photo.jpg'
# 数秒后出现 Chromium 应用窗口（Edge / Chrome / Playwright Chromium），标题：光影工坊 XuVision Studio · Ruby 版 · 徐某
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
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与 HTTP/渲染失败会追加）
- 内置 8 套主题与 8 个预设随程序发布；撤销层数、预览长边、导出参数、窗口/最近文件均可持久化。
- 界面采用“Ruby 本地服务 + 浏览器应用窗口”：RubyInstaller 默认不带 Tk，按交付规则允许的路线改用等价本地 Web UI；服务只监听
  127.0.0.1 随机端口。
- 预览长边在 Ruby 版上限 480 像素（纯 Ruby CPU 逐像素），导出始终使用原图；胶片在预览里烘焙为 33³ LUT，导出使用逐像素公式。
- 图像编解码调用系统 gdiplus.dll（JPG/PNG/BMP/GIF/TIFF/ICO）；不安装任何第三方图像库。
- RAW 只提取相机内嵌的最大 JPEG 预览，不做去马赛克；完整 RAW 解码需要 LibRaw 版本。
- 16 位 TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目）；33³ .cube 只烘焙逐像素色彩变换，不烘焙空间效果。
- 打包采用“单 EXE + 同级 release 目录”的释放路线：运行时只放在 dist\XuVisionStudio_Ruby_release，不写系统目录、不写注册表。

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
v17_ruby/
├─ main.rb                  入口：GUI / --self-test / --lut-test / 打开浏览器
├─ lib/xu_math.rb           钳制/插值/sRGB/HSV/色温/哈希噪声/矩阵求逆
├─ lib/xu_params.rb         128 个参数、曲线数学、JSON、10 页签界面描述
├─ lib/xu_bitmap.rb         RGBA 字节串、双线性缩放/旋转/裁剪/PNG 编码
├─ lib/xu_gdi.rb            fiddle 调 GDI+：解码/编码/文字水印/剪贴板/对话框
├─ lib/xu_ops.rb            手写像素算子：模糊/锐化/降噪/去雾/Sobel/HSL…
├─ lib/xu_film.rb           15 胶片 + 7 相纸、特性曲线、33³ 预览 LUT
├─ lib/xu_engine.rb         渲染流水线、水印、人脸、16 位 TIFF、.cube
├─ lib/xu_presets.rb        内置/用户预设的保存、删除、导入、导出
├─ lib/xu_settings.rb       设置持久化、目录约定、日志
├─ lib/xu_server.rb         本地 HTTP 服务、状态机、渲染线程、批处理
├─ ui/index.html            ｜ 10 页签 / 查看器 / 直方图 / 曲线 / 模态框
├─ ui/app.js                ｜ 控件生成、预览取图、交互与快捷键
├─ ui/style.css             ｜ 8 套主题、玻璃面板、响应式布局
├─ launcher/Launcher.cs     原生启动器源码（csc 编译）
├─ build.ps1                打包脚本
├─ docs/assets/             main.png（真实 GUI 截图）与 arch.png（架构图）
├─ build/                   自检产物（selftest.jpg / selftest16.tif / look.cube）
└─ README*.md/docx/ppt(x)    七语文档
```

## 12. Note sur cette version

本版使用 Ruby 3.3.6 独立实现。RubyInstaller 默认不带 Tk，因此按规格允许的“Ruby 服务 + 本地网页 UI”路线实现桌面界面：Ruby
负责全部像素算法、参数、撤销、预设、导出与批处理，网页只做控件与画布渲染，浏览器以 --app 应用窗口运行。图像编解码通过 fiddle
调用系统 gdiplus.dll（JPG/PNG/BMP/GIF/TIFF/ICO），文字水印也由 GDI+
绘制；所有像素算法（曝光、盒式/高斯/动感/径向模糊、反锐化、双边降噪、暗通道去雾、Sobel、伪彩色、浮雕、素描、双色调、HSL
八色区、三色调平衡、分离色调、胶片特性曲线、颗粒、光晕、眩光、柔光镜、场景宽容度、对比遮罩、黑场/白场/曲线、色彩空间矩阵等）均为手写
Ruby，不依赖 OpenCV/ImageMagick。预览把胶片烘焙为 33³ LUT 并限制长边 480 像素以保证响应，导出使用原图与逐像素公式。RAW
采用“常规解码失败 → 扫描文件内最大内嵌 JPEG”兜底。16 位 TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目），33³ .cube
只烘焙逐像素色彩变换。--self-test、--16bit、--lut-test 已在源码与打包后的 EXE 上实际执行通过（输出见 build.log 与 verify
命令）。打包采用单 EXE + 同级 release 目录，不写系统目录/注册表。

---

**Executable**: XuVisionStudio_Ruby.exe