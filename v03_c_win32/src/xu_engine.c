/* =============================================================================
 * xu_engine.c —— 流水线、设置、预设、LUT、文件名模板
 * 作者：徐某
 * 这一份把“参数”变成“图像”，并负责把参数和配置安全地存到磁盘。徐某坚持
 * 每一步都返回新图、旧图立刻释放，宁可多一次 clone，也不让引用计数打结。
 * ========================================================================== */
#include "xu_engine.h"

/* 内部：用新图替换当前图，并释放旧图。 */
static void xu_engine_replace(XuImage** cur, XuImage* next)
{
    if (!next) return; /* 失败保持原样 */
    if (*cur) xu_image_unref(*cur); /* 释放旧图 */
    *cur = next; /* 换新图 */
}

/* 几何：90 度、翻转、任意角、裁剪。 */
static XuImage* xu_engine_geometry(const XuImage* src, const XuParams* p)
{
    XuImage* img = xu_image_clone(src); /* 起始副本 */
    if (!img) return NULL; /* 失败 */
    int turns = ((p->quarterTurns % 4) + 4) % 4; /* 归一到 0..3 */
    if (turns != 0) xu_engine_replace(&img, xu_image_rotate_quarter(img, turns)); /* 90 度 */
    if (p->flipH || p->flipV) xu_engine_replace(&img, xu_image_flip(img, p->flipH, p->flipV)); /* 翻转 */
    if (fabs(p->straighten) > 1e-6) xu_engine_replace(&img, xu_image_rotate_free(img, p->straighten)); /* 校正 */
    if (p->cropEnabled)
    {
        /* 裁剪 */
        double x = xu_clamp(p->cropX, 0.0, 0.999); /* 左边 */
        double y = xu_clamp(p->cropY, 0.0, 0.999); /* 上边 */
        double w = xu_clamp(p->cropW, 0.001, 1.0 - x); /* 宽 */
        double h = xu_clamp(p->cropH, 0.001, 1.0 - y); /* 高 */
        int sx = xu_clamp_i(xu_round_i(x * img->w), 0, img->w - 1); /* 像素左 */
        int sy = xu_clamp_i(xu_round_i(y * img->h), 0, img->h - 1); /* 像素上 */
        int sw = xu_clamp_i(xu_round_i(w * img->w), 1, img->w - sx); /* 像素宽 */
        int sh = xu_clamp_i(xu_round_i(h * img->h), 1, img->h - sy); /* 像素高 */
        xu_engine_replace(&img, xu_image_crop(img, sx, sy, sw, sh)); /* 裁剪 */
    }
    return img; /* 返回 */
}

/* 明暗/胶片/颜色/细节。 */
static XuImage* xu_engine_adjustments(const XuImage* src, const XuParams* p)
{
    XuImage* img = xu_image_clone(src); /* 起始副本 */
    if (!img) return NULL; /* 失败 */
    if (p->wbEnabled) /* 白平衡 */
        xu_engine_replace(
            &img, xu_ops_white_balance(img, p->temperature, p->tint, p->wbShiftR, p->wbShiftG, p->wbShiftB));
    if (fabs(p->exposure) > 1e-6) /* 曝光 */
        xu_engine_replace(&img, xu_ops_exposure(img, p->exposure));
    xu_engine_replace(&img, xu_film_apply(img, p)); /* 胶片（内部会判断是否需要） */
    if (p->sceneLatitudeEnabled) /* 场景宽容度 */
        xu_engine_replace(&img, xu_ops_scene_latitude(img, p->sceneHighRoom, p->sceneShadowRoom, p->sceneRolloff));
    if (p->lensBlur > 0) /* 镜头柔化 */
        xu_engine_replace(&img, xu_ops_gaussian_blur(img, p->lensBlur * 0.15 > 0.4 ? p->lensBlur * 0.15 : 0.4));
    if (p->contrastMaskEnabled) /* 对比遮罩 */
        xu_engine_replace(&img, xu_ops_contrast_mask(img, p->contrastMaskHighlights, p->contrastMaskShadows));
    if (p->halationEnabled) /* 光晕 */
        xu_engine_replace(&img, xu_ops_halation(img, p->halationAmount, p->halationScale, p->halationProtect));
    if (p->glareEnabled) /* 眩光 */
        xu_engine_replace(&img, xu_ops_glare(img, p->glareAmount, p->glareThreshold));
    if (p->diffusionEnabled) /* 柔光镜 */
        xu_engine_replace(&img, xu_ops_diffusion(img, p->diffusionType, p->diffusionStrength));
    xu_engine_replace(&img, xu_ops_brightness_contrast(img, p->brightness, p->contrast)); /* 亮度对比 */
    xu_engine_replace(&img, xu_ops_highlights_shadows(img, p->highlights, p->shadows)); /* 高光阴影 */
    /* 黑场/白场/伽马/曲线：合成三条 LUT，一次遍历完成。 */
    int needLut = fabs(p->blackPoint) > 1e-6 || fabs(p->whitePoint - 1.0) > 1e-6
        || fabs(p->gamma - 1.0) > 1e-6 || fabs(p->whites) > 1e-6 || fabs(p->blacks) > 1e-6
        || p->curve.enabled; /* 是否需要 LUT */
    if (needLut)
    {
        /* 构造 LUT */
        int base[256]; /* 基础映射 */
        for (int i = 0; i < 256; ++i)
        {
            /* 逐级 */
            double v = i / 255.0; /* 输入 */
            double denom = p->whitePoint - p->blackPoint; /* 黑白场差 */
            if (denom < 1e-4) denom = 1e-4; /* 防零除 */
            v = (v - p->blackPoint) / denom; /* 黑白场 */
            v = xu_clamp(v, 0.0, 1.0); /* 钳制 */
            v += (p->whites / 100.0) * 0.35 * v * v * v; /* 白色色阶 */
            v += (p->blacks / 100.0) * 0.35 * (1 - v) * (1 - v) * (1 - v); /* 黑色色阶 */
            v = xu_clamp(v, 0.0, 1.0); /* 再钳制 */
            if (fabs(p->gamma - 1.0) > 1e-6) v = pow(v, 1.0 / (p->gamma > 0.05 ? p->gamma : 0.05)); /* 伽马 */
            base[i] = xu_unit_to_byte(v); /* 写表 */
        }
        int red[256], green[256], blue[256]; /* 三条通道表 */
        if (p->curve.enabled)
        {
            /* 曲线启用 */
            int master[256], rl[256], gl[256], bl[256]; /* 四条曲线 */
            xu_curve_lut(&p->curve.rgb, master); /* 主曲线 */
            xu_curve_lut(&p->curve.red, rl); /* 红曲线 */
            xu_curve_lut(&p->curve.green, gl); /* 绿曲线 */
            xu_curve_lut(&p->curve.blue, bl); /* 蓝曲线 */
            for (int i = 0; i < 256; ++i)
            {
                /* 组合 */
                red[i] = rl[master[base[i]]]; /* 红：先基础再主曲线再通道 */
                green[i] = gl[master[base[i]]]; /* 绿 */
                blue[i] = bl[master[base[i]]]; /* 蓝 */
            }
        }
        else
        {
            /* 不启用曲线 */
            for (int i = 0; i < 256; ++i)
            {
                red[i] = base[i];
                green[i] = base[i];
                blue[i] = base[i];
            } /* 三条相同 */
        }
        xu_engine_replace(&img, xu_ops_apply_channel_luts(img, red, green, blue)); /* 应用 */
    }
    xu_engine_replace(&img, xu_ops_color_adjust(img, p->saturation, p->vibrance, p->hueShift)); /* 饱和/色相 */
    int anyHsl = 0; /* 八色区是否有调整 */
    for (int i = 0; i < XU_HSL_BANDS; ++i)
        if (fabs(p->hsl[i].hue) > 1e-6 || fabs(p->hsl[i].saturation) > 1e-6 || fabs(p->hsl[i].luminance) > 1e-6) anyHsl
            = 1;
    if (anyHsl)
    {
        /* 有调整才跑 */
        double hue[8], sat[8], lum[8]; /* 提取数组 */
        for (int i = 0; i < 8; ++i)
        {
            hue[i] = p->hsl[i].hue;
            sat[i] = p->hsl[i].saturation;
            lum[i] = p->hsl[i].luminance;
        }
        xu_engine_replace(&img, xu_ops_hsl_bands(img, hue, sat, lum)); /* 应用 */
    }
    double balanceSum = 0; /* 色彩平衡总量 */
    for (int i = 0; i < 3; ++i) balanceSum += fabs(p->colorBalanceShadow[i]) + fabs(p->colorBalanceMid[i]) + fabs(
        p->colorBalanceHigh[i]);
    if (balanceSum > 1e-6) /* 有调整 */
        xu_engine_replace(
            &img, xu_ops_color_balance(img, p->colorBalanceShadow, p->colorBalanceMid, p->colorBalanceHigh));
    if (p->splitToneEnabled) /* 分离色调 */
        xu_engine_replace(&img, xu_ops_split_tone(img, p->splitShadowHue, p->splitShadowSat, p->splitHighlightHue,
                                                  p->splitHighlightSat, p->splitBalance));
    if (fabs(p->dehaze) > 1e-6) xu_engine_replace(&img, xu_ops_dehaze(img, p->dehaze)); /* 去雾 */
    if (fabs(p->clarity) > 1e-6)
    {
        /* 清晰度 */
        int radius = (img->w < img->h ? img->w : img->h) / 60;
        if (radius < 3) radius = 3;
        xu_engine_replace(&img, xu_ops_clarity(img, p->clarity, radius));
    }
    if (fabs(p->texture) > 1e-6) xu_engine_replace(&img, xu_ops_unsharp_mask(img, 1.2, p->texture / 100.0, 0.0));
    /* 纹理 */
    if (p->sharpenAmount > 0) xu_engine_replace(
        &img, xu_ops_unsharp_mask(img, p->sharpenRadius, p->sharpenAmount / 100.0 * 1.5, p->sharpenThreshold)); /* 锐化 */
    if (p->denoiseLuma > 0 || p->denoiseChroma > 0) xu_engine_replace(
        &img, xu_ops_denoise(img, p->denoiseLuma, p->denoiseChroma)); /* 降噪 */
    if (p->vignetteEnabled) xu_engine_replace(
        &img, xu_ops_vignette(img, p->vignetteAmount, p->vignetteMidpoint, p->vignetteFeather)); /* 暗角 */
    return img; /* 返回 */
}

/* 特效分发。 */
static XuImage* xu_engine_effects(const XuImage* src, const XuParams* p)
{
    if (!src) return NULL; /* 防空 */
    if (p->effectType == 0) return xu_image_clone(src); /* 无特效 */
    double amount = xu_clamp(p->effectAmount, 0.0, 100.0) / 100.0; /* 强度 */
    switch (p->effectType)
    {
    /* 分发 */
    case 1: return xu_ops_gaussian_blur(
            src, p->effectRadius * amount * 3.0 > 0.5 ? p->effectRadius * amount * 3.0 : 0.5); /* 高斯 */
    case 2: return xu_ops_motion_blur(src, p->effectAngle,
                                      (int)(p->effectRadius * amount * 4.0 > 2.0
                                                ? p->effectRadius * amount * 4.0
                                                : 2.0)); /* 动感 */
    case 3: return xu_ops_radial_blur(src, (int)p->effectAmount); /* 径向 */
    case 4: return xu_ops_pixelate(src, (int)(p->pixelSize > 2.0 ? p->pixelSize : 2.0)); /* 像素 */
    case 5: return xu_ops_posterize(src, p->posterizeLevels); /* 色调分离 */
    case 6: return xu_ops_pseudocolor(src); /* 伪彩 */
    case 7: return p->sobelOverlay ? xu_ops_sobel_overlay(src, p->thresholdValue, 0.85) : xu_ops_sobel(src); /* 边缘 */
    case 8: return p->thresholdAdaptive
                       ? xu_ops_threshold_adaptive(src, NULL)
                       : xu_ops_threshold_fixed(src, p->thresholdValue); /* 二值 */
    case 9: return xu_ops_emboss(src); /* 浮雕 */
    case 10: return xu_ops_soft_glow(src, p->softGlowThreshold, p->effectAmount,
                                     p->effectRadius > 2.0 ? p->effectRadius : 2.0); /* 柔光 */
    case 11: return xu_ops_duotone(src, p->duotoneShadow, p->duotoneHighlight); /* 双色调 */
    case 12: return xu_ops_sketch(src); /* 素描 */
    case 13: return xu_ops_invert(src); /* 反色 */
    default: return xu_image_clone(src); /* 未知 */
    }
}

/* 视觉工具 + 人脸。 */
static XuImage* xu_engine_cv(const XuImage* src, const XuParams* p, XuRect* faceOut)
{
    XuImage* img = xu_image_clone(src); /* 起始副本 */
    if (!img) return NULL; /* 失败 */
    if (faceOut)
    {
        faceOut->x = faceOut->y = faceOut->w = faceOut->h = 0;
        faceOut->empty = 1;
    } /* 默认无人脸 */
    if (!p->cvEnabled) return img; /* 未启用 */
    if (p->cvUseGray) xu_engine_replace(&img, xu_ops_grayscale(img, p->grayWeightR, p->grayWeightG, p->grayWeightB));
    /* 灰度 */
    if (p->meanRadius > 0) xu_engine_replace(&img, xu_ops_mean_filter(img, p->meanRadius)); /* 均值 */
    if (fabs(p->cvGamma - 1.0) > 1e-6) xu_engine_replace(&img, xu_ops_gamma(img, p->cvGamma)); /* 伽马 */
    switch (p->cvToneFunction)
    {
    /* 函数变换 */
    case 0: xu_engine_replace(
            &img, xu_ops_tone_log(img, p->cvToneParam / 100.0 > 0.01 ? p->cvToneParam / 100.0 : 0.01));
        break; /* 对数 */
    case 1: xu_engine_replace(&img, xu_ops_invert(img));
        break; /* 反色 */
    case 2: xu_engine_replace(&img, xu_ops_contrast_stretch(img, p->cvToneParam));
        break; /* 分段拉伸 */
    case 3: xu_engine_replace(&img, xu_ops_posterize(img, p->cvToneParam / 10 > 2 ? p->cvToneParam / 10 : 2));
        break; /* 色调分离 */
    case 4: xu_engine_replace(&img, xu_ops_pseudocolor(img));
        break; /* 伪彩 */
    default: break; /* 未知 */
    }
    if (p->faceDetectEnabled || p->faceEnhance)
    {
        /* 人脸 */
        XuRect face;
        xu_ops_detect_face(img, &face); /* 检测 */
        if (faceOut) *faceOut = face; /* 输出 */
        if (p->faceEnhance && !face.empty && face.w > 4 && face.h > 4)
        {
            /* 增强 */
            XuImage* patch = xu_image_crop(img, face.x, face.y, face.w, face.h); /* 抠脸 */
            if (patch)
            {
                /* 成功 */
                XuImage* d = xu_ops_denoise(patch, 28, 18); /* 轻柔降噪 */
                xu_image_unref(patch); /* 释放 */
                if (d)
                {
                    /* 成功 */
                    double radius = face.w / 30.0 > 2.0 ? face.w / 30.0 : 2.0; /* 柔光半径 */
                    XuImage* s = xu_ops_soft_glow(d, 45, 18, radius); /* 柔光 */
                    xu_image_unref(d); /* 释放 */
                    if (s)
                    {
                        /* 成功 */
                        xu_image_blend(img, s, face.x, face.y, 0.85); /* 85% 混回 */
                        xu_image_unref(s); /* 释放 */
                    }
                }
            }
        }
    }
    return img; /* 返回 */
}

/* 完整流水线。 */
XuImage* xu_engine_render(const XuImage* src, const XuParams* p, int preview, XuRenderResult* result)
{
    if (result)
    {
        memset(result, 0, sizeof(*result));
        result->preview = preview;
    } /* 初始化结果 */
    if (!src || !p) return NULL; /* 防空 */
    unsigned long long start = xu_now_ms(); /* 计时开始 */
    XuRect face;
    face.empty = 1;
    face.x = face.y = face.w = face.h = 0; /* 人脸 */
    XuImage* img = xu_engine_geometry(src, p); /* 1 几何 */
    if (!img) return NULL; /* 失败 */
    xu_engine_replace(&img, xu_engine_adjustments(img, p)); /* 2 明暗/胶片/颜色/细节 */
    xu_engine_replace(&img, xu_engine_effects(img, p)); /* 3 特效 */
    XuImage* cv = xu_engine_cv(img, p, &face); /* 4 视觉工具 */
    xu_engine_replace(&img, cv); /* 换图 */
    if (p->grainEnabled) /* 5 颗粒 */
        xu_engine_replace(&img, xu_ops_film_grain(img, p->grainAmount, p->grainSize, p->grainRoughness, p->grainColor));
    xu_engine_replace(&img, xu_ops_watermark(img, p)); /* 6 水印 */
    if (p->colorSpace[0] && _wcsicmp(p->colorSpace, L"sRGB") != 0) /* 7 色彩空间 */
        xu_engine_replace(&img, xu_ops_convert_color_space(img, p->colorSpace));
    if (p->resizeEnabled)
    {
        /* 8 缩放 */
        int tw = p->resizeWidth, th = p->resizeHeight; /* 目标 */
        if (p->resizeKeepAspect)
        {
            /* 保持比例 */
            if (tw > 0 && th <= 0) th = (int)((double)img->h * tw / img->w); /* 按宽算高 */
            else if (th > 0 && tw <= 0) tw = (int)((double)img->w * th / img->h); /* 按高算宽 */
            else if (tw > 0 && th > 0) th = (int)((double)img->h * tw / img->w); /* 以宽为准 */
        }
        if (tw > 0 || th > 0)
        {
            /* 有目标 */
            if (tw <= 0) tw = img->w; /* 跟随宽 */
            if (th <= 0) th = img->h; /* 跟随高 */
            xu_engine_replace(&img, xu_image_resample(img, tw, th)); /* 缩放 */
        }
    }
    if (result)
    {
        /* 填结果 */
        result->image = img; /* 图像 */
        result->elapsedMs = (double)(xu_now_ms() - start); /* 耗时 */
        result->face = face; /* 人脸 */
    }
    return img; /* 返回 */
}

/* 导出 33³ .cube：只烘焙逐像素色彩，不烘焙空间效果。 */
int xu_engine_export_cube(const XuParams* p, const wchar_t* path, int size, wchar_t* err, size_t errCap)
{
    if (err && errCap) err[0] = 0; /* 清错误 */
    if (!p || !path) return 0; /* 校验 */
    int n = xu_clamp_i(size, 2, 64); /* 边长 */
    XuImage* grid = xu_image_new(n * n, n); /* 网格图 */
    if (!grid)
    {
        if (err) xu_wide_copy(err, errCap, L"内存不足");
        return 0;
    } /* 失败 */
    for (int b = 0; b < n; ++b)
    {
        /* 蓝层 */
        for (int g = 0; g < n; ++g)
        {
            /* 绿行 */
            for (int r = 0; r < n; ++r)
            {
                /* 红列 */
                int vr = xu_round_i(255.0 * r / (n - 1)); /* 红值 */
                int vg = xu_round_i(255.0 * g / (n - 1)); /* 绿值 */
                int vb = xu_round_i(255.0 * b / (n - 1)); /* 蓝值 */
                grid->px[(size_t)g * (n * n) + (size_t)b * n + r] = XU_ARGB(255, vr, vg, vb); /* 写入 */
            }
        }
    }
    XuParams q = *p; /* 参数副本 */
    q.quarterTurns = 0;
    q.straighten = 0;
    q.flipH = FALSE;
    q.flipV = FALSE;
    q.cropEnabled = FALSE; /* 去几何 */
    q.resizeEnabled = FALSE;
    q.grainEnabled = FALSE;
    q.halationEnabled = FALSE;
    q.glareEnabled = FALSE; /* 去空间 */
    q.diffusionEnabled = FALSE;
    q.contrastMaskEnabled = FALSE;
    q.sceneLatitudeEnabled = FALSE; /* 去空间 */
    q.vignetteEnabled = FALSE;
    q.lensBlur = 0;
    q.sharpenAmount = 0;
    q.denoiseLuma = 0;
    q.denoiseChroma = 0; /* 去细节 */
    q.clarity = 0;
    q.texture = 0;
    q.dehaze = 0;
    q.wmEnabled = FALSE;
    q.effectType = 0; /* 去特效 */
    q.cvEnabled = FALSE;
    xu_wide_copy(q.colorSpace, 32, L"sRGB"); /* 去 CV/色彩空间 */
    XuRenderResult res; /* 渲染结果 */
    XuImage* rendered = xu_engine_render(grid, &q, 0, &res); /* 跑管线 */
    xu_image_unref(grid); /* 释放网格 */
    if (!rendered)
    {
        if (err) xu_wide_copy(err, errCap, L"渲染网格失败");
        return 0;
    } /* 失败 */
    FILE* fp = _wfopen(path, L"wb"); /* 写文件 */
    if (!fp)
    {
        xu_image_unref(rendered);
        if (err) xu_wide_copy(err, errCap, L"无法创建 LUT 文件");
        return 0;
    } /* 失败 */
    fprintf(fp, "TITLE \"XuVision Studio LUT\"\n"); /* 标题 */
    fprintf(fp, "LUT_3D_SIZE %d\n", n); /* 尺寸 */
    fprintf(fp, "DOMAIN_MIN 0.0 0.0 0.0\n"); /* 输入下限 */
    fprintf(fp, "DOMAIN_MAX 1.0 1.0 1.0\n"); /* 输入上限 */
    for (int b = 0; b < n; ++b)
    {
        /* 蓝 */
        for (int g = 0; g < n; ++g)
        {
            /* 绿 */
            for (int r = 0; r < n; ++r)
            {
                /* 红（变化最快） */
                XuPixel pix = rendered->px[(size_t)g * (n * n) + (size_t)b * n + r]; /* 结果 */
                fprintf(fp, "%.6f %.6f %.6f\n", XU_R(pix) / 255.0, XU_G(pix) / 255.0, XU_B(pix) / 255.0); /* 写入 */
            }
        }
    }
    fclose(fp); /* 关闭 */
    xu_image_unref(rendered); /* 释放结果 */
    return 1; /* 成功 */
}

/* 内部：把字符串按容量追加。 */
static void xu_engine_appends(wchar_t* out, size_t cap, const wchar_t* text)
{
    if (!out || cap == 0 || !text) return; /* 参数保护 */
    size_t len = wcslen(out); /* 当前长度 */
    size_t i = 0; /* 追加下标 */
    while (len + i + 1 < cap && text[i])
    {
        out[len + i] = text[i];
        ++i;
    } /* 逐字符 */
    out[len + i] = 0; /* 收尾 */
}

/* 按模板生成文件名：%name% %film% %paper% %date% %time% %index%。 */
void xu_engine_build_filename(const wchar_t* pattern, const wchar_t* sourcePath, const XuParams* p, int index,
                              wchar_t* out, size_t cap)
{
    if (!out || cap == 0) return; /* 保护 */
    out[0] = 0; /* 空串 */
    if (!pattern || !*pattern) pattern = L"%name%"; /* 默认模板 */
    wchar_t name[XU_MAX_PATH];
    xu_path_stem(sourcePath ? sourcePath : L"image", name, XU_MAX_PATH); /* 原名 */
    SYSTEMTIME st;
    GetLocalTime(&st); /* 当前时间 */
    for (const wchar_t* pcur = pattern; *pcur;)
    {
        /* 扫描模板 */
        if (*pcur == L'%')
        {
            /* 可能是占位符 */
            const wchar_t* close = wcschr(pcur + 1, L'%'); /* 找结束 % */
            if (close)
            {
                /* 有闭合 */
                size_t tokenLen = (size_t)(close - pcur - 1); /* 名称长度 */
                wchar_t token[32]; /* 名称缓冲 */
                if (tokenLen < 32)
                {
                    /* 合法长度 */
                    memcpy(token, pcur + 1, tokenLen * sizeof(wchar_t));
                    token[tokenLen] = 0; /* 复制 */
                    if (wcscmp(token, L"name") == 0) xu_engine_appends(out, cap, name); /* 原名 */
                    else if (wcscmp(token, L"film") == 0) xu_engine_appends(out, cap, p ? p->filmStock : L"none");
                        /* 胶片 */
                    else if (wcscmp(token, L"paper") == 0) xu_engine_appends(out, cap, p ? p->printStock : L"none");
                        /* 相纸 */
                    else if (wcscmp(token, L"date") == 0)
                    {
                        wchar_t b[16];
                        swprintf(b, 16, L"%04d%02d%02d", st.wYear, st.wMonth, st.wDay);
                        xu_engine_appends(out, cap, b);
                    } /* 日期 */
                    else if (wcscmp(token, L"time") == 0)
                    {
                        wchar_t b[16];
                        swprintf(b, 16, L"%02d%02d%02d", st.wHour, st.wMinute, st.wSecond);
                        xu_engine_appends(out, cap, b);
                    } /* 时间 */
                    else if (wcscmp(token, L"index") == 0)
                    {
                        wchar_t b[16];
                        swprintf(b, 16, L"%04d", index);
                        xu_engine_appends(out, cap, b);
                    } /* 序号 */
                    else xu_engine_appends(out, cap, L""); /* 未知占位符忽略 */
                    pcur = close + 1; /* 跳过占位符 */
                    continue; /* 继续 */
                }
            }
        }
        wchar_t one[2] = {*pcur, 0}; /* 普通字符 */
        xu_engine_appends(out, cap, one); /* 追加 */
        ++pcur; /* 前进 */
    }
    if (!out[0]) xu_engine_appends(out, cap, name); /* 兜底 */
}

/* 按扩展名保存。 */
int xu_engine_save_image(XuImage* img, const wchar_t* path, int quality, int sixteenBit, wchar_t* err, size_t errCap)
{
    if (sixteenBit) return xu_image_save_tiff16(img, path, err, errCap); /* 16 位 TIFF */
    wchar_t ext[16] = L"png"; /* 扩展名 */
    const wchar_t* dot = wcsrchr(path, L'.'); /* 找点 */
    if (dot && wcslen(dot + 1) < 16) xu_wide_copy(ext, 16, dot + 1); /* 取扩展名 */
    return xu_image_save(img, path, ext, quality, err, errCap); /* 保存 */
}

/* -----------------------------------------------------------------------------
 * 设置
 * -------------------------------------------------------------------------- */

/* 默认设置。 */
void xu_settings_default(XuSettings* s)
{
    if (!s) return; /* 防空 */
    memset(s, 0, sizeof(*s)); /* 清零 */
    s->theme = 1; /* 午夜深玻璃 */
    s->glassOpacity = 82; /* 玻璃透明度 */
    s->previewEdge = 1400; /* 预览长边 */
    s->threads = 0; /* 自动线程 */
    s->undoLevels = 60; /* 撤销层数 */
    s->windowW = 1360;
    s->windowH = 860; /* 窗口尺寸 */
    xu_wide_copy(s->exportFormat, 16, L"jpg"); /* 默认格式 */
    s->exportQuality = 95; /* 默认质量 */
    s->recentCount = 0; /* 无最近文件 */
}

/* 从 ini 读设置。 */
void xu_settings_load(XuSettings* s)
{
    if (!s) return; /* 防空 */
    xu_settings_default(s); /* 先默认 */
    s->theme = xu_ini_get_int(L"General", L"Theme", s->theme); /* 主题 */
    s->glassOpacity = xu_ini_get_int(L"General", L"GlassOpacity", s->glassOpacity); /* 玻璃 */
    s->previewEdge = xu_ini_get_int(L"General", L"PreviewEdge", s->previewEdge); /* 预览 */
    s->threads = xu_ini_get_int(L"General", L"Threads", s->threads); /* 线程 */
    s->undoLevels = xu_ini_get_int(L"General", L"UndoLevels", s->undoLevels); /* 撤销 */
    s->windowW = xu_ini_get_int(L"General", L"WindowWidth", s->windowW); /* 窗口宽 */
    s->windowH = xu_ini_get_int(L"General", L"WindowHeight", s->windowH); /* 窗口高 */
    s->exportQuality = xu_ini_get_int(L"General", L"ExportQuality", s->exportQuality); /* 质量 */
    xu_ini_get_str(L"General", L"ExportDir", L"", s->exportDir, XU_MAX_PATH); /* 导出目录 */
    xu_ini_get_str(L"General", L"ExportFormat", L"jpg", s->exportFormat, 16); /* 导出格式 */
    s->recentCount = xu_ini_get_int(L"General", L"RecentCount", 0); /* 最近数量 */
    if (s->recentCount > 12) s->recentCount = 12; /* 上限 */
    if (s->recentCount < 0) s->recentCount = 0; /* 下限 */
    for (int i = 0; i < s->recentCount; ++i)
    {
        /* 逐个读 */
        wchar_t key[32];
        swprintf(key, 32, L"Recent%d", i); /* 键名 */
        xu_ini_get_str(L"Recent", key, L"", s->recent[i], XU_MAX_PATH); /* 读路径 */
    }
}

/* 写 ini。 */
void xu_settings_save(const XuSettings* s)
{
    if (!s) return; /* 防空 */
    xu_ini_set_int(L"General", L"Theme", s->theme); /* 主题 */
    xu_ini_set_int(L"General", L"GlassOpacity", s->glassOpacity); /* 玻璃 */
    xu_ini_set_int(L"General", L"PreviewEdge", s->previewEdge); /* 预览 */
    xu_ini_set_int(L"General", L"Threads", s->threads); /* 线程 */
    xu_ini_set_int(L"General", L"UndoLevels", s->undoLevels); /* 撤销 */
    xu_ini_set_int(L"General", L"WindowWidth", s->windowW); /* 窗口宽 */
    xu_ini_set_int(L"General", L"WindowHeight", s->windowH); /* 窗口高 */
    xu_ini_set_int(L"General", L"ExportQuality", s->exportQuality); /* 质量 */
    xu_ini_set_str(L"General", L"ExportDir", s->exportDir); /* 导出目录 */
    xu_ini_set_str(L"General", L"ExportFormat", s->exportFormat); /* 导出格式 */
    xu_ini_set_int(L"General", L"RecentCount", s->recentCount); /* 最近数量 */
    for (int i = 0; i < s->recentCount && i < 12; ++i)
    {
        /* 逐个写 */
        wchar_t key[32];
        swprintf(key, 32, L"Recent%d", i); /* 键名 */
        xu_ini_set_str(L"Recent", key, s->recent[i]); /* 写路径 */
    }
}

/* 加最近文件：去重、插到最前、限制 12 条。 */
void xu_settings_add_recent(XuSettings* s, const wchar_t* path)
{
    if (!s || !path || !*path) return; /* 保护 */
    int found = -1; /* 是否已存在 */
    for (int i = 0; i < s->recentCount; ++i) if (_wcsicmp(s->recent[i], path) == 0)
    {
        found = i;
        break;
    } /* 查找 */
    if (found >= 0)
    {
        /* 已存在 */
        for (int i = found; i > 0; --i) xu_wide_copy(s->recent[i], XU_MAX_PATH, s->recent[i - 1]); /* 前移 */
    }
    else
    {
        /* 新文件 */
        if (s->recentCount < 12) ++s->recentCount; /* 增加计数 */
        for (int i = s->recentCount - 1; i > 0; --i) xu_wide_copy(s->recent[i], XU_MAX_PATH, s->recent[i - 1]); /* 后移 */
    }
    xu_wide_copy(s->recent[0], XU_MAX_PATH, path); /* 放到最前 */
}

/* -----------------------------------------------------------------------------
 * 预设
 * -------------------------------------------------------------------------- */

/* 取内置 8 个预设；参数与 shared/data/presets.json 完全一致。 */
int xu_presets_builtin(XuPreset* out, int max)
{
    if (!out || max <= 0) return 0; /* 保护 */
    int n = 0; /* 计数 */
    XuParams p; /* 临时参数 */
    /* 1 自然通透。 */
    xu_params_default(&p); /* 默认 */
    p.exposure = 0.15;
    p.contrast = 12;
    p.highlights = -18;
    p.shadows = 22; /* 影调 */
    p.saturation = 6;
    p.vibrance = 18;
    p.clarity = 10;
    p.sharpenAmount = 35; /* 颜色细节 */
    p.denoiseLuma = 10;
    p.vignetteEnabled = TRUE;
    p.vignetteAmount = 12; /* 暗角 */
    if (n < max)
    {
        xu_wide_copy(out[n].name, 128, L"自然通透");
        out[n].builtin = TRUE;
        out[n].params = p;
        ++n;
    } /* 加入 */
    /* 2 电影青橙。 */
    xu_params_default(&p); /* 默认 */
    p.contrast = 18;
    p.highlights = -25;
    p.shadows = 18;
    p.saturation = -8; /* 影调 */
    p.colorBalanceShadow[1] = 4;
    p.colorBalanceShadow[2] = 14; /* 阴影偏青 */
    p.colorBalanceHigh[0] = 12;
    p.colorBalanceHigh[1] = 4; /* 高光偏橙 */
    p.splitToneEnabled = TRUE;
    p.splitShadowHue = 200;
    p.splitShadowSat = 22; /* 分离色调 */
    p.splitHighlightHue = 35;
    p.splitHighlightSat = 18; /* 高光 */
    xu_wide_copy(p.filmStock, 64, L"kodak_portra_400");
    p.filmStrength = 0.6; /* 胶片 */
    p.grainEnabled = TRUE;
    p.grainAmount = 14;
    p.vignetteEnabled = TRUE;
    p.vignetteAmount = 22; /* 颗粒暗角 */
    if (n < max)
    {
        xu_wide_copy(out[n].name, 128, L"电影青橙");
        out[n].builtin = TRUE;
        out[n].params = p;
        ++n;
    } /* 加入 */
    /* 3 黑白经典。 */
    xu_params_default(&p); /* 默认 */
    p.saturation = -100;
    p.contrast = 26;
    p.highlights = -20;
    p.shadows = 14; /* 影调 */
    p.clarity = 22;
    xu_wide_copy(p.filmStock, 64, L"kodak_trix_400");
    p.filmStrength = 0.85; /* 胶片 */
    p.grainEnabled = TRUE;
    p.grainAmount = 30;
    p.grainSize = 1.2; /* 颗粒 */
    p.vignetteEnabled = TRUE;
    p.vignetteAmount = 28; /* 暗角 */
    if (n < max)
    {
        xu_wide_copy(out[n].name, 128, L"黑白经典");
        out[n].builtin = TRUE;
        out[n].params = p;
        ++n;
    } /* 加入 */
    /* 4 暖阳胶片。 */
    xu_params_default(&p); /* 默认 */
    p.temperature = 5600;
    p.tint = 6;
    p.exposure = 0.25;
    p.contrast = 10;
    p.saturation = 10; /* 影调 */
    xu_wide_copy(p.filmStock, 64, L"kodak_gold_200");
    p.filmStrength = 0.9; /* 胶片 */
    p.halationEnabled = TRUE;
    p.halationAmount = 26; /* 光晕 */
    p.grainEnabled = TRUE;
    p.grainAmount = 20; /* 颗粒 */
    p.glareEnabled = TRUE;
    p.glareAmount = 12; /* 眩光 */
    if (n < max)
    {
        xu_wide_copy(out[n].name, 128, L"暖阳胶片");
        out[n].builtin = TRUE;
        out[n].params = p;
        ++n;
    } /* 加入 */
    /* 5 冷调风光。 */
    xu_params_default(&p); /* 默认 */
    p.temperature = 7200;
    p.contrast = 20;
    p.highlights = -30;
    p.shadows = 26; /* 影调 */
    p.vibrance = 24;
    p.clarity = 26;
    p.dehaze = 18; /* 细节 */
    xu_wide_copy(p.filmStock, 64, L"fujifilm_velvia_50");
    p.filmStrength = 0.55; /* 胶片 */
    p.vignetteEnabled = TRUE;
    p.vignetteAmount = 16; /* 暗角 */
    if (n < max)
    {
        xu_wide_copy(out[n].name, 128, L"冷调风光");
        out[n].builtin = TRUE;
        out[n].params = p;
        ++n;
    } /* 加入 */
    /* 6 高对比街拍。 */
    xu_params_default(&p); /* 默认 */
    p.contrast = 34;
    p.highlights = -35;
    p.shadows = 10;
    p.blacks = -25; /* 影调 */
    p.clarity = 30;
    p.saturation = -5;
    p.grainEnabled = TRUE;
    p.grainAmount = 22; /* 细节 */
    xu_wide_copy(p.filmStock, 64, L"cinestill_800t");
    p.filmStrength = 0.4; /* 胶片 */
    p.vignetteEnabled = TRUE;
    p.vignetteAmount = 30; /* 暗角 */
    if (n < max)
    {
        xu_wide_copy(out[n].name, 128, L"高对比街拍");
        out[n].builtin = TRUE;
        out[n].params = p;
        ++n;
    } /* 加入 */
    /* 7 柔光人像。 */
    xu_params_default(&p); /* 默认 */
    p.exposure = 0.2;
    p.highlights = -12;
    p.shadows = 16;
    p.vibrance = 10;
    p.clarity = -8; /* 影调 */
    p.diffusionEnabled = TRUE;
    p.diffusionType = 0;
    p.diffusionStrength = 28; /* 柔光镜 */
    xu_wide_copy(p.filmStock, 64, L"kodak_portra_400");
    p.filmStrength = 0.75;
    p.faceEnhance = TRUE; /* 胶片与人脸 */
    if (n < max)
    {
        xu_wide_copy(out[n].name, 128, L"柔光人像");
        out[n].builtin = TRUE;
        out[n].params = p;
        ++n;
    } /* 加入 */
    /* 8 赛博霓虹。 */
    xu_params_default(&p); /* 默认 */
    p.contrast = 22;
    p.saturation = 30;
    p.vibrance = 20; /* 影调 */
    p.colorBalanceShadow[0] = 10;
    p.colorBalanceShadow[2] = 25;
    p.colorBalanceHigh[2] = 15; /* 平衡 */
    p.splitToneEnabled = TRUE;
    p.splitShadowHue = 280;
    p.splitShadowSat = 30; /* 分离色调 */
    p.splitHighlightHue = 190;
    p.splitHighlightSat = 25; /* 高光 */
    p.glareEnabled = TRUE;
    p.glareAmount = 30;
    p.grainEnabled = TRUE;
    p.grainAmount = 18; /* 光效颗粒 */
    if (n < max)
    {
        xu_wide_copy(out[n].name, 128, L"赛博霓虹");
        out[n].builtin = TRUE;
        out[n].params = p;
        ++n;
    } /* 加入 */
    return n; /* 返回数量 */
}

/* 内部：文件名安全化（替换非法字符）。 */
static void xu_presets_safe_name(const wchar_t* name, wchar_t* out, size_t cap)
{
    if (!out || cap == 0) return; /* 保护 */
    xu_wide_copy(out, cap, name ? name : L""); /* 复制 */
    if (!out[0]) xu_wide_copy(out, cap, L"preset"); /* 防空 */
    for (wchar_t* p = out; *p; ++p)
    {
        /* 逐字符 */
        if (wcschr(L"\\/:*?\"<>|", *p)) *p = L'_'; /* 非法字符替换 */
    }
}

/* 取用户预设目录下的所有 JSON，与内置合并。 */
int xu_presets_all(XuPreset* out, int max)
{
    if (!out || max <= 0) return 0; /* 保护 */
    int n = xu_presets_builtin(out, max); /* 先放内置 */
    wchar_t dir[XU_MAX_PATH];
    xu_get_preset_dir(dir, XU_MAX_PATH); /* 目录 */
    wchar_t pattern[XU_MAX_PATH];
    swprintf(pattern, XU_MAX_PATH, L"%s\\*.json", dir); /* 通配符 */
    WIN32_FIND_DATAW fd; /* 查找数据 */
    HANDLE h = FindFirstFileW(pattern, &fd); /* 开始查找 */
    if (h == INVALID_HANDLE_VALUE) return n; /* 没有用户预设 */
    do
    {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; /* 跳过目录 */
        wchar_t path[XU_MAX_PATH];
        swprintf(path, XU_MAX_PATH, L"%s\\%s", dir, fd.cFileName); /* 完整路径 */
        XuJson* root = xu_json_parse_file(path); /* 解析 */
        if (!xu_json_is_obj(root))
        {
            xu_json_free(root);
            continue;
        } /* 跳过坏文件 */
        XuPreset preset;
        memset(&preset, 0, sizeof(preset)); /* 清零 */
        preset.builtin = FALSE; /* 用户预设 */
        xu_params_default(&preset.params); /* 参数默认 */
        const wchar_t* name = xu_json_get_str(root, L"name"); /* 名称 */
        if (name && *name) xu_wide_copy(preset.name, 128, name); /* 有名称 */
        else
        {
            wchar_t stem[XU_MAX_PATH];
            xu_path_stem(fd.cFileName, stem, XU_MAX_PATH);
            xu_wide_copy(preset.name, 128, stem);
        } /* 用文件名 */
        XuJson* params = xu_json_obj_get(root, L"params"); /* 参数对象 */
        if (xu_json_is_obj(params)) xu_params_from_json(&preset.params, params); /* 读参数 */
        else if (xu_json_is_obj(root)) xu_params_from_json(&preset.params, root); /* 兼容扁平格式 */
        int replaced = 0; /* 是否覆盖内置 */
        for (int i = 0; i < n; ++i) if (wcscmp(out[i].name, preset.name) == 0)
        {
            out[i] = preset;
            replaced = 1;
            break;
        } /* 同名覆盖 */
        if (!replaced && n < max) out[n++] = preset; /* 追加 */
        xu_json_free(root); /* 释放 */
    }
    while (FindNextFileW(h, &fd)); /* 下一个 */
    FindClose(h); /* 关闭 */
    return n; /* 返回数量 */
}

/* 按名称查预设。 */
int xu_presets_find(const wchar_t* name, XuParams* out)
{
    if (!name || !out) return 0; /* 保护 */
    XuPreset list[XU_MAX_PRESETS]; /* 预设数组 */
    int n = xu_presets_all(list, XU_MAX_PRESETS); /* 全部 */
    for (int i = 0; i < n; ++i) if (wcscmp(list[i].name, name) == 0)
    {
        *out = list[i].params;
        return 1;
    } /* 命中 */
    return 0; /* 未找到 */
}

/* 保存用户预设（同名覆盖）。 */
int xu_presets_save(const wchar_t* name, const XuParams* p, wchar_t* err, size_t errCap)
{
    if (err && errCap) err[0] = 0; /* 清错误 */
    if (!name || !*name || !p)
    {
        if (err) xu_wide_copy(err, errCap, L"预设名称不能为空");
        return 0;
    } /* 校验 */
    XuStr s;
    xu_str_init(&s); /* 文本缓冲 */
    xu_str_append(&s, "{\n  \"name\": \""); /* 开始 */
    xu_str_append_escaped(&s, name); /* 名称 */
    xu_str_append(&s, "\",\n  \"author\": \"徐某\",\n  \"version\": 1,\n  \"params\": "); /* 署名 */
    xu_params_to_json(p, &s); /* 参数 */
    xu_str_append(&s, "\n}\n"); /* 结束 */
    wchar_t safe[128];
    xu_presets_safe_name(name, safe, 128); /* 安全文件名 */
    wchar_t dir[XU_MAX_PATH];
    xu_get_preset_dir(dir, XU_MAX_PATH); /* 目录 */
    wchar_t path[XU_MAX_PATH];
    swprintf(path, XU_MAX_PATH, L"%s\\%s.json", dir, safe); /* 路径 */
    FILE* fp = _wfopen(path, L"wb"); /* 写 */
    if (!fp)
    {
        xu_str_free(&s);
        if (err) xu_wide_copy(err, errCap, L"无法创建预设文件");
        return 0;
    } /* 失败 */
    fwrite(s.data, 1, s.len, fp); /* 写入 UTF-8 */
    fclose(fp); /* 关闭 */
    xu_str_free(&s); /* 释放 */
    xu_log(L"保存预设：%s", name); /* 日志 */
    return 1; /* 成功 */
}

/* 删除用户预设（内置不可删）。 */
int xu_presets_delete(const wchar_t* name, wchar_t* err, size_t errCap)
{
    if (err && errCap) err[0] = 0; /* 清错误 */
    if (!name) return 0; /* 保护 */
    XuPreset builtin[XU_MAX_PRESETS]; /* 内置列表 */
    int n = xu_presets_builtin(builtin, XU_MAX_PRESETS); /* 取内置 */
    for (int i = 0; i < n; ++i) if (wcscmp(builtin[i].name, name) == 0)
    {
        if (err) xu_wide_copy(err, errCap, L"内置预设不可删除");
        return 0;
    } /* 拒绝 */
    wchar_t safe[128];
    xu_presets_safe_name(name, safe, 128); /* 安全名 */
    wchar_t dir[XU_MAX_PATH];
    xu_get_preset_dir(dir, XU_MAX_PATH); /* 目录 */
    wchar_t path[XU_MAX_PATH];
    swprintf(path, XU_MAX_PATH, L"%s\\%s.json", dir, safe); /* 路径 */
    if (!xu_file_exists(path))
    {
        if (err) xu_wide_copy(err, errCap, L"找不到该预设");
        return 0;
    } /* 不存在 */
    if (!DeleteFileW(path))
    {
        if (err) xu_wide_copy(err, errCap, L"删除失败");
        return 0;
    } /* 删除 */
    xu_log(L"删除预设：%s", name); /* 日志 */
    return 1; /* 成功 */
}

/* 导出预设到指定路径。 */
int xu_presets_export(const wchar_t* name, const XuParams* p, const wchar_t* path, wchar_t* err, size_t errCap)
{
    if (err && errCap) err[0] = 0; /* 清错误 */
    if (!p || !path) return 0; /* 保护 */
    XuStr s;
    xu_str_init(&s); /* 文本 */
    xu_str_append(&s, "{\n  \"name\": \""); /* 开始 */
    xu_str_append_escaped(&s, name ? name : L"预设"); /* 名称 */
    xu_str_append(&s, "\",\n  \"author\": \"徐某\",\n  \"version\": 1,\n  \"params\": "); /* 署名 */
    xu_params_to_json(p, &s); /* 参数 */
    xu_str_append(&s, "\n}\n"); /* 结束 */
    FILE* fp = _wfopen(path, L"wb"); /* 写 */
    if (!fp)
    {
        xu_str_free(&s);
        if (err) xu_wide_copy(err, errCap, L"无法创建文件");
        return 0;
    } /* 失败 */
    fwrite(s.data, 1, s.len, fp);
    fclose(fp); /* 写入关闭 */
    xu_str_free(&s); /* 释放 */
    return 1; /* 成功 */
}

/* 从文件导入预设。 */
int xu_presets_import(const wchar_t* path, wchar_t* name, size_t nameCap, XuParams* p, wchar_t* err, size_t errCap)
{
    if (err && errCap) err[0] = 0; /* 清错误 */
    if (!path || !p) return 0; /* 保护 */
    XuJson* root = xu_json_parse_file(path); /* 解析 */
    if (!xu_json_is_obj(root))
    {
        xu_json_free(root);
        if (err) xu_wide_copy(err, errCap, L"预设文件格式不正确");
        return 0;
    } /* 失败 */
    xu_params_default(p); /* 默认 */
    const wchar_t* nm = xu_json_get_str(root, L"name"); /* 名称 */
    if (name && nameCap)
    {
        /* 输出名称 */
        if (nm && *nm) xu_wide_copy(name, nameCap, nm); /* 用文件里的 */
        else xu_path_stem(path, name, nameCap); /* 用文件名 */
    }
    XuJson* params = xu_json_obj_get(root, L"params"); /* 参数对象 */
    if (xu_json_is_obj(params)) xu_params_from_json(p, params); /* 读参数 */
    else xu_params_from_json(p, root); /* 兼容扁平 */
    xu_json_free(root); /* 释放 */
    return 1; /* 成功 */
}