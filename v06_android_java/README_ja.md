# 光影工坊 XuVision Studio — Android（Java）版

> 手机暗房 · 参数化非破坏图像处理器 · 使用、构建与签名手册  
> Edition: Android 9+ (API 28) / Java / 纯 SDK 手工构建（aapt2 + javac + d8 + zipalign + apksigner）  
> Author: 徐某

## 1. 概要

光影工坊 XuVision Studio は写真家向けのパラメトリックで非破壊の画像処理ソフトです。「読み込み → RAW 現像 →
フィルムシミュレーション → 基本/部分調整 → エフェクト → CV ツール → ウォーターマーク →
書き出し/バッチ」の全工程を備えます。元画像は決して変更せず、取り消し・プリセット・バッチ・JSON はすべてパラメータ表だけを操作します。本版は
Android 9+ (API 28) / Java / 纯 SDK 手工构建（aapt2 + javac + d8 + zipalign + apksigner）
による独立実装で、画素アルゴリズムはすべて手書き、UI・機能・処理順は原作と一致します。

## 2. メイン画面

![main](docs/assets/main.png)

*主界面：顶部标题与动作、横向 10 个页签、中央查看器、RGB/亮度直方图与参数面板（本机无硬件虚拟化，截图复用桌面版实拍，Android
版布局同构）*

## 3. 全機能一覧

- ファイルと読み込み：単体/複数/フォルダ、ドラッグ＆ドロップ、クリップボード貼り付け、最近使ったファイル、EXIF
  表示。JPG/PNG/BMP/GIF/TIF/ICO。RAW（ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF）は LibRaw 対応版で完全現像、非対応版は内蔵最大
  JPEG プレビューを抽出。
- フィルムシミュレーション：15 種のフィルム（Portra 400/800、Ektar 100、Gold 200、UltraMax 400、Superia 400、Velvia 50、Provia
  100F、Cinestill 800T、Tri-X 400、HP5 Plus 400、Acros 100 II、Kodachrome 64、Vista 200、Lomo 800）と 7
  種の印画紙。強度、フィルム露出、自動測光、引き伸ばし露出、黄/マゼンタフィルター、プリフラッシュ、EDR。
- 空間効果：粒子（強さ/大きさ/粗さ/カラー比率）、ハレーション、グレア、拡散（黒/白/パール）、シーンラチチュード、コントラストマスク、レンズ柔化、周辺減光。
- 明暗：露出、明るさ、コントラスト、ハイライト、シャドウ、白/黒レベル、ガンマ、入力黒/白点。RGB マスターと R/G/B
  カーブ（単調三次補間、オーバーシュートなし）。
- 色：ホワイトバランス（2000–12000K、ティント、RGB 微調整、グレーワールド自動）、彩度、自然な彩度、色相、HSL 8 色域、3
  ウェイカラーバランス、スプリットトーン。
- ディテール：クラリティ、テクスチャ、デヘイズ、シャープ（強さ/半径/しきい値）、輝度ノイズ除去、色ノイズ除去。すべて手書きの畳み込み/バイラテラル近似/ダークチャンネル。
- エフェクト：ガウスぼかし、モーションブラー、放射ブラー、ピクセレート、ポスタリゼーション、疑似カラー、Sobel、二値化（固定/適応）、エンボス、ソフトグロー、デュオトーン、スケッチ、反転。
- CV ツール：独自グレー重み、平均フィルタ、ガンマ、5 種の階調関数（対数/反転/区分線形/ポスタリゼーション/疑似カラー）、固定/適応しきい値、Sobel
  オーバーレイ、肌色による顔検出、顔領域の柔化と明るさ補正。
- 幾何：90° 回転、任意角度補正（透明角を自動トリム）、反転、正規化トリミング、出力リサイズ、色空間（sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020）。
- ウォーターマーク：文字または画像。九宮格の位置とタイル。フォント、サイズ、色、透明度、回転、余白、画像幅比率。
- 書き出し：JPG/PNG/BMP/TIFF（8/16 ビット）/ICO。JPEG 品質、出力サイズ、ファイル名テンプレート（%name% %film% %paper% %date%
  %time% %index%）、任意で 33³ .cube 3D LUT。
- バッチ：ファイル/フォルダ追加、プリセット適用、出力先/形式/品質、1 枚ごとの進捗とログ。
- UI と設定：8 テーマ、プレビュー長辺、スレッド数、取り消し段数、既定の書き出し設定、ウィンドウ位置、最近のファイルを永続化。
- 編集：取り消し/やり直し（500ms で結合）、設定のコピー/貼り付け、全リセット、プリセットの保存/削除/入出力、前後比較分割、ズーム/パン、ショートカット、ドラッグ＆ドロップ。

## 4. モジュールと呼び出し関係

![arch](docs/assets/arch.png)

|                  |                                                                                                                |
|------------------|----------------------------------------------------------------------------------------------------------------|
| **メインウィンドウ**     | UI を読み込み、10 個のパラメータタブを構築し、操作とショートカットを接続。ファイル一覧、取り消しスタック、描画スケジュール、入出力、バッチ、テーマを管理。                               |
| **パラメータ表**       | 幾何、ホワイトバランス、明暗、色、ディテール、フィルム、エフェクト、CV、ウォーターマーク、書き出しの全フィールド。JSON シリアライズ。カーブ演算。                                   |
| **レンダーエンジン**     | 幾何 → WB → 露出 → フィルム → 空間効果 → 明暗/カーブ → 色 → ディテール → エフェクト → CV → 粒子 → ウォーターマーク → 色空間 → リサイズ。プレビューキャッシュ。LUT 焼き込み。 |
| **画素演算子**        | 露出、ぼかし、シャープ、ノイズ除去、デヘイズ、Sobel、しきい値、疑似カラー、エンボス、スケッチ、HSL、カラーバランス、ヒストグラム、色空間など。                                    |
| **フィルムライブラリ**    | 特性曲線、カラーマトリクス、染色、プリフラッシュ、Y/M フィルター、自動測光。15 種フィルム + 7 種印画紙。                                                     |
| **顔検出**          | サムネイルの肌色分割、連結成分、縦横比/面積スコア。顔領域の柔化と明るさ補正。                                                                        |
| **ファイルと RAW**    | 一般形式のデコード。RAW は内蔵最大 JPEG プレビューでフォールバック。8/16 ビット TIFF を手書き出力。                                                   |
| **プリセットと設定**     | 内蔵 8 個。ユーザープリセット JSON の保存/削除/入出力。設定と最近ファイルの永続化。                                                                |
| **テーマとガラス**      | 8 テーマ。Windows の暗いタイトルバー。半透明パネルと角丸。                                                                             |
| **ウィジェットとダイアログ** | ビューア、ヒストグラム、カーブエディタ、ガラス分组、スライダー行/チェック/コンボ/色、フィルムストリップ、アバウト/設定/書き出し/バッチ。                                        |
| **バッチ**          | ファイル/フォルダ追加、プリセット適用、統一出力、1 枚ごとの進捗とログ。                                                                          |
| **自己テストと LUT**   | --self-test でヘッドレス全工程、--lut-test で 33³ .cube を生成。                                                              |

## 5. 依存関係とビルド（実証済み）

```powershell
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
powershell -ExecutionPolicy Bypass -File .\build_apk.ps1
# 实际执行结果：aapt2 compile/link、javac、d8、zipalign、apksigner 全部通过
# 产物：dist\XuVisionStudio_Android_debug.apk 与 dist\XuVisionStudio_Android_release.apk（各约 120 KB）
# 可选 Gradle 工程也已提供（settings.gradle / build.gradle / app/build.gradle），联网环境可 gradle assembleDebug
```

## 6. 単一ファイルとゼロ依存の検証

```powershell
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"; $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\aapt.exe dump badging ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\apksigner.bat verify --min-sdk-version 23 --verbose --print-certs ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\platform-tools\adb.exe install -r ..\..\dist\XuVisionStudio_Android_release.apk
```

- EXE だけをランタイム/コンパイラ未導入の Windows 10/11 x64（または新規 VM）にコピーし、ダブルクリックで画像を開き、調整し、書き出せれば合格です。
- 依存関係を確認：システム DLL のみで、言語ランタイムや第三者 DLL が出ないこと（サイドフォルダ方式の版を除く。システム領域には書き込みません）。
- ヘッドレス自己テスト：--self-test 入力 出力 で全工程を実行し SELF_TEST_OK を出力。--lut-test で .cube を生成。

## 7. 使い方とショートカット

1. 「開く」を押すかファイルをウィンドウへドラッグ。複数選択可能で、フィルムストリップにサムネイルが並びます。
2. 左のタブで調整：クイックは階調、フィルムはフィルム/印画紙、明暗はカーブ、色は HSL、ディテールはシャープ/ノイズ、エフェクトは作風、CV
   はアルゴリズム、プリセットは作風の適用。
3. 右のヒストグラムは RGB と輝度をリアルタイム表示。カーブエディタは RGB/R/G/B 対応で、左ドラッグ、空白クリックで追加、右クリックで削除。
4. バックスラッシュで前後比較、W でホワイトバランス吸管。中性灰をクリックして補正します。
5. Ctrl+E で書き出し。16 ビット TIFF、サイズ、ウォーターマーク、33³ .cube LUT を設定できます。
6. Ctrl+B でバッチ処理。現在の調整または任意のプリセットを一括適用できます。
7. 設定とプリセットは自動保存され、次回起動時にテーマ、ウィンドウ、最近ファイル、書き出し設定が復元されます。

| Key                        | Action         |
|----------------------------|----------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | 開く / 保存 / 書き出し |
| `Ctrl+B`                   | バッチ            |
| `Ctrl+Z / Ctrl+Y`          | 取り消し / やり直し    |
| `Ctrl+0 / Ctrl+1`          | フィット / 100%    |
| `Ctrl++ / Ctrl+-`          | 拡大 / 縮小        |
| `\`                        | 前後比較           |
| `W / F`                    | WB 吸管 / 顔検出    |
| `← / →`                    | 前 / 次          |
| `F11 / Ctrl+,`             | 全画面 / 設定       |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | 設定コピー / 貼り付け   |

## 8. 設定・プリセット・ログ

- SharedPreferences：xu_vision_settings（主题、预览长边、线程数、撤销层数、导出格式/质量、最近文件）。
- 用户预设：/data/data/com.xumou.xuvisionstudio/files/presets/*.json（含 author=徐某，内置 8 个不可删除）。
- 日志：/data/data/com.xumou.xuvisionstudio/files/logs/xu_vision.log，同时镜像到 logcat 标签 XuVisionStudio。
- 导出目录：Pictures/XuVisionStudio（Android 10+ 走 MediaStore，Android 9 申请 WRITE_EXTERNAL_STORAGE）。
- 签名：keystore = versions/v06_android_java/XuVisionAndroid.keystore，alias = xuvision，storepass/keypass = XuVision2026!
  ，validity = 365250 天（约 1000 年），DN 含 CN=徐某。
- 调试签名：XuVisionAndroid.debug.keystore，alias androiddebugkey，storepass/keypass = android。

## 9. トラブルシューティング

- RAW が開かない：まず完全現像、次に内蔵最大 JPEG を試します。両方失敗ならファイル破損を確認するか、メーカーソフトで
  DNG/TIFF に書き出してください。
- ガラスがぼけない：Windows の設定 → 個人用設定 → 色 → 透明効果を有効に。リモートデスクトップ/一部 VM は DWM
  ぼかし非対応ですが透明は保たれます。
- TIFF が開かない：標準の非圧縮 RGB TIFF を出力します。読めないソフトでは PNG をご利用ください。
- 書き出しが遅い：全解像度の CPU 画素処理で、24MP で十数秒は正常です。縮小プレビューで調整してから書き出してください。
- 文字がぼやける：Windows の表示倍率を 100%–150% に。本アプリは高 DPI 対応です。

## 10. ライセンスと第三者

本プロジェクトは GPL-3.0-or-later で公開します。第三者コンポーネント（Qt、LibRaw
等）は各自のライセンスに従います。フィルム/印画紙名は外観説明のみで、商標は各権利者に帰属します。作者：徐某。

## 11. ディレクトリ構成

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

## 12. 本版の説明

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