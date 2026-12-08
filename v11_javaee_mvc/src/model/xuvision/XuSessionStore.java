package xuvision.model; // 徐某把会话仓库放在 xuvision 模型层，和参数表、引擎做邻居，MVC 的 M 就此落座

import java.awt.image.BufferedImage; // 缩略图要用 Java 位图容器做 JPEG 编码
import java.io.ByteArrayOutputStream; // 预览图先在内存里编码，省得反复落盘
import java.io.File; // 文件与目录操作
import java.io.IOException; // 读写失败要明确抛出
import java.nio.charset.StandardCharsets; // 预设 JSON 一律 UTF-8
import java.nio.file.Files; // JDK 自带文件工具，零第三方依赖
import java.nio.file.Path; // 路径抽象
import java.nio.file.Paths; // 路径工厂
import java.nio.file.StandardCopyOption; // 覆盖式复制
import java.util.ArrayList; // 最近文件、上传列表都用列表
import java.util.Base64; // 预览图转 data URL
import java.util.Iterator; // 遍历 ImageIO 编码器
import java.util.LinkedHashMap; // JSON 字段顺序要稳定，徐某用它
import java.util.List; // 对外返回列表接口
import java.util.Map; // JSON 对象统一用 Map
import java.util.UUID; // 会话与上传 id 的随机来源
import java.util.concurrent.ConcurrentHashMap; // 多浏览器会话并存，必须线程安全
import javax.imageio.IIOImage; // JPEG 写出容器
import javax.imageio.ImageIO; // 通用图片编解码
import javax.imageio.ImageWriteParam; // JPEG 质量参数
import javax.imageio.ImageWriter; // 编码器
import javax.imageio.stream.ImageOutputStream; // 输出流包装

/**
 * XuSessionStore —— 一个浏览器会话的全部运行态（作者：徐某）。
 * 徐某把它写成纯模型类：不 import 任何 javax.servlet，Servlet 只负责把
 * sessionId 递进来。这里管四件事：上传图片与缓存、当前参数、用户预设、
 * 最近文件与界面设置；所有目录都在 Tomcat 的 work/base 目录下，绝不写系统目录。
 */
public final class XuSessionStore { // 纯模型，静态工厂管理全部实例

    /**
     * 会话表：key 是 HttpSession id。
     */
    private static final Map<String, XuSessionStore> STORES = new ConcurrentHashMap<>(); // 线程安全
    /**
     * 单张上传上限 64MB，和 PHP 版保持一致。
     */
    private static final long MAX_UPLOAD = 64L * 1024L * 1024L; // 防内存被巨图拖垮
    /**
     * 允许的扩展名，RAW 也收，由 XuBitmap/XuRaw 兜底。
     */
    private static final String[] ALLOWED = {"jpg", "jpeg", "png", "bmp", "gif", "tif", "tiff", "ico", "webp", // 常规格式
            "arw", "nef", "dng", "cr2", "cr3", "raf", "orf", "rw2", "pef"}; // RAW 家族
    /**
     * 会话 id。
     */
    private final String sessionId; // 目录隔离依据
    /**
     * 会话根目录。
     */
    private final Path root; // .../sessions/<id>
    /**
     * 上传目录。
     */
    private final Path uploadDir; // root/uploads
    /**
     * 导出目录。
     */
    private final Path exportDir; // root/exports
    /**
     * 预设目录。
     */
    private final Path presetDir; // root/presets
    /**
     * 上传记录。
     */
    private final Map<String, Upload> uploads = new LinkedHashMap<>(); // 保持加入顺序
    /**
     * 预览缓存：key = id@长边。
     */
    private final Map<String, XuBitmap> previews = new ConcurrentHashMap<>(); // 调参不重复解码
    /**
     * 最近文件 id 列表。
     */
    private final List<String> recent = new ArrayList<>(); // 最多 12 条
    /**
     * 当前参数（服务端镜像）。
     */
    private XuParams params = new XuParams(); // 前端仍是主编辑者
    /**
     * 主题 id。
     */
    private String theme = "glass-dark"; // 默认午夜深玻璃
    /**
     * 预览长边。
     */
    private int previewEdge = 1100; // 与 PHP 版默认一致
    /**
     * 撤销层数（前端读取）。
     */
    private int undoDepth = 100; // 1..500
    /**
     * 导出目录名（最近一次）。
     */
    private String lastExport = ""; // 状态栏用

    /**
     * 私有构造：目录在这里一次建好。
     */
    private XuSessionStore(String sessionId) { // 只在 get 里调用
        this.sessionId = sessionId; // 记住 id
        Path base = baseDir(); // 公共根
        this.root = base.resolve("sessions").resolve(safeId(sessionId)); // 会话隔离
        this.uploadDir = root.resolve("uploads"); // 上传子目录
        this.exportDir = root.resolve("exports"); // 导出子目录
        this.presetDir = root.resolve("presets"); // 预设子目录
        try { // 建目录可能失败
            Files.createDirectories(uploadDir); // 上传
            Files.createDirectories(exportDir); // 导出
            Files.createDirectories(presetDir); // 预设
        } catch (IOException ex) { // 失败只记录
            XuLog.error("无法创建会话目录：" + root, ex); // 徐某至少让它留痕
        } // 结束
    } // 结束

    /**
     * 运行时公共根目录：优先 catalina.base，其次临时目录。
     */
    public static Path baseDir() { // 绝不写系统目录
        String base = System.getProperty("catalina.base"); // Tomcat 实例目录
        if (base == null || base.isEmpty()) { // 非 Tomcat 环境
            base = System.getProperty("java.io.tmpdir", "."); // 临时目录兜底
        } // 结束
        return Paths.get(base, "XuVisionStudioJavaEE"); // 统一子目录
    } // 结束

    /**
     * 取或创建会话仓库。
     */
    public static XuSessionStore get(String sessionId) { // 静态入口
        String key = (sessionId == null || sessionId.isEmpty()) ? "anonymous" : sessionId; // 防空
        return STORES.computeIfAbsent(key, XuSessionStore::new); // 原子创建
    } // 结束

    /**
     * 清洗会话 id，防止路径穿越。
     */
    private static String safeId(String id) { // 只留字母数字
        StringBuilder sb = new StringBuilder(); // 结果
        for (char ch : id.toCharArray()) { // 逐字符
            if (Character.isLetterOrDigit(ch) || ch == '-' || ch == '_') { // 合法
                sb.append(ch); // 保留
            } // 结束
        } // 结束
        if (sb.length() == 0) { // 全非法
            sb.append("anonymous"); // 兜底
        } // 结束
        return sb.length() > 64 ? sb.substring(0, 64) : sb.toString(); // 限长
    } // 结束

    /**
     * 把 XuBitmap 编成 JPEG 字节。
     */
    public static byte[] encodeJpeg(XuBitmap bitmap, int quality) throws IOException { // 统一编码器
        BufferedImage img = bitmap.toOpaqueImage(); // JPEG 不要透明通道
        ByteArrayOutputStream bos = new ByteArrayOutputStream(); // 内存缓冲
        Iterator<ImageWriter> it = ImageIO.getImageWritersByFormatName("jpeg"); // 找编码器
        if (!it.hasNext()) { // 理论上不会
            throw new IOException("JDK 未提供 JPEG 编码器"); // 报错
        } // 结束
        ImageWriter writer = it.next(); // 取一个
        try (ImageOutputStream ios = ImageIO.createImageOutputStream(bos)) { // 输出流
            ImageWriteParam param = writer.getDefaultWriteParam(); // 参数
            if (param.canWriteCompressed()) { // 支持质量
                param.setCompressionMode(ImageWriteParam.MODE_EXPLICIT); // 手动
                param.setCompressionQuality(clampInt(quality, 1, 100) / 100.0f); // 0.01..1
            } // 结束
            writer.setOutput(ios); // 绑定
            writer.write(null, new IIOImage(img, null, null), param); // 写图
        } finally { // 收尾
            writer.dispose(); // 释放
        } // 结束
        return bos.toByteArray(); // 返回
    } // 结束

    /**
     * 内部：预设转 JSON。
     */
    private static Map<String, Object> presetJson(String name, boolean builtin, XuParams p, String kind) { // 结构统一
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("name", name); // 名称
        o.put("builtin", builtin); // 是否内置
        o.put("author", "徐某"); // 署名
        o.put("kind", kind); // 中文标签
        o.put("params", p.toJson()); // 参数
        return o; // 返回
    } // 结束

    /**
     * 内部：Map 强制转型。
     */
    @SuppressWarnings("unchecked") // 只在确认是 Map 后调用
    private static Map<String, Object> castMap(Object o) {
        return (Map<String, Object>) o;
    } // 转型

    /**
     * 内部：扩展名。
     */
    private static String extension(String name) { // 取 . 之后
        int dot = name.lastIndexOf('.'); // 点
        return dot >= 0 && dot < name.length() - 1 ? name.substring(dot + 1).toLowerCase() : ""; // 小写
    } // 结束

    /**
     * 内部：是否允许。
     */
    private static boolean isAllowed(String ext) { // 白名单
        for (String a : ALLOWED) { // 遍历
            if (a.equals(ext)) { // 命中
                return true; // 允许
            } // 结束
        } // 结束
        return false; // 拒绝
    } // 结束

    /**
     * 内部：格式显示名。
     */
    private static String formatName(String ext) { // 给信息面板
        if (ext.equals("jpg") || ext.equals("jpeg")) {
            return "JPEG";
        } // JPEG
        if (ext.equals("png")) {
            return "PNG";
        } // PNG
        if (ext.equals("bmp")) {
            return "BMP";
        } // BMP
        if (ext.equals("gif")) {
            return "GIF";
        } // GIF
        if (ext.equals("tif") || ext.equals("tiff")) {
            return "TIFF";
        } // TIFF
        if (ext.equals("ico")) {
            return "ICO";
        } // ICO
        if (ext.equals("webp")) {
            return "WEBP";
        } // WEBP
        return ext.toUpperCase(); // RAW 等
    } // 结束

    /**
     * 内部：安全文件名。
     */
    private static String safeName(String name) { // 预设文件
        String safe = name == null ? "preset" : name.trim(); // 去空格
        for (char ch : "\\/:*?\"<>|".toCharArray()) { // 非法字符
            safe = safe.replace(ch, '_'); // 替换
        } // 结束
        return safe.isEmpty() ? "preset" : safe; // 防空
    } // 结束

    /**
     * 内部：去扩展名。
     */
    private static String stripExt(String fileName) { // 文件名
        int dot = fileName.lastIndexOf('.'); // 点
        return dot > 0 ? fileName.substring(0, dot) : fileName; // 截断
    } // 结束

    /**
     * 内部：读整数。
     */
    private static int num(Object v, int def) { // 容错
        return v instanceof Number ? ((Number) v).intValue() : def; // 数字才认
    } // 结束

    /**
     * 内部：钳制。
     */
    private static int clampInt(int v, int lo, int hi) { // 上下界
        return v < lo ? lo : (v > hi ? hi : v); // 三目
    } // 结束

    /**
     * 会话 id。
     */
    public String id() {
        return sessionId;
    } // 只读

    /**
     * 导出目录。
     */
    public Path exportDirectory() {
        return exportDir;
    } // 批量导出用

    /**
     * 当前参数（克隆，防止外部直接改内部）。
     */
    public synchronized XuParams params() {
        return params.clone();
    } // 深拷贝

    /**
     * 更新当前参数：JSON 缺失字段保持原值。
     */
    public synchronized void updateParams(Map<String, Object> json) { // 前端同步
        if (json != null) { // 有内容才改
            params.fromJson(json); // 复用参数表反序列化
        } // 结束
    } // 结束

    /**
     * 主题。
     */
    public synchronized String theme() {
        return theme;
    } // 读取

    /**
     * 预览长边。
     */
    public synchronized int previewEdge() {
        return previewEdge;
    } // 读取

    /**
     * 撤销层数。
     */
    public synchronized int undoDepth() {
        return undoDepth;
    } // 读取

    /**
     * 最近一次导出说明。
     */
    public synchronized String lastExport() {
        return lastExport;
    } // 读取

    /**
     * 应用设置（theme/previewEdge/undoDepth）。
     */
    public synchronized void applySettings(Map<String, Object> s) { // /api/state POST
        if (s == null) { // 空对象
            return; // 不改
        } // 结束
        Object t = s.get("theme"); // 主题
        if (t instanceof String) { // 合法
            theme = (String) t; // 记录
        } // 结束
        previewEdge = clampInt(num(s.get("previewEdge"), previewEdge), 320, 3200); // 预览长边
        undoDepth = clampInt(num(s.get("undoDepth"), undoDepth), 10, 500); // 撤销层数
    } // 结束

    /**
     * 设置最近一次导出说明。
     */
    public synchronized void setLastExport(String text) {
        lastExport = text == null ? "" : text;
    } // 状态栏

    /**
     * 上传：写盘、解码、生成缩略图与原图预览。
     */
    public synchronized Upload addUpload(byte[] data, String originalName) throws IOException { // 上传核心
        String name = originalName == null ? "upload" : originalName.replace('\\', '/'); // 规范化
        int slash = name.lastIndexOf('/'); // 目录部分
        if (slash >= 0) { // 有目录
            name = name.substring(slash + 1); // 只留文件名
        } // 结束
        if (data == null || data.length == 0) { // 空文件
            throw new IOException("空文件"); // 拒绝
        } // 结束
        if (data.length > MAX_UPLOAD) { // 太大
            throw new IOException("文件超过 64MB"); // 拒绝
        } // 结束
        String ext = extension(name); // 扩展名
        if (!isAllowed(ext)) { // 不支持
            throw new IOException("不支持的格式：" + ext); // 拒绝
        } // 结束
        String id = UUID.randomUUID().toString().replace("-", "").substring(0, 16); // 16 位 id
        Path target = uploadDir.resolve(id + "." + ext); // 目标路径
        Files.write(target, data); // 写盘
        XuBitmap decoded; // 解码结果
        try { // 常规解码 + RAW 兜底
            decoded = XuBitmap.fromFile(target.toString()); // 复用引擎入口
        } catch (Exception ex) { // 解码失败
            Files.deleteIfExists(target); // 删掉残件
            throw new IOException("无法解码图片：" + name + "（" + ex.getMessage() + "）"); // 报错
        } // 结束
        Upload rec = new Upload(); // 新记录
        rec.id = id; // id
        rec.name = name; // 原名
        rec.ext = ext; // 扩展名
        rec.path = target.toString(); // 路径
        rec.w = decoded.width; // 宽
        rec.h = decoded.height; // 高
        rec.size = Files.size(target); // 字节数
        rec.format = formatName(ext); // 格式名
        uploads.put(id, rec); // 入表
        recent.remove(id); // 去重
        recent.add(0, id); // 头插
        while (recent.size() > 12) { // 限长
            recent.remove(recent.size() - 1); // 丢掉最旧
        } // 结束
        previews.clear(); // 新上传让旧缓存失效（尺寸键不会冲突，但徐某求干净）
        return rec; // 返回
    } // 结束

    /**
     * 按 id 查找上传记录。
     */
    public synchronized Upload find(String id) { // 供各接口校验
        if (id == null) { // 空 id
            return null; // 没有
        } // 结束
        return uploads.get(id); // 直接查表
    } // 结束

    /**
     * 全部上传记录。
     */
    public synchronized List<Upload> allUploads() { // 状态接口用
        return new ArrayList<>(uploads.values()); // 快照
    } // 结束

    /**
     * 最近文件记录。
     */
    public synchronized List<Upload> recentUploads() { // 导入页用
        List<Upload> list = new ArrayList<>(); // 结果
        for (String id : recent) { // 按最近顺序
            Upload rec = uploads.get(id); // 查记录
            if (rec != null) { // 还在
                list.add(rec); // 加入
            } // 结束
        } // 结束
        return list; // 返回
    } // 结束

    /**
     * 读取原图（全尺寸）。
     */
    public XuBitmap loadSource(String id) throws IOException { // 导出与自动白平衡
        Upload rec = find(id); // 查记录
        if (rec == null) { // 没有
            throw new IOException("图片不存在或已被清理"); // 报错
        } // 结束
        return XuBitmap.fromFile(rec.path); // 每次重新解码，不占常驻内存
    } // 结束

    /**
     * 取预览尺寸位图，带缓存。
     */
    public synchronized XuBitmap previewBitmap(String id, int maxEdge) throws IOException { // 调参热路径
        Upload rec = find(id); // 查记录
        if (rec == null) { // 没有
            throw new IOException("图片不存在或已被清理"); // 报错
        } // 结束
        int edge = clampInt(maxEdge, 320, 3200); // 合理范围
        String key = id + "@" + edge; // 缓存键
        XuBitmap cached = previews.get(key); // 命中
        if (cached != null) { // 有缓存
            return cached; // 直接用
        } // 结束
        XuBitmap full = XuBitmap.fromFile(rec.path); // 解码
        int longEdge = Math.max(full.width, full.height); // 长边
        XuBitmap work = longEdge <= edge ? full : full.fitPreview(edge); // 按长边缩小
        previews.put(key, work); // 记住
        if (previews.size() > 24) { // 防内存膨胀
            Iterator<String> it = previews.keySet().iterator(); // 迭代
            while (it.hasNext()) { // 至少留 16 个
                if (previews.size() <= 16) { // 够少
                    break; // 停
                } // 结束
                String k = it.next(); // 取一个
                if (!k.equals(key)) { // 不删当前
                    it.remove(); // 删
                } // 结束
            } // 结束
        } // 结束
        return work; // 返回
    } // 结束

    /**
     * 原始预览 JPEG（未处理），用于查看器对比左半与最近文件。
     */
    public byte[] rawPreviewJpeg(String id, int maxEdge, int quality) throws IOException { // 原图预览
        XuBitmap image = previewBitmap(id, maxEdge); // 预览位图
        return encodeJpeg(image, quality); // 编码
    } // 结束

    /**
     * 缩略图 data URL。
     */
    public String thumbDataUrl(String id) throws IOException { // 胶片条
        byte[] jpg = rawPreviewJpeg(id, 280, 78); // 280 长边
        return "data:image/jpeg;base64," + Base64.getEncoder().encodeToString(jpg); // 拼前缀
    } // 结束

    /**
     * 原图预览 data URL。
     */
    public String previewDataUrl(String id, int maxEdge, int quality) throws IOException { // 查看器底图
        byte[] jpg = rawPreviewJpeg(id, maxEdge, quality); // 编码
        return "data:image/jpeg;base64," + Base64.getEncoder().encodeToString(jpg); // 拼接
    } // 结束

    /**
     * 全部预设（内置 + 用户），转 JSON 结构。
     */
    public synchronized List<Map<String, Object>> listPresets() { // 预设页
        List<Map<String, Object>> list = new ArrayList<>(); // 结果
        for (XuPresets.Preset p : XuPresets.builtinPresets()) { // 内置先来
            list.add(presetJson(p.name, true, p.params, "内置")); // 加入
        } // 结束
        File[] files = presetDir.toFile().listFiles((dir, n) -> n.toLowerCase().endsWith(".json")); // 用户文件
        if (files != null) { // 目录可读
            for (File file : files) { // 逐个
                try { // 坏文件不能拖垮整页
                    Object node = XuJson.parse(new String(Files.readAllBytes(file.toPath()), StandardCharsets.UTF_8)); // 解析
                    if (!(node instanceof Map)) { // 非对象
                        continue; // 跳过
                    } // 结束
                    @SuppressWarnings("unchecked") // 徐某确认形状
                    Map<String, Object> o = (Map<String, Object>) node; // 转型
                    String name = o.get("name") instanceof String ? (String) o.get("name") : stripExt(file.getName()); // 名称
                    XuParams p = new XuParams(); // 默认参数
                    if (o.get("params") instanceof Map) { // 有参数
                        @SuppressWarnings("unchecked") // 转型
                        Map<String, Object> po = (Map<String, Object>) o.get("params"); // 参数对象
                        p.fromJson(po); // 读入
                    } // 结束
                    list.add(presetJson(name, false, p, "用户")); // 加入
                } catch (Exception ex) { // 忽略坏文件
                    XuLog.warn("忽略损坏预设：" + file.getName()); // 留痕
                } // 结束
            } // 结束
        } // 结束
        return list; // 返回
    } // 结束

    /**
     * 保存用户预设（同名覆盖）。
     */
    public synchronized boolean savePreset(String name, Map<String, Object> paramsJson, String[] message) { // 保存
        message[0] = ""; // 默认消息
        String clean = name == null ? "" : name.trim(); // 去空格
        if (clean.isEmpty()) { // 空名
            message[0] = "预设名称不能为空"; // 提示
            return false; // 失败
        } // 结束
        for (XuPresets.Preset b : XuPresets.builtinPresets()) { // 内置保护
            if (b.name.equals(clean)) { // 同名
                message[0] = "内置预设不可覆盖"; // 提示
                return false; // 失败
            } // 结束
        } // 结束
        XuParams p = new XuParams(); // 默认参数
        if (paramsJson != null) { // 有内容
            p.fromJson(paramsJson); // 读入
        } // 结束
        Map<String, Object> rootObj = new LinkedHashMap<>(); // 根对象
        rootObj.put("name", clean); // 名称
        rootObj.put("author", "徐某"); // 署名
        rootObj.put("version", 1); // 版本
        rootObj.put("params", p.toJson()); // 参数快照
        try { // 写文件
            Files.write(presetDir.resolve(safeName(clean) + ".json"), XuJson.write(rootObj, true).getBytes(StandardCharsets.UTF_8)); // 覆盖写
            message[0] = "已保存预设：" + clean; // 成功消息
            return true; // 成功
        } catch (IOException ex) { // 失败
            message[0] = "保存失败：" + ex.getMessage(); // 消息
            return false; // 失败
        } // 结束
    } // 结束

    /**
     * 删除用户预设。
     */
    public synchronized boolean deletePreset(String name, String[] message) { // 删除
        message[0] = ""; // 默认
        for (XuPresets.Preset b : XuPresets.builtinPresets()) { // 内置不可删
            if (b.name.equals(name)) { // 同名
                message[0] = "内置预设不可删除"; // 提示
                return false; // 失败
            } // 结束
        } // 结束
        try { // 删除文件
            boolean ok = Files.deleteIfExists(presetDir.resolve(safeName(name) + ".json")); // 执行
            message[0] = ok ? "已删除预设：" + name : "找不到该预设"; // 消息
            return ok; // 结果
        } catch (IOException ex) { // 失败
            message[0] = "删除失败：" + ex.getMessage(); // 消息
            return false; // 失败
        } // 结束
    } // 结束

    /**
     * 导入预设 JSON（对象 / 数组 / {presets:[...]} 三种形状）。
     */
    public synchronized int importPresets(String json, String[] message) { // 导入
        message[0] = ""; // 默认
        int count = 0; // 成功数
        try { // 解析整体
            Object rootNode = XuJson.parse(json); // 解析
            List<Object> items = new ArrayList<>(); // 统一成列表
            if (rootNode instanceof List) { // 数组
                items.addAll((List<?>) rootNode); // 直接收
            } else if (rootNode instanceof Map) { // 对象
                @SuppressWarnings("unchecked") // 转型
                Map<String, Object> o = (Map<String, Object>) rootNode; // 对象
                if (o.get("presets") instanceof List) { // 预设包
                    items.addAll((List<?>) o.get("presets")); // 展开
                } else { // 单个预设
                    items.add(o); // 当成一个
                } // 结束
            } // 结束
            for (Object item : items) { // 逐个导入
                if (!(item instanceof Map)) { // 非对象
                    continue; // 跳过
                } // 结束
                @SuppressWarnings("unchecked") // 转型
                Map<String, Object> o = (Map<String, Object>) item; // 单个
                String name = o.get("name") instanceof String ? (String) o.get("name") : ("导入预设" + (count + 1)); // 名称
                Map<String, Object> pj = o.get("params") instanceof Map ? castMap(o.get("params")) : o; // 参数
                String[] msg = new String[1]; // 消息占位
                if (savePreset(name, pj, msg)) { // 保存
                    count++; // 计数
                } // 结束
            } // 结束
            message[0] = "已导入 " + count + " 个预设"; // 汇总
        } catch (Exception ex) { // 解析失败
            message[0] = "导入失败：" + ex.getMessage(); // 消息
        } // 结束
        return count; // 返回数量
    } // 结束

    /**
     * 导出全部用户预设为 JSON 文本。
     */
    public synchronized String exportPresetsJson() { // 导出
        List<Object> arr = new ArrayList<>(); // 数组
        for (Map<String, Object> p : listPresets()) { // 全部
            boolean builtin = Boolean.TRUE.equals(p.get("builtin")); // 是否内置
            if (builtin) { // 内置也带上
                arr.add(p); // 加入
            } else { // 用户
                arr.add(p); // 加入
            } // 结束
        } // 结束
        Map<String, Object> rootObj = new LinkedHashMap<>(); // 根
        rootObj.put("author", "徐某"); // 署名
        rootObj.put("app", "XuVision Studio JavaEE"); // 应用名
        rootObj.put("presets", arr); // 列表
        return XuJson.write(rootObj, true); // 序列化
    } // 结束

    /**
     * 按名称找预设参数；找不到返回 null。
     */
    public synchronized XuParams presetByName(String name) { // 批量套预设
        for (Map<String, Object> p : listPresets()) { // 遍历
            if (name != null && name.equals(p.get("name"))) { // 命中
                XuParams out = new XuParams(); // 新参数
                @SuppressWarnings("unchecked") // 转型
                Map<String, Object> pj = (Map<String, Object>) p.get("params"); // 参数
                out.fromJson(pj); // 读入
                return out; // 返回
            } // 结束
        } // 结束
        return null; // 未找到
    } // 结束

    /**
     * 一条上传记录：原图路径与元信息。
     */
    public static class Upload { // 上传档案
        /**
         * 16 位十六进制 id。
         */
        public String id = ""; // 前端只靠它引用图片
        /**
         * 原始文件名。
         */
        public String name = ""; // 用于显示与文件名模板
        /**
         * 小写扩展名。
         */
        public String ext = ""; // 判断格式与内容类型
        /**
         * 落盘路径。
         */
        public String path = ""; // 只在本机会话目录内
        /**
         * 宽。
         */
        public int w = 0; // 原图像素宽
        /**
         * 高。
         */
        public int h = 0; // 原图像素高
        /**
         * 字节数。
         */
        public long size = 0; // 信息面板显示
        /**
         * 格式名。
         */
        public String format = ""; // JPEG/PNG/TIFF…
    } // 结束
} // 结束
