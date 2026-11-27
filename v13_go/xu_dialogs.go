// =============================================================================
// xu_dialogs.go —— 对话框：关于、首选项、导出、批处理、颜色、输入框（Go 版）
// 作者：徐某
// 说明：walk 没有现成的颜色对话框和输入框，徐某用 Dialog 亲手拼；
//       导出对话框承载格式/质量/尺寸/16 位/LUT；批量对话框逐张执行并报进度。
//       所有对话框都用暗房配色，和主窗口保持一致的“徐某审美”。
// =============================================================================
package main // 主包

import (
	"fmt"           // 格式化
	"os"            // 目录
	"path/filepath" // 路径
	"strings"       // 字符串
	"sync"          // 并发保护

	"github.com/lxn/walk" // GUI
)

// xuDialogBg 是对话框统一背景色。
var xuDialogBg = walk.RGB(26, 30, 38)

// xuDialogText 是对话框统一文字色。
var xuDialogText = walk.RGB(225, 230, 240)

// xuDialogRow 在容器里加一行，返回行容器与右半容器。
func xuDialogRow(parent walk.Container, label string, labelWidth int) (*walk.Composite, *walk.Composite) {
	row, _ := walk.NewComposite(parent) // 行
	vbox := walk.NewVBoxLayout()        // 只用于占位
	_ = vbox
	row.SetLayout(walk.NewHBoxLayout())                                           // 横向
	lab, _ := walk.NewLabel(row)                                                  // 标签
	lab.SetText(label)                                                            // 文字
	lab.SetMinMaxSize(walk.Size{Width: labelWidth}, walk.Size{Width: labelWidth}) // 固定宽
	lab.SetTextColor(xuDialogText)                                                // 颜色
	right, _ := walk.NewComposite(row)                                            // 右侧容器
	right.SetLayout(walk.NewHBoxLayout())                                         // 横向
	return row, right                                                             // 返回
}

// xuAboutDialog 显示关于对话框，署名徐某。
func xuAboutDialog(owner walk.Form) {
	dlg, err := walk.NewDialog(owner) // 新建对话框
	if err != nil {
		return
	}
	dlg.SetTitle("关于 光影工坊 XuVision Studio（Go 版）")
	dlg.SetLayout(walk.NewVBoxLayout())
	dlg.SetMinMaxSize(walk.Size{Width: 620, Height: 460}, walk.Size{Width: 900, Height: 700})
	body := "光影工坊 XuVision Studio\n\n" +
		"作者：徐某\n" +
		"版本 1.0.0（Go / lxn/walk / 纯 Go 单文件版）\n\n" +
		"一款参数化、非破坏性专业图像处理器：\n" +
		"RAW 预览兜底 · 15 款胶片/7 款相纸 · 曲线 · HSL 八色区\n" +
		"光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印\n" +
		"批处理 · 预设 · 8 套主题 · 33³ .cube LUT 导出\n\n" +
		"零第三方图像库：全部像素算法为手写实现。\n" +
		"设置与预设目录：%APPDATA%\\XuMou Studio\\XuVisionStudio\n\n" +
		"快捷键：Ctrl+O/S/E/B/Z/Y，\\ 对比，W 吸管，F 人脸，F11 全屏。\n\n" +
		"免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。"
	lab, _ := walk.NewLabel(dlg) // 正文
	lab.SetText(body)
	lab.SetTextColor(xuDialogText)
	lab.SetMinMaxSize(walk.Size{Width: 580, Height: 360}, walk.Size{})
	btn, _ := walk.NewPushButton(dlg) // 关闭按钮
	btn.SetText("知道了")
	btn.Clicked().Attach(func() { dlg.Accept() })
	dlg.SetDefaultButton(btn)
	dlg.Run() // 模态
}

// xuSettingsDialog 编辑持久化设置，返回是否确认。
func xuSettingsDialog(owner walk.Form, s *XuSettings) bool {
	dlg, err := walk.NewDialog(owner)
	if err != nil {
		return false
	}
	dlg.SetTitle("首选项")
	dlg.SetLayout(walk.NewVBoxLayout())
	dlg.SetMinMaxSize(walk.Size{Width: 520, Height: 360}, walk.Size{Width: 760, Height: 520})
	themes := []string{"透明浅玻璃", "午夜深玻璃", "简约浅玻璃", "玫瑰晨光", "森林翡翠", "极简纯白", "极简深空", "蓝紫霓虹"}
	_, r1 := xuDialogRow(dlg, "主题", 110)
	themeCombo, _ := walk.NewComboBox(r1)
	themeCombo.SetModel(themes)
	themeCombo.SetCurrentIndex(xuClampInt(s.Theme, 0, 7))
	themeCombo.CurrentIndexChanged().Attach(func() { s.Theme = themeCombo.CurrentIndex() })
	_, r2 := xuDialogRow(dlg, "预览长边", 110)
	preview, _ := walk.NewNumberEdit(r2)
	preview.SetRange(320, 6000)
	preview.SetValue(float64(xuClampInt(s.PreviewEdge, 320, 6000)))
	preview.ValueChanged().Attach(func() { s.PreviewEdge = int(preview.Value()) })
	_, r3 := xuDialogRow(dlg, "线程数(0=自动)", 110)
	threads, _ := walk.NewNumberEdit(r3)
	threads.SetRange(0, 128)
	threads.SetValue(float64(xuClampInt(s.Threads, 0, 128)))
	threads.ValueChanged().Attach(func() { s.Threads = int(threads.Value()) })
	_, r4 := xuDialogRow(dlg, "撤销层数", 110)
	undo, _ := walk.NewNumberEdit(r4)
	undo.SetRange(10, 300)
	undo.SetValue(float64(xuClampInt(s.UndoLevels, 10, 300)))
	undo.ValueChanged().Attach(func() { s.UndoLevels = int(undo.Value()) })
	_, r5 := xuDialogRow(dlg, "玻璃不透明度", 110)
	glass, _ := walk.NewSlider(r5)
	glass.SetRange(30, 100)
	glass.SetValue(xuClampInt(s.GlassOpacity, 30, 100))
	glass.SetMinMaxSize(walk.Size{Width: 240}, walk.Size{})
	glass.ValueChanged().Attach(func() { s.GlassOpacity = glass.Value() })
	btnRow, _ := walk.NewComposite(dlg) // 按钮行
	btnRow.SetLayout(walk.NewHBoxLayout())
	ok, _ := walk.NewPushButton(btnRow)
	ok.SetText("确定")
	ok.Clicked().Attach(func() { dlg.Accept() })
	cancel, _ := walk.NewPushButton(btnRow)
	cancel.SetText("取消")
	cancel.Clicked().Attach(func() { dlg.Cancel() })
	dlg.SetDefaultButton(ok)
	dlg.SetCancelButton(cancel)
	return dlg.Run() == walk.DlgCmdOK
}

// XuExportOptions 是导出设置。
type XuExportOptions struct {
	Path       string // 输出路径
	Format     string // 格式
	Quality    int    // 质量
	Resize     bool   // 是否缩放
	Width      int    // 目标宽
	Height     int    // 目标高
	KeepAspect bool   // 保持比例
	SixteenBit bool   // 16 位 TIFF
	ExportLut  bool   // 同时导出 LUT
	LutPath    string // LUT 路径
}

// xuExportDialog 弹出导出设置对话框。
func xuExportDialog(owner walk.Form, p *XuParams, sourcePath, defaultDir string) (*XuExportOptions, bool) {
	dlg, err := walk.NewDialog(owner)
	if err != nil {
		return nil, false
	}
	dlg.SetTitle("导出")
	dlg.SetLayout(walk.NewVBoxLayout())
	dlg.SetMinMaxSize(walk.Size{Width: 640, Height: 420}, walk.Size{Width: 900, Height: 600})
	suggest := xuBuildExportFileName(p.ExportFileNamePattern, sourcePath, p, 1) // 模板名
	if strings.TrimSpace(suggest) == "" {
		suggest = strings.TrimSuffix(filepath.Base(sourcePath), filepath.Ext(sourcePath))
	}
	if defaultDir == "" {
		defaultDir, _ = os.UserHomeDir()
	}
	_, rp := xuDialogRow(dlg, "输出文件", 90)
	pathEdit, _ := walk.NewLineEdit(rp)
	pathEdit.SetText(filepath.Join(defaultDir, suggest+"."+p.ExportFormat))
	pathEdit.SetMinMaxSize(walk.Size{Width: 360}, walk.Size{})
	browse, _ := walk.NewPushButton(rp)
	browse.SetText("浏览…")
	browse.Clicked().Attach(func() {
		fd := walk.FileDialog{Title: "选择输出文件", Filter: "JPEG|*.jpg|PNG|*.png|BMP|*.bmp|TIFF|*.tif|ICO|*.ico"}
		if ok, _ := fd.ShowSave(owner); ok {
			pathEdit.SetText(fd.FilePath)
		}
	})
	_, rf := xuDialogRow(dlg, "格式 / 质量", 90)
	formatCombo, _ := walk.NewComboBox(rf)
	formatCombo.SetModel([]string{"jpg", "png", "bmp", "tif", "ico"})
	idx := 0
	for i, f := range []string{"jpg", "png", "bmp", "tif", "ico"} {
		if f == p.ExportFormat {
			idx = i
		}
	}
	formatCombo.SetCurrentIndex(idx)
	quality, _ := walk.NewNumberEdit(rf)
	quality.SetRange(1, 100)
	quality.SetValue(float64(p.ExportQuality))
	sixteen, _ := walk.NewCheckBox(rf)
	sixteen.SetText("16 位 TIFF")
	resize, _ := walk.NewCheckBox(dlg)
	resize.SetText("输出尺寸")
	_, rr := xuDialogRow(dlg, "尺寸 宽/高", 90)
	width, _ := walk.NewNumberEdit(rr)
	width.SetRange(0, 30000)
	height, _ := walk.NewNumberEdit(rr)
	height.SetRange(0, 30000)
	keep, _ := walk.NewCheckBox(rr)
	keep.SetText("保持比例")
	keep.SetChecked(true)
	_, rl := xuDialogRow(dlg, "33³ .cube LUT", 90)
	lutCheck, _ := walk.NewCheckBox(rl)
	lutCheck.SetText("导出")
	lutEdit, _ := walk.NewLineEdit(rl)
	lutEdit.SetText(filepath.Join(defaultDir, suggest+".cube"))
	lutEdit.SetMinMaxSize(walk.Size{Width: 300}, walk.Size{})
	hint, _ := walk.NewLabel(dlg)
	hint.SetText("水印设置请到左侧“特效”页签底部；导出会沿用当前参数。")
	hint.SetTextColor(walk.RGB(150, 170, 190))
	btnRow, _ := walk.NewComposite(dlg)
	btnRow.SetLayout(walk.NewHBoxLayout())
	ok, _ := walk.NewPushButton(btnRow)
	ok.SetText("导出")
	cancel, _ := walk.NewPushButton(btnRow)
	cancel.SetText("取消")
	opts := &XuExportOptions{}
	ok.Clicked().Attach(func() {
		opts.Path = pathEdit.Text()
		opts.Format = "jpg"
		if s := formatCombo.Text(); s != "" {
			opts.Format = s
		}
		opts.Quality = int(quality.Value())
		opts.SixteenBit = sixteen.Checked()
		opts.Resize = resize.Checked()
		opts.Width = int(width.Value())
		opts.Height = int(height.Value())
		opts.KeepAspect = keep.Checked()
		opts.ExportLut = lutCheck.Checked()
		opts.LutPath = lutEdit.Text()
		dlg.Accept()
	})
	cancel.Clicked().Attach(func() { dlg.Cancel() })
	dlg.SetDefaultButton(ok)
	dlg.SetCancelButton(cancel)
	if dlg.Run() != walk.DlgCmdOK {
		return nil, false
	}
	return opts, true
}

// xuBatchDialog 批量处理：加入文件、套预设、统一输出、逐张进度。
func xuBatchDialog(owner walk.Form, current *XuParams, defaultDir string) {
	dlg, err := walk.NewDialog(owner)
	if err != nil {
		return
	}
	dlg.SetTitle("批量处理")
	dlg.SetLayout(walk.NewVBoxLayout())
	dlg.SetMinMaxSize(walk.Size{Width: 720, Height: 560}, walk.Size{Width: 1000, Height: 800})
	files := []string{} // 待处理
	var mu sync.Mutex   // 保护 files
	list, _ := walk.NewListBox(dlg)
	list.SetMinMaxSize(walk.Size{Width: 640, Height: 160}, walk.Size{})
	btnRow, _ := walk.NewComposite(dlg)
	btnRow.SetLayout(walk.NewHBoxLayout())
	add, _ := walk.NewPushButton(btnRow)
	add.SetText("加入文件…")
	add.Clicked().Attach(func() {
		fd := walk.FileDialog{Title: "加入文件", Filter: "图片|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif;*.webp|所有文件|*.*"}
		if ok, _ := fd.ShowOpenMultiple(owner); ok {
			mu.Lock()
			files = append(files, fd.FilePaths...)
			mu.Unlock()
			xuRefreshBatchList(list, files, &mu)
		}
	})
	addFolder, _ := walk.NewPushButton(btnRow)
	addFolder.SetText("加入文件夹…")
	addFolder.Clicked().Attach(func() {
		fd := walk.FileDialog{Title: "加入文件夹"}
		if ok, _ := fd.ShowBrowseFolder(owner); ok {
			entries, _ := os.ReadDir(fd.FilePath)
			mu.Lock()
			for _, e := range entries {
				if !e.IsDir() && xuIsImagePath(e.Name()) {
					files = append(files, filepath.Join(fd.FilePath, e.Name()))
				}
			}
			mu.Unlock()
			xuRefreshBatchList(list, files, &mu)
		}
	})
	clear, _ := walk.NewPushButton(btnRow)
	clear.SetText("清空")
	clear.Clicked().Attach(func() {
		mu.Lock()
		files = files[:0]
		mu.Unlock()
		xuRefreshBatchList(list, files, &mu)
	})
	_, rp := xuDialogRow(dlg, "套用预设", 90)
	presetCombo, _ := walk.NewComboBox(rp)
	presetCombo.SetModel(append([]string{"（使用当前调整）"}, xuPresetNames()...))
	presetCombo.SetCurrentIndex(0)
	_, rd := xuDialogRow(dlg, "输出目录", 90)
	dirEdit, _ := walk.NewLineEdit(rd)
	dirEdit.SetText(defaultDir)
	dirEdit.SetMinMaxSize(walk.Size{Width: 420}, walk.Size{})
	dirBtn, _ := walk.NewPushButton(rd)
	dirBtn.SetText("…")
	dirBtn.Clicked().Attach(func() {
		fd := walk.FileDialog{Title: "选择输出目录"}
		if ok, _ := fd.ShowBrowseFolder(owner); ok {
			dirEdit.SetText(fd.FilePath)
		}
	})
	_, rf := xuDialogRow(dlg, "格式/质量", 90)
	formatCombo, _ := walk.NewComboBox(rf)
	formatCombo.SetModel([]string{"jpg", "png", "bmp", "tif"})
	formatCombo.SetCurrentIndex(0)
	quality, _ := walk.NewNumberEdit(rf)
	quality.SetRange(1, 100)
	quality.SetValue(float64(current.ExportQuality))
	progress, _ := walk.NewProgressBar(dlg)
	progress.SetMinMaxSize(walk.Size{Width: 640, Height: 20}, walk.Size{})
	log, _ := walk.NewLabel(dlg)
	log.SetText("共 0 张")
	log.SetTextColor(walk.RGB(150, 200, 240))
	runRow, _ := walk.NewComposite(dlg)
	runRow.SetLayout(walk.NewHBoxLayout())
	run, _ := walk.NewPushButton(runRow)
	run.SetText("开始处理")
	closeBtn, _ := walk.NewPushButton(runRow)
	closeBtn.SetText("关闭")
	closeBtn.Clicked().Attach(func() { dlg.Cancel() })
	run.Clicked().Attach(func() {
		mu.Lock()
		snapshot := append([]string{}, files...)
		mu.Unlock()
		if len(snapshot) == 0 {
			walk.MsgBox(owner, "批量", "请先加入文件", walk.MsgBoxIconInformation|walk.MsgBoxOK)
			return
		}
		params := current.Clone() // 参数
		if presetCombo.CurrentIndex() > 0 {
			name := presetCombo.Text()
			if q := xuPresetByName(name); q != nil {
				params = q
			}
		}
		dir := dirEdit.Text()
		if strings.TrimSpace(dir) == "" {
			dir = defaultDir
		}
		os.MkdirAll(dir, 0755)
		format := formatCombo.Text()
		if format == "" {
			format = "jpg"
		}
		qualityValue := int(quality.Value())
		progress.SetRange(0, len(snapshot))
		progress.SetValue(0)
		go func() {
			for i, file := range snapshot {
				name := filepath.Base(file)
				dlg.Synchronize(func() { log.SetText("处理 " + name + " …") })
				src, err := xuLoadBitmap(file)
				if err == nil {
					out := xuRenderPipeline(src, params, false).Image
					exportName := xuBuildExportFileName(params.ExportFileNamePattern, file, params, i+1)
					outPath := filepath.Join(dir, exportName+"."+format)
					if format == "tif" {
						err = xuSaveTIFF16(out, outPath)
					} else {
						err = xuSaveBitmap(out, outPath, format, qualityValue)
					}
				}
				idx := i + 1
				msg := ""
				if err != nil {
					msg = "失败：" + name + " — " + err.Error()
				}
				dlg.Synchronize(func() {
					progress.SetValue(idx)
					if msg != "" {
						log.SetText(msg)
					}
				})
			}
			dlg.Synchronize(func() {
				log.SetText(fmt.Sprintf("批量完成：共 %d 张，输出到 %s", len(snapshot), dir))
				walk.MsgBox(owner, "批量", "批量处理完成。\n输出目录："+dir, walk.MsgBoxIconInformation|walk.MsgBoxOK)
			})
		}()
	})
	dlg.SetCancelButton(closeBtn)
	dlg.Run()
}

// xuRefreshBatchList 刷新批量列表显示。
func xuRefreshBatchList(list *walk.ListBox, files []string, mu *sync.Mutex) {
	names := make([]string, 0, len(files))
	mu.Lock()
	for _, f := range files {
		names = append(names, filepath.Base(f))
	}
	mu.Unlock()
	list.SetModel(names)
}

// xuColorDialog 自绘 RGB 颜色选择框，返回带不透明的 ARGB。
func xuColorDialog(owner walk.Form, title string, initial int) (int, bool) {
	dlg, err := walk.NewDialog(owner)
	if err != nil {
		return initial, false
	}
	dlg.SetTitle(title)
	dlg.SetLayout(walk.NewVBoxLayout())
	dlg.SetMinMaxSize(walk.Size{Width: 420, Height: 260}, walk.Size{Width: 600, Height: 360})
	mk := func(label string, v int) *walk.NumberEdit {
		_, r := xuDialogRow(dlg, label, 80)
		n, _ := walk.NewNumberEdit(r)
		n.SetRange(0, 255)
		n.SetValue(float64(v))
		return n
	}
	re := mk("红 R", xuR(uint32(initial)))
	ge := mk("绿 G", xuG(uint32(initial)))
	be := mk("蓝 B", xuB(uint32(initial)))
	preview, _ := walk.NewLabel(dlg)
	preview.SetText("颜色预览")
	preview.SetTextColor(walk.RGB(225, 230, 240))
	update := func() {
		col := walk.RGB(byte(re.Value()), byte(ge.Value()), byte(be.Value()))
		br, err := walk.NewSolidColorBrush(col)
		if err == nil {
			preview.SetBackground(br)
		}
	}
	re.ValueChanged().Attach(update)
	ge.ValueChanged().Attach(update)
	be.ValueChanged().Attach(update)
	update()
	btnRow, _ := walk.NewComposite(dlg)
	btnRow.SetLayout(walk.NewHBoxLayout())
	ok, _ := walk.NewPushButton(btnRow)
	ok.SetText("确定")
	ok.Clicked().Attach(func() { dlg.Accept() })
	cancel, _ := walk.NewPushButton(btnRow)
	cancel.SetText("取消")
	cancel.Clicked().Attach(func() { dlg.Cancel() })
	dlg.SetDefaultButton(ok)
	dlg.SetCancelButton(cancel)
	if dlg.Run() != walk.DlgCmdOK {
		return initial, false
	}
	return int(0xFF000000 | uint32(re.Value())<<16 | uint32(ge.Value())<<8 | uint32(be.Value())), true
}

// xuPromptDialog 简易文本输入框，返回输入内容与是否确认。
func xuPromptDialog(owner walk.Form, title, label, def string) (string, bool) {
	dlg, err := walk.NewDialog(owner)
	if err != nil {
		return "", false
	}
	dlg.SetTitle(title)
	dlg.SetLayout(walk.NewVBoxLayout())
	dlg.SetMinMaxSize(walk.Size{Width: 460, Height: 180}, walk.Size{Width: 700, Height: 300})
	lab, _ := walk.NewLabel(dlg)
	lab.SetText(label)
	lab.SetTextColor(xuDialogText)
	edit, _ := walk.NewLineEdit(dlg)
	edit.SetText(def)
	btnRow, _ := walk.NewComposite(dlg)
	btnRow.SetLayout(walk.NewHBoxLayout())
	ok, _ := walk.NewPushButton(btnRow)
	ok.SetText("确定")
	ok.Clicked().Attach(func() { dlg.Accept() })
	cancel, _ := walk.NewPushButton(btnRow)
	cancel.SetText("取消")
	cancel.Clicked().Attach(func() { dlg.Cancel() })
	dlg.SetDefaultButton(ok)
	dlg.SetCancelButton(cancel)
	if dlg.Run() != walk.DlgCmdOK {
		return "", false
	}
	return edit.Text(), true
}

// xuIsImagePath 判断扩展名是否是支持的图片。
func xuIsImagePath(name string) bool {
	ext := strings.ToLower(filepath.Ext(name))
	switch ext {
	case ".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff", ".gif", ".ico", ".webp",
		".arw", ".nef", ".dng", ".cr2", ".cr3", ".raf", ".orf", ".rw2", ".pef":
		return true
	}
	return false
}
