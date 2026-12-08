#include "xu_cn_keywords.h"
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
命名空间 Ui { 类 MainWindow; } // 前置声明
QT_END_NAMESPACE // 结束

类 影像查看器; // 前置
类 直方图控件; // 前置
类 曲线编辑器; // 前置
类 胶片条控件; // 前置
类 玻璃分组框; // 前置
类 QVBoxLayout; // 前置

// 主窗口类
类 主窗口 : 公有

QMainWindow // 主窗口



{
公有:
    显式 主窗口(QWidget * parent = 空); // 构造
    ~主窗口()
    覆盖; // 析构

    // 供 main() 打开命令行传入的文件
    空类型 外部打开(常量 QString& path); // 打开外部文件

    // 供 main() 在截图前应用预设/切换页签
    空类型 外部应用预设(常量 QString& name); // 外部应用预设
    空类型 selectToolTab(整数 index); // 选择左侧页签

保护:
    布尔 eventFilter(QObject * watched, QEvent * event) 覆盖; // 事件过滤（标题栏拖动）
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)                                     // Qt6：qintptr 版本
    布尔 nativeEvent(常量 QByteArray& eventType, 空类型* message, qintptr* result) 覆盖; // 无边框缩放
#else                                                                            // Qt5：Windows 上为 long*
    布尔 nativeEvent(常量 QByteArray& eventType, 空类型* message, 长整型* result) 覆盖; // 无边框缩放
#endif                                                                           // 结束版本判断
    空类型 closeEvent(QCloseEvent * event) 覆盖; // 关闭
    空类型 dragEnterEvent(QDragEnterEvent * event) 覆盖; // 拖入
    空类型 dropEvent(QDropEvent * event) 覆盖; // 放下
    空类型 changeEvent(QEvent * event) 覆盖; // 状态变化

私有:
    // 构建
    空类型 构建界面(); // 构建界面
    空类型 构建标题菜单(); // 标题栏菜单
    空类型 构建参数面板(); // 重建所有参数面板
    空类型 构建导入面板(QVBoxLayout * layout); // 导入页
    空类型 构建快速面板(QVBoxLayout * layout); // 快速页
    空类型 构建胶片面板(QVBoxLayout * layout); // 胶片页
    空类型 构建明暗面板(QVBoxLayout * layout); // 明暗页
    空类型 构建颜色面板(QVBoxLayout * layout); // 颜色页
    空类型 构建细节面板(QVBoxLayout * layout); // 细节页
    空类型 构建特效面板(QVBoxLayout * layout); // 特效页
    空类型 构建几何面板(QVBoxLayout * layout); // 几何页
    空类型 构建视觉面板(QVBoxLayout * layout); // 视觉页
    空类型 构建预设面板(QVBoxLayout * layout); // 预设页
    空类型 构建右侧面板(); // 右侧面板

    // 文件
    空类型 打开文件对话框(); // 打开文件
    空类型 打开文件夹对话框(); // 打开文件夹
    空类型 打开路径(常量 QString& path, 布尔 addToList = 真); // 打开指定文件
    空类型 打开索引(整数 index); // 打开列表中的第几张
    空类型 从剪贴板粘贴(); // 从剪贴板粘贴
    空类型 追加文件(常量 QStringList& 文件集合); // 追加到列表
    空类型 刷新胶片条(); // 刷新胶片条
    空类型 更新信息(); // 更新信息面板

    // 渲染
    空类型 安排渲染(布尔 immediate = 假); // 安排一次渲染
    空类型 立即渲染(); // 立即开始渲染
    空类型 全尺寸渲染(); // 全尺寸渲染（导出/保存用）
    空类型 显示渲染结果(常量 渲染结果& result); // 显示结果
    空类型 更新直方图(常量 QImage& image); // 更新直方图

    // 参数与历史
    空类型 记录撤销点(); // 记录撤销点
    空类型 压入撤销栈(常量 参数集合& before); // 压栈
    空类型 undo(); // 撤销
    空类型 redo(); // 重做
    空类型 应用参数(常量 参数集合& params, 布尔 remember = 真); // 应用参数
    空类型 标记已修改(常量 字符* reason = 空); // 参数变化后的统一入口
    空类型 重置全部(); // 重置全部

    // 导出
    空类型 快速导出(); // 导出对话框
    空类型 保存图像对话框(布尔 saveAs); // 保存
    布尔 导出到文件(常量 QString& path, 常量 QString& format, 整数 质量,
             布尔 includeWatermark, 整数 resizeW, 整数 resizeH, 布尔 sixteenBit = 假); // 实际导出
    空类型 显示批处理窗口(); // 批处理

    // 工具
    空类型 应用主题(); // 应用主题
    空类型 应用预览设置(); // 应用预览设置
    空类型 检测人脸(); // 人脸定位
    空类型 拾取白平衡(常量 QPointF& unit); // 白平衡吸管
    空类型 自动白平衡(); // 自动白平衡
    空类型 自动测光(); // 自动曝光
    空类型 切换前后对比(); // 前后对比
    空类型 按名称应用预设(常量 QString& name); // 应用预设
    空类型 保存当前预设(); // 保存预设
    空类型 复制设置(); // 复制设置
    空类型 粘贴设置(); // 粘贴设置
    空类型 更新标题(); // 更新标题
    空类型 显示状态消息(常量 QString& message, 布尔 error = 假); // 状态提示

    // 成员
    Ui::MainWindow* ui = 空; // Designer 界面
    影像查看器 * m_查看器 = 空; // 查看器
    直方图控件 * m_直方图 = 空; // 直方图
    曲线编辑器 * m_曲线 = 空; // 曲线
    胶片条控件 * m_胶片条 = 空; // 胶片条
    渲染引擎 m_引擎; // 渲染引擎
    参数集合 m_参数; // 当前参数
    参数集合 m_剪贴板参数; // 设置剪贴板
    布尔 m_有剪贴板 = 假; // 剪贴板有效
    QVector<参数集合> m_撤销栈; // 撤销栈
    QVector<参数集合> m_重做栈; // 重做栈
    参数集合 m_历史锚点; // 历史锚点（上次提交的状态）
    QElapsedTimer m_撤销计时; // 撤销合并计时
    QStringList m_文件列表; // 文件列表
    整数 m_当前序号 = -1; // 当前序号
    QString m_当前路径; // 当前路径
    QImage m_原图预览; // 原图预览
    拍摄信息 m_拍摄信息; // EXIF
    QVector<QRect> m_人脸框; // 人脸框
    布尔 m_白平衡取色中 = 假; // 白平衡取色中
    布尔 m_前后对比 = 假; // 前后对比
    双精度 m_裁剪比例 = 0.0; // 裁剪宽高比（0 = 自由）
    整数 m_主题序号 = 0; // 主题序号
    整数 m_玻璃不透明度 = 88; // 玻璃不透明度
    布尔 m_模糊启用 = 真; // 模糊开关
    整数 m_预览长边 = 1600; // 预览长边
    整数 m_最大撤销 = 80; // 撤销上限
    QTimer m_渲染防抖定时器; // 渲染防抖
    QFutureWatcher<渲染结果> m_渲染监视器; // 异步渲染监视
    布尔 m_渲染中 = 假; // 正在渲染
    布尔 m_待渲染 = 假; // 待渲染
    quint64 m_渲染代次 = 0; // 渲染代次
    quint64 m_活动代次 = 0; // 正在渲染的代次
    布尔 m_载入中 = 假; // 正在载入
};

#endif // XU_MAINWINDOW_H                                                        // 结束包含保护