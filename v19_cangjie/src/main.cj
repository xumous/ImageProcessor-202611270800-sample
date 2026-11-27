// =============================================================================
// main.cj —— 程序入口：GUI / --self-test / --lut-test（作者：徐某）
// 不带参数时启动本地 HTTP 服务并打开浏览器；自检模式不开界面，方便没有显示器
// 的机器验收。徐某坚持所有模式共用同一条 engineRender 流水线，绝不走捷径。
// =============================================================================
package xuvision                                       // 同包

import std.net.*                                      // TCP 服务
import std.posix.*                                    // LibC

// 自检参数：与纯 C 版“电影青橙”保持一致，跨版本可比。
func selfTestParams(): XuParams {                       // 自检参数
    let p = XuParams()                                  // 默认
    p.contrast = 18.0; p.highlights = -25.0; p.shadows = 18.0; p.saturation = -8.0 // 影调
    p.filmStock = "kodak_portra_400"; p.filmStrength = 0.6 // 胶片
    p.grainEnabled = true; p.grainAmount = 14.0         // 颗粒
    p.vignetteEnabled = true; p.vignetteAmount = 22.0   // 暗角
    p.splitToneEnabled = true; p.splitShadowHue = 200.0; p.splitShadowSat = 22.0 // 分离色调
    p.splitHighlightHue = 35.0; p.splitHighlightSat = 18.0 // 高光分离
    return p                                            // 返回
}

// 入口：返回进程退出码。
main(): Int64 {                                         // 徐某写下入口
    if (!gdiplusInit()) {                               // 初始化 GDI+
        println("GDI+ 初始化失败")                      // 提示
        return 1                                        // 失败
    }
    let args = getArgsSafe()                            // 取命令行参数
    if (args.size >= 4 && args[1] == "--self-test") {   // 自检模式
        let input = args[2]                             // 输入
        let output = args[3]                            // 输出
        let sixteen = args.size >= 5 && args[4] == "--16bit" // 十六位
        let src = loadImage(input)                      // 读图
        if (!src.isValid()) {                           // 失败
            println("SELF_TEST_FAIL " + lastImageError()) // 标记
            xuLog("自检失败：" + lastImageError())      // 日志
            gdiplusShutdown()                           // 关闭
            return 2                                    // 退出码
        }
        let r = engineRender(src, selfTestParams(), false) // 跑管线
        let ok = engineSave(r.image, output, 95, sixteen) // 保存
        if (!ok) {                                      // 失败
            println("SELF_TEST_FAIL " + lastImageError()) // 标记
            gdiplusShutdown()                           // 关闭
            return 2                                    // 退出码
        }
        println("SELF_TEST_OK " + output + " " + r.image.w.toString() + " x " + r.image.h.toString()) // 成功
        xuLog("自检成功：" + output + "（" + r.image.w.toString() + "×" + r.image.h.toString() + "）") // 日志
        gdiplusShutdown()                               // 关闭
        return 0                                        // 成功
    }
    if (args.size >= 3 && args[1] == "--lut-test") {    // LUT 模式
        let ok = exportCube(selfTestParams(), args[2], 33) // 烘焙
        if (ok) {                                       // 成功
            println("LUT_TEST_OK " + args[2])           // 标记
            gdiplusShutdown()                           // 关闭
            return 0                                    // 成功
        }
        println("LUT_TEST_FAIL " + lastImageError())    // 失败
        gdiplusShutdown()                               // 关闭
        return 1                                        // 失败
    }
    // GUI 模式：加载设置，启动 HTTP 服务，打开浏览器。
    g_app.settings = settingsLoad()                     // 设置
    g_app.params = XuParams()                           // 默认参数
    let noBrowser = hasArg(args, "--no-browser")        // 是否禁止自动开浏览器
    var port: UInt16 = 18119                            // 起始端口
    if (hasArg(args, "--port")) { port = UInt16(parseIntSafe(argAfter(args, "--port"))) } // 自定义端口
    var started = false                                 // 是否启动成功
    var i: Int64 = 0                                    // 尝试次数
    while (i < 12) {                                    // 最多试十二个端口
        if (runServerOnce(port, noBrowser)) { started = true; break } // 成功
        port = UInt16(Int64(port) + 1)                  // 换端口
        i++                                             // 下一次
    }
    if (!started) {                                     // 全部失败
        println("无法绑定本地端口")                     // 提示
        gdiplusShutdown()                               // 关闭
        return 1                                        // 失败
    }
    gdiplusShutdown()                                   // 理论不会到达
    return 0                                            // 正常结束
}

// 取命令行参数：仓颉标准库的参数接口在 1.2.1 有差异，徐某用 Windows API 更稳。
foreign func GetCommandLineW(): CPointer<UInt16>       // 原始命令行
foreign func CommandLineToArgvW(cmd: CPointer<UInt16>, argc: CPointer<Int32>): CPointer<CPointer<UInt16>> // 拆分
foreign func LocalFree(ptr: CPointer<UInt8>): CPointer<UInt8> // 释放

// 解析命令行：返回字符串数组。
func getArgsSafe(): Array<String> {                      // 参数解析
    let countPtr = LibC.malloc<Int32>(count: 1)          // 参数个数
    let cmd = unsafe { GetCommandLineW() }               // 命令行
    let argv = unsafe { CommandLineToArgvW(cmd, countPtr) } // 拆分
    let n = Int64(unsafe { countPtr.read() })            // 数量
    unsafe { LibC.free(countPtr) }                       // 释放
    let out = Array<String>(n, repeat: "")               // 结果
    var i: Int64 = 0                                     // 游标
    while (i < n) {                                      // 逐个
        let p = unsafe { (argv + i).read() }             // 宽串指针
        out[i] = wideZ(p, 4096)                          // 转换
        i++                                              // 下一个
    }
    unsafe { LocalFree(CPointer<UInt8>(argv)) }          // 释放
    return out                                           // 返回
}

// 是否包含某参数。
func hasArg(args: Array<String>, name: String): Bool { // 查参数
    var i: Int64 = 0                                     // 游标
    while (i < args.size) {                              // 遍历
        if (args[i] == name) { return true }             // 命中
        i++                                              // 下一个
    }
    return false                                         // 未找到
}

// 取某参数后面的值。
func argAfter(args: Array<String>, name: String): String { // 参数值
    var i: Int64 = 0                                     // 游标
    while (i + 1 < args.size) {                          // 遍历
        if (args[i] == name) { return args[i + 1] }      // 命中
        i++                                              // 下一个
    }
    return ""                                            // 未找到
}

// 尝试启动一次服务：绑定失败返回 false，成功则永久循环。
func runServerOnce(port: UInt16, noBrowser: Bool): Bool { // 启动一次
    let server = TcpServerSocket(bindAt: port)           // 创建
    try { server.bind() } catch (e: Exception) { return false } // 绑定失败
    let url = "http://127.0.0.1:" + port.toString() + "/" // 地址
    xuLog("服务启动：" + url)                            // 日志
    println("XuVision Studio (Cangjie) listening at " + url) // 控制台提示
    if (!noBrowser) { openBrowser(url) }                 // 打开浏览器
    while (true) {                                        // 永久循环
        let client = server.accept()                      // 接受连接
        try {                                             // 捕获异常
            let req = readRequest(client)                 // 读请求
            handleRequest(req, client)                    // 路由
        } catch (e: Exception) {                          // 出错
            xuLog("请求失败：" + e.toString())            // 日志
        }
        try { client.close() } catch (e: Exception) { }   // 关闭
    }
    return true                                           // 不会到达
}

