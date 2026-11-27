// =============================================================================
// xu_math.go —— 公共数学工具箱（Go 版）
// 作者：徐某
// 这份文件只放“到处都要用”的小函数：钳制、插值、平滑阶梯、色彩空间换算、
// 色温转 RGB、HSV 互转、确定性噪声。它们都是纯函数，不持有状态，
// 徐某把它们集中在一处，任何模块都能直接调用，也方便逐个单独验证。
// =============================================================================
package main // 统一主包，GUI 与自检共用

import "math" // 只用到标准库数学函数，零第三方依赖

// xuPi 是圆周率，写全精度，避免角度换算累积误差。
const xuPi = 3.14159265358979323846

// xuDeg2Rad 是度转弧度系数：角度 × 它 = 弧度。
const xuDeg2Rad = xuPi / 180.0

// xuRad2Deg 是弧度转度系数：弧度 × 它 = 角度。
const xuRad2Deg = 180.0 / xuPi

// xuClamp 把浮点数 v 钳制到 [lo, hi]，徐某最常用的一句，防止越界崩溃。
func xuClamp(v, lo, hi float64) float64 {
	if v < lo { // 低于下限
		return lo // 返回下限
	}
	if v > hi { // 高于上限
		return hi // 返回上限
	}
	return v // 区间内原样返回
}

// xuClampInt 是整数版钳制。
func xuClampInt(v, lo, hi int) int {
	if v < lo { // 低于下限
		return lo // 返回下限
	}
	if v > hi { // 高于上限
		return hi // 返回上限
	}
	return v // 区间内原样返回
}

// xuLerp 线性插值：t=0 得 a，t=1 得 b，UI 数值与算法混合都靠它。
func xuLerp(a, b, t float64) float64 {
	return a + (b-a)*t // 标准 lerp 公式，徐某在这里偷懒但正确
}

// xuSmoothStep 平滑阶梯：在 [e0,e1] 内把 0 平滑过渡到 1，两端导数为 0。
func xuSmoothStep(e0, e1, x float64) float64 {
	t := xuClamp((x-e0)/(e1-e0), 0.0, 1.0) // 先归一化并钳制，防除零由调用者保证
	return t * t * (3.0 - 2.0*t)           // 经典 smoothstep 三次多项式
}

// xuByteToUnit 把 0..255 转 0..1。
func xuByteToUnit(v int) float64 {
	return float64(v) / 255.0 // 除法即可，v 已在 0..255
}

// xuUnitToByte 把 0..1 转 0..255，四舍五入并钳制，所有像素写回都过这一关。
func xuUnitToByte(v float64) int {
	return xuClampInt(int(math.Round(xuClamp(v, 0.0, 1.0)*255.0)), 0, 255) // 先钳再乘再取整
}

// xuSrgbToLinear 把 sRGB 编码值（0..1）转线性光值，曝光、模糊必须在光空间做才物理正确。
func xuSrgbToLinear(v float64) float64 {
	if v <= 0.04045 { // 暗部线性段
		return v / 12.92 // 分段公式
	}
	return math.Pow((v+0.055)/1.055, 2.4) // 亮部幂函数段
}

// xuLinearToSrgb 把线性光值转 sRGB 编码值。
func xuLinearToSrgb(v float64) float64 {
	if v <= 0.0031308 { // 暗部线性段
		return v * 12.92 // 分段公式
	}
	return 1.055*math.Pow(v, 1.0/2.4) - 0.055 // 亮部幂函数段
}

// xuLuma709 计算 Rec.709 亮度，输入 0..255。
func xuLuma709(r, g, b int) float64 {
	return 0.2126*float64(r) + 0.7152*float64(g) + 0.0722*float64(b) // 人眼对绿最敏感，所以绿权重最大
}

// xuLuma709f 计算 Rec.709 亮度，输入 0..1。
func xuLuma709f(r, g, b float64) float64 {
	return 0.2126*r + 0.7152*g + 0.0722*b // 与上一版同式，只是值域不同
}

// xuKelvinToRGB 把色温（开尔文）转近似 RGB 乘数，用 Tanner Helland 的经典黑体近似，
// 徐某实测在 2000K~12000K 区间足够平滑，适合做白平衡。
func xuKelvinToRGB(kelvin float64) (float64, float64, float64) {
	k := xuClamp(kelvin, 1000.0, 40000.0) / 100.0 // 先把色温缩到百位，公式要求
	var r, g, b float64 = 255.0, 255.0, 255.0     // 三通道初值
	if k <= 66.0 {                                // 低温段
		r = 255.0                                      // 低温时红通道满值
		g = 99.4708025861*math.Log(k) - 161.1195681661 // 绿色对数近似
		if k <= 19.0 {                                 // 极低温
			b = 0.0 // 蓝色为 0
		} else { // 其它低温
			b = 138.5177312231*math.Log(k-10.0) - 305.0447927307 // 蓝色对数近似
		}
	} else { // 高温段
		r = 329.698727446 * math.Pow(k-60.0, -0.1332047592)  // 红色幂函数近似
		g = 288.1221695283 * math.Pow(k-60.0, -0.0755148492) // 绿色幂函数近似
		b = 255.0                                            // 高温时蓝通道满值
	}
	return xuClamp(r, 0.0, 255.0) / 255.0, // 归一化并输出红
		xuClamp(g, 0.0, 255.0) / 255.0, // 归一化并输出绿
		xuClamp(b, 0.0, 255.0) / 255.0 // 归一化并输出蓝
}

// xuRGBToHSV 把 RGB(0..1) 转 HSV：h∈0..360，s/v∈0..1。
func xuRGBToHSV(r, g, b float64) (h, s, v float64) {
	maxV := math.Max(r, math.Max(g, b)) // 最大通道决定明度
	minV := math.Min(r, math.Min(g, b)) // 最小通道参与饱和度
	delta := maxV - minV                // 色差
	v = maxV                            // 明度
	if maxV <= 1e-9 {                   // 全黑防除零
		s = 0.0 // 饱和为零
	} else { // 正常
		s = delta / maxV // 饱和度
	}
	if delta <= 1e-9 { // 灰色没有色相
		return 0.0, s, v // 色相置零
	}
	if maxV == r { // 最大是红
		h = 60.0 * math.Mod((g-b)/delta, 6.0) // 红区公式
	} else if maxV == g { // 最大是绿
		h = 60.0 * ((b-r)/delta + 2.0) // 绿区公式
	} else { // 最大是蓝
		h = 60.0 * ((r-g)/delta + 4.0) // 蓝区公式
	}
	if h < 0.0 { // 处理负角度
		h += 360.0 // 拉回 0..360
	}
	return h, s, v // 返回
}

// xuHSVToRGB 把 HSV 转 RGB：h∈0..360，s/v∈0..1。
func xuHSVToRGB(h, s, v float64) (r, g, b float64) {
	h = math.Mod(h, 360.0) // 色相归一化
	if h < 0.0 {           // 负角度修正
		h += 360.0 // 拉回正区间
	}
	c := v * s                                           // 色度
	x := c * (1.0 - math.Abs(math.Mod(h/60.0, 2.0)-1.0)) // 中间分量
	m := v - c                                           // 提亮偏移
	var rr, gg, bb float64                               // 临时通道
	switch {                                             // 六个色相扇区
	case h < 60.0: // 红→黄
		rr, gg, bb = c, x, 0
	case h < 120.0: // 黄→绿
		rr, gg, bb = x, c, 0
	case h < 180.0: // 绿→青
		rr, gg, bb = 0, c, x
	case h < 240.0: // 青→蓝
		rr, gg, bb = 0, x, c
	case h < 300.0: // 蓝→洋红
		rr, gg, bb = x, 0, c
	default: // 洋红→红
		rr, gg, bb = c, 0, x
	}
	return rr + m, gg + m, bb + m // 加偏移并返回
}

// xuARGB 把四个通道合成 0xAARRGGBB 整数，Go 的位拼接和 C# 完全一致。
func xuARGB(a, r, g, b int) uint32 {
	return uint32(a&0xFF)<<24 | uint32(r&0xFF)<<16 | uint32(g&0xFF)<<8 | uint32(b&0xFF) // 位拼接
}

// xuA 从 0xAARRGGBB 里取透明通道。
func xuA(p uint32) int { return int(p>>24) & 0xFF }

// xuR 从 0xAARRGGBB 里取红通道。
func xuR(p uint32) int { return int(p>>16) & 0xFF }

// xuG 从 0xAARRGGBB 里取绿通道。
func xuG(p uint32) int { return int(p>>8) & 0xFF }

// xuB 从 0xAARRGGBB 里取蓝通道。
func xuB(p uint32) int { return int(p) & 0xFF }

// xuNoiseHash 是确定性哈希噪声：同一坐标永远得到同一值，用于胶片颗粒。
func xuNoiseHash(x, y, seed int) float64 {
	v := uint32(x)*374761393 + uint32(y)*668265263 + uint32(seed)*2246822519 // 混合坐标
	v = (v ^ (v >> 13)) * 1274126177                                         // 混淆一次
	v ^= v >> 16                                                             // 再混淆
	return float64(v&0xFFFF)/32767.5 - 1.0                                   // 映射到 -1..1
}

// xuLumaPix 取一个像素的 Rec.709 亮度（0..255），像素算子内部高频调用。
func xuLumaPix(p uint32) float64 {
	return 0.2126*float64((p>>16)&0xFF) + 0.7152*float64((p>>8)&0xFF) + 0.0722*float64(p&0xFF) // 同式
}

// xuAbsF 返回浮点绝对值，写短一点让像素循环更清爽。
func xuAbsF(v float64) float64 {
	if v < 0 { // 负数取反
		return -v // 返回正值
	}
	return v // 非负原样
}

// xuMaxF 返回两个浮点数的较大者。
func xuMaxF(a, b float64) float64 {
	if a > b { // a 更大
		return a // 返回 a
	}
	return b // 否则 b
}

// xuFloorI 把浮点向下取整成 int，采样时常用。
func xuFloorI(v float64) int {
	return int(math.Floor(v)) // 直接调用标准库
}
