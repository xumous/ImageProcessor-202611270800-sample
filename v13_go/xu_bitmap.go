// =============================================================================
// xu_bitmap.go —— 位图容器与文件读写（Go 版）
// 作者：徐某
// 说明：Go 标准库的 image.Image 接口适合“读”，但不适合“逐像素高速改”。
//       于是徐某定义了 XBitmap：宽、高、0xAARRGGBB 的 uint32 数组。
//       所有算法都在数组上跑，显示/导出时再转回 image.Image，速度能快几十倍。
//       解码覆盖 JPG/PNG/GIF/BMP/TIFF/WEBP；RAW 走内嵌 JPEG 兜底（见 xu_raw.go）。
// =============================================================================
package main // 主包

import (
	"bytes"           // PNG 字节流缓冲（ICO 用）
	"encoding/binary" // 手写 ICO 头
	"fmt"             // 错误格式化
	"image"           // 标准图像接口
	"image/color"     // 颜色模型
	"image/gif"       // GIF 编解码
	"image/jpeg"      // JPEG 编解码
	"image/png"       // PNG 编解码
	"math"            // 三角函数与取整
	"os"              // 文件
	"path/filepath"   // 扩展名
	"runtime"         // CPU 数
	"strings"         // 小写扩展名
	"sync"            // 并行等待

	"golang.org/x/image/bmp"    // BMP 编解码（注册与写出）
	"golang.org/x/image/tiff"   // TIFF 编解码（注册与写出）
	_ "golang.org/x/image/webp" // WEBP 解码注册（只读）
)

// XBitmap 是徐某的图像容器：宽、高、0xAARRGGBB 像素数组。
type XBitmap struct {
	W   int      // 宽度（像素）
	H   int      // 高度（像素）
	Pix []uint32 // 像素数组，长度 = W*H，格式 0xAARRGGBB
}

// xuNewBitmap 构造空图（尺寸非法时钳到 1，避免后续除零）。
func xuNewBitmap(w, h int) *XBitmap {
	if w < 1 { // 宽至少 1
		w = 1 // 修正
	}
	if h < 1 { // 高至少 1
		h = 1 // 修正
	}
	return &XBitmap{W: w, H: h, Pix: make([]uint32, w*h)} // 分配像素
}

// xuParallel 按行并行执行 f，行号分发到多个 goroutine，徐某的像素循环都靠它提速。
func xuParallel(h int, f func(y int)) {
	workers := runtime.NumCPU() // 逻辑 CPU 数
	if workers < 1 {            // 兜底
		workers = 1 // 至少一个
	}
	if workers > h { // 行数不够时别开太多
		workers = h // 按行数限制
	}
	if workers <= 1 { // 单核直接串行
		for y := 0; y < h; y++ { // 逐行
			f(y) // 调用
		}
		return // 结束
	}
	var wg sync.WaitGroup          // 等待组
	ch := make(chan int, 64)       // 行号通道
	for i := 0; i < workers; i++ { // 启动工人
		wg.Add(1) // 计数
		go func() { // 每个工人
			defer wg.Done()     // 完成时减一
			for y := range ch { // 不断取行号
				f(y) // 处理该行
			}
		}()
	}
	for y := 0; y < h; y++ { // 主线程投递行号
		ch <- y // 投递
	}
	close(ch) // 关闭通道
	wg.Wait() // 等待全部完成
}

// Clone 深拷贝一份位图，撤销与对比都靠它避免共享。
func (b *XBitmap) Clone() *XBitmap {
	c := xuNewBitmap(b.W, b.H) // 新容器
	copy(c.Pix, b.Pix)         // 复制像素
	return c                   // 返回
}

// Get 取像素，越界钳制到边缘，算法里省去大量判断。
func (b *XBitmap) Get(x, y int) uint32 {
	x = xuClampInt(x, 0, b.W-1) // 钳制 x
	y = xuClampInt(y, 0, b.H-1) // 钳制 y
	return b.Pix[y*b.W+x]       // 行优先下标
}

// Set 写像素，越界忽略。
func (b *XBitmap) Set(x, y int, argb uint32) {
	if x < 0 || y < 0 || x >= b.W || y >= b.H { // 越界
		return // 不写
	}
	b.Pix[y*b.W+x] = argb // 写入
}

// SampleBilinear 双线性采样：坐标可为小数，越界钳制，旋转与模糊都靠它。
func (b *XBitmap) SampleBilinear(x, y float64) uint32 {
	cx := xuClamp(x, 0.0, float64(b.W-1)) // 钳制 x
	cy := xuClamp(y, 0.0, float64(b.H-1)) // 钳制 y
	x0 := xuFloorI(cx)                    // 左上整数坐标
	y0 := xuFloorI(cy)                    // 左上整数坐标
	x1 := x0 + 1                          // 右下
	if x1 > b.W-1 {                       // 越界修正
		x1 = b.W - 1 // 贴边
	}
	y1 := y0 + 1    // 右下
	if y1 > b.H-1 { // 越界修正
		y1 = b.H - 1 // 贴边
	}
	fx := cx - float64(x0)  // 横向权重
	fy := cy - float64(y0)  // 纵向权重
	p00 := b.Pix[y0*b.W+x0] // 左上
	p10 := b.Pix[y0*b.W+x1] // 右上
	p01 := b.Pix[y1*b.W+x0] // 左下
	p11 := b.Pix[y1*b.W+x1] // 右下
	ch := func(shift uint) uint32 { // 单通道插值闭包
		v := (1-fx)*(1-fy)*float64((p00>>shift)&0xFF) +
			fx*(1-fy)*float64((p10>>shift)&0xFF) +
			(1-fx)*fy*float64((p01>>shift)&0xFF) +
			fx*fy*float64((p11>>shift)&0xFF)          // 双线性公式
		return uint32(xuClampInt(int(v+0.5), 0, 255)) // 四舍五入
	}
	return ch(24)<<24 | ch(16)<<16 | ch(8)<<8 | ch(0) // 合成 ARGB
}

// Resample 平滑缩放（双线性），目标尺寸任意，导出与预览共用。
func (b *XBitmap) Resample(width, height int) *XBitmap {
	if width < 1 { // 宽至少 1
		width = 1 // 修正
	}
	if height < 1 { // 高至少 1
		height = 1 // 修正
	}
	dst := xuNewBitmap(width, height)    // 目标
	sx := float64(b.W) / float64(width)  // 横向比例
	sy := float64(b.H) / float64(height) // 纵向比例
	xuParallel(height, func(y int) { // 逐行并行
		srcY := (float64(y)+0.5)*sy - 0.5 // 对齐像素中心
		row := y * width                  // 目标行起点
		for x := 0; x < width; x++ {      // 逐列
			srcX := (float64(x)+0.5)*sx - 0.5             // 对齐像素中心
			dst.Pix[row+x] = b.SampleBilinear(srcX, srcY) // 采样
		}
	})
	return dst // 返回
}

// FitPreview 按长边限制缩放，用于预览加速。
func (b *XBitmap) FitPreview(maxEdge int) *XBitmap {
	longEdge := b.W     // 先假设宽是长边
	if b.H > longEdge { // 高更长
		longEdge = b.H // 换成长边
	}
	if longEdge <= maxEdge { // 已够小
		return b.Clone() // 直接复制
	}
	scale := float64(maxEdge) / float64(longEdge) // 比例
	w := int(float64(b.W)*scale + 0.5)            // 目标宽
	h := int(float64(b.H)*scale + 0.5)            // 目标高
	return b.Resample(w, h)                       // 缩放
}

// RotateQuarter 90 度旋转，turns 取 0..3。
func (b *XBitmap) RotateQuarter(turns int) *XBitmap {
	t := ((turns % 4) + 4) % 4 // 归一到 0..3
	if t == 0 {                // 不转
		return b.Clone() // 复制
	}
	if t == 2 { // 180 度
		r := xuNewBitmap(b.W, b.H) // 同尺寸
		for y := 0; y < b.H; y++ { // 逐行
			for x := 0; x < b.W; x++ { // 逐列
				r.Pix[(b.H-1-y)*b.W+(b.W-1-x)] = b.Pix[y*b.W+x] // 对角翻转
			}
		}
		return r // 返回
	}
	out := xuNewBitmap(b.H, b.W) // 90/270 度宽高互换
	for y := 0; y < b.H; y++ {   // 逐行
		for x := 0; x < b.W; x++ { // 逐列
			var nx, ny int // 新坐标
			if t == 1 {    // 顺时针
				nx, ny = b.H-1-y, x // 公式
			} else { // 逆时针
				nx, ny = y, b.W-1-x // 公式
			}
			out.Pix[ny*out.W+nx] = b.Pix[y*b.W+x] // 写入
		}
	}
	return out // 返回
}

// Flip 水平/垂直翻转。
func (b *XBitmap) Flip(horizontal, vertical bool) *XBitmap {
	r := xuNewBitmap(b.W, b.H) // 结果
	for y := 0; y < b.H; y++ { // 逐行
		for x := 0; x < b.W; x++ { // 逐列
			nx, ny := x, y  // 默认不变
			if horizontal { // 水平翻
				nx = b.W - 1 - x // 镜像
			}
			if vertical { // 垂直翻
				ny = b.H - 1 - y // 镜像
			}
			r.Pix[ny*b.W+nx] = b.Pix[y*b.W+x] // 写入
		}
	}
	return r // 返回
}

// RotateFree 任意角度旋转：扩画布、透明填充，旋转后自动裁掉透明角。
func (b *XBitmap) RotateFree(degrees float64) *XBitmap {
	rad := degrees * xuDeg2Rad                              // 转弧度
	cosv := math.Cos(rad)                                   // 余弦预计算
	sinv := math.Sin(rad)                                   // 正弦预计算
	cw := absF(float64(b.W)*cosv) + absF(float64(b.H)*sinv) // 旋转后包围盒宽
	ch := absF(float64(b.W)*sinv) + absF(float64(b.H)*cosv) // 旋转后包围盒高
	nw := int(math.Ceil(cw))                                // 新宽
	nh := int(math.Ceil(ch))                                // 新高
	if nw < 1 {                                             // 兜底
		nw = 1 // 至少 1
	}
	if nh < 1 { // 兜底
		nh = 1 // 至少 1
	}
	rotated := xuNewBitmap(nw, nh)                   // 新画布（默认全 0 透明）
	cx, cy := float64(b.W-1)/2.0, float64(b.H-1)/2.0 // 原中心
	ncx, ncy := float64(nw-1)/2.0, float64(nh-1)/2.0 // 新中心
	xuParallel(nh, func(y int) { // 逐行并行
		row := y * nw             // 行起点
		for x := 0; x < nw; x++ { // 逐列
			dx := float64(x) - ncx                                                  // 相对中心
			dy := float64(y) - ncy                                                  // 相对中心
			sx := dx*cosv + dy*sinv + cx                                            // 逆变换 x
			sy := -dx*sinv + dy*cosv + cy                                           // 逆变换 y
			if sx >= 0 && sy >= 0 && sx <= float64(b.W-1) && sy <= float64(b.H-1) { // 只填有效区
				rotated.Pix[row+x] = b.SampleBilinear(sx, sy) // 采样
			} else { // 画布外
				rotated.Pix[row+x] = 0 // 透明
			}
		}
	})
	return rotated.TrimTransparent() // 裁掉透明边
}

// TrimTransparent 裁掉全透明边缘（旋转后常见）。
func (b *XBitmap) TrimTransparent() *XBitmap {
	minX, minY := b.W, b.H     // 左、上边界
	maxX, maxY := -1, -1       // 右、下边界
	for y := 0; y < b.H; y++ { // 逐行
		for x := 0; x < b.W; x++ { // 逐列
			if xuA(b.Pix[y*b.W+x]) > 8 { // 不透明
				if x < minX { // 更新左
					minX = x // 记录
				}
				if x > maxX { // 更新右
					maxX = x // 记录
				}
				if y < minY { // 更新上
					minY = y // 记录
				}
				if y > maxY { // 更新下
					maxY = y // 记录
				}
			}
		}
	}
	if maxX < minX || (minX == 0 && minY == 0 && maxX == b.W-1 && maxY == b.H-1) { // 无可裁或已是全图
		return b // 原样返回
	}
	return b.Crop(minX, minY, maxX-minX+1, maxY-minY+1) // 裁剪
}

// Crop 像素级裁剪。
func (b *XBitmap) Crop(x, y, w, h int) *XBitmap {
	w = xuClampInt(w, 1, b.W)   // 宽
	h = xuClampInt(h, 1, b.H)   // 高
	x = xuClampInt(x, 0, b.W-w) // 左
	y = xuClampInt(y, 0, b.H-h) // 上
	r := xuNewBitmap(w, h)      // 结果
	for j := 0; j < h; j++ {    // 逐行
		copy(r.Pix[j*w:(j+1)*w], b.Pix[(y+j)*b.W+x:(y+j)*b.W+x+w]) // 逐行复制
	}
	return r // 返回
}

// DrawBitmap 把另一张图合成到本图指定位置（图片水印用），按 alpha 做标准 over 混合。
func (b *XBitmap) DrawBitmap(src *XBitmap, ox, oy int, opacity float64) {
	a := xuClampInt(int(opacity*255), 0, 255) // 全局不透明度
	for j := 0; j < src.H; j++ {              // 源行
		ty := oy + j             // 目标行
		if ty < 0 || ty >= b.H { // 越界
			continue // 跳过
		}
		for i := 0; i < src.W; i++ { // 源列
			tx := ox + i             // 目标列
			if tx < 0 || tx >= b.W { // 越界
				continue // 跳过
			}
			sp := src.Pix[j*src.W+i] // 源像素
			sa := xuA(sp) * a / 255  // 源透明 × 全局
			if sa <= 0 {             // 全透明
				continue // 跳过
			}
			dp := b.Pix[ty*b.W+tx]                      // 目标像素
			r := (xuR(sp)*sa + xuR(dp)*(255-sa)) / 255  // 红混合
			g := (xuG(sp)*sa + xuG(dp)*(255-sa)) / 255  // 绿混合
			bl := (xuB(sp)*sa + xuB(dp)*(255-sa)) / 255 // 蓝混合
			da := xuA(dp)                               // 目标透明
			if sa > da {                                // 取大
				da = sa // 更新
			}
			b.Pix[ty*b.W+tx] = xuARGB(da, r, g, bl) // 写回
		}
	}
}

// ToNRGBA 转成 Go 标准非预乘 RGBA 图像，显示与编码都靠它。
func (b *XBitmap) ToNRGBA() *image.NRGBA {
	img := image.NewNRGBA(image.Rect(0, 0, b.W, b.H)) // 新图
	xuParallel(b.H, func(y int) { // 逐行并行
		row := y * b.W             // 源行起点
		orow := y * img.Stride     // 目标行起点
		for x := 0; x < b.W; x++ { // 逐列
			p := b.Pix[row+x]            // ARGB
			i := orow + x*4              // 目标下标
			img.Pix[i+0] = uint8(xuR(p)) // 红
			img.Pix[i+1] = uint8(xuG(p)) // 绿
			img.Pix[i+2] = uint8(xuB(p)) // 蓝
			img.Pix[i+3] = uint8(xuA(p)) // 透明
		}
	})
	return img // 返回
}

// xuFromImage 把任意 image.Image 转成 XBitmap，带常见格式快速路径。
func xuFromImage(img image.Image) *XBitmap {
	bounds := img.Bounds()           // 边界
	w, h := bounds.Dx(), bounds.Dy() // 尺寸
	if w < 1 || h < 1 {              // 非法
		return xuNewBitmap(1, 1) // 兜底
	}
	out := xuNewBitmap(w, h)   // 结果
	switch src := img.(type) { // 按具体类型加速
	case *image.NRGBA: // 非预乘 RGBA
		xuParallel(h, func(y int) { // 逐行
			srow := (bounds.Min.Y+y-src.Rect.Min.Y)*src.Stride - src.Rect.Min.X*4 // 源头行偏移
			for x := 0; x < w; x++ {                                              // 逐列
				i := srow + x*4                                                                                   // 源下标
				out.Pix[y*w+x] = xuARGB(int(src.Pix[i+3]), int(src.Pix[i]), int(src.Pix[i+1]), int(src.Pix[i+2])) // 合成
			}
		})
	case *image.RGBA: // 预乘 RGBA
		xuParallel(h, func(y int) { // 逐行
			srow := (bounds.Min.Y+y-src.Rect.Min.Y)*src.Stride - src.Rect.Min.X*4 // 行偏移
			for x := 0; x < w; x++ {                                              // 逐列
				i := srow + x*4                                                   // 下标
				a := int(src.Pix[i+3])                                            // 透明
				r, g, bl := int(src.Pix[i]), int(src.Pix[i+1]), int(src.Pix[i+2]) // 预乘分量
				if a > 0 && a < 255 {                                             // 反预乘
					r = r * 255 / a   // 红
					g = g * 255 / a   // 绿
					bl = bl * 255 / a // 蓝
				}
				out.Pix[y*w+x] = xuARGB(a, r, g, bl) // 合成
			}
		})
	case *image.Gray: // 灰度
		xuParallel(h, func(y int) { // 逐行
			srow := (bounds.Min.Y+y-src.Rect.Min.Y)*src.Stride - src.Rect.Min.X // 行偏移
			for x := 0; x < w; x++ {                                            // 逐列
				v := int(src.Pix[srow+x])             // 灰度值
				out.Pix[y*w+x] = xuARGB(255, v, v, v) // 合成
			}
		})
	default: // 其它格式通用路径
		xuParallel(h, func(y int) {  // 逐行
			for x := 0; x < w; x++ { // 逐列
				c := color.NRGBAModel.Convert(img.At(bounds.Min.X+x, bounds.Min.Y+y)).(color.NRGBA) // 转换
				out.Pix[y*w+x] = xuARGB(int(c.A), int(c.R), int(c.G), int(c.B))                     // 合成
			}
		})
	}
	return out // 返回
}

// xuLoadBitmap 从文件读取：先常规解码，失败再扫描 RAW 内嵌 JPEG 预览。
func xuLoadBitmap(path string) (*XBitmap, error) {
	f, err := os.Open(path) // 打开文件
	if err != nil {         // 打开失败
		return nil, err // 返回错误
	}
	defer f.Close()                // 确保关闭
	img, _, err := image.Decode(f) // 标准库解码（含注册格式）
	if err == nil {                // 解码成功
		return xuFromImage(img), nil // 转换
	}
	raw := xuTryExtractEmbeddedPreview(path) // RAW 兜底
	if raw != nil {                          // 找到预览
		return raw, nil // 返回
	}
	return nil, fmt.Errorf("无法解码图片：%v", err) // 都失败
}

// xuSaveBitmap 按格式保存；quality 只对 JPEG 生效。
func xuSaveBitmap(b *XBitmap, path, format string, quality int) error {
	ext := strings.ToLower(strings.TrimSpace(format)) // 统一小写
	if ext == "" {                                    // 没给格式
		ext = strings.TrimPrefix(strings.ToLower(filepath.Ext(path)), ".") // 用扩展名
	}
	img := b.ToNRGBA()        // 转标准图
	f, err := os.Create(path) // 创建目标文件
	if err != nil {           // 创建失败
		return err // 返回错误
	}
	defer f.Close() // 确保关闭
	switch ext {    // 分发
	case "jpg", "jpeg": // JPEG
		q := xuClampInt(quality, 1, 100)                      // 质量
		return jpeg.Encode(f, img, &jpeg.Options{Quality: q}) // 编码
	case "bmp": // BMP
		return bmp.Encode(f, img) // 编码
	case "gif": // GIF
		return gif.Encode(f, img, nil) // 编码
	case "tif", "tiff": // 8 位 TIFF
		return tiff.Encode(f, img, nil) // 编码
	case "ico": // 图标
		f.Close()                 // 先关掉空文件
		return xuSaveICO(b, path) // 手写 ICO
	default: // 默认 PNG
		return png.Encode(f, img) // 编码
	}
}

// xuSaveICO 手写 PNG 载荷的 ICO（Vista+ 支持），尺寸按原图，超大时缩到 256。
func xuSaveICO(b *XBitmap, path string) error {
	img := b                        // 当前图
	if img.W > 256 || img.H > 256 { // 图标上限
		img = b.Resample(256, 256) // 缩放
	}
	var pngBuf bytes.Buffer                                    // PNG 缓冲
	if err := png.Encode(&pngBuf, img.ToNRGBA()); err != nil { // 编码 PNG
		return err // 失败
	}
	f, err := os.Create(path) // 创建文件
	if err != nil {           // 失败
		return err // 返回
	}
	defer f.Close()   // 关闭
	w := byte(img.W)  // 宽（256 记为 0）
	h := byte(img.H)  // 高（256 记为 0）
	if img.W >= 256 { // 256 特例
		w = 0 // 记 0
	}
	if img.H >= 256 { // 256 特例
		h = 0 // 记 0
	}
	head := make([]byte, 6)                                        // ICONDIR
	binary.LittleEndian.PutUint16(head[0:], 0)                     // 保留
	binary.LittleEndian.PutUint16(head[2:], 1)                     // 类型 1=图标
	binary.LittleEndian.PutUint16(head[4:], 1)                     // 一张
	entry := make([]byte, 16)                                      // ICONDIRENTRY
	entry[0] = w                                                   // 宽
	entry[1] = h                                                   // 高
	entry[2] = 0                                                   // 调色板数
	entry[3] = 0                                                   // 保留
	binary.LittleEndian.PutUint16(entry[4:], 1)                    // 平面
	binary.LittleEndian.PutUint16(entry[6:], 32)                   // 位深
	binary.LittleEndian.PutUint32(entry[8:], uint32(pngBuf.Len())) // 数据长度
	binary.LittleEndian.PutUint32(entry[12:], 22)                  // 数据偏移
	if _, err := f.Write(head); err != nil {                       // 写头
		return err // 失败
	}
	if _, err := f.Write(entry); err != nil { // 写目录
		return err // 失败
	}
	if _, err := f.Write(pngBuf.Bytes()); err != nil { // 写 PNG
		return err // 失败
	}
	return nil // 成功
}

// absF 返回浮点绝对值，写短一点让旋转公式更清爽。
func absF(v float64) float64 { return xuAbsF(v) } // 绝对值
