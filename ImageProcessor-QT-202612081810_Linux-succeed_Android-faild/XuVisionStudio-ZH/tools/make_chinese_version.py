#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
生成中文版源码副本：
  * 复制整个工程到 XuVisionStudio-ZH
  * 把类名/函数名/成员名/参数名替换成中文
  * 在 .h/.cpp 顶部注入中文关键字宏，并把 C++ 关键字、基本类型替换成中文
  * 只处理代码区，绝不改字符串和注释
本脚本由 v1（英文标识符版）生成 v2（中文标识符版），方便两份代码保持同步。
"""
import os
import re
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = ROOT
DST = os.path.join(os.path.dirname(ROOT), "XuVisionStudio-ZH")

# ---------------------------------------------------------------------------
# 标识符翻译表（只列我们自己的符号，Qt API 一律不动）
# ---------------------------------------------------------------------------
RENAME = {
    # 类
    "XuViewer": "影像查看器",
    "XuHistogramWidget": "直方图控件",
    "XuCurveEditor": "曲线编辑器",
    "XuSectionBox": "玻璃分组框",
    "XuFilmstrip": "胶片条控件",
    "XuEngine": "渲染引擎",
    "XuParams": "参数集合",
    "XuFilmProfile": "胶片资料",
    "XuPrintProfile": "相纸资料",
    "XuFaceFinder": "人脸定位器",
    "XuFaceResult": "人脸检测结果",
    "XuMainWindow": "主窗口",
    "XuSliderRow": "滑块行组件",
    "XuRenderResult": "渲染结果",
    "XuHistogramData": "直方图数据",
    "XuExifInfo": "拍摄信息",
    "XuBatchJob": "批量任务",
    "XuBatchProgress": "批量进度",
    "XuBatchRunner": "批量执行器",
    "XuTheme": "界面主题",
    "XuPreset": "风格预设",
    "XuCurveSet": "曲线组",
    "XuCurvePoints": "曲线点集",
    "XuHslBand": "色区参数",
    "XuExportOptions": "导出选项",
    "XuTimer": "计时器",
    # 自由函数
    "xuApplyFilm": "应用胶片",
    "xuFindFilm": "查找胶片",
    "xuFindPrint": "查找相纸",
    "xuFilmProfiles": "胶片资料列表",
    "xuPrintProfiles": "相纸资料列表",
    "xuFilmAutoExposureEv": "胶片自动测光",
    "xuApplyGeometry": "应用几何变换",
    "xuApplyAdjustments": "应用明暗调整",
    "xuApplyEffects": "应用特效",
    "xuApplyCvTools": "应用视觉工具",
    "xuApplyWatermark": "应用水印",
    "xuLoadImage": "载入图像",
    "xuSaveImage": "保存图像",
    "xuWriteTiff": "写入TIFF",
    "xuBuildExportPath": "构建导出路径",
    "xuExtractEmbeddedPreview": "提取内嵌预览",
    "xuMakeThumbnail": "生成缩略图",
    "xuOpenFileFilter": "打开文件过滤器",
    "xuSaveFileFilter": "保存文件过滤器",
    "xuIsRawExtension": "是否RAW扩展名",
    "xuReadExif": "读取拍摄信息",
    "xuSettings": "全局设置",
    "xuSettingInt": "读取整数设置",
    "xuSettingBool": "读取布尔设置",
    "xuSettingString": "读取字符串设置",
    "xuSetSetting": "写入设置",
    "xuRecentFiles": "最近文件",
    "xuAddRecentFile": "添加最近文件",
    "xuClearRecentFiles": "清空最近文件",
    "xuPresetDirectory": "预设目录",
    "xuBuiltinPresets": "内置预设列表",
    "xuAllPresets": "全部预设列表",
    "xuPresetNames": "预设名称列表",
    "xuPresetByName": "按名称取预设",
    "xuSavePreset": "保存预设",
    "xuDeletePreset": "删除预设",
    "xuExportPresetFile": "导出预设文件",
    "xuImportPresetFile": "导入预设文件",
    "xuThemes": "界面主题列表",
    "xuThemeAt": "取界面主题",
    "xuBuildStyleSheet": "构建样式表",
    "xuCssColor": "样式颜色",
    "xuMakeSliderRow": "创建滑块行",
    "xuMakeComboRow": "创建下拉行",
    "xuMakeSwitchRow": "创建开关行",
    "xuMakeColorRow": "创建颜色行",
    "xuMakeButton": "创建按钮",
    "xuMakeTitle": "创建标题",
    "xuMakeScrollPanel": "创建滚动面板",
    "xuShowAboutDialog": "显示关于对话框",
    "xuShowSettingsDialog": "显示设置对话框",
    "xuShowExportDialog": "显示导出对话框",
    "xuShowWatermarkDialog": "显示水印对话框",
    "xuShowResizeDialog": "显示缩放对话框",
    "xuShowBatchDialog": "显示批处理对话框",
    "xuLog": "写日志",
    "xuClamp": "钳制",
    "xuClampInt": "钳制整数",
    "xuLerp": "线性插值",
    "xuSmoothStep": "平滑阶梯",
    "xuUnitToByte": "单位转字节",
    "xuByteToUnit": "字节转单位",
    "xuSrgbToLinear": "sRGB转线性",
    "xuLinearToSrgb": "线性转sRGB",
    "xuKelvinToRgb": "色温转颜色",
    "xuRgbToHsv": "RGB转HSV",
    "xuHsvToRgb": "HSV转RGB",
    "xuParallelRows": "并行按行",
    "xuParallelFor": "并行循环",
    "xuHardwareThreads": "硬件线程数",
    "xuToArgb32": "转ARGB32",
    "xuCheckerboard": "棋盘格",
    "xuNormalizeCurve": "规范化曲线",
    "xuSampleCurve": "采样曲线",
    "xuBuildCurveLut": "构建曲线查找表",
    # 关键方法（不碰 Qt 虚函数/事件）
    "setImage": "设置图像",
    "setOriginal": "设置原图",
    "setSplitEnabled": "设置对比开关",
    "setSplitPosition": "设置对比位置",
    "setFaces": "设置人脸框",
    "setCropOverlay": "设置裁剪遮罩",
    "setCheckerboard": "设置棋盘格",
    "setMessage": "设置提示",
    "fitToWindow": "适应窗口",
    "setZoom": "设置缩放",
    "zoomIn": "放大",
    "zoomOut": "缩小",
    "resetView": "重置视图",
    "isFit": "是否适应",
    "imageTargetRect": "图像目标矩形",
    "widgetToImage": "控件转图像坐标",
    "setShowClipping": "设置剪切提示",
    "setCurveSet": "设置曲线",
    "curveSet": "取曲线",
    "setChannel": "设置通道",
    "activePoints": "当前通道点集",
    "plotRect": "绘图区域",
    "toWidget": "转控件坐标",
    "toUnit": "转单位坐标",
    "contentLayout": "内容布局",
    "setCollapsed": "设置折叠",
    "isCollapsed": "是否折叠",
    "setThumbnails": "设置缩略图",
    "setCurrentIndexSafe": "安全设置当前项",
    "setSource": "设置源图",
    "hasSource": "是否有源图",
    "render": "渲染",
    "reset": "恢复默认",
    "source": "源图",
    "curve": "曲线",
    "grain": "颗粒",
    "paper": "相纸",
    "film": "胶片",
    "quality": "质量",
    "directory": "目录",
    "pattern": "模板",
    "files": "文件集合",
    "renderPipeline": "渲染流水线",
    "clearCache": "清空缓存",
    "equals": "是否相同",
    "toBytes": "转二进制",
    "fromBytes": "读二进制",
    "buildUi": "构建界面",
    "buildTitleMenus": "构建标题菜单",
    "buildPanels": "构建参数面板",
    "buildImportPanel": "构建导入面板",
    "buildQuickPanel": "构建快速面板",
    "buildFilmPanel": "构建胶片面板",
    "buildTonePanel": "构建明暗面板",
    "buildColorPanel": "构建颜色面板",
    "buildDetailPanel": "构建细节面板",
    "buildEffectsPanel": "构建特效面板",
    "buildGeometryPanel": "构建几何面板",
    "buildCvPanel": "构建视觉面板",
    "buildPresetPanel": "构建预设面板",
    "buildRightPanel": "构建右侧面板",
    "openFileDialog": "打开文件对话框",
    "openFolderDialog": "打开文件夹对话框",
    "openPath": "打开路径",
    "openIndex": "打开索引",
    "pasteFromClipboard": "从剪贴板粘贴",
    "appendFiles": "追加文件",
    "refreshFilmstrip": "刷新胶片条",
    "updateInfo": "更新信息",
    "scheduleRender": "安排渲染",
    "startRenderNow": "立即渲染",
    "startFullRender": "全尺寸渲染",
    "displayResult": "显示渲染结果",
    "updateHistogram": "更新直方图",
    "recordUndo": "记录撤销点",
    "pushUndo": "压入撤销栈",
    "applyParams": "应用参数",
    "markChanged": "标记已修改",
    "resetAll": "重置全部",
    "quickExport": "快速导出",
    "saveImageDialog": "保存图像对话框",
    "exportToFile": "导出到文件",
    "showBatchDialog": "显示批处理窗口",
    "applyTheme": "应用主题",
    "applyPreviewSettings": "应用预览设置",
    "detectFaces": "检测人脸",
    "pickWhiteBalance": "拾取白平衡",
    "autoWhiteBalance": "自动白平衡",
    "autoExposure": "自动曝光",
    "toggleCompare": "切换前后对比",
    "applyPresetByName": "按名称应用预设",
    "saveCurrentPreset": "保存当前预设",
    "copySettings": "复制设置",
    "pasteSettings": "粘贴设置",
    "updateTitle": "更新标题",
    "showMessage": "显示状态消息",
    "exportExternal": "外部导出",
    "openExternal": "外部打开",
    "applyPresetExternal": "外部应用预设",
    # 成员变量
    "m_params": "m_参数",
    "m_clipboardParams": "m_剪贴板参数",
    "m_hasClipboard": "m_有剪贴板",
    "m_undoStack": "m_撤销栈",
    "m_redoStack": "m_重做栈",
    "m_historyAnchor": "m_历史锚点",
    "m_undoTimer": "m_撤销计时",
    "m_files": "m_文件列表",
    "m_currentIndex": "m_当前序号",
    "m_currentPath": "m_当前路径",
    "m_originalPreview": "m_原图预览",
    "m_exif": "m_拍摄信息",
    "m_faces": "m_人脸框",
    "m_wbPicking": "m_白平衡取色中",
    "m_compare": "m_前后对比",
    "m_themeIndex": "m_主题序号",
    "m_glassOpacity": "m_玻璃不透明度",
    "m_blurEnabled": "m_模糊启用",
    "m_previewEdge": "m_预览长边",
    "m_maxUndo": "m_最大撤销",
    "m_renderTimer": "m_渲染防抖定时器",
    "m_renderWatcher": "m_渲染监视器",
    "m_rendering": "m_渲染中",
    "m_pendingRender": "m_待渲染",
    "m_renderGeneration": "m_渲染代次",
    "m_activeGeneration": "m_活动代次",
    "m_loading": "m_载入中",
    "m_engine": "m_引擎",
    "m_viewer": "m_查看器",
    "m_histogram": "m_直方图",
    "m_curve": "m_曲线",
    "m_filmstrip": "m_胶片条",
    "m_image": "m_图像",
    "m_original": "m_原图",
    "m_showOriginal": "m_显示原图",
    "m_splitEnabled": "m_对比启用",
    "m_split": "m_对比位置",
    "m_cropEnabled": "m_裁剪启用",
    "m_cropRect": "m_裁剪矩形",
    "m_checker": "m_棋盘格",
    "m_message": "m_提示文字",
    "m_zoom": "m_缩放",
    "m_fit": "m_适应",
    "m_offset": "m_偏移",
    "m_panning": "m_拖动中",
    "m_lastMouse": "m_上次鼠标",
    "m_source": "m_源图",
    "m_cachePreview": "m_预览缓存",
    "m_cacheFull": "m_全尺寸缓存",
    "m_previewKey": "m_预览缓存键",
    "m_fullKey": "m_全尺寸缓存键",
    "m_mutex": "m_互斥锁",
    "m_data": "m_数据",
    "m_showClipping": "m_显示剪切",
    "m_curve": "m_曲线",
    "m_channel": "m_通道",
    "m_dragIndex": "m_拖动索引",
    "m_titleLabel": "m_标题标签",
    "m_content": "m_内容容器",
    "m_contentLayout": "m_内容布局",
    "m_collapsed": "m_折叠",
    # 参数表字段（只挑不会与 Qt API 冲突的）
    "quarterTurns": "四分之一转",
    "straighten": "校正角度",
    "flipH": "水平翻转",
    "flipV": "垂直翻转",
    "cropEnabled": "裁剪启用",
    "cropX": "裁剪左",
    "cropY": "裁剪上",
    "cropW": "裁剪宽",
    "cropH": "裁剪高",
    "resizeEnabled": "缩放启用",
    "resizeWidth": "缩放宽",
    "resizeHeight": "缩放高",
    "resizeKeepAspect": "缩放保持比例",
    "colorSpace": "色彩空间",
    "temperature": "色温",
    "wbEnabled": "白平衡启用",
    "wbShiftR": "白平衡红偏移",
    "wbShiftG": "白平衡绿偏移",
    "wbShiftB": "白平衡蓝偏移",
    "exposure": "曝光",
    "contrast": "对比度",
    "highlights": "高光",
    "shadows": "阴影",
    "whites": "白色色阶",
    "blacks": "黑色色阶",
    "brightness": "亮度",
    "gamma": "伽马",
    "blackPoint": "黑场",
    "whitePoint": "白场",
    "saturation": "饱和度",
    "vibrance": "自然饱和度",
    "hueShift": "色相偏移",
    "colorBalanceShadow": "阴影颜色平衡",
    "colorBalanceMid": "中间调颜色平衡",
    "colorBalanceHigh": "高光颜色平衡",
    "splitToneEnabled": "分离色调启用",
    "splitShadowHue": "分离阴影色相",
    "splitShadowSat": "分离阴影饱和",
    "splitHighlightHue": "分离高光色相",
    "splitHighlightSat": "分离高光饱和",
    "splitBalance": "分离平衡",
    "clarity": "清晰度",
    "dehaze": "去雾",
    "texture": "纹理",
    "sharpenAmount": "锐化强度",
    "sharpenRadius": "锐化半径",
    "sharpenThreshold": "锐化阈值",
    "denoiseLuma": "亮度降噪",
    "denoiseChroma": "色彩降噪",
    "filmStock": "胶片型号",
    "filmStrength": "胶片强度",
    "filmExposure": "胶片曝光",
    "autoExposure": "自动测光",
    "printStock": "相纸型号",
    "printExposure": "放大曝光",
    "printY": "黄滤镜",
    "printM": "洋红滤镜",
    "preflash": "预闪",
    "grainEnabled": "颗粒启用",
    "grainAmount": "颗粒强度",
    "grainSize": "颗粒大小",
    "grainRoughness": "颗粒粗糙度",
    "grainColor": "彩色颗粒",
    "halationEnabled": "光晕启用",
    "halationAmount": "光晕强度",
    "halationScale": "光晕范围",
    "halationProtect": "光晕高光保护",
    "glareEnabled": "眩光启用",
    "glareAmount": "眩光强度",
    "glareThreshold": "眩光阈值",
    "diffusionEnabled": "柔光镜启用",
    "diffusionType": "柔光镜类型",
    "diffusionStrength": "柔光镜强度",
    "contrastMaskEnabled": "对比遮罩启用",
    "contrastMaskHighlights": "对比遮罩高光",
    "contrastMaskShadows": "对比遮罩阴影",
    "sceneLatitudeEnabled": "宽容度启用",
    "sceneHighRoom": "高光容纳",
    "sceneShadowRoom": "阴影容纳",
    "sceneRolloff": "宽容度过渡",
    "lensBlur": "镜头柔化",
    "edrEnabled": "动态范围扩展",
    "vignetteEnabled": "暗角启用",
    "vignetteAmount": "暗角强度",
    "vignetteMidpoint": "暗角中心",
    "vignetteFeather": "暗角羽化",
    "effectType": "特效类型",
    "effectAmount": "特效强度",
    "effectRadius": "特效半径",
    "effectAngle": "特效角度",
    "posterizeLevels": "色调分离级数",
    "thresholdValue": "阈值",
    "thresholdAdaptive": "自适应阈值",
    "sobelOverlay": "边缘叠加",
    "pixelSize": "像素块大小",
    "duotoneShadow": "双色调暗部",
    "duotoneHighlight": "双色调亮部",
    "softGlowThreshold": "柔光阈值",
    "cvEnabled": "视觉工具启用",
    "cvUseGray": "视觉先灰度",
    "grayWeightR": "灰度红权重",
    "grayWeightG": "灰度绿权重",
    "grayWeightB": "灰度蓝权重",
    "meanRadius": "均值半径",
    "cvGamma": "视觉伽马",
    "cvToneFunction": "视觉函数",
    "cvToneParam": "视觉函数参数",
    "faceDetectEnabled": "人脸检测启用",
    "faceEnhance": "人脸增强",
    "wmEnabled": "水印启用",
    "wmText": "水印文字",
    "wmFontFamily": "水印字体",
    "wmSize": "水印字号",
    "wmColor": "水印颜色",
    "wmOpacity": "水印不透明度",
    "wmPosition": "水印位置",
    "wmRotation": "水印旋转",
    "wmMargin": "水印边距",
    "wmTile": "水印平铺",
    "wmImagePath": "水印图片",
    "wmImageScale": "水印图片比例",
    "exportQuality": "导出质量",
    "exportFormat": "导出格式",
    "exportKeepMetadata": "导出保留信息",
    "exportFileNamePattern": "导出文件名模板",
    "tint": "色调",
    # 枚举值
    "XuEffectNone": "特效无",
    "XuEffectBlur": "特效模糊",
    "XuEffectMotionBlur": "特效动感模糊",
    "XuEffectRadialBlur": "特效径向模糊",
    "XuEffectPixelate": "特效像素化",
    "XuEffectPosterize": "特效色调分离",
    "XuEffectPseudoColor": "特效伪彩色",
    "XuEffectSobel": "特效边缘",
    "XuEffectThreshold": "特效二值化",
    "XuEffectEmboss": "特效浮雕",
    "XuEffectSoftGlow": "特效柔光",
    "XuEffectDuotone": "特效双色调",
    "XuEffectSketch": "特效素描",
    "XuEffectInvert": "特效反色",
    "XuEffectCount": "特效数量",
    "XuToneLog": "函数对数",
    "XuToneNegative": "函数反色",
    "XuToneContrastStretch": "函数对比拉伸",
    "XuTonePosterize": "函数色调分离",
    "XuTonePseudoColor": "函数伪彩色",
    "XuToneCount": "函数数量",
    "XuWmTopLeft": "水印左上",
    "XuWmTopCenter": "水印上中",
    "XuWmTopRight": "水印右上",
    "XuWmMiddleLeft": "水印左中",
    "XuWmCenter": "水印正中",
    "XuWmMiddleRight": "水印右中",
    "XuWmBottomLeft": "水印左下",
    "XuWmBottomCenter": "水印下中",
    "XuWmBottomRight": "水印右下",
    "XuWmTiled": "水印平铺位",
    "XU_HSL_BANDS": "色区数量",
    # 主题键常量
    "Theme": "主题",
    "BlurEnabled": "模糊启用键",
    "GlassOpacity": "玻璃透明度键",
    "LeftWidth": "左栏宽度",
    "RightWidth": "右栏宽度",
    "FilmstripVisible": "胶片条可见",
    "Language": "语言",
    "WindowGeometry": "窗口几何",
    "PreviewEdge": "预览长边键",
    "Threads": "线程数",
    "MaxUndo": "最大撤销键",
    "ExportDir": "导出目录",
    "ExportPattern": "导出模板",
    "RecentFiles": "最近文件键",
    "LastDir": "上次目录",
    "AutoExposure": "自动曝光键",
    "ShowClipping": "显示剪切键",
    "CheckerSize": "棋盘格大小",
}

# 只在 .cpp/.h 代码区替换的关键字和基本类型
KEYWORDS = {
    "auto": "自动", "bool": "布尔", "break": "中断", "case": "情况",
    "catch": "捕获", "char": "字符", "class": "类", "const": "常量",
    "constexpr": "常量表达式", "continue": "继续", "default": "默认",
    "delete": "删除", "do": "执行", "double": "双精度", "else": "否则",
    "enum": "枚举", "explicit": "显式", "false": "假", "float": "单精度",
    "for": "对于", "if": "如果", "inline": "内联", "int": "整数",
    "long": "长整型", "namespace": "命名空间", "new": "新", "nullptr": "空",
    "override": "覆盖", "private": "私有", "protected": "保护", "public": "公有",
    "return": "返回", "short": "短整型", "static": "静态", "struct": "结构体",
    "switch": "切换", "throw": "抛出", "true": "真", "try": "尝试",
    "unsigned": "无符号", "using": "使用", "virtual": "虚拟", "void": "空类型",
    "while": "当",
}

# 不应被改名的 Qt 虚函数（即使出现在 RENAME 里也保护）
PROTECTED = set()


def protect_code(text):
    """把代码拆成 [(片段, 是否代码)]，保证字符串/注释/预处理行不被替换。"""
    parts = []
    code = []
    i = 0
    n = len(text)
    state = "code"
    line_start = True
    while i < n:
        ch = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if state == "code":
            # 预处理行：整行原样保留
            if line_start and ch in " \t":
                code.append(ch)
                i += 1
                continue
            if line_start and ch == "#":
                if code:
                    parts.append(("".join(code), True))
                    code = []
                j = i
                while j < n and text[j] != "\n":
                    j += 1
                parts.append((text[i:j], False))
                i = j
                line_start = True
                continue
            line_start = False
            if ch == "/" and nxt == "/":
                if code:
                    parts.append(("".join(code), True))
                    code = []
                j = i
                while j < n and text[j] != "\n":
                    j += 1
                parts.append((text[i:j], False))
                i = j
                continue
            if ch == "/" and nxt == "*":
                if code:
                    parts.append(("".join(code), True))
                    code = []
                j = i + 2
                while j + 1 < n and not (text[j] == "*" and text[j + 1] == "/"):
                    j += 1
                j = min(n, j + 2)
                parts.append((text[i:j], False))
                i = j
                continue
            if ch == '"':
                if code:
                    parts.append(("".join(code), True))
                    code = []
                j = i + 1
                while j < n:
                    if text[j] == "\\":
                        j += 2
                        continue
                    if text[j] == '"':
                        j += 1
                        break
                    j += 1
                parts.append((text[i:j], False))
                i = j
                continue
            if ch == "'":
                if code:
                    parts.append(("".join(code), True))
                    code = []
                j = i + 1
                while j < n:
                    if text[j] == "\\":
                        j += 2
                        continue
                    if text[j] == "'":
                        j += 1
                        break
                    j += 1
                parts.append((text[i:j], False))
                i = j
                continue
            code.append(ch)
            i += 1
            if ch == "\n":
                line_start = True
        else:
            parts.append((ch, False))
            i += 1
    if code:
        parts.append(("".join(code), True))
    return parts


def apply_map(code, mapping):
    for key in sorted(mapping.keys(), key=len, reverse=True):
        code = re.sub(r"(?<![A-Za-z0-9_])" + re.escape(key) + r"(?![A-Za-z0-9_])",
                      mapping[key], code)
    return code


def transform(text):
    parts = protect_code(text)
    out = []
    for chunk, is_code in parts:
        if is_code:
            chunk = apply_map(chunk, RENAME)
            chunk = apply_map(chunk, KEYWORDS)
        out.append(chunk)
    return "".join(out)


def copy_tree():
    if os.path.exists(DST):
        shutil.rmtree(DST)
    shutil.copytree(SRC, DST, ignore=shutil.ignore_patterns(
        "build", "*.exe", "*.o", "*.obj", "*.log", ".qmake.stash",
        "__pycache__", "dist", ".git"))


def write_keyword_header():
    lines = [
        "// 中文关键字与基本类型宏：让 C++ 代码可以用中文书写",
        "// 作者：徐某",
        "#ifndef XU_CN_KEYWORDS_H",
        "#define XU_CN_KEYWORDS_H",
    ]
    for en, zh in sorted(KEYWORDS.items(), key=lambda kv: kv[1]):
        lines.append("#define %s %s" % (zh, en))
    lines.append("#endif // XU_CN_KEYWORDS_H")
    path = os.path.join(DST, "src", "xu_cn_keywords.h")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def main():
    copy_tree()
    write_keyword_header()
    changed = 0
    for base, dirs, files in os.walk(DST):
        if "third_party" in base:
            continue
        for name in files:
            if not (name.endswith(".h") or name.endswith(".cpp")):
                continue
            if name == "xu_cn_keywords.h":
                continue
            path = os.path.join(base, name)
            with open(path, "r", encoding="utf-8", errors="surrogateescape") as f:
                text = f.read()
            new_text = '#include "xu_cn_keywords.h"\n' + transform(text)
            with open(path, "w", encoding="utf-8", errors="surrogateescape", newline="\n") as f:
                f.write(new_text)
            changed += 1
    # 改目标名
    pro = os.path.join(DST, "XuVisionStudio.pro")
    if os.path.exists(pro):
        with open(pro, "r", encoding="utf-8") as f:
            text = f.read()
        text = text.replace("TARGET = XuVisionStudio", "TARGET = XuVisionStudioZH")
        with open(pro, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print("已生成中文版：", DST, "处理文件数：", changed)


if __name__ == "__main__":
    main()
