' =============================================================================
' XuDialogs.vb —— 对话框与持久化：关于、设置、导出、批量（作者：徐某）
' 说明：设置存 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json；
' 导出对话框承载格式/质量/尺寸/16 位/LUT/水印；批量对话框逐张执行并报进度。
' 徐某把所有会弹窗的东西集中在一个文件，主窗口就只需要“叫号”而不必管细节。
' =============================================================================
Imports System                                    ' Environment、DateTime
Imports System.Collections.Generic               ' List(Of T)
Imports System.Drawing                           ' Color / Size
Imports System.IO                                 ' File / Path / Directory
Imports System.Text.Json                          ' JsonSerializerOptions
Imports System.Text.Json.Nodes                    ' JsonNode / JsonObject / JsonArray
Imports System.Threading.Tasks                    ' Task
Imports System.Windows.Forms                      ' Form / 控件

''' <summary>持久化设置。</summary>
Public Class XuSettingsData
    ''' <summary>主题索引 0..7。</summary>
    Public Theme As Integer = 1
    ''' <summary>玻璃不透明度 30..100。</summary>
    Public GlassOpacity As Integer = 82
    ''' <summary>预览长边。</summary>
    Public PreviewEdge As Integer = 1400
    ''' <summary>线程数（0=自动）。</summary>
    Public Threads As Integer = 0
    ''' <summary>撤销层数。</summary>
    Public UndoLevels As Integer = 60
    ''' <summary>默认导出目录。</summary>
    Public ExportDir As String = ""
    ''' <summary>最近文件。</summary>
    Public Recent As New List(Of String)()
    ''' <summary>窗口宽。</summary>
    Public WindowWidth As Integer = 1360
    ''' <summary>窗口高。</summary>
    Public WindowHeight As Integer = 860

    ''' <summary>内部：设置文件路径。</summary>
    Private Shared Function FilePath() As String
        Dim dir As String = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "XuMou Studio", "XuVisionStudio")   ' 目录
        Directory.CreateDirectory(dir)                ' 创建
        Return Path.Combine(dir, "settings.json")     ' 文件
    End Function

    ''' <summary>内部：读取整数字段，缺失就用默认。</summary>
    Private Shared Function JInt(o As JsonObject, k As String, def As Integer) As Integer
        If o.ContainsKey(k) AndAlso o(k) IsNot Nothing Then Return o(k).GetValue(Of Integer)()
        Return def
    End Function

    ''' <summary>内部：读取字符串字段，缺失就用默认。</summary>
    Private Shared Function JStr(o As JsonObject, k As String, def As String) As String
        If o.ContainsKey(k) AndAlso o(k) IsNot Nothing Then Return o(k).GetValue(Of String)()
        Return def
    End Function

    ''' <summary>读取设置；失败返回默认。</summary>
    Public Shared Function Load() As XuSettingsData
        Try
            Dim settingsPath As String = FilePath()   ' 路径（变量名避开 Path 与 FilePath 自身）
            If Not File.Exists(settingsPath) Then Return New XuSettingsData()   ' 不存在
            Dim node As JsonNode = JsonNode.Parse(File.ReadAllText(settingsPath))   ' 解析
            Dim o As JsonObject = TryCast(node, JsonObject)
            If o Is Nothing Then Return New XuSettingsData()                ' 非法
            Dim d As New XuSettingsData()             ' 默认
            d.Theme = JInt(o, "theme", d.Theme)       ' 主题
            d.GlassOpacity = JInt(o, "glassOpacity", d.GlassOpacity)
            d.PreviewEdge = JInt(o, "previewEdge", d.PreviewEdge)
            d.Threads = JInt(o, "threads", d.Threads)
            d.UndoLevels = JInt(o, "undoLevels", d.UndoLevels)
            d.ExportDir = JStr(o, "exportDir", d.ExportDir)
            d.WindowWidth = JInt(o, "windowWidth", d.WindowWidth)
            d.WindowHeight = JInt(o, "windowHeight", d.WindowHeight)
            Dim ra As JsonArray = TryCast(If(o.ContainsKey("recent"), o("recent"), Nothing), JsonArray)   ' 最近文件
            If ra IsNot Nothing Then
                For Each r As JsonNode In ra
                    d.Recent.Add(r.GetValue(Of String)())
                Next
            End If
            Return d                                  ' 返回
        Catch
            Return New XuSettingsData()               ' 失败给默认
        End Try
    End Function

    ''' <summary>保存设置。</summary>
    Public Sub Save()
        Try
            Dim o As New JsonObject()                 ' 根
            o("theme") = Theme : o("glassOpacity") = GlassOpacity : o("previewEdge") = PreviewEdge
            o("threads") = Threads : o("undoLevels") = UndoLevels : o("exportDir") = If(ExportDir, "")
            o("windowWidth") = WindowWidth : o("windowHeight") = WindowHeight
            Dim recent As New JsonArray()             ' 最近文件数组
            For Each r As String In Me.Recent
                recent.Add(r)
            Next
            o("recent") = recent                      ' 挂上
            File.WriteAllText(FilePath(), o.ToJsonString(New JsonSerializerOptions With {.WriteIndented = True}))   ' 写
        Catch
            ' 保存失败不影响使用；徐某宁愿丢设置也不愿程序崩在退出时。
        End Try
    End Sub
End Class

''' <summary>关于对话框：唯一公开出现作者署名的地方。</summary>
Public Class XuAboutDialog
    Inherits Form
    ''' <summary>构造。</summary>
    Public Sub New()
        Me.Text = "关于 光影工坊 XuVision Studio（VB 版）"   ' 标题
        Me.StartPosition = FormStartPosition.CenterParent     ' 居中
        Me.ClientSize = New Size(560, 420)                    ' 尺寸
        Me.BackColor = Color.FromArgb(26, 30, 38)             ' 深色
        Me.ForeColor = Color.Gainsboro                        ' 文字
        Me.Font = New Font("Microsoft YaHei", 10)             ' 字体
        Dim title As New Label()                              ' 标题
        With title
            .Text = "光影工坊 XuVision Studio" : .Font = New Font("Microsoft YaHei", 20, FontStyle.Bold)
            .ForeColor = Color.White : .AutoSize = True : .Left = 24 : .Top = 20
        End With
        Dim author As New Label()                             ' 署名
        With author
            .Text = "作者：徐某" : .Font = New Font("Microsoft YaHei", 12, FontStyle.Bold)
            .ForeColor = Color.FromArgb(120, 190, 255) : .AutoSize = True : .Left = 24 : .Top = 66
        End With
        Dim body As String = "版本 1.0.0（VB.NET / .NET 10 WinForms 单文件版）" & vbCrLf & vbCrLf &
                             "一款参数化、非破坏性专业图像处理器：" & vbCrLf &
                             "RAW 预览兜底 · 15 款胶片/7 款相纸 · 曲线 · HSL 八色区" & vbCrLf &
                             "光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印" & vbCrLf &
                             "批处理 · 预设 · 8 套主题 · 33³ .cube LUT 导出" & vbCrLf & vbCrLf &
                             "零第三方图像库：全部像素算法为手写实现。" & vbCrLf &
                             "设置与预设目录：%APPDATA%\XuMou Studio\XuVisionStudio" & vbCrLf & vbCrLf &
                             "快捷键：Ctrl+O/S/E/B/Z/Y，\ 对比，W 吸管，F 人脸，F11 全屏。" & vbCrLf & vbCrLf &
                             "免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。"   ' 正文
        Dim text As New Label()                               ' 正文控件
        With text
            .Text = body : .AutoSize = False : .Width = 510 : .Height = 280 : .Left = 24 : .Top = 104
            .ForeColor = Color.Gainsboro
        End With
        Dim ok As New Button()                                ' 按钮
        With ok
            .Text = "知道了" : .DialogResult = DialogResult.OK : .Width = 110 : .Height = 34 : .Left = 424 : .Top = 370
            .FlatStyle = FlatStyle.Flat : .BackColor = Color.FromArgb(58, 96, 146) : .ForeColor = Color.White
        End With
        Me.Controls.Add(title) : Me.Controls.Add(author) : Me.Controls.Add(text) : Me.Controls.Add(ok)   ' 加入
        Me.AcceptButton = ok                                  ' 回车关闭
    End Sub
End Class

''' <summary>设置对话框。</summary>
Public Class XuSettingsDialog
    Inherits Form
    ''' <summary>编辑后的设置（与主窗口共享引用）。</summary>
    Public Data As XuSettingsData

    ''' <summary>构造。</summary>
    Public Sub New(data As XuSettingsData)
        Data = data                                    ' 共享引用
        Me.Text = "首选项"                             ' 标题
        Me.StartPosition = FormStartPosition.CenterParent   ' 居中
        Me.ClientSize = New Size(520, 380)             ' 尺寸
        Me.BackColor = Color.FromArgb(26, 30, 38)      ' 背景
        Me.ForeColor = Color.Gainsboro
        Me.Font = New Font("Microsoft YaHei", 10)
        Dim themes As String() = {"透明浅玻璃", "午夜深玻璃", "简约浅玻璃", "玫瑰晨光", "森林翡翠", "极简纯白", "极简深空", "蓝紫霓虹"}   ' 主题
        Dim l1 As New Label()                          ' 标签
        With l1
            .Text = "主题" : .Left = 24 : .Top = 26 : .Width = 120 : .ForeColor = Color.Gainsboro
        End With
        Dim theme As New ComboBox()                    ' 下拉
        With theme
            .Left = 150 : .Top = 22 : .Width = 320 : .DropDownStyle = ComboBoxStyle.DropDownList
        End With
        theme.Items.AddRange(themes) : theme.SelectedIndex = XuMath.ClampInt(Data.Theme, 0, 7)   ' 初值
        AddHandler theme.SelectedIndexChanged, Sub(s, e) Data.Theme = theme.SelectedIndex       ' 更新
        Dim preview As New NumericUpDown()             ' 预览长边
        With preview
            .Left = 150 : .Top = 62 : .Width = 120 : .Minimum = 320 : .Maximum = 6000
            .Value = XuMath.ClampInt(Data.PreviewEdge, 320, 6000)
        End With
        AddHandler preview.ValueChanged, Sub(s, e) Data.PreviewEdge = CInt(preview.Value)
        Dim threads As New NumericUpDown()             ' 线程
        With threads
            .Left = 150 : .Top = 102 : .Width = 120 : .Minimum = 0 : .Maximum = 128
            .Value = XuMath.ClampInt(Data.Threads, 0, 128)
        End With
        AddHandler threads.ValueChanged, Sub(s, e) Data.Threads = CInt(threads.Value)
        Dim undo As New NumericUpDown()                ' 撤销层数
        With undo
            .Left = 150 : .Top = 142 : .Width = 120 : .Minimum = 10 : .Maximum = 300
            .Value = XuMath.ClampInt(Data.UndoLevels, 10, 300)
        End With
        AddHandler undo.ValueChanged, Sub(s, e) Data.UndoLevels = CInt(undo.Value)
        Dim glass As New TrackBar()                    ' 玻璃不透明度
        With glass
            .Left = 150 : .Top = 178 : .Width = 280 : .Minimum = 30 : .Maximum = 100
            .Value = XuMath.ClampInt(Data.GlassOpacity, 30, 100) : .TickStyle = TickStyle.None
        End With
        AddHandler glass.ValueChanged, Sub(s, e) Data.GlassOpacity = glass.Value
        Me.Controls.Add(l1) : Me.Controls.Add(theme)
        Me.Controls.Add(MakeLabel("预览长边", 24, 66)) : Me.Controls.Add(preview)
        Me.Controls.Add(MakeLabel("线程数(0=自动)", 24, 106)) : Me.Controls.Add(threads)
        Me.Controls.Add(MakeLabel("撤销层数", 24, 146)) : Me.Controls.Add(undo)
        Me.Controls.Add(MakeLabel("玻璃不透明度", 24, 182)) : Me.Controls.Add(glass)
        Dim ok As New Button()                         ' 确定
        With ok
            .Text = "确定" : .DialogResult = DialogResult.OK : .Left = 380 : .Top = 320 : .Width = 110 : .Height = 34
            .FlatStyle = FlatStyle.Flat : .BackColor = Color.FromArgb(58, 96, 146) : .ForeColor = Color.White
        End With
        Me.Controls.Add(ok) : Me.AcceptButton = ok
    End Sub

    ''' <summary>内部：造一个统一风格的标签。</summary>
    Private Function MakeLabel(text As String, left As Integer, top As Integer) As Label
        Dim l As New Label()
        l.Text = text : l.Left = left : l.Top = top : l.Width = 120 : l.ForeColor = Color.Gainsboro
        Return l
    End Function
End Class

''' <summary>导出设置。</summary>
Public Class XuExportOptions
    ''' <summary>输出路径。</summary>
    Public Path As String = ""
    ''' <summary>格式 jpg/png/bmp/tif。</summary>
    Public Format As String = "jpg"
    ''' <summary>JPEG 质量。</summary>
    Public Quality As Integer = 95
    ''' <summary>是否缩放。</summary>
    Public Resize As Boolean = False
    ''' <summary>目标宽。</summary>
    Public Width As Integer = 0
    ''' <summary>目标高。</summary>
    Public Height As Integer = 0
    ''' <summary>保持宽高比。</summary>
    Public KeepAspect As Boolean = True
    ''' <summary>16 位 TIFF。</summary>
    Public SixteenBit As Boolean = False
    ''' <summary>同时导出 LUT。</summary>
    Public ExportLut As Boolean = False
    ''' <summary>LUT 路径。</summary>
    Public LutPath As String = ""
End Class

''' <summary>导出对话框。</summary>
Public Class XuExportDialog
    Inherits Form
    ''' <summary>用户确认后的选项。</summary>
    Public Options As New XuExportOptions()

    ''' <summary>构造。</summary>
    Public Sub New(sourcePath As String, p As XuParams, defaultDir As String)
        Me.Text = "导出"                                ' 标题
        Me.StartPosition = FormStartPosition.CenterParent   ' 居中
        Me.ClientSize = New Size(560, 470)              ' 尺寸
        Me.BackColor = Color.FromArgb(26, 30, 38) : Me.ForeColor = Color.Gainsboro   ' 样式
        Me.Font = New Font("Microsoft YaHei", 10)
        Dim baseName As String = System.IO.Path.GetFileNameWithoutExtension(If(sourcePath, "image"))   ' 基础名
        Dim suggest As String = XuEngine.BuildExportFileName(p.ExportFileNamePattern, If(sourcePath, "image.jpg"), p, 1)   ' 模板名
        If String.IsNullOrWhiteSpace(suggest) Then suggest = baseName   ' 防空
        Dim pathBox As New TextBox()                    ' 路径框（变量名避开 Path 类型）
        With pathBox
            .Left = 24 : .Top = 22 : .Width = 400
            .Text = System.IO.Path.Combine(If(defaultDir, ""), suggest & "." & p.ExportFormat)
        End With
        Dim browse As New Button()                      ' 浏览
        With browse
            .Text = "浏览…" : .Left = 432 : .Top = 20 : .Width = 104 : .Height = 26 : .FlatStyle = FlatStyle.Flat
        End With
        AddHandler browse.Click,
            Sub(s, e)
                Using dlg As New SaveFileDialog()       ' 保存框
                    dlg.Filter = "JPEG|*.jpg|PNG|*.png|BMP|*.bmp|TIFF|*.tif|ICO|*.ico"
                    dlg.FileName = System.IO.Path.GetFileName(pathBox.Text)
                    If dlg.ShowDialog() = DialogResult.OK Then pathBox.Text = dlg.FileName   ' 更新路径
                End Using
            End Sub
        Dim format As New ComboBox()                    ' 格式
        With format
            .Left = 24 : .Top = 60 : .Width = 140 : .DropDownStyle = ComboBoxStyle.DropDownList
        End With
        format.Items.AddRange(New Object() {"jpg", "png", "bmp", "tif", "ico"}) : format.SelectedItem = p.ExportFormat   ' 初值
        Dim quality As New NumericUpDown()              ' 质量
        With quality
            .Left = 200 : .Top = 60 : .Width = 90 : .Minimum = 1 : .Maximum = 100 : .Value = p.ExportQuality
        End With
        Dim sixteen As New CheckBox()                   ' 16 位
        With sixteen
            .Text = "16 位 TIFF" : .Left = 310 : .Top = 62 : .Width = 120 : .ForeColor = Color.Gainsboro
        End With
        Dim resize As New CheckBox()                    ' 缩放
        With resize
            .Text = "输出尺寸" : .Left = 24 : .Top = 100 : .Width = 100 : .ForeColor = Color.Gainsboro
        End With
        Dim width As New NumericUpDown()                ' 宽
        With width
            .Left = 130 : .Top = 98 : .Width = 90 : .Minimum = 0 : .Maximum = 30000 : .Value = 0
        End With
        Dim height As New NumericUpDown()               ' 高
        With height
            .Left = 230 : .Top = 98 : .Width = 90 : .Minimum = 0 : .Maximum = 30000 : .Value = 0
        End With
        Dim keep As New CheckBox()                      ' 比例
        With keep
            .Text = "保持比例" : .Left = 330 : .Top = 100 : .Width = 110 : .Checked = True : .ForeColor = Color.Gainsboro
        End With
        Dim lut As New CheckBox()                       ' LUT
        With lut
            .Text = "同时导出 33³ .cube LUT" : .Left = 24 : .Top = 136 : .Width = 260 : .ForeColor = Color.Gainsboro
        End With
        Dim lutPath As New TextBox()                    ' LUT 路径
        With lutPath
            .Left = 290 : .Top = 134 : .Width = 246
            .Text = System.IO.Path.Combine(If(defaultDir, ""), suggest & ".cube")
        End With
        Dim wm As New Label()                           ' 提示
        With wm
            .Text = "水印设置请到左侧『特效』页签底部；导出会沿用当前参数。"
            .Left = 24
            .Top = 172
            .Width = 510
            .ForeColor = Color.FromArgb(150, 170, 190)
        End With
        Dim ok As New Button()                          ' 导出
        With ok
            .Text = "导出" : .Left = 320 : .Top = 410 : .Width = 100 : .Height = 34 : .DialogResult = DialogResult.OK
            .FlatStyle = FlatStyle.Flat : .BackColor = Color.FromArgb(58, 96, 146) : .ForeColor = Color.White
        End With
        Dim cancel As New Button()                      ' 取消
        With cancel
            .Text = "取消" : .Left = 432 : .Top = 410 : .Width = 100 : .Height = 34 : .DialogResult = DialogResult.Cancel
            .FlatStyle = FlatStyle.Flat
        End With
        AddHandler ok.Click,
            Sub(s, e)
                Options.Path = pathBox.Text                 ' 路径
                Options.Format = If(format.SelectedItem Is Nothing, "jpg", format.SelectedItem.ToString())   ' 格式
                Options.Quality = CInt(quality.Value)       ' 质量
                Options.Resize = resize.Checked             ' 缩放
                Options.Width = CInt(width.Value)           ' 宽
                Options.Height = CInt(height.Value)         ' 高
                Options.KeepAspect = keep.Checked           ' 比例
                Options.SixteenBit = sixteen.Checked        ' 16 位
                Options.ExportLut = lut.Checked             ' LUT
                Options.LutPath = lutPath.Text              ' LUT 路径
            End Sub
        Me.Controls.Add(MakeLabel("输出文件", 24, 4)) : Me.Controls.Add(pathBox) : Me.Controls.Add(browse)
        Me.Controls.Add(MakeLabel("格式 / 质量", 24, 44)) : Me.Controls.Add(format) : Me.Controls.Add(quality) : Me.Controls.Add(sixteen)
        Me.Controls.Add(resize) : Me.Controls.Add(width) : Me.Controls.Add(height) : Me.Controls.Add(keep)
        Me.Controls.Add(lut) : Me.Controls.Add(lutPath) : Me.Controls.Add(wm) : Me.Controls.Add(ok) : Me.Controls.Add(cancel)
        Me.AcceptButton = ok : Me.CancelButton = cancel   ' 快捷键
    End Sub

    ''' <summary>内部：造一个统一风格的标签。</summary>
    Private Function MakeLabel(text As String, left As Integer, top As Integer) As Label
        Dim l As New Label()
        l.Text = text : l.Left = left : l.Top = top : l.ForeColor = Color.Gainsboro
        Return l
    End Function
End Class

''' <summary>批量处理对话框：加入文件、套预设、统一输出、逐张进度。</summary>
Public Class XuBatchDialog
    Inherits Form
    Private ReadOnly _files As New List(Of String)()      ' 待处理
    Private ReadOnly _list As New ListBox()               ' 列表
    Private ReadOnly _preset As New ComboBox()            ' 预设
    Private ReadOnly _dir As New TextBox()                ' 输出目录
    Private ReadOnly _format As New ComboBox()            ' 格式
    Private ReadOnly _quality As New NumericUpDown()      ' 质量
    Private ReadOnly _progress As New ProgressBar()       ' 进度
    Private ReadOnly _log As New Label()                  ' 日志
    Private ReadOnly _current As XuParams                 ' 当前参数
    Private ReadOnly _defaultDir As String                ' 默认目录

    ''' <summary>构造。</summary>
    Public Sub New(current As XuParams, defaultDir As String)
        _current = current.Clone() : _defaultDir = defaultDir   ' 保存
        Me.Text = "批量处理" : Me.StartPosition = FormStartPosition.CenterParent   ' 标题
        Me.ClientSize = New Size(680, 520) : Me.BackColor = Color.FromArgb(26, 30, 38) : Me.ForeColor = Color.Gainsboro   ' 样式
        Me.Font = New Font("Microsoft YaHei", 10)
        With _list                                    ' 列表
            .Left = 24 : .Top = 30 : .Width = 380 : .Height = 200
            .BackColor = Color.FromArgb(20, 24, 32) : .ForeColor = Color.Gainsboro : .BorderStyle = BorderStyle.FixedSingle
        End With
        Dim add As New Button()                        ' 加文件
        With add
            .Text = "加入文件…" : .Left = 420 : .Top = 30 : .Width = 110 : .FlatStyle = FlatStyle.Flat
        End With
        AddHandler add.Click,
            Sub(s, e)
                Using dlg As New OpenFileDialog()      ' 多选
                    dlg.Multiselect = True
                    dlg.Filter = "图片|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif|所有文件|*.*"
                    If dlg.ShowDialog() = DialogResult.OK Then
                        _files.AddRange(dlg.FileNames)
                        RefreshList()
                    End If
                End Using
            End Sub
        Dim addFolder As New Button()                  ' 加文件夹
        With addFolder
            .Text = "加入文件夹…" : .Left = 420 : .Top = 66 : .Width = 110 : .FlatStyle = FlatStyle.Flat
        End With
        AddHandler addFolder.Click,
            Sub(s, e)
                Using dlg As New FolderBrowserDialog()
                    If dlg.ShowDialog() = DialogResult.OK Then
                        For Each f As String In Directory.GetFiles(dlg.SelectedPath)
                            If IsImage(f) Then _files.Add(f)   ' 只收图片
                        Next
                        RefreshList()
                    End If
                End Using
            End Sub
        Dim clear As New Button()                      ' 清空
        With clear
            .Text = "清空" : .Left = 420 : .Top = 102 : .Width = 110 : .FlatStyle = FlatStyle.Flat
        End With
        AddHandler clear.Click,
            Sub(s, e)
                _files.Clear()                              ' 清空列表
                RefreshList()
            End Sub
        Dim pl As New Label()                          ' 预设标签
        With pl
            .Text = "套用预设" : .Left = 24 : .Top = 246 : .Width = 90 : .ForeColor = Color.Gainsboro
        End With
        With _preset                                   ' 预设下拉
            .Left = 120 : .Top = 242 : .Width = 200 : .DropDownStyle = ComboBoxStyle.DropDownList
        End With
        _preset.Items.Add("（使用当前调整）")           ' 第一项
        For Each n As String In XuPresets.PresetNames()
            _preset.Items.Add(n)
        Next
        _preset.SelectedIndex = 0
        Dim dl As New Label()                          ' 目录标签
        With dl
            .Text = "输出目录" : .Left = 24 : .Top = 282 : .Width = 90 : .ForeColor = Color.Gainsboro
        End With
        With _dir                                      ' 目录框
            .Left = 120 : .Top = 278 : .Width = 300 : .Text = If(defaultDir, "")
        End With
        Dim dirButton As New Button()                  ' 目录按钮
        With dirButton
            .Text = "…" : .Left = 428 : .Top = 276 : .Width = 40 : .FlatStyle = FlatStyle.Flat
        End With
        AddHandler dirButton.Click,
            Sub(s, e)
                Using dlg As New FolderBrowserDialog()
                    If dlg.ShowDialog() = DialogResult.OK Then _dir.Text = dlg.SelectedPath
                End Using
            End Sub
        Dim fl As New Label()                          ' 格式标签
        With fl
            .Text = "格式/质量" : .Left = 24 : .Top = 318 : .Width = 90 : .ForeColor = Color.Gainsboro
        End With
        With _format                                   ' 格式
            .Left = 120 : .Top = 314 : .Width = 120 : .DropDownStyle = ComboBoxStyle.DropDownList
        End With
        _format.Items.AddRange(New Object() {"jpg", "png", "bmp", "tif", "ico"}) : _format.SelectedItem = _current.ExportFormat
        With _quality                                  ' 质量
            .Left = 260 : .Top = 314 : .Width = 90 : .Minimum = 1 : .Maximum = 100 : .Value = _current.ExportQuality
        End With
        With _progress                                 ' 进度
            .Left = 24 : .Top = 356 : .Width = 620 : .Height = 22
        End With
        With _log                                      ' 日志
            .Left = 24 : .Top = 388 : .Width = 620 : .Height = 60 : .ForeColor = Color.FromArgb(150, 200, 240)
        End With
        Dim run As New Button()                        ' 运行
        With run
            .Text = "开始处理" : .Left = 440 : .Top = 460 : .Width = 110 : .Height = 36
            .FlatStyle = FlatStyle.Flat : .BackColor = Color.FromArgb(58, 96, 146) : .ForeColor = Color.White
        End With
        Dim closeBtn As New Button()                   ' 关闭
        With closeBtn
            .Text = "关闭" : .Left = 560 : .Top = 460 : .Width = 84 : .Height = 36 : .FlatStyle = FlatStyle.Flat
        End With
        AddHandler run.Click,
            Async Sub(s, e)
                Await RunBatchAsync()                       ' 异步执行
            End Sub
        AddHandler closeBtn.Click, Sub(s, e) Me.Close()
        Me.Controls.Add(_list) : Me.Controls.Add(add) : Me.Controls.Add(addFolder) : Me.Controls.Add(clear)
        Me.Controls.Add(pl) : Me.Controls.Add(_preset) : Me.Controls.Add(dl) : Me.Controls.Add(_dir) : Me.Controls.Add(dirButton)
        Me.Controls.Add(fl) : Me.Controls.Add(_format) : Me.Controls.Add(_quality) : Me.Controls.Add(_progress) : Me.Controls.Add(_log)
        Me.Controls.Add(run) : Me.Controls.Add(closeBtn)
    End Sub

    ''' <summary>内部：刷新列表。</summary>
    Private Sub RefreshList()
        _list.Items.Clear()                            ' 清空
        For Each f As String In _files
            _list.Items.Add(System.IO.Path.GetFileName(f))   ' 显示文件名
        Next
        _log.Text = "共 " & _files.Count & " 张"         ' 计数
    End Sub

    ''' <summary>内部：判断图片扩展名。</summary>
    Private Shared Function IsImage(f As String) As Boolean
        Dim e As String = System.IO.Path.GetExtension(f).ToLowerInvariant()   ' 扩展名
        Return e = ".jpg" OrElse e = ".jpeg" OrElse e = ".png" OrElse e = ".bmp" OrElse
               e = ".tif" OrElse e = ".tiff" OrElse e = ".gif" OrElse e = ".webp"   ' 常见格式
    End Function

    ''' <summary>内部：执行批量。</summary>
    Private Async Function RunBatchAsync() As Task
        If _files.Count = 0 Then
            MessageBox.Show("请先加入文件", "批量", MessageBoxButtons.OK, MessageBoxIcon.Information)   ' 校验
            Return
        End If
        Dim p As XuParams = _current                    ' 参数
        If _preset.SelectedIndex > 0 Then               ' 套预设
            Dim found As Boolean
            p = XuPresets.ByName(_preset.SelectedItem.ToString(), found)
            If Not found Then p = _current.Clone()      ' 回退
        Else
            p = _current.Clone()                        ' 当前
        End If
        Dim outDir As String = If(String.IsNullOrWhiteSpace(_dir.Text), _defaultDir, _dir.Text)   ' 目录
        Directory.CreateDirectory(outDir)               ' 确保存在
        Dim fmt As String = If(_format.SelectedItem Is Nothing, "jpg", _format.SelectedItem.ToString())   ' 格式
        Dim quality As Integer = CInt(_quality.Value)   ' 质量
        _progress.Maximum = _files.Count : _progress.Value = 0   ' 进度
        Dim index As Integer = 0                        ' 序号
        For Each file As String In _files               ' 逐张
            index += 1                                  ' 计数
            Try
                _log.Text = "处理 " & System.IO.Path.GetFileName(file) & " …"   ' 日志
                Dim src As XuBitmap = Await Task.Run(Function() XuBitmap.FromFile(file))   ' 读取
                Dim snapshot As XuParams = p            ' 快照
                Dim outBmp As XuBitmap = Await Task.Run(Function()
                                                             Dim face As Rectangle = Rectangle.Empty
                                                             Return XuEngine.RenderPipeline(src, snapshot, False, face)
                                                         End Function)   ' 渲染
                Dim finalName As String = XuEngine.BuildExportFileName(p.ExportFileNamePattern, file, p, index)   ' 文件名
                Dim outPath As String = System.IO.Path.Combine(outDir, finalName & "." & fmt)   ' 完整路径
                Await Task.Run(Sub() outBmp.Save(outPath, fmt, quality))   ' 保存
            Catch ex As Exception
                _log.Text = "失败：" & System.IO.Path.GetFileName(file) & " — " & ex.Message   ' 错误
            End Try
            _progress.Value = index                     ' 进度
        Next
        _log.Text = "批量完成：共 " & _files.Count & " 张，输出到 " & outDir   ' 完成
        MessageBox.Show("批量处理完成。" & vbCrLf & "输出目录：" & outDir, "批量", MessageBoxButtons.OK, MessageBoxIcon.Information)   ' 提示
    End Function
End Class
