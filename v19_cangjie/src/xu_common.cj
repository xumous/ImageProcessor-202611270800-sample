// =============================================================================
// xu_common.cj —— 光影工坊仓颉版公共层（作者：徐某）
// 这一层放全工程都要用的东西：数学、颜色、JSON、字符串、文件、日志、时间。
// 徐某写这一层时只依赖仓颉标准库，保证纯仓颉算法可以独立编译、独立自检。
// 每一行都配中文注释：做什么 / 为什么 / 用什么知识 / 难不难 / 与何处关联。
// =============================================================================
package xuvision                                       // 统一包名，所有模块共享同一个包

import std.collection.*                                // ArrayList 等容器，JSON 节点要用
import std.fs.*                                        // 文件读写与目录创建
import std.env.*                                       // 读取用户目录等环境变量
import std.math.*                                      // pow/log/exp/sqrt 等数学函数
import std.time.*                                      // 日志需要本地时间

// 圆周率常量：三角函数与角度换算都靠它，徐某在这里写下这一行。
public let XU_PI: Float64 = 3.14159265358979323846     // 双精度圆周率
public let XU_DEG2RAD: Float64 = XU_PI / 180.0         // 角度转弧度系数
public let XU_RAD2DEG: Float64 = 180.0 / XU_PI         // 弧度转角度系数
public let XU_MAX_PATH: Int64 = 1024                   // 统一最大路径长度，够拼长文件名
public let XU_MAX_CURVE_POINTS: Int64 = 16             // 单条曲线最多十六个控制点
public let XU_HSL_BANDS: Int64 = 8                     // 八个 HSL 色区，与规格一致

// 浮点钳制：把 v 限制在 lo..hi，参数和像素处理离不开它。
public func clampF(v: Float64, lo: Float64, hi: Float64): Float64 { // 徐某写下钳制函数
    if (v < lo) { return lo }                          // 低于下界取下界
    if (v > hi) { return hi }                          // 高于上界取上界
    return v                                           // 区间内原样返回
}

// 整数钳制：闭区间，写回字节值时到处都要用。
public func clampI(v: Int64, lo: Int64, hi: Int64): Int64 { // 整数版钳制
    if (v < lo) { return lo }                          // 下界
    if (v > hi) { return hi }                          // 上界
    return v                                           // 原值
}

// 线性插值：t=0 得 a，t=1 得 b；参数混合与采样都用它。
public func lerp(a: Float64, b: Float64, t: Float64): Float64 { // 标准插值公式
    return a + (b - a) * t                             // 一行写完，徐某很满意
}

// 平滑阶梯：e0..e1 之间从 0 平滑到 1，两端导数为零。
public func smoothstep(e0: Float64, e1: Float64, x: Float64): Float64 { // 平滑函数
    let t = clampF((x - e0) / (e1 - e0), 0.0, 1.0)     // 先归一化再钳制
    return t * t * (3.0 - 2.0 * t)                     // 经典三次多项式
}

// 0..1 浮点转 0..255 字节：先钳制再四舍五入，所有写像素的出口都经过它。
public func unitToByte(v: Float64): Int64 {             // 单位值转字节
    return clampI(Int64(clampF(v, 0.0, 1.0) * 255.0 + 0.5), 0, 255) // 四舍五入后钳制
}

// sRGB 编码值转线性光：曝光、模糊必须在物理线性空间里做。
public func srgbToLinear(v: Float64): Float64 {         // sRGB 解码
    if (v <= 0.04045) { return v / 12.92 }              // 低亮度段线性
    return pow((v + 0.055) / 1.055, 2.4)                // 高亮度段幂函数
}

// 线性光转 sRGB 编码值：输出前必须回来，否则画面发灰。
public func linearToSrgb(v: Float64): Float64 {         // sRGB 编码
    if (v <= 0.0031308) { return v * 12.92 }            // 低亮度段
    return 1.055 * pow(v, 1.0 / 2.4) - 0.055            // 高亮度段
}

// Rec.709 亮度，输入 0..255：人眼对绿最敏感，所以绿权重最大。
public func luma709(r: Float64, g: Float64, b: Float64): Float64 { // 亮度公式
    return 0.2126 * r + 0.7152 * g + 0.0722 * b         // 三权重之和为一
}

// 四舍五入成整数：正负分别加半再截断，避免银行家舍入。
public func roundI(v: Float64): Int64 {                 // 安全取整
    if (v >= 0.0) { return Int64(v + 0.5) }             // 正数加半
    return Int64(v - 0.5)                               // 负数减半
}

// 取较小值：C 标准库的 fmin 在这里不直接可用，徐某自己写。
public func minF(a: Float64, b: Float64): Float64 {     // 二元最小值
    if (a < b) { return a }                             // a 小
    return b                                            // 否则 b
}

// 取较大值：配对 minF 使用。
public func maxF(a: Float64, b: Float64): Float64 {     // 二元最大值
    if (a > b) { return a }                             // a 大
    return b                                            // 否则 b
}

// 色温转近似 RGB 乘数：Tanner Helland 黑体近似，2000K..12000K 足够平滑。
public func kelvinToRgb(kelvin: Float64): Array<Float64> { // 返回三分量数组
    let k = clampF(kelvin, 1000.0, 40000.0) / 100.0     // 公式要求先除以一百
    var r = 255.0                                       // 红初值
    var g = 255.0                                       // 绿初值
    var b = 255.0                                       // 蓝初值
    if (k <= 66.0) {                                     // 低温段：红满，绿蓝对数
        r = 255.0                                       // 红饱和
        g = 99.4708025861 * log(k) - 161.1195681661     // 绿对数近似
        if (k <= 19.0) { b = 0.0 } else { b = 138.5177312231 * log(k - 10.0) - 305.0447927307 } // 蓝分段
    } else {                                             // 高温段：蓝满，红绿幂函数
        r = 329.698727446 * pow(k - 60.0, -0.1332047592) // 红幂函数
        g = 288.1221695283 * pow(k - 60.0, -0.0755148492) // 绿幂函数
        b = 255.0                                       // 蓝饱和
    }
    return [clampF(r, 0.0, 255.0) / 255.0, clampF(g, 0.0, 255.0) / 255.0, clampF(b, 0.0, 255.0) / 255.0] // 归一化返回
}

// RGB 转 HSV：h 在 0..360，s/v 在 0..1，颜色调整的基础。
public func rgbToHsv(r: Float64, g: Float64, b: Float64): Array<Float64> { // 返回 h,s,v
    var maxV = r                                        // 最大通道
    if (g > maxV) { maxV = g }                          // 比较绿
    if (b > maxV) { maxV = b }                          // 比较蓝
    var minV = r                                        // 最小通道
    if (g < minV) { minV = g }                          // 比较绿
    if (b < minV) { minV = b }                          // 比较蓝
    let delta = maxV - minV                             // 色差
    var h = 0.0                                         // 色相初值
    var s = 0.0                                         // 饱和初值
    if (maxV > 1e-9) { s = delta / maxV }               // 防止除零
    if (delta > 1e-9) {                                 // 有彩色才计算色相
        if (maxV == r) { h = 60.0 * fmod((g - b) / delta, 6.0) } // 红区
        else if (maxV == g) { h = 60.0 * ((b - r) / delta + 2.0) } // 绿区
        else { h = 60.0 * ((r - g) / delta + 4.0) }     // 蓝区
        if (h < 0.0) { h += 360.0 }                     // 拉回正角度
    }
    return [h, s, maxV]                                 // 返回三元组
}

// HSV 转 RGB：所有分量 0..1，h 0..360。
public func hsvToRgb(h: Float64, s: Float64, v: Float64): Array<Float64> { // 返回 r,g,b
    var hh = fmod(h, 360.0)                             // 先归一到一圈
    if (hh < 0.0) { hh += 360.0 }                       // 负角度修正
    let c = v * s                                       // 色度
    let x = c * (1.0 - abs(fmod(hh / 60.0, 2.0) - 1.0)) // 中间分量
    let m = v - c                                       // 提亮偏移
    var rr = 0.0                                        // 红临时
    var gg = 0.0                                        // 绿临时
    var bb = 0.0                                        // 蓝临时
    if (hh < 60.0) { rr = c; gg = x; bb = 0.0 }         // 红到黄
    else if (hh < 120.0) { rr = x; gg = c; bb = 0.0 }   // 黄到绿
    else if (hh < 180.0) { rr = 0.0; gg = c; bb = x }   // 绿到青
    else if (hh < 240.0) { rr = 0.0; gg = x; bb = c }   // 青到蓝
    else if (hh < 300.0) { rr = x; gg = 0.0; bb = c }   // 蓝到洋红
    else { rr = c; gg = 0.0; bb = x }                   // 洋红到红
    return [rr + m, gg + m, bb + m]                     // 加偏移返回
}

// 确定性哈希噪声：同一坐标同一 seed 永远得到同一值，胶片颗粒靠它。
public func noiseHash(x: Int64, y: Int64, seed: Int64): Float64 { // 返回 -1..1
    var v = (x * 374761393 + y * 668265263 + seed * 2246822519) & 0xFFFFFFFF // 混合并截三十二位
    v = ((v ^ (v >> 13)) * 1274126177) & 0xFFFFFFFF      // 第一次混淆并截断
    v = v ^ (v >> 16)                                   // 第二次混淆
    return Float64(v & 0xFFFF) / 32767.5 - 1.0          // 映射到 -1..1
}

// -----------------------------------------------------------------------------
// 字符串与数字格式化
// -----------------------------------------------------------------------------

// 把浮点格式化成固定小数位：.cube 与 JSON 都要稳定输出。
public func fmtFixed(v: Float64, digits: Int64): String { // 固定小数位格式化
    var scale = 1.0                                     // 比例因子
    var i: Int64 = 0                                    // 循环计数
    while (i < digits) { scale *= 10.0; i++ }           // 十的幂
    let neg = v < 0.0                                   // 是否为负
    var n = roundI(abs(v) * scale)                     // 放大后四舍五入
    var digitsPart = (n % Int64(scale)).toString()      // 小数部分
    while (digitsPart.size < digits) { digitsPart = "0" + digitsPart } // 补前导零
    let intPart = (n / Int64(scale)).toString()         // 整数部分
    if (digits <= 0) { if (neg) { return "-" + intPart }; return intPart } // 无小数
    let body = intPart + "." + digitsPart               // 拼接
    if (neg) { return "-" + body }                      // 负号
    return body                                         // 返回
}

// 数字转字符串：整数不带小数点，小数用仓颉自带表示。
public func numStr(v: Float64): String {                // JSON 数字输出
    if (abs(v - Float64(roundI(v))) < 1e-9) { return roundI(v).toString() } // 整数
    return v.toString()                                 // 小数原样
}

// JSON 字符串转义：引号、反斜杠、控制字符都要处理；UTF-8 多字节必须整段拷贝。
public func jsonEscape(s: String): String {             // 生成 JSON 字符串体
    let sb = StringBuilder()                            // 结果缓冲
    let bytes = s.toArray()                             // 逐字节处理
    let chunk = ArrayList<UInt8>()                      // 普通字符片段
    var i: Int64 = 0                                    // 游标
    while (i < bytes.size) {                            // 扫描
        let c = bytes[i]                                // 当前字节
        var special = false                             // 是否需要转义
        var esc = ""                                    // 转义文本
        if (c == 0x22) { special = true; esc = "\\\"" } // 双引号
        else if (c == 0x5C) { special = true; esc = "\\\\" } // 反斜杠
        else if (c == 0x0A) { special = true; esc = "\\n" } // 换行
        else if (c == 0x0D) { special = true; esc = "\\r" } // 回车
        else if (c == 0x09) { special = true; esc = "\\t" } // 制表
        else if (c < 0x20) { special = true; esc = "\\u00" + hex2(c) } // 其它控制字符
        if (special) {                                  // 需要转义
            if (chunk.size > 0) { sb.append(String.fromUtf8(chunk.toArray())); chunk.clear() } // 先冲刷普通片段
            sb.append(esc)                              // 再写转义
        } else {                                        // 普通字节
            chunk.add(c)                                // 进片段
        }
        i++                                             // 前进
    }
    if (chunk.size > 0) { sb.append(String.fromUtf8(chunk.toArray())) } // 冲刷尾部
    return sb.toString()                                // 返回
}

// 查找字节字符位置：字符串 find 在 1.2.1 不稳定，徐某自己写。
public func indexOfChar(s: String, ch: UInt8): Int64 {  // 查找字符
    let b = s.toArray()                                 // 字节
    var i: Int64 = 0                                    // 游标
    while (i < b.size) {                                // 扫描
        if (b[i] == ch) { return i }                    // 命中
        i++                                             // 前进
    }
    return -1                                           // 未找到
}

// 字节转两位十六进制大写：JSON 转义与调试都要用。
public func hex2(v: UInt8): String {                    // 徐某写下十六进制助手
    let digits = "0123456789ABCDEF"                     // 十六进制字符表
    let hi = Int64(v) / 16                              // 高位
    let lo = Int64(v) % 16                              // 低位
    return digits[hi..hi + 1] + digits[lo..lo + 1]      // 两字符拼接
}

// -----------------------------------------------------------------------------
// 迷你 JSON：只支持标准 JSON 子集，但足够读写预设、设置与前端请求。
// -----------------------------------------------------------------------------

// JSON 节点：用 kind 区分类型，数组与对象共用两个列表。
public class Json {                                     // 徐某定义 JSON 节点
    public var kind: Int64 = 0                          // 0 null 1 bool 2 num 3 str 4 arr 5 obj
    public var num: Float64 = 0.0                       // 数字值
    public var b: Bool = false                          // 布尔值
    public var s: String = ""                           // 字符串值
    public var arr: ArrayList<Json> = ArrayList<Json>() // 数组元素
    public var keys: ArrayList<String> = ArrayList<String>() // 对象键
    public var vals: ArrayList<Json> = ArrayList<Json>() // 对象值

    // 取对象成员：找不到返回空节点，调用方永远不用判空。
    public func get(key: String): Json {                // 按名字取成员
        var i: Int64 = 0                                // 游标
        while (i < keys.size) {                         // 线性扫描
            if (keys[i] == key) { return vals[i] }      // 命中
            i++                                         // 下一个
        }
        return Json()                                   // 未找到返回空
    }

    // 读字符串：类型不符时用默认值。
    public func strOf(key: String, def: String): String { // 字符串成员
        let j = get(key)                                // 取成员
        if (j.kind == 3) { return j.s }                 // 类型正确
        return def                                      // 默认
    }

    // 读数字：允许整数与浮点。
    public func numOf(key: String, def: Float64): Float64 { // 数字成员
        let j = get(key)                                // 取成员
        if (j.kind == 2) { return j.num }               // 类型正确
        return def                                      // 默认
    }

    // 读布尔：前端常用。
    public func boolOf(key: String, def: Bool): Bool {  // 布尔成员
        let j = get(key)                                // 取成员
        if (j.kind == 1) { return j.b }                 // 类型正确
        return def                                      // 默认
    }

    // 读子对象：不存在时返回空节点。
    public func objOf(key: String): Json {              // 子对象
        return get(key)                                 // 直接复用
    }

    // 添加成员：序列化预设时从空对象开始拼。
    public func putStr(key: String, value: String): Unit { // 写字符串
        let j = Json()                                  // 新建节点
        j.kind = 3                                      // 字符串类型
        j.s = value                                     // 赋值
        keys.add(key); vals.add(j)                      // 追加
    }

    // 添加数字成员。
    public func putNum(key: String, value: Float64): Unit { // 写数字
        let j = Json()                                  // 新建节点
        j.kind = 2                                      // 数字类型
        j.num = value                                   // 赋值
        keys.add(key); vals.add(j)                      // 追加
    }

    // 添加布尔成员。
    public func putBool(key: String, value: Bool): Unit { // 写布尔
        let j = Json()                                  // 新建节点
        j.kind = 1                                      // 布尔类型
        j.b = value                                     // 赋值
        keys.add(key); vals.add(j)                      // 追加
    }

    // 添加任意子节点。
    public func putJson(key: String, value: Json): Unit { // 写节点
        keys.add(key); vals.add(value)                  // 追加
    }
}

// JSON 解析器：递归下降，够用就好，徐某不追求完全符合 RFC。
public class JsonParser {                               // 解析器状态
    var data: Array<UInt8>                              // 原始字节
    var pos: Int64 = 0                                  // 游标
    var err: String = ""                                // 错误信息

    public init(text: String) {                         // 从字符串构造
        this.data = text.toArray()                      // 转成字节数组
    }

    // 跳过空白：空格、制表、回车、换行。
    func skipWs(): Unit {                               // 跳过空白
        while (pos < data.size) {                       // 还有字节
            let c = data[pos]                           // 当前字节
            if (c == 0x20 || c == 0x09 || c == 0x0A || c == 0x0D) { pos++ } // 空白前进
            else { return }                             // 非空白停止
        }
    }

    // 解析一个值：对象、数组、字符串、数字、布尔、null。
    public func parse(): Json {                         // 入口
        skipWs()                                        // 跳过前导空白
        if (pos >= data.size) { return Json() }         // 空文档
        let c = data[pos]                               // 首字符
        if (c == 0x7B) { return parseObject() }         // {
        if (c == 0x5B) { return parseArray() }          // [
        if (c == 0x22) { return parseString() }         // "
        if (c == 0x74) { pos += 4; let j = Json(); j.kind = 1; j.b = true; return j } // true
        if (c == 0x66) { pos += 5; let j = Json(); j.kind = 1; j.b = false; return j } // false
        if (c == 0x6E) { pos += 4; return Json() }      // null
        return parseNumber()                            // 其余按数字
    }

    // 解析对象：键必须是字符串。
    func parseObject(): Json {                          // 对象解析
        let obj = Json()                                // 新对象
        obj.kind = 5                                    // 对象类型
        pos++                                           // 跳过 {
        skipWs()                                        // 跳过空白
        if (pos < data.size && data[pos] == 0x7D) { pos++; return obj } // 空对象
        while (pos < data.size) {                       // 循环成员
            skipWs()                                    // 跳过空白
            let keyNode = parseString()                 // 键
            let key = keyNode.s                        // 键名
            skipWs()                                    // 跳过空白
            if (pos < data.size && data[pos] == 0x3A) { pos++ } // 冒号
            let val = parse()                           // 值
            obj.keys.add(key)                           // 记录键
            obj.vals.add(val)                           // 记录值
            skipWs()                                    // 跳过空白
            if (pos < data.size && data[pos] == 0x2C) { pos++; continue } // 逗号继续
            if (pos < data.size && data[pos] == 0x7D) { pos++; break } // 结束
            break                                       // 意外结束
        }
        return obj                                      // 返回对象
    }

    // 解析数组：元素任意。
    func parseArray(): Json {                           // 数组解析
        let arr = Json()                                // 新数组
        arr.kind = 4                                    // 数组类型
        pos++                                           // 跳过 [
        skipWs()                                        // 跳过空白
        if (pos < data.size && data[pos] == 0x5D) { pos++; return arr } // 空数组
        while (pos < data.size) {                       // 循环元素
            let v = parse()                             // 解析一个
            arr.arr.add(v)                              // 追加
            skipWs()                                    // 跳过空白
            if (pos < data.size && data[pos] == 0x2C) { pos++; continue } // 逗号继续
            if (pos < data.size && data[pos] == 0x5D) { pos++; break } // 结束
            break                                       // 意外结束
        }
        return arr                                      // 返回
    }

    // 解析字符串：支持常见转义与 \u 四字节转 UTF-8。
    func parseString(): Json {                          // 字符串解析
        let j = Json()                                  // 新字符串节点
        j.kind = 3                                      // 类型
        if (pos < data.size && data[pos] == 0x22) { pos++ } // 跳过开头引号
        let sb = StringBuilder()                        // 缓冲
        while (pos < data.size) {                       // 扫描
            let c = data[pos]                           // 当前字节
            if (c == 0x22) { pos++; break }             // 结束引号
            if (c == 0x5C) {                            // 转义
                pos++                                   // 跳过反斜杠
                if (pos >= data.size) { break }         // 防越界
                let e = data[pos]                       // 转义字符
                if (e == 0x6E) { sb.append("\n") }      // \n
                else if (e == 0x74) { sb.append("\t") } // \t
                else if (e == 0x72) { sb.append("\r") } // \r
                else if (e == 0x62) { sb.append(String.fromUtf8([0x08])) } // \b 退格
                else if (e == 0x66) { sb.append(String.fromUtf8([0x0C])) } // \f 换页
                else if (e == 0x2F) { sb.append("/") }  // \/
                else if (e == 0x5C) { sb.append("\\") } // \\
                else if (e == 0x22) { sb.append("\"") } // \"
                else if (e == 0x75) {                   // \uXXXX
                    var code: Int64 = 0                 // 码点
                    var k: Int64 = 0                    // 四位循环
                    while (k < 4 && pos + 1 < data.size) { // 读四位
                        pos++                           // 前进
                        let h = data[pos]               // 十六进制字符
                        var d: Int64 = 0                // 数值
                        if (h >= 0x30 && h <= 0x39) { d = Int64(h - 0x30) } // 0-9
                        else if (h >= 0x41 && h <= 0x46) { d = Int64(h - 0x41 + 10) } // A-F
                        else if (h >= 0x61 && h <= 0x66) { d = Int64(h - 0x61 + 10) } // a-f
                        code = code * 16 + d            // 累加
                        k++                             // 下一位
                    }
                    sb.append(utf8OfRune(code))         // 转 UTF-8
                }
                pos++                                   // 跳过转义字符
                continue                                // 继续扫描
            }
            // 普通字节：收集连续的非转义片段
            let start = pos                             // 片段起点
            while (pos < data.size && data[pos] != 0x22 && data[pos] != 0x5C) { pos++ } // 扫描到特殊字符
            let chunk = Array<UInt8>(pos - start, repeat: 0) // 临时数组
            var i: Int64 = 0                            // 拷贝游标
            while (i < chunk.size) { chunk[i] = data[start + i]; i++ } // 逐字节拷贝
            sb.append(String.fromUtf8(chunk))           // 追加片段
        }
        j.s = sb.toString()                             // 保存结果
        return j                                        // 返回节点
    }

    // 解析数字：手写累加，避免依赖 locale。
    func parseNumber(): Json {                          // 数字解析
        let j = Json()                                  // 新节点
        j.kind = 2                                      // 数字类型
        let start = pos                                 // 起点
        var neg = false                                 // 负号
        if (pos < data.size && data[pos] == 0x2D) { neg = true; pos++ } // 负号
        var value = 0.0                                 // 整数部分
        while (pos < data.size && data[pos] >= 0x30 && data[pos] <= 0x39) { // 整数位
            value = value * 10.0 + Float64(data[pos] - 0x30) // 累加
            pos++                                       // 前进
        }
        if (pos < data.size && data[pos] == 0x2E) {     // 小数点
            pos++                                       // 跳过
            var frac = 0.1                              // 小数权重
            while (pos < data.size && data[pos] >= 0x30 && data[pos] <= 0x39) { // 小数位
                value += Float64(data[pos] - 0x30) * frac // 累加
                frac *= 0.1                             // 权重缩小
                pos++                                   // 前进
            }
        }
        if (pos < data.size && (data[pos] == 0x65 || data[pos] == 0x45)) { // 指数
            pos++                                       // 跳过 e
            var esign = 1.0                             // 指数符号
            if (pos < data.size && data[pos] == 0x2D) { esign = -1.0; pos++ } // 负指数
            else if (pos < data.size && data[pos] == 0x2B) { pos++ } // 正指数
            var e = 0.0                                 // 指数值
            while (pos < data.size && data[pos] >= 0x30 && data[pos] <= 0x39) { // 指数位
                e = e * 10.0 + Float64(data[pos] - 0x30) // 累加
                pos++                                   // 前进
            }
            value *= pow(10.0, esign * e)               // 应用指数
        }
        if (neg) { value = -value }                     // 负号
        if (pos == start) { pos++ }                     // 防止死循环
        j.num = value                                   // 保存
        return j                                        // 返回
    }
}

// 把 Unicode 码点编码成 UTF-8 字符串：JSON \u 转义要用。
public func utf8OfRune(code: Int64): String {           // 码点转 UTF-8
    if (code < 0x80) { return String.fromUtf8([UInt8(code)]) } // 单字节
    if (code < 0x800) {                                  // 双字节
        return String.fromUtf8([UInt8(0xC0 | (code >> 6)), UInt8(0x80 | (code & 0x3F))])
    }
    if (code < 0x10000) {                                // 三字节
        return String.fromUtf8([UInt8(0xE0 | (code >> 12)), UInt8(0x80 | ((code >> 6) & 0x3F)), UInt8(0x80 | (code & 0x3F))])
    }
    return String.fromUtf8([UInt8(0xF0 | (code >> 18)), UInt8(0x80 | ((code >> 12) & 0x3F)), UInt8(0x80 | ((code >> 6) & 0x3F)), UInt8(0x80 | (code & 0x3F))]) // 四字节
}

// -----------------------------------------------------------------------------
// 文件、目录、路径、日志
// -----------------------------------------------------------------------------

// 判断文件是否存在：包一层 try，避免异常打断流程。
public func fileExists(path: String): Bool {            // 文件存在性
    try { return exists(path) } catch (e: Exception) { return false } // 异常当不存在
}

// 判断目录是否存在：仓颉标准库对目录同样用 exists。
public func dirExists(path: String): Bool {             // 目录存在性
    try { return exists(path) } catch (e: Exception) { return false } // 异常当不存在
}

// 递归创建目录：失败也不抛，由后续写文件报错。
public func makeDirs(path: String): Unit {              // 创建目录
    if (path.size == 0) { return }                      // 空路径
    if (dirExists(path)) { return }                     // 已存在
    try { Directory.create(path, recursive: true) } catch (e: Exception) { } // 尽量创建
}

// 读取文本文件：失败返回空串，调用方按空处理。
public func readText(path: String): String {            // 读文本
    try {                                               // 捕获异常
        if (!fileExists(path)) { return "" }            // 不存在
        return String.fromUtf8(File.readFrom(path))     // 读取并解码
    } catch (e: Exception) { return "" }                // 失败返回空
}

// 写文本文件：自动创建父目录。
public func writeText(path: String, text: String): Bool { // 写文本
    try {                                               // 捕获异常
        let dir = dirName(path)                         // 父目录
        if (dir.size > 0) { makeDirs(dir) }             // 确保存在
        File.writeTo(path, text.toArray())              // 写入
        return true                                     // 成功
    } catch (e: Exception) { return false }             // 失败
}

// 写二进制文件：导出 PNG/JPG 时用。
public func writeBytes(path: String, data: Array<UInt8>): Bool { // 写字节
    try {                                               // 捕获异常
        let dir = dirName(path)                         // 父目录
        if (dir.size > 0) { makeDirs(dir) }             // 确保存在
        File.writeTo(path, data)                        // 写入
        return true                                     // 成功
    } catch (e: Exception) { return false }             // 失败
}

// 读二进制文件：RAW 兜底与 EXIF 解析用。
public func readBytes(path: String): Array<UInt8> {     // 读字节
    try {                                               // 捕获异常
        if (!fileExists(path)) { return Array<UInt8>(0, repeat: 0) } // 不存在
        return File.readFrom(path)                      // 读取
    } catch (e: Exception) { return Array<UInt8>(0, repeat: 0) } // 失败返回空
}

// 取文件名：最后一个反斜杠或斜杠之后的部分。
public func baseName(path: String): String {            // 文件名
    var idx: Int64 = -1                                 // 位置
    let b = path.toArray()                              // 字节
    var i: Int64 = 0                                    // 游标
    while (i < b.size) {                                // 扫描
        if (b[i] == 0x5C || b[i] == 0x2F) { idx = i }   // 分隔符
        i++                                             // 前进
    }
    if (idx < 0) { return path }                        // 没有分隔符
    return path[idx + 1..b.size]                        // 截取
}

// 取目录名：最后一个分隔符之前的部分。
public func dirName(path: String): String {             // 目录名
    var idx: Int64 = -1                                 // 位置
    let b = path.toArray()                              // 字节
    var i: Int64 = 0                                    // 游标
    while (i < b.size) {                                // 扫描
        if (b[i] == 0x5C || b[i] == 0x2F) { idx = i }   // 分隔符
        i++                                             // 前进
    }
    if (idx <= 0) { return "" }                         // 无目录
    return path[0..idx]                                 // 截取
}

// 取文件名主干：去掉最后一个点之后的扩展名。
public func stemName(path: String): String {            // 去扩展名
    let base = baseName(path)                           // 先取文件名
    let b = base.toArray()                              // 字节
    var idx: Int64 = -1                                 // 点位置
    var i: Int64 = 0                                    // 游标
    while (i < b.size) {                                // 扫描
        if (b[i] == 0x2E) { idx = i }                   // 记录点
        i++                                             // 前进
    }
    if (idx <= 0) { return base }                       // 没有扩展名
    return base[0..idx]                                 // 截取主干
}

// 取扩展名：小写、不含点。
public func extName(path: String): String {             // 扩展名
    let base = baseName(path)                           // 文件名
    let b = base.toArray()                              // 字节
    var idx: Int64 = -1                                 // 点位置
    var i: Int64 = 0                                    // 游标
    while (i < b.size) {                                // 扫描
        if (b[i] == 0x2E) { idx = i }                   // 记录点
        i++                                             // 前进
    }
    if (idx < 0 || idx + 1 >= b.size) { return "" }      // 无扩展名
    return lowerAscii(base[idx + 1..b.size])            // 转小写
}

// ASCII 转小写：扩展名比较用，避免依赖 locale。
public func lowerAscii(s: String): String {             // 小写化
    let b = s.toArray()                                 // 字节
    var i: Int64 = 0                                    // 游标
    while (i < b.size) {                                // 扫描
        if (b[i] >= 0x41 && b[i] <= 0x5A) { b[i] = UInt8(Int64(b[i]) + 32) } // 大写转小写
        i++                                             // 前进
    }
    return String.fromUtf8(b)                           // 返回
}

// 用户主目录：日志与设置都放在这里。
public func homeDir(): String {                         // 主目录
    let h = getVariable("USERPROFILE")                  // 读环境变量
    if (let Some(v) <- h) { return v }                  // 有值返回
    return "."                                          // 兜底当前目录
}

// 日志路径：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log。
public func logPath(): String {                          // 日志路径
    return homeDir() + "\\XuVisionStudio\\logs\\xu_vision.log" // 拼接
}

// 写一行日志：带本地时间，失败静默。
public func xuLog(msg: String): Unit {                   // 追加日志
    try {                                               // 捕获异常
        let path = logPath()                             // 路径
        makeDirs(dirName(path))                          // 建目录
        let now = DateTime.now()                         // 当前时间
        let line = "[" + now.toString() + "] " + msg + "\r\n" // 格式化
        let old = if (fileExists(path)) { String.fromUtf8(File.readFrom(path)) } else { "" } // 旧内容
        File.writeTo(path, (old + line).toArray())       // 追加写
    } catch (e: Exception) { }                           // 静默
}

// 取当前毫秒时间戳：渲染耗时统计用。
public func nowMs(): Int64 {                             // 毫秒时间
    return DateTime.now().toUnixTimeStamp().toMilliseconds() // 标准库换算
}

// 生成临时目录：预览图与导出中转都放这里。
public func tempDir(): String {                          // 临时目录
    var base = getTempDirectory().toString()             // 系统临时目录
    if (base.size > 0 && !base.endsWith("\\")) { base += "\\" } // 补分隔符
    return base + "XuVisionCangjie"                      // 固定子目录
}



