// =============================================================================
// xu_launcher.c —— 光影工坊 XuVision Studio 的单文件启动器（Win32 / C）
// 作者：徐某
// 说明：本 EXE 与 XuVisionStudio_PHP_runtime/ 同级。它只做四件事：
//       1) 找到 runtime\php\php.exe 与 runtime\app；
//       2) 挑一个空闲端口，启动 `php -S 127.0.0.1:端口 -t app`；
//       3) 等端口可用后用默认浏览器打开；
//       4) 常驻一个小窗口，提供“打开浏览器 / 打开数据目录 / 退出”。
//       所有内容只在 EXE 同级目录，绝不写系统目录。
//       编译：gcc -O2 -mwindows -static -o XuVisionStudio_PHP.exe xu_launcher.c res.o -lws2_32 -lshell32 -luser32 -lgdi32
// =============================================================================

#define WIN32_LEAN_AND_MEAN // 减少 Windows.h 的负担
#define _WIN32_WINNT 0x0601 // Windows 7 以上
#include <windows.h> // Win32 API
#include <winsock2.h> // 端口检测
#include <ws2tcpip.h> // sockaddr_in
#include <shellapi.h> // ShellExecuteW
#include <stdio.h> // swprintf
#include <wchar.h> // 宽字符

#pragma comment(lib, "ws2_32.lib") // MSVC 用；gcc 用 -lws2_32
#pragma comment(lib, "shell32.lib") // ShellExecute

// 控件与消息常量。
#define ID_OPEN 1001 // 打开浏览器
#define ID_FOLDER 1002 // 打开数据目录
#define ID_EXIT 1003 // 退出
#define WM_APP_READY (WM_APP + 1) // 服务已就绪
#define WM_APP_FAIL (WM_APP + 2) // 服务启动失败

// 全局状态。
static HWND g_hwnd = NULL; // 主窗口
static HANDLE g_proc = NULL; // PHP 进程
static DWORD g_pid = 0; // PHP 进程号
static int g_port = 0; // 端口
static BOOL g_ready = FALSE; // 是否就绪
static BOOL g_failed = FALSE; // 是否失败
static BOOL g_no_browser = FALSE; // 是否禁止自动开浏览器
static int g_force_port = 0; // 命令行指定端口
static wchar_t g_exe_dir[MAX_PATH]; // EXE 目录
static wchar_t g_runtime[MAX_PATH]; // 运行时目录
static wchar_t g_php[MAX_PATH]; // php.exe
static wchar_t g_app[MAX_PATH]; // app 目录
static wchar_t g_log[MAX_PATH]; // 日志文件
static wchar_t g_url[128]; // 访问地址
static wchar_t g_status[1024]; // 状态文字
static HFONT g_font_title = NULL; // 标题字体
static HFONT g_font_text = NULL; // 正文字体
static HFONT g_font_small = NULL; // 小字体

// 取 EXE 所在目录（不带最后的反斜杠）。
static void GetExeDir(wchar_t* out, DWORD count)
{
    GetModuleFileNameW(NULL, out, count); // 当前 EXE 全路径
    wchar_t* slash = wcsrchr(out, L'\\'); // 最后一个反斜杠
    if (slash) *slash = 0; // 截断
}

// 拼接路径：dir + L"\\" + name。
static void JoinPath(wchar_t* out, DWORD count, const wchar_t* dir, const wchar_t* name)
{
    swprintf(out, count, L"%s\\%s", dir, name); // 安全拼接
}

// 判断文件是否存在。
static BOOL FileExists(const wchar_t* path)
{
    DWORD attr = GetFileAttributesW(path); // 属性
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY); // 是文件
}

// 判断目录是否存在。
static BOOL DirExists(const wchar_t* path)
{
    DWORD attr = GetFileAttributesW(path); // 属性
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY); // 是目录
}

// 创建一个空闲的本地端口。
static int FindFreePort(void)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); // TCP
    if (s == INVALID_SOCKET) return 8765; // 兜底
    struct sockaddr_in addr; // 地址
    ZeroMemory(&addr, sizeof(addr)); // 清零
    addr.sin_family = AF_INET; // IPv4
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // 127.0.0.1
    addr.sin_port = 0; // 让系统挑
    int port = 8765; // 兜底
    if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) == 0)
    {
        // 绑定
        int len = sizeof(addr); // 长度
        if (getsockname(s, (struct sockaddr*)&addr, &len) == 0) port = ntohs(addr.sin_port); // 取端口
    }
    closesocket(s); // 关闭
    return port; // 返回
}

// 检测端口是否可连接。
static BOOL PortReady(int port)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); // TCP
    if (s == INVALID_SOCKET) return FALSE; // 失败
    struct sockaddr_in addr; // 地址
    ZeroMemory(&addr, sizeof(addr)); // 清零
    addr.sin_family = AF_INET; // IPv4
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // 本地
    addr.sin_port = htons((unsigned short)port); // 端口
    u_long nonblock = 1; // 非阻塞
    ioctlsocket(s, FIONBIO, &nonblock); // 设置
    int rc = connect(s, (struct sockaddr*)&addr, sizeof(addr)); // 连接
    if (rc == 0)
    {
        closesocket(s);
        return TRUE;
    } // 立刻成功
    if (WSAGetLastError() != WSAEWOULDBLOCK)
    {
        closesocket(s);
        return FALSE;
    } // 失败
    fd_set wfds;
    FD_ZERO(&wfds);
    FD_SET(s, &wfds); // 写集合
    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 200000; // 200ms
    rc = select((int)s + 1, NULL, &wfds, NULL, &tv); // 等待
    BOOL ok = FALSE; // 结果
    if (rc > 0 && FD_ISSET(s, &wfds))
    {
        // 可写
        int err = 0;
        int len = sizeof(err); // 错误码
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&err, &len); // 取错误
        ok = (err == 0); // 成功
    }
    closesocket(s); // 关闭
    return ok; // 返回
}

// 启动 PHP 服务器线程。
static DWORD WINAPI ServerThread(LPVOID param)
{
    (void)param; // 未使用
    int port = g_force_port > 0 ? g_force_port : FindFreePort(); // 端口
    g_port = port; // 保存
    swprintf(g_url, 128, L"http://127.0.0.1:%d/", port); // 地址
    SECURITY_ATTRIBUTES sa; // 安全属性
    ZeroMemory(&sa, sizeof(sa)); // 清零
    sa.nLength = sizeof(sa); // 长度
    sa.bInheritHandle = TRUE; // 允许子进程继承
    HANDLE log = CreateFileW(g_log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, NULL); // 日志
    if (log == INVALID_HANDLE_VALUE) log = NULL; // 失败就不重定向
    STARTUPINFOW si; // 启动信息
    ZeroMemory(&si, sizeof(si)); // 清零
    si.cb = sizeof(si); // 大小
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; // 重定向
    si.wShowWindow = SW_HIDE; // 隐藏控制台
    si.hStdOutput = log ? log : GetStdHandle(STD_OUTPUT_HANDLE); // 标准输出
    si.hStdError = log ? log : GetStdHandle(STD_ERROR_HANDLE); // 标准错误
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE); // 标准输入
    wchar_t cmd[2048]; // 命令行
    swprintf(cmd, 2048, L"\"%s\" -c \"%s\\php\" -S 127.0.0.1:%d -t \"%s\"", g_php, g_runtime, port, g_app);
    // 命令（-c 给目录，cli-server 才会加载 php.ini）
    PROCESS_INFORMATION pi; // 进程信息
    ZeroMemory(&pi, sizeof(pi)); // 清零
    BOOL ok = CreateProcessW(g_php, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, g_runtime, &si, &pi); // 启动
    if (log) CloseHandle(log); // 父进程关闭句柄
    if (!ok)
    {
        // 失败
        g_failed = TRUE; // 标记
        swprintf(g_status, 1024, L"无法启动 PHP（错误码 %lu）。\n请确认 runtime\\php\\php.exe 存在。", GetLastError()); // 状态
        PostMessageW(g_hwnd, WM_APP_FAIL, 0, 0); // 通知界面
        return 1; // 结束
    }
    g_proc = pi.hProcess; // 进程句柄
    g_pid = pi.dwProcessId; // 进程号
    CloseHandle(pi.hThread); // 线程句柄不用
    for (int i = 0; i < 200; i++)
    {
        // 最多 20 秒
        if (PortReady(port))
        {
            // 端口可用
            g_ready = TRUE; // 标记
            swprintf(g_status, 1024, L"服务已就绪 · 端口 %d · PHP 进程 %lu", port, (unsigned long)g_pid); // 状态
            PostMessageW(g_hwnd, WM_APP_READY, 0, 0); // 通知
            if (!g_no_browser) ShellExecuteW(NULL, L"open", g_url, NULL, NULL, SW_SHOWNORMAL); // 打开浏览器
            return 0; // 成功
        }
        Sleep(100); // 等 100ms
    }
    g_failed = TRUE; // 超时
    swprintf(g_status, 1024, L"PHP 服务在 20 秒内没有就绪。\n请查看日志：%s", g_log); // 状态
    PostMessageW(g_hwnd, WM_APP_FAIL, 0, 0); // 通知
    return 1; // 失败
}

// 打开数据目录。
static void OpenDataFolder(void)
{
    wchar_t dir[MAX_PATH]; // 目录
    JoinPath(dir, MAX_PATH, g_app, L"data"); // app\\data
    if (!DirExists(dir)) CreateDirectoryW(dir, NULL); // 不存在就建
    ShellExecuteW(NULL, L"open", dir, NULL, NULL, SW_SHOWNORMAL); // 资源管理器
}

// 绘制主窗口。
static void PaintWindow(HWND hwnd)
{
    PAINTSTRUCT ps; // 绘制
    HDC dc = BeginPaint(hwnd, &ps); // 开始
    RECT rc;
    GetClientRect(hwnd, &rc); // 客户区
    HBRUSH bg = CreateSolidBrush(RGB(14, 19, 28)); // 背景
    FillRect(dc, &rc, bg);
    DeleteObject(bg); // 填充
    SetBkMode(dc, TRANSPARENT); // 透明背景
    RECT title = {24, 18, rc.right - 24, 54}; // 标题区
    SelectObject(dc, g_font_title); // 标题字体
    SetTextColor(dc, RGB(244, 198, 120)); // 金色
    DrawTextW(dc, L"光影工坊 XuVision Studio · PHP", -1, &title, DT_LEFT | DT_SINGLELINE | DT_VCENTER); // 标题
    RECT sub = {24, 54, rc.right - 24, 78}; // 副标题
    SelectObject(dc, g_font_small); // 小字体
    SetTextColor(dc, RGB(150, 172, 200)); // 灰蓝
    DrawTextW(dc, L"单文件启动器 · 作者：徐某 · 运行时全部在 EXE 同级目录", -1, &sub, DT_LEFT | DT_SINGLELINE); // 副标题
    RECT status = {24, 88, rc.right - 24, 146}; // 状态区
    SelectObject(dc, g_font_text); // 正文字体
    SetTextColor(dc, g_failed ? RGB(255, 140, 140) : (g_ready ? RGB(140, 235, 170) : RGB(220, 230, 245))); // 状态色
    DrawTextW(dc, g_status, -1, &status, DT_LEFT | DT_WORDBREAK); // 状态
    RECT url = {24, 150, rc.right - 24, 176}; // 地址
    SelectObject(dc, g_font_text); // 字体
    SetTextColor(dc, RGB(120, 184, 255)); // 蓝色
    DrawTextW(dc, g_ready ? g_url : L"等待服务启动…", -1, &url, DT_LEFT | DT_SINGLELINE | DT_VCENTER); // 地址
    RECT note = {24, 228, rc.right - 24, 280}; // 底部说明
    SelectObject(dc, g_font_small); // 小字体
    SetTextColor(dc, RGB(140, 160, 185)); // 灰
    DrawTextW(dc, L"关闭本窗口即停止 PHP 服务；所有上传、导出与预设都在 runtime\\app\\data 内，绝不写系统目录。", -1, &note,
              DT_LEFT | DT_WORDBREAK); // 说明
    EndPaint(hwnd, &ps); // 结束
}

// 主窗口过程。
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    // 分发
    case WM_CREATE:
        {
            // 创建
            g_font_title = CreateFontW(-26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                                       L"Microsoft YaHei UI"); // 标题字体
            g_font_text = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                      CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                                      L"Microsoft YaHei UI"); // 正文字体
            g_font_small = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                                       L"Microsoft YaHei UI"); // 小字体
            CreateWindowW(L"BUTTON", L"打开浏览器", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 24, 184, 128, 34, hwnd,
                          (HMENU)ID_OPEN, NULL, NULL); // 按钮
            CreateWindowW(L"BUTTON", L"打开数据目录", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 164, 184, 136, 34, hwnd,
                          (HMENU)ID_FOLDER, NULL, NULL); // 按钮
            CreateWindowW(L"BUTTON", L"退出", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 312, 184, 96, 34, hwnd,
                          (HMENU)ID_EXIT, NULL, NULL); // 按钮
            SendMessageW(GetDlgItem(hwnd, ID_OPEN), WM_SETFONT, (WPARAM)g_font_text, TRUE); // 按钮字体
            SendMessageW(GetDlgItem(hwnd, ID_FOLDER), WM_SETFONT, (WPARAM)g_font_text, TRUE); // 按钮字体
            SendMessageW(GetDlgItem(hwnd, ID_EXIT), WM_SETFONT, (WPARAM)g_font_text, TRUE); // 按钮字体
            SetTimer(hwnd, 1, 1000, NULL); // 每秒检查进程
            return 0; // 成功
        }
    case WM_PAINT: // 绘制
        PaintWindow(hwnd); // 画
        return 0; // 完成
    case WM_APP_READY: // 就绪
    case WM_APP_FAIL: // 失败
        InvalidateRect(hwnd, NULL, TRUE); // 重画
        return 0; // 完成
    case WM_TIMER: // 定时
        if (g_proc && WaitForSingleObject(g_proc, 0) == WAIT_OBJECT_0)
        {
            // PHP 退出
            g_ready = FALSE;
            g_failed = TRUE; // 标记
            swprintf(g_status, 1024, L"PHP 进程已退出。请关闭本窗口后重新启动。"); // 状态
            KillTimer(hwnd, 1); // 停止
            InvalidateRect(hwnd, NULL, TRUE); // 重画
        }
        return 0; // 完成
    case WM_COMMAND: // 按钮
        if (LOWORD(wp) == ID_OPEN)
        {
            if (g_ready) ShellExecuteW(NULL, L"open", g_url, NULL, NULL, SW_SHOWNORMAL);
            else MessageBoxW(hwnd, L"服务还没有就绪。", L"提示", MB_OK | MB_ICONINFORMATION);
        } // 浏览器
        else if (LOWORD(wp) == ID_FOLDER) OpenDataFolder(); // 数据目录
        else if (LOWORD(wp) == ID_EXIT) DestroyWindow(hwnd); // 退出
        return 0; // 完成
    case WM_CLOSE: // 关闭
        DestroyWindow(hwnd); // 销毁
        return 0; // 完成
    case WM_DESTROY: // 销毁
        if (g_proc)
        {
            TerminateProcess(g_proc, 0);
            CloseHandle(g_proc);
            g_proc = NULL;
        } // 结束 PHP
        if (g_font_title) DeleteObject(g_font_title); // 释放字体
        if (g_font_text) DeleteObject(g_font_text); // 释放字体
        if (g_font_small) DeleteObject(g_font_small); // 释放字体
        PostQuitMessage(0); // 退出消息循环
        return 0; // 完成
    }
    return DefWindowProcW(hwnd, msg, wp, lp); // 默认
}

// 程序入口（GUI）。
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmdline, int show)
{
    (void)prev;
    (void)show; // 未使用
    // 解析命令行：--no-browser、--port=NNN。
    int argc = 0; // 参数数
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc); // 解析
    for (int i = 1; i < argc; i++)
    {
        // 遍历
        if (!wcscmp(argv[i], L"--no-browser")) g_no_browser = TRUE; // 不自动开浏览器
        else if (!wcsncmp(argv[i], L"--port=", 7)) g_force_port = _wtoi(argv[i] + 7); // 指定端口
    }
    if (argv) LocalFree(argv); // 释放
    GetExeDir(g_exe_dir, MAX_PATH); // EXE 目录
    JoinPath(g_runtime, MAX_PATH, g_exe_dir, L"XuVisionStudio_PHP_runtime"); // 运行时
    JoinPath(g_php, MAX_PATH, g_runtime, L"php\\php.exe"); // PHP
    JoinPath(g_app, MAX_PATH, g_runtime, L"app"); // app
    JoinPath(g_log, MAX_PATH, g_runtime, L"logs\\server.log"); // 日志
    if (!FileExists(g_php) || !DirExists(g_app))
    {
        // 检查释放
        wchar_t msg[1200]; // 提示
        swprintf(msg, 1200, L"缺少运行时：\n%s\n\n请把 XuVisionStudio_PHP_runtime 文件夹放在 EXE 同级目录。\n（只允许释放到 EXE 同级，不写系统目录。）",
                 g_runtime); // 内容
        MessageBoxW(NULL, msg, L"光影工坊 XuVision Studio", MB_OK | MB_ICONERROR); // 提示
        return 1; // 退出
    }
    wchar_t logs[MAX_PATH];
    JoinPath(logs, MAX_PATH, g_runtime, L"logs"); // 日志目录
    if (!DirExists(logs)) CreateDirectoryW(logs, NULL); // 创建
    WSAStartup(MAKEWORD(2, 2), &(WSADATA)
    {
        0
    }
    )
    ; // 初始化 Winsock
    wcscpy(g_status, L"正在启动 PHP 内置服务器…"); // 初始状态
    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof(wc)); // 窗口类
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); // 过程/实例/光标
    wc.hbrBackground = CreateSolidBrush(RGB(14, 19, 28)); // 背景
    wc.lpszClassName = L"XuVisionPHPLauncher"; // 类名
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); // 图标（资源里）
    RegisterClassW(&wc); // 注册
    g_hwnd = CreateWindowExW(0, L"XuVisionPHPLauncher", L"光影工坊 XuVision Studio · PHP 启动器",
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT,
                             620, 330, NULL, NULL, inst, NULL); // 创建
    if (!g_hwnd) return 1; // 失败
    ShowWindow(g_hwnd, SW_SHOWNORMAL); // 显示
    UpdateWindow(g_hwnd); // 更新
    CreateThread(NULL, 0, ServerThread, NULL, 0, NULL); // 启动服务器线程
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    } // 消息循环
    WSACleanup(); // 清理
    return 0; // 退出
}