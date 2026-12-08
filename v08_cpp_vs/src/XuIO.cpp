// -----------------------------------------------------------------------------
// XuIO.cpp —— 图像读写实现
// 作者：徐某
// 徐某在调试器里看过 GDI+ 的编码器列表，CLSID 一长串，像旧电话簿。
// 他把它们按 MIME 排好，然后对每一张导出的照片说：去吧，别丢像素。
// -----------------------------------------------------------------------------
#include "XuIO.h"                                                             // 自身声明

#include <objidl.h>                                                            // IStream
#include <objbase.h>                                                           // CreateStreamOnHGlobal
#include <cstring>                                                             // memcpy
#include <algorithm>                                                           // 算法

namespace xu
{
    // 进入命名空间

    // 打开过滤器。
    std::wstring openFileFilter() // 过滤器
    {
        return
            L"所有支持的图像 (*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff;*.ico;*.dng;*.arw;*.nef;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef)\0"
            L"*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff;*.ico;*.dng;*.arw;*.nef;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef\0"
            L"常用图片 (*.jpg;*.jpeg;*.png;*.bmp;*.gif)\0*.jpg;*.jpeg;*.png;*.bmp;*.gif\0"
            L"RAW 相机文件 (*.dng;*.arw;*.nef;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef)\0*.dng;*.arw;*.nef;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef\0"
            L"所有文件 (*.*)\0*.*\0\0"; // 双 \0 结束
    }

    // 保存过滤器。
    std::wstring saveFileFilter() // 过滤器
    {
        return
            L"JPEG 图片 (*.jpg)\0*.jpg\0PNG 图片 (*.png)\0*.png\0BMP 图片 (*.bmp)\0*.bmp\0TIFF 图片 (*.tif)\0*.tif\0所有文件 (*.*)\0*.*\0\0";
    }

    // RAW 扩展名。
    bool isRawExtension(const std::wstring& path) // 是否 RAW
    {
        const std::wstring ext = extensionOf(path); // 扩展名
        static const wchar_t* raws[] = {
            L"dng", L"arw", L"nef", L"cr2", L"cr3", L"raf", L"orf",
            L"rw2", L"pef", L"srw", L"raw", L"3fr", L"erf", L"mef",
            L"mos", L"mrw", L"x3f"
        }; // 列表
        for (const wchar_t* raw : raws) // 遍历
            if (ext == raw) return true; // 匹配
        return false; // 否
    }

    // 内部：按 MIME 找编码器。
    static bool findEncoder(const wchar_t* mime, CLSID& clsid) // 查编码器
    {
        UINT count = 0, size = 0; // 数量/大小
        if (Gdiplus::GetImageEncodersSize(&count, &size) != Gdiplus::Ok || size == 0) // 查询
            return false; // 失败
        std::vector<uint8_t> buffer(size); // 缓冲
        Gdiplus::ImageCodecInfo* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buffer.data()); // 编码器
        if (Gdiplus::GetImageEncoders(count, size, codecs) != Gdiplus::Ok) // 取列表
            return false; // 失败
        for (UINT i = 0; i < count; ++i) // 遍历
        {
            if (wcscmp(codecs[i].MimeType, mime) == 0) // MIME 匹配
            {
                clsid = codecs[i].Clsid; // 记录
                return true; // 成功
            }
        }
        return false; // 未找到
    }

    // 内部：GDI+ 位图转本项目位图。
    static Bitmap fromGdiBitmap(Gdiplus::Bitmap& bmp) // 转换
    {
        Bitmap out(int(bmp.GetWidth()), int(bmp.GetHeight())); // 输出
        if (out.empty()) // 无效
            return out; // 返回
        Gdiplus::Rect rect(0, 0, out.width, out.height); // 区域
        Gdiplus::BitmapData data; // 数据
        if (bmp.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok) // 锁定
            return Bitmap(); // 失败
        const uint8_t* base = reinterpret_cast<const uint8_t*>(data.Scan0); // 基址
        const int stride = data.Stride; // 步长
        for (int y = 0; y < out.height; ++y) // 每行
        {
            const uint8_t* src = stride >= 0
                                     ? base + size_t(y) * stride
                                     : base + size_t(out.height - 1 - y) * size_t(-stride); // 行
            std::memcpy(out.line(y), src, size_t(out.width) * 4); // 复制
        }
        bmp.UnlockBits(&data); // 解锁
        return out; // 返回
    }

    // 内部：按 EXIF 方向摆正。
    static Bitmap applyOrientation(Bitmap image, int orientation) // 方向
    {
        switch (orientation) // 分派
        {
        case 2: return ops::flip(image, true, false); // 水平镜像
        case 3: return ops::rotateQuarter(image, 2); // 180
        case 4: return ops::flip(image, false, true); // 垂直镜像
        case 5: return ops::flip(ops::rotateQuarter(image, 1), true, false); // 转置
        case 6: return ops::rotateQuarter(image, 1); // 顺时针 90
        case 7: return ops::flip(ops::rotateQuarter(image, 1), false, true); // 反转置
        case 8: return ops::rotateQuarter(image, 3); // 逆时针 90
        default: return image; // 不变
        }
    }

    // 读取图像。
    Bitmap loadImage(const std::wstring& path, std::wstring* error) // 读取
    {
        if (path.empty()) // 空路径
        {
            if (error) *error = L"文件路径为空"; // 错误
            return Bitmap(); // 空
        }
        if (!fileExists(path)) // 不存在
        {
            if (error) *error = L"文件不存在：" + path; // 错误
            return Bitmap(); // 空
        }
        Bitmap image; // 结果
        if (isRawExtension(path)) // RAW
            image = extractEmbeddedPreview(path, error); // 内嵌预览
        if (image.empty()) // 普通读取
        {
            Gdiplus::Bitmap* bmp = Gdiplus::Bitmap::FromFile(path.c_str()); // GDI+ 读取
            if (bmp && bmp->GetLastStatus() == Gdiplus::Ok) // 成功
            {
                image = fromGdiBitmap(*bmp); // 转换
                UINT size = bmp->GetPropertyItemSize(0x0112); // EXIF 方向大小
                if (size > 0) // 有方向
                {
                    std::vector<uint8_t> buffer(size); // 缓冲
                    Gdiplus::PropertyItem* item = reinterpret_cast<Gdiplus::PropertyItem*>(buffer.data()); // 项
                    if (bmp->GetPropertyItem(0x0112, size, item) == Gdiplus::Ok && item->value && item->length >= 2)
                    // 读取
                    {
                        const int orientation = *reinterpret_cast<const uint16_t*>(item->value); // 方向
                        image = applyOrientation(image, orientation); // 摆正
                    }
                }
            }
            delete bmp; // 释放
        }
        if (image.empty()) // 仍失败
        {
            if (error && error->empty()) *error = L"无法识别的图像格式"; // 错误
            return Bitmap(); // 空
        }
        return image; // 返回
    }

    // 保存图像。
    bool saveImage(const Bitmap& image, const std::wstring& path, int quality,
                   std::wstring* error, bool sixteenBit, bool keepMetadata) // 保存
    {
        if (image.empty()) // 空图
        {
            if (error) *error = L"图像为空，无法保存"; // 错误
            return false; // 失败
        }
        const size_t slash = path.find_last_of(L"\\/"); // 目录位置
        if (slash != std::wstring::npos) ensureDir(path.substr(0, slash)); // 创建目录
        const std::wstring ext = extensionOf(path); // 扩展名
        if (ext == L"tif" || ext == L"tiff") // TIFF
            return writeTiff(image, path, sixteenBit ? 16 : 8, error); // 手写
        CLSID clsid; // 编码器
        const wchar_t* mime = ext == L"png" ? L"image/png" : (ext == L"bmp" ? L"image/bmp" : L"image/jpeg"); // MIME
        if (!findEncoder(mime, clsid)) // 找编码器
        {
            if (error) *error = L"找不到图像编码器"; // 错误
            return false; // 失败
        }
        Gdiplus::EncoderParameters params; // 编码参数
        params.Count = 1; // 一个参数
        LONG qualityValue = clampi(quality, 1, 100); // 质量
        if (mime == std::wstring(L"image/jpeg")) // JPEG 质量
        {
            params.Parameter[0].Guid = Gdiplus::EncoderQuality; // 质量 GUID
            params.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong; // 长整型
            params.Parameter[0].NumberOfValues = 1; // 一个值
            params.Parameter[0].Value = &qualityValue; // 指向质量
        }
        else // 非 JPEG
        {
            params.Count = 0; // 不传参数
        }
        Gdiplus::Status status = Gdiplus::GenericError; // 保存状态
        const bool use24 = (mime == std::wstring(L"image/jpeg")) || (mime == std::wstring(L"image/bmp"));
        // JPEG/BMP 用 24 位
        if (use24) // 24 位路径
        {
            Gdiplus::Bitmap bmp(image.width, image.height, PixelFormat24bppRGB); // 24 位位图
            Gdiplus::Rect rc(0, 0, image.width, image.height); // 区域
            Gdiplus::BitmapData data; // 数据
            if (bmp.LockBits(&rc, Gdiplus::ImageLockModeWrite, PixelFormat24bppRGB, &data) != Gdiplus::Ok) // 锁定
            {
                if (error) *error = L"无法锁定 24 位输出缓冲"; // 错误
                return false; // 失败
            }
            for (int y = 0; y < image.height; ++y) // 每行
            {
                uint8_t* dst = reinterpret_cast<uint8_t*>(data.Scan0) + size_t(y) * data.Stride; // 行
                const uint32_t* src = image.line(y); // 源行
                for (int x = 0; x < image.width; ++x) // 每列
                {
                    dst[size_t(x) * 3 + 0] = uint8_t(pixB(src[x])); // 蓝
                    dst[size_t(x) * 3 + 1] = uint8_t(pixG(src[x])); // 绿
                    dst[size_t(x) * 3 + 2] = uint8_t(pixR(src[x])); // 红
                }
            }
            bmp.UnlockBits(&data); // 解锁
            status = bmp.Save(path.c_str(), &clsid, params.Count ? &params : nullptr); // 保存
        }
        else // 32 位路径
        {
            Gdiplus::Bitmap bmp(image.width, image.height, image.width * 4, PixelFormat32bppARGB,
                                reinterpret_cast<BYTE*>(const_cast<uint32_t*>(image.px.data()))); // 借用像素
            status = bmp.Save(path.c_str(), &clsid, params.Count ? &params : nullptr); // 保存
        }
        (void)keepMetadata; // 元数据由 embedExif 单独处理
        if (status != Gdiplus::Ok) // 失败
        {
            if (error) *error = L"GDI+ 保存失败（错误码 " + std::to_wstring(int(status)) + L"）"; // 错误
            return false; // 失败
        }
        return true; // 成功
    }

    // 内部：写小端 16 位。
    static void putU16(std::vector<uint8_t>& out, uint16_t v)
    {
        out.push_back(uint8_t(v & 0xFF)); // 低字节
        out.push_back(uint8_t((v >> 8) & 0xFF)); // 高字节
    }

    // 内部：写小端 32 位。
    static void putU32(std::vector<uint8_t>& out, uint32_t v)
    {
        out.push_back(uint8_t(v & 0xFF)); // 字节 0
        out.push_back(uint8_t((v >> 8) & 0xFF)); // 字节 1
        out.push_back(uint8_t((v >> 16) & 0xFF)); // 字节 2
        out.push_back(uint8_t((v >> 24) & 0xFF)); // 字节 3
    }

    // 手写无压缩 RGB TIFF（小端，8/16 位）。
    bool writeTiff(const Bitmap& image, const std::wstring& path, int bits, std::wstring* error) // TIFF
    {
        if (image.empty()) // 空图
        {
            if (error) *error = L"图像尺寸非法"; // 错误
            return false; // 失败
        }
        const int w = image.width; // 宽
        const int h = image.height; // 高
        const int sampleBits = bits == 16 ? 16 : 8; // 位深
        const int bytesPerSample = sampleBits / 8; // 每样本字节
        std::vector<uint8_t> out; // 输出
        out.reserve(size_t(w) * h * 3 * bytesPerSample + 256); // 预留
        out.push_back('I');
        out.push_back('I'); // 小端
        putU16(out, 42); // 魔数
        putU32(out, 8); // 第一个 IFD
        const int entryCount = 10; // 条目数
        putU16(out, uint16_t(entryCount)); // 条目数
        const uint32_t ifdEnd = 8 + 2 + entryCount * 12 + 4; // IFD 结束
        const uint32_t bitsOffset = ifdEnd; // 位深数据
        const uint32_t stripOffset = bitsOffset + 6; // 像素数据
        auto entry = [&](uint16_t tag, uint16_t type, uint32_t count, uint32_t value) // 条目
        {
            putU16(out, tag); // 标签
            putU16(out, type); // 类型
            putU32(out, count); // 数量
            putU32(out, value); // 值/偏移
        };
        entry(256, 4, 1, uint32_t(w)); // 宽
        entry(257, 4, 1, uint32_t(h)); // 高
        entry(258, 3, 3, bitsOffset); // 位深
        entry(259, 3, 1, 1); // 不压缩
        entry(262, 3, 1, 2); // RGB
        entry(273, 4, 1, stripOffset); // 数据偏移
        entry(277, 3, 1, 3); // 3 样本
        entry(278, 4, 1, uint32_t(h)); // 行数
        entry(279, 4, 1, uint32_t(w) * uint32_t(h) * 3 * uint32_t(bytesPerSample)); // 字节数
        entry(284, 3, 1, 1); // 平面
        putU32(out, 0); // 下一个 IFD 为空
        putU16(out, uint16_t(sampleBits)); // 位深 1
        putU16(out, uint16_t(sampleBits)); // 位深 2
        putU16(out, uint16_t(sampleBits)); // 位深 3
        std::vector<uint8_t> row(size_t(w) * 3 * size_t(bytesPerSample)); // 行缓冲
        for (int y = 0; y < h; ++y) // 每行
        {
            const uint32_t* src = image.line(y); // 源行
            for (int x = 0; x < w; ++x) // 每列
            {
                const int r = pixR(src[x]); // 红
                const int g = pixG(src[x]); // 绿
                const int b = pixB(src[x]); // 蓝
                if (sampleBits == 8) // 8 位
                {
                    row[size_t(x) * 3 + 0] = uint8_t(r); // 红
                    row[size_t(x) * 3 + 1] = uint8_t(g); // 绿
                    row[size_t(x) * 3 + 2] = uint8_t(b); // 蓝
                }
                else // 16 位
                {
                    const uint16_t vr = uint16_t(r * 257); // 扩展
                    const uint16_t vg = uint16_t(g * 257); // 扩展
                    const uint16_t vb = uint16_t(b * 257); // 扩展
                    std::memcpy(&row[size_t(x) * 6 + 0], &vr, 2); // 红
                    std::memcpy(&row[size_t(x) * 6 + 2], &vg, 2); // 绿
                    std::memcpy(&row[size_t(x) * 6 + 4], &vb, 2); // 蓝
                }
            }
            out.insert(out.end(), row.begin(), row.end()); // 写入
        }
        if (!writeFileBytes(path, out)) // 写文件
        {
            if (error) *error = L"无法写入 TIFF 文件"; // 错误
            return false; // 失败
        }
        return true; // 成功
    }

    // 内部：从 JPEG 数据提取 EXIF APP1 段。
    static std::vector<uint8_t> extractExifSegment(const std::vector<uint8_t>& jpeg) // 提取
    {
        if (jpeg.size() < 4 || jpeg[0] != 0xFF || jpeg[1] != 0xD8) // 非 JPEG
            return {}; // 空
        size_t pos = 2; // 偏移
        while (pos + 4 <= jpeg.size()) // 遍历
        {
            if (jpeg[pos] != 0xFF)
            {
                ++pos;
                continue;
            } // 对齐
            const int marker = jpeg[pos + 1]; // 标记
            if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7))
            {
                pos += 2;
                continue;
            } // 无长度
            if (marker == 0xDA || marker == 0xD9) break; // 扫描/结束
            const int len = (jpeg[pos + 2] << 8) | jpeg[pos + 3]; // 长度
            if (len < 2 || pos + 2 + len > jpeg.size()) break; // 非法
            if (marker == 0xE1 && len >= 8) // APP1
            {
                if (std::memcmp(&jpeg[pos + 4], "Exif\0\0", 6) == 0) // 是 EXIF
                    return std::vector<uint8_t>(jpeg.begin() + pos, jpeg.begin() + pos + 2 + len); // 返回
            }
            pos += 2 + size_t(len); // 跳过
        }
        return {}; // 未找到
    }

    // 内部：把 Orientation 改为 1。
    static void normalizeExifOrientation(std::vector<uint8_t>& seg) // 方向归一
    {
        const size_t tiff = 4 + 6; // TIFF 头偏移
        if (seg.size() < tiff + 8) return; // 太短
        const bool little = seg[tiff] == 'I' && seg[tiff + 1] == 'I'; // 小端
        if (!little && !(seg[tiff] == 'M' && seg[tiff + 1] == 'M')) return; // 非法
        auto read16 = [&](size_t p) -> int
        {
            return little ? (seg[p] | (seg[p + 1] << 8)) : ((seg[p] << 8) | seg[p + 1]);
        }; // 读 16
        auto read32 = [&](size_t p) -> uint32_t
        {
            return little
                       ? (seg[p] | (seg[p + 1] << 8) | (seg[p + 2] << 16) | (uint32_t(seg[p + 3]) << 24))
                       : ((seg[p] << 24) | (seg[p + 1] << 16) | (seg[p + 2] << 8) | seg[p + 3]);
        }; // 读 32
        const uint32_t ifd0 = read32(tiff + 4); // IFD0
        size_t p = tiff + ifd0; // 位置
        if (p + 2 > seg.size()) return; // 越界
        const int count = read16(p); // 条目数
        p += 2; // 第一条目
        for (int i = 0; i < count; ++i, p += 12) // 遍历
        {
            if (p + 12 > seg.size()) return; // 越界
            if (read16(p) == 0x0112) // Orientation
            {
                if (little)
                {
                    seg[p + 8] = 1;
                    seg[p + 9] = 0;
                } // 小端
                else
                {
                    seg[p + 8] = 0;
                    seg[p + 9] = 1;
                } // 大端
                return; // 完成
            }
        }
    }

    // 嵌入 EXIF。
    bool embedExif(const std::wstring& targetPath, const std::wstring& sourcePath, std::wstring* error) // EXIF
    {
        if (sourcePath.empty() || !fileExists(sourcePath)) return true; // 无源文件
        const std::wstring ext = extensionOf(targetPath); // 目标格式
        if (ext != L"jpg" && ext != L"jpeg") return true; // 只处理 JPEG
        std::vector<uint8_t> source; // 源数据
        if (!readFileBytes(sourcePath, source)) return true; // 读不到就跳过
        std::vector<uint8_t> segment = extractExifSegment(source); // EXIF
        if (segment.empty()) return true; // 没有就跳过
        normalizeExifOrientation(segment); // 归一方向
        std::vector<uint8_t> target; // 目标数据
        if (!readFileBytes(targetPath, target)) return true; // 读取目标
        if (target.size() < 2 || target[0] != 0xFF || target[1] != 0xD8) return true; // 非 JPEG
        std::vector<uint8_t> merged; // 合并结果
        merged.reserve(target.size() + segment.size()); // 预留
        merged.push_back(0xFF);
        merged.push_back(0xD8); // SOI
        merged.insert(merged.end(), segment.begin(), segment.end()); // EXIF
        merged.insert(merged.end(), target.begin() + 2, target.end()); // 其余
        if (!writeFileBytes(targetPath, merged)) // 写回
        {
            if (error) *error = L"写入 EXIF 失败"; // 错误
            return false; // 失败
        }
        return true; // 成功
    }

    // 导出路径。
    std::wstring buildExportPath(const std::wstring& directory, const std::wstring& sourcePath,
                                 const std::wstring& pattern, const std::wstring& filmName,
                                 const std::wstring& paperName, int index, const std::wstring& extension) // 路径
    {
        std::wstring name = pattern.empty() ? L"%name%_%film%" : pattern; // 模板
        auto replaceAll = [](std::wstring& text, const std::wstring& from, const std::wstring& to) // 替换
        {
            size_t pos = 0; // 位置
            while ((pos = text.find(from, pos)) != std::wstring::npos) // 找到
            {
                text.replace(pos, from.size(), to); // 替换
                pos += to.size(); // 前进
            }
        };
        replaceAll(name, L"%name%", baseNameOf(sourcePath)); // 原名
        replaceAll(name, L"%film%", filmName.empty() ? L"digital" : filmName); // 胶片
        replaceAll(name, L"%paper%", paperName.empty() ? L"paper" : paperName); // 相纸
        replaceAll(name, L"%date%", nowDateString()); // 日期
        replaceAll(name, L"%time%", nowTimeString()); // 时间
        replaceAll(name, L"%index%", formatWide(L"%03d", index + 1)); // 序号
        const std::wstring illegal = L"\\/:*?\"<>|"; // 非法字符
        for (wchar_t& ch : name) // 遍历
            if (illegal.find(ch) != std::wstring::npos) ch = L'_'; // 替换
        ensureDir(directory); // 创建目录
        std::wstring ext = extension; // 扩展名
        if (!ext.empty() && ext[0] == L'.') ext.erase(ext.begin()); // 去点
        return joinPath(directory, name + L"." + ext); // 完整路径
    }

    // 提取 RAW 内嵌预览。
    Bitmap extractEmbeddedPreview(const std::wstring& path, std::wstring* error) // 预览
    {
        std::vector<uint8_t> data; // 数据
        if (!readFileBytes(path, data)) // 读取失败
        {
            if (error) *error = L"无法读取 RAW 文件"; // 错误
            return Bitmap(); // 空
        }
        Bitmap best; // 最佳
        int bestArea = 0; // 最大面积
        size_t pos = 0; // 位置
        while (pos + 3 < data.size()) // 扫描
        {
            size_t soi = data.size(); // SOI 位置
            for (size_t i = pos; i + 2 < data.size(); ++i) // 查找
                if (data[i] == 0xFF && data[i + 1] == 0xD8 && data[i + 2] == 0xFF)
                {
                    soi = i;
                    break;
                } // 找到
            if (soi >= data.size()) break; // 没有了
            size_t eoi = data.size(); // EOI 位置
            for (size_t i = soi + 3; i + 1 < data.size(); ++i) // 查找
                if (data[i] == 0xFF && data[i + 1] == 0xD9)
                {
                    eoi = i;
                    break;
                } // 找到
            if (eoi >= data.size()) break; // 没有结尾
            const size_t length = eoi + 2 - soi; // JPEG 长度
            HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, length); // 全局内存
            if (!memory) break; // 失败
            void* target = GlobalLock(memory); // 锁定
            std::memcpy(target, &data[soi], length); // 复制
            GlobalUnlock(memory); // 解锁
            IStream* stream = nullptr; // 流
            if (SUCCEEDED(CreateStreamOnHGlobal(memory, TRUE, &stream))) // 创建流
            {
                Gdiplus::Bitmap* bmp = Gdiplus::Bitmap::FromStream(stream); // 解码
                if (bmp && bmp->GetLastStatus() == Gdiplus::Ok) // 成功
                {
                    Bitmap candidate = fromGdiBitmap(*bmp); // 转换
                    if (candidate.width * candidate.height > bestArea) // 更大
                    {
                        bestArea = candidate.width * candidate.height; // 记录
                        best = candidate; // 保存
                    }
                }
                delete bmp; // 释放
                stream->Release(); // 释放流
            }
            pos = eoi + 2; // 继续
        }
        if (best.empty() && error) *error = L"RAW 文件中未找到可用的 JPEG 预览"; // 未找到
        return best; // 返回
    }

    // 缩略图。
    Bitmap makeThumbnail(const Bitmap& source, int size) // 缩略图
    {
        if (source.empty() || size <= 0) return Bitmap(); // 参数无效
        return ops::fitPreview(source, size); // 复用预览缩放
    }
} // namespace xu                                                              // 命名空间结束