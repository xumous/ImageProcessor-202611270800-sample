// =============================================================================
// xu_widgets.go —— 自绘控件：查看器、直方图、曲线编辑器、胶片条（Go 版）
// 作者：徐某
// 说明：walk 自带的控件太朴素，徐某用 walk.CustomWidget 亲手画：
//       直方图看 RGB 分布、曲线拖点、查看器缩放/平移/对比/吸管、底部胶片条。
//       所有绘制都用 Pixels 版本，避免高 DPI 下糊边。
// =============================================================================
package main // 主包

import (
	"math" // 数学

	"github.com/lxn/walk" // GUI
)

// xuFillRect 用纯色填充矩形，自动释放画刷。
func xuFillRect(c *walk.Canvas, col walk.Color, r walk.Rectangle) {
	br, err := walk.NewSolidColorBrush(col) // 画刷
	if err != nil {
		return
	}
	defer br.Dispose()               // 释放
	_ = c.FillRectanglePixels(br, r) // 填充
}

// xuDrawLine 画一条线，自动释放画笔。
func xuDrawLine(c *walk.Canvas, col walk.Color, w int, x1, y1, x2, y2 int) {
	pen, err := walk.NewCosmeticPen(walk.PenSolid, col) // 画笔
	if err != nil {
		return
	}
	defer pen.Dispose()                                                           // 释放
	_ = c.DrawLinePixels(pen, walk.Point{X: x1, Y: y1}, walk.Point{X: x2, Y: y2}) // 画线
}

// xuDrawPolyline 画折线，自动释放画笔。
func xuDrawPolyline(c *walk.Canvas, col walk.Color, w int, pts []walk.Point) {
	if len(pts) < 2 { // 点太少
		return
	}
	pen, err := walk.NewCosmeticPen(walk.PenSolid, col) // 画笔
	if err != nil {
		return
	}
	defer pen.Dispose()                // 释放
	_ = c.DrawPolylinePixels(pen, pts) // 折线
}

// xuDrawText 画一段文字，自动释放字体。
func xuDrawText(c *walk.Canvas, text string, size int, bold bool, col walk.Color, r walk.Rectangle, format walk.DrawTextFormat) {
	style := walk.FontStyle(0) // 常规
	if bold {
		style = walk.FontBold // 粗体
	}
	f, err := walk.NewFont("Microsoft YaHei", size, style) // 字体
	if err != nil {
		return
	}
	defer f.Dispose()                             // 释放
	_ = c.DrawTextPixels(text, f, col, r, format) // 绘制
}

// =============================================================================
// 查看器
// =============================================================================

// XuViewerWidget 是查看器：缩放、平移、前后对比分屏、吸管。
type XuViewerWidget struct {
	*walk.CustomWidget                                 // 自绘基础
	image              *XBitmap                        // 当前显示图
	original           *XBitmap                        // 原图（对比）
	bmp                *walk.Bitmap                    // 当前图的 walk 位图缓存
	cmpBmp             *walk.Bitmap                    // 对比合成缓存
	cmpDirty           bool                            // 合成缓存是否过期
	zoom               float64                         // 缩放
	offsetX            float64                         // 平移 x
	offsetY            float64                         // 平移 y
	compare            bool                            // 对比模式
	pickMode           bool                            // 吸管模式
	panning            bool                            // 正在平移
	panX, panY         int                             // 平移起点
	onPick             func(u, v float64, r, g, b int) // 吸管回调
	bg                 walk.Color                      // 背景色
}

// xuNewViewer 创建查看器控件。
func xuNewViewer(parent walk.Container, bg walk.Color) (*XuViewerWidget, error) {
	v := &XuViewerWidget{zoom: 1, bg: bg} // 先建结构
	cw, err := walk.NewCustomWidgetPixels(parent, 0, func(c *walk.Canvas, bounds walk.Rectangle) error {
		v.paint(c, bounds) // 绘制
		return nil
	})
	if err != nil { // 创建失败
		return nil, err
	}
	v.CustomWidget = cw                                                                       // 保存基类
	cw.SetPaintMode(walk.PaintNoErase)                                                        // 自己清屏
	cw.MouseDown().Attach(func(x, y int, button walk.MouseButton) { v.onDown(x, y, button) }) // 按下
	cw.MouseMove().Attach(func(x, y int, button walk.MouseButton) { v.onMove(x, y) })         // 移动
	cw.MouseUp().Attach(func(x, y int, button walk.MouseButton) { v.panning = false })        // 松开
	return v, nil                                                                             // 返回
}

// SetImage 设置图像并重建缓存。
func (v *XuViewerWidget) SetImage(image, original *XBitmap) {
	v.image = image       // 当前图
	v.original = original // 原图
	v.rebuildBitmap()     // 重建缓存
	v.Invalidate()        // 重绘
}

// rebuildBitmap 重建 walk 位图缓存，旧的立即释放，避免 GDI 泄漏。
func (v *XuViewerWidget) rebuildBitmap() {
	if v.bmp != nil { // 释放旧缓存
		v.bmp.Dispose()
		v.bmp = nil
	}
	if v.cmpBmp != nil {
		v.cmpBmp.Dispose()
		v.cmpBmp = nil
	}
	v.cmpDirty = true // 合成需要重建
	if v.image == nil {
		return
	}
	if b, err := walk.NewBitmapFromImage(v.image.ToNRGBA()); err == nil { // 新建
		v.bmp = b
	}
}

// ensureCompareBitmap 需要对比时把左右两半合成一张图，减少绘制次数。
func (v *XuViewerWidget) ensureCompareBitmap() *walk.Bitmap {
	if v.cmpBmp != nil && !v.cmpDirty { // 缓存有效
		return v.cmpBmp
	}
	if v.image == nil || v.original == nil { // 缺图
		return nil
	}
	base := v.image // 以当前图尺寸为准
	w, h := base.W, base.H
	if v.original.W != w || v.original.H != h { // 原图尺寸可能不同
		// 用最近邻缩放原图到当前尺寸，保证分屏对齐。
		v.original = v.original.Resample(w, h)
	}
	comp := base.Clone() // 复制当前图
	half := w / 2        // 中线
	for y := 0; y < h; y++ {
		for x := 0; x < half; x++ {
			comp.Pix[y*w+x] = v.original.Pix[y*v.original.W+x] // 左半原图
		}
	}
	if v.cmpBmp != nil {
		v.cmpBmp.Dispose()
	}
	if b, err := walk.NewBitmapFromImage(comp.ToNRGBA()); err == nil {
		v.cmpBmp = b
		v.cmpDirty = false
	}
	return v.cmpBmp
}

// paint 绘制查看器。
func (v *XuViewerWidget) paint(c *walk.Canvas, bounds walk.Rectangle) {
	xuFillRect(c, v.bg, bounds) // 清屏
	if v.image == nil {         // 无图提示
		xuDrawText(c, "把照片拖进来，或按 Ctrl+O 打开", 13, false, walk.RGB(140, 146, 160), bounds, walk.TextCenter|walk.TextVCenter|walk.TextSingleLine)
		return
	}
	dw := int(float64(v.image.W) * v.zoom) // 目标宽
	dh := int(float64(v.image.H) * v.zoom) // 目标高
	if dw < 1 {
		dw = 1
	}
	if dh < 1 {
		dh = 1
	}
	dest := walk.Rectangle{X: int(v.offsetX), Y: int(v.offsetY), Width: dw, Height: dh} // 目标矩形
	draw := v.bmp                                                                       // 默认当前图
	if v.compare {                                                                      // 对比模式
		if b := v.ensureCompareBitmap(); b != nil {
			draw = b
		}
	}
	if draw != nil {
		_ = c.DrawImageStretchedPixels(draw, dest) // 拉伸绘制
	}
	if v.compare { // 中线
		split := dest.X + dest.Width/2
		xuDrawLine(c, walk.RGB(255, 255, 255), 1, split, dest.Y, split, dest.Y+dest.Height)
	}
}

// Fit 适应窗口。
func (v *XuViewerWidget) Fit() {
	if v.image == nil { // 无图
		return
	}
	b := v.BoundsPixels()                                          // 控件像素尺寸
	sx := float64(b.Width-24) / float64(v.image.W)                 // 横向比例
	sy := float64(b.Height-24) / float64(v.image.H)                // 纵向比例
	v.zoom = math.Max(0.05, math.Min(sx, sy))                      // 取小
	v.offsetX = (float64(b.Width) - float64(v.image.W)*v.zoom) / 2 // 居中
	v.offsetY = (float64(b.Height) - float64(v.image.H)*v.zoom) / 2
	v.Invalidate() // 重绘
}

// ActualSize 100% 显示。
func (v *XuViewerWidget) ActualSize() {
	if v.image == nil {
		return
	}
	b := v.BoundsPixels()
	v.zoom = 1
	v.offsetX = (float64(b.Width) - float64(v.image.W)) / 2
	v.offsetY = (float64(b.Height) - float64(v.image.H)) / 2
	v.Invalidate()
}

// ZoomAt 以中心缩放（滚轮事件在 walk 里不便拦截，改为按钮/快捷键调用）。
func (v *XuViewerWidget) ZoomAt(factor float64) {
	if v.image == nil {
		return
	}
	b := v.BoundsPixels()
	atX, atY := float64(b.Width)/2, float64(b.Height)/2 // 中心
	old := v.zoom
	v.zoom = xuClamp(v.zoom*factor, 0.03, 40)
	v.offsetX = atX - (atX-v.offsetX)*(v.zoom/old) // 保持中心不动
	v.offsetY = atY - (atY-v.offsetY)*(v.zoom/old)
	v.Invalidate()
}

// SetCompare 切换对比模式。
func (v *XuViewerWidget) SetCompare(on bool) {
	v.compare = on
	v.cmpDirty = true // 需要重建合成
	v.Invalidate()
}

// SetPick 切换吸管模式。
func (v *XuViewerWidget) SetPick(on bool) { v.pickMode = on }

// onDown 鼠标按下：吸管取样或开始平移。
func (v *XuViewerWidget) onDown(x, y int, button walk.MouseButton) {
	if v.image == nil {
		return
	}
	if v.pickMode { // 吸管
		ix := (float64(x) - v.offsetX) / v.zoom // 图坐标
		iy := (float64(y) - v.offsetY) / v.zoom
		if ix >= 0 && iy >= 0 && ix < float64(v.image.W) && iy < float64(v.image.H) { // 在图内
			p := v.image.Get(int(ix), int(iy)) // 像素
			if v.onPick != nil {
				v.onPick(ix/float64(v.image.W), iy/float64(v.image.H), xuR(p), xuG(p), xuB(p))
			}
		}
		return
	}
	if button == walk.LeftButton { // 开始平移
		v.panning = true
		v.panX, v.panY = x, y
	}
}

// onMove 拖动平移。
func (v *XuViewerWidget) onMove(x, y int) {
	if !v.panning { // 没在拖
		return
	}
	v.offsetX += float64(x - v.panX) // 平移 x
	v.offsetY += float64(y - v.panY) // 平移 y
	v.panX, v.panY = x, y            // 更新起点
	v.Invalidate()                   // 重绘
}

// =============================================================================
// 直方图
// =============================================================================

// XuHistogramWidget 是直方图控件：RGB + 亮度四条曲线叠加。
type XuHistogramWidget struct {
	*walk.CustomWidget              // 自绘基础
	data               *XuHistogram // 数据
	bg                 walk.Color   // 背景色
}

// xuNewHistogram 创建直方图。
func xuNewHistogram(parent walk.Container, bg walk.Color) (*XuHistogramWidget, error) {
	h := &XuHistogramWidget{bg: bg} // 结构
	cw, err := walk.NewCustomWidgetPixels(parent, 0, func(c *walk.Canvas, bounds walk.Rectangle) error {
		h.paint(c, bounds)
		return nil
	})
	if err != nil {
		return nil, err
	}
	h.CustomWidget = cw
	cw.SetPaintMode(walk.PaintNoErase)
	return h, nil
}

// SetData 更新数据并重绘。
func (h *XuHistogramWidget) SetData(data *XuHistogram) {
	h.data = data
	h.Invalidate()
}

// SetColors 主题切换时更新背景。
func (h *XuHistogramWidget) SetColors(bg walk.Color) {
	h.bg = bg
	h.Invalidate()
}

// paint 绘制三条 RGB 曲线与一条亮度曲线。
func (h *XuHistogramWidget) paint(c *walk.Canvas, bounds walk.Rectangle) {
	xuFillRect(c, h.bg, bounds) // 清屏
	if h.data == nil {          // 无数据
		return
	}
	w, hgt := bounds.Width, bounds.Height // 尺寸
	max := h.data.MaxCount                // 归一化
	if max < 1 {
		max = 1
	}
	drawCurve := func(data [256]int, col walk.Color) {
		pts := make([]walk.Point, w) // 折线点
		for x := 0; x < w; x++ {
			idx := x * 256 / w // 对应桶
			if idx > 255 {
				idx = 255
			}
			v := float64(data[idx]) / float64(max) // 归一
			if v > 1 {
				v = 1
			}
			y := hgt - int(v*float64(hgt-4)) - 2 // 坐标
			pts[x] = walk.Point{X: x, Y: y}
		}
		xuDrawPolyline(c, col, 1, pts) // 绘制
	}
	drawCurve(h.data.Red, walk.RGB(230, 90, 90))    // 红
	drawCurve(h.data.Green, walk.RGB(90, 230, 120)) // 绿
	drawCurve(h.data.Blue, walk.RGB(100, 160, 255)) // 蓝
	drawCurve(h.data.Luma, walk.RGB(190, 190, 190)) // 亮度
}

// =============================================================================
// 曲线编辑器
// =============================================================================

// XuCurveWidget 是曲线编辑器：四通道、拖动控制点、右键删除、空白左键新增。
type XuCurveWidget struct {
	*walk.CustomWidget            // 自绘基础
	curves             *CurveSet  // 曲线集合
	channel            int        // 0 RGB 1 R 2 G 3 B
	drag               int        // 正在拖的点
	before             func()     // 改动前回调（压撤销栈）
	changed            func()     // 改动后回调（调度渲染）
	bg                 walk.Color // 背景色
}

// xuNewCurve 创建曲线编辑器。
func xuNewCurve(parent walk.Container, bg walk.Color, before, changed func()) (*XuCurveWidget, error) {
	w := &XuCurveWidget{drag: -1, bg: bg, before: before, changed: changed}
	cw, err := walk.NewCustomWidgetPixels(parent, 0, func(c *walk.Canvas, bounds walk.Rectangle) error {
		w.paint(c, bounds)
		return nil
	})
	if err != nil {
		return nil, err
	}
	w.CustomWidget = cw
	cw.SetPaintMode(walk.PaintNoErase)
	cw.MouseDown().Attach(func(x, y int, button walk.MouseButton) { w.onDown(x, y, button) })
	cw.MouseMove().Attach(func(x, y int, button walk.MouseButton) { w.onMove(x, y) })
	cw.MouseUp().Attach(func(x, y int, button walk.MouseButton) { w.drag = -1 })
	return w, nil
}

// SetCurves 设置曲线数据与通道。
func (w *XuCurveWidget) SetCurves(curves *CurveSet) {
	w.curves = curves
	w.Invalidate()
}

// SetChannel 切换通道。
func (w *XuCurveWidget) SetChannel(ch int) {
	w.channel = xuClampInt(ch, 0, 3)
	w.Invalidate()
}

// Channel 返回当前通道。
func (w *XuCurveWidget) Channel() int { return w.channel }

// SetColors 主题切换时更新背景。
func (w *XuCurveWidget) SetColors(bg walk.Color) {
	w.bg = bg
	w.Invalidate()
}

// points 取当前通道点列表。
func (w *XuCurveWidget) points() []CurvePoint {
	if w.curves == nil {
		return nil
	}
	switch w.channel { // 选择通道
	case 1:
		return w.curves.Red
	case 2:
		return w.curves.Green
	case 3:
		return w.curves.Blue
	default:
		return w.curves.RGB
	}
}

// setPoints 写回当前通道。
func (w *XuCurveWidget) setPoints(pts []CurvePoint) {
	switch w.channel {
	case 1:
		w.curves.Red = pts
	case 2:
		w.curves.Green = pts
	case 3:
		w.curves.Blue = pts
	default:
		w.curves.RGB = pts
	}
}

// marginPx 返回绘制边距（按 DPI 缩放）。
func (w *XuCurveWidget) marginPx(dpi int) int {
	m := int(float64(dpi) / 96.0 * 8)
	if m < 4 {
		m = 4
	}
	return m
}

// toScreen 控制点坐标 → 屏幕坐标。
func (w *XuCurveWidget) toScreen(dpi int, bounds walk.Rectangle, x, y float64) walk.Point {
	m := w.marginPx(dpi)
	ww := bounds.Width - m*2
	hh := bounds.Height - m*2
	return walk.Point{X: m + int(x*float64(ww)), Y: m + int((1-y)*float64(hh))}
}

// toUnit 屏幕坐标 → 控制点坐标。
func (w *XuCurveWidget) toUnit(dpi int, bounds walk.Rectangle, x, y int) (float64, float64) {
	m := w.marginPx(dpi)
	ww := bounds.Width - m*2
	hh := bounds.Height - m*2
	if ww < 1 {
		ww = 1
	}
	if hh < 1 {
		hh = 1
	}
	return float64(x-m) / float64(ww), 1.0 - float64(y-m)/float64(hh)
}

// paint 绘制网格、曲线与控制点。
func (w *XuCurveWidget) paint(c *walk.Canvas, bounds walk.Rectangle) {
	xuFillRect(c, w.bg, bounds) // 清屏
	dpi := c.DPI()
	m := w.marginPx(dpi)
	gridCol := walk.RGB(70, 76, 88)
	for i := 0; i <= 4; i++ { // 竖线
		x := m + i*(bounds.Width-2*m)/4
		xuDrawLine(c, gridCol, 1, x, m, x, bounds.Height-m)
	}
	for i := 0; i <= 4; i++ { // 横线
		y := m + i*(bounds.Height-2*m)/4
		xuDrawLine(c, gridCol, 1, m, y, bounds.Width-m, y)
	}
	pts := w.points() // 当前通道
	if pts == nil {
		return
	}
	col := walk.RGB(240, 240, 240) // 默认白色
	switch w.channel {
	case 1:
		col = walk.RGB(255, 90, 90)
	case 2:
		col = walk.RGB(90, 240, 120)
	case 3:
		col = walk.RGB(100, 160, 255)
	}
	line := make([]walk.Point, 129) // 采样点
	for i := 0; i <= 128; i++ {
		x := float64(i) / 128.0
		line[i] = w.toScreen(dpi, bounds, x, xuSampleCurve(pts, x)) // 采样
	}
	xuDrawPolyline(c, col, 2, line) // 曲线
	for _, p := range pts {         // 控制点
		s := w.toScreen(dpi, bounds, p.X, p.Y)
		xuFillRect(c, walk.RGB(255, 255, 255), walk.Rectangle{X: s.X - 3, Y: s.Y - 3, Width: 6, Height: 6})
	}
	name := "RGB"
	if w.channel == 1 {
		name = "R"
	} else if w.channel == 2 {
		name = "G"
	} else if w.channel == 3 {
		name = "B"
	}
	xuDrawText(c, name, 9, true, walk.RGB(200, 210, 225), walk.Rectangle{X: m + 4, Y: m + 2, Width: 60, Height: 20}, walk.TextLeft|walk.TextTop|walk.TextSingleLine)
}

// hit 找最近的控制点。
func (w *XuCurveWidget) hit(dpi int, bounds walk.Rectangle, x, y int) int {
	pts := w.points()
	for i, p := range pts {
		s := w.toScreen(dpi, bounds, p.X, p.Y)
		if math.Abs(float64(s.X-x)) <= 8 && math.Abs(float64(s.Y-y)) <= 8 { // 命中
			return i
		}
	}
	return -1
}

// onDown 鼠标按下：右键删除、左键拖动或新增。
func (w *XuCurveWidget) onDown(x, y int, button walk.MouseButton) {
	if w.curves == nil {
		return
	}
	bounds := w.BoundsPixels()
	dpi := w.DPI()
	pts := w.points()
	hit := w.hit(dpi, bounds, x, y)
	if button == walk.RightButton { // 右键删除
		if hit > 0 && hit < len(pts)-1 { // 保留端点
			if w.before != nil {
				w.before()
			}
			pts = append(pts[:hit], pts[hit+1:]...)
			w.setPoints(pts)
			w.curves.Enabled = true
			if w.changed != nil {
				w.changed()
			}
			w.Invalidate()
		}
		return
	}
	if hit >= 0 { // 开始拖动
		w.drag = hit
		return
	}
	if button == walk.LeftButton { // 空白新增
		if w.before != nil {
			w.before()
		}
		ux, uy := w.toUnit(dpi, bounds, x, y)
		pts = append(pts, CurvePoint{X: xuClamp(ux, 0, 1), Y: xuClamp(uy, 0, 1)}) // 新点
		pts = xuNormalizeCurve(pts)                                               // 排序去重
		w.setPoints(pts)
		w.drag = w.hit(dpi, bounds, x, y)
		w.curves.Enabled = true
		if w.changed != nil {
			w.changed()
		}
		w.Invalidate()
	}
}

// onMove 拖动控制点。
func (w *XuCurveWidget) onMove(x, y int) {
	if w.drag < 0 || w.curves == nil {
		return
	}
	bounds := w.BoundsPixels()
	dpi := w.DPI()
	ux, uy := w.toUnit(dpi, bounds, x, y)
	pts := w.points()
	nx := xuClamp(ux, 0, 1)
	ny := xuClamp(uy, 0, 1)
	if w.drag == 0 { // 端点只改 Y
		nx = 0
	} else if w.drag == len(pts)-1 {
		nx = 1
	} else { // 中间点保持顺序
		nx = xuClamp(nx, pts[w.drag-1].X+0.005, pts[w.drag+1].X-0.005)
	}
	if w.before != nil {
		w.before()
	}
	pts[w.drag].X = nx
	pts[w.drag].Y = ny
	w.setPoints(pts)
	w.curves.Enabled = true
	if w.changed != nil {
		w.changed()
	}
	w.Invalidate()
}

// =============================================================================
// 胶片条
// =============================================================================

// XuFilmstripWidget 是底部胶片条：横向缩略图列表，点击切换。
type XuFilmstripWidget struct {
	*walk.CustomWidget                // 自绘基础
	thumbs             []*walk.Bitmap // walk 缩略图缓存
	sources            []*XBitmap     // 源缩略图（用于重建）
	names              []string       // 名称
	selected           int            // 当前
	onSelect           func(int)      // 回调
	bg                 walk.Color     // 背景色
}

// xuNewFilmstrip 创建胶片条。
func xuNewFilmstrip(parent walk.Container, bg walk.Color, onSelect func(int)) (*XuFilmstripWidget, error) {
	f := &XuFilmstripWidget{bg: bg, selected: -1, onSelect: onSelect}
	cw, err := walk.NewCustomWidgetPixels(parent, 0, func(c *walk.Canvas, bounds walk.Rectangle) error {
		f.paint(c, bounds)
		return nil
	})
	if err != nil {
		return nil, err
	}
	f.CustomWidget = cw
	cw.SetPaintMode(walk.PaintNoErase)
	cw.MouseDown().Attach(func(x, y int, button walk.MouseButton) { f.onDown(x, y) })
	return f, nil
}

// SetItems 设置列表，重建缓存。
func (f *XuFilmstripWidget) SetItems(thumbs []*XBitmap, names []string, selected int) {
	for _, b := range f.thumbs { // 释放旧缓存
		b.Dispose()
	}
	f.thumbs = f.thumbs[:0]                     // 清空
	f.sources = append([]*XBitmap{}, thumbs...) // 保存源
	f.names = append([]string{}, names...)      // 保存名称
	for _, t := range thumbs {                  // 新建缓存
		if b, err := walk.NewBitmapFromImage(t.ToNRGBA()); err == nil {
			f.thumbs = append(f.thumbs, b)
		} else {
			f.thumbs = append(f.thumbs, nil)
		}
	}
	f.selected = selected
	f.Invalidate()
}

// SetColors 主题切换时更新背景。
func (f *XuFilmstripWidget) SetColors(bg walk.Color) {
	f.bg = bg
	f.Invalidate()
}

// itemWidth 返回每格宽度（按 DPI）。
func (f *XuFilmstripWidget) itemWidth(dpi int) int {
	w := int(float64(dpi) / 96.0 * 86)
	if w < 40 {
		w = 40
	}
	return w
}

// paint 绘制缩略图与选择框。
func (f *XuFilmstripWidget) paint(c *walk.Canvas, bounds walk.Rectangle) {
	xuFillRect(c, f.bg, bounds) // 清屏
	scale := float64(c.DPI()) / 96.0
	itemW := f.itemWidth(c.DPI())
	boxW := int(78 * scale)
	boxH := int(60 * scale)
	top := int(6 * scale)
	for i, b := range f.thumbs {
		x := int(6*scale) + i*itemW // 格位置
		if b == nil {
			continue
		}
		bs := b.Size()                                                                    // 源尺寸
		sc := math.Min(float64(boxW)/float64(bs.Width), float64(boxH)/float64(bs.Height)) // 适应
		tw := int(float64(bs.Width) * sc)
		th := int(float64(bs.Height) * sc)
		if tw < 1 {
			tw = 1
		}
		if th < 1 {
			th = 1
		}
		dest := walk.Rectangle{X: x + (boxW-tw)/2, Y: top + (boxH-th)/2, Width: tw, Height: th}
		if e := c.DrawImageStretchedPixels(b, dest); e != nil { // 绘制
			continue
		}
		col := walk.RGB(60, 70, 86) // 未选边框
		if i == f.selected {
			col = walk.RGB(120, 190, 255) // 选中
		}
		penW := 1
		if i == f.selected {
			penW = 2
		}
		pen, err := walk.NewCosmeticPen(walk.PenSolid, col)
		if err == nil {
			_ = c.DrawRectanglePixels(pen, walk.Rectangle{X: x, Y: top, Width: boxW, Height: boxH})
			pen.Dispose()
		}
		_ = penW
	}
	if len(f.thumbs) == 0 { // 空提示
		xuDrawText(c, "胶片条：打开图片后这里显示缩略图", 9, false, walk.RGB(150, 150, 160), bounds, walk.TextLeft|walk.TextVCenter|walk.TextSingleLine)
	}
}

// onDown 点击选择。
func (f *XuFilmstripWidget) onDown(x, y int) {
	dpi := f.DPI()
	itemW := f.itemWidth(dpi)
	idx := (x - int(6*float64(dpi)/96.0)) / itemW
	if idx >= 0 && idx < len(f.thumbs) { // 有效
		f.selected = idx
		f.Invalidate()
		if f.onSelect != nil {
			f.onSelect(idx)
		}
	}
}
