// -----------------------------------------------------------------------------
// main.cpp —— 光影工坊 XuVision Studio（C++/Win32）入口
// 作者：徐某
// 徐某把入口写得很窄：要么打开窗口，要么在命令行里安静地跑自检与 LUT。
// 他说，程序的第一行和最后一行都应该干净，像一条刚洗过的胶片。
// -----------------------------------------------------------------------------
#include "XuCommon.h"                                                         // 公共
#include "XuEngine.h"                                                         // 引擎
#include "XuIO.h"                                                             // 读写
#include "XuUi.h"                                                             // 界面

#include <cstdio>                                                             // printf
#include <fcntl.h>                                                            // _O_U8TEXT
#include <io.h>                                                               // _setmode
#include <shellapi.h>                                                         // CommandLineToArgvW

using namespace xu; // 使用命名空间

// 自检参数：与 C# 版完全一致（电影青橙 + 完整胶片链）。
static Params selfTestParams() // 自检参数
{
    Params p; // 默认
    p.contrast = 18.0; // 对比
    p.highlights = -25.0; // 高光
    p.shadows = 18.0; // 阴影
    p.saturation = -8.0; // 饱和
    p.filmStock = "kodak_portra_400"; // 胶片
    p.filmStrength = 0.6; // 强度
    p.grainEnabled = true; // 颗粒
    p.grainAmount = 14.0; // 颗粒量
    p.vignetteEnabled = true; // 暗角
    p.vignetteAmount = 22.0; // 暗角强度
    p.splitToneEnabled = true; // 分离色调
    p.splitShadowHue = 200.0;
    p.splitShadowSat = 22.0; // 阴影
    p.splitHighlightHue = 35.0;
    p.splitHighlightSat = 18.0; // 高光
    return p; // 返回
}

// 附加控制台：Windows 子系统程序在命令行运行时也能看到输出。
static void attachConsole() // 控制台
{
    HANDLE existing = GetStdHandle(STD_OUTPUT_HANDLE); // 现有标准输出
    if (existing && existing != INVALID_HANDLE_VALUE) return; // 已重定向，保留
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) // 附加父控制台
        return; // 没有控制台就不强行新建
    FILE* fp = nullptr; // 文件
    freopen_s(&fp, "CONOUT$", "w", stdout); // 标准输出
    freopen_s(&fp, "CONOUT$", "w", stderr); // 标准错误
}

// 异常日志。
static LONG WINAPI crashHandler(EXCEPTION_POINTERS* info) // 崩溃处理
{
    logLine(L"未处理异常，代码 " + std::to_wstring(info->ExceptionRecord->ExceptionCode)); // 日志
    return EXCEPTION_EXECUTE_HANDLER; // 结束进程
}

// 字符串参数转宽字符。
static std::vector<std::wstring> arguments() // 参数
{
    int argc = 0; // 数量
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc); // 解析
    std::vector<std::wstring> list; // 结果
    for (int i = 0; i < argc; ++i) list.push_back(argv[i]); // 收集
    if (argv) LocalFree(argv); // 释放
    return list; // 返回
}

// 入口。
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) // WinMain
{
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) // 高 DPI 感知
        SetProcessDPIAware(); // 旧系统兜底
    SetUnhandledExceptionFilter(crashHandler); // 崩溃日志
    Gdiplus::GdiplusStartupInput input; // GDI+
    ULONG_PTR token = 0; // 令牌
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) // 启动
        return 3; // 失败
    const std::vector<std::wstring> args = arguments(); // 参数
    int exitCode = 0; // 返回码
    if (args.size() >= 4 && args[1] == L"--self-test") // 自检
    {
        attachConsole(); // 控制台
        const std::wstring inPath = args[2]; // 输入
        const std::wstring outPath = args[3]; // 输出
        const bool sixteen = args.size() >= 5 && args[4] == L"--16bit"; // 16 位
        std::wstring error; // 错误
        const Bitmap source = loadImage(inPath, &error); // 读取
        if (source.empty()) // 失败
        {
            std::printf("SELF_TEST_FAIL %s\n", wideToUtf8(error).c_str()); // 输出
            exitCode = 2; // 失败
        }
        else // 成功
        {
            const Params p = selfTestParams(); // 参数
            const Bitmap rendered = Engine::renderPipeline(source, p, false); // 渲染
            bool ok = false; // 结果
            if (sixteen) // 16 位 TIFF
                ok = writeTiff(rendered, outPath, 16, &error); // 手写
            else // 常规
                ok = saveImage(rendered, outPath, 95, &error, false, false); // 保存
            if (ok) // 成功
            {
                const std::string line = "SELF_TEST_OK " + wideToUtf8(outPath) + " "
                    + std::to_string(rendered.width) + "x" + std::to_string(rendered.height); // 输出行
                std::printf("%s\n", line.c_str()); // 打印
                logLine(L"自检通过：" + outPath); // 日志
            }
            else // 失败
            {
                std::printf("SELF_TEST_FAIL %s\n", wideToUtf8(error).c_str()); // 输出
                exitCode = 2; // 失败
            }
        }
    }
    else if (args.size() >= 3 && args[1] == L"--lut-test") // LUT
    {
        attachConsole(); // 控制台
        const std::wstring path = args[2]; // 输出
        std::wstring error; // 错误
        const Params p = selfTestParams(); // 参数
        const bool ok = exportCubeLut(p, path, 33, &error); // 烘焙
        if (ok) // 成功
        {
            std::printf("LUT_TEST_OK %s\n", wideToUtf8(path).c_str()); // 输出
            logLine(L"LUT 导出通过：" + path); // 日志
        }
        else // 失败
        {
            std::printf("LUT_TEST_FAIL %s\n", wideToUtf8(error).c_str()); // 输出
            exitCode = 1; // 失败
        }
    }
    else // GUI
    {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); // COM
        const std::wstring initial = args.size() >= 2 ? args[1] : std::wstring(); // 启动文件
        exitCode = App::run(instance, initial); // 运行
        CoUninitialize(); // 清理
    }
    Gdiplus::GdiplusShutdown(token); // 关闭 GDI+
    return exitCode; // 返回
}