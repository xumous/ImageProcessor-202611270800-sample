package xuvision.dto; // 页面骨架 DTO：徐某把 JSP 所需的全部静态清单一次算好，视图只做 EL 输出

import java.util.ArrayList; // 页签与主题都用列表
import java.util.Collections; // 对外返回只读视图，避免 JSP 误改
import java.util.List; // 列表接口

/**
 * XuViewDto —— index.jsp 的视图模型（作者：徐某）。
 * 与 v10 的 JSTL 方案显式不同：v11 由 ServletContextListener 在应用启动时
 * 构造本 DTO 并放进 ServletContext，JSP 只用 ${xuView.xxx} 纯 EL 渲染，
 * 不引入 taglib、不写 scriptlet。页签按钮、面板占位、主题选项的 HTML
 * 也在 Java 侧一次拼好，视图层连循环都不需要。
 */
public final class XuViewDto { // 应用级只读视图模型

    /**
     * 版本号：与目录、启动器、自检保持一致。
     */
    private final String version; // 关于对话框与日志引用
    /**
     * 作者署名：所有产物统一“徐某”。
     */
    private final String author; // 规格要求
    /**
     * 10 个页签的 DTO 列表，EL 也能遍历。
     */
    private final List<XuTabDto> tabs; // 供 ${xuView.tabs} 使用
    /**
     * 8 套主题的 DTO 列表。
     */
    private final List<XuThemeDto> themes; // 供 ${xuView.themes} 使用
    /**
     * 已拼好的页签按钮 HTML。
     */
    private final String tabButtonsHtml; // 纯 EL 直接输出
    /**
     * 已拼好的面板占位 HTML。
     */
    private final String tabPanelsHtml; // 纯 EL 直接输出
    /**
     * 已拼好的主题 option HTML。
     */
    private final String themeOptionsHtml; // 纯 EL 直接输出

    /**
     * 私有构造：只允许 create() 生成，保证字段一致。
     */
    private XuViewDto(String version, String author, List<XuTabDto> tabs, List<XuThemeDto> themes) { // 内部使用
        this.version = version; // 记录版本
        this.author = author; // 记录作者
        this.tabs = Collections.unmodifiableList(new ArrayList<>(tabs)); // 防御性复制
        this.themes = Collections.unmodifiableList(new ArrayList<>(themes)); // 防御性复制
        this.tabButtonsHtml = buildTabButtons(tabs); // 页签按钮
        this.tabPanelsHtml = buildTabPanels(tabs); // 面板占位
        this.themeOptionsHtml = buildThemeOptions(themes); // 主题选项
    } // 结束

    /**
     * 工厂：按规格书顺序生成 10 页签与 8 主题。
     */
    public static XuViewDto create() { // 监听器启动时调用一次
        String[] ids = {"import", "quick", "film", "tone", "color", "detail", "effects", "geometry", "cv", "presets"}; // 工作流顺序
        String[] labels = {"导入", "快速", "胶片", "明暗", "颜色", "细节", "特效", "几何", "视觉", "预设"}; // 中文名
        List<XuTabDto> tabs = new ArrayList<>(); // 页签列表
        for (int i = 0; i < ids.length; i++) { // 逐页签
            tabs.add(new XuTabDto(ids[i], labels[i])); // 装一个
        } // 结束
        String[] themeIds = {"glass-light", "glass-dark", "simple-light", "rose", "forest", "pure-white", "deep-space", "neon"}; // 8 主题 id
        String[] themeLabels = {"透明浅玻璃", "午夜深玻璃", "简约浅玻璃", "玫瑰晨光", "森林翡翠", "极简纯白", "极简深空", "蓝紫霓虹"}; // 中文名
        List<XuThemeDto> themes = new ArrayList<>(); // 主题列表
        for (int i = 0; i < themeIds.length; i++) { // 逐主题
            themes.add(new XuThemeDto(themeIds[i], themeLabels[i])); // 装一个
        } // 结束
        return new XuViewDto("v11_javaee_mvc", "徐某", tabs, themes); // 返回只读模型
    } // 结束

    /**
     * 拼页签按钮：结构必须与 app.js 的查询选择器一致。
     */
    private static String buildTabButtons(List<XuTabDto> tabs) { // 视图骨架
        StringBuilder sb = new StringBuilder(); // 结果缓冲
        for (int i = 0; i < tabs.size(); i++) { // 逐页签
            XuTabDto t = tabs.get(i); // 当前页签
            sb.append("<button class=\"tab").append(i == 0 ? " on" : "").append("\" data-tab=\"").append(t.getId()).append("\">").append(t.getLabel()).append("</button>"); // 第一个默认选中
        } // 结束
        return sb.toString(); // 返回 HTML
    } // 结束

    /**
     * 拼面板占位：id 与页签 id 一一对应。
     */
    private static String buildTabPanels(List<XuTabDto> tabs) { // 10 个容器
        StringBuilder sb = new StringBuilder(); // 结果缓冲
        for (int i = 0; i < tabs.size(); i++) { // 逐页签
            XuTabDto t = tabs.get(i); // 当前页签
            sb.append("<div class=\"panel").append(i == 0 ? " on" : "").append("\" id=\"panel-").append(t.getId()).append("\"></div>"); // 空面板由 JS 填充
        } // 结束
        return sb.toString(); // 返回 HTML
    } // 结束

    /**
     * 拼主题 option：值=id，文本=中文名。
     */
    private static String buildThemeOptions(List<XuThemeDto> themes) { // 下拉框
        StringBuilder sb = new StringBuilder(); // 结果缓冲
        for (XuThemeDto t : themes) { // 逐主题
            sb.append("<option value=\"").append(t.getId()).append("\">").append(t.getLabel()).append("</option>"); // 一项
        } // 结束
        return sb.toString(); // 返回 HTML
    } // 结束

    /**
     * EL 读取版本。
     */
    public String getVersion() {
        return version;
    } // JavaBean getter

    /**
     * EL 读取作者。
     */
    public String getAuthor() {
        return author;
    } // JavaBean getter

    /**
     * EL 读取页签列表。
     */
    public List<XuTabDto> getTabs() {
        return tabs;
    } // 只读列表

    /**
     * EL 读取主题列表。
     */
    public List<XuThemeDto> getThemes() {
        return themes;
    } // 只读列表

    /**
     * EL 读取页签按钮 HTML。
     */
    public String getTabButtonsHtml() {
        return tabButtonsHtml;
    } // 直接输出

    /**
     * EL 读取面板占位 HTML。
     */
    public String getTabPanelsHtml() {
        return tabPanelsHtml;
    } // 直接输出

    /**
     * EL 读取主题选项 HTML。
     */
    public String getThemeOptionsHtml() {
        return themeOptionsHtml;
    } // 直接输出
} // 结束
