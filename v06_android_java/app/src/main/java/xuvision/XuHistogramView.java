package xuvision; // 徐某把直方图也收进 xuvision，跟像素算子做邻居

import android.content.Context; // 上下文
import android.graphics.Canvas; // 画布
import android.graphics.Color; // 颜色
import android.graphics.Paint; // 画笔
import android.graphics.Path; // 曲线路径
import android.view.View; // 视图基类

/**
 * XuHistogramView —— RGB + 亮度直方图（作者：徐某）。
 * 数据来自 XuImageOps.histogram，监督视图只负责把四条曲线画得干净。
 */
public class XuHistogramView extends View { // 徐某的直方图

    /**
     * 填充画笔。
     */
    private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 亮度填充
    /**
     * 线条画笔。
     */
    private final Paint linePaint = new Paint(Paint.ANTI_ALIAS_FLAG); // RGB 线条
    /**
     * 网格画笔。
     */
    private final Paint gridPaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 网格
    /**
     * 路径缓存。
     */
    private final Path path = new Path(); // 复用路径
    /**
     * 当前直方图数据。
     */
    private XuImageOps.Histogram histogram; // 数据
    /**
     * 主题。
     */
    private XuTheme theme = XuTheme.byIndex(1); // 默认午夜

    /**
     * 构造。
     */
    public XuHistogramView(Context context) { // 构造
        super(context); // 基类
        gridPaint.setColor(0x22FFFFFF); // 淡网格
        gridPaint.setStrokeWidth(XuTheme.dp(context, 0.7f)); // 线宽
        linePaint.setStrokeWidth(XuTheme.dp(context, 1.1f)); // 线宽
        linePaint.setStyle(Paint.Style.STROKE); // 只描边
        fillPaint.setStyle(Paint.Style.FILL); // 填充
    } // 构造结束

    /**
     * 设置数据。
     */
    public void setHistogram(XuImageOps.Histogram value) { // 设置
        histogram = value; // 记录
        invalidate(); // 重绘
    } // 设置结束

    /**
     * 设置主题。
     */
    public void setTheme(XuTheme value) { // 主题
        theme = value; // 记录
        invalidate(); // 重绘
    } // 主题结束

    /**
     * 绘制。
     */
    @Override
    protected void onDraw(Canvas canvas) { // 自绘
        super.onDraw(canvas); // 基类
        int w = getWidth(); // 宽
        int h = getHeight(); // 高
        canvas.drawColor(theme.panelAlt); // 面板底
        for (int i = 1; i < 4; i++) { // 画三条竖网格
            float x = w * i / 4f; // 横坐标
            canvas.drawLine(x, 0, x, h, gridPaint); // 竖线
            float y = h * i / 4f; // 纵坐标
            canvas.drawLine(0, y, w, y, gridPaint); // 横线
        } // 网格结束
        if (histogram == null) { // 没数据
            return; // 结束
        } // 判断结束
        int max = Math.max(1, histogram.maxCount); // 峰值
        path.reset(); // 清空路径
        path.moveTo(0, h); // 起点左下
        for (int i = 0; i < 256; i++) { // 亮度填充
            float x = i / 255f * w; // 横坐标
            float y = h - (float) Math.sqrt(histogram.luma[i] / (double) max) * h * 0.92f; // 开方压缩更耐看
            path.lineTo(x, y); // 连到
        } // 循环结束
        path.lineTo(w, h); // 右下
        path.close(); // 闭合
        fillPaint.setColor(0x556E7681); // 半透明灰
        canvas.drawPath(path, fillPaint); // 填充
        drawChannel(canvas, histogram.red, 0xFFFF6B6B, w, h, max); // 红
        drawChannel(canvas, histogram.green, 0xFF51CF66, w, h, max); // 绿
        drawChannel(canvas, histogram.blue, 0xFF4DABF7, w, h, max); // 蓝
    } // 绘制结束

    /**
     * 画一条通道曲线。
     */
    private void drawChannel(Canvas canvas, int[] data, int color, int w, int h, int max) { // 通道
        path.reset(); // 清空
        for (int i = 0; i < 256; i++) { // 逐桶
            float x = i / 255f * w; // 横坐标
            float y = h - (float) Math.sqrt(data[i] / (double) max) * h * 0.92f; // 纵坐标
            if (i == 0) { // 第一点
                path.moveTo(x, y); // 起点
            } else { // 后续
                path.lineTo(x, y); // 连线
            } // 判断结束
        } // 循环结束
        linePaint.setColor(color); // 通道色
        linePaint.setAlpha(200); // 略微透明
        canvas.drawPath(path, linePaint); // 绘制
    } // 通道结束
} // 徐某合上直方图
