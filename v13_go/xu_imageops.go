// =============================================================================
// xu_imageops.go —— 手写像素算子库（Go 版）
// 作者：徐某
// 说明：本文件的每个算法都是徐某照着原作逐行翻译的，没有调用 OpenCV；
//       大循环用 xuParallel 按行并行，循环体保持简单，方便 CPU 预取。
//       所有函数输入输出都是 *XBitmap，内部按 0xAARRGGBB 处理。
// =============================================================================
package main // 主包

import (
	"math" // 数学
	"sort" // 中位数
)

// XuHistogram 是直方图数据：RGB + 亮度四条 256 桶曲线。
type XuHistogram struct {
	Red      [256]int // 红通道计数
	Green    [256]int // 绿通道计数
	Blue     [256]int // 蓝通道计数
	Luma     [256]int // 亮度计数
	MaxCount int      // 最大计数，用于绘图归一化
}

// xuApplyChannelLUTs 应用三条 256 项通道 LUT（一次遍历完成三通道映射）。
func xuApplyChannelLUTs(src *XBitmap, lr, lg, lb []int) *XBitmap {
	dst := src.Clone() // 复制，保留 alpha
	w := src.W         // 宽
	xuParallel(src.H, func(y int) { // 逐行并行
		row := y * w             // 行起点
		for x := 0; x < w; x++ { // 逐列
			p := dst.Pix[row+x]                                            // 原像素
			a := xuA(p)                                                    // 透明
			dst.Pix[row+x] = xuARGB(a, lr[xuR(p)], lg[xuG(p)], lb[xuB(p)]) // 查表
		}
	})
	return dst // 返回
}

// xuApplyExposure 曝光补偿：在线性光空间乘 2^EV，再编码回 sRGB。
func xuApplyExposure(src *XBitmap, ev float64) *XBitmap {
	if xuAbsF(ev) < 1e-6 { // 无需处理
		return src.Clone()
	}
	gain := math.Pow(2.0, ev)  // 线性增益
	lut := make([]int, 256)    // 单通道表
	for i := 0; i < 256; i++ { // 构建
		lut[i] = xuUnitToByte(xuLinearToSrgb(xuSrgbToLinear(float64(i)/255.0) * gain)) // 物理正确
	}
	return xuApplyChannelLUTs(src, lut, lut, lut) // 应用
}

// xuApplyBrightnessContrast 亮度/对比度：围绕 0.5 中灰线性拉伸，再叠加亮度偏移。
func xuApplyBrightnessContrast(src *XBitmap, brightness, contrast float64) *XBitmap {
	b := brightness / 100.0    // 亮度归一
	c := 1.0 + contrast/100.0  // 对比系数
	lut := make([]int, 256)    // 表
	for i := 0; i < 256; i++ { // 构建
		v := float64(i) / 255.0     // 归一
		v = (v-0.5)*c + 0.5 + b*0.5 // 公式
		lut[i] = xuUnitToByte(v)    // 转字节
	}
	return xuApplyChannelLUTs(src, lut, lut, lut) // 应用
}

// xuApplyHighlightsShadows 高光/阴影恢复：按亮度掩膜分别加/减。
func xuApplyHighlightsShadows(src *XBitmap, highlights, shadows float64) *XBitmap {
	if xuAbsF(highlights) < 1e-6 && xuAbsF(shadows) < 1e-6 { // 无需
		return src.Clone()
	}
	dst := src.Clone()       // 结果
	hi := highlights / 100.0 // 高光系数
	sh := shadows / 100.0    // 阴影系数
	w := src.W               // 宽
	xuParallel(src.H, func(y int) { // 并行
		row := y * w             // 行
		for x := 0; x < w; x++ { // 逐列
			p := dst.Pix[row+x]                                                                                   // 像素
			r := float64(xuR(p)) / 255.0                                                                          // 红
			g := float64(xuG(p)) / 255.0                                                                          // 绿
			bl := float64(xuB(p)) / 255.0                                                                         // 蓝
			luma := xuLuma709f(r, g, bl)                                                                          // 亮度
			delta := hi*luma*luma*0.45 + sh*(1-luma)*(1-luma)*0.45                                                // 增量
			dst.Pix[row+x] = xuARGB(xuA(p), xuUnitToByte(r+delta), xuUnitToByte(g+delta), xuUnitToByte(bl+delta)) // 写入
		}
	})
	return dst // 返回
}

// xuApplyWhiteBalance 白平衡：以 6500K 为基准算三通道增益，叠加色调与微调。
func xuApplyWhiteBalance(src *XBitmap, temperature, tint, sR, sG, sB float64) *XBitmap {
	baseR, baseG, baseB := xuKelvinToRGB(6500.0) // 基准白点
	tR, tG, tB := xuKelvinToRGB(temperature)     // 目标白点
	gainR := 4.0                                 // 红增益初值
	if tR > 1e-4 {                               // 防除零
		gainR = baseR / tR // 计算
	}
	gainG := 4.0   // 绿增益初值
	if tG > 1e-4 { // 防除零
		gainG = baseG / tG // 计算
	}
	gainB := 4.0   // 蓝增益初值
	if tB > 1e-4 { // 防除零
		gainB = baseB / tB // 计算
	}
	gainG *= 1.0 / (1.0 + tint/200.0) // 色调：正=洋红
	gainR *= math.Exp(sR / 100.0)     // 红微调
	gainG *= math.Exp(sG / 100.0)     // 绿微调
	gainB *= math.Exp(sB / 100.0)     // 蓝微调
	gainR = xuClamp(gainR, 0.2, 5.0)  // 限制
	gainG = xuClamp(gainG, 0.2, 5.0)  // 限制
	gainB = xuClamp(gainB, 0.2, 5.0)  // 限制
	dst := src.Clone()                // 结果
	w := src.W                        // 宽
	xuParallel(src.H, func(y int) { // 并行
		row := y * w             // 行
		for x := 0; x < w; x++ { // 逐列
			p := dst.Pix[row+x] // 像素
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuUnitToByte(float64(xuR(p))/255.0*gainR),
				xuUnitToByte(float64(xuG(p))/255.0*gainG),
				xuUnitToByte(float64(xuB(p))/255.0*gainB)) // 三通道乘增益
		}
	})
	return dst // 返回
}

// xuApplyColorAdjust 饱和度/自然饱和度/色相偏移：低饱和区域自然饱和度增强更多。
func xuApplyColorAdjust(src *XBitmap, saturation, vibrance, hueShift float64) *XBitmap {
	if xuAbsF(saturation) < 1e-6 && xuAbsF(vibrance) < 1e-6 && xuAbsF(hueShift) < 1e-6 { // 无需
		return src.Clone()
	}
	dst := src.Clone()                  // 结果
	satFactor := 1.0 + saturation/100.0 // 饱和系数
	vibFactor := vibrance / 100.0       // 自然饱和系数
	doHue := xuAbsF(hueShift) > 1e-6    // 是否转 HSV
	w := src.W                          // 宽
	xuParallel(src.H, func(y int) { // 并行
		row := y * w             // 行
		for x := 0; x < w; x++ { // 逐列
			p := dst.Pix[row+x]          // 像素
			r := float64(xuR(p)) / 255.0 // 红
			g := float64(xuG(p)) / 255.0 // 绿
			b := float64(xuB(p)) / 255.0 // 蓝
			if doHue {                   // 色相旋转
				h, s, v := xuRGBToHSV(r, g, b)        // 转 HSV
				h = math.Mod(h+hueShift+360.0, 360.0) // 旋转
				r, g, b = xuHSVToRGB(h, s, v)         // 转回
			}
			luma := xuLuma709f(r, g, b)         // 亮度
			r = xuLerp(luma, r, satFactor)      // 饱和
			g = xuLerp(luma, g, satFactor)      // 饱和
			b = xuLerp(luma, b, satFactor)      // 饱和
			maxC := math.Max(r, math.Max(g, b)) // 最大通道
			minC := math.Min(r, math.Min(g, b)) // 最小通道
			curSat := 0.0                       // 当前饱和
			if maxC > 1e-6 {                    // 防除零
				curSat = (maxC - minC) / maxC // 计算
			}
			vib := vibFactor * (1.0 - curSat) * 0.8                                            // 低饱和增强更多
			r = xuLerp(luma, r, 1.0+vib)                                                       // 自然饱和
			g = xuLerp(luma, g, 1.0+vib)                                                       // 自然饱和
			b = xuLerp(luma, b, 1.0+vib)                                                       // 自然饱和
			dst.Pix[row+x] = xuARGB(xuA(p), xuUnitToByte(r), xuUnitToByte(g), xuUnitToByte(b)) // 写回
		}
	})
	return dst // 返回
}

// xuApplyGamma 伽马：f(x)=(x/255)^(1/gamma)。
func xuApplyGamma(src *XBitmap, gamma float64) *XBitmap {
	if xuAbsF(gamma-1.0) < 1e-6 { // 无需
		return src.Clone()
	}
	lut := make([]int, 256)            // 表
	inv := 1.0 / math.Max(0.01, gamma) // 指数
	for i := 0; i < 256; i++ {         // 构建
		lut[i] = xuUnitToByte(math.Pow(float64(i)/255.0, inv)) // 写入
	}
	return xuApplyChannelLUTs(src, lut, lut, lut) // 应用
}

// xuToGrayscale 灰度化：按三个整数权重加权平均（可为负权重）。
func xuToGrayscale(src *XBitmap, wr, wg, wb int) *XBitmap {
	dst := src.Clone()                                // 结果
	sum := xuAbsInt(wr) + xuAbsInt(wg) + xuAbsInt(wb) // 权重和
	if sum < 1 {                                      // 防除零
		sum = 1
	}
	w := src.W // 宽
	xuParallel(src.H, func(y int) { // 并行
		row := y * w             // 行
		for x := 0; x < w; x++ { // 逐列
			p := dst.Pix[row+x]                                             // 像素
			gray := xuClampInt((xuR(p)*wr+xuG(p)*wg+xuB(p)*wb)/sum, 0, 255) // 加权
			dst.Pix[row+x] = xuARGB(xuA(p), gray, gray, gray)               // 写灰度
		}
	})
	return dst // 返回
}

// xuAbsInt 整数绝对值。
func xuAbsInt(v int) int {
	if v < 0 { // 负数
		return -v
	}
	return v // 非负
}

// xuBlurPlane 单通道盒式模糊：行/列前缀和做到 O(1)/像素，徐某最得意的优化之一。
func xuBlurPlane(plane []int, w, h, r int) []int {
	tmp := make([]int, len(plane)) // 横向结果
	xuParallel(h, func(y int) { // 每行独立
		prefix := make([]int, w+1) // 行前缀和
		row := y * w               // 行起点
		for x := 0; x < w; x++ {   // 构建
			prefix[x+1] = prefix[x] + plane[row+x] // 累加
		}
		for x := 0; x < w; x++ { // 求均值
			l := x - r // 左边界
			if l < 0 {
				l = 0
			}
			rr := x + r // 右边界
			if rr > w-1 {
				rr = w - 1
			}
			tmp[row+x] = (prefix[rr+1] - prefix[l]) / (rr - l + 1) // 前缀和求平均
		}
	})
	out := make([]int, len(plane)) // 纵向结果
	xuParallel(w, func(x int) { // 每列独立
		prefix := make([]int, h+1) // 列前缀和
		for y := 0; y < h; y++ {   // 构建
			prefix[y+1] = prefix[y] + tmp[y*w+x] // 累加
		}
		for y := 0; y < h; y++ { // 求均值
			t := y - r // 上边界
			if t < 0 {
				t = 0
			}
			b := y + r // 下边界
			if b > h-1 {
				b = h - 1
			}
			out[y*w+x] = (prefix[b+1] - prefix[t]) / (b - t + 1) // 前缀和求平均
		}
	})
	return out // 返回
}

// xuBoxBlur 盒式模糊（均值滤波），三个通道分别处理，保留 alpha。
func xuBoxBlur(src *XBitmap, radius int) *XBitmap {
	if radius <= 0 { // 半径非法
		return src.Clone()
	}
	w, h := src.W, src.H // 尺寸
	maxR := w            // 限幅基准
	if h > maxR {
		maxR = h
	}
	r := radius // 实际半径
	lim := maxR / 2
	if lim < 1 {
		lim = 1
	}
	if r > lim { // 限幅
		r = lim
	}
	dst := src.Clone()          // 结果
	n := w * h                  // 像素数
	for ch := 0; ch < 3; ch++ { // 三个通道
		shift := uint(0) // 位偏移
		if ch == 0 {
			shift = 16 // 红
		} else if ch == 1 {
			shift = 8 // 绿
		}
		plane := make([]int, n) // 单通道平面
		xuParallel(h, func(y int) { // 提取
			row := y * w
			for x := 0; x < w; x++ {
				plane[row+x] = int((dst.Pix[row+x] >> shift) & 0xFF)
			}
		})
		blurred := xuBlurPlane(plane, w, h, r) // 模糊
		xuParallel(h, func(y int) { // 写回
			row := y * w
			for x := 0; x < w; x++ {
				p := dst.Pix[row+x] // 原像素
				rr := xuR(p)        // 红
				gg := xuG(p)        // 绿
				bb := xuB(p)        // 蓝
				if ch == 0 {
					rr = blurred[row+x] // 替换红
				} else if ch == 1 {
					gg = blurred[row+x] // 替换绿
				} else {
					bb = blurred[row+x] // 替换蓝
				}
				dst.Pix[row+x] = xuARGB(xuA(p), rr, gg, bb) // 合成
			}
		})
	}
	return dst // 返回
}

// xuMeanFilter 均值滤波：半径 0 不处理，否则就是盒式模糊。
func xuMeanFilter(src *XBitmap, radius int) *XBitmap {
	if radius <= 0 { // 无需
		return src.Clone()
	}
	return xuBoxBlur(src, radius) // 复用
}

// xuGaussianBlur 高斯模糊：三次盒式近似（σ 越大越平滑）。
func xuGaussianBlur(src *XBitmap, sigma float64) *XBitmap {
	if sigma <= 0.1 { // 太小
		return src.Clone()
	}
	r1 := int(math.Round(sigma * 0.75)) // 第一次半径
	if r1 < 1 {
		r1 = 1
	}
	r2 := int(math.Round(sigma * 0.6)) // 第二次
	if r2 < 1 {
		r2 = 1
	}
	result := xuBoxBlur(src, r1)   // 第一次
	result = xuBoxBlur(result, r2) // 第二次
	result = xuBoxBlur(result, r1) // 第三次
	return result                  // 返回
}

// xuMotionBlur 动感模糊：沿角度方向做线性卷积。
func xuMotionBlur(src *XBitmap, angleDegrees float64, length int) *XBitmap {
	if length <= 1 { // 无需
		return src.Clone()
	}
	w, h := src.W, src.H                   // 尺寸
	rad := angleDegrees * xuDeg2Rad        // 转弧度
	dx, dy := math.Cos(rad), math.Sin(rad) // 方向
	half := length / 2                     // 半长
	if half < 1 {
		half = 1
	}
	dst := xuNewBitmap(w, h) // 输出
	xuParallel(h, func(y int) { // 逐行
		for x := 0; x < w; x++ {
			var r, g, b, a float64           // 累加器
			for k := -half; k <= half; k++ { // 沿方向采样
				p := src.SampleBilinear(float64(x)+dx*float64(k), float64(y)+dy*float64(k)) // 双线性
				a += float64(xuA(p))
				r += float64(xuR(p))
				g += float64(xuG(p))
				b += float64(xuB(p))
			}
			n := float64(half*2 + 1)                                                        // 样本数
			dst.Pix[y*w+x] = xuARGB(int(a/n+0.5), int(r/n+0.5), int(g/n+0.5), int(b/n+0.5)) // 平均
		}
	})
	return dst // 返回
}

// xuRadialBlur 径向模糊：从中心向外缩放采样，产生速度感。
func xuRadialBlur(src *XBitmap, strength int) *XBitmap {
	if strength <= 0 { // 无需
		return src.Clone()
	}
	w, h := src.W, src.H                         // 尺寸
	cx, cy := float64(w-1)/2.0, float64(h-1)/2.0 // 中心
	samples := xuClampInt(strength, 4, 24)       // 采样数
	dst := xuNewBitmap(w, h)                     // 输出
	xuParallel(h, func(y int) { // 逐行
		for x := 0; x < w; x++ {
			var r, g, b, a float64         // 累加
			for k := 0; k < samples; k++ { // 径向采样
				t := 1.0 - float64(k)/float64(samples)*(float64(strength)/100.0)    // 缩放比例
				p := src.SampleBilinear(cx+(float64(x)-cx)*t, cy+(float64(y)-cy)*t) // 采样
				a += float64(xuA(p))
				r += float64(xuR(p))
				g += float64(xuG(p))
				b += float64(xuB(p))
			}
			dst.Pix[y*w+x] = xuARGB(int(a/float64(samples)+0.5), int(r/float64(samples)+0.5), int(g/float64(samples)+0.5), int(b/float64(samples)+0.5)) // 平均
		}
	})
	return dst // 返回
}

// xuUnsharpMask 反锐化掩模：p + (p-blur)*amount，带最小差异阈值。
func xuUnsharpMask(src *XBitmap, radius, amount, threshold float64) *XBitmap {
	if xuAbsF(amount) <= 1e-6 { // 无需
		return src.Clone()
	}
	blurred := xuGaussianBlur(src, math.Max(0.3, radius)) // 模糊版
	dst := src.Clone()                                    // 结果
	thr := threshold * 2.55                               // 阈值换算
	w := src.W                                            // 宽
	xuParallel(src.H, func(y int) { // 逐行
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]                                         // 原
			bp := blurred.Pix[row+x]                                    // 模糊
			dr := xuR(p) - xuR(bp)                                      // 红差
			dg := xuG(p) - xuG(bp)                                      // 绿差
			db := xuB(p) - xuB(bp)                                      // 蓝差
			maxDiff := maxOf3(xuAbsInt(dr), xuAbsInt(dg), xuAbsInt(db)) // 最大差
			if float64(maxDiff) < thr {                                 // 低于阈值不锐化
				continue
			}
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuClampInt(int(float64(xuR(p))+float64(dr)*amount), 0, 255),
				xuClampInt(int(float64(xuG(p))+float64(dg)*amount), 0, 255),
				xuClampInt(int(float64(xuB(p))+float64(db)*amount), 0, 255)) // 锐化
		}
	})
	return dst // 返回
}

// maxOf3 返回三个整数的最大值。
func maxOf3(a, b, c int) int {
	m := a // 初值
	if b > m {
		m = b
	}
	if c > m {
		m = c
	}
	return m // 返回
}

// xuDenoise 边缘保留降噪：3×3 双边权重，随后可做色度降噪。
func xuDenoise(src *XBitmap, luma, chroma float64) *XBitmap {
	if luma <= 0 && chroma <= 0 { // 无需
		return src.Clone()
	}
	w, h := src.W, src.H                    // 尺寸
	sigma := math.Max(1.0, luma/100.0*55.0) // 相似度阈值
	tmp := xuNewBitmap(w, h)                // 中间结果
	xuParallel(h, func(y int) { // 逐行
		for x := 0; x < w; x++ {
			center := src.Pix[y*w+x]           // 中心像素
			var sumR, sumG, sumB, sumW float64 // 加权
			for dy := -1; dy <= 1; dy++ {      // 3×3
				for dx := -1; dx <= 1; dx++ {
					p := src.Get(x+dx, y+dy)                                                                                    // 邻域
					diff := float64(xuAbsInt(xuR(p)-xuR(center)) + xuAbsInt(xuG(p)-xuG(center)) + xuAbsInt(xuB(p)-xuB(center))) // 颜色差
					weight := math.Exp(-(diff * diff) / (2*sigma*sigma + 1e-6))                                                 // 高斯权重
					sumR += float64(xuR(p)) * weight
					sumG += float64(xuG(p)) * weight
					sumB += float64(xuB(p)) * weight
					sumW += weight
				}
			}
			keep := 1.0 - luma/200.0 // 保留中心比例
			if sumW <= 1e-9 {        // 防除零
				sumW = 1
			}
			tmp.Pix[y*w+x] = xuARGB(xuA(center),
				xuClampInt(int(float64(xuR(center))*keep+sumR/sumW*(1-keep)), 0, 255),
				xuClampInt(int(float64(xuG(center))*keep+sumG/sumW*(1-keep)), 0, 255),
				xuClampInt(int(float64(xuB(center))*keep+sumB/sumW*(1-keep)), 0, 255)) // 混合
		}
	})
	if chroma > 0 { // 色度降噪
		blurred := xuBoxBlur(tmp, 1) // 轻微模糊
		mix := chroma / 100.0 * 0.7  // 混合比例
		out := tmp.Clone()           // 结果
		xuParallel(h, func(y int) { // 逐行
			row := y * w
			for x := 0; x < w; x++ {
				p := tmp.Pix[row+x]                                    // 原
				bp := blurred.Pix[row+x]                               // 模糊
				y0 := xuLumaPix(p)                                     // 原亮度
				y1 := xuLumaPix(bp)                                    // 模糊亮度
				dr := (float64(xuR(bp)) - y1) - (float64(xuR(p)) - y0) // 红色度差
				dg := (float64(xuG(bp)) - y1) - (float64(xuG(p)) - y0) // 绿色度差
				db := (float64(xuB(bp)) - y1) - (float64(xuB(p)) - y0) // 蓝色度差
				out.Pix[row+x] = xuARGB(xuA(p),
					xuClampInt(int(float64(xuR(p))+dr*mix), 0, 255),
					xuClampInt(int(float64(xuG(p))+dg*mix), 0, 255),
					xuClampInt(int(float64(xuB(p))+db*mix), 0, 255)) // 混合
			}
		})
		return out // 返回
	}
	return tmp // 返回
}

// xuClarity 清晰度/局部对比：大半径反锐化掩模。
func xuClarity(src *XBitmap, amount float64, radius int) *XBitmap {
	if xuAbsF(amount) < 1e-6 { // 无需
		return src.Clone()
	}
	r := radius // 半径
	if r < 2 {
		r = 2
	}
	return xuUnsharpMask(src, float64(r), amount/100.0*0.9, 0) // 复用
}

// xuDehaze 去雾：暗通道先验简化版；负值则加雾。
func xuDehaze(src *XBitmap, amount float64) *XBitmap {
	if xuAbsF(amount) < 1e-6 { // 无需
		return src.Clone()
	}
	w, h := src.W, src.H // 尺寸
	minWH := w           // 短边
	if h < minWH {
		minWH = h
	}
	radius := minWH / 40 // 雾估计半径
	if radius < 2 {
		radius = 2
	}
	veil := xuBoxBlur(src, radius) // 雾层
	k := amount / 100.0            // 强度
	dst := src.Clone()             // 结果
	if k < 0 {                     // 加雾
		mix := math.Min(1.0, -k) * 0.85 // 混合比例
		xuParallel(h, func(y int) {
			row := y * w
			for x := 0; x < w; x++ {
				p := dst.Pix[row+x]                   // 原
				v := veil.Pix[row+x]                  // 雾
				tr := float64(xuR(v))*0.55 + 245*0.45 // 目标雾红
				tg := float64(xuG(v))*0.55 + 245*0.45 // 目标雾绿
				tb := float64(xuB(v))*0.55 + 245*0.45 // 目标雾蓝
				dst.Pix[row+x] = xuARGB(xuA(p),
					xuClampInt(int(float64(xuR(p))*(1-mix)+tr*mix), 0, 255),
					xuClampInt(int(float64(xuG(p))*(1-mix)+tg*mix), 0, 255),
					xuClampInt(int(float64(xuB(p))*(1-mix)+tb*mix), 0, 255)) // 混合
			}
		})
		return dst // 返回
	}
	xuParallel(h, func(y int) { // 去雾
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]  // 原
			v := veil.Pix[row+x] // 雾
			dark := xuR(v)       // 暗通道
			if xuG(v) < dark {
				dark = xuG(v)
			}
			if xuB(v) < dark {
				dark = xuB(v)
			}
			t := xuClamp(1.0-k*(float64(dark)/255.0)*0.85, 0.25, 1.0) // 透射率
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuUnitToByte((float64(xuR(p))/255.0-0.9*(1-t))/t+(1-t)*0.15),
				xuUnitToByte((float64(xuG(p))/255.0-0.9*(1-t))/t+(1-t)*0.15),
				xuUnitToByte((float64(xuB(p))/255.0-0.9*(1-t))/t+(1-t)*0.15)) // 去雾公式
		}
	})
	return dst // 返回
}

// xuConvolve3x3 3×3 卷积；grayResult 表示输出灰度。
func xuConvolve3x3(src *XBitmap, kernel []float64, bias float64, grayResult bool) *XBitmap {
	w, h := src.W, src.H     // 尺寸
	dst := xuNewBitmap(w, h) // 输出
	xuParallel(h, func(y int) { // 逐行
		for x := 0; x < w; x++ {
			var sumR, sumG, sumB float64  // 累加
			for ky := -1; ky <= 1; ky++ { // 3×3
				for kx := -1; kx <= 1; kx++ {
					p := src.Get(x+kx, y+ky)     // 邻域
					k := kernel[(ky+1)*3+(kx+1)] // 系数
					sumR += float64(xuR(p)) * k  // 红
					sumG += float64(xuG(p)) * k  // 绿
					sumB += float64(xuB(p)) * k  // 蓝
				}
			}
			alpha := xuA(src.Pix[y*w+x]) // alpha
			if grayResult {              // 灰度输出
				g := xuClampInt(int((sumR+sumG+sumB)/3.0+bias+0.5), 0, 255)
				dst.Pix[y*w+x] = xuARGB(alpha, g, g, g)
			} else { // 彩色输出
				dst.Pix[y*w+x] = xuARGB(alpha,
					xuClampInt(int(sumR+bias+0.5), 0, 255),
					xuClampInt(int(sumG+bias+0.5), 0, 255),
					xuClampInt(int(sumB+bias+0.5), 0, 255))
			}
		}
	})
	return dst // 返回
}

// xuSobel Sobel 边缘强度图（灰度）。
func xuSobel(src *XBitmap) *XBitmap {
	gray := xuToGrayscale(src, 1, 1, 1)       // 先灰度
	w, h := src.W, src.H                      // 尺寸
	dst := xuNewBitmap(w, h)                  // 输出
	kx := []int{-1, 0, 1, -2, 0, 2, -1, 0, 1} // 横向核
	ky := []int{-1, -2, -1, 0, 0, 0, 1, 2, 1} // 纵向核
	xuParallel(h, func(y int) {
		for x := 0; x < w; x++ {
			gx, gy := 0, 0 // 梯度
			for j := -1; j <= 1; j++ {
				for i := -1; i <= 1; i++ {
					v := xuR(gray.Get(x+i, y+j)) // 灰度值
					idx := (j+1)*3 + (i + 1)     // 核下标
					gx += v * kx[idx]
					gy += v * ky[idx]
				}
			}
			mag := xuClampInt(int(math.Sqrt(float64(gx*gx+gy*gy))), 0, 255) // 幅值
			dst.Pix[y*w+x] = xuARGB(255, mag, mag, mag)
		}
	})
	return dst // 返回
}

// xuSobelOverlay 把红色边缘叠加到彩图。
func xuSobelOverlay(src *XBitmap, threshold int, opacity float64) *XBitmap {
	edges := xuSobel(src)       // 边缘图
	dst := src.Clone()          // 结果
	a := xuClamp(opacity, 0, 1) // 不透明度
	w := src.W                  // 宽
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			e := xuR(edges.Pix[row+x]) // 边缘强度
			if e < threshold {         // 低于阈值
				continue
			}
			p := dst.Pix[row+x]                                                         // 原像素
			r := xuClampInt(int(float64(xuR(p))*(1-a)+255*a), 0, 255)                   // 红
			g := xuClampInt(int(float64(xuG(p))*(1-a)*0.6+float64(xuG(p))*0.4), 0, 255) // 压绿
			b := xuClampInt(int(float64(xuB(p))*(1-a)*0.6+float64(xuB(p))*0.4), 0, 255) // 压蓝
			dst.Pix[row+x] = xuARGB(xuA(p), r, g, b)
		}
	})
	return dst // 返回
}

// xuThresholdFixed 固定阈值二值化（先灰度）。
func xuThresholdFixed(src *XBitmap, threshold int) *XBitmap {
	gray := xuToGrayscale(src, 1, 1, 1) // 灰度
	w := src.W                          // 宽
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := gray.Pix[row+x] // 像素
			v := 0               // 二值
			if xuR(p) > threshold {
				v = 255
			}
			gray.Pix[row+x] = xuARGB(xuA(p), v, v, v)
		}
	})
	return gray // 返回
}

// xuThresholdAdaptive 自适应阈值：隔点采样求平均亮度作为阈值。
func xuThresholdAdaptive(src *XBitmap) (*XBitmap, int) {
	gray := xuToGrayscale(src, 1, 1, 1) // 灰度
	sum := 0                            // 累加
	count := 0                          // 计数
	for y := 0; y < gray.H; y += 2 {    // 隔行
		for x := 0; x < gray.W; x += 2 { // 隔列
			sum += xuR(gray.Pix[y*gray.W+x]) // 累加
			count++
		}
	}
	used := 128 // 默认阈值
	if count > 0 {
		used = sum / count // 平均
	}
	return xuThresholdFixed(gray, used), used // 复用
}

// xuPosterize 色调分离：把 256 级压成 levels 级。
func xuPosterize(src *XBitmap, levels int) *XBitmap {
	n := xuClampInt(levels, 2, 32) // 级数
	lut := make([]int, 256)        // 表
	for i := 0; i < 256; i++ {
		level := int(math.Round(float64(i) / 255.0 * float64(n-1)))     // 量化
		lut[i] = int(math.Round(float64(level) / float64(n-1) * 255.0)) // 反量化
	}
	return xuApplyChannelLUTs(src, lut, lut, lut) // 应用
}

// xuPseudoColor 伪彩色：亮度映射到紫→红→黄→绿→青。
func xuPseudoColor(src *XBitmap) *XBitmap {
	dst := src.Clone() // 结果
	w := src.W         // 宽
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]                                            // 像素
			luma := xuLumaPix(p) / 255.0                                   // 亮度
			hue := 270.0 - 270.0*luma                                      // 色相
			r, g, b := xuHSVToRGB(hue, 0.85, xuClamp(0.25+luma*0.9, 0, 1)) // HSV
			dst.Pix[row+x] = xuARGB(xuA(p), xuUnitToByte(r), xuUnitToByte(g), xuUnitToByte(b))
		}
	})
	return dst // 返回
}

// xuToneLog 对数变换：提亮暗部，参数控制与线性混合比例。
func xuToneLog(src *XBitmap, strength float64) *XBitmap {
	k := xuClamp(strength, 0, 1)   // 强度
	denom := math.Log(1.0 + 255.0) // 归一化分母
	lut := make([]int, 256)        // 表
	for i := 0; i < 256; i++ {
		logV := math.Log(1.0+float64(i)) / denom * 255.0               // 对数曲线
		lut[i] = xuUnitToByte(xuLerp(float64(i)/255.0, logV/255.0, k)) // 混合
	}
	return xuApplyChannelLUTs(src, lut, lut, lut) // 应用
}

// xuInvert 反色。
func xuInvert(src *XBitmap) *XBitmap {
	lut := make([]int, 256) // 表
	for i := 0; i < 256; i++ {
		lut[i] = 255 - i // 反相
	}
	return xuApplyChannelLUTs(src, lut, lut, lut) // 应用
}

// xuContrastStretch 分段线性对比拉伸。
func xuContrastStretch(src *XBitmap, param int) *XBitmap {
	knee := xuClamp(float64(param)/100.0, 0.05, 0.45) // 拐点
	lut := make([]int, 256)                           // 表
	for i := 0; i < 256; i++ {
		x := float64(i) / 255.0 // 输入
		var y float64           // 输出
		if x < knee {           // 暗部压暗
			y = x * 0.5
		} else if x > 1.0-knee { // 亮部提亮
			y = 1.0 - (1.0-x)*0.5
		} else { // 中间拉开
			y = 0.5 + (x-0.5)*1.6
		}
		lut[i] = xuUnitToByte(y) // 写入
	}
	return xuApplyChannelLUTs(src, lut, lut, lut) // 应用
}

// xuPixelate 像素化：块内取平均色。
func xuPixelate(src *XBitmap, block int) *XBitmap {
	b := xuClampInt(block, 2, 256) // 块大小
	w, h := src.W, src.H           // 尺寸
	dst := xuNewBitmap(w, h)       // 输出
	for by := 0; by < h; by += b { // 逐块行
		for bx := 0; bx < w; bx += b { // 逐块列
			x1, y1 := bx+b, by+b // 块边界
			if x1 > w {
				x1 = w
			}
			if y1 > h {
				y1 = h
			}
			var r, g, bl, a, n int64 // 累加
			for y := by; y < y1; y++ {
				for x := bx; x < x1; x++ {
					p := src.Pix[y*w+x] // 像素
					r += int64(xuR(p))
					g += int64(xuG(p))
					bl += int64(xuB(p))
					a += int64(xuA(p))
					n++
				}
			}
			if n < 1 {
				n = 1
			}
			avg := xuARGB(int(a/n), int(r/n), int(g/n), int(bl/n)) // 平均色
			for y := by; y < y1; y++ {
				for x := bx; x < x1; x++ {
					dst.Pix[y*w+x] = avg // 填充
				}
			}
		}
	}
	return dst // 返回
}

// xuEmboss 浮雕。
func xuEmboss(src *XBitmap) *XBitmap {
	return xuConvolve3x3(src, []float64{-2, -1, 0, -1, 1, 1, 0, 1, 2}, 128.0, true) // 经典核
}

// xuSketch 素描：灰度反相模糊后做颜色减淡。
func xuSketch(src *XBitmap) *XBitmap {
	gray := xuToGrayscale(src, 1, 1, 1) // 灰度
	inv := xuInvert(gray)               // 反相
	blurred := xuGaussianBlur(inv, 6.0) // 大模糊
	w := src.W                          // 宽
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			g := xuR(gray.Pix[row+x])    // 灰度
			b := xuR(blurred.Pix[row+x]) // 模糊
			dodge := 255                 // 颜色减淡
			if b < 255 {
				v := int(float64(g) * 255.0 / float64(255-b+1))
				if v < 255 {
					dodge = v
				}
			}
			gray.Pix[row+x] = xuARGB(xuA(gray.Pix[row+x]), dodge, dodge, dodge)
		}
	})
	return gray // 返回
}

// xuDuotone 双色调：按亮度在两种颜色间插值。
func xuDuotone(src *XBitmap, shadow, highlight int) *XBitmap {
	dst := src.Clone()                                                      // 结果
	sr, sg, sb := (shadow>>16)&0xFF, (shadow>>8)&0xFF, shadow&0xFF          // 暗部色
	hr, hg, hb := (highlight>>16)&0xFF, (highlight>>8)&0xFF, highlight&0xFF // 亮部色
	w := src.W                                                              // 宽
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]       // 像素
			t := xuLumaPix(p) / 255.0 // 亮度
			dst.Pix[row+x] = xuARGB(xuA(p),
				int(float64(sr)+float64(hr-sr)*t),
				int(float64(sg)+float64(hg-sg)*t),
				int(float64(sb)+float64(hb-sb)*t)) // 插值
		}
	})
	return dst // 返回
}

// xuVignette 暗角：smoothstep 径向遮罩，正数压暗负数提亮。
func xuVignette(src *XBitmap, amount, midpoint, feather float64) *XBitmap {
	if xuAbsF(amount) < 1e-6 { // 无需
		return src.Clone()
	}
	w, h := src.W, src.H                          // 尺寸
	cx, cy := float64(w-1)/2.0, float64(h-1)/2.0  // 中心
	maxDist := math.Sqrt(cx*cx + cy*cy)           // 最大距离
	mid := xuClamp(midpoint/100.0, 0.05, 0.95)    // 起始
	featherK := xuClamp(feather/100.0, 0.01, 1.0) // 羽化
	strength := amount / 100.0                    // 强度
	dst := src.Clone()                            // 结果
	xuParallel(h, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			dx := (float64(x) - cx) / maxDist // 归一化距离
			dy := (float64(y) - cy) / maxDist
			dist := math.Sqrt(dx*dx + dy*dy)           // 距离
			t := xuSmoothStep(mid, mid+featherK, dist) // 遮罩
			factor := 1.0 + strength*t                 // 增益
			p := dst.Pix[row+x]                        // 像素
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuUnitToByte(float64(xuR(p))/255.0*factor),
				xuUnitToByte(float64(xuG(p))/255.0*factor),
				xuUnitToByte(float64(xuB(p))/255.0*factor))
		}
	})
	return dst // 返回
}

// xuSoftGlow 柔光：高光模糊后屏幕叠加。
func xuSoftGlow(src *XBitmap, threshold, amount, radius float64) *XBitmap {
	if amount <= 0 { // 无强度
		return src.Clone()
	}
	blurred := xuGaussianBlur(src, math.Max(2.0, radius)) // 模糊
	thr := xuClamp(threshold/100.0, 0, 1)                 // 阈值
	k := xuClamp(amount/100.0, 0, 1)                      // 强度
	dst := src.Clone()                                    // 结果
	w := src.W                                            // 宽
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]                                // 原
			b := blurred.Pix[row+x]                            // 模糊
			mask := xuSmoothStep(thr, 1.0, xuLumaPix(b)/255.0) // 高光掩膜
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuUnitToByte((float64(xuR(p))+float64(xuR(b))*mask*k*0.6)/255.0),
				xuUnitToByte((float64(xuG(p))+float64(xuG(b))*mask*k*0.6)/255.0),
				xuUnitToByte((float64(xuB(p))+float64(xuB(b))*mask*k*0.6)/255.0))
		}
	})
	return dst // 返回
}

// xuHalation 光晕：高光溢出偏红。
func xuHalation(src *XBitmap, amount, scale, protectEv float64) *XBitmap {
	if amount <= 0 { // 无强度
		return src.Clone()
	}
	k := xuClamp(amount/100.0, 0, 1) // 强度
	minWH := src.W                   // 短边
	if src.H < minWH {
		minWH = src.H
	}
	sigma := math.Max(2.0, float64(minWH)/90.0*scale) // 扩散
	blurred := xuGaussianBlur(src, sigma)             // 模糊高光
	protect := xuClamp(1.0-protectEv/10.0, 0.15, 1.0) // 保护
	dst := src.Clone()                                // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]                                           // 原
			b := blurred.Pix[row+x]                                       // 模糊
			mask := xuSmoothStep(0.55, 1.0, xuLumaPix(b)/255.0) * protect // 掩膜
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuClampInt(int(float64(xuR(p))+200*mask*k), 0, 255),
				xuClampInt(int(float64(xuG(p))+70*mask*k), 0, 255),
				xuClampInt(int(float64(xuB(p))+25*mask*k), 0, 255))
		}
	})
	return dst // 返回
}

// xuGlare 眩光：大面积高光泛白。
func xuGlare(src *XBitmap, amount, threshold float64) *XBitmap {
	if amount <= 0 { // 无强度
		return src.Clone()
	}
	k := xuClamp(amount/100.0, 0, 1) // 强度
	minWH := src.W                   // 短边
	if src.H < minWH {
		minWH = src.H
	}
	blurred := xuGaussianBlur(src, math.Max(6.0, float64(minWH)/25.0)) // 大模糊
	thr := xuClamp(threshold/100.0, 0, 1)                              // 阈值
	dst := src.Clone()                                                 // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]                                // 原
			b := blurred.Pix[row+x]                            // 模糊
			mask := xuSmoothStep(thr, 1.0, xuLumaPix(b)/255.0) // 掩膜
			add := int(255 * mask * k * 0.5)                   // 泛白量
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuClampInt(xuR(p)+add, 0, 255),
				xuClampInt(xuG(p)+add, 0, 255),
				xuClampInt(xuB(p)+add, 0, 255))
		}
	})
	return dst // 返回
}

// xuDiffusion 柔光镜：模糊混合 + 类型色偏。
func xuDiffusion(src *XBitmap, typ int, strength float64) *XBitmap {
	if strength <= 0 { // 无强度
		return src.Clone()
	}
	k := xuClamp(strength/100.0, 0, 1) // 强度
	minWH := src.W                     // 短边
	if src.H < minWH {
		minWH = src.H
	}
	blurred := xuGaussianBlur(src, math.Max(2.0, float64(minWH)/120.0)) // 模糊
	tr, tg, tb := 1.0, 1.0, 1.0                                         // 色偏
	if typ == 0 {                                                       // 黑柔偏暖
		tr, tg, tb = 1.05, 1.0, 0.94
	} else if typ == 1 { // 白柔
		tr, tg, tb = 1.02, 1.02, 1.02
	} else { // 珠光
		tr, tg, tb = 1.04, 0.98, 1.06
	}
	dst := src.Clone() // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]     // 原
			b := blurred.Pix[row+x] // 模糊
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuUnitToByte((float64(xuR(p))*(1-k*0.6)+float64(xuR(b))*k*0.6*tr)/255.0),
				xuUnitToByte((float64(xuG(p))*(1-k*0.6)+float64(xuG(b))*k*0.6*tg)/255.0),
				xuUnitToByte((float64(xuB(p))*(1-k*0.6)+float64(xuB(b))*k*0.6*tb)/255.0))
		}
	})
	return dst // 返回
}

// xuSceneLatitude 场景宽容度映射：压缩高光/阴影两端。
func xuSceneLatitude(src *XBitmap, highlightRoom, shadowRoom, rolloff float64) *XBitmap {
	if xuAbsF(highlightRoom) < 1e-6 && xuAbsF(shadowRoom) < 1e-6 { // 无需
		return src.Clone()
	}
	m := math.Max(1.0, rolloff) // 过渡指数
	dst := src.Clone()          // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]
			r := float64(xuR(p)) / 255.0
			g := float64(xuG(p)) / 255.0
			b := float64(xuB(p)) / 255.0
			luma := xuLuma709f(r, g, b)          // 亮度
			mapped := luma                       // 映射值
			if highlightRoom > 0 && luma > 0.5 { // 高光压缩
				mapped = 0.5 + 0.5*math.Pow((luma-0.5)/0.5, 1.0/(1.0+highlightRoom*0.25))
			}
			if shadowRoom > 0 && luma < 0.5 { // 阴影提亮
				mapped = 0.5 - 0.5*math.Pow((0.5-luma)/0.5, 1.0+shadowRoom*0.25)
			}
			ratio := 1.0 // 比例
			if luma > 1e-5 {
				ratio = mapped / luma
			}
			scaled := 1.0 + (ratio-1.0)/m // rolloff 调整
			dst.Pix[row+x] = xuARGB(xuA(p), xuUnitToByte(r*scaled), xuUnitToByte(g*scaled), xuUnitToByte(b*scaled))
		}
	})
	return dst // 返回
}

// xuContrastMask 对比遮罩：低频亮度掩膜拉开层次。
func xuContrastMask(src *XBitmap, highlights, shadows float64) *XBitmap {
	if xuAbsF(highlights) < 1e-6 && xuAbsF(shadows) < 1e-6 { // 无需
		return src.Clone()
	}
	minWH := src.W // 短边
	if src.H < minWH {
		minWH = src.H
	}
	baseBlur := xuGaussianBlur(src, math.Max(8.0, float64(minWH)/18.0)) // 低频
	hi := highlights / 100.0                                            // 系数
	sh := shadows / 100.0
	dst := src.Clone() // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]                              // 原
			bp := baseBlur.Pix[row+x]                        // 低频
			local := xuLumaPix(bp) / 255.0                   // 局部亮度
			highMask := xuSmoothStep(0.5, 1.0, local)        // 高光权重
			delta := hi*highMask*55.0 + sh*(1-highMask)*55.0 // 增益
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuClampInt(int(float64(xuR(p))+delta), 0, 255),
				xuClampInt(int(float64(xuG(p))+delta), 0, 255),
				xuClampInt(int(float64(xuB(p))+delta), 0, 255))
		}
	})
	return dst // 返回
}

// xuFilmGrain 胶片颗粒：哈希噪声，中间调最明显。
func xuFilmGrain(src *XBitmap, amount, size, roughness, colorRatio float64) *XBitmap {
	if amount <= 0 { // 无强度
		return src.Clone()
	}
	w, h := src.W, src.H                     // 尺寸
	k := xuClamp(amount/100.0, 0, 1) * 42.0  // 基础幅度
	block := xuClamp(size, 0.5, 4.0)         // 颗粒尺寸
	rough := xuClamp(roughness/100.0, 0, 1)  // 粗糙度
	color := xuClamp(colorRatio/100.0, 0, 1) // 彩色比例
	step := int(math.Round(block * 1.5))     // 采样步长
	if step < 1 {
		step = 1
	}
	dst := src.Clone() // 结果
	xuParallel(h, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]                              // 像素
			luma := xuLumaPix(p) / 255.0                     // 亮度
			weight := 0.35 + 0.65*(1.0-xuAbsF(luma-0.5)*2.0) // 中间调最明显
			n0 := xuNoiseHash(x/step, y/step, 1337)          // 单色噪声
			n1 := xuNoiseHash(x/step, y/step, 7331)          // 彩色噪声
			n2 := xuNoiseHash(x/step, y/step, 4242)          // 彩色噪声
			mono := n0 * k * weight * (1.0 - rough*0.3)      // 单色颗粒
			cr := xuLerp(mono, n1*k*weight, color)           // 红
			cg := xuLerp(mono, n2*k*weight, color)           // 绿
			cb := xuLerp(mono, n0*k*weight, color)           // 蓝
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuClampInt(int(float64(xuR(p))+cr), 0, 255),
				xuClampInt(int(float64(xuG(p))+cg), 0, 255),
				xuClampInt(int(float64(xuB(p))+cb), 0, 255))
		}
	})
	return dst // 返回
}

// xuApplyHslBands 八色区 HSL：45 度一区，环形距离权重。
func xuApplyHslBands(src *XBitmap, hue, sat, lum []float64) *XBitmap {
	dst := src.Clone() // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]
			r := float64(xuR(p)) / 255.0
			g := float64(xuG(p)) / 255.0
			b := float64(xuB(p)) / 255.0
			h, s, v := xuRGBToHSV(r, g, b)        // HSV
			band := xuClampInt(int(h/45.0), 0, 7) // 色区
			center := float64(band)*45.0 + 22.5   // 中心
			dist := xuAbsF(h - center)            // 距离
			if dist > 180 {                       // 环形
				dist = 360 - dist
			}
			weight := 0.0 // 权重
			if 1.0-dist/30.0 > 0 {
				weight = 1.0 - dist/30.0
			}
			if weight > 0 {
				h = math.Mod(h+hue[band]*0.3*weight+360, 360)   // 色相
				s = xuClamp(s*(1+sat[band]/100.0*weight), 0, 1) // 饱和
				v = xuClamp(v*(1+lum[band]/100.0*weight), 0, 1) // 明度
				r, g, b = xuHSVToRGB(h, s, v)                   // 转回
			}
			dst.Pix[row+x] = xuARGB(xuA(p), xuUnitToByte(r), xuUnitToByte(g), xuUnitToByte(b))
		}
	})
	return dst // 返回
}

// xuApplySplitTone 分离色调：阴影/高光各染一种色相。
func xuApplySplitTone(src *XBitmap, shadowHue, shadowSat, highlightHue, highlightSat, balance float64) *XBitmap {
	if shadowSat <= 0 && highlightSat <= 0 { // 无需
		return src.Clone()
	}
	sr, sg, sb := xuHSVToRGB(shadowHue, 1, 1)           // 阴影色
	hr, hg, hb := xuHSVToRGB(highlightHue, 1, 1)        // 高光色
	split := xuClamp(0.5+balance/200.0, 0, 1)           // 分界
	sAmount := xuClamp(shadowSat/100.0, 0, 1) * 0.35    // 阴影强度
	hAmount := xuClamp(highlightSat/100.0, 0, 1) * 0.35 // 高光强度
	dst := src.Clone()                                  // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]
			luma := xuLumaPix(p) / 255.0                               // 亮度
			shadowMask := (1 - xuSmoothStep(0, split, luma)) * sAmount // 阴影权重
			highMask := xuSmoothStep(split, 1, luma) * hAmount         // 高光权重
			r := float64(xuR(p))*(1-shadowMask-highMask) + sr*255*shadowMask + hr*255*highMask
			g := float64(xuG(p))*(1-shadowMask-highMask) + sg*255*shadowMask + hg*255*highMask
			b := float64(xuB(p))*(1-shadowMask-highMask) + sb*255*shadowMask + hb*255*highMask
			dst.Pix[row+x] = xuARGB(xuA(p), xuClampInt(int(r), 0, 255), xuClampInt(int(g), 0, 255), xuClampInt(int(b), 0, 255))
		}
	})
	return dst // 返回
}

// xuApplyColorBalance 三色调平衡：阴影/中间调/高光各加 RGB 偏移。
func xuApplyColorBalance(src *XBitmap, shadow, mid, high []float64) *XBitmap {
	dst := src.Clone() // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]
			luma := xuLumaPix(p) / 255.0  // 亮度
			sw := (1 - luma) * (1 - luma) // 阴影权重
			mw := 1 - xuAbsF(luma-0.5)*2  // 中间调权重
			hw := luma * luma             // 高光权重
			r := float64(xuR(p)) + (shadow[0]*sw+mid[0]*mw+high[0]*hw)*1.2
			g := float64(xuG(p)) + (shadow[1]*sw+mid[1]*mw+high[1]*hw)*1.2
			b := float64(xuB(p)) + (shadow[2]*sw+mid[2]*mw+high[2]*hw)*1.2
			dst.Pix[row+x] = xuARGB(xuA(p), xuUnitToByte(r/255.0), xuUnitToByte(g/255.0), xuUnitToByte(b/255.0))
		}
	})
	return dst // 返回
}

// xuEstimateGrayWorld 灰世界白平衡：返回三通道增益。
func xuEstimateGrayWorld(src *XBitmap) (float64, float64, float64) {
	var sumR, sumG, sumB int64 // 累加
	var count int64            // 计数
	stepX := src.W / 320       // 步长
	if stepX < 1 {
		stepX = 1
	}
	stepY := src.H / 240
	if stepY < 1 {
		stepY = 1
	}
	for y := 0; y < src.H; y += stepY {
		for x := 0; x < src.W; x += stepX {
			p := src.Pix[y*src.W+x]      // 像素
			luma := xuLumaPix(p)         // 亮度
			if luma < 20 || luma > 240 { // 排除极黑极白
				continue
			}
			sumR += int64(xuR(p))
			sumG += int64(xuG(p))
			sumB += int64(xuB(p))
			count++
		}
	}
	avgR, avgG, avgB := 128.0, 128.0, 128.0 // 默认
	if count > 0 {                          // 有样本
		avgR = float64(sumR) / float64(count)
		avgG = float64(sumG) / float64(count)
		avgB = float64(sumB) / float64(count)
	}
	gray := (avgR + avgG + avgB) / 3.0 // 目标灰
	return xuClamp(gray/math.Max(1.0, avgR), 0.4, 2.5),
		xuClamp(gray/math.Max(1.0, avgG), 0.4, 2.5),
		xuClamp(gray/math.Max(1.0, avgB), 0.4, 2.5) // 三增益
}

// xuEstimateAutoExposureEv 自动曝光：中位亮度 → EV。
func xuEstimateAutoExposureEv(src *XBitmap) float64 {
	stepX := src.W / 400 // 步长
	if stepX < 1 {
		stepX = 1
	}
	stepY := src.H / 300
	if stepY < 1 {
		stepY = 1
	}
	samples := make([]int, 0, 1024) // 样本
	for y := 0; y < src.H; y += stepY {
		for x := 0; x < src.W; x += stepX {
			samples = append(samples, int(xuLumaPix(src.Pix[y*src.W+x]))) // 收集亮度
		}
	}
	if len(samples) == 0 { // 无样本
		return 0
	}
	sort.Ints(samples)                         // 排序求中位
	median := float64(samples[len(samples)/2]) // 中位数
	if median < 1 {                            // 防除零
		median = 1
	}
	return xuClamp(math.Log2(0.46*255.0/median), -3, 3) // EV
}

// xuHistogram 统计直方图。
func xuHistogram(src *XBitmap) *XuHistogram {
	h := &XuHistogram{MaxCount: 1} // 结果
	w := src.W
	var r, g, b, l [256]int         // 局部计数
	mutex := make(chan struct{}, 1) // 简易合并锁
	mutex <- struct{}{}             // 先占锁
	xuParallel(src.H, func(y int) {
		var r2, g2, b2, l2 [256]int // 行内计数
		row := y * w
		for x := 0; x < w; x++ {
			p := src.Pix[row+x]
			r2[xuR(p)]++
			g2[xuG(p)]++
			b2[xuB(p)]++
			l2[xuClampInt(int(xuLumaPix(p)), 0, 255)]++
		}
		<-mutex // 加锁
		for i := 0; i < 256; i++ {
			r[i] += r2[i]
			g[i] += g2[i]
			b[i] += b2[i]
			l[i] += l2[i]
		}
		mutex <- struct{}{} // 解锁
	})
	<-mutex // 释放最终锁
	for i := 0; i < 256; i++ {
		h.Red[i] = r[i]
		h.Green[i] = g[i]
		h.Blue[i] = b[i]
		h.Luma[i] = l[i]
		if r[i] > h.MaxCount {
			h.MaxCount = r[i]
		}
		if g[i] > h.MaxCount {
			h.MaxCount = g[i]
		}
		if b[i] > h.MaxCount {
			h.MaxCount = b[i]
		}
	}
	return h // 返回
}

// xuAverageColor 平均颜色（采样加速）。
func xuAverageColor(src *XBitmap) uint32 {
	var r, g, b, n int64 // 累加
	stepX := src.W / 200 // 步长
	if stepX < 1 {
		stepX = 1
	}
	stepY := src.H / 200
	if stepY < 1 {
		stepY = 1
	}
	for y := 0; y < src.H; y += stepY {
		for x := 0; x < src.W; x += stepX {
			p := src.Pix[y*src.W+x]
			r += int64(xuR(p))
			g += int64(xuG(p))
			b += int64(xuB(p))
			n++
		}
	}
	if n < 1 { // 无样本
		return 0
	}
	return xuARGB(255, int(r/n), int(g/n), int(b/n)) // 平均
}

// xuConvertColorSpace 色彩空间转换：sRGB → 目标空间（矩阵 + 目标 gamma）。
func xuConvertColorSpace(src *XBitmap, targetSpace string) *XBitmap {
	space := targetSpace                // 目标
	if space == "" || space == "sRGB" { // 无需
		return src.Clone()
	}
	target := []float64{1, 0, 0, 0, 1, 0, 0, 0, 1} // 默认单位矩阵
	gam := 2.2                                     // 默认 gamma
	switch space {                                 // 目标空间
	case "AdobeRGB":
		target = []float64{0.5767309, 0.1855540, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085}
		gam = 2.19921875
	case "ProPhoto", "ProPhoto RGB":
		target = []float64{0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.8252100}
		gam = 1.8
	case "DisplayP3", "P3":
		target = []float64{0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444}
		gam = 2.2
	case "Rec2020", "BT.2020":
		target = []float64{0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851}
		gam = 2.2
	default: // 未知空间
		return src.Clone()
	}
	srgb := []float64{0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920, 0.9503041} // sRGB→XYZ
	inv := xuInvert3x3(target)                                                                                           // 目标逆矩阵
	combo := make([]float64, 9)                                                                                          // 组合矩阵
	for i := 0; i < 3; i++ {
		for j := 0; j < 3; j++ {
			sum := 0.0
			for k := 0; k < 3; k++ {
				sum += inv[i*3+k] * srgb[k*3+j] // 矩阵乘
			}
			combo[i*3+j] = sum
		}
	}
	dst := src.Clone() // 结果
	w := src.W
	xuParallel(src.H, func(y int) {
		row := y * w
		for x := 0; x < w; x++ {
			p := dst.Pix[row+x]
			r := xuSrgbToLinear(float64(xuR(p)) / 255.0) // 线性化
			g := xuSrgbToLinear(float64(xuG(p)) / 255.0)
			b := xuSrgbToLinear(float64(xuB(p)) / 255.0)
			rr := combo[0]*r + combo[1]*g + combo[2]*b // 目标红
			gg := combo[3]*r + combo[4]*g + combo[5]*b // 目标绿
			bb := combo[6]*r + combo[7]*g + combo[8]*b // 目标蓝
			dst.Pix[row+x] = xuARGB(xuA(p),
				xuUnitToByte(math.Pow(xuClamp(rr, 0, 1), 1.0/gam)),
				xuUnitToByte(math.Pow(xuClamp(gg, 0, 1), 1.0/gam)),
				xuUnitToByte(math.Pow(xuClamp(bb, 0, 1), 1.0/gam)))
		}
	})
	return dst // 返回
}

// xuInvert3x3 3×3 求逆。
func xuInvert3x3(m []float64) []float64 {
	det := m[0]*(m[4]*m[8]-m[5]*m[7]) - m[1]*(m[3]*m[8]-m[5]*m[6]) + m[2]*(m[3]*m[7]-m[4]*m[6]) // 行列式
	if xuAbsF(det) < 1e-12 {                                                                    // 奇异矩阵
		return []float64{1, 0, 0, 0, 1, 0, 0, 0, 1} // 单位阵
	}
	id := 1.0 / det // 逆行列式
	return []float64{
		(m[4]*m[8] - m[5]*m[7]) * id, (m[2]*m[7] - m[1]*m[8]) * id, (m[1]*m[5] - m[2]*m[4]) * id,
		(m[5]*m[6] - m[3]*m[8]) * id, (m[0]*m[8] - m[2]*m[6]) * id, (m[2]*m[3] - m[0]*m[5]) * id,
		(m[3]*m[7] - m[4]*m[6]) * id, (m[1]*m[6] - m[0]*m[7]) * id, (m[0]*m[4] - m[1]*m[3]) * id,
	} // 返回伴随矩阵除以行列式
}
