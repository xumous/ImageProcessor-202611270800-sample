/* =============================================================================
 * xu_ui_dialogs.c —— 导出、批处理、设置、预设命名、颜色选择、关于
 * 作者：徐某
 * 这些窗口都是代码手工创建的，没有资源文件，图的是单 EXE 复制过去就能跑。
 * 每个对话框都走同一个模态小循环：禁用主窗口、跑消息、关闭后恢复。
 * 批处理在主线程逐张处理并手动泵消息，进度条和日志能实时刷新。
 * ========================================================================== */
#include "xu_ui_internal.h"

/* 快捷键说明长文本。 */
const wchar_t* XU_SHORTCUT_TEXT =
    L"Ctrl+O 打开图片\nCtrl+S 保存\nCtrl+E 导出\nCtrl+B 批处理\n"
    L"Ctrl+Z 撤销\nCtrl+Y 重做\nCtrl+0 适应窗口\nCtrl+1 100%\n"
    L"Ctrl++ / Ctrl+- 放大 / 缩小\n\\ 前后对比\nW 吸管白平衡\nF 人脸定位\n"
    L"← → 上一张 / 下一张\nF11 全屏\nCtrl+, 首选项\nCtrl+Alt+C / V 复制 / 粘贴设置";

/* 通用模态循环：禁用主窗口，直到对话框销毁。 */
static void xu_modal_loop(HWND dlg, HWND owner)
{
    EnableWindow(owner, FALSE); /* 禁用主窗口 */
    ShowWindow(dlg, SW_SHOW); /* 显示对话框 */
    SetForegroundWindow(dlg); /* 置于前台 */
    MSG msg; /* 消息 */
    while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        /* 循环 */
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE)
        {
            DestroyWindow(dlg);
            continue;
        } /* ESC 关闭 */
        if (!IsDialogMessageW(dlg, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        } /* 分发 */
    }
    EnableWindow(owner, TRUE); /* 恢复主窗口 */
    SetActiveWindow(owner); /* 激活 */
}

/* 统一设置控件字体。 */
static void xu_dlg_font(HWND h)
{
    if (h && g_app.font) SendMessageW(h, WM_SETFONT, (WPARAM)g_app.font, TRUE); /* 设置字体 */
}

/* 创建静态文本。 */
static HWND xu_dlg_label(HWND parent, const wchar_t* text, int x, int y, int w, int h)
{
    HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT, x, y, w, h, parent, NULL, g_app.inst,
                             NULL); /* 创建 */
    xu_dlg_font(c); /* 字体 */
    return c; /* 返回 */
}

/* 创建按钮。 */
static HWND xu_dlg_button(HWND parent, const wchar_t* text, int x, int y, int w, int h, int id)
{
    HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, y, w, h, parent,
                             (HMENU)(INT_PTR)id, g_app.inst, NULL); /* 创建 */
    xu_dlg_font(c); /* 字体 */
    return c; /* 返回 */
}

/* 创建编辑框。 */
static HWND xu_dlg_edit(HWND parent, const wchar_t* text, int x, int y, int w, int h, int id, DWORD extra)
{
    HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | extra,
                             x, y, w, h, parent, (HMENU)(INT_PTR)id, g_app.inst, NULL); /* 创建 */
    xu_dlg_font(c); /* 字体 */
    return c; /* 返回 */
}

/* 创建下拉框（调用者负责添加条目）。 */
static HWND xu_dlg_combo(HWND parent, int x, int y, int w, int h, int id)
{
    HWND c = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                             x, y, w, h, parent, (HMENU)(INT_PTR)id, g_app.inst, NULL); /* 创建 */
    xu_dlg_font(c); /* 字体 */
    return c; /* 返回 */
}

/* 创建复选框。 */
static HWND xu_dlg_check(HWND parent, const wchar_t* text, int x, int y, int w, int h, int id)
{
    HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, x, y, w, h, parent,
                             (HMENU)(INT_PTR)id, g_app.inst, NULL); /* 创建 */
    xu_dlg_font(c); /* 字体 */
    return c; /* 返回 */
}

/* 创建滑块并返回句柄。 */
static HWND xu_dlg_slider(HWND parent, int x, int y, int w, int h, int id, int min, int max, int value)
{
    HWND c = CreateWindowExW(0, TRACKBAR_CLASSW, L"", WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                             x, y, w, h, parent, (HMENU)(INT_PTR)id, g_app.inst, NULL); /* 创建 */
    SendMessageW(c, TBM_SETRANGE, TRUE, MAKELPARAM(min, max)); /* 范围 */
    SendMessageW(c, TBM_SETPOS, TRUE, value); /* 初值 */
    return c; /* 返回 */
}

/* -----------------------------------------------------------------------------
 * 输入框
 * -------------------------------------------------------------------------- */
typedef struct
{
    wchar_t title[128]; /* 标题 */
    wchar_t text[256]; /* 输入内容 */
    int ok; /* 是否确认 */
    HWND edit; /* 编辑框 */
} PromptState;

static PromptState g_prompt; /* 全局状态（同一时间只有一个） */
static int g_promptClassReady = 0; /* 类是否已注册 */

/* 输入框过程。 */
static LRESULT CALLBACK xu_prompt_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
        xu_dlg_label(hwnd, L"名称：", 16, 18, 80, 22); /* 标签 */
        g_prompt.edit = xu_dlg_edit(hwnd, g_prompt.text, 90, 16, 280, 24, 1, 0); /* 编辑框 */
        xu_dlg_button(hwnd, L"确定", 200, 64, 80, 28, IDOK); /* 确定 */
        xu_dlg_button(hwnd, L"取消", 290, 64, 80, 28, IDCANCEL); /* 取消 */
        SetFocus(g_prompt.edit); /* 焦点 */
        SendMessageW(g_prompt.edit, EM_SETSEL, 0, -1); /* 全选 */
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK)
        {
            /* 确定 */
            GetWindowTextW(g_prompt.edit, g_prompt.text, (int)_countof(g_prompt.text)); /* 取文本 */
            g_prompt.ok = 1; /* 标记 */
            DestroyWindow(hwnd); /* 关闭 */
        }
        else if (LOWORD(wp) == IDCANCEL)
        {
            /* 取消 */
            DestroyWindow(hwnd); /* 关闭 */
        }
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd); /* 关闭 */
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 弹出输入框；成功返回 1。 */
int ui_prompt(HWND owner, const wchar_t* title, const wchar_t* label, const wchar_t* def, wchar_t* out, int cap)
{
    if (!out || cap <= 0) return 0; /* 保护 */
    if (!g_promptClassReady)
    {
        /* 注册类 */
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.hInstance = g_app.inst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpfnWndProc = xu_prompt_proc;
        wc.lpszClassName = L"XuPromptDlg";
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        RegisterClassW(&wc);
        g_promptClassReady = 1; /* 标记 */
    }
    memset(&g_prompt, 0, sizeof(g_prompt)); /* 清零 */
    xu_wide_copy(g_prompt.title, 128, title ? title : L"输入"); /* 标题 */
    xu_wide_copy(g_prompt.text, 256, def ? def : L""); /* 默认值 */
    (void)label; /* 标签固定为“名称：” */
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"XuPromptDlg", g_prompt.title, WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               0, 0, 400, 132, owner, NULL, g_app.inst, NULL); /* 创建 */
    RECT pr, dr;
    GetWindowRect(owner, &pr);
    GetWindowRect(dlg, &dr); /* 居中 */
    SetWindowPos(dlg, NULL, pr.left + (pr.right - pr.left - 400) / 2, pr.top + (pr.bottom - pr.top - 132) / 2, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER); /* 定位 */
    xu_modal_loop(dlg, owner); /* 模态 */
    if (g_prompt.ok)
    {
        xu_wide_copy(out, cap, g_prompt.text);
        return 1;
    } /* 返回文本 */
    return 0; /* 取消 */
}

/* -----------------------------------------------------------------------------
 * 颜色选择
 * -------------------------------------------------------------------------- */
void ui_pick_color(HWND owner, XuPixel* target, const wchar_t* title)
{
    if (!target) return; /* 保护 */
    CHOOSECOLORW cc;
    memset(&cc, 0, sizeof(cc)); /* 清零 */
    COLORREF custom[16];
    memset(custom, 0, sizeof(custom)); /* 自定义色 */
    cc.lStructSize = sizeof(cc); /* 结构大小 */
    cc.hwndOwner = owner; /* 所有者 */
    cc.lpCustColors = custom; /* 自定义色 */
    cc.rgbResult = RGB(XU_R(*target), XU_G(*target), XU_B(*target)); /* 当前色 */
    cc.Flags = CC_FULLOPEN | CC_RGBINIT; /* 全开 */
    cc.lpTemplateName = title; /* 标题（未用） */
    if (ChooseColorW(&cc))
    {
        /* 选择成功 */
        ui_before_change(); /* 记撤销 */
        *target = XU_ARGB(255, GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult)); /* 写回 */
        ui_schedule_render(); /* 渲染 */
    }
}

/* -----------------------------------------------------------------------------
 * 设置对话框
 * -------------------------------------------------------------------------- */
typedef struct
{
    XuSettings temp; /* 临时设置 */
    int ok; /* 是否确认 */
    HWND theme, glass, glassVal, preview, previewVal, threads, threadsVal, undo, undoVal, dir; /* 控件 */
} SettingsState;

static SettingsState g_setDlg; /* 全局状态 */
static int g_setClassReady = 0; /* 类注册标记 */

/* 更新数值标签。 */
static void xu_set_label(HWND label, int value)
{
    wchar_t b[32];
    swprintf(b, 32, L"%d", value);
    SetWindowTextW(label, b); /* 写文本 */
}

/* 设置框过程。 */
static LRESULT CALLBACK xu_settings_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
        {
            XuSettings* s = &g_setDlg.temp; /* 临时设置 */
            xu_dlg_label(hwnd, L"主题", 16, 18, 70, 22); /* 主题 */
            static const wchar_t* themes[8] = {
                L"透明浅玻璃", L"午夜深玻璃", L"简约浅玻璃", L"玫瑰晨光",
                L"森林翡翠", L"极简纯白", L"极简深空", L"蓝紫霓虹"
            }; /* 名称 */
            g_setDlg.theme = xu_dlg_combo(hwnd, 90, 16, 200, 200, 101); /* 下拉 */
            for (int i = 0; i < 8; ++i) SendMessageW(g_setDlg.theme, CB_ADDSTRING, 0, (LPARAM)themes[i]); /* 添加 */
            SendMessageW(g_setDlg.theme, CB_SETCURSEL, xu_clamp_i(s->theme, 0, 7), 0); /* 初值 */
            xu_dlg_label(hwnd, L"玻璃透明度", 16, 52, 90, 22); /* 标签 */
            g_setDlg.glass = xu_dlg_slider(hwnd, 110, 48, 220, 28, 102, 0, 100, s->glassOpacity); /* 滑块 */
            g_setDlg.glassVal = xu_dlg_label(hwnd, L"", 340, 52, 50, 22);
            xu_set_label(g_setDlg.glassVal, s->glassOpacity); /* 数值 */
            xu_dlg_label(hwnd, L"预览长边", 16, 84, 90, 22); /* 标签 */
            g_setDlg.preview = xu_dlg_slider(hwnd, 110, 80, 220, 28, 103, 400, 3200, s->previewEdge); /* 滑块 */
            g_setDlg.previewVal = xu_dlg_label(hwnd, L"", 340, 84, 60, 22);
            xu_set_label(g_setDlg.previewVal, s->previewEdge); /* 数值 */
            xu_dlg_label(hwnd, L"线程数(0自动)", 16, 116, 100, 22); /* 标签 */
            g_setDlg.threads = xu_dlg_slider(hwnd, 120, 112, 210, 28, 104, 0, 32, s->threads); /* 滑块 */
            g_setDlg.threadsVal = xu_dlg_label(hwnd, L"", 340, 116, 50, 22);
            xu_set_label(g_setDlg.threadsVal, s->threads); /* 数值 */
            xu_dlg_label(hwnd, L"撤销层数", 16, 148, 90, 22); /* 标签 */
            g_setDlg.undo = xu_dlg_slider(hwnd, 110, 144, 220, 28, 105, 5, 200, s->undoLevels); /* 滑块 */
            g_setDlg.undoVal = xu_dlg_label(hwnd, L"", 340, 148, 50, 22);
            xu_set_label(g_setDlg.undoVal, s->undoLevels); /* 数值 */
            xu_dlg_label(hwnd, L"导出目录", 16, 184, 70, 22); /* 标签 */
            g_setDlg.dir = xu_dlg_edit(hwnd, s->exportDir, 90, 182, 300, 24, 106, 0); /* 编辑框 */
            xu_dlg_button(hwnd, L"浏览…", 400, 182, 80, 24, 107); /* 浏览 */
            xu_dlg_button(hwnd, L"确定", 300, 236, 80, 30, IDOK); /* 确定 */
            xu_dlg_button(hwnd, L"取消", 400, 236, 80, 30, IDCANCEL); /* 取消 */
            return 0;
        }
    case WM_HSCROLL:
        {
            HWND bar = (HWND)lp; /* 来源 */
            int pos = (int)SendMessageW(bar, TBM_GETPOS, 0, 0); /* 位置 */
            if (bar == g_setDlg.glass)
            {
                g_setDlg.temp.glassOpacity = pos;
                xu_set_label(g_setDlg.glassVal, pos);
            } /* 玻璃 */
            else if (bar == g_setDlg.preview)
            {
                g_setDlg.temp.previewEdge = pos;
                xu_set_label(g_setDlg.previewVal, pos);
            } /* 预览 */
            else if (bar == g_setDlg.threads)
            {
                g_setDlg.temp.threads = pos;
                xu_set_label(g_setDlg.threadsVal, pos);
            } /* 线程 */
            else if (bar == g_setDlg.undo)
            {
                g_setDlg.temp.undoLevels = pos;
                xu_set_label(g_setDlg.undoVal, pos);
            } /* 撤销 */
            return 0;
        }
    case WM_COMMAND:
        if (LOWORD(wp) == 107)
        {
            /* 浏览目录 */
            BROWSEINFOW bi;
            memset(&bi, 0, sizeof(bi)); /* 清零 */
            bi.hwndOwner = hwnd;
            bi.lpszTitle = L"选择导出目录";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; /* 参数 */
            LPITEMIDLIST idl = SHBrowseForFolderW(&bi); /* 选择 */
            if (idl)
            {
                wchar_t path[XU_MAX_PATH];
                if (SHGetPathFromIDListW(idl, path)) SetWindowTextW(g_setDlg.dir, path);
                CoTaskMemFree(idl);
            } /* 写回 */
        }
        else if (LOWORD(wp) == IDOK)
        {
            /* 确定 */
            g_setDlg.temp.theme = (int)SendMessageW(g_setDlg.theme, CB_GETCURSEL, 0, 0); /* 主题 */
            GetWindowTextW(g_setDlg.dir, g_setDlg.temp.exportDir, XU_MAX_PATH); /* 目录 */
            g_setDlg.ok = 1; /* 标记 */
            DestroyWindow(hwnd); /* 关闭 */
        }
        else if (LOWORD(wp) == IDCANCEL)
        {
            /* 取消 */
            DestroyWindow(hwnd); /* 关闭 */
        }
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd); /* 关闭 */
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 打开设置对话框。 */
void ui_run_settings(HWND owner)
{
    if (!g_setClassReady)
    {
        /* 注册类 */
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.hInstance = g_app.inst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpfnWndProc = xu_settings_proc;
        wc.lpszClassName = L"XuSettingsDlg";
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        RegisterClassW(&wc);
        g_setClassReady = 1; /* 标记 */
    }
    memset(&g_setDlg, 0, sizeof(g_setDlg)); /* 清零 */
    g_setDlg.temp = g_app.settings; /* 复制设置 */
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"XuSettingsDlg", L"首选项", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               0, 0, 510, 320, owner, NULL, g_app.inst, NULL); /* 创建 */
    RECT pr;
    GetWindowRect(owner, &pr); /* 主窗口 */
    SetWindowPos(dlg, NULL, pr.left + (pr.right - pr.left - 510) / 2, pr.top + (pr.bottom - pr.top - 320) / 2, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER); /* 居中 */
    xu_modal_loop(dlg, owner); /* 模态 */
    if (!g_setDlg.ok) return; /* 取消 */
    g_app.settings = g_setDlg.temp; /* 应用 */
    xu_settings_save(&g_app.settings); /* 保存 */
    ui_apply_theme(); /* 主题 */
    if (g_app.source)
    {
        /* 重建预览 */
        if (g_app.previewSource) xu_image_unref(g_app.previewSource); /* 释放旧 */
        g_app.previewSource = xu_image_fit_preview(g_app.source, g_app.settings.previewEdge); /* 新预览 */
        ui_preview_refresh(); /* 刷新 */
    }
    ui_schedule_render(); /* 渲染 */
    ui_set_hint(L"设置已保存"); /* 提示 */
}

/* -----------------------------------------------------------------------------
 * 导出对话框
 * -------------------------------------------------------------------------- */
typedef struct
{
    wchar_t path[XU_MAX_PATH]; /* 输出路径 */
    wchar_t pattern[128]; /* 文件名模板 */
    int format; /* 0 jpg 1 png 2 bmp 3 tif */
    int quality; /* 质量 */
    int width, height; /* 目标尺寸 */
    int keepAspect; /* 保持比例 */
    int sixteen; /* 16 位 TIFF */
    int exportLut; /* 同时导出 LUT */
    int ok; /* 确认 */
    HWND pathEdit, patternEdit, fmt, qualityBar, qualityVal, widthEdit, heightEdit, keepChk, bitChk, lutChk; /* 控件 */
} ExportState;

static ExportState g_expDlg; /* 全局状态 */
static int g_expClassReady = 0; /* 类标记 */

/* 用当前格式修正扩展名。 */
static void xu_export_fix_ext(HWND hwnd)
{
    static const wchar_t* exts[4] = {L"jpg", L"png", L"bmp", L"tif"}; /* 扩展名 */
    wchar_t path[XU_MAX_PATH];
    GetWindowTextW(g_expDlg.pathEdit, path, XU_MAX_PATH); /* 路径 */
    wchar_t* dot = wcsrchr(path, L'.');
    if (dot) *dot = 0; /* 去掉旧扩展 */
    wcscat_s(path, XU_MAX_PATH, L".");
    wcscat_s(path, XU_MAX_PATH, exts[g_expDlg.format]); /* 加新扩展 */
    SetWindowTextW(g_expDlg.pathEdit, path); /* 写回 */
}

/* 更新质量标签。 */
static void xu_export_quality_label(int v)
{
    wchar_t b[32];
    swprintf(b, 32, L"%d", v);
    SetWindowTextW(g_expDlg.qualityVal, b); /* 写文本 */
}

/* 导出框过程。 */
static LRESULT CALLBACK xu_export_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
        {
            static const wchar_t* fmts[4] = {L"JPG", L"PNG", L"BMP", L"TIFF"}; /* 格式名 */
            xu_dlg_label(hwnd, L"输出文件", 16, 18, 70, 22); /* 标签 */
            g_expDlg.pathEdit = xu_dlg_edit(hwnd, g_expDlg.path, 90, 16, 340, 24, 201, 0); /* 路径 */
            xu_dlg_button(hwnd, L"浏览…", 440, 16, 80, 24, 202); /* 浏览 */
            xu_dlg_label(hwnd, L"格式", 16, 52, 70, 22); /* 标签 */
            g_expDlg.fmt = xu_dlg_combo(hwnd, 90, 50, 120, 200, 203); /* 格式 */
            for (int i = 0; i < 4; ++i) SendMessageW(g_expDlg.fmt, CB_ADDSTRING, 0, (LPARAM)fmts[i]); /* 添加 */
            SendMessageW(g_expDlg.fmt, CB_SETCURSEL, g_expDlg.format, 0); /* 初值 */
            xu_dlg_label(hwnd, L"质量", 230, 52, 40, 22); /* 标签 */
            g_expDlg.qualityBar = xu_dlg_slider(hwnd, 270, 48, 200, 28, 204, 1, 100, g_expDlg.quality); /* 质量 */
            g_expDlg.qualityVal = xu_dlg_label(hwnd, L"", 475, 52, 40, 22);
            xu_export_quality_label(g_expDlg.quality); /* 数值 */
            xu_dlg_label(hwnd, L"宽度", 16, 88, 40, 22); /* 标签 */
            g_expDlg.widthEdit = xu_dlg_edit(hwnd, L"0", 60, 86, 80, 24, 205, ES_NUMBER); /* 宽 */
            xu_dlg_label(hwnd, L"高度", 160, 88, 40, 22); /* 标签 */
            g_expDlg.heightEdit = xu_dlg_edit(hwnd, L"0", 204, 86, 80, 24, 206, ES_NUMBER); /* 高 */
            g_expDlg.keepChk = xu_dlg_check(hwnd, L"保持宽高比", 300, 86, 120, 24, 207); /* 保持比例 */
            SendMessageW(g_expDlg.keepChk, BM_SETCHECK, BST_CHECKED, 0); /* 默认勾选 */
            g_expDlg.bitChk = xu_dlg_check(hwnd, L"16 位 TIFF", 16, 120, 120, 24, 208); /* 16 位 */
            g_expDlg.lutChk = xu_dlg_check(hwnd, L"同时导出 33³ .cube LUT", 150, 120, 220, 24, 209); /* LUT */
            xu_dlg_label(hwnd, L"提示：宽度/高度为 0 表示不缩放；16 位会强制保存为 TIFF。", 16, 152, 500, 22); /* 说明 */
            xu_dlg_label(hwnd, L"文件名模板", 16, 184, 70, 22); /* 模板标签 */
            g_expDlg.patternEdit = xu_dlg_edit(hwnd, g_expDlg.pattern, 90, 182, 260, 24, 210, 0); /* 模板编辑 */
            xu_dlg_label(hwnd, L"%name% %film% %paper% %date% %time% %index%", 356, 186, 180, 20); /* 占位符说明 */
            xu_dlg_button(hwnd, L"导出", 320, 232, 90, 32, IDOK); /* 确定 */
            xu_dlg_button(hwnd, L"取消", 420, 232, 90, 32, IDCANCEL); /* 取消 */
            return 0;
        }
    case WM_HSCROLL:
        {
            if ((HWND)lp == g_expDlg.qualityBar)
            {
                g_expDlg.quality = (int)SendMessageW(g_expDlg.qualityBar, TBM_GETPOS, 0, 0);
                xu_export_quality_label(g_expDlg.quality);
            } /* 质量 */
            return 0;
        }
    case WM_COMMAND:
        if (LOWORD(wp) == 202)
        {
            /* 浏览 */
            OPENFILENAMEW ofn;
            wchar_t path[XU_MAX_PATH];
            GetWindowTextW(g_expDlg.pathEdit, path, XU_MAX_PATH); /* 当前 */
            static wchar_t filter[] = L"图片\0*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff\0所有文件\0*.*\0\0"; /* 过滤 */
            memset(&ofn, 0, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hwnd;
            ofn.lpstrFilter = filter;
            ofn.lpstrFile = path;
            ofn.nMaxFile = XU_MAX_PATH;
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
            if (GetSaveFileNameW(&ofn)) SetWindowTextW(g_expDlg.pathEdit, path); /* 写回 */
        }
        else if (HIWORD(wp) == CBN_SELCHANGE && (HWND)lp == g_expDlg.fmt)
        {
            /* 格式切换 */
            g_expDlg.format = (int)SendMessageW(g_expDlg.fmt, CB_GETCURSEL, 0, 0); /* 新格式 */
            xu_export_fix_ext(hwnd); /* 改扩展名 */
            if (g_expDlg.format == 3) SendMessageW(g_expDlg.bitChk, BM_SETCHECK, BST_CHECKED, 0); /* TIFF 默认 16 位 */
        }
        else if (LOWORD(wp) == IDOK)
        {
            /* 确认 */
            GetWindowTextW(g_expDlg.pathEdit, g_expDlg.path, XU_MAX_PATH); /* 路径 */
            GetWindowTextW(g_expDlg.patternEdit, g_expDlg.pattern, 128); /* 模板 */
            wchar_t wb[32], hb[32];
            GetWindowTextW(g_expDlg.widthEdit, wb, 32);
            GetWindowTextW(g_expDlg.heightEdit, hb, 32); /* 尺寸 */
            g_expDlg.width = _wtoi(wb);
            g_expDlg.height = _wtoi(hb); /* 转整数 */
            g_expDlg.format = (int)SendMessageW(g_expDlg.fmt, CB_GETCURSEL, 0, 0); /* 格式 */
            g_expDlg.quality = (int)SendMessageW(g_expDlg.qualityBar, TBM_GETPOS, 0, 0); /* 质量 */
            g_expDlg.keepAspect = SendMessageW(g_expDlg.keepChk, BM_GETCHECK, 0, 0) == BST_CHECKED; /* 比例 */
            g_expDlg.sixteen = SendMessageW(g_expDlg.bitChk, BM_GETCHECK, 0, 0) == BST_CHECKED; /* 16 位 */
            g_expDlg.exportLut = SendMessageW(g_expDlg.lutChk, BM_GETCHECK, 0, 0) == BST_CHECKED; /* LUT */
            if (g_expDlg.sixteen)
            {
                /* 16 位强制 TIFF */
                g_expDlg.format = 3; /* TIFF */
                SendMessageW(g_expDlg.fmt, CB_SETCURSEL, 3, 0); /* 下拉同步 */
                wchar_t path[XU_MAX_PATH];
                GetWindowTextW(g_expDlg.pathEdit, path, XU_MAX_PATH); /* 当前路径 */
                wchar_t* dot = wcsrchr(path, L'.');
                if (dot) *dot = 0; /* 去扩展 */
                wcscat_s(path, XU_MAX_PATH, L".tif");
                SetWindowTextW(g_expDlg.pathEdit, path); /* 改扩展 */
                xu_wide_copy(g_expDlg.path, XU_MAX_PATH, path); /* 同步路径 */
            }
            g_expDlg.ok = 1; /* 标记 */
            DestroyWindow(hwnd); /* 关闭 */
        }
        else if (LOWORD(wp) == IDCANCEL)
        {
            /* 取消 */
            DestroyWindow(hwnd); /* 关闭 */
        }
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd); /* 关闭 */
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 导出：对话框 → 全尺寸渲染 → 保存（含 LUT）。 */
void ui_run_export(HWND owner)
{
    if (!g_app.source)
    {
        MessageBoxW(owner, L"请先打开图片。", L"导出", MB_OK | MB_ICONINFORMATION);
        return;
    } /* 校验 */
    if (!g_expClassReady)
    {
        /* 注册类 */
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.hInstance = g_app.inst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpfnWndProc = xu_export_proc;
        wc.lpszClassName = L"XuExportDlg";
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        RegisterClassW(&wc);
        g_expClassReady = 1; /* 标记 */
    }
    memset(&g_expDlg, 0, sizeof(g_expDlg)); /* 清零 */
    xu_wide_copy(g_expDlg.pattern, 128, g_app.params.exportFileNamePattern); /* 文件名模板 */
    static const wchar_t* exts[4] = {L"jpg", L"png", L"bmp", L"tif"}; /* 扩展 */
    wchar_t dir[XU_MAX_PATH]; /* 导出目录 */
    if (g_app.settings.exportDir[0]) xu_wide_copy(dir, XU_MAX_PATH, g_app.settings.exportDir); /* 设置目录 */
    else
    {
        if (g_app.fileCount > 0) xu_path_dirname(g_app.files[g_app.index >= 0 ? g_app.index : 0], dir, XU_MAX_PATH);
        else dir[0] = 0;
    } /* 源目录 */
    if (!dir[0]) GetCurrentDirectoryW(XU_MAX_PATH, dir); /* 当前目录 */
    wchar_t base[256];
    xu_engine_build_filename(g_app.params.exportFileNamePattern,
                             g_app.fileCount > 0 ? g_app.files[g_app.index >= 0 ? g_app.index : 0] : L"image.jpg",
                             &g_app.params, g_app.index + 1, base, 256); /* 模板名 */
    g_expDlg.format = 0; /* 默认 JPG */
    if (_wcsicmp(g_app.settings.exportFormat, L"png") == 0) g_expDlg.format = 1; /* PNG */
    else if (_wcsicmp(g_app.settings.exportFormat, L"bmp") == 0) g_expDlg.format = 2; /* BMP */
    else if (_wcsicmp(g_app.settings.exportFormat, L"tif") == 0 || _wcsicmp(g_app.settings.exportFormat, L"tiff") == 0)
        g_expDlg.format = 3; /* TIFF */
    swprintf(g_expDlg.path, XU_MAX_PATH, L"%s\\%s.%s", dir, base, exts[g_expDlg.format]); /* 完整路径 */
    g_expDlg.quality = xu_clamp_i(g_app.settings.exportQuality, 1, 100); /* 质量 */
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"XuExportDlg", L"导出图片", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               0, 0, 550, 314, owner, NULL, g_app.inst, NULL); /* 创建 */
    RECT pr;
    GetWindowRect(owner, &pr); /* 主窗口 */
    SetWindowPos(dlg, NULL, pr.left + (pr.right - pr.left - 550) / 2, pr.top + (pr.bottom - pr.top - 314) / 2, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER); /* 居中 */
    xu_modal_loop(dlg, owner); /* 模态 */
    if (!g_expDlg.ok) return; /* 取消 */
    xu_wide_copy(g_app.params.exportFileNamePattern, 128, g_expDlg.pattern); /* 保存模板 */
    if (!g_expDlg.path[0])
    {
        MessageBoxW(owner, L"输出路径为空。", L"导出", MB_OK | MB_ICONWARNING);
        return;
    } /* 校验 */
    XuParams snapshot = g_app.params; /* 参数快照 */
    if (g_expDlg.width > 0 || g_expDlg.height > 0)
    {
        /* 尺寸覆盖 */
        snapshot.resizeEnabled = TRUE;
        snapshot.resizeWidth = g_expDlg.width;
        snapshot.resizeHeight = g_expDlg.height;
        snapshot.resizeKeepAspect = g_expDlg.keepAspect; /* 写入 */
    }
    snapshot.exportQuality = g_expDlg.quality; /* 质量 */
    SetCursor(LoadCursor(NULL, IDC_WAIT)); /* 等待光标 */
    ui_set_hint(L"正在全尺寸渲染…"); /* 提示 */
    XuRenderResult res;
    XuImage* full = xu_engine_render(g_app.source, &snapshot, 0, &res); /* 全尺寸渲染 */
    if (!full)
    {
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        MessageBoxW(owner, L"渲染失败（内存不足？）。", L"导出", MB_OK | MB_ICONERROR);
        return;
    } /* 失败 */
    int sixteen = g_expDlg.sixteen || g_expDlg.format == 3; /* 16 位 */
    wchar_t err[512];
    int ok = xu_engine_save_image(full, g_expDlg.path, g_expDlg.quality, sixteen, err, 512); /* 保存 */
    xu_image_unref(full); /* 释放 */
    SetCursor(LoadCursor(NULL, IDC_ARROW)); /* 恢复光标 */
    if (!ok)
    {
        wchar_t m[600];
        swprintf(m, 600, L"导出失败：%s", err);
        MessageBoxW(owner, m, L"导出", MB_OK | MB_ICONERROR);
        return;
    } /* 失败 */
    xu_wide_copy(g_app.settings.exportDir, XU_MAX_PATH, g_expDlg.path); /* 先存完整路径 */
    wchar_t d2[XU_MAX_PATH];
    xu_path_dirname(g_app.settings.exportDir, d2, XU_MAX_PATH);
    xu_wide_copy(g_app.settings.exportDir, XU_MAX_PATH, d2); /* 取目录 */
    xu_wide_copy(g_app.settings.exportFormat, 16, exts[g_expDlg.format]); /* 记住格式 */
    g_app.settings.exportQuality = g_expDlg.quality; /* 记住质量 */
    xu_settings_save(&g_app.settings); /* 保存设置 */
    if (g_expDlg.exportLut)
    {
        /* 导出 LUT */
        wchar_t cube[XU_MAX_PATH];
        xu_wide_copy(cube, XU_MAX_PATH, g_expDlg.path); /* 复制路径 */
        wchar_t* dot = wcsrchr(cube, L'.');
        if (dot) *dot = 0; /* 去扩展 */
        wcscat_s(cube, XU_MAX_PATH, L".cube"); /* 加 .cube */
        wchar_t lerr[256];
        int lok = xu_engine_export_cube(&snapshot, cube, 33, lerr, 256); /* 烘焙 */
        if (!lok)
        {
            wchar_t m[512];
            swprintf(m, 512, L"LUT 导出失败：%s", lerr);
            MessageBoxW(owner, m, L"导出", MB_OK | MB_ICONWARNING);
        } /* 提示 */
        else
        {
            wchar_t m[XU_MAX_PATH + 64];
            swprintf(m, XU_MAX_PATH + 64, L"导出完成：\n%s\nLUT：\n%s", g_expDlg.path, cube);
            MessageBoxW(owner, m, L"导出", MB_OK | MB_ICONINFORMATION);
        } /* 成功 */
    }
    else
    {
        wchar_t m[XU_MAX_PATH + 32];
        swprintf(m, XU_MAX_PATH + 32, L"导出完成：\n%s", g_expDlg.path);
        MessageBoxW(owner, m, L"导出", MB_OK | MB_ICONINFORMATION); /* 成功 */
    }
    ui_set_hint(L"导出完成"); /* 提示 */
}

/* -----------------------------------------------------------------------------
 * 批处理对话框
 * -------------------------------------------------------------------------- */
typedef struct
{
    wchar_t files[XU_MAX_FILES][XU_MAX_PATH]; /* 文件列表 */
    int count; /* 文件数 */
    wchar_t outDir[XU_MAX_PATH]; /* 输出目录 */
    int format; /* 格式 */
    int quality; /* 质量 */
    int sixteen; /* 16 位 */
    int presetIndex; /* 0 当前设置，>0 预设 */
    XuPreset presets[XU_MAX_PRESETS]; /* 预设快照 */
    int presetCount; /* 预设数量 */
    HWND list, preset, dir, fmt, qualityBar, qualityVal, bitChk, progress, log; /* 控件 */
    int running; /* 是否处理中 */
} BatchState;

static BatchState g_batch; /* 全局状态 */
static int g_batchClassReady = 0; /* 类标记 */

/* 判断是否图片扩展名。 */
static int xu_batch_is_image(const wchar_t* path)
{
    const wchar_t* dot = wcsrchr(path, L'.');
    if (!dot) return 0; /* 无扩展 */
    static const wchar_t* exts[] = {
        L".jpg", L".jpeg", L".png", L".bmp", L".tif", L".tiff", L".gif", L".ico", L".webp"
    }; /* 常见 */
    for (size_t i = 0; i < _countof(exts); ++i) if (_wcsicmp(dot, exts[i]) == 0) return 1; /* 命中 */
    return 0; /* 非图片 */
}

/* 往批处理列表添加文件。 */
static void xu_batch_add_file(const wchar_t* path)
{
    if (g_batch.count >= XU_MAX_FILES) return; /* 满 */
    for (int i = 0; i < g_batch.count; ++i) if (_wcsicmp(g_batch.files[i], path) == 0) return; /* 去重 */
    xu_wide_copy(g_batch.files[g_batch.count], XU_MAX_PATH, path); /* 复制 */
    wchar_t name[XU_MAX_PATH];
    xu_path_basename(path, name, XU_MAX_PATH); /* 文件名 */
    SendMessageW(g_batch.list, LB_ADDSTRING, 0, (LPARAM)name); /* 加入列表 */
    ++g_batch.count; /* 计数 */
}

/* 往批处理日志追加一行。 */
static void xu_batch_log(const wchar_t* text)
{
    int len = GetWindowTextLengthW(g_batch.log); /* 当前长度 */
    SendMessageW(g_batch.log, EM_SETSEL, len, len); /* 移到末尾 */
    SendMessageW(g_batch.log, EM_REPLACESEL, FALSE, (LPARAM)text); /* 追加 */
    SendMessageW(g_batch.log, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n"); /* 换行 */
    SendMessageW(g_batch.log, EM_SCROLLCARET, 0, 0); /* 滚到底 */
}

/* 处理一条待办消息，保持界面响应。 */
static void xu_batch_pump(void)
{
    MSG msg; /* 消息 */
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
    {
        /* 取出 */
        if (msg.message == WM_QUIT)
        {
            PostQuitMessage((int)msg.wParam);
            return;
        } /* 退出 */
        TranslateMessage(&msg);
        DispatchMessageW(&msg); /* 分发 */
    }
}

/* 生成不冲突的输出路径。 */
static void xu_batch_unique_path(const wchar_t* dir, const wchar_t* base, const wchar_t* ext, wchar_t* out, size_t cap)
{
    swprintf(out, cap, L"%s\\%s.%s", dir, base, ext); /* 首选 */
    if (!xu_file_exists(out)) return; /* 不冲突 */
    for (int i = 1; i < 1000; ++i)
    {
        /* 依次尝试 */
        swprintf(out, cap, L"%s\\%s_%d.%s", dir, base, i, ext); /* 加序号 */
        if (!xu_file_exists(out)) return; /* 找到空位 */
    }
}

/* 开始批处理。 */
static void xu_batch_start(HWND hwnd)
{
    if (g_batch.running || g_batch.count <= 0) return; /* 校验 */
    GetWindowTextW(g_batch.dir, g_batch.outDir, XU_MAX_PATH); /* 输出目录 */
    g_batch.format = (int)SendMessageW(g_batch.fmt, CB_GETCURSEL, 0, 0); /* 格式 */
    g_batch.quality = (int)SendMessageW(g_batch.qualityBar, TBM_GETPOS, 0, 0); /* 质量 */
    g_batch.sixteen = SendMessageW(g_batch.bitChk, BM_GETCHECK, 0, 0) == BST_CHECKED; /* 16 位 */
    if (g_batch.sixteen) g_batch.format = 3; /* 16 位强制 TIFF */
    g_batch.presetIndex = (int)SendMessageW(g_batch.preset, CB_GETCURSEL, 0, 0); /* 预设 */
    static const wchar_t* exts[4] = {L"jpg", L"png", L"bmp", L"tif"}; /* 扩展 */
    g_batch.running = 1; /* 标记 */
    SendMessageW(g_batch.progress, PBM_SETRANGE32, 0, g_batch.count); /* 范围 */
    SendMessageW(g_batch.progress, PBM_SETPOS, 0, 0); /* 归零 */
    wchar_t header[256];
    swprintf(header, 256, L"开始批处理：%d 张，格式 %s，质量 %d", g_batch.count, exts[g_batch.format], g_batch.quality);
    xu_batch_log(header); /* 日志 */
    for (int i = 0; i < g_batch.count; ++i)
    {
        /* 逐张 */
        xu_batch_pump(); /* 保持响应 */
        wchar_t msg[600];
        swprintf(msg, 600, L"[%d/%d] %s", i + 1, g_batch.count, g_batch.files[i]);
        xu_batch_log(msg); /* 日志 */
        XuImage* src = xu_image_from_file(g_batch.files[i], NULL, 0); /* 读取 */
        if (!src)
        {
            xu_batch_log(L"  → 读取失败，跳过");
            continue;
        } /* 失败 */
        XuParams params = g_app.params; /* 当前参数 */
        if (g_batch.presetIndex > 0 && g_batch.presetIndex <= g_batch.presetCount) params = g_batch.presets[g_batch.
            presetIndex - 1].params; /* 套预设 */
        XuRenderResult res;
        XuImage* out = xu_engine_render(src, &params, 0, &res); /* 全尺寸渲染 */
        xu_image_unref(src); /* 释放源 */
        if (!out)
        {
            xu_batch_log(L"  → 渲染失败，跳过");
            continue;
        } /* 失败 */
        wchar_t base[256];
        xu_engine_build_filename(params.exportFileNamePattern, g_batch.files[i], &params, i + 1, base, 256); /* 文件名 */
        wchar_t dir[XU_MAX_PATH]; /* 输出目录 */
        if (g_batch.outDir[0]) xu_wide_copy(dir, XU_MAX_PATH, g_batch.outDir); /* 用户目录 */
        else xu_path_dirname(g_batch.files[i], dir, XU_MAX_PATH); /* 源目录 */
        wchar_t path[XU_MAX_PATH];
        xu_batch_unique_path(dir, base, exts[g_batch.format], path, XU_MAX_PATH); /* 完整路径 */
        wchar_t err[512];
        int ok = xu_engine_save_image(out, path, g_batch.quality, g_batch.sixteen || g_batch.format == 3, err, 512);
        /* 保存 */
        xu_image_unref(out); /* 释放 */
        if (ok)
        {
            wchar_t m[XU_MAX_PATH + 16];
            swprintf(m, XU_MAX_PATH + 16, L"  → %s", path);
            xu_batch_log(m);
        } /* 成功日志 */
        else
        {
            wchar_t m[600];
            swprintf(m, 600, L"  → 保存失败：%s", err);
            xu_batch_log(m);
        } /* 失败日志 */
        SendMessageW(g_batch.progress, PBM_SETPOS, i + 1, 0); /* 进度 */
    }
    g_batch.running = 0; /* 结束 */
    xu_batch_log(L"批处理完成。"); /* 完成 */
    MessageBoxW(hwnd, L"批处理已完成，详情见日志。", L"批处理", MB_OK | MB_ICONINFORMATION); /* 提示 */
}

/* 批处理框过程。 */
static LRESULT CALLBACK xu_batch_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
        {
            g_batch.list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                           WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT,
                                           16, 16, 460, 150, hwnd, (HMENU)301, g_app.inst, NULL); /* 文件列表 */
            xu_dlg_font(g_batch.list); /* 字体 */
            xu_dlg_button(hwnd, L"添加文件…", 490, 16, 120, 26, 302); /* 添加文件 */
            xu_dlg_button(hwnd, L"添加文件夹…", 490, 50, 120, 26, 303); /* 添加文件夹 */
            xu_dlg_button(hwnd, L"清空列表", 490, 84, 120, 26, 304); /* 清空 */
            xu_dlg_label(hwnd, L"预设", 16, 180, 50, 22); /* 预设 */
            g_batch.preset = xu_dlg_combo(hwnd, 70, 178, 220, 200, 305); /* 预设下拉 */
            SendMessageW(g_batch.preset, CB_ADDSTRING, 0, (LPARAM)L"（当前设置）"); /* 当前 */
            g_batch.presetCount = xu_presets_all(g_batch.presets, XU_MAX_PRESETS); /* 取预设 */
            for (int i = 0; i < g_batch.presetCount; ++i) SendMessageW(g_batch.preset, CB_ADDSTRING, 0,
                                                                       (LPARAM)g_batch.presets[i].name); /* 添加 */
            SendMessageW(g_batch.preset, CB_SETCURSEL, 0, 0); /* 默认 */
            xu_dlg_label(hwnd, L"输出目录", 310, 180, 70, 22); /* 标签 */
            g_batch.dir = xu_dlg_edit(hwnd, g_batch.outDir, 380, 178, 170, 24, 306, 0); /* 目录 */
            xu_dlg_button(hwnd, L"浏览…", 556, 178, 70, 24, 307); /* 浏览 */
            xu_dlg_label(hwnd, L"格式", 16, 214, 50, 22); /* 格式 */
            g_batch.fmt = xu_dlg_combo(hwnd, 70, 212, 110, 200, 308); /* 格式下拉 */
            static const wchar_t* fmts[4] = {L"JPG", L"PNG", L"BMP", L"TIFF"}; /* 名称 */
            for (int i = 0; i < 4; ++i) SendMessageW(g_batch.fmt, CB_ADDSTRING, 0, (LPARAM)fmts[i]); /* 添加 */
            SendMessageW(g_batch.fmt, CB_SETCURSEL, g_batch.format, 0); /* 初值 */
            xu_dlg_label(hwnd, L"质量", 200, 214, 40, 22); /* 质量 */
            g_batch.qualityBar = xu_dlg_slider(hwnd, 244, 210, 180, 28, 309, 1, 100, g_batch.quality); /* 质量滑块 */
            g_batch.qualityVal = xu_dlg_label(hwnd, L"", 430, 214, 40, 22); /* 数值 */
            {
                wchar_t qb[32];
                swprintf(qb, 32, L"%d", g_batch.quality);
                SetWindowTextW(g_batch.qualityVal, qb);
            } /* 写数值 */
            g_batch.bitChk = xu_dlg_check(hwnd, L"16 位 TIFF", 490, 212, 120, 24, 310); /* 16 位 */
            g_batch.progress = CreateWindowExW(0, PROGRESS_CLASSW, L"", WS_CHILD | WS_VISIBLE, 16, 252, 610, 18, hwnd,
                                               (HMENU)311, g_app.inst, NULL); /* 进度条 */
            g_batch.log = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                          WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | WS_VSCROLL |
                                          ES_AUTOVSCROLL,
                                          16, 282, 610, 170, hwnd, (HMENU)312, g_app.inst, NULL); /* 日志 */
            xu_dlg_font(g_batch.log); /* 字体 */
            xu_dlg_button(hwnd, L"开始批处理", 400, 464, 110, 32, 313); /* 开始 */
            xu_dlg_button(hwnd, L"关闭", 520, 464, 100, 32, IDCANCEL); /* 关闭 */
            return 0;
        }
    case WM_HSCROLL:
        {
            if ((HWND)lp == g_batch.qualityBar)
            {
                g_batch.quality = (int)SendMessageW(g_batch.qualityBar, TBM_GETPOS, 0, 0);
                wchar_t b[32];
                swprintf(b, 32, L"%d", g_batch.quality);
                SetWindowTextW(g_batch.qualityVal, b);
            } /* 质量 */
            return 0;
        }
    case WM_COMMAND:
        if (LOWORD(wp) == 302)
        {
            /* 添加文件 */
            OPENFILENAMEW ofn;
            static wchar_t buf[32768];
            buf[0] = 0; /* 多选缓冲 */
            static wchar_t filter[] = L"图片\0*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif;*.ico;*.webp\0所有文件\0*.*\0\0";
            /* 过滤 */
            memset(&ofn, 0, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hwnd;
            ofn.lpstrFilter = filter;
            ofn.lpstrFile = buf;
            ofn.nMaxFile = 32768;
            ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            if (GetOpenFileNameW(&ofn))
            {
                /* 选择成功 */
                wchar_t* p = buf;
                wchar_t dir[XU_MAX_PATH];
                xu_wide_copy(dir, XU_MAX_PATH, p);
                p += wcslen(p) + 1; /* 目录 */
                if (*p == 0) xu_batch_add_file(dir); /* 单选 */
                else while (*p)
                {
                    wchar_t full[XU_MAX_PATH];
                    swprintf(full, XU_MAX_PATH, L"%s\\%s", dir, p);
                    xu_batch_add_file(full);
                    p += wcslen(p) + 1;
                } /* 多选 */
            }
        }
        else if (LOWORD(wp) == 303)
        {
            /* 添加文件夹 */
            BROWSEINFOW bi;
            memset(&bi, 0, sizeof(bi));
            bi.hwndOwner = hwnd;
            bi.lpszTitle = L"选择图片文件夹";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; /* 参数 */
            LPITEMIDLIST idl = SHBrowseForFolderW(&bi); /* 选择 */
            if (idl)
            {
                wchar_t dir[XU_MAX_PATH];
                if (SHGetPathFromIDListW(idl, dir))
                {
                    wchar_t pat[XU_MAX_PATH];
                    swprintf(pat, XU_MAX_PATH, L"%s\\*.*", dir);
                    WIN32_FIND_DATAW fd;
                    HANDLE h = FindFirstFileW(pat, &fd);
                    if (h != INVALID_HANDLE_VALUE)
                    {
                        do
                        {
                            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && xu_batch_is_image(fd.cFileName))
                            {
                                wchar_t full[XU_MAX_PATH];
                                swprintf(full, XU_MAX_PATH, L"%s\\%s", dir, fd.cFileName);
                                xu_batch_add_file(full);
                            }
                        }
                        while (FindNextFileW(h, &fd));
                        FindClose(h);
                    }
                }
                CoTaskMemFree(idl);
            } /* 枚举 */
        }
        else if (LOWORD(wp) == 304)
        {
            /* 清空 */
            SendMessageW(g_batch.list, LB_RESETCONTENT, 0, 0);
            g_batch.count = 0; /* 清空 */
        }
        else if (LOWORD(wp) == 307)
        {
            /* 浏览目录 */
            BROWSEINFOW bi;
            memset(&bi, 0, sizeof(bi));
            bi.hwndOwner = hwnd;
            bi.lpszTitle = L"选择输出目录";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            LPITEMIDLIST idl = SHBrowseForFolderW(&bi);
            if (idl)
            {
                wchar_t path[XU_MAX_PATH];
                if (SHGetPathFromIDListW(idl, path)) SetWindowTextW(g_batch.dir, path);
                CoTaskMemFree(idl);
            } /* 写回 */
        }
        else if (LOWORD(wp) == 313)
        {
            /* 开始 */
            xu_batch_start(hwnd); /* 处理 */
        }
        else if (LOWORD(wp) == IDCANCEL)
        {
            /* 关闭 */
            if (!g_batch.running) DestroyWindow(hwnd); /* 非运行中才允许关闭 */
        }
        return 0;
    case WM_CLOSE:
        if (!g_batch.running) DestroyWindow(hwnd); /* 运行中拒绝关闭 */
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 打开批处理对话框。 */
void ui_run_batch(HWND owner)
{
    if (!g_batchClassReady)
    {
        /* 注册类 */
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.hInstance = g_app.inst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpfnWndProc = xu_batch_proc;
        wc.lpszClassName = L"XuBatchDlg";
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        RegisterClassW(&wc);
        g_batchClassReady = 1; /* 标记 */
    }
    memset(&g_batch, 0, sizeof(g_batch)); /* 清零 */
    g_batch.format = 0; /* 默认 JPG */
    g_batch.quality = 95; /* 默认质量 */
    if (g_app.settings.exportDir[0]) xu_wide_copy(g_batch.outDir, XU_MAX_PATH, g_app.settings.exportDir); /* 默认目录 */
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"XuBatchDlg", L"批处理", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               0, 0, 660, 550, owner, NULL, g_app.inst, NULL); /* 创建 */
    RECT pr;
    GetWindowRect(owner, &pr); /* 主窗口 */
    SetWindowPos(dlg, NULL, pr.left + (pr.right - pr.left - 660) / 2, pr.top + (pr.bottom - pr.top - 550) / 2, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER); /* 居中 */
    xu_modal_loop(dlg, owner); /* 模态 */
    if (g_batch.outDir[0])
    {
        xu_wide_copy(g_app.settings.exportDir, XU_MAX_PATH, g_batch.outDir);
        xu_settings_save(&g_app.settings);
    } /* 记住目录 */
}

/* -----------------------------------------------------------------------------
 * 关于与快捷键
 * -------------------------------------------------------------------------- */
void ui_about(HWND owner)
{
    MessageBoxW(owner,
                L"光影工坊 XuVision Studio\n纯 C / Win32 / GDI+ 版\n\n"
                L"作者：徐某\n"
                L"参数化、非破坏性图像处理器：15 款胶片 + 7 款相纸、完整明暗/颜色/细节/特效/几何/视觉参数、"
                L"单调三次曲线、直方图、撤销重做、预设、批处理、33³ LUT 与 16 位 TIFF。\n\n"
                L"所有像素算法手写，不依赖 OpenCV / ImageMagick。",
                L"关于 光影工坊", MB_OK | MB_ICONINFORMATION); /* 关于信息 */
}

void ui_shortcuts(HWND owner)
{
    MessageBoxW(owner, XU_SHORTCUT_TEXT, L"快捷键", MB_OK | MB_ICONINFORMATION); /* 快捷键 */
}