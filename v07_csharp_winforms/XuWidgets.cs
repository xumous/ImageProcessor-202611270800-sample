// =============================================================================
// XuWidgets.cs —— 自定义控件：滑块行、直方图、曲线编辑器、查看器、胶片条
// 作者：徐某
// 为什么自绘：WinForms 自带控件太朴素，徐某想让界面有“暗房”味道，
// 于是把直方图、曲线、胶片条都用 OnPaint 亲手画出来，主题色一变就整体协调。
// =============================================================================
using System;                                   // 基础
using System.Collections.Generic;               // List
using System.Drawing;                           // 绘制
using System.Drawing.Drawing2D;                 // 插值/抗锯齿
using System.Drawing.Imaging;                   // 像素格式
using System.Windows.Forms;                     // 控件基类

namespace XuVision                            // 命名空间
{
    /// <summary>一行参数控件：标题 + 滑块 + 数值。所有页签都靠它拼装。</summary>
    public class XuSliderRow : Panel
    {
        /// <summary>数值变化事件（新值）。</summary>
        public event Action<double> ValueChanged;
        private readonly Label _title;           // 标题
        private readonly TrackBar _bar;          // 滑块
        private readonly Label _value;           // 数值
        private readonly double _min, _max, _step; // 范围
        private readonly int _decimals;          // 小数位
        private bool _suppress;                  // 抑制事件，程序设值时不触发

        /// <summary>构造一行滑块。</summary>
        public XuSliderRow(string title, double min, double max, double step, double value, int decimals, Action<double> onChange)
        {
            _min = min; _max = max; _step = Math.Max(1e-6, step); _decimals = decimals; // 保存参数
            Height = 48;                          // 行高
            Dock = DockStyle.Top;                 // 自上而下排列
            BackColor = Color.Transparent;        // 透明背景
            _title = new Label { Text = title, AutoSize = false, Width = 92, Height = 22, Left = 2, Top = 2, ForeColor = Color.Gainsboro }; // 标题
            _value = new Label { Text = Format(value), AutoSize = false, Width = 56, Height = 22, Left = 96, Top = 2, ForeColor = Color.White, TextAlign = ContentAlignment.MiddleRight }; // 数值
            _bar = new TrackBar { Left = 0, Top = 20, Width = 150, Height = 26, Minimum = 0, Maximum = Steps(), TickStyle = TickStyle.None, SmallChange = 1, LargeChange = 5 }; // 滑块
            _bar.Value = ToTrack(value);          // 初始值
            _bar.ValueChanged += (s, e) =>        // 拖动
            {
                if (_suppress) return;            // 程序设值时不回调
                double v = FromTrack(_bar.Value); // 换算
                _value.Text = Format(v);          // 刷新显示
                onChange?.Invoke(v);              // 通知外部
            };
            Controls.Add(_title); Controls.Add(_value); Controls.Add(_bar); // 加入
        }

        /// <summary>程序设置值（不触发回调）。</summary>
        public void SetValue(double v)
        {
            _suppress = true;                     // 抑制
            _bar.Value = ToTrack(v);              // 设滑块
            _value.Text = Format(v);              // 设数值
            _suppress = false;                    // 恢复
        }

        // 内部：总步数。
        private int Steps() { return Math.Max(1, (int)Math.Round((_max - _min) / _step)); }
        // 内部：值 → 滑块刻度。
        private int ToTrack(double v) { return XuMath.ClampInt((int)Math.Round((XuMath.Clamp(v, _min, _max) - _min) / _step), 0, Steps()); }
        // 内部：滑块刻度 → 值。
        private double FromTrack(int t) { return _min + t * _step; }
        // 内部：格式化显示。
        private string Format(double v) { return v.ToString("F" + _decimals); }
    }

    /// <summary>一行开关：复选框。</summary>
    public class XuCheckRow : Panel
    {
        /// <summary>开关变化事件。</summary>
        public event Action<bool> ValueChanged;
        private readonly CheckBox _box;          // 复选框
        /// <summary>构造。</summary>
        public XuCheckRow(string title, bool value, Action<bool> onChange)
        {
            Height = 26; Dock = DockStyle.Top; BackColor = Color.Transparent; // 行样式
            _box = new CheckBox { Text = title, Checked = value, AutoSize = false, Width = 260, Height = 24, Left = 2, Top = 1, ForeColor = Color.Gainsboro }; // 复选框
            _box.CheckedChanged += (s, e) => onChange?.Invoke(_box.Checked); // 回调
            Controls.Add(_box);                  // 加入
        }
        /// <summary>程序设置值。</summary>
        public void SetValue(bool v) { _box.Checked = v; }
    }

    /// <summary>一行下拉框。</summary>
    public class XuComboRow : Panel
    {
        /// <summary>选择变化事件（索引）。</summary>
        public event Action<int> ValueChanged;
        private readonly ComboBox _combo;        // 下拉
        /// <summary>构造。</summary>
        public XuComboRow(string title, string[] items, int index, Action<int> onChange)
        {
            Height = 30; Dock = DockStyle.Top; BackColor = Color.Transparent; // 行样式
            Label label = new Label { Text = title, AutoSize = false, Width = 96, Height = 22, Left = 2, Top = 5, ForeColor = Color.Gainsboro }; // 标题
            _combo = new ComboBox { Left = 100, Top = 3, Width = 170, DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat }; // 下拉
            _combo.Items.AddRange(items);        // 填充
            _combo.SelectedIndex = XuMath.ClampInt(index, 0, Math.Max(0, items.Length - 1)); // 初始
            _combo.SelectedIndexChanged += (s, e) => onChange?.Invoke(_combo.SelectedIndex); // 回调
            Controls.Add(label); Controls.Add(_combo); // 加入
        }
        /// <summary>程序设置索引。</summary>
        public void SetIndex(int i) { _combo.SelectedIndex = XuMath.ClampInt(i, 0, _combo.Items.Count - 1); }
    }

    /// <summary>直方图控件：RGB + 亮度四条曲线叠加。</summary>
    public class XuHistogramControl : Control
    {
        private XuHistogram _data;               // 数据
        /// <summary>构造。</summary>
        public XuHistogramControl()
        {
            DoubleBuffered = true;               // 双缓冲防闪烁
            BackColor = Color.FromArgb(22, 26, 34); // 深色背景
            Height = 130;                        // 默认高
        }
        /// <summary>更新数据并重绘。</summary>
        public void SetData(XuHistogram data) { _data = data; Invalidate(); }
        /// <summary>绘制。</summary>
        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);                     // 基类
            Graphics g = e.Graphics;             // 画笔
            g.SmoothingMode = SmoothingMode.AntiAlias; // 抗锯齿
            g.Clear(BackColor);                  // 清屏
            if (_data == null) return;           // 无数据
            int w = Width, h = Height;           // 尺寸
            int[] r = _data.Red, gr = _data.Green, b = _data.Blue; // 三条曲线
            int max = Math.Max(1, _data.MaxCount); // 归一化
            // 逐列画折线；徐某用低透明度叠加，接近专业软件的观感。
            void DrawCurve(int[] data, Color color)
            {
                using Pen pen = new Pen(color, 1.2f); // 画笔
                PointF[] pts = new PointF[w];         // 折线点
                for (int x = 0; x < w; x++)
                {
                    int idx = x * 256 / Math.Max(1, w); // 对应桶
                    float value = (float)Math.Min(1.0, (double)data[idx] / max); // 归一
                    pts[x] = new PointF(x, h - value * (h - 4) - 2); // 坐标
                }
                g.DrawLines(pen, pts);                // 绘制
            }
            DrawCurve(r, Color.FromArgb(210, 255, 90, 90));  // 红
            DrawCurve(gr, Color.FromArgb(210, 90, 240, 120)); // 绿
            DrawCurve(b, Color.FromArgb(210, 100, 160, 255)); // 蓝
        }
    }

    /// <summary>曲线编辑器：四通道、拖动控制点、右键删除、空白双击新增。</summary>
    public class XuCurveEditor : Control
    {
        /// <summary>曲线点变化事件。</summary>
        public event Action Changed;
        private XuCurveSet _curves;              // 曲线集合
        private int _channel;                    // 当前通道 0 RGB 1 R 2 G 3 B
        private int _drag = -1;                  // 正在拖的点
        /// <summary>构造。</summary>
        public XuCurveEditor()
        {
            DoubleBuffered = true;               // 双缓冲
            BackColor = Color.FromArgb(22, 26, 34); // 背景
            Height = 220;                        // 高
            MouseDown += OnDown;                 // 绑定事件
            MouseMove += OnMove;
            MouseUp += (s, e) => _drag = -1;
        }
        /// <summary>设置曲线数据。</summary>
        public void SetCurves(XuCurveSet curves, int channel)
        {
            _curves = curves; _channel = channel; Invalidate(); // 保存并重绘
        }
        /// <summary>当前通道索引。</summary>
        public int Channel { get => _channel; set { _channel = value; Invalidate(); } }
        // 内部：取当前通道点列表。
        private List<XuCurvePoint> Points()
        {
            if (_curves == null) return null;    // 防空
            return _channel == 1 ? _curves.Red : _channel == 2 ? _curves.Green : _channel == 3 ? _curves.Blue : _curves.Rgb;
        }
        // 内部：控制点坐标 → 屏幕坐标。
        private PointF ToScreen(double x, double y) { return new PointF((float)(x * (Width - 16) + 8), (float)((1 - y) * (Height - 16) + 8)); }
        // 内部：屏幕坐标 → 控制点坐标。
        private PointF ToUnit(Point p) { return new PointF((float)((p.X - 8.0) / Math.Max(1, Width - 16)), (float)(1.0 - (p.Y - 8.0) / Math.Max(1, Height - 16))); }
        /// <summary>绘制。</summary>
        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            Graphics g = e.Graphics;             // 画笔
            g.SmoothingMode = SmoothingMode.AntiAlias; // 抗锯齿
            g.Clear(BackColor);                  // 清屏
            using Pen grid = new Pen(Color.FromArgb(60, 255, 255, 255), 1); // 网格笔
            for (int i = 0; i <= 4; i++)          // 四条竖线
                g.DrawLine(grid, 8 + i * (Width - 16) / 4f, 8, 8 + i * (Width - 16) / 4f, Height - 8);
            for (int i = 0; i <= 4; i++)          // 四条横线
                g.DrawLine(grid, 8, 8 + i * (Height - 16) / 4f, Width - 8, 8 + i * (Height - 16) / 4f);
            List<XuCurvePoint> pts = Points();   // 点
            if (pts == null) return;             // 防空
            // 曲线本体：采样 128 段。
            Color color = _channel == 1 ? Color.FromArgb(255, 90, 90) : _channel == 2 ? Color.FromArgb(90, 240, 120) : _channel == 3 ? Color.FromArgb(100, 160, 255) : Color.White; // 通道色
            using Pen pen = new Pen(color, 1.6f); // 曲线笔
            PointF[] line = new PointF[129];      // 采样点
            for (int i = 0; i <= 128; i++)
            {
                double x = i / 128.0;             // 输入
                line[i] = ToScreen(x, XuParams.SampleCurve(pts, x)); // 屏幕坐标
            }
            g.DrawLines(pen, line);               // 画线
            foreach (XuCurvePoint p in pts)       // 控制点
            {
                PointF s = ToScreen(p.X, p.Y);    // 屏幕坐标
                g.FillEllipse(Brushes.White, s.X - 3, s.Y - 3, 6, 6); // 白点
            }
            g.DrawString(_channel == 0 ? "RGB" : _channel == 1 ? "R" : _channel == 2 ? "G" : "B", Font, Brushes.Gainsboro, 10, 8); // 通道名
        }
        // 内部：找最近的控制点。
        private int Hit(Point p)
        {
            List<XuCurvePoint> pts = Points(); if (pts == null) return -1;
            for (int i = 0; i < pts.Count; i++)
            {
                PointF s = ToScreen(pts[i].X, pts[i].Y); // 屏幕点
                if (Math.Abs(s.X - p.X) <= 7 && Math.Abs(s.Y - p.Y) <= 7) return i; // 命中
            }
            return -1;                            // 未命中
        }
        // 内部：鼠标按下。
        private void OnDown(object sender, MouseEventArgs e)
        {
            List<XuCurvePoint> pts = Points(); if (pts == null) return;
            int hit = Hit(e.Location);            // 命中的点
            if (e.Button == MouseButtons.Right)   // 右键删除
            {
                if (hit > 0 && hit < pts.Count - 1) { pts.RemoveAt(hit); _curves.Enabled = true; Changed?.Invoke(); Invalidate(); } // 保留端点
                return;
            }
            if (hit >= 0) { _drag = hit; return; } // 开始拖动
            if (e.Button == MouseButtons.Left)     // 左键空白新增
            {
                PointF u = ToUnit(e.Location);     // 归一坐标
                pts.Add(new XuCurvePoint(XuMath.Clamp(u.X, 0, 1), XuMath.Clamp(u.Y, 0, 1))); // 新点
                XuParams.NormalizeCurve(pts);      // 排序
                _drag = Hit(e.Location);           // 选中新点
                _curves.Enabled = true;            // 启用曲线
                Changed?.Invoke(); Invalidate();   // 通知
            }
        }
        // 内部：拖动。
        private void OnMove(object sender, MouseEventArgs e)
        {
            if (_drag < 0) return;                // 没在拖
            List<XuCurvePoint> pts = Points(); if (pts == null) return;
            PointF u = ToUnit(e.Location);        // 归一
            double nx = XuMath.Clamp(u.X, 0, 1), ny = XuMath.Clamp(u.Y, 0, 1); // 钳制
            // 端点只允许改 Y，防止曲线乱序。
            if (_drag == 0) nx = 0;
            else if (_drag == pts.Count - 1) nx = 1;
            else nx = XuMath.Clamp(nx, pts[_drag - 1].X + 0.005, pts[_drag + 1].X - 0.005); // 保持顺序
            pts[_drag].X = nx; pts[_drag].Y = ny; // 更新
            _curves.Enabled = true;               // 启用
            Changed?.Invoke(); Invalidate();      // 通知重绘
        }
    }

    /// <summary>查看器：缩放、平移、前后对比分屏、吸管。</summary>
    public class XuViewer : Control
    {
        /// <summary>吸管取样事件（原图归一坐标 + 颜色）。</summary>
        public event Action<double, double, Color> Picked;
        private XuBitmap _image;                 // 当前显示图
        private XuBitmap _original;              // 原图（对比）
        private double _zoom = 1.0;              // 缩放
        private double _offsetX, _offsetY;       // 平移
        private bool _compare;                   // 对比模式
        private bool _panning;                   // 正在平移
        private Point _panStart;                 // 平移起点
        /// <summary>是否吸管模式。</summary>
        public bool PickMode = false;
        /// <summary>构造。</summary>
        public XuViewer()
        {
            DoubleBuffered = true;               // 双缓冲
            BackColor = Color.FromArgb(14, 16, 22); // 深背景
            SetStyle(ControlStyles.ResizeRedraw, true); // 尺寸变化重绘
            MouseWheel += (s, e) => ZoomAt(e.Location, e.Delta > 0 ? 1.15 : 1 / 1.15); // 滚轮缩放
            MouseDown += OnDown;                 // 按下
            MouseMove += OnMove;                 // 移动
            MouseUp += (s, e) => _panning = false; // 松开
            DoubleClick += (s, e) => Fit();      // 双击适应
        }
        /// <summary>设置图像。</summary>
        public void SetImage(XuBitmap image, XuBitmap original)
        {
            _image = image; _original = original; // 保存
            Invalidate();                        // 重绘
        }
        /// <summary>显示模式。</summary>
        public bool Compare { get => _compare; set { _compare = value; Invalidate(); } }
        /// <summary>适应窗口。</summary>
        public void Fit()
        {
            if (_image == null) return;          // 无图
            double sx = (double)(Width - 24) / _image.Width, sy = (double)(Height - 24) / _image.Height; // 比例
            _zoom = Math.Max(0.05, Math.Min(sx, sy)); // 取小
            _offsetX = (Width - _image.Width * _zoom) / 2; // 居中
            _offsetY = (Height - _image.Height * _zoom) / 2;
            Invalidate();                        // 重绘
        }
        /// <summary>100% 显示。</summary>
        public void ActualSize() { _zoom = 1.0; _offsetX = (Width - (_image?.Width ?? 0)) / 2.0; _offsetY = (Height - (_image?.Height ?? 0)) / 2.0; Invalidate(); }
        /// <summary>以某点为中心缩放。</summary>
        public void ZoomAt(Point at, double factor)
        {
            if (_image == null) return;          // 无图
            double old = _zoom;                  // 旧缩放
            _zoom = XuMath.Clamp(_zoom * factor, 0.03, 40); // 更新
            _offsetX = at.X - (at.X - _offsetX) * (_zoom / old); // 保持鼠标点不动
            _offsetY = at.Y - (at.Y - _offsetY) * (_zoom / old);
            Invalidate();                        // 重绘
        }
        /// <summary>绘制。</summary>
        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            Graphics g = e.Graphics;             // 画笔
            g.Clear(BackColor);                  // 清屏
            if (_image == null)                  // 无图提示
            {
                using StringFormat sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center }; // 居中
                g.DrawString("把照片拖进来，或按 Ctrl+O 打开", new Font("Microsoft YaHei", 13), Brushes.Gray, ClientRectangle, sf); // 提示
                return;
            }
            int w = (int)(_image.Width * _zoom), h = (int)(_image.Height * _zoom); // 目标尺寸
            Rectangle dest = new Rectangle((int)_offsetX, (int)_offsetY, Math.Max(1, w), Math.Max(1, h)); // 目标矩形
            g.InterpolationMode = _zoom >= 1 ? InterpolationMode.NearestNeighbor : InterpolationMode.HighQualityBicubic; // 放大不糊
            g.PixelOffsetMode = PixelOffsetMode.Half; // 像素对齐
            using Bitmap bmp = _image.ToBitmap();  // 当前图
            if (_compare && _original != null)     // 对比分屏
            {
                using Bitmap orig = _original.ToBitmap(); // 原图
                int split = dest.Left + dest.Width / 2;   // 分界
                Region left = new Region(new Rectangle(dest.Left, dest.Top, split - dest.Left, dest.Height)); // 左半
                Region right = new Region(new Rectangle(split, dest.Top, dest.Right - split, dest.Height)); // 右半
                g.Clip = left; g.DrawImage(orig, dest);   // 左原图
                g.Clip = right; g.DrawImage(bmp, dest);   // 右效果
                g.ResetClip();                            // 清裁剪
                g.DrawLine(Pens.White, split, dest.Top, split, dest.Bottom); // 分割线
            }
            else
            {
                g.DrawImage(bmp, dest);                  // 普通显示
            }
        }
        // 内部：鼠标按下。
        private void OnDown(object sender, MouseEventArgs e)
        {
            if (_image == null) return;          // 无图
            if (PickMode)                        // 吸管
            {
                double ix = (e.X - _offsetX) / _zoom, iy = (e.Y - _offsetY) / _zoom; // 图坐标
                if (ix >= 0 && iy >= 0 && ix < _image.Width && iy < _image.Height) // 在图内
                {
                    int p = _image.Get((int)ix, (int)iy); // 像素
                    Picked?.Invoke(ix / _image.Width, iy / _image.Height, Color.FromArgb((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF)); // 通知
                }
                return;
            }
            if (e.Button == MouseButtons.Left) { _panning = true; _panStart = e.Location; Cursor = Cursors.Hand; } // 开始平移
        }
        // 内部：拖动平移。
        private void OnMove(object sender, MouseEventArgs e)
        {
            if (!_panning) return;               // 没在拖
            _offsetX += e.X - _panStart.X;       // 平移 x
            _offsetY += e.Y - _panStart.Y;       // 平移 y
            _panStart = e.Location;              // 更新起点
            Invalidate();                        // 重绘
        }
    }

    /// <summary>胶片条：横向缩略图列表，点击切换。</summary>
    public class XuFilmstrip : Control
    {
        /// <summary>点击某张的事件（索引）。</summary>
        public event Action<int> Selected;
        private readonly List<XuBitmap> _thumbs = new List<XuBitmap>(); // 缩略图
        private readonly List<string> _names = new List<string>();      // 名称
        private int _selected = -1;             // 当前
        /// <summary>构造。</summary>
        public XuFilmstrip()
        {
            DoubleBuffered = true;               // 双缓冲
            Height = 78;                         // 高度
            BackColor = Color.FromArgb(20, 24, 32); // 背景
            MouseClick += (s, e) =>              // 点击
            {
                int index = (e.X - 6) / 86;       // 每格 86 像素
                if (index >= 0 && index < _thumbs.Count) { _selected = index; Invalidate(); Selected?.Invoke(index); } // 选中
            };
        }
        /// <summary>设置列表。</summary>
        public void SetItems(List<XuBitmap> thumbs, List<string> names, int selected)
        {
            _thumbs.Clear(); _names.Clear();     // 清空
            _thumbs.AddRange(thumbs); _names.AddRange(names); // 填充
            _selected = selected;                // 选中
            Invalidate();                        // 重绘
        }
        /// <summary>绘制。</summary>
        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            Graphics g = e.Graphics;             // 画笔
            g.Clear(BackColor);                  // 清屏
            for (int i = 0; i < _thumbs.Count; i++) // 逐个
            {
                int x = 6 + i * 86;              // 格位置
                Rectangle box = new Rectangle(x, 6, 78, 60); // 格框
                using Bitmap bmp = _thumbs[i].ToBitmap(); // 缩略图
                double scale = Math.Min(78.0 / bmp.Width, 60.0 / bmp.Height); // 适应
                int tw = Math.Max(1, (int)(bmp.Width * scale)), th = Math.Max(1, (int)(bmp.Height * scale)); // 目标
                g.InterpolationMode = InterpolationMode.HighQualityBicubic; // 平滑
                g.DrawImage(bmp, new Rectangle(x + (78 - tw) / 2, 6 + (60 - th) / 2, tw, th)); // 绘制
                using Pen pen = new Pen(i == _selected ? Color.FromArgb(120, 190, 255) : Color.FromArgb(60, 70, 86), i == _selected ? 2f : 1f); // 边框
                g.DrawRectangle(pen, box);       // 画框
            }
            if (_thumbs.Count == 0)              // 空提示
                g.DrawString("胶片条：打开图片后这里显示缩略图", Font, Brushes.Gray, 10, 28);
        }
    }
}
