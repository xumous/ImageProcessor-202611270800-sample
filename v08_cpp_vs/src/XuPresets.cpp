// -----------------------------------------------------------------------------
// XuPresets.cpp —— 预设实现
// 作者：徐某
// 徐某把八个内置预设叫作“八张底牌”：自然、电影、黑白、暖阳、冷调、街拍、柔光、霓虹。
// 它们写死在代码里，删不掉；用户的预设则躺在自己的文件夹里，随他处置。
// -----------------------------------------------------------------------------
#include "XuPresets.h"                                                        // 自身声明

#include <cstdio>                                                             // snprintf
#include <filesystem>                                                         // 目录遍历

namespace xu
{
    // 进入命名空间

    // 预设目录。
    std::wstring presetDirectory() // 目录
    {
        const std::wstring dir = joinPath(userDataDir(), L"presets"); // 子目录
        ensureDir(dir); // 创建
        return dir; // 返回
    }

    // 内置预设。
    std::vector<Preset> builtinPresets() // 内置
    {
        std::vector<Preset> list; // 结果
        {
            Preset p;
            p.name = "自然通透";
            p.builtin = true; // 名称
            p.params.exposure = 0.15;
            p.params.contrast = 12;
            p.params.highlights = -18; // 影调
            p.params.shadows = 22;
            p.params.saturation = 6;
            p.params.vibrance = 18; // 色彩
            p.params.clarity = 10;
            p.params.sharpenAmount = 35;
            p.params.denoiseLuma = 10; // 细节
            p.params.vignetteEnabled = true;
            p.params.vignetteAmount = 12; // 暗角
            list.push_back(p); // 加入
        }
        {
            Preset p;
            p.name = "电影青橙";
            p.builtin = true; // 电影
            p.params.contrast = 18;
            p.params.highlights = -25;
            p.params.shadows = 18; // 影调
            p.params.saturation = -8; // 降饱和
            p.params.colorBalanceShadow[2] = 14;
            p.params.colorBalanceShadow[1] = 4; // 阴影偏蓝绿
            p.params.colorBalanceHigh[0] = 12;
            p.params.colorBalanceHigh[1] = 4; // 高光偏橙
            p.params.splitToneEnabled = true;
            p.params.splitShadowHue = 200;
            p.params.splitShadowSat = 22; // 分离
            p.params.splitHighlightHue = 35;
            p.params.splitHighlightSat = 18; // 分离
            p.params.filmStock = "kodak_portra_400";
            p.params.filmStrength = 0.6; // 胶片
            p.params.grainEnabled = true;
            p.params.grainAmount = 14; // 颗粒
            p.params.vignetteEnabled = true;
            p.params.vignetteAmount = 22; // 暗角
            list.push_back(p); // 加入
        }
        {
            Preset p;
            p.name = "黑白经典";
            p.builtin = true; // 黑白
            p.params.saturation = -100;
            p.params.contrast = 26; // 去色
            p.params.highlights = -20;
            p.params.shadows = 14;
            p.params.clarity = 22; // 影调
            p.params.filmStock = "kodak_trix_400";
            p.params.filmStrength = 0.85; // Tri-X
            p.params.grainEnabled = true;
            p.params.grainAmount = 30;
            p.params.grainSize = 1.2; // 颗粒
            p.params.vignetteEnabled = true;
            p.params.vignetteAmount = 28; // 暗角
            list.push_back(p); // 加入
        }
        {
            Preset p;
            p.name = "暖阳胶片";
            p.builtin = true; // 暖阳
            p.params.temperature = 5600;
            p.params.tint = 6;
            p.params.exposure = 0.25; // 白平衡
            p.params.contrast = 10;
            p.params.saturation = 10; // 影调
            p.params.filmStock = "kodak_gold_200";
            p.params.filmStrength = 0.9; // Gold
            p.params.halationEnabled = true;
            p.params.halationAmount = 26; // 光晕
            p.params.grainEnabled = true;
            p.params.grainAmount = 20; // 颗粒
            p.params.glareEnabled = true;
            p.params.glareAmount = 12; // 眩光
            list.push_back(p); // 加入
        }
        {
            Preset p;
            p.name = "冷调风光";
            p.builtin = true; // 冷调
            p.params.temperature = 7200;
            p.params.contrast = 20; // 白平衡
            p.params.highlights = -30;
            p.params.shadows = 26; // 影调
            p.params.vibrance = 24;
            p.params.clarity = 26;
            p.params.dehaze = 18; // 细节
            p.params.filmStock = "fujifilm_velvia_50";
            p.params.filmStrength = 0.55; // Velvia
            p.params.vignetteEnabled = true;
            p.params.vignetteAmount = 16; // 暗角
            list.push_back(p); // 加入
        }
        {
            Preset p;
            p.name = "高对比街拍";
            p.builtin = true; // 街拍
            p.params.contrast = 34;
            p.params.highlights = -35;
            p.params.shadows = 10; // 影调
            p.params.blacks = -25;
            p.params.clarity = 30;
            p.params.saturation = -5; // 细节
            p.params.grainEnabled = true;
            p.params.grainAmount = 22; // 颗粒
            p.params.filmStock = "cinestill_800t";
            p.params.filmStrength = 0.4; // Cinestill
            p.params.vignetteEnabled = true;
            p.params.vignetteAmount = 30; // 暗角
            list.push_back(p); // 加入
        }
        {
            Preset p;
            p.name = "柔光人像";
            p.builtin = true; // 柔光
            p.params.exposure = 0.2;
            p.params.highlights = -12;
            p.params.shadows = 16; // 影调
            p.params.vibrance = 10;
            p.params.clarity = -8; // 色彩
            p.params.diffusionEnabled = true;
            p.params.diffusionType = 0;
            p.params.diffusionStrength = 28; // 柔光镜
            p.params.filmStock = "kodak_portra_400";
            p.params.filmStrength = 0.75; // Portra
            p.params.faceEnhance = true; // 人脸增强
            list.push_back(p); // 加入
        }
        {
            Preset p;
            p.name = "赛博霓虹";
            p.builtin = true; // 霓虹
            p.params.contrast = 22;
            p.params.saturation = 30;
            p.params.vibrance = 20; // 影调
            p.params.colorBalanceShadow[0] = 10;
            p.params.colorBalanceShadow[2] = 25; // 阴影
            p.params.colorBalanceHigh[2] = 15; // 高光
            p.params.splitToneEnabled = true;
            p.params.splitShadowHue = 280;
            p.params.splitShadowSat = 30; // 分离
            p.params.splitHighlightHue = 190;
            p.params.splitHighlightSat = 25; // 分离
            p.params.glareEnabled = true;
            p.params.glareAmount = 30; // 辉光
            p.params.grainEnabled = true;
            p.params.grainAmount = 18; // 颗粒
            list.push_back(p); // 加入
        }
        return list; // 返回
    }

    // 内部：清理文件名。
    static std::string safeName(const std::string& name) // 安全名
    {
        std::string out = name; // 复制
        for (char& ch : out) // 遍历
            if (std::string("\\/:*?\"<>|").find(ch) != std::string::npos) ch = '_'; // 替换
        return out; // 返回
    }

    // 全部预设。
    std::vector<Preset> allPresets() // 全部
    {
        std::vector<Preset> list = builtinPresets(); // 内置
        std::error_code ec; // 错误码
        for (const auto& entry : std::filesystem::directory_iterator(presetDirectory(), ec)) // 遍历目录
        {
            if (ec) break; // 目录错误
            if (!entry.is_regular_file()) continue; // 只要文件
            const std::wstring path = entry.path().wstring(); // 路径
            if (extensionOf(path) != L"json") continue; // 只要 JSON
            std::string text; // 文本
            if (!readFileText(path, text)) continue; // 读取
            std::string error; // 错误
            Json root = Json::parse(text, &error); // 解析
            if (!error.empty() || !root.isObject()) continue; // 非法
            Preset p; // 预设
            p.name = root.getString("name", wideToUtf8(baseNameOf(path))); // 名称
            p.builtin = false; // 用户
            p.params.fromJson(root.get("params")); // 参数
            bool replaced = false; // 是否覆盖
            for (Preset& existing : list) // 查找同名
                if (existing.name == p.name)
                {
                    existing = p;
                    replaced = true;
                    break;
                } // 覆盖
            if (!replaced) list.push_back(p); // 追加
        }
        return list; // 返回
    }

    // 按名称取。
    bool presetByName(const std::string& name, Params& out) // 查找
    {
        for (const Preset& p : allPresets()) // 遍历
            if (p.name == name)
            {
                out = p.params;
                return true;
            } // 找到
        return false; // 未找到
    }

    // 保存用户预设。
    bool savePreset(const std::string& name, const Params& params, std::wstring* error) // 保存
    {
        if (name.empty()) // 名称为空
        {
            if (error) *error = L"预设名称不能为空"; // 错误
            return false; // 失败
        }
        Json root = Json::object(); // 根
        root.set("name", Json(name)); // 名称
        root.set("author", Json("徐某")); // 作者
        root.set("version", Json(1)); // 版本
        root.set("params", params.toJson()); // 参数
        const std::wstring path = joinPath(presetDirectory(), utf8ToWide(safeName(name)) + L".json"); // 路径
        if (!writeFileText(path, root.dump(true))) // 写入
        {
            if (error) *error = L"无法写入预设文件"; // 错误
            return false; // 失败
        }
        return true; // 成功
    }

    // 删除用户预设。
    bool deletePreset(const std::string& name, std::wstring* error) // 删除
    {
        for (const Preset& p : builtinPresets()) // 内置
            if (p.name == name) // 同名
            {
                if (error) *error = L"内置预设不可删除"; // 错误
                return false; // 失败
            }
        const std::wstring path = joinPath(presetDirectory(), utf8ToWide(safeName(name)) + L".json"); // 路径
        if (!fileExists(path)) // 不存在
        {
            if (error) *error = L"找不到该预设"; // 错误
            return false; // 失败
        }
        return DeleteFileW(path.c_str()) != FALSE; // 删除
    }

    // 导出预设。
    bool exportPresetFile(const std::string& name, const Params& params, const std::wstring& path,
                          std::wstring* error) // 导出
    {
        Json root = Json::object(); // 根
        root.set("name", Json(name)); // 名称
        root.set("author", Json("徐某")); // 作者
        root.set("params", params.toJson()); // 参数
        if (!writeFileText(path, root.dump(true))) // 写
        {
            if (error) *error = L"无法写入预设文件"; // 错误
            return false; // 失败
        }
        return true; // 成功
    }

    // 导入预设。
    bool importPresetFile(const std::wstring& path, std::string& name, Params& params, std::wstring* error) // 导入
    {
        std::string text; // 文本
        if (!readFileText(path, text)) // 读取
        {
            if (error) *error = L"无法读取预设文件"; // 错误
            return false; // 失败
        }
        std::string parseError; // 解析错误
        Json root = Json::parse(text, &parseError); // 解析
        if (!parseError.empty() || !root.isObject()) // 非法
        {
            if (error) *error = L"预设文件格式不正确"; // 错误
            return false; // 失败
        }
        name = root.getString("name", wideToUtf8(baseNameOf(path))); // 名称
        params = Params(); // 先重置
        params.fromJson(root.get("params")); // 参数
        return true; // 成功
    }
} // namespace xu                                                              // 命名空间结束