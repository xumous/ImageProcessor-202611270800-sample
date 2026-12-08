/* =============================================================================
 * xu_image.c —— 图像容器、GDI+ 编解码、RAW 兜底、几何变换、16 位 TIFF
 * 作者：徐某
 * 这一份是“进出图片”的总闸门。原则只有两条：
 *   1) 所有格式先变成 32 位 ARGB 数组，后续算法不再和 GDI+ 打交道；
 *   2) RAW 不走第三方库，常规解码失败后扫描文件里最大的内嵌 JPEG。
 * ========================================================================== */
#include "xu_image.h"
#include <stddef.h>

/* GDI+ 全局令牌：进程内只启动一次。 */
static ULONG_PTR g_gdiplus_token = 0;
/* GDI+ 是否已经启动。 */
static int g_gdiplus_ready = 0;

/* 初始化 GDI+：版本号必须是 1；重复调用直接返回成功。 */
int xu_gdiplus_init(void)
{
    if (g_gdiplus_ready) return 1; /* 已经启动 */
    XuGdiplusStartupInput input; /* 启动参数 */
    memset(&input, 0, sizeof(input)); /* 清零 */
    input.GdiplusVersion = 1; /* 固定版本 1 */
    XuGdiplusStartupOutput output; /* 输出结构 */
    memset(&output, 0, sizeof(output)); /* 清零 */
    XuGpStatus st = GdiplusStartup(&g_gdiplus_token, &input, &output); /* 启动 */
    if (st != 0) return 0; /* 失败 */
    g_gdiplus_ready = 1; /* 标记 */
    return 1; /* 成功 */
}

/* 关闭 GDI+：程序退出时调用，避免资源泄漏报告。 */
void xu_gdiplus_shutdown(void)
{
    if (g_gdiplus_ready && g_gdiplus_token)
    {
        /* 已启动 */
        GdiplusShutdown(g_gdiplus_token); /* 关闭 */
        g_gdiplus_token = 0; /* 清令牌 */
        g_gdiplus_ready = 0; /* 清标记 */
    }
}

/* 新建图像：宽高至少 1，像素清零（全透明）。 */
XuImage* xu_image_new(int w, int h)
{
    if (w < 1) w = 1; /* 防 0 宽 */
    if (h < 1) h = 1; /* 防 0 高 */
    XuImage* img = (XuImage*)calloc(1, sizeof(XuImage)); /* 分配结构 */
    if (!img) return NULL; /* 失败 */
    img->w = w;
    img->h = h;
    img->refs = 1; /* 基本字段 */
    img->px = (XuPixel*)calloc((size_t)w * (size_t)h, sizeof(XuPixel)); /* 分配像素 */
    if (!img->px)
    {
        free(img);
        return NULL;
    } /* 失败 */
    return img; /* 成功 */
}

/* 深拷贝：撤销/预览缓存常用的操作。 */
XuImage* xu_image_clone(const XuImage* src)
{
    if (!src) return NULL; /* 空源 */
    XuImage* img = xu_image_new(src->w, src->h); /* 新图 */
    if (!img) return NULL; /* 失败 */
    memcpy(img->px, src->px, (size_t)src->w * (size_t)src->h * sizeof(XuPixel)); /* 复制像素 */
    return img; /* 返回 */
}

/* 增加引用计数：渲染线程持有源图时用。 */
void xu_image_ref(XuImage* img)
{
    if (img) InterlockedIncrement(&img->refs); /* 原子加一 */
}

/* 减少引用计数：归零时释放。 */
void xu_image_unref(XuImage* img)
{
    if (!img) return; /* 空指针 */
    if (InterlockedDecrement(&img->refs) == 0)
    {
        /* 减到 0 */
        if (img->px) free(img->px); /* 释放像素 */
        free(img); /* 释放结构 */
    }
}

/* 取像素：越界钳制到边缘，算法里省掉大量判断。 */
XuPixel xu_image_get(const XuImage* img, int x, int y)
{
    if (!img || !img->px) return 0; /* 防空 */
    x = xu_clamp_i(x, 0, img->w - 1); /* 钳制 x */
    y = xu_clamp_i(y, 0, img->h - 1); /* 钳制 y */
    return img->px[(size_t)y * (size_t)img->w + (size_t)x]; /* 行优先 */
}

/* 写像素：越界直接忽略。 */
void xu_image_set(XuImage* img, int x, int y, XuPixel p)
{
    if (!img || !img->px) return; /* 防空 */
    if (x < 0 || y < 0 || x >= img->w || y >= img->h) return; /* 越界 */
    img->px[(size_t)y * (size_t)img->w + (size_t)x] = p; /* 写入 */
}

/* 双线性采样：坐标可为小数，越界钳制。 */
XuPixel xu_image_sample(const XuImage* img, double x, double y)
{
    if (!img || !img->px) return 0; /* 防空 */
    double cx = xu_clamp(x, 0.0, img->w - 1.0); /* 钳制 x */
    double cy = xu_clamp(y, 0.0, img->h - 1.0); /* 钳制 y */
    int x0 = (int)floor(cx), y0 = (int)floor(cy); /* 左上整数坐标 */
    int x1 = x0 + 1 < img->w ? x0 + 1 : x0; /* 右上 */
    int y1 = y0 + 1 < img->h ? y0 + 1 : y0; /* 左下 */
    double fx = cx - x0, fy = cy - y0; /* 权重 */
    XuPixel p00 = img->px[(size_t)y0 * img->w + x0]; /* 左上 */
    XuPixel p10 = img->px[(size_t)y0 * img->w + x1]; /* 右上 */
    XuPixel p01 = img->px[(size_t)y1 * img->w + x0]; /* 左下 */
    XuPixel p11 = img->px[(size_t)y1 * img->w + x1]; /* 右下 */
    /* 四个通道分别插值；徐某写成宏省重复。 */
#define XU_BLEND_CH(shift) \
        xu_clamp_i((int)((1-fx)*(1-fy)*((p00>>(shift))&0xFF) + fx*(1-fy)*((p10>>(shift))&0xFF) + \
                        (1-fx)*fy*((p01>>(shift))&0xFF) + fx*fy*((p11>>(shift))&0xFF) + 0.5), 0, 255)
    int a = XU_BLEND_CH(24), r = XU_BLEND_CH(16), g = XU_BLEND_CH(8), b = XU_BLEND_CH(0); /* 四通道 */
#undef XU_BLEND_CH
    return XU_ARGB(a, r, g, b); /* 合成 */
}

/* 采样平均色：步进采样，给信息面板用。 */
XuPixel xu_image_avg_color(const XuImage* img)
{
    if (!img || !img->px) return 0; /* 防空 */
    long long r = 0, g = 0, b = 0;
    long long n = 0; /* 累加器 */
    int sx = img->w / 200;
    if (sx < 1) sx = 1; /* 横向步长 */
    int sy = img->h / 200;
    if (sy < 1) sy = 1; /* 纵向步长 */
    for (int y = 0; y < img->h; y += sy)
    {
        /* 逐采样行 */
        for (int x = 0; x < img->w; x += sx)
        {
            /* 逐采样列 */
            XuPixel p = img->px[(size_t)y * img->w + x]; /* 像素 */
            r += XU_R(p);
            g += XU_G(p);
            b += XU_B(p);
            n++; /* 累加 */
        }
    }
    if (n == 0) return 0; /* 无样本 */
    return XU_ARGB(255, (int)(r / n), (int)(g / n), (int)(b / n)); /* 平均 */
}

/* 双线性缩放：目标尺寸任意，对齐像素中心减少偏移。 */
XuImage* xu_image_resample(const XuImage* src, int w, int h)
{
    if (!src) return NULL; /* 空源 */
    if (w < 1) w = 1;
    if (h < 1) h = 1; /* 最小 1 */
    XuImage* dst = xu_image_new(w, h); /* 目标 */
    if (!dst) return NULL; /* 失败 */
    double sx = (double)src->w / (double)w; /* 横向比例 */
    double sy = (double)src->h / (double)h; /* 纵向比例 */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        double srcY = (y + 0.5) * sy - 0.5; /* 对齐中心 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            double srcX = (x + 0.5) * sx - 0.5; /* 对齐中心 */
            dst->px[(size_t)y * w + x] = xu_image_sample(src, srcX, srcY); /* 采样 */
        }
    }
    return dst; /* 返回 */
}

/* 按长边限制缩放：预览提速的关键。 */
XuImage* xu_image_fit_preview(const XuImage* src, int maxEdge)
{
    if (!src) return NULL; /* 空源 */
    int longEdge = src->w > src->h ? src->w : src->h; /* 长边 */
    if (maxEdge < 64) maxEdge = 64; /* 下限 */
    if (longEdge <= maxEdge) return xu_image_clone(src); /* 已经够小 */
    double scale = (double)maxEdge / (double)longEdge; /* 比例 */
    int w = xu_round_i(src->w * scale);
    if (w < 1) w = 1; /* 目标宽 */
    int h = xu_round_i(src->h * scale);
    if (h < 1) h = 1; /* 目标高 */
    return xu_image_resample(src, w, h); /* 缩放 */
}

/* 90 度旋转：turns 0..3。 */
XuImage* xu_image_rotate_quarter(const XuImage* src, int turns)
{
    if (!src) return NULL; /* 空源 */
    int t = ((turns % 4) + 4) % 4; /* 归一到 0..3 */
    if (t == 0) return xu_image_clone(src); /* 不转 */
    if (t == 2)
    {
        /* 180 度 */
        XuImage* r = xu_image_new(src->w, src->h); /* 同尺寸 */
        if (!r) return NULL; /* 失败 */
        for (int y = 0; y < src->h; ++y) /* 逐行 */
            for (int x = 0; x < src->w; ++x) /* 逐列 */
                r->px[(size_t)(src->h - 1 - y) * src->w + (src->w - 1 - x)] = src->px[(size_t)y * src->w + x];
        /* 对角翻转 */
        return r; /* 返回 */
    }
    XuImage* r = xu_image_new(src->h, src->w); /* 宽高互换 */
    if (!r) return NULL; /* 失败 */
    for (int y = 0; y < src->h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < src->w; ++x)
        {
            /* 逐列 */
            int nx = (t == 1) ? (src->h - 1 - y) : y; /* 顺时针/逆时针 X */
            int ny = (t == 1) ? x : (src->w - 1 - x); /* 顺时针/逆时针 Y */
            r->px[(size_t)ny * r->w + nx] = src->px[(size_t)y * src->w + x]; /* 写入 */
        }
    }
    return r; /* 返回 */
}

/* 水平/垂直翻转。 */
XuImage* xu_image_flip(const XuImage* src, int horiz, int vert)
{
    if (!src) return NULL; /* 空源 */
    XuImage* r = xu_image_new(src->w, src->h); /* 结果 */
    if (!r) return NULL; /* 失败 */
    for (int y = 0; y < src->h; ++y)
    {
        /* 逐行 */
        int ny = vert ? (src->h - 1 - y) : y; /* 纵向目标 */
        for (int x = 0; x < src->w; ++x)
        {
            /* 逐列 */
            int nx = horiz ? (src->w - 1 - x) : x; /* 横向目标 */
            r->px[(size_t)ny * r->w + nx] = src->px[(size_t)y * src->w + x]; /* 写入 */
        }
    }
    return r; /* 返回 */
}

/* 任意角旋转：先扩画布，逆变换采样，最后裁掉透明角。 */
XuImage* xu_image_rotate_free(const XuImage* src, double degrees)
{
    if (!src) return NULL; /* 空源 */
    double rad = degrees * XU_DEG2RAD; /* 转弧度 */
    double cs = cos(rad), sn = sin(rad); /* 预计算 */
    double cw = fabs(src->w * cs) + fabs(src->h * sn); /* 包围盒宽 */
    double ch = fabs(src->w * sn) + fabs(src->h * cs); /* 包围盒高 */
    int nw = (int)ceil(cw);
    if (nw < 1) nw = 1; /* 新宽 */
    int nh = (int)ceil(ch);
    if (nh < 1) nh = 1; /* 新高 */
    XuImage* rot = xu_image_new(nw, nh); /* 新画布（透明） */
    if (!rot) return NULL; /* 失败 */
    double cx = (src->w - 1) / 2.0, cy = (src->h - 1) / 2.0; /* 原中心 */
    double ncx = (nw - 1) / 2.0, ncy = (nh - 1) / 2.0; /* 新中心 */
    for (int y = 0; y < nh; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < nw; ++x)
        {
            /* 逐列 */
            double dx = x - ncx, dy = y - ncy; /* 目标相对中心 */
            double sx = dx * cs + dy * sn + cx; /* 逆变换 X */
            double sy = -dx * sn + dy * cs + cy; /* 逆变换 Y */
            if (sx >= 0 && sy >= 0 && sx <= src->w - 1 && sy <= src->h - 1) /* 只在有效区填充 */
                rot->px[(size_t)y * nw + x] = xu_image_sample(src, sx, sy); /* 采样 */
        }
    }
    XuImage* trimmed = xu_image_trim_transparent(rot); /* 裁掉黑角 */
    xu_image_unref(rot); /* 释放中间图 */
    return trimmed; /* 返回 */
}

/* 裁掉 alpha<=8 的边缘。 */
XuImage* xu_image_trim_transparent(const XuImage* src)
{
    if (!src) return NULL; /* 空源 */
    int minX = src->w, minY = src->h, maxX = -1, maxY = -1; /* 边界 */
    for (int y = 0; y < src->h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < src->w; ++x)
        {
            /* 逐列 */
            if (XU_A(src->px[(size_t)y * src->w + x]) > 8)
            {
                /* 不透明像素 */
                if (x < minX) minX = x;
                if (x > maxX) maxX = x; /* 更新横向 */
                if (y < minY) minY = y;
                if (y > maxY) maxY = y; /* 更新纵向 */
            }
        }
    }
    if (maxX < minX || (minX == 0 && minY == 0 && maxX == src->w - 1 && maxY == src->h - 1))
        return xu_image_clone(src); /* 无可裁 */
    return xu_image_crop(src, minX, minY, maxX - minX + 1, maxY - minY + 1); /* 裁剪 */
}

/* 裁剪：参数自动钳制。 */
XuImage* xu_image_crop(const XuImage* src, int x, int y, int w, int h)
{
    if (!src) return NULL; /* 空源 */
    if (w < 1) w = 1;
    if (h < 1) h = 1; /* 最小 1 */
    if (w > src->w) w = src->w;
    if (h > src->h) h = src->h; /* 不超原图 */
    x = xu_clamp_i(x, 0, src->w - w); /* 左边界 */
    y = xu_clamp_i(y, 0, src->h - h); /* 上边界 */
    XuImage* r = xu_image_new(w, h); /* 结果 */
    if (!r) return NULL; /* 失败 */
    for (int j = 0; j < h; ++j) /* 逐行复制 */
        memcpy(r->px + (size_t)j * w, src->px + (size_t)(y + j) * src->w + x, (size_t)w * sizeof(XuPixel)); /* 一行 */
    return r; /* 返回 */
}

/* 把 src 按 opacity 混合到 dst 的 (ox,oy)，标准 over 混合。 */
void xu_image_blend(XuImage* dst, const XuImage* src, int ox, int oy, double opacity)
{
    if (!dst || !src) return; /* 防空 */
    int global = xu_clamp_i((int)(opacity * 255.0 + 0.5), 0, 255); /* 全局 alpha */
    for (int j = 0; j < src->h; ++j)
    {
        /* 逐行 */
        int ty = oy + j;
        if (ty < 0 || ty >= dst->h) continue; /* 越界 */
        for (int i = 0; i < src->w; ++i)
        {
            /* 逐列 */
            int tx = ox + i;
            if (tx < 0 || tx >= dst->w) continue; /* 越界 */
            XuPixel sp = src->px[(size_t)j * src->w + i]; /* 源像素 */
            int sa = XU_A(sp) * global / 255; /* 源 alpha × 全局 */
            if (sa <= 0) continue; /* 全透明跳过 */
            XuPixel dp = dst->px[(size_t)ty * dst->w + tx]; /* 目标像素 */
            int r = (XU_R(sp) * sa + XU_R(dp) * (255 - sa)) / 255; /* 红 */
            int g = (XU_G(sp) * sa + XU_G(dp) * (255 - sa)) / 255; /* 绿 */
            int b = (XU_B(sp) * sa + XU_B(dp) * (255 - sa)) / 255; /* 蓝 */
            int da = XU_A(dp) > sa ? XU_A(dp) : sa; /* 目标透明取大 */
            dst->px[(size_t)ty * dst->w + tx] = XU_ARGB(da, r, g, b); /* 写回 */
        }
    }
}

/* 把 GDI+ 位图转换成我们的数组：统一 32bppARGB，一次绘制完成。 */
static XuImage* xu_image_from_gpbitmap(GpBitmap* bmp)
{
    if (!bmp) return NULL; /* 空位图 */
    UINT w = 0, h = 0; /* 尺寸 */
    if (GdipGetImageWidth((GpImage*)bmp, &w) != 0)
    {
        GdipDisposeImage((GpImage*)bmp);
        return NULL;
    } /* 取宽 */
    if (GdipGetImageHeight((GpImage*)bmp, &h) != 0)
    {
        GdipDisposeImage((GpImage*)bmp);
        return NULL;
    } /* 取高 */
    XuImage* img = xu_image_new((int)w, (int)h); /* 目标 */
    if (!img)
    {
        GdipDisposeImage((GpImage*)bmp);
        return NULL;
    } /* 失败 */
    GpBitmap* dst = NULL; /* 目标 GDI+ 位图 */
    GpGraphics* g = NULL; /* 绘图上下文 */
    XuGpStatus st = GdipCreateBitmapFromScan0((INT)w, (INT)h, (INT)w * 4, XU_PIXELFORMAT_32BPP_ARGB, (BYTE*)img->px,
                                              &dst); /* 引用我们的内存 */
    if (st == 0) st = GdipGetImageGraphicsContext((GpImage*)dst, &g); /* 取上下文 */
    if (st == 0)
    {
        /* 设置高质量参数 */
        GdipSetInterpolationMode(g, XU_INTERP_HIGH_QUALITY_BICUBIC); /* 双三次 */
        GdipSetPixelOffsetMode(g, XU_PIXEL_OFFSET_HIGH_QUALITY); /* 高质量偏移 */
        GdipSetCompositingMode(g, XU_COMPOSITING_SOURCE_OVER); /* 正常混合 */
        st = GdipDrawImageRectI(g, (GpImage*)bmp, 0, 0, (INT)w, (INT)h); /* 画满 */
    }
    if (g) GdipDeleteGraphics(g); /* 释放上下文 */
    if (dst) GdipDisposeImage((GpImage*)dst); /* 释放目标位图 */
    GdipDisposeImage((GpImage*)bmp); /* 释放源位图 */
    if (st != 0)
    {
        xu_image_unref(img);
        return NULL;
    } /* 失败 */
    /* 某些解码器不给 alpha，徐某检测首个像素，全 0 就补齐。 */
    if (img->w > 0 && img->h > 0 && XU_A(img->px[0]) == 0)
    {
        int any = 0; /* 是否出现不透明 */
        for (size_t i = 0; i < (size_t)img->w * img->h; ++i) if (XU_A(img->px[i]))
        {
            any = 1;
            break;
        } /* 扫一遍 */
        if (!any) for (size_t i = 0; i < (size_t)img->w * img->h; ++i) img->px[i] |= 0xFF000000u; /* 补 alpha */
    }
    return img; /* 返回 */
}

/* 从文件加载，常规解码失败时走 RAW 内嵌预览。 */
XuImage* xu_image_from_file(const wchar_t* path, wchar_t* err, size_t errCap)
{
    if (err && errCap) err[0] = 0; /* 清错误 */
    if (!path || !*path)
    {
        if (err) xu_wide_copy(err, errCap, L"路径为空");
        return NULL;
    } /* 参数 */
    GpBitmap* bmp = NULL; /* GDI+ 位图 */
    XuGpStatus st = GdipCreateBitmapFromFile(path, &bmp); /* 尝试常规解码 */
    if (st == 0 && bmp) return xu_image_from_gpbitmap(bmp); /* 成功 */
    XuImage* raw = xu_image_extract_embedded_preview(path); /* RAW 兜底 */
    if (raw) return raw; /* 找到预览 */
    if (err && errCap) swprintf(err, errCap, L"无法解码该文件（状态 %d），也不是含内嵌 JPEG 的 RAW。", (int)st); /* 错误说明 */
    xu_log(L"打开失败：%s（GDI+ 状态 %d）", path, (int)st); /* 记日志 */
    return NULL; /* 失败 */
}

/* 从 HBITMAP 拷贝（剪贴板、缩略图都可能用）。 */
XuImage* xu_image_from_hbitmap(HBITMAP hbm)
{
    if (!hbm) return NULL; /* 空句柄 */
    GpBitmap* bmp = NULL; /* GDI+ 位图 */
    if (GdipCreateBitmapFromHBITMAP(hbm, NULL, &bmp) != 0 || !bmp) return NULL; /* 创建 */
    return xu_image_from_gpbitmap(bmp); /* 转换 */
}

/* 从剪贴板读图：优先 CF_BITMAP，其次 CF_DIB，最后 CF_HDROP。 */
XuImage* xu_image_from_clipboard(void)
{
    if (!OpenClipboard(NULL)) return NULL; /* 打不开 */
    XuImage* result = NULL; /* 结果 */
    if (IsClipboardFormatAvailable(CF_BITMAP))
    {
        /* CF_BITMAP 最省事 */
        HBITMAP hbm = (HBITMAP)GetClipboardData(CF_BITMAP); /* 取位图 */
        if (hbm) result = xu_image_from_hbitmap(hbm); /* 拷贝 */
    }
    if (!result && IsClipboardFormatAvailable(CF_DIB))
    {
        /* CF_DIB 兜底 */
        HGLOBAL mem = (HGLOBAL)GetClipboardData(CF_DIB); /* 取内存 */
        if (mem)
        {
            /* 有数据 */
            BITMAPINFOHEADER* bih = (BITMAPINFOHEADER*)GlobalLock(mem); /* 锁 */
            if (bih)
            {
                /* 解析头 */
                int w = (int)bih->biWidth; /* 宽 */
                int h = abs((int)bih->biHeight); /* 高（可能为负，表示自上而下） */
                int bpp = bih->biBitCount; /* 位深 */
                BYTE* bits = (BYTE*)bih + bih->biSize + (bpp <= 8 ? (1 << bpp) * 4 : 0); /* 像素起点 */
                if (bih->biCompression == BI_BITFIELDS) bits += 12; /* 位域掩码 */
                if ((bpp == 24 || bpp == 32) && w > 0 && h > 0)
                {
                    /* 只处理常见位深 */
                    XuImage* img = xu_image_new(w, h); /* 新图 */
                    if (img)
                    {
                        /* 成功 */
                        int stride = ((w * bpp + 31) / 32) * 4; /* 行字节数 */
                        for (int y = 0; y < h; ++y)
                        {
                            /* 逐行 */
                            int sy = (bih->biHeight > 0) ? (h - 1 - y) : y; /* 方向 */
                            BYTE* row = bits + (size_t)sy * stride; /* 源行 */
                            for (int x = 0; x < w; ++x)
                            {
                                /* 逐列 */
                                BYTE b = row[x * (bpp / 8) + 0]; /* 蓝 */
                                BYTE g = row[x * (bpp / 8) + 1]; /* 绿 */
                                BYTE r = row[x * (bpp / 8) + 2]; /* 红 */
                                BYTE a = (bpp == 32) ? row[x * 4 + 3] : 255; /* alpha */
                                if (a == 0 && bpp == 32) a = 255; /* 有些程序给 0，补满 */
                                img->px[(size_t)y * w + x] = XU_ARGB(a, r, g, b); /* 写入 */
                            }
                        }
                        result = img; /* 成功 */
                    }
                }
                GlobalUnlock(mem); /* 解锁 */
            }
        }
    }
    if (!result && IsClipboardFormatAvailable(CF_HDROP))
    {
        /* 文件列表兜底 */
        HDROP drop = (HDROP)GetClipboardData(CF_HDROP); /* 取句柄 */
        if (drop)
        {
            /* 有文件 */
            wchar_t file[XU_MAX_PATH]; /* 路径 */
            if (DragQueryFileW(drop, 0, file, XU_MAX_PATH) > 0) result = xu_image_from_file(file, NULL, 0); /* 打开第一个 */
        }
    }
    CloseClipboard(); /* 关闭剪贴板 */
    return result; /* 返回 */
}

/* 转 HBITMAP：自上而下 32 位 DIB，StretchBlt 直接可用。 */
HBITMAP xu_image_to_hbitmap(const XuImage* img)
{
    if (!img || !img->px) return NULL; /* 防空 */
    BITMAPINFO bi; /* 位图信息 */
    memset(&bi, 0, sizeof(bi)); /* 清零 */
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); /* 结构大小 */
    bi.bmiHeader.biWidth = img->w; /* 宽 */
    bi.bmiHeader.biHeight = -img->h; /* 负高表示自上而下 */
    bi.bmiHeader.biPlanes = 1; /* 平面数 */
    bi.bmiHeader.biBitCount = 32; /* 32 位 */
    bi.bmiHeader.biCompression = BI_RGB; /* 不压缩 */
    void* bits = NULL; /* 像素指针 */
    HBITMAP hbm = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0); /* 创建 DIB */
    if (!hbm || !bits)
    {
        if (hbm) DeleteObject(hbm);
        return NULL;
    } /* 失败 */
    memcpy(bits, img->px, (size_t)img->w * (size_t)img->h * sizeof(XuPixel)); /* 复制 */
    return hbm; /* 返回 */
}

/* 根据扩展名/显式格式名选编码器 CLSID。 */
static const CLSID* xu_image_codec_for(const wchar_t* format)
{
    if (!format) return &XU_CLSID_PNG; /* 默认 PNG */
    if (_wcsicmp(format, L"jpg") == 0 || _wcsicmp(format, L"jpeg") == 0) return &XU_CLSID_JPEG; /* JPEG */
    if (_wcsicmp(format, L"bmp") == 0) return &XU_CLSID_BMP; /* BMP */
    if (_wcsicmp(format, L"gif") == 0) return &XU_CLSID_GIF; /* GIF */
    if (_wcsicmp(format, L"tif") == 0 || _wcsicmp(format, L"tiff") == 0) return &XU_CLSID_TIFF; /* TIFF */
    if (_wcsicmp(format, L"ico") == 0) return &XU_CLSID_ICO; /* ICO */
    return &XU_CLSID_PNG; /* 其它一律 PNG */
}

/* 保存：JPEG 走质量参数，其余直接写。 */
int xu_image_save(XuImage* img, const wchar_t* path, const wchar_t* format, int quality, wchar_t* err, size_t errCap)
{
    if (err && errCap) err[0] = 0; /* 清错误 */
    if (!img || !path)
    {
        if (err) xu_wide_copy(err, errCap, L"参数为空");
        return 0;
    } /* 校验 */
    wchar_t dir[XU_MAX_PATH];
    xu_path_dirname(path, dir, XU_MAX_PATH); /* 目录 */
    if (dir[0]) xu_make_dirs(dir); /* 确保存在 */
    const CLSID* codec = xu_image_codec_for(format); /* 编码器 */
    GpBitmap* bmp = NULL; /* GDI+ 位图 */
    if (GdipCreateBitmapFromScan0(img->w, img->h, img->w * 4, XU_PIXELFORMAT_32BPP_ARGB, (BYTE*)img->px, &bmp) != 0 || !
        bmp)
    {
        if (err) xu_wide_copy(err, errCap, L"创建输出位图失败"); /* 失败说明 */
        return 0; /* 失败 */
    }
    XuEncoderParameters params; /* 编码参数 */
    memset(&params, 0, sizeof(params)); /* 清零 */
    LONG qualityValue = xu_clamp_i(quality, 1, 100); /* 质量范围 */
    if (codec == &XU_CLSID_JPEG)
    {
        /* JPEG 需要质量 */
        params.Count = 1; /* 一个参数 */
        params.Parameter[0].Guid = XU_GUID_QUALITY; /* 质量 GUID */
        params.Parameter[0].NumberOfValues = 1; /* 一个值 */
        params.Parameter[0].Type = XU_ENCODER_LONG; /* 长整型 */
        params.Parameter[0].Value = &qualityValue; /* 指向质量 */
    }
    else
    {
        params.Count = 0; /* 其它格式无参数 */
    }
    XuGpStatus st = GdipSaveImageToFile((GpImage*)bmp, path, codec, params.Count ? &params : NULL); /* 保存 */
    GdipDisposeImage((GpImage*)bmp); /* 释放 */
    if (st != 0)
    {
        /* 失败 */
        if (err && errCap) swprintf(err, errCap, L"编码失败（状态 %d）", (int)st); /* 说明 */
        xu_log(L"保存失败：%s（状态 %d）", path, (int)st); /* 日志 */
        return 0; /* 失败 */
    }
    xu_log(L"已保存：%s", path); /* 成功日志 */
    return 1; /* 成功 */
}

/* 手写 16 位未压缩 RGB TIFF：小端、11 个 IFD 条目。 */
int xu_image_save_tiff16(const XuImage* img, const wchar_t* path, wchar_t* err, size_t errCap)
{
    if (err && errCap) err[0] = 0; /* 清错误 */
    if (!img || !path)
    {
        if (err) xu_wide_copy(err, errCap, L"参数为空");
        return 0;
    } /* 校验 */
    wchar_t dir[XU_MAX_PATH];
    xu_path_dirname(path, dir, XU_MAX_PATH); /* 目录 */
    if (dir[0]) xu_make_dirs(dir); /* 确保存在 */
    FILE* fp = _wfopen(path, L"wb"); /* 二进制写 */
    if (!fp)
    {
        if (err && errCap) xu_wide_copy(err, errCap, L"无法创建 TIFF 文件");
        return 0;
    } /* 失败 */
    int w = img->w, h = img->h; /* 尺寸 */
    uint32_t dataSize = (uint32_t)w * (uint32_t)h * 3u * 2u; /* 数据字节数 */
    uint32_t entries = 11; /* IFD 条目数 */
    uint32_t ifdOffset = 8; /* IFD 偏移 */
    uint32_t extraOffset = ifdOffset + 2 + entries * 12 + 4; /* 附加数据起点 */
    uint32_t bitsOffset = extraOffset; /* BitsPerSample 位置 */
    uint32_t stripOffset = bitsOffset + 6; /* 像素数据位置 */
    /* 写 TIFF 头。 */
    fwrite("II", 1, 2, fp); /* 小端标记 */
    uint16_t magic = 42;
    fwrite(&magic, 2, 1, fp); /* 魔数 */
    fwrite(&ifdOffset, 4, 1, fp); /* IFD 偏移 */
    fwrite(&entries, 2, 1, fp); /* 条目数 */
    /* 写 11 个 IFD 条目；type: 3=SHORT, 4=LONG；count=1 时值放 4 字节字段。 */
    uint16_t tag;
    uint16_t type;
    uint32_t count;
    uint32_t value; /* 临时变量 */
#define XU_IFD(t,ty,c,v) do { tag=(t); type=(ty); count=(c); value=(v); fwrite(&tag,2,1,fp); fwrite(&type,2,1,fp); fwrite(&count,4,1,fp); fwrite(&value,4,1,fp); } while(0)
    XU_IFD(256, 4, 1, (uint32_t)w); /* 宽 */
    XU_IFD(257, 4, 1, (uint32_t)h); /* 高 */
    XU_IFD(258, 3, 3, bitsOffset); /* 每样本位数 */
    XU_IFD(259, 3, 1, 1); /* 不压缩 */
    XU_IFD(262, 3, 1, 2); /* RGB */
    XU_IFD(273, 4, 1, stripOffset); /* 数据偏移 */
    XU_IFD(277, 3, 1, 3); /* 三样本 */
    XU_IFD(278, 4, 1, (uint32_t)h); /* 每带行数 */
    XU_IFD(279, 4, 1, dataSize); /* 数据字节数 */
    XU_IFD(284, 3, 1, 1); /* 平面配置 */
    XU_IFD(274, 3, 1, 1); /* 方向 */
#undef XU_IFD
    uint32_t next = 0;
    fwrite(&next, 4, 1, fp); /* 下一个 IFD 为 0 */
    uint16_t sixteen = 16; /* 16 位样本 */
    fwrite(&sixteen, 2, 1, fp);
    fwrite(&sixteen, 2, 1, fp);
    fwrite(&sixteen, 2, 1, fp); /* 三个 BitsPerSample */
    for (int y = 0; y < h; ++y)
    {
        /* 逐行 */
        for (int x = 0; x < w; ++x)
        {
            /* 逐列 */
            XuPixel p = img->px[(size_t)y * w + x]; /* 像素 */
            uint16_t r = (uint16_t)(XU_R(p) * 257); /* 8 位扩展成 16 位 */
            uint16_t g = (uint16_t)(XU_G(p) * 257); /* 绿 */
            uint16_t b = (uint16_t)(XU_B(p) * 257); /* 蓝 */
            fwrite(&r, 2, 1, fp);
            fwrite(&g, 2, 1, fp);
            fwrite(&b, 2, 1, fp); /* 写入 */
        }
    }
    int ok = ferror(fp) == 0; /* 是否出错 */
    fclose(fp); /* 关闭 */
    if (!ok)
    {
        if (err && errCap) xu_wide_copy(err, errCap, L"TIFF 写入失败");
        return 0;
    } /* 失败 */
    xu_log(L"已保存 16 位 TIFF：%s", path); /* 日志 */
    return 1; /* 成功 */
}

/* RAW 兜底：扫描最大内嵌 JPEG，写临时文件后交给 GDI+ 解码。 */
XuImage* xu_image_extract_embedded_preview(const wchar_t* path)
{
    if (!path) return NULL; /* 防空 */
    FILE* fp = _wfopen(path, L"rb"); /* 二进制读 */
    if (!fp) return NULL; /* 失败 */
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET); /* 取大小 */
    if (size < 4 || size > 512L * 1024L * 1024L)
    {
        fclose(fp);
        return NULL;
    } /* 合理范围 */
    BYTE* data = (BYTE*)malloc((size_t)size); /* 整文件读入 */
    if (!data)
    {
        fclose(fp);
        return NULL;
    } /* 失败 */
    size_t got = fread(data, 1, (size_t)size, fp); /* 读 */
    fclose(fp); /* 关 */
    long bestStart = -1;
    long bestLen = 0; /* 最佳段落 */
    long i = 0; /* 游标 */
    while (i + 1 < (long)got)
    {
        /* 扫描 */
        if (data[i] == 0xFF && data[i + 1] == 0xD8)
        {
            /* SOI */
            long start = i; /* 起点 */
            long j = i + 2; /* 从 SOI 后找 EOI */
            while (j + 1 < (long)got)
            {
                /* 找结束 */
                if (data[j] == 0xFF && data[j + 1] == 0xD9)
                {
                    /* EOI */
                    long len = j + 2 - start; /* 段长 */
                    if (len > bestLen)
                    {
                        bestStart = start;
                        bestLen = len;
                    } /* 更大就记 */
                    break; /* 本段结束 */
                }
                ++j; /* 继续 */
            }
            i = (j > i + 2) ? j : i + 2; /* 跳过本段 */
        }
        else
        {
            ++i; /* 继续扫描 */
        }
    }
    if (bestStart < 0 || bestLen < 1024)
    {
        free(data);
        return NULL;
    } /* 太小当缩略图放弃 */
    wchar_t tempDir[MAX_PATH], tempFile[MAX_PATH]; /* 临时路径 */
    GetTempPathW(MAX_PATH, tempDir); /* 临时目录 */
    if (!GetTempFileNameW(tempDir, L"xu_", 0, tempFile))
    {
        free(data);
        return NULL;
    } /* 临时名 */
    FILE* out = _wfopen(tempFile, L"wb"); /* 写临时文件 */
    if (!out)
    {
        free(data);
        return NULL;
    } /* 失败 */
    fwrite(data + bestStart, 1, (size_t)bestLen, out); /* 写 JPEG */
    fclose(out); /* 关 */
    free(data); /* 释放原文件 */
    XuImage* img = xu_image_from_file(tempFile, NULL, 0); /* 递归加载临时 JPEG */
    DeleteFileW(tempFile); /* 删除临时 */
    if (img) xu_log(L"RAW 兜底成功：%s（内嵌 JPEG %ld 字节）", path, bestLen); /* 日志 */
    return img; /* 返回 */
}