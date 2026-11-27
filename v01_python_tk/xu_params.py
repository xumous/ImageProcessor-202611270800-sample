# -*- coding: utf-8 -*-
# =============================================================================
# xu_params.py —— 全部可调参数的统一数据模型（Python / tkinter 版）
# 作者：徐某
# 设计要点：界面只改参数，引擎只读参数；撤销、预设、批量、保存全都只需这一份表。
#          徐某把字段按界面页签顺序排列，方便一边看 UI 一边核对，少漏项。
#          字段名沿用 C# 版的驼峰命名，这样 JSON 可以原样互通，不丢一个键。
# =============================================================================

import copy  # 徐某说：深拷贝比手写二十行复制可靠
import json  # JSON 序列化：预设与设置都要用
import math  # 曲线求值需要幂与绝对值


class XuCurvePoint:
    """曲线上的一个控制点：x 输入、y 输出，都是 0..1。"""

    def __init__(self, x=0.0, y=0.0):
        """构造：默认原点，方便列表推导式批量创建。"""
        self.x = float(x)  # 横坐标：输入亮度
        self.y = float(y)  # 纵坐标：输出亮度

    def clone(self):
        """深拷贝一个点，撤销栈里的曲线互不影响。"""
        return XuCurvePoint(self.x, self.y)  # 新建对象而不是共享引用

    def to_json(self):
        """序列化成 {"x":..,"y":..}，与 C# 版字段一致。"""
        return {"x": self.x, "y": self.y}  # 两个键就够

    @staticmethod
    def from_json(obj):
        """从字典还原控制点；坏数据给原点。"""
        try:  # 徐某说：读外部 JSON 一定要假设它可能是坏的
            return XuCurvePoint(float(obj.get("x", 0.0)), float(obj.get("y", 0.0)))  # 取 x/y
        except Exception:  # 任何异常
            return XuCurvePoint(0.0, 0.0)  # 退回原点


class XuCurveSet:
    """一组曲线：RGB 主曲线 + 红/绿/蓝三条通道曲线。"""

    def __init__(self):
        """构造：默认四条都是线性，曲线总开关关闭。"""
        self.enabled = False  # 关闭时通道曲线也不生效
        self.rgb = XuCurveSet.linear()  # 主曲线
        self.red = XuCurveSet.linear()  # 红通道
        self.green = XuCurveSet.linear()  # 绿通道
        self.blue = XuCurveSet.linear()  # 蓝通道

    @staticmethod
    def linear():
        """生成一条从 (0,0) 到 (1,1) 的线性曲线。"""
        return [XuCurvePoint(0, 0), XuCurvePoint(1, 1)]  # 两个端点就定义恒等映射

    def reset(self):
        """恢复四条曲线为线性（不动总开关）。"""
        self.rgb = XuCurveSet.linear()  # 主曲线复位
        self.red = XuCurveSet.linear()  # 红复位
        self.green = XuCurveSet.linear()  # 绿复位
        self.blue = XuCurveSet.linear()  # 蓝复位

    def clone(self):
        """深拷贝整组曲线。"""
        c = XuCurveSet()  # 新对象
        c.enabled = self.enabled  # 复制开关
        c.rgb = [p.clone() for p in self.rgb]  # 逐点复制主曲线
        c.red = [p.clone() for p in self.red]  # 逐点复制红
        c.green = [p.clone() for p in self.green]  # 逐点复制绿
        c.blue = [p.clone() for p in self.blue]  # 逐点复制蓝
        return c  # 返回新曲线组

    def to_json(self):
        """序列化成嵌套字典。"""
        return {"enabled": self.enabled,  # 总开关
                "rgb": [p.to_json() for p in self.rgb],  # 主曲线点
                "red": [p.to_json() for p in self.red],  # 红曲线点
                "green": [p.to_json() for p in self.green],  # 绿曲线点
                "blue": [p.to_json() for p in self.blue]}  # 蓝曲线点

    def from_json(self, obj):
        """从字典读取；缺字段保持原值。"""
        if not isinstance(obj, dict):  # 非字典直接不理
            return  # 徐某说：宁可不动，也不要写坏曲线
        self.enabled = bool(obj.get("enabled", self.enabled))  # 开关
        self.rgb = self._read_list(obj.get("rgb"), self.rgb)  # 主曲线
        self.red = self._read_list(obj.get("red"), self.red)  # 红
        self.green = self._read_list(obj.get("green"), self.green)  # 绿
        self.blue = self._read_list(obj.get("blue"), self.blue)  # 蓝

    @staticmethod
    def _read_list(raw, fallback):
        """内部工具：读取一组曲线点，非法时返回兜底。"""
        if not isinstance(raw, list) or len(raw) < 2:  # 至少两个点
            return fallback  # 不合法就用原值
        pts = [XuCurvePoint.from_json(item) for item in raw if isinstance(item, dict)]  # 逐项还原
        return pts if len(pts) >= 2 else fallback  # 仍然至少两点才接受


class XuHslBand:
    """单个色相区的 HSL 调整量（-100..100）。"""

    def __init__(self):
        """构造：三个量都是 0，也就是“不动”。"""
        self.hue = 0.0  # 色相偏移
        self.saturation = 0.0  # 饱和度调整
        self.luminance = 0.0  # 明度调整

    def clone(self):
        """深拷贝一个色区。"""
        b = XuHslBand()  # 新对象
        b.hue = self.hue  # 复制色相
        b.saturation = self.saturation  # 复制饱和
        b.luminance = self.luminance  # 复制明度
        return b  # 返回


# 特效枚举：顺序必须与 UI 下拉框、JSON 完全一致，徐某在这里用常量钉死。
EFFECT_NAMES = ["无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色",
                "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"]  # 0..13
TONE_FUNCTION_NAMES = ["对数变换", "反色", "分段线性拉伸", "色调分离", "伪彩色"]  # 视觉页
WM_POSITION_NAMES = ["左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下"]  # 九宫格
COLOR_SPACES = ["sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"]  # 输出色彩空间


class XuParams:
    """主参数表：徐某把原作一百多个字段一个不落地搬了过来。"""

    def __init__(self):
        """构造：把所有字段一次性写成默认值，避免漏字段。"""
        # ---------------- 几何 ----------------
        self.quarterTurns = 0  # 90 度旋转次数 0..3
        self.straighten = 0.0  # 任意角度校正 -45..45
        self.flipH = False  # 水平翻转
        self.flipV = False  # 垂直翻转
        self.cropEnabled = False  # 裁剪开关
        self.cropX = 0.0  # 裁剪左边界（归一化）
        self.cropY = 0.0  # 裁剪上边界
        self.cropW = 1.0  # 裁剪宽度
        self.cropH = 1.0  # 裁剪高度
        self.resizeEnabled = False  # 输出缩放开关
        self.resizeWidth = 0  # 目标宽：0 表示跟随
        self.resizeHeight = 0  # 目标高：0 表示跟随
        self.resizeKeepAspect = True  # 保持宽高比
        self.colorSpace = "sRGB"  # 输出色彩空间
        # ---------------- 白平衡 ----------------
        self.temperature = 6500.0  # 色温 2000..12000K
        self.tint = 0.0  # 色调 -100..100（正=洋红）
        self.wbEnabled = True  # 白平衡开关
        self.wbShiftR = 0.0  # 红通道微调
        self.wbShiftG = 0.0  # 绿通道微调
        self.wbShiftB = 0.0  # 蓝通道微调
        # ---------------- 明暗 ----------------
        self.exposure = 0.0  # 曝光补偿 EV
        self.contrast = 0.0  # 对比度
        self.highlights = 0.0  # 高光
        self.shadows = 0.0  # 阴影
        self.whites = 0.0  # 白色色阶
        self.blacks = 0.0  # 黑色色阶
        self.brightness = 0.0  # 亮度
        self.gamma = 1.0  # 伽马
        self.blackPoint = 0.0  # 输入黑场
        self.whitePoint = 1.0  # 输入白场
        self.curve = XuCurveSet()  # 曲线集合
        # ---------------- 颜色 ----------------
        self.saturation = 0.0  # 饱和度
        self.vibrance = 0.0  # 自然饱和度
        self.hueShift = 0.0  # 全局色相偏移
        self.colorBalanceShadow = [0.0, 0.0, 0.0]  # 阴影 RGB 平衡
        self.colorBalanceMid = [0.0, 0.0, 0.0]  # 中间调 RGB 平衡
        self.colorBalanceHigh = [0.0, 0.0, 0.0]  # 高光 RGB 平衡
        self.splitToneEnabled = False  # 分离色调开关
        self.splitShadowHue = 220.0  # 阴影色相
        self.splitShadowSat = 0.0  # 阴影饱和
        self.splitHighlightHue = 45.0  # 高光色相
        self.splitHighlightSat = 0.0  # 高光饱和
        self.splitBalance = 0.0  # 分离平衡
        self.hsl = [XuHslBand() for _ in range(8)]  # 八色区
        # ---------------- 细节 ----------------
        self.clarity = 0.0  # 清晰度
        self.dehaze = 0.0  # 去雾
        self.texture = 0.0  # 纹理
        self.sharpenAmount = 0.0  # 锐化强度
        self.sharpenRadius = 1.0  # 锐化半径
        self.sharpenThreshold = 0.0  # 锐化阈值
        self.denoiseLuma = 0.0  # 亮度降噪
        self.denoiseChroma = 0.0  # 色彩降噪
        # ---------------- 胶片 ----------------
        self.filmStock = "none"  # 胶片 id
        self.filmStrength = 1.0  # 胶片强度 0..1
        self.filmExposure = 0.0  # 胶片曝光
        self.autoExposure = False  # 自动测光
        self.printStock = "none"  # 相纸 id
        self.printExposure = 0.0  # 放大曝光
        self.printY = 0.0  # 黄滤镜
        self.printM = 0.0  # 洋红滤镜
        self.preflash = 0.0  # 预闪
        self.grainEnabled = False  # 颗粒开关
        self.grainAmount = 25.0  # 颗粒强度
        self.grainSize = 1.0  # 颗粒大小
        self.grainRoughness = 50.0  # 颗粒粗糙度
        self.grainColor = 0.0  # 彩色颗粒比例
        self.halationEnabled = False  # 光晕开关
        self.halationAmount = 40.0  # 光晕强度
        self.halationScale = 1.0  # 光晕范围
        self.halationProtect = 4.0  # 高光保护
        self.glareEnabled = False  # 眩光开关
        self.glareAmount = 20.0  # 眩光强度
        self.glareThreshold = 70.0  # 眩光阈值
        self.diffusionEnabled = False  # 柔光镜开关
        self.diffusionType = 0  # 0 黑柔 1 白柔 2 珠光
        self.diffusionStrength = 35.0  # 柔光强度
        self.contrastMaskEnabled = False  # 对比遮罩开关
        self.contrastMaskHighlights = 0.0  # 高光扩展
        self.contrastMaskShadows = 0.0  # 阴影压缩
        self.sceneLatitudeEnabled = False  # 场景宽容度开关
        self.sceneHighRoom = 0.0  # 高光容纳
        self.sceneShadowRoom = 0.0  # 阴影容纳
        self.sceneRolloff = 2.0  # 过渡柔和度
        self.lensBlur = 0.0  # 镜头柔化
        self.edrEnabled = False  # 扩展动态范围
        self.vignetteEnabled = False  # 暗角开关
        self.vignetteAmount = 0.0  # 暗角强度
        self.vignetteMidpoint = 50.0  # 暗角中心
        self.vignetteFeather = 60.0  # 暗角羽化
        # ---------------- 特效 ----------------
        self.effectType = 0  # 特效类型 0..13
        self.effectAmount = 50.0  # 特效强度
        self.effectRadius = 8.0  # 半径/长度
        self.effectAngle = 0.0  # 动感模糊角度
        self.posterizeLevels = 8  # 色调分离级数
        self.thresholdValue = 128  # 二值化阈值
        self.thresholdAdaptive = False  # 自适应阈值
        self.sobelOverlay = False  # Sobel 叠加
        self.pixelSize = 12.0  # 像素块大小
        self.duotoneShadow = 0xFF182654  # 双色调暗部 ARGB
        self.duotoneHighlight = 0xFFF4C678  # 双色调亮部 ARGB
        self.softGlowThreshold = 60.0  # 柔光阈值
        # ---------------- 视觉工具 ----------------
        self.cvEnabled = False  # CV 总开关
        self.cvUseGray = True  # 先灰度化
        self.grayWeightR = 1  # 灰度权重 R
        self.grayWeightG = 1  # 灰度权重 G
        self.grayWeightB = 1  # 灰度权重 B
        self.meanRadius = 0  # 均值滤波半径
        self.cvGamma = 1.0  # CV 伽马
        self.cvToneFunction = 0  # 0..4 函数变换
        self.cvToneParam = 50  # 函数参数
        self.faceDetectEnabled = False  # 人脸检测开关
        self.faceEnhance = False  # 人脸增强开关
        # ---------------- 水印 ----------------
        self.wmEnabled = False  # 水印开关
        self.wmText = ""  # 文字水印内容
        self.wmFontFamily = "Microsoft YaHei"  # 水印字体
        self.wmSize = 4.0  # 字号（短边百分比）
        self.wmColor = 0xD2FFFFFF  # 水印颜色 ARGB
        self.wmOpacity = 70.0  # 不透明度
        self.wmPosition = 8  # 九宫格位置，8=右下
        self.wmRotation = 0.0  # 旋转角度
        self.wmMargin = 3.0  # 边距百分比
        self.wmTile = False  # 是否平铺
        self.wmImagePath = ""  # 图片水印路径
        self.wmImageScale = 15.0  # 图片水印宽度百分比
        # ---------------- 导出 ----------------
        self.exportQuality = 95  # JPEG 质量
        self.exportFormat = "jpg"  # 默认导出格式
        self.exportKeepMetadata = True  # 保留元数据
        self.exportFileNamePattern = "%name%_%film%"  # 文件名模板

    # ------------------------------------------------------------------
    # 复制、重置、相等
    # ------------------------------------------------------------------

    def copy_from(self, other):
        """从另一份参数深拷贝；徐某直接借助 copy.deepcopy，省得漏字段。"""
        data = copy.deepcopy(other.__dict__)  # 把对象字典整体深拷贝
        self.__dict__.update(data)  # 一次性覆盖当前对象的字段

    def clone(self):
        """返回一份独立副本，撤销栈与预设都需要它。"""
        p = XuParams()  # 新实例（先占位，保证类型正确）
        p.copy_from(self)  # 深拷贝字段
        return p  # 返回副本

    def reset(self):
        """恢复出厂默认：新建一份再整体覆盖。"""
        self.copy_from(XuParams())  # 徐某说：新建默认对象最不容易漏

    def equals(self, other):
        """参数完全相等判断，用于跳过无意义的重复渲染。"""
        if other is None:  # 空对象
            return False  # 不可能相等
        return json.dumps(self.to_json(), sort_keys=True) == json.dumps(other.to_json(), sort_keys=True)  # 序列化后比较

    # ------------------------------------------------------------------
    # JSON：与 C# 版键名完全一致
    # ------------------------------------------------------------------

    def to_json(self):
        """转成字典，供预设、设置、撤销、批量使用。"""
        o = {}  # 结果字典
        o["quarterTurns"] = self.quarterTurns  # 几何
        o["straighten"] = self.straighten  # 角度
        o["flipH"] = self.flipH  # 横向翻转
        o["flipV"] = self.flipV  # 纵向翻转
        o["cropEnabled"] = self.cropEnabled  # 裁剪开关
        o["cropX"] = self.cropX  # 裁剪左
        o["cropY"] = self.cropY  # 裁剪上
        o["cropW"] = self.cropW  # 裁剪宽
        o["cropH"] = self.cropH  # 裁剪高
        o["resizeEnabled"] = self.resizeEnabled  # 缩放开关
        o["resizeWidth"] = self.resizeWidth  # 目标宽
        o["resizeHeight"] = self.resizeHeight  # 目标高
        o["resizeKeepAspect"] = self.resizeKeepAspect  # 保持比例
        o["colorSpace"] = self.colorSpace  # 色彩空间
        o["temperature"] = self.temperature  # 色温
        o["tint"] = self.tint  # 色调
        o["wbEnabled"] = self.wbEnabled  # 白平衡开关
        o["wbShiftR"] = self.wbShiftR  # 红微调
        o["wbShiftG"] = self.wbShiftG  # 绿微调
        o["wbShiftB"] = self.wbShiftB  # 蓝微调
        o["exposure"] = self.exposure  # 曝光
        o["contrast"] = self.contrast  # 对比
        o["highlights"] = self.highlights  # 高光
        o["shadows"] = self.shadows  # 阴影
        o["whites"] = self.whites  # 白色色阶
        o["blacks"] = self.blacks  # 黑色色阶
        o["brightness"] = self.brightness  # 亮度
        o["gamma"] = self.gamma  # 伽马
        o["blackPoint"] = self.blackPoint  # 黑场
        o["whitePoint"] = self.whitePoint  # 白场
        o["curve"] = self.curve.to_json()  # 曲线集合
        o["saturation"] = self.saturation  # 饱和
        o["vibrance"] = self.vibrance  # 自然饱和
        o["hueShift"] = self.hueShift  # 色相偏移
        o["colorBalanceShadow"] = list(self.colorBalanceShadow)  # 阴影平衡
        o["colorBalanceMid"] = list(self.colorBalanceMid)  # 中间调
        o["colorBalanceHigh"] = list(self.colorBalanceHigh)  # 高光
        o["splitToneEnabled"] = self.splitToneEnabled  # 分离色调开关
        o["splitShadowHue"] = self.splitShadowHue  # 阴影色相
        o["splitShadowSat"] = self.splitShadowSat  # 阴影饱和
        o["splitHighlightHue"] = self.splitHighlightHue  # 高光色相
        o["splitHighlightSat"] = self.splitHighlightSat  # 高光饱和
        o["splitBalance"] = self.splitBalance  # 平衡
        o["hsl"] = [[b.hue, b.saturation, b.luminance] for b in self.hsl]  # 八色区
        o["clarity"] = self.clarity  # 清晰度
        o["dehaze"] = self.dehaze  # 去雾
        o["texture"] = self.texture  # 纹理
        o["sharpenAmount"] = self.sharpenAmount  # 锐化强度
        o["sharpenRadius"] = self.sharpenRadius  # 锐化半径
        o["sharpenThreshold"] = self.sharpenThreshold  # 锐化阈值
        o["denoiseLuma"] = self.denoiseLuma  # 亮度降噪
        o["denoiseChroma"] = self.denoiseChroma  # 色彩降噪
        o["filmStock"] = self.filmStock  # 胶片 id
        o["filmStrength"] = self.filmStrength  # 胶片强度
        o["filmExposure"] = self.filmExposure  # 胶片曝光
        o["autoExposure"] = self.autoExposure  # 自动测光
        o["printStock"] = self.printStock  # 相纸 id
        o["printExposure"] = self.printExposure  # 放大曝光
        o["printY"] = self.printY  # 黄滤镜
        o["printM"] = self.printM  # 洋红滤镜
        o["preflash"] = self.preflash  # 预闪
        o["grainEnabled"] = self.grainEnabled  # 颗粒开关
        o["grainAmount"] = self.grainAmount  # 颗粒强度
        o["grainSize"] = self.grainSize  # 颗粒大小
        o["grainRoughness"] = self.grainRoughness  # 颗粒粗糙度
        o["grainColor"] = self.grainColor  # 彩色颗粒
        o["halationEnabled"] = self.halationEnabled  # 光晕开关
        o["halationAmount"] = self.halationAmount  # 光晕强度
        o["halationScale"] = self.halationScale  # 光晕范围
        o["halationProtect"] = self.halationProtect  # 高光保护
        o["glareEnabled"] = self.glareEnabled  # 眩光开关
        o["glareAmount"] = self.glareAmount  # 眩光强度
        o["glareThreshold"] = self.glareThreshold  # 眩光阈值
        o["diffusionEnabled"] = self.diffusionEnabled  # 柔光镜开关
        o["diffusionType"] = self.diffusionType  # 柔光类型
        o["diffusionStrength"] = self.diffusionStrength  # 柔光强度
        o["contrastMaskEnabled"] = self.contrastMaskEnabled  # 对比遮罩开关
        o["contrastMaskHighlights"] = self.contrastMaskHighlights  # 高光扩展
        o["contrastMaskShadows"] = self.contrastMaskShadows  # 阴影压缩
        o["sceneLatitudeEnabled"] = self.sceneLatitudeEnabled  # 宽容度开关
        o["sceneHighRoom"] = self.sceneHighRoom  # 高光容纳
        o["sceneShadowRoom"] = self.sceneShadowRoom  # 阴影容纳
        o["sceneRolloff"] = self.sceneRolloff  # 过渡柔和
        o["lensBlur"] = self.lensBlur  # 镜头柔化
        o["edrEnabled"] = self.edrEnabled  # EDR
        o["vignetteEnabled"] = self.vignetteEnabled  # 暗角开关
        o["vignetteAmount"] = self.vignetteAmount  # 暗角强度
        o["vignetteMidpoint"] = self.vignetteMidpoint  # 暗角中心
        o["vignetteFeather"] = self.vignetteFeather  # 暗角羽化
        o["effectType"] = int(self.effectType)  # 特效类型
        o["effectAmount"] = self.effectAmount  # 特效强度
        o["effectRadius"] = self.effectRadius  # 特效半径
        o["effectAngle"] = self.effectAngle  # 特效角度
        o["posterizeLevels"] = self.posterizeLevels  # 色调分离级数
        o["thresholdValue"] = self.thresholdValue  # 二值化阈值
        o["thresholdAdaptive"] = self.thresholdAdaptive  # 自适应阈值
        o["sobelOverlay"] = self.sobelOverlay  # Sobel 叠加
        o["pixelSize"] = self.pixelSize  # 像素块
        o["duotoneShadow"] = self.duotoneShadow  # 双色调暗部
        o["duotoneHighlight"] = self.duotoneHighlight  # 双色调亮部
        o["softGlowThreshold"] = self.softGlowThreshold  # 柔光阈值
        o["cvEnabled"] = self.cvEnabled  # CV 开关
        o["cvUseGray"] = self.cvUseGray  # 灰度化
        o["grayWeightR"] = self.grayWeightR  # 灰度权重 R
        o["grayWeightG"] = self.grayWeightG  # 灰度权重 G
        o["grayWeightB"] = self.grayWeightB  # 灰度权重 B
        o["meanRadius"] = self.meanRadius  # 均值半径
        o["cvGamma"] = self.cvGamma  # CV 伽马
        o["cvToneFunction"] = int(self.cvToneFunction)  # 函数变换
        o["cvToneParam"] = self.cvToneParam  # 函数参数
        o["faceDetectEnabled"] = self.faceDetectEnabled  # 人脸检测
        o["faceEnhance"] = self.faceEnhance  # 人脸增强
        o["wmEnabled"] = self.wmEnabled  # 水印开关
        o["wmText"] = self.wmText  # 水印文字
        o["wmFontFamily"] = self.wmFontFamily  # 水印字体
        o["wmSize"] = self.wmSize  # 水印字号
        o["wmColor"] = self.wmColor  # 水印颜色
        o["wmOpacity"] = self.wmOpacity  # 水印不透明度
        o["wmPosition"] = int(self.wmPosition)  # 水印位置
        o["wmRotation"] = self.wmRotation  # 水印旋转
        o["wmMargin"] = self.wmMargin  # 水印边距
        o["wmTile"] = self.wmTile  # 水印平铺
        o["wmImagePath"] = self.wmImagePath  # 图片水印
        o["wmImageScale"] = self.wmImageScale  # 图片水印比例
        o["exportQuality"] = self.exportQuality  # 导出质量
        o["exportFormat"] = self.exportFormat  # 导出格式
        o["exportKeepMetadata"] = self.exportKeepMetadata  # 保留元数据
        o["exportFileNamePattern"] = self.exportFileNamePattern  # 文件名模板
        return o  # 返回完整字典

    def from_json(self, obj):
        """从字典读取；缺失字段保持默认，保证向后兼容。"""
        if not isinstance(obj, dict):  # 非字典
            return  # 直接返回，绝不破坏当前参数
        d = lambda k, v: obj.get(k, v)  # 小工具：取不到就给默认
        i = lambda k, v: int(obj.get(k, v))  # 整数读取
        f = lambda k, v: float(obj.get(k, v))  # 浮点读取
        b = lambda k, v: bool(obj.get(k, v))  # 布尔读取
        s = lambda k, v: str(obj.get(k, v))  # 字符串读取

        def triple(k, v):
            """读取三元数组，长度不足时返回默认。"""
            raw = obj.get(k)  # 原始值
            if isinstance(raw, list) and len(raw) >= 3:  # 至少三项
                return [float(raw[0]), float(raw[1]), float(raw[2])]  # 转浮点
            return list(v)  # 兜底

        self.quarterTurns = i("quarterTurns", self.quarterTurns)  # 几何
        self.straighten = f("straighten", self.straighten)  # 角度
        self.flipH = b("flipH", self.flipH)  # 横翻
        self.flipV = b("flipV", self.flipV)  # 纵翻
        self.cropEnabled = b("cropEnabled", self.cropEnabled)  # 裁剪开关
        self.cropX = f("cropX", self.cropX)  # 裁剪左
        self.cropY = f("cropY", self.cropY)  # 裁剪上
        self.cropW = f("cropW", self.cropW)  # 裁剪宽
        self.cropH = f("cropH", self.cropH)  # 裁剪高
        self.resizeEnabled = b("resizeEnabled", self.resizeEnabled)  # 缩放开关
        self.resizeWidth = i("resizeWidth", self.resizeWidth)  # 目标宽
        self.resizeHeight = i("resizeHeight", self.resizeHeight)  # 目标高
        self.resizeKeepAspect = b("resizeKeepAspect", self.resizeKeepAspect)  # 比例
        self.colorSpace = s("colorSpace", self.colorSpace)  # 色彩空间
        self.temperature = f("temperature", self.temperature)  # 色温
        self.tint = f("tint", self.tint)  # 色调
        self.wbEnabled = b("wbEnabled", self.wbEnabled)  # WB 开关
        self.wbShiftR = f("wbShiftR", self.wbShiftR)  # 红微调
        self.wbShiftG = f("wbShiftG", self.wbShiftG)  # 绿微调
        self.wbShiftB = f("wbShiftB", self.wbShiftB)  # 蓝微调
        self.exposure = f("exposure", self.exposure)  # 曝光
        self.contrast = f("contrast", self.contrast)  # 对比
        self.highlights = f("highlights", self.highlights)  # 高光
        self.shadows = f("shadows", self.shadows)  # 阴影
        self.whites = f("whites", self.whites)  # 白色色阶
        self.blacks = f("blacks", self.blacks)  # 黑色色阶
        self.brightness = f("brightness", self.brightness)  # 亮度
        self.gamma = f("gamma", self.gamma)  # 伽马
        self.blackPoint = f("blackPoint", self.blackPoint)  # 黑场
        self.whitePoint = f("whitePoint", self.whitePoint)  # 白场
        self.curve.from_json(obj.get("curve"))  # 曲线
        self.saturation = f("saturation", self.saturation)  # 饱和
        self.vibrance = f("vibrance", self.vibrance)  # 自然饱和
        self.hueShift = f("hueShift", self.hueShift)  # 色相偏移
        self.colorBalanceShadow = triple("colorBalanceShadow", self.colorBalanceShadow)  # 阴影平衡
        self.colorBalanceMid = triple("colorBalanceMid", self.colorBalanceMid)  # 中间调
        self.colorBalanceHigh = triple("colorBalanceHigh", self.colorBalanceHigh)  # 高光
        self.splitToneEnabled = b("splitToneEnabled", self.splitToneEnabled)  # 分离色调
        self.splitShadowHue = f("splitShadowHue", self.splitShadowHue)  # 阴影色相
        self.splitShadowSat = f("splitShadowSat", self.splitShadowSat)  # 阴影饱和
        self.splitHighlightHue = f("splitHighlightHue", self.splitHighlightHue)  # 高光色相
        self.splitHighlightSat = f("splitHighlightSat", self.splitHighlightSat)  # 高光饱和
        self.splitBalance = f("splitBalance", self.splitBalance)  # 平衡
        hsl = obj.get("hsl")  # 八色区原始值
        if isinstance(hsl, list):  # 是列表才处理
            for idx in range(min(8, len(hsl))):  # 最多八项
                band = hsl[idx]  # 单项
                if isinstance(band, list) and len(band) >= 3:  # 至少三项
                    self.hsl[idx].hue = float(band[0])  # 色相
                    self.hsl[idx].saturation = float(band[1])  # 饱和
                    self.hsl[idx].luminance = float(band[2])  # 明度
        self.clarity = f("clarity", self.clarity)  # 清晰度
        self.dehaze = f("dehaze", self.dehaze)  # 去雾
        self.texture = f("texture", self.texture)  # 纹理
        self.sharpenAmount = f("sharpenAmount", self.sharpenAmount)  # 锐化强度
        self.sharpenRadius = f("sharpenRadius", self.sharpenRadius)  # 锐化半径
        self.sharpenThreshold = f("sharpenThreshold", self.sharpenThreshold)  # 锐化阈值
        self.denoiseLuma = f("denoiseLuma", self.denoiseLuma)  # 亮度降噪
        self.denoiseChroma = f("denoiseChroma", self.denoiseChroma)  # 色彩降噪
        self.filmStock = s("filmStock", self.filmStock)  # 胶片
        self.filmStrength = f("filmStrength", self.filmStrength)  # 强度
        self.filmExposure = f("filmExposure", self.filmExposure)  # 胶片曝光
        self.autoExposure = b("autoExposure", self.autoExposure)  # 自动测光
        self.printStock = s("printStock", self.printStock)  # 相纸
        self.printExposure = f("printExposure", self.printExposure)  # 放大曝光
        self.printY = f("printY", self.printY)  # 黄滤镜
        self.printM = f("printM", self.printM)  # 洋红滤镜
        self.preflash = f("preflash", self.preflash)  # 预闪
        self.grainEnabled = b("grainEnabled", self.grainEnabled)  # 颗粒开关
        self.grainAmount = f("grainAmount", self.grainAmount)  # 颗粒强度
        self.grainSize = f("grainSize", self.grainSize)  # 颗粒大小
        self.grainRoughness = f("grainRoughness", self.grainRoughness)  # 粗糙度
        self.grainColor = f("grainColor", self.grainColor)  # 彩色比例
        self.halationEnabled = b("halationEnabled", self.halationEnabled)  # 光晕开关
        self.halationAmount = f("halationAmount", self.halationAmount)  # 光晕强度
        self.halationScale = f("halationScale", self.halationScale)  # 光晕范围
        self.halationProtect = f("halationProtect", self.halationProtect)  # 高光保护
        self.glareEnabled = b("glareEnabled", self.glareEnabled)  # 眩光开关
        self.glareAmount = f("glareAmount", self.glareAmount)  # 眩光强度
        self.glareThreshold = f("glareThreshold", self.glareThreshold)  # 眩光阈值
        self.diffusionEnabled = b("diffusionEnabled", self.diffusionEnabled)  # 柔光镜
        self.diffusionType = i("diffusionType", self.diffusionType)  # 柔光类型
        self.diffusionStrength = f("diffusionStrength", self.diffusionStrength)  # 柔光强度
        self.contrastMaskEnabled = b("contrastMaskEnabled", self.contrastMaskEnabled)  # 对比遮罩
        self.contrastMaskHighlights = f("contrastMaskHighlights", self.contrastMaskHighlights)  # 高光扩展
        self.contrastMaskShadows = f("contrastMaskShadows", self.contrastMaskShadows)  # 阴影压缩
        self.sceneLatitudeEnabled = b("sceneLatitudeEnabled", self.sceneLatitudeEnabled)  # 宽容度
        self.sceneHighRoom = f("sceneHighRoom", self.sceneHighRoom)  # 高光容纳
        self.sceneShadowRoom = f("sceneShadowRoom", self.sceneShadowRoom)  # 阴影容纳
        self.sceneRolloff = f("sceneRolloff", self.sceneRolloff)  # 过渡
        self.lensBlur = f("lensBlur", self.lensBlur)  # 镜头柔化
        self.edrEnabled = b("edrEnabled", self.edrEnabled)  # EDR
        self.vignetteEnabled = b("vignetteEnabled", self.vignetteEnabled)  # 暗角开关
        self.vignetteAmount = f("vignetteAmount", self.vignetteAmount)  # 暗角强度
        self.vignetteMidpoint = f("vignetteMidpoint", self.vignetteMidpoint)  # 暗角中心
        self.vignetteFeather = f("vignetteFeather", self.vignetteFeather)  # 暗角羽化
        self.effectType = i("effectType", self.effectType)  # 特效类型
        self.effectAmount = f("effectAmount", self.effectAmount)  # 特效强度
        self.effectRadius = f("effectRadius", self.effectRadius)  # 半径
        self.effectAngle = f("effectAngle", self.effectAngle)  # 角度
        self.posterizeLevels = i("posterizeLevels", self.posterizeLevels)  # 级数
        self.thresholdValue = i("thresholdValue", self.thresholdValue)  # 阈值
        self.thresholdAdaptive = b("thresholdAdaptive", self.thresholdAdaptive)  # 自适应
        self.sobelOverlay = b("sobelOverlay", self.sobelOverlay)  # Sobel 叠加
        self.pixelSize = f("pixelSize", self.pixelSize)  # 像素块
        self.duotoneShadow = i("duotoneShadow", self.duotoneShadow)  # 暗部色
        self.duotoneHighlight = i("duotoneHighlight", self.duotoneHighlight)  # 亮部色
        self.softGlowThreshold = f("softGlowThreshold", self.softGlowThreshold)  # 柔光阈值
        self.cvEnabled = b("cvEnabled", self.cvEnabled)  # CV 开关
        self.cvUseGray = b("cvUseGray", self.cvUseGray)  # 灰度化
        self.grayWeightR = i("grayWeightR", self.grayWeightR)  # 灰权重 R
        self.grayWeightG = i("grayWeightG", self.grayWeightG)  # 灰权重 G
        self.grayWeightB = i("grayWeightB", self.grayWeightB)  # 灰权重 B
        self.meanRadius = i("meanRadius", self.meanRadius)  # 均值半径
        self.cvGamma = f("cvGamma", self.cvGamma)  # CV 伽马
        self.cvToneFunction = i("cvToneFunction", self.cvToneFunction)  # 函数变换
        self.cvToneParam = i("cvToneParam", self.cvToneParam)  # 函数参数
        self.faceDetectEnabled = b("faceDetectEnabled", self.faceDetectEnabled)  # 人脸检测
        self.faceEnhance = b("faceEnhance", self.faceEnhance)  # 人脸增强
        self.wmEnabled = b("wmEnabled", self.wmEnabled)  # 水印开关
        self.wmText = s("wmText", self.wmText)  # 水印文字
        self.wmFontFamily = s("wmFontFamily", self.wmFontFamily)  # 字体
        self.wmSize = f("wmSize", self.wmSize)  # 字号
        self.wmColor = i("wmColor", self.wmColor)  # 颜色
        self.wmOpacity = f("wmOpacity", self.wmOpacity)  # 不透明度
        self.wmPosition = i("wmPosition", self.wmPosition)  # 位置
        self.wmRotation = f("wmRotation", self.wmRotation)  # 旋转
        self.wmMargin = f("wmMargin", self.wmMargin)  # 边距
        self.wmTile = b("wmTile", self.wmTile)  # 平铺
        self.wmImagePath = s("wmImagePath", self.wmImagePath)  # 图片水印
        self.wmImageScale = f("wmImageScale", self.wmImageScale)  # 图片比例
        self.exportQuality = i("exportQuality", self.exportQuality)  # 导出质量
        self.exportFormat = s("exportFormat", self.exportFormat)  # 导出格式
        self.exportKeepMetadata = b("exportKeepMetadata", self.exportKeepMetadata)  # 保留元数据
        self.exportFileNamePattern = s("exportFileNamePattern", self.exportFileNamePattern)  # 模板

    # ------------------------------------------------------------------
    # 曲线数学：Fritsch-Carlson 单调三次 Hermite
    # ------------------------------------------------------------------

    @staticmethod
    def normalize_curve(pts):
        """规范化曲线：钳制、按 X 排序、去掉重复点、不足两点退回线性（原地修改）。"""
        pts[:] = [p for p in pts if p is not None]  # 清掉空项
        if len(pts) < 2:  # 点太少
            pts[:] = XuCurveSet.linear()  # 直接换线性
            return  # 结束
        for p in pts:  # 钳制每个点
            p.x = clamp01(p.x)  # 横坐标 0..1
            p.y = clamp01(p.y)  # 纵坐标 0..1
        pts.sort(key=lambda p: p.x)  # 按 X 升序
        filtered = []  # 去重结果
        for p in pts:  # 遍历
            if not filtered or abs(p.x - filtered[-1].x) > 1e-4:  # 与上一个不重复
                filtered.append(p)  # 保留
        if len(filtered) < 2:  # 过滤后不足
            filtered = XuCurveSet.linear()  # 线性兜底
        pts[:] = filtered  # 写回原列表

    @staticmethod
    def sample_curve(points, x):
        """对曲线在 x 处求值；内部会先深拷贝再规范化，绝不改调用者的点。"""
        pts = [p.clone() for p in points]  # 深拷贝
        XuParams.normalize_curve(pts)  # 规范化
        return XuParams._monotone(pts, clamp01(x))  # Hermite 求值

    @staticmethod
    def _monotone(pts, x):
        """真正的单调三次 Hermite 插值，保证不过冲。"""
        n = len(pts)  # 点数
        if n == 0:  # 没点
            return x  # 恒等
        if n == 1:  # 单点
            return pts[0].y  # 常数
        if x <= pts[0].x:  # 左外
            return pts[0].y  # 取端点
        if x >= pts[-1].x:  # 右外
            return pts[-1].y  # 取端点
        i = 0  # 区间索引
        while i < n - 2 and x > pts[i + 1].x:  # 找所在区间
            i += 1  # 右移
        x0, y0 = pts[i].x, pts[i].y  # 左端点
        x1, y1 = pts[i + 1].x, pts[i + 1].y  # 右端点
        h = max(1e-6, x1 - x0)  # 区间宽度，防零除
        t = (x - x0) / h  # 归一化位置
        d0 = (y0 - pts[i - 1].y) / max(1e-6, x0 - pts[i - 1].x) if i > 0 else (y1 - y0) / h  # 左切线
        d1 = (pts[i + 2].y - y1) / max(1e-6, pts[i + 2].x - x1) if i + 2 < n else (y1 - y0) / h  # 右切线
        slope = (y1 - y0) / h  # 平均斜率
        m0 = 0.0 if d0 * slope <= 0 else d0  # 限制切线，防过冲
        m1 = 0.0 if d1 * slope <= 0 else d1  # 限制切线，防过冲
        t2 = t * t  # t 平方
        t3 = t2 * t  # t 立方
        h00 = 2 * t3 - 3 * t2 + 1  # Hermite 基函数
        h10 = t3 - 2 * t2 + t  # Hermite 基函数
        h01 = -2 * t3 + 3 * t2  # Hermite 基函数
        h11 = t3 - t2  # Hermite 基函数
        value = h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1  # 求值
        return clamp01(value)  # 钳制输出

    @staticmethod
    def build_curve_lut(points):
        """把曲线展开成 256 项整数 LUT，供逐像素查表。"""
        return [int(round(clamp01(XuParams.sample_curve(points, i / 255.0)) * 255.0)) for i in range(256)]  # 逐级采样


def clamp01(v):
    """0..1 钳制的超短别名，徐某在曲线代码里用它让公式看起来更干净。"""
    return 0.0 if v < 0.0 else (1.0 if v > 1.0 else float(v))  # 三目链
