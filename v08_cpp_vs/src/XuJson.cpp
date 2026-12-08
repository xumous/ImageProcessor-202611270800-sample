// -----------------------------------------------------------------------------
// XuJson.cpp —— 手写 JSON 解析与序列化
// 作者：徐某
// 徐某的笔记本上写着：解析器要像老式钟表，齿轮少，但每转一下都算数。
// -----------------------------------------------------------------------------
#include "XuJson.h"                                                            // 自身声明

#include <cmath>                                                               // 浮点判断
#include <cstdint>                                                             // uint32_t
#include <cstdio>                                                              // snprintf
#include <cstdlib>                                                             // strtod

namespace xu
{
    // 进入命名空间

    // 内部：把 Unicode 码点写成 UTF-8 字节。
    static void appendUtf8(std::string& out, uint32_t cp) // 追加 UTF-8
    {
        if (cp <= 0x7F) // 单字节
            out.push_back(char(cp)); // 直接写
        else if (cp <= 0x7FF) // 双字节
        {
            out.push_back(char(0xC0 | (cp >> 6))); // 首字节
            out.push_back(char(0x80 | (cp & 0x3F))); // 续字节
        }
        else if (cp <= 0xFFFF) // 三字节
        {
            out.push_back(char(0xE0 | (cp >> 12))); // 首
            out.push_back(char(0x80 | ((cp >> 6) & 0x3F))); // 续
            out.push_back(char(0x80 | (cp & 0x3F))); // 续
        }
        else // 四字节
        {
            out.push_back(char(0xF0 | (cp >> 18))); // 首
            out.push_back(char(0x80 | ((cp >> 12) & 0x3F))); // 续
            out.push_back(char(0x80 | ((cp >> 6) & 0x3F))); // 续
            out.push_back(char(0x80 | (cp & 0x3F))); // 续
        }
    }

    // 解析器：一个结构体把状态收在一起，递归下降，思路清楚得像一条直线。
    struct Parser // 解析器
    {
        const std::string& text; // 源文本
        size_t pos = 0; // 当前偏移
        std::string error; // 错误信息

        // 构造。
        explicit Parser(const std::string& source) : text(source)
        {
        } // 记录源

        // 跳过空白。
        void skip() // 跳空白
        {
            while (pos < text.size()) // 未到结尾
            {
                const char c = text[pos]; // 当前字符
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') // 是空白
                    ++pos; // 前进
                else // 非空白
                    break; // 停下
            }
        }

        // 取当前字符。
        char peek() const { return pos < text.size() ? text[pos] : '\0'; } // 当前

        // 取字符并前进。
        char take() { return pos < text.size() ? text[pos++] : '\0'; } // 取并前进

        // 失败：记录错误并返回空值。
        Json fail(const char* message) // 失败
        {
            if (error.empty()) // 只记录第一次
                error = std::string(message) + " @" + std::to_string(pos); // 带偏移
            return Json(); // 空值
        }

        // 解析一个值。
        Json value() // 解析值
        {
            skip(); // 跳空白
            const char c = peek(); // 看首字符
            if (c == '{') return objectValue(); // 对象
            if (c == '[') return arrayValue(); // 数组
            if (c == '"') return Json(stringValue()); // 字符串
            if (c == 't' || c == 'f') return boolValue(); // 布尔
            if (c == 'n') return nullValue(); // 空
            if (c == '-' || (c >= '0' && c <= '9')) return numberValue(); // 数字
            return fail("unexpected character"); // 其它
        }

        // 解析空值。
        Json nullValue() // 空值
        {
            if (text.compare(pos, 4, "null") == 0) // 匹配 null
            {
                pos += 4; // 前进
                return Json(); // 空
            }
            return fail("bad null"); // 失败
        }

        // 解析布尔。
        Json boolValue() // 布尔
        {
            if (text.compare(pos, 4, "true") == 0) // true
            {
                pos += 4; // 前进
                return Json(true); // 真
            }
            if (text.compare(pos, 5, "false") == 0) // false
            {
                pos += 5; // 前进
                return Json(false); // 假
            }
            return fail("bad boolean"); // 失败
        }

        // 解析数字：交给 strtod，边界由它把关。
        Json numberValue() // 数字
        {
            const char* begin = text.c_str() + pos; // 起点
            char* end = nullptr; // 终点
            const double v = std::strtod(begin, &end); // 转换
            if (end == begin) // 没有消费
                return fail("bad number"); // 失败
            pos += size_t(end - begin); // 前进
            return Json(v); // 返回
        }

        // 解析字符串：支持常见的转义与 \uXXXX。
        std::string stringValue() // 字符串
        {
            if (take() != '"') // 吃掉引号
                return std::string(); // 失败给空
            std::string out; // 结果
            while (pos < text.size()) // 未结束
            {
                const char c = take(); // 取字符
                if (c == '"') // 结束引号
                    return out; // 返回
                if (c != '\\') // 普通字符
                {
                    out.push_back(c); // 直接收
                    continue; // 继续
                }
                const char esc = take(); // 转义字符
                switch (esc) // 分派
                {
                case '"': out.push_back('"');
                    break; // 引号
                case '\\': out.push_back('\\');
                    break; // 反斜杠
                case '/': out.push_back('/');
                    break; // 斜杠
                case 'b': out.push_back('\b');
                    break; // 退格
                case 'f': out.push_back('\f');
                    break; // 换页
                case 'n': out.push_back('\n');
                    break; // 换行
                case 'r': out.push_back('\r');
                    break; // 回车
                case 't': out.push_back('\t');
                    break; // 制表
                case 'u': // Unicode
                    {
                        uint32_t cp = hex4(); // 读四位
                        if (cp >= 0xD800 && cp <= 0xDBFF && pos + 6 <= text.size() // 高代理
                            && text[pos] == '\\' && text[pos + 1] == 'u') // 后面跟 \u
                        {
                            pos += 2; // 跳过 \u
                            const uint32_t low = hex4(); // 读低代理
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00); // 合成
                        }
                        appendUtf8(out, cp); // 写入 UTF-8
                        break; // 结束
                    }
                default: out.push_back(esc);
                    break; // 未知转义按原样
                }
            }
            error = "unterminated string"; // 未闭合
            return out; // 返回
        }

        // 读四位十六进制。
        uint32_t hex4() // 四位十六进制
        {
            uint32_t value = 0; // 结果
            for (int i = 0; i < 4; ++i) // 四位
            {
                const char c = take(); // 取字符
                value <<= 4; // 左移
                if (c >= '0' && c <= '9') value |= uint32_t(c - '0'); // 数字
                else if (c >= 'a' && c <= 'f') value |= uint32_t(c - 'a' + 10); // 小写
                else if (c >= 'A' && c <= 'F') value |= uint32_t(c - 'A' + 10); // 大写
            }
            return value; // 返回
        }

        // 解析对象。
        Json objectValue() // 对象
        {
            take(); // 吃掉 {
            Json result = Json::object(); // 空对象
            skip(); // 跳空白
            if (peek() == '}') // 空对象
            {
                take(); // 吃掉 }
                return result; // 返回
            }
            while (pos < text.size()) // 循环
            {
                skip(); // 跳空白
                if (peek() != '"') // 键必须是字符串
                    return fail("object key expected"); // 失败
                const std::string key = stringValue(); // 读键
                skip(); // 跳空白
                if (take() != ':') // 必须有冒号
                    return fail("colon expected"); // 失败
                result.m_object[key] = value(); // 读值
                skip(); // 跳空白
                const char c = take(); // 取分隔
                if (c == '}') // 结束
                    return result; // 返回
                if (c != ',') // 必须是逗号
                    return fail("comma expected"); // 失败
            }
            return fail("unterminated object"); // 未闭合
        }

        // 解析数组。
        Json arrayValue() // 数组
        {
            take(); // 吃掉 [
            Json result = Json::array(); // 空数组
            skip(); // 跳空白
            if (peek() == ']') // 空数组
            {
                take(); // 吃掉 ]
                return result; // 返回
            }
            while (pos < text.size()) // 循环
            {
                result.m_array.push_back(value()); // 读元素
                skip(); // 跳空白
                const char c = take(); // 分隔
                if (c == ']') // 结束
                    return result; // 返回
                if (c != ',') // 必须逗号
                    return fail("comma expected"); // 失败
            }
            return fail("unterminated array"); // 未闭合
        }
    };

    // 解析入口。
    Json Json::parse(const std::string& text, std::string* error) // 解析
    {
        Parser parser(text); // 构造解析器
        Json value = parser.value(); // 解析值
        if (!parser.error.empty()) // 有错误
        {
            if (error) // 需要错误信息
                *error = parser.error; // 写出
            return Json(); // 返回空
        }
        return value; // 返回结果
    }

    // 空对象。
    Json Json::object() // 对象
    {
        Json j; // 值
        j.m_type = Object; // 类型
        return j; // 返回
    }

    // 空数组。
    Json Json::array() // 数组
    {
        Json j; // 值
        j.m_type = Array; // 类型
        return j; // 返回
    }

    // 取字符串。
    std::string Json::asString(const std::string& fallback) const // 取字符串
    {
        return m_type == String ? m_string : fallback; // 类型正确才给
    }

    // 是否含键。
    bool Json::has(const std::string& key) const // 是否含键
    {
        return m_type == Object && m_object.find(key) != m_object.end(); // 查找
    }

    // 取子值。
    const Json& Json::get(const std::string& key) const // 取子值
    {
        static const Json empty; // 静态空值
        if (m_type != Object) // 不是对象
            return empty; // 返回空
        const auto it = m_object.find(key); // 查找
        return it == m_object.end() ? empty : it->second; // 返回
    }

    // 写子值。
    Json& Json::set(const std::string& key, const Json& value) // 写子值
    {
        if (m_type != Object) // 不是对象
        {
            m_type = Object; // 转为对象
            m_object.clear(); // 清空
        }
        m_object[key] = value; // 赋值
        return *this; // 返回自身
    }

    // 数组追加。
    Json& Json::push(const Json& value) // 追加
    {
        if (m_type != Array) // 不是数组
        {
            m_type = Array; // 转数组
            m_array.clear(); // 清空
        }
        m_array.push_back(value); // 追加
        return *this; // 返回
    }

    // 大小。
    size_t Json::size() const // 大小
    {
        if (m_type == Array) return m_array.size(); // 数组
        if (m_type == Object) return m_object.size(); // 对象
        return 0; // 其它为 0
    }

    // 读数字。
    double Json::getNumber(const std::string& key, double fallback) const // 读数字
    {
        return get(key).asNumber(fallback); // 转数字
    }

    // 读整数。
    int Json::getInt(const std::string& key, int fallback) const // 读整数
    {
        return get(key).asInt(fallback); // 转整数
    }

    // 读布尔。
    bool Json::getBool(const std::string& key, bool fallback) const // 读布尔
    {
        return get(key).asBool(fallback); // 转布尔
    }

    // 读字符串。
    std::string Json::getString(const std::string& key, const std::string& fallback) const // 读字符串
    {
        return get(key).asString(fallback); // 转字符串
    }

    // 内部：转义字符串。
    static std::string escapeText(const std::string& text) // 转义
    {
        std::string out; // 结果
        out.reserve(text.size() + 8); // 预留
        for (unsigned char c : text) // 遍历字节
        {
            switch (c) // 分派
            {
            case '"': out += "\\\"";
                break; // 引号
            case '\\': out += "\\\\";
                break; // 反斜杠
            case '\b': out += "\\b";
                break; // 退格
            case '\f': out += "\\f";
                break; // 换页
            case '\n': out += "\\n";
                break; // 换行
            case '\r': out += "\\r";
                break; // 回车
            case '\t': out += "\\t";
                break; // 制表
            default: // 其它
                if (c < 0x20) // 控制字符
                {
                    char buf[8]; // 缓冲
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c); // 写成 \u
                    out += buf; // 追加
                }
                else // 普通字节
                    out.push_back(char(c)); // 原样
                break; // 结束
            }
        }
        return out; // 返回
    }

    // 内部：数字格式化。
    static std::string numberText(double value) // 数字文本
    {
        if (!std::isfinite(value)) // 非有限
            return "0"; // 输出 0
        if (std::fabs(value - std::round(value)) < 1e-9 && std::fabs(value) < 1e15) // 整数
            return std::to_string(long long(std::llround(value))); // 整数形式
        char buf[64]; // 缓冲
        std::snprintf(buf, sizeof(buf), "%.10g", value); // 十位有效数字
        return std::string(buf); // 返回
    }

    // 内部：递归输出。
    static void dumpValue(const Json& value, std::string& out, bool pretty, int indent) // 输出
    {
        switch (value.m_type) // 分派
        {
        case Json::Null: out += "null";
            break; // 空
        case Json::Bool: out += value.m_bool ? "true" : "false";
            break; // 布尔
        case Json::Number: out += numberText(value.m_number);
            break; // 数字
        case Json::String: out += "\"" + escapeText(value.m_string) + "\"";
            break; // 字符串
        case Json::Array: // 数组
            {
                out.push_back('['); // 开头
                if (pretty && !value.m_array.empty()) out.push_back('\n'); // 换行
                for (size_t i = 0; i < value.m_array.size(); ++i) // 遍历
                {
                    if (pretty) out.append(size_t(indent + 2), ' '); // 缩进
                    dumpValue(value.m_array[i], out, pretty, indent + 2); // 递归
                    if (i + 1 < value.m_array.size()) out.push_back(','); // 逗号
                    if (pretty) out.push_back('\n'); // 换行
                }
                if (pretty && !value.m_array.empty()) out.append(size_t(indent), ' '); // 收尾缩进
                out.push_back(']'); // 结尾
                break; // 结束
            }
        case Json::Object: // 对象
            {
                out.push_back('{'); // 开头
                if (pretty && !value.m_object.empty()) out.push_back('\n'); // 换行
                size_t index = 0; // 序号
                for (const auto& pair : value.m_object) // 遍历
                {
                    if (pretty) out.append(size_t(indent + 2), ' '); // 缩进
                    out += "\"" + escapeText(pair.first) + "\":"; // 键
                    if (pretty) out.push_back(' '); // 空格
                    dumpValue(pair.second, out, pretty, indent + 2); // 值
                    if (++index < value.m_object.size()) out.push_back(','); // 逗号
                    if (pretty) out.push_back('\n'); // 换行
                }
                if (pretty && !value.m_object.empty()) out.append(size_t(indent), ' '); // 收尾缩进
                out.push_back('}'); // 结尾
                break; // 结束
            }
        }
    }

    // 序列化。
    std::string Json::dump(bool pretty) const // 转文本
    {
        std::string out; // 结果
        dumpValue(*this, out, pretty, 0); // 递归
        return out; // 返回
    }
} // namespace xu                                                              // 命名空间结束