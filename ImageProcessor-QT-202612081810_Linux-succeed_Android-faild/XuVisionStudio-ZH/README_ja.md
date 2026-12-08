# 光影工坊 XuVision Studio

> 単一ファイルのプロフェッショナル画像処理ソフト · 使用・ビルド・配布ガイド  
> バージョン 1.0.0 · 作者：徐某（署名は「バージョン情報」とソースコメントのみ）

![メイン画面](docs/assets/main.png)

*メイン画面*

## 1. 概要

写真家向けのデスクトップ画像処理ソフトです。取り込み → RAW 現像 → フィルムシミュレーション → 基本/部分調整 → エフェクト →
ウォーターマーク → 書き出し/バッチまでを一貫して扱います。

C++17 と Qt 6 Widgets で構成し、メイン画面は Qt Designer の
mainwindow.ui、パラメータパネル・ビューア・ヒストグラム・曲線エディタはコードで構築しています。画素処理はすべて手書きで、OpenCV
などは使いません。

画面は本物の透明ガラスです。フレームレス窓を透明にし、Windows DWM のアクリル/マイカで背面をぼかし、半透明パネルとハイライト線を重ねます。テーマは
8 種類、ぼかしと不透明度を調整できます。

重いループは QtConcurrent で行/列並列化し、SIMD に優しい実装です。プレビューは縮小画像、書き出しは原寸で同じ処理系を通します。RAW
は静的リンクした LibRaw で現像し、失敗時は内蔵 JPEG プレビューを抽出します。

成果物は単一 EXE（静的 Qt + 静的 MinGW ランタイム）で、Qt の入っていない Windows 10/11 x64 でも動作します。

## 2. 画面

タイトルバー、左の暗室パネル（10 タブ）、中央ビューアとフィルムストリップ、右のヒストグラムと曲線、下部ステータスバーで構成されます。下図は「シネマティック青橙」プリセット適用時の実際の画面です。

![フィルムタブ](docs/assets/film.png)

*フィルムタブ*

![バージョン情報](docs/assets/about.png)

*バージョン情報*

## 3. 機能一覧

すべての機能にパラメータ・UI・保存項目があり、プレビューと書き出しは同じ処理系を使います。

|               |                                                                                                                                                                                                                           |
|---------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **ファイル/取り込み** | 単数/複数/フォルダー、ドラッグ&ドロップ、クリップボード、最近使ったファイル、EXIF。JPG/PNG/BMP/GIF/ICO/TGA/PNM、RAW は ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF（LibRaw 現像、失敗時は内蔵プレビュー）。                                                                                |
| **フィルム**      | 15 種のフィルム（Portra 400/800、Ektar 100、Gold 200、UltraMax 400、Superia 400、Velvia 50、Provia 100F、Cinestill 800T、Tri-X 400、HP5 400、Acros 100 II、Kodachrome 64、Vista 200、Lomo 800）、7 種の印画紙。強度・露出・自動測光・焼付露出・Y/M フィルター・プリフラッシュ・EDR。 |
| **空間効果**      | 粒子（強度/サイズ/粗さ/カラー比率）、ハレーション（強度/範囲/ハイライト保護）、グレア、ディフュージョン（黒/白/パール）、シーンラチチュード、コントラストマスク、レンズソフト、周辺減光。                                                                                                                          |
| **明暗**        | 露出・明るさ・コントラスト・ハイライト・シャドウ・白/黒レベル・ガンマ・黒白点、RGB 主曲線と R/G/B 曲線（単調三次補間）。                                                                                                                                                        |
| **色**         | ホワイトバランス（2000–12000K、色合い、RGB 微調整、グレー自動）、彩度・自然な彩度・色相、8 色相 HSL、シャドウ/中間/ハイライトのカラーバランス、スプリットトーン。                                                                                                                              |
| **ディテール**     | 明瞭度・テクスチャ・もや除去・シャープ（強度/半径/しきい値）・輝度/色ノイズ低減。すべて手書きの畳み込み・バイラテラル近似・ダークチャンネル。                                                                                                                                                  |
| **エフェクト**     | ガウス/モーション/放射ブラー、ピクセレート、ポスタライズ、疑似カラー、Sobel、二値化（固定/適応）、エンボス、ソフトグロー、デュオトーン、スケッチ、反転。                                                                                                                                          |
| **視覚ツール**     | グレー重み、平均フィルター、ガンマ、5 種の関数変換、固定/適応しきい値、Sobel 重ね、肌色による顔検出、顔の柔らか化・明るさ補正。                                                                                                                                                      |
| **幾何**        | 90° 回転、自由回転（透明角を自動トリム）、水平/垂直反転、クロップ（自由/1:1/4:3/3:2/16:9/5:4）、出力リサイズ、色空間（sRGB/AdobeRGB/ProPhoto/P3/Rec2020）。                                                                                                               |
| **ウォーターマーク**  | 文字/画像、九分割位置とタイル、フォント・サイズ・色・不透明度・回転・余白・画像比率。                                                                                                                                                                               |
| **書き出し**      | JPG/PNG/BMP/TIFF（8/16bit）/ICO、品質・サイズ・ファイル名テンプレート、任意で 33³ .cube LUT。                                                                                                                                                       |
| **バッチ**       | ファイル/フォルダー追加、プリセット適用、出力先/形式/品質、進捗とログ。                                                                                                                                                                                     |
| **UI/設定**     | 8 テーマ、ぼかし、ガラス不透明度、プレビュー長辺、スレッド数、Undo 数、クリップ表示、既定の書き出し、ウィンドウ位置、最近ファイルを保存。                                                                                                                                                  |
| **編集**        | Undo/Redo（500ms まとめ）、設定コピー/貼り付け、全リセット、プリセット保存/削除/入出力、前後比較、ズーム/パン、ショートカット、ドラッグ&ドロップ。                                                                                                                                       |

## 4. モジュール

UI はパラメータを編集し、エンジンが描画します。図と表に責務と呼び出し方向を示します。

![4. モジュール](docs/assets/arch_ja.png)

|                              |                                                                                      |
|------------------------------|--------------------------------------------------------------------------------------|
| **main.cpp**                 | 入口。アプリ情報、静的プラグイン、フォント、ログ、コマンドラインのスクリーンショット/セルフテスト。                                   |
| **xu_mainwindow**            | メインウィンドウ。mainwindow.ui の読み込み、パネル構築、アクション/ショートカット、ファイル一覧、Undo、描画スケジューリング、入出力、バッチ、テーマ。 |
| **xu_params**                | XuParams。幾何・WB・明暗・色・詳細・フィルム・効果・視覚・透かし・書き出し。JSON/バイナリ保存、曲線演算。                         |
| **xu_engine**                | 描画エンジン。幾何→WB→露出→フィルム→空間効果→明暗/曲線→色→詳細→効果→視覚→粒子/透かし→色空間/リサイズ。プレビューキャッシュ、LUT 焼き込み。      |
| **xu_image**                 | 手書き画像演算。露出、ブラー、シャープ、ノイズ低減、もや除去、Sobel、しきい値、疑似カラー、エンボス、スケッチ、HSL、カラーバランス、ヒストグラム、色空間。    |
| **xu_film**                  | フィルム/印画紙ライブラリと外観描画。特性曲線、色マトリクス、着色、プリフラッシュ、Y/M、自動測光。                                  |
| **xu_face**                  | 手書き顔検出。縮小画像の肌色分割、モルフォロジー、連結成分、縦横比/面積評価。                                              |
| **xu_io / xu_exif**          | 画像入出力。Qt + LibRaw + 内蔵 JPEG + 手書き 8/16bit TIFF。EXIF 主要項目。                            |
| **xu_settings / xu_presets** | QSettings 永続化。内蔵/ユーザープリセットの JSON、入出力、削除。                                             |
| **xu_theme / xu_glass**      | 8 テーマとスタイルシート。DWM アクリル/マイカ、角丸、暗いタイトルバー。                                              |
| **xu_widgets**               | カスタム部品。ビューア、ヒストグラム、曲線、ガラスグループ、スライダー行、フィルムストリップ。                                      |
| **xu_dialogs / xu_batch**    | 情報・設定・書き出し・透かし・リサイズの各ダイアログ、バッチ実行と進捗。                                                 |

### 4.1 呼び出し経路

- 取り込み：openPath → xuLoadImage（LibRaw/内蔵プレビュー/Qt）→ setSource → プレビュー → 描画予約。
- 編集：コールバック → XuParams 更新 → markChanged → Undo 記録 + 110ms デバウンス → エンジン描画（別スレッド）→ 表示更新。
- 書き出し：quickExport → ダイアログ → 原寸描画 → 任意で LUT → xuSaveImage。
- バッチ：ダイアログ → XuBatchRunner::run → 読み込み → 描画 → パス生成 → 保存。
- プリセット：名前検索 → applyParams → パネル再構築 → 描画。Undo は完全なパラメータのスナップショット。

## 5. ビルド

Windows 10/11 x64 上で Qt 6.8.1 静的版、MinGW GCC 13.1、同梱 LibRaw 0.21.2 により検証済みです。

**手順 1: LibRaw 静的ライブラリ**

```powershell
qmake libraw.pro "CONFIG-=debug_and_release" "CONFIG+=release" "CONFIG+=staticlib"
mingw32-make -j8
# produces release-x86_64\liblibraw.a
```

**手順 2: アプリケーション**

```powershell
$env:PATH="C:\Qt\6.8.1\static-mingw\bin;C:\Qt\Tools\mingw1310_64\bin;"+$env:PATH
qmake XuVisionStudio.pro
mingw32-make -j8
# produces XuVisionStudio.exe (~24.6 MB)
```

アプリ側の .pro は CONFIG += static の分岐で -static、QTPLUGIN、QT_STATIC_APP を自動設定するため、DLL のコピーは不要です。

### 5.1 3 プラットフォーム／5 成果物のビルド表

同一ソースを qmake 条件分岐で適応。すべて単一ファイルで、Qt・Ministro・ランタイム不要です。

|                            |                                                                                                            |
|----------------------------|------------------------------------------------------------------------------------------------------------|
| **Windows 10/11 x64**      | Qt 6.8.1 static MinGW + GCC 13.1 → dist/windows/XuVisionStudio_x64.exe                                     |
| **Windows 10/11 x86**      | Qt 5.14.2 static i686 + GCC 7.3 → dist/windows/XuVisionStudio_x86.exe                                      |
| **Linux x86_64**           | Qt 5.14.2 static cross build (NDK Clang 9 + musl) → dist/linux/XuVisionStudio (static ELF, linuxfb or VNC) |
| **Android 9+ arm64-v8a**   | Qt 5.14.2 Android + NDK r21e + JDK 11 → XuVisionStudio_arm64-v8a.apk (signed v1+v2)                        |
| **Android 9+ armeabi-v7a** | Same, 32-bit ABI → XuVisionStudio_armeabi-v7a.apk (signed v1+v2)                                           |

```powershell
# ---------- 0) Dependencies (skip if installed; fetch.py ships in tools/) ----------
python tools\fetch.py https://master.qt.io/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz deps\qtbase.tar.xz
python tools\fetch.py https://dl.google.com/android/repository/android-ndk-r21e-windows-x86_64.zip deps\android-ndk-r21e.zip
python tools\fetch.py https://mirrors.huaweicloud.com/gradle/gradle-5.5.1-bin.zip C:\dev\gradle-5.5.1-bin.zip
# JDK 11: use Android Studio's bundled jbr (C:\Program Files\Android\Android Studio\jbr)
# Linux device mkspec and launcher shipped inside the project
Copy-Item XuVisionStudio\platform\linux-musl-zig-g++ C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\mkspecs\devices\ -Recurse -Force
C:\Qt\Tools\mingw1310_64\bin\gcc.exe -O2 XuVisionStudio\tools\linux_launcher.c -o XuVisionStudio\tools\linux_launcher.exe
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcc_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcxx_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxlink_launcher.exe -Force

# ---------- Windows x64 (Qt 6.8.1 static) ----------
$env:Path="C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.1\static-mingw\bin;"+$env:Path
mkdir build-win64; cd build-win64
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Windows x86 (Qt 5.14.2 static i686) ----------
$env:Path="C:\Qt\Qt5.14.2\Tools\mingw730_32\bin;C:\Qt\5.14.2-static-mingw73_32\bin;"+$env:Path
mkdir build-win32; cd build-win32
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Linux x86_64 (Qt 5.14.2 static musl, NDK Clang cross build) ----------
mkdir C:\qtbuild\qtlinux; cd C:\qtbuild\qtlinux
C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\configure.bat -prefix C:/Qt/5.14.2-static-musl -static -release -opensource -confirm-license -device linux-musl-zig-g++ -device-option CROSS_COMPILE=x86_64-linux-musl- -nomake examples -nomake tests -no-opengl -no-icu -no-dbus -no-xcb -no-eglfs -no-cups -no-gtk -no-pkg-config -no-strip
mingw32-make -j8; mingw32-make install
mkdir build-linux; cd build-linux
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec devices/linux-musl-zig-g++ CONFIG+=release
mingw32-make -j8

# ---------- Android (Qt 5.14.2 Android + NDK r21e) ----------
$env:ANDROID_NDK_ROOT="C:\Android\android-ndk-r21e"
$env:ANDROID_SDK_ROOT="C:\Users\Happy\AppData\Local\Android\Sdk"
$env:JAVA_HOME="C:\Program Files\Android\Android Studio\jbr"
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec android-clang "ANDROID_ABIS=arm64-v8a" CONFIG+=release
mingw32-make -j8
androiddeployqt --input android-XuVisionStudio-deployment-settings.json --output android-build --apk dist\XuVisionStudio_arm64-v8a.apk --android-platform android-28 --release
java -jar apksigner.jar sign --ks XuVisionStudio.keystore --ks-pass pass:xumou2026 --ks-key-alias xumou --key-pass pass:xumou2026 --v1-signing-enabled true --v2-signing-enabled true --out dist\XuVisionStudio_arm64-v8a.apk dist\XuVisionStudio_arm64-v8a_unsigned.apk
```

```bash
# ---------- Linux: static ELF / zero dependency ----------
chmod +x dist/linux/XuVisionStudio
file dist/linux/XuVisionStudio
ldd dist/linux/XuVisionStudio          # must print: not a dynamic executable
./dist/linux/XuVisionStudio --self-test DSC09175.JPG out.jpg
sudo ./dist/linux/XuVisionStudio -platform linuxfb   # run from a text console (Ctrl+Alt+F3)
./dist/linux/XuVisionStudio -platform vnc:size=1500x920:port=5900   # GUI over VNC, no X11 needed

# ---------- Android: signature, ABI, no Ministro ----------
aapt dump badging dist\android\XuVisionStudio_arm64-v8a.apk | findstr sdkVersion
java -jar apksigner.jar verify --verbose dist\android\XuVisionStudio_arm64-v8a.apk
adb install -r dist\android\XuVisionStudio_arm64-v8a.apk
```

## 6. 単一ファイルと依存なし

EXE には Qt6Core/Gui/Widgets/Concurrent、LibRaw、MinGW ランタイム、JPEG/GIF/ICO プラグイン、Windows プラットフォームプラグインが静的リンクされます。

確認 1：objdump -p XuVisionStudio.exe | findstr "DLL Name" を実行し、KERNEL32/USER32/GDI32/SHELL32/ADVAPI32/ole32/dwmapi
などのシステム DLL のみで、Qt6*.dll や libgcc/libstdc++/libwinpthread が無いことを確認。

確認 2：Qt もコンパイラも無い Windows 10/11 x64 のクリーン環境へ EXE 単体をコピーし、起動・編集・書き出しができることを確認。

確認 3：XuVisionStudio.exe --self-test 写真.jpg 出力.jpg で SELF_TEST_OK が出ること。--lut-test 出力.cube で LUT
焼き込みも確認できます。

```powershell
objdump -p .\XuVisionStudio.exe | findstr "DLL Name"
.\XuVisionStudio.exe --self-test .\photo.jpg .\out.jpg
.\XuVisionStudio.exe --self-test .\photo.jpg .\out16.tif --16bit
.\XuVisionStudio.exe --lut-test .\look.cube
```

## 7. 使い方

1. 「画像を開く」またはウィンドウへドロップ。複数選択可、フィルムストリップにサムネイル表示。
2. 左タブで調整：クイック（明暗）、フィルム、明暗/曲線、色/HSL、詳細、エフェクト、視覚、プリセット。
3. 右のヒストグラムは RGB と輝度をリアルタイム表示。曲線は RGB/赤/緑/青、ドラッグで移動、クリックで追加、右クリックで削除。
4. バックスラッシュで前後比較、W でホワイトバランス吸い取り。
5. Ctrl+E で書き出し。16bit TIFF、サイズ、透かし、33³ .cube LUT を指定できます。
6. Ctrl+B でバッチ。現在の調整またはプリセットをフォルダー全体へ適用。

### 7.1 ショートカット

|                            |                |
|----------------------------|----------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | 開く / 保存 / 書き出し |
| `Ctrl+B`                   | バッチ            |
| `Ctrl+Z / Ctrl+Y`          | Undo / Redo    |
| `Ctrl+0 / Ctrl+1`          | フィット / 100%    |
| `Ctrl++ / Ctrl+-`          | 拡大 / 縮小        |
| `\`                        | 前後比較           |
| `W / F`                    | WB 吸い取り / 顔検出  |
| `← / →`                    | 前/次の画像         |
| `F11 / Ctrl+,`             | 全画面 / 設定       |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | 設定コピー / 貼り付け   |

## 8. 設定

- 設定は QSettings により HKEY_CURRENT_USER\Software\XuMou Studio\XuVisionStudio に保存されます。
- ユーザープリセットは %APPDATA%\XuMou Studio\XuVisionStudio\presets の JSON。内蔵プリセットは実行ファイルに同梱。
- ログは %USERPROFILE%\XuVisionStudio\logs\xu_vision.log。未処理例外も記録します。
- ウィンドウ位置、テーマ、不透明度、プレビュー長辺、スレッド数、Undo 数、書き出し設定、最近ファイルを次回起動時に復元します。

## 9. トラブルシューティング

- RAW が開けない：まず LibRaw、失敗時は内蔵 JPEG プレビューを抽出。それでも失敗する場合はファイル破損か、現像ソフトで
  DNG/TIFF に変換してください。
- ガラスがぼけない：Windows の「設定 → 個人用設定 → 色 → 透明効果」を有効に。リモートデスクトップや一部 VM では DWM
  ぼかしが使えません（透明感は維持されます）。
- TIFF が開けない：標準の非圧縮 RGB TIFF（8/16bit）です。特定ソフトで不可なら PNG を使用してください。
- 書き出しが遅い：原寸は CPU の画素処理で、24MP で十数秒は正常です。プレビューで追い込んでから書き出してください。
- 文字がぼやける：Windows の表示倍率を 100–150% に。高 DPI 対応です。
- 異常終了：ログを確認してください。起動引数・エラー・主要処理が記録されています。

## 10. ライセンス

- 本プロジェクトは GPL-3.0-or-later で公開します。Qt を静的リンクするため、全体を GPL 互換で配布し、ソースを同梱します。
- Qt 6.8.1：LGPL-3.0 / GPL-3.0。静的リンクのため GPL で配布。
- LibRaw 0.21.2：LGPL-2.1 / CDDL-1.0。静的リンク。
- フィルム/印画紙名は外観説明のみで、商標は各権利者に帰属します。
- 作者署名：徐某。要件どおり「バージョン情報」とソースコメントにのみ表示し、他の画面には出しません。

## 11. 2 つのバージョン

- バージョン 1 XuVisionStudio：英語識別子。EXE は XuVisionStudio.exe。
- バージョン 2 XuVisionStudio-ZH：クラス/関数/メンバ/パラメータ/キーワード/基本型を中国語化（xu_cn_keywords.h
  のマクロ）。機能・UI・アルゴリズムは同一。EXE は XuVisionStudioZH.exe。
- 2 つは独立してビルド・単一 EXE 化でき、並存可能。設定とプリセットは互いに干渉しません。

> 本書は XuVisionStudio-ZH 版向けです。ビルド手順は同じで、EXE 名と識別子のみ異なります。

## 12. 構成

- src/：C++ ソース一式。
- ui/mainwindow.ui：Qt Designer のメイン画面。
- res/：app.ico とリソース。
- third_party/libraw/：LibRaw 0.21.2 と静的ライブラリ。
- docs/assets/：スクリーンショットと構成図。
- tools/：中国語版・ドキュメント生成スクリプト。
- README*.md / README*.docx / README*.ppt：7 言語ドキュメント。

---

光影工坊をご利用いただきありがとうございます。見た景色を、望む一枚へ。
