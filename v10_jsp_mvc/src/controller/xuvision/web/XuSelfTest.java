package xuvision.web; // 徐某把无界面自检也放在 web 包里，方便启动器用同一个 classpath 调

import java.io.File; // 判断输入存在
import java.io.IOException; // IO 失败
import java.nio.file.Files; // 取输出大小
import java.nio.file.Paths; // 路径

import xuvision.XuBitmap; // 位图
import xuvision.XuEngine; // 管线
import xuvision.XuLog; // 日志
import xuvision.XuParams; // 参数

/**
 * XuSelfTest —— 命令行自检（作者：徐某）。
 * 用法：
 * --self-test 输入 输出 [--16bit]   跑完整管线并保存
 * --lut-test 输出.cube              烘焙 33³ LUT
 * 输出以 SELF_TEST_OK / LUT_TEST_OK 开头，方便构建脚本断言。
 */
public final class XuSelfTest { // 纯静态入口

    /**
     * 私有构造：不允许 new。
     */
    private XuSelfTest() {
    } // 工具类

    /**
     * 入口。
     */
    public static void main(String[] args) { // 命令行
        try { // 全部异常都变成非零退出码
            if (args.length == 0) { // 没有参数
                usage(); // 打印用法
                System.exit(2); // 退出码 2
            } // 结束
            if (args[0].equals("--lut-test")) { // LUT 自检
                if (args.length < 2) { // 少参数
                    usage(); // 用法
                    System.exit(2); // 退出
                } // 结束
                System.exit(runLutTest(args[1])); // 执行
            } // 结束
            if (args[0].equals("--self-test")) { // 管线自检
                if (args.length < 3) { // 少参数
                    usage(); // 用法
                    System.exit(2); // 退出
                } // 结束
                boolean bit16 = false; // 默认 8 位
                for (int i = 3; i < args.length; i++) { // 扫描可选参数
                    if (args[i].equals("--16bit")) { // 指定 16 位
                        bit16 = true; // 打开
                    } // 结束
                } // 结束
                System.exit(runSelfTest(args[1], args[2], bit16)); // 执行
            } // 结束
            System.err.println("未知参数：" + args[0]); // 提示
            usage(); // 用法
            System.exit(2); // 退出
        } catch (Throwable t) { // 未捕获异常
            System.err.println("SELF_TEST_FAIL " + t.getClass().getSimpleName() + ": " + t.getMessage()); // 失败行
            t.printStackTrace(System.err); // 堆栈给排错用
            System.exit(1); // 非零
        } // 结束
    } // 结束

    /**
     * 打印用法。
     */
    private static void usage() { // 帮助
        System.out.println("XuVision Studio JSP 自检（作者：徐某）"); // 标题
        System.out.println("  XuVisionStudio_JSP.exe --self-test <输入图> <输出图> [--16bit]"); // 管线
        System.out.println("  XuVisionStudio_JSP.exe --lut-test <输出.cube>"); // LUT
    } // 结束

    /**
     * 跑完整管线并保存。
     */
    private static int runSelfTest(String input, String output, boolean bit16) throws IOException { // 自检
        File in = new File(input); // 输入
        if (!in.isFile()) { // 不存在
            System.err.println("SELF_TEST_FAIL 输入不存在：" + input); // 失败
            return 1; // 非零
        } // 结束
        long t0 = System.currentTimeMillis(); // 计时
        XuBitmap source = XuBitmap.fromFile(input); // 解码（含 RAW 兜底）
        XuParams p = demoParams(output); // 一套能覆盖多分支的参数
        XuEngine.RenderResult result = XuEngine.renderPipeline(source, p); // 完整流水线
        XuBitmap out = result.image; // 结果
        String lower = output.toLowerCase(); // 扩展名判断
        if (bit16 || lower.endsWith(".tif") || lower.endsWith(".tiff")) { // TIFF 走手写
            XuEngine.saveTiff16(out, output); // 16 位未压缩
        } else if (lower.endsWith(".jpg") || lower.endsWith(".jpeg")) { // JPEG
            out.save(output, "jpg", 95); // 质量 95
        } else if (lower.endsWith(".bmp")) { // BMP
            out.save(output, "bmp", 100); // 保存
        } else { // 默认 PNG
            out.save(output, "png", 100); // 保存
        } // 结束
        long bytes = Files.size(Paths.get(output)); // 输出大小
        long ms = System.currentTimeMillis() - t0; // 耗时
        System.out.println("SELF_TEST_OK input=" + input + " output=" + output // 固定前缀
                + " source=" + source.width + "x" + source.height // 原尺寸
                + " result=" + out.width + "x" + out.height // 结果尺寸
                + " bytes=" + bytes + " ms=" + ms // 字节与耗时
                + " bit16=" + (bit16 || lower.endsWith(".tif") || lower.endsWith(".tiff"))); // 位深
        XuLog.info("SELF_TEST_OK " + output); // 同时写日志
        return 0; // 成功
    } // 结束

    /**
     * 烘焙 33³ .cube。
     */
    private static int runLutTest(String output) throws IOException { // LUT 自检
        XuParams p = demoParams(output); // 同一套参数
        String[] error = new String[1]; // 错误占位
        long t0 = System.currentTimeMillis(); // 计时
        if (!XuEngine.exportCubeLut(p, output, 33, error)) { // 烘焙
            System.err.println("LUT_TEST_FAIL " + error[0]); // 失败
            return 1; // 非零
        } // 结束
        long bytes = Files.size(Paths.get(output)); // 大小
        System.out.println("LUT_TEST_OK output=" + output + " size=33 entries=" + (33 * 33 * 33) // 固定前缀
                + " bytes=" + bytes + " ms=" + (System.currentTimeMillis() - t0)); // 详情
        XuLog.info("LUT_TEST_OK " + output); // 日志
        return 0; // 成功
    } // 结束

    /**
     * 自检参数：覆盖胶片、影调、颜色、细节、水印、色彩空间等分支。
     */
    private static XuParams demoParams(String output) { // 分支覆盖
        XuParams p = new XuParams(); // 默认
        p.filmStock = "kodak_portra_400"; // 胶片
        p.filmStrength = 0.85; // 强度
        p.filmExposure = 0.1; // 胶片曝光
        p.exposure = 0.15; // 曝光
        p.contrast = 10.0; // 对比
        p.highlights = -12.0; // 高光
        p.shadows = 16.0; // 阴影
        p.saturation = 6.0; // 饱和
        p.vibrance = 10.0; // 自然饱和
        p.clarity = 8.0; // 清晰度
        p.sharpenAmount = 30.0; // 锐化
        p.grainEnabled = true; // 颗粒
        p.grainAmount = 12.0; // 颗粒强度
        p.vignetteEnabled = true; // 暗角
        p.vignetteAmount = 12.0; // 暗角强度
        p.curve.enabled = true; // 曲线
        p.curve.rgb = new java.util.ArrayList<>(); // 自定义主曲线
        p.curve.rgb.add(new XuParams.CurvePoint(0, 0)); // 起点
        p.curve.rgb.add(new XuParams.CurvePoint(0.25, 0.22)); // 暗部
        p.curve.rgb.add(new XuParams.CurvePoint(0.75, 0.80)); // 亮部
        p.curve.rgb.add(new XuParams.CurvePoint(1, 1)); // 终点
        p.wmEnabled = true; // 水印
        p.wmText = "XuVision Studio · 徐某"; // 文字
        p.wmPosition = 8; // 右下
        p.wmOpacity = 72; // 透明度
        p.wmRotation = 0; // 不旋转
        if (output != null && output.toLowerCase().endsWith(".cube")) { // LUT 不烘水印与空间效果
            p.wmEnabled = false; // 关水印
            p.grainEnabled = false; // 关颗粒
            p.vignetteEnabled = false; // 关暗角
        } // 结束
        return p; // 返回
    } // 结束
} // 结束
