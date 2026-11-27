package xuvision.dto; // 渲染结果 DTO：Service 返回它，Controller 再决定编 JPEG 还是拼 JSON

import java.awt.Rectangle; // 人脸框是 AWT 矩形，Servlet 层不直接碰模型内部

import xuvision.model.XuBitmap; // 处理后的位图
import xuvision.model.XuImageOps; // 直方图内部类

/**
 * XuRenderDto —— 一次预览/全尺寸渲染的全部产物（作者：徐某）。
 * 徐某把“渲染出了什么”与“怎么回给浏览器”拆开：Service 只产出本对象，
 * Controller 看到它就能按 ?format=json 或默认 JPEG 两种方式输出。
 */
public final class XuRenderDto { // 渲染结果的纯数据载体

    /**
     * 处理后的位图。
     */
    private final XuBitmap image; // 像素结果
    /**
     * 渲染耗时（毫秒）。
     */
    private final long elapsed; // 状态栏显示
    /**
     * 原图宽。
     */
    private final int sourceW; // 信息面板
    /**
     * 原图高。
     */
    private final int sourceH; // 信息面板
    /**
     * 四通道直方图。
     */
    private final XuImageOps.Histogram histogram; // 右侧图表
    /**
     * 人脸框，可能为 null。
     */
    private final Rectangle face; // 人脸增强提示
    /**
     * 本次预览长边。
     */
    private final int previewMaxEdge; // 前端记录

    /**
     * 构造：一次装齐。
     */
    public XuRenderDto(XuBitmap image, long elapsed, int sourceW, int sourceH, XuImageOps.Histogram histogram, Rectangle face, int previewMaxEdge) { // 徐某按需组装
        this.image = image; // 位图
        this.elapsed = elapsed; // 耗时
        this.sourceW = sourceW; // 原宽
        this.sourceH = sourceH; // 原高
        this.histogram = histogram; // 直方图
        this.face = face; // 人脸
        this.previewMaxEdge = previewMaxEdge; // 预览长边
    } // 结束

    /**
     * 读取位图。
     */
    public XuBitmap getImage() {
        return image;
    } // Service 之间传值

    /**
     * 读取耗时。
     */
    public long getElapsed() {
        return elapsed;
    } // Controller 写响应头

    /**
     * 读取原宽。
     */
    public int getSourceW() {
        return sourceW;
    } // 响应头 X-Xu-Source-W

    /**
     * 读取原高。
     */
    public int getSourceH() {
        return sourceH;
    } // 响应头 X-Xu-Source-H

    /**
     * 读取直方图。
     */
    public XuImageOps.Histogram getHistogram() {
        return histogram;
    } // JSON 输出

    /**
     * 读取人脸框。
     */
    public Rectangle getFace() {
        return face;
    } // 可能 null

    /**
     * 读取预览长边。
     */
    public int getPreviewMaxEdge() {
        return previewMaxEdge;
    } // JSON 输出
} // 结束
