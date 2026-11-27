' =============================================================================
' Program.vb —— 程序入口：GUI / 自检 / LUT 烘焙 三种模式（作者：徐某）
' 说明：带 --self-test 时无界面跑完整胶片管线，方便没有显示器的机器验证；
'       带 --lut-test 时生成 .cube；否则正常打开主窗口。徐某把三种入口
'       都塞进同一个 Main，是为了让单文件发布只有一条启动路径，少出错。
' =============================================================================
Imports System                                    ' 基础类型：DateTime、Environment、AppDomain 等
Imports System.Drawing                            ' Rectangle 等 GDI+ 类型
Imports System.IO                                 ' Path、File、Directory 等文件操作
Imports System.Windows.Forms                      ' Application、HighDpiMode 等 WinForms 入口

''' <summary>程序入口模块：VB 的 Main 必须放在 Module 里，徐某照办。</summary>
Public Module Program                            ' 模块里的成员都是共享的，不用实例化
    ''' <summary>MTA/STA 标记：WinForms 必须 STA，否则剪贴板与拖放会闹脾气。</summary>
    <STAThread>
    Public Function Main(args As String()) As Integer   ' 返回整数给命令行，0 表示成功
        ' 先挂一个全局异常出口：崩溃时至少把原因写进日志，别让用户只看到“已停止工作”。
        AddHandler AppDomain.CurrentDomain.UnhandledException,
            Sub(s, e)
                Try
                    ' 日志目录固定在 %USERPROFILE%\XuVisionStudio\logs，徐某喜欢可预期的路径。
                    Dim dir As String = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "XuVisionStudio", "logs")
                    Directory.CreateDirectory(dir)               ' 目录不存在就创建
                    ' 追加写入：时间戳 + 未处理异常全文。
                    File.AppendAllText(Path.Combine(dir, "xu_vision.log"), DateTime.Now.ToString("s") & "  未处理异常：" & e.ExceptionObject.ToString() & vbCrLf)
                Catch
                    ' 日志都写不进去也没办法，悄悄吞掉，不能让异常处理再抛异常。
                End Try
            End Sub
        Try
            ' 模式一：--self-test 输入 输出 [--16bit]，无界面渲染一张图。
            If args.Length >= 3 AndAlso args(0) = "--self-test" Then
                Dim input As String = args(1)                    ' 输入文件
                Dim output As String = args(2)                   ' 输出文件
                Dim sixteen As Boolean = args.Length >= 4 AndAlso args(3) = "--16bit"   ' 是否 16 位 TIFF
                Dim src As XuBitmap = XuBitmap.FromFile(input)   ' 读图（含 RAW 兜底）
                Dim p As XuParams = XuParamsSelfTest()           ' 自检参数（电影青橙风）
                Dim ignored As Rectangle = Rectangle.Empty       ' VB 没有 discard，先给个占位变量
                Dim rendered As XuBitmap = XuEngine.RenderPipeline(src, p, False, ignored)   ' 跑完整管线
                If sixteen Then
                    XuEngine.SaveTiff16(rendered, output)        ' 手写 16 位 TIFF
                Else
                    ' 常规保存：按输出扩展名判断格式，JPEG 用 95 质量。
                    rendered.Save(output, Path.GetExtension(output).TrimStart("."c).ToLowerInvariant(), 95)
                End If
                ' 打上机器可读的成功标记，父进程/脚本靠它判断结果。
                Console.WriteLine("SELF_TEST_OK " & output & " " & rendered.Width & "x" & rendered.Height)
                Return 0                                         ' 成功退出
            End If
            ' 模式二：--lut-test 输出.cube，烘焙 33³ 色彩查找表。
            If args.Length >= 2 AndAlso args(0) = "--lut-test" Then
                Dim path As String = args(1)                     ' 输出路径
                Dim p As XuParams = XuParamsSelfTest()           ' 与自检同一套参数
                Dim errMsg As String = Nothing                   ' 错误信息（ByRef）
                Dim ok As Boolean = XuEngine.ExportCubeLut(p, path, 33, errMsg)   ' 烘焙 LUT
                Console.WriteLine(If(ok, "LUT_TEST_OK " & path, "LUT_TEST_FAIL " & errMsg))   ' 结果标记
                Return If(ok, 0, 1)                              ' 成功 0，失败 1
            End If
        Catch ex As Exception
            ' 自检/LUT 模式出任何异常，都给出 FAIL 标记并返回 2，方便脚本区分。
            Console.WriteLine("SELF_TEST_FAIL " & ex.ToString())
            Return 2
        End Try
        ' 模式三：正常 GUI。高 DPI、视觉样式、兼容文本渲染三件套先摆好。
        Application.SetHighDpiMode(HighDpiMode.PerMonitorV2)   ' 每屏 DPI 感知，4K 屏不糊
        Application.EnableVisualStyles()                        ' 启用系统视觉样式
        Application.SetCompatibleTextRenderingDefault(False)    ' 现代 GDI 文本渲染
        Dim initial As String = Nothing                         ' 启动时可选打开一个文件
        If args.Length >= 1 AndAlso File.Exists(args(0)) Then initial = args(0)   ' 命令行首个参数是文件就打开
        Application.Run(New XuMainForm(initial))                ' 进入消息循环
        Return 0                                                ' 正常退出
    End Function

    ''' <summary>自检专用参数：电影青橙 + 完整胶片链，覆盖面足够广。</summary>
    Private Function XuParamsSelfTest() As XuParams
        Dim p As New XuParams()                     ' 从默认参数出发
        p.Contrast = 18.0                           ' 对比度：让影调立起来
        p.Highlights = -25.0                        ' 压高光：模拟负片肩部
        p.ShadowAdj = 18.0                          ' 提阴影：暗部有细节
        p.Saturation = -8.0                         ' 略降饱和：电影感
        p.FilmStock = "kodak_portra_400"            ' 柯达 Portra 400 负片
        p.FilmStrength = 0.6                        ' 胶片强度 60%，保留数字底子
        p.GrainEnabled = True                       ' 开颗粒
        p.GrainAmount = 14.0                        ' 颗粒量中等偏轻
        p.VignetteEnabled = True                    ' 开暗角
        p.VignetteAmount = 22.0                     ' 暗角强度 22
        p.SplitToneEnabled = True                   ' 开分离色调
        p.SplitShadowHue = 200                      ' 阴影偏青蓝
        p.SplitShadowSat = 22                       ' 阴影染色 22
        p.SplitHighlightHue = 35                    ' 高光偏橙
        p.SplitHighlightSat = 18                    ' 高光染色 18
        Return p                                    ' 交给调用方
    End Function
End Module
