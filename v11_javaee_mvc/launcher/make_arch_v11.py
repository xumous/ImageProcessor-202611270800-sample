# -*- coding: utf-8 -*-
# make_arch_v11.py —— 生成 v11 Jakarta EE MVC 架构图（作者：徐某），所有标注为中文
import sys
from PIL import Image, ImageDraw, ImageFont

out = sys.argv[1] if len(sys.argv) > 1 else "docs/assets/arch.png"
W, H = 1600, 1080
img = Image.new("RGB", (W, H), (12, 18, 28))
d = ImageDraw.Draw(img)
try:
    title_font = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 34)
    box_font = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 22)
    small_font = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 17)
    tiny_font = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 15)
except Exception:
    title_font = box_font = small_font = tiny_font = ImageFont.load_default()


def box(x0, y0, x1, y1, color, title, lines, font=None):
    d.rounded_rectangle([x0, y0, x1, y1], radius=18, fill=(22, 30, 44), outline=color, width=3)
    d.text((x0 + 18, y0 + 12), title, fill=color, font=box_font)
    y = y0 + 48
    for line in lines:
        d.text((x0 + 18, y), line, fill=(196, 212, 232), font=(font or small_font))
        y += 25


def arrow(x0, y0, x1, y1, label):
    d.line([x0, y0, x1, y1], fill=(140, 180, 230), width=3)
    d.polygon([(x1, y1), (x1 - 10, y1 - 6), (x1 - 6, y1 - 12)], fill=(140, 180, 230))
    if label:
        tw = d.textlength(label, font=tiny_font)
        d.text(((x0 + x1) / 2 - tw / 2, (y0 + y1) / 2 - 26), label, fill=(244, 198, 120), font=tiny_font)


d.text((40, 24), "光影工坊 XuVision Studio · v11 Jakarta EE MVC 架构（作者：徐某）", fill=(130, 195, 255), font=title_font)

# View 层
box(40, 115, 440, 330, (121, 184, 255), "View 视图层（JSP 3.1 + 纯 EL）", [
    "index.jsp：${xuView.tabButtonsHtml} 渲染 10 页签",
    "无 JSTL / 无 scriptlet，DTO 由监听器注入",
    "app.js：控件、撤销栈、曲线、缩放、快捷键",
    "styles.css：8 套 CSS 变量主题与玻璃布局",
])
# 流水线
box(40, 395, 440, 700, (180, 160, 255), "渲染流水线（预览与导出共用）", [
    "1 几何：旋转/翻转/扶正/裁剪",
    "2 白平衡 + 曝光 + 胶片 + 空间质感",
    "3 明暗 / 黑白场 / 曲线 LUT",
    "4 颜色：饱和/HSL/平衡/分离色调",
    "5 细节：去雾/清晰/锐化/降噪/暗角",
    "6 特效 0..13 → CV → 颗粒 → 水印",
    "7 色彩空间 → 输出缩放 → 编码",
])

# Controller 层
box(560, 115, 1050, 355, (244, 198, 120), "Controller 控制器层（@WebServlet）", [
    "XuApiServlet：upload/preview/export/preset",
    "     /state/batch/image/meta/autowb/health",
    "XuEncodingFilter · XuSessionFilter · XuAccessLogFilter",
    "XuAppListener：目录 + 线程池 + XuViewDto",
    "XuSelfTest：--self-test / --lut-test",
])
# Service 层
box(560, 395, 1050, 610, (110, 231, 255), "Service 业务层（v11 新增）", [
    "XuRenderService：解码 → 管线 → 直方图 → DTO",
    "XuExportService：JPG/PNG/BMP/TIFF16/ICO/.cube",
    "     批量导出 + 手写 ZIP + 16 位 TIFF",
    "XuPresetService：保存/删除/导入/导出/取参数",
])
# Model 层
box(560, 650, 1050, 900, (111, 224, 163), "Model 模型层（逐行注释的引擎）", [
    "XuParams：全部参数 + JSON + 单调三次曲线",
    "XuEngine：几何→白平衡→曝光→胶片→明暗→颜色",
    "XuImageOps：曝光/模糊/锐化/降噪/HSL/暗角/直方图",
    "XuFilm：15 胶片 + 7 相纸；XuBitmap/XuRaw：解码",
    "XuSessionStore：会话上传/缓存/预设；XuJson/XuLog",
])

# 容器框
d.rounded_rectangle([530, 86, 1080, 930], radius=24, outline=(120, 140, 180), width=2)
d.text((545, 92), "Apache Tomcat 10.1.62 · jakarta.servlet 6.0 · WAR: XuVisionStudio.war", fill=(150, 170, 200),
       font=tiny_font)

# 运行时数据
box(1130, 115, 1560, 355, (255, 140, 200), "会话数据（catalina.base 内）", [
    "XuVisionStudioJavaEE/sessions/<id>/uploads",
    "  exports 批量成品 · presets 用户预设 JSON",
    "XuVisionStudioJavaEE/presets 全局预设目录",
    "原图永不修改，只操作参数表",
], tiny_font)

# 启动器
box(1130, 395, 1560, 610, (110, 231, 255), "原生启动器（C# EXE）", [
    "带 app.ico，jlink 运行时 + Tomcat 10",
    "自动选端口 → 改写 server.xml → 启动",
    "健康检查 /api/health 通过后开浏览器",
    "--port / --no-browser / 三种自检参数",
], tiny_font)

# 与 v10 的差异
box(1130, 650, 1560, 900, (255, 196, 120), "与 v10（Tomcat 9 + javax）的差异", [
    "命名空间：javax.* → jakarta.*",
    "映射：web.xml → @WebServlet + @MultipartConfig",
    "横切：Filter ×3 + ServletContextListener",
    "分层：新增 Service 与 DTO，View 去 JSTL",
    "容器：Tomcat 9.0.98 → Tomcat 10.1.62",
], tiny_font)

arrow(440, 200, 560, 200, "HTTP")
arrow(560, 300, 440, 300, "JSON/JPEG")
arrow(805, 355, 805, 395, "调用")
arrow(805, 610, 805, 650, "调用")
arrow(1050, 220, 1130, 220, "读写")
arrow(1050, 500, 1130, 500, "启动")

d.text((40, 930), "分层原则：View 只展示；Controller 只做协议；Service 组合业务；Model 只做参数与像素算法。",
       fill=(160, 180, 210), font=small_font)
d.text((40, 970), "自检：--self-test 跑完整管线；--lut-test 烘焙 33³ .cube；--server-test 做真实 HTTP 往返。",
       fill=(160, 180, 210), font=small_font)
d.text((40, 1010), "作者：徐某 · 版本：v11_javaee_mvc · 许可：GPL-3.0-or-later", fill=(160, 180, 210), font=small_font)

img.save(out)
print("ARCH_OK", out)
