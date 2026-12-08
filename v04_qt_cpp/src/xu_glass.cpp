// -----------------------------------------------------------------------------
// xu_glass.cpp —— DWM 玻璃效果实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_glass.h"                                                           // 自身接口

#include <QLinearGradient>                                                      // 线性渐变
#include <QPainter>                                                             // 绘制
#include <QPainterPath>                                                         // 路径

#ifdef Q_OS_WIN                                                                 // 仅 Windows
#ifndef NOMINMAX                                                               // 防止 min/max 宏
#define NOMINMAX                                                               // 定义
#endif                                                                          // 结束
#include <windows.h>                                                            // Win32
#include <dwmapi.h>                                                             // DWM
#endif                                                                          // 结束

// 未文档化的 SetWindowCompositionAttribute 声明
#ifdef Q_OS_WIN                                                                 // Windows 下
namespace // 匿名
{
    // 强调策略结构（与系统 ABI 对应）
    struct AccentPolicy // 强调策略
    {
        int state; // 状态
        int flags; // 标志
        DWORD gradientColor; // 渐变颜色（AABBGGRR）
        int animationId; // 动画 id
    };

    // 组合数据
    struct CompositionData // 组合数据
    {
        int attribute; // 属性
        void* data; // 数据指针
        SIZE_T size; // 大小
    };

    // 函数指针类型
    using SetWindowCompositionAttributeFn = BOOL(WINAPI*)(HWND, CompositionData*); // 函数类型

    // 动态取函数地址
    SetWindowCompositionAttributeFn compositionFunction() // 获取函数
    {
        static SetWindowCompositionAttributeFn fn = // 静态缓存
            reinterpret_cast<SetWindowCompositionAttributeFn>(
                reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"),
                                                       "SetWindowCompositionAttribute"))); // 查找
        return fn; // 返回
    }
}
#endif                                                                          // 结束 Windows

namespace XuGlass // 命名空间
{
    // 应用模糊
    void applyBlur(QWidget* window, const QColor& tint, bool enabled, bool dark) // 应用
    {
        if (!window) // 空指针
            return; // 返回
#ifdef Q_OS_WIN                                                                 // Windows
        const HWND hwnd = reinterpret_cast<HWND>(window->winId()); // 窗口句柄
        if (!hwnd) // 无效
            return; // 返回
        if (!enabled) // 关闭模糊
        {
            AccentPolicy policy{0, 0, 0, 0}; // 状态 0 = 关闭
            CompositionData data{19, &policy, sizeof(policy)}; // WCA_ACCENT_POLICY
            if (compositionFunction()) // 有函数
                compositionFunction()(hwnd, &data); // 调用
            return; // 结束
        }
        // Win11：先尝试系统背景材质（3 = 亚克力/transient）
        int backdrop = 3; // 亚克力
        DwmSetWindowAttribute(hwnd, 38, &backdrop, sizeof(backdrop)); // 设置
        // 扩展边框到客户区，玻璃才能覆盖整个窗口
        MARGINS margins = {-1, -1, -1, -1}; // 全窗口
        DwmExtendFrameIntoClientArea(hwnd, &margins); // 调用
        // 设置深色标题栏
        BOOL darkMode = dark ? TRUE : FALSE; // 深色
        DwmSetWindowAttribute(hwnd, 20, &darkMode, sizeof(darkMode)); // 设置
        // 无论系统背景材质是否成功，都再叠一层传统亚克力策略：
        // 某些 Win11 机器关闭了“透明效果”，系统背景材质不会模糊，而这条路径仍能生效。
        AccentPolicy policy; // 策略
        policy.state = 4; // ACCENT_ENABLE_ACRYLICBLURBEHIND
        policy.flags = 2; // 允许颜色
        // 系统颜色格式为 0xAABBGGRR
        policy.gradientColor = (DWORD(tint.alpha()) << 24) | (DWORD(tint.blue()) << 16)
            | (DWORD(tint.green()) << 8) | DWORD(tint.red()); // 拼色
        policy.animationId = 0; // 无动画
        CompositionData data{19, &policy, sizeof(policy)}; // 数据
        if (compositionFunction()) // 有函数
            compositionFunction()(hwnd, &data); // 应用
        if (!compositionFunction()) // 没有函数
        {
            // 最后回退：老式模糊
            DWM_BLURBEHIND blur; // 模糊结构
            blur.dwFlags = DWM_BB_ENABLE; // 启用
            blur.fEnable = TRUE; // 打开
            blur.hRgnBlur = nullptr; // 全窗口
            blur.fTransitionOnMaximized = FALSE; // 不处理最大化
            DwmEnableBlurBehindWindow(hwnd, &blur); // 应用
        }
        // 设置窗口圆角（Win11）
        int corner = 2; // DWMWCP_ROUND
        DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner)); // 设置
#else                                                                           // 非 Windows
        Q_UNUSED(tint) // 未使用
        Q_UNUSED(dark) // 未使用
#endif                                                                          // 结束
    }

    // 圆角
    void applyRoundedCorners(QWidget* window) // 圆角
    {
#ifdef Q_OS_WIN                                                                 // Windows
        if (!window) // 空
            return; // 返回
        const HWND hwnd = reinterpret_cast<HWND>(window->winId()); // 句柄
        int corner = 2; // 圆角
        DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner)); // 设置
#else                                                                           // 非 Windows
        Q_UNUSED(window) // 未使用
#endif                                                                          // 结束
    }

    // 深色标题栏
    void setDarkTitleBar(QWidget* window, bool dark) // 深色标题栏
    {
#ifdef Q_OS_WIN                                                                 // Windows
        if (!window) // 空
            return; // 返回
        const HWND hwnd = reinterpret_cast<HWND>(window->winId()); // 句柄
        BOOL value = dark ? TRUE : FALSE; // 值
        DwmSetWindowAttribute(hwnd, 20, &value, sizeof(value)); // 设置
#else                                                                           // 非 Windows
        Q_UNUSED(window) // 未使用
        Q_UNUSED(dark) // 未使用
#endif                                                                          // 结束
    }

    // 去系统边框
    void removeSystemBorder(QWidget* window) // 去边框
    {
#ifdef Q_OS_WIN                                                                 // Windows
        if (!window) // 空
            return; // 返回
        const HWND hwnd = reinterpret_cast<HWND>(window->winId()); // 句柄
        int border = 0; // 无边框颜色
        DwmSetWindowAttribute(hwnd, 34, &border, sizeof(border)); // DWMWA_BORDER_COLOR
#else                                                                           // 非 Windows
        Q_UNUSED(window) // 未使用
#endif                                                                          // 结束
    }

    // 绘制玻璃层
    void paintGlass(QWidget* widget, const QColor& panel, const QColor& border, int radius) // 绘制
    {
        if (!widget) // 空
            return; // 返回
        QPainter painter(widget); // 画笔
        painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
        QPainterPath path; // 路径
        const QRectF frame = QRectF(widget->rect()).adjusted(0.5, 0.5, -0.5, -0.5); // 内缩半像素
        path.addRoundedRect(frame, radius, radius); // 圆角矩形
        painter.fillPath(path, panel); // 半透明底色
        // 顶部高光
        QLinearGradient gradient(frame.topLeft(), frame.bottomLeft()); // 垂直渐变
        gradient.setColorAt(0.0, QColor(255, 255, 255, 40)); // 顶部亮
        gradient.setColorAt(0.35, QColor(255, 255, 255, 6)); // 中上部
        gradient.setColorAt(1.0, QColor(0, 0, 0, 10)); // 底部微暗
        painter.fillPath(path, gradient); // 填充
        painter.setPen(QPen(border, 1.0)); // 描边
        painter.drawPath(path); // 画描边
    }
}