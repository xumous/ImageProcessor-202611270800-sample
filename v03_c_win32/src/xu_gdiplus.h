/* =============================================================================
 * xu_gdiplus.h —— GDI+ 扁平 C 接口声明（纯 C 也能用）
 * 作者：徐某
 * 微软的 gdiplus.h 只能被 C++ 包含（里面全是 namespace 和类），但 gdiplus.dll
 * 导出的其实是一组 C 风格的 GdipXxx 函数。徐某干脆自己声明这一小撮函数，
 * 只保留编译器和链接器需要的类型/常量/GUID，照样能加载 JPG/PNG/TIF 并绘制文字。
 * 这是本工程“零 C++ 依赖”的关键一招。
 * ========================================================================== */
#ifndef XU_GDIPLUS_H
#define XU_GDIPLUS_H

#include <windows.h>                    /* HBITMAP、HDC、GUID 等基础类型 */

#ifndef __cplusplus
#define XU_GDIPAPI __stdcall            /* GDI+ 导出函数使用 stdcall */
#else
#define XU_GDIPAPI                      /* 万一被 C++ 包含也不报错 */
#endif

/* GDI+ 返回状态；Ok 为 0。 */
typedef int XuGpStatus;
/* 图像对象、图形对象、字体等全部用不透明指针表示。 */
typedef void GpImage;
typedef void GpBitmap;
typedef void GpGraphics;
typedef void GpFont;
typedef void GpFontFamily;
typedef void GpBrush;
typedef void GpSolidFill;
typedef void GpStringFormat;
typedef void GpFontCollection;
typedef UINT32 XuARGB; /* 0xAARRGGBB */
typedef float XuREAL;
typedef int XuPixelFormat;
typedef UINT XuGraphicsState; /* SaveGraphics 返回的状态句柄 */

/* 矩形（浮点），MeasureString/DrawString 使用。 */
typedef struct XuGpRectF
{
    XuREAL X; /* 左上 X */
    XuREAL Y; /* 左上 Y */
    XuREAL Width; /* 宽 */
    XuREAL Height; /* 高 */
} XuGpRectF;

/* 编码器信息结构，字段顺序必须与 GdiplusImaging.h 完全一致。 */
typedef struct XuImageCodecInfo
{
    CLSID Clsid; /* 编码器 CLSID */
    GUID FormatID; /* 格式 GUID */
    WCHAR* CodecName; /* 名称 */
    WCHAR* DllName; /* DLL 名 */
    WCHAR* FilenameExtension; /* 扩展名列表 */
    WCHAR* MimeType; /* MIME 类型 */
    DWORD Flags; /* 标志 */
    DWORD Version; /* 版本 */
    DWORD SigCount; /* 签名数量 */
    DWORD SigSize; /* 签名大小 */
    BYTE* SigPattern; /* 签名模式 */
    BYTE* SigMask; /* 签名掩码 */
} XuImageCodecInfo;

/* 一个编码参数（质量 / 色彩深度等）。 */
typedef struct XuEncoderParameter
{
    GUID Guid; /* 参数 GUID */
    ULONG NumberOfValues; /* 值个数 */
    ULONG Type; /* 值类型 */
    void* Value; /* 值指针 */
} XuEncoderParameter;

/* 编码参数数组，Count 后面紧跟实际参数。 */
typedef struct XuEncoderParameters
{
    UINT Count; /* 参数个数 */
    XuEncoderParameter Parameter[1]; /* 第一个参数 */
} XuEncoderParameters;

/* GDI+ 启动输入结构；版本号必须为 1。 */
typedef struct XuGdiplusStartupInput
{
    UINT32 GdiplusVersion; /* 固定 1 */
    void* DebugEventCallback; /* 调试回调，通常 NULL */
    BOOL SuppressBackgroundThread; /* 是否抑制后台线程 */
    BOOL SuppressExternalCodecs; /* 是否抑制外部编解码器 */
} XuGdiplusStartupInput;

/* 启动输出结构（不需要时传 NULL）。 */
typedef struct XuGdiplusStartupOutput
{
    void* NotificationHook; /* 通知钩子 */
    void* NotificationUnhook; /* 取消钩子 */
} XuGdiplusStartupOutput;

/* 常用常量：与 GdiplusEnums.h 完全一致。 */
#define XU_PIXELFORMAT_32BPP_ARGB 0x26200A  /* 32 位 ARGB */
#define XU_INTERP_HIGH_QUALITY_BICUBIC 7    /* 高质量双三次插值 */
#define XU_PIXEL_OFFSET_HIGH_QUALITY 2      /* 高质量像素偏移 */
#define XU_SMOOTHING_ANTIALIAS 4            /* 抗锯齿 */
#define XU_TEXT_HINT_ANTIALIAS_GRIDFIT 3    /* 文字抗锯齿 */
#define XU_COMPOSITING_SOURCE_OVER 0        /* 正常混合 */
#define XU_UNIT_PIXEL 2                     /* 字号单位：像素 */
#define XU_FONT_STYLE_BOLD 1                /* 粗体 */
#define XU_ENCODER_LONG 4                   /* EncoderParameter 的长整型类型 */
#define XU_MATRIX_APPEND 1                  /* 矩阵后乘 */

/* 常用编码器 CLSID：从系统注册的固定 GUID 抄来，省去运行时查找。 */
static const CLSID XU_CLSID_JPEG = {
    0x557CF401, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}
}; /* JPEG */
static const CLSID XU_CLSID_PNG = {
    0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}
}; /* PNG */
static const CLSID XU_CLSID_BMP = {
    0x557CF400, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}
}; /* BMP */
static const CLSID XU_CLSID_GIF = {
    0x557CF402, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}
}; /* GIF */
static const CLSID XU_CLSID_TIFF = {
    0x557CF405, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}
}; /* TIFF */
static const CLSID XU_CLSID_ICO = {
    0x557CF403, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}
}; /* ICO */
/* JPEG 质量参数 GUID。 */
static const GUID XU_GUID_QUALITY = {0x1D5BE4B5, 0xFA4A, 0x452D, {0x9C, 0xDD, 0x5D, 0xB3, 0x51, 0x05, 0xE7, 0xEB}};

/* GDI+ 生命周期：启动/关闭。 */
XuGpStatus XU_GDIPAPI GdiplusStartup(ULONG_PTR* token, const XuGdiplusStartupInput* input,
                                     XuGdiplusStartupOutput* output); /* 启动 */
void XU_GDIPAPI GdiplusShutdown(ULONG_PTR token); /* 关闭 */

/* 位图创建 / 销毁 / 尺寸。 */
XuGpStatus XU_GDIPAPI GdipCreateBitmapFromScan0(INT width, INT height, INT stride, XuPixelFormat format, BYTE* scan0,
                                                GpBitmap** bitmap); /* 从像素创建 */
XuGpStatus XU_GDIPAPI GdipCreateBitmapFromFile(const WCHAR* filename, GpBitmap** bitmap); /* 从文件加载 */
XuGpStatus XU_GDIPAPI GdipCreateBitmapFromHBITMAP(HBITMAP hbm, HPALETTE hpal, GpBitmap** bitmap); /* 从 HBITMAP 创建 */
XuGpStatus XU_GDIPAPI GdipDisposeImage(GpImage* image); /* 销毁图像 */
XuGpStatus XU_GDIPAPI GdipGetImageWidth(GpImage * image, UINT * width); /* 取宽 */
XuGpStatus XU_GDIPAPI GdipGetImageHeight(GpImage * image, UINT * height); /* 取高 */

/* 绘图上下文与属性。 */
XuGpStatus XU_GDIPAPI GdipGetImageGraphicsContext(GpImage* image, GpGraphics** graphics); /* 取绘图上下文 */
XuGpStatus XU_GDIPAPI GdipDeleteGraphics(GpGraphics* graphics); /* 销毁上下文 */
XuGpStatus XU_GDIPAPI GdipSetInterpolationMode(GpGraphics* graphics, int mode); /* 插值模式 */
XuGpStatus XU_GDIPAPI GdipSetPixelOffsetMode(GpGraphics* graphics, int mode); /* 像素偏移模式 */
XuGpStatus XU_GDIPAPI GdipSetSmoothingMode(GpGraphics* graphics, int mode); /* 平滑模式 */
XuGpStatus XU_GDIPAPI GdipSetTextRenderingHint(GpGraphics* graphics, int hint); /* 文字渲染提示 */
XuGpStatus XU_GDIPAPI GdipSetCompositingMode(GpGraphics* graphics, int mode); /* 合成模式 */
XuGpStatus XU_GDIPAPI GdipDrawImageRectI(GpGraphics* graphics, GpImage* image, INT x, INT y, INT w, INT h); /* 缩放绘制 */

/* 保存。 */
XuGpStatus XU_GDIPAPI GdipSaveImageToFile(GpImage* image, const WCHAR* filename, const CLSID* encoder,
                                          const XuEncoderParameters* params); /* 保存到文件 */
XuGpStatus XU_GDIPAPI GdipGetImageEncodersSize(UINT * numEncoders, UINT * size); /* 编码器数量与缓冲大小 */
XuGpStatus XU_GDIPAPI GdipGetImageEncoders(UINT numEncoders, UINT size, XuImageCodecInfo* encoders); /* 取编码器数组 */

/* 字体、画刷、字符串。 */
XuGpStatus XU_GDIPAPI GdipCreateFontFamilyFromName(const WCHAR* name, GpFontCollection* collection,
                                                   GpFontFamily** family); /* 字体族 */
XuGpStatus XU_GDIPAPI GdipDeleteFontFamily(GpFontFamily* family); /* 销毁字体族 */
XuGpStatus XU_GDIPAPI GdipCreateFont(const GpFontFamily* family, XuREAL emSize, INT style, int unit, GpFont** font);
/* 创建字体 */
XuGpStatus XU_GDIPAPI GdipDeleteFont(GpFont* font); /* 销毁字体 */
XuGpStatus XU_GDIPAPI GdipCreateSolidFill(XuARGB color, GpSolidFill** brush); /* 纯色画刷 */
XuGpStatus XU_GDIPAPI GdipDeleteBrush(GpBrush* brush); /* 销毁画刷 */
XuGpStatus XU_GDIPAPI GdipCreateStringFormat(INT attributes, LANGID language, GpStringFormat** format); /* 字符串格式 */
XuGpStatus XU_GDIPAPI GdipDeleteStringFormat(GpStringFormat* format); /* 销毁格式 */
XuGpStatus XU_GDIPAPI GdipMeasureString(GpGraphics* graphics, const WCHAR* string, INT length, const GpFont* font,
                                        const XuGpRectF* layout, const GpStringFormat* format, XuGpRectF* bounds,
                                        INT* fitted, INT* lines); /* 量文字 */
XuGpStatus XU_GDIPAPI GdipDrawString(GpGraphics* graphics, const WCHAR* string, INT length, const GpFont* font,
                                     const XuGpRectF* layout, const GpStringFormat* format,
                                     const GpBrush* brush); /* 画文字 */

/* 变换栈：平铺/旋转水印靠它。 */
XuGpStatus XU_GDIPAPI GdipSaveGraphics(GpGraphics* graphics, XuGraphicsState* state); /* 保存状态 */
XuGpStatus XU_GDIPAPI GdipRestoreGraphics(GpGraphics* graphics, XuGraphicsState state); /* 恢复状态 */
XuGpStatus XU_GDIPAPI GdipTranslateWorldTransform(GpGraphics* graphics, XuREAL dx, XuREAL dy, int order); /* 平移 */
XuGpStatus XU_GDIPAPI GdipRotateWorldTransform(GpGraphics* graphics, XuREAL angle, int order); /* 旋转 */

#endif /* XU_GDIPLUS_H */