# 光影工坊 XuVision Studio — x86-64 純アセンブリ（MASM ml64）版

> 依存ゼロの単一ファイル画像処理ツール — 使い方・ビルド・配布マニュアル  
> Edition: x86-64 MASM（ml64）/ Win32 API / GDI+ / 无 CRT 单文件  
> Author: 徐某

## 1. 概要

光影工坊 XuVision Studio は写真家向けのパラメトリックで非破壊の画像処理ソフトです。「読み込み → RAW 現像 →
フィルムシミュレーション → 基本/部分調整 → エフェクト → CV ツール → ウォーターマーク →
書き出し/バッチ」の全工程を備えます。元画像は決して変更せず、取り消し・プリセット・バッチ・JSON はすべてパラメータ表だけを操作します。本版は
x86-64 MASM（ml64）/ Win32 API / GDI+ / 无 CRT 单文件 による独立実装で、画素アルゴリズムはすべて手書き、UI・機能・処理順は原作と一致します。

## 2. メイン画面

![main](docs/assets/main.png)

*メイン画面：上部ツールバー、左に 10
個のパラメータタブとスライダー、中央にビューアとフィルムストリップ、右にヒストグラムとトーンカーブ*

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
# 以下命令在 cmd / Developer Command Prompt 中执行；直接运行 build.bat 即可完成全部三步
cd versions\v16_asm
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
rc /nologo /fo build\xu.res resources.rc
cd src
ml64 /nologo /c /W3 /Zi xu_common.asm xu_image.asm xu_ops.asm xu_ops_color.asm xu_film.asm xu_params.asm xu_engine.asm xu_ui.asm main.asm
cd ..
link /nologo /SUBSYSTEM:WINDOWS /ENTRY:XuMainEntry /NODEFAULTLIB /OPT:REF /DEBUG /PDB:build\xu.pdb /MAP:build\xu.map /OUT:build\XuVisionStudio_ASM.exe build\xu.res src\xu_common.obj src\xu_image.obj src\xu_ops.obj src\xu_ops_color.obj src\xu_film.obj src\xu_params.obj src\xu_engine.obj src\xu_ui.obj src\main.obj kernel32.lib user32.lib gdi32.lib gdiplus.lib comdlg32.lib shell32.lib shlwapi.lib dwmapi.lib ole32.lib comctl32.lib advapi32.lib msimg32.lib uxtheme.lib
copy /Y build\XuVisionStudio_ASM.exe ..\..\dist\XuVisionStudio_ASM.exe
# 实测输出：Assembling 九个模块后 BUILD_OK；EXE 1,027,072 字节
```

## 6. 単一ファイルとゼロ依存の検証

```powershell
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--self-test','.\sample.jpg','.\out.jpg' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--self-test','.\sample.jpg','.\out16.tif','--16bit' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--lut-test','.\look.cube' -Wait -PassThru; $p.ExitCode
Get-Item .\out.jpg, .\out16.tif, .\look.cube | Select-Object Name,Length
# 实测：SELF_TEST_OK out.jpg x 800 / SELF_TEST_OK out16.tif x 800 / LUT_TEST_OK look.cube，退出码均为 0
# 实测字节：out.jpg 29,083；out16.tif 2,880,152（TIFF BitsPerSample=(16,16,16)）；look.cube 1,009,915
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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.ini（主题、玻璃透明度、预览长边、线程数、撤销层数、导出质量、窗口几何、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某；同名覆盖内置）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开、保存、导出自检都会追加）
- 胶片与相纸资料以汇编数据表编译进 EXE，值与 shared/data/films.json 一致；参数与曲线结构见 src/xu_defs.inc。
- 界面所有参数写入同一份参数快照 g_params（6400 字节），撤销/重做/预设/导出都只操作参数表，原图永不被修改。
- 源码全部为 UTF-8 无 BOM（ml64 遇 BOM 会报 A2044）；修改请保持该编码。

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
v16_asm/
├─ build.bat                  MASM x64 单 EXE 构建脚本（rc + ml64 + link，实测通过）
├─ build.log                  真实构建/自检/GUI 验证日志与本轮修复摘要
├─ resources.rc              图标与版本信息（VS_VERSION_INFO，作者徐某）
├─ src/xu_defs.inc           全局常量、结构偏移、XENTER/XLEAVE 栈帧宏
├─ src/xu_common.asm         数学/颜色打包/UTF-8/字符串/数字格式化/迷你 JSON/INI/日志/路径
├─ src/xu_image.asm          XuImage 引用计数、JPG/PNG/BMP/GIF/TIFF/ICO 编解码、几何、16 位 TIFF
├─ src/xu_params.asm         全部参数、单调三次曲线 LUT、参数 JSON 读写
├─ src/xu_film.asm           15 款胶片 + 7 款相纸资料与胶片渲染
├─ src/xu_ops.asm            曝光/曲线/模糊/锐化/降噪/HSL/分离色调/暗角等像素算子
├─ src/xu_ops_color.asm      色彩分区、统计与直方图、色彩空间、人脸定位、水印
├─ src/xu_engine.asm         流水线、预设、设置、33³ LUT、保存
├─ src/xu_ui.asm             主窗口、工具栏、10 页签、滑块、自绘查看器/直方图/曲线/胶片条
├─ src/xu_slidetab.inc       参数控件表（181 条，56 字节/条）
├─ src/xu_filmtab.inc       胶片/相纸数据表
├─ src/xu_ftab.inc          滤镜/预设数据表
├─ src/main.asm             XuMainEntry：GUI / --self-test / --16bit / --lut-test
├─ docs/assets/main.png      实际启动截图（1342×813，客户区）
├─ docs/assets/arch.png      汇编模块架构图
├─ docs_config.json          文档生成配置（含真实 ml64/link 命令）
├─ sample.jpg                自检/演示用测试图（800×600）
├─ out.jpg / out16.tif       命令行自检产物（JPEG / 16 位 TIFF）
├─ look.cube                 --lut-test 产物（33³ HALD CLUT）
├─ sample_export.jpg         GUI 导出动作实测产物（800×600 JPEG）
└─ README*.md/.docx/.ppt/.pptx 七语文档（由 shared/scripts/make_docs.py 生成）
```

## 12. 本版の説明

本版是 x86-64 纯汇编实现的独立版本：UI 全部由 user32/gdi32 手工绘制，主窗口、工具栏、10 个参数页签、181
条参数控件、查看器、直方图、曲线与胶片条均为自绘；像素算法（曝光、白平衡、胶片特性曲线、模糊、锐化、降噪、HSL、分离色调、色彩空间、人脸定位、水印）逐条手写，不依赖
OpenCV/ImageMagick。GDI+ 仅通过手写扁平接口负责编解码与文字水印，16 位 TIFF 完全手写。链接时 /NODEFAULTLIB，不引入任何 C
运行库，最终得到零依赖单 EXE。构建使用 VS 的 ml64 + link，命令行 --self-test、--16bit、--lut-test 均实际运行并通过；GUI
侧通过消息驱动自动化实测了页签切换、滑块拖动重绘、导出 JPEG 与正常关闭。

---

**Executable**: XuVisionStudio_ASM.exe