package xuvision.service; // Service 层：预设的增删改查与导入导出都收在这里

import java.nio.charset.StandardCharsets; // 导出 JSON 用 UTF-8
import java.util.LinkedHashMap; // 有序 JSON
import java.util.List; // 列表接口
import java.util.Map; // JSON 对象

import xuvision.model.XuJson; // 手写 JSON 序列化
import xuvision.model.XuParams; // 参数表
import xuvision.model.XuSessionStore; // 会话仓库

/**
 * XuPresetService —— 预设业务服务（作者：徐某）。
 * 内置 8 个预设不可删除；用户预设以 JSON 存在会话目录，含 author=徐某；
 * 导入支持对象、数组、{presets:[...]} 三种形状，导出给整包 JSON。
 * Controller 只需把 op 翻译成本类的方法调用。
 */
public final class XuPresetService { // 无状态服务

    /**
     * 私有构造：只提供静态方法。
     */
    private XuPresetService() {
    } // 工具类

    /**
     * 列出全部预设（内置 + 用户）。
     */
    public static List<Map<String, Object>> list(XuSessionStore store) { // GET /api/preset
        return store.listPresets(); // 模型层已排好序
    } // 结束

    /**
     * 保存用户预设，返回 [是否成功, 消息]。
     */
    public static Map<String, Object> save(XuSessionStore store, String name, Map<String, Object> params) { // 保存
        String[] message = new String[1]; // 消息占位
        boolean ok = store.savePreset(name, params, message); // 执行
        return result(ok, message[0], store); // 统一结构
    } // 结束

    /**
     * 删除用户预设。
     */
    public static Map<String, Object> delete(XuSessionStore store, String name) { // 删除
        String[] message = new String[1]; // 消息占位
        boolean ok = store.deletePreset(name, message); // 执行
        return result(ok, message[0], store); // 统一结构
    } // 结束

    /**
     * 导入预设：接受 JSON 文本或已解析对象。
     */
    public static Map<String, Object> importPresets(XuSessionStore store, String jsonText, Object structured) { // 导入
        String text = jsonText; // 文本
        if ((text == null || text.isEmpty()) && structured != null) { // 只有结构
            text = XuJson.write(structured, false); // 重新序列化
        } // 结束
        String[] message = new String[1]; // 消息占位
        int count = store.importPresets(text == null ? "[]" : text, message); // 执行
        Map<String, Object> o = new LinkedHashMap<>(); // 结果
        o.put("ok", count > 0); // 至少一个成功
        o.put("message", message[0]); // 消息
        o.put("count", count); // 数量
        o.put("presets", store.listPresets()); // 新列表
        return o; // 返回
    } // 结束

    /**
     * 导出全部预设为 JSON 字节。
     */
    public static byte[] exportJson(XuSessionStore store) { // 导出
        return store.exportPresetsJson().getBytes(StandardCharsets.UTF_8); // 模型层已含 author
    } // 结束

    /**
     * 按名称取预设参数，找不到返回 null。
     */
    public static XuParams get(XuSessionStore store, String name) { // 往返验证
        return store.presetByName(name); // 模型层查找
    } // 结束

    /**
     * 按名称找参数并转 JSON；找不到返回 null。
     */
    public static Map<String, Object> getJson(XuSessionStore store, String name) { // /api/preset op=get
        XuParams p = get(store, name); // 查找
        if (p == null) { // 没有
            return null; // 交给 Controller 转 404
        } // 结束
        Map<String, Object> o = new LinkedHashMap<>(); // 结果
        o.put("ok", true); // 成功
        o.put("name", name); // 名称
        o.put("params", p.toJson()); // 参数
        return o; // 返回
    } // 结束

    /**
     * 统一保存/删除的结果结构。
     */
    private static Map<String, Object> result(boolean ok, String message, XuSessionStore store) { // 结果
        Map<String, Object> o = new LinkedHashMap<>(); // 对象
        o.put("ok", ok); // 成败
        o.put("message", message == null ? "" : message); // 消息
        o.put("presets", store.listPresets()); // 新列表
        return o; // 返回
    } // 结束
} // 结束
