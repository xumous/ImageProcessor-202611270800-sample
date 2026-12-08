// -----------------------------------------------------------------------------
// XuPresets.h —— 内置与用户预设
// 作者：徐某
// 徐某说：预设是把一个人的审美折叠成一个小文件；打开它，就像借走他的一次判断。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuParams.h"                                                          // 参数

namespace xu
{
    // 进入命名空间

    // 一条预设。
    struct Preset // 预设
    {
        std::string name; // 名称（UTF-8）
        bool builtin = false; // 是否内置
        Params params; // 参数
    };

    // 预设目录。
    std::wstring presetDirectory(); // 目录
    // 内置预设（8 个）。
    std::vector<Preset> builtinPresets(); // 内置
    // 全部预设（用户同名覆盖内置）。
    std::vector<Preset> allPresets(); // 全部
    // 按名称取。
    bool presetByName(const std::string& name, Params& out); // 查找
    // 保存用户预设。
    bool savePreset(const std::string& name, const Params& params, std::wstring* error = nullptr); // 保存
    // 删除用户预设。
    bool deletePreset(const std::string& name, std::wstring* error = nullptr); // 删除
    // 导出/导入预设文件。
    bool exportPresetFile(const std::string& name, const Params& params, const std::wstring& path,
                          std::wstring* error = nullptr); // 导出
    bool importPresetFile(const std::wstring& path, std::string& name, Params& params,
                          std::wstring* error = nullptr); // 导入
} // namespace xu                                                              // 命名空间结束