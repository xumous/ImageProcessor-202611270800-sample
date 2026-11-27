# XuVision Studio — Ruby 3.3 / 로컬 웹 UI 에디션

> 单目录桌面版专业图像处理器 · 使用、构建与发布手册  
> Edition: Ruby 3.3.6 (RubyInstaller) / 本地 HTTP 服务 / GDI+ (fiddle) / C# 启动器 (csc)  
> Author: 徐某

## 1. 개요

XuVision Studio는 사진가를 위한 파라메트릭 비파괴 이미지 프로세서입니다. 가져오기 → RAW 디코드 → 필름 시뮬레이션 → 기본/부분 조정 → 효과 → CV 도구 → 워터마크 → 내보내기/일괄 처리의
전체 흐름을 제공합니다. 원본은 절대 수정하지 않으며 실행 취소, 프리셋, 일괄 처리, JSON 모두 파라미터 집합만 다룹니다. 이 버전은 Ruby 3.3.6 (RubyInstaller) / 本地 HTTP
服务 / GDI+ (fiddle) / C# 启动器 (csc)로 독립 구현했고 모든 픽셀 알고리즘은 직접 작성했으며 UI, 기능, 처리 순서는 원작과 동일합니다.

## 2. 메인 화면

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线、底部状态栏（Ruby 服务 + 本地 Web UI）*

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
# 1) 安装 Ruby 3.3（只需一次；RubyInstaller 静默安装到 C:\ruby33）
Start-Process -FilePath .\rubyinstaller-3.3.6-1-x64.exe -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/DIR="C:\ruby33"' -Wait
C:\ruby33\bin\ruby.exe -v
# 2) 构建：复制 Ruby 运行时 + 源码 + 图标，再用 csc 编译启动器
cd versions\v17_ruby
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
# 输出：dist\XuVisionStudio_Ruby.exe（311,808 字节）与 dist\XuVisionStudio_Ruby_release\（约 39.4 MB）
# Ruby 代码无需编译；启动器由 C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe 编译。
```

## 6. 단일 파일 및 무의존 검증

```powershell
& .\dist\XuVisionStudio_Ruby.exe --self-test .\versions\v01_python_tk\_sample_photo.jpg .\versions\v17_ruby\build\exe_selftest.jpg
# SELF_TEST_OK ... 1200x800；PIL：JPEG 1200×800，178,784 字节
& .\dist\XuVisionStudio_Ruby.exe --self-test .\versions\v01_python_tk\_sample_photo.jpg .\versions\v17_ruby\build\exe_selftest16.tif --16bit
# SELF_TEST_OK ... 1200x800；PIL：RGB、BitsPerSample=(16,16,16)、不压缩，5,760,152 字节
& .\dist\XuVisionStudio_Ruby.exe --lut-test .\versions\v17_ruby\build\exe_look.cube
# LUT_TEST_OK；1,006,329 字节，LUT_3D_SIZE 33
Start-Process .\dist\XuVisionStudio_Ruby.exe -ArgumentList '.\versions\v01_python_tk\_sample_photo.jpg'
# 数秒后出现 Chromium 应用窗口（Edge / Chrome / Playwright Chromium），标题：光影工坊 XuVision Studio · Ruby 版 · 徐某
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
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（未处理异常与 HTTP/渲染失败会追加）
- 内置 8 套主题与 8 个预设随程序发布；撤销层数、预览长边、导出参数、窗口/最近文件均可持久化。
- 界面采用“Ruby 本地服务 + 浏览器应用窗口”：RubyInstaller 默认不带 Tk，按交付规则允许的路线改用等价本地 Web UI；服务只监听
  127.0.0.1 随机端口。
- 预览长边在 Ruby 版上限 480 像素（纯 Ruby CPU 逐像素），导出始终使用原图；胶片在预览里烘焙为 33³ LUT，导出使用逐像素公式。
- 图像编解码调用系统 gdiplus.dll（JPG/PNG/BMP/GIF/TIFF/ICO）；不安装任何第三方图像库。
- RAW 只提取相机内嵌的最大 JPEG 预览，不做去马赛克；完整 RAW 解码需要 LibRaw 版本。
- 16 位 TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目）；33³ .cube 只烘焙逐像素色彩变换，不烘焙空间效果。
- 打包采用“单 EXE + 同级 release 目录”的释放路线：运行时只放在 dist\XuVisionStudio_Ruby_release，不写系统目录、不写注册表。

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
v17_ruby/
├─ main.rb                  入口：GUI / --self-test / --lut-test / 打开浏览器
├─ lib/xu_math.rb           钳制/插值/sRGB/HSV/色温/哈希噪声/矩阵求逆
├─ lib/xu_params.rb         128 个参数、曲线数学、JSON、10 页签界面描述
├─ lib/xu_bitmap.rb         RGBA 字节串、双线性缩放/旋转/裁剪/PNG 编码
├─ lib/xu_gdi.rb            fiddle 调 GDI+：解码/编码/文字水印/剪贴板/对话框
├─ lib/xu_ops.rb            手写像素算子：模糊/锐化/降噪/去雾/Sobel/HSL…
├─ lib/xu_film.rb           15 胶片 + 7 相纸、特性曲线、33³ 预览 LUT
├─ lib/xu_engine.rb         渲染流水线、水印、人脸、16 位 TIFF、.cube
├─ lib/xu_presets.rb        内置/用户预设的保存、删除、导入、导出
├─ lib/xu_settings.rb       设置持久化、目录约定、日志
├─ lib/xu_server.rb         本地 HTTP 服务、状态机、渲染线程、批处理
├─ ui/index.html            ｜ 10 页签 / 查看器 / 直方图 / 曲线 / 模态框
├─ ui/app.js                ｜ 控件生成、预览取图、交互与快捷键
├─ ui/style.css             ｜ 8 套主题、玻璃面板、响应式布局
├─ launcher/Launcher.cs     原生启动器源码（csc 编译）
├─ build.ps1                打包脚本
├─ docs/assets/             main.png（真实 GUI 截图）与 arch.png（架构图）
├─ build/                   自检产物（selftest.jpg / selftest16.tif / look.cube）
└─ README*.md/docx/ppt(x)    七语文档
```

## 12. 이 버전 설명

本版使用 Ruby 3.3.6 独立实现。RubyInstaller 默认不带 Tk，因此按规格允许的“Ruby 服务 + 本地网页 UI”路线实现桌面界面：Ruby
负责全部像素算法、参数、撤销、预设、导出与批处理，网页只做控件与画布渲染，浏览器以 --app 应用窗口运行。图像编解码通过 fiddle
调用系统 gdiplus.dll（JPG/PNG/BMP/GIF/TIFF/ICO），文字水印也由 GDI+
绘制；所有像素算法（曝光、盒式/高斯/动感/径向模糊、反锐化、双边降噪、暗通道去雾、Sobel、伪彩色、浮雕、素描、双色调、HSL
八色区、三色调平衡、分离色调、胶片特性曲线、颗粒、光晕、眩光、柔光镜、场景宽容度、对比遮罩、黑场/白场/曲线、色彩空间矩阵等）均为手写
Ruby，不依赖 OpenCV/ImageMagick。预览把胶片烘焙为 33³ LUT 并限制长边 480 像素以保证响应，导出使用原图与逐像素公式。RAW
采用“常规解码失败 → 扫描文件内最大内嵌 JPEG”兜底。16 位 TIFF 为手写未压缩 RGB TIFF（小端、11 个 IFD 条目），33³ .cube
只烘焙逐像素色彩变换。--self-test、--16bit、--lut-test 已在源码与打包后的 EXE 上实际执行通过（输出见 build.log 与 verify
命令）。打包采用单 EXE + 同级 release 目录，不写系统目录/注册表。

---

**Executable**: XuVisionStudio_Ruby.exe