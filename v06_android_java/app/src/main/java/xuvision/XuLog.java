package xuvision; // 徐某把日志器放在包边上，像暗房门口那本谁都能翻的值班簿

import android.util.Log; // 徐某同时写一份到 logcat，调试时一拉就见

import java.io.File; // 文件
import java.io.FileOutputStream; // 追加输出
import java.nio.charset.StandardCharsets; // UTF-8
import java.time.LocalDateTime; // 时间戳
import java.time.format.DateTimeFormatter; // 格式化

/**
 * XuLog —— 极简日志（作者：徐某）。
 * Android 上日志落在 files/logs/xu_vision.log，同时镜像到 logcat；
 * 徐某不追求日志框架，只求出问题时有据可查，也不往任何公共目录乱写。
 */
public final class XuLog { // 纯静态

    /**
     * logcat 的统一标签，方便 adb logcat -s 过滤。
     */
    public static final String TAG = "XuVisionStudio"; // 徐某给自己的节目单

    /**
     * 私有构造。
     */
    private XuLog() {
    } // 徐某不许 new

    /**
     * 写一条信息日志。
     */
    public static void info(String message) { // 信息
        Log.i(TAG, message == null ? "" : message); // 先送 logcat
        append("INFO", message); // 再写文件
    } // 信息结束

    /**
     * 写一条警告日志。
     */
    public static void warn(String message) { // 警告
        Log.w(TAG, message == null ? "" : message); // logcat
        append("WARN", message); // 文件
    } // 警告结束

    /**
     * 写一条错误日志，带堆栈。
     */
    public static void error(String message, Throwable t) { // 错误
        StringBuilder sb = new StringBuilder(message == null ? "" : message); // 正文
        if (t != null) { // 有异常
            sb.append(" | ").append(t.toString()); // 异常类型
            for (StackTraceElement e : t.getStackTrace()) { // 栈帧
                sb.append("\n    at ").append(e.toString()); // 逐行
            } // 栈帧结束
            Log.e(TAG, sb.toString(), t); // logcat 带异常
        } else { // 无异常
            Log.e(TAG, sb.toString()); // logcat 仅正文
        } // 分支结束
        append("ERROR", sb.toString()); // 写文件
    } // 错误结束

    /**
     * 内部：追加一行；任何失败都静默，绝不让日志拖垮主程序。
     */
    private static void append(String level, String message) { // 追加
        try { // 徐某用 try 护住整段
            File file = new File(XuEnv.logsDir(), "xu_vision.log"); // 日志文件
            String line = LocalDateTime.now().format(DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss")) // 时间戳
                    + " [" + level + "] " + message + System.lineSeparator(); // 整行
            try (FileOutputStream fos = new FileOutputStream(file, true)) { // 追加模式
                fos.write(line.getBytes(StandardCharsets.UTF_8)); // 写 UTF-8
                fos.flush(); // 立即落盘
            } // 流关闭
        } catch (Exception ex) { // 日志失败
            Log.w(TAG, "日志写入失败：" + ex.getMessage()); // 只在 logcat 留一句
        } // 异常结束
    } // 追加结束

    /**
     * 返回日志文件对象，供设置页展示路径。
     */
    public static File logFile() { // 日志文件
        return new File(XuEnv.logsDir(), "xu_vision.log"); // 路径
    } // 结束
} // 徐某合上值班簿
