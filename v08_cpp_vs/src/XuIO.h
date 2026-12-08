// -----------------------------------------------------------------------------
// XuIO.h —— 图像读写、RAW 预览兜底、手写 TIFF 与导出路径
// 作者：徐某
// 徐某说：GDI+ 是一把好用的旧钥匙，能开 JPG/PNG/BMP/GIF/TIF 这几把锁；
// 至于 16 位 TIFF，他偏要自己一格一格地写，图个心里踏实。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuImage.h"                                                           // 位图

namespace xu
{
    // 进入命名空间

    // 文件过滤器（Win32 对话框用）。
    std::wstring openFileFilter(); // 打开过滤
    std::wstring saveFileFilter(); // 保存过滤
    bool isRawExtension(const std::wstring& path); // 是否 RAW

    // 读取图像（自动处理 EXIF 方向与 RAW 内嵌预览）。
    Bitmap loadImage(const std::wstring& path, std::wstring* error = nullptr); // 读取
    // 保存图像（JPG/PNG/BMP/TIF，16 位只对 TIFF 生效）。
    bool saveImage(const Bitmap& image, const std::wstring& path, int quality,
                   std::wstring* error = nullptr, bool sixteenBit = false, bool keepMetadata = false); // 保存
    // 手写 TIFF。
    bool writeTiff(const Bitmap& image, const std::wstring& path, int bits, std::wstring* error = nullptr); // TIFF
    // 把源文件 EXIF 嵌入目标 JPEG。
    bool embedExif(const std::wstring& targetPath, const std::wstring& sourcePath,
                   std::wstring* error = nullptr); // EXIF
    // 导出路径。
    std::wstring buildExportPath(const std::wstring& directory, const std::wstring& sourcePath,
                                 const std::wstring& pattern, const std::wstring& filmName,
                                 const std::wstring& paperName, int index, const std::wstring& extension); // 路径
    // RAW 内嵌最大 JPEG。
    Bitmap extractEmbeddedPreview(const std::wstring& path, std::wstring* error = nullptr); // 预览
    // 缩略图。
    Bitmap makeThumbnail(const Bitmap& source, int size); // 缩略图
} // namespace xu                                                              // 命名空间结束