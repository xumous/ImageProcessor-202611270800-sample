using System;                       // 徐某要用基础类型
using System.Diagnostics;           // 启动子进程
using System.IO;                    // 路径拼接
using System.Text;                  // 拼接命令行
using System.Windows.Forms;         // 出错时弹个框

// =============================================================================
// Launcher.cs —— dist\XuVisionStudio_Java.exe 的极简原生启动器（作者：徐某）
// 它只做一件事：找到同级的 XuVisionStudio_Java_release\XuVisionStudio_Java.exe，
// 把命令行原样转交并启动。所有运行时都躺在那个文件夹里，绝不写系统目录。
// =============================================================================
internal static class Launcher // 静态入口类
{
    [STAThread] // 徐某让弹框走单线程单元
    private static int Main(string[] args) // 主函数
    {
        string baseDir = AppDomain.CurrentDomain.BaseDirectory; // 启动器所在目录
        string target = Path.Combine(baseDir, "XuVisionStudio_Java_release", "XuVisionStudio_Java.exe"); // 真正的程序
        if (!File.Exists(target)) // 找不到运行时
        {
            MessageBox.Show("未找到 XuVisionStudio_Java_release\\XuVisionStudio_Java.exe。\n请保持启动器与 release 文件夹同级。",
                "光影工坊 XuVision Studio（Java 版）", MessageBoxButtons.OK, MessageBoxIcon.Error); // 提示
            return 1; // 返回失败
        }
        try
        {
            ProcessStartInfo info = new ProcessStartInfo(target); // 启动信息
            info.WorkingDirectory = Path.GetDirectoryName(target); // 工作目录设在 release 内
            info.UseShellExecute = true; // 交给外壳启动，图标与关联更自然
            if (args != null && args.Length > 0) // 有参数
            {
                info.Arguments = JoinArguments(args); // 原样转交（自检、LUT 等）
            }
            Process.Start(info); // 拉起程序
            return 0; // 成功
        }
        catch (Exception ex) // 启动失败
        {
            MessageBox.Show("启动失败：" + ex.Message, "光影工坊 XuVision Studio（Java 版）",
                MessageBoxButtons.OK, MessageBoxIcon.Error); // 提示
            return 2; // 返回失败
        }
    }

    private static string JoinArguments(string[] args) // 拼接参数
    {
        StringBuilder sb = new StringBuilder(); // 结果
        for (int i = 0; i < args.Length; i++) // 逐个参数
        {
            if (i > 0) // 非首个
            {
                sb.Append(' '); // 空格
            }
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
