// =============================================================================
// xu_film.cj —— 15 款胶片 + 7 款相纸资料库与外观渲染（作者：徐某）
// 资料值是死的，渲染流程是活的；徐某把这两部分写在一起，方便边看表边核对。
// 流程：线性光曝光 → 矩阵 → 1025 点特性曲线 → 黑白/饱和 → 染色/暖调 → EDR。
// =============================================================================
package xuvision                                       // 同包

import std.math.*                                      // abs/pow/exp 等数学函数

// 一款胶片的资料：字段与规格和 shared/data/films.json 完全对应。
public class XuFilmProfile {                            // 胶片档案
    public var id: String = "none"                      // 内部 id
    public var nameZh: String = ""                      // 中文名
    public var nameEn: String = ""                      // 英文名
    public var group: String = "none"                   // 分组
    public var contrast: Float64 = 0.35                 // 对比
    public var saturation: Float64 = 1.0                // 饱和倍率
    public var warmth: Float64 = 0.0                    // 暖调
    public var lift: Float64 = 0.0                      // 暗部抬升
    public var shoulder: Float64 = 0.10                 // 高光肩部
    public var toe: Float64 = 0.0                       // 暗部趾部
    public var grainHint: Float64 = 0.0                 // 颗粒建议
    public var halationHint: Float64 = 0.0              // 光晕建议
    public var monochrome: Bool = false                 // 是否黑白
    public var shadowTint: Array<Float64> = [0.0, 0.0, 0.0] // 暗部染色
    public var highlightTint: Array<Float64> = [0.0, 0.0, 0.0] // 高光染色
    public var matrix: Array<Float64> = [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0] // 色彩矩阵

    // 构造：按字段赋值，避免十四个参数的长调用。
    public init(id: String, nameZh: String, group: String, contrast: Float64, saturation: Float64,
                warmth: Float64, lift: Float64, shoulder: Float64, toe: Float64,
                grainHint: Float64, halationHint: Float64, mono: Bool,
                shadowTint: Array<Float64>, highlightTint: Array<Float64>, matrix: Array<Float64>) {
        this.id = id                                    // 保存 id
        this.nameZh = nameZh                            // 保存中文名
        this.group = group                              // 保存分组
        this.contrast = contrast                        // 对比
        this.saturation = saturation                    // 饱和
        this.warmth = warmth                            // 暖调
        this.lift = lift                                // 抬升
        this.shoulder = shoulder                        // 肩部
        this.toe = toe                                  // 趾部
        this.grainHint = grainHint                      // 颗粒提示
        this.halationHint = halationHint                // 光晕提示
        this.monochrome = mono                          // 黑白
        this.shadowTint = shadowTint                    // 暗部染色
        this.highlightTint = highlightTint              // 高光染色
        this.matrix = matrix                            // 矩阵
    }
}

// 一款相纸的资料：比胶片简单，只有对比、纸白、黑密度、暖调、饱和、伽马。
public class XuPrintProfile {                           // 相纸档案
    public var id: String = "none"                      // id
    public var nameZh: String = ""                      // 中文名
    public var nameEn: String = ""                      // 英文名
    public var group: String = "none"                   // 分组
    public var contrast: Float64 = 0.40                 // 对比
    public var paperWhite: Float64 = 1.0                // 纸白
    public var blackDensity: Float64 = 0.0              // 黑密度
    public var warmth: Float64 = 0.0                    // 暖调
    public var saturation: Float64 = 1.0                // 饱和
    public var gamma: Float64 = 1.0                     // 伽马
    public var monochrome: Bool = false                 // 黑白

    public init(id: String, nameZh: String, group: String, contrast: Float64, paperWhite: Float64,
                blackDensity: Float64, warmth: Float64, saturation: Float64, gamma: Float64, mono: Bool) {
        this.id = id                                    // 保存 id
        this.nameZh = nameZh                            // 中文名
        this.group = group                              // 分组
        this.contrast = contrast                        // 对比
        this.paperWhite = paperWhite                    // 纸白
        this.blackDensity = blackDensity                // 黑密度
        this.warmth = warmth                            // 暖调
        this.saturation = saturation                    // 饱和
        this.gamma = gamma                              // 伽马
        this.monochrome = mono                          // 黑白
    }
}

// 胶片库：16 项含 none，顺序与资料文件一致。
public let FILMS: Array<XuFilmProfile> = [             // 徐某抄录胶片表
    XuFilmProfile("none", "无（数字直出）", "none", 0.35, 1.00, 0.00, 0.000, 0.10, 0.00, 0.0, 0.0, false,
        [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // 无胶片
    XuFilmProfile("kodak_portra_400", "柯达 Portra 400", "negative", 0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, false,
        [0.012, 0.006, 0.020], [0.020, 0.014, -0.004], [1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97]), // Portra 400
    XuFilmProfile("kodak_ektar_100", "柯达 Ektar 100", "negative", 0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, false,
        [-0.004, 0.0, 0.010], [0.006, 0.010, -0.004], [1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05]), // Ektar 100
    XuFilmProfile("kodak_gold_200", "柯达 Gold 200", "negative", 0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, false,
        [0.018, 0.010, -0.006], [0.030, 0.018, -0.012], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // Gold 200
    XuFilmProfile("kodak_ultramax_400", "柯达 UltraMax 400", "negative", 0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, false,
        [0.012, 0.008, 0.0], [0.022, 0.014, -0.008], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // UltraMax 400
    XuFilmProfile("fujifilm_superia_400", "富士 Superia 400", "negative", 0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, false,
        [-0.010, 0.012, 0.016], [0.004, 0.010, -0.010], [0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0]), // Superia 400
    XuFilmProfile("fujifilm_velvia_50", "富士 Velvia 50", "positive", 0.72, 1.30, -0.06, 0.000, 0.22, 0.42, 8.0, 10.0, false,
        [-0.006, 0.0, 0.012], [0.010, 0.006, -0.006], [1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10]), // Velvia 50
    XuFilmProfile("fujifilm_provia_100f", "富士 Provia 100F", "positive", 0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, false,
        [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // Provia 100F
    XuFilmProfile("kodak_portra_800", "柯达 Portra 800", "negative", 0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, false,
        [0.014, 0.008, 0.020], [0.024, 0.016, -0.008], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // Portra 800
    XuFilmProfile("cinestill_800t", "Cinestill 800T", "negative", 0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, false,
        [-0.012, 0.0, 0.030], [0.030, 0.010, -0.010], [1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08]), // Cinestill 800T
    XuFilmProfile("kodak_trix_400", "柯达 Tri-X 400", "bw", 0.68, 0.00, 0.00, 0.020, 0.35, 0.40, 38.0, 0.0, true,
        [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // Tri-X 400
    XuFilmProfile("ilford_hp5_400", "伊尔福 HP5 Plus 400", "bw", 0.60, 0.00, 0.00, 0.030, 0.42, 0.34, 44.0, 0.0, true,
        [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // HP5 Plus
    XuFilmProfile("fujifilm_acros_100", "富士 Acros 100 II", "bw", 0.55, 0.00, 0.00, 0.010, 0.30, 0.36, 12.0, 0.0, true,
        [0.0, 0.0, 0.0], [0.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // Acros 100 II
    XuFilmProfile("kodak_kodachrome_64", "柯达 Kodachrome 64", "positive", 0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, false,
        [0.010, 0.0, -0.008], [0.020, 0.012, -0.014], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // Kodachrome 64
    XuFilmProfile("agfa_vista_200", "爱克发 Vista 200", "negative", 0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, false,
        [0.016, 0.004, -0.004], [0.024, 0.010, -0.012], [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]), // Vista 200
    XuFilmProfile("lomography_color_800", "乐魔 Color 800", "negative", 0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, false,
        [0.020, -0.004, 0.018], [0.020, 0.016, -0.006], [1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12]) // Color 800
]

// 相纸库：8 项含 none。
public let PRINTS: Array<XuPrintProfile> = [           // 徐某抄录相纸表
    XuPrintProfile("none", "无（直接扫描）", "none", 0.40, 1.000, 0.000, 0.00, 1.00, 1.00, false), // 无相纸
    XuPrintProfile("kodak_portra_endura", "柯达 Portra Endura", "still", 0.45, 0.975, 0.035, 0.10, 1.02, 1.00, false), // Portra Endura
    XuPrintProfile("kodak_supra_endura", "柯达 Supra Endura", "still", 0.50, 0.965, 0.045, 0.04, 1.06, 1.02, false), // Supra Endura
    XuPrintProfile("fujifilm_crystal_archive", "富士 Crystal Archive", "still", 0.48, 0.985, 0.030, -0.06, 1.04, 1.00, false), // Crystal
    XuPrintProfile("kodak_ektacolor_edge", "柯达 Ektacolor Edge", "cine", 0.55, 0.955, 0.055, 0.02, 1.08, 1.05, false), // Ektacolor
    XuPrintProfile("cinestill_c41", "Cinestill C-41", "cine", 0.52, 0.950, 0.060, -0.02, 1.05, 1.03, false), // C-41
    XuPrintProfile("ilford_multigrade_rc", "伊尔福 Multigrade RC", "bw", 0.62, 0.970, 0.040, 0.00, 0.00, 1.00, true), // Multigrade
    XuPrintProfile("kodak_polycontrast", "柯达 Polycontrast", "bw", 0.58, 0.965, 0.045, 0.00, 0.00, 1.00, true) // Polycontrast
]

// 按 id 找胶片：找不到返回 none 档案。
public func filmFind(id: String): XuFilmProfile {       // 查胶片
    var i: Int64 = 0                                    // 游标
    while (i < FILMS.size) {                            // 遍历
        if (FILMS[i].id == id) { return FILMS[i] }      // 命中
        i++                                             // 下一个
    }
    return FILMS[0]                                     // 兜底
}

// 按 id 找相纸：找不到返回 none 档案。
public func printFind(id: String): XuPrintProfile {     // 查相纸
    var i: Int64 = 0                                    // 游标
    while (i < PRINTS.size) {                           // 遍历
        if (PRINTS[i].id == id) { return PRINTS[i] }    // 命中
        i++                                             // 下一个
    }
    return PRINTS[0]                                    // 兜底
}

// 特性曲线查表：输入 0..1，1025 点线性插值。
func filmTone(lut: Array<Float64>, v: Float64): Float64 { // 曲线查表
    let idx = clampF(v, 0.0, 1.0) * 1024.0              // 映射到 0..1024
    let i0 = Int64(idx)                                 // 下界
    var i1 = i0 + 1                                     // 上界
    if (i1 > 1024) { i1 = 1024 }                        // 钳制
    return lerp(lut[i0], lut[i1], idx - Float64(i0))    // 插值
}

// 自动测光：数字测光按胶片宽容度打折。
func filmAutoEv(img: XuImage): Float64 {                // 自动曝光
    return autoExposureEv(img)                          // 基础数字测光
}

// 胶片渲染主函数：把胶片、相纸、曝光、预闪、EDR 应用到图像。
public func filmApply(src: XuImage, p: XuParams): XuImage { // 胶片渲染
    let film = filmFind(p.filmStock)                    // 胶片档案
    let paper = printFind(p.printStock)                 // 相纸档案
    let noFilm = film.id == "none" && paper.id == "none" // 全中性
    if (noFilm && abs(p.filmExposure) < 1e-9 && abs(p.printExposure) < 1e-9 && !p.autoExposure) { // 无需处理
        return src.cloneImage()                         // 直接克隆
    }
    if (p.filmStrength <= 1e-9) { return src.cloneImage() } // 强度为零
    var autoEv = 0.0                                    // 自动测光值
    if (p.autoExposure) {                               // 启用自动
        autoEv = filmAutoEv(src)                        // 数字测光
        if (film.group == "positive") { autoEv *= 0.7 } // 反转片保守
        else if (film.group == "bw") { autoEv *= 0.9 }  // 黑白适中
    }
    let exposureGain = pow(2.0, p.filmExposure + p.printExposure + autoEv) // 总曝光
    let strength = clampF(p.filmStrength, 0.0, 1.0)     // 混合强度
    let preflashLift = clampF(p.preflash / 100.0, 0.0, 1.0) * 0.10 // 预闪底灰
    let yShift = clampF(p.printY / 100.0, -1.0, 1.0)    // 黄滤镜
    let mShift = clampF(p.printM / 100.0, -1.0, 1.0)    // 洋红滤镜
    let filterGainB = clampF(1.0 - yShift * 0.18, 0.45, 1.8) // 蓝增益
    let filterGainG = clampF(1.0 - mShift * 0.18, 0.45, 1.8) // 绿增益
    let decode = Array<Float64>(256, repeat: 0.0)       // sRGB 解码表
    var i: Int64 = 0                                    // 游标
    while (i < 256) { decode[i] = srgbToLinear(Float64(i) / 255.0); i++ } // 预计算
    let toneLut = Array<Float64>(1025, repeat: 0.0)     // 特性曲线
    let contrast = film.contrast                        // 胶片对比
    let toe = film.toe                                  // 趾部
    let shoulder = film.shoulder                        // 肩部
    let lift = film.lift                                // 抬升
    let paperContrast = paper.contrast                  // 相纸对比
    let paperWhite = paper.paperWhite                   // 纸白
    let blackDensity = paper.blackDensity               // 黑密度
    let paperGamma = paper.gamma                        // 相纸伽马
    i = 0                                               // 构造曲线
    while (i <= 1024) {                                 // 逐点
        let x = Float64(i) / 1024.0                     // 输入
        let s = smoothstep(0.0, 1.0, x)                 // 基础 S 曲线
        var y = lerp(x, s, contrast * 0.75)             // 按对比混合
        y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)) // 压深阴影
        y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y) // 压高光
        y = y * (1.0 - lift) + lift * (1.0 - exp(-x * 6.0)) // 抬暗部
        var printV = blackDensity + y * (paperWhite - blackDensity) // 相纸映射
        printV = clampF(printV, 0.0, 1.0)               // 钳制
        let pg = if (paperGamma > 0.2) { paperGamma } else { 0.2 } // 伽马下限
        printV = pow(printV, 1.0 / pg)                  // 应用伽马
        printV = lerp(printV, smoothstep(0.0, 1.0, printV), paperContrast * 0.5) // 相纸对比
        toneLut[i] = clampF(printV, 0.0, 1.0)           // 写表
        i++                                             // 下一个
    }
    let encode = Array<Int64>(4097, repeat: 0)          // 线性转 sRGB 表
    i = 0                                               // 重新开始
    while (i <= 4096) { encode[i] = unitToByte(linearToSrgb(Float64(i) / 4096.0)); i++ } // 预计算
    let m = film.matrix                                 // 矩阵
    let totalSat = film.saturation * paper.saturation   // 总饱和
    let warmth = film.warmth + paper.warmth             // 总暖调
    let mono = film.monochrome || paper.monochrome      // 黑白
    let dst = src.cloneImage()                          // 结果副本
    var y: Int64 = 0                                    // 行游标
    while (y < src.h) {                                 // 逐行
        var x: Int64 = 0                                // 列游标
        while (x < src.w) {                             // 逐列
            let idx = (y * src.w + x) * 4               // 像素偏移
            let origR = Float64(src.px[idx + 2]) / 255.0 // 原红
            let origG = Float64(src.px[idx + 1]) / 255.0 // 原绿
            let origB = Float64(src.px[idx]) / 255.0    // 原蓝
            var r = decode[Int64(src.px[idx + 2])] * exposureGain + preflashLift // 线性化曝光
            var g = decode[Int64(src.px[idx + 1])] * exposureGain + preflashLift // 绿
            var b = decode[Int64(src.px[idx])] * exposureGain + preflashLift // 蓝
            b *= filterGainB                            // 黄滤镜
            g *= filterGainG                            // 洋红滤镜
            let mr = m[0] * r + m[1] * g + m[2] * b     // 矩阵红
            let mg = m[3] * r + m[4] * g + m[5] * b     // 矩阵绿
            let mb = m[6] * r + m[7] * g + m[8] * b     // 矩阵蓝
            r = filmTone(toneLut, mr)                   // 红特性曲线
            g = filmTone(toneLut, mg)                   // 绿特性曲线
            b = filmTone(toneLut, mb)                   // 蓝特性曲线
            if (mono) {                                 // 黑白
                let lm = 0.28 * r + 0.62 * g + 0.10 * b // 黑白权重
                r = lm; g = lm; b = lm                  // 三通道相同
            } else {                                    // 彩色
                let lm = luma709(r * 255.0, g * 255.0, b * 255.0) / 255.0 // 亮度
                r = lerp(lm, r, totalSat)               // 红饱和
                g = lerp(lm, g, totalSat)               // 绿饱和
                b = lerp(lm, b, totalSat)               // 蓝饱和
            }
            let luma2 = luma709(r * 255.0, g * 255.0, b * 255.0) / 255.0 // 染色亮度
            let sw = (1.0 - luma2) * (1.0 - luma2)      // 阴影权重
            let hw = luma2 * luma2                      // 高光权重
            var tR = film.shadowTint[0] * sw + film.highlightTint[0] * hw // 红染色
            var tG = film.shadowTint[1] * sw + film.highlightTint[1] * hw // 绿染色
            var tB = film.shadowTint[2] * sw + film.highlightTint[2] * hw // 蓝染色
            tR += warmth * 0.02 * (0.4 + hw)            // 暖调加红
            tB -= warmth * 0.02 * (0.4 + hw)            // 暖调减蓝
            r = clampF(r + tR, 0.0, 1.0)                // 红钳制
            g = clampF(g + tG, 0.0, 1.0)                // 绿钳制
            b = clampF(b + tB, 0.0, 1.0)                // 蓝钳制
            if (p.edrEnabled) {                         // 扩展动态范围
                let k = 0.12                            // Reinhard 系数
                r = r * (1.0 + k) / (1.0 + k * r)       // 红
                g = g * (1.0 + k) / (1.0 + k * g)       // 绿
                b = b * (1.0 + k) / (1.0 + k * b)       // 蓝
            }
            let er = encode[clampI(Int64(r * 4096.0 + 0.5), 0, 4096)] // 编码红
            let eg = encode[clampI(Int64(g * 4096.0 + 0.5), 0, 4096)] // 编码绿
            let eb = encode[clampI(Int64(b * 4096.0 + 0.5), 0, 4096)] // 编码蓝
            let fr = clampI(Int64(origR * 255.0 * (1.0 - strength) + Float64(er) * strength + 0.5), 0, 255) // 混合红
            let fg = clampI(Int64(origG * 255.0 * (1.0 - strength) + Float64(eg) * strength + 0.5), 0, 255) // 混合绿
            let fb = clampI(Int64(origB * 255.0 * (1.0 - strength) + Float64(eb) * strength + 0.5), 0, 255) // 混合蓝
            dst.px[idx + 2] = UInt8(fr)                 // 写红
            dst.px[idx + 1] = UInt8(fg)                 // 写绿
            dst.px[idx] = UInt8(fb)                     // 写蓝
            x++                                         // 下一列
        }
        y++                                             // 下一行
    }
    return dst                                          // 返回结果
}

