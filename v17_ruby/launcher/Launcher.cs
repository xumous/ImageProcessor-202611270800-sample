// XuVision Studio Ruby launcher (C# / .NET Framework 4)
// Forwards all arguments to release\ruby\bin\ruby.exe release\app\main.rb ...
// GUI mode uses rubyw.exe (no console); self-test/lut-test use ruby.exe.
using System;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

static class Launcher
{
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool AttachConsole(int dwProcessId);

    [STAThread]
    static int Main(string[] args)
    {
        try
        {
            string exeDir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
            string release = Path.Combine(exeDir, "XuVisionStudio_Ruby_release");
            if (!Directory.Exists(Path.Combine(release, "ruby")))
                release = exeDir;
            bool cli = args.Length > 0 && (args[0] == "--self-test" || args[0] == "--lut-test");
            string ruby = Path.Combine(release, "ruby", "bin", "ruby.exe");
            string script = Path.Combine(release, "app", "main.rb");
            if (!File.Exists(ruby) || !File.Exists(script))
            {
                Console.Error.WriteLine("LAUNCHER_FAIL missing runtime: " + release);
                return 3;
            }
            var psi = new ProcessStartInfo
            {
                FileName = ruby,
                Arguments = JoinArgs(script, args),
                WorkingDirectory = Path.Combine(release, "app"),
                UseShellExecute = false,
                CreateNoWindow = !cli
            };
            if (cli)
            {
                psi.RedirectStandardOutput = true;
                psi.RedirectStandardError = true;
                psi.StandardOutputEncoding = Encoding.UTF8;
                psi.StandardErrorEncoding = Encoding.UTF8;
            }
            using (var p = Process.Start(psi))
            {
                try
                {
                    string diag = Path.Combine(Path.GetTempPath(), "XuVisionStudio_Ruby_launcher.log");
                    File.WriteAllText(diag, "ruby=" + ruby + "\r\nscript=" + script + "\r\nargs=" + psi.Arguments + "\r\npid=" + p.Id + "\r\n", Encoding.UTF8);
                }
                catch { }
                if (!cli) return 0;
                AttachConsole(-1);
                string output = p.StandardOutput.ReadToEnd();
                string err = p.StandardError.ReadToEnd();
                p.WaitForExit();
                try
                {
                    string log = Path.Combine(Path.GetTempPath(), "XuVisionStudio_Ruby_cli.log");
                    File.WriteAllText(log, output + err, Encoding.UTF8);
                }
                catch { }
                Console.Out.Write(output);
                Console.Error.Write(err);
                return p.ExitCode;
            }
        }
        catch (Exception ex)
        {
            try
            {
                string diag = Path.Combine(Path.GetTempPath(), "XuVisionStudio_Ruby_launcher.log");
                File.AppendAllText(diag, "ERROR " + ex.ToString() + "\r\n", Encoding.UTF8);
            }
            catch { }
            try { AttachConsole(-1); } catch { }
            Console.Error.WriteLine("LAUNCHER_FAIL " + ex.Message);
            return 2;
        }
    }

    static string JoinArgs(string script, string[] args)
    {
        var sb = new StringBuilder();
        sb.Append(Quote(script));
        foreach (var a in args) sb.Append(' ').Append(Quote(a));
        return sb.ToString();
    }

    static string Quote(string s)
    {
        if (s == null) return "\"\"";
        return "\"" + s.Replace("\"", "\\\"") + "\"";
    }
}
