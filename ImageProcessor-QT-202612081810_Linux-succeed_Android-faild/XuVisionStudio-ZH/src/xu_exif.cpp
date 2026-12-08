#include "xu_cn_keywords.h"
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
QString 拍摄信息::summary() 常量 // 摘要
{
    QStringList parts; // 片段
    如果(!make.isEmpty() || !model.isEmpty()) // 相机
    parts << (make + QLatin1Char(' ') + model).trimmed(); // 拼接
    如果(!lens.isEmpty()) // 镜头
    parts << lens; // 加入
    如果(!曝光.isEmpty()) // 快门
    parts << 曝光; // 加入
    如果(!aperture.isEmpty()) // 光圈
    parts << aperture; // 加入
    如果(!iso.isEmpty()) // ISO
    parts << (QStringLiteral("ISO ") + iso); // 加入
    如果(!focal.isEmpty()) // 焦距
    parts << focal; // 加入
    如果(!dateTime.isEmpty()) // 时间
    parts << dateTime; // 加入
    返回
    parts.join(QStringLiteral(" · ")); // 用点连接
}

// 读取 EXIF
拍摄信息 读取拍摄信息(常量 QString& path) // 读取
{
    拍摄信息 info; // 结果
    QFile file(path); // 文件
    如果(!file.open(QIODevice::ReadOnly)) // 打开
    返回 info; // 失败返回
    常量 QByteArray data = file.read(std::min<qint64>(file.size(), 64LL * 1024 * 1024)); // 最多 64MB
    file.close(); // 关闭
    如果(data.size() < 4 || uchar(data[0]) != 0xFF || uchar(data[1]) != 0xD8) // 不是 JPEG
    返回 info; // 返回
    // 找到 APP1 Exif 段
    整数 offset = 2; // 从 SOI 后开始
    整数 tiffStart = -1; // TIFF 头位置
    当(offset + 4 < data.size()) // 遍历段
    {
        如果(uchar(data[offset]) != 0xFF) // 段标记
        中断; // 结束
        常量 整数 marker = uchar(data[offset + 1]); // 标记
        如果(marker == 0xD8 || marker == 0xD9) // 无长度段
        {
            offset += 2; // 前进
            继续; // 继续
        }
        如果(marker == 0xDA) // 图像数据开始
        中断; // 结束
        常量 整数 length = (uchar(data[offset + 2]) << 8) | uchar(data[offset + 3]); // 段长度
        如果(length < 2 || offset + 2 + length > data.size()) // 非法
        中断; // 结束
        如果(marker == 0xE1 && length > 8) // APP1
        {
            常量 QByteArray header = data.mid(offset + 4, 6); // 头
            如果(header == QByteArray("Exif\0\0", 6)) // 是 Exif
            {
                tiffStart = offset + 10; // TIFF 头位置
                中断; // 找到
            }
        }
        offset += 2 + length; // 下一段
    }
    如果(tiffStart < 0 || tiffStart + 8 > data.size()) // 没找到
    返回 info; // 返回空
    // 判断字节序
    常量 布尔 little = data[tiffStart] == 'I'; // II 为小端
    自动 readU16 = [&](整数 pos) -> quint16
    {
        // 读 16 位
        常量 uchar a = uchar(data[pos]); // 字节 a
        常量 uchar b = uchar(data[pos + 1]); // 字节 b
        返回 little
        ?
        quint16(a | (b << 8))
        :
        quint16((a << 8) | b); // 按字节序
    };
    自动 readU32 = [&](整数 pos) -> quint32
    {
        // 读 32 位
        常量 quint32 a = uchar(data[pos]); // 字节 0
        常量 quint32 b = uchar(data[pos + 1]); // 字节 1
        常量 quint32 c = uchar(data[pos + 2]); // 字节 2
        常量 quint32 d = uchar(data[pos + 3]); // 字节 3
        返回 little
        ?
        (a | (b << 8) | (c << 16) | (d << 24))
        :
        ((a << 24) | (b << 16) | (c << 8) | d); // 按字节序组合
    };
    如果(readU16(tiffStart + 2) != 42) // 魔数
    返回 info; // 不是 TIFF
    常量 quint32 ifd0 = readU32(tiffStart + 4); // IFD0 偏移
    // 读取一个 IFD 里的条目
    结构体 Entry
    {
        quint16 tag;
        quint16 type;
        quint32 count;
        quint32 value;
        整数 valuePos;
        整数 entryPos;
    };
    自动 readIfd = [&](quint32 ifdOffset, std::vector<Entry>& entries)
    {
        // 读取 IFD
        常量 整数 base = tiffStart + 整数(ifdOffset); // 绝对位置
        如果(base < 0 || base + 2 > data.size()) // 越界
        返回; // 返回
        常量 quint16 count = readU16(base); // 条目数
        对于(整数 i = 0;
        i < count;
        ++i
        ) // 遍历条目
        {
            常量 整数 pos = base + 2 + i * 12; // 条目录位置
            如果(pos + 12 > data.size()) // 越界
            中断; // 结束
            Entry e; // 条目
            e.tag = readU16(pos); // 标签
            e.type = readU16(pos + 2); // 类型
            e.count = readU32(pos + 4); // 数量
            e.value = readU32(pos + 8); // 值/偏移
            e.valuePos = 整数(e.value); // 值偏移（相对 TIFF 头）
            e.entryPos = pos; // 条目录位置（用于内联值）
            entries.push_back(e); // 加入
        }
    };
    std::vector < Entry > entries; // IFD0 条目
    readIfd(ifd0, entries); // 读取
    自动 stringValue = [&](常量 Entry& e) -> QString
    {
        // 读 ASCII
        如果(e.count == 0) // 空字符串
        返回 QString(); // 返回空
        整数 pos = 0; // 数据位置
        如果(e.count <= 4) // 内联在条目里
        pos = e.entryPos + 8; // 条目值字段
        否则 // 使用偏移
            pos = tiffStart + e.valuePos; // 偏移位置
        如果(pos < 0 || pos + 整数(e.count) > data.size()) // 越界
        返回 QString(); // 返回空
        返回 QString::fromUtf8(data.mid(pos, 整数(e.count)).constData())
        .
        trimmed(); // 转换
    };
    自动 rationalValue = [&](常量 Entry& e, 布尔& ok) -> 双精度
    {
        // 读有理数
        ok = 假; // 默认失败
        常量 整数 pos = (e.count == 1) ? (tiffStart + 整数(e.value)) : (tiffStart + e.valuePos); // 位置
        如果(pos < 0 || pos + 8 > data.size()) // 越界
        返回
        0.0; // 返回
        常量 quint32 num = readU32(pos); // 分子
        常量 quint32 den = readU32(pos + 4); // 分母
        如果(den == 0) // 分母为 0
        返回
        0.0; // 返回
        ok = 真; // 成功
        返回 双精度(num)
        /
        双精度(den); // 计算
    };
    quint32 exifIfd = 0; // Exif 子 IFD
    对于(常量 Entry & e: entries) // 遍历 IFD0
    {
        切换(e.tag) // 按标签
        {
            情况
            0x010F
            :
            info.make = stringValue(e);
            中断; // 厂商
            情况
            0x0110
            :
            info.model = stringValue(e);
            中断; // 型号
            情况
            0x0112
            :
            info.orientation = 整数(e.value);
            中断; // 方向
            情况
            0x0131
            :
            info.software = stringValue(e);
            中断; // 软件
            情况
            0x0132
            :
            info.dateTime = stringValue(e);
            中断; // 时间
            情况
            0x8769
            :
            exifIfd = e.value;
            中断; // Exif 子 IFD
        默认:
            中断; // 其它忽略
        }
    }
    如果(exifIfd != 0) // 读取 Exif 子 IFD
    {
        std::vector < Entry > exifEntries; // 子条目
        readIfd(exifIfd, exifEntries); // 读取
        对于(常量 Entry & e: exifEntries) // 遍历
        {
            布尔 ok = 假; // 有理数状态
            切换(e.tag) // 标签
            {
                情况
                0x829A
                : // 快门
                {
                    常量 双精度 v = rationalValue(e, ok); // 读取
                    如果(ok)
                    info.曝光 = (v >= 1.0)
                                  ? QStringLiteral("%1 s").arg(v, 0, 'g', 3)
                                  : QStringLiteral("1/%1 s").arg(std::lround(1.0 / std::max(1e-6, v))); // 格式化
                    中断; // 结束
                }
                情况
                0x829D
                : // 光圈
                {
                    常量 双精度 v = rationalValue(e, ok); // 读取
                    如果(ok)
                    info.aperture = QStringLiteral("f/%1").arg(v, 0, 'f', 1); // 格式化
                    中断; // 结束
                }
                情况
                0x8827
                : // ISO
                info.iso = QString::number(e.value); // 直接数值
                中断; // 结束
                情况
                0x920A
                : // 焦距
                {
                    常量 双精度 v = rationalValue(e, ok); // 读取
                    如果(ok)
                    info.focal = QStringLiteral("%1 mm").arg(v, 0, 'f', 0); // 格式化
                    中断; // 结束
                }
                情况
                0x9003
                : // 拍摄时间
                info.dateTime = stringValue(e); // 字符串
                中断; // 结束
                情况
                0xA434
                : // 镜头
                info.lens = stringValue(e); // 字符串
                中断; // 结束
            默认:
                中断; // 其它忽略
            }
        }
    }
    返回 info; // 返回结果
}