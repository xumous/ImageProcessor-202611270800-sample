# -*- coding: utf-8 -*-
# =============================================================================
# xu_math.py —— 光影工坊的公共数学工具箱（Python / tkinter 版）
# 作者：徐某
# 说明：这一份文件只放“到处都要用”的纯函数：钳制、插值、平滑阶梯、sRGB 与线性光
#       互换、色温转 RGB、HSV 互转、确定性哈希噪声。徐某当年在 C# 版里逐个验证过
#       这些公式，如今照着原样搬到 Python，一个系数都不敢改——因为曝光、模糊、
#       胶片曲线全都架在它们上面，错一位小数，整张照片的味道就跑偏了。
# =============================================================================

import math  # 徐某说：数学函数全在标准库里，别自己造轮子
import numpy as np  # 徐某说：逐像素循环太慢，矩阵运算交给 numpy 才跑得动大图

PI = math.pi  # 圆周率：写全精度，避免角度换算累积误差（徐某在这里格外固执）
DEG2RAD = PI / 180.0  # 度转弧度系数：角度 × 它 = 弧度
RAD2DEG = 180.0 / PI  # 弧度转度系数：弧度 × 它 = 角度
EPS = 1e-9  # 一个极小数：徐某用它挡住除零，免得夜里十二点程序崩给自己看


def clamp(v, lo, hi):
    """把浮点或数组 v 钳制到 [lo, hi]。徐某最常用的一句，防越界、防溢出、防崩溃。"""
    if isinstance(v, np.ndarray):  # 数组走向量化分支：一次比较搞定整张图
        return np.clip(v, lo, hi)  # numpy 的 clip 等价于逐元素钳制
    return lo if v < lo else (hi if v > hi else v)  # 标量走三目链：先压下界，再压上界


def clamp_int(v, lo, hi):
    """整数版钳制。徐某把它留给坐标、下标、通道值这类必须取整的地方。"""
    return lo if v < lo else (hi if v > hi else v)  # 同一个三目链，只是签名为整数


def lerp(a, b, t):
    """线性插值：t=0 得 a，t=1 得 b。界面混色与算法混合都靠它。"""
    return a + (b - a) * t  # 标准 lerp 公式，徐某在这里偷懒但正确


def smoothstep(e0, e1, x):
    """平滑阶梯：在 [e0,e1] 内把 0 平滑过渡到 1，两端导数为零。"""
    t = clamp((x - e0) / max(EPS, (e1 - e0)), 0.0, 1.0)  # 先归一化并钳制，分母加 EPS 防零除
    return t * t * (3.0 - 2.0 * t)  # 经典 smoothstep 三次多项式（徐某背得比乘法口诀熟）


def unit_to_byte(v):
    """0..1 转 0..255，四舍五入并钳制。所有像素写回都要过这一关。"""
    return clamp_int(int(round(float(clamp(v, 0.0, 1.0)) * 255.0)), 0, 255)  # 先钳、再乘、再取整


def byte_to_unit(v):
    """0..255 转 0..1。"""
    return v / 255.0  # 除法即可，调用者保证 v 在 0..255


def srgb_to_linear(v):
    """sRGB 编码值（0..1）转线性光值。曝光、模糊必须在光空间做才物理正确。"""
    if isinstance(v, np.ndarray):  # 数组分支：整张图一起算
        return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)  # 分段公式原样照搬
    return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4  # 标量分段公式


def linear_to_srgb(v):
    """线性光值转 sRGB 编码值。"""
    if isinstance(v, np.ndarray):  # 数组分支
        return np.where(v <= 0.0031308, v * 12.92, 1.055 * np.power(np.maximum(v, 0.0), 1.0 / 2.4) - 0.055)  # 分段公式
    return v * 12.92 if v <= 0.0031308 else 1.055 * (max(v, 0.0) ** (1.0 / 2.4)) - 0.055  # 标量分段公式


def luma709(r, g, b):
    """Rec.709 亮度。人眼对绿最敏感，所以绿权重最大——徐某在暗房里反复念叨这句。"""
    return 0.2126 * r + 0.7152 * g + 0.0722 * b  # 输入同值域，输出同值域


def luma709_np(rgb):
    """Rec.709 亮度数组版，输入输出形状为 (...,3) 与 (...)。"""
    return 0.2126 * rgb[..., 0] + 0.7152 * rgb[..., 1] + 0.0722 * rgb[..., 2]  # 按通道加权


def kelvin_to_rgb(kelvin):
    """色温（开尔文）转近似 RGB 乘数：Tanner Helland 黑体近似，2000K~12000K 足够平滑。"""
    k = clamp(float(kelvin), 1000.0, 40000.0) / 100.0  # 先把色温缩到百位，公式要求
    if k <= 66.0:  # 低温段
        r = 255.0  # 低温时红通道满值
        g = 99.4708025861 * math.log(k) - 161.1195681661  # 绿色对数近似
        b = 0.0 if k <= 19.0 else 138.5177312231 * math.log(k - 10.0) - 305.0447927307  # 蓝色：极低温为 0
    else:  # 高温段
        r = 329.698727446 * ((k - 60.0) ** -0.1332047592)  # 红色幂函数近似
        g = 288.1221695283 * ((k - 60.0) ** -0.0755148492)  # 绿色幂函数近似
        b = 255.0  # 高温时蓝通道满值
    return (clamp(r, 0.0, 255.0) / 255.0,  # 归一化红
            clamp(g, 0.0, 255.0) / 255.0,  # 归一化绿
            clamp(b, 0.0, 255.0) / 255.0)  # 归一化蓝


def rgb_to_hsv(r, g, b):
    """标量 RGB(0..1) 转 HSV：h∈0..360，s/v∈0..1。"""
    max_v = max(r, g, b)  # 最大通道决定明度
    min_v = min(r, g, b)  # 最小通道参与饱和度
    delta = max_v - min_v  # 色差
    v = max_v  # 明度
    s = 0.0 if max_v <= EPS else delta / max_v  # 饱和，防除零
    if delta <= EPS:  # 灰色没有色相
        return 0.0, s, v  # 直接返回色相 0
    if max_v == r:  # 最大是红
        h = 60.0 * (((g - b) / delta) % 6.0)  # 红区公式，Python 取模天然非负
    elif max_v == g:  # 最大是绿
        h = 60.0 * ((b - r) / delta + 2.0)  # 绿区公式
    else:  # 最大是蓝
        h = 60.0 * ((r - g) / delta + 4.0)  # 蓝区公式
    if h < 0.0:  # 负角度兜底
        h += 360.0  # 拉回 0..360
    return h, s, v  # 三元组返回


def hsv_to_rgb(h, s, v):
    """标量 HSV 转 RGB：h∈0..360，s/v∈0..1。"""
    h = h % 360.0  # 色相归一化
    if h < 0.0:  # 负角度修正（保险）
        h += 360.0  # 拉回正区间
    c = v * s  # 色度
    x = c * (1.0 - abs((h / 60.0) % 2.0 - 1.0))  # 中间分量
    m = v - c  # 提亮偏移
    if h < 60.0:  # 红→黄
        rr, gg, bb = c, x, 0.0
    elif h < 120.0:  # 黄→绿
        rr, gg, bb = x, c, 0.0
    elif h < 180.0:  # 绿→青
        rr, gg, bb = 0.0, c, x
    elif h < 240.0:  # 青→蓝
        rr, gg, bb = 0.0, x, c
    elif h < 300.0:  # 蓝→洋红
        rr, gg, bb = x, 0.0, c
    else:  # 洋红→红
        rr, gg, bb = c, 0.0, x
    return rr + m, gg + m, bb + m  # 加偏移后返回


def rgb_to_hsv_np(rgb):
    """数组版 RGB→HSV；rgb 形状 (...,3) 且已归一化到 0..1，返回 (h,s,v) 三个数组。"""
    r = rgb[..., 0]  # 红通道
    g = rgb[..., 1]  # 绿通道
    b = rgb[..., 2]  # 蓝通道
    max_v = np.max(rgb, axis=-1)  # 最大通道 = 明度
    min_v = np.min(rgb, axis=-1)  # 最小通道
    delta = max_v - min_v  # 色差
    v = max_v  # 明度输出
    s = np.where(max_v <= EPS, 0.0, delta / np.maximum(max_v, EPS))  # 饱和，防零除
    h = np.zeros_like(max_v)  # 色相初值
    mask_r = (max_v == r) & (delta > EPS)  # 红区掩膜
    mask_g = (max_v == g) & (~mask_r) & (delta > EPS)  # 绿区掩膜（红优先）
    mask_b = (delta > EPS) & (~mask_r) & (~mask_g)  # 蓝区掩膜（剩下都是蓝）
    h = np.where(mask_r, 60.0 * (((g - b) / np.maximum(delta, EPS)) % 6.0), h)  # 红区公式
    h = np.where(mask_g, 60.0 * ((b - r) / np.maximum(delta, EPS) + 2.0), h)  # 绿区公式
    h = np.where(mask_b, 60.0 * ((r - g) / np.maximum(delta, EPS) + 4.0), h)  # 蓝区公式
    h = np.where(h < 0.0, h + 360.0, h)  # 负角度拉回
    return h, s, v  # 三个数组一起交出去


def hsv_to_rgb_np(h, s, v):
    """数组版 HSV→RGB；返回形状 (...,3) 的 0..1 数组。"""
    h = np.mod(h, 360.0)  # 色相归一化
    c = v * s  # 色度
    x = c * (1.0 - np.abs(np.mod(h / 60.0, 2.0) - 1.0))  # 中间分量
    m = v - c  # 提亮偏移
    zero = np.zeros_like(h)  # 常用零数组
    conds = [h < 60.0, h < 120.0, h < 180.0, h < 240.0, h < 300.0]  # 六个扇区判断
    rr = np.select(conds, [c, x, zero, zero, x], default=c)  # 红分量
    gg = np.select(conds, [x, c, c, x, zero], default=zero)  # 绿分量
    bb = np.select(conds, [zero, zero, x, c, c], default=x)  # 蓝分量
    out = np.stack([rr + m, gg + m, bb + m], axis=-1)  # 加偏移后叠成 RGB
    return np.clip(out, 0.0, 1.0)  # 数值稳定：钳回合法区间


def argb(a, r, g, b):
    """把四个通道合成 0xAARRGGBB 整数，和 C# 版保持完全一致的位布局。"""
    return (((int(a) & 0xFF) << 24) | ((int(r) & 0xFF) << 16) | ((int(g) & 0xFF) << 8) | (int(b) & 0xFF))  # 位拼接


def a_of(c):
    """从 0xAARRGGBB 里取 alpha。"""
    return (int(c) >> 24) & 0xFF  # 右移 24 位再掩码


def r_of(c):
    """从 0xAARRGGBB 里取红通道。"""
    return (int(c) >> 16) & 0xFF  # 右移 16 位再掩码


def g_of(c):
    """从 0xAARRGGBB 里取绿通道。"""
    return (int(c) >> 8) & 0xFF  # 右移 8 位再掩码


def b_of(c):
    """从 0xAARRGGBB 里取蓝通道。"""
    return int(c) & 0xFF  # 直接掩码


def noise_hash(x, y, seed):
    """标量确定性哈希噪声：同一坐标永远得到 -1..1 的同一个值，胶片颗粒靠它。"""
    v = (int(x) * 374761393 + int(y) * 668265263 + int(seed) * 2246822519) & 0xFFFFFFFF  # 混合坐标后截 32 位
    v = ((v ^ (v >> 13)) * 1274126177) & 0xFFFFFFFF  # 第一次混淆
    v ^= v >> 16  # 第二次混淆
    return (v & 0xFFFF) / 32767.5 - 1.0  # 映射到 -1..1


def noise_hash_np(x, y, seed):
    """数组版哈希噪声：x/y 为整数数组，返回同形状的 -1..1 浮点数组。"""
    x = np.asarray(x, dtype=np.uint32)  # 转无符号 32 位
    y = np.asarray(y, dtype=np.uint32)  # 转无符号 32 位
    s = np.uint32((int(seed) * 2246822519) & 0xFFFFFFFF)  # 种子同样截 32 位
    v = x * np.uint32(374761393) + y * np.uint32(668265263) + s  # 混合坐标，uint32 自然回绕
    v = (v ^ (v >> np.uint32(13))) * np.uint32(1274126177)  # 第一次混淆
    v = v ^ (v >> np.uint32(16))  # 第二次混淆
    return (v & np.uint32(0xFFFF)).astype(np.float32) / np.float32(32767.5) - np.float32(1.0)  # 映射到 -1..1


def invert3x3(m):
    """3×3 矩阵求逆，用于 sRGB→目标色彩空间的组合矩阵。"""
    det = (m[0] * (m[4] * m[8] - m[5] * m[7])  # 行列式第一项
           - m[1] * (m[3] * m[8] - m[5] * m[6])  # 第二项
           + m[2] * (m[3] * m[7] - m[4] * m[6]))  # 第三项
    if abs(det) < 1e-12:  # 奇异矩阵兜底
        return [1, 0, 0, 0, 1, 0, 0, 0, 1]  # 返回单位阵，宁可不转也别炸
    inv = 1.0 / det  # 逆行列式
    return [(m[4] * m[8] - m[5] * m[7]) * inv, (m[2] * m[7] - m[1] * m[8]) * inv, (m[1] * m[5] - m[2] * m[4]) * inv,
            # 第一行
            (m[5] * m[6] - m[3] * m[8]) * inv, (m[0] * m[8] - m[2] * m[6]) * inv, (m[2] * m[3] - m[0] * m[5]) * inv,
            # 第二行
            (m[3] * m[7] - m[4] * m[6]) * inv, (m[1] * m[6] - m[0] * m[7]) * inv,
            (m[0] * m[4] - m[1] * m[3]) * inv]  # 第三行
