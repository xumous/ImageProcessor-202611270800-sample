// -----------------------------------------------------------------------------
// xu_exif.cpp —— JPEG EXIF 解析实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_exif.h"                                                            // 自身接口

#include <QFile>                                                                // 文件
#include <QFileInfo>                                                            // 文件信息
#include <QByteArray>                                                           // 字节数组
#include <cmath>                                                                // 数学
#include <vector>                                                               // 动态数组

// 生成摘要
QString XuExifInfo::summary() const // 摘要
{
    QStringList parts; // 片段
    if (!make.isEmpty() || !model.isEmpty()) // 相机
        parts << (make + QLatin1Char(' ') + model).trimmed(); // 拼接
    if (!lens.isEmpty()) // 镜头
        parts << lens; // 加入
    if (!exposure.isEmpty()) // 快门
        parts << exposure; // 加入
    if (!aperture.isEmpty()) // 光圈
        parts << aperture; // 加入
    if (!iso.isEmpty()) // ISO
        parts << (QStringLiteral("ISO ") + iso); // 加入
    if (!focal.isEmpty()) // 焦距
        parts << focal; // 加入
    if (!dateTime.isEmpty()) // 时间
        parts << dateTime; // 加入
    return parts.join(QStringLiteral(" · ")); // 用点连接
}

// 读取 EXIF
XuExifInfo xuReadExif(const QString& path) // 读取
{
    XuExifInfo info; // 结果
    QFile file(path); // 文件
    if (!file.open(QIODevice::ReadOnly)) // 打开
        return info; // 失败返回
    const QByteArray data = file.read(std::min<qint64>(file.size(), 64LL * 1024 * 1024)); // 最多 64MB
    file.close(); // 关闭
    if (data.size() < 4 || uchar(data[0]) != 0xFF || uchar(data[1]) != 0xD8) // 不是 JPEG
        return info; // 返回
    // 找到 APP1 Exif 段
    int offset = 2; // 从 SOI 后开始
    int tiffStart = -1; // TIFF 头位置
    while (offset + 4 < data.size()) // 遍历段
    {
        if (uchar(data[offset]) != 0xFF) // 段标记
            break; // 结束
        const int marker = uchar(data[offset + 1]); // 标记
        if (marker == 0xD8 || marker == 0xD9) // 无长度段
        {
            offset += 2; // 前进
            continue; // 继续
        }
        if (marker == 0xDA) // 图像数据开始
            break; // 结束
        const int length = (uchar(data[offset + 2]) << 8) | uchar(data[offset + 3]); // 段长度
        if (length < 2 || offset + 2 + length > data.size()) // 非法
            break; // 结束
        if (marker == 0xE1 && length > 8) // APP1
        {
            const QByteArray header = data.mid(offset + 4, 6); // 头
            if (header == QByteArray("Exif\0\0", 6)) // 是 Exif
            {
                tiffStart = offset + 10; // TIFF 头位置
                break; // 找到
            }
        }
        offset += 2 + length; // 下一段
    }
    if (tiffStart < 0 || tiffStart + 8 > data.size()) // 没找到
        return info; // 返回空
    // 判断字节序
    const bool little = data[tiffStart] == 'I'; // II 为小端
    auto readU16 = [&](int pos) -> quint16
    {
        // 读 16 位
        const uchar a = uchar(data[pos]); // 字节 a
        const uchar b = uchar(data[pos + 1]); // 字节 b
        return little ? quint16(a | (b << 8)) : quint16((a << 8) | b); // 按字节序
    };
    auto readU32 = [&](int pos) -> quint32
    {
        // 读 32 位
        const quint32 a = uchar(data[pos]); // 字节 0
        const quint32 b = uchar(data[pos + 1]); // 字节 1
        const quint32 c = uchar(data[pos + 2]); // 字节 2
        const quint32 d = uchar(data[pos + 3]); // 字节 3
        return little
                   ? (a | (b << 8) | (c << 16) | (d << 24))
                   : ((a << 24) | (b << 16) | (c << 8) | d); // 按字节序组合
    };
    if (readU16(tiffStart + 2) != 42) // 魔数
        return info; // 不是 TIFF
    const quint32 ifd0 = readU32(tiffStart + 4); // IFD0 偏移
    // 读取一个 IFD 里的条目
    struct Entry
    {
        quint16 tag;
        quint16 type;
        quint32 count;
        quint32 value;
        int valuePos;
        int entryPos;
    };
    auto readIfd = [&](quint32 ifdOffset, std::vector<Entry>& entries)
    {
        // 读取 IFD
        const int base = tiffStart + int(ifdOffset); // 绝对位置
        if (base < 0 || base + 2 > data.size()) // 越界
            return; // 返回
        const quint16 count = readU16(base); // 条目数
        for (int i = 0; i < count; ++i) // 遍历条目
        {
            const int pos = base + 2 + i * 12; // 条目录位置
            if (pos + 12 > data.size()) // 越界
                break; // 结束
            Entry e; // 条目
            e.tag = readU16(pos); // 标签
            e.type = readU16(pos + 2); // 类型
            e.count = readU32(pos + 4); // 数量
            e.value = readU32(pos + 8); // 值/偏移
            e.valuePos = int(e.value); // 值偏移（相对 TIFF 头）
            e.entryPos = pos; // 条目录位置（用于内联值）
            entries.push_back(e); // 加入
        }
    };
    std::vector<Entry> entries; // IFD0 条目
    readIfd(ifd0, entries); // 读取
    auto stringValue = [&](const Entry& e) -> QString
    {
        // 读 ASCII
        if (e.count == 0) // 空字符串
            return QString(); // 返回空
        int pos = 0; // 数据位置
        if (e.count <= 4) // 内联在条目里
            pos = e.entryPos + 8; // 条目值字段
        else // 使用偏移
            pos = tiffStart + e.valuePos; // 偏移位置
        if (pos < 0 || pos + int(e.count) > data.size()) // 越界
            return QString(); // 返回空
        return QString::fromUtf8(data.mid(pos, int(e.count)).constData()).trimmed(); // 转换
    };
    auto rationalValue = [&](const Entry& e, bool& ok) -> double
    {
        // 读有理数
        ok = false; // 默认失败
        const int pos = (e.count == 1) ? (tiffStart + int(e.value)) : (tiffStart + e.valuePos); // 位置
        if (pos < 0 || pos + 8 > data.size()) // 越界
            return 0.0; // 返回
        const quint32 num = readU32(pos); // 分子
        const quint32 den = readU32(pos + 4); // 分母
        if (den == 0) // 分母为 0
            return 0.0; // 返回
        ok = true; // 成功
        return double(num) / double(den); // 计算
    };
    quint32 exifIfd = 0; // Exif 子 IFD
    for (const Entry& e : entries) // 遍历 IFD0
    {
        switch (e.tag) // 按标签
        {
        case 0x010F: info.make = stringValue(e);
            break; // 厂商
        case 0x0110: info.model = stringValue(e);
            break; // 型号
        case 0x0112: info.orientation = int(e.value);
            break; // 方向
        case 0x0131: info.software = stringValue(e);
            break; // 软件
        case 0x0132: info.dateTime = stringValue(e);
            break; // 时间
        case 0x8769: exifIfd = e.value;
            break; // Exif 子 IFD
        default: break; // 其它忽略
        }
    }
    if (exifIfd != 0) // 读取 Exif 子 IFD
    {
        std::vector<Entry> exifEntries; // 子条目
        readIfd(exifIfd, exifEntries); // 读取
        for (const Entry& e : exifEntries) // 遍历
        {
            bool ok = false; // 有理数状态
            switch (e.tag) // 标签
            {
            case 0x829A: // 快门
                {
                    const double v = rationalValue(e, ok); // 读取
                    if (ok)
                        info.exposure = (v >= 1.0)
                                            ? QStringLiteral("%1 s").arg(v, 0, 'g', 3)
                                            : QStringLiteral("1/%1 s").arg(std::lround(1.0 / std::max(1e-6, v))); // 格式化
                    break; // 结束
                }
            case 0x829D: // 光圈
                {
                    const double v = rationalValue(e, ok); // 读取
                    if (ok) info.aperture = QStringLiteral("f/%1").arg(v, 0, 'f', 1); // 格式化
                    break; // 结束
                }
            case 0x8827: // ISO
                info.iso = QString::number(e.value); // 直接数值
                break; // 结束
            case 0x920A: // 焦距
                {
                    const double v = rationalValue(e, ok); // 读取
                    if (ok) info.focal = QStringLiteral("%1 mm").arg(v, 0, 'f', 0); // 格式化
                    break; // 结束
                }
            case 0x9003: // 拍摄时间
                info.dateTime = stringValue(e); // 字符串
                break; // 结束
            case 0xA434: // 镜头
                info.lens = stringValue(e); // 字符串
                break; // 结束
            default: break; // 其它忽略
            }
        }
    }
    return info; // 返回结果
}