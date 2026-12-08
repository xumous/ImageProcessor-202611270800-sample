# 광영공방 XuVision Studio

> 단일 파일 전문 이미지 처리기 · 사용·빌드·배포 안내서  
> 버전 1.0.0 · 제작자: 徐某 (서명은 ‘정보’ 대화상자와 소스 주석에만 표시)

![메인 창](docs/assets/main.png)

*메인 창*

## 1. 개요

사진가를 위한 데스크톱 이미지 처리기로, 가져오기 → RAW 현상 → 필름 시뮬레이션 → 기본/부분 조정 → 효과 → 워터마크 → 내보내기/일괄 처리의 전체 흐름을 다룹니다.

C++17과 Qt 6 Widgets로 작성되었습니다. 메인 창은 Qt Designer의 mainwindow.ui, 패널·뷰어·히스토그램·곡선 편집기는 코드로 구성됩니다. 모든 픽셀 알고리즘은 직접 구현했으며
OpenCV를 쓰지 않습니다.

화면은 실제 투명 유리입니다. 테두리 없는 창을 투명하게 하고 Windows DWM 아크릴/미카로 뒤를 흐리게 하며 반투명 패널과 하이라이트 선을 얹습니다. 8가지 테마, 흐림·불투명도 조절.

무거운 반복은 QtConcurrent로 행/열 병렬화하고 SIMD 친화적으로 유지합니다. 미리보기는 축소 이미지, 내보내기는 원본 해상도로 같은 파이프라인을 사용합니다. RAW는 정적 LibRaw로 현상하며 실패 시
내장 JPEG 미리보기를 추출합니다.

결과물은 단일 EXE(정적 Qt + 정적 MinGW 런타임)로, Qt가 없는 Windows 10/11 x64에서 실행됩니다.

## 2. 인터페이스

제목 표시줄, 10개 탭의 왼쪽 암실 패널, 중앙 뷰어와 필름스트립, 오른쪽 히스토그램·곡선, 하단 상태 표시줄로 구성됩니다. 아래는 ‘시네마틱 청록’ 프리셋을 적용한 실제 화면입니다.

![필름 탭](docs/assets/film.png)

*필름 탭*

![정보](docs/assets/about.png)

*정보*

## 3. 기능 목록

모든 기능에는 매개변수, UI 컨트롤, 저장 필드가 있으며 미리보기와 내보내기는 동일한 파이프라인을 사용합니다.

|           |                                                                                                                                                                                                                                   |
|-----------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **파일**    | 단일/다중/폴더 열기, 끌어다 놓기, 클립보드, 최근 파일, EXIF. JPG/PNG/BMP/GIF/ICO/TGA/PNM, RAW ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF(LibRaw 전체 현상, 실패 시 내장 미리보기).                                                                                         |
| **필름**    | 15종 필름(Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800), 7종 인화지; 강도·노출·자동 측광·인화 노출·Y/M 필터·프리플래시·EDR. |
| **공간 효과** | 입자(강도/크기/거칠기/컬러 비율), 할레이션(강도/범위/하이라이트 보호), 글레어, 디퓨전(블랙/화이트/펄), 장면 관용도, 대비 마스크, 렌즈 소프트, 비네팅.                                                                                                                                       |
| **명암**    | 노출·밝기·대비·하이라이트·그림자·화이트/블랙·감마·흑백점, RGB 마스터 및 R/G/B 곡선(단조 3차 보간).                                                                                                                                                                   |
| **색**     | 화이트 밸런스(2000–12000K, 색조, RGB 미세 조정, 그레이 자동), 채도·생동감·색상 이동, 8색상 HSL, 그림자/중간/하이라이트 색 균형, 분할 토닝.                                                                                                                                     |
| **디테일**   | 명료도·질감·안개 제거·샤프닝(강도/반경/임계값)·휘도/색 노이즈 감소. 모두 직접 구현한 컨볼루션·양방향 근사·다크 채널.                                                                                                                                                             |
| **효과**    | 가우시안/모션/방사형 블러, 픽셀화, 포스터라이즈, 의사 컬러, Sobel, 임계값(고정/적응), 엠보스, 소프트 글로우, 듀오톤, 스케치, 반전.                                                                                                                                                |
| **비전 도구** | 그레이 가중치, 평균 필터, 감마, 5가지 함수 변환, 고정/적응 임계값, Sobel 중첩, 피부색 얼굴 검출, 얼굴 부드럽게/밝게.                                                                                                                                                        |
| **기하**    | 90° 회전, 자유 기울임(투명 모서리 자동 자르기), 상하/좌우 반전, 자르기(자유/1:1/4:3/3:2/16:9/5:4), 크기 조정, 색 공간(sRGB/AdobeRGB/ProPhoto/P3/Rec2020).                                                                                                            |
| **워터마크**  | 텍스트/이미지, 9분할 위치와 타일, 글꼴·크기·색·불투명도·회전·여백·이미지 비율.                                                                                                                                                                                   |
| **내보내기**  | JPG/PNG/BMP/TIFF(8/16비트)/ICO, 품질·크기·파일명 템플릿, 선택적 33³ .cube LUT.                                                                                                                                                                   |
| **일괄**    | 파일/폴더 추가, 프리셋 적용, 출력 폴더/형식/품질, 진행률과 로그.                                                                                                                                                                                           |
| **UI/설정** | 8가지 테마, 흐림, 유리 불투명도, 미리보기 긴 변, 스레드 수, 실행 취소 깊이, 클리핑 표시, 기본 내보내기, 창 위치, 최근 파일 저장.                                                                                                                                                  |
| **편집**    | 실행 취소/재실행(500ms 병합), 설정 복사/붙여넣기, 전체 초기화, 프리셋 저장/삭제/가져오기/내보내기, 전후 비교, 확대/이동, 단축키, 끌어다 놓기.                                                                                                                                          |

## 4. 모듈

UI는 매개변수를 수정하고 엔진이 렌더링합니다. 그림과 표에 책임과 호출 방향이 나와 있습니다.

![4. 모듈](docs/assets/arch_ko.png)

|                              |                                                                                            |
|------------------------------|--------------------------------------------------------------------------------------------|
| **main.cpp**                 | 진입점; 앱 정보, 정적 플러그인, 글꼴, 로그, 스크린샷/자체 테스트.                                                   |
| **xu_mainwindow**            | 메인 창: mainwindow.ui, 패널 구성, 동작/단축키, 파일 목록, 실행 취소, 렌더 스케줄, 가져오기/내보내기, 일괄, 테마.               |
| **xu_params**                | XuParams: 기하, 화이트 밸런스, 명암, 색, 디테일, 필름, 효과, 비전, 워터마크, 내보내기; JSON/바이너리; 곡선.                  |
| **xu_engine**                | 렌더 엔진: 기하 → WB → 노출 → 필름 → 공간 효과 → 명암/곡선 → 색 → 디테일 → 효과 → 비전 → 입자/워터마크 → 색 공간/크기; 캐시; LUT. |
| **xu_image**                 | 직접 구현한 연산: 노출, 블러, 샤프, 노이즈 감소, 안개 제거, Sobel, 임계값, 의사 컬러, 엠보스, 스케치, HSL, 색 균형, 히스토그램, 색 공간. |
| **xu_film**                  | 필름/인화지 라이브러리와 렌더: 특성 곡선, 색 행렬, 착색, 프리플래시, Y/M, 자동 측광.                                      |
| **xu_face**                  | 직접 구현 얼굴 검출: 축소 이미지 피부 분할, 모폴로지, 연결 요소, 종횡비/면적 점수.                                         |
| **xu_io / xu_exif**          | 입출력: Qt + LibRaw + 내장 JPEG + 직접 작성한 8/16비트 TIFF; EXIF.                                     |
| **xu_settings / xu_presets** | QSettings 저장; 내장/사용자 프리셋 JSON.                                                             |
| **xu_theme / xu_glass**      | 8가지 테마와 스타일시트; DWM 아크릴/미카, 둥근 모서리, 어두운 제목 표시줄.                                             |
| **xu_widgets**               | 뷰어, 히스토그램, 곡선, 유리 그룹, 슬라이더 행, 필름스트립.                                                       |
| **xu_dialogs / xu_batch**    | 정보·설정·내보내기·워터마크·크기 대화상자; 일괄 실행과 진행률.                                                       |

### 4.1 호출 체인

- 가져오기: openPath → xuLoadImage → setSource → 미리보기 → 렌더 예약.
- 편집: 콜백 → XuParams 수정 → markChanged → 실행 취소 + 110ms 디바운스 → 백그라운드 렌더 → 표시.
- 내보내기: quickExport → 대화상자 → 원본 크기 렌더 → 선택적 LUT → xuSaveImage.
- 일괄: 대화상자 → XuBatchRunner::run → 읽기 → 렌더 → 경로 → 저장.
- 프리셋: 이름 검색 → applyParams → 패널 재구성 → 렌더; 실행 취소는 전체 매개변수 스냅샷.

## 5. 빌드

Windows 10/11 x64에서 Qt 6.8.1 정적 빌드, MinGW GCC 13.1, 포함된 LibRaw 0.21.2로 검증했습니다.

**1단계: LibRaw 정적 라이브러리 빌드**

```powershell
qmake libraw.pro "CONFIG-=debug_and_release" "CONFIG+=release" "CONFIG+=staticlib"
mingw32-make -j8
# produces release-x86_64\liblibraw.a
```

**2단계: 응용 프로그램 빌드**

```powershell
$env:PATH="C:\Qt\6.8.1\static-mingw\bin;C:\Qt\Tools\mingw1310_64\bin;"+$env:PATH
qmake XuVisionStudio.pro
mingw32-make -j8
# produces XuVisionStudio.exe (~24.6 MB)
```

.pro의 CONFIG += static 분기가 -static, QTPLUGIN, QT_STATIC_APP을 자동 추가하므로 DLL을 복사할 필요가 없습니다.

### 5.1 3개 플랫폼 빌드 매트릭스

하나의 소스를 qmake 조건으로 적응하며, 모든 산출물은 단일 파일이고 Qt/Ministro/런타임이 필요 없습니다.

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

## 6. 단일 파일과 무의존성

EXE는 Qt6Core/Gui/Widgets/Concurrent, LibRaw, MinGW 런타임, JPEG/GIF/ICO 플러그인, Windows 플랫폼 플러그인을 정적 링크합니다.

확인 1: objdump -p XuVisionStudio.exe | findstr "DLL Name" 결과에 KERNEL32/USER32/GDI32/SHELL32/ADVAPI32/ole32/dwmapi 등 시스템
DLL만 있고 Qt6*.dll, libgcc, libstdc++, libwinpthread가 없어야 합니다.

확인 2: Qt와 컴파일러가 없는 Windows 10/11 x64 VM에 EXE만 복사해 실행·편집·내보내기 확인.

확인 3: XuVisionStudio.exe --self-test 사진.jpg 출력.jpg 실행 시 SELF_TEST_OK 출력; --lut-test 출력.cube로 LUT 검증.

```powershell
objdump -p .\XuVisionStudio.exe | findstr "DLL Name"
.\XuVisionStudio.exe --self-test .\photo.jpg .\out.jpg
.\XuVisionStudio.exe --self-test .\photo.jpg .\out16.tif --16bit
.\XuVisionStudio.exe --lut-test .\look.cube
```

## 7. 사용법

1. ‘열기’를 누르거나 파일을 창에 끌어다 놓습니다. 여러 파일 선택 가능, 필름스트립에 썸네일 표시.
2. 왼쪽 탭: 빠른 조정, 필름, 명암, 색, 디테일, 효과, 비전, 프리셋.
3. 오른쪽 히스토그램은 RGB/휘도를 실시간 표시. 곡선은 RGB/빨강/초록/파랑, 드래그 이동, 클릭 추가, 오른쪽 클릭 삭제.
4. 백슬래시로 전후 비교, W로 화이트 밸런스 스포이드.
5. Ctrl+E 내보내기(16비트 TIFF, 크기, 워터마크, 33³ .cube LUT).
6. Ctrl+B 일괄 처리로 현재 조정 또는 프리셋을 폴더 전체에 적용.

### 7.1 단축키

|                            |                 |
|----------------------------|-----------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | 열기 / 저장 / 내보내기  |
| `Ctrl+B`                   | 일괄 처리           |
| `Ctrl+Z / Ctrl+Y`          | 실행 취소 / 재실행     |
| `Ctrl+0 / Ctrl+1`          | 맞춤 / 100%       |
| `Ctrl++ / Ctrl+-`          | 확대 / 축소         |
| `\`                        | 전후 비교           |
| `W / F`                    | WB 스포이드 / 얼굴 검출 |
| `← / →`                    | 이전 / 다음 이미지     |
| `F11 / Ctrl+,`             | 전체 화면 / 환경설정    |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | 설정 복사 / 붙여넣기    |

## 8. 설정

- 설정은 QSettings로 HKEY_CURRENT_USER\Software\XuMou Studio\XuVisionStudio에 저장됩니다.
- 사용자 프리셋: %APPDATA%\XuMou Studio\XuVisionStudio\presets (JSON). 내장 프리셋은 실행 파일에 포함.
- 로그: %USERPROFILE%\XuVisionStudio\logs\xu_vision.log. 처리되지 않은 예외도 기록.
- 창 위치, 테마, 불투명도, 미리보기, 스레드, 실행 취소 깊이, 내보내기 설정, 최근 파일이 다음 실행 시 복원됩니다.

## 9. 문제 해결

- RAW가 안 열림: LibRaw 우선, 실패 시 내장 JPEG 미리보기 추출. 그래도 실패하면 파일 손상 여부 확인 또는 DNG/TIFF로 변환.
- 유리가 흐려지지 않음: Windows 설정 → 개인 설정 → 색 → 투명 효과를 켜세요. 원격 데스크톱/일부 VM은 DWM 흐림을 지원하지 않지만 투명은 유지됩니다.
- TIFF가 안 열림: 표준 비압축 RGB TIFF(8/16비트)입니다. 특정 앱에서 안 되면 PNG를 사용하세요.
- 내보내기가 느림: 원본 크기는 픽셀 단위 CPU 처리로 24MP에서 십여 초는 정상입니다.
- 글자가 흐림: Windows 배율을 100–150%로 유지하세요. 고DPI 지원.
- 비정상 종료: 로그를 확인하세요. 시작 인수, 오류, 주요 단계가 기록됩니다.

## 10. 라이선스

- 이 프로젝트는 GPL-3.0-or-later로 배포됩니다. Qt 정적 링크로 인해 전체를 GPL 호환 방식으로 배포하며 소스를 포함합니다.
- Qt 6.8.1: LGPL-3.0 / GPL-3.0; 정적 링크이므로 GPL 배포.
- LibRaw 0.21.2: LGPL-2.1 / CDDL-1.0, 정적 링크.
- 필름/인화지 이름은 외관 설명이며 상표는 각 권리자에게 있습니다.
- 제작자 서명: 徐某. 요구대로 ‘정보’와 소스 주석에만 표시합니다.

## 11. 두 가지 버전

- 버전 1 XuVisionStudio: 영어 식별자; EXE XuVisionStudio.exe.
- 버전 2 XuVisionStudio-ZH: 클래스/함수/멤버/매개변수/키워드/기본형을 중국어로(xu_cn_keywords.h 매크로). 기능·UI·알고리즘 동일; EXE XuVisionStudioZH.exe.
- 두 버전은 독립적으로 단일 EXE로 빌드되며 함께 설치 가능하고 설정/프리셋이 분리됩니다.

> 이 문서는 XuVisionStudio-ZH 버전용입니다. 빌드 명령은 같고 EXE 이름과 식별자만 다릅니다.

## 12. 구성

- src/: C++ 소스.
- ui/mainwindow.ui: Qt Designer 메인 화면.
- res/: app.ico와 리소스.
- third_party/libraw/: LibRaw 0.21.2와 정적 라이브러리.
- docs/assets/: 스크린샷과 구조도.
- tools/: 중국어판·문서 생성 스크립트.
- README*.md / README*.docx / README*.ppt: 7개 언어 문서.

---

광영공방을 사용해 주셔서 감사합니다. 보이는 장면을 원하는 사진으로 만들어 보세요.
