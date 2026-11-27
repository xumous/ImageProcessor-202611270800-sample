# -*- coding: utf-8 -*-
# =============================================================================
# xu_film.py —— 胶片与相纸资料库 + 外观渲染（Python / numpy 版）
# 作者：徐某
# 说明：每款胶片都有一组“可测量参数”：对比、饱和、暖调、肩部/趾部、颗粒倾向、
#       光晕倾向、暗部/高光染色、3×3 色彩矩阵。渲染时按这些参数做逐像素变换。
#       资料值与 shared/data/films.json 完全一致，徐某逐条核对过三遍。
#       这一晚徐某写到凌晨两点，窗外正好有胶片显影液的蓝光，他说那是灵感。
# =============================================================================

import math  # 标量数学
import numpy as np  # 向量化运算

from xu_bitmap import XuBitmap  # 图像容器
from xu_math import clamp, clamp_int, srgb_to_linear, linear_to_srgb, luma709_np, unit_to_byte  # 公共数学
from xu_imageops import estimate_auto_exposure_ev  # 自动测光复用像素算子

# 15 款胶片 + none：字段与原作 xu_film.cpp 一一对应，徐某一个都没改。
FILMS = [
    dict(id="none", nameZh="无（数字直出）", nameEn="None (Digital)", group="none", contrast=0.35, saturation=1.00,
         warmth=0.00, lift=0.000, shoulder=0.10, toe=0.00, grainHint=0.0, halationHint=0.0, monochrome=False,
         shadowTint=[0.0, 0.0, 0.0], highlightTint=[0.0, 0.0, 0.0], matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 数字直出
    dict(id="kodak_portra_400", nameZh="柯达 Portra 400", nameEn="Kodak Portra 400", group="negative", contrast=0.42,
         saturation=0.98, warmth=0.22, lift=0.020, shoulder=0.45, toe=0.18, grainHint=18.0, halationHint=28.0,
         monochrome=False, shadowTint=[0.012, 0.006, 0.020], highlightTint=[0.020, 0.014, -0.004],
         matrix=[1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97]),  # 人像负片
    dict(id="kodak_ektar_100", nameZh="柯达 Ektar 100", nameEn="Kodak Ektar 100", group="negative", contrast=0.58,
         saturation=1.16, warmth=-0.04, lift=0.004, shoulder=0.30, toe=0.30, grainHint=10.0, halationHint=16.0,
         monochrome=False, shadowTint=[-0.004, 0.0, 0.010], highlightTint=[0.006, 0.010, -0.004],
         matrix=[1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05]),  # 细腻负片
    dict(id="kodak_gold_200", nameZh="柯达 Gold 200", nameEn="Kodak Gold 200", group="negative", contrast=0.50,
         saturation=1.06, warmth=0.30, lift=0.026, shoulder=0.42, toe=0.22, grainHint=26.0, halationHint=22.0,
         monochrome=False, shadowTint=[0.018, 0.010, -0.006], highlightTint=[0.030, 0.018, -0.012],
         matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 暖调负片
    dict(id="kodak_ultramax_400", nameZh="柯达 UltraMax 400", nameEn="Kodak UltraMax 400", group="negative",
         contrast=0.47, saturation=1.04, warmth=0.18, lift=0.030, shoulder=0.40, toe=0.24, grainHint=30.0,
         halationHint=26.0, monochrome=False, shadowTint=[0.012, 0.008, 0.0], highlightTint=[0.022, 0.014, -0.008],
         matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 万能负片
    dict(id="fujifilm_superia_400", nameZh="富士 Superia 400", nameEn="Fujifilm Superia 400", group="negative",
         contrast=0.50, saturation=1.08, warmth=-0.10, lift=0.018, shoulder=0.38, toe=0.26, grainHint=28.0,
         halationHint=20.0, monochrome=False, shadowTint=[-0.010, 0.012, 0.016],
         highlightTint=[0.004, 0.010, -0.010], matrix=[0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0]),  # 青调负片
    dict(id="fujifilm_velvia_50", nameZh="富士 Velvia 50", nameEn="Fujifilm Velvia 50", group="positive",
         contrast=0.72, saturation=1.30, warmth=-0.06, lift=0.000, shoulder=0.22, toe=0.42, grainHint=8.0,
         halationHint=10.0, monochrome=False, shadowTint=[-0.006, 0.0, 0.012], highlightTint=[0.010, 0.006, -0.006],
         matrix=[1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10]),  # 风光反转片
    dict(id="fujifilm_provia_100f", nameZh="富士 Provia 100F", nameEn="Fujifilm Provia 100F", group="positive",
         contrast=0.56, saturation=1.10, warmth=-0.02, lift=0.006, shoulder=0.32, toe=0.28, grainHint=12.0,
         halationHint=12.0, monochrome=False, shadowTint=[0.0, 0.0, 0.0], highlightTint=[0.0, 0.0, 0.0],
         matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 标准反转片
    dict(id="kodak_portra_800", nameZh="柯达 Portra 800", nameEn="Kodak Portra 800", group="negative",
         contrast=0.44, saturation=0.98, warmth=0.26, lift=0.035, shoulder=0.52, toe=0.18, grainHint=34.0,
         halationHint=34.0, monochrome=False, shadowTint=[0.014, 0.008, 0.020],
         highlightTint=[0.024, 0.016, -0.008], matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 高感人像
    dict(id="cinestill_800t", nameZh="Cinestill 800T", nameEn="Cinestill 800T", group="negative", contrast=0.48,
         saturation=1.02, warmth=-0.24, lift=0.030, shoulder=0.46, toe=0.20, grainHint=32.0, halationHint=82.0,
         monochrome=False, shadowTint=[-0.012, 0.0, 0.030], highlightTint=[0.030, 0.010, -0.010],
         matrix=[1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08]),  # 钨丝灯负片
    dict(id="kodak_trix_400", nameZh="柯达 Tri-X 400", nameEn="Kodak Tri-X 400", group="bw", contrast=0.68,
         saturation=0.00, warmth=0.00, lift=0.020, shoulder=0.35, toe=0.40, grainHint=38.0, halationHint=0.0,
         monochrome=True, shadowTint=[0.0, 0.0, 0.0], highlightTint=[0.0, 0.0, 0.0],
         matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 经典黑白
    dict(id="ilford_hp5_400", nameZh="伊尔福 HP5 Plus 400", nameEn="Ilford HP5 Plus 400", group="bw", contrast=0.60,
         saturation=0.00, warmth=0.00, lift=0.030, shoulder=0.42, toe=0.34, grainHint=44.0, halationHint=0.0,
         monochrome=True, shadowTint=[0.0, 0.0, 0.0], highlightTint=[0.0, 0.0, 0.0],
         matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 粗颗粒黑白
    dict(id="fujifilm_acros_100", nameZh="富士 Acros 100 II", nameEn="Fujifilm Acros 100 II", group="bw",
         contrast=0.55, saturation=0.00, warmth=0.00, lift=0.010, shoulder=0.30, toe=0.36, grainHint=12.0,
         halationHint=0.0, monochrome=True, shadowTint=[0.0, 0.0, 0.0], highlightTint=[0.0, 0.0, 0.0],
         matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 细腻黑白
    dict(id="kodak_kodachrome_64", nameZh="柯达 Kodachrome 64", nameEn="Kodak Kodachrome 64", group="positive",
         contrast=0.66, saturation=1.14, warmth=0.12, lift=0.008, shoulder=0.30, toe=0.38, grainHint=14.0,
         halationHint=14.0, monochrome=False, shadowTint=[0.010, 0.0, -0.008],
         highlightTint=[0.020, 0.012, -0.014], matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 老反转片
    dict(id="agfa_vista_200", nameZh="爱克发 Vista 200", nameEn="Agfa Vista 200", group="negative", contrast=0.52,
         saturation=1.10, warmth=0.16, lift=0.024, shoulder=0.40, toe=0.28, grainHint=30.0, halationHint=24.0,
         monochrome=False, shadowTint=[0.016, 0.004, -0.004], highlightTint=[0.024, 0.010, -0.012],
         matrix=[1, 0, 0, 0, 1, 0, 0, 0, 1]),  # 柔和负片
    dict(id="lomography_color_800", nameZh="乐魔 Color 800", nameEn="Lomography Color 800", group="negative",
         contrast=0.58, saturation=1.22, warmth=0.10, lift=0.040, shoulder=0.48, toe=0.30, grainHint=40.0,
         halationHint=30.0, monochrome=False, shadowTint=[0.020, -0.004, 0.018],
         highlightTint=[0.020, 0.016, -0.006], matrix=[1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12]),  # 玩乐负片
]

# 7 款相纸 + none：字段来自规格表，徐某连小数点后的零都保留了。
PRINTS = [
    dict(id="none", nameZh="无（直接扫描）", nameEn="None (Direct Scan)", group="none", contrast=0.40,
         paperWhite=1.0, blackDensity=0.0, warmth=0.0, saturation=1.0, gamma=1.0, monochrome=False),  # 无相纸
    dict(id="kodak_portra_endura", nameZh="柯达 Portra Endura", nameEn="Kodak Portra Endura", group="still",
         contrast=0.45, paperWhite=0.975, blackDensity=0.035, warmth=0.10, saturation=1.02, gamma=1.0,
         monochrome=False),  # 人像相纸
    dict(id="kodak_supra_endura", nameZh="柯达 Supra Endura", nameEn="Kodak Supra Endura", group="still",
         contrast=0.50, paperWhite=0.965, blackDensity=0.045, warmth=0.04, saturation=1.06, gamma=1.02,
         monochrome=False),  # 高饱和相纸
    dict(id="fujifilm_crystal_archive", nameZh="富士 Crystal Archive", nameEn="Fujifilm Crystal Archive",
         group="still", contrast=0.48, paperWhite=0.985, blackDensity=0.030, warmth=-0.06, saturation=1.04,
         gamma=1.0, monochrome=False),  # 冷调相纸
    dict(id="kodak_ektacolor_edge", nameZh="柯达 Ektacolor Edge", nameEn="Kodak Ektacolor Edge", group="cine",
         contrast=0.55, paperWhite=0.955, blackDensity=0.055, warmth=0.02, saturation=1.08, gamma=1.05,
         monochrome=False),  # 电影相纸
    dict(id="cinestill_c41", nameZh="Cinestill C-41", nameEn="Cinestill C-41", group="cine", contrast=0.52,
         paperWhite=0.950, blackDensity=0.060, warmth=-0.02, saturation=1.05, gamma=1.03, monochrome=False),  # C41 相纸
    dict(id="ilford_multigrade_rc", nameZh="伊尔福 Multigrade RC", nameEn="Ilford Multigrade RC", group="bw",
         contrast=0.62, paperWhite=0.970, blackDensity=0.040, warmth=0.0, saturation=0.0, gamma=1.0,
         monochrome=True),  # 黑白 RC
    dict(id="kodak_polycontrast", nameZh="柯达 Polycontrast", nameEn="Kodak Polycontrast", group="bw",
         contrast=0.58, paperWhite=0.965, blackDensity=0.045, warmth=0.0, saturation=0.0, gamma=1.0,
         monochrome=True),  # 黑白可变反差
]


def films():
    """返回胶片列表（副本引用即可，资料是只读的）。"""
    return FILMS  # 直接给出常量表


def prints():
    """返回相纸列表。"""
    return PRINTS  # 直接给出常量表


def find_film(film_id):
    """按 id 找胶片，找不到返回 None。"""
    for f in FILMS:  # 遍历
        if f["id"] == film_id:  # 命中
            return f  # 返回资料
    return None  # 未找到


def find_print(print_id):
    """按 id 找相纸。"""
    for p in PRINTS:  # 遍历
        if p["id"] == print_id:  # 命中
            return p  # 返回资料
    return None  # 未找到


def auto_exposure_ev(source, film):
    """自动测光：数字测光按胶片宽容度打折。"""
    ev = estimate_auto_exposure_ev(source)  # 数字测光
    if film is None:  # 没胶片
        return ev * 0.8  # 保守
    if film["group"] == "positive":  # 反转片
        return ev * 0.7  # 更保守
    if film["group"] == "bw":  # 黑白
        return ev * 0.9  # 适中
    return ev  # 负片正常


def apply(source, p):
    """胶片渲染主函数：线性光曝光 → 矩阵 → 1025 点特性曲线 → 黑白/饱和 → 染色 → EDR → sRGB。"""
    film = find_film(p.filmStock)  # 胶片
    paper = find_print(p.printStock)  # 相纸
    if (film is None and paper is None) or p.filmStrength <= 0:  # 无胶片
        return source.clone()  # 原样返回
    if (film is not None and film["id"] == "none" and paper is not None and paper["id"] == "none"
            and abs(p.filmExposure) < 1e-6 and abs(p.printExposure) < 1e-6):  # 全中性
        return source.clone()  # 省一次遍历
    auto_ev = auto_exposure_ev(source, film) if p.autoExposure else 0.0  # 自动测光
    exposure_gain = 2.0 ** (p.filmExposure + p.printExposure + auto_ev)  # 总曝光
    strength = clamp(p.filmStrength, 0, 1)  # 混合强度
    preflash_lift = clamp(p.preflash / 100.0, 0, 1) * 0.10  # 预闪底灰
    y_shift = clamp(p.printY / 100.0, -1, 1)  # 黄滤镜
    m_shift = clamp(p.printM / 100.0, -1, 1)  # 洋红滤镜
    filter_gain_b = clamp(1.0 - y_shift * 0.18, 0.45, 1.8)  # 蓝增益
    filter_gain_g = clamp(1.0 - m_shift * 0.18, 0.45, 1.8)  # 绿增益
    edr = bool(p.edrEnabled)  # 扩展动态范围
    decode = srgb_to_linear(np.arange(256, dtype=np.float32) / 255.0)  # 解码表
    lut_n = 1024  # 曲线采样数
    contrast = film["contrast"] if film else 0.4  # 胶片对比
    toe = film["toe"] if film else 0.15  # 趾部
    shoulder = film["shoulder"] if film else 0.3  # 肩部
    lift = film["lift"] if film else 0.0  # 抬升
    paper_contrast = paper["contrast"] if paper else 0.4  # 相纸对比
    paper_white = paper["paperWhite"] if paper else 1.0  # 纸白
    black_density = paper["blackDensity"] if paper else 0.0  # 黑密度
    paper_gamma = paper["gamma"] if paper else 1.0  # 相纸伽马
    xs = np.arange(lut_n + 1, dtype=np.float64) / lut_n  # 输入网格
    s_curve = xs * xs * (3.0 - 2.0 * xs)  # 基础 S 曲线
    y = xs * (1 - contrast * 0.75) + s_curve * (contrast * 0.75)  # 按对比混合
    y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y))  # 压深阴影
    y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y)  # 压高光
    y = y * (1.0 - lift) + lift * (1.0 - np.exp(-xs * 6.0))  # 抬暗部
    print_v = black_density + y * (paper_white - black_density)  # 相纸映射
    print_v = np.clip(print_v, 0, 1)  # 钳制
    print_v = np.power(print_v, 1.0 / max(0.2, paper_gamma))  # 相纸伽马
    print_v = print_v * (1 - paper_contrast * 0.5) + (print_v * print_v * (3.0 - 2.0 * print_v)) * (
            paper_contrast * 0.5)  # 相纸对比
    tone_lut = np.clip(print_v, 0, 1)  # 最终的 1025 点曲线
    enc_n = 4096  # 编码表采样数
    enc_vals = np.arange(enc_n + 1, dtype=np.float32) / enc_n  # 编码输入
    encode = np.clip(np.round(linear_to_srgb(enc_vals) * 255.0), 0, 255).astype(np.uint8)  # 编码表
    m = film["matrix"] if film else [1, 0, 0, 0, 1, 0, 0, 0, 1]  # 矩阵
    saturation = film["saturation"] if film else 1.0  # 胶片饱和
    warmth = (film["warmth"] if film else 0.0) + (paper["warmth"] if paper else 0.0)  # 暖调
    paper_sat = paper["saturation"] if paper else 1.0  # 相纸饱和
    total_sat = saturation * paper_sat  # 总饱和
    mono = bool((film and film["monochrome"]) or (paper and paper["monochrome"]))  # 黑白
    pix = source.pixels  # 原像素
    orig = pix[..., :3].astype(np.float32) / 255.0  # 原 RGB 归一
    r = decode[pix[..., 0]] * exposure_gain + preflash_lift  # 线性化 + 曝光 + 预闪
    g = decode[pix[..., 1]] * exposure_gain + preflash_lift  # 绿
    b = decode[pix[..., 2]] * exposure_gain + preflash_lift  # 蓝
    b = b * filter_gain_b  # 黄滤镜
    g = g * filter_gain_g  # 洋红滤镜
    mr = m[0] * r + m[1] * g + m[2] * b  # 矩阵红
    mg = m[3] * r + m[4] * g + m[5] * b  # 矩阵绿
    mb = m[6] * r + m[7] * g + m[8] * b  # 矩阵蓝
    r = np.interp(np.clip(mr, 0, 1), xs, tone_lut)  # 特性曲线红
    g = np.interp(np.clip(mg, 0, 1), xs, tone_lut)  # 特性曲线绿
    b = np.interp(np.clip(mb, 0, 1), xs, tone_lut)  # 特性曲线蓝
    if mono:  # 黑白
        luma_m = 0.28 * r + 0.62 * g + 0.10 * b  # 黑白权重
        r = g = b = luma_m  # 三通道相等
    else:  # 彩色饱和
        luma = 0.2126 * r + 0.7152 * g + 0.0722 * b  # 亮度
        r = luma + (r - luma) * total_sat  # 红饱和
        g = luma + (g - luma) * total_sat  # 绿饱和
        b = luma + (b - luma) * total_sat  # 蓝饱和
    luma2 = 0.2126 * r + 0.7152 * g + 0.0722 * b  # 染色用亮度
    shadow_w = (1 - luma2) * (1 - luma2)  # 阴影权重
    high_w = luma2 * luma2  # 高光权重
    tr = np.zeros_like(r)  # 红染色
    tg = np.zeros_like(g)  # 绿染色
    tb = np.zeros_like(b)  # 蓝染色
    if film is not None:  # 胶片染色
        tr += film["shadowTint"][0] * shadow_w + film["highlightTint"][0] * high_w  # 红
        tg += film["shadowTint"][1] * shadow_w + film["highlightTint"][1] * high_w  # 绿
        tb += film["shadowTint"][2] * shadow_w + film["highlightTint"][2] * high_w  # 蓝
    tr += warmth * 0.02 * (0.4 + high_w)  # 暖红
    tb -= warmth * 0.02 * (0.4 + high_w)  # 暖减蓝
    r = np.clip(r + tr, 0, 1)  # 钳制红
    g = np.clip(g + tg, 0, 1)  # 钳制绿
    b = np.clip(b + tb, 0, 1)  # 钳制蓝
    if edr:  # 扩展动态范围
        kk = 0.12  # Reinhard 系数
        r = r * (1 + kk) / (1 + kk * r)  # 红
        g = g * (1 + kk) / (1 + kk * g)  # 绿
        b = b * (1 + kk) / (1 + kk * b)  # 蓝
    er = encode[np.clip((r * enc_n + 0.5).astype(np.int32), 0, enc_n)]  # 编码红
    eg = encode[np.clip((g * enc_n + 0.5).astype(np.int32), 0, enc_n)]  # 编码绿
    eb = encode[np.clip((b * enc_n + 0.5).astype(np.int32), 0, enc_n)]  # 编码蓝
    fr = np.clip(np.round(orig[..., 0] * 255.0 * (1 - strength) + er * strength), 0, 255)  # 按强度混合红
    fg = np.clip(np.round(orig[..., 1] * 255.0 * (1 - strength) + eg * strength), 0, 255)  # 绿
    fb = np.clip(np.round(orig[..., 2] * 255.0 * (1 - strength) + eb * strength), 0, 255)  # 蓝
    dst = source.clone()  # 结果
    dst.pixels[..., 0] = fr.astype(np.uint8)  # 写红
    dst.pixels[..., 1] = fg.astype(np.uint8)  # 写绿
    dst.pixels[..., 2] = fb.astype(np.uint8)  # 写蓝
    return dst  # 返回
