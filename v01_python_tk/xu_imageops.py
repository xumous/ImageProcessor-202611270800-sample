# -*- coding: utf-8 -*-
# =============================================================================
# xu_imageops.py —— 手写像素算子库（Python / numpy 版）
# 作者：徐某
# 说明：本文件的每个算法都是伊照着 C# 参考实现逐行翻译的，没有调用 OpenCV；
#       循环全部向量化，公式与系数保持一字不差。徐某在每个函数开头都写了“在做什么”，
#       免得以后自己回头看时，只记得深夜写代码时的咖啡味，忘了公式。
#       所有函数输入输出都是 XuBitmap，内部只改 RGB，alpha 原样保留（除明确说明外）。
# =============================================================================

import math  # 标量数学
import numpy as np  # 向量化运算

from xu_bitmap import XuBitmap  # 图像容器
from xu_math import (clamp, clamp_int, luma709_np, smoothstep, srgb_to_linear,  # 公共数学
                     linear_to_srgb, kelvin_to_rgb, hsv_to_rgb_np, rgb_to_hsv_np,
                     noise_hash_np, invert3x3, argb, a_of, r_of, g_of, b_of)


class XuHistogram:
    """直方图数据：RGB + 亮度四条 256 桶曲线。"""

    def __init__(self):
        """构造：空桶，最大计数至少为 1，方便绘图归一化。"""
        self.red = np.zeros(256, dtype=np.int64)  # 红通道计数
        self.green = np.zeros(256, dtype=np.int64)  # 绿通道计数
        self.blue = np.zeros(256, dtype=np.int64)  # 蓝通道计数
        self.luma = np.zeros(256, dtype=np.int64)  # 亮度计数
        self.max_count = 1  # 最大计数


def _rgb_f(bmp):
    """内部工具：取 RGB 浮点数组（形状 H×W×3），避免到处写 astype。"""
    return bmp.pixels[..., :3].astype(np.float32)  # 转 float32，防止 uint8 溢出


def _write_rgb(dst, rgb):
    """内部工具：把浮点 RGB 写回容器并钳制到 0..255。"""
    dst.pixels[..., :3] = np.clip(np.round(rgb), 0, 255).astype(np.uint8)  # 四舍五入后写回
    return dst  # 返回容器方便链式调用


def _luma01(rgb):
    """内部工具：按 Rec.709 求亮度，输入 0..1 浮点数组。"""
    return (0.2126 * rgb[..., 0] + 0.7152 * rgb[..., 1] + 0.0722 * rgb[..., 2])  # 同式不同值域


# ---------------------------------------------------------------------
# 基础工具
# ---------------------------------------------------------------------

def apply_channel_luts(src, lr, lg, lb):
    """应用三条 256 项通道 LUT（一次遍历完成三通道映射）。"""
    dst = src.clone()  # 复制，保留 alpha
    r = np.asarray(lr, dtype=np.uint8)  # 红表
    g = np.asarray(lg, dtype=np.uint8)  # 绿表
    b = np.asarray(lb, dtype=np.uint8)  # 蓝表
    dst.pixels[..., 0] = r[src.pixels[..., 0].astype(np.intp)]  # 查表红
    dst.pixels[..., 1] = g[src.pixels[..., 1].astype(np.intp)]  # 查表绿
    dst.pixels[..., 2] = b[src.pixels[..., 2].astype(np.intp)]  # 查表蓝
    return dst  # 返回结果


def apply_exposure(src, ev):
    """曝光补偿：在线性光空间乘 2^EV，再编码回 sRGB。"""
    if abs(ev) < 1e-6:  # 无需处理
        return src.clone()  # 原样复制
    gain = 2.0 ** float(ev)  # 线性增益
    lut = []  # 单通道表
    for i in range(256):  # 构建 256 项
        linear = srgb_to_linear(i / 255.0) * gain  # 线性光乘增益
        lut.append(int(round(clamp(linear_to_srgb(linear), 0, 1) * 255)))  # 编码回 sRGB
    return apply_channel_luts(src, lut, lut, lut)  # 应用


def apply_brightness_contrast(src, brightness, contrast):
    """亮度/对比度：围绕 0.5 中灰线性拉伸，再叠加亮度偏移。"""
    b = float(brightness) / 100.0  # 亮度归一
    c = 1.0 + float(contrast) / 100.0  # 对比系数
    lut = []  # 表
    for i in range(256):  # 构建
        v = i / 255.0  # 归一
        v = (v - 0.5) * c + 0.5 + b * 0.5  # 公式
        lut.append(clamp_int(int(round(v * 255.0)), 0, 255))  # 转字节
    return apply_channel_luts(src, lut, lut, lut)  # 应用


def apply_highlights_shadows(src, highlights, shadows):
    """高光/阴影恢复：按亮度掩膜分别加/减。"""
    if abs(highlights) < 1e-6 and abs(shadows) < 1e-6:  # 无需
        return src.clone()  # 复制
    dst = src.clone()  # 结果
    rgb = _rgb_f(src) / 255.0  # 归一 RGB
    hi = float(highlights) / 100.0  # 高光系数
    sh = float(shadows) / 100.0  # 阴影系数
    luma = _luma01(rgb)  # 亮度
    delta = hi * luma * luma * 0.45 + sh * (1 - luma) * (1 - luma) * 0.45  # 增量公式
    _write_rgb(dst, (rgb + delta[..., None]) * 255.0)  # 三通道同加
    return dst  # 返回


def apply_white_balance(src, temperature, tint, shift_r, shift_g, shift_b):
    """白平衡：以 6500K 为基准算三通道增益，叠加色调与微调。"""
    base_r, base_g, base_b = kelvin_to_rgb(6500.0)  # 基准白点
    t_r, t_g, t_b = kelvin_to_rgb(temperature)  # 目标白点
    gain_r = base_r / t_r if t_r > 1e-4 else 4.0  # 红增益
    gain_g = base_g / t_g if t_g > 1e-4 else 4.0  # 绿增益
    gain_b = base_b / t_b if t_b > 1e-4 else 4.0  # 蓝增益
    gain_g *= 1.0 / (1.0 + float(tint) / 200.0)  # 色调：正=洋红
    gain_r *= math.exp(float(shift_r) / 100.0)  # 红微调
    gain_g *= math.exp(float(shift_g) / 100.0)  # 绿微调
    gain_b *= math.exp(float(shift_b) / 100.0)  # 蓝微调
    gain_r = clamp(gain_r, 0.2, 5.0)  # 限制
    gain_g = clamp(gain_g, 0.2, 5.0)  # 限制
    gain_b = clamp(gain_b, 0.2, 5.0)  # 限制
    rgb = _rgb_f(src) / 255.0  # 归一
    rgb[..., 0] *= gain_r  # 红乘增益
    rgb[..., 1] *= gain_g  # 绿乘增益
    rgb[..., 2] *= gain_b  # 蓝乘增益
    return _write_rgb(src.clone(), rgb * 255.0)  # 写回


def apply_color_adjust(src, saturation, vibrance, hue_shift):
    """饱和度/自然饱和度/色相偏移：低饱和区域自然饱和度增强更多。"""
    if abs(saturation) < 1e-6 and abs(vibrance) < 1e-6 and abs(hue_shift) < 1e-6:  # 无需
        return src.clone()  # 复制
    rgb = _rgb_f(src) / 255.0  # 归一
    if abs(hue_shift) > 1e-6:  # 色相旋转
        h, s, v = rgb_to_hsv_np(rgb)  # 转 HSV
        h = (h + float(hue_shift) + 360.0) % 360.0  # 旋转
        rgb = hsv_to_rgb_np(h, s, v)  # 转回
    sat_factor = 1.0 + float(saturation) / 100.0  # 饱和系数
    vib_factor = float(vibrance) / 100.0  # 自然饱和系数
    luma = _luma01(rgb)  # 亮度
    for ch in range(3):  # 三通道
        rgb[..., ch] = luma + (rgb[..., ch] - luma) * sat_factor  # 饱和
    max_c = rgb.max(axis=-1)  # 最大通道
    min_c = rgb.min(axis=-1)  # 最小通道
    cur_sat = np.where(max_c <= 1e-6, 0.0, (max_c - min_c) / np.maximum(max_c, 1e-6))  # 当前饱和
    vib = vib_factor * (1.0 - cur_sat) * 0.8  # 低饱和增强更多
    for ch in range(3):  # 三通道
        rgb[..., ch] = luma + (rgb[..., ch] - luma) * (1.0 + vib)  # 自然饱和
    return _write_rgb(src.clone(), rgb * 255.0)  # 写回


def apply_gamma(src, gamma):
    """伽马：f(x)=(x/255)^(1/gamma)。"""
    if abs(gamma - 1.0) < 1e-6:  # 无需
        return src.clone()  # 复制
    inv = 1.0 / max(0.01, float(gamma))  # 指数
    lut = [clamp_int(int(round((i / 255.0) ** inv * 255.0)), 0, 255) for i in range(256)]  # 构建
    return apply_channel_luts(src, lut, lut, lut)  # 应用


def to_grayscale(src, wr, wg, wb):
    """灰度化：按三个整数权重加权平均（可为负权重）。"""
    dst = src.clone()  # 结果
    rgb = _rgb_f(src)  # 浮点 RGB
    total = max(1, abs(int(wr)) + abs(int(wg)) + abs(int(wb)))  # 权重绝对值和
    gray = (rgb[..., 0] * int(wr) + rgb[..., 1] * int(wg) + rgb[..., 2] * int(wb)) / total  # 加权
    gray = np.clip(gray, 0, 255)  # 钳制
    dst.pixels[..., 0] = gray.astype(np.uint8)  # 红=灰
    dst.pixels[..., 1] = gray.astype(np.uint8)  # 绿=灰
    dst.pixels[..., 2] = gray.astype(np.uint8)  # 蓝=灰
    return dst  # 返回


# ---------------------------------------------------------------------
# 模糊族
# ---------------------------------------------------------------------

def _box_blur_plane(plane, radius):
    """单通道盒式模糊：行列两遍前缀和，O(1)/像素。徐某最得意的优化之一。"""
    if radius <= 0:  # 半径为 0
        return plane.copy()  # 原样返回
    h, w = plane.shape  # 尺寸
    left = np.clip(np.arange(w) - radius, 0, w - 1)  # 每列左边界
    right = np.clip(np.arange(w) + radius, 0, w - 1)  # 每列右边界
    count_x = (right - left + 1).astype(np.float32)  # 每列取样数
    csum = np.cumsum(plane, axis=1, dtype=np.float64)  # 行前缀和
    csum = np.concatenate([np.zeros((h, 1), dtype=np.float64), csum], axis=1)  # 头部补零
    tmp = (csum[:, right + 1] - csum[:, left]) / count_x[None, :]  # 横向均值
    top = np.clip(np.arange(h) - radius, 0, h - 1)  # 每行上边界
    bottom = np.clip(np.arange(h) + radius, 0, h - 1)  # 每行下边界
    count_y = (bottom - top + 1).astype(np.float32)  # 每行取样数
    csum2 = np.cumsum(tmp, axis=0, dtype=np.float64)  # 列前缀和
    csum2 = np.concatenate([np.zeros((1, w), dtype=np.float64), csum2], axis=0)  # 头部补零
    out = (csum2[bottom + 1, :] - csum2[top, :]) / count_y[:, None]  # 纵向均值
    return out.astype(np.float32)  # 返回浮点结果


def box_blur(src, radius):
    """盒式模糊（均值滤波），三个通道分别处理，保留 alpha。"""
    if radius <= 0:  # 半径非法
        return src.clone()  # 复制
    r = min(int(radius), max(1, max(src.width, src.height) // 2))  # 限幅
    dst = src.clone()  # 结果
    rgb = _rgb_f(src)  # 浮点 RGB
    for ch in range(3):  # 三个通道
        rgb[..., ch] = _box_blur_plane(rgb[..., ch], r)  # 模糊
    _write_rgb(dst, rgb)  # 写回
    return dst  # 返回


def mean_filter(src, radius):
    """均值滤波：半径 0 不处理，否则就是盒式模糊。"""
    return src.clone() if radius <= 0 else box_blur(src, radius)  # 复用


def gaussian_blur(src, sigma):
    """高斯模糊：三次盒式近似（sigma 越大越平滑）。"""
    if sigma <= 0.1:  # 太小
        return src.clone()  # 复制
    r1 = max(1, int(round(float(sigma) * 0.75)))  # 第一次半径
    r2 = max(1, int(round(float(sigma) * 0.6)))  # 第二次半径
    result = box_blur(src, r1)  # 第一次
    result = box_blur(result, r2)  # 第二次
    result = box_blur(result, r1)  # 第三次
    return result  # 返回


def motion_blur(src, angle_degrees, length):
    """动感模糊：沿角度方向做线性卷积（双线性采样 2*half+1 个点取均值）。"""
    if length <= 1:  # 无需
        return src.clone()  # 复制
    rad = float(angle_degrees) * math.pi / 180.0  # 转弧度
    dx, dy = math.cos(rad), math.sin(rad)  # 方向
    half = max(1, int(length) // 2)  # 半长
    yy, xx = np.mgrid[0:src.height, 0:src.width].astype(np.float32)  # 像素网格
    acc = np.zeros((src.height, src.width, 4), dtype=np.float32)  # 累加器
    n = half * 2 + 1  # 样本数
    for k in range(-half, half + 1):  # 沿方向采样
        sx = np.clip(xx + dx * k, 0, src.width - 1)  # 源 x
        sy = np.clip(yy + dy * k, 0, src.height - 1)  # 源 y
        acc += src._bilinear_arrays(sx.ravel(), sy.ravel()).reshape(src.height, src.width, 4)  # 双线性
    dst = XuBitmap(src.width, src.height)  # 输出
    dst.pixels = np.clip(np.round(acc / n), 0, 255).astype(np.uint8)  # 平均
    return dst  # 返回


def radial_blur(src, strength):
    """径向模糊：从中心向外缩放采样，产生速度感。"""
    if strength <= 0:  # 无需
        return src.clone()  # 复制
    cx = (src.width - 1) / 2.0  # 中心 x
    cy = (src.height - 1) / 2.0  # 中心 y
    samples = min(24, max(4, int(strength)))  # 采样数
    yy, xx = np.mgrid[0:src.height, 0:src.width].astype(np.float32)  # 网格
    acc = np.zeros((src.height, src.width, 4), dtype=np.float32)  # 累加
    for k in range(samples):  # 径向采样
        t = 1.0 - (k / samples) * (float(strength) / 100.0)  # 缩放比例
        sx = np.clip(cx + (xx - cx) * t, 0, src.width - 1)  # 源 x
        sy = np.clip(cy + (yy - cy) * t, 0, src.height - 1)  # 源 y
        acc += src._bilinear_arrays(sx.ravel(), sy.ravel()).reshape(src.height, src.width, 4)  # 采样
    dst = XuBitmap(src.width, src.height)  # 输出
    dst.pixels = np.clip(np.round(acc / samples), 0, 255).astype(np.uint8)  # 平均
    return dst  # 返回


def unsharp_mask(src, radius, amount, threshold):
    """反锐化掩模：p + (p-blur)*amount，带最小差异阈值。"""
    if abs(amount) <= 1e-6:  # 无需
        return src.clone()  # 复制
    blurred = gaussian_blur(src, max(0.3, float(radius)))  # 模糊版
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    b = blurred.pixels[..., :3].astype(np.float32)  # 模糊图
    diff = p - b  # 差值
    max_diff = np.max(np.abs(diff), axis=-1)  # 最大差
    thr = float(threshold) * 2.55  # 阈值换算
    out = p + diff * float(amount)  # 锐化
    out = np.where((max_diff >= thr)[..., None], out, p)  # 低于阈值不锐化
    return _write_rgb(src.clone(), out)  # 写回


def denoise(src, luma, chroma):
    """边缘保留降噪：3×3 双边权重，随后可做色度降噪。"""
    if luma <= 0 and chroma <= 0:  # 无需
        return src.clone()  # 复制
    rgb = src.pixels[..., :3].astype(np.float32)  # 原 RGB
    h, w = src.height, src.width  # 尺寸
    sigma = max(1.0, float(luma) / 100.0 * 55.0)  # 相似度阈值
    padded = np.pad(rgb, ((1, 1), (1, 1), (0, 0)), mode="edge")  # 边缘填充
    sum_rgb = np.zeros_like(rgb)  # 加权和
    sum_w = np.zeros((h, w, 1), dtype=np.float32)  # 权重和
    for dy in (-1, 0, 1):  # 3×3 行
        for dx in (-1, 0, 1):  # 3×3 列
            neigh = padded[1 + dy:1 + dy + h, 1 + dx:1 + dx + w]  # 邻域
            diff = np.abs(neigh - rgb).sum(axis=-1, keepdims=True)  # 颜色差
            weight = np.exp(-(diff * diff) / (2 * sigma * sigma + 1e-6))  # 高斯权重
            sum_rgb += neigh * weight  # 累加颜色
            sum_w += weight  # 累加权重
    avg = sum_rgb / np.maximum(sum_w, 1e-6)  # 双边均值
    keep = 1.0 - float(luma) / 200.0  # 保留中心比例
    tmp = rgb * keep + avg * (1.0 - keep)  # 融合
    dst = src.clone()  # 结果容器
    _write_rgb(dst, tmp)  # 写回
    if chroma > 0:  # 色度降噪
        blurred = box_blur(dst, 1)  # 轻微模糊
        bp = blurred.pixels[..., :3].astype(np.float32)  # 模糊 RGB
        p0 = dst.pixels[..., :3].astype(np.float32)  # 当前 RGB
        y0 = (0.2126 * p0[..., 0] + 0.7152 * p0[..., 1] + 0.0722 * p0[..., 2])[..., None]  # 当前亮度
        y1 = (0.2126 * bp[..., 0] + 0.7152 * bp[..., 1] + 0.0722 * bp[..., 2])[..., None]  # 模糊亮度
        diff = (bp - y1) - (p0 - y0)  # 色度差
        mix = float(chroma) / 100.0 * 0.7  # 混合比例
        _write_rgb(dst, p0 + diff * mix)  # 只改色度
    return dst  # 返回


def clarity(src, amount, radius):
    """清晰度/局部对比：大半径反锐化掩模。"""
    return src.clone() if abs(amount) < 1e-6 else unsharp_mask(src, max(2, int(radius)), float(amount) / 100.0 * 0.9,
                                                               0)  # 复用


def dehaze(src, amount):
    """去雾：暗通道先验简化版；负值则加雾。"""
    if abs(amount) < 1e-6:  # 无需
        return src.clone()  # 复制
    radius = max(2, min(src.width, src.height) // 40)  # 雾估计半径
    veil = box_blur(src, radius)  # 雾层
    k = float(amount) / 100.0  # 强度
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    v = veil.pixels[..., :3].astype(np.float32)  # 雾层
    if k < 0:  # 加雾
        mix = min(1.0, -k) * 0.85  # 混合比例
        target = v * 0.55 + 245.0 * 0.45  # 目标雾色
        return _write_rgb(src.clone(), p * (1 - mix) + target * mix)  # 混合后返回
    dark = np.min(v, axis=-1)  # 暗通道
    t = np.clip(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0)[..., None]  # 透射率
    out = (p / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15  # 去雾公式
    return _write_rgb(src.clone(), out * 255.0)  # 写回


# ---------------------------------------------------------------------
# 卷积 / 边缘 / 阈值
# ---------------------------------------------------------------------

def convolve3x3(src, kernel, bias, gray_result):
    """3×3 卷积；gray_result 表示输出灰度。"""
    rgb = src.pixels[..., :3].astype(np.float32)  # 浮点 RGB
    padded = np.pad(rgb, ((1, 1), (1, 1), (0, 0)), mode="edge")  # 边缘填充
    sum_rgb = np.zeros_like(rgb)  # 累加
    for ky in (-1, 0, 1):  # 行
        for kx in (-1, 0, 1):  # 列
            k = float(kernel[(ky + 1) * 3 + (kx + 1)])  # 系数
            sum_rgb += padded[1 + ky:1 + ky + src.height, 1 + kx:1 + kx + src.width] * k  # 加权累加
    dst = src.clone()  # 结果
    if gray_result:  # 灰度输出
        g = np.clip((sum_rgb.sum(axis=-1) / 3.0) + float(bias), 0, 255)  # 三通道平均
        dst.pixels[..., 0] = g.astype(np.uint8)  # 红
        dst.pixels[..., 1] = g.astype(np.uint8)  # 绿
        dst.pixels[..., 2] = g.astype(np.uint8)  # 蓝
    else:  # 彩色输出
        _write_rgb(dst, sum_rgb + float(bias))  # 三通道
    return dst  # 返回


def sobel(src):
    """Sobel 边缘强度图（灰度）。"""
    gray = to_grayscale(src, 1, 1, 1)  # 先灰度
    g = gray.pixels[..., 0].astype(np.float32)  # 灰度平面
    padded = np.pad(g, 1, mode="edge")  # 边缘填充
    gx = np.zeros_like(g)  # 横向梯度
    gy = np.zeros_like(g)  # 纵向梯度
    kx = [-1, 0, 1, -2, 0, 2, -1, 0, 1]  # 横向核
    ky = [-1, -2, -1, 0, 0, 0, 1, 2, 1]  # 纵向核
    for j in (-1, 0, 1):  # 行
        for i in (-1, 0, 1):  # 列
            v = padded[1 + j:1 + j + src.height, 1 + i:1 + i + src.width]  # 邻域
            idx = (j + 1) * 3 + (i + 1)  # 核下标
            gx += v * kx[idx]  # 横向累加
            gy += v * ky[idx]  # 纵向累加
    mag = np.clip(np.sqrt(gx * gx + gy * gy), 0, 255).astype(np.uint8)  # 幅值
    dst = XuBitmap(src.width, src.height)  # 输出
    dst.pixels[..., 0] = mag  # 红
    dst.pixels[..., 1] = mag  # 绿
    dst.pixels[..., 2] = mag  # 蓝
    dst.pixels[..., 3] = 255  # 不透明
    return dst  # 返回


def sobel_overlay(src, threshold, opacity):
    """把红色边缘叠加到彩图。"""
    edges = sobel(src)  # 边缘图
    e = edges.pixels[..., 0]  # 边缘强度
    p = src.pixels[..., :3].astype(np.float32)  # 原像素
    a = float(clamp(opacity, 0, 1))  # 不透明度
    r = p[..., 0] * (1 - a) + 255.0 * a  # 红提亮
    g = p[..., 1] * (1 - a) * 0.6 + p[..., 1] * 0.4  # 压绿
    b = p[..., 2] * (1 - a) * 0.6 + p[..., 2] * 0.4  # 压蓝
    out = np.stack([r, g, b], axis=-1)  # 合成
    mask = (e >= int(threshold))[..., None]  # 阈值掩膜
    return _write_rgb(src.clone(), np.where(mask, out, p))  # 只改边缘


def threshold_fixed(src, threshold):
    """固定阈值二值化（先灰度）。"""
    gray = to_grayscale(src, 1, 1, 1)  # 灰度
    g = gray.pixels[..., 0]  # 灰度平面
    v = np.where(g > int(threshold), 255, 0).astype(np.uint8)  # 二值
    gray.pixels[..., 0] = v  # 红
    gray.pixels[..., 1] = v  # 绿
    gray.pixels[..., 2] = v  # 蓝
    return gray  # 返回


def threshold_adaptive(src):
    """自适应阈值：隔点采样求平均亮度作为阈值，返回 (图, 阈值)。"""
    gray = to_grayscale(src, 1, 1, 1)  # 灰度
    samples = gray.pixels[::2, ::2, 0].astype(np.float64)  # 隔点采样
    used = int(samples.mean()) if samples.size > 0 else 128  # 平均阈值
    return threshold_fixed(gray, used), used  # 复用固定阈值


def posterize(src, levels):
    """色调分离：把 256 级压成 levels 级。"""
    n = clamp_int(int(levels), 2, 32)  # 级数
    lut = []  # 表
    for i in range(256):  # 逐级
        level = round(i / 255.0 * (n - 1))  # 量化
        lut.append(int(round(level / (n - 1) * 255.0)))  # 反量化
    return apply_channel_luts(src, lut, lut, lut)  # 应用


def pseudo_color(src):
    """伪彩色：亮度映射到紫→红→黄→绿→青。"""
    rgb = _rgb_f(src) / 255.0  # 归一
    luma = _luma01(rgb)  # 亮度
    hue = 270.0 - 270.0 * luma  # 色相
    s = np.full_like(luma, 0.85)  # 饱和
    v = np.clip(0.25 + luma * 0.9, 0, 1)  # 明度
    return _write_rgb(src.clone(), hsv_to_rgb_np(hue, s, v) * 255.0)  # 转回并写


def tone_log(src, strength):
    """对数变换：提亮暗部，参数控制与线性混合比例。"""
    k = clamp(float(strength), 0, 1)  # 强度
    denom = math.log(1.0 + 255.0)  # 归一化分母
    lut = []  # 表
    for i in range(256):  # 逐级
        log_v = math.log(1.0 + i) / denom * 255.0  # 对数曲线
        mixed = i / 255.0 * (1 - k) + (log_v / 255.0) * k  # 混合
        lut.append(clamp_int(int(round(mixed * 255.0)), 0, 255))  # 写表
    return apply_channel_luts(src, lut, lut, lut)  # 应用


def invert(src):
    """反色。"""
    lut = [255 - i for i in range(256)]  # 反相表
    return apply_channel_luts(src, lut, lut, lut)  # 应用


def contrast_stretch(src, param):
    """分段线性对比拉伸。"""
    knee = clamp(float(param) / 100.0, 0.05, 0.45)  # 拐点
    lut = []  # 表
    for i in range(256):  # 逐级
        x = i / 255.0  # 输入
        if x < knee:  # 暗部压暗
            y = x * 0.5
        elif x > 1.0 - knee:  # 亮部提亮
            y = 1.0 - (1.0 - x) * 0.5
        else:  # 中间拉开
            y = 0.5 + (x - 0.5) * 1.6
        lut.append(clamp_int(int(round(y * 255.0)), 0, 255))  # 写表
    return apply_channel_luts(src, lut, lut, lut)  # 应用


def pixelate(src, block):
    """像素化：块内取平均色。"""
    b = clamp_int(int(block), 2, 256)  # 块大小
    h, w = src.height, src.width  # 尺寸
    by = (np.arange(h) // b).astype(np.int32)  # 每行所属块行
    bx = (np.arange(w) // b).astype(np.int32)  # 每列所属块列
    nh = by[-1] + 1  # 块行数
    nw = bx[-1] + 1  # 块列数
    idx = by[:, None] * nw + bx[None, :]  # 每像素的块编号
    flat = src.pixels.reshape(-1, 4).astype(np.float64)  # 展平
    counts = np.bincount(idx.ravel(), minlength=nh * nw).astype(np.float64)  # 每块计数
    out = np.zeros((nh * nw, 4), dtype=np.float64)  # 每块累加
    for ch in range(4):  # 四个通道
        sums = np.bincount(idx.ravel(), weights=flat[:, ch], minlength=nh * nw)  # 块内求和
        out[:, ch] = sums / np.maximum(counts, 1.0)  # 块内平均
    avg = out.astype(np.uint8)[idx]  # 回填到每个像素
    dst = XuBitmap(w, h)  # 输出
    dst.pixels = avg  # 写像素
    return dst  # 返回


def emboss(src):
    """浮雕。"""
    return convolve3x3(src, [-2, -1, 0, -1, 1, 1, 0, 1, 2], 128.0, True)  # 经典核


def sketch(src):
    """素描：灰度反相模糊后做颜色减淡。"""
    gray = to_grayscale(src, 1, 1, 1)  # 灰度
    inv = invert(gray)  # 反相
    blurred = gaussian_blur(inv, 6.0)  # 大模糊
    g = gray.pixels[..., 0].astype(np.float32)  # 灰度值
    b = blurred.pixels[..., 0].astype(np.float32)  # 模糊值
    dodge = np.where(b >= 255, 255.0, np.minimum(255.0, g * 255.0 / (255.0 - b + 1.0)))  # 颜色减淡
    v = dodge.astype(np.uint8)  # 转字节
    gray.pixels[..., 0] = v  # 红
    gray.pixels[..., 1] = v  # 绿
    gray.pixels[..., 2] = v  # 蓝
    return gray  # 返回


def duotone(src, shadow, highlight):
    """双色调：按亮度在两种颜色间插值。"""
    sr, sg, sb = r_of(shadow), g_of(shadow), b_of(shadow)  # 暗部色
    hr, hg, hb = r_of(highlight), g_of(highlight), b_of(highlight)  # 亮部色
    luma = (_luma01(_rgb_f(src) / 255.0))[..., None]  # 亮度
    out = np.concatenate([sr + (hr - sr) * luma,  # 红插值
                          sg + (hg - sg) * luma,  # 绿插值
                          sb + (hb - sb) * luma], axis=-1)  # 蓝插值
    return _write_rgb(src.clone(), out)  # 写回


def vignette(src, amount, midpoint, feather):
    """暗角：smoothstep 径向遮罩，正数压暗负数提亮。"""
    if abs(amount) < 1e-6:  # 无需
        return src.clone()  # 复制
    cx = (src.width - 1) / 2.0  # 中心 x
    cy = (src.height - 1) / 2.0  # 中心 y
    max_dist = math.sqrt(cx * cx + cy * cy)  # 最大距离
    mid = clamp(float(midpoint) / 100.0, 0.05, 0.95)  # 起始
    feather_k = clamp(float(feather) / 100.0, 0.01, 1.0)  # 羽化
    strength = float(amount) / 100.0  # 强度
    yy, xx = np.mgrid[0:src.height, 0:src.width].astype(np.float32)  # 网格
    dx = (xx - cx) / max_dist  # 归一化 x 距离
    dy = (yy - cy) / max_dist  # 归一化 y 距离
    dist = np.sqrt(dx * dx + dy * dy)  # 距离
    t = smoothstep(mid, mid + feather_k, dist)  # 遮罩
    factor = (1.0 + strength * t)[..., None]  # 增益
    return _write_rgb(src.clone(), _rgb_f(src) * factor)  # 乘增益


def soft_glow(src, threshold, amount, radius):
    """柔光：高光模糊后屏幕叠加。"""
    if amount <= 0:  # 无强度
        return src.clone()  # 复制
    blurred = gaussian_blur(src, max(2.0, float(radius)))  # 模糊
    thr = clamp(float(threshold) / 100.0, 0, 1)  # 阈值
    k = clamp(float(amount) / 100.0, 0, 1)  # 强度
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    b = blurred.pixels[..., :3].astype(np.float32)  # 模糊
    mask = smoothstep(thr, 1.0, _luma01(b / 255.0))[..., None]  # 高光掩膜
    return _write_rgb(src.clone(), p + b * mask * k * 0.6)  # 叠加


def halation(src, amount, scale, protect_ev):
    """光晕：高光溢出偏红。"""
    if amount <= 0:  # 无强度
        return src.clone()  # 复制
    k = clamp(float(amount) / 100.0, 0, 1)  # 强度
    sigma = max(2.0, min(src.width, src.height) / 90.0 * float(scale))  # 扩散
    blurred = gaussian_blur(src, sigma)  # 模糊高光
    protect = clamp(1.0 - float(protect_ev) / 10.0, 0.15, 1.0)  # 保护
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    b = blurred.pixels[..., :3].astype(np.float32)  # 模糊
    mask = smoothstep(0.55, 1.0, _luma01(b / 255.0)) * protect  # 掩膜
    add = np.stack([200.0 * mask * k, 70.0 * mask * k, 25.0 * mask * k], axis=-1)  # 偏红增量
    return _write_rgb(src.clone(), p + add)  # 叠加


def glare(src, amount, threshold):
    """眩光：大面积高光泛白。"""
    if amount <= 0:  # 无强度
        return src.clone()  # 复制
    k = clamp(float(amount) / 100.0, 0, 1)  # 强度
    blurred = gaussian_blur(src, max(6.0, min(src.width, src.height) / 25.0))  # 大模糊
    thr = clamp(float(threshold) / 100.0, 0, 1)  # 阈值
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    b = blurred.pixels[..., :3].astype(np.float32)  # 模糊
    mask = smoothstep(thr, 1.0, _luma01(b / 255.0))[..., None]  # 掩膜
    return _write_rgb(src.clone(), p + 255.0 * mask * k * 0.5)  # 泛白叠加


def diffusion(src, dtype, strength):
    """柔光镜：模糊混合 + 类型色偏。"""
    if strength <= 0:  # 无强度
        return src.clone()  # 复制
    k = clamp(float(strength) / 100.0, 0, 1)  # 强度
    blurred = gaussian_blur(src, max(2.0, min(src.width, src.height) / 120.0))  # 模糊
    tr, tg, tb = 1.0, 1.0, 1.0  # 默认无偏
    if int(dtype) == 0:  # 黑柔偏暖
        tr, tg, tb = 1.05, 1.00, 0.94
    elif int(dtype) == 1:  # 白柔
        tr, tg, tb = 1.02, 1.02, 1.02
    else:  # 珠光
        tr, tg, tb = 1.04, 0.98, 1.06
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    b = blurred.pixels[..., :3].astype(np.float32)  # 模糊
    tint = np.array([tr, tg, tb], dtype=np.float32)  # 色偏数组
    out = p * (1 - k * 0.6) + b * k * 0.6 * tint  # 混合
    return _write_rgb(src.clone(), out)  # 写回


def scene_latitude(src, highlight_room, shadow_room, rolloff):
    """场景宽容度映射：压缩高光/阴影两端。"""
    if abs(highlight_room) < 1e-6 and abs(shadow_room) < 1e-6:  # 无需
        return src.clone()  # 复制
    m = max(1.0, float(rolloff))  # 过渡指数
    rgb = _rgb_f(src) / 255.0  # 归一
    luma = _luma01(rgb)  # 亮度
    mapped = luma.copy()  # 映射值
    if highlight_room > 0:  # 高光压缩
        mask = (luma > 0.5) & (luma > 1e-5)  # 高光区
        mapped = np.where(mask, 0.5 + 0.5 * np.power(np.clip((luma - 0.5) / 0.5, 0, 1),
                                                     1.0 / (1.0 + float(highlight_room) * 0.25)), mapped)  # 压缩公式
    if shadow_room > 0:  # 阴影提亮
        mask = (luma < 0.5)  # 阴影区
        mapped = np.where(mask,
                          0.5 - 0.5 * np.power(np.clip((0.5 - luma) / 0.5, 0, 1), 1.0 + float(shadow_room) * 0.25),
                          mapped)  # 提亮公式
    ratio = np.where(luma > 1e-5, mapped / np.maximum(luma, 1e-5), 1.0)  # 比例
    scaled = 1.0 + (ratio - 1.0) / m  # rolloff 调整
    return _write_rgb(src.clone(), rgb * scaled[..., None] * 255.0)  # 按比例缩放 RGB


def contrast_mask(src, highlights, shadows):
    """对比遮罩：低频亮度掩膜拉开层次。"""
    if abs(highlights) < 1e-6 and abs(shadows) < 1e-6:  # 无需
        return src.clone()  # 复制
    base = gaussian_blur(src, max(8.0, min(src.width, src.height) / 18.0))  # 低频
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    b = base.pixels[..., :3].astype(np.float32)  # 低频
    local = _luma01(b / 255.0)  # 局部亮度
    high_mask = smoothstep(0.5, 1.0, local)  # 高光权重
    delta = float(highlights) / 100.0 * high_mask * 55.0 + float(shadows) / 100.0 * (1 - high_mask) * 55.0  # 增益
    return _write_rgb(src.clone(), p + delta[..., None])  # 三通道同加


def film_grain(src, amount, size, roughness, color_ratio):
    """胶片颗粒：哈希噪声，中间调最明显。"""
    if amount <= 0:  # 无强度
        return src.clone()  # 复制
    k = clamp(float(amount) / 100.0, 0, 1) * 42.0  # 基础幅度
    block = clamp(float(size), 0.5, 4.0)  # 颗粒尺寸
    rough = clamp(float(roughness) / 100.0, 0, 1)  # 粗糙度
    color = clamp(float(color_ratio) / 100.0, 0, 1)  # 彩色比例
    step = max(1, int(round(block * 1.5)))  # 采样步长
    xs = (np.arange(src.width) // step).astype(np.uint32)  # 列坐标
    ys = (np.arange(src.height) // step).astype(np.uint32)  # 行坐标
    gx = np.broadcast_to(xs[None, :], (src.height, src.width))  # 广播成网格
    gy = np.broadcast_to(ys[:, None], (src.height, src.width))  # 广播成网格
    n0 = noise_hash_np(gx, gy, 1337)  # 单色噪声
    n1 = noise_hash_np(gx, gy, 7331)  # 彩色噪声
    n2 = noise_hash_np(gx, gy, 4242)  # 彩色噪声
    luma = _luma01(_rgb_f(src) / 255.0)  # 亮度
    weight = 0.35 + 0.65 * (1.0 - np.abs(luma - 0.5) * 2.0)  # 中间调最明显
    mono = n0 * k * weight * (1.0 - rough * 0.3)  # 单色颗粒
    cr = mono * (1 - color) + n1 * k * weight * color  # 红
    cg = mono * (1 - color) + n2 * k * weight * color  # 绿
    cb = mono * (1 - color) + n0 * k * weight * color  # 蓝
    add = np.stack([cr, cg, cb], axis=-1)  # 增量
    return _write_rgb(src.clone(), _rgb_f(src) + add)  # 叠加


def apply_hsl_bands(src, hue, sat, lum):
    """八色区 HSL：45 度一区，环形距离权重。"""
    rgb = _rgb_f(src) / 255.0  # 归一
    h, s, v = rgb_to_hsv_np(rgb)  # 转 HSV
    band = np.clip((h / 45.0).astype(np.int32), 0, 7)  # 色区
    center = band * 45.0 + 22.5  # 中心
    dist = np.abs(h - center)  # 距离
    dist = np.minimum(dist, 360.0 - dist)  # 环形距离
    weight = np.maximum(0.0, 1.0 - dist / 30.0)  # 权重
    hue_arr = np.asarray(hue, dtype=np.float32)  # 色相表
    sat_arr = np.asarray(sat, dtype=np.float32)  # 饱和表
    lum_arr = np.asarray(lum, dtype=np.float32)  # 明度表
    h2 = np.mod(h + hue_arr[band] * 0.3 * weight + 360.0, 360.0)  # 色相
    s2 = np.clip(s * (1.0 + sat_arr[band] / 100.0 * weight), 0, 1)  # 饱和
    v2 = np.clip(v * (1.0 + lum_arr[band] / 100.0 * weight), 0, 1)  # 明度
    return _write_rgb(src.clone(), hsv_to_rgb_np(h2, s2, v2) * 255.0)  # 转回并写


def apply_split_tone(src, shadow_hue, shadow_sat, highlight_hue, highlight_sat, balance):
    """分离色调：阴影/高光各染一种色相。"""
    if shadow_sat <= 0 and highlight_sat <= 0:  # 无需
        return src.clone()  # 复制
    sr, sg, sb = _hsv_scalar(shadow_hue)  # 阴影色
    hr, hg, hb = _hsv_scalar(highlight_hue)  # 高光色
    split = clamp(0.5 + float(balance) / 200.0, 0, 1)  # 分界
    s_amount = clamp(float(shadow_sat) / 100.0, 0, 1) * 0.35  # 阴影强度
    h_amount = clamp(float(highlight_sat) / 100.0, 0, 1) * 0.35  # 高光强度
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    luma = _luma01(p / 255.0)  # 亮度
    shadow_mask = (1 - smoothstep(0, split, luma)) * s_amount  # 阴影权重
    high_mask = smoothstep(split, 1, luma) * h_amount  # 高光权重
    base = 1 - shadow_mask - high_mask  # 原图权重
    out = np.stack([p[..., 0] * base + sr * 255 * shadow_mask + hr * 255 * high_mask,  # 红
                    p[..., 1] * base + sg * 255 * shadow_mask + hg * 255 * high_mask,  # 绿
                    p[..., 2] * base + sb * 255 * shadow_mask + hb * 255 * high_mask], axis=-1)  # 蓝
    return _write_rgb(src.clone(), out)  # 写回


def _hsv_scalar(hue):
    """内部工具：色相转纯色 RGB（s=1,v=1），分离色调用。"""
    h = float(hue) % 360.0  # 归一
    c = 1.0  # v*s=1
    x = 1.0 - abs((h / 60.0) % 2.0 - 1.0)  # 中间分量
    if h < 60:  # 六扇区
        return c, x, 0.0
    if h < 120:
        return x, c, 0.0
    if h < 180:
        return 0.0, c, x
    if h < 240:
        return 0.0, x, c
    if h < 300:
        return x, 0.0, c
    return c, 0.0, x


def apply_color_balance(src, shadow, mid, high):
    """三色调平衡：阴影/中间调/高光各加 RGB 偏移。"""
    p = src.pixels[..., :3].astype(np.float32)  # 原图
    luma = _luma01(p / 255.0)  # 亮度
    sw = (1 - luma) * (1 - luma)  # 阴影权重
    mw = 1 - np.abs(luma - 0.5) * 2  # 中间调权重
    hw = luma * luma  # 高光权重
    offset = np.array(shadow, dtype=np.float32)[None, None, :] * sw[..., None] \
             + np.array(mid, dtype=np.float32)[None, None, :] * mw[..., None] \
             + np.array(high, dtype=np.float32)[None, None, :] * hw[..., None]  # 加权偏移
    return _write_rgb(src.clone(), p + offset * 1.2)  # 乘 1.2 后叠加


def estimate_gray_world(src):
    """灰世界白平衡：返回三通道增益。"""
    step_x = max(1, src.width // 320)  # 横向步长
    step_y = max(1, src.height // 240)  # 纵向步长
    sample = src.pixels[::step_y, ::step_x, :3].astype(np.float32)  # 采样
    luma = _luma01(sample / 255.0) * 255.0  # 亮度
    keep = (luma >= 20) & (luma <= 240)  # 排除极黑极白
    picked = sample[keep]  # 有效样本
    if picked.size == 0:  # 没样本
        return 1.0, 1.0, 1.0  # 不调整
    avg = picked.mean(axis=0)  # 三通道平均
    gray = float(avg.mean())  # 目标灰
    gain_r = clamp(gray / max(1.0, float(avg[0])), 0.4, 2.5)  # 红增益
    gain_g = clamp(gray / max(1.0, float(avg[1])), 0.4, 2.5)  # 绿增益
    gain_b = clamp(gray / max(1.0, float(avg[2])), 0.4, 2.5)  # 蓝增益
    return gain_r, gain_g, gain_b  # 返回


def estimate_auto_exposure_ev(src):
    """自动曝光：中位亮度 → EV。"""
    step_x = max(1, src.width // 400)  # 横向步长
    step_y = max(1, src.height // 300)  # 纵向步长
    luma = _luma01(src.pixels[::step_y, ::step_x, :3].astype(np.float32) / 255.0) * 255.0  # 亮度采样
    if luma.size == 0:  # 无样本
        return 0.0  # 不调整
    median = max(1.0, float(np.median(luma)))  # 中位数
    return clamp(math.log(0.46 * 255.0 / median, 2), -3, 3)  # EV


def histogram(src):
    """统计直方图：RGB + 亮度四条 256 桶。"""
    h = XuHistogram()  # 结果
    arr = src.pixels[..., :3]  # RGB
    h.red = np.bincount(arr[..., 0].ravel(), minlength=256)  # 红
    h.green = np.bincount(arr[..., 1].ravel(), minlength=256)  # 绿
    h.blue = np.bincount(arr[..., 2].ravel(), minlength=256)  # 蓝
    luma = np.clip(np.round(_luma01(arr.astype(np.float32))), 0, 255).astype(np.int32)  # 亮度
    h.luma = np.bincount(luma.ravel(), minlength=256)  # 亮度桶
    h.max_count = max(1, int(max(h.red.max(), h.green.max(), h.blue.max())))  # 最大计数
    return h  # 返回


def average_color(src):
    """平均颜色（采样加速），返回 0xAARRGGBB。"""
    step_x = max(1, src.width // 200)  # 横向步长
    step_y = max(1, src.height // 200)  # 纵向步长
    sample = src.pixels[::step_y, ::step_x, :3].astype(np.float64)  # 采样
    if sample.size == 0:  # 空
        return 0  # 返回 0
    avg = sample.reshape(-1, 3).mean(axis=0)  # 平均
    return argb(255, int(avg[0]), int(avg[1]), int(avg[2]))  # 合成


def convert_color_space(src, target_space):
    """色彩空间转换：sRGB → 目标空间（矩阵 + 目标 gamma）。"""
    space = (target_space or "sRGB").strip()  # 目标
    if not space or space.lower() == "srgb":  # 无需
        return src.clone()  # 复制
    s = space.lower()  # 小写比较
    if s == "adobergb":  # AdobeRGB
        target = [0.5767309, 0.1855540, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085]
        gamma = 2.19921875  # 目标 gamma
    elif s in ("prophoto", "prophoto rgb"):  # ProPhoto
        target = [0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.8252100]
        gamma = 1.8  # 目标 gamma
    elif s in ("displayp3", "p3"):  # DisplayP3
        target = [0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444]
        gamma = 2.2  # 目标 gamma
    elif s in ("rec2020", "bt.2020"):  # Rec2020
        target = [0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851]
        gamma = 2.2  # 目标 gamma
    else:  # 未知空间
        return src.clone()  # 不转
    srgb = [0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920,
            0.9503041]  # sRGB→XYZ
    inv = invert3x3(target)  # 目标逆矩阵
    combo = np.zeros((3, 3), dtype=np.float64)  # 组合矩阵
    for i in range(3):  # 行
        for j in range(3):  # 列
            combo[i, j] = sum(inv[i * 3 + k] * srgb[k * 3 + j] for k in range(3))  # 矩阵乘
    lin = srgb_to_linear(src.pixels[..., :3].astype(np.float32) / 255.0)  # 线性化
    out = np.einsum("...c,dc->...d", lin, combo.T)  # 矩阵变换
    out = np.power(np.clip(out, 0, 1), 1.0 / gamma) * 255.0  # 目标 gamma 编码
    return _write_rgb(src.clone(), out)  # 写回
