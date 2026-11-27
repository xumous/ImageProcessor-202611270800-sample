// =============================================================================
// xu_ui.cj —— 浏览器界面、HTTP 服务、状态管理、全部 API（作者：徐某）
// 路线 B：仓颉自己起 std.net 服务，浏览器负责画界面；像素算法全部在仓颉里，
// 图像编解码交给 GDI+。徐某把 HTML/CSS/JS 也内嵌进 EXE，保证单文件分发。
// =============================================================================
package xuvision                                       // 同包

import std.net.*                                       // TCP 服务
import std.collection.*                                // 容器
import std.posix.*                                     // LibC
import std.fs.*                                        // 文件
import std.math.*                                      // 数学

// 目录枚举：仓颉 1.2.1 没有公开的目录遍历函数，徐某借 PowerShell 列文件，
// 输出统一 UTF-8，中文文件名也不会乱码；只读，不修改任何文件。
foreign func system(cmd: CString): Int32               // 执行命令并等待
foreign func WinExec(cmd: CString, show: UInt32): UInt32 // 打开浏览器

// 宽字符串读到零为止：命令行参数与文件枚举都要用。
public func wideZ(ptr: CPointer<UInt16>, maxLen: Int64): String { // 宽串转 UTF-8
    var len: Int64 = 0                                   // 长度
    while (len < maxLen) {                               // 扫描
        if (unsafe { (ptr + len).read() } == 0) { break } // 遇零停止
        len++                                            // 前进
    }
    if (len == 0) { return "" }                          // 空串
    return fromWide(ptr, len)                            // 复用转换
}

// 列出目录内所有图片：支持常见格式与 RAW，按文件名排序。
public func listImageFiles(dir: String): ArrayList<String> { // 目录图片
    let list = ArrayList<String>()                       // 结果
    if (!dirExists(dir)) { return list }                  // 目录不存在
    if (!dirExists(tempDir())) { makeDirs(tempDir()) }    // 临时目录
    let tmp = tempDir() + "\\dir_" + nowMs().toString() + ".txt" // 输出文件
    let safeDir = dir.replace("'", "''")                 // 单引号转义
    let cmd = "powershell -NoProfile -Command \"Get-ChildItem -LiteralPath '" + safeDir + "' -File | ForEach-Object { $_.FullName } | Out-File -FilePath '" + tmp + "' -Encoding utf8\"" // 命令
    let cs = unsafe { LibC.mallocCString(cmd) }            // C 字符串
    unsafe { system(cs) }                                // 执行
    unsafe { LibC.free(cs) }                             // 释放
    let raw = readBytes(tmp)                             // 读输出字节
    var start: Int64 = 0                                 // 跳过 UTF-8 BOM
    if (raw.size >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) { start = 3 } // 有 BOM
    let text = String.fromUtf8(raw[start..raw.size])     // 解码
    deleteFile(tmp)                                      // 删临时
    let lines = text.split("\n")                         // 分行
    var i: Int64 = 0                                     // 游标
    while (i < lines.size) {                             // 逐行
        let path = trimAsciiExt(lines[i])                // 去回车
        if (path.size > 0) {                             // 有效
            let ext = extName(path)                      // 扩展名
            let okExt = ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "bmp" || ext == "gif" || ext == "tif" || ext == "tiff" || ext == "ico" || ext == "tga" || ext == "pnm" || ext == "ppm" || ext == "pgm" || ext == "webp" || ext == "arw" || ext == "nef" || ext == "dng" || ext == "cr2" || ext == "cr3" || ext == "raf" || ext == "orf" || ext == "rw2" || ext == "pef" // 图片扩展名
            if (okExt) { list.add(path) }                // 追加完整路径
        }
        i++                                              // 下一行
    }
    list.sort()                                          // 排序
    return list                                          // 返回
}

// HTTP 请求：方法、路径、查询串、正文。
class HttpReq {                                         // 请求
    public var method: String = "GET"                   // 方法
    public var path: String = "/"                       // 路径
    public var query: String = ""                       // 查询串
    public var body: Array<UInt8> = Array<UInt8>(0, repeat: 0) // 正文
}

// 应用状态：单例，HTTP 线程与渲染共用。
class AppState {                                        // 状态
    public var settings: XuSettings = XuSettings()      // 设置
    public var params: XuParams = XuParams()            // 当前参数
    public var source: XuImage = XuImage(1, 1)          // 原图
    public var sourcePath: String = ""                  // 原图路径
    public var previewBase: XuImage = XuImage(1, 1)     // 预览基准
    public var previewPng: Array<UInt8> = Array<UInt8>(0, repeat: 0) // 预览 PNG
    public var originalPng: Array<UInt8> = Array<UInt8>(0, repeat: 0) // 原图预览 PNG
    public var histogram: XuHistogram = XuHistogram()   // 直方图
    public var exif: ExifInfo = ExifInfo()              // EXIF
    public var files: ArrayList<String> = ArrayList<String>() // 文件列表
    public var currentIndex: Int64 = 0                  // 当前序号
    public var elapsed: Float64 = 0.0                   // 渲染耗时
    public var lastMessage: String = ""                 // 状态提示
    public var face: XuRect = XuRect()                  // 人脸
}

// 全局状态：徐某只保留一个实例。
var g_app = AppState()                                  // 单例

// 刷新预览基准：按设置的长边缩小原图。
func refreshPreviewBase(): Unit {                       // 预览基准
    if (!g_app.source.isValid()) { return }             // 无图
    g_app.previewBase = fitPreview(g_app.source, g_app.settings.previewEdge) // 缩小
}

// 渲染预览：跑完整管线并生成 PNG 字节。
func renderPreview(): Unit {                            // 渲染预览
    if (!g_app.previewBase.isValid()) { return }        // 无图
    let r = engineRender(g_app.previewBase, g_app.params, true) // 跑管线
    g_app.elapsed = r.elapsedMs                         // 耗时
    g_app.face = r.face                                 // 人脸
    g_app.histogram = computeHistogram(r.image)         // 直方图
    makeDirs(tempDir())                                 // 临时目录
    let path = tempDir() + "\\preview.png"              // 预览文件
    saveImage(r.image, path, "png", 95)                 // 保存 PNG
    g_app.previewPng = readBytes(path)                  // 读回字节
    g_app.lastMessage = "预览 " + r.image.w.toString() + "×" + r.image.h.toString() // 提示
}

// 打开一张图片：更新文件列表、EXIF、预览。
func openImagePath(path: String): Bool {                // 打开
    let img = loadImage(path)                           // 载入
    if (!img.isValid()) { g_app.lastMessage = lastImageError(); return false } // 失败
    g_app.source = img                                  // 保存原图
    g_app.sourcePath = path                             // 路径
    g_app.exif = readExif(path)                         // EXIF
    g_app.exif.width = img.w                            // 宽
    g_app.exif.height = img.h                           // 高
    g_app.files = listImageFiles(dirName(path))         // 同目录文件
    var i: Int64 = 0                                    // 找当前
    while (i < g_app.files.size) {                      // 遍历
        if (g_app.files[i] == path) { g_app.currentIndex = i } // 命中
        i++                                             // 下一个
    }
    settingsAddRecent(g_app.settings, path)             // 最近文件
    settingsSave(g_app.settings)                        // 保存设置
    g_app.params = XuParams()                           // 新图恢复默认参数
    g_app.previewBase = fitPreview(img, g_app.settings.previewEdge) // 预览基准
    let origPath = tempDir() + "\\original.png"         // 原图预览文件
    saveImage(g_app.previewBase, origPath, "png", 95)   // 保存
    g_app.originalPng = readBytes(origPath)             // 读回
    renderPreview()                                     // 渲染
    xuLog("打开：" + path)                             // 日志
    return true                                         // 成功
}

// 百分比解码：处理上传文件名里的中文与空格。
func urlDecode(s: String): String {                     // URL 解码
    let b = s.toArray()                                 // 字节
    let out = ArrayList<UInt8>()                        // 结果
    var i: Int64 = 0                                    // 游标
    while (i < b.size) {                                // 扫描
        if (b[i] == 0x25 && i + 2 < b.size) {           // 百分号
            let hi = hexVal(b[i + 1])                   // 高位
            let lo = hexVal(b[i + 2])                   // 低位
            if (hi >= 0 && lo >= 0) { out.add(UInt8(hi * 16 + lo)); i += 3; continue } // 解码
        }
        if (b[i] == 0x2B) { out.add(0x20) } else { out.add(b[i]) } // 加号转空格
        i++                                             // 前进
    }
    let arr = Array<UInt8>(out.size, repeat: 0)         // 转数组
    i = 0                                               // 拷贝
    while (i < out.size) { arr[i] = out[i]; i++ }       // 逐字节
    return String.fromUtf8(arr)                         // 返回
}

// 十六进制字符转值。
func hexVal(c: UInt8): Int64 {                          // 十六进制
    if (c >= 0x30 && c <= 0x39) { return Int64(c - 0x30) } // 数字
    if (c >= 0x41 && c <= 0x46) { return Int64(c - 0x41 + 10) } // 大写
    if (c >= 0x61 && c <= 0x66) { return Int64(c - 0x61 + 10) } // 小写
    return -1                                           // 非法
}

// 取查询参数：简单 key=value&key2=value2。
func queryParam(q: String, key: String): String {       // 查询参数
    let parts = q.split("&")                            // 分组
    var i: Int64 = 0                                    // 游标
    while (i < parts.size) {                            // 逐个
        let kv = parts[i].split("=")                    // 键值
        if (kv.size >= 2 && kv[0] == key) { return urlDecode(kv[1]) } // 命中
        i++                                             // 下一个
    }
    return ""                                           // 未找到
}

// 读请求：从 socket 读到完整头与正文。
func readRequest(client: TcpSocket): HttpReq {          // 读请求
    let req = HttpReq()                                 // 结果
    let all = ArrayList<UInt8>()                        // 全部字节
    let buf = Array<UInt8>(16384, repeat: 0)            // 读缓冲
    var headerEnd: Int64 = -1                           // 头结束位置
    var contentLength: Int64 = 0                        // 正文长度
    while (true) {                                      // 循环读
        let n = client.read(buf)                        // 一次读
        if (n <= 0) { break }                           // 关闭
        var i: Int64 = 0                                // 拷贝
        while (i < n) { all.add(buf[i]); i++ }          // 追加
        if (headerEnd < 0) {                            // 还没找到头结束
            headerEnd = indexOfSeq(all, 0x0D, 0x0A, 0x0D, 0x0A) // 找空行
            if (headerEnd >= 0) {                       // 找到
                let head = bytesToAscii(all, 0, headerEnd) // 头部文本
                let lines = head.split("\r\n")          // 分行
                if (lines.size > 0) {                   // 请求行
                    let parts = lines[0].split(" ")     // 拆分
                    if (parts.size >= 2) {              // 合法
                        req.method = parts[0]           // 方法
                        let target = parts[1]           // 目标
                        let qpos = indexOfChar(target, 0x3F) // 查询位置
                        if (qpos >= 0) {                // 有查询
                            req.path = target[0..qpos]   // 路径
                            req.query = target[qpos + 1..target.size] // 查询
                        } else { req.path = target }    // 无查询
                    }
                }
                var k: Int64 = 0                        // 扫头字段
                while (k < lines.size) {                // 逐行
                    let low = lowerAscii(lines[k])      // 小写
                    if (low.startsWith("content-length:")) { // 长度
                        contentLength = Int64(parseIntSafe(trimAsciiExt(lines[k][15..lines[k].size]))) // 解析
                    }
                    k++                                 // 下一行
                }
            }
        }
        if (headerEnd >= 0) {                           // 头完整
            let bodyHave = all.size - (headerEnd + 4)   // 已有正文
            if (bodyHave >= contentLength) { break }    // 读完
        }
        if (all.size > 64 * 1024 * 1024) { break }      // 防御超大请求
    }
    if (headerEnd >= 0) {                               // 截取正文
        let bodyLen = all.size - (headerEnd + 4)        // 正文长度
        let body = Array<UInt8>(bodyLen, repeat: 0)     // 正文数组
        var i: Int64 = 0                                // 拷贝
        while (i < bodyLen) { body[i] = all[headerEnd + 4 + i]; i++ } // 逐字节
        req.body = body                                 // 保存
    }
    return req                                          // 返回
}

// 在字节列表里找四字节序列。
func indexOfSeq(a: ArrayList<UInt8>, b0: UInt8, b1: UInt8, b2: UInt8, b3: UInt8): Int64 { // 查找序列
    var i: Int64 = 0                                    // 游标
    while (i + 3 < a.size) {                            // 扫描
        if (a[i] == b0 && a[i + 1] == b1 && a[i + 2] == b2 && a[i + 3] == b3) { return i } // 命中
        i++                                             // 前进
    }
    return -1                                           // 未找到
}

// 字节区间转 ASCII 文本。
func bytesToAscii(a: ArrayList<UInt8>, start: Int64, end: Int64): String { // 字节转文本
    let arr = Array<UInt8>(end - start, repeat: 0)      // 临时
    var i: Int64 = 0                                    // 拷贝
    while (i < arr.size) { arr[i] = a[start + i]; i++ } // 逐字节
    return String.fromUtf8(arr)                         // 解码
}

// 解析整数：失败返回零。
func parseIntSafe(s: String): Int64 {                   // 解析整数
    var v: Int64 = 0                                    // 结果
    let b = s.toArray()                                 // 字节
    var i: Int64 = 0                                    // 游标
    while (i < b.size && b[i] >= 0x30 && b[i] <= 0x39) { v = v * 10 + Int64(b[i] - 0x30); i++ } // 累加
    return v                                            // 返回
}

// 发响应：头 + 正文，然后关闭连接。
func sendBytes(client: TcpSocket, status: String, ctype: String, body: Array<UInt8>, extra: String): Unit { // 发二进制
    let head = "HTTP/1.1 " + status + "\r\nContent-Type: " + ctype + "\r\nContent-Length: " + body.size.toString() + "\r\nCache-Control: no-store\r\nConnection: close\r\n" + extra + "\r\n" // 头
    client.write(head.toArray())                        // 写头
    if (body.size > 0) { client.write(body) }           // 写正文
}

// 发文本响应。
func sendText(client: TcpSocket, status: String, ctype: String, text: String): Unit { // 发文本
    sendBytes(client, status, ctype, text.toArray(), "") // 复用
}

// 发 JSON 响应。
func sendJson(client: TcpSocket, text: String): Unit {   // 发 JSON
    sendText(client, "200 OK", "application/json; charset=utf-8", text) // 复用
}

// 直方图转 JSON：256 桶，四通道。
func histogramJson(h: XuHistogram): String {             // 直方图 JSON
    let sb = StringBuilder()                             // 缓冲
    sb.append("{\"max\":" + h.maxCount.toString())       // 最大
    sb.append(",\"r\":[")                               // 红
    var i: Int64 = 0                                     // 游标
    while (i < 256) { if (i > 0) { sb.append(",") }; sb.append(h.red[i].toString()); i++ } // 红桶
    sb.append("],\"g\":[")                              // 绿
    i = 0                                                // 复位
    while (i < 256) { if (i > 0) { sb.append(",") }; sb.append(h.green[i].toString()); i++ } // 绿桶
    sb.append("],\"b\":[")                              // 蓝
    i = 0                                                // 复位
    while (i < 256) { if (i > 0) { sb.append(",") }; sb.append(h.blue[i].toString()); i++ } // 蓝桶
    sb.append("],\"l\":[")                              // 亮度
    i = 0                                                // 复位
    while (i < 256) { if (i > 0) { sb.append(",") }; sb.append(h.luma[i].toString()); i++ } // 亮度桶
    sb.append("]}")                                      // 结束
    return sb.toString()                                 // 返回
}

// 渲染结果 JSON：直方图、耗时、人脸、输出尺寸。
func renderResultJson(): String {                        // 渲染结果
    let sb = StringBuilder()                             // 缓冲
    sb.append("{\"ok\":true,\"elapsed\":")               // 开始
    sb.append(fmtFixed(g_app.elapsed, 1))                // 耗时
    sb.append(",\"hist\":")                              // 直方图
    sb.append(histogramJson(g_app.histogram))            // 内容
    sb.append(",\"face\":{\"x\":" + g_app.face.x.toString() + ",\"y\":" + g_app.face.y.toString() + ",\"w\":" + g_app.face.w.toString() + ",\"h\":" + g_app.face.h.toString() + ",\"empty\":" + (if (g_app.face.empty) { "true" } else { "false" }) + "}") // 人脸
    sb.append(",\"message\":\"" + jsonEscape(g_app.lastMessage) + "\"}") // 提示
    return sb.toString()                                 // 返回
}

// 信息 JSON：尺寸、路径、EXIF。
func infoJson(): String {                                // 信息
    let sb = StringBuilder()                             // 缓冲
    sb.append("{\"hasImage\":" + (if (g_app.source.isValid()) { "true" } else { "false" })) // 是否有图
    sb.append(",\"path\":\"" + jsonEscape(g_app.sourcePath) + "\"") // 路径
    sb.append(",\"w\":" + g_app.source.w.toString() + ",\"h\":" + g_app.source.h.toString()) // 尺寸
    sb.append(",\"exif\":{\"make\":\"" + jsonEscape(g_app.exif.make) + "\",\"model\":\"" + jsonEscape(g_app.exif.model) + "\",\"date\":\"" + jsonEscape(g_app.exif.dateTime) + "\",\"exposure\":\"" + jsonEscape(g_app.exif.exposureTime) + "\",\"fnumber\":\"" + jsonEscape(g_app.exif.fNumber) + "\",\"iso\":\"" + jsonEscape(g_app.exif.iso) + "\",\"focal\":\"" + jsonEscape(g_app.exif.focalLength) + "\"}") // EXIF
    sb.append(",\"files\":[")                            // 文件列表
    var i: Int64 = 0                                     // 游标
    while (i < g_app.files.size) {                       // 逐个
        if (i > 0) { sb.append(",") }                   // 逗号
        sb.append("{\"path\":\"" + jsonEscape(g_app.files[i]) + "\",\"name\":\"" + jsonEscape(baseName(g_app.files[i])) + "\"}") // 对象
        i++                                             // 下一个
    }
    sb.append("],\"current\":" + g_app.currentIndex.toString() + "}") // 当前序号
    return sb.toString()                                 // 返回
}

// 状态 JSON：参数、设置、胶片、相纸、预设、主题、信息。
func stateJson(): String {                               // 状态
    let sb = StringBuilder()                             // 缓冲
    sb.append("{\"params\":")                            // 参数
    sb.append(paramsToJson(g_app.params))                // 完整参数
    sb.append(",\"settings\":{\"theme\":" + g_app.settings.theme.toString() + ",\"glassOpacity\":" + g_app.settings.glassOpacity.toString() + ",\"previewEdge\":" + g_app.settings.previewEdge.toString() + ",\"threads\":" + g_app.settings.threads.toString() + ",\"undoLevels\":" + g_app.settings.undoLevels.toString() + ",\"exportFormat\":\"" + jsonEscape(g_app.settings.exportFormat) + "\",\"exportQuality\":" + g_app.settings.exportQuality.toString() + "}") // 设置
    sb.append(",\"info\":")                              // 信息
    sb.append(infoJson())                                // 附带
    sb.append(",\"films\":[")                            // 胶片
    var i: Int64 = 0                                     // 游标
    while (i < FILMS.size) {                             // 逐个
        if (i > 0) { sb.append(",") }                   // 逗号
        sb.append("{\"id\":\"" + jsonEscape(FILMS[i].id) + "\",\"name\":\"" + jsonEscape(FILMS[i].nameZh) + "\"}") // 对象
        i++                                             // 下一个
    }
    sb.append("],\"papers\":[")                          // 相纸
    i = 0                                                // 复位
    while (i < PRINTS.size) {                            // 逐个
        if (i > 0) { sb.append(",") }                   // 逗号
        sb.append("{\"id\":\"" + jsonEscape(PRINTS[i].id) + "\",\"name\":\"" + jsonEscape(PRINTS[i].nameZh) + "\"}") // 对象
        i++                                             // 下一个
    }
    sb.append("],\"presets\":[")                         // 预设
    let ps = presetsAll()                                // 取全部
    i = 0                                                // 复位
    while (i < ps.size) {                                // 逐个
        if (i > 0) { sb.append(",") }                   // 逗号
        sb.append("{\"name\":\"" + jsonEscape(ps[i].name) + "\",\"builtin\":" + (if (ps[i].builtin) { "true" } else { "false" }) + "}") // 对象
        i++                                             // 下一个
    }
    sb.append("],\"themes\":[\"透明浅玻璃\",\"午夜深玻璃\",\"简约浅玻璃\",\"玫瑰晨光\",\"森林翡翠\",\"极简纯白\",\"极简深空\",\"蓝紫霓虹\"],") // 主题
    sb.append("\"recent\":[")                            // 最近文件
    i = 0                                                // 复位
    while (i < g_app.settings.recent.size) {             // 逐个
        if (i > 0) { sb.append(",") }                   // 逗号
        sb.append("\"" + jsonEscape(g_app.settings.recent[i]) + "\"") // 路径
        i++                                             // 下一个
    }
    sb.append("]}")                                      // 结束
    return sb.toString()                                 // 返回
}

// 从请求正文读参数：正文就是参数对象。
func paramsFromBody(body: Array<UInt8>): XuParams {      // 解析参数
    let p = g_app.params.cloneParams()                   // 当前副本
    if (body.size > 0) {                                 // 有正文
        let j = JsonParser(String.fromUtf8(body)).parse() // 解析
        if (j.kind == 5) { paramsFromJson(p, j) }        // 覆盖
    }
    return p                                             // 返回
}

// 处理请求：所有路由集中在这里，徐某觉得比一堆回调好读。
func handleRequest(req: HttpReq, client: TcpSocket): Unit { // 路由
    if (req.path == "/" || req.path == "/index.html") { // 首页
        sendText(client, "200 OK", "text/html; charset=utf-8", PAGE_HTML) // 返回内嵌页面
        return                                           // 完成
    }
    if (req.path == "/preview.png") {                    // 预览
        sendBytes(client, "200 OK", "image/png", g_app.previewPng, "") // 直接发
        return                                           // 完成
    }
    if (req.path == "/original.png") {                   // 原图预览
        sendBytes(client, "200 OK", "image/png", g_app.originalPng, "") // 直接发
        return                                           // 完成
    }
    if (req.path == "/thumb.png") {                      // 缩略图
        let idx = parseIntSafe(queryParam(req.query, "i")) // 序号
        var body = Array<UInt8>(0, repeat: 0)            // 结果
        if (idx >= 0 && idx < g_app.files.size) {        // 合法
            let img = loadImage(g_app.files[idx])        // 载入
            if (img.isValid()) {                         // 成功
                let small = fitPreview(img, 160)         // 缩小
                let path = tempDir() + "\\thumb_" + idx.toString() + ".png" // 临时
                saveImage(small, path, "png", 90)        // 保存
                body = readBytes(path)                   // 读回
            }
        }
        sendBytes(client, "200 OK", "image/png", body, "") // 返回
        return                                           // 完成
    }
    if (req.path == "/api/state") {                      // 状态
        sendJson(client, stateJson())                    // 返回
        return                                           // 完成
    }
    if (req.path == "/api/open") {                       // 打开
        let j = JsonParser(String.fromUtf8(req.body)).parse() // 解析
        let path = j.strOf("path", "")                   // 路径
        let ok = openImagePath(path)                     // 打开
        let sb = StringBuilder()                         // 结果
        sb.append("{\"ok\":" + (if (ok) { "true" } else { "false" }) + ",\"message\":\"" + jsonEscape(g_app.lastMessage) + "\",\"info\":") // 标记
        sb.append(infoJson())                            // 信息
        sb.append(",\"hist\":")                          // 直方图
        sb.append(histogramJson(g_app.histogram))        // 内容
        sb.append(",\"elapsed\":" + fmtFixed(g_app.elapsed, 1) + "}") // 耗时
        sendJson(client, sb.toString())                  // 返回
        return                                           // 完成
    }
    if (req.path == "/api/upload") {                     // 上传
        let name = queryParam(req.query, "name")         // 文件名
        let safe = if (name.size > 0) { name } else { "upload_" + nowMs().toString() + ".jpg" } // 兜底
        let upDir = tempDir() + "\\uploads"              // 上传专用子目录，避免把预览图混进胶片条
        makeDirs(upDir)                                  // 创建目录
        let path = upDir + "\\" + safe                   // 目标路径
        writeBytes(path, req.body)                       // 写文件
        let ok = openImagePath(path)                     // 打开
        let sb = StringBuilder()                         // 结果
        sb.append("{\"ok\":" + (if (ok) { "true" } else { "false" }) + ",\"message\":\"" + jsonEscape(g_app.lastMessage) + "\",\"info\":") // 标记
        sb.append(infoJson())                            // 信息
        sb.append(",\"hist\":" + histogramJson(g_app.histogram) + ",\"elapsed\":" + fmtFixed(g_app.elapsed, 1) + "}") // 附加
        sendJson(client, sb.toString())                  // 返回
        return                                           // 完成
    }
    if (req.path == "/api/render") {                     // 渲染
        g_app.params = paramsFromBody(req.body)          // 更新参数
        renderPreview()                                  // 渲染
        sendJson(client, renderResultJson())             // 返回
        return                                           // 完成
    }
    if (req.path == "/api/export") {                     // 导出
        let j = JsonParser(String.fromUtf8(req.body)).parse() // 解析
        let pp = g_app.params.cloneParams()              // 参数副本
        if (j.get("params").kind == 5) { paramsFromJson(pp, j.get("params")) } // 读参数
        let format = j.strOf("format", "jpg")            // 格式
        let quality = Int64(j.numOf("quality", 95.0))    // 质量
        let sixteen = j.boolOf("sixteen", false)         // 十六位
        pp.exportKeepMetadata = j.boolOf("keepMetadata", pp.exportKeepMetadata) // 保留元数据
        var path = j.strOf("path", "")                   // 路径
        let lut = j.strOf("lutPath", "")                 // LUT 路径
        if (path.size == 0) {                            // 自动命名
            let dir = if (g_app.settings.exportDir.size > 0) { g_app.settings.exportDir } else { if (g_app.sourcePath.size > 0) { dirName(g_app.sourcePath) } else { tempDir() } } // 目录
            let name = buildFilename(pp.exportFileNamePattern, g_app.sourcePath, pp, 1) // 文件名
            path = dir + "\\" + name + "." + format      // 拼接
        }
        let r = engineRender(g_app.source, pp, false)    // 全尺寸渲染
        let ok = engineSave(r.image, path, quality, sixteen) // 保存
        if (ok && pp.exportKeepMetadata && lowerAscii(format) == "jpg" && extName(g_app.sourcePath) == "jpg") { injectJpegExif(g_app.sourcePath, path) } // 保留 EXIF
        if (ok && pp.exportKeepMetadata && lowerAscii(format) == "jpg" && extName(g_app.sourcePath) == "jpeg") { injectJpegExif(g_app.sourcePath, path) } // 保留 EXIF
        var lutOk = true                                 // LUT 结果
        if (lut.size > 0) { lutOk = exportCube(pp, lut, 33) } // 烘焙 LUT
        xuLog("导出：" + path)                           // 日志
        sendJson(client, "{\"ok\":" + (if (ok) { "true" } else { "false" }) + ",\"path\":\"" + jsonEscape(path) + "\",\"elapsed\":" + fmtFixed(r.elapsedMs, 1) + ",\"lut\":" + (if (lutOk) { "true" } else { "false" }) + ",\"message\":\"" + jsonEscape(lastImageError()) + "\"}") // 返回
        return                                           // 完成
    }
    if (req.path == "/api/preset") {                     // 预设
        let j = JsonParser(String.fromUtf8(req.body)).parse() // 解析
        let op = j.strOf("op", "")                       // 操作
        let name = j.strOf("name", "")                   // 名称
        if (op == "apply") {                             // 套用
            if (applyBuiltinPreset(name, g_app.params)) { // 内置
                renderPreview()                          // 渲染
                sendJson(client, "{\"ok\":true,\"params\":" + paramsToJson(g_app.params) + "}") // 返回参数
                return                                   // 完成
            }
            let pr = loadPresetFile(presetDir() + "\\" + name + ".json") // 用户
            if (pr.name.size > 0) {                      // 成功
                copyFields(pr.params, g_app.params)      // 套参数
                renderPreview()                          // 渲染
                sendJson(client, "{\"ok\":true,\"params\":" + paramsToJson(g_app.params) + "}") // 返回
                return                                   // 完成
            }
            sendJson(client, "{\"ok\":false,\"message\":\"找不到该预设\"}") // 失败
            return                                       // 完成
        }
        if (op == "save") {                              // 保存
            let p = if (j.get("params").kind == 5) { let q = g_app.params.cloneParams(); paramsFromJson(q, j.get("params")); q } else { g_app.params } // 参数
            let ok = presetSave(name, p)                 // 保存
            sendJson(client, "{\"ok\":" + (if (ok) { "true" } else { "false" }) + ",\"presets\":[" + presetListJson() + "]}") // 返回
            return                                       // 完成
        }
        if (op == "delete") {                            // 删除
            let ok = presetDelete(name)                  // 删除
            sendJson(client, "{\"ok\":" + (if (ok) { "true" } else { "false" }) + ",\"presets\":[" + presetListJson() + "]}") // 返回
            return                                       // 完成
        }
        if (op == "export") {                            // 导出
            let path = j.strOf("path", "")               // 路径
            let p = if (j.get("params").kind == 5) { let q = g_app.params.cloneParams(); paramsFromJson(q, j.get("params")); q } else { g_app.params } // 参数
            let ok = presetExport(name, p, path)         // 写文件
            sendJson(client, "{\"ok\":" + (if (ok) { "true" } else { "false" }) + ",\"path\":\"" + jsonEscape(path) + "\"}") // 返回
            return                                       // 完成
        }
        if (op == "import") {                            // 导入（服务器路径）
            let path = j.strOf("path", "")               // 路径
            let pr = presetImport(path)                  // 读
            let ok = pr.name.size > 0                    // 成功
            if (ok) { copyFields(pr.params, g_app.params); renderPreview() } // 套用
            sendJson(client, "{\"ok\":" + (if (ok) { "true" } else { "false" }) + ",\"name\":\"" + jsonEscape(pr.name) + "\",\"params\":" + paramsToJson(g_app.params) + "}") // 返回
            return                                       // 完成
        }
        sendJson(client, "{\"ok\":false,\"message\":\"未知预设操作\"}") // 未知
        return                                           // 完成
    }
    if (req.path == "/api/preset-list") {                // 预设列表
        sendJson(client, "{\"presets\":[" + presetListJson() + "]}") // 返回
        return                                           // 完成
    }
    if (req.path == "/api/lut") {                        // LUT
        let j = JsonParser(String.fromUtf8(req.body)).parse() // 解析
        let path = j.strOf("path", tempDir() + "\\look.cube") // 路径
        let pp = g_app.params.cloneParams()              // 参数
        if (j.get("params").kind == 5) { paramsFromJson(pp, j.get("params")) } // 覆盖
        let ok = exportCube(pp, path, 33)                // 烘焙
        sendJson(client, "{\"ok\":" + (if (ok) { "true" } else { "false" }) + ",\"path\":\"" + jsonEscape(path) + "\"}") // 返回
        return                                           // 完成
    }
    if (req.path == "/api/batch") {                      // 批处理
        let j = JsonParser(String.fromUtf8(req.body)).parse() // 解析
        let pp = g_app.params.cloneParams()              // 参数
        if (j.get("params").kind == 5) { paramsFromJson(pp, j.get("params")) } // 覆盖
        let outDir = j.strOf("outDir", "")               // 输出目录
        let format = j.strOf("format", "jpg")            // 格式
        let quality = Int64(j.numOf("quality", 95.0))    // 质量
        let sixteen = j.boolOf("sixteen", false)         // 十六位
        let preset = j.strOf("preset", "")               // 预设
        let which = j.strOf("files", "all")              // 文件范围
        var files = ArrayList<String>()                  // 文件
        if (which == "all") {                            // 全部
            var i: Int64 = 0                             // 游标
            while (i < g_app.files.size) { files.add(g_app.files[i]); i++ } // 复制
        } else if (which == "current" && g_app.sourcePath.size > 0) { // 当前
            files.add(g_app.sourcePath)                  // 一个
        } else if (which.size > 0 && dirExists(which)) { // 目录
            files = listImageFiles(which)                // 列目录
        }
        if (files.size == 0) {                           // 无文件
            sendJson(client, "{\"ok\":false,\"logs\":[\"没有可处理文件\"]}") // 返回
            return                                       // 完成
        }
        let logs = batchProcess(files, pp, outDir, format, quality, sixteen, preset) // 跑批
        let sb = StringBuilder()                         // 结果
        sb.append("{\"ok\":true,\"logs\":[")             // 开始
        var i: Int64 = 0                                 // 游标
        while (i < logs.size) {                          // 逐条
            if (i > 0) { sb.append(",") }                // 逗号
            sb.append("\"" + jsonEscape(logs[i]) + "\"") // 日志
            i++                                          // 下一个
        }
        sb.append("]}")                                  // 结束
        sendJson(client, sb.toString())                  // 返回
        return                                           // 完成
    }
    if (req.path == "/api/settings") {                   // 设置
        let j = JsonParser(String.fromUtf8(req.body)).parse() // 解析
        g_app.settings.theme = clampI(Int64(j.numOf("theme", Float64(g_app.settings.theme))), 0, 7) // 主题
        g_app.settings.glassOpacity = clampI(Int64(j.numOf("glassOpacity", Float64(g_app.settings.glassOpacity))), 0, 100) // 玻璃
        let pe = clampI(Int64(j.numOf("previewEdge", Float64(g_app.settings.previewEdge))), 320, 4096) // 预览
        if (pe != g_app.settings.previewEdge) { g_app.settings.previewEdge = pe; refreshPreviewBase(); renderPreview() } // 重渲染
        g_app.settings.threads = Int64(j.numOf("threads", Float64(g_app.settings.threads))) // 线程
        g_app.settings.undoLevels = clampI(Int64(j.numOf("undoLevels", Float64(g_app.settings.undoLevels))), 5, 200) // 撤销
        g_app.settings.exportFormat = j.strOf("exportFormat", g_app.settings.exportFormat) // 格式
        g_app.settings.exportQuality = clampI(Int64(j.numOf("exportQuality", Float64(g_app.settings.exportQuality))), 1, 100) // 质量
        g_app.settings.exportDir = j.strOf("exportDir", g_app.settings.exportDir) // 目录
        settingsSave(g_app.settings)                     // 保存
        sendJson(client, "{\"ok\":true}")                // 返回
        return                                           // 完成
    }
    if (req.path == "/api/wb") {                         // 白平衡吸管
        let j = JsonParser(String.fromUtf8(req.body)).parse() // 解析
        let nx = j.numOf("x", 0.5); let ny = j.numOf("y", 0.5) // 归一坐标
        let px = clampI(Int64(nx * Float64(g_app.source.w)), 0, g_app.source.w - 1) // 像素 X
        let py = clampI(Int64(ny * Float64(g_app.source.h)), 0, g_app.source.h - 1) // 像素 Y
        var sr = 0.0; var sg = 0.0; var sb = 0.0; var n = 0.0 // 累加
        var dy: Int64 = -2                               // 邻域
        while (dy <= 2) {                                // 五行
            var dx: Int64 = -2                           // 五列
            while (dx <= 2) {                            // 逐点
                let c = g_app.source.getArgb(px + dx, py + dy) // 颜色
                sr += Float64((c >> 16) & 0xFF); sg += Float64((c >> 8) & 0xFF); sb += Float64(c & 0xFF) // 累加
                n += 1.0                                 // 计数
                dx++                                     // 下一列
            }
            dy++                                         // 下一行
        }
        let gray = (sr + sg + sb) / 3.0 / n              // 灰度
        g_app.params.wbShiftR = clampF(log(gray / maxF(sr / n, 1.0)) * 100.0, -100.0, 100.0) // 红微调
        g_app.params.wbShiftG = clampF(log(gray / maxF(sg / n, 1.0)) * 100.0, -100.0, 100.0) // 绿微调
        g_app.params.wbShiftB = clampF(log(gray / maxF(sb / n, 1.0)) * 100.0, -100.0, 100.0) // 蓝微调
        g_app.params.wbEnabled = true                    // 启用
        renderPreview()                                  // 渲染
        sendJson(client, "{\"ok\":true,\"params\":" + paramsToJson(g_app.params) + ",\"hist\":" + histogramJson(g_app.histogram) + "}") // 返回
        return                                           // 完成
    }
    if (req.path == "/api/grayworld") {                  // 灰世界白平衡
        let gains = estimateGrayWorld(g_app.source)      // 估计增益
        g_app.params.wbEnabled = true                    // 启用
        g_app.params.wbShiftR = clampF(log(gains[0]) * 100.0, -100.0, 100.0) // 红
        g_app.params.wbShiftG = clampF(log(gains[1]) * 100.0, -100.0, 100.0) // 绿
        g_app.params.wbShiftB = clampF(log(gains[2]) * 100.0, -100.0, 100.0) // 蓝
        renderPreview()                                  // 渲染
        sendJson(client, "{\"ok\":true,\"params\":" + paramsToJson(g_app.params) + ",\"hist\":" + histogramJson(g_app.histogram) + "}") // 返回
        return                                           // 完成
    }
    if (req.path == "/api/face") {                       // 人脸
        let face = opDetectFace(g_app.source)            // 检测
        g_app.face = face                                // 保存
        sendJson(client, "{\"ok\":true,\"face\":{\"x\":" + face.x.toString() + ",\"y\":" + face.y.toString() + ",\"w\":" + face.w.toString() + ",\"h\":" + face.h.toString() + ",\"empty\":" + (if (face.empty) { "true" } else { "false" }) + "}}") // 返回
        return                                           // 完成
    }
    if (req.path == "/api/reset") {                      // 复位
        g_app.params = XuParams()                        // 默认参数
        renderPreview()                                  // 渲染
        sendJson(client, "{\"ok\":true,\"params\":" + paramsToJson(g_app.params) + "}") // 返回
        return                                           // 完成
    }
    if (req.path == "/api/folder") {                     // 列目录
        let j = JsonParser(String.fromUtf8(req.body)).parse() // 解析
        let dir = j.strOf("path", "")                    // 目录
        let files = listImageFiles(dir)                  // 列文件
        let sb = StringBuilder()                         // 结果
        sb.append("{\"ok\":true,\"files\":[")            // 开始
        var i: Int64 = 0                                 // 游标
        while (i < files.size) {                         // 逐个
            if (i > 0) { sb.append(",") }                // 逗号
            sb.append("{\"path\":\"" + jsonEscape(files[i]) + "\",\"name\":\"" + jsonEscape(baseName(files[i])) + "\"}") // 对象
            i++                                          // 下一个
        }
        sb.append("]}")                                  // 结束
        sendJson(client, sb.toString())                  // 返回
        return                                           // 完成
    }
    if (req.path == "/api/log") {                        // 日志
        sendText(client, "200 OK", "text/plain; charset=utf-8", readText(logPath())) // 返回
        return                                           // 完成
    }
    sendText(client, "404 Not Found", "text/plain", "404") // 未知
}

// 预设列表 JSON 片段：名字与内置标记。
func presetListJson(): String {                          // 预设列表
    let ps = presetsAll()                                // 取全部
    let sb = StringBuilder()                             // 缓冲
    var i: Int64 = 0                                     // 游标
    while (i < ps.size) {                                // 逐个
        if (i > 0) { sb.append(",") }                    // 逗号
        sb.append("{\"name\":\"" + jsonEscape(ps[i].name) + "\",\"builtin\":" + (if (ps[i].builtin) { "true" } else { "false" }) + "}") // 对象
        i++                                              // 下一个
    }
    return sb.toString()                                 // 返回
}

// 启动服务：绑定端口并循环接受连接；返回 false 表示端口被占。
public func runServer(port: UInt16): Bool {              // 启动服务
    let server = TcpServerSocket(bindAt: port)           // 创建
    try { server.bind() } catch (e: Exception) { return false } // 绑定
    xuLog("HTTP 服务启动：http://127.0.0.1:" + port.toString() + "/") // 日志
    while (true) {                                        // 永久循环
        let client = server.accept()                      // 等待连接
        try {                                             // 捕获异常
            let req = readRequest(client)                 // 读请求
            handleRequest(req, client)                    // 处理
        } catch (e: Exception) {                          // 出错
            xuLog("请求失败：" + e.toString())            // 日志
        }
        try { client.close() } catch (e: Exception) { }   // 关闭
    }
    return true                                           // 不会到达
}

// 打开默认浏览器：用 WinExec 调 start。
public func openBrowser(url: String): Unit {             // 打开浏览器
    let cmd = "cmd /c start \"\" \"" + url + "\""        // 命令
    let cs = unsafe { LibC.mallocCString(cmd) }            // C 字符串
    unsafe { WinExec(cs, 1) }                            // 执行
    unsafe { LibC.free(cs) }                             // 释放
}


