// =============================================================================
// XuDialogs.cs —— 对话框与持久化：关于、设置、导出、批量
// 作者：徐某
// 说明：设置存 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json；
//       导出对话框承载格式/质量/尺寸/16 位/LUT/水印；批量对话框逐张执行并报进度。
// =============================================================================
using System;                                   // 基础
using System.Collections.Generic;               // List
using System.Drawing;                           // 颜色
using System.IO;                                // 文件
using System.Text.Json;                         // JSON
using System.Text.Json.Nodes;                   // 节点
using System.Threading.Tasks;                   // 后台任务
using System.Windows.Forms;                     // 控件

namespace XuVision                            // 命名空间
{
    /// <summary>持久化设置。</summary>
    public class XuSettingsData
    {
        /// <summary>主题索引 0..7。</summary>
        public int Theme = 1;
        /// <summary>玻璃不透明度 30..100。</summary>
        public int GlassOpacity = 82;
        /// <summary>预览长边。</summary>
        public int PreviewEdge = 1400;
        /// <summary>线程数（0=自动）。</summary>
        public int Threads = 0;
        /// <summary>撤销层数。</summary>
        public int UndoLevels = 60;
        /// <summary>默认导出目录。</summary>
        public string ExportDir = "";
        /// <summary>最近文件。</summary>
        public List<string> Recent = new List<string>();
        /// <summary>窗口宽。</summary>
        public int WindowWidth = 1360;
        /// <summary>窗口高。</summary>
        public int WindowHeight = 860;

        // 内部：设置文件路径。
        private static string FilePath()
        {
            string dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "XuMou Studio", "XuVisionStudio"); // 目录
            Directory.CreateDirectory(dir);      // 创建
            return Path.Combine(dir, "settings.json"); // 文件
        }

        /// <summary>读取设置；失败返回默认。</summary>
        public static XuSettingsData Load()
        {
            try
            {
                string path = FilePath();        // 路径
                if (!File.Exists(path)) return new XuSettingsData(); // 不存在
                JsonNode node = JsonNode.Parse(File.ReadAllText(path)); // 解析
                if (node is not JsonObject o) return new XuSettingsData(); // 非法
                XuSettingsData d = new XuSettingsData(); // 默认
                d.Theme = o["theme"]?.GetValue<int>() ?? d.Theme; // 主题
                d.GlassOpacity = o["glassOpacity"]?.GetValue<int>() ?? d.GlassOpacity;
                d.PreviewEdge = o["previewEdge"]?.GetValue<int>() ?? d.PreviewEdge;
                d.Threads = o["threads"]?.GetValue<int>() ?? d.Threads;
                d.UndoLevels = o["undoLevels"]?.GetValue<int>() ?? d.UndoLevels;
                d.ExportDir = o["exportDir"]?.GetValue<string>() ?? d.ExportDir;
                d.WindowWidth = o["windowWidth"]?.GetValue<int>() ?? d.WindowWidth;
                d.WindowHeight = o["windowHeight"]?.GetValue<int>() ?? d.WindowHeight;
                if (o["recent"] is JsonArray ra) foreach (JsonNode r in ra) d.Recent.Add(r.GetValue<string>()); // 最近文件
                return d;                        // 返回
            }
            catch { return new XuSettingsData(); } // 失败给默认
        }

        /// <summary>保存设置。</summary>
        public void Save()
        {
            try
            {
                JsonObject o = new JsonObject(); // 根
                o["theme"] = Theme; o["glassOpacity"] = GlassOpacity; o["previewEdge"] = PreviewEdge;
                o["threads"] = Threads; o["undoLevels"] = UndoLevels; o["exportDir"] = ExportDir ?? "";
                o["windowWidth"] = WindowWidth; o["windowHeight"] = WindowHeight;
                JsonArray recent = new JsonArray(); foreach (string r in Recent) recent.Add(r); // 最近文件
                o["recent"] = recent;            // 挂上
                File.WriteAllText(FilePath(), o.ToJsonString(new JsonSerializerOptions { WriteIndented = true })); // 写
            }
            catch { /* 保存失败不影响使用 */ }
        }
    }

    /// <summary>关于对话框：唯一公开出现作者署名的地方。</summary>
    public class XuAboutDialog : Form
    {
        /// <summary>构造。</summary>
        public XuAboutDialog()
        {
            Text = "关于 光影工坊 XuVision Studio（C# 版）"; // 标题
            StartPosition = FormStartPosition.CenterParent; // 居中
            ClientSize = new Size(560, 420);     // 尺寸
            BackColor = Color.FromArgb(26, 30, 38); // 深色
            ForeColor = Color.Gainsboro;         // 文字
            Font = new Font("Microsoft YaHei", 10); // 字体
            Label title = new Label { Text = "光影工坊 XuVision Studio", Font = new Font("Microsoft YaHei", 20, FontStyle.Bold), ForeColor = Color.White, AutoSize = true, Left = 24, Top = 20 }; // 标题
            Label author = new Label { Text = "作者：徐某", Font = new Font("Microsoft YaHei", 12, FontStyle.Bold), ForeColor = Color.FromArgb(120, 190, 255), AutoSize = true, Left = 24, Top = 66 }; // 署名
            string body = "版本 1.0.0（C# / .NET 10 WinForms 单文件版）\n\n" +
                          "一款参数化、非破坏性专业图像处理器：\n" +
                          "RAW 预览兜底 · 15 款胶片/7 款相纸 · 曲线 · HSL 八色区\n" +
                          "光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印\n" +
                          "批处理 · 预设 · 8 套主题 · 33³ .cube LUT 导出\n\n" +
                          "零第三方图像库：全部像素算法为手写实现。\n" +
                          "设置与预设目录：%APPDATA%\\XuMou Studio\\XuVisionStudio\n\n" +
                          "快捷键：Ctrl+O/S/E/B/Z/Y，\\ 对比，W 吸管，F 人脸，F11 全屏。\n\n" +
                          "免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。"; // 正文
            Label text = new Label { Text = body, AutoSize = false, Width = 510, Height = 280, Left = 24, Top = 104, ForeColor = Color.Gainsboro }; // 正文
            Button ok = new Button { Text = "知道了", DialogResult = DialogResult.OK, Width = 110, Height = 34, Left = 424, Top = 370, FlatStyle = FlatStyle.Flat, BackColor = Color.FromArgb(58, 96, 146), ForeColor = Color.White }; // 按钮
            Controls.Add(title); Controls.Add(author); Controls.Add(text); Controls.Add(ok); // 加入
            AcceptButton = ok;                   // 回车关闭
        }
    }

    /// <summary>设置对话框。</summary>
    public class XuSettingsDialog : Form
    {
        /// <summary>编辑后的设置。</summary>
        public XuSettingsData Data;
        /// <summary>构造。</summary>
        public XuSettingsDialog(XuSettingsData data)
        {
            Data = data;                          // 共享引用
            Text = "首选项";                       // 标题
            StartPosition = FormStartPosition.CenterParent; // 居中
            ClientSize = new Size(520, 380);      // 尺寸
            BackColor = Color.FromArgb(26, 30, 38); // 背景
            ForeColor = Color.Gainsboro;
            Font = new Font("Microsoft YaHei", 10);
            string[] themes = { "透明浅玻璃", "午夜深玻璃", "简约浅玻璃", "玫瑰晨光", "森林翡翠", "极简纯白", "极简深空", "蓝紫霓虹" }; // 主题
            Label l1 = new Label { Text = "主题", Left = 24, Top = 26, Width = 120, ForeColor = Color.Gainsboro }; // 标签
            ComboBox theme = new ComboBox { Left = 150, Top = 22, Width = 320, DropDownStyle = ComboBoxStyle.DropDownList }; // 下拉
            theme.Items.AddRange(themes); theme.SelectedIndex = XuMath.ClampInt(Data.Theme, 0, 7); // 初值
            theme.SelectedIndexChanged += (s, e) => Data.Theme = theme.SelectedIndex; // 更新
            NumericUpDown preview = new NumericUpDown { Left = 150, Top = 62, Width = 120, Minimum = 320, Maximum = 6000, Value = XuMath.ClampInt(Data.PreviewEdge, 320, 6000) }; // 预览
            preview.ValueChanged += (s, e) => Data.PreviewEdge = (int)preview.Value;
            NumericUpDown threads = new NumericUpDown { Left = 150, Top = 102, Width = 120, Minimum = 0, Maximum = 128, Value = XuMath.ClampInt(Data.Threads, 0, 128) }; // 线程
            threads.ValueChanged += (s, e) => Data.Threads = (int)threads.Value;
            NumericUpDown undo = new NumericUpDown { Left = 150, Top = 142, Width = 120, Minimum = 10, Maximum = 300, Value = XuMath.ClampInt(Data.UndoLevels, 10, 300) }; // 撤销
            undo.ValueChanged += (s, e) => Data.UndoLevels = (int)undo.Value;
            TrackBar glass = new TrackBar { Left = 150, Top = 178, Width = 280, Minimum = 30, Maximum = 100, Value = XuMath.ClampInt(Data.GlassOpacity, 30, 100), TickStyle = TickStyle.None }; // 玻璃
            glass.ValueChanged += (s, e) => Data.GlassOpacity = glass.Value;
            Controls.Add(l1); Controls.Add(theme);
            Controls.Add(new Label { Text = "预览长边", Left = 24, Top = 66, Width = 120, ForeColor = Color.Gainsboro }); Controls.Add(preview);
            Controls.Add(new Label { Text = "线程数(0=自动)", Left = 24, Top = 106, Width = 120, ForeColor = Color.Gainsboro }); Controls.Add(threads);
            Controls.Add(new Label { Text = "撤销层数", Left = 24, Top = 146, Width = 120, ForeColor = Color.Gainsboro }); Controls.Add(undo);
            Controls.Add(new Label { Text = "玻璃不透明度", Left = 24, Top = 182, Width = 120, ForeColor = Color.Gainsboro }); Controls.Add(glass);
            Button ok = new Button { Text = "确定", DialogResult = DialogResult.OK, Left = 380, Top = 320, Width = 110, Height = 34, FlatStyle = FlatStyle.Flat, BackColor = Color.FromArgb(58, 96, 146), ForeColor = Color.White }; // 确定
            Controls.Add(ok); AcceptButton = ok;  // 加入
        }
    }

    /// <summary>导出设置。</summary>
    public class XuExportOptions
    {
        /// <summary>输出路径。</summary>
        public string Path = "";
        /// <summary>格式 jpg/png/bmp/tif。</summary>
        public string Format = "jpg";
        /// <summary>JPEG 质量。</summary>
        public int Quality = 95;
        /// <summary>是否缩放。</summary>
        public bool Resize = false;
        /// <summary>目标宽。</summary>
        public int Width = 0;
        /// <summary>目标高。</summary>
        public int Height = 0;
        /// <summary>保持宽高比。</summary>
        public bool KeepAspect = true;
        /// <summary>16 位 TIFF。</summary>
        public bool SixteenBit = false;
        /// <summary>同时导出 LUT。</summary>
        public bool ExportLut = false;
        /// <summary>LUT 路径。</summary>
        public string LutPath = "";
    }

    /// <summary>导出对话框。</summary>
    public class XuExportDialog : Form
    {
        /// <summary>用户确认后的选项。</summary>
        public XuExportOptions Options = new XuExportOptions();
        /// <summary>构造。</summary>
        public XuExportDialog(string sourcePath, XuParams p, string defaultDir)
        {
            Text = "导出";                        // 标题
            StartPosition = FormStartPosition.CenterParent; // 居中
            ClientSize = new Size(560, 470);      // 尺寸
            BackColor = Color.FromArgb(26, 30, 38); ForeColor = Color.Gainsboro; // 样式
            Font = new Font("Microsoft YaHei", 10);
            string baseName = Path.GetFileNameWithoutExtension(sourcePath ?? "image"); // 基础名
            string suggest = XuEngine.BuildExportFileName(p.ExportFileNamePattern, sourcePath ?? "image.jpg", p, 1); // 模板名
            if (string.IsNullOrWhiteSpace(suggest)) suggest = baseName; // 防空
            TextBox path = new TextBox { Left = 24, Top = 22, Width = 400, Text = Path.Combine(defaultDir ?? "", suggest + "." + p.ExportFormat) }; // 路径
            Button browse = new Button { Text = "浏览…", Left = 432, Top = 20, Width = 104, Height = 26, FlatStyle = FlatStyle.Flat }; // 浏览
            browse.Click += (s, e) =>
            {
                using SaveFileDialog dlg = new SaveFileDialog { Filter = "JPEG|*.jpg|PNG|*.png|BMP|*.bmp|TIFF|*.tif", FileName = Path.GetFileName(path.Text) }; // 保存框
                if (dlg.ShowDialog() == DialogResult.OK) path.Text = dlg.FileName; // 更新路径
            };
            ComboBox format = new ComboBox { Left = 24, Top = 60, Width = 140, DropDownStyle = ComboBoxStyle.DropDownList }; // 格式
            format.Items.AddRange(new object[] { "jpg", "png", "bmp", "tif" }); format.SelectedItem = p.ExportFormat; // 初值
            NumericUpDown quality = new NumericUpDown { Left = 200, Top = 60, Width = 90, Minimum = 1, Maximum = 100, Value = p.ExportQuality }; // 质量
            CheckBox sixteen = new CheckBox { Text = "16 位 TIFF", Left = 310, Top = 62, Width = 120, ForeColor = Color.Gainsboro }; // 16 位
            CheckBox resize = new CheckBox { Text = "输出尺寸", Left = 24, Top = 100, Width = 100, ForeColor = Color.Gainsboro }; // 缩放
            NumericUpDown width = new NumericUpDown { Left = 130, Top = 98, Width = 90, Minimum = 0, Maximum = 30000, Value = 0 }; // 宽
            NumericUpDown height = new NumericUpDown { Left = 230, Top = 98, Width = 90, Minimum = 0, Maximum = 30000, Value = 0 }; // 高
            CheckBox keep = new CheckBox { Text = "保持比例", Left = 330, Top = 100, Width = 110, Checked = true, ForeColor = Color.Gainsboro }; // 比例
            CheckBox lut = new CheckBox { Text = "同时导出 33³ .cube LUT", Left = 24, Top = 136, Width = 260, ForeColor = Color.Gainsboro }; // LUT
            TextBox lutPath = new TextBox { Left = 290, Top = 134, Width = 246, Text = Path.Combine(defaultDir ?? "", suggest + ".cube") }; // LUT 路径
            Label wm = new Label { Text = "水印设置请到左侧“特效”页签底部；导出会沿用当前参数。", Left = 24, Top = 172, Width = 510, ForeColor = Color.FromArgb(150, 170, 190) }; // 提示
            Button ok = new Button { Text = "导出", Left = 320, Top = 410, Width = 100, Height = 34, DialogResult = DialogResult.OK, FlatStyle = FlatStyle.Flat, BackColor = Color.FromArgb(58, 96, 146), ForeColor = Color.White }; // 确定
            Button cancel = new Button { Text = "取消", Left = 432, Top = 410, Width = 100, Height = 34, DialogResult = DialogResult.Cancel, FlatStyle = FlatStyle.Flat }; // 取消
            ok.Click += (s, e) =>
            {
                Options.Path = path.Text; Options.Format = format.SelectedItem?.ToString() ?? "jpg";
                Options.Quality = (int)quality.Value; Options.Resize = resize.Checked;
                Options.Width = (int)width.Value; Options.Height = (int)height.Value; Options.KeepAspect = keep.Checked;
                Options.SixteenBit = sixteen.Checked; Options.ExportLut = lut.Checked; Options.LutPath = lutPath.Text;
            };
            Controls.Add(new Label { Text = "输出文件", Left = 24, Top = 4, ForeColor = Color.Gainsboro }); Controls.Add(path); Controls.Add(browse);
            Controls.Add(new Label { Text = "格式 / 质量", Left = 24, Top = 44, ForeColor = Color.Gainsboro }); Controls.Add(format); Controls.Add(quality); Controls.Add(sixteen);
            Controls.Add(resize); Controls.Add(width); Controls.Add(height); Controls.Add(keep);
            Controls.Add(lut); Controls.Add(lutPath); Controls.Add(wm); Controls.Add(ok); Controls.Add(cancel);
            AcceptButton = ok; CancelButton = cancel; // 快捷键
        }
    }

    /// <summary>批量处理对话框：加入文件、套预设、统一输出、逐张进度。</summary>
    public class XuBatchDialog : Form
    {
        private readonly List<string> _files = new List<string>(); // 待处理
        private readonly ListBox _list = new ListBox();            // 列表
        private readonly ComboBox _preset = new ComboBox();        // 预设
        private readonly TextBox _dir = new TextBox();             // 输出目录
        private readonly ComboBox _format = new ComboBox();        // 格式
        private readonly NumericUpDown _quality = new NumericUpDown(); // 质量
        private readonly ProgressBar _progress = new ProgressBar();    // 进度
        private readonly Label _log = new Label();                 // 日志
        private readonly XuParams _current;                        // 当前参数
        private readonly string _defaultDir;                       // 默认目录
        /// <summary>构造。</summary>
        public XuBatchDialog(XuParams current, string defaultDir)
        {
            _current = current.Clone(); _defaultDir = defaultDir;  // 保存
            Text = "批量处理"; StartPosition = FormStartPosition.CenterParent; // 标题
            ClientSize = new Size(680, 520); BackColor = Color.FromArgb(26, 30, 38); ForeColor = Color.Gainsboro; // 样式
            Font = new Font("Microsoft YaHei", 10);
            _list.Left = 24; _list.Top = 30; _list.Width = 380; _list.Height = 200; // 列表
            _list.BackColor = Color.FromArgb(20, 24, 32); _list.ForeColor = Color.Gainsboro; _list.BorderStyle = BorderStyle.FixedSingle;
            Button add = new Button { Text = "加入文件…", Left = 420, Top = 30, Width = 110, FlatStyle = FlatStyle.Flat }; // 加文件
            add.Click += (s, e) => { using OpenFileDialog dlg = new OpenFileDialog { Multiselect = true, Filter = "图片|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif|所有文件|*.*" }; if (dlg.ShowDialog() == DialogResult.OK) { _files.AddRange(dlg.FileNames); RefreshList(); } };
            Button addFolder = new Button { Text = "加入文件夹…", Left = 420, Top = 66, Width = 110, FlatStyle = FlatStyle.Flat }; // 加文件夹
            addFolder.Click += (s, e) => { using FolderBrowserDialog dlg = new FolderBrowserDialog(); if (dlg.ShowDialog() == DialogResult.OK) { foreach (string f in Directory.GetFiles(dlg.SelectedPath)) if (IsImage(f)) _files.Add(f); RefreshList(); } };
            Button clear = new Button { Text = "清空", Left = 420, Top = 102, Width = 110, FlatStyle = FlatStyle.Flat }; // 清空
            clear.Click += (s, e) => { _files.Clear(); RefreshList(); };
            Label pl = new Label { Text = "套用预设", Left = 24, Top = 246, Width = 90, ForeColor = Color.Gainsboro }; // 预设标签
            _preset.Left = 120; _preset.Top = 242; _preset.Width = 200; _preset.DropDownStyle = ComboBoxStyle.DropDownList; // 预设
            _preset.Items.Add("（使用当前调整）"); foreach (string n in XuPresets.PresetNames()) _preset.Items.Add(n); _preset.SelectedIndex = 0;
            Label dl = new Label { Text = "输出目录", Left = 24, Top = 282, Width = 90, ForeColor = Color.Gainsboro }; // 目录
            _dir.Left = 120; _dir.Top = 278; _dir.Width = 300; _dir.Text = defaultDir ?? ""; // 目录框
            Button dirButton = new Button { Text = "…", Left = 428, Top = 276, Width = 40, FlatStyle = FlatStyle.Flat }; // 目录按钮
            dirButton.Click += (s, e) => { using FolderBrowserDialog dlg = new FolderBrowserDialog(); if (dlg.ShowDialog() == DialogResult.OK) _dir.Text = dlg.SelectedPath; };
            Label fl = new Label { Text = "格式/质量", Left = 24, Top = 318, Width = 90, ForeColor = Color.Gainsboro }; // 格式
            _format.Left = 120; _format.Top = 314; _format.Width = 120; _format.DropDownStyle = ComboBoxStyle.DropDownList; // 格式
            _format.Items.AddRange(new object[] { "jpg", "png", "bmp", "tif" }); _format.SelectedItem = _current.ExportFormat;
            _quality.Left = 260; _quality.Top = 314; _quality.Width = 90; _quality.Minimum = 1; _quality.Maximum = 100; _quality.Value = _current.ExportQuality; // 质量
            _progress.Left = 24; _progress.Top = 356; _progress.Width = 620; _progress.Height = 22; // 进度
            _log.Left = 24; _log.Top = 388; _log.Width = 620; _log.Height = 60; _log.ForeColor = Color.FromArgb(150, 200, 240); // 日志
            Button run = new Button { Text = "开始处理", Left = 440, Top = 460, Width = 110, Height = 36, FlatStyle = FlatStyle.Flat, BackColor = Color.FromArgb(58, 96, 146), ForeColor = Color.White }; // 运行
            Button close = new Button { Text = "关闭", Left = 560, Top = 460, Width = 84, Height = 36, FlatStyle = FlatStyle.Flat }; // 关闭
            run.Click += async (s, e) => { await RunBatchAsync(); }; // 异步执行
            close.Click += (s, e) => Close(); // 关闭
            Controls.Add(_list); Controls.Add(add); Controls.Add(addFolder); Controls.Add(clear);
            Controls.Add(pl); Controls.Add(_preset); Controls.Add(dl); Controls.Add(_dir); Controls.Add(dirButton);
            Controls.Add(fl); Controls.Add(_format); Controls.Add(_quality); Controls.Add(_progress); Controls.Add(_log);
            Controls.Add(run); Controls.Add(close);
        }
        // 内部：刷新列表。
        private void RefreshList()
        {
            _list.Items.Clear();                  // 清空
            foreach (string f in _files) _list.Items.Add(Path.GetFileName(f)); // 显示文件名
            _log.Text = "共 " + _files.Count + " 张"; // 计数
        }
        // 内部：判断图片扩展名。
        private static bool IsImage(string f)
        {
            string e = Path.GetExtension(f).ToLowerInvariant(); // 扩展名
            return e == ".jpg" || e == ".jpeg" || e == ".png" || e == ".bmp" || e == ".tif" || e == ".tiff" || e == ".gif" || e == ".webp"; // 常见格式
        }
        // 内部：执行批量。
        private async Task RunBatchAsync()
        {
            if (_files.Count == 0) { MessageBox.Show("请先加入文件", "批量", MessageBoxButtons.OK, MessageBoxIcon.Information); return; } // 校验
            XuParams p = _current;                 // 参数
            if (_preset.SelectedIndex > 0)         // 套预设
            {
                bool found;
                p = XuPresets.ByName(_preset.SelectedItem.ToString(), out found);
                if (!found) p = _current.Clone();  // 回退
            }
            else p = _current.Clone();             // 当前
            string dir = string.IsNullOrWhiteSpace(_dir.Text) ? _defaultDir : _dir.Text; // 目录
            Directory.CreateDirectory(dir);        // 确保存在
            string format = _format.SelectedItem?.ToString() ?? "jpg"; // 格式
            int quality = (int)_quality.Value;     // 质量
            _progress.Maximum = _files.Count; _progress.Value = 0; // 进度
            int index = 0;                          // 序号
            foreach (string file in _files)        // 逐张
            {
                index++;                           // 计数
                try
                {
                    _log.Text = "处理 " + Path.GetFileName(file) + " …"; // 日志
                    XuBitmap src = await Task.Run(() => XuBitmap.FromFile(file)); // 读取
                    XuBitmap outBmp = await Task.Run(() => XuEngine.RenderPipeline(src, p, false, out _)); // 渲染
                    string name = XuEngine.BuildExportFileName(p.ExportFileNamePattern, file, p, index); // 文件名
                    string path = Path.Combine(dir, name + "." + format); // 完整路径
                    await Task.Run(() => outBmp.Save(path, format, quality)); // 保存
                }
                catch (Exception ex) { _log.Text = "失败：" + Path.GetFileName(file) + " — " + ex.Message; } // 错误
                _progress.Value = index;           // 进度
            }
            _log.Text = "批量完成：共 " + _files.Count + " 张，输出到 " + dir; // 完成
            MessageBox.Show("批量处理完成。\n输出目录：" + dir, "批量", MessageBoxButtons.OK, MessageBoxIcon.Information); // 提示
        }
    }
}
