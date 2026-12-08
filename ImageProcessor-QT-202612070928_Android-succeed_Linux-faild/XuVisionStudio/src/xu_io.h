// -----------------------------------------------------------------------------
// xu_io.h —— 图像读写与导出
// 作者：徐某
// 说明：支持 Qt 自带格式（JPG/PNG/BMP/GIF/ICO 等），并额外支持：
//       1) RAW 文件的嵌入预览提取（ARW/NEF/CR2/DNG 等）；
//       2) 若编译时启用了 LibRaw，则做完整 RAW 解码；
//       3) 手写无压缩 TIFF 写出，弥补静态 Qt 缺少 TIFF 插件的问题。
// -----------------------------------------------------------------------------
#ifndef XU_IO_H                                                                 // 防止重复包含
#define XU_IO_H                                                                 // 包含标记

#include <QImage>                                                               // 图像
#include <QString>                                                              // 字符串

// 支持的打开文件过滤器（用于文件对话框）
QString xuOpenFileFilter(); // 打开过滤器

// 支持的保存文件过滤器
QString xuSaveFileFilter(); // 保存过滤器

// 根据扩展名判断是否为 RAW
bool xuIsRawExtension(const QString& path); // 是否 RAW

// 读取图像：自动处理 RAW 嵌入预览与 EXIF 方向
QImage xuLoadImage(const QString& path, QString* error = nullptr); // 读取

// 保存图像：根据扩展名自动选择编码器；sixteenBit 为真时 TIFF 写 16 位
bool xuSaveImage(const QImage& image, const QString& path, int quality, QString* error = nullptr,
                 bool sixteenBit = false, bool keepMetadata = false);

// 写出无压缩 TIFF：bits 取 8 或 16
bool xuWriteTiff(const QImage& image, const QString& path, QString* error = nullptr, int bits = 8); // TIFF

// 把源文件的 EXIF 段复制进目标 JPEG（Orientation 归一为 1，避免二次旋转）
bool xuEmbedExif(const QString& targetPath, const QString& sourcePath, QString* error = nullptr); // EXIF

// 生成导出路径：按模板替换 %name% / %film% / %paper% / %date% / %index%
QString xuBuildExportPath(const QString& directory, const QString& sourcePath,
                          const QString& pattern, const QString& filmName,
                          const QString& paperName, int index, const QString& extension);

// 从 RAW 文件里提取最大嵌入 JPEG 预览（找不到返回空图）
QImage xuExtractEmbeddedPreview(const QString& path, QString* error = nullptr); // 嵌入预览

// 把图像缩略到指定尺寸（保持比例，用于胶片条）
QImage xuMakeThumbnail(const QImage& source, int size); // 缩略图

#endif // XU_IO_H                                                               // 结束包含保护