// -----------------------------------------------------------------------------
// xu_dialogs.h —— 关于 / 设置 / 导出 / 水印 / 缩放 对话框
// 作者：徐某
// -----------------------------------------------------------------------------
#ifndef XU_DIALOGS_H                                                            // 防止重复包含
#define XU_DIALOGS_H                                                            // 包含标记

#include <QSize>                                                                // 尺寸
#include <QString>                                                              // 字符串
#include <QWidget>                                                              // 控件

#include "xu_params.h"                                                         // 参数

// 导出选项
struct XuExportOptions // 导出参数
{
    QString format = QStringLiteral("jpg"); // 格式
    int quality = 95; // 质量
    QString directory; // 目录
    QString pattern = QStringLiteral("%name%_%film%"); // 文件名模板
    bool resize = false; // 是否缩放
    int width = 0; // 宽
    int height = 0; // 高
    bool includeWatermark = true; // 是否包含水印
    bool sixteenBit = false; // TIFF 是否 16 位
    bool exportLut = false; // 是否同时导出 3D LUT
};

// 显示关于对话框（“徐某”署名唯一可见的地方）
void xuShowAboutDialog(QWidget * parent); // 关于

// 显示设置对话框：点击确定后写入 QSettings，返回是否修改
bool xuShowSettingsDialog(QWidget * parent); // 设置

// 显示导出对话框
bool xuShowExportDialog(QWidget* parent, const QSize& sourceSize, XuExportOptions& options); // 导出

// 显示水印对话框：直接修改传入参数，返回是否确定
bool xuShowWatermarkDialog(QWidget * parent, XuParams & params); // 水印

// 显示缩放对话框
bool xuShowResizeDialog(QWidget* parent, const QSize& sourceSize,
                        int& width, int& height, bool& keepAspect); // 缩放

#endif // XU_DIALOGS_H                                                          // 结束包含保护