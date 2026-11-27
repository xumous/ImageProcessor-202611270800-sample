# XuVision Studio — Java 17 / Swing 에디션

> 零第三方库的 Java 桌面图像处理器 · 使用、构建与发布手册  
> Edition: Java 17 / Swing / Java2D / 纯 JDK 标准库  
> Author: 徐某

## 1. 개요

XuVision Studio는 사진가를 위한 파라메트릭 비파괴 이미지 프로세서입니다. 가져오기 → RAW 디코드 → 필름 시뮬레이션 → 기본/부분 조정 → 효과 → CV 도구 → 워터마크 → 내보내기/일괄 처리의
전체 흐름을 제공합니다. 원본은 절대 수정하지 않으며 실행 취소, 프리셋, 일괄 처리, JSON 모두 파라미터 집합만 다룹니다. 이 버전은 Java 17 / Swing / Java2D / 纯 JDK 标准库로
독립 구현했고 모든 픽셀 알고리즘은 직접 작성했으며 UI, 기능, 처리 순서는 원작과 동일합니다.

## 2. 메인 화면

![main](docs/assets/main.png)

*主界面：左侧竖排 10 个参数页签、中央查看器与胶片条、右侧直方图/曲线/信息、底部状态栏*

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
New-Item -ItemType Directory -Force build\classes, build\jarinput, ..\..\dist | Out-Null
javac -encoding UTF-8 -d build\classes (Get-ChildItem src\xuvision\*.java).FullName
jar --create --file build\jarinput\XuVisionStudio_Java.jar --main-class xuvision.Main -C build\classes .
jpackage --type app-image --name XuVisionStudio_Java --input build\jarinput --main-jar XuVisionStudio_Java.jar --main-class xuvision.Main --java-options "-Dsun.java2d.uiScale=1.0" --java-options "-Dsun.java2d.dpiaware=true" --icon ..\..\app.ico --dest ..\..\dist --app-version 1.0.0 --vendor "徐某" --description "光影工坊 XuVision Studio（Java Swing）"
Move-Item ..\..\dist\XuVisionStudio_Java ..\..\dist\XuVisionStudio_Java_release
C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /codepage:65001 /target:winexe /out:..\..\dist\XuVisionStudio_Java.exe /reference:System.Windows.Forms.dll launcher\Launcher.cs
# 产物（仓库根 dist）：XuVisionStudio_Java.exe（启动器约 5 KB） + XuVisionStudio_Java_release\（自包含运行时镜像约 130 MB）
```

## 6. 단일 파일 및 무의존 검증

```powershell
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest.jpg
java -cp build\classes xuvision.Main --self-test ..\..\docs_assets_csharp\main_crop.png build\selftest16.tif --16bit
java -cp build\classes xuvision.Main --lut-test build\look.cube
..\..\dist\XuVisionStudio_Java.exe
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

- 设置与最近文件：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与打开/保存/导出动作会追加记录）
- 内置 8 套主题与 8 个预设随程序编译；撤销层数、预览长边、线程数、窗口几何均可持久化。
- 高 DPI：启动参数固定 -Dsun.java2d.uiScale=1.0 与 -Dsun.java2d.dpiaware=true，保证 125%/150% 缩放下窗口不被裁剪。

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

## 12. 이 버전 설명

本版为纯 JDK 标准库实现（Swing + AWT + ImageIO），不引入任何第三方库：TIFF 8/16 位写出、ICO 写出、RAW 内嵌最大 JPEG
提取、Fritsch-Carlson 单调三次曲线、全部像素算法均为手写并支持多线程。构建与打包已实际执行：javac 编译通过，--self-test 输出
SELF_TEST_OK 1065x801，--16bit 输出标准小端 RGB TIFF（II 42 / 11 个 IFD 条目），--lut-test 输出 35941 行 33³
.cube。释放路线：jpackage 生成的自包含运行时镜像全部放在仓库根 dist\XuVisionStudio_Java_release\ 文件夹内；极小的原生启动器
dist\XuVisionStudio_Java.exe 只负责转交参数并拉起 release\XuVisionStudio_Java.exe。所有运行时只放在 EXE 同级的
XuVisionStudio_Java_release 文件夹，绝不写入系统目录，卸载只需删除 EXE 与该文件夹。启动器已实测成功拉起打包版窗口（进程
XuVisionStudio_Java，窗口标题含 XuVision Studio）。

---

**Executable**: XuVisionStudio_Java.exe