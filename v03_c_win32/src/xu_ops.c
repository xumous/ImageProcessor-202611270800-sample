/* =============================================================================
 * xu_ops.c —— 手写像素算子（基础/模糊/卷积/风格/氛围）
 * 作者：徐某
 * 每个函数都遵循同一条纪律：不原地改输入，返回新图。模糊族用行/列前缀和把
 * 复杂度压到 O(1)/像素；徐某当年就是靠这一手把 24MP 的预览拖到可接受速度的。
 * ========================================================================== */
#include "xu_ops.h"

/* 取像素亮度（0..255）的小工具。 */
static double xu_p_luma(XuPixel p) { return xu_luma709(XU_R(p), XU_G(p), XU_B(p)); }
/* 取较小整数。 */
static int xu_imin(int a, int b) { return a < b ? a : b; }
/* 取较大整数。 */
static int xu_imax(int a, int b) { return a > b ? a : b; }

/* 三通道 LUT：一次遍历完成映射，保留 alpha。 */
XuImage* xu_ops_apply_channel_luts(const XuImage* src, const int lr[256], const int lg[256], const int lb[256])
{
    if (!src) return NULL; /* 防空 */
    XuImage* dst = xu_image_clone(src); /* 复制 */
    if (!dst) return NULL; /* 失败 */
    size_t n = (size_t)src->w * src->h; /* 像素总数 */
    for (size_t i = 0; i < n; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 原像素 */
        dst->px[i] = XU_ARGB(XU_A(p), lr[XU_R(p)], lg[XU_G(p)], lb[XU_B(p)]); /* 查表 */
    }
    return dst; /* 返回 */
}

/* 曝光：线性光乘 2^EV，再编码回 sRGB。 */
XuImage* xu_ops_exposure(const XuImage* src, double ev)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(ev) < 1e-6) return xu_image_clone(src); /* 无需 */
    double gain = pow(2.0, ev); /* 线性增益 */
    int lut[256]; /* 单通道表 */
    for (int i = 0; i < 256; ++i) lut[i] = xu_unit_to_byte(xu_linear_to_srgb(xu_srgb_to_linear(i / 255.0) * gain));
    /* 物理正确 */
    return xu_ops_apply_channel_luts(src, lut, lut, lut); /* 应用 */
}

/* 亮度/对比：围绕 0.5 中灰拉伸。 */
XuImage* xu_ops_brightness_contrast(const XuImage* src, double brightness, double contrast)
{
    if (!src) return NULL; /* 防空 */
    double b = brightness / 100.0; /* 亮度归一 */
    double c = 1.0 + contrast / 100.0; /* 对比系数 */
    int lut[256]; /* 表 */
    for (int i = 0; i < 256; ++i)
    {
        /* 构建 */
        double v = i / 255.0; /* 输入 */
        v = (v - 0.5) * c + 0.5 + b * 0.5; /* 公式 */
        lut[i] = xu_unit_to_byte(v); /* 转字节 */
    }
    return xu_ops_apply_channel_luts(src, lut, lut, lut); /* 应用 */
}

/* 高光/阴影恢复：按亮度掩膜加减。 */
XuImage* xu_ops_highlights_shadows(const XuImage* src, double highlights, double shadows)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(highlights) < 1e-6 && fabs(shadows) < 1e-6) return xu_image_clone(src); /* 无需 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    double hi = highlights / 100.0; /* 高光系数 */
    double sh = shadows / 100.0; /* 阴影系数 */
    size_t n = (size_t)src->w * src->h; /* 像素总数 */
    for (size_t i = 0; i < n; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double r = XU_R(p) / 255.0; /* 红 */
        double g = XU_G(p) / 255.0; /* 绿 */
        double b = XU_B(p) / 255.0; /* 蓝 */
        double luma = xu_luma709f(r, g, b); /* 亮度 */
        double delta = hi * luma * luma * 0.45 + sh * (1.0 - luma) * (1.0 - luma) * 0.45; /* 增量 */
        dst->px[i] = XU_ARGB(XU_A(p), xu_unit_to_byte(r + delta), xu_unit_to_byte(g + delta),
                             xu_unit_to_byte(b + delta)); /* 写回 */
    }
    return dst; /* 返回 */
}

/* 白平衡：6500K 基准增益 + 色调 + 三通道微调。 */
XuImage* xu_ops_white_balance(const XuImage* src, double temp, double tint, double sR, double sG, double sB)
{
    if (!src) return NULL; /* 防空 */
    double br, bg, bb, tr, tg, tb; /* 白点 */
    xu_kelvin_to_rgb(6500.0, &br, &bg, &bb); /* 基准 */
    xu_kelvin_to_rgb(temp, &tr, &tg, &tb); /* 目标 */
    double gainR = tr > 1e-4 ? br / tr : 4.0; /* 红增益 */
    double gainG = tg > 1e-4 ? bg / tg : 4.0; /* 绿增益 */
    double gainB = tb > 1e-4 ? bb / tb : 4.0; /* 蓝增益 */
    gainG *= 1.0 / (1.0 + tint / 200.0); /* 色调：正=洋红 */
    gainR *= exp(sR / 100.0); /* 红微调 */
    gainG *= exp(sG / 100.0); /* 绿微调 */
    gainB *= exp(sB / 100.0); /* 蓝微调 */
    gainR = xu_clamp(gainR, 0.2, 5.0); /* 限制 */
    gainG = xu_clamp(gainG, 0.2, 5.0); /* 限制 */
    gainB = xu_clamp(gainB, 0.2, 5.0); /* 限制 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    size_t n = (size_t)src->w * src->h; /* 总数 */
    for (size_t i = 0; i < n; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        dst->px[i] = XU_ARGB(XU_A(p), xu_unit_to_byte(XU_R(p) / 255.0 * gainR),
                             xu_unit_to_byte(XU_G(p) / 255.0 * gainG),
                             xu_unit_to_byte(XU_B(p) / 255.0 * gainB)); /* 三通道乘增益 */
    }
    return dst; /* 返回 */
}

/* 饱和度/自然饱和度/色相旋转。 */
XuImage* xu_ops_color_adjust(const XuImage* src, double sat, double vib, double hue)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(sat) < 1e-6 && fabs(vib) < 1e-6 && fabs(hue) < 1e-6) return xu_image_clone(src); /* 无需 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    double satFactor = 1.0 + sat / 100.0; /* 饱和系数 */
    double vibFactor = vib / 100.0; /* 自然饱和系数 */
    int doHue = fabs(hue) > 1e-6; /* 是否需要 HSV */
    size_t n = (size_t)src->w * src->h; /* 总数 */
    for (size_t i = 0; i < n; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double r = XU_R(p) / 255.0; /* 红 */
        double g = XU_G(p) / 255.0; /* 绿 */
        double b = XU_B(p) / 255.0; /* 蓝 */
        if (doHue)
        {
            /* 色相旋转 */
            double h, s, v;
            xu_rgb_to_hsv(r, g, b, &h, &s, &v); /* 转 HSV */
            h = fmod(h + hue + 360.0, 360.0); /* 旋转 */
            xu_hsv_to_rgb(h, s, v, &r, &g, &b); /* 转回 */
        }
        double luma = xu_luma709f(r, g, b); /* 亮度 */
        r = xu_lerp(luma, r, satFactor); /* 饱和 */
        g = xu_lerp(luma, g, satFactor); /* 饱和 */
        b = xu_lerp(luma, b, satFactor); /* 饱和 */
        double maxC = r > g ? (r > b ? r : b) : (g > b ? g : b); /* 最大通道 */
        double minC = r < g ? (r < b ? r : b) : (g < b ? g : b); /* 最小通道 */
        double curSat = maxC <= 1e-6 ? 0.0 : (maxC - minC) / maxC; /* 当前饱和 */
        double vv = vibFactor * (1.0 - curSat) * 0.8; /* 低饱和增强更多 */
        r = xu_lerp(luma, r, 1.0 + vv); /* 自然饱和 */
        g = xu_lerp(luma, g, 1.0 + vv); /* 自然饱和 */
        b = xu_lerp(luma, b, 1.0 + vv); /* 自然饱和 */
        dst->px[i] = XU_ARGB(XU_A(p), xu_unit_to_byte(r), xu_unit_to_byte(g), xu_unit_to_byte(b)); /* 写回 */
    }
    return dst; /* 返回 */
}

/* 伽马：f(x)=(x)^(1/gamma)。 */
XuImage* xu_ops_gamma(const XuImage* src, double gamma)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(gamma - 1.0) < 1e-6) return xu_image_clone(src); /* 无需 */
    double inv = 1.0 / (gamma > 0.01 ? gamma : 0.01); /* 指数 */
    int lut[256]; /* 表 */
    for (int i = 0; i < 256; ++i) lut[i] = xu_unit_to_byte(pow(i / 255.0, inv)); /* 构建 */
    return xu_ops_apply_channel_luts(src, lut, lut, lut); /* 应用 */
}

/* 灰度：整数权重可为负，权重和归一。 */
XuImage* xu_ops_grayscale(const XuImage* src, int wr, int wg, int wb)
{
    if (!src) return NULL; /* 防空 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    int sum = abs(wr) + abs(wg) + abs(wb);
    if (sum < 1) sum = 1; /* 权重和 */
    size_t n = (size_t)src->w * src->h; /* 总数 */
    for (size_t i = 0; i < n; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        int gray = xu_clamp_i((XU_R(p) * wr + XU_G(p) * wg + XU_B(p) * wb) / sum, 0, 255); /* 加权 */
        dst->px[i] = XU_ARGB(XU_A(p), gray, gray, gray); /* 写灰度 */
    }
    return dst; /* 返回 */
}

/* 单通道盒式模糊：行/列前缀和，O(1)/像素。 */
static void xu_ops_blur_plane(const int* plane, int* out, int w, int h, int r)
{
    if (!plane || !out || w < 1 || h < 1) return; /* 参数保护 */
    if (r < 0) r = 0; /* 半径非负 */
    int maxdim = w > h ? w : h; /* 最大边 */
    long long* prefix = (long long*)malloc(sizeof(long long) * (size_t)(maxdim + 1)); /* 前缀和 */
    int* tmp = (int*)malloc(sizeof(int) * (size_t)w * (size_t)h); /* 横向结果 */
    if (!prefix || !tmp)
    {
        if (prefix) free(prefix);
        if (tmp) free(tmp);
        return;
    } /* 失败 */
    for (int y = 0; y < h; ++y)
    {
        /* 每行独立 */
        const int* row = plane + (size_t)y * w; /* 源行 */
        prefix[0] = 0; /* 前缀起点 */
        for (int x = 0; x < w; ++x) prefix[x + 1] = prefix[x] + row[x]; /* 构建前缀 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            int l = x - r < 0 ? 0 : x - r; /* 左边界 */
            int rr = x + r >= w ? w - 1 : x + r; /* 右边界 */
            tmp[(size_t)y * w + x] = (int)((prefix[rr + 1] - prefix[l]) / (rr - l + 1)); /* 均值 */
        }
    }
    for (int x = 0; x < w; ++x)
    {
        /* 每列独立 */
        prefix[0] = 0; /* 前缀起点 */
        for (int y = 0; y < h; ++y) prefix[y + 1] = prefix[y] + tmp[(size_t)y * w + x]; /* 列前缀 */
        for (int y = 0; y < h; ++y)
        {
            /* 逐行 */
            int t = y - r < 0 ? 0 : y - r; /* 上边界 */
            int b = y + r >= h ? h - 1 : y + r; /* 下边界 */
            out[(size_t)y * w + x] = (int)((prefix[b + 1] - prefix[t]) / (b - t + 1)); /* 均值 */
        }
    }
    free(prefix);
    free(tmp); /* 释放临时 */
}

/* 盒式模糊：三通道分别处理，保留 alpha。 */
XuImage* xu_ops_box_blur(const XuImage* src, int radius)
{
    if (!src) return NULL; /* 防空 */
    if (radius <= 0) return xu_image_clone(src); /* 半径非法 */
    int w = src->w, h = src->h; /* 尺寸 */
    int r = radius; /* 半径 */
    int limit = xu_imax(w, h) / 2;
    if (limit < 1) limit = 1; /* 上限 */
    if (r > limit) r = limit; /* 限幅 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    int* plane = (int*)malloc(sizeof(int) * (size_t)w * (size_t)h); /* 单通道平面 */
    int* blurred = (int*)malloc(sizeof(int) * (size_t)w * (size_t)h); /* 模糊结果 */
    if (!plane || !blurred)
    {
        if (plane) free(plane);
        if (blurred) free(blurred);
        return dst;
    } /* 失败 */
    for (int ch = 0; ch < 3; ++ch)
    {
        /* 三个通道 */
        int shift = ch == 0 ? 16 : (ch == 1 ? 8 : 0); /* 位偏移 */
        for (size_t i = 0; i < (size_t)w * h; ++i) plane[i] = (int)((dst->px[i] >> shift) & 0xFF); /* 提取 */
        xu_ops_blur_plane(plane, blurred, w, h, r); /* 模糊 */
        for (size_t i = 0; i < (size_t)w * h; ++i)
        {
            /* 写回 */
            XuPixel p = dst->px[i]; /* 原像素 */
            int rr = ch == 0 ? blurred[i] : XU_R(p); /* 红 */
            int gg = ch == 1 ? blurred[i] : XU_G(p); /* 绿 */
            int bb = ch == 2 ? blurred[i] : XU_B(p); /* 蓝 */
            dst->px[i] = XU_ARGB(XU_A(p), rr, gg, bb); /* 合成 */
        }
    }
    free(plane);
    free(blurred); /* 释放 */
    return dst; /* 返回 */
}

/* 均值滤波：半径 0 不处理。 */
XuImage* xu_ops_mean_filter(const XuImage* src, int radius)
{
    return radius <= 0 ? (src ? xu_image_clone(src) : NULL) : xu_ops_box_blur(src, radius); /* 复用 */
}

/* 高斯模糊：三次盒式近似。 */
XuImage* xu_ops_gaussian_blur(const XuImage* src, double sigma)
{
    if (!src) return NULL; /* 防空 */
    if (sigma <= 0.1) return xu_image_clone(src); /* 太小 */
    int r1 = xu_imax(1, xu_round_i(sigma * 0.75)); /* 第一次半径 */
    int r2 = xu_imax(1, xu_round_i(sigma * 0.6)); /* 第二次半径 */
    XuImage* result = xu_ops_box_blur(src, r1); /* 第一次 */
    if (!result) return NULL; /* 失败 */
    XuImage* second = xu_ops_box_blur(result, r2); /* 第二次 */
    xu_image_unref(result); /* 释放中间 */
    if (!second) return NULL; /* 失败 */
    XuImage* third = xu_ops_box_blur(second, r1); /* 第三次 */
    xu_image_unref(second); /* 释放中间 */
    return third; /* 返回 */
}

/* 动感模糊：沿角度双线性采样。 */
XuImage* xu_ops_motion_blur(const XuImage* src, double angle, int len)
{
    if (!src) return NULL; /* 防空 */
    if (len <= 1) return xu_image_clone(src); /* 无需 */
    int w = src->w, h = src->h; /* 尺寸 */
    double rad = angle * XU_DEG2RAD; /* 转弧度 */
    double dx = cos(rad), dy = sin(rad); /* 方向 */
    int half = len / 2;
    if (half < 1) half = 1; /* 半长 */
    XuImage* dst = xu_image_new(w, h); /* 输出 */
    if (!dst) return NULL; /* 失败 */
    double samples = half * 2 + 1; /* 样本数 */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            double a = 0, r = 0, g = 0, b = 0; /* 累加 */
            for (int k = -half; k <= half; ++k)
            {
                /* 沿方向 */
                XuPixel p = xu_image_sample(src, x + dx * k, y + dy * k); /* 采样 */
                a += XU_A(p);
                r += XU_R(p);
                g += XU_G(p);
                b += XU_B(p); /* 累加 */
            }
            dst->px[(size_t)y * w + x] = XU_ARGB((int)(a / samples + 0.5), (int)(r / samples + 0.5),
                                                 (int)(g / samples + 0.5), (int)(b / samples + 0.5)); /* 平均 */
        }
    }
    return dst; /* 返回 */
}

/* 径向模糊：向中心缩放采样。 */
XuImage* xu_ops_radial_blur(const XuImage* src, int strength)
{
    if (!src) return NULL; /* 防空 */
    if (strength <= 0) return xu_image_clone(src); /* 无需 */
    int w = src->w, h = src->h; /* 尺寸 */
    double cx = (w - 1) / 2.0, cy = (h - 1) / 2.0; /* 中心 */
    int samples = xu_clamp_i(strength, 4, 24); /* 采样数 */
    XuImage* dst = xu_image_new(w, h); /* 输出 */
    if (!dst) return NULL; /* 失败 */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            double a = 0, r = 0, g = 0, b = 0; /* 累加 */
            for (int k = 0; k < samples; ++k)
            {
                /* 径向 */
                double t = 1.0 - (double)k / samples * (strength / 100.0); /* 缩放 */
                XuPixel p = xu_image_sample(src, cx + (x - cx) * t, cy + (y - cy) * t); /* 采样 */
                a += XU_A(p);
                r += XU_R(p);
                g += XU_G(p);
                b += XU_B(p); /* 累加 */
            }
            dst->px[(size_t)y * w + x] = XU_ARGB((int)(a / samples + 0.5), (int)(r / samples + 0.5),
                                                 (int)(g / samples + 0.5), (int)(b / samples + 0.5)); /* 平均 */
        }
    }
    return dst; /* 返回 */
}

/* 反锐化掩模：p + (p-blur)*amount，带阈值。 */
XuImage* xu_ops_unsharp_mask(const XuImage* src, double radius, double amount, double threshold)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(amount) <= 1e-6) return xu_image_clone(src); /* 无需 */
    XuImage* blurred = xu_ops_gaussian_blur(src, radius > 0.3 ? radius : 0.3); /* 模糊 */
    if (!blurred) return NULL; /* 失败 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        xu_image_unref(blurred);
        return NULL;
    } /* 失败 */
    double thr = threshold * 2.55; /* 阈值换算 */
    size_t n = (size_t)src->w * src->h; /* 总数 */
    for (size_t i = 0; i < n; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i], bp = blurred->px[i]; /* 原与模糊 */
        int dr = XU_R(p) - XU_R(bp); /* 红差 */
        int dg = XU_G(p) - XU_G(bp); /* 绿差 */
        int db = XU_B(p) - XU_B(bp); /* 蓝差 */
        int maxDiff = abs(dr);
        if (abs(dg) > maxDiff) maxDiff = abs(dg);
        if (abs(db) > maxDiff) maxDiff = abs(db); /* 最大差 */
        if (maxDiff < thr) continue; /* 低于阈值跳过 */
        dst->px[i] = XU_ARGB(XU_A(p),
                             xu_clamp_i((int)(XU_R(p) + dr * amount), 0, 255),
                             xu_clamp_i((int)(XU_G(p) + dg * amount), 0, 255),
                             xu_clamp_i((int)(XU_B(p) + db * amount), 0, 255)); /* 锐化 */
    }
    xu_image_unref(blurred); /* 释放 */
    return dst; /* 返回 */
}

/* 降噪：3×3 双边 + 色度降噪。 */
XuImage* xu_ops_denoise(const XuImage* src, double luma, double chroma)
{
    if (!src) return NULL; /* 防空 */
    if (luma <= 0 && chroma <= 0) return xu_image_clone(src); /* 无需 */
    int w = src->w, h = src->h; /* 尺寸 */
    double sigma = luma / 100.0 * 55.0;
    if (sigma < 1.0) sigma = 1.0; /* 相似度 */
    XuImage* tmp = xu_image_new(w, h); /* 中间 */
    if (!tmp) return NULL; /* 失败 */
    double keep = 1.0 - luma / 200.0; /* 中心保留 */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            XuPixel center = src->px[(size_t)y * w + x]; /* 中心 */
            double sumR = 0, sumG = 0, sumB = 0, sumW = 0; /* 加权 */
            for (int dy = -1; dy <= 1; ++dy)
            {
                /* 3×3 */
                for (int dx = -1; dx <= 1; ++dx)
                {
                    /* 3×3 */
                    XuPixel p = xu_image_get(src, x + dx, y + dy); /* 邻域 */
                    double diff = abs(XU_R(p) - XU_R(center)) + abs(XU_G(p) - XU_G(center)) + abs(
                        XU_B(p) - XU_B(center)); /* 颜色差 */
                    double weight = exp(-(diff * diff) / (2.0 * sigma * sigma + 1e-6)); /* 双边权重 */
                    sumR += XU_R(p) * weight;
                    sumG += XU_G(p) * weight;
                    sumB += XU_B(p) * weight;
                    sumW += weight; /* 累加 */
                }
            }
            if (sumW <= 1e-9) sumW = 1.0; /* 防除零 */
            tmp->px[(size_t)y * w + x] = XU_ARGB(XU_A(center),
                                                 xu_clamp_i((int)(XU_R(center) * keep + sumR / sumW * (1.0 - keep)), 0,
                                                            255),
                                                 xu_clamp_i((int)(XU_G(center) * keep + sumG / sumW * (1.0 - keep)), 0,
                                                            255),
                                                 xu_clamp_i((int)(XU_B(center) * keep + sumB / sumW * (1.0 - keep)), 0,
                                                            255)); /* 混合 */
        }
    }
    if (chroma <= 0) return tmp; /* 无色度降噪 */
    XuImage* blurred = xu_ops_box_blur(tmp, 1); /* 轻微模糊 */
    if (!blurred) return tmp; /* 失败则返回中间 */
    double mix = chroma / 100.0 * 0.7; /* 混合比例 */
    for (size_t i = 0; i < (size_t)w * h; ++i)
    {
        /* 逐个 */
        XuPixel p = tmp->px[i], bp = blurred->px[i]; /* 原与模糊 */
        double y0 = xu_p_luma(p), y1 = xu_p_luma(bp); /* 两个亮度 */
        double dr = (XU_R(bp) - y1) - (XU_R(p) - y0); /* 红色度差 */
        double dg = (XU_G(bp) - y1) - (XU_G(p) - y0); /* 绿色度差 */
        double db = (XU_B(bp) - y1) - (XU_B(p) - y0); /* 蓝色度差 */
        tmp->px[i] = XU_ARGB(XU_A(p),
                             xu_clamp_i((int)(XU_R(p) + dr * mix), 0, 255),
                             xu_clamp_i((int)(XU_G(p) + dg * mix), 0, 255),
                             xu_clamp_i((int)(XU_B(p) + db * mix), 0, 255)); /* 写回 */
    }
    xu_image_unref(blurred); /* 释放 */
    return tmp; /* 返回 */
}

/* 清晰度：大半径反锐化。 */
XuImage* xu_ops_clarity(const XuImage* src, double amount, int radius)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(amount) < 1e-6) return xu_image_clone(src); /* 无需 */
    return xu_ops_unsharp_mask(src, radius > 2 ? radius : 2, amount / 100.0 * 0.9, 0.0); /* 复用 */
}

/* 去雾：暗通道先验简化版；负值加雾。 */
XuImage* xu_ops_dehaze(const XuImage* src, double amount)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(amount) < 1e-6) return xu_image_clone(src); /* 无需 */
    int w = src->w, h = src->h; /* 尺寸 */
    int radius = xu_imin(w, h) / 40;
    if (radius < 2) radius = 2; /* 半径 */
    XuImage* veil = xu_ops_box_blur(src, radius); /* 雾层 */
    if (!veil) return NULL; /* 失败 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        xu_image_unref(veil);
        return NULL;
    } /* 失败 */
    double k = amount / 100.0; /* 强度 */
    for (size_t i = 0; i < (size_t)w * h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i], v = veil->px[i]; /* 原与雾 */
        if (k < 0)
        {
            /* 加雾 */
            double mix = xu_clamp(-k, 0.0, 1.0) * 0.85; /* 混合比例 */
            double tr = XU_R(v) * 0.55 + 245 * 0.45; /* 目标雾色 */
            double tg = XU_G(v) * 0.55 + 245 * 0.45; /* 绿 */
            double tb = XU_B(v) * 0.55 + 245 * 0.45; /* 蓝 */
            dst->px[i] = XU_ARGB(XU_A(p),
                                 xu_clamp_i((int)(XU_R(p) * (1 - mix) + tr * mix), 0, 255),
                                 xu_clamp_i((int)(XU_G(p) * (1 - mix) + tg * mix), 0, 255),
                                 xu_clamp_i((int)(XU_B(p) * (1 - mix) + tb * mix), 0, 255)); /* 混合 */
        }
        else
        {
            /* 去雾 */
            int dark = XU_R(v);
            int g = XU_G(v), b = XU_B(v);
            if (g < dark) dark = g;
            if (b < dark) dark = b; /* 暗通道 */
            double t = xu_clamp(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0); /* 透射率 */
            double add = (1.0 - t) * 0.15; /* 附加项 */
            dst->px[i] = XU_ARGB(XU_A(p),
                                 xu_unit_to_byte((XU_R(p) / 255.0 - 0.9 * (1 - t)) / t + add),
                                 xu_unit_to_byte((XU_G(p) / 255.0 - 0.9 * (1 - t)) / t + add),
                                 xu_unit_to_byte((XU_B(p) / 255.0 - 0.9 * (1 - t)) / t + add)); /* 去雾 */
        }
    }
    xu_image_unref(veil); /* 释放 */
    return dst; /* 返回 */
}

/* 3×3 卷积；gray=1 输出灰度。 */
XuImage* xu_ops_convolve3x3(const XuImage* src, const double kernel[9], double bias, int gray)
{
    if (!src || !kernel) return NULL; /* 防空 */
    int w = src->w, h = src->h; /* 尺寸 */
    XuImage* dst = xu_image_new(w, h); /* 输出 */
    if (!dst) return NULL; /* 失败 */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            double sumR = 0, sumG = 0, sumB = 0; /* 累加 */
            for (int ky = -1; ky <= 1; ++ky)
            {
                /* 核行 */
                for (int kx = -1; kx <= 1; ++kx)
                {
                    /* 核列 */
                    XuPixel p = xu_image_get(src, x + kx, y + ky); /* 邻域 */
                    double k = kernel[(ky + 1) * 3 + (kx + 1)]; /* 系数 */
                    sumR += XU_R(p) * k;
                    sumG += XU_G(p) * k;
                    sumB += XU_B(p) * k; /* 累加 */
                }
            }
            int alpha = XU_A(src->px[(size_t)y * w + x]); /* alpha */
            if (gray)
            {
                /* 灰度输出 */
                int g = xu_clamp_i((int)((sumR + sumG + sumB) / 3.0 + bias + 0.5), 0, 255); /* 平均 */
                dst->px[(size_t)y * w + x] = XU_ARGB(alpha, g, g, g); /* 写灰度 */
            }
            else
            {
                /* 彩色输出 */
                dst->px[(size_t)y * w + x] = XU_ARGB(alpha,
                                                     xu_clamp_i((int)(sumR + bias + 0.5), 0, 255),
                                                     xu_clamp_i((int)(sumG + bias + 0.5), 0, 255),
                                                     xu_clamp_i((int)(sumB + bias + 0.5), 0, 255)); /* 写彩色 */
            }
        }
    }
    return dst; /* 返回 */
}

/* Sobel 边缘强度图。 */
XuImage* xu_ops_sobel(const XuImage* src)
{
    if (!src) return NULL; /* 防空 */
    XuImage* gray = xu_ops_grayscale(src, 1, 1, 1); /* 灰度 */
    if (!gray) return NULL; /* 失败 */
    int w = src->w, h = src->h; /* 尺寸 */
    XuImage* dst = xu_image_new(w, h); /* 输出 */
    if (!dst)
    {
        xu_image_unref(gray);
        return NULL;
    } /* 失败 */
    int kx[9] = {-1, 0, 1, -2, 0, 2, -1, 0, 1}; /* 横向核 */
    int ky[9] = {-1, -2, -1, 0, 0, 0, 1, 2, 1}; /* 纵向核 */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            int gx = 0, gy = 0; /* 梯度 */
            for (int j = -1; j <= 1; ++j)
            {
                /* 核行 */
                for (int i = -1; i <= 1; ++i)
                {
                    /* 核列 */
                    int v = XU_R(xu_image_get(gray, x + i, y + j)); /* 灰度值 */
                    int idx = (j + 1) * 3 + (i + 1); /* 下标 */
                    gx += v * kx[idx];
                    gy += v * ky[idx]; /* 累加 */
                }
            }
            int mag = xu_clamp_i((int)sqrt((double)(gx * gx + gy * gy)), 0, 255); /* 幅值 */
            dst->px[(size_t)y * w + x] = XU_ARGB(255, mag, mag, mag); /* 灰度边缘 */
        }
    }
    xu_image_unref(gray); /* 释放 */
    return dst; /* 返回 */
}

/* Sobel 叠加：边缘处压暗绿蓝并加红。 */
XuImage* xu_ops_sobel_overlay(const XuImage* src, int threshold, double opacity)
{
    if (!src) return NULL; /* 防空 */
    XuImage* edges = xu_ops_sobel(src); /* 边缘 */
    if (!edges) return NULL; /* 失败 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        xu_image_unref(edges);
        return NULL;
    } /* 失败 */
    double a = xu_clamp(opacity, 0.0, 1.0); /* 不透明度 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        int e = XU_R(edges->px[i]); /* 边缘强度 */
        if (e < threshold) continue; /* 低于阈值 */
        XuPixel p = dst->px[i]; /* 原像素 */
        int r = xu_clamp_i((int)(XU_R(p) * (1 - a) + 255 * a), 0, 255); /* 加红 */
        int g = xu_clamp_i((int)(XU_G(p) * (1 - a) * 0.6 + XU_G(p) * 0.4), 0, 255); /* 压绿 */
        int b = xu_clamp_i((int)(XU_B(p) * (1 - a) * 0.6 + XU_B(p) * 0.4), 0, 255); /* 压蓝 */
        dst->px[i] = XU_ARGB(XU_A(p), r, g, b); /* 写回 */
    }
    xu_image_unref(edges); /* 释放 */
    return dst; /* 返回 */
}

/* 固定阈值二值化。 */
XuImage* xu_ops_threshold_fixed(const XuImage* src, int threshold)
{
    if (!src) return NULL; /* 防空 */
    XuImage* gray = xu_ops_grayscale(src, 1, 1, 1); /* 灰度 */
    if (!gray) return NULL; /* 失败 */
    for (size_t i = 0; i < (size_t)gray->w * gray->h; ++i)
    {
        /* 逐个 */
        XuPixel p = gray->px[i]; /* 像素 */
        int v = XU_R(p) > threshold ? 255 : 0; /* 二值 */
        gray->px[i] = XU_ARGB(XU_A(p), v, v, v); /* 写回 */
    }
    return gray; /* 返回 */
}

/* 自适应阈值：隔点采样平均亮度。 */
XuImage* xu_ops_threshold_adaptive(const XuImage* src, int* used)
{
    if (!src) return NULL; /* 防空 */
    XuImage* gray = xu_ops_grayscale(src, 1, 1, 1); /* 灰度 */
    if (!gray) return NULL; /* 失败 */
    long long sum = 0;
    int count = 0; /* 累加 */
    for (int y = 0; y < gray->h; y += 2)
    {
        /* 隔行 */
        for (int x = 0; x < gray->w; x += 2)
        {
            /* 隔列 */
            sum += XU_R(gray->px[(size_t)y * gray->w + x]); /* 累加 */
            ++count; /* 计数 */
        }
    }
    int threshold = count > 0 ? (int)(sum / count) : 128; /* 平均值 */
    if (used) *used = threshold; /* 输出阈值 */
    XuImage* result = xu_ops_threshold_fixed(gray, threshold); /* 复用 */
    xu_image_unref(gray); /* 释放灰度 */
    return result; /* 返回 */
}

/* 色调分离。 */
XuImage* xu_ops_posterize(const XuImage* src, int levels)
{
    if (!src) return NULL; /* 防空 */
    int n = xu_clamp_i(levels, 2, 32); /* 级数 */
    int lut[256]; /* 表 */
    for (int i = 0; i < 256; ++i)
    {
        /* 构建 */
        int level = xu_round_i(i / 255.0 * (n - 1)); /* 量化 */
        lut[i] = xu_round_i((double)level / (n - 1) * 255.0); /* 反量化 */
    }
    return xu_ops_apply_channel_luts(src, lut, lut, lut); /* 应用 */
}

/* 伪彩色：亮度映射到紫→红→黄→绿→青。 */
XuImage* xu_ops_pseudocolor(const XuImage* src)
{
    if (!src) return NULL; /* 防空 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double luma = xu_p_luma(p) / 255.0; /* 亮度 */
        double hue = 270.0 - 270.0 * luma; /* 色相 */
        double r, g, b;
        xu_hsv_to_rgb(hue, 0.85, xu_clamp(0.25 + luma * 0.9, 0.0, 1.0), &r, &g, &b); /* HSV */
        dst->px[i] = XU_ARGB(XU_A(p), xu_unit_to_byte(r), xu_unit_to_byte(g), xu_unit_to_byte(b)); /* 写回 */
    }
    return dst; /* 返回 */
}

/* 对数变换。 */
XuImage* xu_ops_tone_log(const XuImage* src, double strength)
{
    if (!src) return NULL; /* 防空 */
    double k = xu_clamp(strength, 0.0, 1.0); /* 强度 */
    double denom = log(1.0 + 255.0); /* 分母 */
    int lut[256]; /* 表 */
    for (int i = 0; i < 256; ++i)
    {
        /* 构建 */
        double logV = log(1.0 + i) / denom * 255.0; /* 对数曲线 */
        lut[i] = xu_unit_to_byte(xu_lerp(i / 255.0, logV / 255.0, k)); /* 混合 */
    }
    return xu_ops_apply_channel_luts(src, lut, lut, lut); /* 应用 */
}

/* 反色。 */
XuImage* xu_ops_invert(const XuImage* src)
{
    if (!src) return NULL; /* 防空 */
    int lut[256]; /* 表 */
    for (int i = 0; i < 256; ++i) lut[i] = 255 - i; /* 反相 */
    return xu_ops_apply_channel_luts(src, lut, lut, lut); /* 应用 */
}

/* 分段线性对比拉伸。 */
XuImage* xu_ops_contrast_stretch(const XuImage* src, int param)
{
    if (!src) return NULL; /* 防空 */
    double knee = xu_clamp(param / 100.0, 0.05, 0.45); /* 拐点 */
    int lut[256]; /* 表 */
    for (int i = 0; i < 256; ++i)
    {
        /* 构建 */
        double x = i / 255.0; /* 输入 */
        double y;
        if (x < knee) y = x * 0.5; /* 暗部压暗 */
        else if (x > 1.0 - knee) y = 1.0 - (1.0 - x) * 0.5; /* 亮部提亮 */
        else y = 0.5 + (x - 0.5) * 1.6; /* 中间拉开 */
        lut[i] = xu_unit_to_byte(y); /* 写入 */
    }
    return xu_ops_apply_channel_luts(src, lut, lut, lut); /* 应用 */
}

/* 像素化：块内取平均色。 */
XuImage* xu_ops_pixelate(const XuImage* src, int block)
{
    if (!src) return NULL; /* 防空 */
    int b = xu_clamp_i(block, 2, 256); /* 块大小 */
    int w = src->w, h = src->h; /* 尺寸 */
    XuImage* dst = xu_image_new(w, h); /* 输出 */
    if (!dst) return NULL; /* 失败 */
    for (int by = 0; by < h; by += b)
    {
        /* 逐块行 */
        for (int bx = 0; bx < w; bx += b)
        {
            /* 逐块列 */
            int x1 = xu_imin(w, bx + b), y1 = xu_imin(h, by + b); /* 块边界 */
            long long r = 0, g = 0, bl = 0, a = 0, n = 0; /* 累加 */
            for (int y = by; y < y1; ++y)
            {
                /* 块内行 */
                for (int x = bx; x < x1; ++x)
                {
                    /* 块内列 */
                    XuPixel p = src->px[(size_t)y * w + x]; /* 像素 */
                    r += XU_R(p);
                    g += XU_G(p);
                    bl += XU_B(p);
                    a += XU_A(p);
                    ++n; /* 累加 */
                }
            }
            XuPixel avg = XU_ARGB((int)(a / n), (int)(r / n), (int)(g / n), (int)(bl / n)); /* 平均色 */
            for (int y = by; y < y1; ++y) /* 填充 */
                for (int x = bx; x < x1; ++x) dst->px[(size_t)y * w + x] = avg; /* 写入 */
        }
    }
    return dst; /* 返回 */
}

/* 浮雕：经典核 +128。 */
XuImage* xu_ops_emboss(const XuImage* src)
{
    static const double kernel[9] = {-2, -1, 0, -1, 1, 1, 0, 1, 2}; /* 核 */
    return xu_ops_convolve3x3(src, kernel, 128.0, 1); /* 灰度卷积 */
}

/* 素描：灰度反相模糊后颜色减淡。 */
XuImage* xu_ops_sketch(const XuImage* src)
{
    if (!src) return NULL; /* 防空 */
    XuImage* gray = xu_ops_grayscale(src, 1, 1, 1); /* 灰度 */
    if (!gray) return NULL; /* 失败 */
    XuImage* inv = xu_ops_invert(gray); /* 反相 */
    if (!inv)
    {
        xu_image_unref(gray);
        return NULL;
    } /* 失败 */
    XuImage* blurred = xu_ops_gaussian_blur(inv, 6.0); /* 大模糊 */
    xu_image_unref(inv); /* 释放反相 */
    if (!blurred)
    {
        xu_image_unref(gray);
        return NULL;
    } /* 失败 */
    for (size_t i = 0; i < (size_t)gray->w * gray->h; ++i)
    {
        /* 逐个 */
        int g = XU_R(gray->px[i]); /* 灰度 */
        int b = XU_R(blurred->px[i]); /* 模糊 */
        int dodge = b >= 255 ? 255 : xu_imin(255, (int)(g * 255.0 / (255 - b + 1))); /* 颜色减淡 */
        gray->px[i] = XU_ARGB(XU_A(gray->px[i]), dodge, dodge, dodge); /* 写回 */
    }
    xu_image_unref(blurred); /* 释放 */
    return gray; /* 返回 */
}

/* 双色调：按亮度在两种颜色间插值。 */
XuImage* xu_ops_duotone(const XuImage* src, XuPixel shadow, XuPixel highlight)
{
    if (!src) return NULL; /* 防空 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    int sr = XU_R(shadow), sg = XU_G(shadow), sb = XU_B(shadow); /* 暗部色 */
    int hr = XU_R(highlight), hg = XU_G(highlight), hb = XU_B(highlight); /* 亮部色 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double t = xu_p_luma(p) / 255.0; /* 亮度 */
        dst->px[i] = XU_ARGB(XU_A(p), (int)(sr + (hr - sr) * t), (int)(sg + (hg - sg) * t),
                             (int)(sb + (hb - sb) * t)); /* 插值 */
    }
    return dst; /* 返回 */
}

/* 暗角：smoothstep 径向遮罩。 */
XuImage* xu_ops_vignette(const XuImage* src, double amount, double midpoint, double feather)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(amount) < 1e-6) return xu_image_clone(src); /* 无需 */
    int w = src->w, h = src->h; /* 尺寸 */
    double cx = (w - 1) / 2.0, cy = (h - 1) / 2.0; /* 中心 */
    double maxDist = sqrt(cx * cx + cy * cy);
    if (maxDist < 1e-6) maxDist = 1.0; /* 最大距离 */
    double mid = xu_clamp(midpoint / 100.0, 0.05, 0.95); /* 起始 */
    double featherK = xu_clamp(feather / 100.0, 0.01, 1.0); /* 羽化 */
    double strength = amount / 100.0; /* 强度 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            double dx = (x - cx) / maxDist, dy = (y - cy) / maxDist; /* 归一化距离 */
            double dist = sqrt(dx * dx + dy * dy); /* 距离 */
            double t = xu_smoothstep(mid, mid + featherK, dist); /* 遮罩 */
            double factor = 1.0 + strength * t; /* 增益 */
            XuPixel p = dst->px[(size_t)y * w + x]; /* 像素 */
            dst->px[(size_t)y * w + x] = XU_ARGB(XU_A(p),
                                                 xu_unit_to_byte(XU_R(p) / 255.0 * factor),
                                                 xu_unit_to_byte(XU_G(p) / 255.0 * factor),
                                                 xu_unit_to_byte(XU_B(p) / 255.0 * factor)); /* 写回 */
        }
    }
    return dst; /* 返回 */
}

/* 柔光：高光模糊后叠加。 */
XuImage* xu_ops_soft_glow(const XuImage* src, double threshold, double amount, double radius)
{
    if (!src) return NULL; /* 防空 */
    if (amount <= 0) return xu_image_clone(src); /* 无强度 */
    XuImage* blurred = xu_ops_gaussian_blur(src, radius > 2 ? radius : 2); /* 模糊 */
    if (!blurred) return NULL; /* 失败 */
    double thr = xu_clamp(threshold / 100.0, 0.0, 1.0); /* 阈值 */
    double k = xu_clamp(amount / 100.0, 0.0, 1.0); /* 强度 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        xu_image_unref(blurred);
        return NULL;
    } /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i], b = blurred->px[i]; /* 原与模糊 */
        double mask = xu_smoothstep(thr, 1.0, xu_p_luma(b) / 255.0); /* 高光掩膜 */
        dst->px[i] = XU_ARGB(XU_A(p),
                             xu_unit_to_byte((XU_R(p) + XU_R(b) * mask * k * 0.6) / 255.0),
                             xu_unit_to_byte((XU_G(p) + XU_G(b) * mask * k * 0.6) / 255.0),
                             xu_unit_to_byte((XU_B(p) + XU_B(b) * mask * k * 0.6) / 255.0)); /* 叠加 */
    }
    xu_image_unref(blurred); /* 释放 */
    return dst; /* 返回 */
}

/* 光晕：高光溢出偏红。 */
XuImage* xu_ops_halation(const XuImage* src, double amount, double scale, double protectEv)
{
    if (!src) return NULL; /* 防空 */
    if (amount <= 0) return xu_image_clone(src); /* 无强度 */
    double k = xu_clamp(amount / 100.0, 0.0, 1.0); /* 强度 */
    double shortEdge = xu_imin(src->w, src->h); /* 短边 */
    double sigma = shortEdge / 90.0 * scale;
    if (sigma < 2.0) sigma = 2.0; /* 扩散 */
    XuImage* blurred = xu_ops_gaussian_blur(src, sigma); /* 模糊 */
    if (!blurred) return NULL; /* 失败 */
    double protect = xu_clamp(1.0 - protectEv / 10.0, 0.15, 1.0); /* 保护 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        xu_image_unref(blurred);
        return NULL;
    } /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i], b = blurred->px[i]; /* 原与模糊 */
        double mask = xu_smoothstep(0.55, 1.0, xu_p_luma(b) / 255.0) * protect; /* 掩膜 */
        dst->px[i] = XU_ARGB(XU_A(p),
                             xu_clamp_i((int)(XU_R(p) + 200 * mask * k), 0, 255),
                             xu_clamp_i((int)(XU_G(p) + 70 * mask * k), 0, 255),
                             xu_clamp_i((int)(XU_B(p) + 25 * mask * k), 0, 255)); /* 偏红叠加 */
    }
    xu_image_unref(blurred); /* 释放 */
    return dst; /* 返回 */
}

/* 眩光：大面积高光泛白。 */
XuImage* xu_ops_glare(const XuImage* src, double amount, double threshold)
{
    if (!src) return NULL; /* 防空 */
    if (amount <= 0) return xu_image_clone(src); /* 无强度 */
    double k = xu_clamp(amount / 100.0, 0.0, 1.0); /* 强度 */
    double big = xu_imin(src->w, src->h) / 25.0;
    if (big < 6.0) big = 6.0; /* 大模糊 */
    XuImage* blurred = xu_ops_gaussian_blur(src, big); /* 模糊 */
    if (!blurred) return NULL; /* 失败 */
    double thr = xu_clamp(threshold / 100.0, 0.0, 1.0); /* 阈值 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        xu_image_unref(blurred);
        return NULL;
    } /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i], b = blurred->px[i]; /* 原与模糊 */
        double mask = xu_smoothstep(thr, 1.0, xu_p_luma(b) / 255.0); /* 掩膜 */
        int add = (int)(255 * mask * k * 0.5); /* 泛白量 */
        dst->px[i] = XU_ARGB(XU_A(p),
                             xu_clamp_i(XU_R(p) + add, 0, 255),
                             xu_clamp_i(XU_G(p) + add, 0, 255),
                             xu_clamp_i(XU_B(p) + add, 0, 255)); /* 加白 */
    }
    xu_image_unref(blurred); /* 释放 */
    return dst; /* 返回 */
}

/* 柔光镜：模糊混合 + 类型色偏。 */
XuImage* xu_ops_diffusion(const XuImage* src, int type, double strength)
{
    if (!src || strength <= 0) return src ? xu_image_clone(src) : NULL; /* 无需 */
    double k = xu_clamp(strength / 100.0, 0.0, 1.0); /* 强度 */
    double shortEdge = xu_imin(src->w, src->h); /* 短边 */
    double sigma = shortEdge / 120.0;
    if (sigma < 2.0) sigma = 2.0; /* 模糊 */
    XuImage* blurred = xu_ops_gaussian_blur(src, sigma); /* 模糊 */
    if (!blurred) return NULL; /* 失败 */
    double tr = 1.0, tg = 1.0, tb = 1.0; /* 色偏 */
    if (type == 0)
    {
        tr = 1.05;
        tg = 1.00;
        tb = 0.94;
    } /* 黑柔偏暖 */
    else if (type == 1)
    {
        tr = 1.02;
        tg = 1.02;
        tb = 1.02;
    } /* 白柔 */
    else
    {
        tr = 1.04;
        tg = 0.98;
        tb = 1.06;
    } /* 珠光 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        xu_image_unref(blurred);
        return NULL;
    } /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i], b = blurred->px[i]; /* 原与模糊 */
        dst->px[i] = XU_ARGB(XU_A(p),
                             xu_unit_to_byte((XU_R(p) * (1 - k * 0.6) + XU_R(b) * k * 0.6 * tr) / 255.0),
                             xu_unit_to_byte((XU_G(p) * (1 - k * 0.6) + XU_G(b) * k * 0.6 * tg) / 255.0),
                             xu_unit_to_byte((XU_B(p) * (1 - k * 0.6) + XU_B(b) * k * 0.6 * tb) / 255.0)); /* 混合 */
    }
    xu_image_unref(blurred); /* 释放 */
    return dst; /* 返回 */
}

/* 场景宽容度：压缩高光/阴影两端。 */
XuImage* xu_ops_scene_latitude(const XuImage* src, double hiRoom, double shRoom, double rolloff)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(hiRoom) < 1e-6 && fabs(shRoom) < 1e-6) return xu_image_clone(src); /* 无需 */
    double m = rolloff > 1.0 ? rolloff : 1.0; /* 过渡指数 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double r = XU_R(p) / 255.0, g = XU_G(p) / 255.0, b = XU_B(p) / 255.0; /* 归一 */
        double luma = xu_luma709f(r, g, b); /* 亮度 */
        double mapped = luma; /* 映射值 */
        if (hiRoom > 0 && luma > 0.5) mapped = 0.5 + 0.5 * pow((luma - 0.5) / 0.5, 1.0 / (1.0 + hiRoom * 0.25));
        /* 高光压缩 */
        if (shRoom > 0 && luma < 0.5) mapped = 0.5 - 0.5 * pow((0.5 - luma) / 0.5, 1.0 + shRoom * 0.25); /* 阴影提亮 */
        double ratio = luma > 1e-5 ? mapped / luma : 1.0; /* 比例 */
        double scaled = 1.0 + (ratio - 1.0) / m; /* rolloff */
        dst->px[i] = XU_ARGB(XU_A(p), xu_unit_to_byte(r * scaled), xu_unit_to_byte(g * scaled),
                             xu_unit_to_byte(b * scaled)); /* 写回 */
    }
    return dst; /* 返回 */
}

/* 对比遮罩：低频亮度掩膜拉开层次。 */
XuImage* xu_ops_contrast_mask(const XuImage* src, double highlights, double shadows)
{
    if (!src) return NULL; /* 防空 */
    if (fabs(highlights) < 1e-6 && fabs(shadows) < 1e-6) return xu_image_clone(src); /* 无需 */
    double big = xu_imin(src->w, src->h) / 18.0;
    if (big < 8.0) big = 8.0; /* 低频半径 */
    XuImage* base = xu_ops_gaussian_blur(src, big); /* 低频 */
    if (!base) return NULL; /* 失败 */
    double hi = highlights / 100.0, sh = shadows / 100.0; /* 系数 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        xu_image_unref(base);
        return NULL;
    } /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i], bp = base->px[i]; /* 原与低频 */
        double local = xu_p_luma(bp) / 255.0; /* 局部亮度 */
        double highMask = xu_smoothstep(0.5, 1.0, local); /* 高光权重 */
        double delta = hi * highMask * 55.0 + sh * (1 - highMask) * 55.0; /* 增量 */
        dst->px[i] = XU_ARGB(XU_A(p),
                             xu_clamp_i((int)(XU_R(p) + delta), 0, 255),
                             xu_clamp_i((int)(XU_G(p) + delta), 0, 255),
                             xu_clamp_i((int)(XU_B(p) + delta), 0, 255)); /* 写回 */
    }
    xu_image_unref(base); /* 释放 */
    return dst; /* 返回 */
}

/* 胶片颗粒：哈希噪声，中间调最明显。 */
XuImage* xu_ops_film_grain(const XuImage* src, double amount, double size, double roughness, double colorRatio)
{
    if (!src) return NULL; /* 防空 */
    if (amount <= 0) return xu_image_clone(src); /* 无强度 */
    int w = src->w, h = src->h; /* 尺寸 */
    double k = xu_clamp(amount / 100.0, 0.0, 1.0) * 42.0; /* 基础幅度 */
    double block = xu_clamp(size, 0.5, 4.0); /* 颗粒尺寸 */
    double rough = xu_clamp(roughness / 100.0, 0.0, 1.0); /* 粗糙度 */
    double color = xu_clamp(colorRatio / 100.0, 0.0, 1.0); /* 彩色比例 */
    int step = xu_round_i(block * 1.5);
    if (step < 1) step = 1; /* 采样步长 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            XuPixel p = dst->px[(size_t)y * w + x]; /* 像素 */
            double luma = xu_p_luma(p) / 255.0; /* 亮度 */
            double weight = 0.35 + 0.65 * (1.0 - fabs(luma - 0.5) * 2.0); /* 中间调权重 */
            double n0 = xu_noise_hash(x / step, y / step, 1337); /* 单色噪声 */
            double n1 = xu_noise_hash(x / step, y / step, 7331); /* 彩色噪声 */
            double n2 = xu_noise_hash(x / step, y / step, 4242); /* 彩色噪声 */
            double mono = n0 * k * weight * (1.0 - rough * 0.3); /* 单色颗粒 */
            double cr = xu_lerp(mono, n1 * k * weight, color); /* 红 */
            double cg = xu_lerp(mono, n2 * k * weight, color); /* 绿 */
            double cb = xu_lerp(mono, n0 * k * weight, color); /* 蓝 */
            dst->px[(size_t)y * w + x] = XU_ARGB(XU_A(p),
                                                 xu_clamp_i((int)(XU_R(p) + cr), 0, 255),
                                                 xu_clamp_i((int)(XU_G(p) + cg), 0, 255),
                                                 xu_clamp_i((int)(XU_B(p) + cb), 0, 255)); /* 写回 */
        }
    }
    return dst; /* 返回 */
}