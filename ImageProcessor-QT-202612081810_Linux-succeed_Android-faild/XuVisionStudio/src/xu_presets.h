// -----------------------------------------------------------------------------
// xu_presets.h —— 预设管理
// 作者：徐某
// 说明：预设就是一份完整参数表。内置若干常用风格，用户也可以把当前参数
//       保存成自己的预设（JSON 文件，放在用户目录）。
// -----------------------------------------------------------------------------
#ifndef XU_PRESETS_H                                                            // 防止重复包含
#define XU_PRESETS_H                                                            // 包含标记

#include <QString>                                                              // 字符串
#include <QStringList>                                                          // 列表
#include <QVector>                                                              // 数组

#include "xu_params.h"                                                         // 参数

// 单条预设
struct XuPreset // 预设
{
    QString name; // 名称
    XuParams params; // 参数
    bool builtin = false; // 是否内置
};

// 用户预设目录
QString xuPresetDirectory(); // 目录

// 内置预设列表
QVector<XuPreset> xuBuiltinPresets(); // 内置

// 全部预设（内置 + 用户，用户可覆盖同名内置）
QVector<XuPreset> xuAllPresets(); // 全部

// 名称列表（用于下拉框）
QStringList xuPresetNames(); // 名称

// 按名称取预设
XuParams xuPresetByName(const QString& name, bool* found); // 查找

// 保存用户预设
bool xuSavePreset(const QString& name, const XuParams& params, QString* error); // 保存

// 删除用户预设（内置不可删）
bool xuDeletePreset(const QString& name, QString* error); // 删除

// 导出预设到指定文件
bool xuExportPresetFile(const QString& name, const XuParams& params, const QString& path, QString* error);

// 从文件导入预设
bool xuImportPresetFile(const QString& path, QString& name, XuParams& params, QString* error);

#endif // XU_PRESETS_H                                                          // 结束包含保护