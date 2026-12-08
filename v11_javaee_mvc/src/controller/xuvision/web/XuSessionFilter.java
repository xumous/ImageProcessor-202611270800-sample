package xuvision.web; // 会话过滤器：徐某让每个浏览器都有独立暗房，互不串图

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
import jakarta.servlet.http.HttpSession; // 会话
import xuvision.model.XuLog; // 日志
import xuvision.model.XuSessionStore; // 会话仓库

/**
 * XuSessionFilter —— 会话保障过滤器（作者：徐某）。
 * v11 的会话不再只靠 Servlet 容器：过滤器主动确保 HttpSession 存在、
 * 设置 30 分钟超时，并把 id 交给 XuSessionStore 预热目录；
 * 同时在响应头放 X-Xu-Session，自检脚本能直接看到会话是否建立。
 */
@WebFilter(filterName = "XuSessionFilter", urlPatterns = {"/*"}, dispatcherTypes = {DispatcherType.REQUEST}) // 只拦外部请求
public class XuSessionFilter implements Filter { // 实现规范接口

    /**
     * 初始化：无参数。
     */
    @Override // 覆写
    public void init(FilterConfig config) { // 生命周期
        // 徐某：超时固定 30 分钟，与 web.xml 的 session-config 一致
    } // 结束

    /**
     * 过滤：确保会话并预热仓库。
     */
    @Override // 覆写
    public void doFilter(ServletRequest req, ServletResponse resp, FilterChain chain) throws IOException, ServletException { // 核心
        if (req instanceof HttpServletRequest && resp instanceof HttpServletResponse) { // 只处理 HTTP
            HttpServletRequest httpReq = (HttpServletRequest) req; // 转型
            HttpServletResponse httpResp = (HttpServletResponse) resp; // 转型
            HttpSession session = httpReq.getSession(true); // 没有就建
            session.setMaxInactiveInterval(1800); // 30 分钟
            try { // 预热可能失败，不能阻断页面
                XuSessionStore.get(session.getId()); // 建目录
            } catch (Exception ex) { // 磁盘异常
                XuLog.warn("会话目录预热失败：" + ex.getMessage()); // 只记日志
            } // 结束
            httpResp.setHeader("X-Xu-Session", session.getId()); // 自检可读
        } // 结束
        chain.doFilter(req, resp); // 继续
    } // 结束

    /**
     * 销毁：无资源。
     */
    @Override // 覆写
    public void destroy() { // 生命周期
        // 徐某：会话由容器回收
    } // 结束
} // 结束
