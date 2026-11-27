package xuvision.web; // 过滤器也住 web 包：徐某让它们只做协议层杂事，不碰算法

import java.io.IOException; // 过滤链异常

import jakarta.servlet.DispatcherType; // 派发类型
import jakarta.servlet.Filter; // 过滤器接口
import jakarta.servlet.FilterChain; // 链
import jakarta.servlet.FilterConfig; // 配置
import jakarta.servlet.ServletException; // Servlet 异常
import jakarta.servlet.ServletRequest; // 请求
import jakarta.servlet.ServletResponse; // 响应
import jakarta.servlet.annotation.WebFilter; // 注解式过滤器，v11 与 v10 的 web.xml 写法显式不同

/**
 * XuEncodingFilter —— 全站 UTF-8 编码过滤器（作者：徐某）。
 * 请求参数、JSON 响应、中文文件名都靠它统一；放在链条最前面，
 * 后面任何 Servlet 都不用再操心字符集。徐某把它写成最小实现：
 * 只设编码，不改内容类型，二进制响应仍然安全。
 */
@WebFilter(filterName = "XuEncodingFilter", urlPatterns = {"/*"}, dispatcherTypes = {DispatcherType.REQUEST, DispatcherType.FORWARD, DispatcherType.ERROR})
// 覆盖请求、转发与错误页
public class XuEncodingFilter implements Filter { // 实现规范接口

    /**
     * 初始化：没有可配置项，留空。
     */
    @Override // 覆写
    public void init(FilterConfig config) { // 生命周期
        // 徐某：编码固定 UTF-8，不需要外部参数
    } // 结束

    /**
     * 过滤：请求与响应都锁 UTF-8。
     */
    @Override // 覆写
    public void doFilter(ServletRequest req, ServletResponse resp, FilterChain chain) throws IOException, ServletException { // 核心
        if (req.getCharacterEncoding() == null) { // 请求未指定
            req.setCharacterEncoding("UTF-8"); // 统一 UTF-8
        } // 结束
        resp.setCharacterEncoding("UTF-8"); // 响应字符集
        chain.doFilter(req, resp); // 继续链条
    } // 结束

    /**
     * 销毁：无需清理。
     */
    @Override // 覆写
    public void destroy() { // 生命周期
        // 徐某：无资源可释放
    } // 结束
} // 结束
