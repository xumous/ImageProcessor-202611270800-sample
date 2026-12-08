package xuvision.model; // 徐某把 RAW 兜底放在同一个包里，和位图容器手拉手

import java.awt.image.BufferedImage; // 解出来的图先放这里
import java.io.ByteArrayInputStream; // 内嵌 JPEG 从内存走
import java.io.IOException;          // 读文件可能失败
import java.nio.file.Files;          // 徐某用 Files 一次读全文件
import java.nio.file.Paths;          // 路径
import javax.imageio.ImageIO;        // 用 JDK 自带解码器解 JPEG

/**
 * XuRaw —— RAW 兜底：扫描文件里的内嵌最大 JPEG 预览（作者：徐某）。
 * 为什么这样做：JDK 没有 RAW 解码器，而多数相机在 RAW 里塞了一张全尺寸 JPEG 预览。
 * 徐某用最朴素的办法：找 SOI(FFD8) 与 EOI(FFD9)，取最长的一段，交给 ImageIO 解码。
 * 能出图，且没有第三方依赖，符合“纯 JDK 零依赖”的要求。
 */
public final class XuRaw { // 纯静态工具

    /**
     * 私有构造：不允许 new，徐某把工具箱锁上。
     */
    private XuRaw() {
    }

    /**
     * 尝试从任意文件里提取最大的 JPEG 预览；找不到返回 null。
     * 覆盖绝大多数 ARW/NEF/CR2/DNG/RAF/ORF/RW2/PEF 的内嵌预览。
     */
    public static XuBitmap tryExtractEmbeddedPreview(String path) { // 兜底入口
        try {
            byte[] bytes = Files.readAllBytes(Paths.get(path)); // 整文件读入（RAW 几十 MB，内存可承受）
            int bestStart = -1;     // 最佳 JPEG 起点
            int bestLength = 0;     // 最佳 JPEG 长度
            int i = 0;              // 扫描游标
            while (i < bytes.length - 1) { // 留一位给 i+1
                if ((bytes[i] & 0xFF) == 0xFF && (bytes[i + 1] & 0xFF) == 0xD8) { // 找到 SOI
                    int start = i;                  // 记录起点
                    int j = i + 2;                  // 从 SOI 之后找 EOI
                    while (j < bytes.length - 1) {  // 找结束标记
                        if ((bytes[j] & 0xFF) == 0xFF && (bytes[j + 1] & 0xFF) == 0xD9) { // 找到 EOI
                            int len = j + 2 - start; // 整段长度
                            if (len > bestLength) {  // 更大
                                bestStart = start;   // 更新起点
                                bestLength = len;    // 更新长度
                            }
                            break;                   // 结束本段
                        }
                        j++;                         // 继续
                    }
                    i = Math.max(i + 2, j);          // 跳过本段
                } else {
                    i++;                             // 继续扫描
                }
            }
            if (bestStart < 0 || bestLength < 1024) { // 太小可能是缩略图
                return null;                          // 放弃
            }
            byte[] jpeg = new byte[bestLength];       // 复制出来
            System.arraycopy(bytes, bestStart, jpeg, 0, bestLength); // 复制
            BufferedImage img = ImageIO.read(new ByteArrayInputStream(jpeg)); // 解码
            return img == null ? null : XuBitmap.fromBufferedImage(img);        // 转容器
        } catch (IOException | RuntimeException ex) { // 任何失败都视为没找到
            return null;                              // 交给上层提示
        }
    }
}
