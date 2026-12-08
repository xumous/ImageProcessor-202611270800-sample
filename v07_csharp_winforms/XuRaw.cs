// =============================================================================
// XuRaw.cs —— RAW 兜底：扫描文件里的内嵌最大 JPEG 预览
// 作者：徐某
// 为什么这样做：.NET 没有内置 RAW 解码器，而多数相机在 RAW 里塞了一张全尺寸
// JPEG 预览。徐某用最朴素的办法：找 SOI(FFD8) 和 EOI(FFD9)，取最大的一段，
// 交给 GDI+ 解码。能出图，且没有第三方依赖，符合“零依赖单文件”的要求。
// =============================================================================
using System;                                   // 基础
using System.IO;                                // 文件流
using System.Linq;                              // 简单统计

namespace XuVision                            // 命名空间
{
    /// <summary>RAW 内嵌预览提取器。</summary>
    public static class XuRaw                     // 静态工具
    {
        /// <summary>
        /// 尝试从任意文件里提取最大的 JPEG 预览；找不到返回 null。
        /// 这是兜底逻辑，不保证所有相机格式，但覆盖绝大多数 ARW/NEF/CR2/DNG/RAF/ORF/RW2/PEF。
        /// </summary>
        public static XuBitmap TryExtractEmbeddedPreview(string path)
        {
            try
            {
                byte[] bytes = File.ReadAllBytes(path);          // 整文件读入内存（RAW 通常几十 MB，可接受）
                int bestStart = -1;                              // 最佳 JPEG 起点
                int bestLength = 0;                              // 最佳 JPEG 长度
                int i = 0;                                       // 扫描游标
                while (i < bytes.Length - 1)                     // 留一位给 i+1
                {
                    // JPEG 以 0xFFD8 开头。
                    if (bytes[i] == 0xFF && bytes[i + 1] == 0xD8) // 找到 SOI
                    {
                        int start = i;                           // 记录起点
                        int j = i + 2;                           // 从 SOI 之后找 EOI
                        while (j < bytes.Length - 1)             // 找结束标记
                        {
                            if (bytes[j] == 0xFF && bytes[j + 1] == 0xD9) // 找到 EOI
                            {
                                int len = j + 2 - start;         // 整段长度
                                if (len > bestLength)            // 更大
                                {
                                    bestStart = start;           // 更新起点
                                    bestLength = len;            // 更新长度
                                }
                                break;                            // 结束本段
                            }
                            j++;                                  // 继续
                        }
                        i = Math.Max(i + 2, j);                   // 跳过本段
                    }
                    else
                    {
                        i++;                                      // 继续扫描
                    }
                }
                if (bestStart < 0 || bestLength < 1024) return null; // 太小可能是缩略图，放弃
                byte[] jpeg = new byte[bestLength];                  // 复制出来
                Array.Copy(bytes, bestStart, jpeg, 0, bestLength);   // 复制
                using MemoryStream ms = new MemoryStream(jpeg);      // 内存流
                using System.Drawing.Bitmap bmp = new System.Drawing.Bitmap(ms); // GDI+ 解码
                return XuBitmap.FromBitmap(bmp);                     // 转数组容器
            }
            catch
            {
                return null;                                         // 任何异常都视为失败
            }
        }
    }
}
