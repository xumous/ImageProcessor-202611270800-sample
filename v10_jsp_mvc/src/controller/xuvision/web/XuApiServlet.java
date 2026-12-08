package xuvision.web; // 徐某把控制器独立成 web 包，MVC 的 C 只做协议与调度，算法一概不碰

import java.io.ByteArrayOutputStream; // 导出字节先攒在内存里再回写
import java.io.File; // 临时文件与目录
import java.io.IOException; // IO 失败要转成 JSON 错误
import java.io.InputStream; // 上传与请求体入口
import java.io.OutputStream; // 二进制响应出口
import java.io.PrintWriter; // JSON 文本出口
import java.io.UnsupportedEncodingException; // 文件名编码
import java.net.URLEncoder; // Content-Disposition 的 UTF-8 文件名
import java.nio.charset.StandardCharsets; // 全链路 UTF-8
import java.nio.file.Files; // 临时文件读写
import java.nio.file.Path; // 路径
import java.util.ArrayList; // 列表
import java.util.Arrays; // 数组转列表，XuJson 只认 List
import java.util.Base64; // 预览 data URL
import java.util.LinkedHashMap; // 有序 JSON
import java.util.List; // 列表接口
import java.util.Map; // JSON 对象
import java.util.zip.ZipEntry; // ZIP 条目
import java.util.zip.ZipOutputStream; // 手写 ZIP 打包
import javax.servlet.ServletConfig; // Servlet 生命周期
import javax.servlet.ServletException; // 异常
import javax.servlet.http.HttpServlet; // 基类
import javax.servlet.http.HttpServletRequest; // 请求
import javax.servlet.http.HttpServletResponse; // 响应
import javax.servlet.http.HttpSession; // 会话
import javax.servlet.http.Part; // 上传分段

import xuvision.XuBitmap; // 位图容器
import xuvision.XuEngine; // 渲染流水线
import xuvision.XuFilm; // 胶片资料
import xuvision.XuImageOps; // 直方图与灰世界
import xuvision.XuJson; // 手写 JSON
import xuvision.XuLog; // 日志
import xuvision.XuParams; // 参数表
import xuvision.XuSessionStore; // 会话仓库
import xuvision.XuMath; // 数学工具

/**
 * XuApiServlet —— MVC 的 Controller（作者：徐某）。
 * 只做四件事：解析 HTTP、调用模型、拼 JSON/二进制、写日志。
 * 页面里的一行像素算法都不在这里，徐某把界线划得清清楚楚。
 * 端点：/api/upload、/api/preview、/api/export、/api/preset、/api/state、
 * /api/batch、/api/image、/api/meta、/api/demo、/api/autowb、/api/health。
 */
public class XuApiServlet extends HttpServlet { // 继承 HttpServlet

    /**
     * 版本号，前后端与自检都引用。
     */
    public static final String VERSION = "v10_jsp_mvc"; // 与目录同名
    /**
     * 序列号。
     */
    private static final long serialVersionUID = 1L; // 消除警告

    /**
     * 把流读干净。
     */
    private static byte[] readAll(InputStream in) throws IOException { // 小工具
        ByteArrayOutputStream bos = new ByteArrayOutputStream(); // 缓冲
        byte[] buf = new byte[16384]; // 16KB 块
        int n; // 读取数
        while ((n = in.read(buf)) > 0) { // 循环
            bos.write(buf, 0, n); // 写入
        } // 结束
        return bos.toByteArray(); // 返回
    } // 结束

    /**
     * 组装兼容中文的 Content-Disposition。
     */
    private static String contentDisposition(String fileName) { // 文件名
        String safe = fileName == null ? "download" : fileName.replace('"', '_'); // 去引号
        String ascii = safe.replaceAll("[^\\x20-\\x7E]", "_"); // ASCII 回退
        String encoded = ascii; // 默认
        try { // 编码
            encoded = URLEncoder.encode(safe, "UTF-8").replace("+", "%20"); // RFC 5987
        } catch (UnsupportedEncodingException ignored) { // 理论不会
            encoded = ascii; // 回退
        } // 结束
        return "attachment; filename=\"" + ascii + "\"; filename*=UTF-8''" + encoded; // 双保险
    } // 结束

    /**
     * 特效名表，索引就是 effectType。
     */
    private static List<Object> effects() { // 0..13
        return Arrays.asList("无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色", // 0..6
                "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"); // 7..13
    } // 结束

    /**
     * 水印位置名表。
     */
    private static List<Object> positions() { // 九宫格 + 平铺
        return Arrays.asList("左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下", "平铺"); // 0..9
    } // 结束

    /**
     * int[] 转 List<Integer>，XuJson 只认 List。
     */
    private static List<Object> intList(int[] values) { // 直方图专用
        List<Object> list = new ArrayList<>(values.length); // 结果
        for (int v : values) { // 逐桶
            list.add(v); // 加入
        } // 结束
        return list; // 返回
    } // 结束

    /**
     * 规范化扩展名。
     */
    private static String normalizeExt(String format) { // 映射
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
    private static String mimeOf(String ext) { // 内容类型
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
     * 手写 ZIP（store 模式）。
     */
    private static byte[] zip(String[] names, byte[][] datas) throws IOException { // 打包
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
     * 两位小数。
     */
    private static double round2(double v) {
        return Math.round(v * 100.0) / 100.0;
    } // 显示友好

    /**
     * 内部：Map 强制转型。
     */
    @SuppressWarnings("unchecked") // 只在确认后调用
    private static Map<String, Object> castMap(Object o) {
        return (Map<String, Object>) o;
    } // 转型

    /**
     * 内部：字符串取值。
     */
    private static String str(Object v, String def) { // 容错
        if (v instanceof String) { // 字符串
            return (String) v; // 返回
        } // 结束
        return def == null ? "" : def; // 默认
    } // 结束

    /**
     * 内部：整数取值（body 优先，其次 query，最后默认）。
     */
    private static int intVal(Object v, String query, int def) { // 容错
        if (v instanceof Number) { // 数字
            return ((Number) v).intValue(); // 返回
        } // 结束
        if (query != null) { // query 有
            try { // 解析
                return Integer.parseInt(query); // 返回
            } catch (NumberFormatException ignored) { // 非法
                return def; // 默认
            } // 结束
        } // 结束
        return def; // 默认
    } // 结束

    // ---------------- 端点实现 ----------------

    /**
     * 内部：布尔取值。
     */
    private static boolean bool(Object v) { // 容错
        if (v instanceof Boolean) { // 布尔
            return (Boolean) v; // 返回
        } // 结束
        if (v instanceof String) { // 字符串
            return "true".equalsIgnoreCase((String) v) || "1".equals(v); // 解析
        } // 结束
        return false; // 默认
    } // 结束

    /**
     * 内部：钳制。
     */
    private static int clampInt(int v, int lo, int hi) { // 上下界
        return v < lo ? lo : (v > hi ? hi : v); // 三目
    } // 结束

    /**
     * 初始化：只打一行日志。
     */
    @Override // 覆写父类方法
    public void init(ServletConfig config) throws ServletException { // 生命周期
        super.init(config); // 保留父类行为
        XuLog.info("XuApiServlet " + VERSION + " 已启动，数据目录：" + XuSessionStore.baseDir()); // 留痕
    } // 结束

    /**
     * GET 分发。
     */
    @Override // 覆写父类方法
    protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws IOException { // 查询类
        handle(req, resp, false); // 统一入口
    } // 结束

    /**
     * POST 分发。
     */
    @Override // 覆写父类方法
    protected void doPost(HttpServletRequest req, HttpServletResponse resp) throws IOException { // 写入类
        req.setCharacterEncoding("UTF-8"); // 表单字段 UTF-8
        handle(req, resp, true); // 统一入口
    } // 结束

    /**
     * 统一入口：所有异常都变成 JSON，绝不把 Java 堆栈甩给浏览器。
     */
    private void handle(HttpServletRequest req, HttpServletResponse resp, boolean post) throws IOException { // 调度
        String path = req.getPathInfo(); // /api/* 的 * 部分
        if (path == null || path.isEmpty()) { // 根
            path = "/"; // 归一
        } // 结束
        path = path.toLowerCase(); // 统一小写
        try { // 捕获全部异常
            switch (path) { // 按端点分派
                case "/health": // 健康检查
                    health(req, resp); // 处理
                    break; // 结束
                case "/meta": // 静态资料
                    meta(req, resp); // 处理
                    break; // 结束
                case "/state": // 会话状态
                    state(req, resp, post); // 处理
                    break; // 结束
                case "/upload": // 上传
                    if (!requirePost(post, resp)) {
                        break;
                    } // 只允许 POST
                    upload(req, resp); // 处理
                    break; // 结束
                case "/preview": // 预览（可 JSON 可 JPEG）
                    preview(req, resp, post); // 处理
                    break; // 结束
                case "/process": // 兼容旧前端命名
                    processJson(req, resp); // 直接 JSON
                    break; // 结束
                case "/export": // 导出
                    if (!requirePost(post, resp)) {
                        break;
                    } // 只允许 POST
                    export(req, resp); // 处理
                    break; // 结束
                case "/preset": // 预设
                    preset(req, resp, post); // 处理
                    break; // 结束
                case "/batch": // 批处理
                    if (!requirePost(post, resp)) {
                        break;
                    } // 只允许 POST
                    batch(req, resp); // 处理
                    break; // 结束
                case "/image": // 原图 JPEG
                    image(req, resp); // 处理
                    break; // 结束
                case "/demo": // 演示图
                    demo(req, resp); // 处理
                    break; // 结束
                case "/autowb": // 灰世界自动白平衡
                    if (!requirePost(post, resp)) {
                        break;
                    } // 只允许 POST
                    autoWb(req, resp); // 处理
                    break; // 结束
                default: // 未知端点
                    fail(resp, 404, "未知接口：" + path); // 404
                    break; // 结束
            } // 结束
        } catch (Exception ex) { // 统一兜底
            XuLog.error("接口 " + path + " 失败", ex); // 写日志
            fail(resp, 500, ex.getMessage() == null ? ex.toString() : ex.getMessage()); // 返回错误
        } // 结束
    } // 结束

    /**
     * 仅允许 POST；不满足时写 405 并返回 false。
     */
    private boolean requirePost(boolean post, HttpServletResponse resp) throws IOException { // 方法保护
        if (!post) { // 非 POST
            fail(resp, 405, "该接口只接受 POST"); // 405
            return false; // 让调用者停止
        } // 结束
        return true; // 放行
    } // 结束

    /**
     * 取会话仓库：HttpSession 只负责带 id。
     */
    private XuSessionStore store(HttpServletRequest req, HttpServletResponse resp) { // 会话
        HttpSession session = req.getSession(true); // 没有就建
        return XuSessionStore.get(session.getId()); // 交给模型层
    } // 结束

    /**
     * 读取 JSON 请求体。
     */
    private Map<String, Object> body(HttpServletRequest req) throws IOException { // 解析
        byte[] raw = readAll(req.getInputStream()); // 读字节
        if (raw.length == 0) { // 空体
            return new LinkedHashMap<>(); // 空对象
        } // 结束
        Object node = XuJson.parse(new String(raw, StandardCharsets.UTF_8)); // 解析
        if (node instanceof Map) { // 对象
            @SuppressWarnings("unchecked") // 徐某确认形状
            Map<String, Object> map = (Map<String, Object>) node; // 转型
            return map; // 返回
        } // 结束
        return new LinkedHashMap<>(); // 非对象当空
    } // 结束

    /**
     * 输出 JSON。
     */
    private void json(HttpServletResponse resp, int status, Object data) throws IOException { // 统一出口
        resp.setStatus(status); // 状态码
        resp.setContentType("application/json;charset=UTF-8"); // JSON 头
        resp.setCharacterEncoding("UTF-8"); // 编码
        PrintWriter out = resp.getWriter(); // 写出器
        out.write(XuJson.write(data, false)); // 压缩输出
        out.flush(); // 立即发送
    } // 结束

    /**
     * 输出错误 JSON。
     */
    private void fail(HttpServletResponse resp, int status, String message) throws IOException { // 错误出口
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("ok", false); // 失败
        o.put("error", message == null ? "未知错误" : message); // 消息
        json(resp, status, o); // 输出
    } // 结束

    /**
     * 输出二进制下载。
     */
    private void sendBytes(HttpServletResponse resp, byte[] bytes, String mime, String fileName) throws IOException { // 下载
        resp.setStatus(200); // 成功
        resp.setContentType(mime); // MIME
        resp.setHeader("Content-Disposition", contentDisposition(fileName)); // 文件名
        resp.setContentLength(bytes.length); // 长度
        resp.setHeader("X-Xu-Bytes", String.valueOf(bytes.length)); // 自定义头，自检可读
        OutputStream out = resp.getOutputStream(); // 字节流
        out.write(bytes); // 写出
        out.flush(); // 刷新
    } // 结束

    /**
     * /api/health：零依赖验证与启动器自检用。
     */
    private void health(HttpServletRequest req, HttpServletResponse resp) throws IOException { // 健康
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("ok", true); // 成功
        o.put("version", VERSION); // 版本
        o.put("java", System.getProperty("java.version")); // Java 版本
        o.put("vm", System.getProperty("java.vm.name")); // 虚拟机
        o.put("os", System.getProperty("os.name") + " " + System.getProperty("os.arch")); // 系统
        o.put("server", getServletContext().getServerInfo()); // Tomcat 版本
        o.put("headless", java.awt.GraphicsEnvironment.isHeadless()); // 无头状态
        o.put("author", "徐某"); // 署名
        json(resp, 200, o); // 输出
    } // 结束

    /**
     * /api/meta：一次给前端全部静态资料。
     */
    private void meta(HttpServletRequest req, HttpServletResponse resp) throws IOException { // 元信息
        Map<String, Object> o = new LinkedHashMap<>(); // 结果
        List<Object> films = new ArrayList<>(); // 胶片
        for (XuFilm.FilmProfile f : XuFilm.films()) { // 遍历 15+1
            Map<String, Object> item = new LinkedHashMap<>(); // 单条
            item.put("id", f.id); // id
            item.put("nameZh", f.nameZh); // 中文名
            item.put("nameEn", f.nameEn); // 英文名
            item.put("group", f.group); // 分组
            item.put("mono", f.monochrome); // 黑白标记
            item.put("grain", f.grainHint); // 颗粒建议
            item.put("halation", f.halationHint); // 光晕建议
            films.add(item); // 加入
        } // 结束
        List<Object> prints = new ArrayList<>(); // 相纸
        for (XuFilm.PrintProfile p : XuFilm.prints()) { // 遍历 7+1
            Map<String, Object> item = new LinkedHashMap<>(); // 单条
            item.put("id", p.id); // id
            item.put("nameZh", p.nameZh); // 中文名
            item.put("nameEn", p.nameEn); // 英文名
            item.put("group", p.group); // 分组
            item.put("mono", p.monochrome); // 黑白
            prints.add(item); // 加入
        } // 结束
        o.put("ok", true); // 成功
        o.put("version", VERSION); // 版本
        o.put("author", "徐某"); // 署名
        o.put("films", films); // 胶片
        o.put("prints", prints); // 相纸
        o.put("defaults", new XuParams().toJson()); // 默认参数表，前端不用抄
        o.put("effects", effects()); // 特效 0..13
        o.put("positions", positions()); // 水印位置 0..9
        o.put("colorSpaces", Arrays.asList("sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020")); // 色彩空间
        o.put("themes", Arrays.asList("glass-light", "glass-dark", "simple-light", "rose", "forest", "pure-white", "deep-space", "neon")); // 8 主题
        o.put("demo", demoExists()); // 演示图
        o.put("presets", store(req, resp).listPresets()); // 预设
        json(resp, 200, o); // 输出
    } // 结束

    /**
     * 演示图是否存在。
     */
    private boolean demoExists() { // webapp/data/demo.png
        String real = getServletContext().getRealPath("/data/demo.png"); // 真实路径
        return real != null && new File(real).isFile(); // 存在与否
    } // 结束

    /**
     * /api/state GET/POST：会话参数、上传、预设、设置。
     */
    private void state(HttpServletRequest req, HttpServletResponse resp, boolean post) throws IOException { // 状态
        XuSessionStore store = store(req, resp); // 会话
        if (post) { // 写入
            Map<String, Object> body = body(req); // 请求体
            if (body.get("params") instanceof Map) { // 有参数
                store.updateParams(castMap(body.get("params"))); // 更新
            } // 结束
            if (body.get("settings") instanceof Map) { // 有设置
                store.applySettings(castMap(body.get("settings"))); // 应用
            } // 结束
        } // 结束
        Map<String, Object> o = new LinkedHashMap<>(); // 结果
        o.put("ok", true); // 成功
        o.put("version", VERSION); // 版本
        o.put("author", "徐某"); // 署名
        o.put("defaults", new XuParams().toJson()); // 默认
        o.put("params", store.params().toJson()); // 当前
        o.put("presets", store.listPresets()); // 预设
        o.put("settings", settingsJson(store)); // 设置
        o.put("files", filesJson(store)); // 上传列表（含缩略图）
        o.put("recent", recentJson(store)); // 最近
        o.put("lastExport", store.lastExport()); // 最近导出
        json(resp, 200, o); // 输出
    } // 结束

    /**
     * 设置 JSON。
     */
    private Map<String, Object> settingsJson(XuSessionStore store) { // 三项
        Map<String, Object> s = new LinkedHashMap<>(); // 对象
        s.put("theme", store.theme()); // 主题
        s.put("previewEdge", store.previewEdge()); // 预览长边
        s.put("undoDepth", store.undoDepth()); // 撤销层数
        return s; // 返回
    } // 结束

    /**
     * 上传列表 JSON（带缩略图与原图预览）。
     */
    private List<Object> filesJson(XuSessionStore store) throws IOException { // 胶片条
        List<Object> list = new ArrayList<>(); // 结果
        for (XuSessionStore.Upload u : store.allUploads()) { // 遍历
            list.add(uploadJson(store, u, true)); // 带图
        } // 结束
        return list; // 返回
    } // 结束

    /**
     * 最近文件 JSON（不带大图）。
     */
    private List<Object> recentJson(XuSessionStore store) { // 最近
        List<Object> list = new ArrayList<>(); // 结果
        for (XuSessionStore.Upload u : store.recentUploads()) { // 遍历
            Map<String, Object> o = new LinkedHashMap<>(); // 单条
            o.put("id", u.id); // id
            o.put("name", u.name); // 名
            o.put("w", u.w); // 宽
            o.put("h", u.h); // 高
            o.put("format", u.format); // 格式
            list.add(o); // 加入
        } // 结束
        return list; // 返回
    } // 结束

    /**
     * 单条上传 JSON。
     */
    private Map<String, Object> uploadJson(XuSessionStore store, XuSessionStore.Upload u, boolean withImages) throws IOException { // 统一结构
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("ok", true); // 成功
        o.put("id", u.id); // id
        o.put("name", u.name); // 名
        o.put("w", u.w); // 宽
        o.put("h", u.h); // 高
        o.put("size", u.size); // 字节数
        o.put("format", u.format); // 格式
        o.put("exif", new LinkedHashMap<String, Object>()); // EXIF 由 ImageIO 读不到，诚实留空
        if (withImages) { // 需要图才编码
            o.put("thumb", store.thumbDataUrl(u.id)); // 缩略图
            o.put("preview", store.previewDataUrl(u.id, 1600, 90)); // 原图预览
        } // 结束
        return o; // 返回
    } // 结束

    /**
     * /api/upload：multipart 上传。
     */
    private void upload(HttpServletRequest req, HttpServletResponse resp) throws Exception { // 上传
        XuSessionStore store = store(req, resp); // 会话
        List<Object> out = new ArrayList<>(); // 结果
        try { // 解析分段
            for (Part part : req.getParts()) { // 每个文件
                String field = part.getName(); // 字段名
                if (!field.equals("files") && !field.equals("files[]") && !field.equals("file")) { // 只收约定字段
                    continue; // 跳过
                } // 结束
                String submitted = part.getSubmittedFileName(); // 原始文件名
                if (submitted == null || submitted.isEmpty()) { // 空文件名
                    continue; // 跳过
                } // 结束
                byte[] data = readAll(part.getInputStream()); // 读入
                try { // 单张失败不影响其它
                    XuSessionStore.Upload u = store.addUpload(data, submitted); // 落盘解码
                    out.add(uploadJson(store, u, true)); // 成功条目
                } catch (Exception ex) { // 失败条目
                    Map<String, Object> bad = new LinkedHashMap<>(); // 对象
                    bad.put("ok", false); // 失败
                    bad.put("name", submitted); // 文件名
                    bad.put("error", ex.getMessage()); // 原因
                    out.add(bad); // 加入
                } // 结束
            } // 结束
        } catch (IllegalStateException ex) { // 非 multipart 或超限
            fail(resp, 400, "上传请求不是 multipart 或超出大小限制：" + ex.getMessage()); // 400
            return; // 结束
        } // 结束
        Map<String, Object> o = new LinkedHashMap<>(); // 总结果
        o.put("ok", true); // 成功
        o.put("files", out); // 列表
        o.put("author", "徐某"); // 署名
        json(resp, 200, o); // 输出
    } // 结束

    /**
     * /api/preview：默认回 JPEG 字节；?json=1 或 format=json 回 JSON。
     */
    private void preview(HttpServletRequest req, HttpServletResponse resp, boolean post) throws IOException { // 预览
        XuSessionStore store = store(req, resp); // 会话
        Map<String, Object> body = post ? body(req) : new LinkedHashMap<>(); // 请求体
        String id = str(body.get("id"), req.getParameter("id")); // id
        int edge = intVal(body.get("previewMaxEdge"), req.getParameter("previewMaxEdge"), store.previewEdge()); // 预览长边
        XuParams p = paramsForRender(store, body.get("params") instanceof Map ? castMap(body.get("params")) : null); // 参数
        XuSessionStore.Upload rec = store.find(id); // 上传
        if (rec == null) { // 没有
            fail(resp, 404, "图片不存在或已被清理"); // 404
            return; // 结束
        } // 结束
        long t0 = System.currentTimeMillis(); // 计时
        XuBitmap work = store.previewBitmap(id, edge); // 预览位图（缓存）
        XuEngine.RenderResult result; // 结果
        synchronized (store) { // 同一会话串行，保护缓存与缓存中的位图
            result = XuEngine.renderPipeline(work, p); // 跑完整管线
        } // 结束
        long elapsed = System.currentTimeMillis() - t0; // 耗时
        String fmt = str(body.get("format"), req.getParameter("format")); // 显式格式
        boolean wantJson = "json".equalsIgnoreCase(fmt) || "1".equals(req.getParameter("json")); // JSON 分支判定
        if (wantJson) { // JSON 分支
            processJsonResponse(resp, store, result, elapsed, rec); // 复用处理端点
        } else { // JPEG 分支
            byte[] jpg = XuSessionStore.encodeJpeg(result.image, 90); // 编码
            resp.setStatus(200); // 成功
            resp.setContentType("image/jpeg"); // JPEG
            resp.setHeader("X-Xu-W", String.valueOf(result.image.width)); // 宽
            resp.setHeader("X-Xu-H", String.valueOf(result.image.height)); // 高
            resp.setHeader("X-Xu-Elapsed", String.valueOf(elapsed)); // 耗时
            resp.setHeader("X-Xu-Source-W", String.valueOf(rec.w)); // 原宽
            resp.setHeader("X-Xu-Source-H", String.valueOf(rec.h)); // 原高
            resp.setContentLength(jpg.length); // 长度
            resp.getOutputStream().write(jpg); // 写出
            resp.getOutputStream().flush(); // 刷新
        } // 结束
    } // 结束

    /**
     * /api/process：始终 JSON（兼容旧前端命名）。
     */
    private void processJson(HttpServletRequest req, HttpServletResponse resp) throws IOException { // JSON 处理
        XuSessionStore store = store(req, resp); // 会话
        Map<String, Object> body = body(req); // 请求体
        String id = str(body.get("id"), null); // id
        XuSessionStore.Upload rec = store.find(id); // 记录
        if (rec == null) { // 没有
            fail(resp, 404, "图片不存在或已被清理"); // 404
            return; // 结束
        } // 结束
        int edge = intVal(body.get("previewMaxEdge"), null, store.previewEdge()); // 长边
        XuParams p = paramsForRender(store, body.get("params") instanceof Map ? castMap(body.get("params")) : null); // 参数
        long t0 = System.currentTimeMillis(); // 计时
        XuBitmap work = store.previewBitmap(id, edge); // 预览位图
        XuEngine.RenderResult result; // 结果
        synchronized (store) { // 串行
            result = XuEngine.renderPipeline(work, p); // 管线
        } // 结束
        processJsonResponse(resp, store, result, System.currentTimeMillis() - t0, rec); // JSON
    } // 结束

    /**
     * 预览/处理端点的 JSON 响应体。
     */
    private void processJsonResponse(HttpServletResponse resp, XuSessionStore store, XuEngine.RenderResult result, long elapsed, XuSessionStore.Upload rec) throws IOException { // JSON
        XuImageOps.Histogram hist = XuImageOps.histogram(result.image); // 直方图
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("ok", true); // 成功
        o.put("image", "data:image/jpeg;base64," + Base64.getEncoder().encodeToString(XuSessionStore.encodeJpeg(result.image, 90))); // 预览图
        o.put("w", result.image.width); // 宽
        o.put("h", result.image.height); // 高
        o.put("sourceW", rec.w); // 原宽
        o.put("sourceH", rec.h); // 原高
        o.put("elapsed", elapsed); // 耗时
        o.put("histogram", histogramJson(hist)); // 直方图
        o.put("faceRect", faceJson(result.face)); // 人脸框
        o.put("previewMaxEdge", store.previewEdge()); // 记录
        json(resp, 200, o); // 输出
    } // 结束

    /**
     * 直方图转 JSON。
     */
    private Map<String, Object> histogramJson(XuImageOps.Histogram h) { // 四通道
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("r", intList(h.red)); // 红
        o.put("g", intList(h.green)); // 绿
        o.put("b", intList(h.blue)); // 蓝
        o.put("l", intList(h.luma)); // 亮度
        o.put("max", h.maxCount); // 最大值
        return o; // 返回
    } // 结束

    /**
     * 人脸框转 JSON。
     */
    private Map<String, Object> faceJson(java.awt.Rectangle face) { // 可能为空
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

    /**
     * 参数准备：把水印图片 id 换成真实路径。
     */
    private XuParams paramsForRender(XuSessionStore store, Map<String, Object> pm) { // 渲染前润色
        XuParams p = store.params(); // 服务端当前参数为底
        if (pm != null) { // 请求里有
            p.fromJson(pm); // 覆盖
        } // 结束
        if (p.wmImagePath != null && p.wmImagePath.matches("[a-fA-F0-9]{16}")) { // 是上传 id
            XuSessionStore.Upload u = store.find(p.wmImagePath); // 查记录
            if (u != null) { // 找到
                p.wmImagePath = u.path; // 换成真实路径
            } // 结束
        } // 结束
        return p; // 返回
    } // 结束

    /**
     * /api/export：全尺寸渲染 + 编码 + 可选 LUT/打包。
     */
    private void export(HttpServletRequest req, HttpServletResponse resp) throws Exception { // 导出
        XuSessionStore store = store(req, resp); // 会话
        Map<String, Object> body = body(req); // 请求体
        String id = str(body.get("id"), null); // id
        XuSessionStore.Upload rec = store.find(id); // 记录
        if (rec == null) { // 没有
            fail(resp, 404, "图片不存在"); // 404
            return; // 结束
        } // 结束
        XuParams p = paramsForRender(store, body.get("params") instanceof Map ? castMap(body.get("params")) : null); // 参数
        String format = str(body.get("format"), p.exportFormat).toLowerCase(); // 格式
        int quality = clampInt(intVal(body.get("quality"), null, p.exportQuality), 1, 100); // 质量
        boolean bit16 = bool(body.get("bit16")); // 16 位 TIFF
        boolean wantLut = bool(body.get("lut")); // 附带 LUT
        int index = intVal(body.get("index"), null, 1); // 序号
        long t0 = System.currentTimeMillis(); // 计时
        XuBitmap source = store.loadSource(id); // 全尺寸原图
        XuEngine.RenderResult result; // 渲染结果
        synchronized (store) { // 串行保护
            result = XuEngine.renderPipeline(source, p); // 完整管线
        } // 结束
        String name = XuEngine.buildExportFileName(p.exportFileNamePattern, rec.name, p, index); // 模板文件名
        String ext = normalizeExt(format); // 规范扩展
        if (format.equals("cube")) { // 只导出 LUT
            String tmp = Files.createTempFile("xu_lut_", ".cube").toString(); // 临时文件
            String[] err = new String[1]; // 错误占位
            if (!XuEngine.exportCubeLut(p, tmp, 33, err)) { // 烘焙
                fail(resp, 500, "LUT 烘焙失败：" + err[0]); // 失败
                return; // 结束
            } // 结束
            byte[] bytes = Files.readAllBytes(java.nio.file.Paths.get(tmp)); // 读字节
            Files.deleteIfExists(java.nio.file.Paths.get(tmp)); // 删除
            sendBytes(resp, bytes, "text/plain;charset=UTF-8", name + ".cube"); // 下载
            store.setLastExport(name + ".cube · " + bytes.length + " B"); // 记录
            return; // 结束
        } // 结束
        byte[] imageBytes = encodeExport(result.image, ext, quality, bit16); // 图片字节
        if (imageBytes == null || imageBytes.length == 0) { // 编码失败
            fail(resp, 500, "编码失败"); // 500
            return; // 结束
        } // 结束
        if (wantLut) { // 图片 + LUT 打包
            String tmp = Files.createTempFile("xu_lut_", ".cube").toString(); // 临时
            String[] err = new String[1]; // 错误
            if (!XuEngine.exportCubeLut(p, tmp, 33, err)) { // 烘焙
                fail(resp, 500, "LUT 烘焙失败：" + err[0]); // 失败
                return; // 结束
            } // 结束
            byte[] cube = Files.readAllBytes(java.nio.file.Paths.get(tmp)); // 读
            Files.deleteIfExists(java.nio.file.Paths.get(tmp)); // 删
            byte[] zip = zip(new String[]{name + "." + ext, name + ".cube"}, new byte[][]{imageBytes, cube}); // 打包
            sendBytes(resp, zip, "application/zip", name + "_lut.zip"); // 下载
            store.setLastExport(name + "_lut.zip · " + zip.length + " B"); // 记录
            return; // 结束
        } // 结束
        sendBytes(resp, imageBytes, mimeOf(ext), name + "." + ext); // 下载
        store.setLastExport(name + "." + ext + " · " + imageBytes.length + " B · " + (System.currentTimeMillis() - t0) + " ms"); // 记录
    } // 结束

    /**
     * 编码导出图：TIF+16 位走手写 TIFF，其余走 ImageIO。
     */
    private byte[] encodeExport(XuBitmap image, String ext, int quality, boolean bit16) throws IOException { // 编码
        Path tmp = Files.createTempFile("xu_exp_", "." + ext); // 临时文件
        try { // 用完必删
            if ((ext.equals("tif") || ext.equals("tiff")) && bit16) { // 16 位 TIFF
                XuEngine.saveTiff16(image, tmp.toString()); // 手写
            } else { // 普通格式
                image.save(tmp.toString(), ext, quality); // 复用位图保存
            } // 结束
            return Files.readAllBytes(tmp); // 读出
        } finally { // 收尾
            Files.deleteIfExists(tmp); // 删临时
        } // 结束
    } // 结束

    /**
     * /api/preset：GET 列表；POST 保存/删除/导入/导出/取参数。
     */
    private void preset(HttpServletRequest req, HttpServletResponse resp, boolean post) throws IOException { // 预设
        XuSessionStore store = store(req, resp); // 会话
        if (!post) { // GET
            Map<String, Object> o = new LinkedHashMap<>(); // 对象
            o.put("ok", true); // 成功
            o.put("author", "徐某"); // 署名
            o.put("presets", store.listPresets()); // 列表
            json(resp, 200, o); // 输出
            return; // 结束
        } // 结束
        Map<String, Object> body = body(req); // 请求体
        String op = str(body.get("op"), ""); // 操作
        if (op.equals("save")) { // 保存
            String[] msg = new String[1]; // 消息
            boolean ok = store.savePreset(str(body.get("name"), ""), body.get("params") instanceof Map ? castMap(body.get("params")) : null, msg); // 执行
            Map<String, Object> o = new LinkedHashMap<>(); // 对象
            o.put("ok", ok); // 结果
            o.put("message", msg[0]); // 消息
            o.put("presets", store.listPresets()); // 新列表
            json(resp, ok ? 200 : 400, o); // 输出
            return; // 结束
        } // 结束
        if (op.equals("delete")) { // 删除
            String[] msg = new String[1]; // 消息
            boolean ok = store.deletePreset(str(body.get("name"), ""), msg); // 执行
            Map<String, Object> o = new LinkedHashMap<>(); // 对象
            o.put("ok", ok); // 结果
            o.put("message", msg[0]); // 消息
            o.put("presets", store.listPresets()); // 列表
            json(resp, ok ? 200 : 400, o); // 输出
            return; // 结束
        } // 结束
        if (op.equals("import")) { // 导入
            String jsonText = str(body.get("json"), ""); // JSON 文本
            if (jsonText.isEmpty() && body.get("presets") != null) { // 也接受结构化预设
                jsonText = XuJson.write(body.get("presets"), false); // 序列化
            } // 结束
            String[] msg = new String[1]; // 消息
            int count = store.importPresets(jsonText, msg); // 导入
            Map<String, Object> o = new LinkedHashMap<>(); // 对象
            o.put("ok", count > 0); // 结果
            o.put("message", msg[0]); // 消息
            o.put("presets", store.listPresets()); // 列表
            json(resp, 200, o); // 输出
            return; // 结束
        } // 结束
        if (op.equals("export")) { // 导出
            String text = store.exportPresetsJson(); // 文本
            byte[] bytes = text.getBytes(StandardCharsets.UTF_8); // 字节
            sendBytes(resp, bytes, "application/json;charset=UTF-8", "XuVisionStudio_presets.json"); // 下载
            return; // 结束
        } // 结束
        if (op.equals("get")) { // 取参数（往返验证）
            XuParams p = store.presetByName(str(body.get("name"), "")); // 查找
            if (p == null) { // 没有
                fail(resp, 404, "找不到预设"); // 404
                return; // 结束
            } // 结束
            Map<String, Object> o = new LinkedHashMap<>(); // 对象
            o.put("ok", true); // 成功
            o.put("name", str(body.get("name"), "")); // 名称
            o.put("params", p.toJson()); // 参数
            json(resp, 200, o); // 输出
            return; // 结束
        } // 结束
        fail(resp, 400, "未知的预设操作：" + op); // 未知
    } // 结束

    /**
     * /api/batch：批量导出到会话 exports 目录，可打包 ZIP。
     */
    private void batch(HttpServletRequest req, HttpServletResponse resp) throws Exception { // 批处理
        XuSessionStore store = store(req, resp); // 会话
        Map<String, Object> body = body(req); // 请求体
        List<String> ids = new ArrayList<>(); // id 列表
        if (body.get("ids") instanceof List) { // 显式列表
            for (Object o : (List<?>) body.get("ids")) { // 遍历
                if (o instanceof String) { // 字符串
                    ids.add((String) o); // 加入
                } // 结束
            } // 结束
        } // 结束
        if (ids.isEmpty()) { // 没给就用全部
            for (XuSessionStore.Upload u : store.allUploads()) { // 遍历会话
                ids.add(u.id); // 加入
            } // 结束
        } // 结束
        XuParams base = paramsForRender(store, body.get("params") instanceof Map ? castMap(body.get("params")) : null); // 基础参数
        String presetName = str(body.get("preset"), ""); // 预设名
        if (!presetName.isEmpty()) { // 套预设
            XuParams pp = store.presetByName(presetName); // 查
            if (pp != null) { // 找到
                base = pp; // 覆盖
            } // 结束
        } // 结束
        String format = normalizeExt(str(body.get("format"), base.exportFormat)); // 格式
        int quality = clampInt(intVal(body.get("quality"), null, base.exportQuality), 1, 100); // 质量
        boolean bit16 = bool(body.get("bit16")); // 16 位
        String pattern = str(body.get("pattern"), base.exportFileNamePattern); // 模板
        List<Object> results = new ArrayList<>(); // 结果
        List<byte[]> files = new ArrayList<>(); // ZIP 内容
        List<String> names = new ArrayList<>(); // ZIP 名
        int index = 1; // 序号
        for (String id : ids) { // 逐张
            Map<String, Object> item = new LinkedHashMap<>(); // 单条
            XuSessionStore.Upload rec = store.find(id); // 记录
            if (rec == null) { // 丢了
                item.put("ok", false); // 失败
                item.put("error", "图片不存在"); // 原因
                results.add(item); // 加入
                continue; // 下一张
            } // 结束
            try { // 单张失败不影响整批
                long t0 = System.currentTimeMillis(); // 计时
                XuBitmap src = store.loadSource(id); // 全图
                XuParams p = base.clone(); // 独立参数
                p.exportFileNamePattern = pattern; // 模板
                XuEngine.RenderResult r; // 结果
                synchronized (store) { // 串行
                    r = XuEngine.renderPipeline(src, p); // 渲染
                } // 结束
                byte[] bytes = encodeExport(r.image, format, quality, bit16); // 编码
                String name = XuEngine.buildExportFileName(pattern, rec.name, p, index) + "." + format; // 文件名
                Path out = store.exportDirectory().resolve(name); // 输出路径
                Files.write(out, bytes); // 写盘
                item.put("ok", true); // 成功
                item.put("name", name); // 名
                item.put("size", bytes.length); // 字节
                item.put("ms", System.currentTimeMillis() - t0); // 耗时
                item.put("w", r.image.width); // 宽
                item.put("h", r.image.height); // 高
                results.add(item); // 加入
                files.add(bytes); // ZIP 内容
                names.add(name); // ZIP 名
            } catch (Exception ex) { // 失败
                item.put("ok", false); // 失败
                item.put("name", rec.name); // 名
                item.put("error", ex.getMessage()); // 原因
                results.add(item); // 加入
            } // 结束
            index++; // 序号
        } // 结束
        boolean wantZip = bool(body.get("zip")) || "1".equals(req.getParameter("zip")); // 是否打包
        if (wantZip && !files.isEmpty()) { // 打包下载
            byte[] z = zip(names.toArray(new String[0]), files.toArray(new byte[0][])); // ZIP
            sendBytes(resp, z, "application/zip", "XuVisionStudio_batch.zip"); // 下载
            return; // 结束
        } // 结束
        Map<String, Object> o = new LinkedHashMap<>(); // 结果
        o.put("ok", true); // 成功
        o.put("results", results); // 列表
        o.put("exportDir", store.exportDirectory().toString()); // 目录
        store.setLastExport("批量完成 " + files.size() + " / " + ids.size()); // 记录
        json(resp, 200, o); // 输出
    } // 结束

    /**
     * /api/image：原图预览或缩略图 JPEG。
     */
    private void image(HttpServletRequest req, HttpServletResponse resp) throws IOException { // 原图
        XuSessionStore store = store(req, resp); // 会话
        String id = req.getParameter("id"); // id
        String kind = req.getParameter("kind"); // preview/thumb
        if (store.find(id) == null) { // 没有
            fail(resp, 404, "图片不存在"); // 404
            return; // 结束
        } // 结束
        int edge = "thumb".equalsIgnoreCase(kind) ? 280 : 1600; // 尺寸
        int quality = "thumb".equalsIgnoreCase(kind) ? 78 : 90; // 质量
        byte[] jpg = store.rawPreviewJpeg(id, edge, quality); // 编码
        resp.setStatus(200); // 成功
        resp.setContentType("image/jpeg"); // JPEG
        resp.setContentLength(jpg.length); // 长度
        resp.getOutputStream().write(jpg); // 写出
        resp.getOutputStream().flush(); // 刷新
    } // 结束

    /**
     * /api/demo：把 webapp/data/demo.png 复制成本次上传。
     */
    private void demo(HttpServletRequest req, HttpServletResponse resp) throws IOException { // 演示图
        XuSessionStore store = store(req, resp); // 会话
        String real = getServletContext().getRealPath("/data/demo.png"); // 真实路径
        if (real == null || !new File(real).isFile()) { // 不存在
            fail(resp, 404, "缺少 data/demo.png"); // 404
            return; // 结束
        } // 结束
        byte[] data = Files.readAllBytes(java.nio.file.Paths.get(real)); // 读入
        XuSessionStore.Upload u = store.addUpload(data, "demo.png"); // 入库
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("ok", true); // 成功
        List<Object> files = new ArrayList<>(); // 列表
        files.add(uploadJson(store, u, true)); // 单条
        o.put("files", files); // 挂上
        json(resp, 200, o); // 输出
    } // 结束

    /**
     * /api/autowb：灰世界估计三通道微调。
     */
    private void autoWb(HttpServletRequest req, HttpServletResponse resp) throws IOException { // 自动白平衡
        XuSessionStore store = store(req, resp); // 会话
        Map<String, Object> body = body(req); // 请求体
        String id = str(body.get("id"), null); // id
        if (store.find(id) == null) { // 没有
            fail(resp, 404, "图片不存在"); // 404
            return; // 结束
        } // 结束
        XuBitmap work = store.previewBitmap(id, 800); // 缩小取样
        double[] gain = XuImageOps.estimateGrayWorld(work); // 三增益
        double sr = XuMath.clamp(100.0 * Math.log(gain[0]), -100, 100); // 红微调
        double sg = XuMath.clamp(100.0 * Math.log(gain[1]), -100, 100); // 绿微调
        double sb = XuMath.clamp(100.0 * Math.log(gain[2]), -100, 100); // 蓝微调
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("ok", true); // 成功
        o.put("wbShiftR", round2(sr)); // 红
        o.put("wbShiftG", round2(sg)); // 绿
        o.put("wbShiftB", round2(sb)); // 蓝
        o.put("gainR", round2(gain[0])); // 原始增益
        o.put("gainG", round2(gain[1])); // 原始增益
        o.put("gainB", round2(gain[2])); // 原始增益
        json(resp, 200, o); // 输出
    } // 结束
} // 结束
