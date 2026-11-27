package xuvision.web; // Controller 层：徐某把 @WebServlet 放在这里，HTTP 与算法之间只隔一层翻译

import java.io.ByteArrayOutputStream; // 请求体读入内存
import java.io.File; // 演示图真实路径
import java.io.IOException; // IO 失败
import java.io.InputStream; // 上传流
import java.io.OutputStream; // 二进制响应
import java.io.PrintWriter; // JSON 响应
import java.io.UnsupportedEncodingException; // 文件名编码兜底
import java.net.URLEncoder; // Content-Disposition 的 UTF-8 文件名
import java.nio.charset.StandardCharsets; // 全链路 UTF-8
import java.nio.file.Files; // 读演示图
import java.nio.file.Paths; // 路径
import java.util.ArrayList; // 列表
import java.util.Arrays; // 静态名表
import java.util.LinkedHashMap; // 有序 JSON
import java.util.List; // 列表接口
import java.util.Map; // JSON 对象
import java.util.concurrent.ExecutorService; // 监听器线程池

import jakarta.servlet.ServletConfig; // Jakarta Servlet 生命周期
import jakarta.servlet.ServletException; // Servlet 异常
import jakarta.servlet.annotation.MultipartConfig; // 上传配置注解
import jakarta.servlet.annotation.WebServlet; // 注解式映射
import jakarta.servlet.http.HttpServlet; // 基类
import jakarta.servlet.http.HttpServletRequest; // 请求
import jakarta.servlet.http.HttpServletResponse; // 响应
import jakarta.servlet.http.HttpSession; // 会话
import jakarta.servlet.http.Part; // 上传分段
import xuvision.dto.XuExportDto; // 导出 DTO
import xuvision.dto.XuRenderDto; // 渲染 DTO
import xuvision.model.XuBitmap; // 位图
import xuvision.model.XuFilm; // 胶片资料
import xuvision.model.XuImageOps; // 灰世界
import xuvision.model.XuJson; // 手写 JSON
import xuvision.model.XuLog; // 日志
import xuvision.model.XuMath; // 数学
import xuvision.model.XuParams; // 参数表
import xuvision.model.XuSessionStore; // 会话仓库
import xuvision.service.XuExportService; // 导出服务
import xuvision.service.XuPresetService; // 预设服务
import xuvision.service.XuRenderService; // 渲染服务

/**
 * XuApiServlet —— Jakarta EE MVC 的 Controller（作者：徐某）。
 * 与 v10 的 javax.servlet + web.xml 映射不同，v11 使用 jakarta.servlet 6.0、
 *
 * @WebServlet + @MultipartConfig 注解，并把真正的业务交给 Service 层：
 * XuRenderService / XuExportService / XuPresetService。本类只做四件事：
 * 解析 HTTP、调用 Service、拼响应、写日志；一行像素算法都不在这里。
 * 端点：/api/upload、/api/preview、/api/export、/api/preset、/api/state、
 * /api/batch、/api/image、/api/meta、/api/demo、/api/autowb、/api/health。
 */
@WebServlet(name = "XuApiServlet", urlPatterns = {"/api/*"}, loadOnStartup = 1) // 注解式映射，替代 v10 的 web.xml servlet 段
@MultipartConfig(maxFileSize = 64L * 1024L * 1024L, maxRequestSize = 256L * 1024L * 1024L, fileSizeThreshold = 2097152)
// 上传上限与模型层一致
public class XuApiServlet extends HttpServlet { // MVC 的 C

    /**
     * 版本号：前后端、自检、健康检查共用。
     */
    public static final String VERSION = XuRenderService.VERSION; // 单一事实来源在 Service
    /**
     * 序列号：Servlet 规范要求。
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
     * 初始化：只打一行日志，证明注解映射已生效。
     */
    @Override // 覆写父类
    public void init(ServletConfig config) throws ServletException { // 生命周期
        super.init(config); // 保留父类行为
        XuLog.info("XuApiServlet " + VERSION + " 已启动（jakarta.servlet 6.0），数据目录：" + XuSessionStore.baseDir()); // 留痕
    } // 结束

    /**
     * GET 分发：查询类接口。
     */
    @Override // 覆写父类
    protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws IOException { // GET
        handle(req, resp, false); // 统一入口
    } // 结束

    // ---------------- 端点实现 ----------------

    /**
     * POST 分发：写入类接口。
     */
    @Override // 覆写父类
    protected void doPost(HttpServletRequest req, HttpServletResponse resp) throws IOException { // POST
        req.setCharacterEncoding("UTF-8"); // 表单字段 UTF-8
        handle(req, resp, true); // 统一入口
    } // 结束

    /**
     * 统一分派：所有异常都变成 JSON，绝不把 Java 堆栈甩给浏览器。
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
                case "/preview": // 预览（JPEG 或 JSON）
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
            return false; // 停止
        } // 结束
        return true; // 放行
    } // 结束

    /**
     * 取会话仓库：HttpSession 只负责带 id，数据在模型层。
     */
    private XuSessionStore store(HttpServletRequest req) { // 会话
        HttpSession session = req.getSession(true); // 没有就建
        return XuSessionStore.get(session.getId()); // 交给模型层
    } // 结束

    /**
     * 读取 JSON 请求体，空体返回空对象。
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
        resp.setHeader("X-Xu-Bytes", String.valueOf(bytes.length)); // 自检可读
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
        o.put("spec", "Jakarta EE Servlet 6.0 / JSP 3.1"); // 显式技术差异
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
        o.put("defaults", new XuParams().toJson()); // 默认参数表
        o.put("effects", effects()); // 特效 0..13
        o.put("positions", positions()); // 水印位置 0..9
        o.put("colorSpaces", Arrays.asList("sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020")); // 色彩空间
        o.put("themes", Arrays.asList("glass-light", "glass-dark", "simple-light", "rose", "forest", "pure-white", "deep-space", "neon")); // 8 主题
        o.put("demo", demoExists()); // 演示图
        o.put("presets", XuPresetService.list(store(req))); // 预设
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
        XuSessionStore store = store(req); // 会话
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
        o.put("exif", new LinkedHashMap<String, Object>()); // ImageIO 不解析 EXIF，诚实留空
        if (withImages) { // 需要图才编码
            o.put("thumb", store.thumbDataUrl(u.id)); // 缩略图
            o.put("preview", store.previewDataUrl(u.id, 1600, 90)); // 原图预览
        } // 结束
        return o; // 返回
    } // 结束

    /**
     * /api/upload：multipart 上传，多张一次收。
     */
    private void upload(HttpServletRequest req, HttpServletResponse resp) throws Exception { // 上传
        XuSessionStore store = store(req); // 会话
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
     * /api/preview：默认回 JPEG 字节；format=json 回 JSON。
     */
    private void preview(HttpServletRequest req, HttpServletResponse resp, boolean post) throws IOException { // 预览
        XuSessionStore store = store(req); // 会话
        Map<String, Object> body = post ? body(req) : new LinkedHashMap<>(); // 请求体
        String id = str(body.get("id"), req.getParameter("id")); // id
        int edge = intVal(body.get("previewMaxEdge"), req.getParameter("previewMaxEdge"), store.previewEdge()); // 预览长边
        Map<String, Object> patch = body.get("params") instanceof Map ? castMap(body.get("params")) : null; // 参数补丁
        XuRenderDto dto; // 渲染结果
        try { // 404 与 500 分开
            dto = XuRenderService.renderPreview(store, id, edge, patch); // Service 层渲染
        } catch (IOException ex) { // 图片不存在
            fail(resp, 404, ex.getMessage()); // 404
            return; // 结束
        } // 结束
        String fmt = str(body.get("format"), req.getParameter("format")); // 显式格式
        boolean wantJson = "json".equalsIgnoreCase(fmt) || "1".equals(req.getParameter("json")); // JSON 分支
        if (wantJson) { // JSON
            json(resp, 200, XuRenderService.toJson(dto)); // 输出
            return; // 结束
        } // 结束
        byte[] jpg = XuRenderService.jpeg(dto, 90); // JPEG
        resp.setStatus(200); // 成功
        resp.setContentType("image/jpeg"); // JPEG
        resp.setHeader("X-Xu-W", String.valueOf(dto.getImage().width)); // 宽
        resp.setHeader("X-Xu-H", String.valueOf(dto.getImage().height)); // 高
        resp.setHeader("X-Xu-Elapsed", String.valueOf(dto.getElapsed())); // 耗时
        resp.setHeader("X-Xu-Source-W", String.valueOf(dto.getSourceW())); // 原宽
        resp.setHeader("X-Xu-Source-H", String.valueOf(dto.getSourceH())); // 原高
        resp.setContentLength(jpg.length); // 长度
        resp.getOutputStream().write(jpg); // 写出
        resp.getOutputStream().flush(); // 刷新
    } // 结束

    /**
     * /api/process：始终 JSON（兼容旧前端命名）。
     */
    private void processJson(HttpServletRequest req, HttpServletResponse resp) throws IOException { // JSON 处理
        XuSessionStore store = store(req); // 会话
        Map<String, Object> body = body(req); // 请求体
        String id = str(body.get("id"), null); // id
        int edge = intVal(body.get("previewMaxEdge"), null, store.previewEdge()); // 长边
        Map<String, Object> patch = body.get("params") instanceof Map ? castMap(body.get("params")) : null; // 参数
        XuRenderDto dto; // 结果
        try { // 不存在转 404
            dto = XuRenderService.renderPreview(store, id, edge, patch); // 渲染
        } catch (IOException ex) { // 没有图
            fail(resp, 404, ex.getMessage()); // 404
            return; // 结束
        } // 结束
        json(resp, 200, XuRenderService.toJson(dto)); // 输出
    } // 结束

    /**
     * /api/export：全尺寸渲染 + 编码 + 可选 LUT/打包。
     */
    private void export(HttpServletRequest req, HttpServletResponse resp) throws Exception { // 导出
        XuSessionStore store = store(req); // 会话
        Map<String, Object> body = body(req); // 请求体
        String id = str(body.get("id"), null); // id
        String format = str(body.get("format"), store.params().exportFormat).toLowerCase(); // 格式
        int quality = clampInt(intVal(body.get("quality"), null, store.params().exportQuality), 1, 100); // 质量
        boolean bit16 = bool(body.get("bit16")); // 16 位 TIFF
        boolean wantLut = bool(body.get("lut")); // 附带 LUT
        int index = intVal(body.get("index"), null, 1); // 序号
        Map<String, Object> patch = body.get("params") instanceof Map ? castMap(body.get("params")) : null; // 参数
        XuExportDto dto; // 成品
        try { // 不存在转 404
            dto = XuExportService.exportImage(store, id, patch, format, quality, bit16, wantLut, index); // Service 导出
        } catch (IOException ex) { // 没有图或编码失败
            boolean missing = ex.getMessage() != null && ex.getMessage().contains("不存在"); // 区分 404
            fail(resp, missing ? 404 : 500, ex.getMessage()); // 输出
            return; // 结束
        } // 结束
        sendBytes(resp, dto.getBytes(), dto.getMime(), dto.getFileName()); // 下载
    } // 结束

    /**
     * /api/preset：GET 列表；POST 保存/删除/导入/导出/取参数。
     */
    private void preset(HttpServletRequest req, HttpServletResponse resp, boolean post) throws IOException { // 预设
        XuSessionStore store = store(req); // 会话
        if (!post) { // GET
            Map<String, Object> o = new LinkedHashMap<>(); // 对象
            o.put("ok", true); // 成功
            o.put("author", "徐某"); // 署名
            o.put("presets", XuPresetService.list(store)); // 列表
            json(resp, 200, o); // 输出
            return; // 结束
        } // 结束
        Map<String, Object> body = body(req); // 请求体
        String op = str(body.get("op"), ""); // 操作
        if (op.equals("save")) { // 保存
            Map<String, Object> o = XuPresetService.save(store, str(body.get("name"), ""), body.get("params") instanceof Map ? castMap(body.get("params")) : null); // Service
            json(resp, Boolean.TRUE.equals(o.get("ok")) ? 200 : 400, o); // 输出
            return; // 结束
        } // 结束
        if (op.equals("delete")) { // 删除
            Map<String, Object> o = XuPresetService.delete(store, str(body.get("name"), "")); // Service
            json(resp, Boolean.TRUE.equals(o.get("ok")) ? 200 : 400, o); // 输出
            return; // 结束
        } // 结束
        if (op.equals("import")) { // 导入
            Map<String, Object> o = XuPresetService.importPresets(store, str(body.get("json"), ""), body.get("presets")); // Service
            json(resp, 200, o); // 输出
            return; // 结束
        } // 结束
        if (op.equals("export")) { // 导出
            byte[] bytes = XuPresetService.exportJson(store); // Service
            sendBytes(resp, bytes, "application/json;charset=UTF-8", "XuVisionStudio_presets.json"); // 下载
            return; // 结束
        } // 结束
        if (op.equals("get")) { // 取参数（往返验证）
            Map<String, Object> o = XuPresetService.getJson(store, str(body.get("name"), "")); // Service
            if (o == null) { // 没有
                fail(resp, 404, "找不到预设"); // 404
                return; // 结束
            } // 结束
            json(resp, 200, o); // 输出
            return; // 结束
        } // 结束
        fail(resp, 400, "未知的预设操作：" + op); // 未知
    } // 结束

    /**
     * /api/batch：批量导出到会话 exports 目录，可打包 ZIP。
     */
    private void batch(HttpServletRequest req, HttpServletResponse resp) throws Exception { // 批处理
        XuSessionStore store = store(req); // 会话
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
        XuParams base = XuRenderService.paramsForRender(store, body.get("params") instanceof Map ? castMap(body.get("params")) : null); // 基础参数
        String presetName = str(body.get("preset"), ""); // 预设名
        if (!presetName.isEmpty()) { // 套预设
            XuParams pp = store.presetByName(presetName); // 查
            if (pp != null) { // 找到
                base = pp; // 覆盖
            } // 结束
        } // 结束
        String format = str(body.get("format"), base.exportFormat); // 格式
        int quality = clampInt(intVal(body.get("quality"), null, base.exportQuality), 1, 100); // 质量
        boolean bit16 = bool(body.get("bit16")); // 16 位
        String pattern = str(body.get("pattern"), base.exportFileNamePattern); // 模板
        ExecutorService pool = getServletContext().getAttribute("xuPool") instanceof ExecutorService ? (ExecutorService) getServletContext().getAttribute("xuPool") : null; // 监听器线程池
        Map<String, Object> result = XuExportService.batch(store, ids, base, format, quality, bit16, pattern, pool); // Service 批量
        Object zipBytes = result.remove("zip"); // ZIP 字节不参与 JSON
        boolean wantZip = bool(body.get("zip")) || "1".equals(req.getParameter("zip")); // 是否打包
        if (wantZip && zipBytes instanceof byte[]) { // 打包下载
            sendBytes(resp, (byte[]) zipBytes, "application/zip", "XuVisionStudio_batch.zip"); // 下载
            return; // 结束
        } // 结束
        json(resp, 200, result); // JSON 明细
    } // 结束

    /**
     * /api/image：原图预览或缩略图 JPEG。
     */
    private void image(HttpServletRequest req, HttpServletResponse resp) throws IOException { // 原图
        XuSessionStore store = store(req); // 会话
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
        XuSessionStore store = store(req); // 会话
        String real = getServletContext().getRealPath("/data/demo.png"); // 真实路径
        if (real == null || !new File(real).isFile()) { // 不存在
            fail(resp, 404, "缺少 data/demo.png"); // 404
            return; // 结束
        } // 结束
        byte[] data = Files.readAllBytes(Paths.get(real)); // 读入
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
        XuSessionStore store = store(req); // 会话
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
