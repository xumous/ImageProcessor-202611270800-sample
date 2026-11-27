package xuvision.model; // 徐某把位图容器也安在 xuvision 里，跟参数表做邻居

import java.awt.Graphics2D;      // 徐某需要 Graphics2D 来做平滑缩放与合成
import java.awt.RenderingHints;  // 渲染提示控制插值质量
import java.awt.image.BufferedImage; // Java 的标准位图
import java.io.ByteArrayInputStream;  // RAW 内嵌 JPEG 从内存解码
import java.io.File;                  // 文件
import java.io.FileOutputStream;      // ICO 写文件
import java.io.IOException;           // IO 异常
import java.util.Iterator;            // 遍历 ImageIO 编码器
import java.util.stream.IntStream;    // 徐某用并行流按行压榨多核
import javax.imageio.IIOImage;        // JPEG 写出容器
import javax.imageio.ImageIO;         // 通用图片读写
import javax.imageio.ImageWriteParam; // JPEG 质量参数
import javax.imageio.ImageWriter;     // 编码器
import javax.imageio.stream.ImageOutputStream; // 输出流

/**
 * XuBitmap —— 位图容器（作者：徐某）。
 * 为什么不用 BufferedImage 直接算？因为 getRGB/setRGB 每次都要过安全检查，慢得像老牛。
 * 徐某先一次性把像素拷进 int[]，所有算法在数组上飞跑，最后再一次性写回，
 * 速度能快出好几倍，这也是本版能纯 JDK 跑全尺寸的原因。
 */
public class XuBitmap { // 徐某的轻量位图

    /**
     * 宽度（像素）。
     */
    public int width; // 公开字段，算法里直接读
    /**
     * 高度（像素）。
     */
    public int height; // 公开字段
    /**
     * 像素数组，长度 = width*height，格式 0xAARRGGBB。
     */
    public int[] pixels; // 与 BufferedImage.TYPE_INT_ARGB 完全一致

    /**
     * 构造空图（尺寸非法时至少 1×1，避免后续除零）。
     */
    public XuBitmap(int width, int height) { // 构造
        this.width = Math.max(1, width);     // 宽至少 1
        this.height = Math.max(1, height);   // 高至少 1
        this.pixels = new int[this.width * this.height]; // 分配像素
    }

    /**
     * 从 BufferedImage 构造（转 32 位 ARGB 并深拷贝）。
     */
    public static XuBitmap fromBufferedImage(BufferedImage image) { // 徐某的入口之一
        if (image == null) {                       // 空图
            return null;                           // 返回空
        }
        int w = image.getWidth();                  // 宽
        int h = image.getHeight();                 // 高
        XuBitmap result = new XuBitmap(w, h);      // 结果容器
        int[] row = new int[w];                    // 行缓冲，减少逐像素调用开销
        for (int y = 0; y < h; y++) {              // 逐行
            image.getRGB(0, y, w, 1, row, 0, w);   // 一次取一整行
            System.arraycopy(row, 0, result.pixels, y * w, w); // 拷进大数组
        }
        return result;                             // 返回
    }

    /**
     * 从文件读取；常规解码失败时尝试 RAW 内嵌最大 JPEG 预览。
     */
    public static XuBitmap fromFile(String path) throws IOException { // 徐某的打开入口
        try {
            BufferedImage img = ImageIO.read(new File(path)); // 让 ImageIO 先试常规格式
            if (img != null) {                                // 读到了
                return fromBufferedImage(img);                // 转容器
            }
        } catch (IOException | RuntimeException ex) {         // 常规解码失败
            // 徐某不急着抛，先看 RAW 兜底能不能救
        }
        XuBitmap raw = XuRaw.tryExtractEmbeddedPreview(path); // 扫描内嵌 JPEG
        if (raw != null) {                                     // 找到就用
            return raw;                                        // 返回
        }
        throw new IOException("无法解码图片：" + path + "（RAW 也未能提取到内嵌 JPEG 预览）"); // 都失败才抛
    }

    /**
     * 内部：单通道双线性插值。
     */
    private static int channel(int p00, int p10, int p01, int p11, double fx, double fy, int shift) { // 四像素一通道
        double v = (1 - fx) * (1 - fy) * ((p00 >> shift) & 0xFF) // 左上
                + fx * (1 - fy) * ((p10 >> shift) & 0xFF)       // 右上
                + (1 - fx) * fy * ((p01 >> shift) & 0xFF)       // 左下
                + fx * fy * ((p11 >> shift) & 0xFF);            // 右下
        return XuMath.clampInt((int) (v + 0.5), 0, 255);         // 四舍五入
    }

    /**
     * 内部：写小端 16 位。
     */
    private static void writeLe16(FileOutputStream fos, int v) throws IOException { // 小端短整
        fos.write(v & 0xFF);         // 低字节
        fos.write((v >> 8) & 0xFF);  // 高字节
    }

    /**
     * 内部：写小端 32 位。
     */
    private static void writeLe32(FileOutputStream fos, int v) throws IOException { // 小端整型
        fos.write(v & 0xFF);         // 字节 0
        fos.write((v >> 8) & 0xFF);  // 字节 1
        fos.write((v >> 16) & 0xFF); // 字节 2
        fos.write((v >> 24) & 0xFF); // 字节 3
    }

    /**
     * 转回 BufferedImage（显示、保存都要用）。
     */
    public BufferedImage toBufferedImage() { // 数组转 Java 位图
        BufferedImage img = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB); // 目标
        img.setRGB(0, 0, width, height, pixels, 0, width); // 一次性写入
        return img;                                      // 返回
    }

    /**
     * 转不透明 BufferedImage（JPEG 不支持透明，先垫白底）。
     */
    public BufferedImage toOpaqueImage() { // JPEG 专用
        BufferedImage img = new BufferedImage(width, height, BufferedImage.TYPE_INT_RGB); // 三通道
        Graphics2D g = img.createGraphics();  // 画笔
        g.setColor(new java.awt.Color(255, 255, 255)); // 白底
        g.fillRect(0, 0, width, height);      // 先铺满
        g.drawImage(toBufferedImage(), 0, 0, null); // 再把带透明通道的图画上去
        g.dispose();                          // 收笔
        return img;                           // 返回
    }

    /**
     * 深拷贝。
     */
    public XuBitmap copy() { // 徐某从不共享像素数组
        XuBitmap c = new XuBitmap(width, height); // 新容器
        System.arraycopy(pixels, 0, c.pixels, 0, pixels.length); // 复制
        return c;                                 // 返回
    }

    /**
     * 取像素（越界钳制到边缘，省去大量判断）。
     */
    public int get(int x, int y) { // 安全取像素
        x = XuMath.clampInt(x, 0, width - 1);  // 钳制 x
        y = XuMath.clampInt(y, 0, height - 1); // 钳制 y
        return pixels[y * width + x];          // 行优先下标
    }

    /**
     * 写像素（越界忽略）。
     */
    public void set(int x, int y, int argb) { // 安全写像素
        if (x < 0 || y < 0 || x >= width || y >= height) { // 越界
            return;                                        // 不写
        }
        pixels[y * width + x] = argb;                      // 写入
    }

    /**
     * 双线性采样：坐标可为小数，越界钳制。
     */
    public int sampleBilinear(double x, double y) { // 徐某最常用的采样
        double cx = XuMath.clamp(x, 0.0, width - 1);    // 钳制 x
        double cy = XuMath.clamp(y, 0.0, height - 1);   // 钳制 y
        int x0 = (int) Math.floor(cx);                  // 左上整数坐标
        int y0 = (int) Math.floor(cy);                  // 左上整数坐标
        int x1 = Math.min(x0 + 1, width - 1);           // 右下
        int y1 = Math.min(y0 + 1, height - 1);          // 右下
        double fx = cx - x0;                            // 横向权重
        double fy = cy - y0;                            // 纵向权重
        int p00 = pixels[y0 * width + x0];              // 左上
        int p10 = pixels[y0 * width + x1];              // 右上
        int p01 = pixels[y1 * width + x0];              // 左下
        int p11 = pixels[y1 * width + x1];              // 右下
        int a = channel(p00, p10, p01, p11, fx, fy, 24); // 透明通道
        int r = channel(p00, p10, p01, p11, fx, fy, 16); // 红
        int g = channel(p00, p10, p01, p11, fx, fy, 8);  // 绿
        int b = channel(p00, p10, p01, p11, fx, fy, 0);  // 蓝
        return XuMath.argb(a, r, g, b);                 // 合成
    }

    /**
     * 平滑缩放（双线性），目标尺寸任意，按行并行。
     */
    public XuBitmap resample(int newWidth, int newHeight) { // 缩放
        int w = Math.max(1, newWidth);                      // 宽至少 1
        int h = Math.max(1, newHeight);                     // 高至少 1
        XuBitmap dst = new XuBitmap(w, h);                  // 目标
        double sx = (double) width / w;                     // 横向比例
        double sy = (double) height / h;                    // 纵向比例
        IntStream.range(0, h).parallel().forEach(y -> {     // 徐某按行并行
            double srcY = (y + 0.5) * sy - 0.5;             // 对齐像素中心
            int row = y * w;                                // 目标行起点
            for (int x = 0; x < w; x++) {                   // 逐列
                double srcX = (x + 0.5) * sx - 0.5;         // 对齐像素中心
                dst.pixels[row + x] = sampleBilinear(srcX, srcY); // 采样
            }
        });
        return dst;                                         // 返回
    }

    /**
     * 按长边限制缩放，用于预览加速。
     */
    public XuBitmap fitPreview(int maxEdge) { // 预览缩放
        int longEdge = Math.max(width, height); // 原长边
        if (longEdge <= maxEdge) {              // 已经够小
            return copy();                      // 复制即可
        }
        double scale = (double) maxEdge / longEdge; // 比例
        return resample((int) Math.round(width * scale), (int) Math.round(height * scale)); // 缩放
    }

    /**
     * 90 度旋转，turns 取 0..3。
     */
    public XuBitmap rotateQuarter(int turns) { // 90 度旋转
        int t = ((turns % 4) + 4) % 4;         // 归一到 0..3
        if (t == 0) {                          // 不转
            return copy();                     // 复制
        }
        if (t == 2) {                          // 180 度
            XuBitmap r = new XuBitmap(width, height); // 同尺寸
            for (int y = 0; y < height; y++) {        // 逐行
                for (int x = 0; x < width; x++) {     // 逐列
                    r.pixels[(height - 1 - y) * width + (width - 1 - x)] = pixels[y * width + x]; // 对角翻转
                }
            }
            return r;                          // 返回
        }
        XuBitmap out = new XuBitmap(height, width); // 90/270 宽高互换
        for (int y = 0; y < height; y++) {          // 逐行
            for (int x = 0; x < width; x++) {       // 逐列
                int nx = t == 1 ? height - 1 - y : y; // 顺时针/逆时针 x
                int ny = t == 1 ? x : width - 1 - x;  // 顺时针/逆时针 y
                out.pixels[ny * out.width + nx] = pixels[y * width + x]; // 写入
            }
        }
        return out; // 返回
    }

    /**
     * 水平/垂直翻转。
     */
    public XuBitmap flip(boolean horizontal, boolean vertical) { // 翻转
        XuBitmap r = new XuBitmap(width, height); // 结果
        for (int y = 0; y < height; y++) {        // 逐行
            for (int x = 0; x < width; x++) {     // 逐列
                int nx = horizontal ? width - 1 - x : x;  // 横坐标
                int ny = vertical ? height - 1 - y : y;   // 纵坐标
                r.pixels[ny * width + nx] = pixels[y * width + x]; // 写入
            }
        }
        return r; // 返回
    }

    /**
     * 任意角度旋转：扩画布、透明填充，旋转后自动裁掉透明角。
     */
    public XuBitmap rotateFree(double degrees) { // 自由旋转
        double rad = degrees * XuMath.DEG2RAD;                 // 转弧度
        double cos = Math.cos(rad);                            // 余弦预计算
        double sin = Math.sin(rad);                            // 正弦预计算
        double cw = Math.abs(width * cos) + Math.abs(height * sin); // 包围盒宽
        double ch = Math.abs(width * sin) + Math.abs(height * cos); // 包围盒高
        int nw = Math.max(1, (int) Math.ceil(cw));             // 新宽
        int nh = Math.max(1, (int) Math.ceil(ch));             // 新高
        XuBitmap rotated = new XuBitmap(nw, nh);               // 新画布（默认全透明）
        double cx = (width - 1) / 2.0;                         // 原中心
        double cy = (height - 1) / 2.0;                        // 原中心
        double ncx = (nw - 1) / 2.0;                           // 新中心
        double ncy = (nh - 1) / 2.0;                           // 新中心
        IntStream.range(0, nh).parallel().forEach(y -> {       // 并行逐行
            for (int x = 0; x < nw; x++) {                     // 逐列
                double dx = x - ncx;                           // 相对新中心 x
                double dy = y - ncy;                           // 相对新中心 y
                double sx = dx * cos + dy * sin + cx;          // 逆变换回原图 x
                double sy = -dx * sin + dy * cos + cy;         // 逆变换回原图 y
                if (sx >= 0 && sy >= 0 && sx <= width - 1 && sy <= height - 1) { // 有效区
                    rotated.pixels[y * nw + x] = sampleBilinear(sx, sy); // 采样
                } else {                                       // 外区
                    rotated.pixels[y * nw + x] = 0;            // 透明
                }
            }
        });
        return rotated.trimTransparent();                      // 裁掉透明边
    }

    /**
     * 裁掉全透明边缘（旋转后常见）。
     */
    public XuBitmap trimTransparent() { // 裁透明边
        int minX = width;                                 // 左界
        int minY = height;                                // 上界
        int maxX = -1;                                    // 右界
        int maxY = -1;                                    // 下界
        for (int y = 0; y < height; y++) {                // 逐行
            for (int x = 0; x < width; x++) {             // 逐列
                if (((pixels[y * width + x] >> 24) & 0xFF) > 8) { // 不透明
                    if (x < minX) minX = x;               // 更新左
                    if (x > maxX) maxX = x;               // 更新右
                    if (y < minY) minY = y;               // 更新上
                    if (y > maxY) maxY = y;               // 更新下
                }
            }
        }
        if (maxX < minX || (minX == 0 && minY == 0 && maxX == width - 1 && maxY == height - 1)) { // 无可裁
            return this;                                     // 原样返回
        }
        return crop(minX, minY, maxX - minX + 1, maxY - minY + 1); // 裁剪
    }

    /**
     * 像素级裁剪。
     */
    public XuBitmap crop(int x, int y, int w, int h) { // 裁剪
        w = XuMath.clampInt(w, 1, width);              // 宽
        h = XuMath.clampInt(h, 1, height);             // 高
        x = XuMath.clampInt(x, 0, width - w);          // 左
        y = XuMath.clampInt(y, 0, height - h);         // 上
        XuBitmap r = new XuBitmap(w, h);               // 结果
        for (int j = 0; j < h; j++) {                  // 逐行
            System.arraycopy(pixels, (y + j) * width + x, r.pixels, j * w, w); // 整行复制
        }
        return r;                                      // 返回
    }

    /**
     * 保存为常见格式；quality 只对 JPEG 生效，ICO 走手写写出。
     */
    public void save(String path, String format, int quality) throws IOException { // 保存
        String ext = (format == null ? "png" : format).toLowerCase(); // 统一小写
        if (ext.equals("jpg") || ext.equals("jpeg")) {                // JPEG 要质量参数
            writeJpeg(path, quality);                                 // 专用写出
        } else if (ext.equals("ico")) {                               // ICO 手写
            writeIco(path);                                           // 自定义写出
        } else if (ext.equals("bmp")) {                               // BMP
            ImageIO.write(toOpaqueImage(), "bmp", new File(path));    // 无透明更稳
        } else if (ext.equals("gif")) {                               // GIF
            ImageIO.write(toBufferedImage(), "gif", new File(path));  // 直接写
        } else if (ext.equals("tif") || ext.equals("tiff")) {         // 8 位 TIFF
            ImageIO.write(toBufferedImage(), "TIFF", new File(path)); // JDK 自带 TIFF 编码
        } else {                                                      // 默认 PNG
            ImageIO.write(toBufferedImage(), "png", new File(path));  // 写 PNG
        }
    }

    /**
     * 内部：JPEG 带质量写出。
     */
    private void writeJpeg(String path, int quality) throws IOException { // JPEG 写出
        BufferedImage img = toOpaqueImage();                              // 不透明图
        Iterator<ImageWriter> it = ImageIO.getImageWritersByFormatName("jpeg"); // 找 JPEG 编码器
        if (!it.hasNext()) {                                              // 理论上必有
            throw new IOException("本机 JDK 未提供 JPEG 编码器");         // 报错
        }
        ImageWriter writer = it.next();                                   // 取一个
        ImageWriteParam param = writer.getDefaultWriteParam();            // 参数
        if (param.canWriteCompressed()) {                                 // 支持压缩
            param.setCompressionMode(ImageWriteParam.MODE_EXPLICIT);      // 手动设质量
            param.setCompressionQuality(XuMath.clampInt(quality, 1, 100) / 100.0f); // 1..100 转 0.01..1
        }
        try (FileOutputStream fos = new FileOutputStream(path);           // 文件流
             ImageOutputStream ios = ImageIO.createImageOutputStream(fos)) { // 包装
            writer.setOutput(ios);                                        // 绑定输出
            writer.write(null, new IIOImage(img, null, null), param);     // 写图
        } finally {
            writer.dispose();                                             // 一定要释放
        }
    }

    /**
     * 内部：手写 ICO（单帧、PNG 压缩，最长边 256）。
     */
    private void writeIco(String path) throws IOException { // ICO 写出
        BufferedImage src = toBufferedImage();              // 源图
        double scale = Math.min(1.0, 256.0 / Math.max(width, height)); // 限制到 256
        int iw = Math.max(1, (int) Math.round(width * scale));         // 图标宽
        int ih = Math.max(1, (int) Math.round(height * scale));        // 图标高
        BufferedImage icon = new BufferedImage(iw, ih, BufferedImage.TYPE_INT_ARGB); // 图标画布
        Graphics2D g = icon.createGraphics();               // 画笔
        g.setRenderingHint(RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BILINEAR); // 平滑
        g.drawImage(src, 0, 0, iw, ih, null);               // 缩放绘制
        g.dispose();                                        // 收笔
        java.io.ByteArrayOutputStream pngBytes = new java.io.ByteArrayOutputStream(); // PNG 缓冲
        ImageIO.write(icon, "png", pngBytes);               // 先编码成 PNG
        byte[] png = pngBytes.toByteArray();                // 取出字节
        try (FileOutputStream fos = new FileOutputStream(path)) { // 目标文件
            writeLe16(fos, 0);                              // ICONDIR 保留字
            writeLe16(fos, 1);                              // 类型 1 = 图标
            writeLe16(fos, 1);                              // 只有一个图像
            fos.write(iw >= 256 ? 0 : iw);                  // 宽（256 记 0）
            fos.write(ih >= 256 ? 0 : ih);                  // 高（256 记 0）
            fos.write(0);                                   // 调色板数
            fos.write(0);                                   // 保留
            writeLe16(fos, 1);                              // 色彩平面
            writeLe16(fos, 32);                             // 每像素位数
            writeLe32(fos, png.length);                     // 图像数据长度
            writeLe32(fos, 22);                             // 数据偏移（6 + 16）
            fos.write(png);                                 // PNG 数据
        }
    }

    /**
     * 把一张小图合成到本图指定位置（水印用）。
     */
    public void drawBitmap(XuBitmap src, int x, int y, double opacity) { // 带透明合成
        int globalAlpha = XuMath.clampInt((int) (opacity * 255), 0, 255); // 全局不透明度
        for (int j = 0; j < src.height; j++) {                           // 源逐行
            int ty = y + j;                                              // 目标行
            if (ty < 0 || ty >= height) {                                // 越界
                continue;                                                // 跳过
            }
            for (int i = 0; i < src.width; i++) {                        // 源逐列
                int tx = x + i;                                          // 目标列
                if (tx < 0 || tx >= width) {                             // 越界
                    continue;                                            // 跳过
                }
                int sp = src.pixels[j * src.width + i];                  // 源像素
                int sa = ((sp >> 24) & 0xFF) * globalAlpha / 255;        // 源透明乘全局
                if (sa <= 0) {                                           // 全透明
                    continue;                                            // 跳过
                }
                int dp = pixels[ty * width + tx];                        // 目标像素
                int r = (((sp >> 16) & 0xFF) * sa + ((dp >> 16) & 0xFF) * (255 - sa)) / 255; // over 混合
                int g = (((sp >> 8) & 0xFF) * sa + ((dp >> 8) & 0xFF) * (255 - sa)) / 255;  // over 混合
                int b = (((sp) & 0xFF) * sa + (dp & 0xFF) * (255 - sa)) / 255;              // over 混合
                int da = Math.max((dp >> 24) & 0xFF, sa);                // 目标透明度取大
                pixels[ty * width + tx] = XuMath.argb(da, r, g, b);      // 写回
            }
        }
    }
}
