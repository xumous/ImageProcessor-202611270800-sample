// -----------------------------------------------------------------------------
// XuCommon.cpp —— 公共基础工具实现
// 作者：徐某
// 徐某说：这些函数小得像螺丝钉，但少了任何一颗，整台机器都会咯吱响。
// -----------------------------------------------------------------------------
#include "XuCommon.h"                                                          // 引入自身声明

#include <shlobj.h>                                                            // SHGetFolderPath 等外壳 API
#include <cwctype>                                                             // towlower
#include <fstream>                                                             // 文件流（备用）
#include <sstream>                                                             // 字符串流
#include <iomanip>                                                             // 时间格式化

namespace xu
{
    // 进入 xu 命名空间

    // 全局日志锁：多个渲染线程一起写日志时，谁也别想踩谁的字。
    static std::mutex g_logMutex; // 日志互斥锁

    // UTF-8 转宽字符：MultiByteToWideChar 是最稳的官方路径。
    std::wstring utf8ToWide(const std::string& text) // UTF-8→UTF-16
    {
        if (text.empty()) // 空串直接返回
            return std::wstring(); // 空宽串
        const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), int(text.size()), nullptr, 0); // 先问长度
        if (size <= 0) // 失败
            return std::wstring(); // 返回空
        std::wstring out(size_t(size), L'\0'); // 分配缓冲
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), int(text.size()), &out[0], size); // 真正转换
        return out; // 返回宽串
    }

    // 宽字符转 UTF-8：JSON 与日志统一用 UTF-8，跨语言才不会乱码。
    std::string wideToUtf8(const std::wstring& text) // UTF-16→UTF-8
    {
        if (text.empty()) // 空串
            return std::string(); // 返回空
        const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), nullptr, 0, nullptr, nullptr);
        // 问长度
        if (size <= 0) // 失败
            return std::string(); // 空
        std::string out(size_t(size), '\0'); // 分配
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), &out[0], size, nullptr, nullptr); // 转换
        return out; // 返回
    }

    // UTF-8 格式化：先 vsnprintf 到临时缓冲，再转宽串交给调用方。
    std::string formatUtf8(const char* fmt, ...) // UTF-8 格式化
    {
        char buffer[4096]; // 固定缓冲，状态栏文本足够
        va_list args; // 可变参数
        va_start(args, fmt); // 开始
        std::vsnprintf(buffer, sizeof(buffer), fmt, args); // 格式化
        va_end(args); // 结束
        return std::string(buffer); // 返回
    }

    // 宽字符格式化：用 vswprintf_s 保证不会越界。
    std::wstring formatWide(const wchar_t* fmt, ...) // 宽字符格式化
    {
        wchar_t buffer[4096]; // 宽字符缓冲
        va_list args; // 可变参数
        va_start(args, fmt); // 开始
        vswprintf_s(buffer, sizeof(buffer) / sizeof(wchar_t), fmt, args); // 安全格式化
        va_end(args); // 结束
        return std::wstring(buffer); // 返回
    }

    // 写日志：控制台看不见就写文件，徐某调试时靠它找回无数个深夜。
    void logLine(const std::wstring& message) // 写日志
    {
        std::lock_guard<std::mutex> lock(g_logMutex); // 加锁
        const std::wstring dir = joinPath(userDataDir(), L"logs"); // 日志目录
        ensureDir(dir); // 确保存在
        const std::wstring path = joinPath(dir, L"xu_vision.log"); // 日志文件
        HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, // 以追加方式打开
                                  nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) // 打开失败
            return; // 静默返回，日志不能拖垮主程序
        const std::wstring line = nowIsoString() + L"  " + message + L"\r\n"; // 拼一行
        const std::string utf8 = wideToUtf8(line); // 转 UTF-8
        DWORD written = 0; // 实际写入
        WriteFile(file, utf8.data(), DWORD(utf8.size()), &written, nullptr); // 写入
        CloseHandle(file); // 关闭
    }

    // 并行按行：把高度切成 bands 段，每段一个线程；图太小时串行反而更快。
    void parallelRows(int height, const std::function<void(int, int)>& fn, int threadsHint) // 按行并行
    {
        if (height <= 0 || !fn) // 参数无效
            return; // 直接返回
        int threads = threadsHint > 0 ? threadsHint : hardwareThreads(); // 线程数
        threads = clampi(threads, 1, 64); // 别开太多
        if (height < 64 || threads == 1) // 小图串行
        {
            fn(0, height); // 一次跑完
            return; // 返回
        }
        const int bands = clampi(threads * 2, 1, height); // 段数
        std::vector<std::thread> pool; // 线程池
        pool.reserve(size_t(bands)); // 预留
        for (int i = 0; i < bands; ++i) // 每段一个线程
        {
            const int y0 = int(int64_t(height) * i / bands); // 起
            const int y1 = int(int64_t(height) * (i + 1) / bands); // 止
            pool.emplace_back([&fn, y0, y1]() { fn(y0, y1); }); // 启动
        }
        for (std::thread& t : pool) // 等所有线程
            t.join(); // 汇合
    }

    // 硬件线程数：留一点余量给系统，别把 CPU 吃干抹净。
    int hardwareThreads() // 线程数
    {
        const unsigned n = std::thread::hardware_concurrency(); // 标准查询
        return n > 0 ? int(n) : 1; // 至少 1
    }

    // 用户数据目录：%USERPROFILE%\XuVisionStudio，所有设置/预设/日志都在这儿。
    std::wstring userDataDir() // 用户目录
    {
        wchar_t profile[MAX_PATH] = {0}; // 用户目录缓冲
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, profile))) // 取用户目录
            return joinPath(profile, L"XuVisionStudio"); // 拼接
        return L"XuVisionStudio"; // 兜底相对目录
    }

    // EXE 目录：用于定位图标等随包资源。
    std::wstring exeDir() // 程序目录
    {
        wchar_t path[MAX_PATH] = {0}; // 路径缓冲
        GetModuleFileNameW(nullptr, path, MAX_PATH); // 取自身路径
        std::wstring text(path); // 转宽串
        const size_t pos = text.find_last_of(L"\\/"); // 找最后分隔符
        return pos == std::wstring::npos ? std::wstring(L".") : text.substr(0, pos); // 返回目录
    }

    // 拼接路径：中间补一个反斜杠，除非已经有了。
    std::wstring joinPath(const std::wstring& a, const std::wstring& b) // 拼接
    {
        if (a.empty()) // 前为空
            return b; // 返回后
        if (b.empty()) // 后为空
            return a; // 返回前
        if (a.back() == L'\\' || a.back() == L'/') // 已有分隔符
            return a + b; // 直接拼
        return a + L"\\" + b; // 补分隔符
    }

    // 创建目录：逐级创建，失败也不吵，后面写文件自然会报错。
    bool ensureDir(const std::wstring& dir) // 创建目录
    {
        if (dir.empty()) // 空路径
            return false; // 失败
        const int result = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); // 外壳 API 逐级创建
        return result == ERROR_SUCCESS || result == ERROR_ALREADY_EXISTS; // 成功或已存在
    }

    // 文件是否存在。
    bool fileExists(const std::wstring& path) // 存在性
    {
        const DWORD attr = GetFileAttributesW(path.c_str()); // 取属性
        return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0; // 是文件
    }

    // 取文件名。
    std::wstring fileNameOf(const std::wstring& path) // 文件名
    {
        const size_t pos = path.find_last_of(L"\\/"); // 找分隔符
        return pos == std::wstring::npos ? path : path.substr(pos + 1); // 截取
    }

    // 取主名（去扩展名）。
    std::wstring baseNameOf(const std::wstring& path) // 主名
    {
        std::wstring name = fileNameOf(path); // 先取文件名
        const size_t pos = name.find_last_of(L'.'); // 找点
        return pos == std::wstring::npos ? name : name.substr(0, pos); // 去掉扩展名
    }

    // 取小写扩展名（不含点）。
    std::wstring extensionOf(const std::wstring& path) // 扩展名
    {
        std::wstring name = fileNameOf(path); // 文件名
        const size_t pos = name.find_last_of(L'.'); // 找点
        if (pos == std::wstring::npos) // 没有扩展名
            return std::wstring(); // 空
        return lowerOf(name.substr(pos + 1)); // 转小写
    }

    // 转小写：只处理 ASCII，路径扩展名够用了。
    std::wstring lowerOf(std::wstring text) // 转小写
    {
        for (wchar_t& ch : text) // 遍历
            ch = wchar_t(towlower(ch)); // 逐字符
        return text; // 返回
    }

    // 日期 yyyyMMdd。
    std::wstring nowDateString() // 日期
    {
        SYSTEMTIME st; // 系统时间
        GetLocalTime(&st); // 取本地时间
        return formatWide(L"%04d%02d%02d", st.wYear, st.wMonth, st.wDay); // 格式化
    }

    // 时间 HHmmss。
    std::wstring nowTimeString() // 时间
    {
        SYSTEMTIME st; // 系统时间
        GetLocalTime(&st); // 取本地
        return formatWide(L"%02d%02d%02d", st.wHour, st.wMinute, st.wSecond); // 格式化
    }

    // ISO 时间戳：日志头部用。
    std::wstring nowIsoString() // ISO 时间
    {
        SYSTEMTIME st; // 系统时间
        GetLocalTime(&st); // 取本地
        return formatWide(L"%04d-%02d-%02d %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay,
                          st.wHour, st.wMinute, st.wSecond); // 格式化
    }

    // 计时器构造。
    Timer::Timer() // 构造
    {
        QueryPerformanceFrequency(&m_freq); // 取频率
        QueryPerformanceCounter(&m_start); // 记起点
    }

    // 计时器经过毫秒。
    double Timer::elapsedMs() const // 经过毫秒
    {
        LARGE_INTEGER now; // 当前计数
        QueryPerformanceCounter(&now); // 读取
        return double(now.QuadPart - m_start.QuadPart) * 1000.0 / double(m_freq.QuadPart); // 换算毫秒
    }

    // 读二进制文件。
    bool readFileBytes(const std::wstring& path, std::vector<uint8_t>& data) // 读二进制
    {
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, // 打开
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) // 失败
            return false; // 返回
        LARGE_INTEGER size; // 文件大小
        if (!GetFileSizeEx(file, &size) || size.QuadPart > 512LL * 1024 * 1024) // 太大也不读
        {
            CloseHandle(file); // 关闭
            return false; // 失败
        }
        data.resize(size_t(size.QuadPart)); // 分配
        DWORD read = 0; // 已读
        const bool ok = size.QuadPart == 0 // 空文件
            || (ReadFile(file, data.data(), DWORD(data.size()), &read, nullptr) && read == data.size()); // 读
        CloseHandle(file); // 关闭
        return ok; // 返回
    }

    // 写二进制文件：先确保目录存在。
    bool writeFileBytes(const std::wstring& path, const std::vector<uint8_t>& data) // 写二进制
    {
        const size_t pos = path.find_last_of(L"\\/"); // 找目录
        if (pos != std::wstring::npos) // 有目录
            ensureDir(path.substr(0, pos)); // 创建
        HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, // 创建/覆盖
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) // 失败
            return false; // 返回
        DWORD written = 0; // 已写
        const bool ok = data.empty() // 空数据
            || (WriteFile(file, data.data(), DWORD(data.size()), &written, nullptr) && written == data.size()); // 写
        CloseHandle(file); // 关闭
        return ok; // 返回
    }

    // 读 UTF-8 文本。
    bool readFileText(const std::wstring& path, std::string& text) // 读文本
    {
        std::vector<uint8_t> data; // 字节
        if (!readFileBytes(path, data)) // 读取失败
            return false; // 返回
        text.assign(reinterpret_cast<const char*>(data.data()), data.size()); // 转字符串
        return true; // 成功
    }

    // 写 UTF-8 文本。
    bool writeFileText(const std::wstring& path, const std::string& text) // 写文本
    {
        std::vector<uint8_t> data(text.begin(), text.end()); // 转字节
        return writeFileBytes(path, data); // 复用
    }

    // 消息框。
    void messageBox(HWND owner, const std::wstring& text, const std::wstring& title) // 消息框
    {
        MessageBoxW(owner, text.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION); // 显示
    }

    // 是/否消息框。
    int messageBoxYesNo(HWND owner, const std::wstring& text, const std::wstring& title) // 是/否
    {
        return MessageBoxW(owner, text.c_str(), title.c_str(), MB_YESNO | MB_ICONQUESTION); // 返回选择
    }
} // namespace xu                                                                 // 命名空间结束