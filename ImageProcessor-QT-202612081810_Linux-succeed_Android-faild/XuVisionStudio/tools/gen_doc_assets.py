#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成文档插图：把透明窗口截图合成到漂亮的渐变背景上，并绘制架构图。"""
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS = os.path.join(os.path.dirname(ROOT), "docs_assets")
OUT_V1 = os.path.join(ROOT, "docs", "assets")
OUT_ZH = os.path.join(os.path.dirname(ROOT), "XuVisionStudio-ZH", "docs", "assets")
os.makedirs(OUT_V1, exist_ok=True)
os.makedirs(OUT_ZH, exist_ok=True)

FONT_ZH = "C:/Windows/Fonts/msyh.ttc"
FONT_ZH_BOLD = "C:/Windows/Fonts/msyhbd.ttc"
FONT_EN = "C:/Windows/Fonts/segoeui.ttf"


def font(path, size):
    try:
        return ImageFont.truetype(path, size)
    except Exception:
        return ImageFont.load_default()


def gradient(size, top, bottom):
    w, h = size
    img = Image.new("RGB", size, top)
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(top[i] * (1 - t) + bottom[i] * t) for i in range(3))
        d.line([(0, y), (w, y)], fill=c)
    return img


def add_glow(img, color, center, radius):
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    x, y = center
    d.ellipse([x - radius, y - radius, x + radius, y + radius], fill=color)
    layer = layer.filter(ImageFilter.GaussianBlur(radius // 2))
    img.alpha_composite(layer)


def composite_shot(shot_path, out_path, title=None):
    shot = Image.open(shot_path).convert("RGBA")
    # 自动裁掉完全透明的外圈
    bbox = shot.getbbox()
    if bbox:
        shot = shot.crop(bbox)
    max_w, max_h = 1360, 860
    scale = min(max_w / shot.width, max_h / shot.height, 1.0)
    if scale < 1.0:
        shot = shot.resize((int(shot.width * scale), int(shot.height * scale)), Image.LANCZOS)
    canvas = gradient((1600, 1000), (246, 250, 255), (198, 216, 238)).convert("RGBA")
    add_glow(canvas, (0, 190, 230, 55), (330, 220), 300)
    add_glow(canvas, (170, 130, 255, 50), (1320, 760), 330)
    # 阴影
    shadow = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    sd = ImageDraw.Draw(shadow)
    x = (canvas.width - shot.width) // 2
    y = (canvas.height - shot.height) // 2 + 10
    sd.rounded_rectangle([x - 12, y - 12, x + shot.width + 12, y + shot.height + 12], 26, fill=(0, 0, 0, 150))
    shadow = shadow.filter(ImageFilter.GaussianBlur(18))
    # 把窗口内部从阴影层擦掉，只保留外阴影；
    # 否则半透明玻璃面板会把阴影透出来，画面会发灰。
    sd2 = ImageDraw.Draw(shadow)
    sd2.rounded_rectangle([x + 10, y + 10, x + shot.width - 10, y + shot.height - 10],
                          18, fill=(0, 0, 0, 0))
    canvas.alpha_composite(shadow)
    canvas.alpha_composite(shot, (x, y))
    if title:
        d = ImageDraw.Draw(canvas)
        d.text((40, 28), title, font=font(FONT_ZH_BOLD, 34), fill=(245, 250, 255, 235))
    canvas.convert("RGB").save(out_path, quality=95)
    print("合成:", out_path)


def box(d, rect, fill, outline, radius=14):
    d.rounded_rectangle(rect, radius, fill=fill, outline=outline, width=2)


def arrow(d, start, end, color=(180, 210, 240, 220), width=3):
    d.line([start, end], fill=color, width=width)
    # 简单箭头
    import math
    ang = math.atan2(end[1] - start[1], end[0] - start[0])
    for s in (-0.5, 0.5):
        d.line([end, (end[0] - 14 * math.cos(ang + s), end[1] - 14 * math.sin(ang + s))], fill=color, width=width)


def architecture(lang):
    img = gradient((1600, 900), (16, 26, 42), (7, 12, 22)).convert("RGBA")
    d = ImageDraw.Draw(img)
    f_title = font(FONT_ZH_BOLD, 38)
    f_box = font(FONT_ZH_BOLD, 22)
    f_small = font(FONT_ZH, 18)
    f_en = font(FONT_EN, 16)
    titles = {
        "zh": "光影工坊 · 模块调用关系",
        "en": "XuVision Studio · Module Call Graph",
        "ja": "光影工坊 · モジュール呼び出し関係",
        "fr": "XuVision Studio · Architecture des modules",
        "ko": "광영공방 · 모듈 호출 관계",
        "de": "XuVision Studio · Modulaufrufe",
        "ru": "XuVision Studio · Связи модулей",
    }
    d.text((50, 34), titles.get(lang, titles["en"]), font=f_title, fill=(240, 248, 255, 240))

    c1 = (28, 48, 78, 235)
    c2 = (18, 64, 86, 235)
    c3 = (40, 40, 78, 235)
    outline = (120, 200, 240, 180)

    # 第一层：界面
    box(d, (60, 120, 420, 300), c1, outline)
    d.text((84, 138), "主窗口 MainWindow", font=f_box, fill=(255, 255, 255, 240))
    d.text((84, 176), "标题栏 / 玻璃主题 / 设置", font=f_small, fill=(210, 230, 245, 230))
    d.text((84, 204), "左侧参数面板（10 页签）", font=f_small, fill=(210, 230, 245, 230))
    d.text((84, 232), "查看器 / 直方图 / 曲线 / 胶片条", font=f_small, fill=(210, 230, 245, 230))
    d.text((84, 260), "撤销重做 / 拖放 / 快捷键", font=f_small, fill=(210, 230, 245, 230))

    box(d, (500, 120, 860, 300), c1, outline)
    d.text((524, 138), "参数集合 XuParams", font=f_box, fill=(255, 255, 255, 240))
    d.text((524, 176), "几何 / 白平衡 / 明暗 / 颜色 / 细节", font=f_small, fill=(210, 230, 245, 230))
    d.text((524, 204), "胶片 / 相纸 / 颗粒 / 光晕 / 暗角", font=f_small, fill=(210, 230, 245, 230))
    d.text((524, 232), "特效 / 视觉算法 / 水印 / 导出", font=f_small, fill=(210, 230, 245, 230))
    d.text((524, 260), "JSON 序列化 · 预设 · 撤销快照", font=f_small, fill=(210, 230, 245, 230))

    box(d, (940, 120, 1540, 300), c1, outline)
    d.text((964, 138), "文件与持久化", font=f_box, fill=(255, 255, 255, 240))
    d.text((964, 176), "xuLoadImage / LibRaw / 内嵌预览 / EXIF", font=f_small, fill=(210, 230, 245, 230))
    d.text((964, 204), "xuSaveImage / 8·16 位 TIFF / JPEG·PNG·BMP", font=f_small, fill=(210, 230, 245, 230))
    d.text((964, 232), "QSettings · 用户预设 · 最近文件 · 日志", font=f_small, fill=(210, 230, 245, 230))
    d.text((964, 260), "xuExportCubeLut（33³ .cube）", font=f_small, fill=(210, 230, 245, 230))

    # 第二层：引擎
    box(d, (60, 380, 940, 620), c2, outline)
    d.text((84, 398), "渲染引擎 XuEngine · 纯 CPU 多核并行 + SIMD 友好循环", font=f_box, fill=(255, 255, 255, 240))
    d.text((84, 440), "1 几何：旋转 / 翻转 / 校正 / 裁剪 / 缩放", font=f_small, fill=(215, 240, 250, 230))
    d.text((84, 470), "2 白平衡 → 曝光 → 胶片与相纸（特性曲线 · 矩阵 · 染色 · 预闪 · 滤镜）", font=f_small,
           fill=(215, 240, 250, 230))
    d.text((84, 500), "3 宽容度 / 对比遮罩 / 光晕 / 眩光 / 柔光镜 / 颗粒", font=f_small, fill=(215, 240, 250, 230))
    d.text((84, 530), "4 明暗 / 曲线 / HSL / 颜色平衡 / 分离色调", font=f_small, fill=(215, 240, 250, 230))
    d.text((84, 560), "5 清晰度 / 去雾 / 锐化 / 降噪 / 暗角 / 特效 / 视觉工具 / 水印", font=f_small,
           fill=(215, 240, 250, 230))
    d.text((84, 590), "6 色彩空间转换 → 输出缩放 → 预览缓存", font=f_small, fill=(215, 240, 250, 230))

    box(d, (1000, 380, 1540, 620), c2, outline)
    d.text((1024, 398), "图像算子 XuImageOps", font=f_box, fill=(255, 255, 255, 240))
    d.text((1024, 440), "盒式/高斯模糊 · 动感/径向模糊", font=f_small, fill=(215, 240, 250, 230))
    d.text((1024, 470), "曲线 LUT · HSL · 分离色调 · 颜色平衡", font=f_small, fill=(215, 240, 250, 230))
    d.text((1024, 500), "Sobel · 阈值 · 伪彩色 · 浮雕 · 素描", font=f_small, fill=(215, 240, 250, 230))
    d.text((1024, 530), "自动测光 · 灰世界白平衡 · 直方图", font=f_small, fill=(215, 240, 250, 230))
    d.text((1024, 560), "并行按行处理（QtConcurrent）", font=f_small, fill=(215, 240, 250, 230))
    d.text((1024, 590), "人脸定位 · 人脸增强", font=f_small, fill=(215, 240, 250, 230))

    # 第三层：批处理
    box(d, (60, 690, 1540, 830), c3, outline)
    d.text((84, 708), "批处理与导出流水线", font=f_box, fill=(255, 255, 255, 240))
    d.text((84, 748), "批量任务 XuBatchJob → 逐个 xuLoadImage → renderPipeline → xuBuildExportPath → xuSaveImage",
           font=f_small, fill=(225, 225, 250, 230))
    d.text((84, 780), "单张导出：导出对话框 → 全尺寸渲染 →（可选）16 位 TIFF →（可选）33³ .cube LUT", font=f_small,
           fill=(225, 225, 250, 230))

    # 箭头
    arrow(d, (420, 210), (500, 210))
    arrow(d, (860, 210), (940, 210))
    arrow(d, (240, 300), (240, 380))
    arrow(d, (760, 300), (760, 380))
    arrow(d, (700, 620), (700, 690))
    arrow(d, (1270, 620), (1270, 690))

    d.text((50, 850), "GUI → Params → Engine → ImageOps / Film / IO → Export", font=font(FONT_EN, 18),
           fill=(140, 175, 205, 220))
    out = os.path.join(ASSETS, "arch_%s.png" % lang)
    img.convert("RGB").save(out, quality=95)
    print("架构图:", out)


def main():
    composite_shot(os.path.join(ASSETS, "v1_main.png"), os.path.join(OUT_V1, "main.png"))
    composite_shot(os.path.join(ASSETS, "v1_film.png"), os.path.join(OUT_V1, "film.png"))
    composite_shot(os.path.join(ASSETS, "v1_about.png"), os.path.join(OUT_V1, "about.png"))
    composite_shot(os.path.join(ASSETS, "zh_main.png"), os.path.join(OUT_ZH, "main.png"))
    composite_shot(os.path.join(ASSETS, "zh_film.png"), os.path.join(OUT_ZH, "film.png"))
    composite_shot(os.path.join(ASSETS, "zh_about.png"), os.path.join(OUT_ZH, "about.png"))
    for lang in ("zh", "en", "ja", "fr", "ko", "de", "ru"):
        architecture(lang)
        for out_dir in (OUT_V1, OUT_ZH):
            src = os.path.join(ASSETS, "arch_%s.png" % lang)
            dst = os.path.join(out_dir, "arch_%s.png" % lang)
            Image.open(src).save(dst, quality=95)
    # 应用图标大图
    ico = Image.open(os.path.join(ROOT, "res", "app.ico")).convert("RGBA")
    ico = ico.resize((256, 256), Image.LANCZOS)
    ico.save(os.path.join(OUT_V1, "icon.png"))
    ico.save(os.path.join(OUT_ZH, "icon.png"))


if __name__ == "__main__":
    main()
