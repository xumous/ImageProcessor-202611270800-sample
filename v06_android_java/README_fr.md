# XuVision Studio — Édition Android (Java)

> 手机暗房 · 参数化非破坏图像处理器 · 使用、构建与签名手册  
> Edition: Android 9+ (API 28) / Java / 纯 SDK 手工构建（aapt2 + javac + d8 + zipalign + apksigner）  
> Author: 徐某

## 1. Présentation

XuVision Studio est un processeur d'images paramétrique et non destructif destiné aux photographes. Il couvre tout le
flux : import → décodage RAW → simulation argentique → réglages de base et locaux → effets → outils CV → filigrane →
export/traitement par lot. L'image d'origine n'est jamais modifiée ; annulation, préréglages, lot et JSON n'agissent que
sur un jeu de paramètres. Cette version est une implémentation indépendante en Android 9+ (API 28) / Java / 纯 SDK
手工构建（aapt2 + javac + d8 + zipalign + apksigner） ; tous les algorithmes pixel sont écrits à la main et l'interface,
les fonctions et l'enchaînement sont identiques à la référence.

## 2. Fenêtre principale

![main](docs/assets/main.png)

*主界面：顶部标题与动作、横向 10 个页签、中央查看器、RGB/亮度直方图与参数面板（本机无硬件虚拟化，截图复用桌面版实拍，Android
版布局同构）*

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
powershell -ExecutionPolicy Bypass -File .\build_apk.ps1
# 实际执行结果：aapt2 compile/link、javac、d8、zipalign、apksigner 全部通过
# 产物：dist\XuVisionStudio_Android_debug.apk 与 dist\XuVisionStudio_Android_release.apk（各约 120 KB）
# 可选 Gradle 工程也已提供（settings.gradle / build.gradle / app/build.gradle），联网环境可 gradle assembleDebug
```

## 6. Vérification mono-fichier et zéro dépendance

```powershell
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"; $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\aapt.exe dump badging ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\apksigner.bat verify --min-sdk-version 23 --verbose --print-certs ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\platform-tools\adb.exe install -r ..\..\dist\XuVisionStudio_Android_release.apk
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

- SharedPreferences：xu_vision_settings（主题、预览长边、线程数、撤销层数、导出格式/质量、最近文件）。
- 用户预设：/data/data/com.xumou.xuvisionstudio/files/presets/*.json（含 author=徐某，内置 8 个不可删除）。
- 日志：/data/data/com.xumou.xuvisionstudio/files/logs/xu_vision.log，同时镜像到 logcat 标签 XuVisionStudio。
- 导出目录：Pictures/XuVisionStudio（Android 10+ 走 MediaStore，Android 9 申请 WRITE_EXTERNAL_STORAGE）。
- 签名：keystore = versions/v06_android_java/XuVisionAndroid.keystore，alias = xuvision，storepass/keypass = XuVision2026!
  ，validity = 365250 天（约 1000 年），DN 含 CN=徐某。
- 调试签名：XuVisionAndroid.debug.keystore，alias androiddebugkey，storepass/keypass = android。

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
v06_android_java/
├─ app/src/main/AndroidManifest.xml      包名/权限/入口（xuvision.MainActivity）
├─ app/src/main/java/xuvision/MainActivity.java  10 页签、动作、导出、批处理、设置
├─ app/src/main/java/xuvision/XuUi.java          纯 Java 控件工厂（滑块/开关/下拉/颜色）
├─ app/src/main/java/xuvision/XuPreviewView.java 查看器：缩放/平移/对比/吸管/人脸框
├─ app/src/main/java/xuvision/XuHistogramView.java 自绘 RGB/亮度直方图
├─ app/src/main/java/xuvision/XuCurveView.java   自绘四通道曲线编辑器
├─ app/src/main/java/xuvision/XuParams.java      全参数表、曲线数学、JSON
├─ app/src/main/java/xuvision/XuImageOps.java    全部手写像素算子 + 直方图
├─ app/src/main/java/xuvision/XuFilm.java        15 胶片 + 7 相纸
├─ app/src/main/java/xuvision/XuEngine.java      渲染流水线、水印、人脸、TIFF/LUT
├─ app/src/main/java/xuvision/XuBitmap.java      int[] 位图容器、缩放/旋转/裁剪、BMP/TIFF/ICO 写出
├─ app/src/main/java/xuvision/XuRaw.java         RAW 内嵌最大 JPEG 兜底
├─ app/src/main/java/xuvision/XuPresets.java     内置/用户预设 JSON
├─ app/src/main/java/xuvision/XuSettingsData.java SharedPreferences 设置
├─ app/src/main/java/xuvision/XuTheme.java       8 套主题
├─ app/src/main/java/xuvision/XuLog.java         日志
├─ app/src/main/res/values/                     strings / styles（每行中文注释）
├─ build_apk.ps1                                手工构建与签名（已实测）
├─ XuVisionAndroid.keystore                     发行密钥（365250 天）
├─ XuVisionAndroid.debug.keystore               调试密钥
├─ docs/assets/main.png · arch.png              文档配图
└─ README*.md / .docx / .ppt(x)                 七语文档
```

## 12. Note sur cette version

本版用 Java 独立实现 Android 工作台：界面全部由代码搭建，没有 XML 布局；10
个页签、全部参数、直方图/曲线自绘、缩放平移与前后对比、白平衡吸管、水印、预设、批量队列（含文件夹枚举）、SharedPreferences
设置与日志均已接入，并内置“关于 → 运行自检”。核心算法（15 胶片 + 7
相纸、明暗/颜色/细节/特效/几何/视觉/颗粒/水印、四通道单调三次曲线、曝光/模糊/锐化/降噪/去雾/HSL/分离色调/暗角等）使用 int[]
像素缓冲 + IntStream 多线程。构建实测：powershell build_apk.ps1 全流程通过，aapt2 dump badging 显示
package=com.xumou.xuvisionstudio、versionCode=1、versionName=1.0.0、sdkVersion=28、targetSdkVersion=33；apksigner verify 输出
Verifies（加 --min-sdk-version 23 时 v1/v2/v3 三种方案均为 true），证书 DN=CN=徐某，密钥库 validity=365250 天。核心算法另用
JVM 自检程序跑通 15 款胶片、7 款相纸与全部算子（SELFTEST_OK 1000x752）；再用 Android Graphics 桩跑完整 engine：ENGINE_OK
600x451 ms=2342，PNG/BMP/TIFF/ICO/16 位 TIFF/33³ .cube 全部写出成功，FACE_OK rect=61,44,38,57。限制：本机 CPU
虚拟化扩展不可用（emulator -accel-check 返回 3），x86_64 模拟器停在 offline，无法完成真机/模拟器安装与界面截图；因此
docs/assets/main.png 复用桌面版实拍，APK 的安装启动需在有 Android 设备的环境执行 adb install 验证。RAW 采用“系统解码 →
内嵌最大 JPEG”兜底，不含 LibRaw 全解码；超大图按 16MP 采样以适配手机内存。Android
受系统限制，桌面版的拖放与文件剪贴板粘贴由系统文件选择器（SAF）替代；批量队列支持多选与文件夹枚举。Android
端以触摸手势为主（双指缩放、拖动平移、双击切换），桌面快捷键仅作文档参考；窗口几何由系统管理。

---

**Executable**: dist/XuVisionStudio_Android_release.apk