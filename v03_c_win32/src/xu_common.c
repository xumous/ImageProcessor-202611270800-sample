/* =============================================================================
 * xu_common.c —— 公共层实现：字符串、UTF-8、JSON、路径、INI、日志
 * 作者：徐某
 * 徐某写这一份时定了个规矩：绝不引入第三方库。JSON 解析器虽然迷你，但对象、
 * 数组、字符串转义、\uXXXX（含代理对）都认真处理，因为预设文件可能来自别的
 * 版本，格式必须完全兼容。INI 直接用系统 API，日志失败也绝不让程序崩。
 * ========================================================================== */
#include "xu_common.h"

/* -----------------------------------------------------------------------------
 * 可变长字符串
 * -------------------------------------------------------------------------- */

/* 初始化：先给 256 字节，绝大多数短消息一次就够。 */
void xu_str_init(XuStr* s)
{
    s->cap = 256; /* 初始容量 */
    s->len = 0; /* 当前长度 */
    s->data = (char*)malloc(s->cap); /* 分配 */
    if (s->data) s->data[0] = 0; /* 空串 */
}

/* 释放：把指针清成 NULL，避免误用。 */
void xu_str_free(XuStr* s)
{
    if (s->data) free(s->data); /* 释放堆内存 */
    s->data = NULL;
    s->len = 0;
    s->cap = 0; /* 归零 */
}

/* 清空：保留容量，适合循环里反复写。 */
void xu_str_clear(XuStr* s)
{
    s->len = 0; /* 长度归零 */
    if (s->data) s->data[0] = 0; /* 首字节置 0 */
}

/* 确保还能追加 need 字节（含结尾 0）。 */
static void xu_str_reserve(XuStr* s, size_t need)
{
    if (s->len + need + 1 <= s->cap) return; /* 够用直接返回 */
    size_t cap = s->cap ? s->cap : 256; /* 初始容量 */
    while (cap < s->len + need + 1) cap *= 2; /* 成倍增长，均摊 O(1) */
    char* p = (char*)realloc(s->data, cap); /* 扩容 */
    if (!p) return; /* 分配失败就放弃追加 */
    s->data = p;
    s->cap = cap; /* 更新指针与容量 */
}

/* 追加 UTF-8 文本。 */
void xu_str_append(XuStr* s, const char* text)
{
    if (!text) return; /* 空指针保护 */
    size_t n = strlen(text); /* 计算长度 */
    xu_str_reserve(s, n); /* 保证容量 */
    if (!s->data) return; /* 仍然失败 */
    memcpy(s->data + s->len, text, n); /* 拷贝 */
    s->len += n;
    s->data[s->len] = 0; /* 更新长度并收尾 */
}

/* 追加格式化文本：先试栈上缓冲，不够再堆分配。 */
void xu_str_appendf(XuStr* s, const char* fmt, ...)
{
    char stack[1024]; /* 常用大小 */
    va_list ap;
    va_start(ap, fmt); /* 开始取参 */
    int n = vsnprintf(stack, sizeof(stack), fmt, ap); /* 先写栈 */
    va_end(ap); /* 结束 */
    if (n < 0) return; /* 格式化失败 */
    if ((size_t)n < sizeof(stack))
    {
        /* 栈够用 */
        xu_str_append(s, stack); /* 直接追加 */
        return; /* 完成 */
    }
    char* heap = (char*)malloc((size_t)n + 1); /* 堆缓冲 */
    if (!heap) return; /* 失败 */
    va_start(ap, fmt); /* 再来一次 */
    vsnprintf(heap, (size_t)n + 1, fmt, ap); /* 写满 */
    va_end(ap);
    xu_str_append(s, heap); /* 追加 */
    free(heap); /* 释放临时 */
}

/* 追加 JSON 字符串内容：负责转义引号、反斜杠和控制字符。 */
void xu_str_append_escaped(XuStr* s, const wchar_t* text)
{
    if (!text) return; /* 空串 */
    for (const wchar_t* p = text; *p; ++p)
    {
        /* 逐字符 */
        switch (*p)
        {
        case L'\"': xu_str_append(s, "\\\"");
            break; /* 转义双引号 */
        case L'\\': xu_str_append(s, "\\\\");
            break; /* 转义反斜杠 */
        case L'\n': xu_str_append(s, "\\n");
            break; /* 换行 */
        case L'\r': xu_str_append(s, "\\r");
            break; /* 回车 */
        case L'\t': xu_str_append(s, "\\t");
            break; /* 制表 */
        default:
            if (*p < 32)
            {
                /* 其它控制字符 */
                xu_str_appendf(s, "\\u%04x", (unsigned)*p); /* 用 \u 形式 */
            }
            else
            {
                /* 普通字符 */
                char utf8[8];
                int n = WideCharToMultiByte(CP_UTF8, 0, p, 1, utf8, sizeof(utf8), NULL, NULL); /* 转 UTF-8 */
                if (n > 0)
                {
                    utf8[n] = 0;
                    xu_str_append(s, utf8);
                } /* 追加一个字符 */
            }
            break;
        }
    }
}

/* -----------------------------------------------------------------------------
 * UTF-8 与宽字符
 * -------------------------------------------------------------------------- */

/* 宽转 UTF-8：返回 malloc 串，调用者负责 free。 */
char* xu_wide_to_utf8(const wchar_t* text)
{
    if (!text) text = L""; /* 空指针当空串 */
    int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL); /* 先算长度 */
    if (n <= 0) n = 1; /* 至少一个结尾 0 */
    char* out = (char*)malloc((size_t)n); /* 分配 */
    if (!out) return NULL; /* 失败 */
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out, n, NULL, NULL); /* 真正转换 */
    return out; /* 返回 */
}

/* UTF-8 转宽字符：返回 malloc 串。 */
wchar_t* xu_utf8_to_wide(const char* text)
{
    if (!text) text = ""; /* 空指针当空串 */
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0); /* 先算长度 */
    if (n <= 0) n = 1; /* 至少一个结尾 0 */
    wchar_t* out = (wchar_t*)malloc((size_t)n * sizeof(wchar_t)); /* 分配 */
    if (!out) return NULL; /* 失败 */
    MultiByteToWideChar(CP_UTF8, 0, text, -1, out, n); /* 真正转换 */
    return out; /* 返回 */
}

/* 安全宽串复制：手写，避免 strsafe 依赖，也保证一定补 0。 */
void xu_wide_copy(wchar_t* dst, size_t cap, const wchar_t* src)
{
    if (!dst || cap == 0) return; /* 参数保护 */
    if (!src)
    {
        dst[0] = 0;
        return;
    } /* 源为空 */
    size_t i = 0; /* 下标 */
    while (i + 1 < cap && src[i])
    {
        dst[i] = src[i];
        ++i;
    } /* 逐字符复制 */
    dst[i] = 0; /* 结尾 0 */
}

/* -----------------------------------------------------------------------------
 * 迷你 JSON 解析器
 * -------------------------------------------------------------------------- */

/* 解析游标结构：保存原始文本与当前位置。 */
typedef struct
{
    const char* text; /* 原始 UTF-8 */
    size_t length; /* 总长度 */
    size_t pos; /* 当前位置 */
    int failed; /* 失败标记 */
} XuJsonParser;

/* 创建空节点：所有字段清零。 */
static XuJson* xu_json_new(XuJsonType type)
{
    XuJson* n = (XuJson*)calloc(1, sizeof(XuJson)); /* 清零分配 */
    if (n) n->type = type; /* 设置类型 */
    return n; /* 返回 */
}

/* 跳过空白字符（空格、制表、换行、回车）。 */
static void xu_json_skip_ws(XuJsonParser* p)
{
    while (p->pos < p->length)
    {
        /* 未到结尾 */
        char c = p->text[p->pos]; /* 当前字符 */
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') p->pos++; /* 跳过 */
        else break; /* 其它字符停 */
    }
}

/* 读取一个 JSON 字符串（已确认当前是引号），返回宽串。 */
static wchar_t* xu_json_read_string(XuJsonParser* p)
{
    if (p->pos >= p->length || p->text[p->pos] != '"')
    {
        p->failed = 1;
        return NULL;
    } /* 必须以引号开始 */
    p->pos++; /* 跳过开始引号 */
    XuStr utf8;
    xu_str_init(&utf8); /* 收集 UTF-8 字符 */
    while (p->pos < p->length)
    {
        /* 循环到结束引号 */
        unsigned char c = (unsigned char)p->text[p->pos++]; /* 取一个字节 */
        if (c == '"')
        {
            /* 结束引号 */
            wchar_t* out = xu_utf8_to_wide(utf8.data ? utf8.data : ""); /* 转宽 */
            xu_str_free(&utf8); /* 释放临时 */
            return out; /* 返回 */
        }
        if (c == '\\')
        {
            /* 转义序列 */
            if (p->pos >= p->length) break; /* 意外结尾 */
            char e = p->text[p->pos++]; /* 转义字符 */
            switch (e)
            {
            case '"': xu_str_append(&utf8, "\"");
                break; /* 引号 */
            case '\\': xu_str_append(&utf8, "\\");
                break; /* 反斜杠 */
            case '/': xu_str_append(&utf8, "/");
                break; /* 斜杠 */
            case 'b': xu_str_append(&utf8, "\b");
                break; /* 退格 */
            case 'f': xu_str_append(&utf8, "\f");
                break; /* 换页 */
            case 'n': xu_str_append(&utf8, "\n");
                break; /* 换行 */
            case 'r': xu_str_append(&utf8, "\r");
                break; /* 回车 */
            case 't': xu_str_append(&utf8, "\t");
                break; /* 制表 */
            case 'u':
                {
                    /* \uXXXX */
                    if (p->pos + 4 > p->length)
                    {
                        p->failed = 1;
                        break;
                    } /* 长度不足 */
                    unsigned code = 0; /* 码位 */
                    for (int i = 0; i < 4; ++i)
                    {
                        /* 四位十六进制 */
                        char h = p->text[p->pos++]; /* 一位 */
                        code <<= 4; /* 左移 */
                        if (h >= '0' && h <= '9') code |= (unsigned)(h - '0'); /* 数字 */
                        else if (h >= 'a' && h <= 'f') code |= (unsigned)(h - 'a' + 10); /* 小写 */
                        else if (h >= 'A' && h <= 'F') code |= (unsigned)(h - 'A' + 10); /* 大写 */
                        else
                        {
                            p->failed = 1;
                            break;
                        } /* 非法 */
                    }
                    if (code >= 0xD800 && code <= 0xDBFF && p->pos + 6 <= p->length && p->text[p->pos] == '\\' && p->
                        text[p->pos + 1] == 'u')
                    {
                        /* 代理对高半区 */
                        p->pos += 2; /* 跳过 \u */
                        unsigned low = 0; /* 低半区 */
                        for (int i = 0; i < 4; ++i)
                        {
                            /* 解析低半区 */
                            char h = p->text[p->pos++]; /* 一位 */
                            low <<= 4; /* 左移 */
                            if (h >= '0' && h <= '9') low |= (unsigned)(h - '0'); /* 数字 */
                            else if (h >= 'a' && h <= 'f') low |= (unsigned)(h - 'a' + 10); /* 小写 */
                            else if (h >= 'A' && h <= 'F') low |= (unsigned)(h - 'A' + 10); /* 大写 */
                            else
                            {
                                p->failed = 1;
                                break;
                            } /* 非法 */
                        }
                        if (low >= 0xDC00 && low <= 0xDFFF) code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                        /* 合成码位 */
                    }
                    wchar_t wbuf[3] = {0, 0, 0}; /* 宽字符缓冲 */
                    if (code <= 0xFFFF) { wbuf[0] = (wchar_t)code; } /* BMP 直接放 */
                    else
                    {
                        /* 需要两个 wchar_t */
                        unsigned v = code - 0x10000; /* 减去基数 */
                        wbuf[0] = (wchar_t)(0xD800 + (v >> 10)); /* 高半区 */
                        wbuf[1] = (wchar_t)(0xDC00 + (v & 0x3FF)); /* 低半区 */
                    }
                    char tmp[8];
                    int n = WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, tmp, sizeof(tmp), NULL, NULL); /* 转 UTF-8 */
                    if (n > 1)
                    {
                        tmp[n - 1] = 0;
                        xu_str_append(&utf8, tmp);
                    } /* 追加（去掉结尾 0） */
                    break;
                }
            default: p->failed = 1;
                break; /* 未知转义 */
            }
        }
        else
        {
            /* 普通字节 */
            char one[2] = {(char)c, 0}; /* 单字节串 */
            xu_str_append(&utf8, one); /* 追加 */
        }
    }
    p->failed = 1; /* 没遇到结束引号 */
    xu_str_free(&utf8); /* 释放 */
    return NULL; /* 失败 */
}

/* 前向声明：解析值会递归调用自身。 */
static XuJson* xu_json_parse_value(XuJsonParser* p);

/* 解析数字：直接复制到缓冲后用 strtod。 */
static XuJson* xu_json_parse_number(XuJsonParser* p)
{
    size_t start = p->pos; /* 起点 */
    while (p->pos < p->length)
    {
        /* 扫描数字字符 */
        char c = p->text[p->pos]; /* 当前 */
        if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') p->pos++; /* 合法则前进 */
        else break; /* 其它停 */
    }
    if (p->pos == start)
    {
        p->failed = 1;
        return NULL;
    } /* 没有数字 */
    char buf[128];
    size_t n = p->pos - start;
    if (n >= sizeof(buf)) n = sizeof(buf) - 1; /* 复制上限 */
    memcpy(buf, p->text + start, n);
    buf[n] = 0; /* 复制并收尾 */
    XuJson* node = xu_json_new(XU_JSON_NUMBER); /* 新节点 */
    if (!node)
    {
        p->failed = 1;
        return NULL;
    } /* 分配失败 */
    node->number = strtod(buf, NULL); /* 转浮点 */
    return node; /* 返回 */
}

/* 解析对象：{ "key": value, ... }。 */
static XuJson* xu_json_parse_object(XuJsonParser* p)
{
    XuJson* obj = xu_json_new(XU_JSON_OBJECT); /* 新对象 */
    if (!obj)
    {
        p->failed = 1;
        return NULL;
    } /* 分配失败 */
    p->pos++; /* 跳过 '{' */
    xu_json_skip_ws(p); /* 跳过空白 */
    if (p->pos < p->length && p->text[p->pos] == '}')
    {
        p->pos++;
        return obj;
    } /* 空对象 */
    while (p->pos < p->length)
    {
        /* 循环成员 */
        xu_json_skip_ws(p); /* 跳过空白 */
        wchar_t* key = xu_json_read_string(p); /* 读键 */
        if (!key)
        {
            p->failed = 1;
            break;
        } /* 失败 */
        xu_json_skip_ws(p); /* 跳过空白 */
        if (p->pos >= p->length || p->text[p->pos] != ':')
        {
            free(key);
            p->failed = 1;
            break;
        } /* 必须冒号 */
        p->pos++; /* 跳过冒号 */
        XuJson* value = xu_json_parse_value(p); /* 递归解析值 */
        if (!value)
        {
            free(key);
            p->failed = 1;
            break;
        } /* 值失败 */
        if (obj->count >= obj->capacity)
        {
            /* 需要扩容 */
            int cap = obj->capacity ? obj->capacity * 2 : 8; /* 新容量 */
            XuJson** ni = (XuJson**)realloc(obj->items, sizeof(XuJson*) * (size_t)cap); /* 值数组 */
            wchar_t** nk = (wchar_t**)realloc(obj->keys, sizeof(wchar_t*) * (size_t)cap); /* 键数组 */
            if (!ni || !nk)
            {
                free(key);
                xu_json_free(value);
                p->failed = 1;
                break;
            } /* 失败 */
            obj->items = ni;
            obj->keys = nk;
            obj->capacity = cap; /* 更新 */
        }
        obj->keys[obj->count] = key; /* 存键 */
        obj->items[obj->count] = value; /* 存值 */
        obj->count++; /* 计数 */
        xu_json_skip_ws(p); /* 跳过空白 */
        if (p->pos < p->length && p->text[p->pos] == ',')
        {
            p->pos++;
            continue;
        } /* 下一个 */
        if (p->pos < p->length && p->text[p->pos] == '}')
        {
            p->pos++;
            return obj;
        } /* 结束 */
        p->failed = 1;
        break; /* 语法错误 */
    }
    xu_json_free(obj); /* 失败释放 */
    return NULL; /* 返回空 */
}

/* 解析数组：[ value, ... ]。 */
static XuJson* xu_json_parse_array(XuJsonParser* p)
{
    XuJson* arr = xu_json_new(XU_JSON_ARRAY); /* 新数组 */
    if (!arr)
    {
        p->failed = 1;
        return NULL;
    } /* 分配失败 */
    p->pos++; /* 跳过 '[' */
    xu_json_skip_ws(p); /* 跳过空白 */
    if (p->pos < p->length && p->text[p->pos] == ']')
    {
        p->pos++;
        return arr;
    } /* 空数组 */
    while (p->pos < p->length)
    {
        /* 循环元素 */
        XuJson* value = xu_json_parse_value(p); /* 解析值 */
        if (!value)
        {
            p->failed = 1;
            break;
        } /* 失败 */
        if (arr->count >= arr->capacity)
        {
            /* 扩容 */
            int cap = arr->capacity ? arr->capacity * 2 : 8; /* 新容量 */
            XuJson** ni = (XuJson**)realloc(arr->items, sizeof(XuJson*) * (size_t)cap); /* 扩容 */
            if (!ni)
            {
                xu_json_free(value);
                p->failed = 1;
                break;
            } /* 失败 */
            arr->items = ni;
            arr->capacity = cap; /* 更新 */
        }
        arr->items[arr->count++] = value; /* 存入 */
        xu_json_skip_ws(p); /* 跳过空白 */
        if (p->pos < p->length && p->text[p->pos] == ',')
        {
            p->pos++;
            continue;
        } /* 下一个 */
        if (p->pos < p->length && p->text[p->pos] == ']')
        {
            p->pos++;
            return arr;
        } /* 结束 */
        p->failed = 1;
        break; /* 语法错误 */
    }
    xu_json_free(arr); /* 失败释放 */
    return NULL; /* 返回空 */
}

/* 解析任意值：按首字符分派。 */
static XuJson* xu_json_parse_value(XuJsonParser* p)
{
    xu_json_skip_ws(p); /* 跳过空白 */
    if (p->pos >= p->length)
    {
        p->failed = 1;
        return NULL;
    } /* 意外结尾 */
    char c = p->text[p->pos]; /* 首字符 */
    if (c == '{') return xu_json_parse_object(p); /* 对象 */
    if (c == '[') return xu_json_parse_array(p); /* 数组 */
    if (c == '"')
    {
        /* 字符串 */
        wchar_t* s = xu_json_read_string(p); /* 读取 */
        if (!s) return NULL; /* 失败 */
        XuJson* n = xu_json_new(XU_JSON_STRING); /* 新节点 */
        if (!n)
        {
            free(s);
            p->failed = 1;
            return NULL;
        } /* 分配失败 */
        n->string = s; /* 存串 */
        return n; /* 返回 */
    }
    if (c == 't' && p->pos + 4 <= p->length && strncmp(p->text + p->pos, "true", 4) == 0)
    {
        /* true */
        p->pos += 4; /* 前进 */
        XuJson* n = xu_json_new(XU_JSON_BOOL); /* 节点 */
        if (n) n->boolean = 1;
        else p->failed = 1; /* 赋值 */
        return n; /* 返回 */
    }
    if (c == 'f' && p->pos + 5 <= p->length && strncmp(p->text + p->pos, "false", 5) == 0)
    {
        /* false */
        p->pos += 5; /* 前进 */
        XuJson* n = xu_json_new(XU_JSON_BOOL); /* 节点 */
        if (n) n->boolean = 0;
        else p->failed = 1; /* 赋值 */
        return n; /* 返回 */
    }
    if (c == 'n' && p->pos + 4 <= p->length && strncmp(p->text + p->pos, "null", 4) == 0)
    {
        /* null */
        p->pos += 4; /* 前进 */
        return xu_json_new(XU_JSON_NULL); /* 空节点 */
    }
    if (c == '-' || (c >= '0' && c <= '9')) return xu_json_parse_number(p); /* 数字 */
    p->failed = 1; /* 未知字符 */
    return NULL; /* 失败 */
}

/* 解析 UTF-8 文本：返回根节点，失败返回 NULL。 */
XuJson* xu_json_parse_text(const char* text)
{
    if (!text) return NULL; /* 空指针 */
    XuJsonParser p; /* 解析器 */
    p.text = text; /* 原文 */
    p.length = strlen(text); /* 长度 */
    p.pos = 0; /* 起点 */
    p.failed = 0; /* 未失败 */
    XuJson* root = xu_json_parse_value(&p); /* 解析 */
    if (p.failed)
    {
        xu_json_free(root);
        return NULL;
    } /* 任何失败都算整体失败 */
    return root; /* 返回根 */
}

/* 从文件解析：整文件读入 UTF-8 再解析；带 BOM 也能处理。 */
XuJson* xu_json_parse_file(const wchar_t* path)
{
    FILE* fp = _wfopen(path, L"rb"); /* 二进制只读 */
    if (!fp) return NULL; /* 打开失败 */
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET); /* 取大小 */
    if (size < 0 || size > 64 * 1024 * 1024)
    {
        fclose(fp);
        return NULL;
    } /* 合理上限 */
    char* buf = (char*)malloc((size_t)size + 1); /* 分配 */
    if (!buf)
    {
        fclose(fp);
        return NULL;
    } /* 失败 */
    size_t got = fread(buf, 1, (size_t)size, fp); /* 读取 */
    fclose(fp); /* 关闭 */
    buf[got] = 0; /* 收尾 */
    char* start = buf; /* 跳过 UTF-8 BOM */
    if (got >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF)
        start = buf + 3; /* BOM */
    XuJson* root = xu_json_parse_text(start); /* 解析 */
    free(buf); /* 释放缓冲 */
    return root; /* 返回 */
}

/* 递归释放节点。 */
void xu_json_free(XuJson* node)
{
    if (!node) return; /* 空节点 */
    if (node->string) free(node->string); /* 字符串 */
    for (int i = 0; i < node->count; ++i)
    {
        /* 子节点 */
        if (node->items) xu_json_free(node->items[i]); /* 递归释放值 */
        if (node->keys) free(node->keys[i]); /* 释放键 */
    }
    if (node->items) free(node->items); /* 值数组 */
    if (node->keys) free(node->keys); /* 键数组 */
    free(node); /* 自身 */
}

/* 对象取成员：找不到返回 NULL。 */
XuJson* xu_json_obj_get(const XuJson* obj, const wchar_t* key)
{
    if (!obj || obj->type != XU_JSON_OBJECT || !key) return NULL; /* 类型检查 */
    for (int i = 0; i < obj->count; ++i)
    {
        /* 线性查找，成员不多 */
        if (obj->keys && obj->keys[i] && wcscmp(obj->keys[i], key) == 0) return obj->items[i]; /* 命中 */
    }
    return NULL; /* 未找到 */
}

/* 数组长度。 */
int xu_json_arr_count(const XuJson* arr)
{
    return (arr && arr->type == XU_JSON_ARRAY) ? arr->count : 0; /* 非数组为 0 */
}

/* 数组元素。 */
XuJson* xu_json_arr_at(const XuJson* arr, int index)
{
    if (!arr || arr->type != XU_JSON_ARRAY || index < 0 || index >= arr->count) return NULL; /* 越界 */
    return arr->items[index]; /* 返回 */
}

/* 读对象里的数字，缺失或类型不对返回默认值。 */
double xu_json_get_num(const XuJson* obj, const wchar_t* key, double def)
{
    XuJson* n = xu_json_obj_get(obj, key); /* 取成员 */
    if (!n || n->type != XU_JSON_NUMBER) return def; /* 类型检查 */
    return n->number; /* 返回数字 */
}

/* 读对象里的布尔，兼容数字 0/1（有些版本会写整数）。 */
int xu_json_get_bool(const XuJson* obj, const wchar_t* key, int def)
{
    XuJson* n = xu_json_obj_get(obj, key); /* 取成员 */
    if (!n) return def; /* 缺失 */
    if (n->type == XU_JSON_BOOL) return n->boolean; /* 布尔 */
    if (n->type == XU_JSON_NUMBER) return n->number != 0.0; /* 数字兼容 */
    return def; /* 其它 */
}

/* 读对象里的字符串，返回内部指针（不要释放）。 */
const wchar_t* xu_json_get_str(const XuJson* obj, const wchar_t* key)
{
    XuJson* n = xu_json_obj_get(obj, key); /* 取成员 */
    return (n && n->type == XU_JSON_STRING) ? n->string : NULL; /* 类型检查 */
}

/* 类型判断小工具。 */
int xu_json_is_num(const XuJson* n) { return n && n->type == XU_JSON_NUMBER; } /* 数字 */
int xu_json_is_arr(const XuJson* n) { return n && n->type == XU_JSON_ARRAY; } /* 数组 */
int xu_json_is_obj(const XuJson* n) { return n && n->type == XU_JSON_OBJECT; } /* 对象 */

/* 读数组里的数字。 */
double xu_json_num_at(const XuJson* arr, int index, double def)
{
    XuJson* n = xu_json_arr_at(arr, index); /* 取元素 */
    return (n && n->type == XU_JSON_NUMBER) ? n->number : def; /* 类型检查 */
}

/* -----------------------------------------------------------------------------
 * 路径、目录、INI、日志
 * -------------------------------------------------------------------------- */

/* 判断文件存在：必须是普通文件。 */
int xu_file_exists(const wchar_t* path)
{
    DWORD attr = GetFileAttributesW(path); /* 取属性 */
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY); /* 非目录 */
}

/* 判断目录存在。 */
int xu_dir_exists(const wchar_t* path)
{
    DWORD attr = GetFileAttributesW(path); /* 取属性 */
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY); /* 是目录 */
}

/* 递归创建目录：从盘符后开始逐段 CreateDirectory，已存在不算错。 */
void xu_make_dirs(const wchar_t* path)
{
    if (!path || !*path) return; /* 空路径 */
    wchar_t tmp[XU_MAX_PATH]; /* 工作副本 */
    xu_wide_copy(tmp, XU_MAX_PATH, path); /* 复制 */
    for (wchar_t* p = tmp + 1; *p; ++p)
    {
        /* 逐字符 */
        if (*p == L'\\' || *p == L'/')
        {
            /* 遇到分隔符 */
            wchar_t save = *p;
            *p = 0; /* 暂时截断 */
            CreateDirectoryW(tmp, NULL); /* 创建这一段 */
            *p = save; /* 恢复 */
        }
    }
    CreateDirectoryW(tmp, NULL); /* 最后一段 */
}

/* 取漫游 AppData：优先环境变量，失败退回当前目录。 */
void xu_get_appdata_dir(wchar_t* out, size_t cap)
{
    if (!GetEnvironmentVariableW(L"APPDATA", out, (DWORD)cap) || !out[0])
    {
        /* 环境变量 */
        GetCurrentDirectoryW((DWORD)cap, out); /* 退路 */
    }
}

/* settings.ini 路径：%APPDATA%\XuMou Studio\XuVisionStudio\settings.ini。 */
void xu_get_settings_path(wchar_t* out, size_t cap)
{
    wchar_t base[XU_MAX_PATH]; /* AppData */
    xu_get_appdata_dir(base, XU_MAX_PATH); /* 取根 */
    swprintf(out, cap, L"%s\\XuMou Studio\\XuVisionStudio\\settings.ini", base); /* 拼路径 */
    wchar_t dir[XU_MAX_PATH]; /* 目录 */
    xu_wide_copy(dir, XU_MAX_PATH, out); /* 复制 */
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (slash) *slash = 0; /* 去掉文件名 */
    xu_make_dirs(dir); /* 创建目录 */
}

/* 用户预设目录。 */
void xu_get_preset_dir(wchar_t* out, size_t cap)
{
    wchar_t base[XU_MAX_PATH]; /* AppData */
    xu_get_appdata_dir(base, XU_MAX_PATH); /* 取根 */
    swprintf(out, cap, L"%s\\XuMou Studio\\XuVisionStudio\\presets", base); /* 拼路径 */
    xu_make_dirs(out); /* 创建 */
}

/* 日志文件路径：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log。 */
void xu_get_log_path(wchar_t* out, size_t cap)
{
    wchar_t home[XU_MAX_PATH]; /* 用户目录 */
    if (!GetEnvironmentVariableW(L"USERPROFILE", home, (DWORD)XU_MAX_PATH)) GetCurrentDirectoryW(
        (DWORD)XU_MAX_PATH, home); /* 取根 */
    swprintf(out, cap, L"%s\\XuVisionStudio\\logs\\xu_vision.log", home); /* 拼路径 */
    wchar_t dir[XU_MAX_PATH]; /* 目录 */
    xu_wide_copy(dir, XU_MAX_PATH, out); /* 复制 */
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (slash) *slash = 0; /* 去文件名 */
    xu_make_dirs(dir); /* 创建 */
}

/* 追加一行日志：时间 + 内容，UTF-8 写入，失败静默。 */
void xu_log(const wchar_t* fmt, ...)
{
    wchar_t msg[2048]; /* 格式化缓冲 */
    va_list ap;
    va_start(ap, fmt); /* 取参 */
    _vsnwprintf_s(msg, _countof(msg), _TRUNCATE, fmt, ap); /* 宽度格式化 */
    va_end(ap);
    SYSTEMTIME st;
    GetLocalTime(&st); /* 本地时间 */
    wchar_t line[2304]; /* 整行 */
    _snwprintf_s(line, _countof(line), _TRUNCATE, L"%04d-%02d-%02d %02d:%02d:%02d  %s\r\n",
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, msg); /* 拼时间戳 */
    wchar_t path[XU_MAX_PATH];
    xu_get_log_path(path, XU_MAX_PATH); /* 日志路径 */
    char* utf8 = xu_wide_to_utf8(line); /* 转 UTF-8 */
    if (!utf8) return; /* 失败 */
    HANDLE h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    /* 追加打开 */
    if (h != INVALID_HANDLE_VALUE)
    {
        /* 成功 */
        DWORD written = 0; /* 实际写入 */
        WriteFile(h, utf8, (DWORD)strlen(utf8), &written, NULL); /* 写入 */
        CloseHandle(h); /* 关闭 */
    }
    free(utf8); /* 释放 */
}

/* 记录最后一次 Win32 错误，排查文件/权限问题很好用。 */
void xu_log_error(const wchar_t* what)
{
    DWORD err = GetLastError(); /* 错误码 */
    wchar_t* text = NULL; /* 系统描述 */
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   NULL, err, 0, (LPWSTR) & text, 0, NULL); /* 取描述 */
    xu_log(L"%s 失败（错误 %lu）：%s", what ? what : L"操作", (unsigned long)err, text ? text : L"未知"); /* 写日志 */
    if (text) LocalFree(text); /* 释放 */
}

/* 毫秒计时。 */
unsigned long long xu_now_ms(void)
{
    return (unsigned long long)GetTickCount64(); /* 系统毫秒 */
}

/* 取文件名（含扩展名）。 */
void xu_path_basename(const wchar_t* path, wchar_t* out, size_t cap)
{
    if (!path)
    {
        if (cap) out[0] = 0;
        return;
    } /* 空 */
    const wchar_t* a = wcsrchr(path, L'\\'); /* 找反斜杠 */
    const wchar_t* b = wcsrchr(path, L'/'); /* 找斜杠 */
    const wchar_t* s = a ? a + 1 : path; /* 初值 */
    if (b && b + 1 > s) s = b + 1; /* 取更靠后的 */
    xu_wide_copy(out, cap, s); /* 复制 */
}

/* 取目录名（不含末尾斜杠）。 */
void xu_path_dirname(const wchar_t* path, wchar_t* out, size_t cap)
{
    if (!path)
    {
        if (cap) out[0] = 0;
        return;
    } /* 空 */
    xu_wide_copy(out, cap, path); /* 复制 */
    wchar_t* a = wcsrchr(out, L'\\'); /* 反斜杠 */
    wchar_t* b = wcsrchr(out, L'/'); /* 斜杠 */
    wchar_t* s = a && b ? (a > b ? a : b) : (a ? a : b); /* 取靠后的 */
    if (s) *s = 0; /* 截断 */
}

/* 取去扩展名的文件名。 */
void xu_path_stem(const wchar_t* path, wchar_t* out, size_t cap)
{
    xu_path_basename(path, out, cap); /* 先取文件名 */
    wchar_t* dot = wcsrchr(out, L'.'); /* 找扩展名点 */
    if (dot && dot != out) *dot = 0; /* 截断，但保留隐藏文件开头点 */
}

/* INI 读整数。 */
int xu_ini_get_int(const wchar_t* section, const wchar_t* key, int def)
{
    wchar_t path[XU_MAX_PATH];
    xu_get_settings_path(path, XU_MAX_PATH); /* 路径 */
    return (int)GetPrivateProfileIntW(section, key, def, path); /* 系统 API */
}

/* INI 读浮点：先读字符串再 strtod。 */
double xu_ini_get_double(const wchar_t* section, const wchar_t* key, double def)
{
    wchar_t buf[128];
    wchar_t path[XU_MAX_PATH]; /* 缓冲与路径 */
    xu_get_settings_path(path, XU_MAX_PATH); /* 取路径 */
    GetPrivateProfileStringW(section, key, L"", buf, _countof(buf), path); /* 读串 */
    if (!buf[0]) return def; /* 缺失 */
    return wcstod(buf, NULL); /* 转浮点 */
}

/* INI 读字符串。 */
void xu_ini_get_str(const wchar_t* section, const wchar_t* key, const wchar_t* def, wchar_t* out, size_t cap)
{
    wchar_t path[XU_MAX_PATH];
    xu_get_settings_path(path, XU_MAX_PATH); /* 路径 */
    GetPrivateProfileStringW(section, key, def ? def : L"", out, (DWORD)cap, path); /* 读 */
}

/* INI 写整数。 */
void xu_ini_set_int(const wchar_t* section, const wchar_t* key, int value)
{
    wchar_t buf[32];
    swprintf(buf, 32, L"%d", value); /* 转字符串 */
    wchar_t path[XU_MAX_PATH];
    xu_get_settings_path(path, XU_MAX_PATH); /* 路径 */
    WritePrivateProfileStringW(section, key, buf, path); /* 写 */
}

/* INI 写浮点。 */
void xu_ini_set_double(const wchar_t* section, const wchar_t* key, double value)
{
    wchar_t buf[64];
    swprintf(buf, 64, L"%.6f", value); /* 六位小数 */
    wchar_t path[XU_MAX_PATH];
    xu_get_settings_path(path, XU_MAX_PATH); /* 路径 */
    WritePrivateProfileStringW(section, key, buf, path); /* 写 */
}

/* INI 写字符串。 */
void xu_ini_set_str(const wchar_t* section, const wchar_t* key, const wchar_t* value)
{
    wchar_t path[XU_MAX_PATH];
    xu_get_settings_path(path, XU_MAX_PATH); /* 路径 */
    WritePrivateProfileStringW(section, key, value ? value : L"", path); /* 写 */
}