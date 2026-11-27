// =============================================================================
// xu_mainform.go —— 主窗口：导入、参数面板、预览、撤销、导出、批处理、主题（Go 版）
// 作者：徐某
// 说明：界面结构完全按规格：菜单 + 顶部按钮条 + 左侧 10 页签 + 中央查看器/胶片条
//       + 右侧直方图/曲线/信息 + 底部状态栏。所有控件回调只改参数，然后统一走
//       beforeChange() → 参数 → scheduleRender()，保证撤销与渲染逻辑集中在一处。
// =============================================================================
package main // 主包

import (
	"fmt"           // 格式化
	"math"          // 数学
	"os"            // 文件
	"path/filepath" // 路径
	"runtime"       // CPU 数
	"strings"       // 字符串
	"sync/atomic"   // 渲染代号
	"syscall"       // DWM
	"time"          // 防抖
	"unsafe"        // DWM 参数

	"github.com/lxn/walk" // GUI
	"github.com/lxn/win"  // Win32 页签样式
)

// XuMainForm 是光影工坊主窗口。
type XuMainForm struct {
	*walk.MainWindow // 主窗口基类

	settings *XuSettings // 设置
	params   *XuParams   // 当前参数
	source   *XBitmap    // 原始全尺寸图
	preview  *XBitmap    // 预览尺寸源图

	files  []string   // 文件列表
	thumbs []*XBitmap // 缩略图
	index  int        // 当前文件

	undo     []*XuParams // 撤销栈
	redo     []*XuParams // 重做栈
	lastUndo time.Time   // 上次入栈时间

	applying  bool   // 正在程序化应用参数
	renderSeq int64  // 渲染代号，丢弃过期结果
	faceRect  XuRect // 最近一次人脸区域

	viewer    *XuViewerWidget     // 查看器
	histogram *XuHistogramWidget  // 直方图
	curve     *XuCurveWidget      // 曲线
	filmstrip *XuFilmstripWidget  // 胶片条
	infoLabel *walk.Label         // 信息
	status    *walk.StatusBarItem // 状态

	recentList *walk.ListBox  // 最近文件
	presetList *walk.ListBox  // 预设列表
	themeCombo *walk.ComboBox // 主题下拉

	topBar     *walk.Composite // 顶部按钮条
	mainArea   *walk.Composite // 主体区域
	leftPanel  *walk.Composite // 左面板
	center     *walk.Composite // 中央
	rightPanel *walk.Composite // 右面板
	pages      []*walk.TabPage // 10 个页签

	refreshers []func()                // 所有控件的刷新动作
	brushes    []*walk.SolidColorBrush // 主题画刷，保持存活
	clipParams *XuParams               // 复制的设置
	pickMode   bool                    // 吸管模式
	compare    bool                    // 对比模式
}

// 主题配色表，与 C# 版完全一致。
var xuThemeBack = []walk.Color{
	walk.RGB(238, 244, 250), walk.RGB(20, 26, 36), walk.RGB(244, 247, 251), walk.RGB(252, 244, 247),
	walk.RGB(18, 30, 26), walk.RGB(250, 250, 252), walk.RGB(24, 26, 30), walk.RGB(22, 18, 34),
}

// xuThemePanel 是面板色。
var xuThemePanel = []walk.Color{
	walk.RGB(255, 255, 255), walk.RGB(28, 34, 46), walk.RGB(255, 255, 255), walk.RGB(255, 250, 252),
	walk.RGB(24, 40, 34), walk.RGB(255, 255, 255), walk.RGB(32, 34, 40), walk.RGB(30, 24, 48),
}

// xuThemeText 是文字色。
var xuThemeText = []walk.Color{
	walk.RGB(32, 44, 60), walk.RGB(232, 240, 250), walk.RGB(33, 45, 58), walk.RGB(52, 34, 40),
	walk.RGB(232, 248, 240), walk.RGB(32, 36, 42), walk.RGB(230, 234, 240), walk.RGB(225, 220, 255),
}

// xuThemeNames 是 8 套主题名称。
var xuThemeNames = []string{"透明浅玻璃", "午夜深玻璃", "简约浅玻璃", "玫瑰晨光", "森林翡翠", "极简纯白", "极简深空", "蓝紫霓虹"}

// xuRunGUI 启动主窗口。
func xuRunGUI(initial string) {
	mw, err := walk.NewMainWindow() // 新建主窗口
	if err != nil {                 // 失败
		xuLogLine("创建主窗口失败：" + err.Error())
		return
	}
	f := &XuMainForm{MainWindow: mw, index: -1, pickMode: false} // 结构
	f.settings = xuLoadSettings()                                // 读设置
	f.params = xuDefaultParams()                                 // 默认参数
	if err := f.buildUI(); err != nil {                          // 构建界面
		walk.MsgBox(nil, "光影工坊", "界面初始化失败："+err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.applyTheme()     // 应用主题
	f.refreshAll()     // 刷新控件
	if initial != "" { // 启动文件
		f.openPath(initial)
	}
	f.SetVisible(true) // 显式显示主窗口，避免个别系统上启动后停在隐藏状态
	mw.Run()           // 进入消息循环
}

// buildUI 构建整个界面。
func (f *XuMainForm) buildUI() error {
	f.SetTitle("光影工坊 XuVision Studio · Go 版 · 徐某")
	w := f.settings.WindowWidth  // 期望宽
	h := f.settings.WindowHeight // 期望高
	if w < 900 {
		w = 1360
	}
	if h < 540 {
		h = 860
	}
	f.SetMinMaxSize(walk.Size{Width: 960, Height: 600}, walk.Size{})
	f.SetSize(walk.Size{Width: w, Height: h})
	font, _ := walk.NewFont("Microsoft YaHei", 9, walk.FontStyle(0)) // 全局字体
	f.SetFont(font)
	// 拖放与快捷键
	f.DropFiles().Attach(func(paths []string) { f.openFiles(paths) }) // 拖入文件
	f.KeyDown().Attach(func(key walk.Key) { f.onKey(key) })           // 主窗口快捷键
	// 根布局
	root := walk.NewVBoxLayout()
	if err := f.SetLayout(root); err != nil {
		return err
	}
	f.buildTopBar()    // 顶部按钮条
	f.buildContent()   // 主体
	f.buildStatusBar() // 状态栏
	f.buildMenu()      // 菜单
	// 顶部按钮条固定高
	f.topBar.SetMinMaxSize(walk.Size{Height: 40}, walk.Size{Height: 40})
	return nil
}

// buildTopBar 构建顶部按钮条（打开/保存/导出/批处理/撤销/重做/对比/适应/100%/吸管/人脸/主题/关于）。
func (f *XuMainForm) buildTopBar() {
	bar, _ := walk.NewComposite(f)      // 容器
	bar.SetLayout(walk.NewHBoxLayout()) // 横向
	f.topBar = bar
	add := func(text string, width int, action func()) {
		btn, _ := walk.NewPushButton(bar) // 按钮
		btn.SetText(text)
		btn.SetMinMaxSize(walk.Size{Width: width, Height: 28}, walk.Size{Width: width, Height: 28})
		btn.Clicked().Attach(action)
	}
	add("打开", 58, f.openFileDialog)                 // 打开
	add("保存", 58, func() { f.saveImage(false) })    // 保存
	add("导出", 58, f.quickExport)                    // 导出
	add("批处理", 68, f.showBatch)                    // 批处理
	add("撤销", 58, f.undoAction)                     // 撤销
	add("重做", 58, f.redoAction)                     // 重做
	add("对比", 58, f.toggleCompare)                  // 对比
	add("适应", 58, func() { f.viewer.Fit() })        // 适应
	add("100%", 58, func() { f.viewer.ActualSize() }) // 100%
	add("吸管", 58, f.togglePick)                     // 吸管
	add("人脸", 58, f.detectFace)                     // 人脸
	lab, _ := walk.NewLabel(bar)                      // 主题标签
	lab.SetText("主题")
	themeCombo, _ := walk.NewComboBox(bar) // 主题下拉
	themeCombo.SetModel(xuThemeNames)
	themeCombo.SetCurrentIndex(xuClampInt(f.settings.Theme, 0, 7))
	themeCombo.SetMinMaxSize(walk.Size{Width: 140}, walk.Size{Width: 140})
	themeCombo.CurrentIndexChanged().Attach(func() {
		f.settings.Theme = themeCombo.CurrentIndex()
		f.settings.Save()
		f.applyTheme()
	})
	f.themeCombo = themeCombo
	about, _ := walk.NewPushButton(bar) // 关于
	about.SetText("关于")
	about.SetMinMaxSize(walk.Size{Width: 58, Height: 28}, walk.Size{Width: 58, Height: 28})
	about.Clicked().Attach(func() { xuAboutDialog(f) })
}

// buildStatusBar 构建状态栏。
func (f *XuMainForm) buildStatusBar() {
	sb := f.StatusBar()             // 状态栏
	item := walk.NewStatusBarItem() // 一项
	item.SetText("就绪")
	sb.Items().Add(item)
	f.status = item
}

// buildContent 构建主体：左页签 + 中央查看器/胶片条 + 右直方图/曲线/信息。
func (f *XuMainForm) buildContent() error {
	area, _ := walk.NewComposite(f) // 主体
	hbox := walk.NewHBoxLayout()    // 横向
	area.SetLayout(hbox)
	f.mainArea = area
	left, _ := walk.NewComposite(area) // 左侧
	left.SetLayout(walk.NewVBoxLayout())
	left.SetMinMaxSize(walk.Size{Width: 344}, walk.Size{Width: 344})
	f.leftPanel = left
	center, _ := walk.NewComposite(area) // 中央
	vbox := walk.NewVBoxLayout()
	center.SetLayout(vbox)
	f.center = center
	right, _ := walk.NewComposite(area) // 右侧
	right.SetLayout(walk.NewVBoxLayout())
	right.SetMinMaxSize(walk.Size{Width: 310}, walk.Size{Width: 310})
	f.rightPanel = right
	hbox.SetStretchFactor(center, 1) // 中央拉伸
	// 页签
	tabs, _ := walk.NewTabWidget(left) // 左侧页签
	// 让 Windows 页签控件使用多行显示，10 个页签都能直接看到。
	style := win.GetWindowLong(tabs.Handle(), win.GWL_STYLE)
	win.SetWindowLong(tabs.Handle(), win.GWL_STYLE, style|0x0200) // TCS_MULTILINE
	win.SetWindowPos(tabs.Handle(), 0, 0, 0, 0, 0, win.SWP_NOMOVE|win.SWP_NOSIZE|win.SWP_FRAMECHANGED)
	pages := []struct {
		title string
		build func(walk.Container) // 构建函数
	}{
		{"导入", f.buildImportPage},
		{"快速", f.buildQuickPage},
		{"胶片", f.buildFilmPage},
		{"明暗", f.buildTonePage},
		{"颜色", f.buildColorPage},
		{"细节", f.buildDetailPage},
		{"特效", f.buildEffectsPage},
		{"几何", f.buildGeometryPage},
		{"视觉", f.buildCvPage},
		{"预设", f.buildPresetPage},
	}
	for _, p := range pages {
		tp, err := walk.NewTabPage() // 新页
		if err != nil {
			return err
		}
		tp.SetTitle(p.title)
		tp.SetLayout(walk.NewVBoxLayout())
		if err := tabs.Pages().Add(tp); err != nil { // 加入页签
			return err
		}
		sv, err := walk.NewScrollView(tp) // 滚动容器
		if err != nil {
			return err
		}
		if err := sv.SetLayout(walk.NewVBoxLayout()); err != nil {
			return err
		}
		p.build(sv) // 构建内容
		f.pages = append(f.pages, tp)
	}
	// 中央：查看器 + 胶片条
	viewer, err := xuNewViewer(center, walk.RGB(14, 16, 22))
	if err != nil {
		return err
	}
	f.viewer = viewer
	viewer.onPick = f.onPickWhiteBalance
	vbox.SetStretchFactor(viewer, 1)
	viewer.KeyDown().Attach(func(key walk.Key) { f.onKey(key) })
	strip, err := xuNewFilmstrip(center, walk.RGB(20, 24, 32), func(i int) {
		if i >= 0 && i < len(f.files) { // 切换
			f.openIndex(i)
		}
	})
	if err != nil {
		return err
	}
	f.filmstrip = strip
	strip.SetMinMaxSize(walk.Size{Height: 78}, walk.Size{Height: 78})
	strip.KeyDown().Attach(func(key walk.Key) { f.onKey(key) })
	// 右侧：直方图 + 通道按钮 + 曲线 + 信息
	hist, err := xuNewHistogram(right, walk.RGB(22, 26, 34))
	if err != nil {
		return err
	}
	f.histogram = hist
	hist.SetMinMaxSize(walk.Size{Height: 130}, walk.Size{Height: 130})
	chRow, _ := walk.NewComposite(right) // 通道按钮行
	chRow.SetLayout(walk.NewHBoxLayout())
	chRow.SetMinMaxSize(walk.Size{Height: 30}, walk.Size{Height: 30})
	for i, name := range []string{"RGB", "R", "G", "B"} {
		idx := i
		b, _ := walk.NewPushButton(chRow)
		b.SetText(name)
		b.SetMinMaxSize(walk.Size{Width: 62, Height: 24}, walk.Size{Width: 62, Height: 24})
		b.Clicked().Attach(func() { f.curve.SetChannel(idx) })
	}
	curve, err := xuNewCurve(right, walk.RGB(22, 26, 34), f.beforeChange, f.scheduleRender)
	if err != nil {
		return err
	}
	f.curve = curve
	curve.SetCurves(&f.params.Curve)
	curve.SetMinMaxSize(walk.Size{Height: 220}, walk.Size{Height: 220})
	curve.KeyDown().Attach(func(key walk.Key) { f.onKey(key) })
	info, _ := walk.NewLabel(right) // 信息
	info.SetText("尚未打开图片")
	info.SetTextColor(walk.RGB(220, 224, 232))
	f.infoLabel = info
	rvbox := right.Layout().(*walk.BoxLayout)
	rvbox.SetStretchFactor(info, 1)
	return nil
}

// buildMenu 构建菜单：文件/编辑/视图/工具/帮助。
func (f *XuMainForm) buildMenu() {
	menu := f.Menu() // 菜单栏
	sub := func(title string) *walk.Menu {
		m, _ := walk.NewMenu()            // 子菜单
		a, _ := menu.Actions().AddMenu(m) // 加入
		a.SetText(title)
		return m
	}
	item := func(parent *walk.Menu, text string, mod walk.Modifiers, key walk.Key, action func()) {
		a := walk.NewAction() // 动作
		a.SetText(text)
		if mod != 0 || key != 0 { // 快捷键
			a.SetShortcut(walk.Shortcut{Modifiers: mod, Key: key})
		}
		a.Triggered().Attach(action)
		parent.Actions().Add(a)
	}
	file := sub("文件")
	item(file, "打开图片…", walk.ModControl, walk.KeyO, f.openFileDialog)
	item(file, "打开文件夹…", 0, 0, f.openFolderDialog)
	item(file, "从剪贴板粘贴", 0, 0, f.pasteClipboard)
	item(file, "保存", walk.ModControl, walk.KeyS, func() { f.saveImage(false) })
	item(file, "另存为…", 0, 0, func() { f.saveImage(true) })
	item(file, "导出…", walk.ModControl, walk.KeyE, f.quickExport)
	item(file, "批处理…", walk.ModControl, walk.KeyB, f.showBatch)
	item(file, "退出", 0, 0, func() { f.Close() })
	edit := sub("编辑")
	item(edit, "撤销", walk.ModControl, walk.KeyZ, f.undoAction)
	item(edit, "重做", walk.ModControl, walk.KeyY, f.redoAction)
	item(edit, "复制设置", walk.ModAlt|walk.ModControl, walk.KeyC, f.copySettings)
	item(edit, "粘贴设置", walk.ModAlt|walk.ModControl, walk.KeyV, f.pasteSettings)
	item(edit, "重置全部", 0, 0, f.resetAll)
	view := sub("视图")
	item(view, "适应窗口", walk.ModControl, walk.Key0, func() { f.viewer.Fit() })
	item(view, "100%", walk.ModControl, walk.Key1, func() { f.viewer.ActualSize() })
	item(view, "放大", walk.ModControl, walk.KeyOEMPlus, func() { f.viewer.ZoomAt(1.15) })
	item(view, "缩小", walk.ModControl, walk.KeyOEMMinus, func() { f.viewer.ZoomAt(1 / 1.15) })
	item(view, "前后对比", 0, 0, f.toggleCompare)
	item(view, "全屏", 0, walk.KeyF11, f.toggleFullscreen)
	tools := sub("工具")
	item(tools, "自动白平衡", 0, 0, f.autoWhiteBalance)
	item(tools, "自动曝光", 0, 0, f.autoExposure)
	item(tools, "人脸定位", 0, 0, f.detectFace)
	item(tools, "首选项…", walk.ModControl, walk.KeyOEMComma, f.showSettings)
	help := sub("帮助")
	item(help, "快捷键", 0, 0, func() {
		walk.MsgBox(f, "快捷键", "Ctrl+O 打开 / Ctrl+S 保存 / Ctrl+E 导出 / Ctrl+B 批处理\nCtrl+Z 撤销 / Ctrl+Y 重做 / \\ 对比 / W 吸管 / F 人脸\nCtrl+0 适应 / Ctrl+1 100% / Ctrl++ 放大 / Ctrl+- 缩小\n← → 上一张/下一张 / F11 全屏 / Ctrl+, 首选项", walk.MsgBoxIconInformation|walk.MsgBoxOK)
	})
	item(help, "关于", 0, 0, func() { xuAboutDialog(f) })
}

// =============================================================================
// 页面构件
// =============================================================================

// addHeader 加一个分组标题。
func (f *XuMainForm) addHeader(host walk.Container, text string) {
	lab, _ := walk.NewLabel(host) // 标签
	lab.SetText(text)
	lab.SetTextColor(walk.RGB(120, 190, 255))
	font, _ := walk.NewFont("Microsoft YaHei", 10, walk.FontBold) // 粗体
	lab.SetFont(font)
	lab.SetMinMaxSize(walk.Size{Width: 300, Height: 26}, walk.Size{Width: 300, Height: 26})
}

// addActionButton 加一个按钮。
func (f *XuMainForm) addActionButton(host walk.Container, text string, action func()) {
	btn, _ := walk.NewPushButton(host) // 按钮
	btn.SetText(text)
	btn.SetMinMaxSize(walk.Size{Width: 300, Height: 28}, walk.Size{Width: 300, Height: 28})
	btn.Clicked().Attach(action)
}

// formatValue 按小数位格式化。
func xuFormatValue(v float64, dec int) string {
	return fmt.Sprintf("%.*f", dec, v)
}

// addSlider 加一行滑块：标题 + 滑块 + 数值，并登记刷新。
func (f *XuMainForm) addSlider(host walk.Container, title string, min, max, step float64, dec int, get func() float64, set func(float64)) {
	row, _ := walk.NewComposite(host) // 行
	hbox := walk.NewHBoxLayout()
	row.SetLayout(hbox)
	row.SetMinMaxSize(walk.Size{Height: 30}, walk.Size{Height: 30})
	lab, _ := walk.NewLabel(row) // 标题
	lab.SetText(title)
	lab.SetMinMaxSize(walk.Size{Width: 104}, walk.Size{Width: 104})
	sl, _ := walk.NewSlider(row)                 // 滑块
	steps := int(math.Round((max - min) / step)) // 总步数
	if steps < 1 {
		steps = 1
	}
	sl.SetRange(0, steps)
	sl.SetMinMaxSize(walk.Size{Width: 120}, walk.Size{})
	hbox.SetStretchFactor(sl, 1)
	val, _ := walk.NewLabel(row) // 数值
	val.SetMinMaxSize(walk.Size{Width: 56}, walk.Size{Width: 56})
	toTrack := func(v float64) int {
		return xuClampInt(int(math.Round((xuClamp(v, min, max)-min)/step)), 0, steps)
	}
	fromTrack := func(t int) float64 {
		return min + float64(t)*step
	}
	sl.SetValue(toTrack(get()))            // 初值
	val.SetText(xuFormatValue(get(), dec)) // 初值文本
	sl.ValueChanged().Attach(func() {
		if f.applying { // 程序设值
			return
		}
		v := fromTrack(sl.Value())
		val.SetText(xuFormatValue(v, dec))
		f.beforeChange()
		set(v)
		f.scheduleRender()
	})
	f.refreshers = append(f.refreshers, func() {
		v := get()
		sl.SetValue(toTrack(v))
		val.SetText(xuFormatValue(v, dec))
	})
	sl.KeyDown().Attach(func(key walk.Key) { f.onKey(key) })
}

// addCheck 加一行开关。
func (f *XuMainForm) addCheck(host walk.Container, title string, get func() bool, set func(bool)) {
	chk, _ := walk.NewCheckBox(host) // 复选框
	chk.SetText(title)
	chk.SetMinMaxSize(walk.Size{Width: 300, Height: 24}, walk.Size{Width: 300, Height: 24})
	chk.SetChecked(get())
	chk.CheckedChanged().Attach(func() {
		if f.applying {
			return
		}
		f.beforeChange()
		set(chk.Checked())
		f.scheduleRender()
	})
	f.refreshers = append(f.refreshers, func() { chk.SetChecked(get()) })
}

// addCombo 加一行下拉框。
func (f *XuMainForm) addCombo(host walk.Container, title string, items []string, get func() int, set func(int)) {
	row, _ := walk.NewComposite(host) // 行
	hbox := walk.NewHBoxLayout()
	row.SetLayout(hbox)
	row.SetMinMaxSize(walk.Size{Height: 30}, walk.Size{Height: 30})
	lab, _ := walk.NewLabel(row) // 标题
	lab.SetText(title)
	lab.SetMinMaxSize(walk.Size{Width: 104}, walk.Size{Width: 104})
	cb, _ := walk.NewComboBox(row) // 下拉
	cb.SetModel(items)
	cb.SetCurrentIndex(xuClampInt(get(), 0, maxInt(0, len(items)-1)))
	cb.SetMinMaxSize(walk.Size{Width: 170}, walk.Size{})
	hbox.SetStretchFactor(cb, 1)
	cb.CurrentIndexChanged().Attach(func() {
		if f.applying {
			return
		}
		f.beforeChange()
		set(cb.CurrentIndex())
		f.scheduleRender()
	})
	f.refreshers = append(f.refreshers, func() {
		cb.SetCurrentIndex(xuClampInt(get(), 0, maxInt(0, len(items)-1)))
	})
}

// maxInt 返回两个整数的较大者。
func maxInt(a, b int) int {
	if a > b {
		return a
	}
	return b
}

// addTextRow 加一行文本输入（水印文字用）。
func (f *XuMainForm) addTextRow(host walk.Container, title string, get func() string, set func(string)) *walk.LineEdit {
	row, _ := walk.NewComposite(host) // 行
	hbox := walk.NewHBoxLayout()
	row.SetLayout(hbox)
	row.SetMinMaxSize(walk.Size{Height: 30}, walk.Size{Height: 30})
	lab, _ := walk.NewLabel(row)
	lab.SetText(title)
	lab.SetMinMaxSize(walk.Size{Width: 104}, walk.Size{Width: 104})
	edit, _ := walk.NewLineEdit(row)
	edit.SetText(get())
	edit.SetMinMaxSize(walk.Size{Width: 170}, walk.Size{})
	hbox.SetStretchFactor(edit, 1)
	edit.TextChanged().Attach(func() {
		if f.applying {
			return
		}
		f.beforeChange()
		set(edit.Text())
		f.scheduleRender()
	})
	f.refreshers = append(f.refreshers, func() { edit.SetText(get()) })
	return edit
}

// buildImportPage 导入页。
func (f *XuMainForm) buildImportPage(host walk.Container) {
	f.addHeader(host, "文件与导入")
	f.addActionButton(host, "打开图片…", f.openFileDialog)
	f.addActionButton(host, "打开文件夹…", f.openFolderDialog)
	f.addActionButton(host, "从剪贴板粘贴", f.pasteClipboard)
	f.addHeader(host, "最近文件")
	list, _ := walk.NewListBox(host)
	list.SetMinMaxSize(walk.Size{Width: 300, Height: 180}, walk.Size{Width: 300, Height: 180})
	list.SetModel(append([]string{}, f.settings.Recent...))
	list.ItemActivated().Attach(func() {
		idx := list.CurrentIndex()
		if idx >= 0 && idx < len(f.settings.Recent) { // 双击打开
			f.openPath(f.settings.Recent[idx])
		}
	})
	f.recentList = list
	f.addHeader(host, "当前图片信息")
	info, _ := walk.NewLabel(host)
	info.SetMinMaxSize(walk.Size{Width: 300, Height: 130}, walk.Size{Width: 300, Height: 130})
	info.SetText("尚未打开图片")
	f.refreshers = append(f.refreshers, func() {
		if f.source == nil {
			info.SetText("尚未打开图片")
			return
		}
		name := ""
		if f.index >= 0 && f.index < len(f.files) {
			name = filepath.Base(f.files[f.index])
		}
		info.SetText(fmt.Sprintf("文件：%s\n尺寸：%d × %d\n格式：ARGB32\n索引：%d / %d", name, f.source.W, f.source.H, f.index+1, len(f.files)))
	})
}

// buildQuickPage 快速页。
func (f *XuMainForm) buildQuickPage(host walk.Container) {
	f.addHeader(host, "一键工具")
	f.addActionButton(host, "自动白平衡（灰世界）", f.autoWhiteBalance)
	f.addActionButton(host, "自动曝光（中位亮度）", f.autoExposure)
	f.addActionButton(host, "重置全部参数", f.resetAll)
	f.addHeader(host, "基础影调")
	f.addSlider(host, "曝光 EV", -5, 5, 0.01, 2, func() float64 { return f.params.Exposure }, func(v float64) { f.params.Exposure = v })
	f.addSlider(host, "对比度", -100, 100, 1, 0, func() float64 { return f.params.Contrast }, func(v float64) { f.params.Contrast = v })
	f.addSlider(host, "高光", -100, 100, 1, 0, func() float64 { return f.params.Highlights }, func(v float64) { f.params.Highlights = v })
	f.addSlider(host, "阴影", -100, 100, 1, 0, func() float64 { return f.params.Shadows }, func(v float64) { f.params.Shadows = v })
	f.addSlider(host, "白色色阶", -100, 100, 1, 0, func() float64 { return f.params.Whites }, func(v float64) { f.params.Whites = v })
	f.addSlider(host, "黑色色阶", -100, 100, 1, 0, func() float64 { return f.params.Blacks }, func(v float64) { f.params.Blacks = v })
	f.addSlider(host, "亮度", -100, 100, 1, 0, func() float64 { return f.params.Brightness }, func(v float64) { f.params.Brightness = v })
	f.addSlider(host, "伽马", 0.1, 3.0, 0.01, 2, func() float64 { return f.params.Gamma }, func(v float64) { f.params.Gamma = v })
	f.addHeader(host, "颜色与细节")
	f.addSlider(host, "饱和度", -100, 100, 1, 0, func() float64 { return f.params.Saturation }, func(v float64) { f.params.Saturation = v })
	f.addSlider(host, "自然饱和度", -100, 100, 1, 0, func() float64 { return f.params.Vibrance }, func(v float64) { f.params.Vibrance = v })
	f.addSlider(host, "清晰度", -100, 100, 1, 0, func() float64 { return f.params.Clarity }, func(v float64) { f.params.Clarity = v })
	f.addSlider(host, "锐化", 0, 200, 1, 0, func() float64 { return f.params.SharpenAmount }, func(v float64) { f.params.SharpenAmount = v })
	f.addSlider(host, "亮度降噪", 0, 100, 1, 0, func() float64 { return f.params.DenoiseLuma }, func(v float64) { f.params.DenoiseLuma = v })
	f.addCheck(host, "启用暗角", func() bool { return f.params.VignetteEnabled }, func(b bool) { f.params.VignetteEnabled = b })
	f.addSlider(host, "暗角强度", -100, 100, 1, 0, func() float64 { return f.params.VignetteAmount }, func(v float64) { f.params.VignetteAmount = v })
}

// buildFilmPage 胶片页。
func (f *XuMainForm) buildFilmPage(host walk.Container) {
	f.addHeader(host, "胶片与相纸")
	films := xuFilms()
	filmNames := make([]string, len(films))
	for i, p := range films {
		filmNames[i] = p.NameZh
	}
	f.addCombo(host, "胶片", filmNames, func() int {
		for i, p := range films {
			if p.ID == f.params.FilmStock {
				return i
			}
		}
		return 0
	}, func(i int) {
		if i >= 0 && i < len(films) {
			f.params.FilmStock = films[i].ID
		}
	})
	prints := xuPrints()
	printNames := make([]string, len(prints))
	for i, p := range prints {
		printNames[i] = p.NameZh
	}
	f.addCombo(host, "相纸", printNames, func() int {
		for i, p := range prints {
			if p.ID == f.params.PrintStock {
				return i
			}
		}
		return 0
	}, func(i int) {
		if i >= 0 && i < len(prints) {
			f.params.PrintStock = prints[i].ID
		}
	})
	f.addSlider(host, "胶片强度", 0, 1, 0.01, 2, func() float64 { return f.params.FilmStrength }, func(v float64) { f.params.FilmStrength = v })
	f.addSlider(host, "胶片曝光", -3, 3, 0.01, 2, func() float64 { return f.params.FilmExposure }, func(v float64) { f.params.FilmExposure = v })
	f.addSlider(host, "放大曝光", -3, 3, 0.01, 2, func() float64 { return f.params.PrintExposure }, func(v float64) { f.params.PrintExposure = v })
	f.addSlider(host, "黄滤镜", -100, 100, 1, 0, func() float64 { return f.params.PrintY }, func(v float64) { f.params.PrintY = v })
	f.addSlider(host, "洋红滤镜", -100, 100, 1, 0, func() float64 { return f.params.PrintM }, func(v float64) { f.params.PrintM = v })
	f.addSlider(host, "预闪", 0, 100, 1, 0, func() float64 { return f.params.Preflash }, func(v float64) { f.params.Preflash = v })
	f.addCheck(host, "自动测光", func() bool { return f.params.AutoExposure }, func(b bool) { f.params.AutoExposure = b })
	f.addCheck(host, "扩展动态范围 EDR", func() bool { return f.params.EdrEnabled }, func(b bool) { f.params.EdrEnabled = b })
	f.addHeader(host, "颗粒")
	f.addCheck(host, "启用颗粒", func() bool { return f.params.GrainEnabled }, func(b bool) { f.params.GrainEnabled = b })
	f.addSlider(host, "颗粒强度", 0, 100, 1, 0, func() float64 { return f.params.GrainAmount }, func(v float64) { f.params.GrainAmount = v })
	f.addSlider(host, "颗粒大小", 0.5, 4, 0.1, 1, func() float64 { return f.params.GrainSize }, func(v float64) { f.params.GrainSize = v })
	f.addSlider(host, "颗粒粗糙度", 0, 100, 1, 0, func() float64 { return f.params.GrainRoughness }, func(v float64) { f.params.GrainRoughness = v })
	f.addSlider(host, "彩色颗粒", 0, 100, 1, 0, func() float64 { return f.params.GrainColor }, func(v float64) { f.params.GrainColor = v })
	f.addHeader(host, "空间效果")
	f.addCheck(host, "光晕 Halation", func() bool { return f.params.HalationEnabled }, func(b bool) { f.params.HalationEnabled = b })
	f.addSlider(host, "光晕强度", 0, 100, 1, 0, func() float64 { return f.params.HalationAmount }, func(v float64) { f.params.HalationAmount = v })
	f.addSlider(host, "光晕范围", 0.2, 3, 0.05, 2, func() float64 { return f.params.HalationScale }, func(v float64) { f.params.HalationScale = v })
	f.addSlider(host, "高光保护", 0, 10, 0.1, 1, func() float64 { return f.params.HalationProtect }, func(v float64) { f.params.HalationProtect = v })
	f.addCheck(host, "眩光 Glare", func() bool { return f.params.GlareEnabled }, func(b bool) { f.params.GlareEnabled = b })
	f.addSlider(host, "眩光强度", 0, 100, 1, 0, func() float64 { return f.params.GlareAmount }, func(v float64) { f.params.GlareAmount = v })
	f.addSlider(host, "眩光阈值", 0, 100, 1, 0, func() float64 { return f.params.GlareThreshold }, func(v float64) { f.params.GlareThreshold = v })
	f.addCheck(host, "柔光镜 Diffusion", func() bool { return f.params.DiffusionEnabled }, func(b bool) { f.params.DiffusionEnabled = b })
	f.addCombo(host, "柔光类型", []string{"黑柔", "白柔", "珠光"}, func() int { return f.params.DiffusionType }, func(i int) { f.params.DiffusionType = i })
	f.addSlider(host, "柔光强度", 0, 100, 1, 0, func() float64 { return f.params.DiffusionStrength }, func(v float64) { f.params.DiffusionStrength = v })
	f.addCheck(host, "对比遮罩", func() bool { return f.params.ContrastMaskEnabled }, func(b bool) { f.params.ContrastMaskEnabled = b })
	f.addSlider(host, "高光扩展", -100, 100, 1, 0, func() float64 { return f.params.ContrastMaskHighlights }, func(v float64) { f.params.ContrastMaskHighlights = v })
	f.addSlider(host, "阴影压缩", -100, 100, 1, 0, func() float64 { return f.params.ContrastMaskShadows }, func(v float64) { f.params.ContrastMaskShadows = v })
	f.addCheck(host, "场景宽容度", func() bool { return f.params.SceneLatitudeEnabled }, func(b bool) { f.params.SceneLatitudeEnabled = b })
	f.addSlider(host, "高光容纳", 0, 4, 0.1, 1, func() float64 { return f.params.SceneHighRoom }, func(v float64) { f.params.SceneHighRoom = v })
	f.addSlider(host, "阴影容纳", 0, 4, 0.1, 1, func() float64 { return f.params.SceneShadowRoom }, func(v float64) { f.params.SceneShadowRoom = v })
	f.addSlider(host, "过渡柔和", 1, 6, 0.1, 1, func() float64 { return f.params.SceneRolloff }, func(v float64) { f.params.SceneRolloff = v })
	f.addSlider(host, "镜头柔化", 0, 100, 1, 0, func() float64 { return f.params.LensBlur }, func(v float64) { f.params.LensBlur = v })
}

// buildTonePage 明暗页：曲线 + 黑白场。
func (f *XuMainForm) buildTonePage(host walk.Container) {
	f.addHeader(host, "曲线")
	f.addCheck(host, "启用曲线", func() bool { return f.params.Curve.Enabled }, func(b bool) { f.params.Curve.Enabled = b })
	f.addActionButton(host, "曲线复位为线性", func() {
		f.beforeChange()
		f.params.Curve.Reset()
		f.refreshAll()
		f.scheduleRender()
	})
	hint, _ := walk.NewLabel(host)
	hint.SetText("在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。")
	hint.SetTextColor(walk.RGB(150, 170, 190))
	hint.SetMinMaxSize(walk.Size{Width: 300, Height: 56}, walk.Size{Width: 300, Height: 56})
	f.addHeader(host, "黑白场与伽马")
	f.addSlider(host, "输入黑场", 0, 0.5, 0.001, 3, func() float64 { return f.params.BlackPoint }, func(v float64) { f.params.BlackPoint = v })
	f.addSlider(host, "输入白场", 0.5, 1, 0.001, 3, func() float64 { return f.params.WhitePoint }, func(v float64) { f.params.WhitePoint = v })
	f.addSlider(host, "伽马", 0.1, 3.0, 0.01, 2, func() float64 { return f.params.Gamma }, func(v float64) { f.params.Gamma = v })
	f.addSlider(host, "白色色阶", -100, 100, 1, 0, func() float64 { return f.params.Whites }, func(v float64) { f.params.Whites = v })
	f.addSlider(host, "黑色色阶", -100, 100, 1, 0, func() float64 { return f.params.Blacks }, func(v float64) { f.params.Blacks = v })
}

// buildColorPage 颜色页。
func (f *XuMainForm) buildColorPage(host walk.Container) {
	f.addHeader(host, "白平衡")
	f.addCheck(host, "启用白平衡", func() bool { return f.params.WbEnabled }, func(b bool) { f.params.WbEnabled = b })
	f.addSlider(host, "色温 K", 2000, 12000, 10, 0, func() float64 { return f.params.Temperature }, func(v float64) { f.params.Temperature = v })
	f.addSlider(host, "色调", -100, 100, 1, 0, func() float64 { return f.params.Tint }, func(v float64) { f.params.Tint = v })
	f.addSlider(host, "红微调", -100, 100, 1, 0, func() float64 { return f.params.WbShiftR }, func(v float64) { f.params.WbShiftR = v })
	f.addSlider(host, "绿微调", -100, 100, 1, 0, func() float64 { return f.params.WbShiftG }, func(v float64) { f.params.WbShiftG = v })
	f.addSlider(host, "蓝微调", -100, 100, 1, 0, func() float64 { return f.params.WbShiftB }, func(v float64) { f.params.WbShiftB = v })
	f.addActionButton(host, "灰世界自动白平衡", f.autoWhiteBalance)
	f.addHeader(host, "全局颜色")
	f.addSlider(host, "饱和度", -100, 100, 1, 0, func() float64 { return f.params.Saturation }, func(v float64) { f.params.Saturation = v })
	f.addSlider(host, "自然饱和度", -100, 100, 1, 0, func() float64 { return f.params.Vibrance }, func(v float64) { f.params.Vibrance = v })
	f.addSlider(host, "色相偏移", -180, 180, 1, 0, func() float64 { return f.params.HueShift }, func(v float64) { f.params.HueShift = v })
	f.addHeader(host, "HSL 八色区")
	bandNames := []string{"红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"}
	for i := 0; i < 8; i++ {
		band := i
		f.addHeader(host, bandNames[i]+"色区")
		f.addSlider(host, "  色相", -100, 100, 1, 0, func() float64 { return f.params.Hsl[band].Hue }, func(v float64) { f.params.Hsl[band].Hue = v })
		f.addSlider(host, "  饱和", -100, 100, 1, 0, func() float64 { return f.params.Hsl[band].Saturation }, func(v float64) { f.params.Hsl[band].Saturation = v })
		f.addSlider(host, "  明度", -100, 100, 1, 0, func() float64 { return f.params.Hsl[band].Luminance }, func(v float64) { f.params.Hsl[band].Luminance = v })
	}
	f.addHeader(host, "三色调平衡")
	rgbNames := []string{"红", "绿", "蓝"}
	for i := 0; i < 3; i++ {
		ch := i
		f.addSlider(host, "阴影 "+rgbNames[i], -100, 100, 1, 0, func() float64 { return f.params.ColorBalanceShadow[ch] }, func(v float64) { f.params.ColorBalanceShadow[ch] = v })
		f.addSlider(host, "中间调 "+rgbNames[i], -100, 100, 1, 0, func() float64 { return f.params.ColorBalanceMid[ch] }, func(v float64) { f.params.ColorBalanceMid[ch] = v })
		f.addSlider(host, "高光 "+rgbNames[i], -100, 100, 1, 0, func() float64 { return f.params.ColorBalanceHigh[ch] }, func(v float64) { f.params.ColorBalanceHigh[ch] = v })
	}
	f.addHeader(host, "分离色调")
	f.addCheck(host, "启用分离色调", func() bool { return f.params.SplitToneEnabled }, func(b bool) { f.params.SplitToneEnabled = b })
	f.addSlider(host, "阴影色相", 0, 360, 1, 0, func() float64 { return f.params.SplitShadowHue }, func(v float64) { f.params.SplitShadowHue = v })
	f.addSlider(host, "阴影饱和", 0, 100, 1, 0, func() float64 { return f.params.SplitShadowSat }, func(v float64) { f.params.SplitShadowSat = v })
	f.addSlider(host, "高光色相", 0, 360, 1, 0, func() float64 { return f.params.SplitHighlightHue }, func(v float64) { f.params.SplitHighlightHue = v })
	f.addSlider(host, "高光饱和", 0, 100, 1, 0, func() float64 { return f.params.SplitHighlightSat }, func(v float64) { f.params.SplitHighlightSat = v })
	f.addSlider(host, "平衡", -100, 100, 1, 0, func() float64 { return f.params.SplitBalance }, func(v float64) { f.params.SplitBalance = v })
}

// buildDetailPage 细节页。
func (f *XuMainForm) buildDetailPage(host walk.Container) {
	f.addHeader(host, "局部对比与锐化")
	f.addSlider(host, "清晰度", -100, 100, 1, 0, func() float64 { return f.params.Clarity }, func(v float64) { f.params.Clarity = v })
	f.addSlider(host, "纹理", -100, 100, 1, 0, func() float64 { return f.params.Texture }, func(v float64) { f.params.Texture = v })
	f.addSlider(host, "去雾", -100, 100, 1, 0, func() float64 { return f.params.Dehaze }, func(v float64) { f.params.Dehaze = v })
	f.addSlider(host, "锐化强度", 0, 200, 1, 0, func() float64 { return f.params.SharpenAmount }, func(v float64) { f.params.SharpenAmount = v })
	f.addSlider(host, "锐化半径", 0.3, 10, 0.1, 1, func() float64 { return f.params.SharpenRadius }, func(v float64) { f.params.SharpenRadius = v })
	f.addSlider(host, "锐化阈值", 0, 100, 1, 0, func() float64 { return f.params.SharpenThreshold }, func(v float64) { f.params.SharpenThreshold = v })
	f.addHeader(host, "降噪")
	f.addSlider(host, "亮度降噪", 0, 100, 1, 0, func() float64 { return f.params.DenoiseLuma }, func(v float64) { f.params.DenoiseLuma = v })
	f.addSlider(host, "色彩降噪", 0, 100, 1, 0, func() float64 { return f.params.DenoiseChroma }, func(v float64) { f.params.DenoiseChroma = v })
}

// buildEffectsPage 特效页 + 水印。
func (f *XuMainForm) buildEffectsPage(host walk.Container) {
	f.addHeader(host, "内置特效")
	f.addCombo(host, "特效", []string{"无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"},
		func() int { return f.params.EffectType }, func(i int) { f.params.EffectType = i })
	f.addSlider(host, "强度", 0, 100, 1, 0, func() float64 { return f.params.EffectAmount }, func(v float64) { f.params.EffectAmount = v })
	f.addSlider(host, "半径/长度", 0, 64, 0.1, 1, func() float64 { return f.params.EffectRadius }, func(v float64) { f.params.EffectRadius = v })
	f.addSlider(host, "角度", -180, 180, 1, 0, func() float64 { return f.params.EffectAngle }, func(v float64) { f.params.EffectAngle = v })
	f.addSlider(host, "色调分离级数", 2, 32, 1, 0, func() float64 { return float64(f.params.PosterizeLevels) }, func(v float64) { f.params.PosterizeLevels = int(v) })
	f.addSlider(host, "二值化阈值", 0, 255, 1, 0, func() float64 { return float64(f.params.ThresholdValue) }, func(v float64) { f.params.ThresholdValue = int(v) })
	f.addCheck(host, "自适应阈值", func() bool { return f.params.ThresholdAdaptive }, func(b bool) { f.params.ThresholdAdaptive = b })
	f.addCheck(host, "Sobel 叠加到彩图", func() bool { return f.params.SobelOverlay }, func(b bool) { f.params.SobelOverlay = b })
	f.addSlider(host, "像素块大小", 2, 128, 1, 0, func() float64 { return f.params.PixelSize }, func(v float64) { f.params.PixelSize = v })
	f.addSlider(host, "柔光阈值", 0, 100, 1, 0, func() float64 { return f.params.SoftGlowThreshold }, func(v float64) { f.params.SoftGlowThreshold = v })
	f.addActionButton(host, "选择双色调暗部颜色", func() {
		if col, ok := xuColorDialog(f, "双色调暗部", f.params.DuotoneShadow); ok {
			f.beforeChange()
			f.params.DuotoneShadow = col
			f.scheduleRender()
		}
	})
	f.addActionButton(host, "选择双色调亮部颜色", func() {
		if col, ok := xuColorDialog(f, "双色调亮部", f.params.DuotoneHighlight); ok {
			f.beforeChange()
			f.params.DuotoneHighlight = col
			f.scheduleRender()
		}
	})
	f.addHeader(host, "水印")
	f.addCheck(host, "启用水印", func() bool { return f.params.WmEnabled }, func(b bool) { f.params.WmEnabled = b })
	f.addTextRow(host, "水印文字", func() string { return f.params.WmText }, func(s string) { f.params.WmText = s })
	f.addCombo(host, "位置", []string{"左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下"},
		func() int { return f.params.WmPosition }, func(i int) { f.params.WmPosition = i })
	f.addSlider(host, "字号%短边", 1, 20, 0.1, 1, func() float64 { return f.params.WmSize }, func(v float64) { f.params.WmSize = v })
	f.addSlider(host, "不透明度", 0, 100, 1, 0, func() float64 { return f.params.WmOpacity }, func(v float64) { f.params.WmOpacity = v })
	f.addSlider(host, "旋转角度", -90, 90, 1, 0, func() float64 { return f.params.WmRotation }, func(v float64) { f.params.WmRotation = v })
	f.addSlider(host, "边距%", 0, 20, 0.1, 1, func() float64 { return f.params.WmMargin }, func(v float64) { f.params.WmMargin = v })
	f.addCheck(host, "平铺", func() bool { return f.params.WmTile }, func(b bool) { f.params.WmTile = b })
	f.addSlider(host, "图片水印宽度%", 1, 100, 1, 0, func() float64 { return f.params.WmImageScale }, func(v float64) { f.params.WmImageScale = v })
	f.addActionButton(host, "选择图片水印…", func() {
		fd := walk.FileDialog{Title: "选择图片水印", Filter: "图片|*.png;*.jpg;*.jpeg;*.bmp;*.gif"}
		if ok, _ := fd.ShowOpen(f); ok {
			f.beforeChange()
			f.params.WmImagePath = fd.FilePath
			f.scheduleRender()
		}
	})
	f.addActionButton(host, "选择水印颜色", func() {
		if col, ok := xuColorDialog(f, "水印颜色", f.params.WmColor); ok {
			f.beforeChange()
			f.params.WmColor = col
			f.scheduleRender()
		}
	})
}

// buildGeometryPage 几何页。
func (f *XuMainForm) buildGeometryPage(host walk.Container) {
	f.addHeader(host, "旋转与翻转")
	f.addActionButton(host, "向左旋转 90°", func() {
		f.beforeChange()
		f.params.QuarterTurns = (f.params.QuarterTurns + 3) % 4
		f.refreshAll()
		f.scheduleRender()
	})
	f.addActionButton(host, "向右旋转 90°", func() {
		f.beforeChange()
		f.params.QuarterTurns = (f.params.QuarterTurns + 1) % 4
		f.refreshAll()
		f.scheduleRender()
	})
	f.addSlider(host, "任意角度校正", -45, 45, 0.1, 1, func() float64 { return f.params.Straighten }, func(v float64) { f.params.Straighten = v })
	f.addCheck(host, "水平翻转", func() bool { return f.params.FlipH }, func(b bool) { f.params.FlipH = b })
	f.addCheck(host, "垂直翻转", func() bool { return f.params.FlipV }, func(b bool) { f.params.FlipV = b })
	f.addHeader(host, "裁剪（归一化坐标）")
	f.addCheck(host, "启用裁剪", func() bool { return f.params.CropEnabled }, func(b bool) { f.params.CropEnabled = b })
	f.addSlider(host, "左边界", 0, 0.99, 0.001, 3, func() float64 { return f.params.CropX }, func(v float64) { f.params.CropX = v })
	f.addSlider(host, "上边界", 0, 0.99, 0.001, 3, func() float64 { return f.params.CropY }, func(v float64) { f.params.CropY = v })
	f.addSlider(host, "宽度", 0.01, 1, 0.001, 3, func() float64 { return f.params.CropW }, func(v float64) { f.params.CropW = v })
	f.addSlider(host, "高度", 0.01, 1, 0.001, 3, func() float64 { return f.params.CropH }, func(v float64) { f.params.CropH = v })
	f.addHeader(host, "缩放与色彩空间")
	f.addCheck(host, "启用输出缩放", func() bool { return f.params.ResizeEnabled }, func(b bool) { f.params.ResizeEnabled = b })
	f.addSlider(host, "目标宽度", 0, 8000, 1, 0, func() float64 { return float64(f.params.ResizeWidth) }, func(v float64) { f.params.ResizeWidth = int(v) })
	f.addSlider(host, "目标高度", 0, 8000, 1, 0, func() float64 { return float64(f.params.ResizeHeight) }, func(v float64) { f.params.ResizeHeight = int(v) })
	f.addCheck(host, "保持宽高比", func() bool { return f.params.ResizeKeepAspect }, func(b bool) { f.params.ResizeKeepAspect = b })
	spaces := []string{"sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"}
	f.addCombo(host, "输出色彩空间", spaces, func() int {
		for i, s := range spaces {
			if s == f.params.ColorSpace {
				return i
			}
		}
		return 0
	}, func(i int) {
		if i >= 0 && i < len(spaces) {
			f.params.ColorSpace = spaces[i]
		}
	})
}

// buildCvPage 视觉工具页。
func (f *XuMainForm) buildCvPage(host walk.Container) {
	f.addHeader(host, "计算机视觉工具")
	f.addCheck(host, "启用 CV 工具链", func() bool { return f.params.CvEnabled }, func(b bool) { f.params.CvEnabled = b })
	f.addCheck(host, "先灰度化", func() bool { return f.params.CvUseGray }, func(b bool) { f.params.CvUseGray = b })
	f.addSlider(host, "灰度权重 R", 0, 10, 1, 0, func() float64 { return float64(f.params.GrayWeightR) }, func(v float64) { f.params.GrayWeightR = int(v) })
	f.addSlider(host, "灰度权重 G", 0, 10, 1, 0, func() float64 { return float64(f.params.GrayWeightG) }, func(v float64) { f.params.GrayWeightG = int(v) })
	f.addSlider(host, "灰度权重 B", 0, 10, 1, 0, func() float64 { return float64(f.params.GrayWeightB) }, func(v float64) { f.params.GrayWeightB = int(v) })
	f.addSlider(host, "均值滤波半径", 0, 20, 1, 0, func() float64 { return float64(f.params.MeanRadius) }, func(v float64) { f.params.MeanRadius = int(v) })
	f.addSlider(host, "CV 伽马", 0.1, 3, 0.01, 2, func() float64 { return f.params.CvGamma }, func(v float64) { f.params.CvGamma = v })
	f.addCombo(host, "函数变换", []string{"对数变换", "反色", "分段线性拉伸", "色调分离", "伪彩色"},
		func() int { return f.params.CvToneFunction }, func(i int) { f.params.CvToneFunction = i })
	f.addSlider(host, "函数参数", 0, 100, 1, 0, func() float64 { return float64(f.params.CvToneParam) }, func(v float64) { f.params.CvToneParam = int(v) })
	f.addCheck(host, "人脸定位", func() bool { return f.params.FaceDetectEnabled }, func(b bool) { f.params.FaceDetectEnabled = b })
	f.addCheck(host, "人脸区域柔化提亮", func() bool { return f.params.FaceEnhance }, func(b bool) { f.params.FaceEnhance = b })
	f.addActionButton(host, "立即检测人脸", f.detectFace)
	hint, _ := walk.NewLabel(host)
	hint.SetText("人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。")
	hint.SetTextColor(walk.RGB(150, 170, 190))
	hint.SetMinMaxSize(walk.Size{Width: 300, Height: 56}, walk.Size{Width: 300, Height: 56})
}

// buildPresetPage 预设页。
func (f *XuMainForm) buildPresetPage(host walk.Container) {
	f.addHeader(host, "预设")
	list, _ := walk.NewListBox(host)
	list.SetMinMaxSize(walk.Size{Width: 300, Height: 200}, walk.Size{Width: 300, Height: 200})
	list.SetModel(xuPresetNames())
	if len(xuPresetNames()) > 0 {
		list.SetCurrentIndex(0)
	}
	f.presetList = list
	f.addActionButton(host, "套用所选预设", func() {
		idx := list.CurrentIndex()
		names := xuPresetNames()
		if idx < 0 || idx >= len(names) {
			return
		}
		f.applyPresetByName(names[idx])
	})
	f.addActionButton(host, "保存当前为预设…", f.savePresetDialog)
	f.addActionButton(host, "删除所选预设", f.deletePreset)
	f.addActionButton(host, "导入预设文件…", f.importPreset)
	f.addActionButton(host, "导出所选预设…", f.exportPreset)
	f.addHeader(host, "编辑")
	f.addActionButton(host, "复制设置", f.copySettings)
	f.addActionButton(host, "粘贴设置", f.pasteSettings)
	f.addActionButton(host, "重置全部", f.resetAll)
}

// =============================================================================
// 主题与刷新
// =============================================================================

// brush 创建画刷并保存引用，避免被 GC 或被误释放。
func (f *XuMainForm) brush(col walk.Color) *walk.SolidColorBrush {
	b, err := walk.NewSolidColorBrush(col)
	if err != nil {
		return nil
	}
	f.brushes = append(f.brushes, b)
	return b
}

// applyTheme 应用主题（背景/面板/文字 + 深色标题栏）。
func (f *XuMainForm) applyTheme() {
	t := xuClampInt(f.settings.Theme, 0, 7)
	back := xuThemeBack[t]
	panel := xuThemePanel[t]
	text := xuThemeText[t]
	if br := f.brush(back); br != nil {
		f.SetBackground(br)
		if f.center != nil {
			f.center.SetBackground(br)
		}
	}
	if br := f.brush(panel); br != nil {
		if f.topBar != nil {
			f.topBar.SetBackground(br)
		}
		if f.leftPanel != nil {
			f.leftPanel.SetBackground(br)
		}
		if f.rightPanel != nil {
			f.rightPanel.SetBackground(br)
		}
		for _, p := range f.pages {
			p.SetBackground(br)
		}
	}
	if f.status != nil {
		f.status.SetText(f.status.Text())
	}
	if f.infoLabel != nil {
		f.infoLabel.SetTextColor(text)
	}
	histBg := walk.RGB(22, 26, 34)
	if t == 5 { // 极简纯白
		histBg = walk.RGB(245, 246, 250)
	}
	if f.histogram != nil {
		f.histogram.SetColors(histBg)
	}
	if f.curve != nil {
		f.curve.SetColors(histBg)
	}
	if f.filmstrip != nil {
		f.filmstrip.SetColors(walk.RGB(20, 24, 32))
	}
	if f.viewer != nil {
		f.viewer.bg = walk.RGB(14, 16, 22)
		f.viewer.Invalidate()
	}
	dark := t == 1 || t == 4 || t == 6 || t == 7
	f.tryDarkTitleBar(dark)
}

// tryDarkTitleBar 调用 DWM 让标题栏变暗（Win10/11 支持）。
func (f *XuMainForm) tryDarkTitleBar(dark bool) {
	dll := syscall.NewLazyDLL("dwmapi.dll")
	proc := dll.NewProc("DwmSetWindowAttribute")
	v := int32(0)
	if dark {
		v = 1
	}
	// DWMWA_USE_IMMERSIVE_DARK_MODE = 20（19 为旧版）
	_, _, _ = proc.Call(uintptr(f.Handle()), uintptr(20), uintptr(unsafe.Pointer(&v)), unsafe.Sizeof(v))
	_, _, _ = proc.Call(uintptr(f.Handle()), uintptr(19), uintptr(unsafe.Pointer(&v)), unsafe.Sizeof(v))
}

// refreshAll 刷新所有控件显示值（抑制回调）。
func (f *XuMainForm) refreshAll() {
	f.applying = true
	for _, fn := range f.refreshers {
		fn()
	}
	f.applying = false
	if f.curve != nil {
		f.curve.SetCurves(&f.params.Curve)
	}
}

// fitViewerSoon 延迟到布局完成后再适应窗口，否则刚打开时控件尺寸还是 0。
func (f *XuMainForm) fitViewerSoon() {
	time.AfterFunc(220*time.Millisecond, func() {
		f.Synchronize(func() { f.viewer.Fit() })
	})
}

// updateInfo 更新右侧与导入页信息。
func (f *XuMainForm) updateInfo() {
	if f.infoLabel == nil {
		return
	}
	if f.source == nil {
		f.infoLabel.SetText("未打开图片")
		return
	}
	avg := xuAverageColor(f.preview)
	name := ""
	if f.index >= 0 && f.index < len(f.files) {
		name = filepath.Base(f.files[f.index])
	}
	film := "无"
	if p := xuFindFilm(f.params.FilmStock); p != nil {
		film = p.NameZh
	}
	paper := "无"
	if p := xuFindPrint(f.params.PrintStock); p != nil {
		paper = p.NameZh
	}
	face := "未检测"
	if !f.faceRect.Empty() {
		face = f.faceRect.String()
	}
	f.infoLabel.SetText(fmt.Sprintf("文件：%s\n尺寸：%d × %d\n预览：%d × %d\n平均色：R%d G%d B%d\n胶片：%s\n相纸：%s\n人脸：%s",
		name, f.source.W, f.source.H, f.preview.W, f.preview.H, xuR(avg), xuG(avg), xuB(avg), film, paper, face))
}

// =============================================================================
// 参数、撤销、渲染
// =============================================================================

// beforeChange 改动前调用：按 500ms 合并规则压入撤销栈。
func (f *XuMainForm) beforeChange() {
	if f.applying {
		return
	}
	now := time.Now()
	if now.Sub(f.lastUndo) > 500*time.Millisecond { // 合并窗口
		f.undo = append(f.undo, f.params.Clone()) // 入栈
		max := f.settings.UndoLevels
		if max < 5 {
			max = 60
		}
		if len(f.undo) > max { // 限制层数
			f.undo = f.undo[len(f.undo)-max:]
		}
		f.redo = nil // 新改动清空重做
		f.lastUndo = now
	}
}

// undoAction 撤销。
func (f *XuMainForm) undoAction() {
	if len(f.undo) == 0 {
		f.setStatus("没有可撤销的操作")
		return
	}
	f.redo = append(f.redo, f.params.Clone()) // 当前进重做
	p := f.undo[len(f.undo)-1]                // 取上一个
	f.undo = f.undo[:len(f.undo)-1]
	f.applyParams(p)
	f.lastUndo = time.Time{}
	f.setStatus("已撤销")
}

// redoAction 重做。
func (f *XuMainForm) redoAction() {
	if len(f.redo) == 0 {
		f.setStatus("没有可重做的操作")
		return
	}
	f.undo = append(f.undo, f.params.Clone())
	p := f.redo[len(f.redo)-1]
	f.redo = f.redo[:len(f.redo)-1]
	f.applyParams(p)
	f.lastUndo = time.Time{}
	f.setStatus("已重做")
}

// applyParams 应用一整份参数（不记录撤销）。
func (f *XuMainForm) applyParams(p *XuParams) {
	f.applying = true
	f.params = p.Clone()
	f.refreshAll()
	f.applying = false
	f.scheduleRender()
	f.updateInfo()
}

// resetAll 重置全部参数。
func (f *XuMainForm) resetAll() {
	f.beforeChange()
	f.params.Reset()
	f.refreshAll()
	f.scheduleRender()
	f.updateInfo()
	f.setStatus("已重置全部参数")
}

// setStatus 设置状态栏文本。
func (f *XuMainForm) setStatus(text string) {
	if f.status != nil {
		f.status.SetText(text)
	}
}

// scheduleRender 安排渲染（防抖 110ms，代号丢弃过期结果）。
func (f *XuMainForm) scheduleRender() {
	seq := atomic.AddInt64(&f.renderSeq, 1)
	time.AfterFunc(110*time.Millisecond, func() {
		if atomic.LoadInt64(&f.renderSeq) != seq { // 过期
			return
		}
		f.renderNow(seq)
	})
}

// renderNow 后台渲染预览，完成后回到 UI 线程刷新。
func (f *XuMainForm) renderNow(seq int64) {
	if f.preview == nil {
		return
	}
	snapshot := f.params.Clone() // UI 线程克隆，避免数据竞争
	src := f.preview
	go func() {
		res := xuRenderPipeline(src, snapshot, true) // 渲染
		f.Synchronize(func() {
			if atomic.LoadInt64(&f.renderSeq) != seq { // 过期结果
				return
			}
			f.viewer.SetImage(res.Image, f.preview)
			f.histogram.SetData(xuHistogram(res.Image))
			f.faceRect = res.Face
			f.setStatus(fmt.Sprintf("渲染 %.0f ms · 预览 %d×%d · 线程 %d", res.ElapsedMs, res.Image.W, res.Image.H, walkThreads()))
			f.updateInfo()
		})
	}()
}

// walkThreads 返回当前逻辑线程数（只用于状态显示）。
func walkThreads() int {
	return xuClampInt(runtime.NumCPU(), 1, 999)
}

// =============================================================================
// 文件操作
// =============================================================================

// openFileDialog 弹出打开文件对话框。
func (f *XuMainForm) openFileDialog() {
	fd := walk.FileDialog{Title: "打开图片", Filter: "图片|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif;*.ico;*.webp;*.arw;*.nef;*.dng;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef|所有文件|*.*"}
	if ok, _ := fd.ShowOpenMultiple(f); ok {
		f.openFiles(fd.FilePaths)
	}
}

// openFolderDialog 打开文件夹里所有图片。
func (f *XuMainForm) openFolderDialog() {
	fd := walk.FileDialog{Title: "打开文件夹"}
	if ok, _ := fd.ShowBrowseFolder(f); ok {
		entries, err := os.ReadDir(fd.FilePath)
		if err != nil {
			return
		}
		var files []string
		for _, e := range entries {
			if !e.IsDir() && xuIsImagePath(e.Name()) {
				files = append(files, filepath.Join(fd.FilePath, e.Name()))
			}
		}
		f.openFiles(files)
	}
}

// openFiles 打开一组文件。
func (f *XuMainForm) openFiles(paths []string) {
	for _, p := range paths {
		if !xuIsImagePath(p) {
			continue
		}
		exists := false
		for _, old := range f.files {
			if old == p {
				exists = true
				break
			}
		}
		if !exists {
			f.files = append(f.files, p)
		}
		f.addRecent(p)
	}
	f.refreshFilmstrip()
	if len(f.files) > 0 && f.source == nil {
		f.openIndex(0)
	}
}

// openPath 打开指定路径（加入列表）。
func (f *XuMainForm) openPath(path string) {
	idx := -1
	for i, p := range f.files {
		if p == path {
			idx = i
		}
	}
	if idx < 0 {
		f.files = append(f.files, path)
		f.addRecent(path)
		idx = len(f.files) - 1
	}
	f.openIndex(idx)
}

// openIndex 打开列表中的第 index 张。
func (f *XuMainForm) openIndex(index int) {
	if index < 0 || index >= len(f.files) {
		return
	}
	f.setStatus("正在读取 " + filepath.Base(f.files[index]) + " …")
	src, err := xuLoadBitmap(f.files[index])
	if err != nil {
		walk.MsgBox(f, "打开失败", "打开失败："+err.Error()+"\n\n提示：若为 RAW 文件，程序会尝试提取内嵌 JPEG 预览；失败则请先导出为 DNG/TIFF。", walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.source = src
	f.preview = src.FitPreview(f.settings.PreviewEdge)
	f.index = index
	f.viewer.SetImage(f.preview, f.preview)
	f.fitViewerSoon()
	f.setStatus(fmt.Sprintf("已打开 %s（%d×%d）", filepath.Base(f.files[index]), src.W, src.H))
	f.refreshFilmstrip()
	f.refreshAll()
	f.histogram.SetData(xuHistogram(f.preview))
	f.updateInfo()
	f.scheduleRender()
}

// addRecent 加入最近文件。
func (f *XuMainForm) addRecent(path string) {
	recent := []string{path}
	for _, r := range f.settings.Recent {
		if r != path {
			recent = append(recent, r)
		}
	}
	if len(recent) > 12 {
		recent = recent[:12]
	}
	f.settings.Recent = recent
	f.settings.Save()
	if f.recentList != nil {
		f.recentList.SetModel(append([]string{}, recent...))
	}
}

// refreshFilmstrip 刷新胶片条缩略图。
func (f *XuMainForm) refreshFilmstrip() {
	for len(f.thumbs) < len(f.files) { // 补齐缩略图
		p := f.files[len(f.thumbs)]
		if b, err := xuLoadBitmap(p); err == nil {
			f.thumbs = append(f.thumbs, b.FitPreview(140))
		} else {
			f.thumbs = append(f.thumbs, xuNewBitmap(10, 10))
		}
	}
	f.filmstrip.SetItems(f.thumbs, f.files, f.index)
}

// pasteClipboard 从剪贴板读取图片。
func (f *XuMainForm) pasteClipboard() {
	img := xuClipboardImage()
	if img == nil {
		walk.MsgBox(f, "粘贴", "剪贴板里没有图片。", walk.MsgBoxIconInformation|walk.MsgBoxOK)
		return
	}
	f.source = img
	f.preview = img.FitPreview(f.settings.PreviewEdge)
	f.files = append(f.files, "clipboard.png")
	f.thumbs = append(f.thumbs, f.preview.FitPreview(140))
	f.index = len(f.files) - 1
	f.viewer.SetImage(f.preview, f.preview)
	f.fitViewerSoon()
	f.refreshFilmstrip()
	f.refreshAll()
	f.updateInfo()
	f.scheduleRender()
}

// =============================================================================
// 导出与批处理
// =============================================================================

// saveImage 保存（false=按约定命名，true=另存为）。
func (f *XuMainForm) saveImage(saveAs bool) {
	if f.source == nil {
		walk.MsgBox(f, "保存", "请先打开图片。", walk.MsgBoxIconInformation|walk.MsgBoxOK)
		return
	}
	var path string
	current := ""
	if f.index >= 0 && f.index < len(f.files) {
		current = f.files[f.index]
	}
	if saveAs || current == "clipboard.png" || current == "" {
		fd := walk.FileDialog{Title: "保存", Filter: "JPEG|*.jpg|PNG|*.png|BMP|*.bmp|TIFF|*.tif", FilePath: current}
		if ok, _ := fd.ShowSave(f); !ok {
			return
		}
		path = fd.FilePath
	} else {
		ext := filepath.Ext(current)
		base := strings.TrimSuffix(current, ext)
		path = base + "_xu" + ext
	}
	full := xuRenderPipeline(f.source, f.params.Clone(), false).Image // 全尺寸
	ext := strings.ToLower(strings.TrimPrefix(filepath.Ext(path), "."))
	var err error
	if ext == "tif" || ext == "tiff" {
		err = xuSaveTIFF16(full, path)
	} else {
		err = xuSaveBitmap(full, path, ext, f.params.ExportQuality)
	}
	if err != nil {
		walk.MsgBox(f, "保存", "保存失败："+err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.setStatus("已保存 " + path)
	xuLogLine("保存 " + path)
}

// quickExport 导出对话框 → 全尺寸渲染 → 保存（含 LUT）。
func (f *XuMainForm) quickExport() {
	if f.source == nil {
		walk.MsgBox(f, "导出", "请先打开图片。", walk.MsgBoxIconInformation|walk.MsgBoxOK)
		return
	}
	dir := f.settings.ExportDir
	if strings.TrimSpace(dir) == "" {
		dir, _ = os.UserHomeDir()
	}
	current := "image.jpg"
	if f.index >= 0 && f.index < len(f.files) {
		current = f.files[f.index]
	}
	opts, ok := xuExportDialog(f, f.params, current, dir)
	if !ok {
		return
	}
	snapshot := f.params.Clone()
	if opts.Resize {
		snapshot.ResizeEnabled = true
		snapshot.ResizeWidth = opts.Width
		snapshot.ResizeHeight = opts.Height
		snapshot.ResizeKeepAspect = opts.KeepAspect
	}
	f.setStatus("正在全尺寸渲染…")
	full := xuRenderPipeline(f.source, snapshot, false).Image
	var err error
	if opts.SixteenBit || opts.Format == "tif" {
		err = xuSaveTIFF16(full, opts.Path)
	} else {
		err = xuSaveBitmap(full, opts.Path, opts.Format, opts.Quality)
	}
	if err != nil {
		walk.MsgBox(f, "导出", "导出失败："+err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.settings.ExportDir = filepath.Dir(opts.Path)
	f.settings.Save()
	msg := "导出完成：\n" + opts.Path
	if opts.ExportLut {
		if err := xuExportCubeLut(snapshot, opts.LutPath, 33); err != nil {
			walk.MsgBox(f, "导出", "LUT 导出失败："+err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		} else {
			msg += "\nLUT：" + opts.LutPath
		}
	}
	f.setStatus("已导出 " + opts.Path)
	xuLogLine("导出 " + opts.Path)
	walk.MsgBox(f, "导出", msg, walk.MsgBoxIconInformation|walk.MsgBoxOK)
}

// showBatch 打开批量对话框。
func (f *XuMainForm) showBatch() {
	dir := f.settings.ExportDir
	if strings.TrimSpace(dir) == "" {
		dir, _ = os.UserHomeDir()
	}
	xuBatchDialog(f, f.params, dir)
}

// =============================================================================
// 工具
// =============================================================================

// autoWhiteBalance 灰世界自动白平衡：把三通道增益折算成 shift。
func (f *XuMainForm) autoWhiteBalance() {
	if f.preview == nil {
		walk.MsgBox(f, "自动白平衡", "请先打开图片。", walk.MsgBoxIconInformation|walk.MsgBoxOK)
		return
	}
	gr, gg, gb := xuEstimateGrayWorld(f.preview)
	f.beforeChange()
	f.params.WbEnabled = true
	f.params.WbShiftR = xuClamp(math.Log(gr)*100.0, -100, 100)
	f.params.WbShiftG = xuClamp(math.Log(gg)*100.0, -100, 100)
	f.params.WbShiftB = xuClamp(math.Log(gb)*100.0, -100, 100)
	f.refreshAll()
	f.scheduleRender()
	f.setStatus(fmt.Sprintf("自动白平衡：增益 R%.2f G%.2f B%.2f", gr, gg, gb))
}

// autoExposure 自动曝光：按中位亮度给 EV。
func (f *XuMainForm) autoExposure() {
	if f.preview == nil {
		walk.MsgBox(f, "自动曝光", "请先打开图片。", walk.MsgBoxIconInformation|walk.MsgBoxOK)
		return
	}
	ev := xuEstimateAutoExposureEv(f.preview)
	f.beforeChange()
	f.params.Exposure = xuClamp(f.params.Exposure+ev, -5, 5)
	f.refreshAll()
	f.scheduleRender()
	f.setStatus(fmt.Sprintf("自动曝光：%.2f EV", ev))
}

// onPickWhiteBalance 吸管取白平衡。
func (f *XuMainForm) onPickWhiteBalance(u, v float64, r, g, b int) {
	if r+g+b < 30 {
		f.setStatus("取样过暗，换一个中性区域")
		return
	}
	target := float64(r+g+b) / 3.0
	f.beforeChange()
	f.params.WbEnabled = true
	f.params.WbShiftR = xuClamp(math.Log(math.Max(1, target)/math.Max(1, float64(r)))*100, -100, 100)
	f.params.WbShiftG = xuClamp(math.Log(math.Max(1, target)/math.Max(1, float64(g)))*100, -100, 100)
	f.params.WbShiftB = xuClamp(math.Log(math.Max(1, target)/math.Max(1, float64(b)))*100, -100, 100)
	f.refreshAll()
	f.scheduleRender()
	f.setStatus(fmt.Sprintf("吸管白平衡：取样 RGB(%d,%d,%d)", r, g, b))
}

// detectFace 人脸定位并显示区域。
func (f *XuMainForm) detectFace() {
	if f.preview == nil {
		walk.MsgBox(f, "人脸定位", "请先打开图片。", walk.MsgBoxIconInformation|walk.MsgBoxOK)
		return
	}
	rect := xuDetectLargestFace(f.preview)
	f.faceRect = rect
	f.updateInfo()
	if rect.Empty() {
		f.setStatus("未检测到可信人脸区域")
		walk.MsgBox(f, "人脸定位", "未检测到可信人脸。\n可尝试先提高对比度或换一张人像。", walk.MsgBoxIconInformation|walk.MsgBoxOK)
	} else {
		f.setStatus("人脸区域：" + rect.String())
		walk.MsgBox(f, "人脸定位", "检测到人脸区域：\n"+rect.String(), walk.MsgBoxIconInformation|walk.MsgBoxOK)
	}
}

// toggleCompare 前后对比开关。
func (f *XuMainForm) toggleCompare() {
	f.compare = !f.compare
	f.viewer.SetCompare(f.compare)
	if f.compare {
		f.setStatus("对比模式：左原图 / 右效果")
	} else {
		f.setStatus("普通模式")
	}
}

// togglePick 吸管模式开关。
func (f *XuMainForm) togglePick() {
	f.pickMode = !f.pickMode
	f.viewer.SetPick(f.pickMode)
	if f.pickMode {
		f.setStatus("吸管模式：点击画面中性灰区域")
	} else {
		f.setStatus("普通模式")
	}
}

// toggleFullscreen 全屏切换。
func (f *XuMainForm) toggleFullscreen() {
	if f.Fullscreen() {
		f.SetFullscreen(false)
	} else {
		f.SetFullscreen(true)
	}
}

// copySettings 复制当前参数。
func (f *XuMainForm) copySettings() {
	f.clipParams = f.params.Clone()
	f.setStatus("已复制当前设置")
}

// pasteSettings 粘贴设置。
func (f *XuMainForm) pasteSettings() {
	if f.clipParams == nil {
		f.setStatus("剪贴板里没有设置")
		return
	}
	f.beforeChange()
	f.params.CopyFrom(f.clipParams)
	f.refreshAll()
	f.scheduleRender()
	f.updateInfo()
	f.setStatus("已粘贴设置")
}

// showSettings 打开首选项。
func (f *XuMainForm) showSettings() {
	if xuSettingsDialog(f, f.settings) {
		f.settings.Save()
		f.applyTheme()
		if f.source != nil {
			f.preview = f.source.FitPreview(f.settings.PreviewEdge)
			f.viewer.SetImage(f.preview, f.preview)
			f.scheduleRender()
		}
		f.setStatus("设置已保存")
	}
}

// =============================================================================
// 预设
// =============================================================================

// refreshPresetList 刷新预设列表。
func (f *XuMainForm) refreshPresetList() {
	if f.presetList == nil {
		return
	}
	f.presetList.SetModel(xuPresetNames())
	if f.presetList.CurrentIndex() < 0 {
		f.presetList.SetCurrentIndex(0)
	}
}

// applyPresetByName 套用预设。
func (f *XuMainForm) applyPresetByName(name string) {
	p := xuPresetByName(name)
	if p == nil {
		walk.MsgBox(f, "预设", "找不到预设："+name, walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.beforeChange()
	p.WmEnabled = f.params.WmEnabled // 保留水印设置
	p.WmText = f.params.WmText
	f.params = p
	f.refreshAll()
	f.scheduleRender()
	f.updateInfo()
	f.setStatus("已套用预设：" + name)
}

// savePresetDialog 保存当前为预设。
func (f *XuMainForm) savePresetDialog() {
	name, ok := xuPromptDialog(f, "保存预设", "请输入预设名称：", "我的预设")
	if !ok || strings.TrimSpace(name) == "" {
		return
	}
	if err := xuSavePreset(name, f.params); err != nil {
		walk.MsgBox(f, "预设", "保存失败："+err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.refreshPresetList()
	f.setStatus("已保存预设：" + name)
}

// deletePreset 删除所选预设。
func (f *XuMainForm) deletePreset() {
	if f.presetList == nil {
		return
	}
	idx := f.presetList.CurrentIndex()
	names := xuPresetNames()
	if idx < 0 || idx >= len(names) {
		return
	}
	name := names[idx]
	if walk.MsgBox(f, "删除预设", "确定删除预设“"+name+"”？", walk.MsgBoxIconQuestion|walk.MsgBoxYesNo) != walk.DlgCmdYes {
		return
	}
	if err := xuDeletePreset(name); err != nil {
		walk.MsgBox(f, "删除预设", err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.refreshPresetList()
	f.setStatus("已删除预设：" + name)
}

// importPreset 导入预设文件。
func (f *XuMainForm) importPreset() {
	fd := walk.FileDialog{Title: "导入预设", Filter: "预设 JSON|*.json"}
	if ok, _ := fd.ShowOpen(f); !ok {
		return
	}
	name, p, err := xuImportPreset(fd.FilePath)
	if err != nil {
		walk.MsgBox(f, "预设", "导入失败："+err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	if strings.TrimSpace(name) == "" {
		name = "导入预设"
	}
	if err := xuSavePreset(name, p); err != nil {
		walk.MsgBox(f, "预设", "导入后保存失败："+err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.refreshPresetList()
	f.setStatus("已导入预设：" + name)
}

// exportPreset 导出所选预设。
func (f *XuMainForm) exportPreset() {
	if f.presetList == nil {
		return
	}
	idx := f.presetList.CurrentIndex()
	names := xuPresetNames()
	if idx < 0 || idx >= len(names) {
		return
	}
	name := names[idx]
	p := xuPresetByName(name)
	if p == nil {
		return
	}
	fd := walk.FileDialog{Title: "导出预设", Filter: "预设 JSON|*.json", FilePath: name + ".json"}
	if ok, _ := fd.ShowSave(f); !ok {
		return
	}
	if err := xuExportPreset(name, p, fd.FilePath); err != nil {
		walk.MsgBox(f, "预设", "导出失败："+err.Error(), walk.MsgBoxIconWarning|walk.MsgBoxOK)
		return
	}
	f.setStatus("已导出预设：" + fd.FilePath)
}

// =============================================================================
// 快捷键
// =============================================================================

// onKey 处理无修饰键的快捷键（W 吸管、F 人脸、方向键、F11、反斜杠对比）。
func (f *XuMainForm) onKey(key walk.Key) {
	switch key {
	case walk.KeyW: // 吸管
		f.togglePick()
	case walk.KeyF: // 人脸
		f.detectFace()
	case walk.KeyLeft: // 上一张
		if f.index > 0 {
			f.openIndex(f.index - 1)
		}
	case walk.KeyRight: // 下一张
		if f.index >= 0 && f.index < len(f.files)-1 {
			f.openIndex(f.index + 1)
		}
	case walk.KeyF11: // 全屏
		f.toggleFullscreen()
	case walk.Key(0xDC): // 反斜杠
		f.toggleCompare()
	}
}
