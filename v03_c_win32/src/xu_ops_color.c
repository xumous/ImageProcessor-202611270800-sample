/* =============================================================================
 * xu_ops_color.c —— 颜色分区、统计、色彩空间、人脸与水印
 * 作者：徐某
 * 颜色分区按 HSV 环切 45 度；分离色调与三色调平衡按亮度权重叠加；
 * 人脸定位是纯手写肤色连通域，不依赖任何模型；水印文字借 GDI+ 绘制到透明
 * 覆盖层，再用我们自己的 alpha 混合合回主图，保证导出与预览完全一致。
 * ========================================================================== */
#include "xu_ops.h"

/* 求较小值小工具。 */
static int xu_c_imin(int a, int b) { return a < b ? a : b; }

/* 八色区 HSL：45 度一区，环形距离权重。 */
XuImage* xu_ops_hsl_bands(const XuImage* src, const double hue[8], const double sat[8], const double lum[8])
{
    if (!src || !hue || !sat || !lum) return NULL; /* 防空 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double r = XU_R(p) / 255.0, g = XU_G(p) / 255.0, b = XU_B(p) / 255.0; /* 归一 */
        double h, s, v;
        xu_rgb_to_hsv(r, g, b, &h, &s, &v); /* 转 HSV */
        int band = xu_clamp_i((int)(h / 45.0), 0, 7); /* 色区 */
        double center = band * 45.0 + 22.5; /* 中心 */
        double distance = fabs(h - center); /* 距离 */
        if (distance > 180.0) distance = 360.0 - distance; /* 环形 */
        double weight = 1.0 - distance / 30.0;
        if (weight < 0.0) weight = 0.0; /* 权重 */
        if (weight > 0.0)
        {
            /* 需要调整 */
            h = fmod(h + hue[band] * 0.3 * weight + 360.0, 360.0); /* 色相 */
            s = xu_clamp(s * (1.0 + sat[band] / 100.0 * weight), 0.0, 1.0); /* 饱和 */
            v = xu_clamp(v * (1.0 + lum[band] / 100.0 * weight), 0.0, 1.0); /* 明度 */
            xu_hsv_to_rgb(h, s, v, &r, &g, &b); /* 转回 */
        }
        dst->px[i] = XU_ARGB(XU_A(p), xu_unit_to_byte(r), xu_unit_to_byte(g), xu_unit_to_byte(b)); /* 写回 */
    }
    return dst; /* 返回 */
}

/* 分离色调：阴影/高光各染一种色相。 */
XuImage* xu_ops_split_tone(const XuImage* src, double shHue, double shSat, double hiHue, double hiSat, double balance)
{
    if (!src) return NULL; /* 防空 */
    if (shSat <= 0 && hiSat <= 0) return xu_image_clone(src); /* 无需 */
    double sr, sg, sb, hr, hg, hb; /* 两种颜色 */
    xu_hsv_to_rgb(shHue, 1.0, 1.0, &sr, &sg, &sb); /* 阴影色 */
    xu_hsv_to_rgb(hiHue, 1.0, 1.0, &hr, &hg, &hb); /* 高光色 */
    double split = xu_clamp(0.5 + balance / 200.0, 0.0, 1.0); /* 分界 */
    double sAmount = xu_clamp(shSat / 100.0, 0.0, 1.0) * 0.35; /* 阴影强度 */
    double hAmount = xu_clamp(hiSat / 100.0, 0.0, 1.0) * 0.35; /* 高光强度 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double luma = xu_luma709(XU_R(p), XU_G(p), XU_B(p)) / 255.0; /* 亮度 */
        double shadowMask = (1.0 - xu_smoothstep(0.0, split, luma)) * sAmount; /* 阴影权重 */
        double highMask = xu_smoothstep(split, 1.0, luma) * hAmount; /* 高光权重 */
        double r = XU_R(p) * (1.0 - shadowMask - highMask) + sr * 255.0 * shadowMask + hr * 255.0 * highMask; /* 红 */
        double g = XU_G(p) * (1.0 - shadowMask - highMask) + sg * 255.0 * shadowMask + hg * 255.0 * highMask; /* 绿 */
        double b = XU_B(p) * (1.0 - shadowMask - highMask) + sb * 255.0 * shadowMask + hb * 255.0 * highMask; /* 蓝 */
        dst->px[i] = XU_ARGB(XU_A(p), xu_clamp_i((int)r, 0, 255), xu_clamp_i((int)g, 0, 255),
                             xu_clamp_i((int)b, 0, 255)); /* 写回 */
    }
    return dst; /* 返回 */
}

/* 三色调平衡：阴影/中间调/高光各加 RGB 偏移。 */
XuImage* xu_ops_color_balance(const XuImage* src, const double shadow[3], const double mid[3], const double high[3])
{
    if (!src || !shadow || !mid || !high) return NULL; /* 防空 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double luma = xu_luma709(XU_R(p), XU_G(p), XU_B(p)) / 255.0; /* 亮度 */
        double sw = (1.0 - luma) * (1.0 - luma); /* 阴影权重 */
        double mw = 1.0 - fabs(luma - 0.5) * 2.0; /* 中间调权重 */
        double hw = luma * luma; /* 高光权重 */
        double r = XU_R(p) + (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2; /* 红 */
        double g = XU_G(p) + (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2; /* 绿 */
        double b = XU_B(p) + (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2; /* 蓝 */
        dst->px[i] = XU_ARGB(XU_A(p), xu_unit_to_byte(r / 255.0), xu_unit_to_byte(g / 255.0),
                             xu_unit_to_byte(b / 255.0)); /* 写回 */
    }
    return dst; /* 返回 */
}

/* 灰世界白平衡：跳过极黑极白采样点，返回三通道增益。 */
void xu_ops_estimate_gray_world(const XuImage* src, double* gr, double* gg, double* gb)
{
    if (gr) *gr = 1.0;
    if (gg) *gg = 1.0;
    if (gb) *gb = 1.0; /* 默认中性 */
    if (!src || !src->px) return; /* 防空 */
    long long sumR = 0, sumG = 0, sumB = 0, count = 0; /* 累加 */
    int stepX = src->w / 320;
    if (stepX < 1) stepX = 1; /* 横向步长 */
    int stepY = src->h / 240;
    if (stepY < 1) stepY = 1; /* 纵向步长 */
    for (int y = 0; y < src->h; y += stepY)
    {
        /* 采样行 */
        for (int x = 0; x < src->w; x += stepX)
        {
            /* 采样列 */
            XuPixel p = src->px[(size_t)y * src->w + x]; /* 像素 */
            int luma = (int)xu_luma709(XU_R(p), XU_G(p), XU_B(p)); /* 亮度 */
            if (luma < 20 || luma > 240) continue; /* 排除极黑极白 */
            sumR += XU_R(p);
            sumG += XU_G(p);
            sumB += XU_B(p);
            ++count; /* 累加 */
        }
    }
    double avgR = count > 0 ? (double)sumR / count : 128.0; /* 平均红 */
    double avgG = count > 0 ? (double)sumG / count : 128.0; /* 平均绿 */
    double avgB = count > 0 ? (double)sumB / count : 128.0; /* 平均蓝 */
    double gray = (avgR + avgG + avgB) / 3.0; /* 目标灰 */
    if (gr) *gr = xu_clamp(gray / (avgR > 1.0 ? avgR : 1.0), 0.4, 2.5); /* 红增益 */
    if (gg) *gg = xu_clamp(gray / (avgG > 1.0 ? avgG : 1.0), 0.4, 2.5); /* 绿增益 */
    if (gb) *gb = xu_clamp(gray / (avgB > 1.0 ? avgB : 1.0), 0.4, 2.5); /* 蓝增益 */
}

/* 自动曝光：用亮度直方图中位桶求 EV。 */
double xu_ops_auto_exposure_ev(const XuImage* src)
{
    if (!src || !src->px) return 0.0; /* 防空 */
    int hist[256];
    memset(hist, 0, sizeof(hist)); /* 直方图 */
    int stepX = src->w / 400;
    if (stepX < 1) stepX = 1; /* 横向步长 */
    int stepY = src->h / 300;
    if (stepY < 1) stepY = 1; /* 纵向步长 */
    long long total = 0; /* 样本总数 */
    for (int y = 0; y < src->h; y += stepY)
    {
        /* 采样行 */
        for (int x = 0; x < src->w; x += stepX)
        {
            /* 采样列 */
            XuPixel p = src->px[(size_t)y * src->w + x]; /* 像素 */
            int luma = xu_clamp_i((int)xu_luma709(XU_R(p), XU_G(p), XU_B(p)), 0, 255); /* 亮度 */
            hist[luma]++;
            ++total; /* 累加 */
        }
    }
    if (total <= 0) return 0.0; /* 无样本 */
    long long half = total / 2, acc = 0;
    int median = 128; /* 找中位桶 */
    for (int i = 0; i < 256; ++i)
    {
        /* 逐桶 */
        acc += hist[i]; /* 累计 */
        if (acc >= half)
        {
            median = i;
            break;
        } /* 命中 */
    }
    double m = median > 0 ? median : 1.0; /* 防零 */
    return xu_clamp(log(0.46 * 255.0 / m) / log(2.0), -3.0, 3.0); /* EV */
}

/* 直方图。 */
void xu_ops_histogram(const XuImage* src, XuHistogram* out)
{
    if (!out) return; /* 防空 */
    memset(out, 0, sizeof(*out)); /* 清零 */
    out->maxCount = 1; /* 归一下限 */
    if (!src || !src->px) return; /* 无图 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = src->px[i]; /* 像素 */
        out->red[XU_R(p)]++; /* 红 */
        out->green[XU_G(p)]++; /* 绿 */
        out->blue[XU_B(p)]++; /* 蓝 */
        int luma = xu_clamp_i((int)xu_luma709(XU_R(p), XU_G(p), XU_B(p)), 0, 255); /* 亮度 */
        out->luma[luma]++; /* 亮度 */
    }
    for (int i = 0; i < 256; ++i)
    {
        /* 求最大 */
        if (out->red[i] > out->maxCount) out->maxCount = out->red[i];
        if (out->green[i] > out->maxCount) out->maxCount = out->green[i];
        if (out->blue[i] > out->maxCount) out->maxCount = out->blue[i];
        if (out->luma[i] > out->maxCount) out->maxCount = out->luma[i];
    }
}

/* 平均色：采样加速。 */
XuPixel xu_ops_average_color(const XuImage* src)
{
    return xu_image_avg_color(src); /* 复用图像层 */
}

/* 3×3 求逆。 */
static void xu_invert3x3(const double m[9], double out[9])
{
    double det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] *
        m[6]); /* 行列式 */
    if (fabs(det) < 1e-12)
    {
        /* 奇异矩阵 */
        const double id[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; /* 单位阵 */
        memcpy(out, id, sizeof(id)); /* 返回单位 */
        return; /* 结束 */
    }
    double d = 1.0 / det; /* 逆行列式 */
    out[0] = (m[4] * m[8] - m[5] * m[7]) * d; /* 余子式 */
    out[1] = (m[2] * m[7] - m[1] * m[8]) * d; /* 余子式 */
    out[2] = (m[1] * m[5] - m[2] * m[4]) * d; /* 余子式 */
    out[3] = (m[5] * m[6] - m[3] * m[8]) * d; /* 余子式 */
    out[4] = (m[0] * m[8] - m[2] * m[6]) * d; /* 余子式 */
    out[5] = (m[2] * m[3] - m[0] * m[5]) * d; /* 余子式 */
    out[6] = (m[3] * m[7] - m[4] * m[6]) * d; /* 余子式 */
    out[7] = (m[1] * m[6] - m[0] * m[7]) * d; /* 余子式 */
    out[8] = (m[0] * m[4] - m[1] * m[3]) * d; /* 余子式 */
}

/* 色彩空间转换：sRGB→XYZ × 目标逆矩阵，再按目标 gamma 编码。 */
XuImage* xu_ops_convert_color_space(const XuImage* src, const wchar_t* space)
{
    if (!src) return NULL; /* 防空 */
    if (!space || !*space || _wcsicmp(space, L"sRGB") == 0) return xu_image_clone(src); /* 无需 */
    const double srgbToXyz[9] = {
        0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920, 0.9503041
    }; /* sRGB→XYZ */
    double target[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; /* 目标→XYZ */
    double gamma = 2.2; /* 目标 gamma */
    if (_wcsicmp(space, L"AdobeRGB") == 0)
    {
        /* AdobeRGB */
        const double m[9] = {
            0.5767309, 0.1855540, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085
        };
        memcpy(target, m, sizeof(m));
        gamma = 2.19921875; /* 矩阵与 gamma */
    }
    else if (_wcsicmp(space, L"ProPhoto") == 0 || _wcsicmp(space, L"ProPhoto RGB") == 0)
    {
        /* ProPhoto */
        const double m[9] = {0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.8252100};
        memcpy(target, m, sizeof(m));
        gamma = 1.8; /* 矩阵与 gamma */
    }
    else if (_wcsicmp(space, L"DisplayP3") == 0 || _wcsicmp(space, L"P3") == 0)
    {
        /* Display P3 */
        const double m[9] = {
            0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444
        };
        memcpy(target, m, sizeof(m));
        gamma = 2.2; /* 矩阵与 gamma */
    }
    else if (_wcsicmp(space, L"Rec2020") == 0 || _wcsicmp(space, L"BT.2020") == 0)
    {
        /* Rec2020 */
        const double m[9] = {
            0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851
        };
        memcpy(target, m, sizeof(m));
        gamma = 2.2; /* 矩阵与 gamma */
    }
    else
    {
        return xu_image_clone(src); /* 未知空间不转 */
    }
    double inv[9];
    xu_invert3x3(target, inv); /* 目标逆矩阵 */
    double combo[9]; /* 组合矩阵 */
    for (int i = 0; i < 3; ++i)
    {
        /* 行 */
        for (int j = 0; j < 3; ++j)
        {
            /* 列 */
            combo[i * 3 + j] = 0.0; /* 清零 */
            for (int k = 0; k < 3; ++k) combo[i * 3 + j] += inv[i * 3 + k] * srgbToXyz[k * 3 + j]; /* 矩阵乘 */
        }
    }
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst) return NULL; /* 失败 */
    for (size_t i = 0; i < (size_t)src->w * src->h; ++i)
    {
        /* 逐个 */
        XuPixel p = dst->px[i]; /* 像素 */
        double r = xu_srgb_to_linear(XU_R(p) / 255.0); /* 线性化 */
        double g = xu_srgb_to_linear(XU_G(p) / 255.0); /* 线性化 */
        double b = xu_srgb_to_linear(XU_B(p) / 255.0); /* 线性化 */
        double rr = combo[0] * r + combo[1] * g + combo[2] * b; /* 目标红 */
        double gg = combo[3] * r + combo[4] * g + combo[5] * b; /* 目标绿 */
        double bb = combo[6] * r + combo[7] * g + combo[8] * b; /* 目标蓝 */
        dst->px[i] = XU_ARGB(XU_A(p),
                             xu_unit_to_byte(pow(xu_clamp(rr, 0.0, 1.0), 1.0 / gamma)),
                             xu_unit_to_byte(pow(xu_clamp(gg, 0.0, 1.0), 1.0 / gamma)),
                             xu_unit_to_byte(pow(xu_clamp(bb, 0.0, 1.0), 1.0 / gamma))); /* gamma 编码 */
    }
    return dst; /* 返回 */
}

/* 纯手写人脸定位：缩略 → 肤色掩膜 → 连通域 → 长宽比打分。 */
void xu_ops_detect_face(const XuImage* src, XuRect* out)
{
    if (!out) return; /* 防空 */
    out->x = out->y = out->w = out->h = 0;
    out->empty = 1; /* 默认未检测 */
    if (!src || !src->px) return; /* 无图 */
    int sw = src->w < 160 ? src->w : 160; /* 缩略宽 */
    int sh = src->h < 160 ? src->h : 160; /* 缩略高 */
    XuImage* thumb = xu_image_resample(src, sw, sh); /* 缩小（变量避开 Windows 的 small 宏） */
    if (!thumb) return; /* 失败 */
    unsigned char* mask = (unsigned char*)calloc((size_t)sw * sh, 1); /* 肤色掩膜 */
    unsigned char* visited = (unsigned char*)calloc((size_t)sw * sh, 1); /* 访问标记 */
    int* queue = (int*)malloc(sizeof(int) * (size_t)sw * sh); /* BFS 队列 */
    if (!mask || !visited || !queue)
    {
        /* 分配失败 */
        if (mask) free(mask);
        if (visited) free(visited);
        if (queue) free(queue); /* 释放 */
        xu_image_unref(thumb); /* 释放缩略图 */
        return; /* 结束 */
    }
    for (int y = 0; y < sh; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < sw; ++x)
        {
            /* 逐列 */
            XuPixel p = thumb->px[(size_t)y * sw + x]; /* 像素 */
            double r = XU_R(p), g = XU_G(p), b = XU_B(p); /* 通道 */
            double cb = 128.0 - 0.168736 * r - 0.331264 * g + 0.5 * b; /* YCbCr 蓝差 */
            double cr = 128.0 + 0.5 * r - 0.418688 * g - 0.081312 * b; /* YCbCr 红差 */
            mask[(size_t)y * sw + x] = (cb >= 77 && cb <= 127 && cr >= 133 && cr <= 173 && r > 60 && g > 30) ? 1 : 0;
            /* 肤色判断 */
        }
    }
    int bestArea = 0, bx = 0, by = 0, bw = 0, bh = 0; /* 最佳框 */
    for (int seed = 0; seed < sw * sh; ++seed)
    {
        /* 找连通域 */
        if (!mask[seed] || visited[seed]) continue; /* 跳过 */
        int head = 0, tail = 0; /* 队列头尾 */
        queue[tail++] = seed;
        visited[seed] = 1; /* 起点入队 */
        int minX = sw, minY = sh, maxX = 0, maxY = 0, area = 0; /* 统计 */
        while (head < tail)
        {
            /* BFS */
            int cur = queue[head++]; /* 出队 */
            int cx = cur % sw, cy = cur / sw; /* 坐标 */
            ++area; /* 面积 */
            if (cx < minX) minX = cx;
            if (cx > maxX) maxX = cx; /* 边界 */
            if (cy < minY) minY = cy;
            if (cy > maxY) maxY = cy; /* 边界 */
            for (int dy = -1; dy <= 1; ++dy)
            {
                /* 8 邻域 */
                for (int dx = -1; dx <= 1; ++dx)
                {
                    /* 8 邻域 */
                    int nx = cx + dx, ny = cy + dy; /* 邻域坐标 */
                    if (nx < 0 || ny < 0 || nx >= sw || ny >= sh) continue; /* 越界 */
                    int ni = ny * sw + nx; /* 下标 */
                    if (mask[ni] && !visited[ni])
                    {
                        visited[ni] = 1;
                        queue[tail++] = ni;
                    } /* 入队 */
                }
            }
        }
        int ww = maxX - minX + 1, hh = maxY - minY + 1; /* 长宽 */
        double aspect = (double)ww / (hh > 0 ? hh : 1); /* 长宽比 */
        if (area > bestArea && area > 40 && aspect > 0.45 && aspect < 1.3 && hh >= ww * 0.7)
        {
            /* 像人脸 */
            bestArea = area;
            bx = minX;
            by = minY;
            bw = ww;
            bh = hh; /* 记录 */
        }
    }
    if (bestArea > 0)
    {
        /* 找到 */
        int scaleX = src->w / sw, scaleY = src->h / sh; /* 缩放比例 */
        if (scaleX < 1) scaleX = 1;
        if (scaleY < 1) scaleY = 1; /* 至少 1 */
        int fx = bx * scaleX, fy = by * scaleY, fw = bw * scaleX, fh = bh * scaleY; /* 回原图 */
        fx = xu_clamp_i(fx - fw / 10, 0, src->w - 1); /* 左边扩 10% */
        fy = xu_clamp_i(fy - fh / 10, 0, src->h - 1); /* 上边扩 10% */
        fw = xu_clamp_i(fw + fw / 5, 1, src->w - fx); /* 宽扩 20% */
        fh = xu_clamp_i(fh + fh / 5, 1, src->h - fy); /* 高扩 20% */
        out->x = fx;
        out->y = fy;
        out->w = fw;
        out->h = fh;
        out->empty = 0; /* 输出 */
    }
    free(mask);
    free(visited);
    free(queue); /* 释放 */
    xu_image_unref(thumb); /* 释放缩略图 */
}

/* 内部：在透明覆盖层上绘制文字水印。 */
static void xu_ops_draw_text_watermark(XuImage* overlay, const XuParams* p)
{
    int w = overlay->w, h = overlay->h; /* 尺寸 */
    int shortEdge = w < h ? w : h; /* 短边 */
    GpBitmap* bmp = NULL; /* GDI+ 位图 */
    GpGraphics* g = NULL; /* 上下文 */
    GpFontFamily* family = NULL; /* 字体族 */
    GpFont* font = NULL; /* 字体 */
    GpSolidFill* brush = NULL; /* 画刷 */
    GpStringFormat* format = NULL; /* 字符串格式 */
    /* 创建引用覆盖层内存的 GDI+ 位图。 */
    if (GdipCreateBitmapFromScan0(w, h, w * 4, XU_PIXELFORMAT_32BPP_ARGB, (BYTE*)overlay->px, &bmp) != 0 || !bmp)
        return; /* 失败 */
    if (GdipGetImageGraphicsContext((GpImage*)bmp, &g) != 0 || !g)
    {
        GdipDisposeImage((GpImage*)bmp);
        return;
    } /* 失败 */
    GdipSetSmoothingMode(g, XU_SMOOTHING_ANTIALIAS); /* 抗锯齿 */
    GdipSetTextRenderingHint(g, XU_TEXT_HINT_ANTIALIAS_GRIDFIT); /* 文字抗锯齿 */
    GdipSetCompositingMode(g, XU_COMPOSITING_SOURCE_OVER); /* 正常混合 */
    /* 字体族：先用用户选择，再退回雅黑、Arial。 */
    if (GdipCreateFontFamilyFromName(p->wmFontFamily[0] ? p->wmFontFamily : L"Microsoft YaHei", NULL, &family) != 0 || !
        family)
    {
        family = NULL; /* 清空 */
        if (GdipCreateFontFamilyFromName(L"Microsoft YaHei", NULL, &family) != 0 || !family)
        {
            /* 再试雅黑 */
            family = NULL; /* 清空 */
            GdipCreateFontFamilyFromName(L"Arial", NULL, &family); /* 最后 Arial */
        }
    }
    if (!family)
    {
        GdipDeleteGraphics(g);
        GdipDisposeImage((GpImage*)bmp);
        return;
    } /* 都失败退出 */
    double pixel = shortEdge * p->wmSize / 100.0;
    if (pixel < 6.0) pixel = 6.0; /* 字号 */
    if (GdipCreateFont(family, (XuREAL)pixel, XU_FONT_STYLE_BOLD, XU_UNIT_PIXEL, &font) != 0 || !font)
    {
        /* 创建字体 */
        GdipDeleteFontFamily(family);
        GdipDeleteGraphics(g);
        GdipDisposeImage((GpImage*)bmp);
        return; /* 失败 */
    }
    double opacity = xu_clamp(p->wmOpacity / 100.0, 0.0, 1.0); /* 不透明度 */
    int alpha = xu_clamp_i((int)(255.0 * opacity * (XU_A(p->wmColor) / 255.0)), 0, 255); /* alpha */
    XuARGB color = XU_ARGB(alpha, XU_R(p->wmColor), XU_G(p->wmColor), XU_B(p->wmColor)); /* 颜色 */
    if (GdipCreateSolidFill(color, &brush) != 0 || !brush)
    {
        /* 画刷 */
        GdipDeleteFont(font);
        GdipDeleteFontFamily(family);
        GdipDeleteGraphics(g);
        GdipDisposeImage((GpImage*)bmp);
        return; /* 失败 */
    }
    GdipCreateStringFormat(0, 0, &format); /* 字符串格式 */
    XuGpRectF layout = {0, 0, 100000.0f, 100000.0f}; /* 量文字用的巨大矩形 */
    XuGpRectF bounds = {0, 0, 0, 0}; /* 结果 */
    INT fitted = 0, lines = 0; /* 输出参数 */
    int len = (int)wcslen(p->wmText); /* 字符数 */
    GdipMeasureString(g, p->wmText, len, font, &layout, format, &bounds, &fitted, &lines); /* 量尺寸 */
    double tw = bounds.Width > 2 ? bounds.Width : (pixel * len * 0.6); /* 宽度兜底 */
    double th = bounds.Height > 2 ? bounds.Height : (pixel * 1.4); /* 高度兜底 */
    int margin = (int)(p->wmMargin / 100.0 * shortEdge); /* 边距 */
    if (p->wmTile)
    {
        /* 平铺 */
        int stepX = (int)tw + shortEdge / 18;
        if (stepX < 1) stepX = 1; /* 水平间距 */
        int stepY = (int)(th * 3.0);
        if (stepY < 1) stepY = 1; /* 垂直间距 */
        int span = (int)sqrt((double)w * w + (double)h * h); /* 对角线 */
        XuGraphicsState state = 0; /* 变换状态 */
        double ccx = w / 2.0, ccy = h / 2.0; /* 旋转中心 */
        GdipSaveGraphics(g, &state); /* 保存 */
        GdipTranslateWorldTransform(g, (XuREAL)ccx, (XuREAL)ccy, 0); /* 移到中心（Prepend） */
        GdipRotateWorldTransform(g, (XuREAL)p->wmRotation, 0); /* 绕中心旋转 */
        GdipTranslateWorldTransform(g, (XuREAL) - ccx, (XuREAL) - ccy, 0); /* 移回原点 */
        for (int y = -span; y <= span; y += stepY)
        {
            /* 逐行 */
            for (int x = -span; x <= span; x += stepX)
            {
                /* 逐列 */
                XuGpRectF rect = {(XuREAL)(ccx + x), (XuREAL)(ccy + y), (XuREAL)(tw + 2), (XuREAL)(th + 2)}; /* 绘制矩形 */
                GdipDrawString(g, p->wmText, len, font, &rect, format, (GpBrush*)brush); /* 画一次 */
            }
        }
        GdipRestoreGraphics(g, state); /* 恢复 */
    }
    else
    {
        /* 单点 */
        int pos = xu_clamp_i(p->wmPosition, 0, 8); /* 九宫格 */
        double x = margin, y = margin; /* 初始左上 */
        if (pos == 1 || pos == 4 || pos == 7) x = (w - tw) / 2.0; /* 水平居中 */
        else if (pos == 2 || pos == 5 || pos == 8) x = w - tw - margin; /* 靠右 */
        if (pos == 3 || pos == 4 || pos == 5) y = (h - th) / 2.0; /* 垂直居中 */
        else if (pos == 6 || pos == 7 || pos == 8) y = h - th - margin; /* 靠下 */
        XuGraphicsState state = 0; /* 变换状态 */
        double ccx = x + tw / 2.0, ccy = y + th / 2.0; /* 文字中心 */
        GdipSaveGraphics(g, &state); /* 保存 */
        GdipTranslateWorldTransform(g, (XuREAL)ccx, (XuREAL)ccy, 0); /* 移到文字中心 */
        GdipRotateWorldTransform(g, (XuREAL)p->wmRotation, 0); /* 绕文字中心旋转 */
        GdipTranslateWorldTransform(g, (XuREAL) - ccx, (XuREAL) - ccy, 0); /* 移回 */
        XuGpRectF rect = {(XuREAL)x, (XuREAL)y, (XuREAL)(tw + 2), (XuREAL)(th + 2)}; /* 绘制矩形 */
        GdipDrawString(g, p->wmText, len, font, &rect, format, (GpBrush*)brush); /* 画 */
        GdipRestoreGraphics(g, state); /* 恢复 */
    }
    /* 统一释放。 */
    if (format) GdipDeleteStringFormat(format); /* 格式 */
    GdipDeleteBrush((GpBrush*)brush); /* 画刷 */
    GdipDeleteFont(font); /* 字体 */
    GdipDeleteFontFamily(family); /* 字体族 */
    GdipDeleteGraphics(g); /* 上下文 */
    GdipDisposeImage((GpImage*)bmp); /* 位图 */
}

/* 水印：文字或图片，九宫格/平铺，旋转、边距、透明度。 */
XuImage* xu_ops_watermark(const XuImage* src, const XuParams* p)
{
    if (!src || !p) return NULL; /* 防空 */
    if (!p->wmEnabled) return xu_image_clone(src); /* 未启用 */
    int hasText = p->wmText[0] != 0; /* 有文字 */
    XuImage* wmImage = NULL; /* 图片水印 */
    if (p->wmImagePath[0] && xu_file_exists(p->wmImagePath)) wmImage = xu_image_from_file(p->wmImagePath, NULL, 0);
    /* 读取图片 */
    if (!hasText && !wmImage) return xu_image_clone(src); /* 没内容 */
    XuImage* dst = xu_image_clone(src); /* 结果 */
    if (!dst)
    {
        if (wmImage) xu_image_unref(wmImage);
        return NULL;
    } /* 失败 */
    int w = src->w, h = src->h; /* 尺寸 */
    int shortEdge = w < h ? w : h; /* 短边 */
    double opacity = xu_clamp(p->wmOpacity / 100.0, 0.0, 1.0); /* 不透明度 */
    if (hasText)
    {
        /* 文字水印 */
        XuImage* overlay = xu_image_new(w, h); /* 透明覆盖层 */
        if (overlay)
        {
            /* 成功 */
            xu_ops_draw_text_watermark(overlay, p); /* 绘制 */
            xu_image_blend(dst, overlay, 0, 0, 1.0); /* 合回主图（图层内已带 alpha） */
            xu_image_unref(overlay); /* 释放 */
        }
    }
    if (wmImage)
    {
        /* 图片水印 */
        int targetW = (int)(w * p->wmImageScale / 100.0);
        if (targetW < 8) targetW = 8; /* 目标宽 */
        int targetH = (int)((double)wmImage->h * targetW / (wmImage->w > 0 ? wmImage->w : 1));
        if (targetH < 1) targetH = 1; /* 目标高 */
        XuImage* scaled = xu_image_resample(wmImage, targetW, targetH); /* 缩放 */
        if (scaled)
        {
            /* 成功 */
            int margin = (int)(p->wmMargin / 100.0 * shortEdge); /* 边距 */
            int pos = xu_clamp_i(p->wmPosition, 0, 8); /* 位置 */
            int x = margin, y = margin; /* 初始左上 */
            if (pos == 1 || pos == 4 || pos == 7) x = (w - targetW) / 2; /* 居中 */
            else if (pos == 2 || pos == 5 || pos == 8) x = w - targetW - margin; /* 靠右 */
            if (pos == 3 || pos == 4 || pos == 5) y = (h - targetH) / 2; /* 垂直居中 */
            else if (pos == 6 || pos == 7 || pos == 8) y = h - targetH - margin; /* 靠下 */
            xu_image_blend(dst, scaled, x, y, opacity); /* 混合 */
            xu_image_unref(scaled); /* 释放缩放图 */
        }
        xu_image_unref(wmImage); /* 释放源水印图 */
    }
    return dst; /* 返回 */
}