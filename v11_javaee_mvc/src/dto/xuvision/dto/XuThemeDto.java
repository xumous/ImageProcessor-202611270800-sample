package xuvision.dto; // 主题 DTO 同样住在 dto 包，View 只拿展示所需的最小字段

/**
 * XuThemeDto —— 八套玻璃主题中的一套（作者：徐某）。
 * id 对应 body[data-theme]，label 是下拉框里的中文名；
 * 徐某不让 JSP 里出现主题数组字面量，所有清单都由 Java 侧一次生成。
 */
public final class XuThemeDto { // 不可变对象

    /**
     * 主题 id：glass-light / glass-dark / …，CSS 变量按它切换。
     */
    private final String id; // 与 styles.css 的 [data-theme="…"] 对应
    /**
     * 主题中文名：透明浅玻璃 / 午夜深玻璃 / …。
     */
    private final String label; // 给摄影师读的名字

    /**
     * 构造：装好 id 与中文名。
     */
    public XuThemeDto(String id, String label) { // 构造即完成
        this.id = id == null ? "" : id; // 防空
        this.label = label == null ? "" : label; // 防空
    } // 结束

    /**
     * EL 读取 id。
     */
    public String getId() {
        return id;
    } // JavaBean getter

    /**
     * EL 读取中文名。
     */
    public String getLabel() {
        return label;
    } // JavaBean getter
} // 结束
