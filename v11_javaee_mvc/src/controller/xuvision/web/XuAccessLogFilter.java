package xuvision.web; // 访问日志过滤器：徐某想知道每一次预览到底花了多少毫秒

import java.io.IOException; // 过滤链异常

import jakarta.servlet.DispatcherType; // 派发类型
import jakarta.servlet.Filter; // 过滤器接口
import jakarta.servlet.FilterChain; // 链
import jakarta.servlet.FilterConfig; // 配置
import jakarta.servlet.ServletException; // 异常
import jakarta.servlet.ServletRequest; // 请求
import jakarta.servlet.ServletResponse; // 响应
import jakarta.servlet.annotation.WebFilter; // 注解
import jakarta.servlet.http.HttpServletRequest; // HTTP 请求
import jakarta.servlet.http.HttpServletResponse; // HTTP 响应
import xuvision.model.XuLog; // 统一日志

/**
 * XuAccessLogFilter —— API 访问日志过滤器（作者：徐某）。
 * 只记录 /api/*，避免静态资源刷屏；同时把耗时写进 X-Xu-Elapsed-Ms 响应头，
 * 浏览器开发者工具与自检脚本都能读到。异常照常向上抛，日志只负责留痕。
 */
@WebFilter(filterName = "XuAccessLogFilter", urlPatterns = {"/api/*"}, dispatcherTypes = {DispatcherType.REQUEST})
// 只关心接口
public class XuAccessLogFilter implements Filter { // 实现规范接口

    /**
     * 初始化：无参数。
     */
    @Override // 覆写
    public void init(FilterConfig config) { // 生命周期
        // 徐某：不读外部配置，保持零依赖
    } // 结束

    /**
     * 过滤：计时、调用、记录。
     */
    @Override // 覆写
    public void doFilter(ServletRequest req, ServletResponse resp, FilterChain chain) throws IOException, ServletException { // 核心
        long t0 = System.currentTimeMillis(); // 开始
        try { // 保证异常也能记录
            chain.doFilter(req, resp); // 继续
        } finally { // 收尾
            long ms = System.currentTimeMillis() - t0; // 耗时
            if (resp instanceof HttpServletResponse) { // HTTP 响应
                ((HttpServletResponse) resp).setHeader("X-Xu-Elapsed-Ms", String.valueOf(ms)); // 自检可读
            } // 结束
            if (req instanceof HttpServletRequest) { // HTTP 请求
                HttpServletRequest httpReq = (HttpServletRequest) req; // 转型
                int status = resp instanceof HttpServletResponse ? ((HttpServletResponse) resp).getStatus() : 0; // 状态码
                XuLog.info("API " + httpReq.getMethod() + " " + httpReq.getRequestURI() + " -> " + status + " (" + ms + " ms)"); // 一行日志
            } // 结束
        } // 结束
    } // 结束

    /**
     * 销毁：无资源。
     */
    @Override // 覆写
    public void destroy() { // 生命周期
        // 徐某：日志由 XuLog 自己管理
    } // 结束
} // 结束
