package xuvision.model; // 徐某把设置持久化也放在同一个包里，像给暗房立一本值班日志

import java.io.File;                 // 文件
import java.nio.charset.StandardCharsets; // UTF-8
import java.nio.file.Files;          // 读写
import java.nio.file.Path;           // 路径
import java.nio.file.Paths;          // 构造路径
import java.util.ArrayList;          // 最近文件列表
import java.util.LinkedHashMap;      // 有序 JSON
import java.util.List;               // 列表接口
import java.util.Map;                // JSON 对象

/**
 * XuSettingsData —— 持久化设置（作者：徐某）。
 * 徐某把主题、玻璃透明度、预览长边、线程数、撤销层数、导出目录、窗口几何、
 * 最近文件全塞进一份 settings.json，放在 %APPDATA%\XuMou Studio\XuVisionStudio。
 */
public class XuSettingsData { // 设置数据

    /**
     * 最近文件。
     */
    public final List<String> recent = new ArrayList<>(); // 最近
    /**
     * 主题索引 0..7。
     */
    public int theme = 1; // 默认午夜深玻璃
    /**
     * 玻璃不透明度 30..100。
     */
    public int glassOpacity = 82; // 玻璃
    /**
     * 预览长边。
     */
    public int previewEdge = 1400; // 预览
    /**
     * 线程数（0=自动）。
     */
    public int threads = 0; // 线程
    /**
     * 撤销层数。
     */
    public int undoLevels = 60; // 撤销
    /**
     * 默认导出目录。
     */
    public String exportDir = ""; // 导出目录
    /**
     * 窗口宽。
     */
    public int windowWidth = 1360; // 宽
    /**
     * 窗口高。
     */
    public int windowHeight = 860; // 高

    /**
     * 内部：设置文件所在目录。
     */
    private static Path settingsDirectory() { // 设置目录
        String appData = System.getenv("APPDATA"); // 先看环境变量
        if (appData == null || appData.isEmpty()) { // 没有
            appData = System.getProperty("user.home"); // 兜底
        }
        Path dir = Paths.get(appData, "XuMou Studio", "XuVisionStudio"); // 目录
        try {
            Files.createDirectories(dir); // 创建
        } catch (Exception ex) {
            XuLog.warn("无法创建设置目录：" + dir + "，" + ex.getMessage()); // 记日志
        }
        return dir; // 返回
    }

    /**
     * 内部：设置文件路径。
     */
    private static Path settingsFile() { // 设置文件
        return settingsDirectory().resolve("settings.json"); // 文件名
    }

    /**
     * 读取设置；失败返回默认。
     */
    public static XuSettingsData load() { // 读设置
        XuSettingsData d = new XuSettingsData(); // 默认
        try {
            Path path = settingsFile(); // 路径
            if (!Files.exists(path)) { // 不存在
                return d; // 默认
            }
            Object node = XuJson.parse(new String(Files.readAllBytes(path), StandardCharsets.UTF_8)); // 解析
            if (!(node instanceof Map)) { // 非法
                return d; // 默认
            }
            @SuppressWarnings("unchecked") // 转型
            Map<String, Object> o = (Map<String, Object>) node; // 对象
            d.theme = getInt(o, "theme", d.theme); // 主题
            d.glassOpacity = getInt(o, "glassOpacity", d.glassOpacity); // 玻璃
            d.previewEdge = getInt(o, "previewEdge", d.previewEdge); // 预览
            d.threads = getInt(o, "threads", d.threads); // 线程
            d.undoLevels = getInt(o, "undoLevels", d.undoLevels); // 撤销
            d.exportDir = getString(o, "exportDir", d.exportDir); // 导出目录
            d.windowWidth = getInt(o, "windowWidth", d.windowWidth); // 窗口宽
            d.windowHeight = getInt(o, "windowHeight", d.windowHeight); // 窗口高
            Object recentObj = o.get("recent"); // 最近文件
            if (recentObj instanceof List) { // 是数组
                for (Object r : (List<?>) recentObj) { // 遍历
                    if (r instanceof String) { // 是字符串
                        d.recent.add((String) r); // 加入
                    }
                }
            }
        } catch (Exception ex) {
            XuLog.warn("读取设置失败，使用默认值：" + ex.getMessage()); // 失败不影响使用
        }
        return d; // 返回
    }

    /**
     * 内部：读整数字段。
     */
    private static int getInt(Map<String, Object> o, String key, int def) { // 容错读 int
        Object v = o.get(key); // 取值
        return v instanceof Number ? ((Number) v).intValue() : def; // 转换或默认
    }

    /**
     * 内部：读字符串字段。
     */
    private static String getString(Map<String, Object> o, String key, String def) { // 容错读字符串
        Object v = o.get(key); // 取值
        return v instanceof String ? (String) v : def; // 转换或默认
    }

    /**
     * 保存设置。
     */
    public void save() { // 存设置
        try {
            Map<String, Object> o = new LinkedHashMap<>(); // 根对象
            o.put("theme", theme); // 主题
            o.put("glassOpacity", glassOpacity); // 玻璃
            o.put("previewEdge", previewEdge); // 预览
            o.put("threads", threads); // 线程
            o.put("undoLevels", undoLevels); // 撤销
            o.put("exportDir", exportDir == null ? "" : exportDir); // 导出目录
            o.put("windowWidth", windowWidth); // 窗口宽
            o.put("windowHeight", windowHeight); // 窗口高
            List<Object> recentList = new ArrayList<>(); // 最近文件数组
            for (String r : recent) { // 遍历
                recentList.add(r); // 加入
            }
            o.put("recent", recentList); // 挂上
            Files.write(settingsFile(), XuJson.write(o, true).getBytes(StandardCharsets.UTF_8)); // 写
        } catch (Exception ex) {
            XuLog.warn("保存设置失败：" + ex.getMessage()); // 保存失败不影响使用
        }
    }
}
