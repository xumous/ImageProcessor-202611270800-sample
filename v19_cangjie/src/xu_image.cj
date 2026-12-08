// =============================================================================
// xu_image.cj —— 图像容器、GDI+ 编解码、几何、16 位 TIFF、ICO、EXIF/RAW（作者：徐某）
// 先把图一次性解码成 32 位 BGRA 数组，所有像素算法都在数组上跑；GDI+ 只负责
// 编解码与文字水印，不参与数值计算。这样仓颉侧算法才能做到“所见即所得”。
// =============================================================================
package xuvision                                       // 同包

import std.posix.*                                     // LibC.malloc/free
import std.collection.*                                // ArrayList 用于 EXIF 与文件列表
import std.math.*                                      // abs/floor/cos/sin 等数学函数

// -----------------------------------------------------------------------------
// GDI+ 扁平 C 接口：gdiplus.dll 导出的是 C 风格函数，仓颉用 foreign 直接声明。
// -----------------------------------------------------------------------------
foreign func GdiplusStartup(token: CPointer<UInt64>, input: CPointer<UInt8>, output: CPointer<UInt8>): Int32 // 启动
foreign func GdiplusShutdown(token: UInt64): Unit      // 关闭
foreign func GdipCreateBitmapFromFile(name: CPointer<UInt16>, bmp: CPointer<CPointer<UInt8>>): Int32 // 读文件
foreign func GdipGetImageWidth(img: CPointer<UInt8>, w: CPointer<UInt32>): Int32 // 取宽
foreign func GdipGetImageHeight(img: CPointer<UInt8>, h: CPointer<UInt32>): Int32 // 取高
foreign func GdipCreateBitmapFromScan0(w: Int32, h: Int32, stride: Int32, fmt: Int32, scan0: CPointer<UInt8>, bmp: CPointer<CPointer<UInt8>>): Int32 // 从内存建图
foreign func GdipGetImageGraphicsContext(img: CPointer<UInt8>, g: CPointer<CPointer<UInt8>>): Int32 // 取绘图上下文
foreign func GdipSetInterpolationMode(g: CPointer<UInt8>, mode: Int32): Int32 // 插值模式
foreign func GdipSetPixelOffsetMode(g: CPointer<UInt8>, mode: Int32): Int32 // 像素偏移
foreign func GdipSetSmoothingMode(g: CPointer<UInt8>, mode: Int32): Int32 // 平滑模式
foreign func GdipSetTextRenderingHint(g: CPointer<UInt8>, hint: Int32): Int32 // 文字渲染
foreign func GdipSetCompositingMode(g: CPointer<UInt8>, mode: Int32): Int32 // 合成模式
foreign func GdipDrawImageRectI(g: CPointer<UInt8>, img: CPointer<UInt8>, x: Int32, y: Int32, w: Int32, h: Int32): Int32 // 缩放绘制
foreign func GdipDeleteGraphics(g: CPointer<UInt8>): Int32 // 释放上下文
foreign func GdipDisposeImage(img: CPointer<UInt8>): Int32 // 释放图像
foreign func GdipSaveImageToFile(img: CPointer<UInt8>, name: CPointer<UInt16>, clsid: CPointer<UInt8>, params: CPointer<UInt8>): Int32 // 保存
foreign func GdipCreateFontFamilyFromName(name: CPointer<UInt16>, coll: CPointer<UInt8>, family: CPointer<CPointer<UInt8>>): Int32 // 字体族
foreign func GdipDeleteFontFamily(family: CPointer<UInt8>): Int32 // 释放字体族
foreign func GdipCreateFont(family: CPointer<UInt8>, size: Float32, style: Int32, unit: Int32, font: CPointer<CPointer<UInt8>>): Int32 // 创建字体
foreign func GdipDeleteFont(font: CPointer<UInt8>): Int32 // 释放字体
foreign func GdipCreateSolidFill(color: UInt32, brush: CPointer<CPointer<UInt8>>): Int32 // 纯色画刷
foreign func GdipDeleteBrush(brush: CPointer<UInt8>): Int32 // 释放画刷
foreign func GdipCreateStringFormat(attrs: Int32, lang: Int32, fmt: CPointer<CPointer<UInt8>>): Int32 // 字符串格式
foreign func GdipDeleteStringFormat(fmt: CPointer<UInt8>): Int32 // 释放格式
foreign func GdipMeasureString(g: CPointer<UInt8>, text: CPointer<UInt16>, len: Int32, font: CPointer<UInt8>, layout: CPointer<UInt8>, fmt: CPointer<UInt8>, bounds: CPointer<UInt8>, fitted: CPointer<Int32>, lines: CPointer<Int32>): Int32 // 量文字
foreign func GdipDrawString(g: CPointer<UInt8>, text: CPointer<UInt16>, len: Int32, font: CPointer<UInt8>, layout: CPointer<UInt8>, fmt: CPointer<UInt8>, brush: CPointer<UInt8>): Int32 // 画文字
foreign func GdipSaveGraphics(g: CPointer<UInt8>, state: CPointer<UInt32>): Int32 // 保存状态
foreign func GdipRestoreGraphics(g: CPointer<UInt8>, state: UInt32): Int32 // 恢复状态
foreign func GdipTranslateWorldTransform(g: CPointer<UInt8>, dx: Float32, dy: Float32, order: Int32): Int32 // 平移
foreign func GdipRotateWorldTransform(g: CPointer<UInt8>, angle: Float32, order: Int32): Int32 // 旋转
foreign func MultiByteToWideChar(cp: UInt32, flags: UInt32, src: CPointer<UInt8>, slen: Int32, dst: CPointer<UInt16>, dlen: Int32): Int32 // UTF-8 转宽字符
foreign func DeleteFileW(name: CPointer<UInt16>): Int32 // 删除文件

// GDI+ 全局状态：启动一次，进程结束再关闭。
var g_gdipToken: UInt64 = 0                            // 启动令牌
var g_gdipReady: Bool = false                          // 是否已启动
var g_lastError: String = ""                           // 最近一次错误文本

// 初始化 GDI+：main 里调用一次，重复调用无副作用。
public func gdiplusInit(): Bool {                      // 启动 GDI+
    if (g_gdipReady) { return true }                   // 已启动
    let token = LibC.malloc<UInt64>(count: 1)          // 令牌缓冲
    let input = LibC.malloc<UInt8>(count: 32)          // 启动输入
    var i: Int64 = 0                                   // 清零游标
    while (i < 32) { unsafe { (input + i).write(0) }; i++ } // 逐字节清零
    unsafe { CPointer<UInt32>(input).write(1) }        // 版本号为一
    let st = unsafe { GdiplusStartup(token, input, CPointer<UInt8>()) } // 调用
    unsafe { LibC.free(input) }                        // 释放输入
    if (st != 0) { g_lastError = "GDI+ 启动失败"; return false } // 失败
    g_gdipToken = unsafe { token.read() }              // 保存令牌
    unsafe { LibC.free(token) }                        // 释放缓冲
    g_gdipReady = true                                 // 标记
    return true                                        // 成功
}

// 关闭 GDI+：退出程序前调用。
public func gdiplusShutdown(): Unit {                   // 关闭 GDI+
    if (!g_gdipReady) { return }                       // 未启动
    unsafe { GdiplusShutdown(g_gdipToken) }            // 调用关闭
    g_gdipReady = false                                // 清标记
}

// 取最近错误：界面与自检都要显示。
public func lastImageError(): String {                 // 读错误
    return g_lastError                                 // 返回
}

// UTF-8 字符串转 UTF-16 宽串：GDI+ 只吃 WCHAR*。
func toWide(s: String): CPointer<UInt16> {              // 转宽字符
    let bytes = s.toArray()                             // UTF-8 字节
    let src = LibC.malloc<UInt8>(count: bytes.size + 1) // 源缓冲
    var i: Int64 = 0                                    // 游标
    while (i < bytes.size) { unsafe { (src + i).write(bytes[i]) }; i++ } // 拷贝
    unsafe { (src + bytes.size).write(0) }              // 结尾零
    let need = unsafe { MultiByteToWideChar(65001, 0, src, Int32(bytes.size), CPointer<UInt16>(), 0) } // 计算长度
    let dst = LibC.malloc<UInt16>(count: Int64(need) + 1) // 目标缓冲
    unsafe { MultiByteToWideChar(65001, 0, src, Int32(bytes.size), dst, need + 1) } // 转换
    unsafe { (dst + Int64(need)).write(0) }             // 结尾零
    unsafe { LibC.free(src) }                           // 释放源
    return dst                                          // 返回宽串
}

// 宽串转 UTF-8：EXIF 字段用。
func fromWide(p: CPointer<UInt16>, len: Int64): String { // 宽转 UTF-8
    let buf = LibC.malloc<UInt8>(count: len * 4 + 8)    // 目标缓冲
    let n = unsafe { WideCharToMultiByte(65001, 0, p, Int32(len), buf, Int32(len * 4 + 4), CPointer<UInt8>(), CPointer<Int32>()) } // 转换
    var s = ""                                          // 结果
    if (n > 0) {                                        // 成功
        let arr = Array<UInt8>(Int64(n), repeat: 0)     // 临时数组
        var i: Int64 = 0                                // 游标
        while (i < Int64(n)) { arr[i] = unsafe { (buf + i).read() }; i++ } // 拷贝
        s = String.fromUtf8(arr)                        // 解码
    }
    unsafe { LibC.free(buf) }                           // 释放
    return s                                            // 返回
}

// 宽字符转 UTF-8 的声明：放在这里避免上方函数找不到。
foreign func WideCharToMultiByte(cp: UInt32, flags: UInt32, src: CPointer<UInt16>, slen: Int32, dst: CPointer<UInt8>, dlen: Int32, def: CPointer<UInt8>, used: CPointer<Int32>): Int32

// 取某编码器的 CLSID：16 字节手工拼装，避免 C 结构体对齐问题。
func codecClsid(format: String): CPointer<UInt8> {      // 编码器标识
    var d1: UInt32 = 0x557CF406                         // 默认 PNG
    let f = lowerAscii(format)                          // 小写
    if (f == "jpg" || f == "jpeg") { d1 = 0x557CF401 }  // JPEG
    else if (f == "bmp") { d1 = 0x557CF400 }            // BMP
    else if (f == "gif") { d1 = 0x557CF402 }            // GIF
    else if (f == "tif" || f == "tiff") { d1 = 0x557CF405 } // TIFF
    else if (f == "ico") { d1 = 0x557CF403 }            // ICO
    let p = LibC.malloc<UInt8>(count: 16)               // 十六字节
    var i: Int64 = 0                                    // 清零
    while (i < 16) { unsafe { (p + i).write(0) }; i++ } // 逐字节
    unsafe {
        CPointer<UInt32>(p).write(d1)                   // Data1
        CPointer<UInt16>(p + 4).write(0x1A04)           // Data2
        CPointer<UInt16>(p + 6).write(0x11D3)           // Data3
        (p + 8).write(0x9A); (p + 9).write(0x73)        // Data4 前两字节
        (p + 10).write(0x00); (p + 11).write(0x00)      // 中间
        (p + 12).write(0xF8); (p + 13).write(0x1E)      // 尾部
        (p + 14).write(0xF3); (p + 15).write(0x2E)      // 尾部
    }
    return p                                            // 返回
}

// 把仓颉数组拷到 C 缓冲：GDI+ 只认裸指针。
func arrToBuf(px: Array<UInt8>): CPointer<UInt8> {      // 数组转指针
    let buf = LibC.malloc<UInt8>(count: px.size)        // 分配
    var i: Int64 = 0                                    // 游标
    while (i < px.size) { unsafe { (buf + i).write(px[i]) }; i++ } // 逐字节
    return buf                                          // 返回
}

// 把 C 缓冲拷回仓颉数组：解码与保存后都要这一步。
func bufToArr(buf: CPointer<UInt8>, n: Int64): Array<UInt8> { // 指针转数组
    let arr = Array<UInt8>(n, repeat: 0)                // 目标数组
    var i: Int64 = 0                                    // 游标
    while (i < n) { arr[i] = unsafe { (buf + i).read() }; i++ } // 逐字节
    return arr                                          // 返回
}

// 图像容器：宽、高、BGRA 像素数组（每像素四字节，与 GDI+ 32bppARGB 同布局）。
public class XuImage {                                  // 徐某定义图像
    public var w: Int64 = 0                             // 宽
    public var h: Int64 = 0                             // 高
    public var px: Array<UInt8> = Array<UInt8>(0, repeat: 0) // 像素
    public var path: String = ""                        // 来源路径

    public init(w: Int64, h: Int64) {                   // 新建图像
        this.w = if (w > 0) { w } else { 1 }            // 至少一像素
        this.h = if (h > 0) { h } else { 1 }            // 至少一像素
        this.px = Array<UInt8>(this.w * this.h * 4, repeat: 0) // 分配
    }

    // 是否有效：宽高大于零且像素数正确。
    public func isValid(): Bool {                       // 有效性
        return w > 0 && h > 0 && px.size == w * h * 4   // 三重检查
    }

    // 深拷贝：引擎每步都返回新图。
    public func cloneImage(): XuImage {                 // 复制图像
        let img = XuImage(w, h)                         // 新图
        img.path = path                                 // 继承路径
        var i: Int64 = 0                                // 游标
        while (i < px.size) { img.px[i] = px[i]; i++ }  // 逐字节
        return img                                      // 返回
    }

    // 取像素 ARGB：越界钳制到边缘，方便采样。
    public func getArgb(x: Int64, y: Int64): Int64 {    // 安全取像素
        let xx = clampI(x, 0, w - 1)                    // 钳制 X
        let yy = clampI(y, 0, h - 1)                    // 钳制 Y
        let i = (yy * w + xx) * 4                       // 偏移
        let b = Int64(px[i])                            // 蓝
        let g = Int64(px[i + 1])                        // 绿
        let r = Int64(px[i + 2])                        // 红
        let a = Int64(px[i + 3])                        // 透明
        return (a << 24) | (r << 16) | (g << 8) | b     // 打包
    }

    // 写像素：越界忽略。
    public func setArgb(x: Int64, y: Int64, argb: Int64) { // 安全写像素
        if (x < 0 || y < 0 || x >= w || y >= h) { return } // 越界
        let i = (y * w + x) * 4                         // 偏移
        px[i] = UInt8(argb & 0xFF)                      // 蓝
        px[i + 1] = UInt8((argb >> 8) & 0xFF)           // 绿
        px[i + 2] = UInt8((argb >> 16) & 0xFF)          // 红
        px[i + 3] = UInt8((argb >> 24) & 0xFF)          // 透明
    }

    // 双线性采样：旋转与缩放的共同基础。
    public func sampleBilinear(x: Float64, y: Float64): Int64 { // 双线性
        let x0 = Int64(floor(x))                        // 左
        let y0 = Int64(floor(y))                        // 上
        let fx = x - Float64(x0)                        // 小数 X
        let fy = y - Float64(y0)                        // 小数 Y
        let p00 = getArgb(x0, y0)                       // 左上
        let p10 = getArgb(x0 + 1, y0)                   // 右上
        let p01 = getArgb(x0, y0 + 1)                   // 左下
        let p11 = getArgb(x0 + 1, y0 + 1)               // 右下
        var out: Int64 = 0                              // 结果
        var shift: Int64 = 0                            // 通道偏移
        while (shift <= 24) {                           // 四个通道
            let c00 = Float64((p00 >> shift) & 0xFF)    // 左上通道
            let c10 = Float64((p10 >> shift) & 0xFF)    // 右上通道
            let c01 = Float64((p01 >> shift) & 0xFF)    // 左下通道
            let c11 = Float64((p11 >> shift) & 0xFF)    // 右下通道
            let top = lerp(c00, c10, fx)                // 上插值
            let bot = lerp(c01, c11, fx)                // 下插值
            let v = clampI(Int64(lerp(top, bot, fy) + 0.5), 0, 255) // 总插值
            out = out | (v << shift)                    // 组合
            shift += 8                                  // 下一个通道
        }
        return out                                      // 返回
    }
}

// 从 GDI+ 位图读入像素：统一转换到 BGRA 数组。
func imageFromGpBitmap(bmp: CPointer<UInt8>): XuImage { // GDI+ 位图转容器
    let wp = LibC.malloc<UInt32>(count: 1)              // 宽缓冲
    let hp = LibC.malloc<UInt32>(count: 1)              // 高缓冲
    unsafe { GdipGetImageWidth(bmp, wp); GdipGetImageHeight(bmp, hp) } // 取尺寸
    let w = Int64(unsafe { wp.read() })                 // 宽
    let h = Int64(unsafe { hp.read() })                 // 高
    unsafe { LibC.free(wp); LibC.free(hp) }             // 释放
    let img = XuImage(w, h)                             // 目标
    let pixels = LibC.malloc<UInt8>(count: w * h * 4)   // 像素缓冲
    var i: Int64 = 0                                    // 清零
    while (i < w * h * 4) { unsafe { (pixels + i).write(0) }; i++ } // 逐字节
    let holder = LibC.malloc<CPointer<UInt8>>(count: 1) // 位图句柄
    let st = unsafe { GdipCreateBitmapFromScan0(Int32(w), Int32(h), Int32(w * 4), 0x26200A, pixels, holder) } // 引用缓冲
    if (st != 0) { unsafe { LibC.free(pixels); LibC.free(holder) }; return XuImage(1, 1) } // 失败
    let dest = unsafe { holder.read() }                 // 目标位图
    let gh = LibC.malloc<CPointer<UInt8>>(count: 1)     // 图形句柄
    unsafe { GdipGetImageGraphicsContext(dest, gh) }    // 取上下文
    let g = unsafe { gh.read() }                        // 上下文
    unsafe {
        GdipSetInterpolationMode(g, 7)                  // 高质量双三次
        GdipSetPixelOffsetMode(g, 2)                    // 高质量偏移
        GdipSetCompositingMode(g, 0)                    // 正常混合
        GdipDrawImageRectI(g, bmp, 0, 0, Int32(w), Int32(h)) // 画满
        GdipDeleteGraphics(g)                           // 释放上下文
        GdipDisposeImage(dest)                          // 释放目标位图
        GdipDisposeImage(bmp)                           // 释放源位图
    }
    unsafe { LibC.free(gh); LibC.free(holder) }         // 释放句柄
    img.px = bufToArr(pixels, w * h * 4)               // 拷贝像素
    unsafe { LibC.free(pixels) }                        // 释放缓冲
    // 某些解码器不给 alpha，徐某检测首个像素，全零就补齐。
    if (img.w > 0 && img.h > 0 && img.px[3] == 0) {     // 透明通道为零
        var any: Bool = false                           // 是否出现不透明
        i = 0                                           // 重新扫描
        while (i < img.px.size) {                       // 逐像素
            if (img.px[i + 3] != 0) { any = true; break } // 发现不透明
            i += 4                                      // 下一个
        }
        if (!any) {                                     // 全透明
            i = 0                                       // 重新扫描
            while (i < img.px.size) { img.px[i + 3] = 255; i += 4 } // 补满
        }
    }
    return img                                          // 返回
}

// 从文件加载：常规格式交给 GDI+，失败再试 TGA/PNM 与 RAW 内嵌预览。
public func loadImage(path: String): XuImage {          // 打开图像
    g_lastError = ""                                    // 清错误
    if (!fileExists(path)) { g_lastError = "文件不存在：" + path; return XuImage(1, 1) } // 不存在
    if (!g_gdipReady) { gdiplusInit() }                 // 确保 GDI+ 已启动
    let wide = toWide(path)                             // 宽路径
    let holder = LibC.malloc<CPointer<UInt8>>(count: 1) // 句柄
    let st = unsafe { GdipCreateBitmapFromFile(wide, holder) } // 尝试解码
    unsafe { LibC.free(wide) }                          // 释放宽串
    if (st == 0) {                                      // 成功
        let bmp = unsafe { holder.read() }              // 位图
        let img = imageFromGpBitmap(bmp)                // 转容器
        unsafe { LibC.free(holder) }                    // 释放句柄
        img.path = path                                 // 记录路径
        return img                                      // 返回
    }
    unsafe { LibC.free(holder) }                        // 释放句柄
    let ext = extName(path)                             // 扩展名
    if (ext == "tga") {                                 // TGA 自解码
        let img = loadTga(path)                         // 尝试
        if (img.isValid()) { img.path = path; return img } // 成功
    }
    if (ext == "ppm" || ext == "pgm" || ext == "pnm") { // PNM 自解码
        let img = loadPnm(path)                         // 尝试
        if (img.isValid()) { img.path = path; return img } // 成功
    }
    let raw = extractEmbeddedPreview(path)              // RAW 兜底
    if (raw.isValid()) { raw.path = path; return raw }  // 成功
    g_lastError = "无法解码该文件（GDI+ 状态 " + st.toString() + "），也不是含内嵌 JPEG 的 RAW" // 错误
    xuLog("打开失败：" + path + "（GDI+ 状态 " + st.toString() + "）") // 日志
    return XuImage(1, 1)                                // 失败
}

// 保存图像：按扩展名或显式格式选编码器，JPEG 带质量参数。
public func saveImage(img: XuImage, path: String, format: String, quality: Int64): Bool { // 保存
    if (!img.isValid()) { g_lastError = "图像为空"; return false } // 校验
    let f = lowerAscii(format)                          // 统一小写
    makeDirs(dirName(path))                             // 确保目录
    if (f == "tif16" || f == "tiff16") { return saveTiff16(img, path) } // 十六位 TIFF
    if (f == "ico") { return saveIco(img, path) }       // 自写 ICO
    if (!g_gdipReady) { gdiplusInit() }                 // 确保 GDI+
    let buf = arrToBuf(img.px)                          // 像素缓冲
    let holder = LibC.malloc<CPointer<UInt8>>(count: 1) // 位图句柄
    let st0 = unsafe { GdipCreateBitmapFromScan0(Int32(img.w), Int32(img.h), Int32(img.w * 4), 0x26200A, buf, holder) } // 建图
    if (st0 != 0) { unsafe { LibC.free(buf); LibC.free(holder) }; g_lastError = "创建输出位图失败"; return false } // 失败
    let bmp = unsafe { holder.read() }                  // 位图
    let wide = toWide(path)                             // 宽路径
    let clsid = codecClsid(f)                           // 编码器
    var params = CPointer<UInt8>()                      // 编码参数
    let qmem = LibC.malloc<Int32>(count: 1)             // 质量值
    unsafe { qmem.write(Int32(clampI(quality, 1, 100))) } // 写入质量
    if (f == "jpg" || f == "jpeg") {                    // JPEG 需要质量
        params = LibC.malloc<UInt8>(count: 48)          // 参数结构
        var i: Int64 = 0                                // 清零
        while (i < 48) { unsafe { (params + i).write(0) }; i++ } // 逐字节
        unsafe {
            CPointer<UInt32>(params).write(1)           // 参数个数
            CPointer<UInt32>(params + 16).write(0x1D5BE4B5) // 质量 GUID Data1
            CPointer<UInt16>(params + 20).write(0xFA4A) // Data2
            CPointer<UInt16>(params + 22).write(0x452D) // Data3
            (params + 24).write(0x9C); (params + 25).write(0xDD) // Data4
            (params + 26).write(0x5D); (params + 27).write(0xB3) // Data4
            (params + 28).write(0x51); (params + 29).write(0x05) // Data4
            (params + 30).write(0xE7); (params + 31).write(0xEB) // Data4
            CPointer<UInt32>(params + 32).write(1)      // 值个数
            CPointer<UInt32>(params + 36).write(4)      // 长整型
            CPointer<CPointer<Int32>>(params + 40).write(qmem) // 指向质量
        }
    }
    let st = unsafe { GdipSaveImageToFile(bmp, wide, clsid, params) } // 保存
    unsafe {
        LibC.free(wide); LibC.free(clsid); LibC.free(qmem) // 释放
        if (!params.isNull()) { LibC.free(params) } // 释放参数
        GdipDisposeImage(bmp)                           // 释放位图
        LibC.free(buf); LibC.free(holder)               // 释放缓冲
    }
    if (st != 0) { g_lastError = "编码失败（状态 " + st.toString() + "）"; xuLog("保存失败：" + path); return false } // 失败
    xuLog("已保存：" + path)                            // 日志
    return true                                         // 成功
}

// 写小端十六位：BMP/TIFF/ICO 都要用，放在顶层避免闭包捕获问题。
func putLE16(out: Array<UInt8>, off: Int64, v: Int64): Unit { // 小端十六位
    if (off < 0 || off + 1 >= out.size) { return }      // 越界保护
    out[off] = UInt8(v & 0xFF)                          // 低字节
    out[off + 1] = UInt8((v >> 8) & 0xFF)               // 高字节
}

// 写小端三十二位：同上。
func putLE32(out: Array<UInt8>, off: Int64, v: Int64): Unit { // 小端三十二位
    if (off < 0 || off + 3 >= out.size) { return }      // 越界保护
    out[off] = UInt8(v & 0xFF)                          // 第一字节
    out[off + 1] = UInt8((v >> 8) & 0xFF)               // 第二字节
    out[off + 2] = UInt8((v >> 16) & 0xFF)              // 第三字节
    out[off + 3] = UInt8((v >> 24) & 0xFF)              // 第四字节
}

// 写一个 IFD 条目：标签、类型、数量、值。
func writeIfd(out: Array<UInt8>, off: Int64, tag: Int64, typ: Int64, count: Int64, value: Int64): Unit { // IFD 条目
    putLE16(out, off, tag)                              // 标签
    putLE16(out, off + 2, typ)                          // 类型
    putLE32(out, off + 4, count)                        // 数量
    putLE32(out, off + 8, value)                        // 值
}

// 删除临时文件：GDI+ 没有删除接口，直接用 kernel32。
func deleteFile(path: String): Unit {                   // 删除文件
    let w = toWide(path)                                // 宽路径
    unsafe { DeleteFileW(w) }                           // 调用系统
    unsafe { LibC.free(w) }                             // 释放
}

// 自己写 8 位 BMP：不依赖 GDI+，用于极简环境证明算子在仓颉里闭环。
public func saveBmp24(img: XuImage, path: String): Bool { // 手写 BMP
    let rowSize = (img.w * 3 + 3) / 4 * 4               // 行对齐到四字节
    let dataSize = rowSize * img.h                      // 像素数据字节数
    let total = 54 + dataSize                           // 总大小
    let out = Array<UInt8>(total, repeat: 0)            // 输出缓冲
    out[0] = 0x42; out[1] = 0x4D                        // "BM"
    putLE32(out, 2, total); putLE32(out, 10, 54); putLE32(out, 14, 40) // 文件头
    putLE32(out, 18, img.w); putLE32(out, 22, img.h)    // 尺寸
    out[26] = 1; out[28] = 24                           // 平面与位深
    putLE32(out, 34, dataSize)                          // 数据大小
    var y: Int64 = 0                                    // 行游标
    while (y < img.h) {                                 // 逐行
        var x: Int64 = 0                                // 列游标
        while (x < img.w) {                             // 逐列
            let src = ((img.h - 1 - y) * img.w + x) * 4 // 自下而上
            let dst = 54 + y * rowSize + x * 3          // 目标偏移
            out[dst] = img.px[src]                      // 蓝
            out[dst + 1] = img.px[src + 1]              // 绿
            out[dst + 2] = img.px[src + 2]              // 红
            x++                                         // 下一列
        }
        y++                                             // 下一行
    }
    return writeBytes(path, out)                        // 写文件
}

// 手写 16 位未压缩 RGB TIFF：小端、11 个 IFD 条目，徐某对这 200 行很自豪。
public func saveTiff16(img: XuImage, path: String): Bool { // 16 位 TIFF
    if (!img.isValid()) { g_lastError = "图像为空"; return false } // 校验
    makeDirs(dirName(path))                             // 目录
    let w = img.w                                       // 宽
    let h = img.h                                       // 高
    let dataSize = w * h * 3 * 2                        // 数据字节数
    let entries: Int64 = 11                             // 条目数
    let ifdOffset: Int64 = 8                            // IFD 偏移
    let extraOffset = ifdOffset + 2 + entries * 12 + 4  // 附加数据
    let bitsOffset = extraOffset                        // 每样本位数位置
    let stripOffset = bitsOffset + 6                    // 像素数据
    let total = stripOffset + dataSize                  // 总大小
    let out = Array<UInt8>(total, repeat: 0)            // 输出缓冲
    out[0] = 0x49; out[1] = 0x49                        // "II" 小端
    out[2] = 42; out[3] = 0                             // 魔数 42
    putLE32(out, 4, ifdOffset)                          // IFD 偏移
    putLE16(out, 8, entries)                            // 条目数
    var pos: Int64 = 10                                 // 条目起点
    writeIfd(out, pos, 256, 4, 1, w); pos += 12         // 宽
    writeIfd(out, pos, 257, 4, 1, h); pos += 12         // 高
    writeIfd(out, pos, 258, 3, 3, bitsOffset); pos += 12 // 每样本位数
    writeIfd(out, pos, 259, 3, 1, 1); pos += 12         // 不压缩
    writeIfd(out, pos, 262, 3, 1, 2); pos += 12         // RGB
    writeIfd(out, pos, 273, 4, 1, stripOffset); pos += 12 // 数据偏移
    writeIfd(out, pos, 277, 3, 1, 3); pos += 12         // 三样本
    writeIfd(out, pos, 278, 4, 1, h); pos += 12         // 每带行数
    writeIfd(out, pos, 279, 4, 1, dataSize); pos += 12  // 数据字节数
    writeIfd(out, pos, 284, 3, 1, 1); pos += 12         // 平面配置
    writeIfd(out, pos, 274, 3, 1, 1); pos += 12         // 方向
    putLE32(out, pos, 0); pos += 4                      // 下一个 IFD 为零
    putLE16(out, bitsOffset, 16); putLE16(out, bitsOffset + 2, 16); putLE16(out, bitsOffset + 4, 16) // 三个 16
    var y: Int64 = 0                                    // 行游标
    var off = stripOffset                               // 数据偏移
    while (y < h) {                                     // 逐行
        var x: Int64 = 0                                // 列游标
        while (x < w) {                                 // 逐列
            let i = (y * w + x) * 4                     // 源偏移
            putLE16(out, off, Int64(img.px[i + 2]) * 257) // 红
            putLE16(out, off + 2, Int64(img.px[i + 1]) * 257) // 绿
            putLE16(out, off + 4, Int64(img.px[i]) * 257) // 蓝
            off += 6                                    // 前进
            x++                                         // 下一列
        }
        y++                                             // 下一行
    }
    let ok = writeBytes(path, out)                      // 写文件
    if (ok) { xuLog("已保存 16 位 TIFF：" + path) }      // 日志
    return ok                                           // 返回
}

// 自写 ICO：ICONDIR + 一个 PNG 条目（Vista 起支持 PNG 压缩图标）。
public func saveIco(img: XuImage, path: String): Bool { // 保存 ICO
    var src = img                                       // 图标源图
    if (img.w > 256 || img.h > 256) {                   // ICO 最大 256
        let scale = 256.0 / maxF(Float64(img.w), Float64(img.h)) // 缩放比
        src = resample(img, Int64(Float64(img.w) * scale + 0.5), Int64(Float64(img.h) * scale + 0.5)) // 缩小
    }
    let tmp = tempDir() + "\\ico_" + nowMs().toString() + ".png" // 临时 PNG
    if (!saveImage(src, tmp, "png", 95)) { return false } // 先存 PNG
    let png = readBytes(tmp)                            // 读回字节
    deleteFile(tmp)                                     // 删除临时
    if (png.size == 0) { return false }                 // 失败
    let out = Array<UInt8>(22 + png.size, repeat: 0)    // ICO 文件
    out[0] = 0; out[1] = 0; out[2] = 1; out[3] = 0      // 保留、类型 1、数量 1
    out[4] = 1; out[5] = 0                              // 数量
    out[6] = if (src.w >= 256) { 0 } else { UInt8(src.w) } // 宽（0 表示 256）
    out[7] = if (src.h >= 256) { 0 } else { UInt8(src.h) } // 高
    out[8] = 0; out[9] = 0                              // 调色板与保留
    out[10] = 1; out[11] = 0                            // 平面
    out[12] = 32; out[13] = 0                           // 位深
    let size = png.size                                 // PNG 大小
    out[14] = UInt8(size & 0xFF); out[15] = UInt8((size >> 8) & 0xFF) // 大小低字节
    out[16] = UInt8((size >> 16) & 0xFF); out[17] = UInt8((size >> 24) & 0xFF) // 大小高字节
    out[18] = 22; out[19] = 0; out[20] = 0; out[21] = 0 // 数据偏移
    var i: Int64 = 0                                    // 拷贝游标
    while (i < png.size) { out[22 + i] = png[i]; i++ }  // 拷贝 PNG
    return writeBytes(path, out)                        // 写文件
}

// 把源 JPEG 的 APP1(Exif) 段注入到输出 JPEG：导出“保留元数据”用。
public func injectJpegExif(srcPath: String, outPath: String): Bool { // 注入 EXIF
    let src = readBytes(srcPath)                        // 源字节
    let out = readBytes(outPath)                        // 输出字节
    if (src.size < 4 || out.size < 4) { return false }  // 太短
    if (!(src[0] == 0xFF && src[1] == 0xD8) || !(out[0] == 0xFF && out[1] == 0xD8)) { return false } // 非 JPEG
    var app1Start: Int64 = -1                            // APP1 起点
    var app1End: Int64 = -1                              // APP1 终点
    var i: Int64 = 2                                     // 扫描源
    while (i + 4 < src.size) {                           // 逐段
        if (src[i] != 0xFF) { break }                    // 段标记
        let marker = Int64(src[i + 1])                   // 标记
        let len = (Int64(src[i + 2]) << 8) | Int64(src[i + 3]) // 长度
        if (marker == 0xE1 && i + 4 + 5 < src.size) {    // APP1
            if (String.fromUtf8([src[i + 4], src[i + 5], src[i + 6], src[i + 7]]) == "Exif") { // Exif
                app1Start = i                            // 记录起点
                app1End = i + 2 + len                    // 记录终点
                break                                    // 完成
            }
        }
        if (marker == 0xDA) { break }                    // 进入图像
        i += 2 + len                                     // 下一段
    }
    if (app1Start < 0 || app1End <= app1Start) { return false } // 没有 EXIF
    var sos: Int64 = -1                                  // SOS 位置
    var j: Int64 = 2                                     // 扫描输出
    while (j + 1 < out.size) {                           // 找 SOS
        if (out[j] == 0xFF && out[j + 1] == 0xDA) { sos = j; break } // 命中
        j++                                              // 前进
    }
    if (sos < 0) { return false }                        // 没有 SOS
    let segLen = app1End - app1Start                     // 段长度
    let merged = Array<UInt8>(out.size + segLen, repeat: 0) // 新文件
    i = 0                                                // 拷贝 SOS 前
    while (i < sos) { merged[i] = out[i]; i++ }          // 逐字节
    i = 0                                                // 插入 APP1
    while (i < segLen) { merged[sos + i] = src[app1Start + i]; i++ } // 逐字节
    i = sos                                              // 拷贝 SOS 后
    while (i < out.size) { merged[i + segLen] = out[i]; i++ } // 逐字节
    return writeBytes(outPath, merged)                   // 写回
}

// RAW 兜底：扫描最大内嵌 JPEG，写临时文件后交给 GDI+ 解码。
public func extractEmbeddedPreview(path: String): XuImage { // 提取预览
    let data = readBytes(path)                          // 整文件读入
    if (data.size < 4 || data.size > 512 * 1024 * 1024) { return XuImage(1, 1) } // 范围
    var bestStart: Int64 = -1                           // 最佳起点
    var bestLen: Int64 = 0                              // 最佳长度
    var i: Int64 = 0                                    // 扫描游标
    while (i + 1 < data.size) {                         // 扫描 SOI
        if (data[i] == 0xFF && data[i + 1] == 0xD8) {   // SOI
            let start = i                               // 起点
            var j = i + 2                               // 找 EOI
            while (j + 1 < data.size) {                 // 扫描
                if (data[j] == 0xFF && data[j + 1] == 0xD9) { // EOI
                    let len = j + 2 - start             // 段长
                    if (len > bestLen) { bestStart = start; bestLen = len } // 更大
                    break                               // 本段结束
                }
                j++                                     // 前进
            }
            i = if (j > i + 2) { j } else { i + 2 }     // 跳过本段
        } else {
            i++                                         // 继续扫描
        }
    }
    if (bestStart < 0 || bestLen < 1024) { return XuImage(1, 1) } // 太小放弃
    let jpg = Array<UInt8>(bestLen, repeat: 0)          // 提取缓冲
    i = 0                                               // 拷贝
    while (i < bestLen) { jpg[i] = data[bestStart + i]; i++ } // 逐字节
    makeDirs(tempDir())                                 // 临时目录
    let tmp = tempDir() + "\\raw_" + nowMs().toString() + ".jpg" // 临时文件
    writeBytes(tmp, jpg)                                // 写临时
    let img = loadImage(tmp)                            // 递归加载
    deleteFile(tmp)        // 删除
    if (img.isValid()) { xuLog("RAW 兜底成功：" + path + "（内嵌 JPEG " + bestLen.toString() + " 字节）") } // 日志
    return img                                          // 返回
}

// TGA 解码：常见的未压缩与 RLE 真彩色，够覆盖相机导出。
public func loadTga(path: String): XuImage {            // TGA 解码
    let d = readBytes(path)                             // 文件字节
    if (d.size < 18) { return XuImage(1, 1) }           // 头不完整
    let idLen = Int64(d[0])                             // 标识长度
    let colorMapType = Int64(d[1])                      // 调色板类型
    let imageType = Int64(d[2])                         // 图像类型
    let width = Int64(d[12]) | (Int64(d[13]) << 8)      // 宽
    let height = Int64(d[14]) | (Int64(d[15]) << 8)     // 高
    let bpp = Int64(d[16])                              // 位深
    if (colorMapType != 0 || (imageType != 2 && imageType != 10) || width <= 0 || height <= 0) { return XuImage(1, 1) } // 不支持
    if (bpp != 24 && bpp != 32) { return XuImage(1, 1) } // 只支持真彩色
    let bytesPer = bpp / 8                              // 每像素字节
    let img = XuImage(width, height)                    // 目标
    var pos = 18 + idLen                                // 像素起点
    var written: Int64 = 0                              // 已写像素
    let total = width * height                          // 总像素
    if (imageType == 2) {                               // 未压缩
        while (written < total && pos + bytesPer <= d.size) { // 逐像素
            let x = written % width                     // 列
            let y = written / width                     // 行
            let o = (y * width + x) * 4                 // 目标偏移
            img.px[o] = d[pos]                          // 蓝
            img.px[o + 1] = d[pos + 1]                  // 绿
            img.px[o + 2] = d[pos + 2]                  // 红
            img.px[o + 3] = if (bytesPer == 4) { d[pos + 3] } else { 255 } // 透明
            pos += bytesPer                             // 前进
            written++                                   // 计数
        }
    } else {                                            // RLE
        while (written < total && pos < d.size) {       // 逐包
            let header = Int64(d[pos])                  // 包头
            pos++                                       // 前进
            let count = (header & 0x7F) + 1             // 包内像素数
            if ((header & 0x80) != 0) {                 // 重复包
                if (pos + bytesPer > d.size) { break }  // 防越界
                let b = d[pos]; let g = d[pos + 1]; let r = d[pos + 2] // 颜色
                let a = if (bytesPer == 4) { d[pos + 3] } else { UInt8(255) } // alpha
                pos += bytesPer                         // 前进
                var k: Int64 = 0                        // 循环
                while (k < count && written < total) {  // 写重复像素
                    let o = written * 4                 // 目标偏移
                    img.px[o] = b; img.px[o + 1] = g; img.px[o + 2] = r; img.px[o + 3] = a // 写入
                    written++; k++                      // 计数
                }
            } else {                                    // 原始包
                var k: Int64 = 0                        // 循环
                while (k < count && written < total && pos + bytesPer <= d.size) { // 写原始像素
                    let o = written * 4                 // 目标偏移
                    img.px[o] = d[pos]                  // 蓝
                    img.px[o + 1] = d[pos + 1]          // 绿
                    img.px[o + 2] = d[pos + 2]          // 红
                    img.px[o + 3] = if (bytesPer == 4) { d[pos + 3] } else { 255 } // 透明
                    pos += bytesPer                     // 前进
                    written++; k++                      // 计数
                }
            }
        }
    }
    return img                                          // 返回
}

// PNM 解码：支持 P5 灰度与 P6 彩色，二进制格式。
public func loadPnm(path: String): XuImage {            // PNM 解码
    let d = readBytes(path)                             // 字节
    if (d.size < 2) { return XuImage(1, 1) }            // 太短
    let magic = String.fromUtf8([d[0], d[1]])           // 魔数
    if (magic != "P5" && magic != "P6") { return XuImage(1, 1) } // 不支持
    var pos: Int64 = 2                                  // 跳过魔数
    // 内部小函数：读一个十进制数
    func readNum(): Int64 {
        while (pos < d.size && (d[pos] == 0x20 || d[pos] == 0x0A || d[pos] == 0x0D || d[pos] == 0x09)) { pos++ } // 跳过空白
        if (pos < d.size && d[pos] == 0x23) { while (pos < d.size && d[pos] != 0x0A) { pos++ } } // 跳过注释
        var v: Int64 = 0                                // 数值
        while (pos < d.size && d[pos] >= 0x30 && d[pos] <= 0x39) { v = v * 10 + Int64(d[pos] - 0x30); pos++ } // 累加
        return v                                        // 返回
    }
    let width = readNum()                               // 宽
    let height = readNum()                              // 高
    let maxV = readNum()                                // 最大值
    while (pos < d.size && (d[pos] == 0x20 || d[pos] == 0x0A || d[pos] == 0x0D || d[pos] == 0x09)) { pos++ } // 跳过分隔
    if (width <= 0 || height <= 0 || maxV <= 0) { return XuImage(1, 1) } // 非法
    let img = XuImage(width, height)                    // 目标
    let channels = if (magic == "P6") { 3 } else { 1 }  // 通道数
    var i: Int64 = 0                                    // 像素游标
    while (i < width * height && pos < d.size) {        // 逐像素
        var r: Int64 = 0; var g: Int64 = 0; var b: Int64 = 0 // 颜色
        if (channels == 3) {                            // 彩色
            r = Int64(d[pos]); g = Int64(d[pos + 1]); b = Int64(d[pos + 2]) // 读取
            pos += 3                                    // 前进
        } else {                                        // 灰度
            r = Int64(d[pos]); g = r; b = r             // 复制
            pos++                                       // 前进
        }
        let o = i * 4                                   // 目标偏移
        img.px[o] = UInt8(b * 255 / maxV)               // 蓝
        img.px[o + 1] = UInt8(g * 255 / maxV)           // 绿
        img.px[o + 2] = UInt8(r * 255 / maxV)           // 红
        img.px[o + 3] = 255                             // 不透明
        i++                                             // 下一个
    }
    return img                                          // 返回
}

// 双线性缩放：导出与预览都靠它，徐某保证宽高至少一像素。
public func resample(src: XuImage, targetW: Int64, targetH: Int64): XuImage { // 缩放
    let nw = if (targetW > 0) { targetW } else { 1 }     // 宽下限
    let nh = if (targetH > 0) { targetH } else { 1 }     // 高下限
    let dst = XuImage(nw, nh)                          // 目标
    let sx = Float64(src.w) / Float64(nw)              // 横向比例
    let sy = Float64(src.h) / Float64(nh)              // 纵向比例
    var y: Int64 = 0                                   // 行游标
    while (y < nh) {                                   // 逐行
        var x: Int64 = 0                               // 列游标
        while (x < nw) {                               // 逐列
            let v = src.sampleBilinear((Float64(x) + 0.5) * sx - 0.5, (Float64(y) + 0.5) * sy - 0.5) // 采样
            dst.setArgb(x, y, v)                       // 写入
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// 按长边缩小：预览时使用，原图保持不变。
public func fitPreview(src: XuImage, maxEdge: Int64): XuImage { // 预览缩放
    let edge = maxF(Float64(src.w), Float64(src.h)) // 长边
    if (edge <= Float64(maxEdge)) { return src.cloneImage() } // 已经够小
    let scale = Float64(maxEdge) / edge                // 缩放比
    return resample(src, Int64(Float64(src.w) * scale + 0.5), Int64(Float64(src.h) * scale + 0.5)) // 缩放
}

// 90 度旋转：turns 为 1/2/3。
public func rotateQuarter(src: XuImage, turns: Int64): XuImage { // 直角旋转
    let t = ((turns % 4) + 4) % 4                      // 归一
    if (t == 0) { return src.cloneImage() }            // 不转
    if (t == 2) {                                       // 180 度
        let dst = XuImage(src.w, src.h)                // 同尺寸
        var y: Int64 = 0                               // 行
        while (y < src.h) {                            // 逐行
            var x: Int64 = 0                           // 列
            while (x < src.w) {                        // 逐列
                dst.setArgb(src.w - 1 - x, src.h - 1 - y, src.getArgb(x, y)) // 反向
                x++                                    // 下一列
            }
            y++                                        // 下一行
        }
        return dst                                     // 返回
    }
    let dst = XuImage(src.h, src.w)                    // 宽高互换
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            if (t == 1) { dst.setArgb(src.h - 1 - y, x, src.getArgb(x, y)) } // 顺时针
            else { dst.setArgb(y, src.w - 1 - x, src.getArgb(x, y)) } // 逆时针
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// 水平/垂直翻转。
public func flipImage(src: XuImage, horiz: Bool, vert: Bool): XuImage { // 翻转
    let dst = XuImage(src.w, src.h)                    // 同尺寸
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            let tx = if (horiz) { src.w - 1 - x } else { x } // 目标 X
            let ty = if (vert) { src.h - 1 - y } else { y } // 目标 Y
            dst.setArgb(tx, ty, src.getArgb(x, y))     // 写入
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
    return dst                                         // 返回
}

// 任意角旋转：双线性采样，四周留透明，随后自动裁掉透明边。
public func rotateFree(src: XuImage, degrees: Float64): XuImage { // 自由旋转
    let rad = degrees * XU_DEG2RAD                     // 弧度
    let cosA = cos(rad)                                // 余弦
    let sinA = sin(rad)                                // 正弦
    let cx = Float64(src.w) / 2.0                      // 中心 X
    let cy = Float64(src.h) / 2.0                      // 中心 Y
    let boundW = Int64(abs(Float64(src.w) * cosA) + abs(Float64(src.h) * sinA) + 0.5) // 外接宽
    let boundH = Int64(abs(Float64(src.w) * sinA) + abs(Float64(src.h) * cosA) + 0.5) // 外接高
    let dst = XuImage(boundW, boundH)                  // 目标
    let ncx = Float64(boundW) / 2.0                    // 新中心 X
    let ncy = Float64(boundH) / 2.0                    // 新中心 Y
    var y: Int64 = 0                                   // 行
    while (y < boundH) {                               // 逐行
        var x: Int64 = 0                               // 列
        while (x < boundW) {                           // 逐列
            let dx = Float64(x) - ncx                  // 相对中心 X
            let dy = Float64(y) - ncy                  // 相对中心 Y
            let sxp = dx * cosA + dy * sinA + cx       // 逆变换 X
            let syp = -dx * sinA + dy * cosA + cy      // 逆变换 Y
            if (sxp >= 0.0 && syp >= 0.0 && sxp < Float64(src.w) && syp < Float64(src.h)) { // 在源内
                dst.setArgb(x, y, src.sampleBilinear(sxp, syp)) // 采样
            }
            x++                                    // 下一列
        }
        y++                                        // 下一行
    }
    return trimTransparent(dst)                        // 裁透明边
}

// 裁掉四周全透明像素：自由旋转后需要。
public func trimTransparent(src: XuImage): XuImage {   // 裁透明
    var minX = src.w; var minY = src.h; var maxX: Int64 = -1; var maxY: Int64 = -1 // 边界
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            if (src.px[(y * src.w + x) * 4 + 3] != 0) { // 不透明
                if (x < minX) { minX = x }             // 左边界
                if (y < minY) { minY = y }             // 上边界
                if (x > maxX) { maxX = x }             // 右边界
                if (y > maxY) { maxY = y }             // 下边界
            }
            x++                                    // 下一列
        }
        y++                                        // 下一行
    }
    if (maxX < 0) { return src.cloneImage() }          // 全透明不裁
    return cropImage(src, minX, minY, maxX - minX + 1, maxY - minY + 1) // 裁剪
}

// 裁剪：坐标已换算成像素。
public func cropImage(src: XuImage, x: Int64, y: Int64, w: Int64, h: Int64): XuImage { // 裁剪
    let x0 = clampI(x, 0, src.w - 1)                   // 左
    let y0 = clampI(y, 0, src.h - 1)                   // 上
    let w0 = clampI(w, 1, src.w - x0)                  // 宽
    let h0 = clampI(h, 1, src.h - y0)                  // 高
    let dst = XuImage(w0, h0)                          // 目标
    var yy: Int64 = 0                                  // 行
    while (yy < h0) {                                  // 逐行
        var xx: Int64 = 0                              // 列
        while (xx < w0) {                              // 逐列
            dst.setArgb(xx, yy, src.getArgb(x0 + xx, y0 + yy)) // 复制
            xx++                                       // 下一列
        }
        yy++                                           // 下一行
    }
    return dst                                         // 返回
}

// 把源图按透明度混合到目标图：人脸增强、图片水印都要用。
public func blendImage(dst: XuImage, src: XuImage, ox: Int64, oy: Int64, opacity: Float64): Unit { // 混合
    var y: Int64 = 0                                   // 行
    while (y < src.h) {                                // 逐行
        var x: Int64 = 0                               // 列
        while (x < src.w) {                            // 逐列
            let tx = ox + x                            // 目标 X
            let ty = oy + y                            // 目标 Y
            if (tx >= 0 && ty >= 0 && tx < dst.w && ty < dst.h) { // 在目标内
                let s = src.getArgb(x, y)              // 源像素
                let d = dst.getArgb(tx, ty)            // 目标像素
                let sa = Float64((s >> 24) & 0xFF) / 255.0 * opacity // 源透明
                var out: Int64 = 0                     // 结果
                var shift: Int64 = 0                   // 通道偏移
                while (shift <= 16) {                  // 只混 RGB
                    let sv = Float64((s >> shift) & 0xFF) // 源通道
                    let dv = Float64((d >> shift) & 0xFF) // 目标通道
                    let v = clampI(Int64(lerp(dv, sv, sa) + 0.5), 0, 255) // 插值
                    out = out | (v << shift)           // 组合
                    shift += 8                         // 下一个通道
                }
                let da = Int64((d >> 24) & 0xFF)       // 目标透明
                let aa = clampI(Int64(Float64(da) + sa * (255.0 - Float64(da)) + 0.5), 0, 255) // 合成透明
                out = out | (aa << 24)                 // 组合
                dst.setArgb(tx, ty, out)               // 写入
            }
            x++                                        // 下一列
        }
        y++                                            // 下一行
    }
}

// -----------------------------------------------------------------------------
// 文字与图片水印：交给 GDI+，仓颉负责参数与位置。
// -----------------------------------------------------------------------------

// 宽串长度：GDI+ 的字符数按 UTF-16 单元计算，绝不能传 UTF-8 字节数。
func wideLength(p: CPointer<UInt16>): Int64 {           // 宽串长度
    var n: Int64 = 0                                     // 计数
    while (true) {                                       // 扫描
        if (unsafe { (p + n).read() } == 0) { break }    // 遇零结束
        n++                                              // 前进
    }
    return n                                             // 返回
}

// 量文字宽高：返回 [宽, 高]。
func measureText(g: CPointer<UInt8>, wide: CPointer<UInt16>, len: Int64, font: CPointer<UInt8>): Array<Float64> { // 文字尺寸
    let layout = LibC.malloc<UInt8>(count: 16)         // RectF 布局
    let bounds = LibC.malloc<UInt8>(count: 16)         // RectF 结果
    var i: Int64 = 0                                   // 清零
    while (i < 16) { unsafe { (layout + i).write(0); (bounds + i).write(0) }; i++ }
    unsafe {
        CPointer<Float32>(layout).write(0.0)           // X
        CPointer<Float32>(layout + 4).write(0.0)       // Y
        CPointer<Float32>(layout + 8).write(100000.0)  // 宽
        CPointer<Float32>(layout + 12).write(100000.0) // 高
    }
    let fmtHolder = LibC.malloc<CPointer<UInt8>>(count: 1) // 格式句柄
    unsafe { GdipCreateStringFormat(0, 0, fmtHolder) } // 创建格式
    let fmt = unsafe { fmtHolder.read() }              // 格式
    unsafe { GdipMeasureString(g, wide, Int32(len), font, layout, fmt, bounds, CPointer<Int32>(), CPointer<Int32>()) } // 量
    let w = Float64(unsafe { CPointer<Float32>(bounds + 8).read() }) // 宽
    let h = Float64(unsafe { CPointer<Float32>(bounds + 12).read() }) // 高
    unsafe { GdipDeleteStringFormat(fmt); LibC.free(fmtHolder); LibC.free(layout); LibC.free(bounds) } // 释放
    return [w, h]                                      // 返回
}

// 在图像上画文字水印：九宫格、平铺、旋转、边距、透明度全部支持。
public func drawTextWatermark(img: XuImage, p: XuParams): Unit { // 文字水印
    if (!p.wmEnabled || p.wmText.size == 0) { return } // 无文字
    if (!g_gdipReady) { gdiplusInit() }                // 确保 GDI+
    let buf = arrToBuf(img.px)                         // 像素缓冲
    let holder = LibC.malloc<CPointer<UInt8>>(count: 1) // 位图句柄
    unsafe { GdipCreateBitmapFromScan0(Int32(img.w), Int32(img.h), Int32(img.w * 4), 0x26200A, buf, holder) } // 建图
    let bmp = unsafe { holder.read() }                 // 位图
    let gh = LibC.malloc<CPointer<UInt8>>(count: 1)    // 图形句柄
    unsafe { GdipGetImageGraphicsContext(bmp, gh) }    // 上下文
    let g = unsafe { gh.read() }                       // 上下文
    unsafe {
        GdipSetTextRenderingHint(g, 3)                 // 抗锯齿网格拟合
        GdipSetSmoothingMode(g, 4)                     // 抗锯齿
    }
    let shortEdge = Float64(if (img.w < img.h) { img.w } else { img.h }) // 短边
    let fontSize = shortEdge * clampF(p.wmSize, 0.5, 40.0) / 100.0 // 字号
    let familyName = if (p.wmFontFamily.size > 0) { p.wmFontFamily } else { "Microsoft YaHei" } // 字体名
    let wideName = toWide(familyName)                  // 宽字体名
    let famHolder = LibC.malloc<CPointer<UInt8>>(count: 1) // 字体族句柄
    var st = unsafe { GdipCreateFontFamilyFromName(wideName, CPointer<UInt8>(), famHolder) } // 创建字体族
    unsafe { LibC.free(wideName) }                     // 释放宽名
    if (st != 0) { unsafe { GdipDeleteGraphics(g); GdipDisposeImage(bmp); LibC.free(buf); LibC.free(holder); LibC.free(gh) }; return } // 失败
    let fam = unsafe { famHolder.read() }              // 字体族
    let fontHolder = LibC.malloc<CPointer<UInt8>>(count: 1) // 字体句柄
    st = unsafe { GdipCreateFont(fam, Float32(fontSize), 0, 2, fontHolder) } // 创建字体（像素单位）
    if (st != 0) { unsafe { GdipDeleteFontFamily(fam); GdipDeleteGraphics(g); GdipDisposeImage(bmp); LibC.free(buf); LibC.free(holder); LibC.free(gh); LibC.free(famHolder) }; return } // 失败
    let font = unsafe { fontHolder.read() }            // 字体
    let wideText = toWide(p.wmText)                    // 宽文字
    let textLen = wideLength(wideText)                 // UTF-16 字符数
    let size = measureText(g, wideText, textLen, font) // 量尺寸
    let tw = if (size[0] > 1.0) { size[0] } else { Float64(textLen) * fontSize * 0.6 } // 估算兜底
    let th = if (size[1] > 1.0) { size[1] } else { fontSize * 1.4 } // 估算兜底
    // 颜色：wmColor 的 ARGB 与 wmOpacity 相乘。
    let baseAlpha = Float64((p.wmColor >> 24) & 0xFF) / 255.0 // 颜色透明
    let alpha = clampI(Int64(baseAlpha * clampF(p.wmOpacity, 0.0, 100.0) / 100.0 * 255.0 + 0.5), 0, 255) // 最终透明
    let argb = ((alpha & 0xFF) << 24) | (p.wmColor & 0x00FFFFFF) // 合成 ARGB
    let brushHolder = LibC.malloc<CPointer<UInt8>>(count: 1) // 画刷句柄
    unsafe { GdipCreateSolidFill(UInt32(argb), brushHolder) } // 创建画刷
    let brush = unsafe { brushHolder.read() }          // 画刷
    let fmtHolder = LibC.malloc<CPointer<UInt8>>(count: 1) // 格式句柄
    unsafe { GdipCreateStringFormat(0, 0, fmtHolder) }  // 对齐格式
    let fmt = unsafe { fmtHolder.read() }              // 格式
    let margin = shortEdge * clampF(p.wmMargin, 0.0, 20.0) / 100.0 // 边距
    // 内部小函数：在 (cx,cy) 处画文字（中心定位、可旋转）
    func drawAt(cx: Float64, cy: Float64): Unit {
        let state = LibC.malloc<UInt32>(count: 1)      // 状态
        unsafe { GdipSaveGraphics(g, state) }          // 保存
        unsafe {
            GdipTranslateWorldTransform(g, Float32(cx), Float32(cy), 1) // 移到中心
            GdipRotateWorldTransform(g, Float32(p.wmRotation), 1) // 旋转
            GdipTranslateWorldTransform(g, Float32(-tw / 2.0), Float32(-th / 2.0), 1) // 左上
        }
        let layout = LibC.malloc<UInt8>(count: 16)     // 布局
        var i: Int64 = 0                               // 清零
        while (i < 16) { unsafe { (layout + i).write(0) }; i++ }
        unsafe {
            CPointer<Float32>(layout + 8).write(Float32(tw + 4.0)) // 宽
            CPointer<Float32>(layout + 12).write(Float32(th + 4.0)) // 高
            GdipDrawString(g, wideText, Int32(textLen), font, layout, fmt, brush) // 画
            LibC.free(layout)                          // 释放布局
            GdipRestoreGraphics(g, state.read())       // 恢复
            LibC.free(state)                           // 释放状态
        }
    }
    let W = Float64(img.w)                             // 宽
    let H = Float64(img.h)                             // 高
    if (p.wmTile) {                                    // 平铺
        let stepX = tw + margin * 2.0                  // 横向步长
        let stepY = th + margin * 2.0                  // 纵向步长
        var yy = stepY / 2.0                           // 起始 Y
        while (yy < H) {                               // 逐行
            var xx = stepX / 2.0                       // 起始 X
            while (xx < W) {                           // 逐列
                drawAt(xx, yy)                         // 画一个
                xx += stepX                            // 前进
            }
            yy += stepY                                // 下一行
        }
    } else {                                           // 九宫格
        let pos = clampI(p.wmPosition, 0, 8)           // 位置
        let col = pos % 3                              // 列 0..2
        let row = pos / 3                              // 行 0..2
        var cx = W / 2.0                               // 默认居中
        if (col == 0) { cx = margin + tw / 2.0 }       // 左
        else if (col == 2) { cx = W - margin - tw / 2.0 } // 右
        var cy = H / 2.0                               // 默认居中
        if (row == 0) { cy = margin + th / 2.0 }       // 上
        else if (row == 2) { cy = H - margin - th / 2.0 } // 下
        drawAt(cx, cy)                                 // 画一个
    }
    unsafe {
        GdipDeleteStringFormat(fmt); LibC.free(fmtHolder) // 释放格式
        GdipDeleteBrush(brush); LibC.free(brushHolder) // 释放画刷
        GdipDeleteFont(font); LibC.free(fontHolder)    // 释放字体
        GdipDeleteFontFamily(fam); LibC.free(famHolder) // 释放字体族
        LibC.free(wideText)                            // 释放宽串
        GdipDeleteGraphics(g)                          // 释放上下文
        GdipDisposeImage(bmp)                          // 释放位图
    }
    img.px = bufToArr(buf, img.w * img.h * 4)          // 回写像素
    unsafe { LibC.free(buf); LibC.free(holder); LibC.free(gh) } // 释放
}

// 图片水印：把水印图按比例缩放后叠到九宫格位置或平铺。
public func drawImageWatermark(img: XuImage, p: XuParams): Unit { // 图片水印
    if (!p.wmEnabled || p.wmImagePath.size == 0) { return } // 无图片
    let mark = loadImage(p.wmImagePath)                // 载入水印
    if (!mark.isValid()) { return }                    // 失败
    let targetW = clampI(Int64(Float64(img.w) * clampF(p.wmImageScale, 1.0, 100.0) / 100.0), 1, img.w) // 目标宽
    let targetH = Int64(Float64(mark.h) * Float64(targetW) / Float64(mark.w) + 0.5) // 等比高
    let scaled = resample(mark, targetW, targetH)      // 缩放
    let margin = Int64(Float64(if (img.w < img.h) { img.w } else { img.h }) * clampF(p.wmMargin, 0.0, 20.0) / 100.0) // 边距
    if (p.wmTile) {                                    // 平铺
        var y = margin                                // 起始 Y
        while (y < img.h) {                            // 逐行
            var x = margin                             // 起始 X
            while (x < img.w) {                        // 逐列
                blendImage(img, scaled, x, y, p.wmOpacity / 100.0) // 混合
                x += scaled.w + margin                     // 前进
            }
            y += scaled.h + margin                         // 下一行
        }
        return                                         // 完成
    }
    let pos = clampI(p.wmPosition, 0, 8)               // 位置
    let col = pos % 3                                  // 列
    let row = pos / 3                                  // 行
    var x = (img.w - scaled.w) / 2                      // 默认居中
    if (col == 0) { x = margin }                       // 左
    else if (col == 2) { x = img.w - scaled.w - margin } // 右
    var y = (img.h - scaled.h) / 2                      // 默认居中
    if (row == 0) { y = margin }                       // 上
    else if (row == 2) { y = img.h - scaled.h - margin } // 下
    blendImage(img, scaled, x, y, p.wmOpacity / 100.0) // 混合
}

// EXIF 信息：简单字段类，前端直接显示。
public class ExifInfo {                                 // EXIF 结果
    public var make: String = ""                        // 厂商
    public var model: String = ""                       // 机型
    public var dateTime: String = ""                    // 拍摄时间
    public var exposureTime: String = ""                // 快门
    public var fNumber: String = ""                     // 光圈
    public var iso: String = ""                         // 感光度
    public var focalLength: String = ""                 // 焦距
    public var orientation: Int64 = 1                   // 方向
    public var width: Int64 = 0                         // 宽
    public var height: Int64 = 0                        // 高
}

// 读 EXIF：只解析 JPEG APP1 里的 IFD0 与 Exif 子 IFD 常用字段。
public func readExif(path: String): ExifInfo {          // 读 EXIF
    let e = ExifInfo()                                  // 结果
    let d = readBytes(path)                             // 字节
    if (d.size < 4 || d[0] != 0xFF || d[1] != 0xD8) { return e } // 非 JPEG
    var pos: Int64 = 2                                  // 段游标
    while (pos + 4 < d.size) {                          // 扫描段
        if (d[pos] != 0xFF) { break }                   // 段标记
        let marker = Int64(d[pos + 1])                  // 标记
        let len = (Int64(d[pos + 2]) << 8) | Int64(d[pos + 3]) // 段长
        if (marker == 0xE1 && pos + 10 < d.size) {      // APP1
            let hdr = pos + 4                           // 段体
            if (String.fromUtf8([d[hdr], d[hdr + 1], d[hdr + 2], d[hdr + 3]]) == "Exif") { // Exif 标识
                parseExifTiff(d, hdr + 6, e)            // 解析 TIFF
                return e                                // 完成
            }
        }
        if (marker == 0xDA) { break }                   // 进入图像数据
        pos += 2 + len                                  // 下一段
    }
    return e                                            // 返回
}

// 解析 EXIF 里的 TIFF 结构：小端/大端都支持。
func parseExifTiff(d: Array<UInt8>, base: Int64, e: ExifInfo): Unit { // TIFF 解析
    if (base + 8 > d.size) { return }                   // 太短
    let little = d[base] == 0x49                        // 是否小端
    // 内部小函数：读十六位
    func rd16(off: Int64): Int64 {
        if (off + 1 >= d.size) { return 0 }             // 越界
        if (little) { return Int64(d[off]) | (Int64(d[off + 1]) << 8) } // 小端
        return (Int64(d[off]) << 8) | Int64(d[off + 1]) // 大端
    }
    // 内部小函数：读三十二位
    func rd32(off: Int64): Int64 {
        if (off + 3 >= d.size) { return 0 }             // 越界
        if (little) { return Int64(d[off]) | (Int64(d[off + 1]) << 8) | (Int64(d[off + 2]) << 16) | (Int64(d[off + 3]) << 24) } // 小端
        return (Int64(d[off]) << 24) | (Int64(d[off + 1]) << 16) | (Int64(d[off + 2]) << 8) | Int64(d[off + 3]) // 大端
    }
    // 内部小函数：读 ASCII 值
    func rdStr(off: Int64, count: Int64): String {
        var s = ""                                      // 结果
        var i: Int64 = 0                                // 游标
        while (i < count && off + i < d.size && d[off + i] != 0) { s += String.fromUtf8([d[off + i]]); i++ } // 逐字节
        return trimAsciiExt(s)                            // 去掉空白
    }
    let ifd0 = base + rd32(base + 4)                    // IFD0 位置
    let n0 = rd16(ifd0)                                 // 条目数
    var i: Int64 = 0                                    // 游标
    var exifIfd: Int64 = 0                              // Exif 子 IFD
    while (i < n0) {                                    // 扫描条目
        let entry = ifd0 + 2 + i * 12                   // 条目位置
        let tag = rd16(entry)                           // 标签
        let typ = rd16(entry + 2)                       // 类型
        let count = rd32(entry + 4)                     // 数量
        let valOff = entry + 8                          // 值或偏移
        if (tag == 271) { e.make = rdStr(if (count > 4) { base + rd32(valOff) } else { valOff }, count) } // 厂商
        else if (tag == 272) { e.model = rdStr(if (count > 4) { base + rd32(valOff) } else { valOff }, count) } // 机型
        else if (tag == 274) { e.orientation = if (typ == 3) { rd16(valOff) } else { rd32(valOff) } } // 方向
        else if (tag == 34665) { exifIfd = base + rd32(valOff) } // Exif 子 IFD
        i++                                             // 下一个
    }
    if (exifIfd > 0) {                                  // 解析 Exif 子 IFD
        let n1 = rd16(exifIfd)                          // 条目数
        i = 0                                           // 游标
        while (i < n1) {                                // 扫描
            let entry = exifIfd + 2 + i * 12            // 条目
            let tag = rd16(entry)                       // 标签
            let typ = rd16(entry + 2)                   // 类型
            let count = rd32(entry + 4)                 // 数量
            let valOff = entry + 8                      // 值
            if (tag == 36867) { e.dateTime = rdStr(if (count > 4) { base + rd32(valOff) } else { valOff }, count) } // 拍摄时间
            else if (tag == 33434) {                    // 快门
                let num = if (typ == 5) { rd32(base + rd32(valOff)) } else { rd32(valOff) } // 分子
                let den = if (typ == 5) { rd32(base + rd32(valOff) + 4) } else { 1 } // 分母
                if (den > 0) { e.exposureTime = "1/" + (den / if (num > 0) { num } else { 1 }).toString() + "s" } // 格式化
            }
            else if (tag == 33437) {                    // 光圈
                let num = if (typ == 5) { rd32(base + rd32(valOff)) } else { rd32(valOff) } // 分子
                let den = if (typ == 5) { rd32(base + rd32(valOff) + 4) } else { 1 } // 分母
                if (den > 0) { e.fNumber = "f/" + fmtFixed(Float64(num) / Float64(den), 1) } // 格式化
            }
            else if (tag == 34855) { e.iso = (if (typ == 3) { rd16(valOff) } else { rd32(valOff) }).toString() } // ISO
            else if (tag == 37386) {                    // 焦距
                let num = if (typ == 5) { rd32(base + rd32(valOff)) } else { rd32(valOff) } // 分子
                let den = if (typ == 5) { rd32(base + rd32(valOff) + 4) } else { 1 } // 分母
                if (den > 0) { e.focalLength = fmtFixed(Float64(num) / Float64(den), 0) + "mm" } // 格式化
            }
            i++                                         // 下一个
        }
    }
}

// 去 ASCII 空白：EXIF 字符串常带尾部空格。
func trimAsciiExt(s: String): String {                  // 去空白
    var a = 0                                           // 左端
    var b = s.size                                      // 右端
    let bytes = s.toArray()                             // 字节
    while (a < b && (bytes[a] == 0x20 || bytes[a] == 0x09 || bytes[a] == 0x0A || bytes[a] == 0x0D)) { a++ } // 去左
    while (b > a && (bytes[b - 1] == 0x20 || bytes[b - 1] == 0x09 || bytes[b - 1] == 0x0A || bytes[b - 1] == 0x0D)) { b-- } // 去右
    return s[a..b]                                      // 截取
}




