// =============================================================================
// raw.rs —— RAW 兜底：扫描文件里的内嵌最大 JPEG 预览
// 作者：徐某
// 为什么这样做：Rust 版不背 LibRaw 这口大箱子，而多数相机在 RAW 里塞了一张
// 全尺寸 JPEG 预览。徐某用最朴素的办法：找 SOI(FFD8) 和 EOI(FFD9)，取最大的一段。
// 能出图、零第三方依赖，完全符合“单文件 EXE”的要求。
// =============================================================================
use crate::xu_image::XuImage;
use std::fs;

/// 尝试从任意文件里提取最大的 JPEG 预览；找不到返回 None。
/// 覆盖绝大多数 ARW/NEF/CR2/DNG/RAF/ORF/RW2/PEF，仅作兜底，不保证 100%。
pub fn try_extract_embedded_preview(path: &str) -> Option<XuImage> {
    let bytes = fs::read(path).ok()?;               // 整文件读入内存；RAW 几十 MB，可接受
    let mut best_start: i64 = -1;                   // 最佳 JPEG 起点
    let mut best_len: usize = 0;                    // 最佳 JPEG 长度
    let mut i = 0usize;                             // 扫描游标
    while i + 1 < bytes.len() {
        if bytes[i] == 0xFF && bytes[i + 1] == 0xD8 {
            // 找到 SOI（JPEG 开始标记）。
            let start = i;                          // 记录起点
            let mut j = i + 2;                      // 从 SOI 之后找 EOI
            while j + 1 < bytes.len() {
                if bytes[j] == 0xFF && bytes[j + 1] == 0xD9 {
                    // 找到 EOI（JPEG 结束标记）。
                    let len = j + 2 - start;        // 整段长度
                    if len > best_len {
                        best_start = start as i64;  // 更新起点
                        best_len = len;             // 更新长度
                    }
                    break;                          // 结束本段
                }
                j += 1;                             // 继续找
            }
            i = i.max(start + 2).max(j);            // 跳过本段，避免死循环
        } else {
            i += 1;                                 // 普通字节继续扫
        }
    }
    if best_start < 0 || best_len < 1024 {
        return None;                                // 太小可能是缩略图，放弃
    }
    let jpeg = &bytes[best_start as usize..best_start as usize + best_len]; // 切片
    XuImage::from_bytes(jpeg).ok()                  // 交给图像库解码
}
