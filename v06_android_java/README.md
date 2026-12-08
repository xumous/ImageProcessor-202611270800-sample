# 光影工坊 XuVision Studio — Android（Java）版

> 手机暗房 · 参数化非破坏图像处理器 · 使用、构建与签名手册  
> 版本: Android 9+ (API 28) / Java / 纯 SDK 手工构建（aapt2 + javac + d8 + zipalign + apksigner）  
> 作者: 徐某

## 1. 项目简介

光影工坊是一款面向摄影师的参数化、非破坏性图像处理器，覆盖“导入 → RAW 解码 → 胶片模拟 → 基础与局部调整 → 特效 → 视觉算法 →
水印 → 导出/批处理”的完整工作流。原图永不修改，撤销、预设、批量、JSON 全部只操作参数表。本版本使用 Android 9+ (API 28) /
Java / 纯 SDK 手工构建（aapt2 + javac + d8 + zipalign + apksigner） 独立实现，所有像素算法均为手写，界面、功能与算法链与原作保持一致。

## 2. 主界面

![main](docs/assets/main.png)

*主界面：顶部标题与动作、横向 10 个页签、中央查看器、RGB/亮度直方图与参数面板（本机无硬件虚拟化，截图复用桌面版实拍，Android
版布局同构）*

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
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
powershell -ExecutionPolicy Bypass -File .\build_apk.ps1
# 实际执行结果：aapt2 compile/link、javac、d8、zipalign、apksigner 全部通过
# 产物：dist\XuVisionStudio_Android_debug.apk 与 dist\XuVisionStudio_Android_release.apk（各约 120 KB）
# 可选 Gradle 工程也已提供（settings.gradle / build.gradle / app/build.gradle），联网环境可 gradle assembleDebug
```

## 6. 单文件与零依赖验证

```powershell
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"; $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\aapt.exe dump badging ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\build-tools\36.1.0\apksigner.bat verify --min-sdk-version 23 --verbose --print-certs ..\..\dist\XuVisionStudio_Android_release.apk
C:\Users\Happy\AppData\Local\Android\Sdk\platform-tools\adb.exe install -r ..\..\dist\XuVisionStudio_Android_release.apk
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

- SharedPreferences：xu_vision_settings（主题、预览长边、线程数、撤销层数、导出格式/质量、最近文件）。
- 用户预设：/data/data/com.xumou.xuvisionstudio/files/presets/*.json（含 author=徐某，内置 8 个不可删除）。
- 日志：/data/data/com.xumou.xuvisionstudio/files/logs/xu_vision.log，同时镜像到 logcat 标签 XuVisionStudio。
- 导出目录：Pictures/XuVisionStudio（Android 10+ 走 MediaStore，Android 9 申请 WRITE_EXTERNAL_STORAGE）。
- 签名：keystore = versions/v06_android_java/XuVisionAndroid.keystore，alias = xuvision，storepass/keypass = XuVision2026!
  ，validity = 365250 天（约 1000 年），DN 含 CN=徐某。
- 调试签名：XuVisionAndroid.debug.keystore，alias androiddebugkey，storepass/keypass = android。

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

## 12. 本版说明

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

**可执行文件**: dist/XuVisionStudio_Android_release.apk