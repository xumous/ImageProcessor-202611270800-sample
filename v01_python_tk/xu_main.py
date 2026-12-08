# -*- coding: utf-8 -*-
# =============================================================================
# xu_main.py —— 主窗口：把导入、参数面板、预览、撤销、导出、批处理、主题粘起来
# 作者：徐某
# 说明：界面结构完全按规格：顶部工具栏 + 左侧 10 页签 + 中央查看器/胶片条
#       + 右侧直方图/曲线/信息 + 底部状态栏。所有控件回调只改参数，然后统一走
#       _before_change() → 参数 → _schedule_render()，保证撤销与渲染逻辑集中在一处。
#       徐某写这个文件时，窗外正好下着小雨，他说这样的夜晚最适合把界面一行行钉好。
# =============================================================================

import os  # 路径
import queue  # 渲染线程消息
import threading  # 后台渲染
import time  # 撤销合并计时
import traceback  # 界面回调异常栈
import tkinter as tk  # tkinter
from tkinter import colorchooser, filedialog, messagebox, simpledialog, ttk  # 对话框

from PIL import Image, ImageGrab  # 剪贴板与截图兜底

from xu_bitmap import XuBitmap  # 图像容器
from xu_engine import (render_pipeline, detect_largest_face, save_tiff16,  # 引擎
                       export_cube_lut, build_export_file_name)
from xu_film import films, prints, find_film, find_print  # 胶片资料
from xu_imageops import histogram, average_color, estimate_gray_world, estimate_auto_exposure_ev  # 像素工具
from xu_math import clamp, clamp_int, argb, a_of, r_of, g_of, b_of  # 公共数学
from xu_params import (XuParams, EFFECT_NAMES, TONE_FUNCTION_NAMES, WM_POSITION_NAMES,  # 参数
                       COLOR_SPACES)
from xu_presets import (preset_names, by_name, save as save_preset, delete as delete_preset,  # 预设
                        export_file as export_preset, import_file as import_preset)
from xu_settings import (XuSettings, log_dir, write_log, APP_NAME, APP_VERSION, APP_FLAVOR)  # 设置
from xu_widgets import (THEMES, Theme, ScrollArea, SectionLabel, HintLabel, SliderRow,  # 控件
                        CheckRow, ComboRow, HistogramView, CurveEditor, Viewer, Filmstrip)
from xu_dialogs import AboutDialog, SettingsDialog, ExportDialog, BatchDialog  # 对话框


class XuMainWindow:
    """光影工坊主窗口（Python / tkinter 版）。"""

    def __init__(self, root, settings, initial_file=None):
        """构造：读设置、建界面、绑定事件、打开启动文件。"""
        self.root = root  # 根窗口
        self.settings = settings  # 设置对象
        self.theme = Theme(settings.theme)  # 当前主题
        self.theme.apply_glass(settings.glassOpacity)  # 玻璃不透明度近似混色
        self.params = XuParams()  # 当前参数
        self.source = None  # 原始全尺寸图
        self.preview_source = None  # 预览尺寸源图
        self.files = []  # 文件列表
        self.thumbs = []  # 缩略图列表
        self.index = -1  # 当前索引
        self.undo_stack = []  # 撤销栈
        self.redo_stack = []  # 重做栈
        self.last_undo = 0.0  # 上次入栈时间
        self.applying = False  # 正在程序化应用参数
        self.render_generation = 0  # 渲染代号
        self.render_queue = queue.Queue()  # 渲染线程消息
        self.render_timer = None  # 防抖计时器
        self.face_rect = None  # 最近一次人脸框
        self.clipboard_params = None  # 复制设置剪贴板
        self.refresh_actions = []  # 所有控件刷新动作
        self._photo_ref = None  # 保留 PhotoImage 引用
        self._closing = False  # 正在关闭
        root.title("光影工坊 XuVision Studio · Python 版 · 徐某")  # 窗口标题
        root.configure(bg=self.theme.bg)  # 背景
        sw, sh = root.winfo_screenwidth(), root.winfo_screenheight()  # 屏幕尺寸
        w = clamp_int(settings.windowWidth, 980, max(980, sw - 20))  # 窗口宽
        h = clamp_int(settings.windowHeight, 620, max(620, sh - 40))  # 窗口高
        root.geometry("%dx%d" % (w, h))  # 应用尺寸
        root.minsize(980, 620)  # 最小尺寸
        try:  # 字体设置可能因平台失败
            import tkinter.font as tkfont  # 字体工具
            for name in ("TkDefaultFont", "TkTextFont", "TkMenuFont", "TkHeadingFont"):  # 常用命名字体
                tkfont.nametofont(name).configure(family="Microsoft YaHei", size=9)  # 统一雅黑
        except Exception:  # 失败就用系统默认
            pass
        self._build_menu()  # 菜单
        self._build_ui()  # 界面
        self._bind_shortcuts()  # 快捷键
        self._hook_drag_drop()  # 拖放
        root.protocol("WM_DELETE_WINDOW", self._on_close)  # 关闭事件
        root.report_callback_exception = self._report_callback_exception  # 界面回调异常统一记录
        root.after(60, self._poll_render)  # 轮询渲染结果
        if initial_file and os.path.exists(initial_file):  # 启动文件
            self.open_files([initial_file])  # 打开
        self._set_status("就绪 · 打开照片或把文件拖进窗口")  # 状态

    # ==================================================================
    # 菜单与界面骨架
    # ==================================================================

    def _build_menu(self):
        """构建文件/编辑/视图/工具/帮助菜单。"""
        menubar = tk.Menu(self.root)  # 菜单栏
        file_menu = tk.Menu(menubar, tearoff=0)  # 文件
        file_menu.add_command(label="打开图片…(Ctrl+O)", command=self.dialog_open_files)  # 打开
        file_menu.add_command(label="打开文件夹…", command=self.dialog_open_folder)  # 文件夹
        file_menu.add_command(label="从剪贴板粘贴", command=self.paste_clipboard)  # 剪贴板
        file_menu.add_separator()  # 分隔
        file_menu.add_command(label="保存(Ctrl+S)", command=lambda: self.save_image(False))  # 保存
        file_menu.add_command(label="另存为…", command=lambda: self.save_image(True))  # 另存
        file_menu.add_command(label="导出…(Ctrl+E)", command=self.quick_export)  # 导出
        file_menu.add_command(label="批处理…(Ctrl+B)", command=self.show_batch)  # 批量
        file_menu.add_separator()  # 分隔
        file_menu.add_command(label="退出", command=self._on_close)  # 退出
        menubar.add_cascade(label="文件", menu=file_menu)  # 挂上
        edit_menu = tk.Menu(menubar, tearoff=0)  # 编辑
        edit_menu.add_command(label="撤销(Ctrl+Z)", command=self.undo)  # 撤销
        edit_menu.add_command(label="重做(Ctrl+Y)", command=self.redo)  # 重做
        edit_menu.add_command(label="复制设置(Ctrl+Alt+C)", command=self.copy_settings)  # 复制
        edit_menu.add_command(label="粘贴设置(Ctrl+Alt+V)", command=self.paste_settings)  # 粘贴
        edit_menu.add_command(label="重置全部", command=self.reset_all)  # 重置
        menubar.add_cascade(label="编辑", menu=edit_menu)  # 挂上
        view_menu = tk.Menu(menubar, tearoff=0)  # 视图
        view_menu.add_command(label="适应窗口(Ctrl+0)", command=self.viewer_fit)  # 适应
        view_menu.add_command(label="100%(Ctrl+1)", command=self.viewer_actual)  # 100%
        view_menu.add_command(label="前后对比(\\)", command=self.toggle_compare)  # 对比
        view_menu.add_command(label="全屏(F11)", command=self.toggle_fullscreen)  # 全屏
        menubar.add_cascade(label="视图", menu=view_menu)  # 挂上
        tools_menu = tk.Menu(menubar, tearoff=0)  # 工具
        tools_menu.add_command(label="自动白平衡", command=self.auto_white_balance)  # 自动 WB
        tools_menu.add_command(label="自动曝光", command=self.auto_exposure)  # 自动曝光
        tools_menu.add_command(label="人脸定位(F)", command=self.detect_face)  # 人脸
        tools_menu.add_command(label="首选项…(Ctrl+,)", command=self.show_settings)  # 设置
        menubar.add_cascade(label="工具", menu=tools_menu)  # 挂上
        help_menu = tk.Menu(menubar, tearoff=0)  # 帮助
        help_menu.add_command(label="快捷键", command=self.show_shortcuts)  # 快捷键
        help_menu.add_command(label="关于", command=self.show_about)  # 关于
        menubar.add_cascade(label="帮助", menu=help_menu)  # 挂上
        self.root.config(menu=menubar)  # 应用菜单
        self.menubar = menubar  # 保存引用

    def _build_ui(self):
        """构建整个工作区（工具栏 + 左页签 + 中央 + 右侧 + 状态栏）。"""
        self.refresh_actions = []  # 重建时清空刷新登记
        self.container = tk.Frame(self.root, bg=self.theme.bg)  # 主容器
        self.container.pack(fill="both", expand=True)  # 铺满
        self._build_toolbar(self.container)  # 工具栏
        body = tk.Frame(self.container, bg=self.theme.bg)  # 主体
        body.pack(fill="both", expand=True, padx=6, pady=(0, 4))  # 布局
        self._build_right(body)  # 右侧（先 pack，保证宽度）
        self._build_left(body)  # 左侧
        self._build_center(body)  # 中央
        self.status = tk.Label(self.container, text="就绪", bg=self.theme.panel, fg=self.theme.sub,
                               anchor="w", padx=10)  # 状态栏
        self.status.pack(side="bottom", fill="x")  # 底部
        self._apply_ttk_style()  # ttk 样式
        self.refresh_all()  # 控件初值
        self._refresh_preset_list()  # 预设列表
        self._refresh_recent_list()  # 最近文件

    def _build_toolbar(self, parent):
        """顶部工具栏：文件/编辑/视图/主题/关于。"""
        bar = tk.Frame(parent, bg=self.theme.panel, height=42)  # 工具栏
        bar.pack(side="top", fill="x", pady=(0, 4))  # 顶部

        def button(text, command, width=6):
            """创建扁平按钮。"""
            b = tk.Button(bar, text=text, command=command, bg=self.theme.panel, fg=self.theme.text,
                          activebackground=self.theme.bg, activeforeground=self.theme.text,
                          relief="flat", width=width, cursor="hand2")  # 按钮
            b.pack(side="left", padx=2, pady=6)  # 布局
            return b  # 返回

        button("打开", self.dialog_open_files)  # 打开
        button("保存", lambda: self.save_image(False))  # 保存
        button("导出", self.quick_export)  # 导出
        button("批处理", self.show_batch, width=7)  # 批处理
        tk.Frame(bar, width=2, bg=self.theme.sub).pack(side="left", padx=6, pady=9)  # 分隔
        button("撤销", self.undo)  # 撤销
        button("重做", self.redo)  # 重做
        tk.Frame(bar, width=2, bg=self.theme.sub).pack(side="left", padx=6, pady=9)  # 分隔
        button("对比", self.toggle_compare)  # 对比
        button("适应", self.viewer_fit)  # 适应
        button("100%", self.viewer_actual)  # 100%
        button("吸管", self.toggle_pick)  # 吸管
        button("人脸", self.detect_face)  # 人脸
        tk.Label(bar, text="主题", bg=self.theme.panel, fg=self.theme.sub).pack(side="left", padx=(14, 4))  # 标签
        self.theme_var = tk.StringVar(value=self.theme.name())  # 主题变量
        combo = ttk.Combobox(bar, textvariable=self.theme_var, state="readonly", width=12,
                             values=[t["name"] for t in THEMES])  # 主题下拉
        combo.pack(side="left", pady=8)  # 布局
        combo.bind("<<ComboboxSelected>>", self._on_theme_selected)  # 切换事件
        button("关于", self.show_about)  # 关于

    def _build_left(self, parent):
        """左侧 10 个参数页签。"""
        panel = tk.Frame(parent, bg=self.theme.panel, width=420)  # 左侧容器（放宽，容得下十个页签）
        panel.pack(side="left", fill="y", padx=(0, 6))  # 靠左
        panel.pack_propagate(False)  # 固定宽度
        self.notebook = ttk.Notebook(panel)  # 页签
        self.notebook.pack(fill="both", expand=True)  # 铺满
        builders = [self._page_import, self._page_quick, self._page_film, self._page_tone,  # 前五页
                    self._page_color, self._page_detail, self._page_effects, self._page_geometry,  # 后四页
                    self._page_cv, self._page_presets]  # 最后一页
        for builder in builders:  # 逐个构建
            builder(self.notebook)  # 调用
        self.notebook.select(1)  # 默认停在“快速”

    def _build_center(self, parent):
        """中央查看器 + 胶片条。"""
        center = tk.Frame(parent, bg="#0E1016")  # 中央容器
        center.pack(side="left", fill="both", expand=True)  # 占满剩余空间
        self.viewer = Viewer(center, self.theme, on_pick=self.on_pick_color)  # 查看器
        self.viewer.pack(fill="both", expand=True)  # 铺满
        self.filmstrip = Filmstrip(center, self.theme, on_select=self.open_index)  # 胶片条
        self.filmstrip.pack(side="bottom", fill="x")  # 底部

    def _build_right(self, parent):
        """右侧直方图、通道按钮、曲线编辑器、信息。"""
        panel = tk.Frame(parent, bg=self.theme.panel, width=300)  # 右侧容器
        panel.pack(side="right", fill="y", padx=(6, 0))  # 靠右
        panel.pack_propagate(False)  # 固定宽度
        self.histogram = HistogramView(panel, self.theme, height=130)  # 直方图
        self.histogram.pack(side="top", fill="x", padx=6, pady=(6, 2))  # 顶部
        channel_bar = tk.Frame(panel, bg=self.theme.panel)  # 通道按钮行
        channel_bar.pack(side="top", fill="x", padx=6, pady=2)  # 布局
        for idx, text in enumerate(["RGB", "R", "G", "B"]):  # 四个按钮
            tk.Button(channel_bar, text=text, width=6, relief="flat", bg=self.theme.bg,
                      fg=self.theme.text, activebackground=self.theme.accent,
                      command=lambda i=idx: self.curve_editor.set_channel(i)).pack(side="left", padx=2)  # 按钮
        self.curve_editor = CurveEditor(panel, self.theme, height=220,
                                        on_changed=self._on_curve_changed)  # 曲线
        self.curve_editor.pack(side="top", fill="x", padx=6, pady=4)  # 布局
        self.info_label = tk.Label(panel, text="未打开图片", bg=self.theme.panel, fg=self.theme.text,
                                   justify="left", anchor="nw", wraplength=280,
                                   font=("Microsoft YaHei", 9))  # 信息
        self.info_label.pack(side="top", fill="both", expand=True, padx=8, pady=6)  # 布局

    # ==================================================================
    # 页签小工具
    # ==================================================================

    def _new_page(self, parent, title):
        """新建一个带滚动区的页签，返回内部容器。"""
        outer = tk.Frame(parent, bg=self.theme.panel)  # 页签外框
        parent.add(outer, text=title)  # 加入 Notebook
        scroll = ScrollArea(outer, self.theme)  # 滚动区
        scroll.pack(fill="both", expand=True)  # 铺满
        return scroll.inner  # 返回内部容器

    def _section(self, host, text):
        """加一个分组标题。"""
        SectionLabel(host, text, self.theme).pack(fill="x", padx=6, pady=(10, 2))  # 标题

    def _hint(self, host, text):
        """加一段灰色提示。"""
        HintLabel(host, text, self.theme).pack(fill="x", padx=8, pady=(2, 4))  # 提示

    def _slider(self, host, title, minimum, maximum, step, decimals, getter, setter):
        """加一行滑块，并登记刷新。"""
        row = SliderRow(host, title, minimum, maximum, step, decimals, getter(), self.theme,
                        on_change=lambda v: self._on_param_change(setter, v))  # 新建
        row.pack(fill="x", padx=6, pady=1)  # 布局
        self.refresh_actions.append(lambda r=row, g=getter: r.set_value(g()))  # 登记刷新
        return row  # 返回

    def _check(self, host, title, getter, setter):
        """加一行开关，并登记刷新。"""
        row = CheckRow(host, title, getter(), self.theme,
                       on_change=lambda v: self._on_param_change(setter, v))  # 新建
        row.pack(fill="x", padx=6, pady=1)  # 布局
        self.refresh_actions.append(lambda r=row, g=getter: r.set_value(g()))  # 登记
        return row  # 返回

    def _combo(self, host, title, items, getter, setter):
        """加一行下拉，并登记刷新。"""
        row = ComboRow(host, title, items, getter(), self.theme,
                       on_change=lambda i: self._on_param_change(setter, i))  # 新建
        row.pack(fill="x", padx=6, pady=1)  # 布局
        self.refresh_actions.append(lambda r=row, g=getter: r.set_index(g()))  # 登记
        return row  # 返回

    def _button(self, host, text, command, width=None):
        """加一个动作按钮。"""
        b = tk.Button(host, text=text, command=command, relief="flat", bg=self.theme.bg,
                      fg=self.theme.text, activebackground=self.theme.accent,
                      activeforeground="#FFFFFF", anchor="w", padx=10)  # 按钮
        if width:  # 指定宽度
            b.configure(width=width)
        b.pack(fill="x", padx=6, pady=2)  # 布局
        return b  # 返回

    def _entry(self, host, title, getter, setter):
        """加一行文本框（水印文字/字体用）。"""
        tk.Label(host, text=title, bg=self.theme.panel, fg=self.theme.text,
                 anchor="w").pack(fill="x", padx=6, pady=(6, 0))  # 标题
        var = tk.StringVar(value=getter())  # 变量
        entry = tk.Entry(host, textvariable=var, bg=self.theme.bg, fg=self.theme.text,
                         insertbackground=self.theme.text, relief="flat")  # 输入框
        entry.pack(fill="x", padx=6, pady=2)  # 布局

        def changed(*_args):
            """文本变化回调。"""
            self._before_change()  # 撤销
            setter(var.get())  # 写参数
            self._schedule_render()  # 渲染

        var.trace_add("write", changed)  # 监听
        self.refresh_actions.append(lambda: var.set(getter()))  # 登记刷新
        return entry  # 返回

    # ==================================================================
    # 十个页签
    # ==================================================================

    def _page_import(self, parent):
        """导入页：文件、最近文件、图像信息。"""
        host = self._new_page(parent, "导入")  # 页
        self._section(host, "文件与导入")  # 分组
        self._button(host, "打开图片…", self.dialog_open_files)  # 打开
        self._button(host, "打开文件夹…", self.dialog_open_folder)  # 文件夹
        self._button(host, "从剪贴板粘贴", self.paste_clipboard)  # 剪贴板
        self._section(host, "最近文件")  # 分组
        self.recent_list = tk.Listbox(host, height=8, bg=self.theme.bg, fg=self.theme.text,
                                      highlightthickness=0, selectbackground=self.theme.accent)  # 列表
        self.recent_list.pack(fill="x", padx=6, pady=2)  # 布局
        self.recent_list.bind("<Double-Button-1>", self._on_recent_open)  # 双击打开
        self._section(host, "当前图片信息")  # 分组
        self.import_info = tk.Label(host, text="尚未打开图片", bg=self.theme.panel, fg=self.theme.sub,
                                    justify="left", anchor="nw", wraplength=300)  # 信息
        self.import_info.pack(fill="x", padx=8, pady=4)  # 布局
        self.refresh_actions.append(self._update_import_info)  # 刷新

    def _page_quick(self, parent):
        """快速页：一键工具 + 基础影调 + 颜色细节。"""
        host = self._new_page(parent, "快速")  # 页
        self._section(host, "一键工具")  # 分组
        self._button(host, "自动白平衡（灰世界）", self.auto_white_balance)  # 自动 WB
        self._button(host, "自动曝光（中位亮度）", self.auto_exposure)  # 自动曝光
        self._button(host, "重置全部参数", self.reset_all)  # 重置
        self._section(host, "基础影调")  # 分组
        self._slider(host, "曝光 EV", -5, 5, 0.01, 2, lambda: self.params.exposure,
                     lambda v: setattr(self.params, "exposure", v))
        self._slider(host, "对比度", -100, 100, 1, 0, lambda: self.params.contrast,
                     lambda v: setattr(self.params, "contrast", v))
        self._slider(host, "高光", -100, 100, 1, 0, lambda: self.params.highlights,
                     lambda v: setattr(self.params, "highlights", v))
        self._slider(host, "阴影", -100, 100, 1, 0, lambda: self.params.shadows,
                     lambda v: setattr(self.params, "shadows", v))
        self._slider(host, "白色色阶", -100, 100, 1, 0, lambda: self.params.whites,
                     lambda v: setattr(self.params, "whites", v))
        self._slider(host, "黑色色阶", -100, 100, 1, 0, lambda: self.params.blacks,
                     lambda v: setattr(self.params, "blacks", v))
        self._slider(host, "亮度", -100, 100, 1, 0, lambda: self.params.brightness,
                     lambda v: setattr(self.params, "brightness", v))
        self._slider(host, "伽马", 0.1, 3.0, 0.01, 2, lambda: self.params.gamma,
                     lambda v: setattr(self.params, "gamma", v))
        self._section(host, "颜色与细节")  # 分组
        self._slider(host, "饱和度", -100, 100, 1, 0, lambda: self.params.saturation,
                     lambda v: setattr(self.params, "saturation", v))
        self._slider(host, "自然饱和度", -100, 100, 1, 0, lambda: self.params.vibrance,
                     lambda v: setattr(self.params, "vibrance", v))
        self._slider(host, "清晰度", -100, 100, 1, 0, lambda: self.params.clarity,
                     lambda v: setattr(self.params, "clarity", v))
        self._slider(host, "锐化", 0, 200, 1, 0, lambda: self.params.sharpenAmount,
                     lambda v: setattr(self.params, "sharpenAmount", v))
        self._slider(host, "亮度降噪", 0, 100, 1, 0, lambda: self.params.denoiseLuma,
                     lambda v: setattr(self.params, "denoiseLuma", v))
        self._check(host, "启用暗角", lambda: self.params.vignetteEnabled,
                    lambda v: setattr(self.params, "vignetteEnabled", v))
        self._slider(host, "暗角强度", -100, 100, 1, 0, lambda: self.params.vignetteAmount,
                     lambda v: setattr(self.params, "vignetteAmount", v))

    def _page_film(self, parent):
        """胶片页：胶片/相纸/曝光/颗粒/空间效果。"""
        host = self._new_page(parent, "胶片")  # 页
        film_list = films()  # 胶片表
        print_list = prints()  # 相纸表
        self._section(host, "胶片与相纸")  # 分组
        self._combo(host, "胶片", [f["nameZh"] for f in film_list],
                    lambda: next((i for i, f in enumerate(film_list) if f["id"] == self.params.filmStock), 0),
                    lambda i: setattr(self.params, "filmStock",
                                      film_list[clamp_int(i, 0, len(film_list) - 1)]["id"]))  # 胶片
        self._combo(host, "相纸", [p["nameZh"] for p in print_list],
                    lambda: next((i for i, p in enumerate(print_list) if p["id"] == self.params.printStock), 0),
                    lambda i: setattr(self.params, "printStock",
                                      print_list[clamp_int(i, 0, len(print_list) - 1)]["id"]))  # 相纸
        self._slider(host, "胶片强度", 0, 1, 0.01, 2, lambda: self.params.filmStrength,
                     lambda v: setattr(self.params, "filmStrength", v))
        self._slider(host, "胶片曝光", -3, 3, 0.01, 2, lambda: self.params.filmExposure,
                     lambda v: setattr(self.params, "filmExposure", v))
        self._slider(host, "放大曝光", -3, 3, 0.01, 2, lambda: self.params.printExposure,
                     lambda v: setattr(self.params, "printExposure", v))
        self._slider(host, "黄滤镜", -100, 100, 1, 0, lambda: self.params.printY,
                     lambda v: setattr(self.params, "printY", v))
        self._slider(host, "洋红滤镜", -100, 100, 1, 0, lambda: self.params.printM,
                     lambda v: setattr(self.params, "printM", v))
        self._slider(host, "预闪", 0, 100, 1, 0, lambda: self.params.preflash,
                     lambda v: setattr(self.params, "preflash", v))
        self._check(host, "自动测光", lambda: self.params.autoExposure,
                    lambda v: setattr(self.params, "autoExposure", v))
        self._check(host, "扩展动态范围 EDR", lambda: self.params.edrEnabled,
                    lambda v: setattr(self.params, "edrEnabled", v))
        self._section(host, "颗粒")  # 分组
        self._check(host, "启用颗粒", lambda: self.params.grainEnabled,
                    lambda v: setattr(self.params, "grainEnabled", v))
        self._slider(host, "颗粒强度", 0, 100, 1, 0, lambda: self.params.grainAmount,
                     lambda v: setattr(self.params, "grainAmount", v))
        self._slider(host, "颗粒大小", 0.5, 4, 0.1, 1, lambda: self.params.grainSize,
                     lambda v: setattr(self.params, "grainSize", v))
        self._slider(host, "颗粒粗糙度", 0, 100, 1, 0, lambda: self.params.grainRoughness,
                     lambda v: setattr(self.params, "grainRoughness", v))
        self._slider(host, "彩色颗粒", 0, 100, 1, 0, lambda: self.params.grainColor,
                     lambda v: setattr(self.params, "grainColor", v))
        self._section(host, "空间效果")  # 分组
        self._check(host, "光晕 Halation", lambda: self.params.halationEnabled,
                    lambda v: setattr(self.params, "halationEnabled", v))
        self._slider(host, "光晕强度", 0, 100, 1, 0, lambda: self.params.halationAmount,
                     lambda v: setattr(self.params, "halationAmount", v))
        self._slider(host, "光晕范围", 0.2, 3, 0.05, 2, lambda: self.params.halationScale,
                     lambda v: setattr(self.params, "halationScale", v))
        self._slider(host, "高光保护", 0, 10, 0.1, 1, lambda: self.params.halationProtect,
                     lambda v: setattr(self.params, "halationProtect", v))
        self._check(host, "眩光 Glare", lambda: self.params.glareEnabled,
                    lambda v: setattr(self.params, "glareEnabled", v))
        self._slider(host, "眩光强度", 0, 100, 1, 0, lambda: self.params.glareAmount,
                     lambda v: setattr(self.params, "glareAmount", v))
        self._slider(host, "眩光阈值", 0, 100, 1, 0, lambda: self.params.glareThreshold,
                     lambda v: setattr(self.params, "glareThreshold", v))
        self._check(host, "柔光镜 Diffusion", lambda: self.params.diffusionEnabled,
                    lambda v: setattr(self.params, "diffusionEnabled", v))
        self._combo(host, "柔光类型", ["黑柔", "白柔", "珠光"], lambda: self.params.diffusionType,
                    lambda i: setattr(self.params, "diffusionType", i))
        self._slider(host, "柔光强度", 0, 100, 1, 0, lambda: self.params.diffusionStrength,
                     lambda v: setattr(self.params, "diffusionStrength", v))
        self._check(host, "对比遮罩", lambda: self.params.contrastMaskEnabled,
                    lambda v: setattr(self.params, "contrastMaskEnabled", v))
        self._slider(host, "高光扩展", -100, 100, 1, 0, lambda: self.params.contrastMaskHighlights,
                     lambda v: setattr(self.params, "contrastMaskHighlights", v))
        self._slider(host, "阴影压缩", -100, 100, 1, 0, lambda: self.params.contrastMaskShadows,
                     lambda v: setattr(self.params, "contrastMaskShadows", v))
        self._check(host, "场景宽容度", lambda: self.params.sceneLatitudeEnabled,
                    lambda v: setattr(self.params, "sceneLatitudeEnabled", v))
        self._slider(host, "高光容纳", 0, 4, 0.1, 1, lambda: self.params.sceneHighRoom,
                     lambda v: setattr(self.params, "sceneHighRoom", v))
        self._slider(host, "阴影容纳", 0, 4, 0.1, 1, lambda: self.params.sceneShadowRoom,
                     lambda v: setattr(self.params, "sceneShadowRoom", v))
        self._slider(host, "过渡柔和", 1, 6, 0.1, 1, lambda: self.params.sceneRolloff,
                     lambda v: setattr(self.params, "sceneRolloff", v))
        self._slider(host, "镜头柔化", 0, 100, 1, 0, lambda: self.params.lensBlur,
                     lambda v: setattr(self.params, "lensBlur", v))

    def _page_tone(self, parent):
        """明暗页：曲线开关、黑白场、伽马。"""
        host = self._new_page(parent, "明暗")  # 页
        self._section(host, "曲线")  # 分组
        self._check(host, "启用曲线", lambda: self.params.curve.enabled,
                    lambda v: setattr(self.params.curve, "enabled", v))
        self._button(host, "曲线复位为线性", self.reset_curve)  # 复位
        self._hint(host, "在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。")  # 提示
        self._section(host, "黑白场与伽马")  # 分组
        self._slider(host, "输入黑场", 0, 0.5, 0.001, 3, lambda: self.params.blackPoint,
                     lambda v: setattr(self.params, "blackPoint", v))
        self._slider(host, "输入白场", 0.5, 1, 0.001, 3, lambda: self.params.whitePoint,
                     lambda v: setattr(self.params, "whitePoint", v))
        self._slider(host, "伽马", 0.1, 3.0, 0.01, 2, lambda: self.params.gamma,
                     lambda v: setattr(self.params, "gamma", v))
        self._slider(host, "白色色阶", -100, 100, 1, 0, lambda: self.params.whites,
                     lambda v: setattr(self.params, "whites", v))
        self._slider(host, "黑色色阶", -100, 100, 1, 0, lambda: self.params.blacks,
                     lambda v: setattr(self.params, "blacks", v))

    def _page_color(self, parent):
        """颜色页：白平衡、全局颜色、HSL 八色区、三色调、分离色调。"""
        host = self._new_page(parent, "颜色")  # 页
        self._section(host, "白平衡")  # 分组
        self._check(host, "启用白平衡", lambda: self.params.wbEnabled, lambda v: setattr(self.params, "wbEnabled", v))
        self._slider(host, "色温 K", 2000, 12000, 10, 0, lambda: self.params.temperature,
                     lambda v: setattr(self.params, "temperature", v))
        self._slider(host, "色调", -100, 100, 1, 0, lambda: self.params.tint, lambda v: setattr(self.params, "tint", v))
        self._slider(host, "红微调", -100, 100, 1, 0, lambda: self.params.wbShiftR,
                     lambda v: setattr(self.params, "wbShiftR", v))
        self._slider(host, "绿微调", -100, 100, 1, 0, lambda: self.params.wbShiftG,
                     lambda v: setattr(self.params, "wbShiftG", v))
        self._slider(host, "蓝微调", -100, 100, 1, 0, lambda: self.params.wbShiftB,
                     lambda v: setattr(self.params, "wbShiftB", v))
        self._button(host, "灰世界自动白平衡", self.auto_white_balance)  # 自动
        self._section(host, "全局颜色")  # 分组
        self._slider(host, "饱和度", -100, 100, 1, 0, lambda: self.params.saturation,
                     lambda v: setattr(self.params, "saturation", v))
        self._slider(host, "自然饱和度", -100, 100, 1, 0, lambda: self.params.vibrance,
                     lambda v: setattr(self.params, "vibrance", v))
        self._slider(host, "色相偏移", -180, 180, 1, 0, lambda: self.params.hueShift,
                     lambda v: setattr(self.params, "hueShift", v))
        self._section(host, "HSL 八色区")  # 分组
        band_names = ["红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"]  # 色区
        for i, name in enumerate(band_names):  # 八个区
            self._section(host, name + "色区")  # 小标题
            self._slider(host, "  色相", -100, 100, 1, 0, lambda i=i: self.params.hsl[i].hue,
                         lambda v, i=i: setattr(self.params.hsl[i], "hue", v))
            self._slider(host, "  饱和", -100, 100, 1, 0, lambda i=i: self.params.hsl[i].saturation,
                         lambda v, i=i: setattr(self.params.hsl[i], "saturation", v))
            self._slider(host, "  明度", -100, 100, 1, 0, lambda i=i: self.params.hsl[i].luminance,
                         lambda v, i=i: setattr(self.params.hsl[i], "luminance", v))
        self._section(host, "三色调平衡")  # 分组
        for i, name in enumerate(["红", "绿", "蓝"]):  # 三个通道
            self._slider(host, "阴影 " + name, -100, 100, 1, 0, lambda i=i: self.params.colorBalanceShadow[i],
                         lambda v, i=i: self.params.colorBalanceShadow.__setitem__(i, v))
            self._slider(host, "中间调 " + name, -100, 100, 1, 0, lambda i=i: self.params.colorBalanceMid[i],
                         lambda v, i=i: self.params.colorBalanceMid.__setitem__(i, v))
            self._slider(host, "高光 " + name, -100, 100, 1, 0, lambda i=i: self.params.colorBalanceHigh[i],
                         lambda v, i=i: self.params.colorBalanceHigh.__setitem__(i, v))
        self._section(host, "分离色调")  # 分组
        self._check(host, "启用分离色调", lambda: self.params.splitToneEnabled,
                    lambda v: setattr(self.params, "splitToneEnabled", v))
        self._slider(host, "阴影色相", 0, 360, 1, 0, lambda: self.params.splitShadowHue,
                     lambda v: setattr(self.params, "splitShadowHue", v))
        self._slider(host, "阴影饱和", 0, 100, 1, 0, lambda: self.params.splitShadowSat,
                     lambda v: setattr(self.params, "splitShadowSat", v))
        self._slider(host, "高光色相", 0, 360, 1, 0, lambda: self.params.splitHighlightHue,
                     lambda v: setattr(self.params, "splitHighlightHue", v))
        self._slider(host, "高光饱和", 0, 100, 1, 0, lambda: self.params.splitHighlightSat,
                     lambda v: setattr(self.params, "splitHighlightSat", v))
        self._slider(host, "平衡", -100, 100, 1, 0, lambda: self.params.splitBalance,
                     lambda v: setattr(self.params, "splitBalance", v))

    def _page_detail(self, parent):
        """细节页：清晰度/纹理/去雾/锐化/降噪。"""
        host = self._new_page(parent, "细节")  # 页
        self._section(host, "局部对比与锐化")  # 分组
        self._slider(host, "清晰度", -100, 100, 1, 0, lambda: self.params.clarity,
                     lambda v: setattr(self.params, "clarity", v))
        self._slider(host, "纹理", -100, 100, 1, 0, lambda: self.params.texture,
                     lambda v: setattr(self.params, "texture", v))
        self._slider(host, "去雾", -100, 100, 1, 0, lambda: self.params.dehaze,
                     lambda v: setattr(self.params, "dehaze", v))
        self._slider(host, "锐化强度", 0, 200, 1, 0, lambda: self.params.sharpenAmount,
                     lambda v: setattr(self.params, "sharpenAmount", v))
        self._slider(host, "锐化半径", 0.3, 10, 0.1, 1, lambda: self.params.sharpenRadius,
                     lambda v: setattr(self.params, "sharpenRadius", v))
        self._slider(host, "锐化阈值", 0, 100, 1, 0, lambda: self.params.sharpenThreshold,
                     lambda v: setattr(self.params, "sharpenThreshold", v))
        self._section(host, "降噪")  # 分组
        self._slider(host, "亮度降噪", 0, 100, 1, 0, lambda: self.params.denoiseLuma,
                     lambda v: setattr(self.params, "denoiseLuma", v))
        self._slider(host, "色彩降噪", 0, 100, 1, 0, lambda: self.params.denoiseChroma,
                     lambda v: setattr(self.params, "denoiseChroma", v))

    def _page_effects(self, parent):
        """特效页 + 水印。"""
        host = self._new_page(parent, "特效")  # 页
        self._section(host, "内置特效")  # 分组
        self._combo(host, "特效", EFFECT_NAMES, lambda: self.params.effectType,
                    lambda i: setattr(self.params, "effectType", i))
        self._slider(host, "强度", 0, 100, 1, 0, lambda: self.params.effectAmount,
                     lambda v: setattr(self.params, "effectAmount", v))
        self._slider(host, "半径/长度", 0, 64, 0.1, 1, lambda: self.params.effectRadius,
                     lambda v: setattr(self.params, "effectRadius", v))
        self._slider(host, "角度", -180, 180, 1, 0, lambda: self.params.effectAngle,
                     lambda v: setattr(self.params, "effectAngle", v))
        self._slider(host, "色调分离级数", 2, 32, 1, 0, lambda: self.params.posterizeLevels,
                     lambda v: setattr(self.params, "posterizeLevels", int(v)))
        self._slider(host, "二值化阈值", 0, 255, 1, 0, lambda: self.params.thresholdValue,
                     lambda v: setattr(self.params, "thresholdValue", int(v)))
        self._check(host, "自适应阈值", lambda: self.params.thresholdAdaptive,
                    lambda v: setattr(self.params, "thresholdAdaptive", v))
        self._check(host, "Sobel 叠加到彩图", lambda: self.params.sobelOverlay,
                    lambda v: setattr(self.params, "sobelOverlay", v))
        self._slider(host, "像素块大小", 2, 128, 1, 0, lambda: self.params.pixelSize,
                     lambda v: setattr(self.params, "pixelSize", v))
        self._slider(host, "柔光阈值", 0, 100, 1, 0, lambda: self.params.softGlowThreshold,
                     lambda v: setattr(self.params, "softGlowThreshold", v))
        self._button(host, "选择双色调暗部颜色", lambda: self.pick_color("duotoneShadow", "双色调暗部"))  # 暗部色
        self._button(host, "选择双色调亮部颜色", lambda: self.pick_color("duotoneHighlight", "双色调亮部"))  # 亮部色
        self._section(host, "水印")  # 分组
        self._check(host, "启用水印", lambda: self.params.wmEnabled, lambda v: setattr(self.params, "wmEnabled", v))
        self._entry(host, "水印文字", lambda: self.params.wmText, lambda v: setattr(self.params, "wmText", v))  # 文字
        self._entry(host, "水印字体", lambda: self.params.wmFontFamily,
                    lambda v: setattr(self.params, "wmFontFamily", v))  # 字体
        self._combo(host, "位置", WM_POSITION_NAMES, lambda: self.params.wmPosition,
                    lambda i: setattr(self.params, "wmPosition", i))  # 位置
        self._slider(host, "字号%短边", 1, 20, 0.1, 1, lambda: self.params.wmSize,
                     lambda v: setattr(self.params, "wmSize", v))
        self._slider(host, "不透明度", 0, 100, 1, 0, lambda: self.params.wmOpacity,
                     lambda v: setattr(self.params, "wmOpacity", v))
        self._slider(host, "旋转角度", -90, 90, 1, 0, lambda: self.params.wmRotation,
                     lambda v: setattr(self.params, "wmRotation", v))
        self._slider(host, "边距%", 0, 20, 0.1, 1, lambda: self.params.wmMargin,
                     lambda v: setattr(self.params, "wmMargin", v))
        self._check(host, "平铺", lambda: self.params.wmTile, lambda v: setattr(self.params, "wmTile", v))
        self._slider(host, "图片水印宽度%", 1, 100, 1, 0, lambda: self.params.wmImageScale,
                     lambda v: setattr(self.params, "wmImageScale", v))
        self._button(host, "选择图片水印…", self.choose_watermark_image)  # 图片水印
        self._button(host, "选择水印颜色", lambda: self.pick_color("wmColor", "水印颜色"))  # 颜色

    def _page_geometry(self, parent):
        """几何页：旋转、裁剪、缩放、色彩空间。"""
        host = self._new_page(parent, "几何")  # 页
        self._section(host, "旋转与翻转")  # 分组
        self._button(host, "向左旋转 90°", lambda: self.rotate_quarter(-1))  # 左转
        self._button(host, "向右旋转 90°", lambda: self.rotate_quarter(1))  # 右转
        self._slider(host, "任意角度校正", -45, 45, 0.1, 1, lambda: self.params.straighten,
                     lambda v: setattr(self.params, "straighten", v))
        self._check(host, "水平翻转", lambda: self.params.flipH, lambda v: setattr(self.params, "flipH", v))
        self._check(host, "垂直翻转", lambda: self.params.flipV, lambda v: setattr(self.params, "flipV", v))
        self._section(host, "裁剪（归一化坐标）")  # 分组
        self._check(host, "启用裁剪", lambda: self.params.cropEnabled, lambda v: setattr(self.params, "cropEnabled", v))
        self._slider(host, "左边界", 0, 0.99, 0.001, 3, lambda: self.params.cropX,
                     lambda v: setattr(self.params, "cropX", v))
        self._slider(host, "上边界", 0, 0.99, 0.001, 3, lambda: self.params.cropY,
                     lambda v: setattr(self.params, "cropY", v))
        self._slider(host, "宽度", 0.01, 1, 0.001, 3, lambda: self.params.cropW,
                     lambda v: setattr(self.params, "cropW", v))
        self._slider(host, "高度", 0.01, 1, 0.001, 3, lambda: self.params.cropH,
                     lambda v: setattr(self.params, "cropH", v))
        self._section(host, "缩放与色彩空间")  # 分组
        self._check(host, "启用输出缩放", lambda: self.params.resizeEnabled,
                    lambda v: setattr(self.params, "resizeEnabled", v))
        self._slider(host, "目标宽度", 0, 8000, 1, 0, lambda: self.params.resizeWidth,
                     lambda v: setattr(self.params, "resizeWidth", int(v)))
        self._slider(host, "目标高度", 0, 8000, 1, 0, lambda: self.params.resizeHeight,
                     lambda v: setattr(self.params, "resizeHeight", int(v)))
        self._check(host, "保持宽高比", lambda: self.params.resizeKeepAspect,
                    lambda v: setattr(self.params, "resizeKeepAspect", v))
        self._combo(host, "输出色彩空间", COLOR_SPACES,
                    lambda: max(0, COLOR_SPACES.index(
                        self.params.colorSpace)) if self.params.colorSpace in COLOR_SPACES else 0,
                    lambda i: setattr(self.params, "colorSpace",
                                      COLOR_SPACES[clamp_int(i, 0, len(COLOR_SPACES) - 1)]))  # 色彩空间

    def _page_cv(self, parent):
        """视觉工具页。"""
        host = self._new_page(parent, "视觉")  # 页
        self._section(host, "计算机视觉工具")  # 分组
        self._check(host, "启用 CV 工具链", lambda: self.params.cvEnabled,
                    lambda v: setattr(self.params, "cvEnabled", v))
        self._check(host, "先灰度化", lambda: self.params.cvUseGray, lambda v: setattr(self.params, "cvUseGray", v))
        self._slider(host, "灰度权重 R", 0, 10, 1, 0, lambda: self.params.grayWeightR,
                     lambda v: setattr(self.params, "grayWeightR", int(v)))
        self._slider(host, "灰度权重 G", 0, 10, 1, 0, lambda: self.params.grayWeightG,
                     lambda v: setattr(self.params, "grayWeightG", int(v)))
        self._slider(host, "灰度权重 B", 0, 10, 1, 0, lambda: self.params.grayWeightB,
                     lambda v: setattr(self.params, "grayWeightB", int(v)))
        self._slider(host, "均值滤波半径", 0, 20, 1, 0, lambda: self.params.meanRadius,
                     lambda v: setattr(self.params, "meanRadius", int(v)))
        self._slider(host, "CV 伽马", 0.1, 3, 0.01, 2, lambda: self.params.cvGamma,
                     lambda v: setattr(self.params, "cvGamma", v))
        self._combo(host, "函数变换", TONE_FUNCTION_NAMES, lambda: self.params.cvToneFunction,
                    lambda i: setattr(self.params, "cvToneFunction", i))
        self._slider(host, "函数参数", 0, 100, 1, 0, lambda: self.params.cvToneParam,
                     lambda v: setattr(self.params, "cvToneParam", int(v)))
        self._check(host, "人脸定位", lambda: self.params.faceDetectEnabled,
                    lambda v: setattr(self.params, "faceDetectEnabled", v))
        self._check(host, "人脸区域柔化提亮", lambda: self.params.faceEnhance,
                    lambda v: setattr(self.params, "faceEnhance", v))
        self._button(host, "立即检测人脸", self.detect_face)  # 检测
        self._hint(host, "人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。")  # 说明

    def _page_presets(self, parent):
        """预设页。"""
        host = self._new_page(parent, "预设")  # 页
        self._section(host, "预设")  # 分组
        self.preset_list = tk.Listbox(host, height=12, bg=self.theme.bg, fg=self.theme.text,
                                      highlightthickness=0, selectbackground=self.theme.accent)  # 预设列表
        self.preset_list.pack(fill="x", padx=6, pady=2)  # 布局
        self._button(host, "套用所选预设", self.apply_selected_preset)  # 套用
        self._button(host, "保存当前为预设…", self.save_preset_dialog)  # 保存
        self._button(host, "删除所选预设", self.delete_selected_preset)  # 删除
        self._button(host, "导入预设文件…", self.import_preset_dialog)  # 导入
        self._button(host, "导出所选预设…", self.export_selected_preset)  # 导出
        self._section(host, "编辑")  # 分组
        self._button(host, "复制设置", self.copy_settings)  # 复制
        self._button(host, "粘贴设置", self.paste_settings)  # 粘贴
        self._button(host, "重置全部", self.reset_all)  # 重置

    # ==================================================================
    # 主题与样式
    # ==================================================================

    def _apply_ttk_style(self):
        """统一 ttk 控件（Notebook / Combobox / Progressbar）的配色。"""
        try:  # ttk 样式可能因平台失败
            style = ttk.Style(self.root)  # 样式对象
            style.theme_use("clam")  # clam 最容易改色
            style.configure("TNotebook", background=self.theme.panel, borderwidth=0)  # 页签容器
            style.configure("TNotebook.Tab", background=self.theme.bg, foreground=self.theme.text,
                            padding=(2, 2), font=("Microsoft YaHei", 9))  # 页签
            style.map("TNotebook.Tab", background=[("selected", self.theme.panel)],
                      foreground=[("selected", self.theme.accent)])  # 选中态
            style.configure("TCombobox", fieldbackground=self.theme.bg, background=self.theme.panel,
                            foreground=self.theme.text, arrowcolor=self.theme.text)  # 下拉
            style.map("TCombobox", fieldbackground=[("readonly", self.theme.bg)],
                      foreground=[("readonly", self.theme.text)],
                      selectbackground=[("readonly", self.theme.bg)],
                      selectforeground=[("readonly", self.theme.text)])  # 只读态配色
            style.configure("Horizontal.TProgressbar", background=self.theme.accent)  # 进度条
            style.configure("Xu.Horizontal.TScale", background=self.theme.panel,
                            troughcolor=self.theme.bg)  # 滑块
            style.map("Xu.Horizontal.TScale", background=[("active", self.theme.accent)])  # 悬停色
        except Exception as ex:  # 失败只记日志
            write_log("ttk 样式失败：" + str(ex))

    def _on_theme_selected(self, _event=None):
        """主题下拉切换：保存设置并重建界面（保持参数与文件）。"""
        from xu_widgets import THEMES  # 延迟导入
        names = [t["name"] for t in THEMES]  # 主题名
        if self.theme_var.get() in names:  # 有效
            self.settings.theme = names.index(self.theme_var.get())  # 写设置
            self.settings.save()  # 持久化
        self.theme.apply(self.settings.theme)  # 应用主题
        self.theme.apply_glass(self.settings.glassOpacity)  # 应用玻璃不透明度
        self.root.configure(bg=self.theme.bg)  # 根背景
        self.container.destroy()  # 销毁旧界面
        self._build_ui()  # 重建
        self._restore_view()  # 恢复显示
        self._set_status("已切换主题：" + self.theme.name())  # 状态

    def _restore_view(self):
        """重建后恢复查看器、直方图、胶片条、曲线。"""
        if self.preview_source is not None:  # 有图
            self.viewer.set_image(self.preview_source, self.preview_source)  # 先放预览并适应
        if self.filmstrip is not None:  # 胶片条
            self.filmstrip.set_items(self.thumbs, self.files, self.index)  # 恢复
        if self.curve_editor is not None:  # 曲线
            self.curve_editor.set_curves(self.params.curve, self.curve_editor.channel)  # 恢复
        self._schedule_render()  # 重新渲染

    # ==================================================================
    # 撤销 / 参数 / 刷新
    # ==================================================================

    def _before_change(self):
        """改动前调用：按 500ms 合并规则压入撤销栈。"""
        if self.applying:  # 程序化应用
            return
        now = time.time()  # 当前时间
        if now - self.last_undo > 0.5:  # 合并窗口
            self.undo_stack.append(self.params.clone())  # 入栈
            limit = max(5, int(self.settings.undoLevels))  # 层数限制
            while len(self.undo_stack) > limit:  # 超出
                self.undo_stack.pop(0)  # 丢最旧
            self.redo_stack.clear()  # 新改动清空重做
            self.last_undo = now  # 记录时间

    def _on_param_change(self, setter, value):
        """控件回调：记撤销、写参数、安排渲染。"""
        self._before_change()  # 撤销
        setter(value)  # 写参数
        self._schedule_render()  # 渲染
        self._update_import_info()  # 信息

    def _on_curve_changed(self):
        """曲线变化回调。"""
        self._before_change()  # 撤销
        self._schedule_render()  # 渲染

    def undo(self):
        """撤销。"""
        if not self.undo_stack:  # 空
            self._set_status("没有可撤销的操作")
            return
        self.redo_stack.append(self.params.clone())  # 当前进重做
        p = self.undo_stack.pop()  # 取上一个
        self._apply_params(p)  # 应用
        self.last_undo = 0.0  # 下次立即入栈
        self._set_status("已撤销")

    def redo(self):
        """重做。"""
        if not self.redo_stack:  # 空
            self._set_status("没有可重做的操作")
            return
        self.undo_stack.append(self.params.clone())  # 当前进撤销
        p = self.redo_stack.pop()  # 取重做
        self._apply_params(p)  # 应用
        self.last_undo = 0.0  # 复位
        self._set_status("已重做")

    def _apply_params(self, p):
        """应用一整份参数（不记录撤销）。"""
        self.applying = True  # 抑制回调
        self.params = p.clone()  # 深拷贝
        self.refresh_all()  # 刷新控件
        self.applying = False  # 恢复
        self._schedule_render()  # 渲染
        self._update_import_info()  # 信息

    def refresh_all(self):
        """刷新所有控件显示值。"""
        self.applying = True  # 抑制
        for action in list(self.refresh_actions):  # 逐个
            try:  # 单个控件失败不影响其它
                action()
            except Exception as ex:  # 记录
                write_log("刷新控件失败：" + str(ex))
        self.applying = False  # 恢复
        if self.curve_editor is not None:  # 曲线单独刷新
            self.curve_editor.set_curves(self.params.curve)
        self._refresh_preset_list()  # 预设列表
        self._refresh_recent_list()  # 最近文件

    def reset_all(self):
        """重置全部参数。"""
        self._before_change()  # 撤销
        self.params.reset()  # 默认
        self.refresh_all()  # 刷新
        self._schedule_render()  # 渲染
        self._set_status("已重置全部参数")  # 状态

    def reset_curve(self):
        """曲线复位为线性。"""
        self._before_change()  # 撤销
        self.params.curve.reset()  # 复位
        self.refresh_all()  # 刷新
        self._schedule_render()  # 渲染
        self._set_status("曲线已复位为线性")  # 状态

    def copy_settings(self):
        """复制当前设置。"""
        self.clipboard_params = self.params.clone()  # 深拷贝
        self._set_status("已复制当前设置")  # 状态

    def paste_settings(self):
        """粘贴设置。"""
        if self.clipboard_params is None:  # 空
            self._set_status("剪贴板里没有设置")
            return
        self._before_change()  # 撤销
        self.params.copy_from(self.clipboard_params)  # 覆盖
        self.refresh_all()  # 刷新
        self._schedule_render()  # 渲染
        self._set_status("已粘贴设置")  # 状态

    # ==================================================================
    # 渲染
    # ==================================================================

    def _schedule_render(self):
        """安排渲染（110ms 防抖）。"""
        if self.render_timer is not None:  # 取消旧计时
            try:  # 窗口可能已销毁
                self.root.after_cancel(self.render_timer)
            except Exception:  # 忽略
                pass
        self.render_timer = self.root.after(110, self._render_now)  # 重新计时

    def _render_now(self):
        """后台线程执行完整预览管线。"""
        self.render_timer = None  # 计时器已触发
        if self.preview_source is None:  # 无图
            return
        self.render_generation += 1  # 新代号
        generation = self.render_generation  # 捕获
        snapshot = self.params.clone()  # 参数快照
        source = self.preview_source  # 预览源
        start = time.perf_counter()  # 计时起点

        def worker():
            """后台渲染。"""
            try:  # 渲染失败也要回报
                image, face = render_pipeline(source, snapshot, True)  # 跑管线
                elapsed = (time.perf_counter() - start) * 1000.0  # 毫秒
                self.render_queue.put((generation, image, face, elapsed, source.width, source.height))  # 回报
            except Exception as ex:  # 失败
                write_log("预览渲染失败：" + str(ex))  # 记日志
                self.render_queue.put((generation, None, None, 0.0, 0, 0))  # 回报失败

        threading.Thread(target=worker, daemon=True).start()  # 启动

    def _poll_render(self):
        """轮询渲染结果并更新界面。"""
        try:  # 队列为空是常态
            while True:  # 取完为止
                generation, image, face, elapsed, sw, sh = self.render_queue.get_nowait()  # 取一条
                if generation != self.render_generation:  # 过期结果
                    continue
                if image is None:  # 渲染失败
                    self._set_status("渲染失败，详见日志")
                    continue
                self.face_rect = face  # 人脸框
                self.viewer.set_image(image, self.preview_source)  # 显示
                self.histogram.set_data(histogram(image))  # 直方图
                self._photo_ref = image  # 保留引用
                self._set_status("渲染 %.0f ms · 预览 %d×%d · 线程 %d" %
                                 (elapsed, image.width, image.height, threading.active_count()))  # 状态
                self._update_import_info()  # 信息
        except queue.Empty:  # 没有结果
            pass
        if not self._closing:  # 窗口还在
            self.root.after(60, self._poll_render)  # 继续轮询

    def _set_status(self, text):
        """更新状态栏。"""
        try:  # 窗口可能已销毁
            self.status.configure(text=text)  # 写状态
        except Exception:  # 忽略
            pass

    # ==================================================================
    # 文件操作
    # ==================================================================

    def dialog_open_files(self):
        """打开图片文件对话框。"""
        paths = filedialog.askopenfilenames(parent=self.root, title="打开图片",
                                            filetypes=[("图片",
                                                        "*.jpg *.jpeg *.png *.bmp *.tif *.tiff *.gif *.ico *.webp *.tga *.pnm "
                                                        "*.arw *.nef *.dng *.cr2 *.cr3 *.raf *.orf *.rw2 *.pef"),
                                                       ("所有文件", "*.*")])  # 多选
        if paths:  # 选择成功
            self.open_files(list(paths))  # 打开

    def dialog_open_folder(self):
        """打开文件夹内所有图片。"""
        folder = filedialog.askdirectory(parent=self.root, title="打开文件夹")  # 目录框
        if not folder:  # 取消
            return
        exts = (".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff", ".gif", ".ico", ".webp",
                ".arw", ".nef", ".dng", ".cr2", ".cr3", ".raf", ".orf", ".rw2", ".pef")  # 支持格式
        paths = [os.path.join(folder, n) for n in sorted(os.listdir(folder))
                 if n.lower().endswith(exts)]  # 收集
        if paths:  # 有文件
            self.open_files(paths)  # 打开
        else:  # 没有
            messagebox.showinfo("打开文件夹", "该文件夹里没有支持的图片。", parent=self.root)  # 提示

    def open_files(self, paths):
        """把一组文件加入列表并打开第一张。"""
        added = False  # 是否有新增
        for path in paths:  # 逐个
            if os.path.isfile(path) and path not in self.files:  # 新文件
                self.files.append(path)  # 加入
                self._add_recent(path)  # 最近文件
                added = True  # 标记
        if added or (self.index < 0 and self.files):  # 需要打开
            self._refresh_filmstrip()  # 缩略图
            self.open_index(0 if self.index < 0 else self.index)  # 打开当前或第一张

    def open_index(self, index):
        """打开列表中的第 index 张。"""
        if index < 0 or index >= len(self.files):  # 越界
            return
        try:  # 读取可能失败
            self._set_status("正在读取 " + os.path.basename(self.files[index]) + " …")
            self.root.update_idletasks()  # 刷新状态
            src = XuBitmap.from_file(self.files[index])  # 读取
            self.source = src  # 保存原图
            self.preview_source = src.fit_preview(self.settings.previewEdge)  # 预览
            self.index = index  # 索引
            self.viewer.set_image(self.preview_source, self.preview_source)  # 显示并自动适应
            self._refresh_filmstrip()  # 胶片条
            self.histogram.set_data(histogram(self.preview_source))  # 直方图
            self.curve_editor.set_curves(self.params.curve, self.curve_editor.channel)  # 曲线
            self._update_import_info()  # 信息
            self._schedule_render()  # 渲染
            self._set_status("已打开 %s（%d×%d）" % (os.path.basename(self.files[index]), src.width, src.height))
        except Exception as ex:  # 失败
            write_log("打开失败 %s：%s" % (self.files[index], ex))  # 记日志
            messagebox.showerror("打开失败", "打开失败：%s\n\n提示：若为 RAW 文件，程序会尝试提取内嵌 JPEG 预览；"
                                             "失败则请先用相机厂商软件导出 DNG/TIFF。" % ex, parent=self.root)  # 提示

    def paste_clipboard(self):
        """从剪贴板读取图片。"""
        try:  # 剪贴板可能没有图片
            img = ImageGrab.grabclipboard()  # 获取
            if not isinstance(img, Image.Image):  # 不是图片
                messagebox.showinfo("粘贴", "剪贴板里没有图片。", parent=self.root)  # 提示
                return
            src = XuBitmap.from_pil(img)  # 转容器
            self.source = src  # 原图
            self.preview_source = src.fit_preview(self.settings.previewEdge)  # 预览
            self.files.append("clipboard.png")  # 占位文件名
            self.thumbs.append(self.preview_source.fit_preview(140))  # 缩略图
            self.index = len(self.files) - 1  # 索引
            self.viewer.set_image(self.preview_source, self.preview_source)  # 显示
            self.viewer.fit()  # 适应
            self._refresh_filmstrip()  # 胶片条
            self.histogram.set_data(histogram(self.preview_source))  # 直方图
            self._update_import_info()  # 信息
            self._schedule_render()  # 渲染
            self._set_status("已从剪贴板粘贴图片")
        except Exception as ex:  # 失败
            messagebox.showerror("粘贴", "粘贴失败：" + str(ex), parent=self.root)  # 提示

    def _add_recent(self, path):
        """加入最近文件列表。"""
        if path in self.settings.recent:  # 去重
            self.settings.recent.remove(path)
        self.settings.recent.insert(0, path)  # 插到最前
        self.settings.recent = self.settings.recent[:12]  # 限制数量
        self.settings.save()  # 持久化
        self._refresh_recent_list()  # 刷新 UI

    def _refresh_recent_list(self):
        """刷新导入页的最近文件列表。"""
        if not hasattr(self, "recent_list"):  # 页签还没建好
            return
        try:  # 控件可能已销毁
            self.recent_list.delete(0, "end")  # 清空
            for path in self.settings.recent:  # 逐项
                self.recent_list.insert("end", path)  # 加入
        except Exception:  # 忽略
            pass

    def _on_recent_open(self, _event=None):
        """双击最近文件打开。"""
        sel = self.recent_list.curselection() if hasattr(self, "recent_list") else ()  # 选中
        if sel:  # 有选中
            path = self.recent_list.get(sel[0])  # 路径
            if os.path.exists(path):  # 存在
                self.open_files([path])  # 打开
            else:  # 不存在
                messagebox.showwarning("最近文件", "文件已不存在：" + path, parent=self.root)  # 提示

    def _refresh_filmstrip(self):
        """补齐缩略图并刷新胶片条。"""
        limit = 200  # 缩略图上限，防止内存爆掉
        while len(self.thumbs) < len(self.files) and len(self.thumbs) < limit:  # 补齐
            path = self.files[len(self.thumbs)]  # 下一个文件
            try:  # 读取可能失败
                bmp = XuBitmap.from_file(path)  # 读取
                self.thumbs.append(bmp.fit_preview(140))  # 缩略
            except Exception:  # 失败占位
                self.thumbs.append(XuBitmap(10, 10, 255))
        if hasattr(self, "filmstrip") and self.filmstrip is not None:  # 控件还在
            self.filmstrip.set_items(self.thumbs, [os.path.basename(f) for f in self.files], self.index)  # 刷新

    def _update_import_info(self):
        """更新导入页与右侧信息。"""
        if self.source is None:  # 没图
            text = "尚未打开图片"
        else:  # 有图
            avg = average_color(self.preview_source)  # 平均色
            film = find_film(self.params.filmStock)  # 胶片
            paper = find_print(self.params.printStock)  # 相纸
            name = os.path.basename(self.files[self.index]) if 0 <= self.index < len(
                self.files) else "clipboard.png"  # 文件名
            exif = self._exif_summary()  # EXIF 摘要
            text = ("文件：%s\n尺寸：%d × %d\n预览：%d × %d\n平均色：R%d G%d B%d\n胶片：%s\n相纸：%s\n人脸：%s%s" %
                    (name, self.source.width, self.source.height, self.preview_source.width, self.preview_source.height,
                     r_of(avg), g_of(avg), b_of(avg), film["nameZh"] if film else "无",
                     paper["nameZh"] if paper else "无",
                     "未检测" if not self.face_rect else "%d,%d %d×%d" % self.face_rect, exif))
        if hasattr(self, "info_label"):  # 右侧信息
            try:
                self.info_label.configure(text=text)
            except Exception:
                pass
        if hasattr(self, "import_info"):  # 导入页信息
            try:
                self.import_info.configure(text=text)
            except Exception:
                pass

    def _exif_summary(self):
        """读取 EXIF 摘要（相机、镜头、曝光），读不到就返回空。"""
        try:  # EXIF 解析可能失败
            path = self.files[self.index] if 0 <= self.index < len(self.files) else None  # 当前文件
            if not path or path == "clipboard.png":  # 剪贴板/无文件
                return ""
            with Image.open(path) as img:  # 打开
                exif = img.getexif()  # EXIF
                if not exif:  # 没有
                    return ""
                make = exif.get(271, "")  # 厂商
                model = exif.get(272, "")  # 型号
                parts = [str(x) for x in (make, model) if x]  # 合并
                return "\nEXIF：" + " ".join(parts) if parts else ""  # 返回
        except Exception:  # 失败
            return ""

    # ==================================================================
    # 工具动作
    # ==================================================================

    def viewer_fit(self):
        """查看器适应窗口。"""
        self.viewer.fit()  # 调用控件

    def viewer_actual(self):
        """查看器 100%。"""
        self.viewer.actual_size()  # 调用控件

    def toggle_compare(self):
        """前后对比分屏开关。"""
        self.viewer.compare = not self.viewer.compare  # 切换
        self.viewer.redraw()  # 重绘
        self._set_status("对比模式：左原图 / 右效果" if self.viewer.compare else "普通模式")  # 状态

    def toggle_pick(self):
        """吸管模式开关。"""
        self.viewer.pick_mode = not self.viewer.pick_mode  # 切换
        self.viewer.configure(cursor="crosshair" if self.viewer.pick_mode else "")  # 光标
        self._set_status("吸管模式：点击画面中性灰区域" if self.viewer.pick_mode else "普通模式")  # 状态

    def toggle_fullscreen(self):
        """全屏切换。"""
        full = bool(self.root.attributes("-fullscreen"))  # 当前状态
        self.root.attributes("-fullscreen", not full)  # 切换

    def auto_white_balance(self):
        """灰世界自动白平衡：把三通道增益折算成 shift。"""
        if self.preview_source is None:  # 无图
            messagebox.showinfo("自动白平衡", "请先打开图片。", parent=self.root)  # 提示
            return
        gr, gg, gb = estimate_gray_world(self.preview_source)  # 估计
        self._before_change()  # 撤销
        self.params.wbEnabled = True  # 打开
        import math  # 延迟导入
        self.params.wbShiftR = clamp(math.log(gr) * 100.0, -100, 100)  # 红
        self.params.wbShiftG = clamp(math.log(gg) * 100.0, -100, 100)  # 绿
        self.params.wbShiftB = clamp(math.log(gb) * 100.0, -100, 100)  # 蓝
        self.refresh_all()  # 刷新
        self._schedule_render()  # 渲染
        self._set_status("自动白平衡：增益 R%.2f G%.2f B%.2f" % (gr, gg, gb))  # 状态

    def auto_exposure(self):
        """自动曝光：按中位亮度给 EV。"""
        if self.preview_source is None:  # 无图
            messagebox.showinfo("自动曝光", "请先打开图片。", parent=self.root)  # 提示
            return
        ev = estimate_auto_exposure_ev(self.preview_source)  # 估计
        self._before_change()  # 撤销
        self.params.exposure = clamp(self.params.exposure + ev, -5, 5)  # 叠加
        self.refresh_all()  # 刷新
        self._schedule_render()  # 渲染
        self._set_status("自动曝光：%.2f EV" % ev)  # 状态

    def on_pick_color(self, ix, iy, rgb):
        """吸管取白平衡。"""
        r, g, b = rgb  # 拆通道
        if r + g + b < 30:  # 太暗
            self._set_status("取样过暗，换一个中性区域")
            return
        import math  # 延迟导入
        target = (r + g + b) / 3.0  # 目标灰
        self._before_change()  # 撤销
        self.params.wbEnabled = True  # 打开
        self.params.wbShiftR = clamp(math.log(max(1.0, target) / max(1.0, r)) * 100, -100, 100)  # 红
        self.params.wbShiftG = clamp(math.log(max(1.0, target) / max(1.0, g)) * 100, -100, 100)  # 绿
        self.params.wbShiftB = clamp(math.log(max(1.0, target) / max(1.0, b)) * 100, -100, 100)  # 蓝
        self.refresh_all()  # 刷新
        self._schedule_render()  # 渲染
        self._set_status("吸管白平衡：取样 RGB(%d,%d,%d)" % (r, g, b))  # 状态

    def detect_face(self):
        """人脸定位并显示区域。"""
        if self.preview_source is None:  # 无图
            messagebox.showinfo("人脸定位", "请先打开图片。", parent=self.root)  # 提示
            return
        rect = detect_largest_face(self.preview_source)  # 检测
        self.face_rect = rect  # 记录
        self._update_import_info()  # 信息
        if rect:  # 找到
            self._set_status("人脸区域：%d,%d %d×%d" % rect)  # 状态
            messagebox.showinfo("人脸定位", "检测到人脸区域：\n%d, %d  宽 %d 高 %d" % rect, parent=self.root)  # 提示
        else:  # 没找到
            self._set_status("未检测到可信人脸区域")  # 状态
            messagebox.showinfo("人脸定位", "未检测到可信人脸。\n可尝试先提高对比度或换一张人像。",
                                parent=self.root)  # 提示

    def rotate_quarter(self, delta):
        """90 度旋转（delta=±1）。"""
        self._before_change()  # 撤销
        self.params.quarterTurns = (self.params.quarterTurns + delta) % 4  # 更新
        self.refresh_all()  # 刷新
        self._schedule_render()  # 渲染
        self._set_status("旋转：%d × 90°" % self.params.quarterTurns)  # 状态

    def pick_color(self, attr, title):
        """选择颜色并写回 ARGB。"""
        current = getattr(self.params, attr)  # 当前颜色
        initial = "#%02x%02x%02x" % (r_of(current), g_of(current), b_of(current))  # 初始色
        chosen = colorchooser.askcolor(color=initial, title=title, parent=self.root)  # 颜色框
        if chosen and chosen[0]:  # 选中
            r, g, b = [int(x) for x in chosen[0]]  # 拆通道
            self._before_change()  # 撤销
            setattr(self.params, attr, argb(a_of(current) if attr != "wmColor" else 0xD2, r, g, b))  # 写回
            self._schedule_render()  # 渲染
            self._set_status("已设置颜色：" + title)  # 状态

    def choose_watermark_image(self):
        """选择图片水印。"""
        path = filedialog.askopenfilename(parent=self.root, title="选择图片水印",
                                          filetypes=[("图片", "*.png *.jpg *.jpeg *.bmp *.gif")])  # 文件框
        if path:  # 选中
            self._before_change()  # 撤销
            self.params.wmImagePath = path  # 写参数
            self._schedule_render()  # 渲染
            self._set_status("图片水印：" + os.path.basename(path))  # 状态

    def show_settings(self):
        """打开首选项。"""
        dlg = SettingsDialog(self.root, self.theme, self.settings)  # 对话框
        self.root.wait_window(dlg)  # 等待关闭
        if dlg.result:  # 确认
            self.settings.save()  # 保存
            self.theme.apply(self.settings.theme)  # 主题
            self.theme.apply_glass(self.settings.glassOpacity)  # 玻璃不透明度
            self.root.configure(bg=self.theme.bg)  # 背景
            self.container.destroy()  # 重建界面
            self._build_ui()  # 重建
            if self.source is not None:  # 重建预览
                self.preview_source = self.source.fit_preview(self.settings.previewEdge)  # 重新缩放
            self._restore_view()  # 恢复
            self._set_status("首选项已保存")  # 状态

    def show_about(self):
        """关于对话框。"""
        dlg = AboutDialog(self.root, self.theme)  # 对话框
        self.root.wait_window(dlg)  # 等待

    def show_shortcuts(self):
        """快捷键说明。"""
        messagebox.showinfo("快捷键",
                            "Ctrl+O 打开 / Ctrl+S 保存 / Ctrl+E 导出 / Ctrl+B 批处理\n"
                            "Ctrl+Z 撤销 / Ctrl+Y 重做 / \\ 对比 / W 吸管 / F 人脸\n"
                            "Ctrl+0 适应 / Ctrl+1 100% / Ctrl++ 放大 / Ctrl+- 缩小\n"
                            "← → 上一张/下一张 / F11 全屏 / Ctrl+, 首选项\n"
                            "Ctrl+Alt+C 复制设置 / Ctrl+Alt+V 粘贴设置", parent=self.root)  # 文本

    # ==================================================================
    # 预设
    # ==================================================================

    def _refresh_preset_list(self):
        """刷新预设列表。"""
        if not hasattr(self, "preset_list"):  # 还没建页
            return
        try:  # 控件可能已销毁
            self.preset_list.delete(0, "end")  # 清空
            for name in preset_names():  # 逐个
                self.preset_list.insert("end", name)  # 加入
            if self.preset_list.size() > 0 and not self.preset_list.curselection():  # 默认选第一个
                self.preset_list.selection_set(0)
        except Exception:  # 忽略
            pass

    def _selected_preset_name(self):
        """取当前选中的预设名。"""
        if not hasattr(self, "preset_list"):  # 没有列表
            return None
        sel = self.preset_list.curselection()  # 选中
        return self.preset_list.get(sel[0]) if sel else None  # 返回名称

    def apply_selected_preset(self):
        """套用所选预设。"""
        name = self._selected_preset_name()  # 名称
        if not name:  # 未选
            return
        p, found = by_name(name)  # 查
        if not found:  # 找不到
            messagebox.showwarning("预设", "找不到预设：" + name, parent=self.root)  # 提示
            return
        self._before_change()  # 撤销
        p.wmEnabled = self.params.wmEnabled  # 保留水印开关
        p.wmText = self.params.wmText  # 保留水印文字
        self._apply_params(p)  # 应用
        self._set_status("已套用预设：" + name)  # 状态

    def save_preset_dialog(self):
        """保存当前参数为预设。"""
        name = simpledialog.askstring("保存预设", "请输入预设名称：", initialvalue="我的预设", parent=self.root)  # 输入
        if not name:  # 取消
            return
        ok, error = save_preset(name, self.params)  # 保存
        if ok:  # 成功
            self._refresh_preset_list()  # 刷新
            self._set_status("已保存预设：" + name)  # 状态
        else:  # 失败
            messagebox.showerror("预设", "保存失败：" + error, parent=self.root)  # 提示

    def delete_selected_preset(self):
        """删除所选预设。"""
        name = self._selected_preset_name()  # 名称
        if not name:  # 未选
            return
        if not messagebox.askyesno("删除预设", "确定删除预设“%s”？" % name, parent=self.root):  # 确认
            return
        ok, error = delete_preset(name)  # 删除
        if ok:  # 成功
            self._refresh_preset_list()  # 刷新
            self._set_status("已删除预设：" + name)  # 状态
        else:  # 失败
            messagebox.showwarning("删除预设", error, parent=self.root)  # 提示

    def import_preset_dialog(self):
        """导入预设 JSON。"""
        path = filedialog.askopenfilename(parent=self.root, title="导入预设",
                                          filetypes=[("预设 JSON", "*.json")])  # 文件框
        if not path:  # 取消
            return
        name, p, error = import_preset(path)  # 读取
        if error:  # 失败
            messagebox.showerror("导入预设", "导入失败：" + error, parent=self.root)  # 提示
            return
        ok, error = save_preset(name or "导入预设", p)  # 保存为用户预设
        if ok:  # 成功
            self._refresh_preset_list()  # 刷新
            self._set_status("已导入预设：" + name)  # 状态
        else:  # 失败
            messagebox.showerror("导入预设", "导入后保存失败：" + error, parent=self.root)  # 提示

    def export_selected_preset(self):
        """导出所选预设。"""
        name = self._selected_preset_name()  # 名称
        if not name:  # 未选
            return
        p, found = by_name(name)  # 查
        if not found:  # 找不到
            return
        path = filedialog.asksaveasfilename(parent=self.root, title="导出预设", defaultextension=".json",
                                            filetypes=[("预设 JSON", "*.json")], initialfile=name + ".json")  # 文件框
        if not path:  # 取消
            return
        ok, error = export_preset(name, p, path)  # 导出
        if ok:  # 成功
            self._set_status("已导出预设：" + path)  # 状态
        else:  # 失败
            messagebox.showerror("导出预设", "导出失败：" + error, parent=self.root)  # 提示

    # ==================================================================
    # 保存 / 导出 / 批处理
    # ==================================================================

    def save_image(self, save_as):
        """保存（False=覆盖当前，True=另存为）。"""
        if self.source is None:  # 无图
            messagebox.showinfo("保存", "请先打开图片。", parent=self.root)  # 提示
            return
        current = self.files[self.index] if 0 <= self.index < len(self.files) else "clipboard.png"  # 当前文件
        if save_as or current == "clipboard.png":  # 另存为
            path = filedialog.asksaveasfilename(parent=self.root, title="保存图片",
                                                defaultextension=".jpg",
                                                filetypes=[("JPEG", "*.jpg"), ("PNG", "*.png"), ("BMP", "*.bmp"),
                                                           ("TIFF", "*.tif"), ("ICO", "*.ico")])  # 文件框
            if not path:  # 取消
                return
        else:  # 覆盖
            stem = os.path.splitext(current)[0]  # 原名
            path = stem + "_xu.jpg"  # 加后缀
        try:  # 渲染可能失败
            self._set_status("正在全尺寸渲染…")
            self.root.update_idletasks()  # 刷新状态
            full, _ = render_pipeline(self.source, self.params.clone(), False)  # 全尺寸
            ext = os.path.splitext(path)[1].lstrip(".").lower()  # 扩展名
            if ext in ("tif", "tiff"):  # TIFF 用 16 位手写
                save_tiff16(full, path)
            else:  # 其它格式
                full.save(path, ext, self.params.exportQuality)
            self._set_status("已保存 " + path)  # 状态
            self._add_recent(path)  # 最近文件
        except Exception as ex:  # 失败
            write_log("保存失败：" + str(ex))  # 日志
            messagebox.showerror("保存", "保存失败：" + str(ex), parent=self.root)  # 提示

    def quick_export(self):
        """导出对话框 → 全尺寸渲染 → 保存（含 LUT）。"""
        if self.source is None:  # 无图
            messagebox.showinfo("导出", "请先打开图片。", parent=self.root)  # 提示
            return
        default_dir = self.settings.exportDir or os.path.join(os.path.expanduser("~"), "Pictures")  # 默认目录
        source_path = self.files[self.index] if 0 <= self.index < len(self.files) else "image.jpg"  # 源路径
        dlg = ExportDialog(self.root, self.theme, self.params, source_path, default_dir)  # 对话框
        self.root.wait_window(dlg)  # 等待
        if not dlg.options:  # 取消
            return
        opt = dlg.options  # 选项
        try:  # 渲染可能失败
            self._set_status("正在全尺寸渲染…")
            self.root.update_idletasks()  # 刷新
            snapshot = self.params.clone()  # 快照
            if opt["resize"]:  # 应用尺寸
                snapshot.resizeEnabled = True
                snapshot.resizeWidth = opt["width"]
                snapshot.resizeHeight = opt["height"]
                snapshot.resizeKeepAspect = opt["keep_aspect"]
            full, _ = render_pipeline(self.source, snapshot, False)  # 全尺寸
            if opt["sixteen"] and opt["format"] in ("tif", "tiff"):  # 16 位 TIFF
                save_tiff16(full, opt["path"])
            else:  # 常规
                full.save(opt["path"], opt["format"], opt["quality"])
            self.settings.exportDir = os.path.dirname(opt["path"]) or default_dir  # 记住目录
            self.settings.save()  # 保存
            message = "导出完成：\n" + opt["path"]  # 提示
            if opt["export_lut"]:  # 同时导出 LUT
                ok, error = export_cube_lut(snapshot, opt["lut_path"], 33)  # 烘焙
                if ok:  # 成功
                    message += "\nLUT：" + opt["lut_path"]  # 提示
                else:  # 失败
                    message += "\nLUT 导出失败：" + error  # 提示
            self._set_status("已导出 " + opt["path"])  # 状态
            messagebox.showinfo("导出", message, parent=self.root)  # 提示
        except Exception as ex:  # 失败
            write_log("导出失败：" + str(ex))  # 日志
            messagebox.showerror("导出", "导出失败：" + str(ex), parent=self.root)  # 提示

    def show_batch(self):
        """打开批量处理对话框。"""
        default_dir = self.settings.exportDir or os.path.join(os.path.expanduser("~"), "Pictures")  # 默认目录
        dlg = BatchDialog(self.root, self.theme, self.params, default_dir)  # 对话框
        self.root.wait_window(dlg)  # 等待

    # ==================================================================
    # 最近文件、拖放、快捷键、关闭
    # ==================================================================

    def _hook_drag_drop(self):
        """挂接 Windows 拖放（windnd 可选；失败只记日志，不影响其它功能）。"""
        try:  # windnd 可能不可用
            import windnd  # 延迟导入
            def on_drop(paths):
                """拖放回调（可能来自别的线程）。"""
                decoded = []  # 解码结果
                for item in paths:  # 逐个
                    if isinstance(item, bytes):  # 字节
                        try:
                            item = item.decode("gbk")
                        except Exception:
                            item = item.decode("utf-8", "ignore")
                    decoded.append(str(item))  # 存字符串
                self.root.after(0, lambda: self.open_files(decoded))  # 回到主线程

            windnd.hook_dropfiles(self.root, func=on_drop, force_unicode=True)  # 挂接
        except Exception as ex:  # 失败
            write_log("拖放挂接失败（可用打开对话框替代）：" + str(ex))

    def _bind_shortcuts(self):
        """绑定全部快捷键。"""
        bindings = [
            ("<Control-o>", lambda e: self.dialog_open_files()),  # 打开
            ("<Control-s>", lambda e: self.save_image(False)),  # 保存
            ("<Control-Shift-S>", lambda e: self.save_image(True)),  # 另存
            ("<Control-e>", lambda e: self.quick_export()),  # 导出
            ("<Control-b>", lambda e: self.show_batch()),  # 批处理
            ("<Control-z>", lambda e: self.undo()),  # 撤销
            ("<Control-y>", lambda e: self.redo()),  # 重做
            ("<Control-Key-0>", lambda e: self.viewer_fit()),  # 适应
            ("<Control-Key-1>", lambda e: self.viewer_actual()),  # 100%
            ("<Control-plus>", lambda e: self.viewer.zoom_at(1.2)),  # 放大
            ("<Control-equal>", lambda e: self.viewer.zoom_at(1.2)),  # 放大（=）
            ("<Control-minus>", lambda e: self.viewer.zoom_at(1 / 1.2)),  # 缩小
            ("<Control-comma>", lambda e: self.show_settings()),  # 设置
            ("<Control-Alt-c>", lambda e: self.copy_settings()),  # 复制设置
            ("<Control-Alt-v>", lambda e: self.paste_settings()),  # 粘贴设置
            ("<F11>", lambda e: self.toggle_fullscreen()),  # 全屏
            ("<KeyPress-backslash>", lambda e: self._maybe_toggle_compare()),  # 对比
            ("<KeyPress-w>", lambda e: self._maybe_toggle_pick()),  # 吸管
            ("<KeyPress-f>", lambda e: self._maybe_detect_face()),  # 人脸
            ("<Left>", lambda e: self._prev_image()),  # 上一张
            ("<Right>", lambda e: self._next_image()),  # 下一张
        ]
        for sequence, handler in bindings:  # 逐个绑定
            self.root.bind(sequence, handler)  # 绑定到根窗口

    def _typing(self):
        """判断焦点是否在文本框里，避免单字母快捷键抢输入。"""
        try:  # 焦点控件可能不存在
            widget = self.root.focus_get()  # 当前焦点
            return isinstance(widget, (tk.Entry, tk.Spinbox, ttk.Combobox))  # 文本类控件
        except Exception:  # 失败
            return False  # 视为不在输入

    def _maybe_toggle_compare(self):
        """反斜杠：非输入状态才切换对比。"""
        if not self._typing():  # 不在输入
            self.toggle_compare()  # 切换

    def _maybe_toggle_pick(self):
        """W：非输入状态才切换吸管。"""
        if not self._typing():  # 不在输入
            self.toggle_pick()  # 切换

    def _maybe_detect_face(self):
        """F：非输入状态才检测人脸。"""
        if not self._typing():  # 不在输入
            self.detect_face()  # 检测

    def _prev_image(self):
        """上一张。"""
        if self._typing():  # 输入状态
            return
        if self.index > 0:  # 有上一张
            self.open_index(self.index - 1)  # 打开

    def _next_image(self):
        """下一张。"""
        if self._typing():  # 输入状态
            return
        if 0 <= self.index < len(self.files) - 1:  # 有下一张
            self.open_index(self.index + 1)  # 打开

    def _report_callback_exception(self, exc, value, tb):
        """界面回调异常：写日志并在状态栏提示，避免程序悄无声息地坏掉。"""
        try:  # 格式化栈可能失败
            write_log("界面回调异常：" + "".join(traceback.format_exception(exc, value, tb)).strip())  # 写日志
        except Exception:  # 忽略
            pass
        self._set_status("操作失败：" + str(value))  # 状态栏提示

    def _on_close(self):
        """关闭窗口：保存几何与设置。"""
        if self._closing:  # 防重复
            return
        self._closing = True  # 标记
        try:  # 保存可能失败
            self.settings.windowWidth = self.root.winfo_width()  # 窗口宽
            self.settings.windowHeight = self.root.winfo_height()  # 窗口高
            self.settings.save()  # 保存
        except Exception as ex:  # 失败
            write_log("关闭保存失败：" + str(ex))  # 日志
        try:  # 销毁可能失败
            self.root.destroy()  # 关闭
        except Exception:  # 忽略
            pass
