package xuvision.web; // 应用生命周期监听器：徐某让 Tomcat 一启动就把暗房准备好

import java.nio.file.Files; // 建目录
import java.nio.file.Path; // 路径
import java.util.concurrent.ExecutorService; // 线程池
import java.util.concurrent.Executors; // 工厂
import java.util.concurrent.atomic.AtomicInteger; // 线程编号

import jakarta.servlet.ServletContext; // 上下文
import jakarta.servlet.ServletContextEvent; // 启动/停止事件
import jakarta.servlet.ServletContextListener; // 监听器接口
import jakarta.servlet.annotation.WebListener; // 注解式注册，替代 v10 的 web.xml listener 段
import xuvision.dto.XuViewDto; // 视图模型
import xuvision.model.XuLog; // 日志
import xuvision.model.XuSessionStore; // 会话仓库

/**
 * XuAppListener —— Jakarta EE 应用启动器（作者：徐某）。
 * 启动时做四件事：建公共目录、建导出线程池、构造 index.jsp 的视图 DTO、
 * 把版本写入 ServletContext；停止时关闭线程池。这样首页 JSP 只用纯 EL
 * 就能拿到 10 页签与 8 主题，不必引入 JSTL —— 这正是 v11 与 v10 的显式差异。
 */
@WebListener // 注解注册，无需 web.xml
public class XuAppListener implements ServletContextListener { // 实现监听器

    /**
     * 导出线程池：批量导出复用，避免每请求新建。
     */
    private ExecutorService pool; // 生命周期随应用

    /**
     * 启动：目录、线程池、视图模型。
     */
    @Override // 覆写
    public void contextInitialized(ServletContextEvent event) { // 应用启动
        ServletContext ctx = event.getServletContext(); // 上下文
        try { // 目录失败也不能让应用起不来
            Path base = XuSessionStore.baseDir(); // 公共根
            Files.createDirectories(base); // 根目录
            Files.createDirectories(base.resolve("presets")); // 全局预设目录（监听器初始化）
            Files.createDirectories(base.resolve("logs")); // 日志目录
            ctx.setAttribute("xuPresetDir", base.resolve("presets").toString()); // 暴露给管理脚本
            XuLog.info("公共目录就绪：" + base); // 留痕
        } catch (Exception ex) { // 磁盘异常
            XuLog.error("初始化公共目录失败", ex); // 记录
        } // 结束
        final AtomicInteger seq = new AtomicInteger(1); // 线程编号
        pool = Executors.newFixedThreadPool(2, r -> { // 两个线程足够 4 核机器
            Thread t = new Thread(r, "xu-export-" + seq.getAndIncrement()); // 命名线程
            t.setDaemon(true); // 不阻止 JVM 退出
            return t; // 返回
        }); // 结束
        ctx.setAttribute("xuPool", pool); // Controller 从这里取
        ctx.setAttribute("xuView", XuViewDto.create()); // JSP 纯 EL 渲染的视图模型
        ctx.setAttribute("xuVersion", "v11_javaee_mvc"); // 版本
        ctx.setAttribute("xuAuthor", "徐某"); // 署名
        XuLog.info("XuVision Studio JavaEE 启动完成：Jakarta Servlet " + ctx.getMajorVersion() + "." + ctx.getMinorVersion()); // 版本留痕
    } // 结束

    /**
     * 停止：关闭线程池。
     */
    @Override // 覆写
    public void contextDestroyed(ServletContextEvent event) { // 应用停止
        if (pool != null) { // 有池
            pool.shutdownNow(); // 立即停止
            XuLog.info("导出线程池已关闭"); // 留痕
        } // 结束
    } // 结束
} // 结束
