package xuvision // 徐某把主窗口放在 xuvision 包的最上层，像暗房的总电闸

import java.awt.BorderLayout // 边界布局
import java.awt.Color // 颜色
import java.awt.Component // 组件基类，用来取左对齐常量
import java.awt.Dimension // 尺寸
import java.awt.Graphics // 画笔
import java.awt.GraphicsEnvironment // 图形环境，全屏要用
import java.awt.GridLayout // 网格布局
import java.awt.Image // 剪贴板图片
import java.awt.Insets // 按钮内边距
import java.awt.Point // 点
import java.awt.Rectangle // 人脸矩形
import java.awt.Toolkit // 工具包，剪贴板与屏幕尺寸
import java.awt.datatransfer.DataFlavor // 剪贴板/拖放格式
import java.awt.event.ActionEvent // 动作事件
import java.awt.event.InputEvent // 修饰键常量
import java.awt.event.KeyEvent // 键码
import java.awt.event.WindowAdapter // 窗口适配器
import java.awt.event.WindowEvent // 窗口事件
import java.awt.image.BufferedImage // 缓冲图
import java.io.File // 文件
import java.util.Locale // 数字格式
import javax.swing.AbstractAction // 动作基类
import javax.swing.BorderFactory // 边框
import javax.swing.Box // 弹性盒
import javax.swing.BoxLayout // 盒布局
import javax.swing.DefaultListModel // 列表模型
import javax.swing.JButton // 按钮
import javax.swing.JCheckBox // 复选框（未直接用到但保持与 Java 版一致）
import javax.swing.JColorChooser // 颜色选择
import javax.swing.JComboBox // 下拉框
import javax.swing.JComponent // 组件基类
import javax.swing.JFileChooser // 文件选择
import javax.swing.JFrame // 窗口
import javax.swing.JLabel // 标签
import javax.swing.JList // 列表
import javax.swing.JMenu // 菜单
import javax.swing.JMenuBar // 菜单栏
import javax.swing.JMenuItem // 菜单项
import javax.swing.JOptionPane // 简单提示
import javax.swing.JPanel // 面板
import javax.swing.JScrollPane // 滚动
import javax.swing.JTabbedPane // 页签
import javax.swing.JTextArea // 多行文本
import javax.swing.JTextField // 单行文本
import javax.swing.JToolBar // 工具栏
import javax.swing.KeyStroke // 键击
import javax.swing.ListSelectionModel // 选择模式
import javax.swing.SwingConstants // 对齐常量
import javax.swing.SwingUtilities // 线程工具
import javax.swing.SwingWorker // 后台任务
import javax.swing.Timer // 防抖计时器
import javax.swing.TransferHandler // 拖放
import javax.swing.event.DocumentEvent // 文档事件
import javax.swing.event.DocumentListener // 文档监听
import javax.swing.filechooser.FileNameExtensionFilter // 扩展名过滤

/**
 * XuMainFrame.kt —— 用 Kotlin 重写的主窗口（作者：徐某）。
 * 布局与 Java 版一一对应：菜单 + 工具栏 + 左侧 10 页签 + 中央查看器/胶片条
 * + 右侧直方图/曲线/信息 + 底部状态栏。所有控件回调只改参数，
 * 再统一走 beforeChange() → 写参数 → scheduleRender()，让撤销和渲染集中在一处。
 */
class XuMainFrame(initialFile: String?) : JFrame() { // 主窗口继承 JFrame

    // ---------------- 数据状态 ----------------
    private val settings: XuSettingsData = XuSettingsData.load() // 设置，构造期间就要用
    private var params = XuParams() // 当前参数
    private var source: XuBitmap? = null // 原始全尺寸图
    private var previewSource: XuBitmap? = null // 预览尺寸源图
    private val files = ArrayList<String>() // 文件路径列表
    private val thumbs = ArrayList<XuBitmap>() // 缩略图
    private var index = -1 // 当前文件索引
    private val undo = ArrayList<XuParams>() // 撤销栈
    private val redo = ArrayList<XuParams>() // 重做栈
    private var lastUndo = 0L // 上次入栈时间
    private var applying = false // 是否正在程序化应用参数
    private var renderGeneration = 0 // 渲染代号，丢弃过期结果
    private var faceRect: Rectangle? = null // 最近一次人脸区域
    private var clipboardParams: XuParams? = null // 内部设置剪贴板
    private var fullscreen = false // 是否全屏

    // ---------------- 控件 ----------------
    private lateinit var viewer: XuWidgets.Viewer // 查看器
    private lateinit var histogram: XuWidgets.HistogramPanel // 直方图
    private lateinit var curveEditor: XuWidgets.CurveEditor // 曲线编辑器
    private lateinit var filmstrip: XuWidgets.Filmstrip // 胶片条
    private lateinit var tabs: JTabbedPane // 页签
    private lateinit var leftPanel: JPanel // 左容器
    private lateinit var rightPanel: JPanel // 右容器
    private lateinit var centerPanel: JPanel // 中容器
    private var infoArea: JTextArea? = null // 右侧信息
    private var messageLabel: JLabel? = null // 状态提示
    private var metricsLabel: JLabel? = null // 状态指标
    private var recentList: JList<String>? = null // 最近文件
    private var presetList: JList<String>? = null // 预设列表
    private var themeCombo: JComboBox<String>? = null // 主题下拉
    private val refresh = ArrayList<() -> Unit>() // 刷新动作集合
    private val renderTimer = Timer(110) { renderNow() } // 渲染防抖计时器

    init { // 构造主体
        XuTheme.index = XuMath.clampInt(settings.theme, 0, 7) // 主题索引
        title = "光影工坊 XuVision Studio · Kotlin 版 · 徐某" // 窗口标题
        defaultCloseOperation = JFrame.EXIT_ON_CLOSE // 关闭即退出
        minimumSize = Dimension(960, 600) // 最小尺寸
        var uiScale = graphicsConfiguration.defaultTransform.scaleX // 系统缩放（125% 等）
        if (uiScale < 0.5 || uiScale > 4.0) uiScale = 1.0 // 防御异常值
        val logicalW = (Toolkit.getDefaultToolkit().screenSize.width / uiScale).toInt() // 逻辑屏宽
        val logicalH = (Toolkit.getDefaultToolkit().screenSize.height / uiScale).toInt() // 逻辑屏高
        val maxW = Math.max(900, logicalW - 20) // 最大宽
        val maxH = Math.max(580, logicalH - 70) // 最大高，给任务栏留位置
        val w = XuMath.clampInt(settings.windowWidth, 960, maxW) // 宽，绝不超出屏幕
        val h = XuMath.clampInt(settings.windowHeight, 600, maxH) // 高，绝不超出屏幕
        size = Dimension(w, h) // 应用尺寸
        setLocationRelativeTo(null) // 居中
        font = XuTheme.font(12, false) // 全局字体
        renderTimer.isRepeats = false // 只触发一次
        buildUi() // 构建界面
        applyTheme() // 应用主题
        bindKeys() // 绑定快捷键
        refreshAll() // 刷新控件
        if (initialFile != null && File(initialFile).isFile) { // 有启动文件
            openPath(initialFile) // 打开
            tabs.selectedIndex = 1 // 直接落到“快速”页
        } // 启动文件分支结束
        addWindowListener(object : WindowAdapter() { // 窗口监听
            override fun windowClosing(e: WindowEvent) { // 关闭时
                settings.windowWidth = width // 记宽
                settings.windowHeight = height // 记高
                settings.save() // 保存
            } // 关闭结束
        }) // 监听结束
    } // 构造结束

    // ---------------------------------------------------------------------
    // 界面构建
    // ---------------------------------------------------------------------

    private fun buildUi() { // 构建全部界面
        jMenuBar = buildMenuBar() // 菜单栏
        val root = JPanel(BorderLayout()) // 根容器
        root.background = XuTheme.back() // 背景
        contentPane = root // 设为内容
        root.add(buildToolbar(), BorderLayout.NORTH) // 工具栏
        leftPanel = JPanel(BorderLayout()) // 左容器
        leftPanel.preferredSize = Dimension(400, 600) // 宽
        leftPanel.border = BorderFactory.createEmptyBorder(4, 4, 4, 4) // 内边距
        tabs = JTabbedPane(JTabbedPane.LEFT, JTabbedPane.WRAP_TAB_LAYOUT) // 页签竖排在左
        tabs.ui = javax.swing.plaf.basic.BasicTabbedPaneUI() // 基础 UI 才吃自定义配色
        tabs.font = XuTheme.font(12, false) // 小字
        tabs.addTab("导入", page(buildImportPage())) // 导入
        tabs.addTab("快速", page(buildQuickPage())) // 快速
        tabs.addTab("胶片", page(buildFilmPage())) // 胶片
        tabs.addTab("明暗", page(buildTonePage())) // 明暗
        tabs.addTab("颜色", page(buildColorPage())) // 颜色
        tabs.addTab("细节", page(buildDetailPage())) // 细节
        tabs.addTab("特效", page(buildEffectsPage())) // 特效
        tabs.addTab("几何", page(buildGeometryPage())) // 几何
        tabs.addTab("视觉", page(buildCvPage())) // 视觉
        tabs.addTab("预设", page(buildPresetPage())) // 预设
        leftPanel.add(tabs, BorderLayout.CENTER) // 加入左侧
        centerPanel = JPanel(BorderLayout()) // 中容器
        centerPanel.putClientProperty("xu.dark", true) // 标记深色
        centerPanel.background = XuTheme.viewerBack() // 深底
        viewer = XuWidgets.Viewer() // 查看器
        viewer.setPickedListener { ux, uy, color -> onPickWhiteBalance(ux, uy, color) } // 吸管
        filmstrip = XuWidgets.Filmstrip() // 胶片条
        filmstrip.setOnSelect { i -> if (i >= 0 && i < files.size) openIndex(i) } // 切换
        centerPanel.add(viewer, BorderLayout.CENTER) // 查看器
        centerPanel.add(filmstrip, BorderLayout.SOUTH) // 胶片条
        rightPanel = JPanel(BorderLayout()) // 右容器
        rightPanel.preferredSize = Dimension(310, 600) // 宽
        rightPanel.border = BorderFactory.createEmptyBorder(6, 6, 6, 6) // 内边距
        histogram = XuWidgets.HistogramPanel() // 直方图
        histogram.putClientProperty("xu.dark", true) // 深色自绘
        histogram.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        histogram.maximumSize = Dimension(308, 130) // 最大尺寸
        val channelBar = JPanel(GridLayout(1, 4, 4, 0)) // 通道按钮行
        channelBar.isOpaque = false // 透明
        channelBar.maximumSize = Dimension(308, 30) // 高度
        val channels = arrayOf("RGB", "R", "G", "B") // 四个通道
        for (i in 0..3) { // 逐个
            val ch = i // 捕获索引
            val b = JButton(channels[i]) // 通道按钮
            b.ui = javax.swing.plaf.basic.BasicButtonUI() // 基础 UI
            b.background = Color(48, 62, 82) // 蓝灰
            b.foreground = Color.WHITE // 白字
            b.font = XuTheme.font(11, false) // 小字
            b.isFocusPainted = false // 去焦点
            b.addActionListener { curveEditor.channel = ch } // 切换通道
            channelBar.add(b) // 加入
        } // 通道按钮结束
        curveEditor = XuWidgets.CurveEditor() // 曲线
        curveEditor.putClientProperty("xu.dark", true) // 深色自绘
        curveEditor.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        curveEditor.maximumSize = Dimension(308, 220) // 最大尺寸
        curveEditor.setChanged { beforeChange(); scheduleRender() } // 曲线变化
        val graphs = object : JPanel(null) { // 图表容器，手排三块，宽度始终拉满
            override fun doLayout() { // 每次布局都重排
                val w = width // 当前宽
                histogram.setBounds(0, 0, w, 130) // 直方图占满宽度
                channelBar.setBounds(0, 134, w, 30) // 通道按钮行
                curveEditor.setBounds(0, 168, w, Math.max(1, height - 168)) // 曲线占剩余高度
            } // 重排结束
        } // 图表容器结束
        graphs.preferredSize = Dimension(298, 388) // 手排布局必须显式给首选高度，BorderLayout 才留位置
        graphs.add(histogram) // 加直方图
        graphs.add(channelBar) // 加通道按钮
        graphs.add(curveEditor) // 加曲线
        val info = JTextArea("未打开图片") // 信息
        info.isEditable = false // 只读
        info.isOpaque = false // 透明
        info.lineWrap = true // 换行
        info.wrapStyleWord = true // 按词
        info.font = XuTheme.font(12, false) // 字体
        info.foreground = XuTheme.text() // 文字色
        info.border = BorderFactory.createEmptyBorder(8, 4, 4, 4) // 内边距
        infoArea = info // 记录引用
        rightPanel.add(graphs, BorderLayout.NORTH) // 图表在上
        rightPanel.add(info, BorderLayout.CENTER) // 信息占中
        val status = JPanel(BorderLayout()) // 状态栏
        status.background = Color(20, 24, 32) // 深底
        val message = JLabel("就绪") // 提示
        message.foreground = Color(200, 210, 225) // 浅字
        message.border = BorderFactory.createEmptyBorder(2, 8, 2, 8) // 内边距
        messageLabel = message // 记录引用
        val metrics = JLabel("", SwingConstants.RIGHT) // 指标
        metrics.foreground = Color(160, 180, 205) // 浅蓝
        metrics.border = BorderFactory.createEmptyBorder(2, 8, 2, 8) // 内边距
        metricsLabel = metrics // 记录引用
        status.add(message, BorderLayout.WEST) // 左
        status.add(metrics, BorderLayout.EAST) // 右
        val columns = object : JPanel(null) { // 三栏用绝对布局，宽度最稳
            override fun doLayout() { // 每次布局都重排三栏，避免只在尺寸事件里更新
                val cw = width // 总宽
                val chh = height // 总高
                val lw = 400 // 左宽
                val rw = 310 // 右宽
                leftPanel.setBounds(0, 0, lw, chh) // 左栏
                rightPanel.setBounds(Math.max(lw, cw - rw), 0, rw, chh) // 右栏
                centerPanel.setBounds(lw, 0, Math.max(1, cw - lw - rw), chh) // 中栏
            } // 重排结束
        } // 三栏容器结束
        columns.isOpaque = true // 有底
        columns.background = XuTheme.back() // 背景
        leftPanel.minimumSize = Dimension(400, 600) // 左栏最小宽
        leftPanel.maximumSize = Dimension(400, Int.MAX_VALUE) // 左栏最大宽
        rightPanel.minimumSize = Dimension(310, 600) // 右栏最小宽
        rightPanel.maximumSize = Dimension(310, Int.MAX_VALUE) // 右栏最大宽
        columns.add(leftPanel) // 左栏
        columns.add(centerPanel) // 中栏
        columns.add(rightPanel) // 右栏
        root.add(columns, BorderLayout.CENTER) // 三栏占中央
        root.add(status, BorderLayout.SOUTH) // 状态栏
        enableDragDrop(root) // 根容器拖放
        enableDragDrop(leftPanel) // 左栏拖放
        enableDragDrop(rightPanel) // 右栏拖放
        enableDragDrop(centerPanel) // 中栏拖放
        enableDragDrop(tabs) // 页签拖放
        enableDragDrop(viewer) // 查看器拖放
        enableDragDrop(filmstrip) // 胶片条拖放
        enableDragDrop(histogram) // 直方图拖放
        enableDragDrop(curveEditor) // 曲线拖放
        refresh.add { curveEditor.setCurves(params.curve, curveEditor.channel) } // 曲线刷新
    } // buildUi 结束

    private fun buildMenuBar(): JMenuBar { // 菜单栏
        val bar = object : JMenuBar() { // 匿名子类只为自绘深底
            override fun paintComponent(g: Graphics) { // 自绘
                g.color = Color(26, 32, 42) // 深色
                g.fillRect(0, 0, width, height) // 填满
            } // 绘制结束
        } // 匿名菜单栏结束
        bar.ui = javax.swing.plaf.basic.BasicMenuBarUI() // 基础 UI 才吃自定义配色
        bar.isOpaque = true // 不透明
        bar.background = Color(26, 32, 42) // 深底
        bar.border = BorderFactory.createEmptyBorder() // 去边
        val file = menu(bar, "文件") // 文件
        menuItem(file, "打开图片…(Ctrl+O)") { openFileDialog() } // 打开
        menuItem(file, "打开文件夹…") { openFolderDialog() } // 文件夹
        menuItem(file, "从剪贴板粘贴") { pasteClipboard() } // 粘贴
        file.addSeparator() // 分隔
        menuItem(file, "保存(Ctrl+S)") { saveImage(false) } // 保存
        menuItem(file, "另存为…") { saveImage(true) } // 另存
        menuItem(file, "导出…(Ctrl+E)") { quickExport() } // 导出
        menuItem(file, "批处理…(Ctrl+B)") { showBatch() } // 批量
        file.addSeparator() // 分隔
        menuItem(file, "退出") { dispose() } // 退出
        val edit = menu(bar, "编辑") // 编辑
        menuItem(edit, "撤销(Ctrl+Z)") { undo() } // 撤销
        menuItem(edit, "重做(Ctrl+Y)") { redo() } // 重做
        menuItem(edit, "复制设置(Ctrl+Alt+C)") { copySettings() } // 复制
        menuItem(edit, "粘贴设置(Ctrl+Alt+V)") { pasteSettings() } // 粘贴
        menuItem(edit, "重置全部") { resetAll() } // 重置
        val view = menu(bar, "视图") // 视图
        menuItem(view, "适应窗口(Ctrl+0)") { viewer.fit() } // 适应
        menuItem(view, "100%(Ctrl+1)") { viewer.actualSize() } // 100%
        menuItem(view, "前后对比(\\)") { toggleCompare() } // 对比
        menuItem(view, "全屏(F11)") { toggleFullscreen() } // 全屏
        val tools = menu(bar, "工具") // 工具
        menuItem(tools, "自动白平衡") { autoWhiteBalance() } // 自动 WB
        menuItem(tools, "自动曝光") { autoExposure() } // 自动曝光
        menuItem(tools, "人脸定位(F)") { detectFace() } // 人脸
        menuItem(tools, "首选项…(Ctrl+,)") { showSettings() } // 设置
        val help = menu(bar, "帮助") // 帮助
        menuItem(help, "快捷键") { showShortcuts() } // 快捷键
        menuItem(help, "关于") { XuDialogs.showAbout(this) } // 关于
        return bar // 返回
    } // 菜单栏结束

    private fun menu(bar: JMenuBar, text: String): JMenu { // 建菜单
        val m = JMenu(text) // 新菜单
        m.ui = javax.swing.plaf.basic.BasicMenuUI() // 基础 UI
        m.background = Color(28, 34, 46) // 深底
        m.foreground = Color(220, 228, 240) // 浅字
        bar.add(m) // 加入
        return m // 返回
    } // 建菜单结束

    private fun menuItem(menu: JMenu, text: String, action: () -> Unit) { // 建菜单项
        val item = JMenuItem(text) // 新项
        item.ui = javax.swing.plaf.basic.BasicMenuItemUI() // 基础 UI
        item.background = Color(28, 34, 46) // 深底
        item.foreground = Color(220, 228, 240) // 浅字
        item.addActionListener { action() } // 绑定
        menu.add(item) // 加入
    } // 菜单项结束

    private fun buildToolbar(): JToolBar { // 顶部工具栏
        val bar = JToolBar() // 工具栏
        bar.isFloatable = false // 不浮动
        bar.background = Color(30, 36, 46) // 深底
        bar.border = BorderFactory.createEmptyBorder(3, 4, 3, 4) // 内边距
        bar.add(toolButton("打开") { openFileDialog() }) // 打开
        bar.add(toolButton("保存") { saveImage(false) }) // 保存
        bar.add(toolButton("导出") { quickExport() }) // 导出
        bar.add(toolButton("批处理") { showBatch() }) // 批处理
        bar.addSeparator() // 分隔
        bar.add(toolButton("撤销") { undo() }) // 撤销
        bar.add(toolButton("重做") { redo() }) // 重做
        bar.addSeparator() // 分隔
        bar.add(toolButton("对比") { toggleCompare() }) // 对比
        bar.add(toolButton("适应") { viewer.fit() }) // 适应
        bar.add(toolButton("100%") { viewer.actualSize() }) // 100%
        bar.add(toolButton("吸管") { togglePick() }) // 吸管
        bar.add(toolButton("人脸") { detectFace() }) // 人脸
        bar.addSeparator() // 分隔
        val themeLabel = JLabel("主题 ") // 主题标签
        themeLabel.foreground = Color(220, 228, 240) // 浅字
        bar.add(themeLabel) // 加入
        val combo = JComboBox<String>(XuTheme.NAMES) // 主题下拉
        combo.selectedIndex = XuMath.clampInt(settings.theme, 0, 7) // 初值
        combo.maximumSize = Dimension(150, 28) // 宽度
        combo.addActionListener { // 切换
            settings.theme = combo.selectedIndex // 记设置
            XuTheme.index = settings.theme // 更新主题
            settings.save() // 保存
            applyTheme() // 应用
        } // 切换结束
        themeCombo = combo // 记录引用
        bar.add(combo) // 加入
        bar.add(Box.createHorizontalGlue()) // 弹性
        bar.add(toolButton("关于") { XuDialogs.showAbout(this) }) // 关于
        return bar // 返回
    } // 工具栏结束

    private fun toolButton(text: String, action: () -> Unit): JButton { // 工具栏按钮
        val b = JButton(text) // 新按钮
        b.ui = javax.swing.plaf.basic.BasicButtonUI() // 基础 UI
        b.isFocusPainted = false // 去焦点
        b.isOpaque = true // 不透明
        b.isContentAreaFilled = true // 填充背景
        b.background = Color(48, 62, 82) // 蓝灰
        b.foreground = Color.WHITE // 白字
        b.font = XuTheme.font(12, false) // 字体
        b.margin = Insets(2, 8, 2, 8) // 内边距
        b.addActionListener { action() } // 绑定
        return b // 返回
    } // 工具按钮结束

    private fun page(content: JPanel): JScrollPane { // 把参数页包进滚动面板
        val scroll = JScrollPane(content) // 滚动
        scroll.border = BorderFactory.createEmptyBorder() // 无边框
        scroll.verticalScrollBar.unitIncrement = 18 // 滚动步长
        scroll.viewport.background = XuTheme.panel() // 视口底色
        return scroll // 返回
    } // 包页结束

    private fun host(): JPanel { // 新建纵向参数页
        val p = JPanel() // 容器
        p.layout = BoxLayout(p, BoxLayout.Y_AXIS) // 纵向
        p.isOpaque = true // 有底
        p.background = XuTheme.panel() // 面板色
        p.border = BorderFactory.createEmptyBorder(2, 2, 12, 2) // 内边距
        enableDragDrop(p) // 页内也能接收拖放
        return p // 返回
    } // host 结束

    private fun header(host: JPanel, text: String) { // 加分组标题
        val l = JLabel(text) // 标签
        l.font = XuTheme.font(13, true) // 粗体
        l.foreground = XuTheme.accent() // 强调色
        l.putClientProperty("xu.accent", true) // 标记强调
        l.maximumSize = Dimension(310, 30) // 尺寸
        l.preferredSize = Dimension(310, 30) // 尺寸
        l.border = BorderFactory.createEmptyBorder(8, 2, 2, 2) // 内边距
        l.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(l) // 加入
    } // 标题结束

    private fun slider(host: JPanel, title: String, min: Double, max: Double, step: Double, decimals: Int, get: () -> Double, set: (Double) -> Unit) { // 加滑块并登记刷新
        val row = XuWidgets.SliderRow(title, min, max, step, get(), decimals) { v -> // 生成
            beforeChange() // 记撤销
            set(v) // 写参数
            scheduleRender() // 安排渲染
        } // 滑块行结束
        row.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(row) // 加入
        refresh.add { row.setValue(get()) } // 登记刷新
    } // 滑块结束

    private fun check(host: JPanel, title: String, get: () -> Boolean, set: (Boolean) -> Unit) { // 加开关并登记刷新
        val row = XuWidgets.CheckRow(title, get()) { v -> // 生成
            beforeChange() // 记撤销
            set(v) // 写参数
            scheduleRender() // 渲染
        } // 开关行结束
        row.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(row) // 加入
        refresh.add { row.setValue(get()) } // 登记刷新
    } // 开关结束

    private fun combo(host: JPanel, title: String, items: Array<String>, get: () -> Int, set: (Int) -> Unit) { // 加下拉并登记刷新
        val row = XuWidgets.ComboRow(title, items, get()) { v -> // 生成
            beforeChange() // 记撤销
            set(v) // 写参数
            scheduleRender() // 渲染
        } // 下拉行结束
        row.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(row) // 加入
        refresh.add { row.setIndex(get()) } // 登记刷新
    } // 下拉结束

    private fun actionButton(host: JPanel, text: String, action: () -> Unit) { // 加普通按钮
        val b = JButton(text) // 新按钮
        b.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        b.ui = javax.swing.plaf.basic.BasicButtonUI() // 基础 UI
        b.maximumSize = Dimension(310, 32) // 最大尺寸
        b.preferredSize = Dimension(310, 32) // 首选尺寸
        b.isOpaque = true // 不透明
        b.isContentAreaFilled = true // 填充背景
        b.background = Color(48, 62, 82) // 蓝灰
        b.foreground = Color.WHITE // 白字
        b.isFocusPainted = false // 去焦点
        b.font = XuTheme.font(12, false) // 字体
        b.addActionListener { action() } // 绑定
        host.add(b) // 加入
        host.add(Box.createVerticalStrut(2)) // 间隔
    } // 按钮结束

    private fun hint(host: JPanel, text: String, height: Int) { // 加提示标签
        val l = JLabel("<html>" + text + "</html>") // 支持换行
        l.foreground = Color(150, 170, 190) // 灰蓝
        l.font = XuTheme.font(11, false) // 小字
        l.maximumSize = Dimension(308, height) // 尺寸
        l.preferredSize = Dimension(308, height) // 尺寸
        l.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(l) // 加入
    } // 提示结束

    private fun buildImportPage(): JPanel { // 导入页
        val host = host() // 页
        header(host, "文件与导入") // 标题
        actionButton(host, "打开图片…") { openFileDialog() } // 打开
        actionButton(host, "打开文件夹…") { openFolderDialog() } // 文件夹
        actionButton(host, "从剪贴板粘贴") { pasteClipboard() } // 剪贴板
        header(host, "最近文件") // 标题
        val list = JList<String>(DefaultListModel<String>()) // 最近列表
        list.selectionMode = ListSelectionModel.SINGLE_SELECTION // 单选
        list.addMouseListener(object : java.awt.event.MouseAdapter() { // 双击
            override fun mouseClicked(e: java.awt.event.MouseEvent) { // 点击
                if (e.clickCount == 2 && list.selectedValue != null) openPath(list.selectedValue) // 双击打开
            } // 点击结束
        }) // 监听结束
        recentList = list // 记录引用
        val recentScroll = JScrollPane(list) // 滚动
        recentScroll.maximumSize = Dimension(310, 190) // 尺寸
        recentScroll.preferredSize = Dimension(310, 190) // 尺寸
        recentScroll.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(recentScroll) // 加入
        for (r in settings.recent) (list.model as DefaultListModel<String>).addElement(r) // 填最近
        header(host, "当前图片信息") // 标题
        val info = JTextArea("尚未打开图片") // 信息
        info.isEditable = false // 只读
        info.isOpaque = false // 透明
        info.foreground = XuTheme.text() // 文字
        info.maximumSize = Dimension(310, 120) // 尺寸
        info.preferredSize = Dimension(310, 120) // 尺寸
        info.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(info) // 加入
        refresh.add { // 刷新
            val src = source // 取原图
            if (src == null) { // 无图
                info.text = "尚未打开图片" // 提示
            } else { // 有图
                val name = if (files.isEmpty()) "" else File(files[Math.max(0, index)]).name // 文件名
                info.text = "文件：" + name + "\n尺寸：" + src.width + " × " + src.height + "\n格式：ARGB32\n索引：" + (index + 1) + " / " + files.size // 信息
            } // 分支结束
        } // 刷新结束
        return host // 返回
    } // 导入页结束

    private fun buildQuickPage(): JPanel { // 快速页
        val host = host() // 页
        header(host, "一键工具") // 标题
        actionButton(host, "自动白平衡（灰世界）") { autoWhiteBalance() } // 自动 WB
        actionButton(host, "自动曝光（中位亮度）") { autoExposure() } // 自动曝光
        actionButton(host, "重置全部参数") { resetAll() } // 重置
        header(host, "基础影调") // 标题
        slider(host, "曝光 EV", -5.0, 5.0, 0.01, 2, { params.exposure }, { v -> params.exposure = v }) // 曝光
        slider(host, "对比度", -100.0, 100.0, 1.0, 0, { params.contrast }, { v -> params.contrast = v }) // 对比
        slider(host, "高光", -100.0, 100.0, 1.0, 0, { params.highlights }, { v -> params.highlights = v }) // 高光
        slider(host, "阴影", -100.0, 100.0, 1.0, 0, { params.shadows }, { v -> params.shadows = v }) // 阴影
        slider(host, "白色色阶", -100.0, 100.0, 1.0, 0, { params.whites }, { v -> params.whites = v }) // 白阶
        slider(host, "黑色色阶", -100.0, 100.0, 1.0, 0, { params.blacks }, { v -> params.blacks = v }) // 黑阶
        slider(host, "亮度", -100.0, 100.0, 1.0, 0, { params.brightness }, { v -> params.brightness = v }) // 亮度
        slider(host, "伽马", 0.1, 3.0, 0.01, 2, { params.gamma }, { v -> params.gamma = v }) // 伽马
        header(host, "颜色与细节") // 标题
        slider(host, "饱和度", -100.0, 100.0, 1.0, 0, { params.saturation }, { v -> params.saturation = v }) // 饱和
        slider(host, "自然饱和度", -100.0, 100.0, 1.0, 0, { params.vibrance }, { v -> params.vibrance = v }) // 自然饱和
        slider(host, "清晰度", -100.0, 100.0, 1.0, 0, { params.clarity }, { v -> params.clarity = v }) // 清晰度
        slider(host, "锐化", 0.0, 200.0, 1.0, 0, { params.sharpenAmount }, { v -> params.sharpenAmount = v }) // 锐化
        slider(host, "亮度降噪", 0.0, 100.0, 1.0, 0, { params.denoiseLuma }, { v -> params.denoiseLuma = v }) // 降噪
        check(host, "启用暗角", { params.vignetteEnabled }, { v -> params.vignetteEnabled = v }) // 暗角开关
        slider(host, "暗角强度", -100.0, 100.0, 1.0, 0, { params.vignetteAmount }, { v -> params.vignetteAmount = v }) // 强度
        return host // 返回
    } // 快速页结束

    private fun buildFilmPage(): JPanel { // 胶片页
        val host = host() // 页
        header(host, "胶片与相纸") // 标题
        val films = XuFilm.films() // 胶片表
        val filmNames = Array(films.size) { films[it].nameZh } // 中文名数组
        combo(host, "胶片", filmNames, { // 胶片下拉
            var found = 0 // 默认第一个
            for (i in films.indices) { // 找当前
                if (films[i].id == params.filmStock) {
                    found = i; break
                } // 命中
            } // 找完
            found // 返回索引
        }, { i -> if (i >= 0) params.filmStock = films[i].id }) // 写入
        val prints = XuFilm.prints() // 相纸表
        val printNames = Array(prints.size) { prints[it].nameZh } // 中文名数组
        combo(host, "相纸", printNames, { // 相纸下拉
            var found = 0 // 默认第一个
            for (i in prints.indices) { // 找当前
                if (prints[i].id == params.printStock) {
                    found = i; break
                } // 命中
            } // 找完
            found // 返回索引
        }, { i -> if (i >= 0) params.printStock = prints[i].id }) // 写入
        slider(host, "胶片强度", 0.0, 1.0, 0.01, 2, { params.filmStrength }, { v -> params.filmStrength = v }) // 强度
        slider(host, "胶片曝光", -3.0, 3.0, 0.01, 2, { params.filmExposure }, { v -> params.filmExposure = v }) // 胶片曝光
        slider(host, "放大曝光", -3.0, 3.0, 0.01, 2, { params.printExposure }, { v -> params.printExposure = v }) // 放大曝光
        slider(host, "黄滤镜", -100.0, 100.0, 1.0, 0, { params.printY }, { v -> params.printY = v }) // 黄
        slider(host, "洋红滤镜", -100.0, 100.0, 1.0, 0, { params.printM }, { v -> params.printM = v }) // 洋红
        slider(host, "预闪", 0.0, 100.0, 1.0, 0, { params.preflash }, { v -> params.preflash = v }) // 预闪
        check(host, "自动测光", { params.autoExposure }, { v -> params.autoExposure = v }) // 自动测光
        check(host, "扩展动态范围 EDR", { params.edrEnabled }, { v -> params.edrEnabled = v }) // EDR
        header(host, "颗粒") // 标题
        check(host, "启用颗粒", { params.grainEnabled }, { v -> params.grainEnabled = v }) // 颗粒开关
        slider(host, "颗粒强度", 0.0, 100.0, 1.0, 0, { params.grainAmount }, { v -> params.grainAmount = v }) // 强度
        slider(host, "颗粒大小", 0.5, 4.0, 0.1, 1, { params.grainSize }, { v -> params.grainSize = v }) // 大小
        slider(host, "颗粒粗糙度", 0.0, 100.0, 1.0, 0, { params.grainRoughness }, { v -> params.grainRoughness = v }) // 粗糙
        slider(host, "彩色颗粒", 0.0, 100.0, 1.0, 0, { params.grainColor }, { v -> params.grainColor = v }) // 彩色
        header(host, "空间效果") // 标题
        check(host, "光晕 Halation", { params.halationEnabled }, { v -> params.halationEnabled = v }) // 光晕开关
        slider(host, "光晕强度", 0.0, 100.0, 1.0, 0, { params.halationAmount }, { v -> params.halationAmount = v }) // 强度
        slider(host, "光晕范围", 0.2, 3.0, 0.05, 2, { params.halationScale }, { v -> params.halationScale = v }) // 范围
        slider(host, "高光保护", 0.0, 10.0, 0.1, 1, { params.halationProtect }, { v -> params.halationProtect = v }) // 保护
        check(host, "眩光 Glare", { params.glareEnabled }, { v -> params.glareEnabled = v }) // 眩光开关
        slider(host, "眩光强度", 0.0, 100.0, 1.0, 0, { params.glareAmount }, { v -> params.glareAmount = v }) // 强度
        slider(host, "眩光阈值", 0.0, 100.0, 1.0, 0, { params.glareThreshold }, { v -> params.glareThreshold = v }) // 阈值
        check(host, "柔光镜 Diffusion", { params.diffusionEnabled }, { v -> params.diffusionEnabled = v }) // 柔光镜
        combo(host, "柔光类型", arrayOf("黑柔", "白柔", "珠光"), { params.diffusionType }, { v -> params.diffusionType = v }) // 类型
        slider(host, "柔光强度", 0.0, 100.0, 1.0, 0, { params.diffusionStrength }, { v -> params.diffusionStrength = v }) // 强度
        check(host, "对比遮罩", { params.contrastMaskEnabled }, { v -> params.contrastMaskEnabled = v }) // 遮罩
        slider(host, "高光扩展", -100.0, 100.0, 1.0, 0, { params.contrastMaskHighlights }, { v -> params.contrastMaskHighlights = v }) // 高光
        slider(host, "阴影压缩", -100.0, 100.0, 1.0, 0, { params.contrastMaskShadows }, { v -> params.contrastMaskShadows = v }) // 阴影
        check(host, "场景宽容度", { params.sceneLatitudeEnabled }, { v -> params.sceneLatitudeEnabled = v }) // 宽容度
        slider(host, "高光容纳", 0.0, 4.0, 0.1, 1, { params.sceneHighRoom }, { v -> params.sceneHighRoom = v }) // 高光
        slider(host, "阴影容纳", 0.0, 4.0, 0.1, 1, { params.sceneShadowRoom }, { v -> params.sceneShadowRoom = v }) // 阴影
        slider(host, "过渡柔和", 1.0, 6.0, 0.1, 1, { params.sceneRolloff }, { v -> params.sceneRolloff = v }) // 过渡
        slider(host, "镜头柔化", 0.0, 100.0, 1.0, 0, { params.lensBlur }, { v -> params.lensBlur = v }) // 镜头
        return host // 返回
    } // 胶片页结束

    private fun buildTonePage(): JPanel { // 明暗页
        val host = host() // 页
        header(host, "曲线") // 标题
        check(host, "启用曲线", { params.curve.enabled }, { v -> params.curve.enabled = v }) // 开关
        actionButton(host, "曲线复位为线性") { beforeChange(); params.curve.reset(); refreshAll(); scheduleRender() } // 复位
        hint(host, "在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。", 52) // 提示
        header(host, "黑白场与伽马") // 标题
        slider(host, "输入黑场", 0.0, 0.5, 0.001, 3, { params.blackPoint }, { v -> params.blackPoint = v }) // 黑场
        slider(host, "输入白场", 0.5, 1.0, 0.001, 3, { params.whitePoint }, { v -> params.whitePoint = v }) // 白场
        slider(host, "伽马", 0.1, 3.0, 0.01, 2, { params.gamma }, { v -> params.gamma = v }) // 伽马
        slider(host, "白色色阶", -100.0, 100.0, 1.0, 0, { params.whites }, { v -> params.whites = v }) // 白阶
        slider(host, "黑色色阶", -100.0, 100.0, 1.0, 0, { params.blacks }, { v -> params.blacks = v }) // 黑阶
        return host // 返回
    } // 明暗页结束

    private fun buildColorPage(): JPanel { // 颜色页
        val host = host() // 页
        header(host, "白平衡") // 标题
        check(host, "启用白平衡", { params.wbEnabled }, { v -> params.wbEnabled = v }) // 开关
        slider(host, "色温 K", 2000.0, 12000.0, 10.0, 0, { params.temperature }, { v -> params.temperature = v }) // 色温
        slider(host, "色调", -100.0, 100.0, 1.0, 0, { params.tint }, { v -> params.tint = v }) // 色调
        slider(host, "红微调", -100.0, 100.0, 1.0, 0, { params.wbShiftR }, { v -> params.wbShiftR = v }) // 红
        slider(host, "绿微调", -100.0, 100.0, 1.0, 0, { params.wbShiftG }, { v -> params.wbShiftG = v }) // 绿
        slider(host, "蓝微调", -100.0, 100.0, 1.0, 0, { params.wbShiftB }, { v -> params.wbShiftB = v }) // 蓝
        actionButton(host, "灰世界自动白平衡") { autoWhiteBalance() } // 自动
        header(host, "全局颜色") // 标题
        slider(host, "饱和度", -100.0, 100.0, 1.0, 0, { params.saturation }, { v -> params.saturation = v }) // 饱和
        slider(host, "自然饱和度", -100.0, 100.0, 1.0, 0, { params.vibrance }, { v -> params.vibrance = v }) // 自然饱和
        slider(host, "色相偏移", -180.0, 180.0, 1.0, 0, { params.hueShift }, { v -> params.hueShift = v }) // 色相
        header(host, "HSL 八色区") // 标题
        val bandNames = arrayOf("红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红") // 色区名
        for (i in 0 until 8) { // 八区
            header(host, bandNames[i] + "色区") // 小区标题
            slider(host, "  色相", -100.0, 100.0, 1.0, 0, { params.hsl[i].hue }, { v -> params.hsl[i].hue = v }) // 色相
            slider(host, "  饱和", -100.0, 100.0, 1.0, 0, { params.hsl[i].saturation }, { v -> params.hsl[i].saturation = v }) // 饱和
            slider(host, "  明度", -100.0, 100.0, 1.0, 0, { params.hsl[i].luminance }, { v -> params.hsl[i].luminance = v }) // 明度
        } // 八区结束
        header(host, "三色调平衡") // 标题
        val rgb = arrayOf("红", "绿", "蓝") // 三通道
        for (i in 0..2) { // 三通道
            slider(host, "阴影 " + rgb[i], -100.0, 100.0, 1.0, 0, { params.colorBalanceShadow[i] }, { v -> params.colorBalanceShadow[i] = v }) // 阴影
            slider(host, "中间调 " + rgb[i], -100.0, 100.0, 1.0, 0, { params.colorBalanceMid[i] }, { v -> params.colorBalanceMid[i] = v }) // 中间调
            slider(host, "高光 " + rgb[i], -100.0, 100.0, 1.0, 0, { params.colorBalanceHigh[i] }, { v -> params.colorBalanceHigh[i] = v }) // 高光
        } // 三通道结束
        header(host, "分离色调") // 标题
        check(host, "启用分离色调", { params.splitToneEnabled }, { v -> params.splitToneEnabled = v }) // 开关
        slider(host, "阴影色相", 0.0, 360.0, 1.0, 0, { params.splitShadowHue }, { v -> params.splitShadowHue = v }) // 色相
        slider(host, "阴影饱和", 0.0, 100.0, 1.0, 0, { params.splitShadowSat }, { v -> params.splitShadowSat = v }) // 饱和
        slider(host, "高光色相", 0.0, 360.0, 1.0, 0, { params.splitHighlightHue }, { v -> params.splitHighlightHue = v }) // 色相
        slider(host, "高光饱和", 0.0, 100.0, 1.0, 0, { params.splitHighlightSat }, { v -> params.splitHighlightSat = v }) // 饱和
        slider(host, "平衡", -100.0, 100.0, 1.0, 0, { params.splitBalance }, { v -> params.splitBalance = v }) // 平衡
        return host // 返回
    } // 颜色页结束

    private fun buildDetailPage(): JPanel { // 细节页
        val host = host() // 页
        header(host, "局部对比与锐化") // 标题
        slider(host, "清晰度", -100.0, 100.0, 1.0, 0, { params.clarity }, { v -> params.clarity = v }) // 清晰度
        slider(host, "纹理", -100.0, 100.0, 1.0, 0, { params.texture }, { v -> params.texture = v }) // 纹理
        slider(host, "去雾", -100.0, 100.0, 1.0, 0, { params.dehaze }, { v -> params.dehaze = v }) // 去雾
        slider(host, "锐化强度", 0.0, 200.0, 1.0, 0, { params.sharpenAmount }, { v -> params.sharpenAmount = v }) // 强度
        slider(host, "锐化半径", 0.3, 10.0, 0.1, 1, { params.sharpenRadius }, { v -> params.sharpenRadius = v }) // 半径
        slider(host, "锐化阈值", 0.0, 100.0, 1.0, 0, { params.sharpenThreshold }, { v -> params.sharpenThreshold = v }) // 阈值
        header(host, "降噪") // 标题
        slider(host, "亮度降噪", 0.0, 100.0, 1.0, 0, { params.denoiseLuma }, { v -> params.denoiseLuma = v }) // 亮度
        slider(host, "色彩降噪", 0.0, 100.0, 1.0, 0, { params.denoiseChroma }, { v -> params.denoiseChroma = v }) // 色彩
        return host // 返回
    } // 细节页结束

    private fun buildEffectsPage(): JPanel { // 特效页 + 水印
        val host = host() // 页
        header(host, "内置特效") // 标题
        combo(host, "特效", arrayOf("无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"), // 13 种特效与“无”
                { params.effectType }, { v -> params.effectType = v }) // 特效类型
        slider(host, "强度", 0.0, 100.0, 1.0, 0, { params.effectAmount }, { v -> params.effectAmount = v }) // 强度
        slider(host, "半径/长度", 0.0, 64.0, 0.1, 1, { params.effectRadius }, { v -> params.effectRadius = v }) // 半径
        slider(host, "角度", -180.0, 180.0, 1.0, 0, { params.effectAngle }, { v -> params.effectAngle = v }) // 角度
        slider(host, "色调分离级数", 2.0, 32.0, 1.0, 0, { params.posterizeLevels.toDouble() }, { v -> params.posterizeLevels = v.toInt() }) // 级数
        slider(host, "二值化阈值", 0.0, 255.0, 1.0, 0, { params.thresholdValue.toDouble() }, { v -> params.thresholdValue = v.toInt() }) // 阈值
        check(host, "自适应阈值", { params.thresholdAdaptive }, { v -> params.thresholdAdaptive = v }) // 自适应
        check(host, "Sobel 叠加到彩图", { params.sobelOverlay }, { v -> params.sobelOverlay = v }) // 叠加
        slider(host, "像素块大小", 2.0, 128.0, 1.0, 0, { params.pixelSize }, { v -> params.pixelSize = v }) // 像素块
        slider(host, "柔光阈值", 0.0, 100.0, 1.0, 0, { params.softGlowThreshold }, { v -> params.softGlowThreshold = v }) // 柔光阈值
        actionButton(host, "选择双色调暗部颜色") { pickColor(true) } // 暗部色
        actionButton(host, "选择双色调亮部颜色") { pickColor(false) } // 亮部色
        header(host, "水印") // 标题
        check(host, "启用水印", { params.wmEnabled }, { v -> params.wmEnabled = v }) // 开关
        val textLabel = JLabel("水印文字") // 标签
        textLabel.foreground = XuTheme.text() // 文字
        textLabel.maximumSize = Dimension(310, 20) // 尺寸
        textLabel.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(textLabel) // 加入
        val wmText = JTextField(params.wmText) // 文字框
        wmText.maximumSize = Dimension(310, 28) // 尺寸
        wmText.preferredSize = Dimension(310, 28) // 尺寸
        wmText.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        wmText.document.addDocumentListener(object : DocumentListener { // 实时同步
            private fun changed() { // 变化
                if (applying) return // 程序设值时忽略
                beforeChange() // 记撤销
                params.wmText = wmText.text // 写参数
                scheduleRender() // 渲染
            } // 变化结束

            override fun insertUpdate(e: DocumentEvent) {
                changed()
            } // 插入

            override fun removeUpdate(e: DocumentEvent) {
                changed()
            } // 删除

            override fun changedUpdate(e: DocumentEvent) {
                changed()
            } // 属性
        }) // 监听结束
        host.add(wmText) // 加入
        refresh.add { if (wmText.text != params.wmText) wmText.text = params.wmText } // 刷新
        combo(host, "位置", arrayOf("左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下"), { params.wmPosition }, { v -> params.wmPosition = v }) // 位置
        slider(host, "字号%短边", 1.0, 20.0, 0.1, 1, { params.wmSize }, { v -> params.wmSize = v }) // 字号
        slider(host, "不透明度", 0.0, 100.0, 1.0, 0, { params.wmOpacity }, { v -> params.wmOpacity = v }) // 透明度
        slider(host, "旋转角度", -90.0, 90.0, 1.0, 0, { params.wmRotation }, { v -> params.wmRotation = v }) // 旋转
        slider(host, "边距%", 0.0, 20.0, 0.1, 1, { params.wmMargin }, { v -> params.wmMargin = v }) // 边距
        check(host, "平铺", { params.wmTile }, { v -> params.wmTile = v }) // 平铺
        slider(host, "图片水印宽度%", 1.0, 100.0, 1.0, 0, { params.wmImageScale }, { v -> params.wmImageScale = v }) // 图片宽度
        actionButton(host, "选择图片水印…") { chooseWatermarkImage() } // 图片
        actionButton(host, "选择水印颜色") { chooseWatermarkColor() } // 颜色
        return host // 返回
    } // 特效页结束

    private fun buildGeometryPage(): JPanel { // 几何页
        val host = host() // 页
        header(host, "旋转与翻转") // 标题
        actionButton(host, "向左旋转 90°") { beforeChange(); params.quarterTurns = (params.quarterTurns + 3) % 4; refreshAll(); scheduleRender() } // 左转
        actionButton(host, "向右旋转 90°") { beforeChange(); params.quarterTurns = (params.quarterTurns + 1) % 4; refreshAll(); scheduleRender() } // 右转
        slider(host, "任意角度校正", -45.0, 45.0, 0.1, 1, { params.straighten }, { v -> params.straighten = v }) // 校正
        check(host, "水平翻转", { params.flipH }, { v -> params.flipH = v }) // 水平
        check(host, "垂直翻转", { params.flipV }, { v -> params.flipV = v }) // 垂直
        header(host, "裁剪（归一化坐标）") // 标题
        check(host, "启用裁剪", { params.cropEnabled }, { v -> params.cropEnabled = v }) // 裁剪
        slider(host, "左边界", 0.0, 0.99, 0.001, 3, { params.cropX }, { v -> params.cropX = v }) // 左
        slider(host, "上边界", 0.0, 0.99, 0.001, 3, { params.cropY }, { v -> params.cropY = v }) // 上
        slider(host, "宽度", 0.01, 1.0, 0.001, 3, { params.cropW }, { v -> params.cropW = v }) // 宽
        slider(host, "高度", 0.01, 1.0, 0.001, 3, { params.cropH }, { v -> params.cropH = v }) // 高
        header(host, "缩放与色彩空间") // 标题
        check(host, "启用输出缩放", { params.resizeEnabled }, { v -> params.resizeEnabled = v }) // 缩放
        slider(host, "目标宽度", 0.0, 8000.0, 1.0, 0, { params.resizeWidth.toDouble() }, { v -> params.resizeWidth = v.toInt() }) // 宽
        slider(host, "目标高度", 0.0, 8000.0, 1.0, 0, { params.resizeHeight.toDouble() }, { v -> params.resizeHeight = v.toInt() }) // 高
        check(host, "保持宽高比", { params.resizeKeepAspect }, { v -> params.resizeKeepAspect = v }) // 比例
        val spaces = arrayOf("sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020") // 空间
        combo(host, "输出色彩空间", spaces, { // 下拉
            var found = 0 // 默认 sRGB
            for (i in spaces.indices) { // 找当前
                if (spaces[i].equals(params.colorSpace, ignoreCase = true)) {
                    found = i; break
                } // 命中
            } // 找完
            found // 返回
        }, { v -> params.colorSpace = spaces[XuMath.clampInt(v, 0, spaces.size - 1)] }) // 写入
        return host // 返回
    } // 几何页结束

    private fun buildCvPage(): JPanel { // 视觉工具页
        val host = host() // 页
        header(host, "计算机视觉工具") // 标题
        check(host, "启用 CV 工具链", { params.cvEnabled }, { v -> params.cvEnabled = v }) // 开关
        check(host, "先灰度化", { params.cvUseGray }, { v -> params.cvUseGray = v }) // 灰度
        slider(host, "灰度权重 R", 0.0, 10.0, 1.0, 0, { params.grayWeightR.toDouble() }, { v -> params.grayWeightR = v.toInt() }) // 红
        slider(host, "灰度权重 G", 0.0, 10.0, 1.0, 0, { params.grayWeightG.toDouble() }, { v -> params.grayWeightG = v.toInt() }) // 绿
        slider(host, "灰度权重 B", 0.0, 10.0, 1.0, 0, { params.grayWeightB.toDouble() }, { v -> params.grayWeightB = v.toInt() }) // 蓝
        slider(host, "均值滤波半径", 0.0, 20.0, 1.0, 0, { params.meanRadius.toDouble() }, { v -> params.meanRadius = v.toInt() }) // 均值
        slider(host, "CV 伽马", 0.1, 3.0, 0.01, 2, { params.cvGamma }, { v -> params.cvGamma = v }) // 伽马
        combo(host, "函数变换", arrayOf("对数变换", "反色", "分段线性拉伸", "色调分离", "伪彩色"), { params.cvToneFunction }, { v -> params.cvToneFunction = v }) // 函数
        slider(host, "函数参数", 0.0, 100.0, 1.0, 0, { params.cvToneParam.toDouble() }, { v -> params.cvToneParam = v.toInt() }) // 参数
        check(host, "人脸定位", { params.faceDetectEnabled }, { v -> params.faceDetectEnabled = v }) // 人脸
        check(host, "人脸区域柔化提亮", { params.faceEnhance }, { v -> params.faceEnhance = v }) // 增强
        actionButton(host, "立即检测人脸") { detectFace() } // 检测
        header(host, "说明") // 标题
        hint(host, "人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。", 52) // 说明
        return host // 返回
    } // 视觉页结束

    private fun buildPresetPage(): JPanel { // 预设页
        val host = host() // 页
        header(host, "预设") // 标题
        val list = JList<String>(DefaultListModel<String>()) // 预设列表
        list.selectionMode = ListSelectionModel.SINGLE_SELECTION // 单选
        presetList = list // 记录引用
        val scroll = JScrollPane(list) // 滚动
        scroll.maximumSize = Dimension(310, 210) // 尺寸
        scroll.preferredSize = Dimension(310, 210) // 尺寸
        scroll.alignmentX = Component.LEFT_ALIGNMENT // 左对齐
        host.add(scroll) // 加入
        actionButton(host, "套用所选预设") { // 套用
            val name = list.selectedValue // 选中
            if (name != null) applyPresetByName(name) // 有选中就套用
        } // 按钮结束
        actionButton(host, "保存当前为预设…") { savePresetDialog() } // 保存
        actionButton(host, "删除所选预设") { deletePreset() } // 删除
        actionButton(host, "导入预设文件…") { importPreset() } // 导入
        actionButton(host, "导出所选预设…") { exportPreset() } // 导出
        header(host, "编辑") // 标题
        actionButton(host, "复制设置") { copySettings() } // 复制
        actionButton(host, "粘贴设置") { pasteSettings() } // 粘贴
        actionButton(host, "重置全部") { resetAll() } // 重置
        refreshPresetList() // 填充
        return host // 返回
    } // 预设页结束

    // ---------------------------------------------------------------------
    // 主题与设置
    // ---------------------------------------------------------------------

    private fun applyTheme() { // 应用主题
        XuTheme.index = XuMath.clampInt(settings.theme, 0, 7) // 主题索引
        contentPane.background = XuTheme.back() // 窗口背景
        XuTheme.applyTo(leftPanel) // 左侧
        XuTheme.applyTo(rightPanel) // 右侧
        XuTheme.applyTo(jMenuBar) // 菜单
        tabs.background = XuTheme.panel() // 页签底
        tabs.foreground = XuTheme.text() // 页签字
        for (i in 0 until tabs.tabCount) { // 每个页签
            tabs.setBackgroundAt(i, XuTheme.panel()) // 底
            tabs.setForegroundAt(i, XuTheme.text()) // 字
        } // 页签循环结束
        histogram.background = XuTheme.graphBack() // 直方图底
        curveEditor.background = XuTheme.graphBack() // 曲线底
        infoArea?.foreground = XuTheme.text() // 信息文字
        histogram.repaint() // 重绘直方图
        curveEditor.repaint() // 重绘曲线
        repaint() // 重绘窗口
    } // 主题结束

    // ---------------------------------------------------------------------
    // 文件操作
    // ---------------------------------------------------------------------

    private fun openFileDialog() { // 弹出打开文件对话框
        val chooser = JFileChooser() // 文件框
        chooser.isMultiSelectionEnabled = true // 多选
        chooser.fileFilter = FileNameExtensionFilter("图片与 RAW", "jpg", "jpeg", "png", "bmp", "tif", "tiff", "gif", "ico", "webp", // 过滤常见图片与 RAW 扩展名
                "arw", "nef", "dng", "cr2", "cr3", "raf", "orf", "rw2", "pef") // 过滤
        if (chooser.showOpenDialog(this) == JFileChooser.APPROVE_OPTION) { // 确认
            val list = ArrayList<File>() // 文件列表
            for (f in chooser.selectedFiles) list.add(f) // 逐个加入
            openFiles(list) // 打开
        } // 确认分支结束
    } // 打开文件结束

    private fun openFolderDialog() { // 打开文件夹
        val chooser = JFileChooser() // 文件框
        chooser.fileSelectionMode = JFileChooser.DIRECTORIES_ONLY // 只选目录
        if (chooser.showOpenDialog(this) == JFileChooser.APPROVE_OPTION) { // 确认
            val kids = chooser.selectedFile.listFiles() // 子文件
            val list = ArrayList<File>() // 图片列表
            if (kids != null) { // 有文件
                for (f in kids) { // 逐个
                    if (f.isFile && isImage(f.name)) list.add(f) // 是图片才加
                } // 逐个结束
            } // 有文件分支结束
            openFiles(list) // 打开
        } // 确认分支结束
    } // 打开文件夹结束

    private fun isImage(fileName: String): Boolean { // 常见图片扩展名
        val lower = fileName.lowercase() // 小写
        return lower.endsWith(".jpg") || lower.endsWith(".jpeg") || lower.endsWith(".png") // 常用
                || lower.endsWith(".bmp") || lower.endsWith(".tif") || lower.endsWith(".tiff") // 常用
                || lower.endsWith(".gif") || lower.endsWith(".ico") || lower.endsWith(".webp") // 其它
                || lower.endsWith(".arw") || lower.endsWith(".nef") || lower.endsWith(".dng") // RAW
                || lower.endsWith(".cr2") || lower.endsWith(".cr3") || lower.endsWith(".raf") // RAW
                || lower.endsWith(".orf") || lower.endsWith(".rw2") || lower.endsWith(".pef") // RAW
    } // 判断结束

    private fun openFiles(list: List<File>) { // 打开一组文件
        for (f in list) { // 逐个
            if (f.isFile && isImage(f.name)) { // 有效图片
                val path = f.absolutePath // 路径
                if (!files.contains(path)) files.add(path) // 去重后加入
                addRecent(path) // 记最近
            } // 有效分支结束
        } // 逐个结束
        refreshFilmstrip() // 刷新胶片条
        if (files.isNotEmpty() && source == null) openIndex(0) // 首次打开第一张
    } // 打开多个结束

    private fun openPath(path: String) { // 打开指定路径
        if (!files.contains(path)) { // 不在列表
            files.add(path) // 加入
            addRecent(path) // 记最近
        } // 去重分支结束
        openIndex(files.indexOf(path)) // 打开
    } // 打开路径结束

    private fun openIndex(i: Int) { // 打开第 i 张
        if (i < 0 || i >= files.size) return // 越界保护
        try { // 读取可能失败
            setStatus("正在读取 " + File(files[i]).name + " …") // 状态
            val src = XuBitmap.fromFile(files[i]) // 读取
            source = src // 原图
            previewSource = src.fitPreview(settings.previewEdge) // 预览
            index = i // 索引
            viewer.setImage(previewSource, previewSource) // 显示
            SwingUtilities.invokeLater { viewer.fit() } // 等布局完成再适应
            setStatus("已打开 " + File(files[i]).name + "（" + src.width + "×" + src.height + "）") // 状态
            refreshFilmstrip() // 胶片条
            refreshAll() // 面板
            previewSource?.let { histogram.setData(XuImageOps.histogram(it)) } // 直方图
            updateInfo() // 信息
            scheduleRender() // 渲染
            XuLog.info("打开图片：" + files[i]) // 日志
        } catch (ex: Exception) { // 打开失败
            XuLog.error("打开失败：" + files[i], ex) // 日志
            JOptionPane.showMessageDialog(this, "打开失败：" + ex.message // 失败原因
                    + "\n\n提示：若为 RAW 文件，程序会尝试提取内嵌 JPEG 预览；失败则请先导出为 DNG/TIFF。", "打开失败", JOptionPane.WARNING_MESSAGE) // 提示
        } // try 结束
    } // 打开索引结束

    private fun pasteClipboard() { // 从剪贴板读取图片
        try { // 剪贴板可能没图
            val toolkit = Toolkit.getDefaultToolkit() // 工具包
            if (!toolkit.systemClipboard.isDataFlavorAvailable(DataFlavor.imageFlavor)) { // 没有图片
                JOptionPane.showMessageDialog(this, "剪贴板里没有图片。", "粘贴", JOptionPane.INFORMATION_MESSAGE) // 提示
                return // 结束
            } // 无图分支结束
            val img = toolkit.systemClipboard.getData(DataFlavor.imageFlavor) as Image // 取图
            val bi = BufferedImage(img.getWidth(null), img.getHeight(null), BufferedImage.TYPE_INT_ARGB) // 画布
            val g = bi.createGraphics() // 画笔
            g.drawImage(img, 0, 0, null) // 画上去
            g.dispose() // 收笔
            val bmp = XuBitmap.fromBufferedImage(bi) // 转容器
            source = bmp // 原图
            previewSource = bmp.fitPreview(settings.previewEdge) // 预览
            files.add("clipboard.png") // 占位名
            index = files.size - 1 // 索引
            viewer.setImage(previewSource, previewSource) // 显示
            SwingUtilities.invokeLater { viewer.fit() } // 等布局完成再适应
            refreshFilmstrip() // 胶片条
            refreshAll() // 刷新
            previewSource?.let { histogram.setData(XuImageOps.histogram(it)) } // 直方图
            updateInfo() // 信息
            scheduleRender() // 渲染
        } catch (ex: Exception) { // 粘贴失败
            XuLog.error("粘贴失败", ex) // 日志
            JOptionPane.showMessageDialog(this, "粘贴失败：" + ex.message, "粘贴", JOptionPane.WARNING_MESSAGE) // 提示
        } // try 结束
    } // 粘贴结束

    private fun addRecent(path: String) { // 加入最近文件
        settings.recent.remove(path) // 去重
        settings.recent.add(0, path) // 插到最前
        while (settings.recent.size > 12) settings.recent.removeAt(settings.recent.size - 1) // 限 12 条
        settings.save() // 保存
        val rl = recentList // 取列表
        if (rl != null) { // UI 存在
            val model = rl.model as DefaultListModel<String> // 模型
            model.clear() // 清空
            for (r in settings.recent) model.addElement(r) // 填入
        } // UI 分支结束
    } // 最近文件结束

    private fun refreshFilmstrip() { // 刷新胶片条缩略图
        while (thumbs.size < files.size) { // 补齐
            try { // 单张读取失败不拖垮整体
                val bmp = XuBitmap.fromFile(files[thumbs.size]) // 读取
                thumbs.add(bmp.fitPreview(140)) // 缩略
            } catch (ex: Exception) { // 失败
                thumbs.add(XuBitmap(10, 10)) // 占位
            } // try 结束
        } // 补齐结束
        while (thumbs.size > files.size) thumbs.removeAt(thumbs.size - 1) // 删多余
        filmstrip.setItems(thumbs, files, index) // 更新
    } // 胶片条结束

    private fun updateInfo() { // 更新右侧信息
        val src = source // 原图
        val pv = previewSource // 预览
        val area = infoArea // 信息区
        if (src == null || pv == null) { // 无图
            area?.text = "未打开图片" // 提示
            return // 结束
        } // 无图分支结束
        val avg = XuImageOps.averageColor(pv) // 平均色
        val film = XuFilm.findFilm(params.filmStock) // 胶片
        val paper = XuFilm.findPrint(params.printStock) // 相纸
        val name = if (files.isEmpty()) "" else File(files[Math.max(0, index)]).name // 文件名
        area?.text = "文件：" + name + "\n" + // 文件名
                "尺寸：" + src.width + " × " + src.height + "\n" + // 尺寸
                "预览：" + pv.width + " × " + pv.height + "\n" + // 预览
                "平均色：R" + ((avg shr 16) and 0xFF) + " G" + ((avg shr 8) and 0xFF) + " B" + (avg and 0xFF) + "\n" + // 平均色
                "胶片：" + (film?.nameZh ?: "无") + "\n" + // 胶片
                "相纸：" + (paper?.nameZh ?: "无") + "\n" + // 相纸
                "人脸：" + (faceRect?.let { it.x.toString() + "," + it.y + " " + it.width + "×" + it.height }
                ?: "未检测") // 信息全文
    } // 信息结束

    // ---------------------------------------------------------------------
    // 参数、撤销、渲染
    // ---------------------------------------------------------------------

    private fun beforeChange() { // 改动前按 500ms 合并规则压撤销栈
        if (applying) return // 程序化应用时忽略
        val now = System.currentTimeMillis() // 当前时间
        if (now - lastUndo > 500) { // 合并窗口
            undo.add(params.clone()) // 入栈
            while (undo.size > Math.max(5, settings.undoLevels)) undo.removeAt(0) // 限制层数
            redo.clear() // 新改动清空重做
            lastUndo = now // 记录时间
        } // 合并分支结束
    } // 改动前结束

    private fun undo() { // 撤销
        if (undo.isEmpty()) { // 空
            setStatus("没有可撤销的操作") // 提示
            return // 结束
        } // 空分支结束
        redo.add(params.clone()) // 当前进重做
        val p = undo.removeAt(undo.size - 1) // 取上一个
        applyParams(p) // 应用
        lastUndo = 0 // 允许立即入栈
        setStatus("已撤销") // 状态
    } // 撤销结束

    private fun redo() { // 重做
        if (redo.isEmpty()) { // 空
            setStatus("没有可重做的操作") // 提示
            return // 结束
        } // 空分支结束
        undo.add(params.clone()) // 当前进撤销
        val p = redo.removeAt(redo.size - 1) // 取重做
        applyParams(p) // 应用
        lastUndo = 0 // 允许立即入栈
        setStatus("已重做") // 状态
    } // 重做结束

    private fun applyParams(p: XuParams) { // 应用一整份参数，不记录撤销
        params = p.clone() // 深拷贝
        refreshAll() // 刷新控件
        scheduleRender() // 渲染
        updateInfo() // 信息
    } // 应用参数结束

    private fun refreshAll() { // 刷新所有控件显示值
        applying = true // 抑制回调
        for (r in refresh) r() // 逐个执行
        applying = false // 恢复
    } // 刷新全部结束

    private fun resetAll() { // 重置全部参数
        beforeChange() // 记撤销
        params.reset() // 默认
        refreshAll() // 刷新
        scheduleRender() // 渲染
        updateInfo() // 信息
        setStatus("已重置全部参数") // 状态
    } // 重置结束

    private fun scheduleRender() { // 安排渲染，防抖 110ms
        renderTimer.restart() // 重新计时
    } // 安排结束

    private fun renderNow() { // 真正渲染预览
        renderTimer.stop() // 停止计时
        val src = previewSource ?: return // 无图
        val generation = ++renderGeneration // 代号
        val snapshot = params.clone() // 快照
        setStatus("正在渲染预览…") // 状态
        object : SwingWorker<Array<Any?>, Void>() { // 后台渲染
            override fun doInBackground(): Array<Any?> { // 后台
                val t0 = System.currentTimeMillis() // 计时
                val r = XuEngine.renderPipeline(src, snapshot) // 渲染
                val t1 = System.currentTimeMillis() // 停止
                return arrayOf(r.image, r.face, t1 - t0) // 返回三件套
            } // 后台结束

            override fun done() { // 完成
                if (generation != renderGeneration) return // 过期结果丢弃
                try { // get 可能抛
                    val r = get() // 取结果
                    val img = r[0] as XuBitmap // 图
                    faceRect = r[1] as Rectangle? // 人脸
                    val ms = r[2] as Long // 耗时
                    viewer.setImage(img, previewSource) // 显示
                    histogram.setData(XuImageOps.histogram(img)) // 直方图
                    metricsLabel?.text = "尺寸 " + img.width + "×" + img.height + " · 缩放 " + Math.round(viewer.zoom * 100) + // 尺寸与缩放
                            "% · 渲染 " + ms + " ms · 线程 " + Runtime.getRuntime().availableProcessors() // 指标
                    setStatus("预览完成") // 状态
                } catch (ex: Exception) { // 失败
                    XuLog.error("预览渲染失败", ex) // 日志
                    setStatus("预览失败：" + ex.message) // 状态
                } // try 结束
            } // 完成结束
        }.execute() // 启动
    } // 渲染结束

    private fun setStatus(text: String) { // 设置状态提示
        messageLabel?.text = text // 更新
    } // 状态结束

    // ---------------------------------------------------------------------
    // 导出与批处理
    // ---------------------------------------------------------------------

    private fun saveImage(saveAs: Boolean) { // 保存
        val src = source // 原图
        if (src == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "保存", JOptionPane.INFORMATION_MESSAGE) // 提示
            return // 结束
        } // 无图分支结束
        val path: String // 目标路径
        if (saveAs || index < 0 || "clipboard.png" == files[index]) { // 另存
            val chooser = JFileChooser() // 文件框
            chooser.fileFilter = FileNameExtensionFilter("图片", "jpg", "png", "bmp", "tif") // 过滤
            if (chooser.showSaveDialog(this) != JFileChooser.APPROVE_OPTION) return // 取消
            path = chooser.selectedFile.absolutePath // 路径
        } else { // 同目录
            val f = File(files[index]) // 原文件
            var base = f.name // 文件名
            val dot = base.lastIndexOf('.') // 点
            if (dot > 0) base = base.substring(0, dot) // 去扩展名
            path = File(f.parentFile, base + "_xu.jpg").absolutePath // 新路径
        } // 路径分支结束
        try { // 保存可能失败
            setStatus("正在保存…") // 状态
            val snapshot = params.clone() // 快照
            val full = XuEngine.renderPipeline(src, snapshot).image // 全尺寸
            val lower = path.lowercase() // 小写
            if (lower.endsWith(".tif") || lower.endsWith(".tiff")) { // TIFF
                XuEngine.saveTiff16(full, path) // 16 位
            } else { // 其它
                val ext = lower.substring(lower.lastIndexOf('.') + 1) // 扩展名
                full.save(path, ext, snapshot.exportQuality) // 保存
            } // 格式分支结束
            setStatus("已保存 " + path) // 状态
            XuLog.info("保存图片：" + path) // 日志
        } catch (ex: Exception) { // 失败
            XuLog.error("保存失败：" + path, ex) // 日志
            JOptionPane.showMessageDialog(this, "保存失败：" + ex.message, "保存", JOptionPane.WARNING_MESSAGE) // 提示
        } // try 结束
    } // 保存结束

    private fun quickExport() { // 导出
        val src = source // 原图
        if (src == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "导出", JOptionPane.INFORMATION_MESSAGE) // 提示
            return // 结束
        } // 无图分支结束
        val dir = if (settings.exportDir == null || settings.exportDir.trim().isEmpty()) // 判断默认目录
            System.getProperty("user.home") + File.separator + "Pictures" else settings.exportDir // 默认目录
        val opt = XuDialogs.showExport(this, if (files.isEmpty()) "image.jpg" else files[Math.max(0, index)], params, dir) // 对话框
        if (opt == null) return // 取消
        try { // 导出可能失败
            setStatus("正在全尺寸渲染…") // 状态
            val snapshot = params.clone() // 快照
            if (opt.resize) { // 应用尺寸
                snapshot.resizeEnabled = true // 开缩放
                snapshot.resizeWidth = opt.width // 宽
                snapshot.resizeHeight = opt.height // 高
                snapshot.resizeKeepAspect = opt.keepAspect // 比例
            } // 缩放分支结束
            val full = XuEngine.renderPipeline(src, snapshot).image // 渲染
            if (opt.sixteenBit) { // 16 位
                XuEngine.saveTiff16(full, opt.path) // 手写 TIFF
            } else { // 常规
                full.save(opt.path, opt.format, opt.quality) // 保存
            } // 格式分支结束
            val parent = File(opt.path).parentFile // 目录
            if (parent != null) {
                settings.exportDir = parent.absolutePath; settings.save()
            } // 记住目录
            if (opt.exportLut) { // LUT
                val error = arrayOfNulls<String>(1) // 错误容器
                if (XuEngine.exportCubeLut(snapshot, opt.lutPath, 33, error)) { // 成功
                    setStatus("已导出图片与 LUT") // 状态
                } else { // 失败
                    JOptionPane.showMessageDialog(this, "LUT 导出失败：" + error[0], "导出", JOptionPane.WARNING_MESSAGE) // 提示
                } // LUT 分支结束
            } else { // 只导图
                setStatus("已导出 " + opt.path) // 状态
            } // 导出分支结束
            XuLog.info("导出：" + opt.path + if (opt.exportLut) "；LUT：" + opt.lutPath else "") // 日志
            JOptionPane.showMessageDialog(this, "导出完成：\n" + opt.path + if (opt.exportLut) "\nLUT：" + opt.lutPath else "", "导出", JOptionPane.INFORMATION_MESSAGE) // 提示
        } catch (ex: Exception) { // 失败
            XuLog.error("导出失败", ex) // 日志
            JOptionPane.showMessageDialog(this, "导出失败：" + ex.message, "导出", JOptionPane.WARNING_MESSAGE) // 提示
        } // try 结束
    } // 导出结束

    private fun showBatch() { // 打开批量对话框
        val dir = if (settings.exportDir == null || settings.exportDir.trim().isEmpty()) // 判断默认目录
            System.getProperty("user.home") + File.separator + "Pictures" else settings.exportDir // 默认目录
        XuDialogs.showBatch(this, params, dir) // 打开
    } // 批量结束

    // ---------------------------------------------------------------------
    // 工具
    // ---------------------------------------------------------------------

    private fun autoWhiteBalance() { // 灰世界自动白平衡
        val pv = previewSource // 预览
        if (pv == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "自动白平衡", JOptionPane.INFORMATION_MESSAGE) // 提示
            return // 结束
        } // 无图分支结束
        val gain = XuImageOps.estimateGrayWorld(pv) // 估计增益
        beforeChange() // 撤销
        params.wbEnabled = true // 打开
        params.wbShiftR = XuMath.clamp(Math.log(gain[0]) * 100.0, -100.0, 100.0) // 红
        params.wbShiftG = XuMath.clamp(Math.log(gain[1]) * 100.0, -100.0, 100.0) // 绿
        params.wbShiftB = XuMath.clamp(Math.log(gain[2]) * 100.0, -100.0, 100.0) // 蓝
        refreshAll() // 刷新
        scheduleRender() // 渲染
        setStatus("自动白平衡：增益 R" + String.format(Locale.ROOT, "%.2f", gain[0]) + " G" + String.format(Locale.ROOT, "%.2f", gain[1]) + // 三通道增益
                " B" + String.format(Locale.ROOT, "%.2f", gain[2])) // 状态
    } // 自动 WB 结束

    private fun autoExposure() { // 自动曝光
        val pv = previewSource // 预览
        if (pv == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "自动曝光", JOptionPane.INFORMATION_MESSAGE) // 提示
            return // 结束
        } // 无图分支结束
        val ev = XuImageOps.estimateAutoExposureEv(pv) // 估计
        beforeChange() // 撤销
        params.exposure = XuMath.clamp(params.exposure + ev, -5.0, 5.0) // 叠加
        refreshAll() // 刷新
        scheduleRender() // 渲染
        setStatus("自动曝光：" + String.format(Locale.ROOT, "%.2f", ev) + " EV") // 状态
    } // 自动曝光结束

    private fun onPickWhiteBalance(ux: Double, uy: Double, color: Color) { // 吸管取白平衡
        if (color.red + color.green + color.blue < 30) { // 太暗
            setStatus("取样过暗，换一个中性区域") // 提示
            return // 结束
        } // 太暗分支结束
        val target = (color.red + color.green + color.blue) / 3.0 // 目标灰
        beforeChange() // 撤销
        params.wbEnabled = true // 打开
        params.wbShiftR = XuMath.clamp(Math.log(Math.max(1.0, target) / Math.max(1.0, color.red.toDouble())) * 100, -100.0, 100.0) // 红
        params.wbShiftG = XuMath.clamp(Math.log(Math.max(1.0, target) / Math.max(1.0, color.green.toDouble())) * 100, -100.0, 100.0) // 绿
        params.wbShiftB = XuMath.clamp(Math.log(Math.max(1.0, target) / Math.max(1.0, color.blue.toDouble())) * 100, -100.0, 100.0) // 蓝
        refreshAll() // 刷新
        scheduleRender() // 渲染
        setStatus("吸管白平衡：取样 RGB(" + color.red + "," + color.green + "," + color.blue + ")") // 状态
    } // 吸管结束

    private fun detectFace() { // 人脸定位
        val pv = previewSource // 预览
        if (pv == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "人脸定位", JOptionPane.INFORMATION_MESSAGE) // 提示
            return // 结束
        } // 无图分支结束
        val rect = XuEngine.detectLargestFace(pv) // 检测
        faceRect = rect // 记录
        updateInfo() // 信息
        setStatus(if (rect == null) "未检测到可信人脸区域" else "人脸区域：" + rect) // 状态
        JOptionPane.showMessageDialog(this, if (rect == null) "未检测到可信人脸。\n可尝试先提高对比度或换一张人像。" // 无人脸提示
        else "检测到人脸区域：\n" + rect, "人脸定位", JOptionPane.INFORMATION_MESSAGE) // 提示
    } // 人脸结束

    private fun toggleCompare() { // 前后对比开关
        viewer.compare = !viewer.compare // 切换
        setStatus(if (viewer.compare) "对比模式：左原图 / 右效果" else "普通模式") // 状态
    } // 对比结束

    private fun togglePick() { // 吸管模式开关
        viewer.pickMode = !viewer.pickMode // 切换
        setStatus(if (viewer.pickMode) "吸管模式：点击画面中性灰区域" else "普通模式") // 状态
    } // 吸管开关结束

    private fun toggleFullscreen() { // 全屏切换
        val device = GraphicsEnvironment.getLocalGraphicsEnvironment().defaultScreenDevice // 屏幕
        if (!fullscreen) { // 进入
            dispose() // 释放装饰
            setUndecorated(true) // 无边框
            isVisible = true // 显示
            device.fullScreenWindow = this // 全屏
            fullscreen = true // 标记
        } else { // 退出
            device.fullScreenWindow = null // 取消全屏
            dispose() // 释放
            setUndecorated(false) // 恢复边框
            isVisible = true // 显示
            fullscreen = false // 标记
        } // 分支结束
    } // 全屏结束

    private fun copySettings() { // 复制设置
        clipboardParams = params.clone() // 拷贝
        setStatus("已复制当前设置") // 状态
    } // 复制结束

    private fun pasteSettings() { // 粘贴设置
        val cp = clipboardParams // 取剪贴板
        if (cp == null) { // 空
            setStatus("剪贴板里没有设置") // 提示
            return // 结束
        } // 空分支结束
        beforeChange() // 撤销
        params.copyFrom(cp) // 应用
        refreshAll() // 刷新
        scheduleRender() // 渲染
        setStatus("已粘贴设置") // 状态
    } // 粘贴结束

    private fun showSettings() { // 首选项
        XuDialogs.showSettings(this, settings) { // 打开
            applyTheme() // 应用主题
            val src = source // 原图
            if (src != null) { // 有图
                previewSource = src.fitPreview(settings.previewEdge) // 重建预览
                viewer.setImage(previewSource, previewSource) // 显示
                scheduleRender() // 渲染
            } // 有图分支结束
        } // 回调结束
    } // 首选项结束

    private fun pickColor(shadow: Boolean) { // 选双色调颜色
        val initial = Color(if (shadow) params.duotoneShadow else params.duotoneHighlight, true) // 初值
        val c = JColorChooser.showDialog(this, if (shadow) "双色调暗部" else "双色调亮部", initial) // 颜色框
        if (c != null) { // 确认
            beforeChange() // 撤销
            val argb = 0xFF000000.toInt() or (c.red shl 16) or (c.green shl 8) or c.blue // 不透明 ARGB
            if (shadow) params.duotoneShadow = argb else params.duotoneHighlight = argb // 写入
            scheduleRender() // 渲染
        } // 确认分支结束
    } // 选色结束

    private fun chooseWatermarkImage() { // 选择水印图片
        val chooser = JFileChooser() // 文件框
        chooser.fileFilter = FileNameExtensionFilter("图片", "png", "jpg", "jpeg", "bmp", "gif") // 过滤
        if (chooser.showOpenDialog(this) == JFileChooser.APPROVE_OPTION) { // 确认
            beforeChange() // 撤销
            params.wmImagePath = chooser.selectedFile.absolutePath // 写入
            scheduleRender() // 渲染
        } // 确认分支结束
    } // 图片水印结束

    private fun chooseWatermarkColor() { // 选择水印颜色
        val initial = Color(params.wmColor, true) // 初值
        val c = JColorChooser.showDialog(this, "水印颜色", initial) // 颜色框
        if (c != null) { // 确认
            beforeChange() // 撤销
            params.wmColor = 0xFF000000.toInt() or (c.red shl 16) or (c.green shl 8) or c.blue // ARGB
            scheduleRender() // 渲染
        } // 确认分支结束
    } // 水印颜色结束

    // ---------------------------------------------------------------------
    // 预设
    // ---------------------------------------------------------------------

    private fun refreshPresetList() { // 刷新预设列表
        val list = presetList ?: return // 防空
        val model = list.model as DefaultListModel<String> // 模型
        model.clear() // 清空
        for (n in XuPresets.presetNames()) model.addElement(n) // 逐个加入
        if (!model.isEmpty) list.selectedIndex = 0 // 选首个
    } // 刷新预设结束

    private fun applyPresetByName(name: String) { // 套用预设
        val found = BooleanArray(1) // 找到标记
        val p = XuPresets.byName(name, found) // 查
        if (!found[0]) { // 没找到
            JOptionPane.showMessageDialog(this, "找不到预设：" + name, "预设", JOptionPane.WARNING_MESSAGE) // 提示
            return // 结束
        } // 没找到分支结束
        beforeChange() // 撤销
        p.wmEnabled = params.wmEnabled // 保留水印开关
        p.wmText = params.wmText // 保留水印文字
        params = p // 应用
        refreshAll() // 刷新
        scheduleRender() // 渲染
        updateInfo() // 信息
        setStatus("已套用预设：" + name) // 状态
    } // 套用结束

    private fun savePresetDialog() { // 保存当前为预设
        val name = XuDialogs.prompt(this, "保存预设", "请输入预设名称：", "我的预设") // 输入
        if (name == null || name.trim().isEmpty()) return // 取消
        val error = arrayOfNulls<String>(1) // 错误
        if (XuPresets.save(name, params, error)) { // 成功
            refreshPresetList() // 刷新
            setStatus("已保存预设：" + name) // 状态
        } else { // 失败
            JOptionPane.showMessageDialog(this, "保存失败：" + error[0], "预设", JOptionPane.WARNING_MESSAGE) // 提示
        } // 分支结束
    } // 保存预设结束

    private fun deletePreset() { // 删除所选预设
        val name = presetList?.selectedValue ?: return // 未选
        val r = JOptionPane.showConfirmDialog(this, "确定删除预设“" + name + "”？", "删除预设", JOptionPane.YES_NO_OPTION) // 确认
        if (r != JOptionPane.YES_OPTION) return // 取消
        val error = arrayOfNulls<String>(1) // 错误
        if (XuPresets.delete(name, error)) { // 成功
            refreshPresetList() // 刷新
            setStatus("已删除预设：" + name) // 状态
        } else { // 失败
            JOptionPane.showMessageDialog(this, error[0], "删除预设", JOptionPane.WARNING_MESSAGE) // 提示
        } // 分支结束
    } // 删除预设结束

    private fun importPreset() { // 导入预设
        val chooser = JFileChooser() // 文件框
        chooser.fileFilter = FileNameExtensionFilter("预设 JSON", "json") // 过滤
        if (chooser.showOpenDialog(this) != JFileChooser.APPROVE_OPTION) return // 取消
        val name = arrayOfNulls<String>(1) // 名称
        val p = arrayOfNulls<XuParams>(1) // 参数
        val error = arrayOfNulls<String>(1) // 错误
        if (!XuPresets.importFile(chooser.selectedFile.absolutePath, name, p, error)) { // 失败
            JOptionPane.showMessageDialog(this, "导入失败：" + error[0], "预设", JOptionPane.WARNING_MESSAGE) // 提示
            return // 结束
        } // 失败分支结束
        if (XuPresets.save(if (name[0] == null || name[0]!!.trim().isEmpty()) "导入预设" else name[0]!!, p[0]!!, error)) { // 保存
            refreshPresetList() // 刷新
            setStatus("已导入预设：" + name[0]) // 状态
        } else { // 失败
            JOptionPane.showMessageDialog(this, "导入后保存失败：" + error[0], "预设", JOptionPane.WARNING_MESSAGE) // 提示
        } // 分支结束
    } // 导入预设结束

    private fun exportPreset() { // 导出所选预设
        val name = presetList?.selectedValue ?: return // 未选
        val found = BooleanArray(1) // 找到标记
        val p = XuPresets.byName(name, found) // 查
        if (!found[0]) return // 没找到
        val chooser = JFileChooser() // 文件框
        chooser.selectedFile = File(name + ".json") // 预选
        chooser.fileFilter = FileNameExtensionFilter("预设 JSON", "json") // 过滤
        if (chooser.showSaveDialog(this) != JFileChooser.APPROVE_OPTION) return // 取消
        val error = arrayOfNulls<String>(1) // 错误
        if (XuPresets.exportFile(name, p, chooser.selectedFile.absolutePath, error)) { // 成功
            setStatus("已导出预设：" + chooser.selectedFile.absolutePath) // 状态
        } else { // 失败
            JOptionPane.showMessageDialog(this, "导出失败：" + error[0], "预设", JOptionPane.WARNING_MESSAGE) // 提示
        } // 分支结束
    } // 导出预设结束

    private fun showShortcuts() { // 显示快捷键帮助
        JOptionPane.showMessageDialog(this, // 快捷键窗口
                "Ctrl+O 打开 / Ctrl+S 保存 / Ctrl+E 导出 / Ctrl+B 批处理\n" + // 文件
                        "Ctrl+Z 撤销 / Ctrl+Y 重做 / \\ 对比 / W 吸管 / F 人脸\n" + // 编辑
                        "Ctrl+0 适应 / Ctrl+1 100% / Ctrl++ 放大 / Ctrl+- 缩小\n" + // 视图
                        "← → 上一张/下一张 / F11 全屏 / Ctrl+, 首选项", "快捷键", JOptionPane.INFORMATION_MESSAGE) // 提示
    } // 快捷键结束

    // ---------------------------------------------------------------------
    // 拖放与快捷键
    // ---------------------------------------------------------------------

    private fun enableDragDrop(component: JComponent) { // 启用拖放
        component.transferHandler = object : TransferHandler() { // 传输处理器
            override fun canImport(support: TransferSupport): Boolean { // 能否接收
                return support.isDataFlavorSupported(DataFlavor.javaFileListFlavor) // 文件列表格式
            } // 判断结束

            override fun importData(support: TransferSupport): Boolean { // 接收
                return try { // 可能失败
                    @Suppress("UNCHECKED_CAST") // 拖放内容已确认是 File 列表
                    val list = support.transferable.getTransferData(DataFlavor.javaFileListFlavor) as List<File> // 取文件
                    openFiles(list) // 打开
                    true // 成功
                } catch (ex: Exception) { // 失败
                    XuLog.error("拖放打开失败", ex) // 日志
                    false // 失败
                } // try 结束
            } // 接收结束
        } // 处理器结束
    } // 拖放结束

    private fun bindKeys() { // 绑定快捷键
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_O, KeyEvent.CTRL_DOWN_MASK)) { openFileDialog() } // 打开
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_S, KeyEvent.CTRL_DOWN_MASK)) { saveImage(false) } // 保存
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_E, KeyEvent.CTRL_DOWN_MASK)) { quickExport() } // 导出
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_B, KeyEvent.CTRL_DOWN_MASK)) { showBatch() } // 批处理
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_Z, KeyEvent.CTRL_DOWN_MASK)) { undo() } // 撤销
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_Y, KeyEvent.CTRL_DOWN_MASK)) { redo() } // 重做
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_0, KeyEvent.CTRL_DOWN_MASK)) { viewer.fit() } // 适应
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_1, KeyEvent.CTRL_DOWN_MASK)) { viewer.actualSize() } // 100%
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_EQUALS, KeyEvent.CTRL_DOWN_MASK)) { viewer.zoomAt(Point(width / 2, height / 2), 1.2) } // 放大
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_MINUS, KeyEvent.CTRL_DOWN_MASK)) { viewer.zoomAt(Point(width / 2, height / 2), 1 / 1.2) } // 缩小
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_COMMA, KeyEvent.CTRL_DOWN_MASK)) { showSettings() } // 首选项
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_C, KeyEvent.CTRL_DOWN_MASK or KeyEvent.ALT_DOWN_MASK)) { copySettings() } // 复制设置
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_V, KeyEvent.CTRL_DOWN_MASK or KeyEvent.ALT_DOWN_MASK)) { pasteSettings() } // 粘贴设置
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_F11, 0)) { toggleFullscreen() } // 全屏
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_BACK_SLASH, 0)) { toggleCompare() } // 对比
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_W, 0)) { togglePick() } // 吸管
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_F, 0)) { detectFace() } // 人脸
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_LEFT, 0)) { if (index > 0) openIndex(index - 1) } // 上一张
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_RIGHT, 0)) { if (index >= 0 && index < files.size - 1) openIndex(index + 1) } // 下一张
    } // 绑定结束

    private fun bind(stroke: KeyStroke, action: () -> Unit) { // 绑定一个键
        rootPane.getInputMap(JComponent.WHEN_IN_FOCUSED_WINDOW).put(stroke, stroke.toString()) // 键映射
        rootPane.actionMap.put(stroke.toString(), object : AbstractAction() { // 动作
            override fun actionPerformed(e: ActionEvent) { // 触发
                if (isTextInputFocused() && isPlainKey(stroke)) return // 正在输入文字时不抢单键
                action() // 执行
            } // 触发结束
        }) // 动作结束
    } // 绑定结束

    private fun isTextInputFocused(): Boolean { // 是否正在文本输入
        val c = focusOwner // 焦点组件
        return c is JTextField || c is JTextArea || c is JComboBox<*> // 输入类
    } // 文本焦点结束

    private fun isPlainKey(stroke: KeyStroke): Boolean { // 是否不带修饰的单键
        return (stroke.modifiers and (InputEvent.CTRL_DOWN_MASK or InputEvent.ALT_DOWN_MASK or InputEvent.META_DOWN_MASK)) == 0 // 无修饰
    } // 单键判断结束
} // XuMainFrame 结束
