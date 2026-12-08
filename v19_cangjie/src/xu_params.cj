// =============================================================================
// xu_params.cj —— 全部可调参数、曲线数学、参数 JSON（作者：徐某）
// 界面只改这份参数表，引擎只读这份参数表；撤销、预设、批量、缓存键都围绕它。
// 字段顺序按界面页签排列，徐某一边写一边核对规格，防止漏项。
// =============================================================================
package xuvision                                       // 与公共层同包

import std.collection.*                                // ArrayList 用于曲线点与预设
import std.math.*                                      // abs 等数学函数

// 一条单调三次曲线：控制点按 X 升序存放，坐标都是 0..1。
public class XuCurve {                                  // 徐某定义曲线
    public var count: Int64 = 2                         // 控制点数量
    public var xs: Array<Float64> = Array<Float64>(XU_MAX_CURVE_POINTS, repeat: 0.0) // 横坐标
    public var ys: Array<Float64> = Array<Float64>(XU_MAX_CURVE_POINTS, repeat: 0.0) // 纵坐标

    public init() {                                     // 默认构造
        reset()                                         // 复位成线性
    }

    // 复位为 (0,0)-(1,1) 两个端点：新参数的默认状态。
    public func reset(): Unit {                         // 线性复位
        count = 2                                       // 两个点
        xs[0] = 0.0; ys[0] = 0.0                        // 左下
        xs[1] = 1.0; ys[1] = 1.0                        // 右上
    }

    // 深拷贝：撤销与预设都要独立副本。
    public func cloneCurve(): XuCurve {                 // 复制曲线
        let c = XuCurve()                               // 新对象
        c.count = count                                 // 点数
        var i: Int64 = 0                                // 游标
        while (i < count) { c.xs[i] = xs[i]; c.ys[i] = ys[i]; i++ } // 逐点复制
        return c                                        // 返回
    }

    // 规范化：钳制、按 X 插入排序、去重，至少保留两个点。
    public func normalize(): Unit {                     // 曲线规范化
        if (count < 2) { reset(); return }              // 点太少直接线性
        if (count > XU_MAX_CURVE_POINTS) { count = XU_MAX_CURVE_POINTS } // 截断
        var i: Int64 = 0                                // 游标
        while (i < count) {                             // 逐点钳制
            xs[i] = clampF(xs[i], 0.0, 1.0)             // 横坐标
            ys[i] = clampF(ys[i], 0.0, 1.0)             // 纵坐标
            i++                                         // 前进
        }
        i = 1                                           // 插入排序
        while (i < count) {                             // 逐点
            let kx = xs[i]                              // 当前 X
            let ky = ys[i]                              // 当前 Y
            var j = i - 1                               // 前一个
            while (j >= 0 && xs[j] > kx) {              // 找插入位置
                xs[j + 1] = xs[j]                       // 后移 X
                ys[j + 1] = ys[j]                       // 后移 Y
                j--                                     // 继续
            }
            xs[j + 1] = kx                              // 插入 X
            ys[j + 1] = ky                              // 插入 Y
            i++                                         // 下一个
        }
        var out: Int64 = 0                              // 去重后的数量
        i = 0                                           // 重新扫描
        while (i < count) {                             // 逐点
            if (out == 0 || abs(xs[i] - xs[out - 1]) > 1e-4) { // 不重复
                xs[out] = xs[i]                         // 保留 X
                ys[out] = ys[i]                         // 保留 Y
                out++                                   // 计数
            }
            i++                                         // 前进
        }
        count = out                                     // 更新数量
        if (count < 2) { reset() }                      // 过滤后不足两点
    }

    // Fritsch-Carlson 单调三次 Hermite 求值：防过冲是重点。
    public func sample(x: Float64): Float64 {           // 曲线取值
        normalize()                                     // 先规范化自身
        let n = count                                   // 点数
        if (n <= 0) { return x }                        // 恒等
        if (n == 1) { return ys[0] }                    // 单点
        if (x <= xs[0]) { return ys[0] }                // 左外
        if (x >= xs[n - 1]) { return ys[n - 1] }        // 右外
        var i: Int64 = 0                                // 区间下标
        while (i < n - 2 && x > xs[i + 1]) { i++ }      // 找区间
        let x0 = xs[i]; let x1 = xs[i + 1]              // 区间端点
        let y0 = ys[i]; let y1 = ys[i + 1]              // 区间端点
        var h = x1 - x0                                 // 区间宽度
        if (h < 1e-6) { h = 1e-6 }                      // 防零除
        let t = (x - x0) / h                            // 归一化位置
        var d0 = (y1 - y0) / h                          // 左切线默认
        if (i > 0) {                                    // 有前一点
            var h0 = x0 - xs[i - 1]                     // 前段宽度
            if (h0 < 1e-6) { h0 = 1e-6 }                // 防零除
            d0 = (y0 - ys[i - 1]) / h0                  // 实际左切线
        }
        var d1 = (y1 - y0) / h                          // 右切线默认
        if (i + 2 < n) {                                // 有后一点
            var h1 = xs[i + 2] - x1                     // 后段宽度
            if (h1 < 1e-6) { h1 = 1e-6 }                // 防零除
            d1 = (ys[i + 2] - y1) / h1                  // 实际右切线
        }
        let slope = (y1 - y0) / h                       // 平均斜率
        var m0 = d0                                     // 左切线
        if (d0 * slope <= 0.0) { m0 = 0.0 }             // 反向置零防过冲
        var m1 = d1                                     // 右切线
        if (d1 * slope <= 0.0) { m1 = 0.0 }             // 反向置零
        let t2 = t * t                                  // t 平方
        let t3 = t2 * t                                 // t 立方
        let h00 = 2.0 * t3 - 3.0 * t2 + 1.0             // Hermite 基函数
        let h10 = t3 - 2.0 * t2 + t                     // Hermite 基函数
        let h01 = -2.0 * t3 + 3.0 * t2                  // Hermite 基函数
        let h11 = t3 - t2                               // Hermite 基函数
        return clampF(h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1, 0.0, 1.0) // 求值并钳制
    }
}

// 四条曲线的集合：主 RGB 与红绿蓝。
public class XuCurveSet {                               // 曲线组
    public var enabled: Bool = false                    // 总开关
    public var rgb: XuCurve = XuCurve()                 // 主曲线
    public var red: XuCurve = XuCurve()                 // 红通道
    public var green: XuCurve = XuCurve()               // 绿通道
    public var blue: XuCurve = XuCurve()                // 蓝通道

    // 深拷贝：撤销快照必须独立。
    public func cloneSet(): XuCurveSet {                // 复制曲线组
        let s = XuCurveSet()                            // 新组
        s.enabled = enabled                             // 开关
        s.rgb = rgb.cloneCurve()                        // 主曲线
        s.red = red.cloneCurve()                        // 红
        s.green = green.cloneCurve()                    // 绿
        s.blue = blue.cloneCurve()                      // 蓝
        return s                                        // 返回
    }

    // 全部复位：继续保留 enabled 状态。
    public func resetAll(): Unit {                      // 四条曲线复位
        rgb.reset(); red.reset(); green.reset(); blue.reset() // 逐个
    }
}

// 单个色相区的 HSL 调整量。
public class XuHslBand {                                // 色区
    public var hue: Float64 = 0.0                       // 色相偏移
    public var saturation: Float64 = 0.0                // 饱和调整
    public var luminance: Float64 = 0.0                 // 明度调整
}

// 主参数表：与规格逐字段对应，字段名与 JSON 键完全一致。
public class XuParams {                                 // 徐某写下参数表
    // ---------------- 几何 ----------------
    public var quarterTurns: Int64 = 0                  // 90 度旋转次数
    public var straighten: Float64 = 0.0                // 任意角校正
    public var flipH: Bool = false                      // 水平翻转
    public var flipV: Bool = false                      // 垂直翻转
    public var cropEnabled: Bool = false                // 裁剪开关
    public var cropX: Float64 = 0.0                     // 裁剪左
    public var cropY: Float64 = 0.0                     // 裁剪上
    public var cropW: Float64 = 1.0                     // 裁剪宽
    public var cropH: Float64 = 1.0                     // 裁剪高
    public var resizeEnabled: Bool = false              // 输出缩放
    public var resizeWidth: Int64 = 0                   // 目标宽
    public var resizeHeight: Int64 = 0                  // 目标高
    public var resizeKeepAspect: Bool = true            // 保持比例
    public var colorSpace: String = "sRGB"              // 色彩空间
    // ---------------- 白平衡 ----------------
    public var temperature: Float64 = 6500.0            // 色温
    public var tint: Float64 = 0.0                      // 色调
    public var wbEnabled: Bool = true                   // 白平衡开关
    public var wbShiftR: Float64 = 0.0                  // 红微调
    public var wbShiftG: Float64 = 0.0                  // 绿微调
    public var wbShiftB: Float64 = 0.0                  // 蓝微调
    // ---------------- 明暗 ----------------
    public var exposure: Float64 = 0.0                  // 曝光
    public var contrast: Float64 = 0.0                  // 对比
    public var highlights: Float64 = 0.0                // 高光
    public var shadows: Float64 = 0.0                   // 阴影
    public var whites: Float64 = 0.0                    // 白色色阶
    public var blacks: Float64 = 0.0                    // 黑色色阶
    public var brightness: Float64 = 0.0                // 亮度
    public var gamma: Float64 = 1.0                     // 伽马
    public var blackPoint: Float64 = 0.0                // 输入黑场
    public var whitePoint: Float64 = 1.0                // 输入白场
    public var curve: XuCurveSet = XuCurveSet()         // 曲线组
    // ---------------- 颜色 ----------------
    public var saturation: Float64 = 0.0                // 饱和度
    public var vibrance: Float64 = 0.0                  // 自然饱和度
    public var hueShift: Float64 = 0.0                  // 全局色相
    public var colorBalanceShadow: Array<Float64> = [0.0, 0.0, 0.0] // 阴影平衡
    public var colorBalanceMid: Array<Float64> = [0.0, 0.0, 0.0] // 中间调
    public var colorBalanceHigh: Array<Float64> = [0.0, 0.0, 0.0] // 高光
    public var splitToneEnabled: Bool = false           // 分离色调开关
    public var splitShadowHue: Float64 = 220.0          // 阴影色相
    public var splitShadowSat: Float64 = 0.0            // 阴影饱和
    public var splitHighlightHue: Float64 = 45.0        // 高光色相
    public var splitHighlightSat: Float64 = 0.0         // 高光饱和
    public var splitBalance: Float64 = 0.0              // 分离平衡
    public var hsl: Array<XuHslBand> = Array<XuHslBand>(XU_HSL_BANDS, repeat: XuHslBand()) // 八色区
    // ---------------- 细节 ----------------
    public var clarity: Float64 = 0.0                   // 清晰度
    public var dehaze: Float64 = 0.0                    // 去雾
    public var texture: Float64 = 0.0                   // 纹理
    public var sharpenAmount: Float64 = 0.0             // 锐化强度
    public var sharpenRadius: Float64 = 1.0             // 锐化半径
    public var sharpenThreshold: Float64 = 0.0          // 锐化阈值
    public var denoiseLuma: Float64 = 0.0               // 亮度降噪
    public var denoiseChroma: Float64 = 0.0             // 色彩降噪
    // ---------------- 胶片 ----------------
    public var filmStock: String = "none"               // 胶片 id
    public var filmStrength: Float64 = 1.0              // 胶片强度
    public var filmExposure: Float64 = 0.0              // 胶片曝光
    public var autoExposure: Bool = false               // 自动测光
    public var printStock: String = "none"              // 相纸 id
    public var printExposure: Float64 = 0.0             // 放大曝光
    public var printY: Float64 = 0.0                    // 黄滤镜
    public var printM: Float64 = 0.0                    // 洋红滤镜
    public var preflash: Float64 = 0.0                  // 预闪
    public var grainEnabled: Bool = false               // 颗粒开关
    public var grainAmount: Float64 = 25.0              // 颗粒强度
    public var grainSize: Float64 = 1.0                 // 颗粒大小
    public var grainRoughness: Float64 = 50.0           // 粗糙度
    public var grainColor: Float64 = 0.0                // 彩色比例
    public var halationEnabled: Bool = false            // 光晕开关
    public var halationAmount: Float64 = 40.0           // 光晕强度
    public var halationScale: Float64 = 1.0             // 光晕尺度
    public var halationProtect: Float64 = 4.0           // 高光保护
    public var glareEnabled: Bool = false               // 眩光开关
    public var glareAmount: Float64 = 20.0              // 眩光强度
    public var glareThreshold: Float64 = 70.0           // 眩光阈值
    public var diffusionEnabled: Bool = false           // 柔光镜开关
    public var diffusionType: Int64 = 0                 // 柔光类型
    public var diffusionStrength: Float64 = 35.0        // 柔光强度
    public var contrastMaskEnabled: Bool = false        // 对比遮罩开关
    public var contrastMaskHighlights: Float64 = 0.0    // 遮罩高光
    public var contrastMaskShadows: Float64 = 0.0       // 遮罩阴影
    public var sceneLatitudeEnabled: Bool = false       // 宽容度开关
    public var sceneHighRoom: Float64 = 0.0             // 高光余量
    public var sceneShadowRoom: Float64 = 0.0           // 阴影余量
    public var sceneRolloff: Float64 = 2.0              // 滚降
    public var lensBlur: Float64 = 0.0                  // 镜头柔化
    public var edrEnabled: Bool = false                 // 扩展动态范围
    public var vignetteEnabled: Bool = false            // 暗角开关
    public var vignetteAmount: Float64 = 0.0            // 暗角强度
    public var vignetteMidpoint: Float64 = 50.0         // 暗角中点
    public var vignetteFeather: Float64 = 60.0          // 暗角羽化
    // ---------------- 特效 ----------------
    public var effectType: Int64 = 0                    // 特效编号
    public var effectAmount: Float64 = 50.0             // 特效强度
    public var effectRadius: Float64 = 8.0              // 特效半径
    public var effectAngle: Float64 = 0.0               // 动感角度
    public var posterizeLevels: Int64 = 8               // 色调分离级数
    public var thresholdValue: Int64 = 128              // 二值化阈值
    public var thresholdAdaptive: Bool = false          // 自适应阈值
    public var sobelOverlay: Bool = false               // Sobel 叠加
    public var pixelSize: Float64 = 12.0                // 像素块大小
    public var duotoneShadow: Int64 = 0xFF182654        // 双色调暗部色
    public var duotoneHighlight: Int64 = 0xFFF4C678     // 双色调亮部色
    public var softGlowThreshold: Float64 = 60.0        // 柔光阈值
    // ---------------- 视觉 ----------------
    public var cvEnabled: Bool = false                  // CV 总开关
    public var cvUseGray: Bool = true                   // 灰度化
    public var grayWeightR: Int64 = 1                   // 灰度红权重
    public var grayWeightG: Int64 = 1                   // 灰度绿权重
    public var grayWeightB: Int64 = 1                   // 灰度蓝权重
    public var meanRadius: Int64 = 0                    // 均值半径
    public var cvGamma: Float64 = 1.0                   // CV 伽马
    public var cvToneFunction: Int64 = 0                // 函数变换
    public var cvToneParam: Int64 = 50                  // 函数参数
    public var faceDetectEnabled: Bool = false          // 人脸检测
    public var faceEnhance: Bool = false                // 人脸增强
    // ---------------- 水印 ----------------
    public var wmEnabled: Bool = false                  // 水印开关
    public var wmText: String = ""                      // 水印文字
    public var wmFontFamily: String = "Microsoft YaHei" // 字体
    public var wmSize: Float64 = 4.0                    // 字号百分比
    public var wmColor: Int64 = 0xD2FFFFFF              // ARGB 颜色
    public var wmOpacity: Float64 = 70.0                // 不透明度
    public var wmPosition: Int64 = 8                    // 九宫格位置
    public var wmRotation: Float64 = 0.0                // 旋转
    public var wmMargin: Float64 = 3.0                  // 边距
    public var wmTile: Bool = false                     // 平铺
    public var wmImagePath: String = ""                 // 图片水印
    public var wmImageScale: Float64 = 15.0             // 图片宽度百分比
    // ---------------- 导出 ----------------
    public var exportQuality: Int64 = 95                // JPEG 质量
    public var exportFormat: String = "jpg"             // 导出格式
    public var exportKeepMetadata: Bool = true          // 保留元数据
    public var exportFileNamePattern: String = "%name%_%film%" // 文件名模板

    public init() {                                     // 默认构造
        // 八色区逐个初始化：Array 的 repeat 共享引用，必须替换成独立对象
        var i: Int64 = 0                                // 游标
        while (i < XU_HSL_BANDS) { hsl[i] = XuHslBand(); i++ } // 独立色区
    }

    // 深拷贝：撤销栈、预设、自检都靠它。
    public func cloneParams(): XuParams {               // 复制参数
        let p = XuParams()                              // 新参数
        p.quarterTurns = quarterTurns; p.straighten = straighten // 几何
        p.flipH = flipH; p.flipV = flipV                // 翻转
        p.cropEnabled = cropEnabled; p.cropX = cropX; p.cropY = cropY; p.cropW = cropW; p.cropH = cropH // 裁剪
        p.resizeEnabled = resizeEnabled; p.resizeWidth = resizeWidth; p.resizeHeight = resizeHeight // 缩放
        p.resizeKeepAspect = resizeKeepAspect; p.colorSpace = colorSpace // 其它几何
        p.temperature = temperature; p.tint = tint; p.wbEnabled = wbEnabled // 白平衡
        p.wbShiftR = wbShiftR; p.wbShiftG = wbShiftG; p.wbShiftB = wbShiftB // 微调
        p.exposure = exposure; p.contrast = contrast; p.highlights = highlights // 明暗
        p.shadows = shadows; p.whites = whites; p.blacks = blacks; p.brightness = brightness // 明暗
        p.gamma = gamma; p.blackPoint = blackPoint; p.whitePoint = whitePoint // 黑白场
        p.curve = curve.cloneSet()                      // 曲线深拷贝
        p.saturation = saturation; p.vibrance = vibrance; p.hueShift = hueShift // 颜色
        p.colorBalanceShadow = [colorBalanceShadow[0], colorBalanceShadow[1], colorBalanceShadow[2]] // 阴影平衡
        p.colorBalanceMid = [colorBalanceMid[0], colorBalanceMid[1], colorBalanceMid[2]] // 中间调
        p.colorBalanceHigh = [colorBalanceHigh[0], colorBalanceHigh[1], colorBalanceHigh[2]] // 高光
        p.splitToneEnabled = splitToneEnabled; p.splitShadowHue = splitShadowHue; p.splitShadowSat = splitShadowSat // 分离色调
        p.splitHighlightHue = splitHighlightHue; p.splitHighlightSat = splitHighlightSat; p.splitBalance = splitBalance // 分离色调
        var i: Int64 = 0                                // 游标复位
        while (i < XU_HSL_BANDS) {                      // 八色区
            let b = XuHslBand()                         // 新色区
            b.hue = hsl[i].hue; b.saturation = hsl[i].saturation; b.luminance = hsl[i].luminance // 复制
            p.hsl[i] = b                                // 写回
            i++                                         // 下一个
        }
        p.clarity = clarity; p.dehaze = dehaze; p.texture = texture // 细节
        p.sharpenAmount = sharpenAmount; p.sharpenRadius = sharpenRadius; p.sharpenThreshold = sharpenThreshold // 锐化
        p.denoiseLuma = denoiseLuma; p.denoiseChroma = denoiseChroma // 降噪
        p.filmStock = filmStock; p.filmStrength = filmStrength; p.filmExposure = filmExposure // 胶片
        p.autoExposure = autoExposure; p.printStock = printStock; p.printExposure = printExposure // 相纸
        p.printY = printY; p.printM = printM; p.preflash = preflash // 滤镜与预闪
        p.grainEnabled = grainEnabled; p.grainAmount = grainAmount; p.grainSize = grainSize // 颗粒
        p.grainRoughness = grainRoughness; p.grainColor = grainColor // 颗粒
        p.halationEnabled = halationEnabled; p.halationAmount = halationAmount; p.halationScale = halationScale // 光晕
        p.halationProtect = halationProtect // 光晕
        p.glareEnabled = glareEnabled; p.glareAmount = glareAmount; p.glareThreshold = glareThreshold // 眩光
        p.diffusionEnabled = diffusionEnabled; p.diffusionType = diffusionType; p.diffusionStrength = diffusionStrength // 柔光
        p.contrastMaskEnabled = contrastMaskEnabled; p.contrastMaskHighlights = contrastMaskHighlights // 遮罩
        p.contrastMaskShadows = contrastMaskShadows // 遮罩
        p.sceneLatitudeEnabled = sceneLatitudeEnabled; p.sceneHighRoom = sceneHighRoom // 宽容度
        p.sceneShadowRoom = sceneShadowRoom; p.sceneRolloff = sceneRolloff // 宽容度
        p.lensBlur = lensBlur; p.edrEnabled = edrEnabled // 柔化与 EDR
        p.vignetteEnabled = vignetteEnabled; p.vignetteAmount = vignetteAmount // 暗角
        p.vignetteMidpoint = vignetteMidpoint; p.vignetteFeather = vignetteFeather // 暗角
        p.effectType = effectType; p.effectAmount = effectAmount; p.effectRadius = effectRadius // 特效
        p.effectAngle = effectAngle; p.posterizeLevels = posterizeLevels; p.thresholdValue = thresholdValue // 特效
        p.thresholdAdaptive = thresholdAdaptive; p.sobelOverlay = sobelOverlay; p.pixelSize = pixelSize // 特效
        p.duotoneShadow = duotoneShadow; p.duotoneHighlight = duotoneHighlight; p.softGlowThreshold = softGlowThreshold // 特效
        p.cvEnabled = cvEnabled; p.cvUseGray = cvUseGray // 视觉
        p.grayWeightR = grayWeightR; p.grayWeightG = grayWeightG; p.grayWeightB = grayWeightB // 灰度权重
        p.meanRadius = meanRadius; p.cvGamma = cvGamma // 均值与伽马
        p.cvToneFunction = cvToneFunction; p.cvToneParam = cvToneParam // 函数变换
        p.faceDetectEnabled = faceDetectEnabled; p.faceEnhance = faceEnhance // 人脸
        p.wmEnabled = wmEnabled; p.wmText = wmText; p.wmFontFamily = wmFontFamily // 水印
        p.wmSize = wmSize; p.wmColor = wmColor; p.wmOpacity = wmOpacity // 水印
        p.wmPosition = wmPosition; p.wmRotation = wmRotation; p.wmMargin = wmMargin // 水印
        p.wmTile = wmTile; p.wmImagePath = wmImagePath; p.wmImageScale = wmImageScale // 水印
        p.exportQuality = exportQuality; p.exportFormat = exportFormat // 导出
        p.exportKeepMetadata = exportKeepMetadata; p.exportFileNamePattern = exportFileNamePattern // 导出
        return p                                        // 返回副本
    }

    // 参数相等：序列化后比较，简单可靠。
    public func equalTo(other: XuParams): Bool {        // 参数比较
        return paramsToJson(this) == paramsToJson(other) // 字符串比较
    }
}

// 参数写 JSON：字段顺序与规格一致，便于人工核对。
public func paramsToJson(p: XuParams): String {         // 序列化参数
    let sb = StringBuilder()                            // 结果
    sb.append("{")                                      // 对象开始
    var first = true                                    // 首字段标记
    // 内部小函数：写键（自动逗号）
    func key(k: String): Unit {                         // 写键
        if (!first) { sb.append(",") }                  // 非首个加逗号
        first = false                                   // 标记
        sb.append("\"" + k + "\":")                     // 键与冒号
    }
    // 内部小函数：写数字
    func num(k: String, v: Float64): Unit {             // 写数字
        key(k)                                          // 键
        sb.append(numStr(v))                            // 值
    }
    // 内部小函数：写布尔
    func boo(k: String, v: Bool): Unit {                // 写布尔
        key(k)                                          // 键
        sb.append(if (v) { "true" } else { "false" })   // 值
    }
    // 内部小函数：写字符串
    func str(k: String, v: String): Unit {              // 写字符串
        key(k)                                          // 键
        sb.append("\"" + jsonEscape(v) + "\"")          // 值
    }
    // 内部小函数：写三元数组
    func tri(k: String, v: Array<Float64>): Unit {      // 写三元组
        key(k)                                          // 键
        sb.append("[" + numStr(v[0]) + "," + numStr(v[1]) + "," + numStr(v[2]) + "]") // 数组
    }
    // 内部小函数：写曲线点数组（不含键名）
    func curvePoints(c: XuCurve): Unit {                // 写曲线数组
        c.normalize()                                   // 先规范化
        sb.append("[")                                  // 数组开始
        var i: Int64 = 0                                // 游标
        while (i < c.count) {                           // 逐点
            if (i > 0) { sb.append(",") }               // 逗号
            sb.append("{\"x\":" + numStr(c.xs[i]) + ",\"y\":" + numStr(c.ys[i]) + "}") // 点对象
            i++                                         // 下一个
        }
        sb.append("]")                                  // 数组结束
    }
    // 几何字段
    num("quarterTurns", Float64(p.quarterTurns)); num("straighten", p.straighten) // 旋转与校正
    boo("flipH", p.flipH); boo("flipV", p.flipV); boo("cropEnabled", p.cropEnabled) // 翻转与裁剪
    num("cropX", p.cropX); num("cropY", p.cropY); num("cropW", p.cropW); num("cropH", p.cropH) // 裁剪框
    boo("resizeEnabled", p.resizeEnabled); num("resizeWidth", Float64(p.resizeWidth)) // 缩放
    num("resizeHeight", Float64(p.resizeHeight)); boo("resizeKeepAspect", p.resizeKeepAspect) // 缩放
    str("colorSpace", p.colorSpace)                     // 色彩空间
    // 白平衡
    num("temperature", p.temperature); num("tint", p.tint); boo("wbEnabled", p.wbEnabled) // 白平衡
    num("wbShiftR", p.wbShiftR); num("wbShiftG", p.wbShiftG); num("wbShiftB", p.wbShiftB) // 微调
    // 明暗
    num("exposure", p.exposure); num("contrast", p.contrast); num("highlights", p.highlights) // 影调
    num("shadows", p.shadows); num("whites", p.whites); num("blacks", p.blacks) // 影调
    num("brightness", p.brightness); num("gamma", p.gamma) // 亮度伽马
    num("blackPoint", p.blackPoint); num("whitePoint", p.whitePoint) // 黑白场
    // 曲线对象
    key("curve"); sb.append("{")                        // 曲线开始
    sb.append("\"enabled\":" + (if (p.curve.enabled) { "true" } else { "false" })) // 开关
    sb.append(",\"rgb\":"); curvePoints(p.curve.rgb)    // 主曲线
    sb.append(",\"red\":"); curvePoints(p.curve.red)    // 红
    sb.append(",\"green\":"); curvePoints(p.curve.green) // 绿
    sb.append(",\"blue\":"); curvePoints(p.curve.blue)  // 蓝
    sb.append("}")                                      // 曲线结束
    first = false                                       // 已写曲线
    // 颜色
    num("saturation", p.saturation); num("vibrance", p.vibrance); num("hueShift", p.hueShift) // 颜色
    tri("colorBalanceShadow", p.colorBalanceShadow); tri("colorBalanceMid", p.colorBalanceMid) // 平衡
    tri("colorBalanceHigh", p.colorBalanceHigh)         // 高光平衡
    boo("splitToneEnabled", p.splitToneEnabled); num("splitShadowHue", p.splitShadowHue) // 分离色调
    num("splitShadowSat", p.splitShadowSat); num("splitHighlightHue", p.splitHighlightHue) // 分离色调
    num("splitHighlightSat", p.splitHighlightSat); num("splitBalance", p.splitBalance) // 分离色调
    key("hsl"); sb.append("[")                          // 八色区开始
    var i: Int64 = 0                                    // 游标
    while (i < XU_HSL_BANDS) {                          // 逐区
        if (i > 0) { sb.append(",") }                   // 逗号
        sb.append("[" + numStr(p.hsl[i].hue) + "," + numStr(p.hsl[i].saturation) + "," + numStr(p.hsl[i].luminance) + "]") // 三元组
        i++                                             // 下一个
    }
    sb.append("]")                                      // 八色区结束
    // 细节
    num("clarity", p.clarity); num("dehaze", p.dehaze); num("texture", p.texture) // 细节
    num("sharpenAmount", p.sharpenAmount); num("sharpenRadius", p.sharpenRadius) // 锐化
    num("sharpenThreshold", p.sharpenThreshold); num("denoiseLuma", p.denoiseLuma) // 锐化降噪
    num("denoiseChroma", p.denoiseChroma)               // 降噪
    // 胶片
    str("filmStock", p.filmStock); num("filmStrength", p.filmStrength) // 胶片
    num("filmExposure", p.filmExposure); boo("autoExposure", p.autoExposure) // 胶片曝光
    str("printStock", p.printStock); num("printExposure", p.printExposure) // 相纸
    num("printY", p.printY); num("printM", p.printM); num("preflash", p.preflash) // 滤镜预闪
    boo("grainEnabled", p.grainEnabled); num("grainAmount", p.grainAmount) // 颗粒
    num("grainSize", p.grainSize); num("grainRoughness", p.grainRoughness); num("grainColor", p.grainColor) // 颗粒
    boo("halationEnabled", p.halationEnabled); num("halationAmount", p.halationAmount) // 光晕
    num("halationScale", p.halationScale); num("halationProtect", p.halationProtect) // 光晕
    boo("glareEnabled", p.glareEnabled); num("glareAmount", p.glareAmount); num("glareThreshold", p.glareThreshold) // 眩光
    boo("diffusionEnabled", p.diffusionEnabled); num("diffusionType", Float64(p.diffusionType)) // 柔光
    num("diffusionStrength", p.diffusionStrength) // 柔光
    boo("contrastMaskEnabled", p.contrastMaskEnabled); num("contrastMaskHighlights", p.contrastMaskHighlights) // 遮罩
    num("contrastMaskShadows", p.contrastMaskShadows)   // 遮罩
    boo("sceneLatitudeEnabled", p.sceneLatitudeEnabled); num("sceneHighRoom", p.sceneHighRoom) // 宽容度
    num("sceneShadowRoom", p.sceneShadowRoom); num("sceneRolloff", p.sceneRolloff) // 宽容度
    num("lensBlur", p.lensBlur); boo("edrEnabled", p.edrEnabled) // 柔化
    boo("vignetteEnabled", p.vignetteEnabled); num("vignetteAmount", p.vignetteAmount) // 暗角
    num("vignetteMidpoint", p.vignetteMidpoint); num("vignetteFeather", p.vignetteFeather) // 暗角
    // 特效
    num("effectType", Float64(p.effectType)); num("effectAmount", p.effectAmount) // 特效
    num("effectRadius", p.effectRadius); num("effectAngle", p.effectAngle) // 特效
    num("posterizeLevels", Float64(p.posterizeLevels)); num("thresholdValue", Float64(p.thresholdValue)) // 特效
    boo("thresholdAdaptive", p.thresholdAdaptive); boo("sobelOverlay", p.sobelOverlay) // 特效
    num("pixelSize", p.pixelSize); num("duotoneShadow", Float64(p.duotoneShadow)) // 特效
    num("duotoneHighlight", Float64(p.duotoneHighlight)); num("softGlowThreshold", p.softGlowThreshold) // 特效
    // 视觉
    boo("cvEnabled", p.cvEnabled); boo("cvUseGray", p.cvUseGray) // CV
    num("grayWeightR", Float64(p.grayWeightR)); num("grayWeightG", Float64(p.grayWeightG)) // 灰度权重
    num("grayWeightB", Float64(p.grayWeightB)); num("meanRadius", Float64(p.meanRadius)) // 灰度权重
    num("cvGamma", p.cvGamma); num("cvToneFunction", Float64(p.cvToneFunction)) // CV 伽马
    num("cvToneParam", Float64(p.cvToneParam)) // CV 参数
    boo("faceDetectEnabled", p.faceDetectEnabled); boo("faceEnhance", p.faceEnhance) // 人脸
    // 水印
    boo("wmEnabled", p.wmEnabled); str("wmText", p.wmText); str("wmFontFamily", p.wmFontFamily) // 水印
    num("wmSize", p.wmSize); num("wmColor", Float64(p.wmColor)); num("wmOpacity", p.wmOpacity) // 水印
    num("wmPosition", Float64(p.wmPosition)); num("wmRotation", p.wmRotation); num("wmMargin", p.wmMargin) // 水印
    boo("wmTile", p.wmTile); str("wmImagePath", p.wmImagePath); num("wmImageScale", p.wmImageScale) // 水印
    // 导出
    num("exportQuality", Float64(p.exportQuality)); str("exportFormat", p.exportFormat) // 导出
    boo("exportKeepMetadata", p.exportKeepMetadata); str("exportFileNamePattern", p.exportFileNamePattern) // 导出
    sb.append("}")                                      // 对象结束
    return sb.toString()                                // 返回 JSON
}

// 从 JSON 读参数：缺失字段保留当前值。
public func paramsFromJson(p: XuParams, j: Json): Unit { // 反序列化参数
    p.quarterTurns = Int64(j.numOf("quarterTurns", Float64(p.quarterTurns))) // 旋转
    p.straighten = j.numOf("straighten", p.straighten) // 校正
    p.flipH = j.boolOf("flipH", p.flipH); p.flipV = j.boolOf("flipV", p.flipV) // 翻转
    p.cropEnabled = j.boolOf("cropEnabled", p.cropEnabled) // 裁剪
    p.cropX = j.numOf("cropX", p.cropX); p.cropY = j.numOf("cropY", p.cropY) // 裁剪
    p.cropW = j.numOf("cropW", p.cropW); p.cropH = j.numOf("cropH", p.cropH) // 裁剪
    p.resizeEnabled = j.boolOf("resizeEnabled", p.resizeEnabled) // 缩放
    p.resizeWidth = Int64(j.numOf("resizeWidth", Float64(p.resizeWidth))) // 宽
    p.resizeHeight = Int64(j.numOf("resizeHeight", Float64(p.resizeHeight))) // 高
    p.resizeKeepAspect = j.boolOf("resizeKeepAspect", p.resizeKeepAspect) // 比例
    p.colorSpace = j.strOf("colorSpace", p.colorSpace) // 色彩空间
    p.temperature = j.numOf("temperature", p.temperature); p.tint = j.numOf("tint", p.tint) // 白平衡
    p.wbEnabled = j.boolOf("wbEnabled", p.wbEnabled) // 白平衡开关
    p.wbShiftR = j.numOf("wbShiftR", p.wbShiftR); p.wbShiftG = j.numOf("wbShiftG", p.wbShiftG) // 微调
    p.wbShiftB = j.numOf("wbShiftB", p.wbShiftB) // 微调
    p.exposure = j.numOf("exposure", p.exposure); p.contrast = j.numOf("contrast", p.contrast) // 影调
    p.highlights = j.numOf("highlights", p.highlights); p.shadows = j.numOf("shadows", p.shadows) // 影调
    p.whites = j.numOf("whites", p.whites); p.blacks = j.numOf("blacks", p.blacks) // 影调
    p.brightness = j.numOf("brightness", p.brightness); p.gamma = j.numOf("gamma", p.gamma) // 亮度伽马
    p.blackPoint = j.numOf("blackPoint", p.blackPoint); p.whitePoint = j.numOf("whitePoint", p.whitePoint) // 黑白场
    let cv = j.objOf("curve")                           // 曲线对象
    if (cv.kind == 5) {                                 // 有效
        p.curve.enabled = cv.boolOf("enabled", p.curve.enabled) // 开关
        readCurve(p.curve.rgb, cv.get("rgb"))           // 主曲线
        readCurve(p.curve.red, cv.get("red"))           // 红
        readCurve(p.curve.green, cv.get("green"))       // 绿
        readCurve(p.curve.blue, cv.get("blue"))         // 蓝
    }
    p.saturation = j.numOf("saturation", p.saturation); p.vibrance = j.numOf("vibrance", p.vibrance) // 颜色
    p.hueShift = j.numOf("hueShift", p.hueShift)        // 色相
    readTriple(p.colorBalanceShadow, j, "colorBalanceShadow") // 阴影平衡
    readTriple(p.colorBalanceMid, j, "colorBalanceMid") // 中间调
    readTriple(p.colorBalanceHigh, j, "colorBalanceHigh") // 高光
    p.splitToneEnabled = j.boolOf("splitToneEnabled", p.splitToneEnabled) // 分离色调
    p.splitShadowHue = j.numOf("splitShadowHue", p.splitShadowHue) // 阴影色相
    p.splitShadowSat = j.numOf("splitShadowSat", p.splitShadowSat) // 阴影饱和
    p.splitHighlightHue = j.numOf("splitHighlightHue", p.splitHighlightHue) // 高光色相
    p.splitHighlightSat = j.numOf("splitHighlightSat", p.splitHighlightSat) // 高光饱和
    p.splitBalance = j.numOf("splitBalance", p.splitBalance) // 平衡
    let hsl = j.get("hsl")                              // 八色区
    if (hsl.kind == 4) {                                // 数组
        var i: Int64 = 0                                // 游标
        while (i < hsl.arr.size && i < XU_HSL_BANDS) {  // 逐区
            let b = hsl.arr[i]                          // 三元数组
            if (b.kind == 4 && b.arr.size >= 3) {       // 合法
                p.hsl[i].hue = b.arr[0].num; p.hsl[i].saturation = b.arr[1].num; p.hsl[i].luminance = b.arr[2].num // 读取
            }
            i++                                         // 下一个
        }
    }
    p.clarity = j.numOf("clarity", p.clarity); p.dehaze = j.numOf("dehaze", p.dehaze) // 细节
    p.texture = j.numOf("texture", p.texture)           // 纹理
    p.sharpenAmount = j.numOf("sharpenAmount", p.sharpenAmount) // 锐化
    p.sharpenRadius = j.numOf("sharpenRadius", p.sharpenRadius) // 锐化半径
    p.sharpenThreshold = j.numOf("sharpenThreshold", p.sharpenThreshold) // 锐化阈值
    p.denoiseLuma = j.numOf("denoiseLuma", p.denoiseLuma) // 亮度降噪
    p.denoiseChroma = j.numOf("denoiseChroma", p.denoiseChroma) // 色彩降噪
    p.filmStock = j.strOf("filmStock", p.filmStock); p.filmStrength = j.numOf("filmStrength", p.filmStrength) // 胶片
    p.filmExposure = j.numOf("filmExposure", p.filmExposure); p.autoExposure = j.boolOf("autoExposure", p.autoExposure) // 曝光
    p.printStock = j.strOf("printStock", p.printStock); p.printExposure = j.numOf("printExposure", p.printExposure) // 相纸
    p.printY = j.numOf("printY", p.printY); p.printM = j.numOf("printM", p.printM) // 滤镜
    p.preflash = j.numOf("preflash", p.preflash)        // 预闪
    p.grainEnabled = j.boolOf("grainEnabled", p.grainEnabled); p.grainAmount = j.numOf("grainAmount", p.grainAmount) // 颗粒
    p.grainSize = j.numOf("grainSize", p.grainSize); p.grainRoughness = j.numOf("grainRoughness", p.grainRoughness) // 颗粒
    p.grainColor = j.numOf("grainColor", p.grainColor)  // 颗粒彩色
    p.halationEnabled = j.boolOf("halationEnabled", p.halationEnabled) // 光晕
    p.halationAmount = j.numOf("halationAmount", p.halationAmount); p.halationScale = j.numOf("halationScale", p.halationScale) // 光晕
    p.halationProtect = j.numOf("halationProtect", p.halationProtect) // 光晕
    p.glareEnabled = j.boolOf("glareEnabled", p.glareEnabled); p.glareAmount = j.numOf("glareAmount", p.glareAmount) // 眩光
    p.glareThreshold = j.numOf("glareThreshold", p.glareThreshold) // 眩光
    p.diffusionEnabled = j.boolOf("diffusionEnabled", p.diffusionEnabled) // 柔光
    p.diffusionType = Int64(j.numOf("diffusionType", Float64(p.diffusionType))) // 柔光类型
    p.diffusionStrength = j.numOf("diffusionStrength", p.diffusionStrength) // 柔光强度
    p.contrastMaskEnabled = j.boolOf("contrastMaskEnabled", p.contrastMaskEnabled) // 遮罩
    p.contrastMaskHighlights = j.numOf("contrastMaskHighlights", p.contrastMaskHighlights) // 遮罩
    p.contrastMaskShadows = j.numOf("contrastMaskShadows", p.contrastMaskShadows) // 遮罩
    p.sceneLatitudeEnabled = j.boolOf("sceneLatitudeEnabled", p.sceneLatitudeEnabled) // 宽容度
    p.sceneHighRoom = j.numOf("sceneHighRoom", p.sceneHighRoom) // 宽容度
    p.sceneShadowRoom = j.numOf("sceneShadowRoom", p.sceneShadowRoom) // 宽容度
    p.sceneRolloff = j.numOf("sceneRolloff", p.sceneRolloff) // 宽容度
    p.lensBlur = j.numOf("lensBlur", p.lensBlur); p.edrEnabled = j.boolOf("edrEnabled", p.edrEnabled) // 柔化
    p.vignetteEnabled = j.boolOf("vignetteEnabled", p.vignetteEnabled) // 暗角
    p.vignetteAmount = j.numOf("vignetteAmount", p.vignetteAmount) // 暗角
    p.vignetteMidpoint = j.numOf("vignetteMidpoint", p.vignetteMidpoint) // 暗角
    p.vignetteFeather = j.numOf("vignetteFeather", p.vignetteFeather) // 暗角
    p.effectType = Int64(j.numOf("effectType", Float64(p.effectType))) // 特效
    p.effectAmount = j.numOf("effectAmount", p.effectAmount); p.effectRadius = j.numOf("effectRadius", p.effectRadius) // 特效
    p.effectAngle = j.numOf("effectAngle", p.effectAngle) // 特效
    p.posterizeLevels = Int64(j.numOf("posterizeLevels", Float64(p.posterizeLevels))) // 特效
    p.thresholdValue = Int64(j.numOf("thresholdValue", Float64(p.thresholdValue))) // 阈值
    p.thresholdAdaptive = j.boolOf("thresholdAdaptive", p.thresholdAdaptive) // 自适应
    p.sobelOverlay = j.boolOf("sobelOverlay", p.sobelOverlay) // Sobel 叠加
    p.pixelSize = j.numOf("pixelSize", p.pixelSize)     // 像素块
    p.duotoneShadow = Int64(j.numOf("duotoneShadow", Float64(p.duotoneShadow))) // 暗部色
    p.duotoneHighlight = Int64(j.numOf("duotoneHighlight", Float64(p.duotoneHighlight))) // 亮部色
    p.softGlowThreshold = j.numOf("softGlowThreshold", p.softGlowThreshold) // 柔光阈值
    p.cvEnabled = j.boolOf("cvEnabled", p.cvEnabled); p.cvUseGray = j.boolOf("cvUseGray", p.cvUseGray) // CV
    p.grayWeightR = Int64(j.numOf("grayWeightR", Float64(p.grayWeightR))) // 灰度权重
    p.grayWeightG = Int64(j.numOf("grayWeightG", Float64(p.grayWeightG))) // 灰度权重
    p.grayWeightB = Int64(j.numOf("grayWeightB", Float64(p.grayWeightB))) // 灰度权重
    p.meanRadius = Int64(j.numOf("meanRadius", Float64(p.meanRadius))) // 均值半径
    p.cvGamma = j.numOf("cvGamma", p.cvGamma)           // CV 伽马
    p.cvToneFunction = Int64(j.numOf("cvToneFunction", Float64(p.cvToneFunction))) // 函数
    p.cvToneParam = Int64(j.numOf("cvToneParam", Float64(p.cvToneParam))) // 参数
    p.faceDetectEnabled = j.boolOf("faceDetectEnabled", p.faceDetectEnabled) // 人脸检测
    p.faceEnhance = j.boolOf("faceEnhance", p.faceEnhance) // 人脸增强
    p.wmEnabled = j.boolOf("wmEnabled", p.wmEnabled); p.wmText = j.strOf("wmText", p.wmText) // 水印
    p.wmFontFamily = j.strOf("wmFontFamily", p.wmFontFamily); p.wmSize = j.numOf("wmSize", p.wmSize) // 水印
    p.wmColor = Int64(j.numOf("wmColor", Float64(p.wmColor))) // 水印颜色
    p.wmOpacity = j.numOf("wmOpacity", p.wmOpacity); p.wmPosition = Int64(j.numOf("wmPosition", Float64(p.wmPosition))) // 水印
    p.wmRotation = j.numOf("wmRotation", p.wmRotation); p.wmMargin = j.numOf("wmMargin", p.wmMargin) // 水印
    p.wmTile = j.boolOf("wmTile", p.wmTile); p.wmImagePath = j.strOf("wmImagePath", p.wmImagePath) // 水印
    p.wmImageScale = j.numOf("wmImageScale", p.wmImageScale) // 图片水印比例
    p.exportQuality = Int64(j.numOf("exportQuality", Float64(p.exportQuality))) // 导出质量
    p.exportFormat = j.strOf("exportFormat", p.exportFormat) // 导出格式
    p.exportKeepMetadata = j.boolOf("exportKeepMetadata", p.exportKeepMetadata) // 元数据
    p.exportFileNamePattern = j.strOf("exportFileNamePattern", p.exportFileNamePattern) // 模板
}

// 读一条曲线数组：元素是 {x,y} 对象。
func readCurve(c: XuCurve, arr: Json): Unit {           // 曲线反序列化
    if (arr.kind != 4 || arr.arr.size < 2) { return }   // 非法保留原值
    var n = arr.arr.size                                // 点数
    if (n > XU_MAX_CURVE_POINTS) { n = XU_MAX_CURVE_POINTS } // 截断
    var k: Int64 = 0                                    // 实际写入
    var i: Int64 = 0                                    // 游标
    while (i < n) {                                     // 逐点
        let pt = arr.arr[i]                             // 点对象
        if (pt.kind == 5) {                             // 合法
            c.xs[k] = pt.numOf("x", 0.0)                // X
            c.ys[k] = pt.numOf("y", 0.0)                // Y
            k++                                         // 计数
        }
        i++                                             // 下一个
    }
    if (k >= 2) { c.count = k; c.normalize() }          // 写回并规范化
}

// 读三元数组：缺失或非法时保留原值。
func readTriple(v: Array<Float64>, j: Json, key: String): Unit { // 三元组反序列化
    let a = j.get(key)                                  // 成员
    if (a.kind != 4 || a.arr.size < 3) { return }       // 非法
    v[0] = a.arr[0].num; v[1] = a.arr[1].num; v[2] = a.arr[2].num // 逐项
}

// -----------------------------------------------------------------------------
// 内置预设：8 个，数值与 shared/data/presets.json 完全一致。
// -----------------------------------------------------------------------------
public let BUILTIN_PRESET_NAMES: Array<String> = [     // 预设名称表
    "自然通透", "电影青橙", "黑白经典", "暖阳胶片", "冷调风光", "高对比街拍", "柔光人像", "赛博霓虹"
]

// 把某个内置预设套到参数上：先复位再覆盖。
public func applyBuiltinPreset(name: String, p: XuParams): Bool { // 套内置预设
    let base = XuParams()                               // 默认参数
    copyInto(base, p)                                   // 先复位
    if (name == "自然通透") {                           // 自然通透
        p.exposure = 0.15; p.contrast = 12.0; p.highlights = -18.0; p.shadows = 22.0 // 影调
        p.saturation = 6.0; p.vibrance = 18.0; p.clarity = 10.0 // 颜色细节
        p.sharpenAmount = 35.0; p.denoiseLuma = 10.0 // 锐化降噪
        p.vignetteEnabled = true; p.vignetteAmount = 12.0 // 暗角
        return true                                     // 成功
    }
    if (name == "电影青橙") {                           // 电影青橙
        p.contrast = 18.0; p.highlights = -25.0; p.shadows = 18.0; p.saturation = -8.0 // 影调
        p.colorBalanceShadow = [0.0, 4.0, 14.0]; p.colorBalanceHigh = [12.0, 4.0, 0.0] // 平衡
        p.splitToneEnabled = true; p.splitShadowHue = 200.0; p.splitShadowSat = 22.0 // 分离色调
        p.splitHighlightHue = 35.0; p.splitHighlightSat = 18.0 // 高光分离
        p.filmStock = "kodak_portra_400"; p.filmStrength = 0.6 // 胶片
        p.grainEnabled = true; p.grainAmount = 14.0 // 颗粒
        p.vignetteEnabled = true; p.vignetteAmount = 22.0 // 暗角
        return true                                     // 成功
    }
    if (name == "黑白经典") {                           // 黑白经典
        p.saturation = -100.0; p.contrast = 26.0; p.highlights = -20.0; p.shadows = 14.0 // 影调
        p.clarity = 22.0; p.filmStock = "kodak_trix_400"; p.filmStrength = 0.85 // 胶片
        p.grainEnabled = true; p.grainAmount = 30.0; p.grainSize = 1.2 // 颗粒
        p.vignetteEnabled = true; p.vignetteAmount = 28.0 // 暗角
        return true                                     // 成功
    }
    if (name == "暖阳胶片") {                           // 暖阳胶片
        p.temperature = 5600.0; p.tint = 6.0; p.exposure = 0.25 // 白平衡曝光
        p.contrast = 10.0; p.saturation = 10.0 // 影调
        p.filmStock = "kodak_gold_200"; p.filmStrength = 0.9 // 胶片
        p.halationEnabled = true; p.halationAmount = 26.0 // 光晕
        p.grainEnabled = true; p.grainAmount = 20.0 // 颗粒
        p.glareEnabled = true; p.glareAmount = 12.0 // 眩光
        return true                                     // 成功
    }
    if (name == "冷调风光") {                           // 冷调风光
        p.temperature = 7200.0; p.contrast = 20.0; p.highlights = -30.0; p.shadows = 26.0 // 影调
        p.vibrance = 24.0; p.clarity = 26.0; p.dehaze = 18.0 // 颜色细节
        p.filmStock = "fujifilm_velvia_50"; p.filmStrength = 0.55 // 胶片
        p.vignetteEnabled = true; p.vignetteAmount = 16.0 // 暗角
        return true                                     // 成功
    }
    if (name == "高对比街拍") {                         // 高对比街拍
        p.contrast = 34.0; p.highlights = -35.0; p.shadows = 10.0; p.blacks = -25.0 // 影调
        p.clarity = 30.0; p.saturation = -5.0 // 细节
        p.grainEnabled = true; p.grainAmount = 22.0 // 颗粒
        p.filmStock = "cinestill_800t"; p.filmStrength = 0.4 // 胶片
        p.vignetteEnabled = true; p.vignetteAmount = 30.0 // 暗角
        return true                                     // 成功
    }
    if (name == "柔光人像") {                           // 柔光人像
        p.exposure = 0.2; p.highlights = -12.0; p.shadows = 16.0; p.vibrance = 10.0 // 影调
        p.clarity = -8.0 // 清晰度
        p.diffusionEnabled = true; p.diffusionType = 0; p.diffusionStrength = 28.0 // 柔光
        p.filmStock = "kodak_portra_400"; p.filmStrength = 0.75 // 胶片
        p.faceEnhance = true                            // 人脸增强
        return true                                     // 成功
    }
    if (name == "赛博霓虹") {                           // 赛博霓虹
        p.contrast = 22.0; p.saturation = 30.0; p.vibrance = 20.0 // 影调
        p.colorBalanceShadow = [10.0, 0.0, 25.0]; p.colorBalanceHigh = [0.0, 0.0, 15.0] // 平衡
        p.splitToneEnabled = true; p.splitShadowHue = 280.0; p.splitShadowSat = 30.0 // 分离色调
        p.splitHighlightHue = 190.0; p.splitHighlightSat = 25.0 // 高光分离
        p.glareEnabled = true; p.glareAmount = 30.0 // 眩光
        p.grainEnabled = true; p.grainAmount = 18.0 // 颗粒
        return true                                     // 成功
    }
    return false                                        // 未找到
}

// 把源参数整体复制到目标：预设复位用。
public func copyInto(src: XuParams, dst: XuParams): Unit { // 参数复制
    let tmp = src.cloneParams()                         // 先克隆避免自复制
    copyFields(tmp, dst)                                // 逐字段搬运
}

// 逐字段搬运：手工写虽然长，但比反射可靠一万倍。
public func copyFields(src: XuParams, dst: XuParams): Unit { // 字段搬运
    dst.quarterTurns = src.quarterTurns; dst.straighten = src.straighten // 几何
    dst.flipH = src.flipH; dst.flipV = src.flipV // 翻转
    dst.cropEnabled = src.cropEnabled; dst.cropX = src.cropX; dst.cropY = src.cropY // 裁剪
    dst.cropW = src.cropW; dst.cropH = src.cropH // 裁剪
    dst.resizeEnabled = src.resizeEnabled; dst.resizeWidth = src.resizeWidth // 缩放
    dst.resizeHeight = src.resizeHeight; dst.resizeKeepAspect = src.resizeKeepAspect // 缩放
    dst.colorSpace = src.colorSpace                     // 色彩空间
    dst.temperature = src.temperature; dst.tint = src.tint; dst.wbEnabled = src.wbEnabled // 白平衡
    dst.wbShiftR = src.wbShiftR; dst.wbShiftG = src.wbShiftG; dst.wbShiftB = src.wbShiftB // 微调
    dst.exposure = src.exposure; dst.contrast = src.contrast; dst.highlights = src.highlights // 影调
    dst.shadows = src.shadows; dst.whites = src.whites; dst.blacks = src.blacks // 影调
    dst.brightness = src.brightness; dst.gamma = src.gamma // 亮度伽马
    dst.blackPoint = src.blackPoint; dst.whitePoint = src.whitePoint // 黑白场
    dst.curve = src.curve.cloneSet()                    // 曲线
    dst.saturation = src.saturation; dst.vibrance = src.vibrance; dst.hueShift = src.hueShift // 颜色
    dst.colorBalanceShadow = [src.colorBalanceShadow[0], src.colorBalanceShadow[1], src.colorBalanceShadow[2]] // 平衡
    dst.colorBalanceMid = [src.colorBalanceMid[0], src.colorBalanceMid[1], src.colorBalanceMid[2]] // 平衡
    dst.colorBalanceHigh = [src.colorBalanceHigh[0], src.colorBalanceHigh[1], src.colorBalanceHigh[2]] // 平衡
    dst.splitToneEnabled = src.splitToneEnabled; dst.splitShadowHue = src.splitShadowHue // 分离色调
    dst.splitShadowSat = src.splitShadowSat; dst.splitHighlightHue = src.splitHighlightHue // 分离色调
    dst.splitHighlightSat = src.splitHighlightSat; dst.splitBalance = src.splitBalance // 分离色调
    var i: Int64 = 0                                    // 游标
    while (i < XU_HSL_BANDS) {                          // 八色区
        dst.hsl[i].hue = src.hsl[i].hue; dst.hsl[i].saturation = src.hsl[i].saturation // 复制
        dst.hsl[i].luminance = src.hsl[i].luminance     // 复制
        i++                                             // 下一个
    }
    dst.clarity = src.clarity; dst.dehaze = src.dehaze; dst.texture = src.texture // 细节
    dst.sharpenAmount = src.sharpenAmount; dst.sharpenRadius = src.sharpenRadius // 锐化
    dst.sharpenThreshold = src.sharpenThreshold; dst.denoiseLuma = src.denoiseLuma // 锐化降噪
    dst.denoiseChroma = src.denoiseChroma               // 降噪
    dst.filmStock = src.filmStock; dst.filmStrength = src.filmStrength // 胶片
    dst.filmExposure = src.filmExposure; dst.autoExposure = src.autoExposure // 胶片
    dst.printStock = src.printStock; dst.printExposure = src.printExposure // 相纸
    dst.printY = src.printY; dst.printM = src.printM; dst.preflash = src.preflash // 滤镜预闪
    dst.grainEnabled = src.grainEnabled; dst.grainAmount = src.grainAmount // 颗粒
    dst.grainSize = src.grainSize; dst.grainRoughness = src.grainRoughness; dst.grainColor = src.grainColor // 颗粒
    dst.halationEnabled = src.halationEnabled; dst.halationAmount = src.halationAmount // 光晕
    dst.halationScale = src.halationScale; dst.halationProtect = src.halationProtect // 光晕
    dst.glareEnabled = src.glareEnabled; dst.glareAmount = src.glareAmount // 眩光
    dst.glareThreshold = src.glareThreshold             // 眩光
    dst.diffusionEnabled = src.diffusionEnabled; dst.diffusionType = src.diffusionType // 柔光
    dst.diffusionStrength = src.diffusionStrength       // 柔光
    dst.contrastMaskEnabled = src.contrastMaskEnabled; dst.contrastMaskHighlights = src.contrastMaskHighlights // 遮罩
    dst.contrastMaskShadows = src.contrastMaskShadows   // 遮罩
    dst.sceneLatitudeEnabled = src.sceneLatitudeEnabled; dst.sceneHighRoom = src.sceneHighRoom // 宽容度
    dst.sceneShadowRoom = src.sceneShadowRoom; dst.sceneRolloff = src.sceneRolloff // 宽容度
    dst.lensBlur = src.lensBlur; dst.edrEnabled = src.edrEnabled // 柔化
    dst.vignetteEnabled = src.vignetteEnabled; dst.vignetteAmount = src.vignetteAmount // 暗角
    dst.vignetteMidpoint = src.vignetteMidpoint; dst.vignetteFeather = src.vignetteFeather // 暗角
    dst.effectType = src.effectType; dst.effectAmount = src.effectAmount; dst.effectRadius = src.effectRadius // 特效
    dst.effectAngle = src.effectAngle; dst.posterizeLevels = src.posterizeLevels // 特效
    dst.thresholdValue = src.thresholdValue; dst.thresholdAdaptive = src.thresholdAdaptive // 特效
    dst.sobelOverlay = src.sobelOverlay; dst.pixelSize = src.pixelSize // 特效
    dst.duotoneShadow = src.duotoneShadow; dst.duotoneHighlight = src.duotoneHighlight // 双色调
    dst.softGlowThreshold = src.softGlowThreshold       // 柔光阈值
    dst.cvEnabled = src.cvEnabled; dst.cvUseGray = src.cvUseGray // CV
    dst.grayWeightR = src.grayWeightR; dst.grayWeightG = src.grayWeightG; dst.grayWeightB = src.grayWeightB // 权重
    dst.meanRadius = src.meanRadius; dst.cvGamma = src.cvGamma // 均值伽马
    dst.cvToneFunction = src.cvToneFunction; dst.cvToneParam = src.cvToneParam // 函数
    dst.faceDetectEnabled = src.faceDetectEnabled; dst.faceEnhance = src.faceEnhance // 人脸
    dst.wmEnabled = src.wmEnabled; dst.wmText = src.wmText; dst.wmFontFamily = src.wmFontFamily // 水印
    dst.wmSize = src.wmSize; dst.wmColor = src.wmColor; dst.wmOpacity = src.wmOpacity // 水印
    dst.wmPosition = src.wmPosition; dst.wmRotation = src.wmRotation; dst.wmMargin = src.wmMargin // 水印
    dst.wmTile = src.wmTile; dst.wmImagePath = src.wmImagePath; dst.wmImageScale = src.wmImageScale // 水印
    dst.exportQuality = src.exportQuality; dst.exportFormat = src.exportFormat // 导出
    dst.exportKeepMetadata = src.exportKeepMetadata; dst.exportFileNamePattern = src.exportFileNamePattern // 导出
}
