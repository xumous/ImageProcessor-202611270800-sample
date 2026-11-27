# -*- coding: utf-8 -*-
# make_arch_v10.py —— 生成 v10 JSP MVC 架构图（作者：徐某）
import sys
from PIL import Image, ImageDraw, ImageFont

out = sys.argv[1] if len(sys.argv) > 1 else "docs/assets/arch.png"
W, H = 1500, 940
img = Image.new("RGB", (W, H), (13, 19, 29))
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


d.text((40, 26), "光影工坊 XuVision Studio · JSP MVC 架构（作者：徐某）", fill=(130, 195, 255), font=title_font)

# View 层
box(40, 120, 430, 330, (121, 184, 255), "View 视图层（JSP + JSTL/EL）", [
    "index.jsp：10 页签 / 直方图 / 曲线 / 胶片条",
    "app.js：参数控件、撤销、曲线、缩放、快捷键",
    "styles.css：8 套主题、三栏布局、玻璃效果",
    "只渲染与收集参数，不含像素算法",
])
# 流水线
box(40, 400, 430, 700, (180, 160, 255), "渲染流水线（预览与导出共用）", [
    "1 几何：旋转/翻转/扶正/裁剪",
    "2 白平衡 + 曝光 + 胶片 + 空间质感",
    "3 明暗 / 黑白场 / 曲线 LUT",
    "4 颜色：饱和/HSL/平衡/分离色调",
    "5 细节：去雾/清晰/锐化/降噪/暗角",
    "6 特效 0..13 → CV → 颗粒 → 水印",
    "7 色彩空间 → 输出缩放 → 编码",
])

# Controller 层
box(560, 120, 1030, 330, (244, 198, 120), "Controller 控制器层（Servlet）", [
    "XuApiServlet：/api/upload /preview /export",
    "     /preset /state /batch /image /meta /autowb",
    "XuSessionStore：会话参数、上传、预设、最近文件",
    "XuSelfTest：--self-test / --lut-test 无界面自检",
])
# Model 层
box(560, 400, 1030, 700, (111, 224, 163), "Model 模型层（逐行注释的引擎）", [
    "XuParams：全部参数 + JSON + 单调三次曲线",
    "XuEngine：几何→白平衡→曝光→胶片→明暗→颜色",
    "     →细节→特效→CV→颗粒→水印→色彩空间→缩放",
    "XuImageOps：曝光/模糊/锐化/降噪/HSL/暗角/直方图",
    "XuFilm：15 胶片 + 7 相纸；XuBitmap/XuRaw：解码",
    "XuJson / XuPresets / XuLog：JSON、预设、日志",
])

# Tomcat 容器
d.rounded_rectangle([530, 92, 1060, 730], radius=24, outline=(120, 140, 180), width=2)
d.text((545, 98), "Apache Tomcat 9.0.98（WAR: XuVisionStudio.war）", fill=(150, 170, 200), font=tiny_font)

# 运行时数据
box(1080, 120, 1462, 330, (255, 140, 200), "会话数据（catalina.base 内）", [
    "sessions/<id>/uploads 原图与缓存",
    "sessions/<id>/exports 批量导出",
    "sessions/<id>/presets 用户预设 JSON",
    "原图永不修改，只操作参数表",
], tiny_font)

# 启动器
box(1080, 400, 1462, 560, (110, 231, 255), "原生启动器（C# EXE）", [
    "带 app.ico，选空闲端口",
    "改写 server.xml 后启动 Tomcat",
    "健康检查通过 → 打开浏览器",
    "转发三种自检参数",
], tiny_font)

arrow(430, 200, 560, 200, "")
arrow(560, 300, 430, 300, "")
arrow(795, 330, 795, 400, "调用")
arrow(1030, 220, 1080, 220, "读写")
arrow(1030, 480, 1080, 480, "启动")

# 底部说明
d.text((40, 750), "分层原则：View 只做展示与交互；Controller 只做协议与调度；Model 只做参数与像素算法。",
       fill=(160, 180, 210), font=small_font)
d.text((40, 790), "自检：--self-test 跑完整管线；--lut-test 烘焙 33³ .cube；--server-test 做真实 HTTP 往返。",
       fill=(160, 180, 210), font=small_font)
d.text((40, 830), "作者：徐某 · 版本：v10_jsp_mvc · 许可：GPL-3.0-or-later", fill=(160, 180, 210), font=small_font)

img.save(out)
print("ARCH_OK", out)
