// =============================================================================
// xu_film.go —— 胶片与相纸资料库 + 外观渲染（Go 版）
// 作者：徐某
// 说明：每款胶片都有一组“可测量参数”：对比、饱和、暖调、肩部/趾部、颗粒倾向、
//       光晕倾向、暗部/高光染色、3×3 色彩矩阵。渲染时按这些参数做逐像素变换。
//       资料值由 shared/data/films.json 抄录，与原作 xu_film.cpp 完全一致。
// =============================================================================
package main // 主包

import "math" // 数学

// XuFilmProfile 是一款胶片的资料。
type XuFilmProfile struct {
	ID            string     // 内部 id
	NameZh        string     // 中文名
	NameEn        string     // 英文名
	Group         string     // 分组 negative/positive/bw/none
	Contrast      float64    // 对比 0..1
	Saturation    float64    // 饱和倍率
	Warmth        float64    // 暖调
	Lift          float64    // 暗部抬升
	Shoulder      float64    // 高光肩部
	Toe           float64    // 暗部趾部
	GrainHint     float64    // 颗粒建议
	HalationHint  float64    // 光晕建议
	Monochrome    bool       // 是否黑白
	ShadowTint    [3]float64 // 暗部染色
	HighlightTint [3]float64 // 高光染色
	Matrix        [9]float64 // 色彩矩阵
}

// XuPrintProfile 是一款相纸的资料。
type XuPrintProfile struct {
	ID           string  // 内部 id
	NameZh       string  // 中文名
	NameEn       string  // 英文名
	Group        string  // 分组 still/cine/bw/none
	Contrast     float64 // 对比
	PaperWhite   float64 // 纸白亮度
	BlackDensity float64 // 最大黑密度
	Warmth       float64 // 暖调
	Saturation   float64 // 饱和倍率
	Gamma        float64 // 相纸伽马
	Monochrome   bool    // 是否黑白
}

// xuIdentityMatrix 返回单位矩阵，供多款胶片复用。
func xuIdentityMatrix() [9]float64 {
	return [9]float64{1, 0, 0, 0, 1, 0, 0, 0, 1} // 单位阵
}

// xuFilms 返回全部胶片（含 none），顺序与 JSON/UI 一致。
func xuFilms() []XuFilmProfile {
	id := xuIdentityMatrix() // 单位阵常量
	return []XuFilmProfile{
		{"none", "无（数字直出）", "None (Digital)", "none", 0.35, 1.00, 0.00, 0.000, 0.10, 0.00, 0.0, 0.0, false, [3]float64{0, 0, 0}, [3]float64{0, 0, 0}, id},
		{"kodak_portra_400", "柯达 Portra 400", "Kodak Portra 400", "negative", 0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, false, [3]float64{0.012, 0.006, 0.020}, [3]float64{0.020, 0.014, -0.004}, [9]float64{1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97}},
		{"kodak_ektar_100", "柯达 Ektar 100", "Kodak Ektar 100", "negative", 0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, false, [3]float64{-0.004, 0.0, 0.010}, [3]float64{0.006, 0.010, -0.004}, [9]float64{1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05}},
		{"kodak_gold_200", "柯达 Gold 200", "Kodak Gold 200", "negative", 0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, false, [3]float64{0.018, 0.010, -0.006}, [3]float64{0.030, 0.018, -0.012}, id},
		{"kodak_ultramax_400", "柯达 UltraMax 400", "Kodak UltraMax 400", "negative", 0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, false, [3]float64{0.012, 0.008, 0.0}, [3]float64{0.022, 0.014, -0.008}, id},
		{"fujifilm_superia_400", "富士 Superia 400", "Fujifilm Superia 400", "negative", 0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, false, [3]float64{-0.010, 0.012, 0.016}, [3]float64{0.004, 0.010, -0.010}, [9]float64{0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0}},
		{"fujifilm_velvia_50", "富士 Velvia 50", "Fujifilm Velvia 50", "positive", 0.72, 1.30, -0.06, 0.000, 0.22, 0.42, 8.0, 10.0, false, [3]float64{-0.006, 0.0, 0.012}, [3]float64{0.010, 0.006, -0.006}, [9]float64{1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10}},
		{"fujifilm_provia_100f", "富士 Provia 100F", "Fujifilm Provia 100F", "positive", 0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, false, [3]float64{0, 0, 0}, [3]float64{0, 0, 0}, id},
		{"kodak_portra_800", "柯达 Portra 800", "Kodak Portra 800", "negative", 0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, false, [3]float64{0.014, 0.008, 0.020}, [3]float64{0.024, 0.016, -0.008}, id},
		{"cinestill_800t", "Cinestill 800T", "Cinestill 800T", "negative", 0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, false, [3]float64{-0.012, 0.0, 0.030}, [3]float64{0.030, 0.010, -0.010}, [9]float64{1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08}},
		{"kodak_trix_400", "柯达 Tri-X 400", "Kodak Tri-X 400", "bw", 0.68, 0.00, 0.00, 0.020, 0.35, 0.40, 38.0, 0.0, true, [3]float64{0, 0, 0}, [3]float64{0, 0, 0}, id},
		{"ilford_hp5_400", "伊尔福 HP5 Plus 400", "Ilford HP5 Plus 400", "bw", 0.60, 0.00, 0.00, 0.030, 0.42, 0.34, 44.0, 0.0, true, [3]float64{0, 0, 0}, [3]float64{0, 0, 0}, id},
		{"fujifilm_acros_100", "富士 Acros 100 II", "Fujifilm Acros 100 II", "bw", 0.55, 0.00, 0.00, 0.010, 0.30, 0.36, 12.0, 0.0, true, [3]float64{0, 0, 0}, [3]float64{0, 0, 0}, id},
		{"kodak_kodachrome_64", "柯达 Kodachrome 64", "Kodak Kodachrome 64", "positive", 0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, false, [3]float64{0.010, 0.0, -0.008}, [3]float64{0.020, 0.012, -0.014}, id},
		{"agfa_vista_200", "爱克发 Vista 200", "Agfa Vista 200", "negative", 0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, false, [3]float64{0.016, 0.004, -0.004}, [3]float64{0.024, 0.010, -0.012}, id},
		{"lomography_color_800", "乐魔 Color 800", "Lomography Color 800", "negative", 0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, false, [3]float64{0.020, -0.004, 0.018}, [3]float64{0.020, 0.016, -0.006}, [9]float64{1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12}},
	}
}

// xuPrints 返回全部相纸（含 none）。
func xuPrints() []XuPrintProfile {
	return []XuPrintProfile{
		{"none", "无（直接扫描）", "None (Direct Scan)", "none", 0.40, 1.0, 0.0, 0.0, 1.0, 1.0, false},
		{"kodak_portra_endura", "柯达 Portra Endura", "Kodak Portra Endura", "still", 0.45, 0.975, 0.035, 0.10, 1.02, 1.0, false},
		{"kodak_supra_endura", "柯达 Supra Endura", "Kodak Supra Endura", "still", 0.50, 0.965, 0.045, 0.04, 1.06, 1.02, false},
		{"fujifilm_crystal_archive", "富士 Crystal Archive", "Fujifilm Crystal Archive", "still", 0.48, 0.985, 0.030, -0.06, 1.04, 1.0, false},
		{"kodak_ektacolor_edge", "柯达 Ektacolor Edge", "Kodak Ektacolor Edge", "cine", 0.55, 0.955, 0.055, 0.02, 1.08, 1.05, false},
		{"cinestill_c41", "Cinestill C-41", "Cinestill C-41", "cine", 0.52, 0.950, 0.060, -0.02, 1.05, 1.03, false},
		{"ilford_multigrade_rc", "伊尔福 Multigrade RC", "Ilford Multigrade RC", "bw", 0.62, 0.970, 0.040, 0.0, 0.0, 1.0, true},
		{"kodak_polycontrast", "柯达 Polycontrast", "Kodak Polycontrast", "bw", 0.58, 0.965, 0.045, 0.0, 0.0, 1.0, true},
	}
}

// xuFindFilm 按 id 找胶片，找不到返回 nil。
func xuFindFilm(id string) *XuFilmProfile {
	list := xuFilms() // 表
	for i := range list {
		if list[i].ID == id { // 命中
			p := list[i] // 复制
			return &p    // 返回指针
		}
	}
	return nil // 未找到
}

// xuFindPrint 按 id 找相纸。
func xuFindPrint(id string) *XuPrintProfile {
	list := xuPrints() // 表
	for i := range list {
		if list[i].ID == id { // 命中
			p := list[i] // 复制
			return &p    // 返回指针
		}
	}
	return nil // 未找到
}

// xuFilmAutoExposureEv 自动测光：数字测光按胶片宽容度打折。
func xuFilmAutoExposureEv(source *XBitmap, film *XuFilmProfile) float64 {
	ev := xuEstimateAutoExposureEv(source) // 数字测光
	if film == nil {                       // 没胶片
		return ev * 0.8
	}
	if film.Group == "positive" { // 反转片更保守
		return ev * 0.7
	}
	if film.Group == "bw" { // 黑白适中
		return ev * 0.9
	}
	return ev // 负片正常
}

// xuApplyFilm 胶片渲染主函数：线性光曝光 → 矩阵 → 1025 点特性曲线 → 黑白/饱和 → 染色/暖调 → EDR → sRGB。
func xuApplyFilm(source *XBitmap, p *XuParams) *XBitmap {
	film := xuFindFilm(p.FilmStock)                           // 胶片
	paper := xuFindPrint(p.PrintStock)                        // 相纸
	if (film == nil && paper == nil) || p.FilmStrength <= 0 { // 无胶片
		return source.Clone()
	}
	// 全部中性且无曝光时直接返回，省一次全图遍历。
	if film != nil && film.ID == "none" && paper != nil && paper.ID == "none" &&
		xuAbsF(p.FilmExposure) < 1e-6 && xuAbsF(p.PrintExposure) < 1e-6 {
		return source.Clone()
	}
	autoEv := 0.0 // 自动测光
	if p.AutoExposure {
		autoEv = xuFilmAutoExposureEv(source, film)
	}
	exposureGain := math.Pow(2.0, p.FilmExposure+p.PrintExposure+autoEv) // 总曝光
	strength := xuClamp(p.FilmStrength, 0, 1)                            // 混合强度
	preflashLift := xuClamp(p.Preflash/100.0, 0, 1) * 0.10               // 预闪底灰
	yShift := xuClamp(p.PrintY/100.0, -1, 1)                             // 黄滤镜
	mShift := xuClamp(p.PrintM/100.0, -1, 1)                             // 洋红滤镜
	filterGainB := xuClamp(1.0-yShift*0.18, 0.45, 1.8)                   // 蓝增益
	filterGainG := xuClamp(1.0-mShift*0.18, 0.45, 1.8)                   // 绿增益
	edr := p.EdrEnabled                                                  // 扩展动态范围
	// 预计算 sRGB 解码表。
	decode := make([]float64, 256) // 解码表
	for i := 0; i < 256; i++ {
		decode[i] = xuSrgbToLinear(float64(i) / 255.0)
	}
	// 组合胶片+相纸的特性曲线，1025 点。
	const lutN = 1024
	toneLut := make([]float64, lutN+1)
	contrast := 0.4      // 胶片对比
	toe := 0.15          // 趾部
	shoulder := 0.3      // 肩部
	lift := 0.0          // 抬升
	paperContrast := 0.4 // 相纸对比
	paperWhite := 1.0    // 纸白
	blackDensity := 0.0  // 黑密度
	paperGamma := 1.0    // 相纸伽马
	if film != nil {     // 取胶片参数
		contrast = film.Contrast
		toe = film.Toe
		shoulder = film.Shoulder
		lift = film.Lift
	}
	if paper != nil { // 取相纸参数
		paperContrast = paper.Contrast
		paperWhite = paper.PaperWhite
		blackDensity = paper.BlackDensity
		paperGamma = paper.Gamma
	}
	for i := 0; i <= lutN; i++ {
		x := float64(i) / lutN                                                 // 输入
		s := xuSmoothStep(0, 1, x)                                             // 基础 S 曲线
		y := xuLerp(x, s, contrast*0.75)                                       // 按对比混合
		y = y * (1.0 - toe*0.25*(1.0-y)*(1.0-y))                               // 压深阴影
		y = 1.0 - (1.0-y)*(1.0-shoulder*0.25*y*y)                              // 压高光
		y = y*(1.0-lift) + lift*(1.0-math.Exp(-x*6.0))                         // 抬暗部
		printV := blackDensity + y*(paperWhite-blackDensity)                   // 相纸映射
		printV = xuClamp(printV, 0, 1)                                         // 钳制
		printV = math.Pow(printV, 1.0/math.Max(0.2, paperGamma))               // 相纸伽马
		printV = xuLerp(printV, xuSmoothStep(0, 1, printV), paperContrast*0.5) // 相纸对比
		toneLut[i] = xuClamp(printV, 0, 1)                                     // 写入
	}
	// 预计算线性→sRGB 编码表。
	const encN = 4096
	encode := make([]int, encN+1) // 编码表
	for i := 0; i <= encN; i++ {
		encode[i] = xuUnitToByte(xuLinearToSrgb(float64(i) / encN))
	}
	m := xuIdentityMatrix() // 矩阵
	if film != nil {
		m = film.Matrix
	}
	saturation := 1.0 // 胶片饱和
	if film != nil {
		saturation = film.Saturation
	}
	warmth := 0.0 // 暖调
	if film != nil {
		warmth += film.Warmth
	}
	if paper != nil {
		warmth += paper.Warmth
	}
	paperSat := 1.0 // 相纸饱和
	if paper != nil {
		paperSat = paper.Saturation
	}
	totalSat := saturation * paperSat                                              // 总饱和
	mono := (film != nil && film.Monochrome) || (paper != nil && paper.Monochrome) // 黑白
	dst := source.Clone()                                                          // 结果
	w := source.W
	xuParallel(source.H, func(yy int) {
		row := yy * w
		for x := 0; x < w; x++ {
			pix := dst.Pix[row+x]              // 原像素
			origR := float64(xuR(pix)) / 255.0 // 原红
			origG := float64(xuG(pix)) / 255.0 // 原绿
			origB := float64(xuB(pix)) / 255.0 // 原蓝
			// 线性化 + 曝光 + 预闪。
			r := decode[xuR(pix)]*exposureGain + preflashLift
			g := decode[xuG(pix)]*exposureGain + preflashLift
			b := decode[xuB(pix)]*exposureGain + preflashLift
			b *= filterGainB // 黄滤镜
			g *= filterGainG // 洋红滤镜
			// 色彩矩阵。
			mr := m[0]*r + m[1]*g + m[2]*b
			mg := m[3]*r + m[4]*g + m[5]*b
			mb := m[6]*r + m[7]*g + m[8]*b
			r, g, b = mr, mg, mb
			// 逐通道套特性曲线（线性插值查表）。
			tone := func(v float64) float64 {
				idx := xuClamp(v, 0, 1) * lutN // 表位置
				i0 := int(idx)                 // 下界
				i1 := i0 + 1                   // 上界
				if i1 > lutN {
					i1 = lutN
				}
				if i0 > lutN {
					i0 = lutN
				}
				return xuLerp(toneLut[i0], toneLut[i1], idx-float64(i0)) // 插值
			}
			r, g, b = tone(r), tone(g), tone(b)
			if mono { // 黑白
				lumaM := 0.28*r + 0.62*g + 0.10*b // 黑白权重
				r, g, b = lumaM, lumaM, lumaM
			} else { // 彩色饱和
				luma := xuLuma709f(r, g, b)
				r = xuLerp(luma, r, totalSat)
				g = xuLerp(luma, g, totalSat)
				b = xuLerp(luma, b, totalSat)
			}
			// 暗部/高光染色 + 暖调。
			luma2 := xuLuma709f(r, g, b)
			shadowWeight := (1 - luma2) * (1 - luma2)
			highWeight := luma2 * luma2
			tR, tG, tB := 0.0, 0.0, 0.0
			if film != nil {
				tR += film.ShadowTint[0]*shadowWeight + film.HighlightTint[0]*highWeight
				tG += film.ShadowTint[1]*shadowWeight + film.HighlightTint[1]*highWeight
				tB += film.ShadowTint[2]*shadowWeight + film.HighlightTint[2]*highWeight
			}
			tR += warmth * 0.02 * (0.4 + highWeight) // 暖红
			tB -= warmth * 0.02 * (0.4 + highWeight) // 暖减蓝
			r = xuClamp(r+tR, 0, 1)
			g = xuClamp(g+tG, 0, 1)
			b = xuClamp(b+tB, 0, 1)
			if edr { // 扩展动态范围
				const k = 0.12
				r = r * (1 + k) / (1 + k*r)
				g = g * (1 + k) / (1 + k*g)
				b = b * (1 + k) / (1 + k*b)
			}
			// 编码回 sRGB。
			er := encode[xuClampInt(int(r*encN+0.5), 0, encN)]
			eg := encode[xuClampInt(int(g*encN+0.5), 0, encN)]
			eb := encode[xuClampInt(int(b*encN+0.5), 0, encN)]
			// 按强度与原图混合，保留原 alpha。
			fr := xuClampInt(int(origR*255*(1-strength)+float64(er)*strength+0.5), 0, 255)
			fg := xuClampInt(int(origG*255*(1-strength)+float64(eg)*strength+0.5), 0, 255)
			fb := xuClampInt(int(origB*255*(1-strength)+float64(eb)*strength+0.5), 0, 255)
			dst.Pix[row+x] = xuARGB(xuA(pix), fr, fg, fb)
		}
	})
	return dst // 返回
}
