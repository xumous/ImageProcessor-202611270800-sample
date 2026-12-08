# -*- coding: utf-8 -*-
# =============================================================================
# xu_presets.py —— 内置/用户预设（Python / tkinter 版）
# 作者：徐某
# 说明：预设就是一份完整的 XuParams 快照。内置 8 个随程序发布；用户预设存 JSON，
#       文件名做非法字符替换，内容包含 author=徐某 字段，方便溯源。
#       徐某说：预设是摄影师的手写便条，丢了比丢照片还让人心里空。
# =============================================================================

import json  # JSON 读写
import os  # 路径

from xu_params import XuParams  # 参数模型
from xu_settings import preset_dir, write_log  # 目录与日志

# 内置 8 个预设：参数与 shared/data/presets.json 完全一致，徐某逐项核对。
BUILTIN_PRESETS = [
    ("自然通透", {  # 1. 清新自然
        "exposure": 0.15, "contrast": 12.0, "highlights": -18.0, "shadows": 22.0,  # 影调
        "saturation": 6.0, "vibrance": 18.0, "clarity": 10.0, "sharpenAmount": 35.0,  # 颜色与细节
        "denoiseLuma": 10.0, "vignetteEnabled": True, "vignetteAmount": 12.0,  # 降噪与暗角
    }),
    ("电影青橙", {  # 2. 青橙电影色
        "contrast": 18.0, "highlights": -25.0, "shadows": 18.0, "saturation": -8.0,  # 影调
        "colorBalanceShadow": [0.0, 4.0, 14.0], "colorBalanceHigh": [12.0, 4.0, 0.0],  # 三色调平衡
        "splitToneEnabled": True, "splitShadowHue": 200.0, "splitShadowSat": 22.0,  # 分离色调阴影
        "splitHighlightHue": 35.0, "splitHighlightSat": 18.0,  # 分离色调高光
        "filmStock": "kodak_portra_400", "filmStrength": 0.6,  # 胶片
        "grainEnabled": True, "grainAmount": 14.0, "vignetteEnabled": True,  # 颗粒
        "vignetteAmount": 22.0,  # 暗角
    }),
    ("黑白经典", {  # 3. 经典黑白
        "saturation": -100.0, "contrast": 26.0, "highlights": -20.0, "shadows": 14.0,  # 影调
        "clarity": 22.0, "filmStock": "kodak_trix_400", "filmStrength": 0.85,  # 胶片
        "grainEnabled": True, "grainAmount": 30.0, "grainSize": 1.2,  # 颗粒
        "vignetteEnabled": True, "vignetteAmount": 28.0,  # 暗角
    }),
    ("暖阳胶片", {  # 4. 暖阳
        "temperature": 5600.0, "tint": 6.0, "exposure": 0.25, "contrast": 10.0,  # 白平衡与影调
        "saturation": 10.0, "filmStock": "kodak_gold_200", "filmStrength": 0.9,  # 胶片
        "halationEnabled": True, "halationAmount": 26.0,  # 光晕
        "grainEnabled": True, "grainAmount": 20.0,  # 颗粒
        "glareEnabled": True, "glareAmount": 12.0,  # 眩光
    }),
    ("冷调风光", {  # 5. 冷调风光
        "temperature": 7200.0, "contrast": 20.0, "highlights": -30.0, "shadows": 26.0,  # 白平衡与影调
        "vibrance": 24.0, "clarity": 26.0, "dehaze": 18.0,  # 颜色与去雾
        "filmStock": "fujifilm_velvia_50", "filmStrength": 0.55,  # 胶片
        "vignetteEnabled": True, "vignetteAmount": 16.0,  # 暗角
    }),
    ("高对比街拍", {  # 6. 街拍
        "contrast": 34.0, "highlights": -35.0, "shadows": 10.0, "blacks": -25.0,  # 影调
        "clarity": 30.0, "saturation": -5.0, "grainEnabled": True,  # 清晰度与颗粒
        "grainAmount": 22.0, "filmStock": "cinestill_800t", "filmStrength": 0.4,  # 胶片
        "vignetteEnabled": True, "vignetteAmount": 30.0,  # 暗角
    }),
    ("柔光人像", {  # 7. 柔光人像
        "exposure": 0.2, "highlights": -12.0, "shadows": 16.0, "vibrance": 10.0,  # 影调
        "clarity": -8.0, "diffusionEnabled": True, "diffusionType": 0,  # 柔光镜
        "diffusionStrength": 28.0, "filmStock": "kodak_portra_400",  # 柔光强度与胶片
        "filmStrength": 0.75, "faceEnhance": True,  # 人脸增强
    }),
    ("赛博霓虹", {  # 8. 霓虹
        "contrast": 22.0, "saturation": 30.0, "vibrance": 20.0,  # 影调
        "colorBalanceShadow": [10.0, 0.0, 25.0], "colorBalanceHigh": [0.0, 0.0, 15.0],  # 三色调
        "splitToneEnabled": True, "splitShadowHue": 280.0, "splitShadowSat": 30.0,  # 分离色调阴影
        "splitHighlightHue": 190.0, "splitHighlightSat": 25.0,  # 分离色调高光
        "glareEnabled": True, "glareAmount": 30.0, "grainEnabled": True,  # 眩光与颗粒
        "grainAmount": 18.0,  # 颗粒强度
    }),
]


class XuPreset:
    """一个预设：名称 + 是否内置 + 参数。"""

    def __init__(self, name, builtin, params):
        """构造。"""
        self.name = name  # 名称
        self.builtin = bool(builtin)  # 是否内置
        self.params = params  # 参数快照

    def clone(self):
        """深拷贝预设。"""
        return XuPreset(self.name, self.builtin, self.params.clone())  # 参数也复制


def builtin_presets():
    """返回内置 8 个预设（每次都新建，避免被界面改坏）。"""
    result = []  # 结果
    for name, raw in BUILTIN_PRESETS:  # 遍历
        p = XuParams()  # 默认参数
        p.from_json(raw)  # 应用预设字段（缺的保持默认）
        result.append(XuPreset(name, True, p))  # 加入
    return result  # 返回


def _safe_name(name):
    """把名称里的非法字符换成下划线。"""
    safe = (name or "").strip()  # 去空格
    for ch in '\\/:*?"<>|':  # 逐个非法字符
        safe = safe.replace(ch, "_")  # 替换
    return safe or "preset"  # 防空


def all_presets():
    """全部预设：内置 + 用户（同名时用户覆盖内置）。"""
    result = builtin_presets()  # 先放内置
    try:  # 读用户目录可能失败
        for filename in sorted(os.listdir(preset_dir())):  # 遍历文件
            if not filename.lower().endswith(".json"):  # 只认 JSON
                continue
            try:  # 单个坏文件不影响其它
                with open(os.path.join(preset_dir(), filename), "r", encoding="utf-8") as f:  # 打开
                    obj = json.load(f)  # 解析
                if not isinstance(obj, dict):  # 非对象
                    continue
                name = str(obj.get("name") or os.path.splitext(filename)[0])  # 名称
                params = XuParams()  # 默认参数
                if isinstance(obj.get("params"), dict):  # 有参数字典
                    params.from_json(obj["params"])  # 读取
                replaced = False  # 是否已覆盖
                for i, item in enumerate(result):  # 查找同名
                    if item.name == name:  # 命中
                        result[i] = XuPreset(name, False, params)  # 用户覆盖
                        replaced = True  # 标记
                        break
                if not replaced:  # 没有同名
                    result.append(XuPreset(name, False, params))  # 追加
            except Exception as ex:  # 坏文件
                write_log("读取预设失败 %s：%s" % (filename, ex))  # 记日志
    except Exception as ex:  # 目录读失败
        write_log("读取预设目录失败：" + str(ex))  # 记日志
    return result  # 返回


def preset_names():
    """只取名称列表，供 UI 下拉框与列表。"""
    return [p.name for p in all_presets()]  # 保持顺序


def by_name(name):
    """按名称取参数；找不到返回 (默认参数, False)。"""
    for p in all_presets():  # 遍历
        if p.name == name:  # 命中
            return p.params.clone(), True  # 返回副本
    return XuParams(), False  # 未找到


def save(name, params):
    """保存用户预设，返回 (成功, 错误)。"""
    if not (name or "").strip():  # 名称不能空
        return False, "预设名称不能为空"
    obj = {"name": name.strip(),  # 名称
           "author": "徐某",  # 署名
           "version": 1,  # 版本
           "params": params.to_json()}  # 参数
    try:  # 写入可能失败
        path = os.path.join(preset_dir(), _safe_name(name) + ".json")  # 路径
        with open(path, "w", encoding="utf-8") as f:  # 打开
            json.dump(obj, f, ensure_ascii=False, indent=2)  # 写 JSON
        return True, ""  # 成功
    except Exception as ex:  # 失败
        return False, str(ex)  # 返回错误


def delete(name):
    """删除用户预设（内置不可删），返回 (成功, 错误)。"""
    for p in builtin_presets():  # 检查内置
        if p.name == name:  # 命中
            return False, "内置预设不可删除"
    path = os.path.join(preset_dir(), _safe_name(name) + ".json")  # 路径
    if not os.path.exists(path):  # 不存在
        return False, "找不到该预设"
    try:  # 删除可能失败
        os.remove(path)  # 删除
        return True, ""  # 成功
    except Exception as ex:  # 失败
        return False, str(ex)  # 返回错误


def export_file(name, params, path):
    """导出预设到指定路径，返回 (成功, 错误)。"""
    try:  # 写入可能失败
        obj = {"name": name, "author": "徐某", "params": params.to_json()}  # 结构
        with open(path, "w", encoding="utf-8") as f:  # 打开
            json.dump(obj, f, ensure_ascii=False, indent=2)  # 写
        return True, ""  # 成功
    except Exception as ex:  # 失败
        return False, str(ex)  # 返回错误


def import_file(path):
    """从文件导入预设，返回 (名称, 参数, 错误)。"""
    try:  # 读取可能失败
        with open(path, "r", encoding="utf-8") as f:  # 打开
            obj = json.load(f)  # 解析
        if not isinstance(obj, dict):  # 非对象
            return "", XuParams(), "预设文件格式不正确"
        name = str(obj.get("name") or os.path.splitext(os.path.basename(path))[0])  # 名称
        params = XuParams()  # 默认参数
        if isinstance(obj.get("params"), dict):  # 参数字典
            params.from_json(obj["params"])  # 读取
        return name, params, ""  # 成功
    except Exception as ex:  # 失败
        return "", XuParams(), str(ex)  # 返回错误
