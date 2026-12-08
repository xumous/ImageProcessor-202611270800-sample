#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_batch.h —— 批量处理
// 作者：徐某
// 说明：批量任务 = 一组文件 + 一套参数 + 输出设置；逐个文件走与单张完全相同的
//       渲染流水线，保证批处理结果和手工导出一致。
// -----------------------------------------------------------------------------
#ifndef XU_BATCH_H                                                              // 防止重复包含
#define XU_BATCH_H                                                              // 包含标记

#include <QString>                                                              // 字符串
#include <QStringList>                                                          // 列表
#include <functional>                                                           // 回调

#include "xu_params.h"                                                         // 参数

// 批量任务
结构体 批量任务 // 任务结构
{
    QStringList 文件集合; // 输入文件
    参数集合 params; // 参数
    QString outputDir; // 输出目录
    QString format = QStringLiteral("jpg"); // 输出格式
    整数 质量 = 95; // JPEG 质量
    QString 模板 = QStringLiteral("%name%_%film%"); // 文件名模板
    布尔 resize = 假; // 是否缩放
    整数 width = 0; // 目标宽
    整数 height = 0; // 目标高
};

// 单个文件的进度
结构体 批量进度 // 进度
{
    整数 index = 0; // 第几个
    整数 total = 0; // 总数
    QString file; // 当前文件
    QString output; // 输出路径
    布尔 ok = 假; // 是否成功
    QString message; // 信息
};

// 批量执行器
类 批量执行器 // 执行器
{
公有:
    // 同步执行；progress 会在每个文件处理前后被调用
    静态 布尔 run(常量 批量任务& job,
              常量 std::function<空类型(常量 批量进度 &)>& progress,
              QString* error); // 执行
};

// 显示批处理对话框
空类型 显示批处理对话框(QWidget* parent, 常量 QStringList& initialFiles, 常量 参数集合& params); // 对话框

#endif // XU_BATCH_H                                                            // 结束包含保护