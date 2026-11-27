<?php
// =============================================================================
// xu_engine.php —— 光影工坊 XuVision Studio 的渲染流水线（PHP 8 + GD）
// 作者：徐某
// 说明：预览与导出共用同一条流水线，顺序严格按规格书：
//       几何 → 白平衡 → 曝光 → 胶片/空间效果 → 明暗/曲线 → 颜色 → 细节
//       → 特效 → 视觉工具 → 颗粒 → 水印 → 色彩空间 → 缩放。
//       另外提供 33³ .cube LUT 的烘焙与导出。
// =============================================================================

// 几何阶段：90° 旋转、翻转、任意角校正、裁剪。
function xuGeometryStage($im, $p)
{ // 徐某把几何放最前面，后面的参数都按新画布算
    $out = $im; // 当前图
    if ((int)$p['quarterTurns'] % 4 !== 0) $out = xuRotateQuarter($out, (int)$p['quarterTurns']); // 90°
    if ($p['flipH'] || $p['flipV']) $out = xuFlip($out, (bool)$p['flipH'], (bool)$p['flipV']); // 翻转
    if (abs($p['straighten']) > 1e-6) $out = xuStraighten($out, $p['straighten']); // 任意角
    if ($p['cropEnabled']) $out = xuCrop($out, $p['cropX'], $p['cropY'], $p['cropW'], $p['cropH']); // 裁剪
    return $out; // 返回
}

// 明暗/胶片/颜色/细节阶段：这是最长的一段。
function xuAdjustStage($im, $p)
{ // 徐某按原作顺序逐条调用
    $out = $im; // 当前图
    if ($p['wbEnabled']) $out = xuApplyWhiteBalance($out, $p['temperature'], $p['tint'], $p['wbShiftR'], $p['wbShiftG'], $p['wbShiftB']); // 白平衡
    if (abs($p['exposure']) > 1e-6) $out = xuApplyExposure($out, $p['exposure']); // 曝光
    $out = xuApplyFilm($out, $p); // 胶片
    if ($p['sceneLatitudeEnabled']) $out = xuSceneLatitude($out, $p['sceneHighRoom'], $p['sceneShadowRoom'], $p['sceneRolloff']); // 宽容度
    if ($p['lensBlur'] > 0) $out = xuGaussianBlur($out, max(0.4, $p['lensBlur'] * 0.15)); // 镜头柔化
    if ($p['contrastMaskEnabled']) $out = xuContrastMask($out, $p['contrastMaskHighlights'], $p['contrastMaskShadows']); // 对比遮罩
    if ($p['halationEnabled']) $out = xuHalation($out, $p['halationAmount'], $p['halationScale'], $p['halationProtect']); // 光晕
    if ($p['glareEnabled']) $out = xuGlare($out, $p['glareAmount'], $p['glareThreshold']); // 眩光
    if ($p['diffusionEnabled']) $out = xuDiffusion($out, (int)$p['diffusionType'], $p['diffusionStrength']); // 柔光镜
    $out = xuApplyBrightnessContrast($out, $p['brightness'], $p['contrast']); // 亮度对比
    $out = xuApplyHighlightsShadows($out, $p['highlights'], $p['shadows']); // 高光阴影
    $out = xuApplyToneLuts($out, $p); // 黑白场/伽马/曲线
    $out = xuApplyColorAdjust($out, $p['saturation'], $p['vibrance'], $p['hueShift']); // 饱和度/色相
    $out = xuApplyHslBands($out, $p['hsl']); // 八色区
    $out = xuApplyColorBalance($out, $p['colorBalanceShadow'], $p['colorBalanceMid'], $p['colorBalanceHigh']); // 三色调
    if ($p['splitToneEnabled']) $out = xuApplySplitTone($out, $p['splitShadowHue'], $p['splitShadowSat'], $p['splitHighlightHue'], $p['splitHighlightSat'], $p['splitBalance']); // 分离色调
    if (abs($p['dehaze']) > 1e-6) $out = xuDehaze($out, $p['dehaze']); // 去雾
    if (abs($p['clarity']) > 1e-6) $out = xuUnsharpMask($out, max(3, min($out['w'], $out['h']) / 60), $p['clarity'] / 100 * 0.9, 0); // 清晰度
    if (abs($p['texture']) > 1e-6) $out = xuUnsharpMask($out, 1.2, $p['texture'] / 100, 0); // 纹理
    if ($p['sharpenAmount'] > 0) $out = xuUnsharpMask($out, $p['sharpenRadius'], $p['sharpenAmount'] / 100 * 1.5, $p['sharpenThreshold']); // 锐化
    if ($p['denoiseLuma'] > 0 || $p['denoiseChroma'] > 0) $out = xuDenoise($out, $p['denoiseLuma'], $p['denoiseChroma']); // 降噪
    if ($p['vignetteEnabled'] && abs($p['vignetteAmount']) > 1e-6) $out = xuVignette($out, $p['vignetteAmount'], $p['vignetteMidpoint'], $p['vignetteFeather']); // 暗角
    return $out; // 返回
}

// 完整流水线：预览与导出共用。
function xuRenderPipeline($source, $p, &$faceRect = null)
{ // 返回平面图像
    $faceRect = null; // 初始化
    $out = xuGeometryStage($source, $p); // 1 几何
    $out = xuAdjustStage($out, $p); // 2 明暗/胶片/颜色/细节
    $out = xuApplyEffect($out, $p); // 3 特效
    $out = xuApplyCvTools($out, $p, $faceRect); // 4 视觉工具
    if ($p['grainEnabled']) $out = xuFilmGrain($out, $p['grainAmount'], $p['grainSize'], $p['grainRoughness'], $p['grainColor']); // 5 颗粒
    $out = xuApplyWatermark($out, $p); // 6 水印
    if (!empty($p['colorSpace']) && strcasecmp($p['colorSpace'], 'sRGB') !== 0) $out = xuConvertColorSpace($out, $p['colorSpace']); // 7 色彩空间
    if ($p['resizeEnabled']) { // 8 缩放
        $tw = (int)$p['resizeWidth'];
        $th = (int)$p['resizeHeight']; // 目标
        if ($p['resizeKeepAspect']) { // 保持比例
            if ($tw > 0 && $th <= 0) $th = (int)round($out['h'] * $tw / $out['w']); // 按宽算高
            elseif ($th > 0 && $tw <= 0) $tw = (int)round($out['w'] * $th / $out['h']); // 按高算宽
            elseif ($tw > 0 && $th > 0) $th = (int)round($out['h'] * $tw / $out['w']); // 以宽为准
        }
        if ($tw <= 0) $tw = $out['w']; // 缺省宽
        if ($th <= 0) $th = $out['h']; // 缺省高
        if ($tw !== $out['w'] || $th !== $out['h']) $out = xuResize($out, $tw, $th); // 缩放
    }
    return $out; // 返回
}

// 预览：先按长边缩小源图，再跑同一条流水线，保证所见即所得。
function xuRenderPreview($source, $p, $maxEdge, &$faceRect = null)
{ // 返回结果数组
    $t0 = microtime(true); // 开始计时
    $w = $source['w'];
    $h = $source['h']; // 原尺寸
    $long = max($w, $h); // 长边
    $work = $source; // 工作图
    if ($maxEdge > 0 && $long > $maxEdge) { // 需要缩小
        $scale = $maxEdge / $long; // 比例
        $work = xuResize($source, max(1, (int)round($w * $scale)), max(1, (int)round($h * $scale))); // 缩放
    }
    $out = xuRenderPipeline($work, $p, $faceRect); // 跑管线
    return ['image' => $out, 'elapsed' => (microtime(true) - $t0) * 1000]; // 返回
}

// 导出：原图跑完整管线。
function xuRenderFull($source, $p, &$faceRect = null)
{ // 返回结果数组
    $t0 = microtime(true); // 开始计时
    $out = xuRenderPipeline($source, $p, $faceRect); // 跑管线
    return ['image' => $out, 'elapsed' => (microtime(true) - $t0) * 1000]; // 返回
}

// 为 LUT 烘焙准备的参数：关掉所有空间效果，只保留逐像素色彩变换。
function xuParamsForLut($p)
{ // 徐某严格照 C# 版的做法
    $q = $p; // 复制
    $q['quarterTurns'] = 0;
    $q['straighten'] = 0;
    $q['flipH'] = false;
    $q['flipV'] = false; // 几何
    $q['cropEnabled'] = false;
    $q['resizeEnabled'] = false; // 裁剪/缩放
    $q['grainEnabled'] = false;
    $q['halationEnabled'] = false;
    $q['glareEnabled'] = false; // 颗粒/光晕/眩光
    $q['diffusionEnabled'] = false;
    $q['contrastMaskEnabled'] = false;
    $q['sceneLatitudeEnabled'] = false; // 空间
    $q['vignetteEnabled'] = false;
    $q['lensBlur'] = 0.0; // 暗角/柔化
    $q['sharpenAmount'] = 0.0;
    $q['denoiseLuma'] = 0.0;
    $q['denoiseChroma'] = 0.0; // 锐化/降噪
    $q['clarity'] = 0.0;
    $q['texture'] = 0.0;
    $q['dehaze'] = 0.0; // 细节
    $q['wmEnabled'] = false;
    $q['effectType'] = 0;
    $q['cvEnabled'] = false; // 水印/特效/CV
    $q['colorSpace'] = 'sRGB'; // 保持 sRGB
    return $q; // 返回
}

// 烘焙 33³ .cube：把中性色网格喂给管线，读回每个格点的输出。
function xuBakeCubeString($p, $size = 33)
{ // 返回 .cube 文本
    $n = xuClampInt($size, 2, 64); // 边长
    $q = xuParamsForLut($p); // 只留逐像素
    $w = $n * $n;
    $h = $n; // 网格图尺寸
    $r = str_repeat("\0", $w * $h);
    $g = str_repeat("\0", $w * $h);
    $b = str_repeat("\0", $w * $h); // 三平面
    for ($bb = 0; $bb < $n; $bb++) { // 蓝
        for ($gg = 0; $gg < $n; $gg++) { // 绿
            for ($rr = 0; $rr < $n; $rr++) { // 红
                $x = $bb * $n + $rr;
                $y = $gg; // 网格坐标
                $i = $y * $w + $x; // 下标
                $r[$i] = chr((int)round(255 * $rr / ($n - 1))); // 红
                $g[$i] = chr((int)round(255 * $gg / ($n - 1))); // 绿
                $b[$i] = chr((int)round(255 * $bb / ($n - 1))); // 蓝
            }
        }
    }
    $grid = ['w' => $w, 'h' => $h, 'r' => $r, 'g' => $g, 'b' => $b]; // 网格图
    $rendered = xuRenderPipeline($grid, $q); // 跑管线
    $sb = "TITLE \"XuVision Studio LUT\"\r\n"; // 标题
    $sb .= "LUT_3D_SIZE " . $n . "\r\n"; // 尺寸
    $sb .= "DOMAIN_MIN 0.0 0.0 0.0\r\n"; // 输入下限
    $sb .= "DOMAIN_MAX 1.0 1.0 1.0\r\n"; // 输入上限
    for ($bb = 0; $bb < $n; $bb++) { // 蓝
        for ($gg = 0; $gg < $n; $gg++) { // 绿
            for ($rr = 0; $rr < $n; $rr++) { // 红（变化最快）
                $x = $bb * $n + $rr;
                $y = $gg; // 坐标
                $i = $y * $w + $x; // 下标
                $sb .= sprintf("%.6f %.6f %.6f\r\n", ord($rendered['r'][$i]) / 255, ord($rendered['g'][$i]) / 255, ord($rendered['b'][$i]) / 255); // 一行
            }
        }
    }
    return $sb; // 返回文本
}

// 预览用的 JPEG data URL：前端直接塞进 img/canvas。
function xuPlanarToDataUrl($im, $quality = 90)
{ // 返回 data:image/jpeg;base64,…
    $bytes = xuEncodeViaGd($im, 'jpg', $quality); // 编码
    if ($bytes === false) return ''; // 失败
    return 'data:image/jpeg;base64,' . base64_encode($bytes); // 包装
}
