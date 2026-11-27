// -----------------------------------------------------------------------------
// XuUi.cpp —— Win32 主窗口、自绘控件、对话框与全部交互
// 作者：徐某
// 徐某写这个文件时，窗外下着雨。他一边敲 WM_PAINT，一边想：
// “界面不是贴图，界面是把参数表翻译成让人愿意动手的形状。”
// -----------------------------------------------------------------------------
#include "XuUi.h"                                                             // 自身声明
#include "XuFace.h"                                                           // 人脸
#include "XuIO.h"                                                             // 文件
#include "XuPresets.h"                                                        // 预设

#include <commdlg.h>                                                          // 文件对话框
#include <dwmapi.h>                                                           // 深色标题栏
#include <shellapi.h>                                                         // ShellExecute
#include <shlobj.h>                                                           // 文件夹选择
#include <filesystem>                                                         // 目录遍历
#include <sstream>                                                            // 文本流
#include <windowsx.h>                                                         // GET_X_LPARAM

namespace xu
{
    // 进入命名空间

    // 菜单/工具栏命令编号。
    enum CommandId // 命令
    {
        CmdOpen = 1001, CmdOpenFolder, CmdSave, CmdSaveAs, CmdExport, CmdBatch, CmdExit,
        CmdUndo, CmdRedo, CmdCopySettings, CmdPasteSettings, CmdReset,
        CmdCompare, CmdFit, CmdActual, CmdZoomIn, CmdZoomOut, CmdFullscreen, CmdFilmstrip,
        CmdPick, CmdFace, CmdSettings, CmdAbout, CmdShortcuts, CmdLog,
        CmdThemeBase = 1200 // 主题基址
    };

    // 窗口类名。
    static const wchar_t* kClassName = L"XuVisionStudioWindow"; // 类名
    // 顶部工具栏按钮编号（与 paintToolbar 对应）。
    enum ToolId
    {
        ToolOpen = 1, ToolSave, ToolExport, ToolBatch, ToolUndo, ToolRedo,
        ToolCompare, ToolFit, ToolActual, ToolPick, ToolFace, ToolTheme, ToolAbout
    };

    // 内部：ARGB 转 GDI+ 颜色。
    static Gdiplus::Color gdip(uint32_t color) // 颜色转换
    {
        return Gdiplus::Color(int((color >> 24) & 0xFF), int((color >> 16) & 0xFF),
                              int((color >> 8) & 0xFF), int(color & 0xFF)); // 构造
    }

    // 内部：数字格式化。
    static std::wstring fmtDouble(double value, int dec) // 数字文本
    {
        wchar_t buf[64]; // 缓冲
        swprintf_s(buf, L"%.*f", dec, value); // 格式化
        return std::wstring(buf); // 返回
    }

    // 内部：全部预设名称。
    static std::vector<std::wstring> presetNameList() // 预设名称
    {
        std::vector<std::wstring> names; // 结果
        for (const Preset& p : allPresets()) names.push_back(utf8ToWide(p.name)); // 收集
        return names; // 返回
    }

    // 内部：全部胶片名称。
    static std::vector<std::wstring> filmNameList() // 胶片名称
    {
        std::vector<std::wstring> names; // 结果
        for (const FilmProfile& p : filmProfiles()) names.push_back(utf8ToWide(p.nameZh)); // 收集
        return names; // 返回
    }

    // 内部：全部相纸名称。
    static std::vector<std::wstring> printNameList() // 相纸名称
    {
        std::vector<std::wstring> names; // 结果
        for (const PrintProfile& p : printProfiles()) names.push_back(utf8ToWide(p.nameZh)); // 收集
        return names; // 返回
    }

    // 内部：查找编号。
    static int indexOfFilm(const std::string& id) // 胶片索引
    {
        const std::vector<FilmProfile>& list = filmProfiles(); // 列表
        for (int i = 0; i < int(list.size()); ++i) if (list[i].id == id) return i; // 查找
        return 0; // 默认
    }

    // 内部：查找相纸编号。
    static int indexOfPrint(const std::string& id) // 相纸索引
    {
        const std::vector<PrintProfile>& list = printProfiles(); // 列表
        for (int i = 0; i < int(list.size()); ++i) if (list[i].id == id) return i; // 查找
        return 0; // 默认
    }

    // 内部：文件是否存在且是图像。
    static bool isImageFile(const std::wstring& path) // 是否图像
    {
        const std::wstring ext = extensionOf(path); // 扩展名
        static const wchar_t* exts[] = {
            L"jpg", L"jpeg", L"png", L"bmp", L"gif", L"tif", L"tiff",
            L"ico", L"dng", L"arw", L"nef", L"cr2", L"cr3", L"raf",
            L"orf", L"rw2", L"pef", L"srw", L"raw"
        }; // 支持列表
        for (const wchar_t* e : exts) if (ext == e) return true; // 匹配
        return false; // 否
    }

    // 内部：选择文件夹。
    static std::wstring pickFolder(HWND owner, const wchar_t* title) // 文件夹
    {
        BROWSEINFOW bi = {0}; // 浏览
        bi.hwndOwner = owner; // 宿主
        bi.lpszTitle = title; // 标题
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; // 标志
        LPITEMIDLIST idl = SHBrowseForFolderW(&bi); // 选择
        if (!idl) return std::wstring(); // 取消
        wchar_t path[MAX_PATH] = {0}; // 路径
        SHGetPathFromIDListW(idl, path); // 取
        CoTaskMemFree(idl); // 释放
        return path; // 返回
    }

    // 内部：保存文件对话框。
    static bool pickSavePath(HWND owner, const wchar_t* filter, const wchar_t* defExt,
                             const wchar_t* initial, std::wstring& out) // 保存
    {
        wchar_t buffer[32768] = {0}; // 缓冲
        if (initial) wcscpy_s(buffer, 32768, initial); // 初值
        OPENFILENAMEW ofn = {sizeof(OPENFILENAMEW)}; // 对话框
        ofn.hwndOwner = owner; // 宿主
        ofn.lpstrFilter = filter; // 过滤
        ofn.lpstrFile = buffer; // 文件
        ofn.nMaxFile = 32768; // 大小
        ofn.lpstrDefExt = defExt; // 默认扩展
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER; // 标志
        if (!GetSaveFileNameW(&ofn)) return false; // 取消
        out = buffer; // 结果
        return true; // 成功
    }

    // 内部：打开 JSON 对话框。
    static bool pickOpenJson(HWND owner, std::wstring& out) // 打开 JSON
    {
        wchar_t buffer[32768] = {0}; // 缓冲
        OPENFILENAMEW ofn = {sizeof(OPENFILENAMEW)}; // 对话框
        ofn.hwndOwner = owner; // 宿主
        ofn.lpstrFilter = L"预设 JSON\0*.json\0所有文件\0*.*\0\0"; // 过滤
        ofn.lpstrFile = buffer; // 文件
        ofn.nMaxFile = 32768; // 大小
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER; // 标志
        if (!GetOpenFileNameW(&ofn)) return false; // 取消
        out = buffer; // 结果
        return true; // 成功
    }

    // 内部：多选图片文件。
    static bool pickOpenImages(HWND owner, std::vector<std::wstring>& out) // 多选图片
    {
        std::vector<wchar_t> buffer(65536, 0); // 缓冲
        OPENFILENAMEW ofn = {sizeof(OPENFILENAMEW)}; // 对话框
        ofn.hwndOwner = owner; // 宿主
        const std::wstring filter = openFileFilter(); // 过滤
        ofn.lpstrFilter = filter.c_str(); // 过滤
        ofn.lpstrFile = buffer.data(); // 文件
        ofn.nMaxFile = DWORD(buffer.size()); // 大小
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER; // 多选
        if (!GetOpenFileNameW(&ofn)) return false; // 取消
        const wchar_t* p = buffer.data(); // 指针
        const std::wstring dir = p; // 第一项
        p += dir.size() + 1; // 前进
        if (*p == L'\0') // 单选
            out.push_back(dir); // 直接
        else // 多选
        {
            while (*p) // 遍历
            {
                const std::wstring name = p; // 名称
                const std::wstring path = joinPath(dir, name); // 路径
                if (isImageFile(path)) out.push_back(path); // 图像
                p += name.size() + 1; // 前进
            }
        }
        return true; // 成功
    }

    // 启动：创建应用并进入消息循环。
    int App::run(HINSTANCE instance, const std::wstring& initialFile) // 启动
    {
        App app(instance, initialFile); // 构造
        if (!app.createWindow()) // 创建窗口
            return 1; // 失败
        MSG msg; // 消息
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) // 循环
        {
            TranslateMessage(&msg); // 翻译
            DispatchMessageW(&msg); // 分派
        }
        return int(msg.wParam); // 返回
    }

    // 构造。
    App::App(HINSTANCE instance, const std::wstring& initialFile) // 构造
        : m_instance(instance), m_initialFile(initialFile) // 初始化
    {
        m_settings = Settings::load(); // 读取设置
        m_exportQuality = m_params.exportQuality; // 导出质量
        m_lastDir = m_settings.lastDir; // 上次目录
    }

    // 析构：保存设置、释放字体。
    App::~App() // 析构
    {
        m_settings.windowWidth = 1360; // 默认宽
        m_settings.windowHeight = 860; // 默认高
        if (m_hwnd) // 有窗口
        {
            RECT rc; // 客户区
            GetClientRect(m_hwnd, &rc); // 取
            m_settings.windowWidth = rc.right - rc.left; // 宽
            m_settings.windowHeight = rc.bottom - rc.top; // 高
        }
        m_settings.save(); // 保存
        for (auto& pair : m_fonts) delete pair.second; // 释放字体
        m_fonts.clear(); // 清空
    }

    // 创建窗口。
    bool App::createWindow() // 创建
    {
        WNDCLASSEXW wc = {sizeof(WNDCLASSEXW)}; // 类
        wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS; // 样式
        wc.lpfnWndProc = &App::windowProc; // 过程
        wc.hInstance = m_instance; // 实例
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); // 光标
        wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION); // 图标
        wc.hbrBackground = nullptr; // 自绘
        wc.lpszClassName = kClassName; // 类名
        if (!RegisterClassExW(&wc)) // 注册
            return false; // 失败
        m_menu = nullptr; // 菜单稍后设置
        RECT work = {0, 0, 1024, 768}; // 工作区
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0); // 取工作区
        // 兼容被系统强制 DPI 虚拟化的环境：用显示模式换算出真正的物理像素。
        int physicalW = int(work.right - work.left); // 物理宽初值
        int physicalH = int(work.bottom - work.top); // 物理高初值
        DEVMODEW mode = {sizeof(DEVMODEW)}; // 显示模式
        if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode)) // 查询
        {
            physicalW = int(mode.dmPelsWidth); // 真实宽
            physicalH = int(mode.dmPelsHeight); // 真实高
        }
        const int virtualW = GetSystemMetrics(SM_CXSCREEN); // 虚拟宽
        const int virtualH = GetSystemMetrics(SM_CYSCREEN); // 虚拟高
        const double ratio = (physicalW > 0 && virtualW > physicalW) ? double(virtualW) / physicalW : 1.0; // 缩放
        const int maxW = std::max(900, int(physicalW / ratio) - 12); // 最大宽
        const int maxH = std::max(540, int(physicalH / ratio) - 40); // 最大高
        const int wantW = clampi(m_settings.windowWidth, 900, maxW); // 宽
        const int wantH = clampi(m_settings.windowHeight, 540, maxH); // 高
        const int posX = work.left + ((work.right - work.left) - wantW) / 2; // 居中 x
        const int posY = work.top + ((work.bottom - work.top) - wantH) / 2; // 居中 y
        m_hwnd = CreateWindowExW(0, kClassName, L"光影工坊 XuVision Studio · C++/Win32 版 · 徐某",
                                 WS_OVERLAPPEDWINDOW, posX, posY, wantW, wantH,
                                 nullptr, nullptr, m_instance, this); // 创建
        if (!m_hwnd) // 失败
            return false; // 返回
        HDC dc = GetDC(m_hwnd); // 屏幕 DC
        m_dpi = double(GetDeviceCaps(dc, LOGPIXELSX)) / 96.0; // DPI 比例
        const int capW = GetDeviceCaps(dc, HORZRES); // 物理宽（设备能力）
        const int capH = GetDeviceCaps(dc, VERTRES); // 物理高
        ReleaseDC(m_hwnd, dc); // 释放
        {
            RECT rc; // 客户区
            GetClientRect(m_hwnd, &rc); // 取
            logLine(L"[CPP] dpi=" + fmtDouble(m_dpi, 2) + L" client=" + std::to_wstring(rc.right - rc.left)
                + L"x" + std::to_wstring(rc.bottom - rc.top) + L" phys=" + std::to_wstring(physicalW)
                + L"x" + std::to_wstring(physicalH) + L" virt=" + std::to_wstring(virtualW) + L"x" +
                std::to_wstring(virtualH) + L" ratio=" + fmtDouble(ratio, 2)
                + L" cap=" + std::to_wstring(capW) + L"x" + std::to_wstring(capH)); // 日志
        }
        // 若系统把本进程按 DPI 虚拟化，虚拟坐标会被再乘一次缩放；这里反算真实可用尺寸。
        if (m_dpi > 1.01) // 存在缩放
        {
            RECT wr; // 窗口矩形
            GetWindowRect(m_hwnd, &wr); // 取
            const int realW = int(virtualW / m_dpi); // 真实宽
            const int realH = int(virtualH / m_dpi); // 真实高
            const int maxVW = std::max(900, int(realW / m_dpi) - 20); // 虚拟最大宽
            const int maxVH = std::max(540, int(realH / m_dpi) - 70); // 虚拟最大高
            const int ww = std::min(int(wr.right - wr.left), maxVW); // 目标宽
            const int wh = std::min(int(wr.bottom - wr.top), maxVH); // 目标高
            const int virtualFitW = int(virtualW / (m_dpi * m_dpi)); // 虚拟可用宽
            const int virtualFitH = int(virtualH / (m_dpi * m_dpi)); // 虚拟可用高
            const int posX2 = std::max(0, (virtualFitW - ww) / 2); // 居中 x
            const int posY2 = std::max(0, (virtualFitH - wh) / 2); // 居中 y
            SetWindowPos(m_hwnd, nullptr, posX2, posY2, ww, wh, SWP_NOZORDER); // 重新居中
            logLine(L"[CPP] DPI 修正 -> " + std::to_wstring(ww) + L"x" + std::to_wstring(wh)
                + L" @" + std::to_wstring(posX2) + L"," + std::to_wstring(posY2)); // 日志
        }
        initFonts(); // 字体
        buildMenu(); // 菜单
        DragAcceptFiles(m_hwnd, TRUE); // 拖放
        applyTheme(); // 主题
        ShowWindow(m_hwnd, SW_SHOW); // 显示
        UpdateWindow(m_hwnd); // 更新
        if (!m_initialFile.empty() && fileExists(m_initialFile)) // 启动文件
            openFiles({m_initialFile}); // 打开
        else // 无启动文件
            rebuildWidgets(); // 建控件
        logLine(L"[CPP] 界面创建完成"); // 日志
        return true; // 成功
    }

    // 窗口过程。
LRESULT CALLBACK App::windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) // 过程
    {
        App * app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)); // 取实例
        if (msg == WM_NCCREATE) // 创建
        {
            CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lParam); // 创建参数
            app = reinterpret_cast<App*>(cs->lpCreateParams); // 实例
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app)); // 保存
        }
        if (app) // 有实例
            return app->handle(hwnd, msg, wParam, lParam); // 分派
        return DefWindowProcW(hwnd, msg, wParam, lParam); // 默认
    }

    // 初始化字体。
    void App::initFonts() // 字体
    {
        m_family = std::make_unique<Gdiplus::FontFamily>(L"Microsoft YaHei UI"); // 首选中文字体
        if (m_family->GetLastStatus() != Gdiplus::Ok) // 失败
            m_family = std::make_unique<Gdiplus::FontFamily>(L"Microsoft YaHei"); // 次选
        if (m_family->GetLastStatus() != Gdiplus::Ok) // 再失败
            m_family = std::make_unique<Gdiplus::FontFamily>(L"Segoe UI"); // 兜底
    }

    // 构建菜单。
    void App::buildMenu() // 菜单
    {
        HMENU bar = CreateMenu(); // 菜单栏
        HMENU file = CreatePopupMenu(); // 文件
        AppendMenuW(file, MF_STRING, CmdOpen, L"打开(&O)…\tCtrl+O"); // 打开
        AppendMenuW(file, MF_STRING, CmdOpenFolder, L"打开文件夹(&F)…"); // 文件夹
        AppendMenuW(file, MF_SEPARATOR, 0, nullptr); // 分隔
        AppendMenuW(file, MF_STRING, CmdSave, L"保存(&S)\tCtrl+S"); // 保存
        AppendMenuW(file, MF_STRING, CmdSaveAs, L"另存为(&A)…"); // 另存
        AppendMenuW(file, MF_STRING, CmdExport, L"导出(&E)…\tCtrl+E"); // 导出
        AppendMenuW(file, MF_STRING, CmdBatch, L"批处理(&B)…\tCtrl+B"); // 批量
        AppendMenuW(file, MF_SEPARATOR, 0, nullptr); // 分隔
        AppendMenuW(file, MF_STRING, CmdExit, L"退出(&X)"); // 退出
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"文件(&F)"); // 挂上
        HMENU edit = CreatePopupMenu(); // 编辑
        AppendMenuW(edit, MF_STRING, CmdUndo, L"撤销(&U)\tCtrl+Z"); // 撤销
        AppendMenuW(edit, MF_STRING, CmdRedo, L"重做(&R)\tCtrl+Y"); // 重做
        AppendMenuW(edit, MF_SEPARATOR, 0, nullptr); // 分隔
        AppendMenuW(edit, MF_STRING, CmdCopySettings, L"复制设置\tCtrl+Alt+C"); // 复制
        AppendMenuW(edit, MF_STRING, CmdPasteSettings, L"粘贴设置\tCtrl+Alt+V"); // 粘贴
        AppendMenuW(edit, MF_STRING, CmdReset, L"重置全部参数"); // 重置
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(edit), L"编辑(&E)"); // 挂上
        HMENU view = CreatePopupMenu(); // 视图
        AppendMenuW(view, MF_STRING, CmdCompare, L"对比分屏\t\\"); // 对比
        AppendMenuW(view, MF_STRING, CmdFit, L"适应窗口\tCtrl+0"); // 适应
        AppendMenuW(view, MF_STRING, CmdActual, L"实际像素 100%\tCtrl+1"); // 100%
        AppendMenuW(view, MF_STRING, CmdZoomIn, L"放大\tCtrl++"); // 放大
        AppendMenuW(view, MF_STRING, CmdZoomOut, L"缩小\tCtrl+-"); // 缩小
        AppendMenuW(view, MF_STRING, CmdFullscreen, L"全屏\tF11"); // 全屏
        AppendMenuW(view, MF_STRING, CmdFilmstrip, L"显示/隐藏胶片条"); // 胶片条
        HMENU themes = CreatePopupMenu(); // 主题子菜单
        for (int i = 0; i < themeCount(); ++i) // 遍历主题
            AppendMenuW(themes, MF_STRING, CmdThemeBase + i, themeAt(i).nameZh.c_str()); // 添加
        AppendMenuW(view, MF_POPUP, reinterpret_cast<UINT_PTR>(themes), L"主题"); // 主题
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(view), L"视图(&V)"); // 挂上
        HMENU tools = CreatePopupMenu(); // 工具
        AppendMenuW(tools, MF_STRING, CmdPick, L"吸管白平衡\tW"); // 吸管
        AppendMenuW(tools, MF_STRING, CmdFace, L"人脸定位\tF"); // 人脸
        AppendMenuW(tools, MF_SEPARATOR, 0, nullptr); // 分隔
        AppendMenuW(tools, MF_STRING, CmdSettings, L"首选项\tCtrl+,"); // 设置
        AppendMenuW(tools, MF_STRING, CmdLog, L"打开日志目录"); // 日志
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(tools), L"工具(&T)"); // 挂上
        HMENU help = CreatePopupMenu(); // 帮助
        AppendMenuW(help, MF_STRING, CmdAbout, L"关于(&A)"); // 关于
        AppendMenuW(help, MF_STRING, CmdShortcuts, L"快捷键(&K)"); // 快捷键
        AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(help), L"帮助(&H)"); // 挂上
        SetMenu(m_hwnd, bar); // 设置菜单
    }

    // 应用主题。
    void App::applyTheme() // 主题
    {
        applyDarkTitle(); // 标题栏
        m_settings.theme = clampi(m_settings.theme, 0, themeCount() - 1); // 钳制
        invalidate(); // 重绘
    }

    // 深色标题栏。
    void App::applyDarkTitle() // 标题栏
    {
        const Theme& theme = themeAt(m_settings.theme); // 主题
        BOOL dark = theme.dark ? TRUE : FALSE; // 深色
        DwmSetWindowAttribute(m_hwnd, 20, &dark, sizeof(dark)); // 沉浸式深色
        DwmSetWindowAttribute(m_hwnd, 19, &dark, sizeof(dark)); // 兼容旧编号
    }

    // DPI 缩放。
    int App::S(int value) const // 缩放
    {
        return int(value * m_dpi + 0.5); // 四舍五入
    }

    // 计算区域。
    void App::layout() // 布局
    {
        RECT client; // 客户区
        GetClientRect(m_hwnd, &client); // 取
        const int statusH = S(26); // 状态栏
        const int toolbarH = S(48); // 工具栏
        const int leftW = S(332); // 左栏
        const int rightW = S(304); // 右栏
        const int top = toolbarH; // 内容顶
        const int bottom = client.bottom - statusH; // 内容底
        m_leftRect = {0, top, leftW, bottom}; // 左
        m_rightRect = {client.right - rightW, top, client.right, bottom}; // 右
        m_centerRect = {leftW, top, client.right - rightW, bottom}; // 中
        m_viewerRect = m_centerRect; // 查看器
        m_filmRect = {0, 0, 0, 0}; // 胶片条
        if (m_settings.filmstripVisible) // 需要胶片条
        {
            const int filmH = S(112); // 高度
            m_filmRect = {
                m_centerRect.left, m_centerRect.bottom - filmH, m_centerRect.right, m_centerRect.bottom
            }; // 区域
            m_viewerRect.bottom = m_filmRect.top; // 查看器缩短
        }
    }

    // 状态文本。
    void App::updateStatus(const std::wstring& text) // 状态
    {
        m_status = text; // 记录
        InvalidateRect(m_hwnd, nullptr, FALSE); // 重绘
    }

    // 重绘。
    void App::invalidate() // 重绘
    {
        InvalidateRect(m_hwnd, nullptr, FALSE); // 请求
    }

    // 当前文件。
    std::wstring App::currentFilePath() const // 当前文件
    {
        if (m_index >= 0 && m_index < int(m_files.size())) return m_files[size_t(m_index)]; // 有效
        return std::wstring(); // 空
    }

    // 撤销入栈。
    void App::beforeChange() // 入栈
    {
        if (m_suspend) return; // 程序化应用
        const ULONGLONG now = GetTickCount64(); // 当前
        if (now - m_lastUndo > 500) // 合并窗口
        {
            m_undo.push_back(m_params); // 入栈
            while (int(m_undo.size()) > std::max(5, m_settings.undoLevels)) m_undo.erase(m_undo.begin()); // 限制
            m_redo.clear(); // 清重做
            m_lastUndo = now; // 记录
        }
    }

    // 安排渲染。
    void App::scheduleRender() // 安排
    {
        if (!m_hwnd) return; // 无窗口
        SetTimer(m_hwnd, 1, 80, nullptr); // 80ms 防抖
    }

    // 参数变化。
    void App::notifyChanged() // 变化
    {
        if (m_suspend) return; // 暂停
        beforeChange(); // 入栈
        scheduleRender(); // 渲染
        invalidate(); // 重绘
    }

    // 撤销。
    void App::undo() // 撤销
    {
        if (m_undo.empty()) // 空
        {
            updateStatus(L"没有可撤销的操作"); // 提示
            return; // 返回
        }
        m_redo.push_back(m_params); // 当前进重做
        Params p = m_undo.back(); // 取上一个
        m_undo.pop_back(); // 出栈
        applyParams(p); // 应用
        m_lastUndo = 0; // 允许立即入栈
        updateStatus(L"已撤销"); // 状态
    }

    // 重做。
    void App::redo() // 重做
    {
        if (m_redo.empty()) // 空
        {
            updateStatus(L"没有可重做的操作"); // 提示
            return; // 返回
        }
        m_undo.push_back(m_params); // 当前进撤销
        Params p = m_redo.back(); // 取下一个
        m_redo.pop_back(); // 出栈
        applyParams(p); // 应用
        m_lastUndo = 0; // 允许入栈
        updateStatus(L"已重做"); // 状态
    }

    // 应用整套参数。
    void App::applyParams(const Params& params) // 应用
    {
        m_suspend = true; // 暂停通知
        m_params = params; // 覆盖
        m_suspend = false; // 恢复
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
    }

    // 刷新全部。
    void App::refreshAll() // 刷新
    {
        rebuildWidgets(); // 控件
        invalidate(); // 重绘
    }

    // 刷新最近列表。
    void App::updateRecentList() // 最近
    {
        rebuildWidgets(); // 重建即可
    }

    // 刷新预设列表。
    void App::refreshPresetList() // 预设
    {
        rebuildWidgets(); // 重建
    }

    // ------------------------------ 控件工厂 ------------------------------------

    // 分组标题。
    void App::section(const std::wstring& title) // 标题
    {
        XuWidget w; // 控件
        w.kind = WKind::Section; // 类型
        w.label = title; // 文本
        w.height = S(34); // 高度
        m_widgets.push_back(w); // 加入
    }

    // 说明文字。
    void App::label(const std::wstring& text, int height) // 说明
    {
        XuWidget w; // 控件
        w.kind = WKind::Label; // 类型
        w.label = text; // 文本
        w.height = height; // 高度
        m_widgets.push_back(w); // 加入
    }

    // 滑块。
    void App::slider(const std::wstring& title, double minv, double maxv, double step, int dec,
                     const std::function<double()>& get, const std::function<void(double)>& set) // 滑块
    {
        XuWidget w; // 控件
        w.kind = WKind::Slider; // 类型
        w.label = title; // 标签
        w.minv = minv;
        w.maxv = maxv;
        w.step = step;
        w.dec = dec; // 范围
        w.get = get; // 取值
        w.set = [this, set](double value) // 写值
        {
            if (m_suspend)
            {
                set(value);
                return;
            } // 程序化应用
            beforeChange(); // 入栈
            set(value); // 写值
            scheduleRender(); // 渲染
            invalidate(); // 重绘
        };
        w.height = S(46); // 高度
        m_widgets.push_back(w); // 加入
    }

    // 复选框。
    void App::check(const std::wstring& title, const std::function<bool()>& get,
                    const std::function<void(bool)>& set) // 复选
    {
        XuWidget w; // 控件
        w.kind = WKind::Check; // 类型
        w.label = title; // 标签
        w.getB = get; // 取值
        w.setB = [this, set](bool value) // 写值
        {
            if (m_suspend)
            {
                set(value);
                return;
            } // 程序化
            beforeChange(); // 入栈
            set(value); // 写值
            scheduleRender(); // 渲染
            invalidate(); // 重绘
        };
        w.height = S(30); // 高度
        m_widgets.push_back(w); // 加入
    }

    // 下拉。
    void App::combo(const std::wstring& title, const std::vector<std::wstring>& items,
                    const std::function<int()>& get, const std::function<void(int)>& set) // 下拉
    {
        XuWidget w; // 控件
        w.kind = WKind::Combo; // 类型
        w.label = title; // 标签
        w.items = items; // 项
        w.getI = get; // 取值
        w.setI = [this, set](int value) // 写值
        {
            if (m_suspend)
            {
                set(value);
                return;
            } // 程序化
            beforeChange(); // 入栈
            set(value); // 写值
            scheduleRender(); // 渲染
            invalidate(); // 重绘
        };
        w.height = S(54); // 高度
        m_widgets.push_back(w); // 加入
    }

    // 按钮。
    void App::button(const std::wstring& text, const std::function<void()>& action) // 按钮
    {
        XuWidget w; // 控件
        w.kind = WKind::Button; // 类型
        w.label = text; // 文本
        w.action = action; // 动作
        w.height = S(34); // 高度
        m_widgets.push_back(w); // 加入
    }

    // 文本行。
    void App::textRow(const std::wstring& title, const std::function<std::wstring()>& get,
                      const std::function<void(const std::wstring &)>& set) // 文本
    {
        XuWidget w; // 控件
        w.kind = WKind::Text; // 类型
        w.label = title; // 标签
        w.getS = get; // 取值
        w.setS = [this, set](const std::wstring& value) // 写值
        {
            if (m_suspend)
            {
                set(value);
                return;
            } // 程序化
            beforeChange(); // 入栈
            set(value); // 写值
            scheduleRender(); // 渲染
            invalidate(); // 重绘
        };
        w.height = S(54); // 高度
        m_widgets.push_back(w); // 加入
    }

    // 列表。
    void App::listRow(const std::wstring& title, int id, const std::vector<std::wstring>& items, int height,
                      const std::function<int()>& getSel, const std::function<void(int)>& setSel,
                      const std::function<void(int)>& doubleAction) // 列表
    {
        XuWidget w; // 控件
        w.kind = WKind::List; // 类型
        w.label = title; // 标题
        w.id = id; // 编号
        w.items = items; // 项
        w.getI = getSel; // 选中
        w.setI = [this, setSel](int value)
        {
            setSel(value);
            invalidate();
        }; // 选中变化
        w.doubleAction = doubleAction; // 双击
        w.height = height; // 高度
        m_widgets.push_back(w); // 加入
    }

    // 重建左侧控件。
    void App::rebuildWidgets() // 重建
    {
        layout(); // 先算区域
        m_widgets.clear(); // 清空
        const std::wstring info = m_source.empty() // 图片信息
                                      ? std::wstring(L"尚未打开图片")
                                      : (L"文件：" + fileNameOf(currentFilePath()) + L"\n尺寸：" + std::to_wstring(
                                              m_source.width) + L" × "
                                          + std::to_wstring(m_source.height) + L"\n格式：BGRA32\n索引：" + std::to_wstring(
                                              m_index + 1)
                                          + L" / " + std::to_wstring(m_files.size()));
        switch (m_activeTab) // 分页
        {
        case 0: // 导入
            section(L"文件与导入"); // 标题
            button(L"打开图片…", [this]() { openFileDialog(); }); // 打开
            button(L"打开文件夹…", [this]() { openFolderDialog(); }); // 文件夹
            button(L"从剪贴板粘贴", [this]() { pasteClipboard(); }); // 剪贴板
            section(L"最近文件"); // 标题
            {
                std::vector<std::wstring> recent; // 最近
                for (const std::wstring& path : m_settings.recent) recent.push_back(fileNameOf(path) + L"   " + path);
                // 展示
                if (m_recentSel < 0 && !recent.empty()) m_recentSel = 0; // 默认选中
                listRow(L"最近文件", 1, recent, S(190), [this]() { return m_recentSel; },
                        [this](int v) { m_recentSel = v; },
                        [this](int index)
                        {
                            if (index >= 0 && index < int(m_settings.recent.size()))
                                openFiles({m_settings.recent[size_t(index)]}); // 打开
                        });
            }
            section(L"当前图片信息"); // 标题
            label(info, S(110)); // 信息
            break; // 结束
        case 1: // 快速
            section(L"一键工具"); // 标题
            button(L"自动白平衡（灰世界）", [this]() { autoWhiteBalance(); }); // 自动 WB
            button(L"自动曝光（中位亮度）", [this]() { autoExposure(); }); // 自动曝光
            button(L"重置全部参数", [this]() { resetAll(); }); // 重置
            section(L"基础影调"); // 标题
            slider(L"曝光 EV", -5, 5, 0.01, 2, [this]() { return m_params.exposure; },
                   [this](double v) { m_params.exposure = v; });
            slider(L"对比度", -100, 100, 1, 0, [this]() { return m_params.contrast; },
                   [this](double v) { m_params.contrast = v; });
            slider(L"高光", -100, 100, 1, 0, [this]() { return m_params.highlights; },
                   [this](double v) { m_params.highlights = v; });
            slider(L"阴影", -100, 100, 1, 0, [this]() { return m_params.shadows; },
                   [this](double v) { m_params.shadows = v; });
            slider(L"白色色阶", -100, 100, 1, 0, [this]() { return m_params.whites; },
                   [this](double v) { m_params.whites = v; });
            slider(L"黑色色阶", -100, 100, 1, 0, [this]() { return m_params.blacks; },
                   [this](double v) { m_params.blacks = v; });
            slider(L"亮度", -100, 100, 1, 0, [this]() { return m_params.brightness; },
                   [this](double v) { m_params.brightness = v; });
            slider(L"伽马", 0.1, 3.0, 0.01, 2, [this]() { return m_params.gamma; },
                   [this](double v) { m_params.gamma = v; });
            section(L"颜色与细节"); // 标题
            slider(L"饱和度", -100, 100, 1, 0, [this]() { return m_params.saturation; },
                   [this](double v) { m_params.saturation = v; });
            slider(L"自然饱和度", -100, 100, 1, 0, [this]() { return m_params.vibrance; },
                   [this](double v) { m_params.vibrance = v; });
            slider(L"清晰度", -100, 100, 1, 0, [this]() { return m_params.clarity; },
                   [this](double v) { m_params.clarity = v; });
            slider(L"锐化", 0, 200, 1, 0, [this]() { return m_params.sharpenAmount; },
                   [this](double v) { m_params.sharpenAmount = v; });
            slider(L"亮度降噪", 0, 100, 1, 0, [this]() { return m_params.denoiseLuma; },
                   [this](double v) { m_params.denoiseLuma = v; });
            check(L"启用暗角", [this]() { return m_params.vignetteEnabled; },
                  [this](bool v) { m_params.vignetteEnabled = v; });
            slider(L"暗角强度", -100, 100, 1, 0, [this]() { return m_params.vignetteAmount; },
                   [this](double v) { m_params.vignetteAmount = v; });
            break; // 结束
        case 2: // 胶片
            section(L"胶片与相纸"); // 标题
            combo(L"胶片", filmNameList(), [this]() { return indexOfFilm(m_params.filmStock); },
                  [this](int v)
                  {
                      const auto& l = filmProfiles();
                      if (v >= 0 && v < int(l.size())) m_params.filmStock = l[size_t(v)].id;
                  });
            combo(L"相纸", printNameList(), [this]() { return indexOfPrint(m_params.printStock); },
                  [this](int v)
                  {
                      const auto& l = printProfiles();
                      if (v >= 0 && v < int(l.size())) m_params.printStock = l[size_t(v)].id;
                  });
            slider(L"胶片强度", 0, 1, 0.01, 2, [this]() { return m_params.filmStrength; },
                   [this](double v) { m_params.filmStrength = v; });
            slider(L"胶片曝光", -3, 3, 0.01, 2, [this]() { return m_params.filmExposure; },
                   [this](double v) { m_params.filmExposure = v; });
            slider(L"放大曝光", -3, 3, 0.01, 2, [this]() { return m_params.printExposure; },
                   [this](double v) { m_params.printExposure = v; });
            slider(L"黄滤镜", -100, 100, 1, 0, [this]() { return m_params.printY; },
                   [this](double v) { m_params.printY = v; });
            slider(L"洋红滤镜", -100, 100, 1, 0, [this]() { return m_params.printM; },
                   [this](double v) { m_params.printM = v; });
            slider(L"预闪", 0, 100, 1, 0, [this]() { return m_params.preflash; },
                   [this](double v) { m_params.preflash = v; });
            check(L"自动测光", [this]() { return m_params.autoExposure; }, [this](bool v) { m_params.autoExposure = v; });
            check(L"扩展动态范围 EDR", [this]() { return m_params.edrEnabled; }, [this](bool v) { m_params.edrEnabled = v; });
            section(L"颗粒"); // 标题
            check(L"启用颗粒", [this]() { return m_params.grainEnabled; }, [this](bool v) { m_params.grainEnabled = v; });
            slider(L"颗粒强度", 0, 100, 1, 0, [this]() { return m_params.grainAmount; },
                   [this](double v) { m_params.grainAmount = v; });
            slider(L"颗粒大小", 0.5, 4, 0.1, 1, [this]() { return m_params.grainSize; },
                   [this](double v) { m_params.grainSize = v; });
            slider(L"颗粒粗糙度", 0, 100, 1, 0, [this]() { return m_params.grainRoughness; },
                   [this](double v) { m_params.grainRoughness = v; });
            slider(L"彩色颗粒", 0, 100, 1, 0, [this]() { return m_params.grainColor; },
                   [this](double v) { m_params.grainColor = v; });
            section(L"空间效果"); // 标题
            check(L"光晕 Halation", [this]() { return m_params.halationEnabled; },
                  [this](bool v) { m_params.halationEnabled = v; });
            slider(L"光晕强度", 0, 100, 1, 0, [this]() { return m_params.halationAmount; },
                   [this](double v) { m_params.halationAmount = v; });
            slider(L"光晕范围", 0.2, 3, 0.05, 2, [this]() { return m_params.halationScale; },
                   [this](double v) { m_params.halationScale = v; });
            slider(L"高光保护", 0, 10, 0.1, 1, [this]() { return m_params.halationProtect; },
                   [this](double v) { m_params.halationProtect = v; });
            check(L"眩光 Glare", [this]() { return m_params.glareEnabled; },
                  [this](bool v) { m_params.glareEnabled = v; });
            slider(L"眩光强度", 0, 100, 1, 0, [this]() { return m_params.glareAmount; },
                   [this](double v) { m_params.glareAmount = v; });
            slider(L"眩光阈值", 0, 100, 1, 0, [this]() { return m_params.glareThreshold; },
                   [this](double v) { m_params.glareThreshold = v; });
            check(L"柔光镜 Diffusion", [this]() { return m_params.diffusionEnabled; },
                  [this](bool v) { m_params.diffusionEnabled = v; });
            combo(L"柔光类型", {L"黑柔", L"白柔", L"珠光"}, [this]() { return m_params.diffusionType; },
                  [this](int v) { m_params.diffusionType = v; });
            slider(L"柔光强度", 0, 100, 1, 0, [this]() { return m_params.diffusionStrength; }, [this](double v)
            {
                m_params.diffusionStrength = v;
            });
            check(L"对比遮罩", [this]() { return m_params.contrastMaskEnabled; }, [this](bool v)
            {
                m_params.contrastMaskEnabled = v;
            });
            slider(L"高光扩展", -100, 100, 1, 0, [this]() { return m_params.contrastMaskHighlights; }, [this](double v)
            {
                m_params.contrastMaskHighlights = v;
            });
            slider(L"阴影压缩", -100, 100, 1, 0, [this]() { return m_params.contrastMaskShadows; }, [this](double v)
            {
                m_params.contrastMaskShadows = v;
            });
            check(L"场景宽容度", [this]() { return m_params.sceneLatitudeEnabled; }, [this](bool v)
            {
                m_params.sceneLatitudeEnabled = v;
            });
            slider(L"高光容纳", 0, 4, 0.1, 1, [this]() { return m_params.sceneHighRoom; },
                   [this](double v) { m_params.sceneHighRoom = v; });
            slider(L"阴影容纳", 0, 4, 0.1, 1, [this]() { return m_params.sceneShadowRoom; },
                   [this](double v) { m_params.sceneShadowRoom = v; });
            slider(L"过渡柔和", 1, 6, 0.1, 1, [this]() { return m_params.sceneRolloff; },
                   [this](double v) { m_params.sceneRolloff = v; });
            slider(L"镜头柔化", 0, 100, 1, 0, [this]() { return m_params.lensBlur; },
                   [this](double v) { m_params.lensBlur = v; });
            break; // 结束
        case 3: // 明暗
            section(L"曲线"); // 标题
            check(L"启用曲线", [this]() { return m_params.curve.enabled; }, [this](bool v) { m_params.curve.enabled = v; });
            button(L"曲线复位为线性", [this]()
            {
                beforeChange();
                m_params.curve.reset();
                refreshAll();
                scheduleRender();
            });
            label(L"在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。", S(56));
            section(L"黑白场与伽马"); // 标题
            slider(L"输入黑场", 0, 0.5, 0.001, 3, [this]() { return m_params.blackPoint; },
                   [this](double v) { m_params.blackPoint = v; });
            slider(L"输入白场", 0.5, 1, 0.001, 3, [this]() { return m_params.whitePoint; },
                   [this](double v) { m_params.whitePoint = v; });
            slider(L"伽马", 0.1, 3.0, 0.01, 2, [this]() { return m_params.gamma; },
                   [this](double v) { m_params.gamma = v; });
            slider(L"白色色阶", -100, 100, 1, 0, [this]() { return m_params.whites; },
                   [this](double v) { m_params.whites = v; });
            slider(L"黑色色阶", -100, 100, 1, 0, [this]() { return m_params.blacks; },
                   [this](double v) { m_params.blacks = v; });
            break; // 结束
        case 4: // 颜色
            section(L"白平衡"); // 标题
            check(L"启用白平衡", [this]() { return m_params.wbEnabled; }, [this](bool v) { m_params.wbEnabled = v; });
            slider(L"色温 K", 2000, 12000, 10, 0, [this]() { return m_params.temperature; },
                   [this](double v) { m_params.temperature = v; });
            slider(L"色调", -100, 100, 1, 0, [this]() { return m_params.tint; }, [this](double v) { m_params.tint = v; });
            slider(L"红微调", -100, 100, 1, 0, [this]() { return m_params.wbShiftR; },
                   [this](double v) { m_params.wbShiftR = v; });
            slider(L"绿微调", -100, 100, 1, 0, [this]() { return m_params.wbShiftG; },
                   [this](double v) { m_params.wbShiftG = v; });
            slider(L"蓝微调", -100, 100, 1, 0, [this]() { return m_params.wbShiftB; },
                   [this](double v) { m_params.wbShiftB = v; });
            button(L"灰世界自动白平衡", [this]() { autoWhiteBalance(); }); // 自动
            section(L"全局颜色"); // 标题
            slider(L"饱和度", -100, 100, 1, 0, [this]() { return m_params.saturation; },
                   [this](double v) { m_params.saturation = v; });
            slider(L"自然饱和度", -100, 100, 1, 0, [this]() { return m_params.vibrance; },
                   [this](double v) { m_params.vibrance = v; });
            slider(L"色相偏移", -180, 180, 1, 0, [this]() { return m_params.hueShift; },
                   [this](double v) { m_params.hueShift = v; });
            section(L"HSL 八色区"); // 标题
            {
                const wchar_t* bands[8] = {L"红", L"橙", L"黄", L"绿", L"青", L"蓝", L"紫", L"洋红"}; // 名称
                for (int i = 0; i < 8; ++i) // 每个色区
                {
                    section(std::wstring(bands[i]) + L"色区"); // 子标题
                    const int band = i; // 捕获
                    slider(L"  色相", -100, 100, 1, 0, [this, band]() { return m_params.hsl[band].hue; },
                           [this, band](double v) { m_params.hsl[band].hue = v; });
                    slider(L"  饱和", -100, 100, 1, 0, [this, band]() { return m_params.hsl[band].saturation; },
                           [this, band](double v) { m_params.hsl[band].saturation = v; });
                    slider(L"  明度", -100, 100, 1, 0, [this, band]() { return m_params.hsl[band].luminance; },
                           [this, band](double v) { m_params.hsl[band].luminance = v; });
                }
            }
            section(L"三色调平衡"); // 标题
            {
                const wchar_t* channels[3] = {L"红", L"绿", L"蓝"}; // 通道
                for (int i = 0; i < 3; ++i) // 每个通道
                {
                    const int ch = i; // 捕获
                    slider(std::wstring(L"阴影 ") + channels[i], -100, 100, 1, 0,
                           [this, ch]() { return m_params.colorBalanceShadow[ch]; }, [this, ch](double v)
                           {
                               m_params.colorBalanceShadow[ch] = v;
                           });
                    slider(std::wstring(L"中间调 ") + channels[i], -100, 100, 1, 0,
                           [this, ch]() { return m_params.colorBalanceMid[ch]; }, [this, ch](double v)
                           {
                               m_params.colorBalanceMid[ch] = v;
                           });
                    slider(std::wstring(L"高光 ") + channels[i], -100, 100, 1, 0,
                           [this, ch]() { return m_params.colorBalanceHigh[ch]; }, [this, ch](double v)
                           {
                               m_params.colorBalanceHigh[ch] = v;
                           });
                }
            }
            section(L"分离色调"); // 标题
            check(L"启用分离色调", [this]() { return m_params.splitToneEnabled; },
                  [this](bool v) { m_params.splitToneEnabled = v; });
            slider(L"阴影色相", 0, 360, 1, 0, [this]() { return m_params.splitShadowHue; },
                   [this](double v) { m_params.splitShadowHue = v; });
            slider(L"阴影饱和", 0, 100, 1, 0, [this]() { return m_params.splitShadowSat; },
                   [this](double v) { m_params.splitShadowSat = v; });
            slider(L"高光色相", 0, 360, 1, 0, [this]() { return m_params.splitHighlightHue; }, [this](double v)
            {
                m_params.splitHighlightHue = v;
            });
            slider(L"高光饱和", 0, 100, 1, 0, [this]() { return m_params.splitHighlightSat; }, [this](double v)
            {
                m_params.splitHighlightSat = v;
            });
            slider(L"平衡", -100, 100, 1, 0, [this]() { return m_params.splitBalance; },
                   [this](double v) { m_params.splitBalance = v; });
            break; // 结束
        case 5: // 细节
            section(L"局部对比与锐化"); // 标题
            slider(L"清晰度", -100, 100, 1, 0, [this]() { return m_params.clarity; },
                   [this](double v) { m_params.clarity = v; });
            slider(L"纹理", -100, 100, 1, 0, [this]() { return m_params.texture; },
                   [this](double v) { m_params.texture = v; });
            slider(L"去雾", -100, 100, 1, 0, [this]() { return m_params.dehaze; },
                   [this](double v) { m_params.dehaze = v; });
            slider(L"锐化强度", 0, 200, 1, 0, [this]() { return m_params.sharpenAmount; },
                   [this](double v) { m_params.sharpenAmount = v; });
            slider(L"锐化半径", 0.3, 10, 0.1, 1, [this]() { return m_params.sharpenRadius; },
                   [this](double v) { m_params.sharpenRadius = v; });
            slider(L"锐化阈值", 0, 100, 1, 0, [this]() { return m_params.sharpenThreshold; },
                   [this](double v) { m_params.sharpenThreshold = v; });
            section(L"降噪"); // 标题
            slider(L"亮度降噪", 0, 100, 1, 0, [this]() { return m_params.denoiseLuma; },
                   [this](double v) { m_params.denoiseLuma = v; });
            slider(L"色彩降噪", 0, 100, 1, 0, [this]() { return m_params.denoiseChroma; },
                   [this](double v) { m_params.denoiseChroma = v; });
            break; // 结束
        case 6: // 特效
            section(L"内置特效"); // 标题
            combo(L"特效", {
                      L"无", L"高斯模糊", L"动感模糊", L"径向模糊", L"像素化", L"色调分离", L"伪彩色",
                      L"Sobel 边缘", L"二值化", L"浮雕", L"柔光", L"双色调", L"素描", L"反色"
                  },
                  [this]() { return m_params.effectType; }, [this](int v) { m_params.effectType = v; });
            slider(L"强度", 0, 100, 1, 0, [this]() { return m_params.effectAmount; },
                   [this](double v) { m_params.effectAmount = v; });
            slider(L"半径/长度", 0, 64, 0.1, 1, [this]() { return m_params.effectRadius; },
                   [this](double v) { m_params.effectRadius = v; });
            slider(L"角度", -180, 180, 1, 0, [this]() { return m_params.effectAngle; },
                   [this](double v) { m_params.effectAngle = v; });
            slider(L"色调分离级数", 2, 32, 1, 0, [this]() { return m_params.posterizeLevels; }, [this](double v)
            {
                m_params.posterizeLevels = int(v);
            });
            slider(L"二值化阈值", 0, 255, 1, 0, [this]() { return m_params.thresholdValue; }, [this](double v)
            {
                m_params.thresholdValue = int(v);
            });
            check(L"自适应阈值", [this]() { return m_params.thresholdAdaptive; },
                  [this](bool v) { m_params.thresholdAdaptive = v; });
            check(L"Sobel 叠加到彩图", [this]() { return m_params.sobelOverlay; },
                  [this](bool v) { m_params.sobelOverlay = v; });
            slider(L"像素块大小", 2, 128, 1, 0, [this]() { return m_params.pixelSize; },
                   [this](double v) { m_params.pixelSize = v; });
            slider(L"柔光阈值", 0, 100, 1, 0, [this]() { return m_params.softGlowThreshold; }, [this](double v)
            {
                m_params.softGlowThreshold = v;
            });
            button(L"选择双色调暗部颜色", [this]()
            {
                CHOOSECOLORW cc = {sizeof(CHOOSECOLORW)}; // 颜色对话框
                static COLORREF custom[16] = {0}; // 自定义
                cc.hwndOwner = m_hwnd;
                cc.lpCustColors = custom; // 参数
                cc.rgbResult = RGB(pixR(m_params.duotoneShadow), pixG(m_params.duotoneShadow),
                                   pixB(m_params.duotoneShadow)); // 当前
                cc.Flags = CC_FULLOPEN | CC_RGBINIT; // 标志
                if (ChooseColorW(&cc)) // 选择
                {
                    beforeChange(); // 入栈
                    m_params.duotoneShadow = makePixel(GetRValue(cc.rgbResult), GetGValue(cc.rgbResult),
                                                       GetBValue(cc.rgbResult), 255); // 写
                    scheduleRender();
                    invalidate(); // 刷新
                }
            });
            button(L"选择双色调亮部颜色", [this]()
            {
                CHOOSECOLORW cc = {sizeof(CHOOSECOLORW)}; // 颜色对话框
                static COLORREF custom[16] = {0}; // 自定义
                cc.hwndOwner = m_hwnd;
                cc.lpCustColors = custom; // 参数
                cc.rgbResult = RGB(pixR(m_params.duotoneHighlight), pixG(m_params.duotoneHighlight),
                                   pixB(m_params.duotoneHighlight)); // 当前
                cc.Flags = CC_FULLOPEN | CC_RGBINIT; // 标志
                if (ChooseColorW(&cc)) // 选择
                {
                    beforeChange(); // 入栈
                    m_params.duotoneHighlight = makePixel(GetRValue(cc.rgbResult), GetGValue(cc.rgbResult),
                                                          GetBValue(cc.rgbResult), 255); // 写
                    scheduleRender();
                    invalidate(); // 刷新
                }
            });
            section(L"水印"); // 标题
            check(L"启用水印", [this]() { return m_params.wmEnabled; }, [this](bool v) { m_params.wmEnabled = v; });
            textRow(L"水印文字", [this]() { return utf8ToWide(m_params.wmText); }, [this](const std::wstring& v)
            {
                m_params.wmText = wideToUtf8(v);
            });
            combo(L"位置", {L"左上", L"上中", L"右上", L"左中", L"正中", L"右中", L"左下", L"下中", L"右下"},
                  [this]() { return m_params.wmPosition; }, [this](int v) { m_params.wmPosition = v; });
            slider(L"字号%短边", 1, 20, 0.1, 1, [this]() { return m_params.wmSize; },
                   [this](double v) { m_params.wmSize = v; });
            slider(L"不透明度", 0, 100, 1, 0, [this]() { return m_params.wmOpacity; },
                   [this](double v) { m_params.wmOpacity = v; });
            slider(L"旋转角度", -90, 90, 1, 0, [this]() { return m_params.wmRotation; },
                   [this](double v) { m_params.wmRotation = v; });
            slider(L"边距%", 0, 20, 0.1, 1, [this]() { return m_params.wmMargin; },
                   [this](double v) { m_params.wmMargin = v; });
            check(L"平铺", [this]() { return m_params.wmTile; }, [this](bool v) { m_params.wmTile = v; });
            slider(L"图片水印宽度%", 1, 100, 1, 0, [this]() { return m_params.wmImageScale; },
                   [this](double v) { m_params.wmImageScale = v; });
            button(L"选择图片水印…", [this]()
            {
                wchar_t file[32768] = {0}; // 文件名
                OPENFILENAMEW ofn = {sizeof(OPENFILENAMEW)}; // 对话框
                ofn.hwndOwner = m_hwnd;
                ofn.lpstrFilter = L"图片\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0所有文件\0*.*\0\0"; // 过滤
                ofn.lpstrFile = file;
                ofn.nMaxFile = 32768;
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST; // 标志
                if (GetOpenFileNameW(&ofn)) // 选择
                {
                    beforeChange(); // 入栈
                    m_params.wmImagePath = wideToUtf8(file); // 保存
                    scheduleRender();
                    invalidate(); // 刷新
                }
            });
            button(L"选择水印颜色", [this]()
            {
                CHOOSECOLORW cc = {sizeof(CHOOSECOLORW)}; // 颜色对话框
                static COLORREF custom[16] = {0}; // 自定义
                cc.hwndOwner = m_hwnd;
                cc.lpCustColors = custom; // 参数
                cc.rgbResult = RGB(pixR(m_params.wmColor), pixG(m_params.wmColor), pixB(m_params.wmColor)); // 当前
                cc.Flags = CC_FULLOPEN | CC_RGBINIT; // 标志
                if (ChooseColorW(&cc)) // 选择
                {
                    beforeChange(); // 入栈
                    m_params.wmColor = makePixel(GetRValue(cc.rgbResult), GetGValue(cc.rgbResult),
                                                 GetBValue(cc.rgbResult), 0xD2); // 写
                    scheduleRender();
                    invalidate(); // 刷新
                }
            });
            break; // 结束
        case 7: // 几何
            section(L"旋转与翻转"); // 标题
            button(L"向左旋转 90°", [this]()
            {
                beforeChange();
                m_params.quarterTurns = (m_params.quarterTurns + 3) % 4;
                refreshAll();
                scheduleRender();
            });
            button(L"向右旋转 90°", [this]()
            {
                beforeChange();
                m_params.quarterTurns = (m_params.quarterTurns + 1) % 4;
                refreshAll();
                scheduleRender();
            });
            slider(L"任意角度校正", -45, 45, 0.1, 1, [this]() { return m_params.straighten; },
                   [this](double v) { m_params.straighten = v; });
            check(L"水平翻转", [this]() { return m_params.flipH; }, [this](bool v) { m_params.flipH = v; });
            check(L"垂直翻转", [this]() { return m_params.flipV; }, [this](bool v) { m_params.flipV = v; });
            section(L"裁剪（归一化坐标）"); // 标题
            check(L"启用裁剪", [this]() { return m_params.cropEnabled; }, [this](bool v) { m_params.cropEnabled = v; });
            slider(L"左边界", 0, 0.99, 0.001, 3, [this]() { return m_params.cropX; },
                   [this](double v) { m_params.cropX = v; });
            slider(L"上边界", 0, 0.99, 0.001, 3, [this]() { return m_params.cropY; },
                   [this](double v) { m_params.cropY = v; });
            slider(L"宽度", 0.01, 1, 0.001, 3, [this]() { return m_params.cropW; },
                   [this](double v) { m_params.cropW = v; });
            slider(L"高度", 0.01, 1, 0.001, 3, [this]() { return m_params.cropH; },
                   [this](double v) { m_params.cropH = v; });
            section(L"缩放与色彩空间"); // 标题
            check(L"启用输出缩放", [this]() { return m_params.resizeEnabled; },
                  [this](bool v) { m_params.resizeEnabled = v; });
            slider(L"目标宽度", 0, 8000, 1, 0, [this]() { return m_params.resizeWidth; }, [this](double v)
            {
                m_params.resizeWidth = int(v);
            });
            slider(L"目标高度", 0, 8000, 1, 0, [this]() { return m_params.resizeHeight; }, [this](double v)
            {
                m_params.resizeHeight = int(v);
            });
            check(L"保持宽高比", [this]() { return m_params.resizeKeepAspect; },
                  [this](bool v) { m_params.resizeKeepAspect = v; });
            {
                const std::vector<std::wstring> spaces = {
                    L"sRGB", L"AdobeRGB", L"ProPhoto", L"DisplayP3", L"Rec2020"
                }; // 空间
                auto index = [this, spaces]()
                {
                    for (int i = 0; i < 5; ++i) if (m_params.colorSpace == wideToUtf8(spaces[i])) return i;
                    return 0;
                }; // 当前
                combo(L"输出色彩空间", spaces, index, [this, spaces](int v)
                {
                    m_params.colorSpace = wideToUtf8(spaces[size_t(clampi(v, 0, 4))]);
                });
            }
            break; // 结束
        case 8: // 视觉
            section(L"计算机视觉工具"); // 标题
            check(L"启用 CV 工具链", [this]() { return m_params.cvEnabled; }, [this](bool v) { m_params.cvEnabled = v; });
            check(L"先灰度化", [this]() { return m_params.cvUseGray; }, [this](bool v) { m_params.cvUseGray = v; });
            slider(L"灰度权重 R", 0, 10, 1, 0, [this]() { return m_params.grayWeightR; }, [this](double v)
            {
                m_params.grayWeightR = int(v);
            });
            slider(L"灰度权重 G", 0, 10, 1, 0, [this]() { return m_params.grayWeightG; }, [this](double v)
            {
                m_params.grayWeightG = int(v);
            });
            slider(L"灰度权重 B", 0, 10, 1, 0, [this]() { return m_params.grayWeightB; }, [this](double v)
            {
                m_params.grayWeightB = int(v);
            });
            slider(L"均值滤波半径", 0, 20, 1, 0, [this]() { return m_params.meanRadius; },
                   [this](double v) { m_params.meanRadius = int(v); });
            slider(L"CV 伽马", 0.1, 3, 0.01, 2, [this]() { return m_params.cvGamma; },
                   [this](double v) { m_params.cvGamma = v; });
            combo(L"函数变换", {L"对数变换", L"反色", L"分段线性拉伸", L"色调分离", L"伪彩色"},
                  [this]() { return m_params.cvToneFunction; }, [this](int v) { m_params.cvToneFunction = v; });
            slider(L"函数参数", 0, 100, 1, 0, [this]() { return m_params.cvToneParam; }, [this](double v)
            {
                m_params.cvToneParam = int(v);
            });
            check(L"人脸定位", [this]() { return m_params.faceDetectEnabled; },
                  [this](bool v) { m_params.faceDetectEnabled = v; });
            check(L"人脸区域柔化提亮", [this]() { return m_params.faceEnhance; }, [this](bool v) { m_params.faceEnhance = v; });
            button(L"立即检测人脸", [this]() { detectFace(); }); // 检测
            label(L"人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。", S(60));
            break; // 结束
        default: // 预设
            section(L"预设"); // 标题
            {
                std::vector<std::wstring> names = presetNameList(); // 名称
                if (m_presetSel < 0 && !names.empty()) m_presetSel = 0; // 默认
                listRow(L"预设列表", 2, names, S(230), [this]() { return m_presetSel; },
                        [this](int v) { m_presetSel = v; },
                        [this](int index)
                        {
                            const std::vector<Preset> list = allPresets(); // 全部
                            if (index >= 0 && index < int(list.size()))
                                applyPresetByName(utf8ToWide(list[size_t(index)].name)); // 套用
                        });
            }
            button(L"套用所选预设", [this]()
            {
                const std::vector<Preset> list = allPresets(); // 全部
                if (m_presetSel >= 0 && m_presetSel < int(list.size()))
                    applyPresetByName(utf8ToWide(list[size_t(m_presetSel)].name)); // 套用
            });
            button(L"保存当前为预设…", [this]() { savePresetDialog(); }); // 保存
            button(L"删除所选预设", [this]() { deleteSelectedPreset(); }); // 删除
            button(L"导入预设文件…", [this]() { importPresetDialog(); }); // 导入
            button(L"导出所选预设…", [this]() { exportSelectedPreset(); }); // 导出
            section(L"编辑"); // 标题
            button(L"复制设置", [this]() { copySettings(); }); // 复制
            button(L"粘贴设置", [this]() { pasteSettings(); }); // 粘贴
            button(L"重置全部", [this]() { resetAll(); }); // 重置
            break; // 结束
        }
        // 计算控件矩形。
        const int contentTop = m_leftRect.top + S(8) + S(28) * 2 + S(6); // 内容顶
        const int contentBottom = m_leftRect.bottom; // 内容底
        const int x = m_leftRect.left + S(8); // 左
        const int width = (m_leftRect.right - m_leftRect.left) - S(16); // 宽
        auto place = [&]() // 放置
        {
            int y = contentTop - m_scroll; // 起始 y
            for (XuWidget& w : m_widgets) // 遍历
            {
                w.rect = {x, y, x + width, y + w.height}; // 矩形
                y += w.height + S(4); // 前进
            }
            m_contentHeight = (y + m_scroll) - contentTop; // 内容高
        };
        place(); // 先放
        const int maxScroll = std::max(0, m_contentHeight - (contentBottom - contentTop)); // 最大滚动
        if (m_scroll > maxScroll) // 越界
        {
            m_scroll = maxScroll; // 钳制
            place(); // 重放
        }
        if (m_scroll < 0) m_scroll = 0; // 下限
    }

    // ------------------------------ 绘制 ----------------------------------------

    // 画文字。
    void App::drawText(Gdiplus::Graphics& g, const std::wstring& text, RECT rect, uint32_t color,
                       float size, bool bold, int align, bool wrap) // 文字
    {
        if (text.empty()) return; // 空文本
        const int px = int(size * m_dpi + 0.5f); // 像素字号
        auto it = m_fonts.find({px, bold}); // 查缓存
        if (it == m_fonts.end()) // 没有
        {
            Gdiplus::Font* font = new Gdiplus::Font(m_family.get(), float(px),
                                                    bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                                                    Gdiplus::UnitPixel); // 新建
            it = m_fonts.emplace(std::make_pair(px, bold), font).first; // 缓存
        }
        Gdiplus::SolidBrush brush(gdip(color)); // 画刷
        Gdiplus::StringFormat format; // 格式
        format.SetAlignment(align == 1
                                ? Gdiplus::StringAlignmentCenter
                                : (align == 2 ? Gdiplus::StringAlignmentFar : Gdiplus::StringAlignmentNear)); // 横向
        format.SetLineAlignment(wrap ? Gdiplus::StringAlignmentNear : Gdiplus::StringAlignmentCenter); // 纵向
        format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter); // 省略号
        format.SetFormatFlags(wrap ? Gdiplus::StringFormatFlagsLineLimit : Gdiplus::StringFormatFlagsNoWrap); // 换行
        const Gdiplus::RectF r(float(rect.left), float(rect.top), float(rect.right - rect.left),
                               float(rect.bottom - rect.top)); // 矩形
        g.DrawString(text.c_str(), int(text.size()), it->second, r, &format, &brush); // 绘制
    }

    // 圆角填充。
    void App::fillRound(Gdiplus::Graphics& g, RECT rect, int radius, uint32_t color) // 填充
    {
        Gdiplus::SolidBrush brush(gdip(color)); // 画刷
        const float w = float(rect.right - rect.left), h = float(rect.bottom - rect.top); // 尺寸
        if (radius <= 0 || w <= 0 || h <= 0) // 直角
        {
            g.FillRectangle(&brush, Gdiplus::RectF(float(rect.left), float(rect.top), w, h)); // 直接填
            return; // 返回
        }
        const float d = float(std::min(radius * 2, int(std::min(w, h)))); // 直径
        Gdiplus::GraphicsPath path; // 路径
        path.AddArc(float(rect.left), float(rect.top), d, d, 180, 90); // 左上
        path.AddArc(float(rect.right) - d, float(rect.top), d, d, 270, 90); // 右上
        path.AddArc(float(rect.right) - d, float(rect.bottom) - d, d, d, 0, 90); // 右下
        path.AddArc(float(rect.left), float(rect.bottom) - d, d, d, 90, 90); // 左下
        path.CloseFigure(); // 闭合
        g.FillPath(&brush, &path); // 填充
    }

    // 圆角描边。
    void App::strokeRound(Gdiplus::Graphics& g, RECT rect, int radius, uint32_t color, float width) // 描边
    {
        Gdiplus::Pen pen(gdip(color), width); // 画笔
        const float w = float(rect.right - rect.left), h = float(rect.bottom - rect.top); // 尺寸
        if (radius <= 0 || w <= 0 || h <= 0) // 直角
        {
            g.DrawRectangle(&pen, Gdiplus::RectF(float(rect.left), float(rect.top), w, h)); // 矩形
            return; // 返回
        }
        const float d = float(std::min(radius * 2, int(std::min(w, h)))); // 直径
        Gdiplus::GraphicsPath path; // 路径
        path.AddArc(float(rect.left), float(rect.top), d, d, 180, 90); // 左上
        path.AddArc(float(rect.right) - d, float(rect.top), d, d, 270, 90); // 右上
        path.AddArc(float(rect.right) - d, float(rect.bottom) - d, d, d, 0, 90); // 右下
        path.AddArc(float(rect.left), float(rect.bottom) - d, d, d, 90, 90); // 左下
        path.CloseFigure(); // 闭合
        g.DrawPath(&pen, &path); // 描边
    }

    // 绘制全部。
    void App::paint(HDC hdc) // 绘制
    {
        RECT client; // 客户区
        GetClientRect(m_hwnd, &client); // 取
        const int w = std::max(1, int(client.right)), h = std::max(1, int(client.bottom)); // 尺寸
        Gdiplus::Bitmap buffer(w, h, PixelFormat32bppPARGB); // 后台缓冲
        Gdiplus::Graphics g(&buffer); // 画布
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias); // 抗锯齿
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit); // 文字
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf); // 像素对齐
        const Theme& theme = themeAt(m_settings.theme); // 主题
        g.Clear(gdip(theme.back)); // 背景
        paintToolbar(g); // 工具栏
        paintLeft(g); // 左栏
        paintCenter(g); // 中央
        paintRight(g); // 右栏
        paintStatus(g); // 状态栏
        Gdiplus::Graphics screen(hdc); // 屏幕画布
        screen.DrawImage(&buffer, 0, 0); // 一次贴图
    }

    // 工具栏。
    void App::paintToolbar(Gdiplus::Graphics& g) // 工具栏
    {
        const Theme& theme = themeAt(m_settings.theme); // 主题
        RECT bar = {
            0, 0, m_leftRect.right + (m_centerRect.right - m_centerRect.left) + (m_rightRect.right - m_rightRect.left),
            S(48)
        }; // 全宽
        GetClientRect(m_hwnd, &bar); // 真实宽
        bar.bottom = S(48); // 高
        fillRound(g, bar, 0, theme.panel); // 背景
        Gdiplus::Pen line(gdip(theme.border), 1.0f); // 分隔线
        g.DrawLine(&line, 0.0f, float(bar.bottom - 1), float(bar.right), float(bar.bottom - 1)); // 底线
        m_toolbarRects.clear(); // 清命中区
        m_toolbarIds.clear(); // 清编号
        struct Item
        {
            const wchar_t* text;
            int id;
            int width;
        }; // 按钮定义
        const Item items[] = {
            {L"打开", ToolOpen, 58}, {L"保存", ToolSave, 58}, {L"导出", ToolExport, 58}, {L"批处理", ToolBatch, 66},
            {L"撤销", ToolUndo, 58}, {L"重做", ToolRedo, 58}, {L"对比", ToolCompare, 58}, {L"适应", ToolFit, 58},
            {L"100%", ToolActual, 58}, {L"吸管", ToolPick, 58}, {L"人脸", ToolFace, 58}
        };
        int x = S(10); // 起始 x
        for (const Item& item : items) // 遍历
        {
            RECT r = {x, S(9), x + S(item.width), S(39)}; // 矩形
            const bool hover = PtInRect(&r, m_mouse) != FALSE; // 悬停
            const bool enabled = !(m_source.empty() && (item.id == ToolSave || item.id == ToolExport || item.id ==
                ToolCompare
                || item.id == ToolFit || item.id == ToolActual || item.id == ToolPick
                || item.id == ToolFace)); // 无图禁用
            fillRound(g, r, S(8), hover && enabled ? theme.buttonHover : theme.button); // 底色
            strokeRound(g, r, S(8), theme.border); // 描边
            drawText(g, item.text, r, enabled ? theme.text : theme.subText, 13.0f, false, 1); // 文字
            m_toolbarRects.push_back(r); // 记录
            m_toolbarIds.push_back(item.id); // 记录
            x += S(item.width) + S(6); // 前进
            if (item.id == ToolBatch || item.id == ToolRedo) // 分组长
            {
                x += S(6); // 间距
                g.DrawLine(&line, float(x - S(8)), float(S(14)), float(x - S(8)), float(S(34))); // 分隔
            }
        }
        // 主题按钮。
        {
            RECT r = {x, S(9), x + S(168), S(39)}; // 矩形
            fillRound(g, r, S(8), PtInRect(&r, m_mouse) ? theme.buttonHover : theme.button); // 底色
            strokeRound(g, r, S(8), theme.border); // 描边
            drawText(g, L"主题：" + theme.nameZh + L"  ▾", r, theme.text, 12.0f, false, 1); // 文字
            m_toolbarRects.push_back(r); // 记录
            m_toolbarIds.push_back(ToolTheme); // 编号
        }
        // 关于按钮靠右。
        {
            RECT client; // 客户区
            GetClientRect(m_hwnd, &client); // 取
            RECT r = {client.right - S(76), S(9), client.right - S(12), S(39)}; // 矩形
            fillRound(g, r, S(8), PtInRect(&r, m_mouse) ? theme.buttonHover : theme.button); // 底色
            strokeRound(g, r, S(8), theme.border); // 描边
            drawText(g, L"关于", r, theme.text, 12.0f, false, 1); // 文字
            m_toolbarRects.push_back(r); // 记录
            m_toolbarIds.push_back(ToolAbout); // 编号
        }
    }

    // 左侧面板。
    void App::paintLeft(Gdiplus::Graphics& g) // 左侧
    {
        const Theme& theme = themeAt(m_settings.theme); // 主题
        fillRound(g, m_leftRect, 0, theme.panel); // 底色
        Gdiplus::Pen line(gdip(theme.border), 1.0f); // 线
        g.DrawLine(&line, float(m_leftRect.right - 1), float(m_leftRect.top), float(m_leftRect.right - 1),
                   float(m_leftRect.bottom)); // 右线
        // 页签。
        const wchar_t* tabs[10] = {L"导入", L"快速", L"胶片", L"明暗", L"颜色", L"细节", L"特效", L"几何", L"视觉", L"预设"}; // 名称
        m_tabRects.clear(); // 清
        const int tabW = (m_leftRect.right - m_leftRect.left - S(16)) / 5; // 宽
        for (int i = 0; i < 10; ++i) // 两行
        {
            const int col = i % 5, row = i / 5; // 行列
            RECT r = {
                m_leftRect.left + S(8) + col * tabW, m_leftRect.top + S(8) + row * S(28),
                m_leftRect.left + S(8) + (col + 1) * tabW - S(2), m_leftRect.top + S(8) + row * S(28) + S(26)
            }; // 矩形
            const bool active = i == m_activeTab; // 当前
            const bool hover = PtInRect(&r, m_mouse) != FALSE; // 悬停
            if (active) fillRound(g, r, S(7), theme.accentSoft); // 选中底
            else if (hover) fillRound(g, r, S(7), theme.well); // 悬停底
            drawText(g, tabs[i], r, active ? theme.accent : theme.subText, 12.0f, active, 1); // 文字
            if (active) // 选中线
            {
                RECT u = {r.left + S(10), r.bottom - S(4), r.right - S(10), r.bottom - S(2)}; // 下划线
                fillRound(g, u, S(1), theme.accent); // 画
            }
            m_tabRects.push_back(r); // 记录
        }
        // 内容裁剪。
        const int contentTop = m_leftRect.top + S(8) + S(28) * 2 + S(6); // 内容顶
        Gdiplus::GraphicsState state = g.Save(); // 保存
        g.SetClip(Gdiplus::RectF(float(m_leftRect.left), float(contentTop),
                                 float(m_leftRect.right - m_leftRect.left),
                                 float(m_leftRect.bottom - contentTop))); // 裁剪
        for (size_t i = 0; i < m_widgets.size(); ++i) paintWidget(g, i); // 逐个
        g.Restore(state); // 恢复
        // 滚动条。
        const int visible = int(m_leftRect.bottom) - contentTop; // 可见高
        if (m_contentHeight > visible) // 需要滚动
        {
            const int trackX = m_leftRect.right - S(6); // 轨道
            const int thumbH = std::max(S(30), visible * visible / m_contentHeight); // 滑块高
            const int maxScroll = std::max(1, m_contentHeight - visible); // 最大滚动
            const int thumbY = contentTop + (visible - thumbH) * m_scroll / maxScroll; // 滑块位置
            RECT tr = {trackX, contentTop, trackX + S(4), m_leftRect.bottom}; // 轨道
            fillRound(g, tr, S(2), theme.well); // 轨道色
            RECT th = {trackX, thumbY, trackX + S(4), thumbY + thumbH}; // 滑块
            fillRound(g, th, S(2), theme.accent); // 滑块色
        }
    }

    // 单个控件。
    void App::paintWidget(Gdiplus::Graphics& g, size_t index) // 控件
    {
        const XuWidget& w = m_widgets[index]; // 引用
        const Theme& theme = themeAt(m_settings.theme); // 主题
        RECT r = w.rect; // 矩形
        if (r.bottom < m_leftRect.top || r.top > m_leftRect.bottom) return; // 完全不可见
        switch (w.kind) // 类型
        {
        case WKind::Section: // 分组
            {
                RECT bar = {r.left + S(2), r.top + S(9), r.left + S(5), r.top + S(25)}; // 竖条
                fillRound(g, bar, S(2), theme.accent); // 画
                drawText(g, w.label, {r.left + S(12), r.top, r.right, r.top + S(30)}, theme.accent, 13.0f, true,
                         0); // 标题
                Gdiplus::Pen line(gdip(theme.border), 1.0f); // 线
                g.DrawLine(&line, float(r.left + S(2)), float(r.bottom - S(2)), float(r.right - S(2)),
                           float(r.bottom - S(2))); // 分隔
                break; // 结束
            }
        case WKind::Label: // 说明
            drawText(g, w.label, {r.left + S(4), r.top, r.right - S(4), r.bottom}, theme.subText, 11.5f, false, 0,
                     true); // 文字
            break; // 结束
        case WKind::Slider: // 滑块
            {
                const double value = w.get ? w.get() : 0.0; // 当前值
                drawText(g, w.label, {r.left + S(2), r.top, r.right - S(60), r.top + S(26)}, theme.text, 12.0f, false,
                         0); // 标签
                drawText(g, fmtDouble(value, w.dec), {r.right - S(72), r.top, r.right - S(4), r.top + S(26)},
                         theme.accent, 12.0f, false, 2); // 值
                RECT track = {r.left + S(8), r.top + S(31), r.right - S(8), r.top + S(35)}; // 轨道
                fillRound(g, track, S(2), theme.border); // 轨道底
                const double t = clampd((value - w.minv) / std::max(1e-9, w.maxv - w.minv), 0.0, 1.0); // 比例
                const int knobX = track.left + int((track.right - track.left) * t); // 手柄 x
                if (knobX > track.left) // 有填充
                {
                    RECT fill = {track.left, track.top, knobX, track.bottom}; // 填充区
                    fillRound(g, fill, S(2), theme.accent); // 填充
                }
                const int radius = (m_activeSlider == int(index)) ? S(8) : S(7); // 半径
                RECT knob = {
                    knobX - radius, track.top + S(2) - radius, knobX + radius, track.top + S(2) + radius
                }; // 手柄
                fillRound(g, knob, radius, theme.text); // 手柄底
                strokeRound(g, knob, radius, theme.accent); // 手柄边
                break; // 结束
            }
        case WKind::Check: // 复选
            {
                const bool checked = w.getB ? w.getB() : false; // 状态
                RECT box = {
                    r.left + S(2), r.top + (r.bottom - r.top - S(16)) / 2, r.left + S(18),
                    r.top + (r.bottom - r.top - S(16)) / 2 + S(16)
                }; // 方框
                fillRound(g, box, S(4), checked ? theme.accent : theme.well); // 底色
                strokeRound(g, box, S(4), checked ? theme.accent : theme.border); // 边
                if (checked) // 勾
                {
                    Gdiplus::Pen pen(gdip(theme.panel), 2.0f); // 笔
                    g.DrawLine(&pen, float(box.left + S(4)), float(box.top + S(8)), float(box.left + S(7)),
                               float(box.top + S(11))); // 左
                    g.DrawLine(&pen, float(box.left + S(7)), float(box.top + S(11)), float(box.left + S(12)),
                               float(box.top + S(5))); // 右
                }
                drawText(g, w.label, {r.left + S(26), r.top, r.right, r.bottom}, theme.text, 12.0f, false, 0); // 文字
                break; // 结束
            }
        case WKind::Combo: // 下拉
            {
                drawText(g, w.label, {r.left + S(2), r.top, r.right, r.top + S(22)}, theme.subText, 11.0f, false,
                         0); // 标签
                RECT box = {r.left + S(2), r.top + S(22), r.right - S(2), r.top + S(50)}; // 框
                fillRound(g, box, S(7), theme.well); // 底色
                strokeRound(g, box, S(7), theme.border); // 边
                const int idx = clampi(w.getI ? w.getI() : 0, 0, int(w.items.size()) - 1); // 索引
                if (!w.items.empty()) // 有项
                    drawText(g, w.items[size_t(idx)], {box.left + S(8), box.top, box.right - S(24), box.bottom},
                             theme.text, 12.0f, false, 0); // 文本
                Gdiplus::SolidBrush arrow(gdip(theme.subText)); // 箭头刷
                Gdiplus::PointF pts[3] = {
                    {float(box.right - S(18)), float(box.top + S(12))},
                    {float(box.right - S(8)), float(box.top + S(12))},
                    {float(box.right - S(13)), float(box.top + S(18))}
                }; // 三角
                g.FillPolygon(&arrow, pts, 3); // 绘制
                break; // 结束
            }
        case WKind::Button: // 按钮
            {
                const bool hover = PtInRect(&r, m_mouse) != FALSE; // 悬停
                fillRound(g, r, S(7), hover ? theme.buttonHover : theme.button); // 底
                strokeRound(g, r, S(7), theme.border); // 边
                drawText(g, w.label, r, theme.text, 12.0f, false, 1); // 文字
                break; // 结束
            }
        case WKind::Text: // 文本
            {
                drawText(g, w.label, {r.left + S(2), r.top, r.right, r.top + S(22)}, theme.subText, 11.0f, false,
                         0); // 标签
                RECT box = {r.left + S(2), r.top + S(22), r.right - S(2), r.top + S(50)}; // 框
                fillRound(g, box, S(7), theme.well); // 底
                strokeRound(g, box, S(7), theme.border); // 边
                if (m_editingWidget != index) // 非编辑状态
                {
                    const std::wstring value = w.getS ? w.getS() : std::wstring(); // 值
                    drawText(g, value.empty() ? L"点击输入…" : value,
                             {box.left + S(8), box.top, box.right - S(8), box.bottom},
                             value.empty() ? theme.subText : theme.text, 12.0f, false, 0); // 文字
                }
                break; // 结束
            }
        case WKind::List: // 列表
            {
                drawText(g, w.label, {r.left + S(2), r.top, r.right, r.top + S(18)}, theme.subText, 11.0f, false,
                         0); // 标题
                RECT box = {r.left + S(2), r.top + S(18), r.right - S(2), r.bottom}; // 框
                fillRound(g, box, S(7), theme.well); // 底
                strokeRound(g, box, S(7), theme.border); // 边
                const int itemH = S(24); // 行高
                const int visible = std::max(1, (int(box.bottom) - int(box.top) - S(4)) / itemH); // 可见行
                int scroll = 0; // 滚动
                auto it = m_listScroll.find(w.id); // 查
                if (it != m_listScroll.end()) scroll = it->second; // 取
                scroll = clampi(scroll, 0, std::max(0, int(w.items.size()) - visible)); // 钳制
                const int selected = w.getI ? w.getI() : -1; // 选中
                for (int i = 0; i < visible && scroll + i < int(w.items.size()); ++i) // 绘制可见项
                {
                    const int idx = scroll + i; // 索引
                    RECT ir = {
                        box.left + S(3), box.top + S(2) + i * itemH, box.right - S(3), box.top + S(2) + (i + 1) * itemH
                    }; // 行
                    if (idx == selected) fillRound(g, ir, S(5), theme.accent); // 选中底
                    drawText(g, w.items[size_t(idx)], {ir.left + S(6), ir.top, ir.right - S(6), ir.bottom},
                             idx == selected ? theme.panel : theme.text, 11.5f, false, 0); // 文字
                }
                if (w.items.empty()) // 空
                    drawText(g, L"（空）", {box.left + S(8), box.top, box.right - S(8), box.bottom}, theme.subText, 11.0f,
                             false, 1); // 提示
                break; // 结束
            }
        }
    }

    // 中央查看器与胶片条。
    void App::paintCenter(Gdiplus::Graphics& g) // 中央
    {
        const Theme& theme = themeAt(m_settings.theme); // 主题
        fillRound(g, m_centerRect, 0, theme.viewerBack); // 背景
        if (m_preview.empty()) // 无图
        {
            drawText(g, L"光影工坊 XuVision Studio", {
                         m_viewerRect.left, m_viewerRect.top + S(80), m_viewerRect.right, m_viewerRect.top + S(130)
                     },
                     theme.text, 26.0f, true, 1); // 标题
            drawText(g, L"把照片拖进窗口，或点击左上角“打开”开始 · 作者：徐某",
                     {m_viewerRect.left, m_viewerRect.top + S(140), m_viewerRect.right, m_viewerRect.top + S(180)},
                     theme.subText, 13.0f, false, 1); // 提示
        }
        else // 有图
        {
            const int imgW = m_preview.width, imgH = m_preview.height; // 尺寸
            const int availW = std::max(16, int(m_viewerRect.right - m_viewerRect.left) - S(28)); // 可用宽
            const int availH = std::max(16, int(m_viewerRect.bottom - m_viewerRect.top) - S(28)); // 可用高
            double scale = m_fit ? std::min(double(availW) / imgW, double(availH) / imgH) : m_zoom; // 比例
            scale = clampd(scale, 0.02, 8.0); // 钳制
            const int dw = std::max(1, int(imgW * scale)), dh = std::max(1, int(imgH * scale)); // 显示尺寸
            const int x = (m_viewerRect.left + m_viewerRect.right - dw) / 2 + int(m_panX); // x
            const int y = (m_viewerRect.top + m_viewerRect.bottom - dh) / 2 + int(m_panY); // y
            m_imageRect = {x, y, x + dw, y + dh}; // 记录
            RECT shadow = {x - S(2), y - S(2), x + dw + S(2), y + dh + S(2)}; // 阴影
            fillRound(g, shadow, S(3), theme.dark ? 0xFF000000 : 0x30000000); // 阴影
            Gdiplus::Bitmap previewBmp(imgW, imgH, imgW * 4, PixelFormat32bppARGB,
                                       reinterpret_cast<BYTE*>(m_preview.px.data())); // 预览位图
            Gdiplus::Bitmap sourceBmp(m_source.width, m_source.height, m_source.width * 4, PixelFormat32bppARGB,
                                      reinterpret_cast<BYTE*>(m_source.px.data())); // 源图位图
            g.SetInterpolationMode(scale < 1.0
                                       ? Gdiplus::InterpolationModeHighQualityBicubic
                                       : Gdiplus::InterpolationModeNearestNeighbor); // 插值
            if (m_compare) // 对比
            {
                Gdiplus::GraphicsState st = g.Save(); // 保存
                g.SetClip(Gdiplus::RectF(float(x), float(y), float(dw) / 2, float(dh))); // 左半
                g.DrawImage(&sourceBmp, Gdiplus::RectF(float(x), float(y), float(dw), float(dh)),
                            0.0f, 0.0f, float(m_source.width), float(m_source.height), Gdiplus::UnitPixel); // 原图
                g.Restore(st); // 恢复
                st = g.Save(); // 保存
                g.SetClip(Gdiplus::RectF(float(x + dw / 2), float(y), float(dw - dw / 2), float(dh))); // 右半
                g.DrawImage(&previewBmp, Gdiplus::RectF(float(x), float(y), float(dw), float(dh)),
                            0.0f, 0.0f, float(imgW), float(imgH), Gdiplus::UnitPixel); // 效果
                g.Restore(st); // 恢复
                Gdiplus::Pen divider(gdip(theme.accent), 2.0f); // 分界线
                g.DrawLine(&divider, float(x + dw / 2), float(y), float(x + dw / 2), float(y + dh)); // 画
                drawText(g, L"A 原图", {x + S(8), y + S(6), x + S(90), y + S(30)}, theme.panel, 12.0f, true, 0); // 标签
                drawText(g, L"B 效果", {x + dw / 2 + S(8), y + S(6), x + dw / 2 + S(90), y + S(30)}, theme.panel, 12.0f,
                         true, 0); // 标签
            }
            else // 单图
            {
                g.DrawImage(&previewBmp, Gdiplus::RectF(float(x), float(y), float(dw), float(dh)),
                            0.0f, 0.0f, float(imgW), float(imgH), Gdiplus::UnitPixel); // 绘制
            }
            if (m_faceRect.right > m_faceRect.left && m_faceRect.bottom > m_faceRect.top) // 人脸框
            {
                const double fx = scale * m_source.width / m_preview.width; // 源到预览比例
                RECT fr = {
                    x + int(m_faceRect.left * scale), y + int(m_faceRect.top * scale),
                    x + int(m_faceRect.right * scale), y + int(m_faceRect.bottom * scale)
                }; // 映射
                (void)fx; // 比例仅作说明
                Gdiplus::Pen pen(gdip(theme.accent), 2.0f); // 笔
                pen.SetDashStyle(Gdiplus::DashStyleDash); // 虚线
                g.DrawRectangle(&pen, Gdiplus::RectF(float(fr.left), float(fr.top), float(fr.right - fr.left),
                                                     float(fr.bottom - fr.top))); // 画
            }
            if (m_pick) // 吸管十字
            {
                Gdiplus::Pen pen(gdip(theme.accent), 1.0f); // 笔
                g.DrawLine(&pen, float(m_mouse.x - 12), float(m_mouse.y), float(m_mouse.x + 12), float(m_mouse.y)); // 横
                g.DrawLine(&pen, float(m_mouse.x), float(m_mouse.y - 12), float(m_mouse.x), float(m_mouse.y + 12)); // 竖
            }
            // 缩放标签。
            char zoom[32]; // 缓冲
            snprintf(zoom, sizeof(zoom), "%.0f%%", scale * 100.0); // 格式化
            drawText(g, L"缩放 " + utf8ToWide(zoom), {
                         m_viewerRect.left + S(10), m_viewerRect.top + S(8), m_viewerRect.left + S(140),
                         m_viewerRect.top + S(30)
                     },
                     theme.subText, 11.5f, false, 0); // 显示
        }
        // 胶片条。
        if (m_filmRect.bottom > m_filmRect.top) // 可见
        {
            fillRound(g, m_filmRect, 0, theme.panelAlt); // 背景
            Gdiplus::Pen line(gdip(theme.border), 1.0f); // 线
            g.DrawLine(&line, float(m_filmRect.left), float(m_filmRect.top), float(m_filmRect.right),
                       float(m_filmRect.top)); // 顶线
            m_prevRect = {
                m_filmRect.left + S(8), m_filmRect.top + S(34), m_filmRect.left + S(36), m_filmRect.top + S(78)
            }; // 上一张
            m_nextRect = {
                m_filmRect.right - S(36), m_filmRect.top + S(34), m_filmRect.right - S(8), m_filmRect.top + S(78)
            }; // 下一张
            fillRound(g, m_prevRect, S(6), theme.button); // 底
            fillRound(g, m_nextRect, S(6), theme.button); // 底
            drawText(g, L"‹", m_prevRect, theme.text, 20.0f, true, 1); // 箭头
            drawText(g, L"›", m_nextRect, theme.text, 20.0f, true, 1); // 箭头
            m_filmRects.clear(); // 清缩略图
            if (m_files.empty()) // 空
            {
                drawText(g, L"胶片条：尚未加入照片", {
                             m_filmRect.left + S(46), m_filmRect.top, m_filmRect.right - S(46), m_filmRect.bottom
                         },
                         theme.subText, 12.0f, false, 1); // 提示
            }
            else // 有图
            {
                const int thumbW = S(104), thumbH = S(84), gap = S(8); // 尺寸
                const int areaL = m_filmRect.left + S(44), areaR = m_filmRect.right - S(44); // 区域
                int startX = areaL - m_filmOffset; // 起始
                for (int i = 0; i < int(m_files.size()); ++i) // 遍历
                {
                    RECT tr = {startX, m_filmRect.top + S(10), startX + thumbW, m_filmRect.top + S(10) + thumbH}; // 缩略图
                    startX += thumbW + gap; // 前进
                    if (tr.right < areaL || tr.left > areaR) // 不可见
                        continue; // 跳过
                    const bool current = i == m_index; // 当前
                    fillRound(g, tr, S(6), current ? theme.accentSoft : theme.well); // 底
                    strokeRound(g, tr, S(6), current ? theme.accent : theme.border); // 边
                    RECT inner = {tr.left + S(4), tr.top + S(4), tr.right - S(4), tr.bottom - S(18)}; // 图像区
                    if (i < int(m_thumbs.size()) && !m_thumbs[size_t(i)].empty()) // 有缩略图
                    {
                        const Bitmap& thumb = m_thumbs[size_t(i)]; // 缩略图
                        const int tw = thumb.width, th = thumb.height; // 尺寸
                        const double s = std::min(double(inner.right - inner.left) / tw,
                                                  double(inner.bottom - inner.top) / th); // 比例
                        const int w2 = std::max(1, int(tw * s)), h2 = std::max(1, int(th * s)); // 显示尺寸
                        const int ix = inner.left + (inner.right - inner.left - w2) / 2; // x
                        const int iy = inner.top + (inner.bottom - inner.top - h2) / 2; // y
                        Gdiplus::Bitmap tb(tw, th, tw * 4, PixelFormat32bppARGB,
                                           reinterpret_cast<BYTE*>(const_cast<uint32_t*>(thumb.px.data()))); // 位图
                        g.DrawImage(&tb, Gdiplus::RectF(float(ix), float(iy), float(w2), float(h2)),
                                    0.0f, 0.0f, float(tw), float(th), Gdiplus::UnitPixel); // 绘制
                    }
                    drawText(g, std::to_wstring(i + 1), {tr.left, tr.bottom - S(18), tr.right, tr.bottom},
                             current ? theme.accent : theme.subText, 10.5f, current, 1); // 序号
                    m_filmRects.push_back(tr); // 记录
                }
            }
        }
    }

    // 右侧面板。
    void App::paintRight(Gdiplus::Graphics& g) // 右侧
    {
        const Theme& theme = themeAt(m_settings.theme); // 主题
        fillRound(g, m_rightRect, 0, theme.panel); // 底色
        Gdiplus::Pen line(gdip(theme.border), 1.0f); // 线
        g.DrawLine(&line, float(m_rightRect.left), float(m_rightRect.top), float(m_rightRect.left),
                   float(m_rightRect.bottom)); // 左线
        const int innerL = m_rightRect.left + S(12), innerR = m_rightRect.right - S(12); // 内边距
        int y = m_rightRect.top + S(10); // 起始 y
        drawText(g, L"直方图", {innerL, y, innerR, y + S(22)}, theme.text, 12.5f, true, 0); // 标题
        y += S(24); // 前进
        m_histRect = {innerL, y, innerR, y + S(150)}; // 直方图区域
        fillRound(g, m_histRect, S(6), theme.well); // 底
        strokeRound(g, m_histRect, S(6), theme.border); // 边
        if (m_histogram.maxCount > 1) // 有数据
        {
            auto drawChannel = [&](const int* data, uint32_t color) // 单通道
            {
                Gdiplus::GraphicsPath path; // 路径
                const float left = float(m_histRect.left + 2), right = float(m_histRect.right - 2); // 左右
                const float top = float(m_histRect.top + 2), bottom = float(m_histRect.bottom - 2); // 上下
                path.AddLine(Gdiplus::PointF(left, bottom), Gdiplus::PointF(left, bottom)); // 起点
                for (int i = 0; i < 256; ++i) // 每个桶
                {
                    const double v = double(data[i]) / m_histogram.maxCount; // 归一化
                    const double s = std::sqrt(clampd(v, 0.0, 1.0)); // 平方根压缩
                    const float px = left + (right - left) * i / 255.0f; // x
                    const float py = bottom - float((bottom - top) * s); // y
                    path.AddLine(Gdiplus::PointF(px, py), Gdiplus::PointF(px, py)); // 加点
                }
                path.AddLine(Gdiplus::PointF(right, bottom), Gdiplus::PointF(right, bottom)); // 终点
                path.CloseFigure(); // 闭合
                Gdiplus::SolidBrush brush(gdip(color)); // 刷
                g.FillPath(&brush, &path); // 填充
            };
            drawChannel(m_histogram.red, 0x60FF5050); // 红
            drawChannel(m_histogram.green, 0x6050FF70); // 绿
            drawChannel(m_histogram.blue, 0x605070FF); // 蓝
        }
        else // 无数据
        {
            drawText(g, L"无数据", m_histRect, theme.subText, 12.0f, false, 1); // 提示
        }
        y = m_histRect.bottom + S(6); // 前进
        // 通道按钮。
        m_channelRects.clear(); // 清
        const wchar_t* channels[4] = {L"RGB", L"R", L"G", L"B"}; // 通道
        const int cw = (innerR - innerL - S(18)) / 4; // 宽
        for (int i = 0; i < 4; ++i) // 遍历
        {
            RECT r = {innerL + i * (cw + S(6)), y, innerL + i * (cw + S(6)) + cw, y + S(26)}; // 矩形
            const bool active = i == m_curveChannel; // 当前
            fillRound(g, r, S(6), active ? theme.accentSoft : theme.button); // 底
            strokeRound(g, r, S(6), active ? theme.accent : theme.border); // 边
            drawText(g, channels[i], r, active ? theme.accent : theme.text, 11.5f, active, 1); // 文字
            m_channelRects.push_back(r); // 记录
        }
        y += S(32); // 前进
        const wchar_t* channelName[4] = {L"RGB", L"红", L"绿", L"蓝"}; // 名称
        drawText(g, std::wstring(L"曲线 · ") + channelName[m_curveChannel], {innerL, y, innerR, y + S(22)}, theme.text,
                 12.5f, true, 0); // 标题
        y += S(24); // 前进
        int curveSize = innerR - innerL; // 方形边长
        const int available = int(m_rightRect.bottom) - y - S(90); // 剩余高度
        curveSize = std::min(curveSize, std::max(S(110), available)); // 随窗口收缩
        m_curveRect = {innerL, y, innerL + curveSize, y + curveSize}; // 曲线区
        fillRound(g, m_curveRect, S(6), theme.well); // 底
        strokeRound(g, m_curveRect, S(6), theme.border); // 边
        const float cl = float(m_curveRect.left + 4), cr = float(m_curveRect.right - 4); // 左右
        const float ct = float(m_curveRect.top + 4), cb = float(m_curveRect.bottom - 4); // 上下
        Gdiplus::Pen grid(gdip(theme.dark ? 0x30FFFFFF : 0x22000000), 1.0f); // 网格
        for (int i = 1; i < 4; ++i) // 四等分
        {
            const float gx = cl + (cr - cl) * i / 4.0f; // x
            const float gy = ct + (cb - ct) * i / 4.0f; // y
            g.DrawLine(&grid, gx, ct, gx, cb); // 竖
            g.DrawLine(&grid, cl, gy, cr, gy); // 横
        }
        Gdiplus::Pen diag(gdip(theme.subText), 1.0f); // 对角线
        diag.SetDashStyle(Gdiplus::DashStyleDash); // 虚线
        g.DrawLine(&diag, cl, cb, cr, ct); // 画
        const int channel = m_curveChannel; // 通道
        const std::vector<CurvePoint>& pts = channel == 0
                                                 ? m_params.curve.rgb
                                                 : (channel == 1
                                                        ? m_params.curve.red
                                                        : (channel == 2 ? m_params.curve.green : m_params.curve.blue));
        // 曲线
        const uint32_t curveColor = channel == 1
                                        ? 0xFFE86A6A
                                        : (channel == 2
                                               ? 0xFF62D07A
                                               : (channel == 3 ? 0xFF6C8CFF : theme.accent)); // 颜色
        Gdiplus::Pen curvePen(gdip(curveColor), 2.0f); // 笔
        Gdiplus::GraphicsPath curvePath; // 路径
        for (int i = 0; i <= 128; ++i) // 采样
        {
            const double t = i / 128.0; // 输入
            const double v = sampleCurve(pts, t); // 输出
            const float px = cl + float((cr - cl) * t); // x
            const float py = cb - float((cb - ct) * v); // y
            if (i == 0) curvePath.StartFigure(); // 起点
            curvePath.AddLine(Gdiplus::PointF(px, py), Gdiplus::PointF(px, py)); // 加点
        }
        g.DrawPath(&curvePen, &curvePath); // 画曲线
        for (const CurvePoint& p : pts) // 控制点
        {
            const float px = cl + float((cr - cl) * clampd(p.x, 0.0, 1.0)); // x
            const float py = cb - float((cb - ct) * clampd(p.y, 0.0, 1.0)); // y
            Gdiplus::SolidBrush brush(gdip(theme.text)); // 刷
            g.FillEllipse(&brush, px - S(4), py - S(4), float(S(8)), float(S(8))); // 圆点
            Gdiplus::Pen pen(gdip(curveColor), 1.5f); // 边
            g.DrawEllipse(&pen, px - S(4), py - S(4), float(S(8)), float(S(8))); // 描边
        }
        y = m_curveRect.bottom + S(10); // 前进
        std::wstring filmName = L"无"; // 胶片名
        if (const FilmProfile* film = findFilm(m_params.filmStock)) filmName = utf8ToWide(film->nameZh); // 查找
        std::wstring paperName = L"无"; // 相纸名
        if (const PrintProfile* paper = findPrint(m_params.printStock)) paperName = utf8ToWide(paper->nameZh); // 查找
        const std::wstring info = L"文件：" + (m_files.empty() ? std::wstring(L"—") : fileNameOf(currentFilePath()))
            + L"\n尺寸：" + (m_source.empty()
                              ? std::wstring(L"—")
                              : std::to_wstring(m_source.width) + L" × " + std::to_wstring(m_source.height))
            + L"\n预览：" + fmtDouble(m_renderMs, 1) + L" ms"
            + L"\n胶片：" + filmName + L"\n相纸：" + paperName
            + L"\n主题：" + theme.nameZh + L"\n作者：徐某"; // 信息
        drawText(g, info, {innerL, y, innerR, m_rightRect.bottom - S(10)}, theme.subText, 11.5f, false, 0, true); // 信息
    }

    // 状态栏。
    void App::paintStatus(Gdiplus::Graphics& g) // 状态
    {
        const Theme& theme = themeAt(m_settings.theme); // 主题
        RECT client; // 客户区
        GetClientRect(m_hwnd, &client); // 取
        RECT bar = {0, client.bottom - S(26), client.right, client.bottom}; // 状态栏
        fillRound(g, bar, 0, theme.panelAlt); // 底色
        Gdiplus::Pen line(gdip(theme.border), 1.0f); // 线
        g.DrawLine(&line, 0.0f, float(bar.top), float(bar.right), float(bar.top)); // 顶线
        drawText(g, m_status, {S(10), bar.top, bar.right / 2, bar.bottom}, theme.text, 11.0f, false, 0); // 左
        const std::wstring metrics = (m_source.empty()
                                          ? std::wstring(L"尺寸 —")
                                          : L"尺寸 " + std::to_wstring(m_source.width) + L"×" + std::to_wstring(
                                              m_source.height))
            + L"   缩放 " + fmtDouble(m_fit ? 0.0 : m_zoom * 100.0, 0) + L"%   渲染 " + fmtDouble(m_renderMs, 0)
            + L" ms   线程 " + std::to_wstring(m_settings.threads > 0 ? m_settings.threads : hardwareThreads()); // 右侧
        drawText(g, metrics, {bar.right / 2, bar.top, bar.right - S(10), bar.bottom}, theme.subText, 11.0f, false,
                 2); // 右
    }

    // ------------------------------ 消息与交互 ----------------------------------

    // 消息分派。
    LRESULT App::handle(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) // 分派
    {
        switch (msg) // 判断
        {
        case WM_PAINT: // 绘制
            {
                PAINTSTRUCT ps; // 结构
                HDC dc = BeginPaint(hwnd, &ps); // 开始
                paint(dc); // 画
                EndPaint(hwnd, &ps); // 结束
                return 0; // 返回
            }
        case WM_ERASEBKGND: return 1; // 已自绘
        case WM_SIZE: // 尺寸变化
            layout(); // 重新布局
            rebuildWidgets(); // 重建控件
            invalidate(); // 重绘
            return 0; // 返回
        case WM_GETMINMAXINFO: // 最小尺寸
            {
                MINMAXINFO* info = reinterpret_cast<MINMAXINFO*>(lParam); // 参数
                info->ptMinTrackSize.x = S(900); // 最小宽
                info->ptMinTrackSize.y = S(540); // 最小高
                return 0; // 返回
            }
        case WM_TIMER: // 定时器
            if (wParam == 1) // 渲染防抖
            {
                KillTimer(hwnd, 1); // 停表
                renderNow(); // 渲染
            }
            return 0; // 返回
        case WM_LBUTTONDOWN: // 左键
            SetFocus(hwnd); // 焦点
            SetCapture(hwnd); // 捕获
            onMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), false); // 处理
            return 0; // 返回
        case WM_RBUTTONDOWN: // 右键
            onMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true); // 处理
            return 0; // 返回
        case WM_LBUTTONDBLCLK: // 双击
            {
                const int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam); // 坐标
                for (const XuWidget& w : m_widgets) // 控件
                {
                    if (w.kind == WKind::List && PtInRect(&w.rect, POINT{x, y})) // 列表
                    {
                        const int index = listIndexAt(w, y); // 命中
                        if (index >= 0 && w.doubleAction) w.doubleAction(index); // 双击
                        break; // 结束
                    }
                }
                return 0; // 返回
            }
        case WM_LBUTTONUP: // 松开
            onMouseUp(); // 处理
            ReleaseCapture(); // 释放捕获
            return 0; // 返回
        case WM_MOUSEMOVE: // 移动
            onMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), (wParam & MK_LBUTTON) != 0); // 处理
            return 0; // 返回
        case WM_MOUSEWHEEL: // 滚轮
            {
                POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)}; // 屏幕坐标
                ScreenToClient(hwnd, &pt); // 转客户
                onMouseWheel(pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(wParam)); // 处理
                return 0; // 返回
            }
        case WM_KEYDOWN: // 键盘
            onKeyDown(wParam); // 处理
            return 0; // 返回
        case WM_CHAR: // 字符
            if (wParam == VK_ESCAPE) // ESC
            {
                m_pick = false; // 关吸管
                m_compare = false; // 关对比
                invalidate(); // 重绘
            }
            return 0; // 返回
        case WM_DROPFILES: // 拖放
            {
                HDROP drop = reinterpret_cast<HDROP>(wParam); // 句柄
                const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0); // 数量
                std::vector<std::wstring> files; // 文件
                for (UINT i = 0; i < count; ++i) // 遍历
                {
                    wchar_t path[32768] = {0}; // 缓冲
                    DragQueryFileW(drop, i, path, 32768); // 取路径
                    files.push_back(path); // 加入
                }
                DragFinish(drop); // 结束
                openFiles(files); // 打开
                return 0; // 返回
            }
        case WM_COMMAND: // 菜单
            {
                const int id = int(LOWORD(wParam)); // 编号
                switch (id) // 分派
                {
                case CmdOpen: openFileDialog();
                    break; // 打开
                case CmdOpenFolder: openFolderDialog();
                    break; // 文件夹
                case CmdSave: saveCurrent(false);
                    break; // 保存
                case CmdSaveAs: saveCurrent(true);
                    break; // 另存
                case CmdExport: quickExport();
                    break; // 导出
                case CmdBatch: showBatchDialog();
                    break; // 批量
                case CmdExit: DestroyWindow(hwnd);
                    break; // 退出
                case CmdUndo: undo();
                    break; // 撤销
                case CmdRedo: redo();
                    break; // 重做
                case CmdCopySettings: copySettings();
                    break; // 复制
                case CmdPasteSettings: pasteSettings();
                    break; // 粘贴
                case CmdReset: resetAll();
                    break; // 重置
                case CmdCompare: toggleCompare();
                    break; // 对比
                case CmdFit: fitView();
                    break; // 适应
                case CmdActual: actualSize();
                    break; // 100%
                case CmdZoomIn: zoomBy(1.25);
                    break; // 放大
                case CmdZoomOut: zoomBy(1.0 / 1.25);
                    break; // 缩小
                case CmdFullscreen: toggleFullscreen();
                    break; // 全屏
                case CmdFilmstrip: m_settings.filmstripVisible = !m_settings.filmstripVisible;
                    layout();
                    rebuildWidgets();
                    invalidate();
                    break; // 胶片条
                case CmdPick: togglePick();
                    break; // 吸管
                case CmdFace: detectFace();
                    break; // 人脸
                case CmdSettings: showSettingsDialog();
                    break; // 设置
                case CmdAbout: showAbout();
                    break; // 关于
                case CmdShortcuts: showShortcuts();
                    break; // 快捷键
                case CmdLog: openLogFolder();
                    break; // 日志
                default: // 主题
                    if (id >= CmdThemeBase && id < CmdThemeBase + themeCount()) // 主题范围
                        setTheme(id - CmdThemeBase); // 应用
                    break; // 结束
                }
                return 0; // 返回
            }
        case WM_CTLCOLOREDIT: // 编辑框颜色
            if (reinterpret_cast<HWND>(lParam) == m_edit && m_editBrush) // 自己的编辑框
            {
                const Theme& theme = themeAt(m_settings.theme); // 主题
                SetTextColor(reinterpret_cast<HDC>(wParam),
                             RGB(int((theme.text >> 16) & 0xFF), int((theme.text >> 8) & 0xFF),
                                 int(theme.text & 0xFF))); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam),
                           RGB(int((theme.well >> 16) & 0xFF), int((theme.well >> 8) & 0xFF),
                               int(theme.well & 0xFF))); // 背景
                return reinterpret_cast<LRESULT>(m_editBrush); // 刷
            }
            break; // 交给默认
        case WM_CLOSE: DestroyWindow(hwnd);
            return 0; // 关闭
        case WM_DESTROY: // 销毁
            if (m_editBrush) DeleteObject(m_editBrush); // 删刷
            if (m_editFont) DeleteObject(m_editFont); // 删字体
            PostQuitMessage(0); // 退出
            return 0; // 返回
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam); // 默认
    }

    // 曲线点引用。
    std::vector<CurvePoint>& App::curvePoints() // 曲线
    {
        if (m_curveChannel == 1) return m_params.curve.red; // 红
        if (m_curveChannel == 2) return m_params.curve.green; // 绿
        if (m_curveChannel == 3) return m_params.curve.blue; // 蓝
        return m_params.curve.rgb; // 主
    }

    // 列表命中行。
    int App::listIndexAt(const XuWidget& widget, int y) const // 列表命中
    {
        RECT box = {
            widget.rect.left + S(2), widget.rect.top + S(18), widget.rect.right - S(2), widget.rect.bottom
        }; // 框
        if (y < box.top || y > box.bottom) return -1; // 不在框内
        const int itemH = S(24); // 行高
        int scroll = 0; // 滚动
        auto it = m_listScroll.find(widget.id); // 查
        if (it != m_listScroll.end()) scroll = it->second; // 取
        const int index = scroll + (y - box.top - S(2)) / itemH; // 索引
        return index >= 0 && index < int(widget.items.size()) ? index : -1; // 返回
    }

    // 更新滑块。
    void App::updateSlider(int index, int mouseX) // 滑块
    {
        if (index < 0 || index >= int(m_widgets.size())) return; // 无效
        XuWidget& w = m_widgets[size_t(index)]; // 控件
        const int left = w.rect.left + S(8), right = w.rect.right - S(8); // 轨道
        const double t = clampd(double(mouseX - left) / std::max(1, right - left), 0.0, 1.0); // 比例
        double value = w.minv + t * (w.maxv - w.minv); // 值
        if (w.step > 1e-9) value = std::round(value / w.step) * w.step; // 步长
        value = clampd(value, w.minv, w.maxv); // 钳制
        if (w.set) w.set(value); // 写值
    }

    // 鼠标按下。
    void App::onMouseDown(int x, int y, bool right) // 按下
    {
        m_mouse = {x, y}; // 记录
        // 工具栏。
        for (size_t i = 0; i < m_toolbarRects.size() && i < m_toolbarIds.size(); ++i) // 遍历
        {
            if (PtInRect(&m_toolbarRects[i], POINT{x, y})) // 命中
            {
                switch (m_toolbarIds[i]) // 分派
                {
                case ToolOpen: openFileDialog();
                    break; // 打开
                case ToolSave: saveCurrent(false);
                    break; // 保存
                case ToolExport: quickExport();
                    break; // 导出
                case ToolBatch: showBatchDialog();
                    break; // 批量
                case ToolUndo: undo();
                    break; // 撤销
                case ToolRedo: redo();
                    break; // 重做
                case ToolCompare: toggleCompare();
                    break; // 对比
                case ToolFit: fitView();
                    break; // 适应
                case ToolActual: actualSize();
                    break; // 100%
                case ToolPick: togglePick();
                    break; // 吸管
                case ToolFace: detectFace();
                    break; // 人脸
                case ToolTheme: openThemeMenu(m_toolbarRects[i]);
                    break; // 主题
                case ToolAbout: showAbout();
                    break; // 关于
                default: break; // 其它
                }
                return; // 结束
            }
        }
        // 页签。
        for (size_t i = 0; i < m_tabRects.size(); ++i) // 遍历
            if (PtInRect(&m_tabRects[i], POINT{x, y})) // 命中
            {
                m_activeTab = int(i); // 切换
                m_scroll = 0; // 回顶
                rebuildWidgets(); // 重建
                invalidate(); // 重绘
                return; // 结束
            }
        // 通道按钮。
        for (size_t i = 0; i < m_channelRects.size(); ++i) // 遍历
            if (PtInRect(&m_channelRects[i], POINT{x, y})) // 命中
            {
                m_curveChannel = int(i); // 切换
                invalidate(); // 重绘
                return; // 结束
            }
        // 曲线。
        if (PtInRect(&m_curveRect, POINT{x, y})) // 曲线区
        {
            std::vector<CurvePoint>& pts = curvePoints(); // 点
            const double nx = clampd(
                double(x - m_curveRect.left - 4) / std::max(1, int(m_curveRect.right - m_curveRect.left - 8)), 0.0,
                1.0); // 归一化 x
            const double ny = clampd(
                1.0 - double(y - m_curveRect.top - 4) / std::max(1, int(m_curveRect.bottom - m_curveRect.top - 8)), 0.0,
                1.0); // 归一化 y
            int nearest = -1; // 最近点
            double best = 0.05; // 阈值
            for (int i = 0; i < int(pts.size()); ++i) // 查找
            {
                const double d = std::hypot(pts[size_t(i)].x - nx, pts[size_t(i)].y - ny); // 距离
                if (d < best)
                {
                    best = d;
                    nearest = i;
                } // 更新
            }
            if (right) // 右键删除
            {
                if (nearest > 0 && nearest < int(pts.size()) - 1) // 非端点
                {
                    beforeChange(); // 入栈
                    pts.erase(pts.begin() + nearest); // 删除
                    m_params.curve.enabled = true; // 启用
                    scheduleRender();
                    invalidate(); // 刷新
                }
                return; // 结束
            }
            beforeChange(); // 入栈
            if (nearest >= 0) // 拖动现有点
            {
                m_curvePoint = nearest; // 记录
                m_draggingCurve = true; // 开始拖
                return; // 结束
            }
            CurvePoint p{nx, ny}; // 新点
            pts.push_back(p); // 加入
            normalizeCurve(pts); // 排序
            for (int i = 0; i < int(pts.size()); ++i) // 找新索引
                if (std::fabs(pts[size_t(i)].x - p.x) < 1e-6 && std::fabs(pts[size_t(i)].y - p.y) < 1e-6)
                {
                    m_curvePoint = i;
                    break;
                } // 记录
            m_draggingCurve = true; // 拖动
            m_params.curve.enabled = true; // 启用
            scheduleRender();
            invalidate(); // 刷新
            return; // 结束
        }
        // 胶片条。
        if (m_filmRect.bottom > m_filmRect.top) // 可见
        {
            if (PtInRect(&m_prevRect, POINT{x, y})) // 上一张
            {
                if (m_index > 0) openIndex(m_index - 1); // 切换
                return; // 结束
            }
            if (PtInRect(&m_nextRect, POINT{x, y})) // 下一张
            {
                if (m_index + 1 < int(m_files.size())) openIndex(m_index + 1); // 切换
                return; // 结束
            }
            for (size_t i = 0; i < m_filmRects.size(); ++i) // 缩略图
                if (PtInRect(&m_filmRects[i], POINT{x, y})) // 命中
                {
                    openIndex(int(i)); // 打开
                    return; // 结束
                }
        }
        // 左栏控件。
        for (size_t i = 0; i < m_widgets.size(); ++i) // 遍历
        {
            XuWidget& w = m_widgets[i]; // 控件
            if (!PtInRect(&w.rect, POINT{x, y})) continue; // 未命中
            switch (w.kind) // 类型
            {
            case WKind::Slider: // 滑块
                m_activeSlider = int(i); // 记录
                m_dragging = true; // 拖动
                if (w.set) beforeChange(); // 入栈
                updateSlider(int(i), x); // 更新
                break; // 结束
            case WKind::Check: // 复选
                if (w.getB && w.setB) w.setB(!w.getB()); // 切换
                break; // 结束
            case WKind::Combo: // 下拉
                openCombo(i, w.rect); // 打开
                break; // 结束
            case WKind::Button: // 按钮
                if (w.action) w.action(); // 执行
                break; // 结束
            case WKind::Text: // 文本
                openTextEditor(i); // 编辑
                break; // 结束
            case WKind::List: // 列表
                {
                    const int index = listIndexAt(w, y); // 命中
                    if (index >= 0 && w.setI)
                    {
                        m_activeList = w.id;
                        w.setI(index);
                    } // 选中
                    break; // 结束
                }
            default: break; // 其它
            }
            return; // 结束
        }
        // 查看器。
        if (PtInRect(&m_viewerRect, POINT{x, y}) && !m_preview.empty()) // 查看器
        {
            if (m_pick) // 吸管
            {
                pickWhiteBalance(x, y); // 取色
                return; // 结束
            }
            m_panning = !right; // 开始平移
            m_lastMouse = {x, y}; // 记录
            return; // 结束
        }
    }

    // 鼠标移动。
    void App::onMouseMove(int x, int y, bool down) // 移动
    {
        m_mouse = {x, y}; // 记录
        if (m_dragging&& m_activeSlider
        >=
        0
        ) // 拖滑块
        {
            updateSlider(m_activeSlider, x); // 更新
            return; // 结束
        }
        if (m_draggingCurve&& m_curvePoint
        >=
        0
        ) // 拖曲线
        {
            std::vector<CurvePoint>& pts = curvePoints(); // 点
            if (m_curvePoint < int(pts.size())) // 有效
            {
                const double nx = clampd(
                    double(x - m_curveRect.left - 4) / std::max(1, int(m_curveRect.right - m_curveRect.left - 8)), 0.0,
                    1.0); // x
                const double ny = clampd(
                    1.0 - double(y - m_curveRect.top - 4) / std::max(1, int(m_curveRect.bottom - m_curveRect.top - 8)),
                    0.0, 1.0); // y
                CurvePoint& p = pts[size_t(m_curvePoint)]; // 点
                if (m_curvePoint == 0) p.x = 0.0; // 左端点
                else if (m_curvePoint == int(pts.size()) - 1) p.x = 1.0; // 右端点
                else p.x = clampd(nx, pts[size_t(m_curvePoint - 1)].x + 0.001,
                                  pts[size_t(m_curvePoint + 1)].x - 0.001); // 中间
                p.y = ny; // y
                scheduleRender(); // 渲染
                invalidate(); // 重绘
            }
            return; // 结束
        }
        if (m_panning && down) // 平移
        {
            m_panX += x - m_lastMouse.x; // x
            m_panY += y - m_lastMouse.y; // y
            m_fit = false; // 离开适应
            m_lastMouse = {x, y}; // 记录
            invalidate(); // 重绘
            return; // 结束
        }
        // 悬停控件。
        int hover = -1; // 悬停
        for (size_t i = 0; i < m_widgets.size(); ++i) // 遍历
            if (PtInRect(&m_widgets[i].rect, POINT{x, y}))
            {
                hover = int(i);
                break;
            } // 命中
        if (hover != m_hoverWidget) // 变化
        {
            m_hoverWidget = hover; // 记录
            invalidate(); // 重绘
        }
        // 光标。
        bool hand = false; // 手型
        for (const RECT& r : m_toolbarRects) if (PtInRect(&r, POINT{x, y})) hand = true; // 工具栏
        for (const RECT& r : m_tabRects) if (PtInRect(&r, POINT{x, y})) hand = true; // 页签
        for (const RECT& r : m_channelRects) if (PtInRect(&r, POINT{x, y})) hand = true; // 通道
        for (const RECT& r : m_filmRects) if (PtInRect(&r, POINT{x, y})) hand = true; // 胶片
        if (hover >= 0) // 控件
        {
            const XuWidget& w = m_widgets[size_t(hover)]; // 控件
            hand = w.kind == WKind::Button || w.kind == WKind::Check || w.kind == WKind::Combo
                || w.kind == WKind::Text || w.kind == WKind::List; // 手型
        }
        if (m_pick&& PtInRect(&m_viewerRect, POINT{x, y})) hand = false; // 吸管光标
        SetCursor(LoadCursorW(nullptr, (m_pick && PtInRect(&m_viewerRect, POINT{x, y}))
                                           ? IDC_CROSS
                                           : (hand ? IDC_HAND : IDC_ARROW))); // 设置
    }

    // 鼠标松开。
    void App::onMouseUp() // 松开
    {
        m_dragging = false; // 结束拖
        m_draggingCurve = false; // 结束曲线
        m_panning = false; // 结束平移
        m_activeSlider = -1; // 清滑块
        m_curvePoint = -1; // 清点
    }

    // 滚轮。
    void App::onMouseWheel(int x, int y, int delta) // 滚轮
    {
        const int steps = delta / WHEEL_DELTA; // 步数
        if (PtInRect(&m_leftRect, POINT{x, y})) // 左栏
        {
            m_scroll -= steps * S(52); // 滚动
            rebuildWidgets(); // 重建
            invalidate(); // 重绘
            return; // 结束
        }
        for (const XuWidget& w : m_widgets) // 列表
        {
            if (w.kind == WKind::List && PtInRect(&w.rect, POINT{x, y})) // 命中
            {
                const int visible = std::max(1, (int(w.rect.bottom - w.rect.top) - S(18) - S(4)) / S(24)); // 可见行
                int& scroll = m_listScroll[w.id]; // 引用
                scroll = clampi(scroll - steps, 0, std::max(0, int(w.items.size()) - visible)); // 滚动
                invalidate(); // 重绘
                return; // 结束
            }
        }
        if (PtInRect(&m_viewerRect, POINT{x, y})) // 查看器
        {
            zoomBy(steps > 0 ? 1.15 : 1.0 / 1.15); // 缩放
            return; // 结束
        }
        if (PtInRect(&m_filmRect, POINT{x, y})) // 胶片条
        {
            const int total = int(m_files.size()) * S(112) + S(44); // 总宽
            const int view = int(m_filmRect.right - m_filmRect.left) - S(88); // 视宽
            m_filmOffset = clampi(m_filmOffset - steps * S(120), 0, std::max(0, total - view)); // 滚动
            invalidate(); // 重绘
            return; // 结束
        }
    }

    // 键盘。
    void App::onKeyDown(WPARAM key) // 键盘
    {
        const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0; // Ctrl
        const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0; // Alt
        if (ctrl && key == 'O')
        {
            openFileDialog();
            return;
        } // 打开
        if (ctrl && key == 'S')
        {
            saveCurrent(false);
            return;
        } // 保存
        if (ctrl && key == 'E')
        {
            quickExport();
            return;
        } // 导出
        if (ctrl && key == 'B')
        {
            showBatchDialog();
            return;
        } // 批量
        if (ctrl && key == 'Z')
        {
            undo();
            return;
        } // 撤销
        if (ctrl && key == 'Y')
        {
            redo();
            return;
        } // 重做
        if (ctrl && alt && key == 'C')
        {
            copySettings();
            return;
        } // 复制设置
        if (ctrl && alt && key == 'V')
        {
            pasteSettings();
            return;
        } // 粘贴设置
        if (ctrl && key == '0')
        {
            fitView();
            return;
        } // 适应
        if (ctrl && key == '1')
        {
            actualSize();
            return;
        } // 100%
        if (ctrl && (key == VK_ADD || key == VK_OEM_PLUS))
        {
            zoomBy(1.25);
            return;
        } // 放大
        if (ctrl && (key == VK_SUBTRACT || key == VK_OEM_MINUS))
        {
            zoomBy(1.0 / 1.25);
            return;
        } // 缩小
        if (ctrl && key == VK_OEM_COMMA)
        {
            showSettingsDialog();
            return;
        } // 设置
        if (key == VK_F11)
        {
            toggleFullscreen();
            return;
        } // 全屏
        if (key == VK_LEFT)
        {
            if (m_index > 0) openIndex(m_index - 1);
            return;
        } // 上一张
        if (key == VK_RIGHT)
        {
            if (m_index + 1 < int(m_files.size())) openIndex(m_index + 1);
            return;
        } // 下一张
        if (key == VK_OEM_5)
        {
            toggleCompare();
            return;
        } // 反斜杠
        if (key == 'W')
        {
            togglePick();
            return;
        } // 吸管
        if (key == 'F')
        {
            detectFace();
            return;
        } // 人脸
    }

    // 文本编辑子类过程。
    WNDPROC g_oldEditProc = nullptr; // 旧过程

LRESULT CALLBACK App::editProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) // 编辑框
    {
        App * self = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)); // 实例
        if (msg == WM_KEYDOWN && self) // 按键
        {
            if (wParam == VK_RETURN)
            {
                self->commitTextEditor(false);
                return 0;
            } // 回车
            if (wParam == VK_ESCAPE)
            {
                self->commitTextEditor(true);
                return 0;
            } // 取消
        }
        if (msg == WM_KILLFOCUS && self) { self->commitTextEditor(false); } // 失焦
        return CallWindowProcW(g_oldEditProc, hwnd, msg, wParam, lParam); // 默认
    }

    // 打开文本编辑。
    void App::openTextEditor(size_t index) // 编辑
    {
        if (index >= m_widgets.size()) return; // 无效
        if (m_edit) commitTextEditor(false); // 先提交
        XuWidget& w = m_widgets[index]; // 控件
        RECT box = {w.rect.left + S(4), w.rect.top + S(23), w.rect.right - S(4), w.rect.top + S(49)}; // 框
        m_editFont = CreateFontW(-S(16), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI"); // 字体
        const Theme& theme = themeAt(m_settings.theme); // 主题
        if (!m_editBrush) // 背景刷
            m_editBrush = CreateSolidBrush(RGB(int((theme.well >> 16) & 0xFF), int((theme.well >> 8) & 0xFF),
                                               int(theme.well & 0xFF))); // 创建
        m_edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
                                 box.left, box.top, box.right - box.left, box.bottom - box.top, m_hwnd, nullptr,
                                 m_instance, nullptr); // 创建
        if (!m_edit) return; // 失败
        SendMessageW(m_edit, WM_SETFONT, reinterpret_cast<WPARAM>(m_editFont), TRUE); // 字体
        const std::wstring value = w.getS ? w.getS() : std::wstring(); // 值
        SetWindowTextW(m_edit, value.c_str()); // 文本
        SetWindowLongPtrW(m_edit, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this)); // 实例
        g_oldEditProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(m_edit, GWLP_WNDPROC,
                                                                    reinterpret_cast<LONG_PTR>(&App::editProc))); // 子类化
        m_editingWidget = index; // 记录
        m_editCancel = false; // 未取消
        SetFocus(m_edit); // 焦点
        SendMessageW(m_edit, EM_SETSEL, 0, -1); // 全选
        invalidate(); // 重绘
    }

    // 提交文本。
    void App::commitTextEditor(bool cancel) // 提交
    {
        if (!m_edit) return; // 无编辑
        wchar_t buffer[4096] = {0}; // 缓冲
        GetWindowTextW(m_edit, buffer, 4096); // 读取
        const size_t index = m_editingWidget; // 索引
        HWND edit = m_edit; // 暂存
        m_edit = nullptr; // 先清，防止失焦重入
        m_editingWidget = size_t(-1); // 清
        DestroyWindow(edit); // 销毁
        if (m_editFont)
        {
            DeleteObject(m_editFont);
            m_editFont = nullptr;
        } // 删字体
        if (!cancel && index < m_widgets.size() && m_widgets[index].setS) // 写入
            m_widgets[index].setS(buffer); // 设置
        SetFocus(m_hwnd); // 焦点
        invalidate(); // 重绘
    }

    // 打开下拉。
    void App::openCombo(size_t index, RECT anchor) // 下拉
    {
        if (index >= m_widgets.size()) return; // 无效
        XuWidget& w = m_widgets[index]; // 控件
        HMENU menu = CreatePopupMenu(); // 菜单
        const int current = w.getI ? w.getI() : 0; // 当前
        for (int i = 0; i < int(w.items.size()); ++i) // 添加项
            AppendMenuW(menu, MF_STRING | (i == current ? MF_CHECKED : 0), 30000 + i, w.items[size_t(i)].c_str()); // 项
        POINT pt = {anchor.left, anchor.bottom}; // 位置
        ClientToScreen(m_hwnd, &pt); // 转屏幕
        const int command = int(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                               pt.x, pt.y, 0, m_hwnd, nullptr)); // 弹出
        DestroyMenu(menu); // 销毁
        if (command >= 30000) // 选择
        {
            const int selected = command - 30000; // 索引
            if (selected >= 0 && selected < int(w.items.size()) && w.setI) // 有效
                w.setI(selected); // 写值
        }
    }

    // 主题菜单。
    void App::openThemeMenu(RECT anchor) // 主题
    {
        HMENU menu = CreatePopupMenu(); // 菜单
        for (int i = 0; i < themeCount(); ++i) // 添加
            AppendMenuW(menu, MF_STRING | (i == m_settings.theme ? MF_CHECKED : 0), 31000 + i,
                        themeAt(i).nameZh.c_str()); // 项
        POINT pt = {anchor.left, anchor.bottom}; // 位置
        ClientToScreen(m_hwnd, &pt); // 屏幕
        const int command = int(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                               pt.x, pt.y, 0, m_hwnd, nullptr)); // 弹出
        DestroyMenu(menu); // 销毁
        if (command >= 31000) setTheme(command - 31000); // 应用
    }

    // 应用主题。
    void App::setTheme(int index) // 主题
    {
        m_settings.theme = clampi(index, 0, themeCount() - 1); // 设置
        applyDarkTitle(); // 标题栏
        if (m_editBrush)
        {
            DeleteObject(m_editBrush);
            m_editBrush = nullptr;
        } // 重建刷
        invalidate(); // 重绘
        m_settings.save(); // 保存
    }

    // ------------------------------ 渲染与文件 ----------------------------------

    // 立即渲染预览。
    void App::renderNow() // 渲染
    {
        if (m_source.empty()) // 无源图
        {
            m_preview = Bitmap(); // 清预览
            m_histogram = Histogram(); // 清直方图
            m_renderMs = 0.0; // 清耗时
            invalidate(); // 重绘
            return; // 返回
        }
        const RenderResult result = m_engine.render(m_params, true, m_settings.previewEdge); // 渲染
        if (result.image.empty()) // 失败
        {
            updateStatus(result.note.empty() ? L"渲染失败" : result.note); // 提示
            return; // 返回
        }
        m_preview = result.image; // 预览
        m_histogram = ops::histogram(m_preview); // 直方图
        m_renderMs = result.elapsedMs; // 耗时
        const std::wstring ms = fmtDouble(m_renderMs, 1); // 文本
        m_status = L"预览 " + std::to_wstring(m_preview.width) + L"×" + std::to_wstring(m_preview.height) + L" · " + ms +
            L" ms"; // 状态
        invalidate(); // 重绘
    }

    // 打开文件对话框。
    void App::openFileDialog() // 打开
    {
        std::vector<wchar_t> buffer(65536, 0); // 缓冲
        OPENFILENAMEW ofn = {sizeof(OPENFILENAMEW)}; // 对话框
        ofn.hwndOwner = m_hwnd; // 宿主
        const std::wstring filter = openFileFilter(); // 过滤
        ofn.lpstrFilter = filter.c_str(); // 过滤
        ofn.lpstrFile = buffer.data(); // 文件
        ofn.nMaxFile = DWORD(buffer.size()); // 大小
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER; // 多选
        ofn.lpstrInitialDir = m_lastDir.empty() ? nullptr : m_lastDir.c_str(); // 初始目录
        if (!GetOpenFileNameW(&ofn)) return; // 取消
        std::vector<std::wstring> files; // 结果
        const wchar_t* p = buffer.data(); // 指针
        std::wstring dir = p; // 第一项
        p += dir.size() + 1; // 前进
        if (*p == L'\0') // 单选
            files.push_back(dir); // 直接
        else // 多选
        {
            while (*p) // 遍历
            {
                const std::wstring name = p; // 名称
                files.push_back(joinPath(dir, name)); // 拼接
                p += name.size() + 1; // 前进
            }
        }
        if (!files.empty()) // 记录目录
        {
            const size_t slash = files[0].find_last_of(L"\\/"); // 分隔
            m_lastDir = slash == std::wstring::npos ? files[0] : files[0].substr(0, slash); // 目录
        }
        openFiles(files); // 打开
    }

    // 打开文件夹。
    void App::openFolderDialog() // 文件夹
    {
        BROWSEINFOW bi = {0}; // 浏览
        bi.hwndOwner = m_hwnd; // 宿主
        bi.lpszTitle = L"选择包含照片的文件夹"; // 标题
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; // 标志
        LPITEMIDLIST idl = SHBrowseForFolderW(&bi); // 选择
        if (!idl) return; // 取消
        wchar_t path[MAX_PATH] = {0}; // 路径
        SHGetPathFromIDListW(idl, path); // 取
        CoTaskMemFree(idl); // 释放
        std::vector<std::wstring> files; // 文件
        std::error_code ec; // 错误
        for (const auto& entry : std::filesystem::directory_iterator(path, ec)) // 遍历
        {
            if (ec) break; // 错误
            if (!entry.is_regular_file()) continue; // 只要文件
            const std::wstring file = entry.path().wstring(); // 路径
            if (isImageFile(file)) files.push_back(file); // 图像
        }
        m_lastDir = path; // 记录
        openFiles(files); // 打开
    }

    // 打开一批文件。
    void App::openFiles(const std::vector<std::wstring>& files) // 打开
    {
        std::vector<std::wstring> images; // 图像
        for (const std::wstring& path : files) // 遍历
        {
            std::error_code ec; // 错误
            if (std::filesystem::is_directory(path, ec)) // 目录
            {
                for (const auto& entry : std::filesystem::directory_iterator(path, ec)) // 遍历
                {
                    if (ec) break; // 错误
                    if (!entry.is_regular_file()) continue; // 只要文件
                    const std::wstring file = entry.path().wstring(); // 路径
                    if (isImageFile(file)) images.push_back(file); // 加入
                }
            }
            else if (isImageFile(path)) // 单文件
                images.push_back(path); // 加入
        }
        if (images.empty()) // 没有图像
        {
            messageBox(m_hwnd, L"没有找到可支持的图像文件。", L"光影工坊"); // 提示
            return; // 返回
        }
        m_files = images; // 记录
        m_thumbs.assign(m_files.size(), Bitmap()); // 缩略图
        m_index = -1; // 清索引
        m_filmOffset = 0; // 胶片条
        m_recentSel = -1; // 清最近
        ensureThumbnails(); // 缩略图
        openIndex(0); // 打开第一张
    }

    // 打开指定索引。
    void App::openIndex(int index) // 索引
    {
        if (index < 0 || index >= int(m_files.size())) return; // 无效
        m_index = index; // 记录
        loadCurrent(); // 载入
        if (index < int(m_thumbs.size()) && m_thumbs[size_t(index)].empty() && !m_source.empty()) // 缩略图
            m_thumbs[size_t(index)] = makeThumbnail(m_source, S(140)); // 生成
        m_settings.addRecent(m_files[size_t(index)]); // 最近
        m_settings.lastDir = m_lastDir; // 目录
        m_settings.save(); // 保存
        rebuildWidgets(); // 重建
        invalidate(); // 重绘
    }

    // 载入当前文件。
    void App::loadCurrent() // 载入
    {
        const std::wstring path = currentFilePath(); // 路径
        if (path.empty()) return; // 空
        std::wstring error; // 错误
        Bitmap image = loadImage(path, &error); // 读取
        if (image.empty()) // 失败
        {
            messageBox(m_hwnd, L"无法打开：" + path + L"\n" + error, L"光影工坊"); // 提示
            return; // 返回
        }
        m_source = image; // 源图
        m_engine.setSource(image); // 引擎
        m_fit = true; // 适应
        m_zoom = 1.0; // 100%
        m_panX = m_panY = 0.0; // 清平移
        m_faceRect = {0, 0, 0, 0}; // 清人脸
        renderNow(); // 渲染
        m_status = L"已打开：" + fileNameOf(path); // 状态
    }

    // 生成缩略图。
    void App::ensureThumbnails() // 缩略图
    {
        if (m_files.empty()) return; // 无文件
        if (m_thumbs.size() != m_files.size()) m_thumbs.assign(m_files.size(), Bitmap()); // 调整
        const int limit = std::min(80, int(m_files.size())); // 限制数量
        for (int i = 0; i < limit; ++i) // 遍历
        {
            if (!m_thumbs[size_t(i)].empty()) continue; // 已有
            if (i == m_index && !m_source.empty()) // 当前图
            {
                m_thumbs[size_t(i)] = makeThumbnail(m_source, S(140)); // 用源图
                continue; // 继续
            }
            std::wstring error; // 错误
            Bitmap image = loadImage(m_files[size_t(i)], &error); // 读取
            if (!image.empty()) m_thumbs[size_t(i)] = makeThumbnail(image, S(140)); // 缩略
        }
    }

    // 粘贴剪贴板。
    void App::pasteClipboard() // 剪贴板
    {
        if (!OpenClipboard(m_hwnd)) return; // 打开
        HANDLE handle = GetClipboardData(CF_DIB); // DIB
        if (!handle)
        {
            CloseClipboard();
            messageBox(m_hwnd, L"剪贴板里没有位图。");
            return;
        } // 无
        BITMAPINFOHEADER* header = reinterpret_cast<BITMAPINFOHEADER*>(GlobalLock(handle)); // 头
        if (!header)
        {
            CloseClipboard();
            return;
        } // 失败
        const int w = int(header->biWidth); // 宽
        const int h = std::abs(int(header->biHeight)); // 高
        const int bpp = header->biBitCount; // 位深
        if (w <= 0 || h <= 0 || (bpp != 24 && bpp != 32)) // 不支持
        {
            GlobalUnlock(handle);
            CloseClipboard(); // 释放
            messageBox(m_hwnd, L"仅支持 24/32 位剪贴板位图。"); // 提示
            return; // 返回
        }
        const int stride = ((w * bpp + 31) / 32) * 4; // 行宽
        const uint8_t* base = reinterpret_cast<const uint8_t*>(header) + header->biSize; // 像素
        Bitmap image(w, h); // 位图
        for (int y = 0; y < h; ++y) // 每行
        {
            const int sy = header->biHeight > 0 ? h - 1 - y : y; // 源行
            const uint8_t* row = base + size_t(sy) * stride; // 行指针
            uint32_t* dst = image.line(y); // 目标
            for (int x = 0; x < w; ++x) // 每列
            {
                const uint8_t* p = row + size_t(x) * (bpp / 8); // 像素
                const int b = p[0], g = p[1], r = p[2]; // BGR
                const int a = bpp == 32 ? p[3] : 255; // alpha
                dst[x] = makePixel(r, g, b, a); // 写
            }
        }
        GlobalUnlock(handle); // 解锁
        CloseClipboard(); // 关闭
        m_files.clear(); // 清文件
        m_files.push_back(L"剪贴板图像"); // 占位名
        m_thumbs.assign(1, makeThumbnail(image, S(140))); // 缩略图
        m_index = 0; // 索引
        m_source = image; // 源
        m_engine.setSource(image); // 引擎
        renderNow(); // 渲染
        rebuildWidgets(); // 重建
        invalidate(); // 重绘
        updateStatus(L"已从剪贴板粘贴图像"); // 状态
    }

    // 保存。
    void App::saveCurrent(bool saveAs) // 保存
    {
        if (m_source.empty())
        {
            messageBox(m_hwnd, L"请先打开一张图片。");
            return;
        } // 无图
        std::wstring path = currentFilePath(); // 当前路径
        const std::wstring currentExt = extensionOf(path); // 扩展名
        const bool supported = currentExt == L"jpg" || currentExt == L"jpeg" || currentExt == L"png"
            || currentExt == L"bmp" || currentExt == L"tif" || currentExt == L"tiff"; // 支持
        const bool clipboard = path.find(L"剪贴板") != std::wstring::npos; // 剪贴板
        if (saveAs || !supported || clipboard) // 需要另存
        {
            std::wstring ext = utf8ToWide(m_params.exportFormat); // 默认格式
            if (ext.empty()) ext = L"jpg"; // 兜底
            std::wstring dir = m_lastDir; // 目录
            if (dir.empty() && path.find(L"\\") != std::wstring::npos) dir = path.substr(0, path.find_last_of(L"\\/"));
            // 源目录
            const std::wstring def = joinPath(dir, baseNameOf(path) + L"_xu." + ext); // 默认名
            const std::wstring filter = saveFileFilter(); // 过滤器
            if (!pickSavePath(m_hwnd, filter.c_str(), ext.c_str(), def.c_str(), path)) return; // 取消
        }
        else // 普通保存：写到同目录 _xu.jpg
        {
            const size_t slash = path.find_last_of(L"\\/"); // 分隔
            const std::wstring dir = slash == std::wstring::npos ? m_lastDir : path.substr(0, slash); // 目录
            path = joinPath(dir, baseNameOf(path) + L"_xu.jpg"); // 不覆盖原图
        }
        const std::wstring ext = extensionOf(path); // 目标扩展
        std::wstring error; // 错误
        const Bitmap full = Engine::renderPipeline(m_source, m_params, false); // 全尺寸
        const bool sixteen = (ext == L"tif" || ext == L"tiff") && m_export16; // 16 位
        if (!saveImage(full, path, m_params.exportQuality, &error, sixteen, m_params.exportKeepMetadata)) // 保存
        {
            messageBox(m_hwnd, L"保存失败：" + error, L"光影工坊"); // 提示
            return; // 返回
        }
        if (m_params.exportKeepMetadata && (ext == L"jpg" || ext == L"jpeg")) // EXIF
            embedExif(path, currentFilePath(), &error); // 嵌入
        m_lastDir = path.find_last_of(L"\\/") == std::wstring::npos
                        ? m_lastDir
                        : path.substr(0, path.find_last_of(L"\\/")); // 目录
        m_settings.lastDir = m_lastDir; // 记录
        m_settings.save(); // 保存
        updateStatus(L"已保存：" + path); // 状态
    }

    // 导出。
    void App::quickExport() // 导出
    {
        if (m_source.empty())
        {
            messageBox(m_hwnd, L"请先打开一张图片。");
            return;
        } // 无图
        logLine(L"[CPP] quickExport 打开导出对话框"); // 日志
        showExportDialog(); // 对话框
        logLine(L"[CPP] 导出对话框返回：" + m_exportPath); // 日志
        if (m_exportPath.empty()) return; // 取消
        // 如果路径没有扩展名，按格式补上。
        if (extensionOf(m_exportPath).empty()) // 无扩展
        {
            const wchar_t* exts[4] = {L"jpg", L"png", L"bmp", L"tif"}; // 格式
            m_exportPath += std::wstring(L".") + exts[clampi(m_exportFormat, 0, 3)]; // 补扩展
        }
        Params exportParams = m_params; // 导出参数
        if (m_exportWidth > 0 || m_exportHeight > 0) // 导出尺寸
        {
            exportParams.resizeEnabled = true; // 启用缩放
            exportParams.resizeWidth = m_exportWidth; // 宽
            exportParams.resizeHeight = m_exportHeight; // 高
            exportParams.resizeKeepAspect = true; // 保持比例
        }
        const Bitmap full = Engine::renderPipeline(m_source, exportParams, false); // 全尺寸
        const std::wstring ext = extensionOf(m_exportPath); // 扩展
        std::wstring error; // 错误
        if (!saveImage(full, m_exportPath, m_exportQuality, &error, m_export16, m_params.exportKeepMetadata)) // 保存
        {
            logLine(L"[CPP] 导出失败：" + error); // 日志
            messageBox(m_hwnd, L"导出失败：" + error, L"光影工坊"); // 提示
            return; // 返回
        }
        logLine(L"[CPP] 导出成功：" + m_exportPath); // 日志
        if (m_params.exportKeepMetadata && (ext == L"jpg" || ext == L"jpeg")) // EXIF
            embedExif(m_exportPath, currentFilePath(), &error); // 嵌入
        if (m_exportLut) // LUT
        {
            std::wstring cube = m_exportPath; // 复制
            const size_t dot = cube.find_last_of(L'.'); // 点
            if (dot != std::wstring::npos) cube = cube.substr(0, dot); // 去扩展
            cube += L".cube"; // 加扩展
            exportCubeLut(m_params, cube, 33, &error); // 导出
        }
        m_lastDir = m_exportPath.find_last_of(L"\\/") == std::wstring::npos
                        ? m_lastDir
                        : m_exportPath.substr(0, m_exportPath.find_last_of(L"\\/")); // 目录
        m_settings.lastDir = m_lastDir; // 记录
        m_settings.save(); // 保存
        updateStatus(L"导出完成：" + m_exportPath); // 状态
        messageBox(m_hwnd, L"导出完成：\n" + m_exportPath + (m_exportLut ? L"\nLUT 已同时导出。" : L""), L"光影工坊"); // 提示
    }

    // 批处理。
    void App::batchRun(const std::vector<std::wstring>& files, const std::wstring& outputDir,
                       int presetIndex, int formatIndex, int quality) // 批处理
    {
        auto log = [&](const std::wstring& text) // 日志
        {
            if (m_batchLog) // 有日志框
            {
                const int length = GetWindowTextLengthW(m_batchLog); // 当前长度
                SendMessageW(m_batchLog, EM_SETSEL, length, length); // 移到末尾
                const std::wstring line = text + L"\r\n"; // 行
                SendMessageW(m_batchLog, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(line.c_str())); // 追加
                SendMessageW(m_batchLog, EM_SCROLLCARET, 0, 0); // 滚动
            }
            updateStatus(text); // 状态
        };
        if (files.empty())
        {
            log(L"没有待处理的图像。");
            return;
        } // 空
        const std::wstring exts[4] = {L"jpg", L"png", L"bmp", L"tif"}; // 格式
        Params p = m_params; // 默认参数
        const std::vector<Preset> presets = allPresets(); // 预设
        if (presetIndex > 0 && presetIndex <= int(presets.size())) p = presets[size_t(presetIndex - 1)].params; // 套预设
        int success = 0, failed = 0; // 计数
        for (size_t i = 0; i < files.size(); ++i) // 遍历
        {
            std::wstring error; // 错误
            Bitmap image = loadImage(files[i], &error); // 读取
            if (image.empty()) // 失败
            {
                ++failed; // 计数
                log(L"跳过（读取失败）：" + fileNameOf(files[i])); // 日志
                continue; // 继续
            }
            const Bitmap rendered = Engine::renderPipeline(image, p, false); // 渲染
            const std::wstring film = findFilm(p.filmStock) && findFilm(p.filmStock)->id != "none"
                                          ? utf8ToWide(findFilm(p.filmStock)->nameZh)
                                          : L"digital"; // 胶片
            const std::wstring paper = findPrint(p.printStock) && findPrint(p.printStock)->id != "none"
                                           ? utf8ToWide(findPrint(p.printStock)->nameZh)
                                           : L"paper"; // 相纸
            std::wstring path = buildExportPath(outputDir, files[i], utf8ToWide(p.exportFileNamePattern),
                                                film, paper, int(i), exts[clampi(formatIndex, 0, 3)]); // 路径
            if (_wcsicmp(path.c_str(), files[i].c_str()) == 0) // 防止覆盖原图
                path = joinPath(outputDir, fileNameOf(path) + L"_xu"); // 改名
            if (saveImage(rendered, path, quality, &error, false, false)) // 保存
            {
                ++success; // 成功
                log(L"完成：" + fileNameOf(files[i]) + L" → " + fileNameOf(path)); // 日志
            }
            else // 失败
            {
                ++failed; // 失败
                log(L"失败：" + fileNameOf(files[i]) + L"（" + error + L"）"); // 日志
            }
            UpdateWindow(m_hwnd); // 刷新
        }
        log(L"批处理结束：成功 " + std::to_wstring(success) + L" 张，失败 " + std::to_wstring(failed) + L" 张。"); // 总结
        messageBox(m_hwnd, L"批处理结束。\n成功 " + std::to_wstring(success) + L" 张，失败 " + std::to_wstring(failed) + L" 张。",
                   L"光影工坊"); // 提示
    }

    // ------------------------------ 快捷操作 ------------------------------------

    // 自动白平衡。
    void App::autoWhiteBalance() // 自动 WB
    {
        if (m_preview.empty()) return; // 无图
        double r = 1, g = 1, b = 1; // 增益
        ops::estimateGrayWorld(m_preview, r, g, b); // 估计
        beforeChange(); // 入栈
        m_params.wbEnabled = true; // 启用
        m_params.wbShiftR = clampd(std::log(r) * 100.0, -100.0, 100.0); // 红
        m_params.wbShiftG = clampd(std::log(g) * 100.0, -100.0, 100.0); // 绿
        m_params.wbShiftB = clampd(std::log(b) * 100.0, -100.0, 100.0); // 蓝
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        updateStatus(L"已应用灰世界自动白平衡"); // 状态
    }

    // 自动曝光。
    void App::autoExposure() // 自动曝光
    {
        if (m_preview.empty()) return; // 无图
        const double ev = ops::estimateAutoExposureEv(m_preview); // 估计
        beforeChange(); // 入栈
        m_params.exposure = clampd(ev, -5.0, 5.0); // 设置
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        updateStatus(L"已应用自动曝光：" + fmtDouble(ev, 2) + L" EV"); // 状态
    }

    // 重置全部。
    void App::resetAll() // 重置
    {
        beforeChange(); // 入栈
        m_params.reset(); // 默认
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        updateStatus(L"已重置全部参数"); // 状态
    }

    // 人脸定位。
    void App::detectFace() // 人脸
    {
        if (m_preview.empty()) return; // 无图
        FaceFinder finder; // 检测器
        const FaceResult result = finder.detect(m_preview); // 检测
        m_faceRect = result.largest; // 最大
        if (m_faceRect.right > m_faceRect.left) // 找到
            updateStatus(L"人脸定位：找到 " + std::to_wstring(result.faces.size()) + L" 个候选区域"); // 状态
        else // 未找到
            updateStatus(L"人脸定位：未找到明显人脸（肤色像素 " + std::to_wstring(result.skinPixels) + L"）"); // 状态
        invalidate(); // 重绘
    }

    // 复制设置。
    void App::copySettings() // 复制
    {
        m_clipboardParams = m_params; // 复制
        updateStatus(L"已复制当前设置"); // 状态
    }

    // 粘贴设置。
    void App::pasteSettings() // 粘贴
    {
        beforeChange(); // 入栈
        applyParams(m_clipboardParams); // 应用
        updateStatus(L"已粘贴设置"); // 状态
    }

    // 套用预设。
    void App::applyPresetByName(const std::wstring& name) // 预设
    {
        Params p; // 参数
        if (!presetByName(wideToUtf8(name), p)) // 查找
        {
            messageBox(m_hwnd, L"找不到预设：" + name, L"光影工坊"); // 提示
            return; // 返回
        }
        beforeChange(); // 入栈
        applyParams(p); // 应用
        updateStatus(L"已套用预设：" + name); // 状态
    }

    // 保存预设。
    void App::savePresetDialog() // 保存预设
    {
        const std::wstring name = promptText(L"保存预设", L"我的预设"); // 输入
        if (name.empty()) return; // 取消
        std::wstring error; // 错误
        if (!savePreset(wideToUtf8(name), m_params, &error)) // 保存
        {
            messageBox(m_hwnd, L"保存失败：" + error, L"光影工坊"); // 提示
            return; // 返回
        }
        refreshPresetList(); // 刷新
        updateStatus(L"已保存预设：" + name); // 状态
    }

    // 删除预设。
    void App::deleteSelectedPreset() // 删除预设
    {
        const std::vector<Preset> list = allPresets(); // 全部
        if (m_presetSel < 0 || m_presetSel >= int(list.size())) return; // 无效
        const std::wstring name = utf8ToWide(list[size_t(m_presetSel)].name); // 名称
        std::wstring error; // 错误
        if (!deletePreset(wideToUtf8(name), &error)) // 删除
        {
            messageBox(m_hwnd, L"删除失败：" + error, L"光影工坊"); // 提示
            return; // 返回
        }
        m_presetSel = 0; // 回到第一
        refreshPresetList(); // 刷新
        updateStatus(L"已删除预设：" + name); // 状态
    }

    // 导入预设。
    void App::importPresetDialog() // 导入
    {
        std::wstring path; // 路径
        if (!pickOpenJson(m_hwnd, path)) return; // 取消
        std::string name; // 名称
        Params params; // 参数
        std::wstring error; // 错误
        if (!importPresetFile(path, name, params, &error)) // 导入
        {
            messageBox(m_hwnd, L"导入失败：" + error, L"光影工坊"); // 提示
            return; // 返回
        }
        if (name.empty()) name = "导入预设"; // 兜底
        if (!savePreset(name, params, &error)) // 保存
        {
            messageBox(m_hwnd, L"导入后保存失败：" + error, L"光影工坊"); // 提示
            return; // 返回
        }
        refreshPresetList(); // 刷新
        updateStatus(L"已导入预设：" + utf8ToWide(name)); // 状态
    }

    // 导出预设。
    void App::exportSelectedPreset() // 导出
    {
        const std::vector<Preset> list = allPresets(); // 全部
        if (m_presetSel < 0 || m_presetSel >= int(list.size())) return; // 无效
        const Preset& preset = list[size_t(m_presetSel)]; // 预设
        const std::wstring name = utf8ToWide(preset.name); // 名称
        std::wstring path; // 路径
        if (!pickSavePath(m_hwnd, L"预设 JSON\0*.json\0\0", L"json", (name + L".json").c_str(), path)) return; // 对话框
        std::wstring error; // 错误
        if (!exportPresetFile(preset.name, preset.params, path, &error)) // 导出
        {
            messageBox(m_hwnd, L"导出失败：" + error, L"光影工坊"); // 提示
            return; // 返回
        }
        updateStatus(L"已导出预设：" + path); // 状态
    }

    // 吸管白平衡。
    void App::pickWhiteBalance(int sx, int sy) // 吸管
    {
        if (m_preview.empty() || m_imageRect.right <= m_imageRect.left) return; // 无图
        const double fx = double(sx - m_imageRect.left) / std::max(1, int(m_imageRect.right - m_imageRect.left));
        // x 比例
        const double fy = double(sy - m_imageRect.top) / std::max(1, int(m_imageRect.bottom - m_imageRect.top)); // y 比例
        const int ix = clampi(int(fx * m_preview.width), 0, m_preview.width - 1); // 预览 x
        const int iy = clampi(int(fy * m_preview.height), 0, m_preview.height - 1); // 预览 y
        long long r = 0, g = 0, b = 0, n = 0; // 累加
        for (int y = iy - 3; y <= iy + 3; ++y) // 5x5
            for (int x = ix - 3; x <= ix + 3; ++x) // 5x5
            {
                const int xx = clampi(x, 0, m_preview.width - 1), yy = clampi(y, 0, m_preview.height - 1); // 钳制
                const uint32_t p = m_preview.at(xx, yy); // 像素
                r += pixR(p);
                g += pixG(p);
                b += pixB(p);
                ++n; // 累加
            }
        if (n == 0) return; // 无样本
        const double avgR = double(r) / n, avgG = double(g) / n, avgB = double(b) / n; // 平均
        const double gray = (avgR + avgG + avgB) / 3.0; // 目标灰
        beforeChange(); // 入栈
        m_params.wbEnabled = true; // 启用
        m_params.wbShiftR = clampd(std::log(gray / std::max(1.0, avgR)) * 100.0, -100.0, 100.0); // 红
        m_params.wbShiftG = clampd(std::log(gray / std::max(1.0, avgG)) * 100.0, -100.0, 100.0); // 绿
        m_params.wbShiftB = clampd(std::log(gray / std::max(1.0, avgB)) * 100.0, -100.0, 100.0); // 蓝
        refreshAll(); // 刷新
        scheduleRender(); // 渲染
        updateStatus(L"吸管白平衡：已按取样点校正"); // 状态
    }

    // 缩放。
    void App::zoomBy(double factor) // 缩放
    {
        m_fit = false; // 离开适应
        m_zoom = clampd(m_zoom * factor, 0.02, 8.0); // 缩放
        invalidate(); // 重绘
    }

    // 适应窗口。
    void App::fitView() // 适应
    {
        m_fit = true; // 适应
        m_panX = m_panY = 0; // 复位
        invalidate(); // 重绘
    }

    // 实际像素。
    void App::actualSize() // 100%
    {
        m_fit = false; // 关闭适应
        m_zoom = 1.0; // 100%
        m_panX = m_panY = 0; // 复位
        invalidate(); // 重绘
    }

    // 对比。
    void App::toggleCompare() // 对比
    {
        m_compare = !m_compare; // 切换
        invalidate(); // 重绘
        updateStatus(m_compare ? L"对比分屏：A 原图 / B 效果" : L"已退出对比"); // 状态
    }

    // 吸管。
    void App::togglePick() // 吸管
    {
        m_pick = !m_pick; // 切换
        invalidate(); // 重绘
        updateStatus(m_pick ? L"吸管模式：点击画面取样白平衡（W 或 ESC 退出）" : L"已退出吸管"); // 状态
    }

    // 全屏。
    void App::toggleFullscreen() // 全屏
    {
        if (!m_fullscreen) // 进入
        {
            GetWindowPlacement(m_hwnd, &m_savedPlacement); // 保存
            SetMenu(m_hwnd, nullptr); // 隐藏菜单
            SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE); // 无边框
            MONITORINFO info = {sizeof(MONITORINFO)}; // 监视器
            GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &info); // 取
            SetWindowPos(m_hwnd, HWND_TOP, info.rcMonitor.left, info.rcMonitor.top,
                         info.rcMonitor.right - info.rcMonitor.left, info.rcMonitor.bottom - info.rcMonitor.top,
                         SWP_FRAMECHANGED); // 铺满
            m_fullscreen = true; // 标记
        }
        else // 退出
        {
            SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW); // 恢复样式
            SetMenu(m_hwnd, m_menu); // 恢复菜单
            SetWindowPlacement(m_hwnd, &m_savedPlacement); // 恢复位置
            SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER); // 刷新
            m_fullscreen = false; // 标记
        }
        layout(); // 布局
        rebuildWidgets(); // 控件
        invalidate(); // 重绘
    }

    // 关于。
    void App::showAbout() // 关于
    {
        const std::wstring text =
            L"光影工坊 XuVision Studio · C++/Win32 版\n"
            L"作者：徐某\n\n"
            L"一款参数化、非破坏性专业图像处理器：\n"
            L"RAW 预览兜底 · 15 款胶片 / 7 款相纸 · 曲线 · HSL 八色区\n"
            L"光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印\n"
            L"批处理 · 预设 · 8 套主题 · 33³ .cube LUT 导出\n\n"
            L"零第三方图像库：全部像素算法为手写实现。\n"
            L"设置与预设目录：%USERPROFILE%\\XuVisionStudio\n\n"
            L"快捷键：Ctrl+O/S/E/B/Z/Y，\\ 对比，W 吸管，F 人脸，F11 全屏。\n\n"
            L"免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。"; // 正文
        MessageBoxW(m_hwnd, text.c_str(), L"关于 光影工坊 XuVision Studio（C++ 版）", MB_OK | MB_ICONINFORMATION); // 显示
    }

    // 快捷键。
    void App::showShortcuts() // 快捷键
    {
        const std::wstring text =
            L"Ctrl+O  打开图片\nCtrl+S  保存\nCtrl+E  导出\nCtrl+B  批处理\n"
            L"Ctrl+Z  撤销\nCtrl+Y  重做\nCtrl+0  适应窗口\nCtrl+1  实际像素\n"
            L"Ctrl++ / Ctrl+-  放大 / 缩小\n\\  对比分屏\nW  吸管白平衡\nF  人脸定位\n"
            L"← / →  上一张 / 下一张\nF11  全屏\nCtrl+,  首选项\n"
            L"Ctrl+Alt+C / Ctrl+Alt+V  复制 / 粘贴设置"; // 正文
        MessageBoxW(m_hwnd, text.c_str(), L"快捷键", MB_OK | MB_ICONINFORMATION); // 显示
    }

    // 打开日志目录。
    void App::openLogFolder() // 日志
    {
        const std::wstring dir = joinPath(userDataDir(), L"logs"); // 目录
        ensureDir(dir); // 创建
        ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); // 打开
    }

    // ------------------------------ 对话框 --------------------------------------

    // 内部：取编辑框文本。
    static std::wstring controlText(HWND control) // 文本
    {
        const int length = GetWindowTextLengthW(control); // 长度
        std::vector<wchar_t> buffer(size_t(length) + 1, 0); // 缓冲
        GetWindowTextW(control, buffer.data(), length + 1); // 读取
        return std::wstring(buffer.data()); // 返回
    }

    // 内部：取整数。
    static int controlInt(HWND control, int fallback) // 整数
    {
        const std::wstring text = controlText(control); // 文本
        if (text.empty()) return fallback; // 默认
        return _wtoi(text.c_str()); // 转换
    }

    // 内部：颜色到 COLORREF。
    static COLORREF toColorRef(uint32_t color) // 颜色
    {
        return RGB(int((color >> 16) & 0xFF), int((color >> 8) & 0xFF), int(color & 0xFF)); // 转换
    }

    // 导出对话框状态。
    struct ExportState // 导出状态
    {
        App* app = nullptr; // 应用
        bool done = false; // 结束
        bool ok = false; // 确定
        HWND format = nullptr; // 格式
        HWND quality = nullptr; // 质量
        HWND width = nullptr; // 宽
        HWND height = nullptr; // 高
        HWND sixteen = nullptr; // 16 位
        HWND lut = nullptr; // LUT
        HWND path = nullptr; // 路径
        HWND pattern = nullptr; // 文件名模板
        HBRUSH brush = nullptr; // 背景刷
        HFONT font = nullptr; // 字体
        std::wstring pathText; // 结果路径
        std::wstring patternText; // 结果模板
        int formatIndex = 0; // 结果格式
        int qualityValue = 95; // 结果质量
        int widthValue = 0; // 结果宽
        int heightValue = 0; // 结果高
        bool sixteenValue = false; // 结果 16 位
        bool lutValue = false; // 结果 LUT
    };

    // 批处理状态。
    struct BatchState // 批处理状态
    {
        App* app = nullptr; // 应用
        bool done = false; // 结束
        HWND input = nullptr; // 输入
        HWND output = nullptr; // 输出
        HWND preset = nullptr; // 预设
        HWND format = nullptr; // 格式
        HWND quality = nullptr; // 质量
        HWND log = nullptr; // 日志
        HWND list = nullptr; // 文件列表
        std::vector<std::wstring> files; // 待处理文件
        HBRUSH brush = nullptr; // 刷
        HFONT font = nullptr; // 字体
    };

    // 刷新批处理文件列表。
    static void refreshBatchList(BatchState* state) // 刷新列表
    {
        if (!state || !state->list) return; // 无列表
        SendMessageW(state->list, LB_RESETCONTENT, 0, 0); // 清空
        for (const std::wstring& file : state->files) // 遍历
            SendMessageW(state->list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(fileNameOf(file).c_str())); // 加文件名
        if (state->input) // 输入框显示数量
            SetWindowTextW(state->input, (std::to_wstring(state->files.size()) + L" 张待处理").c_str()); // 数量
    }

    // 设置状态。
    struct SettingsState // 设置状态
    {
        App* app = nullptr; // 应用
        bool done = false; // 结束
        bool ok = false; // 确定
        HWND theme = nullptr; // 主题
        HWND preview = nullptr; // 预览
        HWND threads = nullptr; // 线程
        HWND undo = nullptr; // 撤销
        HWND glass = nullptr; // 玻璃
        HBRUSH brush = nullptr; // 刷
        HFONT font = nullptr; // 字体
        int themeIndex = 1; // 结果主题
        int previewEdge = 1400; // 结果预览
        int threadCount = 0; // 结果线程
        int undoLevels = 60; // 结果撤销
        int glassOpacity = 82; // 结果玻璃
    };

    // 文本输入状态。
    struct PromptState // 输入状态
    {
        bool done = false; // 结束
        bool ok = false; // 确定
        HWND edit = nullptr; // 编辑框
        HBRUSH brush = nullptr; // 刷
        HFONT font = nullptr; // 字体
        std::wstring text; // 结果文本
    };

    // 导出对话框过程。
LRESULT CALLBACK App::exportDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) // 导出
    {
        ExportState* state = reinterpret_cast<ExportState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)); // 状态
        switch (msg) // 分派
        {
        case WM_COMMAND: // 命令
            if (!state) break; // 无状态
            switch (LOWORD(wParam)) // 判断
            {
            case 5008: // 浏览
                {
                    std::wstring path = controlText(state->path); // 当前
                    const std::wstring ext = extensionOf(path); // 扩展
                    const std::wstring filter = saveFileFilter(); // 过滤器
                    if (pickSavePath(hwnd, filter.c_str(), ext.empty() ? L"jpg" : ext.c_str(), path.c_str(),
                                     path)) // 选择
                        SetWindowTextW(state->path, path.c_str()); // 更新
                    return 0; // 返回
                }
            case 5009: // 确定
                {
                    std::wstring path = controlText(state->path); // 路径
                    if (path.empty()) // 为空
                    {
                        const std::wstring filter = saveFileFilter(); // 过滤器
                        if (!pickSavePath(hwnd, filter.c_str(), L"jpg", L"export.jpg", path)) return 0; // 选择
                        SetWindowTextW(state->path, path.c_str()); // 更新
                    }
                    state->pathText = path; // 先保存结果
                    state->patternText = controlText(state->pattern); // 模板
                    state->formatIndex = int(SendMessageW(state->format, CB_GETCURSEL, 0, 0)); // 格式
                    state->qualityValue = clampi(controlInt(state->quality, 95), 1, 100); // 质量
                    state->widthValue = std::max(0, controlInt(state->width, 0)); // 宽
                    state->heightValue = std::max(0, controlInt(state->height, 0)); // 高
                    state->sixteenValue = SendMessageW(state->sixteen, BM_GETCHECK, 0, 0) == BST_CHECKED; // 16 位
                    state->lutValue = SendMessageW(state->lut, BM_GETCHECK, 0, 0) == BST_CHECKED; // LUT
                    state->ok = true; // 成功
                    DestroyWindow(hwnd); // 关闭
                    return 0; // 返回
                }
            case 5010: // 取消
                DestroyWindow(hwnd); // 关闭
                return 0; // 返回
            }
            break; // 其它
        case WM_CTLCOLORSTATIC: // 静态文字
        case WM_CTLCOLORBTN: // 按钮
            if (state && state->brush) // 有刷
            {
                SetTextColor(reinterpret_cast<HDC>(wParam),
                             toColorRef(themeAt(state->app->m_settings.theme).text)); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam),
                           toColorRef(themeAt(state->app->m_settings.theme).panel)); // 背景
                return reinterpret_cast<LRESULT>(state->brush); // 返回
            }
            break; // 默认
        case WM_CTLCOLOREDIT: // 编辑框
            if (state && state->brush) // 有刷
            {
                SetTextColor(reinterpret_cast<HDC>(wParam),
                             toColorRef(themeAt(state->app->m_settings.theme).text)); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam), toColorRef(themeAt(state->app->m_settings.theme).well)); // 背景
                return reinterpret_cast<LRESULT>(state->brush); // 返回
            }
            break; // 默认
        case WM_CLOSE: DestroyWindow(hwnd);
            return 0; // 关闭
        case WM_DESTROY: // 销毁
            if (state) state->done = true; // 标记
            if (state && state->brush) DeleteObject(state->brush); // 删刷
            if (state && state->font) DeleteObject(state->font); // 删字体
            return 0; // 返回
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam); // 默认
    }

    // 导出对话框。
    void App::showExportDialog() // 导出
    {
        ExportState state; // 状态
        state.app = this; // 应用
        const Theme& theme = themeAt(m_settings.theme); // 主题
        state.brush = CreateSolidBrush(toColorRef(theme.panel)); // 刷
        state.font = CreateFontW(-int(12 * m_dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI"); // 字体
        const wchar_t* className = L"XuExportDialogWindow"; // 类名
        static bool registered = false; // 注册标记
        if (!registered) // 注册
        {
            WNDCLASSEXW wc = {sizeof(WNDCLASSEXW)}; // 类
            wc.lpfnWndProc = &App::exportDialogProc; // 过程
            wc.hInstance = m_instance; // 实例
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); // 光标
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); // 背景
            wc.lpszClassName = className; // 类名
            RegisterClassExW(&wc); // 注册
            registered = true; // 标记
        }
        RECT mainRect; // 主窗口
        GetWindowRect(m_hwnd, &mainRect); // 取
        RECT rc = {0, 0, S(600), S(510)}; // 客户区
        AdjustWindowRectEx(&rc, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME); // 调整
        HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, className, L"导出设置",
                                   WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                   mainRect.left + ((mainRect.right - mainRect.left) - (rc.right - rc.left)) / 2,
                                   mainRect.top + ((mainRect.bottom - mainRect.top) - (rc.bottom - rc.top)) / 2,
                                   rc.right - rc.left, rc.bottom - rc.top, m_hwnd, nullptr, m_instance, nullptr); // 创建
        if (!dlg) return; // 失败
        SetWindowLongPtrW(dlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state)); // 状态
        auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                      int id) -> HWND // 创建控件
        {
            HWND control = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                                           S(x), S(y), S(w), S(h), dlg, reinterpret_cast<HMENU>(INT_PTR(id)),
                                           m_instance, nullptr); // 创建
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(state.font), TRUE); // 字体
            return control; // 返回
        };
        mk(L"STATIC", L"导出设置", SS_LEFT, 18, 14, 200, 24, 0); // 标题
        mk(L"STATIC", L"格式", SS_LEFT, 18, 54, 60, 22, 0); // 标签
        state.format = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST, 90, 50, 160, 200, 5001); // 格式
        SendMessageW(state.format, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"JPEG")); // 项
        SendMessageW(state.format, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"PNG")); // 项
        SendMessageW(state.format, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"BMP")); // 项
        SendMessageW(state.format, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"TIFF")); // 项
        SendMessageW(state.format, CB_SETCURSEL, WPARAM(clampi(m_exportFormat, 0, 3)), 0); // 当前
        mk(L"STATIC", L"JPEG 质量", SS_LEFT, 18, 92, 90, 22, 0); // 标签
        state.quality = mk(L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL, 120, 88, 80, 24, 5002); // 质量
        SetWindowTextW(state.quality, std::to_wstring(m_exportQuality).c_str()); // 初值
        mk(L"STATIC", L"宽", SS_LEFT, 18, 130, 30, 22, 0); // 标签
        state.width = mk(L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL, 50, 126, 90, 24, 5003); // 宽
        SetWindowTextW(state.width, std::to_wstring(m_exportWidth).c_str()); // 初值
        mk(L"STATIC", L"高（0=原图）", SS_LEFT, 160, 130, 110, 22, 0); // 标签
        state.height = mk(L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL, 275, 126, 90, 24, 5004); // 高
        SetWindowTextW(state.height, std::to_wstring(m_exportHeight).c_str()); // 初值
        state.sixteen = mk(L"BUTTON", L"16 位 TIFF", BS_AUTOCHECKBOX, 18, 164, 140, 24, 5005); // 16 位
        SendMessageW(state.sixteen, BM_SETCHECK, m_export16 ? BST_CHECKED : BST_UNCHECKED, 0); // 状态
        state.lut = mk(L"BUTTON", L"同时导出 33³ .cube LUT", BS_AUTOCHECKBOX, 180, 164, 220, 24, 5006); // LUT
        SendMessageW(state.lut, BM_SETCHECK, m_exportLut ? BST_CHECKED : BST_UNCHECKED, 0); // 状态
        mk(L"STATIC", L"输出文件", SS_LEFT, 18, 210, 90, 22, 0); // 标签
        state.path = mk(L"EDIT", L"", ES_AUTOHSCROLL, 18, 234, 470, 24, 5007); // 路径
        mk(L"BUTTON", L"浏览…", BS_PUSHBUTTON, 500, 233, 80, 26, 5008); // 浏览
        mk(L"STATIC", L"文件名模板", SS_LEFT, 18, 270, 90, 22, 0); // 标签
        state.pattern = mk(L"EDIT", L"", ES_AUTOHSCROLL, 110, 266, 460, 24, 5011); // 模板
        SetWindowTextW(state.pattern, utf8ToWide(m_params.exportFileNamePattern).c_str()); // 初值
        mk(L"STATIC", L"支持 %name% %film% %paper% %date% %time% %index%。宽/高为 0 时保持原图；TIFF 勾选 16 位会写出真正的 16 位无压缩 TIFF。",
           SS_LEFT, 18, 306, 560, 54, 0); // 提示
        mk(L"BUTTON", L"确定", BS_DEFPUSHBUTTON, 390, 430, 90, 30, 5009); // 确定
        mk(L"BUTTON", L"取消", BS_PUSHBUTTON, 490, 430, 90, 30, 5010); // 取消
        // 默认路径。
        std::wstring path = m_exportPath; // 当前
        if (path.empty() || !fileExists(path)) // 需要生成
        {
            const std::wstring current = currentFilePath(); // 当前文件
            const wchar_t* exts[4] = {L"jpg", L"png", L"bmp", L"tif"}; // 扩展
            const std::wstring dir = m_lastDir.empty() ? exeDir() : m_lastDir; // 目录
            std::wstring film = L"digital"; // 胶片名
            if (const FilmProfile* profile = findFilm(m_params.filmStock)) film = profile->id == "none"
                ? L"digital"
                : utf8ToWide(profile->nameZh); // 查找
            std::wstring paper = L"paper"; // 相纸名
            if (const PrintProfile* profile = findPrint(m_params.printStock)) paper = profile->id == "none"
                ? L"paper"
                : utf8ToWide(profile->nameZh); // 查找
            path = buildExportPath(dir, current.empty() ? L"photo.jpg" : current,
                                   utf8ToWide(m_params.exportFileNamePattern), film, paper, 0,
                                   exts[clampi(m_exportFormat, 0, 3)]); // 按模板生成
        }
        SetWindowTextW(state.path, path.c_str()); // 设置
        logLine(L"[CPP] 导出路径控件=" + std::to_wstring(reinterpret_cast<uintptr_t>(state.path)) + L" 默认=" + path); // 日志
        EnableWindow(m_hwnd, FALSE); // 模态
        ShowWindow(dlg, SW_SHOW); // 显示
        SetFocus(state.path); // 焦点
        MSG msg; // 消息
        while (!state.done && GetMessageW(&msg, nullptr, 0, 0) > 0) // 模态循环
        {
            if (!IsDialogMessageW(dlg, &msg)) // 对话框按键
            {
                TranslateMessage(&msg); // 翻译
                DispatchMessageW(&msg); // 分派
            }
        }
        EnableWindow(m_hwnd, TRUE); // 恢复
        SetActiveWindow(m_hwnd); // 焦点
        if (state.ok) // 确定
        {
            m_exportPath = state.pathText; // 路径
            if (!state.patternText.empty()) m_params.exportFileNamePattern = wideToUtf8(state.patternText); // 模板
            m_exportFormat = clampi(state.formatIndex, 0, 3); // 格式
            m_exportQuality = clampi(state.qualityValue, 1, 100); // 质量
            m_exportWidth = std::max(0, state.widthValue); // 宽
            m_exportHeight = std::max(0, state.heightValue); // 高
            m_export16 = state.sixteenValue; // 16 位
            m_exportLut = state.lutValue; // LUT
            logLine(L"[CPP] 导出对话框确定：" + m_exportPath); // 日志
        }
    }

    // 批处理对话框过程。
LRESULT CALLBACK App::batchDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) // 批处理
    {
        BatchState* state = reinterpret_cast<BatchState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)); // 状态
        switch (msg) // 分派
        {
        case WM_COMMAND: // 命令
            if (!state) break; // 无状态
            switch (LOWORD(wParam)) // 判断
            {
            case 5111: // 加入文件夹
                {
                    const std::wstring dir = pickFolder(hwnd, L"选择包含照片的文件夹"); // 选择
                    if (!dir.empty()) // 有效
                    {
                        std::error_code ec; // 错误
                        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) // 遍历
                        {
                            if (ec) break; // 错误
                            if (!entry.is_regular_file()) continue; // 只要文件
                            const std::wstring file = entry.path().wstring(); // 路径
                            if (isImageFile(file)) state->files.push_back(file); // 加入
                        }
                        refreshBatchList(state); // 刷新
                    }
                    return 0; // 返回
                }
            case 5112: // 输出浏览
                {
                    const std::wstring dir = pickFolder(hwnd, L"选择输出文件夹"); // 选择
                    if (!dir.empty()) SetWindowTextW(state->output, dir.c_str()); // 设置
                    return 0; // 返回
                }
            case 5114: // 加入文件
                {
                    std::vector<std::wstring> files; // 文件
                    if (pickOpenImages(hwnd, files)) // 选择
                    {
                        state->files.insert(state->files.end(), files.begin(), files.end()); // 追加
                        refreshBatchList(state); // 刷新
                    }
                    return 0; // 返回
                }
            case 5115: // 清空
                state->files.clear(); // 清空
                refreshBatchList(state); // 刷新
                return 0; // 返回
            case 5106: // 开始
                {
                    const std::wstring output = controlText(state->output); // 输出
                    if (output.empty()) // 缺少
                    {
                        MessageBoxW(hwnd, L"请先选择输出文件夹。", L"批处理", MB_OK); // 提示
                        return 0; // 返回
                    }
                    if (state->files.empty()) // 没有文件
                    {
                        MessageBoxW(hwnd, L"请先加入要处理的图片。", L"批处理", MB_OK); // 提示
                        return 0; // 返回
                    }
                    const int preset = int(SendMessageW(state->preset, CB_GETCURSEL, 0, 0)); // 预设
                    const int format = int(SendMessageW(state->format, CB_GETCURSEL, 0, 0)); // 格式
                    const int quality = clampi(controlInt(state->quality, 95), 1, 100); // 质量
                    state->app->m_batchLog = state->log; // 日志框
                    state->app->batchRun(state->files, output, preset, format, quality); // 执行
                    state->app->m_batchLog = nullptr; // 清
                    return 0; // 返回
                }
            case 5110: // 关闭
                DestroyWindow(hwnd); // 关闭
                return 0; // 返回
            }
            break; // 其它
        case WM_CTLCOLORSTATIC: // 静态
        case WM_CTLCOLORBTN: // 按钮
            if (state && state->brush) // 有刷
            {
                SetTextColor(reinterpret_cast<HDC>(wParam),
                             toColorRef(themeAt(state->app->m_settings.theme).text)); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam), toColorRef(themeAt(state->app->m_settings.theme).panel)); // 底
                return reinterpret_cast<LRESULT>(state->brush); // 刷
            }
            break; // 默认
        case WM_CTLCOLOREDIT: // 编辑
            if (state && state->brush) // 有刷
            {
                SetTextColor(reinterpret_cast<HDC>(wParam),
                             toColorRef(themeAt(state->app->m_settings.theme).text)); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam), toColorRef(themeAt(state->app->m_settings.theme).well)); // 底
                return reinterpret_cast<LRESULT>(state->brush); // 刷
            }
            break; // 默认
        case WM_CLOSE: DestroyWindow(hwnd);
            return 0; // 关闭
        case WM_DESTROY: // 销毁
            if (state) state->done = true; // 标记
            if (state && state->brush) DeleteObject(state->brush); // 删刷
            if (state && state->font) DeleteObject(state->font); // 删字体
            return 0; // 返回
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam); // 默认
    }

    // 批处理对话框。
    void App::showBatchDialog() // 批处理
    {
        BatchState state; // 状态
        state.app = this; // 应用
        const Theme& theme = themeAt(m_settings.theme); // 主题
        state.brush = CreateSolidBrush(toColorRef(theme.panel)); // 刷
        state.font = CreateFontW(-int(12 * m_dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI"); // 字体
        const wchar_t* className = L"XuBatchDialogWindow"; // 类名
        static bool registered = false; // 注册
        if (!registered) // 注册
        {
            WNDCLASSEXW wc = {sizeof(WNDCLASSEXW)}; // 类
            wc.lpfnWndProc = &App::batchDialogProc; // 过程
            wc.hInstance = m_instance; // 实例
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); // 光标
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); // 背景
            wc.lpszClassName = className; // 类名
            RegisterClassExW(&wc); // 注册
            registered = true; // 标记
        }
        RECT mainRect; // 主窗口
        GetWindowRect(m_hwnd, &mainRect); // 取
        RECT rc = {0, 0, S(680), S(620)}; // 客户区
        AdjustWindowRectEx(&rc, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME); // 调整
        HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, className, L"批处理",
                                   WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                   mainRect.left + ((mainRect.right - mainRect.left) - (rc.right - rc.left)) / 2,
                                   mainRect.top + ((mainRect.bottom - mainRect.top) - (rc.bottom - rc.top)) / 2,
                                   rc.right - rc.left, rc.bottom - rc.top, m_hwnd, nullptr, m_instance, nullptr); // 创建
        if (!dlg) return; // 失败
        SetWindowLongPtrW(dlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state)); // 状态
        auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                      int id) -> HWND // 控件
        {
            HWND control = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                                           S(x), S(y), S(w), S(h), dlg, reinterpret_cast<HMENU>(INT_PTR(id)),
                                           m_instance, nullptr); // 创建
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(state.font), TRUE); // 字体
            return control; // 返回
        };
        mk(L"STATIC", L"批处理：加入文件/文件夹、套预设、批量导出", SS_LEFT, 18, 14, 420, 24, 0); // 标题
        mk(L"STATIC", L"待处理文件", SS_LEFT, 18, 52, 120, 22, 0); // 标签
        state.input = mk(L"EDIT", L"0 张待处理", ES_READONLY | ES_AUTOHSCROLL, 18, 76, 540, 24, 5101); // 数量
        mk(L"BUTTON", L"加入文件…", BS_PUSHBUTTON, 568, 75, 100, 26, 5114); // 文件
        mk(L"BUTTON", L"加入文件夹…", BS_PUSHBUTTON, 568, 107, 100, 26, 5111); // 文件夹
        mk(L"BUTTON", L"清空", BS_PUSHBUTTON, 568, 139, 100, 26, 5115); // 清空
        state.list = mk(L"LISTBOX", L"", LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER, 18, 104, 540, 76, 5113); // 列表
        mk(L"STATIC", L"输出文件夹", SS_LEFT, 18, 188, 90, 22, 0); // 标签
        state.output = mk(L"EDIT", L"", ES_AUTOHSCROLL, 18, 212, 540, 24, 5102); // 输出
        mk(L"BUTTON", L"浏览…", BS_PUSHBUTTON, 568, 211, 100, 26, 5112); // 浏览
        mk(L"STATIC", L"预设", SS_LEFT, 18, 248, 50, 22, 0); // 标签
        state.preset = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST, 70, 244, 240, 220, 5103); // 预设
        SendMessageW(state.preset, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"当前参数")); // 当前
        for (const Preset& preset : allPresets()) // 预设
        {
            const std::wstring name = utf8ToWide(preset.name); // 名称
            SendMessageW(state.preset, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str())); // 项
        }
        SendMessageW(state.preset, CB_SETCURSEL, 0, 0); // 默认
        mk(L"STATIC", L"格式", SS_LEFT, 330, 248, 40, 22, 0); // 标签
        state.format = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST, 376, 244, 100, 160, 5104); // 格式
        SendMessageW(state.format, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"JPG")); // 项
        SendMessageW(state.format, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"PNG")); // 项
        SendMessageW(state.format, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"BMP")); // 项
        SendMessageW(state.format, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"TIFF")); // 项
        SendMessageW(state.format, CB_SETCURSEL, 0, 0); // 默认
        mk(L"STATIC", L"质量", SS_LEFT, 492, 248, 40, 22, 0); // 标签
        state.quality = mk(L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL, 536, 244, 60, 24, 5105); // 质量
        SetWindowTextW(state.quality, L"95"); // 默认
        mk(L"BUTTON", L"开始批处理", BS_PUSHBUTTON, 18, 284, 130, 32, 5106); // 开始
        mk(L"BUTTON", L"关闭", BS_PUSHBUTTON, 568, 284, 100, 32, 5110); // 关闭
        mk(L"STATIC", L"日志", SS_LEFT, 18, 328, 80, 22, 0); // 标签
        state.log = mk(L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL,
                       18, 352, 650, 250, 5107); // 日志
        if (!m_lastDir.empty()) SetWindowTextW(state.output, joinPath(m_lastDir, L"export").c_str()); // 默认输出
        refreshBatchList(&state); // 初始列表
        EnableWindow(m_hwnd, FALSE); // 模态
        ShowWindow(dlg, SW_SHOW); // 显示
        MSG msg; // 消息
        while (!state.done && GetMessageW(&msg, nullptr, 0, 0) > 0) // 循环
        {
            if (!IsDialogMessageW(dlg, &msg)) // 对话框
            {
                TranslateMessage(&msg); // 翻译
                DispatchMessageW(&msg); // 分派
            }
        }
        EnableWindow(m_hwnd, TRUE); // 恢复
        SetActiveWindow(m_hwnd); // 焦点
    }

    // 设置对话框过程。
LRESULT CALLBACK App::settingsDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) // 设置
    {
        SettingsState* state = reinterpret_cast<SettingsState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)); // 状态
        switch (msg) // 分派
        {
        case WM_COMMAND: // 命令
            if (!state) break; // 无
            if (LOWORD(wParam) == 5206) // 确定
            {
                state->themeIndex = int(SendMessageW(state->theme, CB_GETCURSEL, 0, 0)); // 主题
                state->previewEdge = clampi(controlInt(state->preview, 1400), 320, 6000); // 预览
                state->threadCount = clampi(controlInt(state->threads, 0), 0, 64); // 线程
                state->undoLevels = clampi(controlInt(state->undo, 60), 5, 300); // 撤销
                state->glassOpacity = clampi(controlInt(state->glass, 82), 15, 100); // 玻璃
                state->ok = true; // 标记
                DestroyWindow(hwnd); // 关闭
                return 0; // 返回
            }
            if (LOWORD(wParam) == 5207)
            {
                DestroyWindow(hwnd);
                return 0;
            } // 取消
            break; // 其它
        case WM_CTLCOLORSTATIC: // 静态
        case WM_CTLCOLORBTN: // 按钮
            if (state && state->brush) // 有刷
            {
                SetTextColor(reinterpret_cast<HDC>(wParam),
                             toColorRef(themeAt(state->app->m_settings.theme).text)); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam), toColorRef(themeAt(state->app->m_settings.theme).panel)); // 底
                return reinterpret_cast<LRESULT>(state->brush); // 刷
            }
            break; // 默认
        case WM_CTLCOLOREDIT: // 编辑
            if (state && state->brush) // 有刷
            {
                SetTextColor(reinterpret_cast<HDC>(wParam),
                             toColorRef(themeAt(state->app->m_settings.theme).text)); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam), toColorRef(themeAt(state->app->m_settings.theme).well)); // 底
                return reinterpret_cast<LRESULT>(state->brush); // 刷
            }
            break; // 默认
        case WM_CLOSE: DestroyWindow(hwnd);
            return 0; // 关闭
        case WM_DESTROY: // 销毁
            if (state) state->done = true; // 标记
            if (state && state->brush) DeleteObject(state->brush); // 删刷
            if (state && state->font) DeleteObject(state->font); // 删字体
            return 0; // 返回
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam); // 默认
    }

    // 设置对话框。
    void App::showSettingsDialog() // 设置
    {
        SettingsState state; // 状态
        state.app = this; // 应用
        const Theme& theme = themeAt(m_settings.theme); // 主题
        state.brush = CreateSolidBrush(toColorRef(theme.panel)); // 刷
        state.font = CreateFontW(-int(12 * m_dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI"); // 字体
        const wchar_t* className = L"XuSettingsDialogWindow"; // 类名
        static bool registered = false; // 注册
        if (!registered) // 注册
        {
            WNDCLASSEXW wc = {sizeof(WNDCLASSEXW)}; // 类
            wc.lpfnWndProc = &App::settingsDialogProc; // 过程
            wc.hInstance = m_instance; // 实例
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); // 光标
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); // 背景
            wc.lpszClassName = className; // 类名
            RegisterClassExW(&wc); // 注册
            registered = true; // 标记
        }
        RECT mainRect; // 主窗口
        GetWindowRect(m_hwnd, &mainRect); // 取
        RECT rc = {0, 0, S(520), S(360)}; // 客户区
        AdjustWindowRectEx(&rc, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME); // 调整
        HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, className, L"首选项",
                                   WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                   mainRect.left + ((mainRect.right - mainRect.left) - (rc.right - rc.left)) / 2,
                                   mainRect.top + ((mainRect.bottom - mainRect.top) - (rc.bottom - rc.top)) / 2,
                                   rc.right - rc.left, rc.bottom - rc.top, m_hwnd, nullptr, m_instance, nullptr); // 创建
        if (!dlg) return; // 失败
        SetWindowLongPtrW(dlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state)); // 状态
        auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                      int id) -> HWND // 控件
        {
            HWND control = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                                           S(x), S(y), S(w), S(h), dlg, reinterpret_cast<HMENU>(INT_PTR(id)),
                                           m_instance, nullptr); // 创建
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(state.font), TRUE); // 字体
            return control; // 返回
        };
        mk(L"STATIC", L"首选项", SS_LEFT, 18, 14, 160, 24, 0); // 标题
        mk(L"STATIC", L"主题", SS_LEFT, 18, 54, 100, 22, 0); // 主题
        state.theme = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST, 150, 50, 340, 240, 5201); // 下拉
        for (int i = 0; i < themeCount(); ++i) // 主题项
            SendMessageW(state.theme, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(themeAt(i).nameZh.c_str())); // 添加
        SendMessageW(state.theme, CB_SETCURSEL, WPARAM(m_settings.theme), 0); // 当前
        mk(L"STATIC", L"预览长边", SS_LEFT, 18, 94, 110, 22, 0); // 标签
        state.preview = mk(L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL, 150, 90, 120, 24, 5202); // 编辑
        SetWindowTextW(state.preview, std::to_wstring(m_settings.previewEdge).c_str()); // 初值
        mk(L"STATIC", L"线程数（0=自动）", SS_LEFT, 18, 134, 130, 22, 0); // 标签
        state.threads = mk(L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL, 150, 130, 120, 24, 5203); // 编辑
        SetWindowTextW(state.threads, std::to_wstring(m_settings.threads).c_str()); // 初值
        mk(L"STATIC", L"撤销层数", SS_LEFT, 18, 174, 110, 22, 0); // 标签
        state.undo = mk(L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL, 150, 170, 120, 24, 5204); // 编辑
        SetWindowTextW(state.undo, std::to_wstring(m_settings.undoLevels).c_str()); // 初值
        mk(L"STATIC", L"玻璃不透明度", SS_LEFT, 18, 214, 120, 22, 0); // 标签
        state.glass = mk(L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL, 150, 210, 120, 24, 5205); // 编辑
        SetWindowTextW(state.glass, std::to_wstring(m_settings.glassOpacity).c_str()); // 初值
        mk(L"BUTTON", L"确定", BS_DEFPUSHBUTTON, 300, 300, 90, 30, 5206); // 确定
        mk(L"BUTTON", L"取消", BS_PUSHBUTTON, 400, 300, 90, 30, 5207); // 取消
        EnableWindow(m_hwnd, FALSE); // 模态
        ShowWindow(dlg, SW_SHOW); // 显示
        MSG msg; // 消息
        while (!state.done && GetMessageW(&msg, nullptr, 0, 0) > 0) // 循环
        {
            if (!IsDialogMessageW(dlg, &msg)) // 对话框
            {
                TranslateMessage(&msg); // 翻译
                DispatchMessageW(&msg); // 分派
            }
        }
        EnableWindow(m_hwnd, TRUE); // 恢复
        SetActiveWindow(m_hwnd); // 焦点
        if (state.ok) // 确定
        {
            m_settings.theme = state.themeIndex; // 主题
            m_settings.previewEdge = state.previewEdge; // 预览
            m_settings.threads = state.threadCount; // 线程
            m_settings.undoLevels = state.undoLevels; // 撤销
            m_settings.glassOpacity = state.glassOpacity; // 玻璃
            m_settings.save(); // 保存
            applyDarkTitle(); // 标题
            rebuildWidgets(); // 重建
            scheduleRender(); // 重渲染
            invalidate(); // 重绘
        }
    }

    // 文本输入过程。
LRESULT CALLBACK App::promptDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) // 输入
    {
        PromptState* state = reinterpret_cast<PromptState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)); // 状态
        switch (msg) // 分派
        {
        case WM_COMMAND: // 命令
            if (!state) break; // 无
            if (LOWORD(wParam) == 5302) // 确定
            {
                state->text = controlText(state->edit); // 先保存
                state->ok = true; // 标记
                DestroyWindow(hwnd); // 关闭
                return 0; // 返回
            }
            if (LOWORD(wParam) == 5303)
            {
                DestroyWindow(hwnd);
                return 0;
            } // 取消
            break; // 其它
        case WM_CTLCOLORSTATIC: // 静态
            if (state && state->brush) // 有刷
            {
                SetTextColor(reinterpret_cast<HDC>(wParam), RGB(240, 240, 240)); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam), RGB(40, 44, 52)); // 底
                return reinterpret_cast<LRESULT>(state->brush); // 刷
            }
            break; // 默认
        case WM_CTLCOLOREDIT: // 编辑
            if (state && state->brush) // 有刷
            {
                SetTextColor(reinterpret_cast<HDC>(wParam), RGB(20, 24, 30)); // 文字
                SetBkColor(reinterpret_cast<HDC>(wParam), RGB(240, 244, 248)); // 底
                return reinterpret_cast<LRESULT>(state->brush); // 刷
            }
            break; // 默认
        case WM_CLOSE: DestroyWindow(hwnd);
            return 0; // 关闭
        case WM_DESTROY: // 销毁
            if (state) state->done = true; // 标记
            if (state && state->brush) DeleteObject(state->brush); // 删刷
            if (state && state->font) DeleteObject(state->font); // 删字体
            return 0; // 返回
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam); // 默认
    }

    // 文本输入。
    std::wstring App::promptText(const std::wstring& title, const std::wstring& initial) // 输入
    {
        PromptState state; // 状态
        state.brush = CreateSolidBrush(RGB(40, 44, 52)); // 刷
        state.font = CreateFontW(-int(12 * m_dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI"); // 字体
        const wchar_t* className = L"XuPromptDialogWindow"; // 类
        static bool registered = false; // 注册
        if (!registered) // 注册
        {
            WNDCLASSEXW wc = {sizeof(WNDCLASSEXW)}; // 类
            wc.lpfnWndProc = &App::promptDialogProc; // 过程
            wc.hInstance = m_instance; // 实例
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); // 光标
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); // 背景
            wc.lpszClassName = className; // 类名
            RegisterClassExW(&wc); // 注册
            registered = true; // 标记
        }
        RECT mainRect; // 主窗口
        GetWindowRect(m_hwnd, &mainRect); // 取
        RECT rc = {0, 0, S(460), S(180)}; // 客户区
        AdjustWindowRectEx(&rc, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME); // 调整
        HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, className, title.c_str(),
                                   WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                   mainRect.left + ((mainRect.right - mainRect.left) - (rc.right - rc.left)) / 2,
                                   mainRect.top + ((mainRect.bottom - mainRect.top) - (rc.bottom - rc.top)) / 2,
                                   rc.right - rc.left, rc.bottom - rc.top, m_hwnd, nullptr, m_instance, nullptr); // 创建
        if (!dlg) return std::wstring(); // 失败
        SetWindowLongPtrW(dlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state)); // 状态
        auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                      int id) -> HWND // 控件
        {
            HWND control = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                                           S(x), S(y), S(w), S(h), dlg, reinterpret_cast<HMENU>(INT_PTR(id)),
                                           m_instance, nullptr); // 创建
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(state.font), TRUE); // 字体
            return control; // 返回
        };
        mk(L"STATIC", title.c_str(), SS_LEFT, 18, 16, 400, 22, 0); // 标题
        state.edit = mk(L"EDIT", L"", ES_AUTOHSCROLL, 18, 48, 420, 26, 5301); // 编辑
        SetWindowTextW(state.edit, initial.c_str()); // 初值
        mk(L"BUTTON", L"确定", BS_DEFPUSHBUTTON, 260, 118, 90, 30, 5302); // 确定
        mk(L"BUTTON", L"取消", BS_PUSHBUTTON, 360, 118, 90, 30, 5303); // 取消
        EnableWindow(m_hwnd, FALSE); // 模态
        ShowWindow(dlg, SW_SHOW); // 显示
        SetFocus(state.edit); // 焦点
        SendMessageW(state.edit, EM_SETSEL, 0, -1); // 全选
        MSG msg; // 消息
        while (!state.done && GetMessageW(&msg, nullptr, 0, 0) > 0) // 循环
        {
            if (!IsDialogMessageW(dlg, &msg)) // 对话框
            {
                TranslateMessage(&msg); // 翻译
                DispatchMessageW(&msg); // 分派
            }
        }
        EnableWindow(m_hwnd, TRUE); // 恢复
        SetActiveWindow(m_hwnd); // 焦点
        return state.ok ? state.text : std::wstring(); // 返回
    }
} // namespace xu                                                              // 命名空间结束