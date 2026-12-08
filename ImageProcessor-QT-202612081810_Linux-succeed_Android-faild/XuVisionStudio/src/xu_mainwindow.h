// -----------------------------------------------------------------------------
// xu_mainwindow.h —— 主窗口
// 作者：徐某
// 说明：主窗口负责把所有模块粘合起来：导入、参数面板、实时预览、撤销重做、
//       导出、批处理、主题与设置。界面骨架来自 mainwindow.ui，具体控件在代码里构建。
// -----------------------------------------------------------------------------
#ifndef XU_MAINWINDOW_H                                                         // 防止重复包含
#define XU_MAINWINDOW_H                                                         // 包含标记

#include <QElapsedTimer>                                                        // 计时
#include <QFutureWatcher>                                                       // 异步渲染
#include <QImage>                                                               // 图像
#include <QMainWindow>                                                          // 主窗口
#include <QStringList>                                                          // 列表
#include <QTimer>                                                               // 定时器
#include <QVector>                                                              // 数组

#include "xu_engine.h"                                                          // 引擎
#include "xu_exif.h"                                                            // EXIF
#include "xu_params.h"                                                          // 参数

QT_BEGIN_NAMESPACE // Qt 命名空间




namespace Ui
{
    class MainWindow;
} // 前置声明
QT_END_NAMESPACE // 结束

class XuViewer; // 前置
class XuHistogramWidget; // 前置
class XuCurveEditor; // 前置
class XuFilmstrip; // 前置
class XuSectionBox; // 前置
class QVBoxLayout; // 前置

// 主窗口类
class XuMainWindow : public QMainWindow // 主窗口
{
public:
    explicit XuMainWindow(QWidget* parent = nullptr); // 构造
    ~XuMainWindow() override; // 析构

    // 供 main() 打开命令行传入的文件
    void openExternal(const QString& path); // 打开外部文件

    // 供 main() 在截图前应用预设/切换页签
    void applyPresetExternal(const QString& name); // 外部应用预设
    void selectToolTab(int index); // 选择左侧页签

protected:
    bool eventFilter(QObject* watched, QEvent* event) override; // 事件过滤（标题栏拖动）
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)                                     // Qt6：qintptr 版本
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override; // 无边框缩放
#else                                                                            // Qt5：Windows 上为 long*
    bool nativeEvent(const QByteArray& eventType, void* message, long* result) override; // 无边框缩放
#endif                                                                           // 结束版本判断
    void closeEvent(QCloseEvent* event) override; // 关闭
    void dragEnterEvent(QDragEnterEvent* event) override; // 拖入
    void dropEvent(QDropEvent* event) override; // 放下
    void changeEvent(QEvent* event) override; // 状态变化

private:
    // 构建
    void buildUi(); // 构建界面
    void buildTitleMenus(); // 标题栏菜单
    void buildPanels(); // 重建所有参数面板
    void buildImportPanel(QVBoxLayout* layout); // 导入页
    void buildQuickPanel(QVBoxLayout* layout); // 快速页
    void buildFilmPanel(QVBoxLayout* layout); // 胶片页
    void buildTonePanel(QVBoxLayout* layout); // 明暗页
    void buildColorPanel(QVBoxLayout* layout); // 颜色页
    void buildDetailPanel(QVBoxLayout* layout); // 细节页
    void buildEffectsPanel(QVBoxLayout* layout); // 特效页
    void buildGeometryPanel(QVBoxLayout* layout); // 几何页
    void buildCvPanel(QVBoxLayout* layout); // 视觉页
    void buildPresetPanel(QVBoxLayout* layout); // 预设页
    void buildRightPanel(); // 右侧面板

    // 文件
    void openFileDialog(); // 打开文件
    void openFolderDialog(); // 打开文件夹
    void openPath(const QString& path, bool addToList = true); // 打开指定文件
    void openIndex(int index); // 打开列表中的第几张
    void pasteFromClipboard(); // 从剪贴板粘贴
    void appendFiles(const QStringList& files); // 追加到列表
    void refreshFilmstrip(); // 刷新胶片条
    void updateInfo(); // 更新信息面板

    // 渲染
    void scheduleRender(bool immediate = false); // 安排一次渲染
    void startRenderNow(); // 立即开始渲染
    void startFullRender(); // 全尺寸渲染（导出/保存用）
    void displayResult(const XuRenderResult& result); // 显示结果
    void updateHistogram(const QImage& image); // 更新直方图

    // 参数与历史
    void recordUndo(); // 记录撤销点
    void pushUndo(const XuParams& before); // 压栈
    void undo(); // 撤销
    void redo(); // 重做
    void applyParams(const XuParams& params, bool remember = true); // 应用参数
    void markChanged(const char* reason = nullptr); // 参数变化后的统一入口
    void resetAll(); // 重置全部

    // 导出
    void quickExport(); // 导出对话框
    void saveImageDialog(bool saveAs); // 保存
    bool exportToFile(const QString& path, const QString& format, int quality,
                      bool includeWatermark, int resizeW, int resizeH, bool sixteenBit = false); // 实际导出
    void showBatchDialog(); // 批处理

    // 工具
    void applyTheme(); // 应用主题
    void applyUiScale(); // 应用界面整体缩放（Android 默认放大，桌面可手动调整）
    void applyPreviewSettings(); // 应用预览设置
    void detectFaces(); // 人脸定位
    void pickWhiteBalance(const QPointF& unit); // 白平衡吸管
    void autoWhiteBalance(); // 自动白平衡
    void autoExposure(); // 自动曝光
    void toggleCompare(); // 前后对比
    void applyPresetByName(const QString& name); // 应用预设
    void saveCurrentPreset(); // 保存预设
    void copySettings(); // 复制设置
    void pasteSettings(); // 粘贴设置
    void updateTitle(); // 更新标题
    void showMessage(const QString& message, bool error = false); // 状态提示

    // 成员
    Ui::MainWindow* ui = nullptr; // Designer 界面
    XuViewer* m_viewer = nullptr; // 查看器
    XuHistogramWidget* m_histogram = nullptr; // 直方图
    XuCurveEditor* m_curve = nullptr; // 曲线
    XuFilmstrip* m_filmstrip = nullptr; // 胶片条
    XuEngine m_engine; // 渲染引擎
    XuParams m_params; // 当前参数
    XuParams m_clipboardParams; // 设置剪贴板
    bool m_hasClipboard = false; // 剪贴板有效
    QVector<XuParams> m_undoStack; // 撤销栈
    QVector<XuParams> m_redoStack; // 重做栈
    XuParams m_historyAnchor; // 历史锚点（上次提交的状态）
    QElapsedTimer m_undoTimer; // 撤销合并计时
    QStringList m_files; // 文件列表
    int m_currentIndex = -1; // 当前序号
    QString m_currentPath; // 当前路径
    QImage m_originalPreview; // 原图预览
    XuExifInfo m_exif; // EXIF
    QVector<QRect> m_faces; // 人脸框
    bool m_wbPicking = false; // 白平衡取色中
    bool m_compare = false; // 前后对比
    double m_cropRatio = 0.0; // 裁剪宽高比（0 = 自由）
    int m_themeIndex = 0; // 主题序号
    int m_glassOpacity = 88; // 玻璃不透明度
    bool m_blurEnabled = true; // 模糊开关
    int m_previewEdge = 1600; // 预览长边
    int m_maxUndo = 80; // 撤销上限
    QTimer m_renderTimer; // 渲染防抖
    QFutureWatcher<XuRenderResult> m_renderWatcher; // 异步渲染监视
    bool m_rendering = false; // 正在渲染
    bool m_pendingRender = false; // 待渲染
    quint64 m_renderGeneration = 0; // 渲染代次
    quint64 m_activeGeneration = 0; // 正在渲染的代次
    bool m_loading = false; // 正在载入
};

#endif // XU_MAINWINDOW_H                                                        // 结束包含保护