// =============================================================================
// XuBitmap.cs —— 位图容器：把 GDI+ 的 Bitmap 变成可高速运算的 int 数组
// 作者：徐某
// 为什么这样做：GDI+ 的 GetPixel/SetPixel 极慢；先一次性 LockBits 拷进 int[]，
// 所有算法都在数组上跑，最后再一次性写回 Bitmap，速度能快几十倍。
// =============================================================================
using System;                                   // 基础类型
using System.Drawing;                           // Bitmap/Graphics
using System.Drawing.Imaging;                   // 像素格式
using System.IO;                                // 文件
using System.Runtime.InteropServices;           // Marshal 拷贝

namespace XuVision                            // 统一命名空间
{
    /// <summary>徐某的图像容器：宽、高、0xAARRGGBB 像素数组。</summary>
    public class XuBitmap                        // 轻量位图
    {
        /// <summary>宽度（像素）。</summary>
        public int Width;                        // 公开字段，算法里直接读
        /// <summary>高度（像素）。</summary>
        public int Height;                       // 公开字段
        /// <summary>像素数组，长度 = Width*Height，格式 0xAARRGGBB。</summary>
        public int[] Pixels;                     // 与 GDI+ 的 Format32bppArgb 一致

        /// <summary>构造空图（尺寸非法时会是 1×1，避免后续除零）。</summary>
        public XuBitmap(int width, int height)
        {
            Width = Math.Max(1, width);          // 宽至少 1
            Height = Math.Max(1, height);        // 高至少 1
            Pixels = new int[Width * Height];    // 分配像素
        }

        /// <summary>从 Bitmap 构造（会转成 32 位 ARGB 并深拷贝）。</summary>
        public static XuBitmap FromBitmap(Bitmap bitmap)
        {
            if (bitmap == null) return null;     // 空图返回空
            // 先统一像素格式，保证每个像素都是 4 字节的 ARGB。
            using Bitmap bmp = new Bitmap(bitmap.Width, bitmap.Height, PixelFormat.Format32bppArgb);
            using (Graphics g = Graphics.FromImage(bmp)) // 用 Graphics 做格式转换
            {
                g.DrawImage(bitmap, 0, 0, bitmap.Width, bitmap.Height); // 直接画过去
            }
            XuBitmap result = new XuBitmap(bmp.Width, bmp.Height); // 结果容器
            // 锁定位图内存，一次性复制到 int[]。
            BitmapData data = bmp.LockBits(new Rectangle(0, 0, bmp.Width, bmp.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            try
            {
                int bytes = Math.Abs(data.Stride) * bmp.Height; // 总字节数
                byte[] buffer = new byte[bytes];                // 临时缓冲
                Marshal.Copy(data.Scan0, buffer, 0, bytes);     // 从非托管内存拷贝
                Buffer.BlockCopy(buffer, 0, result.Pixels, 0, Math.Min(bytes, result.Pixels.Length * 4)); // 字节转 int
            }
            finally
            {
                bmp.UnlockBits(data);                           // 一定要解锁
            }
            return result;                                      // 返回
        }

        /// <summary>从文件读取（支持常见格式与 RAW 内嵌预览）。</summary>
        public static XuBitmap FromFile(string path)
        {
            try
            {
                // 先尝试常规解码；GDI+ 能读 JPG/PNG/BMP/GIF/TIF/ICO 等。
                using Bitmap bmp = new Bitmap(path);            // 直接构造会读文件头
                return FromBitmap(bmp);                         // 转换
            }
            catch
            {
                // 常规解码失败，尝试扫描 RAW 内嵌 JPEG 预览。
                XuBitmap raw = XuRaw.TryExtractEmbeddedPreview(path); // 纯代码扫描
                if (raw != null) return raw;                         // 找到就用
                throw;                                               // 都失败则抛给上层提示
            }
        }

        /// <summary>转回 Bitmap（显示、保存都要用）。</summary>
        public Bitmap ToBitmap()
        {
            Bitmap bmp = new Bitmap(Width, Height, PixelFormat.Format32bppArgb); // 目标位图
            BitmapData data = bmp.LockBits(new Rectangle(0, 0, Width, Height), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            try
            {
                byte[] buffer = new byte[Math.Abs(data.Stride) * Height]; // 行跨度可能带填充
                Buffer.BlockCopy(Pixels, 0, buffer, 0, Pixels.Length * 4); // int[] 转字节
                Marshal.Copy(buffer, 0, data.Scan0, buffer.Length);         // 写回非托管内存
            }
            finally
            {
                bmp.UnlockBits(data);                                       // 解锁
            }
            return bmp;                                                     // 返回
        }

        /// <summary>深拷贝。</summary>
        public XuBitmap Clone()
        {
            XuBitmap c = new XuBitmap(Width, Height);   // 新容器
            Array.Copy(Pixels, c.Pixels, Pixels.Length); // 复制像素
            return c;                                    // 返回
        }

        /// <summary>取像素（越界钳制到边缘，算法里省去大量判断）。</summary>
        public int Get(int x, int y)
        {
            x = XuMath.ClampInt(x, 0, Width - 1);        // 钳制 x
            y = XuMath.ClampInt(y, 0, Height - 1);       // 钳制 y
            return Pixels[y * Width + x];               // 行优先下标
        }

        /// <summary>写像素（越界忽略）。</summary>
        public void Set(int x, int y, int argb)
        {
            if (x < 0 || y < 0 || x >= Width || y >= Height) return; // 越界不写
            Pixels[y * Width + x] = argb;                            // 写入
        }

        /// <summary>双线性采样：坐标可为小数，越界钳制。</summary>
        public int SampleBilinear(double x, double y)
        {
            double cx = XuMath.Clamp(x, 0.0, Width - 1);  // 钳制 x
            double cy = XuMath.Clamp(y, 0.0, Height - 1); // 钳制 y
            int x0 = (int)Math.Floor(cx);                 // 左上整数坐标
            int y0 = (int)Math.Floor(cy);                 // 左上整数坐标
            int x1 = Math.Min(x0 + 1, Width - 1);         // 右下
            int y1 = Math.Min(y0 + 1, Height - 1);        // 右下
            double fx = cx - x0;                          // 横向权重
            double fy = cy - y0;                          // 纵向权重
            int p00 = Pixels[y0 * Width + x0];            // 左上
            int p10 = Pixels[y0 * Width + x1];            // 右上
            int p01 = Pixels[y1 * Width + x0];            // 左下
            int p11 = Pixels[y1 * Width + x1];            // 右下
            // 四个通道分别做双线性插值；徐某写成局部函数减少重复。
            int ch(int shift)
            {
                double v = (1 - fx) * (1 - fy) * ((p00 >> shift) & 0xFF)
                         + fx * (1 - fy) * ((p10 >> shift) & 0xFF)
                         + (1 - fx) * fy * ((p01 >> shift) & 0xFF)
                         + fx * fy * ((p11 >> shift) & 0xFF);
                return XuMath.ClampInt((int)(v + 0.5), 0, 255); // 四舍五入
            }
            return XuMath.Argb(ch(24), ch(16), ch(8), ch(0)); // 合成
        }

        /// <summary>平滑缩放（双线性），目标尺寸任意。</summary>
        public XuBitmap Resample(int width, int height)
        {
            width = Math.Max(1, width);                 // 宽至少 1
            height = Math.Max(1, height);               // 高至少 1
            XuBitmap dst = new XuBitmap(width, height); // 目标
            double sx = (double)Width / width;          // 横向比例
            double sy = (double)Height / height;        // 纵向比例
            // 逐行并行，宽高比换算后双线性采样。
            System.Threading.Tasks.Parallel.For(0, height, y =>
            {
                double srcY = (y + 0.5) * sy - 0.5;     // 对齐像素中心
                for (int x = 0; x < width; x++)
                {
                    double srcX = (x + 0.5) * sx - 0.5; // 对齐像素中心
                    dst.Pixels[y * width + x] = SampleBilinear(srcX, srcY); // 采样
                }
            });
            return dst;                                 // 返回
        }

        /// <summary>按长边限制缩放，用于预览加速。</summary>
        public XuBitmap FitPreview(int maxEdge)
        {
            int longEdge = Math.Max(Width, Height);     // 原长边
            if (longEdge <= maxEdge) return Clone();    // 已够小就复制
            double scale = (double)maxEdge / longEdge;  // 比例
            return Resample((int)Math.Round(Width * scale), (int)Math.Round(Height * scale)); // 缩放
        }

        /// <summary>90 度旋转，turns 取 0..3。</summary>
        public XuBitmap RotateQuarter(int turns)
        {
            int t = ((turns % 4) + 4) % 4;              // 归一到 0..3
            if (t == 0) return Clone();                 // 不转
            if (t == 2)                                 // 180 度
            {
                XuBitmap r = new XuBitmap(Width, Height); // 同尺寸
                for (int y = 0; y < Height; y++)
                    for (int x = 0; x < Width; x++)
                        r.Pixels[(Height - 1 - y) * Width + (Width - 1 - x)] = Pixels[y * Width + x]; // 对角翻转
                return r;
            }
            // 90 或 270 度，宽高互换。
            XuBitmap outBmp = new XuBitmap(Height, Width);
            for (int y = 0; y < Height; y++)
                for (int x = 0; x < Width; x++)
                {
                    int nx = t == 1 ? Height - 1 - y : y; // 顺时针/逆时针 x
                    int ny = t == 1 ? x : Width - 1 - x;  // 顺时针/逆时针 y
                    outBmp.Pixels[ny * outBmp.Width + nx] = Pixels[y * Width + x]; // 写入
                }
            return outBmp;
        }

        /// <summary>水平/垂直翻转。</summary>
        public XuBitmap Flip(bool horizontal, bool vertical)
        {
            XuBitmap r = new XuBitmap(Width, Height);   // 结果
            for (int y = 0; y < Height; y++)
                for (int x = 0; x < Width; x++)
                {
                    int nx = horizontal ? Width - 1 - x : x; // 横坐标
                    int ny = vertical ? Height - 1 - y : y;   // 纵坐标
                    r.Pixels[ny * Width + nx] = Pixels[y * Width + x]; // 写入
                }
            return r;
        }

        /// <summary>任意角度旋转：扩画布、透明填充，旋转后自动裁掉透明角。</summary>
        public XuBitmap RotateFree(double degrees)
        {
            double rad = degrees * XuMath.Deg2Rad;          // 转弧度
            double cos = Math.Cos(rad), sin = Math.Sin(rad); // 三角函数预计算
            // 先算旋转后包围盒，避免裁掉四角。
            double cw = Math.Abs(Width * cos) + Math.Abs(Height * sin);
            double ch = Math.Abs(Width * sin) + Math.Abs(Height * cos);
            int nw = Math.Max(1, (int)Math.Ceiling(cw));    // 新宽
            int nh = Math.Max(1, (int)Math.Ceiling(ch));    // 新高
            XuBitmap rotated = new XuBitmap(nw, nh);        // 新画布（默认全 0，即透明黑）
            double cx = (Width - 1) / 2.0, cy = (Height - 1) / 2.0;   // 原中心
            double ncx = (nw - 1) / 2.0, ncy = (nh - 1) / 2.0;        // 新中心
            System.Threading.Tasks.Parallel.For(0, nh, y =>
            {
                for (int x = 0; x < nw; x++)
                {
                    // 逆变换：把目标坐标转回原图坐标再采样。
                    double dx = x - ncx, dy = y - ncy;
                    double sx = dx * cos + dy * sin + cx;
                    double sy = -dx * sin + dy * cos + cy;
                    if (sx >= 0 && sy >= 0 && sx <= Width - 1 && sy <= Height - 1) // 只填有效区
                        rotated.Pixels[y * nw + x] = SampleBilinear(sx, sy);      // 采样
                    else
                        rotated.Pixels[y * nw + x] = 0;                            // 透明
                }
            });
            return rotated.TrimTransparent();               // 裁掉透明边
        }

        /// <summary>裁掉全透明边缘（旋转后常见）。</summary>
        public XuBitmap TrimTransparent()
        {
            int minX = Width, minY = Height, maxX = -1, maxY = -1; // 边界
            for (int y = 0; y < Height; y++)
                for (int x = 0; x < Width; x++)
                    if ((Pixels[y * Width + x] >> 24 & 0xFF) > 8)   // 不透明
                    {
                        if (x < minX) minX = x; if (x > maxX) maxX = x; // 更新横向
                        if (y < minY) minY = y; if (y > maxY) maxY = y; // 更新纵向
                    }
            if (maxX < minX || (minX == 0 && minY == 0 && maxX == Width - 1 && maxY == Height - 1)) // 无可裁
                return this;
            return Crop(minX, minY, maxX - minX + 1, maxY - minY + 1); // 裁剪
        }

        /// <summary>像素级裁剪。</summary>
        public XuBitmap Crop(int x, int y, int w, int h)
        {
            w = XuMath.ClampInt(w, 1, Width);            // 宽
            h = XuMath.ClampInt(h, 1, Height);           // 高
            x = XuMath.ClampInt(x, 0, Width - w);        // 左
            y = XuMath.ClampInt(y, 0, Height - h);       // 上
            XuBitmap r = new XuBitmap(w, h);             // 结果
            for (int j = 0; j < h; j++)
                Array.Copy(Pixels, (y + j) * Width + x, r.Pixels, j * w, w); // 逐行复制
            return r;
        }

        /// <summary>保存为常见格式；quality 只对 JPEG 生效。</summary>
        public void Save(string path, string format, int quality)
        {
            string ext = (format ?? "png").ToLowerInvariant(); // 统一小写
            using Bitmap bmp = ToBitmap();                    // 转 GDI+
            if (ext == "jpg" || ext == "jpeg")                // JPEG 用编码参数
            {
                ImageCodecInfo codec = GetEncoder(ImageFormat.Jpeg); // 取编码器
                EncoderParameters p = new EncoderParameters(1);      // 一个参数
                p.Param[0] = new EncoderParameter(Encoder.Quality, (long)XuMath.ClampInt(quality, 1, 100)); // 质量
                bmp.Save(path, codec, p);                            // 保存
            }
            else if (ext == "bmp")
                bmp.Save(path, ImageFormat.Bmp);                     // BMP
            else if (ext == "gif")
                bmp.Save(path, ImageFormat.Gif);                     // GIF
            else if (ext == "ico")
                bmp.Save(path, ImageFormat.Icon);                    // ICO
            else if (ext == "tif" || ext == "tiff")
                bmp.Save(path, ImageFormat.Tiff);                    // 8 位 TIFF
            else
                bmp.Save(path, ImageFormat.Png);                     // 默认 PNG
        }

        // 内部：按格式找编码器。
        private static ImageCodecInfo GetEncoder(ImageFormat format)
        {
            foreach (ImageCodecInfo codec in ImageCodecInfo.GetImageEncoders()) // 遍历系统编码器
                if (codec.FormatID == format.Guid) return codec;                // 命中
            return null;                                                        // 没找到
        }

        /// <summary>把一张 Bitmap 合成到本图指定位置（水印用）。</summary>
        public void DrawBitmap(XuBitmap src, int x, int y, double opacity)
        {
            int a = XuMath.ClampInt((int)(opacity * 255), 0, 255); // 全局不透明度
            for (int j = 0; j < src.Height; j++)
            {
                int ty = y + j;                                    // 目标行
                if (ty < 0 || ty >= Height) continue;              // 越界跳过
                for (int i = 0; i < src.Width; i++)
                {
                    int tx = x + i;                                // 目标列
                    if (tx < 0 || tx >= Width) continue;           // 越界跳过
                    int sp = src.Pixels[j * src.Width + i];        // 源像素
                    int sa = (sp >> 24 & 0xFF) * a / 255;          // 源透明 × 全局
                    if (sa <= 0) continue;                         // 全透明跳过
                    int dp = Pixels[ty * Width + tx];              // 目标像素
                    // 按 alpha 做标准 over 混合。
                    int r = ((sp >> 16 & 0xFF) * sa + (dp >> 16 & 0xFF) * (255 - sa)) / 255;
                    int g = ((sp >> 8 & 0xFF) * sa + (dp >> 8 & 0xFF) * (255 - sa)) / 255;
                    int b = ((sp & 0xFF) * sa + (dp & 0xFF) * (255 - sa)) / 255;
                    int da = Math.Max((dp >> 24 & 0xFF), sa);      // 目标透明度取大
                    Pixels[ty * Width + tx] = XuMath.Argb(da, r, g, b); // 写回
                }
            }
        }
    }
}
