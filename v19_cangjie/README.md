# 光影工坊 XuVision Studio — 仓颉（Cangjie）版

> 仓颉语言独立实现的专业图像处理器 · 使用、构建与发布手册  
> 版本: 仓颉 1.2.1 (cjnative) + std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件  
> 作者: 徐某

## 1. 项目简介

光影工坊是一款面向摄影师的参数化、非破坏性图像处理器，覆盖“导入 → RAW 解码 → 胶片模拟 → 基础与局部调整 → 特效 → 视觉算法 →
水印 → 导出/批处理”的完整工作流。原图永不修改，撤销、预设、批量、JSON 全部只操作参数表。本版本使用 仓颉 1.2.1 (cjnative) +
std.net/std.fs/std.posix + Win32 GDI+ FFI + 静态单文件 独立实现，所有像素算法均为手写，界面、功能与算法链与原作保持一致。

## 2. 主界面

![main](docs/assets/main.png)

*主界面：菜单与工具栏、左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与 RGB 曲线、底部状态栏*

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

## 6. 单文件与零依赖验证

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

- 设置：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json（主题、玻璃透明度、预览长边、线程数、撤销层数、导出参数、最近文件）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json，另有 index.txt 保存预设名索引（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/导出/RAW 兜底/自检/请求失败都会追加）
- 界面服务默认端口 18119，被占用时自动顺延到 18119..18130；--port 可指定，--no-browser 禁止自动打开浏览器。
- 全部参数写入同一份 XuParams 快照：撤销/重做、预设、批量、导出只操作参数表，原图永不被修改。
- 胶片与相纸资料编译进 EXE，数值与 shared/data/films.json 一致；内置 8 个预设与 shared/data/presets.json 一致。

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

## 12. 本版说明

本版采用路线 B：仓颉标准库 std.net 启动本地 HTTP 服务，浏览器承载界面，算法与状态全部在仓颉里。图像编解码与文字水印通过
foreign func 调用 Win32 GDI+（JPG/PNG/BMP/GIF/TIF/ICO）；TGA、PNM 为仓颉自解码，RAW 采用扫描最大内嵌 JPEG 预览的兜底方案，WEBP
无解码器（会明确报错）。16 位 TIFF 与 ICO 为手写写出。构建使用 cjc -O2 --static，已实测在干净 PATH 下独立运行。界面覆盖 10
页签、全部参数、15 胶片 + 7 相纸、RGB/通道曲线、直方图、特效 0..13、视觉工具、水印、几何、JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³
.cube、预设、撤销重做、8 套主题、快捷键、拖放/上传、批量、EXIF 与日志。诚实限制：浏览器界面而非自绘 Win32 窗口；目录枚举借用
PowerShell（仓颉 1.2.1 std.fs 无 readDir）；线程数设置仅持久化，渲染仍单线程；预览渲染为同步阻塞。--self-test、--16bit、--lut-test
与 HTTP 导出/批处理均已实跑并通过，截图与架构图见 docs/assets。

---

**可执行文件**: XuVisionStudio_Cangjie.exe