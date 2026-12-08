# 光影工坊 XuVision Studio — JSP MVC 版

> 标准 WAR + 随包 Tomcat + jlink 运行时 · 使用、构建与发布手册  
> 版本: JSP 2.3 / Servlet 3.1 / JSTL 1.2 / Tomcat 9.0.98 / JDK 17 (jlink) / 手写逐像素算法  
> 作者: 徐某

## 1. 项目简介

光影工坊是一款面向摄影师的参数化、非破坏性图像处理器，覆盖“导入 → RAW 解码 → 胶片模拟 → 基础与局部调整 → 特效 → 视觉算法 →
水印 → 导出/批处理”的完整工作流。原图永不修改，撤销、预设、批量、JSON 全部只操作参数表。本版本使用 JSP 2.3 / Servlet 3.1 /
JSTL 1.2 / Tomcat 9.0.98 / JDK 17 (jlink) / 手写逐像素算法 独立实现，所有像素算法均为手写，界面、功能与算法链与原作保持一致。

## 2. 主界面

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签（胶片页）、中央查看器与胶片条、右侧直方图与曲线（Edge 真实浏览器截图，演示图已载入）*

## 3. 完整功能清单

- 文件与导入：单张/多张/文件夹、拖放、剪贴板粘贴、最近文件、EXIF 显示；JPG/PNG/BMP/GIF/TIF/ICO
  等；RAW（ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF）能接 LibRaw 的版本完整解码，其余版本扫描内嵌最大 JPEG 预览兜底。
- 胶片模拟：15 款胶片（Portra 400/800、Ektar 100、Gold 200、UltraMax 400、Superia 400、Velvia 50、Provia 100F、Cinestill
  800T、Tri-X 400、HP5 Plus 400、Acros 100 II、Kodachrome 64、Vista 200、Lomo 800）+ 7 款相纸；强度、胶片曝光、自动测光、放大曝光、黄/洋红滤镜、预闪、EDR。
- 空间效果：颗粒（强度/大小/粗糙度/彩色比例）、光晕 Halation、眩光 Glare、柔光镜（黑柔/白柔/珠光）、场景宽容度、对比遮罩、镜头柔化、暗角。
- 明暗：曝光、亮度、对比度、高光、阴影、白色/黑色色阶、伽马、输入黑/白场；RGB 主曲线与红/绿/蓝通道曲线（单调三次插值，无过冲）。
- 颜色：白平衡（2000–12000K、色调、RGB 微调、灰世界自动白平衡）、饱和度、自然饱和度、色相偏移、HSL 八色区、三色调平衡、分离色调。
- 细节：清晰度、纹理、去雾、锐化（强度/半径/阈值）、亮度降噪、色彩降噪；全部为手写卷积/双边近似/暗通道算法。
- 特效：高斯模糊、动感模糊、径向模糊、像素化、色调分离、伪彩色、Sobel、二值化（固定/自适应）、浮雕、柔光、双色调、素描、反色。
- 视觉工具：自定义灰度权重、均值滤波、伽马、对数/反色/分段线性/色调分离/伪彩色五种函数变换、固定/自适应阈值、Sobel
  叠加、肤色人脸定位、人脸区域柔化提亮。
- 几何：90° 旋转、任意角校正（自动裁掉透明角）、水平/垂直翻转、裁剪（归一化矩形）、输出缩放、色彩空间（sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020）。
- 水印：文字或图片；九宫格位置与平铺；字体、字号、颜色、透明度、旋转、边距、图片宽度比例。
- 导出：JPG/PNG/BMP/TIFF（8 位或 16 位）/ICO；JPEG 质量、输出尺寸、文件名模板（%name% %film% %paper% %date% %time% %index%）；可选
  33³ .cube 3D LUT。
- 批量处理：文件/文件夹加入、套预设、输出目录/格式/质量、逐张进度与日志。
- 界面与配置：8 套主题、预览长边、线程数、撤销层数、默认导出参数、窗口几何、最近文件，全部持久化。
- 编辑体验：撤销/重做（500ms 合并）、复制/粘贴设置、重置全部、预设保存/删除/导入/导出、前后对比分屏、缩放/平移、快捷键、拖放。

## 4. 模块与调用关系

![arch](docs/assets/arch.png)

|             |                                                                                          |
|-------------|------------------------------------------------------------------------------------------|
| **主窗口**     | 加载界面、构建 10 个参数页签、连接动作与快捷键、管理文件列表/撤销栈/渲染调度/导入导出/批处理/主题。                                   |
| **参数表**     | 几何、白平衡、明暗、颜色、细节、胶片、特效、视觉、水印、导出等全部字段；JSON 序列化；曲线数学。                                       |
| **渲染引擎**    | 几何 → 白平衡 → 曝光 → 胶片 → 空间效果 → 明暗/曲线 → 颜色 → 细节 → 特效 → CV → 颗粒 → 水印 → 色彩空间 → 缩放；预览缓存；LUT 烘焙。 |
| **像素算子**    | 曝光、模糊、锐化、降噪、去雾、Sobel、阈值、伪彩色、浮雕、素描、HSL、颜色平衡、直方图、色彩空间等。                                    |
| **胶片库**     | 特性曲线、色彩矩阵、染色、预闪、Y/M 滤镜、自动测光，15 款胶片 + 7 款相纸。                                              |
| **人脸定位**    | 缩略图肤色分割、连通域、长宽比/面积打分；人脸区域柔化提亮。                                                           |
| **文件与 RAW** | 常规格式解码；RAW 内嵌最大 JPEG 预览兜底；8/16 位 TIFF 手写写出。                                              |
| **预设与设置**   | 内置 8 个预设；用户预设 JSON 的保存/删除/导入/导出；设置与最近文件持久化。                                              |
| **主题与玻璃**   | 8 套主题；Windows 深色标题栏；半透明面板与圆角。                                                            |
| **控件与对话框**  | 查看器、直方图、曲线编辑器、玻璃分组、滑块行/开关/下拉/颜色、胶片条、关于/设置/导出/批量。                                         |
| **批处理**     | 文件/文件夹加入、套预设、统一输出、逐张进度与日志。                                                               |
| **自检与 LUT** | --self-test 无界面跑完整管线；--lut-test 烘焙 33³ .cube。                                            |

## 5. 依赖获取与构建（已实际验证）

```powershell
# 1) 下载 Apache Tomcat 9.0.98（Windows x64，归档地址实测可用）
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$url='https://archive.apache.org/dist/tomcat/tomcat-9/v9.0.98/bin/apache-tomcat-9.0.98-windows-x64.zip'
Invoke-WebRequest -Uri $url -OutFile tools\tomcat9.zip -UseBasicParsing
Expand-Archive tools\tomcat9.zip -DestinationPath tools\tomcat9_tmp -Force
Move-Item (Get-ChildItem tools\tomcat9_tmp | Select-Object -First 1).FullName tools\tomcat9
# 2) JDK 17（本机固定路径）
$env:JAVA_HOME='C:\jdk17-tmp\jdk-17.0.21+9'
$env:PATH="$env:JAVA_HOME\bin;$env:PATH"
java -version; javac -version; jlink --version
# 3) 一条命令完成：编译 → WAR → jlink → 发布目录 → csc → HTTP 自检 → ZIP
powershell -ExecutionPolicy Bypass -File versions\v10_jsp_mvc\build.ps1
# 编译参数（脚本内部实际执行）：
javac -encoding UTF-8 -source 17 -target 17 -cp tools\tomcat9\lib\servlet-api.jar -d build\classes src\model\xuvision\*.java src\controller\xuvision\web\*.java
jar --create --file build\XuVisionStudio.war -C webapp .
jlink --add-modules java.base,java.desktop,java.instrument,java.logging,java.management,java.naming,java.prefs,java.rmi,java.security.jgss,java.security.sasl,java.sql,java.sql.rowset,java.transaction.xa,java.xml,jdk.crypto.ec,jdk.unsupported,jdk.zipfs --strip-debug --no-header-files --no-man-pages --compress=2 --output dist\XuVisionStudio_JSP_release\runtime
csc /nologo /codepage:65001 /target:exe /platform:anycpu /optimize+ /win32icon:app.ico /out:dist\XuVisionStudio_JSP.exe versions\v10_jsp_mvc\launcher\XuJspLauncher.cs
# 产物：dist\XuVisionStudio_JSP.exe（322560 字节）+ dist\XuVisionStudio_JSP_release\ + dist\XuVisionStudio_JSP.zip（约 45.2 MB / 43.1 MiB）
```

## 6. 单文件与零依赖验证

```powershell
# 1) 启动发布版（只启服务不开浏览器），等待健康检查 200
Start-Process dist\XuVisionStudio_JSP.exe -ArgumentList '--no-browser','--port','18080'
Invoke-WebRequest http://127.0.0.1:18080/XuVisionStudio/api/health -UseBasicParsing
# 2) 真实 HTTP 往返（build.ps1 已自动执行并写入 build.log）
#    GET  /                       -> 200，含“光影工坊”
#    POST /api/upload (multipart) -> id=fe62f0bd5cc0445d
#    POST /api/preview            -> JPEG 32461 字节
#    POST /api/export jpg/png     -> 54861 / 683112 字节
#    POST /api/export tif bit16   -> 5760152 字节
#    POST /api/export cube        -> 970388 字节，LUT_3D_SIZE 33
#    POST /api/preset 往返        -> 保存/列表/取回/删除全部成功
# 3) 启动器无界面自检
dist\XuVisionStudio_JSP.exe --self-test versions\v10_jsp_mvc\webapp\data\demo.png selftest.jpg
dist\XuVisionStudio_JSP.exe --self-test versions\v10_jsp_mvc\webapp\data\demo.png selftest16.tif --16bit
dist\XuVisionStudio_JSP.exe --lut-test selftest.cube
dist\XuVisionStudio_JSP.exe --server-test
# 4) 汇总检查
python shared\scripts\verify_all.py
```

- 把 EXE 单独复制到一台没有安装运行时/编译器的 Windows 10/11 x64 机器（或全新虚拟机），双击运行，能打开图片、调整、导出即通过。
- 用依赖查看工具检查：只应出现系统 DLL，不应出现本语言运行时或第三方 DLL（走释放路线的版本除外，且只释放到 EXE 同级的新文件夹）。
- 无界面自检：执行 --self-test 输入 输出，程序完成一次完整管线并输出 SELF_TEST_OK；--lut-test 输出 .cube。

## 7. 使用指南与快捷键

1. 点击“打开图片”或把文件拖入窗口；可一次选择多张，胶片条会显示缩略图。
2. 在左侧选择页签：快速调影调、胶片页挑胶片/相纸、明暗页调曲线、颜色页调 HSL、细节页锐化降噪、特效页加风格、视觉页跑算法、预设页套用风格。
3. 右侧直方图实时显示 RGB 与亮度分布；曲线编辑器支持 RGB/红/绿/蓝四通道，左键拖动、空白处点击新增点、右键删除点。
4. 按反斜杠开启前后对比分屏；按 W 进入白平衡吸管，点击画面中性灰区域即可校正。
5. 按 Ctrl+E 导出；在导出对话框中可设置 16 位 TIFF、尺寸、水印与 33³ .cube LUT。
6. 按 Ctrl+B 打开批处理，可对整组照片套用当前调整或任意预设。
7. 设置与预设自动保存；下次启动恢复主题、窗口、最近文件与导出参数。

| Key                        | 功能           |
|----------------------------|--------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | 打开 / 保存 / 导出 |
| `Ctrl+B`                   | 批处理          |
| `Ctrl+Z / Ctrl+Y`          | 撤销 / 重做      |
| `Ctrl+0 / Ctrl+1`          | 适应窗口 / 100%  |
| `Ctrl++ / Ctrl+-`          | 放大 / 缩小      |
| `\`                        | 前后对比         |
| `W / F`                    | 白平衡吸管 / 人脸定位 |
| `← / →`                    | 上一张 / 下一张    |
| `F11 / Ctrl+,`             | 全屏 / 首选项     |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | 复制设置 / 粘贴设置  |

## 8. 配置、预设与日志

- 会话数据：<catalina.base>/XuVisionStudioJsp/sessions/<sessionId>/ 下的 uploads、exports、presets；30 分钟无操作随会话回收。
- 默认端口 18080；启动器会检测占用并自动顺延，也可用 --port 指定。
- 主题、预览长边、撤销层数保存在服务端会话与浏览器 localStorage 两份。
- 设置项：8 套主题、预览长边 320–3200、撤销层数 10–500、玻璃透明度、导出默认参数。
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log；Tomcat 自身日志在 <catalina.base>/logs。
- 内置 8 个预设不可删除；用户预设以 JSON 存在会话目录，含 author=徐某。

## 9. 故障排查

- RAW 打不开：先尝试完整解码；失败则扫描内嵌最大 JPEG；仍失败请确认文件未损坏，或先用相机厂商软件导出 DNG/TIFF。
- 玻璃不模糊：系统“设置 → 个性化 → 颜色 → 透明效果”需开启；远程桌面/部分虚拟机不支持 DWM 模糊，此时仍保持透明。
- TIFF 打不开：导出的是标准无压缩 RGB TIFF；若某些软件不识别，请改用 PNG。
- 导出很慢：全尺寸是逐像素 CPU 算法，24MP 十余秒属正常；可先用缩小预览调参再导出。
- 界面文字发虚：保持 Windows 显示缩放 100%–150%；程序支持高 DPI。

## 10. 许可与第三方

本项目以 GPL-3.0-or-later 发布；第三方组件（Qt、LibRaw 等）按其各自许可分发。胶片/相纸名称仅用于描述外观风格，商标归各自权利人。作者署名：徐某。

## 11. 目录结构

```text
versions/v10_jsp_mvc/
  build.ps1                  一键构建与验证脚本（实测入口）
  docs_config.json           七语文档配置
  docs/assets/main.png       真实浏览器截图
  docs/assets/arch.png       MVC 架构图
  src/model/xuvision/        模型层：XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuLog/XuSessionStore
  src/controller/xuvision/web/ 控制器：XuApiServlet、XuSelfTest
  webapp/                    标准 WAR 根
    index.jsp                JSP 视图（JSTL/EL 渲染 10 页签骨架）
    css/styles.css           8 套主题与三栏布局
    js/app.js                前端交互（逐行中文注释）
    WEB-INF/web.xml          Servlet 映射与会话配置
    WEB-INF/lib/jstl-1.2.jar JSTL 标签库
    WEB-INF/classes/         编译产物
    data/demo.png            演示图
  launcher/XuJspLauncher.cs  C# 原生启动器
  launcher/screenshot.py     Playwright 截图脚本（本机 Edge）
  launcher/make_arch_v10.py  MVC 架构图生成脚本
dist/XuVisionStudio_JSP.exe 单文件启动器（带 app.ico）
dist/XuVisionStudio_JSP_release/ runtime + tomcat9 + lib/classes + war
dist/XuVisionStudio_JSP.zip  完整可部署包
```

## 12. 本版说明

本版严格 MVC：Model 复用 Java 引擎（XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuLog，逐行中文注释）并新增
XuSessionStore；View 是 index.jsp + JSTL/EL + app.js + styles.css；Controller 是 XuApiServlet 与 XuSelfTest。功能与桌面版一致：15
胶片 + 7 相纸、全部参数、曲线、特效 0..13、视觉工具、水印、几何、导出 JPG/PNG/BMP/TIFF(8/16 位)/33³ .cube、预设、撤销、8
主题、快捷键、拖放、对比、缩放平移、吸管、直方图与 RGB/R/G/B 曲线。诚实限制：标准 EXIF 字段未解析（ImageIO 不提供）；RAW 依赖内嵌
JPEG 兜底；截图由 Playwright 驱动本机 Edge 生成；Tomcat 版本为 9.0.98。

---

**可执行文件**: XuVisionStudio_JSP.exe