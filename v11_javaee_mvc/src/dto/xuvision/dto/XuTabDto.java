package xuvision.dto; // 徐某把视图数据装进 dto 包：JSP 只认 JavaBean，不碰算法也不碰 Servlet API

/**
 * XuTabDto —— 左侧暗房工作台的一个页签（作者：徐某）。
 * 徐某只用两个字段：id 给前端脚本定位，label 给摄影师看；
 * 这样 View 层既能用 EL 取中文名，也能让 JS 按 id 绑面板，职责分得干净。
 */
public final class XuTabDto { // 不可变的小对象，构造后只读

    /**
     * 页签 id：import/quick/film…，与 app.js 的面板 id 一一对应。
     */
    private final String id; // 英文标识，前端脚本靠它
    /**
     * 页签中文名：导入/快速/胶片…，与规格书逐字一致。
     */
    private final String label; // 界面显示文本

    /**
     * 构造：一次性把 id 与中文名装好。
     */
    public XuTabDto(String id, String label) { // 徐某喜欢构造即完成
        this.id = id == null ? "" : id; // 防空，避免 EL 输出 null
        this.label = label == null ? "" : label; // 防空，界面不出现 null 字样
    } // 结束

    /**
     * EL 读取 id：${tab.id}。
     */
    public String getId() {
        return id;
    } // JavaBean 规范，JSP EL 只认 getXxx

    /**
     * EL 读取中文名：${tab.label}。
     */
    public String getLabel() {
        return label;
    } // 只读，视图无法改数据
} // 结束
