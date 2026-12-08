// -----------------------------------------------------------------------------
// XuCommon.h —— 光影工坊 XuVision Studio（C++/Win32 版）公共基础头文件
// 作者：徐某
// 那一年的深秋，徐某把 Qt 版里散落各处的“小工具”抄在一张纸上，
// 决定让它们在这台只装了 Visual Studio 的 Windows 机器上重新活一次。
// 这里放的永远是“每个模块都会用到”的东西：钳制、插值、色彩空间、
// 色温、HSV、日志、线程池、路径与计时；谁也不必重复造轮子。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 保证本头文件只被展开一次，徐某说这是最便宜的保险
#ifndef WIN32_LEAN_AND_MEAN                                                     // 若调用方还没裁剪 Windows 头
#define WIN32_LEAN_AND_MEAN                                                     // 就顺手裁掉不常用的部分，缩短编译时间
#endif                                                                          // 裁剪宏结束
#include <windows.h>                                                            // Win32 基础类型与 API
#include <objidl.h>                                                              // GDI+ 需要的 IStream 声明
#include <gdiplus.h>                                                             // GDI+ 绘图与图像编解码
#include <algorithm>                                                             // std::min/max/sort 等标准算法
#include <cmath>                                                                 // 三角函数、幂、对数
#include <cstdarg>                                                               // 可变参数宏 va_list
#include <cstdint>                                                               // uint8_t/uint32_t 等定长整数
#include <cstdio>                                                                // snprintf/vsnprintf
#include <cstring>                                                               // memset/memcpy
#include <functional>                                                            // std::function 回调
#include <mutex>                                                                 // std::mutex 日志互斥
#include <string>                                                                // std::string / std::wstring
#include <thread>                                                                // std::thread 并行
#include <vector>                                                                // std::vector 动态数组

// 徐某常念叨：圆周率不是 3.14，是 3.14159265358979323846，少一位都可能让暗角偏心。
constexpr double XU_PI = 3.14159265358979323846; // 圆周率常量
constexpr double XU_DEG2RAD = XU_PI / 180.0; // 角度转弧度系数
constexpr double XU_RAD2DEG = 180.0 / XU_PI; // 弧度转角度系数

namespace xu
{
    // 所有公共工具都收进 xu 命名空间，避免和 Win32 撞名

    // 双精度钳制：把 v 塞回 [lo, hi]，徐某管这叫“把野马赶回栅栏”。
    inline double clampd(double v, double lo, double hi) // 双精度钳制
    {
        return v < lo ? lo : (v > hi ? hi : v); // 一次三目完成上下界判断
    }

    // 整数钳制：滑块拖到屏幕外也不会把参数拖成天文数字。
    inline int clampi(int v, int lo, int hi) // 整数钳制
    {
        return v < lo ? lo : (v > hi ? hi : v); // 返回钳制结果
    }

    // 线性插值：t=0 得到 a，t=1 得到 b，t 在中间就老老实实走直线。
    inline double lerpd(double a, double b, double t) // 线性插值
    {
        return a + (b - a) * t; // 标准 lerp 公式
    }

    // 平滑阶梯：在 [e0,e1] 内从 0 平滑过渡到 1，两端导数为 0，暗角与掩膜全靠它。
    inline double smoothstep(double e0, double e1, double x) // 平滑阶梯函数
    {
        const double t = clampd((x - e0) / (e1 - e0), 0.0, 1.0); // 先归一化并钳制
        return t * t * (3.0 - 2.0 * t); // 经典 smoothstep 多项式
    }

    // 0..255 字节转 0..1 单位值：徐某坚持用 255.0 而不是 256，否则白色永远到不了 1。
    inline double byteToUnit(int v) // 字节转单位值
    {
        return double(v) / 255.0; // 直接除以 255
    }

    // 0..1 单位值转 0..255 字节：四舍五入后再钳制，防止浮点误差越界。
    inline int unitToByte(double v) // 单位值转字节
    {
        return clampi(int(std::lround(clampd(v, 0.0, 1.0) * 255.0)), 0, 255); // 钳制→四舍五入→整数
    }

    // sRGB 编码值转线性光：曝光、模糊这类物理运算必须在线性空间做，徐某画过图解释过。
    inline double srgbToLinear(double v) // sRGB 解码
    {
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); // 分段公式
    }

    // 线性光转 sRGB 编码：算完物理量再编码回去给屏幕看。
    inline double linearToSrgb(double v) // sRGB 编码
    {
        return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055; // 分段公式
    }

    // Rec.709 亮度：0.2126R + 0.7152G + 0.0722B，整数输入也照样吃。
    inline double luma709(int r, int g, int b) // 整数亮度
    {
        return 0.2126 * r + 0.7152 * g + 0.0722 * b; // Rec.709 权重
    }

    // Rec.709 亮度浮点版：颜色层里到处都是它。
    inline double luma709f(double r, double g, double b) // 浮点亮度
    {
        return 0.2126 * r + 0.7152 * g + 0.0722 * b; // 与整数版同式
    }

    // 色温转 RGB：黑体辐射的经典近似，徐某把这条公式抄在便签上贴了三年。
    inline void kelvinToRgb(double kelvin, double& outR, double& outG, double& outB) // 色温换算
    {
        const double k = clampd(kelvin, 1000.0, 40000.0) / 100.0; // 先把开尔文除以 100
        double r = 255.0; // 红通道初值
        double g = 255.0; // 绿通道初值
        double b = 255.0; // 蓝通道初值
        if (k <= 66.0) // 低温段
        {
            r = 255.0; // 低温红光满值
            g = 99.4708025861 * std::log(k) - 161.1195681661; // 绿色近似
            b = (k <= 19.0) ? 0.0 : 138.5177312231 * std::log(k - 10.0) - 305.0447927307; // 蓝色近似
        }
        else // 高温段
        {
            r = 329.698727446 * std::pow(k - 60.0, -0.1332047592); // 红色近似
            g = 288.1221695283 * std::pow(k - 60.0, -0.0755148492); // 绿色近似
            b = 255.0; // 高温蓝光满值
        }
        outR = clampd(r, 0.0, 255.0) / 255.0; // 归一化红
        outG = clampd(g, 0.0, 255.0) / 255.0; // 归一化绿
        outB = clampd(b, 0.0, 255.0) / 255.0; // 归一化蓝
    }

    // RGB 转 HSV：h 取 0..360，s/v 取 0..1；灰度像素的色相按 0 处理。
    inline void rgbToHsv(double r, double g, double b, double& h, double& s, double& v) // RGB→HSV
    {
        const double maxV = std::max(r, std::max(g, b)); // 最大通道
        const double minV = std::min(r, std::min(g, b)); // 最小通道
        const double delta = maxV - minV; // 色差
        v = maxV; // 明度等于最大通道
        s = maxV <= 1e-9 ? 0.0 : delta / maxV; // 饱和度
        if (delta <= 1e-9) // 灰色时色相无定义
        {
            h = 0.0; // 色相归零
            return; // 直接返回
        }
        if (maxV == r) // 最大通道是红
            h = 60.0 * std::fmod((g - b) / delta, 6.0); // 红区公式
        else if (maxV == g) // 最大通道是绿
            h = 60.0 * ((b - r) / delta + 2.0); // 绿区公式
        else // 最大通道是蓝
            h = 60.0 * ((r - g) / delta + 4.0); // 蓝区公式
        if (h < 0.0) // 处理负角
            h += 360.0; // 转回 0..360
    }

    // HSV 转 RGB：h 先对 360 取模，再按六个 60° 扇区拼出颜色。
    inline void hsvToRgb(double h, double s, double v, double& r, double& g, double& b) // HSV→RGB
    {
        h = std::fmod(h, 360.0); // 色相归一化
        if (h < 0.0) // 负色相
            h += 360.0; // 转正
        const double c = v * s; // 色度
        const double x = c * (1.0 - std::fabs(std::fmod(h / 60.0, 2.0) - 1.0)); // 中间分量
        const double m = v - c; // 提亮偏移
        double rr = 0.0, gg = 0.0, bb = 0.0; // 临时通道
        if (h < 60.0)
        {
            rr = c;
            gg = x;
            bb = 0.0;
        } // 红到黄
        else if (h < 120.0)
        {
            rr = x;
            gg = c;
            bb = 0.0;
        } // 黄到绿
        else if (h < 180.0)
        {
            rr = 0.0;
            gg = c;
            bb = x;
        } // 绿到青
        else if (h < 240.0)
        {
            rr = 0.0;
            gg = x;
            bb = c;
        } // 青到蓝
        else if (h < 300.0)
        {
            rr = x;
            gg = 0.0;
            bb = c;
        } // 蓝到洋红
        else
        {
            rr = c;
            gg = 0.0;
            bb = x;
        } // 洋红到红
        r = rr + m; // 加偏移得红
        g = gg + m; // 加偏移得绿
        b = bb + m; // 加偏移得蓝
    }

    // 32 位像素工具：本项目统一用 0xAARRGGBB，内存里正好是 BGRA 字节序。
    inline int pixA(uint32_t p) { return int((p >> 24) & 0xFF); } // 取 alpha
    inline int pixR(uint32_t p) { return int((p >> 16) & 0xFF); } // 取红
    inline int pixG(uint32_t p) { return int((p >> 8) & 0xFF); } // 取绿
    inline int pixB(uint32_t p) { return int(p & 0xFF); } // 取蓝
    inline uint32_t makePixel(int r, int g, int b, int a) // 合成像素
    {
        return (uint32_t(clampi(a, 0, 255)) << 24) | (uint32_t(clampi(r, 0, 255)) << 16)
            | (uint32_t(clampi(g, 0, 255)) << 8) | uint32_t(clampi(b, 0, 255)); // 逐通道移位
    }

    // 字符串转换：Win32 的一切文件 API 都要宽字符，JSON 又要 UTF-8，徐某只能在两边搬运。
    std::wstring utf8ToWide(const std::string& text); // UTF-8→UTF-16
    std::string wideToUtf8(const std::wstring& text); // UTF-16→UTF-8

    // 格式化：小工具，写状态栏和日志时省事。
    std::string formatUtf8(const char* fmt, ...); // UTF-8 格式化
    std::wstring formatWide(const wchar_t* fmt, ...); // 宽字符格式化

    // 统一日志：追加到 %USERPROFILE%\XuVisionStudio\logs\xu_vision.log。
    void logLine(const std::wstring& message); // 写日志

    // 并行按行处理：把高度切成若干条带交给硬件线程，图片越大越划算。
    void parallelRows(int height, const std::function<void(int, int)>& fn, int threadsHint = 0); // 按行并行

    // 查询硬件线程数，至少返回 1。
    int hardwareThreads(); // 线程数

    // 路径工具：用户目录、程序目录、拼接、目录创建、取文件名/主名/扩展名。
    std::wstring userDataDir(); // %USERPROFILE%\XuVisionStudio
    std::wstring exeDir(); // EXE 所在目录
    std::wstring joinPath(const std::wstring& a, const std::wstring& b); // 拼接路径
    bool ensureDir(const std::wstring& dir); // 创建目录
    bool fileExists(const std::wstring& path); // 文件是否存在
    std::wstring fileNameOf(const std::wstring& path); // 文件名
    std::wstring baseNameOf(const std::wstring& path); // 去扩展名主名
    std::wstring extensionOf(const std::wstring& path); // 小写扩展名
    std::wstring lowerOf(std::wstring text); // 转小写

    // 日期时间：文件名模板与日志都要。
    std::wstring nowDateString(); // yyyyMMdd
    std::wstring nowTimeString(); // HHmmss
    std::wstring nowIsoString(); // ISO 时间

    // 高精度计时器：徐某用它证明“预览真的比导出快”。
    class Timer // 计时器类
    {
    public:
        Timer(); // 构造即开始
        double elapsedMs() const; // 返回毫秒
    private:
        LARGE_INTEGER m_start; // 起始计数
        LARGE_INTEGER m_freq; // 频率
    };

    // 读取/写入整个文件：预设与设置都走它，省得各写一套。
    bool readFileBytes(const std::wstring& path, std::vector<uint8_t>& data); // 读二进制
    bool writeFileBytes(const std::wstring& path, const std::vector<uint8_t>& data); // 写二进制
    bool readFileText(const std::wstring& path, std::string& text); // 读 UTF-8 文本
    bool writeFileText(const std::wstring& path, const std::string& text); // 写 UTF-8 文本

    // 消息框：统一标题，少写几个参数。
    void messageBox(HWND owner, const std::wstring& text, const std::wstring& title = L"光影工坊");
    int messageBoxYesNo(HWND owner, const std::wstring& text, const std::wstring& title = L"光影工坊");
} // namespace xu                                                                 // 命名空间结束