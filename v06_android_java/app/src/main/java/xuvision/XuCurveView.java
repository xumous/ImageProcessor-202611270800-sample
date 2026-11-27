package xuvision; // 徐某把曲线编辑器也放在 xuvision，跟参数表挨着

import android.content.Context; // 上下文
import android.graphics.Canvas; // 画布
import android.graphics.Paint; // 画笔
import android.graphics.Path; // 路径
import android.view.GestureDetector; // 长按删除
import android.view.MotionEvent; // 触摸
import android.view.View; // 视图基类

import java.util.List; // 曲线点列表

/**
 * XuCurveView —— RGB/红/绿/蓝 四通道曲线编辑器（作者：徐某）。
 * 左键拖动点、空白处点击新增点、长按删除点；曲线用 Fritsch-Carlson 单调三次插值，
 * 与引擎里的查表完全同一套数学，保证看到的就是导出的。
 */
public class XuCurveView extends View { // 徐某的曲线板

    /**
     * 网格画笔。
     */
    private final Paint gridPaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 网格
    /**
     * 曲线画笔。
     */
    private final Paint curvePaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 当前曲线
    /**
     * 其它通道画笔。
     */
    private final Paint faintPaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 其他通道
    /**
     * 点画笔。
     */
    private final Paint pointPaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 控制点
    /**
     * 路径缓存。
     */
    private final Path path = new Path(); // 复用
    /**
     * 长按检测。
     */
    private final GestureDetector longPress; // 长按
    /**
     * 参数表引用，直接改曲线。
     */
    private XuParams params; // 参数
    /**
     * 当前编辑通道：0 主 RGB，1 红，2 绿，3 蓝。
     */
    private int channel = 0; // 通道
    /**
     * 主题。
     */
    private XuTheme theme = XuTheme.byIndex(1); // 主题
    /**
     * 变更回调。
     */
    private OnCurveChanged listener; // 回调
    /**
     * 当前拖动的点索引。
     */
    private int dragIndex = -1; // -1 表示没拖

    /**
     * 构造。
     */
    public XuCurveView(Context context) { // 构造
        super(context); // 基类
        gridPaint.setColor(0x33FFFFFF); // 网格色
        gridPaint.setStrokeWidth(XuTheme.dp(context, 0.7f)); // 线宽
        curvePaint.setStrokeWidth(XuTheme.dp(context, 2f)); // 当前曲线
        curvePaint.setStyle(Paint.Style.STROKE); // 描边
        faintPaint.setStrokeWidth(XuTheme.dp(context, 1f)); // 其他曲线
        faintPaint.setStyle(Paint.Style.STROKE); // 描边
        pointPaint.setStyle(Paint.Style.FILL); // 实心点
        longPress = new GestureDetector(context, new GestureDetector.SimpleOnGestureListener() { // 长按监听
            @Override
            public void onLongPress(MotionEvent e) { // 长按
                if (params == null) { // 没参数
                    return; // 忽略
                } // 判断结束
                List<XuParams.CurvePoint> pts = currentPoints(); // 当前曲线
                int idx = nearestPoint(e.getX(), e.getY(), pts); // 最近点
                if (idx > 0 && idx < pts.size() - 1) { // 端点不删
                    pts.remove(idx); // 删除
                    XuParams.normalizeCurve(pts); // 整理
                    if (listener != null) listener.onChanged(); // 通知
                    invalidate(); // 重绘
                } // 判断结束
            } // 长按结束
        }); // 监听结束
    } // 构造结束

    /**
     * 内部：钳到 0..1。
     */
    private static double clamp01(double v) { // 钳制
        return v < 0 ? 0 : (v > 1 ? 1 : v); // 三目
    } // 钳制结束

    /**
     * 绑定参数。
     */
    public void setParams(XuParams value) { // 设置
        params = value; // 记录
        invalidate(); // 重绘
    } // 设置结束

    /**
     * 设置通道。
     */
    public void setChannel(int value) { // 通道
        channel = ((value % 4) + 4) % 4; // 归一
        invalidate(); // 重绘
    } // 通道结束

    /**
     * 设置主题。
     */
    public void setTheme(XuTheme value) { // 主题
        theme = value; // 记录
        invalidate(); // 重绘
    } // 主题结束

    /**
     * 设置回调。
     */
    public void setOnCurveChanged(OnCurveChanged value) { // 回调
        listener = value; // 记录
    } // 回调结束

    /**
     * 内部：取当前通道的点表。
     */
    private List<XuParams.CurvePoint> currentPoints() { // 当前点表
        if (channel == 1) return params.curve.red; // 红
        if (channel == 2) return params.curve.green; // 绿
        if (channel == 3) return params.curve.blue; // 蓝
        return params.curve.rgb; // 主曲线
    } // 取表结束

    /**
     * 内部：坐标映射。
     */
    private float mapX(double x) { // 横
        return (float) (x * (getWidth() - 1)); // 0..1 映射到宽
    } // 映射结束

    /**
     * 内部：坐标映射。
     */
    private float mapY(double y) { // 纵
        return (float) ((1 - y) * (getHeight() - 1)); // 0..1 映射到高（上下翻转）
    } // 映射结束

    /**
     * 绘制。
     */
    @Override
    protected void onDraw(Canvas canvas) { // 自绘
        super.onDraw(canvas); // 基类
        int w = getWidth(); // 宽
        int h = getHeight(); // 高
        canvas.drawColor(theme.panelAlt); // 底
        for (int i = 1; i < 4; i++) { // 网格
            float x = w * i / 4f; // 竖线
            canvas.drawLine(x, 0, x, h, gridPaint); // 画
            float y = h * i / 4f; // 横线
            canvas.drawLine(0, y, w, y, gridPaint); // 画
        } // 网格结束
        gridPaint.setColor(0x55F4C678); // 对角线用暖金
        canvas.drawLine(0, h, w, 0, gridPaint); // 对角参考线
        gridPaint.setColor(0x33FFFFFF); // 恢复网格色
        if (params == null) { // 没参数
            return; // 结束
        } // 判断结束
        drawCurve(canvas, params.curve.rgb, 0xFFFF9F43, channel == 0); // 主曲线
        drawCurve(canvas, params.curve.red, 0xFFFF6B6B, channel == 1); // 红
        drawCurve(canvas, params.curve.green, 0xFF51CF66, channel == 2); // 绿
        drawCurve(canvas, params.curve.blue, 0xFF4DABF7, channel == 3); // 蓝
        List<XuParams.CurvePoint> pts = currentPoints(); // 当前点
        pointPaint.setColor(0xFFFFFFFF); // 白点
        for (int i = 0; i < pts.size(); i++) { // 逐点
            canvas.drawCircle(mapX(pts.get(i).x), mapY(pts.get(i).y), XuTheme.dp(getContext(), 4.2f), pointPaint); // 画点
        } // 循环结束
        if (channel != 0) { // 非主曲线时提示
            pointPaint.setColor(0x99FFFFFF); // 半透明
        } // 判断结束
    } // 绘制结束

    /**
     * 内部：画一条曲线（用引擎同款 LUT 采样）。
     */
    private void drawCurve(Canvas canvas, List<XuParams.CurvePoint> points, int color, boolean active) { // 画曲线
        int[] lut = XuParams.buildCurveLut(points); // 256 项查表
        path.reset(); // 清空
        for (int i = 0; i < 256; i++) { // 采样
            float x = i / 255f * (getWidth() - 1); // 横
            float y = (1 - lut[i] / 255f) * (getHeight() - 1); // 纵
            if (i == 0) { // 起点
                path.moveTo(x, y); // 移动
            } else { // 后续
                path.lineTo(x, y); // 连线
            } // 判断结束
        } // 循环结束
        Paint p = active ? curvePaint : faintPaint; // 选笔
        p.setColor(color); // 通道色
        p.setAlpha(active ? 255 : 90); // 当前通道更亮
        canvas.drawPath(path, p); // 绘制
    } // 曲线结束

    /**
     * 内部：找最近的点。
     */
    private int nearestPoint(float px, float py, List<XuParams.CurvePoint> pts) { // 最近点
        int best = -1; // 结果
        float bestDist = XuTheme.dp(getContext(), 26); // 命中半径
        for (int i = 0; i < pts.size(); i++) { // 遍历
            float dx = mapX(pts.get(i).x) - px; // 横向差
            float dy = mapY(pts.get(i).y) - py; // 纵向差
            float d = (float) Math.sqrt(dx * dx + dy * dy); // 距离
            if (d < bestDist) { // 更近
                bestDist = d; // 更新
                best = i; // 记录
            } // 判断结束
        } // 循环结束
        return best; // 返回
    } // 找点结束

    /**
     * 触摸：拖动、点击新增、长按删除。
     */
    @Override
    public boolean onTouchEvent(MotionEvent event) { // 触摸
        longPress.onTouchEvent(event); // 先给长按
        if (params == null) { // 没参数
            return false; // 不处理
        } // 判断结束
        List<XuParams.CurvePoint> pts = currentPoints(); // 当前点表
        switch (event.getActionMasked()) { // 分动作
            case MotionEvent.ACTION_DOWN: { // 按下
                if (getParent() != null) getParent().requestDisallowInterceptTouchEvent(true); // 不让外层 ScrollView 抢走拖动
                dragIndex = nearestPoint(event.getX(), event.getY(), pts); // 找最近
                if (dragIndex < 0) { // 空白处
                    double nx = clamp01(event.getX() / (getWidth() - 1)); // 归一 x
                    double ny = clamp01(1 - event.getY() / (getHeight() - 1)); // 归一 y
                    pts.add(new XuParams.CurvePoint(nx, ny)); // 新增点
                    XuParams.normalizeCurve(pts); // 排序去重
                    dragIndex = nearestPoint(event.getX(), event.getY(), pts); // 重新定位
                    if (listener != null) listener.onChanged(); // 通知
                } // 判断结束
                invalidate(); // 重绘
                return true; // 消费
            } // 按下结束
            case MotionEvent.ACTION_MOVE: { // 移动
                if (dragIndex >= 0 && dragIndex < pts.size()) { // 有点可拖
                    XuParams.CurvePoint point = pts.get(dragIndex); // 取点
                    point.x = clamp01(event.getX() / (getWidth() - 1)); // 更新 x
                    point.y = clamp01(1 - event.getY() / (getHeight() - 1)); // 更新 y
                    invalidate(); // 重绘
                } // 判断结束
                return true; // 消费
            } // 移动结束
            case MotionEvent.ACTION_UP: // 抬起
            case MotionEvent.ACTION_CANCEL: { // 取消
                if (getParent() != null) getParent().requestDisallowInterceptTouchEvent(false); // 恢复外层滚动
                if (dragIndex >= 0) { // 有改动
                    XuParams.normalizeCurve(pts); // 排序
                    if (listener != null) listener.onChanged(); // 通知
                } // 判断结束
                dragIndex = -1; // 复位
                invalidate(); // 重绘
                return true; // 消费
            } // 抬起结束
            default: // 其它
                return true; // 消费
        } // 分支结束
    } // 触摸结束

    /**
     * 曲线变化回调。
     */
    public interface OnCurveChanged { // 徐某的回调口
        void onChanged(); // 参数已改
    } // 接口结束
} // 徐某收起曲线尺，纸上的弧线还带着铅笔味
