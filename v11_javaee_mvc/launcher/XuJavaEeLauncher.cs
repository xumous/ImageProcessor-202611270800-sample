using System; // 基础类型：字符串、异常、控制台
using System.Collections.Generic; // 列表容器，保存 Java 参数
using System.Diagnostics; // 启动并管理 Tomcat / Java 子进程
using System.IO; // 读写 server.xml、日志与临时文件
using System.Net; // HTTP 自检用 HttpWebRequest
using System.Net.Sockets; // 端口占用检测
using System.Text; // UTF-8 编码
using System.Text.RegularExpressions; // 改写 server.xml 端口、解析 JSON id
using System.Threading; // 等待与休眠

/// <summary>
/// XuJavaEeLauncher —— 光影工坊 XuVision Studio JavaEE 版的原生启动器（作者：徐某）。
/// 徐某把 JDK 运行时、Tomcat 与 WAR 都放在 EXE 同级的 release 文件夹，
/// 双击后：选空闲端口 → 改写 server.xml → 启动 Tomcat → 等健康检查 → 开浏览器。
/// 另提供 --self-test / --lut-test / --server-test 三种无界面自检，方便构建脚本断言。
/// </summary>
internal static class XuJavaEeLauncher // 纯静态类，不需要实例
{
    private static readonly CookieContainer Cookies = new CookieContainer(); // 自检时保持会话 Cookie
    private static Process tomcatProcess; // Tomcat 进程句柄
    private static int currentPort = 18080; // 当前端口
    private static string releaseDir = ""; // release 根目录

    /// <summary>
    /// 程序入口：解析参数并分派。
    /// </summary>
    private static int Main(string[] args) // 返回退出码
    {
        Console.OutputEncoding = Encoding.UTF8; // 控制台 UTF-8，中文与 emoji 不乱码
        try // 全部异常都转成非零退出码
        {
            string exeDir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\'); // EXE 所在目录
            releaseDir = ResolveReleaseDir(exeDir); // 找到 release 根
            int port = 18080; // 默认端口
            bool noBrowser = false; // 是否禁止打开浏览器
            string selfIn = null, selfOut = null, lutOut = null; // 自检参数
            bool self16 = false; // 自检是否 16 位
            bool serverTest = false; // 是否服务自检
            for (int i = 0; i < args.Length; i++) // 逐参数
            {
                string a = args[i]; // 当前参数
                if (a == "--port" && i + 1 < args.Length) { port = int.Parse(args[++i]); } // 指定端口
                else if (a == "--no-browser") { noBrowser = true; } // 只启服务
                else if (a == "--self-test" && i + 2 < args.Length) { selfIn = args[++i]; selfOut = args[++i]; } // 管线自检
                else if (a == "--16bit") { self16 = true; } // 16 位
                else if (a == "--lut-test" && i + 1 < args.Length) { lutOut = args[++i]; } // LUT 自检
                else if (a == "--server-test") { serverTest = true; } // 服务自检
                else if (a == "--help" || a == "-h") { Usage(); return 0; } // 帮助
            }
            if (selfIn != null) // 管线自检
            {
                List<string> extra = new List<string>(); // Java 参数
                extra.Add("--self-test"); extra.Add(selfIn); extra.Add(selfOut); // 三个必需
                if (self16) extra.Add("--16bit"); // 可选 16 位
                return RunJavaMain(extra.ToArray()); // 调用 XuSelfTest
            }
            if (lutOut != null) // LUT 自检
            {
                return RunJavaMain(new string[] { "--lut-test", lutOut }); // 调用 XuSelfTest
            }
            if (serverTest) // 服务自检
            {
                return RunServerTest(); // 启动 Tomcat 并做真实 HTTP 请求
            }
            return RunGui(port, noBrowser); // 正常 GUI 路径
        }
        catch (Exception ex) // 未捕获异常
        {
            Console.Error.WriteLine("启动失败：" + ex.Message); // 提示
            Console.Error.WriteLine(ex.ToString()); // 堆栈给排错
            return 1; // 非零退出
        }
    }

    /// <summary>
    /// 打印用法。
    /// </summary>
    private static void Usage() // 帮助
    {
        Console.WriteLine("光影工坊 XuVision Studio JavaEE MVC 版（作者：徐某）"); // 标题
        Console.WriteLine("  XuVisionStudio_JavaEE.exe [--port 18080] [--no-browser]"); // 正常启动
        Console.WriteLine("  XuVisionStudio_JavaEE.exe --self-test <输入图> <输出图> [--16bit]"); // 管线自检
        Console.WriteLine("  XuVisionStudio_JavaEE.exe --lut-test <输出.cube>"); // LUT 自检
        Console.WriteLine("  XuVisionStudio_JavaEE.exe --server-test"); // HTTP 服务自检
    }

    /// <summary>
    /// 找到 release 根目录：EXE 同级 release 子目录，或 EXE 本身就在 release 里。
    /// </summary>
    private static string ResolveReleaseDir(string exeDir) // 路径解析
    {
        string candidate = Path.Combine(exeDir, "XuVisionStudio_JavaEE_release"); // dist 根下的 release
        if (Directory.Exists(Path.Combine(candidate, "runtime"))) { return candidate; } // 命中
        if (Directory.Exists(Path.Combine(exeDir, "runtime"))) { return exeDir; } // 已在 release 内
        return candidate; // 返回候选，后面会给出清晰错误
    }

    /// <summary>
    /// 找到 java.exe：优先随包 runtime，其次 JAVA_HOME。
    /// </summary>
    private static string FindJava() // Java 路径
    {
        string bundled = Path.Combine(releaseDir, "runtime", "bin", "java.exe"); // 随包运行时
        if (File.Exists(bundled)) { return bundled; } // 命中
        string home = Environment.GetEnvironmentVariable("JAVA_HOME"); // 系统 JDK
        if (!string.IsNullOrEmpty(home)) // 有 JAVA_HOME
        {
            string p = Path.Combine(home, "bin", "java.exe"); // 拼路径
            if (File.Exists(p)) { return p; } // 命中
        }
        return "java.exe"; // 交给 PATH
    }

    /// <summary>
    /// 端口是否可用。
    /// </summary>
    private static bool IsPortFree(int port) // 占用检测
    {
        try // 能绑定就算空闲
        {
            TcpListener listener = new TcpListener(IPAddress.Loopback, port); // 监听器
            listener.Start(); // 尝试
            listener.Stop(); // 立即释放
            return true; // 空闲
        }
        catch { return false; } // 被占用
    }

    /// <summary>
    /// 从起始端口开始找一个空闲端口。
    /// </summary>
    private static int FindFreePort(int start) // 自动换端口
    {
        for (int p = start; p < start + 50; p++) // 最多试 50 个
        {
            if (IsPortFree(p)) { return p; } // 找到
        }
        return start; // 都不行就原样交给 Tomcat 报错
    }

    /// <summary>
    /// 改写 Tomcat 的 server.xml：HTTP 端口、关闭端口。
    /// </summary>
    private static void ConfigureTomcat(string tomcatDir, int httpPort) // 配置
    {
        string path = Path.Combine(tomcatDir, "conf", "server.xml"); // 配置文件
        if (!File.Exists(path)) { throw new FileNotFoundException("缺少 Tomcat 配置：" + path); } // 检查
        string text = File.ReadAllText(path, Encoding.UTF8); // 读取
        text = Regex.Replace(text, "<Connector port=\"\\d+\" protocol=\"HTTP/1.1\"", "<Connector port=\"" + httpPort + "\" protocol=\"HTTP/1.1\""); // HTTP 端口
        int shutdownPort = FindFreePort(httpPort + 1); // 关闭端口也找空闲的
        text = Regex.Replace(text, "<Server port=\"\\d+\"", "<Server port=\"" + shutdownPort + "\""); // 改写关闭端口
        File.WriteAllText(path, text, new UTF8Encoding(false)); // 写回
    }

    /// <summary>
    /// 启动 Tomcat（Bootstrap start），返回进程句柄。
    /// </summary>
    private static Process StartTomcat(string tomcatDir, int port) // 启动
    {
        if (!Directory.Exists(tomcatDir)) { throw new DirectoryNotFoundException("缺少 Tomcat 目录：" + tomcatDir); } // 检查
        ConfigureTomcat(tomcatDir, port); // 先改端口
        string java = FindJava(); // Java 可执行文件
        string bin = Path.Combine(tomcatDir, "bin"); // bin 目录
        string classPath = Path.Combine(bin, "bootstrap.jar") + ";" + Path.Combine(bin, "tomcat-juli.jar"); // 启动 classpath
        string temp = Path.Combine(tomcatDir, "temp"); // 临时目录
        Directory.CreateDirectory(temp); // 确保存在
        string logFile = Path.Combine(tomcatDir, "logs", "javaee_launcher_console.log"); // 控制台日志
        Directory.CreateDirectory(Path.Combine(tomcatDir, "logs")); // 日志目录
        StringBuilder arg = new StringBuilder(); // 参数拼接
        arg.Append("-Dcatalina.home=").Append(Q(tomcatDir)).Append(' '); // catalina.home
        arg.Append("-Dcatalina.base=").Append(Q(tomcatDir)).Append(' '); // catalina.base
        arg.Append("-Djava.io.tmpdir=").Append(Q(temp)).Append(' '); // 临时目录
        arg.Append("-Dfile.encoding=UTF-8 "); // 文件编码
        arg.Append("-Djava.util.logging.config.file=").Append(Q(Path.Combine(tomcatDir, "conf", "logging.properties"))).Append(' '); // 日志配置
        arg.Append("-Djava.util.logging.manager=org.apache.juli.ClassLoaderLogManager "); // JULI 管理器
        arg.Append("-classpath ").Append(Q(classPath)).Append(' '); // classpath
        arg.Append("org.apache.catalina.startup.Bootstrap start"); // 启动类与命令
        ProcessStartInfo psi = new ProcessStartInfo(); // 进程配置
        psi.FileName = java; // java.exe
        psi.Arguments = arg.ToString(); // 参数
        psi.WorkingDirectory = tomcatDir; // 工作目录
        psi.UseShellExecute = false; // 不用 shell
        psi.CreateNoWindow = true; // 不弹新窗口
        psi.RedirectStandardOutput = true; // 捕获输出
        psi.RedirectStandardError = true; // 捕获错误
        psi.EnvironmentVariables["CATALINA_HOME"] = tomcatDir; // 环境变量
        psi.EnvironmentVariables["CATALINA_BASE"] = tomcatDir; // 环境变量
        psi.EnvironmentVariables["CATALINA_TMPDIR"] = temp; // 环境变量
        psi.EnvironmentVariables["JAVA_HOME"] = Path.GetDirectoryName(Path.GetDirectoryName(java)); // 环境变量
        Process process = new Process(); // 进程对象
        process.StartInfo = psi; // 应用配置
        StreamWriter log = new StreamWriter(logFile, true, new UTF8Encoding(false)); // 追加日志
        log.AutoFlush = true; // 立即落盘
        process.OutputDataReceived += (s, e) => { if (e.Data != null) { try { log.WriteLine(e.Data); } catch { } } }; // 输出入日志
        process.ErrorDataReceived += (s, e) => { if (e.Data != null) { try { log.WriteLine(e.Data); } catch { } } }; // 错误入日志
        process.Start(); // 启动
        process.BeginOutputReadLine(); // 异步读输出
        process.BeginErrorReadLine(); // 异步读错误
        return process; // 返回
    }

    /// <summary>
    /// 健康检查：轮询 /api/health，最多约两分钟。
    /// </summary>
    private static bool WaitForHealth(int port, int attempts) // 等待
    {
        string url = "http://127.0.0.1:" + port + "/XuVisionStudio/api/health"; // 健康端点
        for (int i = 0; i < attempts; i++) // 轮询
        {
            try // 请求可能失败
            {
                string text = HttpGet(url); // GET
                if (text != null && text.Contains("\"ok\":true")) { return true; } // 成功
            }
            catch { } // 继续等
            Thread.Sleep(500); // 半秒
        }
        return false; // 超时
    }

    /// <summary>
    /// 结束 Tomcat 进程树。
    /// </summary>
    private static void StopTomcat(Process process) // 停止
    {
        if (process == null) { return; } // 没有
        try // 尽力而为
        {
            if (!process.HasExited) // 还活着
            {
                ProcessStartInfo psi = new ProcessStartInfo("taskkill", "/PID " + process.Id + " /T /F"); // 杀进程树
                psi.UseShellExecute = false; psi.CreateNoWindow = true; // 静默
                Process killer = Process.Start(psi); // 执行
                if (killer != null) { killer.WaitForExit(8000); } // 等待
            }
        }
        catch { } // 忽略
    }

    /// <summary>
    /// 正常 GUI：启动 Tomcat、打开浏览器、保持前台。
    /// </summary>
    private static int RunGui(int requestedPort, bool noBrowser) // 主路径
    {
        string tomcatDir = Path.Combine(releaseDir, "tomcat10"); // Tomcat 目录
        if (!File.Exists(Path.Combine(tomcatDir, "bin", "bootstrap.jar"))) // 检查
        {
            Console.Error.WriteLine("找不到发布包：" + releaseDir); // 提示
            Console.Error.WriteLine("请把 XuVisionStudio_JavaEE_release 文件夹与 EXE 放在同一目录。"); // 说明
            return 1; // 失败
        }
        currentPort = IsPortFree(requestedPort) ? requestedPort : FindFreePort(requestedPort + 1); // 选端口
        Console.WriteLine("光影工坊 XuVision Studio JavaEE · 作者徐某"); // 横幅
        Console.WriteLine("正在启动 Tomcat，端口 " + currentPort + " …"); // 提示
        tomcatProcess = StartTomcat(tomcatDir, currentPort); // 启动
        AppDomain.CurrentDomain.ProcessExit += (s, e) => StopTomcat(tomcatProcess); // 退出时清理
        Console.CancelKeyPress += (s, e) => { e.Cancel = true; StopTomcat(tomcatProcess); Environment.Exit(0); }; // Ctrl+C 清理
        bool ok = WaitForHealth(currentPort, 240); // 等待就绪
        if (!ok) // 超时
        {
            Console.Error.WriteLine("Tomcat 未在预期时间内就绪，请查看 " + Path.Combine(tomcatDir, "logs", "javaee_launcher_console.log")); // 提示
            StopTomcat(tomcatProcess); // 清理
            return 1; // 失败
        }
        string url = "http://127.0.0.1:" + currentPort + "/XuVisionStudio/"; // 应用地址
        Console.WriteLine("服务已就绪：" + url); // 输出
        Console.WriteLine("按 Ctrl+C 停止服务。"); // 说明
        if (!noBrowser) // 需要开浏览器
        {
            try { Process.Start(url); } catch (Exception ex) { Console.WriteLine("无法自动打开浏览器：" + ex.Message); } // 尽力
        }
        while (true) { Thread.Sleep(1000); } // 保持前台
    }

    /// <summary>
    /// 调 Java 自检主类，继承控制台输出。
    /// </summary>
    private static int RunJavaMain(string[] extraArgs) // 自检
    {
        string classes = Path.Combine(releaseDir, "lib", "classes"); // 引擎与自检类
        if (!Directory.Exists(classes)) { Console.Error.WriteLine("缺少 lib/classes：" + classes); return 1; } // 检查
        StringBuilder arg = new StringBuilder(); // 参数
        arg.Append("-Dfile.encoding=UTF-8 "); // 编码
        arg.Append("-Djava.awt.headless=true "); // 无界面
        arg.Append("-cp ").Append(Q(classes)).Append(' '); // classpath
        arg.Append("xuvision.web.XuSelfTest"); // 主类
        foreach (string a in extraArgs) { arg.Append(' ').Append(Q(a)); } // 逐个参数
        ProcessStartInfo psi = new ProcessStartInfo(); // 配置
        psi.FileName = FindJava(); // java
        psi.Arguments = arg.ToString(); // 参数
        psi.UseShellExecute = false; // 不用 shell
        psi.CreateNoWindow = false; // 继承当前控制台
        Process p = Process.Start(psi); // 启动
        p.WaitForExit(); // 等待
        return p.ExitCode; // 返回退出码
    }

    /// <summary>
    /// 服务自检：启动 Tomcat，依次请求健康、演示、预览、导出、预设、状态。
    /// </summary>
    private static int RunServerTest() // HTTP 自检
    {
        string tomcatDir = Path.Combine(releaseDir, "tomcat10"); // Tomcat
        if (!File.Exists(Path.Combine(tomcatDir, "bin", "bootstrap.jar"))) { Console.Error.WriteLine("找不到 Tomcat：" + tomcatDir); return 1; } // 检查
        int port = FindFreePort(18380); // 自检专用端口段
        Console.WriteLine("SERVER_TEST 启动 Tomcat，端口 " + port + " …"); // 提示
        Process process = StartTomcat(tomcatDir, port); // 启动
        try // 无论成败都要停
        {
            if (!WaitForHealth(port, 240)) { Console.Error.WriteLine("SERVER_TEST_FAIL 健康检查超时"); return 1; } // 等就绪
            string baseUrl = "http://127.0.0.1:" + port + "/XuVisionStudio"; // 基地址
            string health = HttpGet(baseUrl + "/api/health"); // 健康
            if (health == null || !health.Contains("\"ok\":true")) { Console.Error.WriteLine("SERVER_TEST_FAIL health"); return 1; } // 检查
            string demo = HttpGet(baseUrl + "/api/demo"); // 演示图上传
            Match m = Regex.Match(demo, "\"id\"\\s*:\\s*\"([0-9a-fA-F]{16})\""); // 取 id
            if (!m.Success) { Console.Error.WriteLine("SERVER_TEST_FAIL 演示图：" + demo); return 1; } // 检查
            string id = m.Groups[1].Value; // id
            byte[] preview = PostJsonBytes(baseUrl + "/api/preview", "{\"id\":\"" + id + "\",\"params\":{},\"previewMaxEdge\":800}"); // JPEG 预览
            if (preview.Length < 1000 || preview[0] != 0xFF || preview[1] != 0xD8) { Console.Error.WriteLine("SERVER_TEST_FAIL preview " + preview.Length); return 1; } // JPEG 魔数
            byte[] png = PostJsonBytes(baseUrl + "/api/export", "{\"id\":\"" + id + "\",\"params\":{},\"format\":\"png\"}"); // PNG 导出
            if (png.Length < 1000 || png[0] != 0x89 || png[1] != 0x50) { Console.Error.WriteLine("SERVER_TEST_FAIL png " + png.Length); return 1; } // PNG 魔数
            byte[] tif = PostJsonBytes(baseUrl + "/api/export", "{\"id\":\"" + id + "\",\"params\":{},\"format\":\"tif\",\"bit16\":true}"); // 16 位 TIFF
            if (tif.Length < 1000 || tif[0] != (byte)'I' || tif[1] != (byte)'I') { Console.Error.WriteLine("SERVER_TEST_FAIL tiff16 " + tif.Length); return 1; } // TIFF 小端魔数
            byte[] cubeBytes = PostJsonBytes(baseUrl + "/api/export", "{\"id\":\"" + id + "\",\"params\":{},\"format\":\"cube\"}"); // LUT
            string cube = Encoding.UTF8.GetString(cubeBytes); // 文本
            if (!cube.Contains("LUT_3D_SIZE 33")) { Console.Error.WriteLine("SERVER_TEST_FAIL cube"); return 1; } // 检查
            string save = PostJson(baseUrl + "/api/preset", "{\"op\":\"save\",\"name\":\"server-test\",\"params\":{\"exposure\":0.25}}"); // 保存预设
            if (save == null || !save.Contains("\"ok\":true")) { Console.Error.WriteLine("SERVER_TEST_FAIL preset save " + save); return 1; } // 检查
            string list = HttpGet(baseUrl + "/api/preset"); // 预设列表
            if (list == null || !list.Contains("server-test")) { Console.Error.WriteLine("SERVER_TEST_FAIL preset list"); return 1; } // 检查
            string got = PostJson(baseUrl + "/api/preset", "{\"op\":\"get\",\"name\":\"server-test\"}"); // 往返取参数
            if (got == null || !got.Contains("\"params\"") || !got.Contains("exposure")) { Console.Error.WriteLine("SERVER_TEST_FAIL preset get"); return 1; } // 检查
            string del = PostJson(baseUrl + "/api/preset", "{\"op\":\"delete\",\"name\":\"server-test\"}"); // 清理
            if (del == null || !del.Contains("\"ok\":true")) { Console.Error.WriteLine("SERVER_TEST_FAIL preset delete"); return 1; } // 检查
            string st = HttpGet(baseUrl + "/api/state"); // 状态
            if (st == null || !st.Contains("\"ok\":true")) { Console.Error.WriteLine("SERVER_TEST_FAIL state"); return 1; } // 检查
            Console.WriteLine("SERVER_TEST_OK preview=" + preview.Length + "B png=" + png.Length + "B tiff16=" + tif.Length + "B cube=" + cubeBytes.Length + "B preset=roundtrip"); // 成功行
            return 0; // 成功
        }
        finally // 收尾
        {
            StopTomcat(process); // 停止 Tomcat
            Thread.Sleep(1200); // 给 taskkill 一点时间
        }
    }

    /// <summary>
    /// 同步 GET 文本。
    /// </summary>
    private static string HttpGet(string url) // GET
    {
        HttpWebRequest req = (HttpWebRequest)WebRequest.Create(url); // 请求
        req.CookieContainer = Cookies; // 会话
        req.Timeout = 20000; // 超时
        req.ReadWriteTimeout = 20000; // 读写超时
        using (HttpWebResponse resp = (HttpWebResponse)req.GetResponse()) // 响应
        using (Stream s = resp.GetResponseStream()) // 流
        using (StreamReader r = new StreamReader(s, Encoding.UTF8)) // 文本
        {
            return r.ReadToEnd(); // 读完
        }
    }

    /// <summary>
    /// 同步 POST JSON，返回文本。
    /// </summary>
    private static string PostJson(string url, string json) // POST 文本
    {
        using (HttpWebResponse resp = PostJsonResponse(url, json)) // 响应
        using (Stream s = resp.GetResponseStream()) // 流
        using (StreamReader r = new StreamReader(s, Encoding.UTF8)) // 文本
        {
            return r.ReadToEnd(); // 读完
        }
    }

    /// <summary>
    /// 同步 POST JSON，返回二进制。
    /// </summary>
    private static byte[] PostJsonBytes(string url, string json) // POST 二进制
    {
        using (HttpWebResponse resp = PostJsonResponse(url, json)) // 响应
        using (Stream s = resp.GetResponseStream()) // 流
        using (MemoryStream ms = new MemoryStream()) // 内存
        {
            byte[] buf = new byte[16384]; // 缓冲
            int n; // 读取数
            while ((n = s.Read(buf, 0, buf.Length)) > 0) { ms.Write(buf, 0, n); } // 循环
            return ms.ToArray(); // 返回
        }
    }

    /// <summary>
    /// 发 POST JSON，返回响应对象。
    /// </summary>
    private static HttpWebResponse PostJsonResponse(string url, string json) // 公共 POST
    {
        byte[] body = Encoding.UTF8.GetBytes(json); // 请求体
        HttpWebRequest req = (HttpWebRequest)WebRequest.Create(url); // 请求
        req.Method = "POST"; // 方法
        req.ContentType = "application/json; charset=utf-8"; // 类型
        req.CookieContainer = Cookies; // 会话
        req.Timeout = 30000; // 超时
        req.ReadWriteTimeout = 120000; // 渲染可能慢
        req.ContentLength = body.Length; // 长度
        using (Stream s = req.GetRequestStream()) { s.Write(body, 0, body.Length); } // 写入
        return (HttpWebResponse)req.GetResponse(); // 返回响应（调用方释放）
    }

    /// <summary>
    /// 给命令行参数加引号。
    /// </summary>
    private static string Q(string s) // 引号
    {
        if (s == null) { return "\"\""; } // 空
        return "\"" + s.Replace("\"", "\\\"") + "\""; // 包起来
    }
}
