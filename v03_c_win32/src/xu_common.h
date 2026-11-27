/* =============================================================================
 * xu_common.h —— 光影工坊 XuVision Studio 纯 C 版公共层
 * 作者：徐某
 * 这一层只放“全工程到处要用”的东西：基础数学、像素打包、字符串缓冲、UTF-8
 * 转换、迷你 JSON 解析器、INI 读写、日志与路径。徐某刻意把这一层写成零依赖，
 * 只用 Windows API 和 C 运行库，保证 /MT 静态链接之后目标机器真的什么都不用装。
 * ========================================================================== */
#ifndef XU_COMMON_H
#define XU_COMMON_H

/* Windows 头必须在最前面，否则 UINT/BOOL 之类会缺定义；徐某踩过这个坑。 */
#include <windows.h>
#include <stdint.h>                 /* uint32_t 等定长整数，像素打包要用 */
#include <stdio.h>                  /* 文件与 snprintf */
#include <stdlib.h>                 /* malloc/free/realloc */
#include <string.h>                 /* memcpy/memset/strlen */
#include <wchar.h>                  /* 宽字符与 swprintf */
#include <math.h>                   /* pow/log/exp/sqrt */
#include <time.h>                   /* 日期时间模板 */
#include <stdarg.h>                 /* 可变参数日志 */
#include <wctype.h>                 /* 宽字符大小写 */

/* 本工程统一的最大路径长度，比 MAX_PATH 略大，方便拼长文件名。 */
#define XU_MAX_PATH 1024
/* 批量/胶片条能容纳的文件数上限；徐某取 256，足够一般摄影项目。 */
#define XU_MAX_FILES 256
/* 预设总数量上限（内置 8 + 用户若干）。 */
#define XU_MAX_PRESETS 128
/* 单条曲线最多控制点，UI 编辑器按 16 个设计。 */
#define XU_MAX_CURVE_POINTS 16
/* 8 个 HSL 色区固定数量，和规格完全一致。 */
#define XU_HSL_BANDS 8

/* 圆周率：自己写一份，避免 MSVC 的 M_PI 需要 _USE_MATH_DEFINES。 */
#define XU_PI 3.14159265358979323846
/* 角度转弧度与反向系数：全工程统一用这两个常量。 */
#define XU_DEG2RAD (XU_PI / 180.0)
#define XU_RAD2DEG (180.0 / XU_PI)

/* 32 位像素按 0xAARRGGBB 打包，与 GDI+ 的 Format32bppARGB 语义一致。 */
typedef uint32_t XuPixel;
/* 四个通道的位运算宏：读比函数快，算法内层循环全靠它们。 */
#define XU_ARGB(a,r,g,b) ((((XuPixel)(a) & 0xFFu) << 24) | (((XuPixel)(r) & 0xFFu) << 16) | (((XuPixel)(g) & 0xFFu) << 8) | ((XuPixel)(b) & 0xFFu))
#define XU_A(p)  ((int)(((p) >> 24) & 0xFFu))   /* 透明通道 0..255 */
#define XU_R(p)  ((int)(((p) >> 16) & 0xFFu))   /* 红通道 */
#define XU_G(p)  ((int)(((p) >> 8) & 0xFFu))    /* 绿通道 */
#define XU_B(p)  ((int)((p) & 0xFFu))           /* 蓝通道 */

/* 浮点钳制：徐某把它写成内联函数，内层像素循环也不怕函数调用开销。 */
static __inline double xu_clamp(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v); /* 两个三目运算一次判上下界 */
}

/* 整数钳制，范围参数是闭区间。 */
static __inline int xu_clamp_i(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v); /* 和上面同构，只是类型换成 int */
}

/* 线性插值：t=0 得 a，t=1 得 b；参数混合到处都用。 */
static __inline double xu_lerp(double a, double b, double t)
{
    return a + (b - a) * t; /* 标准公式，徐某倒背如流 */
}

/* 平滑阶梯：在 e0..e1 内从 0 平滑到 1，两端导数为零。 */
static __inline double xu_smoothstep(double e0, double e1, double x)
{
    double t = xu_clamp((x - e0) / (e1 - e0), 0.0, 1.0); /* 归一化后钳制 */
    return t * t * (3.0 - 2.0 * t); /* 经典三次多项式 */
}

/* 0..1 浮点转 0..255 字节：先钳制、再四舍五入，所有写回像素都要过这一关。 */
static __inline int xu_unit_to_byte(double v)
{
    return xu_clamp_i((int)(xu_clamp(v, 0.0, 1.0) * 255.0 + 0.5), 0, 255);
}

/* sRGB 编码值转线性光：曝光、模糊等物理运算必须先到线性空间。 */
static __inline double xu_srgb_to_linear(double v)
{
    return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4); /* 分段公式 */
}

/* 线性光转 sRGB 编码值：输出前必须回来，否则画面会发灰。 */
static __inline double xu_linear_to_srgb(double v)
{
    return v <= 0.0031308 ? v * 12.92 : 1.055 * pow(v, 1.0 / 2.4) - 0.055; /* 分段公式 */
}

/* Rec.709 亮度，输入 0..255；人眼对绿最敏感，所以绿权重最大。 */
static __inline double xu_luma709(int r, int g, int b)
{
    return 0.2126 * r + 0.7152 * g + 0.0722 * b; /* 三个权重之和为 1 */
}

/* Rec.709 亮度，输入 0..1：公式一样，值域不同。 */
static __inline double xu_luma709f(double r, double g, double b)
{
    return 0.2126 * r + 0.7152 * g + 0.0722 * b; /* 同上 */
}

/* 色温转近似 RGB 乘数：Tanner Helland 黑体近似，2000K..12000K 足够平滑。 */
static __inline void xu_kelvin_to_rgb(double kelvin, double* outR, double* outG, double* outB)
{
    double k = xu_clamp(kelvin, 1000.0, 40000.0) / 100.0; /* 公式要求先除以 100 */
    double r = 255.0, g = 255.0, b = 255.0; /* 三个通道初值 */
    if (k <= 66.0)
    {
        /* 低温段：红满，绿蓝对数 */
        r = 255.0; /* 低温红通道饱和 */
        g = 99.4708025861 * log(k) - 161.1195681661; /* 绿色对数近似 */
        b = (k <= 19.0) ? 0.0 : 138.5177312231 * log(k - 10.0) - 305.0447927307; /* 极低温蓝为 0 */
    }
    else
    {
        /* 高温段：蓝满，红绿幂函数 */
        r = 329.698727446 * pow(k - 60.0, -0.1332047592); /* 红色幂函数 */
        g = 288.1221695283 * pow(k - 60.0, -0.0755148492); /* 绿色幂函数 */
        b = 255.0; /* 高温蓝通道饱和 */
    }
    *outR = xu_clamp(r, 0.0, 255.0) / 255.0; /* 归一化红 */
    *outG = xu_clamp(g, 0.0, 255.0) / 255.0; /* 归一化绿 */
    *outB = xu_clamp(b, 0.0, 255.0) / 255.0; /* 归一化蓝 */
}

/* RGB(0..1) 转 HSV：h 在 0..360，s/v 在 0..1。 */
static __inline void xu_rgb_to_hsv(double r, double g, double b, double* h, double* s, double* v)
{
    double maxV = r > g ? (r > b ? r : b) : (g > b ? g : b); /* 最大通道 */
    double minV = r < g ? (r < b ? r : b) : (g < b ? g : b); /* 最小通道 */
    double delta = maxV - minV; /* 色差 */
    *v = maxV; /* 明度就是最大通道 */
    *s = maxV <= 1e-9 ? 0.0 : delta / maxV; /* 饱和防止除零 */
    if (delta <= 1e-9)
    {
        *h = 0.0;
        return;
    } /* 灰色没有色相 */
    if (maxV == r) *h = 60.0 * fmod((g - b) / delta, 6.0); /* 红区公式 */
    else if (maxV == g) *h = 60.0 * ((b - r) / delta + 2.0); /* 绿区公式 */
    else *h = 60.0 * ((r - g) / delta + 4.0); /* 蓝区公式 */
    if (*h < 0.0) *h += 360.0; /* 负角度拉回 0..360 */
}

/* HSV 转 RGB：所有分量 0..1，h 0..360。 */
static __inline void xu_hsv_to_rgb(double h, double s, double v, double* r, double* g, double* b)
{
    h = fmod(h, 360.0); /* 先归一到一圈之内 */
    if (h < 0.0) h += 360.0; /* 负角度修正 */
    double c = v * s; /* 色度 */
    double x = c * (1.0 - fabs(fmod(h / 60.0, 2.0) - 1.0)); /* 中间分量 */
    double m = v - c; /* 提亮偏移 */
    double rr = 0, gg = 0, bb = 0; /* 临时通道 */
    if (h < 60.0)
    {
        rr = c;
        gg = x;
        bb = 0;
    } /* 红到黄 */
    else if (h < 120.0)
    {
        rr = x;
        gg = c;
        bb = 0;
    } /* 黄到绿 */
    else if (h < 180.0)
    {
        rr = 0;
        gg = c;
        bb = x;
    } /* 绿到青 */
    else if (h < 240.0)
    {
        rr = 0;
        gg = x;
        bb = c;
    } /* 青到蓝 */
    else if (h < 300.0)
    {
        rr = x;
        gg = 0;
        bb = c;
    } /* 蓝到洋红 */
    else
    {
        rr = c;
        gg = 0;
        bb = x;
    } /* 洋红到红 */
    *r = rr + m; /* 加偏移 */
    *g = gg + m; /* 加偏移 */
    *b = bb + m; /* 加偏移 */
}

/* 确定性哈希噪声：同一坐标同一 seed 永远得到同一值，胶片颗粒用它。 */
static __inline double xu_noise_hash(int x, int y, int seed)
{
    uint32_t v = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 2246822519u; /* 混合坐标 */
    v = (v ^ (v >> 13)) * 1274126177u; /* 第一次混淆 */
    v ^= v >> 16; /* 第二次混淆 */
    return (double)(v & 0xFFFFu) / 32767.5 - 1.0; /* 映射到 -1..1 */
}

/* 四舍五入到整数：MSVC 的 round 可用，但徐某包一层省心。 */
static __inline int xu_round_i(double v)
{
    return (int)(v >= 0.0 ? v + 0.5 : v - 0.5); /* 正负分别处理 */
}

/* -----------------------------------------------------------------------------
 * 可变长字符串缓冲：写 JSON、日志消息都靠它，免去手算缓冲区大小。
 * -------------------------------------------------------------------------- */
typedef struct XuStr
{
    char* data; /* 数据区，始终以 0 结尾 */
    size_t len; /* 当前长度（不含结尾 0） */
    size_t cap; /* 容量 */
} XuStr;

void xu_str_init(XuStr* s); /* 初始化空串 */
void xu_str_free(XuStr* s); /* 释放 */
void xu_str_clear(XuStr* s); /* 清空但保留容量 */
void xu_str_append(XuStr* s, const char* text); /* 追加 UTF-8 文本 */
void xu_str_appendf(XuStr* s, const char* fmt, ...); /* 追加格式化文本 */
void xu_str_append_escaped(XuStr* s, const wchar_t* text); /* 追加 JSON 字符串转义后的内容 */

/* UTF-8 与宽字符互相转换：文件/JSON 用 UTF-8，Win32 API 用宽字符。 */
char* xu_wide_to_utf8(const wchar_t* text); /* 返回 malloc 的 UTF-8 串 */
wchar_t* xu_utf8_to_wide(const char* text); /* 返回 malloc 的宽串 */
void xu_wide_copy(wchar_t* dst, size_t cap, const wchar_t* src); /* 安全宽串复制 */

/* -----------------------------------------------------------------------------
 * 迷你 JSON：只支持标准 JSON 子集，但足够读写预设与设置。
 * -------------------------------------------------------------------------- */
typedef enum XuJsonType
{
    XU_JSON_NULL = 0, /* null */
    XU_JSON_BOOL, /* true/false */
    XU_JSON_NUMBER, /* 数字 */
    XU_JSON_STRING, /* 字符串 */
    XU_JSON_ARRAY, /* 数组 */
    XU_JSON_OBJECT /* 对象 */
} XuJsonType;

typedef struct XuJson XuJson;

struct XuJson
{
    XuJsonType type; /* 节点类型 */
    int boolean; /* bool 值 */
    double number; /* 数字值 */
    wchar_t* string; /* 字符串值（宽字符） */
    XuJson** items; /* 数组元素 / 对象值 */
    wchar_t** keys; /* 对象键（数组时为 NULL） */
    int count; /* 元素个数 */
    int capacity; /* 已分配容量 */
};

XuJson* xu_json_parse_file(const wchar_t* path); /* 从文件读并解析 */
XuJson* xu_json_parse_text(const char* text); /* 从内存 UTF-8 解析 */
void xu_json_free(XuJson* node); /* 递归释放 */
XuJson* xu_json_obj_get(const XuJson* obj, const wchar_t* key); /* 取对象成员 */
int xu_json_arr_count(const XuJson* arr); /* 数组长度 */
XuJson* xu_json_arr_at(const XuJson* arr, int index); /* 数组元素 */
double xu_json_get_num(const XuJson* obj, const wchar_t* key, double def); /* 读数字 */
int xu_json_get_bool(const XuJson* obj, const wchar_t* key, int def); /* 读布尔 */
const wchar_t* xu_json_get_str(const XuJson* obj, const wchar_t* key); /* 读字符串 */
int xu_json_is_num(const XuJson* n); /* 是否为数字 */
int xu_json_is_arr(const XuJson* n); /* 是否为数组 */
int xu_json_is_obj(const XuJson* n); /* 是否为对象 */
double xu_json_num_at(const XuJson* arr, int index, double def); /* 读数组数字 */

/* -----------------------------------------------------------------------------
 * 路径、INI、日志。
 * -------------------------------------------------------------------------- */
int xu_file_exists(const wchar_t* path); /* 文件是否存在 */
int xu_dir_exists(const wchar_t* path); /* 目录是否存在 */
void xu_make_dirs(const wchar_t* path); /* 递归创建目录（尽量） */
void xu_get_appdata_dir(wchar_t* out, size_t cap); /* 取漫游 AppData 路径 */
void xu_get_settings_path(wchar_t* out, size_t cap); /* settings.ini 路径 */
void xu_get_preset_dir(wchar_t* out, size_t cap); /* 用户预设目录 */
void xu_get_log_path(wchar_t* out, size_t cap); /* 日志文件路径 */
void xu_log(const wchar_t* fmt, ...); /* 追加一行日志（自动带时间） */
void xu_log_error(const wchar_t* what); /* 记录带 GetLastError 的错误 */
unsigned long long xu_now_ms(void); /* 毫秒计时（GetTickCount64） */
void xu_path_basename(const wchar_t* path, wchar_t* out, size_t cap); /* 文件名 */
void xu_path_dirname(const wchar_t* path, wchar_t* out, size_t cap); /* 目录名 */
void xu_path_stem(const wchar_t* path, wchar_t* out, size_t cap); /* 去扩展名文件名 */

int xu_ini_get_int(const wchar_t* section, const wchar_t* key, int def); /* 读整数 */
double xu_ini_get_double(const wchar_t* section, const wchar_t* key, double def); /* 读浮点 */
void xu_ini_get_str(const wchar_t* section, const wchar_t* key, const wchar_t* def, wchar_t* out, size_t cap);
/* 读字符串 */
void xu_ini_set_int(const wchar_t* section, const wchar_t* key, int value); /* 写整数 */
void xu_ini_set_double(const wchar_t* section, const wchar_t* key, double value); /* 写浮点 */
void xu_ini_set_str(const wchar_t* section, const wchar_t* key, const wchar_t* value); /* 写字符串 */

#endif /* XU_COMMON_H */