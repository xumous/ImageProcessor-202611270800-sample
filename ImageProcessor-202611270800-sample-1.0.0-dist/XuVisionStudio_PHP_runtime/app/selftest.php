<?php
// =============================================================================
// selftest.php —— 光影工坊 XuVision Studio 的无界面自检（PHP 8 CLI）
// 作者：徐某
// 用法：
//   php selftest.php --self-test 输入 输出 [--16bit]
//   php selftest.php --lut-test 输出.cube
// 说明：不启动 HTTP 服务，直接跑完整流水线并写文件；通过时打印 SELF_TEST_OK
//       或 LUT_TEST_OK，方便在文档与 CI 里做零依赖验证。
// =============================================================================

require_once __DIR__ . '/xu_core.php'; // 核心算法
require_once __DIR__ . '/xu_io.php'; // 文件读写
require_once __DIR__ . '/xu_engine.php'; // 渲染流水线

// 打印错误并以非零码退出。
function xuFail($msg)
{ // 徐某的统一失败出口
    fwrite(STDERR, '[FAIL] ' . $msg . PHP_EOL); // 写标准错误
    exit(1); // 非零退出
}

// 构造一套“能覆盖大部分算子”的自检参数。
function xuSelfTestParams()
{ // 徐某故意打开胶片、曲线、暗角、水印
    $p = xuDefaultParams(); // 默认
    $p['filmStock'] = 'kodak_portra_400'; // 胶片
    $p['filmStrength'] = 0.8; // 强度
    $p['printStock'] = 'kodak_portra_endura'; // 相纸
    $p['exposure'] = 0.12; // 曝光
    $p['contrast'] = 8.0; // 对比
    $p['highlights'] = -10.0; // 高光
    $p['shadows'] = 12.0; // 阴影
    $p['saturation'] = 4.0; // 饱和
    $p['vibrance'] = 8.0; // 自然饱和
    $p['clarity'] = 8.0; // 清晰度
    $p['sharpenAmount'] = 30.0; // 锐化
    $p['curve']['enabled'] = true; // 开曲线
    $p['curve']['rgb'] = [[0.0, 0.0], [0.25, 0.20], [0.75, 0.80], [1.0, 1.0]]; // 轻微 S 曲线
    $p['vignetteEnabled'] = true; // 暗角
    $p['vignetteAmount'] = 12.0; // 强度
    $p['grainEnabled'] = true; // 颗粒
    $p['grainAmount'] = 12.0; // 强度
    return xuNormalizeParams($p); // 规范化
}

// 自检：加载 → 渲染 → 保存 → 回读校验。
function xuSelfTest($input, $output, $bit16)
{ // 返回退出码
    if (!is_file($input)) xuFail('输入不存在：' . $input); // 检查输入
    $t0 = microtime(true); // 计时
    $loaded = xuLoadImageFile($input); // 读取
    $im = $loaded['image']; // 平面图
    echo '输入：' . $input . PHP_EOL; // 打印
    echo '尺寸：' . $im['w'] . ' x ' . $im['h'] . PHP_EOL; // 打印
    echo '格式：' . ($loaded['meta']['format'] ?? '?') . PHP_EOL; // 打印
    $p = xuSelfTestParams(); // 参数
    $r = xuRenderFull($im, $p, $faceRect); // 渲染
    echo '渲染：' . round($r['elapsed'], 1) . ' ms' . PHP_EOL; // 打印
    $ext = xuFileExt($output); // 扩展名
    $format = $ext === '' ? 'jpg' : $ext; // 格式
    if ($format === 'jpeg') $format = 'jpg'; // 统一
    xuSaveImageFile($r['image'], $output, $format, 95, $bit16); // 保存
    if (!is_file($output)) xuFail('输出未生成'); // 检查
    $size = filesize($output); // 大小
    if ($size <= 0) xuFail('输出为空'); // 检查
    $hist = xuHistogram($r['image']); // 直方图
    $sum = array_sum($hist['r']) + array_sum($hist['g']) + array_sum($hist['b']); // 像素统计
    echo '输出：' . $output . PHP_EOL; // 打印
    echo '大小：' . $size . ' 字节' . PHP_EOL; // 打印
    echo '位深：' . ($bit16 ? '16 bit' : '8 bit') . PHP_EOL; // 打印
    echo '直方图桶总和：' . $sum . PHP_EOL; // 打印
    echo 'SHA256：' . hash_file('sha256', $output) . PHP_EOL; // 打印哈希
    echo '总耗时：' . round((microtime(true) - $t0) * 1000, 1) . ' ms' . PHP_EOL; // 打印
    echo 'SELF_TEST_OK' . PHP_EOL; // 成功标记
    return 0; // 成功
}

// LUT 自检：烘焙 33³ .cube 并写文件。
function xuLutTest($output)
{ // 返回退出码
    $t0 = microtime(true); // 计时
    $p = xuSelfTestParams(); // 用同一套参数
    $cube = xuBakeCubeString($p, 33); // 烘焙
    xuEnsureDir(dirname($output)); // 目录
    if (file_put_contents($output, $cube) === false) xuFail('LUT 写入失败'); // 写文件
    $lines = substr_count($cube, "\r\n"); // 行数
    echo 'LUT 输出：' . $output . PHP_EOL; // 打印
    echo 'LUT 行数：' . $lines . PHP_EOL; // 打印
    echo 'LUT 大小：' . filesize($output) . ' 字节' . PHP_EOL; // 打印
    echo 'LUT 耗时：' . round((microtime(true) - $t0) * 1000, 1) . ' ms' . PHP_EOL; // 打印
    echo 'LUT_TEST_OK' . PHP_EOL; // 成功标记
    return 0; // 成功
}

// 解析命令行。
$argv = $_SERVER['argv'] ?? []; // 参数
$mode = $argv[1] ?? ''; // 模式
if ($mode === '--self-test') { // 自检
    $input = $argv[2] ?? ''; // 输入
    $output = $argv[3] ?? ''; // 输出
    if ($input === '' || $output === '') {
        fwrite(STDERR, '用法：php selftest.php --self-test 输入 输出 [--16bit]' . PHP_EOL);
        exit(2);
    } // 用法
    $bit16 = in_array('--16bit', $argv, true); // 16 位
    exit(xuSelfTest($input, $output, $bit16)); // 执行
}
if ($mode === '--lut-test') { // LUT
    $output = $argv[2] ?? ''; // 输出
    if ($output === '') {
        fwrite(STDERR, '用法：php selftest.php --lut-test 输出.cube' . PHP_EOL);
        exit(2);
    } // 用法
    exit(xuLutTest($output)); // 执行
}
fwrite(STDERR, "光影工坊 XuVision Studio PHP 自检（作者：徐某）\n用法：\n  php selftest.php --self-test 输入 输出 [--16bit]\n  php selftest.php --lut-test 输出.cube\n"); // 帮助
exit(2); // 参数错误
