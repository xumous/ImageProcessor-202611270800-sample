// -----------------------------------------------------------------------------
// xu_widgets.cpp —— 自定义控件实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_widgets.h"                                                         // 自身接口
#include "xu_common.h"                                                          // 公共工具
#include "xu_io.h"                                                              // 缩略图读取
#include "xu_theme.h"                                                           // 主题颜色

#include <QCheckBox>                                                            // 复选框
#include <QColorDialog>                                                         // 颜色对话框
#include <QComboBox>                                                            // 下拉框
#include <QHBoxLayout>                                                          // 水平布局
#include <QImageReader>                                                         // 图片读取
#include <QMouseEvent>                                                          // 鼠标事件
#include <QPainter>                                                             // 绘制
#include <QPainterPath>                                                         // 路径
#include <QPushButton>                                                          // 按钮
#include <QScrollArea>                                                          // 滚动区
#include <QSignalBlocker>                                                       // 信号阻断
#include <QTimer>                                                               // 定时器
#include <QVBoxLayout>                                                          // 垂直布局
#include <QWheelEvent>                                                          // 滚轮事件

// =============================== 图像查看器 ==================================

// 构造
XuViewer::XuViewer(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumSize(240, 200); // 最小尺寸
    setFocusPolicy(Qt::StrongFocus); // 可获取焦点
    setMouseTracking(true); // 鼠标跟踪
    setAttribute(Qt::WA_OpaquePaintEvent, false); // 允许透明
}

// 设置渲染图
void XuViewer::setImage(const QImage& image) // 设置图像
{
    m_image = image; // 保存
    if (m_fit) // 适应窗口模式
        m_offset = QPointF(); // 重置偏移
    update(); // 重绘
    if (onZoomChanged) // 有回调
        onZoomChanged(zoom()); // 通知缩放
}

// 设置原图
void XuViewer::setOriginal(const QImage& image) // 设置原图
{
    m_original = image; // 保存
    update(); // 重绘
}

// 前后对比
void XuViewer::setSplitEnabled(bool enabled) // 对比开关
{
    m_splitEnabled = enabled; // 保存
    if (!enabled) m_dragSplit = false; // 关闭时结束拖动
    update(); // 重绘
}

// 对比位置
void XuViewer::setSplitPosition(double position) // 对比位置
{
    m_split = xuClamp(position, 0.0, 1.0); // 钳制
    update(); // 重绘
}

// 人脸框
void XuViewer::setFaces(const QVector<QRect>& faces) // 人脸框
{
    m_faces = faces; // 保存
    update(); // 重绘
}

// 裁剪框
void XuViewer::setCropOverlay(bool enabled, const QRectF& normalizedRect) // 裁剪框
{
    m_cropEnabled = enabled; // 开关
    m_cropRect = normalizedRect; // 范围
    update(); // 重绘
}

// 裁剪比例（0 = 自由）
void XuViewer::setCropRatio(double ratio) // 比例
{
    m_cropRatio = std::max(0.0, ratio); // 保存
}

// 棋盘格
void XuViewer::setCheckerboard(bool enabled) // 棋盘格
{
    m_checker = enabled; // 保存
    update(); // 重绘
}

// 空状态文字
void XuViewer::setMessage(const QString& text) // 提示
{
    m_message = text; // 保存
    update(); // 重绘
}

// 适应窗口
void XuViewer::fitToWindow() // 适应
{
    m_fit = true; // 标记
    m_offset = QPointF(); // 重置偏移
    update(); // 重绘
    if (onZoomChanged) // 回调
        onZoomChanged(zoom()); // 通知
}

// 设置缩放
void XuViewer::setZoom(double zoom) // 设置缩放
{
    m_zoom = xuClamp(zoom, 0.02, 32.0); // 钳制
    m_fit = false; // 退出适应模式
    update(); // 重绘
    if (onZoomChanged) // 回调
        onZoomChanged(m_zoom); // 通知
}

// 放大
void XuViewer::zoomIn() // 放大
{
    setZoom(zoom() * 1.25); // 乘 1.25
}

// 缩小
void XuViewer::zoomOut() // 缩小
{
    setZoom(zoom() / 1.25); // 除 1.25
}

// 重置视图
void XuViewer::resetView() // 重置
{
    m_offset = QPointF(); // 偏移归零
    fitToWindow(); // 适应
}

// 目标绘制矩形
QRectF XuViewer::imageTargetRect() const // 图像矩形
{
    if (m_image.isNull()) // 没有图
        return QRectF(); // 返回空
    const QRectF avail = QRectF(rect()).adjusted(16, 16, -16, -16); // 可用区域
    double scale = m_zoom; // 缩放
    if (m_fit) // 适应模式
        scale = std::min(avail.width() / m_image.width(), avail.height() / m_image.height()); // 计算适应比例
    scale = std::max(0.01, scale); // 防止为零
    const double w = m_image.width() * scale; // 目标宽
    const double h = m_image.height() * scale; // 目标高
    const double cx = avail.center().x() + m_offset.x(); // 中心 x
    const double cy = avail.center().y() + m_offset.y(); // 中心 y
    return QRectF(cx - w / 2.0, cy - h / 2.0, w, h); // 目标矩形
}

// 控件坐标转图像归一化坐标
QPointF XuViewer::widgetToImage(const QPointF& point) const // 坐标转换
{
    const QRectF target = imageTargetRect(); // 目标矩形
    if (target.isEmpty()) // 空
        return QPointF(-1, -1); // 无效
    return QPointF((point.x() - target.x()) / target.width(),
                   (point.y() - target.y()) / target.height()); // 归一化
}

// 裁剪框在控件上的矩形
QRectF XuViewer::cropWidgetRect() const // 裁剪控件矩形
{
    const QRectF target = imageTargetRect(); // 图像区域
    return QRectF(target.x() + m_cropRect.x() * target.width(),
                  target.y() + m_cropRect.y() * target.height(),
                  m_cropRect.width() * target.width(),
                  m_cropRect.height() * target.height());
}

// 命中测试：返回鼠标落在哪个手柄/区域内
XuViewer::CropOp XuViewer::cropHitTest(const QPointF& point) const // 命中
{
    const QRectF crop = cropWidgetRect(); // 裁剪框
    const double grab = 10.0; // 手柄半径
    const QRectF outer = crop.adjusted(-grab, -grab, grab, grab); // 外扩
    if (!outer.contains(point)) // 框外
        return CropNew; // 新建
    const bool nearL = std::fabs(point.x() - crop.left()) <= grab; // 靠左
    const bool nearR = std::fabs(point.x() - crop.right()) <= grab; // 靠右
    const bool nearT = std::fabs(point.y() - crop.top()) <= grab; // 靠上
    const bool nearB = std::fabs(point.y() - crop.bottom()) <= grab; // 靠下
    if (nearL && nearT) return CropTopLeft;
    if (nearR && nearT) return CropTopRight;
    if (nearL && nearB) return CropBottomLeft;
    if (nearR && nearB) return CropBottomRight;
    if (nearL) return CropLeft;
    if (nearR) return CropRight;
    if (nearT) return CropTop;
    if (nearB) return CropBottom;
    return CropMove; // 内部移动
}

// 按拖动更新裁剪框
void XuViewer::applyCropDrag(const QPointF& unit) // 拖动
{
    const double minSize = 0.02; // 最小裁剪
    double l = m_cropStart.left(), t = m_cropStart.top();
    double r = m_cropStart.right(), b = m_cropStart.bottom();
    const double ux = xuClamp(unit.x(), 0.0, 1.0), uy = xuClamp(unit.y(), 0.0, 1.0);
    // 归一化坐标下的目标宽高比（宽度/高度）
    double k = 0.0;
    if (m_cropRatio > 0.0 && !m_image.isNull() && m_image.width() > 0)
        k = m_cropRatio * double(m_image.height()) / double(m_image.width());
    if (m_cropOp == CropMove) // 平移
    {
        double x = ux - m_cropOffset.x();
        double y = uy - m_cropOffset.y();
        x = xuClamp(x, 0.0, 1.0 - m_cropStart.width());
        y = xuClamp(y, 0.0, 1.0 - m_cropStart.height());
        m_cropRect = QRectF(x, y, m_cropStart.width(), m_cropStart.height());
        if (onCropChanged) onCropChanged(m_cropRect);
        update();
        return;
    }
    if (m_cropOp == CropNew) // 从空白处拖出新框
    {
        const double ax = xuClamp(m_cropAnchor.x(), 0.0, 1.0);
        const double ay = xuClamp(m_cropAnchor.y(), 0.0, 1.0);
        l = std::min(ax, ux);
        r = std::max(ax, ux);
        t = std::min(ay, uy);
        b = std::max(ay, uy);
        if (k > 0.0) // 保持比例
        {
            double w = std::max(minSize, r - l);
            double h = std::max(minSize, b - t);
            if (w / h > k) h = w / k;
            else w = h * k;
            if (ux < ax) l = r - w;
            else r = l + w;
            if (uy < ay) t = b - h;
            else b = t + h;
        }
    }
    else // 边/角
    {
        const bool leftEdge = m_cropOp == CropLeft || m_cropOp == CropTopLeft || m_cropOp == CropBottomLeft;
        const bool rightEdge = m_cropOp == CropRight || m_cropOp == CropTopRight || m_cropOp == CropBottomRight;
        const bool topEdge = m_cropOp == CropTop || m_cropOp == CropTopLeft || m_cropOp == CropTopRight;
        const bool bottomEdge = m_cropOp == CropBottom || m_cropOp == CropBottomLeft || m_cropOp == CropBottomRight;
        if (leftEdge) l = std::min(ux, r - minSize);
        if (rightEdge) r = std::max(ux, l + minSize);
        if (topEdge) t = std::min(uy, b - minSize);
        if (bottomEdge) b = std::max(uy, t + minSize);
        if (k > 0.0) // 保持比例
        {
            double w = r - l, h = b - t;
            if (leftEdge || rightEdge) // 以宽度为准，垂直居中
            {
                const double cy = (t + b) / 2.0;
                h = w / k;
                t = cy - h / 2.0;
                b = cy + h / 2.0;
            }
            else // 以高度为准，水平居中
            {
                const double cx = (l + r) / 2.0;
                w = h * k;
                l = cx - w / 2.0;
                r = cx + w / 2.0;
            }
        }
    }
    // 收进 0..1，必要时平移而非缩放
    QRectF rc(l, t, r - l, b - t);
    if (rc.width() > 1.0) rc.setWidth(1.0);
    if (rc.height() > 1.0) rc.setHeight(1.0);
    if (rc.width() < minSize) rc.setWidth(minSize);
    if (rc.height() < minSize) rc.setHeight(minSize);
    if (rc.left() < 0.0) rc.moveLeft(0.0);
    if (rc.top() < 0.0) rc.moveTop(0.0);
    if (rc.right() > 1.0) rc.moveRight(1.0);
    if (rc.bottom() > 1.0) rc.moveBottom(1.0);
    m_cropRect = rc;
    if (onCropChanged) onCropChanged(m_cropRect);
    update();
}

// 绘制
void XuViewer::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    painter.setRenderHint(QPainter::SmoothPixmapTransform, m_zoom < 1.0 || m_fit); // 缩小时平滑
    // 背景：跟随主题的半透明玻璃底（浅色主题为浅玻璃，深色主题为深玻璃）
    const QColor baseColor = palette().color(QPalette::Base); // 主题输入底色
    const QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    QPainterPath background; // 背景路径
    background.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14); // 圆角
    QColor plate = baseColor; // 背景色副本
    plate.setAlpha(170); // 半透明
    painter.fillPath(background, plate); // 玻璃底
    if (m_image.isNull()) // 没有图像
    {
        QColor hint = ink; // 提示文字
        hint.setAlpha(170); // 略淡
        painter.setPen(hint); // 文字颜色
        painter.drawText(rect(), Qt::AlignCenter,
                         m_message.isEmpty() ? QStringLiteral("拖入图片，或点击“打开”开始") : m_message); // 提示
        return; // 结束
    }
    const QRectF target = imageTargetRect(); // 目标矩形
    // 棋盘格（只在图像区域绘制）
    if (m_checker) // 开启
    {
        painter.save(); // 保存
        painter.setClipRect(target); // 裁剪到图像
        const int tile = 12; // 格子尺寸
        const bool lightPlate = baseColor.lightness() > 128; // 浅色主题
        const QColor tileA = lightPlate ? QColor(236, 238, 243) : QColor(52, 56, 62); // 亮格
        const QColor tileB = lightPlate ? QColor(218, 222, 229) : QColor(40, 44, 50); // 暗格
        for (int y = 0; y < int(target.height()); y += tile) // 逐行
        {
            for (int x = 0; x < int(target.width()); x += tile) // 逐列
            {
                const bool even = ((x / tile) + (y / tile)) % 2 == 0; // 奇偶
                painter.fillRect(QRectF(target.x() + x, target.y() + y, tile, tile),
                                 even ? tileA : tileB); // 画格
            }
        }
        painter.restore(); // 恢复
    }
    // 选择要绘制的图像
    const QImage& base = m_showOriginal && !m_original.isNull() ? m_original : m_image; // 当前图像
    // 左侧显示原图的区域（分屏对比时使用）
    const QRectF splitLeft(target.x(), target.y(), target.width() * m_split, target.height());
    painter.save(); // 保存
    painter.setClipRect(target); // 裁剪到图像
    painter.drawImage(target, base); // 绘制整图（默认是渲染效果）
    if (m_splitEnabled && !m_original.isNull() && !m_showOriginal) // 分屏对比
    {
        painter.setClipRect(splitLeft); // 只画左半
        painter.drawImage(target, m_original); // 左侧原图
        painter.setClipping(false); // 取消裁剪
        // 分割线
        const double lineX = target.x() + target.width() * m_split; // 线位置
        painter.setPen(QPen(QColor(255, 255, 255, 220), 2)); // 白线
        painter.drawLine(QPointF(lineX, target.top()), QPointF(lineX, target.bottom())); // 绘制
        // 中间圆形拖拽手柄
        painter.setBrush(QColor(255, 255, 255, 235)); // 白色圆点
        painter.setPen(QPen(QColor(24, 28, 34, 170), 1)); // 深色描边
        painter.drawEllipse(QPointF(lineX, target.center().y()), 7, 7); // 手柄
        painter.setBrush(Qt::NoBrush); // 复位
        // 标签
        painter.setPen(QColor(255, 255, 255, 230)); // 文字颜色
        painter.drawText(QRectF(target.left() + 8, target.top() + 8, 80, 20), Qt::AlignLeft,
                         QStringLiteral("原图")); // 左标签
        painter.drawText(QRectF(target.right() - 88, target.top() + 8, 80, 20), Qt::AlignRight,
                         QStringLiteral("效果")); // 右标签
    }
    painter.restore(); // 恢复
    // 图像外框
    QColor imageBorder = ink; // 外框颜色
    imageBorder.setAlpha(90); // 淡描边
    painter.setPen(QPen(imageBorder, 1)); // 描边
    painter.setBrush(Qt::NoBrush); // 无填充
    painter.drawRect(target); // 画框
    // 人脸框
    if (!m_faces.isEmpty()) // 有人脸
    {
        painter.setPen(QPen(QColor(255, 208, 80, 230), 2, Qt::DashLine)); // 黄色虚线
        for (const QRect& face : m_faces) // 遍历
        {
            const QRectF r(target.x() + double(face.x()) / m_image.width() * target.width(),
                           target.y() + double(face.y()) / m_image.height() * target.height(),
                           double(face.width()) / m_image.width() * target.width(),
                           double(face.height()) / m_image.height() * target.height()); // 映射
            painter.drawRoundedRect(r, 4, 4); // 画圆角框
        }
    }
    // 裁剪遮罩
    if (m_cropEnabled) // 开启
    {
        const QRectF crop(target.x() + m_cropRect.x() * target.width(),
                          target.y() + m_cropRect.y() * target.height(),
                          m_cropRect.width() * target.width(),
                          m_cropRect.height() * target.height()); // 裁剪区域
        QPainterPath outside; // 外部路径
        outside.addRect(target); // 整图
        QPainterPath inside; // 内部路径
        inside.addRect(crop); // 裁剪区
        painter.fillPath(outside.subtracted(inside), QColor(0, 0, 0, 130)); // 遮暗外部
        painter.setPen(QPen(QColor(255, 255, 255, 230), 1.5)); // 边框
        painter.drawRect(crop); // 画裁剪框
        // 三分线
        painter.setPen(QPen(QColor(255, 255, 255, 90), 1, Qt::DashLine)); // 辅助线
        for (int i = 1; i <= 2; ++i) // 两条线
        {
            painter.drawLine(QPointF(crop.left() + crop.width() * i / 3.0, crop.top()),
                             QPointF(crop.left() + crop.width() * i / 3.0, crop.bottom())); // 竖线
            painter.drawLine(QPointF(crop.left(), crop.top() + crop.height() * i / 3.0),
                             QPointF(crop.right(), crop.top() + crop.height() * i / 3.0)); // 横线
        }
        // 八个可拖拽手柄（ACR 风格）
        const double hs = 8.0; // 手柄边长
        auto drawHandle = [&](double x, double y)
        {
            painter.setPen(QPen(QColor(24, 28, 34, 210), 1)); // 深色描边
            painter.setBrush(QColor(255, 255, 255, 240)); // 白色手柄
            painter.drawRoundedRect(QRectF(x - hs / 2, y - hs / 2, hs, hs), 2, 2);
        };
        drawHandle(crop.left(), crop.top());
        drawHandle(crop.center().x(), crop.top());
        drawHandle(crop.right(), crop.top());
        drawHandle(crop.left(), crop.center().y());
        drawHandle(crop.right(), crop.center().y());
        drawHandle(crop.left(), crop.bottom());
        drawHandle(crop.center().x(), crop.bottom());
        drawHandle(crop.right(), crop.bottom());
    }
}

// 鼠标按下
void XuViewer::mousePressEvent(QMouseEvent* event) // 按下
{
    m_lastMouse = xuPointerPos(event); // 记录位置
    if (event->button() != Qt::LeftButton) // 只处理左键
        return; // 结束
    // 裁剪模式：拖动裁剪框（移动 / 八个手柄 / 框外新建）
    if (m_cropEnabled && !m_image.isNull()) // 裁剪中
    {
        QRectF target = imageTargetRect(); // 图像区域
        if (!target.contains(xuPointerPos(event))) // 图像外
            return; // 结束
        m_cropOp = cropHitTest(xuPointerPos(event)); // 命中
        m_cropStart = m_cropRect; // 保存起点
        m_cropAnchor = widgetToImage(xuPointerPos(event)); // 起点
        m_cropOffset = m_cropAnchor - QPointF(m_cropRect.left(), m_cropRect.top()); // 移动偏移
        if (m_cropOp == CropNew) // 框外新建
            m_cropRect = QRectF(xuClamp(m_cropAnchor.x(), 0.0, 1.0),
                                xuClamp(m_cropAnchor.y(), 0.0, 1.0), 0.02, 0.02);
        update();
        return; // 不进入平移
    }
    // 前后对比：靠近分割线时拖动它
    if (m_splitEnabled && !m_image.isNull()) // 分屏模式
    {
        const QRectF target = imageTargetRect(); // 图像区域
        const double lineX = target.x() + target.width() * m_split; // 线位置
        if (target.contains(xuPointerPos(event)) && std::fabs(xuPointerPos(event).x() - lineX) <= 12.0) // 命中
        {
            m_dragSplit = true; // 开始拖动
            setCursor(Qt::SizeHorCursor); // 水平缩放光标
            return; // 结束
        }
    }
    if (event->modifiers() & Qt::AltModifier) // Alt+左键：按原图
    {
        m_showOriginal = true; // 显示原图
        update(); // 重绘
        return; // 结束
    }
    if (!m_image.isNull() && !m_splitEnabled) // 普通点击
    {
        const QPointF unit = widgetToImage(xuPointerPos(event)); // 转换坐标
        if (unit.x() >= 0 && unit.x() <= 1 && unit.y() >= 0 && unit.y() <= 1) // 在图内
        {
            if (onImageClicked) // 有回调
                onImageClicked(unit); // 通知（用于白平衡吸管）
        }
    }
    m_panning = true; // 允许平移
    setCursor(Qt::ClosedHandCursor); // 抓手光标
}

// 鼠标移动
void XuViewer::mouseMoveEvent(QMouseEvent* event) // 移动
{
    if (m_cropOp != CropNone) // 正在拖裁剪框
    {
        applyCropDrag(widgetToImage(xuPointerPos(event))); // 更新
        return; // 结束
    }
    if (m_dragSplit) // 拖动分割线
    {
        const QRectF target = imageTargetRect(); // 图像区域
        if (target.width() > 0.0) // 有效
        {
            m_split = xuClamp((xuPointerPos(event).x() - target.x()) / target.width(), 0.0, 1.0); // 新位置
            update(); // 重绘
        }
        return; // 结束
    }
    if (m_splitEnabled && !m_image.isNull()) // 分屏模式：靠近线时换光标
    {
        const QRectF target = imageTargetRect(); // 图像区域
        const double lineX = target.x() + target.width() * m_split; // 线位置
        if (std::fabs(xuPointerPos(event).x() - lineX) <= 12.0) // 靠近
            setCursor(Qt::SizeHorCursor); // 水平缩放光标
        else
            setCursor(Qt::ArrowCursor); // 普通
    }
    if (m_cropEnabled && !m_image.isNull()) // 裁剪模式：只更新光标
    {
        switch (cropHitTest(xuPointerPos(event))) // 命中
        {
        case CropTopLeft:
        case CropBottomRight:
            setCursor(Qt::SizeFDiagCursor); // 斜向
            break;
        case CropTopRight:
        case CropBottomLeft:
            setCursor(Qt::SizeBDiagCursor); // 反向斜向
            break;
        case CropLeft:
        case CropRight:
            setCursor(Qt::SizeHorCursor); // 水平
            break;
        case CropTop:
        case CropBottom:
            setCursor(Qt::SizeVerCursor); // 垂直
            break;
        case CropMove:
            setCursor(Qt::OpenHandCursor); // 移动
            break;
        default:
            setCursor(Qt::CrossCursor); // 新建
        }
        return; // 裁剪时不平移
    }
    if (m_panning) // 拖动中
    {
        const QPointF delta = xuPointerPos(event) - m_lastMouse; // 位移
        m_offset += delta; // 累加偏移
        m_lastMouse = xuPointerPos(event); // 更新
        if (m_fit) // 适应模式下
        {
            m_fit = false; // 退出适应
            m_zoom = zoom(); // 锁定当前比例
        }
        update(); // 重绘
    }
}

// 鼠标松开
void XuViewer::mouseReleaseEvent(QMouseEvent* event) // 松开
{
    Q_UNUSED(event) // 未使用
    if (m_cropOp != CropNone) // 结束裁剪拖动
    {
        m_cropOp = CropNone; // 复位
        setCursor(m_cropEnabled ? Qt::CrossCursor : Qt::ArrowCursor); // 光标
        if (onCropFinished) onCropFinished(); // 通知
        update(); // 重绘
        return; // 结束
    }
    if (m_dragSplit) // 结束分割线拖动
    {
        m_dragSplit = false; // 复位
        setCursor(Qt::ArrowCursor); // 光标
        update(); // 重绘
        return; // 结束
    }
    m_panning = false; // 结束拖动
    m_showOriginal = false; // 恢复渲染图
    setCursor(Qt::ArrowCursor); // 恢复光标
    update(); // 重绘
}

// 双击
void XuViewer::mouseDoubleClickEvent(QMouseEvent* event) // 双击
{
    Q_UNUSED(event) // 未使用
    if (m_cropEnabled) // 裁剪时不缩放
        return; // 结束
    if (m_fit) // 当前适应
        setZoom(1.0); // 切到 100%
    else // 当前缩放
        fitToWindow(); // 回到适应
    if (onDoubleClicked) // 回调
        onDoubleClicked(); // 通知
}

// 滚轮缩放
void XuViewer::wheelEvent(QWheelEvent* event) // 滚轮
{
    if (m_image.isNull()) // 没有图
        return; // 返回
    const QPointF pos = xuPointerPos(event); // 鼠标位置
    const QRectF oldTarget = imageTargetRect(); // 旧矩形
    const double oldScale = oldTarget.width() / m_image.width(); // 旧缩放
    const QPointF imagePoint((pos.x() - oldTarget.x()) / oldScale,
                             (pos.y() - oldTarget.y()) / oldScale); // 鼠标下的图像坐标
    const double factor = event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15; // 缩放系数
    const double newZoom = xuClamp(oldScale * factor, 0.02, 32.0); // 新缩放
    m_fit = false; // 退出适应
    m_zoom = newZoom; // 保存
    // 计算让鼠标下图像点保持在原位置所需的偏移
    const QRectF avail = QRectF(rect()).adjusted(16, 16, -16, -16); // 可用区域
    const double newW = m_image.width() * newZoom; // 新宽
    const double newH = m_image.height() * newZoom; // 新高
    const double cx = avail.center().x(); // 中心 x
    const double cy = avail.center().y(); // 中心 y
    const double baseLeft = cx - newW / 2.0; // 无偏移左上
    const double baseTop = cy - newH / 2.0; // 无偏移左上
    m_offset.setX(pos.x() - imagePoint.x() * newZoom - baseLeft); // 偏移 x
    m_offset.setY(pos.y() - imagePoint.y() * newZoom - baseTop); // 偏移 y
    update(); // 重绘
    if (onZoomChanged) // 回调
        onZoomChanged(newZoom); // 通知
}

// 尺寸变化
void XuViewer::resizeEvent(QResizeEvent* event) // 尺寸
{
    QWidget::resizeEvent(event); // 基类处理
    if (m_fit && onZoomChanged) // 适应模式
        onZoomChanged(zoom()); // 更新缩放显示
}

// =============================== 直方图 =====================================

// 构造
XuHistogramWidget::XuHistogramWidget(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumHeight(110); // 最小高度
}

// 设置数据
void XuHistogramWidget::setData(const XuHistogramData& data) // 设置数据
{
    m_data = data; // 保存
    update(); // 重绘
}

// 剪切提示
void XuHistogramWidget::setShowClipping(bool show) // 剪切提示
{
    m_showClipping = show; // 保存
    update(); // 重绘
}

// 绘制
void XuHistogramWidget::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    const QColor baseColor = palette().color(QPalette::Base); // 主题底色
    const QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    const QRectF area = QRectF(rect()).adjusted(6, 6, -6, -6); // 绘图区
    QPainterPath background; // 背景
    background.addRoundedRect(area, 8, 8); // 圆角
    QColor plate = baseColor; // 背景色
    plate.setAlpha(110); // 半透明
    painter.fillPath(background, plate); // 半透明底
    QColor grid = ink; // 网格颜色
    grid.setAlpha(35); // 很淡
    painter.setPen(QPen(grid, 1)); // 网格画笔
    for (int i = 1; i < 4; ++i) // 网格
    {
        const double y = area.top() + area.height() * i / 4.0; // 水平线
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y)); // 绘制
    }
    // 绘制四条曲线
    auto drawCurve = [&](const int values[256], const QColor& color, bool filled)
    {
        // 内部函数
        QPainterPath path; // 路径
        path.moveTo(area.left(), area.bottom()); // 起点
        for (int i = 0; i < 256; ++i) // 逐级
        {
            const double x = area.left() + area.width() * i / 255.0; // x
            const double norm = std::sqrt(double(values[i]) / std::max(1, m_data.maxCount)); // 开方让细节可见
            const double y = area.bottom() - area.height() * xuClamp(norm, 0.0, 1.0); // y
            path.lineTo(x, y); // 连线
        }
        path.lineTo(area.right(), area.bottom()); // 收尾
        path.closeSubpath(); // 闭合
        if (filled) // 填充模式
        {
            QColor fill = color; // 副本
            fill.setAlpha(60); // 半透明
            painter.fillPath(path, fill); // 填充
        }
        painter.setPen(QPen(color, 1.4)); // 线条颜色
        painter.setBrush(Qt::NoBrush); // 无填充
        painter.drawPath(path); // 绘制
    };
    // 亮度先画，作为底
    QColor lumaColor = ink; // 亮度颜色
    lumaColor.setAlpha(150); // 半透明
    drawCurve(m_data.luma, lumaColor, false); // 亮度曲线
    drawCurve(m_data.red, QColor(255, 92, 92, 220), false); // 红
    drawCurve(m_data.green, QColor(84, 220, 120, 220), false); // 绿
    drawCurve(m_data.blue, QColor(96, 150, 255, 220), false); // 蓝
    // 剪切提示：左右两端高柱
    if (m_showClipping) // 开启
    {
        const double leftShadow = double(m_data.luma[0]) / std::max(1, m_data.maxCount); // 暗部剪切
        const double rightShadow = double(m_data.luma[255]) / std::max(1, m_data.maxCount); // 高光剪切
        if (leftShadow > 0.02) // 有暗部剪切
            painter.fillRect(QRectF(area.left(), area.top(), 4, area.height()), QColor(80, 140, 255, 180)); // 蓝标
        if (rightShadow > 0.02) // 有高光剪切
            painter.fillRect(QRectF(area.right() - 4, area.top(), 4, area.height()), QColor(255, 90, 90, 180)); // 红标
    }
}

// =============================== 曲线编辑器 =================================

// 构造
XuCurveEditor::XuCurveEditor(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumHeight(210); // 最小高度
    m_curve.reset(); // 默认线性
}

// 设置曲线
void XuCurveEditor::setCurveSet(const XuCurveSet& curve) // 设置曲线
{
    m_curve = curve; // 保存
    update(); // 重绘
}

// 切换通道
void XuCurveEditor::setChannel(int channel) // 通道
{
    m_channel = xuClampInt(channel, 0, 3); // 限制
    update(); // 重绘
}

// 当前通道点集
XuCurvePoints* XuCurveEditor::activePoints() // 取点集
{
    switch (m_channel) // 分发
    {
    case 1: return &m_curve.red; // 红
    case 2: return &m_curve.green; // 绿
    case 3: return &m_curve.blue; // 蓝
    default: return &m_curve.rgb; // 主
    }
}

// 绘图区
QRectF XuCurveEditor::plotRect() const // 绘图区
{
    return QRectF(rect()).adjusted(10, 10, -10, -10); // 内缩
}

// 单位坐标转控件
QPointF XuCurveEditor::toWidget(const QPointF& unit) const // 转换
{
    const QRectF area = plotRect(); // 区域
    return QPointF(area.left() + unit.x() * area.width(), area.bottom() - unit.y() * area.height()); // 映射
}

// 控件坐标转单位
QPointF XuCurveEditor::toUnit(const QPointF& widget) const // 转换
{
    const QRectF area = plotRect(); // 区域
    return QPointF(xuClamp((widget.x() - area.left()) / area.width(), 0.0, 1.0),
                   xuClamp((area.bottom() - widget.y()) / area.height(), 0.0, 1.0)); // 映射
}

// 绘制
void XuCurveEditor::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    const QColor baseColor = palette().color(QPalette::Base); // 主题底色
    const QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    const QColor accent = palette().color(QPalette::Highlight); // 主题强调色
    const QRectF area = plotRect(); // 区域
    QPainterPath background; // 背景
    background.addRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 8, 8); // 圆角
    QColor plate = baseColor; // 背景色
    plate.setAlpha(110); // 半透明
    painter.fillPath(background, plate); // 半透明
    // 网格
    QColor grid = ink; // 网格颜色
    grid.setAlpha(35); // 很淡
    painter.setPen(QPen(grid, 1)); // 网格色
    for (int i = 0; i <= 4; ++i) // 5 条线
    {
        const double x = area.left() + area.width() * i / 4.0; // 竖线
        const double y = area.top() + area.height() * i / 4.0; // 横线
        painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom())); // 绘制
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y)); // 绘制
    }
    // 对角参考线
    QColor diagonal = ink; // 对角线颜色
    diagonal.setAlpha(90); // 淡虚线
    painter.setPen(QPen(diagonal, 1, Qt::DashLine)); // 虚线
    painter.drawLine(area.bottomLeft(), area.topRight()); // 对角线
    // 曲线
    const XuCurvePoints* points = nullptr; // 当前点
    QColor color = accent; // 主曲线颜色（跟随主题）
    if (m_channel == 1)
    {
        points = &m_curve.red;
        color = QColor(255, 100, 100);
    } // 红
    else if (m_channel == 2)
    {
        points = &m_curve.green;
        color = QColor(100, 230, 130);
    } // 绿
    else if (m_channel == 3)
    {
        points = &m_curve.blue;
        color = QColor(110, 160, 255);
    } // 蓝
    else points = &m_curve.rgb; // 主
    QPainterPath curvePath; // 曲线路径
    bool started = false; // 是否开始
    for (int i = 0; i <= 255; ++i) // 采样
    {
        const double x = i / 255.0; // 输入
        const double y = xuSampleCurve(*points, x); // 输出
        const QPointF p = toWidget(QPointF(x, y)); // 坐标
        if (!started)
        {
            curvePath.moveTo(p);
            started = true;
        } // 起点
        else curvePath.lineTo(p); // 连线
    }
    painter.setPen(QPen(QColor(0, 0, 0, 70), 3.0)); // 阴影
    painter.setBrush(Qt::NoBrush); // 无填充
    painter.drawPath(curvePath); // 绘制
    painter.setPen(QPen(color, 2.0)); // 主色
    painter.drawPath(curvePath); // 绘制
    // 控制点
    QColor pointFill = baseColor; // 点填充
    pointFill.setAlpha(255); // 不透明
    for (const QPointF& point : *points) // 遍历
    {
        const QPointF p = toWidget(point); // 坐标
        painter.setBrush(pointFill); // 点填充
        painter.setPen(QPen(color, 2)); // 点描边
        painter.drawEllipse(p, 4.5, 4.5); // 画点
    }
}

// 鼠标按下
void XuCurveEditor::mousePressEvent(QMouseEvent* event) // 按下
{
    if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton) // 只处理左右键
        return; // 返回
    XuCurvePoints* points = activePoints(); // 点集
    xuNormalizeCurve(*points); // 规范化
    // 查找最近点
    int nearest = -1; // 最近索引
    double best = 10.0; // 10 像素阈值
    for (int i = 0; i < points->size(); ++i) // 遍历
    {
        const QPointF p = toWidget((*points)[i]); // 坐标
        const double distance = std::hypot(p.x() - xuPointerPos(event).x(), p.y() - xuPointerPos(event).y()); // 距离
        if (distance < best) // 更近
        {
            best = distance; // 记录
            nearest = i; // 索引
        }
    }
    if (event->button() == Qt::RightButton) // 右键删除
    {
        if (nearest > 0 && nearest < points->size() - 1) // 不能删端点
        {
            points->removeAt(nearest); // 删除
            xuNormalizeCurve(*points); // 规范化
            update(); // 重绘
            if (onCurveChanged) onCurveChanged(); // 回调
        }
        return; // 结束
    }
    if (nearest < 0) // 没点到点
    {
        const QPointF unit = toUnit(xuPointerPos(event)); // 转单位
        points->append(unit); // 新增点
        xuNormalizeCurve(*points); // 规范化
        // 重新找索引
        for (int i = 0; i < points->size(); ++i) // 查找
            if (std::fabs((*points)[i].x() - unit.x()) < 1e-4) // 匹配
                nearest = i; // 记录
    }
    m_dragIndex = nearest; // 开始拖动
    update(); // 重绘
}

// 鼠标移动
void XuCurveEditor::mouseMoveEvent(QMouseEvent* event) // 移动
{
    if (m_dragIndex < 0) // 没在拖动
        return; // 返回
    XuCurvePoints* points = activePoints(); // 点集
    if (m_dragIndex >= points->size()) // 索引越界
        return; // 返回
    const QPointF unit = toUnit(xuPointerPos(event)); // 新位置
    const bool isFirst = m_dragIndex == 0; // 首点
    const bool isLast = m_dragIndex == points->size() - 1; // 末点
    double x = isFirst ? 0.0 : (isLast ? 1.0 : unit.x()); // 首末点固定 x
    // 限制在相邻点之间，保持 x 递增
    if (!isFirst && !isLast) // 中间点
    {
        const double left = (*points)[m_dragIndex - 1].x() + 0.005; // 左界
        const double right = (*points)[m_dragIndex + 1].x() - 0.005; // 右界
        x = xuClamp(x, left, right); // 钳制
    }
    (*points)[m_dragIndex] = QPointF(x, unit.y()); // 更新
    update(); // 重绘
    if (onCurveChanged) onCurveChanged(); // 回调
}

// 鼠标松开
void XuCurveEditor::mouseReleaseEvent(QMouseEvent* event) // 松开
{
    Q_UNUSED(event) // 未使用
    if (m_dragIndex >= 0) // 拖动过
    {
        m_dragIndex = -1; // 结束
        xuNormalizeCurve(*activePoints()); // 规范化
        update(); // 重绘
    }
}

// 双击删除
void XuCurveEditor::mouseDoubleClickEvent(QMouseEvent* event) // 双击
{
    Q_UNUSED(event) // 未使用
    // 双击交给按下逻辑处理（右键删除更明确）
}

// =============================== 玻璃分组框 =================================

// 构造
XuSectionBox::XuSectionBox(const QString& title, QWidget* parent) // 构造
    : QFrame(parent) // 基类
{
    setObjectName(QStringLiteral("sectionBox")); // 对象名（样式表用）
    QVBoxLayout* mainLayout = new QVBoxLayout(this); // 主布局
    mainLayout->setContentsMargins(10, 6, 10, 10); // 边距（对齐任务9的卡片内边距）
    mainLayout->setSpacing(6); // 间距
    m_titleLabel = new QLabel(QStringLiteral("▼ ") + title, this); // 标题（使用字体自带的三角符号）
    m_titleLabel->setObjectName(QStringLiteral("sectionTitle")); // 样式名
    m_titleLabel->setCursor(Qt::PointingHandCursor); // 手型光标
    mainLayout->addWidget(m_titleLabel); // 加入
    m_content = new QWidget(this); // 内容容器
    m_contentLayout = new QVBoxLayout(m_content); // 内容布局
    m_contentLayout->setContentsMargins(0, 0, 0, 0); // 无边距
    m_contentLayout->setSpacing(6); // 间距
    mainLayout->addWidget(m_content); // 加入
    m_collapsed = false; // 默认展开
}

// 折叠
void XuSectionBox::setCollapsed(bool collapsed) // 折叠
{
    m_collapsed = collapsed; // 保存
    m_content->setVisible(!collapsed); // 控制可见
    const QString text = m_titleLabel->text(); // 当前文字
    const QString base = text.mid(2); // 去掉箭头
    m_titleLabel->setText((collapsed ? QStringLiteral("▶ ") : QStringLiteral("▼ ")) + base); // 更新箭头
}

// 改标题
void XuSectionBox::setTitle(const QString& title) // 标题
{
    m_titleLabel->setText((m_collapsed ? QStringLiteral("▶ ") : QStringLiteral("▼ ")) + title); // 更新
}

// 设置主题配色
void XuSectionBox::setColors(const QColor& panel, const QColor& border, const QColor& title) // 配色
{
    m_panelColor = panel; // 卡片底色
    m_borderColor = border; // 卡片描边
    setTitleColor(title); // 标题颜色
}

// 设置标题颜色
void XuSectionBox::setTitleColor(const QColor& title) // 标题颜色
{
    m_titleColor = title; // 保存
    if (m_titleLabel) // 有标题
        m_titleLabel->setStyleSheet(
            QStringLiteral("color: rgba(%1,%2,%3,%4%); font-weight: 700; background: transparent;")
            .arg(title.red()).arg(title.green()).arg(title.blue())
            .arg(title.alpha() * 100 / 255)); // 内联样式覆盖
    update(); // 重绘
}

// 绘制
void XuSectionBox::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, true); // 抗锯齿
    QPainterPath path; // 路径
    path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10); // 圆角
    painter.fillPath(path, m_panelColor); // 玻璃卡片底色
    painter.setPen(QPen(m_borderColor, 1)); // 描边
    painter.drawPath(path); // 绘制
}

// 点击标题折叠
void XuSectionBox::mousePressEvent(QMouseEvent* event) // 点击
{
    if (xuPointerPos(event).y() < 28) // 标题区域
        setCollapsed(!m_collapsed); // 切换折叠
    QFrame::mousePressEvent(event); // 基类
}

// =============================== 控件工厂 ===================================

// 滑块行
XuSliderRow xuMakeSliderRow(QWidget* parent, const QString& label, double minimum, double maximum,
                            double value, double step, int decimals,
                            const std::function<void(double)>& onChange) // 滑块行
{
    XuSliderRow row; // 结果
    row.widget = new QWidget(parent); // 容器
    QVBoxLayout* layout = new QVBoxLayout(row.widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    layout->setSpacing(2); // 间距
    QHBoxLayout* header = new QHBoxLayout(); // 顶部行
    QLabel* labelWidget = new QLabel(label, row.widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    row.value = new QLabel(QString::number(value, 'f', decimals), row.widget); // 数值
    row.value->setObjectName(QStringLiteral("valueLabel")); // 样式
    header->addWidget(labelWidget); // 左标签
    header->addStretch(1); // 弹簧
    header->addWidget(row.value); // 右数值
    row.value->setVisible(false); // 顶部数值隐藏（避免与右侧数值框重复）
    layout->addLayout(header); // 加入
    QHBoxLayout* body = new QHBoxLayout(); // 主体行
    row.slider = new QSlider(Qt::Horizontal, row.widget); // 滑块
    row.slider->setRange(0, 1000); // 0..1000 映射
    row.spin = new QDoubleSpinBox(row.widget); // 数值框
    row.spin->setRange(minimum, maximum); // 范围
    row.spin->setSingleStep(step); // 步长
    row.spin->setDecimals(decimals); // 小数位
    row.spin->setValue(value); // 初始值
    row.spin->setFixedWidth(int(std::lround(76.0 * xuUiScale()))); // 固定宽（跟随界面缩放）
    row.spin->setButtonSymbols(QAbstractSpinBox::NoButtons); // 无按钮
    const double span = maximum - minimum; // 跨度
    const int sliderValue = span > 1e-9 ? int(std::lround((value - minimum) / span * 1000.0)) : 0; // 映射
    row.slider->setValue(xuClampInt(sliderValue, 0, 1000)); // 设置滑块
    body->addWidget(row.slider, 1); // 滑块占满
    body->addWidget(row.spin); // 数值框
    layout->addLayout(body); // 加入
    QObject::connect(row.slider, &QSlider::valueChanged, row.widget, [=](int v)
    {
        // 滑块变化
        const double actual = minimum + span * v / 1000.0; // 映射
        if (row.spin) // 有数值框
        {
            QSignalBlocker blocker(row.spin); // 阻止回环
            row.spin->setValue(actual); // 同步
        }
        if (row.value) // 数值标签
            row.value->setText(QString::number(actual, 'f', decimals)); // 显示
        if (onChange) // 回调
            onChange(actual); // 通知
    });
    QObject::connect(row.spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), row.widget, [=](double v)
    {
        // 数值框变化
        const int slider = span > 1e-9 ? int(std::lround((v - minimum) / span * 1000.0)) : 0; // 映射
        QSignalBlocker blocker(row.slider); // 阻止回环
        row.slider->setValue(xuClampInt(slider, 0, 1000)); // 同步滑块
        if (row.value) // 数值标签
            row.value->setText(QString::number(v, 'f', decimals)); // 显示
        if (onChange) // 回调
            onChange(v); // 通知
    });
    return row; // 返回
}

// 下拉行
QWidget* xuMakeComboRow(QWidget* parent, const QString& label, const QStringList& items,
                        int current, const std::function<void(int)>& onChange) // 下拉
{
    QWidget* widget = new QWidget(parent); // 容器
    QHBoxLayout* layout = new QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QLabel* labelWidget = new QLabel(label, widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    labelWidget->setMinimumWidth(76); // 固定宽
    QComboBox* combo = new QComboBox(widget); // 下拉
    combo->addItems(items); // 填充
    combo->setCurrentIndex(xuClampInt(current, 0, std::max(0, int(items.size()) - 1))); // 当前项
    layout->addWidget(labelWidget); // 加入标签
    layout->addWidget(combo, 1); // 下拉占满
    QObject::connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), widget, [=](int index)
    {
        // 变化
        if (onChange) // 有回调
            onChange(index); // 通知
    });
    return widget; // 返回
}

// 开关行
QWidget* xuMakeSwitchRow(QWidget* parent, const QString& label, bool checked,
                         const std::function<void(bool)>& onChange) // 开关
{
    QWidget* widget = new QWidget(parent); // 容器
    QHBoxLayout* layout = new QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QCheckBox* box = new QCheckBox(label, widget); // 复选框
    box->setChecked(checked); // 初始值
    layout->addWidget(box); // 加入
    layout->addStretch(1); // 弹簧
    QObject::connect(box, &QCheckBox::toggled, widget, [=](bool value)
    {
        // 变化
        if (onChange) // 有回调
            onChange(value); // 通知
    });
    return widget; // 返回
}

// 颜色行
QWidget* xuMakeColorRow(QWidget* parent, const QString& label, const QColor& color,
                        const std::function<void(const QColor &)>& onChange) // 颜色
{
    QWidget* widget = new QWidget(parent); // 容器
    QHBoxLayout* layout = new QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QLabel* labelWidget = new QLabel(label, widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    labelWidget->setMinimumWidth(76); // 宽度
    QPushButton* button = new QPushButton(QStringLiteral("选择颜色"), widget); // 按钮
    QColor current = color; // 当前颜色
    auto refresh = [=](const QColor& c)
    {
        // 刷新按钮颜色
        button->setStyleSheet(QStringLiteral("background:%1; color:%2;")
            .arg(xuCssColor(c),
                 c.lightness() > 128 ? QStringLiteral("#111") : QStringLiteral("#fff"))); // 设样式
    };
    refresh(current); // 初始刷新
    layout->addWidget(labelWidget); // 加入
    layout->addWidget(button, 1); // 按钮占满
    QObject::connect(button, &QPushButton::clicked, widget, [=]() mutable
    {
        // 点击
        const QColor picked = QColorDialog::getColor(current, widget, QStringLiteral("选择颜色"),
                                                     QColorDialog::ShowAlphaChannel); // 选择
        if (picked.isValid()) // 有效
        {
            current = picked; // 更新
            refresh(current); // 刷新
            if (onChange) // 回调
                onChange(current); // 通知
        }
    });
    return widget; // 返回
}

// 按钮
QPushButton* xuMakeButton(QWidget* parent, const QString& text, bool accent,
                          const std::function<void()>& onClick) // 按钮
{
    QPushButton* button = new QPushButton(text, parent); // 创建
    if (accent) // 强调
        button->setObjectName(QStringLiteral("accentButton")); // 样式名
    button->setCursor(Qt::PointingHandCursor); // 手型
    QObject::connect(button, &QPushButton::clicked, button, [=]()
    {
        // 点击
        if (onClick) // 有回调
            onClick(); // 通知
    });
    return button; // 返回
}

// 标题
QLabel* xuMakeTitle(QWidget* parent, const QString& text) // 标题
{
    QLabel* label = new QLabel(text, parent); // 标签
    label->setObjectName(QStringLiteral("sectionTitle")); // 样式
    return label; // 返回
}

// 滚动面板
QWidget* xuMakeScrollPanel(QWidget* parent, QVBoxLayout** outLayout) // 滚动面板
{
    QScrollArea* area = new QScrollArea(parent); // 滚动区
    area->setWidgetResizable(true); // 自适应
    area->setFrameShape(QFrame::NoFrame); // 无边框
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // 无横向滚动
    QWidget* content = new QWidget(area); // 内容
    content->setObjectName(QStringLiteral("scrollContent")); // 对象名
    QVBoxLayout* layout = new QVBoxLayout(content); // 内容布局
    layout->setContentsMargins(6, 6, 6, 6); // 边距
    layout->setSpacing(8); // 间距
    area->setWidget(content); // 设置内容
    if (outLayout) // 输出布局
        *outLayout = layout; // 返回
    return area; // 返回滚动区
}

// =============================== 胶片条 =====================================

// 构造
XuFilmstrip::XuFilmstrip(QWidget* parent) // 构造
    : QListWidget(parent) // 基类
{
    setViewMode(QListView::IconMode); // 图标模式
    setFlow(QListView::LeftToRight); // 横向排列
    setWrapping(false); // 不换行
    setResizeMode(QListView::Adjust); // 自适应
    setIconSize(QSize(76, 60)); // 图标大小
    setGridSize(QSize(88, 82)); // 格子大小
    setSpacing(3); // 间距
    setMovement(QListView::Static); // 不允许拖动
    setFixedHeight(96); // 固定高
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // 无竖向滚动
    setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel); // 平滑滚动
}

// 重建缩略图
void XuFilmstrip::setThumbnails(const QStringList& paths) // 设置列表
{
    clear(); // 清空
    for (const QString& path : paths) // 遍历
    {
        QImageReader reader(path); // 读取器
        reader.setAutoTransform(true); // 自动旋转
        const QSize size = reader.size(); // 原始尺寸
        if (size.isValid()) // 有效
        {
            const QSize target = size.scaled(76, 60, Qt::KeepAspectRatio); // 缩略尺寸
            reader.setScaledSize(target); // 设置缩放
        }
        const QImage thumb = reader.read(); // 读取缩略图
        QListWidgetItem* item = new QListWidgetItem(this); // 条目
        item->setIcon(QIcon(QPixmap::fromImage(thumb))); // 图标
        item->setText(QFileInfo(path).fileName()); // 文件名
        item->setToolTip(path); // 提示
        item->setData(Qt::UserRole, path); // 保存路径
    }
}

// 设置当前项
void XuFilmstrip::setCurrentIndexSafe(int index) // 当前项
{
    if (index >= 0 && index < count()) // 有效
        setCurrentRow(index); // 设置
}

// 选择变化
void XuFilmstrip::currentChanged(const QModelIndex& current, const QModelIndex& previous) // 选择
{
    QListWidget::currentChanged(current, previous); // 基类
    if (current.isValid() && onSelected) // 有效
        onSelected(current.row()); // 回调
}