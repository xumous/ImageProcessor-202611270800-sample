/* =============================================================================
 * xu_ui.c —— 主窗口、10 个参数页签、工具栏、命令、渲染调度、文件操作
 * 作者：徐某
 * 界面结构严格按规格：菜单 + 工具栏 + 左侧 10 页签 + 中央预览/胶片条
 * + 右侧直方图/曲线/信息 + 底部状态栏。所有控件回调最终只做一件事：
 * 改 g_app.params，然后 ui_param_changed()。撤销、渲染、信息刷新都从这里出发。
 * ========================================================================== */
#include "xu_ui_internal.h"

/* 全局单例。 */
XuApp g_app;

/* 8 套主题颜色：与参考实现的配色一一对应。 */
const COLORREF XU_THEME_BACK[8] = {
    RGB(238, 244, 250), RGB(20, 26, 36), RGB(244, 247, 251), RGB(252, 244, 247),
    RGB(18, 30, 26), RGB(250, 250, 252), RGB(24, 26, 30), RGB(22, 18, 34)
};
const COLORREF XU_THEME_PANEL[8] = {
    RGB(255, 255, 255), RGB(28, 34, 46), RGB(255, 255, 255), RGB(255, 250, 252),
    RGB(24, 40, 34), RGB(255, 255, 255), RGB(32, 34, 40), RGB(30, 24, 48)
};
const COLORREF XU_THEME_TEXT[8] = {
    RGB(32, 44, 60), RGB(232, 240, 250), RGB(33, 45, 58), RGB(52, 34, 40),
    RGB(232, 248, 240), RGB(32, 36, 42), RGB(230, 234, 240), RGB(225, 220, 255)
};
const COLORREF XU_THEME_ACCENT[8] = {
    RGB(60, 140, 240), RGB(90, 180, 255), RGB(70, 150, 230), RGB(230, 110, 160),
    RGB(60, 200, 150), RGB(40, 120, 220), RGB(120, 160, 255), RGB(170, 120, 255)
};

/* 渲染线程产出的临时结果。 */
static XuImage* g_workerResult = NULL; /* 结果图 */
static double g_workerMs = 0.0; /* 耗时 */
static XuRect g_workerFace; /* 人脸 */
static int g_workerGen = 0; /* 代号 */
static double g_lastRenderMs = 0.0; /* 最近一次显示耗时 */

/* 页面上的两个列表与信息标签。 */
static HWND g_recentList = NULL; /* 最近文件列表 */
static HWND g_presetList = NULL; /* 预设列表 */
static HWND g_importInfo = NULL; /* 导入页信息 */

/* 菜单里“最近文件”子菜单固定位置。 */
static HMENU g_fileMenu = NULL; /* 文件菜单 */
static int g_recentPos = 8; /* 最近文件位置（构建时记录） */

/* 控制 ID 基数：页面控件从 3000 开始。 */
static int g_nextId = 3000;

/* -----------------------------------------------------------------------------
 * 小工具
 * -------------------------------------------------------------------------- */

/* 设置控件字体。 */
static void ui_font(HWND h)
{
    if (h && g_app.font) SendMessageW(h, WM_SETFONT, (WPARAM)g_app.font, TRUE); /* 字体 */
}

/* 按 hwnd 找页面下标。 */
static int ui_page_index(HWND page)
{
    for (int i = 0; i < 10; ++i) if (g_app.pages[i] == page) return i; /* 命中 */
    return -1; /* 未找到 */
}

/* 更新页面滚动条。 */
static void ui_page_update_scroll(HWND page)
{
    int idx = ui_page_index(page);
    if (idx < 0) return; /* 页面 */
    RECT rc;
    GetClientRect(page, &rc); /* 客户区 */
    int pageH = rc.bottom - rc.top; /* 高度 */
    int maxScroll = g_app.pageInfo[idx].contentH - pageH;
    if (maxScroll < 0) maxScroll = 0; /* 最大滚动 */
    SCROLLINFO si;
    memset(&si, 0, sizeof(si));
    si.cbSize = sizeof(si); /* 清零 */
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS; /* 字段 */
    si.nMin = 0;
    si.nMax = g_app.pageInfo[idx].contentH;
    si.nPage = pageH; /* 范围 */
    si.nPos = g_app.pageInfo[idx].scrollY; /* 位置 */
    SetScrollInfo(page, SB_VERT, &si, TRUE); /* 设置 */
}

/* 页面滚动。 */
static void ui_page_scroll(HWND page, int code)
{
    int idx = ui_page_index(page);
    if (idx < 0) return; /* 页面 */
    RECT rc;
    GetClientRect(page, &rc); /* 客户区 */
    int pageH = rc.bottom - rc.top; /* 高度 */
    int maxScroll = g_app.pageInfo[idx].contentH - pageH;
    if (maxScroll < 0) maxScroll = 0; /* 最大 */
    int old = g_app.pageInfo[idx].scrollY; /* 旧位置 */
    int step = 40; /* 步长 */
    switch (code)
    {
    case SB_LINEUP: old -= step;
        break; /* 上 */
    case SB_LINEDOWN: old += step;
        break; /* 下 */
    case SB_PAGEUP: old -= pageH;
        break; /* 上页 */
    case SB_PAGEDOWN: old += pageH;
        break; /* 下页 */
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        {
            SCROLLINFO si;
            memset(&si, 0, sizeof(si));
            si.cbSize = sizeof(si);
            si.fMask = SIF_TRACKPOS;
            GetScrollInfo(page, SB_VERT, &si);
            old = si.nTrackPos;
        }
        break; /* 拖动 */
    case SB_TOP: old = 0;
        break; /* 顶 */
    case SB_BOTTOM: old = maxScroll;
        break; /* 底 */
    default: return; /* 其它忽略 */
    }
    old = xu_clamp_i(old, 0, maxScroll); /* 钳制 */
    if (old == g_app.pageInfo[idx].scrollY) return; /* 没变化 */
    int delta = old - g_app.pageInfo[idx].scrollY; /* 差值 */
    g_app.pageInfo[idx].scrollY = old; /* 更新 */
    ScrollWindowEx(page, 0, -delta, NULL, NULL, NULL, NULL, SW_INVALIDATE | SW_ERASE); /* 滚动子控件 */
    ui_page_update_scroll(page); /* 更新滚动条 */
    UpdateWindow(page); /* 立即重绘 */
}

/* 应用主题。 */
void ui_apply_theme(void)
{
    int t = xu_clamp_i(g_app.settings.theme, 0, 7); /* 主题索引 */
    g_app.colorBack = XU_THEME_BACK[t]; /* 背景 */
    g_app.colorPanel = XU_THEME_PANEL[t]; /* 面板 */
    g_app.colorText = XU_THEME_TEXT[t]; /* 文字 */
    g_app.colorAccent = XU_THEME_ACCENT[t]; /* 强调 */
    if (g_app.brushBack) DeleteObject(g_app.brushBack); /* 删除旧刷 */
    if (g_app.brushPanel) DeleteObject(g_app.brushPanel);
    if (g_app.brushInput) DeleteObject(g_app.brushInput);
    g_app.brushBack = CreateSolidBrush(g_app.colorBack); /* 新背景刷 */
    g_app.brushPanel = CreateSolidBrush(g_app.colorPanel); /* 新面板刷 */
    COLORREF input = RGB((GetRValue(g_app.colorPanel) + 255) / 2 > 245 ? 245 : (GetRValue(g_app.colorPanel) + 255) / 2,
                         (GetGValue(g_app.colorPanel) + 255) / 2 > 245 ? 245 : (GetGValue(g_app.colorPanel) + 255) / 2,
                         (GetBValue(g_app.colorPanel) + 255) / 2 > 245
                             ? 245
                             : (GetBValue(g_app.colorPanel) + 255) / 2); /* 输入框颜色 */
    if (t == 1 || t == 4 || t == 6 || t == 7) input = RGB(40, 46, 58); /* 深色主题输入框 */
    g_app.brushInput = CreateSolidBrush(input); /* 输入框刷 */
    int dark = (t == 1 || t == 4 || t == 6 || t == 7); /* 深色标题栏 */
    BOOL v = dark ? TRUE : FALSE; /* DWM 值 */
    DwmSetWindowAttribute(g_app.hwnd, 20, &v, sizeof(v)); /* 调用 DWM（失败也无妨） */
    if (g_app.status) SendMessageW(g_app.status, SB_SETBKCOLOR, 0, (LPARAM)g_app.colorPanel); /* 状态栏背景 */
    if (g_app.tab) InvalidateRect(g_app.tab, NULL, TRUE); /* 页签条 */
    if (g_app.toolbar) InvalidateRect(g_app.toolbar, NULL, TRUE); /* 工具栏 */
    for (int i = 0; i < 10; ++i) if (g_app.pages[i]) InvalidateRect(g_app.pages[i], NULL, TRUE); /* 页面 */
    ui_preview_invalidate();
    ui_histogram_invalidate();
    ui_curve_invalidate();
    ui_filmstrip_invalidate(); /* 自绘控件 */
    if (g_app.info) InvalidateRect(g_app.info, NULL, TRUE); /* 信息 */
}

/* 更新状态栏。 */
void ui_update_status(const wchar_t* hint)
{
    if (!g_app.status) return; /* 未创建 */
    wchar_t part0[256];
    xu_wide_copy(part0, 256, hint ? hint : L"就绪"); /* 提示 */
    SendMessageW(g_app.status, SB_SETTEXTW, 0, (LPARAM)part0); /* 第 0 段 */
    wchar_t dims[128] = L"未打开图片"; /* 尺寸 */
    if (g_app.source) swprintf(dims, 128, L"尺寸 %d × %d", g_app.source->w, g_app.source->h); /* 有图 */
    SendMessageW(g_app.status, SB_SETTEXTW, 1, (LPARAM)dims); /* 第 1 段 */
    wchar_t zoom[64];
    swprintf(zoom, 64, L"缩放 %s", g_app.zoomMode == 0 ? L"适应" : L"自定义"); /* 缩放 */
    SendMessageW(g_app.status, SB_SETTEXTW, 2, (LPARAM)zoom); /* 第 2 段 */
    wchar_t ms[64];
    swprintf(ms, 64, L"渲染 %.0f ms", g_lastRenderMs); /* 耗时 */
    SendMessageW(g_app.status, SB_SETTEXTW, 3, (LPARAM)ms); /* 第 3 段 */
    SendMessageW(g_app.status, SB_SETTEXTW, 4, (LPARAM)L"线程 2（界面 + 渲染）"); /* 第 4 段 */
}

/* 便捷：只改提示文字。 */
void ui_set_hint(const wchar_t* text)
{
    ui_update_status(text); /* 走统一入口 */
}

/* 更新右侧信息。 */
void ui_update_info(void)
{
    if (!g_app.info) return; /* 未创建 */
    if (!g_app.source)
    {
        SetWindowTextW(g_app.info, L"未打开图片");
        return;
    } /* 空 */
    wchar_t name[XU_MAX_PATH] = L"clipboard.png"; /* 文件名 */
    if (g_app.index >= 0 && g_app.index < g_app.fileCount)
        xu_path_basename(g_app.files[g_app.index], name, XU_MAX_PATH); /* 取文件名 */
    XuPixel avg = g_app.result ? xu_ops_average_color(g_app.result) : xu_image_avg_color(g_app.previewSource); /* 平均色 */
    const XuFilmProfile* film = xu_film_find(g_app.params.filmStock); /* 胶片 */
    const XuPrintProfile* paper = xu_print_find(g_app.params.printStock); /* 相纸 */
    wchar_t faceText[128] = L"未检测"; /* 人脸 */
    if (!g_app.face.empty) swprintf(faceText, 128, L"%d,%d %d×%d", g_app.face.x, g_app.face.y, g_app.face.w,
                                    g_app.face.h); /* 有人脸 */
    wchar_t text[1024]; /* 信息 */
    swprintf(text, 1024,
             L"文件：%s\n尺寸：%d × %d\n预览：%d × %d\n平均色：R%d G%d B%d\n胶片：%s\n相纸：%s\n人脸：%s\n索引：%d / %d",
             name, g_app.source->w, g_app.source->h,
             g_app.previewSource ? g_app.previewSource->w : 0, g_app.previewSource ? g_app.previewSource->h : 0,
             XU_R(avg), XU_G(avg), XU_B(avg),
             film ? film->nameZh : L"无", paper ? paper->nameZh : L"无", faceText,
             g_app.index + 1, g_app.fileCount); /* 拼文本 */
    SetWindowTextW(g_app.info, text); /* 显示 */
    if (g_importInfo)
    {
        /* 导入页信息 */
        wchar_t t2[512];
        swprintf(t2, 512, L"文件：%s\n尺寸：%d × %d\n索引：%d / %d\n格式：ARGB32",
                 name, g_app.source->w, g_app.source->h, g_app.index + 1, g_app.fileCount); /* 简化 */
        SetWindowTextW(g_importInfo, t2); /* 显示 */
    }
}

/* -----------------------------------------------------------------------------
 * 控件创建辅助
 * -------------------------------------------------------------------------- */

/* 页内标题。 */
static void ui_header(HWND page, int* y, const wchar_t* text)
{
    *y += 6; /* 上间距 */
    HWND h = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT, 6, *y, 318, 24, page, NULL,
                             g_app.inst, NULL); /* 创建 */
    if (h && g_app.fontBold) SendMessageW(h, WM_SETFONT, (WPARAM)g_app.fontBold, TRUE); /* 粗体 */
    *y += 28; /* 下移 */
}

/* 页内滑块底层：同时支持 double 与 int 目标。 */
static void ui_add_slider(HWND page, int* y, const wchar_t* label, double* dtarget, int* itarget, double min,
                          double max, double step, int dec)
{
    HWND lab = CreateWindowExW(0, L"STATIC", label, WS_CHILD | WS_VISIBLE | SS_LEFT, 6, *y + 8, 120, 20, page, NULL,
                               g_app.inst, NULL); /* 标签 */
    ui_font(lab); /* 字体 */
    HWND bar = CreateWindowExW(0, TRACKBAR_CLASSW, L"", WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                               132, *y, 142, 28, page, (HMENU)(INT_PTR)(++g_nextId), g_app.inst, NULL); /* 滑块 */
    int steps = (int)((max - min) / step + 0.5);
    if (steps < 1) steps = 1; /* 档位数 */
    double initial = itarget ? (double)*itarget : *dtarget; /* 初值 */
    SendMessageW(bar, TBM_SETRANGE, TRUE, MAKELPARAM(0, steps)); /* 范围 */
    SendMessageW(bar, TBM_SETPOS, TRUE, xu_clamp_i((int)((initial - min) / step + 0.5), 0, steps)); /* 初值 */
    wchar_t vb[32];
    swprintf(vb, 32, L"%.*f", dec, initial); /* 数值文本 */
    HWND val = CreateWindowExW(0, L"STATIC", vb, WS_CHILD | WS_VISIBLE | SS_RIGHT, 278, *y + 8, 46, 20, page, NULL,
                               g_app.inst, NULL); /* 数值 */
    ui_font(val); /* 字体 */
    if (g_app.sliderCount < (int)_countof(g_app.sliders))
    {
        /* 记录绑定 */
        XuSliderBind* b = &g_app.sliders[g_app.sliderCount++]; /* 新绑定 */
        b->bar = bar;
        b->valueLabel = val;
        b->target = dtarget;
        b->intTarget = itarget; /* 目标 */
        b->min = min;
        b->max = max;
        b->step = step;
        b->decimals = dec; /* 范围 */
    }
    *y += 44; /* 下移 */
}

/* 页内浮点滑块。 */
static void ui_slider(HWND page, int* y, const wchar_t* label, double* target, double min, double max, double step,
                      int dec)
{
    ui_add_slider(page, y, label, target, NULL, min, max, step, dec); /* 复用 */
}

/* 页内整数滑块。 */
static void ui_slider_int(HWND page, int* y, const wchar_t* label, int* target, int min, int max, int step)
{
    ui_add_slider(page, y, label, NULL, target, (double)min, (double)max, (double)step, 0); /* 复用 */
}

/* 页内复选框。 */
static void ui_check(HWND page, int* y, const wchar_t* label, BOOL* target)
{
    HWND box = CreateWindowExW(0, L"BUTTON", label, WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 6, *y, 318, 24, page,
                               (HMENU)(INT_PTR)(++g_nextId), g_app.inst, NULL); /* 创建 */
    ui_font(box); /* 字体 */
    SendMessageW(box, BM_SETCHECK, *target ? BST_CHECKED : BST_UNCHECKED, 0); /* 初值 */
    if (g_app.checkCount < (int)_countof(g_app.checks))
    {
        /* 绑定 */
        g_app.checks[g_app.checkCount].box = box; /* 句柄 */
        g_app.checks[g_app.checkCount].target = target; /* 目标 */
        ++g_app.checkCount; /* 增加 */
    }
    *y += 26; /* 下移 */
}

/* 页内按钮。 */
static void ui_button(HWND page, int* y, const wchar_t* text, int id)
{
    HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 6, *y, 318, 30, page,
                             (HMENU)(INT_PTR)id, g_app.inst, NULL); /* 创建 */
    ui_font(b); /* 字体 */
    *y += 34; /* 下移 */
}

/* 页内普通下拉（绑定 int*）。 */
static void ui_combo(HWND page, int* y, const wchar_t* label, const wchar_t* const* items, int count, int* target)
{
    HWND lab = CreateWindowExW(0, L"STATIC", label, WS_CHILD | WS_VISIBLE | SS_LEFT, 6, *y + 4, 100, 20, page, NULL,
                               g_app.inst, NULL); /* 标签 */
    ui_font(lab); /* 字体 */
    HWND cb = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                              112, *y, 210, 240, page, (HMENU)(INT_PTR)(++g_nextId), g_app.inst, NULL); /* 下拉 */
    ui_font(cb); /* 字体 */
    for (int i = 0; i < count; ++i) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)items[i]); /* 添加项 */
    SendMessageW(cb, CB_SETCURSEL, xu_clamp_i(*target, 0, count - 1), 0); /* 初值 */
    if (g_app.comboCount < (int)_countof(g_app.combos))
    {
        g_app.combos[g_app.comboCount].combo = cb;
        g_app.combos[g_app.comboCount].target = target;
        ++g_app.comboCount;
    } /* 绑定 */
    *y += 32; /* 下移 */
}

/* 页内文本框（绑定宽字符串）。 */
static void ui_edit(HWND page, int* y, const wchar_t* label, wchar_t* target, int cap)
{
    HWND lab = CreateWindowExW(0, L"STATIC", label, WS_CHILD | WS_VISIBLE | SS_LEFT, 6, *y + 4, 100, 20, page, NULL,
                               g_app.inst, NULL); /* 标签 */
    ui_font(lab); /* 字体 */
    HWND e = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", target, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                             112, *y, 210, 24, page, (HMENU)(INT_PTR)(++g_nextId), g_app.inst, NULL); /* 编辑框 */
    ui_font(e); /* 字体 */
    if (g_app.textCount < (int)_countof(g_app.texts))
    {
        g_app.texts[g_app.textCount].edit = e;
        g_app.texts[g_app.textCount].target = target;
        g_app.texts[g_app.textCount].cap = cap;
        ++g_app.textCount;
    } /* 绑定 */
    *y += 30; /* 下移 */
}

/* 页内提示标签。 */
static void ui_hint_label(HWND page, int* y, const wchar_t* text, int height)
{
    HWND h = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT, 6, *y, 318, height, page, NULL,
                             g_app.inst, NULL); /* 创建 */
    ui_font(h); /* 字体 */
    *y += height + 4; /* 下移 */
}

/* 结束页面：记录内容高度。 */
static void ui_page_end(HWND page, int y)
{
    int idx = ui_page_index(page);
    if (idx < 0) return; /* 页面 */
    g_app.pageInfo[idx].contentH = y + 12; /* 内容高 */
    g_app.pageInfo[idx].scrollY = 0; /* 归零 */
    ui_page_update_scroll(page); /* 滚动条 */
}

/* -----------------------------------------------------------------------------
 * 10 个页面
 * -------------------------------------------------------------------------- */

/* 导入页。 */
static void ui_build_import(HWND page)
{
    int y = 6; /* 布局游标 */
    ui_header(page, &y, L"文件与导入"); /* 标题 */
    ui_button(page, &y, L"打开图片…  (Ctrl+O)", CMD_OPEN); /* 打开 */
    ui_button(page, &y, L"打开文件夹…", CMD_OPEN_FOLDER); /* 文件夹 */
    ui_button(page, &y, L"从剪贴板粘贴", CMD_PASTE_CLIP); /* 剪贴板 */
    ui_header(page, &y, L"最近文件"); /* 标题 */
    g_recentList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                   WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY,
                                   6, y, 318, 190, page, (HMENU)5001, g_app.inst, NULL); /* 最近文件 */
    ui_font(g_recentList); /* 字体 */
    y += 196; /* 下移 */
    ui_header(page, &y, L"当前图片信息"); /* 标题 */
    g_importInfo = CreateWindowExW(0, L"STATIC", L"尚未打开图片", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                   6, y, 318, 110, page, (HMENU)5002, g_app.inst, NULL); /* 信息 */
    ui_font(g_importInfo); /* 字体 */
    y += 116; /* 下移 */
    ui_page_end(page, y); /* 结束 */
}

/* 快速页。 */
static void ui_build_quick(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"一键工具"); /* 标题 */
    ui_button(page, &y, L"自动白平衡（灰世界）", CMD_AUTO_WB); /* 自动 WB */
    ui_button(page, &y, L"自动曝光（中位亮度）", CMD_AUTO_EXP); /* 自动曝光 */
    ui_button(page, &y, L"重置全部参数", CMD_RESET_ALL); /* 重置 */
    ui_header(page, &y, L"基础影调"); /* 标题 */
    ui_slider(page, &y, L"曝光 EV", &g_app.params.exposure, -5, 5, 0.01, 2); /* 曝光 */
    ui_slider(page, &y, L"对比度", &g_app.params.contrast, -100, 100, 1, 0); /* 对比 */
    ui_slider(page, &y, L"高光", &g_app.params.highlights, -100, 100, 1, 0); /* 高光 */
    ui_slider(page, &y, L"阴影", &g_app.params.shadows, -100, 100, 1, 0); /* 阴影 */
    ui_slider(page, &y, L"白色色阶", &g_app.params.whites, -100, 100, 1, 0); /* 白 */
    ui_slider(page, &y, L"黑色色阶", &g_app.params.blacks, -100, 100, 1, 0); /* 黑 */
    ui_slider(page, &y, L"亮度", &g_app.params.brightness, -100, 100, 1, 0); /* 亮度 */
    ui_slider(page, &y, L"伽马", &g_app.params.gamma, 0.1, 3.0, 0.01, 2); /* 伽马 */
    ui_header(page, &y, L"颜色与细节"); /* 标题 */
    ui_slider(page, &y, L"饱和度", &g_app.params.saturation, -100, 100, 1, 0); /* 饱和 */
    ui_slider(page, &y, L"自然饱和度", &g_app.params.vibrance, -100, 100, 1, 0); /* 自然饱和 */
    ui_slider(page, &y, L"清晰度", &g_app.params.clarity, -100, 100, 1, 0); /* 清晰度 */
    ui_slider(page, &y, L"锐化", &g_app.params.sharpenAmount, 0, 200, 1, 0); /* 锐化 */
    ui_slider(page, &y, L"亮度降噪", &g_app.params.denoiseLuma, 0, 100, 1, 0); /* 降噪 */
    ui_check(page, &y, L"启用暗角", &g_app.params.vignetteEnabled); /* 暗角开关 */
    ui_slider(page, &y, L"暗角强度", &g_app.params.vignetteAmount, -100, 100, 1, 0); /* 暗角 */
    ui_page_end(page, y); /* 结束 */
}

/* 胶片页。 */
static void ui_build_film(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"胶片与相纸"); /* 标题 */
    HWND lab = CreateWindowExW(0, L"STATIC", L"胶片", WS_CHILD | WS_VISIBLE | SS_LEFT, 6, y + 4, 100, 20, page, NULL,
                               g_app.inst, NULL);
    ui_font(lab); /* 标签 */
    HWND fc = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 112, y, 220,
                              300, page, (HMENU)(INT_PTR)CMD_FILM, g_app.inst, NULL); /* 胶片下拉 */
    ui_font(fc);
    for (int i = 0; i < xu_film_count(); ++i) SendMessageW(fc, CB_ADDSTRING, 0, (LPARAM)xu_film_at(i)->nameZh); /* 添加 */
    y += 32;
    lab = CreateWindowExW(0, L"STATIC", L"相纸", WS_CHILD | WS_VISIBLE | SS_LEFT, 6, y + 4, 100, 20, page, NULL,
                          g_app.inst, NULL);
    ui_font(lab); /* 标签 */
    HWND pc = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 112, y, 220,
                              300, page, (HMENU)(INT_PTR)CMD_PRINT, g_app.inst, NULL); /* 相纸下拉 */
    ui_font(pc);
    for (int i = 0; i < xu_print_count(); ++i) SendMessageW(pc, CB_ADDSTRING, 0, (LPARAM)xu_print_at(i)->nameZh);
    /* 添加 */
    y += 34;
    ui_slider(page, &y, L"胶片强度", &g_app.params.filmStrength, 0, 1, 0.01, 2); /* 强度 */
    ui_slider(page, &y, L"胶片曝光", &g_app.params.filmExposure, -3, 3, 0.01, 2); /* 胶片曝光 */
    ui_slider(page, &y, L"放大曝光", &g_app.params.printExposure, -3, 3, 0.01, 2); /* 相纸曝光 */
    ui_slider(page, &y, L"黄滤镜", &g_app.params.printY, -100, 100, 1, 0); /* 黄 */
    ui_slider(page, &y, L"洋红滤镜", &g_app.params.printM, -100, 100, 1, 0); /* 洋红 */
    ui_slider(page, &y, L"预闪", &g_app.params.preflash, 0, 100, 1, 0); /* 预闪 */
    ui_check(page, &y, L"自动测光", &g_app.params.autoExposure); /* 自动 */
    ui_check(page, &y, L"扩展动态范围 EDR", &g_app.params.edrEnabled); /* EDR */
    ui_header(page, &y, L"颗粒"); /* 标题 */
    ui_check(page, &y, L"启用颗粒", &g_app.params.grainEnabled); /* 开关 */
    ui_slider(page, &y, L"颗粒强度", &g_app.params.grainAmount, 0, 100, 1, 0); /* 强度 */
    ui_slider(page, &y, L"颗粒大小", &g_app.params.grainSize, 0.5, 4, 0.1, 1); /* 大小 */
    ui_slider(page, &y, L"颗粒粗糙度", &g_app.params.grainRoughness, 0, 100, 1, 0); /* 粗糙 */
    ui_slider(page, &y, L"彩色颗粒", &g_app.params.grainColor, 0, 100, 1, 0); /* 彩色 */
    ui_header(page, &y, L"空间效果"); /* 标题 */
    ui_check(page, &y, L"光晕 Halation", &g_app.params.halationEnabled); /* 光晕 */
    ui_slider(page, &y, L"光晕强度", &g_app.params.halationAmount, 0, 100, 1, 0); /* 强度 */
    ui_slider(page, &y, L"光晕范围", &g_app.params.halationScale, 0.2, 3, 0.05, 2); /* 范围 */
    ui_slider(page, &y, L"高光保护", &g_app.params.halationProtect, 0, 10, 0.1, 1); /* 保护 */
    ui_check(page, &y, L"眩光 Glare", &g_app.params.glareEnabled); /* 眩光 */
    ui_slider(page, &y, L"眩光强度", &g_app.params.glareAmount, 0, 100, 1, 0); /* 强度 */
    ui_slider(page, &y, L"眩光阈值", &g_app.params.glareThreshold, 0, 100, 1, 0); /* 阈值 */
    ui_check(page, &y, L"柔光镜 Diffusion", &g_app.params.diffusionEnabled); /* 柔光镜 */
    static const wchar_t* diffTypes[3] = {L"黑柔", L"白柔", L"珠光"}; /* 类型 */
    ui_combo(page, &y, L"柔光类型", diffTypes, 3, &g_app.params.diffusionType); /* 类型 */
    ui_slider(page, &y, L"柔光强度", &g_app.params.diffusionStrength, 0, 100, 1, 0); /* 强度 */
    ui_check(page, &y, L"对比遮罩", &g_app.params.contrastMaskEnabled); /* 遮罩 */
    ui_slider(page, &y, L"高光扩展", &g_app.params.contrastMaskHighlights, -100, 100, 1, 0); /* 高光 */
    ui_slider(page, &y, L"阴影压缩", &g_app.params.contrastMaskShadows, -100, 100, 1, 0); /* 阴影 */
    ui_check(page, &y, L"场景宽容度", &g_app.params.sceneLatitudeEnabled); /* 宽容度 */
    ui_slider(page, &y, L"高光容纳", &g_app.params.sceneHighRoom, 0, 4, 0.1, 1); /* 高光 */
    ui_slider(page, &y, L"阴影容纳", &g_app.params.sceneShadowRoom, 0, 4, 0.1, 1); /* 阴影 */
    ui_slider(page, &y, L"过渡柔和", &g_app.params.sceneRolloff, 1, 6, 0.1, 1); /* 过渡 */
    ui_slider(page, &y, L"镜头柔化", &g_app.params.lensBlur, 0, 100, 1, 0); /* 柔化 */
    ui_page_end(page, y); /* 结束 */
}

/* 明暗页。 */
static void ui_build_tone(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"曲线"); /* 标题 */
    ui_check(page, &y, L"启用曲线（在右侧编辑）", &g_app.params.curve.enabled); /* 开关 */
    ui_button(page, &y, L"曲线复位为线性", CMD_CURVE_RESET); /* 复位 */
    ui_hint_label(page, &y, L"右侧曲线编辑器：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。", 56); /* 提示 */
    ui_header(page, &y, L"黑白场与伽马"); /* 标题 */
    ui_slider(page, &y, L"输入黑场", &g_app.params.blackPoint, 0, 0.5, 0.001, 3); /* 黑场 */
    ui_slider(page, &y, L"输入白场", &g_app.params.whitePoint, 0.5, 1, 0.001, 3); /* 白场 */
    ui_slider(page, &y, L"伽马", &g_app.params.gamma, 0.1, 3, 0.01, 2); /* 伽马 */
    ui_slider(page, &y, L"白色色阶", &g_app.params.whites, -100, 100, 1, 0); /* 白 */
    ui_slider(page, &y, L"黑色色阶", &g_app.params.blacks, -100, 100, 1, 0); /* 黑 */
    ui_page_end(page, y); /* 结束 */
}

/* 颜色页。 */
static void ui_build_color(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"白平衡"); /* 标题 */
    ui_check(page, &y, L"启用白平衡", &g_app.params.wbEnabled); /* 开关 */
    ui_slider(page, &y, L"色温 K", &g_app.params.temperature, 2000, 12000, 10, 0); /* 色温 */
    ui_slider(page, &y, L"色调", &g_app.params.tint, -100, 100, 1, 0); /* 色调 */
    ui_slider(page, &y, L"红微调", &g_app.params.wbShiftR, -100, 100, 1, 0); /* 红 */
    ui_slider(page, &y, L"绿微调", &g_app.params.wbShiftG, -100, 100, 1, 0); /* 绿 */
    ui_slider(page, &y, L"蓝微调", &g_app.params.wbShiftB, -100, 100, 1, 0); /* 蓝 */
    ui_button(page, &y, L"灰世界自动白平衡", CMD_AUTO_WB); /* 自动 */
    ui_header(page, &y, L"全局颜色"); /* 标题 */
    ui_slider(page, &y, L"饱和度", &g_app.params.saturation, -100, 100, 1, 0); /* 饱和 */
    ui_slider(page, &y, L"自然饱和度", &g_app.params.vibrance, -100, 100, 1, 0); /* 自然饱和 */
    ui_slider(page, &y, L"色相偏移", &g_app.params.hueShift, -180, 180, 1, 0); /* 色相 */
    static const wchar_t* bandNames[8] = {L"红", L"橙", L"黄", L"绿", L"青", L"蓝", L"紫", L"洋红"}; /* 色区名 */
    for (int i = 0; i < 8; ++i)
    {
        /* 八色区 */
        wchar_t title[32];
        swprintf(title, 32, L"%s色区", bandNames[i]); /* 标题 */
        ui_header(page, &y, title); /* 小标题 */
        ui_slider(page, &y, L"  色相", &g_app.params.hsl[i].hue, -100, 100, 1, 0); /* 色相 */
        ui_slider(page, &y, L"  饱和", &g_app.params.hsl[i].saturation, -100, 100, 1, 0); /* 饱和 */
        ui_slider(page, &y, L"  明度", &g_app.params.hsl[i].luminance, -100, 100, 1, 0); /* 明度 */
    }
    ui_header(page, &y, L"三色调平衡"); /* 标题 */
    static const wchar_t* rgbNames[3] = {L"红", L"绿", L"蓝"}; /* 通道名 */
    for (int i = 0; i < 3; ++i)
    {
        /* 三通道 */
        wchar_t title[32];
        swprintf(title, 32, L"阴影 %s", rgbNames[i]);
        ui_slider(page, &y, title, &g_app.params.colorBalanceShadow[i], -100, 100, 1, 0); /* 阴影 */
        swprintf(title, 32, L"中间调 %s", rgbNames[i]);
        ui_slider(page, &y, title, &g_app.params.colorBalanceMid[i], -100, 100, 1, 0); /* 中间调 */
        swprintf(title, 32, L"高光 %s", rgbNames[i]);
        ui_slider(page, &y, title, &g_app.params.colorBalanceHigh[i], -100, 100, 1, 0); /* 高光 */
    }
    ui_header(page, &y, L"分离色调"); /* 标题 */
    ui_check(page, &y, L"启用分离色调", &g_app.params.splitToneEnabled); /* 开关 */
    ui_slider(page, &y, L"阴影色相", &g_app.params.splitShadowHue, 0, 360, 1, 0); /* 阴影色相 */
    ui_slider(page, &y, L"阴影饱和", &g_app.params.splitShadowSat, 0, 100, 1, 0); /* 阴影饱和 */
    ui_slider(page, &y, L"高光色相", &g_app.params.splitHighlightHue, 0, 360, 1, 0); /* 高光色相 */
    ui_slider(page, &y, L"高光饱和", &g_app.params.splitHighlightSat, 0, 100, 1, 0); /* 高光饱和 */
    ui_slider(page, &y, L"平衡", &g_app.params.splitBalance, -100, 100, 1, 0); /* 平衡 */
    ui_page_end(page, y); /* 结束 */
}

/* 细节页。 */
static void ui_build_detail(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"局部对比与锐化"); /* 标题 */
    ui_slider(page, &y, L"清晰度", &g_app.params.clarity, -100, 100, 1, 0); /* 清晰度 */
    ui_slider(page, &y, L"纹理", &g_app.params.texture, -100, 100, 1, 0); /* 纹理 */
    ui_slider(page, &y, L"去雾", &g_app.params.dehaze, -100, 100, 1, 0); /* 去雾 */
    ui_slider(page, &y, L"锐化强度", &g_app.params.sharpenAmount, 0, 200, 1, 0); /* 锐化 */
    ui_slider(page, &y, L"锐化半径", &g_app.params.sharpenRadius, 0.3, 10, 0.1, 1); /* 半径 */
    ui_slider(page, &y, L"锐化阈值", &g_app.params.sharpenThreshold, 0, 100, 1, 0); /* 阈值 */
    ui_header(page, &y, L"降噪"); /* 标题 */
    ui_slider(page, &y, L"亮度降噪", &g_app.params.denoiseLuma, 0, 100, 1, 0); /* 亮度 */
    ui_slider(page, &y, L"色彩降噪", &g_app.params.denoiseChroma, 0, 100, 1, 0); /* 色度 */
    ui_page_end(page, y); /* 结束 */
}

/* 特效页 + 水印。 */
static void ui_build_effects(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"内置特效"); /* 标题 */
    static const wchar_t* effects[14] = {
        L"无", L"高斯模糊", L"动感模糊", L"径向模糊", L"像素化", L"色调分离", L"伪彩色",
        L"Sobel 边缘", L"二值化", L"浮雕", L"柔光", L"双色调", L"素描", L"反色"
    }; /* 枚举 */
    ui_combo(page, &y, L"特效", effects, 14, &g_app.params.effectType); /* 选择 */
    ui_slider(page, &y, L"强度", &g_app.params.effectAmount, 0, 100, 1, 0); /* 强度 */
    ui_slider(page, &y, L"半径/长度", &g_app.params.effectRadius, 0, 64, 0.1, 1); /* 半径 */
    ui_slider(page, &y, L"角度", &g_app.params.effectAngle, -180, 180, 1, 0); /* 角度 */
    ui_slider_int(page, &y, L"色调分离级数", &g_app.params.posterizeLevels, 2, 32, 1); /* 级数 */
    ui_slider_int(page, &y, L"二值化阈值", &g_app.params.thresholdValue, 0, 255, 1); /* 阈值 */
    ui_check(page, &y, L"自适应阈值", &g_app.params.thresholdAdaptive); /* 自适应 */
    ui_check(page, &y, L"Sobel 叠加到彩图", &g_app.params.sobelOverlay); /* 叠加 */
    ui_slider(page, &y, L"像素块大小", &g_app.params.pixelSize, 2, 128, 1, 0); /* 像素 */
    ui_slider(page, &y, L"柔光阈值", &g_app.params.softGlowThreshold, 0, 100, 1, 0); /* 柔光 */
    ui_button(page, &y, L"选择双色调暗部颜色", CMD_DUO_SHADOW); /* 暗部色 */
    ui_button(page, &y, L"选择双色调亮部颜色", CMD_DUO_HIGH); /* 亮部色 */
    ui_header(page, &y, L"水印"); /* 标题 */
    ui_check(page, &y, L"启用水印", &g_app.params.wmEnabled); /* 开关 */
    ui_edit(page, &y, L"水印文字", g_app.params.wmText, 256); /* 文字 */
    ui_edit(page, &y, L"字体", g_app.params.wmFontFamily, 64); /* 字体族 */
    static const wchar_t* positions[9] = {L"左上", L"上中", L"右上", L"左中", L"正中", L"右中", L"左下", L"下中", L"右下"}; /* 位置 */
    ui_combo(page, &y, L"位置", positions, 9, &g_app.params.wmPosition); /* 位置 */
    ui_slider(page, &y, L"字号%短边", &g_app.params.wmSize, 1, 20, 0.1, 1); /* 字号 */
    ui_slider(page, &y, L"不透明度", &g_app.params.wmOpacity, 0, 100, 1, 0); /* 透明 */
    ui_slider(page, &y, L"旋转角度", &g_app.params.wmRotation, -90, 90, 1, 0); /* 旋转 */
    ui_slider(page, &y, L"边距%", &g_app.params.wmMargin, 0, 20, 0.1, 1); /* 边距 */
    ui_check(page, &y, L"平铺", &g_app.params.wmTile); /* 平铺 */
    ui_slider(page, &y, L"图片水印宽度%", &g_app.params.wmImageScale, 1, 100, 1, 0); /* 图片宽 */
    ui_button(page, &y, L"选择图片水印…", CMD_WM_IMAGE); /* 图片 */
    ui_button(page, &y, L"选择水印颜色", CMD_WM_COLOR); /* 颜色 */
    ui_page_end(page, y); /* 结束 */
}

/* 几何页。 */
static void ui_build_geometry(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"旋转与翻转"); /* 标题 */
    ui_button(page, &y, L"向左旋转 90°", CMD_ROT_L); /* 左转 */
    ui_button(page, &y, L"向右旋转 90°", CMD_ROT_R); /* 右转 */
    ui_slider(page, &y, L"任意角度校正", &g_app.params.straighten, -45, 45, 0.1, 1); /* 校正 */
    ui_check(page, &y, L"水平翻转", &g_app.params.flipH); /* 水平 */
    ui_check(page, &y, L"垂直翻转", &g_app.params.flipV); /* 垂直 */
    ui_header(page, &y, L"裁剪（归一化坐标）"); /* 标题 */
    ui_check(page, &y, L"启用裁剪", &g_app.params.cropEnabled); /* 开关 */
    ui_slider(page, &y, L"左边界", &g_app.params.cropX, 0, 0.99, 0.001, 3); /* 左 */
    ui_slider(page, &y, L"上边界", &g_app.params.cropY, 0, 0.99, 0.001, 3); /* 上 */
    ui_slider(page, &y, L"宽度", &g_app.params.cropW, 0.01, 1, 0.001, 3); /* 宽 */
    ui_slider(page, &y, L"高度", &g_app.params.cropH, 0.01, 1, 0.001, 3); /* 高 */
    ui_header(page, &y, L"缩放与色彩空间"); /* 标题 */
    ui_check(page, &y, L"启用输出缩放", &g_app.params.resizeEnabled); /* 开关 */
    ui_slider_int(page, &y, L"目标宽度", &g_app.params.resizeWidth, 0, 8000, 1); /* 宽 */
    ui_slider_int(page, &y, L"目标高度", &g_app.params.resizeHeight, 0, 8000, 1); /* 高 */
    ui_check(page, &y, L"保持宽高比", &g_app.params.resizeKeepAspect); /* 比例 */
    HWND lab = CreateWindowExW(0, L"STATIC", L"输出色彩空间", WS_CHILD | WS_VISIBLE | SS_LEFT, 6, y + 4, 100, 20, page, NULL,
                               g_app.inst, NULL);
    ui_font(lab); /* 标签 */
    HWND cb = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 112, y, 220,
                              240, page, (HMENU)(INT_PTR)CMD_COLORSPACE, g_app.inst, NULL); /* 下拉 */
    ui_font(cb);
    static const wchar_t* spaces[5] = {L"sRGB", L"AdobeRGB", L"ProPhoto", L"DisplayP3", L"Rec2020"}; /* 空间 */
    for (int i = 0; i < 5; ++i) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)spaces[i]); /* 添加 */
    y += 34;
    ui_page_end(page, y); /* 结束 */
}

/* 视觉页。 */
static void ui_build_cv(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"计算机视觉工具"); /* 标题 */
    ui_check(page, &y, L"启用 CV 工具链", &g_app.params.cvEnabled); /* 开关 */
    ui_check(page, &y, L"先灰度化", &g_app.params.cvUseGray); /* 灰度 */
    ui_slider_int(page, &y, L"灰度权重 R", &g_app.params.grayWeightR, 0, 10, 1); /* 红 */
    ui_slider_int(page, &y, L"灰度权重 G", &g_app.params.grayWeightG, 0, 10, 1); /* 绿 */
    ui_slider_int(page, &y, L"灰度权重 B", &g_app.params.grayWeightB, 0, 10, 1); /* 蓝 */
    ui_slider_int(page, &y, L"均值滤波半径", &g_app.params.meanRadius, 0, 20, 1); /* 均值 */
    ui_slider(page, &y, L"CV 伽马", &g_app.params.cvGamma, 0.1, 3, 0.01, 2); /* 伽马 */
    static const wchar_t* funcs[5] = {L"对数变换", L"反色", L"分段线性拉伸", L"色调分离", L"伪彩色"}; /* 函数 */
    ui_combo(page, &y, L"函数变换", funcs, 5, &g_app.params.cvToneFunction); /* 函数 */
    ui_slider_int(page, &y, L"函数参数", &g_app.params.cvToneParam, 0, 100, 1); /* 参数 */
    ui_check(page, &y, L"人脸定位", &g_app.params.faceDetectEnabled); /* 检测 */
    ui_check(page, &y, L"人脸区域柔化提亮", &g_app.params.faceEnhance); /* 增强 */
    ui_button(page, &y, L"立即检测人脸", CMD_FACE); /* 按钮 */
    ui_hint_label(page, &y, L"人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。", 56); /* 说明 */
    ui_page_end(page, y); /* 结束 */
}

/* 预设页。 */
static void ui_build_preset(HWND page)
{
    int y = 6; /* 游标 */
    ui_header(page, &y, L"预设"); /* 标题 */
    g_presetList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                   WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY,
                                   6, y, 318, 220, page, (HMENU)5100, g_app.inst, NULL); /* 预设列表 */
    ui_font(g_presetList); /* 字体 */
    y += 226; /* 下移 */
    ui_button(page, &y, L"套用所选预设", CMD_PRESET_APPLY); /* 套用 */
    ui_button(page, &y, L"保存当前为预设…", CMD_PRESET_SAVE); /* 保存 */
    ui_button(page, &y, L"删除所选预设", CMD_PRESET_DELETE); /* 删除 */
    ui_button(page, &y, L"导入预设文件…", CMD_PRESET_IMPORT); /* 导入 */
    ui_button(page, &y, L"导出所选预设…", CMD_PRESET_EXPORT); /* 导出 */
    ui_header(page, &y, L"编辑"); /* 标题 */
    ui_button(page, &y, L"复制设置", CMD_COPY_SET); /* 复制 */
    ui_button(page, &y, L"粘贴设置", CMD_PASTE_SET); /* 粘贴 */
    ui_button(page, &y, L"重置全部", CMD_RESET_ALL); /* 重置 */
    ui_page_end(page, y); /* 结束 */
}

/* 创建全部页面。 */
static void ui_create_pages(void)
{
    static const wchar_t* titles[10] = {L"导入", L"快速", L"胶片", L"明暗", L"颜色", L"细节", L"特效", L"几何", L"视觉", L"预设"}; /* 标题 */
    (void)titles; /* 标题由页签条绘制 */
    for (int i = 0; i < 10; ++i)
    {
        /* 逐个创建 */
        HWND page = CreateWindowExW(0, XU_PAGE_CLASS, L"", WS_CHILD | WS_CLIPCHILDREN | WS_VSCROLL,
                                    4, 100, 344, 500, g_app.hwnd, NULL, g_app.inst, NULL); /* 页面（父窗口为主窗口） */
        g_app.pages[i] = page; /* 保存 */
        g_app.pageInfo[i].hwnd = page;
        g_app.pageInfo[i].contentH = 100;
        g_app.pageInfo[i].scrollY = 0; /* 初始化 */
        ShowWindow(page, i == 0 ? SW_SHOW : SW_HIDE); /* 只显示首页 */
    }
    /* 构建每个页面的内容。 */
    ui_build_import(g_app.pages[0]);
    ui_build_quick(g_app.pages[1]);
    ui_build_film(g_app.pages[2]); /* 前三个 */
    ui_build_tone(g_app.pages[3]);
    ui_build_color(g_app.pages[4]);
    ui_build_detail(g_app.pages[5]); /* 中三个 */
    ui_build_effects(g_app.pages[6]);
    ui_build_geometry(g_app.pages[7]);
    ui_build_cv(g_app.pages[8]); /* 后三个 */
    ui_build_preset(g_app.pages[9]); /* 预设 */
    g_app.currentPage = 0; /* 记录 */
    ui_refresh_presets(); /* 刷新预设 */
}

/* 激活某个页签。 */
static void ui_page_activate(int index)
{
    if (index < 0 || index >= 10) return; /* 越界 */
    g_app.currentPage = index; /* 记录 */
    for (int i = 0; i < 10; ++i) if (g_app.pages[i]) ShowWindow(g_app.pages[i], i == index ? SW_SHOW : SW_HIDE);
    /* 显示/隐藏 */
    if (g_app.tab) InvalidateRect(g_app.tab, NULL, FALSE); /* 重绘页签条 */
    if (g_app.pages[index]) SetWindowPos(g_app.pages[index], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); /* 提到前面 */
}

/* -----------------------------------------------------------------------------
 * 刷新与参数变更
 * -------------------------------------------------------------------------- */

/* 刷新全部控件显示值。 */
void ui_refresh_all(void)
{
    g_app.applying = TRUE; /* 抑制回调 */
    for (int i = 0; i < g_app.sliderCount; ++i)
    {
        /* 滑块 */
        XuSliderBind* b = &g_app.sliders[i]; /* 绑定 */
        double v = b->intTarget ? (double)*b->intTarget : *b->target; /* 当前值 */
        int steps = (int)((b->max - b->min) / b->step + 0.5);
        if (steps < 1) steps = 1; /* 档位 */
        int pos = xu_clamp_i((int)((v - b->min) / b->step + 0.5), 0, steps); /* 位置 */
        SendMessageW(b->bar, TBM_SETPOS, TRUE, pos); /* 设置 */
        wchar_t text[32];
        swprintf(text, 32, L"%.*f", b->decimals, v); /* 文本 */
        SetWindowTextW(b->valueLabel, text); /* 数值 */
    }
    for (int i = 0; i < g_app.checkCount; ++i)
    {
        /* 复选 */
        SendMessageW(g_app.checks[i].box, BM_SETCHECK, *g_app.checks[i].target ? BST_CHECKED : BST_UNCHECKED,
                     0); /* 设置 */
    }
    for (int i = 0; i < g_app.comboCount; ++i)
    {
        /* 下拉 */
        SendMessageW(g_app.combos[i].combo, CB_SETCURSEL, xu_clamp_i(*g_app.combos[i].target, 0, 100), 0); /* 设置 */
    }
    for (int i = 0; i < g_app.textCount; ++i)
    {
        /* 文本 */
        wchar_t cur[1024];
        GetWindowTextW(g_app.texts[i].edit, cur, 1024); /* 当前 */
        if (wcscmp(cur, g_app.texts[i].target) != 0) SetWindowTextW(g_app.texts[i].edit, g_app.texts[i].target);
        /* 更新 */
    }
    /* 特殊下拉：胶片/相纸/色彩空间。 */
    HWND film = GetDlgItem(g_app.pages[2], CMD_FILM); /* 胶片 */
    if (film)
    {
        int idx = 0;
        for (int i = 0; i < xu_film_count(); ++i) if (_wcsicmp(xu_film_at(i)->id, g_app.params.filmStock) == 0)
        {
            idx = i;
            break;
        }
        SendMessageW(film, CB_SETCURSEL, idx, 0);
    } /* 选中 */
    HWND print = GetDlgItem(g_app.pages[2], CMD_PRINT); /* 相纸 */
    if (print)
    {
        int idx = 0;
        for (int i = 0; i < xu_print_count(); ++i) if (_wcsicmp(xu_print_at(i)->id, g_app.params.printStock) == 0)
        {
            idx = i;
            break;
        }
        SendMessageW(print, CB_SETCURSEL, idx, 0);
    } /* 选中 */
    HWND space = GetDlgItem(g_app.pages[7], CMD_COLORSPACE); /* 色彩空间 */
    if (space)
    {
        static const wchar_t* names[5] = {L"sRGB", L"AdobeRGB", L"ProPhoto", L"DisplayP3", L"Rec2020"};
        int idx = 0;
        for (int i = 0; i < 5; ++i) if (_wcsicmp(names[i], g_app.params.colorSpace) == 0)
        {
            idx = i;
            break;
        }
        SendMessageW(space, CB_SETCURSEL, idx, 0);
    } /* 选中 */
    if (g_app.themeCombo) SendMessageW(g_app.themeCombo, CB_SETCURSEL, xu_clamp_i(g_app.settings.theme, 0, 7), 0);
    /* 主题 */
    g_app.applying = FALSE; /* 恢复 */
    ui_curve_invalidate(); /* 曲线 */
    ui_histogram_invalidate(); /* 直方图 */
    ui_preview_invalidate(); /* 预览 */
}

/* 参数变更：记撤销、刷信息、安排渲染。 */
void ui_param_changed(void)
{
    if (g_app.applying) return; /* 程序化刷新 */
    ui_before_change(); /* 压栈 */
    ui_update_info(); /* 信息 */
    ui_schedule_render(); /* 渲染 */
}

/* 撤销入栈：500ms 合并窗口。 */
void ui_before_change(void)
{
    if (g_app.applying) return; /* 抑制 */
    unsigned long long now = xu_now_ms(); /* 当前时间 */
    if (now - g_app.lastUndoMs > 500)
    {
        /* 超过合并窗口 */
        int cap = xu_clamp_i(g_app.settings.undoLevels, 5, 200); /* 层数 */
        if (g_app.undoCnt >= cap)
        {
            /* 满了 */
            for (int i = 1; i < g_app.undoCnt; ++i) g_app.undo[i - 1] = g_app.undo[i]; /* 整体前移 */
            --g_app.undoCnt; /* 数量减一 */
        }
        g_app.undo[g_app.undoCnt++] = g_app.params; /* 入栈 */
        g_app.redoCnt = 0; /* 清重做 */
        g_app.lastUndoMs = now; /* 记录 */
    }
}

/* 防抖渲染：110ms 后触发。 */
void ui_schedule_render(void)
{
    if (!g_app.hwnd) return; /* 未创建 */
    KillTimer(g_app.hwnd, XU_TIMER_RENDER); /* 重置 */
    SetTimer(g_app.hwnd, XU_TIMER_RENDER, 110, NULL); /* 安排 */
}

/* 请求渲染：把预览源和参数交给渲染线程。 */
void ui_request_render(void)
{
    if (!g_app.previewSource) return; /* 无图 */
    long gen = InterlockedIncrement(&g_app.renderGen); /* 新代号 */
    EnterCriticalSection(&g_app.renderCs); /* 加锁 */
    if (g_app.requestSrc) xu_image_unref(g_app.requestSrc); /* 释放旧请求源 */
    g_app.requestSrc = g_app.previewSource; /* 指向预览源 */
    xu_image_ref(g_app.requestSrc); /* 增加引用 */
    g_app.requestParams = g_app.params; /* 快照参数 */
    g_app.pendingGen = (int)gen; /* 代号 */
    g_app.requestPending = TRUE; /* 标记 */
    LeaveCriticalSection(&g_app.renderCs); /* 解锁 */
    SetEvent(g_app.renderEvent); /* 唤醒线程 */
}

/* 渲染线程。 */
static DWORD WINAPI ui_render_thread(LPVOID param)
{
    (void)param; /* 未用 */
    while (!g_app.renderStop)
    {
        /* 循环 */
        WaitForSingleObject(g_app.renderEvent, INFINITE); /* 等待请求 */
        if (g_app.renderStop) break; /* 退出 */
        for (;;)
        {
            /* 处理所有请求 */
            XuImage* src = NULL;
            XuParams p;
            int gen = 0; /* 局部 */
            EnterCriticalSection(&g_app.renderCs); /* 加锁 */
            if (!g_app.requestPending)
            {
                LeaveCriticalSection(&g_app.renderCs);
                break;
            } /* 没有请求 */
            src = g_app.requestSrc;
            g_app.requestSrc = NULL; /* 取源 */
            p = g_app.requestParams;
            gen = g_app.pendingGen; /* 取参数 */
            g_app.requestPending = FALSE; /* 清除 */
            LeaveCriticalSection(&g_app.renderCs); /* 解锁 */
            XuRenderResult res;
            memset(&res, 0, sizeof(res)); /* 结果 */
            XuImage* out = xu_engine_render(src, &p, 1, &res); /* 渲染 */
            if (src) xu_image_unref(src); /* 释放源 */
            EnterCriticalSection(&g_app.renderCs); /* 加锁 */
            if (out && gen == g_app.renderGen)
            {
                /* 仍是最新 */
                if (g_workerResult) xu_image_unref(g_workerResult); /* 释放旧结果 */
                g_workerResult = out;
                g_workerMs = res.elapsedMs;
                g_workerFace = res.face;
                g_workerGen = gen; /* 保存 */
            }
            else if (out)
            {
                xu_image_unref(out); /* 过期结果丢弃 */
            }
            LeaveCriticalSection(&g_app.renderCs); /* 解锁 */
            PostMessageW(g_app.hwnd, XU_WM_RENDER_DONE, 0, 0); /* 通知界面 */
        }
    }
    return 0; /* 结束 */
}

/* 处理渲染完成。 */
static void ui_render_done(void)
{
    XuImage* out = NULL;
    XuRect face;
    double ms = 0; /* 结果 */
    EnterCriticalSection(&g_app.renderCs); /* 加锁 */
    if (g_workerResult && g_workerGen == g_app.renderGen)
    {
        /* 最新结果 */
        out = g_workerResult;
        g_workerResult = NULL; /* 取走 */
        face = g_workerFace;
        ms = g_workerMs; /* 人脸与耗时 */
    }
    LeaveCriticalSection(&g_app.renderCs); /* 解锁 */
    if (!out) return; /* 无结果 */
    if (g_app.result) xu_image_unref(g_app.result); /* 释放旧 */
    g_app.result = out; /* 新结果 */
    g_app.face = face; /* 人脸 */
    g_lastRenderMs = ms; /* 耗时 */
    xu_ops_histogram(g_app.result, &g_app.hist); /* 直方图 */
    ui_preview_refresh(); /* 预览 */
    ui_histogram_invalidate(); /* 直方图 */
    ui_update_info(); /* 信息 */
    wchar_t hint[128];
    swprintf(hint, 128, L"渲染 %.0f ms · 预览 %d×%d", ms, g_app.result->w, g_app.result->h);
    ui_set_hint(hint); /* 状态 */
}

/* -----------------------------------------------------------------------------
 * 预设与最近文件
 * -------------------------------------------------------------------------- */

/* 重建最近文件子菜单。 */
static void ui_rebuild_recent_menu(void)
{
    if (!g_app.recentMenu) return; /* 未创建 */
    while (GetMenuItemCount(g_app.recentMenu) > 0) DeleteMenu(g_app.recentMenu, 0, MF_BYPOSITION); /* 清空 */
    if (g_app.settings.recentCount <= 0)
    {
        /* 空 */
        AppendMenuW(g_app.recentMenu, MF_STRING | MF_GRAYED, 0, L"（空）"); /* 占位 */
        return; /* 完成 */
    }
    for (int i = 0; i < g_app.settings.recentCount && i < 12; ++i)
    {
        /* 逐条 */
        wchar_t name[XU_MAX_PATH];
        xu_path_basename(g_app.settings.recent[i], name, XU_MAX_PATH); /* 文件名 */
        wchar_t text[XU_MAX_PATH + 16];
        swprintf(text, XU_MAX_PATH + 16, L"%s    %s", name, g_app.settings.recent[i]); /* 显示 */
        AppendMenuW(g_app.recentMenu, MF_STRING, CMD_RECENT_BASE + i, text); /* 加入 */
    }
}

/* 刷新最近文件列表。 */
void ui_refresh_recent(void)
{
    if (g_recentList)
    {
        /* 列表 */
        SendMessageW(g_recentList, LB_RESETCONTENT, 0, 0); /* 清空 */
        for (int i = 0; i < g_app.settings.recentCount; ++i) SendMessageW(
            g_recentList, LB_ADDSTRING, 0, (LPARAM)g_app.settings.recent[i]); /* 添加 */
    }
    ui_rebuild_recent_menu(); /* 菜单 */
}

/* 刷新预设列表。 */
void ui_refresh_presets(void)
{
    g_app.presetCount = xu_presets_all(g_app.presets, XU_MAX_PRESETS); /* 读取 */
    if (g_presetList)
    {
        /* 列表 */
        SendMessageW(g_presetList, LB_RESETCONTENT, 0, 0); /* 清空 */
        for (int i = 0; i < g_app.presetCount; ++i) SendMessageW(g_presetList, LB_ADDSTRING, 0,
                                                                 (LPARAM)g_app.presets[i].name); /* 添加 */
        if (g_app.presetCount > 0) SendMessageW(g_presetList, LB_SETCURSEL, 0, 0); /* 选中第一个 */
    }
}

/* 应用所选预设。 */
static void ui_apply_selected_preset(void)
{
    if (!g_presetList) return; /* 无列表 */
    int sel = (int)SendMessageW(g_presetList, LB_GETCURSEL, 0, 0);
    if (sel < 0) return; /* 未选 */
    wchar_t name[128];
    SendMessageW(g_presetList, LB_GETTEXT, sel, (LPARAM)name); /* 名称 */
    XuParams p;
    if (!xu_presets_find(name, &p))
    {
        MessageBoxW(g_app.hwnd, L"找不到该预设。", L"预设", MB_OK | MB_ICONWARNING);
        return;
    } /* 查找 */
    ui_before_change(); /* 撤销 */
    p.wmEnabled = g_app.params.wmEnabled; /* 保留水印开关 */
    xu_wide_copy(p.wmText, 256, g_app.params.wmText); /* 保留水印文字 */
    g_app.params = p; /* 应用 */
    ui_refresh_all();
    ui_update_info();
    ui_schedule_render(); /* 刷新 */
    wchar_t hint[192];
    swprintf(hint, 192, L"已套用预设：%s", name);
    ui_set_hint(hint); /* 提示 */
}

/* 保存当前为预设。 */
static void ui_save_preset_dialog(void)
{
    wchar_t name[128]; /* 名称 */
    if (!ui_prompt(g_app.hwnd, L"保存预设", L"预设名称", L"我的预设", name, 128)) return; /* 输入 */
    wchar_t err[512];
    if (xu_presets_save(name, &g_app.params, err, 512))
    {
        ui_refresh_presets();
        wchar_t h[192];
        swprintf(h, 192, L"已保存预设：%s", name);
        ui_set_hint(h);
    } /* 成功 */
    else MessageBoxW(g_app.hwnd, err, L"保存预设", MB_OK | MB_ICONERROR); /* 失败 */
}

/* 删除所选预设。 */
static void ui_delete_preset(void)
{
    if (!g_presetList) return; /* 无列表 */
    int sel = (int)SendMessageW(g_presetList, LB_GETCURSEL, 0, 0);
    if (sel < 0) return; /* 未选 */
    wchar_t name[128];
    SendMessageW(g_presetList, LB_GETTEXT, sel, (LPARAM)name); /* 名称 */
    wchar_t q[256];
    swprintf(q, 256, L"确定删除预设“%s”？", name); /* 询问 */
    if (MessageBoxW(g_app.hwnd, q, L"删除预设", MB_YESNO | MB_ICONQUESTION) != IDYES) return; /* 取消 */
    wchar_t err[512];
    if (xu_presets_delete(name, err, 512))
    {
        ui_refresh_presets();
        ui_set_hint(L"已删除预设");
    } /* 成功 */
    else MessageBoxW(g_app.hwnd, err, L"删除预设", MB_OK | MB_ICONERROR); /* 失败 */
}

/* 导入预设。 */
static void ui_import_preset(void)
{
    OPENFILENAMEW ofn;
    wchar_t path[XU_MAX_PATH];
    path[0] = 0; /* 路径 */
    static wchar_t filter[] = L"预设 JSON\0*.json\0所有文件\0*.*\0\0"; /* 过滤 */
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = XU_MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST; /* 参数 */
    if (!GetOpenFileNameW(&ofn)) return; /* 取消 */
    wchar_t name[128];
    XuParams p;
    wchar_t err[512];
    if (!xu_presets_import(path, name, 128, &p, err, 512))
    {
        MessageBoxW(g_app.hwnd, err, L"导入预设", MB_OK | MB_ICONERROR);
        return;
    } /* 解析 */
    if (xu_presets_save(name, &p, err, 512))
    {
        ui_refresh_presets();
        wchar_t h[192];
        swprintf(h, 192, L"已导入预设：%s", name);
        ui_set_hint(h);
    } /* 保存 */
    else MessageBoxW(g_app.hwnd, err, L"导入预设", MB_OK | MB_ICONERROR); /* 失败 */
}

/* 导出所选预设。 */
static void ui_export_preset(void)
{
    if (!g_presetList) return; /* 无列表 */
    int sel = (int)SendMessageW(g_presetList, LB_GETCURSEL, 0, 0);
    if (sel < 0) return; /* 未选 */
    wchar_t name[128];
    SendMessageW(g_presetList, LB_GETTEXT, sel, (LPARAM)name); /* 名称 */
    XuParams p;
    if (!xu_presets_find(name, &p)) return; /* 查找 */
    OPENFILENAMEW ofn;
    wchar_t path[XU_MAX_PATH];
    swprintf(path, XU_MAX_PATH, L"%s.json", name); /* 默认 */
    static wchar_t filter[] = L"预设 JSON\0*.json\0所有文件\0*.*\0\0"; /* 过滤 */
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = XU_MAX_PATH;
    ofn.lpstrDefExt = L"json";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST; /* 参数 */
    if (!GetSaveFileNameW(&ofn)) return; /* 取消 */
    wchar_t err[512];
    if (xu_presets_export(name, &p, path, err, 512))
    {
        wchar_t h[XU_MAX_PATH + 32];
        swprintf(h, XU_MAX_PATH + 32, L"已导出预设：%s", path);
        ui_set_hint(h);
    } /* 成功 */
    else MessageBoxW(g_app.hwnd, err, L"导出预设", MB_OK | MB_ICONERROR); /* 失败 */
}

/* -----------------------------------------------------------------------------
 * 文件操作
 * -------------------------------------------------------------------------- */

/* 判断图片扩展名。 */
static int ui_is_image(const wchar_t* path)
{
    const wchar_t* dot = wcsrchr(path, L'.');
    if (!dot) return 0; /* 无扩展 */
    static const wchar_t* exts[] = {
        L".jpg", L".jpeg", L".png", L".bmp", L".tif", L".tiff", L".gif", L".ico", L".webp",
        L".arw", L".nef", L".dng", L".cr2", L".cr3", L".raf", L".orf", L".rw2", L".pef"
    }; /* 列表 */
    for (size_t i = 0; i < _countof(exts); ++i) if (_wcsicmp(dot, exts[i]) == 0) return 1; /* 命中 */
    return 0; /* 否 */
}

/* 打开指定索引。 */
void ui_open_index(int index)
{
    if (index < 0 || index >= g_app.fileCount) return; /* 越界 */
    if (index == g_app.index && g_app.source) return; /* 已打开 */
    wchar_t err[512];
    XuImage* img = xu_image_from_file(g_app.files[index], err, 512); /* 加载 */
    if (!img)
    {
        wchar_t m[600];
        swprintf(m, 600, L"打开失败：%s\n%s", g_app.files[index], err);
        MessageBoxW(g_app.hwnd, m, L"打开图片", MB_OK | MB_ICONERROR);
        return;
    } /* 失败 */
    if (g_app.source) xu_image_unref(g_app.source); /* 释放旧 */
    if (g_app.previewSource) xu_image_unref(g_app.previewSource);
    if (g_app.result) xu_image_unref(g_app.result);
    g_app.source = img; /* 新源 */
    g_app.previewSource = xu_image_fit_preview(img, g_app.settings.previewEdge); /* 预览 */
    g_app.result = NULL; /* 清结果 */
    g_app.index = index; /* 索引 */
    g_app.zoomMode = 0;
    g_app.zoom = 1.0;
    g_app.panX = g_app.panY = 0; /* 视图复位 */
    g_app.face.empty = 1; /* 清人脸 */
    if (g_app.thumbs[index] == NULL) g_app.thumbs[index] = xu_image_fit_preview(img, 140); /* 缩略图 */
    ui_preview_refresh(); /* 预览位图 */
    ui_update_info(); /* 信息 */
    ui_filmstrip_invalidate(); /* 胶片条 */
    ui_set_hint(L"正在渲染…"); /* 提示 */
    KillTimer(g_app.hwnd, XU_TIMER_RENDER); /* 立即渲染 */
    ui_request_render(); /* 请求 */
    xu_log(L"打开图片：%s（%d×%d）", g_app.files[index], img->w, img->h); /* 日志 */
}

/* 打开一组文件。 */
void ui_open_paths(wchar_t** paths, int count)
{
    int added = 0; /* 新增数量 */
    for (int i = 0; i < count; ++i)
    {
        /* 逐个 */
        if (!paths[i] || !*paths[i] || !ui_is_image(paths[i])) continue; /* 过滤 */
        if (!xu_file_exists(paths[i])) continue; /* 不存在 */
        int exists = 0; /* 是否已在列表 */
        for (int j = 0; j < g_app.fileCount; ++j) if (_wcsicmp(g_app.files[j], paths[i]) == 0)
        {
            exists = 1;
            break;
        } /* 查重 */
        if (!exists && g_app.fileCount < XU_MAX_FILES)
        {
            /* 加入 */
            xu_wide_copy(g_app.files[g_app.fileCount], XU_MAX_PATH, paths[i]); /* 路径 */
            ++g_app.fileCount; /* 计数 */
            ++added; /* 新增 */
        }
        xu_settings_add_recent(&g_app.settings, paths[i]); /* 最近 */
    }
    g_app.settings.recentCount = xu_clamp_i(g_app.settings.recentCount, 0, 12); /* 限制 */
    xu_settings_save(&g_app.settings); /* 保存 */
    ui_refresh_recent(); /* 刷新最近 */
    ui_filmstrip_invalidate(); /* 胶片条 */
    if (g_app.source == NULL && g_app.fileCount > 0) ui_open_index(0); /* 首次打开 */
    else if (added > 0)
    {
        wchar_t h[128];
        swprintf(h, 128, L"已加入 %d 个文件", added);
        ui_set_hint(h);
    } /* 提示 */
}

/* 打开文件夹。 */
void ui_open_folder(HWND owner)
{
    BROWSEINFOW bi;
    memset(&bi, 0, sizeof(bi)); /* 清零 */
    bi.hwndOwner = owner;
    bi.lpszTitle = L"选择图片文件夹";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; /* 参数 */
    LPITEMIDLIST idl = SHBrowseForFolderW(&bi); /* 选择 */
    if (!idl) return; /* 取消 */
    wchar_t dir[XU_MAX_PATH];
    if (!SHGetPathFromIDListW(idl, dir))
    {
        CoTaskMemFree(idl);
        return;
    } /* 路径 */
    CoTaskMemFree(idl); /* 释放 */
    wchar_t** list = (wchar_t**)calloc(XU_MAX_FILES, sizeof(wchar_t*)); /* 列表 */
    if (!list) return; /* 失败 */
    int count = 0; /* 计数 */
    wchar_t pat[XU_MAX_PATH];
    swprintf(pat, XU_MAX_PATH, L"%s\\*.*", dir); /* 通配 */
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd); /* 查找 */
    if (h != INVALID_HANDLE_VALUE)
    {
        /* 成功 */
        do
        {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; /* 跳过目录 */
            if (!ui_is_image(fd.cFileName) || count >= XU_MAX_FILES) continue; /* 过滤 */
            wchar_t* full = (wchar_t*)malloc(XU_MAX_PATH * sizeof(wchar_t)); /* 完整路径 */
            if (full)
            {
                swprintf(full, XU_MAX_PATH, L"%s\\%s", dir, fd.cFileName);
                list[count++] = full;
            } /* 记录 */
        }
        while (FindNextFileW(h, &fd)); /* 下一个 */
        FindClose(h); /* 关闭 */
    }
    if (count > 0) ui_open_paths(list, count); /* 打开 */
    for (int i = 0; i < count; ++i) free(list[i]); /* 释放 */
    free(list); /* 释放 */
}

/* 保存（saveAs=1 弹另存为）。 */
void ui_save_image(BOOL saveAs)
{
    if (!g_app.source)
    {
        MessageBoxW(g_app.hwnd, L"请先打开图片。", L"保存", MB_OK | MB_ICONINFORMATION);
        return;
    } /* 校验 */
    wchar_t path[XU_MAX_PATH]; /* 输出 */
    if (saveAs || g_app.index < 0 || _wcsicmp(g_app.files[g_app.index], L"clipboard.png") == 0)
    {
        /* 另存 */
        wchar_t dir[XU_MAX_PATH]; /* 目录 */
        if (g_app.settings.exportDir[0]) xu_wide_copy(dir, XU_MAX_PATH, g_app.settings.exportDir); /* 设置目录 */
        else if (g_app.index >= 0) xu_path_dirname(g_app.files[g_app.index], dir, XU_MAX_PATH);
        else GetCurrentDirectoryW(XU_MAX_PATH, dir); /* 源目录 */
        wchar_t stem[XU_MAX_PATH];
        xu_path_stem(g_app.index >= 0 ? g_app.files[g_app.index] : L"image", stem, XU_MAX_PATH); /* 名称 */
        swprintf(path, XU_MAX_PATH, L"%s\\%s_xu.jpg", dir, stem); /* 默认 */
        OPENFILENAMEW ofn;
        static wchar_t filter[] = L"JPEG\0*.jpg\0PNG\0*.png\0BMP\0*.bmp\0TIFF\0*.tif\0\0"; /* 过滤 */
        memset(&ofn, 0, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = g_app.hwnd;
        ofn.lpstrFilter = filter;
        ofn.lpstrFile = path;
        ofn.nMaxFile = XU_MAX_PATH;
        ofn.lpstrDefExt = L"jpg";
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST; /* 参数 */
        if (!GetSaveFileNameW(&ofn)) return; /* 取消 */
    }
    else
    {
        wchar_t dir[XU_MAX_PATH];
        xu_path_dirname(g_app.files[g_app.index], dir, XU_MAX_PATH); /* 源目录 */
        wchar_t stem[XU_MAX_PATH];
        xu_path_stem(g_app.files[g_app.index], stem, XU_MAX_PATH); /* 文件名 */
        swprintf(path, XU_MAX_PATH, L"%s\\%s_xu.jpg", dir, stem); /* 同目录 _xu */
    }
    SetCursor(LoadCursor(NULL, IDC_WAIT)); /* 等待 */
    XuRenderResult res;
    XuImage* full = xu_engine_render(g_app.source, &g_app.params, 0, &res); /* 全尺寸 */
    if (!full)
    {
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        MessageBoxW(g_app.hwnd, L"渲染失败。", L"保存", MB_OK | MB_ICONERROR);
        return;
    } /* 失败 */
    wchar_t err[512];
    int sixteen = 0; /* 16 位标记 */
    const wchar_t* dot = wcsrchr(path, L'.');
    if (dot && (_wcsicmp(dot, L".tif") == 0 || _wcsicmp(dot, L".tiff") == 0)) sixteen = 1; /* TIFF 走 16 位 */
    int ok = xu_engine_save_image(full, path, g_app.params.exportQuality, sixteen, err, 512); /* 保存 */
    xu_image_unref(full); /* 释放 */
    SetCursor(LoadCursor(NULL, IDC_ARROW)); /* 光标 */
    if (ok)
    {
        wchar_t h[XU_MAX_PATH + 32];
        swprintf(h, XU_MAX_PATH + 32, L"已保存：%s", path);
        ui_set_hint(h);
    } /* 成功 */
    else
    {
        wchar_t m[600];
        swprintf(m, 600, L"保存失败：%s", err);
        MessageBoxW(g_app.hwnd, m, L"保存", MB_OK | MB_ICONERROR);
    } /* 失败 */
}

/* 打开文件对话框。 */
static void ui_open_file_dialog(void)
{
    OPENFILENAMEW ofn;
    static wchar_t buf[32768];
    buf[0] = 0; /* 多选缓冲 */
    static wchar_t filter[] =
        L"图片\0*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif;*.ico;*.webp\0RAW\0*.arw;*.nef;*.dng;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef\0所有文件\0*.*\0\0";
    /* 过滤 */
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 32768;
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST; /* 参数 */
    if (!GetOpenFileNameW(&ofn)) return; /* 取消 */
    wchar_t* p = buf;
    wchar_t dir[XU_MAX_PATH];
    xu_wide_copy(dir, XU_MAX_PATH, p);
    p += wcslen(p) + 1; /* 目录 */
    if (*p == 0)
    {
        wchar_t* one[1] = {dir};
        ui_open_paths(one, 1);
    } /* 单选 */
    else
    {
        wchar_t** list = (wchar_t**)calloc(XU_MAX_FILES, sizeof(wchar_t*));
        if (!list) return; /* 列表 */
        int count = 0;
        while (*p && count < XU_MAX_FILES)
        {
            wchar_t* full = (wchar_t*)malloc(XU_MAX_PATH * sizeof(wchar_t));
            if (full)
            {
                swprintf(full, XU_MAX_PATH, L"%s\\%s", dir, p);
                list[count++] = full;
            }
            p += wcslen(p) + 1;
        } /* 解析 */
        ui_open_paths(list, count); /* 打开 */
        for (int i = 0; i < count; ++i) free(list[i]);
        free(list); /* 释放 */
    }
}

/* 从剪贴板粘贴。 */
static void ui_paste_clipboard(void)
{
    XuImage* img = xu_image_from_clipboard(); /* 读取 */
    if (!img)
    {
        MessageBoxW(g_app.hwnd, L"剪贴板里没有可用图片。", L"粘贴", MB_OK | MB_ICONINFORMATION);
        return;
    } /* 失败 */
    if (g_app.source) xu_image_unref(g_app.source); /* 释放旧 */
    if (g_app.previewSource) xu_image_unref(g_app.previewSource);
    if (g_app.result) xu_image_unref(g_app.result);
    g_app.source = img; /* 新图 */
    g_app.previewSource = xu_image_fit_preview(img, g_app.settings.previewEdge); /* 预览 */
    g_app.result = NULL; /* 清结果 */
    if (g_app.fileCount < XU_MAX_FILES)
    {
        /* 加入列表 */
        if (g_app.fileCount > 0)
        {
            for (int i = g_app.fileCount; i > 0; --i) xu_wide_copy(g_app.files[i], XU_MAX_PATH, g_app.files[i - 1]);
        } /* 前移 */
        xu_wide_copy(g_app.files[0], XU_MAX_PATH, L"clipboard.png");
        ++g_app.fileCount;
        g_app.index = 0; /* 插入 */
    }
    ui_preview_refresh();
    ui_update_info();
    ui_filmstrip_invalidate();
    ui_request_render(); /* 刷新 */
    ui_set_hint(L"已从剪贴板粘贴"); /* 提示 */
}

/* -----------------------------------------------------------------------------
 * 工具命令
 * -------------------------------------------------------------------------- */

/* 自动白平衡。 */
static void ui_auto_wb(void)
{
    if (!g_app.previewSource)
    {
        ui_set_hint(L"请先打开图片");
        return;
    } /* 校验 */
    double gr, gg, gb;
    xu_ops_estimate_gray_world(g_app.previewSource, &gr, &gg, &gb); /* 估计 */
    ui_before_change(); /* 撤销 */
    g_app.params.wbEnabled = TRUE; /* 打开 */
    g_app.params.wbShiftR = xu_clamp(log(gr) * 100.0, -100, 100); /* 红 */
    g_app.params.wbShiftG = xu_clamp(log(gg) * 100.0, -100, 100); /* 绿 */
    g_app.params.wbShiftB = xu_clamp(log(gb) * 100.0, -100, 100); /* 蓝 */
    ui_refresh_all();
    ui_schedule_render(); /* 刷新 */
    wchar_t h[160];
    swprintf(h, 160, L"自动白平衡：增益 R%.2f G%.2f B%.2f", gr, gg, gb);
    ui_set_hint(h); /* 提示 */
}

/* 自动曝光。 */
static void ui_auto_exposure(void)
{
    if (!g_app.previewSource)
    {
        ui_set_hint(L"请先打开图片");
        return;
    } /* 校验 */
    double ev = xu_ops_auto_exposure_ev(g_app.previewSource); /* 估计 */
    ui_before_change(); /* 撤销 */
    g_app.params.exposure = xu_clamp(g_app.params.exposure + ev, -5, 5); /* 叠加 */
    ui_refresh_all();
    ui_schedule_render(); /* 刷新 */
    wchar_t h[96];
    swprintf(h, 96, L"自动曝光：%+.2f EV", ev);
    ui_set_hint(h); /* 提示 */
}

/* 人脸定位。 */
static void ui_detect_face(void)
{
    if (!g_app.previewSource)
    {
        ui_set_hint(L"请先打开图片");
        return;
    } /* 校验 */
    XuRect rect;
    xu_ops_detect_face(g_app.previewSource, &rect); /* 检测 */
    g_app.face = rect; /* 保存 */
    ui_update_info(); /* 信息 */
    if (rect.empty)
    {
        ui_set_hint(L"未检测到可信人脸区域");
        MessageBoxW(g_app.hwnd, L"未检测到可信人脸。\n可尝试先提高对比度或换一张人像。", L"人脸定位", MB_OK | MB_ICONINFORMATION);
    } /* 未找到 */
    else
    {
        wchar_t h[160];
        swprintf(h, 160, L"人脸区域：%d,%d %d×%d", rect.x, rect.y, rect.w, rect.h);
        ui_set_hint(h);
        MessageBoxW(g_app.hwnd, h, L"人脸定位", MB_OK | MB_ICONINFORMATION);
    } /* 找到 */
}

/* 适应窗口。 */
void ui_fit_view(void)
{
    g_app.zoomMode = 0; /* 适应 */
    g_app.panX = g_app.panY = 0; /* 复位 */
    ui_preview_invalidate(); /* 重绘 */
    ui_update_status(L"适应窗口"); /* 提示 */
}

/* 100%。 */
void ui_actual_view(void)
{
    g_app.zoomMode = 1; /* 实际 */
    g_app.zoom = 1.0; /* 100% */
    g_app.panX = g_app.panY = 0; /* 复位 */
    ui_preview_invalidate(); /* 重绘 */
    ui_update_status(L"100%"); /* 提示 */
}

/* 全屏切换。 */
static void ui_toggle_fullscreen(void)
{
    if (!g_app.fullscreen)
    {
        /* 进入全屏 */
        g_app.fullscreen = TRUE; /* 标记 */
        SetMenu(g_app.hwnd, NULL); /* 隐藏菜单 */
        ShowWindow(g_app.toolbar, SW_HIDE); /* 隐藏工具栏 */
        ShowWindow(g_app.status, SW_HIDE); /* 隐藏状态栏 */
        ShowWindow(g_app.tab, SW_HIDE); /* 隐藏页签 */
        for (int i = 0; i < 10; ++i) if (g_app.pages[i]) ShowWindow(g_app.pages[i], SW_HIDE); /* 隐藏页面 */
        ShowWindow(g_app.filmstrip, SW_HIDE); /* 隐藏胶片条 */
        ShowWindow(g_app.histogram, SW_HIDE); /* 隐藏直方图 */
        ShowWindow(g_app.curve, SW_HIDE); /* 隐藏曲线 */
        ShowWindow(g_app.info, SW_HIDE); /* 隐藏信息 */
        SetWindowLongW(g_app.hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE); /* 无边框 */
        ShowWindow(g_app.hwnd, SW_MAXIMIZE); /* 最大化 */
    }
    else
    {
        /* 退出全屏 */
        g_app.fullscreen = FALSE; /* 标记 */
        SetWindowLongW(g_app.hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE); /* 恢复样式 */
        SetMenu(g_app.hwnd, g_app.menu); /* 恢复菜单 */
        ShowWindow(g_app.toolbar, SW_SHOW); /* 显示工具栏 */
        ShowWindow(g_app.status, SW_SHOW); /* 显示状态栏 */
        ShowWindow(g_app.tab, SW_SHOW); /* 显示页签 */
        for (int i = 0; i < 10; ++i) if (g_app.pages[i]) ShowWindow(g_app.pages[i],
                                                                    i == g_app.currentPage ? SW_SHOW : SW_HIDE);
        /* 当前页 */
        ShowWindow(g_app.filmstrip, SW_SHOW); /* 胶片条 */
        ShowWindow(g_app.histogram, SW_SHOW); /* 直方图 */
        ShowWindow(g_app.curve, SW_SHOW); /* 曲线 */
        ShowWindow(g_app.info, SW_SHOW); /* 信息 */
        ShowWindow(g_app.hwnd, SW_RESTORE); /* 恢复 */
    }
    SendMessageW(g_app.hwnd, WM_SIZE, 0, 0); /* 重排 */
    ui_preview_invalidate(); /* 重绘 */
}

/* 撤销。 */
static void ui_undo(void)
{
    if (g_app.undoCnt <= 0)
    {
        ui_set_hint(L"没有可撤销的操作");
        return;
    } /* 空 */
    g_app.redo[g_app.redoCnt++] = g_app.params; /* 当前进重做 */
    g_app.params = g_app.undo[--g_app.undoCnt]; /* 弹上一个 */
    g_app.lastUndoMs = 0; /* 允许立即入栈 */
    ui_refresh_all();
    ui_update_info();
    ui_schedule_render(); /* 刷新 */
    ui_set_hint(L"已撤销"); /* 提示 */
}

/* 重做。 */
static void ui_redo(void)
{
    if (g_app.redoCnt <= 0)
    {
        ui_set_hint(L"没有可重做的操作");
        return;
    } /* 空 */
    if (g_app.undoCnt < 256) g_app.undo[g_app.undoCnt++] = g_app.params; /* 当前进撤销 */
    g_app.params = g_app.redo[--g_app.redoCnt]; /* 弹重做 */
    g_app.lastUndoMs = 0; /* 允许入栈 */
    ui_refresh_all();
    ui_update_info();
    ui_schedule_render(); /* 刷新 */
    ui_set_hint(L"已重做"); /* 提示 */
}

/* -----------------------------------------------------------------------------
 * 页面与工具栏窗口过程
 * -------------------------------------------------------------------------- */

/* 页面窗口过程。 */
static LRESULT CALLBACK ui_page_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_HSCROLL:
        SendMessageW(g_app.hwnd, XU_WM_SLIDER, wp, lp);
        return 0; /* 转发滑块 */
    case WM_COMMAND:
        SendMessageW(g_app.hwnd, XU_WM_PAGE_CMD, wp, lp);
        return 0; /* 转发命令 */
    case WM_VSCROLL:
        ui_page_scroll(hwnd, LOWORD(wp));
        return 0; /* 页面滚动 */
    case WM_MOUSEWHEEL:
        {
            int delta = GET_WHEEL_DELTA_WPARAM(wp); /* 滚轮 */
            for (int i = 0; i < (delta > 0 ? 4 : 4); ++i) ui_page_scroll(hwnd, delta > 0 ? SB_LINEUP : SB_LINEDOWN);
            /* 滚动几行 */
            return 0;
        }
    case WM_ERASEBKGND:
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            HBRUSH b = g_app.brushPanel ? g_app.brushPanel : (HBRUSH)(COLOR_BTNFACE + 1);
            FillRect((HDC)wp, &rc, b);
            return 1; /* 面板背景 */
        }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
        {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, g_app.colorText); /* 文字 */
            SetBkColor(hdc, g_app.colorPanel); /* 背景 */
            if (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX)
            {
                SetBkColor(hdc, GetBkColor(hdc));
                return (LRESULT)(g_app.brushInput ? g_app.brushInput : g_app.brushPanel);
            } /* 输入框 */
            return (LRESULT)(g_app.brushPanel ? g_app.brushPanel : (HBRUSH)(COLOR_BTNFACE + 1)); /* 静态 */
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 工具栏窗口过程。 */
static LRESULT CALLBACK ui_toolbar_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_COMMAND:
        SendMessageW(g_app.hwnd, WM_COMMAND, wp, lp);
        return 0; /* 转发 */
    case WM_ERASEBKGND:
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            HBRUSH b = g_app.brushPanel ? g_app.brushPanel : (HBRUSH)(COLOR_BTNFACE + 1);
            FillRect((HDC)wp, &rc, b);
            return 1; /* 背景 */
        }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, g_app.colorText);
            SetBkColor(hdc, g_app.colorPanel); /* 颜色 */
            return (LRESULT)(g_app.brushPanel ? g_app.brushPanel : (HBRUSH)(COLOR_BTNFACE + 1)); /* 刷 */
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 创建菜单。 */
static void ui_build_menu(void)
{
    HMENU menu = CreateMenu(); /* 主菜单 */
    g_fileMenu = CreatePopupMenu(); /* 文件 */
    AppendMenuW(g_fileMenu, MF_STRING, CMD_OPEN, L"打开图片…\tCtrl+O"); /* 打开 */
    AppendMenuW(g_fileMenu, MF_STRING, CMD_OPEN_FOLDER, L"打开文件夹…"); /* 文件夹 */
    AppendMenuW(g_fileMenu, MF_STRING, CMD_PASTE_CLIP, L"从剪贴板粘贴"); /* 粘贴 */
    AppendMenuW(g_fileMenu, MF_SEPARATOR, 0, NULL); /* 分隔 */
    AppendMenuW(g_fileMenu, MF_STRING, CMD_SAVE, L"保存\tCtrl+S"); /* 保存 */
    AppendMenuW(g_fileMenu, MF_STRING, CMD_SAVEAS, L"另存为…"); /* 另存 */
    AppendMenuW(g_fileMenu, MF_STRING, CMD_EXPORT, L"导出…\tCtrl+E"); /* 导出 */
    AppendMenuW(g_fileMenu, MF_STRING, CMD_BATCH, L"批处理…\tCtrl+B"); /* 批处理 */
    g_app.recentMenu = CreatePopupMenu(); /* 最近 */
    AppendMenuW(g_app.recentMenu, MF_STRING | MF_GRAYED, 0, L"（空）"); /* 占位 */
    g_recentPos = GetMenuItemCount(g_fileMenu); /* 记录位置 */
    AppendMenuW(g_fileMenu, MF_POPUP, (UINT_PTR)g_app.recentMenu, L"最近文件"); /* 加入 */
    AppendMenuW(g_fileMenu, MF_SEPARATOR, 0, NULL); /* 分隔 */
    AppendMenuW(g_fileMenu, MF_STRING, CMD_EXIT, L"退出"); /* 退出 */
    HMENU edit = CreatePopupMenu(); /* 编辑 */
    AppendMenuW(edit, MF_STRING, CMD_UNDO, L"撤销\tCtrl+Z"); /* 撤销 */
    AppendMenuW(edit, MF_STRING, CMD_REDO, L"重做\tCtrl+Y"); /* 重做 */
    AppendMenuW(edit, MF_SEPARATOR, 0, NULL); /* 分隔 */
    AppendMenuW(edit, MF_STRING, CMD_COPY_SET, L"复制设置\tCtrl+Alt+C"); /* 复制 */
    AppendMenuW(edit, MF_STRING, CMD_PASTE_SET, L"粘贴设置\tCtrl+Alt+V"); /* 粘贴 */
    AppendMenuW(edit, MF_STRING, CMD_RESET_ALL, L"重置全部"); /* 重置 */
    HMENU view = CreatePopupMenu(); /* 视图 */
    AppendMenuW(view, MF_STRING, CMD_FIT, L"适应窗口\tCtrl+0"); /* 适应 */
    AppendMenuW(view, MF_STRING, CMD_ACTUAL, L"100%\tCtrl+1"); /* 100 */
    AppendMenuW(view, MF_STRING, CMD_COMPARE, L"前后对比\t\\"); /* 对比 */
    AppendMenuW(view, MF_STRING, CMD_FULLSCREEN, L"全屏\tF11"); /* 全屏 */
    HMENU tools = CreatePopupMenu(); /* 工具 */
    AppendMenuW(tools, MF_STRING, CMD_AUTO_WB, L"自动白平衡"); /* 自动 WB */
    AppendMenuW(tools, MF_STRING, CMD_AUTO_EXP, L"自动曝光"); /* 自动曝光 */
    AppendMenuW(tools, MF_STRING, CMD_FACE, L"人脸定位\tF"); /* 人脸 */
    AppendMenuW(tools, MF_STRING, CMD_SETTINGS, L"首选项…\tCtrl+,"); /* 设置 */
    HMENU help = CreatePopupMenu(); /* 帮助 */
    AppendMenuW(help, MF_STRING, CMD_SHORTCUTS, L"快捷键"); /* 快捷键 */
    AppendMenuW(help, MF_STRING, CMD_ABOUT, L"关于"); /* 关于 */
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)g_fileMenu, L"文件"); /* 加入 */
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)edit, L"编辑"); /* 编辑 */
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)view, L"视图"); /* 视图 */
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)tools, L"工具"); /* 工具 */
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)help, L"帮助"); /* 帮助 */
    g_app.menu = menu; /* 保存 */
    SetMenu(g_app.hwnd, menu); /* 设置 */
}

/* 创建工具栏。 */
static void ui_build_toolbar(void)
{
    g_app.toolbar = CreateWindowExW(0, XU_TOOLBAR_CLASS, L"", WS_CHILD | WS_VISIBLE, 0, 0, 100, 38, g_app.hwnd, NULL,
                                    g_app.inst, NULL); /* 容器 */
    static const struct
    {
        const wchar_t* text;
        int id;
    } buttons[] = {
            {L"打开", CMD_OPEN}, {L"保存", CMD_SAVE}, {L"导出", CMD_EXPORT}, {L"批处理", CMD_BATCH},
            {L"撤销", CMD_UNDO}, {L"重做", CMD_REDO}, {L"对比", CMD_COMPARE}, {L"适应", CMD_FIT},
            {L"100%", CMD_ACTUAL}, {L"吸管", CMD_PICK}, {L"人脸", CMD_FACE}, {L"关于", CMD_ABOUT}
        }; /* 按钮表 */
    int x = 6; /* 起始 X */
    for (size_t i = 0; i < _countof(buttons); ++i)
    {
        /* 创建按钮 */
        HWND b = CreateWindowExW(0, L"BUTTON", buttons[i].text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 x, 4, 58, 28, g_app.toolbar, (HMENU)(INT_PTR)buttons[i].id, g_app.inst, NULL); /* 按钮 */
        ui_font(b); /* 字体 */
        x += 60; /* 下移 */
    }
    HWND label = CreateWindowExW(0, L"STATIC", L"主题", WS_CHILD | WS_VISIBLE | SS_LEFT, x + 6, 8, 36, 20, g_app.toolbar,
                                 NULL, g_app.inst, NULL); /* 标签 */
    ui_font(label); /* 字体 */
    g_app.themeCombo = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                       x + 44, 6, 130, 240, g_app.toolbar, (HMENU)(INT_PTR)CMD_THEME, g_app.inst,
                                       NULL); /* 主题下拉 */
    ui_font(g_app.themeCombo); /* 字体 */
    static const wchar_t* themes[8] = {
        L"透明浅玻璃", L"午夜深玻璃", L"简约浅玻璃", L"玫瑰晨光",
        L"森林翡翠", L"极简纯白", L"极简深空", L"蓝紫霓虹"
    }; /* 名称 */
    for (int i = 0; i < 8; ++i) SendMessageW(g_app.themeCombo, CB_ADDSTRING, 0, (LPARAM)themes[i]); /* 添加 */
    SendMessageW(g_app.themeCombo, CB_SETCURSEL, xu_clamp_i(g_app.settings.theme, 0, 7), 0); /* 初值 */
}

/* -----------------------------------------------------------------------------
 * 页面命令分发
 * -------------------------------------------------------------------------- */

/* 处理页面转发来的命令。 */
static void ui_handle_page_command(WPARAM wp, LPARAM lp)
{
    int id = LOWORD(wp); /* 控件 ID */
    int code = HIWORD(wp); /* 通知码 */
    HWND ctl = (HWND)lp; /* 控件 */
    if (g_app.applying) return; /* 程序化刷新 */
    if (code == EN_CHANGE)
    {
        /* 文本变化 */
        for (int i = 0; i < g_app.textCount; ++i) if (g_app.texts[i].edit == ctl)
        {
            GetWindowTextW(ctl, g_app.texts[i].target, g_app.texts[i].cap);
            ui_param_changed();
            return;
        } /* 同步 */
        return; /* 未知 */
    }
    if (code == CBN_SELCHANGE)
    {
        /* 下拉变化 */
        int sel = (int)SendMessageW(ctl, CB_GETCURSEL, 0, 0); /* 选中 */
        if (id == CMD_FILM)
        {
            /* 胶片 */
            const XuFilmProfile* f = xu_film_at(sel);
            if (f)
            {
                ui_before_change();
                xu_wide_copy(g_app.params.filmStock, 64, f->id);
                ui_update_info();
                ui_schedule_render();
            }
            return;
        }
        if (id == CMD_PRINT)
        {
            /* 相纸 */
            const XuPrintProfile* p = xu_print_at(sel);
            if (p)
            {
                ui_before_change();
                xu_wide_copy(g_app.params.printStock, 64, p->id);
                ui_update_info();
                ui_schedule_render();
            }
            return;
        }
        if (id == CMD_COLORSPACE)
        {
            /* 色彩空间 */
            static const wchar_t* spaces[5] = {L"sRGB", L"AdobeRGB", L"ProPhoto", L"DisplayP3", L"Rec2020"};
            if (sel >= 0 && sel < 5)
            {
                ui_before_change();
                xu_wide_copy(g_app.params.colorSpace, 32, spaces[sel]);
                ui_schedule_render();
            }
            return;
        }
        for (int i = 0; i < g_app.comboCount; ++i) if (g_app.combos[i].combo == ctl)
        {
            ui_before_change();
            *g_app.combos[i].target = sel;
            ui_update_info();
            ui_schedule_render();
            return;
        } /* 通用 */
        return; /* 未知 */
    }
    if (code == LBN_DBLCLK)
    {
        /* 列表双击 */
        if (ctl == g_recentList)
        {
            /* 最近文件 */
            int sel = (int)SendMessageW(ctl, LB_GETCURSEL, 0, 0);
            if (sel < 0) return; /* 选中 */
            wchar_t path[XU_MAX_PATH];
            SendMessageW(ctl, LB_GETTEXT, sel, (LPARAM)path); /* 路径 */
            wchar_t* one[1] = {path};
            ui_open_paths(one, 1); /* 打开 */
        }
        else if (ctl == g_presetList)
        {
            /* 预设 */
            ui_apply_selected_preset(); /* 套用 */
        }
        return; /* 完成 */
    }
    if (code == BN_CLICKED)
    {
        /* 按钮/复选 */
        for (int i = 0; i < g_app.checkCount; ++i)
            if (g_app.checks[i].box == ctl)
            {
                /* 复选 */
                BOOL v = SendMessageW(ctl, BM_GETCHECK, 0, 0) == BST_CHECKED; /* 状态 */
                ui_before_change();
                *g_app.checks[i].target = v;
                ui_update_info();
                ui_schedule_render();
                return; /* 应用 */
            }
        switch (id)
        {
        /* 普通按钮 */
        case CMD_OPEN: ui_open_file_dialog();
            break;
        case CMD_OPEN_FOLDER: ui_open_folder(g_app.hwnd);
            break;
        case CMD_PASTE_CLIP: ui_paste_clipboard();
            break;
        case CMD_AUTO_WB: ui_auto_wb();
            break;
        case CMD_AUTO_EXP: ui_auto_exposure();
            break;
        case CMD_RESET_ALL: ui_before_change();
            xu_params_default(&g_app.params);
            ui_refresh_all();
            ui_update_info();
            ui_schedule_render();
            ui_set_hint(L"已重置全部参数");
            break;
        case CMD_COPY_SET: g_app.clip = g_app.params;
            g_app.hasClip = TRUE;
            ui_set_hint(L"已复制当前设置");
            break;
        case CMD_PASTE_SET: if (g_app.hasClip)
            {
                ui_before_change();
                g_app.params = g_app.clip;
                ui_refresh_all();
                ui_update_info();
                ui_schedule_render();
                ui_set_hint(L"已粘贴设置");
            }
            break;
        case CMD_CURVE_RESET: ui_before_change();
            xu_curve_set_reset(&g_app.params.curve);
            ui_refresh_all();
            ui_schedule_render();
            break;
        case CMD_ROT_L: ui_before_change();
            g_app.params.quarterTurns = (g_app.params.quarterTurns + 3) % 4;
            ui_refresh_all();
            ui_schedule_render();
            break;
        case CMD_ROT_R: ui_before_change();
            g_app.params.quarterTurns = (g_app.params.quarterTurns + 1) % 4;
            ui_refresh_all();
            ui_schedule_render();
            break;
        case CMD_DUO_SHADOW: ui_pick_color(g_app.hwnd, &g_app.params.duotoneShadow, L"双色调暗部");
            break;
        case CMD_DUO_HIGH: ui_pick_color(g_app.hwnd, &g_app.params.duotoneHighlight, L"双色调亮部");
            break;
        case CMD_WM_COLOR: ui_pick_color(g_app.hwnd, &g_app.params.wmColor, L"水印颜色");
            break;
        case CMD_WM_IMAGE:
            {
                OPENFILENAMEW ofn;
                wchar_t path[XU_MAX_PATH];
                path[0] = 0;
                static wchar_t filter[] = L"图片\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0所有文件\0*.*\0\0"; /* 过滤 */
                memset(&ofn, 0, sizeof(ofn));
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = g_app.hwnd;
                ofn.lpstrFilter = filter;
                ofn.lpstrFile = path;
                ofn.nMaxFile = XU_MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST; /* 参数 */
                if (GetOpenFileNameW(&ofn))
                {
                    ui_before_change();
                    xu_wide_copy(g_app.params.wmImagePath, XU_MAX_PATH, path);
                    ui_schedule_render();
                } /* 设置 */
            }
            break;
        case CMD_PRESET_APPLY: ui_apply_selected_preset();
            break;
        case CMD_PRESET_SAVE: ui_save_preset_dialog();
            break;
        case CMD_PRESET_DELETE: ui_delete_preset();
            break;
        case CMD_PRESET_IMPORT: ui_import_preset();
            break;
        case CMD_PRESET_EXPORT: ui_export_preset();
            break;
        }
        return; /* 完成 */
    }
}

/* 处理滑块。 */
static void ui_handle_slider(WPARAM wp, LPARAM lp)
{
    (void)wp; /* 未用 */
    HWND bar = (HWND)lp; /* 滑块 */
    if (!bar || g_app.applying) return; /* 保护 */
    for (int i = 0; i < g_app.sliderCount; ++i)
    {
        /* 查找 */
        XuSliderBind* b = &g_app.sliders[i]; /* 绑定 */
        if (b->bar != bar) continue; /* 不匹配 */
        int pos = (int)SendMessageW(bar, TBM_GETPOS, 0, 0); /* 位置 */
        double v = b->min + pos * b->step; /* 数值 */
        if (b->intTarget)
        {
            /* 整数目标 */
            int iv = xu_round_i(v); /* 取整 */
            if (iv == *b->intTarget) return; /* 没变化 */
            ui_before_change(); /* 撤销 */
            *b->intTarget = iv; /* 写入 */
        }
        else
        {
            if (fabs(v - *b->target) < 1e-12) return; /* 没变化 */
            ui_before_change(); /* 撤销 */
            *b->target = v; /* 写入 */
        }
        wchar_t text[32];
        swprintf(text, 32, L"%.*f", b->decimals, v);
        SetWindowTextW(b->valueLabel, text); /* 更新标签 */
        ui_update_info(); /* 信息 */
        ui_schedule_render(); /* 渲染 */
        return; /* 完成 */
    }
}

/* -----------------------------------------------------------------------------
 * 主窗口
 * -------------------------------------------------------------------------- */

/* 布局。 */
static void ui_layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc); /* 客户区 */
    int w = rc.right - rc.left, h = rc.bottom - rc.top; /* 尺寸 */
    int menuH = GetSystemMetrics(SM_CYMENU); /* 菜单高度 */
    int toolbarH = g_app.fullscreen ? 0 : 38; /* 工具栏 */
    int statusH = g_app.fullscreen ? 0 : 26; /* 状态栏 */
    int leftW = g_app.fullscreen ? 0 : 352; /* 左栏 */
    int rightW = g_app.fullscreen ? 0 : 300; /* 右栏 */
    int filmH = g_app.fullscreen ? 0 : 112; /* 胶片条 */
    if (!g_app.fullscreen)
    {
        /* 普通模式 */
        MoveWindow(g_app.toolbar, 0, menuH, w, toolbarH, TRUE); /* 工具栏 */
        MoveWindow(g_app.tab, 4, menuH + toolbarH, leftW - 8, 62, TRUE); /* 页签条 */
        int py = menuH + toolbarH + 62; /* 页面顶部 */
        for (int i = 0; i < 10; ++i) if (g_app.pages[i]) MoveWindow(g_app.pages[i], 4, py, leftW - 8,
                                                                    h - py - statusH - 4, TRUE); /* 页面 */
        int cy = menuH + toolbarH; /* 中央顶部 */
        int ch = h - cy - statusH; /* 中央高度 */
        MoveWindow(g_app.preview, leftW, cy, w - leftW - rightW, ch - filmH, TRUE); /* 预览 */
        MoveWindow(g_app.filmstrip, leftW, cy + ch - filmH, w - leftW - rightW, filmH, TRUE); /* 胶片条 */
        int rx = w - rightW + 6; /* 右栏 X */
        MoveWindow(g_app.histogram, rx, cy + 6, rightW - 12, 160, TRUE); /* 直方图 */
        MoveWindow(g_app.curve, rx, cy + 174, rightW - 12, 230, TRUE); /* 曲线 */
        MoveWindow(g_app.info, rx, cy + 412, rightW - 12, ch - 418, TRUE); /* 信息 */
        MoveWindow(g_app.status, 0, h - statusH, w, statusH, TRUE); /* 状态 */
    }
    else
    {
        /* 全屏 */
        MoveWindow(g_app.preview, 0, 0, w, h, TRUE); /* 预览满屏 */
    }
    if (g_app.status)
    {
        /* 状态栏分栏 */
        int parts[5] = {260, 520, 680, 850, -1}; /* 宽度 */
        SendMessageW(g_app.status, SB_SETPARTS, 5, (LPARAM)parts); /* 设置 */
    }
}

/* 自绘页签条窗口过程：两行五列，顺序固定。 */
static LRESULT CALLBACK ui_tabstrip_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1; /* 自己画 */
    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps); /* 开始 */
            RECT rc;
            GetClientRect(hwnd, &rc); /* 客户区 */
            HBRUSH bg = CreateSolidBrush(g_app.colorBack);
            FillRect(hdc, &rc, bg);
            DeleteObject(bg); /* 背景 */
            static const wchar_t* titles[10] = {
                L"导入", L"快速", L"胶片", L"明暗", L"颜色", L"细节", L"特效", L"几何", L"视觉", L"预设"
            }; /* 标题 */
            int colW = (rc.right - rc.left - 8) / 5; /* 列宽 */
            int rowH = (rc.bottom - rc.top - 8) / 2; /* 行高 */
            if (colW < 10) colW = 10;
            if (rowH < 10) rowH = 10; /* 保护 */
            for (int i = 0; i < 10; ++i)
            {
                /* 逐项 */
                int col = i % 5, row = i / 5; /* 行列 */
                RECT ir = {
                    4 + col * colW, 4 + row * rowH, 4 + (col + 1) * colW - 2, 4 + (row + 1) * rowH - 2
                }; /* 项矩形 */
                int selected = (i == g_app.currentPage); /* 是否选中 */
                COLORREF fill = selected ? g_app.colorAccent : g_app.colorPanel; /* 背景 */
                HBRUSH b = CreateSolidBrush(fill);
                FillRect(hdc, &ir, b);
                DeleteObject(b); /* 填充 */
                HPEN pen = CreatePen(PS_SOLID, 1, selected ? g_app.colorAccent : RGB(70, 76, 90)); /* 边框 */
                HGDIOBJ op = SelectObject(hdc, pen);
                HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH)); /* 选入 */
                Rectangle(hdc, ir.left, ir.top, ir.right, ir.bottom); /* 边框 */
                SelectObject(hdc, op);
                SelectObject(hdc, ob);
                DeleteObject(pen); /* 清理 */
                SetBkMode(hdc, TRANSPARENT); /* 透明 */
                SetTextColor(hdc, selected ? RGB(255, 255, 255) : g_app.colorText); /* 文字色 */
                DrawTextW(hdc, titles[i], -1, &ir, DT_CENTER | DT_VCENTER | DT_SINGLELINE); /* 标题 */
            }
            EndPaint(hwnd, &ps); /* 结束 */
            return 0;
        }
    case WM_LBUTTONDOWN:
        {
            RECT rc;
            GetClientRect(hwnd, &rc); /* 客户区 */
            int colW = (rc.right - rc.left - 8) / 5;
            if (colW < 10) colW = 10; /* 列宽 */
            int rowH = (rc.bottom - rc.top - 8) / 2;
            if (rowH < 10) rowH = 10; /* 行高 */
            int col = (LOWORD(lp) - 4) / colW, row = (HIWORD(lp) - 4) / rowH; /* 行列 */
            if (col >= 0 && col < 5 && row >= 0 && row < 2) ui_page_activate(row * 5 + col); /* 激活 */
            return 0;
        }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT)
        {
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return TRUE;
        } /* 手形 */
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 主窗口过程。 */
static LRESULT CALLBACK ui_main_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
        g_app.hwnd = hwnd; /* 保存 */
        ui_build_menu(); /* 菜单 */
        ui_build_toolbar(); /* 工具栏 */
        g_app.tab = CreateWindowExW(0, XU_TABSTRIP_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                    4, 40, 344, 62, hwnd, (HMENU)6000, g_app.inst, NULL); /* 自绘页签条 */
        ui_create_pages(); /* 页面 */
        g_app.preview = CreateWindowExW(0, XU_PREVIEW_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                        350, 40, 600, 500, hwnd, (HMENU)6001, g_app.inst, NULL); /* 预览 */
        g_app.filmstrip = CreateWindowExW(0, XU_FILMSTRIP_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                          350, 540, 600, 112, hwnd, (HMENU)6002, g_app.inst, NULL); /* 胶片条 */
        g_app.histogram = CreateWindowExW(0, XU_HIST_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                          960, 40, 288, 160, hwnd, (HMENU)6003, g_app.inst, NULL); /* 直方图 */
        g_app.curve = CreateWindowExW(0, XU_CURVE_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                      960, 208, 288, 230, hwnd, (HMENU)6004, g_app.inst, NULL); /* 曲线 */
        g_app.info = CreateWindowExW(0, L"STATIC", L"未打开图片", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                     960, 446, 288, 200, hwnd, (HMENU)6005, g_app.inst, NULL); /* 信息 */
        ui_font(g_app.info); /* 字体 */
        g_app.status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                       0, 0, 0, 0, hwnd, (HMENU)6006, g_app.inst, NULL); /* 状态栏 */
        DragAcceptFiles(hwnd, TRUE); /* 接受拖放 */
        ui_refresh_recent(); /* 最近 */
        ui_apply_theme(); /* 主题 */
        ui_layout(hwnd); /* 布局 */
        ui_update_status(L"就绪"); /* 状态 */
        SetFocus(g_app.preview); /* 焦点给预览 */
        return 0;
    case WM_SIZE:
        if (g_app.tab) ui_layout(hwnd); /* 布局 */
        return 0;
    case WM_GETMINMAXINFO:
        {
            MINMAXINFO* mm = (MINMAXINFO*)lp; /* 信息 */
            mm->ptMinTrackSize.x = 1100; /* 最小宽 */
            mm->ptMinTrackSize.y = 700; /* 最小高 */
            return 0;
        }
    case WM_NOTIFY:
        {
            return 0; /* 页签改为自绘，不再有通知 */
        }
    case WM_DROPFILES:
        {
            HDROP drop = (HDROP)wp; /* 拖放 */
            UINT count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0); /* 数量 */
            if (count > XU_MAX_FILES) count = XU_MAX_FILES; /* 限制 */
            wchar_t** list = (wchar_t**)calloc(count ? count : 1, sizeof(wchar_t*)); /* 列表 */
            if (list)
            {
                for (UINT i = 0; i < count; ++i)
                {
                    wchar_t* p = (wchar_t*)malloc(XU_MAX_PATH * sizeof(wchar_t));
                    if (p)
                    {
                        DragQueryFileW(drop, i, p, XU_MAX_PATH);
                        list[i] = p;
                    }
                } /* 取路径 */
                ui_open_paths(list, (int)count); /* 打开 */
                for (UINT i = 0; i < count; ++i) free(list[i]);
                free(list); /* 释放 */
            }
            DragFinish(drop); /* 完成 */
            return 0;
        }
    case XU_WM_SLIDER:
        ui_handle_slider(wp, lp);
        return 0; /* 滑块 */
    case XU_WM_PAGE_CMD:
        ui_handle_page_command(wp, lp);
        return 0; /* 页面命令 */
    case XU_WM_RENDER_DONE:
        ui_render_done();
        return 0; /* 渲染完成 */
    case WM_TIMER:
        if (wp == XU_TIMER_RENDER)
        {
            KillTimer(hwnd, XU_TIMER_RENDER);
            ui_request_render();
        } /* 防抖到点 */
        return 0;
    case WM_HSCROLL:
        ui_handle_slider(wp, lp);
        return 0; /* 主窗口内滑块（极少） */
    case WM_COMMAND:
        {
            int id = LOWORD(wp); /* 命令 */
            int code = HIWORD(wp); /* 通知码 */
            if (code == CBN_SELCHANGE && id == CMD_THEME)
            {
                /* 主题切换 */
                int sel = (int)SendMessageW(g_app.themeCombo, CB_GETCURSEL, 0, 0); /* 选中 */
                g_app.settings.theme = sel;
                ui_apply_theme();
                xu_settings_save(&g_app.settings);
                return 0; /* 应用保存 */
            }
            switch (id)
            {
            /* 主命令 */
            case CMD_OPEN: ui_open_file_dialog();
                break;
            case CMD_OPEN_FOLDER: ui_open_folder(hwnd);
                break;
            case CMD_PASTE_CLIP: ui_paste_clipboard();
                break;
            case CMD_SAVE: ui_save_image(FALSE);
                break;
            case CMD_SAVEAS: ui_save_image(TRUE);
                break;
            case CMD_EXPORT: ui_run_export(hwnd);
                break;
            case CMD_BATCH: ui_run_batch(hwnd);
                break;
            case CMD_EXIT: DestroyWindow(hwnd);
                break;
            case CMD_UNDO: ui_undo();
                break;
            case CMD_REDO: ui_redo();
                break;
            case CMD_COPY_SET: g_app.clip = g_app.params;
                g_app.hasClip = TRUE;
                ui_set_hint(L"已复制当前设置");
                break;
            case CMD_PASTE_SET: if (g_app.hasClip)
                {
                    ui_before_change();
                    g_app.params = g_app.clip;
                    ui_refresh_all();
                    ui_update_info();
                    ui_schedule_render();
                    ui_set_hint(L"已粘贴设置");
                }
                break;
            case CMD_RESET_ALL: ui_before_change();
                xu_params_default(&g_app.params);
                ui_refresh_all();
                ui_update_info();
                ui_schedule_render();
                ui_set_hint(L"已重置全部参数");
                break;
            case CMD_FIT: ui_fit_view();
                break;
            case CMD_ACTUAL: ui_actual_view();
                break;
            case CMD_COMPARE: g_app.compare = !g_app.compare;
                ui_preview_invalidate();
                ui_set_hint(g_app.compare ? L"对比模式：左原图 / 右效果" : L"普通模式");
                break;
            case CMD_FULLSCREEN: ui_toggle_fullscreen();
                break;
            case CMD_AUTO_WB: ui_auto_wb();
                break;
            case CMD_AUTO_EXP: ui_auto_exposure();
                break;
            case CMD_FACE: ui_detect_face();
                break;
            case CMD_SETTINGS: ui_run_settings(hwnd);
                break;
            case CMD_SHORTCUTS: ui_shortcuts(hwnd);
                break;
            case CMD_ABOUT: ui_about(hwnd);
                break;
            case CMD_ZOOM_IN:
                {
                    POINT pt;
                    GetCursorPos(&pt);
                    ScreenToClient(g_app.preview, &pt);
                    ui_zoom_by(1.25, pt);
                }
                break;
            case CMD_ZOOM_OUT:
                {
                    POINT pt;
                    GetCursorPos(&pt);
                    ScreenToClient(g_app.preview, &pt);
                    ui_zoom_by(0.8, pt);
                }
                break;
            case CMD_PREV: if (g_app.index > 0) ui_open_index(g_app.index - 1);
                break;
            case CMD_NEXT: if (g_app.index + 1 < g_app.fileCount) ui_open_index(g_app.index + 1);
                break;
            case CMD_PICK: g_app.pick = !g_app.pick;
                ui_set_hint(g_app.pick ? L"吸管模式：点击画面中性灰区域" : L"普通模式");
                ui_preview_invalidate();
                break;
            default:
                if (id >= CMD_RECENT_BASE && id < CMD_RECENT_BASE + 12)
                {
                    /* 最近文件 */
                    int idx = id - CMD_RECENT_BASE;
                    if (idx >= 0 && idx < g_app.settings.recentCount)
                    {
                        wchar_t* one[1] = {g_app.settings.recent[idx]};
                        ui_open_paths(one, 1);
                    } /* 打开 */
                }
                break;
            }
            return 0;
        }
    case WM_KEYDOWN:
        {
            HWND focus = GetFocus(); /* 焦点 */
            if (focus == g_app.preview || focus == hwnd)
            {
                /* 只在预览/主窗口时处理 */
                if (wp == 'W')
                {
                    g_app.pick = !g_app.pick;
                    ui_preview_invalidate();
                    ui_set_hint(g_app.pick ? L"吸管模式" : L"普通模式");
                }
                else if (wp == 'F') ui_detect_face(); /* 人脸 */
                else if (wp == VK_OEM_5)
                {
                    g_app.compare = !g_app.compare;
                    ui_preview_invalidate();
                } /* 对比 */
                else if (wp == VK_LEFT) { if (g_app.index > 0) ui_open_index(g_app.index - 1); } /* 上一张 */
                else if (wp == VK_RIGHT)
                {
                    if (g_app.index + 1 < g_app.fileCount) ui_open_index(g_app.index + 1);
                } /* 下一张 */
            }
            return 0;
        }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
        {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, g_app.colorText); /* 文字 */
            SetBkColor(hdc, g_app.colorPanel); /* 背景 */
            if (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX) return (LRESULT)(
                g_app.brushInput ? g_app.brushInput : g_app.brushPanel); /* 输入 */
            return (LRESULT)(g_app.brushPanel ? g_app.brushPanel : (HBRUSH)(COLOR_BTNFACE + 1)); /* 静态 */
        }
    case WM_ERASEBKGND:
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            HBRUSH b = g_app.brushBack ? g_app.brushBack : (HBRUSH)(COLOR_BTNFACE + 1);
            FillRect((HDC)wp, &rc, b);
            return 1; /* 背景 */
        }
    case WM_CLOSE:
        DestroyWindow(hwnd); /* 关闭 */
        return 0;
    case WM_DESTROY:
        g_app.settings.windowW = 1360;
        g_app.settings.windowH = 860; /* 默认 */
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            g_app.settings.windowW = rc.right;
            g_app.settings.windowH = rc.bottom;
        } /* 实际尺寸 */
        xu_settings_save(&g_app.settings); /* 保存 */
        PostQuitMessage(0); /* 退出 */
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* -----------------------------------------------------------------------------
 * 启动与清理
 * -------------------------------------------------------------------------- */

/* 清理资源。 */
static void ui_cleanup(void)
{
    InterlockedExchange(&g_app.renderStop, 1); /* 停止线程 */
    if (g_app.renderEvent) SetEvent(g_app.renderEvent); /* 唤醒 */
    if (g_app.renderThread)
    {
        WaitForSingleObject(g_app.renderThread, 3000);
        CloseHandle(g_app.renderThread);
        g_app.renderThread = NULL;
    } /* 等待 */
    if (g_app.requestSrc)
    {
        xu_image_unref(g_app.requestSrc);
        g_app.requestSrc = NULL;
    } /* 请求源 */
    if (g_workerResult)
    {
        xu_image_unref(g_workerResult);
        g_workerResult = NULL;
    } /* 临时结果 */
    if (g_app.hbmResult) DeleteObject(g_app.hbmResult); /* 结果位图 */
    if (g_app.hbmSource) DeleteObject(g_app.hbmSource); /* 原图位图 */
    if (g_app.source) xu_image_unref(g_app.source); /* 原图 */
    if (g_app.previewSource) xu_image_unref(g_app.previewSource); /* 预览 */
    if (g_app.result) xu_image_unref(g_app.result); /* 结果 */
    for (int i = 0; i < XU_MAX_FILES; ++i) if (g_app.thumbs[i]) xu_image_unref(g_app.thumbs[i]); /* 缩略图 */
    if (g_app.accel) DestroyAcceleratorTable(g_app.accel); /* 快捷键 */
    if (g_app.font) DeleteObject(g_app.font); /* 字体 */
    if (g_app.fontBold) DeleteObject(g_app.fontBold); /* 粗体 */
    if (g_app.brushBack) DeleteObject(g_app.brushBack); /* 刷 */
    if (g_app.brushPanel) DeleteObject(g_app.brushPanel);
    if (g_app.brushInput) DeleteObject(g_app.brushInput);
    DeleteCriticalSection(&g_app.renderCs); /* 锁 */
    if (g_app.renderEvent) CloseHandle(g_app.renderEvent); /* 事件 */
}

/* 启动主界面。 */
int xu_ui_run(HINSTANCE inst, const wchar_t* initialFile)
{
    memset(&g_app, 0, sizeof(g_app)); /* 清零 */
    g_app.inst = inst; /* 实例 */
    xu_settings_load(&g_app.settings); /* 设置 */
    g_app.settings.theme = xu_clamp_i(g_app.settings.theme, 0, 7); /* 主题范围 */
    g_app.settings.previewEdge = xu_clamp_i(g_app.settings.previewEdge, 400, 3200); /* 预览 */
    g_app.settings.undoLevels = xu_clamp_i(g_app.settings.undoLevels, 5, 200); /* 撤销 */
    xu_params_default(&g_app.params); /* 默认参数 */
    g_app.curveChannel = 0; /* 主曲线 */
    g_app.zoomMode = 0;
    g_app.zoom = 1.0; /* 适应 */
    g_app.renderEvent = CreateEventW(NULL, FALSE, FALSE, NULL); /* 事件 */
    InitializeCriticalSection(&g_app.renderCs); /* 锁 */
    /* 字体与刷。 */
    g_app.font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                             L"Microsoft YaHei"); /* 正文 */
    g_app.fontBold = CreateFontW(-15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                                 L"Microsoft YaHei"); /* 标题 */
    g_app.colorBack = XU_THEME_BACK[g_app.settings.theme];
    g_app.colorPanel = XU_THEME_PANEL[g_app.settings.theme]; /* 颜色 */
    g_app.colorText = XU_THEME_TEXT[g_app.settings.theme];
    g_app.colorAccent = XU_THEME_ACCENT[g_app.settings.theme]; /* 颜色 */
    g_app.brushBack = CreateSolidBrush(g_app.colorBack); /* 背景刷 */
    g_app.brushPanel = CreateSolidBrush(g_app.colorPanel); /* 面板刷 */
    g_app.brushInput = CreateSolidBrush(RGB(40, 46, 58)); /* 输入刷 */
    /* 公共控件。 */
    INITCOMMONCONTROLSEX ic;
    ic.dwSize = sizeof(ic);
    ic.dwICC = ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&ic); /* 初始化 */
    /* 注册窗口类。 */
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); /* 基本 */
    wc.hbrBackground = NULL;
    wc.lpfnWndProc = ui_main_proc;
    wc.lpszClassName = XU_MAIN_CLASS;
    wc.hIcon = LoadIconW(NULL, IDI_APPLICATION); /* 主窗口 */
    RegisterClassW(&wc);
    wc.lpfnWndProc = ui_page_proc;
    wc.lpszClassName = XU_PAGE_CLASS;
    RegisterClassW(&wc); /* 页面 */
    wc.lpfnWndProc = ui_tabstrip_proc;
    wc.lpszClassName = XU_TABSTRIP_CLASS;
    RegisterClassW(&wc); /* 页签条 */
    wc.lpfnWndProc = ui_toolbar_proc;
    wc.lpszClassName = XU_TOOLBAR_CLASS;
    RegisterClassW(&wc); /* 工具栏 */
    ui_register_paint_classes(inst); /* 自绘控件 */
    /* 窗口尺寸。 */
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0); /* 工作区 */
    int ww = xu_clamp_i(g_app.settings.windowW, 1100, work.right - work.left - 10); /* 宽 */
    int wh = xu_clamp_i(g_app.settings.windowH, 700, work.bottom - work.top - 10); /* 高 */
    RECT wr = {0, 0, ww, wh};
    AdjustWindowRectEx(&wr, WS_OVERLAPPEDWINDOW, TRUE, 0); /* 含边框 */
    HWND hwnd = CreateWindowExW(0, XU_MAIN_CLASS, L"光影工坊 XuVision Studio · 纯 C / Win32 版 · 徐某",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left,
                                wr.bottom - wr.top,
                                NULL, NULL, inst, NULL); /* 创建 */
    if (!hwnd)
    {
        ui_cleanup();
        return 0;
    } /* 失败 */
    g_app.hwnd = hwnd; /* 保存 */
    /* 快捷键：只放 Ctrl 组合与 F11，避免和编辑框字母冲突。 */
    ACCEL acc[16];
    int n = 0; /* 表 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = 'O';
    acc[n].cmd = CMD_OPEN;
    ++n; /* 打开 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = 'S';
    acc[n].cmd = CMD_SAVE;
    ++n; /* 保存 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = 'E';
    acc[n].cmd = CMD_EXPORT;
    ++n; /* 导出 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = 'B';
    acc[n].cmd = CMD_BATCH;
    ++n; /* 批处理 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = 'Z';
    acc[n].cmd = CMD_UNDO;
    ++n; /* 撤销 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = 'Y';
    acc[n].cmd = CMD_REDO;
    ++n; /* 重做 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = '0';
    acc[n].cmd = CMD_FIT;
    ++n; /* 适应 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = '1';
    acc[n].cmd = CMD_ACTUAL;
    ++n; /* 100 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = VK_OEM_PLUS;
    acc[n].cmd = CMD_ZOOM_IN;
    ++n; /* 放大 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = VK_OEM_MINUS;
    acc[n].cmd = CMD_ZOOM_OUT;
    ++n; /* 缩小 */
    acc[n].fVirt = FCONTROL | FVIRTKEY;
    acc[n].key = VK_OEM_COMMA;
    acc[n].cmd = CMD_SETTINGS;
    ++n; /* 设置 */
    acc[n].fVirt = FCONTROL | FALT | FVIRTKEY;
    acc[n].key = 'C';
    acc[n].cmd = CMD_COPY_SET;
    ++n; /* 复制设置 */
    acc[n].fVirt = FCONTROL | FALT | FVIRTKEY;
    acc[n].key = 'V';
    acc[n].cmd = CMD_PASTE_SET;
    ++n; /* 粘贴设置 */
    acc[n].fVirt = FVIRTKEY;
    acc[n].key = VK_F11;
    acc[n].cmd = CMD_FULLSCREEN;
    ++n; /* 全屏 */
    g_app.accel = CreateAcceleratorTableW(acc, n); /* 创建 */
    /* 渲染线程。 */
    g_app.renderThread = CreateThread(NULL, 0, ui_render_thread, NULL, 0, NULL); /* 创建 */
    ShowWindow(hwnd, SW_SHOW); /* 显示 */
    UpdateWindow(hwnd); /* 刷新 */
    ui_refresh_recent(); /* 最近 */
    if (initialFile && *initialFile)
    {
        wchar_t* one[1] = {(wchar_t*)initialFile};
        ui_open_paths(one, 1);
    } /* 初始文件 */
    xu_log(L"界面启动完成"); /* 日志 */
    MSG msg; /* 消息 */
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        /* 主循环 */
        if (!TranslateAcceleratorW(hwnd, g_app.accel, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        } /* 快捷键优先 */
    }
    ui_cleanup(); /* 清理 */
    return (int)msg.wParam; /* 返回 */
}