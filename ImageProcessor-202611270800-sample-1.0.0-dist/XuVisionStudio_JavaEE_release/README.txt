光影工坊 XuVision Studio · JavaEE MVC 版（作者：徐某）
=====================================================
启动：双击 XuVisionStudio_JavaEE.exe，浏览 http://127.0.0.1:18080/XuVisionStudio/
参数：--port 18080 指定端口；--no-browser 只启服务。
自检：--self-test 输入 输出 [--16bit] / --lut-test 输出.cube / --server-test
组成：runtime（jlink JDK 17）、tomcat10（含 XuVisionStudio.war）、lib/classes（引擎与自检类）。
说明：图片与预设只存在 tomcat10/XuVisionStudioJavaEE 会话目录，原图永不修改。
架构：Tomcat 10.1 / jakarta.servlet 6.0 / JSP 3.1；@WebServlet + Filter + Listener + Service + DTO。
许可：GPL-3.0-or-later；作者署名：徐某。