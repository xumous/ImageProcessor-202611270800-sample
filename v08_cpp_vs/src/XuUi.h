// -----------------------------------------------------------------------------
// XuUi.h —— Win32 主窗口与全部自绘界面
// 作者：徐某
// 徐某说：窗口是一张画布，消息是画笔；只要把每一次 WM_PAINT 都画好，
// 用户就会以为这本来就是一个“成品软件”。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include <map>                                                                 // 字体缓存
#include <memory>                                                              // unique_ptr
#include "XuEngine.h"                                                          // 引擎
#include "XuSettings.h"                                                        // 设置
#include "XuTheme.h"                                                           // 主题

namespace xu
{
    // 进入命名空间

    // 自绘控件种类。
    enum class WKind // 控件类型
    {
        Section, Label, Slider, Check, Combo, Button, Text, List // 八种
    };

    // 一个自绘控件：矩形 + 取值/写值回调 + 列表项。
    struct XuWidget // 控件
    {
        WKind kind = WKind::Label; // 类型
        RECT rect = {0, 0, 0, 0}; // 屏幕矩形
        std::wstring label; // 标签
        int id = 0; // 列表编号
        double minv = 0.0; // 最小值
        double maxv = 1.0; // 最大值
        double step = 0.01; // 步长
        int dec = 0; // 小数位
        std::vector<std::wstring> items; // 列表/下拉项
        std::function<double()> get; // 取值
        std::function<void(double)> set; // 写值
        std::function<bool()> getB; // 布尔取值
        std::function<void(bool)> setB; // 布尔写值
        std::function<int()> getI; // 整数取值
        std::function<void(int)> setI; // 整数写值
        std::function<std::wstring()> getS; // 字符串取值
        std::function<void(const std::wstring &)> setS; // 字符串写值
        std::function<void()> action; // 动作
        std::function<void(int)> doubleAction; // 双击动作
        int height = 30; // 高度
    };

    // 应用主类：一个窗口、一套参数、一群缩略图。
    class App // 应用
    {
    public:
        static int run(HINSTANCE instance, const std::wstring& initialFile); // 启动
    private:
        // 构造/析构。
        App(HINSTANCE instance, const std::wstring& initialFile); // 构造
        ~App(); // 析构
        // 窗口过程。
        static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam); // 窗口过程
        static LRESULT CALLBACK editProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam); // 编辑框子类
        static LRESULT CALLBACK exportDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam); // 导出对话框
        static LRESULT CALLBACK batchDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam); // 批处理
        static LRESULT CALLBACK settingsDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam); // 设置
        static LRESULT CALLBACK promptDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam); // 文本输入
        LRESULT handle(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam); // 消息分派

        // 初始化。
        bool createWindow(); // 创建窗口
        void initFonts(); // 初始化字体
        void buildMenu(); // 构建菜单
        void applyTheme(); // 应用主题
        void applyDarkTitle(); // 深色标题栏

        // 布局与绘制。
        void layout(); // 计算区域
        void rebuildWidgets(); // 重建左侧控件
        void paint(HDC hdc); // 绘制全部
        void paintToolbar(Gdiplus::Graphics& g); // 工具栏
        void paintLeft(Gdiplus::Graphics& g); // 左侧
        void paintCenter(Gdiplus::Graphics& g); // 中央
        void paintRight(Gdiplus::Graphics& g); // 右侧
        void paintStatus(Gdiplus::Graphics& g); // 状态栏
        void paintWidget(Gdiplus::Graphics& g, size_t index); // 单个控件
        void drawText(Gdiplus::Graphics& g, const std::wstring& text, RECT rect, uint32_t color,
                      float size, bool bold = false, int align = 0, bool wrap = false); // 画文字
        void fillRound(Gdiplus::Graphics& g, RECT rect, int radius, uint32_t color); // 圆角填充
        void strokeRound(Gdiplus::Graphics& g, RECT rect, int radius, uint32_t color, float width = 1.0f); // 圆角描边

        // 控件工厂。
        void section(const std::wstring& title); // 分组标题
        void label(const std::wstring& text, int height = 40); // 说明文字
        void slider(const std::wstring& title, double minv, double maxv, double step, int dec,
                    const std::function<double()>& get, const std::function<void(double)>& set); // 滑块
        void check(const std::wstring& title, const std::function<bool()>& get,
                   const std::function<void(bool)>& set); // 复选
        void combo(const std::wstring& title, const std::vector<std::wstring>& items,
                   const std::function<int()>& get, const std::function<void(int)>& set); // 下拉
        void button(const std::wstring& text, const std::function<void()>& action); // 按钮
        void textRow(const std::wstring& title, const std::function<std::wstring()>& get,
                     const std::function<void(const std::wstring &)>& set); // 文本行
        void listRow(const std::wstring& title, int id, const std::vector<std::wstring>& items, int height,
                     const std::function<int()>& getSel, const std::function<void(int)>& setSel,
                     const std::function<void(int)>& doubleAction); // 列表

        // 参数变化与渲染。
        void notifyChanged(); // 参数变化
        void beforeChange(); // 撤销入栈
        void scheduleRender(); // 安排渲染
        void renderNow(); // 立即渲染预览
        void applyParams(const Params& params); // 应用整套参数
        void refreshAll(); // 刷新控件
        void undo(); // 撤销
        void redo(); // 重做

        // 文件。
        void openFileDialog(); // 打开对话框
        void openFolderDialog(); // 打开文件夹
        void openFiles(const std::vector<std::wstring>& files); // 打开一批
        void openIndex(int index); // 打开指定索引
        void loadCurrent(); // 载入当前文件
        void pasteClipboard(); // 剪贴板
        void updateRecentList(); // 刷新最近
        void refreshPresetList(); // 刷新预设

        // 导出。
        void saveCurrent(bool saveAs); // 保存
        void quickExport(); // 导出
        void showExportDialog(); // 导出对话框
        void showBatchDialog(); // 批处理
        void batchRun(const std::vector<std::wstring>& files, const std::wstring& outputDir,
                      int presetIndex, int formatIndex, int quality); // 执行批处理
        void showSettingsDialog(); // 设置
        void showAbout(); // 关于
        void showShortcuts(); // 快捷键
        void openLogFolder(); // 日志目录
        std::wstring promptText(const std::wstring& title, const std::wstring& initial); // 文本输入

        // 交互。
        void onMouseDown(int x, int y, bool right); // 鼠标按下
        void onMouseMove(int x, int y, bool down); // 鼠标移动
        void onMouseUp(); // 鼠标松开
        void onMouseWheel(int x, int y, int delta); // 滚轮
        void onKeyDown(WPARAM key); // 键盘
        void openTextEditor(size_t index); // 打开文本编辑
        void commitTextEditor(bool cancel); // 提交文本
        void openCombo(size_t index, RECT anchor); // 打开下拉
        void openThemeMenu(RECT anchor); // 主题菜单
        void setTheme(int index); // 应用主题
        std::vector<CurvePoint>& curvePoints(); // 当前曲线点
        void updateSlider(int index, int mouseX); // 更新滑块
        int listIndexAt(const XuWidget& widget, int y) const; // 列表命中

        // 快捷操作。
        void autoWhiteBalance(); // 自动白平衡
        void autoExposure(); // 自动曝光
        void resetAll(); // 重置
        void detectFace(); // 人脸
        void copySettings(); // 复制设置
        void pasteSettings(); // 粘贴设置
        void applyPresetByName(const std::wstring& name); // 套用预设
        void savePresetDialog(); // 保存预设
        void deleteSelectedPreset(); // 删除预设
        void importPresetDialog(); // 导入预设
        void exportSelectedPreset(); // 导出预设
        void pickWhiteBalance(int sx, int sy); // 吸管
        void zoomBy(double factor); // 缩放
        void fitView(); // 适应
        void actualSize(); // 100%
        void toggleCompare(); // 对比
        void toggleFullscreen(); // 全屏
        void togglePick(); // 吸管模式

        // 辅助。
        void updateStatus(const std::wstring& text); // 状态
        void invalidate(); // 重绘
        int S(int value) const; // DPI 缩放
        std::wstring currentFilePath() const; // 当前文件
        void ensureThumbnails(); // 生成缩略图

        // 数据。
        HINSTANCE m_instance = nullptr; // 实例
        HWND m_hwnd = nullptr; // 窗口
        HWND m_edit = nullptr; // 文本编辑框
        HMENU m_menu = nullptr; // 菜单
        double m_dpi = 1.0; // DPI 比例
        Settings m_settings; // 设置
        Params m_params; // 参数
        Engine m_engine; // 引擎
        Bitmap m_source; // 源图
        Bitmap m_preview; // 预览
        Histogram m_histogram; // 直方图
        double m_renderMs = 0.0; // 渲染耗时
        std::vector<std::wstring> m_files; // 文件列表
        std::vector<Bitmap> m_thumbs; // 缩略图
        int m_index = -1; // 当前索引
        int m_activeTab = 0; // 当前页签
        int m_scroll = 0; // 左栏滚动
        int m_contentHeight = 0; // 左栏内容高
        int m_curveChannel = 0; // 曲线通道
        bool m_fit = true; // 适应窗口
        double m_zoom = 1.0; // 缩放
        double m_panX = 0.0; // 平移
        double m_panY = 0.0; // 平移
        bool m_compare = false; // 对比
        bool m_pick = false; // 吸管
        bool m_dragging = false; // 拖拽中
        bool m_panning = false; // 平移中
        bool m_draggingCurve = false; // 曲线拖拽
        bool m_suspend = false; // 暂停通知
        bool m_editCancel = false; // 编辑取消
        size_t m_editingWidget = size_t(-1); // 正在编辑的控件
        int m_hoverWidget = -1; // 悬停控件
        int m_activeSlider = -1; // 活动滑块
        int m_activeList = -1; // 活动列表
        int m_recentSel = -1; // 最近选中
        int m_presetSel = -1; // 预设选中
        int m_filmOffset = 0; // 胶片条偏移
        RECT m_leftRect = {0, 0, 0, 0}; // 左栏
        RECT m_centerRect = {0, 0, 0, 0}; // 中央
        RECT m_rightRect = {0, 0, 0, 0}; // 右栏
        RECT m_viewerRect = {0, 0, 0, 0}; // 查看器
        RECT m_filmRect = {0, 0, 0, 0}; // 胶片条
        RECT m_curveRect = {0, 0, 0, 0}; // 曲线
        RECT m_histRect = {0, 0, 0, 0}; // 直方图
        RECT m_imageRect = {0, 0, 0, 0}; // 图像显示区
        RECT m_faceRect = {0, 0, 0, 0}; // 人脸
        RECT m_prevRect = {0, 0, 0, 0}; // 上一张
        RECT m_nextRect = {0, 0, 0, 0}; // 下一张
        std::map<int, int> m_listScroll; // 列表内部滚动
        int m_curvePoint = -1; // 正在拖动的曲线点
        POINT m_mouse = {0, 0}; // 当前鼠标
        POINT m_lastMouse = {0, 0}; // 上次鼠标
        HFONT m_editFont = nullptr; // 编辑框字体
        HBRUSH m_editBrush = nullptr; // 编辑框背景
        HWND m_batchLog = nullptr; // 批处理日志框
        std::vector<RECT> m_toolbarRects; // 工具栏按钮
        std::vector<int> m_toolbarIds; // 工具栏编号
        std::vector<RECT> m_tabRects; // 页签
        std::vector<RECT> m_channelRects; // 通道按钮
        std::vector<RECT> m_filmRects; // 胶片缩略图
        std::vector<Params> m_undo; // 撤销
        std::vector<Params> m_redo; // 重做
        ULONGLONG m_lastUndo = 0; // 上次入栈时间
        Params m_clipboardParams; // 剪贴板参数
        std::vector<XuWidget> m_widgets; // 左侧控件

        // 导出选项。
        std::wstring m_exportPath; // 路径
        int m_exportFormat = 0; // 0 jpg 1 png 2 bmp 3 tif
        int m_exportQuality = 95; // 质量
        int m_exportWidth = 0; // 宽
        int m_exportHeight = 0; // 高
        bool m_export16 = false; // 16 位
        bool m_exportLut = false; // 同时导出 LUT

        // 字体。
        std::unique_ptr<Gdiplus::FontFamily> m_family; // 字族
        std::map<std::pair<int, bool>, Gdiplus::Font*> m_fonts; // 字体缓存

        // 状态。
        std::wstring m_status = L"就绪"; // 状态文本
        std::wstring m_initialFile; // 启动文件
        std::wstring m_lastDir; // 上次目录
        bool m_fullscreen = false; // 全屏
        WINDOWPLACEMENT m_savedPlacement = {sizeof(WINDOWPLACEMENT)}; // 窗口位置
    };
} // namespace xu                                                              // 命名空间结束