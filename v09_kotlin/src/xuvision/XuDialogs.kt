package xuvision // 徐某把对话框也收进同一个包，像把暗房的几块门牌一次钉齐

import java.awt.BorderLayout // 边界布局
import java.awt.Color // 颜色
import java.awt.Dialog // 对话框基类
import java.awt.FlowLayout // 流式布局
import java.awt.GridLayout // 网格布局
import java.awt.Window // 父窗口
import java.io.File // 文件
import java.nio.file.Files // 建目录
import java.nio.file.Paths // 路径
import java.util.Locale // 数字格式
import javax.swing.BorderFactory // 边框
import javax.swing.DefaultListModel // 列表模型
import javax.swing.JButton // 按钮
import javax.swing.JCheckBox // 复选框
import javax.swing.JComboBox // 下拉框
import javax.swing.JDialog // 对话框
import javax.swing.JFileChooser // 文件选择
import javax.swing.JLabel // 标签
import javax.swing.JList // 列表
import javax.swing.JOptionPane // 简单提示
import javax.swing.JPanel // 面板
import javax.swing.JProgressBar // 进度条
import javax.swing.JScrollPane // 滚动
import javax.swing.JSlider // 滑块
import javax.swing.JSpinner // 数字框
import javax.swing.JTextArea // 多行文本
import javax.swing.JTextField // 单行文本
import javax.swing.SpinnerNumberModel // 数字模型
import javax.swing.SwingWorker // 后台任务
import javax.swing.filechooser.FileNameExtensionFilter // 扩展名过滤

/**
 * XuDialogs.kt —— 用 Kotlin 重写的对话框与批处理（作者：徐某）。
 * 关于、首选项、导出、批量四扇门，布局与 Java 版逐像素对齐；
 * 设置仍写到 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json。
 */
object XuDialogs { // 纯工具对象，内部类才是窗口

    private val DARK = Color(26, 30, 38) // 对话框统一深底
    private val TEXT = Color(225, 232, 242) // 对话框浅字
    private val BUTTON = Color(58, 96, 146) // 按钮蓝

    private fun button(text: String): JButton { // 按钮工厂
        val b = JButton(text) // 新按钮
        b.ui = javax.swing.plaf.basic.BasicButtonUI() // 基础 UI 才吃自定义配色
        b.isOpaque = true // 不透明
        b.isContentAreaFilled = true // 填充背景
        b.background = BUTTON // 蓝底
        b.foreground = Color.WHITE // 白字
        b.isFocusPainted = false // 去焦点框
        return b // 返回
    } // 按钮工厂结束

    private fun label(text: String): JLabel { // 标签工厂
        val l = JLabel(text) // 新标签
        l.foreground = TEXT // 浅字
        return l // 返回
    } // 标签工厂结束

    private fun field(text: String): JTextField { // 输入框工厂
        val f = JTextField(text) // 新输入框
        f.background = Color(36, 42, 56) // 深底
        f.foreground = Color(235, 240, 250) // 浅字
        f.caretColor = Color(235, 240, 250) // 光标同色
        return f // 返回
    } // 输入框工厂结束

    private fun dialog(owner: Window?, title: String, w: Int, h: Int): JDialog { // 对话框工厂
        val d = JDialog(owner, title, Dialog.ModalityType.APPLICATION_MODAL) // 模态
        d.size = java.awt.Dimension(w, h) // 尺寸
        d.setLocationRelativeTo(owner) // 居中
        d.contentPane.background = DARK // 深底
        d.layout = null // 手排
        return d // 返回
    } // 对话框工厂结束

    /** 关于对话框：唯一公开出现作者署名的地方。 */
    fun showAbout(owner: Window?) { // 关于
        val d = dialog(owner, "关于 光影工坊 XuVision Studio（Kotlin 版）", 580, 450) // 建对话框
        val title = JLabel("光影工坊 XuVision Studio") // 主标题
        title.font = XuTheme.font(22, true) // 字号
        title.foreground = Color.WHITE // 白字
        title.setBounds(24, 18, 520, 34) // 位置
        val author = JLabel("作者：徐某") // 署名
        author.font = XuTheme.font(14, true) // 字号
        author.foreground = XuTheme.accent() // 强调色
        author.setBounds(24, 60, 520, 24) // 位置
        val body = JTextArea( // 正文
                "版本 1.0.0（Kotlin / JVM / Swing 单文件夹发布版）\n\n" + // 版本行
                        "一款参数化、非破坏性专业图像处理器：\n" + // 定位
                        "RAW 预览兜底 · 15 款胶片/7 款相纸 · 曲线 · HSL 八色区\n" + // 胶片与颜色
                        "光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印\n" + // 空间与视觉
                        "批处理 · 预设 · 8 套主题 · 33³ .cube LUT 导出\n\n" + // 工作流
                        "零第三方图像库：全部像素算法为手写实现。\n" + // 零依赖
                        "设置与预设目录：%APPDATA%\\XuMou Studio\\XuVisionStudio\n\n" + // 配置目录
                        "快捷键：Ctrl+O/S/E/B/Z/Y，\\ 对比，W 吸管，F 人脸，F11 全屏。\n\n" + // 快捷键
                        "免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。" // 免责
        ) // 正文结束
        body.isEditable = false // 只读
        body.lineWrap = true // 自动换行
        body.wrapStyleWord = true // 按词换行
        body.isOpaque = false // 透明
        body.foreground = TEXT // 浅字
        body.font = XuTheme.font(12, false) // 字体
        body.setBounds(24, 96, 530, 300) // 位置
        val ok = button("知道了") // 按钮
        ok.setBounds(430, 400, 120, 34) // 位置
        ok.addActionListener { d.dispose() } // 关闭
        d.add(title) // 加标题
        d.add(author) // 加署名
        d.add(body) // 加正文
        d.add(ok) // 加按钮
        d.rootPane.defaultButton = ok // 回车关闭
        d.isVisible = true // 显示
    } // 关于结束

    /** 首选项对话框：修改并保存设置。 */
    fun showSettings(owner: Window?, data: XuSettingsData, onApplied: (() -> Unit)?) { // 首选项
        val d = dialog(owner, "首选项", 540, 400) // 建对话框
        val l1 = label("主题") // 主题标签
        l1.setBounds(24, 26, 140, 22) // 位置
        val theme = JComboBox<String>(XuTheme.NAMES) // 主题下拉
        theme.selectedIndex = XuMath.clampInt(data.theme, 0, 7) // 初值
        theme.setBounds(170, 22, 330, 26) // 位置
        val l2 = label("预览长边") // 预览标签
        l2.setBounds(24, 66, 140, 22) // 位置
        val preview = JSpinner(SpinnerNumberModel(XuMath.clampInt(data.previewEdge, 320, 6000), 320, 6000, 10)) // 预览数字框
        preview.setBounds(170, 62, 120, 26) // 位置
        val l3 = label("线程数(0=自动)") // 线程标签
        l3.setBounds(24, 106, 140, 22) // 位置
        val threads = JSpinner(SpinnerNumberModel(XuMath.clampInt(data.threads, 0, 128), 0, 128, 1)) // 线程数字框
        threads.setBounds(170, 102, 120, 26) // 位置
        val l4 = label("撤销层数") // 撤销标签
        l4.setBounds(24, 146, 140, 22) // 位置
        val undo = JSpinner(SpinnerNumberModel(XuMath.clampInt(data.undoLevels, 10, 300), 10, 300, 1)) // 撤销数字框
        undo.setBounds(170, 142, 120, 26) // 位置
        val l5 = label("玻璃不透明度") // 玻璃标签
        l5.setBounds(24, 186, 140, 22) // 位置
        val glass = JSlider(30, 100, XuMath.clampInt(data.glassOpacity, 30, 100)) // 玻璃滑块
        glass.setBounds(170, 182, 300, 26) // 位置
        glass.isOpaque = false // 透明
        val ok = button("确定") // 确定
        ok.setBounds(390, 330, 110, 34) // 位置
        ok.addActionListener { // 点确定
            data.theme = theme.selectedIndex // 主题
            data.previewEdge = preview.value as Int // 预览
            data.threads = threads.value as Int // 线程
            data.undoLevels = undo.value as Int // 撤销
            data.glassOpacity = glass.value // 玻璃
            data.save() // 保存
            d.dispose() // 关闭
            onApplied?.invoke() // 应用回调
        } // 监听结束
        d.add(l1) // 加主题标签
        d.add(theme) // 加主题下拉
        d.add(l2) // 加预览标签
        d.add(preview) // 加预览框
        d.add(l3) // 加线程标签
        d.add(threads) // 加线程框
        d.add(l4) // 加撤销标签
        d.add(undo) // 加撤销框
        d.add(l5) // 加玻璃标签
        d.add(glass) // 加玻璃滑块
        d.add(ok) // 加确定
        d.rootPane.defaultButton = ok // 回车确定
        d.isVisible = true // 显示
    } // 首选项结束

    /** 导出选项。 */
    class ExportOptions { // 导出参数
        var path: String = "" // 输出路径
        var format: String = "jpg" // 格式
        var quality: Int = 95 // JPEG 质量
        var resize: Boolean = false // 是否缩放
        var width: Int = 0 // 目标宽
        var height: Int = 0 // 目标高
        var keepAspect: Boolean = true // 保持宽高比
        var sixteenBit: Boolean = false // 16 位 TIFF
        var exportLut: Boolean = false // 同时导出 LUT
        var lutPath: String = "" // LUT 路径
    } // ExportOptions 结束

    /** 导出对话框；取消时返回 null。 */
    fun showExport(owner: Window?, sourcePath: String?, p: XuParams, defaultDir: String?): ExportOptions? { // 导出
        val d = dialog(owner, "导出", 600, 490) // 建对话框
        var base = XuEngine.buildExportFileName(p.exportFileNamePattern, sourcePath ?: "image.jpg", p, 1) // 模板名
        if (base == null || base.trim().isEmpty()) base = "image" // 空名兜底
        val lPath = label("输出文件") // 输出标签
        lPath.setBounds(24, 4, 540, 18) // 位置
        val path = field((if (defaultDir == null) "" else defaultDir + File.separator) + base + "." + p.exportFormat) // 路径框
        path.setBounds(24, 24, 420, 26) // 位置
        val browse = button("浏览…") // 浏览按钮
        browse.setBounds(452, 24, 110, 26) // 位置
        browse.addActionListener { // 浏览
            val chooser = JFileChooser() // 文件框
            chooser.selectedFile = File(path.text) // 预选
            if (chooser.showSaveDialog(d) == JFileChooser.APPROVE_OPTION) { // 确认
                path.text = chooser.selectedFile.absolutePath // 更新
            } // 确认分支结束
        } // 浏览监听结束
        val lFmt = label("格式 / 质量") // 格式标签
        lFmt.setBounds(24, 58, 200, 18) // 位置
        val format = JComboBox<String>(arrayOf("jpg", "png", "bmp", "tif")) // 格式下拉
        format.selectedItem = p.exportFormat // 初值
        format.setBounds(24, 78, 140, 26) // 位置
        val quality = JSpinner(SpinnerNumberModel(XuMath.clampInt(p.exportQuality, 1, 100), 1, 100, 1)) // 质量框
        quality.setBounds(180, 78, 90, 26) // 位置
        val sixteen = JCheckBox("16 位 TIFF") // 16 位复选
        sixteen.foreground = TEXT // 浅字
        sixteen.isOpaque = false // 透明
        sixteen.setBounds(290, 78, 130, 26) // 位置
        val resize = JCheckBox("输出尺寸") // 缩放复选
        resize.foreground = TEXT // 浅字
        resize.isOpaque = false // 透明
        resize.setBounds(24, 114, 100, 26) // 位置
        val width = JSpinner(SpinnerNumberModel(0, 0, 30000, 1)) // 宽
        width.setBounds(130, 114, 90, 26) // 位置
        val height = JSpinner(SpinnerNumberModel(0, 0, 30000, 1)) // 高
        height.setBounds(230, 114, 90, 26) // 位置
        val keep = JCheckBox("保持比例", true) // 比例复选
        keep.foreground = TEXT // 浅字
        keep.isOpaque = false // 透明
        keep.setBounds(330, 114, 120, 26) // 位置
        val lut = JCheckBox("同时导出 33³ .cube LUT") // LUT 复选
        lut.foreground = TEXT // 浅字
        lut.isOpaque = false // 透明
        lut.setBounds(24, 150, 260, 26) // 位置
        val lutPath = field((if (defaultDir == null) "" else defaultDir + File.separator) + base + ".cube") // LUT 路径
        lutPath.setBounds(290, 150, 272, 26) // 位置
        val wm = label("水印设置请到左侧“特效”页签底部；导出会沿用当前参数。") // 水印提示
        wm.foreground = Color(150, 170, 190) // 灰蓝
        wm.setBounds(24, 188, 540, 20) // 位置
        val result = arrayOfNulls<ExportOptions>(1) // 结果容器
        val ok = button("导出") // 导出按钮
        ok.setBounds(330, 420, 110, 34) // 位置
        val cancel = button("取消") // 取消按钮
        cancel.setBounds(452, 420, 110, 34) // 位置
        ok.addActionListener { // 导出
            val o = ExportOptions() // 新选项
            o.path = path.text // 路径
            o.format = format.selectedItem as String // 格式
            o.quality = quality.value as Int // 质量
            o.resize = resize.isSelected // 缩放
            o.width = width.value as Int // 宽
            o.height = height.value as Int // 高
            o.keepAspect = keep.isSelected // 比例
            o.sixteenBit = sixteen.isSelected // 16 位
            o.exportLut = lut.isSelected // LUT
            o.lutPath = lutPath.text // LUT 路径
            result[0] = o // 保存结果
            d.dispose() // 关闭
        } // 导出监听结束
        cancel.addActionListener { d.dispose() } // 取消
        d.add(lPath) // 加标签
        d.add(path) // 加路径
        d.add(browse) // 加浏览
        d.add(lFmt) // 加格式标签
        d.add(format) // 加格式
        d.add(quality) // 加质量
        d.add(sixteen) // 加 16 位
        d.add(resize) // 加缩放
        d.add(width) // 加宽
        d.add(height) // 加高
        d.add(keep) // 加比例
        d.add(lut) // 加 LUT
        d.add(lutPath) // 加 LUT 路径
        d.add(wm) // 加水印提示
        d.add(ok) // 加导出
        d.add(cancel) // 加取消
        d.rootPane.defaultButton = ok // 回车导出
        d.isVisible = true // 显示
        return result[0] // 取消时为 null
    } // 导出结束

    /** 批量处理对话框。 */
    fun showBatch(owner: Window?, current: XuParams, defaultDir: String?) { // 批量
        val d = dialog(owner, "批量处理", 700, 560) // 建对话框
        val model = DefaultListModel<String>() // 列表模型
        val list = JList<String>(model) // 列表
        list.background = Color(20, 24, 32) // 深底
        list.foreground = Color(225, 232, 242) // 浅字
        val listScroll = JScrollPane(list) // 滚动
        listScroll.setBounds(24, 24, 380, 200) // 位置
        val files = ArrayList<File>() // 待处理文件
        val add = button("加入文件…") // 加文件按钮
        add.setBounds(420, 24, 110, 32) // 位置
        add.addActionListener { // 加文件
            val chooser = JFileChooser() // 文件框
            chooser.isMultiSelectionEnabled = true // 多选
            if (chooser.showOpenDialog(d) == JFileChooser.APPROVE_OPTION) { // 确认
                for (f in chooser.selectedFiles) { // 逐个
                    files.add(f) // 加入
                    model.addElement(f.name) // 显示
                } // 逐个结束
                d.title = "批量处理（" + files.size + " 张）" // 标题计数
            } // 确认分支结束
        } // 加文件监听结束
        val addFolder = button("加入文件夹…") // 加文件夹按钮
        addFolder.setBounds(420, 62, 110, 32) // 位置
        addFolder.addActionListener { // 加文件夹
            val chooser = JFileChooser() // 文件框
            chooser.fileSelectionMode = JFileChooser.DIRECTORIES_ONLY // 只选目录
            if (chooser.showOpenDialog(d) == JFileChooser.APPROVE_OPTION) { // 确认
                val kids = chooser.selectedFile.listFiles() // 子文件
                if (kids != null) { // 有文件
                    for (f in kids) { // 逐个
                        if (f.isFile && isImage(f.name)) { // 是图片
                            files.add(f) // 加入
                            model.addElement(f.name) // 显示
                        } // 判断结束
                    } // 逐个结束
                } // 有文件分支结束
                d.title = "批量处理（" + files.size + " 张）" // 标题计数
            } // 确认分支结束
        } // 加文件夹监听结束
        val clear = button("清空") // 清空按钮
        clear.setBounds(420, 100, 110, 32) // 位置
        clear.addActionListener { files.clear(); model.clear(); d.title = "批量处理" } // 清空
        val pl = label("套用预设") // 预设标签
        pl.setBounds(24, 246, 90, 22) // 位置
        val preset = JComboBox<String>() // 预设下拉
        preset.addItem("（使用当前调整）") // 第一项
        for (name in XuPresets.presetNames()) preset.addItem(name) // 逐个预设
        preset.setBounds(120, 242, 220, 26) // 位置
        val dl = label("输出目录") // 目录标签
        dl.setBounds(24, 282, 90, 22) // 位置
        val dir = field(defaultDir ?: "") // 目录框
        dir.setBounds(120, 278, 320, 26) // 位置
        val dirButton = button("…") // 目录按钮
        dirButton.setBounds(448, 278, 50, 26) // 位置
        dirButton.addActionListener { // 选目录
            val chooser = JFileChooser() // 文件框
            chooser.fileSelectionMode = JFileChooser.DIRECTORIES_ONLY // 只选目录
            if (chooser.showOpenDialog(d) == JFileChooser.APPROVE_OPTION) { // 确认
                dir.text = chooser.selectedFile.absolutePath // 更新
            } // 确认分支结束
        } // 目录监听结束
        val fl = label("格式/质量") // 格式标签
        fl.setBounds(24, 318, 90, 22) // 位置
        val format = JComboBox<String>(arrayOf("jpg", "png", "bmp", "tif")) // 格式
        format.selectedItem = current.exportFormat // 初值
        format.setBounds(120, 314, 120, 26) // 位置
        val quality = JSpinner(SpinnerNumberModel(XuMath.clampInt(current.exportQuality, 1, 100), 1, 100, 1)) // 质量
        quality.setBounds(260, 314, 90, 26) // 位置
        val progress = JProgressBar(0, 1) // 进度
        progress.setBounds(24, 356, 640, 22) // 位置
        val log = JTextArea() // 日志
        log.isEditable = false // 只读
        log.background = Color(20, 24, 32) // 深底
        log.foreground = Color(150, 200, 240) // 浅蓝
        val logScroll = JScrollPane(log) // 日志滚动
        logScroll.setBounds(24, 388, 640, 100) // 位置
        val run = button("开始处理") // 运行按钮
        run.setBounds(450, 500, 120, 36) // 位置
        val close = button("关闭") // 关闭按钮
        close.setBounds(586, 500, 80, 36) // 位置
        close.addActionListener { d.dispose() } // 关闭
        run.addActionListener { // 开始
            if (files.isEmpty()) { // 没文件
                JOptionPane.showMessageDialog(d, "请先加入文件", "批量", JOptionPane.INFORMATION_MESSAGE) // 提示
                return@addActionListener // 结束
            } // 空列表分支结束
            var base: XuParams // 基础参数
            if (preset.selectedIndex > 0) { // 套预设
                val found = BooleanArray(1) // 找到标记
                base = XuPresets.byName(preset.selectedItem as String, found) // 查预设
                if (!found[0]) { // 没找到
                    base = current.clone() // 回退当前
                } // 没找到分支结束
            } else { // 用当前
                base = current.clone() // 当前参数
            } // 预设分支结束
            val outDir = if (dir.text == null || dir.text.trim().isEmpty()) (defaultDir ?: ".") else dir.text // 输出目录
            val fmt = format.selectedItem as String // 格式
            val q = quality.value as Int // 质量
            val finalParams = base // 捕获
            val finalDir = outDir // 捕获
            val finalFormat = fmt // 捕获
            val finalQuality = q // 捕获
            progress.maximum = files.size // 进度上限
            progress.value = 0 // 归零
            run.isEnabled = false // 防重复点击
            object : SwingWorker<Void?, String>() { // 后台任务
                private var failed = 0 // 失败数

                override fun doInBackground(): Void? { // 后台执行
                    try { // 先确保目录
                        Files.createDirectories(Paths.get(finalDir)) // 建目录
                    } catch (ex: Exception) { // 建不了也继续
                        publish("无法创建输出目录：" + ex.message) // 日志
                    } // 建目录结束
                    var index = 0 // 序号
                    for (file in ArrayList(files)) { // 逐张，复制一份防并发修改
                        index++ // 计数
                        publish("处理 " + file.name + " …") // 日志
                        try { // 单张失败不影响其它
                            val src = XuBitmap.fromFile(file.absolutePath) // 读取
                            val out = XuEngine.renderPipeline(src, finalParams).image // 渲染
                            val name = XuEngine.buildExportFileName(finalParams.exportFileNamePattern, file.absolutePath, finalParams, index) // 文件名
                            val outPath = File(finalDir, name + "." + finalFormat).absolutePath // 完整路径
                            out.save(outPath, finalFormat, finalQuality) // 保存
                        } catch (ex: Exception) { // 失败
                            failed++ // 失败加一
                            publish("失败：" + file.name + " — " + ex.message) // 日志
                        } // 单张结束
                        setProgress(index) // 进度
                    } // 逐张结束
                    publish("批量完成：共 " + files.size + " 张，成功 " + (files.size - failed) + " 张，输出到 " + finalDir) // 完成日志
                    return null // 结束
                } // 后台结束

                override fun process(chunks: MutableList<String>) { // 主线程更新
                    for (s in chunks) { // 逐条
                        log.append(s + "\n") // 追加日志
                        log.caretPosition = log.document.length // 滚到底
                    } // 逐条结束
                } // 更新结束

                override fun done() { // 完成
                    progress.value = files.size // 满格
                    run.isEnabled = true // 恢复按钮
                    JOptionPane.showMessageDialog(d, "批量处理完成。\n输出目录：" + finalDir, "批量", JOptionPane.INFORMATION_MESSAGE) // 提示
                } // 完成结束
            }.execute() // 启动
        } // 开始监听结束
        d.add(listScroll) // 加列表
        d.add(add) // 加文件按钮
        d.add(addFolder) // 加文件夹按钮
        d.add(clear) // 加清空
        d.add(pl) // 加预设标签
        d.add(preset) // 加预设下拉
        d.add(dl) // 加目录标签
        d.add(dir) // 加目录框
        d.add(dirButton) // 加目录按钮
        d.add(fl) // 加格式标签
        d.add(format) // 加格式
        d.add(quality) // 加质量
        d.add(progress) // 加进度
        d.add(logScroll) // 加日志
        d.add(run) // 加运行
        d.add(close) // 加关闭
        d.isVisible = true // 显示
    } // 批量结束

    private fun isImage(fileName: String): Boolean { // 是否常见图片
        val lower = fileName.lowercase() // 小写
        return lower.endsWith(".jpg") || lower.endsWith(".jpeg") || lower.endsWith(".png") // JPEG/PNG
                || lower.endsWith(".bmp") || lower.endsWith(".tif") || lower.endsWith(".tiff") // BMP/TIFF
                || lower.endsWith(".gif") || lower.endsWith(".webp") || lower.endsWith(".ico") // 其它
                || lower.endsWith(".arw") || lower.endsWith(".nef") || lower.endsWith(".dng") // RAW
                || lower.endsWith(".cr2") || lower.endsWith(".cr3") || lower.endsWith(".raf") // RAW
                || lower.endsWith(".orf") || lower.endsWith(".rw2") || lower.endsWith(".pef") // RAW
    } // 判断结束

    /** 简易输入框；取消返回 null。 */
    fun prompt(owner: Window?, title: String, message: String, defaultValue: String): String? { // 输入框
        val d = dialog(owner, title, 400, 160) // 建对话框
        val l = label(message) // 标签
        l.setBounds(16, 18, 360, 22) // 位置
        val t = field(defaultValue) // 输入框
        t.setBounds(16, 46, 360, 28) // 位置
        val ok = button("确定") // 确定
        ok.setBounds(200, 96, 80, 32) // 位置
        val cancel = button("取消") // 取消
        cancel.setBounds(292, 96, 80, 32) // 位置
        val result = arrayOfNulls<String>(1) // 结果
        ok.addActionListener { result[0] = t.text; d.dispose() } // 确定
        cancel.addActionListener { d.dispose() } // 取消
        d.add(l) // 加标签
        d.add(t) // 加输入
        d.add(ok) // 加确定
        d.add(cancel) // 加取消
        d.rootPane.defaultButton = ok // 回车确定
        d.isVisible = true // 显示
        return result[0] // 取消为 null
    } // 输入框结束
} // XuDialogs 结束
