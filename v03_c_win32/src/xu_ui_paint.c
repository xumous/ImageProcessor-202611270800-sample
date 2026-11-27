/* =============================================================================
 * xu_ui_paint.c —— 自绘控件：预览、胶片条、直方图、RGB 曲线
 * 作者：徐某
 * Win32 自带的控件画不出摄影师想要的质感，徐某干脆全部 OnPaint 手画：
 * 预览用 StretchBlt（HALFTONE），直方图画折线，曲线编辑器支持增删拖点。
 * 所有绘制都先画到内存 DC，再 BitBlt 上屏，窗口拖动也不闪。
 * ========================================================================== */
#include "xu_ui_internal.h"

/* 预览窗口的拖动状态。 */
static BOOL g_previewPanning = FALSE; /* 是否正在平移 */
static POINT g_previewLast = {0, 0}; /* 上次鼠标位置 */
/* 曲线编辑器的拖动状态。 */
static int g_curveDrag = -1; /* 正在拖的点下标，-1 表示没有 */

/* 计算某张图在预览区的目标矩形（含缩放与平移）。 */
static void xu_preview_dest(const XuImage* img, HWND hwnd, int* dx, int* dy, int* dw, int* dh, double* outZoom)
{
    RECT rc;
    GetClientRect(hwnd, &rc); /* 客户区 */
    int cw = rc.right - rc.left, ch = rc.bottom - rc.top; /* 宽高 */
    if (cw < 16) cw = 16;
    if (ch < 16) ch = 16; /* 最小 */
    int areaW = cw - 16, areaH = ch - 16; /* 留边 */
    double z = g_app.zoom; /* 当前缩放 */
    if (g_app.zoomMode == 0 && img)
    {
        /* 适应窗口 */
        double zx = (double)areaW / img->w; /* 横向比例 */
        double zy = (double)areaH / img->h; /* 纵向比例 */
        z = zx < zy ? zx : zy; /* 取小 */
        if (z > 4.0) z = 4.0; /* 上限 */
    }
    if (z < 0.02) z = 0.02; /* 下限 */
    if (outZoom) *outZoom = z; /* 输出缩放 */
    int w = img ? (int)(img->w * z) : 0; /* 目标宽 */
    int h = img ? (int)(img->h * z) : 0; /* 目标高 */
    if (w < 1) w = 1;
    if (h < 1) h = 1; /* 至少 1 */
    *dx = (cw - w) / 2 + (int)g_app.panX; /* 水平位置 */
    *dy = (ch - h) / 2 + (int)g_app.panY; /* 垂直位置 */
    *dw = w;
    *dh = h; /* 输出 */
}

/* 画一张 HBITMAP 到目标矩形，使用 HALFTONE 保证缩小质量。 */
static void xu_paint_bitmap(HDC hdc, HBITMAP hbm, const XuImage* img, int x, int y, int w, int h)
{
    if (!hbm || !img) return; /* 防空 */
    HDC mem = CreateCompatibleDC(hdc); /* 内存 DC */
    if (!mem) return; /* 失败 */
    HGDIOBJ old = SelectObject(mem, hbm); /* 选入位图 */
    SetStretchBltMode(hdc, HALFTONE); /* 高质量缩放 */
    SetBrushOrgEx(hdc, 0, 0, NULL); /* 刷子对齐 */
    StretchBlt(hdc, x, y, w, h, mem, 0, 0, img->w, img->h, SRCCOPY); /* 拉伸绘制 */
    SelectObject(mem, old); /* 还原 */
    DeleteDC(mem); /* 删除 DC */
}

/* 预览窗口过程。 */
static LRESULT CALLBACK xu_preview_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1; /* 自己在 WM_PAINT 里画背景 */
    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps); /* 开始绘制 */
            RECT rc;
            GetClientRect(hwnd, &rc); /* 客户区 */
            int cw = rc.right, ch = rc.bottom; /* 宽高 */
            HDC mem = CreateCompatibleDC(hdc); /* 双缓冲 */
            HBITMAP back = CreateCompatibleBitmap(hdc, cw > 0 ? cw : 1, ch > 0 ? ch : 1); /* 后台位图 */
            HGDIOBJ oldBack = SelectObject(mem, back); /* 选入 */
            HBRUSH bg = CreateSolidBrush(g_app.colorBack); /* 背景刷 */
            FillRect(mem, &rc, bg); /* 填充 */
            DeleteObject(bg); /* 释放 */
            XuImage* img = g_app.result ? g_app.result : g_app.previewSource; /* 优先结果 */
            if (!img)
            {
                /* 没有图 */
                SetBkMode(mem, TRANSPARENT); /* 透明背景 */
                SetTextColor(mem, g_app.colorText); /* 文字色 */
                DrawTextW(mem, L"打开图片开始 · Ctrl+O\n拖放图片到窗口也可以", -1, &rc, DT_CENTER | DT_VCENTER | DT_WORDBREAK); /* 提示 */
                BitBlt(hdc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY); /* 上屏 */
                SelectObject(mem, oldBack);
                DeleteObject(back);
                DeleteDC(mem); /* 清理 */
                EndPaint(hwnd, &ps); /* 结束 */
                return 0; /* 完成 */
            }
            int x, y, w, h;
            double z; /* 目标矩形 */
            xu_preview_dest(img, hwnd, &x, &y, &w, &h, &z); /* 计算 */
            if (g_app.compare && g_app.hbmSource && g_app.previewSource)
            {
                /* 对比模式 */
                xu_paint_bitmap(mem, g_app.hbmSource, g_app.previewSource, x, y, w, h); /* 先画原图 */
                HRGN rgn = CreateRectRgn(x + w / 2, y, x + w, y + h); /* 右半区域 */
                SelectClipRgn(mem, rgn); /* 只画右半 */
                xu_paint_bitmap(mem, g_app.hbmResult, g_app.result, x, y, w, h); /* 结果覆盖右半 */
                SelectClipRgn(mem, NULL); /* 取消裁剪 */
                DeleteObject(rgn); /* 删除区域 */
                HPEN line = CreatePen(PS_SOLID, 2, RGB(255, 255, 255)); /* 分界线 */
                HGDIOBJ oldPen = SelectObject(mem, line); /* 选入 */
                MoveToEx(mem, x + w / 2, y, NULL);
                LineTo(mem, x + w / 2, y + h); /* 画线 */
                SelectObject(mem, oldPen);
                DeleteObject(line); /* 清理 */
                SetBkMode(mem, TRANSPARENT); /* 透明 */
                SetTextColor(mem, RGB(255, 255, 255)); /* 白字 */
                RECT lr = {x + 8, y + 6, x + w / 2 - 8, y + 30}; /* 左标签 */
                RECT rr = {x + w / 2 + 8, y + 6, x + w - 8, y + 30}; /* 右标签 */
                DrawTextW(mem, L"原图", -1, &lr, DT_LEFT | DT_SINGLELINE); /* 左 */
                DrawTextW(mem, L"效果", -1, &rr, DT_RIGHT | DT_SINGLELINE); /* 右 */
            }
            else
            {
                xu_paint_bitmap(mem, g_app.hbmResult, g_app.result, x, y, w, h); /* 正常绘制 */
            }
            HPEN border = CreatePen(PS_SOLID, 1, RGB(70, 78, 92)); /* 边框 */
            HGDIOBJ oldPen2 = SelectObject(mem, border); /* 选入 */
            HBRUSH oldBrush = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH)); /* 空心 */
            Rectangle(mem, x - 1, y - 1, x + w + 1, y + h + 1); /* 画框 */
            SelectObject(mem, oldPen2);
            SelectObject(mem, oldBrush);
            DeleteObject(border); /* 清理 */
            wchar_t info[128];
            swprintf(info, 128, L"%d × %d   %.0f%%", img->w, img->h, z * 100.0); /* 缩放信息 */
            SetBkMode(mem, TRANSPARENT);
            SetTextColor(mem, g_app.colorText); /* 文字色 */
            RECT ir = {10, ch - 28, cw - 10, ch - 6}; /* 信息区域 */
            DrawTextW(mem, info, -1, &ir, DT_LEFT | DT_SINGLELINE); /* 绘制 */
            BitBlt(hdc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY); /* 上屏 */
            SelectObject(mem, oldBack);
            DeleteObject(back);
            DeleteDC(mem); /* 清理 */
            EndPaint(hwnd, &ps); /* 结束 */
            return 0;
        }
    case WM_LBUTTONDOWN:
        {
            SetFocus(hwnd); /* 抢焦点 */
            if (g_app.pick)
            {
                /* 吸管模式 */
                POINT pt = {LOWORD(lp), HIWORD(lp)}; /* 鼠标点 */
                XuImage* img = g_app.result ? g_app.result : g_app.previewSource; /* 图 */
                if (img)
                {
                    /* 有图 */
                    int x, y, w, h;
                    double z; /* 目标矩形 */
                    xu_preview_dest(img, hwnd, &x, &y, &w, &h, &z); /* 计算 */
                    if (pt.x >= x && pt.x < x + w && pt.y >= y && pt.y < y + h)
                    {
                        /* 区域内 */
                        int ix = xu_clamp_i((int)((pt.x - x) / z), 0, img->w - 1); /* 图像 X */
                        int iy = xu_clamp_i((int)((pt.y - y) / z), 0, img->h - 1); /* 图像 Y */
                        XuPixel p = img->px[(size_t)iy * img->w + ix]; /* 采样 */
                        int r = XU_R(p), g = XU_G(p), b = XU_B(p); /* 通道 */
                        if (r + g + b < 30)
                        {
                            ui_set_hint(L"取样过暗，换一个中性区域");
                            break;
                        } /* 太暗 */
                        double target = (r + g + b) / 3.0; /* 目标灰 */
                        ui_before_change(); /* 记撤销 */
                        g_app.params.wbEnabled = TRUE; /* 打开白平衡 */
                        g_app.params.wbShiftR = xu_clamp(log((target > 1 ? target : 1) / (r > 1 ? r : 1)) * 100.0, -100,
                                                         100); /* 红 */
                        g_app.params.wbShiftG = xu_clamp(log((target > 1 ? target : 1) / (g > 1 ? g : 1)) * 100.0, -100,
                                                         100); /* 绿 */
                        g_app.params.wbShiftB = xu_clamp(log((target > 1 ? target : 1) / (b > 1 ? b : 1)) * 100.0, -100,
                                                         100); /* 蓝 */
                        ui_refresh_all();
                        ui_schedule_render(); /* 刷新渲染 */
                        wchar_t hint[128];
                        swprintf(hint, 128, L"吸管白平衡：取样 RGB(%d,%d,%d)", r, g, b);
                        ui_set_hint(hint); /* 提示 */
                    }
                }
            }
            else
            {
                /* 平移模式 */
                g_previewPanning = TRUE; /* 开始拖动 */
                g_previewLast.x = LOWORD(lp);
                g_previewLast.y = HIWORD(lp); /* 记位置 */
                SetCapture(hwnd); /* 捕获鼠标 */
                SetCursor(LoadCursor(NULL, IDC_SIZEALL)); /* 手形 */
            }
            return 0;
        }
    case WM_MOUSEMOVE:
        {
            if (g_previewPanning)
            {
                /* 平移中 */
                POINT pt = {LOWORD(lp), HIWORD(lp)}; /* 当前 */
                g_app.panX += pt.x - g_previewLast.x; /* 水平偏移 */
                g_app.panY += pt.y - g_previewLast.y; /* 垂直偏移 */
                g_previewLast = pt; /* 更新 */
                InvalidateRect(hwnd, NULL, FALSE); /* 重绘 */
            }
            return 0;
        }
    case WM_LBUTTONUP:
        {
            if (g_previewPanning)
            {
                g_previewPanning = FALSE;
                ReleaseCapture();
            } /* 结束拖动 */
            return 0;
        }
    case WM_MOUSEWHEEL:
        {
            POINT pt;
            pt.x = LOWORD(lp);
            pt.y = HIWORD(lp); /* 鼠标屏幕坐标 */
            ScreenToClient(hwnd, &pt); /* 转客户区 */
            int delta = GET_WHEEL_DELTA_WPARAM(wp); /* 滚轮量 */
            ui_zoom_by(delta > 0 ? 1.25 : 0.8, pt); /* 缩放 */
            return 0;
        }
    case WM_LBUTTONDBLCLK:
        {
            ui_fit_view(); /* 双击适应 */
            return 0;
        }
    case WM_KEYDOWN:
        SendMessageW(g_app.hwnd, WM_KEYDOWN, wp, lp); /* 把快捷键转给主窗口处理 */
        return 0;
    case WM_SETCURSOR:
        {
            if (LOWORD(lp) == HTCLIENT)
            {
                /* 客户区 */
                SetCursor(LoadCursor(NULL, g_app.pick ? IDC_CROSS : IDC_ARROW)); /* 吸管十字或箭头 */
                return TRUE; /* 已处理 */
            }
            break; /* 其它默认 */
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 胶片条窗口过程。 */
static LRESULT CALLBACK xu_filmstrip_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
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
            HBRUSH bg = CreateSolidBrush(RGB(12, 15, 20)); /* 深色背景 */
            FillRect(hdc, &rc, bg);
            DeleteObject(bg); /* 填充 */
            int itemW = 96; /* 每项宽 */
            int visible = (rc.right - rc.left) / itemW;
            if (visible < 1) visible = 1; /* 可见数量 */
            int start = g_app.index - visible / 2;
            if (start < 0) start = 0; /* 起始 */
            if (start + visible > g_app.fileCount) start = g_app.fileCount - visible; /* 结尾修正 */
            if (start < 0) start = 0; /* 再次保护 */
            for (int i = start; i < g_app.fileCount && i < start + visible; ++i)
            {
                /* 逐项 */
                RECT ir = {(i - start) * itemW + 4, 4, (i - start) * itemW + itemW - 4, rc.bottom - 4}; /* 项矩形 */
                HBRUSH ib = CreateSolidBrush(i == g_app.index ? RGB(38, 48, 64) : RGB(20, 24, 32)); /* 项背景 */
                FillRect(hdc, &ir, ib);
                DeleteObject(ib); /* 填充 */
                if (i == g_app.index)
                {
                    /* 当前项边框 */
                    HPEN pen = CreatePen(PS_SOLID, 2, g_app.colorAccent);
                    HGDIOBJ op = SelectObject(hdc, pen); /* 笔 */
                    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH)); /* 空心 */
                    Rectangle(hdc, ir.left, ir.top, ir.right, ir.bottom); /* 边框 */
                    SelectObject(hdc, op);
                    SelectObject(hdc, ob);
                    DeleteObject(pen); /* 清理 */
                }
                XuImage* t = (i < XU_MAX_FILES) ? g_app.thumbs[i] : NULL; /* 缩略 */
                int tw = 80, th = 62; /* 缩略区域 */
                int tx = ir.left + (ir.right - ir.left - tw) / 2; /* 居中 */
                int ty = ir.top + 6; /* 上边距 */
                if (t)
                {
                    /* 有缩略图 */
                    double s = (double)tw / t->w;
                    double sy = (double)th / t->h;
                    if (sy < s) s = sy; /* 等比 */
                    int dw = (int)(t->w * s), dh = (int)(t->h * s);
                    if (dw < 1) dw = 1;
                    if (dh < 1) dh = 1; /* 尺寸 */
                    int ox = ir.left + (ir.right - ir.left - dw) / 2; /* 水平居中 */
                    int oy = ty + (th - dh) / 2; /* 垂直居中 */
                    HDC mem = CreateCompatibleDC(hdc); /* 内存 DC */
                    HBITMAP hbm = xu_image_to_hbitmap(t); /* 转位图 */
                    if (hbm)
                    {
                        /* 成功 */
                        HGDIOBJ old = SelectObject(mem, hbm); /* 选入 */
                        SetStretchBltMode(hdc, HALFTONE); /* 高质量 */
                        StretchBlt(hdc, ox, oy, dw, dh, mem, 0, 0, t->w, t->h, SRCCOPY); /* 绘制 */
                        SelectObject(mem, old);
                        DeleteObject(hbm); /* 清理 */
                    }
                    DeleteDC(mem); /* 删除 DC */
                }
                else
                {
                    SetBkMode(hdc, TRANSPARENT);
                    SetTextColor(hdc, RGB(140, 150, 165)); /* 灰字 */
                    DrawTextW(hdc, L"?", -1, &ir, DT_CENTER | DT_VCENTER | DT_SINGLELINE); /* 占位 */
                }
                wchar_t name[XU_MAX_PATH];
                xu_path_basename(g_app.files[i], name, XU_MAX_PATH); /* 文件名 */
                RECT nr = {ir.left + 2, ir.bottom - 20, ir.right - 2, ir.bottom - 2}; /* 名称区域 */
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, i == g_app.index ? g_app.colorAccent : RGB(180, 188, 200)); /* 颜色 */
                DrawTextW(hdc, name, -1, &nr, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS); /* 截断绘制 */
            }
            EndPaint(hwnd, &ps); /* 结束 */
            return 0;
        }
    case WM_LBUTTONDOWN:
        {
            int itemW = 96; /* 项宽 */
            RECT rc;
            GetClientRect(hwnd, &rc); /* 客户区 */
            int visible = (rc.right - rc.left) / itemW;
            if (visible < 1) visible = 1; /* 可见数 */
            int start = g_app.index - visible / 2;
            if (start < 0) start = 0; /* 起始 */
            if (start + visible > g_app.fileCount) start = g_app.fileCount - visible;
            if (start < 0) start = 0; /* 修正 */
            int clicked = start + (LOWORD(lp) / itemW); /* 点击项 */
            if (clicked >= 0 && clicked < g_app.fileCount) ui_open_index(clicked); /* 打开 */
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 直方图窗口过程。 */
static LRESULT CALLBACK xu_hist_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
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
            HBRUSH bg = CreateSolidBrush(RGB(18, 22, 30)); /* 背景 */
            FillRect(hdc, &rc, bg);
            DeleteObject(bg); /* 填充 */
            int w = rc.right, h = rc.bottom; /* 尺寸 */
            HPEN grid = CreatePen(PS_SOLID, 1, RGB(42, 48, 60)); /* 网格笔 */
            HGDIOBJ oldPen = SelectObject(hdc, grid); /* 选入 */
            for (int i = 1; i < 4; ++i)
            {
                /* 竖线 */
                MoveToEx(hdc, w * i / 4, 0, NULL);
                LineTo(hdc, w * i / 4, h); /* 画 */
                MoveToEx(hdc, 0, h * i / 4, NULL);
                LineTo(hdc, w, h * i / 4); /* 横线 */
            }
            SelectObject(hdc, oldPen);
            DeleteObject(grid); /* 清理 */
            int maxC = g_app.hist.maxCount > 0 ? g_app.hist.maxCount : 1; /* 归一化 */
            int top = 4, bottom = h - 4; /* 上下边界 */
            if (bottom <= top) bottom = top + 1; /* 保护 */
            POINT pts[256]; /* 折线点 */
            /* 亮度填充：灰色半透明观感。 */
            for (int i = 0; i < 256; ++i)
            {
                /* 逐桶 */
                int x = i * (w - 1) / 255; /* X */
                int v = g_app.hist.luma[i]; /* 计数 */
                int y = bottom - (int)((double)v / maxC * (bottom - top)); /* Y */
                if (y < top) y = top;
                pts[i].x = x;
                pts[i].y = y; /* 记录 */
            }
            HBRUSH lumaBrush = CreateSolidBrush(RGB(52, 58, 70)); /* 亮度色 */
            HRGN rgn = CreateRectRgn(0, 0, 1, 1); /* 占位 */
            DeleteObject(rgn); /* 不用区域 */
            HPEN lumaPen = CreatePen(PS_SOLID, 1, RGB(120, 126, 140)); /* 亮度线 */
            oldPen = SelectObject(hdc, lumaPen); /* 选入 */
            Polyline(hdc, pts, 256); /* 折线 */
            SelectObject(hdc, oldPen);
            DeleteObject(lumaPen);
            DeleteObject(lumaBrush); /* 清理 */
            /* RGB 三条线。 */
            const int* channels[3] = {g_app.hist.red, g_app.hist.green, g_app.hist.blue}; /* 通道 */
            COLORREF colors[3] = {RGB(235, 80, 80), RGB(80, 220, 110), RGB(90, 140, 255)}; /* 颜色 */
            for (int c = 0; c < 3; ++c)
            {
                /* 逐通道 */
                for (int i = 0; i < 256; ++i)
                {
                    /* 逐桶 */
                    int x = i * (w - 1) / 255; /* X */
                    int v = channels[c][i]; /* 计数 */
                    int y = bottom - (int)((double)v / maxC * (bottom - top)); /* Y */
                    if (y < top) y = top;
                    pts[i].x = x;
                    pts[i].y = y; /* 记录 */
                }
                HPEN pen = CreatePen(PS_SOLID, 1, colors[c]); /* 通道笔 */
                oldPen = SelectObject(hdc, pen); /* 选入 */
                Polyline(hdc, pts, 256); /* 画 */
                SelectObject(hdc, oldPen);
                DeleteObject(pen); /* 清理 */
            }
            EndPaint(hwnd, &ps); /* 结束 */
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 取当前曲线通道指针。 */
static XuCurve* xu_curve_current(void)
{
    switch (g_app.curveChannel)
    {
    case 1: return &g_app.params.curve.red; /* 红 */
    case 2: return &g_app.params.curve.green; /* 绿 */
    case 3: return &g_app.params.curve.blue; /* 蓝 */
    default: return &g_app.params.curve.rgb; /* 主 */
    }
}

/* 取当前曲线通道颜色。 */
static COLORREF xu_curve_color(void)
{
    switch (g_app.curveChannel)
    {
    case 1: return RGB(235, 90, 90); /* 红 */
    case 2: return RGB(90, 220, 120); /* 绿 */
    case 3: return RGB(100, 150, 255); /* 蓝 */
    default: return RGB(235, 235, 240); /* 白 */
    }
}

/* 曲线坐标映射。 */
static void xu_curve_to_screen(const RECT* rc, double x, double y, int* sx, int* sy)
{
    int pad = 8; /* 内边距 */
    int w = rc->right - rc->left - pad * 2; /* 可用宽 */
    int h = rc->bottom - rc->top - pad * 2; /* 可用高 */
    *sx = rc->left + pad + (int)(x * w); /* 屏幕 X */
    *sy = rc->top + pad + (int)((1.0 - y) * h); /* 屏幕 Y（Y 轴向上） */
}

/* 曲线窗口过程。 */
static LRESULT CALLBACK xu_curve_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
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
            HBRUSH bg = CreateSolidBrush(RGB(18, 22, 30)); /* 背景 */
            FillRect(hdc, &rc, bg);
            DeleteObject(bg); /* 填充 */
            HPEN grid = CreatePen(PS_SOLID, 1, RGB(42, 48, 60)); /* 网格 */
            HGDIOBJ oldPen = SelectObject(hdc, grid); /* 选入 */
            for (int i = 0; i <= 4; ++i)
            {
                /* 四条线 */
                int x = 8 + (rc.right - 16) * i / 4; /* X */
                int y = 8 + (rc.bottom - 16) * i / 4; /* Y */
                MoveToEx(hdc, x, 8, NULL);
                LineTo(hdc, x, rc.bottom - 8); /* 竖线 */
                MoveToEx(hdc, 8, y, NULL);
                LineTo(hdc, rc.right - 8, y); /* 横线 */
            }
            SelectObject(hdc, oldPen);
            DeleteObject(grid); /* 清理 */
            HPEN diag = CreatePen(PS_DOT, 1, RGB(80, 86, 100)); /* 对角线 */
            oldPen = SelectObject(hdc, diag); /* 选入 */
            MoveToEx(hdc, 8, rc.bottom - 8, NULL);
            LineTo(hdc, rc.right - 8, 8); /* 画 */
            SelectObject(hdc, oldPen);
            DeleteObject(diag); /* 清理 */
            XuCurve* c = xu_curve_current(); /* 当前曲线 */
            if (c)
            {
                /* 有效 */
                POINT pts[129]; /* 采样点 */
                for (int i = 0; i <= 128; ++i)
                {
                    /* 采样 */
                    double x = i / 128.0; /* 输入 */
                    double y = xu_curve_sample(c, x); /* 输出 */
                    int sx, sy;
                    xu_curve_to_screen(&rc, x, y, &sx, &sy); /* 映射 */
                    pts[i].x = sx;
                    pts[i].y = sy; /* 记录 */
                }
                HPEN pen = CreatePen(PS_SOLID, 2, xu_curve_color()); /* 曲线笔 */
                oldPen = SelectObject(hdc, pen); /* 选入 */
                Polyline(hdc, pts, 129); /* 画曲线 */
                SelectObject(hdc, oldPen);
                DeleteObject(pen); /* 清理 */
                HBRUSH ptBrush = CreateSolidBrush(xu_curve_color()); /* 点刷 */
                HGDIOBJ oldBrush = SelectObject(hdc, ptBrush); /* 选入 */
                for (int i = 0; i < c->count; ++i)
                {
                    /* 控制点 */
                    int sx, sy;
                    xu_curve_to_screen(&rc, c->x[i], c->y[i], &sx, &sy); /* 映射 */
                    Ellipse(hdc, sx - 4, sy - 4, sx + 4, sy + 4); /* 画圆点 */
                }
                SelectObject(hdc, oldBrush);
                DeleteObject(ptBrush); /* 清理 */
            }
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(150, 160, 176)); /* 说明文字 */
            RECT tr = {10, rc.bottom - 22, rc.right - 10, rc.bottom - 6}; /* 区域 */
            const wchar_t* names[4] = {L"RGB 主曲线", L"红通道", L"绿通道", L"蓝通道"}; /* 名称 */
            DrawTextW(hdc, names[xu_clamp_i(g_app.curveChannel, 0, 3)], -1, &tr, DT_LEFT | DT_SINGLELINE); /* 绘制 */
            EndPaint(hwnd, &ps); /* 结束 */
            return 0;
        }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
        {
            SetFocus(hwnd); /* 抢焦点 */
            RECT rc;
            GetClientRect(hwnd, &rc); /* 客户区 */
            POINT pt = {LOWORD(lp), HIWORD(lp)}; /* 鼠标 */
            XuCurve* c = xu_curve_current(); /* 当前曲线 */
            if (!c) return 0; /* 防空 */
            int hit = -1; /* 命中点 */
            for (int i = 0; i < c->count; ++i)
            {
                /* 逐点 */
                int sx, sy;
                xu_curve_to_screen(&rc, c->x[i], c->y[i], &sx, &sy); /* 映射 */
                if (abs(pt.x - sx) <= 7 && abs(pt.y - sy) <= 7)
                {
                    hit = i;
                    break;
                } /* 命中 */
            }
            if (msg == WM_RBUTTONDOWN)
            {
                /* 右键删除 */
                if (hit >= 0 && c->count > 2)
                {
                    /* 可删 */
                    ui_before_change(); /* 记撤销 */
                    for (int i = hit; i < c->count - 1; ++i)
                    {
                        c->x[i] = c->x[i + 1];
                        c->y[i] = c->y[i + 1];
                    } /* 左移 */
                    --c->count; /* 数量减一 */
                    g_curveDrag = -1; /* 取消拖动 */
                    InvalidateRect(hwnd, NULL, FALSE);
                    ui_param_changed(); /* 重绘渲染 */
                }
                return 0;
            }
            if (hit >= 0)
            {
                /* 左键命中 */
                g_curveDrag = hit; /* 开始拖动 */
                SetCapture(hwnd); /* 捕获 */
                ui_before_change(); /* 记撤销 */
            }
            else if (c->count < XU_MAX_CURVE_POINTS)
            {
                /* 空白处新增 */
                int pad = 8; /* 内边距 */
                double x = (double)(pt.x - rc.left - pad) / (rc.right - rc.left - pad * 2); /* 归一 X */
                double y = 1.0 - (double)(pt.y - rc.top - pad) / (rc.bottom - rc.top - pad * 2); /* 归一 Y */
                x = xu_clamp(x, 0.0, 1.0);
                y = xu_clamp(y, 0.0, 1.0); /* 钳制 */
                int pos = 0;
                while (pos < c->count && c->x[pos] < x) ++pos; /* 插入位置 */
                for (int i = c->count; i > pos; --i)
                {
                    c->x[i] = c->x[i - 1];
                    c->y[i] = c->y[i - 1];
                } /* 后移 */
                c->x[pos] = x;
                c->y[pos] = y;
                ++c->count; /* 插入 */
                xu_curve_normalize(c); /* 规范化 */
                g_curveDrag = pos; /* 开始拖动 */
                SetCapture(hwnd); /* 捕获 */
                ui_before_change(); /* 记撤销 */
                InvalidateRect(hwnd, NULL, FALSE);
                ui_param_changed(); /* 重绘 */
            }
            return 0;
        }
    case WM_MOUSEMOVE:
        {
            if (g_curveDrag >= 0)
            {
                /* 拖动中 */
                RECT rc;
                GetClientRect(hwnd, &rc); /* 客户区 */
                POINT pt = {LOWORD(lp), HIWORD(lp)}; /* 鼠标 */
                XuCurve* c = xu_curve_current(); /* 曲线 */
                if (!c || g_curveDrag >= c->count)
                {
                    g_curveDrag = -1;
                    return 0;
                } /* 越界 */
                int pad = 8; /* 内边距 */
                double x = (double)(pt.x - rc.left - pad) / (rc.right - rc.left - pad * 2); /* 归一 X */
                double y = 1.0 - (double)(pt.y - rc.top - pad) / (rc.bottom - rc.top - pad * 2); /* 归一 Y */
                x = xu_clamp(x, 0.0, 1.0);
                y = xu_clamp(y, 0.0, 1.0); /* 钳制 */
                double lo = g_curveDrag > 0 ? c->x[g_curveDrag - 1] + 0.002 : 0.0; /* 左邻 */
                double hi = g_curveDrag + 1 < c->count ? c->x[g_curveDrag + 1] - 0.002 : 1.0; /* 右邻 */
                if (hi < lo) hi = lo; /* 保护 */
                c->x[g_curveDrag] = xu_clamp(x, lo, hi); /* 限制在邻点之间 */
                c->y[g_curveDrag] = y; /* 更新 Y */
                InvalidateRect(hwnd, NULL, FALSE); /* 重绘 */
                ui_schedule_render(); /* 安排渲染 */
            }
            return 0;
        }
    case WM_LBUTTONUP:
        {
            if (g_curveDrag >= 0)
            {
                /* 结束拖动 */
                g_curveDrag = -1;
                ReleaseCapture(); /* 释放 */
                ui_param_changed(); /* 统一入口 */
            }
            return 0;
        }
    case WM_SETCURSOR:
        {
            if (LOWORD(lp) == HTCLIENT)
            {
                SetCursor(LoadCursor(NULL, IDC_CROSS));
                return TRUE;
            } /* 十字 */
            break;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp); /* 默认 */
}

/* 注册四个自绘类。 */
void ui_register_paint_classes(HINSTANCE inst)
{
    WNDCLASSW wc; /* 窗口类 */
    memset(&wc, 0, sizeof(wc)); /* 清零 */
    wc.hInstance = inst; /* 实例 */
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); /* 箭头 */
    wc.style = CS_DBLCLKS; /* 支持双击 */
    wc.lpfnWndProc = xu_preview_proc; /* 预览 */
    wc.lpszClassName = XU_PREVIEW_CLASS; /* 类名 */
    RegisterClassW(&wc); /* 注册 */
    wc.lpfnWndProc = xu_filmstrip_proc; /* 胶片条 */
    wc.lpszClassName = XU_FILMSTRIP_CLASS; /* 类名 */
    RegisterClassW(&wc); /* 注册 */
    wc.lpfnWndProc = xu_hist_proc; /* 直方图 */
    wc.lpszClassName = XU_HIST_CLASS; /* 类名 */
    RegisterClassW(&wc); /* 注册 */
    wc.lpfnWndProc = xu_curve_proc; /* 曲线 */
    wc.lpszClassName = XU_CURVE_CLASS; /* 类名 */
    RegisterClassW(&wc); /* 注册 */
}

/* 预览位图刷新：渲染结果变了就重建 HBITMAP。 */
void ui_preview_refresh(void)
{
    if (g_app.hbmResult)
    {
        DeleteObject(g_app.hbmResult);
        g_app.hbmResult = NULL;
    } /* 删旧 */
    if (g_app.result) g_app.hbmResult = xu_image_to_hbitmap(g_app.result); /* 新建 */
    if (g_app.hbmSource)
    {
        DeleteObject(g_app.hbmSource);
        g_app.hbmSource = NULL;
    } /* 删旧原图 */
    if (g_app.previewSource) g_app.hbmSource = xu_image_to_hbitmap(g_app.previewSource); /* 新建原图 */
    ui_preview_invalidate(); /* 重绘 */
}

/* 重绘预览。 */
void ui_preview_invalidate(void)
{
    if (g_app.preview) InvalidateRect(g_app.preview, NULL, FALSE); /* 无效区 */
}

/* 重绘直方图。 */
void ui_histogram_invalidate(void)
{
    if (g_app.histogram) InvalidateRect(g_app.histogram, NULL, FALSE); /* 无效区 */
}

/* 重绘曲线。 */
void ui_curve_invalidate(void)
{
    if (g_app.curve) InvalidateRect(g_app.curve, NULL, FALSE); /* 无效区 */
}

/* 重绘胶片条。 */
void ui_filmstrip_invalidate(void)
{
    if (g_app.filmstrip) InvalidateRect(g_app.filmstrip, NULL, FALSE); /* 无效区 */
}

/* 以某个客户区点为锚点缩放预览。 */
void ui_zoom_by(double factor, POINT anchor)
{
    XuImage* img = g_app.result ? g_app.result : g_app.previewSource; /* 当前图 */
    if (!img || !g_app.preview) return; /* 防空 */
    int x, y, w, h;
    double z; /* 当前目标矩形 */
    xu_preview_dest(img, g_app.preview, &x, &y, &w, &h, &z); /* 计算 */
    double ix = (anchor.x - x) / z; /* 锚点对应图像 X */
    double iy = (anchor.y - y) / z; /* 锚点对应图像 Y */
    double nz = xu_clamp(z * factor, 0.05, 8.0); /* 新缩放 */
    g_app.zoomMode = 1; /* 自定义 */
    g_app.zoom = nz; /* 写入 */
    RECT rc;
    GetClientRect(g_app.preview, &rc); /* 客户区 */
    double dw = img->w * nz, dh = img->h * nz; /* 新绘制尺寸 */
    double left = anchor.x - ix * nz; /* 保持锚点不动 */
    double top = anchor.y - iy * nz; /* 保持锚点不动 */
    g_app.panX = left - (rc.right - dw) / 2.0; /* 反推平移 */
    g_app.panY = top - (rc.bottom - dh) / 2.0; /* 反推平移 */
    ui_preview_invalidate(); /* 重绘 */
    wchar_t hint[64];
    swprintf(hint, 64, L"缩放 %.0f%%", nz * 100.0);
    ui_set_hint(hint); /* 提示 */
}