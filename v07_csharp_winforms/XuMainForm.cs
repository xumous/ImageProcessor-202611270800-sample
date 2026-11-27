// =============================================================================
// XuMainForm.cs —— 主窗口：把导入、参数面板、预览、撤销、导出、批处理、主题粘起来
// 作者：徐某
// 说明：界面结构完全按规格：顶部工具栏 + 左侧 10 页签 + 中央查看器/胶片条
//       + 右侧直方图/曲线/信息 + 底部状态栏。所有控件回调只改参数，然后统一走
//       BeforeChange() → 参数 → ScheduleRender()，保证撤销与渲染逻辑集中在一处。
// =============================================================================
using System;                                   // 基础
using System.Collections.Generic;               // List
using System.Diagnostics;                       // Stopwatch
using System.Drawing;                           // 颜色
using System.Drawing.Imaging;                   // 剪贴板图片
using System.IO;                                // 文件
using System.Linq;                              // 便捷查询
using System.Runtime.InteropServices;           // DWM 调用
using System.Threading.Tasks;                   // 后台渲染
using System.Windows.Forms;                     // 控件

namespace XuVision                            // 命名空间
{
    /// <summary>光影工坊主窗口。</summary>
    public class XuMainForm : Form
    {
        // ---------------- 数据状态 ----------------
        private readonly XuSettingsData _settings;   // 设置
        private XuParams _params = new XuParams();   // 当前参数
        private XuBitmap _source;                    // 原始全尺寸图
        private XuBitmap _previewSource;             // 预览尺寸源图
        private readonly List<string> _files = new List<string>();        // 文件列表
        private readonly List<XuBitmap> _thumbs = new List<XuBitmap>();   // 缩略图
        private int _index = -1;                     // 当前文件
        private readonly List<XuParams> _undo = new List<XuParams>();     // 撤销栈
        private readonly List<XuParams> _redo = new List<XuParams>();     // 重做栈
        private DateTime _lastUndo = DateTime.MinValue; // 上次入栈时间
        private bool _applying;                      // 正在程序化应用参数
        private int _renderGeneration;               // 渲染代号，丢弃过期结果
        private Rectangle _faceRect = Rectangle.Empty; // 最近一次人脸区域

        // ---------------- 控件 ----------------
        private XuViewer _viewer;                    // 查看器
        private XuHistogramControl _histogram;       // 直方图
        private XuCurveEditor _curveEditor;          // 曲线
        private XuFilmstrip _filmstrip;              // 胶片条
        private TabControl _tabs;                    // 左侧页签
        private Panel _leftPanel;                    // 左侧容器
        private Panel _rightPanel;                   // 右侧容器
        private Label _infoLabel;                    // 信息
        private ToolStripStatusLabel _statusLabel;   // 状态（工具条专用标签）
        private ListBox _recentList;                 // 最近文件
        private ListBox _presetList;                 // 预设列表
        private ToolStripComboBox _themeCombo;       // 主题下拉（工具条专用）
        private readonly List<Action> _refresh = new List<Action>(); // 所有控件的刷新动作
        private readonly Timer _renderTimer = new Timer { Interval = 110 }; // 渲染防抖

        // ---------------- 主题色 ----------------
        private readonly Color[] _themeBack = { Color.FromArgb(238, 244, 250), Color.FromArgb(20, 26, 36), Color.FromArgb(244, 247, 251), Color.FromArgb(252, 244, 247), Color.FromArgb(18, 30, 26), Color.FromArgb(250, 250, 252), Color.FromArgb(24, 26, 30), Color.FromArgb(22, 18, 34) }; // 8 套背景
        private readonly Color[] _themePanel = { Color.FromArgb(255, 255, 255), Color.FromArgb(28, 34, 46), Color.FromArgb(255, 255, 255), Color.FromArgb(255, 250, 252), Color.FromArgb(24, 40, 34), Color.FromArgb(255, 255, 255), Color.FromArgb(32, 34, 40), Color.FromArgb(30, 24, 48) }; // 8 套面板
        private readonly Color[] _themeText = { Color.FromArgb(32, 44, 60), Color.FromArgb(232, 240, 250), Color.FromArgb(33, 45, 58), Color.FromArgb(52, 34, 40), Color.FromArgb(232, 248, 240), Color.FromArgb(32, 36, 42), Color.FromArgb(230, 234, 240), Color.FromArgb(225, 220, 255) }; // 8 套文字

        /// <summary>构造主窗口，可选打开一个文件。</summary>
        public XuMainForm(string initialFile)
        {
            _settings = XuSettingsData.Load();    // 读设置
            _params.ThemeRemember();              // 占位调用（真实主题在 ApplyTheme 里）
            Text = "光影工坊 XuVision Studio · C# 版 · 徐某"; // 窗口标题
            // 窗口尺寸：优先恢复上次大小，但绝不能超过当前屏幕工作区，否则小屏会裁掉页签。
            Rectangle work = Screen.PrimaryScreen.WorkingArea;
            int wantW = XuMath.ClampInt(_settings.WindowWidth, 900, Math.Max(900, work.Width - 10));
            int wantH = XuMath.ClampInt(_settings.WindowHeight, 540, Math.Max(540, work.Height - 10));
            ClientSize = new Size(wantW, wantH);   // 应用尺寸
            StartPosition = FormStartPosition.CenterScreen; // 居中
            MinimumSize = new Size(900, 520);      // 最小尺寸
            Shown += (s, e) => { Activate(); BringToFront(); }; // 启动后抢到前台，避免被别的窗口挡住
            Font = new Font("Microsoft YaHei", 9); // 全局字体
            AllowDrop = true;                     // 允许拖放
            KeyPreview = true;                    // 键盘事件先到窗口
            DragEnter += (s, e) => { if (e.Data.GetDataPresent(DataFormats.FileDrop)) e.Effect = DragDropEffects.Copy; }; // 拖入
            DragDrop += (s, e) => { string[] files = (string[])e.Data.GetData(DataFormats.FileDrop); if (files != null) OpenFiles(files); }; // 放下
            KeyDown += OnKeyDown;                 // 快捷键
            FormClosing += (s, e) => { _settings.WindowWidth = ClientSize.Width; _settings.WindowHeight = ClientSize.Height; _settings.Save(); }; // 保存几何
            _renderTimer.Tick += async (s, e) => await RenderNowAsync(); // 渲染节拍
            BuildUi();                            // 构建界面
            ApplyTheme();                         // 应用主题
            ApplySettings();                      // 应用预览/线程等设置
            if (!string.IsNullOrEmpty(initialFile) && File.Exists(initialFile)) OpenPath(initialFile, true); // 打开启动文件
        }

        // ---------------------------------------------------------------------
        // 界面构建
        // ---------------------------------------------------------------------

        /// <summary>构建全部界面。</summary>
        private void BuildUi()
        {
            BuildToolbar();                        // 顶部工具栏
            BuildMenu();                           // 菜单
            // 中央查看器 + 胶片条
            Panel center = new Panel { Dock = DockStyle.Fill, BackColor = Color.FromArgb(14, 16, 22) }; // 中央
            _filmstrip = new XuFilmstrip { Dock = DockStyle.Bottom }; // 胶片条
            _filmstrip.Selected += i => { if (i >= 0 && i < _files.Count) OpenIndex(i); }; // 切换
            _viewer = new XuViewer { Dock = DockStyle.Fill }; // 查看器
            _viewer.Picked += OnPickWhiteBalance;  // 吸管
            center.Controls.Add(_viewer); center.Controls.Add(_filmstrip); // 加入
            // 左侧10页签
            _leftPanel = new Panel { Dock = DockStyle.Left, Width = 330, Padding = new Padding(4) }; // 左侧
            _tabs = new TabControl { Dock = DockStyle.Fill, Alignment = TabAlignment.Top, Multiline = true, SizeMode = TabSizeMode.Fixed, ItemSize = new Size(62, 26) }; // 页签（顶部两行，给参数留足横向空间）
            _tabs.TabPages.Add(BuildImportPage()); // 导入
            _tabs.TabPages.Add(BuildQuickPage());  // 快速
            _tabs.TabPages.Add(BuildFilmPage());   // 胶片
            _tabs.TabPages.Add(BuildTonePage());   // 明暗
            _tabs.TabPages.Add(BuildColorPage());  // 颜色
            _tabs.TabPages.Add(BuildDetailPage()); // 细节
            _tabs.TabPages.Add(BuildEffectsPage());// 特效 + 水印
            _tabs.TabPages.Add(BuildGeometryPage());// 几何
            _tabs.TabPages.Add(BuildCvPage());     // 视觉
            _tabs.TabPages.Add(BuildPresetPage()); // 预设
            _leftPanel.Controls.Add(_tabs);        // 加入左侧
            // 右侧直方图/曲线/信息
            _rightPanel = new Panel { Dock = DockStyle.Right, Width = 300, Padding = new Padding(6) }; // 右侧
            _histogram = new XuHistogramControl { Dock = DockStyle.Top }; // 直方图
            Panel channelBar = new Panel { Dock = DockStyle.Top, Height = 30 }; // 通道按钮行
            string[] channels = { "RGB", "R", "G", "B" }; // 四个通道
            for (int i = 0; i < 4; i++)
            {
                int idx = i;                        // 闭包捕获
                Button b = new Button { Text = channels[i], Left = 4 + i * 68, Top = 2, Width = 62, Height = 24, FlatStyle = FlatStyle.Flat }; // 按钮
                b.Click += (s, e) => _curveEditor.Channel = idx; // 切换
                channelBar.Controls.Add(b);        // 加入
            }
            _curveEditor = new XuCurveEditor { Dock = DockStyle.Top }; // 曲线
            _curveEditor.Changed += () => { BeforeChange(); ScheduleRender(); }; // 曲线变化
            _infoLabel = new Label { Dock = DockStyle.Fill, ForeColor = Color.Gainsboro, Padding = new Padding(6) }; // 信息
            _rightPanel.Controls.Add(_infoLabel); _rightPanel.Controls.Add(_curveEditor); _rightPanel.Controls.Add(channelBar); _rightPanel.Controls.Add(_histogram); // 加入
            // 状态栏
            StatusStrip status = new StatusStrip { BackColor = Color.FromArgb(20, 24, 32) }; // 状态栏
            _statusLabel = new ToolStripStatusLabel("就绪") { ForeColor = Color.Gainsboro }; // 文本
            status.Items.Add(_statusLabel);       // 加入
            // 组装
            Controls.Add(center);                 // 中央先加
            Controls.Add(_leftPanel);             // 左
            Controls.Add(_rightPanel);            // 右
            Controls.Add(status);                 // 状态
            _refresh.Add(() => _curveEditor.SetCurves(_params.Curve, _curveEditor.Channel)); // 曲线刷新
        }

        /// <summary>顶部工具栏。</summary>
        private ToolStrip _toolbar;
        private void BuildToolbar()
        {
            _toolbar = new ToolStrip { GripStyle = ToolStripGripStyle.Hidden, BackColor = Color.FromArgb(30, 36, 46), ForeColor = Color.Gainsboro, Padding = new Padding(4, 2, 4, 2) }; // 工具栏
            _toolbar.Items.Add(Button("打开", () => OpenFileDialog())); // 打开
            _toolbar.Items.Add(Button("保存", () => SaveImage(false))); // 保存
            _toolbar.Items.Add(Button("导出", () => QuickExport()));    // 导出
            _toolbar.Items.Add(Button("批处理", () => ShowBatch()));    // 批处理
            _toolbar.Items.Add(new ToolStripSeparator());               // 分隔
            _toolbar.Items.Add(Button("撤销", () => Undo()));           // 撤销
            _toolbar.Items.Add(Button("重做", () => Redo()));           // 重做
            _toolbar.Items.Add(new ToolStripSeparator());               // 分隔
            _toolbar.Items.Add(Button("对比", () => ToggleCompare()));  // 对比
            _toolbar.Items.Add(Button("适应", () => _viewer.Fit()));    // 适应
            _toolbar.Items.Add(Button("100%", () => _viewer.ActualSize())); // 100%
            _toolbar.Items.Add(Button("吸管", () => TogglePick()));     // 吸管
            _toolbar.Items.Add(Button("人脸", () => DetectFace()));     // 人脸
            _toolbar.Items.Add(new ToolStripSeparator());               // 分隔
            ToolStripLabel tl = new ToolStripLabel("主题") { ForeColor = Color.Gainsboro }; // 标签
            _toolbar.Items.Add(tl);                                     // 加入
            _themeCombo = new ToolStripComboBox { Width = 130, DropDownStyle = ComboBoxStyle.DropDownList }; // 主题下拉
            _themeCombo.Items.AddRange(new object[] { "透明浅玻璃", "午夜深玻璃", "简约浅玻璃", "玫瑰晨光", "森林翡翠", "极简纯白", "极简深空", "蓝紫霓虹" }); // 8 套
            _themeCombo.SelectedIndex = XuMath.ClampInt(_settings.Theme, 0, 7); // 初值
            _themeCombo.SelectedIndexChanged += (s, e) => { _settings.Theme = _themeCombo.SelectedIndex; ApplyTheme(); }; // 切换
            _toolbar.Items.Add(_themeCombo);                            // 加入
            _toolbar.Items.Add(Button("关于", () => new XuAboutDialog().ShowDialog(this))); // 关于
            Controls.Add(_toolbar);                                     // 加入窗口
            MainMenuStrip = null;                                       // 不用系统菜单
        }

        /// <summary>创建工具栏按钮。</summary>
        private ToolStripButton Button(string text, Action action)
        {
            ToolStripButton b = new ToolStripButton(text) { DisplayStyle = ToolStripItemDisplayStyle.Text, ForeColor = Color.Gainsboro, AutoSize = false, Width = 62 }; // 按钮
            b.Click += (s, e) => action();         // 绑定
            return b;                               // 返回
        }

        /// <summary>菜单（用工具栏代替系统菜单，但保留快捷键提示）。</summary>
        private void BuildMenu()
        {
            // 菜单栏放在工具栏下面，提供完整功能入口。
            MenuStrip menu = new MenuStrip { BackColor = Color.FromArgb(26, 32, 42), ForeColor = Color.Gainsboro }; // 菜单
            ToolStripMenuItem file = new ToolStripMenuItem("文件"); // 文件
            file.DropDownItems.Add("打开图片…(Ctrl+O)", null, (s, e) => OpenFileDialog()); // 打开
            file.DropDownItems.Add("打开文件夹…", null, (s, e) => OpenFolderDialog()); // 文件夹
            file.DropDownItems.Add("从剪贴板粘贴", null, (s, e) => PasteClipboard()); // 粘贴
            file.DropDownItems.Add(new ToolStripSeparator());
            file.DropDownItems.Add("保存(Ctrl+S)", null, (s, e) => SaveImage(false)); // 保存
            file.DropDownItems.Add("另存为…", null, (s, e) => SaveImage(true)); // 另存
            file.DropDownItems.Add("导出…(Ctrl+E)", null, (s, e) => QuickExport()); // 导出
            file.DropDownItems.Add("批处理…(Ctrl+B)", null, (s, e) => ShowBatch()); // 批量
            file.DropDownItems.Add(new ToolStripSeparator());
            file.DropDownItems.Add("退出", null, (s, e) => Close()); // 退出
            ToolStripMenuItem edit = new ToolStripMenuItem("编辑"); // 编辑
            edit.DropDownItems.Add("撤销(Ctrl+Z)", null, (s, e) => Undo()); // 撤销
            edit.DropDownItems.Add("重做(Ctrl+Y)", null, (s, e) => Redo()); // 重做
            edit.DropDownItems.Add("复制设置(Ctrl+Alt+C)", null, (s, e) => CopySettings()); // 复制
            edit.DropDownItems.Add("粘贴设置(Ctrl+Alt+V)", null, (s, e) => PasteSettings()); // 粘贴
            edit.DropDownItems.Add("重置全部", null, (s, e) => ResetAll()); // 重置
            ToolStripMenuItem view = new ToolStripMenuItem("视图"); // 视图
            view.DropDownItems.Add("适应窗口(Ctrl+0)", null, (s, e) => _viewer.Fit()); // 适应
            view.DropDownItems.Add("100%(Ctrl+1)", null, (s, e) => _viewer.ActualSize()); // 100
            view.DropDownItems.Add("前后对比(\\)", null, (s, e) => ToggleCompare()); // 对比
            view.DropDownItems.Add("全屏(F11)", null, (s, e) => ToggleFullscreen()); // 全屏
            ToolStripMenuItem tools = new ToolStripMenuItem("工具"); // 工具
            tools.DropDownItems.Add("自动白平衡", null, (s, e) => AutoWhiteBalance()); // 自动 WB
            tools.DropDownItems.Add("自动曝光", null, (s, e) => AutoExposure()); // 自动曝光
            tools.DropDownItems.Add("人脸定位(F)", null, (s, e) => DetectFace()); // 人脸
            tools.DropDownItems.Add("首选项…(Ctrl+,)", null, (s, e) => ShowSettings()); // 设置
            ToolStripMenuItem help = new ToolStripMenuItem("帮助"); // 帮助
            help.DropDownItems.Add("快捷键", null, (s, e) => MessageBox.Show("Ctrl+O 打开 / Ctrl+S 保存 / Ctrl+E 导出 / Ctrl+B 批处理\nCtrl+Z 撤销 / Ctrl+Y 重做 / \\\\ 对比 / W 吸管 / F 人脸\nCtrl+0 适应 / Ctrl+1 100% / Ctrl++ 放大 / Ctrl+- 缩小\n← → 上一张/下一张 / F11 全屏 / Ctrl+, 首选项", "快捷键")); // 快捷键
            help.DropDownItems.Add("关于", null, (s, e) => new XuAboutDialog().ShowDialog(this)); // 关于
            menu.Items.Add(file); menu.Items.Add(edit); menu.Items.Add(view); menu.Items.Add(tools); menu.Items.Add(help); // 加入
            MainMenuStrip = menu;                  // 设为主菜单
            Controls.Add(menu);                    // 加入
        }

        // 内建每一个页签的创建方法。
        private TabPage Page(string title) { return new TabPage(title) { BackColor = Color.FromArgb(26, 30, 38) }; } // 页
        private FlowLayoutPanel Host(TabPage page)
        {
            FlowLayoutPanel host = new FlowLayoutPanel { Dock = DockStyle.Fill, FlowDirection = FlowDirection.TopDown, WrapContents = false, AutoScroll = true, BackColor = Color.Transparent, Padding = new Padding(4) }; // 容器
            page.Controls.Add(host);               // 加入
            return host;                           // 返回
        }
        private void Header(FlowLayoutPanel host, string text)
        {
            host.Controls.Add(new Label { Text = text, AutoSize = false, Width = 292, Height = 28, ForeColor = Color.FromArgb(120, 190, 255), Font = new Font("Microsoft YaHei", 10, FontStyle.Bold), Margin = new Padding(2, 8, 2, 2) }); // 标题
        }
        // 创建滑块并登记刷新。
        private XuSliderRow Slider(FlowLayoutPanel host, string title, double min, double max, double step, int dec, Func<double> get, Action<double> set)
        {
            XuSliderRow row = new XuSliderRow(title, min, max, step, get(), dec, v => { BeforeChange(); set(v); ScheduleRender(); }) { Width = 292 }; // 生成
            host.Controls.Add(row);                // 加入
            _refresh.Add(() => row.SetValue(get())); // 登记刷新
            return row;                             // 返回
        }
        // 创建开关。
        private void Check(FlowLayoutPanel host, string title, Func<bool> get, Action<bool> set)
        {
            XuCheckRow row = new XuCheckRow(title, get(), v => { BeforeChange(); set(v); ScheduleRender(); }) { Width = 292 }; // 生成
            host.Controls.Add(row);                 // 加入
            _refresh.Add(() => row.SetValue(get())); // 登记
        }
        // 创建下拉。
        private void Combo(FlowLayoutPanel host, string title, string[] items, Func<int> get, Action<int> set)
        {
            XuComboRow row = new XuComboRow(title, items, get(), v => { BeforeChange(); set(v); ScheduleRender(); }) { Width = 292 }; // 生成
            host.Controls.Add(row);                 // 加入
            _refresh.Add(() => row.SetIndex(get())); // 登记
        }
        // 创建普通按钮。
        private void ActionButton(FlowLayoutPanel host, string text, Action action, int width = 292)
        {
            Button b = new Button { Text = text, Width = width, Height = 30, FlatStyle = FlatStyle.Flat, BackColor = Color.FromArgb(48, 62, 82), ForeColor = Color.White, Margin = new Padding(2, 4, 2, 4) }; // 按钮
            b.Click += (s, e) => action();          // 绑定
            host.Controls.Add(b);                   // 加入
        }

        /// <summary>导入页。</summary>
        private TabPage BuildImportPage()
        {
            TabPage page = Page("导入"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "文件与导入");
            ActionButton(host, "打开图片…", () => OpenFileDialog()); // 打开
            ActionButton(host, "打开文件夹…", () => OpenFolderDialog()); // 文件夹
            ActionButton(host, "从剪贴板粘贴", () => PasteClipboard()); // 剪贴板
            Header(host, "最近文件");
            _recentList = new ListBox { Width = 292, Height = 200, BackColor = Color.FromArgb(20, 24, 32), ForeColor = Color.Gainsboro, BorderStyle = BorderStyle.FixedSingle }; // 最近
            _recentList.DoubleClick += (s, e) => { if (_recentList.SelectedItem != null) OpenPath(_recentList.SelectedItem.ToString(), true); }; // 双击打开
            host.Controls.Add(_recentList);         // 加入
            foreach (string r in _settings.Recent) _recentList.Items.Add(r); // 填充
            Header(host, "当前图片信息");
            Label info = new Label { Width = 292, Height = 120, ForeColor = Color.Gainsboro, Text = "尚未打开图片" }; // 信息
            host.Controls.Add(info);                // 加入
            _refresh.Add(() => { info.Text = _source == null ? "尚未打开图片" : ("文件：" + Path.GetFileName(_files.Count > 0 ? _files[Math.Max(0, _index)] : "") + "\n尺寸：" + _source.Width + " × " + _source.Height + "\n格式：ARGB32\n索引：" + (_index + 1) + " / " + _files.Count); }); // 刷新
            return page;                            // 返回
        }

        /// <summary>快速页。</summary>
        private TabPage BuildQuickPage()
        {
            TabPage page = Page("快速"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "一键工具");
            ActionButton(host, "自动白平衡（灰世界）", () => AutoWhiteBalance()); // 自动 WB
            ActionButton(host, "自动曝光（中位亮度）", () => AutoExposure()); // 自动曝光
            ActionButton(host, "重置全部参数", () => ResetAll()); // 重置
            Header(host, "基础影调");
            Slider(host, "曝光 EV", -5, 5, 0.01, 2, () => _params.Exposure, v => _params.Exposure = v);
            Slider(host, "对比度", -100, 100, 1, 0, () => _params.Contrast, v => _params.Contrast = v);
            Slider(host, "高光", -100, 100, 1, 0, () => _params.Highlights, v => _params.Highlights = v);
            Slider(host, "阴影", -100, 100, 1, 0, () => _params.Shadows, v => _params.Shadows = v);
            Slider(host, "白色色阶", -100, 100, 1, 0, () => _params.Whites, v => _params.Whites = v);
            Slider(host, "黑色色阶", -100, 100, 1, 0, () => _params.Blacks, v => _params.Blacks = v);
            Slider(host, "亮度", -100, 100, 1, 0, () => _params.Brightness, v => _params.Brightness = v);
            Slider(host, "伽马", 0.1, 3.0, 0.01, 2, () => _params.Gamma, v => _params.Gamma = v);
            Header(host, "颜色与细节");
            Slider(host, "饱和度", -100, 100, 1, 0, () => _params.Saturation, v => _params.Saturation = v);
            Slider(host, "自然饱和度", -100, 100, 1, 0, () => _params.Vibrance, v => _params.Vibrance = v);
            Slider(host, "清晰度", -100, 100, 1, 0, () => _params.Clarity, v => _params.Clarity = v);
            Slider(host, "锐化", 0, 200, 1, 0, () => _params.SharpenAmount, v => _params.SharpenAmount = v);
            Slider(host, "亮度降噪", 0, 100, 1, 0, () => _params.DenoiseLuma, v => _params.DenoiseLuma = v);
            Check(host, "启用暗角", () => _params.VignetteEnabled, v => _params.VignetteEnabled = v);
            Slider(host, "暗角强度", -100, 100, 1, 0, () => _params.VignetteAmount, v => _params.VignetteAmount = v);
            return page;                            // 返回
        }

        /// <summary>胶片页。</summary>
        private TabPage BuildFilmPage()
        {
            TabPage page = Page("胶片"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "胶片与相纸");
            List<XuFilmProfile> films = XuFilm.Films();      // 胶片表
            string[] filmNames = films.Select(f => f.NameZh).ToArray(); // 名称
            Combo(host, "胶片", filmNames, () => films.FindIndex(f => f.Id == _params.FilmStock), i => { if (i >= 0) _params.FilmStock = films[i].Id; }); // 胶片
            List<XuPrintProfile> prints = XuFilm.Prints();   // 相纸表
            string[] printNames = prints.Select(f => f.NameZh).ToArray(); // 名称
            Combo(host, "相纸", printNames, () => prints.FindIndex(f => f.Id == _params.PrintStock), i => { if (i >= 0) _params.PrintStock = prints[i].Id; }); // 相纸
            Slider(host, "胶片强度", 0, 1, 0.01, 2, () => _params.FilmStrength, v => _params.FilmStrength = v);
            Slider(host, "胶片曝光", -3, 3, 0.01, 2, () => _params.FilmExposure, v => _params.FilmExposure = v);
            Slider(host, "放大曝光", -3, 3, 0.01, 2, () => _params.PrintExposure, v => _params.PrintExposure = v);
            Slider(host, "黄滤镜", -100, 100, 1, 0, () => _params.PrintY, v => _params.PrintY = v);
            Slider(host, "洋红滤镜", -100, 100, 1, 0, () => _params.PrintM, v => _params.PrintM = v);
            Slider(host, "预闪", 0, 100, 1, 0, () => _params.Preflash, v => _params.Preflash = v);
            Check(host, "自动测光", () => _params.AutoExposure, v => _params.AutoExposure = v);
            Check(host, "扩展动态范围 EDR", () => _params.EdrEnabled, v => _params.EdrEnabled = v);
            Header(host, "颗粒");
            Check(host, "启用颗粒", () => _params.GrainEnabled, v => _params.GrainEnabled = v);
            Slider(host, "颗粒强度", 0, 100, 1, 0, () => _params.GrainAmount, v => _params.GrainAmount = v);
            Slider(host, "颗粒大小", 0.5, 4, 0.1, 1, () => _params.GrainSize, v => _params.GrainSize = v);
            Slider(host, "颗粒粗糙度", 0, 100, 1, 0, () => _params.GrainRoughness, v => _params.GrainRoughness = v);
            Slider(host, "彩色颗粒", 0, 100, 1, 0, () => _params.GrainColor, v => _params.GrainColor = v);
            Header(host, "空间效果");
            Check(host, "光晕 Halation", () => _params.HalationEnabled, v => _params.HalationEnabled = v);
            Slider(host, "光晕强度", 0, 100, 1, 0, () => _params.HalationAmount, v => _params.HalationAmount = v);
            Slider(host, "光晕范围", 0.2, 3, 0.05, 2, () => _params.HalationScale, v => _params.HalationScale = v);
            Slider(host, "高光保护", 0, 10, 0.1, 1, () => _params.HalationProtect, v => _params.HalationProtect = v);
            Check(host, "眩光 Glare", () => _params.GlareEnabled, v => _params.GlareEnabled = v);
            Slider(host, "眩光强度", 0, 100, 1, 0, () => _params.GlareAmount, v => _params.GlareAmount = v);
            Slider(host, "眩光阈值", 0, 100, 1, 0, () => _params.GlareThreshold, v => _params.GlareThreshold = v);
            Check(host, "柔光镜 Diffusion", () => _params.DiffusionEnabled, v => _params.DiffusionEnabled = v);
            Combo(host, "柔光类型", new[] { "黑柔", "白柔", "珠光" }, () => _params.DiffusionType, v => _params.DiffusionType = v);
            Slider(host, "柔光强度", 0, 100, 1, 0, () => _params.DiffusionStrength, v => _params.DiffusionStrength = v);
            Check(host, "对比遮罩", () => _params.ContrastMaskEnabled, v => _params.ContrastMaskEnabled = v);
            Slider(host, "高光扩展", -100, 100, 1, 0, () => _params.ContrastMaskHighlights, v => _params.ContrastMaskHighlights = v);
            Slider(host, "阴影压缩", -100, 100, 1, 0, () => _params.ContrastMaskShadows, v => _params.ContrastMaskShadows = v);
            Check(host, "场景宽容度", () => _params.SceneLatitudeEnabled, v => _params.SceneLatitudeEnabled = v);
            Slider(host, "高光容纳", 0, 4, 0.1, 1, () => _params.SceneHighRoom, v => _params.SceneHighRoom = v);
            Slider(host, "阴影容纳", 0, 4, 0.1, 1, () => _params.SceneShadowRoom, v => _params.SceneShadowRoom = v);
            Slider(host, "过渡柔和", 1, 6, 0.1, 1, () => _params.SceneRolloff, v => _params.SceneRolloff = v);
            Slider(host, "镜头柔化", 0, 100, 1, 0, () => _params.LensBlur, v => _params.LensBlur = v);
            return page;                            // 返回
        }

        /// <summary>明暗页：曲线 + 黑白场。</summary>
        private TabPage BuildTonePage()
        {
            TabPage page = Page("明暗"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "曲线");
            Check(host, "启用曲线", () => _params.Curve.Enabled, v => _params.Curve.Enabled = v);
            ActionButton(host, "曲线复位为线性", () => { BeforeChange(); _params.Curve.Reset(); RefreshAll(); ScheduleRender(); }); // 复位
            Label hint = new Label { Text = "在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。", Width = 292, Height = 60, ForeColor = Color.FromArgb(150, 170, 190) }; // 提示
            host.Controls.Add(hint);                // 加入
            Header(host, "黑白场与伽马");
            Slider(host, "输入黑场", 0, 0.5, 0.001, 3, () => _params.BlackPoint, v => _params.BlackPoint = v);
            Slider(host, "输入白场", 0.5, 1, 0.001, 3, () => _params.WhitePoint, v => _params.WhitePoint = v);
            Slider(host, "伽马", 0.1, 3.0, 0.01, 2, () => _params.Gamma, v => _params.Gamma = v);
            Slider(host, "白色色阶", -100, 100, 1, 0, () => _params.Whites, v => _params.Whites = v);
            Slider(host, "黑色色阶", -100, 100, 1, 0, () => _params.Blacks, v => _params.Blacks = v);
            return page;                            // 返回
        }

        /// <summary>颜色页。</summary>
        private TabPage BuildColorPage()
        {
            TabPage page = Page("颜色"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "白平衡");
            Check(host, "启用白平衡", () => _params.WbEnabled, v => _params.WbEnabled = v);
            Slider(host, "色温 K", 2000, 12000, 10, 0, () => _params.Temperature, v => _params.Temperature = v);
            Slider(host, "色调", -100, 100, 1, 0, () => _params.Tint, v => _params.Tint = v);
            Slider(host, "红微调", -100, 100, 1, 0, () => _params.WbShiftR, v => _params.WbShiftR = v);
            Slider(host, "绿微调", -100, 100, 1, 0, () => _params.WbShiftG, v => _params.WbShiftG = v);
            Slider(host, "蓝微调", -100, 100, 1, 0, () => _params.WbShiftB, v => _params.WbShiftB = v);
            ActionButton(host, "灰世界自动白平衡", () => AutoWhiteBalance()); // 自动
            Header(host, "全局颜色");
            Slider(host, "饱和度", -100, 100, 1, 0, () => _params.Saturation, v => _params.Saturation = v);
            Slider(host, "自然饱和度", -100, 100, 1, 0, () => _params.Vibrance, v => _params.Vibrance = v);
            Slider(host, "色相偏移", -180, 180, 1, 0, () => _params.HueShift, v => _params.HueShift = v);
            Header(host, "HSL 八色区");
            string[] bandNames = { "红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红" }; // 色区
            for (int i = 0; i < 8; i++)
            {
                int band = i;                       // 闭包
                Header(host, bandNames[i] + "色区");
                Slider(host, "  色相", -100, 100, 1, 0, () => _params.Hsl[band].Hue, v => _params.Hsl[band].Hue = v);
                Slider(host, "  饱和", -100, 100, 1, 0, () => _params.Hsl[band].Saturation, v => _params.Hsl[band].Saturation = v);
                Slider(host, "  明度", -100, 100, 1, 0, () => _params.Hsl[band].Luminance, v => _params.Hsl[band].Luminance = v);
            }
            Header(host, "三色调平衡");
            string[] rgb = { "红", "绿", "蓝" };     // 通道名
            for (int i = 0; i < 3; i++)
            {
                int ch = i;
                Slider(host, "阴影 " + rgb[i], -100, 100, 1, 0, () => _params.ColorBalanceShadow[ch], v => _params.ColorBalanceShadow[ch] = v);
                Slider(host, "中间调 " + rgb[i], -100, 100, 1, 0, () => _params.ColorBalanceMid[ch], v => _params.ColorBalanceMid[ch] = v);
                Slider(host, "高光 " + rgb[i], -100, 100, 1, 0, () => _params.ColorBalanceHigh[ch], v => _params.ColorBalanceHigh[ch] = v);
            }
            Header(host, "分离色调");
            Check(host, "启用分离色调", () => _params.SplitToneEnabled, v => _params.SplitToneEnabled = v);
            Slider(host, "阴影色相", 0, 360, 1, 0, () => _params.SplitShadowHue, v => _params.SplitShadowHue = v);
            Slider(host, "阴影饱和", 0, 100, 1, 0, () => _params.SplitShadowSat, v => _params.SplitShadowSat = v);
            Slider(host, "高光色相", 0, 360, 1, 0, () => _params.SplitHighlightHue, v => _params.SplitHighlightHue = v);
            Slider(host, "高光饱和", 0, 100, 1, 0, () => _params.SplitHighlightSat, v => _params.SplitHighlightSat = v);
            Slider(host, "平衡", -100, 100, 1, 0, () => _params.SplitBalance, v => _params.SplitBalance = v);
            return page;                            // 返回
        }

        /// <summary>细节页。</summary>
        private TabPage BuildDetailPage()
        {
            TabPage page = Page("细节"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "局部对比与锐化");
            Slider(host, "清晰度", -100, 100, 1, 0, () => _params.Clarity, v => _params.Clarity = v);
            Slider(host, "纹理", -100, 100, 1, 0, () => _params.Texture, v => _params.Texture = v);
            Slider(host, "去雾", -100, 100, 1, 0, () => _params.Dehaze, v => _params.Dehaze = v);
            Slider(host, "锐化强度", 0, 200, 1, 0, () => _params.SharpenAmount, v => _params.SharpenAmount = v);
            Slider(host, "锐化半径", 0.3, 10, 0.1, 1, () => _params.SharpenRadius, v => _params.SharpenRadius = v);
            Slider(host, "锐化阈值", 0, 100, 1, 0, () => _params.SharpenThreshold, v => _params.SharpenThreshold = v);
            Header(host, "降噪");
            Slider(host, "亮度降噪", 0, 100, 1, 0, () => _params.DenoiseLuma, v => _params.DenoiseLuma = v);
            Slider(host, "色彩降噪", 0, 100, 1, 0, () => _params.DenoiseChroma, v => _params.DenoiseChroma = v);
            return page;                            // 返回
        }

        /// <summary>特效页 + 水印。</summary>
        private TabPage BuildEffectsPage()
        {
            TabPage page = Page("特效"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "内置特效");
            Combo(host, "特效", new[] { "无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色" }, () => (int)_params.EffectType, v => _params.EffectType = (XuEffectType)v);
            Slider(host, "强度", 0, 100, 1, 0, () => _params.EffectAmount, v => _params.EffectAmount = v);
            Slider(host, "半径/长度", 0, 64, 0.1, 1, () => _params.EffectRadius, v => _params.EffectRadius = v);
            Slider(host, "角度", -180, 180, 1, 0, () => _params.EffectAngle, v => _params.EffectAngle = v);
            Slider(host, "色调分离级数", 2, 32, 1, 0, () => _params.PosterizeLevels, v => _params.PosterizeLevels = (int)v);
            Slider(host, "二值化阈值", 0, 255, 1, 0, () => _params.ThresholdValue, v => _params.ThresholdValue = (int)v);
            Check(host, "自适应阈值", () => _params.ThresholdAdaptive, v => _params.ThresholdAdaptive = v);
            Check(host, "Sobel 叠加到彩图", () => _params.SobelOverlay, v => _params.SobelOverlay = v);
            Slider(host, "像素块大小", 2, 128, 1, 0, () => _params.PixelSize, v => _params.PixelSize = v);
            Slider(host, "柔光阈值", 0, 100, 1, 0, () => _params.SoftGlowThreshold, v => _params.SoftGlowThreshold = v);
            ActionButton(host, "选择双色调暗部颜色", () => PickColor(ref _params.DuotoneShadow, "双色调暗部")); // 暗部色
            ActionButton(host, "选择双色调亮部颜色", () => PickColor(ref _params.DuotoneHighlight, "双色调亮部")); // 亮部色
            Header(host, "水印");
            Check(host, "启用水印", () => _params.WmEnabled, v => _params.WmEnabled = v);
            Label textLabel = new Label { Text = "水印文字", Width = 292, ForeColor = Color.Gainsboro };
            TextBox wmText = new TextBox { Width = 292, Text = _params.WmText }; // 文字框
            wmText.TextChanged += (s, e) => { BeforeChange(); _params.WmText = wmText.Text; ScheduleRender(); }; // 同步
            _refresh.Add(() => wmText.Text = _params.WmText); // 刷新
            host.Controls.Add(textLabel); host.Controls.Add(wmText); // 加入
            Combo(host, "位置", new[] { "左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下" }, () => (int)_params.WmPosition, v => _params.WmPosition = (XuWatermarkPosition)v);
            Slider(host, "字号%短边", 1, 20, 0.1, 1, () => _params.WmSize, v => _params.WmSize = v);
            Slider(host, "不透明度", 0, 100, 1, 0, () => _params.WmOpacity, v => _params.WmOpacity = v);
            Slider(host, "旋转角度", -90, 90, 1, 0, () => _params.WmRotation, v => _params.WmRotation = v);
            Slider(host, "边距%", 0, 20, 0.1, 1, () => _params.WmMargin, v => _params.WmMargin = v);
            Check(host, "平铺", () => _params.WmTile, v => _params.WmTile = v);
            Slider(host, "图片水印宽度%", 1, 100, 1, 0, () => _params.WmImageScale, v => _params.WmImageScale = v);
            ActionButton(host, "选择图片水印…", () => { using OpenFileDialog dlg = new OpenFileDialog { Filter = "图片|*.png;*.jpg;*.jpeg;*.bmp;*.gif" }; if (dlg.ShowDialog() == DialogResult.OK) { BeforeChange(); _params.WmImagePath = dlg.FileName; ScheduleRender(); } }); // 图片水印
            ActionButton(host, "选择水印颜色", () => { using ColorDialog dlg = new ColorDialog(); if (dlg.ShowDialog() == DialogResult.OK) { BeforeChange(); _params.WmColor = unchecked((int)0xFF000000) | (dlg.Color.R << 16) | (dlg.Color.G << 8) | dlg.Color.B; ScheduleRender(); } }); // 颜色
            return page;                            // 返回
        }

        /// <summary>几何页。</summary>
        private TabPage BuildGeometryPage()
        {
            TabPage page = Page("几何"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "旋转与翻转");
            ActionButton(host, "向左旋转 90°", () => { BeforeChange(); _params.QuarterTurns = (_params.QuarterTurns + 3) % 4; RefreshAll(); ScheduleRender(); }); // 左转
            ActionButton(host, "向右旋转 90°", () => { BeforeChange(); _params.QuarterTurns = (_params.QuarterTurns + 1) % 4; RefreshAll(); ScheduleRender(); }); // 右转
            Slider(host, "任意角度校正", -45, 45, 0.1, 1, () => _params.Straighten, v => _params.Straighten = v);
            Check(host, "水平翻转", () => _params.FlipH, v => _params.FlipH = v);
            Check(host, "垂直翻转", () => _params.FlipV, v => _params.FlipV = v);
            Header(host, "裁剪（归一化坐标）");
            Check(host, "启用裁剪", () => _params.CropEnabled, v => _params.CropEnabled = v);
            Slider(host, "左边界", 0, 0.99, 0.001, 3, () => _params.CropX, v => _params.CropX = v);
            Slider(host, "上边界", 0, 0.99, 0.001, 3, () => _params.CropY, v => _params.CropY = v);
            Slider(host, "宽度", 0.01, 1, 0.001, 3, () => _params.CropW, v => _params.CropW = v);
            Slider(host, "高度", 0.01, 1, 0.001, 3, () => _params.CropH, v => _params.CropH = v);
            Header(host, "缩放与色彩空间");
            Check(host, "启用输出缩放", () => _params.ResizeEnabled, v => _params.ResizeEnabled = v);
            Slider(host, "目标宽度", 0, 8000, 1, 0, () => _params.ResizeWidth, v => _params.ResizeWidth = (int)v);
            Slider(host, "目标高度", 0, 8000, 1, 0, () => _params.ResizeHeight, v => _params.ResizeHeight = (int)v);
            Check(host, "保持宽高比", () => _params.ResizeKeepAspect, v => _params.ResizeKeepAspect = v);
            string[] spaces = { "sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020" }; // 色彩空间
            Combo(host, "输出色彩空间", spaces, () => Array.IndexOf(spaces, _params.ColorSpace) < 0 ? 0 : Array.IndexOf(spaces, _params.ColorSpace), v => _params.ColorSpace = spaces[XuMath.ClampInt(v, 0, spaces.Length - 1)]);
            return page;                            // 返回
        }

        /// <summary>视觉工具页。</summary>
        private TabPage BuildCvPage()
        {
            TabPage page = Page("视觉"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "计算机视觉工具");
            Check(host, "启用 CV 工具链", () => _params.CvEnabled, v => _params.CvEnabled = v);
            Check(host, "先灰度化", () => _params.CvUseGray, v => _params.CvUseGray = v);
            Slider(host, "灰度权重 R", 0, 10, 1, 0, () => _params.GrayWeightR, v => _params.GrayWeightR = (int)v);
            Slider(host, "灰度权重 G", 0, 10, 1, 0, () => _params.GrayWeightG, v => _params.GrayWeightG = (int)v);
            Slider(host, "灰度权重 B", 0, 10, 1, 0, () => _params.GrayWeightB, v => _params.GrayWeightB = (int)v);
            Slider(host, "均值滤波半径", 0, 20, 1, 0, () => _params.MeanRadius, v => _params.MeanRadius = (int)v);
            Slider(host, "CV 伽马", 0.1, 3, 0.01, 2, () => _params.CvGamma, v => _params.CvGamma = v);
            Combo(host, "函数变换", new[] { "对数变换", "反色", "分段线性拉伸", "色调分离", "伪彩色" }, () => (int)_params.CvToneFunction, v => _params.CvToneFunction = (XuToneFunction)v);
            Slider(host, "函数参数", 0, 100, 1, 0, () => _params.CvToneParam, v => _params.CvToneParam = (int)v);
            Check(host, "人脸定位", () => _params.FaceDetectEnabled, v => _params.FaceDetectEnabled = v);
            Check(host, "人脸区域柔化提亮", () => _params.FaceEnhance, v => _params.FaceEnhance = v);
            ActionButton(host, "立即检测人脸", () => DetectFace()); // 检测
            Header(host, "说明");
            host.Controls.Add(new Label { Text = "人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。", Width = 292, Height = 60, ForeColor = Color.FromArgb(150, 170, 190) }); // 说明
            return page;                            // 返回
        }

        /// <summary>预设页。</summary>
        private TabPage BuildPresetPage()
        {
            TabPage page = Page("预设"); FlowLayoutPanel host = Host(page); // 页
            Header(host, "预设");
            _presetList = new ListBox { Width = 292, Height = 220, BackColor = Color.FromArgb(20, 24, 32), ForeColor = Color.Gainsboro, BorderStyle = BorderStyle.FixedSingle }; // 列表
            host.Controls.Add(_presetList);         // 加入
            ActionButton(host, "套用所选预设", () => { if (_presetList.SelectedItem != null) ApplyPresetByName(_presetList.SelectedItem.ToString()); }); // 套用
            ActionButton(host, "保存当前为预设…", () => SavePresetDialog()); // 保存
            ActionButton(host, "删除所选预设", () => DeletePreset()); // 删除
            ActionButton(host, "导入预设文件…", () => ImportPreset()); // 导入
            ActionButton(host, "导出所选预设…", () => ExportPreset()); // 导出
            Header(host, "编辑");
            ActionButton(host, "复制设置", () => CopySettings()); // 复制
            ActionButton(host, "粘贴设置", () => PasteSettings()); // 粘贴
            ActionButton(host, "重置全部", () => ResetAll()); // 重置
            RefreshPresetList();                    // 填充
            return page;                            // 返回
        }

        // ---------------------------------------------------------------------
        // 设置与主题
        // ---------------------------------------------------------------------

        /// <summary>应用持久化的预览/线程设置。</summary>
        private void ApplySettings()
        {
            if (_settings.Threads > 0)           // 线程限制
                System.Threading.ThreadPool.SetMaxThreads(Math.Max(1, _settings.Threads), Math.Max(1, _settings.Threads));
        }

        /// <summary>应用主题（背景/面板/文字 + 深色标题栏）。</summary>
        private void ApplyTheme()
        {
            int t = XuMath.ClampInt(_settings.Theme, 0, 7); // 主题索引
            Color back = _themeBack[t], panel = _themePanel[t], text = _themeText[t]; // 取色
            BackColor = back;                     // 窗口
            if (_toolbar != null) _toolbar.BackColor = panel; // 工具栏
            if (_leftPanel != null) _leftPanel.BackColor = panel; // 左
            if (_rightPanel != null) _rightPanel.BackColor = panel; // 右
            _histogram.BackColor = t == 5 ? Color.FromArgb(245, 246, 250) : Color.FromArgb(22, 26, 34); // 直方图
            _curveEditor.BackColor = _histogram.BackColor; // 曲线
            _infoLabel.ForeColor = t >= 5 && t != 6 ? Color.FromArgb(40, 44, 52) : Color.Gainsboro; // 信息文字
            _statusLabel.ForeColor = Color.Gainsboro; // 状态
            if (_tabs != null) foreach (TabPage p in _tabs.TabPages) p.BackColor = panel; // 页签
            bool darkTitle = t == 1 || t == 4 || t == 6 || t == 7; // 深色标题栏
            TryDarkTitleBar(darkTitle);           // DWM
        }

        // 内部：调用 DWM 让标题栏变暗（Win10/11 支持）。
        [DllImport("dwmapi.dll")]
        private static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int value, int size);
        private void TryDarkTitleBar(bool dark)
        {
            try { int v = dark ? 1 : 0; DwmSetWindowAttribute(Handle, 20, ref v, sizeof(int)); } catch { /* 老系统忽略 */ }
        }

        // ---------------------------------------------------------------------
        // 文件操作
        // ---------------------------------------------------------------------

        /// <summary>弹出打开文件对话框。</summary>
        private void OpenFileDialog()
        {
            using OpenFileDialog dlg = new OpenFileDialog { Multiselect = true, Filter = "图片|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif;*.ico;*.webp;*.arw;*.nef;*.dng;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef|所有文件|*.*" }; // 对话框
            if (dlg.ShowDialog(this) == DialogResult.OK) OpenFiles(dlg.FileNames); // 打开
        }

        /// <summary>打开文件夹里所有图片。</summary>
        private void OpenFolderDialog()
        {
            using FolderBrowserDialog dlg = new FolderBrowserDialog(); // 目录框
            if (dlg.ShowDialog(this) == DialogResult.OK)
            {
                string[] files = Directory.GetFiles(dlg.SelectedPath); // 文件
                OpenFiles(files.Where(IsImage).ToArray());             // 只取图片
            }
        }

        // 内部：常见图片扩展名。
        private static bool IsImage(string f)
        {
            string e = Path.GetExtension(f).ToLowerInvariant(); // 扩展名
            return new[] { ".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff", ".gif", ".ico", ".webp", ".arw", ".nef", ".dng", ".cr2", ".cr3", ".raf", ".orf", ".rw2", ".pef" }.Contains(e); // 判断
        }

        /// <summary>打开一组文件。</summary>
        private void OpenFiles(string[] files)
        {
            foreach (string f in files) if (File.Exists(f) && IsImage(f)) { _files.Add(f); AddRecent(f); } // 加入
            RefreshFilmstrip();                    // 刷新胶片条
            if (_files.Count > 0 && _source == null) OpenIndex(0); // 首次自动打开
        }

        /// <summary>打开指定路径（清空列表）。</summary>
        private void OpenPath(string path, bool addToList)
        {
            if (addToList && !_files.Contains(path)) { _files.Add(path); AddRecent(path); } // 加入
            OpenIndex(_files.IndexOf(path));       // 打开
        }

        /// <summary>打开列表中的第 index 张。</summary>
        private void OpenIndex(int index)
        {
            if (index < 0 || index >= _files.Count) return; // 越界
            try
            {
                _statusLabel.Text = "正在读取 " + Path.GetFileName(_files[index]) + " …"; // 状态
                Cursor = Cursors.WaitCursor;        // 忙碌
                XuBitmap src = XuBitmap.FromFile(_files[index]); // 读取
                _source = src;                      // 保存原图
                _previewSource = src.FitPreview(_settings.PreviewEdge); // 预览图
                _index = index;                     // 索引
                _viewer.SetImage(_previewSource, _previewSource); // 显示
                _viewer.Fit();                      // 适应
                _statusLabel.Text = "已打开 " + Path.GetFileName(_files[index]) + "（" + src.Width + "×" + src.Height + "）"; // 状态
                RefreshFilmstrip();                 // 胶片条
                RefreshAll();                        // 面板
                _histogram.SetData(XuImageOps.Histogram(_previewSource)); // 直方图
                UpdateInfo();                        // 信息
                ScheduleRender();                    // 渲染
            }
            catch (Exception ex)
            {
                MessageBox.Show("打开失败：" + ex.Message + "\n\n提示：若为 RAW 文件，程序会尝试提取内嵌 JPEG 预览；失败则请先导出为 DNG/TIFF。", "打开失败", MessageBoxButtons.OK, MessageBoxIcon.Warning); // 提示
            }
            finally { Cursor = Cursors.Default; }    // 恢复
        }

        /// <summary>从剪贴板读取图片。</summary>
        private void PasteClipboard()
        {
            try
            {
                if (!Clipboard.ContainsImage()) { MessageBox.Show("剪贴板里没有图片。", "粘贴"); return; } // 校验
                Image img = Clipboard.GetImage();    // 取图
                using Bitmap bmp = new Bitmap(img);  // 转换
                _source = XuBitmap.FromBitmap(bmp);  // 容器
                _previewSource = _source.FitPreview(_settings.PreviewEdge); // 预览
                _files.Add("clipboard.png"); _thumbs.Add(_previewSource.FitPreview(140)); // 占位文件名 + 缩略
                _index = _files.Count - 1;           // 索引
                _viewer.SetImage(_previewSource, _previewSource); _viewer.Fit(); // 显示
                RefreshFilmstrip(); RefreshAll(); UpdateInfo(); ScheduleRender(); // 刷新
            }
            catch (Exception ex) { MessageBox.Show("粘贴失败：" + ex.Message, "粘贴"); } // 错误
        }

        // 内部：加入最近文件。
        private void AddRecent(string path)
        {
            _settings.Recent.Remove(path);        // 去重
            _settings.Recent.Insert(0, path);     // 插到最前
            while (_settings.Recent.Count > 12) _settings.Recent.RemoveAt(_settings.Recent.Count - 1); // 限制
            _settings.Save();                     // 保存
            if (_recentList != null) { _recentList.Items.Clear(); foreach (string r in _settings.Recent) _recentList.Items.Add(r); } // 刷新 UI
        }

        // 内部：刷新胶片条缩略图。
        private void RefreshFilmstrip()
        {
            while (_thumbs.Count < _files.Count)  // 补齐缩略图
            {
                try
                {
                    XuBitmap bmp = XuBitmap.FromFile(_files[_thumbs.Count]); // 读取
                    _thumbs.Add(bmp.FitPreview(140)); // 缩略
                }
                catch { _thumbs.Add(new XuBitmap(10, 10)); } // 失败占位
            }
            _filmstrip.SetItems(_thumbs, _files, _index); // 更新
        }

        // 内部：更新右侧信息。
        private void UpdateInfo()
        {
            if (_source == null) { _infoLabel.Text = "未打开图片"; return; } // 空
            int avg = XuImageOps.AverageColor(_previewSource); // 平均色
            _infoLabel.Text = "文件：" + Path.GetFileName(_files[Math.Max(0, _index)]) + "\n" +
                              "尺寸：" + _source.Width + " × " + _source.Height + "\n" +
                              "预览：" + _previewSource.Width + " × " + _previewSource.Height + "\n" +
                              "平均色：R" + ((avg >> 16) & 0xFF) + " G" + ((avg >> 8) & 0xFF) + " B" + (avg & 0xFF) + "\n" +
                              "胶片：" + (XuFilm.FindFilm(_params.FilmStock)?.NameZh ?? "无") + "\n" +
                              "相纸：" + (XuFilm.FindPrint(_params.PrintStock)?.NameZh ?? "无") + "\n" +
                              "人脸：" + (_faceRect.IsEmpty ? "未检测" : _faceRect.X + "," + _faceRect.Y + " " + _faceRect.Width + "×" + _faceRect.Height); // 信息
        }

        // ---------------------------------------------------------------------
        // 参数、撤销、渲染
        // ---------------------------------------------------------------------

        /// <summary>改动前调用：按 500ms 合并规则压入撤销栈。</summary>
        private void BeforeChange()
        {
            if (_applying) return;                 // 程序化应用
            if ((DateTime.Now - _lastUndo).TotalMilliseconds > 500) // 合并窗口
            {
                _undo.Add(_params.Clone());        // 入栈
                while (_undo.Count > Math.Max(5, _settings.UndoLevels)) _undo.RemoveAt(0); // 限制层数
                _redo.Clear();                     // 新改动清空重做
                _lastUndo = DateTime.Now;          // 记录
            }
        }

        /// <summary>撤销。</summary>
        private void Undo()
        {
            if (_undo.Count == 0) { _statusLabel.Text = "没有可撤销的操作"; return; } // 空
            _redo.Add(_params.Clone());            // 当前进重做
            XuParams p = _undo[_undo.Count - 1];   // 取上一个
            _undo.RemoveAt(_undo.Count - 1);       // 出栈
            ApplyParams(p);                        // 应用
            _lastUndo = DateTime.MinValue;         // 允许下一次立即入栈
            _statusLabel.Text = "已撤销";           // 状态
        }

        /// <summary>重做。</summary>
        private void Redo()
        {
            if (_redo.Count == 0) { _statusLabel.Text = "没有可重做的操作"; return; } // 空
            _undo.Add(_params.Clone());            // 当前进撤销
            XuParams p = _redo[_redo.Count - 1];   // 取重做
            _redo.RemoveAt(_redo.Count - 1);       // 出栈
            ApplyParams(p);                        // 应用
            _lastUndo = DateTime.MinValue;
            _statusLabel.Text = "已重做";           // 状态
        }

        /// <summary>应用一整份参数（不记录撤销）。</summary>
        private void ApplyParams(XuParams p)
        {
            _applying = true;                      // 抑制回调
            _params = p.Clone();                   // 深拷贝
            RefreshAll();                          // 刷新控件
            _applying = false;                     // 恢复
            ScheduleRender();                      // 渲染
            UpdateInfo();                          // 信息
        }

        /// <summary>刷新所有控件显示值。</summary>
        private void RefreshAll()
        {
            _applying = true;                      // 抑制
            foreach (Action a in _refresh) a();    // 逐个刷新
            _applying = false;                     // 恢复
        }

        /// <summary>重置全部参数。</summary>
        private void ResetAll()
        {
            BeforeChange();                        // 记撤销
            _params.Reset();                       // 默认
            RefreshAll(); ScheduleRender(); UpdateInfo(); // 刷新
            _statusLabel.Text = "已重置全部参数";   // 状态
        }

        // 内部：安排渲染（防抖 110ms）。
        private void ScheduleRender()
        {
            _renderTimer.Stop();                   // 重置计时
            _renderTimer.Start();                  // 开始
        }

        // 内部：真正渲染。
        private async Task RenderNowAsync()
        {
            _renderTimer.Stop();                   // 停止计时
            if (_previewSource == null) return;    // 无图
            int generation = ++_renderGeneration;  // 代号
            XuParams snapshot = _params.Clone();   // 快照
            XuBitmap src = _previewSource;         // 预览源
            XuRenderResult result = await Task.Run(() =>
            {
                Stopwatch sw = Stopwatch.StartNew(); // 计时
                XuBitmap img = XuEngine.RenderPipeline(src, snapshot, true, out Rectangle face); // 渲染
                sw.Stop();                           // 停止
                return new XuRenderResult { Image = img, ElapsedMs = sw.Elapsed.TotalMilliseconds, SourceSize = new Size(src.Width, src.Height), Preview = true, Note = face.IsEmpty ? "" : "face" }; // 结果
            });
            if (generation != _renderGeneration) return; // 过期结果丢弃
            _faceRect = string.IsNullOrEmpty(result.Note) ? Rectangle.Empty : XuEngine.DetectLargestFace(result.Image); // 人脸区域（若启用）
            _viewer.SetImage(result.Image, _previewSource); // 显示
            _histogram.SetData(XuImageOps.Histogram(result.Image)); // 直方图
            _statusLabel.Text = "渲染 " + result.ElapsedMs.ToString("F0") + " ms · 预览 " + result.Image.Width + "×" + result.Image.Height + " · 线程 " + System.Threading.ThreadPool.ThreadCount; // 状态
        }

        // ---------------------------------------------------------------------
        // 导出与批处理
        // ---------------------------------------------------------------------

        /// <summary>保存（false=覆盖当前，true=另存为）。</summary>
        private void SaveImage(bool saveAs)
        {
            if (_source == null) { MessageBox.Show("请先打开图片。", "保存"); return; } // 校验
            string path;
            if (saveAs || _files[_index] == "clipboard.png")
            {
                using SaveFileDialog dlg = new SaveFileDialog { Filter = "JPEG|*.jpg|PNG|*.png|BMP|*.bmp|TIFF|*.tif" }; // 对话框
                if (dlg.ShowDialog(this) != DialogResult.OK) return; // 取消
                path = dlg.FileName;               // 路径
            }
            else
            {
                path = Path.Combine(Path.GetDirectoryName(_files[_index]) ?? "", Path.GetFileNameWithoutExtension(_files[_index]) + "_xu.jpg"); // 同目录
            }
            try
            {
                Cursor = Cursors.WaitCursor;        // 忙碌
                XuParams snapshot = _params.Clone(); // 快照
                XuBitmap full = XuEngine.RenderPipeline(_source, snapshot, false, out _); // 全尺寸
                string ext = Path.GetExtension(path).TrimStart('.').ToLowerInvariant(); // 格式
                if (ext == "tif" || ext == "tiff") XuEngine.SaveTiff16(full, path); // 16 位 TIFF
                else full.Save(path, ext, snapshot.ExportQuality); // 其它
                _statusLabel.Text = "已保存 " + path; // 状态
            }
            catch (Exception ex) { MessageBox.Show("保存失败：" + ex.Message, "保存"); } // 错误
            finally { Cursor = Cursors.Default; }   // 恢复
        }

        /// <summary>导出对话框 → 全尺寸渲染 → 保存（含 LUT）。</summary>
        private void QuickExport()
        {
            if (_source == null) { MessageBox.Show("请先打开图片。", "导出"); return; } // 校验
            string dir = string.IsNullOrWhiteSpace(_settings.ExportDir) ? Environment.GetFolderPath(Environment.SpecialFolder.MyPictures) : _settings.ExportDir; // 默认目录
            using XuExportDialog dlg = new XuExportDialog(_files.Count > 0 ? _files[Math.Max(0, _index)] : "image.jpg", _params, dir); // 对话框
            if (dlg.ShowDialog(this) != DialogResult.OK) return; // 取消
            XuExportOptions opt = dlg.Options;      // 选项
            try
            {
                Cursor = Cursors.WaitCursor;        // 忙碌
                _statusLabel.Text = "正在全尺寸渲染…"; // 状态
                XuParams snapshot = _params.Clone(); // 快照
                if (opt.Resize)                    // 应用尺寸
                {
                    snapshot.ResizeEnabled = true; snapshot.ResizeWidth = opt.Width; snapshot.ResizeHeight = opt.Height; snapshot.ResizeKeepAspect = opt.KeepAspect;
                }
                XuBitmap full = XuEngine.RenderPipeline(_source, snapshot, false, out _); // 渲染
                if (opt.SixteenBit) XuEngine.SaveTiff16(full, opt.Path); // 16 位 TIFF
                else full.Save(opt.Path, opt.Format, opt.Quality); // 常规
                _settings.ExportDir = Path.GetDirectoryName(opt.Path) ?? dir; _settings.Save(); // 记住目录
                if (opt.ExportLut)                 // LUT
                {
                    if (XuEngine.ExportCubeLut(snapshot, opt.LutPath, 33, out string error)) _statusLabel.Text = "已导出图片与 LUT"; // 成功
                    else MessageBox.Show("LUT 导出失败：" + error, "导出"); // 失败
                }
                else _statusLabel.Text = "已导出 " + opt.Path; // 状态
                MessageBox.Show("导出完成：\n" + opt.Path + (opt.ExportLut ? "\nLUT：" + opt.LutPath : ""), "导出", MessageBoxButtons.OK, MessageBoxIcon.Information); // 提示
            }
            catch (Exception ex) { MessageBox.Show("导出失败：" + ex.Message, "导出"); } // 错误
            finally { Cursor = Cursors.Default; }   // 恢复
        }

        /// <summary>打开批量对话框。</summary>
        private void ShowBatch()
        {
            string dir = string.IsNullOrWhiteSpace(_settings.ExportDir) ? Environment.GetFolderPath(Environment.SpecialFolder.MyPictures) : _settings.ExportDir; // 默认目录
            using XuBatchDialog dlg = new XuBatchDialog(_params, dir); // 对话框
            dlg.ShowDialog(this);                   // 模态
        }

        // ---------------------------------------------------------------------
        // 工具
        // ---------------------------------------------------------------------

        /// <summary>灰世界自动白平衡：把三通道增益折算成 shift。</summary>
        private void AutoWhiteBalance()
        {
            if (_previewSource == null) { MessageBox.Show("请先打开图片。", "自动白平衡"); return; } // 校验
            XuImageOps.EstimateGrayWorld(_previewSource, out double gr, out double gg, out double gb); // 估计
            BeforeChange();                         // 撤销
            _params.WbEnabled = true;               // 打开
            _params.WbShiftR = XuMath.Clamp(Math.Log(gr) * 100.0, -100, 100); // 红
            _params.WbShiftG = XuMath.Clamp(Math.Log(gg) * 100.0, -100, 100); // 绿
            _params.WbShiftB = XuMath.Clamp(Math.Log(gb) * 100.0, -100, 100); // 蓝
            RefreshAll(); ScheduleRender();         // 刷新
            _statusLabel.Text = "自动白平衡：增益 R" + gr.ToString("F2") + " G" + gg.ToString("F2") + " B" + gb.ToString("F2"); // 状态
        }

        /// <summary>自动曝光：按中位亮度给 EV。</summary>
        private void AutoExposure()
        {
            if (_previewSource == null) { MessageBox.Show("请先打开图片。", "自动曝光"); return; } // 校验
            double ev = XuImageOps.EstimateAutoExposureEv(_previewSource); // 估计
            BeforeChange();                          // 撤销
            _params.Exposure = XuMath.Clamp(_params.Exposure + ev, -5, 5); // 叠加
            RefreshAll(); ScheduleRender();          // 刷新
            _statusLabel.Text = "自动曝光：" + ev.ToString("F2") + " EV"; // 状态
        }

        /// <summary>吸管取白平衡。</summary>
        private void OnPickWhiteBalance(double ux, double uy, Color color)
        {
            if (color.R + color.G + color.B < 30) { _statusLabel.Text = "取样过暗，换一个中性区域"; return; } // 太暗
            double target = (color.R + color.G + color.B) / 3.0; // 目标灰
            BeforeChange();                          // 撤销
            _params.WbEnabled = true;                // 打开
            _params.WbShiftR = XuMath.Clamp(Math.Log(Math.Max(1.0, target) / Math.Max(1.0, (double)color.R)) * 100, -100, 100); // 红
            _params.WbShiftG = XuMath.Clamp(Math.Log(Math.Max(1.0, target) / Math.Max(1.0, (double)color.G)) * 100, -100, 100); // 绿
            _params.WbShiftB = XuMath.Clamp(Math.Log(Math.Max(1.0, target) / Math.Max(1.0, (double)color.B)) * 100, -100, 100); // 蓝
            RefreshAll(); ScheduleRender();          // 刷新
            _statusLabel.Text = "吸管白平衡：取样 RGB(" + color.R + "," + color.G + "," + color.B + ")"; // 状态
        }

        /// <summary>人脸定位并显示区域。</summary>
        private void DetectFace()
        {
            if (_previewSource == null) { MessageBox.Show("请先打开图片。", "人脸定位"); return; } // 校验
            Rectangle rect = XuEngine.DetectLargestFace(_previewSource); // 检测
            _faceRect = rect;                        // 记录
            UpdateInfo();                            // 信息
            _statusLabel.Text = rect.IsEmpty ? "未检测到可信人脸区域" : "人脸区域：" + rect; // 状态
            MessageBox.Show(rect.IsEmpty ? "未检测到可信人脸。\n可尝试先提高对比度或换一张人像。" : "检测到人脸区域：\n" + rect, "人脸定位"); // 提示
        }

        /// <summary>前后对比开关。</summary>
        private void ToggleCompare()
        {
            _viewer.Compare = !_viewer.Compare;      // 切换
            _statusLabel.Text = _viewer.Compare ? "对比模式：左原图 / 右效果" : "普通模式"; // 状态
        }

        /// <summary>吸管模式开关。</summary>
        private void TogglePick()
        {
            _viewer.PickMode = !_viewer.PickMode;    // 切换
            _viewer.Cursor = _viewer.PickMode ? Cursors.Cross : Cursors.Default; // 光标
            _statusLabel.Text = _viewer.PickMode ? "吸管模式：点击画面中性灰区域" : "普通模式"; // 状态
        }

        /// <summary>全屏切换。</summary>
        private void ToggleFullscreen()
        {
            FormBorderStyle = FormBorderStyle == FormBorderStyle.None ? FormBorderStyle.Sizable : FormBorderStyle.None; // 切换
            WindowState = FormBorderStyle == FormBorderStyle.None ? FormWindowState.Maximized : FormWindowState.Normal; // 最大化
        }

        // 设置剪贴板参数。
        private XuParams _clipboardParams;
        private void CopySettings() { _clipboardParams = _params.Clone(); _statusLabel.Text = "已复制当前设置"; }
        private void PasteSettings()
        {
            if (_clipboardParams == null) { _statusLabel.Text = "剪贴板里没有设置"; return; } // 空
            BeforeChange(); _params.CopyFrom(_clipboardParams); RefreshAll(); ScheduleRender(); _statusLabel.Text = "已粘贴设置"; // 应用
        }

        /// <summary>弹出设置对话框。</summary>
        private void ShowSettings()
        {
            using XuSettingsDialog dlg = new XuSettingsDialog(_settings); // 对话框
            if (dlg.ShowDialog(this) == DialogResult.OK)
            {
                _settings.Save(); ApplyTheme(); ApplySettings(); // 保存并应用
                if (_source != null) { _previewSource = _source.FitPreview(_settings.PreviewEdge); _viewer.SetImage(_previewSource, _previewSource); ScheduleRender(); } // 重建预览
            }
        }

        // 内部：颜色选择。
        private void PickColor(ref int target, string title)
        {
            using ColorDialog dlg = new ColorDialog { FullOpen = true }; // 颜色框
            int old = target; target = old;          // 备份
            if (dlg.ShowDialog(this) == DialogResult.OK)
            {
                BeforeChange();                      // 撤销
                target = unchecked((int)0xFF000000) | (dlg.Color.R << 16) | (dlg.Color.G << 8) | dlg.Color.B; // ARGB
                ScheduleRender();                    // 渲染
            }
        }

        // ---------------------------------------------------------------------
        // 预设
        // ---------------------------------------------------------------------

        // 内部：刷新预设列表。
        private void RefreshPresetList()
        {
            if (_presetList == null) return;         // 防空
            _presetList.Items.Clear();               // 清空
            foreach (string n in XuPresets.PresetNames()) _presetList.Items.Add(n); // 填充
            if (_presetList.Items.Count > 0) _presetList.SelectedIndex = 0; // 默认选第一个
        }

        // 内部：套用预设。
        private void ApplyPresetByName(string name)
        {
            XuParams p = XuPresets.ByName(name, out bool found); // 查
            if (!found) { MessageBox.Show("找不到预设：" + name, "预设"); return; } // 失败
            BeforeChange();                          // 撤销
            p.WmEnabled = _params.WmEnabled; p.WmText = _params.WmText; // 保留水印设置
            _params = p;                             // 应用
            RefreshAll(); ScheduleRender(); UpdateInfo(); // 刷新
            _statusLabel.Text = "已套用预设：" + name; // 状态
        }

        // 内部：保存预设。
        private void SavePresetDialog()
        {
            string name = Prompt("保存预设", "请输入预设名称：", "我的预设"); // 输入
            if (string.IsNullOrWhiteSpace(name)) return; // 取消
            if (XuPresets.Save(name, _params, out string error)) { RefreshPresetList(); _statusLabel.Text = "已保存预设：" + name; } // 成功
            else MessageBox.Show("保存失败：" + error, "预设"); // 失败
        }

        // 内部：删除预设。
        private void DeletePreset()
        {
            if (_presetList.SelectedItem == null) return; // 未选
            string name = _presetList.SelectedItem.ToString(); // 名称
            if (MessageBox.Show("确定删除预设“" + name + "”？", "删除预设", MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return; // 确认
            if (XuPresets.Delete(name, out string error)) { RefreshPresetList(); _statusLabel.Text = "已删除预设：" + name; } // 成功
            else MessageBox.Show(error, "删除预设"); // 失败
        }

        // 内部：导入预设。
        private void ImportPreset()
        {
            using OpenFileDialog dlg = new OpenFileDialog { Filter = "预设 JSON|*.json" }; // 对话框
            if (dlg.ShowDialog(this) != DialogResult.OK) return; // 取消
            if (!XuPresets.ImportFile(dlg.FileName, out string name, out XuParams p, out string error)) { MessageBox.Show("导入失败：" + error, "预设"); return; } // 失败
            if (XuPresets.Save(string.IsNullOrWhiteSpace(name) ? "导入预设" : name, p, out error)) { RefreshPresetList(); _statusLabel.Text = "已导入预设：" + name; } // 保存
            else MessageBox.Show("导入后保存失败：" + error, "预设"); // 失败
        }

        // 内部：导出预设。
        private void ExportPreset()
        {
            if (_presetList.SelectedItem == null) return; // 未选
            string name = _presetList.SelectedItem.ToString(); // 名称
            XuParams p = XuPresets.ByName(name, out bool found); if (!found) return; // 查
            using SaveFileDialog dlg = new SaveFileDialog { Filter = "预设 JSON|*.json", FileName = name + ".json" }; // 对话框
            if (dlg.ShowDialog(this) != DialogResult.OK) return; // 取消
            if (XuPresets.ExportFile(name, p, dlg.FileName, out string error)) _statusLabel.Text = "已导出预设：" + dlg.FileName; // 成功
            else MessageBox.Show("导出失败：" + error, "预设"); // 失败
        }

        // 内部：简易输入框。
        private string Prompt(string title, string label, string def)
        {
            using Form f = new Form { Text = title, ClientSize = new Size(380, 140), StartPosition = FormStartPosition.CenterParent, FormBorderStyle = FormBorderStyle.FixedDialog, MaximizeBox = false, MinimizeBox = false }; // 窗体
            Label l = new Label { Text = label, Left = 16, Top = 18, Width = 340 }; // 标签
            TextBox t = new TextBox { Text = def, Left = 16, Top = 44, Width = 340 }; // 输入
            Button ok = new Button { Text = "确定", DialogResult = DialogResult.OK, Left = 190, Top = 86, Width = 80, FlatStyle = FlatStyle.Flat }; // 确定
            Button cancel = new Button { Text = "取消", DialogResult = DialogResult.Cancel, Left = 280, Top = 86, Width = 80, FlatStyle = FlatStyle.Flat }; // 取消
            f.Controls.Add(l); f.Controls.Add(t); f.Controls.Add(ok); f.Controls.Add(cancel); f.AcceptButton = ok; f.CancelButton = cancel; // 加入
            return f.ShowDialog(this) == DialogResult.OK ? t.Text : null; // 返回
        }

        // ---------------------------------------------------------------------
        // 快捷键
        // ---------------------------------------------------------------------

        private void OnKeyDown(object sender, KeyEventArgs e)
        {
            if (e.Control && e.KeyCode == Keys.O) { OpenFileDialog(); e.SuppressKeyPress = true; } // 打开
            else if (e.Control && e.KeyCode == Keys.S) { SaveImage(e.Shift); e.SuppressKeyPress = true; } // 保存
            else if (e.Control && e.KeyCode == Keys.E) { QuickExport(); e.SuppressKeyPress = true; } // 导出
            else if (e.Control && e.KeyCode == Keys.B) { ShowBatch(); e.SuppressKeyPress = true; } // 批处理
            else if (e.Control && e.KeyCode == Keys.Z) { Undo(); e.SuppressKeyPress = true; } // 撤销
            else if (e.Control && e.KeyCode == Keys.Y) { Redo(); e.SuppressKeyPress = true; } // 重做
            else if (e.Control && e.KeyCode == Keys.D0) { _viewer.Fit(); e.SuppressKeyPress = true; } // 适应
            else if (e.Control && e.KeyCode == Keys.D1) { _viewer.ActualSize(); e.SuppressKeyPress = true; } // 100%
            else if (e.Control && (e.KeyCode == Keys.Oemplus || e.KeyCode == Keys.Add)) { _viewer.ZoomAt(new Point(Width / 2, Height / 2), 1.2); e.SuppressKeyPress = true; } // 放大
            else if (e.Control && (e.KeyCode == Keys.OemMinus || e.KeyCode == Keys.Subtract)) { _viewer.ZoomAt(new Point(Width / 2, Height / 2), 1 / 1.2); e.SuppressKeyPress = true; } // 缩小
            else if (e.Control && e.KeyCode == Keys.Oemcomma) { ShowSettings(); e.SuppressKeyPress = true; } // 设置
            else if (e.Control && e.Alt && e.KeyCode == Keys.C) { CopySettings(); e.SuppressKeyPress = true; } // 复制设置
            else if (e.Control && e.Alt && e.KeyCode == Keys.V) { PasteSettings(); e.SuppressKeyPress = true; } // 粘贴设置
            else if (e.KeyCode == Keys.F11) { ToggleFullscreen(); e.SuppressKeyPress = true; } // 全屏
            else if (e.KeyCode == Keys.OemPipe || e.KeyCode == Keys.OemBackslash) { ToggleCompare(); e.SuppressKeyPress = true; } // 对比
            else if (e.KeyCode == Keys.W) { TogglePick(); e.SuppressKeyPress = true; } // 吸管
            else if (e.KeyCode == Keys.F) { DetectFace(); e.SuppressKeyPress = true; } // 人脸
            else if (e.KeyCode == Keys.Left) { if (_index > 0) OpenIndex(_index - 1); e.SuppressKeyPress = true; } // 上一张
            else if (e.KeyCode == Keys.Right) { if (_index >= 0 && _index < _files.Count - 1) OpenIndex(_index + 1); e.SuppressKeyPress = true; } // 下一张
        }
    }

    // 一个极小的扩展：给 XuParams 一个空方法占位（保留构造顺序，避免误删）。
    internal static class XuParamsExtensions
    {
        /// <summary>占位方法：真实主题逻辑在 XuMainForm.ApplyTheme 中。</summary>
        public static void ThemeRemember(this XuParams p) { }
    }
}
