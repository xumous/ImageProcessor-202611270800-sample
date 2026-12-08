# 光影工坊 XuVision Studio — Ruby 3.3 / ローカル Web UI 版

> 单目录桌面版专业图像处理器 · 使用、构建与发布手册  
> Edition: Ruby 3.3.6 (RubyInstaller) / 本地 HTTP 服务 / GDI+ (fiddle) / C# 启动器 (csc)  
> Author: 徐某

## 1. 概要

光影工坊 XuVision Studio は写真家向けのパラメトリックで非破壊の画像処理ソフトです。「読み込み → RAW 現像 →
フィルムシミュレーション → 基本/部分調整 → エフェクト → CV ツール → ウォーターマーク →
書き出し/バッチ」の全工程を備えます。元画像は決して変更せず、取り消し・プリセット・バッチ・JSON はすべてパラメータ表だけを操作します。本版は
Ruby 3.3.6 (RubyInstaller) / 本地 HTTP 服务 / GDI+ (fiddle) / C# 启动器 (csc)
による独立実装で、画素アルゴリズムはすべて手書き、UI・機能・処理順は原作と一致します。

## 2. メイン画面

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线、底部状态栏（Ruby 服务 + 本地 Web UI）*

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
# 1) 安装 Ruby 3.3（只需一次；RubyInstaller 静默安装到 C:\ruby33）
Start-Process -FilePath .\rubyinstaller-3.3.6-1-x64.exe -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/DIR="C:\ruby33"' -Wait
C:\ruby33\bin\ruby.exe -v
# 2) 构建：复制 Ruby 运行时 + 源码 + 图标，再用 csc 编译启动器
cd versions\v17_ruby
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
# 输出：dist\XuVisionStudio_Ruby.exe（311,808 字节）与 dist\XuVisionStudio_Ruby_release\（约 39.4 MB）
# Ruby 代码无需编译；启动器由 C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe 编译。
```

## 6. 単一ファイルとゼロ依存の検証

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
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与 HTTP/渲染失败会追加）
- 内置 8 套主题与 8 个预设随程序发布；撤销层数、预览长边、导出参数、窗口/最近文件均可持久化。
- 界面采用“Ruby 本地服务 + 浏览器应用窗口”：RubyInstaller 默认不带 Tk，按交付规则允许的路线改用等价本地 Web UI；服务只监听
  127.0.0.1 随机端口。
- 预览长边在 Ruby 版上限 480 像素（纯 Ruby CPU 逐像素），导出始终使用原图；胶片在预览里烘焙为 33³ LUT，导出使用逐像素公式。
- 图像编解码调用系统 gdiplus.dll（JPG/PNG/BMP/GIF/TIFF/ICO）；不安装任何第三方图像库。
- RAW 只提取相机内嵌的最大 JPEG 预览，不做去马赛克；完整 RAW 解码需要 LibRaw 版本。
- 16 位 TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目）；33³ .cube 只烘焙逐像素色彩变换，不烘焙空间效果。
- 打包采用“单 EXE + 同级 release 目录”的释放路线：运行时只放在 dist\XuVisionStudio_Ruby_release，不写系统目录、不写注册表。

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

## 12. 本版の説明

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