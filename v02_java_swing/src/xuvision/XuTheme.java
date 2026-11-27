package xuvision; // 徐某把主题配色也收进 xuvision，像在暗房里排好八组滤色片

import java.awt.Color;      // 颜色
import java.awt.Component;  // 组件基类
import java.awt.Container;  // 容器
import java.awt.Font;       // 字体
import javax.swing.JCheckBox;   // 复选框
import javax.swing.JComboBox;   // 下拉框
import javax.swing.JLabel;      // 标签
import javax.swing.JList;       // 列表
import javax.swing.JPanel;      // 面板
import javax.swing.JScrollPane; // 滚动面板
import javax.swing.JSlider;     // 滑块
import javax.swing.JTextArea;   // 多行文本
import javax.swing.JTextField;  // 单行文本
import javax.swing.border.EmptyBorder; // 空边框

/**
 * XuTheme —— 8 套主题的配色与统一应用（作者：徐某）。
 * 徐某把背景、面板、文字三组颜色排成表，切换主题时递归刷一遍控件，
 * 让直方图、曲线、页签、状态栏都跟着换衣服，绝不留下半张旧脸。
 */
public final class XuTheme { // 纯静态主题工具

    /**
     * 8 套主题名称，顺序与下拉框、设置完全一致。
     */
    public static final String[] NAMES = {
            "透明浅玻璃", "午夜深玻璃", "简约浅玻璃", "玫瑰晨光",
            "森林翡翠", "极简纯白", "极简深空", "蓝紫霓虹"
    }; // 徐某一个都不许少

    /**
     * 8 套窗口背景色。
     */
    private static final Color[] BACK = {
            new Color(238, 244, 250), new Color(20, 26, 36), new Color(244, 247, 251), new Color(252, 244, 247),
            new Color(18, 30, 26), new Color(250, 250, 252), new Color(24, 26, 30), new Color(22, 18, 34)
    }; // 背景

    /**
     * 8 套面板色。
     */
    private static final Color[] PANEL = {
            new Color(255, 255, 255), new Color(28, 34, 46), new Color(255, 255, 255), new Color(255, 250, 252),
            new Color(24, 40, 34), new Color(255, 255, 255), new Color(32, 34, 40), new Color(30, 24, 48)
    }; // 面板

    /**
     * 8 套文字色。
     */
    private static final Color[] TEXT = {
            new Color(32, 44, 60), new Color(232, 240, 250), new Color(33, 45, 58), new Color(52, 34, 40),
            new Color(232, 248, 240), new Color(32, 36, 42), new Color(230, 234, 240), new Color(225, 220, 255)
    }; // 文字

    /**
     * 当前主题索引。
     */
    public static int index = 1; // 默认午夜深玻璃

    /**
     * 私有构造。
     */
    private XuTheme() {
    }

    /**
     * 当前背景色。
     */
    public static Color back() { // 背景
        return BACK[clampIndex(index)]; // 取表
    }

    /**
     * 当前面板色。
     */
    public static Color panel() { // 面板
        return PANEL[clampIndex(index)]; // 取表
    }

    /**
     * 当前文字色。
     */
    public static Color text() { // 文字
        return TEXT[clampIndex(index)]; // 取表
    }

    /**
     * 强调色（标题蓝）。
     */
    public static Color accent() { // 强调
        return new Color(120, 190, 255); // 统一浅蓝
    }

    /**
     * 直方图/曲线背景色：浅色主题用亮底，其余用暗底。
     */
    public static Color graphBack() { // 图表底
        return clampIndex(index) == 5 ? new Color(245, 246, 250) : new Color(22, 26, 34); // 与 C# 一致
    }

    /**
     * 查看器背景色。
     */
    public static Color viewerBack() { // 查看器底
        return new Color(14, 16, 22); // 深色永远耐看
    }

    /**
     * 是否深色主题（用于页签与下拉的文字方向）。
     */
    public static boolean isDark() { // 深色判断
        int i = clampIndex(index); // 当前
        return i == 1 || i == 4 || i == 6 || i == 7; // 与 C# 的深色标题栏判断一致
    }

    /**
     * 统一字体：优先微软雅黑，没有就退回 Dialog。
     */
    public static Font font(int size, boolean bold) { // 字体工厂
        String family = "Microsoft YaHei"; // 徐某偏爱雅黑
        java.awt.GraphicsEnvironment ge = java.awt.GraphicsEnvironment.getLocalGraphicsEnvironment(); // 图形环境
        boolean found = false; // 是否找到
        for (String name : ge.getAvailableFontFamilyNames()) { // 遍历字体
            if (name.equalsIgnoreCase(family)) { // 命中
                found = true; // 标记
                break; // 结束
            }
        }
        Font f = new Font(found ? family : Font.DIALOG, bold ? Font.BOLD : Font.PLAIN, size); // 构造
        return f; // 返回
    }

    /**
     * 递归把主题刷到组件树；徐某把规则写得克制，避免覆盖自定义画的颜色。
     */
    public static void applyTo(Component c) { // 主题应用
        if (c instanceof JLabel) { // 标签
            JLabel label = (JLabel) c; // 转型
            if (!Boolean.TRUE.equals(label.getClientProperty("xu.accent"))) { // 非强调标题
                label.setForeground(text()); // 普通文字
            } else { // 强调标题
                label.setForeground(accent()); // 蓝色
            }
        } else if (c instanceof JCheckBox) { // 复选框
            JCheckBox box = (JCheckBox) c; // 转型
            box.setForeground(text()); // 文字
            box.setOpaque(false); // 透明底
        } else if (c instanceof JComboBox) { // 下拉
            JComboBox<?> combo = (JComboBox<?>) c; // 转型
            combo.setForeground(isDark() ? new Color(232, 240, 250) : new Color(30, 36, 46)); // 文字
            combo.setBackground(isDark() ? new Color(40, 48, 62) : Color.WHITE); // 背景
        } else if (c instanceof JTextField) { // 单行文本
            JTextField field = (JTextField) c; // 转型
            field.setForeground(isDark() ? new Color(235, 240, 250) : new Color(26, 32, 40)); // 文字
            field.setBackground(isDark() ? new Color(36, 42, 56) : Color.WHITE); // 背景
            field.setCaretColor(field.getForeground()); // 光标同色
        } else if (c instanceof JTextArea) { // 多行文本
            JTextArea area = (JTextArea) c; // 转型
            area.setForeground(isDark() ? new Color(235, 240, 250) : new Color(26, 32, 40)); // 文字
            area.setBackground(isDark() ? new Color(36, 42, 56) : Color.WHITE); // 背景
            area.setCaretColor(area.getForeground()); // 光标同色
        } else if (c instanceof JList) { // 列表
            JList<?> list = (JList<?>) c; // 转型
            list.setForeground(isDark() ? new Color(232, 240, 250) : new Color(30, 36, 46)); // 文字
            list.setBackground(isDark() ? new Color(20, 24, 32) : new Color(250, 251, 253)); // 背景
        } else if (c instanceof JSlider) { // 滑块
            c.setBackground(panel()); // 与面板同色
            ((JSlider) c).setOpaque(false); // 透明
        } else if (c instanceof JScrollPane) { // 滚动面板
            JScrollPane sp = (JScrollPane) c; // 转型
            sp.setBorder(null); // 去边框
            sp.getViewport().setBackground(panel()); // 视口同面板
        } else if (c instanceof JPanel) { // 面板
            JPanel p = (JPanel) c; // 转型
            if (!Boolean.TRUE.equals(p.getClientProperty("xu.dark"))) { // 非深色固定面板
                p.setBackground(panel()); // 与主题一致
            }
        }
        if (c instanceof Container) { // 容器
            for (Component child : ((Container) c).getComponents()) { // 递归子组件
                applyTo(child); // 逐个刷
            }
        }
    }

    /**
     * 内部：索引钳制。
     */
    private static int clampIndex(int i) { // 索引安全
        return i < 0 ? 0 : (i > 7 ? 7 : i); // 钳到 0..7
    }
}
