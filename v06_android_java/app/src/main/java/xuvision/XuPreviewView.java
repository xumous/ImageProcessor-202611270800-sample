package xuvision; // 徐某把查看器放进 xuvision 包，跟引擎共用同一套像素

import android.content.Context; // 徐某需要 Context 造画笔与密度
import android.graphics.Bitmap; // 当前渲染结果
import android.graphics.Canvas; // 自绘画布
import android.graphics.Color; // 颜色
import android.graphics.Paint; // 画笔
import android.graphics.Rect; // 人脸框
import android.graphics.RectF; // 绘制矩形
import android.view.GestureDetector; // 双击与单点手势
import android.view.MotionEvent; // 触摸事件
import android.view.ScaleGestureDetector; // 双指缩放
import android.view.View; // 自定义视图基类

/**
 * XuPreviewView —— 中央查看器（作者：徐某）。
 * 支持双指缩放、拖动平移、双击在“适应窗口/100%”之间切换，
 * 还支持前后对比分屏与白平衡吸管取点；人脸检测结果也在这里画框。
 */
public class XuPreviewView extends View { // 徐某的查看器

    /**
     * 绘制用的画笔。
     */
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG); // 平滑画笔
    /**
     * 背景画笔。
     */
    private final Paint bgPaint = new Paint(); // 背景
    /**
     * 分割线画笔。
     */
    private final Paint linePaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 分割线
    /**
     * 人脸框画笔。
     */
    private final Paint facePaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 人脸框
    /**
     * 提示文字画笔。
     */
    private final Paint hintPaint = new Paint(Paint.ANTI_ALIAS_FLAG); // 提示
    /**
     * 当前渲染结果。
     */
    private Bitmap processed; // 处理后的图
    /**
     * 原图预览，用于前后对比。
     */
    private Bitmap original; // 原图
    /**
     * 是否开启对比分屏。
     */
    private boolean compareMode; // 对比
    /**
     * 人脸框，可能为 null。
     */
    private Rect faceRect; // 人脸
    /**
     * 缩放系数（相对适应窗口）。
     */
    private float scale = 1f; // 缩放
    /**
     * 平移偏移。
     */
    private float offsetX; // 横向偏移
    /**
     * 平移偏移。
     */
    private float offsetY; // 纵向偏移
    /**
     * 是否需要重新适应窗口。
     */
    private boolean needsFit = true; // 新图标记
    /**
     * 是否处于白平衡吸管模式。
     */
    private boolean pickMode; // 吸管
    /**
     * 吸管取点回调。
     */
    private OnPickListener pickListener; // 回调
    /**
     * 手势检测器。
     */
    private GestureDetector gestureDetector; // 双击与单点
    /**
     * 缩放检测器。
     */
    private ScaleGestureDetector scaleDetector; // 双指
    /**
     * 单指拖动起点。
     */
    private float lastX; // 上次 x
    /**
     * 单指拖动起点。
     */
    private float lastY; // 上次 y
    /**
     * 是否正在拖动。
     */
    private boolean dragging; // 拖动标记

    /**
     * 构造。
     */
    public XuPreviewView(Context context) { // 构造
        super(context); // 基类
        setBackgroundColor(Color.TRANSPARENT); // 透明由 onDraw 画
        bgPaint.setColor(0xFF0A0D12); // 深色底
        linePaint.setColor(0xCCF4C678); // 暖金分割线
        linePaint.setStrokeWidth(XuTheme.dp(context, 1.2f)); // 线宽
        facePaint.setColor(0xFFFFC857); // 人脸框金色
        facePaint.setStyle(Paint.Style.STROKE); // 只描边
        facePaint.setStrokeWidth(XuTheme.dp(context, 1.6f)); // 线宽
        hintPaint.setColor(0xFF93A0B4); // 提示灰
        hintPaint.setTextSize(XuTheme.dp(context, 14)); // 字号
        hintPaint.setTextAlign(Paint.Align.CENTER); // 居中
        gestureDetector = new GestureDetector(context, new GestureDetector.SimpleOnGestureListener() { // 徐某的手势小监听
            @Override
            public boolean onDown(MotionEvent e) { // 按下
                return true; // 接收后续事件
            } // 按下结束

            @Override
            public boolean onSingleTapUp(MotionEvent e) { // 单击
                if (pickMode && pickListener != null) { // 吸管模式
                    RectF dst = imageRect(); // 当前绘制区域
                    if (dst.width() > 0) { // 有图
                        float nx = (e.getX() - dst.left) / dst.width(); // 归一化 x
                        float ny = (e.getY() - dst.top) / dst.height(); // 归一化 y
                        pickListener.onPick(nx, ny); // 回传
                    } // 判断结束
                } // 判断结束
                return true; // 已处理
            } // 单击结束

            @Override
            public boolean onDoubleTap(MotionEvent e) { // 双击
                scale = scale > 1.05f ? 1f : 2.5f; // 在适应与放大之间切换
                offsetX = 0; // 回中
                offsetY = 0; // 回中
                invalidate(); // 重绘
                return true; // 已处理
            } // 双击结束
        }); // 监听结束
        scaleDetector = new ScaleGestureDetector(context, new ScaleGestureDetector.SimpleOnScaleGestureListener() { // 双指缩放
            @Override
            public boolean onScale(ScaleGestureDetector detector) { // 缩放中
                scale = clampScale(scale * detector.getScaleFactor()); // 累积并钳制
                invalidate(); // 重绘
                return true; // 已处理
            } // 缩放结束
        }); // 检测器结束
    } // 构造结束

    /**
     * 设置图像；original 可为空。
     */
    public void setImage(Bitmap processed, Bitmap original) { // 设置图
        if (this.processed == null || processed == null || this.processed.getWidth() != processed.getWidth()
                || this.processed.getHeight() != processed.getHeight()) { // 尺寸变了才重新适应
            needsFit = true; // 下一帧重新适应
        } // 判断结束
        this.processed = processed; // 处理图
        this.original = original; // 原图
        invalidate(); // 重绘
    } // 设置结束

    /**
     * 设置对比模式。
     */
    public void setCompare(boolean on) { // 对比
        compareMode = on; // 记录
        invalidate(); // 重绘
    } // 对比结束

    /**
     * 设置人脸框。
     */
    public void setFaceRect(Rect rect) { // 人脸框
        faceRect = rect; // 记录
        invalidate(); // 重绘
    } // 人脸框结束

    /**
     * 判断是否吸管模式。
     */
    public boolean isPickMode() { // 查询
        return pickMode; // 返回
    } // 查询结束

    /**
     * 设置吸管模式。
     */
    public void setPickMode(boolean on) { // 吸管
        pickMode = on; // 记录
        invalidate(); // 重绘
    } // 吸管结束

    /**
     * 设置吸管回调。
     */
    public void setOnPickListener(OnPickListener listener) { // 回调
        pickListener = listener; // 记录
    } // 回调结束

    /**
     * 当前是否显示着图。
     */
    public boolean hasImage() { // 有图吗
        return processed != null; // 判空
    } // 查询结束

    /**
     * 缩放钳制在 0.25..8 倍。
     */
    private float clampScale(float value) { // 钳制
        return value < 0.25f ? 0.25f : (value > 8f ? 8f : value); // 三目
    } // 钳制结束

    /**
     * 计算图片在屏幕上的绘制矩形（适应窗口 × 缩放 + 偏移）。
     */
    private RectF imageRect() { // 绘制区域
        if (processed == null) { // 没图
            return new RectF(); // 空矩形
        } // 判断结束
        float viewW = getWidth(); // 视图宽
        float viewH = getHeight(); // 视图高
        float imgW = processed.getWidth(); // 图宽
        float imgH = processed.getHeight(); // 图高
        float fit = Math.min(viewW / imgW, viewH / imgH); // 适应比例
        if (needsFit) { // 第一次
            scale = 1f; // 复位缩放
            offsetX = 0; // 复位偏移
            offsetY = 0; // 复位偏移
            needsFit = false; // 已适应
        } // 判断结束
        float drawW = imgW * fit * scale; // 实际宽
        float drawH = imgH * fit * scale; // 实际高
        float left = (viewW - drawW) / 2f + offsetX; // 左
        float top = (viewH - drawH) / 2f + offsetY; // 上
        return new RectF(left, top, left + drawW, top + drawH); // 返回
    } // 区域结束

    /**
     * 绘制。
     */
    @Override
    protected void onDraw(Canvas canvas) { // 自绘
        super.onDraw(canvas); // 基类
        canvas.drawRect(0, 0, getWidth(), getHeight(), bgPaint); // 深色背景
        if (processed == null) { // 没图
            canvas.drawText("点“打开图片”载入一张照片", getWidth() / 2f, getHeight() / 2f, hintPaint); // 提示
            return; // 结束
        } // 判断结束
        RectF dst = imageRect(); // 目标区域
        if (compareMode && original != null) { // 分屏对比
            canvas.save(); // 保存
            canvas.clipRect(0, 0, getWidth() / 2f, getHeight()); // 左半
            canvas.drawBitmap(original, null, dst, paint); // 画原图
            canvas.restore(); // 恢复
            canvas.save(); // 保存
            canvas.clipRect(getWidth() / 2f, 0, getWidth(), getHeight()); // 右半
            canvas.drawBitmap(processed, null, dst, paint); // 画处理图
            canvas.restore(); // 恢复
            canvas.drawLine(getWidth() / 2f, 0, getWidth() / 2f, getHeight(), linePaint); // 分割线
            canvas.drawText("原图", getWidth() / 4f, XuTheme.dp(getContext(), 20), hintPaint); // 左标
            canvas.drawText("效果", getWidth() * 3f / 4f, XuTheme.dp(getContext(), 20), hintPaint); // 右标
        } else { // 单图
            canvas.drawBitmap(processed, null, dst, paint); // 画处理图
        } // 分支结束
        if (faceRect != null) { // 人脸框
            float sx = dst.width() / processed.getWidth(); // 横向比例
            float sy = dst.height() / processed.getHeight(); // 纵向比例
            RectF f = new RectF(dst.left + faceRect.left * sx, dst.top + faceRect.top * sy,
                    dst.left + faceRect.right * sx, dst.top + faceRect.bottom * sy); // 映射到屏幕
            canvas.drawRect(f, facePaint); // 画框
        } // 判断结束
        if (pickMode) { // 吸管提示
            canvas.drawText("吸管：点击画面中性灰区域校正白平衡", getWidth() / 2f, getHeight() - XuTheme.dp(getContext(), 12), hintPaint); // 提示
        } // 判断结束
    } // 绘制结束

    /**
     * 触摸事件：先交给缩放与手势，再处理拖动。
     */
    @Override
    public boolean onTouchEvent(MotionEvent event) { // 触摸
        scaleDetector.onTouchEvent(event); // 双指
        gestureDetector.onTouchEvent(event); // 手势
        switch (event.getActionMasked()) { // 分动作
            case MotionEvent.ACTION_DOWN: // 按下
                lastX = event.getX(); // 记录
                lastY = event.getY(); // 记录
                dragging = true; // 开始拖动
                break; // 结束
            case MotionEvent.ACTION_MOVE: // 移动
                if (dragging && event.getPointerCount() == 1 && scale > 1.02f) { // 单指且放大
                    offsetX += event.getX() - lastX; // 横向累积
                    offsetY += event.getY() - lastY; // 纵向累积
                    lastX = event.getX(); // 更新
                    lastY = event.getY(); // 更新
                    invalidate(); // 重绘
                } // 判断结束
                break; // 结束
            case MotionEvent.ACTION_UP: // 抬起
            case MotionEvent.ACTION_CANCEL: // 取消
                dragging = false; // 停止
                break; // 结束
            default: // 其它
                break; // 忽略
        } // 分支结束
        return true; // 已消费
    } // 触摸结束

    /**
     * 吸管回调接口。
     */
    public interface OnPickListener { // 徐某只回传归一化坐标
        void onPick(float nx, float ny); // 0..1
    } // 接口结束
} // 徐某合上查看器，画面还在视网膜里发亮
