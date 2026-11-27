package xuvision; // 徐某的自绘控件都住在这里，像暗房里那一排亲手钉的木架

import java.awt.BasicStroke;    // 画笔粗细
import java.awt.Color;          // 颜色
import java.awt.Cursor;         // 光标
import java.awt.Dimension;      // 尺寸
import java.awt.Font;           // 字体
import java.awt.FontMetrics;    // 字体量尺
import java.awt.Graphics;       // 画笔
import java.awt.Graphics2D;     // 2D 画笔
import java.awt.Point;          // 点
import java.awt.RenderingHints; // 渲染提示
import java.awt.event.MouseAdapter; // 鼠标适配器
import java.awt.event.MouseEvent;   // 鼠标事件
import java.awt.event.MouseWheelEvent; // 滚轮事件
import java.awt.image.BufferedImage; // 缓冲图
import java.util.ArrayList;     // 列表
import java.util.List;          // 列表接口
import java.util.Locale;        // 格式化
import java.util.function.DoubleConsumer; // 数值回调
import java.util.function.IntConsumer;    // 序号回调
import javax.swing.BorderFactory;   // 边框
import javax.swing.JCheckBox;       // 复选框
import javax.swing.JComboBox;       // 下拉框
import javax.swing.JComponent;      // 组件基类
import javax.swing.JLabel;          // 标签
import javax.swing.JPanel;          // 面板
import javax.swing.JSlider;         // 滑块
import javax.swing.SwingConstants;  // 对齐常量

/**
 * XuWidgets —— 自定义控件：滑块行、直方图、曲线编辑器、查看器、胶片条（作者：徐某）。
 * 徐某嫌 Swing 默认控件太素，于是把直方图、曲线、胶片条都用 paintComponent 亲手画出来；
 * 主题色一变，整块界面就跟着协调，像暗房里换了同一批滤色片。
 */
public final class XuWidgets { // 只做容器，内部类才是控件

    /**
     * 私有构造。
     */
    private XuWidgets() {
    }

    /**
     * 一行参数控件：标题 + 数值 + 滑块，所有页签都靠它拼装。
     */
    public static class SliderRow extends JPanel { // 滑块行
        private final JLabel titleLabel; // 标题
        private final JLabel valueLabel; // 数值
        private final JSlider bar;       // 滑块
        private final double min;        // 最小值
        private final double max;        // 最大值
        private final double step;       // 步进
        private final int decimals;      // 小数位
        private final DoubleConsumer onChange; // 回调
        private boolean suppress;        // 抑制事件

        /**
         * 构造一行滑块。
         */
        public SliderRow(String title, double min, double max, double step, double value, int decimals, DoubleConsumer onChange) { // 构造
            this.min = min;
            this.max = max;
            this.step = Math.max(1e-6, step);
            this.decimals = decimals; // 保存参数
            this.onChange = onChange; // 保存回调
            setLayout(null); // 手排布局，像素级对齐
            setOpaque(false); // 透明底
            setPreferredSize(new Dimension(310, 46)); // 行高
            setMaximumSize(new Dimension(310, 46));   // 行宽
            setMinimumSize(new Dimension(200, 46));   // 最小宽
            titleLabel = new JLabel(title); // 标题
            titleLabel.setBounds(2, 1, 120, 18); // 位置
            valueLabel = new JLabel(format(value), SwingConstants.RIGHT); // 数值
            valueLabel.setBounds(120, 1, 186, 18); // 位置
            bar = new JSlider(0, steps(), toTrack(value)); // 滑块
            bar.setBounds(0, 19, 308, 24); // 位置
            bar.setOpaque(false); // 透明
            bar.setBorder(BorderFactory.createEmptyBorder()); // 无边框
            bar.addChangeListener(e -> { // 拖动
                if (suppress) { // 程序设值
                    return; // 不回调
                }
                double v = fromTrack(bar.getValue()); // 换算
                valueLabel.setText(format(v)); // 刷新数值
                if (this.onChange != null) { // 有回调
                    this.onChange.accept(v); // 通知外部
                }
            });
            add(titleLabel); // 加标题
            add(valueLabel); // 加数值
            add(bar); // 加滑块
        }

        /**
         * 程序设置值（不触发回调）。
         */
        public void setValue(double v) { // 设值
            suppress = true; // 抑制
            bar.setValue(toTrack(v)); // 设滑块
            valueLabel.setText(format(v)); // 设数值
            suppress = false; // 恢复
        }

        /**
         * 内部：总步数。
         */
        private int steps() { // 步数
            return Math.max(1, (int) Math.round((max - min) / step)); // 区间除以步长
        }

        /**
         * 内部：值转滑块刻度。
         */
        private int toTrack(double v) { // 值→刻度
            return XuMath.clampInt((int) Math.round((XuMath.clamp(v, min, max) - min) / step), 0, steps()); // 换算
        }

        /**
         * 内部：刻度转值。
         */
        private double fromTrack(int t) { // 刻度→值
            return min + t * step; // 换算
        }

        /**
         * 内部：格式化显示。
         */
        private String format(double v) { // 格式化
            return String.format(Locale.ROOT, "%." + decimals + "f", v); // 按小数位
        }
    }

    /**
     * 一行开关：复选框。
     */
    public static class CheckRow extends JPanel { // 开关行
        private final JCheckBox box; // 复选框

        /**
         * 构造。
         */
        public CheckRow(String title, boolean value, java.util.function.Consumer<Boolean> onChange) { // 构造
            setLayout(null); // 手排
            setOpaque(false); // 透明
            setPreferredSize(new Dimension(310, 26)); // 行高
            setMaximumSize(new Dimension(310, 26));   // 行宽
            box = new JCheckBox(title, value); // 复选框
            box.setBounds(2, 1, 304, 24); // 位置
            box.setOpaque(false); // 透明
            box.addActionListener(e -> { // 点击
                if (onChange != null) { // 有回调
                    onChange.accept(box.isSelected()); // 通知
                }
            });
            add(box); // 加入
        }

        /**
         * 程序设值。
         */
        public void setValue(boolean v) { // 设值
            box.setSelected(v); // 设选中
        }
    }

    /**
     * 一行下拉框。
     */
    public static class ComboRow extends JPanel { // 下拉行
        private final JComboBox<String> combo; // 下拉

        /**
         * 构造。
         */
        public ComboRow(String title, String[] items, int index, IntConsumer onChange) { // 构造
            setLayout(null); // 手排
            setOpaque(false); // 透明
            setPreferredSize(new Dimension(310, 30)); // 行高
            setMaximumSize(new Dimension(310, 30));   // 行宽
            JLabel label = new JLabel(title); // 标题
            label.setBounds(2, 5, 92, 20); // 位置
            combo = new JComboBox<>(items); // 下拉
            combo.setUI(new javax.swing.plaf.basic.BasicComboBoxUI()); // 基础 UI 才吃自定义配色
            combo.setBounds(96, 3, 210, 24); // 位置
            combo.setSelectedIndex(XuMath.clampInt(index, 0, Math.max(0, items.length - 1))); // 初值
            combo.addActionListener(e -> { // 选择
                if (onChange != null) { // 有回调
                    onChange.accept(combo.getSelectedIndex()); // 通知
                }
            });
            add(label); // 加标题
            add(combo); // 加下拉
        }

        /**
         * 程序设索引。
         */
        public void setIndex(int i) { // 设索引
            if (combo.getItemCount() > 0) { // 有项目
                combo.setSelectedIndex(XuMath.clampInt(i, 0, combo.getItemCount() - 1)); // 设置
            }
        }
    }

    /**
     * 直方图控件：RGB 三条曲线叠加。
     */
    public static class HistogramPanel extends JPanel { // 直方图
        private XuImageOps.Histogram data; // 数据

        /**
         * 构造。
         */
        public HistogramPanel() { // 构造
            setOpaque(true); // 自绘底色
            setBackground(XuTheme.graphBack()); // 图表底
            setPreferredSize(new Dimension(280, 130)); // 默认尺寸
        }

        /**
         * 更新数据并重绘。
         */
        public void setData(XuImageOps.Histogram data) { // 更新
            this.data = data; // 保存
            setBackground(XuTheme.graphBack()); // 跟随主题
            repaint(); // 重绘
        }

        /**
         * 绘制。
         */
        @Override
        protected void paintComponent(Graphics g0) { // 自绘
            super.paintComponent(g0); // 清屏
            Graphics2D g = (Graphics2D) g0; // 2D 画笔
            g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON); // 抗锯齿
            g.setColor(getBackground()); // 底色
            g.fillRect(0, 0, getWidth(), getHeight()); // 铺满
            if (data == null) { // 无数据
                return; // 结束
            }
            int w = getWidth(); // 宽
            int h = getHeight(); // 高
            int max = Math.max(1, data.maxCount); // 归一化
            drawCurve(g, data.red, new Color(210, 255, 90, 90), w, h, max);   // 红
            drawCurve(g, data.green, new Color(210, 90, 240, 120), w, h, max); // 绿
            drawCurve(g, data.blue, new Color(210, 100, 160, 255), w, h, max); // 蓝
        }

        /**
         * 内部：画一条曲线。
         */
        private void drawCurve(Graphics2D g, int[] values, Color color, int w, int h, int max) { // 曲线
            g.setColor(color); // 颜色
            g.setStroke(new BasicStroke(1.2f)); // 线宽
            int[] xs = new int[w]; // 横坐标
            int[] ys = new int[w]; // 纵坐标
            for (int x = 0; x < w; x++) { // 逐列
                int idx = x * 256 / Math.max(1, w); // 对应桶
                double value = Math.min(1.0, (double) values[idx] / max); // 归一
                xs[x] = x; // 横
                ys[x] = (int) (h - value * (h - 4) - 2); // 纵
            }
            g.drawPolyline(xs, ys, w); // 折线
        }
    }

    /**
     * 曲线编辑器：四通道、拖动控制点、右键删除、空白左键新增。
     */
    public static class CurveEditor extends JPanel { // 曲线编辑器
        private XuParams.CurveSet curves; // 曲线集合
        private int channel = 0;          // 当前通道 0 RGB 1 R 2 G 3 B
        private int drag = -1;            // 正在拖的点
        private Runnable changed;         // 变化回调

        /**
         * 构造。
         */
        public CurveEditor() { // 构造
            setOpaque(true); // 自绘底色
            setBackground(XuTheme.graphBack()); // 图表底
            setPreferredSize(new Dimension(280, 220)); // 高
            MouseAdapter mouse = new MouseAdapter() { // 鼠标监听
                @Override
                public void mousePressed(MouseEvent e) {
                    onDown(e);
                } // 按下

                @Override
                public void mouseDragged(MouseEvent e) {
                    onMove(e);
                } // 拖动

                @Override
                public void mouseReleased(MouseEvent e) {
                    drag = -1;
                } // 松开
            };
            addMouseListener(mouse); // 加监听
            addMouseMotionListener(mouse); // 加拖动监听
        }

        /**
         * 设置曲线数据。
         */
        public void setCurves(XuParams.CurveSet curves, int channel) { // 设置
            this.curves = curves;
            this.channel = channel; // 保存
            setBackground(XuTheme.graphBack()); // 跟随主题
            repaint(); // 重绘
        }

        /**
         * 取当前通道。
         */
        public int getChannel() { // 读通道
            return channel; // 返回
        }

        /**
         * 设置当前通道。
         */
        public void setChannel(int channel) { // 设通道
            this.channel = channel; // 保存
            repaint(); // 重绘
        }

        /**
         * 设置变化回调。
         */
        public void setChanged(Runnable changed) { // 设回调
            this.changed = changed; // 保存
        }

        /**
         * 内部：取当前通道点列表。
         */
        private List<XuParams.CurvePoint> points() { // 当前点
            if (curves == null) { // 防空
                return null; // 空
            }
            switch (channel) { // 按通道
                case 1:
                    return curves.red;   // 红
                case 2:
                    return curves.green; // 绿
                case 3:
                    return curves.blue;  // 蓝
                default:
                    return curves.rgb;  // 主
            }
        }

        /**
         * 内部：控制点坐标 → 屏幕坐标。
         */
        private Point toScreen(double x, double y) { // 坐标转换
            int w = Math.max(1, getWidth() - 16); // 有效宽
            int h = Math.max(1, getHeight() - 16); // 有效高
            return new Point((int) (x * w + 8), (int) ((1 - y) * h + 8)); // 映射
        }

        /**
         * 内部：屏幕坐标 → 控制点坐标。
         */
        private Point.Double toUnit(Point p) { // 反向转换
            int w = Math.max(1, getWidth() - 16); // 有效宽
            int h = Math.max(1, getHeight() - 16); // 有效高
            double x = (p.x - 8.0) / w; // 横
            double y = 1.0 - (p.y - 8.0) / h; // 纵
            return new Point.Double(x, y); // 返回
        }

        /**
         * 绘制。
         */
        @Override
        protected void paintComponent(Graphics g0) { // 自绘
            super.paintComponent(g0); // 清屏
            Graphics2D g = (Graphics2D) g0; // 2D 画笔
            g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON); // 抗锯齿
            g.setColor(getBackground()); // 底色
            g.fillRect(0, 0, getWidth(), getHeight()); // 铺满
            g.setColor(new Color(60, 255, 255, 255)); // 网格色
            int w = Math.max(1, getWidth() - 16); // 有效宽
            int h = Math.max(1, getHeight() - 16); // 有效高
            for (int i = 0; i <= 4; i++) { // 竖线
                int x = 8 + i * w / 4; // 位置
                g.drawLine(x, 8, x, getHeight() - 8); // 画
            }
            for (int i = 0; i <= 4; i++) { // 横线
                int y = 8 + i * h / 4; // 位置
                g.drawLine(8, y, getWidth() - 8, y); // 画
            }
            List<XuParams.CurvePoint> pts = points(); // 点
            if (pts == null) { // 防空
                return; // 结束
            }
            Color color = channel == 1 ? new Color(255, 90, 90) : channel == 2 ? new Color(90, 240, 120)
                    : channel == 3 ? new Color(100, 160, 255) : Color.WHITE; // 通道色
            g.setColor(color); // 设色
            g.setStroke(new BasicStroke(1.6f)); // 线宽
            int prevX = 0; // 上一个 x
            int prevY = 0; // 上一个 y
            for (int i = 0; i <= 128; i++) { // 采样
                double x = i / 128.0; // 输入
                Point sp = toScreen(x, XuParams.sampleCurve(pts, x)); // 屏幕点
                if (i > 0) { // 不是首点
                    g.drawLine(prevX, prevY, sp.x, sp.y); // 连线
                }
                prevX = sp.x;
                prevY = sp.y; // 记录
            }
            g.setColor(Color.WHITE); // 白点
            for (XuParams.CurvePoint p : pts) { // 控制点
                Point sp = toScreen(p.x, p.y); // 屏幕
                g.fillOval(sp.x - 3, sp.y - 3, 6, 6); // 画点
            }
            g.setColor(new Color(200, 210, 225)); // 通道名
            g.setFont(XuTheme.font(11, true)); // 字体
            g.drawString(channel == 0 ? "RGB" : channel == 1 ? "R" : channel == 2 ? "G" : "B", 10, 18); // 绘制
        }

        /**
         * 内部：找最近控制点。
         */
        private int hit(Point p) { // 命中检测
            List<XuParams.CurvePoint> pts = points(); // 点
            if (pts == null) { // 防空
                return -1; // 未命中
            }
            for (int i = 0; i < pts.size(); i++) { // 遍历
                Point s = toScreen(pts.get(i).x, pts.get(i).y); // 屏幕点
                if (Math.abs(s.x - p.x) <= 7 && Math.abs(s.y - p.y) <= 7) { // 足够近
                    return i; // 命中
                }
            }
            return -1; // 未命中
        }

        /**
         * 内部：鼠标按下。
         */
        private void onDown(MouseEvent e) { // 按下
            List<XuParams.CurvePoint> pts = points(); // 点
            if (pts == null) { // 防空
                return; // 结束
            }
            int h = hit(e.getPoint()); // 命中
            if (e.getButton() == MouseEvent.BUTTON3) { // 右键
                if (h > 0 && h < pts.size() - 1) { // 非端点
                    pts.remove(h); // 删除
                    curves.enabled = true; // 启用曲线
                    fireChanged(); // 通知
                }
                return; // 结束
            }
            if (h >= 0) { // 命中现有点
                drag = h; // 开始拖动
                return; // 结束
            }
            if (e.getButton() == MouseEvent.BUTTON1) { // 左键空白
                Point.Double u = toUnit(e.getPoint()); // 归一坐标
                pts.add(new XuParams.CurvePoint(XuMath.clamp(u.x, 0, 1), XuMath.clamp(u.y, 0, 1))); // 新点
                XuParams.normalizeCurve(pts); // 排序去重
                drag = hit(e.getPoint()); // 选中新点
                curves.enabled = true; // 启用
                fireChanged(); // 通知
            }
        }

        /**
         * 内部：拖动。
         */
        private void onMove(MouseEvent e) { // 拖动
            if (drag < 0) { // 没在拖
                return; // 结束
            }
            List<XuParams.CurvePoint> pts = points(); // 点
            if (pts == null || drag >= pts.size()) { // 防空越界
                return; // 结束
            }
            Point.Double u = toUnit(e.getPoint()); // 归一
            double nx = XuMath.clamp(u.x, 0, 1); // 钳制
            double ny = XuMath.clamp(u.y, 0, 1); // 钳制
            if (drag == 0) { // 左端点
                nx = 0; // 只能改 Y
            } else if (drag == pts.size() - 1) { // 右端点
                nx = 1; // 只能改 Y
            } else { // 中间点
                nx = XuMath.clamp(nx, pts.get(drag - 1).x + 0.005, pts.get(drag + 1).x - 0.005); // 保持顺序
            }
            pts.get(drag).x = nx; // 更新 X
            pts.get(drag).y = ny; // 更新 Y
            curves.enabled = true; // 启用
            fireChanged(); // 通知
        }

        /**
         * 内部：触发变化。
         */
        private void fireChanged() { // 通知
            repaint(); // 重绘
            if (changed != null) { // 有回调
                changed.run(); // 执行
            }
        }
    }

    /**
     * 查看器：缩放、平移、前后对比分屏、吸管。
     */
    public static class Viewer extends JPanel { // 查看器
        private XuBitmap image;        // 当前显示图
        private XuBitmap original;     // 原图（对比）
        private BufferedImage imageBuf;    // 缓存位图
        private BufferedImage originalBuf; // 缓存原图
        private double zoom = 1.0;     // 缩放
        private double offsetX;        // 平移 x
        private double offsetY;        // 平移 y
        private boolean compare;       // 对比模式
        private boolean panning;       // 正在平移
        private Point panStart;        // 平移起点
        private boolean pickMode;      // 吸管模式
        private PickedListener picked; // 吸管回调
        private boolean needFit;       // 等待首次布局后自动适应

        /**
         * 构造。
         */
        public Viewer() { // 构造
            setOpaque(true); // 自绘底
            setBackground(XuTheme.viewerBack()); // 深底
            addMouseListener(new MouseAdapter() { // 鼠标
                @Override
                public void mousePressed(MouseEvent e) {
                    onDown(e);
                } // 按下

                @Override
                public void mouseReleased(MouseEvent e) {
                    panning = false;
                } // 松开

                @Override
                public void mouseClicked(MouseEvent e) {
                    if (e.getClickCount() == 2) {
                        fit();
                    }
                } // 双击适应
            });
            addMouseMotionListener(new MouseAdapter() { // 拖动
                @Override
                public void mouseDragged(MouseEvent e) {
                    onDrag(e);
                } // 拖动
            });
            addMouseWheelListener(this::onWheel); // 滚轮
        }

        /**
         * 设置图片。
         */
        public void setImage(XuBitmap image, XuBitmap original) { // 设置
            this.image = image; // 当前
            this.original = original; // 原图
            this.imageBuf = image == null ? null : image.toBufferedImage(); // 缓存
            this.originalBuf = original == null ? null : original.toBufferedImage(); // 缓存
            this.needFit = image != null; // 新图等布局后适应
            repaint(); // 重绘
        }

        /**
         * 设置吸管回调。
         */
        public void setPickedListener(PickedListener picked) { // 设置
            this.picked = picked; // 保存
        }

        /**
         * 是否对比模式。
         */
        public boolean isCompare() { // 读对比
            return compare; // 返回
        }

        /**
         * 设置对比模式。
         */
        public void setCompare(boolean compare) { // 设对比
            this.compare = compare; // 保存
            repaint(); // 重绘
        }

        /**
         * 是否吸管模式。
         */
        public boolean isPickMode() { // 读吸管
            return pickMode; // 返回
        }

        /**
         * 设置吸管模式。
         */
        public void setPickMode(boolean pickMode) { // 设吸管
            this.pickMode = pickMode; // 保存
            setCursor(pickMode ? Cursor.getPredefinedCursor(Cursor.CROSSHAIR_CURSOR) : Cursor.getDefaultCursor()); // 光标
        }

        /**
         * 适应窗口。
         */
        public void fit() { // 适应
            if (image == null) { // 无图
                return; // 结束
            }
            double sx = (double) (getWidth() - 24) / image.width; // 横向比例
            double sy = (double) (getHeight() - 24) / image.height; // 纵向比例
            zoom = Math.max(0.05, Math.min(sx, sy)); // 取小
            offsetX = (getWidth() - image.width * zoom) / 2; // 居中
            offsetY = (getHeight() - image.height * zoom) / 2; // 居中
            repaint(); // 重绘
        }

        /**
         * 100% 显示。
         */
        public void actualSize() { // 原始尺寸
            if (image == null) { // 无图
                return; // 结束
            }
            zoom = 1.0; // 100%
            offsetX = (getWidth() - image.width) / 2.0; // 居中
            offsetY = (getHeight() - image.height) / 2.0; // 居中
            repaint(); // 重绘
        }

        /**
         * 以某点为中心缩放。
         */
        public void zoomAt(Point at, double factor) { // 缩放
            if (image == null) { // 无图
                return; // 结束
            }
            double old = zoom; // 旧缩放
            zoom = XuMath.clamp(zoom * factor, 0.03, 40); // 更新
            offsetX = at.x - (at.x - offsetX) * (zoom / old); // 保持鼠标点不动
            offsetY = at.y - (at.y - offsetY) * (zoom / old); // 保持鼠标点不动
            repaint(); // 重绘
        }

        /**
         * 当前缩放比例。
         */
        public double getZoom() { // 读缩放
            return zoom; // 返回
        }

        /**
         * 绘制。
         */
        @Override
        protected void paintComponent(Graphics g0) { // 自绘
            super.paintComponent(g0); // 清屏
            Graphics2D g = (Graphics2D) g0; // 2D 画笔
            g.setColor(XuTheme.viewerBack()); // 深底
            g.fillRect(0, 0, getWidth(), getHeight()); // 铺满
            if (imageBuf == null) { // 无图
                g.setColor(Color.GRAY); // 灰字
                g.setFont(XuTheme.font(14, false)); // 字体
                String hint = "把照片拖进来，或按 Ctrl+O 打开"; // 提示
                FontMetrics fm = g.getFontMetrics(); // 量尺
                g.drawString(hint, (getWidth() - fm.stringWidth(hint)) / 2, getHeight() / 2); // 居中
                return; // 结束
            }
            if (needFit && getWidth() > 10 && getHeight() > 10) { // 首次拿到真实尺寸
                needFit = false; // 清标记
                fit(); // 适应窗口
                return; // 本次先不画
            }
            int w = Math.max(1, (int) (image.width * zoom)); // 目标宽
            int h = Math.max(1, (int) (image.height * zoom)); // 目标高
            int dx = (int) offsetX; // 目标 x
            int dy = (int) offsetY; // 目标 y
            Object interpolation = zoom >= 1 ? RenderingHints.VALUE_INTERPOLATION_NEAREST_NEIGHBOR
                    : RenderingHints.VALUE_INTERPOLATION_BILINEAR; // 放大不糊
            g.setRenderingHint(RenderingHints.KEY_INTERPOLATION, interpolation); // 设置插值
            if (compare && originalBuf != null) { // 对比分屏
                int split = dx + w / 2; // 分界
                g.setClip(dx, dy, split - dx, h); // 左半
                g.drawImage(originalBuf, dx, dy, w, h, null); // 原图
                g.setClip(split, dy, dx + w - split, h); // 右半
                g.drawImage(imageBuf, dx, dy, w, h, null); // 效果图
                g.setClip(null); // 清裁剪
                g.setColor(Color.WHITE); // 分割线
                g.drawLine(split, dy, split, dy + h); // 画线
            } else { // 普通显示
                g.setClip(0, 0, getWidth(), getHeight()); // 剪到视口
                g.drawImage(imageBuf, dx, dy, w, h, null); // 绘制
                g.setClip(null); // 清裁剪
            }
        }

        /**
         * 内部：鼠标按下。
         */
        private void onDown(MouseEvent e) { // 按下
            if (image == null) { // 无图
                return; // 结束
            }
            if (pickMode) { // 吸管
                double ix = (e.getX() - offsetX) / zoom; // 图坐标 x
                double iy = (e.getY() - offsetY) / zoom; // 图坐标 y
                if (ix >= 0 && iy >= 0 && ix < image.width && iy < image.height) { // 在图内
                    int p = image.get((int) ix, (int) iy); // 像素
                    if (picked != null) { // 有回调
                        picked.picked(ix / image.width, iy / image.height,
                                new Color((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF)); // 通知
                    }
                }
                return; // 结束
            }
            if (e.getButton() == MouseEvent.BUTTON1) { // 左键
                panning = true; // 开始平移
                panStart = e.getPoint(); // 起点
                setCursor(Cursor.getPredefinedCursor(Cursor.HAND_CURSOR)); // 手形
            }
        }

        /**
         * 内部：拖动平移。
         */
        private void onDrag(MouseEvent e) { // 拖动
            if (!panning) { // 没在拖
                return; // 结束
            }
            offsetX += e.getX() - panStart.x; // 平移 x
            offsetY += e.getY() - panStart.y; // 平移 y
            panStart = e.getPoint(); // 更新起点
            repaint(); // 重绘
        }

        /**
         * 内部：滚轮缩放。
         */
        private void onWheel(MouseWheelEvent e) { // 滚轮
            zoomAt(e.getPoint(), e.getWheelRotation() < 0 ? 1.15 : 1 / 1.15); // 上滚放大
        }

        /**
         * 吸管采样回调：归一坐标 + 颜色。
         */
        public interface PickedListener { // 吸管接口
            void picked(double ux, double uy, Color color); // 回调
        }
    }

    /**
     * 胶片条：横向缩略图列表，点击切换。
     */
    public static class Filmstrip extends JPanel { // 胶片条
        private final List<XuBitmap> thumbs = new ArrayList<>(); // 缩略图
        private final List<String> names = new ArrayList<>();    // 名称
        private int selected = -1; // 当前
        private IntConsumer onSelect; // 选中回调

        /**
         * 构造。
         */
        public Filmstrip() { // 构造
            setOpaque(true); // 自绘底
            setBackground(new Color(20, 24, 32)); // 深底
            setPreferredSize(new Dimension(400, 78)); // 高度
            addMouseListener(new MouseAdapter() { // 点击
                @Override
                public void mouseClicked(MouseEvent e) { // 点击
                    int index = (e.getX() - 6) / 86; // 每格 86 像素
                    if (index >= 0 && index < thumbs.size()) { // 有效
                        selected = index; // 选中
                        repaint(); // 重绘
                        if (onSelect != null) { // 有回调
                            onSelect.accept(index); // 通知
                        }
                    }
                }
            });
        }

        /**
         * 设置选中回调。
         */
        public void setOnSelect(IntConsumer onSelect) { // 设回调
            this.onSelect = onSelect; // 保存
        }

        /**
         * 设置列表。
         */
        public void setItems(List<XuBitmap> thumbs, List<String> names, int selected) { // 设置
            this.thumbs.clear(); // 清空
            this.names.clear(); // 清空
            this.thumbs.addAll(thumbs); // 填充
            this.names.addAll(names); // 填充
            this.selected = selected; // 选中
            repaint(); // 重绘
        }

        /**
         * 绘制。
         */
        @Override
        protected void paintComponent(Graphics g0) { // 自绘
            super.paintComponent(g0); // 清屏
            Graphics2D g = (Graphics2D) g0; // 2D 画笔
            g.setColor(getBackground()); // 底色
            g.fillRect(0, 0, getWidth(), getHeight()); // 铺满
            g.setRenderingHint(RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BILINEAR); // 平滑
            for (int i = 0; i < thumbs.size(); i++) { // 逐个
                int x = 6 + i * 86; // 格位置
                XuBitmap thumb = thumbs.get(i); // 缩略图
                if (thumb == null) { // 空
                    continue; // 跳过
                }
                double scale = Math.min(78.0 / thumb.width, 60.0 / thumb.height); // 适应
                int tw = Math.max(1, (int) (thumb.width * scale)); // 目标宽
                int th = Math.max(1, (int) (thumb.height * scale)); // 目标高
                g.drawImage(thumb.toBufferedImage(), x + (78 - tw) / 2, 6 + (60 - th) / 2, tw, th, null); // 绘制
                g.setColor(i == selected ? new Color(120, 190, 255) : new Color(60, 70, 86)); // 边框色
                g.setStroke(new BasicStroke(i == selected ? 2f : 1f)); // 边框粗细
                g.drawRect(x, 6, 78, 60); // 画框
            }
            if (thumbs.isEmpty()) { // 空提示
                g.setColor(Color.GRAY); // 灰字
                g.setFont(XuTheme.font(12, false)); // 字体
                g.drawString("胶片条：打开图片后这里显示缩略图", 10, 42); // 提示
            }
        }
    }
}
