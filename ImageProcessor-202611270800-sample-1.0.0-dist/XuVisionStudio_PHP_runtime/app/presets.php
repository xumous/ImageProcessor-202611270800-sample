<?php
// =============================================================================
// presets.php —— 光影工坊 XuVision Studio 的内置预设与用户预设（PHP 8）
// 作者：徐某
// 说明：内置 8 个预设与原作完全一致，不可删除；用户预设存成 JSON，支持保存/删除/
//       导入/导出、同名覆盖。所有预设都只写参数表，不碰任何像素。
// =============================================================================

// 内置 8 个预设：参数精确值抄自 shared/data/presets.json。
function xuBuiltinPresets()
{ // 返回数组，每项 name + params
    return [ // 徐某按“自然→电影→黑白→暖→冷→街拍→人像→霓虹”排列
        ['name' => '自然通透', 'params' => ['exposure' => 0.15, 'contrast' => 12.0, 'highlights' => -18.0, 'shadows' => 22.0, 'saturation' => 6.0, 'vibrance' => 18.0, 'clarity' => 10.0, 'sharpenAmount' => 35.0, 'denoiseLuma' => 10.0, 'vignetteEnabled' => true, 'vignetteAmount' => 12.0]], // 自然通透
        ['name' => '电影青橙', 'params' => ['contrast' => 18.0, 'highlights' => -25.0, 'shadows' => 18.0, 'saturation' => -8.0, 'colorBalanceShadow' => [0.0, 4.0, 14.0], 'colorBalanceHigh' => [12.0, 4.0, 0.0], 'splitToneEnabled' => true, 'splitShadowHue' => 200.0, 'splitShadowSat' => 22.0, 'splitHighlightHue' => 35.0, 'splitHighlightSat' => 18.0, 'filmStock' => 'kodak_portra_400', 'filmStrength' => 0.6, 'grainEnabled' => true, 'grainAmount' => 14.0, 'vignetteEnabled' => true, 'vignetteAmount' => 22.0]], // 电影青橙
        ['name' => '黑白经典', 'params' => ['saturation' => -100.0, 'contrast' => 26.0, 'highlights' => -20.0, 'shadows' => 14.0, 'clarity' => 22.0, 'filmStock' => 'kodak_trix_400', 'filmStrength' => 0.85, 'grainEnabled' => true, 'grainAmount' => 30.0, 'grainSize' => 1.2, 'vignetteEnabled' => true, 'vignetteAmount' => 28.0]], // 黑白经典
        ['name' => '暖阳胶片', 'params' => ['temperature' => 5600.0, 'tint' => 6.0, 'exposure' => 0.25, 'contrast' => 10.0, 'saturation' => 10.0, 'filmStock' => 'kodak_gold_200', 'filmStrength' => 0.9, 'halationEnabled' => true, 'halationAmount' => 26.0, 'grainEnabled' => true, 'grainAmount' => 20.0, 'glareEnabled' => true, 'glareAmount' => 12.0]], // 暖阳胶片
        ['name' => '冷调风光', 'params' => ['temperature' => 7200.0, 'contrast' => 20.0, 'highlights' => -30.0, 'shadows' => 26.0, 'vibrance' => 24.0, 'clarity' => 26.0, 'dehaze' => 18.0, 'filmStock' => 'fujifilm_velvia_50', 'filmStrength' => 0.55, 'vignetteEnabled' => true, 'vignetteAmount' => 16.0]], // 冷调风光
        ['name' => '高对比街拍', 'params' => ['contrast' => 34.0, 'highlights' => -35.0, 'shadows' => 10.0, 'blacks' => -25.0, 'clarity' => 30.0, 'saturation' => -5.0, 'grainEnabled' => true, 'grainAmount' => 22.0, 'filmStock' => 'cinestill_800t', 'filmStrength' => 0.4, 'vignetteEnabled' => true, 'vignetteAmount' => 30.0]], // 高对比街拍
        ['name' => '柔光人像', 'params' => ['exposure' => 0.2, 'highlights' => -12.0, 'shadows' => 16.0, 'vibrance' => 10.0, 'clarity' => -8.0, 'diffusionEnabled' => true, 'diffusionType' => 0, 'diffusionStrength' => 28.0, 'filmStock' => 'kodak_portra_400', 'filmStrength' => 0.75, 'faceEnhance' => true]], // 柔光人像
        ['name' => '赛博霓虹', 'params' => ['contrast' => 22.0, 'saturation' => 30.0, 'vibrance' => 20.0, 'colorBalanceShadow' => [10.0, 0.0, 25.0], 'colorBalanceHigh' => [0.0, 0.0, 15.0], 'splitToneEnabled' => true, 'splitShadowHue' => 280.0, 'splitShadowSat' => 30.0, 'splitHighlightHue' => 190.0, 'splitHighlightSat' => 25.0, 'glareEnabled' => true, 'glareAmount' => 30.0, 'grainEnabled' => true, 'grainAmount' => 18.0]], // 赛博霓虹
    ];
}

// 用户预设文件路径：只放在本程序自己的 data/presets 下。
function xuPresetFile()
{
    return __DIR__ . '/data/presets/user_presets.json';
} // 徐某不写系统目录

// 读取用户预设；文件不存在或损坏时返回空数组。
function xuLoadUserPresets()
{ // 返回列表
    $file = xuPresetFile(); // 路径
    if (!is_file($file)) return []; // 没有
    $txt = @file_get_contents($file); // 读取
    if ($txt === false) return []; // 失败
    $json = json_decode($txt, true); // 解析
    if (!is_array($json)) return []; // 损坏
    $list = $json['presets'] ?? $json; // 兼容直接数组
    if (!is_array($list)) return []; // 非数组
    $out = []; // 结果
    foreach ($list as $p) { // 遍历
        if (is_array($p) && !empty($p['name']) && isset($p['params']) && is_array($p['params'])) { // 合法
            $out[] = ['name' => (string)$p['name'], 'builtin' => false, 'author' => $p['author'] ?? '徐某', 'created' => $p['created'] ?? '', 'params' => $p['params']]; // 收录
        }
    }
    return $out; // 返回
}

// 写入用户预设列表。
function xuSaveUserPresets(array $list)
{ // 返回是否成功
    $file = xuPresetFile(); // 路径
    xuEnsureDir(dirname($file)); // 确保目录
    $data = ['author' => '徐某', 'presets' => array_values($list)]; // 包装
    $txt = json_encode($data, JSON_UNESCAPED_UNICODE | JSON_PRETTY_PRINT); // 序列化
    return @file_put_contents($file, $txt) !== false; // 写入
}

// 列出全部预设：内置在前，用户在后。
function xuListPresets()
{ // 返回数组
    $out = []; // 结果
    foreach (xuBuiltinPresets() as $p) {
        $out[] = ['name' => $p['name'], 'builtin' => true, 'author' => '徐某', 'params' => $p['params']];
    } // 内置
    foreach (xuLoadUserPresets() as $p) {
        $out[] = $p;
    } // 用户
    return $out; // 返回
}

// 判断名字是否是内置预设。
function xuIsBuiltinPresetName($name)
{ // 内置不可删除/覆盖
    foreach (xuBuiltinPresets() as $p) if ($p['name'] === $name) return true; // 找到
    return false; // 不是
}

// 保存用户预设：同名覆盖；内置名拒绝。
function xuSaveUserPreset($name, $params)
{ // 返回 [ok, message]
    $name = trim((string)$name); // 去空格
    if ($name === '') return [false, '预设名不能为空']; // 检查
    if (xuIsBuiltinPresetName($name)) return [false, '内置预设不可覆盖，请换一个名字']; // 内置保护
    $list = xuLoadUserPresets(); // 读取
    $found = false; // 是否已存在
    foreach ($list as $i => $p) { // 查找同名
        if ($p['name'] === $name) {
            $list[$i]['params'] = $params;
            $list[$i]['created'] = date('c');
            $found = true;
            break;
        } // 覆盖
    }
    if (!$found) $list[] = ['name' => $name, 'builtin' => false, 'author' => '徐某', 'created' => date('c'), 'params' => $params]; // 新增
    return xuSaveUserPresets($list) ? [true, '已保存预设：' . $name] : [false, '写入预设文件失败']; // 返回
}

// 删除用户预设；内置拒绝。
function xuDeleteUserPreset($name)
{ // 返回 [ok, message]
    if (xuIsBuiltinPresetName($name)) return [false, '内置预设不可删除']; // 内置保护
    $list = xuLoadUserPresets(); // 读取
    $new = [];
    $removed = false; // 结果
    foreach ($list as $p) {
        if ($p['name'] === $name) {
            $removed = true;
            continue;
        }
        $new[] = $p;
    } // 过滤
    if (!$removed) return [false, '没有找到该预设']; // 不存在
    return xuSaveUserPresets($new) ? [true, '已删除预设：' . $name] : [false, '写入预设文件失败']; // 返回
}

// 导入预设：接受 {"presets":[...]} 或数组；内置名跳过。
function xuImportPresets($jsonText)
{ // 返回 [ok, message, count]
    $json = is_array($jsonText) ? $jsonText : json_decode((string)$jsonText, true); // 解析
    if (!is_array($json)) return [false, 'JSON 格式不正确', 0]; // 失败
    $incoming = $json['presets'] ?? $json; // 兼容
    if (!is_array($incoming)) return [false, '没有 presets 数组', 0]; // 失败
    $list = xuLoadUserPresets(); // 现有
    $count = 0; // 导入数
    foreach ($incoming as $p) { // 遍历
        if (!is_array($p) || empty($p['name']) || !isset($p['params']) || !is_array($p['params'])) continue; // 跳过坏项
        $name = (string)$p['name']; // 名字
        if (xuIsBuiltinPresetName($name)) continue; // 内置跳过
        $params = $p['params']; // 参数
        $found = false; // 是否覆盖
        foreach ($list as $i => $old) {
            if ($old['name'] === $name) {
                $list[$i]['params'] = $params;
                $found = true;
                break;
            }
        } // 覆盖
        if (!$found) $list[] = ['name' => $name, 'builtin' => false, 'author' => $p['author'] ?? '徐某', 'created' => date('c'), 'params' => $params]; // 新增
        $count++; // 计数
    }
    if ($count === 0) return [false, '没有可导入的预设', 0]; // 空
    return xuSaveUserPresets($list) ? [true, '已导入 ' . $count . ' 个预设', $count] : [false, '写入预设文件失败', 0]; // 返回
}

// 导出全部用户预设为 JSON 文本。
function xuExportPresetsJson()
{ // 返回字符串
    $data = ['author' => '徐某', 'source' => 'XuVision Studio PHP', 'presets' => xuLoadUserPresets()]; // 包装
    return json_encode($data, JSON_UNESCAPED_UNICODE | JSON_PRETTY_PRINT); // 序列化
}

// 深度合并预设参数：数组按键递归，标量直接覆盖。
function xuMergePresetParams(array $base, array $patch)
{ // 预设只覆盖自己声明的字段
    foreach ($patch as $k => $v) { // 遍历
        if (is_array($v) && isset($base[$k]) && is_array($base[$k])) { // 两边都是数组
            if (array_keys($v) === range(0, count($v) - 1) && array_keys($base[$k]) === range(0, count($base[$k]) - 1)) {
                $base[$k] = $v;
            } // 列表整体替换
            else $base[$k] = xuMergePresetParams($base[$k], $v); // 关联数组递归
        } else $base[$k] = $v; // 标量覆盖
    }
    return $base; // 返回
}

// 按名字找预设参数。
function xuFindPresetParams($name)
{ // 找到返回 params，否则 null
    foreach (xuListPresets() as $p) if ($p['name'] === $name) return $p['params']; // 匹配
    return null; // 没找到
}
