# -*- coding: utf-8 -*-
# =============================================================================
# xu_widgets.py —— 自定义控件：主题、滚动区、滑块行、直方图、曲线、查看器、胶片条
# 作者：徐某
# 说明：tkinter 自带控件太朴素，徐某想让界面有“暗房”味道，于是直方图、曲线、
#       胶片条都用 Canvas 亲手画出来；主题色一变，整体就协调。每一个控件都尽量
#       把“显示”和“回调”分开，主窗口只负责把参数接上，代码才不会缠成一团。
# =============================================================================

import math  # 数学
import tkinter as tk  # tkinter 基础
from tkinter import ttk  # 主题化控件
from PIL import Image, ImageTk  # 位图显示

from xu_bitmap import XuBitmap  # 图像容器
from xu_params import XuParams  # 曲线采样
from xu_math import clamp, clamp_int  # 钳制

# 8 套主题：背景、面板、文字、次要文字、强调色、画布底色。徐某逐套调过对比度。
THEMES = [
    dict(name="透明浅玻璃", bg="#EEF4FA", panel="#FFFFFF", text="#202C3C", sub="#5B6B80", accent="#4A90D9",
         canvas="#0E1016", dark=False),
    dict(name="午夜深玻璃", bg="#141A24", panel="#1C222E", text="#E8F0FA", sub="#93A3BA", accent="#6FB4FF",
         canvas="#0E1016", dark=True),
    dict(name="简约浅玻璃", bg="#F4F7FB", panel="#FFFFFF", text="#212D3A", sub="#5E6E82", accent="#3A86C8",
         canvas="#0E1016", dark=False),
    dict(name="玫瑰晨光", bg="#FCF4F7", panel="#FFFAFC", text="#342228", sub="#8A6B74", accent="#E27B9E",
         canvas="#140F12", dark=False),
    dict(name="森林翡翠", bg="#12201A", panel="#182822", text="#E8F8F0", sub="#8FBBA6", accent="#3FBF8F",
         canvas="#0B120E", dark=True),
    dict(name="极简纯白", bg="#FAFAFC", panel="#FFFFFF", text="#20242A", sub="#616873", accent="#46607A",
         canvas="#0E1016", dark=False),
    dict(name="极简深空", bg="#181A1E", panel="#202228", text="#E6EAF0", sub="#98A0AC", accent="#8FA6C4",
         canvas="#0C0D10", dark=True),
    dict(name="蓝紫霓虹", bg="#161222", panel="#1E1830", text="#E1DCFF", sub="#A79CD0", accent="#9A7BFF",
         canvas="#0B0812", dark=True),
]


class Theme:
    """当前主题的容器：改一次字段，所有控件下次重绘就跟着变。"""

    def __init__(self, index=1):
        """构造：夹紧索引并复制调色板。"""
        self.index = clamp_int(int(index), 0, len(THEMES) - 1)  # 主题索引
        self.apply(self.index)  # 应用一次

    def apply(self, index):
        """切换主题。"""
        self.index = clamp_int(int(index), 0, len(THEMES) - 1)  # 夹紧
        for key, value in THEMES[self.index].items():  # 把字段复制到对象
            if key == "name":  # 主题名不能覆盖 name() 方法
                self.title = value  # 存到 title
                continue  # 跳过
            setattr(self, key, value)  # 动态属性
        return self  # 便于链式

    def name(self):
        """主题中文名。"""
        return THEMES[self.index]["name"]  # 直接查表

    def apply_glass(self, opacity):
        """玻璃不透明度：非 Qt 版用“面板与背景混色”近似半透明玻璃。"""
        if self.index in (0, 1, 2, 3, 4, 7):  # 六套玻璃主题
            k = clamp((100.0 - float(opacity)) / 100.0 * 0.9, 0.0, 0.75)  # 混色比例
            self.panel = _blend_hex(THEMES[self.index]["panel"], THEMES[self.index]["bg"], k)  # 面板向背景靠拢
        return self  # 便于链式


def _blend_hex(c1, c2, t):
    """把两个 #RRGGBB 颜色按 t 混合，返回 #RRGGBB。"""
    a = [int(c1[i:i + 2], 16) for i in (1, 3, 5)]  # 第一个颜色
    b = [int(c2[i:i + 2], 16) for i in (1, 3, 5)]  # 第二个颜色
    return "#%02x%02x%02x" % tuple(clamp_int(int(a[i] * (1 - t) + b[i] * t), 0, 255) for i in range(3))  # 混合


class ScrollArea(tk.Frame):
    """纵向滚动区：Canvas + 内部 Frame + 滚动条，专供参数很多的页签使用。"""

    def __init__(self, master, theme, **kwargs):
        """构造滚动区。"""
        super().__init__(master, bg=theme.panel, **kwargs)  # 外层
        self.theme = theme  # 保存主题
        self.canvas = tk.Canvas(self, bg=theme.panel, highlightthickness=0, bd=0)  # 画布
        self.vbar = ttk.Scrollbar(self, orient="vertical", command=self.canvas.yview)  # 滚动条
        self.canvas.configure(yscrollcommand=self.vbar.set)  # 绑定
        self.canvas.pack(side="left", fill="both", expand=True)  # 画布占满
        self.vbar.pack(side="right", fill="y")  # 滚动条靠右
        self.inner = tk.Frame(self.canvas, bg=theme.panel)  # 内部容器
        self.window = self.canvas.create_window((0, 0), window=self.inner, anchor="nw")  # 嵌入
        self.inner.bind("<Configure>", lambda e: self.canvas.configure(scrollregion=self.canvas.bbox("all")))  # 更新滚动范围
        self.canvas.bind("<Configure>", lambda e: self.canvas.itemconfigure(self.window, width=e.width))  # 跟随宽度
        self.canvas.bind("<Enter>", self._bind_wheel)  # 指针进入时绑定滚轮
        self.canvas.bind("<Leave>", self._unbind_wheel)  # 离开时解绑

    def _bind_wheel(self, _event=None):
        """绑定鼠标滚轮（只在指针位于滚动区时生效，避免抢别的控件的滚轮）。"""
        self.canvas.bind_all("<MouseWheel>", self._on_wheel)  # 全局滚轮

    def _unbind_wheel(self, _event=None):
        """解绑鼠标滚轮。"""
        self.canvas.unbind_all("<MouseWheel>")  # 解除

    def _on_wheel(self, event):
        """滚动。"""
        self.canvas.yview_scroll(int(-event.delta / 120), "units")  # Windows 每次 120

    def restyle(self, theme):
        """换主题时刷新底色。"""
        self.theme = theme  # 更新主题
        self.configure(bg=theme.panel)  # 外层
        self.canvas.configure(bg=theme.panel)  # 画布
        self.inner.configure(bg=theme.panel)  # 内部


class SectionLabel(tk.Label):
    """分组标题：小一号、带强调色，像暗房里贴在药水桶上的标签。"""

    def __init__(self, master, text, theme, **kwargs):
        """构造。"""
        super().__init__(master, text=text, bg=theme.panel, fg=theme.accent,
                         font=("Microsoft YaHei", 10, "bold"), anchor="w", **kwargs)  # 样式
        self.theme = theme  # 保存主题

    def restyle(self, theme):
        """换主题。"""
        self.configure(bg=theme.panel, fg=theme.accent)  # 只改颜色
        self.theme = theme  # 更新


class HintLabel(tk.Label):
    """灰色提示文字，长文本自动换行。"""

    def __init__(self, master, text, theme, **kwargs):
        """构造。"""
        super().__init__(master, text=text, bg=theme.panel, fg=theme.sub,
                         font=("Microsoft YaHei", 9), justify="left", anchor="w", wraplength=280, **kwargs)  # 样式
        self.theme = theme  # 主题

    def restyle(self, theme):
        """换主题。"""
        self.configure(bg=theme.panel, fg=theme.sub)  # 更新
        self.theme = theme


class SliderRow(tk.Frame):
    """一行参数：标题 + 数值 + 滑块。所有页签都靠它拼装。"""

    def __init__(self, master, title, minimum, maximum, step, decimals, value, theme, on_change):
        """构造一行滑块。"""
        super().__init__(master, bg=theme.panel, height=50)  # 行容器
        self.pack_propagate(True)  # 允许子控件撑开
        self.theme = theme  # 主题
        self.minimum = float(minimum)  # 最小值
        self.maximum = float(maximum)  # 最大值
        self.step = max(1e-6, float(step))  # 步长
        self.decimals = int(decimals)  # 小数位
        self.on_change = on_change  # 回调
        self.suppress = False  # 抑制回调标记
        top = tk.Frame(self, bg=theme.panel)  # 顶部标题行
        top.pack(fill="x")  # 横向铺满
        self.title_label = tk.Label(top, text=title, bg=theme.panel, fg=theme.text,
                                    font=("Microsoft YaHei", 9), anchor="w")  # 标题
        self.title_label.pack(side="left")  # 靠左
        self.value_label = tk.Label(top, text=self.fmt(value), bg=theme.panel, fg=theme.accent,
                                    font=("Microsoft YaHei", 9, "bold"), anchor="e")  # 数值
        self.value_label.pack(side="right")  # 靠右
        self.scale = ttk.Scale(self, from_=self.minimum, to=self.maximum, orient="horizontal",
                               command=self._on_scale, style="Xu.Horizontal.TScale")  # 滑块（ttk 外观更利落）
        self.scale.pack(fill="x", padx=2, pady=(0, 2))  # 横向铺满
        self.set_value(value)  # 初始值

    def fmt(self, value):
        """格式化数值。"""
        return ("%." + str(self.decimals) + "f") % float(value)  # 按小数位格式化

    def _on_scale(self, raw):
        """滑块拖动回调：把连续值吸附到步长。"""
        if self.suppress:  # 程序设值时
            return  # 忽略
        value = float(raw)  # 转浮点
        steps = round((value - self.minimum) / self.step)  # 吸附到步长
        value = clamp(self.minimum + steps * self.step, self.minimum, self.maximum)  # 钳制
        self.value_label.configure(text=self.fmt(value))  # 更新数值
        if self.on_change:  # 有外部回调
            self.on_change(value)  # 通知

    def set_value(self, value):
        """程序设置值（不触发回调）。"""
        value = clamp(float(value), self.minimum, self.maximum)  # 钳制
        self.suppress = True  # 抑制
        self.scale.set(value)  # 设滑块
        self.value_label.configure(text=self.fmt(value))  # 设数值
        self.suppress = False  # 恢复

    def restyle(self, theme):
        """换主题。"""
        self.theme = theme  # 更新
        self.configure(bg=theme.panel)  # 行
        self.title_label.configure(bg=theme.panel, fg=theme.text)  # 标题
        self.value_label.configure(bg=theme.panel, fg=theme.accent)  # 数值


class CheckRow(tk.Frame):
    """一行开关：复选框。"""

    def __init__(self, master, title, value, theme, on_change):
        """构造。"""
        super().__init__(master, bg=theme.panel, height=26)  # 行容器
        self.theme = theme  # 主题
        self.on_change = on_change  # 回调
        self.suppress = False  # 抑制标记
        self.var = tk.BooleanVar(value=bool(value))  # 布尔变量
        self.check = tk.Checkbutton(self, text=title, variable=self.var, bg=theme.panel,
                                    fg=theme.text, activebackground=theme.panel,
                                    activeforeground=theme.text, selectcolor=theme.bg,
                                    highlightthickness=0, bd=0, anchor="w",
                                    font=("Microsoft YaHei", 9), command=self._changed)  # 复选框
        self.check.pack(fill="x")  # 铺满

    def _changed(self):
        """复选框回调。"""
        if self.suppress:  # 程序设置
            return  # 忽略
        if self.on_change:  # 有回调
            self.on_change(bool(self.var.get()))  # 通知

    def set_value(self, value):
        """程序设置值。"""
        self.suppress = True  # 抑制
        self.var.set(bool(value))  # 设值
        self.suppress = False  # 恢复

    def restyle(self, theme):
        """换主题。"""
        self.theme = theme  # 更新
        self.configure(bg=theme.panel)  # 行
        self.check.configure(bg=theme.panel, fg=theme.text, activebackground=theme.panel,
                             selectcolor=theme.bg)  # 复选框


class ComboRow(tk.Frame):
    """一行下拉框。"""

    def __init__(self, master, title, items, index, theme, on_change):
        """构造。"""
        super().__init__(master, bg=theme.panel, height=32)  # 行容器
        self.theme = theme  # 主题
        self.on_change = on_change  # 回调
        self.suppress = False  # 抑制标记
        self.title_label = tk.Label(self, text=title, bg=theme.panel, fg=theme.text,
                                    font=("Microsoft YaHei", 9), width=10, anchor="w")  # 标题
        self.title_label.pack(side="left")  # 靠左
        self.var = tk.StringVar(value=items[clamp_int(index, 0, len(items) - 1)])  # 变量
        self.combo = ttk.Combobox(self, textvariable=self.var, values=list(items), state="readonly")
        self.combo.pack(side="left", fill="x", expand=True, padx=(4, 0))  # 下拉
        self.combo.bind("<<ComboboxSelected>>", self._changed)  # 选择事件

    def _changed(self, _event=None):
        """下拉回调。"""
        if self.suppress:  # 程序设置
            return
        if self.on_change:  # 有回调
            self.on_change(self.combo.current())  # 传索引

    def set_index(self, index):
        """程序设置索引。"""
        self.suppress = True  # 抑制
        count = len(self.combo["values"])  # 选项数
        idx = clamp_int(int(index), 0, max(0, count - 1))  # 夹紧
        self.combo.current(idx)  # 设置
        self.suppress = False  # 恢复

    def restyle(self, theme):
        """换主题。"""
        self.theme = theme  # 更新
        self.configure(bg=theme.panel)  # 行
        self.title_label.configure(bg=theme.panel, fg=theme.text)  # 标题


class HistogramView(tk.Canvas):
    """直方图控件：RGB + 亮度四条曲线叠加。"""

    def __init__(self, master, theme, height=130, **kwargs):
        """构造。"""
        super().__init__(master, height=height, bg=theme.canvas, highlightthickness=0, bd=0, **kwargs)  # 画布
        self.theme = theme  # 主题
        self.data = None  # 数据
        self.bind("<Configure>", lambda e: self.redraw())  # 尺寸变化重绘

    def set_data(self, data):
        """更新数据并重绘。"""
        self.data = data  # 保存
        self.redraw()  # 重绘

    def redraw(self):
        """绘制四条曲线（亮度用灰色，位置在后）。"""
        self.delete("all")  # 清屏
        w = max(1, self.winfo_width())  # 宽
        h = max(1, self.winfo_height())  # 高
        if self.data is None:  # 无数据
            self.create_text(w / 2, h / 2, text="直方图", fill=self.theme.sub)  # 提示
            return
        max_count = max(1, int(self.data.max_count))  # 归一化

        def draw(arr, color, width):
            """画一条曲线。"""
            points = []  # 点列表
            for x in range(w):  # 每个屏幕列
                idx = x * 256 // max(1, w)  # 对应桶
                value = min(1.0, float(arr[idx]) / max_count)  # 归一
                points.extend([x, h - value * (h - 6) - 3])  # 坐标
            if len(points) >= 4:  # 至少两点
                self.create_line(*points, fill=color, width=width, smooth=False)  # 折线

        draw(self.data.luma, "#7A8494", 1)  # 亮度在后
        draw(self.data.red, "#D25A5A", 1)  # 红
        draw(self.data.green, "#5AF078", 1)  # 绿
        draw(self.data.blue, "#64A0FF", 1)  # 蓝

    def restyle(self, theme):
        """换主题。"""
        self.theme = theme  # 更新
        self.configure(bg=theme.canvas)  # 背景
        self.redraw()  # 重绘


class CurveEditor(tk.Canvas):
    """曲线编辑器：四通道、拖动控制点、右键删除、空白左键新增。"""

    def __init__(self, master, theme, height=220, on_changed=None, **kwargs):
        """构造。"""
        super().__init__(master, height=height, bg=theme.canvas, highlightthickness=0, bd=0, **kwargs)  # 画布
        self.theme = theme  # 主题
        self.curves = None  # 曲线集合
        self.channel = 0  # 0 RGB 1 R 2 G 3 B
        self.drag_index = -1  # 正在拖的点
        self.on_changed = on_changed  # 变化回调
        self.bind("<Configure>", lambda e: self.redraw())  # 尺寸变化
        self.bind("<ButtonPress-1>", self._on_down)  # 左键按下
        self.bind("<B1-Motion>", self._on_move)  # 拖动
        self.bind("<ButtonRelease-1>", lambda e: setattr(self, "drag_index", -1))  # 松开
        self.bind("<ButtonPress-3>", self._on_right)  # 右键删除

    def set_curves(self, curves, channel=None):
        """设置曲线数据。"""
        self.curves = curves  # 保存
        if channel is not None:  # 指定通道
            self.channel = clamp_int(channel, 0, 3)  # 夹紧
        self.redraw()  # 重绘

    def set_channel(self, channel):
        """切换通道。"""
        self.channel = clamp_int(channel, 0, 3)  # 夹紧
        self.redraw()  # 重绘

    def _points(self):
        """取当前通道点列表。"""
        if self.curves is None:  # 防空
            return None
        return [self.curves.rgb, self.curves.red, self.curves.green, self.curves.blue][self.channel]  # 按通道选

    def _to_screen(self, x, y):
        """控制点坐标 → 屏幕坐标。"""
        w = max(1, self.winfo_width())  # 宽
        h = max(1, self.winfo_height())  # 高
        return x * (w - 16) + 8, (1 - y) * (h - 16) + 8  # 内边距 8

    def _to_unit(self, px, py):
        """屏幕坐标 → 控制点坐标。"""
        w = max(1, self.winfo_width())  # 宽
        h = max(1, self.winfo_height())  # 高
        return (px - 8) / (w - 16), 1.0 - (py - 8) / (h - 16)  # 归一

    def redraw(self):
        """绘制网格、曲线、控制点、通道名。"""
        self.delete("all")  # 清屏
        w = max(1, self.winfo_width())  # 宽
        h = max(1, self.winfo_height())  # 高
        for i in range(5):  # 网格
            x = 8 + i * (w - 16) / 4  # 竖线
            y = 8 + i * (h - 16) / 4  # 横线
            self.create_line(x, 8, x, h - 8, fill="#3A4250")  # 竖线
            self.create_line(8, y, w - 8, y, fill="#3A4250")  # 横线
        points = self._points()  # 当前点
        if not points:  # 防空
            return
        color = ["#FFFFFF", "#FF5A5A", "#5AF078", "#64A0FF"][self.channel]  # 通道色
        coords = []  # 采样坐标
        for i in range(129):  # 128 段
            x = i / 128.0  # 输入
            y = XuParams.sample_curve(points, x)  # 曲线值
            sx, sy = self._to_screen(x, y)  # 屏幕坐标
            coords.extend([sx, sy])  # 加入
        self.create_line(*coords, fill=color, width=2)  # 曲线
        for p in points:  # 控制点
            sx, sy = self._to_screen(p.x, p.y)  # 屏幕坐标
            self.create_oval(sx - 3, sy - 3, sx + 3, sy + 3, fill="#FFFFFF", outline=color)  # 白点
        self.create_text(12, 10, text=["RGB", "R", "G", "B"][self.channel],
                         fill="#C8D0DC", anchor="nw")  # 通道名

    def _hit(self, px, py):
        """找最近的控制点。"""
        points = self._points()  # 当前点
        if not points:  # 防空
            return -1
        for i, p in enumerate(points):  # 遍历
            sx, sy = self._to_screen(p.x, p.y)  # 屏幕坐标
            if abs(sx - px) <= 7 and abs(sy - py) <= 7:  # 命中
                return i
        return -1  # 未命中

    def _notify(self):
        """通知外部：曲线变了。"""
        if self.on_changed:  # 有回调
            self.on_changed()

    def _on_down(self, event):
        """左键按下：命中则拖动，空白则新增点。"""
        points = self._points()  # 当前点
        if not points:  # 防空
            return
        hit = self._hit(event.x, event.y)  # 命中
        if hit >= 0:  # 命中
            self.drag_index = hit  # 开始拖动
            return
        ux, uy = self._to_unit(event.x, event.y)  # 归一坐标
        from xu_params import XuCurvePoint  # 延迟导入避免循环
        points.append(XuCurvePoint(clamp(ux, 0, 1), clamp(uy, 0, 1)))  # 新点
        XuParams.normalize_curve(points)  # 排序去重
        self.drag_index = self._hit(event.x, event.y)  # 选中新点
        if self.curves is not None:  # 启用曲线
            self.curves.enabled = True
        self._notify()  # 通知
        self.redraw()  # 重绘

    def _on_move(self, event):
        """拖动控制点。"""
        if self.drag_index < 0:  # 没在拖
            return
        points = self._points()  # 当前点
        if not points:  # 防空
            return
        ux, uy = self._to_unit(event.x, event.y)  # 归一
        nx = clamp(ux, 0, 1)  # 钳制 x
        ny = clamp(uy, 0, 1)  # 钳制 y
        if self.drag_index == 0:  # 端点只改 y
            nx = 0.0
        elif self.drag_index == len(points) - 1:  # 末点只改 y
            nx = 1.0
        else:  # 中间点保持顺序
            nx = clamp(nx, points[self.drag_index - 1].x + 0.005, points[self.drag_index + 1].x - 0.005)
        points[self.drag_index].x = nx  # 更新 x
        points[self.drag_index].y = ny  # 更新 y
        if self.curves is not None:  # 启用曲线
            self.curves.enabled = True
        self._notify()  # 通知
        self.redraw()  # 重绘

    def _on_right(self, event):
        """右键删除控制点（保留两端）。"""
        points = self._points()  # 当前点
        if not points:  # 防空
            return
        hit = self._hit(event.x, event.y)  # 命中
        if 0 < hit < len(points) - 1:  # 只删中间点
            del points[hit]  # 删除
            if self.curves is not None:  # 启用曲线
                self.curves.enabled = True
            self._notify()  # 通知
            self.redraw()  # 重绘

    def restyle(self, theme):
        """换主题。"""
        self.theme = theme  # 更新
        self.configure(bg=theme.canvas)  # 背景
        self.redraw()  # 重绘


class Viewer(tk.Canvas):
    """查看器：缩放、平移、前后对比分屏、吸管。"""

    def __init__(self, master, theme, on_pick=None, **kwargs):
        """构造。"""
        super().__init__(master, bg=theme.canvas, highlightthickness=0, bd=0, **kwargs)  # 画布
        self.theme = theme  # 主题
        self.image = None  # 当前显示图
        self.original = None  # 原图（对比）
        self.zoom = 1.0  # 缩放
        self.offset_x = 0.0  # 平移 x
        self.offset_y = 0.0  # 平移 y
        self.compare = False  # 对比模式
        self.pick_mode = False  # 吸管模式
        self.panning = False  # 是否正在平移
        self.pan_start = (0, 0)  # 平移起点
        self._photo = None  # PhotoImage 引用（必须保留）
        self._needs_fit = False  # 是否等待首次适应窗口
        self.on_pick = on_pick  # 吸管回调
        self.bind("<Configure>", self._on_configure)  # 尺寸变化
        self.bind("<MouseWheel>", self._on_wheel)  # 滚轮缩放
        self.bind("<ButtonPress-1>", self._on_down)  # 按下
        self.bind("<B1-Motion>", self._on_move)  # 拖动
        self.bind("<ButtonRelease-1>", lambda e: setattr(self, "panning", False))  # 松开
        self.bind("<Double-Button-1>", lambda e: self.fit())  # 双击适应

    def _on_configure(self, _event=None):
        """尺寸变化：首次拿到真实尺寸后自动适应窗口。"""
        if self.image is not None and self.winfo_width() > 50 and self.winfo_height() > 50:
            if self._needs_fit or self.zoom <= 0.021:  # 从未适应或适应得过小
                self.fit()  # 重新适应
                return  # 结束
        self.redraw()  # 其余情况只重绘

    def set_image(self, image, original):
        """设置图像；窗口已布局就立刻适应，否则等 Configure。"""
        self.image = image  # 当前图
        self.original = original  # 原图
        self._needs_fit = True  # 标记需要适应
        if self.winfo_width() > 50 and self.winfo_height() > 50:  # 已经布局
            self.fit()  # 立即适应
        else:  # 尚未布局
            self.redraw()  # 先画一次，Configure 时会补齐

    def fit(self):
        """适应窗口。"""
        if self.image is None:  # 无图
            return
        w = max(1, self.winfo_width())  # 画布宽
        h = max(1, self.winfo_height())  # 画布高
        sx = (w - 24) / self.image.width  # 横向比例
        sy = (h - 24) / self.image.height  # 纵向比例
        self.zoom = max(0.02, min(sx, sy))  # 取小
        self.offset_x = (w - self.image.width * self.zoom) / 2  # 居中
        self.offset_y = (h - self.image.height * self.zoom) / 2  # 居中
        self._needs_fit = False  # 已经适应过
        self.redraw()  # 重绘

    def actual_size(self):
        """100% 显示。"""
        if self.image is None:  # 无图
            return
        self.zoom = 1.0  # 1:1
        self._needs_fit = False  # 不再自动适应
        self.offset_x = (self.winfo_width() - self.image.width) / 2  # 居中
        self.offset_y = (self.winfo_height() - self.image.height) / 2  # 居中
        self.redraw()  # 重绘

    def zoom_at(self, factor, px=None, py=None):
        """以某点为中心缩放（默认画布中心）。"""
        if self.image is None:  # 无图
            return
        self._needs_fit = False  # 用户已手动缩放
        px = self.winfo_width() / 2 if px is None else px  # 默认中心
        py = self.winfo_height() / 2 if py is None else py  # 默认中心
        old = self.zoom  # 旧缩放
        self.zoom = clamp(self.zoom * float(factor), 0.02, 40.0)  # 更新
        if old > 0:  # 防零除
            self.offset_x = px - (px - self.offset_x) * (self.zoom / old)  # 保持点不动
            self.offset_y = py - (py - self.offset_y) * (self.zoom / old)  # 保持点不动
        self.redraw()  # 重绘

    def _on_wheel(self, event):
        """滚轮缩放。"""
        self.zoom_at(1.15 if event.delta > 0 else 1 / 1.15, event.x, event.y)  # 以指针为中心

    def redraw(self):
        """绘制图像或空状态提示。"""
        self.delete("all")  # 清屏
        w = max(1, self.winfo_width())  # 宽
        h = max(1, self.winfo_height())  # 高
        if self.image is None:  # 无图
            self.create_text(w / 2, h / 2, text="把照片拖进来，或按 Ctrl+O 打开",
                             fill="#6C7480", font=("Microsoft YaHei", 14))  # 提示
            return
        dw = max(1, int(self.image.width * self.zoom))  # 显示宽
        dh = max(1, int(self.image.height * self.zoom))  # 显示高
        cap = 4200  # 单边上限，防止超大画布吃光内存
        if max(dw, dh) > cap:  # 超限
            scale = cap / max(dw, dh)  # 比例
            dw, dh = max(1, int(dw * scale)), max(1, int(dh * scale))  # 缩小显示
        try:  # 生成显示图
            proc = self.image.to_pil().convert("RGB").resize((dw, dh), Image.LANCZOS)  # 处理后
            if self.compare and self.original is not None:  # 对比分屏
                orig = self.original.to_pil().convert("RGB").resize((dw, dh), Image.LANCZOS)  # 原图
                canvas = proc.copy()  # 复制
                canvas.paste(orig.crop((0, 0, dw // 2, dh)), (0, 0))  # 左半原图
                proc = canvas  # 用合成图
            self._photo = ImageTk.PhotoImage(proc)  # 转 PhotoImage
            self.create_image(int(self.offset_x), int(self.offset_y), image=self._photo, anchor="nw")  # 显示
            if self.compare and self.original is not None:  # 分割线
                split = int(self.offset_x + dw / 2)  # 中线
                self.create_line(split, int(self.offset_y), split, int(self.offset_y + dh), fill="#FFFFFF")  # 白线
        except Exception:  # 显示失败
            self.create_text(w / 2, h / 2, text="图像显示失败", fill="#D25A5A")  # 提示

    def _on_down(self, event):
        """按下：吸管取样或开始平移。"""
        if self.image is None:  # 无图
            return
        if self.pick_mode:  # 吸管模式
            ix = (event.x - self.offset_x) / self.zoom  # 图坐标
            iy = (event.y - self.offset_y) / self.zoom  # 图坐标
            if 0 <= ix < self.image.width and 0 <= iy < self.image.height:  # 在图内
                p = self.image.get(int(ix), int(iy))  # 取像素
                if self.on_pick:  # 有回调
                    self.on_pick(int(ix), int(iy), ((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF))  # 通知
            return
        self.panning = True  # 开始平移
        self.pan_start = (event.x, event.y)  # 起点

    def _on_move(self, event):
        """拖动平移。"""
        if not self.panning:  # 没在拖
            return
        self.offset_x += event.x - self.pan_start[0]  # 平移 x
        self.offset_y += event.y - self.pan_start[1]  # 平移 y
        self.pan_start = (event.x, event.y)  # 更新起点
        self.redraw()  # 重绘

    def restyle(self, theme):
        """换主题。"""
        self.theme = theme  # 更新
        self.configure(bg=theme.canvas)  # 背景
        self.redraw()  # 重绘


class Filmstrip(tk.Canvas):
    """胶片条：横向缩略图列表，点击切换。"""

    def __init__(self, master, theme, on_select=None, **kwargs):
        """构造。"""
        super().__init__(master, height=78, bg=theme.panel, highlightthickness=0, bd=0, **kwargs)  # 画布
        self.theme = theme  # 主题
        self.thumbs = []  # 缩略图
        self.names = []  # 名称
        self.selected = -1  # 当前
        self.offset = 0  # 横向偏移（格数）
        self._photos = []  # PhotoImage 引用
        self.on_select = on_select  # 选择回调
        self.bind("<Button-1>", self._on_click)  # 点击
        self.bind("<MouseWheel>", self._on_wheel)  # 滚轮横向滚动
        self.bind("<Configure>", lambda e: self.redraw())  # 尺寸变化

    def set_items(self, thumbs, names, selected):
        """设置列表。"""
        self.thumbs = list(thumbs)  # 复制缩略图
        self.names = list(names)  # 复制名称
        self.selected = int(selected)  # 选中
        self.redraw()  # 重绘

    def _on_wheel(self, event):
        """滚轮横向滚动。"""
        capacity = max(1, self.winfo_width() // 86)  # 可见格数
        max_offset = max(0, len(self.thumbs) - capacity)  # 最大偏移
        self.offset = clamp_int(self.offset + (-1 if event.delta > 0 else 1), 0, max_offset)  # 更新
        self.redraw()  # 重绘

    def _on_click(self, event):
        """点击选择。"""
        index = self.offset + (event.x - 6) // 86  # 每格 86 像素
        if 0 <= index < len(self.thumbs):  # 有效
            self.selected = index  # 选中
            self.redraw()  # 重绘
            if self.on_select:  # 有回调
                self.on_select(index)  # 通知

    def redraw(self):
        """绘制缩略图与边框。"""
        self.delete("all")  # 清屏
        self._photos = []  # 清引用
        visible = max(1, self.winfo_width() // 86) + 1  # 可见格数
        for slot in range(visible):  # 逐个格
            index = self.offset + slot  # 实际索引
            if index >= len(self.thumbs):  # 超出
                break
            x = 6 + slot * 86  # 格位置
            bmp = self.thumbs[index]  # 缩略图对象
            try:  # 生成缩略图可能失败
                img = bmp.to_pil().convert("RGBA")  # 转 PIL
                scale = min(78.0 / img.width, 60.0 / img.height)  # 适应
                tw = max(1, int(img.width * scale))  # 目标宽
                th = max(1, int(img.height * scale))  # 目标高
                small = img.resize((tw, th), Image.LANCZOS)  # 缩放
                photo = ImageTk.PhotoImage(small)  # 转 PhotoImage
                self._photos.append(photo)  # 保留引用
                self.create_image(x + (78 - tw) // 2, 6 + (60 - th) // 2, image=photo, anchor="nw")  # 绘制
            except Exception:  # 失败
                self.create_rectangle(x, 6, x + 78, 66, fill="#20242C")  # 占位
            color = self.theme.accent if index == self.selected else "#3C4654"  # 边框色
            self.create_rectangle(x, 6, x + 78, 66, outline=color, width=2 if index == self.selected else 1)  # 边框
            label = self.names[index] if index < len(self.names) else ""  # 文件名
            self.create_text(x + 39, 72, text=label[-14:], fill=self.theme.sub, font=("Microsoft YaHei", 7))  # 名称
        if not self.thumbs:  # 空提示
            self.create_text(12, 36, text="胶片条：打开图片后这里显示缩略图", fill=self.theme.sub, anchor="w")  # 提示

    def restyle(self, theme):
        """换主题。"""
        self.theme = theme  # 更新
        self.configure(bg=theme.panel)  # 背景
        self.redraw()  # 重绘
