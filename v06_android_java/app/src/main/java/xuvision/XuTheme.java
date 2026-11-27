package xuvision; // 徐某把八套配色收在同一个包里，像暗房墙上挂着的八块滤色片

import android.content.Context; // 徐某用 Context 算 dp
import android.graphics.Color; // 颜色工具
import android.graphics.drawable.GradientDrawable; // 圆角背景
import android.view.View; // 通用视图
import android.widget.TextView; // 文字

/**
 * XuTheme —— 8 套主题（作者：徐某）。
 * 桌面版用半透明玻璃与 DWM 模糊；Android 没有窗口模糊，徐某就用
 * 深色渐变 + 圆角 + 半透明面板还原同样的气质，八套名字一字不改。
 */
public final class XuTheme { // 徐某的调色盘

    /**
     * 八套主题名称，顺序与桌面版一致。
     */
    public static final String[] NAMES = { // 名字就是暗房的八种心情
            "透明浅玻璃", // 0
            "午夜深玻璃", // 1
            "简约浅玻璃", // 2
            "玫瑰晨光", // 3
            "森林翡翠", // 4
            "极简纯白", // 5
            "极简深空", // 6
            "蓝紫霓虹" // 7
    }; // 名称结束

    /**
     * 背景色。
     */
    public final int background; // 大背景
    /**
     * 面板色。
     */
    public final int panel; // 参数面板
    /**
     * 次级面板色。
     */
    public final int panelAlt; // 分组卡片
    /**
     * 强调色。
     */
    public final int accent; // 按钮与选中页签
    /**
     * 主文字色。
     */
    public final int text; // 正文
    /**
     * 次文字色。
     */
    public final int subtext; // 说明
    /**
     * 分隔线色。
     */
    public final int divider; // 分割线

    /**
     * 构造：一次把七种颜色排好。
     */
    private XuTheme(int background, int panel, int panelAlt, int accent, int text, int subtext, int divider) { // 构造
        this.background = background; // 背景
        this.panel = panel; // 面板
        this.panelAlt = panelAlt; // 次级面板
        this.accent = accent; // 强调
        this.text = text; // 主文字
        this.subtext = subtext; // 次文字
        this.divider = divider; // 分隔
    } // 构造结束

    /**
     * 按索引取主题；越界回到午夜深玻璃。
     */
    public static XuTheme byIndex(int index) { // 取主题
        switch (((index % 8) + 8) % 8) { // 徐某先归一化
            case 0:
                return new XuTheme(0xF2E9EEF5, 0xE6FFFFFF, 0xD9FFFFFF, 0xFF2F6FEB, 0xFF1B2430, 0xFF5B6675, 0x332F6FEB); // 透明浅玻璃
            case 2:
                return new XuTheme(0xFFF3F4F6, 0xFFFFFFFF, 0xFFFAFBFC, 0xFF2E7D5B, 0xFF20242A, 0xFF6B7280, 0x22000000); // 简约浅玻璃
            case 3:
                return new XuTheme(0xFF2A1B22, 0xFF3A2630, 0xFF472C38, 0xFFFF8FA3, 0xFFFCE9EF, 0xFFC9A9B5, 0x33FF8FA3); // 玫瑰晨光
            case 4:
                return new XuTheme(0xFF10201A, 0xFF173026, 0xFF1D3B2F, 0xFF6FE3A8, 0xFFE7F7EF, 0xFF9EC7B4, 0x336FE3A8); // 森林翡翠
            case 5:
                return new XuTheme(0xFFFFFFFF, 0xFFFFFFFF, 0xFFF5F5F5, 0xFF111111, 0xFF111111, 0xFF666666, 0x22000000); // 极简纯白
            case 6:
                return new XuTheme(0xFF05070A, 0xFF0D1117, 0xFF161B22, 0xFF58A6FF, 0xFFE6EDF3, 0xFF8B949E, 0x3358A6FF); // 极简深空
            case 7:
                return new XuTheme(0xFF120B2A, 0xFF1B1240, 0xFF261A55, 0xFFB388FF, 0xFFF0E9FF, 0xFFA99BD0, 0x55B388FF); // 蓝紫霓虹
            case 1:
            default:
                return new XuTheme(0xFF0B0E14, 0xFF121722, 0xFF1A2130, 0xFFF4C678, 0xFFE8EDF5, 0xFF93A0B4, 0x33F4C678); // 午夜深玻璃
        } // 分支结束
    } // 取主题结束

    /**
     * dp 转像素，徐某每次排版都要用。
     */
    public static int dp(Context context, float value) { // dp
        return Math.round(value * context.getResources().getDisplayMetrics().density); // 密度换算
    } // dp 结束

    /**
     * 生成圆角矩形背景，参数面板与按钮都靠它。
     */
    public static GradientDrawable roundRect(int fillColor, float radiusPx, int strokeColor, int strokeWidthPx) { // 圆角背景
        GradientDrawable drawable = new GradientDrawable(); // 新建
        drawable.setColor(fillColor); // 填充
        drawable.setCornerRadius(radiusPx); // 圆角
        if (strokeWidthPx > 0) { // 有描边
            drawable.setStroke(strokeWidthPx, strokeColor); // 描边
        } // 判断结束
        return drawable; // 返回
    } // 圆角结束

    /**
     * 把强调色画成一条细线，用于页签选中。
     */
    public static int blend(int base, int over, float ratio) { // 混色
        float r = ratio < 0 ? 0 : (ratio > 1 ? 1 : ratio); // 钳制
        int br = (base >> 16) & 0xFF; // 底色红
        int bg = (base >> 8) & 0xFF; // 底色绿
        int bb = base & 0xFF; // 底色蓝
        int or = (over >> 16) & 0xFF; // 覆盖红
        int og = (over >> 8) & 0xFF; // 覆盖绿
        int ob = over & 0xFF; // 覆盖蓝
        return Color.rgb((int) (br + (or - br) * r), (int) (bg + (og - bg) * r), (int) (bb + (ob - bb) * r)); // 线性混合
    } // 混色结束

    /**
     * 按玻璃不透明度返回新主题：只给面板与卡片加 alpha，让底色透出来。
     */
    public XuTheme withGlass(int opacity) { // 玻璃
        int alpha = Math.max(0, Math.min(100, opacity)) * 255 / 100; // 30..100 -> 0..255
        int panelColor = (alpha << 24) | (panel & 0x00FFFFFF); // 面板加 alpha
        int altColor = (alpha << 24) | (panelAlt & 0x00FFFFFF); // 卡片加 alpha
        return new XuTheme(background, panelColor, altColor, accent, text, subtext, divider); // 返回新主题
    } // 玻璃结束

    /**
     * 把一张面板卡片的样子一次性画好。
     */
    public void stylePanel(View view, Context context) { // 面板样式
        view.setBackground(roundRect(panel, dp(context, 14), divider, Math.max(1, dp(context, 0.6f)))); // 圆角半透明
    } // 面板结束

    /**
     * 把标题样式的文字一次设好。
     */
    public void styleTitle(TextView view) { // 标题
        view.setTextColor(text); // 主文字
        view.setTextSize(16f); // 字号
        view.setTypeface(android.graphics.Typeface.DEFAULT_BOLD); // 粗体
    } // 标题结束

    /**
     * 把说明文字样式一次设好。
     */
    public void styleHint(TextView view) { // 说明
        view.setTextColor(subtext); // 次文字
        view.setTextSize(12f); // 小字号
    } // 说明结束
} // 徐某收起调色盘，灯下的颜色刚好
