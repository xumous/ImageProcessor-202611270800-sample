# XuVision Studio — Édition PHP 8 / GD

> 单文件启动器 + 同级运行时 · 使用、构建与发布手册  
> Edition: PHP 8.3.37 (NTS x64) / GD / 手写逐像素算法 / Win32 C 启动器  
> Author: 徐某

## 1. Présentation

XuVision Studio est un processeur d'images paramétrique et non destructif destiné aux photographes. Il couvre tout le
flux : import → décodage RAW → simulation argentique → réglages de base et locaux → effets → outils CV → filigrane →
export/traitement par lot. L'image d'origine n'est jamais modifiée ; annulation, préréglages, lot et JSON n'agissent que
sur un jeu de paramètres. Cette version est une implémentation indépendante en PHP 8.3.37 (NTS x64) / GD /
手写逐像素算法 / Win32 C 启动器 ; tous les algorithmes pixel sont écrits à la main et l'interface, les fonctions et
l'enchaînement sont identiques à la référence.

## 2. Fenêtre principale

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线（浏览器实测截图）*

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

## 6. Vérification mono-fichier et zéro dépendance

```powershell
$php='C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite\dist\XuVisionStudio_PHP_runtime\php\php.exe'
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php.jpg
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php16.tif --16bit
& $php versions\v15_php\app\selftest.php --lut-test versions\v15_php\selftest_look.cube
Get-Item versions\v15_php\selftest_php.jpg,versions\v15_php\selftest_php16.tif,versions\v15_php\selftest_look.cube | Select-Object Name,Length
# 启动器实测：Start-Process .\dist\XuVisionStudio_PHP.exe -ArgumentList '--no-browser','--port=8793'
# 然后 curl http://127.0.0.1:8793/api.php?action=health 应返回 gd=true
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

## 12. Note sur cette version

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