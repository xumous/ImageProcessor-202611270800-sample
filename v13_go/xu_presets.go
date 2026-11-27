// =============================================================================
// xu_presets.go —— 内置/用户预设与持久化设置（Go 版）
// 作者：徐某
// 说明：预设就是一份完整的 XuParams 快照。内置 8 个随程序发布；用户预设存 JSON，
//       文件名做非法字符替换，内容包含 author=徐某 字段，方便溯源。
//       设置与最近文件存 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json；
//       崩溃日志追加到 %USERPROFILE%\XuVisionStudio\logs\xu_vision.log。
// =============================================================================
package main // 主包

import (
	"encoding/json" // JSON
	"fmt"           // 格式化
	"os"            // 文件
	"path/filepath" // 路径
	"strings"       // 名称清洗
	"time"          // 日志时间
)

// XuPreset 是一个预设：名称 + 是否内置 + 参数。
type XuPreset struct {
	Name    string    `json:"name"`    // 预设名
	Builtin bool      `json:"builtin"` // 是否内置
	Params  *XuParams `json:"-"`       // 参数快照（单独序列化）
}

// xuPresetDir 返回用户预设目录：%APPDATA%\XuMou Studio\XuVisionStudio\presets。
func xuPresetDir() string {
	base := os.Getenv("APPDATA") // Windows 漫游目录
	if base == "" {              // 兜底
		base = os.Getenv("USERPROFILE")
	}
	dir := filepath.Join(base, "XuMou Studio", "XuVisionStudio", "presets") // 子目录
	os.MkdirAll(dir, 0755)                                                  // 自动创建
	return dir                                                              // 返回
}

// xuBuiltinPresets 返回内置 8 个预设，参数与原作 xu_presets.cpp 一致。
func xuBuiltinPresets() []XuPreset {
	list := make([]XuPreset, 0, 8) // 结果
	// 1. 自然通透
	p1 := xuDefaultParams()
	p1.Exposure = 0.15
	p1.Contrast = 12
	p1.Highlights = -18
	p1.Shadows = 22
	p1.Saturation = 6
	p1.Vibrance = 18
	p1.Clarity = 10
	p1.SharpenAmount = 35
	p1.DenoiseLuma = 10
	p1.VignetteEnabled = true
	p1.VignetteAmount = 12
	list = append(list, XuPreset{Name: "自然通透", Builtin: true, Params: p1})
	// 2. 电影青橙
	p2 := xuDefaultParams()
	p2.Contrast = 18
	p2.Highlights = -25
	p2.Shadows = 18
	p2.Saturation = -8
	p2.ColorBalanceShadow = []float64{0, 4, 14}
	p2.ColorBalanceHigh = []float64{12, 4, 0}
	p2.SplitToneEnabled = true
	p2.SplitShadowHue = 200
	p2.SplitShadowSat = 22
	p2.SplitHighlightHue = 35
	p2.SplitHighlightSat = 18
	p2.FilmStock = "kodak_portra_400"
	p2.FilmStrength = 0.6
	p2.GrainEnabled = true
	p2.GrainAmount = 14
	p2.VignetteEnabled = true
	p2.VignetteAmount = 22
	list = append(list, XuPreset{Name: "电影青橙", Builtin: true, Params: p2})
	// 3. 黑白经典
	p3 := xuDefaultParams()
	p3.Saturation = -100
	p3.Contrast = 26
	p3.Highlights = -20
	p3.Shadows = 14
	p3.Clarity = 22
	p3.FilmStock = "kodak_trix_400"
	p3.FilmStrength = 0.85
	p3.GrainEnabled = true
	p3.GrainAmount = 30
	p3.GrainSize = 1.2
	p3.VignetteEnabled = true
	p3.VignetteAmount = 28
	list = append(list, XuPreset{Name: "黑白经典", Builtin: true, Params: p3})
	// 4. 暖阳胶片
	p4 := xuDefaultParams()
	p4.Temperature = 5600
	p4.Tint = 6
	p4.Exposure = 0.25
	p4.Contrast = 10
	p4.Saturation = 10
	p4.FilmStock = "kodak_gold_200"
	p4.FilmStrength = 0.9
	p4.HalationEnabled = true
	p4.HalationAmount = 26
	p4.GrainEnabled = true
	p4.GrainAmount = 20
	p4.GlareEnabled = true
	p4.GlareAmount = 12
	list = append(list, XuPreset{Name: "暖阳胶片", Builtin: true, Params: p4})
	// 5. 冷调风光
	p5 := xuDefaultParams()
	p5.Temperature = 7200
	p5.Contrast = 20
	p5.Highlights = -30
	p5.Shadows = 26
	p5.Vibrance = 24
	p5.Clarity = 26
	p5.Dehaze = 18
	p5.FilmStock = "fujifilm_velvia_50"
	p5.FilmStrength = 0.55
	p5.VignetteEnabled = true
	p5.VignetteAmount = 16
	list = append(list, XuPreset{Name: "冷调风光", Builtin: true, Params: p5})
	// 6. 高对比街拍
	p6 := xuDefaultParams()
	p6.Contrast = 34
	p6.Highlights = -35
	p6.Shadows = 10
	p6.Blacks = -25
	p6.Clarity = 30
	p6.Saturation = -5
	p6.GrainEnabled = true
	p6.GrainAmount = 22
	p6.FilmStock = "cinestill_800t"
	p6.FilmStrength = 0.4
	p6.VignetteEnabled = true
	p6.VignetteAmount = 30
	list = append(list, XuPreset{Name: "高对比街拍", Builtin: true, Params: p6})
	// 7. 柔光人像
	p7 := xuDefaultParams()
	p7.Exposure = 0.2
	p7.Highlights = -12
	p7.Shadows = 16
	p7.Vibrance = 10
	p7.Clarity = -8
	p7.DiffusionEnabled = true
	p7.DiffusionType = 0
	p7.DiffusionStrength = 28
	p7.FilmStock = "kodak_portra_400"
	p7.FilmStrength = 0.75
	p7.FaceEnhance = true
	list = append(list, XuPreset{Name: "柔光人像", Builtin: true, Params: p7})
	// 8. 赛博霓虹
	p8 := xuDefaultParams()
	p8.Contrast = 22
	p8.Saturation = 30
	p8.Vibrance = 20
	p8.ColorBalanceShadow = []float64{10, 0, 25}
	p8.ColorBalanceHigh = []float64{0, 0, 15}
	p8.SplitToneEnabled = true
	p8.SplitShadowHue = 280
	p8.SplitShadowSat = 30
	p8.SplitHighlightHue = 190
	p8.SplitHighlightSat = 25
	p8.GlareEnabled = true
	p8.GlareAmount = 30
	p8.GrainEnabled = true
	p8.GrainAmount = 18
	list = append(list, XuPreset{Name: "赛博霓虹", Builtin: true, Params: p8})
	return list // 返回
}

// xuPresetFile 是预设文件结构。
type xuPresetFile struct {
	Name   string          `json:"name"`   // 名称
	Author string          `json:"author"` // 署名
	Params json.RawMessage `json:"params"` // 参数
}

// xuLoadParamsJSON 从 JSON 读参数，缺失字段保持默认值。
func xuLoadParamsJSON(raw []byte) (*XuParams, error) {
	p := xuDefaultParams()                         // 默认
	if err := json.Unmarshal(raw, p); err != nil { // 反序列化
		return nil, err
	}
	xuNormalizeLoadedParams(p) // 补齐数组
	return p, nil
}

// xuNormalizeLoadedParams 补齐 HSL 与三色平衡数组，防止外部文件缺字段。
func xuNormalizeLoadedParams(p *XuParams) {
	if len(p.Hsl) < 8 { // HSL 八区
		bands := make([]HslBand, 8)
		copy(bands, p.Hsl)
		p.Hsl = bands
	}
	if len(p.ColorBalanceShadow) < 3 {
		p.ColorBalanceShadow = []float64{0, 0, 0}
	}
	if len(p.ColorBalanceMid) < 3 {
		p.ColorBalanceMid = []float64{0, 0, 0}
	}
	if len(p.ColorBalanceHigh) < 3 {
		p.ColorBalanceHigh = []float64{0, 0, 0}
	}
	if p.WmFontFamily == "" { // 字体兜底
		p.WmFontFamily = "Microsoft YaHei"
	}
	if p.ExportFormat == "" { // 格式兜底
		p.ExportFormat = "jpg"
	}
}

// xuAllPresets 全部预设：内置 + 用户（同名时用户覆盖内置）。
func xuAllPresets() []XuPreset {
	list := xuBuiltinPresets()                                          // 先放内置
	files, err := filepath.Glob(filepath.Join(xuPresetDir(), "*.json")) // 用户文件
	if err != nil {
		return list
	}
	for _, file := range files { // 逐个
		data, err := os.ReadFile(file) // 读
		if err != nil {
			continue
		}
		var pf xuPresetFile // 解析
		if json.Unmarshal(data, &pf) != nil {
			continue
		}
		params := xuDefaultParams() // 默认
		if len(pf.Params) > 0 {     // 有参数
			if q, err := xuLoadParamsJSON(pf.Params); err == nil {
				params = q
			}
		}
		name := pf.Name // 名称
		if name == "" {
			name = strings.TrimSuffix(filepath.Base(file), ".json")
		}
		preset := XuPreset{Name: name, Builtin: false, Params: params} // 新预设
		replaced := false
		for i := range list { // 同名覆盖
			if list[i].Name == name {
				list[i] = preset
				replaced = true
				break
			}
		}
		if !replaced {
			list = append(list, preset)
		}
	}
	return list // 返回
}

// xuPresetNames 只取名称列表，供 UI 下拉框。
func xuPresetNames() []string {
	list := xuAllPresets()                // 全部
	names := make([]string, 0, len(list)) // 结果
	for _, p := range list {
		names = append(names, p.Name)
	}
	return names
}

// xuPresetByName 按名称取参数；找不到返回 nil。
func xuPresetByName(name string) *XuParams {
	for _, p := range xuAllPresets() { // 遍历
		if p.Name == name { // 命中
			return p.Params.Clone()
		}
	}
	return nil // 未找到
}

// xuSafeName 把名称里的非法字符换成下划线。
func xuSafeName(name string) string {
	safe := strings.TrimSpace(name)    // 去空格
	for _, ch := range "\\/:*?\"<>|" { // 非法字符
		safe = strings.ReplaceAll(safe, string(ch), "_")
	}
	if safe == "" {
		safe = "preset"
	}
	return safe
}

// xuSavePreset 保存用户预设。
func xuSavePreset(name string, params *XuParams) error {
	if strings.TrimSpace(name) == "" { // 校验
		return fmt.Errorf("预设名称不能为空")
	}
	raw, err := json.Marshal(params) // 参数
	if err != nil {
		return err
	}
	obj := map[string]interface{}{ // 根对象
		"name":    strings.TrimSpace(name),
		"author":  "徐某",
		"version": 1,
		"params":  json.RawMessage(raw),
	}
	data, err := json.MarshalIndent(obj, "", "  ") // 美化
	if err != nil {
		return err
	}
	path := filepath.Join(xuPresetDir(), xuSafeName(name)+".json") // 路径
	return os.WriteFile(path, data, 0644)                          // 写文件
}

// xuDeletePreset 删除用户预设（内置不可删）。
func xuDeletePreset(name string) error {
	for _, p := range xuBuiltinPresets() { // 检查内置
		if p.Name == name {
			return fmt.Errorf("内置预设不可删除")
		}
	}
	path := filepath.Join(xuPresetDir(), xuSafeName(name)+".json") // 路径
	if _, err := os.Stat(path); err != nil {                       // 不存在
		return fmt.Errorf("找不到该预设")
	}
	return os.Remove(path) // 删除
}

// xuExportPreset 导出预设到指定路径。
func xuExportPreset(name string, params *XuParams, path string) error {
	raw, err := json.Marshal(params) // 参数
	if err != nil {
		return err
	}
	obj := map[string]interface{}{"name": name, "author": "徐某", "params": json.RawMessage(raw)} // 根对象
	data, err := json.MarshalIndent(obj, "", "  ")
	if err != nil {
		return err
	}
	return os.WriteFile(path, data, 0644) // 写
}

// xuImportPreset 从文件导入预设，返回名称与参数。
func xuImportPreset(path string) (string, *XuParams, error) {
	data, err := os.ReadFile(path) // 读
	if err != nil {
		return "", nil, err
	}
	var pf xuPresetFile // 解析
	if err := json.Unmarshal(data, &pf); err != nil {
		return "", nil, fmt.Errorf("预设文件格式不正确")
	}
	name := pf.Name
	if name == "" {
		name = strings.TrimSuffix(filepath.Base(path), ".json")
	}
	params := xuDefaultParams()
	if len(pf.Params) > 0 {
		if q, err := xuLoadParamsJSON(pf.Params); err == nil {
			params = q
		}
	}
	return name, params, nil // 返回
}

// XuSettings 是持久化设置。
type XuSettings struct {
	Theme        int      `json:"theme"`        // 主题 0..7
	GlassOpacity int      `json:"glassOpacity"` // 玻璃不透明度
	PreviewEdge  int      `json:"previewEdge"`  // 预览长边
	Threads      int      `json:"threads"`      // 线程数
	UndoLevels   int      `json:"undoLevels"`   // 撤销层数
	ExportDir    string   `json:"exportDir"`    // 默认导出目录
	Recent       []string `json:"recent"`       // 最近文件
	WindowWidth  int      `json:"windowWidth"`  // 窗口宽
	WindowHeight int      `json:"windowHeight"` // 窗口高
}

// xuSettingsPath 返回设置文件路径。
func xuSettingsPath() string {
	base := os.Getenv("APPDATA") // 漫游目录
	if base == "" {
		base = os.Getenv("USERPROFILE")
	}
	dir := filepath.Join(base, "XuMou Studio", "XuVisionStudio") // 目录
	os.MkdirAll(dir, 0755)                                       // 创建
	return filepath.Join(dir, "settings.json")                   // 文件
}

// xuLoadSettings 读取设置；失败返回默认。
func xuLoadSettings() *XuSettings {
	def := &XuSettings{Theme: 1, GlassOpacity: 82, PreviewEdge: 1400, Threads: 0, UndoLevels: 60, WindowWidth: 1360, WindowHeight: 860, Recent: []string{}}
	data, err := os.ReadFile(xuSettingsPath()) // 读
	if err != nil {                            // 不存在
		return def
	}
	if err := json.Unmarshal(data, def); err != nil { // 解析失败
		return &XuSettings{Theme: 1, GlassOpacity: 82, PreviewEdge: 1400, Threads: 0, UndoLevels: 60, WindowWidth: 1360, WindowHeight: 860, Recent: []string{}}
	}
	if def.Recent == nil { // 空列表兜底
		def.Recent = []string{}
	}
	if def.PreviewEdge < 320 { // 范围修正
		def.PreviewEdge = 1400
	}
	if def.UndoLevels < 5 {
		def.UndoLevels = 60
	}
	return def // 返回
}

// Save 保存设置。
func (s *XuSettings) Save() {
	data, err := json.MarshalIndent(s, "", "  ") // 美化
	if err != nil {                              // 失败忽略
		return
	}
	_ = os.WriteFile(xuSettingsPath(), data, 0644) // 写
}

// xuLogLine 追加一行日志，崩溃与关键操作都记录。
func xuLogLine(text string) {
	home := os.Getenv("USERPROFILE") // 用户目录
	if home == "" {
		return
	}
	dir := filepath.Join(home, "XuVisionStudio", "logs") // 日志目录
	os.MkdirAll(dir, 0755)                               // 创建
	f, err := os.OpenFile(filepath.Join(dir, "xu_vision.log"), os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0644)
	if err != nil {
		return
	}
	defer f.Close()
	_, _ = f.WriteString(time.Now().Format(time.RFC3339) + "  " + text + "\r\n") // 追加
}
