# XuVision Studio — JavaEE MVC 에디션

> 표준 WAR + @WebServlet + 필터 + 리스너 + 서비스 계층 + DTO + 내장 Tomcat 10.1 + jlink 런타임  
> Edition: Jakarta EE Servlet 6.0 / JSP 3.1 / Tomcat 10.1.62 / JDK 17 (jlink) / 手写逐像素算法  
> Author: 徐某

## 1. 개요

XuVision Studio는 사진가를 위한 파라메트릭 비파괴 이미지 프로세서입니다. 가져오기 → RAW 디코드 → 필름 시뮬레이션 → 기본/부분 조정 → 효과 → CV 도구 → 워터마크 → 내보내기/일괄 처리의
전체 흐름을 제공합니다. 원본은 절대 수정하지 않으며 실행 취소, 프리셋, 일괄 처리, JSON 모두 파라미터 집합만 다룹니다. 이 버전은 Jakarta EE Servlet 6.0 / JSP 3.1 / Tomcat
10.1.62 / JDK 17 (jlink) / 手写逐像素算法로 독립 구현했고 모든 픽셀 알고리즘은 직접 작성했으며 UI, 기능, 처리 순서는 원작과 동일합니다.

## 2. 메인 화면

![main](docs/assets/main.png)

*메인 화면: 왼쪽 10개 파라미터 탭(필름, Kodak Portra 400 선택), 중앙 뷰어와 필름스트립, 오른쪽 히스토그램/커브/정보(Playwright + Edge 실제 스크린샷)*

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

## 6. 단일 파일 및 무의존 검증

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

- 会话数据：<catalina.base>/XuVisionStudioJavaEE/sessions/<sessionId>/ 下的 uploads、exports、presets；30 分钟无操作随会话回收。
- 全局预设目录由 XuAppListener 在启动时创建：<catalina.base>/XuVisionStudioJavaEE/presets。
- 默认端口 18080；启动器会检测占用并自动顺延，也可用 --port 指定（本次发布验证用 18081）。
- 主题、预览长边、撤销层数保存在服务端会话与浏览器 localStorage 两份。
- 设置项：8 套主题、预览长边 320–3200、撤销层数 10–500、玻璃透明度、导出默认参数。
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log；Tomcat 自身日志在 <catalina.base>/logs，访问日志由
  XuAccessLogFilter 写入同一日志。
- 内置 8 个预设不可删除；用户预设以 JSON 存在会话目录，含 author=徐某。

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

## 12. 이 버전 설명

本版严格 MVC 且与 v10 显式区分：v10 是 Tomcat 9 + javax.servlet + web.xml + JSTL；v11 是 Tomcat 10.1 + jakarta.servlet
6.0 + JSP 3.1，控制器用 @WebServlet 与 @MultipartConfig 注解，横切逻辑用三个 @WebFilter（编码/会话/访问日志），启动初始化用
@WebListener（公共目录 + 导出线程池 + XuViewDto），业务拆到 Service 层，视图数据用 DTO，index.jsp 只用纯
EL。功能与桌面版一致：多图上传/批量、全部参数、15 胶片 + 7 相纸、曲线、特效 0..13、视觉工具、文字/图片水印（九宫格/平铺/旋转/透明度）、几何、导出
JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³ .cube、预设保存/导入/导出、前端撤销栈、8 套 CSS 变量主题、快捷键、拖放上传、对比分屏、缩放平移、吸管、直方图、RGB/R/G/B
曲线编辑。诚实限制：EXIF 标准字段未解析（JDK ImageIO 不提供）；RAW 依赖内嵌最大 JPEG 兜底；截图由 Playwright 驱动本机
Edge（EdgeCore 157.0.4341.60）生成；Tomcat 版本为 10.1.62；WEBP/ICO 解码取决于 JDK 插件，导出 ICO 由 XuBitmap 手写。

---

**Executable**: XuVisionStudio_JavaEE.exe