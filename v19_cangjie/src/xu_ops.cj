// =============================================================================
// xu_ops.cj —— 全部手写像素算子（作者：徐某）
// 这里没有 OpenCV、没有 ImageMagick，每一个函数都是按规格第 3 节逐条翻译。
// 所有函数都吃 XuImage、吐新的 XuImage，绝不原地破坏输入（水印除外）。
// =============================================================================
package xuvision                                       // 同包

import std.math.*                                      // 数学函数

// 直方图：RGB + 亮度四条 256 桶，右侧面板绘图用。
public class XuHistogram {                             // 直方图
    public var red: Array<Int64> = Array<Int64>(256, repeat: 0) // 红
    public var green: Array<Int64> = Array<Int64>(256, repeat: 0) // 绿
    public var blue: Array<Int64> = Array<Int64>(256, repeat: 0) // 蓝
    public var luma: Array<Int64> = Array<Int64>(256, repeat: 0) // 亮度
    public var maxCount: Int64 = 1                     // 最大计数
}

// 矩形：人脸定位结果。
public class XuRect {                                  // 矩形
    public var x: Int64 = 0                            // 左
    public var y: Int64 = 0                            // 上
    public var w: Int64 = 0                            // 宽
    public var h: Int64 = 0                            // 高
    public var empty: Bool = true                      // 是否为空
}

// 新建同尺寸图像：所有算子都从这里起步。
func newLike(src: XuImage): XuImage {                  // 同尺寸空图
    return XuImage(src.w, src.h)                       // 直接构造
}

// 三通道查表：曲线组合的最后一步。
public func applyChannelLuts(src: XuImage, lr: Array<Int64>, lg: Array<Int64>, lb: Array<Int64>): XuImage { // 通道查表
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 像素游标
    while (i < src.px.size) {                          // 逐像素
        dst.px[i] = UInt8(lb[Int64(src.px[i])])        // 蓝
        dst.px[i + 1] = UInt8(lg[Int64(src.px[i + 1])]) // 绿
        dst.px[i + 2] = UInt8(lr[Int64(src.px[i + 2])]) // 红
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 曝光：先到线性空间，乘 2^ev，再回 sRGB。
public func opExposure(src: XuImage, ev: Float64): XuImage { // 曝光
    let lut = Array<Int64>(256, repeat: 0)             // 查找表
    let gain = pow(2.0, ev)                            // 增益
    var i: Int64 = 0                                   // 游标
    while (i < 256) {                                  // 构造表
        let lin = srgbToLinear(Float64(i) / 255.0) * gain // 线性乘增益
        lut[i] = unitToByte(linearToSrgb(lin))         // 编码回字节
        i++                                            // 下一个
    }
    return applyChannelLuts(src, lut, lut, lut)        // 一次查表
}

// 亮度对比：v=(v-0.5)*(1+c/100)+0.5+(b/100)*0.5。
public func opBrightnessContrast(src: XuImage, b: Float64, c: Float64): XuImage { // 亮度对比
    let lut = Array<Int64>(256, repeat: 0)             // 表
    var i: Int64 = 0                                   // 游标
    while (i < 256) {                                  // 逐级
        let v = Float64(i) / 255.0                     // 归一
        let out = (v - 0.5) * (1.0 + c / 100.0) + 0.5 + (b / 100.0) * 0.5 // 公式
        lut[i] = unitToByte(out)                       // 写表
        i++                                            // 下一个
    }
    return applyChannelLuts(src, lut, lut, lut)        // 查表
}

// 高光阴影：按亮度做非线性增减。
public func opHighlightsShadows(src: XuImage, hi: Float64, sh: Float64): XuImage { // 高光阴影
    let dst = newLike(src)                             // 目标
    let hk = hi / 100.0 * 0.45                         // 高光系数
    let sk = sh / 100.0 * 0.45                         // 阴影系数
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let r = Float64(src.px[i + 2])                 // 红
        let g = Float64(src.px[i + 1])                 // 绿
        let b = Float64(src.px[i])                     // 蓝
        let luma = luma709(r, g, b) / 255.0            // 归一亮度
        let delta = hk * luma * luma + sk * (1.0 - luma) * (1.0 - luma) // 偏移
        dst.px[i + 2] = UInt8(clampI(Int64(r + delta * 255.0 + 0.5), 0, 255)) // 红
        dst.px[i + 1] = UInt8(clampI(Int64(g + delta * 255.0 + 0.5), 0, 255)) // 绿
        dst.px[i] = UInt8(clampI(Int64(b + delta * 255.0 + 0.5), 0, 255)) // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 白平衡：色温与色调换算成通道增益。
public func opWhiteBalance(src: XuImage, temp: Float64, tint: Float64, sR: Float64, sG: Float64, sB: Float64): XuImage { // 白平衡
    let ref = kelvinToRgb(6500.0)                      // 参考白
    let cur = kelvinToRgb(temp)                        // 当前白
    var gR = ref[0] / maxF(cur[0], 1e-4)               // 红增益
    var gG = ref[1] / maxF(cur[1], 1e-4)               // 绿增益
    var gB = ref[2] / maxF(cur[2], 1e-4)               // 蓝增益
    gG /= (1.0 + tint / 200.0)                         // 色调
    gR *= exp(sR / 100.0)                              // 红微调
    gG *= exp(sG / 100.0)                              // 绿微调
    gB *= exp(sB / 100.0)                              // 蓝微调
    gR = clampF(gR, 0.2, 5.0)                          // 钳制
    gG = clampF(gG, 0.2, 5.0)                          // 钳制
    gB = clampF(gB, 0.2, 5.0)                          // 钳制
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        dst.px[i + 2] = UInt8(clampI(Int64(Float64(src.px[i + 2]) * gR + 0.5), 0, 255)) // 红
        dst.px[i + 1] = UInt8(clampI(Int64(Float64(src.px[i + 1]) * gG + 0.5), 0, 255)) // 绿
        dst.px[i] = UInt8(clampI(Int64(Float64(src.px[i]) * gB + 0.5), 0, 255)) // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 饱和/自然饱和/色相：HSV 空间处理。
public func opColorAdjust(src: XuImage, sat: Float64, vib: Float64, hue: Float64): XuImage { // 颜色调整
    if (abs(sat) < 1e-9 && abs(vib) < 1e-9 && abs(hue) < 1e-9) { return src.cloneImage() } // 无需处理
    let dst = newLike(src)                             // 目标
    let satFactor = 1.0 + sat / 100.0                  // 饱和倍率
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let r = Float64(src.px[i + 2]) / 255.0         // 红
        let g = Float64(src.px[i + 1]) / 255.0         // 绿
        let b = Float64(src.px[i]) / 255.0             // 蓝
        let hsv = rgbToHsv(r, g, b)                    // 转 HSV
        var h = hsv[0] + hue                           // 色相旋转
        if (h >= 360.0) { h -= 360.0 }                 // 归一
        if (h < 0.0) { h += 360.0 }                    // 归一
        var s = clampF(hsv[1] * satFactor, 0.0, 1.0)   // 饱和
        if (abs(vib) > 1e-9) {                          // 自然饱和
            let vf = vib / 100.0 * (1.0 - hsv[1]) * 0.8 // 低饱和多提
            s = clampF(s + vf, 0.0, 1.0)               // 叠加
        }
        let rgb = hsvToRgb(h, s, clampF(hsv[2], 0.0, 1.0)) // 回 RGB
        dst.px[i + 2] = UInt8(unitToByte(rgb[0]))      // 红
        dst.px[i + 1] = UInt8(unitToByte(rgb[1]))      // 绿
        dst.px[i] = UInt8(unitToByte(rgb[2]))          // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 伽马：v^(1/g)。
public func opGamma(src: XuImage, gamma: Float64): XuImage { // 伽马
    let g = if (gamma > 0.05) { gamma } else { 0.05 }   // 下限
    let lut = Array<Int64>(256, repeat: 0)             // 表
    var i: Int64 = 0                                   // 游标
    while (i < 256) { lut[i] = unitToByte(pow(Float64(i) / 255.0, 1.0 / g)); i++ } // 构造
    return applyChannelLuts(src, lut, lut, lut)        // 查表
}

// 灰度：权重可正可负，和为零时退回等权。
public func opGrayscale(src: XuImage, wr: Int64, wg: Int64, wb: Int64): XuImage { // 灰度
    var sum = Float64(wr + wg + wb)                    // 权重和
    if (abs(sum) < 1e-6) { sum = 1.0 }                 // 防零
    let kr = Float64(wr) / sum                         // 红权重
    let kg = Float64(wg) / sum                         // 绿权重
    let kb = Float64(wb) / sum                         // 蓝权重
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let v = clampI(Int64(Float64(src.px[i + 2]) * kr + Float64(src.px[i + 1]) * kg + Float64(src.px[i]) * kb + 0.5), 0, 255) // 加权
        dst.px[i] = UInt8(v); dst.px[i + 1] = UInt8(v); dst.px[i + 2] = UInt8(v) // 三通道相同
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 盒式模糊：行列两遍前缀和滑动窗口，O(1)/像素。
public func opBoxBlur(src: XuImage, radius: Int64): XuImage { // 盒式模糊
    if (radius <= 0) { return src.cloneImage() }       // 无需处理
    let w = src.w; let h = src.h                       // 尺寸
    let tmp = Array<Float64>(w * h * 4, repeat: 0.0)     // 横向结果
    var c: Int64 = 0                                   // 通道
    while (c < 4) {                                    // 四通道
        var y: Int64 = 0                               // 行
        while (y < h) {                                // 逐行
            var sum = 0.0                              // 滑动和
            var k = -radius                            // 窗口起点
            while (k <= radius) {                      // 初始化窗口
                let xx = clampI(k, 0, w - 1)           // 边界钳制
                sum += Float64(src.px[(y * w + xx) * 4 + c]) // 累加
                k++                                    // 前进
            }
            var x: Int64 = 0                           // 列
            while (x < w) {                            // 逐列
                tmp[(y * w + x) * 4 + c] = sum / Float64(radius * 2 + 1) // 写入均值
                let outX = clampI(x - radius, 0, w - 1) // 移出
                let inX = clampI(x + radius + 1, 0, w - 1) // 移入
                sum += Float64(src.px[(y * w + inX) * 4 + c]) - Float64(src.px[(y * w + outX) * 4 + c]) // 更新
                x++                                    // 下一列
            }
            y++                                        // 下一行
        }
        c++                                            // 下一通道
    }
    let dst = newLike(src)                             // 目标
    c = 0                                              // 重置通道
    while (c < 4) {                                    // 纵向
        var x: Int64 = 0                               // 列
        while (x < w) {                                // 逐列
            var sum = 0.0                              // 滑动和
            var k = -radius                            // 起点
            while (k <= radius) {                      // 初始化
                let yy = clampI(k, 0, h - 1)           // 钳制
                sum += tmp[(yy * w + x) * 4 + c]       // 累加
                k++                                    // 前进
            }
            var y: Int64 = 0                           // 行
            while (y < h) {                            // 逐行
                dst.px[(y * w + x) * 4 + c] = UInt8(clampI(Int64(sum / Float64(radius * 2 + 1) + 0.5), 0, 255)) // 写回
                let outY = clampI(y - radius, 0, h - 1) // 移出
                let inY = clampI(y + radius + 1, 0, h - 1) // 移入
                sum += tmp[(inY * w + x) * 4 + c] - tmp[(outY * w + x) * 4 + c] // 更新
                y++                                    // 下一行
            }
            x++                                        // 下一列
        }
        c++                                            // 下一通道
    }
    return dst                                         // 返回
}

// 均值滤波：与盒式模糊同义，规格单独列了名字。
public func opMeanFilter(src: XuImage, radius: Int64): XuImage { // 均值
    return opBoxBlur(src, radius)                      // 复用
}

// 高斯近似：三次盒式模糊。
public func opGaussianBlur(src: XuImage, sigma: Float64): XuImage { // 高斯
    if (sigma <= 0.1) { return src.cloneImage() }      // 无需
    let r1 = clampI(Int64(sigma * 0.75 + 0.5), 1, 200) // 第一半径
    let r2 = clampI(Int64(sigma * 0.6 + 0.5), 1, 200)  // 第二半径
    var img = opBoxBlur(src, r1)                       // 第一遍
    img = opBoxBlur(img, r2)                           // 第二遍
    img = opBoxBlur(img, r1)                           // 第三遍
    return img                                         // 返回
}

// 动感模糊：沿角度双线性采样。
public func opMotionBlur(src: XuImage, angle: Float64, len: Int64): XuImage { // 动感模糊
    let half = clampI(len / 2, 1, 100)                 // 半长
    let rad = angle * XU_DEG2RAD                       // 弧度
    let dx = cos(rad); let dy = sin(rad)               // 方向
    let dst = newLike(src)                             // 目标
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            var ar = 0.0; var ag = 0.0; var ab = 0.0   // 累加
            var k = -half                              // 采样点
            while (k <= half) {                        // 沿线
                let p = src.sampleBilinear(Float64(x) + dx * Float64(k), Float64(y) + dy * Float64(k)) // 采样
                ar += Float64((p >> 16) & 0xFF)        // 红
                ag += Float64((p >> 8) & 0xFF)         // 绿
                ab += Float64(p & 0xFF)                // 蓝
                k++                                    // 前进
            }
            let n = Float64(half * 2 + 1)              // 点数
            let o = (y * src.w + x) * 4                // 偏移
            dst.px[o + 2] = UInt8(clampI(Int64(ar / n + 0.5), 0, 255)) // 红
            dst.px[o + 1] = UInt8(clampI(Int64(ag / n + 0.5), 0, 255)) // 绿
            dst.px[o] = UInt8(clampI(Int64(ab / n + 0.5), 0, 255)) // 蓝
            dst.px[o + 3] = src.px[o + 3]              // 透明
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// 径向模糊：向中心缩放采样。
public func opRadialBlur(src: XuImage, strength: Int64): XuImage { // 径向模糊
    let samples = clampI(strength, 4, 24)              // 采样数
    let k = Float64(strength) / 100.0                  // 强度比
    let cx = Float64(src.w) / 2.0                      // 中心
    let cy = Float64(src.h) / 2.0                      // 中心
    let dst = newLike(src)                             // 目标
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            var ar = 0.0; var ag = 0.0; var ab = 0.0   // 累加
            var s: Int64 = 0                           // 采样序号
            while (s < samples) {                      // 逐样本
                let t = 1.0 - Float64(s) / Float64(samples) * k // 缩放
                let px = cx + (Float64(x) - cx) * t    // 采样 X
                let py = cy + (Float64(y) - cy) * t    // 采样 Y
                let p = src.sampleBilinear(px, py)     // 采样
                ar += Float64((p >> 16) & 0xFF)        // 红
                ag += Float64((p >> 8) & 0xFF)         // 绿
                ab += Float64(p & 0xFF)                // 蓝
                s++                                    // 下一个
            }
            let n = Float64(samples)                   // 样本数
            let o = (y * src.w + x) * 4                // 偏移
            dst.px[o + 2] = UInt8(clampI(Int64(ar / n + 0.5), 0, 255)) // 红
            dst.px[o + 1] = UInt8(clampI(Int64(ag / n + 0.5), 0, 255)) // 绿
            dst.px[o] = UInt8(clampI(Int64(ab / n + 0.5), 0, 255)) // 蓝
            dst.px[o + 3] = src.px[o + 3]              // 透明
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// 反锐化掩膜：模糊后按阈值与强度增强边缘。
public func opUnsharpMask(src: XuImage, radius: Float64, amount: Float64, threshold: Float64): XuImage { // 反锐化
    if (amount <= 1e-6) { return src.cloneImage() }    // 无需
    let blur = opGaussianBlur(src, radius)             // 模糊图
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        var c: Int64 = 0                               // 通道
        while (c < 3) {                                // RGB
            let p = Float64(src.px[i + c])             // 原值
            let b = Float64(blur.px[i + c])            // 模糊值
            let diff = p - b                           // 差值
            var v = p                                  // 默认
            if (abs(diff) >= threshold * 2.55) { v = p + diff * amount } // 超过阈值才增强
            dst.px[i + c] = UInt8(clampI(Int64(v + 0.5), 0, 255)) // 写回
            c++                                        // 下一通道
        }
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 降噪：3×3 双边权重近似，亮度保边，再压色度。
public func opDenoise(src: XuImage, luma: Float64, chroma: Float64): XuImage { // 降噪
    let sigma = maxF(1.0, luma / 100.0 * 55.0)         // 亮度 sigma
    let keep = 1.0 - clampF(luma, 0.0, 100.0) / 200.0  // 保留原图比例
    let twoSigma2 = 2.0 * sigma * sigma                // 分母
    let dst = newLike(src)                             // 目标
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            let center = src.getArgb(x, y)             // 中心像素
            let cl = luma709(Float64((center >> 16) & 0xFF), Float64((center >> 8) & 0xFF), Float64(center & 0xFF)) // 中心亮度
            var sr = 0.0; var sg = 0.0; var sb = 0.0; var sw = 0.0 // 加权和
            var dy: Int64 = -1                         // 邻域
            while (dy <= 1) {                          // 三行
                var dx: Int64 = -1                     // 三列
                while (dx <= 1) {                      // 逐点
                    let p = src.getArgb(x + dx, y + dy) // 邻点
                    let pr = Float64((p >> 16) & 0xFF) // 红
                    let pg = Float64((p >> 8) & 0xFF)  // 绿
                    let pb = Float64(p & 0xFF)         // 蓝
                    let pl = luma709(pr, pg, pb)       // 邻点亮度
                    let d = pl - cl                    // 亮度差
                    let wgt = exp(-(d * d) / twoSigma2) // 双边权重
                    sr += pr * wgt; sg += pg * wgt; sb += pb * wgt; sw += wgt // 累加
                    dx++                               // 下一列
                }
                dy++                                   // 下一行
            }
            let o = (y * src.w + x) * 4                // 偏移
            var rr = lerp(Float64(src.px[o + 2]), sr / sw, 1.0 - keep) // 红
            var gg = lerp(Float64(src.px[o + 1]), sg / sw, 1.0 - keep) // 绿
            var bb = lerp(Float64(src.px[o]), sb / sw, 1.0 - keep) // 蓝
            if (chroma > 1e-6) {                       // 色度降噪
                let lm = 0.28 * rr + 0.62 * gg + 0.10 * bb // 亮度
                let ck = clampF(chroma / 100.0 * 0.7, 0.0, 1.0) // 色度强度
                rr = lerp(rr, lm, ck)                  // 红向亮度靠
                gg = lerp(gg, lm, ck)                  // 绿向亮度靠
                bb = lerp(bb, lm, ck)                  // 蓝向亮度靠
            }
            dst.px[o + 2] = UInt8(clampI(Int64(rr + 0.5), 0, 255)) // 红
            dst.px[o + 1] = UInt8(clampI(Int64(gg + 0.5), 0, 255)) // 绿
            dst.px[o] = UInt8(clampI(Int64(bb + 0.5), 0, 255)) // 蓝
            dst.px[o + 3] = src.px[o + 3]              // 透明
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// 清晰度：反锐化，半径由调用方按短边计算。
public func opClarity(src: XuImage, amount: Float64, radius: Int64): XuImage { // 清晰度
    return opUnsharpMask(src, Float64(radius), amount / 100.0 * 0.9, 0.0) // 复用反锐化
}

// 去雾：暗通道近似 + 透射率公式，负值反向混合。
public func opDehaze(src: XuImage, amount: Float64): XuImage { // 去雾
    if (abs(amount) < 1e-6) { return src.cloneImage() } // 无需
    let r = clampI((if (src.w < src.h) { src.w } else { src.h }) / 40, 1, 20) // 半径
    let veil = opBoxBlur(src, r)                       // 雾幕
    let dst = newLike(src)                             // 目标
    let k = amount / 100.0                             // 强度
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let pr = Float64(src.px[i + 2]); let pg = Float64(src.px[i + 1]); let pb = Float64(src.px[i]) // 原值
        let vr = Float64(veil.px[i + 2]); let vg = Float64(veil.px[i + 1]); let vb = Float64(veil.px[i]) // 雾幕
        if (k > 0.0) {                                 // 去雾
            let dark = minF(vr, minF(vg, vb))          // 暗通道
            let t = clampF(1.0 - k * dark / 255.0 * 0.85, 0.25, 1.0) // 透射
            dst.px[i + 2] = UInt8(clampI(Int64(((pr / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15) * 255.0 + 0.5), 0, 255)) // 红
            dst.px[i + 1] = UInt8(clampI(Int64(((pg / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15) * 255.0 + 0.5), 0, 255)) // 绿
            dst.px[i] = UInt8(clampI(Int64(((pb / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15) * 255.0 + 0.5), 0, 255)) // 蓝
        } else {                                       // 加雾
            let mixK = -k * 0.85                       // 混合比
            dst.px[i + 2] = UInt8(clampI(Int64(lerp(pr, vr * 0.55 + 245.0 * 0.45, mixK) + 0.5), 0, 255)) // 红
            dst.px[i + 1] = UInt8(clampI(Int64(lerp(pg, vg * 0.55 + 245.0 * 0.45, mixK) + 0.5), 0, 255)) // 绿
            dst.px[i] = UInt8(clampI(Int64(lerp(pb, vb * 0.55 + 245.0 * 0.45, mixK) + 0.5), 0, 255)) // 蓝
        }
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 3×3 卷积：kernel 行优先，gray 为真时先转灰度。
public func opConvolve3x3(src: XuImage, kernel: Array<Float64>, bias: Float64, gray: Bool): XuImage { // 卷积
    let dst = newLike(src)                             // 目标
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            var sr = 0.0; var sg = 0.0; var sb = 0.0   // 累加
            var ky: Int64 = -1                         // 核行
            while (ky <= 1) {                          // 三行
                var kx: Int64 = -1                     // 核列
                while (kx <= 1) {                      // 三列
                    let k = kernel[(ky + 1) * 3 + (kx + 1)] // 权重
                    let p = src.getArgb(x + kx, y + ky) // 邻点
                    var r = Float64((p >> 16) & 0xFF)  // 红
                    var g = Float64((p >> 8) & 0xFF)   // 绿
                    var b = Float64(p & 0xFF)          // 蓝
                    if (gray) { let l = luma709(r, g, b); r = l; g = l; b = l } // 灰度
                    sr += r * k; sg += g * k; sb += b * k // 累加
                    kx++                               // 下一列
                }
                ky++                                   // 下一行
            }
            let o = (y * src.w + x) * 4                // 偏移
            dst.px[o + 2] = UInt8(clampI(Int64(sr + bias + 0.5), 0, 255)) // 红
            dst.px[o + 1] = UInt8(clampI(Int64(sg + bias + 0.5), 0, 255)) // 绿
            dst.px[o] = UInt8(clampI(Int64(sb + bias + 0.5), 0, 255)) // 蓝
            dst.px[o + 3] = src.px[o + 3]              // 透明
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// Sobel 边缘：灰度后求梯度幅值。
public func opSobel(src: XuImage): XuImage {            // Sobel
    let dst = newLike(src)                             // 目标
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            var gx = 0.0; var gy = 0.0                 // 梯度
            var ky: Int64 = -1                         // 核行
            while (ky <= 1) {                          // 三行
                var kx: Int64 = -1                     // 核列
                while (kx <= 1) {                      // 三列
                    let p = src.getArgb(x + kx, y + ky) // 邻点
                    let l = luma709(Float64((p >> 16) & 0xFF), Float64((p >> 8) & 0xFF), Float64(p & 0xFF)) // 亮度
                    let wx = Float64(kx) * (2.0 - Float64(abs(ky))) // X 权重
                    let wy = Float64(ky) * (2.0 - Float64(abs(kx))) // Y 权重
                    gx += l * wx; gy += l * wy         // 累加
                    kx++                               // 下一列
                }
                ky++                                   // 下一行
            }
            let mag = clampI(Int64(sqrt(gx * gx + gy * gy) + 0.5), 0, 255) // 幅值
            let o = (y * src.w + x) * 4                // 偏移
            dst.px[o] = UInt8(mag); dst.px[o + 1] = UInt8(mag); dst.px[o + 2] = UInt8(mag) // 灰色
            dst.px[o + 3] = src.px[o + 3]              // 透明
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// Sobel 叠加：边缘处染红并压暗绿蓝。
public func opSobelOverlay(src: XuImage, threshold: Int64, opacity: Float64): XuImage { // 边缘叠加
    let edges = opSobel(src)                           // 边缘图
    let dst = src.cloneImage()                         // 目标副本
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let e = Int64(edges.px[i])                     // 边缘强度
        if (e > threshold) {                           // 超过阈值
            let k = opacity * Float64(e) / 255.0       // 透明度
            dst.px[i + 2] = UInt8(clampI(Int64(lerp(Float64(src.px[i + 2]), 255.0, k) + 0.5), 0, 255)) // 红
            dst.px[i + 1] = UInt8(clampI(Int64(lerp(Float64(src.px[i + 1]), 30.0, k) + 0.5), 0, 255)) // 绿
            dst.px[i] = UInt8(clampI(Int64(lerp(Float64(src.px[i]), 30.0, k) + 0.5), 0, 255)) // 蓝
        }
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 固定阈值二值化。
public func opThresholdFixed(src: XuImage, threshold: Int64): XuImage { // 固定阈值
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let l = luma709(Float64(src.px[i + 2]), Float64(src.px[i + 1]), Float64(src.px[i])) // 亮度
        let v: UInt8 = if (l >= Float64(threshold)) { 255 } else { 0 } // 二值
        dst.px[i] = v; dst.px[i + 1] = v; dst.px[i + 2] = v // 写三通道
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 自适应阈值：隔点平均亮度做阈值。
public func opThresholdAdaptive(src: XuImage): XuImage { // 自适应阈值
    var sum = 0.0                                      // 亮度和
    var count: Int64 = 0                               // 样本数
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 隔行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 隔列
            sum += luma709(Float64(src.px[(y * src.w + x) * 4 + 2]), Float64(src.px[(y * src.w + x) * 4 + 1]), Float64(src.px[(y * src.w + x) * 4])) // 累加
            count++                                    // 计数
            x += 4                                     // 跳四列
        }
        y += 4                                         // 跳四行
    }
    let mean = if (count > 0) { sum / Float64(count) } else { 128.0 } // 均值
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let l = luma709(Float64(src.px[i + 2]), Float64(src.px[i + 1]), Float64(src.px[i])) // 亮度
        let v: UInt8 = if (l >= mean) { 255 } else { 0 } // 二值
        dst.px[i] = v; dst.px[i + 1] = v; dst.px[i + 2] = v // 写
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 色调分离：每通道量化到 levels 级。
public func opPosterize(src: XuImage, levels: Int64): XuImage { // 色调分离
    let n = clampI(levels, 2, 32)                      // 级数
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        var c: Int64 = 0                               // 通道
        while (c < 3) {                                // RGB
            let v = Int64(src.px[i + c])               // 原值
            let q = Int64(Float64(v) / 255.0 * Float64(n - 1) + 0.5) // 量化
            dst.px[i + c] = UInt8(clampI(q * 255 / (n - 1), 0, 255)) // 还原
            c++                                        // 下一通道
        }
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 伪彩色：hue=270-270*luma，s=0.85，v=0.25+0.9*luma。
public func opPseudocolor(src: XuImage): XuImage {      // 伪彩色
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let l = luma709(Float64(src.px[i + 2]), Float64(src.px[i + 1]), Float64(src.px[i])) / 255.0 // 亮度
        let hue = 270.0 - 270.0 * l                    // 色相
        let rgb = hsvToRgb(hue, 0.85, 0.25 + 0.9 * l)  // 转换
        dst.px[i + 2] = UInt8(unitToByte(rgb[0]))      // 红
        dst.px[i + 1] = UInt8(unitToByte(rgb[1]))      // 绿
        dst.px[i] = UInt8(unitToByte(rgb[2]))          // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 对数变换：log(1+k*v)/log(1+k)。
public func opToneLog(src: XuImage, strength: Float64): XuImage { // 对数
    let k = maxF(strength, 0.01)                       // 强度
    let lut = Array<Int64>(256, repeat: 0)             // 表
    var i: Int64 = 0                                   // 游标
    while (i < 256) {                                  // 逐级
        let v = Float64(i) / 255.0                     // 归一
        lut[i] = unitToByte(log(1.0 + k * v) / log(1.0 + k)) // 对数
        i++                                            // 下一个
    }
    return applyChannelLuts(src, lut, lut, lut)        // 查表
}

// 反色。
public func opInvert(src: XuImage): XuImage {           // 反色
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        dst.px[i] = UInt8(255 - Int64(src.px[i]))      // 蓝
        dst.px[i + 1] = UInt8(255 - Int64(src.px[i + 1])) // 绿
        dst.px[i + 2] = UInt8(255 - Int64(src.px[i + 2])) // 红
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 分段拉伸：按 param 百分比裁掉两端再拉满。
public func opContrastStretch(src: XuImage, param: Int64): XuImage { // 分段线性
    let hist = Array<Int64>(256, repeat: 0)            // 亮度直方图
    var i: Int64 = 0                                   // 游标
    var total: Int64 = 0                               // 总数
    while (i < src.px.size) {                          // 逐像素
        let l = clampI(Int64(luma709(Float64(src.px[i + 2]), Float64(src.px[i + 1]), Float64(src.px[i])) + 0.5), 0, 255) // 亮度
        hist[l]++                                      // 计数
        total++                                        // 总数
        i += 4                                         // 下一个
    }
    let cut = total * clampI(param, 0, 49) / 200       // 两端裁剪量
    var acc: Int64 = 0                                 // 累积
    var lo: Int64 = 0                                  // 低端
    i = 0                                              // 扫描
    while (i < 256) { acc += hist[i]; if (acc > cut) { lo = i; break }; i++ } // 低端
    acc = 0                                            // 重置
    var hi: Int64 = 255                                // 高端
    i = 255                                            // 反向扫描
    while (i >= 0) { acc += hist[i]; if (acc > cut) { hi = i; break }; i-- } // 高端
    if (hi <= lo) { hi = lo + 1 }                      // 防止除零
    let lut = Array<Int64>(256, repeat: 0)             // 映射表
    i = 0                                              // 构造
    while (i < 256) { lut[i] = clampI((i - lo) * 255 / (hi - lo), 0, 255); i++ } // 拉伸
    return applyChannelLuts(src, lut, lut, lut)        // 查表
}

// 像素化：取块平均。
public func opPixelate(src: XuImage, block: Int64): XuImage { // 像素化
    let b = clampI(block, 2, 256)                      // 块大小
    let dst = newLike(src)                             // 目标
    var by: Int64 = 0                                  // 块行
    while (by < src.h) {                               // 逐块行
        var bx: Int64 = 0                              // 块列
        while (bx < src.w) {                           // 逐块列
            var sr = 0.0; var sg = 0.0; var sb = 0.0; var n = 0.0 // 累加
            var y = by                                  // 行
            while (y < by + b && y < src.h) {          // 块内
                var x = bx                              // 列
                while (x < bx + b && x < src.w) {      // 块内
                    let o = (y * src.w + x) * 4        // 偏移
                    sr += Float64(src.px[o + 2]); sg += Float64(src.px[o + 1]); sb += Float64(src.px[o]) // 累加
                    n += 1.0                           // 计数
                    x++                                // 下一列
                }
                y++                                    // 下一行
            }
            let r = UInt8(clampI(Int64(sr / n + 0.5), 0, 255)) // 平均红
            let g = UInt8(clampI(Int64(sg / n + 0.5), 0, 255)) // 平均绿
            let bl = UInt8(clampI(Int64(sb / n + 0.5), 0, 255)) // 平均蓝
            y = by                                     // 回填
            while (y < by + b && y < src.h) {          // 块内
                var x = bx                             // 列
                while (x < bx + b && x < src.w) {      // 块内
                    let o = (y * src.w + x) * 4        // 偏移
                    dst.px[o + 2] = r; dst.px[o + 1] = g; dst.px[o] = bl // 写入
                    dst.px[o + 3] = src.px[o + 3]      // 透明
                    x++                                // 下一列
                }
                y++                                    // 下一行
            }
            bx += b                                    // 下一块
        }
        by += b                                        // 下一块行
    }
    return dst                                         // 返回
}

// 浮雕：核 {-2,-1,0,-1,1,1,0,1,2} 加 128。
public func opEmboss(src: XuImage): XuImage {           // 浮雕
    let kernel: Array<Float64> = [-2.0, -1.0, 0.0, -1.0, 1.0, 1.0, 0.0, 1.0, 2.0] // 核
    return opConvolve3x3(src, kernel, 128.0, true)     // 卷积
}

// 素描：颜色减淡。
public func opSketch(src: XuImage): XuImage {           // 素描
    let gray = opGrayscale(src, 1, 1, 1)               // 灰度
    let blur = opGaussianBlur(gray, 2.0)               // 模糊
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let g = Float64(src.px[i])                     // 灰度值
        let b = Float64(blur.px[i])                    // 模糊值
        let v = clampI(Int64(g * 255.0 / (255.0 - b + 1.0) + 0.5), 0, 255) // 减淡
        dst.px[i] = UInt8(v); dst.px[i + 1] = UInt8(v); dst.px[i + 2] = UInt8(v) // 写
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 双色调：按亮度在暗部色与亮部色之间插值。
public func opDuotone(src: XuImage, shadow: Int64, highlight: Int64): XuImage { // 双色调
    let sr = Float64((shadow >> 16) & 0xFF); let sg = Float64((shadow >> 8) & 0xFF); let sb = Float64(shadow & 0xFF) // 暗部色
    let hr = Float64((highlight >> 16) & 0xFF); let hg = Float64((highlight >> 8) & 0xFF); let hb = Float64(highlight & 0xFF) // 亮部色
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let l = clampF(luma709(Float64(src.px[i + 2]), Float64(src.px[i + 1]), Float64(src.px[i])) / 255.0, 0.0, 1.0) // 亮度
        dst.px[i + 2] = UInt8(clampI(Int64(lerp(sr, hr, l) + 0.5), 0, 255)) // 红
        dst.px[i + 1] = UInt8(clampI(Int64(lerp(sg, hg, l) + 0.5), 0, 255)) // 绿
        dst.px[i] = UInt8(clampI(Int64(lerp(sb, hb, l) + 0.5), 0, 255)) // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 暗角：径向距离与 smoothstep。
public func opVignette(src: XuImage, amount: Float64, mid: Float64, feather: Float64): XuImage { // 暗角
    let cx = Float64(src.w) / 2.0; let cy = Float64(src.h) / 2.0 // 中心
    let maxD = sqrt(cx * cx + cy * cy)                 // 最大距离
    let m0 = clampF(mid / 100.0, 0.0, 1.0)             // 中点
    let f0 = clampF(feather / 100.0, 0.0, 1.0)         // 羽化
    let dst = newLike(src)                             // 目标
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            let dx = Float64(x) - cx; let dy = Float64(y) - cy // 相对
            let d = sqrt(dx * dx + dy * dy) / maxD     // 归一距离
            let t = smoothstep(m0, m0 + f0, d)         // 平滑
            let f = 1.0 + amount / 100.0 * t           // 系数
            let o = (y * src.w + x) * 4                // 偏移
            dst.px[o + 2] = UInt8(clampI(Int64(Float64(src.px[o + 2]) * f + 0.5), 0, 255)) // 红
            dst.px[o + 1] = UInt8(clampI(Int64(Float64(src.px[o + 1]) * f + 0.5), 0, 255)) // 绿
            dst.px[o] = UInt8(clampI(Int64(Float64(src.px[o]) * f + 0.5), 0, 255)) // 蓝
            dst.px[o + 3] = src.px[o + 3]              // 透明
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// 柔光：模糊后高光掩膜叠加。
public func opSoftGlow(src: XuImage, threshold: Float64, amount: Float64, radius: Float64): XuImage { // 柔光
    let blur = opGaussianBlur(src, maxF(radius, 0.5))  // 模糊
    let dst = src.cloneImage()                         // 目标
    let k = amount / 100.0                             // 强度
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let l = luma709(Float64(src.px[i + 2]), Float64(src.px[i + 1]), Float64(src.px[i])) // 亮度
        let mask = clampF((l - threshold) / maxF(255.0 - threshold, 1.0), 0.0, 1.0) // 高光掩膜
        let m = mask * k * 0.6                         // 混合量
        dst.px[i + 2] = UInt8(clampI(Int64(lerp(Float64(src.px[i + 2]), Float64(blur.px[i + 2]), m) + 0.5), 0, 255)) // 红
        dst.px[i + 1] = UInt8(clampI(Int64(lerp(Float64(src.px[i + 1]), Float64(blur.px[i + 1]), m) + 0.5), 0, 255)) // 绿
        dst.px[i] = UInt8(clampI(Int64(lerp(Float64(src.px[i]), Float64(blur.px[i]), m) + 0.5), 0, 255)) // 蓝
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 光晕 Halation：高光溢出加红光。
public func opHalation(src: XuImage, amount: Float64, scale: Float64, protectEv: Float64): XuImage { // 光晕
    let shortEdge = Float64(if (src.w < src.h) { src.w } else { src.h }) // 短边
    let sigma = maxF(shortEdge / 90.0 * maxF(scale, 0.1), 0.5) // sigma
    let blur = opGaussianBlur(src, sigma)              // 模糊
    let dst = src.cloneImage()                         // 目标
    let k = amount / 100.0                             // 强度
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let l = luma709(Float64(blur.px[i + 2]), Float64(blur.px[i + 1]), Float64(blur.px[i])) // 模糊亮度
        let th = 200.0 + protectEv * 5.0               // 保护阈值
        let mask = clampF((l - th) / maxF(255.0 - th, 1.0), 0.0, 1.0) // 高光掩膜
        dst.px[i + 2] = UInt8(clampI(Int64(Float64(src.px[i + 2]) + 200.0 * mask * k + 0.5), 0, 255)) // 红加最多
        dst.px[i + 1] = UInt8(clampI(Int64(Float64(src.px[i + 1]) + 70.0 * mask * k + 0.5), 0, 255)) // 绿少量
        dst.px[i] = UInt8(clampI(Int64(Float64(src.px[i]) + 25.0 * mask * k + 0.5), 0, 255)) // 蓝极少
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 眩光 Glare：大模糊高光叠加。
public func opGlare(src: XuImage, amount: Float64, threshold: Float64): XuImage { // 眩光
    let shortEdge = Float64(if (src.w < src.h) { src.w } else { src.h }) // 短边
    let blur = opGaussianBlur(src, maxF(shortEdge / 25.0, 1.0)) // 大模糊
    let dst = src.cloneImage()                         // 目标
    let k = amount / 100.0                             // 强度
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let l = luma709(Float64(blur.px[i + 2]), Float64(blur.px[i + 1]), Float64(blur.px[i])) // 模糊亮度
        let mask = clampF((l - threshold) / maxF(255.0 - threshold, 1.0), 0.0, 1.0) // 掩膜
        let add = 255.0 * mask * k * 0.5               // 加量
        dst.px[i + 2] = UInt8(clampI(Int64(Float64(src.px[i + 2]) + add + 0.5), 0, 255)) // 红
        dst.px[i + 1] = UInt8(clampI(Int64(Float64(src.px[i + 1]) + add + 0.5), 0, 255)) // 绿
        dst.px[i] = UInt8(clampI(Int64(Float64(src.px[i]) + add + 0.5), 0, 255)) // 蓝
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 柔光镜：模糊后带类型色偏混合。
public func opDiffusion(src: XuImage, typ: Int64, strength: Float64): XuImage { // 柔光镜
    let shortEdge = Float64(if (src.w < src.h) { src.w } else { src.h }) // 短边
    let blur = opGaussianBlur(src, maxF(shortEdge / 120.0, 0.5)) // 模糊
    var tr = 1.0; var tg = 1.0; var tb = 1.0           // 色偏
    if (typ == 0) { tr = 1.05; tg = 1.0; tb = 0.94 }   // 黑柔
    else if (typ == 1) { tr = 1.02; tg = 1.01; tb = 1.0 } // 白柔
    else { tr = 1.04; tg = 0.98; tb = 1.06 }           // 珠光
    let dst = src.cloneImage()                         // 目标
    let k = clampF(strength / 100.0, 0.0, 1.0) * 0.6   // 混合比
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        dst.px[i + 2] = UInt8(clampI(Int64(lerp(Float64(src.px[i + 2]), Float64(blur.px[i + 2]) * tr, k) + 0.5), 0, 255)) // 红
        dst.px[i + 1] = UInt8(clampI(Int64(lerp(Float64(src.px[i + 1]), Float64(blur.px[i + 1]) * tg, k) + 0.5), 0, 255)) // 绿
        dst.px[i] = UInt8(clampI(Int64(lerp(Float64(src.px[i]), Float64(blur.px[i]) * tb, k) + 0.5), 0, 255)) // 蓝
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 场景宽容度：0.5 两侧分别幂函数压缩。
public func opSceneLatitude(src: XuImage, hiRoom: Float64, shRoom: Float64, rolloff: Float64): XuImage { // 宽容度
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let r = Float64(src.px[i + 2]) / 255.0; let g = Float64(src.px[i + 1]) / 255.0; let b = Float64(src.px[i]) / 255.0 // 归一
        let l = luma709(r, g, b)                       // 亮度
        var nl = l                                     // 新亮度
        if (l > 0.5) { nl = 0.5 + 0.5 * pow((l - 0.5) / 0.5, 1.0 / (1.0 + hiRoom * 0.25)) } // 高光
        else { nl = 0.5 - 0.5 * pow((0.5 - l) / 0.5, 1.0 + shRoom * 0.25) } // 阴影
        let scale = if (l > 1e-6) { nl / l } else { 1.0 } // 比例
        dst.px[i + 2] = UInt8(unitToByte(r * scale))   // 红
        dst.px[i + 1] = UInt8(unitToByte(g * scale))   // 绿
        dst.px[i] = UInt8(unitToByte(b * scale))       // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 对比遮罩：大模糊局部亮度掩膜调整高光阴影。
public func opContrastMask(src: XuImage, highlights: Float64, shadows: Float64): XuImage { // 对比遮罩
    let r = clampI((if (src.w < src.h) { src.w } else { src.h }) / 30, 2, 80) // 半径
    let blur = opBoxBlur(src, r)                       // 局部亮度
    let dst = newLike(src)                             // 目标
    var i: Int64 = 0                                   // 游标
    while (i < src.px.size) {                          // 逐像素
        let l = luma709(Float64(blur.px[i + 2]), Float64(blur.px[i + 1]), Float64(blur.px[i])) / 255.0 // 局部亮度
        let delta = highlights / 100.0 * l * 55.0 + shadows / 100.0 * (1.0 - l) * 55.0 // 偏移
        dst.px[i + 2] = UInt8(clampI(Int64(Float64(src.px[i + 2]) + delta + 0.5), 0, 255)) // 红
        dst.px[i + 1] = UInt8(clampI(Int64(Float64(src.px[i + 1]) + delta + 0.5), 0, 255)) // 绿
        dst.px[i] = UInt8(clampI(Int64(Float64(src.px[i]) + delta + 0.5), 0, 255)) // 蓝
        dst.px[i + 3] = src.px[i + 3]                  // 透明
        i += 4                                         // 下一个
    }
    return dst                                         // 返回
}

// 胶片颗粒：确定性哈希噪声，中间调权重最高。
public func opFilmGrain(src: XuImage, amount: Float64, size: Float64, roughness: Float64, colorRatio: Float64): XuImage { // 颗粒
    if (amount <= 1e-6) { return src.cloneImage() }    // 无需
    let step = clampF(size, 0.5, 8.0)                  // 颗粒尺寸
    let dst = src.cloneImage()                         // 目标
    let amp = amount / 100.0 * 42.0                    // 幅度
    let cr = clampF(colorRatio / 100.0, 0.0, 1.0)      // 彩色比例
    let seedBase = Int64(roughness * 100.0)            // 种子
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            let gx = Int64(Float64(x) / step)          // 网格 X
            let gy = Int64(Float64(y) / step)          // 网格 Y
            let o = (y * src.w + x) * 4                // 偏移
            let l = luma709(Float64(src.px[o + 2]), Float64(src.px[o + 1]), Float64(src.px[o])) / 255.0 // 亮度
            let weight = 0.35 + 0.65 * (1.0 - abs(l - 0.5) * 2.0) // 中间调权重
            let n = noiseHash(gx, gy, seedBase) * amp * weight // 灰度噪声
            let nr = noiseHash(gx, gy, seedBase + 17) * amp * weight // 红噪声
            let ng = noiseHash(gx, gy, seedBase + 31) * amp * weight // 绿噪声
            let nb = noiseHash(gx, gy, seedBase + 47) * amp * weight // 蓝噪声
            dst.px[o + 2] = UInt8(clampI(Int64(Float64(src.px[o + 2]) + n * (1.0 - cr) + nr * cr + 0.5), 0, 255)) // 红
            dst.px[o + 1] = UInt8(clampI(Int64(Float64(src.px[o + 1]) + n * (1.0 - cr) + ng * cr + 0.5), 0, 255)) // 绿
            dst.px[o] = UInt8(clampI(Int64(Float64(src.px[o]) + n * (1.0 - cr) + nb * cr + 0.5), 0, 255)) // 蓝
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

