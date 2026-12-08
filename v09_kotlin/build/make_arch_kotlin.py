# -*- coding: utf-8 -*-
# =============================================================================
# make_arch_kotlin.py —— 为 Kotlin 版绘制中文模块架构图（作者：徐某）
# 用法: python make_arch_kotlin.py <输出png>
# 不依赖 graphviz，直接用 PIL 画圆角框与箭头，离线可重复生成。
# =============================================================================
import math
import sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1] if len(sys.argv) > 1 else "arch.png"  # 输出文件

W, H = 1680, 1000  # 画布尺寸
img = Image.new("RGB", (W, H), (16, 20, 28))  # 深色底
d = ImageDraw.Draw(img)  # 画笔
font_path = r"C:\Windows\Fonts\msyh.ttc"  # 微软雅黑
try:
    title_font = ImageFont.truetype(font_path, 36)  # 标题字号
    box_font = ImageFont.truetype(font_path, 23)  # 框标题字号
    small_font = ImageFont.truetype(font_path, 18)  # 说明字号
    tiny_font = ImageFont.truetype(font_path, 16)  # 箭头标签字号
except Exception:
    title_font = box_font = small_font = tiny_font = ImageFont.load_default()

d.text((40, 24), "光影工坊 XuVision Studio · Kotlin 版模块与调用关系", fill=(130, 195, 255), font=title_font)
d.text((42, 70), "Kotlin 重写 UI 层（4 个 .kt） + 原样复用 Java 引擎（12 个 .java） + 原生启动器 + jlink 运行时",
       fill=(150, 180, 210), font=small_font)

# 每个框: (x0, y0, x1, y1, 标题, 说明行, 边框色)
boxes = [
    (60, 130, 430, 280, "入口 Main.kt", ["main(args)", "GUI / --self-test / --lut-test", "DPI 与全局异常日志"],
     (110, 190, 255)),
    (500, 130, 1040, 280, "主窗口 XuMainFrame.kt",
     ["菜单 + 工具栏 + 10 页签", "查看器 / 胶片条 / 撤销重做", "拖放 / 剪贴板 / 快捷键 / 最近文件"], (255, 190, 110)),
    (1110, 130, 1600, 280, "对话框 XuDialogs.kt",
     ["关于 / 首选项 / 导出", "批处理 SwingWorker + 进度日志", "输入框 prompt"], (170, 230, 200)),
    (60, 340, 520, 510, "自绘控件 XuWidgets.kt",
     ["SliderRow / CheckRow / ComboRow", "直方图 / 四通道曲线编辑器", "Viewer（缩放/平移/对比/吸管）/ Filmstrip"],
     (200, 160, 255)),
    (560, 340, 820, 510, "主题 XuTheme.java", ["8 套配色", "递归换肤 applyTo", "字体工厂"], (230, 220, 130)),
    (860, 340, 1180, 510, "参数 XuParams.java",
     ["全部参数 public 字段", "Fritsch-Carlson 单调曲线", "JSON 序列化 / 深拷贝"], (255, 140, 170)),
    (
        1220, 340, 1600, 510, "设置与预设", ["XuSettingsData.java", "XuPresets.java", "%APPDATA% / JSON"],
        (140, 220, 255)),
    (60, 570, 520, 740, "像素算子 XuImageOps.java",
     ["曝光/白平衡/曲线/HSL", "模糊/锐化/降噪/去雾", "13 种特效 / 直方图 / 色彩空间"], (255, 190, 110)),
    (560, 570, 940, 740, "渲染引擎 XuEngine.java",
     ["几何→调整→特效→CV→颗粒", "→水印→色彩空间→缩放", "水印 / 人脸 / 33³ LUT / 16 位 TIFF"], (120, 240, 170)),
    (980, 570, 1260, 740, "胶片库 XuFilm.java", ["15 款胶片 + 7 款相纸", "矩阵 + 特性曲线", "颗粒/光晕/眩光/柔光镜"],
     (255, 140, 170)),
    (1300, 570, 1600, 740, "位图与 RAW", ["XuBitmap.java", "XuRaw.java", "内嵌最大 JPEG 兜底"], (140, 220, 255)),
    (60, 800, 360, 940, "JSON 与日志", ["XuJson.java", "XuLog.java", "%USERPROFILE%\\XuVisionStudio\\logs"],
     (230, 220, 130)),
    (400, 800, 980, 940, "发布链",
     ["launcher/Launcher.cs（两段）", "dist 启动器 → release 启动器", "jlink runtime + app jar（胖 jar 含 kotlin-stdlib）"],
     (170, 230, 200)),
    (1020, 800, 1600, 940, "最终产物 dist/",
     ["XuVisionStudio_Kotlin.exe", "XuVisionStudio_Kotlin_release/", "runtime + app/…Kotlin.jar"], (110, 190, 255)),
]

for (x0, y0, x1, y1, head, lines, color) in boxes:  # 逐框绘制
    d.rounded_rectangle([x0, y0, x1, y1], radius=16, fill=(27, 34, 48), outline=color, width=3)
    d.text((x0 + 20, y0 + 14), head, fill=(240, 246, 255), font=box_font)
    for i, line in enumerate(lines):
        d.text((x0 + 20, y0 + 52 + i * 27), line, fill=(178, 200, 224), font=small_font)


def arrow(p1, p2, label="", bend=0):  # 画箭头与标签
    d.line([p1, p2], fill=(150, 175, 200), width=3)
    x1, y1 = p1
    x2, y2 = p2
    ang = math.atan2(y2 - y1, x2 - x1)
    L = 16
    d.polygon([(x2, y2),
               (x2 - L * math.cos(ang - 0.42), y2 - L * math.sin(ang - 0.42)),
               (x2 - L * math.cos(ang + 0.42), y2 - L * math.sin(ang + 0.42))], fill=(150, 175, 200))
    if label:
        mx, my = (x1 + x2) / 2, (y1 + y2) / 2
        d.text((mx - 26, my - 22 + bend), label, fill=(196, 214, 232), font=tiny_font)


arrow((430, 205), (500, 205), "创建窗口")
arrow((500, 240), (430, 240), "状态回写", 18)
arrow((1040, 205), (1110, 205), "弹出")
arrow((280, 280), (280, 340), "组合控件")
arrow((510, 425), (560, 425), "取配色")
arrow((1040, 260), (1010, 340), "读写参数")
arrow((860, 425), (860, 570), "参数快照")
arrow((560, 655), (520, 655), "调用算子")
arrow((940, 655), (980, 655), "查胶片")
arrow((560, 700), (520, 700), "读写像素", 18)
arrow((1260, 700), (1300, 700), "位图")
arrow((1180, 450), (1220, 450), "保存/恢复")
arrow((280, 510), (280, 570), "参数页调用", 12)
arrow((300, 740), (300, 800), "落盘日志", 10)
arrow((690, 740), (690, 800), "打包")
arrow((980, 870), (1020, 870), "发布")

d.text((42, 950), "说明：Kotlin 只重写 UI 与入口；像素算法、胶片资料、参数表、JSON、日志仍由 Java 引擎提供。",
       fill=(140, 165, 190), font=tiny_font)
d.text((42, 974), "二者通过 JVM 字节码直接互操作；构建与自检命令见 README。",
       fill=(140, 165, 190), font=tiny_font)

img.save(OUT)
print("saved", OUT)
