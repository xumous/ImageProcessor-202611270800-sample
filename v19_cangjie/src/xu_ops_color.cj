// =============================================================================
// xu_ops_color.cj —— 颜色分区、统计、色彩空间、人脸定位、水印（作者：徐某）
// 这些算子比基础模糊更“审美”，参数细、分支多，徐某把它们单独成文件，
// 方便和规格第 3 节的 26~32 条逐项对照。全部纯仓颉实现，不借用任何图像库。
// =============================================================================
package xuvision                                       // 同包

import std.math.*                                      // 数学函数

// 八色区 HSL：45 度一区，环形距离权重。
public func opHslBands(src: XuImage, hue: Array<Float64>, sat: Array<Float64>, lum: Array<Float64>): XuImage { // 八色区
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let r = Float64(src.px[i + 2]) / 255.0         // 红
        let g = Float64(src.px[i + 1]) / 255.0         // 绿
        let b = Float64(src.px[i]) / 255.0             // 蓝
        let hsv = rgbToHsv(r, g, b)                    // HSV
        var h = hsv[0]                                 // 色相
        var s = hsv[1]                                 // 饱和
        var v = hsv[2]                                 // 明度
        if (s > 1e-6) {                                // 灰色不调
            var band: Int64 = 0                        // 色区
            while (band < 8) {                         // 八个区
                let center = Float64(band) * 45.0 + 22.5 // 中心角
                var d = abs(h - center)                // 距离
                if (d > 180.0) { d = 360.0 - d }       // 环形
                let w = maxF(0.0, 1.0 - d / 30.0)      // 权重
                if (w > 0.0) {                         // 有影响
                    h += hue[band] * 0.3 * w           // 色相偏移
                    s *= 1.0 + sat[band] / 100.0 * w   // 饱和
                    v *= 1.0 + lum[band] / 100.0 * w   // 明度
                }
                band++                                 // 下一个
            }
        }
        let rgb = hsvToRgb(h, clampF(s, 0.0, 1.0), clampF(v, 0.0, 1.0)) // 回 RGB
        dst.px[i + 2] = UInt8(unitToByte(rgb[0]))      // 红
        dst.px[i + 1] = UInt8(unitToByte(rgb[1]))      // 绿
        dst.px[i] = UInt8(unitToByte(rgb[2]))          // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 分离色调：阴影与高光分别染色。
public func opSplitTone(src: XuImage, shHue: Float64, shSat: Float64, hiHue: Float64, hiSat: Float64, balance: Float64): XuImage { // 分离色调
    let sRgb = hsvToRgb(shHue, 1.0, 1.0)               // 阴影色
    let hRgb = hsvToRgb(hiHue, 1.0, 1.0)               // 高光色
    let sAmount = shSat / 100.0 * 0.35                 // 阴影量
    let hAmount = hiSat / 100.0 * 0.35                 // 高光量
    let split = 0.5 + balance / 200.0                  // 分界
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let r = Float64(src.px[i + 2]) / 255.0         // 红
        let g = Float64(src.px[i + 1]) / 255.0         // 绿
        let b = Float64(src.px[i]) / 255.0             // 蓝
        let l = luma709(r, g, b)                       // 亮度
        let sw = (1.0 - smoothstep(0.0, split, l)) * sAmount // 阴影掩膜
        let hw = smoothstep(split, 1.0, l) * hAmount   // 高光掩膜
        let nr = r + sRgb[0] * sw + hRgb[0] * hw       // 红
        let ng = g + sRgb[1] * sw + hRgb[1] * hw       // 绿
        let nb = b + sRgb[2] * sw + hRgb[2] * hw       // 蓝
        dst.px[i + 2] = UInt8(unitToByte(nr))          // 写红
        dst.px[i + 1] = UInt8(unitToByte(ng))          // 写绿
        dst.px[i] = UInt8(unitToByte(nb))              // 写蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 三色调色彩平衡：按亮度权重加偏移。
public func opColorBalance(src: XuImage, shadow: Array<Float64>, mid: Array<Float64>, high: Array<Float64>): XuImage { // 色彩平衡
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let r = Float64(src.px[i + 2]); let g = Float64(src.px[i + 1]); let b = Float64(src.px[i]) // 原值
        let l = luma709(r, g, b) / 255.0               // 亮度
        let sw = (1.0 - l) * (1.0 - l)                 // 阴影权重
        let mw = 1.0 - abs(l - 0.5) * 2.0              // 中间调权重
        let hw = l * l                                 // 高光权重
        let dr = (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2 // 红偏移
        let dg = (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2 // 绿偏移
        let db = (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2 // 蓝偏移
        dst.px[i + 2] = UInt8(clampI(Int64(r + dr + 0.5), 0, 255)) // 红
        dst.px[i + 1] = UInt8(clampI(Int64(g + dg + 0.5), 0, 255)) // 绿
        dst.px[i] = UInt8(clampI(Int64(b + db + 0.5), 0, 255)) // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 灰世界增益：跳过过暗过亮像素求平均。
public func estimateGrayWorld(src: XuImage): Array<Float64> { // 灰世界
    var sr = 0.0; var sg = 0.0; var sb = 0.0; var n = 0.0 // 累加
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            let o = (y * src.w + x) * 4                // 偏移
            let r = Float64(src.px[o + 2]); let g = Float64(src.px[o + 1]); let b = Float64(src.px[o]) // 颜色
            let l = luma709(r, g, b)                   // 亮度
            if (l >= 20.0 && l <= 240.0) {             // 只取中间调
                sr += r; sg += g; sb += b; n += 1.0    // 累加
            }
            x += 4                                     // 跳采样
        }
        y += 4                                         // 跳采样
    }
    if (n < 1.0) { return [1.0, 1.0, 1.0] }            // 无样本
    let ar = sr / n; let ag = sg / n; let ab = sb / n  // 平均
    let gray = (ar + ag + ab) / 3.0                    // 灰值
    return [clampF(gray / maxF(ar, 1.0), 0.4, 2.5), clampF(gray / maxF(ag, 1.0), 0.4, 2.5), clampF(gray / maxF(ab, 1.0), 0.4, 2.5)] // 增益
}

// 自动曝光：采样亮度取中位数，目标 0.46。
public func autoExposureEv(src: XuImage): Float64 {     // 自动曝光
    let hist = Array<Int64>(256, repeat: 0)            // 直方图
    var total: Int64 = 0                               // 样本数
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            let o = (y * src.w + x) * 4                // 偏移
            let l = clampI(Int64(luma709(Float64(src.px[o + 2]), Float64(src.px[o + 1]), Float64(src.px[o])) + 0.5), 0, 255) // 亮度
            hist[l]++                                  // 计数
            total++                                    // 总数
            x += 3                                     // 采样
        }
        y += 3                                         // 采样
    }
    if (total == 0) { return 0.0 }                     // 空图
    let half = total / 2                               // 中位
    var acc: Int64 = 0                                 // 累积
    var median: Int64 = 128                            // 中位数
    var i: Int64 = 0                                   // 扫描
    while (i < 256) {                                  // 找中位
        acc += hist[i]                                 // 累加
        if (acc >= half) { median = i; break }         // 命中
        i++                                            // 下一个
    }
    if (median < 1) { median = 1 }                     // 防止零
    return clampF(log(0.46 * 255.0 / Float64(median)) / log(2.0), -3.0, 3.0) // log2
}

// 直方图：RGB 与亮度四条。
public func computeHistogram(src: XuImage): XuHistogram { // 直方图
    let h = XuHistogram()                              // 结果
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let r = Int64(src.px[i + 2]); let g = Int64(src.px[i + 1]); let b = Int64(src.px[i]) // 通道
        h.red[r]++; h.green[g]++; h.blue[b]++          // 计数
        let l = clampI(Int64(luma709(Float64(r), Float64(g), Float64(b)) + 0.5), 0, 255) // 亮度
        h.luma[l]++                                    // 亮度计数
        i += 4                                         // 下一个
    }
    var m: Int64 = 1                                   // 最大
    i = 0                                              // 扫描
    while (i < 256) {                                  // 四通道一起取最大
        if (h.red[i] > m) { m = h.red[i] }             // 红
        if (h.green[i] > m) { m = h.green[i] }         // 绿
        if (h.blue[i] > m) { m = h.blue[i] }           // 蓝
        if (h.luma[i] > m) { m = h.luma[i] }           // 亮度
        i++                                            // 下一个
    }
    h.maxCount = m                                     // 保存
    return h                                           // 返回
}

// 平均色：采样平均。
public func averageColor(src: XuImage): Int64 {         // 平均色
    var sr = 0.0; var sg = 0.0; var sb = 0.0; var n = 0.0 // 累加
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        sr += Float64(src.px[i + 2]); sg += Float64(src.px[i + 1]); sb += Float64(src.px[i]) // 累加
        n += 1.0                                       // 计数
        i += 16                                        // 采样
    }
    if (n < 1.0) { return 0xFF000000 }                 // 空图
    return (0xFF << 24) | (clampI(Int64(sr / n + 0.5), 0, 255) << 16) | (clampI(Int64(sg / n + 0.5), 0, 255) << 8) | clampI(Int64(sb / n + 0.5), 0, 255) // 组装
}

// 3×3 矩阵求逆：色彩空间转换要用。
func inv3(m: Array<Float64>): Array<Float64> {         // 求逆
    let a = m[0]; let b = m[1]; let c = m[2]           // 第一行
    let d = m[3]; let e = m[4]; let f = m[5]           // 第二行
    let g = m[6]; let h = m[7]; let i = m[8]           // 第三行
    let det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g) // 行列式
    let id = if (abs(det) < 1e-9) { 1.0 } else { 1.0 / det } // 逆行列式
    return [(e * i - f * h) * id, (c * h - b * i) * id, (b * f - c * e) * id,
            (f * g - d * i) * id, (a * i - c * g) * id, (c * d - a * f) * id,
            (d * h - e * g) * id, (b * g - a * h) * id, (a * e - b * d) * id] // 逆矩阵
}

// 色彩空间转换：sRGB→XYZ→目标线性→目标 gamma。
public func opConvertColorSpace(src: XuImage, space: String): XuImage { // 色彩空间
    if (space == "sRGB" || space.size == 0) { return src.cloneImage() } // 无需
    let toXyz: Array<Float64> = [0.4124, 0.3576, 0.1805, 0.2126, 0.7152, 0.0722, 0.0193, 0.1192, 0.9505] // sRGB 矩阵
    var target: Array<Float64> = toXyz                 // 目标矩阵
    var gamma = 2.2                                    // 目标 gamma
    if (space == "AdobeRGB") { target = [0.5767, 0.1856, 0.1882, 0.2973, 0.6274, 0.0753, 0.0270, 0.0707, 0.9913]; gamma = 2.19921875 } // AdobeRGB
    else if (space == "ProPhoto") { target = [0.7977, 0.1352, 0.0313, 0.2880, 0.7119, 0.0001, 0.0000, 0.0000, 0.8251]; gamma = 1.8 } // ProPhoto
    else if (space == "DisplayP3") { target = [0.4866, 0.2657, 0.1982, 0.2290, 0.6917, 0.0793, 0.0000, 0.0451, 1.0439]; gamma = 2.2 } // P3
    else if (space == "Rec2020") { target = [0.6369, 0.1446, 0.1689, 0.2627, 0.6780, 0.0593, 0.0000, 0.0281, 1.0600]; gamma = 2.2 } // Rec2020
    let invTarget = inv3(target)                       // 逆矩阵
    let dec = Array<Float64>(256, repeat: 0.0)           // sRGB 解码表
    var i: Int64 = 0                                   // 游标
    while (i < 256) { dec[i] = srgbToLinear(Float64(i) / 255.0); i++ } // 预计算
    let dst = newLike(src)                             // 目标
    i = 0                                              // 复位
    while (i < src.px.size) {                          // 逐像素
        let r = dec[Int64(src.px[i + 2])]              // 线性红
        let g = dec[Int64(src.px[i + 1])]              // 线性绿
        let b = dec[Int64(src.px[i])]                  // 线性蓝
        let X = toXyz[0] * r + toXyz[1] * g + toXyz[2] * b // XYZ X
        let Y = toXyz[3] * r + toXyz[4] * g + toXyz[5] * b // XYZ Y
        let Z = toXyz[6] * r + toXyz[7] * g + toXyz[8] * b // XYZ Z
        let tr = invTarget[0] * X + invTarget[1] * Y + invTarget[2] * Z // 目标红
        let tg = invTarget[3] * X + invTarget[4] * Y + invTarget[5] * Z // 目标绿
        let tb = invTarget[6] * X + invTarget[7] * Y + invTarget[8] * Z // 目标蓝
        dst.px[i + 2] = UInt8(unitToByte(pow(clampF(tr, 0.0, 1.0), 1.0 / gamma))) // 编码红
        dst.px[i + 1] = UInt8(unitToByte(pow(clampF(tg, 0.0, 1.0), 1.0 / gamma))) // 编码绿
        dst.px[i] = UInt8(unitToByte(pow(clampF(tb, 0.0, 1.0), 1.0 / gamma))) // 编码蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 人脸定位：缩略图肤色分割 + 中央区域包围盒，纯手写。
public func opDetectFace(src: XuImage): XuRect {        // 人脸定位
    let out = XuRect()                                 // 默认空
    let step = 4                                       // 采样步长
    var minX = src.w; var minY = src.h; var maxX: Int64 = -1; var maxY: Int64 = -1 // 包围盒
    var count: Int64 = 0                               // 肤色像素数
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            let o = (y * src.w + x) * 4                // 偏移
            let r = Float64(src.px[o + 2]); let g = Float64(src.px[o + 1]); let b = Float64(src.px[o]) // 颜色
            let yy = 0.299 * r + 0.587 * g + 0.114 * b // Y
            let cb = 128.0 - 0.168736 * r - 0.331264 * g + 0.5 * b // Cb
            let cr = 128.0 + 0.5 * r - 0.418688 * g - 0.081312 * b // Cr
            let skin = r > 60.0 && r > g && r > b && r - g > 10.0 && cb >= 77.0 && cb <= 135.0 && cr >= 133.0 && cr <= 180.0 // 肤色判据
            if (skin) {                                // 命中
                if (x < minX) { minX = x }             // 左
                if (y < minY) { minY = y }             // 上
                if (x > maxX) { maxX = x }             // 右
                if (y > maxY) { maxY = y }             // 下
                count++                                // 计数
            }
            x += step                                  // 采样
        }
        y += step                                      // 采样
    }
    if (maxX > minX && maxY > minY && count > 30) {     // 找到合理区域
        out.x = minX; out.y = minY                     // 位置
        out.w = maxX - minX + step                     // 宽
        out.h = maxY - minY + step                     // 高
        out.empty = false                              // 标记有效
    }
    return out                                         // 返回
}

// 水印：文字与图片叠加到图像上。
public func opWatermark(src: XuImage, p: XuParams): XuImage { // 水印
    if (!p.wmEnabled) { return src.cloneImage() }      // 未启用
    let dst = src.cloneImage()                         // 副本
    drawTextWatermark(dst, p)                          // 文字水印
    drawImageWatermark(dst, p)                         // 图片水印
    return dst                                         // 返回
}

