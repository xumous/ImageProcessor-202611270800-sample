# -*- coding: utf-8 -*-
# =============================================================================
# xu_dialogs.py —— 对话框与持久化：关于、设置、导出、批量
# 作者：徐某
# 说明：设置存 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json；
#       导出对话框承载格式/质量/尺寸/16 位/LUT；批量对话框逐张执行并报进度。
#       徐某写对话框时总提醒自己：用户点“取消”时必须什么都不改，这叫体面。
# =============================================================================

import os  # 路径
import queue  # 线程消息队列
import threading  # 批量后台线程
import tkinter as tk  # tkinter
from tkinter import filedialog, messagebox, ttk  # 文件框、消息框、主题控件

from xu_bitmap import XuBitmap  # 图像容器
from xu_engine import render_pipeline, save_tiff16, export_cube_lut, build_export_file_name  # 引擎
from xu_presets import preset_names, by_name  # 预设
from xu_settings import APP_NAME, APP_VERSION, APP_FLAVOR  # 常量


def center(window, parent):
    """把窗口居中到父窗口。"""
    window.update_idletasks()  # 先算好尺寸
    pw = parent.winfo_width() if parent else window.winfo_screenwidth()  # 父宽
    ph = parent.winfo_height() if parent else window.winfo_screenheight()  # 父高
    px = parent.winfo_rootx() if parent else 0  # 父 x
    py = parent.winfo_rooty() if parent else 0  # 父 y
    w = window.winfo_width()  # 自身宽
    h = window.winfo_height()  # 自身高
    window.geometry("+%d+%d" % (px + max(0, (pw - w) // 2), py + max(0, (ph - h) // 2)))  # 居中


class AboutDialog(tk.Toplevel):
    """关于对话框：作者署名、功能概览、免责声明。"""

    def __init__(self, parent, theme):
        """构造。"""
        super().__init__(parent)  # 顶层窗口
        self.title("关于 " + APP_NAME)  # 标题
        self.configure(bg="#1A1E26")  # 深色背景
        self.resizable(False, False)  # 不允许缩放
        self.transient(parent)  # 跟随父窗口
        tk.Label(self, text=APP_NAME, bg="#1A1E26", fg="#FFFFFF",
                 font=("Microsoft YaHei", 20, "bold")).pack(anchor="w", padx=24, pady=(20, 4))  # 标题
        tk.Label(self, text="作者：徐某", bg="#1A1E26", fg=theme.accent,
                 font=("Microsoft YaHei", 12, "bold")).pack(anchor="w", padx=24)  # 署名
        body = ("版本 %s（%s）\n\n" % (APP_VERSION, APP_FLAVOR) +
                "一款参数化、非破坏性专业图像处理器：\n"
                "RAW 预览兜底 · 15 款胶片/7 款相纸 · 曲线 · HSL 八色区\n"
                "光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印\n"
                "批处理 · 预设 · 8 套主题 · 33³ .cube LUT 导出\n\n"
                "零第三方图像库：全部像素算法为手写实现。\n"
                "设置与预设目录：%APPDATA%\\XuMou Studio\\XuVisionStudio\n\n"
                "快捷键：Ctrl+O/S/E/B/Z/Y，\\ 对比，W 吸管，F 人脸，F11 全屏。\n\n"
                "免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。")
        tk.Label(self, text=body, bg="#1A1E26", fg="#C8D0DC", justify="left",
                 font=("Microsoft YaHei", 10)).pack(anchor="w", padx=24, pady=12)  # 正文
        tk.Button(self, text="知道了", command=self.destroy, bg="#3A6092", fg="#FFFFFF",
                  activebackground="#4A70A2", relief="flat", width=12).pack(anchor="e", padx=24, pady=(0, 20))  # 关闭
        self.bind("<Return>", lambda e: self.destroy())  # 回车关闭
        self.geometry("620x500")  # 固定尺寸
        center(self, parent)  # 居中
        self.grab_set()  # 模态


class SettingsDialog(tk.Toplevel):
    """首选项：主题、预览长边、线程数、撤销层数、玻璃不透明度。"""

    def __init__(self, parent, theme, settings):
        """构造。"""
        super().__init__(parent)  # 顶层
        self.title("首选项")  # 标题
        self.configure(bg=theme.bg)  # 背景
        self.resizable(False, False)  # 不缩放
        self.transient(parent)  # 跟随
        self.settings = settings  # 设置对象（确认后写回）
        self.result = False  # 是否确认
        pad = dict(padx=18, pady=6)  # 通用间距
        self._row("主题", pad)  # 主题标签
        from xu_widgets import THEMES  # 延迟导入避免循环
        self.theme_var = tk.StringVar(value=THEMES[settings.theme]["name"])  # 主题变量
        ttk.Combobox(self, textvariable=self.theme_var, values=[t["name"] for t in THEMES],
                     state="readonly", width=28).pack(anchor="w", padx=120, pady=(0, 6))  # 主题下拉
        self.preview_var = tk.IntVar(value=settings.previewEdge)  # 预览长边
        self._spin_row("预览长边", self.preview_var, 320, 6000, pad)  # 控件
        self.threads_var = tk.IntVar(value=settings.threads)  # 线程
        self._spin_row("线程数(0=自动)", self.threads_var, 0, 128, pad)  # 控件
        self.undo_var = tk.IntVar(value=settings.undoLevels)  # 撤销层数
        self._spin_row("撤销层数", self.undo_var, 10, 300, pad)  # 控件
        self.glass_var = tk.IntVar(value=settings.glassOpacity)  # 玻璃
        self._row("玻璃不透明度", pad)  # 标签
        tk.Scale(self, from_=30, to=100, orient="horizontal", variable=self.glass_var,
                 bg=theme.bg, fg=theme.text, highlightthickness=0, length=260).pack(anchor="w", padx=120)  # 滑块
        bar = tk.Frame(self, bg=theme.bg)  # 按钮行
        bar.pack(fill="x", padx=18, pady=18)  # 布局
        tk.Button(bar, text="取消", command=self.destroy, width=10, relief="flat").pack(side="right", padx=6)  # 取消
        tk.Button(bar, text="确定", command=self._ok, width=10, relief="flat",
                  bg=theme.accent, fg="#FFFFFF").pack(side="right")  # 确定
        self.geometry("420x360")  # 尺寸
        center(self, parent)  # 居中
        self.grab_set()  # 模态

    def _row(self, text, pad):
        """加一行标签。"""
        tk.Label(self, text=text, bg=self.cget("bg"), fg="#D8DEE8", anchor="w",
                 font=("Microsoft YaHei", 10)).pack(fill="x", **pad)  # 标签

    def _spin_row(self, label, var, minimum, maximum, pad):
        """加一行标签 + 数字框。"""
        tk.Label(self, text=label, bg=self.cget("bg"), fg="#D8DEE8", anchor="w",
                 font=("Microsoft YaHei", 10)).pack(fill="x", **pad)  # 标签
        tk.Spinbox(self, from_=minimum, to=maximum, textvariable=var, width=10).pack(anchor="w", padx=120,
                                                                                     pady=(0, 4))  # 数字框

    def _ok(self):
        """确认：把值写回设置。"""
        from xu_widgets import THEMES  # 延迟导入
        names = [t["name"] for t in THEMES]  # 主题名
        if self.theme_var.get() in names:  # 有效
            self.settings.theme = names.index(self.theme_var.get())  # 写主题
        self.settings.previewEdge = max(320, int(self.preview_var.get()))  # 预览
        self.settings.threads = max(0, int(self.threads_var.get()))  # 线程
        self.settings.undoLevels = max(10, int(self.undo_var.get()))  # 撤销
        self.settings.glassOpacity = max(30, min(100, int(self.glass_var.get())))  # 玻璃
        self.result = True  # 标记成功
        self.destroy()  # 关闭


class ExportDialog(tk.Toplevel):
    """导出对话框：格式、质量、尺寸、16 位、LUT、文件名模板预览。"""

    def __init__(self, parent, theme, params, source_path, default_dir):
        """构造。"""
        super().__init__(parent)  # 顶层
        self.title("导出")  # 标题
        self.configure(bg=theme.bg)  # 背景
        self.transient(parent)  # 跟随
        self.theme = theme  # 主题
        self.params = params  # 参数快照（只读）
        self.source_path = source_path  # 源文件
        self.default_dir = default_dir  # 默认目录
        self.options = None  # 结果
        suggest = build_export_file_name(params.exportFileNamePattern, source_path or "image.jpg", params, 1)  # 模板名
        if not suggest:  # 防空
            suggest = "image"
        self.path_var = tk.StringVar(value=os.path.join(default_dir or "", suggest + "." + params.exportFormat))  # 路径
        self.format_var = tk.StringVar(
            value=params.exportFormat if params.exportFormat in ("jpg", "png", "bmp", "tif", "ico") else "jpg")  # 格式
        self.quality_var = tk.IntVar(value=params.exportQuality)  # 质量
        self.sixteen_var = tk.BooleanVar(value=False)  # 16 位
        self.resize_var = tk.BooleanVar(value=False)  # 缩放
        self.width_var = tk.IntVar(value=0)  # 宽
        self.height_var = tk.IntVar(value=0)  # 高
        self.keep_var = tk.BooleanVar(value=True)  # 保持比例
        self.lut_var = tk.BooleanVar(value=False)  # 导出 LUT
        self.lut_path_var = tk.StringVar(value=os.path.join(default_dir or "", suggest + ".cube"))  # LUT 路径
        self.pattern_var = tk.StringVar(value=params.exportFileNamePattern)  # 文件名模板
        bg = theme.bg  # 背景色
        tk.Label(self, text="输出文件", bg=bg, fg=theme.text).pack(anchor="w", padx=18, pady=(16, 2))  # 标签
        row1 = tk.Frame(self, bg=bg)  # 行容器
        row1.pack(fill="x", padx=18)  # 布局
        tk.Entry(row1, textvariable=self.path_var, width=52).pack(side="left", fill="x", expand=True)  # 路径
        tk.Button(row1, text="浏览…", command=self._browse, relief="flat").pack(side="left", padx=6)  # 浏览
        row2 = tk.Frame(self, bg=bg)  # 第二行
        row2.pack(fill="x", padx=18, pady=8)  # 布局
        tk.Label(row2, text="格式", bg=bg, fg=theme.text).pack(side="left")  # 格式
        ttk.Combobox(row2, textvariable=self.format_var, values=["jpg", "png", "bmp", "tif", "ico"],
                     state="readonly", width=6).pack(side="left", padx=6)  # 格式下拉
        tk.Label(row2, text="质量", bg=bg, fg=theme.text).pack(side="left", padx=(12, 0))  # 质量
        tk.Spinbox(row2, from_=1, to=100, textvariable=self.quality_var, width=5).pack(side="left", padx=6)  # 质量框
        tk.Checkbutton(row2, text="16 位 TIFF", variable=self.sixteen_var, bg=bg, fg=theme.text,
                       selectcolor=theme.panel, activebackground=bg).pack(side="left", padx=12)  # 16 位
        row3 = tk.Frame(self, bg=bg)  # 第三行
        row3.pack(fill="x", padx=18, pady=4)  # 布局
        tk.Checkbutton(row3, text="输出尺寸", variable=self.resize_var, bg=bg, fg=theme.text,
                       selectcolor=theme.panel, activebackground=bg).pack(side="left")  # 缩放开关
        tk.Label(row3, text="宽", bg=bg, fg=theme.text).pack(side="left", padx=(10, 2))  # 宽标签
        tk.Spinbox(row3, from_=0, to=30000, textvariable=self.width_var, width=7).pack(side="left")  # 宽
        tk.Label(row3, text="高", bg=bg, fg=theme.text).pack(side="left", padx=(8, 2))  # 高标签
        tk.Spinbox(row3, from_=0, to=30000, textvariable=self.height_var, width=7).pack(side="left")  # 高
        tk.Checkbutton(row3, text="保持比例", variable=self.keep_var, bg=bg, fg=theme.text,
                       selectcolor=theme.panel, activebackground=bg).pack(side="left", padx=8)  # 保持比例
        row4 = tk.Frame(self, bg=bg)  # 第四行
        row4.pack(fill="x", padx=18, pady=4)  # 布局
        tk.Checkbutton(row4, text="同时导出 33³ .cube LUT", variable=self.lut_var, bg=bg, fg=theme.text,
                       selectcolor=theme.panel, activebackground=bg).pack(side="left")  # LUT 开关
        tk.Entry(row4, textvariable=self.lut_path_var, width=34).pack(side="left", padx=6, fill="x",
                                                                      expand=True)  # LUT 路径
        row5 = tk.Frame(self, bg=bg)  # 模板行
        row5.pack(fill="x", padx=18, pady=4)  # 布局
        tk.Label(row5, text="文件名模板", bg=bg, fg=theme.text).pack(side="left")  # 标签
        tk.Entry(row5, textvariable=self.pattern_var, width=30).pack(side="left", padx=6, fill="x", expand=True)  # 模板
        tk.Button(row5, text="应用模板", command=self._apply_pattern, relief="flat").pack(side="left")  # 应用按钮
        tk.Label(self, text="水印设置请到左侧“特效”页签底部；导出会沿用当前参数。\n"
                            "文件名模板：%name% %film% %paper% %date% %time% %index%",
                 bg=bg, fg=theme.sub, justify="left").pack(anchor="w", padx=18, pady=8)  # 提示
        bar = tk.Frame(self, bg=bg)  # 按钮行
        bar.pack(fill="x", padx=18, pady=14)  # 布局
        tk.Button(bar, text="取消", command=self.destroy, width=10, relief="flat").pack(side="right", padx=6)  # 取消
        tk.Button(bar, text="导出", command=self._ok, width=10, relief="flat",
                  bg=theme.accent, fg="#FFFFFF").pack(side="right")  # 导出
        self.geometry("620x400")  # 尺寸
        center(self, parent)  # 居中
        self.grab_set()  # 模态

    def _browse(self):
        """浏览保存路径。"""
        path = filedialog.asksaveasfilename(parent=self, defaultextension=".jpg",
                                            filetypes=[("JPEG", "*.jpg"), ("PNG", "*.png"),
                                                       ("BMP", "*.bmp"), ("TIFF", "*.tif"), ("ICO", "*.ico")],
                                            initialdir=self.default_dir or None,
                                            initialfile=os.path.basename(self.path_var.get()))  # 文件框
        if path:  # 选择成功
            self.path_var.set(path)  # 更新
            ext = os.path.splitext(path)[1].lstrip(".").lower()  # 扩展名
            if ext in ("jpg", "png", "bmp", "tif", "ico"):  # 合法格式
                self.format_var.set(ext)  # 同步格式

    def _apply_pattern(self):
        """按模板重算输出文件名（保留目录，扩展名跟随格式）。"""
        name = build_export_file_name(self.pattern_var.get(), self.source_path or "image.jpg", self.params, 1)  # 模板展开
        folder = os.path.dirname(self.path_var.get()) or self.default_dir or ""  # 保留目录
        ext = self.format_var.get() or "jpg"  # 扩展名
        self.path_var.set(os.path.join(folder, (name or "image") + "." + ext))  # 更新路径
        lut_folder = os.path.dirname(self.lut_path_var.get()) or folder  # LUT 目录
        self.lut_path_var.set(os.path.join(lut_folder, (name or "image") + ".cube"))  # 同步 LUT 名

    def _ok(self):
        """确认并收集选项。"""
        path = self.path_var.get().strip()  # 路径
        if not path:  # 空路径
            messagebox.showwarning("导出", "请填写输出文件路径。", parent=self)  # 提示
            return
        self.options = dict(path=path, format=self.format_var.get(),
                            quality=max(1, min(100, int(self.quality_var.get()))),
                            resize=bool(self.resize_var.get()), width=int(self.width_var.get()),
                            height=int(self.height_var.get()), keep_aspect=bool(self.keep_var.get()),
                            sixteen=bool(self.sixteen_var.get()), export_lut=bool(self.lut_var.get()),
                            lut_path=self.lut_path_var.get().strip())  # 选项字典
        self.destroy()  # 关闭


class BatchDialog(tk.Toplevel):
    """批量处理：加入文件/文件夹、套预设、统一输出、逐张进度与日志。"""

    def __init__(self, parent, theme, params, default_dir):
        """构造。"""
        super().__init__(parent)  # 顶层
        self.title("批量处理")  # 标题
        self.configure(bg=theme.bg)  # 背景
        self.geometry("720x540")  # 尺寸
        self.transient(parent)  # 跟随
        self.theme = theme  # 主题
        self.current = params.clone()  # 当前参数快照
        self.default_dir = default_dir  # 默认输出目录
        self.files = []  # 待处理文件
        self.queue = queue.Queue()  # 线程消息队列
        self.running = False  # 是否正在跑
        bg = theme.bg  # 背景
        left = tk.Frame(self, bg=bg)  # 左侧列表区
        left.pack(side="left", fill="both", expand=True, padx=(16, 8), pady=16)  # 布局
        self.listbox = tk.Listbox(left, bg=theme.panel, fg=theme.text, selectbackground=theme.accent,
                                  highlightthickness=0)  # 文件列表
        self.listbox.pack(fill="both", expand=True)  # 铺满
        right = tk.Frame(self, bg=bg)  # 右侧操作区
        right.pack(side="right", fill="y", padx=(8, 16), pady=16)  # 布局
        for text, cmd in [("加入文件…", self._add_files), ("加入文件夹…", self._add_folder),
                          ("清空", self._clear)]:  # 三个按钮
            tk.Button(right, text=text, command=cmd, width=14, relief="flat",
                      bg=theme.panel, fg=theme.text).pack(pady=4)  # 按钮
        tk.Label(right, text="套用预设", bg=bg, fg=theme.text).pack(anchor="w", pady=(16, 2))  # 标签
        self.preset_var = tk.StringVar(value="（使用当前调整）")  # 预设变量
        ttk.Combobox(right, textvariable=self.preset_var, state="readonly", width=22,
                     values=["（使用当前调整）"] + preset_names()).pack(anchor="w")  # 预设下拉
        tk.Label(right, text="输出目录", bg=bg, fg=theme.text).pack(anchor="w", pady=(12, 2))  # 标签
        self.dir_var = tk.StringVar(value=default_dir or "")  # 目录变量
        tk.Entry(right, textvariable=self.dir_var, width=24).pack(anchor="w")  # 目录框
        tk.Button(right, text="…", command=self._choose_dir, width=4, relief="flat").pack(anchor="w", pady=2)  # 选择目录
        tk.Label(right, text="格式 / 质量", bg=bg, fg=theme.text).pack(anchor="w", pady=(12, 2))  # 标签
        fmt_row = tk.Frame(right, bg=bg)  # 格式行
        fmt_row.pack(anchor="w")  # 布局
        self.format_var = tk.StringVar(value=self.current.exportFormat if self.current.exportFormat in (
            "jpg", "png", "bmp", "tif") else "jpg")  # 格式
        ttk.Combobox(fmt_row, textvariable=self.format_var, values=["jpg", "png", "bmp", "tif"],
                     state="readonly", width=6).pack(side="left")  # 格式下拉
        self.quality_var = tk.IntVar(value=self.current.exportQuality)  # 质量
        tk.Spinbox(fmt_row, from_=1, to=100, textvariable=self.quality_var, width=5).pack(side="left", padx=6)  # 质量框
        self.progress = ttk.Progressbar(self, mode="determinate")  # 进度条
        self.progress.pack(side="bottom", fill="x", padx=16, pady=(0, 8))  # 底部
        self.log_label = tk.Label(self, text="共 0 张", bg=bg, fg=theme.accent, anchor="w")  # 日志
        self.log_label.pack(side="bottom", fill="x", padx=16)  # 底部
        bar = tk.Frame(self, bg=bg)  # 按钮行
        bar.pack(side="bottom", fill="x", padx=16, pady=6)  # 底部
        tk.Button(bar, text="关闭", command=self.destroy, width=10, relief="flat").pack(side="right", padx=6)  # 关闭
        self.run_button = tk.Button(bar, text="开始处理", command=self._start, width=12, relief="flat",
                                    bg=theme.accent, fg="#FFFFFF")  # 开始
        self.run_button.pack(side="right")  # 靠右
        self.after(120, self._poll)  # 轮询线程消息
        self.grab_set()  # 模态

    def _add_files(self):
        """加入文件。"""
        paths = filedialog.askopenfilenames(parent=self, title="加入图片",
                                            filetypes=[("图片", "*.jpg *.jpeg *.png *.bmp *.tif *.tiff *.gif *.webp"),
                                                       ("所有文件", "*.*")])  # 多选
        if paths:  # 选择成功
            self.files.extend(paths)  # 追加
            self._refresh()  # 刷新

    def _add_folder(self):
        """加入文件夹内所有图片。"""
        folder = filedialog.askdirectory(parent=self, title="加入文件夹")  # 目录框
        if not folder:  # 取消
            return
        exts = (".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff", ".gif", ".webp")  # 支持的扩展名
        for name in sorted(os.listdir(folder)):  # 遍历
            path = os.path.join(folder, name)  # 完整路径
            if os.path.isfile(path) and name.lower().endswith(exts):  # 是图片
                self.files.append(path)  # 加入
        self._refresh()  # 刷新

    def _clear(self):
        """清空列表。"""
        self.files = []  # 清空
        self._refresh()  # 刷新

    def _choose_dir(self):
        """选择输出目录。"""
        folder = filedialog.askdirectory(parent=self, title="输出目录")  # 目录框
        if folder:  # 选择成功
            self.dir_var.set(folder)  # 更新

    def _refresh(self):
        """刷新列表显示。"""
        self.listbox.delete(0, "end")  # 清空
        for path in self.files:  # 逐项
            self.listbox.insert("end", os.path.basename(path))  # 显示文件名
        self.log_label.configure(text="共 %d 张" % len(self.files))  # 计数

    def _start(self):
        """开始批量处理（后台线程）。"""
        if self.running:  # 已在跑
            return
        if not self.files:  # 没有文件
            messagebox.showinfo("批量", "请先加入文件。", parent=self)  # 提示
            return
        params = self.current.clone()  # 当前参数
        if self.preset_var.get() != "（使用当前调整）":  # 套预设
            preset_params, found = by_name(self.preset_var.get())  # 查预设
            if found:  # 找到
                params = preset_params  # 使用预设
        out_dir = self.dir_var.get().strip() or self.default_dir  # 输出目录
        try:  # 建目录可能失败
            os.makedirs(out_dir, exist_ok=True)  # 确保存在
        except Exception as ex:  # 失败
            messagebox.showerror("批量", "无法创建输出目录：" + str(ex), parent=self)  # 提示
            return
        fmt = self.format_var.get()  # 格式
        quality = max(1, min(100, int(self.quality_var.get())))  # 质量
        files = list(self.files)  # 复制列表
        self.running = True  # 标记运行
        self.run_button.configure(state="disabled")  # 禁用按钮
        self.progress.configure(maximum=len(files), value=0)  # 进度范围

        def worker():
            """后台逐张处理。"""
            for index, path in enumerate(files, start=1):  # 逐张
                try:  # 单张失败不影响后面
                    src = XuBitmap.from_file(path)  # 读取
                    rendered, _ = render_pipeline(src, params, False)  # 渲染
                    name = build_export_file_name(params.exportFileNamePattern, path, params, index)  # 文件名
                    out_path = os.path.join(out_dir, name + "." + fmt)  # 完整路径
                    if fmt in ("tif", "tiff"):  # TIFF
                        save_tiff16(rendered, out_path)  # 16 位
                    else:  # 其它
                        rendered.save(out_path, fmt, quality)  # 保存
                    self.queue.put(("progress", index, len(files), "完成：" + os.path.basename(path)))  # 回报
                except Exception as ex:  # 失败
                    self.queue.put(
                        ("progress", index, len(files), "失败：" + os.path.basename(path) + " — " + str(ex)))  # 回报
            self.queue.put(("done", len(files), len(files), out_dir))  # 完成

        threading.Thread(target=worker, daemon=True).start()  # 启动线程

    def _poll(self):
        """轮询后台消息并更新界面。"""
        try:  # 队列可能为空
            while True:  # 取完为止
                kind, index, total, message = self.queue.get_nowait()  # 取一条
                self.progress.configure(value=index)  # 进度
                self.log_label.configure(text="%d/%d  %s" % (index, total, message))  # 日志
                if kind == "done":  # 完成
                    self.running = False  # 复位
                    self.run_button.configure(state="normal")  # 恢复按钮
                    self.log_label.configure(text="批量完成：%d 张 → %s" % (total, message))  # 完成提示
        except queue.Empty:  # 没有消息
            pass
        try:  # 窗口可能已关闭
            if self.winfo_exists():  # 窗口还在
                self.after(120, self._poll)  # 继续轮询
        except Exception:  # 已销毁
            pass  # 安静退出
