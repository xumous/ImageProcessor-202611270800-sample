// =============================================================================
// xu_params.go —— 全部可调参数的统一数据模型（Go 版）
// 作者：徐某
// 设计要点：界面只改参数，引擎只读参数；撤销、预设、批量、保存全都只需这一份表。
// 徐某把字段按界面页签顺序排列，一边看 UI 一边核对，确保 100 多个字段一个不落。
// JSON 字段名与 shared/data 完全一致，跨语言预设可以互通。
// =============================================================================
package main // 主包

import (
	"encoding/json" // JSON 序列化
	"math"          // 曲线数学
	"sort"          // 曲线点排序
)

// CurvePoint 是曲线上的一个控制点：X 输入、Y 输出，都是 0..1。
type CurvePoint struct {
	X float64 `json:"x"` // 输入值（横坐标）
	Y float64 `json:"y"` // 输出值（纵坐标）
}

// CurveSet 是一组曲线：RGB 主曲线 + 红/绿/蓝三条通道曲线。
type CurveSet struct {
	Enabled bool         `json:"enabled"` // 是否启用曲线
	RGB     []CurvePoint `json:"rgb"`     // 主曲线
	Red     []CurvePoint `json:"red"`     // 红通道
	Green   []CurvePoint `json:"green"`   // 绿通道
	Blue    []CurvePoint `json:"blue"`    // 蓝通道
}

// xuLinearCurve 生成一条从 (0,0) 到 (1,1) 的线性曲线。
func xuLinearCurve() []CurvePoint {
	return []CurvePoint{{X: 0, Y: 0}, {X: 1, Y: 1}} // 两个端点
}

// xuNewCurveSet 创建默认曲线集合。
func xuNewCurveSet() CurveSet {
	return CurveSet{RGB: xuLinearCurve(), Red: xuLinearCurve(), Green: xuLinearCurve(), Blue: xuLinearCurve()} // 四条线性
}

// Reset 恢复四条曲线为线性（不动 Enabled）。
func (c *CurveSet) Reset() {
	c.RGB = xuLinearCurve()   // 主曲线
	c.Red = xuLinearCurve()   // 红
	c.Green = xuLinearCurve() // 绿
	c.Blue = xuLinearCurve()  // 蓝
}

// Clone 深拷贝曲线集合，撤销栈需要互不影响。
func (c CurveSet) Clone() CurveSet {
	return CurveSet{Enabled: c.Enabled, RGB: xuClonePoints(c.RGB), Red: xuClonePoints(c.Red), Green: xuClonePoints(c.Green), Blue: xuClonePoints(c.Blue)} // 逐条复制
}

// xuClonePoints 复制点列表。
func xuClonePoints(pts []CurvePoint) []CurvePoint {
	out := make([]CurvePoint, len(pts)) // 新切片
	copy(out, pts)                      // 复制
	return out                          // 返回
}

// HslBand 是单个色相区的 HSL 调整量（-100..100）。
type HslBand struct {
	Hue        float64 `json:"hue"`        // 色相偏移
	Saturation float64 `json:"saturation"` // 饱和度调整
	Luminance  float64 `json:"luminance"`  // 明度调整
}

// XuParams 是主参数表。任何界面控件都应该对应这里的某个字段，反之亦然。
type XuParams struct {
	// ---------------- 几何 ----------------
	QuarterTurns     int     `json:"quarterTurns"`     // 90 度旋转次数
	Straighten       float64 `json:"straighten"`       // 任意角度校正
	FlipH            bool    `json:"flipH"`            // 水平翻转
	FlipV            bool    `json:"flipV"`            // 垂直翻转
	CropEnabled      bool    `json:"cropEnabled"`      // 裁剪开关
	CropX            float64 `json:"cropX"`            // 裁剪左
	CropY            float64 `json:"cropY"`            // 裁剪上
	CropW            float64 `json:"cropW"`            // 裁剪宽
	CropH            float64 `json:"cropH"`            // 裁剪高
	ResizeEnabled    bool    `json:"resizeEnabled"`    // 输出缩放
	ResizeWidth      int     `json:"resizeWidth"`      // 目标宽
	ResizeHeight     int     `json:"resizeHeight"`     // 目标高
	ResizeKeepAspect bool    `json:"resizeKeepAspect"` // 保持宽高比
	ColorSpace       string  `json:"colorSpace"`       // 输出色彩空间

	// ---------------- 白平衡 ----------------
	Temperature float64 `json:"temperature"` // 色温 K
	Tint        float64 `json:"tint"`        // 色调
	WbEnabled   bool    `json:"wbEnabled"`   // 白平衡开关
	WbShiftR    float64 `json:"wbShiftR"`    // 红微调
	WbShiftG    float64 `json:"wbShiftG"`    // 绿微调
	WbShiftB    float64 `json:"wbShiftB"`    // 蓝微调

	// ---------------- 明暗 ----------------
	Exposure   float64  `json:"exposure"`   // 曝光 EV
	Contrast   float64  `json:"contrast"`   // 对比度
	Highlights float64  `json:"highlights"` // 高光
	Shadows    float64  `json:"shadows"`    // 阴影
	Whites     float64  `json:"whites"`     // 白色色阶
	Blacks     float64  `json:"blacks"`     // 黑色色阶
	Brightness float64  `json:"brightness"` // 亮度
	Gamma      float64  `json:"gamma"`      // 伽马
	BlackPoint float64  `json:"blackPoint"` // 输入黑场
	WhitePoint float64  `json:"whitePoint"` // 输入白场
	Curve      CurveSet `json:"curve"`      // 曲线

	// ---------------- 颜色 ----------------
	Saturation         float64   `json:"saturation"`         // 饱和度
	Vibrance           float64   `json:"vibrance"`           // 自然饱和度
	HueShift           float64   `json:"hueShift"`           // 全局色相偏移
	ColorBalanceShadow []float64 `json:"colorBalanceShadow"` // 阴影 RGB 平衡
	ColorBalanceMid    []float64 `json:"colorBalanceMid"`    // 中间调 RGB 平衡
	ColorBalanceHigh   []float64 `json:"colorBalanceHigh"`   // 高光 RGB 平衡
	SplitToneEnabled   bool      `json:"splitToneEnabled"`   // 分离色调开关
	SplitShadowHue     float64   `json:"splitShadowHue"`     // 阴影色相
	SplitShadowSat     float64   `json:"splitShadowSat"`     // 阴影饱和
	SplitHighlightHue  float64   `json:"splitHighlightHue"`  // 高光色相
	SplitHighlightSat  float64   `json:"splitHighlightSat"`  // 高光饱和
	SplitBalance       float64   `json:"splitBalance"`       // 平衡
	Hsl                []HslBand `json:"hsl"`                // 八色区

	// ---------------- 细节 ----------------
	Clarity          float64 `json:"clarity"`          // 清晰度
	Dehaze           float64 `json:"dehaze"`           // 去雾
	Texture          float64 `json:"texture"`          // 纹理
	SharpenAmount    float64 `json:"sharpenAmount"`    // 锐化强度
	SharpenRadius    float64 `json:"sharpenRadius"`    // 锐化半径
	SharpenThreshold float64 `json:"sharpenThreshold"` // 锐化阈值
	DenoiseLuma      float64 `json:"denoiseLuma"`      // 亮度降噪
	DenoiseChroma    float64 `json:"denoiseChroma"`    // 色彩降噪

	// ---------------- 胶片 ----------------
	FilmStock              string  `json:"filmStock"`              // 胶片 id
	FilmStrength           float64 `json:"filmStrength"`           // 胶片强度
	FilmExposure           float64 `json:"filmExposure"`           // 胶片曝光
	AutoExposure           bool    `json:"autoExposure"`           // 自动测光
	PrintStock             string  `json:"printStock"`             // 相纸 id
	PrintExposure          float64 `json:"printExposure"`          // 放大曝光
	PrintY                 float64 `json:"printY"`                 // 黄滤镜
	PrintM                 float64 `json:"printM"`                 // 洋红滤镜
	Preflash               float64 `json:"preflash"`               // 预闪
	GrainEnabled           bool    `json:"grainEnabled"`           // 颗粒开关
	GrainAmount            float64 `json:"grainAmount"`            // 颗粒强度
	GrainSize              float64 `json:"grainSize"`              // 颗粒大小
	GrainRoughness         float64 `json:"grainRoughness"`         // 颗粒粗糙度
	GrainColor             float64 `json:"grainColor"`             // 彩色颗粒比例
	HalationEnabled        bool    `json:"halationEnabled"`        // 光晕开关
	HalationAmount         float64 `json:"halationAmount"`         // 光晕强度
	HalationScale          float64 `json:"halationScale"`          // 光晕范围
	HalationProtect        float64 `json:"halationProtect"`        // 高光保护
	GlareEnabled           bool    `json:"glareEnabled"`           // 眩光开关
	GlareAmount            float64 `json:"glareAmount"`            // 眩光强度
	GlareThreshold         float64 `json:"glareThreshold"`         // 眩光阈值
	DiffusionEnabled       bool    `json:"diffusionEnabled"`       // 柔光镜开关
	DiffusionType          int     `json:"diffusionType"`          // 柔光类型
	DiffusionStrength      float64 `json:"diffusionStrength"`      // 柔光强度
	ContrastMaskEnabled    bool    `json:"contrastMaskEnabled"`    // 对比遮罩开关
	ContrastMaskHighlights float64 `json:"contrastMaskHighlights"` // 高光扩展
	ContrastMaskShadows    float64 `json:"contrastMaskShadows"`    // 阴影压缩
	SceneLatitudeEnabled   bool    `json:"sceneLatitudeEnabled"`   // 场景宽容度开关
	SceneHighRoom          float64 `json:"sceneHighRoom"`          // 高光容纳
	SceneShadowRoom        float64 `json:"sceneShadowRoom"`        // 阴影容纳
	SceneRolloff           float64 `json:"sceneRolloff"`           // 过渡柔和
	LensBlur               float64 `json:"lensBlur"`               // 镜头柔化
	EdrEnabled             bool    `json:"edrEnabled"`             // 扩展动态范围
	VignetteEnabled        bool    `json:"vignetteEnabled"`        // 暗角开关
	VignetteAmount         float64 `json:"vignetteAmount"`         // 暗角强度
	VignetteMidpoint       float64 `json:"vignetteMidpoint"`       // 暗角中心
	VignetteFeather        float64 `json:"vignetteFeather"`        // 暗角羽化

	// ---------------- 特效 ----------------
	EffectType        int     `json:"effectType"`        // 特效类型
	EffectAmount      float64 `json:"effectAmount"`      // 特效强度
	EffectRadius      float64 `json:"effectRadius"`      // 半径/长度
	EffectAngle       float64 `json:"effectAngle"`       // 动感模糊角度
	PosterizeLevels   int     `json:"posterizeLevels"`   // 色调分离级数
	ThresholdValue    int     `json:"thresholdValue"`    // 二值化阈值
	ThresholdAdaptive bool    `json:"thresholdAdaptive"` // 自适应阈值
	SobelOverlay      bool    `json:"sobelOverlay"`      // Sobel 叠加
	PixelSize         float64 `json:"pixelSize"`         // 像素块大小
	DuotoneShadow     int     `json:"duotoneShadow"`     // 双色调暗部色（ARGB）
	DuotoneHighlight  int     `json:"duotoneHighlight"`  // 双色调亮部色
	SoftGlowThreshold float64 `json:"softGlowThreshold"` // 柔光阈值

	// ---------------- 视觉工具 ----------------
	CvEnabled         bool    `json:"cvEnabled"`         // CV 总开关
	CvUseGray         bool    `json:"cvUseGray"`         // 是否灰度化
	GrayWeightR       int     `json:"grayWeightR"`       // 灰度权重 R
	GrayWeightG       int     `json:"grayWeightG"`       // 灰度权重 G
	GrayWeightB       int     `json:"grayWeightB"`       // 灰度权重 B
	MeanRadius        int     `json:"meanRadius"`        // 均值滤波半径
	CvGamma           float64 `json:"cvGamma"`           // CV 伽马
	CvToneFunction    int     `json:"cvToneFunction"`    // 函数变换
	CvToneParam       int     `json:"cvToneParam"`       // 函数参数
	FaceDetectEnabled bool    `json:"faceDetectEnabled"` // 人脸检测
	FaceEnhance       bool    `json:"faceEnhance"`       // 人脸增强

	// ---------------- 水印 ----------------
	WmEnabled    bool    `json:"wmEnabled"`    // 水印开关
	WmText       string  `json:"wmText"`       // 文字水印
	WmFontFamily string  `json:"wmFontFamily"` // 字体
	WmSize       float64 `json:"wmSize"`       // 字号%短边
	WmColor      int     `json:"wmColor"`      // 颜色 ARGB
	WmOpacity    float64 `json:"wmOpacity"`    // 不透明度
	WmPosition   int     `json:"wmPosition"`   // 位置
	WmRotation   float64 `json:"wmRotation"`   // 旋转
	WmMargin     float64 `json:"wmMargin"`     // 边距%
	WmTile       bool    `json:"wmTile"`       // 平铺
	WmImagePath  string  `json:"wmImagePath"`  // 图片水印路径
	WmImageScale float64 `json:"wmImageScale"` // 图片宽度%

	// ---------------- 导出 ----------------
	ExportQuality         int    `json:"exportQuality"`         // 质量
	ExportFormat          string `json:"exportFormat"`          // 格式
	ExportKeepMetadata    bool   `json:"exportKeepMetadata"`    // 保留元数据
	ExportFileNamePattern string `json:"exportFileNamePattern"` // 文件名模板
}

// xuDefaultParams 返回一份出厂默认参数，所有范围都按规格表。
func xuDefaultParams() *XuParams {
	return &XuParams{
		Straighten: 0, CropW: 1, CropH: 1, ResizeKeepAspect: true, ColorSpace: "sRGB", // 几何
		Temperature: 6500, WbEnabled: true, // 白平衡
		Gamma: 1, WhitePoint: 1, Curve: xuNewCurveSet(), // 明暗
		ColorBalanceShadow: []float64{0, 0, 0}, ColorBalanceMid: []float64{0, 0, 0}, ColorBalanceHigh: []float64{0, 0, 0}, // 三色平衡
		SplitShadowHue: 220, SplitHighlightHue: 45, // 分离色调
		Hsl:           xuNewHsl(),                                  // 八色区
		SharpenRadius: 1,                                           // 细节
		FilmStock:     "none", FilmStrength: 1, PrintStock: "none", // 胶片
		GrainAmount: 25, GrainSize: 1, GrainRoughness: 50, HalationAmount: 40, HalationScale: 1, HalationProtect: 4, // 颗粒/光晕
		GlareAmount: 20, GlareThreshold: 70, DiffusionStrength: 35, SceneRolloff: 2, // 眩光/柔光/宽容度
		VignetteMidpoint: 50, VignetteFeather: 60, // 暗角
		EffectAmount: 50, EffectRadius: 8, PosterizeLevels: 8, ThresholdValue: 128, PixelSize: 12, // 特效
		DuotoneShadow: int(0xFF182654 - 0x100000000), DuotoneHighlight: int(0xFFF4C678 - 0x100000000), SoftGlowThreshold: 60, // 双色调
		CvUseGray: true, GrayWeightR: 1, GrayWeightG: 1, GrayWeightB: 1, CvGamma: 1, CvToneParam: 50, // 视觉
		WmFontFamily: "Microsoft YaHei", WmSize: 4, WmColor: int(0xD2FFFFFF - 0x100000000), WmOpacity: 70, WmPosition: 8, WmMargin: 3, WmImageScale: 15, // 水印
		ExportQuality: 95, ExportFormat: "jpg", ExportKeepMetadata: true, ExportFileNamePattern: "%name%_%film%", // 导出
	}
}

// xuNewHsl 创建八个空白色区。
func xuNewHsl() []HslBand {
	bands := make([]HslBand, 8) // 八个
	for i := range bands {      // 逐个
		bands[i] = HslBand{} // 默认零
	}
	return bands // 返回
}

// Reset 恢复出厂默认（直接新建一份再拷贝，避免漏字段）。
func (p *XuParams) Reset() {
	def := xuDefaultParams() // 默认
	p.CopyFrom(def)          // 拷贝
}

// CopyFrom 从另一份参数深拷贝，逐字段写清楚，防止漏项。
func (p *XuParams) CopyFrom(o *XuParams) {
	// 几何
	p.QuarterTurns = o.QuarterTurns
	p.Straighten = o.Straighten
	p.FlipH = o.FlipH
	p.FlipV = o.FlipV
	p.CropEnabled = o.CropEnabled
	p.CropX, p.CropY, p.CropW, p.CropH = o.CropX, o.CropY, o.CropW, o.CropH
	p.ResizeEnabled = o.ResizeEnabled
	p.ResizeWidth, p.ResizeHeight = o.ResizeWidth, o.ResizeHeight
	p.ResizeKeepAspect = o.ResizeKeepAspect
	p.ColorSpace = o.ColorSpace
	// 白平衡
	p.Temperature, p.Tint, p.WbEnabled = o.Temperature, o.Tint, o.WbEnabled
	p.WbShiftR, p.WbShiftG, p.WbShiftB = o.WbShiftR, o.WbShiftG, o.WbShiftB
	// 明暗
	p.Exposure, p.Contrast = o.Exposure, o.Contrast
	p.Highlights, p.Shadows = o.Highlights, o.Shadows
	p.Whites, p.Blacks = o.Whites, o.Blacks
	p.Brightness, p.Gamma = o.Brightness, o.Gamma
	p.BlackPoint, p.WhitePoint = o.BlackPoint, o.WhitePoint
	p.Curve = o.Curve.Clone()
	// 颜色
	p.Saturation, p.Vibrance, p.HueShift = o.Saturation, o.Vibrance, o.HueShift
	p.ColorBalanceShadow = append([]float64{}, o.ColorBalanceShadow...)
	p.ColorBalanceMid = append([]float64{}, o.ColorBalanceMid...)
	p.ColorBalanceHigh = append([]float64{}, o.ColorBalanceHigh...)
	p.SplitToneEnabled = o.SplitToneEnabled
	p.SplitShadowHue, p.SplitShadowSat = o.SplitShadowHue, o.SplitShadowSat
	p.SplitHighlightHue, p.SplitHighlightSat = o.SplitHighlightHue, o.SplitHighlightSat
	p.SplitBalance = o.SplitBalance
	p.Hsl = append([]HslBand{}, o.Hsl...)
	// 细节
	p.Clarity, p.Dehaze, p.Texture = o.Clarity, o.Dehaze, o.Texture
	p.SharpenAmount, p.SharpenRadius, p.SharpenThreshold = o.SharpenAmount, o.SharpenRadius, o.SharpenThreshold
	p.DenoiseLuma, p.DenoiseChroma = o.DenoiseLuma, o.DenoiseChroma
	// 胶片
	p.FilmStock, p.FilmStrength, p.FilmExposure, p.AutoExposure = o.FilmStock, o.FilmStrength, o.FilmExposure, o.AutoExposure
	p.PrintStock, p.PrintExposure, p.PrintY, p.PrintM, p.Preflash = o.PrintStock, o.PrintExposure, o.PrintY, o.PrintM, o.Preflash
	p.GrainEnabled, p.GrainAmount, p.GrainSize = o.GrainEnabled, o.GrainAmount, o.GrainSize
	p.GrainRoughness, p.GrainColor = o.GrainRoughness, o.GrainColor
	p.HalationEnabled, p.HalationAmount, p.HalationScale, p.HalationProtect = o.HalationEnabled, o.HalationAmount, o.HalationScale, o.HalationProtect
	p.GlareEnabled, p.GlareAmount, p.GlareThreshold = o.GlareEnabled, o.GlareAmount, o.GlareThreshold
	p.DiffusionEnabled, p.DiffusionType, p.DiffusionStrength = o.DiffusionEnabled, o.DiffusionType, o.DiffusionStrength
	p.ContrastMaskEnabled, p.ContrastMaskHighlights, p.ContrastMaskShadows = o.ContrastMaskEnabled, o.ContrastMaskHighlights, o.ContrastMaskShadows
	p.SceneLatitudeEnabled, p.SceneHighRoom, p.SceneShadowRoom, p.SceneRolloff = o.SceneLatitudeEnabled, o.SceneHighRoom, o.SceneShadowRoom, o.SceneRolloff
	p.LensBlur, p.EdrEnabled = o.LensBlur, o.EdrEnabled
	p.VignetteEnabled, p.VignetteAmount = o.VignetteEnabled, o.VignetteAmount
	p.VignetteMidpoint, p.VignetteFeather = o.VignetteMidpoint, o.VignetteFeather
	// 特效
	p.EffectType, p.EffectAmount, p.EffectRadius, p.EffectAngle = o.EffectType, o.EffectAmount, o.EffectRadius, o.EffectAngle
	p.PosterizeLevels, p.ThresholdValue, p.ThresholdAdaptive = o.PosterizeLevels, o.ThresholdValue, o.ThresholdAdaptive
	p.SobelOverlay, p.PixelSize = o.SobelOverlay, o.PixelSize
	p.DuotoneShadow, p.DuotoneHighlight, p.SoftGlowThreshold = o.DuotoneShadow, o.DuotoneHighlight, o.SoftGlowThreshold
	// 视觉
	p.CvEnabled, p.CvUseGray = o.CvEnabled, o.CvUseGray
	p.GrayWeightR, p.GrayWeightG, p.GrayWeightB = o.GrayWeightR, o.GrayWeightG, o.GrayWeightB
	p.MeanRadius, p.CvGamma, p.CvToneFunction, p.CvToneParam = o.MeanRadius, o.CvGamma, o.CvToneFunction, o.CvToneParam
	p.FaceDetectEnabled, p.FaceEnhance = o.FaceDetectEnabled, o.FaceEnhance
	// 水印
	p.WmEnabled, p.WmText, p.WmFontFamily, p.WmSize = o.WmEnabled, o.WmText, o.WmFontFamily, o.WmSize
	p.WmColor, p.WmOpacity, p.WmPosition, p.WmRotation = o.WmColor, o.WmOpacity, o.WmPosition, o.WmRotation
	p.WmMargin, p.WmTile, p.WmImagePath, p.WmImageScale = o.WmMargin, o.WmTile, o.WmImagePath, o.WmImageScale
	// 导出
	p.ExportQuality, p.ExportFormat = o.ExportQuality, o.ExportFormat
	p.ExportKeepMetadata, p.ExportFileNamePattern = o.ExportKeepMetadata, o.ExportFileNamePattern
}

// Clone 深拷贝一份参数。
func (p *XuParams) Clone() *XuParams {
	q := xuDefaultParams() // 新实例
	q.CopyFrom(p)          // 拷贝
	return q               // 返回
}

// Equals 判断参数是否完全相等（序列化后比较，简单可靠）。
func (p *XuParams) Equals(o *XuParams) bool {
	if o == nil { // 空不等
		return false
	}
	a, _ := json.Marshal(p)       // 序列化自己
	b, _ := json.Marshal(o)       // 序列化对方
	return string(a) == string(b) // 比较
}

// ---------------- 曲线数学（徐某从原作逐个搬来） ----------------

// xuNormalizeCurve 规范化曲线：钳制、按 X 排序、去掉重复点、不足两点退回线性。
func xuNormalizeCurve(pts []CurvePoint) []CurvePoint {
	if len(pts) < 2 { // 点太少
		return xuLinearCurve() // 退回线性
	}
	out := make([]CurvePoint, len(pts)) // 复制
	copy(out, pts)                      // 复制
	for i := range out {                // 钳制每个点
		out[i].X = xuClamp(out[i].X, 0, 1) // 横坐标
		out[i].Y = xuClamp(out[i].Y, 0, 1) // 纵坐标
	}
	sort.SliceStable(out, func(a, b int) bool { return out[a].X < out[b].X }) // 按 X 升序
	filtered := make([]CurvePoint, 0, len(out))                               // 去重结果
	for _, p := range out {                                                   // 遍历
		if len(filtered) == 0 || math.Abs(p.X-filtered[len(filtered)-1].X) > 1e-4 { // 不重复
			filtered = append(filtered, p) // 保留
		}
	}
	if len(filtered) < 2 { // 过滤后不足
		return xuLinearCurve() // 线性兜底
	}
	return filtered // 返回
}

// xuSampleCurve 用 Fritsch-Carlson 单调三次 Hermite 求值，保证不过冲。
func xuSampleCurve(points []CurvePoint, x float64) float64 {
	pts := xuNormalizeCurve(points) // 规范化
	x = xuClamp(x, 0, 1)            // 钳制输入
	n := len(pts)                   // 点数
	if n == 0 {                     // 空
		return x // 恒等
	}
	if n == 1 { // 单点
		return pts[0].Y // 常值
	}
	if x <= pts[0].X { // 左外
		return pts[0].Y // 端点值
	}
	if x >= pts[n-1].X { // 右外
		return pts[n-1].Y // 端点值
	}
	i := 0                          // 区间索引
	for i < n-2 && x > pts[i+1].X { // 找区间
		i++ // 前进
	}
	x0, x1 := pts[i].X, pts[i+1].X // 区间端点
	y0, y1 := pts[i].Y, pts[i+1].Y // 区间端点
	h := math.Max(1e-6, x1-x0)     // 宽度防零除
	t := (x - x0) / h              // 归一化位置
	d0 := (y1 - y0) / h            // 左切线初值
	if i > 0 {                     // 有左邻点
		d0 = (y0 - pts[i-1].Y) / math.Max(1e-6, x0-pts[i-1].X) // 差分
	}
	d1 := (y1 - y0) / h // 右切线初值
	if i+2 < n {        // 有右邻点
		d1 = (pts[i+2].Y - y1) / math.Max(1e-6, pts[i+2].X-x1) // 差分
	}
	slope := (y1 - y0) / h // 平均斜率
	m0 := d0               // 左切线
	if d0*slope <= 0 {     // 防过冲
		m0 = 0 // 置零
	}
	m1 := d1           // 右切线
	if d1*slope <= 0 { // 防过冲
		m1 = 0 // 置零
	}
	t2 := t * t                                    // t²
	t3 := t2 * t                                   // t³
	h00 := 2*t3 - 3*t2 + 1                         // Hermite 基函数
	h10 := t3 - 2*t2 + t                           // Hermite 基函数
	h01 := -2*t3 + 3*t2                            // Hermite 基函数
	h11 := t3 - t2                                 // Hermite 基函数
	value := h00*y0 + h10*h*m0 + h01*y1 + h11*h*m1 // 求值
	return xuClamp(value, 0, 1)                    // 钳制输出
}

// xuBuildCurveLUT 把曲线展开成 256 项 LUT。
func xuBuildCurveLUT(points []CurvePoint) []int {
	lut := make([]int, 256)    // 结果
	for i := 0; i < 256; i++ { // 逐级
		v := xuSampleCurve(points, float64(i)/255.0) // 采样
		lut[i] = xuUnitToByte(v)                     // 量化
	}
	return lut // 返回
}
