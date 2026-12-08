# 光影工坊 XuVision Studio — PHP 8 / GD 版

> 单文件启动器 + 同级运行时 · 使用、构建与发布手册  
> 版本: PHP 8.3.37 (NTS x64) / GD / 手写逐像素算法 / Win32 C 启动器  
> 作者: 徐某

## 1. 项目简介

光影工坊是一款面向摄影师的参数化、非破坏性图像处理器，覆盖“导入 → RAW 解码 → 胶片模拟 → 基础与局部调整 → 特效 → 视觉算法 →
水印 → 导出/批处理”的完整工作流。原图永不修改，撤销、预设、批量、JSON 全部只操作参数表。本版本使用 PHP 8.3.37 (NTS x64) / GD /
手写逐像素算法 / Win32 C 启动器 独立实现，所有像素算法均为手写，界面、功能与算法链与原作保持一致。

## 2. 主界面

![main](docs/assets/main.png)

*主界面：左侧 10 个参数页签、中央查看器与胶片条、右侧直方图与曲线（浏览器实测截图）*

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
# 1) 下载 PHP 8.3.37 x64 便携版（NTS），只解压到 dist 运行时目录
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$ver='8.3.37'
$root='C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite'
Invoke-WebRequest "https://windows.php.net/downloads/releases/php-$ver-nts-Win32-vs16-x64.zip" -OutFile "$root\versions\v15_php\php-$ver.zip"
New-Item -ItemType Directory -Force "$root\dist\XuVisionStudio_PHP_runtime\php" | Out-Null
Expand-Archive "$root\versions\v15_php\php-$ver.zip" -DestinationPath "$root\dist\XuVisionStudio_PHP_runtime\php" -Force
# 2) 生成 php.ini 并启用 GD / exif / mbstring / fileinfo / zip / opcache(JIT)
$php='$root\dist\XuVisionStudio_PHP_runtime\php'
Copy-Item "$php\php.ini-development" "$php\php.ini" -Force
$t=Get-Content "$php\php.ini" -Raw
$t=$t.Replace(';extension_dir = "./"','extension_dir = "ext"')
foreach($e in 'gd','mbstring','exif','fileinfo','zip','opcache'){ $t=$t -replace "(?m)^;$e\s*(;.*)?$","$e" }
$t += "`r`ndate.timezone=Asia/Shanghai`r`nupload_max_filesize=64M`r`npost_max_size=66M`r`nmemory_limit=768M`r`nmax_execution_time=300`r`ndisplay_errors=Off`r`nlog_errors=On`r`nzend_extension=opcache`r`nopcache.enable=1`r`nopcache.enable_cli=1`r`nopcache.jit=tracing`r`nopcache.jit_buffer_size=256M`r`n"
Set-Content "$php\php.ini" $t -Encoding UTF8
& "$php\php.exe" -m | Select-String 'gd|mbstring|zip|Zend OPcache'
# 3) 同步 Web 应用到运行时目录
robocopy "$root\versions\v15_php\app" "$root\dist\XuVisionStudio_PHP_runtime\app" /E /NFL /NDL /NJH /NJS /NC /NS
# 4) 编译单文件启动器（Strawberry gcc 4.9.2，-municode 支持 wWinMain）
cd "$root\versions\v15_php"
windres launcher\xu_launcher.rc -O coff -o launcher\xu_launcher_res.o
gcc -O2 -mwindows -municode -static -std=gnu99 -o "$root\dist\XuVisionStudio_PHP.exe" launcher\xu_launcher.c launcher\xu_launcher_res.o -lws2_32 -lshell32 -luser32 -lgdi32
# 输出：XuVisionStudio_PHP.exe（约 364 KB）+ XuVisionStudio_PHP_runtime/（PHP + app）
```

## 6. 单文件与零依赖验证

```powershell
$php='C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite\dist\XuVisionStudio_PHP_runtime\php\php.exe'
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php.jpg
& $php versions\v15_php\app\selftest.php --self-test versions\v15_php\sample.png versions\v15_php\selftest_php16.tif --16bit
& $php versions\v15_php\app\selftest.php --lut-test versions\v15_php\selftest_look.cube
Get-Item versions\v15_php\selftest_php.jpg,versions\v15_php\selftest_php16.tif,versions\v15_php\selftest_look.cube | Select-Object Name,Length
# 启动器实测：Start-Process .\dist\XuVisionStudio_PHP.exe -ArgumentList '--no-browser','--port=8793'
# 然后 curl http://127.0.0.1:8793/api.php?action=health 应返回 gd=true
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

- 释放路线：把 dist\XuVisionStudio_PHP.exe 与同级 dist\XuVisionStudio_PHP_runtime\ 整个复制走；只在 EXE 同级读写，绝不写系统目录。
- 零依赖验证：在未安装 PHP 的 Windows 10/11 x64 上双击 EXE，启动器自带 PHP 运行时并打开浏览器；也可运行 selftest.php 看到
  SELF_TEST_OK。
- 上传图片：dist\XuVisionStudio_PHP_runtime\app\data\uploads\（只写 EXE 同级目录）
- 用户预设：dist\XuVisionStudio_PHP_runtime\app\data\presets\user_presets.json（author=徐某）
- 批量输出：dist\XuVisionStudio_PHP_runtime\app\data\exports\；打包 ZIP 由手写 store 模式生成
- 服务日志：dist\XuVisionStudio_PHP_runtime\logs\server.log；API 错误：...\logs\api_error.log
- 浏览器设置、主题、最近文件、本地预设副本：localStorage（xu_settings / xu_recent / xu_local_presets）
- PHP 的 8 套主题、预览长边、撤销层数、玻璃透明度均在浏览器 localStorage；不在系统目录写入任何文件。
- 运行时目录自带 php.ini（已启用 gd/exif/mbstring/fileinfo/zip/opcache-JIT）与全部 PHP 源码。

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
v15_php/
├─ app/                     Web 应用（由 php -S 托管）
│  ├─ index.html            10 页签工作台、查看器、直方图、曲线、弹窗
│  ├─ styles.css            8 套主题与玻璃质感
│  ├─ app.js                参数控件、撤销/预设/批处理/快捷键
│  ├─ api.php               上传/处理/导出/预设/批处理/健康接口
│  ├─ xu_core.php           数学、参数、曲线、胶片、全部像素算法、几何、水印、直方图
│  ├─ xu_io.php             JPG/PNG/BMP/TIFF(8/16)/ICO 读写、RAW 内嵌 JPEG、TIFF 解码
│  ├─ xu_engine.php         渲染流水线、预览、33³ .cube 烘焙
│  ├─ presets.php           8 个内置预设 + 用户预设 JSON
│  ├─ selftest.php          --self-test / --lut-test 无界面自检
│  └─ data/                 demo.jpg、uploads/、presets/、exports/
├─ launcher/                 Win32 C 启动器与资源脚本
├─ docs/assets/             main.png（浏览器实测）、arch.png
├─ sample.png               自检样例（1200×800）
└─ README*.md/.docx/.ppt(x)  7 语言文档
dist/
├─ XuVisionStudio_PHP.exe            单文件启动器（约 364 KB，静态链接）
└─ XuVisionStudio_PHP_runtime/       同级运行时
   ├─ php/                           PHP 8.3.37 x64 便携版 + php.ini
   ├─ app/                           本版 Web 应用与 data
   └─ logs/                          server.log / api_error.log
```

## 12. 本版说明

本版使用 PHP 8.3.37（NTS x64）+ GD 独立实现，所有像素算法（15 款胶片与 7 款相纸、白平衡、曝光、亮度对比、高光阴影、黑白场/伽马/单调三次曲线、饱和度/自然饱和度/色相、HSL
八色区、三色调平衡、分离色调、去雾、清晰度、纹理、锐化、双边降噪、暗角、13 种特效、CV 工具、人脸定位、颗粒、水印、5 种色彩空间、BMP/TIFF
8/16 位手写编码、33³ .cube）均为手写循环。预览与导出共用同一条流水线；预览默认长边 900，能在数秒内反馈。启动器为 372,411 字节的
32 位静态 Win32 EXE，带图标，常驻小窗口并提供“打开浏览器 / 打开数据目录 / 退出”，退出时会终止 PHP 子进程。实测：selftest 8 位
JPG 约 10–13 秒输出 187 KB；16 位 TIFF 5,760,152 字节并被 System.Drawing 识别为 Format48bppRgb；.cube 35,941 行 /
1,006,329 字节；启动器 health 返回 gd=true；浏览器自动化验证 10 个页签、胶片切换、曲线、预设、撤销、对比、吸管、导出下载
demo_kodak_portra_400.jpg，控制台零错误。限制：PHP 全尺寸逐像素处理较慢（24MP 约数十秒）；RAW 仅提取内嵌最大 JPEG 预览；TIFF
读取支持未压缩/PackBits 基线格式；GIF 取首帧；不写入 ICC 配置文件；水印字体只读系统字体；PHP 内置服务器为单线程。

---

**可执行文件**: XuVisionStudio_PHP.exe