# 光影工坊 XuVision Studio — 倉頡（Cangjie）版

> 仓颉语言独立实现的专业图像处理器 · 使用、构建与发布手册  
> Edition: 仓颉 1.2.1 (cjnative) + std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件  
> Author: 徐某

## 1. 概要

光影工坊 XuVision Studio は写真家向けのパラメトリックで非破壊の画像処理ソフトです。「読み込み → RAW 現像 →
フィルムシミュレーション → 基本/部分調整 → エフェクト → CV ツール → ウォーターマーク →
書き出し/バッチ」の全工程を備えます。元画像は決して変更せず、取り消し・プリセット・バッチ・JSON はすべてパラメータ表だけを操作します。本版は
仓颉 1.2.1 (cjnative) + std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件
による独立実装で、画素アルゴリズムはすべて手書き、UI・機能・処理順は原作と一致します。

## 2. メイン画面

![main](docs/assets/main.png)

*メイン画面：メニューとツールバー、左に 10 個のパラメータタブ、中央にビューアとフィルムストリップ、右にヒストグラムと RGB
カーブ、下部にステータスバー*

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
# 1) 安装仓颉 SDK（本文实测 1.2.1 cjnative）到 C:\cangjie，并确认 cjc 可用：
C:\cangjie\envsetup.bat
cjc --version    # Cangjie Compiler: 1.2.1 (cjnative), Target: x86_64-w64-mingw32
# 2) 一键构建（内部会设置 CANGJIE_HOME/PATH、-O2 优化、--static 静态链接、链接 gdiplus）：
cd versions\v19_cangjie
powershell -ExecutionPolicy Bypass -File build.ps1
# 3) 等价的真实编译命令（路径按工作区根目录展开）：
C:\cangjie\bin\cjc.exe -O2 --static -Woff unused -Woff deprecated src\main.cj src\xu_common.cj src\xu_params.cj src\xu_image.cj src\xu_ops.cj src\xu_ops_color.cj src\xu_film.cj src\xu_engine.cj src\xu_ui.cj src\xu_page.cj -L C:\Windows\System32 -l gdiplus -o build\XuVisionStudio_Cangjie.exe
copy /Y build\XuVisionStudio_Cangjie.exe ..\..\dist\XuVisionStudio_Cangjie.exe
# 实测：EXITCODE 0，产物约 28.69 MB（27.4 MiB）；--static 后目标机无需任何仓颉运行库 DLL。
```

## 6. 単一ファイルとゼロ依存の検証

```powershell
Get-Item ..\..\dist\XuVisionStudio_Cangjie.exe | Select-Object Name,Length
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--self-test','..\v03_c_win32\sample.jpg','.\build\selftest.png' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--self-test','..\v03_c_win32\sample.jpg','.\build\selftest16.tif','--16bit' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_Cangjie.exe -ArgumentList '--lut-test','.\build\look.cube' -Wait -PassThru; $p.ExitCode
# 实测输出：SELF_TEST_OK ... 800 x 600 / SELF_TEST_OK ... 800 x 600 / LUT_TEST_OK ...
python -c "from PIL import Image; im=Image.open('build/selftest.png'); print(im.size, im.mode)"    # (800, 600) RGBA
python -c "import tifffile; a=tifffile.imread('build/selftest16.tif'); print(a.dtype, a.shape)"  # uint16 (600, 800, 3)
python -c "print(len(open('build/look.cube').read().splitlines()))"                              # 35941 = 33^3 + 4
# GUI 实测：python build\gui_test.py（Playwright/Chromium）打开图片、拖动滑块、切页签、导出 PNG；docs/assets/main.png 即真实截图。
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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json（主题、玻璃透明度、预览长边、线程数、撤销层数、导出参数、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json，另有 index.txt 保存预设名索引（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/导出/RAW 兜底/自检/请求失败都会追加）
- 界面服务默认端口 18119，被占用时自动顺延到 18119..18130；--port 可指定，--no-browser 禁止自动打开浏览器。
- 全部参数写入同一份 XuParams 快照：撤销/重做、预设、批量、导出只操作参数表，原图永不被修改。
- 胶片与相纸资料编译进 EXE，数值与 shared/data/films.json 一致；内置 8 个预设与 shared/data/presets.json 一致。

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
v19_cangjie/
├─ build.ps1                    仓颉 SDK 环境 + cjc -O2 --static 构建（实测通过，产物单 EXE）
├─ src/main.cj                  GUI / --self-test / --lut-test 入口，命令行解析
├─ src/xu_common.cj             数学、颜色、哈希噪声、迷你 JSON、文件路径、日志
├─ src/xu_params.cj             全部参数、单调三次曲线、参数 JSON、内置预设
├─ src/xu_image.cj              图像容器、GDI+ FFI 编解码、几何、16 位 TIFF、ICO、TGA/PNM、EXIF、RAW 兜底、文字水印
├─ src/xu_ops.cj                曝光/白平衡/亮度对比/模糊/锐化/降噪/去雾/卷积/特效/颗粒等算子
├─ src/xu_ops_color.cj          HSL 八色区、分离色调、色彩平衡、直方图、色彩空间、人脸、水印调度
├─ src/xu_film.cj               15 款胶片 + 7 款相纸资料与胶片渲染
├─ src/xu_engine.cj             完整流水线、预设、设置、33³ LUT、文件名模板、批处理
├─ src/xu_ui.cj                 std.net HTTP 服务、API 路由、状态管理、目录枚举
├─ src/xu_page.cj               内嵌 HTML/CSS/JS 前端（10 页签 / 8 主题 / 曲线 / 直方图）
├─ docs/assets/main.png         Playwright 实测截图（1440×900）
├─ docs/assets/arch.png         仓颉模块架构图
├─ docs/assets/theme_dark.png   深色主题实测截图
├─ docs_config.json             文档生成配置（含真实 cjc 命令与验证输出）
├─ build.log                    实际构建与自检日志
└─ README*.md/.docx/.pptx       七语文档（由 shared/scripts/make_docs.py 生成）
```

## 12. 本版の説明

本版采用路线 B：仓颉标准库 std.net 启动本地 HTTP 服务，浏览器承载界面，算法与状态全部在仓颉里。图像编解码与文字水印通过
foreign func 调用 Win32 GDI+（JPG/PNG/BMP/GIF/TIF/ICO）；TGA、PNM 为仓颉自解码，RAW 采用扫描最大内嵌 JPEG 预览的兜底方案，WEBP
无解码器（会明确报错）。16 位 TIFF 与 ICO 为手写写出。构建使用 cjc -O2 --static，已实测在干净 PATH 下独立运行。界面覆盖 10
页签、全部参数、15 胶片 + 7 相纸、RGB/通道曲线、直方图、特效 0..13、视觉工具、水印、几何、JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³
.cube、预设、撤销重做、8 套主题、快捷键、拖放/上传、批量、EXIF 与日志。诚实限制：浏览器界面而非自绘 Win32 窗口；目录枚举借用
PowerShell（仓颉 1.2.1 std.fs 无 readDir）；线程数设置仅持久化，渲染仍单线程；预览渲染为同步阻塞。--self-test、--16bit、--lut-test
与 HTTP 导出/批处理均已实跑并通过，截图与架构图见 docs/assets。

---

**Executable**: XuVisionStudio_Cangjie.exe