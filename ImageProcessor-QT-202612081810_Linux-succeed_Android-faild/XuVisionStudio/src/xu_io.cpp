// -----------------------------------------------------------------------------
// xu_io.cpp —— 图像读写实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_io.h"                                                              // 自身接口
#include "xu_common.h"                                                          // 公共工具
#include "xu_image.h"                                                           // 图像算子

#include <QBuffer>                                                              // 内存缓冲
#include <QDateTime>                                                            // 时间
#include <QDir>                                                                 // 目录
#include <QFile>                                                                // 文件
#include <QFileInfo>                                                            // 文件信息
#include <QImageReader>                                                         // 读取器
#include <QImageWriter>                                                         // 写入器
#include <QTransform>                                                           // 几何变换
#include <algorithm>                                                            // 算法
#include <cstring>                                                              // memcpy
#include <string>                                                               // std::wstring
#include <vector>                                                               // 数组

// 如果构建系统定义了 XU_HAVE_LIBRAW，就启用完整 RAW 解码
#ifdef XU_HAVE_LIBRAW                                                           // LibRaw 条件编译
#include <libraw/libraw.h>                                                      // LibRaw 头文件
#endif                                                                          // 结束条件

// 打开文件过滤器
QString xuOpenFileFilter() // 过滤器
{
    return QStringLiteral(
        "所有支持的图像 (*.jpg *.jpeg *.png *.bmp *.gif *.ico *.tga *.ppm *.pgm *.pnm *.wbmp *.xbm *.xpm *.dng *.arw *.nef *.cr2 *.cr3 *.raf *.orf *.rw2 *.pef *.srw *.raw);;"
        "常用图片 (*.jpg *.jpeg *.png *.bmp *.gif *.ico);;"
        "RAW 相机文件 (*.dng *.arw *.nef *.cr2 *.cr3 *.raf *.orf *.rw2 *.pef *.srw *.raw);;"
        "所有文件 (*.*)"); // 返回过滤器字符串
}

// 保存文件过滤器
QString xuSaveFileFilter() // 过滤器
{
    return QStringLiteral("JPEG 图片 (*.jpg *.jpeg);;PNG 图片 (*.png);;BMP 图片 (*.bmp);;"
        "TIFF 图片 (*.tif *.tiff);;ICO 图标 (*.ico);;所有文件 (*.*)"); // 保存格式
}

// 是否 RAW 扩展名
bool xuIsRawExtension(const QString& path) // 判断
{
    const QString suffix = QFileInfo(path).suffix().toLower(); // 扩展名
    static const QStringList rawSuffixes = {
        // RAW 列表
        QStringLiteral("dng"), QStringLiteral("arw"), QStringLiteral("nef"), // 常见 RAW
        QStringLiteral("cr2"), QStringLiteral("cr3"), QStringLiteral("raf"), // 佳能/富士
        QStringLiteral("orf"), QStringLiteral("rw2"), QStringLiteral("pef"), // 奥林巴斯/松下/宾得
        QStringLiteral("srw"), QStringLiteral("raw"), QStringLiteral("3fr"), // 三星/哈苏
        QStringLiteral("erf"), QStringLiteral("mef"), QStringLiteral("mos"), // 其它
        QStringLiteral("mrw"), QStringLiteral("x3f") // 美能达/适马
    };
    return rawSuffixes.contains(suffix); // 是否在列表里
}

// 读取图像
QImage xuLoadImage(const QString& path, QString* error) // 读取
{
    if (path.isEmpty()) // 路径为空
    {
        if (error) *error = QStringLiteral("文件路径为空"); // 错误信息
        return QImage(); // 返回空图
    }
    const QFileInfo info(path); // 文件信息
    if (!info.exists() || !info.isFile()) // 文件不存在
    {
        if (error) *error = QStringLiteral("文件不存在：%1").arg(path); // 错误信息
        return QImage(); // 返回
    }
    QImage image; // 结果图
    if (xuIsRawExtension(path)) // RAW 文件
    {
#ifdef XU_HAVE_LIBRAW                                                           // 有 LibRaw
        libraw_data_t* raw = libraw_init(0); // 初始化
        if (raw) // 成功
        {
 


#ifdef _WIN32                                                                  // Windows 使用宽字符路径，支持中文文件名
        const std::wstring widePath = QDir::toNativeSeparators(path).toStdWString(); // 转宽字符
        const int openResult = libraw_open_wfile(raw, widePath.c_str()); // 打开
#else                                                                           // 其它平台
        const int openResult = libraw_open_file(raw, path.toUtf8().constData()); // 打开
#endif                                                                          // 结束
        if (openResult == LIBRAW_SUCCESS) // 打开成功
        {
            raw->params.output_bps = 8; // 8 位输出
            raw->params.use_camera_wb = 1; // 使用相机白平衡
            raw->params.no_auto_bright = 0; // 允许自动亮度
            raw->params.output_color = 1; // sRGB
            if (libraw_unpack(raw) == LIBRAW_SUCCESS) // 解包
            {
                if (libraw_dcraw_process(raw) == LIBRAW_SUCCESS) // 处理
                {
                    int rawError = 0; // LibRaw 错误码
                    libraw_processed_image_t* processed = libraw_dcraw_make_mem_image(raw, &rawError); // 取图像
                    if (processed && processed->type == LIBRAW_IMAGE_BITMAP) // 位图
                    {
                        image = QImage(processed->data, processed->width, processed->height,
                                       processed->width * processed->colors, QImage::Format_RGB888).copy(); // 构造
                        // 按 LibRaw 记录的翻转码纠正方向（3=180°，5=逆时针 90°，6=顺时针 90°）
                        const int flip = raw->sizes.flip; // 翻转码
                        if (flip == 3) // 180 度
                            image = image.mirrored(true, true); // 水平+垂直 = 180
                        else if (flip == 5) // 逆时针 90
                            image = image.transformed(QTransform().rotate(-90), Qt::SmoothTransformation); // 旋转
                        else if (flip == 6) // 顺时针 90
                            image = image.transformed(QTransform().rotate(90), Qt::SmoothTransformation); // 旋转
                    }
                    if (processed) // 释放
                        libraw_dcraw_clear_mem(processed); // 清理
                }
            }
        }
        libraw_close(raw); // 关闭
        }
#endif                                                                          // 结束 LibRaw
        if (image.isNull()) // 仍然失败
            image = xuExtractEmbeddedPreview(path, error); // 提取嵌入预览
    }
    if (image.isNull()) // 普通文件或 RAW 失败
    {
        QImageReader reader(path); // 读取器
        reader.setAutoTransform(true); // 自动应用 EXIF 方向
        image = reader.read(); // 读取
        if (image.isNull() && reader.error() != QImageReader::UnknownError) // 读取失败
        {
            if (error) *error = reader.errorString(); // 记录错误
        }
        if (image.isNull()) // 再试嵌入预览
            image = xuExtractEmbeddedPreview(path, error); // 兜底
    }
    if (image.isNull()) // 最终失败
    {
        if (error && error->isEmpty()) // 没错误信息
            *error = QStringLiteral("无法识别的图像格式"); // 默认错误
        return QImage(); // 返回空图
    }
    return xuToArgb32(image); // 统一格式返回
}

// 保存图像
bool xuSaveImage(const QImage& image, const QString& path, int quality, QString* error,
                 bool sixteenBit, bool keepMetadata)
{
    if (image.isNull()) // 空图
    {
        if (error) *error = QStringLiteral("图像为空，无法保存"); // 错误
        return false; // 失败
    }
    const QString suffix = QFileInfo(path).suffix().toLower(); // 扩展名
    QDir().mkpath(QFileInfo(path).absolutePath()); // 确保目录存在
    if (suffix == QStringLiteral("tif") || suffix == QStringLiteral("tiff")) // TIFF
        return xuWriteTiff(image, path, error, sixteenBit ? 16 : 8); // 手写 TIFF
    QImageWriter writer(path); // 写入器
    if (!suffix.isEmpty()) // 有扩展名
        writer.setFormat(suffix.toUtf8()); // 指定格式
    if (suffix == QStringLiteral("jpg") || suffix == QStringLiteral("jpeg")) // JPEG 质量
    {
        writer.setQuality(xuClampInt(quality, 1, 100)); // 质量
        writer.setOptimizedWrite(true); // 优化编码
        if (keepMetadata) // 写入文本元数据
        {
            writer.setText(QStringLiteral("Software"), QStringLiteral("XuVision Studio 1.0")); // 软件
            writer.setText(QStringLiteral("Description"), image.text(QStringLiteral("Description"))); // 描述
        }
    }
    if (!writer.write(image)) // 写入失败
    {
        if (error) *error = writer.errorString(); // 记录错误
        return false; // 失败
    }
    return true; // 成功
}

// 手写无压缩 TIFF（小端，RGB，8/16 位）
bool xuWriteTiff(const QImage& image, const QString& path, QString* error, int bits) // TIFF
{
    QImage rgb = image.convertToFormat(QImage::Format_RGB32); // 转 RGB
    const int w = rgb.width(); // 宽
    const int h = rgb.height(); // 高
    const int sampleBits = (bits == 16) ? 16 : 8; // 位深
    const int bytesPerSample = sampleBits / 8; // 每样本字节
    if (w <= 0 || h <= 0) // 非法尺寸
    {
        if (error) *error = QStringLiteral("图像尺寸非法"); // 错误
        return false; // 失败
    }
    QFile file(path); // 文件
    if (!file.open(QIODevice::WriteOnly)) // 打开
    {
        if (error) *error = file.errorString(); // 错误
        return false; // 失败
    }
    // 小端写入助手
    auto writeU16 = [&](quint16 v) { file.write(reinterpret_cast<const char*>(&v), 2); }; // 16 位
    auto writeU32 = [&](quint32 v) { file.write(reinterpret_cast<const char*>(&v), 4); }; // 32 位
    file.write("II", 2); // 小端标识
    writeU16(42); // TIFF 魔数
    writeU32(8); // 第一个 IFD 偏移
    const int entryCount = 10; // 条目数
    writeU16(quint16(entryCount)); // 条目数
    const quint32 ifdEnd = 8 + 2 + entryCount * 12 + 4; // IFD 结束偏移
    const quint32 bitsOffset = ifdEnd; // BitsPerSample 数据偏移
    const quint32 stripOffset = bitsOffset + 6; // 像素数据偏移
    auto entry = [&](quint16 tag, quint16 type, quint32 count, quint32 value)
    {
        // 写条目
        writeU16(tag); // 标签
        writeU16(type); // 类型
        writeU32(count); // 数量
        writeU32(value); // 值/偏移
    };
    entry(256, 4, 1, quint32(w)); // 图像宽
    entry(257, 4, 1, quint32(h)); // 图像高
    entry(258, 3, 3, bitsOffset); // 位深（偏移）
    entry(259, 3, 1, 1); // 不压缩
    entry(262, 3, 1, 2); // RGB
    entry(273, 4, 1, stripOffset); // 像素数据偏移
    entry(277, 3, 1, 3); // 每像素 3 样本
    entry(278, 4, 1, quint32(h)); // 每条纹行数
    entry(279, 4, 1, quint32(w) * quint32(h) * 3 * quint32(bytesPerSample)); // 字节数
    entry(284, 3, 1, 1); // 平面配置
    writeU32(0); // 下一个 IFD 为空
    // 位深数据：8,8,8 或 16,16,16
    writeU16(quint16(sampleBits));
    writeU16(quint16(sampleBits));
    writeU16(quint16(sampleBits)); // 三个通道
    // 像素数据：RGB 顺序
    const size_t rowBytes = size_t(w) * 3 * size_t(bytesPerSample); // 行字节数
    std::vector<uchar> row(rowBytes); // 行缓冲
    for (int y = 0; y < h; ++y) // 逐行
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(rgb.constScanLine(y)); // 源行
        for (int x = 0; x < w; ++x) // 逐像素
        {
            const int r = qRed(line[x]); // 红
            const int g = qGreen(line[x]); // 绿
            const int b = qBlue(line[x]); // 蓝
            if (sampleBits == 8) // 8 位
            {
                row[size_t(x) * 3 + 0] = uchar(r); // 红
                row[size_t(x) * 3 + 1] = uchar(g); // 绿
                row[size_t(x) * 3 + 2] = uchar(b); // 蓝
            }
            else // 16 位（把 8 位值扩展到 16 位）
            {
                const quint16 vr = quint16(r * 257); // 红 16 位
                const quint16 vg = quint16(g * 257); // 绿 16 位
                const quint16 vb = quint16(b * 257); // 蓝 16 位
                std::memcpy(&row[size_t(x) * 6 + 0], &vr, 2); // 写入红
                std::memcpy(&row[size_t(x) * 6 + 2], &vg, 2); // 写入绿
                std::memcpy(&row[size_t(x) * 6 + 4], &vb, 2); // 写入蓝
            }
        }
        if (file.write(reinterpret_cast<const char*>(row.data()), qint64(row.size())) != qint64(row.size())) // 写入
        {
            if (error) *error = file.errorString(); // 错误
            file.close(); // 关闭
            return false; // 失败
        }
    }
    file.close(); // 关闭
    return true; // 成功
}

// ------------------------------ EXIF ----------------------------------------

// 从 JPEG 数据中提取 APP1（Exif）段，返回含 FF E1 标记与长度的完整段
static QByteArray xuExtractExifSegment(const QByteArray& jpeg) // 提取
{
    if (jpeg.size() < 4 || quint8(jpeg[0]) != 0xFF || quint8(jpeg[1]) != 0xD8) // 非 JPEG
        return QByteArray(); // 空
    int pos = 2; // 当前偏移
    while (pos + 4 <= jpeg.size()) // 遍历标记
    {
        if (quint8(jpeg[pos]) != 0xFF) // 对齐到标记
        {
            ++pos; // 前进
            continue; // 下一个
        }
        const int marker = quint8(jpeg[pos + 1]); // 标记类型
        if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) // 无长度字段
        {
            pos += 2; // 跳过
            continue; // 下一个
        }
        if (marker == 0xDA || marker == 0xD9) // 扫描数据或结束
            break; // 结束
        const int len = (quint8(jpeg[pos + 2]) << 8) | quint8(jpeg[pos + 3]); // 段长度
        if (len < 2 || pos + 2 + len > jpeg.size()) // 非法长度
            break; // 结束
        if (marker == 0xE1) // APP1
        {
            const QByteArray seg = jpeg.mid(pos, 2 + len); // 截取整段
            if (seg.mid(4, 6) == QByteArray("Exif\0\0", 6)) // 是 EXIF
                return seg; // 返回
        }
        pos += 2 + len; // 跳过该段
    }
    return QByteArray(); // 未找到
}

// 把 EXIF 的 Orientation 改为 1（导出像素已按方向摆正）
static void xuNormalizeExifOrientation(QByteArray& seg) // 方向
{
    const int tiff = 4 + 6; // TIFF 头在段内的偏移（标记2+长度2+"Exif\0\0"6）
    if (seg.size() < tiff + 8) // 太短
        return; // 结束
    const QByteArray order = seg.mid(tiff, 2); // 字节序
    const bool little = order == QByteArray("II", 2); // 小端
    if (!little && order != QByteArray("MM", 2)) // 非法
        return; // 结束
    auto read16 = [&](int p) -> int
    {
        const int a = quint8(seg[p]); // 低字节
        const int b = quint8(seg[p + 1]); // 高字节
        return little ? (a | (b << 8)) : ((a << 8) | b); // 按字节序
    };
    auto read32 = [&](int p) -> quint32
    {
        const quint32 a = quint8(seg[p]); // 字节 0
        const quint32 b = quint8(seg[p + 1]); // 字节 1
        const quint32 c = quint8(seg[p + 2]); // 字节 2
        const quint32 d = quint8(seg[p + 3]); // 字节 3
        return little
                   ? (a | (b << 8) | (c << 16) | (d << 24)) // 小端
                   : ((a << 24) | (b << 16) | (c << 8) | d); // 大端
    };
    const quint32 ifd0 = read32(tiff + 4); // IFD0 偏移
    int p = tiff + int(ifd0); // IFD0 位置
    if (p < 0 || p + 2 > seg.size()) // 越界
        return; // 结束
    const int count = read16(p); // 条目数
    p += 2; // 移到第一个条目
    for (int i = 0; i < count; ++i, p += 12) // 逐条查找
    {
        if (p + 12 > seg.size()) // 越界
            return; // 结束
        if (read16(p) == 0x0112) // Orientation
        {
            if (little) // 小端：01 00
            {
                seg[p + 8] = char(1);
                seg[p + 9] = char(0);
            }
            else // 大端：00 01
            {
                seg[p + 8] = char(0);
                seg[p + 9] = char(1);
            }
            return; // 完成
        }
    }
}

// 把源文件的 EXIF 写入目标 JPEG
bool xuEmbedExif(const QString& targetPath, const QString& sourcePath, QString* error) // 嵌入
{
    if (sourcePath.isEmpty() || !QFileInfo::exists(sourcePath)) // 没有源文件
        return true; // 跳过
    const QString suffix = QFileInfo(targetPath).suffix().toLower(); // 目标格式
    if (suffix != QStringLiteral("jpg") && suffix != QStringLiteral("jpeg")) // 只有 JPEG 支持
        return true; // 跳过
    QFile source(sourcePath); // 源文件
    if (!source.open(QIODevice::ReadOnly)) // 打不开
        return true; // 跳过
    const QByteArray sourceData = source.readAll(); // 读取源数据
    source.close(); // 关闭
    QByteArray segment = xuExtractExifSegment(sourceData); // 取 EXIF
    if (segment.isEmpty()) // 没有 EXIF
        return true; // 跳过
    xuNormalizeExifOrientation(segment); // 方向归一
    QFile target(targetPath); // 目标文件
    if (!target.open(QIODevice::ReadWrite)) // 打开
    {
        if (error) *error = target.errorString(); // 错误
        return false; // 失败
    }
    const QByteArray data = target.readAll(); // 读取已写入的 JPEG
    if (data.size() < 2 || quint8(data[0]) != 0xFF || quint8(data[1]) != 0xD8) // 非 JPEG
    {
        target.close(); // 关闭
        return true; // 跳过
    }
    QByteArray merged; // 合并结果
    merged.reserve(data.size() + segment.size()); // 预留
    merged.append(data.left(2)); // SOI
    merged.append(segment); // EXIF
    merged.append(data.mid(2)); // 其余段
    target.resize(0); // 清空
    target.seek(0); // 回到开头
    const bool ok = target.write(merged) == merged.size(); // 写入
    if (!ok && error) *error = target.errorString(); // 错误
    target.close(); // 关闭
    return ok; // 返回
}

// 生成导出路径
QString xuBuildExportPath(const QString& directory, const QString& sourcePath,
                          const QString& pattern, const QString& filmName,
                          const QString& paperName, int index, const QString& extension)
{
    const QFileInfo info(sourcePath); // 源文件信息
    QString name = pattern.isEmpty() ? QStringLiteral("%name%_%film%") : pattern; // 模板
    name.replace(QStringLiteral("%name%"), info.completeBaseName()); // 原始文件名
    name.replace(QStringLiteral("%film%"), filmName.isEmpty() ? QStringLiteral("digital") : filmName); // 胶片
    name.replace(QStringLiteral("%paper%"), paperName.isEmpty() ? QStringLiteral("paper") : paperName); // 相纸
    name.replace(QStringLiteral("%date%"), QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd"))); // 日期
    name.replace(QStringLiteral("%index%"), QStringLiteral("%1").arg(index + 1, 3, 10, QLatin1Char('0'))); // 序号
    name.replace(QStringLiteral("%time%"), QDateTime::currentDateTime().toString(QStringLiteral("HHmmss"))); // 时间
    // 清理文件名中的非法字符
    static const QString illegal = QStringLiteral("\\/:*?\"<>|"); // 非法字符
    for (const QChar& ch : illegal) // 逐个替换
        name.replace(ch, QLatin1Char('_')); // 替换为下划线
    QDir dir(directory); // 目标目录
    dir.mkpath(directory); // 创建目录
    QString ext = extension; // 扩展名
    if (ext.startsWith(QLatin1Char('.'))) // 去掉前导点
        ext.remove(0, 1); // 删除
    return dir.filePath(name + QLatin1Char('.') + ext); // 返回完整路径
}

// 提取 RAW 嵌入预览
QImage xuExtractEmbeddedPreview(const QString& path, QString* error) // 嵌入预览
{
    QFile file(path); // 文件
    if (!file.open(QIODevice::ReadOnly)) // 打开
    {
        if (error) *error = file.errorString(); // 错误
        return QImage(); // 返回
    }
    const qint64 size = std::min<qint64>(file.size(), 256LL * 1024 * 1024); // 最多读 256MB
    const QByteArray data = file.read(size); // 读取数据
    file.close(); // 关闭
    QImage best; // 最佳预览
    int bestArea = 0; // 最大面积
    int position = 0; // 扫描位置
    while (position + 3 < data.size()) // 扫描 JPEG 标记
    {
        const int soi = data.indexOf(QByteArray("\xFF\xD8\xFF", 3), position); // 查找 SOI
        if (soi < 0) // 没有了
            break; // 结束
        const int eoi = data.indexOf(QByteArray("\xFF\xD9", 2), soi + 3); // 查找 EOI
        if (eoi < 0) // 没有结尾
            break; // 结束
        const QByteArray jpeg = data.mid(soi, eoi + 2 - soi); // 截取 JPEG
        QBuffer buffer; // 内存缓冲
        buffer.setData(jpeg); // 设置数据
        buffer.open(QIODevice::ReadOnly); // 打开
        QImageReader jpegReader(&buffer); // JPEG 读取器
        jpegReader.setAutoTransform(true); // 应用 EXIF 方向
        QImage candidate = jpegReader.read(); // 解码
        buffer.close(); // 关闭
        if (!candidate.isNull()) // 解码成功
        {
            const int area = candidate.width() * candidate.height(); // 面积
            if (area > bestArea) // 更大
            {
                bestArea = area; // 记录
                best = candidate; // 保存
            }
        }
        position = eoi + 2; // 继续扫描
    }
    if (best.isNull() && error) // 没找到
        *error = QStringLiteral("RAW 文件中未找到可用的 JPEG 预览"); // 错误
    return best; // 返回
}

// 缩略图
QImage xuMakeThumbnail(const QImage& source, int size) // 缩略图
{
    if (source.isNull() || size <= 0) // 参数非法
        return QImage(); // 返回空
    return XuImageOps::fitPreview(source, size); // 复用预览缩放
}