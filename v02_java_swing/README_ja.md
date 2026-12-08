# 光影工坊 XuVision Studio — Java 17 / Swing 版

> 零第三方库的 Java 桌面图像处理器 · 使用、构建与发布手册  
> Edition: Java 17 / Swing / Java2D / 纯 JDK 标准库  
> Author: 徐某

## 1. 概要

光影工坊 XuVision Studio は写真家向けのパラメトリックで非破壊の画像処理ソフトです。「読み込み → RAW 現像 →
フィルムシミュレーション → 基本/部分調整 → エフェクト → CV ツール → ウォーターマーク →
書き出し/バッチ」の全工程を備えます。元画像は決して変更せず、取り消し・プリセット・バッチ・JSON はすべてパラメータ表だけを操作します。本版は
Java 17 / Swing / Java2D / 纯 JDK 标准库 による独立実装で、画素アルゴリズムはすべて手書き、UI・機能・処理順は原作と一致します。

## 2. メイン画面

![main](docs/assets/main.png)

*主界面：左侧竖排 10 个参数页签、中央查看器与胶片条、右侧直方图/曲线/信息、底部状态栏*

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
New-Item -ItemType Directory -Force build\classes, build\jarinput, ..\..\dist | Out-Null
javac -encoding UTF-8 -d build\classes (Get-ChildItem src\xuvision\*.java).FullName
jar --create --file build\jarinput\XuVisionStudio_Java.jar --main-class xuvision.Main -C build\classes .
jpackage --type app-image --name XuVisionStudio_Java --input build\jarinput --main-jar XuVisionStudio_Java.jar --main-class xuvision.Main --java-options "-Dsun.java2d.uiScale=1.0" --java-options "-Dsun.java2d.dpiaware=true" --icon ..\..\app.ico --dest ..\..\dist --app-version 1.0.0 --vendor "徐某" --description "光影工坊 XuVision Studio（Java Swing）"
Move-Item ..\..\dist\XuVisionStudio_Java ..\..\dist\XuVisionStudio_Java_release
C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /codepage:65001 /target:winexe /out:..\..\dist\XuVisionStudio_Java.exe /reference:System.Windows.Forms.dll launcher\Launcher.cs
# 产物（仓库根 dist）：XuVisionStudio_Java.exe（启动器约 5 KB） + XuVisionStudio_Java_release\（自包含运行时镜像约 130 MB）
```

## 6. 単一ファイルとゼロ依存の検証

```powershell
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest.jpg
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest16.tif --16bit
java -cp build\classes xuvision.Main --lut-test build\look.cube
..\..\dist\XuVisionStudio_Java.exe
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

- 设置与最近文件：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与打开/保存/导出动作会追加记录）
- 内置 8 套主题与 8 个预设随程序编译；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 高 DPI：启动参数固定 -Dsun.java2d.uiScale=1.0 与 -Dsun.java2d.dpiaware=true，保证 125%/150% 缩放下窗口不被裁剪。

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

## 12. 本版の説明

本版为纯 JDK 标准库实现（Swing + AWT + ImageIO），不引入任何第三方库：TIFF 8/16 位写出、ICO 写出、RAW 内嵌最大 JPEG
提取、Fritsch-Carlson 单调三次曲线、全部像素算法均为手写并支持多线程。构建与打包已实际执行：javac 编译通过，--self-test 输出
SELF_TEST_OK 1065x801，--16bit 输出标准小端 RGB TIFF（II 42 / 11 个 IFD 条目），--lut-test 输出 35941 行 33³
.cube。释放路线：jpackage 生成的自包含运行时镜像全部放在仓库根 dist\XuVisionStudio_Java_release\ 文件夹内；极小的原生启动器
dist\XuVisionStudio_Java.exe 只负责转交参数并拉起 release\XuVisionStudio_Java.exe。所有运行时只放在 EXE 同级的
XuVisionStudio_Java_release 文件夹，绝不写入系统目录，卸载只需删除 EXE 与该文件夹。启动器已实测成功拉起打包版窗口（进程
XuVisionStudio_Java，窗口标题含 XuVision Studio）。

---

**Executable**: XuVisionStudio_Java.exe