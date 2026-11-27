package xuvision.model; // 徐某把日志器放在最边上，像暗房门口那本谁都能翻的值班簿

import java.io.File;                // 文件
import java.nio.charset.StandardCharsets; // UTF-8
import java.nio.file.Files;         // 读写
import java.nio.file.Path;          // 路径
import java.nio.file.Paths;         // 构造路径
import java.nio.file.StandardOpenOption; // 追加模式
import java.time.LocalDateTime;     // 时间戳
import java.time.format.DateTimeFormatter; // 格式化

/**
 * XuLog —— 极简日志（作者：徐某）。
 * 日志路径：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log。
 * 徐某不追求日志框架，只求出问题时有据可查，且绝不写系统目录。
 */
public final class XuLog { // 纯静态

    /**
     * 私有构造。
     */
    private XuLog() {
    }

    /**
     * 内部：日志文件路径。
     */
    private static Path logFile() { // 日志文件
        Path dir = Paths.get(System.getProperty("user.home"), "XuVisionStudio", "logs"); // 目录
        try {
            Files.createDirectories(dir); // 创建
        } catch (Exception ex) {
            // 目录都建不了就只好作罢，徐某不因日志失败拖垮主程序
        }
        return dir.resolve("xu_vision.log"); // 文件名
    }

    /**
     * 写一条信息日志。
     */
    public static void info(String message) { // 信息
        append("INFO", message); // 追加
    }

    /**
     * 写一条警告日志。
     */
    public static void warn(String message) { // 警告
        append("WARN", message); // 追加
    }

    /**
     * 写一条错误日志。
     */
    public static void error(String message, Throwable t) { // 错误
        StringBuilder sb = new StringBuilder(message == null ? "" : message); // 正文
        if (t != null) { // 有异常
            sb.append(" | ").append(t.toString()); // 异常类型
            for (StackTraceElement e : t.getStackTrace()) { // 栈帧
                sb.append("\n    at ").append(e.toString()); // 逐行
            }
        }
        append("ERROR", sb.toString()); // 追加
    }

    /**
     * 内部：追加一行。
     */
    private static void append(String level, String message) { // 追加
        try {
            String line = LocalDateTime.now().format(DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss")) // 时间
                    + " [" + level + "] " + message + System.lineSeparator(); // 整行
            Files.write(logFile(), line.getBytes(StandardCharsets.UTF_8),
                    StandardOpenOption.CREATE, StandardOpenOption.APPEND); // 追加写
        } catch (Exception ex) {
            // 日志本身失败就静默，徐某绝不让写日志把程序带沟里
        }
    }
}
