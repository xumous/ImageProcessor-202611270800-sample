# -*- coding: utf-8 -*-
# 生成仓颉版架构图（作者：徐某）
import os
from PIL import Image, ImageDraw, ImageFont

W, H = 1500, 880
img = Image.new('RGB', (W, H), (248, 250, 253))
d = ImageDraw.Draw(img)
font_path = r'C:\Windows\Fonts\msyh.ttc'
bold_path = r'C:\Windows\Fonts\msyhbd.ttc'
f_title = ImageFont.truetype(bold_path, 34)
f_sub = ImageFont.truetype(font_path, 18)
f_box = ImageFont.truetype(bold_path, 19)
f_small = ImageFont.truetype(font_path, 15)
f_tiny = ImageFont.truetype(font_path, 13)

ACCENT = (48, 110, 200)
DARK = (34, 48, 68)
GREY = (110, 126, 148)
LIGHT = (255, 255, 255)
SOFT = (228, 236, 247)


def box(x, y, w, h, title, lines, color=ACCENT):
    d.rounded_rectangle([x, y, x + w, y + h], radius=12, fill=LIGHT, outline=color, width=2)
    d.rectangle([x, y, x + w, y + 38], fill=color)
    d.rounded_rectangle([x, y, x + w, y + 38], radius=12, fill=color)
    d.text((x + 12, y + 8), title, font=f_box, fill=(255, 255, 255))
    ty = y + 48
    for line in lines:
        d.text((x + 12, ty), line, font=f_small, fill=DARK)
        ty += 22


def arrow(x1, y1, x2, y2, color=GREY):
    d.line([x1, y1, x2, y2], fill=color, width=2)
    # 箭头三角
    if abs(x2 - x1) >= abs(y2 - y1):
        s = 1 if x2 > x1 else -1
        d.polygon([(x2, y2), (x2 - 10 * s, y2 - 5), (x2 - 10 * s, y2 + 5)], fill=color)
    else:
        s = 1 if y2 > y1 else -1
        d.polygon([(x2, y2), (x2 - 5, y2 - 10 * s), (x2 + 5, y2 - 10 * s)], fill=color)


d.text((40, 26), '光影工坊 XuVision Studio · 仓颉版模块架构', font=f_title, fill=DARK)
d.text((42, 70), '浏览器前端（内嵌 HTML/CSS/JS） -> 仓颉 HTTP 服务 -> 纯仓颉算法层 -> GDI+ 编解码', font=f_sub, fill=GREY)
d.line([40, 100, W - 40, 100], fill=(210, 220, 234), width=2)

# 前端
box(40, 130, 300, 210, '前端界面 xu_page.cj', [
    '10 个参数页签 · 8 套主题',
    '查看器 / 缩放 / 对比分屏',
    '胶片条 · 直方图 · 曲线编辑器',
    '导出 / 批处理 / 设置 / 关于',
    '拖放 / 上传 / 快捷键'], (120, 120, 210))
# HTTP
box(390, 130, 280, 210, 'HTTP 服务 xu_ui.cj', [
    'std.net TcpServerSocket',
    'GET  /  /preview.png /thumb.png',
    'POST /api/open /render /export',
    'POST /api/preset /lut /batch',
    'POST /api/settings /wb /face'], ACCENT)
# 引擎
box(720, 130, 300, 210, '渲染引擎 xu_engine.cj', [
    '几何 → 白平衡 → 曝光 → 胶片',
    '空间效果 → 明暗/曲线 → 颜色',
    '细节 → 特效 → CV → 颗粒',
    '水印 → 色彩空间 → 缩放',
    '预设 / 设置 / LUT / 批处理'], (40, 150, 130))
# 编解码
box(1070, 130, 390, 210, '图像与编解码 xu_image.cj', [
    'GDI+ FFI：JPG/PNG/BMP/GIF/TIF/ICO',
    '手写 16 位 TIFF · 手写 ICO',
    'TGA / PNM 自解码 · RAW 内嵌 JPEG',
    'EXIF APP1 解析',
    '几何旋转 / 裁剪 / 缩放 / 水印'], (190, 120, 60))

# 第二层
box(40, 400, 300, 190, '参数 xu_params.cj', [
    '完整参数表（与规格逐字段）',
    'Fritsch-Carlson 单调曲线',
    '参数 JSON 读写',
    '内置 8 预设'], (60, 150, 170))
box(390, 400, 280, 190, '公共层 xu_common.cj', [
    '数学 / 颜色 / 哈希噪声',
    '迷你 JSON 解析器',
    '文件 / 路径 / 日志',
    'UTF-8 工具'], (90, 110, 170))
box(720, 400, 300, 190, '像素算子 xu_ops.cj', [
    '曝光 / 白平衡 / 亮度对比',
    '盒式 / 高斯 / 动感 / 径向模糊',
    '反锐化 / 双边降噪 / 去雾',
    'Sobel / 阈值 / 浮雕 / 素描',
    'HSL / 分离色调 / 色彩平衡'], (40, 150, 130))
box(1070, 400, 390, 190, '胶片库 xu_film.cj', [
    '15 款胶片 + 7 款相纸',
    '1025 点特性曲线',
    '色彩矩阵 / 染色 / 暖调',
    '预闪 / Y-M 滤镜 / EDR',
    '与 shared/data/films.json 对齐'], (190, 120, 60))

# 第三层：输出
box(1070, 660, 390, 150, '产物与验证', [
    'dist/XuVisionStudio_Cangjie.exe 单文件',
    '--self-test / --lut-test 无界面自检',
    '33³ .cube / 16 位 TIFF / ICO',
    '七语文档 + 真实截图'], (60, 150, 170))

# 箭头
arrow(340, 235, 390, 235)
arrow(670, 235, 720, 235)
arrow(1020, 235, 1070, 235)
arrow(190, 340, 190, 400)
arrow(530, 340, 530, 400)
arrow(870, 340, 870, 400)
arrow(1220, 340, 1220, 400)
arrow(1020, 490, 1070, 490)
arrow(1220, 590, 1220, 660, (120, 140, 170))

# 底部说明
d.text((42, 800), '编译：cjc -O2 --static … -L C:\\Windows\\System32 -l gdiplus；链接静态运行库，目标机零依赖。',
       font=f_small, fill=GREY)
d.text((42, 828), '作者：徐某   ·   GPL-3.0-or-later   ·   仓颉 1.2.1 (cjnative)', font=f_tiny, fill=(150, 162, 180))

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'arch.png')
img.save(out)
print('saved', out)
