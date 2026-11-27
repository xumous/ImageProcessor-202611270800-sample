# XuVision Studio — Édition JSP MVC

> WAR standard + Tomcat embarqué + runtime jlink — manuel d'utilisation et de build  
> Edition: JSP 2.3 / Servlet 3.1 / JSTL 1.2 / Tomcat 9.0.98 / JDK 17 (jlink) / 手写逐像素算法  
> Author: 徐某

## 1. Présentation

XuVision Studio est un processeur d'images paramétrique et non destructif destiné aux photographes. Il couvre tout le
flux : import → décodage RAW → simulation argentique → réglages de base et locaux → effets → outils CV → filigrane →
export/traitement par lot. L'image d'origine n'est jamais modifiée ; annulation, préréglages, lot et JSON n'agissent que
sur un jeu de paramètres. Cette version est une implémentation indépendante en JSP 2.3 / Servlet 3.1 / JSTL 1.2 / Tomcat
9.0.98 / JDK 17 (jlink) / 手写逐像素算法 ; tous les algorithmes pixel sont écrits à la main et l'interface, les
fonctions et l'enchaînement sont identiques à la référence.

## 2. Fenêtre principale

![main](docs/assets/main.png)

*Fenêtre principale : dix onglets de paramètres (Film), visionneuse et pellicule, histogramme et courbes (capture réelle
Edge)*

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
# 1) 下载 Apache Tomcat 9.0.98（Windows x64，归档地址实测可用）
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$url='https://archive.apache.org/dist/tomcat/tomcat-9/v9.0.98/bin/apache-tomcat-9.0.98-windows-x64.zip'
Invoke-WebRequest -Uri $url -OutFile tools\tomcat9.zip -UseBasicParsing
Expand-Archive tools\tomcat9.zip -DestinationPath tools\tomcat9_tmp -Force
Move-Item (Get-ChildItem tools\tomcat9_tmp | Select-Object -First 1).FullName tools\tomcat9
# 2) JDK 17（本机固定路径）
$env:JAVA_HOME='C:\jdk17-tmp\jdk-17.0.21+9'
$env:PATH="$env:JAVA_HOME\bin;$env:PATH"
java -version; javac -version; jlink --version
# 3) 一条命令完成：编译 → WAR → jlink → 发布目录 → csc → HTTP 自检 → ZIP
powershell -ExecutionPolicy Bypass -File versions\v10_jsp_mvc\build.ps1
# 编译参数（脚本内部实际执行）：
javac -encoding UTF-8 -source 17 -target 17 -cp tools\tomcat9\lib\servlet-api.jar -d build\classes src\model\xuvision\*.java src\controller\xuvision\web\*.java
jar --create --file build\XuVisionStudio.war -C webapp .
jlink --add-modules java.base,java.desktop,java.instrument,java.logging,java.management,java.naming,java.prefs,java.rmi,java.security.jgss,java.security.sasl,java.sql,java.sql.rowset,java.transaction.xa,java.xml,jdk.crypto.ec,jdk.unsupported,jdk.zipfs --strip-debug --no-header-files --no-man-pages --compress=2 --output dist\XuVisionStudio_JSP_release\runtime
csc /nologo /codepage:65001 /target:exe /platform:anycpu /optimize+ /win32icon:app.ico /out:dist\XuVisionStudio_JSP.exe versions\v10_jsp_mvc\launcher\XuJspLauncher.cs
# 产物：dist\XuVisionStudio_JSP.exe（322560 字节）+ dist\XuVisionStudio_JSP_release\ + dist\XuVisionStudio_JSP.zip（约 45.2 MB / 43.1 MiB）
```

## 6. Vérification mono-fichier et zéro dépendance

```powershell
# 1) 启动发布版（只启服务不开浏览器），等待健康检查 200
Start-Process dist\XuVisionStudio_JSP.exe -ArgumentList '--no-browser','--port','18080'
Invoke-WebRequest http://127.0.0.1:18080/XuVisionStudio/api/health -UseBasicParsing
# 2) 真实 HTTP 往返（build.ps1 已自动执行并写入 build.log）
#    GET  /                       -> 200，含“光影工坊”
#    POST /api/upload (multipart) -> id=fe62f0bd5cc0445d
#    POST /api/preview            -> JPEG 32461 字节
#    POST /api/export jpg/png     -> 54861 / 683112 字节
#    POST /api/export tif bit16   -> 5760152 字节
#    POST /api/export cube        -> 970388 字节，LUT_3D_SIZE 33
#    POST /api/preset 往返        -> 保存/列表/取回/删除全部成功
# 3) 启动器无界面自检
dist\XuVisionStudio_JSP.exe --self-test versions\v10_jsp_mvc\webapp\data\demo.png selftest.jpg
dist\XuVisionStudio_JSP.exe --self-test versions\v10_jsp_mvc\webapp\data\demo.png selftest16.tif --16bit
dist\XuVisionStudio_JSP.exe --lut-test selftest.cube
dist\XuVisionStudio_JSP.exe --server-test
# 4) 汇总检查
python shared\scripts\verify_all.py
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

- 会话数据：<catalina.base>/XuVisionStudioJsp/sessions/<sessionId>/ 下的 uploads、exports、presets；30 分钟无操作随会话回收。
- 默认端口 18080；启动器会检测占用并自动顺延，也可用 --port 指定。
- 主题、预览长边、撤销层数保存在服务端会话与浏览器 localStorage 两份。
- 设置项：8 套主题、预览长边 320–3200、撤销层数 10–500、玻璃透明度、导出默认参数。
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log；Tomcat 自身日志在 <catalina.base>/logs。
- 内置 8 个预设不可删除；用户预设以 JSON 存在会话目录，含 author=徐某。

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
versions/v10_jsp_mvc/
  build.ps1                  一键构建与验证脚本（实测入口）
  docs_config.json           七语文档配置
  docs/assets/main.png       真实浏览器截图
  docs/assets/arch.png       MVC 架构图
  src/model/xuvision/        模型层：XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuLog/XuSessionStore
  src/controller/xuvision/web/ 控制器：XuApiServlet、XuSelfTest
  webapp/                    标准 WAR 根
    index.jsp                JSP 视图（JSTL/EL 渲染 10 页签骨架）
    css/styles.css           8 套主题与三栏布局
    js/app.js                前端交互（逐行中文注释）
    WEB-INF/web.xml          Servlet 映射与会话配置
    WEB-INF/lib/jstl-1.2.jar JSTL 标签库
    WEB-INF/classes/         编译产物
    data/demo.png            演示图
  launcher/XuJspLauncher.cs  C# 原生启动器
  launcher/screenshot.py     Playwright 截图脚本（本机 Edge）
  launcher/make_arch_v10.py  MVC 架构图生成脚本
dist/XuVisionStudio_JSP.exe 单文件启动器（带 app.ico）
dist/XuVisionStudio_JSP_release/ runtime + tomcat9 + lib/classes + war
dist/XuVisionStudio_JSP.zip  完整可部署包
```

## 12. Note sur cette version

本版严格 MVC：Model 复用 Java 引擎（XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuLog，逐行中文注释）并新增
XuSessionStore；View 是 index.jsp + JSTL/EL + app.js + styles.css；Controller 是 XuApiServlet 与 XuSelfTest。功能与桌面版一致：15
胶片 + 7 相纸、全部参数、曲线、特效 0..13、视觉工具、水印、几何、导出 JPG/PNG/BMP/TIFF(8/16 位)/33³ .cube、预设、撤销、8
主题、快捷键、拖放、对比、缩放平移、吸管、直方图与 RGB/R/G/B 曲线。诚实限制：标准 EXIF 字段未解析（ImageIO 不提供）；RAW 依赖内嵌
JPEG 兜底；截图由 Playwright 驱动本机 Edge 生成；Tomcat 版本为 9.0.98。

---

**Executable**: XuVisionStudio_JSP.exe