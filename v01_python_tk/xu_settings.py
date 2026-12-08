# -*- coding: utf-8 -*-
# =============================================================================
# xu_settings.py —— 设置持久化、目录约定、崩溃日志
# 作者：徐某
# 说明：设置存 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json；
#       预设存同目录 presets\*.json；日志写 %USERPROFILE%\XuVisionStudio\logs\xu_vision.log。
#       徐某坚持与 C# 版共用同一套路径，这样两个版本可以互相读对方的设置，像老友串门。
# =============================================================================

import datetime  # 日志时间戳
import json  # JSON 读写
import os  # 路径
import sys  # 冻结检测
import tempfile  # 临时目录兜底
import traceback  # 异常栈

APP_NAME = "光影工坊 XuVision Studio"  # 应用名
APP_VERSION = "1.0.0"  # 版本号
APP_FLAVOR = "Python / tkinter 版"  # 版本风味


def appdata_dir():
    """返回设置根目录（%APPDATA%\\XuMou Studio\\XuVisionStudio），不存在就创建。"""
    base = os.environ.get("APPDATA") or os.path.join(os.path.expanduser("~"), "AppData", "Roaming")  # AppData
    path = os.path.join(base, "XuMou Studio", "XuVisionStudio")  # 子目录
    os.makedirs(path, exist_ok=True)  # 自动创建
    return path  # 返回


def preset_dir():
    """返回用户预设目录。"""
    path = os.path.join(appdata_dir(), "presets")  # 预设子目录
    os.makedirs(path, exist_ok=True)  # 自动创建
    return path  # 返回


def log_dir():
    """返回日志目录（%USERPROFILE%\\XuVisionStudio\\logs）。"""
    path = os.path.join(os.path.expanduser("~"), "XuVisionStudio", "logs")  # 日志路径
    try:  # 创建可能失败（权限）
        os.makedirs(path, exist_ok=True)  # 创建
    except Exception:  # 失败退回临时目录
        path = tempfile.gettempdir()  # 临时目录
    return path  # 返回


def write_log(text):
    """追加一行日志，任何异常都不允许影响主程序。"""
    try:  # 写日志本身要兜底
        path = os.path.join(log_dir(), "xu_vision.log")  # 日志文件
        with open(path, "a", encoding="utf-8") as f:  # 追加模式
            f.write("%s  %s\n" % (datetime.datetime.now().strftime("%Y-%m-%dT%H:%M:%S"), text))  # 时间+内容
    except Exception:  # 写失败也不抛
        pass  # 静默


def log_exception(exc):
    """把未处理异常连同栈写进日志。"""
    write_log("未处理异常：" + "".join(traceback.format_exception(type(exc), exc, exc.__traceback__)).strip())  # 完整栈


def is_frozen():
    """判断是否运行在 PyInstaller 单文件里。"""
    return bool(getattr(sys, "frozen", False))  # 冻结标记


def resource_path(relative):
    """定位随程序打包的资源（图标、内置数据）。"""
    base = getattr(sys, "_MEIPASS", os.path.dirname(os.path.abspath(__file__)))  # 单文件解包目录
    return os.path.join(base, relative)  # 拼接


class XuSettings:
    """持久化设置：主题、玻璃透明度、预览长边、线程数、撤销层数、导出目录、窗口几何、最近文件。"""

    def __init__(self):
        """构造：全部字段给默认值。"""
        self.theme = 1  # 主题索引 0..7
        self.glassOpacity = 82  # 玻璃不透明度 30..100
        self.previewEdge = 1400  # 预览长边
        self.threads = 0  # 线程数（0=自动）
        self.undoLevels = 60  # 撤销层数
        self.exportDir = ""  # 默认导出目录
        self.recent = []  # 最近文件
        self.windowWidth = 1360  # 窗口宽
        self.windowHeight = 860  # 窗口高

    @staticmethod
    def file_path():
        """设置文件路径。"""
        return os.path.join(appdata_dir(), "settings.json")  # 固定文件名

    @classmethod
    def load(cls):
        """读取设置；任何失败都返回默认值，绝不让程序起不来。"""
        data = cls()  # 默认设置
        try:  # 读文件可能失败
            path = cls.file_path()  # 路径
            if not os.path.exists(path):  # 不存在
                return data  # 返回默认
            with open(path, "r", encoding="utf-8") as f:  # 打开
                obj = json.load(f)  # 解析
            if not isinstance(obj, dict):  # 非法结构
                return data  # 默认
            data.theme = int(obj.get("theme", data.theme))  # 主题
            data.glassOpacity = int(obj.get("glassOpacity", data.glassOpacity))  # 玻璃
            data.previewEdge = int(obj.get("previewEdge", data.previewEdge))  # 预览
            data.threads = int(obj.get("threads", data.threads))  # 线程
            data.undoLevels = int(obj.get("undoLevels", data.undoLevels))  # 撤销
            data.exportDir = str(obj.get("exportDir", data.exportDir) or "")  # 导出目录
            data.windowWidth = int(obj.get("windowWidth", data.windowWidth))  # 窗口宽
            data.windowHeight = int(obj.get("windowHeight", data.windowHeight))  # 窗口高
            recent = obj.get("recent", [])  # 最近文件
            if isinstance(recent, list):  # 是列表才接受
                data.recent = [str(x) for x in recent if isinstance(x, str)]  # 只保留字符串
        except Exception as ex:  # 解析失败
            write_log("读取设置失败：" + str(ex))  # 记日志
        return data  # 返回

    def save(self):
        """保存设置（失败只记日志，不影响使用）。"""
        try:  # 写文件可能失败
            obj = {"theme": self.theme,  # 主题
                   "glassOpacity": self.glassOpacity,  # 玻璃
                   "previewEdge": self.previewEdge,  # 预览
                   "threads": self.threads,  # 线程
                   "undoLevels": self.undoLevels,  # 撤销
                   "exportDir": self.exportDir or "",  # 导出目录
                   "windowWidth": self.windowWidth,  # 窗口宽
                   "windowHeight": self.windowHeight,  # 窗口高
                   "recent": self.recent[:12]}  # 最近文件
            with open(self.file_path(), "w", encoding="utf-8") as f:  # 写
                json.dump(obj, f, ensure_ascii=False, indent=2)  # 缩进好看
        except Exception as ex:  # 失败
            write_log("保存设置失败：" + str(ex))  # 记日志
