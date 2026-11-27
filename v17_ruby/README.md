# 光影工坊 XuVision Studio — Ruby 3.3 / 本地 Web UI 版

> 单目录桌面版专业图像处理器 · 使用、构建与发布手册  
> 版本: Ruby 3.3.6 (RubyInstaller) / 本地 HTTP 服务 / GDI+ (fiddle) / C# 启动器 (csc)  
> 作者: 徐某

## 1. 项目简介

光影工坊是一款面向摄影师的参数化、非破坏性图像处理器，覆盖“导入 → RAW 解码 → 胶片模拟 → 基础与局部调整 → 特效 → 视觉算法 →
水印 → 导出/批处理”的完整工作流。原图永不修改，撤销、预设、批量、JSON 全部只操作参数表。本版本使用 Ruby 3.3.6 (
RubyInstaller) / 本地 HTTP 服务 / GDI+ (fiddle) / C# 启动器 (csc) 独立实现，所有像素算法均为手写，界面、功能与算法链与原作保持一致。

## 2. 主界面

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线、底部状态栏（Ruby 服务 + 本地 Web UI）*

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
# 1) 安装 Ruby 3.3（只需一次；RubyInstaller 静默安装到 C:\ruby33）
Start-Process -FilePath .\rubyinstaller-3.3.6-1-x64.exe -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/DIR="C:\ruby33"' -Wait
C:\ruby33\bin\ruby.exe -v
# 2) 构建：复制 Ruby 运行时 + 源码 + 图标，再用 csc 编译启动器
cd versions\v17_ruby
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
# 输出：dist\XuVisionStudio_Ruby.exe（311,808 字节）与 dist\XuVisionStudio_Ruby_release\（约 39.4 MB）
# Ruby 代码无需编译；启动器由 C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe 编译。
```

## 6. 单文件与零依赖验证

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

## 12. 本版说明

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

**可执行文件**: XuVisionStudio_Ruby.exe