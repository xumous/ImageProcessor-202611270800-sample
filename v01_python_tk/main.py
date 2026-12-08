# -*- coding: utf-8 -*-
# =============================================================================
# main.py —— 程序入口：GUI / 自检 / LUT 烘焙 / 截图 四种模式
# 作者：徐某
# 说明：带 --self-test 时无界面跑完整管线，方便在没有显示器的机器上验证；
#       带 --lut-test 时生成 33³ .cube；带 --screenshot 时启动界面并截屏（做文档用）；
#       其余情况正常打开主窗口。徐某把四种模式塞进一个入口，只为让发布少一个文件。
# =============================================================================

import os  # 路径
import sys  # 参数与退出码
import traceback  # 异常栈

try:  # 徐某说：Windows 高分屏必须先声明 DPI 感知，否则截图会被缩放
    import ctypes  # 调用系统 API

    ctypes.windll.shcore.SetProcessDpiAwareness(2)  # Per-Monitor V2，与 C# 版一致
except Exception:  # 非 Windows 或老系统
    pass  # 忽略即可

try:  # 线程数设置在导入 numpy 前生效（BLAS 线程上限）
    import json as _json  # 直接读 JSON，不引入 numpy

    _base = os.environ.get("APPDATA") or os.path.join(os.path.expanduser("~"), "AppData", "Roaming")  # AppData
    with open(os.path.join(_base, "XuMou Studio", "XuVisionStudio", "settings.json"), "r", encoding="utf-8") as _f:
        _n = int(_json.load(_f).get("threads", 0) or 0)  # 线程数，0=自动
    if _n > 0:  # 只在用户显式设置时限制
        for _key in ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS", "MKL_NUM_THREADS", "NUMEXPR_NUM_THREADS"):
            os.environ.setdefault(_key, str(_n))  # 写入环境变量
except Exception:  # 首次运行没有设置文件
    pass  # 保持自动

from xu_settings import write_log, log_exception, APP_NAME, APP_VERSION  # 日志与常量
from xu_params import XuParams  # 参数模型
from xu_bitmap import XuBitmap  # 图像容器
from xu_engine import render_pipeline, export_cube_lut, save_tiff16  # 引擎


def _self_test(input_path, output_path, sixteen=False):
    """无界面自检：读取 → 完整管线 → 保存，并打印 SELF_TEST_OK。"""
    src = XuBitmap.from_file(input_path)  # 读取输入
    p = _self_test_params()  # 自检参数（电影青橙 + 完整胶片链）
    rendered, _face = render_pipeline(src, p, False)  # 渲染
    if sixteen:  # 显式要求 16 位
        save_tiff16(rendered, output_path)  # 手写 16 位 TIFF
    else:  # 常规保存
        ext = os.path.splitext(output_path)[1].lstrip(".").lower() or "png"  # 扩展名
        rendered.save(output_path, ext, 95)  # 保存
    print("SELF_TEST_OK %s %dx%d" % (output_path, rendered.width, rendered.height))  # 成功标记
    return 0  # 返回码


def _self_test_params():
    """自检用参数：与 C# 版 Program.cs 完全一致的“电影青橙”。"""
    p = XuParams()  # 默认参数
    p.contrast = 18.0  # 对比
    p.highlights = -25.0  # 高光
    p.shadows = 18.0  # 阴影
    p.saturation = -8.0  # 饱和
    p.filmStock = "kodak_portra_400"  # 胶片
    p.filmStrength = 0.6  # 强度
    p.grainEnabled = True  # 颗粒
    p.grainAmount = 14.0  # 颗粒量
    p.vignetteEnabled = True  # 暗角
    p.vignetteAmount = 22.0  # 暗角量
    p.splitToneEnabled = True  # 分离色调
    p.splitShadowHue = 200.0  # 阴影色相
    p.splitShadowSat = 22.0  # 阴影饱和
    p.splitHighlightHue = 35.0  # 高光色相
    p.splitHighlightSat = 18.0  # 高光饱和
    return p  # 返回


def _lut_test(output_path):
    """LUT 自检：烘焙 33³ .cube 并打印 LUT_TEST_OK。"""
    p = _self_test_params()  # 复用自检参数
    ok, error = export_cube_lut(p, output_path, 33)  # 烘焙
    if ok:  # 成功
        print("LUT_TEST_OK " + output_path)  # 成功标记
        return 0  # 返回码
    print("LUT_TEST_FAIL " + error)  # 失败标记
    return 1  # 返回码


def _make_sample_photo(path):
    """生成一张“像照片”的示例图，供截图与手动测试使用（渐变天空 + 山 + 水面 + 光斑）。"""
    from PIL import Image, ImageDraw, ImageFilter  # 延迟导入
    import math  # 数学
    w, h = 1200, 800  # 尺寸
    img = Image.new("RGB", (w, h))  # 空图
    draw = ImageDraw.Draw(img)  # 画笔
    for y in range(h):  # 逐行渐变
        t = y / h  # 比例
        if t < 0.55:  # 天空
            tt = t / 0.55  # 归一
            r = int(28 + 100 * tt)  # 红
            g = int(52 + 90 * tt)  # 绿
            b = int(92 + 60 * tt)  # 蓝
        else:  # 水面
            tt = (t - 0.55) / 0.45  # 归一
            r = int(120 - 60 * tt)  # 红
            g = int(130 - 60 * tt)  # 绿
            b = int(140 - 50 * tt)  # 蓝
        draw.line([(0, y), (w, y)], fill=(r, g, b))  # 一行
    draw.ellipse([820, 130, 1010, 320], fill=(255, 226, 160))  # 太阳
    draw.polygon([(0, 470), (250, 250), (520, 470)], fill=(34, 44, 58))  # 远山
    draw.polygon([(380, 470), (700, 210), (1010, 470)], fill=(24, 32, 44))  # 主山
    draw.polygon([(820, 470), (1080, 300), (1200, 470)], fill=(30, 40, 52))  # 近山
    draw.rectangle([0, 470, w, 800], fill=None)  # 占位
    glow = img.filter(ImageFilter.GaussianBlur(6))  # 轻微柔化
    img = Image.blend(img, glow, 0.35)  # 混合
    img.save(path, "JPEG", quality=95)  # 保存
    return path  # 返回路径


def _screenshot(output_path, sample_path=None):
    """启动主窗口、打开示例图、等待渲染后截屏，然后退出（文档配图专用）。"""
    import tkinter as tk  # tkinter
    from PIL import ImageGrab  # 截屏
    from xu_main import XuMainWindow  # 主窗口
    from xu_settings import XuSettings  # 设置
    if not sample_path or not os.path.exists(sample_path):  # 没有示例图
        sample_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "_sample_photo.jpg")  # 临时图
        _make_sample_photo(sample_path)  # 生成
    root = tk.Tk()  # 根窗口
    app = XuMainWindow(root, XuSettings(), initial_file=sample_path)  # 主窗口

    def grab():
        """截屏并退出。"""
        root.update_idletasks()  # 刷新布局
        root.lift()  # 置顶
        root.attributes("-topmost", True)  # 最前
        root.update()  # 再刷新
        bbox = (root.winfo_rootx(), root.winfo_rooty(),
                root.winfo_rootx() + root.winfo_width(), root.winfo_rooty() + root.winfo_height())  # 默认区域
        try:  # 尽量用 Win32 窗口矩形，连菜单一起截
            import ctypes  # 系统 API
            hwnd = ctypes.windll.user32.GetParent(root.winfo_id())  # 顶层窗口句柄

            class RECT(ctypes.Structure):
                """Win32 矩形结构。"""
                _fields_ = [("left", ctypes.c_long), ("top", ctypes.c_long),
                            ("right", ctypes.c_long), ("bottom", ctypes.c_long)]  # 四个字段

            rect = RECT()  # 实例
            ctypes.windll.user32.GetWindowRect(hwnd, ctypes.byref(rect))  # 取窗口矩形
            bbox = (rect.left + 8, rect.top, rect.right - 8, rect.bottom - 8)  # 去掉阴影/桌面边缘
        except Exception:  # 失败就用 Tk 客户区
            pass
        try:  # 截屏可能失败
            ImageGrab.grab(bbox=bbox).save(output_path)  # 保存
            print("SCREENSHOT_OK " + output_path)  # 成功标记
        except Exception as ex:  # 失败
            print("SCREENSHOT_FAIL " + str(ex))  # 失败标记
        root.destroy()  # 关闭

    root.after(2600, grab)  # 留足渲染时间再截屏
    root.mainloop()  # 进入事件循环
    return 0  # 返回码


def main(argv):
    """入口分发：解析参数并调用对应模式。"""
    try:  # 全局兜底
        args = list(argv[1:])  # 去掉脚本名
        if len(args) >= 3 and args[0] == "--self-test":  # 自检
            sixteen = "--16bit" in args[3:]  # 是否 16 位
            return _self_test(args[1], args[2], sixteen)  # 执行
        if len(args) >= 2 and args[0] == "--lut-test":  # LUT
            return _lut_test(args[1])  # 执行
        if len(args) >= 2 and args[0] == "--screenshot":  # 截图
            sample = args[2] if len(args) >= 3 else None  # 可选示例图
            return _screenshot(args[1], sample)  # 执行
        import tkinter as tk  # GUI 模式才导入 tkinter
        from xu_main import XuMainWindow  # 主窗口
        from xu_settings import XuSettings  # 设置
        root = tk.Tk()  # 根窗口
        initial = args[0] if args and os.path.exists(args[0]) else None  # 启动文件
        XuMainWindow(root, XuSettings(), initial_file=initial)  # 构建
        root.mainloop()  # 事件循环
        return 0  # 正常退出
    except Exception as exc:  # 任何未处理异常
        log_exception(exc)  # 写日志
        print("SELF_TEST_FAIL " + str(exc))  # 打标记，便于命令行判断
        traceback.print_exc()  # 打印栈
        return 2  # 返回码


if __name__ == "__main__":
    sys.exit(main(sys.argv))  # 运行并传出返回码
