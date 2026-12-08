#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_widgets.h —— 自定义控件：图像查看器、直方图、曲线编辑器、玻璃分组框、控件工厂
// 作者：徐某
// 说明：这些控件全部不依赖 .ui 文件，直接在代码里绘制，保证玻璃质感与高性能；
//       所有交互都通过 std::function 回调通知主窗口，避免信号槽元对象依赖。
// -----------------------------------------------------------------------------
#ifndef XU_WIDGETS_H                                                            // 防止重复包含
#define XU_WIDGETS_H                                                            // 包含标记

#include <QColor>                                                               // 颜色
#include <QFrame>                                                               // 框架
#include <QImage>                                                               // 图像
#include <QLabel>                                                               // 标签
#include <QListWidget>                                                          // 列表
#include <QPointF>                                                              // 浮点坐标
#include <QRectF>                                                               // 浮点矩形
#include <QSlider>                                                              // 滑块
#include <QSpinBox>                                                             // 数值框
#include <QDoubleSpinBox>                                                       // 浮点数值框
#include <QStringList>                                                          // 字符串列表
#include <QVector>                                                              // 数组
#include <QWidget>                                                              // 控件
#include <functional>                                                           // 回调

类 QVBoxLayout; // 前置声明
类 QPushButton; // 前置声明

#include "xu_image.h"                                                          // 直方图数据
#include "xu_params.h"                                                         // 曲线点

// -----------------------------------------------------------------------------
// 图像查看器：支持缩放、平移、前后对比、裁剪框、人脸框
// -----------------------------------------------------------------------------
类 影像查看器 : 公有

QWidget // 查看器



{
公有:
    显式 影像查看器(QWidget * parent = 空); // 构造

    空类型 设置图像(常量 QImage& image); // 设置渲染结果
    空类型 设置原图(常量 QImage& image); // 设置原图（对比用）
    空类型 设置对比开关(布尔 enabled); // 前后对比开关
    空类型 设置对比位置(双精度 position); // 对比分割位置 0..1
    空类型 设置人脸框(常量 QVector<QRect>& faces); // 人脸框（图像坐标）
    空类型 设置裁剪遮罩(布尔 enabled, 常量 QRectF& normalizedRect); // 裁剪框
    空类型 设置裁剪比例(双精度 ratio); // 裁剪比例（0 = 自由）
    空类型 设置棋盘格(布尔 enabled); // 透明棋盘格
    空类型 设置提示(常量 QString& text); // 空状态提示

    空类型 适应窗口(); // 适应窗口
    空类型 设置缩放(双精度 zoom); // 设置缩放
    空类型 放大(); // 放大
    空类型 缩小(); // 缩小
    空类型 重置视图(); // 重置视图
    双精度 zoom() 常量
    {
        返回 m_缩放;
    } // 当前缩放
    布尔 是否适应() 常量
    {
        返回 m_适应;
    } // 是否适应模式

    // 回调
    std::function < 空类型(双精度) > onZoomChanged; // 缩放变化
    std::function < 空类型(QPointF) > onImageClicked; // 图像坐标点击（0..1）
    std::function < 空类型() > onDoubleClicked; // 双击
    std::function < 空类型(常量 QRectF &) > onCropChanged; // 裁剪框变化（归一化）
    std::function < 空类型() > onCropFinished; // 裁剪框拖动结束

保护:
    空类型 paintEvent(QPaintEvent * event) 覆盖; // 绘制
    空类型 mousePressEvent(QMouseEvent * event) 覆盖; // 按下
    空类型 mouseMoveEvent(QMouseEvent * event) 覆盖; // 移动
    空类型 mouseReleaseEvent(QMouseEvent * event) 覆盖; // 松开
    空类型 mouseDoubleClickEvent(QMouseEvent * event) 覆盖; // 双击
    空类型 wheelEvent(QWheelEvent * event) 覆盖; // 滚轮
    空类型 resizeEvent(QResizeEvent * event) 覆盖; // 尺寸变化

私有:
    QRectF 图像目标矩形() 常量; // 目标绘制矩形
    QPointF 控件转图像坐标(常量 QPointF& point) 常量; // 控件坐标转图像坐标
    // 裁剪框交互
    枚举 裁剪操作 // 拖动类型
    {
        裁剪无, 裁剪移动, 裁剪左, 裁剪右, 裁剪上, 裁剪下,
        裁剪左上, 裁剪右上, 裁剪左下, 裁剪右下, 裁剪新建
    };
    QRectF 裁剪控件矩形() 常量; // 裁剪框的控件坐标
    裁剪操作 命中裁剪(常量 QPointF& point) 常量; // 命中测试
    空类型 应用裁剪拖动(常量 QPointF& unit); // 按拖动更新裁剪框
    裁剪操作 m_裁剪操作 = 裁剪无; // 当前拖动
    QRectF m_裁剪开始矩形; // 拖动开始时
    QPointF m_裁剪起始单位; // 拖动起点
    QPointF m_裁剪拖动偏移; // 移动偏移
    双精度 m_裁剪比例 = 0.0; // 宽高比（0 = 自由）

    QImage m_图像; // 渲染图
    QImage m_原图; // 原图
    布尔 m_显示原图 = 假; // 是否按住显示原图
    布尔 m_对比启用 = 假; // 是否分屏对比
    双精度 m_对比位置 = 0.5; // 分割位置
    布尔 m_拖动对比线 = 假; // 正在拖分割线
    QVector<QRect> m_人脸框; // 人脸框
    布尔 m_裁剪启用 = 假; // 裁剪框
    QRectF m_裁剪矩形 = QRectF(0.1, 0.1, 0.8, 0.8); // 裁剪范围
    布尔 m_棋盘格 = 真; // 棋盘格
    QString m_提示文字; // 空状态文字
    双精度 m_缩放 = 1.0; // 缩放
    布尔 m_适应 = 真; // 适应窗口
    QPointF m_偏移; // 平移偏移
    布尔 m_拖动中 = 假; // 拖动中
    QPointF m_上次鼠标; // 上次鼠标位置
};

// -----------------------------------------------------------------------------
// 直方图控件
// -----------------------------------------------------------------------------
类 直方图控件 : 公有

QWidget // 直方图



{
公有:
    显式 直方图控件(QWidget * parent = 空); // 构造
    空类型 setData(常量 直方图数据& data); // 设置数据
    空类型 设置剪切提示(布尔 show); // 剪切提示
保护:
    空类型 paintEvent(QPaintEvent * event) 覆盖; // 绘制
私有:
    直方图数据 m_数据; // 数据
    布尔 m_显示剪切 = 真; // 剪切提示
};

// -----------------------------------------------------------------------------
// 曲线编辑器：RGB / 红 / 绿 / 蓝 四条曲线
// -----------------------------------------------------------------------------
类 曲线编辑器 : 公有

QWidget // 曲线



{
公有:
    显式 曲线编辑器(QWidget * parent = 空); // 构造
    空类型 设置曲线(常量 曲线组& 曲线); // 设置曲线
    曲线组 取曲线() 常量
    {
        返回 m_曲线;
    } // 取曲线
    空类型 设置通道(整数 channel); // 0 主 / 1 红 / 2 绿 / 3 蓝
    整数 channel() 常量
    {
        返回 m_通道;
    } // 当前通道
    std::function < 空类型() > onCurveChanged; // 曲线改变回调
保护:
    空类型 paintEvent(QPaintEvent * event) 覆盖; // 绘制
    空类型 mousePressEvent(QMouseEvent * event) 覆盖; // 按下
    空类型 mouseMoveEvent(QMouseEvent * event) 覆盖; // 移动
    空类型 mouseReleaseEvent(QMouseEvent * event) 覆盖; // 松开
    空类型 mouseDoubleClickEvent(QMouseEvent * event) 覆盖; // 双击删除
私有:
    曲线点集* 当前通道点集(); // 当前通道点集
    QRectF 绘图区域() 常量; // 绘图区
    QPointF 转控件坐标(常量 QPointF& unit) 常量; // 单位坐标转控件
    QPointF 转单位坐标(常量 QPointF& widget) 常量; // 控件坐标转单位
    曲线组 m_曲线; // 曲线数据
    整数 m_通道 = 0; // 当前通道
    整数 m_拖动索引 = -1; // 拖动点索引
};

// -----------------------------------------------------------------------------
// 玻璃分组框：带标题、可折叠
// -----------------------------------------------------------------------------
类 玻璃分组框 : 公有

QFrame // 分组框



{
公有:
    显式 玻璃分组框(常量 QString& title, QWidget* parent = 空); // 构造
    QVBoxLayout * 内容布局()
    常量{返回 m_内容布局; } // 内容布局
    空类型 设置折叠(布尔 collapsed); // 折叠
    布尔 是否折叠() 常量
    {
        返回 m_折叠;
    } // 是否折叠
    空类型 setTitle(常量 QString& title); // 改标题
    // 主题色：由主窗口在切换主题时写入，保持与任务9一致的玻璃卡片观感
    空类型 设置配色(常量 QColor& panel, 常量 QColor& border, 常量 QColor& title); // 配色
    空类型 设置标题颜色(常量 QColor& title); // 标题颜色
保护:
    空类型 paintEvent(QPaintEvent * event) 覆盖; // 绘制
    空类型 mousePressEvent(QMouseEvent * event) 覆盖; // 点击标题
私有:
    QLabel* m_标题标签 = 空; // 标题
    QWidget* m_内容容器 = 空; // 内容容器
    QVBoxLayout * m_内容布局 = 空; // 内容布局
    布尔 m_折叠 = 假; // 折叠状态
    QColor m_面板颜色 = QColor(255, 255, 255, 40); // 卡片底色
    QColor m_描边颜色 = QColor(255, 255, 255, 110); // 卡片描边
    QColor m_标题颜色 = QColor(32, 44, 60); // 标题颜色
};

// -----------------------------------------------------------------------------
// 控件工厂：一行“标签 + 滑块 + 数值框”，返回组合控件
// -----------------------------------------------------------------------------
结构体 滑块行组件 // 滑块行
{
    QWidget* widget = 空; // 组合控件
    QSlider* slider = 空; // 滑块
    QDoubleSpinBox* spin = 空; // 数值框
    QLabel* value = 空; // 数值标签（可选）
};

// 创建滑块行：value 回调会同时被滑块和数值框触发
滑块行组件 创建滑块行(QWidget* parent, 常量 QString& label, 双精度 minimum, 双精度 maximum,
            双精度 value, 双精度 step, 整数 decimals,
            常量 std::function<空类型(双精度)>& onChange); // 滑块行

// 创建下拉行
QWidget* 创建下拉行(QWidget* parent, 常量 QString& label, 常量 QStringList& items,
               整数 current, 常量 std::function<空类型(整数)>& onChange); // 下拉行

// 创建开关行
QWidget* 创建开关行(QWidget* parent, 常量 QString& label, 布尔 checked,
               常量 std::function<空类型(布尔)>& onChange); // 开关行

// 创建颜色行
QWidget* 创建颜色行(QWidget* parent, 常量 QString& label, 常量 QColor& color,
               常量 std::function<空类型(常量 QColor &)>& onChange); // 颜色行

// 创建小按钮
QPushButton* 创建按钮(QWidget* parent, 常量 QString& text, 布尔 accent,
                  常量 std::function<空类型()>& onClick); // 按钮

// 创建标题标签
QLabel* 创建标题(QWidget* parent, 常量 QString& text); // 标题

// 创建一个带标题和内容布局的滚动面板
QWidget* 创建滚动面板(QWidget * parent, QVBoxLayout * *outLayout); // 滚动面板

// 胶片条：显示已打开图片缩略图
类 胶片条控件 : 公有

QListWidget // 胶片条



{
公有:
    显式 胶片条控件(QWidget * parent = 空); // 构造
    空类型 设置缩略图(常量 QStringList& paths); // 重建缩略图
    空类型 安全设置当前项(整数 index); // 设置当前项
    std::function < 空类型(整数) > onSelected; // 选择回调
保护:
    空类型 currentChanged(常量 QModelIndex& current, 常量 QModelIndex& previous) 覆盖; // 选择变化
};

#endif // XU_WIDGETS_H                                                          // 结束包含保护