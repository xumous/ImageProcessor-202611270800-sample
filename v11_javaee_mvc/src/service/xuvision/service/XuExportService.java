package xuvision.service; // Service 层：导出、LUT 烘焙、批量都与 HTTP 无关，徐某把它们收在这里

import java.io.ByteArrayOutputStream; // ZIP 先写内存
import java.io.IOException; // IO 异常向上抛
import java.nio.charset.StandardCharsets; // ZIP 文件名 UTF-8
import java.nio.file.Files; // 临时文件读写
import java.nio.file.Path; // 路径
import java.util.ArrayList; // 批量结果列表
import java.util.LinkedHashMap; // 有序 JSON
import java.util.List; // 列表接口
import java.util.Map; // JSON 对象
import java.util.concurrent.Callable; // 批量任务
import java.util.concurrent.ExecutorService; // 监听器提供的线程池
import java.util.concurrent.Future; // 任务结果
import java.util.zip.ZipEntry; // ZIP 条目
import java.util.zip.ZipOutputStream; // ZIP 输出

import xuvision.dto.XuExportDto; // 导出 DTO
import xuvision.model.XuBitmap; // 位图
import xuvision.model.XuEngine; // 管线与 TIFF/LUT
import xuvision.model.XuParams; // 参数表
import xuvision.model.XuSessionStore; // 会话仓库

/**
 * XuExportService —— 导出业务服务（作者：徐某）。
 * 支持 JPG/PNG/BMP/TIFF(8/16 位)/ICO 与 33³ .cube；可选把图片与 LUT 打包 ZIP；
 * 批量导出逐张渲染、逐张记录耗时与字节数，并把成品留在会话 exports 目录。
 * 所有临时文件都在系统临时目录，用完即删，绝不写系统目录。
 */
public final class XuExportService { // 无状态服务

    /**
     * 私有构造：只提供静态方法。
     */
    private XuExportService() {
    } // 工具类

    /**
     * 单张导出：返回可直接写响应体的 DTO。
     */
    public static XuExportDto exportImage(XuSessionStore store, String id, Map<String, Object> patch, String format, int quality, boolean bit16, boolean withLut, int index) throws IOException { // 单张
        XuSessionStore.Upload rec = store.find(id); // 校验
        if (rec == null) { // 没找到
            throw new IOException("图片不存在"); // 交给 Controller 转 404
        } // 结束
        XuParams p = XuRenderService.paramsForRender(store, patch); // 合并参数
        String fmt = format == null ? p.exportFormat : format.toLowerCase(); // 请求格式优先
        String name = XuEngine.buildExportFileName(p.exportFileNamePattern, rec.name, p, index); // 模板名
        if (fmt.equals("cube")) { // 只导出 LUT
            byte[] cube = cube(p); // 烘焙
            store.setLastExport(name + ".cube · " + cube.length + " B"); // 记录
            return new XuExportDto(cube, name + ".cube", "text/plain;charset=UTF-8", false); // 返回
        } // 结束
        XuRenderDtoHolder holder = render(store, id, p); // 渲染全图
        String ext = normalizeExt(fmt); // 规范扩展
        byte[] imageBytes = encode(holder.image, ext, quality, bit16); // 编码
        if (imageBytes == null || imageBytes.length == 0) { // 编码失败
            throw new IOException("编码失败：" + fmt); // 抛出
        } // 结束
        if (withLut) { // 图片 + LUT
            byte[] cube = cube(p); // 烘焙 LUT
            byte[] zipped = zip(new String[]{name + "." + ext, name + ".cube"}, new byte[][]{imageBytes, cube}); // 打包
            store.setLastExport(name + "_lut.zip · " + zipped.length + " B"); // 记录
            return new XuExportDto(zipped, name + "_lut.zip", "application/zip", true); // 返回 ZIP
        } // 结束
        store.setLastExport(name + "." + ext + " · " + imageBytes.length + " B · " + holder.elapsed + " ms"); // 记录
        return new XuExportDto(imageBytes, name + "." + ext, mimeOf(ext), false); // 返回单图
    } // 结束

    /**
     * 只烘焙 LUT：/api/export format=cube 与 --lut-test 共用。
     */
    public static byte[] cube(XuParams p) throws IOException { // LUT 烘焙
        Path tmp = Files.createTempFile("xu_lut_", ".cube"); // 临时文件
        try { // 用完必删
            String[] error = new String[1]; // 错误占位
            if (!XuEngine.exportCubeLut(p, tmp.toString(), 33, error)) { // 烘焙
                throw new IOException("LUT 烘焙失败：" + error[0]); // 抛出
            } // 结束
            return Files.readAllBytes(tmp); // 读出
        } finally { // 收尾
            Files.deleteIfExists(tmp); // 删除
        } // 结束
    } // 结束

    /**
     * 内部：全尺寸渲染。
     */
    private static XuRenderDtoHolder render(XuSessionStore store, String id, XuParams p) throws IOException { // 渲染
        long t0 = System.currentTimeMillis(); // 计时
        XuBitmap source = store.loadSource(id); // 全图
        XuBitmap out; // 结果
        synchronized (store) { // 会话串行
            out = XuEngine.renderPipeline(source, p).image; // 跑管线
        } // 结束
        XuRenderDtoHolder holder = new XuRenderDtoHolder(); // 载体
        holder.image = out; // 图
        holder.elapsed = System.currentTimeMillis() - t0; // 耗时
        return holder; // 返回
    } // 结束

    /**
     * 编码导出图：16 位 TIFF 走手写，其余走 ImageIO。
     */
    public static byte[] encode(XuBitmap image, String ext, int quality, boolean bit16) throws IOException { // 编码
        Path tmp = Files.createTempFile("xu_exp_", "." + ext); // 临时文件
        try { // 用完必删
            if ((ext.equals("tif") || ext.equals("tiff")) && bit16) { // 16 位 TIFF
                XuEngine.saveTiff16(image, tmp.toString()); // 手写小端 TIFF
            } else { // 其它格式
                image.save(tmp.toString(), ext, quality); // 复用位图保存
            } // 结束
            return Files.readAllBytes(tmp); // 读出
        } finally { // 收尾
            Files.deleteIfExists(tmp); // 删除临时文件
        } // 结束
    } // 结束

    /**
     * 规范化扩展名。
     */
    public static String normalizeExt(String format) { // 映射
        String f = format == null ? "jpg" : format.toLowerCase(); // 小写
        if (f.equals("jpeg")) {
            return "jpg";
        } // JPEG
        if (f.equals("tiff")) {
            return "tif";
        } // TIFF
        return f; // 其它原样
    } // 结束

    /**
     * 扩展名到 MIME。
     */
    public static String mimeOf(String ext) { // 内容类型
        if (ext.equals("jpg")) {
            return "image/jpeg";
        } // JPEG
        if (ext.equals("png")) {
            return "image/png";
        } // PNG
        if (ext.equals("bmp")) {
            return "image/bmp";
        } // BMP
        if (ext.equals("tif")) {
            return "image/tiff";
        } // TIFF
        if (ext.equals("ico")) {
            return "image/x-icon";
        } // ICO
        if (ext.equals("gif")) {
            return "image/gif";
        } // GIF
        return "application/octet-stream"; // 其它
    } // 结束

    /**
     * 手写 ZIP（store 模式），零第三方依赖。
     */
    public static byte[] zip(String[] names, byte[][] datas) throws IOException { // 打包
        ByteArrayOutputStream bos = new ByteArrayOutputStream(); // 内存
        try (ZipOutputStream zos = new ZipOutputStream(bos, StandardCharsets.UTF_8)) { // ZIP 流
            for (int i = 0; i < names.length; i++) { // 逐文件
                ZipEntry entry = new ZipEntry(names[i]); // 条目
                entry.setTime(System.currentTimeMillis()); // 时间
                zos.putNextEntry(entry); // 打开
                zos.write(datas[i]); // 写入
                zos.closeEntry(); // 关闭
            } // 结束
        } // 结束
        return bos.toByteArray(); // 返回
    } // 结束

    /**
     * 批量导出：线程池提交逐张任务，渲染内部按会话串行，结果按输入顺序返回。
     * 任何单张失败只记录原因，不影响整批。
     */
    public static Map<String, Object> batch(XuSessionStore store, List<String> ids, XuParams base, String format, int quality, boolean bit16, String pattern, ExecutorService pool) throws Exception { // 批处理
        String ext = normalizeExt(format); // 扩展
        List<Map<String, Object>> results = new ArrayList<>(); // 结果
        List<byte[]> files = new ArrayList<>(); // ZIP 内容
        List<String> names = new ArrayList<>(); // ZIP 名
        List<Future<Map<String, Object>>> futures = new ArrayList<>(); // 任务句柄
        for (int i = 0; i < ids.size(); i++) { // 逐张提交
            final String id = ids.get(i); // 闭包变量
            final int index = i + 1; // 序号
            Callable<Map<String, Object>> task = () -> batchOne(store, id, base, ext, quality, bit16, pattern, index); // 单张任务
            futures.add(pool == null ? null : pool.submit(task)); // 线程池提交
        } // 结束
        for (int i = 0; i < ids.size(); i++) { // 按顺序收集
            String id = ids.get(i); // id
            Map<String, Object> item; // 单条结果
            Future<Map<String, Object>> future = futures.get(i); // 对应任务
            if (future != null) { // 有线程池
                item = future.get(); // 等待结果
            } else { // 没线程池
                item = batchOne(store, id, base, ext, quality, bit16, pattern, i + 1); // 直接跑
            } // 结束
            results.add(item); // 加入结果
            if (Boolean.TRUE.equals(item.get("ok"))) { // 成功
                XuSessionStore.Upload rec = store.find(id); // 找文件
                if (rec != null) { // 有记录
                    Path out = store.exportDirectory().resolve(String.valueOf(item.get("name"))); // 输出路径
                    if (Files.isRegularFile(out)) { // 确实写盘
                        files.add(Files.readAllBytes(out)); // ZIP 内容
                        names.add(String.valueOf(item.get("name"))); // ZIP 名
                    } // 结束
                } // 结束
            } // 结束
        } // 结束
        Map<String, Object> o = new LinkedHashMap<>(); // 总结果
        o.put("ok", true); // 成功
        o.put("results", results); // 明细
        o.put("exportDir", store.exportDirectory().toString()); // 目录
        o.put("count", files.size()); // 成功数
        store.setLastExport("批量完成 " + files.size() + " / " + ids.size()); // 记录
        if (!files.isEmpty()) { // 有成品
            o.put("zip", zip(names.toArray(new String[0]), files.toArray(new byte[0][]))); // 供 Controller 判断打包
        } // 结束
        return o; // 返回
    } // 结束

    /**
     * 批量中的单张：渲染、编码、写盘、返回明细。
     */
    private static Map<String, Object> batchOne(XuSessionStore store, String id, XuParams base, String ext, int quality, boolean bit16, String pattern, int index) { // 单张任务
        Map<String, Object> item = new LinkedHashMap<>(); // 明细
        XuSessionStore.Upload rec = store.find(id); // 记录
        if (rec == null) { // 丢了
            item.put("ok", false); // 失败
            item.put("error", "图片不存在"); // 原因
            return item; // 返回
        } // 结束
        try { // 单张失败不影响整批
            long t0 = System.currentTimeMillis(); // 计时
            XuParams p = base.clone(); // 独立参数
            p.exportFileNamePattern = pattern; // 模板
            XuBitmap src = store.loadSource(id); // 全图
            XuBitmap out; // 结果
            synchronized (store) { // 会话串行
                out = XuEngine.renderPipeline(src, p).image; // 渲染
            } // 结束
            byte[] bytes = encode(out, ext, quality, bit16); // 编码
            String name = XuEngine.buildExportFileName(pattern, rec.name, p, index) + "." + ext; // 文件名
            Path outPath = store.exportDirectory().resolve(name); // 输出路径
            Files.write(outPath, bytes); // 写盘
            item.put("ok", true); // 成功
            item.put("name", name); // 名
            item.put("size", bytes.length); // 字节
            item.put("ms", System.currentTimeMillis() - t0); // 耗时
            item.put("w", out.width); // 宽
            item.put("h", out.height); // 高
        } catch (Exception ex) { // 失败
            item.put("ok", false); // 失败
            item.put("name", rec.name); // 名
            item.put("error", ex.getMessage()); // 原因
        } // 结束
        return item; // 返回
    } // 结束

    /**
     * 内部小载体：避免把整张 DTO 暴露给本类外部。
     */
    private static final class XuRenderDtoHolder { // 只装两件事
        /**
         * 渲染图。
         */
        XuBitmap image; // 像素
        /**
         * 耗时。
         */
        long elapsed; // 毫秒
    } // 结束
} // 结束
