<?php
// =============================================================================
// xu_core.php —— 光影工坊 XuVision Studio 的核心算法库（PHP 8 + GD）
// 作者：徐某
// 说明：这里不依赖 OpenCV/ImageMagick，所有像素算法都是徐某手写的逐像素循环；
//       图像在内存里用“三条平面字符串（R/G/B）”表示，既省内存又方便用 strtr 套 LUT。
//       参数表、曲线、胶片、明暗、颜色、细节、特效、视觉工具、几何、水印、色彩空间、
//       直方图全部集中在本文件，供 api.php 与 selftest.php 共用。
// 徐某按原作 C#/Go/Node 版逐条对照，字段名与 shared/data 的资料库保持一致。
// =============================================================================

// ------------------------------ 基础数学 ------------------------------------

// 数值钳制：把 $v 限制在 [$lo, $hi] 内；徐某写的第一行算法，后面到处要用。
function xuClamp($v, $lo, $hi)
{
    return $v < $lo ? $lo : ($v > $hi ? $hi : $v);
} // 两个三目运算即可

// 整数钳制：先按浮点钳制再取整；用于所有写回字节的地方。
function xuClampInt($v, $lo, $hi)
{
    return (int)round(xuClamp($v, $lo, $hi));
} // round 避免截断偏差

// 线性插值：t=0 返回 a，t=1 返回 b；曲线与混合全靠它。
function xuLerp($a, $b, $t)
{
    return $a + ($b - $a) * $t;
} // 标准一次插值

// 平滑阶梯：在 [e0,e1] 内把 0 平滑过渡到 1；遮罩/暗角/分离色调都用。
function xuSmoothStep($e0, $e1, $x)
{ // 徐某称之为“最温和的开关”
    $t = xuClamp(($x - $e0) / ($e1 - $e0), 0, 1); // 先归一化再钳制，避免除以 0 以外的抖动
    return $t * $t * (3 - 2 * $t); // 三次 Hermite 平滑
}

// 0..1 浮点转 0..255 字节；所有“算完写回”的收尾工作。
function xuUnitToByte($v)
{
    return xuClampInt(xuClamp($v, 0, 1) * 255, 0, 255);
} // 先钳制再放大

// sRGB 解码到线性光：曝光与胶片必须在物理线性空间里做。
function xuSrgbToLinear($v)
{
    return $v <= 0.04045 ? $v / 12.92 : pow(($v + 0.055) / 1.055, 2.4);
} // 分段公式

// 线性光编码回 sRGB：与上一行互为逆运算。
function xuLinearToSrgb($v)
{
    return $v <= 0.0031308 ? $v * 12.92 : 1.055 * pow($v, 1 / 2.4) - 0.055;
} // 分段公式

// Rec.709 亮度（0..255 输入）：人眼对绿最敏感，所以权重 0.7152。
function xuLuma709($r, $g, $b)
{
    return 0.2126 * $r + 0.7152 * $g + 0.0722 * $b;
} // 整数输入也能直接算

// Rec.709 亮度（0..1 输入）：公式相同，只是量纲不同。
function xuLumaF($r, $g, $b)
{
    return 0.2126 * $r + 0.7152 * $g + 0.0722 * $b;
} // 供浮点管线使用

// 色温转近似 RGB（Tanner Helland 经典近似）；返回三个 0..1 分量。
function xuKelvinToRgb($kelvin)
{ // 徐某从老相机白平衡脚本里抄来的可靠近似
    $k = xuClamp($kelvin, 1000, 40000) / 100; // 缩到“百 K”，公式的历史单位
    if ($k <= 66) { // 低温段：红满、绿蓝随对数变化
        $r = 255; // 红通道封顶
        $g = 99.4708025861 * log($k) - 161.1195681661; // 绿通道
        $b = $k <= 19 ? 0 : 138.5177312231 * log($k - 10) - 305.0447927307; // 蓝通道
    } else { // 高温段：蓝满、红绿随幂函数衰减
        $r = 329.698727446 * pow($k - 60, -0.1332047592); // 红通道
        $g = 288.1221695283 * pow($k - 60, -0.0755148492); // 绿通道
        $b = 255; // 蓝通道封顶
    }
    return [xuClamp($r, 0, 255) / 255, xuClamp($g, 0, 255) / 255, xuClamp($b, 0, 255) / 255]; // 归一化返回
}

// RGB(0..1) 转 HSV：h 在 0..360，s/v 在 0..1。
function xuRgbToHsv($r, $g, $b)
{ // 颜色调整、HSL 八色区、伪彩色都要用
    $maxV = max($r, $g, $b); // 最大通道
    $minV = min($r, $g, $b); // 最小通道
    $delta = $maxV - $minV; // 色差
    $s = $maxV <= 1e-9 ? 0 : $delta / $maxV; // 饱和度
    $h = 0; // 色相初值
    if ($delta > 1e-9) { // 非灰才计算色相
        if ($maxV == $r) $h = 60 * fmod(($g - $b) / $delta, 6); // 红区
        elseif ($maxV == $g) $h = 60 * (($b - $r) / $delta + 2); // 绿区
        else $h = 60 * (($r - $g) / $delta + 4); // 蓝区
        if ($h < 0) $h += 360; // 负角度修正
    }
    return [$h, $s, $maxV]; // 返回色相/饱和/明度
}

// HSV 转 RGB(0..1)：与 xuRgbToHsv 互逆。
function xuHsvToRgb($h, $s, $v)
{ // 手写标准六段公式
    $h = fmod(fmod($h, 360) + 360, 360); // 归一化到 0..360
    $c = $v * $s; // 色度
    $x = $c * (1 - abs(fmod($h / 60, 2) - 1)); // 中间分量
    $m = $v - $c; // 提亮偏移
    if ($h < 60) {
        $r = $c;
        $g = $x;
        $b = 0;
    } // 红→黄
    elseif ($h < 120) {
        $r = $x;
        $g = $c;
        $b = 0;
    } // 黄→绿
    elseif ($h < 180) {
        $r = 0;
        $g = $c;
        $b = $x;
    } // 绿→青
    elseif ($h < 240) {
        $r = 0;
        $g = $x;
        $b = $c;
    } // 青→蓝
    elseif ($h < 300) {
        $r = $x;
        $g = 0;
        $b = $c;
    } // 蓝→洋红
    else {
        $r = $c;
        $g = 0;
        $b = $x;
    } // 洋红→红
    return [$r + $m, $g + $m, $b + $m]; // 加偏移后返回
}

// 确定性哈希噪声：胶片颗粒用，同一坐标永远得到同一值，导出可复现。
function xuNoiseHash($x, $y, $seed)
{ // 徐某用 32 位整数混淆，不调用随机数
    $v = ($x * 374761393 + $y * 668265263 + $seed * 2246822519) & 0xFFFFFFFF; // 混合坐标
    $v = (($v ^ ($v >> 13)) * 1274126177) & 0xFFFFFFFF; // 第一次混淆
    $v = ($v ^ ($v >> 16)) & 0xFFFFFFFF; // 第二次混淆
    return (($v & 0xFFFF) / 32767.5) - 1; // 映射到 -1..1
}

// ------------------------------ 参数表 --------------------------------------

// 线性曲线：两个端点，永远安全。
function xuCurveLinear()
{
    return [[0.0, 0.0], [1.0, 1.0]];
} // 徐某的默认曲线

// 默认参数表：字段名与 C#/Go/Node 版完全一致，前端直接 JSON 往返。
function xuDefaultParams()
{ // 一百多个字段，一个都不能少
    return [ // 返回完整关联数组
        'quarterTurns' => 0, 'straighten' => 0.0, 'flipH' => false, 'flipV' => false, // 几何
        'cropEnabled' => false, 'cropX' => 0.0, 'cropY' => 0.0, 'cropW' => 1.0, 'cropH' => 1.0, // 裁剪
        'resizeEnabled' => false, 'resizeWidth' => 0, 'resizeHeight' => 0, // 输出尺寸
        'resizeKeepAspect' => true, 'colorSpace' => 'sRGB', // 比例与色彩空间
        'temperature' => 6500.0, 'tint' => 0.0, 'wbEnabled' => true, // 白平衡
        'wbShiftR' => 0.0, 'wbShiftG' => 0.0, 'wbShiftB' => 0.0, // RGB 微调
        'exposure' => 0.0, 'contrast' => 0.0, 'highlights' => 0.0, 'shadows' => 0.0, // 明暗
        'whites' => 0.0, 'blacks' => 0.0, 'brightness' => 0.0, 'gamma' => 1.0, // 明暗
        'blackPoint' => 0.0, 'whitePoint' => 1.0, // 输入黑白场
        'curve' => ['enabled' => false, 'rgb' => xuCurveLinear(), 'red' => xuCurveLinear(), // 主曲线
            'green' => xuCurveLinear(), 'blue' => xuCurveLinear()], // 三条通道曲线
        'saturation' => 0.0, 'vibrance' => 0.0, 'hueShift' => 0.0, // 颜色
        'colorBalanceShadow' => [0.0, 0.0, 0.0], 'colorBalanceMid' => [0.0, 0.0, 0.0], // 三色调平衡
        'colorBalanceHigh' => [0.0, 0.0, 0.0], // 高光平衡
        'splitToneEnabled' => false, 'splitShadowHue' => 220.0, 'splitShadowSat' => 0.0, // 分离色调
        'splitHighlightHue' => 45.0, 'splitHighlightSat' => 0.0, 'splitBalance' => 0.0, // 分离色调
        'hsl' => array_fill(0, 8, [0.0, 0.0, 0.0]), // 八色区 [h,s,l]
        'clarity' => 0.0, 'dehaze' => 0.0, 'texture' => 0.0, // 细节
        'sharpenAmount' => 0.0, 'sharpenRadius' => 1.0, 'sharpenThreshold' => 0.0, // 锐化
        'denoiseLuma' => 0.0, 'denoiseChroma' => 0.0, // 降噪
        'filmStock' => 'none', 'filmStrength' => 1.0, 'filmExposure' => 0.0, // 胶片
        'autoExposure' => false, 'printStock' => 'none', 'printExposure' => 0.0, // 相纸
        'printY' => 0.0, 'printM' => 0.0, 'preflash' => 0.0, 'edrEnabled' => false, // 滤镜/预闪/EDR
        'grainEnabled' => false, 'grainAmount' => 25.0, 'grainSize' => 1.0, // 颗粒
        'grainRoughness' => 50.0, 'grainColor' => 0.0, // 颗粒
        'halationEnabled' => false, 'halationAmount' => 40.0, 'halationScale' => 1.0, 'halationProtect' => 4.0, // 光晕
        'glareEnabled' => false, 'glareAmount' => 20.0, 'glareThreshold' => 70.0, // 眩光
        'diffusionEnabled' => false, 'diffusionType' => 0, 'diffusionStrength' => 35.0, // 柔光镜
        'contrastMaskEnabled' => false, 'contrastMaskHighlights' => 0.0, 'contrastMaskShadows' => 0.0, // 对比遮罩
        'sceneLatitudeEnabled' => false, 'sceneHighRoom' => 0.0, 'sceneShadowRoom' => 0.0, // 宽容度
        'sceneRolloff' => 2.0, 'lensBlur' => 0.0, // 过渡/镜头柔化
        'vignetteEnabled' => false, 'vignetteAmount' => 0.0, 'vignetteMidpoint' => 50.0, // 暗角
        'vignetteFeather' => 60.0, // 暗角羽化
        'effectType' => 0, 'effectAmount' => 50.0, 'effectRadius' => 8.0, 'effectAngle' => 0.0, // 特效
        'posterizeLevels' => 8, 'thresholdValue' => 128, 'thresholdAdaptive' => false, // 特效
        'sobelOverlay' => false, 'pixelSize' => 12.0, 'softGlowThreshold' => 60.0, // 特效
        'duotoneShadow' => '#182654', 'duotoneHighlight' => '#F4C678', // 双色调颜色
        'cvEnabled' => false, 'cvUseGray' => true, // 视觉工具
        'grayWeightR' => 1, 'grayWeightG' => 1, 'grayWeightB' => 1, // 灰度权重
        'meanRadius' => 0, 'cvGamma' => 1.0, 'cvToneFunction' => 0, 'cvToneParam' => 50, // 视觉工具
        'faceDetectEnabled' => false, 'faceEnhance' => false, // 人脸
        'wmEnabled' => false, 'wmText' => '', 'wmFontFamily' => 'Microsoft YaHei', // 水印
        'wmSize' => 4.0, 'wmColor' => '#D2FFFFFF', 'wmOpacity' => 70.0, // 水印
        'wmPosition' => 8, 'wmRotation' => 0.0, 'wmMargin' => 3.0, // 水印
        'wmTile' => false, 'wmImagePath' => '', 'wmImageScale' => 15.0, // 图片水印
        'exportQuality' => 95, 'exportFormat' => 'jpg', 'export16bit' => false, // 导出
        'exportKeepMetadata' => true, 'exportFileNamePattern' => '%name%_%film%', // 导出
    ];
}

// 数值字段的合法范围：前端可以乱传，后端必须兜住。
function xuParamRanges()
{ // 只列需要钳制的数值字段
    return [ // 字段 => [最小, 最大]
        'quarterTurns' => [0, 3], 'straighten' => [-45, 45], 'cropX' => [0, 0.999], // 几何
        'cropY' => [0, 0.999], 'cropW' => [0.001, 1], 'cropH' => [0.001, 1], // 裁剪
        'resizeWidth' => [0, 60000], 'resizeHeight' => [0, 60000], // 尺寸
        'temperature' => [2000, 12000], 'tint' => [-100, 100], // 白平衡
        'wbShiftR' => [-100, 100], 'wbShiftG' => [-100, 100], 'wbShiftB' => [-100, 100], // 微调
        'exposure' => [-5, 5], 'contrast' => [-100, 100], 'highlights' => [-100, 100], // 明暗
        'shadows' => [-100, 100], 'whites' => [-100, 100], 'blacks' => [-100, 100], // 明暗
        'brightness' => [-100, 100], 'gamma' => [0.1, 3.0], 'blackPoint' => [0, 0.5], // 明暗
        'whitePoint' => [0.5, 1.0], // 白场
        'saturation' => [-100, 100], 'vibrance' => [-100, 100], 'hueShift' => [-180, 180], // 颜色
        'splitShadowHue' => [0, 360], 'splitShadowSat' => [0, 100], // 分离色调
        'splitHighlightHue' => [0, 360], 'splitHighlightSat' => [0, 100], // 分离色调
        'splitBalance' => [-100, 100], // 分离平衡
        'clarity' => [-100, 100], 'dehaze' => [-100, 100], 'texture' => [-100, 100], // 细节
        'sharpenAmount' => [0, 200], 'sharpenRadius' => [0.3, 10], 'sharpenThreshold' => [0, 100], // 锐化
        'denoiseLuma' => [0, 100], 'denoiseChroma' => [0, 100], // 降噪
        'filmStrength' => [0, 1], 'filmExposure' => [-3, 3], 'printExposure' => [-3, 3], // 胶片
        'printY' => [-100, 100], 'printM' => [-100, 100], 'preflash' => [0, 100], // 滤镜
        'grainAmount' => [0, 100], 'grainSize' => [0.5, 4], 'grainRoughness' => [0, 100], 'grainColor' => [0, 100], // 颗粒
        'halationAmount' => [0, 100], 'halationScale' => [0.2, 4], 'halationProtect' => [0, 10], // 光晕
        'glareAmount' => [0, 100], 'glareThreshold' => [0, 100], // 眩光
        'diffusionType' => [0, 2], 'diffusionStrength' => [0, 100], // 柔光镜
        'contrastMaskHighlights' => [-100, 100], 'contrastMaskShadows' => [-100, 100], // 对比遮罩
        'sceneHighRoom' => [0, 10], 'sceneShadowRoom' => [0, 10], 'sceneRolloff' => [1, 8], // 宽容度
        'lensBlur' => [0, 100], // 镜头柔化
        'vignetteAmount' => [-100, 100], 'vignetteMidpoint' => [0, 100], 'vignetteFeather' => [0, 100], // 暗角
        'effectType' => [0, 13], 'effectAmount' => [0, 100], 'effectRadius' => [0, 100], 'effectAngle' => [-180, 180], // 特效
        'posterizeLevels' => [2, 32], 'thresholdValue' => [0, 255], 'pixelSize' => [2, 256], // 特效
        'softGlowThreshold' => [0, 100], // 柔光
        'meanRadius' => [0, 50], 'cvGamma' => [0.1, 3.0], 'cvToneFunction' => [0, 4], 'cvToneParam' => [0, 100], // 视觉
        'grayWeightR' => [-10, 10], 'grayWeightG' => [-10, 10], 'grayWeightB' => [-10, 10], // 灰度权重
        'wmSize' => [0.5, 30], 'wmOpacity' => [0, 100], 'wmPosition' => [0, 9], // 水印
        'wmRotation' => [-180, 180], 'wmMargin' => [0, 40], 'wmImageScale' => [1, 100], // 水印
        'exportQuality' => [1, 100], // 导出
    ];
}

// 把任意来源的 JSON 参数合并、钳制、补默认值；前端少传字段也不会崩。
function xuNormalizeParams($raw)
{ // 徐某把它当作后端的“安检口”
    $d = xuDefaultParams(); // 默认表
    if (!is_array($raw)) return $d; // 不是数组直接返回默认
    $ranges = xuParamRanges(); // 范围表
    foreach ($d as $k => $def) { // 遍历默认字段
        if (!array_key_exists($k, $raw)) continue; // 没传就保留默认
        $v = $raw[$k]; // 取用户值
        if (is_bool($def)) {
            $d[$k] = (bool)$v;
            continue;
        } // 布尔字段
        if (is_int($def)) {
            $d[$k] = (int)$v;
        } // 整数字段
        elseif (is_float($def)) {
            $d[$k] = (float)$v;
        } // 浮点字段
        elseif (is_string($def)) {
            $d[$k] = (string)$v;
        } // 字符串字段
        if (isset($ranges[$k])) {
            $d[$k] = xuClamp($d[$k], $ranges[$k][0], $ranges[$k][1]);
        } // 数值钳制
    }
    // 曲线单独处理：允许前端只传 rgb/red/green/blue 中的一部分。
    $curve = isset($raw['curve']) && is_array($raw['curve']) ? $raw['curve'] : []; // 取曲线
    $d['curve']['enabled'] = !empty($curve['enabled']); // 开关
    foreach (['rgb', 'red', 'green', 'blue'] as $ch) { // 四条曲线
        if (isset($curve[$ch]) && is_array($curve[$ch])) { // 有传才覆盖
            $pts = []; // 新点集
            foreach ($curve[$ch] as $pt) { // 遍历点
                if (is_array($pt) && count($pt) >= 2) $pts[] = [(float)$pt[0], (float)$pt[1]]; // [x,y]
                elseif (is_array($pt) && isset($pt['x'], $pt['y'])) $pts[] = [(float)$pt['x'], (float)$pt['y']]; // 对象写法
            }
            $d['curve'][$ch] = xuNormalizeCurve($pts); // 规范化
        }
    }
    // 三色调平衡：保证三项数字。
    foreach (['colorBalanceShadow', 'colorBalanceMid', 'colorBalanceHigh'] as $k) { // 三组
        if (isset($raw[$k]) && is_array($raw[$k])) { // 有传
            $t = array_values($raw[$k]); // 重排
            $d[$k] = [xuClamp((float)($t[0] ?? 0), -100, 100), xuClamp((float)($t[1] ?? 0), -100, 100), xuClamp((float)($t[2] ?? 0), -100, 100)]; // 三项钳制
        }
    }
    // 八色区 HSL：允许 [[h,s,l],...] 或 [{h,s,l},...]。
    if (isset($raw['hsl']) && is_array($raw['hsl'])) { // 有传
        $hsl = []; // 结果
        for ($i = 0; $i < 8; $i++) { // 固定八区
            $b = $raw['hsl'][$i] ?? [0, 0, 0]; // 取第 i 区
            if (is_array($b) && isset($b['h'])) $b = [$b['h'], $b['s'] ?? 0, $b['l'] ?? 0]; // 对象写法
            $hsl[] = [xuClamp((float)($b[0] ?? 0), -100, 100), xuClamp((float)($b[1] ?? 0), -100, 100), xuClamp((float)($b[2] ?? 0), -100, 100)]; // 钳制
        }
        $d['hsl'] = $hsl; // 覆盖
    }
    return $d; // 返回安全参数
}

// ------------------------------ 平面图像 ------------------------------------

// 新建一张平面图像：R/G/B 各一条字符串，每像素一字节。
function xuNewImage($w, $h)
{ // 徐某选平面结构，是为了 LUT 能用 strtr 一把刷完
    $n = $w * $h; // 像素数
    return ['w' => $w, 'h' => $h, 'r' => str_repeat("\0", $n), 'g' => str_repeat("\0", $n), 'b' => str_repeat("\0", $n)]; // 三条平面
}

// 深拷贝一张平面图像：PHP 的字符串赋值是写时复制，但显式复制更安全。
function xuImageCopy($im)
{
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $im['r'], 'g' => $im['g'], 'b' => $im['b']];
} // 直接返回

// 从三组 0..255 数组构建图像（数组下标从 0 开始）。
function xuImageFromArrays($w, $h, array $r, array $g, array $b)
{ // 供滤镜类函数使用
    return ['w' => $w, 'h' => $h, 'r' => xuBytesFromArray($r), 'g' => xuBytesFromArray($g), 'b' => xuBytesFromArray($b)]; // 打包
}

// 把整数数组打包成二进制字符串；分块 pack，避免参数个数上限。
function xuBytesFromArray(array $a)
{ // 徐某测过 8192 一块最稳
    $n = count($a); // 元素数
    $s = ''; // 结果
    for ($i = 0; $i < $n; $i += 8192) { // 分块
        $s .= pack('C*', ...array_slice($a, $i, 8192)); // 打包一块
    }
    return $s; // 返回
}

// 生成字节 LUT 的 strtr 映射表：键值都是单字节字符。
function xuLutMap(array $lut)
{ // strtr 在 C 层执行，比 PHP 循环快一个数量级
    $m = []; // 映射
    for ($i = 0; $i < 256; $i++) {
        $m[chr($i)] = chr(xuClampInt($lut[$i], 0, 255));
    } // 逐项
    return $m; // 返回
}

// 三通道各自套一张 LUT（曲线/黑白场）。
function xuApplyLutChannels($im, array $lr, array $lg, array $lb)
{ // 返回新图
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => strtr($im['r'], xuLutMap($lr)), // 红通道
        'g' => strtr($im['g'], xuLutMap($lg)), 'b' => strtr($im['b'], xuLutMap($lb))]; // 绿蓝
}

// 三通道共用一张 LUT（曝光/亮度对比/伽马）。
function xuApplyLutAll($im, array $lut)
{ // 返回新图
    $m = xuLutMap($lut); // 共用映射
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => strtr($im['r'], $m), // 红
        'g' => strtr($im['g'], $m), 'b' => strtr($im['b'], $m)]; // 绿蓝
}

// ------------------------------ 曲线 ----------------------------------------

// 规范化曲线点：钳制、按 x 排序、去掉重复 x。
function xuNormalizeCurve($points)
{ // 徐某在这里挡住所有“点乱序”的麻烦
    $pts = []; // 结果
    foreach ((array)$points as $p) { // 遍历
        if (!is_array($p) || count($p) < 2) continue; // 跳过坏点
        $pts[] = [xuClamp((float)$p[0], 0, 1), xuClamp((float)$p[1], 0, 1)]; // 钳制
    }
    usort($pts, function ($a, $b) {
        return $a[0] <= $b[0] ? -1 : 1;
    }); // 按 x 排序
    $out = []; // 去重结果
    foreach ($pts as $p) { // 遍历
        if (!$out || abs($p[0] - $out[count($out) - 1][0]) > 1e-4) $out[] = $p; // x 太近的丢弃
    }
    if (count($out) < 2) return xuCurveLinear(); // 不足两点退回线性
    return $out; // 返回
}

// Fritsch-Carlson 单调三次 Hermite 求值：保证曲线不过冲。
function xuSampleCurve($points, $x)
{ // 徐某把切线限制写得很直白
    $pts = xuNormalizeCurve($points); // 规范化
    $n = count($pts); // 点数
    if ($x <= $pts[0][0]) return $pts[0][1]; // 左端外
    if ($x >= $pts[$n - 1][0]) return $pts[$n - 1][1]; // 右端外
    $i = 0; // 区间下标
    while ($i < $n - 2 && $x > $pts[$i + 1][0]) $i++; // 找区间
    [$x0, $y0] = $pts[$i]; // 左端
    [$x1, $y1] = $pts[$i + 1]; // 右端
    $h = max(1e-6, $x1 - $x0); // 区间宽
    $t = ($x - $x0) / $h; // 归一位置
    $d0 = $i > 0 ? ($y0 - $pts[$i - 1][1]) / max(1e-6, $x0 - $pts[$i - 1][0]) : ($y1 - $y0) / $h; // 左切线
    $d1 = $i + 2 < $n ? ($pts[$i + 2][1] - $y1) / max(1e-6, $pts[$i + 2][0] - $x1) : ($y1 - $y0) / $h; // 右切线
    $slope = ($y1 - $y0) / $h; // 平均斜率
    $m0 = $d0 * $slope <= 0 ? 0 : $d0; // 限制切线，防过冲
    $m1 = $d1 * $slope <= 0 ? 0 : $d1; // 限制切线，防过冲
    $t2 = $t * $t;
    $t3 = $t2 * $t; // 幂
    $h00 = 2 * $t3 - 3 * $t2 + 1; // Hermite 基
    $h10 = $t3 - 2 * $t2 + $t; // Hermite 基
    $h01 = -2 * $t3 + 3 * $t2; // Hermite 基
    $h11 = $t3 - $t2; // Hermite 基
    return xuClamp($h00 * $y0 + $h10 * $h * $m0 + $h01 * $y1 + $h11 * $h * $m1, 0, 1); // 求值
}

// 把曲线采样成 256 项 LUT。
function xuBuildCurveLut($points)
{ // 曲线编辑器与后端共用同一算法
    $lut = []; // 结果
    for ($i = 0; $i < 256; $i++) $lut[$i] = xuClampInt(xuSampleCurve($points, $i / 255) * 255, 0, 255); // 采样
    return $lut; // 返回
}

// ------------------------------ 胶片资料 ------------------------------------

// 15 款胶片：数值与 shared/data/films.json 完全一致。
function xuFilms()
{ // 徐某把资料写成函数，避免全局变量被误改
    return [ // id / 中文名 / 英文名 / 分组 / 对比 / 饱和 / 暖调 / 抬升 / 肩 / 趾 / 颗粒 / 光晕 / 黑白 / 暗染 / 高染 / 矩阵
        ['id' => 'none', 'nameZh' => '无（数字直出）', 'nameEn' => 'None (Digital)', 'group' => 'none', 'contrast' => 0.35, 'sat' => 1.0, 'warmth' => 0.0, 'lift' => 0.0, 'shoulder' => 0.10, 'toe' => 0.0, 'grain' => 0.0, 'halation' => 0.0, 'mono' => false, 'st' => [0, 0, 0], 'ht' => [0, 0, 0], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'kodak_portra_400', 'nameZh' => '柯达 Portra 400', 'nameEn' => 'Kodak Portra 400', 'group' => 'negative', 'contrast' => 0.42, 'sat' => 0.98, 'warmth' => 0.22, 'lift' => 0.020, 'shoulder' => 0.45, 'toe' => 0.18, 'grain' => 18.0, 'halation' => 28.0, 'mono' => false, 'st' => [0.012, 0.006, 0.020], 'ht' => [0.020, 0.014, -0.004], 'm' => [1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97]],
        ['id' => 'kodak_ektar_100', 'nameZh' => '柯达 Ektar 100', 'nameEn' => 'Kodak Ektar 100', 'group' => 'negative', 'contrast' => 0.58, 'sat' => 1.16, 'warmth' => -0.04, 'lift' => 0.004, 'shoulder' => 0.30, 'toe' => 0.30, 'grain' => 10.0, 'halation' => 16.0, 'mono' => false, 'st' => [-0.004, 0.0, 0.010], 'ht' => [0.006, 0.010, -0.004], 'm' => [1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05]],
        ['id' => 'kodak_gold_200', 'nameZh' => '柯达 Gold 200', 'nameEn' => 'Kodak Gold 200', 'group' => 'negative', 'contrast' => 0.50, 'sat' => 1.06, 'warmth' => 0.30, 'lift' => 0.026, 'shoulder' => 0.42, 'toe' => 0.22, 'grain' => 26.0, 'halation' => 22.0, 'mono' => false, 'st' => [0.018, 0.010, -0.006], 'ht' => [0.030, 0.018, -0.012], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'kodak_ultramax_400', 'nameZh' => '柯达 UltraMax 400', 'nameEn' => 'Kodak UltraMax 400', 'group' => 'negative', 'contrast' => 0.47, 'sat' => 1.04, 'warmth' => 0.18, 'lift' => 0.030, 'shoulder' => 0.40, 'toe' => 0.24, 'grain' => 30.0, 'halation' => 26.0, 'mono' => false, 'st' => [0.012, 0.008, 0.0], 'ht' => [0.022, 0.014, -0.008], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'fujifilm_superia_400', 'nameZh' => '富士 Superia 400', 'nameEn' => 'Fujifilm Superia 400', 'group' => 'negative', 'contrast' => 0.50, 'sat' => 1.08, 'warmth' => -0.10, 'lift' => 0.018, 'shoulder' => 0.38, 'toe' => 0.26, 'grain' => 28.0, 'halation' => 20.0, 'mono' => false, 'st' => [-0.010, 0.012, 0.016], 'ht' => [0.004, 0.010, -0.010], 'm' => [0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0]],
        ['id' => 'fujifilm_velvia_50', 'nameZh' => '富士 Velvia 50', 'nameEn' => 'Fujifilm Velvia 50', 'group' => 'positive', 'contrast' => 0.72, 'sat' => 1.30, 'warmth' => -0.06, 'lift' => 0.0, 'shoulder' => 0.22, 'toe' => 0.42, 'grain' => 8.0, 'halation' => 10.0, 'mono' => false, 'st' => [-0.006, 0.0, 0.012], 'ht' => [0.010, 0.006, -0.006], 'm' => [1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10]],
        ['id' => 'fujifilm_provia_100f', 'nameZh' => '富士 Provia 100F', 'nameEn' => 'Fujifilm Provia 100F', 'group' => 'positive', 'contrast' => 0.56, 'sat' => 1.10, 'warmth' => -0.02, 'lift' => 0.006, 'shoulder' => 0.32, 'toe' => 0.28, 'grain' => 12.0, 'halation' => 12.0, 'mono' => false, 'st' => [0.0, 0.0, 0.0], 'ht' => [0.0, 0.0, 0.0], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'kodak_portra_800', 'nameZh' => '柯达 Portra 800', 'nameEn' => 'Kodak Portra 800', 'group' => 'negative', 'contrast' => 0.44, 'sat' => 0.98, 'warmth' => 0.26, 'lift' => 0.035, 'shoulder' => 0.52, 'toe' => 0.18, 'grain' => 34.0, 'halation' => 34.0, 'mono' => false, 'st' => [0.014, 0.008, 0.020], 'ht' => [0.024, 0.016, -0.008], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'cinestill_800t', 'nameZh' => 'Cinestill 800T', 'nameEn' => 'Cinestill 800T', 'group' => 'negative', 'contrast' => 0.48, 'sat' => 1.02, 'warmth' => -0.24, 'lift' => 0.030, 'shoulder' => 0.46, 'toe' => 0.20, 'grain' => 32.0, 'halation' => 82.0, 'mono' => false, 'st' => [-0.012, 0.0, 0.030], 'ht' => [0.030, 0.010, -0.010], 'm' => [1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08]],
        ['id' => 'kodak_trix_400', 'nameZh' => '柯达 Tri-X 400', 'nameEn' => 'Kodak Tri-X 400', 'group' => 'bw', 'contrast' => 0.68, 'sat' => 0.0, 'warmth' => 0.0, 'lift' => 0.020, 'shoulder' => 0.35, 'toe' => 0.40, 'grain' => 38.0, 'halation' => 0.0, 'mono' => true, 'st' => [0.0, 0.0, 0.0], 'ht' => [0.0, 0.0, 0.0], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'ilford_hp5_400', 'nameZh' => '伊尔福 HP5 Plus 400', 'nameEn' => 'Ilford HP5 Plus 400', 'group' => 'bw', 'contrast' => 0.60, 'sat' => 0.0, 'warmth' => 0.0, 'lift' => 0.030, 'shoulder' => 0.42, 'toe' => 0.34, 'grain' => 44.0, 'halation' => 0.0, 'mono' => true, 'st' => [0.0, 0.0, 0.0], 'ht' => [0.0, 0.0, 0.0], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'fujifilm_acros_100', 'nameZh' => '富士 Acros 100 II', 'nameEn' => 'Fujifilm Acros 100 II', 'group' => 'bw', 'contrast' => 0.55, 'sat' => 0.0, 'warmth' => 0.0, 'lift' => 0.010, 'shoulder' => 0.30, 'toe' => 0.36, 'grain' => 12.0, 'halation' => 0.0, 'mono' => true, 'st' => [0.0, 0.0, 0.0], 'ht' => [0.0, 0.0, 0.0], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'kodak_kodachrome_64', 'nameZh' => '柯达 Kodachrome 64', 'nameEn' => 'Kodak Kodachrome 64', 'group' => 'positive', 'contrast' => 0.66, 'sat' => 1.14, 'warmth' => 0.12, 'lift' => 0.008, 'shoulder' => 0.30, 'toe' => 0.38, 'grain' => 14.0, 'halation' => 14.0, 'mono' => false, 'st' => [0.010, 0.0, -0.008], 'ht' => [0.020, 0.012, -0.014], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'agfa_vista_200', 'nameZh' => '爱克发 Vista 200', 'nameEn' => 'Agfa Vista 200', 'group' => 'negative', 'contrast' => 0.52, 'sat' => 1.10, 'warmth' => 0.16, 'lift' => 0.024, 'shoulder' => 0.40, 'toe' => 0.28, 'grain' => 30.0, 'halation' => 24.0, 'mono' => false, 'st' => [0.016, 0.004, -0.004], 'ht' => [0.024, 0.010, -0.012], 'm' => [1, 0, 0, 0, 1, 0, 0, 0, 1]],
        ['id' => 'lomography_color_800', 'nameZh' => '乐魔 Color 800', 'nameEn' => 'Lomography Color 800', 'group' => 'negative', 'contrast' => 0.58, 'sat' => 1.22, 'warmth' => 0.10, 'lift' => 0.040, 'shoulder' => 0.48, 'toe' => 0.30, 'grain' => 40.0, 'halation' => 30.0, 'mono' => false, 'st' => [0.020, -0.004, 0.018], 'ht' => [0.020, 0.016, -0.006], 'm' => [1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12]],
    ];
}

// 7 款相纸：数值与 shared/data/films.json 完全一致。
function xuPrints()
{ // 徐某把相纸单独成表
    return [ // id / 名称 / 英文 / 分组 / 对比 / 纸白 / 黑密度 / 暖调 / 饱和 / 伽马 / 黑白
        ['id' => 'none', 'nameZh' => '无（直接扫描）', 'nameEn' => 'None (Direct Scan)', 'group' => 'none', 'contrast' => 0.40, 'white' => 1.0, 'black' => 0.0, 'warmth' => 0.0, 'sat' => 1.0, 'gamma' => 1.0, 'mono' => false],
        ['id' => 'kodak_portra_endura', 'nameZh' => '柯达 Portra Endura', 'nameEn' => 'Kodak Portra Endura', 'group' => 'still', 'contrast' => 0.45, 'white' => 0.975, 'black' => 0.035, 'warmth' => 0.10, 'sat' => 1.02, 'gamma' => 1.0, 'mono' => false],
        ['id' => 'kodak_supra_endura', 'nameZh' => '柯达 Supra Endura', 'nameEn' => 'Kodak Supra Endura', 'group' => 'still', 'contrast' => 0.50, 'white' => 0.965, 'black' => 0.045, 'warmth' => 0.04, 'sat' => 1.06, 'gamma' => 1.02, 'mono' => false],
        ['id' => 'fujifilm_crystal_archive', 'nameZh' => '富士 Crystal Archive', 'nameEn' => 'Fujifilm Crystal Archive', 'group' => 'still', 'contrast' => 0.48, 'white' => 0.985, 'black' => 0.030, 'warmth' => -0.06, 'sat' => 1.04, 'gamma' => 1.0, 'mono' => false],
        ['id' => 'kodak_ektacolor_edge', 'nameZh' => '柯达 Ektacolor Edge', 'nameEn' => 'Kodak Ektacolor Edge', 'group' => 'cine', 'contrast' => 0.55, 'white' => 0.955, 'black' => 0.055, 'warmth' => 0.02, 'sat' => 1.08, 'gamma' => 1.05, 'mono' => false],
        ['id' => 'cinestill_c41', 'nameZh' => 'Cinestill C-41', 'nameEn' => 'Cinestill C-41', 'group' => 'cine', 'contrast' => 0.52, 'white' => 0.950, 'black' => 0.060, 'warmth' => -0.02, 'sat' => 1.05, 'gamma' => 1.03, 'mono' => false],
        ['id' => 'ilford_multigrade_rc', 'nameZh' => '伊尔福 Multigrade RC', 'nameEn' => 'Ilford Multigrade RC', 'group' => 'bw', 'contrast' => 0.62, 'white' => 0.970, 'black' => 0.040, 'warmth' => 0.0, 'sat' => 0.0, 'gamma' => 1.0, 'mono' => true],
        ['id' => 'kodak_polycontrast', 'nameZh' => '柯达 Polycontrast', 'nameEn' => 'Kodak Polycontrast', 'group' => 'bw', 'contrast' => 0.58, 'white' => 0.965, 'black' => 0.045, 'warmth' => 0.0, 'sat' => 0.0, 'gamma' => 1.0, 'mono' => true],
    ];
}

// 按 id 查找胶片；找不到返回 null。
function xuFindFilm($id)
{
    foreach (xuFilms() as $f) if ($f['id'] === $id) return $f;
    return null;
} // 线性查找足够

// 按 id 查找相纸；找不到返回 null。
function xuFindPrint($id)
{
    foreach (xuPrints() as $p) if ($p['id'] === $id) return $p;
    return null;
} // 线性查找足够

// 自动曝光：采样亮度取中位数，换算成 EV；正片打七折。
function xuEstimateAutoExposureEv($im)
{ // 徐某用最朴素的中位数，稳定不花哨
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $step = max(1, (int)floor(sqrt($w * $h / 40000))); // 采样步长
    $samples = []; // 样本
    for ($y = 0; $y < $h; $y += $step) { // 逐行
        $base = $y * $w; // 行起点
        for ($x = 0; $x < $w; $x += $step) { // 逐列
            $i = $base + $x; // 下标
            $samples[] = xuLuma709(ord($im['r'][$i]), ord($im['g'][$i]), ord($im['b'][$i])); // 记亮度
        }
    }
    if (!$samples) return 0; // 没样本
    sort($samples); // 排序
    $median = max(1, $samples[intdiv(count($samples), 2)]); // 中位
    return xuClamp(log((0.46 * 255) / $median, 2), -3, 3); // log2 后钳制
}

// 灰世界自动白平衡：跳过过暗/过亮的采样点，求平均后给三通道增益。
function xuEstimateGrayWorld($im)
{ // 对应规格书第 29 条
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $step = max(1, (int)floor(sqrt($w * $h / 60000))); // 采样步长
    $sr = 0;
    $sg = 0;
    $sb = 0;
    $cnt = 0; // 累加
    for ($y = 0; $y < $h; $y += $step) { // 逐行
        $base = $y * $w; // 行起点
        for ($x = 0; $x < $w; $x += $step) { // 逐列
            $i = $base + $x; // 下标
            $r = ord($im['r'][$i]);
            $g = ord($im['g'][$i]);
            $b = ord($im['b'][$i]); // 颜色
            $l = xuLuma709($r, $g, $b); // 亮度
            if ($l < 20 || $l > 240) continue; // 跳过死黑与死白
            $sr += $r;
            $sg += $g;
            $sb += $b;
            $cnt++; // 累加
        }
    }
    if ($cnt === 0) return ['wbShiftR' => 0.0, 'wbShiftG' => 0.0, 'wbShiftB' => 0.0, 'count' => 0]; // 没样本
    $ar = $sr / $cnt;
    $ag = $sg / $cnt;
    $ab = $sb / $cnt; // 平均
    $gray = ($ar + $ag + $ab) / 3; // 灰值
    $gr = xuClamp($gray / max(1, $ar), 0.4, 2.5); // 红增益
    $gg = xuClamp($gray / max(1, $ag), 0.4, 2.5); // 绿增益
    $gb = xuClamp($gray / max(1, $ab), 0.4, 2.5); // 蓝增益
    return ['wbShiftR' => xuClamp(log($gr) * 100, -100, 100), // 红微调
        'wbShiftG' => xuClamp(log($gg) * 100, -100, 100), // 绿微调
        'wbShiftB' => xuClamp(log($gb) * 100, -100, 100), // 蓝微调
        'count' => $cnt]; // 样本数
}

// 胶片/相纸渲染：线性曝光 → 矩阵 → 特性曲线 → 黑白/饱和 → 染色 → EDR → sRGB。
function xuApplyFilm($im, $p)
{ // 这是全工程最“化学”的一段
    $film = xuFindFilm($p['filmStock']); // 胶片
    $paper = xuFindPrint($p['printStock']); // 相纸
    if ((!$film && !$paper) || $p['filmStrength'] <= 0) return xuImageCopy($im); // 无胶片
    $autoEv = $p['autoExposure'] ? xuEstimateAutoExposureEv($im) * ($film && $film['group'] === 'positive' ? 0.7 : 1.0) : 0.0; // 自动测光
    $gain = pow(2, $p['filmExposure'] + $p['printExposure'] + $autoEv); // 总曝光增益
    $strength = xuClamp($p['filmStrength'], 0, 1); // 强度
    $preflash = xuClamp($p['preflash'] / 100, 0, 1) * 0.10; // 预闪抬升
    $yShift = xuClamp($p['printY'] / 100, -1, 1); // 黄滤镜
    $mShift = xuClamp($p['printM'] / 100, -1, 1); // 洋红滤镜
    $gainB = xuClamp(1 - $yShift * 0.18, 0.45, 1.8); // 蓝增益
    $gainG = xuClamp(1 - $mShift * 0.18, 0.45, 1.8); // 绿增益
    $decode = []; // sRGB→线性表
    for ($i = 0; $i < 256; $i++) $decode[$i] = xuSrgbToLinear($i / 255); // 构建
    $LUTN = 1024; // 特性曲线表长
    $tone = []; // 曲线
    $contrast = $film ? $film['contrast'] : 0.4; // 对比
    $toe = $film ? $film['toe'] : 0.15; // 趾部
    $shoulder = $film ? $film['shoulder'] : 0.3; // 肩部
    $lift = $film ? $film['lift'] : 0.0; // 抬升
    $pContrast = $paper ? $paper['contrast'] : 0.4; // 相纸对比
    $pWhite = $paper ? $paper['white'] : 1.0; // 纸白
    $pBlack = $paper ? $paper['black'] : 0.0; // 黑密度
    $pGamma = $paper ? $paper['gamma'] : 1.0; // 相纸伽马
    for ($i = 0; $i <= $LUTN; $i++) { // 构建特性曲线
        $x = $i / $LUTN; // 输入
        $s = xuSmoothStep(0, 1, $x); // S 曲线
        $y = xuLerp($x, $s, $contrast * 0.75); // 混合
        $y = $y * (1 - $toe * 0.25 * (1 - $y) * (1 - $y)); // 压阴影
        $y = 1 - (1 - $y) * (1 - $shoulder * 0.25 * $y * $y); // 压高光
        $y = $y * (1 - $lift) + $lift * (1 - exp(-$x * 6)); // 抬暗部
        $pv = $pBlack + $y * ($pWhite - $pBlack); // 相纸映射
        $pv = xuClamp($pv, 0, 1); // 钳制
        $pv = pow($pv, 1 / max(0.2, $pGamma)); // 相纸伽马
        $pv = xuLerp($pv, xuSmoothStep(0, 1, $pv), $pContrast * 0.5); // 相纸对比
        $tone[$i] = xuClamp($pv, 0, 1); // 存表
    }
    $ENCN = 4096; // 编码表长
    $encode = []; // 线性→sRGB 表
    for ($i = 0; $i <= $ENCN; $i++) $encode[$i] = xuUnitToByte(xuLinearToSrgb($i / $ENCN)); // 构建
    $m = $film ? $film['m'] : [1, 0, 0, 0, 1, 0, 0, 0, 1]; // 矩阵
    $m0 = $m[0];
    $m1 = $m[1];
    $m2 = $m[2];
    $m3 = $m[3];
    $m4 = $m[4];
    $m5 = $m[5];
    $m6 = $m[6];
    $m7 = $m[7];
    $m8 = $m[8]; // 拆开矩阵，省掉数组下标
    $sat = ($film ? $film['sat'] : 1.0) * ($paper ? $paper['sat'] : 1.0); // 总饱和
    $warmth = ($film ? $film['warmth'] : 0.0) + ($paper ? $paper['warmth'] : 0.0); // 总暖调
    $mono = ($film && $film['mono']) || ($paper && $paper['mono']); // 黑白
    $edrOn = (bool)$p['edrEnabled']; // 是否 EDR
    $st = $film ? $film['st'] : [0, 0, 0]; // 暗部染色
    $ht = $film ? $film['ht'] : [0, 0, 0]; // 高光染色
    $st0 = $st[0];
    $st1 = $st[1];
    $st2 = $st[2];
    $ht0 = $ht[0];
    $ht1 = $ht[1];
    $ht2 = $ht[2]; // 拆开
    $warmK = $warmth * 0.02; // 暖调系数
    $invStrength = 1 - $strength; // 混合比例
    $w = $im['w'];
    $h = $im['h'];
    $n = $w * $h; // 尺寸
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出平面
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $R = ord($im['r'][$i]);
        $G = ord($im['g'][$i]);
        $B = ord($im['b'][$i]); // 原值
        $r = $decode[$R] * $gain + $preflash; // 线性红
        $g = $decode[$G] * $gain + $preflash; // 线性绿
        $b = $decode[$B] * $gain + $preflash; // 线性蓝
        $b *= $gainB;
        $g *= $gainG; // 滤镜
        $mr = $m0 * $r + $m1 * $g + $m2 * $b; // 矩阵红
        $mg = $m3 * $r + $m4 * $g + $m5 * $b; // 矩阵绿
        $mb = $m6 * $r + $m7 * $g + $m8 * $b; // 矩阵蓝
        // 红曲线（内联，避免函数调用）。
        $v = $mr;
        if ($v < 0) $v = 0; elseif ($v > 1) $v = 1; // 钳制
        $idx = $v * $LUTN;
        $i0 = (int)$idx;
        $frac = $idx - $i0;
        $i1 = $i0 < $LUTN ? $i0 + 1 : $LUTN; // 下标
        $r = $tone[$i0] + ($tone[$i1] - $tone[$i0]) * $frac; // 查表红
        // 绿曲线。
        $v = $mg;
        if ($v < 0) $v = 0; elseif ($v > 1) $v = 1; // 钳制
        $idx = $v * $LUTN;
        $i0 = (int)$idx;
        $frac = $idx - $i0;
        $i1 = $i0 < $LUTN ? $i0 + 1 : $LUTN; // 下标
        $g = $tone[$i0] + ($tone[$i1] - $tone[$i0]) * $frac; // 查表绿
        // 蓝曲线。
        $v = $mb;
        if ($v < 0) $v = 0; elseif ($v > 1) $v = 1; // 钳制
        $idx = $v * $LUTN;
        $i0 = (int)$idx;
        $frac = $idx - $i0;
        $i1 = $i0 < $LUTN ? $i0 + 1 : $LUTN; // 下标
        $b = $tone[$i0] + ($tone[$i1] - $tone[$i0]) * $frac; // 查表蓝
        if ($mono) { // 黑白
            $l = 0.28 * $r + 0.62 * $g + 0.10 * $b; // 经典配比
            $r = $g = $b = $l; // 三通道相同
        } else { // 彩色饱和
            $l = 0.2126 * $r + 0.7152 * $g + 0.0722 * $b; // 亮度
            $r = $l + ($r - $l) * $sat;
            $g = $l + ($g - $l) * $sat;
            $b = $l + ($b - $l) * $sat; // 饱和
        }
        $l2 = 0.2126 * $r + 0.7152 * $g + 0.0722 * $b; // 再求亮度
        $sw = (1 - $l2) * (1 - $l2);
        $hw = $l2 * $l2; // 阴影/高光权重
        $warm = $warmK * (0.4 + $hw); // 暖调
        $r = $r + $st0 * $sw + $ht0 * $hw + $warm; // 红染色
        $g = $g + $st1 * $sw + $ht1 * $hw; // 绿染色
        $b = $b + $st2 * $sw + $ht2 * $hw - $warm; // 蓝染色
        if ($r < 0) $r = 0; elseif ($r > 1) $r = 1; // 钳制红
        if ($g < 0) $g = 0; elseif ($g > 1) $g = 1; // 钳制绿
        if ($b < 0) $b = 0; elseif ($b > 1) $b = 1; // 钳制蓝
        if ($edrOn) { // 扩展动态范围
            $k = 0.12; // Reinhard 系数
            $r = $r * (1 + $k) / (1 + $k * $r);
            $g = $g * (1 + $k) / (1 + $k * $g);
            $b = $b * (1 + $k) / (1 + $k * $b); // Reinhard
        }
        $ei = (int)($r * $ENCN + 0.5);
        if ($ei < 0) $ei = 0; elseif ($ei > $ENCN) $ei = $ENCN;
        $er = $encode[$ei]; // 编码红
        $ei = (int)($g * $ENCN + 0.5);
        if ($ei < 0) $ei = 0; elseif ($ei > $ENCN) $ei = $ENCN;
        $eg = $encode[$ei]; // 编码绿
        $ei = (int)($b * $ENCN + 0.5);
        if ($ei < 0) $ei = 0; elseif ($ei > $ENCN) $ei = $ENCN;
        $eb = $encode[$ei]; // 编码蓝
        $vr = (int)($R * $invStrength + $er * $strength + 0.5);
        if ($vr < 0) $vr = 0; elseif ($vr > 255) $vr = 255;
        $or[$i] = chr($vr); // 混回红
        $vg = (int)($G * $invStrength + $eg * $strength + 0.5);
        if ($vg < 0) $vg = 0; elseif ($vg > 255) $vg = 255;
        $og[$i] = chr($vg); // 混回绿
        $vb = (int)($B * $invStrength + $eb * $strength + 0.5);
        if ($vb < 0) $vb = 0; elseif ($vb > 255) $vb = 255;
        $ob[$i] = chr($vb); // 混回蓝
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// ------------------------------ 模糊族 --------------------------------------

// 单平面盒式模糊：滑动窗口一次遍历，复杂度 O(1)/像素。
function xuBlurPlane($plane, $w, $h, $r)
{ // 徐某比较过，字符串直接 ord 比 unpack 数组更快
    $r = max(0, (int)$r); // 半径取整
    if ($r <= 0) return $plane; // 不用模糊
    $inv = []; // 每个 x 的窗口倒数
    for ($x = 0; $x < $w; $x++) {
        $left = $x > $r ? $x - $r : 0;
        $right = $x + $r < $w ? $x + $r : $w - 1;
        $inv[$x] = 1 / ($right - $left + 1);
    } // 预计算
    $tmp = str_repeat("\0", $w * $h); // 横向结果
    for ($y = 0; $y < $h; $y++) { // 每行
        $base = $y * $w; // 行起点
        $win = 0; // 窗口和
        $last = min($r, $w - 1); // 初始右界
        for ($x = 0; $x <= $last; $x++) $win += ord($plane[$base + $x]); // 初始窗口
        for ($x = 0; $x < $w; $x++) { // 每列
            if ($x > 0) { // 滑动
                if ($x - $r - 1 >= 0) $win -= ord($plane[$base + $x - $r - 1]); // 移出左边
                if ($x + $r < $w) $win += ord($plane[$base + $x + $r]); // 移入右边
            }
            $tmp[$base + $x] = chr((int)($win * $inv[$x])); // 均值
        }
    }
    $invV = []; // 每个 y 的窗口倒数
    for ($y = 0; $y < $h; $y++) {
        $top = $y > $r ? $y - $r : 0;
        $bottom = $y + $r < $h ? $y + $r : $h - 1;
        $invV[$y] = 1 / ($bottom - $top + 1);
    } // 预计算
    $out = str_repeat("\0", $w * $h); // 纵向结果
    for ($x = 0; $x < $w; $x++) { // 每列
        $win = 0; // 窗口和
        $last = min($r, $h - 1); // 初始下界
        for ($y = 0; $y <= $last; $y++) $win += ord($tmp[$y * $w + $x]); // 初始窗口
        for ($y = 0; $y < $h; $y++) { // 每行
            if ($y > 0) { // 滑动
                if ($y - $r - 1 >= 0) $win -= ord($tmp[($y - $r - 1) * $w + $x]); // 移出上边
                if ($y + $r < $h) $win += ord($tmp[($y + $r) * $w + $x]); // 移入下边
            }
            $out[$y * $w + $x] = chr((int)($win * $invV[$y])); // 均值
        }
    }
    return $out; // 返回
}

// RGB 盒式模糊：三平面各跑一遍。
function xuBoxBlur($im, $radius)
{ // 徐某只模糊颜色，不动 Alpha
    $r = (int)$radius; // 半径
    if ($r < 1) return xuImageCopy($im); // 不用模糊
    return ['w' => $im['w'], 'h' => $im['h'], // 尺寸不变
        'r' => xuBlurPlane($im['r'], $im['w'], $im['h'], $r), // 红
        'g' => xuBlurPlane($im['g'], $im['w'], $im['h'], $r), // 绿
        'b' => xuBlurPlane($im['b'], $im['w'], $im['h'], $r)]; // 蓝
}

// 高斯模糊：三次盒式近似，半径按 0.75/0.6/0.75 取整。
function xuGaussianBlur($im, $sigma)
{ // 比真高斯快得多，视觉几乎无差
    if ($sigma <= 0.1) return xuImageCopy($im); // 太小
    $r1 = max(1, (int)round($sigma * 0.75)); // 半径 1
    $r2 = max(1, (int)round($sigma * 0.6)); // 半径 2
    $out = xuBoxBlur($im, $r1); // 第一次
    $out = xuBoxBlur($out, $r2); // 第二次
    return xuBoxBlur($out, $r1); // 第三次
}

// 反锐化掩模：p + (p-blur)*amount，低于阈值跳过。
function xuUnsharpMask($im, $radius, $amount, $threshold)
{ // 清晰度/纹理/锐化共用
    if (abs($amount) < 1e-6) return xuImageCopy($im); // 无需
    $blur = $radius <= 1.5 ? xuBoxBlur($im, 1) : xuGaussianBlur($im, max(0.3, $radius)); // 小半径用单次盒式近似，省两次全图遍历
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    $thr = $threshold * 2.55; // 阈值换算
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $R = ord($im['r'][$i]);
        $G = ord($im['g'][$i]);
        $B = ord($im['b'][$i]); // 原值
        $dr = $R - ord($blur['r'][$i]);
        $dg = $G - ord($blur['g'][$i]);
        $db = $B - ord($blur['b'][$i]); // 差值
        $adr = $dr < 0 ? -$dr : $dr;
        $adg = $dg < 0 ? -$dg : $dg;
        $adb = $db < 0 ? -$db : $db; // 绝对值
        if ($adr < $thr && $adg < $thr && $adb < $thr) {
            $or[$i] = chr($R);
            $og[$i] = chr($G);
            $ob[$i] = chr($B);
            continue;
        } // 小于阈值原样
        $v = (int)($R + $dr * $amount + 0.5);
        if ($v < 0) $v = 0; elseif ($v > 255) $v = 255;
        $or[$i] = chr($v); // 红
        $v = (int)($G + $dg * $amount + 0.5);
        if ($v < 0) $v = 0; elseif ($v > 255) $v = 255;
        $og[$i] = chr($v); // 绿
        $v = (int)($B + $db * $amount + 0.5);
        if ($v < 0) $v = 0; elseif ($v > 255) $v = 255;
        $ob[$i] = chr($v); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 边缘保留降噪：3×3 双边权重 + 色度差混合。
function xuDenoise($im, $luma, $chroma)
{ // 徐某用最近邻近似，慢但效果好
    if ($luma <= 0 && $chroma <= 0) return xuImageCopy($im); // 无需
    $w = $im['w'];
    $h = $im['h'];
    $n = $w * $h; // 尺寸
    $sigma = max(1.0, $luma / 100 * 55); // 相似度
    $weights = []; // 颜色差 → 权重 的查找表
    for ($d = 0; $d <= 765; $d++) $weights[$d] = exp(-($d * $d) / (2 * $sigma * $sigma + 1e-6)); // 预计算，避免每个邻居都 exp
    $or = $im['r'];
    $og = $im['g'];
    $ob = $im['b']; // 复制三平面
    $nr = str_repeat("\0", $n);
    $ng = str_repeat("\0", $n);
    $nb = str_repeat("\0", $n); // 结果
    for ($y = 0; $y < $h; $y++) { // 每行
        $y0 = $y > 0 ? $y - 1 : 0;
        $y1 = $y + 1 < $h ? $y + 1 : $h - 1; // 邻域上下
        for ($x = 0; $x < $w; $x++) { // 每列
            $i = $y * $w + $x; // 下标
            $R = ord($or[$i]);
            $G = ord($og[$i]);
            $B = ord($ob[$i]); // 中心色
            $x0 = $x > 0 ? $x - 1 : 0;
            $x1 = $x + 1 < $w ? $x + 1 : $w - 1; // 邻域左右
            $sr = 0;
            $sg = 0;
            $sb = 0;
            $sw = 0; // 加权和
            for ($yy = $y0; $yy <= $y1; $yy++) { // 邻域 y
                $row = $yy * $w; // 行起点
                for ($xx = $x0; $xx <= $x1; $xx++) { // 邻域 x
                    $j = $row + $xx; // 邻域下标
                    $jr = ord($or[$j]);
                    $jg = ord($og[$j]);
                    $jb = ord($ob[$j]); // 邻域色
                    $diff = abs($jr - $R) + abs($jg - $G) + abs($jb - $B); // 颜色差
                    $weight = $weights[$diff]; // 查权重
                    $sr += $jr * $weight;
                    $sg += $jg * $weight;
                    $sb += $jb * $weight;
                    $sw += $weight; // 累加
                }
            }
            $keep = 1 - $luma / 200; // 原像素保留比例
            $nr[$i] = chr(xuClampInt($R * $keep + ($sr / $sw) * (1 - $keep), 0, 255)); // 红
            $ng[$i] = chr(xuClampInt($G * $keep + ($sg / $sw) * (1 - $keep), 0, 255)); // 绿
            $nb[$i] = chr(xuClampInt($B * $keep + ($sb / $sw) * (1 - $keep), 0, 255)); // 蓝
        }
    }
    $out = ['w' => $w, 'h' => $h, 'r' => $nr, 'g' => $ng, 'b' => $nb]; // 中间结果
    if ($chroma > 0) { // 色度降噪
        $blur = xuBoxBlur($out, 1); // 轻微模糊
        $mix = $chroma / 100 * 0.7; // 混合比例
        for ($i = 0; $i < $n; $i++) { // 逐像素
            $R = ord($out['r'][$i]);
            $G = ord($out['g'][$i]);
            $B = ord($out['b'][$i]); // 原值
            $y0 = xuLuma709($R, $G, $B); // 原亮度
            $y1 = xuLuma709(ord($blur['r'][$i]), ord($blur['g'][$i]), ord($blur['b'][$i])); // 模糊亮度
            $nr[$i] = chr(xuClampInt($R + ((ord($blur['r'][$i]) - $y1) - ($R - $y0)) * $mix, 0, 255)); // 红色度
            $ng[$i] = chr(xuClampInt($G + ((ord($blur['g'][$i]) - $y1) - ($G - $y0)) * $mix, 0, 255)); // 绿色度
            $nb[$i] = chr(xuClampInt($B + ((ord($blur['b'][$i]) - $y1) - ($B - $y0)) * $mix, 0, 255)); // 蓝色度
        }
        $out = ['w' => $w, 'h' => $h, 'r' => $nr, 'g' => $ng, 'b' => $nb]; // 更新
    }
    return $out; // 返回
}

// 去雾：暗通道先验的简化版，正值去雾、负值加雾。
function xuDehaze($im, $amount)
{ // 徐某用盒式模糊估计大气光
    if (abs($amount) < 1e-6) return xuImageCopy($im); // 无需
    $w = $im['w'];
    $h = $im['h'];
    $n = $w * $h; // 尺寸
    $radius = max(2, (int)floor(min($w, $h) / 40)); // 雾半径
    $veil = xuBoxBlur($im, $radius); // 雾层
    $k = $amount / 100; // 强度
    $or = $im['r'];
    $og = $im['g'];
    $ob = $im['b']; // 原图
    $nr = str_repeat("\0", $n);
    $ng = str_repeat("\0", $n);
    $nb = str_repeat("\0", $n); // 输出
    if ($k < 0) { // 加雾
        $mix = min(1, -$k) * 0.85; // 混合
        for ($i = 0; $i < $n; $i++) { // 逐像素
            $tr = ord($veil['r'][$i]) * 0.55 + 245 * 0.45; // 雾色红
            $tg = ord($veil['g'][$i]) * 0.55 + 245 * 0.45; // 雾色绿
            $tb = ord($veil['b'][$i]) * 0.55 + 245 * 0.45; // 雾色蓝
            $nr[$i] = chr(xuClampInt(ord($or[$i]) * (1 - $mix) + $tr * $mix, 0, 255)); // 红
            $ng[$i] = chr(xuClampInt(ord($og[$i]) * (1 - $mix) + $tg * $mix, 0, 255)); // 绿
            $nb[$i] = chr(xuClampInt(ord($ob[$i]) * (1 - $mix) + $tb * $mix, 0, 255)); // 蓝
        }
        return ['w' => $w, 'h' => $h, 'r' => $nr, 'g' => $ng, 'b' => $nb]; // 返回
    }
    for ($i = 0; $i < $n; $i++) { // 逐像素去雾
        $dark = min(ord($veil['r'][$i]), ord($veil['g'][$i]), ord($veil['b'][$i])); // 暗通道
        $t = xuClamp(1 - $k * ($dark / 255) * 0.85, 0.25, 1); // 透射率
        $nr[$i] = chr(xuUnitToByte((ord($or[$i]) / 255 - 0.9 * (1 - $t)) / $t + (1 - $t) * 0.15)); // 红
        $ng[$i] = chr(xuUnitToByte((ord($og[$i]) / 255 - 0.9 * (1 - $t)) / $t + (1 - $t) * 0.15)); // 绿
        $nb[$i] = chr(xuUnitToByte((ord($ob[$i]) / 255 - 0.9 * (1 - $t)) / $t + (1 - $t) * 0.15)); // 蓝
    }
    return ['w' => $w, 'h' => $h, 'r' => $nr, 'g' => $ng, 'b' => $nb]; // 返回
}

// ------------------------------ 基础调整 ------------------------------------

// 白平衡：色温 + 色调 + RGB 微调，逐通道乘增益。
function xuApplyWhiteBalance($im, $temp, $tint, $sR, $sG, $sB)
{ // 徐某把 6500K 当基准
    $base = xuKelvinToRgb(6500); // 基准
    $target = xuKelvinToRgb($temp); // 目标
    $gr = $target[0] > 1e-4 ? $base[0] / $target[0] : 4; // 红增益
    $gg = $target[1] > 1e-4 ? $base[1] / $target[1] : 4; // 绿增益
    $gb = $target[2] > 1e-4 ? $base[2] / $target[2] : 4; // 蓝增益
    $gg *= 1 / (1 + $tint / 200); // 色调
    $gr *= exp($sR / 100);
    $gg *= exp($sG / 100);
    $gb *= exp($sB / 100); // RGB 微调
    $gr = xuClamp($gr, 0.2, 5);
    $gg = xuClamp($gg, 0.2, 5);
    $gb = xuClamp($gb, 0.2, 5); // 限幅
    $lr = [];
    $lg = [];
    $lb = []; // 三张表
    for ($i = 0; $i < 256; $i++) { // 构建
        $lr[$i] = xuClampInt($i * $gr, 0, 255); // 红
        $lg[$i] = xuClampInt($i * $gg, 0, 255); // 绿
        $lb[$i] = xuClampInt($i * $gb, 0, 255); // 蓝
    }
    return xuApplyLutChannels($im, $lr, $lg, $lb); // 套表
}

// 曝光：线性光空间乘 2^ev，再盖马回 sRGB。
function xuApplyExposure($im, $ev)
{ // 曝光不是简单乘 2，必须走线性
    if (abs($ev) < 1e-6) return xuImageCopy($im); // 无需
    $gain = pow(2, $ev); // 增益
    $lut = []; // 表
    for ($i = 0; $i < 256; $i++) $lut[$i] = xuUnitToByte(xuLinearToSrgb(xuSrgbToLinear($i / 255) * $gain)); // 构建
    return xuApplyLutAll($im, $lut); // 套表
}

// 亮度/对比度：经典 (v-0.5)*c+0.5+b*0.5。
function xuApplyBrightnessContrast($im, $brightness, $contrast)
{ // 徐某的“快速页”主力
    if (abs($brightness) < 1e-6 && abs($contrast) < 1e-6) return xuImageCopy($im); // 无需
    $b = $brightness / 100;
    $c = 1 + $contrast / 100; // 系数
    $lut = []; // 表
    for ($i = 0; $i < 256; $i++) $lut[$i] = xuUnitToByte(($i / 255 - 0.5) * $c + 0.5 + $b * 0.5); // 构建
    return xuApplyLutAll($im, $lut); // 套表
}

// 高光/阴影：按亮度二次权重加增量，三通道同加。
function xuApplyHighlightsShadows($im, $hi, $sh)
{ // 摄影里最常用的局部影调
    if (abs($hi) < 1e-6 && abs($sh) < 1e-6) return xuImageCopy($im); // 无需
    $n = $im['w'] * $im['h']; // 像素数
    $hr = $hi / 100;
    $sr = $sh / 100; // 系数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $r = ord($im['r'][$i]) / 255;
        $g = ord($im['g'][$i]) / 255;
        $b = ord($im['b'][$i]) / 255; // 归一
        $l = 0.2126 * $r + 0.7152 * $g + 0.0722 * $b; // 亮度
        $delta = $hr * $l * $l * 0.45 + $sr * (1 - $l) * (1 - $l) * 0.45; // 增量
        $v = $r + $delta;
        $v = $v < 0 ? 0 : ($v > 1 ? 255 : (int)($v * 255 + 0.5));
        $or[$i] = chr($v); // 红
        $v = $g + $delta;
        $v = $v < 0 ? 0 : ($v > 1 ? 255 : (int)($v * 255 + 0.5));
        $og[$i] = chr($v); // 绿
        $v = $b + $delta;
        $v = $v < 0 ? 0 : ($v > 1 ? 255 : (int)($v * 255 + 0.5));
        $ob[$i] = chr($v); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 黑场/白场/白黑色阶/伽马/曲线：合成三条 LUT，一次遍历完成。
function xuApplyToneLuts($im, $p)
{ // 顺序与规格书完全一致
    $need = abs($p['blackPoint']) > 1e-6 || abs($p['whitePoint'] - 1) > 1e-6 // 黑白场
        || abs($p['gamma'] - 1) > 1e-6 || abs($p['whites']) > 1e-6 || abs($p['blacks']) > 1e-6 // 伽马/色阶
        || $p['curve']['enabled']; // 曲线
    if (!$need) return xuImageCopy($im); // 没有需要
    $base = []; // 基础表
    for ($i = 0; $i < 256; $i++) { // 构建
        $v = $i / 255; // 归一
        $v = ($v - $p['blackPoint']) / max(1e-4, $p['whitePoint'] - $p['blackPoint']); // 黑白场
        $v = xuClamp($v, 0, 1); // 钳制
        $v += ($p['whites'] / 100) * 0.35 * $v * $v * $v; // 白色色阶
        $v += ($p['blacks'] / 100) * 0.35 * (1 - $v) * (1 - $v) * (1 - $v); // 黑色色阶
        $v = xuClamp($v, 0, 1); // 再钳制
        if (abs($p['gamma'] - 1) > 1e-6) $v = pow($v, 1 / max(0.05, $p['gamma'])); // 伽马
        $base[$i] = xuUnitToByte($v); // 写表
    }
    $lr = $base;
    $lg = $base;
    $lb = $base; // 默认三通道相同
    if ($p['curve']['enabled']) { // 曲线启用
        $master = xuBuildCurveLut($p['curve']['rgb']); // 主曲线
        $red = xuBuildCurveLut($p['curve']['red']); // 红
        $green = xuBuildCurveLut($p['curve']['green']); // 绿
        $blue = xuBuildCurveLut($p['curve']['blue']); // 蓝
        $lr = [];
        $lg = [];
        $lb = []; // 组合结果
        for ($i = 0; $i < 256; $i++) { // 逐项
            $m = $master[$base[$i]]; // 先基础再主曲线
            $lr[$i] = $red[$m]; // 红通道（临时数组，禁止原地覆盖）
            $lg[$i] = $green[$m]; // 绿通道
            $lb[$i] = $blue[$m]; // 蓝通道
        }
    }
    return xuApplyLutChannels($im, $lr, $lg, $lb); // 套表
}

// 饱和度/自然饱和度/色相：按需转 HSV，再线性混合。
function xuApplyColorAdjust($im, $sat, $vib, $hue)
{ // 徐某把自然饱和度写成“低饱和多给一点”
    if (abs($sat) < 1e-6 && abs($vib) < 1e-6 && abs($hue) < 1e-6) return xuImageCopy($im); // 无需
    $n = $im['w'] * $im['h']; // 像素数
    $satF = 1 + $sat / 100;
    $vibF = $vib / 100;
    $doHue = abs($hue) > 1e-6; // 系数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $r = ord($im['r'][$i]) / 255;
        $g = ord($im['g'][$i]) / 255;
        $b = ord($im['b'][$i]) / 255; // 归一
        if ($doHue) { // 色相旋转（少用，保留函数）
            [$h, $s, $v] = xuRgbToHsv($r, $g, $b); // 转 HSV
            [$r, $g, $b] = xuHsvToRgb($h + $hue, $s, $v); // 转回
        }
        $l = 0.2126 * $r + 0.7152 * $g + 0.0722 * $b; // 亮度
        $r = $l + ($r - $l) * $satF;
        $g = $l + ($g - $l) * $satF;
        $b = $l + ($b - $l) * $satF; // 饱和度
        $maxC = $r > $g ? ($r > $b ? $r : $b) : ($g > $b ? $g : $b); // 最大通道
        $minC = $r < $g ? ($r < $b ? $r : $b) : ($g < $b ? $g : $b); // 最小通道
        $curSat = $maxC <= 1e-6 ? 0 : ($maxC - $minC) / $maxC; // 当前饱和
        $vibAdd = 1 + $vibF * (1 - $curSat) * 0.8; // 自然饱和增量
        $r = $l + ($r - $l) * $vibAdd;
        $g = $l + ($g - $l) * $vibAdd;
        $b = $l + ($b - $l) * $vibAdd; // 混合
        $v = $r;
        $v = $v < 0 ? 0 : ($v > 1 ? 255 : (int)($v * 255 + 0.5));
        $or[$i] = chr($v); // 红
        $v = $g;
        $v = $v < 0 ? 0 : ($v > 1 ? 255 : (int)($v * 255 + 0.5));
        $og[$i] = chr($v); // 绿
        $v = $b;
        $v = $v < 0 ? 0 : ($v > 1 ? 255 : (int)($v * 255 + 0.5));
        $ob[$i] = chr($v); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 八色区 HSL：45° 一区，环形距离权重。
function xuApplyHslBands($im, array $hsl)
{ // 徐某按红橙黄绿青蓝紫洋红排
    $any = false; // 是否有调整
    foreach ($hsl as $b) if (abs($b[0]) > 1e-6 || abs($b[1]) > 1e-6 || abs($b[2]) > 1e-6) $any = true; // 检查
    if (!$any) return xuImageCopy($im); // 无需
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $r = ord($im['r'][$i]) / 255;
        $g = ord($im['g'][$i]) / 255;
        $b = ord($im['b'][$i]) / 255; // 归一
        [$h, $s, $v] = xuRgbToHsv($r, $g, $b); // HSV
        $band = xuClampInt(floor($h / 45), 0, 7); // 色区
        $center = $band * 45 + 22.5; // 中心
        $dist = abs($h - $center);
        if ($dist > 180) $dist = 360 - $dist; // 环形距离
        $weight = max(0, 1 - $dist / 30); // 权重
        if ($weight > 0) { // 有影响
            $h = fmod($h + $hsl[$band][0] * 0.3 * $weight + 360, 360); // 色相
            $s = xuClamp($s * (1 + $hsl[$band][1] / 100 * $weight), 0, 1); // 饱和
            $v = xuClamp($v * (1 + $hsl[$band][2] / 100 * $weight), 0, 1); // 明度
            [$r, $g, $b] = xuHsvToRgb($h, $s, $v); // 转回
        }
        $or[$i] = chr(xuUnitToByte($r));
        $og[$i] = chr(xuUnitToByte($g));
        $ob[$i] = chr(xuUnitToByte($b)); // 写回
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 三色调平衡：阴影/中间/高光各自的 RGB 偏移。
function xuApplyColorBalance($im, array $sh, array $mid, array $high)
{ // 三组都按亮度加权
    $sum = 0;
    foreach ([$sh, $mid, $high] as $t) foreach ($t as $v) $sum += abs($v); // 总和
    if ($sum < 1e-6) return xuImageCopy($im); // 无需
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $R = ord($im['r'][$i]);
        $G = ord($im['g'][$i]);
        $B = ord($im['b'][$i]); // 原值
        $l = xuLuma709($R, $G, $B) / 255; // 亮度
        $sw = (1 - $l) * (1 - $l);
        $mw = 1 - abs($l - 0.5) * 2;
        $hw = $l * $l; // 权重
        $or[$i] = chr(xuClampInt($R + ($sh[0] * $sw + $mid[0] * $mw + $high[0] * $hw) * 1.2, 0, 255)); // 红
        $og[$i] = chr(xuClampInt($G + ($sh[1] * $sw + $mid[1] * $mw + $high[1] * $hw) * 1.2, 0, 255)); // 绿
        $ob[$i] = chr(xuClampInt($B + ($sh[2] * $sw + $mid[2] * $mw + $high[2] * $hw) * 1.2, 0, 255)); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 分离色调：阴影/高光各染一种色相，按亮度分界。
function xuApplySplitTone($im, $shH, $shS, $hiH, $hiS, $balance)
{ // 电影感常用
    if ($shS <= 0 && $hiS <= 0) return xuImageCopy($im); // 无需
    [$sr, $sg, $sb] = array_map(function ($v) {
        return $v * 255;
    }, xuHsvToRgb($shH, 1, 1)); // 阴影色
    [$hr, $hg, $hb] = array_map(function ($v) {
        return $v * 255;
    }, xuHsvToRgb($hiH, 1, 1)); // 高光色
    $split = xuClamp(0.5 + $balance / 200, 0, 1); // 分界
    $sAmt = xuClamp($shS / 100, 0, 1) * 0.35; // 阴影强度
    $hAmt = xuClamp($hiS / 100, 0, 1) * 0.35; // 高光强度
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $R = ord($im['r'][$i]);
        $G = ord($im['g'][$i]);
        $B = ord($im['b'][$i]); // 原值
        $l = xuLuma709($R, $G, $B) / 255; // 亮度
        $sm = (1 - xuSmoothStep(0, $split, $l)) * $sAmt; // 阴影权重
        $hm = xuSmoothStep($split, 1, $l) * $hAmt; // 高光权重
        $or[$i] = chr(xuClampInt($R * (1 - $sm - $hm) + $sr * $sm + $hr * $hm, 0, 255)); // 红
        $og[$i] = chr(xuClampInt($G * (1 - $sm - $hm) + $sg * $sm + $hg * $hm, 0, 255)); // 绿
        $ob[$i] = chr(xuClampInt($B * (1 - $sm - $hm) + $sb * $sm + $hb * $hm, 0, 255)); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 暗角：归一化径向距离 + 平滑羽化。
function xuVignette($im, $amount, $midpoint, $feather)
{ // 徐某喜欢把中心留得很干净
    $n = $im['w'] * $im['h']; // 像素数
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $cx = ($w - 1) / 2;
    $cy = ($h - 1) / 2; // 中心
    $maxDist = sqrt($cx * $cx + $cy * $cy); // 最大半径
    $mid = xuClamp($midpoint / 100, 0.05, 0.95); // 起始
    $fea = xuClamp($feather / 100, 0.01, 1); // 羽化
    $strength = $amount / 100; // 强度
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($y = 0; $y < $h; $y++) { // 每行
        $dy = ($y - $cy) / $maxDist;
        $dy2 = $dy * $dy;
        $row = $y * $w; // 行常量
        for ($x = 0; $x < $w; $x++) { // 每列
            $dx = ($x - $cx) / $maxDist; // 归一 x
            $dist = sqrt($dx * $dx + $dy2); // 距离
            $t = ($dist - $mid) / $fea;
            if ($t < 0) $t = 0; elseif ($t > 1) $t = 1; // 平滑阶梯
            $t = $t * $t * (3 - 2 * $t); // 三次多项式
            $f = 1 + $strength * $t;
            if ($f < 0) $f = 0; // 增益
            $i = $row + $x; // 下标
            $v = (int)(ord($im['r'][$i]) * $f + 0.5);
            if ($v > 255) $v = 255;
            $or[$i] = chr($v); // 红
            $v = (int)(ord($im['g'][$i]) * $f + 0.5);
            if ($v > 255) $v = 255;
            $og[$i] = chr($v); // 绿
            $v = (int)(ord($im['b'][$i]) * $f + 0.5);
            if ($v > 255) $v = 255;
            $ob[$i] = chr($v); // 蓝
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 胶片颗粒：确定性哈希噪声 + 中间调权重 + 彩色比例。
function xuFilmGrain($im, $amount, $size, $roughness, $color)
{ // 徐某用坐标哈希保证每次导出一样
    if ($amount <= 0) return xuImageCopy($im); // 无需
    $k = xuClamp($amount / 100, 0, 1) * 42; // 幅度
    $block = xuClamp($size, 0.5, 4); // 粒度
    $rough = xuClamp($roughness / 100, 0, 1); // 粗糙
    $colorR = xuClamp($color / 100, 0, 1); // 彩色比例
    $step = max(1, (int)round($block * 1.5)); // 取样步长
    $n = $im['w'] * $im['h'];
    $w = $im['w']; // 尺寸
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    $roughK = 1 - $rough * 0.3; // 粗糙系数
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $x = $i % $w;
        $y = intdiv($i, $w); // 坐标
        $R = ord($im['r'][$i]);
        $G = ord($im['g'][$i]);
        $B = ord($im['b'][$i]); // 原值
        $l = (0.2126 * $R + 0.7152 * $G + 0.0722 * $B) / 255; // 亮度
        $weight = 0.35 + 0.65 * (1 - abs($l - 0.5) * 2); // 中间调权重
        $nx = (int)floor($x / $step);
        $ny = (int)floor($y / $step); // 块坐标
        $h0 = ($nx * 374761393 + $ny * 668265263 + 1337 * 2246822519) & 0xFFFFFFFF;
        $h0 = (($h0 ^ ($h0 >> 13)) * 1274126177) & 0xFFFFFFFF;
        $h0 = ($h0 ^ ($h0 >> 16)) & 0xFFFFFFFF;
        $n0 = (($h0 & 0xFFFF) / 32767.5) - 1; // 单色噪声
        $h1 = ($nx * 374761393 + $ny * 668265263 + 7331 * 2246822519) & 0xFFFFFFFF;
        $h1 = (($h1 ^ ($h1 >> 13)) * 1274126177) & 0xFFFFFFFF;
        $h1 = ($h1 ^ ($h1 >> 16)) & 0xFFFFFFFF;
        $n1 = (($h1 & 0xFFFF) / 32767.5) - 1; // 彩色噪声
        $h2 = ($nx * 374761393 + $ny * 668265263 + 4242 * 2246822519) & 0xFFFFFFFF;
        $h2 = (($h2 ^ ($h2 >> 13)) * 1274126177) & 0xFFFFFFFF;
        $h2 = ($h2 ^ ($h2 >> 16)) & 0xFFFFFFFF;
        $n2 = (($h2 & 0xFFFF) / 32767.5) - 1; // 彩色噪声
        $mono = $n0 * $k * $weight * $roughK; // 单色颗粒
        $v = (int)($R + $mono + ($n1 * $k * $weight - $mono) * $colorR + 0.5);
        if ($v < 0) $v = 0; elseif ($v > 255) $v = 255;
        $or[$i] = chr($v); // 红
        $v = (int)($G + $mono + ($n2 * $k * $weight - $mono) * $colorR + 0.5);
        if ($v < 0) $v = 0; elseif ($v > 255) $v = 255;
        $og[$i] = chr($v); // 绿
        $v = (int)($B + $mono + ($n0 * $k * $weight - $mono) * $colorR + 0.5);
        if ($v < 0) $v = 0; elseif ($v > 255) $v = 255;
        $ob[$i] = chr($v); // 蓝
    }
    return ['w' => $w, 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 场景宽容度：高光/阴影分别用幂函数压缩，再按亮度比缩放 RGB。
function xuSceneLatitude($im, $highRoom, $shadowRoom, $rolloff)
{ // 模拟负片宽容度
    $n = $im['w'] * $im['h']; // 像素数
    $div = max(1, $rolloff); // 过渡指数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $r = ord($im['r'][$i]) / 255;
        $g = ord($im['g'][$i]) / 255;
        $b = ord($im['b'][$i]) / 255; // 归一
        $l = xuLumaF($r, $g, $b); // 亮度
        $mapped = $l; // 映射值
        if ($highRoom > 0 && $l > 0.5) $mapped = 0.5 + 0.5 * pow(($l - 0.5) / 0.5, 1 / (1 + $highRoom * 0.25)); // 高光压缩
        if ($shadowRoom > 0 && $l < 0.5) $mapped = 0.5 - 0.5 * pow((0.5 - $l) / 0.5, 1 + $shadowRoom * 0.25); // 阴影提亮
        $ratio = $l > 1e-5 ? $mapped / $l : 1; // 比例
        $scaled = 1 + ($ratio - 1) / $div; // rolloff
        $or[$i] = chr(xuUnitToByte($r * $scaled));
        $og[$i] = chr(xuUnitToByte($g * $scaled));
        $ob[$i] = chr(xuUnitToByte($b * $scaled)); // 写回
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 对比遮罩：大模糊得到局部亮度，再给高光/阴影加微反差。
function xuContrastMask($im, $highlights, $shadows)
{ // 老电影常用的“局部对比”
    $n = $im['w'] * $im['h']; // 像素数
    $base = xuGaussianBlur($im, max(8, min($im['w'], $im['h']) / 18)); // 低频
    $hi = $highlights / 100;
    $sh = $shadows / 100; // 系数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $local = xuLuma709(ord($base['r'][$i]), ord($base['g'][$i]), ord($base['b'][$i])) / 255; // 局部亮度
        $highMask = xuSmoothStep(0.5, 1, $local); // 高光权重
        $delta = $hi * $highMask * 55 + $sh * (1 - $highMask) * 55; // 增量
        $or[$i] = chr(xuClampInt(ord($im['r'][$i]) + $delta, 0, 255)); // 红
        $og[$i] = chr(xuClampInt(ord($im['g'][$i]) + $delta, 0, 255)); // 绿
        $ob[$i] = chr(xuClampInt(ord($im['b'][$i]) + $delta, 0, 255)); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 光晕 Halation：模糊后高光掩膜按红 200/绿 70/蓝 25 叠加。
function xuHalation($im, $amount, $scale, $protect)
{ // Cinestill 那种红边
    $sigma = max(2, min($im['w'], $im['h']) / 90 * $scale); // 扩散
    $blur = xuGaussianBlur($im, $sigma); // 模糊
    $k = xuClamp($amount / 100, 0, 1); // 强度
    $prot = xuClamp(1 - $protect / 10, 0.15, 1); // 高光保护
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $mask = xuSmoothStep(0.55, 1, xuLuma709(ord($blur['r'][$i]), ord($blur['g'][$i]), ord($blur['b'][$i])) / 255) * $prot; // 掩膜
        $or[$i] = chr(xuClampInt(ord($im['r'][$i]) + 200 * $mask * $k, 0, 255)); // 红
        $og[$i] = chr(xuClampInt(ord($im['g'][$i]) + 70 * $mask * $k, 0, 255)); // 绿
        $ob[$i] = chr(xuClampInt(ord($im['b'][$i]) + 25 * $mask * $k, 0, 255)); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 眩光 Glare：大模糊 + 高光掩膜，三通道一起泛白。
function xuGlare($im, $amount, $threshold)
{ // 逆光镜头的味道
    $blur = xuGaussianBlur($im, max(6, min($im['w'], $im['h']) / 25)); // 大模糊
    $k = xuClamp($amount / 100, 0, 1); // 强度
    $thr = xuClamp($threshold / 100, 0, 1); // 阈值
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $mask = xuSmoothStep($thr, 1, xuLuma709(ord($blur['r'][$i]), ord($blur['g'][$i]), ord($blur['b'][$i])) / 255); // 掩膜
        $add = 255 * $mask * $k * 0.5; // 泛白
        $or[$i] = chr(xuClampInt(ord($im['r'][$i]) + $add, 0, 255)); // 红
        $og[$i] = chr(xuClampInt(ord($im['g'][$i]) + $add, 0, 255)); // 绿
        $ob[$i] = chr(xuClampInt(ord($im['b'][$i]) + $add, 0, 255)); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 柔光镜：黑柔/白柔/珠光三种色偏。
function xuDiffusion($im, $type, $strength)
{ // 徐某把黑柔放在 0 号
    $blur = xuGaussianBlur($im, max(2, min($im['w'], $im['h']) / 120)); // 模糊
    $k = xuClamp($strength / 100, 0, 1); // 强度
    if ($type === 0) {
        $tr = 1.05;
        $tg = 1.0;
        $tb = 0.94;
    } // 黑柔
    elseif ($type === 1) {
        $tr = 1.02;
        $tg = 1.02;
        $tb = 1.02;
    } // 白柔
    else {
        $tr = 1.04;
        $tg = 0.98;
        $tb = 1.06;
    } // 珠光
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $mix = $k * 0.6; // 混合比
        $or[$i] = chr(xuClampInt(ord($im['r'][$i]) * (1 - $mix) + ord($blur['r'][$i]) * $mix * $tr, 0, 255)); // 红
        $og[$i] = chr(xuClampInt(ord($im['g'][$i]) * (1 - $mix) + ord($blur['g'][$i]) * $mix * $tg, 0, 255)); // 绿
        $ob[$i] = chr(xuClampInt(ord($im['b'][$i]) * (1 - $mix) + ord($blur['b'][$i]) * $mix * $tb, 0, 255)); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// ------------------------------ 特效 ----------------------------------------

// 动感模糊：沿角度双线性采样 2*half+1 个点取均值。
function xuMotionBlur($im, $angle, $length)
{ // 徐某用最近邻，速度优先
    if ($length <= 1) return xuImageCopy($im); // 无需
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $rad = deg2rad($angle);
    $dx = cos($rad);
    $dy = sin($rad); // 方向
    $half = max(1, (int)floor($length / 2)); // 半长
    $or = str_repeat("\0", $w * $h);
    $og = str_repeat("\0", $w * $h);
    $ob = str_repeat("\0", $w * $h); // 输出
    for ($y = 0; $y < $h; $y++) { // 每行
        for ($x = 0; $x < $w; $x++) { // 每列
            $r = 0;
            $g = 0;
            $b = 0; // 累加
            for ($k = -$half; $k <= $half; $k++) { // 采样
                $sx = xuClampInt(round($x + $dx * $k), 0, $w - 1); // 坐标
                $sy = xuClampInt(round($y + $dy * $k), 0, $h - 1); // 坐标
                $j = $sy * $w + $sx; // 下标
                $r += ord($im['r'][$j]);
                $g += ord($im['g'][$j]);
                $b += ord($im['b'][$j]); // 累加
            }
            $cnt = $half * 2 + 1;
            $i = $y * $w + $x; // 数量/下标
            $or[$i] = chr((int)($r / $cnt));
            $og[$i] = chr((int)($g / $cnt));
            $ob[$i] = chr((int)($b / $cnt)); // 均值
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 径向模糊：采样数 4..24，向中心缩放。
function xuRadialBlur($im, $strength)
{ // 徐某把中心留得清楚
    if ($strength <= 0) return xuImageCopy($im); // 无需
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $cx = ($w - 1) / 2;
    $cy = ($h - 1) / 2; // 中心
    $samples = min(24, max(4, (int)$strength)); // 采样数
    $or = str_repeat("\0", $w * $h);
    $og = str_repeat("\0", $w * $h);
    $ob = str_repeat("\0", $w * $h); // 输出
    for ($y = 0; $y < $h; $y++) { // 每行
        for ($x = 0; $x < $w; $x++) { // 每列
            $r = 0;
            $g = 0;
            $b = 0; // 累加
            for ($k = 0; $k < $samples; $k++) { // 采样
                $t = 1 - ($k / $samples) * ($strength / 100); // 缩放
                $sx = xuClampInt(round($cx + ($x - $cx) * $t), 0, $w - 1); // 坐标
                $sy = xuClampInt(round($cy + ($y - $cy) * $t), 0, $h - 1); // 坐标
                $j = $sy * $w + $sx; // 下标
                $r += ord($im['r'][$j]);
                $g += ord($im['g'][$j]);
                $b += ord($im['b'][$j]); // 累加
            }
            $i = $y * $w + $x; // 下标
            $or[$i] = chr((int)($r / $samples));
            $og[$i] = chr((int)($g / $samples));
            $ob[$i] = chr((int)($b / $samples)); // 均值
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 像素化：块内求均值。
function xuPixelate($im, $block)
{ // 徐某用块均值而不是取左上角，观感更稳
    $w = $im['w'];
    $h = $im['h'];
    $b = xuClampInt($block, 2, 256); // 块大小
    $or = str_repeat("\0", $w * $h);
    $og = str_repeat("\0", $w * $h);
    $ob = str_repeat("\0", $w * $h); // 输出
    for ($by = 0; $by < $h; $by += $b) { // 逐块行
        for ($bx = 0; $bx < $w; $bx += $b) { // 逐块列
            $x1 = min($w, $bx + $b);
            $y1 = min($h, $by + $b); // 块界
            $sr = 0;
            $sg = 0;
            $sb = 0;
            $cnt = 0; // 累加
            for ($y = $by; $y < $y1; $y++) { // 块内行
                for ($x = $bx; $x < $x1; $x++) { // 块内列
                    $i = $y * $w + $x; // 下标
                    $sr += ord($im['r'][$i]);
                    $sg += ord($im['g'][$i]);
                    $sb += ord($im['b'][$i]);
                    $cnt++; // 累加
                }
            }
            $ar = (int)($sr / $cnt);
            $ag = (int)($sg / $cnt);
            $ab = (int)($sb / $cnt); // 均值
            for ($y = $by; $y < $y1; $y++) { // 写回
                for ($x = $bx; $x < $x1; $x++) { // 写回
                    $i = $y * $w + $x; // 下标
                    $or[$i] = chr($ar);
                    $og[$i] = chr($ag);
                    $ob[$i] = chr($ab); // 写入
                }
            }
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 色调分离：把 0..255 映射到 n 级。
function xuPosterize($im, $levels)
{ // 招贴画效果
    $n = xuClampInt($levels, 2, 32); // 级数
    $lut = []; // 表
    for ($i = 0; $i < 256; $i++) { // 构建
        $level = (int)round($i / 255 * ($n - 1)); // 量化
        $lut[$i] = (int)round($level / ($n - 1) * 255); // 还原字节
    }
    return xuApplyLutAll($im, $lut); // 套表
}

// 伪彩色：色相 270→0，饱和 0.85，明度随亮度上升。
function xuPseudoColor($im)
{ // 热成像风格
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $l = xuLuma709(ord($im['r'][$i]), ord($im['g'][$i]), ord($im['b'][$i])) / 255; // 亮度
        [$r, $g, $b] = xuHsvToRgb(270 - 270 * $l, 0.85, xuClamp(0.25 + $l * 0.9, 0, 1)); // HSV
        $or[$i] = chr(xuUnitToByte($r));
        $og[$i] = chr(xuUnitToByte($g));
        $ob[$i] = chr(xuUnitToByte($b)); // 写回
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// Sobel 边缘：可选把红色边缘叠加回彩图。
function xuSobel($im, $overlay, $threshold)
{ // 徐某把阈值留给叠加模式
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $gray = str_repeat("\0", $w * $h); // 灰度
    for ($i = 0, $n = $w * $h; $i < $n; $i++) { // 逐像素灰度
        $gray[$i] = chr((int)((ord($im['r'][$i]) + ord($im['g'][$i]) + ord($im['b'][$i])) / 3)); // 平均
    }
    $kx = [-1, 0, 1, -2, 0, 2, -1, 0, 1];
    $ky = [-1, -2, -1, 0, 0, 0, 1, 2, 1]; // 卷积核
    $or = str_repeat("\0", $w * $h);
    $og = str_repeat("\0", $w * $h);
    $ob = str_repeat("\0", $w * $h); // 输出
    for ($y = 0; $y < $h; $y++) { // 每行
        for ($x = 0; $x < $w; $x++) { // 每列
            $gx = 0;
            $gy = 0; // 梯度
            for ($j = -1; $j <= 1; $j++) { // 3×3
                $yy = xuClampInt($y + $j, 0, $h - 1); // 边界
                for ($k = -1; $k <= 1; $k++) { // 3×3
                    $xx = xuClampInt($x + $k, 0, $w - 1); // 边界
                    $v = ord($gray[$yy * $w + $xx]); // 灰度值
                    $idx = ($j + 1) * 3 + ($k + 1); // 核下标
                    $gx += $v * $kx[$idx];
                    $gy += $v * $ky[$idx]; // 累加
                }
            }
            $mag = xuClampInt(sqrt($gx * $gx + $gy * $gy), 0, 255); // 幅值
            $i = $y * $w + $x; // 下标
            if ($overlay) { // 叠加回彩图
                if ($mag >= $threshold) {
                    $or[$i] = chr(255);
                    $og[$i] = chr((int)(ord($im['g'][$i]) * 0.6));
                    $ob[$i] = chr((int)(ord($im['b'][$i]) * 0.6));
                } // 红色边缘
                else {
                    $or[$i] = $im['r'][$i];
                    $og[$i] = $im['g'][$i];
                    $ob[$i] = $im['b'][$i];
                } // 原样
            } else {
                $or[$i] = chr($mag);
                $og[$i] = chr($mag);
                $ob[$i] = chr($mag);
            } // 灰度边缘
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 二值化：固定阈值或隔点平均的自适应阈值。
function xuThreshold($im, $value, $adaptive)
{ // 徐某把自适应写成“隔点平均”
    $thr = (int)$value; // 阈值
    if ($adaptive) { // 自适应
        $sum = 0;
        $count = 0; // 统计
        for ($y = 0; $y < $im['h']; $y += 2) for ($x = 0; $x < $im['w']; $x += 2) {
            $i = $y * $im['w'] + $x;
            $sum += xuLuma709(ord($im['r'][$i]), ord($im['g'][$i]), ord($im['b'][$i]));
            $count++;
        } // 采样
        $thr = $count ? (int)round($sum / $count) : 128; // 平均
    }
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $g = xuLuma709(ord($im['r'][$i]), ord($im['g'][$i]), ord($im['b'][$i])); // 灰度
        $v = $g > $thr ? "\xFF" : "\x00"; // 黑白
        $or[$i] = $v;
        $og[$i] = $v;
        $ob[$i] = $v; // 三通道
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 浮雕：3×3 核 + 128 偏移。
function xuEmboss($im)
{ // 老式相册效果
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $kernel = [-2, -1, 0, -1, 1, 1, 0, 1, 2]; // 核
    $or = str_repeat("\0", $w * $h);
    $og = str_repeat("\0", $w * $h);
    $ob = str_repeat("\0", $w * $h); // 输出
    for ($y = 0; $y < $h; $y++) { // 每行
        for ($x = 0; $x < $w; $x++) { // 每列
            $sum = 0; // 卷积和
            for ($j = -1; $j <= 1; $j++) { // 3×3
                $yy = xuClampInt($y + $j, 0, $h - 1); // 边界
                for ($k = -1; $k <= 1; $k++) { // 3×3
                    $xx = xuClampInt($x + $k, 0, $w - 1); // 边界
                    $i2 = $yy * $w + $xx; // 下标
                    $sum += (ord($im['r'][$i2]) + ord($im['g'][$i2]) + ord($im['b'][$i2])) / 3 * $kernel[($j + 1) * 3 + ($k + 1)]; // 累加
                }
            }
            $v = chr(xuClampInt($sum + 128, 0, 255));
            $i = $y * $w + $x; // 值/下标
            $or[$i] = $v;
            $og[$i] = $v;
            $ob[$i] = $v; // 三通道
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 柔光：模糊后高光掩膜叠加。
function xuSoftGlow($im, $threshold, $amount, $radius)
{ // 人像柔光
    if ($amount <= 0) return xuImageCopy($im); // 无需
    $blur = xuGaussianBlur($im, max(2, $radius)); // 模糊
    $thr = xuClamp($threshold / 100, 0, 1);
    $k = xuClamp($amount / 100, 0, 1); // 参数
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $mask = xuSmoothStep($thr, 1, xuLuma709(ord($blur['r'][$i]), ord($blur['g'][$i]), ord($blur['b'][$i])) / 255); // 掩膜
        $or[$i] = chr(xuClampInt(ord($im['r'][$i]) + ord($blur['r'][$i]) * $mask * $k * 0.6, 0, 255)); // 红
        $og[$i] = chr(xuClampInt(ord($im['g'][$i]) + ord($blur['g'][$i]) * $mask * $k * 0.6, 0, 255)); // 绿
        $ob[$i] = chr(xuClampInt(ord($im['b'][$i]) + ord($blur['b'][$i]) * $mask * $k * 0.6, 0, 255)); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 双色调：按亮度在暗部色与高光色之间插值。
function xuDuotone($im, $shadowHex, $highlightHex)
{ // 徐某把颜色解析放在这里
    $sh = xuHexToRgb($shadowHex);
    $hi = xuHexToRgb($highlightHex); // 两色
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $t = xuLuma709(ord($im['r'][$i]), ord($im['g'][$i]), ord($im['b'][$i])) / 255; // 亮度
        $or[$i] = chr(xuClampInt($sh[0] + ($hi[0] - $sh[0]) * $t, 0, 255)); // 红
        $og[$i] = chr(xuClampInt($sh[1] + ($hi[1] - $sh[1]) * $t, 0, 255)); // 绿
        $ob[$i] = chr(xuClampInt($sh[2] + ($hi[2] - $sh[2]) * $t, 0, 255)); // 蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 颜色解析：#RRGGBB 或 #AARRGGBB。
function xuHexToRgb($hex)
{ // 返回三元组
    $h = ltrim((string)$hex, '#'); // 去井号
    if (strlen($h) === 8) $h = substr($h, 2); // 丢掉 alpha
    if (strlen($h) < 6) $h = str_pad($h, 6, '0'); // 补零
    return [hexdec(substr($h, 0, 2)), hexdec(substr($h, 2, 2)), hexdec(substr($h, 4, 2))]; // 解析
}

// 颜色解析（带 alpha）：返回 [r,g,b,a0..255]。
function xuHexToRgba($hex)
{ // 水印需要 alpha
    $h = ltrim((string)$hex, '#'); // 去井号
    $a = 255; // 默认不透明
    if (strlen($h) === 8) {
        $a = hexdec(substr($h, 0, 2));
        $h = substr($h, 2);
    } // 取 alpha
    if (strlen($h) < 6) $h = str_pad($h, 6, '0'); // 补零
    return [hexdec(substr($h, 0, 2)), hexdec(substr($h, 2, 2)), hexdec(substr($h, 4, 2)), $a]; // 解析
}

// 素描：灰度反相 → 大模糊 → 颜色减淡。
function xuSketch($im)
{ // 徐某用 6 像素半径，线条最像铅笔
    $n = $im['w'] * $im['h']; // 像素数
    $gray = str_repeat("\0", $n); // 灰度
    for ($i = 0; $i < $n; $i++) {
        $gray[$i] = chr(xuClampInt(xuLuma709(ord($im['r'][$i]), ord($im['g'][$i]), ord($im['b'][$i])), 0, 255));
    } // 灰度化
    $inv = str_repeat("\0", $n); // 反相
    for ($i = 0; $i < $n; $i++) $inv[$i] = chr(255 - ord($gray[$i])); // 反相
    $blur = xuGaussianBlur(['w' => $im['w'], 'h' => $im['h'], 'r' => $inv, 'g' => $inv, 'b' => $inv], 6); // 大模糊
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $g = ord($gray[$i]);
        $b = ord($blur['r'][$i]); // 灰度/模糊
        $v = $b >= 255 ? 255 : min(255, (int)(($g * 255) / (255 - $b + 1))); // 颜色减淡
        $or[$i] = chr($v);
        $og[$i] = chr($v);
        $ob[$i] = chr($v); // 三通道
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 反色。
function xuInvert($im)
{ // 负片效果
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) {
        $or[$i] = chr(255 - ord($im['r'][$i]));
        $og[$i] = chr(255 - ord($im['g'][$i]));
        $ob[$i] = chr(255 - ord($im['b'][$i]));
    } // 反相
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 特效分发：0 无 … 13 反色。
function xuApplyEffect($im, $p)
{ // 徐某按规格书的枚举顺序
    $type = (int)$p['effectType']; // 类型
    if ($type === 0) return xuImageCopy($im); // 无
    $amount = xuClamp($p['effectAmount'], 0, 100) / 100; // 强度
    switch ($type) { // 分发
        case 1:
            return xuGaussianBlur($im, max(0.5, $p['effectRadius'] * $amount * 3)); // 高斯
        case 2:
            return xuMotionBlur($im, $p['effectAngle'], max(2, (int)round($p['effectRadius'] * $amount * 4))); // 动感
        case 3:
            return xuRadialBlur($im, (int)round($p['effectAmount'])); // 径向
        case 4:
            return xuPixelate($im, max(2, (int)round($p['pixelSize']))); // 像素化
        case 5:
            return xuPosterize($im, $p['posterizeLevels']); // 色调分离
        case 6:
            return xuPseudoColor($im); // 伪彩
        case 7:
            return xuSobel($im, (bool)$p['sobelOverlay'], (int)$p['thresholdValue']); // Sobel
        case 8:
            return xuThreshold($im, (int)$p['thresholdValue'], (bool)$p['thresholdAdaptive']); // 二值
        case 9:
            return xuEmboss($im); // 浮雕
        case 10:
            return xuSoftGlow($im, $p['softGlowThreshold'], $p['effectAmount'], max(2, $p['effectRadius'])); // 柔光
        case 11:
            return xuDuotone($im, $p['duotoneShadow'], $p['duotoneHighlight']); // 双色调
        case 12:
            return xuSketch($im); // 素描
        case 13:
            return xuInvert($im); // 反色
        default:
            return xuImageCopy($im); // 其它
    }
}

// ------------------------------ 视觉工具 ------------------------------------

// 灰度化：按三整数权重加权，权重和绝对值归一。
function xuToGrayscale($im, $wr, $wg, $wb)
{ // 可正可负，满足教学演示
    $sum = max(1, abs($wr) + abs($wg) + abs($wb)); // 权重和
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $g = xuClampInt((ord($im['r'][$i]) * $wr + ord($im['g'][$i]) * $wg + ord($im['b'][$i]) * $wb) / $sum, 0, 255); // 灰度
        $or[$i] = chr($g);
        $og[$i] = chr($g);
        $ob[$i] = chr($g); // 三通道
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 均值滤波：复用盒式模糊。
function xuMeanFilter($im, $radius)
{
    return xuBoxBlur($im, max(1, (int)$radius));
} // 一行搞定

// 伽马：按通道统一查表。
function xuApplyGamma($im, $gamma)
{ // 与明暗页伽马公式一致
    if (abs($gamma - 1) < 1e-6) return xuImageCopy($im); // 无需
    $lut = []; // 表
    for ($i = 0; $i < 256; $i++) $lut[$i] = xuUnitToByte(pow($i / 255, 1 / max(0.01, $gamma))); // 构建
    return xuApplyLutAll($im, $lut); // 套表
}

// 对数变换：strength 控制混合比例。
function xuToneLog($im, $strength)
{ // 暗部提亮的经典方法
    $k = xuClamp($strength, 0.01, 1); // 强度
    $denom = log(1 + 255); // 归一
    $lut = []; // 表
    for ($i = 0; $i < 256; $i++) $lut[$i] = xuUnitToByte(xuLerp($i / 255, (log(1 + $i) / $denom * 255) / 255, $k)); // 构建
    return xuApplyLutAll($im, $lut); // 套表
}

// 分段线性拉伸：knee 控制两端的压缩区。
function xuContrastStretch($im, $param)
{ // 视觉课的经典练习
    $knee = xuClamp($param / 100, 0.05, 0.45); // 拐点
    $lut = []; // 表
    for ($i = 0; $i < 256; $i++) { // 构建
        $x = $i / 255; // 输入
        if ($x < $knee) $y = $x * 0.5; // 暗部压缩
        elseif ($x > 1 - $knee) $y = 1 - (1 - $x) * 0.5; // 亮部压缩
        else $y = 0.5 + ($x - 0.5) * 1.6; // 中间拉伸
        $lut[$i] = xuUnitToByte($y); // 写表
    }
    return xuApplyLutAll($im, $lut); // 套表
}

// CV 工具总入口：灰度 → 均值 → 伽马 → 函数变换 → 人脸。
function xuApplyCvTools($im, $p, &$faceRect)
{ // 徐某把 faceRect 传出去给前端画框
    $faceRect = null; // 初始化
    if (!$p['cvEnabled']) return $im; // 未启用
    $out = xuImageCopy($im); // 当前图
    if ($p['cvUseGray']) $out = xuToGrayscale($out, $p['grayWeightR'], $p['grayWeightG'], $p['grayWeightB']); // 灰度
    if ($p['meanRadius'] > 0) $out = xuMeanFilter($out, $p['meanRadius']); // 均值
    if (abs($p['cvGamma'] - 1) > 1e-6) $out = xuApplyGamma($out, $p['cvGamma']); // 伽马
    $fn = (int)$p['cvToneFunction']; // 函数
    if ($fn === 0) $out = xuToneLog($out, xuClamp($p['cvToneParam'] / 100, 0.01, 1)); // 对数
    elseif ($fn === 1) $out = xuInvert($out); // 反色
    elseif ($fn === 2) $out = xuContrastStretch($out, $p['cvToneParam']); // 分段线性
    elseif ($fn === 3) $out = xuPosterize($out, max(2, (int)($p['cvToneParam'] / 10))); // 色调分离
    elseif ($fn === 4) $out = xuPseudoColor($out); // 伪彩色
    if ($p['faceDetectEnabled'] || $p['faceEnhance']) { // 人脸
        $face = xuDetectLargestFace($out); // 检测
        $faceRect = $face; // 传出
        if ($p['faceEnhance'] && $face && $face['w'] > 4 && $face['h'] > 4) $out = xuEnhanceFace($out, $face); // 增强
    }
    return $out; // 返回
}

// 纯手写人脸定位：缩略图肤色掩膜 → BFS 连通域 → 面积/长宽比打分。
function xuDetectLargestFace($im)
{ // 不追求识别率，只求常见人像稳定
    $sw = min(160, $im['w']);
    $sh = min(160, $im['h']); // 缩略尺寸
    $small = xuResize($im, $sw, $sh); // 缩小
    $mask = array_fill(0, $sw * $sh, false); // 肤色掩膜
    for ($y = 0; $y < $sh; $y++) { // 每行
        for ($x = 0; $x < $sw; $x++) { // 每列
            $i = $y * $sw + $x; // 下标
            $r = ord($small['r'][$i]);
            $g = ord($small['g'][$i]);
            $b = ord($small['b'][$i]); // 颜色
            $cb = 128 - 0.168736 * $r - 0.331264 * $g + 0.5 * $b; // YCbCr Cb
            $cr = 128 + 0.5 * $r - 0.418688 * $g - 0.081312 * $b; // YCbCr Cr
            $mask[$i] = $cb >= 77 && $cb <= 127 && $cr >= 133 && $cr <= 173 && $r > 60 && $g > 30; // 肤色范围
        }
    }
    $visited = array_fill(0, $sw * $sh, false); // 访问标记
    $bestArea = 0;
    $bx = 0;
    $by = 0;
    $bw = 0;
    $bh = 0; // 最佳框
    for ($i = 0; $i < $sw * $sh; $i++) { // 遍历像素
        if (!$mask[$i] || $visited[$i]) continue; // 跳过
        $queue = [$i];
        $visited[$i] = true;
        $head = 0; // BFS 起点
        $minX = $sw;
        $minY = $sh;
        $maxX = 0;
        $maxY = 0;
        $area = 0; // 统计
        while ($head < count($queue)) { // BFS
            $cur = $queue[$head++];
            $cx = $cur % $sw;
            $cy = intdiv($cur, $sw); // 坐标
            $area++;
            $minX = min($minX, $cx);
            $maxX = max($maxX, $cx);
            $minY = min($minY, $cy);
            $maxY = max($maxY, $cy); // 更新
            for ($dy = -1; $dy <= 1; $dy++) { // 8 邻域
                for ($dx = -1; $dx <= 1; $dx++) { // 8 邻域
                    $nx = $cx + $dx;
                    $ny = $cy + $dy; // 坐标
                    if ($nx < 0 || $ny < 0 || $nx >= $sw || $ny >= $sh) continue; // 越界
                    $ni = $ny * $sw + $nx; // 下标
                    if ($mask[$ni] && !$visited[$ni]) {
                        $visited[$ni] = true;
                        $queue[] = $ni;
                    } // 入队
                }
            }
        }
        $ww = $maxX - $minX + 1;
        $hh = $maxY - $minY + 1; // 长宽
        $aspect = $ww / max(1, $hh); // 长宽比
        if ($area > $bestArea && $area > 40 && $aspect > 0.45 && $aspect < 1.3 && $hh >= $ww * 0.7) {
            $bestArea = $area;
            $bx = $minX;
            $by = $minY;
            $bw = $ww;
            $bh = $hh;
        } // 打分
    }
    if ($bestArea === 0) return null; // 没找到
    $sx = (int)($im['w'] / $sw);
    $sy = (int)($im['h'] / $sh); // 缩放比
    $fx = $bx * $sx;
    $fy = $by * $sy;
    $fw = $bw * $sx;
    $fh = $bh * $sy; // 放大
    $fx = xuClampInt($fx - $fw / 10, 0, $im['w'] - 1); // 左
    $fy = xuClampInt($fy - $fh / 10, 0, $im['h'] - 1); // 上
    $fw = xuClampInt($fw + $fw / 5, 1, $im['w'] - $fx); // 宽
    $fh = xuClampInt($fh + $fh / 5, 1, $im['h'] - $fy); // 高
    return ['x' => $fx, 'y' => $fy, 'w' => $fw, 'h' => $fh]; // 返回
}

// 人脸增强：区域轻柔降噪 + 柔光，再 85% 混回。
function xuEnhanceFace($im, $face)
{ // 徐某只做“好看”的增强，不改变结构
    $crop = xuCrop($im, $face['x'] / $im['w'], $face['y'] / $im['h'], $face['w'] / $im['w'], $face['h'] / $im['h']); // 抠脸
    $crop = xuDenoise($crop, 28, 18); // 轻柔降噪
    $crop = xuSoftGlow($crop, 45, 18, max(2, $face['w'] / 30)); // 柔光
    $ow = $face['w'];
    $oh = $face['h']; // 区域尺寸
    $or = $im['r'];
    $og = $im['g'];
    $ob = $im['b']; // 原地混合
    for ($y = 0; $y < $oh; $y++) { // 每行
        $ty = $face['y'] + $y;
        if ($ty < 0 || $ty >= $im['h']) continue; // 边界
        for ($x = 0; $x < $ow; $x++) { // 每列
            $tx = $face['x'] + $x;
            if ($tx < 0 || $tx >= $im['w']) continue; // 边界
            $pi = $y * $ow + $x;
            $di = $ty * $im['w'] + $tx; // 下标
            $or[$di] = chr(xuClampInt(ord($crop['r'][$pi]) * 0.85 + ord($or[$di]) * 0.15, 0, 255)); // 红
            $og[$di] = chr(xuClampInt(ord($crop['g'][$pi]) * 0.85 + ord($og[$di]) * 0.15, 0, 255)); // 绿
            $ob[$di] = chr(xuClampInt(ord($crop['b'][$pi]) * 0.85 + ord($ob[$di]) * 0.15, 0, 255)); // 蓝
        }
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// ------------------------------ 几何 ----------------------------------------

// 90° 旋转：turn 次顺时针；奇数尺寸交换宽高。
function xuRotateQuarter($im, $turns)
{ // 徐某用逆映射，避免越界
    $turns = ((int)$turns % 4 + 4) % 4; // 归一化
    if ($turns === 0) return xuImageCopy($im); // 不用转
    $w = $im['w'];
    $h = $im['h']; // 原尺寸
    $nw = ($turns % 2 === 1) ? $h : $w;
    $nh = ($turns % 2 === 1) ? $w : $h; // 新尺寸
    $or = str_repeat("\0", $nw * $nh);
    $og = str_repeat("\0", $nw * $nh);
    $ob = str_repeat("\0", $nw * $nh); // 输出
    for ($y = 0; $y < $nh; $y++) { // 目标行
        for ($x = 0; $x < $nw; $x++) { // 目标列
            if ($turns === 1) {
                $sx = $y;
                $sy = $h - 1 - $x;
            } // 90° 顺时针的逆映射
            elseif ($turns === 2) {
                $sx = $w - 1 - $x;
                $sy = $h - 1 - $y;
            } // 180°
            else {
                $sx = $w - 1 - $y;
                $sy = $x;
            } // 270°
            $si = $sy * $w + $sx;
            $di = $y * $nw + $x; // 下标
            $or[$di] = $im['r'][$si];
            $og[$di] = $im['g'][$si];
            $ob[$di] = $im['b'][$si]; // 复制
        }
    }
    return ['w' => $nw, 'h' => $nh, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 水平/垂直翻转。
function xuFlip($im, $flipH, $flipV)
{ // 徐某用直接映射
    if (!$flipH && !$flipV) return xuImageCopy($im); // 无需
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $or = str_repeat("\0", $w * $h);
    $og = str_repeat("\0", $w * $h);
    $ob = str_repeat("\0", $w * $h); // 输出
    for ($y = 0; $y < $h; $y++) { // 每行
        $sy = $flipV ? $h - 1 - $y : $y; // 源行
        for ($x = 0; $x < $w; $x++) { // 每列
            $sx = $flipH ? $w - 1 - $x : $x; // 源列
            $si = $sy * $w + $sx;
            $di = $y * $w + $x; // 下标
            $or[$di] = $im['r'][$si];
            $og[$di] = $im['g'][$si];
            $ob[$di] = $im['b'][$si]; // 复制
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 双线性采样：给任意角度校正用。
function xuSampleBilinear($im, $fx, $fy, &$r, &$g, &$b)
{ // 越界返回黑色
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    if ($fx < 0 || $fy < 0 || $fx > $w - 1 || $fy > $h - 1) {
        $r = 0;
        $g = 0;
        $b = 0;
        return;
    } // 界外
    $x0 = (int)floor($fx);
    $y0 = (int)floor($fy); // 左上
    $x1 = min($w - 1, $x0 + 1);
    $y1 = min($h - 1, $y0 + 1); // 右下
    $tx = $fx - $x0;
    $ty = $fy - $y0; // 小数
    $i00 = $y0 * $w + $x0;
    $i10 = $y0 * $w + $x1;
    $i01 = $y1 * $w + $x0;
    $i11 = $y1 * $w + $x1; // 四角
    $r = xuLerp(xuLerp(ord($im['r'][$i00]), ord($im['r'][$i10]), $tx), xuLerp(ord($im['r'][$i01]), ord($im['r'][$i11]), $tx), $ty); // 红
    $g = xuLerp(xuLerp(ord($im['g'][$i00]), ord($im['g'][$i10]), $tx), xuLerp(ord($im['g'][$i01]), ord($im['g'][$i11]), $tx), $ty); // 绿
    $b = xuLerp(xuLerp(ord($im['b'][$i00]), ord($im['b'][$i10]), $tx), xuLerp(ord($im['b'][$i01]), ord($im['b'][$i11]), $tx), $ty); // 蓝
}

// 任意角校正：旋转 + 按最大边缩放填满，避免黑角。
function xuStraighten($im, $deg)
{ // 徐某的“自动裁角”方案
    if (abs($deg) < 1e-6) return xuImageCopy($im); // 无需
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $a = deg2rad($deg);
    $cos = cos($a);
    $sin = sin($a); // 三角函数
    $rotW = abs($w * $cos) + abs($h * $sin); // 旋转后宽
    $rotH = abs($w * $sin) + abs($h * $cos); // 旋转后高
    $scale = max($rotW / $w, $rotH / $h); // 填满比例
    $cx = ($w - 1) / 2;
    $cy = ($h - 1) / 2; // 中心
    $or = str_repeat("\0", $w * $h);
    $og = str_repeat("\0", $w * $h);
    $ob = str_repeat("\0", $w * $h); // 输出
    for ($y = 0; $y < $h; $y++) { // 每行
        for ($x = 0; $x < $w; $x++) { // 每列
            $dx = ($x - $cx) / $scale;
            $dy = ($y - $cy) / $scale; // 缩放后的目标偏移
            $sx = $cx + $cos * $dx + $sin * $dy; // 逆旋转 x
            $sy = $cy - $sin * $dx + $cos * $dy; // 逆旋转 y
            xuSampleBilinear($im, $sx, $sy, $r, $g, $b); // 采样
            $i = $y * $w + $x; // 下标
            $or[$i] = chr(xuClampInt($r, 0, 255));
            $og[$i] = chr(xuClampInt($g, 0, 255));
            $ob[$i] = chr(xuClampInt($b, 0, 255)); // 写入
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 归一化裁剪：x/y/w/h 都是 0..1。
function xuCrop($im, $x, $y, $cw, $ch)
{ // 几何页的核心
    $x = xuClamp($x, 0, 0.999);
    $y = xuClamp($y, 0, 0.999); // 起点
    $cw = xuClamp($cw, 0.001, 1 - $x);
    $ch = xuClamp($ch, 0.001, 1 - $y); // 宽高
    $sx = xuClampInt(round($x * $im['w']), 0, $im['w'] - 1); // 像素起点
    $sy = xuClampInt(round($y * $im['h']), 0, $im['h'] - 1); // 像素起点
    $sw = xuClampInt(round($cw * $im['w']), 1, $im['w'] - $sx); // 像素宽
    $sh = xuClampInt(round($ch * $im['h']), 1, $im['h'] - $sy); // 像素高
    $or = str_repeat("\0", $sw * $sh);
    $og = str_repeat("\0", $sw * $sh);
    $ob = str_repeat("\0", $sw * $sh); // 输出
    for ($yy = 0; $yy < $sh; $yy++) { // 新行
        $src = ($sy + $yy) * $im['w'] + $sx; // 源行起点
        $dst = $yy * $sw; // 目标行起点
        for ($xx = 0; $xx < $sw; $xx++) { // 新列
            $or[$dst + $xx] = $im['r'][$src + $xx];
            $og[$dst + $xx] = $im['g'][$src + $xx];
            $ob[$dst + $xx] = $im['b'][$src + $xx]; // 复制
        }
    }
    return ['w' => $sw, 'h' => $sh, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// 双线性缩放：预览与导出都用它。
function xuResize($im, $nw, $nh)
{ // 徐某手写，避免依赖 GD 的插值细节
    $nw = max(1, (int)$nw);
    $nh = max(1, (int)$nh); // 目标尺寸
    if ($nw === $im['w'] && $nh === $im['h']) return xuImageCopy($im); // 不用缩放
    $w = $im['w'];
    $h = $im['h']; // 原尺寸
    $or = str_repeat("\0", $nw * $nh);
    $og = str_repeat("\0", $nw * $nh);
    $ob = str_repeat("\0", $nw * $nh); // 输出
    for ($y = 0; $y < $nh; $y++) { // 目标行
        $fy = ($nh > 1) ? $y * ($h - 1) / ($nh - 1) : 0; // 源 y
        for ($x = 0; $x < $nw; $x++) { // 目标列
            $fx = ($nw > 1) ? $x * ($w - 1) / ($nw - 1) : 0; // 源 x
            xuSampleBilinear($im, $fx, $fy, $r, $g, $b); // 采样
            $i = $y * $nw + $x; // 下标
            $or[$i] = chr(xuClampInt($r, 0, 255));
            $og[$i] = chr(xuClampInt($g, 0, 255));
            $ob[$i] = chr(xuClampInt($b, 0, 255)); // 写入
        }
    }
    return ['w' => $nw, 'h' => $nh, 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// ------------------------------ 色彩空间 ------------------------------------

// 目标色彩空间矩阵：sRGB→XYZ 与 XYZ→目标 的逆矩阵、伽马。
function xuColorSpaceMatrices($name)
{ // 徐某按 IEC/Adobe 标准矩阵抄录
    $srgbToXyz = [[0.4124564, 0.3575761, 0.1804375], [0.2126729, 0.7151522, 0.0721750], [0.0193339, 0.1191920, 0.9503041]]; // sRGB
    if ($name === 'AdobeRGB') { // AdobeRGB
        return [[[0.5767309, 0.1855540, 0.1881852], [0.2973769, 0.6273491, 0.0752741], [0.0270343, 0.0706872, 0.9911085]], // 正矩阵
            [[2.0413690, -0.5649464, -0.3446944], [-0.9692660, 1.8760108, 0.0415560], [0.0134474, -0.1183897, 1.0154096]], 2.19921875]; // 逆/伽马
    }
    if ($name === 'ProPhoto') { // ProPhoto（D50，转到 D65）
        return [[[0.7976749, 0.1351917, 0.0313534], [0.2880402, 0.7118741, 0.0000857], [0.0, 0.0, 0.8252100]], // 正矩阵
            [[1.3459433, -0.2556075, -0.0511118], [-0.5445989, 1.5081673, 0.0205351], [0.0, 0.0, 1.2118128]], 1.8]; // 逆/伽马
    }
    if ($name === 'DisplayP3') { // Display P3
        return [[[0.4865709, 0.2656677, 0.1982173], [0.2289746, 0.6917385, 0.0792869], [0.0, 0.0451134, 1.0439444]], // 正矩阵
            [[2.4934969, -0.9313836, -0.4027108], [-0.8294890, 1.7626641, 0.0236247], [0.0358458, -0.0761724, 0.9568845]], 2.2]; // 逆/伽马
    }
    if ($name === 'Rec2020') { // Rec.2020
        return [[[0.6369580, 0.1446169, 0.1688810], [0.2627002, 0.6779981, 0.0593017], [0.0, 0.0280727, 1.0609851]], // 正矩阵
            [[1.7166512, -0.3556708, -0.2533663], [-0.6666844, 1.6164812, 0.0157685], [0.0176399, -0.0427706, 0.9421031]], 2.2]; // 逆/伽马
    }
    return [$srgbToXyz, [[3.2404542, -1.5371385, -0.4985314], [-0.9692660, 1.8760108, 0.0415560], [0.0556434, -0.2040259, 1.0572252]], 2.4]; // sRGB
}

// 色彩空间转换：sRGB→XYZ→目标 RGB，按目标伽马编码。
function xuConvertColorSpace($im, $name)
{ // 导出前的最后一步
    if (!$name || strcasecmp($name, 'sRGB') === 0) return xuImageCopy($im); // 不用转
    [$toXyz, $fromXyz, $gamma] = xuColorSpaceMatrices($name); // 取矩阵
    $srgbToXyz = [[0.4124564, 0.3575761, 0.1804375], [0.2126729, 0.7151522, 0.0721750], [0.0193339, 0.1191920, 0.9503041]]; // sRGB 正矩阵
    $xyzToSrgb = [[3.2404542, -1.5371385, -0.4985314], [-0.9692660, 1.8760108, 0.0415560], [0.0556434, -0.2040259, 1.0572252]]; // 一般用不到，留着对照
    $n = $im['w'] * $im['h']; // 像素数
    $or = str_repeat("\0", $n);
    $og = str_repeat("\0", $n);
    $ob = str_repeat("\0", $n); // 输出
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $r = xuSrgbToLinear(ord($im['r'][$i]) / 255);
        $g = xuSrgbToLinear(ord($im['g'][$i]) / 255);
        $b = xuSrgbToLinear(ord($im['b'][$i]) / 255); // 线性
        $X = $srgbToXyz[0][0] * $r + $srgbToXyz[0][1] * $g + $srgbToXyz[0][2] * $b; // X
        $Y = $srgbToXyz[1][0] * $r + $srgbToXyz[1][1] * $g + $srgbToXyz[1][2] * $b; // Y
        $Z = $srgbToXyz[2][0] * $r + $srgbToXyz[2][1] * $g + $srgbToXyz[2][2] * $b; // Z
        $rr = $fromXyz[0][0] * $X + $fromXyz[0][1] * $Y + $fromXyz[0][2] * $Z; // 目标红
        $gg = $fromXyz[1][0] * $X + $fromXyz[1][1] * $Y + $fromXyz[1][2] * $Z; // 目标绿
        $bb = $fromXyz[2][0] * $X + $fromXyz[2][1] * $Y + $fromXyz[2][2] * $Z; // 目标蓝
        $or[$i] = chr(xuClampInt(pow(xuClamp($rr, 0, 1), 1 / $gamma) * 255, 0, 255)); // 编码红
        $og[$i] = chr(xuClampInt(pow(xuClamp($gg, 0, 1), 1 / $gamma) * 255, 0, 255)); // 编码绿
        $ob[$i] = chr(xuClampInt(pow(xuClamp($bb, 0, 1), 1 / $gamma) * 255, 0, 255)); // 编码蓝
    }
    return ['w' => $im['w'], 'h' => $im['h'], 'r' => $or, 'g' => $og, 'b' => $ob]; // 返回
}

// ------------------------------ 水印 ----------------------------------------

// 把字体族解析成 Windows 字体文件；找不到返回 null。
function xuResolveFontPath($family)
{ // 只读系统字体，不写任何系统目录
    $map = ['Microsoft YaHei' => 'msyh.ttc', 'Microsoft YaHei UI' => 'msyh.ttc', // 雅黑
        'SimHei' => 'simhei.ttf', 'SimSun' => 'simsun.ttc', 'KaiTi' => 'simkai.ttf', // 中文字体
        'Arial' => 'arial.ttf', 'Segoe UI' => 'segoeui.ttf', 'Times New Roman' => 'times.ttf']; // 西文字体
    $dir = getenv('WINDIR') ?: 'C:\\Windows'; // Windows 目录
    if (isset($map[$family])) { // 有映射
        $p = $dir . '\\Fonts\\' . $map[$family]; // 路径
        if (is_file($p)) return $p; // 找到就返回
    }
    foreach ($map as $file) { // 兜底找任意可用字体
        $p = $dir . '\\Fonts\\' . $file; // 路径
        if (is_file($p)) return $p; // 找到就返回
    }
    return null; // 没有字体
}

// 水印：文字或图片，九宫格/平铺，旋转、边距、透明度。
function xuApplyWatermark($im, $p)
{ // 徐某把字形交给 GD，位置与透明度自己算
    if (!$p['wmEnabled']) return $im; // 未启用
    $hasText = trim((string)$p['wmText']) !== ''; // 有文字
    $wmPath = (string)$p['wmImagePath']; // 图片路径
    $wmImage = null; // 图片水印
    if ($wmPath !== '' && is_file($wmPath)) { // 文件存在
        $raw = @file_get_contents($wmPath); // 读取
        if ($raw !== false) $wmImage = @imagecreatefromstring($raw); // 解码
    }
    if (!$hasText && !$wmImage) return $im; // 没内容
    $gd = xuPlanarToGd($im); // 转 GD 画布
    if (!$gd) return $im; // 转换失败
    imagealphablending($gd, true); // 开启混合
    $w = imagesx($gd);
    $h = imagesy($gd); // 尺寸
    $short = max(1, min($w, $h)); // 短边
    $margin = (int)($p['wmMargin'] / 100 * $short); // 边距
    $opacity = xuClamp($p['wmOpacity'] / 100, 0, 1); // 不透明度
    if ($hasText) { // 文字水印
        $size = max(6, $short * $p['wmSize'] / 100); // 字号
        $font = xuResolveFontPath($p['wmFontFamily']); // 字体
        [$cr, $cg, $cb, $ca] = xuHexToRgba($p['wmColor']); // 颜色
        $alpha = xuClampInt(127 - 127 * $opacity * ($ca / 255), 0, 127); // GD 的 alpha
        $color = imagecolorallocatealpha($gd, $cr, $cg, $cb, $alpha); // 分配颜色
        if ($font && function_exists('imagettftext')) { // 有 FreeType
            $bbox = imagettfbbox($size, 0, $font, $p['wmText']); // 量文字
            $tw = max(1, max($bbox[2], $bbox[4]) - min($bbox[0], $bbox[6])); // 宽
            $th = max(1, max($bbox[1], $bbox[3]) - min($bbox[5], $bbox[7])); // 高
            if ($p['wmTile'] || (int)$p['wmPosition'] === 9) { // 平铺
                $stepX = (int)$tw + (int)($short / 18); // 水平步长
                $stepY = (int)$th * 3; // 垂直步长
                for ($gy = -$h; $gy <= $h * 2; $gy += $stepY) { // 逐行
                    for ($gx = -$w; $gx <= $w * 2; $gx += $stepX) { // 逐列
                        imagettftext($gd, $size, -$p['wmRotation'], $gx, $gy, $color, $font, $p['wmText']); // 绘制
                    }
                }
            } else { // 单点
                [$px, $py] = xuWatermarkPosition($p['wmPosition'], $w, $h, $tw, $th, $margin); // 计算位置
                imagettftext($gd, $size, -$p['wmRotation'], $px, $py + $th, $color, $font, $p['wmText']); // 绘制
            }
        } else { // 没有字体，用内置 ASCII 字体
            $str = preg_replace('/[^\x20-\x7E]/', '?', $p['wmText']); // 只留 ASCII
            $tw = imagefontwidth(5) * strlen($str);
            $th = imagefontheight(5); // 尺寸
            [$px, $py] = xuWatermarkPosition($p['wmPosition'], $w, $h, $tw, $th, $margin); // 位置
            imagestring($gd, 5, $px, $py, $str, $color); // 绘制
        }
    }
    if ($wmImage) { // 图片水印
        $iw = imagesx($wmImage);
        $ih = imagesy($wmImage); // 原尺寸
        $tw = max(8, (int)($w * $p['wmImageScale'] / 100)); // 目标宽
        $th = max(1, (int)($ih * $tw / max(1, $iw))); // 目标高
        $scaled = imagecreatetruecolor($tw, $th); // 新画布
        imagealphablending($scaled, false);
        imagesavealpha($scaled, true); // 保留透明
        $trans = imagecolorallocatealpha($scaled, 0, 0, 0, 127); // 透明底
        imagefilledrectangle($scaled, 0, 0, $tw, $th, $trans); // 填透明
        imagecopyresampled($scaled, $wmImage, 0, 0, 0, 0, $tw, $th, $iw, $ih); // 缩放
        if ($p['wmTile'] || (int)$p['wmPosition'] === 9) { // 平铺图片
            $stepX = $tw + (int)($short / 18);
            $stepY = $th * 2; // 步长
            for ($gy = 0; $gy < $h; $gy += $stepY) for ($gx = 0; $gx < $w; $gx += $stepX) imagecopy($gd, $scaled, $gx, $gy, 0, 0, $tw, $th); // 逐块
        } else { // 单点
            [$px, $py] = xuWatermarkPosition($p['wmPosition'], $w, $h, $tw, $th, $margin); // 位置
            imagecopy($gd, $scaled, $px, $py, 0, 0, $tw, $th); // 合成
        }
        imagedestroy($scaled); // 释放
    }
    $out = xuGdToPlanar($gd); // 转回平面图
    imagedestroy($gd); // 释放
    if ($wmImage) imagedestroy($wmImage); // 释放水印图
    return $out; // 返回
}

// 九宫格位置：返回文字左上角坐标（pos 0..8）。
function xuWatermarkPosition($pos, $w, $h, $tw, $th, $margin)
{ // 徐某按矩阵排
    $pos = xuClampInt($pos, 0, 8); // 限制
    $col = $pos % 3;
    $row = (int)floor($pos / 3); // 列/行
    $x = $col === 0 ? $margin : ($col === 1 ? ($w - $tw) / 2 : $w - $tw - $margin); // 横向
    $y = $row === 0 ? $margin : ($row === 1 ? ($h - $th) / 2 : $h - $th - $margin); // 纵向
    return [(int)max(0, $x), (int)max(0, $y)]; // 返回
}

// ------------------------------ 直方图 --------------------------------------

// 直方图：RGB + 亮度四条 256 桶。
function xuHistogram($im)
{ // 前端右侧曲线区直接画
    $r = array_fill(0, 256, 0);
    $g = array_fill(0, 256, 0);
    $b = array_fill(0, 256, 0);
    $l = array_fill(0, 256, 0); // 四条
    $n = $im['w'] * $im['h']; // 像素数
    for ($i = 0; $i < $n; $i++) { // 逐像素
        $R = ord($im['r'][$i]);
        $G = ord($im['g'][$i]);
        $B = ord($im['b'][$i]); // 三通道
        $r[$R]++;
        $g[$G]++;
        $b[$B]++; // 计数
        $l[xuClampInt(xuLuma709($R, $G, $B), 0, 255)]++; // 亮度
    }
    return ['r' => $r, 'g' => $g, 'b' => $b, 'l' => $l]; // 返回
}
