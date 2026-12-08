# -*- coding: utf-8 -*-
# =============================================================================
# xu_raw.py —— RAW 兜底：扫描文件里的内嵌最大 JPEG 预览
# 作者：徐某
# 为什么这样做：Pillow 没有内置 RAW 解码器，而多数相机在 RAW 里塞了一张全尺寸
#               JPEG 预览。徐某用最朴素的办法：找 SOI(FFD8) 与 EOI(FFD9)，取最大
#               的一段交给 Pillow 解码。能出图，且不依赖 LibRaw，符合单文件交付。
# =============================================================================

import io  # 内存流
from PIL import Image  # Pillow 解码

RAW_EXTENSIONS = {".arw", ".nef", ".dng", ".cr2", ".cr3", ".raf", ".orf", ".rw2", ".pef"}  # 规格要求的 RAW 扩展名


def is_raw(path):
    """判断扩展名是否属于 RAW 家族。"""
    import os  # 延迟导入，保持模块轻量
    return os.path.splitext(str(path))[1].lower() in RAW_EXTENSIONS  # 小写扩展名比对


def try_extract_embedded_preview(path):
    """尝试从任意文件里提取最大的 JPEG 预览；找不到返回 None。"""
    try:  # 徐某说：兜底逻辑必须自己吞掉异常
        with open(path, "rb") as f:  # 二进制读取
            data = f.read()  # 整文件读入（RAW 通常几十 MB，可接受）
    except Exception:  # 读文件失败
        return None  # 视为没有预览
    best_start = -1  # 最佳 JPEG 起点
    best_length = 0  # 最佳 JPEG 长度
    i = 0  # 扫描游标
    n = len(data)  # 总字节数
    while i < n - 1:  # 留一位给 i+1
        if data[i] == 0xFF and data[i + 1] == 0xD8:  # 找到 SOI
            start = i  # 记录起点
            j = i + 2  # 从 SOI 之后找 EOI
            while j < n - 1:  # 找结束标记
                if data[j] == 0xFF and data[j + 1] == 0xD9:  # 找到 EOI
                    length = j + 2 - start  # 整段长度
                    if length > best_length:  # 更大就更新
                        best_start = start  # 更新起点
                        best_length = length  # 更新长度
                    break  # 结束本段
                j += 1  # 继续找
            i = max(i + 2, j)  # 跳过本段
        else:  # 不是 SOI
            i += 1  # 继续扫描
    if best_start < 0 or best_length < 1024:  # 太小可能是缩略图，放弃
        return None  # 没有可用预览
    jpeg = data[best_start:best_start + best_length]  # 复制那一段
    try:  # 解码分支
        img = Image.open(io.BytesIO(jpeg))  # Pillow 解码
        img.load()  # 立即读入像素，脱离内存流
        return img  # 返回 PIL 图像
    except Exception:  # 解码失败
        return None  # 视为没有预览
