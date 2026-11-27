# 光影工坊 XuVision Studio — JavaEE MVC 版

> 標準 WAR + @WebServlet + フィルタ + リスナー + サービス層 + DTO + 同梱 Tomcat 10.1 + jlink ランタイム  
> Edition: Jakarta EE Servlet 6.0 / JSP 3.1 / Tomcat 10.1.62 / JDK 17 (jlink) / 手写逐像素算法  
> Author: 徐某

## 1. 概要

光影工坊 XuVision Studio は写真家向けのパラメトリックで非破壊の画像処理ソフトです。「読み込み → RAW 現像 →
フィルムシミュレーション → 基本/部分調整 → エフェクト → CV ツール → ウォーターマーク →
書き出し/バッチ」の全工程を備えます。元画像は決して変更せず、取り消し・プリセット・バッチ・JSON はすべてパラメータ表だけを操作します。本版は
Jakarta EE Servlet 6.0 / JSP 3.1 / Tomcat 10.1.62 / JDK 17 (jlink) / 手写逐像素算法
による独立実装で、画素アルゴリズムはすべて手書き、UI・機能・処理順は原作と一致します。

## 2. メイン画面

![main](docs/assets/main.png)

*メイン画面：左に 10 個のパラメータタブ（フィルム、Kodak Portra 400
選択中）、中央にビューアとフィルムストリップ、右にヒストグラム/カーブ/情報（Playwright + Edge の実機スクリーンショット）*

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
# 1) 下载 Apache Tomcat 10.1.62（Windows x64，归档地址实测可用）
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$url='https://archive.apache.org/dist/tomcat/tomcat-10/v10.1.62/bin/apache-tomcat-10.1.62-windows-x64.zip'
Invoke-WebRequest -Uri $url -OutFile versions\v11_javaee_mvc\tools\tomcat10.zip -UseBasicParsing
Expand-Archive versions\v11_javaee_mvc\tools\tomcat10.zip -DestinationPath versions\v11_javaee_mvc\tools\tomcat10_tmp -Force
Move-Item (Get-ChildItem versions\v11_javaee_mvc\tools\tomcat10_tmp | Select-Object -First 1).FullName versions\v11_javaee_mvc\tools\tomcat10
# 2) JDK 17（本机固定路径）
$env:JAVA_HOME='C:\jdk17-tmp\jdk-17.0.21+9'
$env:PATH="$env:JAVA_HOME\bin;$env:PATH"
java -version; javac -version; jlink --version
# 3) 一条命令完成：编译 → WAR → jlink → 发布目录 → csc → 真实 HTTP 自检 → ZIP
powershell -ExecutionPolicy Bypass -File versions\v11_javaee_mvc\build.ps1
# 编译参数（脚本内部实际执行；Servlet API 取自 Tomcat 10.1 自带的 jakarta.servlet-api）
javac -encoding UTF-8 -source 17 -target 17 -cp versions\v11_javaee_mvc\tools\tomcat10\lib\servlet-api.jar -d build\classes src\model\xuvision\*.java src\service\xuvision\service\*.java src\dto\xuvision\dto\*.java src\controller\xuvision\web\*.java
jar --create --file build\XuVisionStudio.war -C webapp .
jlink --add-modules java.base,java.desktop,java.instrument,java.logging,java.management,java.naming,java.prefs,java.rmi,java.security.jgss,java.security.sasl,java.sql,java.sql.rowset,java.transaction.xa,java.xml,jdk.crypto.ec,jdk.unsupported,jdk.zipfs --strip-debug --no-header-files --no-man-pages --compress=2 --output dist\XuVisionStudio_JavaEE_release\runtime
csc /nologo /codepage:65001 /target:exe /platform:anycpu /optimize+ /win32icon:app.ico /out:dist\XuVisionStudio_JavaEE.exe versions\v11_javaee_mvc\launcher\XuJavaEeLauncher.cs
# 产物：dist\XuVisionStudio_JavaEE.exe（322560 字节）+ dist\XuVisionStudio_JavaEE_release\ + dist\XuVisionStudio_JavaEE.zip（53021229 字节）
```

## 6. 単一ファイルとゼロ依存の検証

```powershell
# 1) 启动发布版（只启服务不开浏览器），等待健康检查 200
Start-Process dist\XuVisionStudio_JavaEE.exe -ArgumentList '--no-browser','--port','18081'
Invoke-WebRequest http://127.0.0.1:18081/XuVisionStudio/api/health -UseBasicParsing
# 2) 真实 HTTP 往返（build.ps1 已自动执行并写入 build.log）
#    GET  /                       -> 200，含“光影工坊”，10 个页签由 DTO 经纯 EL 输出
#    POST /api/upload (multipart) -> 200，返回 16 位 id
#    POST /api/preview            -> 200，138006 字节 JPEG
#    POST /api/export jpg/png     -> 200，222572 / 2280552 字节
#    POST /api/export tif bit16   -> 200，5760152 字节（1200×800×3×2+头）
#    POST /api/export cube        -> 200，33³ LUT 970388 字节
#    POST /api/preset 往返        -> 200，保存/列表/取回/删除全部成功
#    GET  /api/state              -> 200，317853 字符，含参数、预设、上传与设置
#    GET  /api/image              -> 200，16562 字节缩略 JPEG
#    POST /api/batch              -> 200，逐张结果与导出目录
# 3) 启动器无界面自检
dist\XuVisionStudio_JavaEE.exe --self-test versions\v11_javaee_mvc\webapp\data\demo.png selftest.jpg
dist\XuVisionStudio_JavaEE.exe --self-test versions\v11_javaee_mvc\webapp\data\demo.png selftest16.tif --16bit
dist\XuVisionStudio_JavaEE.exe --lut-test selftest.cube
dist\XuVisionStudio_JavaEE.exe --server-test
# 4) 汇总检查
python shared\scripts\verify_all.py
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

- 会话数据：<catalina.base>/XuVisionStudioJavaEE/sessions/<sessionId>/ 下的 uploads、exports、presets；30 分钟无操作随会话回收。
- 全局预设目录由 XuAppListener 在启动时创建：<catalina.base>/XuVisionStudioJavaEE/presets。
- 默认端口 18080；启动器会检测占用并自动顺延，也可用 --port 指定（本次发布验证用 18081）。
- 主题、预览长边、撤销层数保存在服务端会话与浏览器 localStorage 两份。
- 设置项：8 套主题、预览长边 320–3200、撤销层数 10–500、玻璃透明度、导出默认参数。
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log；Tomcat 自身日志在 <catalina.base>/logs，访问日志由
  XuAccessLogFilter 写入同一日志。
- 内置 8 个预设不可删除；用户预设以 JSON 存在会话目录，含 author=徐某。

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
versions/v11_javaee_mvc/
  build.ps1                   一键构建与验证脚本（实测入口）
  build.log                   构建、HTTP 状态码、字节数与排错记录
  docs_config.json            七语文档配置
  docs/assets/main.png        真实浏览器截图（Playwright + 本机 Edge）
  docs/assets/arch.png        Jakarta EE MVC 架构图（中文标注）
  src/model/xuvision/         模型层：XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuSettingsData/XuLog/XuSessionStore
  src/service/xuvision/service/ 业务层：XuRenderService、XuExportService、XuPresetService
  src/dto/xuvision/dto/       数据传输对象：XuViewDto、XuTabDto、XuThemeDto、XuRenderDto、XuExportDto
  src/controller/xuvision/web/ 控制器：XuApiServlet（@WebServlet）、XuAppListener、三个 Filter、XuSelfTest
  webapp/                     标准 WAR 根
    index.jsp                 JSP 3.1 视图（纯 EL，无 JSTL、无 scriptlet）
    css/styles.css            8 套 CSS 变量主题与三栏布局
    js/app.js                 前端交互（逐行中文注释）
    WEB-INF/web.xml           Jakarta EE 6.0 描述符（欢迎页/会话/MIME/错误页）
    WEB-INF/classes/          编译产物
    data/demo.png             演示照片（1200×800，来自项目原始样片 DSC09175）
  launcher/XuJavaEeLauncher.cs C# 原生启动器（Tomcat 10.1 + jlink 运行时）
  launcher/screenshot.py       Playwright + Edge 截图脚本
  launcher/make_arch_v11.py    Jakarta EE MVC 架构图生成脚本
  tools/tomcat10/              Apache Tomcat 10.1.62（开发与发布共用）
dist/XuVisionStudio_JavaEE.exe 单文件启动器（带 app.ico）
dist/XuVisionStudio_JavaEE_release/ runtime + tomcat10 + war + lib/classes + 内层启动器
dist/XuVisionStudio_JavaEE.zip 完整可部署包
```

## 12. 本版の説明

本版严格 MVC 且与 v10 显式区分：v10 是 Tomcat 9 + javax.servlet + web.xml + JSTL；v11 是 Tomcat 10.1 + jakarta.servlet
6.0 + JSP 3.1，控制器用 @WebServlet 与 @MultipartConfig 注解，横切逻辑用三个 @WebFilter（编码/会话/访问日志），启动初始化用
@WebListener（公共目录 + 导出线程池 + XuViewDto），业务拆到 Service 层，视图数据用 DTO，index.jsp 只用纯
EL。功能与桌面版一致：多图上传/批量、全部参数、15 胶片 + 7 相纸、曲线、特效 0..13、视觉工具、文字/图片水印（九宫格/平铺/旋转/透明度）、几何、导出
JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³ .cube、预设保存/导入/导出、前端撤销栈、8 套 CSS 变量主题、快捷键、拖放上传、对比分屏、缩放平移、吸管、直方图、RGB/R/G/B
曲线编辑。诚实限制：EXIF 标准字段未解析（JDK ImageIO 不提供）；RAW 依赖内嵌最大 JPEG 兜底；截图由 Playwright 驱动本机
Edge（EdgeCore 157.0.4341.60）生成；Tomcat 版本为 10.1.62；WEBP/ICO 解码取决于 JDK 插件，导出 ICO 由 XuBitmap 手写。

---

**Executable**: XuVisionStudio_JavaEE.exe