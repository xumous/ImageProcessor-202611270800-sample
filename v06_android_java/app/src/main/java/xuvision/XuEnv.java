package xuvision; // 徐某把运行环境的小管家安在 xuvision 包里，跟引擎做邻居

import android.content.Context; // 徐某需要 Context 才能拿到应用私有目录

import java.io.File; // 徐某用 File 描述目录，简单直白

/**
 * XuEnv —— Android 运行环境与目录约定（作者：徐某）。
 * 桌面版把设置写在 %APPDATA%，Android 没有这个环境变量，
 * 徐某就把预设、日志、缓存统统放进应用私有目录，卸载时一并将它们带走。
 */
public final class XuEnv { // 徐某的静态小管家

    /**
     * 应用上下文，徐某在 MainActivity.onCreate 里第一时间注入。
     */
    private static Context appContext; // 全局上下文，只存 applicationContext，避免泄漏 Activity

    /**
     * 私有构造：徐某把工具箱锁上，谁也别想 new 一个环境出来。
     */
    private XuEnv() {
    } // 空构造

    /**
     * 初始化：由 MainActivity 调用一次即可。
     */
    public static synchronized void init(Context context) { // 徐某的注入入口
        if (context != null) { // 防空
            appContext = context.getApplicationContext(); // 只保存应用级上下文，防止 Activity 泄漏
        } // 防空结束
    } // 初始化结束

    /**
     * 取应用上下文；未初始化时返回 null，调用方自行兜底。
     */
    public static Context context() { // 徐某的取值口
        return appContext; // 直接返回
    } // 取值结束

    /**
     * 应用私有根目录：/data/data/<包名>/files；没初始化时退回 java.io.tmpdir。
     */
    public static File appDir() { // 私有根目录
        if (appContext != null) { // 已初始化
            return appContext.getFilesDir(); // Android 私有文件目录
        } // 已初始化结束
        return new File(System.getProperty("java.io.tmpdir", ".")); // 兜底，至少能落盘
    } // 根目录结束

    /**
     * 用户预设目录：files/presets，徐某把配方钉在这面墙上。
     */
    public static File presetsDir() { // 预设目录
        File dir = new File(appDir(), "presets"); // 子目录
        if (!dir.exists()) { // 不存在
            dir.mkdirs(); // 建立
        } // 判断结束
        return dir; // 返回
    } // 预设目录结束

    /**
     * 日志目录：files/logs，徐某的值班簿。
     */
    public static File logsDir() { // 日志目录
        File dir = new File(appDir(), "logs"); // 子目录
        if (!dir.exists()) { // 不存在
            dir.mkdirs(); // 建立
        } // 判断结束
        return dir; // 返回
    } // 日志目录结束

    /**
     * 缓存目录：优先用系统 cacheDir，导出中间文件与图片水印副本放这里。
     */
    public static File cacheDir() { // 缓存目录
        if (appContext != null) { // 已初始化
            return appContext.getCacheDir(); // 系统缓存目录
        } // 已初始化结束
        return new File(appDir(), "cache"); // 兜底
    } // 缓存目录结束

    /**
     * 把 URI 的最后一段当文件名用，徐某取不到就写 image。
     */
    public static String displayName(String pathOrUri) { // 显示名
        if (pathOrUri == null || pathOrUri.isEmpty()) { // 空
            return "image"; // 兜底
        } // 空判断结束
        String s = pathOrUri.replace('\\', '/'); // 统一斜杠
        int slash = s.lastIndexOf('/'); // 最后斜杠
        String name = slash >= 0 ? s.substring(slash + 1) : s; // 取末段
        int query = name.indexOf('?'); // 有些 URI 带参数
        if (query > 0) { // 有参数
            name = name.substring(0, query); // 去掉参数
        } // 参数判断结束
        return name.isEmpty() ? "image" : name; // 防空
    } // 显示名结束
} // 徐某合上小管家，暗房的灯还亮着
