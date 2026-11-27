package xuvision.dto; // 导出结果 DTO：Service 产出字节与文件名，Controller 只负责写响应

/**
 * XuExportDto —— 一次导出的成品（作者：徐某）。
 * 徐某让 Service 不碰 HttpServletResponse：这里给出字节、MIME、文件名，
 * Controller 拿到后统一加 Content-Disposition 与 X-Xu-Bytes 头。
 */
public final class XuExportDto { // 纯数据

    /**
     * 成品字节。
     */
    private final byte[] bytes; // 图片、LUT 或 ZIP
    /**
     * 下载文件名。
     */
    private final String fileName; // 含扩展名
    /**
     * MIME 类型。
     */
    private final String mime; // 响应头
    /**
     * 是否打包 ZIP。
     */
    private final boolean zip; // 前端可据此提示

    /**
     * 构造：装齐四个字段。
     */
    public XuExportDto(byte[] bytes, String fileName, String mime, boolean zip) { // 徐某保持不可变
        this.bytes = bytes; // 字节
        this.fileName = fileName == null ? "export" : fileName; // 防空
        this.mime = mime == null ? "application/octet-stream" : mime; // 防空
        this.zip = zip; // 是否 ZIP
    } // 结束

    /**
     * 读取字节。
     */
    public byte[] getBytes() {
        return bytes;
    } // 写响应

    /**
     * 读取文件名。
     */
    public String getFileName() {
        return fileName;
    } // 下载头

    /**
     * 读取 MIME。
     */
    public String getMime() {
        return mime;
    } // 响应头

    /**
     * 是否 ZIP。
     */
    public boolean isZip() {
        return zip;
    } // 提示
} // 结束
