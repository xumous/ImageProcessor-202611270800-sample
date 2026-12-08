package xuvision; // 徐某把主窗口放在 xuvision 的最上层，像暗房的总电闸

import java.awt.BorderLayout;      // 边界布局
import java.awt.Color;             // 颜色
import java.awt.Dimension;         // 尺寸
import java.awt.FlowLayout;        // 流式布局
import java.awt.Font;              // 字体
import java.awt.GraphicsDevice;    // 屏幕设备
import java.awt.GraphicsEnvironment; // 图形环境
import java.awt.GridLayout;        // 网格布局
import java.awt.Image;             // 剪贴板图片
import java.awt.Point;             // 点
import java.awt.Toolkit;           // 工具包
import java.awt.datatransfer.DataFlavor; // 剪贴板/拖放格式
import java.awt.datatransfer.Transferable; // 剪贴板内容
import java.awt.event.ActionEvent; // 动作事件
import java.awt.event.KeyEvent;    // 按键
import java.awt.event.WindowAdapter; // 窗口适配
import java.awt.event.WindowEvent; // 窗口事件
import java.awt.image.BufferedImage; // 缓冲图
import java.io.File;               // 文件
import java.time.LocalTime;        // 日志时间
import java.util.ArrayList;        // 列表
import java.util.List;             // 列表接口
import java.util.Locale;           // 数字格式化
import java.util.function.BooleanSupplier; // 布尔读取
import java.util.function.DoubleConsumer;  // 数值写入
import java.util.function.DoubleSupplier;  // 数值读取
import java.util.function.IntConsumer;     // 整数写入
import java.util.function.IntSupplier;     // 整数读取
import java.util.function.Consumer;        // 布尔写入
import javax.swing.AbstractAction; // 动作基类
import javax.swing.BorderFactory;  // 边框
import javax.swing.Box;            // 弹性盒
import javax.swing.BoxLayout;      // 盒布局
import javax.swing.ButtonGroup;    // 按钮组
import javax.swing.DefaultListModel; // 列表模型
import javax.swing.ImageIcon;      // 图标
import javax.swing.JButton;        // 按钮
import javax.swing.JCheckBox;      // 复选框
import javax.swing.JColorChooser;  // 颜色选择
import javax.swing.JComboBox;      // 下拉框
import javax.swing.JComponent;     // 组件基类
import javax.swing.JFileChooser;   // 文件选择
import javax.swing.JFrame;         // 窗口
import javax.swing.JLabel;         // 标签
import javax.swing.JList;          // 列表
import javax.swing.JMenu;          // 菜单
import javax.swing.JMenuBar;       // 菜单栏
import javax.swing.JMenuItem;      // 菜单项
import javax.swing.JOptionPane;    // 提示
import javax.swing.JPanel;         // 面板
import javax.swing.JScrollPane;    // 滚动
import javax.swing.JTabbedPane;    // 页签
import javax.swing.JTextArea;      // 多行文本
import javax.swing.JTextField;     // 单行文本
import javax.swing.JToolBar;       // 工具栏
import javax.swing.KeyStroke;      // 键击
import javax.swing.ListSelectionModel; // 选择模式
import javax.swing.SwingConstants; // 对齐
import javax.swing.SwingUtilities; // 线程工具
import javax.swing.SwingWorker;    // 后台任务
import javax.swing.Timer;          // 防抖计时器
import javax.swing.TransferHandler; // 拖放
import javax.swing.event.DocumentEvent; // 文档事件
import javax.swing.event.DocumentListener; // 文档监听
import javax.swing.filechooser.FileNameExtensionFilter; // 文件过滤

/**
 * XuMainFrame —— 主窗口（作者：徐某）。
 * 界面结构完全按规格：顶部菜单/工具栏 + 左侧 10 页签 + 中央查看器/胶片条
 * + 右侧直方图/曲线/信息 + 底部状态栏。所有控件回调只改参数，
 * 然后统一走 BeforeChange() → 参数 → scheduleRender()，让撤销与渲染逻辑集中在一处。
 */
public class XuMainFrame extends JFrame { // 主窗口

    // ---------------- 数据状态 ----------------
    private final XuSettingsData settings; // 设置
    private final List<String> files = new ArrayList<>(); // 文件列表
    private final List<XuBitmap> thumbs = new ArrayList<>(); // 缩略图
    private final List<XuParams> undo = new ArrayList<>(); // 撤销栈
    private final List<XuParams> redo = new ArrayList<>(); // 重做栈
    private final List<Runnable> refresh = new ArrayList<>(); // 刷新动作
    private XuParams params = new XuParams(); // 当前参数
    private XuBitmap source;             // 原始全尺寸图
    private XuBitmap previewSource;      // 预览尺寸源图
    private int index = -1;              // 当前文件
    private long lastUndo = 0;           // 上次入栈时间
    private boolean applying;            // 正在程序化应用参数
    private int renderGeneration;        // 渲染代号，丢弃过期结果
    private java.awt.Rectangle faceRect; // 最近一次人脸区域
    private XuParams clipboardParams;    // 内部剪贴板
    private boolean fullscreen;          // 是否全屏
    // ---------------- 控件 ----------------
    private XuWidgets.Viewer viewer;           // 查看器
    private XuWidgets.HistogramPanel histogram;// 直方图
    private XuWidgets.CurveEditor curveEditor; // 曲线
    private XuWidgets.Filmstrip filmstrip;     // 胶片条
    private JTabbedPane tabs;                  // 页签
    private JPanel leftPanel;                  // 左容器
    private JPanel rightPanel;                 // 右容器
    private JPanel centerPanel;                // 中容器
    private JTextArea infoArea;                // 信息
    private JLabel messageLabel;               // 状态提示
    private JLabel metricsLabel;               // 状态指标
    private JList<String> recentList;          // 最近文件
    private JList<String> presetList;          // 预设列表
    private JComboBox<String> themeCombo;      // 主题下拉

    /**
     * 构造主窗口，可选打开一个文件。
     */
    public XuMainFrame(String initialFile) { // 构造
        settings = XuSettingsData.load(); // 读设置
        XuTheme.index = XuMath.clampInt(settings.theme, 0, 7); // 主题索引
        setTitle("光影工坊 XuVision Studio · Java 版 · 徐某"); // 标题
        setDefaultCloseOperation(JFrame.EXIT_ON_CLOSE); // 关闭即退出
        setMinimumSize(new Dimension(960, 600)); // 最小尺寸
        double uiScale = getGraphicsConfiguration().getDefaultTransform().getScaleX(); // 系统缩放（125% 等）
        if (uiScale < 0.5 || uiScale > 4.0) {
            uiScale = 1.0;
        } // 防御异常值
        int logicalW = (int) (Toolkit.getDefaultToolkit().getScreenSize().width / uiScale); // 逻辑屏宽
        int logicalH = (int) (Toolkit.getDefaultToolkit().getScreenSize().height / uiScale); // 逻辑屏高
        int maxW = Math.max(900, logicalW - 20); // 最大宽
        int maxH = Math.max(580, logicalH - 70); // 最大高（留任务栏）
        int w = XuMath.clampInt(settings.windowWidth, 960, maxW); // 宽，绝不超出屏幕
        int h = XuMath.clampInt(settings.windowHeight, 600, maxH); // 高，绝不超出屏幕
        setSize(w, h); // 尺寸
        setLocationRelativeTo(null); // 居中
        setFont(XuTheme.font(12, false)); // 字体
        renderTimer.setRepeats(false); // 只触发一次
        buildUi(); // 构建界面
        applyTheme(); // 应用主题
        bindKeys(); // 绑定快捷键
        refreshAll(); // 刷新控件
        if (initialFile != null && new File(initialFile).isFile()) { // 启动文件
            openPath(initialFile); // 打开
            tabs.setSelectedIndex(1); // 打开照片后直接落到“快速”页
        }
        addWindowListener(new WindowAdapter() { // 窗口监听
            @Override
            public void windowClosing(WindowEvent e) { // 关闭
                settings.windowWidth = getWidth(); // 记宽
                settings.windowHeight = getHeight(); // 记高
                settings.save(); // 保存
            }
        });
    }

    /**
     * 内部：常见图片扩展名。
     */
    private static boolean isImage(String fileName) { // 扩展名
        String lower = fileName.toLowerCase(); // 小写
        return lower.endsWith(".jpg") || lower.endsWith(".jpeg") || lower.endsWith(".png") // 常用
                || lower.endsWith(".bmp") || lower.endsWith(".tif") || lower.endsWith(".tiff") // 常用
                || lower.endsWith(".gif") || lower.endsWith(".ico") || lower.endsWith(".webp") // 其它
                || lower.endsWith(".arw") || lower.endsWith(".nef") || lower.endsWith(".dng") // RAW
                || lower.endsWith(".cr2") || lower.endsWith(".cr3") || lower.endsWith(".raf") // RAW
                || lower.endsWith(".orf") || lower.endsWith(".rw2") || lower.endsWith(".pef"); // RAW
    }    private final Timer renderTimer = new Timer(110, e -> renderNow()); // 渲染防抖

    /**
     * 构建全部界面。
     */
    private void buildUi() { // 构建
        setJMenuBar(buildMenuBar()); // 菜单栏
        JPanel root = new JPanel(new BorderLayout()); // 根容器
        root.setBackground(XuTheme.back()); // 背景
        setContentPane(root); // 设为内容
        root.add(buildToolbar(), BorderLayout.NORTH); // 工具栏
        // 左侧 10 页签
        leftPanel = new JPanel(new BorderLayout()); // 左容器
        leftPanel.setPreferredSize(new Dimension(400, 600)); // 宽
        leftPanel.setBorder(BorderFactory.createEmptyBorder(4, 4, 4, 4)); // 内边距
        tabs = new JTabbedPane(JTabbedPane.LEFT, JTabbedPane.WRAP_TAB_LAYOUT); // 页签竖排在左，十项刚好
        tabs.setUI(new javax.swing.plaf.basic.BasicTabbedPaneUI()); // 基础 UI 才吃自定义配色
        tabs.setFont(XuTheme.font(12, false)); // 小字
        tabs.addTab("导入", page(buildImportPage())); // 导入
        tabs.addTab("快速", page(buildQuickPage())); // 快速
        tabs.addTab("胶片", page(buildFilmPage())); // 胶片
        tabs.addTab("明暗", page(buildTonePage())); // 明暗
        tabs.addTab("颜色", page(buildColorPage())); // 颜色
        tabs.addTab("细节", page(buildDetailPage())); // 细节
        tabs.addTab("特效", page(buildEffectsPage())); // 特效
        tabs.addTab("几何", page(buildGeometryPage())); // 几何
        tabs.addTab("视觉", page(buildCvPage())); // 视觉
        tabs.addTab("预设", page(buildPresetPage())); // 预设
        leftPanel.add(tabs, BorderLayout.CENTER); // 加入左侧
        // 中央查看器 + 胶片条
        centerPanel = new JPanel(new BorderLayout()); // 中容器
        centerPanel.putClientProperty("xu.dark", Boolean.TRUE); // 标记深色
        centerPanel.setBackground(XuTheme.viewerBack()); // 深底
        viewer = new XuWidgets.Viewer(); // 查看器
        viewer.setPickedListener(this::onPickWhiteBalance); // 吸管
        filmstrip = new XuWidgets.Filmstrip(); // 胶片条
        filmstrip.setOnSelect(i -> {
            if (i >= 0 && i < files.size()) {
                openIndex(i);
            }
        }); // 切换
        centerPanel.add(viewer, BorderLayout.CENTER); // 查看器
        centerPanel.add(filmstrip, BorderLayout.SOUTH); // 胶片条
        // 右侧直方图/曲线/信息
        rightPanel = new JPanel(new BorderLayout()); // 右容器
        rightPanel.setPreferredSize(new Dimension(310, 600)); // 宽
        rightPanel.setBorder(BorderFactory.createEmptyBorder(6, 6, 6, 6)); // 内边距
        JPanel graphs = new JPanel(); // 图表容器
        graphs.setLayout(new BoxLayout(graphs, BoxLayout.Y_AXIS)); // 纵向
        histogram = new XuWidgets.HistogramPanel(); // 直方图
        histogram.putClientProperty("xu.dark", Boolean.TRUE); // 深色自绘
        histogram.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        histogram.setMaximumSize(new Dimension(308, 130)); // 最大尺寸
        JPanel channelBar = new JPanel(new GridLayout(1, 4, 4, 0)); // 通道按钮行
        channelBar.setOpaque(false); // 透明
        channelBar.setMaximumSize(new Dimension(308, 30)); // 高度
        String[] channels = {"RGB", "R", "G", "B"}; // 四个通道
        for (int i = 0; i < 4; i++) { // 逐个
            final int ch = i; // 捕获
            JButton b = new JButton(channels[i]); // 按钮
            b.setUI(new javax.swing.plaf.basic.BasicButtonUI()); // 基础 UI
            b.setBackground(new Color(48, 62, 82)); // 蓝灰
            b.setForeground(Color.WHITE); // 白字
            b.setFont(XuTheme.font(11, false)); // 小字
            b.setFocusPainted(false); // 去焦点
            b.addActionListener(e -> curveEditor.setChannel(ch)); // 切换通道
            channelBar.add(b); // 加入
        }
        curveEditor = new XuWidgets.CurveEditor(); // 曲线
        curveEditor.putClientProperty("xu.dark", Boolean.TRUE); // 深色自绘
        curveEditor.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        curveEditor.setMaximumSize(new Dimension(308, 220)); // 最大尺寸
        curveEditor.setChanged(() -> {
            beforeChange();
            scheduleRender();
        }); // 曲线变化
        graphs.add(histogram); // 加直方图
        graphs.add(Box.createVerticalStrut(4)); // 间隔
        graphs.add(channelBar); // 加通道按钮
        graphs.add(Box.createVerticalStrut(4)); // 间隔
        graphs.add(curveEditor); // 加曲线
        infoArea = new JTextArea("未打开图片"); // 信息
        infoArea.setEditable(false); // 只读
        infoArea.setOpaque(false); // 透明
        infoArea.setLineWrap(true); // 换行
        infoArea.setWrapStyleWord(true); // 按词
        infoArea.setFont(XuTheme.font(12, false)); // 字体
        infoArea.setForeground(XuTheme.text()); // 文字色
        infoArea.setBorder(BorderFactory.createEmptyBorder(8, 4, 4, 4)); // 内边距
        rightPanel.add(graphs, BorderLayout.NORTH); // 图表在上
        rightPanel.add(infoArea, BorderLayout.CENTER); // 信息占中
        // 状态栏
        JPanel status = new JPanel(new BorderLayout()); // 状态栏
        status.setBackground(new Color(20, 24, 32)); // 深底
        messageLabel = new JLabel("就绪"); // 提示
        messageLabel.setForeground(new Color(200, 210, 225)); // 浅字
        messageLabel.setBorder(BorderFactory.createEmptyBorder(2, 8, 2, 8)); // 内边距
        metricsLabel = new JLabel("", SwingConstants.RIGHT); // 指标
        metricsLabel.setForeground(new Color(160, 180, 205)); // 浅蓝
        metricsLabel.setBorder(BorderFactory.createEmptyBorder(2, 8, 2, 8)); // 内边距
        status.add(messageLabel, BorderLayout.WEST); // 左
        status.add(metricsLabel, BorderLayout.EAST); // 右
        JPanel columns = new JPanel(null); // 三栏用绝对布局，宽度最稳
        columns.setOpaque(true); // 有底
        columns.setBackground(XuTheme.back()); // 背景
        leftPanel.setMinimumSize(new Dimension(400, 600)); // 左栏最小宽
        leftPanel.setMaximumSize(new Dimension(400, Integer.MAX_VALUE)); // 左栏最大宽
        rightPanel.setMinimumSize(new Dimension(310, 600)); // 右栏最小宽
        rightPanel.setMaximumSize(new Dimension(310, Integer.MAX_VALUE)); // 右栏最大宽
        columns.add(leftPanel); // 左栏
        columns.add(centerPanel); // 中栏
        columns.add(rightPanel); // 右栏
        columns.addComponentListener(new java.awt.event.ComponentAdapter() { // 尺寸变化时重排
            @Override
            public void componentResized(java.awt.event.ComponentEvent e) { // 变宽变高
                int cw = columns.getWidth(); // 总宽
                int chh = columns.getHeight(); // 总高
                int lw = 400; // 左宽
                int rw = 310; // 右宽
                leftPanel.setBounds(0, 0, lw, chh); // 左栏
                rightPanel.setBounds(Math.max(lw, cw - rw), 0, rw, chh); // 右栏
                centerPanel.setBounds(lw, 0, Math.max(1, cw - lw - rw), chh); // 中栏
            }
        });
        root.add(columns, BorderLayout.CENTER); // 三栏占中央
        root.add(status, BorderLayout.SOUTH); // 状态栏
        enableDragDrop(root); // 根容器拖放
        enableDragDrop(leftPanel); // 左栏拖放
        enableDragDrop(rightPanel); // 右栏拖放
        enableDragDrop(centerPanel); // 中栏拖放
        enableDragDrop(tabs); // 页签拖放
        enableDragDrop(viewer); // 查看器拖放
        enableDragDrop(filmstrip); // 胶片条拖放
        enableDragDrop(histogram); // 直方图拖放
        enableDragDrop(curveEditor); // 曲线拖放
        refresh.add(() -> curveEditor.setCurves(params.curve, curveEditor.getChannel())); // 曲线刷新
    }

    // ---------------------------------------------------------------------
    // 界面构建
    // ---------------------------------------------------------------------

    /**
     * 菜单栏。
     */
    private JMenuBar buildMenuBar() { // 菜单
        JMenuBar bar = new JMenuBar() { // 菜单栏
            @Override
            protected void paintComponent(java.awt.Graphics g) { // 自绘深底
                g.setColor(new Color(26, 32, 42)); // 深色
                g.fillRect(0, 0, getWidth(), getHeight()); // 填满
            }
        };
        bar.setUI(new javax.swing.plaf.basic.BasicMenuBarUI()); // 基础 UI 才吃自定义配色
        bar.setOpaque(true); // 不透明
        bar.setBackground(new Color(26, 32, 42)); // 深底
        bar.setBorder(BorderFactory.createEmptyBorder()); // 去边
        JMenu file = menu(bar, "文件"); // 文件
        menuItem(file, "打开图片…(Ctrl+O)", this::openFileDialog); // 打开
        menuItem(file, "打开文件夹…", this::openFolderDialog); // 文件夹
        menuItem(file, "从剪贴板粘贴", this::pasteClipboard); // 粘贴
        file.addSeparator(); // 分隔
        menuItem(file, "保存(Ctrl+S)", () -> saveImage(false)); // 保存
        menuItem(file, "另存为…", () -> saveImage(true)); // 另存
        menuItem(file, "导出…(Ctrl+E)", this::quickExport); // 导出
        menuItem(file, "批处理…(Ctrl+B)", this::showBatch); // 批量
        file.addSeparator(); // 分隔
        menuItem(file, "退出", () -> dispose()); // 退出
        JMenu edit = menu(bar, "编辑"); // 编辑
        menuItem(edit, "撤销(Ctrl+Z)", this::undo); // 撤销
        menuItem(edit, "重做(Ctrl+Y)", this::redo); // 重做
        menuItem(edit, "复制设置(Ctrl+Alt+C)", this::copySettings); // 复制
        menuItem(edit, "粘贴设置(Ctrl+Alt+V)", this::pasteSettings); // 粘贴
        menuItem(edit, "重置全部", this::resetAll); // 重置
        JMenu view = menu(bar, "视图"); // 视图
        menuItem(view, "适应窗口(Ctrl+0)", () -> viewer.fit()); // 适应
        menuItem(view, "100%(Ctrl+1)", () -> viewer.actualSize()); // 100%
        menuItem(view, "前后对比(\\)", this::toggleCompare); // 对比
        menuItem(view, "全屏(F11)", this::toggleFullscreen); // 全屏
        JMenu tools = menu(bar, "工具"); // 工具
        menuItem(tools, "自动白平衡", this::autoWhiteBalance); // 自动 WB
        menuItem(tools, "自动曝光", this::autoExposure); // 自动曝光
        menuItem(tools, "人脸定位(F)", this::detectFace); // 人脸
        menuItem(tools, "首选项…(Ctrl+,)", this::showSettings); // 设置
        JMenu help = menu(bar, "帮助"); // 帮助
        menuItem(help, "快捷键", this::showShortcuts); // 快捷键
        menuItem(help, "关于", () -> XuDialogs.showAbout(this)); // 关于
        return bar; // 返回
    }

    /**
     * 内部：建菜单。
     */
    private JMenu menu(JMenuBar bar, String text) { // 菜单
        JMenu m = new JMenu(text); // 新菜单
        m.setUI(new javax.swing.plaf.basic.BasicMenuUI()); // 基础 UI
        m.setBackground(new Color(28, 34, 46)); // 深底
        m.setForeground(new Color(220, 228, 240)); // 浅字
        bar.add(m); // 加入
        return m; // 返回
    }

    /**
     * 内部：建菜单项。
     */
    private void menuItem(JMenu menu, String text, Runnable action) { // 菜单项
        JMenuItem item = new JMenuItem(text); // 新项
        item.setUI(new javax.swing.plaf.basic.BasicMenuItemUI()); // 基础 UI
        item.setBackground(new Color(28, 34, 46)); // 深底
        item.setForeground(new Color(220, 228, 240)); // 浅字
        item.addActionListener(e -> action.run()); // 绑定
        menu.add(item); // 加入
    }

    /**
     * 顶部工具栏。
     */
    private JToolBar buildToolbar() { // 工具栏
        JToolBar bar = new JToolBar(); // 工具栏
        bar.setFloatable(false); // 不浮动
        bar.setBackground(new Color(30, 36, 46)); // 深底
        bar.setBorder(BorderFactory.createEmptyBorder(3, 4, 3, 4)); // 内边距
        bar.add(toolButton("打开", this::openFileDialog)); // 打开
        bar.add(toolButton("保存", () -> saveImage(false))); // 保存
        bar.add(toolButton("导出", this::quickExport)); // 导出
        bar.add(toolButton("批处理", this::showBatch)); // 批处理
        bar.addSeparator(); // 分隔
        bar.add(toolButton("撤销", this::undo)); // 撤销
        bar.add(toolButton("重做", this::redo)); // 重做
        bar.addSeparator(); // 分隔
        bar.add(toolButton("对比", this::toggleCompare)); // 对比
        bar.add(toolButton("适应", () -> viewer.fit())); // 适应
        bar.add(toolButton("100%", () -> viewer.actualSize())); // 100%
        bar.add(toolButton("吸管", this::togglePick)); // 吸管
        bar.add(toolButton("人脸", this::detectFace)); // 人脸
        bar.addSeparator(); // 分隔
        JLabel themeLabel = new JLabel("主题 "); // 主题标签
        themeLabel.setForeground(new Color(220, 228, 240)); // 浅字
        bar.add(themeLabel); // 加入
        themeCombo = new JComboBox<>(XuTheme.NAMES); // 主题下拉
        themeCombo.setSelectedIndex(XuMath.clampInt(settings.theme, 0, 7)); // 初值
        themeCombo.setMaximumSize(new Dimension(150, 28)); // 宽度
        themeCombo.addActionListener(e -> { // 切换
            settings.theme = themeCombo.getSelectedIndex(); // 记设置
            XuTheme.index = settings.theme; // 更新主题
            settings.save(); // 保存
            applyTheme(); // 应用
        });
        bar.add(themeCombo); // 加入
        bar.add(Box.createHorizontalGlue()); // 弹性
        bar.add(toolButton("关于", () -> XuDialogs.showAbout(this))); // 关于
        return bar; // 返回
    }

    /**
     * 内部：建工具栏按钮。
     */
    private JButton toolButton(String text, Runnable action) { // 工具按钮
        JButton b = new JButton(text); // 新按钮
        b.setUI(new javax.swing.plaf.basic.BasicButtonUI()); // 基础 UI 才吃自定义配色
        b.setFocusPainted(false); // 去焦点
        b.setOpaque(true); // 不透明
        b.setContentAreaFilled(true); // 填充背景
        b.setBackground(new Color(48, 62, 82)); // 蓝灰
        b.setForeground(Color.WHITE); // 白字
        b.setFont(XuTheme.font(12, false)); // 字体
        b.setMargin(new java.awt.Insets(2, 8, 2, 8)); // 内边距
        b.addActionListener(e -> action.run()); // 绑定
        return b; // 返回
    }

    /**
     * 内部：把参数页包进滚动面板。
     */
    private JScrollPane page(JPanel content) { // 包页
        JScrollPane scroll = new JScrollPane(content); // 滚动
        scroll.setBorder(BorderFactory.createEmptyBorder()); // 无边框
        scroll.getVerticalScrollBar().setUnitIncrement(18); // 滚动步长
        scroll.getViewport().setBackground(XuTheme.panel()); // 视口底色
        return scroll; // 返回
    }

    /**
     * 内部：新建纵向参数页。
     */
    private JPanel host() { // 参数页
        JPanel p = new JPanel(); // 容器
        p.setLayout(new BoxLayout(p, BoxLayout.Y_AXIS)); // 纵向
        p.setOpaque(true); // 有底
        p.setBackground(XuTheme.panel()); // 面板色
        p.setBorder(BorderFactory.createEmptyBorder(2, 2, 12, 2)); // 内边距
        enableDragDrop(p); // 页内也能接收拖放
        return p; // 返回
    }

    /**
     * 内部：加分组标题。
     */
    private void header(JPanel host, String text) { // 标题
        JLabel l = new JLabel(text); // 标签
        l.setFont(XuTheme.font(13, true)); // 粗体
        l.setForeground(XuTheme.accent()); // 强调色
        l.putClientProperty("xu.accent", Boolean.TRUE); // 标记强调
        l.setMaximumSize(new Dimension(310, 30)); // 尺寸
        l.setPreferredSize(new Dimension(310, 30)); // 尺寸
        l.setBorder(BorderFactory.createEmptyBorder(8, 2, 2, 2)); // 内边距
        l.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(l); // 加入
    }

    /**
     * 内部：加滑块并登记刷新。
     */
    private void slider(JPanel host, String title, double min, double max, double step, int decimals, DoubleSupplier get, DoubleConsumer set) { // 滑块
        XuWidgets.SliderRow row = new XuWidgets.SliderRow(title, min, max, step, get.getAsDouble(), decimals, v -> { // 生成
            beforeChange(); // 记撤销
            set.accept(v); // 写参数
            scheduleRender(); // 安排渲染
        });
        row.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(row); // 加入
        refresh.add(() -> row.setValue(get.getAsDouble())); // 登记刷新
    }

    /**
     * 内部：加开关并登记刷新。
     */
    private void check(JPanel host, String title, BooleanSupplier get, Consumer<Boolean> set) { // 开关
        XuWidgets.CheckRow row = new XuWidgets.CheckRow(title, get.getAsBoolean(), v -> { // 生成
            beforeChange(); // 记撤销
            set.accept(v); // 写参数
            scheduleRender(); // 渲染
        });
        row.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(row); // 加入
        refresh.add(() -> row.setValue(get.getAsBoolean())); // 登记刷新
    }

    /**
     * 内部：加下拉并登记刷新。
     */
    private void combo(JPanel host, String title, String[] items, IntSupplier get, IntConsumer set) { // 下拉
        XuWidgets.ComboRow row = new XuWidgets.ComboRow(title, items, get.getAsInt(), v -> { // 生成
            beforeChange(); // 记撤销
            set.accept(v); // 写参数
            scheduleRender(); // 渲染
        });
        row.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(row); // 加入
        refresh.add(() -> row.setIndex(get.getAsInt())); // 登记刷新
    }

    /**
     * 内部：加普通按钮。
     */
    private void actionButton(JPanel host, String text, Runnable action) { // 按钮
        JButton b = new JButton(text); // 新按钮
        b.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        b.setUI(new javax.swing.plaf.basic.BasicButtonUI()); // 基础 UI 才吃自定义配色
        b.setMaximumSize(new Dimension(310, 32)); // 最大尺寸
        b.setPreferredSize(new Dimension(310, 32)); // 首选尺寸
        b.setOpaque(true); // 不透明
        b.setContentAreaFilled(true); // 填充背景
        b.setBackground(new Color(48, 62, 82)); // 蓝灰
        b.setForeground(Color.WHITE); // 白字
        b.setFocusPainted(false); // 去焦点
        b.setFont(XuTheme.font(12, false)); // 字体
        b.addActionListener(e -> action.run()); // 绑定
        host.add(b); // 加入
        host.add(Box.createVerticalStrut(2)); // 间隔
    }

    /**
     * 内部：加提示标签。
     */
    private void hint(JPanel host, String text, int height) { // 提示
        JLabel l = new JLabel("<html>" + text + "</html>"); // 支持换行
        l.setForeground(new Color(150, 170, 190)); // 灰蓝
        l.setFont(XuTheme.font(11, false)); // 小字
        l.setMaximumSize(new Dimension(308, height)); // 尺寸
        l.setPreferredSize(new Dimension(308, height)); // 尺寸
        l.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(l); // 加入
    }

    /**
     * 导入页。
     */
    private JPanel buildImportPage() { // 导入
        JPanel host = host(); // 页
        header(host, "文件与导入"); // 标题
        actionButton(host, "打开图片…", this::openFileDialog); // 打开
        actionButton(host, "打开文件夹…", this::openFolderDialog); // 文件夹
        actionButton(host, "从剪贴板粘贴", this::pasteClipboard); // 剪贴板
        header(host, "最近文件"); // 标题
        recentList = new JList<>(new DefaultListModel<>()); // 最近
        recentList.setSelectionMode(ListSelectionModel.SINGLE_SELECTION); // 单选
        recentList.addMouseListener(new java.awt.event.MouseAdapter() { // 双击
            @Override
            public void mouseClicked(java.awt.event.MouseEvent e) { // 点击
                if (e.getClickCount() == 2 && recentList.getSelectedValue() != null) { // 双击
                    openPath(recentList.getSelectedValue()); // 打开
                }
            }
        });
        JScrollPane recentScroll = new JScrollPane(recentList); // 滚动
        recentScroll.setMaximumSize(new Dimension(310, 190)); // 尺寸
        recentScroll.setPreferredSize(new Dimension(310, 190)); // 尺寸
        recentScroll.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(recentScroll); // 加入
        for (String r : settings.recent) { // 填最近
            ((DefaultListModel<String>) recentList.getModel()).addElement(r); // 加入
        }
        header(host, "当前图片信息"); // 标题
        JTextArea info = new JTextArea("尚未打开图片"); // 信息
        info.setEditable(false); // 只读
        info.setOpaque(false); // 透明
        info.setForeground(XuTheme.text()); // 文字
        info.setMaximumSize(new Dimension(310, 120)); // 尺寸
        info.setPreferredSize(new Dimension(310, 120)); // 尺寸
        info.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(info); // 加入
        refresh.add(() -> { // 刷新
            if (source == null) { // 无图
                info.setText("尚未打开图片"); // 提示
            } else { // 有图
                String name = files.isEmpty() ? "" : new File(files.get(Math.max(0, index))).getName(); // 文件名
                info.setText("文件：" + name + "\n尺寸：" + source.width + " × " + source.height
                        + "\n格式：ARGB32\n索引：" + (index + 1) + " / " + files.size()); // 信息
            }
        });
        return host; // 返回
    }

    /**
     * 快速页。
     */
    private JPanel buildQuickPage() { // 快速
        JPanel host = host(); // 页
        header(host, "一键工具"); // 标题
        actionButton(host, "自动白平衡（灰世界）", this::autoWhiteBalance); // 自动 WB
        actionButton(host, "自动曝光（中位亮度）", this::autoExposure); // 自动曝光
        actionButton(host, "重置全部参数", this::resetAll); // 重置
        header(host, "基础影调"); // 标题
        slider(host, "曝光 EV", -5, 5, 0.01, 2, () -> params.exposure, v -> params.exposure = v); // 曝光
        slider(host, "对比度", -100, 100, 1, 0, () -> params.contrast, v -> params.contrast = v); // 对比
        slider(host, "高光", -100, 100, 1, 0, () -> params.highlights, v -> params.highlights = v); // 高光
        slider(host, "阴影", -100, 100, 1, 0, () -> params.shadows, v -> params.shadows = v); // 阴影
        slider(host, "白色色阶", -100, 100, 1, 0, () -> params.whites, v -> params.whites = v); // 白阶
        slider(host, "黑色色阶", -100, 100, 1, 0, () -> params.blacks, v -> params.blacks = v); // 黑阶
        slider(host, "亮度", -100, 100, 1, 0, () -> params.brightness, v -> params.brightness = v); // 亮度
        slider(host, "伽马", 0.1, 3.0, 0.01, 2, () -> params.gamma, v -> params.gamma = v); // 伽马
        header(host, "颜色与细节"); // 标题
        slider(host, "饱和度", -100, 100, 1, 0, () -> params.saturation, v -> params.saturation = v); // 饱和
        slider(host, "自然饱和度", -100, 100, 1, 0, () -> params.vibrance, v -> params.vibrance = v); // 自然饱和
        slider(host, "清晰度", -100, 100, 1, 0, () -> params.clarity, v -> params.clarity = v); // 清晰度
        slider(host, "锐化", 0, 200, 1, 0, () -> params.sharpenAmount, v -> params.sharpenAmount = v); // 锐化
        slider(host, "亮度降噪", 0, 100, 1, 0, () -> params.denoiseLuma, v -> params.denoiseLuma = v); // 降噪
        check(host, "启用暗角", () -> params.vignetteEnabled, v -> params.vignetteEnabled = v); // 暗角开关
        slider(host, "暗角强度", -100, 100, 1, 0, () -> params.vignetteAmount, v -> params.vignetteAmount = v); // 强度
        return host; // 返回
    }

    /**
     * 胶片页。
     */
    private JPanel buildFilmPage() { // 胶片
        JPanel host = host(); // 页
        header(host, "胶片与相纸"); // 标题
        List<XuFilm.FilmProfile> films = XuFilm.films(); // 胶片表
        String[] filmNames = new String[films.size()]; // 名称
        for (int i = 0; i < films.size(); i++) { // 遍历
            filmNames[i] = films.get(i).nameZh; // 取中文名
        }
        combo(host, "胶片", filmNames, () -> { // 胶片下拉
            for (int i = 0; i < films.size(); i++) { // 找当前
                if (films.get(i).id.equals(params.filmStock)) { // 命中
                    return i; // 返回
                }
            }
            return 0; // 默认
        }, i -> {
            if (i >= 0) {
                params.filmStock = films.get(i).id;
            }
        }); // 写入
        List<XuFilm.PrintProfile> prints = XuFilm.prints(); // 相纸表
        String[] printNames = new String[prints.size()]; // 名称
        for (int i = 0; i < prints.size(); i++) { // 遍历
            printNames[i] = prints.get(i).nameZh; // 取中文名
        }
        combo(host, "相纸", printNames, () -> { // 相纸下拉
            for (int i = 0; i < prints.size(); i++) { // 找当前
                if (prints.get(i).id.equals(params.printStock)) { // 命中
                    return i; // 返回
                }
            }
            return 0; // 默认
        }, i -> {
            if (i >= 0) {
                params.printStock = prints.get(i).id;
            }
        }); // 写入
        slider(host, "胶片强度", 0, 1, 0.01, 2, () -> params.filmStrength, v -> params.filmStrength = v); // 强度
        slider(host, "胶片曝光", -3, 3, 0.01, 2, () -> params.filmExposure, v -> params.filmExposure = v); // 胶片曝光
        slider(host, "放大曝光", -3, 3, 0.01, 2, () -> params.printExposure, v -> params.printExposure = v); // 放大曝光
        slider(host, "黄滤镜", -100, 100, 1, 0, () -> params.printY, v -> params.printY = v); // 黄
        slider(host, "洋红滤镜", -100, 100, 1, 0, () -> params.printM, v -> params.printM = v); // 洋红
        slider(host, "预闪", 0, 100, 1, 0, () -> params.preflash, v -> params.preflash = v); // 预闪
        check(host, "自动测光", () -> params.autoExposure, v -> params.autoExposure = v); // 自动测光
        check(host, "扩展动态范围 EDR", () -> params.edrEnabled, v -> params.edrEnabled = v); // EDR
        header(host, "颗粒"); // 标题
        check(host, "启用颗粒", () -> params.grainEnabled, v -> params.grainEnabled = v); // 颗粒开关
        slider(host, "颗粒强度", 0, 100, 1, 0, () -> params.grainAmount, v -> params.grainAmount = v); // 强度
        slider(host, "颗粒大小", 0.5, 4, 0.1, 1, () -> params.grainSize, v -> params.grainSize = v); // 大小
        slider(host, "颗粒粗糙度", 0, 100, 1, 0, () -> params.grainRoughness, v -> params.grainRoughness = v); // 粗糙
        slider(host, "彩色颗粒", 0, 100, 1, 0, () -> params.grainColor, v -> params.grainColor = v); // 彩色
        header(host, "空间效果"); // 标题
        check(host, "光晕 Halation", () -> params.halationEnabled, v -> params.halationEnabled = v); // 光晕开关
        slider(host, "光晕强度", 0, 100, 1, 0, () -> params.halationAmount, v -> params.halationAmount = v); // 强度
        slider(host, "光晕范围", 0.2, 3, 0.05, 2, () -> params.halationScale, v -> params.halationScale = v); // 范围
        slider(host, "高光保护", 0, 10, 0.1, 1, () -> params.halationProtect, v -> params.halationProtect = v); // 保护
        check(host, "眩光 Glare", () -> params.glareEnabled, v -> params.glareEnabled = v); // 眩光开关
        slider(host, "眩光强度", 0, 100, 1, 0, () -> params.glareAmount, v -> params.glareAmount = v); // 强度
        slider(host, "眩光阈值", 0, 100, 1, 0, () -> params.glareThreshold, v -> params.glareThreshold = v); // 阈值
        check(host, "柔光镜 Diffusion", () -> params.diffusionEnabled, v -> params.diffusionEnabled = v); // 柔光镜
        combo(host, "柔光类型", new String[]{"黑柔", "白柔", "珠光"}, () -> params.diffusionType, v -> params.diffusionType = v); // 类型
        slider(host, "柔光强度", 0, 100, 1, 0, () -> params.diffusionStrength, v -> params.diffusionStrength = v); // 强度
        check(host, "对比遮罩", () -> params.contrastMaskEnabled, v -> params.contrastMaskEnabled = v); // 遮罩
        slider(host, "高光扩展", -100, 100, 1, 0, () -> params.contrastMaskHighlights, v -> params.contrastMaskHighlights = v); // 高光
        slider(host, "阴影压缩", -100, 100, 1, 0, () -> params.contrastMaskShadows, v -> params.contrastMaskShadows = v); // 阴影
        check(host, "场景宽容度", () -> params.sceneLatitudeEnabled, v -> params.sceneLatitudeEnabled = v); // 宽容度
        slider(host, "高光容纳", 0, 4, 0.1, 1, () -> params.sceneHighRoom, v -> params.sceneHighRoom = v); // 高光
        slider(host, "阴影容纳", 0, 4, 0.1, 1, () -> params.sceneShadowRoom, v -> params.sceneShadowRoom = v); // 阴影
        slider(host, "过渡柔和", 1, 6, 0.1, 1, () -> params.sceneRolloff, v -> params.sceneRolloff = v); // 过渡
        slider(host, "镜头柔化", 0, 100, 1, 0, () -> params.lensBlur, v -> params.lensBlur = v); // 镜头
        return host; // 返回
    }

    /**
     * 明暗页：曲线 + 黑白场。
     */
    private JPanel buildTonePage() { // 明暗
        JPanel host = host(); // 页
        header(host, "曲线"); // 标题
        check(host, "启用曲线", () -> params.curve.enabled, v -> params.curve.enabled = v); // 开关
        actionButton(host, "曲线复位为线性", () -> {
            beforeChange();
            params.curve.reset();
            refreshAll();
            scheduleRender();
        }); // 复位
        hint(host, "在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。", 52); // 提示
        header(host, "黑白场与伽马"); // 标题
        slider(host, "输入黑场", 0, 0.5, 0.001, 3, () -> params.blackPoint, v -> params.blackPoint = v); // 黑场
        slider(host, "输入白场", 0.5, 1, 0.001, 3, () -> params.whitePoint, v -> params.whitePoint = v); // 白场
        slider(host, "伽马", 0.1, 3.0, 0.01, 2, () -> params.gamma, v -> params.gamma = v); // 伽马
        slider(host, "白色色阶", -100, 100, 1, 0, () -> params.whites, v -> params.whites = v); // 白阶
        slider(host, "黑色色阶", -100, 100, 1, 0, () -> params.blacks, v -> params.blacks = v); // 黑阶
        return host; // 返回
    }

    /**
     * 颜色页。
     */
    private JPanel buildColorPage() { // 颜色
        JPanel host = host(); // 页
        header(host, "白平衡"); // 标题
        check(host, "启用白平衡", () -> params.wbEnabled, v -> params.wbEnabled = v); // 开关
        slider(host, "色温 K", 2000, 12000, 10, 0, () -> params.temperature, v -> params.temperature = v); // 色温
        slider(host, "色调", -100, 100, 1, 0, () -> params.tint, v -> params.tint = v); // 色调
        slider(host, "红微调", -100, 100, 1, 0, () -> params.wbShiftR, v -> params.wbShiftR = v); // 红
        slider(host, "绿微调", -100, 100, 1, 0, () -> params.wbShiftG, v -> params.wbShiftG = v); // 绿
        slider(host, "蓝微调", -100, 100, 1, 0, () -> params.wbShiftB, v -> params.wbShiftB = v); // 蓝
        actionButton(host, "灰世界自动白平衡", this::autoWhiteBalance); // 自动
        header(host, "全局颜色"); // 标题
        slider(host, "饱和度", -100, 100, 1, 0, () -> params.saturation, v -> params.saturation = v); // 饱和
        slider(host, "自然饱和度", -100, 100, 1, 0, () -> params.vibrance, v -> params.vibrance = v); // 自然饱和
        slider(host, "色相偏移", -180, 180, 1, 0, () -> params.hueShift, v -> params.hueShift = v); // 色相
        header(host, "HSL 八色区"); // 标题
        String[] bandNames = {"红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"}; // 色区名
        for (int i = 0; i < 8; i++) { // 八区
            final int band = i; // 捕获
            header(host, bandNames[i] + "色区"); // 小区标题
            slider(host, "  色相", -100, 100, 1, 0, () -> params.hsl[band].hue, v -> params.hsl[band].hue = v); // 色相
            slider(host, "  饱和", -100, 100, 1, 0, () -> params.hsl[band].saturation, v -> params.hsl[band].saturation = v); // 饱和
            slider(host, "  明度", -100, 100, 1, 0, () -> params.hsl[band].luminance, v -> params.hsl[band].luminance = v); // 明度
        }
        header(host, "三色调平衡"); // 标题
        String[] rgb = {"红", "绿", "蓝"}; // 三通道
        for (int i = 0; i < 3; i++) { // 三通道
            final int ch = i; // 捕获
            slider(host, "阴影 " + rgb[i], -100, 100, 1, 0, () -> params.colorBalanceShadow[ch], v -> params.colorBalanceShadow[ch] = v); // 阴影
            slider(host, "中间调 " + rgb[i], -100, 100, 1, 0, () -> params.colorBalanceMid[ch], v -> params.colorBalanceMid[ch] = v); // 中间调
            slider(host, "高光 " + rgb[i], -100, 100, 1, 0, () -> params.colorBalanceHigh[ch], v -> params.colorBalanceHigh[ch] = v); // 高光
        }
        header(host, "分离色调"); // 标题
        check(host, "启用分离色调", () -> params.splitToneEnabled, v -> params.splitToneEnabled = v); // 开关
        slider(host, "阴影色相", 0, 360, 1, 0, () -> params.splitShadowHue, v -> params.splitShadowHue = v); // 色相
        slider(host, "阴影饱和", 0, 100, 1, 0, () -> params.splitShadowSat, v -> params.splitShadowSat = v); // 饱和
        slider(host, "高光色相", 0, 360, 1, 0, () -> params.splitHighlightHue, v -> params.splitHighlightHue = v); // 色相
        slider(host, "高光饱和", 0, 100, 1, 0, () -> params.splitHighlightSat, v -> params.splitHighlightSat = v); // 饱和
        slider(host, "平衡", -100, 100, 1, 0, () -> params.splitBalance, v -> params.splitBalance = v); // 平衡
        return host; // 返回
    }

    /**
     * 细节页。
     */
    private JPanel buildDetailPage() { // 细节
        JPanel host = host(); // 页
        header(host, "局部对比与锐化"); // 标题
        slider(host, "清晰度", -100, 100, 1, 0, () -> params.clarity, v -> params.clarity = v); // 清晰度
        slider(host, "纹理", -100, 100, 1, 0, () -> params.texture, v -> params.texture = v); // 纹理
        slider(host, "去雾", -100, 100, 1, 0, () -> params.dehaze, v -> params.dehaze = v); // 去雾
        slider(host, "锐化强度", 0, 200, 1, 0, () -> params.sharpenAmount, v -> params.sharpenAmount = v); // 强度
        slider(host, "锐化半径", 0.3, 10, 0.1, 1, () -> params.sharpenRadius, v -> params.sharpenRadius = v); // 半径
        slider(host, "锐化阈值", 0, 100, 1, 0, () -> params.sharpenThreshold, v -> params.sharpenThreshold = v); // 阈值
        header(host, "降噪"); // 标题
        slider(host, "亮度降噪", 0, 100, 1, 0, () -> params.denoiseLuma, v -> params.denoiseLuma = v); // 亮度
        slider(host, "色彩降噪", 0, 100, 1, 0, () -> params.denoiseChroma, v -> params.denoiseChroma = v); // 色彩
        return host; // 返回
    }

    /**
     * 特效页 + 水印。
     */
    private JPanel buildEffectsPage() { // 特效
        JPanel host = host(); // 页
        header(host, "内置特效"); // 标题
        combo(host, "特效", new String[]{"无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"},
                () -> params.effectType, v -> params.effectType = v); // 特效类型
        slider(host, "强度", 0, 100, 1, 0, () -> params.effectAmount, v -> params.effectAmount = v); // 强度
        slider(host, "半径/长度", 0, 64, 0.1, 1, () -> params.effectRadius, v -> params.effectRadius = v); // 半径
        slider(host, "角度", -180, 180, 1, 0, () -> params.effectAngle, v -> params.effectAngle = v); // 角度
        slider(host, "色调分离级数", 2, 32, 1, 0, () -> params.posterizeLevels, v -> params.posterizeLevels = (int) v); // 级数
        slider(host, "二值化阈值", 0, 255, 1, 0, () -> params.thresholdValue, v -> params.thresholdValue = (int) v); // 阈值
        check(host, "自适应阈值", () -> params.thresholdAdaptive, v -> params.thresholdAdaptive = v); // 自适应
        check(host, "Sobel 叠加到彩图", () -> params.sobelOverlay, v -> params.sobelOverlay = v); // 叠加
        slider(host, "像素块大小", 2, 128, 1, 0, () -> params.pixelSize, v -> params.pixelSize = v); // 像素块
        slider(host, "柔光阈值", 0, 100, 1, 0, () -> params.softGlowThreshold, v -> params.softGlowThreshold = v); // 柔光阈值
        actionButton(host, "选择双色调暗部颜色", () -> pickColor(true)); // 暗部色
        actionButton(host, "选择双色调亮部颜色", () -> pickColor(false)); // 亮部色
        header(host, "水印"); // 标题
        check(host, "启用水印", () -> params.wmEnabled, v -> params.wmEnabled = v); // 开关
        JLabel textLabel = new JLabel("水印文字"); // 标签
        textLabel.setForeground(XuTheme.text()); // 文字
        textLabel.setMaximumSize(new Dimension(310, 20)); // 尺寸
        textLabel.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(textLabel); // 加入
        JTextField wmText = new JTextField(params.wmText); // 文字框
        wmText.setMaximumSize(new Dimension(310, 28)); // 尺寸
        wmText.setPreferredSize(new Dimension(310, 28)); // 尺寸
        wmText.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        wmText.getDocument().addDocumentListener(new DocumentListener() { // 实时同步
            private void changed() { // 变化
                if (applying) { // 程序设值
                    return; // 忽略
                }
                beforeChange(); // 记撤销
                params.wmText = wmText.getText(); // 写参数
                scheduleRender(); // 渲染
            }

            @Override
            public void insertUpdate(DocumentEvent e) {
                changed();
            } // 插入

            @Override
            public void removeUpdate(DocumentEvent e) {
                changed();
            } // 删除

            @Override
            public void changedUpdate(DocumentEvent e) {
                changed();
            } // 属性
        });
        host.add(wmText); // 加入
        refresh.add(() -> {
            if (!wmText.getText().equals(params.wmText)) {
                wmText.setText(params.wmText);
            }
        }); // 刷新
        combo(host, "位置", new String[]{"左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下"}, () -> params.wmPosition, v -> params.wmPosition = v); // 位置
        slider(host, "字号%短边", 1, 20, 0.1, 1, () -> params.wmSize, v -> params.wmSize = v); // 字号
        slider(host, "不透明度", 0, 100, 1, 0, () -> params.wmOpacity, v -> params.wmOpacity = v); // 透明度
        slider(host, "旋转角度", -90, 90, 1, 0, () -> params.wmRotation, v -> params.wmRotation = v); // 旋转
        slider(host, "边距%", 0, 20, 0.1, 1, () -> params.wmMargin, v -> params.wmMargin = v); // 边距
        check(host, "平铺", () -> params.wmTile, v -> params.wmTile = v); // 平铺
        slider(host, "图片水印宽度%", 1, 100, 1, 0, () -> params.wmImageScale, v -> params.wmImageScale = v); // 图片宽度
        actionButton(host, "选择图片水印…", this::chooseWatermarkImage); // 图片
        actionButton(host, "选择水印颜色", this::chooseWatermarkColor); // 颜色
        return host; // 返回
    }

    /**
     * 几何页。
     */
    private JPanel buildGeometryPage() { // 几何
        JPanel host = host(); // 页
        header(host, "旋转与翻转"); // 标题
        actionButton(host, "向左旋转 90°", () -> {
            beforeChange();
            params.quarterTurns = (params.quarterTurns + 3) % 4;
            refreshAll();
            scheduleRender();
        }); // 左转
        actionButton(host, "向右旋转 90°", () -> {
            beforeChange();
            params.quarterTurns = (params.quarterTurns + 1) % 4;
            refreshAll();
            scheduleRender();
        }); // 右转
        slider(host, "任意角度校正", -45, 45, 0.1, 1, () -> params.straighten, v -> params.straighten = v); // 校正
        check(host, "水平翻转", () -> params.flipH, v -> params.flipH = v); // 水平
        check(host, "垂直翻转", () -> params.flipV, v -> params.flipV = v); // 垂直
        header(host, "裁剪（归一化坐标）"); // 标题
        check(host, "启用裁剪", () -> params.cropEnabled, v -> params.cropEnabled = v); // 裁剪
        slider(host, "左边界", 0, 0.99, 0.001, 3, () -> params.cropX, v -> params.cropX = v); // 左
        slider(host, "上边界", 0, 0.99, 0.001, 3, () -> params.cropY, v -> params.cropY = v); // 上
        slider(host, "宽度", 0.01, 1, 0.001, 3, () -> params.cropW, v -> params.cropW = v); // 宽
        slider(host, "高度", 0.01, 1, 0.001, 3, () -> params.cropH, v -> params.cropH = v); // 高
        header(host, "缩放与色彩空间"); // 标题
        check(host, "启用输出缩放", () -> params.resizeEnabled, v -> params.resizeEnabled = v); // 缩放
        slider(host, "目标宽度", 0, 8000, 1, 0, () -> params.resizeWidth, v -> params.resizeWidth = (int) v); // 宽
        slider(host, "目标高度", 0, 8000, 1, 0, () -> params.resizeHeight, v -> params.resizeHeight = (int) v); // 高
        check(host, "保持宽高比", () -> params.resizeKeepAspect, v -> params.resizeKeepAspect = v); // 比例
        String[] spaces = {"sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"}; // 空间
        combo(host, "输出色彩空间", spaces, () -> { // 下拉
            for (int i = 0; i < spaces.length; i++) { // 找当前
                if (spaces[i].equalsIgnoreCase(params.colorSpace)) { // 命中
                    return i; // 返回
                }
            }
            return 0; // 默认
        }, v -> params.colorSpace = spaces[XuMath.clampInt(v, 0, spaces.length - 1)]); // 写入
        return host; // 返回
    }

    /**
     * 视觉工具页。
     */
    private JPanel buildCvPage() { // 视觉
        JPanel host = host(); // 页
        header(host, "计算机视觉工具"); // 标题
        check(host, "启用 CV 工具链", () -> params.cvEnabled, v -> params.cvEnabled = v); // 开关
        check(host, "先灰度化", () -> params.cvUseGray, v -> params.cvUseGray = v); // 灰度
        slider(host, "灰度权重 R", 0, 10, 1, 0, () -> params.grayWeightR, v -> params.grayWeightR = (int) v); // 红
        slider(host, "灰度权重 G", 0, 10, 1, 0, () -> params.grayWeightG, v -> params.grayWeightG = (int) v); // 绿
        slider(host, "灰度权重 B", 0, 10, 1, 0, () -> params.grayWeightB, v -> params.grayWeightB = (int) v); // 蓝
        slider(host, "均值滤波半径", 0, 20, 1, 0, () -> params.meanRadius, v -> params.meanRadius = (int) v); // 均值
        slider(host, "CV 伽马", 0.1, 3, 0.01, 2, () -> params.cvGamma, v -> params.cvGamma = v); // 伽马
        combo(host, "函数变换", new String[]{"对数变换", "反色", "分段线性拉伸", "色调分离", "伪彩色"}, () -> params.cvToneFunction, v -> params.cvToneFunction = v); // 函数
        slider(host, "函数参数", 0, 100, 1, 0, () -> params.cvToneParam, v -> params.cvToneParam = (int) v); // 参数
        check(host, "人脸定位", () -> params.faceDetectEnabled, v -> params.faceDetectEnabled = v); // 人脸
        check(host, "人脸区域柔化提亮", () -> params.faceEnhance, v -> params.faceEnhance = v); // 增强
        actionButton(host, "立即检测人脸", this::detectFace); // 检测
        header(host, "说明"); // 标题
        hint(host, "人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。", 52); // 说明
        return host; // 返回
    }

    /**
     * 预设页。
     */
    private JPanel buildPresetPage() { // 预设
        JPanel host = host(); // 页
        header(host, "预设"); // 标题
        presetList = new JList<>(new DefaultListModel<>()); // 预设列表
        presetList.setSelectionMode(ListSelectionModel.SINGLE_SELECTION); // 单选
        JScrollPane scroll = new JScrollPane(presetList); // 滚动
        scroll.setMaximumSize(new Dimension(310, 210)); // 尺寸
        scroll.setPreferredSize(new Dimension(310, 210)); // 尺寸
        scroll.setAlignmentX(LEFT_ALIGNMENT); // 左对齐
        host.add(scroll); // 加入
        actionButton(host, "套用所选预设", () -> { // 套用
            if (presetList.getSelectedValue() != null) { // 有选中
                applyPresetByName(presetList.getSelectedValue()); // 套用
            }
        });
        actionButton(host, "保存当前为预设…", this::savePresetDialog); // 保存
        actionButton(host, "删除所选预设", this::deletePreset); // 删除
        actionButton(host, "导入预设文件…", this::importPreset); // 导入
        actionButton(host, "导出所选预设…", this::exportPreset); // 导出
        header(host, "编辑"); // 标题
        actionButton(host, "复制设置", this::copySettings); // 复制
        actionButton(host, "粘贴设置", this::pasteSettings); // 粘贴
        actionButton(host, "重置全部", this::resetAll); // 重置
        refreshPresetList(); // 填充
        return host; // 返回
    }

    /**
     * 应用主题。
     */
    private void applyTheme() { // 主题
        XuTheme.index = XuMath.clampInt(settings.theme, 0, 7); // 主题索引
        getContentPane().setBackground(XuTheme.back()); // 窗口背景
        XuTheme.applyTo(leftPanel); // 左侧
        XuTheme.applyTo(rightPanel); // 右侧
        XuTheme.applyTo(getJMenuBar()); // 菜单
        if (tabs != null) { // 页签
            tabs.setBackground(XuTheme.panel()); // 底
            tabs.setForeground(XuTheme.text()); // 字
            for (int i = 0; i < tabs.getTabCount(); i++) { // 每个页签
                tabs.setBackgroundAt(i, XuTheme.panel()); // 底
                tabs.setForegroundAt(i, XuTheme.text()); // 字
            }
        }
        histogram.setBackground(XuTheme.graphBack()); // 直方图底
        curveEditor.setBackground(XuTheme.graphBack()); // 曲线底
        infoArea.setForeground(XuTheme.text()); // 信息文字
        histogram.repaint(); // 重绘
        curveEditor.repaint(); // 重绘
        repaint(); // 重绘窗口
    }

    // ---------------------------------------------------------------------
    // 主题与设置
    // ---------------------------------------------------------------------

    /**
     * 弹出打开文件对话框。
     */
    private void openFileDialog() { // 打开文件
        JFileChooser chooser = new JFileChooser(); // 文件框
        chooser.setMultiSelectionEnabled(true); // 多选
        chooser.setFileFilter(new FileNameExtensionFilter("图片与 RAW", "jpg", "jpeg", "png", "bmp", "tif", "tiff", "gif", "ico", "webp",
                "arw", "nef", "dng", "cr2", "cr3", "raf", "orf", "rw2", "pef")); // 过滤
        if (chooser.showOpenDialog(this) == JFileChooser.APPROVE_OPTION) { // 确认
            List<File> list = new ArrayList<>(); // 文件列表
            for (File f : chooser.getSelectedFiles()) { // 逐个
                list.add(f); // 加入
            }
            openFiles(list); // 打开
        }
    }

    // ---------------------------------------------------------------------
    // 文件操作
    // ---------------------------------------------------------------------

    /**
     * 打开文件夹里所有图片。
     */
    private void openFolderDialog() { // 打开文件夹
        JFileChooser chooser = new JFileChooser(); // 文件框
        chooser.setFileSelectionMode(JFileChooser.DIRECTORIES_ONLY); // 只选目录
        if (chooser.showOpenDialog(this) == JFileChooser.APPROVE_OPTION) { // 确认
            File[] kids = chooser.getSelectedFile().listFiles(); // 子文件
            List<File> list = new ArrayList<>(); // 图片列表
            if (kids != null) { // 有文件
                for (File f : kids) { // 逐个
                    if (f.isFile() && isImage(f.getName())) { // 是图片
                        list.add(f); // 加入
                    }
                }
            }
            openFiles(list); // 打开
        }
    }

    /**
     * 打开一组文件。
     */
    private void openFiles(List<File> list) { // 打开多个
        for (File f : list) { // 逐个
            if (f.isFile() && isImage(f.getName())) { // 有效图片
                String path = f.getAbsolutePath(); // 路径
                if (!files.contains(path)) { // 去重
                    files.add(path); // 加入
                }
                addRecent(path); // 记最近
            }
        }
        refreshFilmstrip(); // 刷新胶片条
        if (!files.isEmpty() && source == null) { // 首次
            openIndex(0); // 打开第一张
        }
    }

    /**
     * 打开指定路径（加入列表）。
     */
    private void openPath(String path) { // 打开路径
        if (!files.contains(path)) { // 不在列表
            files.add(path); // 加入
            addRecent(path); // 记最近
        }
        openIndex(files.indexOf(path)); // 打开
    }

    /**
     * 打开列表中的第 index 张。
     */
    private void openIndex(int i) { // 打开索引
        if (i < 0 || i >= files.size()) { // 越界
            return; // 结束
        }
        try {
            setStatus("正在读取 " + new File(files.get(i)).getName() + " …"); // 状态
            XuBitmap src = XuBitmap.fromFile(files.get(i)); // 读取
            source = src; // 原图
            previewSource = src.fitPreview(settings.previewEdge); // 预览
            index = i; // 索引
            viewer.setImage(previewSource, previewSource); // 显示
            SwingUtilities.invokeLater(viewer::fit); // 等布局完成后再适应窗口
            setStatus("已打开 " + new File(files.get(i)).getName() + "（" + src.width + "×" + src.height + "）"); // 状态
            refreshFilmstrip(); // 胶片条
            refreshAll(); // 面板
            histogram.setData(XuImageOps.histogram(previewSource)); // 直方图
            updateInfo(); // 信息
            scheduleRender(); // 渲染
            XuLog.info("打开图片：" + files.get(i)); // 日志
        } catch (Exception ex) {
            XuLog.error("打开失败：" + files.get(i), ex); // 日志
            JOptionPane.showMessageDialog(this, "打开失败：" + ex.getMessage()
                    + "\n\n提示：若为 RAW 文件，程序会尝试提取内嵌 JPEG 预览；失败则请先导出为 DNG/TIFF。", "打开失败", JOptionPane.WARNING_MESSAGE); // 提示
        }
    }

    /**
     * 从剪贴板读取图片。
     */
    private void pasteClipboard() { // 粘贴
        try {
            Toolkit toolkit = Toolkit.getDefaultToolkit(); // 工具包
            if (!toolkit.getSystemClipboard().isDataFlavorAvailable(DataFlavor.imageFlavor)) { // 没有图片
                JOptionPane.showMessageDialog(this, "剪贴板里没有图片。", "粘贴", JOptionPane.INFORMATION_MESSAGE); // 提示
                return; // 结束
            }
            Image img = (Image) toolkit.getSystemClipboard().getData(DataFlavor.imageFlavor); // 取图
            BufferedImage bi = new BufferedImage(img.getWidth(null), img.getHeight(null), BufferedImage.TYPE_INT_ARGB); // 画布
            java.awt.Graphics2D g = bi.createGraphics(); // 画笔
            g.drawImage(img, 0, 0, null); // 画上去
            g.dispose(); // 收笔
            source = XuBitmap.fromBufferedImage(bi); // 容器
            previewSource = source.fitPreview(settings.previewEdge); // 预览
            files.add("clipboard.png"); // 占位名
            index = files.size() - 1; // 索引
            viewer.setImage(previewSource, previewSource); // 显示
            SwingUtilities.invokeLater(viewer::fit); // 等布局完成后再适应
            refreshFilmstrip(); // 胶片条
            refreshAll(); // 刷新
            histogram.setData(XuImageOps.histogram(previewSource)); // 直方图
            updateInfo(); // 信息
            scheduleRender(); // 渲染
        } catch (Exception ex) {
            XuLog.error("粘贴失败", ex); // 日志
            JOptionPane.showMessageDialog(this, "粘贴失败：" + ex.getMessage(), "粘贴", JOptionPane.WARNING_MESSAGE); // 提示
        }
    }

    /**
     * 加入最近文件。
     */
    private void addRecent(String path) { // 最近
        settings.recent.remove(path); // 去重
        settings.recent.add(0, path); // 插到最前
        while (settings.recent.size() > 12) { // 限制
            settings.recent.remove(settings.recent.size() - 1); // 删尾
        }
        settings.save(); // 保存
        if (recentList != null) { // UI 存在
            DefaultListModel<String> model = (DefaultListModel<String>) recentList.getModel(); // 模型
            model.clear(); // 清空
            for (String r : settings.recent) { // 填入
                model.addElement(r); // 加入
            }
        }
    }

    /**
     * 刷新胶片条缩略图。
     */
    private void refreshFilmstrip() { // 胶片条
        while (thumbs.size() < files.size()) { // 补齐
            try {
                XuBitmap bmp = XuBitmap.fromFile(files.get(thumbs.size())); // 读取
                thumbs.add(bmp.fitPreview(140)); // 缩略
            } catch (Exception ex) {
                thumbs.add(new XuBitmap(10, 10)); // 失败占位
            }
        }
        while (thumbs.size() > files.size()) { // 多余
            thumbs.remove(thumbs.size() - 1); // 删尾
        }
        filmstrip.setItems(thumbs, files, index); // 更新
    }

    /**
     * 更新右侧信息。
     */
    private void updateInfo() { // 信息
        if (source == null) { // 无图
            if (infoArea != null) {
                infoArea.setText("未打开图片");
            } // 提示
            return; // 结束
        }
        int avg = XuImageOps.averageColor(previewSource); // 平均色
        XuFilm.FilmProfile film = XuFilm.findFilm(params.filmStock); // 胶片
        XuFilm.PrintProfile paper = XuFilm.findPrint(params.printStock); // 相纸
        String name = files.isEmpty() ? "" : new File(files.get(Math.max(0, index))).getName(); // 文件名
        if (infoArea != null) { // 有界面
            infoArea.setText("文件：" + name + "\n"
                    + "尺寸：" + source.width + " × " + source.height + "\n"
                    + "预览：" + previewSource.width + " × " + previewSource.height + "\n"
                    + "平均色：R" + ((avg >> 16) & 0xFF) + " G" + ((avg >> 8) & 0xFF) + " B" + (avg & 0xFF) + "\n"
                    + "胶片：" + (film != null ? film.nameZh : "无") + "\n"
                    + "相纸：" + (paper != null ? paper.nameZh : "无") + "\n"
                    + "人脸：" + (faceRect == null ? "未检测" : faceRect.x + "," + faceRect.y + " " + faceRect.width + "×" + faceRect.height)); // 信息
        }
    }

    /**
     * 改动前调用：按 500ms 合并规则压入撤销栈。
     */
    private void beforeChange() { // 改动前
        if (applying) { // 程序化应用
            return; // 忽略
        }
        long now = System.currentTimeMillis(); // 当前时间
        if (now - lastUndo > 500) { // 合并窗口
            undo.add(params.clone()); // 入栈
            while (undo.size() > Math.max(5, settings.undoLevels)) { // 限制层数
                undo.remove(0); // 删最旧
            }
            redo.clear(); // 新改动清空重做
            lastUndo = now; // 记录时间
        }
    }

    /**
     * 撤销。
     */
    private void undo() { // 撤销
        if (undo.isEmpty()) { // 空
            setStatus("没有可撤销的操作"); // 提示
            return; // 结束
        }
        redo.add(params.clone()); // 当前进重做
        XuParams p = undo.remove(undo.size() - 1); // 取上一个
        applyParams(p); // 应用
        lastUndo = 0; // 允许立即入栈
        setStatus("已撤销"); // 状态
    }

    // ---------------------------------------------------------------------
    // 参数、撤销、渲染
    // ---------------------------------------------------------------------

    /**
     * 重做。
     */
    private void redo() { // 重做
        if (redo.isEmpty()) { // 空
            setStatus("没有可重做的操作"); // 提示
            return; // 结束
        }
        undo.add(params.clone()); // 当前进撤销
        XuParams p = redo.remove(redo.size() - 1); // 取重做
        applyParams(p); // 应用
        lastUndo = 0; // 允许立即入栈
        setStatus("已重做"); // 状态
    }

    /**
     * 应用一整份参数（不记录撤销）。
     */
    private void applyParams(XuParams p) { // 应用参数
        params = p.clone(); // 深拷贝
        refreshAll(); // 刷新控件
        scheduleRender(); // 渲染
        updateInfo(); // 信息
    }

    /**
     * 刷新所有控件显示值。
     */
    private void refreshAll() { // 刷新全部
        applying = true; // 抑制回调
        for (Runnable r : refresh) { // 逐个
            r.run(); // 执行
        }
        applying = false; // 恢复
    }

    /**
     * 重置全部参数。
     */
    private void resetAll() { // 重置
        beforeChange(); // 记撤销
        params.reset(); // 默认
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        updateInfo(); // 信息
        setStatus("已重置全部参数"); // 状态
    }

    /**
     * 安排渲染（防抖 110ms）。
     */
    private void scheduleRender() { // 安排
        renderTimer.restart(); // 重新计时
    }

    /**
     * 真正渲染预览。
     */
    private void renderNow() { // 渲染
        renderTimer.stop(); // 停止计时
        if (previewSource == null) { // 无图
            return; // 结束
        }
        final int generation = ++renderGeneration; // 代号
        final XuParams snapshot = params.clone(); // 快照
        final XuBitmap src = previewSource; // 预览源
        setStatus("正在渲染预览…"); // 状态
        new SwingWorker<Object[], Void>() { // 后台渲染
            @Override
            protected Object[] doInBackground() { // 后台
                long t0 = System.currentTimeMillis(); // 计时
                XuEngine.RenderResult r = XuEngine.renderPipeline(src, snapshot); // 渲染
                long t1 = System.currentTimeMillis(); // 停止
                return new Object[]{r.image, r.face, t1 - t0}; // 返回
            }

            @Override
            protected void done() { // 完成
                if (generation != renderGeneration) { // 过期
                    return; // 丢弃
                }
                try {
                    Object[] r = get(); // 取结果
                    XuBitmap img = (XuBitmap) r[0]; // 图
                    faceRect = (java.awt.Rectangle) r[1]; // 人脸
                    long ms = (Long) r[2]; // 耗时
                    viewer.setImage(img, previewSource); // 显示
                    histogram.setData(XuImageOps.histogram(img)); // 直方图
                    metricsLabel.setText("尺寸 " + img.width + "×" + img.height + " · 缩放 " + Math.round(viewer.getZoom() * 100)
                            + "% · 渲染 " + ms + " ms · 线程 " + Runtime.getRuntime().availableProcessors()); // 指标
                    setStatus("预览完成"); // 状态
                } catch (Exception ex) {
                    XuLog.error("预览渲染失败", ex); // 日志
                    setStatus("预览失败：" + ex.getMessage()); // 状态
                }
            }
        }.execute(); // 启动
    }

    /**
     * 设置状态提示。
     */
    private void setStatus(String text) { // 状态
        if (messageLabel != null) { // 有界面
            messageLabel.setText(text); // 更新
        }
    }

    /**
     * 保存（false=覆盖当前，true=另存为）。
     */
    private void saveImage(boolean saveAs) { // 保存
        if (source == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "保存", JOptionPane.INFORMATION_MESSAGE); // 提示
            return; // 结束
        }
        String path; // 目标路径
        if (saveAs || index < 0 || "clipboard.png".equals(files.get(index))) { // 另存
            JFileChooser chooser = new JFileChooser(); // 文件框
            chooser.setFileFilter(new FileNameExtensionFilter("图片", "jpg", "png", "bmp", "tif")); // 过滤
            if (chooser.showSaveDialog(this) != JFileChooser.APPROVE_OPTION) { // 取消
                return; // 结束
            }
            path = chooser.getSelectedFile().getAbsolutePath(); // 路径
        } else { // 同目录
            File f = new File(files.get(index)); // 原文件
            String base = f.getName(); // 文件名
            int dot = base.lastIndexOf('.'); // 点
            if (dot > 0) {
                base = base.substring(0, dot);
            } // 去扩展名
            path = new File(f.getParentFile(), base + "_xu.jpg").getAbsolutePath(); // 新路径
        }
        try {
            setStatus("正在保存…"); // 状态
            XuParams snapshot = params.clone(); // 快照
            XuBitmap full = XuEngine.renderPipeline(source, snapshot).image; // 全尺寸
            String lower = path.toLowerCase(); // 小写
            if (lower.endsWith(".tif") || lower.endsWith(".tiff")) { // TIFF
                XuEngine.saveTiff16(full, path); // 16 位
            } else { // 其它
                String ext = lower.substring(lower.lastIndexOf('.') + 1); // 扩展名
                full.save(path, ext, snapshot.exportQuality); // 保存
            }
            setStatus("已保存 " + path); // 状态
            XuLog.info("保存图片：" + path); // 日志
        } catch (Exception ex) {
            XuLog.error("保存失败：" + path, ex); // 日志
            JOptionPane.showMessageDialog(this, "保存失败：" + ex.getMessage(), "保存", JOptionPane.WARNING_MESSAGE); // 提示
        }
    }

    /**
     * 导出对话框 → 全尺寸渲染 → 保存（含 LUT）。
     */
    private void quickExport() { // 导出
        if (source == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "导出", JOptionPane.INFORMATION_MESSAGE); // 提示
            return; // 结束
        }
        String dir = settings.exportDir == null || settings.exportDir.trim().isEmpty()
                ? System.getProperty("user.home") + File.separator + "Pictures" : settings.exportDir; // 默认目录
        XuDialogs.ExportOptions opt = XuDialogs.showExport(this,
                files.isEmpty() ? "image.jpg" : files.get(Math.max(0, index)), params, dir); // 对话框
        if (opt == null) { // 取消
            return; // 结束
        }
        try {
            setStatus("正在全尺寸渲染…"); // 状态
            XuParams snapshot = params.clone(); // 快照
            if (opt.resize) { // 应用尺寸
                snapshot.resizeEnabled = true;
                snapshot.resizeWidth = opt.width;
                snapshot.resizeHeight = opt.height;
                snapshot.resizeKeepAspect = opt.keepAspect; // 写入
            }
            XuBitmap full = XuEngine.renderPipeline(source, snapshot).image; // 渲染
            if (opt.sixteenBit) { // 16 位
                XuEngine.saveTiff16(full, opt.path); // 手写 TIFF
            } else { // 常规
                full.save(opt.path, opt.format, opt.quality); // 保存
            }
            File parent = new File(opt.path).getParentFile(); // 目录
            if (parent != null) {
                settings.exportDir = parent.getAbsolutePath();
                settings.save();
            } // 记住目录
            if (opt.exportLut) { // LUT
                String[] error = new String[1]; // 错误容器
                if (XuEngine.exportCubeLut(snapshot, opt.lutPath, 33, error)) { // 成功
                    setStatus("已导出图片与 LUT"); // 状态
                } else { // 失败
                    JOptionPane.showMessageDialog(this, "LUT 导出失败：" + error[0], "导出", JOptionPane.WARNING_MESSAGE); // 提示
                }
            } else { // 只导图
                setStatus("已导出 " + opt.path); // 状态
            }
            XuLog.info("导出：" + opt.path + (opt.exportLut ? "；LUT：" + opt.lutPath : "")); // 日志
            JOptionPane.showMessageDialog(this, "导出完成：\n" + opt.path + (opt.exportLut ? "\nLUT：" + opt.lutPath : ""), "导出", JOptionPane.INFORMATION_MESSAGE); // 提示
        } catch (Exception ex) {
            XuLog.error("导出失败", ex); // 日志
            JOptionPane.showMessageDialog(this, "导出失败：" + ex.getMessage(), "导出", JOptionPane.WARNING_MESSAGE); // 提示
        }
    }

    // ---------------------------------------------------------------------
    // 导出与批处理
    // ---------------------------------------------------------------------

    /**
     * 打开批量对话框。
     */
    private void showBatch() { // 批量
        String dir = settings.exportDir == null || settings.exportDir.trim().isEmpty()
                ? System.getProperty("user.home") + File.separator + "Pictures" : settings.exportDir; // 默认目录
        XuDialogs.showBatch(this, params, dir); // 打开
    }

    /**
     * 灰世界自动白平衡：把三通道增益折算成 shift。
     */
    private void autoWhiteBalance() { // 自动 WB
        if (previewSource == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "自动白平衡", JOptionPane.INFORMATION_MESSAGE); // 提示
            return; // 结束
        }
        double[] gain = XuImageOps.estimateGrayWorld(previewSource); // 估计
        beforeChange(); // 撤销
        params.wbEnabled = true; // 打开
        params.wbShiftR = XuMath.clamp(Math.log(gain[0]) * 100.0, -100, 100); // 红
        params.wbShiftG = XuMath.clamp(Math.log(gain[1]) * 100.0, -100, 100); // 绿
        params.wbShiftB = XuMath.clamp(Math.log(gain[2]) * 100.0, -100, 100); // 蓝
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        setStatus("自动白平衡：增益 R" + String.format(Locale.ROOT, "%.2f", gain[0]) + " G" + String.format(Locale.ROOT, "%.2f", gain[1])
                + " B" + String.format(Locale.ROOT, "%.2f", gain[2])); // 状态
    }

    /**
     * 自动曝光：按中位亮度给 EV。
     */
    private void autoExposure() { // 自动曝光
        if (previewSource == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "自动曝光", JOptionPane.INFORMATION_MESSAGE); // 提示
            return; // 结束
        }
        double ev = XuImageOps.estimateAutoExposureEv(previewSource); // 估计
        beforeChange(); // 撤销
        params.exposure = XuMath.clamp(params.exposure + ev, -5, 5); // 叠加
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        setStatus("自动曝光：" + String.format(Locale.ROOT, "%.2f", ev) + " EV"); // 状态
    }

    // ---------------------------------------------------------------------
    // 工具
    // ---------------------------------------------------------------------

    /**
     * 吸管取白平衡。
     */
    private void onPickWhiteBalance(double ux, double uy, Color color) { // 吸管
        if (color.getRed() + color.getGreen() + color.getBlue() < 30) { // 太暗
            setStatus("取样过暗，换一个中性区域"); // 提示
            return; // 结束
        }
        double target = (color.getRed() + color.getGreen() + color.getBlue()) / 3.0; // 目标灰
        beforeChange(); // 撤销
        params.wbEnabled = true; // 打开
        params.wbShiftR = XuMath.clamp(Math.log(Math.max(1.0, target) / Math.max(1.0, color.getRed())) * 100, -100, 100); // 红
        params.wbShiftG = XuMath.clamp(Math.log(Math.max(1.0, target) / Math.max(1.0, color.getGreen())) * 100, -100, 100); // 绿
        params.wbShiftB = XuMath.clamp(Math.log(Math.max(1.0, target) / Math.max(1.0, color.getBlue())) * 100, -100, 100); // 蓝
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        setStatus("吸管白平衡：取样 RGB(" + color.getRed() + "," + color.getGreen() + "," + color.getBlue() + ")"); // 状态
    }

    /**
     * 人脸定位并显示区域。
     */
    private void detectFace() { // 人脸
        if (previewSource == null) { // 无图
            JOptionPane.showMessageDialog(this, "请先打开图片。", "人脸定位", JOptionPane.INFORMATION_MESSAGE); // 提示
            return; // 结束
        }
        java.awt.Rectangle rect = XuEngine.detectLargestFace(previewSource); // 检测
        faceRect = rect; // 记录
        updateInfo(); // 信息
        setStatus(rect == null ? "未检测到可信人脸区域" : "人脸区域：" + rect); // 状态
        JOptionPane.showMessageDialog(this, rect == null ? "未检测到可信人脸。\n可尝试先提高对比度或换一张人像。"
                : "检测到人脸区域：\n" + rect, "人脸定位", JOptionPane.INFORMATION_MESSAGE); // 提示
    }

    /**
     * 前后对比开关。
     */
    private void toggleCompare() { // 对比
        viewer.setCompare(!viewer.isCompare()); // 切换
        setStatus(viewer.isCompare() ? "对比模式：左原图 / 右效果" : "普通模式"); // 状态
    }

    /**
     * 吸管模式开关。
     */
    private void togglePick() { // 吸管开关
        viewer.setPickMode(!viewer.isPickMode()); // 切换
        setStatus(viewer.isPickMode() ? "吸管模式：点击画面中性灰区域" : "普通模式"); // 状态
    }

    /**
     * 全屏切换。
     */
    private void toggleFullscreen() { // 全屏
        GraphicsDevice device = GraphicsEnvironment.getLocalGraphicsEnvironment().getDefaultScreenDevice(); // 屏幕
        if (!fullscreen) { // 进入
            dispose(); // 释放装饰
            setUndecorated(true); // 无边框
            setVisible(true); // 显示
            device.setFullScreenWindow(this); // 全屏
            fullscreen = true; // 标记
        } else { // 退出
            device.setFullScreenWindow(null); // 取消全屏
            dispose(); // 释放
            setUndecorated(false); // 恢复边框
            setVisible(true); // 显示
            fullscreen = false; // 标记
        }
    }

    /**
     * 复制设置。
     */
    private void copySettings() { // 复制设置
        clipboardParams = params.clone(); // 拷贝
        setStatus("已复制当前设置"); // 状态
    }

    /**
     * 粘贴设置。
     */
    private void pasteSettings() { // 粘贴设置
        if (clipboardParams == null) { // 空
            setStatus("剪贴板里没有设置"); // 提示
            return; // 结束
        }
        beforeChange(); // 撤销
        params.copyFrom(clipboardParams); // 应用
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        setStatus("已粘贴设置"); // 状态
    }

    /**
     * 弹出首选项。
     */
    private void showSettings() { // 首选项
        XuDialogs.showSettings(this, settings, () -> { // 打开
            applyTheme(); // 应用主题
            if (source != null) { // 有图
                previewSource = source.fitPreview(settings.previewEdge); // 重建预览
                viewer.setImage(previewSource, previewSource); // 显示
                scheduleRender(); // 渲染
            }
        });
    }

    /**
     * 选择双色调颜色（true=暗部，false=亮部）。
     */
    private void pickColor(boolean shadow) { // 选颜色
        Color initial = new Color(shadow ? params.duotoneShadow : params.duotoneHighlight, true); // 初值
        Color c = JColorChooser.showDialog(this, shadow ? "双色调暗部" : "双色调亮部", initial); // 颜色框
        if (c != null) { // 确认
            beforeChange(); // 撤销
            int argb = 0xFF000000 | (c.getRed() << 16) | (c.getGreen() << 8) | c.getBlue(); // 不透明 ARGB
            if (shadow) {
                params.duotoneShadow = argb;
            } else {
                params.duotoneHighlight = argb;
            } // 写入
            scheduleRender(); // 渲染
        }
    }

    /**
     * 选择水印图片。
     */
    private void chooseWatermarkImage() { // 图片水印
        JFileChooser chooser = new JFileChooser(); // 文件框
        chooser.setFileFilter(new FileNameExtensionFilter("图片", "png", "jpg", "jpeg", "bmp", "gif")); // 过滤
        if (chooser.showOpenDialog(this) == JFileChooser.APPROVE_OPTION) { // 确认
            beforeChange(); // 撤销
            params.wmImagePath = chooser.getSelectedFile().getAbsolutePath(); // 写入
            scheduleRender(); // 渲染
        }
    }

    /**
     * 选择水印颜色。
     */
    private void chooseWatermarkColor() { // 水印颜色
        Color initial = new Color(params.wmColor, true); // 初值
        Color c = JColorChooser.showDialog(this, "水印颜色", initial); // 颜色框
        if (c != null) { // 确认
            beforeChange(); // 撤销
            params.wmColor = 0xFF000000 | (c.getRed() << 16) | (c.getGreen() << 8) | c.getBlue(); // ARGB
            scheduleRender(); // 渲染
        }
    }

    /**
     * 刷新预设列表。
     */
    private void refreshPresetList() { // 刷新预设
        if (presetList == null) { // 防空
            return; // 结束
        }
        DefaultListModel<String> model = (DefaultListModel<String>) presetList.getModel(); // 模型
        model.clear(); // 清空
        for (String n : XuPresets.presetNames()) { // 逐个
            model.addElement(n); // 加入
        }
        if (!model.isEmpty()) { // 有项
            presetList.setSelectedIndex(0); // 选首个
        }
    }

    /**
     * 套用预设。
     */
    private void applyPresetByName(String name) { // 套用
        boolean[] found = new boolean[1]; // 找到标记
        XuParams p = XuPresets.byName(name, found); // 查
        if (!found[0]) { // 没找到
            JOptionPane.showMessageDialog(this, "找不到预设：" + name, "预设", JOptionPane.WARNING_MESSAGE); // 提示
            return; // 结束
        }
        beforeChange(); // 撤销
        p.wmEnabled = params.wmEnabled;
        p.wmText = params.wmText; // 保留水印
        params = p; // 应用
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        updateInfo(); // 信息
        setStatus("已套用预设：" + name); // 状态
    }

    // ---------------------------------------------------------------------
    // 预设
    // ---------------------------------------------------------------------

    /**
     * 保存当前为预设。
     */
    private void savePresetDialog() { // 保存预设
        String name = XuDialogs.prompt(this, "保存预设", "请输入预设名称：", "我的预设"); // 输入
        if (name == null || name.trim().isEmpty()) { // 取消
            return; // 结束
        }
        String[] error = new String[1]; // 错误
        if (XuPresets.save(name, params, error)) { // 成功
            refreshPresetList(); // 刷新
            setStatus("已保存预设：" + name); // 状态
        } else { // 失败
            JOptionPane.showMessageDialog(this, "保存失败：" + error[0], "预设", JOptionPane.WARNING_MESSAGE); // 提示
        }
    }

    /**
     * 删除所选预设。
     */
    private void deletePreset() { // 删除预设
        String name = presetList.getSelectedValue(); // 选中
        if (name == null) { // 未选
            return; // 结束
        }
        int r = JOptionPane.showConfirmDialog(this, "确定删除预设“" + name + "”？", "删除预设", JOptionPane.YES_NO_OPTION); // 确认
        if (r != JOptionPane.YES_OPTION) { // 取消
            return; // 结束
        }
        String[] error = new String[1]; // 错误
        if (XuPresets.delete(name, error)) { // 成功
            refreshPresetList(); // 刷新
            setStatus("已删除预设：" + name); // 状态
        } else { // 失败
            JOptionPane.showMessageDialog(this, error[0], "删除预设", JOptionPane.WARNING_MESSAGE); // 提示
        }
    }

    /**
     * 导入预设。
     */
    private void importPreset() { // 导入预设
        JFileChooser chooser = new JFileChooser(); // 文件框
        chooser.setFileFilter(new FileNameExtensionFilter("预设 JSON", "json")); // 过滤
        if (chooser.showOpenDialog(this) != JFileChooser.APPROVE_OPTION) { // 取消
            return; // 结束
        }
        String[] name = new String[1]; // 名称
        XuParams[] p = new XuParams[1]; // 参数
        String[] error = new String[1]; // 错误
        if (!XuPresets.importFile(chooser.getSelectedFile().getAbsolutePath(), name, p, error)) { // 失败
            JOptionPane.showMessageDialog(this, "导入失败：" + error[0], "预设", JOptionPane.WARNING_MESSAGE); // 提示
            return; // 结束
        }
        if (XuPresets.save(name[0] == null || name[0].trim().isEmpty() ? "导入预设" : name[0], p[0], error)) { // 保存
            refreshPresetList(); // 刷新
            setStatus("已导入预设：" + name[0]); // 状态
        } else { // 失败
            JOptionPane.showMessageDialog(this, "导入后保存失败：" + error[0], "预设", JOptionPane.WARNING_MESSAGE); // 提示
        }
    }

    /**
     * 导出所选预设。
     */
    private void exportPreset() { // 导出预设
        String name = presetList.getSelectedValue(); // 选中
        if (name == null) { // 未选
            return; // 结束
        }
        boolean[] found = new boolean[1]; // 找到标记
        XuParams p = XuPresets.byName(name, found); // 查
        if (!found[0]) { // 没找到
            return; // 结束
        }
        JFileChooser chooser = new JFileChooser(); // 文件框
        chooser.setSelectedFile(new File(name + ".json")); // 预选
        chooser.setFileFilter(new FileNameExtensionFilter("预设 JSON", "json")); // 过滤
        if (chooser.showSaveDialog(this) != JFileChooser.APPROVE_OPTION) { // 取消
            return; // 结束
        }
        String[] error = new String[1]; // 错误
        if (XuPresets.exportFile(name, p, chooser.getSelectedFile().getAbsolutePath(), error)) { // 成功
            setStatus("已导出预设：" + chooser.getSelectedFile().getAbsolutePath()); // 状态
        } else { // 失败
            JOptionPane.showMessageDialog(this, "导出失败：" + error[0], "预设", JOptionPane.WARNING_MESSAGE); // 提示
        }
    }

    /**
     * 显示快捷键帮助。
     */
    private void showShortcuts() { // 快捷键
        JOptionPane.showMessageDialog(this,
                "Ctrl+O 打开 / Ctrl+S 保存 / Ctrl+E 导出 / Ctrl+B 批处理\n"
                        + "Ctrl+Z 撤销 / Ctrl+Y 重做 / \\ 对比 / W 吸管 / F 人脸\n"
                        + "Ctrl+0 适应 / Ctrl+1 100% / Ctrl++ 放大 / Ctrl+- 缩小\n"
                        + "← → 上一张/下一张 / F11 全屏 / Ctrl+, 首选项", "快捷键", JOptionPane.INFORMATION_MESSAGE); // 提示
    }

    /**
     * 启用拖放。
     */
    private void enableDragDrop(JComponent component) { // 拖放
        component.setTransferHandler(new TransferHandler() { // 传输处理器
            @Override
            public boolean canImport(TransferSupport support) { // 能否接收
                return support.isDataFlavorSupported(DataFlavor.javaFileListFlavor); // 文件列表
            }

            @Override
            public boolean importData(TransferSupport support) { // 接收
                try {
                    @SuppressWarnings("unchecked") // 转型
                    List<File> list = (List<File>) support.getTransferable().getTransferData(DataFlavor.javaFileListFlavor); // 取文件
                    openFiles(list); // 打开
                    return true; // 成功
                } catch (Exception ex) {
                    XuLog.error("拖放打开失败", ex); // 日志
                    return false; // 失败
                }
            }
        });
    }

    /**
     * 绑定快捷键。
     */
    private void bindKeys() { // 快捷键
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_O, KeyEvent.CTRL_DOWN_MASK), this::openFileDialog); // 打开
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_S, KeyEvent.CTRL_DOWN_MASK), () -> saveImage(false)); // 保存
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_E, KeyEvent.CTRL_DOWN_MASK), this::quickExport); // 导出
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_B, KeyEvent.CTRL_DOWN_MASK), this::showBatch); // 批处理
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_Z, KeyEvent.CTRL_DOWN_MASK), this::undo); // 撤销
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_Y, KeyEvent.CTRL_DOWN_MASK), this::redo); // 重做
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_0, KeyEvent.CTRL_DOWN_MASK), () -> viewer.fit()); // 适应
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_1, KeyEvent.CTRL_DOWN_MASK), () -> viewer.actualSize()); // 100%
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_EQUALS, KeyEvent.CTRL_DOWN_MASK), () -> viewer.zoomAt(new Point(getWidth() / 2, getHeight() / 2), 1.2)); // 放大
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_MINUS, KeyEvent.CTRL_DOWN_MASK), () -> viewer.zoomAt(new Point(getWidth() / 2, getHeight() / 2), 1 / 1.2)); // 缩小
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_COMMA, KeyEvent.CTRL_DOWN_MASK), this::showSettings); // 首选项
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_C, KeyEvent.CTRL_DOWN_MASK | KeyEvent.ALT_DOWN_MASK), this::copySettings); // 复制设置
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_V, KeyEvent.CTRL_DOWN_MASK | KeyEvent.ALT_DOWN_MASK), this::pasteSettings); // 粘贴设置
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_F11, 0), this::toggleFullscreen); // 全屏
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_BACK_SLASH, 0), this::toggleCompare); // 对比
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_W, 0), this::togglePick); // 吸管
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_F, 0), this::detectFace); // 人脸
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_LEFT, 0), () -> {
            if (index > 0) {
                openIndex(index - 1);
            }
        }); // 上一张
        bind(KeyStroke.getKeyStroke(KeyEvent.VK_RIGHT, 0), () -> {
            if (index >= 0 && index < files.size() - 1) {
                openIndex(index + 1);
            }
        }); // 下一张
    }

    // ---------------------------------------------------------------------
    // 拖放与快捷键
    // ---------------------------------------------------------------------

    /**
     * 内部：绑定一个键。
     */
    private void bind(KeyStroke stroke, Runnable action) { // 绑定
        getRootPane().getInputMap(JComponent.WHEN_IN_FOCUSED_WINDOW).put(stroke, stroke.toString()); // 键映射
        getRootPane().getActionMap().put(stroke.toString(), new AbstractAction() { // 动作
            @Override
            public void actionPerformed(ActionEvent e) { // 触发
                if (isTextInputFocused() && isPlainKey(stroke)) { // 正在输入文字
                    return; // 不抢键
                }
                action.run(); // 执行
            }
        });
    }

    /**
     * 内部：是否正在文本输入。
     */
    private boolean isTextInputFocused() { // 文本焦点
        java.awt.Component c = getFocusOwner(); // 焦点组件
        return c instanceof JTextField || c instanceof JTextArea || c instanceof JComboBox; // 输入类
    }

    /**
     * 内部：是否不带修饰的单键。
     */
    private boolean isPlainKey(KeyStroke stroke) { // 单键判断
        return (stroke.getModifiers() & (KeyEvent.CTRL_DOWN_MASK | KeyEvent.ALT_DOWN_MASK | KeyEvent.META_DOWN_MASK)) == 0; // 无修饰
    }




}
