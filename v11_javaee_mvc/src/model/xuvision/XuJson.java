package xuvision.model; // 徐某把全部类都放在 xuvision 包里，像把暗房里的药水按编号排好，伸手就能拿到

import java.util.ArrayList;      // 徐某需要有序列表来描述曲线点数组，ArrayList 最顺手
import java.util.LinkedHashMap;  // 参数表要按写入顺序输出，LinkedHashMap 保住顺序不散
import java.util.List;           // 对外只暴露 List 接口，内部实现随时可换
import java.util.Map;            // 对外的对象接口，读写都用 Map 说话

/**
 * XuJson —— 手写的极简 JSON 解析与输出器（作者：徐某）。
 * 徐某不想为了存几个预设就拖进第三方库，于是点着台灯把解析器一行行写出来：
 * 解析结果统一用 LinkedHashMap / ArrayList / String / Long / Double / Boolean / null 表示，
 * 写出时再按缩进排版。规矩小，但读写预设、设置、参数表已经足够。
 */
public final class XuJson { // final 工具类，徐某不让它被继承，免得半路冒出个叛逆子类

    /**
     * 私有构造：纯静态工具，禁止 new，徐某连门都不留。
     */
    private XuJson() {
    }

    /**
     * 解析入口：把整段文本变成对象树；失败抛出 IllegalArgumentException，让调用方决定怎么提示。
     */
    public static Object parse(String text) { // 徐某把复杂度全关在这个方法里
        if (text == null) { // 空文本没有可解析的东西
            throw new IllegalArgumentException("JSON 文本为空"); // 明确告诉上层
        }
        Parser p = new Parser(text); // 新建一个带游标的解析器
        p.skipWs();                  // 先吃掉开头的空白与换行
        Object v = p.value();        // 解析第一个完整值
        p.skipWs();                  // 值后面可能还有空白
        if (!p.end()) {              // 若还有多余字符，说明文件被写坏了
            throw new IllegalArgumentException("JSON 结尾存在多余内容，位置 " + p.pos); // 带上位置方便排查
        }
        return v; // 交回对象树
    }

    /**
     * 写出入口：pretty=true 时按两格缩进排版，方便人手改预设。
     */
    public static String write(Object value, boolean pretty) { // 徐某希望导出的 JSON 看起来像正经文档
        StringBuilder sb = new StringBuilder(); // 逐段拼字符串，避免频繁建对象
        writeValue(sb, value, pretty, 0);        // 递归写值
        sb.append('\n');                         // 文件末尾补一个换行，编辑器看着舒服
        return sb.toString();                    // 返回全文
    }

    /**
     * 内部：递归写出任意值。
     */
    @SuppressWarnings("unchecked") // 徐某这里靠运行时形状判断，编译器只能先别唠叨
    private static void writeValue(StringBuilder sb, Object v, boolean pretty, int depth) { // depth 控制缩进
        if (v == null) {                 // 空值
            sb.append("null");           // 直接写 null
        } else if (v instanceof String) { // 字符串
            writeString(sb, (String) v);  // 转义后写出
        } else if (v instanceof Boolean) { // 布尔
            sb.append(v.toString());       // true / false
        } else if (v instanceof Number) {  // 数字
            sb.append(numberToString((Number) v)); // 走数字格式化
        } else if (v instanceof Map) {     // 对象
            Map<String, Object> map = (Map<String, Object>) v; // 断言成有序映射
            if (map.isEmpty()) {           // 空对象
                sb.append("{}");          // 写成一对花括号
                return;                   // 结束
            }
            sb.append('{');               // 左花括号
            boolean first = true;         // 第一个成员前不写逗号
            for (Map.Entry<String, Object> e : map.entrySet()) { // 按插入顺序遍历
                if (!first) {             // 不是第一个
                    sb.append(',');       // 补逗号
                }
                first = false;            // 之后都算非首个
                if (pretty) {             // 美化模式
                    sb.append('\n');      // 换行
                    indent(sb, depth + 1); // 缩进一层
                }
                writeString(sb, e.getKey()); // 写键
                sb.append(pretty ? ": " : ":"); // 冒号，美化时留空格
                writeValue(sb, e.getValue(), pretty, depth + 1); // 递归写值
            }
            if (pretty) {                 // 美化模式
                sb.append('\n');          // 收尾换行
                indent(sb, depth);        // 回退缩进
            }
            sb.append('}');               // 右花括号
        } else if (v instanceof List) {   // 数组
            List<Object> list = (List<Object>) v; // 断言成列表
            if (list.isEmpty()) {          // 空数组
                sb.append("[]");          // 写成一对中括号
                return;                   // 结束
            }
            sb.append('[');               // 左中括号
            boolean first = true;         // 第一个元素前不写逗号
            for (Object item : list) {    // 顺序遍历
                if (!first) {             // 非首个
                    sb.append(',');       // 补逗号
                }
                first = false;            // 标记已写
                if (pretty) {             // 美化模式
                    sb.append('\n');      // 换行
                    indent(sb, depth + 1); // 缩进
                }
                writeValue(sb, item, pretty, depth + 1); // 递归写元素
            }
            if (pretty) {                 // 美化模式
                sb.append('\n');          // 收尾换行
                indent(sb, depth);        // 回退缩进
            }
            sb.append(']');               // 右中括号
        } else {                          // 其它类型一律转字符串
            writeString(sb, v.toString()); // 兜底写成字符串
        }
    }

    /**
     * 内部：按层写两个空格。
     */
    private static void indent(StringBuilder sb, int depth) { // 徐某偏爱两格缩进
        for (int i = 0; i < depth; i++) { // 一层两个空格
            sb.append("  ");             // 追加空格
        }
    }

    /**
     * 内部：数字输出；整数值不带小数点。
     */
    private static String numberToString(Number n) { // 避免 6500 被写成 6500.0
        if (n instanceof Double || n instanceof Float) { // 浮点
            double d = n.doubleValue();                   // 取出双精度
            if (Double.isNaN(d) || Double.isInfinite(d)) { // 非法浮点
                return "0";                                // 写成 0 防止 JSON 损坏
            }
            if (d == Math.rint(d) && Math.abs(d) < 1e15) { // 刚好是整数
                return Long.toString((long) d);            // 去掉多余小数
            }
            return Double.toString(d);                     // 否则保留小数
        }
        return n.toString();                               // 整数直接输出
    }

    /**
     * 内部：字符串转义。
     */
    private static void writeString(StringBuilder sb, String s) { // 徐某按 JSON 标准逐字符检查
        sb.append('"');                                         // 左引号
        for (int i = 0; i < s.length(); i++) {                  // 遍历字符
            char c = s.charAt(i);                               // 当前字符
            switch (c) {                                        // 分类处理
                case '"':
                    sb.append("\\\"");
                    break;             // 双引号
                case '\\':
                    sb.append("\\\\");
                    break;            // 反斜杠
                case '\n':
                    sb.append("\\n");
                    break;             // 换行
                case '\r':
                    sb.append("\\r");
                    break;             // 回车
                case '\t':
                    sb.append("\\t");
                    break;             // 制表
                case '\b':
                    sb.append("\\b");
                    break;             // 退格
                case '\f':
                    sb.append("\\f");
                    break;             // 换页
                default:                                         // 普通字符
                    if (c < 0x20) {                              // 控制字符必须转义
                        sb.append(String.format("\\u%04x", (int) c)); // 写成四位十六进制
                    } else {                                     // 可见字符
                        sb.append(c);                            // 原样写出
                    }
            }
        }
        sb.append('"');                                          // 右引号
    }

    /**
     * 内部解析器：持有一个字符串与游标，像翻书一样往前读。
     */
    private static final class Parser { // 徐某把它藏成私有静态内部类
        private final String s;         // 原文
        private int pos;                // 当前游标

        Parser(String text) {           // 构造
            this.s = text;              // 保存原文
            this.pos = 0;               // 从头开始
        }

        boolean end() {                 // 是否读完
            return pos >= s.length();   // 游标越界即结束
        }

        void skipWs() {                 // 跳过空白
            while (pos < s.length()) {  // 只要还没到头
                char c = s.charAt(pos); // 看当前字符
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { // 四种空白
                    pos++;              // 跳过
                } else {                // 非空白
                    break;              // 停下
                }
            }
        }

        Object value() {                // 解析一个值
            skipWs();                   // 先清空白
            if (end()) {                // 没了
                throw err("意外结束");   // 报错
            }
            char c = s.charAt(pos);     // 看首字符
            switch (c) {                // 按首字符分派
                case '{':
                    return object();      // 对象
                case '[':
                    return array();       // 数组
                case '"':
                    return string();      // 字符串
                case 't':
                    return literal("true", Boolean.TRUE);  // true
                case 'f':
                    return literal("false", Boolean.FALSE); // false
                case 'n':
                    return literal("null", null);           // null
                default:
                    return number();                          // 数字（含负号）
            }
        }

        Map<String, Object> object() {  // 解析对象
            Map<String, Object> map = new LinkedHashMap<>(); // 保序映射
            pos++;                       // 跳过 '{'
            skipWs();                    // 清空白
            if (peek() == '}') {         // 空对象
                pos++;                   // 跳过 '}'
                return map;              // 返回
            }
            while (true) {               // 循环读成员
                skipWs();                // 清空白
                if (peek() != '"') {     // 键必须是字符串
                    throw err("对象键必须是字符串"); // 报错
                }
                String key = string();   // 读键
                skipWs();                // 清空白
                if (peek() != ':') {     // 键值之间必须有冒号
                    throw err("缺少冒号"); // 报错
                }
                pos++;                   // 跳过冒号
                Object v = value();      // 读值
                map.put(key, v);         // 存入
                skipWs();                // 清空白
                char c = peek();         // 看下一个分隔符
                if (c == ',') {          // 还有成员
                    pos++;               // 跳过逗号
                } else if (c == '}') {   // 对象结束
                    pos++;               // 跳过右括号
                    return map;          // 返回
                } else {                 // 语法错误
                    throw err("对象缺少逗号或右括号"); // 报错
                }
            }
        }

        List<Object> array() {           // 解析数组
            List<Object> list = new ArrayList<>(); // 结果列表
            pos++;                       // 跳过 '['
            skipWs();                    // 清空白
            if (peek() == ']') {         // 空数组
                pos++;                   // 跳过 ']'
                return list;             // 返回
            }
            while (true) {               // 循环读元素
                Object v = value();      // 读一个值
                list.add(v);             // 加入
                skipWs();                // 清空白
                char c = peek();         // 看分隔符
                if (c == ',') {          // 还有元素
                    pos++;               // 跳过逗号
                } else if (c == ']') {   // 数组结束
                    pos++;               // 跳过右括号
                    return list;         // 返回
                } else {                 // 语法错误
                    throw err("数组缺少逗号或右括号"); // 报错
                }
            }
        }

        String string() {                // 解析字符串
            pos++;                       // 跳过左引号
            StringBuilder sb = new StringBuilder(); // 收集字符
            while (pos < s.length()) {   // 逐字符读
                char c = s.charAt(pos++); // 取并前进
                if (c == '"') {          // 右引号
                    return sb.toString(); // 完成
                }
                if (c == '\\') {         // 转义
                    if (pos >= s.length()) { // 尾巴不完整
                        throw err("字符串转义不完整"); // 报错
                    }
                    char e = s.charAt(pos++); // 转义符
                    switch (e) {              // 分类
                        case '"':
                            sb.append('"');
                            break;  // 引号
                        case '\\':
                            sb.append('\\');
                            break; // 反斜杠
                        case '/':
                            sb.append('/');
                            break;   // 斜杠
                        case 'b':
                            sb.append('\b');
                            break;  // 退格
                        case 'f':
                            sb.append('\f');
                            break;  // 换页
                        case 'n':
                            sb.append('\n');
                            break;  // 换行
                        case 'r':
                            sb.append('\r');
                            break;  // 回车
                        case 't':
                            sb.append('\t');
                            break;  // 制表
                        case 'u':                         // Unicode
                            if (pos + 4 > s.length()) {   // 长度不够
                                throw err("Unicode 转义不完整"); // 报错
                            }
                            String hex = s.substring(pos, pos + 4); // 四位十六进制
                            pos += 4;                     // 前进四位
                            sb.append((char) Integer.parseInt(hex, 16)); // 还原字符
                            break;                        // 完成
                        default:
                            throw err("未知转义 \\" + e); // 报错
                    }
                } else {                 // 普通字符
                    sb.append(c);        // 收入
                }
            }
            throw err("字符串没有结束引号"); // 没遇到右引号
        }

        Object number() {                // 解析数字
            int start = pos;             // 记起点
            if (peek() == '-') {         // 负号
                pos++;                   // 前进
            }
            while (pos < s.length()) {   // 整数部分
                char c = s.charAt(pos);  // 当前字符
                if (c >= '0' && c <= '9') { // 数字
                    pos++;               // 前进
                } else {                 // 非数字
                    break;               // 停
                }
            }
            boolean isFloat = false;     // 是否带小数
            if (!end() && s.charAt(pos) == '.') { // 小数点
                isFloat = true;          // 标记浮点
                pos++;                   // 跳过
                while (!end() && Character.isDigit(s.charAt(pos))) { // 小数位
                    pos++;               // 前进
                }
            }
            if (!end() && (s.charAt(pos) == 'e' || s.charAt(pos) == 'E')) { // 指数
                isFloat = true;          // 标记浮点
                pos++;                   // 跳过 e
                if (!end() && (s.charAt(pos) == '+' || s.charAt(pos) == '-')) { // 指数符号
                    pos++;               // 跳过
                }
                while (!end() && Character.isDigit(s.charAt(pos))) { // 指数数字
                    pos++;               // 前进
                }
            }
            String token = s.substring(start, pos); // 截出数字串
            if (token.isEmpty() || token.equals("-")) { // 不是数字
                throw err("非法数字"); // 报错
            }
            try {
                if (isFloat) {           // 浮点
                    return Double.parseDouble(token); // 解析成 Double
                }
                return Long.parseLong(token); // 整数解析成 Long
            } catch (NumberFormatException ex) { // 溢出等
                return Double.parseDouble(token); // 退回 Double
            }
        }

        Object literal(String word, Object result) { // 解析字面量
            if (!s.startsWith(word, pos)) {          // 不匹配
                throw err("非法字面量");              // 报错
            }
            pos += word.length();                    // 跳过
            return result;                           // 返回值
        }

        char peek() {                    // 看当前字符
            return pos < s.length() ? s.charAt(pos) : '\0'; // 越界给 0
        }

        IllegalArgumentException err(String msg) { // 统一报错
            return new IllegalArgumentException(msg + "，位置 " + pos); // 附带位置
        }
    }
}
