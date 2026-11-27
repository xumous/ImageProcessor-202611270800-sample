# XuVision Studio — Android(Java) 에디션

> 手机暗房 · 参数化非破坏图像处理器 · 使用、构建与签名手册  
> Edition: Android 9+ (API 28) / Java / 纯 SDK 手工构建（aapt2 + javac + d8 + zipalign + apksigner）  
> Author: 徐某

## 1. 개요

XuVision Studio는 사진가를 위한 파라메트릭 비파괴 이미지 프로세서입니다. 가져오기 → RAW 디코드 → 필름 시뮬레이션 → 기본/부분 조정 → 효과 → CV 도구 → 워터마크 → 내보내기/일괄 처리의
전체 흐름을 제공합니다. 원본은 절대 수정하지 않으며 실행 취소, 프리셋, 일괄 처리, JSON 모두 파라미터 집합만 다룹니다. 이 버전은 Android 9+ (API 28) / Java / 纯 SDK
手工构建（aapt2 + javac + d8 + zipalign + apksigner）로 독립 구현했고 모든 픽셀 알고리즘은 직접 작성했으며 UI, 기능, 처리 순서는 원작과 동일합니다.

## 2. 메인 화면

![main](docs/assets/main.png)

*主界面：顶部标题与动作、横向 10 个页签、中央查看器、RGB/亮度直方图与参数面板（本机无硬件虚拟化，截图复用桌面版实拍，Android
版布局同构）*

## 3. 전체 기능 목록

- 파일 및 가져오기: 단일/다중/폴더, 드래그 앤 드롭, 클립보드 붙여넣기, 최근 파일, EXIF; JPG/PNG/BMP/GIF/TIF/ICO; RAW(
  ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF)는 LibRaw 지원 버전에서 완전 디코드, 그 외 버전은 내장 최대 JPEG 미리보기 추출.
- 필름 시뮬레이션: 15종 필름(Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill
  800T, Tri-X 400, HP5 Plus 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800) + 7종 인화지; 강도, 필름 노출, 자동 측광, 확대 노출,
  Y/M 필터, 프리플래시, EDR.
- 공간 효과: 그레인(강도/크기/거칠기/컬러 비율), 할레이션, 글레어, 디퓨전(블랙/화이트/펄), 장면 라티튜드, 콘트라스트 마스크, 렌즈 블러, 비네트.
- 명암: 노출, 밝기, 대비, 하이라이트, 그림자, 화이트/블랙 레벨, 감마, 입력 블랙/화이트 포인트; RGB 마스터와 R/G/B 커브(단조 3차, 오버슈트 없음).
- 색상: 화이트 밸런스(2000–12000K, 틴트, RGB 미세 조정, 그레이 월드 자동), 채도, 자연 채도, 색조, HSL 8색 영역, 3색 밸런스, 스플릿 토닝.
- 디테일: 클래리티, 텍스처, 디헤이즈, 샤프(강도/반경/임계값), 휘도 노이즈 제거, 색 노이즈 제거; 모두 직접 작성한 컨볼루션/양방향 근사/다크 채널.
- 효과: 가우시안 블러, 모션 블러, 방사형 블러, 픽셀화, 포스터라이즈, 의사 컬러, Sobel, 이진화(고정/적응), 엠보스, 소프트 글로우, 듀오톤, 스케치, 반전.
- CV 도구: 사용자 그레이 가중치, 평균 필터, 감마, 5가지 톤 함수(로그/반전/구분 선형/포스터라이즈/의사 컬러), 고정/적응 임계값, Sobel 오버레이, 피부색 얼굴 검출, 얼굴 영역 부드럽게/밝게.
- 기하: 90° 회전, 임의 각도 보정(투명 모서리 자동 트림), 뒤집기, 정규화 자르기, 출력 리사이즈, 색 공간(sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020).
- 워터마크: 텍스트 또는 이미지; 3×3 위치와 타일; 글꼴, 크기, 색상, 투명도, 회전, 여백, 이미지 폭 비율.
- 내보내기: JPG/PNG/BMP/TIFF(8/16비트)/ICO; JPEG 품질, 출력 크기, 파일명 템플릿(%name% %film% %paper% %date% %time% %index%); 선택적 33³
  .cube 3D LUT.
- 일괄 처리: 파일/폴더 추가, 프리셋 적용, 출력 폴더/형식/품질, 이미지별 진행률과 로그.
- UI 및 설정: 8개 테마, 미리보기 긴 변, 스레드 수, 실행 취소 깊이, 기본 내보내기, 창 위치, 최근 파일 — 모두 저장.
- 편집: 실행 취소/다시 실행(500ms 병합), 설정 복사/붙여넣기, 전체 초기화, 프리셋 저장/삭제/가져오기/내보내기, 전후 비교 분할, 확대/이동, 단축키, 드래그 앤 드롭.

## 4. 모듈과 호출 관계

![arch](docs/assets/arch.png)

|                 |                                                                                                      |
|-----------------|------------------------------------------------------------------------------------------------------|
| **메인 창**        | UI를 로드하고 10개 파라미터 탭을 구성하며 동작/단축키를 연결하고 파일 목록, 실행 취소 스택, 렌더 스케줄, 가져오기/내보내기, 일괄 처리, 테마를 관리합니다.         |
| **파라미터 집합**     | 기하, 화이트 밸런스, 명암, 색상, 디테일, 필름, 효과, CV, 워터마크, 내보내기의 모든 필드; JSON 직렬화; 커브 수학.                            |
| **렌더 엔진**       | 기하 → WB → 노출 → 필름 → 공간 효과 → 명암/커브 → 색상 → 디테일 → 효과 → CV → 그레인 → 워터마크 → 색 공간 → 리사이즈; 미리보기 캐시; LUT 베이킹. |
| **픽셀 연산자**      | 노출, 블러, 샤프, 노이즈 제거, 디헤이즈, Sobel, 임계값, 의사 컬러, 엠보스, 스케치, HSL, 컬러 밸런스, 히스토그램, 색 공간.                     |
| **필름 라이브러리**    | 특성 곡선, 컬러 매트릭스, 틴트, 프리플래시, Y/M 필터, 자동 측광; 15종 필름 + 7종 인화지.                                           |
| **얼굴 검출**       | 썸네일 피부색 분할, 연결 요소, 종횡비/면적 점수; 얼굴 영역 부드럽게/밝게.                                                         |
| **파일과 RAW**     | 일반 형식 디코드; RAW는 내장 최대 JPEG 미리보기로 대체; 8/16비트 TIFF 직접 작성.                                              |
| **프리셋과 설정**     | 내장 8개; 사용자 프리셋 JSON 저장/삭제/가져오기/내보내기; 설정과 최근 파일 영구 저장.                                                |
| **테마와 글래스**     | 8개 테마; Windows 다크 타이틀 바; 반투명 패널과 둥근 모서리.                                                             |
| **위젯과 대화상자**    | 뷰어, 히스토그램, 커브 편집기, 글래스 섹션, 슬라이더 행/체크/콤보/색상, 필름스트립, 정보/설정/내보내기/일괄.                                    |
| **일괄 처리**       | 파일/폴더 추가, 프리셋 적용, 통합 출력, 이미지별 진행률과 로그.                                                               |
| **자체 테스트와 LUT** | --self-test는 UI 없이 전체 파이프라인 실행; --lut-test는 33³ .cube 생성.                                            |

## 5. 의존성 및 빌드(검증 완료)

```powershell
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
powershell -ExecutionPolicy Bypass -File .\build_apk.ps1
# 实际执行结果：aapt2 compile/link、javac、d8、zipalign、apksigner 全部通过
# 产物：dist\XuVisionStudio_Android_debug.apk 与 dist\XuVisionStudio_Android_release.apk（各约 120 KB）
# 可选 Gradle 工程也已提供（settings.gradle / build.gradle / app/build.gradle），联网环境可 gradle assembleDebug
```

## 6. 단일 파일 및 무의존 검증

```powershell
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"; $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\aapt.exe dump badging ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\apksigner.bat verify --min-sdk-version 23 --verbose --print-certs ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\platform-tools\adb.exe install -r ..\..\dist\XuVisionStudio_Android_release.apk
```

- EXE만 런타임/컴파일러가 없는 Windows 10/11 x64(또는 새 VM)에 복사하고 더블 클릭하여 열기, 조정, 내보내기가 되면 통과입니다.
- 의존성 확인: 시스템 DLL만 있어야 하며 언어 런타임이나 타사 DLL이 없어야 합니다(문서화된 사이드 폴더 방식 제외, 시스템 폴더에는 쓰지 않음).
- 헤드리스 자체 테스트: --self-test 입력 출력으로 전체 파이프라인을 실행하고 SELF_TEST_OK 출력; --lut-test는 .cube 생성.

## 7. 사용법과 단축키

1. “열기”를 누르거나 파일을 창으로 끌어다 놓으세요. 다중 선택이 가능하며 필름스트립에 썸네일이 표시됩니다.
2. 왼쪽 탭 사용: 빠른 조정은 명암, 필름은 필름/인화지, 명암은 커브, 색상은 HSL, 디테일은 샤프/노이즈, 효과는 스타일, CV는 알고리즘, 프리셋은 룩 적용.
3. 오른쪽 히스토그램은 RGB/휘도를 실시간 표시합니다. 커브 편집기는 RGB/R/G/B를 지원하며 왼쪽 드래그, 빈 곳 클릭 추가, 오른쪽 클릭 삭제.
4. 백슬래시로 전후 비교, W로 화이트 밸런스 스포이드. 중성 회색 영역을 클릭해 보정하세요.
5. Ctrl+E로 내보내기. 16비트 TIFF, 크기, 워터마크, 33³ .cube LUT를 설정할 수 있습니다.
6. Ctrl+B로 일괄 처리. 현재 조정 또는 임의 프리셋을 전체 사진에 적용합니다.
7. 설정과 프리셋은 자동 저장되며 다음 실행 시 테마, 창, 최근 파일, 내보내기 옵션이 복원됩니다.

| Key                        | Action          |
|----------------------------|-----------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | 열기 / 저장 / 내보내기  |
| `Ctrl+B`                   | 일괄 처리           |
| `Ctrl+Z / Ctrl+Y`          | 실행 취소 / 다시 실행   |
| `Ctrl+0 / Ctrl+1`          | 맞춤 / 100%       |
| `Ctrl++ / Ctrl+-`          | 확대 / 축소         |
| `\`                        | 전후 비교           |
| `W / F`                    | WB 스포이드 / 얼굴 검출 |
| `← / →`                    | 이전 / 다음         |
| `F11 / Ctrl+,`             | 전체 화면 / 설정      |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | 설정 복사 / 붙여넣기    |

## 8. 설정·프리셋·로그

- SharedPreferences：xu_vision_settings（主题、预览长边、线程数、撤销层数、导出格式/质量、最近文件）。
- 用户预设：/data/data/com.xumou.xuvisionstudio/files/presets/*.json（含 author=徐某，内置 8 个不可删除）。
- 日志：/data/data/com.xumou.xuvisionstudio/files/logs/xu_vision.log，同时镜像到 logcat 标签 XuVisionStudio。
- 导出目录：Pictures/XuVisionStudio（Android 10+ 走 MediaStore，Android 9 申请 WRITE_EXTERNAL_STORAGE）。
- 签名：keystore = versions/v06_android_java/XuVisionAndroid.keystore，alias = xuvision，storepass/keypass = XuVision2026!
  ，validity = 365250 天（约 1000 年），DN 含 CN=徐某。
- 调试签名：XuVisionAndroid.debug.keystore，alias androiddebugkey，storepass/keypass = android。

## 9. 문제 해결

- RAW가 열리지 않음: 먼저 완전 디코드, 다음 내장 최대 JPEG 시도. 둘 다 실패하면 파일 손상을 확인하거나 제조사 소프트웨어로 DNG/TIFF로 내보내세요.
- 글래스가 흐려지지 않음: 설정 → 개인 설정 → 색 → 투명 효과를 켜세요. 원격 데스크톱/일부 VM은 DWM 블러를 지원하지 않지만 투명도는 유지됩니다.
- TIFF가 열리지 않음: 표준 비압축 RGB TIFF를 씁니다. 일부 뷰어가 거부하면 PNG를 사용하세요.
- 내보내기가 느림: 전체 해상도 CPU 픽셀 처리로 24MP에서 십여 초는 정상입니다. 축소 미리보기로 조정 후 내보내세요.
- 글자가 흐림: Windows 배율을 100–150%로 유지하세요. 고DPI를 지원합니다.

## 10. 라이선스 및 제3자

GPL-3.0-or-later로 배포됩니다. 타사 구성 요소(Qt, LibRaw 등)는 각 라이선스를 따릅니다. 필름/인화지 이름은 외형 설명일 뿐이며 상표는 각 권리자에게 있습니다. 저자: 徐某.

## 11. 디렉터리 구조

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

## 12. 이 버전 설명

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