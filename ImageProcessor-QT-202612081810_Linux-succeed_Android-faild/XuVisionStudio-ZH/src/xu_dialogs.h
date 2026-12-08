#include "xu_cn_keywords.h"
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
结构体 导出选项 // 导出参数
{
    QString format = QStringLiteral("jpg"); // 格式
    整数 质量 = 95; // 质量
    QString 目录; // 目录
    QString 模板 = QStringLiteral("%name%_%film%"); // 文件名模板
    布尔 resize = 假; // 是否缩放
    整数 width = 0; // 宽
    整数 height = 0; // 高
    布尔 includeWatermark = 真; // 是否包含水印
    布尔 sixteenBit = 假; // TIFF 是否 16 位
    布尔 exportLut = 假; // 是否同时导出 3D LUT
};

// 显示关于对话框（“徐某”署名唯一可见的地方）
空类型 显示关于对话框(QWidget * parent); // 关于

// 显示设置对话框：点击确定后写入 QSettings，返回是否修改
布尔 显示设置对话框(QWidget * parent); // 设置

// 显示导出对话框
布尔 显示导出对话框(QWidget* parent, 常量 QSize& sourceSize, 导出选项& options); // 导出

// 显示水印对话框：直接修改传入参数，返回是否确定
布尔 显示水印对话框(QWidget * parent, 参数集合 & params); // 水印

// 显示缩放对话框
布尔 显示缩放对话框(QWidget* parent, 常量 QSize& sourceSize,
           整数& width, 整数& height, 布尔& keepAspect); // 缩放

#endif // XU_DIALOGS_H                                                          // 结束包含保护