# -*- coding: utf-8 -*-
# =============================================================================
# xu_bitmap.py —— 位图容器：把 numpy 数组包成可高速运算的图像对象
# 作者：徐某
# 说明：C# 版用 int[] 存 0xAARRGGBB；Python 版换成 numpy 的 (高, 宽, 4) uint8 数组，
#       通道顺序 RGBA，内存连续、切片方便，所有算子都能一次算整张图。徐某把
#       “取像素、双线性、旋转、裁剪、保存”这些基础动作集中在这里，算法文件就干净了。
# =============================================================================

import io  # 内存流：RAW 内嵌 JPEG 需要
import os  # 路径处理
from PIL import Image, ImageFile  # Pillow：解码、保存、绘图（徐某只信它稳定）
import numpy as np  # 数组运算

from xu_math import clamp, clamp_int  # 复用公共钳制
from xu_raw import try_extract_embedded_preview  # RAW 兜底：扫描内嵌最大 JPEG
from xu_math import argb as make_argb  # ARGB 合成小工具

ImageFile.LOAD_TRUNCATED_IMAGES = True  # 徐某说：有些扫描件尾部损坏，能读多少算多少


class XuBitmap:
    """徐某的图像容器：宽、高、RGBA 像素数组。"""

    def __init__(self, width, height, fill_alpha=0):
        """构造空图；尺寸非法时至少 1×1，避免后续除零。"""
        self.width = max(1, int(width))  # 宽至少 1
        self.height = max(1, int(height))  # 高至少 1
        self.pixels = np.zeros((self.height, self.width, 4), dtype=np.uint8)  # RGBA 数组清零
        if fill_alpha:  # 需要不透明底色时
            self.pixels[..., 3] = np.uint8(fill_alpha)  # 统一写 alpha

    # ------------------------------------------------------------------
    # 构造与转换
    # ------------------------------------------------------------------

    @staticmethod
    def from_pil(image):
        """从 PIL.Image 构造：统一转 RGBA，再拷进 numpy。"""
        if image is None:  # 空图
            return None  # 返回空
        rgba = image.convert("RGBA")  # 统一像素格式，保证每像素四字节
        bmp = XuBitmap(rgba.width, rgba.height)  # 新容器
        bmp.pixels = np.array(rgba, dtype=np.uint8)  # 数组拷贝（不是视图，避免 PIL 关闭后失效）
        return bmp  # 返回

    @staticmethod
    def from_file(path):
        """从文件读取：先常规解码；失败再尝试 RAW 内嵌最大 JPEG 预览。"""
        try:  # 常规格式分支
            with Image.open(path) as img:  # Pillow 打开
                return XuBitmap.from_pil(img)  # 转换
        except Exception:  # 常规解码失败
            preview = try_extract_embedded_preview(path)  # 纯代码扫描内嵌 JPEG
            if preview is not None:  # 找到预览
                return XuBitmap.from_pil(preview)  # 用它兜底
            raise  # 都失败则抛给上层提示

    @staticmethod
    def from_bytes(data):
        """从内存字节解码（自检、剪贴板、RAW 预览都用得到）。"""
        with Image.open(io.BytesIO(data)) as img:  # 内存流打开
            return XuBitmap.from_pil(img)  # 转换

    def to_pil(self):
        """转回 PIL.Image；显示、保存、合成水印都要用。"""
        return Image.fromarray(np.ascontiguousarray(self.pixels), mode="RGBA")  # 连续内存更安全

    def clone(self):
        """深拷贝一张图，算法里“先复制后处理”的标准起手式。"""
        c = XuBitmap(self.width, self.height)  # 新容器
        c.pixels = self.pixels.copy()  # 复制像素
        return c  # 返回

    # ------------------------------------------------------------------
    # 像素读写
    # ------------------------------------------------------------------

    def get(self, x, y):
        """取像素（越界钳制到边缘），返回 0xAARRGGBB，与 C# 版语义一致。"""
        x = clamp_int(int(x), 0, self.width - 1)  # 钳制 x
        y = clamp_int(int(y), 0, self.height - 1)  # 钳制 y
        p = self.pixels[y, x]  # 取 RGBA
        return make_argb(p[3], p[0], p[1], p[2])  # 合成 ARGB 整数

    def set(self, x, y, rgba):
        """写像素（越界忽略）；rgba 是长度为 4 的序列。"""
        if 0 <= x < self.width and 0 <= y < self.height:  # 边界检查
            self.pixels[y, x] = np.asarray(rgba, dtype=np.uint8)  # 写入

    def sample_bilinear(self, x, y):
        """双线性采样：坐标可为小数，越界钳制，返回 0xAARRGGBB。"""
        cx = clamp(float(x), 0.0, self.width - 1)  # 钳制 x
        cy = clamp(float(y), 0.0, self.height - 1)  # 钳制 y
        x0 = int(np.floor(cx))  # 左上整数坐标
        y0 = int(np.floor(cy))  # 左上整数坐标
        x1 = min(x0 + 1, self.width - 1)  # 右下
        y1 = min(y0 + 1, self.height - 1)  # 右下
        fx = cx - x0  # 横向权重
        fy = cy - y0  # 纵向权重
        p00 = self.pixels[y0, x0].astype(np.float32)  # 左上
        p10 = self.pixels[y0, x1].astype(np.float32)  # 右上
        p01 = self.pixels[y1, x0].astype(np.float32)  # 左下
        p11 = self.pixels[y1, x1].astype(np.float32)  # 右下
        value = ((1 - fx) * (1 - fy) * p00 + fx * (1 - fy) * p10
                 + (1 - fx) * fy * p01 + fx * fy * p11)  # 四邻域加权
        v = np.clip(np.round(value), 0, 255).astype(np.uint8)  # 四舍五入并钳制
        return make_argb(v[3], v[0], v[1], v[2])  # 合成 ARGB

    # ------------------------------------------------------------------
    # 缩放
    # ------------------------------------------------------------------

    def resample(self, width, height):
        """双线性缩放，目标尺寸任意；向量化实现，大图也不会慢成蜗牛。"""
        width = max(1, int(width))  # 目标宽至少 1
        height = max(1, int(height))  # 目标高至少 1
        sx = self.width / width  # 横向比例
        sy = self.height / height  # 纵向比例
        xs = (np.arange(width, dtype=np.float32) + 0.5) * sx - 0.5  # 对齐像素中心的源 x
        ys = (np.arange(height, dtype=np.float32) + 0.5) * sy - 0.5  # 对齐像素中心的源 y
        xs = np.clip(xs, 0.0, self.width - 1)  # 钳制左边界
        ys = np.clip(ys, 0.0, self.height - 1)  # 钳制上边界
        x0 = np.floor(xs).astype(np.int32)  # 左列
        y0 = np.floor(ys).astype(np.int32)  # 上行
        x1 = np.minimum(x0 + 1, self.width - 1)  # 右列
        y1 = np.minimum(y0 + 1, self.height - 1)  # 下行
        fx = (xs - x0)[None, :, None]  # 横向权重形状 (1,W,1)
        fy = (ys - y0)[:, None, None]  # 纵向权重形状 (H,1,1)
        src = self.pixels.astype(np.float32)  # 转浮点
        top = src[y0][:, x0] * (1 - fx) + src[y0][:, x1] * fx  # 上边插值
        bottom = src[y1][:, x0] * (1 - fx) + src[y1][:, x1] * fx  # 下边插值
        out = top * (1 - fy) + bottom * fy  # 纵向插值
        bmp = XuBitmap(width, height)  # 新容器
        bmp.pixels = np.clip(np.round(out), 0, 255).astype(np.uint8)  # 写回
        return bmp  # 返回

    def fit_preview(self, max_edge):
        """按长边限制缩放，用于预览加速。"""
        long_edge = max(self.width, self.height)  # 原长边
        if long_edge <= max_edge:  # 已经够小
            return self.clone()  # 直接复制
        scale = max_edge / long_edge  # 比例
        return self.resample(round(self.width * scale), round(self.height * scale))  # 缩放

    # ------------------------------------------------------------------
    # 几何
    # ------------------------------------------------------------------

    def rotate_quarter(self, turns):
        """90 度旋转，turns 取 0..3（顺时针）。"""
        t = ((int(turns) % 4) + 4) % 4  # 归一到 0..3
        bmp = XuBitmap(self.width, self.height)  # 先占位
        if t == 0:  # 不转
            bmp.pixels = self.pixels.copy()  # 复制即可
        elif t == 1:  # 顺时针 90 度
            bmp.pixels = np.rot90(self.pixels, k=-1).copy()  # numpy 负 k 为顺时针
        elif t == 2:  # 180 度
            bmp.pixels = np.rot90(self.pixels, k=2).copy()  # 转两次
        else:  # 顺时针 270 度
            bmp.pixels = np.rot90(self.pixels, k=1).copy()  # 逆时针一次等价
        bmp.height, bmp.width = bmp.pixels.shape[0], bmp.pixels.shape[1]  # 更新尺寸（90 度会互换）
        return bmp  # 返回

    def flip(self, horizontal, vertical):
        """水平/垂直翻转。"""
        bmp = XuBitmap(self.width, self.height)  # 新容器
        data = self.pixels  # 源数组
        if horizontal:  # 水平翻转
            data = data[:, ::-1, :]  # 列反向
        if vertical:  # 垂直翻转
            data = data[::-1, :, :]  # 行反向
        bmp.pixels = np.ascontiguousarray(data)  # 连续内存
        return bmp  # 返回

    def rotate_free(self, degrees):
        """任意角度旋转：扩画布、透明填充，再自动裁掉透明角。"""
        rad = float(degrees) * np.pi / 180.0  # 度转弧度
        cos = np.cos(rad)  # 余弦预计算
        sin = np.sin(rad)  # 正弦预计算
        cw = abs(self.width * cos) + abs(self.height * sin)  # 旋转后包围盒宽
        ch = abs(self.width * sin) + abs(self.height * cos)  # 旋转后包围盒高
        nw = max(1, int(np.ceil(cw)))  # 新画布宽
        nh = max(1, int(np.ceil(ch)))  # 新画布高
        cx = (self.width - 1) / 2.0  # 原中心 x
        cy = (self.height - 1) / 2.0  # 原中心 y
        ncx = (nw - 1) / 2.0  # 新中心 x
        ncy = (nh - 1) / 2.0  # 新中心 y
        yy, xx = np.mgrid[0:nh, 0:nw]  # 目标像素网格
        dx = xx - ncx  # 相对新中心 x
        dy = yy - ncy  # 相对新中心 y
        src_x = dx * cos + dy * sin + cx  # 逆变换到源 x
        src_y = -dx * sin + dy * cos + cy  # 逆变换到源 y
        valid = (src_x >= 0) & (src_y >= 0) & (src_x <= self.width - 1) & (src_y <= self.height - 1)  # 有效区
        out = np.zeros((nh, nw, 4), dtype=np.uint8)  # 透明画布
        out[valid] = self._bilinear_arrays(src_x[valid], src_y[valid])  # 只对有效区采样
        bmp = XuBitmap(nw, nh)  # 新容器
        bmp.pixels = out  # 写回
        return bmp.trim_transparent()  # 裁掉透明边

    def _bilinear_arrays(self, xs, ys):
        """内部工具：对一维坐标数组做双线性采样，返回 (N,4) uint8。"""
        xs = np.clip(xs, 0.0, self.width - 1)  # 钳制 x
        ys = np.clip(ys, 0.0, self.height - 1)  # 钳制 y
        x0 = np.floor(xs).astype(np.int32)  # 左列
        y0 = np.floor(ys).astype(np.int32)  # 上行
        x1 = np.minimum(x0 + 1, self.width - 1)  # 右列
        y1 = np.minimum(y0 + 1, self.height - 1)  # 下行
        fx = (xs - x0)[:, None]  # 横向权重
        fy = (ys - y0)[:, None]  # 纵向权重
        src = self.pixels.astype(np.float32)  # 浮点数组
        top = src[y0, x0] * (1 - fx) + src[y0, x1] * fx  # 上边插值
        bottom = src[y1, x0] * (1 - fx) + src[y1, x1] * fx  # 下边插值
        out = top * (1 - fy) + bottom * fy  # 纵向插值
        return np.clip(np.round(out), 0, 255).astype(np.uint8)  # 转字节

    def trim_transparent(self):
        """裁掉全透明边缘（任意角旋转后常见）。"""
        alpha = self.pixels[..., 3]  # alpha 平面
        ys, xs = np.where(alpha > 8)  # 不透明像素坐标
        if xs.size == 0:  # 全透明
            return self.clone()  # 返回副本，避免调用者拿到 None
        min_x, max_x = int(xs.min()), int(xs.max())  # 横向边界
        min_y, max_y = int(ys.min()), int(ys.max())  # 纵向边界
        if min_x == 0 and min_y == 0 and max_x == self.width - 1 and max_y == self.height - 1:  # 无可裁
            return self.clone()  # 原样复制
        return self.crop(min_x, min_y, max_x - min_x + 1, max_y - min_y + 1)  # 裁剪

    def crop(self, x, y, w, h):
        """像素级裁剪，边界自动钳制。"""
        w = clamp_int(int(w), 1, self.width)  # 宽
        h = clamp_int(int(h), 1, self.height)  # 高
        x = clamp_int(int(x), 0, self.width - w)  # 左
        y = clamp_int(int(y), 0, self.height - h)  # 上
        bmp = XuBitmap(w, h)  # 新容器
        bmp.pixels = self.pixels[y:y + h, x:x + w].copy()  # 切片复制
        return bmp  # 返回

    # ------------------------------------------------------------------
    # 保存与合成
    # ------------------------------------------------------------------

    def save(self, path, fmt=None, quality=95):
        """保存为常见格式；quality 只对 JPEG 生效，ICO 会自动缩到 256 以内。"""
        ext = (fmt or os.path.splitext(path)[1].lstrip(".") or "png").lower()  # 统一小写扩展名
        img = self.to_pil()  # 转 PIL
        if ext in ("jpg", "jpeg"):  # JPEG
            img.convert("RGB").save(path, "JPEG", quality=clamp_int(int(quality), 1, 100), subsampling=0)  # 质量参数
        elif ext == "bmp":  # BMP
            img.convert("RGB").save(path, "BMP")  # 直接保存
        elif ext in ("tif", "tiff"):  # 8 位 TIFF
            img.convert("RGB").save(path, "TIFF")  # Pillow 写标准 TIFF
        elif ext == "ico":  # ICO
            icon = img.convert("RGBA")  # 保 alpha
            if max(icon.width, icon.height) > 256:  # ICO 单边上限 256
                scale = 256.0 / max(icon.width, icon.height)  # 比例
                icon = icon.resize((max(1, int(icon.width * scale)), max(1, int(icon.height * scale))),
                                   Image.LANCZOS)  # 缩小
            icon.save(path, "ICO")  # 保存
        else:  # 默认 PNG
            img.save(path, "PNG")  # 保留 alpha

    def draw_bitmap(self, src, x, y, opacity):
        """把另一张图按 alpha 与全局不透明度合成到本图指定位置（图片水印用）。"""
        a = clamp(opacity, 0.0, 1.0)  # 全局不透明度
        sw, sh = src.width, src.height  # 源尺寸
        x0 = max(0, x)  # 目标起始列
        y0 = max(0, y)  # 目标起始行
        x1 = min(self.width, x + sw)  # 目标结束列
        y1 = min(self.height, y + sh)  # 目标结束行
        if x1 <= x0 or y1 <= y0:  # 完全越界
            return  # 什么都不做
        sx0 = x0 - x  # 源起始列
        sy0 = y0 - y  # 源起始行
        sub = src.pixels[sy0:sy0 + (y1 - y0), sx0:sx0 + (x1 - x0)].astype(np.float32)  # 源区块
        dst = self.pixels[y0:y1, x0:x1].astype(np.float32)  # 目标区块
        sa = (sub[..., 3:4] / 255.0) * a  # 源 alpha × 全局
        da = (dst[..., 3:4] / 255.0)  # 目标 alpha
        out_a = sa + da * (1 - sa)  # over 合成后的 alpha
        out_rgb = (sub[..., :3] * sa + dst[..., :3] * da * (1 - sa)) / np.maximum(out_a, 1e-6)  # over 合成 RGB
        self.pixels[y0:y1, x0:x1, :3] = np.clip(np.round(out_rgb), 0, 255).astype(np.uint8)  # 写回 RGB
        self.pixels[y0:y1, x0:x1, 3] = np.clip(np.round(out_a[..., 0] * 255.0), 0, 255).astype(np.uint8)  # 写回 alpha
