package xuvision; // 徐某把设置持久化放在同一个包里，像给暗房立一本值班日志

import android.content.Context; // 徐某用 Context 拿 SharedPreferences
import android.content.SharedPreferences; // Android 官方轻量键值存储

import java.util.ArrayList; // 最近文件列表
import java.util.List; // 列表接口

/**
 * XuSettingsData —— 持久化设置（作者：徐某）。
 * 徐某把主题、玻璃透明度、预览长边、线程数、撤销层数、导出参数、最近文件
 * 全塞进 SharedPreferences，键名统一以 xu_ 开头，清数据时一眼能认。
 */
public class XuSettingsData { // 设置数据

    /**
     * SharedPreferences 文件名。
     */
    public static final String PREF_NAME = "xu_vision_settings"; // 徐某的私有账本
    /**
     * 最近文件（最多保留 12 条）。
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
     * 预览长边（像素）。
     */
    public int previewEdge = 1400; // 预览
    /**
     * 渲染线程数（0=自动）。
     */
    public int threads = 0; // 线程
    /**
     * 撤销层数。
     */
    public int undoLevels = 60; // 撤销
    /**
     * 默认导出格式。
     */
    public String exportFormat = "jpg"; // 格式
    /**
     * 默认导出质量。
     */
    public int exportQuality = 95; // 质量

    /**
     * 读取设置；失败返回默认。
     */
    public static XuSettingsData load(Context context) { // 读设置
        XuSettingsData d = new XuSettingsData(); // 默认
        try { // 徐某用 try 兜住坏数据
            SharedPreferences sp = context.getSharedPreferences(PREF_NAME, Context.MODE_PRIVATE); // 打开账本
            d.theme = sp.getInt("xu_theme", d.theme); // 主题
            d.glassOpacity = sp.getInt("xu_glass_opacity", d.glassOpacity); // 玻璃
            d.previewEdge = sp.getInt("xu_preview_edge", d.previewEdge); // 预览
            d.threads = sp.getInt("xu_threads", d.threads); // 线程
            d.undoLevels = sp.getInt("xu_undo_levels", d.undoLevels); // 撤销
            d.exportFormat = sp.getString("xu_export_format", d.exportFormat); // 格式
            d.exportQuality = sp.getInt("xu_export_quality", d.exportQuality); // 质量
            String recentText = sp.getString("xu_recent", ""); // 最近文件用换行拼
            if (recentText != null && !recentText.isEmpty()) { // 有内容
                for (String line : recentText.split("\n")) { // 逐行
                    if (!line.trim().isEmpty()) { // 非空
                        d.recent.add(line.trim()); // 加入
                    } // 判断结束
                } // 循环结束
            } // 判断结束
        } catch (Exception ex) { // 读取失败
            XuLog.warn("读取设置失败，使用默认值：" + ex.getMessage()); // 失败不影响使用
        } // 异常结束
        return d; // 返回
    } // 读设置结束

    /**
     * 保存设置。
     */
    public void save(Context context) { // 存设置
        try { // 徐某用 try 兜住写入
            SharedPreferences sp = context.getSharedPreferences(PREF_NAME, Context.MODE_PRIVATE); // 打开账本
            SharedPreferences.Editor editor = sp.edit(); // 编辑器
            editor.putInt("xu_theme", theme); // 主题
            editor.putInt("xu_glass_opacity", glassOpacity); // 玻璃
            editor.putInt("xu_preview_edge", previewEdge); // 预览
            editor.putInt("xu_threads", threads); // 线程
            editor.putInt("xu_undo_levels", undoLevels); // 撤销
            editor.putString("xu_export_format", exportFormat == null ? "jpg" : exportFormat); // 格式
            editor.putInt("xu_export_quality", exportQuality); // 质量
            StringBuilder sb = new StringBuilder(); // 最近文件拼成文本
            for (String r : recent) { // 遍历
                if (r != null && !r.isEmpty()) { // 过滤空
                    sb.append(r).append('\n'); // 一行一条
                } // 判断结束
            } // 循环结束
            editor.putString("xu_recent", sb.toString()); // 写入
            editor.apply(); // 异步提交，不卡界面
        } catch (Exception ex) { // 保存失败
            XuLog.warn("保存设置失败：" + ex.getMessage()); // 失败不影响使用
        } // 异常结束
    } // 存设置结束

    /**
     * 把一条最近记录推到最前面，去重并限制 12 条。
     */
    public void pushRecent(String pathOrUri) { // 最近文件
        if (pathOrUri == null || pathOrUri.isEmpty()) { // 空
            return; // 不加
        } // 判断结束
        recent.remove(pathOrUri); // 去重
        recent.add(0, pathOrUri); // 放到最前
        while (recent.size() > 12) { // 限制条数
            recent.remove(recent.size() - 1); // 丢掉最老
        } // 循环结束
    } // 最近文件结束
} // 徐某合上账本，夜色更深了
