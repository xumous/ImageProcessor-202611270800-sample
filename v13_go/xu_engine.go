// =============================================================================
// xu_engine.go —— 渲染引擎：参数表 → 最终图像（Go 版）
// 作者：徐某
// 说明：预览与导出共用同一条流水线，保证“所见即所得”。顺序绝对不能乱：
//       几何 → 白平衡 → 曝光 → 胶片/空间 → 明暗/曲线 → 颜色 → 细节 → 特效
//       → 视觉工具 → 颗粒 → 水印 → 色彩空间 → 缩放。
//       水印文字用 Win32 GDI 离屏渲染成透明贴图，再自行旋转/缩放/混合；
//       16 位 TIFF 与 33³ .cube LUT 都是手写，不依赖任何第三方库。
// =============================================================================
package main // 主包

import (
	"encoding/binary" // TIFF 手写
	"fmt"             // 格式化
	"math"            // 数学
	"os"              // 文件
	"path/filepath"   // 文件名
	"strings"         // 模板替换
	"syscall"         // UTF-16 转换
	"time"            // 日期时间
	"unsafe"          // GDI 位图内存

	"github.com/lxn/win" // Win32（纯 Go）
)

// XuRect 是简单矩形，人脸区域用。
type XuRect struct {
	X, Y, W, H int // 左上角与尺寸
}

// Empty 判断是否为空矩形。
func (r XuRect) Empty() bool { return r.W <= 0 || r.H <= 0 }

// String 输出可读矩形。
func (r XuRect) String() string {
	return fmt.Sprintf("%d,%d %d×%d", r.X, r.Y, r.W, r.H)
}

// xuApplyGeometry 几何变换：90° 旋转、翻转、任意角校正（自动裁透明角）、裁剪。
func xuApplyGeometry(source *XBitmap, p *XuParams) *XBitmap {
	image := source            // 当前图像
	if p.QuarterTurns%4 != 0 { // 90 度
		image = image.RotateQuarter(p.QuarterTurns)
	}
	if p.FlipH || p.FlipV { // 翻转
		image = image.Flip(p.FlipH, p.FlipV)
	}
	if xuAbsF(p.Straighten) > 1e-6 { // 自由旋转并裁边
		image = image.RotateFree(p.Straighten)
	}
	if p.CropEnabled { // 裁剪
		x := xuClamp(p.CropX, 0, 0.999)
		y := xuClamp(p.CropY, 0, 0.999)
		w := xuClamp(p.CropW, 0.001, 1-x)
		h := xuClamp(p.CropH, 0.001, 1-y)
		sx := xuClampInt(int(math.Round(x*float64(image.W))), 0, image.W-1)
		sy := xuClampInt(int(math.Round(y*float64(image.H))), 0, image.H-1)
		sw := xuClampInt(int(math.Round(w*float64(image.W))), 1, image.W-sx)
		sh := xuClampInt(int(math.Round(h*float64(image.H))), 1, image.H-sy)
		image = image.Crop(sx, sy, sw, sh) // 裁剪
	}
	return image // 返回
}

// xuApplyAdjustments 明暗/胶片/颜色/细节（第二层）。
func xuApplyAdjustments(source *XBitmap, p *XuParams) *XBitmap {
	image := source  // 当前图
	if p.WbEnabled { // 白平衡
		image = xuApplyWhiteBalance(image, p.Temperature, p.Tint, p.WbShiftR, p.WbShiftG, p.WbShiftB)
	}
	if xuAbsF(p.Exposure) > 1e-6 { // 曝光
		image = xuApplyExposure(image, p.Exposure)
	}
	image = xuApplyFilm(image, p) // 胶片
	if p.SceneLatitudeEnabled {   // 宽容度
		image = xuSceneLatitude(image, p.SceneHighRoom, p.SceneShadowRoom, p.SceneRolloff)
	}
	if p.LensBlur > 0 { // 镜头柔化
		image = xuGaussianBlur(image, math.Max(0.4, p.LensBlur*0.15))
	}
	if p.ContrastMaskEnabled { // 对比遮罩
		image = xuContrastMask(image, p.ContrastMaskHighlights, p.ContrastMaskShadows)
	}
	if p.HalationEnabled { // 光晕
		image = xuHalation(image, p.HalationAmount, p.HalationScale, p.HalationProtect)
	}
	if p.GlareEnabled { // 眩光
		image = xuGlare(image, p.GlareAmount, p.GlareThreshold)
	}
	if p.DiffusionEnabled { // 柔光镜
		image = xuDiffusion(image, p.DiffusionType, p.DiffusionStrength)
	}
	image = xuApplyBrightnessContrast(image, p.Brightness, p.Contrast) // 亮度对比
	image = xuApplyHighlightsShadows(image, p.Highlights, p.Shadows)   // 高光阴影
	// 黑场/白场/伽马/曲线：合成三条 LUT，一次遍历完成。
	if xuAbsF(p.BlackPoint) > 1e-6 || xuAbsF(p.WhitePoint-1) > 1e-6 ||
		xuAbsF(p.Gamma-1) > 1e-6 || xuAbsF(p.Whites) > 1e-6 || xuAbsF(p.Blacks) > 1e-6 || p.Curve.Enabled {
		baseLut := make([]int, 256) // 基础映射
		for i := 0; i < 256; i++ {
			v := float64(i) / 255.0                                            // 归一
			v = (v - p.BlackPoint) / math.Max(1e-4, p.WhitePoint-p.BlackPoint) // 黑白场
			v = xuClamp(v, 0, 1)                                               // 钳制
			v += (p.Whites / 100.0) * 0.35 * v * v * v                         // 白色色阶
			v += (p.Blacks / 100.0) * 0.35 * (1 - v) * (1 - v) * (1 - v)       // 黑色色阶
			v = xuClamp(v, 0, 1)                                               // 再钳制
			if xuAbsF(p.Gamma-1) > 1e-6 {                                      // 伽马
				v = math.Pow(v, 1.0/math.Max(0.05, p.Gamma))
			}
			baseLut[i] = xuUnitToByte(v) // 写表
		}
		var redLut, greenLut, blueLut []int // 三条通道表
		if p.Curve.Enabled {                // 曲线启用
			master := xuBuildCurveLUT(p.Curve.RGB)  // 主曲线
			red := xuBuildCurveLUT(p.Curve.Red)     // 红曲线
			green := xuBuildCurveLUT(p.Curve.Green) // 绿曲线
			blue := xuBuildCurveLUT(p.Curve.Blue)   // 蓝曲线
			redLut = make([]int, 256)
			greenLut = make([]int, 256)
			blueLut = make([]int, 256)
			for i := 0; i < 256; i++ { // 组合，必须用临时值避免原地覆盖
				mid := master[baseLut[i]]
				redLut[i] = red[mid]
				greenLut[i] = green[mid]
				blueLut[i] = blue[mid]
			}
		} else { // 不启用曲线
			redLut = append([]int{}, baseLut...)
			greenLut = append([]int{}, baseLut...)
			blueLut = append([]int{}, baseLut...)
		}
		image = xuApplyChannelLUTs(image, redLut, greenLut, blueLut) // 应用
	}
	image = xuApplyColorAdjust(image, p.Saturation, p.Vibrance, p.HueShift) // 饱和/色相
	// 八色区 HSL：只有真正调整过才跑，省时间。
	anyHsl := false
	for i := 0; i < len(p.Hsl) && i < 8; i++ {
		if xuAbsF(p.Hsl[i].Hue) > 1e-6 || xuAbsF(p.Hsl[i].Saturation) > 1e-6 || xuAbsF(p.Hsl[i].Luminance) > 1e-6 {
			anyHsl = true
		}
	}
	if anyHsl { // 执行 HSL
		hue := make([]float64, 8)
		sat := make([]float64, 8)
		lum := make([]float64, 8)
		for i := 0; i < 8 && i < len(p.Hsl); i++ {
			hue[i] = p.Hsl[i].Hue
			sat[i] = p.Hsl[i].Saturation
			lum[i] = p.Hsl[i].Luminance
		}
		image = xuApplyHslBands(image, hue, sat, lum)
	}
	balanceSum := 0.0 // 颜色平衡是否非零
	for _, arr := range [][]float64{p.ColorBalanceShadow, p.ColorBalanceMid, p.ColorBalanceHigh} {
		for _, v := range arr {
			balanceSum += xuAbsF(v)
		}
	}
	if balanceSum > 1e-6 { // 三色平衡
		image = xuApplyColorBalance(image, p.ColorBalanceShadow, p.ColorBalanceMid, p.ColorBalanceHigh)
	}
	if p.SplitToneEnabled { // 分离色调
		image = xuApplySplitTone(image, p.SplitShadowHue, p.SplitShadowSat, p.SplitHighlightHue, p.SplitHighlightSat, p.SplitBalance)
	}
	// 细节层。
	if xuAbsF(p.Dehaze) > 1e-6 { // 去雾
		image = xuDehaze(image, p.Dehaze)
	}
	if xuAbsF(p.Clarity) > 1e-6 { // 清晰度
		radius := image.W
		if image.H < radius {
			radius = image.H
		}
		radius /= 60
		if radius < 3 {
			radius = 3
		}
		image = xuClarity(image, p.Clarity, radius)
	}
	if xuAbsF(p.Texture) > 1e-6 { // 纹理
		image = xuUnsharpMask(image, 1.2, p.Texture/100.0, 0)
	}
	if p.SharpenAmount > 0 { // 锐化
		image = xuUnsharpMask(image, p.SharpenRadius, p.SharpenAmount/100.0*1.5, p.SharpenThreshold)
	}
	if p.DenoiseLuma > 0 || p.DenoiseChroma > 0 { // 降噪
		image = xuDenoise(image, p.DenoiseLuma, p.DenoiseChroma)
	}
	if p.VignetteEnabled { // 暗角
		image = xuVignette(image, p.VignetteAmount, p.VignetteMidpoint, p.VignetteFeather)
	}
	return image // 返回
}

// xuApplyEffects 内置特效分发。
func xuApplyEffects(source *XBitmap, p *XuParams) *XBitmap {
	if p.EffectType == 0 { // 无特效
		return source
	}
	amount := xuClamp(p.EffectAmount, 0, 100) / 100.0 // 强度
	switch p.EffectType {                             // 分发
	case 1: // 高斯模糊
		return xuGaussianBlur(source, math.Max(0.5, p.EffectRadius*amount*3.0))
	case 2: // 动感模糊
		length := int(math.Max(2.0, p.EffectRadius*amount*4.0))
		return xuMotionBlur(source, p.EffectAngle, length)
	case 3: // 径向模糊
		return xuRadialBlur(source, int(p.EffectAmount))
	case 4: // 像素化
		return xuPixelate(source, int(math.Max(2.0, p.PixelSize)))
	case 5: // 色调分离
		return xuPosterize(source, p.PosterizeLevels)
	case 6: // 伪彩色
		return xuPseudoColor(source)
	case 7: // Sobel
		if p.SobelOverlay {
			return xuSobelOverlay(source, p.ThresholdValue, 0.85)
		}
		return xuSobel(source)
	case 8: // 二值化
		if p.ThresholdAdaptive {
			out, _ := xuThresholdAdaptive(source)
			return out
		}
		return xuThresholdFixed(source, p.ThresholdValue)
	case 9: // 浮雕
		return xuEmboss(source)
	case 10: // 柔光
		return xuSoftGlow(source, p.SoftGlowThreshold, p.EffectAmount, math.Max(2.0, p.EffectRadius))
	case 11: // 双色调
		return xuDuotone(source, p.DuotoneShadow, p.DuotoneHighlight)
	case 12: // 素描
		return xuSketch(source)
	case 13: // 反色
		return xuInvert(source)
	default: // 其它
		return source
	}
}

// xuApplyCvTools 视觉工具：灰度、均值、伽马、函数变换、人脸增强。
func xuApplyCvTools(source *XBitmap, p *XuParams) (*XBitmap, XuRect) {
	faceRect := XuRect{} // 人脸区域
	image := source      // 当前图
	if !p.CvEnabled {    // 未启用
		return image, faceRect
	}
	if p.CvUseGray { // 灰度
		image = xuToGrayscale(image, p.GrayWeightR, p.GrayWeightG, p.GrayWeightB)
	}
	if p.MeanRadius > 0 { // 均值
		image = xuMeanFilter(image, p.MeanRadius)
	}
	if xuAbsF(p.CvGamma-1) > 1e-6 { // 伽马
		image = xuApplyGamma(image, p.CvGamma)
	}
	switch p.CvToneFunction { // 函数变换
	case 0: // 对数
		image = xuToneLog(image, math.Max(0.01, float64(p.CvToneParam)/100.0))
	case 1: // 反色
		image = xuInvert(image)
	case 2: // 分段线性
		image = xuContrastStretch(image, p.CvToneParam)
	case 3: // 色调分离
		lv := p.CvToneParam / 10
		if lv < 2 {
			lv = 2
		}
		image = xuPosterize(image, lv)
	case 4: // 伪彩色
		image = xuPseudoColor(image)
	}
	if p.FaceDetectEnabled || p.FaceEnhance { // 人脸
		face := xuDetectLargestFace(image) // 检测
		faceRect = face
		if p.FaceEnhance && face.W > 4 && face.H > 4 { // 增强
			region := image.Crop(face.X, face.Y, face.W, face.H) // 抠脸
			region = xuDenoise(region, 28, 18)                   // 轻柔降噪
			radius := float64(face.W) / 30.0                     // 柔光半径
			if radius < 2 {
				radius = 2
			}
			region = xuSoftGlow(region, 45, 18, radius)        // 柔光
			xuDoubleBlend(image, region, face.X, face.Y, 0.85) // 85% 混合
		}
	}
	return image, faceRect // 返回
}

// xuDoubleBlend 把处理过的区块按比例混回原图。
func xuDoubleBlend(dst, patch *XBitmap, ox, oy int, opacity float64) {
	xuParallel(patch.H, func(y int) {
		ty := oy + y // 目标行
		if ty < 0 || ty >= dst.H {
			return
		}
		for x := 0; x < patch.W; x++ {
			tx := ox + x // 目标列
			if tx < 0 || tx >= dst.W {
				continue
			}
			pp := patch.Pix[y*patch.W+x] // 区块像素
			dp := dst.Pix[ty*dst.W+tx]   // 原像素
			r := int(float64(xuR(pp))*opacity + float64(xuR(dp))*(1-opacity))
			g := int(float64(xuG(pp))*opacity + float64(xuG(dp))*(1-opacity))
			b := int(float64(xuB(pp))*opacity + float64(xuB(dp))*(1-opacity))
			dst.Pix[ty*dst.W+tx] = xuARGB(xuA(dp), r, g, b)
		}
	})
}

// xuDetectLargestFace 纯手写人脸定位：缩小图 → 肤色掩膜 → 连通域 → 按面积与长宽比打分。
func xuDetectLargestFace(image *XBitmap) XuRect {
	sw := image.W // 缩略宽
	if sw > 160 {
		sw = 160
	}
	sh := image.H // 缩略高
	if sh > 160 {
		sh = 160
	}
	if sw < 1 {
		sw = 1
	}
	if sh < 1 {
		sh = 1
	}
	small := image.Resample(sw, sh) // 缩小
	mask := make([]bool, sw*sh)     // 肤色掩膜
	for y := 0; y < sh; y++ {
		for x := 0; x < sw; x++ {
			p := small.Pix[y*sw+x]
			r := float64(xuR(p))
			g := float64(xuG(p))
			b := float64(xuB(p))
			// 经典 YCbCr 肤色范围，光照鲁棒性尚可。
			cb := 128 - 0.168736*r - 0.331264*g + 0.5*b
			cr := 128 + 0.5*r - 0.418688*g - 0.081312*b
			mask[y*sw+x] = cb >= 77 && cb <= 127 && cr >= 133 && cr <= 173 && r > 60 && g > 30
		}
	}
	visited := make([]bool, sw*sh) // 访问标记
	bestArea := 0                  // 最佳面积
	bx, by, bw, bh := 0, 0, 0, 0   // 最佳框
	queue := make([]int, 0, 1024)  // BFS 队列
	for i := 0; i < len(mask); i++ {
		if !mask[i] || visited[i] {
			continue
		}
		queue = queue[:0]
		queue = append(queue, i)
		visited[i] = true
		minX, minY, maxX, maxY := sw, sh, 0, 0 // 边界
		area := 0                              // 面积
		for len(queue) > 0 {                   // 广度优先
			cur := queue[0]
			queue = queue[1:]
			cx := cur % sw
			cy := cur / sw
			area++
			if cx < minX {
				minX = cx
			}
			if cx > maxX {
				maxX = cx
			}
			if cy < minY {
				minY = cy
			}
			if cy > maxY {
				maxY = cy
			}
			for dy := -1; dy <= 1; dy++ { // 8 邻域
				for dx := -1; dx <= 1; dx++ {
					nx, ny := cx+dx, cy+dy // 邻域坐标
					if nx < 0 || ny < 0 || nx >= sw || ny >= sh {
						continue
					}
					ni := ny*sw + nx
					if mask[ni] && !visited[ni] {
						visited[ni] = true
						queue = append(queue, ni)
					}
				}
			}
		}
		ww := maxX - minX + 1                            // 宽
		hh := maxY - minY + 1                            // 高
		aspect := float64(ww) / math.Max(1, float64(hh)) // 长宽比
		// 人脸大致是 0.6~1.0 的长宽比，面积越大越可信。
		if area > bestArea && area > 40 && aspect > 0.45 && aspect < 1.3 && float64(hh) >= float64(ww)*0.7 {
			bestArea = area
			bx, by, bw, bh = minX, minY, ww, hh
		}
	}
	if bestArea == 0 { // 没找到
		return XuRect{}
	}
	// 放大回原图坐标，并适度扩边。
	scaleX := image.W / sw
	scaleY := image.H / sh
	if scaleX < 1 {
		scaleX = 1
	}
	if scaleY < 1 {
		scaleY = 1
	}
	fx := bx * scaleX
	fy := by * scaleY
	fw := bw * scaleX
	fh := bh * scaleY
	fx = xuClampInt(fx-fw/10, 0, image.W-1)
	fy = xuClampInt(fy-fh/10, 0, image.H-1)
	fw = xuClampInt(fw+fw/5, 1, image.W-fx)
	fh = xuClampInt(fh+fh/5, 1, image.H-fy)
	return XuRect{X: fx, Y: fy, W: fw, H: fh} // 返回
}

// xuRenderTextPatch 用 Win32 GDI 把文字画到透明 DIB，再读成白色贴图（alpha=覆盖率）。
func xuRenderTextPatch(text, family string, pixel int) *XBitmap {
	if strings.TrimSpace(text) == "" || pixel < 1 { // 空文字
		return nil
	}
	screen := win.GetDC(0) // 屏幕 DC
	if screen == 0 {
		return nil
	}
	defer win.ReleaseDC(0, screen)
	mem := win.CreateCompatibleDC(screen) // 内存 DC
	if mem == 0 {
		return nil
	}
	defer win.DeleteDC(mem)
	lf := win.LOGFONT{}                // 字体描述
	lf.LfHeight = int32(-pixel)        // 负值表示字高
	lf.LfWeight = win.FW_BOLD          // 粗体
	lf.LfCharSet = win.DEFAULT_CHARSET // 默认字符集
	lf.LfOutPrecision = 3              // OUT_TT_PRECIS
	lf.LfClipPrecision = 2             // CLIP_DEFAULT_PRECIS
	lf.LfQuality = 4                   // ANTIALIASED_QUALITY
	lf.LfPitchAndFamily = 2            // VARIABLE_PITCH
	face := utf16FromString(family)    // 字体名
	copy(lf.LfFaceName[:], face)       // 复制（自动截断）
	hf := win.CreateFontIndirect(&lf)  // 创建字体
	if hf == 0 {
		return nil
	}
	defer win.DeleteObject(win.HGDIOBJ(hf))
	oldFont := win.SelectObject(mem, win.HGDIOBJ(hf))              // 选入字体
	defer win.SelectObject(mem, oldFont)                           // 恢复
	win.SetBkMode(mem, win.TRANSPARENT)                            // 透明背景
	win.SetTextColor(mem, 0x00FFFFFF)                              // 白色
	u16 := utf16FromString(text)                                   // 文本
	var sz win.SIZE                                                // 测量结果
	win.GetTextExtentPoint32(mem, &u16[0], int32(len(u16)-1), &sz) // 测量
	tw := int(sz.CX) + 4                                           // 宽度留边
	th := int(sz.CY) + 4                                           // 高度留边
	if tw < 2 || th < 2 {
		return nil
	}
	bi := win.BITMAPINFO{} // 位图信息
	bi.BmiHeader.BiSize = uint32(unsafe.Sizeof(bi.BmiHeader))
	bi.BmiHeader.BiWidth = int32(tw)
	bi.BmiHeader.BiHeight = int32(-th) // 负高表示自上而下
	bi.BmiHeader.BiPlanes = 1
	bi.BmiHeader.BiBitCount = 32
	bi.BmiHeader.BiCompression = win.BI_RGB
	var bits unsafe.Pointer // 像素指针
	hbmp := win.CreateDIBSection(mem, &bi.BmiHeader, win.DIB_RGB_COLORS, &bits, 0, 0)
	if hbmp == 0 || bits == nil {
		return nil
	}
	defer win.DeleteObject(win.HGDIOBJ(hbmp))
	oldBmp := win.SelectObject(mem, win.HGDIOBJ(hbmp)) // 选入位图
	defer win.SelectObject(mem, oldBmp)                // 恢复
	win.TextOut(mem, 2, 2, &u16[0], int32(len(u16)-1)) // 绘制文字
	data := unsafe.Slice((*byte)(bits), tw*th*4)       // 像素视图
	out := xuNewBitmap(tw, th)                         // 结果
	for y := 0; y < th; y++ {
		for x := 0; x < tw; x++ {
			i := (y*tw + x) * 4 // BGRA
			a := int(data[i])   // 白字在黑色上，取蓝通道即覆盖率
			if a < 0 {
				a = 0
			}
			if a > 255 {
				a = 255
			}
			out.Pix[y*tw+x] = xuARGB(a, 255, 255, 255) // 白色贴图
		}
	}
	return out // 返回
}

// utf16FromString 把 Go 字符串转成以 0 结尾的 UTF-16 切片。
func utf16FromString(s string) []uint16 {
	out, err := syscall.UTF16FromString(s) // 标准库转换，自带结尾 0
	if err != nil {                        // 含 NUL 时退回空串
		out, _ = syscall.UTF16FromString("") // 空串兜底
	}
	return out // 返回
}

// xuApplyWatermark 水印：文字或图片，九宫格/平铺，旋转、边距、透明度。
func xuApplyWatermark(source *XBitmap, p *XuParams) *XBitmap {
	if !p.WmEnabled { // 未启用
		return source
	}
	hasText := strings.TrimSpace(p.WmText) != "" // 有文字
	var wmImage *XBitmap                         // 图片水印
	if p.WmImagePath != "" {                     // 有路径
		if _, err := os.Stat(p.WmImagePath); err == nil { // 文件存在
			if b, err := xuLoadBitmap(p.WmImagePath); err == nil { // 读取
				wmImage = b
			}
		}
	}
	if !hasText && wmImage == nil { // 没内容
		return source
	}
	w, h := source.W, source.H // 尺寸
	shortEdge := w             // 短边
	if h < shortEdge {
		shortEdge = h
	}
	margin := int(p.WmMargin / 100.0 * float64(shortEdge)) // 边距
	opacity := xuClamp(p.WmOpacity/100.0, 0, 1)            // 不透明度
	if hasText {                                           // 文字水印
		pixel := int(math.Max(6, float64(shortEdge)*p.WmSize/100.0)) // 字号
		patch := xuRenderTextPatch(p.WmText, p.WmFontFamily, pixel)  // 贴图
		if patch != nil {
			if xuAbsF(p.WmRotation) > 0.01 { // 旋转
				patch = patch.RotateFree(p.WmRotation)
			}
			color := p.WmColor                                          // 颜色
			cr, cg, cb := (color>>16)&0xFF, (color>>8)&0xFF, color&0xFF // 取色
			alphaBase := float64((color>>24)&0xFF) / 255.0              // 颜色自身 alpha
			pw, ph := patch.W, patch.H                                  // 贴图尺寸
			if p.WmTile {                                               // 平铺
				stepX := pw + shortEdge/18 // 水平间距
				if stepX < 1 {
					stepX = 1
				}
				stepY := ph * 3 // 垂直间距
				if stepY < 1 {
					stepY = 1
				}
				span := int(math.Sqrt(float64(w*w+h*h))) + stepX // 对角线跨度
				for ty := -span; ty <= span; ty += stepY {       // 逐行
					for tx := -span; tx <= span; tx += stepX { // 逐列
						xuBlendTintedPatch(source, patch, tx, ty, cr, cg, cb, opacity*alphaBase)
					}
				}
			} else { // 单点
				x, y := margin, margin // 初始左上
				pos := p.WmPosition    // 位置
				if pos == 1 || pos == 4 || pos == 7 {
					x = (w - pw) / 2
				} else if pos == 2 || pos == 5 || pos == 8 {
					x = w - pw - margin
				}
				if pos == 3 || pos == 4 || pos == 5 {
					y = (h - ph) / 2
				} else if pos == 6 || pos == 7 || pos == 8 {
					y = h - ph - margin
				}
				xuBlendTintedPatch(source, patch, x, y, cr, cg, cb, opacity*alphaBase) // 混合
			}
		}
	}
	if wmImage != nil { // 图片水印
		targetW := int(float64(w) * p.WmImageScale / 100.0) // 目标宽
		if targetW < 8 {
			targetW = 8
		}
		targetH := int(float64(wmImage.H) * float64(targetW) / float64(wmImage.W)) // 目标高
		if targetH < 1 {
			targetH = 1
		}
		scaled := wmImage.Resample(targetW, targetH) // 缩放
		x, y := margin, margin                       // 位置
		pos := p.WmPosition                          // 枚举
		if pos == 1 || pos == 4 || pos == 7 {
			x = (w - targetW) / 2
		} else if pos == 2 || pos == 5 || pos == 8 {
			x = w - targetW - margin
		}
		if pos == 3 || pos == 4 || pos == 5 {
			y = (h - targetH) / 2
		} else if pos == 6 || pos == 7 || pos == 8 {
			y = h - targetH - margin
		}
		source.DrawBitmap(scaled, x, y, opacity) // 合成
	}
	return source // 返回
}

// xuBlendTintedPatch 把白色贴图按指定颜色与 alpha 混到目标图上。
func xuBlendTintedPatch(dst, patch *XBitmap, ox, oy, r, g, b int, opacity float64) {
	for py := 0; py < patch.H; py++ {
		ty := oy + py
		if ty < 0 || ty >= dst.H {
			continue
		}
		for px := 0; px < patch.W; px++ {
			tx := ox + px
			if tx < 0 || tx >= dst.W {
				continue
			}
			pa := float64(xuA(patch.Pix[py*patch.W+px])) / 255.0 // 覆盖率
			a := pa * opacity                                    // 最终 alpha
			if a <= 0.001 {
				continue
			}
			dp := dst.Pix[ty*dst.W+tx] // 目标
			nr := int(float64(r)*a + float64(xuR(dp))*(1-a))
			ng := int(float64(g)*a + float64(xuG(dp))*(1-a))
			nb := int(float64(b)*a + float64(xuB(dp))*(1-a))
			dst.Pix[ty*dst.W+tx] = xuARGB(xuA(dp), xuClampInt(nr, 0, 255), xuClampInt(ng, 0, 255), xuClampInt(nb, 0, 255))
		}
	}
}

// XuRenderResult 是渲染结果：图像 + 耗时 + 源尺寸 + 错误说明。
type XuRenderResult struct {
	Image     *XBitmap // 渲染后的图像
	ElapsedMs float64  // 耗时毫秒
	SrcW      int      // 源宽
	SrcH      int      // 源高
	Preview   bool     // 是否预览
	Face      XuRect   // 人脸区域
	Note      string   // 附加说明
}

// xuRenderPipeline 完整流水线（预览与导出共用）。
func xuRenderPipeline(source *XBitmap, p *XuParams, preview bool) XuRenderResult {
	start := time.Now()                    // 计时开始
	image := xuApplyGeometry(source, p)    // 1 几何
	image = xuApplyAdjustments(image, p)   // 2 明暗/胶片/颜色/细节
	image = xuApplyEffects(image, p)       // 3 特效
	var face XuRect                        // 人脸
	image, face = xuApplyCvTools(image, p) // 4 视觉工具
	if p.GrainEnabled {                    // 5 颗粒
		image = xuFilmGrain(image, p.GrainAmount, p.GrainSize, p.GrainRoughness, p.GrainColor)
	}
	image = xuApplyWatermark(image, p)                // 6 水印
	if p.ColorSpace != "" && p.ColorSpace != "sRGB" { // 7 色彩空间
		image = xuConvertColorSpace(image, p.ColorSpace)
	}
	if p.ResizeEnabled { // 8 缩放
		tw, th := p.ResizeWidth, p.ResizeHeight // 目标
		if p.ResizeKeepAspect {                 // 保持比例
			if tw > 0 && th <= 0 {
				th = int(float64(image.H) * float64(tw) / float64(image.W))
			} else if th > 0 && tw <= 0 {
				tw = int(float64(image.W) * float64(th) / float64(image.H))
			} else if tw > 0 && th > 0 {
				th = int(float64(image.H) * float64(tw) / float64(image.W))
			}
		}
		if tw > 0 || th > 0 {
			if tw <= 0 {
				tw = image.W
			}
			if th <= 0 {
				th = image.H
			}
			image = image.Resample(tw, th) // 缩放
		}
	}
	return XuRenderResult{Image: image, ElapsedMs: float64(time.Since(start).Microseconds()) / 1000.0, SrcW: source.W, SrcH: source.H, Preview: preview, Face: face}
}

// xuExportCubeLut 导出 33³ .cube LUT：只烘焙逐像素色彩变换，不烘焙空间效果。
func xuExportCubeLut(p *XuParams, path string, size int) error {
	n := xuClampInt(size, 2, 64) // LUT 边长
	grid := xuNewBitmap(n*n, n)  // 网格图
	for b := 0; b < n; b++ {
		for gg := 0; gg < n; gg++ {
			for r := 0; r < n; r++ {
				vr := int(math.Round(255.0 * float64(r) / float64(n-1)))  // 红
				vg := int(math.Round(255.0 * float64(gg) / float64(n-1))) // 绿
				vb := int(math.Round(255.0 * float64(b) / float64(n-1)))  // 蓝
				grid.Pix[gg*(n*n)+b*n+r] = xuARGB(255, vr, vg, vb)        // 写入
			}
		}
	}
	q := p.Clone() // 只保留逐像素参数
	q.QuarterTurns = 0
	q.Straighten = 0
	q.FlipH = false
	q.FlipV = false
	q.CropEnabled = false
	q.ResizeEnabled = false
	q.GrainEnabled = false
	q.HalationEnabled = false
	q.GlareEnabled = false
	q.DiffusionEnabled = false
	q.ContrastMaskEnabled = false
	q.SceneLatitudeEnabled = false
	q.VignetteEnabled = false
	q.LensBlur = 0
	q.SharpenAmount = 0
	q.DenoiseLuma = 0
	q.DenoiseChroma = 0
	q.Clarity = 0
	q.Texture = 0
	q.Dehaze = 0
	q.WmEnabled = false
	q.EffectType = 0
	q.CvEnabled = false
	q.ColorSpace = "sRGB"
	rendered := xuRenderPipeline(grid, q, false).Image // 跑管线
	var sb strings.Builder                             // 文本
	sb.WriteString("TITLE \"XuVision Studio LUT\"\n")
	sb.WriteString(fmt.Sprintf("LUT_3D_SIZE %d\n", n))
	sb.WriteString("DOMAIN_MIN 0.0 0.0 0.0\n")
	sb.WriteString("DOMAIN_MAX 1.0 1.0 1.0\n")
	for b := 0; b < n; b++ {
		for gg := 0; gg < n; gg++ {
			for r := 0; r < n; r++ {
				pix := rendered.Pix[gg*(n*n)+b*n+r]
				sb.WriteString(fmt.Sprintf("%.6f %.6f %.6f\n", float64(xuR(pix))/255.0, float64(xuG(pix))/255.0, float64(xuB(pix))/255.0))
			}
		}
	}
	return os.WriteFile(path, []byte(sb.String()), 0644) // 写文件
}

// xuSaveTIFF16 手写 16 位未压缩 RGB TIFF（小端），保证导出不依赖第三方库。
func xuSaveTIFF16(image *XBitmap, path string) error {
	w, h := image.W, image.H                      // 尺寸
	dataSize := w * h * 3 * 2                     // 数据字节数
	entries := 11                                 // IFD 条目数
	ifdOffset := 8                                // IFD 偏移
	extraOffset := ifdOffset + 2 + entries*12 + 4 // 附加数据起点
	bitsOffset := extraOffset                     // BitsPerSample 数组位置
	stripOffset := bitsOffset + 6                 // 像素数据起点
	f, err := os.Create(path)                     // 创建文件
	if err != nil {
		return err
	}
	defer f.Close()
	bw := func(v any) { // 小工具：按小端写
		_ = binary.Write(f, binary.LittleEndian, v)
	}
	f.Write([]byte{'I', 'I'}) // 小端标记
	bw(uint16(42))            // TIFF 魔数
	bw(uint32(ifdOffset))     // IFD 偏移
	bw(uint16(entries))       // 条目数
	entry := func(tag, typ uint16, count, value uint32) { // 写 IFD 条目
		bw(tag)
		bw(typ)
		bw(count)
		bw(value)
	}
	entry(256, 4, 1, uint32(w))           // 宽
	entry(257, 4, 1, uint32(h))           // 高
	entry(258, 3, 3, uint32(bitsOffset))  // 每样本位数
	entry(259, 3, 1, 1)                   // 不压缩
	entry(262, 3, 1, 2)                   // RGB
	entry(273, 4, 1, uint32(stripOffset)) // 数据偏移
	entry(277, 3, 1, 3)                   // 三样本
	entry(278, 4, 1, uint32(h))           // 每带行数
	entry(279, 4, 1, uint32(dataSize))    // 数据字节数
	entry(284, 3, 1, 1)                   // 平面配置
	entry(274, 3, 1, 1)                   // 方向
	bw(uint32(0))                         // 下一个 IFD
	bw(uint16(16))                        // BitsPerSample R
	bw(uint16(16))                        // BitsPerSample G
	bw(uint16(16))                        // BitsPerSample B
	for y := 0; y < h; y++ {              // 逐行写像素
		for x := 0; x < w; x++ {
			p := image.Pix[y*w+x]
			bw(uint16(xuR(p) * 257)) // 8 位扩展成 16 位
			bw(uint16(xuG(p) * 257))
			bw(uint16(xuB(p) * 257))
		}
	}
	return nil
}

// xuBuildExportFileName 按模板生成导出文件名。
func xuBuildExportFileName(pattern, sourcePath string, p *XuParams, index int) string {
	name := strings.TrimSuffix(filepath.Base(sourcePath), filepath.Ext(sourcePath)) // 原文件名
	film := xuFindFilm(p.FilmStock)                                                 // 胶片
	paper := xuFindPrint(p.PrintStock)                                              // 相纸
	result := pattern                                                               // 模板
	if result == "" {
		result = "%name%"
	}
	result = strings.ReplaceAll(result, "%name%", name) // 原名
	filmID := "none"                                    // 胶片 id
	if film != nil {
		filmID = film.ID
	}
	paperID := "none" // 相纸 id
	if paper != nil {
		paperID = paper.ID
	}
	result = strings.ReplaceAll(result, "%film%", filmID)                        // 胶片
	result = strings.ReplaceAll(result, "%paper%", paperID)                      // 相纸
	result = strings.ReplaceAll(result, "%date%", time.Now().Format("20060102")) // 日期
	result = strings.ReplaceAll(result, "%time%", time.Now().Format("150405"))   // 时间
	result = strings.ReplaceAll(result, "%index%", fmt.Sprintf("%04d", index))   // 序号
	return result
}
