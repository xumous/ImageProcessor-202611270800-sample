using System;                       // 徐某要用基础类型
using System.Diagnostics;           // 启动子进程并等待退出码
using System.IO;                    // 拼接路径
using System.Text;                  // 拼接命令行
using System.Windows.Forms;         // 找不到文件时弹个框

// =============================================================================
// Launcher.cs —— Kotlin 版的两个极简原生启动器（作者：徐某）
// 1) Launcher：dist\XuVisionStudio_Kotlin.exe，只负责把参数转交给同级的
//    XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe，绝不写系统目录。
// 2) ReleaseLauncher：release 文件夹内的 XuVisionStudio_Kotlin.exe，负责找出
//    同级的 runtime\bin\java.exe 与 app\XuVisionStudio_Kotlin.jar 并拉起主类。
// 两者都编译成控制台程序，这样 --self-test / --lut-test 的输出能直接回传到终端。
// =============================================================================

namespace XuVisionKotlin // 徐某给启动器一个独立命名空间，免得和别的版本撞名
{
    internal static class Launcher // dist 根目录的小启动器
    {
        [STAThread] // 徐某让弹框走单线程单元
        private static int Main(string[] args) // 主函数
        {
            string baseDir = AppDomain.CurrentDomain.BaseDirectory; // 启动器所在目录
            string target = Path.Combine(baseDir, "XuVisionStudio_Kotlin_release", "XuVisionStudio_Kotlin.exe"); // 真正的程序
            if (!File.Exists(target)) // 找不到运行时
            {
                MessageBox.Show("未找到 XuVisionStudio_Kotlin_release\\XuVisionStudio_Kotlin.exe。\n请保持启动器与 release 文件夹同级。",
                    "光影工坊 XuVision Studio（Kotlin 版）", MessageBoxButtons.OK, MessageBoxIcon.Error); // 提示
                return 1; // 返回失败
            }
            try
            {
                ProcessStartInfo info = new ProcessStartInfo(target); // 启动信息
                info.WorkingDirectory = Path.GetDirectoryName(target); // 工作目录设在 release 内
                if (args != null && args.Length > 0) // 有参数，走命令行模式
                {
                    info.UseShellExecute = false; // 不交给外壳，才能继承控制台
                    info.CreateNoWindow = false; // 保留控制台，自检输出可被脚本捕获
                    info.Arguments = JoinArguments(args); // 原样转交（自检、LUT 等）
                    Process p = Process.Start(info); // 拉起程序
                    p.WaitForExit(); // 等它跑完
                    return p.ExitCode; // 把退出码原样带回
                }
                info.UseShellExecute = false; // 无参数也直接启动
                info.CreateNoWindow = true; // 不让子进程弹黑框
                Process.Start(info); // 拉起 GUI
                return 0; // 成功
            }
            catch (Exception ex) // 启动失败
            {
                MessageBox.Show("启动失败：" + ex.Message, "光影工坊 XuVision Studio（Kotlin 版）",
                    MessageBoxButtons.OK, MessageBoxIcon.Error); // 提示
                return 2; // 返回失败
            }
        }

        internal static string JoinArguments(string[] args) // 拼接参数
        {
            StringBuilder sb = new StringBuilder(); // 结果
            if (args == null) return string.Empty; // 防空
            for (int i = 0; i < args.Length; i++) // 逐个参数
            {
                if (i > 0) sb.Append(' '); // 空格
                string a = args[i] ?? string.Empty; // 防空
                if (a.IndexOf(' ') >= 0 || a.IndexOf('"') >= 0) // 需要引号
                {
                    sb.Append('"').Append(a.Replace("\"", "\\\"")).Append('"'); // 加引号并转义
                }
                else
                {
                    sb.Append(a); // 原样
                }
            }
            return sb.ToString(); // 返回
        }
    }

    internal static class ReleaseLauncher // release 文件夹内的真正启动器
    {
        [STAThread] // 单线程单元
        private static int Main(string[] args) // 主函数
        {
            string baseDir = AppDomain.CurrentDomain.BaseDirectory; // release 目录
            string jar = Path.Combine(baseDir, "app", "XuVisionStudio_Kotlin.jar"); // 应用 jar
            string runtimeBin = Path.Combine(baseDir, "runtime", "bin"); // 运行时 bin
            if (!File.Exists(jar)) // 找不到 jar
            {
                Console.Error.WriteLine("未找到 app\\XuVisionStudio_Kotlin.jar"); // 明确提示
                return 1; // 返回失败
            }
            bool cli = args != null && args.Length > 0; // 是否命令行模式
            string java = Path.Combine(runtimeBin, cli ? "java.exe" : "javaw.exe"); // GUI 用 javaw，命令行用 java
            if (!File.Exists(java)) java = Path.Combine(runtimeBin, "java.exe"); // 兜底
            if (!File.Exists(java)) // 运行时缺失
            {
                Console.Error.WriteLine("未找到 runtime\\bin\\java.exe"); // 明确提示
                return 1; // 返回失败
            }
            try
            {
                ProcessStartInfo info = new ProcessStartInfo(java); // 启动信息
                info.WorkingDirectory = baseDir; // 工作目录
                info.UseShellExecute = false; // 直连控制台
                info.CreateNoWindow = !cli; // GUI 模式藏窗口，命令行模式保留输出
                info.Arguments = "-Dsun.java2d.uiScale=1.0 -Dsun.java2d.dpiaware=true -cp \"" + jar + "\" xuvision.MainKt " + Launcher.JoinArguments(args); // 完整命令行
                Process p = Process.Start(info); // 拉起 JVM
                if (cli) // 命令行模式
                {
                    p.WaitForExit(); // 等主类跑完
                    return p.ExitCode; // 带回退出码
                }
                return 0; // GUI 模式立即返回
            }
            catch (Exception ex) // 启动失败
            {
                Console.Error.WriteLine("启动失败：" + ex.Message); // 输出到错误流
                return 2; // 返回失败
            }
        }
    }
}
