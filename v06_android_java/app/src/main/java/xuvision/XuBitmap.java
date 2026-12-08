package xuvision; // 徐某把位图容器也安在 xuvision 里，跟参数表做邻居

import android.graphics.Bitmap; // Android 的标准位图
import android.graphics.BitmapFactory; // 通用解码
import android.graphics.Canvas; // 合成与缩放
import android.graphics.Paint; // 画笔
import android.graphics.Rect; // 区域

import java.io.ByteArrayOutputStream; // PNG/JPEG 编码缓冲
import java.io.File; // 文件
import java.io.FileOutputStream; // 文件输出
import java.io.IOException; // IO 异常
import java.io.OutputStream; // 输出接口
import java.util.stream.IntStream; // 徐某用并行流按行压榨多核

/**
 * XuBitmap —— 位图容器（作者：徐某）。
 * 为什么不用 Bitmap 直接算？因为 getPixels/setPixels 每次都要过 JNI，慢得像老牛。
 * 徐某先一次性把像素拷进 int[]，所有算法在数组上飞跑，最后再一次性写回，
 * 这也是本版能在手机上跑全尺寸的原因。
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
    public int[] pixels; // 与 Android ARGB_8888 完全一致

    /**
     * 构造空图（尺寸非法时至少 1×1，避免后续除零）。
     */
    public XuBitmap(int width, int height) { // 构造
        this.width = Math.max(1, width); // 宽至少 1
        this.height = Math.max(1, height); // 高至少 1
        this.pixels = new int[this.width * this.height]; // 分配像素
    } // 构造结束

    /**
     * 从 Android Bitmap 构造（转 32 位 ARGB 并深拷贝）。
     */
    public static XuBitmap fromBitmap(Bitmap bitmap) { // 徐某的入口之一
        if (bitmap == null) { // 空图
            return null; // 返回空
        } // 判断结束
        int w = bitmap.getWidth(); // 宽
        int h = bitmap.getHeight(); // 高
        XuBitmap result = new XuBitmap(w, h); // 结果容器
        bitmap.getPixels(result.pixels, 0, w, 0, 0, w, h); // 一次取完整块
        return result; // 返回
    } // 构造结束

    /**
     * 从文件解码；常规解码失败时尝试 RAW 内嵌最大 JPEG 预览。
     */
    public static XuBitmap fromFile(String path) throws IOException { // 徐某的打开入口
        try { // 徐某先直接解文件
            Bitmap bitmap = BitmapFactory.decodeFile(path); // 交给系统
            if (bitmap != null) { // 解出来了
                return fromBitmap(bitmap); // 转容器
            } // 判断结束
        } catch (RuntimeException ex) { // 常规解码失败
            XuLog.warn("常规文件解码失败，尝试 RAW 兜底：" + ex.getMessage()); // 徐某不急着抛
        } // 异常结束
        XuBitmap raw = XuRaw.tryExtractEmbeddedPreview(path); // 扫描内嵌 JPEG
        if (raw != null) { // 找到就用
            return raw; // 返回
        } // 判断结束
        throw new IOException("无法解码图片：" + path + "（RAW 也未能提取到内嵌 JPEG 预览）"); // 都失败才抛
    } // 打开结束

    /**
     * 从字节数组解码（可直接接 ContentResolver 读出的 RAW）。
     */
    public static XuBitmap fromBytes(byte[] bytes) throws IOException { // 徐某的字节入口
        XuBitmap bitmap = XuRaw.decodeBytes(bytes); // 通用解码 + RAW 兜底
        if (bitmap == null) { // 失败
            throw new IOException("无法解码图片数据（RAW 也未能提取到内嵌 JPEG 预览）"); // 报错
        } // 判断结束
        return bitmap; // 返回
    } // 字节入口结束

    /**
     * 内部：单通道双线性插值。
     */
    private static int channel(int p00, int p10, int p01, int p11, double fx, double fy, int shift) { // 四像素一通道
        double v = (1 - fx) * (1 - fy) * ((p00 >> shift) & 0xFF) // 左上
                + fx * (1 - fy) * ((p10 >> shift) & 0xFF) // 右上
                + (1 - fx) * fy * ((p01 >> shift) & 0xFF) // 左下
                + fx * fy * ((p11 >> shift) & 0xFF); // 右下
        return XuMath.clampInt((int) (v + 0.5), 0, 255); // 四舍五入
    } // 通道结束

    /**
     * 内部：写 TIFF IFD 条目。
     */
    private static void entry(OutputStream out, int tag, int type, long count, long value) throws IOException { // IFD 条目
        writeLe16(out, tag); // 标签
        writeLe16(out, type); // 类型
        writeLe32(out, count); // 数量
        writeLe32(out, value); // 值
    } // 条目结束

    /**
     * 内部：写小端 16 位。
     */
    private static void writeLe16(OutputStream out, long v) throws IOException { // 小端短整
        out.write((int) (v & 0xFF)); // 低字节
        out.write((int) ((v >> 8) & 0xFF)); // 高字节
    } // 16 位结束

    /**
     * 内部：写小端 32 位。
     */
    private static void writeLe32(OutputStream out, long v) throws IOException { // 小端整型
        out.write((int) (v & 0xFF)); // 字节 0
        out.write((int) ((v >> 8) & 0xFF)); // 字节 1
        out.write((int) ((v >> 16) & 0xFF)); // 字节 2
        out.write((int) ((v >> 24) & 0xFF)); // 字节 3
    } // 32 位结束

    /**
     * 转回 Android Bitmap（显示、保存都要用）。
     */
    public Bitmap toBitmap() { // 数组转位图
        Bitmap bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888); // 目标
        bitmap.setPixels(pixels, 0, width, 0, 0, width, height); // 一次性写入
        return bitmap; // 返回
    } // 转位图结束

    /**
     * 转不透明 Bitmap（JPEG 不支持透明，先垫白底）。
     */
    public Bitmap toOpaqueBitmap() { // JPEG 专用
        Bitmap bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888); // 目标
        Canvas canvas = new Canvas(bitmap); // 画布
        canvas.drawColor(0xFFFFFFFF); // 白底
        canvas.drawBitmap(toBitmap(), 0, 0, new Paint(Paint.FILTER_BITMAP_FLAG)); // 再把带透明的图画上去
        return bitmap; // 返回
    } // 不透明结束

    /**
     * 深拷贝。
     */
    public XuBitmap copy() { // 徐某从不共享像素数组
        XuBitmap c = new XuBitmap(width, height); // 新容器
        System.arraycopy(pixels, 0, c.pixels, 0, pixels.length); // 复制
        return c; // 返回
    } // 复制结束

    /**
     * 取像素（越界钳制到边缘，省去大量判断）。
     */
    public int get(int x, int y) { // 安全取像素
        x = XuMath.clampInt(x, 0, width - 1); // 钳制 x
        y = XuMath.clampInt(y, 0, height - 1); // 钳制 y
        return pixels[y * width + x]; // 行优先下标
    } // 取像素结束

    /**
     * 写像素（越界忽略）。
     */
    public void set(int x, int y, int argb) { // 安全写像素
        if (x < 0 || y < 0 || x >= width || y >= height) { // 越界
            return; // 不写
        } // 越界结束
        pixels[y * width + x] = argb; // 写入
    } // 写像素结束

    /**
     * 双线性采样：坐标可为小数，越界钳制。
     */
    public int sampleBilinear(double x, double y) { // 徐某最常用的采样
        double cx = XuMath.clamp(x, 0.0, width - 1); // 钳制 x
        double cy = XuMath.clamp(y, 0.0, height - 1); // 钳制 y
        int x0 = (int) Math.floor(cx); // 左上整数坐标
        int y0 = (int) Math.floor(cy); // 左上整数坐标
        int x1 = Math.min(x0 + 1, width - 1); // 右下
        int y1 = Math.min(y0 + 1, height - 1); // 右下
        double fx = cx - x0; // 横向权重
        double fy = cy - y0; // 纵向权重
        int p00 = pixels[y0 * width + x0]; // 左上
        int p10 = pixels[y0 * width + x1]; // 右上
        int p01 = pixels[y1 * width + x0]; // 左下
        int p11 = pixels[y1 * width + x1]; // 右下
        int a = channel(p00, p10, p01, p11, fx, fy, 24); // 透明通道
        int r = channel(p00, p10, p01, p11, fx, fy, 16); // 红
        int g = channel(p00, p10, p01, p11, fx, fy, 8); // 绿
        int b = channel(p00, p10, p01, p11, fx, fy, 0); // 蓝
        return XuMath.argb(a, r, g, b); // 合成
    } // 采样结束

    /**
     * 平滑缩放（双线性），目标尺寸任意，按行并行。
     */
    public XuBitmap resample(int newWidth, int newHeight) { // 缩放
        int w = Math.max(1, newWidth); // 宽至少 1
        int h = Math.max(1, newHeight); // 高至少 1
        XuBitmap dst = new XuBitmap(w, h); // 目标
        double sx = (double) width / w; // 横向比例
        double sy = (double) height / h; // 纵向比例
        IntStream.range(0, h).parallel().forEach(y -> { // 徐某按行并行
            double srcY = (y + 0.5) * sy - 0.5; // 对齐像素中心
            int row = y * w; // 目标行起点
            for (int x = 0; x < w; x++) { // 逐列
                double srcX = (x + 0.5) * sx - 0.5; // 对齐像素中心
                dst.pixels[row + x] = sampleBilinear(srcX, srcY); // 采样
            } // 逐列结束
        }); // 并行结束
        return dst; // 返回
    } // 缩放结束

    /**
     * 按长边限制缩放，用于预览加速。
     */
    public XuBitmap fitPreview(int maxEdge) { // 预览缩放
        int longEdge = Math.max(width, height); // 原长边
        if (longEdge <= maxEdge) { // 已经够小
            return copy(); // 复制即可
        } // 判断结束
        double scale = (double) maxEdge / longEdge; // 比例
        return resample((int) Math.round(width * scale), (int) Math.round(height * scale)); // 缩放
    } // 预览结束

    /**
     * 90 度旋转，turns 取 0..3。
     */
    public XuBitmap rotateQuarter(int turns) { // 90 度旋转
        int t = ((turns % 4) + 4) % 4; // 归一到 0..3
        if (t == 0) { // 不转
            return copy(); // 复制
        } // 判断结束
        if (t == 2) { // 180 度
            XuBitmap r = new XuBitmap(width, height); // 同尺寸
            for (int y = 0; y < height; y++) { // 逐行
                for (int x = 0; x < width; x++) { // 逐列
                    r.pixels[(height - 1 - y) * width + (width - 1 - x)] = pixels[y * width + x]; // 对角翻转
                } // 逐列结束
            } // 逐行结束
            return r; // 返回
        } // 180 度结束
        XuBitmap out = new XuBitmap(height, width); // 90/270 宽高互换
        for (int y = 0; y < height; y++) { // 逐行
            for (int x = 0; x < width; x++) { // 逐列
                int nx = t == 1 ? height - 1 - y : y; // 顺时针/逆时针 x
                int ny = t == 1 ? x : width - 1 - x; // 顺时针/逆时针 y
                out.pixels[ny * out.width + nx] = pixels[y * width + x]; // 写入
            } // 逐列结束
        } // 逐行结束
        return out; // 返回
    } // 旋转结束

    /**
     * 水平/垂直翻转。
     */
    public XuBitmap flip(boolean horizontal, boolean vertical) { // 翻转
        XuBitmap r = new XuBitmap(width, height); // 结果
        for (int y = 0; y < height; y++) { // 逐行
            for (int x = 0; x < width; x++) { // 逐列
                int nx = horizontal ? width - 1 - x : x; // 横坐标
                int ny = vertical ? height - 1 - y : y; // 纵坐标
                r.pixels[ny * width + nx] = pixels[y * width + x]; // 写入
            } // 逐列结束
        } // 逐行结束
        return r; // 返回
    } // 翻转结束

    /**
     * 任意角度旋转：扩画布、透明填充，旋转后自动裁掉透明角。
     */
    public XuBitmap rotateFree(double degrees) { // 自由旋转
        double rad = degrees * XuMath.DEG2RAD; // 转弧度
        double cos = Math.cos(rad); // 余弦预计算
        double sin = Math.sin(rad); // 正弦预计算
        double cw = Math.abs(width * cos) + Math.abs(height * sin); // 包围盒宽
        double ch = Math.abs(width * sin) + Math.abs(height * cos); // 包围盒高
        int nw = Math.max(1, (int) Math.ceil(cw)); // 新宽
        int nh = Math.max(1, (int) Math.ceil(ch)); // 新高
        XuBitmap rotated = new XuBitmap(nw, nh); // 新画布（默认全透明）
        double cx = (width - 1) / 2.0; // 原中心
        double cy = (height - 1) / 2.0; // 原中心
        double ncx = (nw - 1) / 2.0; // 新中心
        double ncy = (nh - 1) / 2.0; // 新中心
        IntStream.range(0, nh).parallel().forEach(y -> { // 并行逐行
            for (int x = 0; x < nw; x++) { // 逐列
                double dx = x - ncx; // 相对新中心 x
                double dy = y - ncy; // 相对新中心 y
                double sx = dx * cos + dy * sin + cx; // 逆变换回原图 x
                double sy = -dx * sin + dy * cos + cy; // 逆变换回原图 y
                if (sx >= 0 && sy >= 0 && sx <= width - 1 && sy <= height - 1) { // 有效区
                    rotated.pixels[y * nw + x] = sampleBilinear(sx, sy); // 采样
                } else { // 外区
                    rotated.pixels[y * nw + x] = 0; // 透明
                } // 判断结束
            } // 逐列结束
        }); // 并行结束
        return rotated.trimTransparent(); // 裁掉透明边
    } // 自由旋转结束

    /**
     * 裁掉全透明边缘（旋转后常见）。
     */
    public XuBitmap trimTransparent() { // 裁透明边
        int minX = width; // 左界
        int minY = height; // 上界
        int maxX = -1; // 右界
        int maxY = -1; // 下界
        for (int y = 0; y < height; y++) { // 逐行
            for (int x = 0; x < width; x++) { // 逐列
                if (((pixels[y * width + x] >> 24) & 0xFF) > 8) { // 不透明
                    if (x < minX) minX = x; // 更新左
                    if (x > maxX) maxX = x; // 更新右
                    if (y < minY) minY = y; // 更新上
                    if (y > maxY) maxY = y; // 更新下
                } // 判断结束
            } // 逐列结束
        } // 逐行结束
        if (maxX < minX || (minX == 0 && minY == 0 && maxX == width - 1 && maxY == height - 1)) { // 无可裁
            return this; // 原样返回
        } // 判断结束
        return crop(minX, minY, maxX - minX + 1, maxY - minY + 1); // 裁剪
    } // 裁边结束

    /**
     * 像素级裁剪。
     */
    public XuBitmap crop(int x, int y, int w, int h) { // 裁剪
        w = XuMath.clampInt(w, 1, width); // 宽
        h = XuMath.clampInt(h, 1, height); // 高
        x = XuMath.clampInt(x, 0, width - w); // 左
        y = XuMath.clampInt(y, 0, height - h); // 上
        XuBitmap r = new XuBitmap(w, h); // 结果
        for (int j = 0; j < h; j++) { // 逐行
            System.arraycopy(pixels, (y + j) * width + x, r.pixels, j * w, w); // 整行复制
        } // 逐行结束
        return r; // 返回
    } // 裁剪结束

    /**
     * 保存到文件；quality 只对 JPEG 生效。
     */
    public void save(String path, String format, int quality) throws IOException { // 保存
        try (FileOutputStream fos = new FileOutputStream(path)) { // 文件流
            writeTo(fos, format, quality); // 交给通用写出
        } // 流关闭
    } // 保存结束

    /**
     * 写出到输出流，支持 JPG/PNG/BMP/TIF/ICO（不依赖任何第三方库）。
     */
    public void writeTo(OutputStream out, String format, int quality) throws IOException { // 通用写出
        String ext = (format == null ? "png" : format).toLowerCase(); // 统一小写
        if (ext.equals("jpg") || ext.equals("jpeg")) { // JPEG
            ByteArrayOutputStream buffer = new ByteArrayOutputStream(); // 先编码到内存
            toOpaqueBitmap().compress(Bitmap.CompressFormat.JPEG, XuMath.clampInt(quality, 1, 100), buffer); // 系统编码器
            out.write(buffer.toByteArray()); // 写出
        } else if (ext.equals("bmp")) { // BMP
            writeBmp(out); // 手写 24 位
        } else if (ext.equals("tif") || ext.equals("tiff")) { // TIFF
            writeTiff8(out); // 手写 8 位 RGB
        } else if (ext.equals("ico")) { // ICO
            writeIco(out); // 手写单帧
        } else { // 默认 PNG
            ByteArrayOutputStream buffer = new ByteArrayOutputStream(); // 先编码到内存
            toBitmap().compress(Bitmap.CompressFormat.PNG, 100, buffer); // 无损
            out.write(buffer.toByteArray()); // 写出
        } // 分支结束
        out.flush(); // 冲刷
    } // 写出结束

    /**
     * 内部：手写 24 位 BMP（小端）。
     */
    private void writeBmp(OutputStream out) throws IOException { // BMP
        int rowBytes = (width * 3 + 3) & ~3; // 每行按 4 字节对齐
        int dataSize = rowBytes * height; // 数据区
        int fileSize = 54 + dataSize; // 文件头 + 数据
        writeLe16(out, 0x4D42); // 'BM'
        writeLe32(out, fileSize); // 文件大小
        writeLe16(out, 0); // 保留
        writeLe16(out, 0); // 保留
        writeLe32(out, 54); // 数据偏移
        writeLe32(out, 40); // DIB 头大小
        writeLe32(out, width); // 宽
        writeLe32(out, height); // 高（正数：自下而上）
        writeLe16(out, 1); // 平面数
        writeLe16(out, 24); // 每像素位数
        writeLe32(out, 0); // 不压缩
        writeLe32(out, dataSize); // 数据大小
        writeLe32(out, 2835); // 横向 DPI
        writeLe32(out, 2835); // 纵向 DPI
        writeLe32(out, 0); // 调色板
        writeLe32(out, 0); // 重要色
        byte[] pad = new byte[rowBytes - width * 3]; // 行尾填充
        for (int y = height - 1; y >= 0; y--) { // BMP 自下而上
            for (int x = 0; x < width; x++) { // 逐列
                int p = pixels[y * width + x]; // 像素
                out.write(p & 0xFF); // 蓝
                out.write((p >> 8) & 0xFF); // 绿
                out.write((p >> 16) & 0xFF); // 红
            } // 逐列结束
            if (pad.length > 0) out.write(pad); // 行尾对齐
        } // 逐行结束
    } // BMP 结束

    /**
     * 内部：手写 8 位未压缩 RGB TIFF（小端）。
     */
    private void writeTiff8(OutputStream out) throws IOException { // TIFF
        int dataSize = width * height * 3; // RGB 数据
        int entries = 11; // IFD 条目数
        int ifdOffset = 8; // IFD 偏移
        int extraOffset = ifdOffset + 2 + entries * 12 + 4; // 附加数据起点
        int bitsOffset = extraOffset; // BitsPerSample 数组位置
        int stripOffset = bitsOffset + 6; // 像素数据起点
        out.write('I');
        out.write('I'); // 小端标记
        writeLe16(out, 42); // TIFF 魔数
        writeLe32(out, ifdOffset); // IFD 偏移
        writeLe16(out, entries); // 条目数
        entry(out, 256, 4, 1, width); // 宽
        entry(out, 257, 4, 1, height); // 高
        entry(out, 258, 3, 3, bitsOffset); // 每样本位数
        entry(out, 259, 3, 1, 1); // 不压缩
        entry(out, 262, 3, 1, 2); // RGB
        entry(out, 273, 4, 1, stripOffset); // 数据偏移
        entry(out, 277, 3, 1, 3); // 三样本
        entry(out, 278, 4, 1, height); // 每带行数
        entry(out, 279, 4, 1, dataSize); // 数据字节数
        entry(out, 284, 3, 1, 1); // 平面配置
        entry(out, 274, 3, 1, 1); // 方向正常
        writeLe32(out, 0); // 下一个 IFD
        writeLe16(out, 8);
        writeLe16(out, 8);
        writeLe16(out, 8); // 每样本 8 位
        for (int y = 0; y < height; y++) { // 逐行
            for (int x = 0; x < width; x++) { // 逐列
                int p = pixels[y * width + x]; // 像素
                out.write((p >> 16) & 0xFF); // 红
                out.write((p >> 8) & 0xFF); // 绿
                out.write(p & 0xFF); // 蓝
            } // 逐列结束
        } // 逐行结束
    } // TIFF 结束

    /**
     * 内部：手写单帧 ICO（PNG 压缩，最长边 256）。
     */
    private void writeIco(OutputStream out) throws IOException { // ICO
        double scale = Math.min(1.0, 256.0 / Math.max(width, height)); // 限制到 256
        int iw = Math.max(1, (int) Math.round(width * scale)); // 图标宽
        int ih = Math.max(1, (int) Math.round(height * scale)); // 图标高
        XuBitmap icon = (iw == width && ih == height) ? this : resample(iw, ih); // 缩放
        ByteArrayOutputStream pngBytes = new ByteArrayOutputStream(); // PNG 缓冲
        icon.toBitmap().compress(Bitmap.CompressFormat.PNG, 100, pngBytes); // 编码 PNG
        byte[] png = pngBytes.toByteArray(); // 取出字节
        writeLe16(out, 0); // 保留
        writeLe16(out, 1); // 类型 1 = 图标
        writeLe16(out, 1); // 只有一个图像
        out.write(iw >= 256 ? 0 : iw); // 宽
        out.write(ih >= 256 ? 0 : ih); // 高
        out.write(0); // 调色板
        out.write(0); // 保留
        writeLe16(out, 1); // 色彩平面
        writeLe16(out, 32); // 每像素位数
        writeLe32(out, png.length); // 数据长度
        writeLe32(out, 22); // 数据偏移
        out.write(png); // PNG 数据
    } // ICO 结束

    /**
     * 把一张小图合成到本图指定位置（水印用）。
     */
    public void drawBitmap(XuBitmap src, int x, int y, double opacity) { // 带透明合成
        int globalAlpha = XuMath.clampInt((int) (opacity * 255), 0, 255); // 全局不透明度
        for (int j = 0; j < src.height; j++) { // 源逐行
            int ty = y + j; // 目标行
            if (ty < 0 || ty >= height) { // 越界
                continue; // 跳过
            } // 越界结束
            for (int i = 0; i < src.width; i++) { // 源逐列
                int tx = x + i; // 目标列
                if (tx < 0 || tx >= width) { // 越界
                    continue; // 跳过
                } // 越界结束
                int sp = src.pixels[j * src.width + i]; // 源像素
                int sa = ((sp >> 24) & 0xFF) * globalAlpha / 255; // 源透明乘全局
                if (sa <= 0) { // 全透明
                    continue; // 跳过
                } // 判断结束
                int dp = pixels[ty * width + tx]; // 目标像素
                int r = (((sp >> 16) & 0xFF) * sa + ((dp >> 16) & 0xFF) * (255 - sa)) / 255; // over 混合
                int g = (((sp >> 8) & 0xFF) * sa + ((dp >> 8) & 0xFF) * (255 - sa)) / 255; // over 混合
                int b = (((sp) & 0xFF) * sa + (dp & 0xFF) * (255 - sa)) / 255; // over 混合
                int da = Math.max((dp >> 24) & 0xFF, sa); // 目标透明度取大
                pixels[ty * width + tx] = XuMath.argb(da, r, g, b); // 写回
            } // 逐列结束
        } // 逐行结束
    } // 合成结束

    /**
     * 生成一张缩略图 Bitmap，给胶片条/批量列表用。
     */
    public Bitmap thumbnail(int maxEdge) { // 缩略图
        XuBitmap small = fitPreview(maxEdge); // 缩到长边
        return small.toBitmap(); // 转位图
    } // 缩略图结束
} // 徐某合上位图盒子，手上还留着显影液的凉
