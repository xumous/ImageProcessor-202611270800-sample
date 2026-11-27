// =============================================================================
// xu_core.js —— 微信小程序版的全部图像算法与资料库
// 作者：徐某
// 说明：这里不依赖任何第三方库，所有像素算法都是手写的；
//       输入是 Canvas 2D 的 ImageData.data（RGBA 连续数组），
//       输出同尺寸的新数组。徐某把“参数表 → 像素”的每一步都写成独立函数，
//       既方便对照 C#/Qt 参考实现，也方便在小程序里按需调用。
// =============================================================================

// ------------------------------ 基础数学 ------------------------------------

// 数值钳制：把 v 限制在 [lo, hi]。
function clamp(v, lo, hi) {
    return v < lo ? lo : (v > hi ? hi : v); // 两个三目运算符，徐某最常用的保护
}

// 整数钳制。
function clampInt(v, lo, hi) {
    return v < lo ? lo : (v > hi ? hi : v); // 同上
}

// 线性插值：t=0 得 a，t=1 得 b。
function lerp(a, b, t) {
    return a + (b - a) * t; // 标准公式
}

// 平滑阶梯：在 [e0,e1] 内把 0 平滑过渡到 1。
function smoothStep(e0, e1, x) {
    const t = clamp((x - e0) / (e1 - e0), 0, 1); // 归一化并钳制
    return t * t * (3 - 2 * t); // 三次多项式
}

// 0..1 转 0..255 字节。
function unitToByte(v) {
    return clampInt(Math.round(clamp(v, 0, 1) * 255), 0, 255); // 先钳再取整
}

// sRGB 解码到线性光。
function srgbToLinear(v) {
    return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); // 分段公式
}

// 线性光编码回 sRGB。
function linearToSrgb(v) {
    return v <= 0.0031308 ? v * 12.92 : 1.055 * Math.pow(v, 1 / 2.4) - 0.055; // 分段公式
}

// Rec.709 亮度（0..255 输入）。
function luma709(r, g, b) {
    return 0.2126 * r + 0.7152 * g + 0.0722 * b; // 人眼对绿最敏感
}

// Rec.709 亮度（0..1 输入）。
function luma709f(r, g, b) {
    return 0.2126 * r + 0.7152 * g + 0.0722 * b; // 同式
}

// 色温转近似 RGB（Tanner Helland 经典近似）。
function kelvinToRgb(kelvin) {
    const k = clamp(kelvin, 1000, 40000) / 100; // 缩到百位
    let r = 255, g = 255, b = 255;              // 初值
    if (k <= 66) {                              // 低温段
        r = 255;                                  // 红满值
        g = 99.4708025861 * Math.log(k) - 161.1195681661; // 绿
        b = k <= 19 ? 0 : 138.5177312231 * Math.log(k - 10) - 305.0447927307; // 蓝
    } else {                                    // 高温段
        r = 329.698727446 * Math.pow(k - 60, -0.1332047592); // 红
        g = 288.1221695283 * Math.pow(k - 60, -0.0755148492); // 绿
        b = 255;                                  // 蓝满值
    }
    return [clamp(r, 0, 255) / 255, clamp(g, 0, 255) / 255, clamp(b, 0, 255) / 255]; // 归一化
}

// RGB(0..1) 转 HSV：h 0..360，s/v 0..1。
function rgbToHsv(r, g, b) {
    const maxV = Math.max(r, Math.max(g, b)); // 最大通道
    const minV = Math.min(r, Math.min(g, b)); // 最小通道
    const delta = maxV - minV;                // 色差
    const v = maxV;                           // 明度
    const s = maxV <= 1e-9 ? 0 : delta / maxV; // 饱和
    let h = 0;                                // 色相
    if (delta > 1e-9) {                       // 非灰
        if (maxV === r) h = 60 * (((g - b) / delta) % 6);        // 红区
        else if (maxV === g) h = 60 * ((b - r) / delta + 2);     // 绿区
        else h = 60 * ((r - g) / delta + 4);                     // 蓝区
        if (h < 0) h += 360;                    // 负角度修正
    }
    return [h, s, v];                         // 返回
}

// HSV 转 RGB(0..1)。
function hsvToRgb(h, s, v) {
    h = ((h % 360) + 360) % 360;              // 归一化
    const c = v * s;                          // 色度
    const x = c * (1 - Math.abs((h / 60) % 2 - 1)); // 中间分量
    const m = v - c;                          // 提亮偏移
    let r = 0, g = 0, b = 0;                  // 临时通道
    if (h < 60) {
        r = c;
        g = x;
        b = 0;
    }      // 红→黄
    else if (h < 120) {
        r = x;
        g = c;
        b = 0;
    }// 黄→绿
    else if (h < 180) {
        r = 0;
        g = c;
        b = x;
    }// 绿→青
    else if (h < 240) {
        r = 0;
        g = x;
        b = c;
    }// 青→蓝
    else if (h < 300) {
        r = x;
        g = 0;
        b = c;
    }// 蓝→洋红
    else {
        r = c;
        g = 0;
        b = x;
    }             // 洋红→红
    return [r + m, g + m, b + m];             // 加偏移
}

// 确定性哈希噪声：胶片颗粒用。
function noiseHash(x, y, seed) {
    let v = (x * 374761393 + y * 668265263 + seed * 2246822519) >>> 0; // 混合坐标
    v = Math.imul(v ^ (v >>> 13), 1274126177) >>> 0;                   // 混淆
    v ^= v >>> 16;                                                       // 再混淆
    return ((v & 0xFFFF) / 32767.5) - 1;                                 // -1..1
}

// ------------------------------ 参数与资料 ----------------------------------

// 默认参数表：字段与 C#/Qt 版一一对应，只是嵌套写法更贴近 JS。
function defaultParams() {
    return {
        quarterTurns: 0, straighten: 0, flipH: false, flipV: false, // 几何
        cropEnabled: false, cropX: 0, cropY: 0, cropW: 1, cropH: 1, // 裁剪
        temperature: 6500, tint: 0, wbEnabled: true,                // 白平衡
        wbShiftR: 0, wbShiftG: 0, wbShiftB: 0,                      // RGB 微调
        exposure: 0, contrast: 0, highlights: 0, shadows: 0,        // 明暗
        whites: 0, blacks: 0, brightness: 0, gamma: 1,              // 明暗
        blackPoint: 0, whitePoint: 1,                               // 黑白场
        curveEnabled: false, curve: [[0, 0], [1, 1]],               // 主曲线
        curveRed: [[0, 0], [1, 1]], curveGreen: [[0, 0], [1, 1]], curveBlue: [[0, 0], [1, 1]], // 通道曲线
        saturation: 0, vibrance: 0, hueShift: 0,                    // 颜色
        colorBalanceShadow: [0, 0, 0], colorBalanceMid: [0, 0, 0], colorBalanceHigh: [0, 0, 0], // 三色调
        splitToneEnabled: false, splitShadowHue: 220, splitShadowSat: 0, // 分离色调
        splitHighlightHue: 45, splitHighlightSat: 0, splitBalance: 0,    // 分离色调
        hsl: Array.from({length: 8}, () => ({h: 0, s: 0, l: 0})),     // 八色区
        clarity: 0, texture: 0, dehaze: 0,                          // 细节
        sharpen: 0, sharpenRadius: 1, sharpenThreshold: 0,          // 锐化
        denoiseLuma: 0, denoiseChroma: 0,                           // 降噪
        filmStock: "none", filmStrength: 1, filmExposure: 0,        // 胶片
        autoExposure: false, printStock: "none", printExposure: 0,  // 胶片
        printY: 0, printM: 0, preflash: 0, edrEnabled: false,       // 胶片
        grainEnabled: false, grainAmount: 25, grainSize: 1, grainRoughness: 50, grainColor: 0, // 颗粒
        halationEnabled: false, halationAmount: 40, halationScale: 1, halationProtect: 4,      // 光晕
        glareEnabled: false, glareAmount: 20, glareThreshold: 70,   // 眩光
        diffusionEnabled: false, diffusionType: 0, diffusionStrength: 35, // 柔光镜
        contrastMaskEnabled: false, contrastMaskHighlights: 0, contrastMaskShadows: 0, // 对比遮罩
        sceneLatitudeEnabled: false, sceneHighRoom: 0, sceneShadowRoom: 0, sceneRolloff: 2, // 宽容度
        lensBlur: 0,                                                // 镜头柔化
        vignetteEnabled: false, vignetteAmount: 0, vignetteMidpoint: 50, vignetteFeather: 60, // 暗角
        effectType: 0, effectAmount: 50, effectRadius: 8, effectAngle: 0, // 特效
        posterizeLevels: 8, thresholdValue: 128, thresholdAdaptive: false, // 特效
        sobelOverlay: false, pixelSize: 12, softGlowThreshold: 60,  // 特效
        duotoneShadow: [24, 38, 84], duotoneHighlight: [244, 198, 120], // 双色调
        cvEnabled: false, cvUseGray: true, grayWeightR: 1, grayWeightG: 1, grayWeightB: 1, // 视觉工具
        meanRadius: 0, cvGamma: 1, cvToneFunction: 0, cvToneParam: 50, // 视觉工具
        faceDetectEnabled: false, faceEnhance: false,                // 人脸
        wmEnabled: false, wmText: "", wmSize: 4, wmOpacity: 70,     // 水印
        wmPosition: 8, wmRotation: 0, wmMargin: 3, wmTile: false,   // 水印
        exportQuality: 95                                           // 导出
    };
}

// 15 款胶片资料：参数与 shared/data/films.json 完全一致。
const FILMS = [
    {
        id: "none",
        name: "无（数字直出）",
        group: "none",
        contrast: 0.35,
        sat: 1,
        warmth: 0,
        lift: 0,
        shoulder: 0.10,
        toe: 0,
        grain: 0,
        halation: 0,
        mono: false,
        st: [0, 0, 0],
        ht: [0, 0, 0],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "kodak_portra_400",
        name: "柯达 Portra 400",
        group: "negative",
        contrast: 0.42,
        sat: 0.98,
        warmth: 0.22,
        lift: 0.020,
        shoulder: 0.45,
        toe: 0.18,
        grain: 18,
        halation: 28,
        mono: false,
        st: [0.012, 0.006, 0.020],
        ht: [0.020, 0.014, -0.004],
        m: [1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0, 0.01, 0.97]
    },
    {
        id: "kodak_ektar_100",
        name: "柯达 Ektar 100",
        group: "negative",
        contrast: 0.58,
        sat: 1.16,
        warmth: -0.04,
        lift: 0.004,
        shoulder: 0.30,
        toe: 0.30,
        grain: 10,
        halation: 16,
        mono: false,
        st: [-0.004, 0, 0.010],
        ht: [0.006, 0.010, -0.004],
        m: [1.08, -0.02, 0, -0.02, 1.04, 0, 0, -0.02, 1.05]
    },
    {
        id: "kodak_gold_200",
        name: "柯达 Gold 200",
        group: "negative",
        contrast: 0.50,
        sat: 1.06,
        warmth: 0.30,
        lift: 0.026,
        shoulder: 0.42,
        toe: 0.22,
        grain: 26,
        halation: 22,
        mono: false,
        st: [0.018, 0.010, -0.006],
        ht: [0.030, 0.018, -0.012],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "kodak_ultramax_400",
        name: "柯达 UltraMax 400",
        group: "negative",
        contrast: 0.47,
        sat: 1.04,
        warmth: 0.18,
        lift: 0.030,
        shoulder: 0.40,
        toe: 0.24,
        grain: 30,
        halation: 26,
        mono: false,
        st: [0.012, 0.008, 0],
        ht: [0.022, 0.014, -0.008],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "fujifilm_superia_400",
        name: "富士 Superia 400",
        group: "negative",
        contrast: 0.50,
        sat: 1.08,
        warmth: -0.10,
        lift: 0.018,
        shoulder: 0.38,
        toe: 0.26,
        grain: 28,
        halation: 20,
        mono: false,
        st: [-0.010, 0.012, 0.016],
        ht: [0.004, 0.010, -0.010],
        m: [0.99, 0, 0, 0.015, 1.03, -0.01, 0, 0.02, 1]
    },
    {
        id: "fujifilm_velvia_50",
        name: "富士 Velvia 50",
        group: "positive",
        contrast: 0.72,
        sat: 1.30,
        warmth: -0.06,
        lift: 0,
        shoulder: 0.22,
        toe: 0.42,
        grain: 8,
        halation: 10,
        mono: false,
        st: [-0.006, 0, 0.012],
        ht: [0.010, 0.006, -0.006],
        m: [1.10, -0.03, 0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10]
    },
    {
        id: "fujifilm_provia_100f",
        name: "富士 Provia 100F",
        group: "positive",
        contrast: 0.56,
        sat: 1.10,
        warmth: -0.02,
        lift: 0.006,
        shoulder: 0.32,
        toe: 0.28,
        grain: 12,
        halation: 12,
        mono: false,
        st: [0, 0, 0],
        ht: [0, 0, 0],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "kodak_portra_800",
        name: "柯达 Portra 800",
        group: "negative",
        contrast: 0.44,
        sat: 0.98,
        warmth: 0.26,
        lift: 0.035,
        shoulder: 0.52,
        toe: 0.18,
        grain: 34,
        halation: 34,
        mono: false,
        st: [0.014, 0.008, 0.020],
        ht: [0.024, 0.016, -0.008],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "cinestill_800t",
        name: "Cinestill 800T",
        group: "negative",
        contrast: 0.48,
        sat: 1.02,
        warmth: -0.24,
        lift: 0.030,
        shoulder: 0.46,
        toe: 0.20,
        grain: 32,
        halation: 82,
        mono: false,
        st: [-0.012, 0, 0.030],
        ht: [0.030, 0.010, -0.010],
        m: [1.02, 0, 0.02, 0, 1, 0.04, 0.02, 0, 1.08]
    },
    {
        id: "kodak_trix_400",
        name: "柯达 Tri-X 400",
        group: "bw",
        contrast: 0.68,
        sat: 0,
        warmth: 0,
        lift: 0.020,
        shoulder: 0.35,
        toe: 0.40,
        grain: 38,
        halation: 0,
        mono: true,
        st: [0, 0, 0],
        ht: [0, 0, 0],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "ilford_hp5_400",
        name: "伊尔福 HP5 Plus 400",
        group: "bw",
        contrast: 0.60,
        sat: 0,
        warmth: 0,
        lift: 0.030,
        shoulder: 0.42,
        toe: 0.34,
        grain: 44,
        halation: 0,
        mono: true,
        st: [0, 0, 0],
        ht: [0, 0, 0],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "fujifilm_acros_100",
        name: "富士 Acros 100 II",
        group: "bw",
        contrast: 0.55,
        sat: 0,
        warmth: 0,
        lift: 0.010,
        shoulder: 0.30,
        toe: 0.36,
        grain: 12,
        halation: 0,
        mono: true,
        st: [0, 0, 0],
        ht: [0, 0, 0],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "kodak_kodachrome_64",
        name: "柯达 Kodachrome 64",
        group: "positive",
        contrast: 0.66,
        sat: 1.14,
        warmth: 0.12,
        lift: 0.008,
        shoulder: 0.30,
        toe: 0.38,
        grain: 14,
        halation: 14,
        mono: false,
        st: [0.010, 0, -0.008],
        ht: [0.020, 0.012, -0.014],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "agfa_vista_200",
        name: "爱克发 Vista 200",
        group: "negative",
        contrast: 0.52,
        sat: 1.10,
        warmth: 0.16,
        lift: 0.024,
        shoulder: 0.40,
        toe: 0.28,
        grain: 30,
        halation: 24,
        mono: false,
        st: [0.016, 0.004, -0.004],
        ht: [0.024, 0.010, -0.012],
        m: [1, 0, 0, 0, 1, 0, 0, 0, 1]
    },
    {
        id: "lomography_color_800",
        name: "乐魔 Color 800",
        group: "negative",
        contrast: 0.58,
        sat: 1.22,
        warmth: 0.10,
        lift: 0.040,
        shoulder: 0.48,
        toe: 0.30,
        grain: 40,
        halation: 30,
        mono: false,
        st: [0.020, -0.004, 0.018],
        ht: [0.020, 0.016, -0.006],
        m: [1.10, 0, -0.02, 0, 1.06, -0.04, -0.02, 0, 1.12]
    }
];

// 7 款相纸资料。
const PRINTS = [
    {id: "none", name: "无（直接扫描）", contrast: 0.40, white: 1, black: 0, warmth: 0, sat: 1, gamma: 1, mono: false},
    {
        id: "kodak_portra_endura",
        name: "柯达 Portra Endura",
        contrast: 0.45,
        white: 0.975,
        black: 0.035,
        warmth: 0.10,
        sat: 1.02,
        gamma: 1,
        mono: false
    },
    {
        id: "kodak_supra_endura",
        name: "柯达 Supra Endura",
        contrast: 0.50,
        white: 0.965,
        black: 0.045,
        warmth: 0.04,
        sat: 1.06,
        gamma: 1.02,
        mono: false
    },
    {
        id: "fujifilm_crystal_archive",
        name: "富士 Crystal Archive",
        contrast: 0.48,
        white: 0.985,
        black: 0.030,
        warmth: -0.06,
        sat: 1.04,
        gamma: 1,
        mono: false
    },
    {
        id: "kodak_ektacolor_edge",
        name: "柯达 Ektacolor Edge",
        contrast: 0.55,
        white: 0.955,
        black: 0.055,
        warmth: 0.02,
        sat: 1.08,
        gamma: 1.05,
        mono: false
    },
    {
        id: "cinestill_c41",
        name: "Cinestill C-41",
        contrast: 0.52,
        white: 0.950,
        black: 0.060,
        warmth: -0.02,
        sat: 1.05,
        gamma: 1.03,
        mono: false
    },
    {
        id: "ilford_multigrade_rc",
        name: "伊尔福 Multigrade RC",
        contrast: 0.62,
        white: 0.970,
        black: 0.040,
        warmth: 0,
        sat: 0,
        gamma: 1,
        mono: true
    },
    {
        id: "kodak_polycontrast",
        name: "柯达 Polycontrast",
        contrast: 0.58,
        white: 0.965,
        black: 0.045,
        warmth: 0,
        sat: 0,
        gamma: 1,
        mono: true
    }
];

// 8 个内置预设：只列覆盖默认值的字段，套用时做浅合并。
const PRESETS = [
    {
        name: "自然通透",
        p: {
            exposure: 0.15,
            contrast: 12,
            highlights: -18,
            shadows: 22,
            saturation: 6,
            vibrance: 18,
            clarity: 10,
            sharpen: 35,
            denoiseLuma: 10,
            vignetteEnabled: true,
            vignetteAmount: 12
        }
    },
    {
        name: "电影青橙",
        p: {
            contrast: 18,
            highlights: -25,
            shadows: 18,
            saturation: -8,
            colorBalanceShadow: [0, 4, 14],
            colorBalanceHigh: [12, 4, 0],
            splitToneEnabled: true,
            splitShadowHue: 200,
            splitShadowSat: 22,
            splitHighlightHue: 35,
            splitHighlightSat: 18,
            filmStock: "kodak_portra_400",
            filmStrength: 0.6,
            grainEnabled: true,
            grainAmount: 14,
            vignetteEnabled: true,
            vignetteAmount: 22
        }
    },
    {
        name: "黑白经典",
        p: {
            saturation: -100,
            contrast: 26,
            highlights: -20,
            shadows: 14,
            clarity: 22,
            filmStock: "kodak_trix_400",
            filmStrength: 0.85,
            grainEnabled: true,
            grainAmount: 30,
            grainSize: 1.2,
            vignetteEnabled: true,
            vignetteAmount: 28
        }
    },
    {
        name: "暖阳胶片",
        p: {
            temperature: 5600,
            tint: 6,
            exposure: 0.25,
            contrast: 10,
            saturation: 10,
            filmStock: "kodak_gold_200",
            filmStrength: 0.9,
            halationEnabled: true,
            halationAmount: 26,
            grainEnabled: true,
            grainAmount: 20,
            glareEnabled: true,
            glareAmount: 12
        }
    },
    {
        name: "冷调风光",
        p: {
            temperature: 7200,
            contrast: 20,
            highlights: -30,
            shadows: 26,
            vibrance: 24,
            clarity: 26,
            dehaze: 18,
            filmStock: "fujifilm_velvia_50",
            filmStrength: 0.55,
            vignetteEnabled: true,
            vignetteAmount: 16
        }
    },
    {
        name: "高对比街拍",
        p: {
            contrast: 34,
            highlights: -35,
            shadows: 10,
            blacks: -25,
            clarity: 30,
            saturation: -5,
            grainEnabled: true,
            grainAmount: 22,
            filmStock: "cinestill_800t",
            filmStrength: 0.4,
            vignetteEnabled: true,
            vignetteAmount: 30
        }
    },
    {
        name: "柔光人像",
        p: {
            exposure: 0.2,
            highlights: -12,
            shadows: 16,
            vibrance: 10,
            clarity: -8,
            diffusionEnabled: true,
            diffusionType: 0,
            diffusionStrength: 28,
            filmStock: "kodak_portra_400",
            filmStrength: 0.75
        }
    },
    {
        name: "赛博霓虹",
        p: {
            contrast: 22,
            saturation: 30,
            vibrance: 20,
            colorBalanceShadow: [10, 0, 25],
            colorBalanceHigh: [0, 0, 15],
            splitToneEnabled: true,
            splitShadowHue: 280,
            splitShadowSat: 30,
            splitHighlightHue: 190,
            splitHighlightSat: 25,
            glareEnabled: true,
            glareAmount: 30,
            grainEnabled: true,
            grainAmount: 18
        }
    }
];

// ------------------------------ 模糊族 --------------------------------------

// 单通道盒式模糊：行列两遍前缀和，O(1)/像素。
function blurPlane(plane, w, h, r) {
    const tmp = new Float32Array(plane.length); // 横向结果
    for (let y = 0; y < h; y++) {               // 每行
        const prefix = new Float64Array(w + 1);   // 前缀和
        const row = y * w;                        // 行起点
        for (let x = 0; x < w; x++) prefix[x + 1] = prefix[x] + plane[row + x]; // 构建
        for (let x = 0; x < w; x++) {             // 每像素
            const l = Math.max(0, x - r);           // 左界
            const rr = Math.min(w - 1, x + r);      // 右界
            tmp[row + x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 均值
        }
    }
    const out = new Float32Array(plane.length); // 纵向结果
    for (let x = 0; x < w; x++) {               // 每列
        const prefix = new Float64Array(h + 1);   // 列前缀
        for (let y = 0; y < h; y++) prefix[y + 1] = prefix[y] + tmp[y * w + x]; // 构建
        for (let y = 0; y < h; y++) {             // 每像素
            const t = Math.max(0, y - r);           // 上界
            const bb = Math.min(h - 1, y + r);      // 下界
            out[y * w + x] = (prefix[bb + 1] - prefix[t]) / (bb - t + 1); // 均值
        }
    }
    return out;                                 // 返回
}

// 盒式模糊（RGBA），返回新数组。
function boxBlur(data, w, h, radius) {
    const r = Math.min(radius, Math.max(1, Math.max(w, h) / 2)); // 限幅
    const out = new Uint8ClampedArray(data);                     // 复制
    for (let ch = 0; ch < 3; ch++) {                             // 只模糊 RGB
        const plane = new Float32Array(w * h);                     // 单通道
        for (let i = 0; i < w * h; i++) plane[i] = data[i * 4 + ch]; // 提取
        const blurred = blurPlane(plane, w, h, r);                 // 模糊
        for (let i = 0; i < w * h; i++) out[i * 4 + ch] = blurred[i]; // 写回
    }
    return out;                                                  // 返回
}

// 高斯模糊：三次盒式近似。
function gaussianBlur(data, w, h, sigma) {
    if (sigma <= 0.1) return new Uint8ClampedArray(data);        // 太小
    const r1 = Math.max(1, Math.round(sigma * 0.75));            // 半径 1
    const r2 = Math.max(1, Math.round(sigma * 0.6));             // 半径 2
    let out = boxBlur(data, w, h, r1);                           // 第一次
    out = boxBlur(out, w, h, r2);                                // 第二次
    out = boxBlur(out, w, h, r1);                                // 第三次
    return out;                                                  // 返回
}

// 反锐化掩模：p + (p-blur)*amount，带阈值。
function unsharpMask(data, w, h, radius, amount, threshold) {
    if (Math.abs(amount) < 1e-6) return new Uint8ClampedArray(data); // 无需
    const blur = gaussianBlur(data, w, h, Math.max(0.3, radius));    // 模糊
    const out = new Uint8ClampedArray(data);                         // 结果
    const thr = threshold * 2.55;                                    // 阈值
    for (let i = 0; i < w * h; i++) {                                // 逐像素
        const o = i * 4;                                               // 偏移
        const dr = data[o] - blur[o];                                  // 红差
        const dg = data[o + 1] - blur[o + 1];                          // 绿差
        const db = data[o + 2] - blur[o + 2];                          // 蓝差
        if (Math.max(Math.abs(dr), Math.abs(dg), Math.abs(db)) < thr) continue; // 小于阈值跳过
        out[o] = clampInt(data[o] + dr * amount, 0, 255);              // 红
        out[o + 1] = clampInt(data[o + 1] + dg * amount, 0, 255);      // 绿
        out[o + 2] = clampInt(data[o + 2] + db * amount, 0, 255);      // 蓝
    }
    return out;                                                      // 返回
}

// 边缘保留降噪：3×3 双边权重。
function denoise(data, w, h, luma, chroma) {
    if (luma <= 0 && chroma <= 0) return new Uint8ClampedArray(data); // 无需
    const sigma = Math.max(1, luma / 100 * 55);                       // 相似度
    let out = new Uint8ClampedArray(data);                            // 结果
    for (let y = 0; y < h; y++) {                                     // 每行
        for (let x = 0; x < w; x++) {                                   // 每列
            const i = y * w + x;                                          // 下标
            const o = i * 4;                                              // 偏移
            let sr = 0, sg = 0, sb = 0, sw = 0;                           // 加权
            for (let dy = -1; dy <= 1; dy++) {                            // 3×3
                const yy = clampInt(y + dy, 0, h - 1);                      // 邻域 y
                for (let dx = -1; dx <= 1; dx++) {                          // 邻域 x
                    const xx = clampInt(x + dx, 0, w - 1);                    // 邻域 x
                    const j = (yy * w + xx) * 4;                              // 偏移
                    const diff = Math.abs(data[j] - data[o]) + Math.abs(data[j + 1] - data[o + 1]) + Math.abs(data[j + 2] - data[o + 2]); // 颜色差
                    const weight = Math.exp(-(diff * diff) / (2 * sigma * sigma + 1e-6)); // 高斯权重
                    sr += data[j] * weight;
                    sg += data[j + 1] * weight;
                    sb += data[j + 2] * weight;
                    sw += weight; // 累加
                }
            }
            const keep = 1 - luma / 200;                                  // 保留比例
            out[o] = clampInt(data[o] * keep + (sr / sw) * (1 - keep), 0, 255);     // 红
            out[o + 1] = clampInt(data[o + 1] * keep + (sg / sw) * (1 - keep), 0, 255); // 绿
            out[o + 2] = clampInt(data[o + 2] * keep + (sb / sw) * (1 - keep), 0, 255); // 蓝
        }
    }
    if (chroma > 0) {                                                  // 色度降噪
        const blur = boxBlur(out, w, h, 1);                              // 轻微模糊
        const mix = chroma / 100 * 0.7;                                  // 混合比例
        for (let i = 0; i < w * h; i++) {                                // 逐像素
            const o = i * 4;                                               // 偏移
            const y0 = luma709(out[o], out[o + 1], out[o + 2]);            // 原亮度
            const y1 = luma709(blur[o], blur[o + 1], blur[o + 2]);         // 模糊亮度
            out[o] = clampInt(out[o] + ((blur[o] - y1) - (out[o] - y0)) * mix, 0, 255);     // 红色度
            out[o + 1] = clampInt(out[o + 1] + ((blur[o + 1] - y1) - (out[o + 1] - y0)) * mix, 0, 255); // 绿色度
            out[o + 2] = clampInt(out[o + 2] + ((blur[o + 2] - y1) - (out[o + 2] - y0)) * mix, 0, 255); // 蓝色度
        }
    }
    return out;                                                        // 返回
}

// 去雾：暗通道先验简化版。
function dehaze(data, w, h, amount) {
    if (Math.abs(amount) < 1e-6) return new Uint8ClampedArray(data); // 无需
    const radius = Math.max(2, Math.floor(Math.min(w, h) / 40));     // 雾半径
    const veil = boxBlur(data, w, h, radius);                        // 雾层
    const k = amount / 100;                                          // 强度
    const out = new Uint8ClampedArray(data);                         // 结果
    if (k < 0) {                                                     // 加雾
        const mix = Math.min(1, -k) * 0.85;                            // 混合
        for (let i = 0; i < w * h; i++) {                              // 逐像素
            const o = i * 4;
            const tr = veil[o] * 0.55 + 245 * 0.45;                      // 雾色
            const tg = veil[o + 1] * 0.55 + 245 * 0.45;
            const tb = veil[o + 2] * 0.55 + 245 * 0.45;
            out[o] = clampInt(data[o] * (1 - mix) + tr * mix, 0, 255);   // 红
            out[o + 1] = clampInt(data[o + 1] * (1 - mix) + tg * mix, 0, 255); // 绿
            out[o + 2] = clampInt(data[o + 2] * (1 - mix) + tb * mix, 0, 255); // 蓝
        }
        return out;
    }
    for (let i = 0; i < w * h; i++) {                                // 去雾
        const o = i * 4;
        const dark = Math.min(veil[o], Math.min(veil[o + 1], veil[o + 2])); // 暗通道
        const t = clamp(1 - k * (dark / 255) * 0.85, 0.25, 1);         // 透射率
        out[o] = unitToByte((data[o] / 255 - 0.9 * (1 - t)) / t + (1 - t) * 0.15);     // 红
        out[o + 1] = unitToByte((data[o + 1] / 255 - 0.9 * (1 - t)) / t + (1 - t) * 0.15); // 绿
        out[o + 2] = unitToByte((data[o + 2] / 255 - 0.9 * (1 - t)) / t + (1 - t) * 0.15); // 蓝
    }
    return out;
}

// ------------------------------ 曲线 ----------------------------------------

// 规范化曲线点：钳制、按 x 排序、去重。
function normalizeCurve(points) {
    const pts = (points || []).map((p) => [clamp(p[0], 0, 1), clamp(p[1], 0, 1)]); // 复制并钳制
    pts.sort((a, b) => a[0] - b[0]);                                   // 排序
    const out = [];                                                     // 去重结果
    for (const p of pts) if (!out.length || Math.abs(p[0] - out[out.length - 1][0]) > 1e-4) out.push(p); // 去重
    if (out.length < 2) return [[0, 0], [1, 1]];                        // 不足两点退回线性
    return out;
}

// Fritsch-Carlson 单调三次 Hermite 求值。
function sampleCurve(points, x) {
    const pts = normalizeCurve(points);                                 // 规范化
    const n = pts.length;                                               // 点数
    if (x <= pts[0][0]) return pts[0][1];                               // 左外
    if (x >= pts[n - 1][0]) return pts[n - 1][1];                       // 右外
    let i = 0;
    while (i < n - 2 && x > pts[i + 1][0]) i++;                         // 找区间
    const [x0, y0] = pts[i];                                            // 左端
    const [x1, y1] = pts[i + 1];                                        // 右端
    const h = Math.max(1e-6, x1 - x0);                                  // 宽度
    const t = (x - x0) / h;                                             // 归一位置
    const d0 = i > 0 ? (y0 - pts[i - 1][1]) / Math.max(1e-6, x0 - pts[i - 1][0]) : (y1 - y0) / h; // 左切线
    const d1 = i + 2 < n ? (pts[i + 2][1] - y1) / Math.max(1e-6, pts[i + 2][0] - x1) : (y1 - y0) / h; // 右切线
    const slope = (y1 - y0) / h;                                        // 平均斜率
    const m0 = d0 * slope <= 0 ? 0 : d0;                                // 限制切线
    const m1 = d1 * slope <= 0 ? 0 : d1;                                // 限制切线
    const t2 = t * t, t3 = t2 * t;                                      // 幂
    const h00 = 2 * t3 - 3 * t2 + 1;                                    // Hermite 基
    const h10 = t3 - 2 * t2 + t;
    const h01 = -2 * t3 + 3 * t2;
    const h11 = t3 - t2;
    return clamp(h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1, 0, 1); // 求值
}

// 曲线展开成 256 项 LUT。
function buildCurveLut(points) {
    const lut = new Array(256);                                         // 结果
    for (let i = 0; i < 256; i++) lut[i] = Math.round(sampleCurve(points, i / 255) * 255); // 采样
    return lut;
}

// ------------------------------ 胶片 ----------------------------------------

// 查找胶片。
function findFilm(id) {
    return FILMS.find((f) => f.id === id) || null;                       // 线性查找即可
}

// 查找相纸。
function findPrint(id) {
    return PRINTS.find((p) => p.id === id) || null;
}

// 自动曝光：中位亮度 → EV。
function estimateAutoExposureEv(data, w, h) {
    const step = Math.max(1, Math.floor(Math.sqrt(w * h / 40000)));     // 采样步长
    const samples = [];                                                 // 样本
    for (let y = 0; y < h; y += step) for (let x = 0; x < w; x += step) {
        const o = (y * w + x) * 4;
        samples.push(luma709(data[o], data[o + 1], data[o + 2]));         // 亮度
    }
    if (!samples.length) return 0;                                      // 无样本
    samples.sort((a, b) => a - b);                                      // 排序
    const median = Math.max(1, samples[Math.floor(samples.length / 2)]); // 中位
    return clamp(Math.log2((0.46 * 255) / median), -3, 3);              // EV
}

// 胶片渲染：线性曝光 → 矩阵 → 特性曲线 → 黑白/饱和 → 染色 → EDR → sRGB。
function applyFilm(data, w, h, p) {
    const film = findFilm(p.filmStock);
    const paper = findPrint(p.printStock);
    if ((!film && !paper) || p.filmStrength <= 0) return new Uint8ClampedArray(data); // 无胶片
    const autoEv = p.autoExposure ? estimateAutoExposureEv(data, w, h) * (film && film.group === "positive" ? 0.7 : 1) : 0; // 自动测光
    const gain = Math.pow(2, p.filmExposure + p.printExposure + autoEv); // 总曝光
    const strength = clamp(p.filmStrength, 0, 1);                       // 强度
    const preflash = clamp(p.preflash / 100, 0, 1) * 0.10;              // 预闪
    const yShift = clamp(p.printY / 100, -1, 1);                        // 黄滤镜
    const mShift = clamp(p.printM / 100, -1, 1);                        // 洋红
    const gainB = clamp(1 - yShift * 0.18, 0.45, 1.8);                  // 蓝增益
    const gainG = clamp(1 - mShift * 0.18, 0.45, 1.8);                  // 绿增益
    const decode = new Float64Array(256);                               // 解码表
    for (let i = 0; i < 256; i++) decode[i] = srgbToLinear(i / 255);    // 构建
    const LUTN = 1024;                                                  // 曲线表长
    const tone = new Float64Array(LUTN + 1);                            // 曲线
    const contrast = film ? film.contrast : 0.4;                        // 对比
    const toe = film ? film.toe : 0.15;                                 // 趾部
    const shoulder = film ? film.shoulder : 0.3;                        // 肩部
    const lift = film ? film.lift : 0;                                  // 抬升
    const pContrast = paper ? paper.contrast : 0.4;                     // 相纸对比
    const pWhite = paper ? paper.white : 1;                             // 纸白
    const pBlack = paper ? paper.black : 0;                             // 黑密度
    const pGamma = paper ? paper.gamma : 1;                             // 相纸伽马
    for (let i = 0; i <= LUTN; i++) {                                   // 构建曲线
        const x = i / LUTN;
        const s = smoothStep(0, 1, x);                                    // S 曲线
        let y = lerp(x, s, contrast * 0.75);                              // 混合
        y = y * (1 - toe * 0.25 * (1 - y) * (1 - y));                     // 压阴影
        y = 1 - (1 - y) * (1 - shoulder * 0.25 * y * y);                  // 压高光
        y = y * (1 - lift) + lift * (1 - Math.exp(-x * 6));               // 抬暗部
        let pv = pBlack + y * (pWhite - pBlack);                          // 相纸映射
        pv = clamp(pv, 0, 1);
        pv = Math.pow(pv, 1 / Math.max(0.2, pGamma));                     // 相纸伽马
        pv = lerp(pv, smoothStep(0, 1, pv), pContrast * 0.5);             // 相纸对比
        tone[i] = clamp(pv, 0, 1);
    }
    const ENCN = 4096;                                                  // 编码表长
    const encode = new Int32Array(ENCN + 1);                            // 编码
    for (let i = 0; i <= ENCN; i++) encode[i] = unitToByte(linearToSrgb(i / ENCN)); // 构建
    const m = film ? film.m : [1, 0, 0, 0, 1, 0, 0, 0, 1];              // 矩阵
    const sat = (film ? film.sat : 1) * (paper ? paper.sat : 1);        // 总饱和
    const warmth = (film ? film.warmth : 0) + (paper ? paper.warmth : 0); // 暖调
    const mono = (film && film.mono) || (paper && paper.mono);          // 黑白
    const out = new Uint8ClampedArray(data);                            // 结果
    for (let i = 0; i < w * h; i++) {                                   // 逐像素
        const o = i * 4;                                                  // 偏移
        const or = data[o] / 255, og = data[o + 1] / 255, ob = data[o + 2] / 255; // 原色
        let r = decode[data[o]] * gain + preflash;                        // 线性红
        let g = decode[data[o + 1]] * gain + preflash;                    // 线性绿
        let b = decode[data[o + 2]] * gain + preflash;                    // 线性蓝
        b *= gainB;
        g *= gainG;                                           // 滤镜
        const mr = m[0] * r + m[1] * g + m[2] * b;                        // 矩阵
        const mg = m[3] * r + m[4] * g + m[5] * b;
        const mb = m[6] * r + m[7] * g + m[8] * b;
        r = mr;
        g = mg;
        b = mb;
        const toneAt = (v) => {                                           // 查曲线
            const idx = clamp(v, 0, 1) * LUTN;
            const i0 = Math.floor(idx);
            const i1 = Math.min(LUTN, i0 + 1);
            return lerp(tone[i0], tone[i1], idx - i0);
        };
        r = toneAt(r);
        g = toneAt(g);
        b = toneAt(b);
        if (mono) {                                                       // 黑白
            const l = 0.28 * r + 0.62 * g + 0.10 * b;
            r = g = b = l;
        } else {                                                          // 饱和
            const l = luma709f(r, g, b);
            r = lerp(l, r, sat);
            g = lerp(l, g, sat);
            b = lerp(l, b, sat);
        }
        const l2 = luma709f(r, g, b);                                     // 亮度
        const sw = (1 - l2) * (1 - l2), hw = l2 * l2;                     // 阴影/高光权重
        let tr = 0, tg = 0, tb = 0;                                       // 染色
        if (film) {
            tr += film.st[0] * sw + film.ht[0] * hw;                        // 红
            tg += film.st[1] * sw + film.ht[1] * hw;                        // 绿
            tb += film.st[2] * sw + film.ht[2] * hw;                        // 蓝
        }
        tr += warmth * 0.02 * (0.4 + hw);                                 // 暖调红
        tb -= warmth * 0.02 * (0.4 + hw);                                 // 暖调蓝
        r = clamp(r + tr, 0, 1);
        g = clamp(g + tg, 0, 1);
        b = clamp(b + tb, 0, 1); // 染色
        if (p.edrEnabled) {                                               // EDR
            const k = 0.12;
            r = r * (1 + k) / (1 + k * r);
            g = g * (1 + k) / (1 + k * g);
            b = b * (1 + k) / (1 + k * b);
        }
        const er = encode[clampInt(Math.round(r * ENCN), 0, ENCN)];       // 编码
        const eg = encode[clampInt(Math.round(g * ENCN), 0, ENCN)];
        const eb = encode[clampInt(Math.round(b * ENCN), 0, ENCN)];
        out[o] = clampInt(or * 255 * (1 - strength) + er * strength, 0, 255);       // 混合
        out[o + 1] = clampInt(og * 255 * (1 - strength) + eg * strength, 0, 255);
        out[o + 2] = clampInt(ob * 255 * (1 - strength) + eb * strength, 0, 255);
    }
    return out;                                                         // 返回
}

// ------------------------------ 主流水线 ------------------------------------

// 主处理函数：输入 RGBA 数组，输出新数组。
function processImageData(data, w, h, p) {
    let out = new Uint8ClampedArray(data);                              // 当前图
    const n = w * h;                                                    // 像素数

    // 1. 白平衡
    if (p.wbEnabled) {
        const base = kelvinToRgb(6500);                                   // 基准
        const target = kelvinToRgb(p.temperature);                        // 目标
        let gr = target[0] > 1e-4 ? base[0] / target[0] : 4;              // 红增益
        let gg = target[1] > 1e-4 ? base[1] / target[1] : 4;              // 绿增益
        let gb = target[2] > 1e-4 ? base[2] / target[2] : 4;              // 蓝增益
        gg *= 1 / (1 + p.tint / 200);                                     // 色调
        gr *= Math.exp(p.wbShiftR / 100);
        gg *= Math.exp(p.wbShiftG / 100);
        gb *= Math.exp(p.wbShiftB / 100); // 微调
        gr = clamp(gr, 0.2, 5);
        gg = clamp(gg, 0.2, 5);
        gb = clamp(gb, 0.2, 5); // 限制
        for (let i = 0; i < n; i++) {                                     // 逐像素
            const o = i * 4;
            out[o] = clampInt(out[o] * gr, 0, 255);
            out[o + 1] = clampInt(out[o + 1] * gg, 0, 255);
            out[o + 2] = clampInt(out[o + 2] * gb, 0, 255);
        }
    }

    // 2. 曝光（线性光空间）
    if (Math.abs(p.exposure) > 1e-6) {
        const gain = Math.pow(2, p.exposure);                             // 增益
        const lut = new Array(256);                                       // 表
        for (let i = 0; i < 256; i++) lut[i] = unitToByte(linearToSrgb(srgbToLinear(i / 255) * gain)); // 构建
        for (let i = 0; i < n; i++) {                                     // 应用
            const o = i * 4;
            out[o] = lut[out[o]];
            out[o + 1] = lut[out[o + 1]];
            out[o + 2] = lut[out[o + 2]];
        }
    }

    // 3. 胶片
    out = applyFilm(out, w, h, p);

    // 4. 宽容度 / 镜头柔化 / 对比遮罩 / 光晕 / 眩光 / 柔光镜
    if (p.sceneLatitudeEnabled) {
        const m = Math.max(1, p.sceneRolloff);                            // 过渡指数
        for (let i = 0; i < n; i++) {                                     // 逐像素
            const o = i * 4;
            const r = out[o] / 255, g = out[o + 1] / 255, b = out[o + 2] / 255; // 归一
            const l = luma709f(r, g, b);                                    // 亮度
            let mapped = l;                                                 // 映射值
            if (p.sceneHighRoom > 0 && l > 0.5) mapped = 0.5 + 0.5 * Math.pow((l - 0.5) / 0.5, 1 / (1 + p.sceneHighRoom * 0.25)); // 高光压缩
            if (p.sceneShadowRoom > 0 && l < 0.5) mapped = 0.5 - 0.5 * Math.pow((0.5 - l) / 0.5, 1 + p.sceneShadowRoom * 0.25); // 阴影提亮
            const ratio = l > 1e-5 ? mapped / l : 1;                        // 比例
            const scaled = 1 + (ratio - 1) / m;                             // rolloff
            out[o] = unitToByte(r * scaled);
            out[o + 1] = unitToByte(g * scaled);
            out[o + 2] = unitToByte(b * scaled); // 写回
        }
    }
    if (p.lensBlur > 0) out = gaussianBlur(out, w, h, Math.max(0.4, p.lensBlur * 0.15)); // 镜头柔化
    if (p.contrastMaskEnabled) {
        const base = gaussianBlur(out, w, h, Math.max(8, Math.min(w, h) / 18)); // 低频
        const hi = p.contrastMaskHighlights / 100, sh = p.contrastMaskShadows / 100; // 系数
        for (let i = 0; i < n; i++) {                                     // 逐像素
            const o = i * 4;
            const local = luma709(base[o], base[o + 1], base[o + 2]) / 255; // 局部亮度
            const highMask = smoothStep(0.5, 1, local);                     // 高光权重
            const delta = hi * highMask * 55 + sh * (1 - highMask) * 55;    // 增益
            out[o] = clampInt(out[o] + delta, 0, 255);
            out[o + 1] = clampInt(out[o + 1] + delta, 0, 255);
            out[o + 2] = clampInt(out[o + 2] + delta, 0, 255);
        }
    }
    if (p.halationEnabled) {
        const sigma = Math.max(2, Math.min(w, h) / 90 * p.halationScale); // 扩散
        const blur = gaussianBlur(out, w, h, sigma);                      // 模糊
        const k = clamp(p.halationAmount / 100, 0, 1);                    // 强度
        const protect = clamp(1 - p.halationProtect / 10, 0.15, 1);       // 保护
        for (let i = 0; i < n; i++) {                                     // 逐像素
            const o = i * 4;
            const mask = smoothStep(0.55, 1, luma709(blur[o], blur[o + 1], blur[o + 2]) / 255) * protect; // 掩膜
            out[o] = clampInt(out[o] + 200 * mask * k, 0, 255);             // 红
            out[o + 1] = clampInt(out[o + 1] + 70 * mask * k, 0, 255);      // 绿
            out[o + 2] = clampInt(out[o + 2] + 25 * mask * k, 0, 255);      // 蓝
        }
    }
    if (p.glareEnabled) {
        const blur = gaussianBlur(out, w, h, Math.max(6, Math.min(w, h) / 25)); // 大模糊
        const k = clamp(p.glareAmount / 100, 0, 1);                       // 强度
        const thr = clamp(p.glareThreshold / 100, 0, 1);                  // 阈值
        for (let i = 0; i < n; i++) {                                     // 逐像素
            const o = i * 4;
            const mask = smoothStep(thr, 1, luma709(blur[o], blur[o + 1], blur[o + 2]) / 255); // 掩膜
            const add = 255 * mask * k * 0.5;                               // 泛白
            out[o] = clampInt(out[o] + add, 0, 255);
            out[o + 1] = clampInt(out[o + 1] + add, 0, 255);
            out[o + 2] = clampInt(out[o + 2] + add, 0, 255);
        }
    }
    if (p.diffusionEnabled) {
        const blur = gaussianBlur(out, w, h, Math.max(2, Math.min(w, h) / 120)); // 模糊
        const k = clamp(p.diffusionStrength / 100, 0, 1);                 // 强度
        let tr = 1, tg = 1, tb = 1;                                       // 色偏
        if (p.diffusionType === 0) {
            tr = 1.05;
            tg = 1;
            tb = 0.94;
        }      // 黑柔
        else if (p.diffusionType === 1) {
            tr = 1.02;
            tg = 1.02;
            tb = 1.02;
        } // 白柔
        else {
            tr = 1.04;
            tg = 0.98;
            tb = 1.06;
        }                         // 珠光
        for (let i = 0; i < n; i++) {                                     // 逐像素
            const o = i * 4;
            out[o] = clampInt(out[o] * (1 - k * 0.6) + blur[o] * k * 0.6 * tr, 0, 255);
            out[o + 1] = clampInt(out[o + 1] * (1 - k * 0.6) + blur[o + 1] * k * 0.6 * tg, 0, 255);
            out[o + 2] = clampInt(out[o + 2] * (1 - k * 0.6) + blur[o + 2] * k * 0.6 * tb, 0, 255);
        }
    }

    // 5. 亮度/对比度
    if (Math.abs(p.brightness) > 1e-6 || Math.abs(p.contrast) > 1e-6) {
        const b = p.brightness / 100, c = 1 + p.contrast / 100;           // 系数
        const lut = new Array(256);                                       // 表
        for (let i = 0; i < 256; i++) lut[i] = unitToByte((i / 255 - 0.5) * c + 0.5 + b * 0.5); // 构建
        for (let i = 0; i < n; i++) {
            const o = i * 4;
            out[o] = lut[out[o]];
            out[o + 1] = lut[out[o + 1]];
            out[o + 2] = lut[out[o + 2]];
        }
    }

    // 6. 高光/阴影
    if (Math.abs(p.highlights) > 1e-6 || Math.abs(p.shadows) > 1e-6) {
        const hi = p.highlights / 100, sh = p.shadows / 100;             // 系数
        for (let i = 0; i < n; i++) {                                    // 逐像素
            const o = i * 4;
            const r = out[o] / 255, g = out[o + 1] / 255, b = out[o + 2] / 255; // 归一
            const l = luma709f(r, g, b);                                   // 亮度
            const delta = hi * l * l * 0.45 + sh * (1 - l) * (1 - l) * 0.45; // 增量
            out[o] = unitToByte(r + delta);
            out[o + 1] = unitToByte(g + delta);
            out[o + 2] = unitToByte(b + delta);
        }
    }

    // 7. 黑场/白场/伽马/曲线
    if (Math.abs(p.blackPoint) > 1e-6 || Math.abs(p.whitePoint - 1) > 1e-6 || Math.abs(p.gamma - 1) > 1e-6 || Math.abs(p.whites) > 1e-6 || Math.abs(p.blacks) > 1e-6 || p.curveEnabled) {
        const base = new Array(256);                                     // 基础表
        for (let i = 0; i < 256; i++) {                                  // 构建
            let v = i / 255;
            v = (v - p.blackPoint) / Math.max(1e-4, p.whitePoint - p.blackPoint); // 黑白场
            v = clamp(v, 0, 1);
            v += (p.whites / 100) * 0.35 * v * v * v;                      // 白色色阶
            v += (p.blacks / 100) * 0.35 * (1 - v) * (1 - v) * (1 - v);    // 黑色色阶
            v = clamp(v, 0, 1);
            if (Math.abs(p.gamma - 1) > 1e-6) v = Math.pow(v, 1 / Math.max(0.05, p.gamma)); // 伽马
            base[i] = unitToByte(v);
        }
        let master = base;                                               // 主曲线
        let lutR = base, lutG = base, lutB = base;                       // 三通道表
        if (p.curveEnabled) {
            const curveLut = buildCurveLut(p.curve);                       // 主曲线表
            master = new Array(256);
            for (let i = 0; i < 256; i++) master[i] = curveLut[base[i]];   // 组合
            // 通道曲线：先查主曲线，再查对应通道曲线；没有提供则跟随主曲线。
            const cr = p.curveRed ? buildCurveLut(p.curveRed) : null;
            const cg = p.curveGreen ? buildCurveLut(p.curveGreen) : null;
            const cb = p.curveBlue ? buildCurveLut(p.curveBlue) : null;
            lutR = new Array(256);
            lutG = new Array(256);
            lutB = new Array(256);
            for (let i = 0; i < 256; i++) {
                const m = master[i];                                         // 主映射
                lutR[i] = cr ? cr[m] : m;                                    // 红
                lutG[i] = cg ? cg[m] : m;                                    // 绿
                lutB[i] = cb ? cb[m] : m;                                    // 蓝
            }
        }
        for (let i = 0; i < n; i++) {                                    // 应用
            const o = i * 4;
            out[o] = lutR[out[o]];
            out[o + 1] = lutG[out[o + 1]];
            out[o + 2] = lutB[out[o + 2]];
        }
    }

    // 8. 饱和度/自然饱和度/色相
    if (Math.abs(p.saturation) > 1e-6 || Math.abs(p.vibrance) > 1e-6 || Math.abs(p.hueShift) > 1e-6) {
        const satF = 1 + p.saturation / 100, vibF = p.vibrance / 100;    // 系数
        const doHue = Math.abs(p.hueShift) > 1e-6;                       // 是否转 HSV
        for (let i = 0; i < n; i++) {                                    // 逐像素
            const o = i * 4;
            let r = out[o] / 255, g = out[o + 1] / 255, b = out[o + 2] / 255; // 归一
            if (doHue) {                                                   // 色相
                let [h, s, v] = rgbToHsv(r, g, b);
                [r, g, b] = hsvToRgb(h + p.hueShift, s, v);
            }
            const l = luma709f(r, g, b);                                   // 亮度
            r = lerp(l, r, satF);
            g = lerp(l, g, satF);
            b = lerp(l, b, satF); // 饱和
            const maxC = Math.max(r, Math.max(g, b)), minC = Math.min(r, Math.min(g, b)); // 极值
            const curSat = maxC <= 1e-6 ? 0 : (maxC - minC) / maxC;        // 当前饱和
            const vib = vibF * (1 - curSat) * 0.8;                         // 自然饱和
            r = lerp(l, r, 1 + vib);
            g = lerp(l, g, 1 + vib);
            b = lerp(l, b, 1 + vib);
            out[o] = unitToByte(r);
            out[o + 1] = unitToByte(g);
            out[o + 2] = unitToByte(b);
        }
    }

    // 9. HSL 八色区
    const anyHsl = p.hsl.some((b) => Math.abs(b.h) > 1e-6 || Math.abs(b.s) > 1e-6 || Math.abs(b.l) > 1e-6); // 是否有调整
    if (anyHsl) {
        for (let i = 0; i < n; i++) {                                    // 逐像素
            const o = i * 4;
            let r = out[o] / 255, g = out[o + 1] / 255, b = out[o + 2] / 255; // 归一
            let [h, s, v] = rgbToHsv(r, g, b);                             // HSV
            const band = clampInt(Math.floor(h / 45), 0, 7);               // 色区
            const center = band * 45 + 22.5;                               // 中心
            let dist = Math.abs(h - center);
            if (dist > 180) dist = 360 - dist; // 环形距离
            const weight = Math.max(0, 1 - dist / 30);                     // 权重
            if (weight > 0) {
                h = (h + p.hsl[band].h * 0.3 * weight + 360) % 360;          // 色相
                s = clamp(s * (1 + p.hsl[band].s / 100 * weight), 0, 1);      // 饱和
                v = clamp(v * (1 + p.hsl[band].l / 100 * weight), 0, 1);      // 明度
                [r, g, b] = hsvToRgb(h, s, v);                               // 转回
            }
            out[o] = unitToByte(r);
            out[o + 1] = unitToByte(g);
            out[o + 2] = unitToByte(b);
        }
    }

    // 10. 三色调平衡
    const anyBalance = p.colorBalanceShadow.concat(p.colorBalanceMid, p.colorBalanceHigh).some((v) => Math.abs(v) > 1e-6); // 是否非零
    if (anyBalance) {
        for (let i = 0; i < n; i++) {                                    // 逐像素
            const o = i * 4;
            const l = luma709(out[o], out[o + 1], out[o + 2]) / 255;       // 亮度
            const sw = (1 - l) * (1 - l), mw = 1 - Math.abs(l - 0.5) * 2, hw = l * l; // 权重
            for (let c = 0; c < 3; c++) {                                  // 三通道
                out[o + c] = clampInt(out[o + c] + (p.colorBalanceShadow[c] * sw + p.colorBalanceMid[c] * mw + p.colorBalanceHigh[c] * hw) * 1.2, 0, 255);
            }
        }
    }

    // 11. 分离色调
    if (p.splitToneEnabled && (p.splitShadowSat > 0 || p.splitHighlightSat > 0)) {
        const sc = hsvToRgb(p.splitShadowHue, 1, 1).map((v) => v * 255); // 阴影色
        const hc = hsvToRgb(p.splitHighlightHue, 1, 1).map((v) => v * 255); // 高光色
        const split = clamp(0.5 + p.splitBalance / 200, 0, 1);           // 分界
        const sAmt = clamp(p.splitShadowSat / 100, 0, 1) * 0.35;         // 阴影强度
        const hAmt = clamp(p.splitHighlightSat / 100, 0, 1) * 0.35;      // 高光强度
        for (let i = 0; i < n; i++) {                                    // 逐像素
            const o = i * 4;
            const l = luma709(out[o], out[o + 1], out[o + 2]) / 255;       // 亮度
            const sm = (1 - smoothStep(0, split, l)) * sAmt;               // 阴影权重
            const hm = smoothStep(split, 1, l) * hAmt;                     // 高光权重
            for (let c = 0; c < 3; c++) out[o + c] = clampInt(out[o + c] * (1 - sm - hm) + sc[c] * sm + hc[c] * hm, 0, 255); // 混合
        }
    }

    // 12. 细节：去雾/清晰度/纹理/锐化/降噪/暗角
    if (Math.abs(p.dehaze) > 1e-6) out = dehaze(out, w, h, p.dehaze);  // 去雾
    if (Math.abs(p.clarity) > 1e-6) out = unsharpMask(out, w, h, Math.max(2, Math.floor(Math.min(w, h) / 60)), p.clarity / 100 * 0.9, 0); // 清晰度
    if (Math.abs(p.texture) > 1e-6) out = unsharpMask(out, w, h, 1.2, p.texture / 100, 0); // 纹理
    if (p.sharpen > 0) out = unsharpMask(out, w, h, p.sharpenRadius, p.sharpen / 100 * 1.5, p.sharpenThreshold); // 锐化
    if (p.denoiseLuma > 0 || p.denoiseChroma > 0) out = denoise(out, w, h, p.denoiseLuma, p.denoiseChroma); // 降噪
    if (p.vignetteEnabled && Math.abs(p.vignetteAmount) > 1e-6) {
        const cx = (w - 1) / 2, cy = (h - 1) / 2;                        // 中心
        const maxDist = Math.hypot(cx, cy);                              // 最大距离
        const mid = clamp(p.vignetteMidpoint / 100, 0.05, 0.95);         // 起始
        const feather = clamp(p.vignetteFeather / 100, 0.01, 1);         // 羽化
        const strength = p.vignetteAmount / 100;                         // 强度
        for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {        // 逐像素
            const o = (y * w + x) * 4;
            const dist = Math.hypot((x - cx) / maxDist, (y - cy) / maxDist); // 归一距离
            const t = smoothStep(mid, mid + feather, dist);                // 遮罩
            const f = 1 + strength * t;                                    // 增益
            out[o] = clampInt(out[o] * f, 0, 255);
            out[o + 1] = clampInt(out[o + 1] * f, 0, 255);
            out[o + 2] = clampInt(out[o + 2] * f, 0, 255);
        }
    }

    // 13. 特效
    out = applyEffect(out, w, h, p);

    // 13.5 视觉工具（灰度/均值/伽马/函数变换）
    out = applyCvTools(out, w, h, p);

    // 14. 颗粒
    if (p.grainEnabled && p.grainAmount > 0) {
        const k = clamp(p.grainAmount / 100, 0, 1) * 42;                 // 幅度
        const block = clamp(p.grainSize, 0.5, 4);                        // 尺寸
        const rough = clamp(p.grainRoughness / 100, 0, 1);               // 粗糙
        const color = clamp(p.grainColor / 100, 0, 1);                   // 彩色比例
        const step = Math.max(1, Math.round(block * 1.5));               // 步长
        for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {        // 逐像素
            const o = (y * w + x) * 4;
            const l = luma709(out[o], out[o + 1], out[o + 2]) / 255;       // 亮度
            const weight = 0.35 + 0.65 * (1 - Math.abs(l - 0.5) * 2);      // 中间调权重
            const n0 = noiseHash(Math.floor(x / step), Math.floor(y / step), 1337); // 单色噪声
            const n1 = noiseHash(Math.floor(x / step), Math.floor(y / step), 7331); // 彩色噪声
            const n2 = noiseHash(Math.floor(x / step), Math.floor(y / step), 4242); // 彩色噪声
            const mono = n0 * k * weight * (1 - rough * 0.3);              // 单色颗粒
            out[o] = clampInt(out[o] + lerp(mono, n1 * k * weight, color), 0, 255);     // 红
            out[o + 1] = clampInt(out[o + 1] + lerp(mono, n2 * k * weight, color), 0, 255); // 绿
            out[o + 2] = clampInt(out[o + 2] + lerp(mono, n0 * k * weight, color), 0, 255); // 蓝
        }
    }

    return out;                                                        // 返回最终图
}

// ------------------------------ 视觉工具 ------------------------------------

// CV 工具：灰度化、均值滤波、伽马、五种像素函数变换。
function applyCvTools(data, w, h, p) {
    if (!p.cvEnabled) return data;                                    // 未启用
    let out = new Uint8ClampedArray(data);                            // 当前图
    // 1. 灰度化：按三个整数权重加权，权重和归一。
    if (p.cvUseGray) {
        const sum = Math.max(1, Math.abs(p.grayWeightR) + Math.abs(p.grayWeightG) + Math.abs(p.grayWeightB));
        for (let i = 0; i < w * h; i++) {
            const o = i * 4;
            const g = clampInt((out[o] * p.grayWeightR + out[o + 1] * p.grayWeightG + out[o + 2] * p.grayWeightB) / sum, 0, 255);
            out[o] = g;
            out[o + 1] = g;
            out[o + 2] = g;
        }
    }
    // 2. 均值滤波：复用盒式模糊。
    if (p.meanRadius > 0) out = boxBlur(out, w, h, p.meanRadius);
    // 3. 伽马。
    if (Math.abs(p.cvGamma - 1) > 1e-6) {
        const lut = new Array(256);
        for (let i = 0; i < 256; i++) lut[i] = unitToByte(Math.pow(i / 255, 1 / Math.max(0.01, p.cvGamma)));
        for (let i = 0; i < w * h; i++) {
            const o = i * 4;
            out[o] = lut[out[o]];
            out[o + 1] = lut[out[o + 1]];
            out[o + 2] = lut[out[o + 2]];
        }
    }
    // 4. 函数变换。
    const fn = p.cvToneFunction | 0;
    if (fn === 0) {                                                    // 对数
        const k = clamp(p.cvToneParam / 100, 0.01, 1);
        const denom = Math.log(1 + 255);
        const lut = new Array(256);
        for (let i = 0; i < 256; i++) lut[i] = unitToByte(lerp(i / 255, (Math.log(1 + i) / denom * 255) / 255, k));
        for (let i = 0; i < w * h; i++) {
            const o = i * 4;
            out[o] = lut[out[o]];
            out[o + 1] = lut[out[o + 1]];
            out[o + 2] = lut[out[o + 2]];
        }
    } else if (fn === 1) {                                             // 反色
        for (let i = 0; i < w * h; i++) {
            const o = i * 4;
            out[o] = 255 - out[o];
            out[o + 1] = 255 - out[o + 1];
            out[o + 2] = 255 - out[o + 2];
        }
    } else if (fn === 2) {                                             // 分段线性拉伸
        const knee = clamp(p.cvToneParam / 100, 0.05, 0.45);
        const lut = new Array(256);
        for (let i = 0; i < 256; i++) {
            const x = i / 255;
            let y;
            if (x < knee) y = x * 0.5;
            else if (x > 1 - knee) y = 1 - (1 - x) * 0.5;
            else y = 0.5 + (x - 0.5) * 1.6;
            lut[i] = unitToByte(y);
        }
        for (let i = 0; i < w * h; i++) {
            const o = i * 4;
            out[o] = lut[out[o]];
            out[o + 1] = lut[out[o + 1]];
            out[o + 2] = lut[out[o + 2]];
        }
    } else if (fn === 3) {                                             // 色调分离
        out = posterize(out, w, h, Math.max(2, Math.floor(p.cvToneParam / 10)));
    } else if (fn === 4) {                                             // 伪彩色
        out = pseudoColor(out, w, h);
    }
    return out;                                                        // 返回
}

// ------------------------------ 特效 ----------------------------------------

// 内置特效分发。
function applyEffect(data, w, h, p) {
    const type = p.effectType | 0;
    if (type === 0) return new Uint8ClampedArray(data);                // 无
    const amount = clamp(p.effectAmount, 0, 100) / 100;                // 强度
    switch (type) {
        case 1:
            return gaussianBlur(data, w, h, Math.max(0.5, p.effectRadius * amount * 3)); // 高斯
        case 2:
            return motionBlur(data, w, h, p.effectAngle, Math.max(2, Math.round(p.effectRadius * amount * 4))); // 动感
        case 3:
            return radialBlur(data, w, h, Math.round(p.effectAmount)); // 径向
        case 4:
            return pixelate(data, w, h, Math.max(2, Math.round(p.pixelSize))); // 像素化
        case 5:
            return posterize(data, w, h, p.posterizeLevels);           // 色调分离
        case 6:
            return pseudoColor(data, w, h);                            // 伪彩
        case 7:
            return sobel(data, w, h, p.sobelOverlay, p.thresholdValue); // 边缘
        case 8:
            return threshold(data, w, h, p.thresholdValue, p.thresholdAdaptive); // 二值
        case 9:
            return emboss(data, w, h);                                 // 浮雕
        case 10:
            return softGlow(data, w, h, p.softGlowThreshold, p.effectAmount, Math.max(2, p.effectRadius)); // 柔光
        case 11:
            return duotone(data, w, h, p.duotoneShadow, p.duotoneHighlight); // 双色调
        case 12:
            return sketch(data, w, h);                                // 素描
        case 13:
            return invert(data);                                      // 反色
        default:
            return new Uint8ClampedArray(data);
    }
}

// 动感模糊。
function motionBlur(data, w, h, angle, length) {
    if (length <= 1) return new Uint8ClampedArray(data);
    const rad = angle * Math.PI / 180, dx = Math.cos(rad), dy = Math.sin(rad); // 方向
    const half = Math.max(1, Math.floor(length / 2));                  // 半长
    const out = new Uint8ClampedArray(data.length);                    // 输出
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {          // 逐像素
        let r = 0, g = 0, b = 0, a = 0;                                  // 累加
        for (let k = -half; k <= half; k++) {                            // 采样
            const sx = clampInt(Math.round(x + dx * k), 0, w - 1);         // 坐标
            const sy = clampInt(Math.round(y + dy * k), 0, h - 1);
            const j = (sy * w + sx) * 4;
            r += data[j];
            g += data[j + 1];
            b += data[j + 2];
            a += data[j + 3];
        }
        const cnt = half * 2 + 1, o = (y * w + x) * 4;
        out[o] = r / cnt;
        out[o + 1] = g / cnt;
        out[o + 2] = b / cnt;
        out[o + 3] = a / cnt;
    }
    return out;
}

// 径向模糊。
function radialBlur(data, w, h, strength) {
    if (strength <= 0) return new Uint8ClampedArray(data);
    const cx = (w - 1) / 2, cy = (h - 1) / 2;                          // 中心
    const samples = Math.min(24, Math.max(4, strength));               // 采样数
    const out = new Uint8ClampedArray(data.length);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {          // 逐像素
        let r = 0, g = 0, b = 0, a = 0;
        for (let k = 0; k < samples; k++) {                              // 径向采样
            const t = 1 - (k / samples) * (strength / 100);                // 缩放
            const sx = clampInt(Math.round(cx + (x - cx) * t), 0, w - 1);
            const sy = clampInt(Math.round(cy + (y - cy) * t), 0, h - 1);
            const j = (sy * w + sx) * 4;
            r += data[j];
            g += data[j + 1];
            b += data[j + 2];
            a += data[j + 3];
        }
        const o = (y * w + x) * 4;
        out[o] = r / samples;
        out[o + 1] = g / samples;
        out[o + 2] = b / samples;
        out[o + 3] = a / samples;
    }
    return out;
}

// 像素化。
function pixelate(data, w, h, block) {
    const b = clampInt(block, 2, 256);                                 // 块大小
    const out = new Uint8ClampedArray(data.length);
    for (let by = 0; by < h; by += b) for (let bx = 0; bx < w; bx += b) { // 逐块
        const x1 = Math.min(w, bx + b), y1 = Math.min(h, by + b);        // 块界
        let r = 0, g = 0, bl = 0, a = 0, n = 0;                          // 累加
        for (let y = by; y < y1; y++) for (let x = bx; x < x1; x++) {
            const j = (y * w + x) * 4;
            r += data[j];
            g += data[j + 1];
            bl += data[j + 2];
            a += data[j + 3];
            n++;
        }
        for (let y = by; y < y1; y++) for (let x = bx; x < x1; x++) {
            const o = (y * w + x) * 4;
            out[o] = r / n;
            out[o + 1] = g / n;
            out[o + 2] = bl / n;
            out[o + 3] = a / n;
        }
    }
    return out;
}

// 色调分离。
function posterize(data, w, h, levels) {
    const n = clampInt(levels, 2, 32);                                 // 级数
    const lut = new Array(256);
    for (let i = 0; i < 256; i++) {                                    // 构建
        const level = Math.round(i / 255 * (n - 1));
        lut[i] = Math.round(level / (n - 1) * 255);
    }
    const out = new Uint8ClampedArray(data);
    for (let i = 0; i < w * h; i++) {
        const o = i * 4;
        out[o] = lut[out[o]];
        out[o + 1] = lut[out[o + 1]];
        out[o + 2] = lut[out[o + 2]];
    }
    return out;
}

// 伪彩色。
function pseudoColor(data, w, h) {
    const out = new Uint8ClampedArray(data);
    for (let i = 0; i < w * h; i++) {                                  // 逐像素
        const o = i * 4;
        const l = luma709(data[o], data[o + 1], data[o + 2]) / 255;      // 亮度
        const [r, g, b] = hsvToRgb(270 - 270 * l, 0.85, clamp(0.25 + l * 0.9, 0, 1)); // HSV
        out[o] = unitToByte(r);
        out[o + 1] = unitToByte(g);
        out[o + 2] = unitToByte(b);
    }
    return out;
}

// Sobel 边缘（可选叠加到彩图）。
function sobel(data, w, h, overlay, threshold) {
    const gray = new Uint8ClampedArray(data.length);                    // 灰度
    for (let i = 0; i < w * h; i++) {
        const o = i * 4;
        const g = clampInt((data[o] + data[o + 1] + data[o + 2]) / 3, 0, 255);
        gray[o] = g;
        gray[o + 1] = g;
        gray[o + 2] = g;
        gray[o + 3] = data[o + 3];
    }
    const kx = [-1, 0, 1, -2, 0, 2, -1, 0, 1], ky = [-1, -2, -1, 0, 0, 0, 1, 2, 1]; // 核
    const out = new Uint8ClampedArray(data.length);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {          // 逐像素
        let gx = 0, gy = 0;
        for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) {    // 3×3
            const xx = clampInt(x + i, 0, w - 1), yy = clampInt(y + j, 0, h - 1);
            const v = gray[(yy * w + xx) * 4];
            const idx = (j + 1) * 3 + (i + 1);
            gx += v * kx[idx];
            gy += v * ky[idx];
        }
        const mag = clampInt(Math.sqrt(gx * gx + gy * gy), 0, 255);      // 幅值
        const o = (y * w + x) * 4;
        if (overlay) {                                                    // 叠加到彩图
            if (mag >= threshold) {
                out[o] = 255;                                                 // 红边
                out[o + 1] = clampInt(data[o + 1] * 0.6, 0, 255);
                out[o + 2] = clampInt(data[o + 2] * 0.6, 0, 255);
            } else {
                out[o] = data[o];
                out[o + 1] = data[o + 1];
                out[o + 2] = data[o + 2];
            }
            out[o + 3] = data[o + 3];
        } else {
            out[o] = mag;
            out[o + 1] = mag;
            out[o + 2] = mag;
            out[o + 3] = 255;
        } // 灰度边缘
    }
    return out;
}

// 二值化。
function threshold(data, w, h, value, adaptive) {
    let thr = value;                                                    // 阈值
    if (adaptive) {                                                     // 自适应
        let sum = 0, count = 0;
        for (let y = 0; y < h; y += 2) for (let x = 0; x < w; x += 2) {
            sum += luma709(data[(y * w + x) * 4], data[(y * w + x) * 4 + 1], data[(y * w + x) * 4 + 2]);
            count++;
        }
        thr = count ? Math.round(sum / count) : 128;
    }
    const out = new Uint8ClampedArray(data);
    for (let i = 0; i < w * h; i++) {                                   // 逐像素
        const o = i * 4;
        const g = luma709(data[o], data[o + 1], data[o + 2]);
        const v = g > thr ? 255 : 0;
        out[o] = v;
        out[o + 1] = v;
        out[o + 2] = v;
    }
    return out;
}

// 浮雕。
function emboss(data, w, h) {
    const kernel = [-2, -1, 0, -1, 1, 1, 0, 1, 2];                      // 核
    const out = new Uint8ClampedArray(data.length);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {           // 逐像素
        let sum = 0;
        for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) {     // 3×3
            const xx = clampInt(x + i, 0, w - 1), yy = clampInt(y + j, 0, h - 1);
            const o = (yy * w + xx) * 4;
            sum += (data[o] + data[o + 1] + data[o + 2]) / 3 * kernel[(j + 1) * 3 + (i + 1)];
        }
        const v = clampInt(sum + 128, 0, 255), o = (y * w + x) * 4;
        out[o] = v;
        out[o + 1] = v;
        out[o + 2] = v;
        out[o + 3] = data[o + 3];
    }
    return out;
}

// 柔光。
function softGlow(data, w, h, threshold, amount, radius) {
    if (amount <= 0) return new Uint8ClampedArray(data);
    const blur = gaussianBlur(data, w, h, Math.max(2, radius));         // 模糊
    const thr = clamp(threshold / 100, 0, 1), k = clamp(amount / 100, 0, 1); // 参数
    const out = new Uint8ClampedArray(data);
    for (let i = 0; i < w * h; i++) {                                   // 逐像素
        const o = i * 4;
        const mask = smoothStep(thr, 1, luma709(blur[o], blur[o + 1], blur[o + 2]) / 255); // 掩膜
        out[o] = clampInt(data[o] + blur[o] * mask * k * 0.6, 0, 255);
        out[o + 1] = clampInt(data[o + 1] + blur[o + 1] * mask * k * 0.6, 0, 255);
        out[o + 2] = clampInt(data[o + 2] + blur[o + 2] * mask * k * 0.6, 0, 255);
    }
    return out;
}

// 双色调。
function duotone(data, w, h, shadow, highlight) {
    const out = new Uint8ClampedArray(data);
    for (let i = 0; i < w * h; i++) {                                   // 逐像素
        const o = i * 4;
        const t = luma709(data[o], data[o + 1], data[o + 2]) / 255;       // 亮度
        out[o] = shadow[0] + (highlight[0] - shadow[0]) * t;               // 红
        out[o + 1] = shadow[1] + (highlight[1] - shadow[1]) * t;           // 绿
        out[o + 2] = shadow[2] + (highlight[2] - shadow[2]) * t;           // 蓝
    }
    return out;
}

// 素描。
function sketch(data, w, h) {
    const gray = new Uint8ClampedArray(data.length);                    // 灰度
    for (let i = 0; i < w * h; i++) {
        const o = i * 4, g = luma709(data[o], data[o + 1], data[o + 2]);
        gray[o] = g;
        gray[o + 1] = g;
        gray[o + 2] = g;
        gray[o + 3] = data[o + 3];
    }
    const inv = new Uint8ClampedArray(gray);                            // 反相
    for (let i = 0; i < w * h; i++) {
        const o = i * 4;
        inv[o] = 255 - inv[o];
        inv[o + 1] = 255 - inv[o + 1];
        inv[o + 2] = 255 - inv[o + 2];
    }
    const blur = gaussianBlur(inv, w, h, 6);                            // 大模糊
    const out = new Uint8ClampedArray(gray);
    for (let i = 0; i < w * h; i++) {                                   // 颜色减淡
        const o = i * 4;
        const g = gray[o], b = blur[o];
        const v = b >= 255 ? 255 : Math.min(255, (g * 255) / (255 - b + 1));
        out[o] = v;
        out[o + 1] = v;
        out[o + 2] = v;
    }
    return out;
}

// 反色。
function invert(data) {
    const out = new Uint8ClampedArray(data);
    for (let i = 0; i < data.length; i += 4) {
        out[i] = 255 - data[i];
        out[i + 1] = 255 - data[i + 1];
        out[i + 2] = 255 - data[i + 2];
    }
    return out;
}

// 直方图：返回 RGB + 亮度四条 256 桶。
function histogram(data, w, h) {
    const r = new Int32Array(256), g = new Int32Array(256), b = new Int32Array(256), l = new Int32Array(256); // 四条
    for (let i = 0; i < w * h; i++) {                                   // 逐像素
        const o = i * 4;
        r[data[o]]++;
        g[data[o + 1]]++;
        b[data[o + 2]]++;
        l[clampInt(Math.round(luma709(data[o], data[o + 1], data[o + 2])), 0, 255)]++;
    }
    return {r, g, b, l};                                              // 返回
}

// 导出：同时兼容 Node（module.exports）与 Electron 渲染进程（window.XuCore）。
const XU_EXPORTS = {
    defaultParams,
    FILMS,
    PRINTS,
    PRESETS,
    processImageData,
    histogram,
    sampleCurve,
    buildCurveLut,
    luma709
};
if (typeof module !== "undefined" && module.exports) module.exports = XU_EXPORTS; // Node/自检
if (typeof window !== "undefined") window.XuCore = XU_EXPORTS;                    // 渲染进程
