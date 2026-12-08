' =============================================================================
' XuMainForm.vb —— 主窗口：把导入、参数面板、预览、撤销、导出、批处理、主题粘起来（作者：徐某）
' 说明：界面结构完全按规格：顶部工具栏 + 左侧 10 页签 + 中央查看器/胶片条
'       + 右侧直方图/曲线/信息 + 底部状态栏。所有控件回调只改参数，然后统一走
'       BeforeChange() → 参数 → ScheduleRender()，保证撤销与渲染逻辑集中在一处。
' 徐某把“改参数”和“重渲染”这两件事分得很清：前者随时发生，后者防抖 110ms。
' =============================================================================
Imports System                                    ' DateTime、Environment、Action
Imports System.Collections.Generic               ' List(Of T)
Imports System.Diagnostics                        ' Stopwatch
Imports System.Drawing                           ' Color / Size / Point / Rectangle
Imports System.Drawing.Imaging                   ' 剪贴板图片
Imports System.IO                                 ' File / Path / Directory
Imports System.Linq                               ' Select / Where
Imports System.Runtime.InteropServices            ' DWM 调用
Imports System.Threading.Tasks                    ' Task.Run
Imports System.Windows.Forms                      ' 控件

''' <summary>光影工坊主窗口。</summary>
Public Class XuMainForm
    Inherits Form

    ' ---------------- 数据状态 ----------------
    Private ReadOnly _settings As XuSettingsData            ' 设置
    Private _params As New XuParams()                       ' 当前参数
    Private _source As XuBitmap                             ' 原始全尺寸图
    Private _previewSource As XuBitmap                      ' 预览尺寸源图
    Private ReadOnly _files As New List(Of String)()        ' 文件列表
    Private ReadOnly _thumbs As New List(Of XuBitmap)()     ' 缩略图
    Private _index As Integer = -1                          ' 当前文件
    Private ReadOnly _undo As New List(Of XuParams)()       ' 撤销栈
    Private ReadOnly _redo As New List(Of XuParams)()       ' 重做栈
    Private _lastUndo As DateTime = DateTime.MinValue       ' 上次入栈时间
    Private _applying As Boolean                            ' 正在程序化应用参数
    Private _renderGeneration As Integer                    ' 渲染代号，丢弃过期结果
    Private _faceRect As Rectangle = Rectangle.Empty        ' 最近一次人脸区域

    ' ---------------- 控件 ----------------
    Private _viewer As XuViewer                             ' 查看器
    Private _histogram As XuHistogramControl                ' 直方图
    Private _curveEditor As XuCurveEditor                   ' 曲线
    Private _filmstrip As XuFilmstrip                       ' 胶片条
    Private _tabs As TabControl                             ' 左侧页签
    Private _leftPanel As Panel                             ' 左侧容器
    Private _rightPanel As Panel                            ' 右侧容器
    Private _infoLabel As Label                             ' 信息
    Private _statusLabel As ToolStripStatusLabel            ' 状态
    Private _recentList As ListBox                          ' 最近文件
    Private _presetList As ListBox                          ' 预设列表
    Private _themeCombo As ToolStripComboBox                ' 主题下拉
    Private ReadOnly _refresh As New List(Of Action)()      ' 所有控件的刷新动作
    Private ReadOnly _renderTimer As New Timer With {.Interval = 110}   ' 渲染防抖

    ' ---------------- 主题色（8 套，徐某逐行抄自规格） ----------------
    Private ReadOnly _themeBack As Color() = {
        Color.FromArgb(238, 244, 250), Color.FromArgb(20, 26, 36), Color.FromArgb(244, 247, 251), Color.FromArgb(252, 244, 247),
        Color.FromArgb(18, 30, 26), Color.FromArgb(250, 250, 252), Color.FromArgb(24, 26, 30), Color.FromArgb(22, 18, 34)}
    Private ReadOnly _themePanel As Color() = {
        Color.FromArgb(255, 255, 255), Color.FromArgb(28, 34, 46), Color.FromArgb(255, 255, 255), Color.FromArgb(255, 250, 252),
        Color.FromArgb(24, 40, 34), Color.FromArgb(255, 255, 255), Color.FromArgb(32, 34, 40), Color.FromArgb(30, 24, 48)}
    Private ReadOnly _themeText As Color() = {
        Color.FromArgb(32, 44, 60), Color.FromArgb(232, 240, 250), Color.FromArgb(33, 45, 58), Color.FromArgb(52, 34, 40),
        Color.FromArgb(232, 248, 240), Color.FromArgb(32, 36, 42), Color.FromArgb(230, 234, 240), Color.FromArgb(225, 220, 255)}

    ''' <summary>构造主窗口，可选打开一个文件。</summary>
    Public Sub New(initialFile As String)
        _settings = XuSettingsData.Load()                     ' 读设置
        Me.Text = "光影工坊 XuVision Studio · VB 版 · 徐某"   ' 窗口标题
        ' 窗口尺寸：优先恢复上次大小，但绝不能超过当前屏幕工作区，否则小屏会裁掉页签。
        Dim work As Rectangle = Screen.PrimaryScreen.WorkingArea
        Dim wantW As Integer = XuMath.ClampInt(_settings.WindowWidth, 900, Math.Max(900, work.Width - 10))
        Dim wantH As Integer = XuMath.ClampInt(_settings.WindowHeight, 540, Math.Max(540, work.Height - 10))
        Me.ClientSize = New Size(wantW, wantH)                ' 应用尺寸
        Me.StartPosition = FormStartPosition.CenterScreen     ' 居中
        Me.MinimumSize = New Size(900, 520)                   ' 最小尺寸
        AddHandler Me.Shown, Sub(s, e)
                                 Activate()
                                 BringToFront()                ' 启动后抢到前台
                             End Sub
        Me.Font = New Font("Microsoft YaHei", 9)              ' 全局字体
        Me.AllowDrop = True                                   ' 允许拖放
        Me.KeyPreview = True                                  ' 键盘事件先到窗口
        AddHandler Me.DragEnter,                              ' 拖入
            Sub(s, e)
                If e.Data.GetDataPresent(DataFormats.FileDrop) Then e.Effect = DragDropEffects.Copy
            End Sub
        AddHandler Me.DragDrop,                               ' 放下
            Sub(s, e)
                Dim dropped As String() = CType(e.Data.GetData(DataFormats.FileDrop), String())
                If dropped IsNot Nothing Then OpenFiles(dropped)
            End Sub
        AddHandler Me.KeyDown, AddressOf XuKeyDown             ' 快捷键
        AddHandler Me.FormClosing,                             ' 保存窗口几何
            Sub(s, e)
                _settings.WindowWidth = Me.ClientSize.Width
                _settings.WindowHeight = Me.ClientSize.Height
                _settings.Save()
            End Sub
        AddHandler _renderTimer.Tick,
            Async Sub(s, e)
                Await RenderNowAsync()                                 ' 渲染节拍
            End Sub
        BuildUi()                                              ' 构建界面
        ApplyTheme()                                           ' 应用主题
        ApplySettings()                                        ' 应用预览/线程等设置
        If Not String.IsNullOrEmpty(initialFile) AndAlso File.Exists(initialFile) Then OpenPath(initialFile, True)   ' 打开启动文件
    End Sub

    ' ---------------------------------------------------------------------
    ' 界面构建
    ' ---------------------------------------------------------------------

    ''' <summary>构建全部界面。</summary>
    Private Sub BuildUi()
        BuildMenu()                                            ' 菜单先加：从窗口顶部往下排
        BuildToolbar()                                         ' 工具栏后加：紧贴菜单下方
        ' 中央查看器 + 胶片条
        Dim center As New Panel()                              ' 中央
        center.Dock = DockStyle.Fill
        center.BackColor = Color.FromArgb(14, 16, 22)
        _filmstrip = New XuFilmstrip()                         ' 胶片条
        _filmstrip.Dock = DockStyle.Bottom
        AddHandler _filmstrip.Selected,                        ' 切换
            Sub(i)
                If i >= 0 AndAlso i < _files.Count Then OpenIndex(i)
            End Sub
        _viewer = New XuViewer()                               ' 查看器
        _viewer.Dock = DockStyle.Fill
        AddHandler _viewer.Picked, AddressOf OnPickWhiteBalance   ' 吸管
        center.Controls.Add(_viewer) : center.Controls.Add(_filmstrip)   ' 加入
        ' 左侧 10 页签
        _leftPanel = New Panel()                               ' 左侧
        _leftPanel.Dock = DockStyle.Left
        _leftPanel.Width = 330
        _leftPanel.Padding = New Padding(4)
        _tabs = New TabControl()                               ' 页签
        With _tabs
            .Dock = DockStyle.Fill
            .Alignment = TabAlignment.Top
            .Multiline = True
            .SizeMode = TabSizeMode.Fixed
            .ItemSize = New Size(62, 26)
        End With
        _tabs.TabPages.Add(BuildImportPage())                  ' 导入
        _tabs.TabPages.Add(BuildQuickPage())                   ' 快速
        _tabs.TabPages.Add(BuildFilmPage())                    ' 胶片
        _tabs.TabPages.Add(BuildTonePage())                    ' 明暗
        _tabs.TabPages.Add(BuildColorPage())                   ' 颜色
        _tabs.TabPages.Add(BuildDetailPage())                  ' 细节
        _tabs.TabPages.Add(BuildEffectsPage())                 ' 特效 + 水印
        _tabs.TabPages.Add(BuildGeometryPage())                ' 几何
        _tabs.TabPages.Add(BuildCvPage())                      ' 视觉
        _tabs.TabPages.Add(BuildPresetPage())                  ' 预设
        _leftPanel.Controls.Add(_tabs)                         ' 加入左侧
        ' 右侧直方图/曲线/信息
        _rightPanel = New Panel()                              ' 右侧
        _rightPanel.Dock = DockStyle.Right
        _rightPanel.Width = 300
        _rightPanel.Padding = New Padding(6)
        _histogram = New XuHistogramControl()                  ' 直方图
        _histogram.Dock = DockStyle.Top
        Dim channelBar As New Panel()                          ' 通道按钮行
        channelBar.Dock = DockStyle.Top
        channelBar.Height = 30
        Dim channels As String() = {"RGB", "R", "G", "B"}     ' 四个通道
        For i = 0 To 3
            Dim idx As Integer = i                             ' 闭包捕获副本
            Dim b As New Button()                              ' 按钮
            With b
                .Text = channels(i) : .Left = 4 + i * 68 : .Top = 2 : .Width = 62 : .Height = 24 : .FlatStyle = FlatStyle.Flat
            End With
            AddHandler b.Click, Sub(s, e) _curveEditor.Channel = idx   ' 切换
            channelBar.Controls.Add(b)                         ' 加入
        Next
        _curveEditor = New XuCurveEditor()                     ' 曲线
        _curveEditor.Dock = DockStyle.Top
        AddHandler _curveEditor.Changed,                       ' 曲线变化
            Sub()
                BeforeChange()
                ScheduleRender()
            End Sub
        _infoLabel = New Label()                               ' 信息
        With _infoLabel
            .Dock = DockStyle.Fill : .ForeColor = Color.Gainsboro : .Padding = New Padding(6)
        End With
        _rightPanel.Controls.Add(_infoLabel) : _rightPanel.Controls.Add(_curveEditor) : _rightPanel.Controls.Add(channelBar) : _rightPanel.Controls.Add(_histogram)
        ' 状态栏
        Dim status As New StatusStrip()                        ' 状态栏
        status.BackColor = Color.FromArgb(20, 24, 32)
        _statusLabel = New ToolStripStatusLabel("就绪")        ' 文本
        _statusLabel.ForeColor = Color.Gainsboro
        status.Items.Add(_statusLabel)                         ' 加入
        ' 组装：徐某用一层 body 容器把“左中右”包起来，菜单/工具栏/状态栏留在窗体层级，
        ' 这样停靠互不打架。Fill 面板放在 z 序最前，布局器最后处理它，只吃剩余空间。
        Dim body As New Panel()                                ' 主体容器
        body.Dock = DockStyle.Fill
        body.BackColor = Color.FromArgb(14, 16, 22)
        body.Controls.Add(_leftPanel)                          ' 左
        body.Controls.Add(_rightPanel)                         ' 右
        body.Controls.Add(center)                              ' 中央最后加
        body.Controls.SetChildIndex(center, 0)                 ' Fill 放最前，最后处理
        Me.Controls.Add(status)                                ' 状态
        Me.Controls.Add(body)                                  ' 主体
        Me.Controls.SetChildIndex(body, 0)                     ' 主体最后吃剩余空间
        _refresh.Add(Sub() _curveEditor.SetCurves(_params.Curve, _curveEditor.Channel))   ' 曲线刷新
    End Sub

    ''' <summary>顶部工具栏。</summary>
    Private _toolbar As ToolStrip

    Private Sub BuildToolbar()
        _toolbar = New ToolStrip()                             ' 工具栏
        With _toolbar
            .GripStyle = ToolStripGripStyle.Hidden
            .BackColor = Color.FromArgb(30, 36, 46)
            .ForeColor = Color.Gainsboro
            .Padding = New Padding(4, 2, 4, 2)
        End With
        _toolbar.Items.Add(ToolButton("打开", Sub() ShowOpenDialog()))        ' 打开
        _toolbar.Items.Add(ToolButton("保存", Sub() SaveImage(False)))         ' 保存
        _toolbar.Items.Add(ToolButton("导出", Sub() QuickExport()))            ' 导出
        _toolbar.Items.Add(ToolButton("批处理", Sub() ShowBatch()))            ' 批处理
        _toolbar.Items.Add(New ToolStripSeparator())                           ' 分隔
        _toolbar.Items.Add(ToolButton("撤销", Sub() Undo()))                   ' 撤销
        _toolbar.Items.Add(ToolButton("重做", Sub() Redo()))                   ' 重做
        _toolbar.Items.Add(New ToolStripSeparator())                           ' 分隔
        _toolbar.Items.Add(ToolButton("对比", Sub() ToggleCompare()))          ' 对比
        _toolbar.Items.Add(ToolButton("适应", Sub() _viewer.Fit()))            ' 适应
        _toolbar.Items.Add(ToolButton("100%", Sub() _viewer.ActualSize()))     ' 100%
        _toolbar.Items.Add(ToolButton("吸管", Sub() TogglePick()))             ' 吸管
        _toolbar.Items.Add(ToolButton("人脸", Sub() DetectFace()))             ' 人脸
        _toolbar.Items.Add(New ToolStripSeparator())                           ' 分隔
        Dim tl As New ToolStripLabel("主题")                                   ' 标签
        tl.ForeColor = Color.Gainsboro
        _toolbar.Items.Add(tl)                                                 ' 加入
        _themeCombo = New ToolStripComboBox()                                  ' 主题下拉
        _themeCombo.Width = 130
        _themeCombo.DropDownStyle = ComboBoxStyle.DropDownList
        _themeCombo.Items.AddRange(New Object() {"透明浅玻璃", "午夜深玻璃", "简约浅玻璃", "玫瑰晨光", "森林翡翠", "极简纯白", "极简深空", "蓝紫霓虹"})   ' 8 套
        _themeCombo.SelectedIndex = XuMath.ClampInt(_settings.Theme, 0, 7)     ' 初值
        AddHandler _themeCombo.SelectedIndexChanged,                           ' 切换
            Sub(s, e)
                _settings.Theme = _themeCombo.SelectedIndex
                ApplyTheme()
            End Sub
        _toolbar.Items.Add(_themeCombo)                                        ' 加入
        _toolbar.Items.Add(ToolButton("关于",
            Sub()
                Using dlgAbout As New XuAboutDialog()
                    dlgAbout.ShowDialog(Me)
                End Using
            End Sub))                                                          ' 关于
        Me.Controls.Add(_toolbar)                                              ' 加入窗口
    End Sub

    ''' <summary>创建工具栏按钮（方法名不叫 Button，避免与控件类型同名）。</summary>
    Private Function ToolButton(text As String, action As Action) As ToolStripButton
        Dim b As New ToolStripButton(text)                     ' 按钮
        With b
            .DisplayStyle = ToolStripItemDisplayStyle.Text
            .ForeColor = Color.Gainsboro
            .AutoSize = False
            .Width = 62
        End With
        AddHandler b.Click, Sub(s, e) action()                 ' 绑定
        Return b                                               ' 返回
    End Function

    ''' <summary>菜单（与工具栏并列，提供完整功能入口）。</summary>
    Private Sub BuildMenu()
        Dim menu As New MenuStrip()                            ' 菜单
        menu.BackColor = Color.FromArgb(26, 32, 42)
        menu.ForeColor = Color.Gainsboro
        Dim file As New ToolStripMenuItem("文件")              ' 文件
        file.DropDownItems.Add("打开图片…(Ctrl+O)", Nothing, Sub(s, e) ShowOpenDialog())     ' 打开
        file.DropDownItems.Add("打开文件夹…", Nothing, Sub(s, e) ShowOpenFolderDialog())     ' 文件夹
        file.DropDownItems.Add("从剪贴板粘贴", Nothing, Sub(s, e) PasteClipboard())          ' 粘贴
        file.DropDownItems.Add(New ToolStripSeparator())
        file.DropDownItems.Add("保存(Ctrl+S)", Nothing, Sub(s, e) SaveImage(False))           ' 保存
        file.DropDownItems.Add("另存为…", Nothing, Sub(s, e) SaveImage(True))                ' 另存
        file.DropDownItems.Add("导出…(Ctrl+E)", Nothing, Sub(s, e) QuickExport())             ' 导出
        file.DropDownItems.Add("批处理…(Ctrl+B)", Nothing, Sub(s, e) ShowBatch())             ' 批量
        file.DropDownItems.Add(New ToolStripSeparator())
        file.DropDownItems.Add("退出", Nothing, Sub(s, e) Me.Close())                        ' 退出
        Dim edit As New ToolStripMenuItem("编辑")             ' 编辑
        edit.DropDownItems.Add("撤销(Ctrl+Z)", Nothing, Sub(s, e) Undo())                    ' 撤销
        edit.DropDownItems.Add("重做(Ctrl+Y)", Nothing, Sub(s, e) Redo())                    ' 重做
        edit.DropDownItems.Add("复制设置(Ctrl+Alt+C)", Nothing, Sub(s, e) CopySettings())    ' 复制
        edit.DropDownItems.Add("粘贴设置(Ctrl+Alt+V)", Nothing, Sub(s, e) PasteSettings())   ' 粘贴
        edit.DropDownItems.Add("重置全部", Nothing, Sub(s, e) ResetAll())                     ' 重置
        Dim view As New ToolStripMenuItem("视图")             ' 视图
        view.DropDownItems.Add("适应窗口(Ctrl+0)", Nothing, Sub(s, e) _viewer.Fit())          ' 适应
        view.DropDownItems.Add("100%(Ctrl+1)", Nothing, Sub(s, e) _viewer.ActualSize())        ' 100
        view.DropDownItems.Add("前后对比(\)", Nothing, Sub(s, e) ToggleCompare())              ' 对比
        view.DropDownItems.Add("全屏(F11)", Nothing, Sub(s, e) ToggleFullscreen())            ' 全屏
        Dim tools As New ToolStripMenuItem("工具")            ' 工具
        tools.DropDownItems.Add("自动白平衡", Nothing, Sub(s, e) AutoWhiteBalance())          ' 自动 WB
        tools.DropDownItems.Add("自动曝光", Nothing, Sub(s, e) AutoExposure())                ' 自动曝光
        tools.DropDownItems.Add("人脸定位(F)", Nothing, Sub(s, e) DetectFace())               ' 人脸
        tools.DropDownItems.Add("首选项…(Ctrl+,)", Nothing, Sub(s, e) ShowSettings())         ' 设置
        Dim help As New ToolStripMenuItem("帮助")             ' 帮助
        help.DropDownItems.Add("快捷键", Nothing,
            Sub(s, e)
                MessageBox.Show("Ctrl+O 打开 / Ctrl+S 保存 / Ctrl+E 导出 / Ctrl+B 批处理" & vbCrLf &
                                "Ctrl+Z 撤销 / Ctrl+Y 重做 / \ 对比 / W 吸管 / F 人脸" & vbCrLf &
                                "Ctrl+0 适应 / Ctrl+1 100% / Ctrl++ 放大 / Ctrl+- 缩小" & vbCrLf &
                                "← → 上一张/下一张 / F11 全屏 / Ctrl+, 首选项", "快捷键")
            End Sub)
        help.DropDownItems.Add("关于", Nothing,
            Sub(s, e)
                Using dlgAbout As New XuAboutDialog()
                    dlgAbout.ShowDialog(Me)
                End Using
            End Sub)                                                                                ' 关于
        menu.Items.Add(file) : menu.Items.Add(edit) : menu.Items.Add(view) : menu.Items.Add(tools) : menu.Items.Add(help)
        Me.MainMenuStrip = menu                                 ' 设为主菜单
        Me.Controls.Add(menu)                                   ' 加入
    End Sub

    ''' <summary>创建一个页签。</summary>
    Private Function MakePage(title As String) As TabPage
        Dim page As New TabPage(title)
        page.BackColor = Color.FromArgb(26, 30, 38)
        Return page
    End Function

    ''' <summary>页签里的滚动容器。</summary>
    Private Function MakeHost(page As TabPage) As FlowLayoutPanel
        Dim host As New FlowLayoutPanel()                       ' 容器
        With host
            .Dock = DockStyle.Fill : .FlowDirection = FlowDirection.TopDown : .WrapContents = False
            .AutoScroll = True : .BackColor = Color.Transparent : .Padding = New Padding(4)
        End With
        page.Controls.Add(host)                                 ' 加入
        Return host                                             ' 返回
    End Function

    ''' <summary>页内小标题。</summary>
    Private Sub AddHeader(host As FlowLayoutPanel, text As String)
        Dim l As New Label()                                    ' 标题
        With l
            .Text = text : .AutoSize = False : .Width = 292 : .Height = 28
            .ForeColor = Color.FromArgb(120, 190, 255)
            .Font = New Font("Microsoft YaHei", 10, FontStyle.Bold)
            .Margin = New Padding(2, 8, 2, 2)
        End With
        host.Controls.Add(l)
    End Sub

    ''' <summary>创建滑块并登记刷新。</summary>
    Private Function AddSlider(host As FlowLayoutPanel, title As String, min As Double, max As Double, stepSize As Double, dec As Integer,
                               getValue As Func(Of Double), setValue As Action(Of Double)) As XuSliderRow
        Dim row As New XuSliderRow(title, min, max, stepSize, getValue(), dec,
                                   Sub(v)
                                       BeforeChange()
                                       setValue(v)
                                       ScheduleRender()
                                   End Sub)
        row.Width = 292                                         ' 宽度
        host.Controls.Add(row)                                  ' 加入
        _refresh.Add(Sub() row.SetValue(getValue()))            ' 登记刷新
        Return row                                              ' 返回
    End Function

    ''' <summary>创建开关。</summary>
    Private Sub AddCheck(host As FlowLayoutPanel, title As String, getValue As Func(Of Boolean), setValue As Action(Of Boolean))
        Dim row As New XuCheckRow(title, getValue(),
                                  Sub(v)
                                      BeforeChange()
                                      setValue(v)
                                      ScheduleRender()
                                  End Sub)
        row.Width = 292                                         ' 宽度
        host.Controls.Add(row)                                  ' 加入
        _refresh.Add(Sub() row.SetValue(getValue()))            ' 登记
    End Sub

    ''' <summary>创建下拉。</summary>
    Private Sub AddCombo(host As FlowLayoutPanel, title As String, items As String(), getIndex As Func(Of Integer), setIndex As Action(Of Integer))
        Dim row As New XuComboRow(title, items, getIndex(),
                                  Sub(v)
                                      BeforeChange()
                                      setIndex(v)
                                      ScheduleRender()
                                  End Sub)
        row.Width = 292                                         ' 宽度
        host.Controls.Add(row)                                  ' 加入
        _refresh.Add(Sub() row.SetIndex(getIndex()))            ' 登记
    End Sub

    ''' <summary>创建普通按钮。</summary>
    Private Sub AddAction(host As FlowLayoutPanel, text As String, action As Action, Optional width As Integer = 292)
        Dim b As New Button()                                   ' 按钮
        With b
            .Text = text : .Width = width : .Height = 30 : .FlatStyle = FlatStyle.Flat
            .BackColor = Color.FromArgb(48, 62, 82) : .ForeColor = Color.White : .Margin = New Padding(2, 4, 2, 4)
        End With
        AddHandler b.Click, Sub(s, e) action()                  ' 绑定
        host.Controls.Add(b)                                    ' 加入
    End Sub

    ''' <summary>导入页。</summary>
    Private Function BuildImportPage() As TabPage
        Dim page As TabPage = MakePage("导入") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "文件与导入")
        AddAction(host, "打开图片…", Sub() ShowOpenDialog())        ' 打开
        AddAction(host, "打开文件夹…", Sub() ShowOpenFolderDialog())   ' 文件夹
        AddAction(host, "从剪贴板粘贴", Sub() PasteClipboard())      ' 剪贴板
        AddHeader(host, "最近文件")
        _recentList = New ListBox()                                ' 最近
        With _recentList
            .Width = 292 : .Height = 200 : .BackColor = Color.FromArgb(20, 24, 32)
            .ForeColor = Color.Gainsboro : .BorderStyle = BorderStyle.FixedSingle
        End With
        AddHandler _recentList.DoubleClick,                        ' 双击打开
            Sub(s, e)
                If _recentList.SelectedItem IsNot Nothing Then OpenPath(_recentList.SelectedItem.ToString(), True)
            End Sub
        host.Controls.Add(_recentList)                             ' 加入
        For Each r As String In _settings.Recent
            _recentList.Items.Add(r)                               ' 填充
        Next
        AddHeader(host, "当前图片信息")
        Dim info As New Label()                                    ' 信息
        With info
            .Width = 292 : .Height = 120 : .ForeColor = Color.Gainsboro : .Text = "尚未打开图片"
        End With
        host.Controls.Add(info)                                    ' 加入
        _refresh.Add(
            Sub()
                If _source Is Nothing Then
                    info.Text = "尚未打开图片"
                Else
                    info.Text = "文件：" & Path.GetFileName(If(_files.Count > 0, _files(Math.Max(0, _index)), "")) & vbCrLf &
                                "尺寸：" & _source.Width & " × " & _source.Height & vbCrLf &
                                "格式：ARGB32" & vbCrLf &
                                "索引：" & (_index + 1) & " / " & _files.Count
                End If
            End Sub)                                               ' 刷新
        Return page                                                ' 返回
    End Function

    ''' <summary>快速页。</summary>
    Private Function BuildQuickPage() As TabPage
        Dim page As TabPage = MakePage("快速") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "一键工具")
        AddAction(host, "自动白平衡（灰世界）", Sub() AutoWhiteBalance())   ' 自动 WB
        AddAction(host, "自动曝光（中位亮度）", Sub() AutoExposure())       ' 自动曝光
        AddAction(host, "重置全部参数", Sub() ResetAll())                   ' 重置
        AddHeader(host, "基础影调")
        AddSlider(host, "曝光 EV", -5, 5, 0.01, 2, Function() _params.Exposure, Sub(v) _params.Exposure = v)
        AddSlider(host, "对比度", -100, 100, 1, 0, Function() _params.Contrast, Sub(v) _params.Contrast = v)
        AddSlider(host, "高光", -100, 100, 1, 0, Function() _params.Highlights, Sub(v) _params.Highlights = v)
        AddSlider(host, "阴影", -100, 100, 1, 0, Function() _params.ShadowAdj, Sub(v) _params.ShadowAdj = v)
        AddSlider(host, "白色色阶", -100, 100, 1, 0, Function() _params.Whites, Sub(v) _params.Whites = v)
        AddSlider(host, "黑色色阶", -100, 100, 1, 0, Function() _params.Blacks, Sub(v) _params.Blacks = v)
        AddSlider(host, "亮度", -100, 100, 1, 0, Function() _params.Brightness, Sub(v) _params.Brightness = v)
        AddSlider(host, "伽马", 0.1, 3.0, 0.01, 2, Function() _params.Gamma, Sub(v) _params.Gamma = v)
        AddHeader(host, "颜色与细节")
        AddSlider(host, "饱和度", -100, 100, 1, 0, Function() _params.Saturation, Sub(v) _params.Saturation = v)
        AddSlider(host, "自然饱和度", -100, 100, 1, 0, Function() _params.Vibrance, Sub(v) _params.Vibrance = v)
        AddSlider(host, "清晰度", -100, 100, 1, 0, Function() _params.Clarity, Sub(v) _params.Clarity = v)
        AddSlider(host, "锐化", 0, 200, 1, 0, Function() _params.SharpenAmount, Sub(v) _params.SharpenAmount = v)
        AddSlider(host, "亮度降噪", 0, 100, 1, 0, Function() _params.DenoiseLuma, Sub(v) _params.DenoiseLuma = v)
        AddCheck(host, "启用暗角", Function() _params.VignetteEnabled, Sub(v) _params.VignetteEnabled = v)
        AddSlider(host, "暗角强度", -100, 100, 1, 0, Function() _params.VignetteAmount, Sub(v) _params.VignetteAmount = v)
        Return page
    End Function

    ''' <summary>胶片页。</summary>
    Private Function BuildFilmPage() As TabPage
        Dim page As TabPage = MakePage("胶片") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "胶片与相纸")
        Dim films As List(Of XuFilmProfile) = XuFilm.Films()       ' 胶片表
        Dim filmNames As String() = films.Select(Function(f) f.NameZh).ToArray()   ' 名称
        AddCombo(host, "胶片", filmNames,
                 Function() films.FindIndex(Function(f) f.Id = _params.FilmStock),
                 Sub(i)
                     If i >= 0 Then _params.FilmStock = films(i).Id
                 End Sub)                                          ' 胶片
        Dim prints As List(Of XuPrintProfile) = XuFilm.Prints()     ' 相纸表
        Dim printNames As String() = prints.Select(Function(f) f.NameZh).ToArray()   ' 名称
        AddCombo(host, "相纸", printNames,
                 Function() prints.FindIndex(Function(f) f.Id = _params.PrintStock),
                 Sub(i)
                     If i >= 0 Then _params.PrintStock = prints(i).Id
                 End Sub)                                          ' 相纸
        AddSlider(host, "胶片强度", 0, 1, 0.01, 2, Function() _params.FilmStrength, Sub(v) _params.FilmStrength = v)
        AddSlider(host, "胶片曝光", -3, 3, 0.01, 2, Function() _params.FilmExposure, Sub(v) _params.FilmExposure = v)
        AddSlider(host, "放大曝光", -3, 3, 0.01, 2, Function() _params.PrintExposure, Sub(v) _params.PrintExposure = v)
        AddSlider(host, "黄滤镜", -100, 100, 1, 0, Function() _params.PrintY, Sub(v) _params.PrintY = v)
        AddSlider(host, "洋红滤镜", -100, 100, 1, 0, Function() _params.PrintM, Sub(v) _params.PrintM = v)
        AddSlider(host, "预闪", 0, 100, 1, 0, Function() _params.Preflash, Sub(v) _params.Preflash = v)
        AddCheck(host, "自动测光", Function() _params.AutoExposure, Sub(v) _params.AutoExposure = v)
        AddCheck(host, "扩展动态范围 EDR", Function() _params.EdrEnabled, Sub(v) _params.EdrEnabled = v)
        AddHeader(host, "颗粒")
        AddCheck(host, "启用颗粒", Function() _params.GrainEnabled, Sub(v) _params.GrainEnabled = v)
        AddSlider(host, "颗粒强度", 0, 100, 1, 0, Function() _params.GrainAmount, Sub(v) _params.GrainAmount = v)
        AddSlider(host, "颗粒大小", 0.5, 4, 0.1, 1, Function() _params.GrainSize, Sub(v) _params.GrainSize = v)
        AddSlider(host, "颗粒粗糙度", 0, 100, 1, 0, Function() _params.GrainRoughness, Sub(v) _params.GrainRoughness = v)
        AddSlider(host, "彩色颗粒", 0, 100, 1, 0, Function() _params.GrainColor, Sub(v) _params.GrainColor = v)
        AddHeader(host, "空间效果")
        AddCheck(host, "光晕 Halation", Function() _params.HalationEnabled, Sub(v) _params.HalationEnabled = v)
        AddSlider(host, "光晕强度", 0, 100, 1, 0, Function() _params.HalationAmount, Sub(v) _params.HalationAmount = v)
        AddSlider(host, "光晕范围", 0.2, 3, 0.05, 2, Function() _params.HalationScale, Sub(v) _params.HalationScale = v)
        AddSlider(host, "高光保护", 0, 10, 0.1, 1, Function() _params.HalationProtect, Sub(v) _params.HalationProtect = v)
        AddCheck(host, "眩光 Glare", Function() _params.GlareEnabled, Sub(v) _params.GlareEnabled = v)
        AddSlider(host, "眩光强度", 0, 100, 1, 0, Function() _params.GlareAmount, Sub(v) _params.GlareAmount = v)
        AddSlider(host, "眩光阈值", 0, 100, 1, 0, Function() _params.GlareThreshold, Sub(v) _params.GlareThreshold = v)
        AddCheck(host, "柔光镜 Diffusion", Function() _params.DiffusionEnabled, Sub(v) _params.DiffusionEnabled = v)
        AddCombo(host, "柔光类型", New String() {"黑柔", "白柔", "珠光"}, Function() _params.DiffusionType, Sub(v) _params.DiffusionType = v)
        AddSlider(host, "柔光强度", 0, 100, 1, 0, Function() _params.DiffusionStrength, Sub(v) _params.DiffusionStrength = v)
        AddCheck(host, "对比遮罩", Function() _params.ContrastMaskEnabled, Sub(v) _params.ContrastMaskEnabled = v)
        AddSlider(host, "高光扩展", -100, 100, 1, 0, Function() _params.ContrastMaskHighlights, Sub(v) _params.ContrastMaskHighlights = v)
        AddSlider(host, "阴影压缩", -100, 100, 1, 0, Function() _params.ContrastMaskShadows, Sub(v) _params.ContrastMaskShadows = v)
        AddCheck(host, "场景宽容度", Function() _params.SceneLatitudeEnabled, Sub(v) _params.SceneLatitudeEnabled = v)
        AddSlider(host, "高光容纳", 0, 4, 0.1, 1, Function() _params.SceneHighRoom, Sub(v) _params.SceneHighRoom = v)
        AddSlider(host, "阴影容纳", 0, 4, 0.1, 1, Function() _params.SceneShadowRoom, Sub(v) _params.SceneShadowRoom = v)
        AddSlider(host, "过渡柔和", 1, 6, 0.1, 1, Function() _params.SceneRolloff, Sub(v) _params.SceneRolloff = v)
        AddSlider(host, "镜头柔化", 0, 100, 1, 0, Function() _params.LensBlur, Sub(v) _params.LensBlur = v)
        Return page
    End Function

    ''' <summary>明暗页：曲线 + 黑白场。</summary>
    Private Function BuildTonePage() As TabPage
        Dim page As TabPage = MakePage("明暗") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "曲线")
        AddCheck(host, "启用曲线", Function() _params.Curve.Enabled, Sub(v) _params.Curve.Enabled = v)
        AddAction(host, "曲线复位为线性",
                  Sub()
                      BeforeChange()
                      _params.Curve.Reset()
                      RefreshAll()
                      ScheduleRender()
                  End Sub)                                       ' 复位
        Dim hint As New Label()                                  ' 提示
        With hint
            .Text = "在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。"
            .Width = 292 : .Height = 60 : .ForeColor = Color.FromArgb(150, 170, 190)
        End With
        host.Controls.Add(hint)                                  ' 加入
        AddHeader(host, "黑白场与伽马")
        AddSlider(host, "输入黑场", 0, 0.5, 0.001, 3, Function() _params.BlackPoint, Sub(v) _params.BlackPoint = v)
        AddSlider(host, "输入白场", 0.5, 1, 0.001, 3, Function() _params.WhitePoint, Sub(v) _params.WhitePoint = v)
        AddSlider(host, "伽马", 0.1, 3.0, 0.01, 2, Function() _params.Gamma, Sub(v) _params.Gamma = v)
        AddSlider(host, "白色色阶", -100, 100, 1, 0, Function() _params.Whites, Sub(v) _params.Whites = v)
        AddSlider(host, "黑色色阶", -100, 100, 1, 0, Function() _params.Blacks, Sub(v) _params.Blacks = v)
        Return page
    End Function

    ''' <summary>颜色页。</summary>
    Private Function BuildColorPage() As TabPage
        Dim page As TabPage = MakePage("颜色") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "白平衡")
        AddCheck(host, "启用白平衡", Function() _params.WbEnabled, Sub(v) _params.WbEnabled = v)
        AddSlider(host, "色温 K", 2000, 12000, 10, 0, Function() _params.Temperature, Sub(v) _params.Temperature = v)
        AddSlider(host, "色调", -100, 100, 1, 0, Function() _params.Tint, Sub(v) _params.Tint = v)
        AddSlider(host, "红微调", -100, 100, 1, 0, Function() _params.WbShiftR, Sub(v) _params.WbShiftR = v)
        AddSlider(host, "绿微调", -100, 100, 1, 0, Function() _params.WbShiftG, Sub(v) _params.WbShiftG = v)
        AddSlider(host, "蓝微调", -100, 100, 1, 0, Function() _params.WbShiftB, Sub(v) _params.WbShiftB = v)
        AddAction(host, "灰世界自动白平衡", Sub() AutoWhiteBalance())   ' 自动
        AddHeader(host, "全局颜色")
        AddSlider(host, "饱和度", -100, 100, 1, 0, Function() _params.Saturation, Sub(v) _params.Saturation = v)
        AddSlider(host, "自然饱和度", -100, 100, 1, 0, Function() _params.Vibrance, Sub(v) _params.Vibrance = v)
        AddSlider(host, "色相偏移", -180, 180, 1, 0, Function() _params.HueShift, Sub(v) _params.HueShift = v)
        AddHeader(host, "HSL 八色区")
        Dim bandNames As String() = {"红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"}   ' 色区
        For i = 0 To 7
            Dim band As Integer = i                                ' 闭包副本
            AddHeader(host, bandNames(i) & "色区")
            AddSlider(host, "  色相", -100, 100, 1, 0, Function() _params.Hsl(band).Hue, Sub(v) _params.Hsl(band).Hue = v)
            AddSlider(host, "  饱和", -100, 100, 1, 0, Function() _params.Hsl(band).Saturation, Sub(v) _params.Hsl(band).Saturation = v)
            AddSlider(host, "  明度", -100, 100, 1, 0, Function() _params.Hsl(band).Luminance, Sub(v) _params.Hsl(band).Luminance = v)
        Next
        AddHeader(host, "三色调平衡")
        Dim rgb As String() = {"红", "绿", "蓝"}                   ' 通道名
        For i = 0 To 2
            Dim ch As Integer = i                                  ' 闭包副本
            AddSlider(host, "阴影 " & rgb(i), -100, 100, 1, 0, Function() _params.ColorBalanceShadow(ch), Sub(v) _params.ColorBalanceShadow(ch) = v)
            AddSlider(host, "中间调 " & rgb(i), -100, 100, 1, 0, Function() _params.ColorBalanceMid(ch), Sub(v) _params.ColorBalanceMid(ch) = v)
            AddSlider(host, "高光 " & rgb(i), -100, 100, 1, 0, Function() _params.ColorBalanceHigh(ch), Sub(v) _params.ColorBalanceHigh(ch) = v)
        Next
        AddHeader(host, "分离色调")
        AddCheck(host, "启用分离色调", Function() _params.SplitToneEnabled, Sub(v) _params.SplitToneEnabled = v)
        AddSlider(host, "阴影色相", 0, 360, 1, 0, Function() _params.SplitShadowHue, Sub(v) _params.SplitShadowHue = v)
        AddSlider(host, "阴影饱和", 0, 100, 1, 0, Function() _params.SplitShadowSat, Sub(v) _params.SplitShadowSat = v)
        AddSlider(host, "高光色相", 0, 360, 1, 0, Function() _params.SplitHighlightHue, Sub(v) _params.SplitHighlightHue = v)
        AddSlider(host, "高光饱和", 0, 100, 1, 0, Function() _params.SplitHighlightSat, Sub(v) _params.SplitHighlightSat = v)
        AddSlider(host, "平衡", -100, 100, 1, 0, Function() _params.SplitBalance, Sub(v) _params.SplitBalance = v)
        Return page
    End Function

    ''' <summary>细节页。</summary>
    Private Function BuildDetailPage() As TabPage
        Dim page As TabPage = MakePage("细节") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "局部对比与锐化")
        AddSlider(host, "清晰度", -100, 100, 1, 0, Function() _params.Clarity, Sub(v) _params.Clarity = v)
        AddSlider(host, "纹理", -100, 100, 1, 0, Function() _params.Texture, Sub(v) _params.Texture = v)
        AddSlider(host, "去雾", -100, 100, 1, 0, Function() _params.Dehaze, Sub(v) _params.Dehaze = v)
        AddSlider(host, "锐化强度", 0, 200, 1, 0, Function() _params.SharpenAmount, Sub(v) _params.SharpenAmount = v)
        AddSlider(host, "锐化半径", 0.3, 10, 0.1, 1, Function() _params.SharpenRadius, Sub(v) _params.SharpenRadius = v)
        AddSlider(host, "锐化阈值", 0, 100, 1, 0, Function() _params.SharpenThreshold, Sub(v) _params.SharpenThreshold = v)
        AddHeader(host, "降噪")
        AddSlider(host, "亮度降噪", 0, 100, 1, 0, Function() _params.DenoiseLuma, Sub(v) _params.DenoiseLuma = v)
        AddSlider(host, "色彩降噪", 0, 100, 1, 0, Function() _params.DenoiseChroma, Sub(v) _params.DenoiseChroma = v)
        Return page
    End Function

    ''' <summary>特效页 + 水印。</summary>
    Private Function BuildEffectsPage() As TabPage
        Dim page As TabPage = MakePage("特效") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "内置特效")
        AddCombo(host, "特效",
                 New String() {"无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"},
                 Function() CInt(_params.EffectType), Sub(v) _params.EffectType = CType(v, XuEffectType))
        AddSlider(host, "强度", 0, 100, 1, 0, Function() _params.EffectAmount, Sub(v) _params.EffectAmount = v)
        AddSlider(host, "半径/长度", 0, 64, 0.1, 1, Function() _params.EffectRadius, Sub(v) _params.EffectRadius = v)
        AddSlider(host, "角度", -180, 180, 1, 0, Function() _params.EffectAngle, Sub(v) _params.EffectAngle = v)
        AddSlider(host, "色调分离级数", 2, 32, 1, 0, Function() _params.PosterizeLevels, Sub(v) _params.PosterizeLevels = CInt(v))
        AddSlider(host, "二值化阈值", 0, 255, 1, 0, Function() _params.ThresholdValue, Sub(v) _params.ThresholdValue = CInt(v))
        AddCheck(host, "自适应阈值", Function() _params.ThresholdAdaptive, Sub(v) _params.ThresholdAdaptive = v)
        AddCheck(host, "Sobel 叠加到彩图", Function() _params.SobelOverlay, Sub(v) _params.SobelOverlay = v)
        AddSlider(host, "像素块大小", 2, 128, 1, 0, Function() _params.PixelSize, Sub(v) _params.PixelSize = v)
        AddSlider(host, "柔光阈值", 0, 100, 1, 0, Function() _params.SoftGlowThreshold, Sub(v) _params.SoftGlowThreshold = v)
        AddAction(host, "选择双色调暗部颜色",
                  Sub()
                      Dim c As Integer = PickColor("双色调暗部")
                      If c <> -1 Then
                          BeforeChange()
                          _params.DuotoneShadow = c
                          ScheduleRender()
                      End If
                  End Sub)                                       ' 暗部色
        AddAction(host, "选择双色调亮部颜色",
                  Sub()
                      Dim c As Integer = PickColor("双色调亮部")
                      If c <> -1 Then
                          BeforeChange()
                          _params.DuotoneHighlight = c
                          ScheduleRender()
                      End If
                  End Sub)                                       ' 亮部色
        AddHeader(host, "水印")
        AddCheck(host, "启用水印", Function() _params.WmEnabled, Sub(v) _params.WmEnabled = v)
        Dim textLabel As New Label()                              ' 文字标签
        textLabel.Text = "水印文字" : textLabel.Width = 292 : textLabel.ForeColor = Color.Gainsboro
        Dim wmText As New TextBox()                               ' 文字框
        wmText.Width = 292 : wmText.Text = _params.WmText
        AddHandler wmText.TextChanged,                            ' 同步
            Sub(s, e)
                BeforeChange()
                _params.WmText = wmText.Text
                ScheduleRender()
            End Sub
        _refresh.Add(Sub() wmText.Text = _params.WmText)          ' 刷新
        host.Controls.Add(textLabel) : host.Controls.Add(wmText)  ' 加入
        AddCombo(host, "位置", New String() {"左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下"},
                 Function() CInt(_params.WmPosition), Sub(v) _params.WmPosition = CType(v, XuWatermarkPosition))
        AddSlider(host, "字号%短边", 1, 20, 0.1, 1, Function() _params.WmSize, Sub(v) _params.WmSize = v)
        AddSlider(host, "不透明度", 0, 100, 1, 0, Function() _params.WmOpacity, Sub(v) _params.WmOpacity = v)
        AddSlider(host, "旋转角度", -90, 90, 1, 0, Function() _params.WmRotation, Sub(v) _params.WmRotation = v)
        AddSlider(host, "边距%", 0, 20, 0.1, 1, Function() _params.WmMargin, Sub(v) _params.WmMargin = v)
        AddCheck(host, "平铺", Function() _params.WmTile, Sub(v) _params.WmTile = v)
        AddSlider(host, "图片水印宽度%", 1, 100, 1, 0, Function() _params.WmImageScale, Sub(v) _params.WmImageScale = v)
        AddAction(host, "选择图片水印…",
                  Sub()
                      Using dlg As New OpenFileDialog()
                          dlg.Filter = "图片|*.png;*.jpg;*.jpeg;*.bmp;*.gif"
                          If dlg.ShowDialog() = DialogResult.OK Then
                              BeforeChange()
                              _params.WmImagePath = dlg.FileName
                              ScheduleRender()
                          End If
                      End Using
                  End Sub)                                       ' 图片水印
        AddAction(host, "选择水印颜色",
                  Sub()
                      Dim c As Integer = PickColor("水印颜色")
                      If c <> -1 Then
                          BeforeChange()
                          _params.WmColor = c
                          ScheduleRender()
                      End If
                  End Sub)                                       ' 颜色
        Return page
    End Function

    ''' <summary>几何页。</summary>
    Private Function BuildGeometryPage() As TabPage
        Dim page As TabPage = MakePage("几何") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "旋转与翻转")
        AddAction(host, "向左旋转 90°",
                  Sub()
                      BeforeChange()
                      _params.QuarterTurns = (_params.QuarterTurns + 3) Mod 4
                      RefreshAll()
                      ScheduleRender()
                  End Sub)                                       ' 左转
        AddAction(host, "向右旋转 90°",
                  Sub()
                      BeforeChange()
                      _params.QuarterTurns = (_params.QuarterTurns + 1) Mod 4
                      RefreshAll()
                      ScheduleRender()
                  End Sub)                                       ' 右转
        AddSlider(host, "任意角度校正", -45, 45, 0.1, 1, Function() _params.Straighten, Sub(v) _params.Straighten = v)
        AddCheck(host, "水平翻转", Function() _params.FlipH, Sub(v) _params.FlipH = v)
        AddCheck(host, "垂直翻转", Function() _params.FlipV, Sub(v) _params.FlipV = v)
        AddHeader(host, "裁剪（归一化坐标）")
        AddCheck(host, "启用裁剪", Function() _params.CropEnabled, Sub(v) _params.CropEnabled = v)
        AddSlider(host, "左边界", 0, 0.99, 0.001, 3, Function() _params.CropX, Sub(v) _params.CropX = v)
        AddSlider(host, "上边界", 0, 0.99, 0.001, 3, Function() _params.CropY, Sub(v) _params.CropY = v)
        AddSlider(host, "宽度", 0.01, 1, 0.001, 3, Function() _params.CropW, Sub(v) _params.CropW = v)
        AddSlider(host, "高度", 0.01, 1, 0.001, 3, Function() _params.CropH, Sub(v) _params.CropH = v)
        AddHeader(host, "缩放与色彩空间")
        AddCheck(host, "启用输出缩放", Function() _params.ResizeEnabled, Sub(v) _params.ResizeEnabled = v)
        AddSlider(host, "目标宽度", 0, 8000, 1, 0, Function() _params.ResizeWidth, Sub(v) _params.ResizeWidth = CInt(v))
        AddSlider(host, "目标高度", 0, 8000, 1, 0, Function() _params.ResizeHeight, Sub(v) _params.ResizeHeight = CInt(v))
        AddCheck(host, "保持宽高比", Function() _params.ResizeKeepAspect, Sub(v) _params.ResizeKeepAspect = v)
        Dim spaces As String() = {"sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"}   ' 色彩空间
        AddCombo(host, "输出色彩空间", spaces,
                 Function()
                     Dim idx As Integer = Array.IndexOf(spaces, _params.ColorSpace)
                     Return If(idx < 0, 0, idx)
                 End Function,
                 Sub(v)
                     _params.ColorSpace = spaces(XuMath.ClampInt(v, 0, spaces.Length - 1))
                 End Sub)
        Return page
    End Function

    ''' <summary>视觉工具页。</summary>
    Private Function BuildCvPage() As TabPage
        Dim page As TabPage = MakePage("视觉") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "计算机视觉工具")
        AddCheck(host, "启用 CV 工具链", Function() _params.CvEnabled, Sub(v) _params.CvEnabled = v)
        AddCheck(host, "先灰度化", Function() _params.CvUseGray, Sub(v) _params.CvUseGray = v)
        AddSlider(host, "灰度权重 R", 0, 10, 1, 0, Function() _params.GrayWeightR, Sub(v) _params.GrayWeightR = CInt(v))
        AddSlider(host, "灰度权重 G", 0, 10, 1, 0, Function() _params.GrayWeightG, Sub(v) _params.GrayWeightG = CInt(v))
        AddSlider(host, "灰度权重 B", 0, 10, 1, 0, Function() _params.GrayWeightB, Sub(v) _params.GrayWeightB = CInt(v))
        AddSlider(host, "均值滤波半径", 0, 20, 1, 0, Function() _params.MeanRadius, Sub(v) _params.MeanRadius = CInt(v))
        AddSlider(host, "CV 伽马", 0.1, 3, 0.01, 2, Function() _params.CvGamma, Sub(v) _params.CvGamma = v)
        AddCombo(host, "函数变换", New String() {"对数变换", "反色", "分段线性拉伸", "色调分离", "伪彩色"},
                 Function() CInt(_params.CvToneFunction), Sub(v) _params.CvToneFunction = CType(v, XuToneFunction))
        AddSlider(host, "函数参数", 0, 100, 1, 0, Function() _params.CvToneParam, Sub(v) _params.CvToneParam = CInt(v))
        AddCheck(host, "人脸定位", Function() _params.FaceDetectEnabled, Sub(v) _params.FaceDetectEnabled = v)
        AddCheck(host, "人脸区域柔化提亮", Function() _params.FaceEnhance, Sub(v) _params.FaceEnhance = v)
        AddAction(host, "立即检测人脸", Sub() DetectFace())         ' 检测
        AddHeader(host, "说明")
        Dim note As New Label()                                     ' 说明
        With note
            .Text = "人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。"
            .Width = 292 : .Height = 60 : .ForeColor = Color.FromArgb(150, 170, 190)
        End With
        host.Controls.Add(note)
        Return page
    End Function

    ''' <summary>预设页。</summary>
    Private Function BuildPresetPage() As TabPage
        Dim page As TabPage = MakePage("预设") : Dim host As FlowLayoutPanel = MakeHost(page)   ' 页
        AddHeader(host, "预设")
        _presetList = New ListBox()                                ' 列表
        With _presetList
            .Width = 292 : .Height = 220 : .BackColor = Color.FromArgb(20, 24, 32)
            .ForeColor = Color.Gainsboro : .BorderStyle = BorderStyle.FixedSingle
        End With
        host.Controls.Add(_presetList)                             ' 加入
        AddAction(host, "套用所选预设",
                  Sub()
                      If _presetList.SelectedItem IsNot Nothing Then ApplyPresetByName(_presetList.SelectedItem.ToString())
                  End Sub)                                          ' 套用
        AddAction(host, "保存当前为预设…", Sub() SavePresetDialog())    ' 保存
        AddAction(host, "删除所选预设", Sub() DeletePreset())           ' 删除
        AddAction(host, "导入预设文件…", Sub() ImportPreset())          ' 导入
        AddAction(host, "导出所选预设…", Sub() ExportPreset())          ' 导出
        AddHeader(host, "编辑")
        AddAction(host, "复制设置", Sub() CopySettings())               ' 复制
        AddAction(host, "粘贴设置", Sub() PasteSettings())              ' 粘贴
        AddAction(host, "重置全部", Sub() ResetAll())                   ' 重置
        RefreshPresetList()                                             ' 填充
        Return page
    End Function

    ' ---------------------------------------------------------------------
    ' 设置与主题
    ' ---------------------------------------------------------------------

    ''' <summary>应用持久化的预览/线程设置。</summary>
    Private Sub ApplySettings()
        If _settings.Threads > 0 Then                               ' 线程限制
            System.Threading.ThreadPool.SetMaxThreads(Math.Max(1, _settings.Threads), Math.Max(1, _settings.Threads))
        End If
    End Sub

    ''' <summary>应用主题（背景/面板/文字 + 深色标题栏）。</summary>
    Private Sub ApplyTheme()
        Dim t As Integer = XuMath.ClampInt(_settings.Theme, 0, 7)   ' 主题索引
        Dim back As Color = _themeBack(t), panel As Color = _themePanel(t)   ' 取色
        Me.BackColor = back                                         ' 窗口
        If _toolbar IsNot Nothing Then _toolbar.BackColor = panel   ' 工具栏
        If _leftPanel IsNot Nothing Then _leftPanel.BackColor = panel   ' 左
        If _rightPanel IsNot Nothing Then _rightPanel.BackColor = panel ' 右
        _histogram.BackColor = If(t = 5, Color.FromArgb(245, 246, 250), Color.FromArgb(22, 26, 34))   ' 直方图
        _curveEditor.BackColor = _histogram.BackColor               ' 曲线
        _infoLabel.ForeColor = If(t >= 5 AndAlso t <> 6, Color.FromArgb(40, 44, 52), Color.Gainsboro)   ' 信息文字
        _statusLabel.ForeColor = Color.Gainsboro                     ' 状态
        If _tabs IsNot Nothing Then
            For Each p As TabPage In _tabs.TabPages
                p.BackColor = panel                                  ' 页签
            Next
        End If
        Dim darkTitle As Boolean = t = 1 OrElse t = 4 OrElse t = 6 OrElse t = 7   ' 深色标题栏
        TryDarkTitleBar(darkTitle)                                   ' DWM
    End Sub

    ''' <summary>调用 DWM 让标题栏变暗（Win10/11 支持，老系统忽略）。</summary>
    Private Declare Function DwmSetWindowAttribute Lib "dwmapi.dll" (hwnd As IntPtr, attr As Integer, ByRef value As Integer, size As Integer) As Integer

    Private Sub TryDarkTitleBar(dark As Boolean)
        Try
            Dim v As Integer = If(dark, 1, 0)
            DwmSetWindowAttribute(Me.Handle, 20, v, 4)
        Catch
            ' 老系统没有该接口，忽略即可；徐某不想为了标题栏颜色牺牲兼容性。
        End Try
    End Sub

    ' ---------------------------------------------------------------------
    ' 文件操作
    ' ---------------------------------------------------------------------

    ''' <summary>弹出打开文件对话框。</summary>
    Private Sub ShowOpenDialog()
        Using dlg As New OpenFileDialog()
            dlg.Multiselect = True
            dlg.Filter = "图片|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif;*.ico;*.webp;*.arw;*.nef;*.dng;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef|所有文件|*.*"
            If dlg.ShowDialog(Me) = DialogResult.OK Then OpenFiles(dlg.FileNames)   ' 打开
        End Using
    End Sub

    ''' <summary>打开文件夹里所有图片。</summary>
    Private Sub ShowOpenFolderDialog()
        Using dlg As New FolderBrowserDialog()          ' 目录框
            If dlg.ShowDialog(Me) = DialogResult.OK Then
                Dim files As String() = Directory.GetFiles(dlg.SelectedPath)   ' 文件
                OpenFiles(files.Where(Function(f) IsImage(f)).ToArray())       ' 只取图片
            End If
        End Using
    End Sub

    ''' <summary>内部：常见图片扩展名。</summary>
    Private Shared Function IsImage(f As String) As Boolean
        Dim e As String = Path.GetExtension(f).ToLowerInvariant()   ' 扩展名
        Dim exts As String() = {".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff", ".gif", ".ico", ".webp",
                                ".arw", ".nef", ".dng", ".cr2", ".cr3", ".raf", ".orf", ".rw2", ".pef"}
        Return Array.IndexOf(exts, e) >= 0                          ' 判断
    End Function

    ''' <summary>打开一组文件。</summary>
    Private Sub OpenFiles(files As String())
        For Each f As String In files
            If File.Exists(f) AndAlso IsImage(f) Then
                _files.Add(f)
                AddRecent(f)
            End If
        Next
        RefreshFilmstrip()                                          ' 刷新胶片条
        If _files.Count > 0 AndAlso _source Is Nothing Then OpenIndex(0)   ' 首次自动打开
    End Sub

    ''' <summary>打开指定路径（可加入列表）。</summary>
    Private Sub OpenPath(filePath As String, addToList As Boolean)
        If addToList AndAlso Not _files.Contains(filePath) Then
            _files.Add(filePath)
            AddRecent(filePath)
        End If
        OpenIndex(_files.IndexOf(filePath))                          ' 打开
    End Sub

    ''' <summary>打开列表中的第 index 张。</summary>
    Private Sub OpenIndex(index As Integer)
        If index < 0 OrElse index >= _files.Count Then Return        ' 越界
        Try
            _statusLabel.Text = "正在读取 " & Path.GetFileName(_files(index)) & " …"   ' 状态
            Cursor = Cursors.WaitCursor                              ' 忙碌
            Dim src As XuBitmap = XuBitmap.FromFile(_files(index))    ' 读取
            _source = src                                            ' 保存原图
            _previewSource = src.FitPreview(_settings.PreviewEdge)    ' 预览图
            _index = index                                           ' 索引
            _viewer.SetImage(_previewSource, _previewSource)          ' 显示
            _viewer.Fit()                                            ' 适应
            _statusLabel.Text = "已打开 " & Path.GetFileName(_files(index)) & "（" & src.Width & "×" & src.Height & "）"   ' 状态
            RefreshFilmstrip()                                       ' 胶片条
            RefreshAll()                                             ' 面板
            _histogram.SetData(XuImageOps.Histogram(_previewSource))  ' 直方图
            UpdateInfo()                                             ' 信息
            ScheduleRender()                                         ' 渲染
        Catch ex As Exception
            MessageBox.Show("打开失败：" & ex.Message & vbCrLf & vbCrLf & "提示：若为 RAW 文件，程序会尝试提取内嵌 JPEG 预览；失败则请先导出为 DNG/TIFF。",
                            "打开失败", MessageBoxButtons.OK, MessageBoxIcon.Warning)   ' 提示
        Finally
            Cursor = Cursors.Default                                 ' 恢复
        End Try
    End Sub

    ''' <summary>从剪贴板读取图片。</summary>
    Private Sub PasteClipboard()
        Try
            If Not Clipboard.ContainsImage() Then
                MessageBox.Show("剪贴板里没有图片。", "粘贴")        ' 校验
                Return
            End If
            Dim img As Image = Clipboard.GetImage()                  ' 取图
            Using bmp As New Bitmap(img)                             ' 转换
                _source = XuBitmap.FromBitmap(bmp)                   ' 容器
            End Using
            _previewSource = _source.FitPreview(_settings.PreviewEdge)   ' 预览
            _files.Add("clipboard.png") : _thumbs.Add(_previewSource.FitPreview(140))   ' 占位文件名 + 缩略
            _index = _files.Count - 1                                ' 索引
            _viewer.SetImage(_previewSource, _previewSource) : _viewer.Fit()   ' 显示
            RefreshFilmstrip() : RefreshAll() : UpdateInfo() : ScheduleRender()   ' 刷新
        Catch ex As Exception
            MessageBox.Show("粘贴失败：" & ex.Message, "粘贴")        ' 错误
        End Try
    End Sub

    ''' <summary>内部：加入最近文件。</summary>
    Private Sub AddRecent(filePath As String)
        _settings.Recent.Remove(filePath)                            ' 去重
        _settings.Recent.Insert(0, filePath)                         ' 插到最前
        While _settings.Recent.Count > 12
            _settings.Recent.RemoveAt(_settings.Recent.Count - 1)     ' 限制
        End While
        _settings.Save()                                             ' 保存
        If _recentList IsNot Nothing Then                            ' 刷新 UI
            _recentList.Items.Clear()
            For Each r As String In _settings.Recent
                _recentList.Items.Add(r)
            Next
        End If
    End Sub

    ''' <summary>内部：刷新胶片条缩略图。</summary>
    Private Sub RefreshFilmstrip()
        While _thumbs.Count < _files.Count                           ' 补齐缩略图
            Try
                Dim bmp As XuBitmap = XuBitmap.FromFile(_files(_thumbs.Count))   ' 读取
                _thumbs.Add(bmp.FitPreview(140))                     ' 缩略
            Catch
                _thumbs.Add(New XuBitmap(10, 10))                    ' 失败占位
            End Try
        End While
        _filmstrip.SetItems(_thumbs, _files, _index)                 ' 更新
    End Sub

    ''' <summary>内部：更新右侧信息。</summary>
    Private Sub UpdateInfo()
        If _source Is Nothing Then
            _infoLabel.Text = "未打开图片"                           ' 空
            Return
        End If
        Dim avg As Integer = XuImageOps.AverageColor(_previewSource)  ' 平均色
        Dim film As XuFilmProfile = XuFilm.FindFilm(_params.FilmStock)   ' 胶片
        Dim paper As XuPrintProfile = XuFilm.FindPrint(_params.PrintStock)   ' 相纸
        _infoLabel.Text = "文件：" & Path.GetFileName(_files(Math.Max(0, _index))) & vbCrLf &
                          "尺寸：" & _source.Width & " × " & _source.Height & vbCrLf &
                          "预览：" & _previewSource.Width & " × " & _previewSource.Height & vbCrLf &
                          "平均色：R" & ((avg >> 16) And &HFF) & " G" & ((avg >> 8) And &HFF) & " B" & (avg And &HFF) & vbCrLf &
                          "胶片：" & If(film IsNot Nothing, film.NameZh, "无") & vbCrLf &
                          "相纸：" & If(paper IsNot Nothing, paper.NameZh, "无") & vbCrLf &
                          "人脸：" & (If(_faceRect.IsEmpty, "未检测", _faceRect.X & "," & _faceRect.Y & " " & _faceRect.Width & "×" & _faceRect.Height))
    End Sub

    ' ---------------------------------------------------------------------
    ' 参数、撤销、渲染
    ' ---------------------------------------------------------------------

    ''' <summary>改动前调用：按 500ms 合并规则压入撤销栈。</summary>
    Private Sub BeforeChange()
        If _applying Then Return                                    ' 程序化应用
        If (DateTime.Now - _lastUndo).TotalMilliseconds > 500 Then   ' 合并窗口
            _undo.Add(_params.Clone())                               ' 入栈
            While _undo.Count > Math.Max(5, _settings.UndoLevels)
                _undo.RemoveAt(0)                                    ' 限制层数
            End While
            _redo.Clear()                                            ' 新改动清空重做
            _lastUndo = DateTime.Now                                 ' 记录
        End If
    End Sub

    ''' <summary>撤销。</summary>
    Private Sub Undo()
        If _undo.Count = 0 Then
            _statusLabel.Text = "没有可撤销的操作"                   ' 空
            Return
        End If
        _redo.Add(_params.Clone())                                   ' 当前进重做
        Dim p As XuParams = _undo(_undo.Count - 1)                   ' 取上一个
        _undo.RemoveAt(_undo.Count - 1)                              ' 出栈
        ApplyParams(p)                                               ' 应用
        _lastUndo = DateTime.MinValue                                ' 允许下一次立即入栈
        _statusLabel.Text = "已撤销"                                 ' 状态
    End Sub

    ''' <summary>重做。</summary>
    Private Sub Redo()
        If _redo.Count = 0 Then
            _statusLabel.Text = "没有可重做的操作"                   ' 空
            Return
        End If
        _undo.Add(_params.Clone())                                   ' 当前进撤销
        Dim p As XuParams = _redo(_redo.Count - 1)                   ' 取重做
        _redo.RemoveAt(_redo.Count - 1)                              ' 出栈
        ApplyParams(p)                                               ' 应用
        _lastUndo = DateTime.MinValue
        _statusLabel.Text = "已重做"                                 ' 状态
    End Sub

    ''' <summary>应用一整份参数（不记录撤销）。</summary>
    Private Sub ApplyParams(p As XuParams)
        _applying = True                                             ' 抑制回调
        _params = p.Clone()                                          ' 深拷贝
        RefreshAll()                                                 ' 刷新控件
        _applying = False                                            ' 恢复
        ScheduleRender()                                             ' 渲染
        UpdateInfo()                                                 ' 信息
    End Sub

    ''' <summary>刷新所有控件显示值。</summary>
    Private Sub RefreshAll()
        _applying = True                                             ' 抑制
        For Each a As Action In _refresh
            a()                                                      ' 逐个刷新
        Next
        _applying = False                                            ' 恢复
    End Sub

    ''' <summary>重置全部参数。</summary>
    Private Sub ResetAll()
        BeforeChange()                                               ' 记撤销
        _params.Reset()                                              ' 默认
        RefreshAll() : ScheduleRender() : UpdateInfo()               ' 刷新
        _statusLabel.Text = "已重置全部参数"                          ' 状态
    End Sub

    ''' <summary>内部：安排渲染（防抖 110ms）。</summary>
    Private Sub ScheduleRender()
        _renderTimer.Stop()                                          ' 重置计时
        _renderTimer.Start()                                         ' 开始
    End Sub

    ''' <summary>内部：真正渲染。</summary>
    Private Async Function RenderNowAsync() As Task
        _renderTimer.Stop()                                          ' 停止计时
        If _previewSource Is Nothing Then Return                     ' 无图
        _renderGeneration += 1                                       ' 代号
        Dim generation As Integer = _renderGeneration
        Dim snapshot As XuParams = _params.Clone()                   ' 快照
        Dim src As XuBitmap = _previewSource                         ' 预览源
        Dim result As XuRenderResult = Await Task.Run(Function()
                                                          Dim sw As Stopwatch = Stopwatch.StartNew()   ' 计时
                                                          Dim face As Rectangle = Rectangle.Empty
                                                          Dim img As XuBitmap = XuEngine.RenderPipeline(src, snapshot, True, face)   ' 渲染
                                                          sw.Stop()                                    ' 停止
                                                          Return New XuRenderResult With {
                                                              .Image = img,
                                                              .ElapsedMs = sw.Elapsed.TotalMilliseconds,
                                                              .SourceSize = New Size(src.Width, src.Height),
                                                              .Preview = True,
                                                              .Note = If(face.IsEmpty, "", "face")}
                                                      End Function)
        If generation <> _renderGeneration Then Return               ' 过期结果丢弃
        _faceRect = If(String.IsNullOrEmpty(result.Note), Rectangle.Empty, XuEngine.DetectLargestFace(result.Image))   ' 人脸区域（若启用）
        _viewer.SetImage(result.Image, _previewSource)               ' 显示
        _histogram.SetData(XuImageOps.Histogram(result.Image))       ' 直方图
        _statusLabel.Text = "渲染 " & result.ElapsedMs.ToString("F0") & " ms · 预览 " & result.Image.Width & "×" & result.Image.Height &
                            " · 线程 " & System.Threading.ThreadPool.ThreadCount   ' 状态
    End Function

    ' ---------------------------------------------------------------------
    ' 导出与批处理
    ' ---------------------------------------------------------------------

    ''' <summary>保存（False=覆盖当前，True=另存为）。</summary>
    Private Sub SaveImage(saveAs As Boolean)
        If _source Is Nothing Then
            MessageBox.Show("请先打开图片。", "保存")                ' 校验
            Return
        End If
        Dim savePath As String                                       ' 路径（变量名避开 Path 类型）
        If saveAs OrElse _files(_index) = "clipboard.png" Then
            Using dlg As New SaveFileDialog()                        ' 对话框
                dlg.Filter = "JPEG|*.jpg|PNG|*.png|BMP|*.bmp|TIFF|*.tif|ICO|*.ico"
                If dlg.ShowDialog(Me) <> DialogResult.OK Then Return  ' 取消
                savePath = dlg.FileName                              ' 路径
            End Using
        Else
            savePath = Path.Combine(If(Path.GetDirectoryName(_files(_index)), ""), Path.GetFileNameWithoutExtension(_files(_index)) & "_xu.jpg")   ' 同目录
        End If
        Try
            Cursor = Cursors.WaitCursor                              ' 忙碌
            Dim snapshot As XuParams = _params.Clone()               ' 快照
            Dim dummy As Rectangle = Rectangle.Empty                 ' 占位
            Dim full As XuBitmap = XuEngine.RenderPipeline(_source, snapshot, False, dummy)   ' 全尺寸
            Dim ext As String = Path.GetExtension(savePath).TrimStart("."c).ToLowerInvariant()   ' 格式
            If ext = "tif" OrElse ext = "tiff" Then
                XuEngine.SaveTiff16(full, savePath)                  ' 16 位 TIFF
            Else
                full.Save(savePath, ext, snapshot.ExportQuality)     ' 其它
            End If
            _statusLabel.Text = "已保存 " & savePath                 ' 状态
        Catch ex As Exception
            MessageBox.Show("保存失败：" & ex.Message, "保存")        ' 错误
        Finally
            Cursor = Cursors.Default                                 ' 恢复
        End Try
    End Sub

    ''' <summary>导出对话框 → 全尺寸渲染 → 保存（含 LUT）。</summary>
    Private Sub QuickExport()
        If _source Is Nothing Then
            MessageBox.Show("请先打开图片。", "导出")                ' 校验
            Return
        End If
        Dim dir As String = If(String.IsNullOrWhiteSpace(_settings.ExportDir), Environment.GetFolderPath(Environment.SpecialFolder.MyPictures), _settings.ExportDir)   ' 默认目录
        Using dlg As New XuExportDialog(If(_files.Count > 0, _files(Math.Max(0, _index)), "image.jpg"), _params, dir)   ' 对话框
            If dlg.ShowDialog(Me) <> DialogResult.OK Then Return      ' 取消
            Dim opt As XuExportOptions = dlg.Options                 ' 选项
            Try
                Cursor = Cursors.WaitCursor                          ' 忙碌
                _statusLabel.Text = "正在全尺寸渲染…"                 ' 状态
                Dim snapshot As XuParams = _params.Clone()           ' 快照
                If opt.Resize Then                                   ' 应用尺寸
                    snapshot.ResizeEnabled = True
                    snapshot.ResizeWidth = opt.Width
                    snapshot.ResizeHeight = opt.Height
                    snapshot.ResizeKeepAspect = opt.KeepAspect
                End If
                Dim dummy As Rectangle = Rectangle.Empty
                Dim full As XuBitmap = XuEngine.RenderPipeline(_source, snapshot, False, dummy)   ' 渲染
                If opt.SixteenBit Then
                    XuEngine.SaveTiff16(full, opt.Path)              ' 16 位 TIFF
                Else
                    full.Save(opt.Path, opt.Format, opt.Quality)     ' 常规
                End If
                _settings.ExportDir = If(Path.GetDirectoryName(opt.Path), dir) : _settings.Save()   ' 记住目录
                If opt.ExportLut Then                                ' LUT
                    Dim errMsg As String = Nothing
                    If XuEngine.ExportCubeLut(snapshot, opt.LutPath, 33, errMsg) Then
                        _statusLabel.Text = "已导出图片与 LUT"        ' 成功
                    Else
                        MessageBox.Show("LUT 导出失败：" & errMsg, "导出")   ' 失败
                    End If
                Else
                    _statusLabel.Text = "已导出 " & opt.Path         ' 状态
                End If
                MessageBox.Show("导出完成：" & vbCrLf & opt.Path & If(opt.ExportLut, vbCrLf & "LUT：" & opt.LutPath, ""),
                                "导出", MessageBoxButtons.OK, MessageBoxIcon.Information)   ' 提示
            Catch ex As Exception
                MessageBox.Show("导出失败：" & ex.Message, "导出")    ' 错误
            Finally
                Cursor = Cursors.Default                             ' 恢复
            End Try
        End Using
    End Sub

    ''' <summary>打开批量对话框。</summary>
    Private Sub ShowBatch()
        Dim dir As String = If(String.IsNullOrWhiteSpace(_settings.ExportDir), Environment.GetFolderPath(Environment.SpecialFolder.MyPictures), _settings.ExportDir)   ' 默认目录
        Using dlg As New XuBatchDialog(_params, dir)                 ' 对话框
            dlg.ShowDialog(Me)                                       ' 模态
        End Using
    End Sub

    ' ---------------------------------------------------------------------
    ' 工具
    ' ---------------------------------------------------------------------

    ''' <summary>灰世界自动白平衡：把三通道增益折算成 shift。</summary>
    Private Sub AutoWhiteBalance()
        If _previewSource Is Nothing Then
            MessageBox.Show("请先打开图片。", "自动白平衡")          ' 校验
            Return
        End If
        Dim gr As Double, gg As Double, gb As Double                 ' 增益
        XuImageOps.EstimateGrayWorld(_previewSource, gr, gg, gb)     ' 估计
        BeforeChange()                                               ' 撤销
        _params.WbEnabled = True                                     ' 打开
        _params.WbShiftR = XuMath.Clamp(Math.Log(gr) * 100.0, -100, 100)   ' 红
        _params.WbShiftG = XuMath.Clamp(Math.Log(gg) * 100.0, -100, 100)   ' 绿
        _params.WbShiftB = XuMath.Clamp(Math.Log(gb) * 100.0, -100, 100)   ' 蓝
        RefreshAll() : ScheduleRender()                              ' 刷新
        _statusLabel.Text = "自动白平衡：增益 R" & gr.ToString("F2") & " G" & gg.ToString("F2") & " B" & gb.ToString("F2")   ' 状态
    End Sub

    ''' <summary>自动曝光：按中位亮度给 EV。</summary>
    Private Sub AutoExposure()
        If _previewSource Is Nothing Then
            MessageBox.Show("请先打开图片。", "自动曝光")            ' 校验
            Return
        End If
        Dim ev As Double = XuImageOps.EstimateAutoExposureEv(_previewSource)   ' 估计
        BeforeChange()                                               ' 撤销
        _params.Exposure = XuMath.Clamp(_params.Exposure + ev, -5, 5)   ' 叠加
        RefreshAll() : ScheduleRender()                              ' 刷新
        _statusLabel.Text = "自动曝光：" & ev.ToString("F2") & " EV"   ' 状态
    End Sub

    ''' <summary>吸管取白平衡。</summary>
    Private Sub OnPickWhiteBalance(ux As Double, uy As Double, color As Color)
        If color.R + color.G + color.B < 30 Then
            _statusLabel.Text = "取样过暗，换一个中性区域"            ' 太暗
            Return
        End If
        Dim target As Double = (color.R + color.G + color.B) / 3.0   ' 目标灰
        BeforeChange()                                               ' 撤销
        _params.WbEnabled = True                                     ' 打开
        _params.WbShiftR = XuMath.Clamp(Math.Log(Math.Max(1.0, target) / Math.Max(1.0, CDbl(color.R))) * 100, -100, 100)   ' 红
        _params.WbShiftG = XuMath.Clamp(Math.Log(Math.Max(1.0, target) / Math.Max(1.0, CDbl(color.G))) * 100, -100, 100)   ' 绿
        _params.WbShiftB = XuMath.Clamp(Math.Log(Math.Max(1.0, target) / Math.Max(1.0, CDbl(color.B))) * 100, -100, 100)   ' 蓝
        RefreshAll() : ScheduleRender()                              ' 刷新
        _statusLabel.Text = "吸管白平衡：取样 RGB(" & color.R & "," & color.G & "," & color.B & ")"   ' 状态
    End Sub

    ''' <summary>人脸定位并显示区域。</summary>
    Private Sub DetectFace()
        If _previewSource Is Nothing Then
            MessageBox.Show("请先打开图片。", "人脸定位")            ' 校验
            Return
        End If
        Dim rect As Rectangle = XuEngine.DetectLargestFace(_previewSource)   ' 检测
        _faceRect = rect                                             ' 记录
        UpdateInfo()                                                 ' 信息
        _statusLabel.Text = If(rect.IsEmpty, "未检测到可信人脸区域", "人脸区域：" & rect.ToString())   ' 状态
        MessageBox.Show(If(rect.IsEmpty, "未检测到可信人脸。" & vbCrLf & "可尝试先提高对比度或换一张人像。", "检测到人脸区域：" & vbCrLf & rect.ToString()),
                        "人脸定位")                                  ' 提示
    End Sub

    ''' <summary>前后对比开关。</summary>
    Private Sub ToggleCompare()
        _viewer.Compare = Not _viewer.Compare                        ' 切换
        _statusLabel.Text = If(_viewer.Compare, "对比模式：左原图 / 右效果", "普通模式")   ' 状态
    End Sub

    ''' <summary>吸管模式开关。</summary>
    Private Sub TogglePick()
        _viewer.PickMode = Not _viewer.PickMode                      ' 切换
        _viewer.Cursor = If(_viewer.PickMode, Cursors.Cross, Cursors.Default)   ' 光标
        _statusLabel.Text = If(_viewer.PickMode, "吸管模式：点击画面中性灰区域", "普通模式")   ' 状态
    End Sub

    ''' <summary>全屏切换。</summary>
    Private Sub ToggleFullscreen()
        Me.FormBorderStyle = If(Me.FormBorderStyle = FormBorderStyle.None, FormBorderStyle.Sizable, FormBorderStyle.None)   ' 切换
        Me.WindowState = If(Me.FormBorderStyle = FormBorderStyle.None, FormWindowState.Maximized, FormWindowState.Normal)   ' 最大化
    End Sub

    ' 设置剪贴板参数。
    Private _clipboardParams As XuParams

    Private Sub CopySettings()
        _clipboardParams = _params.Clone()
        _statusLabel.Text = "已复制当前设置"
    End Sub

    Private Sub PasteSettings()
        If _clipboardParams Is Nothing Then
            _statusLabel.Text = "剪贴板里没有设置"                    ' 空
            Return
        End If
        BeforeChange() : _params.CopyFrom(_clipboardParams) : RefreshAll() : ScheduleRender()
        _statusLabel.Text = "已粘贴设置"                              ' 应用
    End Sub

    ''' <summary>弹出设置对话框。</summary>
    Private Sub ShowSettings()
        Using dlg As New XuSettingsDialog(_settings)                 ' 对话框
            If dlg.ShowDialog(Me) = DialogResult.OK Then
                _settings.Save() : ApplyTheme() : ApplySettings()    ' 保存并应用
                If _source IsNot Nothing Then                        ' 重建预览
                    _previewSource = _source.FitPreview(_settings.PreviewEdge)
                    _viewer.SetImage(_previewSource, _previewSource)
                    ScheduleRender()
                End If
            End If
        End Using
    End Sub

    ''' <summary>内部：颜色选择；返回 ARGB，取消返回 -1。</summary>
    Private Function PickColor(title As String) As Integer
        Using dlg As New ColorDialog()                               ' 颜色框
            dlg.FullOpen = True
            If dlg.ShowDialog(Me) = DialogResult.OK Then
                Return -16777216 Or (dlg.Color.R << 16) Or (dlg.Color.G << 8) Or dlg.Color.B   ' 不透明 ARGB
            End If
        End Using
        Return -1                                                    ' 取消
    End Function

    ' ---------------------------------------------------------------------
    ' 预设
    ' ---------------------------------------------------------------------

    ''' <summary>内部：刷新预设列表。</summary>
    Private Sub RefreshPresetList()
        If _presetList Is Nothing Then Return                        ' 防空
        _presetList.Items.Clear()                                    ' 清空
        For Each n As String In XuPresets.PresetNames()
            _presetList.Items.Add(n)                                 ' 填充
        Next
        If _presetList.Items.Count > 0 Then _presetList.SelectedIndex = 0   ' 默认选第一个
    End Sub

    ''' <summary>内部：套用预设。</summary>
    Private Sub ApplyPresetByName(name As String)
        Dim found As Boolean
        Dim p As XuParams = XuPresets.ByName(name, found)             ' 查
        If Not found Then
            MessageBox.Show("找不到预设：" & name, "预设")            ' 失败
            Return
        End If
        BeforeChange()                                                ' 撤销
        p.WmEnabled = _params.WmEnabled : p.WmText = _params.WmText   ' 保留水印设置
        _params = p                                                   ' 应用
        RefreshAll() : ScheduleRender() : UpdateInfo()                ' 刷新
        _statusLabel.Text = "已套用预设：" & name                     ' 状态
    End Sub

    ''' <summary>内部：保存预设。</summary>
    Private Sub SavePresetDialog()
        Dim name As String = Prompt("保存预设", "请输入预设名称：", "我的预设")   ' 输入
        If String.IsNullOrWhiteSpace(name) Then Return                ' 取消
        Dim errMsg As String = Nothing
        If XuPresets.Save(name, _params, errMsg) Then
            RefreshPresetList()
            _statusLabel.Text = "已保存预设：" & name                 ' 成功
        Else
            MessageBox.Show("保存失败：" & errMsg, "预设")            ' 失败
        End If
    End Sub

    ''' <summary>内部：删除预设。</summary>
    Private Sub DeletePreset()
        If _presetList.SelectedItem Is Nothing Then Return            ' 未选
        Dim name As String = _presetList.SelectedItem.ToString()      ' 名称
        If MessageBox.Show("确定删除预设“" & name & "”？", "删除预设", MessageBoxButtons.YesNo, MessageBoxIcon.Question) <> DialogResult.Yes Then Return   ' 确认
        Dim errMsg As String = Nothing
        If XuPresets.Delete(name, errMsg) Then
            RefreshPresetList()
            _statusLabel.Text = "已删除预设：" & name                 ' 成功
        Else
            MessageBox.Show(errMsg, "删除预设")                       ' 失败
        End If
    End Sub

    ''' <summary>内部：导入预设。</summary>
    Private Sub ImportPreset()
        Using dlg As New OpenFileDialog()                             ' 对话框
            dlg.Filter = "预设 JSON|*.json"
            If dlg.ShowDialog(Me) <> DialogResult.OK Then Return      ' 取消
            Dim name As String = Nothing, errMsg As String = Nothing
            Dim p As New XuParams()
            If Not XuPresets.ImportFile(dlg.FileName, name, p, errMsg) Then
                MessageBox.Show("导入失败：" & errMsg, "预设")        ' 失败
                Return
            End If
            If XuPresets.Save(If(String.IsNullOrWhiteSpace(name), "导入预设", name), p, errMsg) Then
                RefreshPresetList()
                _statusLabel.Text = "已导入预设：" & name             ' 保存
            Else
                MessageBox.Show("导入后保存失败：" & errMsg, "预设")  ' 失败
            End If
        End Using
    End Sub

    ''' <summary>内部：导出预设。</summary>
    Private Sub ExportPreset()
        If _presetList.SelectedItem Is Nothing Then Return            ' 未选
        Dim name As String = _presetList.SelectedItem.ToString()      ' 名称
        Dim found As Boolean
        Dim p As XuParams = XuPresets.ByName(name, found)
        If Not found Then Return                                      ' 查
        Using dlg As New SaveFileDialog()                             ' 对话框
            dlg.Filter = "预设 JSON|*.json"
            dlg.FileName = name & ".json"
            If dlg.ShowDialog(Me) <> DialogResult.OK Then Return      ' 取消
            Dim errMsg As String = Nothing
            If XuPresets.ExportFile(name, p, dlg.FileName, errMsg) Then
                _statusLabel.Text = "已导出预设：" & dlg.FileName      ' 成功
            Else
                MessageBox.Show("导出失败：" & errMsg, "预设")        ' 失败
            End If
        End Using
    End Sub

    ''' <summary>内部：简易输入框。</summary>
    Private Function Prompt(title As String, label As String, def As String) As String
        Using f As New Form()                                         ' 窗体
            f.Text = title
            f.ClientSize = New Size(380, 140)
            f.StartPosition = FormStartPosition.CenterParent
            f.FormBorderStyle = FormBorderStyle.FixedDialog
            f.MaximizeBox = False : f.MinimizeBox = False
            Dim l As New Label()                                      ' 标签
            l.Text = label : l.Left = 16 : l.Top = 18 : l.Width = 340
            Dim t As New TextBox()                                    ' 输入
            t.Text = def : t.Left = 16 : t.Top = 44 : t.Width = 340
            Dim ok As New Button()                                    ' 确定
            With ok
                .Text = "确定" : .DialogResult = DialogResult.OK : .Left = 190 : .Top = 86 : .Width = 80 : .FlatStyle = FlatStyle.Flat
            End With
            Dim cancel As New Button()                                ' 取消
            With cancel
                .Text = "取消" : .DialogResult = DialogResult.Cancel : .Left = 280 : .Top = 86 : .Width = 80 : .FlatStyle = FlatStyle.Flat
            End With
            f.Controls.Add(l) : f.Controls.Add(t) : f.Controls.Add(ok) : f.Controls.Add(cancel)
            f.AcceptButton = ok : f.CancelButton = cancel
            Return If(f.ShowDialog(Me) = DialogResult.OK, t.Text, Nothing)   ' 返回
        End Using
    End Function

    ' ---------------------------------------------------------------------
    ' 快捷键
    ' ---------------------------------------------------------------------

    Private Sub XuKeyDown(sender As Object, e As KeyEventArgs)
        If e.Control AndAlso e.KeyCode = Keys.O Then
            ShowOpenDialog() : e.SuppressKeyPress = True              ' 打开
        ElseIf e.Control AndAlso e.KeyCode = Keys.S Then
            SaveImage(e.Shift) : e.SuppressKeyPress = True            ' 保存
        ElseIf e.Control AndAlso e.KeyCode = Keys.E Then
            QuickExport() : e.SuppressKeyPress = True                 ' 导出
        ElseIf e.Control AndAlso e.KeyCode = Keys.B Then
            ShowBatch() : e.SuppressKeyPress = True                   ' 批处理
        ElseIf e.Control AndAlso e.KeyCode = Keys.Z Then
            Undo() : e.SuppressKeyPress = True                        ' 撤销
        ElseIf e.Control AndAlso e.KeyCode = Keys.Y Then
            Redo() : e.SuppressKeyPress = True                        ' 重做
        ElseIf e.Control AndAlso e.KeyCode = Keys.D0 Then
            _viewer.Fit() : e.SuppressKeyPress = True                 ' 适应
        ElseIf e.Control AndAlso e.KeyCode = Keys.D1 Then
            _viewer.ActualSize() : e.SuppressKeyPress = True          ' 100%
        ElseIf e.Control AndAlso (e.KeyCode = Keys.Oemplus OrElse e.KeyCode = Keys.Add) Then
            _viewer.ZoomAt(New Point(Width \ 2, Height \ 2), 1.2) : e.SuppressKeyPress = True   ' 放大
        ElseIf e.Control AndAlso (e.KeyCode = Keys.OemMinus OrElse e.KeyCode = Keys.Subtract) Then
            _viewer.ZoomAt(New Point(Width \ 2, Height \ 2), 1 / 1.2) : e.SuppressKeyPress = True   ' 缩小
        ElseIf e.Control AndAlso e.KeyCode = Keys.Oemcomma Then
            ShowSettings() : e.SuppressKeyPress = True                ' 设置
        ElseIf e.Control AndAlso e.Alt AndAlso e.KeyCode = Keys.C Then
            CopySettings() : e.SuppressKeyPress = True                ' 复制设置
        ElseIf e.Control AndAlso e.Alt AndAlso e.KeyCode = Keys.V Then
            PasteSettings() : e.SuppressKeyPress = True               ' 粘贴设置
        ElseIf e.KeyCode = Keys.F11 Then
            ToggleFullscreen() : e.SuppressKeyPress = True            ' 全屏
        ElseIf e.KeyCode = Keys.OemPipe OrElse e.KeyCode = Keys.OemBackslash Then
            ToggleCompare() : e.SuppressKeyPress = True               ' 对比
        ElseIf e.KeyCode = Keys.W Then
            TogglePick() : e.SuppressKeyPress = True                  ' 吸管
        ElseIf e.KeyCode = Keys.F Then
            DetectFace() : e.SuppressKeyPress = True                  ' 人脸
        ElseIf e.KeyCode = Keys.Left Then
            If _index > 0 Then OpenIndex(_index - 1)                  ' 上一张
            e.SuppressKeyPress = True
        ElseIf e.KeyCode = Keys.Right Then
            If _index >= 0 AndAlso _index < _files.Count - 1 Then OpenIndex(_index + 1)   ' 下一张
            e.SuppressKeyPress = True
        End If
    End Sub
End Class
