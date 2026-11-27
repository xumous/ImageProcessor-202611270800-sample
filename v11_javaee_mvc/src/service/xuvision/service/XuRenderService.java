package xuvision.service; // Service 层：徐某把“业务动作”放在这里，Controller 只做 HTTP 翻译

import java.awt.Rectangle; // 人脸框转 JSON
import java.io.IOException; // 解码/编码失败向上抛
import java.util.ArrayList; // 直方图转列表
import java.util.LinkedHashMap; // JSON 字段顺序稳定
import java.util.List; // 列表接口
import java.util.Map; // JSON 对象

import xuvision.dto.XuRenderDto; // 渲染结果 DTO
import xuvision.model.XuBitmap; // 位图容器
import xuvision.model.XuEngine; // 渲染管线
import xuvision.model.XuImageOps; // 直方图
import xuvision.model.XuParams; // 参数表
import xuvision.model.XuSessionStore; // 会话仓库

/**
 * XuRenderService —— 预览与渲染的业务服务（作者：徐某）。
 * 与 v10 把渲染逻辑塞进 Servlet 的写法不同，v11 把“取图 → 解码 → 跑管线 →
 * 统计直方图”整段搬到 Service 层；Controller 只负责读请求、调本类、写响应。
 * 这样同一套渲染逻辑既服务 /api/preview，也服务 /api/process 与自检。
 */
public final class XuRenderService { // 无状态工具服务

    /**
     * 版本号：健康检查与 JSON 响应引用。
     */
    public static final String VERSION = "v11_javaee_mvc"; // 与目录同名

    /**
     * 私有构造：Service 只提供静态方法，避免无意义的实例。
     */
    private XuRenderService() {
    } // 工具类

    /**
     * 把请求里的 JSON 参数与联系上下文合并成最终参数表。
     * 水印图片路径允许传 16 位上传 id，本方法负责换成真实文件路径。
     */
    public static XuParams paramsForRender(XuSessionStore store, Map<String, Object> patch) { // 渲染前润色
        XuParams p = store.params(); // 服务端当前参数为底
        if (patch != null) { // 请求里有补丁
            p.fromJson(patch); // 覆盖缺省字段，其余保持
        } // 结束
        if (p.wmImagePath != null && p.wmImagePath.matches("[a-fA-F0-9]{16}")) { // 看起来是上传 id
            XuSessionStore.Upload u = store.find(p.wmImagePath); // 查会话记录
            if (u != null) { // 找到了
                p.wmImagePath = u.path; // 换成真实路径
            } // 结束
        } // 结束
        return p; // 返回可渲染参数
    } // 结束

    /**
     * 渲染预览：按长边取缓存位图，跑完整管线，返回 DTO。
     */
    public static XuRenderDto renderPreview(XuSessionStore store, String id, int edge, Map<String, Object> patch) throws IOException { // 调参热路径
        XuSessionStore.Upload rec = store.find(id); // 校验上传记录
        if (rec == null) { // 没有记录
            throw new IOException("图片不存在或已被清理"); // 交给 Controller 转 404
        } // 结束
        XuParams p = paramsForRender(store, patch); // 合并参数
        long t0 = System.currentTimeMillis(); // 计时开始
        XuBitmap work = store.previewBitmap(id, edge); // 缓存预览位图
        XuEngine.RenderResult result; // 管线结果
        synchronized (store) { // 同一会话串行，保护缓存位图
            result = XuEngine.renderPipeline(work, p); // 跑完整算法链
        } // 结束
        long elapsed = System.currentTimeMillis() - t0; // 耗时
        XuImageOps.Histogram hist = XuImageOps.histogram(result.image); // 直方图
        return new XuRenderDto(result.image, elapsed, rec.w, rec.h, hist, result.face, store.previewEdge()); // 返回 DTO
    } // 结束

    /**
     * 渲染全尺寸原图：导出与自动白平衡共用。
     */
    public static XuRenderDto renderSource(XuSessionStore store, String id, Map<String, Object> patch) throws IOException { // 原图渲染
        XuSessionStore.Upload rec = store.find(id); // 校验
        if (rec == null) { // 没有
            throw new IOException("图片不存在或已被清理"); // 抛出
        } // 结束
        XuParams p = paramsForRender(store, patch); // 合并
        long t0 = System.currentTimeMillis(); // 计时
        XuBitmap source = store.loadSource(id); // 全尺寸解码
        XuEngine.RenderResult result; // 结果
        synchronized (store) { // 串行保护
            result = XuEngine.renderPipeline(source, p); // 完整管线
        } // 结束
        long elapsed = System.currentTimeMillis() - t0; // 耗时
        XuImageOps.Histogram hist = XuImageOps.histogram(result.image); // 直方图
        return new XuRenderDto(result.image, elapsed, rec.w, rec.h, hist, result.face, 0); // 预览长边 0 表示全尺寸
    } // 结束

    /**
     * 渲染结果转 JSON：/api/preview?format=json 与 /api/process 使用。
     */
    public static Map<String, Object> toJson(XuRenderDto dto) throws IOException { // JSON 视图
        Map<String, Object> o = new LinkedHashMap<>(); // 有序对象
        o.put("ok", true); // 成功
        o.put("image", "data:image/jpeg;base64," + java.util.Base64.getEncoder().encodeToString(jpeg(dto, 90))); // 内联 JPEG
        o.put("w", dto.getImage().width); // 结果宽
        o.put("h", dto.getImage().height); // 结果高
        o.put("sourceW", dto.getSourceW()); // 原宽
        o.put("sourceH", dto.getSourceH()); // 原高
        o.put("elapsed", dto.getElapsed()); // 耗时
        o.put("histogram", histogramJson(dto.getHistogram())); // 直方图
        o.put("faceRect", faceJson(dto.getFace())); // 人脸框
        o.put("previewMaxEdge", dto.getPreviewMaxEdge()); // 预览长边
        return o; // 返回
    } // 结束

    /**
     * 把渲染结果编码成 JPEG 字节。
     */
    public static byte[] jpeg(XuRenderDto dto, int quality) throws IOException { // 编码
        return XuSessionStore.encodeJpeg(dto.getImage(), quality); // 复用仓库的 JPEG 编码器
    } // 结束

    /**
     * 直方图转 JSON。
     */
    public static Map<String, Object> histogramJson(XuImageOps.Histogram h) { // 四通道
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("r", intList(h.red)); // 红
        o.put("g", intList(h.green)); // 绿
        o.put("b", intList(h.blue)); // 蓝
        o.put("l", intList(h.luma)); // 亮度
        o.put("max", h.maxCount); // 最大值
        return o; // 返回
    } // 结束

    /**
     * int[] 转 List<Object>，手写 JSON 只认 List。
     */
    private static List<Object> intList(int[] values) { // 直方图专用
        List<Object> list = new ArrayList<>(values.length); // 结果
        for (int v : values) { // 逐桶
            list.add(v); // 加入
        } // 结束
        return list; // 返回
    } // 结束

    /**
     * 人脸框转 JSON，空则返回 null。
     */
    public static Map<String, Object> faceJson(Rectangle face) { // 可能为空
        if (face == null) { // 没有人脸
            return null; // JSON null
        } // 结束
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("x", face.x); // 左上 x
        o.put("y", face.y); // 左上 y
        o.put("w", face.width); // 宽
        o.put("h", face.height); // 高
        return o; // 返回
    } // 结束
} // 结束
