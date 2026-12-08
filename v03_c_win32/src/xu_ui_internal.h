/* =============================================================================
 * xu_ui_internal.h —— 界面层内部共享声明
 * 作者：徐某
 * 主窗口、自绘控件、对话框分在三个 .c 里，靠这份头文件共享同一个 App 状态。
 * 徐某坚持“回调只改参数，然后统一走 param_changed”，这样撤销和渲染永远只
 * 有一个入口，不会出现某个按钮漏记撤销的尴尬。
 * ========================================================================== */
#ifndef XU_UI_INTERNAL_H
#define XU_UI_INTERNAL_H

#include "xu_engine.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <uxtheme.h>

/* 自定义窗口消息。 */
#define XU_WM_SLIDER      (WM_APP + 1)       /* 页面转发滑块消息 */
#define XU_WM_PAGE_CMD    (WM_APP + 2)       /* 页面转发命令消息 */
#define XU_WM_RENDER_DONE (WM_APP + 3)       /* 渲染线程完成 */
#define XU_TIMER_RENDER   1                  /* 渲染防抖计时器 */

/* 主窗口类名。 */
#define XU_MAIN_CLASS L"XuVisionMainWindow"
/* 自绘控件类名。 */
#define XU_PREVIEW_CLASS L"XuPreviewView"
#define XU_FILMSTRIP_CLASS L"XuFilmstripView"
#define XU_HIST_CLASS L"XuHistogramView"
#define XU_CURVE_CLASS L"XuCurveView"
/* 页面容器类名。 */
#define XU_PAGE_CLASS L"XuParamPage"
/* 自绘页签条类名。 */
#define XU_TABSTRIP_CLASS L"XuTabStrip"
/* 工具栏容器类名。 */
#define XU_TOOLBAR_CLASS L"XuToolBar"

/* 命令 ID。 */
enum
{
    CMD_OPEN = 100, CMD_OPEN_FOLDER, CMD_PASTE_CLIP, CMD_SAVE, CMD_SAVEAS,
    CMD_EXPORT, CMD_BATCH, CMD_EXIT,
    CMD_UNDO, CMD_REDO, CMD_COPY_SET, CMD_PASTE_SET, CMD_RESET_ALL,
    CMD_FIT, CMD_ACTUAL, CMD_COMPARE, CMD_FULLSCREEN,
    CMD_AUTO_WB, CMD_AUTO_EXP, CMD_FACE, CMD_SETTINGS,
    CMD_SHORTCUTS, CMD_ABOUT, CMD_THEME,
    CMD_ZOOM_IN, CMD_ZOOM_OUT, CMD_PREV, CMD_NEXT, CMD_PICK,
    CMD_FILM, CMD_PRINT, CMD_COLORSPACE,
    CMD_CH_RGB, CMD_CH_R, CMD_CH_G, CMD_CH_B,
    CMD_CURVE_RESET, CMD_ROT_L, CMD_ROT_R,
    CMD_DUO_SHADOW, CMD_DUO_HIGH, CMD_WM_COLOR, CMD_WM_IMAGE,
    CMD_PRESET_APPLY, CMD_PRESET_SAVE, CMD_PRESET_DELETE,
    CMD_PRESET_IMPORT, CMD_PRESET_EXPORT,
    CMD_RECENT_BASE = 4000 /* 最近文件动态 ID 基址 */
};

/* 滑块绑定：把 TrackBar 位置映射到 double 参数。 */
typedef struct XuSliderBind
{
    HWND bar; /* 滑块句柄 */
    HWND valueLabel; /* 数值标签 */
    double* target; /* 目标 double 参数（整数滑块为 NULL） */
    int* intTarget; /* 目标 int 参数（浮点滑块为 NULL） */
    double min, max, step; /* 范围与步长 */
    int decimals; /* 小数位 */
} XuSliderBind;

/* 复选框绑定。 */
typedef struct XuCheckBind
{
    HWND box; /* 复选句柄 */
    BOOL* target; /* 目标布尔 */
} XuCheckBind;

/* 下拉框绑定。 */
typedef struct XuComboBind
{
    HWND combo; /* 下拉句柄 */
    int* target; /* 目标整数 */
} XuComboBind;

/* 文本框绑定。 */
typedef struct XuTextBind
{
    HWND edit; /* 编辑框 */
    wchar_t* target; /* 目标字符串 */
    int cap; /* 容量 */
} XuTextBind;

/* 页面信息：内容高度与滚动位置。 */
typedef struct XuPageInfo
{
    HWND hwnd; /* 页面窗口 */
    int contentH; /* 内容总高 */
    int scrollY; /* 当前滚动 */
} XuPageInfo;

/* 应用全局状态。 */
typedef struct XuApp
{
    HINSTANCE inst; /* 实例 */
    HWND hwnd; /* 主窗口 */
    HMENU menu; /* 主菜单 */
    HMENU recentMenu; /* 最近文件子菜单 */
    HACCEL accel; /* 快捷键表 */

    XuSettings settings; /* 设置 */
    XuParams params; /* 当前参数 */

    XuImage* source; /* 全尺寸原图 */
    XuImage* previewSource; /* 预览尺寸原图 */
    XuImage* result; /* 渲染结果 */
    HBITMAP hbmResult; /* 结果位图 */
    HBITMAP hbmSource; /* 原图预览位图 */
    XuHistogram hist; /* 直方图 */
    XuRect face; /* 人脸区域 */

    wchar_t files[XU_MAX_FILES][XU_MAX_PATH]; /* 文件列表 */
    XuImage* thumbs[XU_MAX_FILES]; /* 缩略图 */
    int fileCount; /* 文件数 */
    int index; /* 当前文件 */

    XuParams undo[256]; /* 撤销栈 */
    int undoCnt; /* 撤销数量 */
    XuParams redo[256]; /* 重做栈 */
    int redoCnt; /* 重做数量 */
    unsigned long long lastUndoMs; /* 上次入栈时间 */

    BOOL applying; /* 正在程序化刷新控件 */
    int gen; /* 渲染代号 */

    XuParams clip; /* 设置剪贴板 */
    BOOL hasClip; /* 剪贴板有效 */

    int zoomMode; /* 0 适应 1 实际 */
    double zoom; /* 当前缩放 */
    double panX, panY; /* 平移像素 */
    BOOL compare; /* 对比模式 */
    BOOL pick; /* 吸管模式 */
    BOOL fullscreen; /* 全屏 */

    int curveChannel; /* 曲线通道 0RGB 1R 2G 3B */

    XuPreset presets[XU_MAX_PRESETS]; /* 预设缓存 */
    int presetCount; /* 预设数量 */

    HWND tab; /* 页签 */
    HWND pages[10]; /* 10 个页面 */
    XuPageInfo pageInfo[10]; /* 页面信息 */
    int currentPage; /* 当前页 */
    HWND toolbar; /* 工具栏 */
    HWND themeCombo; /* 主题下拉 */
    HWND preview; /* 预览 */
    HWND filmstrip; /* 胶片条 */
    HWND histogram; /* 直方图 */
    HWND curve; /* 曲线 */
    HWND info; /* 信息 */
    HWND status; /* 状态栏 */
    HWND recentList; /* 最近文件列表 */
    HWND presetList; /* 预设列表 */

    XuSliderBind sliders[300]; /* 滑块绑定 */
    int sliderCount; /* 数量 */
    XuCheckBind checks[120]; /* 复选绑定 */
    int checkCount; /* 数量 */
    XuComboBind combos[64]; /* 下拉绑定 */
    int comboCount; /* 数量 */
    XuTextBind texts[16]; /* 文本绑定 */
    int textCount; /* 数量 */

    HFONT font; /* 正文字体 */
    HFONT fontBold; /* 标题字体 */
    HBRUSH brushPanel; /* 面板背景刷 */
    HBRUSH brushBack; /* 窗口背景刷 */
    HBRUSH brushInput; /* 输入框背景刷 */
    COLORREF colorBack; /* 背景色 */
    COLORREF colorPanel; /* 面板色 */
    COLORREF colorText; /* 文字色 */
    COLORREF colorAccent; /* 强调色 */

    HANDLE renderEvent; /* 渲染请求事件 */
    CRITICAL_SECTION renderCs; /* 渲染锁 */
    HANDLE renderThread; /* 渲染线程 */
    volatile LONG renderStop; /* 停止标记 */
    volatile LONG renderGen; /* 最新代号 */
    int pendingGen; /* 待处理代号 */
    BOOL requestPending; /* 是否有请求 */
    XuImage* requestSrc; /* 请求源图（持有引用） */
    XuParams requestParams; /* 请求参数 */
} XuApp;

/* 全局单例。 */
extern XuApp g_app;

/* 主题颜色表（8 套）。 */
extern const COLORREF XU_THEME_BACK[8];
extern const COLORREF XU_THEME_PANEL[8];
extern const COLORREF XU_THEME_TEXT[8];
extern const COLORREF XU_THEME_ACCENT[8];

/* 主界面函数。 */
int xu_ui_run(HINSTANCE inst, const wchar_t* initialFile); /* 启动主窗口 */
void ui_apply_theme(void); /* 应用主题 */
void ui_refresh_all(void); /* 刷新全部控件 */
void ui_param_changed(void); /* 参数改变统一入口 */
void ui_before_change(void); /* 压撤销栈 */
void ui_schedule_render(void); /* 防抖渲染 */
void ui_request_render(void); /* 立即请求渲染 */
void ui_update_status(const wchar_t* hint); /* 更新状态栏 */
void ui_update_info(void); /* 更新右侧信息 */
void ui_refresh_presets(void); /* 刷新预设列表 */
void ui_refresh_recent(void); /* 刷新最近文件 */
void ui_open_paths(wchar_t** paths, int count); /* 打开一组文件 */
void ui_open_index(int index); /* 打开指定索引文件 */
void ui_open_folder(HWND owner); /* 打开文件夹 */
void ui_save_image(BOOL saveAs); /* 保存 */
void ui_run_export(HWND owner); /* 导出对话框 */
void ui_run_batch(HWND owner); /* 批处理对话框 */
void ui_run_settings(HWND owner); /* 设置对话框 */
void ui_about(HWND owner); /* 关于 */
void ui_shortcuts(HWND owner); /* 快捷键说明 */
int ui_prompt(HWND owner, const wchar_t* title, const wchar_t* label, const wchar_t* def, wchar_t* out,
              int cap); /* 输入框 */
void ui_pick_color(HWND owner, XuPixel* target, const wchar_t* title); /* 颜色选择 */
void ui_set_hint(const wchar_t* text); /* 设置状态提示 */
void ui_fit_view(void); /* 适应窗口 */
void ui_actual_view(void); /* 100% */
void ui_zoom_by(double factor, POINT anchor); /* 以锚点缩放 */

/* 自绘控件注册与刷新。 */
void ui_register_paint_classes(HINSTANCE inst); /* 注册四个自绘类 */
void ui_preview_refresh(void); /* 更新预览位图并重绘 */
void ui_preview_invalidate(void); /* 只重绘 */
void ui_histogram_invalidate(void); /* 直方图重绘 */
void ui_curve_invalidate(void); /* 曲线重绘 */
void ui_filmstrip_invalidate(void); /* 胶片条重绘 */

/* 状态与消息。 */
extern const wchar_t* XU_SHORTCUT_TEXT; /* 快捷键长文本 */

#endif /* XU_UI_INTERNAL_H */