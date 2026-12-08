package xuvision // 徐某把 Kotlin 入口也放进 xuvision 包，像在旧暗房门口挂上一块新铜牌

import java.io.File // 徐某要判断启动参数是不是一张真实存在的照片
import javax.swing.SwingUtilities // 徐某把建窗动作排进事件线程，免得界面第一次呼吸就抽搐
import javax.swing.UIManager // 徐某借系统外观给 Swing 控件打底，再让主题去盖屋顶

/**
 * Main.kt —— Kotlin 版程序入口（作者：徐某）。
 * 三种模式与 Java 版完全一致：无参数打开 GUI，--self-test 无界面跑完整管线，
 * --lut-test 烘焙 33³ .cube。徐某把这段写得像总电闸，一推就全亮。
 */
fun main(args: Array<String>) { // 徐某从这里接通整台机器的电源
    System.setProperty("sun.java2d.uiScale", "1.0") // 统一按 100% 渲染，避免高 DPI 下窗口被裁掉一角
    System.setProperty("sun.java2d.dpiaware", "true") // 先声明 DPI 感知，才拿得到真实屏幕尺寸
    Thread.setDefaultUncaughtExceptionHandler { t, e -> // 徐某给所有线程都留一只接住异常的手
        XuLog.error("未处理异常（线程 " + t.name + "）", e) // 任何漏网异常都写进值班日志
    } // 兜底处理器到此结束
    try { // 徐某把启动过程整个包进 try，出事先记日志再体面退出
        val settings = XuSettingsData.load() // 先读设置，主题、线程数都藏在这里
        if (settings.threads > 0) { // 用户显式指定了线程数
            System.setProperty("java.util.concurrent.ForkJoinPool.common.parallelism", Integer.toString(settings.threads)) // 设并行度
        } // 线程数分支结束
        if (args.size >= 3 && "--self-test" == args[0]) { // 自检模式：输入图 + 输出图
            val input = args[1] // 自检输入路径
            val output = args[2] // 自检输出路径
            val sixteen = args.size >= 4 && "--16bit" == args[3] // 第四个参数是不是 16 位开关
            runSelfTest(input, output, sixteen) // 无界面跑完整管线
            return // 自检完成即退出
        } // 自检分支结束
        if (args.size >= 2 && "--lut-test" == args[0]) { // LUT 模式：只给一个输出路径
            val path = args[1] // .cube 输出路径
            runLutTest(path) // 烘焙 33³ 查找表
            return // LUT 完成即退出
        } // LUT 分支结束
        System.setProperty("awt.useSystemAAFontSettings", "on") // 徐某让字体抗锯齿打开，字才不毛边
        UIManager.setLookAndFeel(UIManager.getSystemLookAndFeelClassName()) // 套用系统外观
        UIManager.put("Label.font", XuTheme.font(12, false)) // 默认标签字体
        UIManager.put("Button.font", XuTheme.font(12, false)) // 默认按钮字体
        UIManager.put("CheckBox.font", XuTheme.font(12, false)) // 默认复选框字体
        UIManager.put("ComboBox.font", XuTheme.font(12, false)) // 默认下拉字体
        UIManager.put("Menu.font", XuTheme.font(12, false)) // 默认菜单字体
        UIManager.put("MenuItem.font", XuTheme.font(12, false)) // 默认菜单项字体
        UIManager.put("TabbedPane.font", XuTheme.font(11, false)) // 默认页签字体，小一号刚好塞进竖排
        XuTheme.index = XuMath.clampInt(settings.theme, 0, 7) // 把设置里的主题写进全局索引
        val initial = if (args.isNotEmpty() && File(args[0]).isFile) args[0] else null // 第一个参数若是文件就当作启动图
        SwingUtilities.invokeLater { // 徐某把建窗动作推到事件线程
            val frame = XuMainFrame(initial) // 造主窗口，可能顺手打开启动图
            frame.isVisible = true // 显示
            frame.toFront() // 提到最前台，别被别的窗口压住
        } // 建窗动作到此结束
    } catch (t: Throwable) { // 任何 Throwable 都兜住
        XuLog.error("启动失败", t) // 写日志
        println("SELF_TEST_FAIL " + t) // 控制台也喊一声，方便脚本抓取
        System.exit(2) // 非零退出码
    } // 启动 try 结束
} // main 结束

/** 自检：无界面跑完整管线，成功时打印 SELF_TEST_OK。 */
private fun runSelfTest(input: String, output: String, sixteen: Boolean) { // 徐某的无头自检入口
    val src = XuBitmap.fromFile(input) // 读原图
    val p = selfTestParams() // 一套电影青橙自检参数
    val r = XuEngine.renderPipeline(src, p) // 走完整渲染链
    if (sixteen) { // 要 16 位 TIFF
        XuEngine.saveTiff16(r.image, output) // 手写小端 TIFF
    } else { // 普通格式
        val ext = extension(output) // 从扩展名判断编码器
        r.image.save(output, ext, 95) // 按 95 质量保存
    } // 输出分支结束
    println("SELF_TEST_OK " + output + " " + r.image.width + "x" + r.image.height) // 成功标记，带尺寸
} // 自检结束

/** LUT 自检：烘焙 33³ .cube。 */
private fun runLutTest(path: String) { // 徐某的 LUT 烘焙入口
    val p = selfTestParams() // 与自检同一套参数，保证颜色一致
    val error = arrayOfNulls<String>(1) // 错误容器，Java 引擎靠它回传原因
    val ok = XuEngine.exportCubeLut(p, path, 33, error) // 烘焙 33 级立方体
    println(if (ok) "LUT_TEST_OK " + path else "LUT_TEST_FAIL " + error[0]) // 输出成功或失败标记
    if (!ok) { // 失败
        System.exit(1) // 非零退出，方便脚本判定
    } // 失败分支结束
} // LUT 自检结束

/** 自检参数：电影青橙 + 完整胶片链，与 Java 版逐字段一致。 */
private fun selfTestParams(): XuParams { // 徐某亲手调的一套“有戏”的参数
    val p = XuParams() // 从默认值出发
    p.contrast = 18.0 // 对比 +18
    p.highlights = -25.0 // 高光压一压
    p.shadows = 18.0 // 阴影抬一抬
    p.saturation = -8.0 // 饱和略降，留出胶片味
    p.filmStock = "kodak_portra_400" // 柯达 Portra 400
    p.filmStrength = 0.6 // 胶片强度 0.6
    p.grainEnabled = true // 开颗粒
    p.grainAmount = 14.0 // 颗粒 14
    p.vignetteEnabled = true // 开暗角
    p.vignetteAmount = 22.0 // 暗角 22
    p.splitToneEnabled = true // 开分离色调
    p.splitShadowHue = 200.0 // 阴影偏青蓝
    p.splitShadowSat = 22.0 // 阴影饱和 22
    p.splitHighlightHue = 35.0 // 高光偏橙
    p.splitHighlightSat = 18.0 // 高光饱和 18
    return p // 交回参数
} // 自检参数结束

/** 取扩展名；没有点就退回 png。 */
private fun extension(path: String): String { // 徐某的小工具
    val dot = path.lastIndexOf('.') // 找最后一个点
    return if (dot >= 0) path.substring(dot + 1).lowercase() else "png" // 有点取后面，否则 png
} // 扩展名结束
