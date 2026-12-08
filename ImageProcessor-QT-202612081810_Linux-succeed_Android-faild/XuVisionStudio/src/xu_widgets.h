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

class QVBoxLayout; // 前置声明
class QPushButton; // 前置声明

#include "xu_image.h"                                                          // 直方图数据
#include "xu_params.h"                                                         // 曲线点

// -----------------------------------------------------------------------------
// 图像查看器：支持缩放、平移、前后对比、裁剪框、人脸框
// -----------------------------------------------------------------------------
class XuViewer : public QWidget // 查看器
{
public:
    explicit XuViewer(QWidget* parent = nullptr); // 构造

    void setImage(const QImage& image); // 设置渲染结果
    void setOriginal(const QImage& image); // 设置原图（对比用）
    void setSplitEnabled(bool enabled); // 前后对比开关
    void setSplitPosition(double position); // 对比分割位置 0..1
    void setFaces(const QVector<QRect>& faces); // 人脸框（图像坐标）
    void setCropOverlay(bool enabled, const QRectF& normalizedRect); // 裁剪框
    void setCropRatio(double ratio); // 裁剪比例（0 = 自由）
    void setCheckerboard(bool enabled); // 透明棋盘格
    void setMessage(const QString& text); // 空状态提示

    void fitToWindow(); // 适应窗口
    void setZoom(double zoom); // 设置缩放
    void zoomIn(); // 放大
    void zoomOut(); // 缩小
    void resetView(); // 重置视图
    double zoom() const { return m_zoom; } // 当前缩放
    bool isFit() const { return m_fit; } // 是否适应模式

    // 回调
    std::function<void(double)> onZoomChanged; // 缩放变化
    std::function<void(QPointF)> onImageClicked; // 图像坐标点击（0..1）
    std::function<void()> onDoubleClicked; // 双击
    std::function<void(const QRectF &)> onCropChanged; // 裁剪框变化（归一化）
    std::function<void()> onCropFinished; // 裁剪框拖动结束

protected:
    void paintEvent(QPaintEvent* event) override; // 绘制
    void mousePressEvent(QMouseEvent* event) override; // 按下
    void mouseMoveEvent(QMouseEvent* event) override; // 移动
    void mouseReleaseEvent(QMouseEvent* event) override; // 松开
    void mouseDoubleClickEvent(QMouseEvent* event) override; // 双击
    void wheelEvent(QWheelEvent* event) override; // 滚轮
    void resizeEvent(QResizeEvent* event) override; // 尺寸变化

private:
    QRectF imageTargetRect() const; // 目标绘制矩形
    QPointF widgetToImage(const QPointF& point) const; // 控件坐标转图像坐标
    // 裁剪框交互
    enum CropOp // 拖动类型
    {
        CropNone, CropMove, CropLeft, CropRight, CropTop, CropBottom,
        CropTopLeft, CropTopRight, CropBottomLeft, CropBottomRight, CropNew
    };

    QRectF cropWidgetRect() const; // 裁剪框的控件坐标
    CropOp cropHitTest(const QPointF& point) const; // 命中测试
    void applyCropDrag(const QPointF& unit); // 按拖动更新裁剪框
    CropOp m_cropOp = CropNone; // 当前拖动
    QRectF m_cropStart; // 拖动开始时
    QPointF m_cropAnchor; // 拖动起点
    QPointF m_cropOffset; // 移动偏移
    double m_cropRatio = 0.0; // 宽高比（0 = 自由）

    QImage m_image; // 渲染图
    QImage m_original; // 原图
    bool m_showOriginal = false; // 是否按住显示原图
    bool m_splitEnabled = false; // 是否分屏对比
    double m_split = 0.5; // 分割位置
    bool m_dragSplit = false; // 正在拖分割线
    QVector<QRect> m_faces; // 人脸框
    bool m_cropEnabled = false; // 裁剪框
    QRectF m_cropRect = QRectF(0.1, 0.1, 0.8, 0.8); // 裁剪范围
    bool m_checker = true; // 棋盘格
    QString m_message; // 空状态文字
    double m_zoom = 1.0; // 缩放
    bool m_fit = true; // 适应窗口
    QPointF m_offset; // 平移偏移
    bool m_panning = false; // 拖动中
    QPointF m_lastMouse; // 上次鼠标位置
};

// -----------------------------------------------------------------------------
// 直方图控件
// -----------------------------------------------------------------------------
class XuHistogramWidget : public QWidget // 直方图
{
public:
    explicit XuHistogramWidget(QWidget* parent = nullptr); // 构造
    void setData(const XuHistogramData& data); // 设置数据
    void setShowClipping(bool show); // 剪切提示
protected:
    void paintEvent(QPaintEvent* event) override; // 绘制
private:
    XuHistogramData m_data; // 数据
    bool m_showClipping = true; // 剪切提示
};

// -----------------------------------------------------------------------------
// 曲线编辑器：RGB / 红 / 绿 / 蓝 四条曲线
// -----------------------------------------------------------------------------
class XuCurveEditor : public QWidget // 曲线
{
public:
    explicit XuCurveEditor(QWidget* parent = nullptr); // 构造
    void setCurveSet(const XuCurveSet& curve); // 设置曲线
    XuCurveSet curveSet() const { return m_curve; } // 取曲线
    void setChannel(int channel); // 0 主 / 1 红 / 2 绿 / 3 蓝
    int channel() const { return m_channel; } // 当前通道
    std::function<void()> onCurveChanged; // 曲线改变回调
protected:
    void paintEvent(QPaintEvent* event) override; // 绘制
    void mousePressEvent(QMouseEvent* event) override; // 按下
    void mouseMoveEvent(QMouseEvent* event) override; // 移动
    void mouseReleaseEvent(QMouseEvent* event) override; // 松开
    void mouseDoubleClickEvent(QMouseEvent* event) override; // 双击删除
private:
    XuCurvePoints* activePoints(); // 当前通道点集
    QRectF plotRect() const; // 绘图区
    QPointF toWidget(const QPointF& unit) const; // 单位坐标转控件
    QPointF toUnit(const QPointF& widget) const; // 控件坐标转单位
    XuCurveSet m_curve; // 曲线数据
    int m_channel = 0; // 当前通道
    int m_dragIndex = -1; // 拖动点索引
};

// -----------------------------------------------------------------------------
// 玻璃分组框：带标题、可折叠
// -----------------------------------------------------------------------------
class XuSectionBox : public QFrame // 分组框
{
public:
    explicit XuSectionBox(const QString& title, QWidget* parent = nullptr); // 构造
    QVBoxLayout* contentLayout() const { return m_contentLayout; } // 内容布局
    void setCollapsed(bool collapsed); // 折叠
    bool isCollapsed() const { return m_collapsed; } // 是否折叠
    void setTitle(const QString& title); // 改标题
    // 主题色：由主窗口在切换主题时写入，保持与任务9一致的玻璃卡片观感
    void setColors(const QColor& panel, const QColor& border, const QColor& title); // 配色
    void setTitleColor(const QColor& title); // 标题颜色
protected:
    void paintEvent(QPaintEvent* event) override; // 绘制
    void mousePressEvent(QMouseEvent* event) override; // 点击标题
private:
    QLabel* m_titleLabel = nullptr; // 标题
    QWidget* m_content = nullptr; // 内容容器
    QVBoxLayout* m_contentLayout = nullptr; // 内容布局
    bool m_collapsed = false; // 折叠状态
    QColor m_panelColor = QColor(255, 255, 255, 40); // 卡片底色
    QColor m_borderColor = QColor(255, 255, 255, 110); // 卡片描边
    QColor m_titleColor = QColor(32, 44, 60); // 标题颜色
};

// -----------------------------------------------------------------------------
// 控件工厂：一行“标签 + 滑块 + 数值框”，返回组合控件
// -----------------------------------------------------------------------------
struct XuSliderRow // 滑块行
{
    QWidget* widget = nullptr; // 组合控件
    QSlider* slider = nullptr; // 滑块
    QDoubleSpinBox* spin = nullptr; // 数值框
    QLabel* value = nullptr; // 数值标签（可选）
};

// 创建滑块行：value 回调会同时被滑块和数值框触发
XuSliderRow xuMakeSliderRow(QWidget* parent, const QString& label, double minimum, double maximum,
                            double value, double step, int decimals,
                            const std::function<void(double)>& onChange); // 滑块行

// 创建下拉行
QWidget* xuMakeComboRow(QWidget* parent, const QString& label, const QStringList& items,
                        int current, const std::function<void(int)>& onChange); // 下拉行

// 创建开关行
QWidget* xuMakeSwitchRow(QWidget* parent, const QString& label, bool checked,
                         const std::function<void(bool)>& onChange); // 开关行

// 创建颜色行
QWidget* xuMakeColorRow(QWidget* parent, const QString& label, const QColor& color,
                        const std::function<void(const QColor &)>& onChange); // 颜色行

// 创建小按钮
QPushButton* xuMakeButton(QWidget* parent, const QString& text, bool accent,
                          const std::function<void()>& onClick); // 按钮

// 创建标题标签
QLabel* xuMakeTitle(QWidget* parent, const QString& text); // 标题

// 创建一个带标题和内容布局的滚动面板
QWidget* xuMakeScrollPanel(QWidget * parent, QVBoxLayout * *outLayout); // 滚动面板

// 胶片条：显示已打开图片缩略图
class XuFilmstrip : public QListWidget // 胶片条
{
public:
    explicit XuFilmstrip(QWidget* parent = nullptr); // 构造
    void setThumbnails(const QStringList& paths); // 重建缩略图
    void setCurrentIndexSafe(int index); // 设置当前项
    std::function<void(int)> onSelected; // 选择回调
protected:
    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override; // 选择变化
};

#endif // XU_WIDGETS_H                                                          // 结束包含保护