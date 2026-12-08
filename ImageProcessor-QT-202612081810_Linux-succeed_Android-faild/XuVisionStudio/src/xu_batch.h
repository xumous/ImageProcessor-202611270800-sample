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

class QWidget; // 前向声明对话框父窗口

#include "xu_params.h"                                                         // 参数

// 批量任务
struct XuBatchJob // 任务结构
{
    QStringList files; // 输入文件
    XuParams params; // 参数
    QString outputDir; // 输出目录
    QString format = QStringLiteral("jpg"); // 输出格式
    int quality = 95; // JPEG 质量
    QString pattern = QStringLiteral("%name%_%film%"); // 文件名模板
    bool resize = false; // 是否缩放
    int width = 0; // 目标宽
    int height = 0; // 目标高
};

// 单个文件的进度
struct XuBatchProgress // 进度
{
    int index = 0; // 第几个
    int total = 0; // 总数
    QString file; // 当前文件
    QString output; // 输出路径
    bool ok = false; // 是否成功
    QString message; // 信息
};

// 批量执行器
class XuBatchRunner // 执行器
{
public:
    // 同步执行；progress 会在每个文件处理前后被调用
    static bool run(const XuBatchJob& job,
                    const std::function<void(const XuBatchProgress&)>& progress,
                    QString* error); // 执行
};

// 显示批处理对话框
void xuShowBatchDialog(QWidget* parent, const QStringList& initialFiles, const XuParams& params); // 对话框

#endif // XU_BATCH_H                                                            // 结束包含保护