# -*- coding: utf-8 -*-
# =============================================================================
# xu_engine.py —— 渲染引擎：参数表 → 最终图像（Python / tkinter 版）
# 作者：徐某
# 说明：预览与导出共用同一条流水线，保证“所见即所得”。顺序绝对不能乱：
#       几何 → 白平衡 → 曝光 → 胶片/空间 → 明暗/曲线 → 颜色 → 细节 → 特效
#       → 视觉工具 → 颗粒 → 水印 → 色彩空间 → 缩放。
#       徐某把这条顺序写在便签上贴在显示器边，谁打乱它他就跟谁急。
# =============================================================================

import datetime  # 文件名模板里的日期时间
import math  # 数学
import os  # 路径
import struct  # 手写 TIFF 需要二进制打包
from collections import deque  # 人脸连通域 BFS 队列
from PIL import Image, ImageDraw, ImageFont  # 水印绘制

import numpy as np  # 数组运算

from xu_bitmap import XuBitmap  # 图像容器
from xu_math import clamp, clamp_int, luma709_np, argb, a_of, r_of, g_of, b_of  # 公共数学
import xu_imageops as ops  # 像素算子
import xu_film as filmdb  # 胶片资料库


def apply_geometry(source, p):
    """几何变换：90° 旋转、翻转、任意角校正（自动裁透明角）、裁剪。"""
    image = source  # 当前图像
    if p.quarterTurns % 4 != 0:  # 90 度旋转
        image = image.rotate_quarter(p.quarterTurns)
    if p.flipH or p.flipV:  # 翻转
        image = image.flip(p.flipH, p.flipV)
    if abs(p.straighten) > 1e-6:  # 自由旋转并裁边
        image = image.rotate_free(p.straighten)
    if p.cropEnabled:  # 裁剪
        x = clamp(p.cropX, 0, 0.999)  # 左边界
        y = clamp(p.cropY, 0, 0.999)  # 上边界
        w = clamp(p.cropW, 0.001, 1 - x)  # 宽度
        h = clamp(p.cropH, 0.001, 1 - y)  # 高度
        sx = clamp_int(int(round(x * image.width)), 0, image.width - 1)  # 像素左
        sy = clamp_int(int(round(y * image.height)), 0, image.height - 1)  # 像素上
        sw = clamp_int(int(round(w * image.width)), 1, image.width - sx)  # 像素宽
        sh = clamp_int(int(round(h * image.height)), 1, image.height - sy)  # 像素高
        image = image.crop(sx, sy, sw, sh)  # 裁剪
    return image  # 返回


def apply_adjustments(source, p):
    """明暗/胶片/颜色/细节（Layer 2）。"""
    image = source  # 当前图
    if p.wbEnabled:  # 白平衡
        image = ops.apply_white_balance(image, p.temperature, p.tint, p.wbShiftR, p.wbShiftG, p.wbShiftB)
    if abs(p.exposure) > 1e-6:  # 曝光
        image = ops.apply_exposure(image, p.exposure)
    image = filmdb.apply(image, p)  # 胶片
    if p.sceneLatitudeEnabled:  # 宽容度
        image = ops.scene_latitude(image, p.sceneHighRoom, p.sceneShadowRoom, p.sceneRolloff)
    if p.lensBlur > 0:  # 镜头柔化
        image = ops.gaussian_blur(image, max(0.4, p.lensBlur * 0.15))
    if p.contrastMaskEnabled:  # 对比遮罩
        image = ops.contrast_mask(image, p.contrastMaskHighlights, p.contrastMaskShadows)
    if p.halationEnabled:  # 光晕
        image = ops.halation(image, p.halationAmount, p.halationScale, p.halationProtect)
    if p.glareEnabled:  # 眩光
        image = ops.glare(image, p.glareAmount, p.glareThreshold)
    if p.diffusionEnabled:  # 柔光镜
        image = ops.diffusion(image, p.diffusionType, p.diffusionStrength)
    image = ops.apply_brightness_contrast(image, p.brightness, p.contrast)  # 亮度对比
    image = ops.apply_highlights_shadows(image, p.highlights, p.shadows)  # 高光阴影
    need_lut = (abs(p.blackPoint) > 1e-6 or abs(p.whitePoint - 1) > 1e-6
                or abs(p.gamma - 1) > 1e-6 or abs(p.whites) > 1e-6 or abs(p.blacks) > 1e-6
                or p.curve.enabled)  # 是否需要合成 LUT
    if need_lut:  # 黑场/白场/伽马/曲线
        base_lut = []  # 基础映射
        for i in range(256):  # 逐级
            v = i / 255.0  # 归一
            v = (v - p.blackPoint) / max(1e-4, p.whitePoint - p.blackPoint)  # 黑白场
            v = clamp(v, 0, 1)  # 钳制
            v += (p.whites / 100.0) * 0.35 * v * v * v  # 白色色阶
            v += (p.blacks / 100.0) * 0.35 * (1 - v) * (1 - v) * (1 - v)  # 黑色色阶
            v = clamp(v, 0, 1)  # 再钳制
            if abs(p.gamma - 1) > 1e-6:  # 伽马
                v = v ** (1.0 / max(0.05, p.gamma))
            base_lut.append(clamp_int(int(round(v * 255.0)), 0, 255))  # 写表
        if p.curve.enabled:  # 曲线启用
            master = p.build_curve_lut(p.curve.rgb)  # 主曲线
            red = p.build_curve_lut(p.curve.red)  # 红曲线
            green = p.build_curve_lut(p.curve.green)  # 绿曲线
            blue = p.build_curve_lut(p.curve.blue)  # 蓝曲线
            red_lut = [red[master[base_lut[i]]] for i in range(256)]  # 红组合
            green_lut = [green[master[base_lut[i]]] for i in range(256)]  # 绿组合
            blue_lut = [blue[master[base_lut[i]]] for i in range(256)]  # 蓝组合
        else:  # 不启用曲线
            red_lut = list(base_lut)  # 红=基础
            green_lut = list(base_lut)  # 绿=基础
            blue_lut = list(base_lut)  # 蓝=基础
        image = ops.apply_channel_luts(image, red_lut, green_lut, blue_lut)  # 应用
    image = ops.apply_color_adjust(image, p.saturation, p.vibrance, p.hueShift)  # 饱和/色相
    any_hsl = any(abs(b.hue) > 1e-6 or abs(b.saturation) > 1e-6 or abs(b.luminance) > 1e-6 for b in p.hsl)  # 是否有 HSL
    if any_hsl:  # 八色区 HSL
        image = ops.apply_hsl_bands(image, [b.hue for b in p.hsl], [b.saturation for b in p.hsl],
                                    [b.luminance for b in p.hsl])
    balance_sum = (sum(abs(v) for v in p.colorBalanceShadow) + sum(abs(v) for v in p.colorBalanceMid)
                   + sum(abs(v) for v in p.colorBalanceHigh))  # 颜色平衡是否非零
    if balance_sum > 1e-6:  # 三色调平衡
        image = ops.apply_color_balance(image, p.colorBalanceShadow, p.colorBalanceMid, p.colorBalanceHigh)
    if p.splitToneEnabled:  # 分离色调
        image = ops.apply_split_tone(image, p.splitShadowHue, p.splitShadowSat,
                                     p.splitHighlightHue, p.splitHighlightSat, p.splitBalance)
    if abs(p.dehaze) > 1e-6:  # 去雾
        image = ops.dehaze(image, p.dehaze)
    if abs(p.clarity) > 1e-6:  # 清晰度
        image = ops.clarity(image, p.clarity, max(3, min(image.width, image.height) // 60))
    if abs(p.texture) > 1e-6:  # 纹理
        image = ops.unsharp_mask(image, 1.2, p.texture / 100.0, 0)
    if p.sharpenAmount > 0:  # 锐化
        image = ops.unsharp_mask(image, p.sharpenRadius, p.sharpenAmount / 100.0 * 1.5, p.sharpenThreshold)
    if p.denoiseLuma > 0 or p.denoiseChroma > 0:  # 降噪
        image = ops.denoise(image, p.denoiseLuma, p.denoiseChroma)
    if p.vignetteEnabled:  # 暗角
        image = ops.vignette(image, p.vignetteAmount, p.vignetteMidpoint, p.vignetteFeather)
    return image  # 返回


def apply_effects(source, p):
    """内置特效分发：0..13，与规格枚举完全一致。"""
    if p.effectType == 0:  # 无特效
        return source
    amount = clamp(p.effectAmount, 0, 100) / 100.0  # 强度
    t = int(p.effectType)  # 类型
    if t == 1:  # 高斯模糊
        return ops.gaussian_blur(source, max(0.5, p.effectRadius * amount * 3.0))
    if t == 2:  # 动感模糊
        return ops.motion_blur(source, p.effectAngle, int(max(2.0, p.effectRadius * amount * 4.0)))
    if t == 3:  # 径向模糊
        return ops.radial_blur(source, int(p.effectAmount))
    if t == 4:  # 像素化
        return ops.pixelate(source, int(max(2.0, p.pixelSize)))
    if t == 5:  # 色调分离
        return ops.posterize(source, p.posterizeLevels)
    if t == 6:  # 伪彩色
        return ops.pseudo_color(source)
    if t == 7:  # Sobel
        return ops.sobel_overlay(source, p.thresholdValue, 0.85) if p.sobelOverlay else ops.sobel(source)
    if t == 8:  # 二值化
        return ops.threshold_adaptive(source)[0] if p.thresholdAdaptive else ops.threshold_fixed(source,
                                                                                                 p.thresholdValue)
    if t == 9:  # 浮雕
        return ops.emboss(source)
    if t == 10:  # 柔光
        return ops.soft_glow(source, p.softGlowThreshold, p.effectAmount, max(2.0, p.effectRadius))
    if t == 11:  # 双色调
        return ops.duotone(source, p.duotoneShadow, p.duotoneHighlight)
    if t == 12:  # 素描
        return ops.sketch(source)
    if t == 13:  # 反色
        return ops.invert(source)
    return source  # 其它情况原样


def apply_cv_tools(source, p):
    """视觉工具：灰度、均值、伽马、函数变换、人脸增强；返回 (图, 人脸框)。"""
    face_rect = None  # 人脸区域初值
    image = source  # 当前图
    if not p.cvEnabled:  # 未启用
        return image, face_rect
    if p.cvUseGray:  # 灰度
        image = ops.to_grayscale(image, p.grayWeightR, p.grayWeightG, p.grayWeightB)
    if p.meanRadius > 0:  # 均值滤波
        image = ops.mean_filter(image, p.meanRadius)
    if abs(p.cvGamma - 1) > 1e-6:  # 伽马
        image = ops.apply_gamma(image, p.cvGamma)
    tf = int(p.cvToneFunction)  # 函数变换
    if tf == 0:  # 对数
        image = ops.tone_log(image, max(0.01, p.cvToneParam / 100.0))
    elif tf == 1:  # 反色
        image = ops.invert(image)
    elif tf == 2:  # 分段线性
        image = ops.contrast_stretch(image, p.cvToneParam)
    elif tf == 3:  # 色调分离
        image = ops.posterize(image, max(2, p.cvToneParam // 10))
    elif tf == 4:  # 伪彩色
        image = ops.pseudo_color(image)
    if p.faceDetectEnabled or p.faceEnhance:  # 人脸
        face = detect_largest_face(image)  # 检测
        face_rect = face  # 记录
        if p.faceEnhance and face and face[2] > 4 and face[3] > 4:  # 增强
            fx, fy, fw, fh = face  # 拆框
            region = image.crop(fx, fy, fw, fh)  # 抠脸
            region = ops.denoise(region, 28, 18)  # 轻柔降噪
            region = ops.soft_glow(region, 45, 18, max(2.0, fw / 30.0))  # 柔光
            double_blend(image, region, fx, fy, 0.85)  # 85% 混回
    return image, face_rect  # 返回


def double_blend(dst, patch, ox, oy, opacity):
    """把处理过的补丁按比例混回原图（原地修改 dst）。"""
    x0 = max(0, ox)  # 目标起始列
    y0 = max(0, oy)  # 目标起始行
    x1 = min(dst.width, ox + patch.width)  # 目标结束列
    y1 = min(dst.height, oy + patch.height)  # 目标结束行
    if x1 <= x0 or y1 <= y0:  # 完全越界
        return  # 什么都不做
    sub = patch.pixels[y0 - oy:y1 - oy, x0 - ox:x1 - ox, :3].astype(np.float32)  # 补丁区块
    base = dst.pixels[y0:y1, x0:x1, :3].astype(np.float32)  # 原区块
    dst.pixels[y0:y1, x0:x1, :3] = np.clip(np.round(sub * opacity + base * (1 - opacity)), 0, 255).astype(
        np.uint8)  # 混合写回


def detect_largest_face(image):
    """纯手写人脸定位：缩小图 → 肤色掩膜 → 连通域 → 按面积与长宽比打分。"""
    sw = min(160, image.width)  # 缩略宽
    sh = min(160, image.height)  # 缩略高
    small = image.resample(sw, sh)  # 缩小
    arr = small.pixels[..., :3].astype(np.float32)  # RGB
    r, g, b = arr[..., 0], arr[..., 1], arr[..., 2]  # 三通道
    cb = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b  # YCbCr 蓝差
    cr = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b  # YCbCr 红差
    mask = (cb >= 77) & (cb <= 127) & (cr >= 133) & (cr <= 173) & (r > 60) & (g > 30)  # 肤色
    visited = np.zeros((sh, sw), dtype=bool)  # 访问标记
    best = None  # 最佳框
    best_area = 0  # 最佳面积
    for sy in range(sh):  # 逐行
        for sx in range(sw):  # 逐列
            if not mask[sy, sx] or visited[sy, sx]:  # 跳过非肤色/已访问
                continue
            q = deque()  # BFS 队列
            q.append((sx, sy))  # 起点
            visited[sy, sx] = True  # 标记
            min_x, min_y, max_x, max_y = sx, sy, sx, sy  # 边界
            area = 0  # 面积
            while q:  # 连通域遍历
                cx, cy = q.popleft()  # 取点
                area += 1  # 计数
                min_x, max_x = min(min_x, cx), max(max_x, cx)  # 更新横向
                min_y, max_y = min(min_y, cy), max(max_y, cy)  # 更新纵向
                for dy in (-1, 0, 1):  # 8 邻域
                    for dx in (-1, 0, 1):  # 8 邻域
                        nx, ny = cx + dx, cy + dy  # 邻域坐标
                        if 0 <= nx < sw and 0 <= ny < sh and mask[ny, nx] and not visited[ny, nx]:  # 合法且未访问
                            visited[ny, nx] = True  # 标记
                            q.append((nx, ny))  # 入队
            ww = max_x - min_x + 1  # 宽
            hh = max_y - min_y + 1  # 高
            aspect = ww / max(1, hh)  # 长宽比
            if area > best_area and area > 40 and 0.45 < aspect < 1.3 and hh >= ww * 0.7:  # 打分
                best_area = area  # 更新面积
                best = (min_x, min_y, ww, hh)  # 更新框
    if best is None:  # 没找到
        return None  # 返回空
    scale_x = image.width // sw  # 横向比例
    scale_y = image.height // sh  # 纵向比例
    fx = best[0] * scale_x  # 放大 x
    fy = best[1] * scale_y  # 放大 y
    fw = best[2] * scale_x  # 放大宽
    fh = best[3] * scale_y  # 放大高
    fx = clamp_int(fx - fw // 10, 0, image.width - 1)  # 适度扩边
    fy = clamp_int(fy - fh // 10, 0, image.height - 1)  # 适度扩边
    fw = clamp_int(fw + fw // 5, 1, image.width - fx)  # 扩宽
    fh = clamp_int(fh + fh // 5, 1, image.height - fy)  # 扩高
    return fx, fy, fw, fh  # 返回框


def _font(family, pixel):
    """内部工具：按字体家族找 Windows 字体文件，找不到就退回默认字体。"""
    bold_map = {"Microsoft YaHei": ["msyhbd.ttc", "msyh.ttc"],  # 雅黑
                "SimHei": ["simhei.ttf"],  # 黑体
                "Arial": ["arialbd.ttf", "arial.ttf"]}  # 英文
    names = bold_map.get(family, [])  # 先按家族取候选
    names = names + ["msyhbd.ttc", "msyh.ttc", "simhei.ttf", "arialbd.ttf"]  # 再补通用候选
    for name in names:  # 逐个尝试
        path = os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "Fonts", name)  # 拼路径
        if os.path.exists(path):  # 存在就用
            try:  # 加载可能失败
                return ImageFont.truetype(path, int(pixel))
            except Exception:  # 失败继续
                continue
    return ImageFont.load_default()  # 全失败用默认字体


def apply_watermark(source, p):
    """水印：文字或图片，九宫格/平铺，旋转、边距、透明度。"""
    if not p.wmEnabled:  # 未启用
        return source
    has_text = bool((p.wmText or "").strip())  # 有文字
    wm_image = None  # 图片水印
    if p.wmImagePath and os.path.exists(p.wmImagePath):  # 路径有效
        try:  # 读图可能失败
            wm_image = XuBitmap.from_file(p.wmImagePath)
        except Exception:  # 忽略坏图
            wm_image = None
    if not has_text and wm_image is None:  # 没内容
        return source
    w, h = source.width, source.height  # 尺寸
    short_edge = max(1, min(w, h))  # 短边
    margin = int(p.wmMargin / 100.0 * short_edge)  # 边距
    opacity = clamp(p.wmOpacity / 100.0, 0, 1)  # 不透明度
    color_a = a_of(p.wmColor)  # 颜色里的 alpha
    alpha = clamp_int(int(255 * opacity * (color_a / 255.0)), 0, 255)  # 最终 alpha
    base = source.to_pil().convert("RGBA")  # 底图
    if has_text:  # 文字水印
        pixel = max(6, short_edge * p.wmSize / 100.0)  # 字号
        font = _font(p.wmFontFamily, pixel)  # 字体
        rgba = (r_of(p.wmColor), g_of(p.wmColor), b_of(p.wmColor), alpha)  # 颜色
        probe = ImageDraw.Draw(Image.new("RGBA", (1, 1)))  # 临时画笔量尺寸
        bbox = probe.textbbox((0, 0), p.wmText, font=font)  # 文字包围盒
        tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]  # 文字宽高
        if p.wmTile:  # 平铺
            span = int(math.sqrt(w * w + h * h))  # 对角线
            layer = Image.new("RGBA", (span * 2, span * 2), (0, 0, 0, 0))  # 大画布
            draw = ImageDraw.Draw(layer)  # 画笔
            step_x = int(tw) + short_edge // 18  # 水平间距
            step_y = int(th * 3)  # 垂直间距
            for ty in range(-span, span, max(1, step_y)):  # 逐行
                for tx in range(-span, span, max(1, step_x)):  # 逐列
                    draw.text((span + tx, span + ty), p.wmText, font=font, fill=rgba)  # 绘制
            if abs(p.wmRotation) > 1e-6:  # 有角度就旋转
                layer = layer.rotate(-p.wmRotation, resample=Image.BICUBIC, center=(span, span))  # Pillow 正角为逆时针
            crop = layer.crop((span - w // 2, span - h // 2, span - w // 2 + w, span - h // 2 + h))  # 取中心
            base.alpha_composite(crop)  # 合成
        else:  # 单点
            pad = max(4, int(pixel * 0.4))  # 内边距
            text_img = Image.new("RGBA", (max(1, tw + pad * 2), max(1, th + pad * 2)), (0, 0, 0, 0))  # 文字图
            td = ImageDraw.Draw(text_img)  # 画笔
            td.text((pad - bbox[0], pad - bbox[1]), p.wmText, font=font, fill=rgba)  # 绘制
            if abs(p.wmRotation) > 1e-6:  # 旋转
                text_img = text_img.rotate(-p.wmRotation, resample=Image.BICUBIC, expand=True)
            pos = int(p.wmPosition)  # 位置枚举
            x = margin  # 默认左
            y = margin  # 默认上
            if pos in (1, 4, 7):  # 水平居中
                x = (w - text_img.width) // 2
            elif pos in (2, 5, 8):  # 靠右
                x = w - text_img.width - margin
            if pos in (3, 4, 5):  # 垂直居中
                y = (h - text_img.height) // 2
            elif pos in (6, 7, 8):  # 靠下
                y = h - text_img.height - margin
            base.alpha_composite(text_img, (max(0, x), max(0, y)))  # 合成
    if wm_image is not None:  # 图片水印
        target_w = max(8, int(w * p.wmImageScale / 100.0))  # 目标宽
        target_h = max(1, int(wm_image.height * target_w / wm_image.width))  # 目标高
        scaled = wm_image.resample(target_w, target_h).to_pil()  # 缩放
        if opacity < 1.0:  # 应用不透明度
            arr = np.array(scaled, dtype=np.float32)  # 转数组
            arr[..., 3] *= opacity  # 乘 alpha
            scaled = Image.fromarray(np.clip(np.round(arr), 0, 255).astype(np.uint8), "RGBA")  # 转回
        pos = int(p.wmPosition)  # 位置
        x = margin  # 默认左
        y = margin  # 默认上
        if pos in (1, 4, 7):  # 居中
            x = (w - target_w) // 2
        elif pos in (2, 5, 8):  # 靠右
            x = w - target_w - margin
        if pos in (3, 4, 5):  # 垂直居中
            y = (h - target_h) // 2
        elif pos in (6, 7, 8):  # 靠下
            y = h - target_h - margin
        base.alpha_composite(scaled, (max(0, x), max(0, y)))  # 合成
    return XuBitmap.from_pil(base)  # 转回容器


def render_pipeline(source, p, preview=False):
    """完整流水线（预览与导出共用），返回 (图, 人脸框)。"""
    image = apply_geometry(source, p)  # 1 几何
    image = apply_adjustments(image, p)  # 2 明暗/胶片/颜色/细节
    image = apply_effects(image, p)  # 3 特效
    image, face_rect = apply_cv_tools(image, p)  # 4 视觉工具
    if p.grainEnabled:  # 5 颗粒
        image = ops.film_grain(image, p.grainAmount, p.grainSize, p.grainRoughness, p.grainColor)
    image = apply_watermark(image, p)  # 6 水印
    if p.colorSpace and p.colorSpace.lower() != "srgb":  # 7 色彩空间
        image = ops.convert_color_space(image, p.colorSpace)
    if p.resizeEnabled:  # 8 缩放
        tw, th = int(p.resizeWidth), int(p.resizeHeight)  # 目标
        if p.resizeKeepAspect:  # 保持比例
            if tw > 0 and th <= 0:  # 只给宽
                th = int(image.height * tw / image.width)
            elif th > 0 and tw <= 0:  # 只给高
                tw = int(image.width * th / image.height)
            elif tw > 0 and th > 0:  # 都给以宽为准
                th = int(image.height * tw / image.width)
        if tw > 0 or th > 0:  # 有效目标
            tw = tw if tw > 0 else image.width  # 宽兜底
            th = th if th > 0 else image.height  # 高兜底
            image = image.resample(tw, th)  # 缩放
    return image, face_rect  # 返回结果与人脸框


def export_cube_lut(p, path, size=33):
    """导出 33³ .cube LUT：只烘焙逐像素色彩变换，不烘焙空间效果。"""
    n = clamp_int(int(size), 2, 64)  # LUT 边长
    grid = XuBitmap(n * n, n)  # 网格图
    for b in range(n):  # 蓝外层
        for gg in range(n):  # 绿中层
            for r in range(n):  # 红内层（变化最快）
                vr = int(round(255.0 * r / (n - 1)))  # 红
                vg = int(round(255.0 * gg / (n - 1)))  # 绿
                vb = int(round(255.0 * b / (n - 1)))  # 蓝
                grid.pixels[gg, b * n + r] = (vr, vg, vb, 255)  # 写入网格
    q = p.clone()  # 只保留逐像素参数
    q.quarterTurns = 0  # 关几何
    q.straighten = 0.0  # 关角度
    q.flipH = False  # 关翻转
    q.flipV = False  # 关翻转
    q.cropEnabled = False  # 关裁剪
    q.resizeEnabled = False  # 关缩放
    q.grainEnabled = False  # 关颗粒
    q.halationEnabled = False  # 关光晕
    q.glareEnabled = False  # 关眩光
    q.diffusionEnabled = False  # 关柔光镜
    q.contrastMaskEnabled = False  # 关对比遮罩
    q.sceneLatitudeEnabled = False  # 关宽容度
    q.vignetteEnabled = False  # 关暗角
    q.lensBlur = 0.0  # 关镜头柔化
    q.sharpenAmount = 0.0  # 关锐化
    q.denoiseLuma = 0.0  # 关降噪
    q.denoiseChroma = 0.0  # 关降噪
    q.clarity = 0.0  # 关清晰度
    q.texture = 0.0  # 关纹理
    q.dehaze = 0.0  # 关去雾
    q.wmEnabled = False  # 关水印
    q.effectType = 0  # 关特效
    q.cvEnabled = False  # 关 CV
    q.colorSpace = "sRGB"  # 输出按 sRGB 烘焙
    rendered, _ = render_pipeline(grid, q, False)  # 跑管线
    try:  # 写文件可能失败
        lines = ['TITLE "XuVision Studio LUT"',  # 标题
                 "LUT_3D_SIZE %d" % n,  # 尺寸
                 "DOMAIN_MIN 0.0 0.0 0.0",  # 输入范围
                 "DOMAIN_MAX 1.0 1.0 1.0"]  # 输入范围
        for b in range(n):  # 蓝外层
            for gg in range(n):  # 绿中层
                for r in range(n):  # 红内层
                    pix = rendered.pixels[gg, b * n + r]  # 结果像素
                    lines.append("%.6f %.6f %.6f" % (pix[0] / 255.0, pix[1] / 255.0, pix[2] / 255.0))  # 三通道
        with open(path, "w", encoding="utf-8") as f:  # 文本写入
            f.write("\n".join(lines) + "\n")  # 换行结束
        return True, ""  # 成功
    except Exception as ex:  # 失败
        return False, str(ex)  # 返回错误


def save_tiff16(image, path):
    """手写 16 位未压缩 RGB TIFF（小端），保证导出不依赖第三方库。"""
    w, h = image.width, image.height  # 尺寸
    data_size = w * h * 3 * 2  # 数据字节数
    entries = 11  # IFD 条目数
    ifd_offset = 8  # IFD 偏移
    extra_offset = ifd_offset + 2 + entries * 12 + 4  # 附加数据起点
    bits_offset = extra_offset  # BitsPerSample 数组位置
    strip_offset = bits_offset + 6  # 像素数据起点
    with open(path, "wb") as f:  # 二进制写
        f.write(b"II")  # 小端标记
        f.write(struct.pack("<H", 42))  # TIFF 魔数
        f.write(struct.pack("<I", ifd_offset))  # IFD 偏移
        f.write(struct.pack("<H", entries))  # 条目数

        def entry(tag, typ, count, value):
            """写一个 IFD 条目（tag, type, count, value）。"""
            f.write(struct.pack("<HHI4s", tag, typ, count, struct.pack("<I", value)))  # 12 字节

        entry(256, 4, 1, w)  # 宽
        entry(257, 4, 1, h)  # 高
        entry(258, 3, 3, bits_offset)  # 每样本位数（三个 SHORT）
        entry(259, 3, 1, 1)  # 不压缩
        entry(262, 3, 1, 2)  # RGB
        entry(273, 4, 1, strip_offset)  # 数据偏移
        entry(277, 3, 1, 3)  # 三样本
        entry(278, 4, 1, h)  # 每带行数
        entry(279, 4, 1, data_size)  # 数据字节数
        entry(284, 3, 1, 1)  # 平面配置
        entry(274, 3, 1, 1)  # 方向：正常
        f.write(struct.pack("<I", 0))  # 下一个 IFD
        f.write(struct.pack("<HHH", 16, 16, 16))  # BitsPerSample
        rgb = image.pixels[..., :3].astype(np.uint16) * 257  # 8 位扩 16 位（v*257 恰好铺满）
        rows = rgb.reshape(-1, 3)  # 展平成像素行
        f.write(rows.astype("<u2").tobytes())  # 一次性写像素（小端）


def build_export_file_name(pattern, source_path, p, index):
    """按模板生成导出文件名：%name% %film% %paper% %date% %time% %index%。"""
    name = os.path.splitext(os.path.basename(source_path or "image"))[0]  # 原文件名
    film = filmdb.find_film(p.filmStock)  # 胶片
    paper = filmdb.find_print(p.printStock)  # 相纸
    result = pattern or "%name%"  # 模板兜底
    result = result.replace("%name%", name)  # 原名
    result = result.replace("%film%", film["id"] if film else "none")  # 胶片
    result = result.replace("%paper%", paper["id"] if paper else "none")  # 相纸
    now = datetime.datetime.now()  # 当前时间
    result = result.replace("%date%", now.strftime("%Y%m%d"))  # 日期
    result = result.replace("%time%", now.strftime("%H%M%S"))  # 时间
    result = result.replace("%index%", "%04d" % int(index))  # 序号
    return result  # 返回文件名（不含扩展名）
