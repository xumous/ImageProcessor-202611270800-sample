#include "xu_cn_keywords.h"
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
命名空间 XuKeys // 键名集合
{
    常量表达式 常量 字符* 主题 = "ui/theme"; // 界面主题
    常量表达式 常量 字符* 模糊启用键 = "ui/blurEnabled"; // 玻璃模糊
    常量表达式 常量 字符* 玻璃透明度键 = "ui/glassOpacity"; // 面板不透明度
    常量表达式 常量 字符* 左栏宽度 = "ui/leftWidth"; // 左栏宽度
    常量表达式 常量 字符* 右栏宽度 = "ui/rightWidth"; // 右栏宽度
    常量表达式 常量 字符* 胶片条可见 = "ui/filmstripVisible"; // 胶片条
    常量表达式 常量 字符* 语言 = "ui/language"; // 界面语言
    常量表达式 常量 字符* 窗口几何 = "ui/geometry"; // 窗口位置
    常量表达式 常量 字符* 预览长边键 = "render/previewEdge"; // 预览长边
    常量表达式 常量 字符* 线程数 = "render/threads"; // 线程数
    常量表达式 常量 字符* 最大撤销键 = "render/maxUndo"; // 撤销层数
    常量表达式 常量 字符* ExportFormat = "export/format"; // 默认格式
    常量表达式 常量 字符* ExportQuality = "export/quality"; // 默认质量
    常量表达式 常量 字符* 导出目录 = "export/dir"; // 默认目录
    常量表达式 常量 字符* 导出模板 = "export/pattern"; // 文件名模板
    常量表达式 常量 字符* 最近文件键 = "files/recent"; // 最近文件
    常量表达式 常量 字符* 上次目录 = "files/lastDir"; // 上次目录
    常量表达式 常量 字符* 自动曝光键 = "render/autoExposure"; // 打开时自动曝光
    常量表达式 常量 字符* 显示剪切键 = "ui/showClipping"; // 剪切提示
    常量表达式 常量 字符* 棋盘格大小 = "ui/checkerSize"; // 透明棋盘格大小
}

// 获取全局 QSettings 引用
QSettings& 全局设置(); // 设置对象

// 读取整数设置（带默认值）
整数 读取整数设置(常量 字符* key, 整数 defaultValue); // 读整数
// 读取布尔设置
布尔 读取布尔设置(常量 字符* key, 布尔 defaultValue); // 读布尔
// 读取字符串设置
QString 读取字符串设置(常量 字符* key, 常量 QString& defaultValue); // 读字符串

// 写入设置
空类型 写入设置(常量 字符* key, 常量 QVariant& value); // 写设置

// 最近文件列表
QStringList 最近文件(); // 读取最近
空类型 添加最近文件(常量 QString& path, 整数 maxCount = 12); // 添加最近
空类型 清空最近文件(); // 清空最近

#endif // XU_SETTINGS_H                                                         // 结束包含保护