# XuVision Studio — x86-64 순수 어셈블리(MASM ml64) 에디션

> 의존성 없는 단일 파일 전문 이미지 프로세서 — 사용·빌드·배포 매뉴얼  
> Edition: x86-64 MASM（ml64）/ Win32 API / GDI+ / 无 CRT 单文件  
> Author: 徐某

## 1. 개요

XuVision Studio는 사진가를 위한 파라메트릭 비파괴 이미지 프로세서입니다. 가져오기 → RAW 디코드 → 필름 시뮬레이션 → 기본/부분 조정 → 효과 → CV 도구 → 워터마크 → 내보내기/일괄 처리의
전체 흐름을 제공합니다. 원본은 절대 수정하지 않으며 실행 취소, 프리셋, 일괄 처리, JSON 모두 파라미터 집합만 다룹니다. 이 버전은 x86-64 MASM（ml64）/ Win32 API / GDI+ / 无
CRT 单文件로 독립 구현했고 모든 픽셀 알고리즘은 직접 작성했으며 UI, 기능, 처리 순서는 원작과 동일합니다.

## 2. 메인 화면

![main](docs/assets/main.png)

*메인 창: 상단 툴바, 왼쪽 10개 파라미터 탭과 슬라이더, 중앙 뷰어와 필름스트립, 오른쪽 히스토그램과 커브*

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

## 6. 단일 파일 및 무의존 검증

```powershell
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--self-test','.\sample.jpg','.\out.jpg' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--self-test','.\sample.jpg','.\out16.tif','--16bit' -Wait -PassThru; $p.ExitCode
$p = Start-Process .\build\XuVisionStudio_ASM.exe -ArgumentList '--lut-test','.\look.cube' -Wait -PassThru; $p.ExitCode
Get-Item .\out.jpg, .\out16.tif, .\look.cube | Select-Object Name,Length
# 实测：SELF_TEST_OK out.jpg x 800 / SELF_TEST_OK out16.tif x 800 / LUT_TEST_OK look.cube，退出码均为 0
# 实测字节：out.jpg 29,083；out16.tif 2,880,152（TIFF BitsPerSample=(16,16,16)）；look.cube 1,009,915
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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.ini（主题、玻璃透明度、预览长边、线程数、撤销层数、导出质量、窗口几何、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某；同名覆盖内置）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开、保存、导出自检都会追加）
- 胶片与相纸资料以汇编数据表编译进 EXE，值与 shared/data/films.json 一致；参数与曲线结构见 src/xu_defs.inc。
- 界面所有参数写入同一份参数快照 g_params（6400 字节），撤销/重做/预设/导出都只操作参数表，原图永不被修改。
- 源码全部为 UTF-8 无 BOM（ml64 遇 BOM 会报 A2044）；修改请保持该编码。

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

## 12. 이 버전 설명

本版是 x86-64 纯汇编实现的独立版本：UI 全部由 user32/gdi32 手工绘制，主窗口、工具栏、10 个参数页签、181
条参数控件、查看器、直方图、曲线与胶片条均为自绘；像素算法（曝光、白平衡、胶片特性曲线、模糊、锐化、降噪、HSL、分离色调、色彩空间、人脸定位、水印）逐条手写，不依赖
OpenCV/ImageMagick。GDI+ 仅通过手写扁平接口负责编解码与文字水印，16 位 TIFF 完全手写。链接时 /NODEFAULTLIB，不引入任何 C
运行库，最终得到零依赖单 EXE。构建使用 VS 的 ml64 + link，命令行 --self-test、--16bit、--lut-test 均实际运行并通过；GUI
侧通过消息驱动自动化实测了页签切换、滑块拖动重绘、导出 JPEG 与正常关闭。

---

**Executable**: XuVisionStudio_ASM.exe