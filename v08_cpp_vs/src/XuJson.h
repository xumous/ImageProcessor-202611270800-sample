// -----------------------------------------------------------------------------
// XuJson.h —— 徐某手写的极简 JSON 库（无第三方依赖）
// 作者：徐某
// 说明：只需要对象/数组/字符串/数字/布尔/空值六种类型，足够保存参数、预设、
//       设置与最近文件。徐某坚持不用外部库：这样每一个字节的去向都说得清。
// 来源：徐某原创（参考 RFC 8259 的语法，不复制任何现成实现）。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include <map>                                                                 // 用有序 map 保存对象，输出大小稳定
#include <string>                                                              // 字符串
#include <vector>                                                              // 数组

namespace xu
{
    // 进入 xu 命名空间

    // JSON 值：一个类包打天下，类型由 m_type 决定。
    class Json // JSON 值
    {
    public:
        enum Type { Null, Bool, Number, String, Array, Object }; // 六种类型
        Type m_type = Null; // 默认空
        bool m_bool = false; // 布尔值
        double m_number = 0.0; // 数值
        std::string m_string; // 字符串（UTF-8）
        std::vector<Json> m_array; // 数组
        std::map<std::string, Json> m_object; // 对象

        // 构造：空 JSON。
        Json() = default; // 默认
        // 构造：布尔。
        explicit Json(bool value) : m_type(Bool), m_bool(value)
        {
        } // 布尔构造
        // 构造：数字。
        explicit Json(double value) : m_type(Number), m_number(value)
        {
        } // 数字构造
        // 构造：整数便捷重载。
        explicit Json(int value) : m_type(Number), m_number(double(value))
        {
        } // 整数构造
        // 构造：字符串。
        explicit Json(const std::string& value) : m_type(String), m_string(value)
        {
        } // 字符串构造
        // 构造：C 字符串。
        explicit Json(const char* value) : m_type(String), m_string(value ? value : "")
        {
        } // C 串构造

        // 静态：解析文本，失败时返回 Null 并写错误。
        static Json parse(const std::string& text, std::string* error = nullptr); // 解析
        // 静态：构造对象。
        static Json object(); // 空对象
        // 静态：构造数组。
        static Json array(); // 空数组

        // 序列化：pretty 为真时缩进，方便人读。
        std::string dump(bool pretty = true) const; // 转文本

        // 判定类型。
        bool isNull() const { return m_type == Null; } // 是否空
        bool isBool() const { return m_type == Bool; } // 是否布尔
        bool isNumber() const { return m_type == Number; } // 是否数字
        bool isString() const { return m_type == String; } // 是否字符串
        bool isArray() const { return m_type == Array; } // 是否数组
        bool isObject() const { return m_type == Object; } // 是否对象

        // 取值的宽松接口：类型不对就给默认值。
        bool asBool(bool fallback = false) const { return m_type == Bool ? m_bool : fallback; } // 取布尔
        double asNumber(double fallback = 0.0) const { return m_type == Number ? m_number : fallback; } // 取数字
        int asInt(int fallback = 0) const { return m_type == Number ? int(m_number) : fallback; } // 取整数
        std::string asString(const std::string& fallback = std::string()) const; // 取字符串

        // 对象访问：不存在时返回一个静态空值。
        bool has(const std::string& key) const; // 是否含键
        const Json& get(const std::string& key) const; // 取子值（只读）
        Json& set(const std::string& key, const Json& value); // 写子值
        Json& push(const Json& value); // 数组追加
        size_t size() const; // 数组/对象大小

        // 便捷数值读取。
        double getNumber(const std::string& key, double fallback = 0.0) const; // 读数字
        int getInt(const std::string& key, int fallback = 0) const; // 读整数
        bool getBool(const std::string& key, bool fallback = false) const; // 读布尔
        std::string getString(const std::string& key, const std::string& fallback = std::string()) const; // 读字符串
    };
} // namespace xu                                                              // 命名空间结束