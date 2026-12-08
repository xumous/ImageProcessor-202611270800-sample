#include "xu_cn_keywords.h"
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
影像查看器::影像查看器(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumSize(240, 200); // 最小尺寸
    setFocusPolicy(Qt::StrongFocus); // 可获取焦点
    setMouseTracking(真); // 鼠标跟踪
    setAttribute(Qt::WA_OpaquePaintEvent, 假); // 允许透明
}

// 设置渲染图
空类型 影像查看器::设置图像(常量 QImage& image) // 设置图像
{
    m_图像 = image; // 保存
    如果(m_适应) // 适应窗口模式
    m_偏移 = QPointF(); // 重置偏移
    update(); // 重绘
    如果(onZoomChanged) // 有回调
    onZoomChanged(zoom()); // 通知缩放
}

// 设置原图
空类型 影像查看器::设置原图(常量 QImage& image) // 设置原图
{
    m_原图 = image; // 保存
    update(); // 重绘
}

// 前后对比
空类型 影像查看器::设置对比开关(布尔 enabled) // 对比开关
{
    m_对比启用 = enabled; // 保存
    如果(!enabled)
    m_拖动对比线 = 假; // 关闭时结束拖动
    update(); // 重绘
}

// 对比位置
空类型 影像查看器::设置对比位置(双精度 position) // 对比位置
{
    m_对比位置 = 钳制(position, 0.0, 1.0); // 钳制
    update(); // 重绘
}

// 人脸框
空类型 影像查看器::设置人脸框(常量 QVector<QRect>& faces) // 人脸框
{
    m_人脸框 = faces; // 保存
    update(); // 重绘
}

// 裁剪框
空类型 影像查看器::设置裁剪遮罩(布尔 enabled, 常量 QRectF& normalizedRect) // 裁剪框
{
    m_裁剪启用 = enabled; // 开关
    m_裁剪矩形 = normalizedRect; // 范围
    update(); // 重绘
}

// 裁剪比例（0 = 自由）
空类型 影像查看器::设置裁剪比例(双精度 ratio) // 比例
{
    m_裁剪比例 = std::max(0.0, ratio); // 保存
}

// 棋盘格
空类型 影像查看器::设置棋盘格(布尔 enabled) // 棋盘格
{
    m_棋盘格 = enabled; // 保存
    update(); // 重绘
}

// 空状态文字
空类型 影像查看器::设置提示(常量 QString& text) // 提示
{
    m_提示文字 = text; // 保存
    update(); // 重绘
}

// 适应窗口
空类型 影像查看器::适应窗口() // 适应
{
    m_适应 = 真; // 标记
    m_偏移 = QPointF(); // 重置偏移
    update(); // 重绘
    如果(onZoomChanged) // 回调
    onZoomChanged(zoom()); // 通知
}

// 设置缩放
空类型 影像查看器::设置缩放(双精度 zoom) // 设置缩放
{
    m_缩放 = 钳制(zoom, 0.02, 32.0); // 钳制
    m_适应 = 假; // 退出适应模式
    update(); // 重绘
    如果(onZoomChanged) // 回调
    onZoomChanged(m_缩放); // 通知
}

// 放大
空类型 影像查看器::放大() // 放大
{
    设置缩放(zoom() * 1.25); // 乘 1.25
}

// 缩小
空类型 影像查看器::缩小() // 缩小
{
    设置缩放(zoom() / 1.25); // 除 1.25
}

// 重置视图
空类型 影像查看器::重置视图() // 重置
{
    m_偏移 = QPointF(); // 偏移归零
    适应窗口(); // 适应
}

// 目标绘制矩形
QRectF 影像查看器::图像目标矩形() 常量 // 图像矩形
{
    如果(m_图像.isNull()) // 没有图
    返回 QRectF(); // 返回空
    常量 QRectF avail = QRectF(rect()).adjusted(16, 16, -16, -16); // 可用区域
    双精度 scale = m_缩放; // 缩放
    如果(m_适应) // 适应模式
    scale = std::min(avail.width() / m_图像.width(), avail.height() / m_图像.height()); // 计算适应比例
    scale = std::max(0.01, scale); // 防止为零
    常量 双精度 w = m_图像.width() * scale; // 目标宽
    常量 双精度 h = m_图像.height() * scale; // 目标高
    常量 双精度 cx = avail.center().x() + m_偏移.x(); // 中心 x
    常量 双精度 cy = avail.center().y() + m_偏移.y(); // 中心 y
    返回 QRectF(cx - w / 2.0, cy - h / 2.0, w, h); // 目标矩形
}

// 控件坐标转图像归一化坐标
QPointF 影像查看器::控件转图像坐标(常量 QPointF& point) 常量 // 坐标转换
{
    常量 QRectF target = 图像目标矩形(); // 目标矩形
    如果(target.isEmpty()) // 空
    返回 QPointF(-1, -1); // 无效
    返回 QPointF((point.x() - target.x()) / target.width(),
               (point.y() - target.y()) / target.height()); // 归一化
}

// 裁剪框在控件上的矩形
QRectF 影像查看器::裁剪控件矩形() 常量 // 裁剪控件矩形
{
    常量 QRectF target = 图像目标矩形(); // 图像区域
    返回 QRectF(target.x() + m_裁剪矩形.x() * target.width(),
              target.y() + m_裁剪矩形.y() * target.height(),
              m_裁剪矩形.width() * target.width(),
              m_裁剪矩形.height() * target.height());
}

// 命中测试：返回鼠标落在哪个手柄/区域内
影像查看器::裁剪操作 影像查看器::命中裁剪(常量 QPointF& point) 常量 // 命中
{
    常量 QRectF crop = 裁剪控件矩形(); // 裁剪框
    常量 双精度 grab = 10.0; // 手柄半径
    常量 QRectF outer = crop.adjusted(-grab, -grab, grab, grab); // 外扩
    如果(!outer.contains(point)) // 框外
    返回 裁剪新建; // 新建
    常量 布尔 nearL = std::fabs(point.x() - crop.left()) <= grab; // 靠左
    常量 布尔 nearR = std::fabs(point.x() - crop.right()) <= grab; // 靠右
    常量 布尔 nearT = std::fabs(point.y() - crop.top()) <= grab; // 靠上
    常量 布尔 nearB = std::fabs(point.y() - crop.bottom()) <= grab; // 靠下
    如果(nearL && nearT)
    返回 裁剪左上;
    如果(nearR && nearT)
    返回 裁剪右上;
    如果(nearL && nearB)
    返回 裁剪左下;
    如果(nearR && nearB)
    返回 裁剪右下;
    如果(nearL)
    返回 裁剪左;
    如果(nearR)
    返回 裁剪右;
    如果(nearT)
    返回 裁剪上;
    如果(nearB)
    返回 裁剪下;
    返回 裁剪移动; // 内部移动
}

// 按拖动更新裁剪框
空类型 影像查看器::应用裁剪拖动(常量 QPointF& unit) // 拖动
{
    常量 双精度 minSize = 0.02; // 最小裁剪
    双精度 l = m_裁剪开始矩形.left(), t = m_裁剪开始矩形.top();
    双精度 r = m_裁剪开始矩形.right(), b = m_裁剪开始矩形.bottom();
    常量 双精度 ux = 钳制(unit.x(), 0.0, 1.0), uy = 钳制(unit.y(), 0.0, 1.0);
    // 归一化坐标下的目标宽高比（宽度/高度）
    双精度 k = 0.0;
    如果(m_裁剪比例 > 0.0 && !m_图像.isNull() && m_图像.width() > 0)
    k = m_裁剪比例 * 双精度(m_图像.height()) / 双精度(m_图像.width());
    如果(m_裁剪操作 == 裁剪移动) // 平移
    {
        双精度 x = ux - m_裁剪拖动偏移.x();
        双精度 y = uy - m_裁剪拖动偏移.y();
        x = 钳制(x, 0.0, 1.0 - m_裁剪开始矩形.width());
        y = 钳制(y, 0.0, 1.0 - m_裁剪开始矩形.height());
        m_裁剪矩形 = QRectF(x, y, m_裁剪开始矩形.width(), m_裁剪开始矩形.height());
        如果(onCropChanged)
        onCropChanged(m_裁剪矩形);
        update();
        返回;
    }
    如果(m_裁剪操作 == 裁剪新建) // 从空白处拖出新框
    {
        常量 双精度 ax = 钳制(m_裁剪起始单位.x(), 0.0, 1.0);
        常量 双精度 ay = 钳制(m_裁剪起始单位.y(), 0.0, 1.0);
        l = std::min(ax, ux);
        r = std::max(ax, ux);
        t = std::min(ay, uy);
        b = std::max(ay, uy);
        如果(k > 0.0) // 保持比例
        {
            双精度 w = std::max(minSize, r - l);
            双精度 h = std::max(minSize, b - t);
            如果(w / h > k)
            h = w / k;
            否则 w = h * k;
            如果(ux < ax)
            l = r - w;
            否则 r = l + w;
            如果(uy < ay)
            t = b - h;
            否则 b = t + h;
        }
    }
    否则 // 边/角
    {
        常量 布尔 左 = m_裁剪操作 == 裁剪左 || m_裁剪操作 == 裁剪左上 || m_裁剪操作 == 裁剪左下;
        常量 布尔 右 = m_裁剪操作 == 裁剪右 || m_裁剪操作 == 裁剪右上 || m_裁剪操作 == 裁剪右下;
        常量 布尔 上 = m_裁剪操作 == 裁剪上 || m_裁剪操作 == 裁剪左上 || m_裁剪操作 == 裁剪右上;
        常量 布尔 下 = m_裁剪操作 == 裁剪下 || m_裁剪操作 == 裁剪左下 || m_裁剪操作 == 裁剪右下;
        如果(左) l = std::min(ux, r - minSize);
        如果(右) r = std::max(ux, l + minSize);
        如果(上) t = std::min(uy, b - minSize);
        如果(下) b = std::max(uy, t + minSize);
        如果(k > 0.0) // 保持比例
        {
            双精度 w = r - l, h = b - t;
            如果(左 || 右) // 以宽度为准，垂直居中
            {
                常量 双精度 cy = (t + b) / 2.0;
                h = w / k;
                t = cy - h / 2.0;
                b = cy + h / 2.0;
            
            
            
            
            
            
            
            }
            否则 // 以高度为准，水平居中
            {
                常量 双精度 cx = (l + r) / 2.0;
                w = h * k;
                l = cx - w / 2.0;
                r = cx + w / 2.0;
            
            
            
            
            
            
            
            }
        }
    }
    // 收进 0..1，必要时平移而非缩放
    QRectF rc(l, t, r - l, b - t);
    如果(rc.width() > 1.0)
    rc.setWidth(1.0);
    如果(rc.height() > 1.0)
    rc.setHeight(1.0);
    如果(rc.width() < minSize)
    rc.setWidth(minSize);
    如果(rc.height() < minSize)
    rc.setHeight(minSize);
    如果(rc.left() < 0.0)
    rc.moveLeft(0.0);
    如果(rc.top() < 0.0)
    rc.moveTop(0.0);
    如果(rc.right() > 1.0)
    rc.moveRight(1.0);
    如果(rc.bottom() > 1.0)
    rc.moveBottom(1.0);
    m_裁剪矩形 = rc;
    如果(onCropChanged)
    onCropChanged(m_裁剪矩形);
    update();
}

// 绘制
空类型 影像查看器::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, 真); // 抗锯齿
    painter.setRenderHint(QPainter::SmoothPixmapTransform, m_缩放 < 1.0 || m_适应); // 缩小时平滑
    // 背景：跟随主题的半透明玻璃底（浅色主题为浅玻璃，深色主题为深玻璃）
    常量 QColor baseColor = palette().color(QPalette::Base); // 主题输入底色
    常量 QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    QPainterPath background; // 背景路径
    background.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14); // 圆角
    QColor plate = baseColor; // 背景色副本
    plate.setAlpha(170); // 半透明
    painter.fillPath(background, plate); // 玻璃底
    如果(m_图像.isNull()) // 没有图像
    {
        QColor hint = ink; // 提示文字
        hint.setAlpha(170); // 略淡
        painter.setPen(hint); // 文字颜色
        painter.drawText(rect(), Qt::AlignCenter, m_提示文字.isEmpty() ? QStringLiteral("拖入图片，或点击“打开”开始") : m_提示文字); // 提示
        返回; // 结束
    }
    常量 QRectF target = 图像目标矩形(); // 目标矩形
    // 棋盘格（只在图像区域绘制）
    如果(m_棋盘格) // 开启
    {
        painter.save(); // 保存
        painter.setClipRect(target); // 裁剪到图像
        常量 整数 tile = 12; // 格子尺寸
        常量 布尔 lightPlate = baseColor.lightness() > 128; // 浅色主题
        常量 QColor tileA = lightPlate ? QColor(236, 238, 243) : QColor(52, 56, 62); // 亮格
        常量 QColor tileB = lightPlate ? QColor(218, 222, 229) : QColor(40, 44, 50); // 暗格
        对于(整数 y = 0;
        y < 整数(target.height());
        y += tile
        ) // 逐行
        {
            对于(整数 x = 0;
            x < 整数(target.width());
            x += tile
            ) // 逐列
            {
                常量 布尔 even = ((x / tile) + (y / tile)) % 2 == 0; // 奇偶
                painter.fillRect(QRectF(target.x() + x, target.y() + y, tile, tile),
                                 even ? tileA : tileB); // 画格
            }
        }
        painter.restore(); // 恢复
    }
    // 选择要绘制的图像
    常量 QImage& base = m_显示原图 && !m_原图.isNull() ? m_原图 : m_图像; // 当前图像
    // 左侧显示原图的区域（分屏对比时使用）
    常量 QRectF splitLeft(target.x(), target.y(), target.width() * m_对比位置, target.height());
    painter.save(); // 保存
    painter.setClipRect(target); // 裁剪到图像
    painter.drawImage(target, base); // 绘制整图（默认是渲染效果）
    如果(m_对比启用 && !m_原图.isNull() && !m_显示原图) // 分屏对比
    {
        painter.setClipRect(splitLeft); // 只画左半
        painter.drawImage(target, m_原图); // 左侧原图
        painter.setClipping(假); // 取消裁剪
        // 分割线
        常量 双精度 lineX = target.x() + target.width() * m_对比位置; // 线位置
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
    如果(!m_人脸框.isEmpty()) // 有人脸
    {
        painter.setPen(QPen(QColor(255, 208, 80, 230), 2, Qt::DashLine)); // 黄色虚线
        对于(常量 QRect & face: m_人脸框) // 遍历
        {
            常量 QRectF r(target.x() + 双精度(face.x()) / m_图像.width() * target.width(),
                        target.y() + 双精度(face.y()) / m_图像.height() * target.height(),
                        双精度(face.width()) / m_图像.width() * target.width(),
                        双精度(face.height()) / m_图像.height() * target.height()); // 映射
            painter.drawRoundedRect(r, 4, 4); // 画圆角框
        }
    }
    // 裁剪遮罩
    如果(m_裁剪启用) // 开启
    {
        常量 QRectF crop(target.x() + m_裁剪矩形.x() * target.width(),
                       target.y() + m_裁剪矩形.y() * target.height(),
                       m_裁剪矩形.width() * target.width(),
                       m_裁剪矩形.height() * target.height()); // 裁剪区域
        QPainterPath outside; // 外部路径
        outside.addRect(target); // 整图
        QPainterPath inside; // 内部路径
        inside.addRect(crop); // 裁剪区
        painter.fillPath(outside.subtracted(inside), QColor(0, 0, 0, 130)); // 遮暗外部
        painter.setPen(QPen(QColor(255, 255, 255, 230), 1.5)); // 边框
        painter.drawRect(crop); // 画裁剪框
        // 三分线
        painter.setPen(QPen(QColor(255, 255, 255, 90), 1, Qt::DashLine)); // 辅助线
        对于(整数 i = 1;
        i <= 2;
        ++i
        ) // 两条线
        {
            painter.drawLine(QPointF(crop.left() + crop.width() * i / 3.0, crop.top()),
                             QPointF(crop.left() + crop.width() * i / 3.0, crop.bottom())); // 竖线
            painter.drawLine(QPointF(crop.left(), crop.top() + crop.height() * i / 3.0),
                             QPointF(crop.right(), crop.top() + crop.height() * i / 3.0)); // 横线
        }
        // 八个可拖拽手柄（ACR 风格）
        常量 双精度 hs = 8.0; // 手柄边长
        自动 drawHandle = [&](双精度 x, 双精度 y)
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
空类型 影像查看器::mousePressEvent(QMouseEvent* event) // 按下
{
    m_上次鼠标 = xuPointerPos(event); // 记录位置
    如果(event->button() != Qt::LeftButton) // 只处理左键
    返回; // 结束
    // 裁剪模式：拖动裁剪框（移动 / 八个手柄 / 框外新建）
    如果(m_裁剪启用 && !m_图像.isNull()) // 裁剪中
    {
        QRectF target = 图像目标矩形(); // 图像区域
        如果(!target.contains(xuPointerPos(event))) // 图像外
        返回; // 结束
        m_裁剪操作 = 命中裁剪(xuPointerPos(event)); // 命中
        m_裁剪开始矩形 = m_裁剪矩形; // 保存起点
        m_裁剪起始单位 = 控件转图像坐标(xuPointerPos(event)); // 起点
        m_裁剪拖动偏移 = m_裁剪起始单位 - QPointF(m_裁剪矩形.left(), m_裁剪矩形.top()); // 移动偏移
        如果(m_裁剪操作 == 裁剪新建) // 框外新建
        m_裁剪矩形 = QRectF(钳制(m_裁剪起始单位.x(), 0.0, 1.0),
                        钳制(m_裁剪起始单位.y(), 0.0, 1.0), 0.02, 0.02);
        update();
        返回; // 不进入平移
    }
    // 前后对比：靠近分割线时拖动它
    如果(m_对比启用 && !m_图像.isNull()) // 分屏模式
    {
        常量 QRectF target = 图像目标矩形(); // 图像区域
        常量 双精度 lineX = target.x() + target.width() * m_对比位置; // 线位置
        如果(target.contains(xuPointerPos(event)) && std::fabs(xuPointerPos(event).x() - lineX) <= 12.0) // 命中
        {
            m_拖动对比线 = 真; // 开始拖动
            setCursor(Qt::SizeHorCursor); // 水平缩放光标
            返回; // 结束
        }
    }
    如果(event->modifiers() & Qt::AltModifier) // Alt+左键：按原图
    {
        m_显示原图 = 真; // 显示原图
        update(); // 重绘
        返回; // 结束
    }
    如果(!m_图像.isNull() && !m_对比启用) // 普通点击
    {
        常量 QPointF unit = 控件转图像坐标(xuPointerPos(event)); // 转换坐标
        如果(unit.x() >= 0 && unit.x() <= 1 && unit.y() >= 0 && unit.y() <= 1) // 在图内
        {
            如果(onImageClicked) // 有回调
            onImageClicked(unit); // 通知（用于白平衡吸管）
        }
    }
    m_拖动中 = 真; // 允许平移
    setCursor(Qt::ClosedHandCursor); // 抓手光标
}

// 鼠标移动
空类型 影像查看器::mouseMoveEvent(QMouseEvent* event) // 移动
{
    如果(m_裁剪操作 != 裁剪无) // 正在拖裁剪框
    {
        应用裁剪拖动(控件转图像坐标(xuPointerPos(event))); // 更新
        返回; // 结束
    }
    如果(m_拖动对比线) // 拖动分割线
    {
        常量 QRectF target = 图像目标矩形(); // 图像区域
        如果(target.width() > 0.0) // 有效
        {
            m_对比位置 = 钳制((xuPointerPos(event).x() - target.x()) / target.width(), 0.0, 1.0); // 新位置
            update(); // 重绘
        }
        返回; // 结束
    }
    如果(m_对比启用 && !m_图像.isNull()) // 分屏模式：靠近线时换光标
    {
        常量 QRectF target = 图像目标矩形(); // 图像区域
        常量 双精度 lineX = target.x() + target.width() * m_对比位置; // 线位置
        如果(std::fabs(xuPointerPos(event).x() - lineX) <= 12.0) // 靠近
        setCursor(Qt::SizeHorCursor); // 水平缩放光标
        否则
            setCursor(Qt::ArrowCursor); // 普通
    }
    如果(m_裁剪启用 && !m_图像.isNull()) // 裁剪模式：只更新光标
    {
        切换(命中裁剪(xuPointerPos(event))) // 命中
        {
            情况 裁剪左上
            :
            情况 裁剪右下
            :
            setCursor(Qt::SizeFDiagCursor); // 斜向
            中断;
            情况 裁剪右上
            :
            情况 裁剪左下
            :
            setCursor(Qt::SizeBDiagCursor); // 反向斜向
            中断;
            情况 裁剪左
            :
            情况 裁剪右
            :
            setCursor(Qt::SizeHorCursor); // 水平
            中断;
            情况 裁剪上
            :
            情况 裁剪下
            :
            setCursor(Qt::SizeVerCursor); // 垂直
            中断;
            情况 裁剪移动
            :
            setCursor(Qt::OpenHandCursor); // 移动
            中断;
        默认:
            setCursor(Qt::CrossCursor); // 新建
        }
        返回; // 裁剪时不平移
    }
    如果(m_拖动中) // 拖动中
    {
        常量 QPointF delta = xuPointerPos(event) - m_上次鼠标; // 位移
        m_偏移 += delta; // 累加偏移
        m_上次鼠标 = xuPointerPos(event); // 更新
        如果(m_适应) // 适应模式下
        {
            m_适应 = 假; // 退出适应
            m_缩放 = zoom(); // 锁定当前比例
        }
        update(); // 重绘
    }
}

// 鼠标松开
空类型 影像查看器::mouseReleaseEvent(QMouseEvent* event) // 松开
{
    Q_UNUSED(event) // 未使用
    如果(m_裁剪操作 != 裁剪无) // 结束裁剪拖动
    {
        m_裁剪操作 = 裁剪无; // 复位
        setCursor(m_裁剪启用 ? Qt::CrossCursor : Qt::ArrowCursor); // 光标
        如果(onCropFinished)
        onCropFinished(); // 通知
        update(); // 重绘
        返回; // 结束
    }
    如果(m_拖动对比线) // 结束分割线拖动
    {
        m_拖动对比线 = 假; // 复位
        setCursor(Qt::ArrowCursor); // 光标
        update(); // 重绘
        返回; // 结束
    }
    m_拖动中 = 假; // 结束拖动
    m_显示原图 = 假; // 恢复渲染图
    setCursor(Qt::ArrowCursor); // 恢复光标
    update(); // 重绘
}

// 双击
空类型 影像查看器::mouseDoubleClickEvent(QMouseEvent* event) // 双击
{
    Q_UNUSED(event) // 未使用
    如果(m_裁剪启用) // 裁剪时不缩放
    返回; // 结束
    如果(m_适应) // 当前适应
    设置缩放(1.0); // 切到 100%
    否则 // 当前缩放
        适应窗口(); // 回到适应
    如果(onDoubleClicked) // 回调
    onDoubleClicked(); // 通知
}

// 滚轮缩放
空类型 影像查看器::wheelEvent(QWheelEvent* event) // 滚轮
{
    如果(m_图像.isNull()) // 没有图
    返回; // 返回
    常量 QPointF pos = xuPointerPos(event); // 鼠标位置
    常量 QRectF oldTarget = 图像目标矩形(); // 旧矩形
    常量 双精度 oldScale = oldTarget.width() / m_图像.width(); // 旧缩放
    常量 QPointF imagePoint((pos.x() - oldTarget.x()) / oldScale,
                          (pos.y() - oldTarget.y()) / oldScale); // 鼠标下的图像坐标
    常量 双精度 factor = event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15; // 缩放系数
    常量 双精度 newZoom = 钳制(oldScale * factor, 0.02, 32.0); // 新缩放
    m_适应 = 假; // 退出适应
    m_缩放 = newZoom; // 保存
    // 计算让鼠标下图像点保持在原位置所需的偏移
    常量 QRectF avail = QRectF(rect()).adjusted(16, 16, -16, -16); // 可用区域
    常量 双精度 newW = m_图像.width() * newZoom; // 新宽
    常量 双精度 newH = m_图像.height() * newZoom; // 新高
    常量 双精度 cx = avail.center().x(); // 中心 x
    常量 双精度 cy = avail.center().y(); // 中心 y
    常量 双精度 baseLeft = cx - newW / 2.0; // 无偏移左上
    常量 双精度 baseTop = cy - newH / 2.0; // 无偏移左上
    m_偏移.setX(pos.x() - imagePoint.x() * newZoom - baseLeft); // 偏移 x
    m_偏移.setY(pos.y() - imagePoint.y() * newZoom - baseTop); // 偏移 y
    update(); // 重绘
    如果(onZoomChanged) // 回调
    onZoomChanged(newZoom); // 通知
}

// 尺寸变化
空类型 影像查看器::resizeEvent(QResizeEvent* event) // 尺寸
{
    QWidget::resizeEvent(event); // 基类处理
    如果(m_适应 && onZoomChanged) // 适应模式
    onZoomChanged(zoom()); // 更新缩放显示
}

// =============================== 直方图 =====================================

// 构造
直方图控件::直方图控件(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumHeight(110); // 最小高度
}

// 设置数据
空类型 直方图控件::setData(常量 直方图数据& data) // 设置数据
{
    m_数据 = data; // 保存
    update(); // 重绘
}

// 剪切提示
空类型 直方图控件::设置剪切提示(布尔 show) // 剪切提示
{
    m_显示剪切 = show; // 保存
    update(); // 重绘
}

// 绘制
空类型 直方图控件::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, 真); // 抗锯齿
    常量 QColor baseColor = palette().color(QPalette::Base); // 主题底色
    常量 QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    常量 QRectF area = QRectF(rect()).adjusted(6, 6, -6, -6); // 绘图区
    QPainterPath background; // 背景
    background.addRoundedRect(area, 8, 8); // 圆角
    QColor plate = baseColor; // 背景色
    plate.setAlpha(110); // 半透明
    painter.fillPath(background, plate); // 半透明底
    QColor grid = ink; // 网格颜色
    grid.setAlpha(35); // 很淡
    painter.setPen(QPen(grid, 1)); // 网格画笔
    对于(整数 i = 1;
    i < 4;
    ++i
    ) // 网格
    {
        常量 双精度 y = area.top() + area.height() * i / 4.0; // 水平线
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y)); // 绘制
    }
    // 绘制四条曲线
    自动 drawCurve = [&](常量 整数 values[256], 常量 QColor& color, 布尔 filled)
    {
        // 内部函数
        QPainterPath path; // 路径
        path.moveTo(area.left(), area.bottom()); // 起点
        对于(整数 i = 0;
        i < 256;
        ++i
        ) // 逐级
        {
            常量 双精度 x = area.left() + area.width() * i / 255.0; // x
            常量 双精度 norm = std::sqrt(双精度(values[i]) / std::max(1, m_数据.maxCount)); // 开方让细节可见
            常量 双精度 y = area.bottom() - area.height() * 钳制(norm, 0.0, 1.0); // y
            path.lineTo(x, y); // 连线
        }
        path.lineTo(area.right(), area.bottom()); // 收尾
        path.closeSubpath(); // 闭合
        如果(filled) // 填充模式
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
    drawCurve(m_数据.luma, lumaColor, 假); // 亮度曲线
    drawCurve(m_数据.red, QColor(255, 92, 92, 220), 假); // 红
    drawCurve(m_数据.green, QColor(84, 220, 120, 220), 假); // 绿
    drawCurve(m_数据.blue, QColor(96, 150, 255, 220), 假); // 蓝
    // 剪切提示：左右两端高柱
    如果(m_显示剪切) // 开启
    {
        常量 双精度 leftShadow = 双精度(m_数据.luma[0]) / std::max(1, m_数据.maxCount); // 暗部剪切
        常量 双精度 rightShadow = 双精度(m_数据.luma[255]) / std::max(1, m_数据.maxCount); // 高光剪切
        如果(leftShadow > 0.02) // 有暗部剪切
        painter.fillRect(QRectF(area.left(), area.top(), 4, area.height()), QColor(80, 140, 255, 180)); // 蓝标
        如果(rightShadow > 0.02) // 有高光剪切
        painter.fillRect(QRectF(area.right() - 4, area.top(), 4, area.height()), QColor(255, 90, 90, 180)); // 红标
    }
}

// =============================== 曲线编辑器 =================================

// 构造
曲线编辑器::曲线编辑器(QWidget* parent) // 构造
    : QWidget(parent) // 基类
{
    setMinimumHeight(210); // 最小高度
    m_曲线.恢复默认(); // 默认线性
}

// 设置曲线
空类型 曲线编辑器::设置曲线(常量 曲线组& 曲线) // 设置曲线
{
    m_曲线 = 曲线; // 保存
    update(); // 重绘
}

// 切换通道
空类型 曲线编辑器::设置通道(整数 channel) // 通道
{
    m_通道 = 钳制整数(channel, 0, 3); // 限制
    update(); // 重绘
}

// 当前通道点集
曲线点集* 曲线编辑器::当前通道点集() // 取点集
{
    切换(m_通道) // 分发
    {
        情况
        1
        :
        返回& m_曲线
        .
        red; // 红
        情况
        2
        :
        返回& m_曲线
        .
        green; // 绿
        情况
        3
        :
        返回& m_曲线
        .
        blue; // 蓝
    默认:
        返回& m_曲线
        .
        rgb; // 主
    }
}

// 绘图区
QRectF 曲线编辑器::绘图区域() 常量 // 绘图区
{
    返回 QRectF(rect())
    .
    adjusted(10, 10, -10, -10); // 内缩
}

// 单位坐标转控件
QPointF 曲线编辑器::转控件坐标(常量 QPointF& unit) 常量 // 转换
{
    常量 QRectF area = 绘图区域(); // 区域
    返回 QPointF(area.left() + unit.x() * area.width(), area.bottom() - unit.y() * area.height()); // 映射
}

// 控件坐标转单位
QPointF 曲线编辑器::转单位坐标(常量 QPointF& widget) 常量 // 转换
{
    常量 QRectF area = 绘图区域(); // 区域
    返回 QPointF(钳制((widget.x() - area.left()) / area.width(), 0.0, 1.0),
               钳制((area.bottom() - widget.y()) / area.height(), 0.0, 1.0)); // 映射
}

// 绘制
空类型 曲线编辑器::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, 真); // 抗锯齿
    常量 QColor baseColor = palette().color(QPalette::Base); // 主题底色
    常量 QColor ink = palette().color(QPalette::WindowText); // 主题文字色
    常量 QColor accent = palette().color(QPalette::Highlight); // 主题强调色
    常量 QRectF area = 绘图区域(); // 区域
    QPainterPath background; // 背景
    background.addRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 8, 8); // 圆角
    QColor plate = baseColor; // 背景色
    plate.setAlpha(110); // 半透明
    painter.fillPath(background, plate); // 半透明
    // 网格
    QColor grid = ink; // 网格颜色
    grid.setAlpha(35); // 很淡
    painter.setPen(QPen(grid, 1)); // 网格色
    对于(整数 i = 0;
    i <= 4;
    ++i
    ) // 5 条线
    {
        常量 双精度 x = area.left() + area.width() * i / 4.0; // 竖线
        常量 双精度 y = area.top() + area.height() * i / 4.0; // 横线
        painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom())); // 绘制
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y)); // 绘制
    }
    // 对角参考线
    QColor diagonal = ink; // 对角线颜色
    diagonal.setAlpha(90); // 淡虚线
    painter.setPen(QPen(diagonal, 1, Qt::DashLine)); // 虚线
    painter.drawLine(area.bottomLeft(), area.topRight()); // 对角线
    // 曲线
    常量 曲线点集* points = 空; // 当前点
    QColor color = accent; // 主曲线颜色（跟随主题）
    如果(m_通道 == 1)
    {
        points = &m_曲线.red;
        color = QColor(255, 100, 100);
    } // 红
    否则 如果(m_通道 == 2)
    {
        points = &m_曲线.green;
        color = QColor(100, 230, 130);
    } // 绿
    否则 如果(m_通道 == 3)
    {
        points = &m_曲线.blue;
        color = QColor(110, 160, 255);
    } // 蓝
    否则 points = &m_曲线.rgb; // 主
    QPainterPath curvePath; // 曲线路径
    布尔 started = 假; // 是否开始
    对于(整数 i = 0;
    i <= 255;
    ++i
    ) // 采样
    {
        常量 双精度 x = i / 255.0; // 输入
        常量 双精度 y = 采样曲线(*points, x); // 输出
        常量 QPointF p = 转控件坐标(QPointF(x, y)); // 坐标
        如果(!started)
        {
            curvePath.moveTo(p);
            started = 真;
        } // 起点
        否则
        curvePath.lineTo(p); // 连线
    }
    painter.setPen(QPen(QColor(0, 0, 0, 70), 3.0)); // 阴影
    painter.setBrush(Qt::NoBrush); // 无填充
    painter.drawPath(curvePath); // 绘制
    painter.setPen(QPen(color, 2.0)); // 主色
    painter.drawPath(curvePath); // 绘制
    // 控制点
    QColor pointFill = baseColor; // 点填充
    pointFill.setAlpha(255); // 不透明
    对于(常量 QPointF & point: *points) // 遍历
    {
        常量 QPointF p = 转控件坐标(point); // 坐标
        painter.setBrush(pointFill); // 点填充
        painter.setPen(QPen(color, 2)); // 点描边
        painter.drawEllipse(p, 4.5, 4.5); // 画点
    }
}

// 鼠标按下
空类型 曲线编辑器::mousePressEvent(QMouseEvent* event) // 按下
{
    如果(event->button() != Qt::LeftButton && event->button() != Qt::RightButton) // 只处理左右键
    返回; // 返回
    曲线点集* points = 当前通道点集(); // 点集
    规范化曲线(*points); // 规范化
    // 查找最近点
    整数 nearest = -1; // 最近索引
    双精度 best = 10.0; // 10 像素阈值
    对于(整数 i = 0;
    i < points->size();
    ++i
    ) // 遍历
    {
        常量 QPointF p = 转控件坐标((*points)[i]); // 坐标
        常量 双精度 distance = std::hypot(p.x() - xuPointerPos(event).x(), p.y() - xuPointerPos(event).y()); // 距离
        如果(distance < best) // 更近
        {
            best = distance; // 记录
            nearest = i; // 索引
        }
    }
    如果(event->button() == Qt::RightButton) // 右键删除
    {
        如果(nearest > 0 && nearest < points->size() - 1) // 不能删端点
        {
            points->removeAt(nearest); // 删除
            规范化曲线(*points); // 规范化
            update(); // 重绘
            如果(onCurveChanged)
            onCurveChanged(); // 回调
        }
        返回; // 结束
    }
    如果(nearest < 0) // 没点到点
    {
        常量 QPointF unit = 转单位坐标(xuPointerPos(event)); // 转单位
        points->append(unit); // 新增点
        规范化曲线(*points); // 规范化
        // 重新找索引
        对于(整数 i = 0;
        i < points->size();
        ++i
        ) // 查找
        如果(std::fabs((*points)[i].x() - unit.x()) < 1e-4) // 匹配
        nearest = i; // 记录
    }
    m_拖动索引 = nearest; // 开始拖动
    update(); // 重绘
}

// 鼠标移动
空类型 曲线编辑器::mouseMoveEvent(QMouseEvent* event) // 移动
{
    如果(m_拖动索引 < 0) // 没在拖动
    返回; // 返回
    曲线点集* points = 当前通道点集(); // 点集
    如果(m_拖动索引 >= points->size()) // 索引越界
    返回; // 返回
    常量 QPointF unit = 转单位坐标(xuPointerPos(event)); // 新位置
    常量 布尔 isFirst = m_拖动索引 == 0; // 首点
    常量 布尔 isLast = m_拖动索引 == points->size() - 1; // 末点
    双精度 x = isFirst ? 0.0 : (isLast ? 1.0 : unit.x()); // 首末点固定 x
    // 限制在相邻点之间，保持 x 递增
    如果(!isFirst && !isLast) // 中间点
    {
        常量 双精度 left = (*points)[m_拖动索引 - 1].x() + 0.005; // 左界
        常量 双精度 right = (*points)[m_拖动索引 + 1].x() - 0.005; // 右界
        x = 钳制(x, left, right); // 钳制
    }
    (*points)[m_拖动索引] = QPointF(x, unit.y()); // 更新
    update(); // 重绘
    如果(onCurveChanged)
    onCurveChanged(); // 回调
}

// 鼠标松开
空类型 曲线编辑器::mouseReleaseEvent(QMouseEvent* event) // 松开
{
    Q_UNUSED(event) // 未使用
    如果(m_拖动索引 >= 0) // 拖动过
    {
        m_拖动索引 = -1; // 结束
        规范化曲线(*当前通道点集()); // 规范化
        update(); // 重绘
    }
}

// 双击删除
空类型 曲线编辑器::mouseDoubleClickEvent(QMouseEvent* event) // 双击
{
    Q_UNUSED(event) // 未使用
    // 双击交给按下逻辑处理（右键删除更明确）
}

// =============================== 玻璃分组框 =================================

// 构造
玻璃分组框::玻璃分组框(常量 QString& title, QWidget* parent) // 构造
    : QFrame(parent) // 基类
{
    setObjectName(QStringLiteral("sectionBox")); // 对象名（样式表用）
    QVBoxLayout *mainLayout = 新 QVBoxLayout(this); // 主布局
    mainLayout->setContentsMargins(10, 6, 10, 10); // 边距（对齐任务9的卡片内边距）
    mainLayout->setSpacing(6); // 间距
    m_标题标签 = 新
    QLabel(QStringLiteral("▼ ") + title, this); // 标题（使用字体自带的三角符号）
    m_标题标签->setObjectName(QStringLiteral("sectionTitle")); // 样式名
    m_标题标签->setCursor(Qt::PointingHandCursor); // 手型光标
    mainLayout->addWidget(m_标题标签); // 加入
    m_内容容器 = 新
    QWidget(this); // 内容容器
    m_内容布局 = 新
    QVBoxLayout(m_内容容器); // 内容布局
    m_内容布局->setContentsMargins(0, 0, 0, 0); // 无边距
    m_内容布局->setSpacing(6); // 间距
    mainLayout->addWidget(m_内容容器); // 加入
    m_折叠 = 假; // 默认展开
}

// 折叠
空类型 玻璃分组框::设置折叠(布尔 collapsed) // 折叠
{
    m_折叠 = collapsed; // 保存
    m_内容容器->setVisible(!collapsed); // 控制可见
    常量 QString text = m_标题标签->text(); // 当前文字
    常量 QString base = text.mid(2); // 去掉箭头
    m_标题标签->setText((collapsed ? QStringLiteral("▶ ") : QStringLiteral("▼ ")) + base); // 更新箭头
}

// 改标题
空类型 玻璃分组框::setTitle(常量 QString& title) // 标题
{
    m_标题标签->setText((m_折叠 ? QStringLiteral("▶ ") : QStringLiteral("▼ ")) + title); // 更新
}

// 设置主题配色
空类型 玻璃分组框::设置配色(常量 QColor& panel, 常量 QColor& border, 常量 QColor& title) // 配色
{
    m_面板颜色 = panel; // 卡片底色
    m_描边颜色 = border; // 卡片描边
    设置标题颜色(title); // 标题颜色
}

// 设置标题颜色
空类型 玻璃分组框::设置标题颜色(常量 QColor& title) // 标题颜色
{
    m_标题颜色 = title; // 保存
    如果(m_标题标签) // 有标题
    m_标题标签->setStyleSheet(QStringLiteral("color: rgba(%1,%2,%3,%4%); font-weight: 700; background: transparent;")
                          .arg(title.red()).arg(title.green()).arg(title.blue())
                          .arg(title.alpha() * 100 / 255)); // 内联样式覆盖
    update(); // 重绘
}

// 绘制
空类型 玻璃分组框::paintEvent(QPaintEvent* event) // 绘制
{
    Q_UNUSED(event) // 未使用
    QPainter painter(this); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, 真); // 抗锯齿
    QPainterPath path; // 路径
    path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10); // 圆角
    painter.fillPath(path, m_面板颜色); // 玻璃卡片底色
    painter.setPen(QPen(m_描边颜色, 1)); // 描边
    painter.drawPath(path); // 绘制
}

// 点击标题折叠
空类型 玻璃分组框::mousePressEvent(QMouseEvent* event) // 点击
{
    如果(xuPointerPos(event).y() < 28) // 标题区域
    设置折叠(!m_折叠); // 切换折叠
    QFrame::mousePressEvent(event); // 基类
}

// =============================== 控件工厂 ===================================

// 滑块行
滑块行组件 创建滑块行(QWidget* parent, 常量 QString& label, 双精度 minimum, 双精度 maximum,
            双精度 value, 双精度 step, 整数 decimals,
            常量 std::function<空类型(双精度)>& onChange) // 滑块行
{
    滑块行组件 row; // 结果
    row.widget = 新
    QWidget(parent); // 容器
    QVBoxLayout *layout = 新 QVBoxLayout(row.widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    layout->setSpacing(2); // 间距
    QHBoxLayout *header = 新 QHBoxLayout(); // 顶部行
    QLabel *labelWidget = 新 QLabel(label, row.widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    row.value = 新
    QLabel(QString::number(value, 'f', decimals), row.widget); // 数值
    row.value->setObjectName(QStringLiteral("valueLabel")); // 样式
    header->addWidget(labelWidget); // 左标签
    header->addStretch(1); // 弹簧
    header->addWidget(row.value); // 右数值
    row.value->setVisible(假); // 顶部数值隐藏（避免与右侧数值框重复）
    layout->addLayout(header); // 加入
    QHBoxLayout * body = 新
    QHBoxLayout(); // 主体行
    row.slider = 新
    QSlider(Qt::Horizontal, row.widget); // 滑块
    row.slider->setRange(0, 1000); // 0..1000 映射
    row.spin = 新
    QDoubleSpinBox(row.widget); // 数值框
    row.spin->setRange(minimum, maximum); // 范围
    row.spin->setSingleStep(step); // 步长
    row.spin->setDecimals(decimals); // 小数位
    row.spin->setValue(value); // 初始值
    row.spin->setFixedWidth(76); // 固定宽
    row.spin->setButtonSymbols(QAbstractSpinBox::NoButtons); // 无按钮
    常量 双精度 span = maximum - minimum; // 跨度
    常量 整数 sliderValue = span > 1e-9 ? 整数(std::lround((value - minimum) / span * 1000.0)) : 0; // 映射
    row.slider->setValue(钳制整数(sliderValue, 0, 1000)); // 设置滑块
    body->addWidget(row.slider, 1); // 滑块占满
    body->addWidget(row.spin); // 数值框
    layout->addLayout(body); // 加入
    QObject::connect(row.slider, &QSlider::valueChanged, row.widget, [=](整数 v)
    {
        // 滑块变化
        常量 双精度 actual = minimum + span * v / 1000.0; // 映射
        如果(row.spin) // 有数值框
        {
            QSignalBlocker blocker(row.spin); // 阻止回环
            row.spin->setValue(actual); // 同步
        }
        如果(row.value) // 数值标签
        row.value->setText(QString::number(actual, 'f', decimals)); // 显示
        如果(onChange) // 回调
        onChange(actual); // 通知
    });
    QObject::connect(row.spin, QOverload<双精度>::of(&QDoubleSpinBox::valueChanged), row.widget, [=](双精度 v)
    {
        // 数值框变化
        常量 整数 slider = span > 1e-9 ? 整数(std::lround((v - minimum) / span * 1000.0)) : 0; // 映射
        QSignalBlocker blocker(row.slider); // 阻止回环
        row.slider->setValue(钳制整数(slider, 0, 1000)); // 同步滑块
        如果(row.value) // 数值标签
        row.value->setText(QString::number(v, 'f', decimals)); // 显示
        如果(onChange) // 回调
        onChange(v); // 通知
    });
    返回 row; // 返回
}

// 下拉行
QWidget* 创建下拉行(QWidget* parent, 常量 QString& label, 常量 QStringList& items,
               整数 current, 常量 std::function<空类型(整数)>& onChange) // 下拉
{
    QWidget *widget = 新 QWidget(parent); // 容器
    QHBoxLayout *layout = 新 QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QLabel *labelWidget = 新 QLabel(label, widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    labelWidget->setMinimumWidth(76); // 固定宽
    QComboBox *combo = 新 QComboBox(widget); // 下拉
    combo->addItems(items); // 填充
    combo->setCurrentIndex(钳制整数(current, 0, std::max(0, 整数(items.size()) - 1))); // 当前项
    layout->addWidget(labelWidget); // 加入标签
    layout->addWidget(combo, 1); // 下拉占满
    QObject::connect(combo, QOverload<整数>::of(&QComboBox::currentIndexChanged), widget, [=](整数 index)
    {
        // 变化
        如果(onChange) // 有回调
        onChange(index); // 通知
    });
    返回 widget; // 返回
}

// 开关行
QWidget* 创建开关行(QWidget* parent, 常量 QString& label, 布尔 checked,
               常量 std::function<空类型(布尔)>& onChange) // 开关
{
    QWidget *widget = 新 QWidget(parent); // 容器
    QHBoxLayout *layout = 新 QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QCheckBox *box = 新 QCheckBox(label, widget); // 复选框
    box->setChecked(checked); // 初始值
    layout->addWidget(box); // 加入
    layout->addStretch(1); // 弹簧
    QObject::connect(box, &QCheckBox::toggled, widget, [=](布尔 value)
    {
        // 变化
        如果(onChange) // 有回调
        onChange(value); // 通知
    });
    返回 widget; // 返回
}

// 颜色行
QWidget* 创建颜色行(QWidget* parent, 常量 QString& label, 常量 QColor& color,
               常量 std::function<空类型(常量 QColor &)>& onChange) // 颜色
{
    QWidget *widget = 新 QWidget(parent); // 容器
    QHBoxLayout *layout = 新 QHBoxLayout(widget); // 布局
    layout->setContentsMargins(0, 0, 0, 0); // 无边距
    QLabel *labelWidget = 新 QLabel(label, widget); // 标签
    labelWidget->setObjectName(QStringLiteral("hintLabel")); // 样式
    labelWidget->setMinimumWidth(76); // 宽度
    QPushButton *button = 新 QPushButton(QStringLiteral("选择颜色"), widget); // 按钮
    QColor current = color; // 当前颜色
    自动 refresh = [=](常量 QColor & c)
    {
        // 刷新按钮颜色
        button->setStyleSheet(QStringLiteral("background:%1; color:%2;")
            .arg(样式颜色(c), c.lightness() > 128 ? QStringLiteral("#111") : QStringLiteral("#fff"))); // 设样式
    };
    refresh(current); // 初始刷新
    layout->addWidget(labelWidget); // 加入
    layout->addWidget(button, 1); // 按钮占满
    QObject::connect(button, &QPushButton::clicked, widget, [=]() mutable
    {
        // 点击
        常量 QColor picked = QColorDialog::getColor(current, widget, QStringLiteral("选择颜色"),
                                                  QColorDialog::ShowAlphaChannel); // 选择
        如果(picked.isValid()) // 有效
        {
            current = picked; // 更新
            refresh(current); // 刷新
            如果(onChange) // 回调
            onChange(current); // 通知
        }
    });
    返回 widget; // 返回
}

// 按钮
QPushButton* 创建按钮(QWidget* parent, 常量 QString& text, 布尔 accent,
                  常量 std::function<空类型()>& onClick) // 按钮
{
    QPushButton *button = 新 QPushButton(text, parent); // 创建
    如果(accent) // 强调
    button->setObjectName(QStringLiteral("accentButton")); // 样式名
    button->setCursor(Qt::PointingHandCursor); // 手型
    QObject::connect(button, &QPushButton::clicked, button, [=]()
    {
        // 点击
        如果(onClick) // 有回调
        onClick(); // 通知
    });
    返回 button; // 返回
}

// 标题
QLabel* 创建标题(QWidget* parent, 常量 QString& text) // 标题
{
    QLabel *label = 新 QLabel(text, parent); // 标签
    label->setObjectName(QStringLiteral("sectionTitle")); // 样式
    返回 label; // 返回
}

// 滚动面板
QWidget* 创建滚动面板(QWidget* parent, QVBoxLayout** outLayout) // 滚动面板
{
    QScrollArea *area = 新 QScrollArea(parent); // 滚动区
    area->setWidgetResizable(真); // 自适应
    area->setFrameShape(QFrame::NoFrame); // 无边框
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // 无横向滚动
    QWidget *content = 新 QWidget(area); // 内容
    content->setObjectName(QStringLiteral("scrollContent")); // 对象名
    QVBoxLayout *layout = 新 QVBoxLayout(content); // 内容布局
    layout->setContentsMargins(6, 6, 6, 6); // 边距
    layout->setSpacing(8); // 间距
    area->setWidget(content); // 设置内容
    如果(outLayout) // 输出布局
        * outLayout = layout; // 返回
    返回 area; // 返回滚动区
}

// =============================== 胶片条 =====================================

// 构造
胶片条控件::胶片条控件(QWidget* parent) // 构造
    : QListWidget(parent) // 基类
{
    setViewMode(QListView::IconMode); // 图标模式
    setFlow(QListView::LeftToRight); // 横向排列
    setWrapping(假); // 不换行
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
空类型 胶片条控件::设置缩略图(常量 QStringList& paths) // 设置列表
{
    clear(); // 清空
    对于(常量 QString & path: paths) // 遍历
    {
        QImageReader reader(path); // 读取器
        reader.setAutoTransform(真); // 自动旋转
        常量 QSize size = reader.size(); // 原始尺寸
        如果(size.isValid()) // 有效
        {
            常量 QSize target = size.scaled(76, 60, Qt::KeepAspectRatio); // 缩略尺寸
            reader.setScaledSize(target); // 设置缩放
        }
        常量 QImage thumb = reader.read(); // 读取缩略图
        QListWidgetItem *item = 新 QListWidgetItem(this); // 条目
        item->setIcon(QIcon(QPixmap::fromImage(thumb))); // 图标
        item->setText(QFileInfo(path).fileName()); // 文件名
        item->setToolTip(path); // 提示
        item->setData(Qt::UserRole, path); // 保存路径
    }
}

// 设置当前项
空类型 胶片条控件::安全设置当前项(整数 index) // 当前项
{
    如果(index >= 0 && index < count()) // 有效
    setCurrentRow(index); // 设置
}

// 选择变化
空类型 胶片条控件::currentChanged(常量 QModelIndex& current, 常量 QModelIndex& previous) // 选择
{
    QListWidget::currentChanged(current, previous); // 基类
    如果(current.isValid() && onSelected) // 有效
    onSelected(current.row()); // 回调
}