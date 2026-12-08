' =============================================================================
' XuWidgets.vb —— 自定义控件：滑块行、直方图、曲线编辑器、查看器、胶片条（作者：徐某）
' 为什么自绘：WinForms 自带控件太朴素，徐某想让界面有“暗房”味道，
' 于是把直方图、曲线、胶片条都用 OnPaint 亲手画出来，主题色一变就整体协调。
' 这些控件都不碰参数语义，只负责“显示 + 把用户动作抛给主窗口”。
' =============================================================================
Imports System                                    ' Math、Action
Imports System.Collections.Generic               ' List(Of T)
Imports System.Drawing                           ' Color / Point / Size / Font
Imports System.Drawing.Drawing2D                 ' SmoothingMode / InterpolationMode
Imports System.Drawing.Imaging                   ' PixelFormat（保留给后续扩展）
Imports System.Windows.Forms                     ' 控件基类

''' <summary>一行参数控件：标题 + 滑块 + 数值。所有页签都靠它拼装。</summary>
Public Class XuSliderRow
    Inherits Panel
    ''' <summary>数值变化事件（新值）。</summary>
    Public Event ValueChanged As Action(Of Double)
    Private ReadOnly _title As Label                 ' 标题
    Private ReadOnly _bar As TrackBar                ' 滑块
    Private ReadOnly _value As Label                 ' 数值
    Private ReadOnly _min As Double, _max As Double, _step As Double   ' 范围
    Private ReadOnly _decimals As Integer            ' 小数位
    Private _suppress As Boolean                     ' 抑制事件，程序设值时不触发

    ''' <summary>构造一行滑块。</summary>
    Public Sub New(title As String, min As Double, max As Double, stepSize As Double, value As Double, decimals As Integer, onChange As Action(Of Double))
        _min = min : _max = max : _step = Math.Max(0.000001, stepSize) : _decimals = decimals   ' 保存参数
        Me.Height = 48                               ' 行高
        Me.Dock = DockStyle.Top                      ' 自上而下排列
        Me.BackColor = Color.Transparent             ' 透明背景
        _title = New Label()                         ' 标题控件
        With _title
            .Text = title : .AutoSize = False : .Width = 92 : .Height = 22 : .Left = 2 : .Top = 2
            .ForeColor = Color.Gainsboro
        End With
        _value = New Label()                         ' 数值控件
        With _value
            .Text = FormatValue(value) : .AutoSize = False : .Width = 56 : .Height = 22 : .Left = 96 : .Top = 2
            .ForeColor = Color.White : .TextAlign = ContentAlignment.MiddleRight
        End With
        _bar = New TrackBar()                        ' 滑块
        With _bar
            .Left = 0 : .Top = 20 : .Width = 150 : .Height = 26
            .Minimum = 0 : .Maximum = Steps() : .TickStyle = TickStyle.None
            .SmallChange = 1 : .LargeChange = 5
        End With
        _bar.Value = ToTrack(value)                  ' 初始值
        AddHandler _bar.ValueChanged,                ' 拖动回调
            Sub(s, e)
                If _suppress Then Return             ' 程序设值时不回调
                Dim v As Double = FromTrack(_bar.Value)   ' 换算
                _value.Text = FormatValue(v)               ' 刷新显示
                RaiseEvent ValueChanged(v)                 ' 通知外部
            End Sub
        Me.Controls.Add(_title) : Me.Controls.Add(_value) : Me.Controls.Add(_bar)   ' 加入
    End Sub

    ''' <summary>程序设置值（不触发回调）。</summary>
    Public Sub SetValue(v As Double)
        _suppress = True                             ' 抑制
        _bar.Value = ToTrack(v)                      ' 设滑块
        _value.Text = FormatValue(v)                 ' 设数值
        _suppress = False                            ' 恢复
    End Sub

    ''' <summary>内部：总步数。</summary>
    Private Function Steps() As Integer
        Return Math.Max(1, CInt(Math.Round((_max - _min) / _step)))
    End Function

    ''' <summary>内部：值 → 滑块刻度。</summary>
    Private Function ToTrack(v As Double) As Integer
        Return XuMath.ClampInt(CInt(Math.Round((XuMath.Clamp(v, _min, _max) - _min) / _step)), 0, Steps())
    End Function

    ''' <summary>内部：滑块刻度 → 值。</summary>
    Private Function FromTrack(t As Integer) As Double
        Return _min + t * _step
    End Function

    ''' <summary>内部：格式化显示（VB 的 Format 是内置函数，所以改名避开）。</summary>
    Private Function FormatValue(v As Double) As String
        Return v.ToString("F" & _decimals)
    End Function
End Class

''' <summary>一行开关：复选框。</summary>
Public Class XuCheckRow
    Inherits Panel
    ''' <summary>开关变化事件。</summary>
    Public Event ValueChanged As Action(Of Boolean)
    Private ReadOnly _box As CheckBox                ' 复选框

    ''' <summary>构造。</summary>
    Public Sub New(title As String, value As Boolean, onChange As Action(Of Boolean))
        Me.Height = 26 : Me.Dock = DockStyle.Top : Me.BackColor = Color.Transparent   ' 行样式
        _box = New CheckBox()                        ' 复选框
        With _box
            .Text = title : .Checked = value : .AutoSize = False
            .Width = 260 : .Height = 24 : .Left = 2 : .Top = 1 : .ForeColor = Color.Gainsboro
        End With
        AddHandler _box.CheckedChanged,
            Sub(s, e)
                If onChange IsNot Nothing Then onChange(_box.Checked)   ' 回调
            End Sub
        Me.Controls.Add(_box)                        ' 加入
    End Sub

    ''' <summary>程序设置值。</summary>
    Public Sub SetValue(v As Boolean)
        _box.Checked = v
    End Sub
End Class

''' <summary>一行下拉框。</summary>
Public Class XuComboRow
    Inherits Panel
    ''' <summary>选择变化事件（索引）。</summary>
    Public Event ValueChanged As Action(Of Integer)
    Private ReadOnly _combo As ComboBox              ' 下拉

    ''' <summary>构造。</summary>
    Public Sub New(title As String, items As String(), index As Integer, onChange As Action(Of Integer))
        Me.Height = 30 : Me.Dock = DockStyle.Top : Me.BackColor = Color.Transparent   ' 行样式
        Dim label As New Label()                     ' 标题
        With label
            .Text = title : .AutoSize = False : .Width = 96 : .Height = 22 : .Left = 2 : .Top = 5
            .ForeColor = Color.Gainsboro
        End With
        _combo = New ComboBox()                      ' 下拉
        With _combo
            .Left = 100 : .Top = 3 : .Width = 170
            .DropDownStyle = ComboBoxStyle.DropDownList : .FlatStyle = FlatStyle.Flat
        End With
        _combo.Items.AddRange(items)                 ' 填充
        _combo.SelectedIndex = XuMath.ClampInt(index, 0, Math.Max(0, items.Length - 1))   ' 初始
        AddHandler _combo.SelectedIndexChanged,
            Sub(s, e)
                If onChange IsNot Nothing Then onChange(_combo.SelectedIndex)   ' 回调
            End Sub
        Me.Controls.Add(label) : Me.Controls.Add(_combo)   ' 加入
    End Sub

    ''' <summary>程序设置索引。</summary>
    Public Sub SetIndex(i As Integer)
        _combo.SelectedIndex = XuMath.ClampInt(i, 0, _combo.Items.Count - 1)
    End Sub
End Class

''' <summary>直方图控件：RGB + 亮度四条曲线叠加。</summary>
Public Class XuHistogramControl
    Inherits Control
    Private _data As XuHistogram                    ' 数据

    ''' <summary>构造。</summary>
    Public Sub New()
        DoubleBuffered = True                       ' 双缓冲防闪烁
        BackColor = Color.FromArgb(22, 26, 34)      ' 深色背景
        Height = 130                                ' 默认高
    End Sub

    ''' <summary>更新数据并重绘。</summary>
    Public Sub SetData(data As XuHistogram)
        _data = data
        Invalidate()
    End Sub

    ''' <summary>内部：画一条通道曲线。</summary>
    Private Sub DrawCurve(g As Graphics, data As Integer(), color As Color, w As Integer, h As Integer, max As Integer)
        Using pen As New Pen(color, 1.2F)           ' 画笔
            Dim pts(w - 1) As PointF                ' 折线点
            For x = 0 To w - 1
                Dim idx As Integer = x * 256 \ Math.Max(1, w)                    ' 对应桶
                Dim value As Single = CSng(Math.Min(1.0, CDbl(data(idx)) / max)) ' 归一
                pts(x) = New PointF(x, h - value * (h - 4) - 2)                  ' 坐标
            Next
            g.DrawLines(pen, pts)                   ' 绘制
        End Using
    End Sub

    ''' <summary>绘制。</summary>
    Protected Overrides Sub OnPaint(e As PaintEventArgs)
        MyBase.OnPaint(e)                            ' 基类
        Dim g As Graphics = e.Graphics               ' 画笔
        g.SmoothingMode = SmoothingMode.AntiAlias     ' 抗锯齿
        g.Clear(BackColor)                           ' 清屏
        If _data Is Nothing Then Return              ' 无数据
        Dim w As Integer = Width, h As Integer = Height   ' 尺寸
        Dim max As Integer = Math.Max(1, _data.MaxCount)  ' 归一化
        ' 逐通道画折线；徐某用低透明度叠加，接近专业软件的观感。
        DrawCurve(g, _data.Red, Color.FromArgb(210, 255, 90, 90), w, h, max)     ' 红
        DrawCurve(g, _data.Green, Color.FromArgb(210, 90, 240, 120), w, h, max)   ' 绿
        DrawCurve(g, _data.Blue, Color.FromArgb(210, 100, 160, 255), w, h, max)   ' 蓝
    End Sub
End Class

''' <summary>曲线编辑器：四通道、拖动控制点、右键删除、空白双击新增。</summary>
Public Class XuCurveEditor
    Inherits Control
    ''' <summary>曲线点变化事件。</summary>
    Public Event Changed As Action
    Private _curves As XuCurveSet                    ' 曲线集合
    Private _channel As Integer                      ' 当前通道 0 RGB 1 R 2 G 3 B
    Private _drag As Integer = -1                    ' 正在拖的点

    ''' <summary>构造。</summary>
    Public Sub New()
        DoubleBuffered = True                        ' 双缓冲
        BackColor = Color.FromArgb(22, 26, 34)       ' 背景
        Height = 220                                 ' 高
        AddHandler MouseDown, AddressOf OnDown       ' 绑定按下
        AddHandler MouseMove, AddressOf CurveMouseMove   ' 绑定移动
        AddHandler MouseUp, Sub(s, e) _drag = -1     ' 松开停止拖动
    End Sub

    ''' <summary>设置曲线数据。</summary>
    Public Sub SetCurves(curves As XuCurveSet, channel As Integer)
        _curves = curves : _channel = channel        ' 保存
        Invalidate()                                 ' 重绘
    End Sub

    ''' <summary>当前通道索引。</summary>
    Public Property Channel As Integer
        Get
            Return _channel
        End Get
        Set(value As Integer)
            _channel = value : Invalidate()          ' 切换后重绘
        End Set
    End Property

    ''' <summary>内部：取当前通道点列表。</summary>
    Private Function Points() As List(Of XuCurvePoint)
        If _curves Is Nothing Then Return Nothing    ' 防空
        Select Case _channel
            Case 1 : Return _curves.Red
            Case 2 : Return _curves.Green
            Case 3 : Return _curves.Blue
            Case Else : Return _curves.Rgb
        End Select
    End Function

    ''' <summary>内部：控制点坐标 → 屏幕坐标。</summary>
    Private Function ToScreen(x As Double, y As Double) As PointF
        Return New PointF(CSng(x * (Width - 16) + 8), CSng((1 - y) * (Height - 16) + 8))
    End Function

    ''' <summary>内部：屏幕坐标 → 控制点坐标。</summary>
    Private Function ToUnit(p As Point) As PointF
        Return New PointF(CSng((p.X - 8.0) / Math.Max(1, Width - 16)), CSng(1.0 - (p.Y - 8.0) / Math.Max(1, Height - 16)))
    End Function

    ''' <summary>绘制。</summary>
    Protected Overrides Sub OnPaint(e As PaintEventArgs)
        MyBase.OnPaint(e)
        Dim g As Graphics = e.Graphics                ' 画笔
        g.SmoothingMode = SmoothingMode.AntiAlias      ' 抗锯齿
        g.Clear(BackColor)                            ' 清屏
        Using grid As New Pen(Color.FromArgb(60, 255, 255, 255), 1)   ' 网格笔
            For i = 0 To 4                            ' 五条竖线
                g.DrawLine(grid, 8 + i * (Width - 16) / 4.0F, 8, 8 + i * (Width - 16) / 4.0F, Height - 8)
            Next
            For i = 0 To 4                            ' 五条横线
                g.DrawLine(grid, 8, 8 + i * (Height - 16) / 4.0F, Width - 8, 8 + i * (Height - 16) / 4.0F)
            Next
        End Using
        Dim pts As List(Of XuCurvePoint) = Points()    ' 点
        If pts Is Nothing Then Return                  ' 防空
        ' 曲线本体：采样 128 段。
        Dim chanColor As Color = If(_channel = 1, Color.FromArgb(255, 90, 90),
                                If(_channel = 2, Color.FromArgb(90, 240, 120),
                                   If(_channel = 3, Color.FromArgb(100, 160, 255), Color.White)))   ' 通道色
        Using pen As New Pen(chanColor, 1.6F)          ' 曲线笔
            Dim line(128) As PointF                    ' 采样点
            For i = 0 To 128
                Dim x As Double = i / 128.0            ' 输入
                line(i) = ToScreen(x, XuParams.SampleCurve(pts, x))   ' 屏幕坐标
            Next
            g.DrawLines(pen, line)                     ' 画线
        End Using
        For Each p As XuCurvePoint In pts              ' 控制点
            Dim s As PointF = ToScreen(p.X, p.Y)       ' 屏幕坐标
            g.FillEllipse(Brushes.White, s.X - 3, s.Y - 3, 6, 6)   ' 白点
        Next
        Dim chName As String = If(_channel = 0, "RGB", If(_channel = 1, "R", If(_channel = 2, "G", "B")))   ' 通道名
        g.DrawString(chName, Font, Brushes.Gainsboro, 10, 8)   ' 绘制通道名
    End Sub

    ''' <summary>内部：找最近的控制点。</summary>
    Private Function Hit(p As Point) As Integer
        Dim pts As List(Of XuCurvePoint) = Points()    ' 点
        If pts Is Nothing Then Return -1
        For i = 0 To pts.Count - 1
            Dim s As PointF = ToScreen(pts(i).X, pts(i).Y)   ' 屏幕点
            If Math.Abs(s.X - p.X) <= 7 AndAlso Math.Abs(s.Y - p.Y) <= 7 Then Return i   ' 命中
        Next
        Return -1                                       ' 未命中
    End Function

    ''' <summary>内部：鼠标按下。</summary>
    Private Sub OnDown(sender As Object, e As MouseEventArgs)
        Dim pts As List(Of XuCurvePoint) = Points()     ' 点
        If pts Is Nothing Then Return
        Dim hitIdx As Integer = Hit(e.Location)         ' 命中的点
        If e.Button = MouseButtons.Right Then           ' 右键删除
            If hitIdx > 0 AndAlso hitIdx < pts.Count - 1 Then   ' 保留端点
                pts.RemoveAt(hitIdx)
                _curves.Enabled = True
                RaiseEvent Changed()
                Invalidate()
            End If
            Return
        End If
        If hitIdx >= 0 Then                             ' 开始拖动
            _drag = hitIdx
            Return
        End If
        If e.Button = MouseButtons.Left Then            ' 左键空白新增
            Dim u As PointF = ToUnit(e.Location)        ' 归一坐标
            pts.Add(New XuCurvePoint(XuMath.Clamp(u.X, 0, 1), XuMath.Clamp(u.Y, 0, 1)))   ' 新点
            XuParams.NormalizeCurve(pts)                ' 排序
            _drag = Hit(e.Location)                     ' 选中新点
            _curves.Enabled = True                      ' 启用曲线
            RaiseEvent Changed() : Invalidate()         ' 通知
        End If
    End Sub

    ''' <summary>内部：拖动。</summary>
    Private Sub CurveMouseMove(sender As Object, e As MouseEventArgs)
        If _drag < 0 Then Return                        ' 没在拖
        Dim pts As List(Of XuCurvePoint) = Points()     ' 点
        If pts Is Nothing Then Return
        Dim u As PointF = ToUnit(e.Location)            ' 归一
        Dim nx As Double = XuMath.Clamp(u.X, 0, 1), ny As Double = XuMath.Clamp(u.Y, 0, 1)   ' 钳制
        ' 端点只允许改 Y，防止曲线乱序。
        If _drag = 0 Then
            nx = 0
        ElseIf _drag = pts.Count - 1 Then
            nx = 1
        Else
            nx = XuMath.Clamp(nx, pts(_drag - 1).X + 0.005, pts(_drag + 1).X - 0.005)   ' 保持顺序
        End If
        pts(_drag).X = nx : pts(_drag).Y = ny           ' 更新
        _curves.Enabled = True                          ' 启用
        RaiseEvent Changed() : Invalidate()             ' 通知重绘
    End Sub
End Class

''' <summary>查看器：缩放、平移、前后对比分屏、吸管。</summary>
Public Class XuViewer
    Inherits Control
    ''' <summary>吸管取样事件（原图归一坐标 + 颜色）。</summary>
    Public Event Picked As Action(Of Double, Double, Color)
    Private _image As XuBitmap                      ' 当前显示图
    Private _original As XuBitmap                   ' 原图（对比）
    Private _zoom As Double = 1.0                   ' 缩放
    Private _offsetX As Double, _offsetY As Double  ' 平移
    Private _compare As Boolean                     ' 对比模式
    Private _panning As Boolean                     ' 正在平移
    Private _panStart As Point                      ' 平移起点
    ''' <summary>是否吸管模式。</summary>
    Public PickMode As Boolean = False

    ''' <summary>构造。</summary>
    Public Sub New()
        DoubleBuffered = True                        ' 双缓冲
        BackColor = Color.FromArgb(14, 16, 22)       ' 深背景
        SetStyle(ControlStyles.ResizeRedraw, True)    ' 尺寸变化重绘
        AddHandler MouseWheel, Sub(s, e) ZoomAt(e.Location, If(e.Delta > 0, 1.15, 1 / 1.15))   ' 滚轮缩放
        AddHandler MouseDown, AddressOf OnDown        ' 按下
        AddHandler MouseMove, AddressOf ViewerMouseMove   ' 移动
        AddHandler MouseUp, Sub(s, e) _panning = False   ' 松开
        AddHandler DoubleClick, Sub(s, e) Fit()       ' 双击适应
    End Sub

    ''' <summary>设置图像。</summary>
    Public Sub SetImage(image As XuBitmap, original As XuBitmap)
        _image = image : _original = original        ' 保存
        Invalidate()                                 ' 重绘
    End Sub

    ''' <summary>显示模式。</summary>
    Public Property Compare As Boolean
        Get
            Return _compare
        End Get
        Set(value As Boolean)
            _compare = value : Invalidate()          ' 切换后重绘
        End Set
    End Property

    ''' <summary>适应窗口。</summary>
    Public Sub Fit()
        If _image Is Nothing Then Return             ' 无图
        Dim sx As Double = (Width - 24) / _image.Width, sy As Double = (Height - 24) / _image.Height   ' 比例
        _zoom = Math.Max(0.05, Math.Min(sx, sy))     ' 取小
        _offsetX = (Width - _image.Width * _zoom) / 2.0   ' 居中
        _offsetY = (Height - _image.Height * _zoom) / 2.0
        Invalidate()                                 ' 重绘
    End Sub

    ''' <summary>100% 显示。</summary>
    Public Sub ActualSize()
        _zoom = 1.0
        _offsetX = (Width - If(_image Is Nothing, 0, _image.Width)) / 2.0
        _offsetY = (Height - If(_image Is Nothing, 0, _image.Height)) / 2.0
        Invalidate()
    End Sub

    ''' <summary>以某点为中心缩放。</summary>
    Public Sub ZoomAt(at As Point, factor As Double)
        If _image Is Nothing Then Return             ' 无图
        Dim old As Double = _zoom                    ' 旧缩放
        _zoom = XuMath.Clamp(_zoom * factor, 0.03, 40)   ' 更新
        _offsetX = at.X - (at.X - _offsetX) * (_zoom / old)   ' 保持鼠标点不动
        _offsetY = at.Y - (at.Y - _offsetY) * (_zoom / old)
        Invalidate()                                 ' 重绘
    End Sub

    ''' <summary>绘制。</summary>
    Protected Overrides Sub OnPaint(e As PaintEventArgs)
        MyBase.OnPaint(e)
        Dim g As Graphics = e.Graphics                ' 画笔
        g.Clear(BackColor)                            ' 清屏
        If _image Is Nothing Then                     ' 无图提示
            Using sf As New StringFormat()            ' 居中
                sf.Alignment = StringAlignment.Center
                sf.LineAlignment = StringAlignment.Center
                Using f As New Font("Microsoft YaHei", 13)
                    g.DrawString("把照片拖进来，或按 Ctrl+O 打开", f, Brushes.Gray, ClientRectangle, sf)   ' 提示
                End Using
            End Using
            Return
        End If
        Dim w As Integer = CInt(_image.Width * _zoom), h As Integer = CInt(_image.Height * _zoom)   ' 目标尺寸
        Dim dest As New Rectangle(CInt(_offsetX), CInt(_offsetY), Math.Max(1, w), Math.Max(1, h))   ' 目标矩形
        g.InterpolationMode = If(_zoom >= 1, InterpolationMode.NearestNeighbor, InterpolationMode.HighQualityBicubic)   ' 放大不糊
        g.PixelOffsetMode = PixelOffsetMode.Half      ' 像素对齐
        Using bmp As Bitmap = _image.ToBitmap()       ' 当前图
            If _compare AndAlso _original IsNot Nothing Then   ' 对比分屏
                Using orig As Bitmap = _original.ToBitmap()    ' 原图
                    Dim split As Integer = dest.Left + dest.Width \ 2   ' 分界
                    Dim leftR As New Region(New Rectangle(dest.Left, dest.Top, split - dest.Left, dest.Height))   ' 左半
                    Dim rightR As New Region(New Rectangle(split, dest.Top, dest.Right - split, dest.Height))     ' 右半
                    g.Clip = leftR : g.DrawImage(orig, dest)       ' 左原图
                    g.Clip = rightR : g.DrawImage(bmp, dest)       ' 右效果
                    g.ResetClip()                                  ' 清裁剪
                    g.DrawLine(Pens.White, split, dest.Top, split, dest.Bottom)   ' 分割线
                    leftR.Dispose() : rightR.Dispose()             ' 释放区域
                End Using
            Else
                g.DrawImage(bmp, dest)                     ' 普通显示
            End If
        End Using
    End Sub

    ''' <summary>内部：鼠标按下。</summary>
    Private Sub OnDown(sender As Object, e As MouseEventArgs)
        If _image Is Nothing Then Return              ' 无图
        If PickMode Then                              ' 吸管
            Dim ix As Double = (e.X - _offsetX) / _zoom, iy As Double = (e.Y - _offsetY) / _zoom   ' 图坐标
            If ix >= 0 AndAlso iy >= 0 AndAlso ix < _image.Width AndAlso iy < _image.Height Then      ' 在图内
                Dim p As Integer = _image.Get(CInt(ix), CInt(iy))                                     ' 像素
                RaiseEvent Picked(ix / _image.Width, iy / _image.Height, Color.FromArgb((p >> 16) And &HFF, (p >> 8) And &HFF, p And &HFF))   ' 通知
            End If
            Return
        End If
        If e.Button = MouseButtons.Left Then          ' 开始平移
            _panning = True
            _panStart = e.Location
            Cursor = Cursors.Hand
        End If
    End Sub

    ''' <summary>内部：拖动平移。</summary>
    Private Sub ViewerMouseMove(sender As Object, e As MouseEventArgs)
        If Not _panning Then Return                   ' 没在拖
        _offsetX += e.X - _panStart.X                 ' 平移 x
        _offsetY += e.Y - _panStart.Y                 ' 平移 y
        _panStart = e.Location                        ' 更新起点
        Invalidate()                                  ' 重绘
    End Sub
End Class

''' <summary>胶片条：横向缩略图列表，点击切换。</summary>
Public Class XuFilmstrip
    Inherits Control
    ''' <summary>点击某张的事件（索引）。</summary>
    Public Event Selected As Action(Of Integer)
    Private ReadOnly _thumbs As New List(Of XuBitmap)()   ' 缩略图
    Private ReadOnly _names As New List(Of String)()      ' 名称
    Private _selected As Integer = -1                     ' 当前

    ''' <summary>构造。</summary>
    Public Sub New()
        DoubleBuffered = True                         ' 双缓冲
        Height = 78                                   ' 高度
        BackColor = Color.FromArgb(20, 24, 32)        ' 背景
        AddHandler MouseClick,                        ' 点击
            Sub(s, e)
                Dim index As Integer = (e.X - 6) \ 86     ' 每格 86 像素
                If index >= 0 AndAlso index < _thumbs.Count Then
                    _selected = index                    ' 选中
                    Invalidate()
                    RaiseEvent Selected(index)
                End If
            End Sub
    End Sub

    ''' <summary>设置列表。</summary>
    Public Sub SetItems(thumbs As List(Of XuBitmap), names As List(Of String), selected As Integer)
        _thumbs.Clear() : _names.Clear()              ' 清空
        _thumbs.AddRange(thumbs) : _names.AddRange(names)   ' 填充
        _selected = selected                          ' 选中
        Invalidate()                                  ' 重绘
    End Sub

    ''' <summary>绘制。</summary>
    Protected Overrides Sub OnPaint(e As PaintEventArgs)
        MyBase.OnPaint(e)
        Dim g As Graphics = e.Graphics                ' 画笔
        g.Clear(BackColor)                            ' 清屏
        For i = 0 To _thumbs.Count - 1                ' 逐个
            Dim x As Integer = 6 + i * 86             ' 格位置
            Dim box As New Rectangle(x, 6, 78, 60)    ' 格框
            Using bmp As Bitmap = _thumbs(i).ToBitmap()   ' 缩略图
                Dim scale As Double = Math.Min(78.0 / bmp.Width, 60.0 / bmp.Height)   ' 适应
                Dim tw As Integer = Math.Max(1, CInt(bmp.Width * scale)), th As Integer = Math.Max(1, CInt(bmp.Height * scale))
                g.InterpolationMode = InterpolationMode.HighQualityBicubic            ' 平滑
                g.DrawImage(bmp, New Rectangle(x + (78 - tw) \ 2, 6 + (60 - th) \ 2, tw, th))   ' 绘制
            End Using
            Dim borderColor As Color = If(i = _selected, Color.FromArgb(120, 190, 255), Color.FromArgb(60, 70, 86))   ' 边框色
            Using pen As New Pen(borderColor, If(i = _selected, 2.0F, 1.0F))          ' 边框
                g.DrawRectangle(pen, box)             ' 画框
            End Using
        Next
        If _thumbs.Count = 0 Then                     ' 空提示
            g.DrawString("胶片条：打开图片后这里显示缩略图", Font, Brushes.Gray, 10, 28)
        End If
    End Sub
End Class
