package xuvision; // 徐某把渲染引擎放在 xuvision 心口的位置，上下游都靠它串起来

import android.graphics.Bitmap;      // 徐某用水印画布时用 Android Bitmap
import android.graphics.Canvas;      // 徐某用 Canvas 画文字与图片水印
import android.graphics.Color;       // 徐某用水印颜色的 ARGB 拼装
import android.graphics.Paint;       // 徐某的画笔：抗锯齿、字号、颜色
import android.graphics.Rect;        // 人脸区域（Android 版）
import android.graphics.Typeface;    // 水印字体

import java.io.BufferedOutputStream; // TIFF 缓冲
import java.io.File;                 // 徐某判断图片水印路径是否存在
import java.io.FileOutputStream;     // TIFF 文件
import java.io.IOException;          // IO 异常
import java.io.OutputStream;         // 输出接口
import java.nio.charset.StandardCharsets; // UTF-8 写 LUT
import java.nio.file.Files;          // 写文件
import java.nio.file.Paths;          // 路径
import java.time.LocalDate;          // 日期
import java.time.LocalTime;          // 时间
import java.time.format.DateTimeFormatter; // 格式化
import java.util.ArrayDeque;         // 人脸连通域 BFS 队列
import java.util.ArrayList;          // 临时列表
import java.util.List;               // 列表接口
import java.util.Locale;             // LUT 小数点格式
import java.util.stream.IntStream;   // 并行

/**
 * XuEngine —— 渲染引擎：参数表 → 最终图像（作者：徐某）。
 * 预览与导出共用同一条流水线，保证“所见即所得”。顺序绝对不能乱：
 * 几何 → 白平衡 → 曝光 → 胶片/空间 → 明暗/曲线 → 颜色 → 细节 → 特效
 * → 视觉工具 → 颗粒 → 水印 → 色彩空间 → 缩放。
 */
public final class XuEngine { // 纯静态引擎

    /**
     * 私有构造。
     */
    private XuEngine() {
    }

    /**
     * 几何变换：90° 旋转、翻转、任意角校正（自动裁透明角）、裁剪。
     */
    public static XuBitmap applyGeometry(XuBitmap source, XuParams p) { // 第一步
        XuBitmap image = source; // 当前图
        if (p.quarterTurns % 4 != 0) { // 需要 90 度旋转
            image = image.rotateQuarter(p.quarterTurns); // 旋转
        }
        if (p.flipH || p.flipV) { // 需要翻转
            image = image.flip(p.flipH, p.flipV); // 翻转
        }
        if (Math.abs(p.straighten) > 1e-6) { // 需要扶正
            image = image.rotateFree(p.straighten); // 自由旋转并裁边
        }
        if (p.cropEnabled) { // 裁剪
            double x = XuMath.clamp(p.cropX, 0, 0.999); // 左
            double y = XuMath.clamp(p.cropY, 0, 0.999); // 上
            double w = XuMath.clamp(p.cropW, 0.001, 1 - x); // 宽
            double h = XuMath.clamp(p.cropH, 0.001, 1 - y); // 高
            int sx = XuMath.clampInt((int) Math.round(x * image.width), 0, image.width - 1); // 像素左
            int sy = XuMath.clampInt((int) Math.round(y * image.height), 0, image.height - 1); // 像素上
            int sw = XuMath.clampInt((int) Math.round(w * image.width), 1, image.width - sx); // 像素宽
            int sh = XuMath.clampInt((int) Math.round(h * image.height), 1, image.height - sy); // 像素高
            image = image.crop(sx, sy, sw, sh); // 裁剪
        }
        return image; // 返回
    }

    /**
     * 明暗/胶片/颜色/细节（Layer 2）。
     */
    public static XuBitmap applyAdjustments(XuBitmap source, XuParams p) { // 第二步
        XuBitmap image = source; // 当前图
        if (p.wbEnabled) { // 白平衡
            image = XuImageOps.applyWhiteBalance(image, p.temperature, p.tint, p.wbShiftR, p.wbShiftG, p.wbShiftB); // 应用
        }
        if (Math.abs(p.exposure) > 1e-6) { // 曝光
            image = XuImageOps.applyExposure(image, p.exposure); // 应用
        }
        image = XuFilm.apply(image, p); // 胶片
        if (p.sceneLatitudeEnabled) { // 宽容度
            image = XuImageOps.sceneLatitude(image, p.sceneHighRoom, p.sceneShadowRoom, p.sceneRolloff); // 应用
        }
        if (p.lensBlur > 0) { // 镜头柔化
            image = XuImageOps.gaussianBlur(image, Math.max(0.4, p.lensBlur * 0.15)); // 应用
        }
        if (p.contrastMaskEnabled) { // 对比遮罩
            image = XuImageOps.contrastMask(image, p.contrastMaskHighlights, p.contrastMaskShadows); // 应用
        }
        if (p.halationEnabled) { // 光晕
            image = XuImageOps.halation(image, p.halationAmount, p.halationScale, p.halationProtect); // 应用
        }
        if (p.glareEnabled) { // 眩光
            image = XuImageOps.glare(image, p.glareAmount, p.glareThreshold); // 应用
        }
        if (p.diffusionEnabled) { // 柔光镜
            image = XuImageOps.diffusion(image, p.diffusionType, p.diffusionStrength); // 应用
        }
        image = XuImageOps.applyBrightnessContrast(image, p.brightness, p.contrast); // 亮度对比
        image = XuImageOps.applyHighlightsShadows(image, p.highlights, p.shadows);   // 高光阴影
        if (Math.abs(p.blackPoint) > 1e-6 || Math.abs(p.whitePoint - 1) > 1e-6
                || Math.abs(p.gamma - 1) > 1e-6 || Math.abs(p.whites) > 1e-6 || Math.abs(p.blacks) > 1e-6
                || p.curve.enabled) { // 需要合成 LUT
            int[] baseLut = new int[256]; // 基础映射
            for (int i = 0; i < 256; i++) { // 构建
                double v = i / 255.0; // 归一
                v = (v - p.blackPoint) / Math.max(1e-4, p.whitePoint - p.blackPoint); // 黑白场
                v = XuMath.clamp(v, 0, 1); // 钳制
                v += (p.whites / 100.0) * 0.35 * v * v * v; // 白色色阶
                v += (p.blacks / 100.0) * 0.35 * (1 - v) * (1 - v) * (1 - v); // 黑色色阶
                v = XuMath.clamp(v, 0, 1); // 再钳制
                if (Math.abs(p.gamma - 1) > 1e-6) { // 伽马
                    v = Math.pow(v, 1.0 / Math.max(0.05, p.gamma)); // 幂
                }
                baseLut[i] = XuMath.unitToByte(v); // 写表
            }
            int[] redLut;   // 红表
            int[] greenLut; // 绿表
            int[] blueLut;  // 蓝表
            if (p.curve.enabled) { // 曲线启用
                int[] master = XuParams.buildCurveLut(p.curve.rgb); // 主曲线
                int[] red = XuParams.buildCurveLut(p.curve.red);    // 红曲线
                int[] green = XuParams.buildCurveLut(p.curve.green);// 绿曲线
                int[] blue = XuParams.buildCurveLut(p.curve.blue);  // 蓝曲线
                redLut = new int[256];
                greenLut = new int[256];
                blueLut = new int[256]; // 组合结果
                for (int i = 0; i < 256; i++) { // 组合
                    // 必须先写临时数组，原地上覆盖会让曲线被反复套用（原作踩过的坑）。
                    redLut[i] = red[master[baseLut[i]]];   // 红
                    greenLut[i] = green[master[baseLut[i]]]; // 绿
                    blueLut[i] = blue[master[baseLut[i]]]; // 蓝
                }
            } else { // 不启用曲线
                redLut = baseLut.clone();
                greenLut = baseLut.clone();
                blueLut = baseLut.clone(); // 三表相同
            }
            image = XuImageOps.applyChannelLuts(image, redLut, greenLut, blueLut); // 应用
        }
        image = XuImageOps.applyColorAdjust(image, p.saturation, p.vibrance, p.hueShift); // 饱和/色相
        boolean anyHsl = false; // 是否有 HSL 调整
        for (int i = 0; i < 8; i++) { // 检查八区
            if (Math.abs(p.hsl[i].hue) > 1e-6 || Math.abs(p.hsl[i].saturation) > 1e-6 || Math.abs(p.hsl[i].luminance) > 1e-6) {
                anyHsl = true; // 有调整
            }
        }
        if (anyHsl) { // 有调整才跑
            double[] hue = new double[8]; // 色相
            double[] sat = new double[8]; // 饱和
            double[] lum = new double[8]; // 明度
            for (int i = 0; i < 8; i++) { // 拷贝
                hue[i] = p.hsl[i].hue;
                sat[i] = p.hsl[i].saturation;
                lum[i] = p.hsl[i].luminance; // 三值
            }
            image = XuImageOps.applyHslBands(image, hue, sat, lum); // 应用
        }
        double balanceSum = 0; // 颜色平衡是否非零
        for (double v : p.colorBalanceShadow) {
            balanceSum += Math.abs(v);
        } // 阴影
        for (double v : p.colorBalanceMid) {
            balanceSum += Math.abs(v);
        }    // 中间调
        for (double v : p.colorBalanceHigh) {
            balanceSum += Math.abs(v);
        }   // 高光
        if (balanceSum > 1e-6) { // 非零
            image = XuImageOps.applyColorBalance(image, p.colorBalanceShadow, p.colorBalanceMid, p.colorBalanceHigh); // 应用
        }
        if (p.splitToneEnabled) { // 分离色调
            image = XuImageOps.applySplitTone(image, p.splitShadowHue, p.splitShadowSat, p.splitHighlightHue, p.splitHighlightSat, p.splitBalance); // 应用
        }
        if (Math.abs(p.dehaze) > 1e-6) { // 去雾
            image = XuImageOps.dehaze(image, p.dehaze); // 应用
        }
        if (Math.abs(p.clarity) > 1e-6) { // 清晰度
            image = XuImageOps.clarity(image, p.clarity, Math.max(3, Math.min(image.width, image.height) / 60)); // 应用
        }
        if (Math.abs(p.texture) > 1e-6) { // 纹理
            image = XuImageOps.unsharpMask(image, 1.2, p.texture / 100.0, 0); // 应用
        }
        if (p.sharpenAmount > 0) { // 锐化
            image = XuImageOps.unsharpMask(image, p.sharpenRadius, p.sharpenAmount / 100.0 * 1.5, p.sharpenThreshold); // 应用
        }
        if (p.denoiseLuma > 0 || p.denoiseChroma > 0) { // 降噪
            image = XuImageOps.denoise(image, p.denoiseLuma, p.denoiseChroma); // 应用
        }
        if (p.vignetteEnabled) { // 暗角
            image = XuImageOps.vignette(image, p.vignetteAmount, p.vignetteMidpoint, p.vignetteFeather); // 应用
        }
        return image; // 返回
    }

    /**
     * 内置特效分发。
     */
    public static XuBitmap applyEffects(XuBitmap source, XuParams p) { // 第三步
        if (p.effectType == XuParams.EFFECT_NONE) { // 无特效
            return source; // 原样
        }
        double amount = XuMath.clamp(p.effectAmount, 0, 100) / 100.0; // 强度
        switch (p.effectType) { // 分派
            case XuParams.EFFECT_BLUR: // 高斯
                return XuImageOps.gaussianBlur(source, Math.max(0.5, p.effectRadius * amount * 3.0)); // 应用
            case XuParams.EFFECT_MOTION: // 动感
                return XuImageOps.motionBlur(source, p.effectAngle, (int) Math.max(2.0, p.effectRadius * amount * 4.0)); // 应用
            case XuParams.EFFECT_RADIAL: // 径向
                return XuImageOps.radialBlur(source, (int) p.effectAmount); // 应用
            case XuParams.EFFECT_PIXELATE: // 像素
                return XuImageOps.pixelate(source, (int) Math.max(2.0, p.pixelSize)); // 应用
            case XuParams.EFFECT_POSTERIZE: // 色调分离
                return XuImageOps.posterize(source, p.posterizeLevels); // 应用
            case XuParams.EFFECT_PSEUDO: // 伪彩
                return XuImageOps.pseudoColor(source); // 应用
            case XuParams.EFFECT_SOBEL: // 边缘
                return p.sobelOverlay ? XuImageOps.sobelOverlay(source, p.thresholdValue, 0.85) : XuImageOps.sobel(source); // 应用
            case XuParams.EFFECT_THRESHOLD: // 二值
                return p.thresholdAdaptive ? XuImageOps.thresholdAdaptive(source, null) : XuImageOps.thresholdFixed(source, p.thresholdValue); // 应用
            case XuParams.EFFECT_EMBOSS: // 浮雕
                return XuImageOps.emboss(source); // 应用
            case XuParams.EFFECT_SOFTGLOW: // 柔光
                return XuImageOps.softGlow(source, p.softGlowThreshold, p.effectAmount, Math.max(2.0, p.effectRadius)); // 应用
            case XuParams.EFFECT_DUOTONE: // 双色调
                return XuImageOps.duotone(source, p.duotoneShadow, p.duotoneHighlight); // 应用
            case XuParams.EFFECT_SKETCH: // 素描
                return XuImageOps.sketch(source); // 应用
            case XuParams.EFFECT_INVERT: // 反色
                return XuImageOps.invert(source); // 应用
            default: // 其它
                return source; // 原样
        }
    }

    /**
     * 视觉工具：灰度、均值、伽马、函数变换、人脸增强；faceOut[0] 回传人脸区域。
     */
    public static XuBitmap applyCvTools(XuBitmap source, XuParams p, Rect[] faceOut) { // 第四步
        faceOut[0] = null; // 默认无人脸
        XuBitmap image = source; // 当前图
        Rect face = null; // 人脸先于灰度检测，否则肤色被抹掉
        if (p.faceDetectEnabled || p.faceEnhance) { // 需要人脸
            face = detectLargestFace(source); // 在彩色原图上检测
            faceOut[0] = face; // 回传
        } // 判断结束
        if (!p.cvEnabled) { // 未启用 CV
            if (p.faceEnhance && face != null && face.width() > 4 && face.height() > 4) { // 只做人脸增强
                XuBitmap region = image.crop(face.left, face.top, face.width(), face.height()); // 抠脸
                region = XuImageOps.denoise(region, 28, 18); // 轻柔降噪
                region = XuImageOps.softGlow(region, 45, 18, Math.max(2.0, face.width() / 30.0)); // 柔光
                doubleBlend(image, region, face.left, face.top, 0.85); // 85% 混回
            } // 判断结束
            return image; // 原样返回
        } // 判断结束
        if (p.cvUseGray) { // 灰度
            image = XuImageOps.toGrayscale(image, p.grayWeightR, p.grayWeightG, p.grayWeightB); // 应用
        }
        if (p.meanRadius > 0) { // 均值
            image = XuImageOps.meanFilter(image, p.meanRadius); // 应用
        }
        if (Math.abs(p.cvGamma - 1) > 1e-6) { // 伽马
            image = XuImageOps.applyGamma(image, p.cvGamma); // 应用
        }
        switch (p.cvToneFunction) { // 函数变换
            case XuParams.TONE_LOG: // 对数
                image = XuImageOps.toneLog(image, Math.max(0.01, p.cvToneParam / 100.0)); // 应用
                break; // 结束
            case XuParams.TONE_NEGATIVE: // 反色
                image = XuImageOps.invert(image); // 应用
                break; // 结束
            case XuParams.TONE_STRETCH: // 分段拉伸
                image = XuImageOps.contrastStretch(image, p.cvToneParam); // 应用
                break; // 结束
            case XuParams.TONE_POSTERIZE: // 色调分离
                image = XuImageOps.posterize(image, Math.max(2, p.cvToneParam / 10)); // 应用
                break; // 结束
            case XuParams.TONE_PSEUDO: // 伪彩色
                image = XuImageOps.pseudoColor(image); // 应用
                break; // 结束
            default: // 其它
                break; // 不处理
        }
        if (p.faceEnhance && face != null && face.width() > 4 && face.height() > 4) { // 人脸增强
            XuBitmap region = image.crop(face.left, face.top, face.width(), face.height()); // 抠脸
            region = XuImageOps.denoise(region, 28, 18); // 轻柔降噪
            region = XuImageOps.softGlow(region, 45, 18, Math.max(2.0, face.width() / 30.0)); // 柔光
            doubleBlend(image, region, face.left, face.top, 0.85); // 85% 混回
        } // 判断结束
        return image; // 返回
    }

    /**
     * 内部：把处理过的人脸区域按比例混回原图。
     */
    private static void doubleBlend(XuBitmap dst, XuBitmap patch, int ox, int oy, double opacity) { // 区域混合
        int w = dst.width; // 目标宽
        IntStream.range(0, patch.height).parallel().forEach(y -> { // 并行
            int ty = oy + y; // 目标行
            if (ty < 0 || ty >= dst.height) { // 越界
                return; // 跳过
            }
            for (int x = 0; x < patch.width; x++) { // 逐列
                int tx = ox + x; // 目标列
                if (tx < 0 || tx >= dst.width) { // 越界
                    continue; // 跳过
                }
                int pp = patch.pixels[y * patch.width + x]; // 补丁像素
                int dp = dst.pixels[ty * w + tx]; // 目标像素
                int r = (int) (((pp >> 16) & 0xFF) * opacity + ((dp >> 16) & 0xFF) * (1 - opacity)); // 红
                int g = (int) (((pp >> 8) & 0xFF) * opacity + ((dp >> 8) & 0xFF) * (1 - opacity));  // 绿
                int b = (int) ((pp & 0xFF) * opacity + (dp & 0xFF) * (1 - opacity));                // 蓝
                dst.pixels[ty * w + tx] = XuMath.argb((dp >> 24) & 0xFF, r, g, b); // 写回
            }
        });
    }

    /**
     * 纯手写人脸定位：缩小图 → 肤色掩膜 → 连通域 → 按面积与长宽比打分。
     * 不追求识别率，只求在常见人像上稳定给出一个可信区域。
     */
    public static Rect detectLargestFace(XuBitmap image) { // 人脸定位
        int sw = Math.min(160, image.width);  // 缩略宽
        int sh = Math.min(160, image.height); // 缩略高
        XuBitmap small = image.resample(sw, sh); // 缩小
        boolean[] mask = new boolean[sw * sh]; // 肤色掩膜
        for (int y = 0; y < sh; y++) { // 逐行
            for (int x = 0; x < sw; x++) { // 逐列
                int p = small.pixels[y * sw + x]; // 像素
                double r = (p >> 16) & 0xFF; // 红
                double g = (p >> 8) & 0xFF;  // 绿
                double b = p & 0xFF;         // 蓝
                double cb = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b; // YCbCr 蓝差
                double cr = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b; // YCbCr 红差
                mask[y * sw + x] = cb >= 77 && cb <= 127 && cr >= 133 && cr <= 173 && r > 60 && g > 30; // 肤色
            }
        }
        boolean[] visited = new boolean[sw * sh]; // 访问标记
        int bestArea = 0; // 最佳面积
        int bx = 0, by = 0, bw = 0, bh = 0; // 最佳框
        ArrayDeque<Integer> queue = new ArrayDeque<>(); // BFS 队列
        for (int i = 0; i < mask.length; i++) { // 遍历像素
            if (!mask[i] || visited[i]) { // 跳过
                continue; // 继续
            }
            queue.clear();
            queue.add(i);
            visited[i] = true; // 起点
            int minX = sw, minY = sh, maxX = 0, maxY = 0, area = 0; // 统计
            while (!queue.isEmpty()) { // BFS
                int cur = queue.poll(); // 取出
                int cx = cur % sw; // x
                int cy = cur / sw; // y
                area++; // 面积
                minX = Math.min(minX, cx);
                maxX = Math.max(maxX, cx); // 横向
                minY = Math.min(minY, cy);
                maxY = Math.max(maxY, cy); // 纵向
                for (int dy = -1; dy <= 1; dy++) { // 8 邻域
                    for (int dx = -1; dx <= 1; dx++) { // 8 邻域
                        int nx = cx + dx; // 邻域 x
                        int ny = cy + dy; // 邻域 y
                        if (nx < 0 || ny < 0 || nx >= sw || ny >= sh) { // 越界
                            continue; // 跳过
                        }
                        int ni = ny * sw + nx; // 邻域下标
                        if (mask[ni] && !visited[ni]) { // 未访问的肤色
                            visited[ni] = true; // 标记
                            queue.add(ni); // 入队
                        }
                    }
                }
            }
            int ww = maxX - minX + 1; // 宽
            int hh = maxY - minY + 1; // 高
            double aspect = (double) ww / Math.max(1, hh); // 长宽比
            if (area > bestArea && area > 40 && aspect > 0.45 && aspect < 1.3 && hh >= ww * 0.7) { // 人脸大致比例
                bestArea = area;
                bx = minX;
                by = minY;
                bw = ww;
                bh = hh; // 记录最佳
            }
        }
        if (bestArea == 0) { // 没找到
            return null; // 返回空
        }
        int scaleX = Math.max(1, image.width / sw); // 横向放大
        int scaleY = Math.max(1, image.height / sh); // 纵向放大
        int fx = bx * scaleX; // 原图 x
        int fy = by * scaleY; // 原图 y
        int fw = bw * scaleX; // 原图宽
        int fh = bh * scaleY; // 原图高
        fx = XuMath.clampInt(fx - fw / 10, 0, image.width - 1); // 左扩
        fy = XuMath.clampInt(fy - fh / 10, 0, image.height - 1); // 上扩
        fw = XuMath.clampInt(fw + fw / 5, 1, image.width - fx);   // 右扩
        fh = XuMath.clampInt(fh + fh / 5, 1, image.height - fy); // 下扩
        return new Rect(fx, fy, fx + fw, fy + fh); // 返回（Android Rect 是左右上下）
    }

    /**
     * 水印：文字或图片，九宫格/平铺，旋转、边距、透明度。
     */
    public static XuBitmap applyWatermark(XuBitmap source, XuParams p) { // 水印
        if (!p.wmEnabled) { // 未启用
            return source; // 原样
        }
        boolean hasText = p.wmText != null && !p.wmText.trim().isEmpty(); // 有文字
        XuBitmap wmImage = null; // 图片水印
        if (p.wmImagePath != null && !p.wmImagePath.isEmpty() && new File(p.wmImagePath).exists()) { // 路径存在
            try { // 徐某用 try 兜住坏图
                wmImage = XuBitmap.fromFile(p.wmImagePath); // 读取
            } catch (IOException ex) { // 读失败
                wmImage = null; // 失败当没有
            } // 异常结束
        } // 判断结束
        if (!hasText && wmImage == null) { // 没内容
            return source; // 原样
        } // 判断结束
        int w = source.width; // 宽
        int h = source.height; // 高
        int shortEdge = Math.max(1, Math.min(w, h)); // 短边
        int margin = (int) (p.wmMargin / 100.0 * shortEdge); // 边距
        double opacity = XuMath.clamp(p.wmOpacity / 100.0, 0, 1); // 不透明度
        Bitmap bmp = source.toBitmap().copy(Bitmap.Config.ARGB_8888, true); // 转可写 Android 位图
        Canvas g = new Canvas(bmp); // 徐某的画笔换成了 Canvas
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG); // 抗锯齿 + 平滑缩放
        paint.setSubpixelText(true); // 徐某让文字边缘更细腻
        if (hasText) { // 文字水印
            int pixel = Math.max(6, (int) (shortEdge * p.wmSize / 100.0)); // 字号
            paint.setTextSize(pixel); // 设置字号
            paint.setTypeface(Typeface.create(p.wmFontFamily, Typeface.BOLD)); // 字体（找不到会自动回退）
            int alpha = XuMath.clampInt((int) (255 * opacity * (((p.wmColor >> 24) & 0xFF) / 255.0)), 0, 255); // alpha
            paint.setColor(Color.argb(alpha, (p.wmColor >> 16) & 0xFF, (p.wmColor >> 8) & 0xFF, p.wmColor & 0xFF)); // 颜色
            Paint.FontMetrics fm = paint.getFontMetrics(); // 文字量尺（ascent 为负）
            float tw = paint.measureText(p.wmText); // 文字宽
            float th = fm.descent - fm.ascent; // 文字高
            if (p.wmTile) { // 平铺
                int stepX = (int) tw + shortEdge / 18; // 水平间距
                int stepY = (int) th * 3; // 垂直间距
                int span = (int) Math.sqrt((double) w * w + (double) h * h); // 对角线
                g.save(); // 保存画布状态
                g.translate(w / 2f, h / 2f); // 移到中心
                g.rotate((float) p.wmRotation); // 旋转（Canvas 用角度）
                for (int yy = -span; yy <= span; yy += stepY) { // 逐行
                    for (int xx = -span; xx <= span; xx += stepX) { // 逐列
                        g.drawText(p.wmText, xx, yy - fm.ascent, paint); // 绘制（baseline 在顶端下方）
                    } // 逐列结束
                } // 逐行结束
                g.restore(); // 恢复画布
            } else { // 单点
                int x = margin; // 初始左
                int y = margin; // 初始上
                int pos = p.wmPosition; // 位置
                if (pos == 1 || pos == 4 || pos == 7) { // 居中列
                    x = (int) ((w - tw) / 2); // 居中
                } else if (pos == 2 || pos == 5 || pos == 8) { // 靠右
                    x = (int) (w - tw - margin); // 靠右
                } // 横向结束
                if (pos == 3 || pos == 4 || pos == 5) { // 居中行
                    y = (int) ((h - th) / 2); // 居中
                } else if (pos == 6 || pos == 7 || pos == 8) { // 靠下
                    y = (int) (h - th - margin); // 靠下
                } // 纵向结束
                g.save(); // 保存画布
                g.translate(x + tw / 2f, y + th / 2f); // 移到文字中心
                g.rotate((float) p.wmRotation); // 旋转
                g.drawText(p.wmText, -tw / 2f, th / 2f - fm.descent, paint); // 绘制
                g.restore(); // 恢复画布
            } // 平铺分支结束
        } // 文字结束
        if (wmImage != null) { // 图片水印
            int targetW = Math.max(8, (int) (w * p.wmImageScale / 100.0)); // 目标宽
            int targetH = Math.max(1, (int) ((double) wmImage.height * targetW / wmImage.width)); // 目标高
            XuBitmap scaled = wmImage.resample(targetW, targetH); // 缩放
            int x = margin; // 初始左
            int y = margin; // 初始上
            int pos = p.wmPosition; // 位置
            if (pos == 1 || pos == 4 || pos == 7) { // 居中列
                x = (w - targetW) / 2; // 居中
            } else if (pos == 2 || pos == 5 || pos == 8) { // 靠右
                x = w - targetW - margin; // 靠右
            } // 横向结束
            if (pos == 3 || pos == 4 || pos == 5) { // 居中行
                y = (h - targetH) / 2; // 居中
            } else if (pos == 6 || pos == 7 || pos == 8) { // 靠下
                y = h - targetH - margin; // 靠下
            } // 纵向结束
            paint.setAlpha(XuMath.clampInt((int) (opacity * 255), 0, 255)); // 全局透明度
            g.drawBitmap(scaled.toBitmap(), x, y, paint); // 绘制
        } // 图片水印结束
        return XuBitmap.fromBitmap(bmp); // 转回容器
    }

    /**
     * 完整流水线（预览与导出共用）。
     */
    public static RenderResult renderPipeline(XuBitmap source, XuParams p) { // 总管线
        RenderResult result = new RenderResult(); // 结果包
        XuBitmap image = applyGeometry(source, p); // 1 几何
        image = applyAdjustments(image, p);        // 2 明暗/胶片/颜色/细节
        image = applyEffects(image, p);            // 3 特效
        Rect[] face = new Rect[1];       // 人脸占位
        image = applyCvTools(image, p, face);      // 4 视觉工具
        result.face = face[0];                     // 记录人脸
        if (p.grainEnabled) {                      // 5 颗粒
            image = XuImageOps.filmGrain(image, p.grainAmount, p.grainSize, p.grainRoughness, p.grainColor); // 应用
        }
        image = applyWatermark(image, p);          // 6 水印
        if (p.colorSpace != null && !p.colorSpace.isEmpty() && !p.colorSpace.equalsIgnoreCase("sRGB")) { // 7 色彩空间
            image = XuImageOps.convertColorSpace(image, p.colorSpace); // 转换
        }
        if (p.resizeEnabled) { // 8 缩放
            int tw = p.resizeWidth; // 目标宽
            int th = p.resizeHeight; // 目标高
            if (p.resizeKeepAspect) { // 保持比例
                if (tw > 0 && th <= 0) { // 只给宽
                    th = (int) ((double) image.height * tw / image.width); // 按宽算高
                } else if (th > 0 && tw <= 0) { // 只给高
                    tw = (int) ((double) image.width * th / image.height); // 按高算宽
                } else if (tw > 0 && th > 0) { // 都给了
                    th = (int) ((double) image.height * tw / image.width); // 以宽为准
                }
            }
            if (tw > 0 || th > 0) { // 有目标
                if (tw <= 0) {
                    tw = image.width;
                } // 补宽
                if (th <= 0) {
                    th = image.height;
                } // 补高
                image = image.resample(tw, th); // 缩放
            }
        }
        result.image = image; // 存图
        return result; // 返回
    }

    /**
     * 导出 33³ .cube LUT：只烘焙逐像素色彩变换，不烘焙空间效果。
     */
    public static boolean exportCubeLut(XuParams p, String path, int size, String[] error) { // LUT 烘焙
        error[0] = null; // 默认无错
        int n = XuMath.clampInt(size, 2, 64); // LUT 边长
        XuBitmap grid = new XuBitmap(n * n, n); // 网格图
        for (int b = 0; b < n; b++) { // 蓝
            for (int gg = 0; gg < n; gg++) { // 绿
                for (int r = 0; r < n; r++) { // 红
                    int vr = (int) Math.round(255.0 * r / (n - 1)); // 红
                    int vg = (int) Math.round(255.0 * gg / (n - 1)); // 绿
                    int vb = (int) Math.round(255.0 * b / (n - 1)); // 蓝
                    grid.pixels[gg * (n * n) + b * n + r] = XuMath.argb(255, vr, vg, vb); // 写入
                }
            }
        }
        XuParams q = p.clone(); // 只保留逐像素参数
        q.quarterTurns = 0;
        q.straighten = 0;
        q.flipH = false;
        q.flipV = false;
        q.cropEnabled = false; // 清几何
        q.resizeEnabled = false;
        q.grainEnabled = false;
        q.halationEnabled = false;
        q.glareEnabled = false; // 清空间
        q.diffusionEnabled = false;
        q.contrastMaskEnabled = false;
        q.sceneLatitudeEnabled = false; // 清空间
        q.vignetteEnabled = false;
        q.lensBlur = 0;
        q.sharpenAmount = 0;
        q.denoiseLuma = 0;
        q.denoiseChroma = 0; // 清细节
        q.clarity = 0;
        q.texture = 0;
        q.dehaze = 0;
        q.wmEnabled = false;
        q.effectType = XuParams.EFFECT_NONE; // 清特效
        q.cvEnabled = false;
        q.colorSpace = "sRGB"; // 清 CV 与空间
        XuBitmap rendered = renderPipeline(grid, q).image; // 跑管线
        try {
            StringBuilder sb = new StringBuilder(); // 文本
            sb.append("TITLE \"XuVision Studio LUT\"\n"); // 标题
            sb.append("LUT_3D_SIZE ").append(n).append('\n'); // 尺寸
            sb.append("DOMAIN_MIN 0.0 0.0 0.0\n"); // 输入下限
            sb.append("DOMAIN_MAX 1.0 1.0 1.0\n"); // 输入上限
            for (int b = 0; b < n; b++) { // 蓝
                for (int gg = 0; gg < n; gg++) { // 绿
                    for (int r = 0; r < n; r++) { // 红
                        int pix = rendered.pixels[gg * (n * n) + b * n + r]; // 结果
                        sb.append(String.format(Locale.ROOT, "%.6f %.6f %.6f\n",
                                ((pix >> 16) & 0xFF) / 255.0, // 红
                                ((pix >> 8) & 0xFF) / 255.0,  // 绿
                                (pix & 0xFF) / 255.0));       // 蓝
                    }
                }
            }
            Files.write(Paths.get(path), sb.toString().getBytes(StandardCharsets.UTF_8)); // 写文件
            return true; // 成功
        } catch (IOException ex) { // 失败
            error[0] = ex.getMessage(); // 记错
            return false; // 失败
        }
    }

    /**
     * 手写 16 位未压缩 RGB TIFF（小端），保证导出不依赖第三方库。
     */
    public static void saveTiff16(XuBitmap image, String path) throws IOException { // 16 位 TIFF
        int w = image.width; // 宽
        int h = image.height; // 高
        int dataSize = w * h * 3 * 2; // 数据字节数
        int entries = 11; // IFD 条目数
        int ifdOffset = 8; // IFD 偏移
        int extraOffset = ifdOffset + 2 + entries * 12 + 4; // 附加数据起点
        int bitsOffset = extraOffset; // BitsPerSample 数组位置（6 字节）
        int stripOffset = bitsOffset + 6; // 像素数据起点
        try (OutputStream raw = new BufferedOutputStream(new FileOutputStream(path))) { // 文件流
            raw.write('I');
            raw.write('I'); // 小端标记
            writeLe16(raw, 42);             // TIFF 魔数
            writeLe32(raw, ifdOffset);      // IFD 偏移
            writeLe16(raw, entries);        // 条目数
            entry(raw, 256, 4, 1, w);       // 宽
            entry(raw, 257, 4, 1, h);       // 高
            entry(raw, 258, 3, 3, bitsOffset); // 每样本位数（3 个 SHORT）
            entry(raw, 259, 3, 1, 1);       // 不压缩
            entry(raw, 262, 3, 1, 2);       // RGB
            entry(raw, 273, 4, 1, stripOffset); // 数据偏移
            entry(raw, 277, 3, 1, 3);       // 三样本
            entry(raw, 278, 4, 1, h);       // 每带行数
            entry(raw, 279, 4, 1, dataSize); // 数据字节数
            entry(raw, 284, 3, 1, 1);       // 平面配置
            entry(raw, 274, 3, 1, 1);       // 方向正常
            writeLe32(raw, 0);              // 下一个 IFD
            writeLe16(raw, 16);
            writeLe16(raw, 16);
            writeLe16(raw, 16); // BitsPerSample
            for (int y = 0; y < h; y++) { // 逐行
                for (int x = 0; x < w; x++) { // 逐列
                    int p = image.pixels[y * w + x]; // 像素
                    writeLe16(raw, ((p >> 16) & 0xFF) * 257); // 红，8 位扩 16 位
                    writeLe16(raw, ((p >> 8) & 0xFF) * 257);  // 绿
                    writeLe16(raw, (p & 0xFF) * 257);         // 蓝
                }
            }
        }
    }

    /**
     * 内部：写一个 IFD 条目（tag, type, count, value）。
     */
    private static void entry(OutputStream out, int tag, int type, long count, long value) throws IOException { // IFD 条目
        writeLe16(out, tag);      // 标签
        writeLe16(out, type);     // 类型
        writeLe32(out, count);    // 数量
        writeLe32(out, value);    // 值
    }

    /**
     * 内部：写小端 16 位。
     */
    private static void writeLe16(OutputStream out, long v) throws IOException { // 小端短整
        out.write((int) (v & 0xFF));         // 低字节
        out.write((int) ((v >> 8) & 0xFF));  // 高字节
    }

    /**
     * 内部：写小端 32 位。
     */
    private static void writeLe32(OutputStream out, long v) throws IOException { // 小端整型
        out.write((int) (v & 0xFF));          // 字节 0
        out.write((int) ((v >> 8) & 0xFF));   // 字节 1
        out.write((int) ((v >> 16) & 0xFF));  // 字节 2
        out.write((int) ((v >> 24) & 0xFF));  // 字节 3
    }

    /**
     * 按模板生成导出文件名。
     */
    public static String buildExportFileName(String pattern, String sourcePath, XuParams p, int index) { // 文件名模板
        String name = baseName(sourcePath == null ? "image" : sourcePath); // 原文件名
        XuFilm.FilmProfile film = XuFilm.findFilm(p.filmStock);   // 胶片
        XuFilm.PrintProfile paper = XuFilm.findPrint(p.printStock); // 相纸
        String result = pattern == null ? "%name%" : pattern; // 模板
        result = result.replace("%name%", name); // 原名
        result = result.replace("%film%", film != null ? film.id : "none"); // 胶片
        result = result.replace("%paper%", paper != null ? paper.id : "none"); // 相纸
        result = result.replace("%date%", LocalDate.now().format(DateTimeFormatter.ofPattern("yyyyMMdd"))); // 日期
        result = result.replace("%time%", LocalTime.now().format(DateTimeFormatter.ofPattern("HHmmss"))); // 时间
        result = result.replace("%index%", String.format("%04d", index)); // 序号
        return result; // 返回
    }

    /**
     * 内部：取不含扩展名的文件名。
     */
    private static String baseName(String path) { // 去扩展名
        String fileName = path.replace('\\', '/'); // 统一分隔符
        int slash = fileName.lastIndexOf('/'); // 目录位置
        if (slash >= 0) { // 有目录
            fileName = fileName.substring(slash + 1); // 取文件名
        }
        int dot = fileName.lastIndexOf('.'); // 扩展名位置
        if (dot > 0) { // 有扩展名
            fileName = fileName.substring(0, dot); // 去掉
        }
        return fileName; // 返回
    }

    /**
     * 渲染结果：图像 + 人脸区域。
     */
    public static class RenderResult { // 结果包
        /**
         * 渲染后的图。
         */
        public XuBitmap image;
        /**
         * 人脸区域，可能为 null。
         */
        public Rect face;
    }
}

