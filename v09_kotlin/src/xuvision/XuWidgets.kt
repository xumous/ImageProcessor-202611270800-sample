package xuvision // 徐某的自绘控件都住在这一个 Kotlin 文件里，像暗房里那排亲手钉的木架

import java.awt.BasicStroke // 画笔粗细
import java.awt.Color // 颜色
import java.awt.Cursor // 光标
import java.awt.Dimension // 尺寸
import java.awt.Graphics // 画笔
import java.awt.Graphics2D // 2D 画笔
import java.awt.Point // 屏幕点
import java.awt.RenderingHints // 渲染提示
import java.awt.event.MouseAdapter // 鼠标适配器
import java.awt.event.MouseEvent // 鼠标事件
import java.awt.event.MouseWheelEvent // 滚轮事件
import java.awt.event.MouseWheelListener // 滚轮监听接口
import java.awt.geom.Point2D // 归一坐标点
import java.awt.image.BufferedImage // 缓冲图
import java.util.Locale // 数字格式化
import javax.swing.BorderFactory // 边框
import javax.swing.JCheckBox // 复选框
import javax.swing.JComboBox // 下拉框
import javax.swing.JLabel // 标签
import javax.swing.JPanel // 面板
import javax.swing.JSlider // 滑块
import javax.swing.SwingConstants // 对齐常量

/**
 * XuWidgets.kt —— 用 Kotlin 重写的自定义控件（作者：徐某）。
 * 滑块行、开关行、下拉行、直方图、四通道曲线编辑器、查看器、胶片条，
 * 全部照 Java 版的行为复刻，只是把匿名内部类换成了 Kotlin 的 object 表达式。
 * 徐某觉得这像把旧木架拆下来，用同一种榫卯重新拼一遍，尺寸分毫不差。
 */
object XuWidgets { // 只做容器，内部类才是真正的控件

    /** 一行参数控件：标题 + 数值 + 滑块，所有页签都靠它拼装。 */
    class SliderRow( // 滑块行
            title: String, // 行标题
            private val min: Double, // 最小值
            private val max: Double, // 最大值
            stepIn: Double, // 外部传入的步长
            value: Double, // 初始值
            private val decimals: Int, // 小数位
            private val onChange: ((Double) -> Unit)? // 拖动回调，可空
    ) : JPanel() { // 继承 JPanel，自绘一行
        private val step: Double = Math.max(1e-6, stepIn) // 步长至少一百万分之一，防除零
        private val titleLabel: JLabel // 标题标签
        private val valueLabel: JLabel // 数值标签
        private val bar: JSlider // 滑块本体
        private var suppress = false // 程序设值时抑制回调

        init { // 构造主体
            layout = null // 手排布局，像素级对齐
            isOpaque = false // 透明底，露出主题面板色
            preferredSize = Dimension(310, 46) // 首选行高
            maximumSize = Dimension(310, 46) // 最大行高
            minimumSize = Dimension(200, 46) // 最小宽度
            titleLabel = JLabel(title) // 建标题
            titleLabel.setBounds(2, 1, 120, 18) // 标题位置
            valueLabel = JLabel(format(value), SwingConstants.RIGHT) // 建数值，右对齐
            valueLabel.setBounds(120, 1, 186, 18) // 数值位置
            bar = JSlider(0, steps(), toTrack(value)) // 建滑块，量程换算成整数刻度
            bar.setBounds(0, 19, 308, 24) // 滑块位置
            bar.isOpaque = false // 滑块透明
            bar.border = BorderFactory.createEmptyBorder() // 去掉默认边框
            bar.addChangeListener { // 监听拖动
                if (suppress) return@addChangeListener // 程序设值时不回调，免得递归
                val v = fromTrack(bar.value) // 刻度换回真实值
                valueLabel.text = format(v) // 刷新数值显示
                onChange?.invoke(v) // 通知外部写参数
            } // 拖动监听结束
            add(titleLabel) // 加标题
            add(valueLabel) // 加数值
            add(bar) // 加滑块
        } // 构造结束

        /** 程序设置值（不触发回调）。 */
        fun setValue(v: Double) { // 刷新时调用
            suppress = true // 先抑制
            bar.value = toTrack(v) // 设刻度
            valueLabel.text = format(v) // 设文字
            suppress = false // 恢复回调
        } // 设值结束

        private fun steps(): Int { // 总刻度数
            return Math.max(1, Math.round((max - min) / step).toInt()) // 区间除以步长
        } // 刻度数结束

        private fun toTrack(v: Double): Int { // 真实值 → 刻度
            return XuMath.clampInt(Math.round((XuMath.clamp(v, min, max) - min) / step).toInt(), 0, steps()) // 先钳制再换算
        } // 正向换算结束

        private fun fromTrack(t: Int): Double { // 刻度 → 真实值
            return min + t * step // 线性还原
        } // 反向换算结束

        private fun format(v: Double): String { // 按小数位格式化
            return String.format(Locale.ROOT, "%." + decimals + "f", v) // 固定本地化，避免逗号小数点
        } // 格式化结束
    } // SliderRow 结束

    /** 一行开关：复选框。 */
    class CheckRow( // 开关行
            title: String, // 标题
            value: Boolean, // 初始选中
            onChange: ((Boolean) -> Unit)? // 点击回调
    ) : JPanel() { // 继承 JPanel
        private val box: JCheckBox // 复选框

        init { // 构造
            layout = null // 手排
            isOpaque = false // 透明
            preferredSize = Dimension(310, 26) // 行高
            maximumSize = Dimension(310, 26) // 行高
            box = JCheckBox(title, value) // 建复选框
            box.setBounds(2, 1, 304, 24) // 占满一行
            box.isOpaque = false // 透明
            box.addActionListener { onChange?.invoke(box.isSelected) } // 点击时通知
            add(box) // 加入
        } // 构造结束

        /** 程序设值。 */
        fun setValue(v: Boolean) { // 刷新用
            box.isSelected = v // 设选中
        } // 设值结束
    } // CheckRow 结束

    /** 一行下拉框。 */
    class ComboRow( // 下拉行
            title: String, // 标题
            items: Array<String>, // 选项
            index: Int, // 初始索引
            onChange: ((Int) -> Unit)? // 选择回调
    ) : JPanel() { // 继承 JPanel
        private val combo: JComboBox<String> // 下拉本体

        init { // 构造
            layout = null // 手排
            isOpaque = false // 透明
            preferredSize = Dimension(310, 30) // 行高
            maximumSize = Dimension(310, 30) // 行高
            val label = JLabel(title) // 建标题
            label.setBounds(2, 5, 92, 20) // 标题位置
            combo = JComboBox<String>(items) // 建下拉
            combo.ui = javax.swing.plaf.basic.BasicComboBoxUI() // 基础 UI 才吃自定义配色
            combo.setBounds(96, 3, 210, 24) // 下拉位置
            combo.selectedIndex = XuMath.clampInt(index, 0, Math.max(0, items.size - 1)) // 初值钳制
            combo.addActionListener { onChange?.invoke(combo.selectedIndex) } // 选择时通知
            add(label) // 加标题
            add(combo) // 加下拉
        } // 构造结束

        /** 程序设索引。 */
        fun setIndex(i: Int) { // 刷新用
            if (combo.itemCount > 0) { // 有项目才设
                combo.selectedIndex = XuMath.clampInt(i, 0, combo.itemCount - 1) // 钳制后设置
            } // 有项目分支结束
        } // 设索引结束
    } // ComboRow 结束

    /** 直方图控件：RGB 三条曲线叠加。 */
    class HistogramPanel : JPanel() { // 直方图
        private var data: XuImageOps.Histogram? = null // 直方图数据

        init { // 构造
            isOpaque = true // 自绘底色
            background = XuTheme.graphBack() // 图表底
            preferredSize = Dimension(280, 130) // 默认尺寸
        } // 构造结束

        /** 更新数据并重绘。 */
        fun setData(data: XuImageOps.Histogram?) { // 更新
            this.data = data // 保存
            background = XuTheme.graphBack() // 跟随主题
            repaint() // 重绘
        } // 更新结束

        override fun paintComponent(g0: Graphics) { // 自绘
            super.paintComponent(g0) // 先让父类清屏
            val g = g0 as Graphics2D // 转 2D 画笔
            g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON) // 抗锯齿
            g.color = background // 底色
            g.fillRect(0, 0, width, height) // 铺满
            val d = data ?: return // 无数据就只画底
            val max = Math.max(1, d.maxCount) // 归一化基准
            drawCurve(g, d.red, Color(210, 255, 90, 90), width, height, max) // 红
            drawCurve(g, d.green, Color(210, 90, 240, 120), width, height, max) // 绿
            drawCurve(g, d.blue, Color(210, 100, 160, 255), width, height, max) // 蓝
        } // 绘制结束

        private fun drawCurve(g: Graphics2D, values: IntArray, color: Color, w: Int, h: Int, max: Int) { // 画一条通道曲线
            g.color = color // 设颜色
            g.stroke = BasicStroke(1.2f) // 线宽
            val xs = IntArray(w) // 横坐标
            val ys = IntArray(w) // 纵坐标
            for (x in 0 until w) { // 逐列
                val idx = x * 256 / Math.max(1, w) // 对应桶
                val value = Math.min(1.0, values[idx].toDouble() / max) // 归一
                xs[x] = x // 横
                ys[x] = (h - value * (h - 4) - 2).toInt() // 纵
            } // 逐列结束
            g.drawPolyline(xs, ys, w) // 折线
        } // 画曲线结束
    } // HistogramPanel 结束

    /** 曲线编辑器：四通道、拖动控制点、右键删除、空白左键新增。 */
    class CurveEditor : JPanel() { // 曲线编辑器
        private var curves: XuParams.CurveSet? = null // 曲线集合
        var channel = 0 // 当前通道 0 RGB 1 R 2 G 3 B
        private var drag = -1 // 正在拖的点
        private var changed: (() -> Unit)? = null // 变化回调

        init { // 构造
            isOpaque = true // 自绘底色
            background = XuTheme.graphBack() // 图表底
            preferredSize = Dimension(280, 220) // 默认高
            val mouse = object : MouseAdapter() { // 鼠标监听
                override fun mousePressed(e: MouseEvent) {
                    onDown(e)
                } // 按下

                override fun mouseDragged(e: MouseEvent) {
                    onMove(e)
                } // 拖动

                override fun mouseReleased(e: MouseEvent) {
                    drag = -1
                } // 松开
            } // 鼠标监听结束
            addMouseListener(mouse) // 加监听
            addMouseMotionListener(mouse) // 加拖动监听
        } // 构造结束

        /** 设置曲线数据。 */
        fun setCurves(curves: XuParams.CurveSet?, channel: Int) { // 设置
            this.curves = curves // 保存
            this.channel = channel // 保存通道
            background = XuTheme.graphBack() // 跟随主题
            repaint() // 重绘
        } // 设置结束

        /** 设置变化回调。 */
        fun setChanged(changed: (() -> Unit)?) { // 设回调
            this.changed = changed // 保存
        } // 设回调结束

        private fun points(): MutableList<XuParams.CurvePoint>? { // 当前通道点列表
            val c = curves ?: return null // 防空
            return when (channel) { // 按通道
                1 -> c.red // 红
                2 -> c.green // 绿
                3 -> c.blue // 蓝
                else -> c.rgb // 主
            } // 通道分支结束
        } // 取点结束

        private fun toScreen(x: Double, y: Double): Point { // 归一 → 屏幕
            val w = Math.max(1, width - 16) // 有效宽
            val h = Math.max(1, height - 16) // 有效高
            return Point((x * w + 8).toInt(), ((1 - y) * h + 8).toInt()) // 映射
        } // 正向映射结束

        private fun toUnit(p: Point): Point2D.Double { // 屏幕 → 归一
            val w = Math.max(1, width - 16) // 有效宽
            val h = Math.max(1, height - 16) // 有效高
            val x = (p.x - 8.0) / w // 横
            val y = 1.0 - (p.y - 8.0) / h // 纵
            return Point2D.Double(x, y) // 返回
        } // 反向映射结束

        override fun paintComponent(g0: Graphics) { // 自绘
            super.paintComponent(g0) // 清屏
            val g = g0 as Graphics2D // 2D 画笔
            g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON) // 抗锯齿
            g.color = background // 底色
            g.fillRect(0, 0, width, height) // 铺满
            g.color = Color(60, 255, 255, 255) // 网格色，轻微透白
            val w = Math.max(1, width - 16) // 有效宽
            val h = Math.max(1, height - 16) // 有效高
            for (i in 0..4) { // 五条竖线
                val x = 8 + i * w / 4 // 位置
                g.drawLine(x, 8, x, height - 8) // 画
            } // 竖线结束
            for (i in 0..4) { // 五条横线
                val y = 8 + i * h / 4 // 位置
                g.drawLine(8, y, width - 8, y) // 画
            } // 横线结束
            val pts = points() ?: return // 没曲线就只画网格
            val color = when (channel) { // 通道配色
                1 -> Color(255, 90, 90) // 红
                2 -> Color(90, 240, 120) // 绿
                3 -> Color(100, 160, 255) // 蓝
                else -> Color.WHITE // 主通道白
            } // 配色结束
            g.color = color // 设色
            g.stroke = BasicStroke(1.6f) // 线宽
            var prevX = 0 // 上一采样点 x
            var prevY = 0 // 上一采样点 y
            for (i in 0..128) { // 均匀采样 129 点
                val x = i / 128.0 // 输入
                val sp = toScreen(x, XuParams.sampleCurve(pts, x)) // 单调三次曲线求值
                if (i > 0) g.drawLine(prevX, prevY, sp.x, sp.y) // 连线
                prevX = sp.x // 记录
                prevY = sp.y // 记录
            } // 采样结束
            g.color = Color.WHITE // 控制点白色
            for (p in pts) { // 逐个控制点
                val sp = toScreen(p.x, p.y) // 屏幕坐标
                g.fillOval(sp.x - 3, sp.y - 3, 6, 6) // 画小圆点
            } // 控制点结束
            g.color = Color(200, 210, 225) // 通道名字颜色
            g.font = XuTheme.font(11, true) // 小粗体
            g.drawString(if (channel == 0) "RGB" else if (channel == 1) "R" else if (channel == 2) "G" else "B", 10, 18) // 左上角标注
        } // 绘制结束

        private fun hit(p: Point): Int { // 命中检测
            val pts = points() ?: return -1 // 没曲线
            for (i in pts.indices) { // 遍历
                val s = toScreen(pts[i].x, pts[i].y) // 屏幕点
                if (Math.abs(s.x - p.x) <= 7 && Math.abs(s.y - p.y) <= 7) return i // 足够近就是命中
            } // 遍历结束
            return -1 // 未命中
        } // 命中结束

        private fun onDown(e: MouseEvent) { // 按下
            val pts = points() ?: return // 没曲线
            val h = hit(e.point) // 命中
            if (e.button == MouseEvent.BUTTON3) { // 右键删除
                if (h > 0 && h < pts.size - 1) { // 只删中间点，端点不能删
                    pts.removeAt(h) // 删除
                    curves?.let { it.enabled = true } // 启用曲线
                    fireChanged() // 通知
                } // 删除分支结束
                return // 右键处理完毕
            } // 右键分支结束
            if (h >= 0) { // 命中现有点
                drag = h // 开始拖
                return // 结束
            } // 命中分支结束
            if (e.button == MouseEvent.BUTTON1) { // 左键空白新增
                val u = toUnit(e.point) // 归一坐标
                pts.add(XuParams.CurvePoint(XuMath.clamp(u.x, 0.0, 1.0), XuMath.clamp(u.y, 0.0, 1.0))) // 新点
                XuParams.normalizeCurve(pts) // 排序去重
                drag = hit(e.point) // 选中新点
                curves?.let { it.enabled = true } // 启用
                fireChanged() // 通知
            } // 左键分支结束
        } // 按下结束

        private fun onMove(e: MouseEvent) { // 拖动
            if (drag < 0) return // 没在拖
            val pts = points() ?: return // 没曲线
            if (drag >= pts.size) return // 越界保护
            val u = toUnit(e.point) // 归一
            var nx = XuMath.clamp(u.x, 0.0, 1.0) // 钳制
            val ny = XuMath.clamp(u.y, 0.0, 1.0) // 钳制
            if (drag == 0) { // 左端点
                nx = 0.0 // 只能改 Y
            } else if (drag == pts.size - 1) { // 右端点
                nx = 1.0 // 只能改 Y
            } else { // 中间点
                nx = XuMath.clamp(nx, pts[drag - 1].x + 0.005, pts[drag + 1].x - 0.005) // 保持横坐标顺序
            } // 端点分支结束
            pts[drag].x = nx // 更新 X
            pts[drag].y = ny // 更新 Y
            curves?.let { it.enabled = true } // 启用
            fireChanged() // 通知
        } // 拖动结束

        private fun fireChanged() { // 触发变化
            repaint() // 重绘
            changed?.invoke() // 回调
        } // 触发结束
    } // CurveEditor 结束

    /** 查看器：缩放、平移、前后对比分屏、吸管。 */
    class Viewer : JPanel() { // 查看器
        private var image: XuBitmap? = null // 当前显示图
        private var original: XuBitmap? = null // 原图（对比用）
        private var imageBuf: BufferedImage? = null // 缓存位图
        private var originalBuf: BufferedImage? = null // 缓存原图
        var zoom = 1.0 // 缩放比例
            private set // 只允许内部改
        private var offsetX = 0.0 // 平移 x
        private var offsetY = 0.0 // 平移 y
        var compare = false // 是否对比模式
            set(value) { // 自定义 setter 顺带重绘
                field = value // 写字段
                repaint() // 重绘
            } // setter 结束
        private var panning = false // 正在平移
        private var panStart: Point? = null // 平移起点
        var pickMode = false // 吸管模式
            set(value) { // 自定义 setter 顺带换光标
                field = value // 写字段
                cursor = if (value) Cursor.getPredefinedCursor(Cursor.CROSSHAIR_CURSOR) else Cursor.getDefaultCursor() // 十字或默认
                repaint() // 重绘
            } // setter 结束
        private var picked: ((Double, Double, Color) -> Unit)? = null // 吸管回调
        private var needFit = false // 等首次布局后自动适应

        init { // 构造
            isOpaque = true // 自绘底
            background = XuTheme.viewerBack() // 深底
            addMouseListener(object : MouseAdapter() { // 鼠标监听
                override fun mousePressed(e: MouseEvent) {
                    onDown(e)
                } // 按下

                override fun mouseReleased(e: MouseEvent) {
                    panning = false
                } // 松开停止平移

                override fun mouseClicked(e: MouseEvent) {
                    if (e.clickCount == 2) fit()
                } // 双击适应
            }) // 鼠标监听结束
            addMouseMotionListener(object : MouseAdapter() { // 拖动监听
                override fun mouseDragged(e: MouseEvent) {
                    onDrag(e)
                } // 拖动
            }) // 拖动监听结束
            addMouseWheelListener(MouseWheelListener { e -> onWheel(e) }) // 滚轮缩放
        } // 构造结束

        /** 设置图片。 */
        fun setImage(image: XuBitmap?, original: XuBitmap?) { // 设置
            this.image = image // 当前
            this.original = original // 原图
            imageBuf = image?.toBufferedImage() // 缓存当前
            originalBuf = original?.toBufferedImage() // 缓存原图
            needFit = image != null // 新图等布局后适应
            repaint() // 重绘
        } // 设置结束

        /** 设置吸管回调。 */
        fun setPickedListener(listener: ((Double, Double, Color) -> Unit)?) { // 设置
            picked = listener // 保存
        } // 设置结束

        /** 适应窗口。 */
        fun fit() { // 适应
            val img = image ?: return // 无图
            val sx = (width - 24).toDouble() / img.width // 横向比例
            val sy = (height - 24).toDouble() / img.height // 纵向比例
            zoom = Math.max(0.05, Math.min(sx, sy)) // 取小者，两边都装得下
            offsetX = (width - img.width * zoom) / 2 // 水平居中
            offsetY = (height - img.height * zoom) / 2 // 垂直居中
            repaint() // 重绘
        } // 适应结束

        /** 100% 显示。 */
        fun actualSize() { // 原始尺寸
            val img = image ?: return // 无图
            zoom = 1.0 // 100%
            offsetX = (width - img.width) / 2.0 // 居中
            offsetY = (height - img.height) / 2.0 // 居中
            repaint() // 重绘
        } // 100% 结束

        /** 以某点为中心缩放。 */
        fun zoomAt(at: Point, factor: Double) { // 缩放
            if (image == null) return // 无图
            val old = zoom // 旧缩放
            zoom = XuMath.clamp(zoom * factor, 0.03, 40.0) // 更新并钳制
            offsetX = at.x - (at.x - offsetX) * (zoom / old) // 保持鼠标点不动
            offsetY = at.y - (at.y - offsetY) * (zoom / old) // 保持鼠标点不动
            repaint() // 重绘
        } // 缩放结束

        override fun paintComponent(g0: Graphics) { // 自绘
            super.paintComponent(g0) // 清屏
            val g = g0 as Graphics2D // 2D 画笔
            g.color = XuTheme.viewerBack() // 深底
            g.fillRect(0, 0, width, height) // 铺满
            val buf = imageBuf // 取缓存
            val img = image // 取图
            if (buf == null || img == null) { // 无图
                g.color = Color.GRAY // 灰字
                g.font = XuTheme.font(14, false) // 字体
                val hint = "把照片拖进来，或按 Ctrl+O 打开" // 提示
                val fm = g.fontMetrics // 量尺
                g.drawString(hint, (width - fm.stringWidth(hint)) / 2, height / 2) // 居中
                return // 结束
            } // 无图分支结束
            if (needFit && width > 10 && height > 10) { // 首次拿到真实尺寸
                needFit = false // 清标记
                fit() // 适应窗口
                return // 本次先不画
            } // 首次布局分支结束
            val w = Math.max(1, (img.width * zoom).toInt()) // 目标宽
            val h = Math.max(1, (img.height * zoom).toInt()) // 目标高
            val dx = offsetX.toInt() // 目标 x
            val dy = offsetY.toInt() // 目标 y
            val interpolation = if (zoom >= 1) RenderingHints.VALUE_INTERPOLATION_NEAREST_NEIGHBOR else RenderingHints.VALUE_INTERPOLATION_BILINEAR // 放大不糊
            g.setRenderingHint(RenderingHints.KEY_INTERPOLATION, interpolation) // 设置插值
            val orig = originalBuf // 取原图缓存
            if (compare && orig != null) { // 对比分屏
                val split = dx + w / 2 // 分界
                g.clip = java.awt.Rectangle(dx, dy, split - dx, h) // 左半裁剪
                g.drawImage(orig, dx, dy, w, h, null) // 左半画原图
                g.clip = java.awt.Rectangle(split, dy, dx + w - split, h) // 右半裁剪
                g.drawImage(buf, dx, dy, w, h, null) // 右半画效果图
                g.clip = null // 清裁剪
                g.color = Color.WHITE // 分割线颜色
                g.drawLine(split, dy, split, dy + h) // 画分割线
            } else { // 普通显示
                g.clip = java.awt.Rectangle(0, 0, width, height) // 剪到视口
                g.drawImage(buf, dx, dy, w, h, null) // 绘制
                g.clip = null // 清裁剪
            } // 显示分支结束
        } // 绘制结束

        private fun onDown(e: MouseEvent) { // 按下
            val img = image ?: return // 无图
            if (pickMode) { // 吸管
                val ix = (e.x - offsetX) / zoom // 图坐标 x
                val iy = (e.y - offsetY) / zoom // 图坐标 y
                if (ix >= 0 && iy >= 0 && ix < img.width && iy < img.height) { // 在图内
                    val p = img.get(ix.toInt(), iy.toInt()) // 像素
                    picked?.invoke(ix / img.width, iy / img.height, Color((p shr 16) and 0xFF, (p shr 8) and 0xFF, p and 0xFF)) // 回调
                } // 图内分支结束
                return // 吸管处理完毕
            } // 吸管分支结束
            if (e.button == MouseEvent.BUTTON1) { // 左键
                panning = true // 开始平移
                panStart = e.point // 起点
                cursor = Cursor.getPredefinedCursor(Cursor.HAND_CURSOR) // 手形
            } // 左键分支结束
        } // 按下结束

        private fun onDrag(e: MouseEvent) { // 拖动平移
            if (!panning) return // 没在拖
            val start = panStart ?: return // 没有起点
            offsetX += e.x - start.x // 平移 x
            offsetY += e.y - start.y // 平移 y
            panStart = e.point // 更新起点
            repaint() // 重绘
        } // 拖动结束

        private fun onWheel(e: MouseWheelEvent) { // 滚轮缩放
            zoomAt(e.point, if (e.wheelRotation < 0) 1.15 else 1 / 1.15) // 上滚放大，下滚缩小
        } // 滚轮结束
    } // Viewer 结束

    /** 胶片条：横向缩略图列表，点击切换。 */
    class Filmstrip : JPanel() { // 胶片条
        private val thumbs = ArrayList<XuBitmap>() // 缩略图
        private val names = ArrayList<String>() // 名称
        private var selected = -1 // 当前选中
        private var onSelect: ((Int) -> Unit)? = null // 选中回调

        init { // 构造
            isOpaque = true // 自绘底
            background = Color(20, 24, 32) // 深底
            preferredSize = Dimension(400, 78) // 高度
            addMouseListener(object : MouseAdapter() { // 点击
                override fun mouseClicked(e: MouseEvent) { // 点击
                    val index = (e.x - 6) / 86 // 每格 86 像素
                    if (index >= 0 && index < thumbs.size) { // 有效
                        selected = index // 选中
                        repaint() // 重绘
                        onSelect?.invoke(index) // 通知
                    } // 有效分支结束
                } // 点击结束
            }) // 监听结束
        } // 构造结束

        /** 设置选中回调。 */
        fun setOnSelect(listener: ((Int) -> Unit)?) { // 设回调
            onSelect = listener // 保存
        } // 设置结束

        /** 设置列表。 */
        fun setItems(thumbs: List<XuBitmap>, names: List<String>, selected: Int) { // 设置
            this.thumbs.clear() // 清空
            this.names.clear() // 清空
            this.thumbs.addAll(thumbs) // 填充
            this.names.addAll(names) // 填充
            this.selected = selected // 选中
            repaint() // 重绘
        } // 设置结束

        override fun paintComponent(g0: Graphics) { // 自绘
            super.paintComponent(g0) // 清屏
            val g = g0 as Graphics2D // 2D 画笔
            g.color = background // 底色
            g.fillRect(0, 0, width, height) // 铺满
            g.setRenderingHint(RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BILINEAR) // 平滑
            for (i in thumbs.indices) { // 逐个
                val x = 6 + i * 86 // 格位置
                val thumb = thumbs[i] // 缩略图
                val scale = Math.min(78.0 / thumb.width, 60.0 / thumb.height) // 适应
                val tw = Math.max(1, (thumb.width * scale).toInt()) // 目标宽
                val th = Math.max(1, (thumb.height * scale).toInt()) // 目标高
                g.drawImage(thumb.toBufferedImage(), x + (78 - tw) / 2, 6 + (60 - th) / 2, tw, th, null) // 绘制缩略图
                g.color = if (i == selected) Color(120, 190, 255) else Color(60, 70, 86) // 边框色
                g.stroke = BasicStroke(if (i == selected) 2f else 1f) // 边框粗细
                g.drawRect(x, 6, 78, 60) // 画框
            } // 逐个结束
            if (thumbs.isEmpty()) { // 空提示
                g.color = Color.GRAY // 灰字
                g.font = XuTheme.font(12, false) // 字体
                g.drawString("胶片条：打开图片后这里显示缩略图", 10, 42) // 提示
            } // 空提示结束
        } // 绘制结束
    } // Filmstrip 结束
} // XuWidgets 结束
