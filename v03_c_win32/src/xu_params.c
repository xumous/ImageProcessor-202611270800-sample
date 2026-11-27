/* =============================================================================
 * xu_params.c —— 参数默认值、深拷贝、曲线数学、参数 JSON
 * 作者：徐某
 * 曲线部分严格按 Fritsch-Carlson 单调三次 Hermite：切线方向与平均斜率相反时
 * 直接置零，宁可不平滑也绝不过冲——这是调色曲线最容易翻车的地方。
 * JSON 字段名与参考实现保持完全一致，保证跨版本预设可以互相读取。
 * ========================================================================== */
#include "xu_params.h"

/* 内部：把一条曲线复位为 (0,0)-(1,1)。 */
static void xu_curve_linear(XuCurve* c)
{
    c->count = 2; /* 两个端点 */
    c->x[0] = 0.0;
    c->y[0] = 0.0; /* 左下 */
    c->x[1] = 1.0;
    c->y[1] = 1.0; /* 右上 */
}

/* 公开：复位一条曲线。 */
void xu_curve_reset(XuCurve* c)
{
    if (c) xu_curve_linear(c); /* 空指针保护 */
}

/* 公开：四条曲线全部复位（不动 enabled 开关）。 */
void xu_curve_set_reset(XuCurveSet* set)
{
    if (!set) return; /* 防空 */
    xu_curve_linear(&set->rgb); /* 主曲线 */
    xu_curve_linear(&set->red); /* 红 */
    xu_curve_linear(&set->green); /* 绿 */
    xu_curve_linear(&set->blue); /* 蓝 */
}

/* 恢复出厂默认：逐字段赋值，和规格表一一对应。 */
void xu_params_default(XuParams* p)
{
    if (!p) return; /* 防空 */
    memset(p, 0, sizeof(*p)); /* 先全部清零 */
    /* 几何。 */
    p->quarterTurns = 0;
    p->straighten = 0.0; /* 不旋转 */
    p->flipH = FALSE;
    p->flipV = FALSE; /* 不翻转 */
    p->cropEnabled = FALSE; /* 不裁剪 */
    p->cropX = 0.0;
    p->cropY = 0.0;
    p->cropW = 1.0;
    p->cropH = 1.0; /* 全图 */
    p->resizeEnabled = FALSE;
    p->resizeWidth = 0;
    p->resizeHeight = 0; /* 不缩放 */
    p->resizeKeepAspect = TRUE; /* 默认保持比例 */
    xu_wide_copy(p->colorSpace, 32, L"sRGB"); /* 默认 sRGB */
    /* 白平衡。 */
    p->temperature = 6500.0;
    p->tint = 0.0;
    p->wbEnabled = TRUE; /* 中性白点 */
    p->wbShiftR = 0.0;
    p->wbShiftG = 0.0;
    p->wbShiftB = 0.0; /* 微调为零 */
    /* 明暗。 */
    p->exposure = 0.0;
    p->contrast = 0.0; /* 中性 */
    p->highlights = 0.0;
    p->shadows = 0.0; /* 中性 */
    p->whites = 0.0;
    p->blacks = 0.0;
    p->brightness = 0.0; /* 中性 */
    p->gamma = 1.0;
    p->blackPoint = 0.0;
    p->whitePoint = 1.0; /* 线性 */
    p->curve.enabled = FALSE; /* 曲线默认关 */
    xu_curve_set_reset(&p->curve); /* 四条线性 */
    /* 颜色。 */
    p->saturation = 0.0;
    p->vibrance = 0.0;
    p->hueShift = 0.0; /* 中性 */
    for (int i = 0; i < 3; ++i)
    {
        p->colorBalanceShadow[i] = 0.0;
        p->colorBalanceMid[i] = 0.0;
        p->colorBalanceHigh[i] = 0.0;
    } /* 平衡归零 */
    p->splitToneEnabled = FALSE; /* 分离色调默认关 */
    p->splitShadowHue = 220.0;
    p->splitShadowSat = 0.0; /* 阴影默认蓝但饱和 0 */
    p->splitHighlightHue = 45.0;
    p->splitHighlightSat = 0.0; /* 高光默认黄但饱和 0 */
    p->splitBalance = 0.0; /* 平衡居中 */
    for (int i = 0; i < XU_HSL_BANDS; ++i)
    {
        p->hsl[i].hue = 0.0;
        p->hsl[i].saturation = 0.0;
        p->hsl[i].luminance = 0.0;
    } /* 八区归零 */
    /* 细节。 */
    p->clarity = 0.0;
    p->dehaze = 0.0;
    p->texture = 0.0; /* 中性 */
    p->sharpenAmount = 0.0;
    p->sharpenRadius = 1.0;
    p->sharpenThreshold = 0.0; /* 不锐化 */
    p->denoiseLuma = 0.0;
    p->denoiseChroma = 0.0; /* 不降噪 */
    /* 胶片。 */
    xu_wide_copy(p->filmStock, 64, L"none"); /* 无胶片 */
    p->filmStrength = 1.0;
    p->filmExposure = 0.0;
    p->autoExposure = FALSE; /* 中性 */
    xu_wide_copy(p->printStock, 64, L"none"); /* 无相纸 */
    p->printExposure = 0.0;
    p->printY = 0.0;
    p->printM = 0.0;
    p->preflash = 0.0; /* 中性 */
    p->grainEnabled = FALSE;
    p->grainAmount = 25.0;
    p->grainSize = 1.0;
    p->grainRoughness = 50.0;
    p->grainColor = 0.0; /* 颗粒 */
    p->halationEnabled = FALSE;
    p->halationAmount = 40.0;
    p->halationScale = 1.0;
    p->halationProtect = 4.0; /* 光晕 */
    p->glareEnabled = FALSE;
    p->glareAmount = 20.0;
    p->glareThreshold = 70.0; /* 眩光 */
    p->diffusionEnabled = FALSE;
    p->diffusionType = 0;
    p->diffusionStrength = 35.0; /* 柔光镜 */
    p->contrastMaskEnabled = FALSE;
    p->contrastMaskHighlights = 0.0;
    p->contrastMaskShadows = 0.0; /* 对比遮罩 */
    p->sceneLatitudeEnabled = FALSE;
    p->sceneHighRoom = 0.0;
    p->sceneShadowRoom = 0.0;
    p->sceneRolloff = 2.0; /* 宽容度 */
    p->lensBlur = 0.0;
    p->edrEnabled = FALSE; /* 柔化/EDR */
    p->vignetteEnabled = FALSE;
    p->vignetteAmount = 0.0;
    p->vignetteMidpoint = 50.0;
    p->vignetteFeather = 60.0; /* 暗角 */
    /* 特效。 */
    p->effectType = 0;
    p->effectAmount = 50.0;
    p->effectRadius = 8.0;
    p->effectAngle = 0.0; /* 无特效 */
    p->posterizeLevels = 8;
    p->thresholdValue = 128;
    p->thresholdAdaptive = FALSE;
    p->sobelOverlay = FALSE; /* 参数 */
    p->pixelSize = 12.0; /* 像素块 */
    p->duotoneShadow = XU_ARGB(255, 0x18, 0x26, 0x54); /* 双色调暗部 #182654 */
    p->duotoneHighlight = XU_ARGB(255, 0xF4, 0xC6, 0x78); /* 双色调亮部 #F4C678 */
    p->softGlowThreshold = 60.0; /* 柔光阈值 */
    /* 视觉。 */
    p->cvEnabled = FALSE;
    p->cvUseGray = TRUE; /* 默认关 */
    p->grayWeightR = 1;
    p->grayWeightG = 1;
    p->grayWeightB = 1; /* 等权 */
    p->meanRadius = 0;
    p->cvGamma = 1.0; /* 中性 */
    p->cvToneFunction = 0;
    p->cvToneParam = 50; /* 对数 */
    p->faceDetectEnabled = FALSE;
    p->faceEnhance = FALSE; /* 人脸关 */
    /* 水印。 */
    p->wmEnabled = FALSE;
    p->wmText[0] = 0; /* 关，空文字 */
    xu_wide_copy(p->wmFontFamily, 64, L"Microsoft YaHei"); /* 微软雅黑 */
    p->wmSize = 4.0; /* 短边 4% */
    p->wmColor = 0xD2FFFFFFu; /* 半透明白 */
    p->wmOpacity = 70.0;
    p->wmPosition = 8;
    p->wmRotation = 0.0;
    p->wmMargin = 3.0; /* 右下 */
    p->wmTile = FALSE;
    p->wmImagePath[0] = 0;
    p->wmImageScale = 15.0; /* 图片水印 */
    /* 导出。 */
    p->exportQuality = 95; /* 质量 95 */
    xu_wide_copy(p->exportFormat, 16, L"jpg"); /* 默认 JPG */
    p->exportKeepMetadata = TRUE; /* 保留元数据 */
    xu_wide_copy(p->exportFileNamePattern, 128, L"%name%_%film%"); /* 文件名模板 */
}

/* 深拷贝：结构体按值复制即可，字符串都是内嵌数组。 */
void xu_params_copy(XuParams* dst, const XuParams* src)
{
    if (dst && src) *dst = *src; /* 直接赋值 */
}

/* 参数相等：序列化成 JSON 再比较，简单可靠（撤销缓存用不上，但调试有用）。 */
int xu_params_equal(const XuParams* a, const XuParams* b)
{
    if (!a || !b) return a == b; /* 空指针 */
    XuStr sa, sb;
    xu_str_init(&sa);
    xu_str_init(&sb); /* 两个缓冲 */
    xu_params_to_json(a, &sa);
    xu_params_to_json(b, &sb); /* 序列化 */
    int eq = strcmp(sa.data ? sa.data : "", sb.data ? sb.data : "") == 0; /* 比较 */
    xu_str_free(&sa);
    xu_str_free(&sb); /* 释放 */
    return eq; /* 返回 */
}

/* 曲线规范化：钳制、按 X 排序、去重、保证至少两个点。 */
void xu_curve_normalize(XuCurve* c)
{
    if (!c || c->count < 2)
    {
        if (c) xu_curve_linear(c);
        return;
    } /* 点太少直接线性 */
    if (c->count > XU_MAX_CURVE_POINTS) c->count = XU_MAX_CURVE_POINTS; /* 截断 */
    for (int i = 0; i < c->count; ++i)
    {
        /* 逐点钳制 */
        c->x[i] = xu_clamp(c->x[i], 0.0, 1.0); /* 横坐标 */
        c->y[i] = xu_clamp(c->y[i], 0.0, 1.0); /* 纵坐标 */
    }
    for (int i = 1; i < c->count; ++i)
    {
        /* 插入排序，点数少够用 */
        double kx = c->x[i], ky = c->y[i]; /* 取出当前 */
        int j = i - 1; /* 前一个 */
        while (j >= 0 && c->x[j] > kx)
        {
            /* 找插入位置 */
            c->x[j + 1] = c->x[j];
            c->y[j + 1] = c->y[j]; /* 后移 */
            --j; /* 继续 */
        }
        c->x[j + 1] = kx;
        c->y[j + 1] = ky; /* 插入 */
    }
    int out = 0; /* 去重后的数量 */
    for (int i = 0; i < c->count; ++i)
    {
        /* 逐点过滤 */
        if (out == 0 || fabs(c->x[i] - c->x[out - 1]) > 1e-4)
        {
            /* 不重复 */
            c->x[out] = c->x[i];
            c->y[out] = c->y[i]; /* 保留 */
            ++out; /* 计数 */
        }
    }
    c->count = out; /* 更新数量 */
    if (c->count < 2) xu_curve_linear(c); /* 过滤后不足两点 */
}

/* Fritsch-Carlson 单调三次 Hermite 求值。 */
double xu_curve_sample(const XuCurve* input, double x)
{
    XuCurve c = *input; /* 复制，避免改原数组 */
    xu_curve_normalize(&c); /* 规范化 */
    int n = c.count; /* 点数 */
    if (n <= 0) return x; /* 恒等 */
    if (n == 1) return c.y[0]; /* 单点 */
    if (x <= c.x[0]) return c.y[0]; /* 左外 */
    if (x >= c.x[n - 1]) return c.y[n - 1]; /* 右外 */
    int i = 0; /* 区间下标 */
    while (i < n - 2 && x > c.x[i + 1]) ++i; /* 找区间 */
    double x0 = c.x[i], x1 = c.x[i + 1]; /* 区间端点 */
    double y0 = c.y[i], y1 = c.y[i + 1]; /* 区间端点 */
    double h = x1 - x0;
    if (h < 1e-6) h = 1e-6; /* 宽度防零除 */
    double t = (x - x0) / h; /* 归一化位置 */
    double d0 = i > 0 ? (y0 - c.y[i - 1]) / (x0 - c.x[i - 1] > 1e-6 ? x0 - c.x[i - 1] : 1e-6) : (y1 - y0) / h; /* 左切线 */
    double d1 = i + 2 < n ? (c.y[i + 2] - y1) / (c.x[i + 2] - x1 > 1e-6 ? c.x[i + 2] - x1 : 1e-6) : (y1 - y0) / h;
    /* 右切线 */
    double slope = (y1 - y0) / h; /* 平均斜率 */
    double m0 = d0 * slope <= 0 ? 0.0 : d0; /* 防过冲：切线反向则清零 */
    double m1 = d1 * slope <= 0 ? 0.0 : d1; /* 同上 */
    double t2 = t * t, t3 = t2 * t; /* 幂次 */
    double h00 = 2 * t3 - 3 * t2 + 1; /* Hermite 基函数 */
    double h10 = t3 - 2 * t2 + t; /* Hermite 基函数 */
    double h01 = -2 * t3 + 3 * t2; /* Hermite 基函数 */
    double h11 = t3 - t2; /* Hermite 基函数 */
    double v = h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1; /* 求值 */
    return xu_clamp(v, 0.0, 1.0); /* 输出钳制 */
}

/* 展开成 256 项 LUT。 */
void xu_curve_lut(const XuCurve* c, int lut[256])
{
    if (!c || !lut) return; /* 防空 */
    for (int i = 0; i < 256; ++i)
    {
        /* 逐级 */
        lut[i] = xu_clamp_i(xu_round_i(xu_curve_sample(c, i / 255.0) * 255.0), 0, 255); /* 采样并四舍五入 */
    }
}

/* 内部：写一个 JSON 键（自动处理逗号）。 */
static void xu_json_key(XuStr* out, int* first, const char* key)
{
    if (!*first) xu_str_append(out, ","); /* 非首个加逗号 */
    *first = 0; /* 标记已写 */
    xu_str_appendf(out, "\"%s\":", key); /* 写键 */
}

/* 内部：写数字字段。 */
static void xu_json_num(XuStr* out, int* first, const char* key, double value)
{
    xu_json_key(out, first, key); /* 键 */
    xu_str_appendf(out, "%.6g", value); /* 数字 */
}

/* 内部：写布尔字段。 */
static void xu_json_bool(XuStr* out, int* first, const char* key, int value)
{
    xu_json_key(out, first, key); /* 键 */
    xu_str_append(out, value ? "true" : "false"); /* 布尔 */
}

/* 内部：写字符串字段。 */
static void xu_json_str(XuStr* out, int* first, const char* key, const wchar_t* value)
{
    xu_json_key(out, first, key); /* 键 */
    xu_str_append(out, "\""); /* 开始引号 */
    xu_str_append_escaped(out, value ? value : L""); /* 内容 */
    xu_str_append(out, "\""); /* 结束引号 */
}

/* 内部：写曲线数组。 */
static void xu_json_curve_array(XuStr* out, const XuCurve* c)
{
    xu_str_append(out, "["); /* 开始 */
    XuCurve copy = *c;
    xu_curve_normalize(&copy); /* 规范化副本 */
    for (int i = 0; i < copy.count; ++i)
    {
        /* 逐点 */
        if (i) xu_str_append(out, ","); /* 逗号 */
        xu_str_appendf(out, "{\"x\":%.6g,\"y\":%.6g}", copy.x[i], copy.y[i]); /* 点对象 */
    }
    xu_str_append(out, "]"); /* 结束 */
}

/* 内部：写三元数组。 */
static void xu_json_triple(XuStr* out, int* first, const char* key, const double v[3])
{
    xu_json_key(out, first, key); /* 键 */
    xu_str_appendf(out, "[%.6g,%.6g,%.6g]", v[0], v[1], v[2]); /* 三个值 */
}

/* 公开：参数写 JSON 对象。 */
void xu_params_to_json(const XuParams* p, XuStr* out)
{
    if (!p || !out) return; /* 防空 */
    int first = 1; /* 首个字段标记 */
    xu_str_append(out, "{"); /* 开始对象 */
    /* 几何。 */
    xu_json_num(out, &first, "quarterTurns", p->quarterTurns);
    xu_json_num(out, &first, "straighten", p->straighten);
    xu_json_bool(out, &first, "flipH", p->flipH);
    xu_json_bool(out, &first, "flipV", p->flipV);
    xu_json_bool(out, &first, "cropEnabled", p->cropEnabled);
    xu_json_num(out, &first, "cropX", p->cropX);
    xu_json_num(out, &first, "cropY", p->cropY);
    xu_json_num(out, &first, "cropW", p->cropW);
    xu_json_num(out, &first, "cropH", p->cropH);
    xu_json_bool(out, &first, "resizeEnabled", p->resizeEnabled);
    xu_json_num(out, &first, "resizeWidth", p->resizeWidth);
    xu_json_num(out, &first, "resizeHeight", p->resizeHeight);
    xu_json_bool(out, &first, "resizeKeepAspect", p->resizeKeepAspect);
    xu_json_str(out, &first, "colorSpace", p->colorSpace);
    /* 白平衡。 */
    xu_json_num(out, &first, "temperature", p->temperature);
    xu_json_num(out, &first, "tint", p->tint);
    xu_json_bool(out, &first, "wbEnabled", p->wbEnabled);
    xu_json_num(out, &first, "wbShiftR", p->wbShiftR);
    xu_json_num(out, &first, "wbShiftG", p->wbShiftG);
    xu_json_num(out, &first, "wbShiftB", p->wbShiftB);
    /* 明暗。 */
    xu_json_num(out, &first, "exposure", p->exposure);
    xu_json_num(out, &first, "contrast", p->contrast);
    xu_json_num(out, &first, "highlights", p->highlights);
    xu_json_num(out, &first, "shadows", p->shadows);
    xu_json_num(out, &first, "whites", p->whites);
    xu_json_num(out, &first, "blacks", p->blacks);
    xu_json_num(out, &first, "brightness", p->brightness);
    xu_json_num(out, &first, "gamma", p->gamma);
    xu_json_num(out, &first, "blackPoint", p->blackPoint);
    xu_json_num(out, &first, "whitePoint", p->whitePoint);
    /* 曲线对象。 */
    xu_json_key(out, &first, "curve"); /* 键 */
    xu_str_append(out, "{"); /* 曲线对象开始 */
    int cfirst = 1; /* 曲线首字段 */
    xu_json_bool(out, &cfirst, "enabled", p->curve.enabled); /* 开关 */
    xu_json_key(out, &cfirst, "rgb");
    xu_json_curve_array(out, &p->curve.rgb); /* 主曲线 */
    xu_json_key(out, &cfirst, "red");
    xu_json_curve_array(out, &p->curve.red); /* 红曲线 */
    xu_json_key(out, &cfirst, "green");
    xu_json_curve_array(out, &p->curve.green); /* 绿曲线 */
    xu_json_key(out, &cfirst, "blue");
    xu_json_curve_array(out, &p->curve.blue); /* 蓝曲线 */
    xu_str_append(out, "}"); /* 曲线对象结束 */
    /* 颜色。 */
    xu_json_num(out, &first, "saturation", p->saturation);
    xu_json_num(out, &first, "vibrance", p->vibrance);
    xu_json_num(out, &first, "hueShift", p->hueShift);
    xu_json_triple(out, &first, "colorBalanceShadow", p->colorBalanceShadow);
    xu_json_triple(out, &first, "colorBalanceMid", p->colorBalanceMid);
    xu_json_triple(out, &first, "colorBalanceHigh", p->colorBalanceHigh);
    xu_json_bool(out, &first, "splitToneEnabled", p->splitToneEnabled);
    xu_json_num(out, &first, "splitShadowHue", p->splitShadowHue);
    xu_json_num(out, &first, "splitShadowSat", p->splitShadowSat);
    xu_json_num(out, &first, "splitHighlightHue", p->splitHighlightHue);
    xu_json_num(out, &first, "splitHighlightSat", p->splitHighlightSat);
    xu_json_num(out, &first, "splitBalance", p->splitBalance);
    /* 八色区。 */
    xu_json_key(out, &first, "hsl"); /* 键 */
    xu_str_append(out, "["); /* 数组开始 */
    for (int i = 0; i < XU_HSL_BANDS; ++i)
    {
        /* 八组 */
        if (i) xu_str_append(out, ","); /* 逗号 */
        xu_str_appendf(out, "[%.6g,%.6g,%.6g]", p->hsl[i].hue, p->hsl[i].saturation, p->hsl[i].luminance); /* 三元组 */
    }
    xu_str_append(out, "]"); /* 数组结束 */
    /* 细节。 */
    xu_json_num(out, &first, "clarity", p->clarity);
    xu_json_num(out, &first, "dehaze", p->dehaze);
    xu_json_num(out, &first, "texture", p->texture);
    xu_json_num(out, &first, "sharpenAmount", p->sharpenAmount);
    xu_json_num(out, &first, "sharpenRadius", p->sharpenRadius);
    xu_json_num(out, &first, "sharpenThreshold", p->sharpenThreshold);
    xu_json_num(out, &first, "denoiseLuma", p->denoiseLuma);
    xu_json_num(out, &first, "denoiseChroma", p->denoiseChroma);
    /* 胶片。 */
    xu_json_str(out, &first, "filmStock", p->filmStock);
    xu_json_num(out, &first, "filmStrength", p->filmStrength);
    xu_json_num(out, &first, "filmExposure", p->filmExposure);
    xu_json_bool(out, &first, "autoExposure", p->autoExposure);
    xu_json_str(out, &first, "printStock", p->printStock);
    xu_json_num(out, &first, "printExposure", p->printExposure);
    xu_json_num(out, &first, "printY", p->printY);
    xu_json_num(out, &first, "printM", p->printM);
    xu_json_num(out, &first, "preflash", p->preflash);
    xu_json_bool(out, &first, "grainEnabled", p->grainEnabled);
    xu_json_num(out, &first, "grainAmount", p->grainAmount);
    xu_json_num(out, &first, "grainSize", p->grainSize);
    xu_json_num(out, &first, "grainRoughness", p->grainRoughness);
    xu_json_num(out, &first, "grainColor", p->grainColor);
    xu_json_bool(out, &first, "halationEnabled", p->halationEnabled);
    xu_json_num(out, &first, "halationAmount", p->halationAmount);
    xu_json_num(out, &first, "halationScale", p->halationScale);
    xu_json_num(out, &first, "halationProtect", p->halationProtect);
    xu_json_bool(out, &first, "glareEnabled", p->glareEnabled);
    xu_json_num(out, &first, "glareAmount", p->glareAmount);
    xu_json_num(out, &first, "glareThreshold", p->glareThreshold);
    xu_json_bool(out, &first, "diffusionEnabled", p->diffusionEnabled);
    xu_json_num(out, &first, "diffusionType", p->diffusionType);
    xu_json_num(out, &first, "diffusionStrength", p->diffusionStrength);
    xu_json_bool(out, &first, "contrastMaskEnabled", p->contrastMaskEnabled);
    xu_json_num(out, &first, "contrastMaskHighlights", p->contrastMaskHighlights);
    xu_json_num(out, &first, "contrastMaskShadows", p->contrastMaskShadows);
    xu_json_bool(out, &first, "sceneLatitudeEnabled", p->sceneLatitudeEnabled);
    xu_json_num(out, &first, "sceneHighRoom", p->sceneHighRoom);
    xu_json_num(out, &first, "sceneShadowRoom", p->sceneShadowRoom);
    xu_json_num(out, &first, "sceneRolloff", p->sceneRolloff);
    xu_json_num(out, &first, "lensBlur", p->lensBlur);
    xu_json_bool(out, &first, "edrEnabled", p->edrEnabled);
    xu_json_bool(out, &first, "vignetteEnabled", p->vignetteEnabled);
    xu_json_num(out, &first, "vignetteAmount", p->vignetteAmount);
    xu_json_num(out, &first, "vignetteMidpoint", p->vignetteMidpoint);
    xu_json_num(out, &first, "vignetteFeather", p->vignetteFeather);
    /* 特效。 */
    xu_json_num(out, &first, "effectType", p->effectType);
    xu_json_num(out, &first, "effectAmount", p->effectAmount);
    xu_json_num(out, &first, "effectRadius", p->effectRadius);
    xu_json_num(out, &first, "effectAngle", p->effectAngle);
    xu_json_num(out, &first, "posterizeLevels", p->posterizeLevels);
    xu_json_num(out, &first, "thresholdValue", p->thresholdValue);
    xu_json_bool(out, &first, "thresholdAdaptive", p->thresholdAdaptive);
    xu_json_bool(out, &first, "sobelOverlay", p->sobelOverlay);
    xu_json_num(out, &first, "pixelSize", p->pixelSize);
    xu_json_num(out, &first, "duotoneShadow", (double)(int)p->duotoneShadow);
    xu_json_num(out, &first, "duotoneHighlight", (double)(int)p->duotoneHighlight);
    xu_json_num(out, &first, "softGlowThreshold", p->softGlowThreshold);
    /* 视觉。 */
    xu_json_bool(out, &first, "cvEnabled", p->cvEnabled);
    xu_json_bool(out, &first, "cvUseGray", p->cvUseGray);
    xu_json_num(out, &first, "grayWeightR", p->grayWeightR);
    xu_json_num(out, &first, "grayWeightG", p->grayWeightG);
    xu_json_num(out, &first, "grayWeightB", p->grayWeightB);
    xu_json_num(out, &first, "meanRadius", p->meanRadius);
    xu_json_num(out, &first, "cvGamma", p->cvGamma);
    xu_json_num(out, &first, "cvToneFunction", p->cvToneFunction);
    xu_json_num(out, &first, "cvToneParam", p->cvToneParam);
    xu_json_bool(out, &first, "faceDetectEnabled", p->faceDetectEnabled);
    xu_json_bool(out, &first, "faceEnhance", p->faceEnhance);
    /* 水印。 */
    xu_json_bool(out, &first, "wmEnabled", p->wmEnabled);
    xu_json_str(out, &first, "wmText", p->wmText);
    xu_json_str(out, &first, "wmFontFamily", p->wmFontFamily);
    xu_json_num(out, &first, "wmSize", p->wmSize);
    xu_json_num(out, &first, "wmColor", (double)(int)p->wmColor);
    xu_json_num(out, &first, "wmOpacity", p->wmOpacity);
    xu_json_num(out, &first, "wmPosition", p->wmPosition);
    xu_json_num(out, &first, "wmRotation", p->wmRotation);
    xu_json_num(out, &first, "wmMargin", p->wmMargin);
    xu_json_bool(out, &first, "wmTile", p->wmTile);
    xu_json_str(out, &first, "wmImagePath", p->wmImagePath);
    xu_json_num(out, &first, "wmImageScale", p->wmImageScale);
    /* 导出。 */
    xu_json_num(out, &first, "exportQuality", p->exportQuality);
    xu_json_str(out, &first, "exportFormat", p->exportFormat);
    xu_json_bool(out, &first, "exportKeepMetadata", p->exportKeepMetadata);
    xu_json_str(out, &first, "exportFileNamePattern", p->exportFileNamePattern);
    xu_str_append(out, "}"); /* 对象结束 */
}

/* 内部：读字符串字段到定长数组。 */
static void xu_read_str(wchar_t* dst, size_t cap, const XuJson* o, const wchar_t* key)
{
    const wchar_t* s = xu_json_get_str(o, key); /* 取字符串 */
    if (s) xu_wide_copy(dst, cap, s); /* 有值才覆盖 */
}

/* 内部：读三元数组。 */
static void xu_read_triple(double v[3], const XuJson* o, const wchar_t* key)
{
    XuJson* a = xu_json_obj_get(o, key); /* 取成员 */
    if (!xu_json_is_arr(a) || xu_json_arr_count(a) < 3) return; /* 非法保留原值 */
    v[0] = xu_json_num_at(a, 0, v[0]); /* 逐项 */
    v[1] = xu_json_num_at(a, 1, v[1]);
    v[2] = xu_json_num_at(a, 2, v[2]);
}

/* 内部：读一条曲线数组。 */
static void xu_read_curve_array(XuCurve* c, const XuJson* arr)
{
    if (!xu_json_is_arr(arr)) return; /* 非法保留 */
    int n = xu_json_arr_count(arr); /* 点数 */
    if (n < 2) return; /* 至少两个 */
    if (n > XU_MAX_CURVE_POINTS) n = XU_MAX_CURVE_POINTS; /* 截断 */
    int k = 0; /* 实际写入 */
    for (int i = 0; i < n; ++i)
    {
        /* 逐点 */
        XuJson* pt = xu_json_arr_at(arr, i); /* 点对象 */
        if (!xu_json_is_obj(pt)) continue; /* 跳过非法 */
        c->x[k] = xu_json_get_num(pt, L"x", 0.0); /* 横坐标 */
        c->y[k] = xu_json_get_num(pt, L"y", 0.0); /* 纵坐标 */
        ++k; /* 计数 */
    }
    if (k >= 2)
    {
        c->count = k;
        xu_curve_normalize(c);
    } /* 写回并规范化 */
}

/* 公开：从 JSON 对象读参数；缺失字段保持当前值。 */
void xu_params_from_json(XuParams* p, const XuJson* o)
{
    if (!p || !o) return; /* 防空 */
    /* 一组局部宏，减少重复键盘劳动。 */
#define RD_NUM(field, key) p->field = xu_json_get_num(o, key, p->field)
#define RD_BOOL(field, key) p->field = xu_json_get_bool(o, key, p->field) ? TRUE : FALSE
#define RD_STR(field, key) xu_read_str(p->field, _countof(p->field), o, key)
    /* 几何。 */
    RD_NUM(quarterTurns, L"quarterTurns");
    RD_NUM(straighten, L"straighten");
    RD_BOOL(flipH, L"flipH");
    RD_BOOL(flipV, L"flipV");
    RD_BOOL(cropEnabled, L"cropEnabled");
    RD_NUM(cropX, L"cropX");
    RD_NUM(cropY, L"cropY");
    RD_NUM(cropW, L"cropW");
    RD_NUM(cropH, L"cropH");
    RD_BOOL(resizeEnabled, L"resizeEnabled");
    RD_NUM(resizeWidth, L"resizeWidth");
    RD_NUM(resizeHeight, L"resizeHeight");
    RD_BOOL(resizeKeepAspect, L"resizeKeepAspect");
    RD_STR(colorSpace, L"colorSpace");
    /* 白平衡。 */
    RD_NUM(temperature, L"temperature");
    RD_NUM(tint, L"tint");
    RD_BOOL(wbEnabled, L"wbEnabled");
    RD_NUM(wbShiftR, L"wbShiftR");
    RD_NUM(wbShiftG, L"wbShiftG");
    RD_NUM(wbShiftB, L"wbShiftB");
    /* 明暗。 */
    RD_NUM(exposure, L"exposure");
    RD_NUM(contrast, L"contrast");
    RD_NUM(highlights, L"highlights");
    RD_NUM(shadows, L"shadows");
    RD_NUM(whites, L"whites");
    RD_NUM(blacks, L"blacks");
    RD_NUM(brightness, L"brightness");
    RD_NUM(gamma, L"gamma");
    RD_NUM(blackPoint, L"blackPoint");
    RD_NUM(whitePoint, L"whitePoint");
    /* 曲线。 */
    XuJson* curve = xu_json_obj_get(o, L"curve"); /* 曲线对象 */
    if (xu_json_is_obj(curve))
    {
        /* 有曲线 */
        p->curve.enabled = xu_json_get_bool(curve, L"enabled", p->curve.enabled) ? TRUE : FALSE; /* 开关 */
        xu_read_curve_array(&p->curve.rgb, xu_json_obj_get(curve, L"rgb")); /* 主 */
        xu_read_curve_array(&p->curve.red, xu_json_obj_get(curve, L"red")); /* 红 */
        xu_read_curve_array(&p->curve.green, xu_json_obj_get(curve, L"green")); /* 绿 */
        xu_read_curve_array(&p->curve.blue, xu_json_obj_get(curve, L"blue")); /* 蓝 */
    }
    /* 颜色。 */
    RD_NUM(saturation, L"saturation");
    RD_NUM(vibrance, L"vibrance");
    RD_NUM(hueShift, L"hueShift");
    xu_read_triple(p->colorBalanceShadow, o, L"colorBalanceShadow"); /* 阴影平衡 */
    xu_read_triple(p->colorBalanceMid, o, L"colorBalanceMid"); /* 中间调 */
    xu_read_triple(p->colorBalanceHigh, o, L"colorBalanceHigh"); /* 高光 */
    RD_BOOL(splitToneEnabled, L"splitToneEnabled");
    RD_NUM(splitShadowHue, L"splitShadowHue");
    RD_NUM(splitShadowSat, L"splitShadowSat");
    RD_NUM(splitHighlightHue, L"splitHighlightHue");
    RD_NUM(splitHighlightSat, L"splitHighlightSat");
    RD_NUM(splitBalance, L"splitBalance");
    XuJson* hsl = xu_json_obj_get(o, L"hsl"); /* 八色区数组 */
    if (xu_json_is_arr(hsl))
    {
        /* 有效 */
        int n = xu_json_arr_count(hsl);
        if (n > XU_HSL_BANDS) n = XU_HSL_BANDS; /* 截断 */
        for (int i = 0; i < n; ++i)
        {
            /* 逐区 */
            XuJson* band = xu_json_arr_at(hsl, i); /* 三元数组 */
            if (!xu_json_is_arr(band) || xu_json_arr_count(band) < 3) continue; /* 跳过非法 */
            p->hsl[i].hue = xu_json_num_at(band, 0, p->hsl[i].hue); /* 色相 */
            p->hsl[i].saturation = xu_json_num_at(band, 1, p->hsl[i].saturation); /* 饱和 */
            p->hsl[i].luminance = xu_json_num_at(band, 2, p->hsl[i].luminance); /* 明度 */
        }
    }
    /* 细节。 */
    RD_NUM(clarity, L"clarity");
    RD_NUM(dehaze, L"dehaze");
    RD_NUM(texture, L"texture");
    RD_NUM(sharpenAmount, L"sharpenAmount");
    RD_NUM(sharpenRadius, L"sharpenRadius");
    RD_NUM(sharpenThreshold, L"sharpenThreshold");
    RD_NUM(denoiseLuma, L"denoiseLuma");
    RD_NUM(denoiseChroma, L"denoiseChroma");
    /* 胶片。 */
    RD_STR(filmStock, L"filmStock");
    RD_NUM(filmStrength, L"filmStrength");
    RD_NUM(filmExposure, L"filmExposure");
    RD_BOOL(autoExposure, L"autoExposure");
    RD_STR(printStock, L"printStock");
    RD_NUM(printExposure, L"printExposure");
    RD_NUM(printY, L"printY");
    RD_NUM(printM, L"printM");
    RD_NUM(preflash, L"preflash");
    RD_BOOL(grainEnabled, L"grainEnabled");
    RD_NUM(grainAmount, L"grainAmount");
    RD_NUM(grainSize, L"grainSize");
    RD_NUM(grainRoughness, L"grainRoughness");
    RD_NUM(grainColor, L"grainColor");
    RD_BOOL(halationEnabled, L"halationEnabled");
    RD_NUM(halationAmount, L"halationAmount");
    RD_NUM(halationScale, L"halationScale");
    RD_NUM(halationProtect, L"halationProtect");
    RD_BOOL(glareEnabled, L"glareEnabled");
    RD_NUM(glareAmount, L"glareAmount");
    RD_NUM(glareThreshold, L"glareThreshold");
    RD_BOOL(diffusionEnabled, L"diffusionEnabled");
    RD_NUM(diffusionType, L"diffusionType");
    RD_NUM(diffusionStrength, L"diffusionStrength");
    RD_BOOL(contrastMaskEnabled, L"contrastMaskEnabled");
    RD_NUM(contrastMaskHighlights, L"contrastMaskHighlights");
    RD_NUM(contrastMaskShadows, L"contrastMaskShadows");
    RD_BOOL(sceneLatitudeEnabled, L"sceneLatitudeEnabled");
    RD_NUM(sceneHighRoom, L"sceneHighRoom");
    RD_NUM(sceneShadowRoom, L"sceneShadowRoom");
    RD_NUM(sceneRolloff, L"sceneRolloff");
    RD_NUM(lensBlur, L"lensBlur");
    RD_BOOL(edrEnabled, L"edrEnabled");
    RD_BOOL(vignetteEnabled, L"vignetteEnabled");
    RD_NUM(vignetteAmount, L"vignetteAmount");
    RD_NUM(vignetteMidpoint, L"vignetteMidpoint");
    RD_NUM(vignetteFeather, L"vignetteFeather");
    /* 特效。 */
    RD_NUM(effectType, L"effectType");
    RD_NUM(effectAmount, L"effectAmount");
    RD_NUM(effectRadius, L"effectRadius");
    RD_NUM(effectAngle, L"effectAngle");
    RD_NUM(posterizeLevels, L"posterizeLevels");
    RD_NUM(thresholdValue, L"thresholdValue");
    RD_BOOL(thresholdAdaptive, L"thresholdAdaptive");
    RD_BOOL(sobelOverlay, L"sobelOverlay");
    RD_NUM(pixelSize, L"pixelSize");
    p->duotoneShadow = (XuPixel)(int)
    xu_json_get_num(o, L"duotoneShadow", (double)(int)p->duotoneShadow); /* 暗部色 */
    p->duotoneHighlight = (XuPixel)(int)
    xu_json_get_num(o, L"duotoneHighlight", (double)(int)p->duotoneHighlight); /* 亮部色 */
    RD_NUM(softGlowThreshold, L"softGlowThreshold");
    /* 视觉。 */
    RD_BOOL(cvEnabled, L"cvEnabled");
    RD_BOOL(cvUseGray, L"cvUseGray");
    RD_NUM(grayWeightR, L"grayWeightR");
    RD_NUM(grayWeightG, L"grayWeightG");
    RD_NUM(grayWeightB, L"grayWeightB");
    RD_NUM(meanRadius, L"meanRadius");
    RD_NUM(cvGamma, L"cvGamma");
    RD_NUM(cvToneFunction, L"cvToneFunction");
    RD_NUM(cvToneParam, L"cvToneParam");
    RD_BOOL(faceDetectEnabled, L"faceDetectEnabled");
    RD_BOOL(faceEnhance, L"faceEnhance");
    /* 水印。 */
    RD_BOOL(wmEnabled, L"wmEnabled");
    RD_STR(wmText, L"wmText");
    RD_STR(wmFontFamily, L"wmFontFamily");
    RD_NUM(wmSize, L"wmSize");
    p->wmColor = (XuPixel)(int)
    xu_json_get_num(o, L"wmColor", (double)(int)p->wmColor); /* 颜色 */
    RD_NUM(wmOpacity, L"wmOpacity");
    RD_NUM(wmPosition, L"wmPosition");
    RD_NUM(wmRotation, L"wmRotation");
    RD_NUM(wmMargin, L"wmMargin");
    RD_BOOL(wmTile, L"wmTile");
    RD_STR(wmImagePath, L"wmImagePath");
    RD_NUM(wmImageScale, L"wmImageScale");
    /* 导出。 */
    RD_NUM(exportQuality, L"exportQuality");
    RD_STR(exportFormat, L"exportFormat");
    RD_BOOL(exportKeepMetadata, L"exportKeepMetadata");
    RD_STR(exportFileNamePattern, L"exportFileNamePattern");
#undef RD_NUM
#undef RD_BOOL
#undef RD_STR
}