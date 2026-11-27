// =============================================================================
// Program.cs —— 程序入口：GUI / 自检 / LUT 烘焙 三种模式
// 作者：徐某
// 说明：带 --self-test 时无界面跑完整胶片管线，方便在没有显示器的机器上验证；
//       带 --lut-test 时生成 .cube；否则正常打开主窗口。
// =============================================================================
using System;                                   // 基础
using System.Collections.Generic;               // List
using System.IO;                                // 文件
using System.Windows.Forms;                     // WinForms

namespace XuVision                            // 命名空间
{
    /// <summary>入口类。</summary>
    internal static class Program
    {
        /// <summary>MTA/STA 标记，WinForms 必须 STA。</summary>
        [STAThread]
        private static int Main(string[] args)
        {
            // 记录崩溃日志，避免用户只看到“程序已停止工作”。
            AppDomain.CurrentDomain.UnhandledException += (s, e) =>
            {
                try
                {
                    string dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "XuVisionStudio", "logs"); // 日志目录
                    Directory.CreateDirectory(dir); // 创建
                    File.AppendAllText(Path.Combine(dir, "xu_vision.log"), DateTime.Now.ToString("s") + "  未处理异常：" + e.ExceptionObject + "\n"); // 写日志
                }
                catch { }
            };
            try
            {
                // 命令行：自检模式，无界面渲染一张图。
                if (args.Length >= 3 && args[0] == "--self-test")
                {
                    string input = args[1];      // 输入
                    string output = args[2];     // 输出
                    bool sixteen = args.Length >= 4 && args[3] == "--16bit"; // 16 位
                    XuBitmap src = XuBitmap.FromFile(input); // 读取
                    XuParams p = XuParamsSelfTest();         // 自检参数（电影青橙）
                    XuBitmap rendered = XuEngine.RenderPipeline(src, p, false, out _); // 渲染
                    if (sixteen) XuEngine.SaveTiff16(rendered, output); // 16 位 TIFF
                    else rendered.Save(output, Path.GetExtension(output).TrimStart('.').ToLowerInvariant(), 95); // 常规
                    Console.WriteLine("SELF_TEST_OK " + output + " " + rendered.Width + "x" + rendered.Height); // 输出标记
                    return 0;                    // 成功
                }
                // 命令行：LUT 测试。
                if (args.Length >= 2 && args[0] == "--lut-test")
                {
                    string path = args[1];       // 输出
                    XuParams p = XuParamsSelfTest(); // 参数
                    bool ok = XuEngine.ExportCubeLut(p, path, 33, out string error); // 烘焙
                    Console.WriteLine(ok ? "LUT_TEST_OK " + path : "LUT_TEST_FAIL " + error); // 输出
                    return ok ? 0 : 1;           // 返回码
                }
            }
            catch (Exception ex)
            {
                Console.WriteLine("SELF_TEST_FAIL " + ex); // 失败
                return 2;                        // 返回码
            }
            // 正常 GUI 模式。
            Application.SetHighDpiMode(HighDpiMode.PerMonitorV2); // 高 DPI
            Application.EnableVisualStyles();     // 视觉样式
            Application.SetCompatibleTextRenderingDefault(false); // 兼容渲染
            string initial = args.Length >= 1 && File.Exists(args[0]) ? args[0] : null; // 启动文件
            Application.Run(new XuMainForm(initial)); // 运行
            return 0;                             // 成功
        }

        // 内部：自检用参数（电影青橙预设 + 完整胶片链）。
        private static XuParams XuParamsSelfTest()
        {
            XuParams p = new XuParams();          // 默认
            p.Contrast = 18.0; p.Highlights = -25.0; p.Shadows = 18.0; p.Saturation = -8.0; // 影调
            p.FilmStock = "kodak_portra_400"; p.FilmStrength = 0.6; // 胶片
            p.GrainEnabled = true; p.GrainAmount = 14.0; // 颗粒
            p.VignetteEnabled = true; p.VignetteAmount = 22.0; // 暗角
            p.SplitToneEnabled = true; p.SplitShadowHue = 200; p.SplitShadowSat = 22; p.SplitHighlightHue = 35; p.SplitHighlightSat = 18; // 分离色调
            return p;                             // 返回
        }
    }
}
