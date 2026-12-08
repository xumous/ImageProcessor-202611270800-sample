// -----------------------------------------------------------------------------
// xu_common.h —— 徐某·光影工坊 公共基础工具头文件
// 作者：徐某
// 本文件只放“所有模块都会用到”的小工具：钳制、插值、色彩空间换算、
// 温度换算、并行按行处理、统一日志、时间统计等，避免每个模块重复造轮子。
// -----------------------------------------------------------------------------
#ifndef XU_COMMON_H                                                              // 防止头文件被重复包含
#define XU_COMMON_H                                                              // 定义包含标记

#include <QColor>                                                               // 颜色类型
#include <QImage>                                                               // 图像类型
#include <QString>                                                              // 字符串类型
#include <QElapsedTimer>                                                        // 高精度计时器
#include <QMouseEvent>                                                          // 鼠标事件（Qt5/Qt6 坐标 API 兼容）
#include <QWheelEvent>                                                          // 滚轮事件（Qt5/Qt6 坐标 API 兼容）
#include <QtConcurrent/QtConcurrent>                                            // Qt 并行计算框架（多核加速）
#include <algorithm>                                                            // 标准算法
#include <cmath>                                                                // 数学函数
#include <cstdint>                                                              // 定长整数
#include <functional>                                                           // std::function
#include <vector>                                                               // 动态数组

// 全局常量：圆周率，供角度/弧度换算使用
constexpr double XU_PI = 3.14159265358979323846; // 圆周率常量
// 全局常量：把“度”转成“弧度”的系数
constexpr double XU_DEG2RAD = XU_PI / 180.0; // 度转弧度
// 全局常量：把“弧度”转成“度”的系数
constexpr double XU_RAD2DEG = 180.0 / XU_PI; // 弧度转度

// 数值钳制：把 v 限制在 [lo, hi] 区间内
inline double xuClamp(double v, double lo, double hi) // 双精度钳制
{
    return v < lo ? lo : (v > hi ? hi : v); // 三目运算一次完成上下界判断
}

// 整数钳制：把 v 限制在 [lo, hi] 区间内
inline int xuClampInt(int v, int lo, int hi) // 整数钳制
{
    return v < lo ? lo : (v > hi ? hi : v); // 返回钳制后的整数
}

// 线性插值：t=0 返回 a，t=1 返回 b
inline double xuLerp(double a, double b, double t) // 双精度线性插值
{
    return a + (b - a) * t; // 标准 lerp 公式
}

// 平滑阶梯函数：在 [e0, e1] 之间平滑地从 0 过渡到 1，两端导数为 0
inline double xuSmoothStep(double e0, double e1, double x) // 平滑阶梯
{
    const double t = xuClamp((x - e0) / (e1 - e0), 0.0, 1.0); // 先归一化并钳制
    return t * t * (3.0 - 2.0 * t); // 经典 smoothstep 多项式
}

// 把 0..255 的字节值转成 0..1 的浮点值
inline double xuByteToUnit(int v) // 字节转单位值
{
    return double(v) / 255.0; // 直接除以 255
}

// 把 0..1 的浮点值转成 0..255 的字节值（四舍五入并钳制）
inline int xuUnitToByte(double v) // 单位值转字节
{
    return xuClampInt(int(std::lround(xuClamp(v, 0.0, 1.0) * 255.0)), 0, 255); // 先钳制再四舍五入
}

// sRGB 编码值（0..1）转线性光值（0..1），用于曝光、模糊等物理运算
inline double xuSrgbToLinear(double v) // sRGB 解码
{
    return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); // 分段公式
}

// 线性光值（0..1）转 sRGB 编码值（0..1）
inline double xuLinearToSrgb(double v) // sRGB 编码
{
    return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055; // 分段公式
}

// 计算亮度（Rec.709 权重，输入为 0..255）
inline double xuLuma709(int r, int g, int b) // 亮度计算
{
    return 0.2126 * r + 0.7152 * g + 0.0722 * b; // Rec.709 亮度公式
}

// 计算亮度（输入为 0..1 浮点）
inline double xuLuma709f(double r, double g, double b) // 浮点亮度
{
    return 0.2126 * r + 0.7152 * g + 0.0722 * b; // Rec.709 亮度公式
}

// 把色温（开尔文）换算成近似 RGB 乘数：基于黑体辐射的经典近似公式
inline void xuKelvinToRgb(double kelvin, double& outR, double& outG, double& outB)
{
    const double k = xuClamp(kelvin, 1000.0, 40000.0) / 100.0; // 先把开尔文除以 100
    double r = 255.0; // 红色初值
    double g = 255.0; // 绿色初值
    double b = 255.0; // 蓝色初值
    if (k <= 66.0) // 低温段公式
    {
        r = 255.0; // 低温红通道保持满值
        g = 99.4708025861 * std::log(k) - 161.1195681661; // 绿色近似
        b = (k <= 19.0) ? 0.0 : 138.5177312231 * std::log(k - 10.0) - 305.0447927307; // 蓝色近似
    }
    else // 高温段公式
    {
        r = 329.698727446 * std::pow(k - 60.0, -0.1332047592); // 红色近似
        g = 288.1221695283 * std::pow(k - 60.0, -0.0755148492); // 绿色近似
        b = 255.0; // 高温蓝通道保持满值
    }
    outR = xuClamp(r, 0.0, 255.0) / 255.0; // 归一化红
    outG = xuClamp(g, 0.0, 255.0) / 255.0; // 归一化绿
    outB = xuClamp(b, 0.0, 255.0) / 255.0; // 归一化蓝
}

// RGB 转 HSV：h 取 0..360，s/v 取 0..1
inline void xuRgbToHsv(double r, double g, double b, double& h, double& s, double& v)
{
    const double maxV = std::max(r, std::max(g, b)); // 最大通道
    const double minV = std::min(r, std::min(g, b)); // 最小通道
    const double delta = maxV - minV; // 色差
    v = maxV; // 明度就是最大通道
    s = maxV <= 1e-9 ? 0.0 : delta / maxV; // 饱和度
    if (delta <= 1e-9) // 接近灰色时色相无定义
    {
        h = 0.0; // 色相置零
        return; // 直接返回
    }
    if (maxV == r) // 最大通道是红色
        h = 60.0 * std::fmod((g - b) / delta, 6.0); // 红区色相公式
    else if (maxV == g) // 最大通道是绿色
        h = 60.0 * ((b - r) / delta + 2.0); // 绿区色相公式
    else // 最大通道是蓝色
        h = 60.0 * ((r - g) / delta + 4.0); // 蓝区色相公式
    if (h < 0.0) // 处理负角度
        h += 360.0; // 转回 0..360
}

// HSV 转 RGB：输入 h 取 0..360，s/v 取 0..1
inline void xuHsvToRgb(double h, double s, double v, double& r, double& g, double& b)
{
    h = std::fmod(h, 360.0); // 色相归一化
    if (h < 0.0) // 处理负色相
        h += 360.0; // 转回正值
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
    r = rr + m; // 加偏移得到红
    g = gg + m; // 加偏移得到绿
    b = bb + m; // 加偏移得到蓝
}

// 统一日志函数：输出到调试控制台，同时可选写入外部日志文件
void xuLog(const QString& message); // 声明日志函数

// 返回界面统一字体家族：优先使用内嵌 Noto Sans SC（保证 Linux/Android 也有中文字形），
// 没有内嵌字体时回退到 Windows 的微软雅黑。
QString xuUiFontFamily();

// -----------------------------------------------------------------------------
// 界面缩放（跨平台）
// Android 手机/平板的物理 DPI 很高，如果按固定 12 像素绘制，整个界面会显得非常小。
// 这里用全局缩放系数统一放大字体、内边距和固定高度；桌面端默认 1.0，行为不变。
// 系数可以用环境变量 XU_UI_SCALE 覆盖，也可以在“视图 → 界面缩放”里实时调整。
// -----------------------------------------------------------------------------
double xuUiScale(); // 读取当前界面缩放系数
void xuSetUiScale(double scale); // 设置界面缩放系数（自动钳制到 0.8..3.0）

// 返回“打开图片”对话框的默认目录：
// Android 优先使用公共相册目录（DCIM/Camera、Pictures），桌面使用系统图片目录。
// 旧版本直接使用 QDir::homePath()，在 Android 上那是应用私有沙盒，所以看不到照片。
QString xuDefaultPictureDirectory();

// -----------------------------------------------------------------------------
// Qt5/Qt6 鼠标坐标兼容层
// Qt6 使用 position()/globalPosition()；Qt5 使用 localPos()/screenPos()。
// 统一成两个重载函数，业务代码不再出现版本判断，触屏与鼠标事件都能正确处理。
// -----------------------------------------------------------------------------
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)                                     // Qt6 分支
inline QPointF xuPointerPos(const QMouseEvent* event) // 鼠标局部坐标
{
    return event->position(); // Qt6 新 API
}

inline QPointF xuPointerPos(const QWheelEvent* event) // 滚轮局部坐标
{
    return event->position(); // Qt6 新 API
}

inline QPointF xuPointerGlobalPos(const QMouseEvent* event) // 鼠标全局坐标
{
    return event->globalPosition(); // Qt6 新 API
}
#else                                                                            // Qt5 分支
inline QPointF xuPointerPos(const QMouseEvent* event) // 鼠标局部坐标
{
    return event->localPos(); // Qt5 API
}
inline QPointF xuPointerPos(const QWheelEvent* event) // 滚轮局部坐标
{
    return event->posF(); // Qt5 API
}
inline QPointF xuPointerGlobalPos(const QMouseEvent* event) // 鼠标全局坐标
{
    return event->screenPos(); // Qt5 API
}
#endif                                                                           // 结束版本判断


// 把 QImage 强制转换为 ARGB32 格式（统一像素布局，后续指针运算才安全）
QImage xuToArgb32(const QImage& source); // 声明格式转换

// 生成棋盘格背景（用于透明图片预览），tile 为每格像素数
QPixmap xuCheckerboard(int width, int height, int tile, const QColor& a, const QColor& b);

// 并行按行处理：把高度拆成若干条带，交给 Qt 线程池同时执行
// fn 的签名是 void(int y0, int y1)，表示处理 [y0, y1) 行
void xuParallelRows(int height, const std::function<void(int, int)>& fn, int bandsHint = 0);

// 并行处理一维区间：把 [0, count) 拆成若干部份并行执行
void xuParallelFor(int count, const std::function<void(int, int)>& fn, int bandsHint = 0);

// 返回当前可用的硬件线程数（至少为 1）
int xuHardwareThreads(); // 声明线程数查询

// 一个简单的耗时统计助手：构造时开始计时，elapsedMs 返回毫秒
class XuTimer // 计时器类
{
public:
    XuTimer() { m_timer.start(); } // 构造即开始计时
    double elapsedMs() const { return double(m_timer.nsecsElapsed()) / 1e6; } // 返回已过毫秒数
private:
    QElapsedTimer m_timer; // 内部高精度计时器
};

#endif // XU_COMMON_H                                                           // 结束包含保护