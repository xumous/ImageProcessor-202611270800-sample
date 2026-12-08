// =============================================================================
// xu_raw.go —— RAW 兜底与剪贴板取图（Go 版）
// 作者：徐某
// 说明：Go 标准库没有 RAW 解码器，但多数相机在 RAW 里塞了一张全尺寸 JPEG 预览。
//       徐某用最朴素的办法：扫描 SOI(FFD8) 与 EOI(FFD9)，取最大的一段交给
//       image/jpeg 解码。能出图、零第三方依赖，符合“单 EXE 零依赖”的要求。
//       剪贴板取图则直接调 Win32：CF_DIB → 解析 BITMAPINFOHEADER → XBitmap。
// =============================================================================
package main // 主包

import (
	"bytes"           // 字节流
	"encoding/binary" // 头部解析
	"image/jpeg"      // JPEG 解码
	"os"              // 读文件
	"unsafe"          // 剪贴板内存

	"github.com/lxn/win" // Win32 绑定（纯 Go，无 cgo）
)

// xuTryExtractEmbeddedPreview 尝试从任意文件里提取最大的 JPEG 预览；找不到返回 nil。
// 这是兜底逻辑，不保证覆盖所有相机格式，但覆盖绝大多数 ARW/NEF/CR2/DNG/RAF/ORF/RW2/PEF。
func xuTryExtractEmbeddedPreview(path string) *XBitmap {
	data, err := os.ReadFile(path) // 整文件读入（RAW 通常几十 MB，可接受）
	if err != nil {                // 读失败
		return nil // 放弃
	}
	bestStart, bestLen := -1, 0 // 最佳 JPEG 起点与长度
	i := 0                      // 扫描游标
	for i < len(data)-1 {       // 留一位给 i+1
		if data[i] == 0xFF && data[i+1] == 0xD8 { // 找到 SOI
			start := i            // 记录起点
			j := i + 2            // 从 SOI 之后找 EOI
			for j < len(data)-1 { // 扫描结束标记
				if data[j] == 0xFF && data[j+1] == 0xD9 { // 找到 EOI
					l := j + 2 - start // 整段长度
					if l > bestLen {   // 更大
						bestStart, bestLen = start, l // 更新
					}
					break // 结束本段
				}
				j++ // 继续
			}
			if j > i+2 { // 跳过本段
				i = j // 从结束处继续
			} else { // 没找到结束
				i += 2 // 前移两位
			}
		} else { // 普通字节
			i++ // 继续扫描
		}
	}
	if bestStart < 0 || bestLen < 1024 { // 太小可能是缩略图
		return nil // 放弃
	}
	img, err := jpeg.Decode(bytes.NewReader(data[bestStart : bestStart+bestLen])) // 解码预览
	if err != nil {                                                               // 解码失败
		return nil // 放弃
	}
	return xuFromImage(img) // 转容器
}

// xuClipboardImage 从剪贴板读取 DIB 图像；没有图像返回 nil。
// 徐某只用最稳的 BI_RGB（24/32/8 位），覆盖截图工具与常见浏览器复制。
func xuClipboardImage() *XBitmap {
	if !win.OpenClipboard(0) { // 打开剪贴板
		return nil // 失败
	}
	defer win.CloseClipboard()            // 确保关闭
	h := win.GetClipboardData(win.CF_DIB) // 取 DIB 句柄
	if h == 0 {                           // 没有图像
		return nil // 返回
	}
	ptr := win.GlobalLock(win.HGLOBAL(h)) // 锁定内存
	if ptr == nil {                       // 锁定失败
		return nil // 返回
	}
	defer win.GlobalUnlock(win.HGLOBAL(h)) // 确保解锁
	hdr := (*win.BITMAPINFOHEADER)(ptr)    // 头部
	if hdr.BiSize < 40 {                   // 头部太小
		return nil // 不支持
	}
	if hdr.BiCompression != win.BI_RGB { // 只支持无压缩
		return nil // 放弃
	}
	w := int(hdr.BiWidth)   // 宽
	hh := int(hdr.BiHeight) // 高（负数表示自上而下）
	topDown := hh < 0       // 是否自上而下
	if topDown {            // 负数取反
		hh = -hh // 变正
	}
	bpp := int(hdr.BiBitCount) // 位深
	if w <= 0 || hh <= 0 {     // 非法尺寸
		return nil // 放弃
	}
	if bpp != 8 && bpp != 24 && bpp != 32 { // 不支持位深
		return nil // 放弃
	}
	paletteSize := 0 // 调色板字节数
	if bpp <= 8 {    // 8 位需要调色板
		paletteSize = (1 << bpp) * 4 // BGRA 四字节
	}
	base := uintptr(ptr) + uintptr(hdr.BiSize) + uintptr(paletteSize) // 像素起点
	stride := ((w*bpp + 31) / 32) * 4                                 // 4 字节对齐
	need := stride * hh                                               // 总字节
	data := unsafe.Slice((*byte)(unsafe.Pointer(base)), need)         // 视图
	out := xuNewBitmap(w, hh)                                         // 目标
	pal := data                                                       // 调色板与像素共用视图，8 位时前面是调色板
	for y := 0; y < hh; y++ {                                         // 逐行
		srcY := y     // 目标行对应源行
		if !topDown { // 自下而上需要翻转
			srcY = hh - 1 - y // 翻转
		}
		row := data[srcY*stride:] // 源行
		for x := 0; x < w; x++ {  // 逐列
			var r, g, b int // 三通道
			switch bpp {    // 按位深
			case 32: // BGRA
				i := x * 4                                          // 下标
				b, g, r = int(row[i]), int(row[i+1]), int(row[i+2]) // 取色
			case 24: // BGR
				i := x * 3                                          // 下标
				b, g, r = int(row[i]), int(row[i+1]), int(row[i+2]) // 取色
			case 8: // 索引色
				idx := int(row[x]) * 4 // 调色板下标
				if idx+2 < len(pal) {  // 防越界
					b, g, r = int(pal[idx]), int(pal[idx+1]), int(pal[idx+2]) // 取色
				}
			}
			out.Pix[y*w+x] = xuARGB(255, r, g, b) // 写像素
		}
	}
	return out // 返回
}

// xuDIBHeaderSize 是一个小工具：读取一段字节里的 DIB 头尺寸，调试用。
func xuDIBHeaderSize(buf []byte) int {
	if len(buf) < 4 { // 太短
		return 0 // 返回 0
	}
	return int(binary.LittleEndian.Uint32(buf[:4])) // 头部尺寸
}
