// =============================================================================
// XuPresets.cs —— 内置/用户预设
// 作者：徐某
// 说明：预设就是一份完整的 XuParams 快照。内置 8 个随程序发布；用户预设存 JSON，
//       文件名做非法字符替换，内容包含 author=徐某 字段，方便溯源。
// =============================================================================
using System;                                   // 基础
using System.Collections.Generic;               // List
using System.IO;                                // 文件
using System.Text.Json;                         // JSON
using System.Text.Json.Nodes;                   // 节点

namespace XuVision                            // 命名空间
{
    /// <summary>一个预设：名称 + 是否内置 + 参数。</summary>
    public class XuPreset
    {
        /// <summary>预设名。</summary>
        public string Name = "";
        /// <summary>是否内置（内置不可删除）。</summary>
        public bool Builtin = false;
        /// <summary>参数快照。</summary>
        public XuParams Params = new XuParams();
    }

    /// <summary>预设管理：内置、读取、保存、删除、导入导出。</summary>
    public static class XuPresets
    {
        /// <summary>用户预设目录：%APPDATA%\XuMou Studio\XuVisionStudio\presets。</summary>
        public static string PresetDirectory()
        {
            string baseDir = Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData); // AppData
            string dir = Path.Combine(baseDir, "XuMou Studio", "XuVisionStudio", "presets");       // 子目录
            Directory.CreateDirectory(dir);                                                       // 自动创建
            return dir;                                                                           // 返回
        }

        /// <summary>内置 8 个预设，参数与原作 xu_presets.cpp 一致。</summary>
        public static List<XuPreset> BuiltinPresets()
        {
            List<XuPreset> list = new List<XuPreset>(); // 结果
            // 1. 自然通透
            XuParams p1 = new XuParams();
            p1.Exposure = 0.15; p1.Contrast = 12.0; p1.Highlights = -18.0; p1.Shadows = 22.0;
            p1.Saturation = 6.0; p1.Vibrance = 18.0; p1.Clarity = 10.0; p1.SharpenAmount = 35.0;
            p1.DenoiseLuma = 10.0; p1.VignetteEnabled = true; p1.VignetteAmount = 12.0;
            list.Add(new XuPreset { Name = "自然通透", Builtin = true, Params = p1 });
            // 2. 电影青橙
            XuParams p2 = new XuParams();
            p2.Contrast = 18.0; p2.Highlights = -25.0; p2.Shadows = 18.0; p2.Saturation = -8.0;
            p2.ColorBalanceShadow[1] = 4.0; p2.ColorBalanceShadow[2] = 14.0;
            p2.ColorBalanceHigh[0] = 12.0; p2.ColorBalanceHigh[1] = 4.0;
            p2.SplitToneEnabled = true; p2.SplitShadowHue = 200.0; p2.SplitShadowSat = 22.0;
            p2.SplitHighlightHue = 35.0; p2.SplitHighlightSat = 18.0;
            p2.FilmStock = "kodak_portra_400"; p2.FilmStrength = 0.6;
            p2.GrainEnabled = true; p2.GrainAmount = 14.0; p2.VignetteEnabled = true; p2.VignetteAmount = 22.0;
            list.Add(new XuPreset { Name = "电影青橙", Builtin = true, Params = p2 });
            // 3. 黑白经典
            XuParams p3 = new XuParams();
            p3.Saturation = -100.0; p3.Contrast = 26.0; p3.Highlights = -20.0; p3.Shadows = 14.0;
            p3.Clarity = 22.0; p3.FilmStock = "kodak_trix_400"; p3.FilmStrength = 0.85;
            p3.GrainEnabled = true; p3.GrainAmount = 30.0; p3.GrainSize = 1.2;
            p3.VignetteEnabled = true; p3.VignetteAmount = 28.0;
            list.Add(new XuPreset { Name = "黑白经典", Builtin = true, Params = p3 });
            // 4. 暖阳胶片
            XuParams p4 = new XuParams();
            p4.Temperature = 5600.0; p4.Tint = 6.0; p4.Exposure = 0.25; p4.Contrast = 10.0; p4.Saturation = 10.0;
            p4.FilmStock = "kodak_gold_200"; p4.FilmStrength = 0.9;
            p4.HalationEnabled = true; p4.HalationAmount = 26.0;
            p4.GrainEnabled = true; p4.GrainAmount = 20.0;
            p4.GlareEnabled = true; p4.GlareAmount = 12.0;
            list.Add(new XuPreset { Name = "暖阳胶片", Builtin = true, Params = p4 });
            // 5. 冷调风光
            XuParams p5 = new XuParams();
            p5.Temperature = 7200.0; p5.Contrast = 20.0; p5.Highlights = -30.0; p5.Shadows = 26.0;
            p5.Vibrance = 24.0; p5.Clarity = 26.0; p5.Dehaze = 18.0;
            p5.FilmStock = "fujifilm_velvia_50"; p5.FilmStrength = 0.55;
            p5.VignetteEnabled = true; p5.VignetteAmount = 16.0;
            list.Add(new XuPreset { Name = "冷调风光", Builtin = true, Params = p5 });
            // 6. 高对比街拍
            XuParams p6 = new XuParams();
            p6.Contrast = 34.0; p6.Highlights = -35.0; p6.Shadows = 10.0; p6.Blacks = -25.0;
            p6.Clarity = 30.0; p6.Saturation = -5.0; p6.GrainEnabled = true; p6.GrainAmount = 22.0;
            p6.FilmStock = "cinestill_800t"; p6.FilmStrength = 0.4;
            p6.VignetteEnabled = true; p6.VignetteAmount = 30.0;
            list.Add(new XuPreset { Name = "高对比街拍", Builtin = true, Params = p6 });
            // 7. 柔光人像
            XuParams p7 = new XuParams();
            p7.Exposure = 0.2; p7.Highlights = -12.0; p7.Shadows = 16.0; p7.Vibrance = 10.0; p7.Clarity = -8.0;
            p7.DiffusionEnabled = true; p7.DiffusionType = 0; p7.DiffusionStrength = 28.0;
            p7.FilmStock = "kodak_portra_400"; p7.FilmStrength = 0.75; p7.FaceEnhance = true;
            list.Add(new XuPreset { Name = "柔光人像", Builtin = true, Params = p7 });
            // 8. 赛博霓虹
            XuParams p8 = new XuParams();
            p8.Contrast = 22.0; p8.Saturation = 30.0; p8.Vibrance = 20.0;
            p8.ColorBalanceShadow[0] = 10.0; p8.ColorBalanceShadow[2] = 25.0; p8.ColorBalanceHigh[2] = 15.0;
            p8.SplitToneEnabled = true; p8.SplitShadowHue = 280.0; p8.SplitShadowSat = 30.0;
            p8.SplitHighlightHue = 190.0; p8.SplitHighlightSat = 25.0;
            p8.GlareEnabled = true; p8.GlareAmount = 30.0; p8.GrainEnabled = true; p8.GrainAmount = 18.0;
            list.Add(new XuPreset { Name = "赛博霓虹", Builtin = true, Params = p8 });
            return list;                                // 返回
        }

        /// <summary>全部预设：内置 + 用户（同名时用户覆盖内置）。</summary>
        public static List<XuPreset> AllPresets()
        {
            List<XuPreset> list = BuiltinPresets();     // 先放内置
            try
            {
                foreach (string file in Directory.GetFiles(PresetDirectory(), "*.json")) // 用户文件
                {
                    try
                    {
                        JsonNode node = JsonNode.Parse(File.ReadAllText(file)); // 解析
                        if (node is not JsonObject o) continue;                 // 非对象跳过
                        XuPreset preset = new XuPreset();                        // 新预设
                        preset.Name = o["name"]?.GetValue<string>() ?? Path.GetFileNameWithoutExtension(file); // 名称
                        preset.Builtin = false;                                  // 用户预设
                        if (o["params"] is JsonObject po) preset.Params.FromJson(po); // 读参数
                        bool replaced = false;                                   // 是否覆盖
                        for (int i = 0; i < list.Count; i++)
                            if (list[i].Name == preset.Name) { list[i] = preset; replaced = true; break; } // 同名覆盖
                        if (!replaced) list.Add(preset);                         // 追加
                    }
                    catch { /* 坏文件忽略，不影响其它预设 */ }
                }
            }
            catch { /* 目录读失败也不崩 */ }
            return list;                                // 返回
        }

        /// <summary>只取名称列表，供 UI 下拉框。</summary>
        public static List<string> PresetNames()
        {
            List<string> names = new List<string>();    // 结果
            foreach (XuPreset p in AllPresets()) names.Add(p.Name); // 加入
            return names;                               // 返回
        }

        /// <summary>按名称取参数；找不到返回默认参数。</summary>
        public static XuParams ByName(string name, out bool found)
        {
            foreach (XuPreset p in AllPresets())         // 遍历
                if (p.Name == name) { found = true; return p.Params.Clone(); } // 命中
            found = false;                               // 未找到
            return new XuParams();                       // 默认
        }

        // 内部：把名称里的非法字符换成下划线。
        private static string SafeName(string name)
        {
            string safe = name.Trim();                   // 去空格
            foreach (char ch in "\\/:*?\"<>|") safe = safe.Replace(ch, '_'); // 替换
            return safe.Length == 0 ? "preset" : safe;   // 防空
        }

        /// <summary>保存用户预设。</summary>
        public static bool Save(string name, XuParams parameters, out string error)
        {
            error = null;                                // 默认无错
            if (string.IsNullOrWhiteSpace(name)) { error = "预设名称不能为空"; return false; } // 校验
            JsonObject o = new JsonObject();             // 根对象
            o["name"] = name.Trim();                     // 名称
            o["author"] = "徐某";                        // 署名
            o["version"] = 1;                            // 版本
            o["params"] = parameters.ToJson();           // 参数
            try
            {
                string path = Path.Combine(PresetDirectory(), SafeName(name) + ".json"); // 路径
                File.WriteAllText(path, o.ToJsonString(new JsonSerializerOptions { WriteIndented = true })); // 写文件
                return true;                             // 成功
            }
            catch (Exception ex) { error = ex.Message; return false; } // 失败
        }

        /// <summary>删除用户预设（内置不可删）。</summary>
        public static bool Delete(string name, out string error)
        {
            error = null;
            foreach (XuPreset p in BuiltinPresets())     // 检查内置
                if (p.Name == name) { error = "内置预设不可删除"; return false; }
            try
            {
                string path = Path.Combine(PresetDirectory(), SafeName(name) + ".json");
                if (!File.Exists(path)) { error = "找不到该预设"; return false; }
                File.Delete(path);                       // 删除
                return true;
            }
            catch (Exception ex) { error = ex.Message; return false; }
        }

        /// <summary>导出预设到指定路径。</summary>
        public static bool ExportFile(string name, XuParams parameters, string path, out string error)
        {
            error = null;
            try
            {
                JsonObject o = new JsonObject { ["name"] = name, ["author"] = "徐某", ["params"] = parameters.ToJson() };
                File.WriteAllText(path, o.ToJsonString(new JsonSerializerOptions { WriteIndented = true })); // 写
                return true;
            }
            catch (Exception ex) { error = ex.Message; return false; }
        }

        /// <summary>从文件导入预设。</summary>
        public static bool ImportFile(string path, out string name, out XuParams parameters, out string error)
        {
            name = ""; parameters = new XuParams(); error = null;
            try
            {
                JsonNode node = JsonNode.Parse(File.ReadAllText(path)); // 解析
                if (node is not JsonObject o) { error = "预设文件格式不正确"; return false; }
                name = o["name"]?.GetValue<string>() ?? Path.GetFileNameWithoutExtension(path);
                if (o["params"] is JsonObject po) parameters.FromJson(po); // 读参数
                return true;
            }
            catch (Exception ex) { error = ex.Message; return false; }
        }
    }
}
