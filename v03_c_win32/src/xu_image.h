/* =============================================================================
 * xu_image.h —— 图像容器与文件/几何/保存接口
 * 作者：徐某
 * 设计照搬参考实现：先把图一次性解码成 32 位 ARGB 数组，所有像素算法都在数组
 * 上跑，显示时才转回 HBITMAP。GDI+ 只负责编解码与水印文字，不参与数值计算。
 * ========================================================================== */
#ifndef XU_IMAGE_H
#define XU_IMAGE_H

#include "xu_common.h"
#include "xu_gdiplus.h"

/* 图像容器：宽、高、像素数组、引用计数。 */
typedef struct XuImage
{
    int w; /* 宽度（至少 1） */
    int h; /* 高度（至少 1） */
    XuPixel* px; /* 0xAARRGGBB 像素，行优先 */
    LONG refs; /* 引用计数，渲染线程安全 */
} XuImage;

/* GDI+ 生命周期：进程启动调用一次，退出关闭。 */
int xu_gdiplus_init(void); /* 初始化，成功返回 1 */
void xu_gdiplus_shutdown(void); /* 关闭 */

/* 创建/销毁。 */
XuImage* xu_image_new(int w, int h); /* 新建全透明图 */
XuImage* xu_image_clone(const XuImage* src); /* 深拷贝 */
void xu_image_ref(XuImage* img); /* 增加引用 */
void xu_image_unref(XuImage* img); /* 减少引用，归零释放 */

/* 像素访问：Get 越界钳制到边缘，Set 越界忽略。 */
XuPixel xu_image_get(const XuImage* img, int x, int y); /* 安全取像素 */
void xu_image_set(XuImage* img, int x, int y, XuPixel p); /* 安全写像素 */
XuPixel xu_image_sample(const XuImage* img, double x, double y); /* 双线性采样 */
XuPixel xu_image_avg_color(const XuImage* img); /* 采样平均色 */

/* 几何。 */
XuImage* xu_image_resample(const XuImage* src, int w, int h); /* 双线性缩放 */
XuImage* xu_image_fit_preview(const XuImage* src, int maxEdge); /* 按长边缩小 */
XuImage* xu_image_rotate_quarter(const XuImage* src, int turns); /* 90 度旋转 */
XuImage* xu_image_flip(const XuImage* src, int horiz, int vert); /* 翻转 */
XuImage* xu_image_rotate_free(const XuImage* src, double degrees); /* 任意角并裁透明角 */
XuImage* xu_image_trim_transparent(const XuImage* src); /* 裁掉透明边 */
XuImage* xu_image_crop(const XuImage* src, int x, int y, int w, int h); /* 裁剪 */
void xu_image_blend(XuImage* dst, const XuImage* src, int ox, int oy, double opacity); /* alpha 混合 */

/* 编解码。 */
XuImage* xu_image_from_file(const wchar_t* path, wchar_t* err, size_t errCap); /* 支持格式 + RAW 兜底 */
XuImage* xu_image_from_hbitmap(HBITMAP hbm); /* 从 HBITMAP 拷贝 */
XuImage* xu_image_from_clipboard(void); /* 从剪贴板 DIB 读取 */
HBITMAP xu_image_to_hbitmap(const XuImage* img); /* 转 HBITMAP 供绘制 */
int xu_image_save(XuImage* img, const wchar_t* path, const wchar_t* format, int quality, wchar_t* err, size_t errCap);
/* JPG/PNG/BMP/TIFF/GIF */
int xu_image_save_tiff16(const XuImage* img, const wchar_t* path, wchar_t* err, size_t errCap); /* 手写 16 位 TIFF */

/* RAW 兜底：扫描最大内嵌 JPEG 预览。 */
XuImage* xu_image_extract_embedded_preview(const wchar_t* path);

#endif /* XU_IMAGE_H */