#include "xu_cn_keywords.h"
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
QString 打开文件过滤器(); // 打开过滤器

// 支持的保存文件过滤器
QString 保存文件过滤器(); // 保存过滤器

// 根据扩展名判断是否为 RAW
布尔 是否RAW扩展名(常量 QString& path); // 是否 RAW

// 读取图像：自动处理 RAW 嵌入预览与 EXIF 方向
QImage 载入图像(常量 QString& path, QString* error = 空); // 读取

// 保存图像：根据扩展名自动选择编码器；sixteenBit 为真时 TIFF 写 16 位
布尔 保存图像(常量 QImage& image, 常量 QString& path, 整数 质量, QString* error = 空,
        布尔 sixteenBit = 假, 布尔 keepMetadata = 假);

// 写出无压缩 TIFF：bits 取 8 或 16
布尔 写入TIFF(常量 QImage& image, 常量 QString& path, QString* error = 空, 整数 bits = 8); // TIFF

// 把源文件的 EXIF 段复制进目标 JPEG（Orientation 归一为 1，避免二次旋转）
布尔 嵌入EXIF(常量 QString& targetPath, 常量 QString& sourcePath, QString* error = 空); // EXIF

// 生成导出路径：按模板替换 %name% / %film% / %paper% / %date% / %index%
QString 构建导出路径(常量 QString& 目录, 常量 QString& sourcePath,
               常量 QString& 模板, 常量 QString& filmName,
               常量 QString& paperName, 整数 index, 常量 QString& extension);

// 从 RAW 文件里提取最大嵌入 JPEG 预览（找不到返回空图）
QImage 提取内嵌预览(常量 QString& path, QString* error = 空); // 嵌入预览

// 把图像缩略到指定尺寸（保持比例，用于胶片条）
QImage 生成缩略图(常量 QImage& 源图, 整数 size); // 缩略图

#endif // XU_IO_H                                                               // 结束包含保护