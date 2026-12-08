// -----------------------------------------------------------------------------
// xu_settings.h —— 设置持久化
// 作者：徐某
// 说明：使用 QSettings（Windows 下写入注册表）保存主题、模糊、预览尺寸、
//       导出参数、最近文件、窗口状态等；所有键名集中在这里，避免散落各处。
// -----------------------------------------------------------------------------
#ifndef XU_SETTINGS_H                                                           // 防止重复包含
#define XU_SETTINGS_H                                                           // 包含标记

#include <QSettings>                                                            // 设置
#include <QStringList>                                                          // 字符串列表

// 设置键名常量
namespace XuKeys // 键名集合
{
    constexpr const char* Theme = "ui/theme"; // 界面主题
    constexpr const char* BlurEnabled = "ui/blurEnabled"; // 玻璃模糊
    constexpr const char* GlassOpacity = "ui/glassOpacity"; // 面板不透明度
    constexpr const char* LeftWidth = "ui/leftWidth"; // 左栏宽度
    constexpr const char* RightWidth = "ui/rightWidth"; // 右栏宽度
    constexpr const char* FilmstripVisible = "ui/filmstripVisible"; // 胶片条
    constexpr const char* Language = "ui/language"; // 界面语言
    constexpr const char* WindowGeometry = "ui/geometry"; // 窗口位置
    constexpr const char* PreviewEdge = "render/previewEdge"; // 预览长边
    constexpr const char* Threads = "render/threads"; // 线程数
    constexpr const char* MaxUndo = "render/maxUndo"; // 撤销层数
    constexpr const char* ExportFormat = "export/format"; // 默认格式
    constexpr const char* ExportQuality = "export/quality"; // 默认质量
    constexpr const char* ExportDir = "export/dir"; // 默认目录
    constexpr const char* ExportPattern = "export/pattern"; // 文件名模板
    constexpr const char* RecentFiles = "files/recent"; // 最近文件
    constexpr const char* LastDir = "files/lastDir"; // 上次目录
    constexpr const char* AutoExposure = "render/autoExposure"; // 打开时自动曝光
    constexpr const char* ShowClipping = "ui/showClipping"; // 剪切提示
    constexpr const char* CheckerSize = "ui/checkerSize"; // 透明棋盘格大小
    constexpr const char* UiScale = "ui/scalePercent"; // 界面整体缩放百分比
}

// 获取全局 QSettings 引用
QSettings& xuSettings(); // 设置对象

// 读取整数设置（带默认值）
int xuSettingInt(const char* key, int defaultValue); // 读整数
// 读取布尔设置
bool xuSettingBool(const char* key, bool defaultValue); // 读布尔
// 读取字符串设置
QString xuSettingString(const char* key, const QString& defaultValue); // 读字符串

// 写入设置
void xuSetSetting(const char* key, const QVariant& value); // 写设置

// 最近文件列表
QStringList xuRecentFiles(); // 读取最近
void xuAddRecentFile(const QString& path, int maxCount = 12); // 添加最近
void xuClearRecentFiles(); // 清空最近

#endif // XU_SETTINGS_H                                                         // 结束包含保护