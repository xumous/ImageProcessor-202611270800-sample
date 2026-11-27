// =============================================================================
// xu_engine.cj —— 渲染流水线、预设、设置、LUT、文件名模板、批处理（作者：徐某）
// 预览与导出共用同一条流水线，顺序写死在这里，谁也别想偷偷改：
// 几何 → 白平衡 → 曝光 → 胶片 → 空间效果 → 明暗/曲线 → 颜色 → 细节
// → 特效 → CV → 颗粒 → 水印 → 色彩空间 → 缩放。
// =============================================================================
package xuvision                                       // 同包

import std.collection.*                                // ArrayList 用于预设与文件列表
import std.env.*                                      // 读取 APPDATA
import std.math.*                                     // abs/pow/maxF 等
import std.time.*                                     // 时间

// 设置结构：全部持久化到 settings.json。
public class XuSettings {                              // 设置
    public var theme: Int64 = 1                        // 主题 0..7
    public var glassOpacity: Int64 = 82                // 玻璃透明度
    public var previewEdge: Int64 = 1000               // 预览长边
    public var threads: Int64 = 0                      // 线程数（0 自动）
    public var undoLevels: Int64 = 60                  // 撤销层数
    public var exportDir: String = ""                  // 导出目录
    public var recent: ArrayList<String> = ArrayList<String>() // 最近文件
    public var windowW: Int64 = 1360                   // 窗口宽
    public var windowH: Int64 = 860                    // 窗口高
    public var exportFormat: String = "jpg"            // 默认格式
    public var exportQuality: Int64 = 95               // 默认质量
}

// 一个预设：名称、是否内置、参数快照。
public class XuPreset {                                // 预设
    public var name: String = ""                       // 名称
    public var builtin: Bool = false                   // 内置标记
    public var params: XuParams = XuParams()           // 参数
}

// 渲染结果：图像、耗时、人脸、是否预览。
public class XuRenderResult {                          // 渲染结果
    public var image: XuImage = XuImage(1, 1)          // 图像
    public var elapsedMs: Float64 = 0.0                 // 耗时
    public var face: XuRect = XuRect()                 // 人脸
    public var preview: Bool = false                   // 预览标记
}

// 设置路径：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json。
public func settingsPath(): String {                   // 设置路径
    let app = getVariable("APPDATA")                    // 读环境
    var base = homeDir()                               // 兜底
    if (let Some(v) <- app) { base = v }               // 取 AppData
    return base + "\\XuMou Studio\\XuVisionStudio\\settings.json" // 拼接
}

// 用户预设目录：同一父目录下的 presets。
public func presetDir(): String {                       // 预设目录
    return dirName(settingsPath()) + "\\presets"       // 拼接
}

// 预设索引文件：仓颉标准库没有目录遍历的统一接口，徐某用索引文件记名字。
func presetIndexPath(): String {                        // 索引路径
    return presetDir() + "\\index.txt"                 // 拼接
}

// 读预设名字列表：每行一个，忽略空行。
func presetIndexNames(): ArrayList<String> {            // 读索引
    let list = ArrayList<String>()                      // 结果
    let text = readText(presetIndexPath())              // 读文件
    let parts = text.split("\n")                        // 按行
    var i: Int64 = 0                                    // 游标
    while (i < parts.size) {                            // 逐行
        let name = trimAsciiExt(parts[i])                      // 去空白
        if (name.size > 0) { list.add(name) }           // 追加
        i++                                             // 下一个
    }
    return list                                         // 返回
}

// 写预设名字列表：去重后写回。
func presetIndexWrite(names: ArrayList<String>): Unit { // 写索引
    makeDirs(presetDir())                               // 建目录
    let sb = StringBuilder()                            // 缓冲
    var i: Int64 = 0                                    // 游标
    while (i < names.size) {                            // 逐个
        if (i > 0) { sb.append("\n") }                  // 换行
        sb.append(names[i])                             // 名字
        i++                                             // 下一个
    }
    writeText(presetIndexPath(), sb.toString())         // 写文件
}

// 把名字加入索引：已存在则忽略。
func presetIndexAdd(name: String): Unit {               // 加索引
    let names = presetIndexNames()                      // 读
    var i: Int64 = 0                                    // 检查
    var found = false                                   // 是否已有
    while (i < names.size) {                            // 遍历
        if (names[i] == name) { found = true }          // 命中
        i++                                             // 下一个
    }
    if (!found) { names.add(name); presetIndexWrite(names) } // 追加
}

// 从索引删除名字。
func presetIndexRemove(name: String): Unit {            // 删索引
    let names = presetIndexNames()                      // 读
    let out = ArrayList<String>()                       // 新列表
    var i: Int64 = 0                                    // 游标
    while (i < names.size) {                            // 遍历
        if (names[i] != name) { out.add(names[i]) }     // 保留其它
        i++                                             // 下一个
    }
    presetIndexWrite(out)                               // 写回
}

// 设置转 JSON：字段少，直接手写。
public func settingsToJson(s: XuSettings): String {     // 序列化设置
    let sb = StringBuilder()                            // 缓冲
    sb.append("{")                                      // 开始
    sb.append("\"theme\":" + s.theme.toString())        // 主题
    sb.append(",\"glassOpacity\":" + s.glassOpacity.toString()) // 玻璃
    sb.append(",\"previewEdge\":" + s.previewEdge.toString()) // 预览
    sb.append(",\"threads\":" + s.threads.toString())   // 线程
    sb.append(",\"undoLevels\":" + s.undoLevels.toString()) // 撤销
    sb.append(",\"exportDir\":\"" + jsonEscape(s.exportDir) + "\"") // 导出目录
    sb.append(",\"windowW\":" + s.windowW.toString())   // 窗宽
    sb.append(",\"windowH\":" + s.windowH.toString())   // 窗高
    sb.append(",\"exportFormat\":\"" + jsonEscape(s.exportFormat) + "\"") // 格式
    sb.append(",\"exportQuality\":" + s.exportQuality.toString()) // 质量
    sb.append(",\"recent\":[")                          // 最近文件
    var i: Int64 = 0                                    // 游标
    while (i < s.recent.size) {                         // 逐个
        if (i > 0) { sb.append(",") }                   // 逗号
        sb.append("\"" + jsonEscape(s.recent[i]) + "\"") // 路径
        i++                                             // 下一个
    }
    sb.append("]}")                                     // 结束
    return sb.toString()                                // 返回
}

// 从 JSON 读设置：缺失字段保留默认。
public func settingsFromJson(s: XuSettings, j: Json): Unit { // 反序列化设置
    s.theme = clampI(Int64(j.numOf("theme", Float64(s.theme))), 0, 7) // 主题
    s.glassOpacity = clampI(Int64(j.numOf("glassOpacity", Float64(s.glassOpacity))), 0, 100) // 玻璃
    s.previewEdge = clampI(Int64(j.numOf("previewEdge", Float64(s.previewEdge))), 320, 4096) // 预览
    s.threads = Int64(j.numOf("threads", Float64(s.threads))) // 线程
    s.undoLevels = clampI(Int64(j.numOf("undoLevels", Float64(s.undoLevels))), 5, 200) // 撤销
    s.exportDir = j.strOf("exportDir", s.exportDir)     // 目录
    s.windowW = Int64(j.numOf("windowW", Float64(s.windowW))) // 宽
    s.windowH = Int64(j.numOf("windowH", Float64(s.windowH))) // 高
    s.exportFormat = j.strOf("exportFormat", s.exportFormat) // 格式
    s.exportQuality = clampI(Int64(j.numOf("exportQuality", Float64(s.exportQuality))), 1, 100) // 质量
    let arr = j.get("recent")                           // 最近文件
    if (arr.kind == 4) {                                // 数组
        s.recent.clear()                                // 清空
        var i: Int64 = 0                                // 游标
        while (i < arr.arr.size && i < 12) {           // 最多十二个
            if (arr.arr[i].kind == 3) { s.recent.add(arr.arr[i].s) } // 追加
            i++                                         // 下一个
        }
    }
}

// 加载设置：文件不存在就用默认。
public func settingsLoad(): XuSettings {                // 读设置
    let s = XuSettings()                                // 默认
    let text = readText(settingsPath())                 // 读文件
    if (text.size > 2) { settingsFromJson(s, JsonParser(text).parse()) } // 解析
    return s                                            // 返回
}

// 保存设置：失败静默。
public func settingsSave(s: XuSettings): Unit {         // 写设置
    writeText(settingsPath(), settingsToJson(s))        // 直接写
}

// 加入最近文件：去重、限十二个。
public func settingsAddRecent(s: XuSettings, path: String): Unit { // 最近文件
    var out = ArrayList<String>()                       // 新列表
    out.add(path)                                       // 新增置顶
    var i: Int64 = 0                                    // 游标
    while (i < s.recent.size) {                         // 旧项
        if (s.recent[i] != path && out.size < 12) { out.add(s.recent[i]) } // 去重
        i++                                             // 下一个
    }
    s.recent = out                                      // 替换
}

// 取全部预设：内置八个 + 用户目录里的 JSON。
public func presetsAll(): ArrayList<XuPreset> {         // 预设列表
    let list = ArrayList<XuPreset>()                    // 结果
    var i: Int64 = 0                                    // 游标
    while (i < BUILTIN_PRESET_NAMES.size) {             // 内置
        let p = XuPreset()                              // 新建
        p.name = BUILTIN_PRESET_NAMES[i]                // 名称
        p.builtin = true                                // 内置
        applyBuiltinPreset(p.name, p.params)            // 套参数
        list.add(p)                                     // 追加
        i++                                             // 下一个
    }
    let dir = presetDir()                               // 用户目录
    try {                                               // 捕获异常
        if (dirExists(dir)) {                           // 存在
            let names = presetIndexNames()              // 读索引
            var k: Int64 = 0                            // 游标
            while (k < names.size) {                    // 逐个
                let pr = loadPresetFile(dir + "\\" + names[k] + ".json") // 读预设
                if (pr.name.size > 0) { list.add(pr) }  // 追加
                k++                                     // 下一个
            }
        }
    } catch (e: Exception) { }                           // 忽略
    return list                                         // 返回
}

// 读一个预设文件：格式 {name, author, params:{...}}。
public func loadPresetFile(path: String): XuPreset {    // 读预设
    let pr = XuPreset()                                 // 结果
    let text = readText(path)                           // 读文件
    if (text.size < 2) { return pr }                    // 空
    let j = JsonParser(text).parse()                    // 解析
    pr.name = j.strOf("name", stemName(path))           // 名称
    pr.builtin = false                                  // 用户预设
    paramsFromJson(pr.params, j.objOf("params"))        // 参数
    return pr                                           // 返回
}

// 保存预设：同名覆盖，内置不可覆盖。
public func presetSave(name: String, p: XuParams): Bool { // 保存预设
    var i: Int64 = 0                                    // 内置检查
    while (i < BUILTIN_PRESET_NAMES.size) {             // 遍历内置
        if (BUILTIN_PRESET_NAMES[i] == name) { return false } // 不可覆盖
        i++                                             // 下一个
    }
    makeDirs(presetDir())                               // 建目录
    let sb = StringBuilder()                            // 生成 JSON
    sb.append("{\"name\":\"" + jsonEscape(name) + "\",\"author\":\"徐某\",\"params\":") // 头
    sb.append(paramsToJson(p))                          // 参数
    sb.append("}")                                      // 尾
    let ok = writeText(presetDir() + "\\\\" + name + ".json", sb.toString()) // 写文件
    if (ok) { presetIndexAdd(name) }                     // 更新索引
    return ok                                             // 返回
}

// 删除用户预设。
public func presetDelete(name: String): Bool {          // 删除预设
    let path = presetDir() + "\\" + name + ".json"      // 路径
    if (!fileExists(path)) { return false }             // 不存在
    deleteFile(path)                                    // 删除
    presetIndexRemove(name)                             // 更新索引
    return true                                         // 成功
}

// 导出预设到指定文件。
public func presetExport(name: String, p: XuParams, path: String): Bool { // 导出预设
    let sb = StringBuilder()                            // 缓冲
    sb.append("{\"name\":\"" + jsonEscape(name) + "\",\"author\":\"徐某\",\"params\":") // 头
    sb.append(paramsToJson(p))                          // 参数
    sb.append("}")                                      // 尾
    return writeText(path, sb.toString())               // 写
}

// 导入预设：返回名称与参数。
public func presetImport(path: String): XuPreset {      // 导入预设
    return loadPresetFile(path)                         // 复用读取
}

// 几何：90 度、翻转、任意角、裁剪。
func engineGeometry(src: XuImage, p: XuParams): XuImage { // 几何
    var img = src.cloneImage()                          // 起始副本
    let turns = ((p.quarterTurns % 4) + 4) % 4          // 归一
    if (turns != 0) { img = rotateQuarter(img, turns) } // 90 度
    if (p.flipH || p.flipV) { img = flipImage(img, p.flipH, p.flipV) } // 翻转
    if (abs(p.straighten) > 1e-6) { img = rotateFree(img, p.straighten) } // 校正
    if (p.cropEnabled) {                                // 裁剪
        let x = clampF(p.cropX, 0.0, 0.999)             // 左
        let y = clampF(p.cropY, 0.0, 0.999)             // 上
        let w = clampF(p.cropW, 0.001, 1.0 - x)         // 宽
        let h = clampF(p.cropH, 0.001, 1.0 - y)         // 高
        let sx = clampI(roundI(x * Float64(img.w)), 0, img.w - 1) // 像素左
        let sy = clampI(roundI(y * Float64(img.h)), 0, img.h - 1) // 像素上
        let sw = clampI(roundI(w * Float64(img.w)), 1, img.w - sx) // 像素宽
        let sh = clampI(roundI(h * Float64(img.h)), 1, img.h - sy) // 像素高
        img = cropImage(img, sx, sy, sw, sh)            // 裁剪
    }
    return img                                          // 返回
}

// 明暗/胶片/颜色/细节：顺序严格按规格。
func engineAdjustments(src: XuImage, p: XuParams): XuImage { // 调整
    var img = src.cloneImage()                          // 起始副本
    if (p.wbEnabled) { img = opWhiteBalance(img, p.temperature, p.tint, p.wbShiftR, p.wbShiftG, p.wbShiftB) } // 白平衡
    if (abs(p.exposure) > 1e-6) { img = opExposure(img, p.exposure) } // 曝光
    img = filmApply(img, p)                             // 胶片
    if (p.sceneLatitudeEnabled) { img = opSceneLatitude(img, p.sceneHighRoom, p.sceneShadowRoom, p.sceneRolloff) } // 宽容度
    if (p.lensBlur > 0.0) { img = opGaussianBlur(img, maxF(p.lensBlur * 0.15, 0.4)) } // 镜头柔化
    if (p.contrastMaskEnabled) { img = opContrastMask(img, p.contrastMaskHighlights, p.contrastMaskShadows) } // 对比遮罩
    if (p.halationEnabled) { img = opHalation(img, p.halationAmount, p.halationScale, p.halationProtect) } // 光晕
    if (p.glareEnabled) { img = opGlare(img, p.glareAmount, p.glareThreshold) } // 眩光
    if (p.diffusionEnabled) { img = opDiffusion(img, p.diffusionType, p.diffusionStrength) } // 柔光镜
    img = opBrightnessContrast(img, p.brightness, p.contrast) // 亮度对比
    img = opHighlightsShadows(img, p.highlights, p.shadows) // 高光阴影
    let needLut = abs(p.blackPoint) > 1e-6 || abs(p.whitePoint - 1.0) > 1e-6 || abs(p.gamma - 1.0) > 1e-6 || abs(p.whites) > 1e-6 || abs(p.blacks) > 1e-6 || p.curve.enabled // 是否需要
    if (needLut) {                                      // 黑场白场伽马曲线
        let base = Array<Int64>(256, repeat: 0)        // 基础映射
        var i: Int64 = 0                               // 游标
        while (i < 256) {                              // 逐级
            var v = Float64(i) / 255.0                 // 输入
            var denom = p.whitePoint - p.blackPoint    // 黑场白场
            if (denom < 1e-4) { denom = 1e-4 }         // 防零
            v = clampF((v - p.blackPoint) / denom, 0.0, 1.0) // 映射
            v += (p.whites / 100.0) * 0.35 * v * v * v // 白色色阶
            v += (p.blacks / 100.0) * 0.35 * (1.0 - v) * (1.0 - v) * (1.0 - v) // 黑色色阶
            v = clampF(v, 0.0, 1.0)                    // 钳制
            if (abs(p.gamma - 1.0) > 1e-6) { v = pow(v, 1.0 / maxF(p.gamma, 0.05)) } // 伽马
            base[i] = unitToByte(v)                    // 写表
            i++                                        // 下一个
        }
        let red = Array<Int64>(256, repeat: 0)         // 红表
        let green = Array<Int64>(256, repeat: 0)       // 绿表
        let blue = Array<Int64>(256, repeat: 0)        // 蓝表
        if (p.curve.enabled) {                         // 曲线
            let master = Array<Int64>(256, repeat: 0)  // 主曲线
            let rl = Array<Int64>(256, repeat: 0)      // 红曲线
            let gl = Array<Int64>(256, repeat: 0)      // 绿曲线
            let bl = Array<Int64>(256, repeat: 0)      // 蓝曲线
            i = 0                                      // 构造四条
            while (i < 256) {                          // 逐级
                master[i] = unitToByte(p.curve.rgb.sample(Float64(i) / 255.0)) // 主
                rl[i] = unitToByte(p.curve.red.sample(Float64(i) / 255.0)) // 红
                gl[i] = unitToByte(p.curve.green.sample(Float64(i) / 255.0)) // 绿
                bl[i] = unitToByte(p.curve.blue.sample(Float64(i) / 255.0)) // 蓝
                i++                                    // 下一个
            }
            i = 0                                      // 组合
            while (i < 256) {                          // 逐级
                red[i] = rl[master[base[i]]]           // 红组合
                green[i] = gl[master[base[i]]]         // 绿组合
                blue[i] = bl[master[base[i]]]          // 蓝组合
                i++                                    // 下一个
            }
        } else {                                       // 无曲线
            i = 0                                      // 复制
            while (i < 256) { red[i] = base[i]; green[i] = base[i]; blue[i] = base[i]; i++ } // 三条相同
        }
        img = applyChannelLuts(img, red, green, blue)  // 应用
    }
    img = opColorAdjust(img, p.saturation, p.vibrance, p.hueShift) // 饱和色相
    var anyHsl = false                                  // 八色区是否有调整
    var i: Int64 = 0                                    // 游标
    while (i < 8) {                                     // 遍历
        if (abs(p.hsl[i].hue) > 1e-6 || abs(p.hsl[i].saturation) > 1e-6 || abs(p.hsl[i].luminance) > 1e-6) { anyHsl = true } // 有调整
        i++                                            // 下一个
    }
    if (anyHsl) {                                       // 应用 HSL
        let hue = Array<Float64>(8, repeat: 0.0)       // 色相
        let sat = Array<Float64>(8, repeat: 0.0)       // 饱和
        let lum = Array<Float64>(8, repeat: 0.0)       // 明度
        i = 0                                          // 提取
        while (i < 8) {                                // 八区
            hue[i] = p.hsl[i].hue; sat[i] = p.hsl[i].saturation; lum[i] = p.hsl[i].luminance // 复制
            i++                                        // 下一个
        }
        img = opHslBands(img, hue, sat, lum)           // 应用
    }
    var balanceSum = 0.0                               // 平衡总量
    i = 0                                              // 计算
    while (i < 3) {                                    // 三通道
        balanceSum += abs(p.colorBalanceShadow[i]) + abs(p.colorBalanceMid[i]) + abs(p.colorBalanceHigh[i]) // 累加
        i++                                            // 下一个
    }
    if (balanceSum > 1e-6) { img = opColorBalance(img, p.colorBalanceShadow, p.colorBalanceMid, p.colorBalanceHigh) } // 平衡
    if (p.splitToneEnabled) { img = opSplitTone(img, p.splitShadowHue, p.splitShadowSat, p.splitHighlightHue, p.splitHighlightSat, p.splitBalance) } // 分离色调
    if (abs(p.dehaze) > 1e-6) { img = opDehaze(img, p.dehaze) } // 去雾
    if (abs(p.clarity) > 1e-6) {                        // 清晰度
        var radius = (if (img.w < img.h) { img.w } else { img.h }) / 60 // 半径
        if (radius < 3) { radius = 3 }                 // 下限
        img = opClarity(img, p.clarity, radius)        // 应用
    }
    if (abs(p.texture) > 1e-6) { img = opUnsharpMask(img, 1.2, p.texture / 100.0, 0.0) } // 纹理
    if (p.sharpenAmount > 0.0) { img = opUnsharpMask(img, p.sharpenRadius, p.sharpenAmount / 100.0 * 1.5, p.sharpenThreshold) } // 锐化
    if (p.denoiseLuma > 0.0 || p.denoiseChroma > 0.0) { img = opDenoise(img, p.denoiseLuma, p.denoiseChroma) } // 降噪
    if (p.vignetteEnabled) { img = opVignette(img, p.vignetteAmount, p.vignetteMidpoint, p.vignetteFeather) } // 暗角
    return img                                          // 返回
}

// 特效分发：0..13。
func engineEffects(src: XuImage, p: XuParams): XuImage { // 特效
    if (p.effectType == 0) { return src.cloneImage() } // 无特效
    let amount = clampF(p.effectAmount, 0.0, 100.0) / 100.0 // 强度
    if (p.effectType == 1) { return opGaussianBlur(src, maxF(p.effectRadius * amount * 3.0, 0.5)) } // 高斯
    if (p.effectType == 2) { return opMotionBlur(src, p.effectAngle, clampI(Int64(p.effectRadius * amount * 4.0), 2, 200)) } // 动感
    if (p.effectType == 3) { return opRadialBlur(src, Int64(p.effectAmount)) } // 径向
    if (p.effectType == 4) { return opPixelate(src, Int64(maxF(p.pixelSize, 2.0))) } // 像素
    if (p.effectType == 5) { return opPosterize(src, p.posterizeLevels) } // 色调分离
    if (p.effectType == 6) { return opPseudocolor(src) } // 伪彩
    if (p.effectType == 7) {                            // 边缘
        if (p.sobelOverlay) { return opSobelOverlay(src, p.thresholdValue, 0.85) } // 叠加
        return opSobel(src)                            // 纯边缘
    }
    if (p.effectType == 8) {                            // 二值化
        if (p.thresholdAdaptive) { return opThresholdAdaptive(src) } // 自适应
        return opThresholdFixed(src, p.thresholdValue) // 固定
    }
    if (p.effectType == 9) { return opEmboss(src) }     // 浮雕
    if (p.effectType == 10) { return opSoftGlow(src, p.softGlowThreshold, p.effectAmount, maxF(p.effectRadius, 2.0)) } // 柔光
    if (p.effectType == 11) { return opDuotone(src, p.duotoneShadow, p.duotoneHighlight) } // 双色调
    if (p.effectType == 12) { return opSketch(src) }    // 素描
    if (p.effectType == 13) { return opInvert(src) }    // 反色
    return src.cloneImage()                             // 未知
}

// 视觉工具 + 人脸。
func engineCv(src: XuImage, p: XuParams, result: XuRenderResult): XuImage { // CV
    var img = src.cloneImage()                          // 起始副本
    result.face = XuRect()                              // 默认无人脸
    if (!p.cvEnabled) { return img }                    // 未启用
    if (p.cvUseGray) { img = opGrayscale(img, p.grayWeightR, p.grayWeightG, p.grayWeightB) } // 灰度
    if (p.meanRadius > 0) { img = opMeanFilter(img, p.meanRadius) } // 均值
    if (abs(p.cvGamma - 1.0) > 1e-6) { img = opGamma(img, p.cvGamma) } // 伽马
    if (p.cvToneFunction == 0) { img = opToneLog(img, maxF(Float64(p.cvToneParam) / 100.0, 0.01)) } // 对数
    else if (p.cvToneFunction == 1) { img = opInvert(img) } // 反色
    else if (p.cvToneFunction == 2) { img = opContrastStretch(img, p.cvToneParam) } // 分段
    else if (p.cvToneFunction == 3) { img = opPosterize(img, clampI(p.cvToneParam / 10, 2, 32)) } // 色调分离
    else if (p.cvToneFunction == 4) { img = opPseudocolor(img) } // 伪彩
    if (p.faceDetectEnabled || p.faceEnhance) {         // 人脸
        let face = opDetectFace(img)                    // 检测
        result.face = face                              // 输出
        if (p.faceEnhance && !face.empty && face.w > 4 && face.h > 4) { // 增强
            let patch = cropImage(img, face.x, face.y, face.w, face.h) // 抠脸
            var d = opDenoise(patch, 28.0, 18.0)        // 降噪
            let radius = maxF(Float64(face.w) / 30.0, 2.0) // 柔光半径
            d = opSoftGlow(d, 45.0, 18.0, radius)       // 柔光
            blendImage(img, d, face.x, face.y, 0.85)    // 混回
        }
    }
    return img                                          // 返回
}

// 完整流水线：预览与导出共用。
public func engineRender(src: XuImage, p: XuParams, preview: Bool): XuRenderResult { // 渲染
    let result = XuRenderResult()                       // 结果
    result.preview = preview                            // 预览标记
    let start = nowMs()                                 // 计时
    var img = engineGeometry(src, p)                    // 几何
    img = engineAdjustments(img, p)                     // 明暗胶片颜色细节
    img = engineEffects(img, p)                         // 特效
    img = engineCv(img, p, result)                      // CV
    if (p.grainEnabled) { img = opFilmGrain(img, p.grainAmount, p.grainSize, p.grainRoughness, p.grainColor) } // 颗粒
    img = opWatermark(img, p)                           // 水印
    if (p.colorSpace.size > 0 && p.colorSpace != "sRGB") { img = opConvertColorSpace(img, p.colorSpace) } // 色彩空间
    if (p.resizeEnabled) {                              // 缩放
        var tw = p.resizeWidth                          // 目标宽
        var th = p.resizeHeight                         // 目标高
        if (p.resizeKeepAspect) {                       // 保持比例
            if (tw > 0 && th <= 0) { th = Int64(Float64(img.h) * Float64(tw) / Float64(img.w) + 0.5) } // 按宽算高
            else if (th > 0 && tw <= 0) { tw = Int64(Float64(img.w) * Float64(th) / Float64(img.h) + 0.5) } // 按高算宽
            else if (tw > 0 && th > 0) { th = Int64(Float64(img.h) * Float64(tw) / Float64(img.w) + 0.5) } // 以宽为准
        }
        if (tw <= 0) { tw = img.w }                     // 跟随宽
        if (th <= 0) { th = img.h }                     // 跟随高
        img = resample(img, tw, th)                     // 缩放
    }
    result.image = img                                  // 保存结果
    result.elapsedMs = Float64(nowMs() - start)         // 耗时
    return result                                       // 返回
}

// 导出 33³ .cube：只烘焙逐像素色彩，不烘焙空间效果。
public func exportCube(p: XuParams, path: String, size: Int64): Bool { // 导出 LUT
    let n = clampI(size, 2, 64)                         // 边长
    let grid = XuImage(n * n, n)                        // 网格图
    var b: Int64 = 0                                    // 蓝层
    while (b < n) {                                     // 逐层
        var g: Int64 = 0                                // 绿行
        while (g < n) {                                 // 逐行
            var r: Int64 = 0                            // 红列
            while (r < n) {                             // 逐列
                let vr = roundI(255.0 * Float64(r) / Float64(n - 1)) // 红值
                let vg = roundI(255.0 * Float64(g) / Float64(n - 1)) // 绿值
                let vb = roundI(255.0 * Float64(b) / Float64(n - 1)) // 蓝值
                let o = (g * (n * n) + b * n + r) * 4   // 偏移
                grid.px[o] = UInt8(vb); grid.px[o + 1] = UInt8(vg); grid.px[o + 2] = UInt8(vr); grid.px[o + 3] = 255 // 写入
                r++                                     // 下一列
            }
            g++                                         // 下一行
        }
        b++                                             // 下一层
    }
    let q = p.cloneParams()                             // 参数副本
    q.quarterTurns = 0; q.straighten = 0.0; q.flipH = false; q.flipV = false; q.cropEnabled = false // 去几何
    q.resizeEnabled = false; q.grainEnabled = false; q.halationEnabled = false; q.glareEnabled = false // 去空间
    q.diffusionEnabled = false; q.contrastMaskEnabled = false; q.sceneLatitudeEnabled = false // 去空间
    q.vignetteEnabled = false; q.lensBlur = 0.0; q.sharpenAmount = 0.0; q.denoiseLuma = 0.0; q.denoiseChroma = 0.0 // 去细节
    q.clarity = 0.0; q.texture = 0.0; q.dehaze = 0.0; q.wmEnabled = false; q.effectType = 0 // 去特效
    q.cvEnabled = false; q.colorSpace = "sRGB"          // 去 CV 与色彩空间
    let rendered = engineRender(grid, q, false)         // 跑管线
    let sb = StringBuilder()                            // 文件缓冲
    sb.append("TITLE \"XuVision Studio LUT\"\n")        // 标题
    sb.append("LUT_3D_SIZE " + n.toString() + "\n")     // 尺寸
    sb.append("DOMAIN_MIN 0.0 0.0 0.0\n")               // 输入下限
    sb.append("DOMAIN_MAX 1.0 1.0 1.0\n")               // 输入上限
    b = 0                                               // 蓝层
    while (b < n) {                                     // 逐层
        var g: Int64 = 0                                // 绿行
        while (g < n) {                                 // 逐行
            var r: Int64 = 0                            // 红列
            while (r < n) {                             // 逐列
                let o = (g * (n * n) + b * n + r) * 4   // 偏移
                sb.append(fmtFixed(Float64(rendered.image.px[o + 2]) / 255.0, 6) + " " + fmtFixed(Float64(rendered.image.px[o + 1]) / 255.0, 6) + " " + fmtFixed(Float64(rendered.image.px[o]) / 255.0, 6) + "\n") // 一行
                r++                                     // 下一列
            }
            g++                                         // 下一行
        }
        b++                                             // 下一层
    }
    if (!writeText(path, sb.toString())) { g_lastError = "无法创建 LUT 文件"; return false } // 写文件
    return true                                         // 成功
}

// 按模板生成文件名：%name% %film% %paper% %date% %time% %index%。
public func buildFilename(pattern: String, sourcePath: String, p: XuParams, index: Int64): String { // 文件名模板
    var pat = pattern                                   // 模板
    if (pat.size == 0) { pat = "%name%" }               // 默认
    let name = stemName(sourcePath)                     // 原名
    let secs = nowMs() / 1000                            // 当前秒
    let days = secs / 86400                              // 天数
    let rem = secs % 86400                               // 当日秒
    let ymd = civilFromDays(days)                        // 年月日
    let date = pad4(ymd[0]) + pad2(ymd[1]) + pad2(ymd[2]) // 日期
    let time = pad2(rem / 3600) + pad2((rem % 3600) / 60) + pad2(rem % 60) // 时间
    var out = pat                                       // 结果
    out = replaceAll(out, "%name%", name)               // 原名
    out = replaceAll(out, "%film%", p.filmStock)        // 胶片
    out = replaceAll(out, "%paper%", p.printStock)      // 相纸
    out = replaceAll(out, "%date%", date)               // 日期
    out = replaceAll(out, "%time%", time)               // 时间
    out = replaceAll(out, "%index%", pad4(index))       // 序号
    if (out.size == 0) { out = name }                   // 兜底
    return out                                          // 返回
}

// 两位补零。
func pad2(v: Int64): String {                            // 两位
    let s = v.toString()                                // 字符串
    if (s.size >= 2) { return s }                       // 已够
    return "0" + s                                      // 补零
}

// 公历日期换算：把 1970 起的天数变成 年/月/日，纯算术不依赖系统时区。
func civilFromDays(days: Int64): Array<Int64> {          // 天数转日期
    var z = days + 719468                                // 偏移到公元 0 年三月
    if (z < 0) { z -= 146096 }                           // 负天数修正
    let era = z / 146097                                 // 四百年周期
    let doe = z - era * 146097                           // 周期内天数
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365 // 年内年
    var y = yoe + era * 400                              // 年份
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100)    // 年内日
    let mp = (5 * doy + 2) / 153                         // 三月起月
    let d = doy - (153 * mp + 2) / 5 + 1                 // 日
    let m = mp + (if (mp < 10) { 3 } else { -9 })        // 月
    if (m <= 2) { y += 1 }                               // 跨年修正
    return [y, m, d]                                     // 返回
}

// 四位补零。
func pad4(v: Int64): String {                            // 四位
    var s = v.toString()                                // 字符串
    while (s.size < 4) { s = "0" + s }                  // 补零
    return s                                            // 返回
}

// 简单字符串替换：仓颉标准库的 replace 语义已足够，这里包一层防 null。
public func replaceAll(s: String, from: String, to: String): String { // 替换
    if (from.size == 0) { return s }                    // 防空
    return s.replace(from, to)                          // 调用标准库
}

// 按扩展名保存：16 位 TIFF 走手写，其余走 GDI+。
public func engineSave(img: XuImage, path: String, quality: Int64, sixteenBit: Bool): Bool { // 保存
    if (sixteenBit) { return saveTiff16(img, path) }    // 十六位
    var ext = extName(path)                             // 扩展名
    if (ext.size == 0) { ext = "png" }                  // 默认 PNG
    return saveImage(img, path, ext, quality)           // 保存
}

// 批处理：逐张跑管线并写日志。
public func batchProcess(files: ArrayList<String>, p: XuParams, outDir: String, format: String, quality: Int64, sixteenBit: Bool, applyPreset: String): ArrayList<String> { // 批处理
    let logs = ArrayList<String>()                      // 日志
    let base = p.cloneParams()                          // 参数副本
    if (applyPreset.size > 0) {                         // 套预设
        if (applyBuiltinPreset(applyPreset, base)) { logs.add("套用内置预设：" + applyPreset) } // 内置
        else {                                              // 用户预设
            let pr = loadPresetFile(presetDir() + "\\" + applyPreset + ".json") // 读文件
            if (pr.name.size > 0) { copyFields(pr.params, base); logs.add("套用用户预设：" + applyPreset) } // 成功
        }
    }
    let out = if (outDir.size > 0) { outDir } else { dirName(files[0]) } // 输出目录
    makeDirs(out)                                       // 建目录
    var i: Int64 = 0                                    // 游标
    while (i < files.size) {                            // 逐文件
        let src = loadImage(files[i])                   // 读取
        if (!src.isValid()) { logs.add("失败：" + files[i] + "（" + lastImageError() + "）"); i++; continue } // 失败
        let r = engineRender(src, base, false)          // 渲染
        let name = buildFilename(base.exportFileNamePattern, files[i], base, i + 1) // 文件名
        let path = out + "\\" + name + "." + format     // 完整路径
        let ok = engineSave(r.image, path, quality, sixteenBit) // 保存
        logs.add((if (ok) { "成功：" } else { "失败：" }) + files[i] + " -> " + path) // 记录
        xuLog("批处理：" + files[i] + " -> " + path)    // 写日志
        i++                                             // 下一个
    }
    return logs                                         // 返回日志
}





