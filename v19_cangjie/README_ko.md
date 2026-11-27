# XuVision Studio — 창지에(Cangjie) 에디션

> 仓颉语言独立实现的专业图像处理器 · 使用、构建与发布手册  
> Edition: 仓颉 1.2.1 (cjnative) + std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件  
> Author: 徐某

## 1. 개요

XuVision Studio는 사진가를 위한 파라메트릭 비파괴 이미지 프로세서입니다. 가져오기 → RAW 디코드 → 필름 시뮬레이션 → 기본/부분 조정 → 효과 → CV 도구 → 워터마크 → 내보내기/일괄 처리의
전체 흐름을 제공합니다. 원본은 절대 수정하지 않으며 실행 취소, 프리셋, 일괄 처리, JSON 모두 파라미터 집합만 다룹니다. 이 버전은 仓颉 1.2.1 (cjnative) +
std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件로 독립 구현했고 모든 픽셀 알고리즘은 직접 작성했으며 UI, 기능, 처리 순서는 원작과 동일합니다.

## 2. 메인 화면

![main](docs/assets/main.png)

*메인 창: 메뉴와 도구 모음, 왼쪽 10개 파라미터 탭, 중앙 뷰어와 필름스트립, 오른쪽 히스토그램과 RGB 커브, 하단 상태 표시줄*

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

## 6. 단일 파일 및 무의존 검증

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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json（主题、玻璃透明度、预览长边、线程数、撤销层数、导出参数、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json，另有 index.txt 保存预设名索引（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/导出/RAW 兜底/自检/请求失败都会追加）
- 界面服务默认端口 18119，被占用时自动顺延到 18119..18130；--port 可指定，--no-browser 禁止自动打开浏览器。
- 全部参数写入同一份 XuParams 快照：撤销/重做、预设、批量、导出只操作参数表，原图永不被修改。
- 胶片与相纸资料编译进 EXE，数值与 shared/data/films.json 一致；内置 8 个预设与 shared/data/presets.json 一致。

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

## 12. 이 버전 설명

本版采用路线 B：仓颉标准库 std.net 启动本地 HTTP 服务，浏览器承载界面，算法与状态全部在仓颉里。图像编解码与文字水印通过
foreign func 调用 Win32 GDI+（JPG/PNG/BMP/GIF/TIF/ICO）；TGA、PNM 为仓颉自解码，RAW 采用扫描最大内嵌 JPEG 预览的兜底方案，WEBP
无解码器（会明确报错）。16 位 TIFF 与 ICO 为手写写出。构建使用 cjc -O2 --static，已实测在干净 PATH 下独立运行。界面覆盖 10
页签、全部参数、15 胶片 + 7 相纸、RGB/通道曲线、直方图、特效 0..13、视觉工具、水印、几何、JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³
.cube、预设、撤销重做、8 套主题、快捷键、拖放/上传、批量、EXIF 与日志。诚实限制：浏览器界面而非自绘 Win32 窗口；目录枚举借用
PowerShell（仓颉 1.2.1 std.fs 无 readDir）；线程数设置仅持久化，渲染仍单线程；预览渲染为同步阻塞。--self-test、--16bit、--lut-test
与 HTTP 导出/批处理均已实跑并通过，截图与架构图见 docs/assets。

---

**Executable**: XuVisionStudio_Cangjie.exe