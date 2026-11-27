package xuvision; // 徐某把预设管理也收进 xuvision，像把常用配方钉在暗房墙上

import java.io.File;                 // 文件
import java.nio.charset.StandardCharsets; // UTF-8
import java.nio.file.Files;          // 读写
import java.nio.file.Path;           // 路径
import java.nio.file.Paths;          // 构造路径
import java.util.ArrayList;          // 列表
import java.util.LinkedHashMap;      // 有序 JSON 对象
import java.util.List;               // 列表接口
import java.util.Map;                // JSON 对象接口

/**
 * XuPresets —— 内置/用户预设（作者：徐某）。
 * 预设就是一份完整的 XuParams 快照。内置 8 个随程序发布；用户预设存 JSON，
 * 文件名做非法字符替换，内容包含 author=徐某 字段，方便日后溯源。
 */
public final class XuPresets { // 纯静态工具

    /**
     * 私有构造。
     */
    private XuPresets() {
    }

    /**
     * 用户预设目录：Android 上固定在应用私有的 files/presets，徐某把它当成随身的暗房抽屉。
     */
    public static Path presetDirectory() { // 预设目录
        Path dir = XuEnv.presetsDir().toPath(); // 直接取应用私有目录
        try { // 徐某用 try 包住创建
            Files.createDirectories(dir); // 自动创建
        } catch (Exception ex) { // 建不了
            XuLog.warn("无法创建预设目录：" + dir + "，" + ex.getMessage()); // 记日志
        } // 异常结束
        return dir; // 返回
    }

    /**
     * 内置 8 个预设，参数与原作 xu_presets.cpp 一致。
     */
    public static List<Preset> builtinPresets() { // 内置预设
        List<Preset> list = new ArrayList<>(); // 结果
        // 1. 自然通透
        XuParams p1 = new XuParams(); // 新参数
        p1.exposure = 0.15;
        p1.contrast = 12.0;
        p1.highlights = -18.0;
        p1.shadows = 22.0; // 影调
        p1.saturation = 6.0;
        p1.vibrance = 18.0;
        p1.clarity = 10.0;
        p1.sharpenAmount = 35.0; // 颜色与锐化
        p1.denoiseLuma = 10.0;
        p1.vignetteEnabled = true;
        p1.vignetteAmount = 12.0; // 降噪与暗角
        list.add(makePreset("自然通透", p1)); // 加入
        // 2. 电影青橙
        XuParams p2 = new XuParams(); // 新参数
        p2.contrast = 18.0;
        p2.highlights = -25.0;
        p2.shadows = 18.0;
        p2.saturation = -8.0; // 影调
        p2.colorBalanceShadow[1] = 4.0;
        p2.colorBalanceShadow[2] = 14.0; // 阴影偏移
        p2.colorBalanceHigh[0] = 12.0;
        p2.colorBalanceHigh[1] = 4.0; // 高光偏移
        p2.splitToneEnabled = true;
        p2.splitShadowHue = 200.0;
        p2.splitShadowSat = 22.0; // 分离阴影
        p2.splitHighlightHue = 35.0;
        p2.splitHighlightSat = 18.0; // 分离高光
        p2.filmStock = "kodak_portra_400";
        p2.filmStrength = 0.6; // 胶片
        p2.grainEnabled = true;
        p2.grainAmount = 14.0;
        p2.vignetteEnabled = true;
        p2.vignetteAmount = 22.0; // 颗粒与暗角
        list.add(makePreset("电影青橙", p2)); // 加入
        // 3. 黑白经典
        XuParams p3 = new XuParams(); // 新参数
        p3.saturation = -100.0;
        p3.contrast = 26.0;
        p3.highlights = -20.0;
        p3.shadows = 14.0; // 影调
        p3.clarity = 22.0;
        p3.filmStock = "kodak_trix_400";
        p3.filmStrength = 0.85; // 胶片
        p3.grainEnabled = true;
        p3.grainAmount = 30.0;
        p3.grainSize = 1.2; // 颗粒
        p3.vignetteEnabled = true;
        p3.vignetteAmount = 28.0; // 暗角
        list.add(makePreset("黑白经典", p3)); // 加入
        // 4. 暖阳胶片
        XuParams p4 = new XuParams(); // 新参数
        p4.temperature = 5600.0;
        p4.tint = 6.0;
        p4.exposure = 0.25;
        p4.contrast = 10.0;
        p4.saturation = 10.0; // 影调
        p4.filmStock = "kodak_gold_200";
        p4.filmStrength = 0.9; // 胶片
        p4.halationEnabled = true;
        p4.halationAmount = 26.0; // 光晕
        p4.grainEnabled = true;
        p4.grainAmount = 20.0; // 颗粒
        p4.glareEnabled = true;
        p4.glareAmount = 12.0; // 眩光
        list.add(makePreset("暖阳胶片", p4)); // 加入
        // 5. 冷调风光
        XuParams p5 = new XuParams(); // 新参数
        p5.temperature = 7200.0;
        p5.contrast = 20.0;
        p5.highlights = -30.0;
        p5.shadows = 26.0; // 影调
        p5.vibrance = 24.0;
        p5.clarity = 26.0;
        p5.dehaze = 18.0; // 颜色
        p5.filmStock = "fujifilm_velvia_50";
        p5.filmStrength = 0.55; // 胶片
        p5.vignetteEnabled = true;
        p5.vignetteAmount = 16.0; // 暗角
        list.add(makePreset("冷调风光", p5)); // 加入
        // 6. 高对比街拍
        XuParams p6 = new XuParams(); // 新参数
        p6.contrast = 34.0;
        p6.highlights = -35.0;
        p6.shadows = 10.0;
        p6.blacks = -25.0; // 影调
        p6.clarity = 30.0;
        p6.saturation = -5.0;
        p6.grainEnabled = true;
        p6.grainAmount = 22.0; // 细节
        p6.filmStock = "cinestill_800t";
        p6.filmStrength = 0.4; // 胶片
        p6.vignetteEnabled = true;
        p6.vignetteAmount = 30.0; // 暗角
        list.add(makePreset("高对比街拍", p6)); // 加入
        // 7. 柔光人像
        XuParams p7 = new XuParams(); // 新参数
        p7.exposure = 0.2;
        p7.highlights = -12.0;
        p7.shadows = 16.0;
        p7.vibrance = 10.0;
        p7.clarity = -8.0; // 影调
        p7.diffusionEnabled = true;
        p7.diffusionType = 0;
        p7.diffusionStrength = 28.0; // 柔光镜
        p7.filmStock = "kodak_portra_400";
        p7.filmStrength = 0.75;
        p7.faceEnhance = true; // 胶片与人脸增强
        list.add(makePreset("柔光人像", p7)); // 加入
        // 8. 赛博霓虹
        XuParams p8 = new XuParams(); // 新参数
        p8.contrast = 22.0;
        p8.saturation = 30.0;
        p8.vibrance = 20.0; // 影调
        p8.colorBalanceShadow[0] = 10.0;
        p8.colorBalanceShadow[2] = 25.0;
        p8.colorBalanceHigh[2] = 15.0; // 平衡
        p8.splitToneEnabled = true;
        p8.splitShadowHue = 280.0;
        p8.splitShadowSat = 30.0; // 分离
        p8.splitHighlightHue = 190.0;
        p8.splitHighlightSat = 25.0; // 分离
        p8.glareEnabled = true;
        p8.glareAmount = 30.0;
        p8.grainEnabled = true;
        p8.grainAmount = 18.0; // 眩光与颗粒
        list.add(makePreset("赛博霓虹", p8)); // 加入
        return list; // 返回
    }

    /**
     * 内部：造一个内置预设。
     */
    private static Preset makePreset(String name, XuParams params) { // 预设工厂
        Preset preset = new Preset(); // 新预设
        preset.name = name;           // 名称
        preset.builtin = true;        // 内置
        preset.params = params;       // 参数
        return preset;                // 返回
    }

    /**
     * 全部预设：内置 + 用户（同名时用户覆盖内置）。
     */
    public static List<Preset> allPresets() { // 全部预设
        List<Preset> list = builtinPresets(); // 先放内置
        File[] files = presetDirectory().toFile().listFiles((dir, name) -> name.toLowerCase().endsWith(".json")); // 用户文件
        if (files != null) { // 目录可读
            for (File file : files) { // 逐个文件
                try {
                    Object node = XuJson.parse(new String(Files.readAllBytes(file.toPath()), StandardCharsets.UTF_8)); // 解析
                    if (!(node instanceof Map)) { // 非对象
                        continue; // 跳过
                    }
                    @SuppressWarnings("unchecked") // 徐某确认过形状
                    Map<String, Object> o = (Map<String, Object>) node; // 转型
                    Preset preset = new Preset(); // 新预设
                    Object nameObj = o.get("name"); // 名称
                    preset.name = nameObj instanceof String ? (String) nameObj : stripExtension(file.getName()); // 名称兜底
                    preset.builtin = false; // 用户预设
                    Object paramsObj = o.get("params"); // 参数
                    if (paramsObj instanceof Map) { // 是对象
                        @SuppressWarnings("unchecked") // 转型
                        Map<String, Object> po = (Map<String, Object>) paramsObj; // 参数对象
                        preset.params.fromJson(po); // 读参数
                    }
                    boolean replaced = false; // 是否覆盖
                    for (int i = 0; i < list.size(); i++) { // 查同名
                        if (list.get(i).name.equals(preset.name)) { // 同名
                            list.set(i, preset); // 覆盖
                            replaced = true; // 标记
                            break; // 结束
                        }
                    }
                    if (!replaced) { // 没覆盖
                        list.add(preset); // 追加
                    }
                } catch (Exception ex) {
                    XuLog.warn("忽略损坏的预设文件：" + file.getName() + "，" + ex.getMessage()); // 坏文件不影响别人
                }
            }
        }
        return list; // 返回
    }

    /**
     * 只取名称列表，供 UI 下拉框。
     */
    public static List<String> presetNames() { // 名称列表
        List<String> names = new ArrayList<>(); // 结果
        for (Preset p : allPresets()) { // 遍历
            names.add(p.name); // 加入
        }
        return names; // 返回
    }

    /**
     * 按名称取参数；找不到返回 null（found[0] 回传是否找到）。
     */
    public static XuParams byName(String name, boolean[] found) { // 查预设
        for (Preset p : allPresets()) { // 遍历
            if (p.name.equals(name)) { // 命中
                found[0] = true; // 标记
                return p.params.clone(); // 返回深拷贝
            }
        }
        found[0] = false; // 未找到
        return new XuParams(); // 默认参数
    }

    /**
     * 内部：把名称里的非法字符换成下划线。
     */
    private static String safeName(String name) { // 安全文件名
        String safe = name.trim(); // 去空格
        for (char ch : "\\/:*?\"<>|".toCharArray()) { // 非法字符
            safe = safe.replace(ch, '_'); // 替换
        }
        return safe.isEmpty() ? "preset" : safe; // 防空
    }

    /**
     * 内部：去掉扩展名。
     */
    private static String stripExtension(String fileName) { // 去扩展名
        int dot = fileName.lastIndexOf('.'); // 点位置
        return dot > 0 ? fileName.substring(0, dot) : fileName; // 返回
    }

    /**
     * 保存用户预设。
     */
    public static boolean save(String name, XuParams parameters, String[] error) { // 保存预设
        error[0] = null; // 默认无错
        if (name == null || name.trim().isEmpty()) { // 名称空
            error[0] = "预设名称不能为空"; // 错误
            return false; // 失败
        }
        Map<String, Object> o = new LinkedHashMap<>(); // 根对象
        o.put("name", name.trim()); // 名称
        o.put("author", "徐某"); // 署名
        o.put("version", 1); // 版本
        o.put("params", parameters.toJson()); // 参数
        try {
            Path path = presetDirectory().resolve(safeName(name) + ".json"); // 路径
            Files.write(path, XuJson.write(o, true).getBytes(StandardCharsets.UTF_8)); // 写文件
            return true; // 成功
        } catch (Exception ex) {
            error[0] = ex.getMessage(); // 错误
            return false; // 失败
        }
    }

    /**
     * 删除用户预设（内置不可删）。
     */
    public static boolean delete(String name, String[] error) { // 删除预设
        error[0] = null; // 默认无错
        for (Preset p : builtinPresets()) { // 检查内置
            if (p.name.equals(name)) { // 是内置
                error[0] = "内置预设不可删除"; // 错误
                return false; // 失败
            }
        }
        try {
            Path path = presetDirectory().resolve(safeName(name) + ".json"); // 路径
            if (!Files.exists(path)) { // 不存在
                error[0] = "找不到该预设"; // 错误
                return false; // 失败
            }
            Files.delete(path); // 删除
            return true; // 成功
        } catch (Exception ex) {
            error[0] = ex.getMessage(); // 错误
            return false; // 失败
        }
    }

    /**
     * 导出预设到指定路径。
     */
    public static boolean exportFile(String name, XuParams parameters, String path, String[] error) { // 导出预设
        error[0] = null; // 默认无错
        try {
            Map<String, Object> o = new LinkedHashMap<>(); // 根对象
            o.put("name", name); // 名称
            o.put("author", "徐某"); // 署名
            o.put("params", parameters.toJson()); // 参数
            Files.write(Paths.get(path), XuJson.write(o, true).getBytes(StandardCharsets.UTF_8)); // 写
            return true; // 成功
        } catch (Exception ex) {
            error[0] = ex.getMessage(); // 错误
            return false; // 失败
        }
    }

    /**
     * 从文件导入预设；name[0] 与 params[0] 回传结果。
     */
    public static boolean importFile(String path, String[] name, XuParams[] params, String[] error) { // 导入预设
        name[0] = ""; // 默认名
        params[0] = new XuParams(); // 默认参数
        error[0] = null; // 默认无错
        try {
            Object node = XuJson.parse(new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8)); // 解析
            if (!(node instanceof Map)) { // 非对象
                error[0] = "预设文件格式不正确"; // 错误
                return false; // 失败
            }
            @SuppressWarnings("unchecked") // 相型
            Map<String, Object> o = (Map<String, Object>) node; // 转型
            Object nameObj = o.get("name"); // 名称
            name[0] = nameObj instanceof String ? (String) nameObj : stripExtension(Paths.get(path).getFileName().toString()); // 名称兜底
            Object paramsObj = o.get("params"); // 参数
            if (paramsObj instanceof Map) { // 是对象
                @SuppressWarnings("unchecked") // 转型
                Map<String, Object> po = (Map<String, Object>) paramsObj; // 参数对象
                params[0].fromJson(po); // 读参数
            }
            return true; // 成功
        } catch (Exception ex) {
            error[0] = ex.getMessage(); // 错误
            return false; // 失败
        }
    }

    /**
     * 把预设序列化成文本，供 Android 的 SAF 直接写到用户选的位置。
     */
    public static String exportJson(String name, XuParams parameters) { // 导出文本
        Map<String, Object> o = new LinkedHashMap<>(); // 根对象
        o.put("name", name == null ? "预设" : name); // 名称
        o.put("author", "徐某"); // 徐某的署名，走到哪都带着
        o.put("version", 1); // 版本
        o.put("params", parameters.toJson()); // 参数快照
        return XuJson.write(o, true); // 返回格式化 JSON
    } // 导出文本结束

    /**
     * 从文本导入预设，name[0]/params[0] 回传结果，error[0] 回传错误。
     */
    public static boolean importJson(String text, String fallbackName, String[] name, XuParams[] params, String[] error) { // 导入文本
        name[0] = fallbackName == null ? "导入的预设" : fallbackName; // 默认名
        params[0] = new XuParams(); // 默认参数
        error[0] = null; // 默认无错
        try { // 徐某用 try 包住解析
            Object node = XuJson.parse(text); // 解析 JSON
            if (!(node instanceof Map)) { // 非对象
                error[0] = "预设文件格式不正确"; // 错误
                return false; // 失败
            } // 判断结束
            @SuppressWarnings("unchecked") // 徐某确认过形状
            Map<String, Object> o = (Map<String, Object>) node; // 转型
            Object nameObj = o.get("name"); // 名称
            if (nameObj instanceof String) { // 有名称
                name[0] = (String) nameObj; // 采用文件里的名称
            } // 名称结束
            Object paramsObj = o.get("params"); // 参数
            if (paramsObj instanceof Map) { // 是对象
                @SuppressWarnings("unchecked") // 转型
                Map<String, Object> po = (Map<String, Object>) paramsObj; // 参数对象
                params[0].fromJson(po); // 读参数
            } // 参数结束
            return true; // 成功
        } catch (Exception ex) { // 解析失败
            error[0] = ex.getMessage(); // 错误
            return false; // 失败
        } // 异常结束
    } // 导入文本结束

    /**
     * 一个预设：名称 + 是否内置 + 参数。
     */
    public static class Preset { // 预设包
        /**
         * 预设名。
         */
        public String name = "";
        /**
         * 是否内置（内置不可删除）。
         */
        public boolean builtin = false;
        /**
         * 参数快照。
         */
        public XuParams params = new XuParams();
    }
}
