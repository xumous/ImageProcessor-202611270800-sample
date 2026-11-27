package xuvision; // 徐某把 RAW 兜底放在同一个包里，跟位图容器手拉手

import android.graphics.Bitmap; // 徐某先让系统解码器试常规格式
import android.graphics.BitmapFactory; // Android 自带的解码器

import java.io.ByteArrayInputStream; // 内嵌 JPEG 从内存走
import java.io.ByteArrayOutputStream; // 把输入流攒成字节
import java.io.InputStream; // 输入流

/**
 * XuRaw —— RAW 兜底与通用解码（作者：徐某）。
 * Android 没有 LibRaw，但多数相机在 RAW 里塞了一张全尺寸 JPEG 预览。
 * 徐某用最朴素的办法：找 SOI(FFD8) 与 EOI(FFD9)，取最长的一段交给 BitmapFactory，
 * 能出图，且不引入任何第三方原生库。
 */
public final class XuRaw { // 纯静态工具

    /**
     * 私有构造：不允许 new，徐某把工具箱锁上。
     */
    private XuRaw() {
    } // 空构造

    /**
     * 从输入流读全部字节（调用方负责关闭流）。
     */
    public static byte[] readAll(InputStream input) throws Exception { // 徐某的读字节小工
        ByteArrayOutputStream out = new ByteArrayOutputStream(); // 内存缓冲
        byte[] buffer = new byte[64 * 1024]; // 64KB 一次，兼顾内存与速度
        int n; // 每次读到的长度
        while ((n = input.read(buffer)) > 0) { // 一直读到末尾
            out.write(buffer, 0, n); // 写入缓冲
        } // 循环结束
        return out.toByteArray(); // 返回全部字节
    } // 读字节结束

    /**
     * 从任意字节里提取最大的 JPEG 段；找不到返回 null。
     * 覆盖绝大多数 ARW/NEF/CR2/CR3/DNG/RAF/ORF/RW2/PEF 的内嵌预览。
     */
    public static byte[] largestJpeg(byte[] bytes) { // 扫描内嵌 JPEG
        if (bytes == null || bytes.length < 4) { // 太短
            return null; // 放弃
        } // 长度判断结束
        int bestStart = -1; // 最佳 JPEG 起点
        int bestLength = 0; // 最佳 JPEG 长度
        int i = 0; // 扫描游标
        while (i < bytes.length - 1) { // 留一位给 i+1
            if ((bytes[i] & 0xFF) == 0xFF && (bytes[i + 1] & 0xFF) == 0xD8) { // 找到 SOI
                int start = i; // 记录起点
                int j = i + 2; // 从 SOI 之后找 EOI
                while (j < bytes.length - 1) { // 找结束标记
                    if ((bytes[j] & 0xFF) == 0xFF && (bytes[j + 1] & 0xFF) == 0xD9) { // 找到 EOI
                        int len = j + 2 - start; // 整段长度
                        if (len > bestLength) { // 更大
                            bestStart = start; // 更新起点
                            bestLength = len; // 更新长度
                        } // 比较结束
                        break; // 结束本段
                    } // EOI 判断
                    j++; // 继续
                } // 内层循环
                i = Math.max(i + 2, j); // 跳过本段
            } else { // 不是 SOI
                i++; // 继续扫描
            } // SOI 判断
        } // 外层循环
        if (bestStart < 0 || bestLength < 1024) { // 太小可能是缩略图
            return null; // 放弃
        } // 判断结束
        byte[] jpeg = new byte[bestLength]; // 复制出来
        System.arraycopy(bytes, bestStart, jpeg, 0, bestLength); // 复制
        return jpeg; // 返回
    } // 扫描结束

    /**
     * 从字节数组解码；先常规解码，失败再尝试内嵌最大 JPEG。
     */
    public static XuBitmap decodeBytes(byte[] bytes) { // 通用解码
        if (bytes == null || bytes.length == 0) { // 空
            return null; // 返回空
        } // 空判断结束
        try { // 徐某先让系统解码器试一次
            Bitmap bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.length); // 常规格式
            if (bitmap != null) { // 解出来了
                return XuBitmap.fromBitmap(bitmap); // 转容器
            } // 判断结束
        } catch (RuntimeException ex) { // 某些 RAW 会抛异常
            XuLog.warn("常规解码失败，尝试 RAW 内嵌预览：" + ex.getMessage()); // 记一句
        } // 异常结束
        byte[] jpeg = largestJpeg(bytes); // 扫描内嵌 JPEG
        if (jpeg == null) { // 没找到
            return null; // 返回空
        } // 判断结束
        Bitmap bitmap = BitmapFactory.decodeByteArray(jpeg, 0, jpeg.length); // 解码内嵌图
        return bitmap == null ? null : XuBitmap.fromBitmap(bitmap); // 转容器
    } // 解码结束

    /**
     * 兼容旧接口：从文件路径提取内嵌最大 JPEG 预览。
     */
    public static XuBitmap tryExtractEmbeddedPreview(String path) { // 兜底入口
        try { // 徐某用 try 包住文件读取
            byte[] bytes = java.nio.file.Files.readAllBytes(java.nio.file.Paths.get(path)); // 整文件读入
            byte[] jpeg = largestJpeg(bytes); // 找最长 JPEG
            if (jpeg == null) { // 没找到
                return null; // 返回空
            } // 判断结束
            Bitmap bitmap = BitmapFactory.decodeByteArray(jpeg, 0, jpeg.length); // 解码
            return bitmap == null ? null : XuBitmap.fromBitmap(bitmap); // 转容器
        } catch (Exception ex) { // 任何失败都视为没找到
            return null; // 交给上层提示
        } // 异常结束
    } // 兼容接口结束

    /**
     * 从内存字节流解码内嵌 JPEG（给 BitmapFactory 的便捷包装）。
     */
    public static Bitmap decodeStream(byte[] bytes) { // 字节转位图
        if (bytes == null || bytes.length == 0) { // 空
            return null; // 返回空
        } // 判断结束
        return BitmapFactory.decodeStream(new ByteArrayInputStream(bytes)); // 交给系统解码
    } // 结束
} // 徐某合上兜底工具箱
