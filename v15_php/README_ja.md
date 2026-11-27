# 光影工坊 XuVision Studio — PHP 8 / GD 版

> 单文件启动器 + 同级运行时 · 使用、构建与发布手册  
> Edition: PHP 8.3.37 (NTS x64) / GD / 手写逐像素算法 / Win32 C 启动器  
> Author: 徐某

## 1. 概要

光影工坊 XuVision Studio は写真家向けのパラメトリックで非破壊の画像処理ソフトです。「読み込み → RAW 現像 →
フィルムシミュレーション → 基本/部分調整 → エフェクト → CV ツール → ウォーターマーク →
書き出し/バッチ」の全工程を備えます。元画像は決して変更せず、取り消し・プリセット・バッチ・JSON はすべてパラメータ表だけを操作します。本版は
PHP 8.3.37 (NTS x64) / GD / 手写逐像素算法 / Win32 C 启动器 による独立実装で、画素アルゴリズムはすべて手書き、UI・機能・処理順は原作と一致します。

## 2. メイン画面

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线（浏览器实测截图）*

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

## 6. 単一ファイルとゼロ依存の検証

```powershell
$php='C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite\dist\XuVisionStudio_PHP_runtime\php\php.exe'
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php.jpg
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php16.tif --16bit
& $php versions\v15_php\app\selftest.php --lut-test versions\v15_php\selftest_look.cube
Get-Item versions\v15_php\selftest_php.jpg,versions\v15_php\selftest_php16.tif,versions\v15_php\selftest_look.cube | Select-Object Name,Length
# 启动器实测：Start-Process .\dist\XuVisionStudio_PHP.exe -ArgumentList '--no-browser','--port=8793'
# 然后 curl http://127.0.0.1:8793/api.php?action=health 应返回 gd=true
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

## 12. 本版の説明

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