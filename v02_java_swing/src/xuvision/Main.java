package xuvision; // 徐某把入口放在 xuvision 的最外面，像暗房门口那盏一拉就亮的灯

import java.io.File;                // 文件
import javax.swing.SwingUtilities;  // 线程工具
import javax.swing.UIManager;       // 外观

/**
 * Main —— 程序入口：GUI / 自检 / LUT 烘焙 三种模式（作者：徐某）。
 * 带 --self-test 时无界面跑完整胶片管线，方便在没有显示器的机器上验证；
 * 带 --lut-test 时生成 .cube；否则正常打开主窗口。
 */
public final class Main { // 入口类

    /**
     * 私有构造：徐某不让它被实例化。
     */
    private Main() {
    }

    /**
     * 主函数。
     */
    public static void main(String[] args) { // 徐某从这里拧开总开关
        System.setProperty("sun.java2d.uiScale", "1.0"); // 统一按 100% 渲染，避免高 DPI 下窗口被裁剪
        System.setProperty("sun.java2d.dpiaware", "true"); // 声明 DPI 感知，拿到真实屏幕尺寸
        Thread.setDefaultUncaughtExceptionHandler((t, e) -> XuLog.error("未处理异常（线程 " + t.getName() + "）", e)); // 全局兜底日志
        try {
            XuSettingsData settings = XuSettingsData.load(); // 先读设置
            if (settings.threads > 0) { // 用户指定线程数
                System.setProperty("java.util.concurrent.ForkJoinPool.common.parallelism", Integer.toString(settings.threads)); // 设并行度
            }
            if (args.length >= 3 && "--self-test".equals(args[0])) { // 自检模式
                String input = args[1]; // 输入
                String output = args[2]; // 输出
                boolean sixteen = args.length >= 4 && "--16bit".equals(args[3]); // 是否 16 位
                runSelfTest(input, output, sixteen); // 执行
                return; // 结束
            }
            if (args.length >= 2 && "--lut-test".equals(args[0])) { // LUT 模式
                String path = args[1]; // 输出
                runLutTest(path); // 执行
                return; // 结束
            }
            // 正常 GUI 模式
            System.setProperty("awt.useSystemAAFontSettings", "on"); // 字体抗锯齿
            UIManager.setLookAndFeel(UIManager.getSystemLookAndFeelClassName()); // 系统外观
            UIManager.put("Label.font", XuTheme.font(12, false)); // 默认标签字体
            UIManager.put("Button.font", XuTheme.font(12, false)); // 默认按钮字体
            UIManager.put("CheckBox.font", XuTheme.font(12, false)); // 默认复选框字体
            UIManager.put("ComboBox.font", XuTheme.font(12, false)); // 默认下拉字体
            UIManager.put("Menu.font", XuTheme.font(12, false)); // 默认菜单字体
            UIManager.put("MenuItem.font", XuTheme.font(12, false)); // 默认菜单项字体
            UIManager.put("TabbedPane.font", XuTheme.font(11, false)); // 默认页签字体
            XuTheme.index = XuMath.clampInt(settings.theme, 0, 7); // 全局主题
            String initial = args.length >= 1 && new File(args[0]).isFile() ? args[0] : null; // 启动文件
            SwingUtilities.invokeLater(() -> { // 在事件线程建窗
                XuMainFrame frame = new XuMainFrame(initial); // 主窗口
                frame.setVisible(true); // 显示
                frame.toFront(); // 提到前台
            });
        } catch (Throwable t) { // 任意异常
            XuLog.error("启动失败", t); // 记日志
            System.out.println("SELF_TEST_FAIL " + t); // 控制台也喊一声
            System.exit(2); // 非零退出
        }
    }

    /**
     * 自检：无界面跑完整管线。
     */
    private static void runSelfTest(String input, String output, boolean sixteen) throws Exception { // 自检
        XuBitmap src = XuBitmap.fromFile(input); // 读取
        XuParams p = selfTestParams(); // 自检参数
        XuEngine.RenderResult r = XuEngine.renderPipeline(src, p); // 渲染
        if (sixteen) { // 16 位 TIFF
            XuEngine.saveTiff16(r.image, output); // 手写 TIFF
        } else { // 常规格式
            String ext = extension(output); // 扩展名
            r.image.save(output, ext, 95); // 保存
        }
        System.out.println("SELF_TEST_OK " + output + " " + r.image.width + "x" + r.image.height); // 成功标记
    }

    /**
     * LUT 自检：烘焙 33³ .cube。
     */
    private static void runLutTest(String path) { // LUT 测试
        XuParams p = selfTestParams(); // 参数
        String[] error = new String[1]; // 错误容器
        boolean ok = XuEngine.exportCubeLut(p, path, 33, error); // 烘焙
        System.out.println(ok ? "LUT_TEST_OK " + path : "LUT_TEST_FAIL " + error[0]); // 输出标记
        if (!ok) { // 失败
            System.exit(1); // 非零退出
        }
    }

    /**
     * 自检参数：电影青橙 + 完整胶片链。
     */
    private static XuParams selfTestParams() { // 自检参数
        XuParams p = new XuParams(); // 默认
        p.contrast = 18.0;
        p.highlights = -25.0;
        p.shadows = 18.0;
        p.saturation = -8.0; // 影调
        p.filmStock = "kodak_portra_400";
        p.filmStrength = 0.6; // 胶片
        p.grainEnabled = true;
        p.grainAmount = 14.0; // 颗粒
        p.vignetteEnabled = true;
        p.vignetteAmount = 22.0; // 暗角
        p.splitToneEnabled = true;
        p.splitShadowHue = 200;
        p.splitShadowSat = 22; // 阴影分离
        p.splitHighlightHue = 35;
        p.splitHighlightSat = 18; // 高光分离
        return p; // 返回
    }

    /**
     * 内部：取扩展名。
     */
    private static String extension(String path) { // 扩展名
        int dot = path.lastIndexOf('.'); // 点
        return dot >= 0 ? path.substring(dot + 1).toLowerCase() : "png"; // 返回
    }
}
