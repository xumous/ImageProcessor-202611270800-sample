#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_image.cpp —— 手写图像算子库实现
// 作者：徐某
// 说明：本文件里的所有算法都是逐像素/逐窗口手写，没有调用 OpenCV 等第三方库；
//       多核并行由 xuParallelRows 提供，重循环内部尽量使用整数/浮点混合运算以兼顾速度与画质。
// -----------------------------------------------------------------------------
#include "xu_image.h"  // 引入自身接口
#include "xu_common.h" // 公共工具

#include <QColor>       // 颜色
#include <QMutex>       // 互斥锁
#include <QMutexLocker> // 自动锁
#include <QPainter>     // 绘制
#include <QTransform>   // 几何变换
#include <cstring>      // memset 等
#include <random>       // 随机数
#include <vector>       // 动态数组

// --------------------------- 内部辅助函数 -----------------------------------

// 双线性采样：坐标超出边界时钳制到边缘
静态 内联 QRgb sampleBilinear(常量 QImage & image, 双精度 x, 双精度 y) // 双线性采样
{
    常量 整数 w = image.width(); // 宽度
    常量 整数 h = image.height(); // 高度
    常量 双精度 cx = 钳制(x, 0.0, 双精度(w - 1)); // 钳制 x
    常量 双精度 cy = 钳制(y, 0.0, 双精度(h - 1)); // 钳制 y
    常量 整数 x0 = 整数(std::floor(cx)); // 左上整数坐标
    常量 整数 y0 = 整数(std::floor(cy)); // 左上整数坐标
    常量 整数 x1 = std::min(x0 + 1, w - 1); // 右下坐标
    常量 整数 y1 = std::min(y0 + 1, h - 1); // 右下坐标
    常量 双精度 fx = cx - x0; // 横向权重
    常量 双精度 fy = cy - y0; // 纵向权重
    常量 QRgb p00 = reinterpret_cast<常量QRgb*>(image.constScanLine(y0))[x0]; // 左上像素
    常量 QRgb p10 = reinterpret_cast<常量QRgb*>(image.constScanLine(y0))[x1]; // 右上像素
    常量 QRgb p01 = reinterpret_cast<常量QRgb*>(image.constScanLine(y1))[x0]; // 左下像素
    常量 QRgb p11 = reinterpret_cast<常量QRgb*>(image.constScanLine(y1))[x1]; // 右下像素
    常量 双精度 r = (1 - fx) * (1 - fy) * qRed(p00) + fx * (1 - fy) * qRed(p10) + (1 - fx) * fy * qRed(p01) + fx * fy *
        qRed(p11); // 红通道插值
    常量 双精度 g = (1 - fx) * (1 - fy) * qGreen(p00) + fx * (1 - fy) * qGreen(p10) + (1 - fx) * fy * qGreen(p01) + fx * fy *
        qGreen(p11); // 绿通道插值
    常量 双精度 b = (1 - fx) * (1 - fy) * qBlue(p00) + fx * (1 - fy) * qBlue(p10) + (1 - fx) * fy * qBlue(p01) + fx * fy *
        qBlue(p11); // 蓝通道插值
    常量 双精度 a = (1 - fx) * (1 - fy) * qAlpha(p00) + fx * (1 - fy) * qAlpha(p10) + (1 - fx) * fy * qAlpha(p01) + fx * fy *
        qAlpha(p11); // 透明度插值
    返回 qRgba(钳制整数(整数(r + 0.5), 0, 255), 钳制整数(整数(g + 0.5), 0, 255),
             钳制整数(整数(b + 0.5), 0, 255), 钳制整数(整数(a + 0.5), 0, 255)); // 合成像素
}

// 噪声哈希：给定坐标与种子，返回 -1..1 的确定性随机数
静态 内联 双精度 noiseHash(整数 x, 整数 y, 整数 seed) // 哈希噪声
{
    uint32_t v = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 2246822519u;
    v = (v ^ (v >> 13)) * 1274126177u; // 混淆
    v ^= v >> 16; // 再混淆
    返回 双精度(v & 0xFFFFu)
    /
    32767.5 - 1.0; // 映射到 -1..1
}

命名空间 XuImageOps // 开始算子实现
{
    // 预览缩放：长边限制，保持比例
    QImage fitPreview(常量 QImage & 源图, 整数 maxEdge) // 预览缩放
    {
        如果(源图.isNull() || maxEdge <= 0) // 空图或非法尺寸
        返回 源图;                                                                       // 原样返回
        常量 整数 longEdge = std::max(源图.width(), 源图.height());                      // 原图长边
        如果(longEdge <= maxEdge) // 已经足够小
        返回 转ARGB32(源图);                                                             // 只统一格式
        常量 双精度 scale = 双精度(maxEdge) / 双精度(longEdge);                          // 缩放比例
        常量 整数 w = std::max(1, 整数(std::lround(源图.width() * scale)));              // 目标宽
        常量 整数 h = std::max(1, 整数(std::lround(源图.height() * scale)));             // 目标高
        返回 转ARGB32(源图.scaled(w, h, Qt::KeepAspectRatio, Qt::SmoothTransformation)); // 平滑缩放


    
    }

    // 高质量缩放
    QImage resample(常量 QImage & 源图, 整数 width, 整数 height) // 缩放
    {
        如果(源图.isNull() || width <= 0 || height <= 0) // 参数非法
        返回 源图;                                                                                  // 原样返回
        返回 转ARGB32(源图.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)); // 平滑缩放


    
    }

    // 90 度旋转
    QImage rotateQuarter(常量 QImage & 源图, 整数 turns) // 旋转
    {
        常量 整数 t = ((turns % 4) + 4) % 4;                                // 归一到 0..3
        如果(t == 0 || 源图.isNull()) // 不旋转
        返回 转ARGB32(源图);                                                // 统一格式返回
        QTransform transform;                                               // 变换对象
        transform.rotate(90.0 * t);                                         // 按 90 度倍数旋转
        返回 转ARGB32(源图.transformed(transform, Qt::FastTransformation)); // 整数旋转不需要插值


    
    }

    // 任意角度旋转：扩展画布、透明填充
    QImage rotateFree(常量 QImage & 源图, 双精度 degrees) // 自由旋转
    {
        如果(源图.isNull() || std::fabs(degrees) < 1e-6) // 不需要旋转
        返回 转ARGB32(源图);                                                         // 原样返回
        QTransform transform;                                                        // 变换对象
        transform.rotate(-degrees);                                                  // 屏幕坐标系里顺时针为正
        常量 QImage rotated = 源图.transformed(transform, Qt::SmoothTransformation); // 平滑旋转
        QImage result(rotated.size(), QImage::Format_ARGB32);                        // 新画布
        result.fill(Qt::transparent);                                                // 透明填充
        QPainter painter(&result);                                                   // 画笔
        painter.drawImage(0, 0, rotated);                                            // 绘制
        painter.end();                                                               // 结束
        返回 result;                                                                 // 返回


    
    }

    // 翻转
    QImage flip(常量 QImage & 源图, 布尔 horizontal, 布尔 vertical) // 翻转
    {
        返回 转ARGB32(源图.mirrored(horizontal, vertical)); // Qt 内置镜像


    
    }

    // 归一化裁剪
    QImage cropNormalized(常量 QImage & 源图, 双精度 x, 双精度 y, 双精度 w, 双精度 h) // 裁剪
    {
        如果(源图.isNull()) // 空图
        返回 源图;                                                                            // 返回
        常量 整数 sx = 钳制整数(整数(std::lround(x * 源图.width())), 0, 源图.width() - 1);    // 左
        常量 整数 sy = 钳制整数(整数(std::lround(y * 源图.height())), 0, 源图.height() - 1);  // 上
        常量 整数 sw = 钳制整数(整数(std::lround(w * 源图.width())), 1, 源图.width() - sx);   // 宽
        常量 整数 sh = 钳制整数(整数(std::lround(h * 源图.height())), 1, 源图.height() - sy); // 高
        返回 转ARGB32(源图.copy(sx, sy, sw, sh));                                             // 复制区域


    
    }

    // 曝光补偿
    QImage applyExposure(常量 QImage & 源图, 双精度 ev) // 曝光
    {
        QImage image = 转ARGB32(源图);               // 统一格式
        如果(image.isNull() || std::fabs(ev) < 1e-6) // 无需处理
        返回 image;                                  // 直接返回
        常量 双精度 gain = std::pow(2.0, ev);        // 线性增益
        整数 lut[256];                               // 单通道查找表
        对于(整数 i = 0; i < 256; ++i)               // 构建 LUT
        {
            常量 双精度 linear = sRGB转线性(双精度(i) / 255.0) * gain; // 线性空间乘增益
            lut[i] = 单位转字节(线性转sRGB(linear));                   // 编码回 sRGB


        
        }
        常量 整数 w = image.width();                     // 宽度
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行处理
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 逐行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 逐像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    line[x] = qRgba(lut[qRed(p)], lut[qGreen(p)], lut[qBlue(p)], qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回结果


    
    }

    // 亮度/对比度
    QImage applyBrightnessContrast(常量 QImage & 源图, 双精度 亮度, 双精度 对比度) // 亮度对比
    {
        QImage image = 转ARGB32(源图);        // 统一格式
        如果(image.isNull()) // 空图
        返回 image;                           // 返回
        常量 双精度 b = 亮度 / 100.0;         // 亮度归一化
        常量 双精度 c = 1.0 + 对比度 / 100.0; // 对比度系数
        整数 lut[256];                        // 查找表
        对于(整数 i = 0; i < 256; ++i)        // 构建 LUT
        {
            双精度 v = 双精度(i) / 255.0;      // 归一化
            v = (v - 0.5) * c + 0.5 + b * 0.5; // 对比度围绕中灰，亮度叠加
            lut[i] = 单位转字节(v);            // 写回字节


        
        }
        常量 整数 w = image.width();                     // 宽度
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    line[x] = qRgba(lut[qRed(p)], lut[qGreen(p)], lut[qBlue(p)], qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 高光/阴影恢复
    QImage applyHighlightsShadows(常量 QImage & 源图, 双精度 高光, 双精度 阴影) // 高光阴影
    {
        QImage image = 转ARGB32(源图);                                             // 统一格式
        如果(image.isNull() || (std::fabs(高光) < 1e-6 && std::fabs(阴影) < 1e-6)) // 无需处理
        返回 image;                                                                // 返回
        常量 双精度 hi = 高光 / 100.0;                                             // 高光系数
        常量 双精度 sh = 阴影 / 100.0;                                             // 阴影系数
        常量 整数 w = image.width();                                               // 宽度
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 双精度 r = qRed(p) / 255.0; // 红
                    常量 双精度 g = qGreen(p) / 255.0; // 绿
                    常量 双精度 b = qBlue(p) / 255.0; // 蓝
                    常量 双精度 luma = xuLuma709f(r, g, b); // 亮度
                    常量 双精度 highMask = luma * luma; // 高光权重
                    常量 双精度 lowMask = (1.0 - luma) * (1.0 - luma); // 阴影权重
                    常量 双精度 delta = hi * highMask * 0.45 + sh * lowMask * 0.45; // 增量
                    line[x] = qRgba(单位转字节(r + delta), 单位转字节(g + delta),
                                    单位转字节(b + delta), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 白平衡
    QImage applyWhiteBalance(常量 QImage & 源图, 双精度 色温, 双精度 色调,
                             双精度 shiftR, 双精度 shiftG, 双精度 shiftB) // 白平衡
    {
        QImage image = 转ARGB32(源图);                       // 统一格式
        如果(image.isNull()) // 空图
        返回 image;                                          // 返回
        双精度 baseR = 1.0, baseG = 1.0, baseB = 1.0;        // 6500K 基准
        双精度 tempR = 1.0, tempG = 1.0, tempB = 1.0;        // 当前色温
        色温转颜色(6500.0, baseR, baseG, baseB);             // 基准白点
        色温转颜色(色温, tempR, tempG, tempB);               // 目标白点
        双精度 gainR = (tempR > 1e-4) ? baseR / tempR : 4.0; // 红增益
        双精度 gainG = (tempG > 1e-4) ? baseG / tempG : 4.0; // 绿增益
        双精度 gainB = (tempB > 1e-4) ? baseB / tempB : 4.0; // 蓝增益
        gainG *= 1.0 / (1.0 + 色调 / 200.0);                 // 色调：正值偏洋红
        gainR *= std::exp(shiftR / 100.0);                   // 红微调
        gainG *= std::exp(shiftG / 100.0);                   // 绿微调
        gainB *= std::exp(shiftB / 100.0);                   // 蓝微调
        gainR = 钳制(gainR, 0.2, 5.0);                       // 限制范围
        gainG = 钳制(gainG, 0.2, 5.0);                       // 限制范围
        gainB = 钳制(gainB, 0.2, 5.0);                       // 限制范围
        常量 整数 w = image.width();                         // 宽度
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 整数 r = 单位转字节(qRed(p) / 255.0 * gainR); // 红增益
                    常量 整数 g = 单位转字节(qGreen(p) / 255.0 * gainG); // 绿增益
                    常量 整数 b = 单位转字节(qBlue(p) / 255.0 * gainB); // 蓝增益
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 颜色调整
    QImage applyColorAdjust(常量 QImage & 源图, 双精度 饱和度, 双精度 自然饱和度, 双精度 色相偏移) // 颜色
    {
        QImage image = 转ARGB32(源图)
;                                                                                   // 统一格式
        如果(image.isNull() || (std::fabs(饱和度) < 1e-6 && std::fabs(自然饱和度) < 1e-6 && std::fabs(色相偏移) < 1e-6)) // 无需处理
        返回 image
;                                                                                                      // 返回
        常量 双精度 satFactor = 1.0 + 饱和度 / 100.0
;                                                                    // 饱和度系数
        常量 双精度 vibFactor = 自然饱和度 / 100.0
;                                                                      // 自然饱和度系数
        常量 布尔 doHue = std::fabs(色相偏移) > 1e-6
;                                                                    // 是否需要转 HSV
        常量 整数 w = image.width()
;                                                                                     // 宽度
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    QRgb p = line[x]; // 原像素
                    双精度 r = qRed(p) / 255.0; // 红
                    双精度 g = qGreen(p) / 255.0; // 绿
                    双精度 b = qBlue(p) / 255.0; // 蓝
                    如果(doHue) // 需要色相偏移
                    {
                        双精度 h = 0.0, s = 0.0, v = 0.0; // HSV
                        RGB转HSV(r, g, b, h, s, v); // 转 HSV
                        h = std::fmod(h + 色相偏移 + 360.0, 360.0); // 色相偏移
                        HSV转RGB(h, s, v, r, g, b); // 转回 RGB
                    }
                    常量 双精度 luma = xuLuma709f(r, g, b); // 亮度
                    r = 线性插值(luma, r, satFactor); // 饱和度插值
                    g = 线性插值(luma, g, satFactor); // 饱和度插值
                    b = 线性插值(luma, b, satFactor); // 饱和度插值
                    常量 双精度 maxC = std::max(r, std::max(g, b)); // 最大通道
                    常量 双精度 minC = std::min(r, std::min(g, b)); // 最小通道
                    常量 双精度 currentSat = maxC <= 1e-6 ? 0.0 : (maxC - minC) / maxC; // 当前饱和度
                    常量 双精度 vib = vibFactor * (1.0 - currentSat) * 0.8; // 低饱和区域增强更多
                    r = 线性插值(luma, r, 1.0 + vib); // 自然饱和度
                    g = 线性插值(luma, g, 1.0 + vib); // 自然饱和度
                    b = 线性插值(luma, b, 1.0 + vib); // 自然饱和度
                    line[x] = qRgba(单位转字节(r), 单位转字节(g), 单位转字节(b), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 三通道 LUT
    QImage applyChannelLuts(常量 QImage & 源图, 常量 整数 lutR[256], 常量 整数 lutG[256], 常量 整数 lutB[256])
    {
        QImage image = 转ARGB32(源图);                   // 统一格式
        如果(image.isNull()) // 空图
        返回 image;                                      // 返回
        常量 整数 w = image.width();                     // 宽度
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    line[x] = qRgba(lutR[qRed(p)], lutG[qGreen(p)], lutB[qBlue(p)], qAlpha(p)); // 查表
                }
            }
        });
        返回 image; // 返回


    
    }

    // 伽马
    QImage applyGamma(常量 QImage & 源图, 双精度 伽马) // 伽马
    {
        如果(std::fabs(伽马 - 1.0) < 1e-6) // 1.0 无需处理
        返回 转ARGB32(源图);                                   // 返回
        整数 lut[256];                                         // 查找表
        常量 双精度 inv = 1.0 / std::max(0.01, 伽马);          // 指数
        对于(整数 i = 0; i < 256; ++i)                         // 构建
        lut[i] = 单位转字节(std::pow(双精度(i) / 255.0, inv)); // 幂函数
        返回 applyChannelLuts(源图, lut, lut, lut);            // 复用 LUT


    
    }

    // 灰度化
    QImage toGrayscale(常量 QImage & 源图, 整数 weightR, 整数 weightG, 整数 weightB) // 灰度
    {
        QImage image = 转ARGB32(源图);                                                          // 统一格式
        如果(image.isNull()) // 空图
        返回 image;                                                                             // 返回
        常量 整数 sum = std::max(1, std::abs(weightR) + std::abs(weightG) + std::abs(weightB)); // 权重和
        常量 整数 wr = weightR, wg = weightG, wb = weightB;                                     // 复制权重
        常量 整数 w = image.width();                                                            // 宽度
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 整数 gray = 钳制整数((qRed(p) * wr + qGreen(p) * wg + qBlue(p) * wb) / sum, 0, 255); // 加权
                    line[x] = qRgba(gray, gray, gray, qAlpha(p)); // 写入灰度
                }
            }
        });
        返回 image; // 返回


    
    }

    // 均值滤波
    QImage meanFilter(常量 QImage & 源图, 整数 radius) // 均值
    {
        如果(radius <= 0) // 半径非正
        返回 转ARGB32(源图);        // 原样
        返回 boxBlur(源图, radius); // 盒式模糊即均值滤波


    
    }

    // 盒式模糊
    QImage boxBlur(常量 QImage & 源图, 整数 radius) // 盒式模糊
    {
        QImage image = 转ARGB32(源图);                                                         // 统一格式
        如果(image.isNull() || radius <= 0) // 参数无效
        返回 image;                                                                            // 返回
        常量 整数 w = image.width();                                                           // 宽度
        常量 整数 h = image.height();                                                          // 高度
        常量 整数 r = std::min(radius, std::max(1, std::max(w, h) / 2));                       // 限制半径
        std::vector<整数> planeR(size_t(w) * h), planeG(size_t(w) * h), planeB(size_t(w) * h); // 通道平面
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行提取通道
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                常量 QRgb * line = reinterpret_cast<常量QRgb*>(image.constScanLine(y)); // 行指针
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 size_t index = size_t(y) * w + x; // 平面下标
                    planeR[index] = qRed(p); // 红
                    planeG[index] = qGreen(p); // 绿
                    planeB[index] = qBlue(p); // 蓝
                }
            }
        });
        // 横向滑动求和（用前缀和保证 O(1)/像素）
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行横向
            std::vector<整数> prefix(w + 1); // 行前缀和
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                整数* pr = planeR.data() + size_t(y) * w; // 红行指针
                整数* pg = planeG.data() + size_t(y) * w; // 绿行指针
                整数* pb = planeB.data() + size_t(y) * w; // 蓝行指针
                prefix[0] = 0; // 前缀初值
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 构建红前缀
                prefix[x + 1] = prefix[x] + pr[x]; // 累加
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 整数 l = std::max(0, x - r); // 左边界
                    常量 整数 rr = std::min(w - 1, x + r); // 右边界
                    pr[x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 红均值
                }
                prefix[0] = 0; // 重置前缀
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 绿色前缀
                prefix[x + 1] = prefix[x] + pg[x]; // 累加
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 整数 l = std::max(0, x - r); // 左
                    常量 整数 rr = std::min(w - 1, x + r); // 右
                    pg[x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 绿均值
                }
                prefix[0] = 0; // 重置
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 蓝色前缀
                prefix[x + 1] = prefix[x] + pb[x]; // 累加
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 整数 l = std::max(0, x - r); // 左
                    常量 整数 rr = std::min(w - 1, x + r); // 右
                    pb[x] = (prefix[rr + 1] - prefix[l]) / (rr - l + 1); // 蓝均值
                }
            }
        });
        // 纵向滑动求和（按列并行）
        并行循环(w, [&](整数 x0, 整数 x1)
        {
            // 并行纵向
            std::vector<整数> prefix(h + 1); // 列前缀和
            对于(整数 x = x0;
            x < x1;
            ++x
            ) // 每列
            {
                prefix[0] = 0; // 重置
                对于(整数 y = 0;
                y < h;
                ++y
                ) // 红前缀
                prefix[y + 1] = prefix[y] + planeR[size_t(y) * w + x]; // 累加
                对于(整数 y = 0;
                y < h;
                ++y
                ) // 每像素
                {
                    常量 整数 t = std::max(0, y - r); // 上边界
                    常量 整数 bb = std::min(h - 1, y + r); // 下边界
                    常量 整数 sum = prefix[bb + 1] - prefix[t]; // 窗口和
                    常量 整数 avg = sum / (bb - t + 1); // 均值
                    QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 输出行
                    QRgb p = line[x]; // 原像素
                    line[x] = qRgba(avg, qGreen(p), qBlue(p), qAlpha(p)); // 写红
                }
                prefix[0] = 0; // 重置
                对于(整数 y = 0;
                y < h;
                ++y
                ) // 绿前缀
                prefix[y + 1] = prefix[y] + planeG[size_t(y) * w + x]; // 累加
                对于(整数 y = 0;
                y < h;
                ++y
                ) // 每像素
                {
                    常量 整数 t = std::max(0, y - r); // 上
                    常量 整数 bb = std::min(h - 1, y + r); // 下
                    常量 整数 avg = (prefix[bb + 1] - prefix[t]) / (bb - t + 1); // 均值
                    QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                    QRgb p = line[x]; // 像素
                    line[x] = qRgba(qRed(p), avg, qBlue(p), qAlpha(p)); // 写绿
                }
                prefix[0] = 0; // 重置
                对于(整数 y = 0;
                y < h;
                ++y
                ) // 蓝前缀
                prefix[y + 1] = prefix[y] + planeB[size_t(y) * w + x]; // 累加
                对于(整数 y = 0;
                y < h;
                ++y
                ) // 每像素
                {
                    常量 整数 t = std::max(0, y - r); // 上
                    常量 整数 bb = std::min(h - 1, y + r); // 下
                    常量 整数 avg = (prefix[bb + 1] - prefix[t]) / (bb - t + 1); // 均值
                    QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                    QRgb p = line[x]; // 像素
                    line[x] = qRgba(qRed(p), qGreen(p), avg, qAlpha(p)); // 写蓝
                }
            }
        });
        返回 image; // 返回结果


    
    }

    // 高斯模糊（三次盒式近似）
    QImage gaussianBlur(常量 QImage & 源图, 双精度 sigma) // 高斯模糊
    {
        如果(sigma <= 0.1) // 很小
        返回 转ARGB32(源图);                                         // 原样
        常量 整数 r1 = std::max(1, 整数(std::lround(sigma * 0.75))); // 第一次半径
        常量 整数 r2 = std::max(1, 整数(std::lround(sigma * 0.6)));  // 第二次
        QImage result = boxBlur(源图, r1);                           // 第一次
        result = boxBlur(result, r2);                                // 第二次
        result = boxBlur(result, r1);                                // 第三次
        返回 result;                                                 // 返回


    
    }

    // 动感模糊
    QImage motionBlur(常量 QImage & 源图, 双精度 angleDegrees, 整数 length) // 动感模糊
    {
        QImage image = 转ARGB32(源图);               // 统一格式
        如果(image.isNull() || length <= 1) // 无需处理
        返回 image;                                  // 返回
        常量 整数 w = image.width();                 // 宽
        常量 整数 h = image.height();                // 高
        常量 双精度 rad = angleDegrees * XU_DEG2RAD; // 弧度
        常量 双精度 dx = std::cos(rad);              // 方向 x
        常量 双精度 dy = std::sin(rad);              // 方向 y
        常量 整数 half = std::max(1, length / 2);    // 半长
        QImage output(w, h, QImage::Format_ARGB32);  // 输出
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    双精度 r = 0, g = 0, b = 0, a = 0; // 累加器
                    对于(整数 k = -half;
                    k <= half;
                    ++k
                    ) // 沿方向采样
                    {
                        常量 QRgb p = sampleBilinear(image, x + dx * k, y + dy * k); // 采样
                        r += qRed(p); // 红
                        g += qGreen(p); // 绿
                        b += qBlue(p); // 蓝
                        a += qAlpha(p); // 透明
                    }
                    常量 双精度 n = 双精度(half * 2 + 1); // 样本数
                    outLine[x] = qRgba(钳制整数(整数(r / n + 0.5), 0, 255), 钳制整数(整数(g / n + 0.5), 0, 255),
                                       钳制整数(整数(b / n + 0.5), 0, 255), 钳制整数(整数(a / n + 0.5), 0, 255)); // 写入
                }
            }
        });
        返回 output; // 返回


    
    }

    // 径向模糊
    QImage radialBlur(常量 QImage & 源图, 整数 strength) // 径向模糊
    {
        QImage image = 转ARGB32(源图);                           // 统一格式
        如果(image.isNull() || strength <= 0) // 无需处理
        返回 image;                                              // 返回
        常量 整数 w = image.width();                             // 宽
        常量 整数 h = image.height();                            // 高
        常量 双精度 cx = (w - 1) / 2.0;                          // 中心 x
        常量 双精度 cy = (h - 1) / 2.0;                          // 中心 y
        常量 整数 samples = std::min(24, std::max(4, strength)); // 采样数
        QImage output(w, h, QImage::Format_ARGB32);              // 输出
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    双精度 r = 0, g = 0, b = 0, a = 0; // 累加
                    对于(整数 k = 0;
                    k < samples;
                    ++k
                    ) // 沿径向采样
                    {
                        常量 双精度 t = 1.0 - 双精度(k) / samples * (strength / 100.0); // 缩放
                        常量 QRgb p = sampleBilinear(image, cx + (x - cx) * t, cy + (y - cy) * t); // 采样
                        r += qRed(p); // 红
                        g += qGreen(p); // 绿
                        b += qBlue(p); // 蓝
                        a += qAlpha(p); // 透明
                    }
                    outLine[x] = qRgba(钳制整数(整数(r / samples + 0.5), 0, 255), 钳制整数(整数(g / samples + 0.5), 0, 255),
                                       钳制整数(整数(b / samples + 0.5), 0, 255), 钳制整数(整数(a / samples + 0.5), 0, 255)); // 写入
                }
            }
        });
        返回 output; // 返回


    
    }

    // 反锐化掩模
    QImage unsharpMask(常量 QImage & 源图, 双精度 radius, 双精度 amount, 双精度 threshold) // 锐化
    {
        QImage image = 转ARGB32(源图);                                    // 统一格式
        如果(image.isNull() || std::fabs(amount) <= 1e-6) // 无需处理（负值表示柔化）
        返回 image;                                                       // 返回
        常量 QImage blurred = gaussianBlur(image, std::max(0.3, radius)); // 模糊版本
        常量 整数 w = image.width();                                      // 宽
        常量 双精度 thr = threshold * 2.55;                               // 阈值换算到 0..255
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                常量 QRgb * blurLine = reinterpret_cast<常量QRgb*>(blurred.constScanLine(y)); // 模糊行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 QRgb bp = blurLine[x]; // 模糊像素
                    常量 整数 dr = qRed(p) - qRed(bp); // 红差异
                    常量 整数 dg = qGreen(p) - qGreen(bp); // 绿差异
                    常量 整数 db = qBlue(p) - qBlue(bp); // 蓝差异
                    常量 整数 maxDiff = std::max(std::abs(dr), std::max(std::abs(dg), std::abs(db))); // 最大差异
                    如果(maxDiff < thr) // 小于阈值不锐化
                    继续; // 保留原样
                    常量 整数 r = 钳制整数(整数(qRed(p) + dr * amount), 0, 255); // 增强红
                    常量 整数 g = 钳制整数(整数(qGreen(p) + dg * amount), 0, 255); // 增强绿
                    常量 整数 b = 钳制整数(整数(qBlue(p) + db * amount), 0, 255); // 增强蓝
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 边缘保留降噪
    QImage denoise(常量 QImage & 源图, 双精度 luma, 双精度 chroma) // 降噪
    {
        QImage image = 转ARGB32(源图);                          // 统一格式
        如果(image.isNull() || (luma <= 0.0 && chroma <= 0.0)) // 无需处理
        返回 image;                                             // 返回
        常量 整数 w = image.width();                            // 宽
        常量 整数 h = image.height();                           // 高
        常量 双精度 sigma = std::max(1.0, luma / 100.0 * 55.0); // 亮度相似度阈值
        QImage output(w, h, QImage::Format_ARGB32);             // 输出
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb center = reinterpret_cast<常量QRgb*>(image.constScanLine(y))[x]; // 中心
                    双精度 sumR = 0, sumG = 0, sumB = 0, sumW = 0; // 加权累加
                    对于(整数 dy = -1;
                    dy <= 1;
                    ++dy
                    ) // 3x3 窗口
                    {
                        常量 整数 yy = 钳制整数(y + dy, 0, h - 1); // 邻域 y
                        常量 QRgb * line = reinterpret_cast<常量QRgb*>(image.constScanLine(yy)); // 邻域行
                        对于(整数 dx = -1;
                        dx <= 1;
                        ++dx
                        ) // 邻域 x
                        {
                            常量 整数 xx = 钳制整数(x + dx, 0, w - 1); // 邻域坐标
                            常量 QRgb p = line[xx]; // 邻域像素
                            常量 双精度 diff = std::abs(qRed(p) - qRed(center)) + std::abs(qGreen(p) - qGreen(center)) +
                                std::abs(qBlue(p) - qBlue(center)); // 颜色差
                            常量 双精度 weight = std::exp(-(diff * diff) / (2.0 * sigma * sigma + 1e-6)); // 高斯权重
                            sumR += qRed(p) * weight; // 红加权
                            sumG += qGreen(p) * weight; // 绿加权
                            sumB += qBlue(p) * weight; // 蓝加权
                            sumW += weight; // 权重和
                        }
                    }
                    常量 双精度 keep = 1.0 - luma / 200.0; // 保留中心的比例
                    常量 整数 r = 钳制整数(整数(qRed(center) * keep + (sumR / sumW) * (1.0 - keep)), 0, 255); // 混合
                    常量 整数 g = 钳制整数(整数(qGreen(center) * keep + (sumG / sumW) * (1.0 - keep)), 0, 255);
                    常量 整数 b = 钳制整数(整数(qBlue(center) * keep + (sumB / sumW) * (1.0 - keep)), 0, 255);
                    outLine[x] = qRgba(r, g, b, qAlpha(center)); // 写入
                }
            }
        });
        QImage result = output; // 先处理亮度
        如果(chroma > 0.0) // 色彩降噪
        {
            常量 QImage blurred = boxBlur(result, 1); // 轻微模糊
            常量 双精度 mix = chroma / 100.0 * 0.7;   // 混合比例
            并行按行(h, [&](整数 y0, 整数 y1)
            {
                // 并行
                对于(整数 y = y0;
                y < y1;
                ++y
                ) // 每行
                {
                    QRgb* line = reinterpret_cast<QRgb*>(result.scanLine(y)); // 行
                    常量 QRgb * bLine = reinterpret_cast<常量QRgb*>(blurred.constScanLine(y)); // 模糊行
                    对于(整数 x = 0;
                    x < w;
                    ++x
                    ) // 每像素
                    {
                        常量 QRgb p = line[x]; // 原像素
                        常量 QRgb bp = bLine[x]; // 模糊
                        // 用 YCbCr 近似，只混合色度，保留亮度
                        常量 双精度 y0v = xuLuma709(qRed(p), qGreen(p), qBlue(p)); // 亮度
                        常量 双精度 y1v = xuLuma709(qRed(bp), qGreen(bp), qBlue(bp)); // 模糊亮度
                        常量 双精度 dr = (qRed(bp) - y1v) - (qRed(p) - y0v); // 红色度差
                        常量 双精度 dg = (qGreen(bp) - y1v) - (qGreen(p) - y0v); // 绿色度差
                        常量 双精度 db = (qBlue(bp) - y1v) - (qBlue(p) - y0v); // 蓝色度差
                        常量 整数 r = 钳制整数(整数(qRed(p) + dr * mix), 0, 255); // 混入色度
                        常量 整数 g = 钳制整数(整数(qGreen(p) + dg * mix), 0, 255);
                        常量 整数 b = 钳制整数(整数(qBlue(p) + db * mix), 0, 255);
                        line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                    }
                }
            });
        
        
        
        
        
        
        
        
        
        }
        返回 result; // 返回


    
    }

    // 清晰度
    QImage 清晰度(常量 QImage & 源图, 双精度 amount, 整数 radius) // 清晰度
    {
        如果(std::fabs(amount) < 1e-6) // 无需处理
        返回 转ARGB32(源图);                                      // 返回
        常量 双精度 factor = amount / 100.0 * 0.9;                // 强度
        返回 unsharpMask(源图, std::max(2, radius), factor, 0.0); // 用大半径锐化模拟局部对比


    
    }

    // 去雾
    QImage 去雾(常量 QImage & 源图, 双精度 amount) // 去雾
    {
        QImage image = 转ARGB32(源图);                       // 统一格式
        如果(image.isNull() || std::fabs(amount) < 1e-6) // 无需处理
        返回 image;                                          // 返回
        常量 整数 w = image.width();                         // 宽
        常量 整数 h = image.height();                        // 高
        常量 整数 radius = std::max(2, std::min(w, h) / 40); // 雾霾估计半径
        常量 QImage veil = boxBlur(image, radius);           // 雾霾层估计
        常量 双精度 k = amount / 100.0;                      // 强度
        如果(k < 0.0) // 负值：增加雾感，降低通透度
        {
            常量 双精度 mix = std::min(1.0, -k) * 0.85; // 混合比例
            并行按行(h, [&](整数 y0, 整数 y1)
            {
                对于(整数 y = y0;
                y < y1;
                ++y
                ) // 每行
                {
                    QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                    常量 QRgb* veilLine = reinterpret_cast<常量QRgb*>(veil.constScanLine(y)); // 雾行
                    对于(整数 x = 0;
                    x < w;
                    ++x
                    ) // 每像素
                    {
                        常量 QRgb p = line[x]; // 原像素
                        常量 QRgb v = veilLine[x]; // 模糊层
                        // 雾的目标色：模糊层与浅灰混合，模拟空气中的散射光
                        常量 双精度 tr = qRed(v) * 0.55 + 245.0 * 0.45; // 红
                        常量 双精度 tg = qGreen(v) * 0.55 + 245.0 * 0.45; // 绿
                        常量 双精度 tb = qBlue(v) * 0.55 + 245.0 * 0.45; // 蓝
                        line[x] = qRgba(钳制整数(整数(qRed(p) * (1.0 - mix) + tr * mix), 0, 255),
                                        钳制整数(整数(qGreen(p) * (1.0 - mix) + tg * mix), 0, 255),
                                        钳制整数(整数(qBlue(p) * (1.0 - mix) + tb * mix), 0, 255),
                                        qAlpha(p)); // 写入
                    }
                }
            });
            返回 image; // 返回


        
        }
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                常量 QRgb * veilLine = reinterpret_cast<常量QRgb*>(veil.constScanLine(y)); // 雾行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 QRgb v = veilLine[x]; // 雾像素
                    常量 整数 dark = std::min(qRed(v), std::min(qGreen(v), qBlue(v))); // 暗通道
                    常量 双精度 t = 钳制(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0); // 透射率
                    常量 整数 r = 单位转字节((qRed(p) / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15); // 去雾
                    常量 整数 g = 单位转字节((qGreen(p) / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15);
                    常量 整数 b = 单位转字节((qBlue(p) / 255.0 - 0.9 * (1.0 - t)) / t + (1.0 - t) * 0.15);
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 3x3 卷积
    QImage convolve3x3(常量 QImage & 源图, 常量 双精度 kernel[9], 双精度 bias, 布尔 grayResult) // 卷积
    {
        QImage image = 转ARGB32(源图);              // 统一格式
        如果(image.isNull()) // 空图
        返回 image;                                 // 返回
        常量 整数 w = image.width();                // 宽
        常量 整数 h = image.height();               // 高
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    双精度 sumR = 0, sumG = 0, sumB = 0; // 累加
                    对于(整数 ky = -1;
                    ky <= 1;
                    ++ky
                    ) // 3x3
                    {
                        常量 整数 yy = 钳制整数(y + ky, 0, h - 1); // 邻域 y
                        常量 QRgb * line = reinterpret_cast<常量QRgb*>(image.constScanLine(yy)); // 邻域行
                        对于(整数 kx = -1;
                        kx <= 1;
                        ++kx
                        ) // 3x3
                        {
                            常量 整数 xx = 钳制整数(x + kx, 0, w - 1); // 邻域 x
                            常量 QRgb p = line[xx]; // 邻域像素
                            常量 双精度 kv = kernel[(ky + 1) * 3 + (kx + 1)]; // 卷积核系数
                            sumR += qRed(p) * kv; // 红
                            sumG += qGreen(p) * kv; // 绿
                            sumB += qBlue(p) * kv; // 蓝
                        }
                    }
                    常量 QRgb p = reinterpret_cast<常量QRgb*>(image.constScanLine(y))[x]; // 原像素
                    如果(grayResult) // 输出灰度
                    {
                        常量 整数 gray = 钳制整数(整数((sumR + sumG + sumB) / 3.0 + bias + 0.5), 0, 255); // 平均
                        outLine[x] = qRgba(gray, gray, gray, qAlpha(p)); // 写入
                    }
                    否则 // 输出彩色
                    {
                        outLine[x] = qRgba(钳制整数(整数(sumR + bias + 0.5), 0, 255),
                                           钳制整数(整数(sumG + bias + 0.5), 0, 255),
                                           钳制整数(整数(sumB + bias + 0.5), 0, 255), qAlpha(p)); // 写入


                    
                    }
                }
            }
        });
        返回 output; // 返回


    
    }

    // Sobel
    QImage sobel(常量 QImage & 源图) // 边缘检测
    {
        QImage gray = toGrayscale(源图, 1, 1, 1);   // 先灰度
        常量 整数 w = gray.width();                 // 宽
        常量 整数 h = gray.height();                // 高
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    整数 gx = 0, gy = 0; // 梯度
                    常量 整数 kx[9] = {-1, 0, 1, -2, 0, 2, -1, 0, 1}; // 横向核
                    常量 整数 ky[9] = {-1, -2, -1, 0, 0, 0, 1, 2, 1}; // 纵向核
                    对于(整数 j = -1;
                    j <= 1;
                    ++j
                    ) // 3x3
                    {
                        常量 整数 yy = 钳制整数(y + j, 0, h - 1); // 邻域 y
                        常量 QRgb * line = reinterpret_cast<常量QRgb*>(gray.constScanLine(yy)); // 行
                        对于(整数 i = -1;
                        i <= 1;
                        ++i
                        ) // 3x3
                        {
                            常量 整数 xx = 钳制整数(x + i, 0, w - 1); // 邻域 x
                            常量 整数 v = qRed(line[xx]); // 灰度
                            常量 整数 idx = (j + 1) * 3 + (i + 1); // 核下标
                            gx += v * kx[idx]; // 横向梯度
                            gy += v * ky[idx]; // 纵向梯度
                        }
                    }
                    常量 整数 magnitude = 钳制整数(整数(std::sqrt(双精度(gx * gx + gy * gy))), 0, 255); // 幅值
                    outLine[x] = qRgba(magnitude, magnitude, magnitude, 255); // 写成灰度
                }
            }
        });
        返回 output; // 返回


    
    }

    // 边缘叠加
    QImage 边缘叠加(常量 QImage & 源图, 整数 threshold, 双精度 opacity) // 边缘叠加
    {
        QImage image = 转ARGB32(源图);                   // 统一格式
        常量 QImage edges = sobel(image);                // 边缘图
        常量 整数 w = image.width();                     // 宽
        常量 双精度 a = 钳制(opacity, 0.0, 1.0);         // 不透明度
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                常量 QRgb * edgeLine = reinterpret_cast<常量QRgb*>(edges.constScanLine(y)); // 边缘行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 整数 e = qRed(edgeLine[x]); // 边缘强度
                    如果(e < threshold) // 低于阈值
                    继续; // 跳过
                    常量 QRgb p = line[x]; // 原像素
                    常量 整数 r = 钳制整数(整数(qRed(p) * (1 - a) + 255 * a), 0, 255); // 红色叠加
                    常量 整数 g = 钳制整数(整数(qGreen(p) * (1 - a) * 0.6 + qGreen(p) * 0.4), 0, 255); // 压暗绿
                    常量 整数 b = 钳制整数(整数(qBlue(p) * (1 - a) * 0.6 + qBlue(p) * 0.4), 0, 255); // 压暗蓝
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 固定阈值
    QImage thresholdFixed(常量 QImage & 源图, 整数 threshold) // 固定阈值
    {
        QImage gray = toGrayscale(源图, 1, 1, 1);       // 灰度
        常量 整数 w = gray.width();                     // 宽
        并行按行(gray.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(gray.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 整数 v = qRed(p) > threshold ? 255 : 0; // 二值化
                    line[x] = qRgba(v, v, v, qAlpha(p)); // 写入
                }
            }
        });
        返回 gray; // 返回


    
    }

    // 自适应阈值
    QImage 自适应阈值(常量 QImage & 源图, 整数 & usedThreshold) // 自适应阈值
    {
        QImage gray = toGrayscale(源图, 1, 1, 1);   // 灰度
        长整型 长整型 sum = 0;                      // 亮度总和
        长整型 长整型 count = 0;                    // 像素数
        对于(整数 y = 0; y < gray.height(); y += 2) // 隔行采样加速
        {
            常量 QRgb * line = reinterpret_cast<常量QRgb*>(gray.constScanLine(y)); // 行
            对于(整数 x = 0; x < gray.width(); x += 2)                              // 隔列采样
            {
                sum += qRed(line[x]); // 累加
                ++count;              // 计数


            
            }
        }
        usedThreshold = count > 0 ? 整数(sum / count) : 128; // 平均亮度作阈值
        返回 thresholdFixed(gray, usedThreshold);            // 复用固定阈值


    
    }

    // 色调分离
    QImage posterize(常量 QImage & 源图, 整数 levels) // 色调分离
    {
        QImage image = 转ARGB32(源图);         // 统一格式
        常量 整数 n = 钳制整数(levels, 2, 32); // 级数限制
        整数 lut[256];                         // LUT
        对于(整数 i = 0; i < 256; ++i)         // 构建
        {
            常量 整数 level = 整数(std::lround(双精度(i) / 255.0 * (n - 1))); // 量化
            lut[i] = 整数(std::lround(双精度(level) / (n - 1) * 255.0));      // 反量化


        
        }
        返回 applyChannelLuts(image, lut, lut, lut); // 应用


    
    }

    // 伪彩色
    QImage pseudoColor(常量 QImage & 源图) // 伪彩色
    {
        QImage image = 转ARGB32(源图);                   // 统一格式
        常量 整数 w = image.width();                     // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 双精度 luma = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    常量 双精度 hue = 270.0 - 270.0 * luma; // 紫→红→黄→绿→青 的映射
                    双精度 r = 0, g = 0, b = 0; // RGB
                    HSV转RGB(hue, 0.85, 钳制(0.25 + luma * 0.9, 0.0, 1.0), r, g, b); // HSV→RGB
                    line[x] = qRgba(单位转字节(r), 单位转字节(g), 单位转字节(b), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 对数变换
    QImage toneLog(常量 QImage & 源图, 双精度 strength) // 对数
    {
        QImage image = 转ARGB32(源图);             // 统一格式
        常量 双精度 k = 钳制(strength, 0.0, 1.0);  // 强度
        常量 双精度 denom = std::log(1.0 + 255.0); // 归一化分母
        整数 lut[256];                             // LUT
        对于(整数 i = 0; i < 256; ++i)             // 构建
        {
            常量 双精度 logV = std::log(1.0 + i) / denom * 255.0;      // 对数曲线
            lut[i] = 单位转字节(线性插值(i / 255.0, logV / 255.0, k)); // 与线性混合


        
        }
        返回 applyChannelLuts(image, lut, lut, lut); // 应用


    
    }

    // 反色
    QImage invert(常量 QImage & 源图) // 反色
    {
        QImage image = 转ARGB32(源图);               // 统一格式
        整数 lut[256];                               // LUT
        对于(整数 i = 0; i < 256; ++i)               // 构建
        lut[i] = 255 - i;                            // 反相
        返回 applyChannelLuts(image, lut, lut, lut); // 应用


    
    }

    // 对比拉伸
    QImage contrastStretch(常量 QImage & 源图, 整数 param) // 对比拉伸
    {
        QImage image = 转ARGB32(源图);                      // 统一格式
        常量 双精度 knee = 钳制(param / 100.0, 0.05, 0.45); // 拐点
        整数 lut[256];                                      // LUT
        对于(整数 i = 0; i < 256; ++i)                      // 构建
        {
            常量 双精度 x = i / 255.0;                   // 输入
            双精度 y = 0.0;                              // 输出
            如果(x < knee) // 暗部
            y = x * (knee / std::max(1e-4, knee)) * 0.5; // 压暗
            否则 如果(x > 1.0 - knee) // 亮部
            y = 1.0 - (1.0 - x) * 0.5;               // 提亮
            否则                                         // 中间
            y = 0.5 + (x - 0.5) * 1.6;               // 拉开对比
            lut[i] = 单位转字节(y);                      // 写入


        
        }
        返回 applyChannelLuts(image, lut, lut, lut); // 应用


    
    }

    // 像素化
    QImage pixelate(常量 QImage & 源图, 整数 block) // 像素化
    {
        QImage image = 转ARGB32(源图);              // 统一格式
        常量 整数 b = 钳制整数(block, 2, 256);      // 块大小
        常量 整数 w = image.width();                // 宽
        常量 整数 h = image.height();               // 高
        QImage output(w, h, QImage::Format_ARGB32); // 输出
        对于(整数 by = 0; by < h; by += b)          // 逐块行
        {
            对于(整数 bx = 0; bx < w; bx += b) // 逐块列
            {
                常量 整数 x1 = std::min(w, bx + b);               // 块右
                常量 整数 y1 = std::min(h, by + b);               // 块下
                长整型 长整型 r = 0, g = 0, bl = 0, a = 0, n = 0; // 累加
                对于(整数 y = by; y < y1; ++y)                    // 块内行
                {
                    常量 QRgb * line = reinterpret_cast<常量QRgb*>(image.constScanLine(y)); // 行
                    对于(整数 x = bx; x < x1; ++x)                                           // 块内列
                    {
                        常量 QRgb p = line[x]; // 像素
                        r += qRed(p);
                        g += qGreen(p);
                        bl += qBlue(p);
                        a += qAlpha(p);
                        ++n; // 累加


                    
                    }
                }
                常量 QRgb avg = qRgba(整数(r / n), 整数(g / n), 整数(bl / n), 整数(a / n)); // 平均色
                对于(整数 y = by; y < y1; ++y)                                              // 填充块
                {
                    QRgb * line = reinterpret_cast<QRgb*>(output.scanLine(y)); // 输出行
                    对于(整数 x = bx; x < x1; ++x)                             // 块内列
                    line[x] = avg;                                             // 写平均色


                
                }
            }
        }
        返回 output; // 返回


    
    }

    // 浮雕
    QImage emboss(常量 QImage & 源图) // 浮雕
    {
        常量 双精度 kernel[9] = {-2, -1, 0, -1, 1, 1, 0, 1, 2}; // 浮雕核
        QImage result = convolve3x3(源图, kernel, 128.0, 真);   // 卷积
        返回 result;                                            // 返回


    
    }

    // 素描
    QImage sketch(常量 QImage & 源图) // 素描
    {
        QImage gray = toGrayscale(源图, 1, 1, 1);       // 灰度
        QImage inverted = invert(gray);                 // 反相
        QImage blurred = gaussianBlur(inverted, 6.0);   // 大模糊
        常量 整数 w = gray.width();                     // 宽
        并行按行(gray.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(gray.scanLine(y)); // 灰度行
                常量 QRgb * bLine = reinterpret_cast<常量QRgb*>(blurred.constScanLine(y)); // 模糊行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 整数 g = qRed(line[x]); // 灰度值
                    常量 整数 b = qRed(bLine[x]); // 模糊值
                    常量 整数 dodge = b >= 255 ? 255 : std::min(255, 整数(g * 255.0 / (255 - b + 1))); // 颜色减淡
                    line[x] = qRgba(dodge, dodge, dodge, qAlpha(line[x])); // 写入
                }
            }
        });
        返回 gray; // 返回


    
    }

    // 双色调
    QImage duotone(常量 QImage & 源图, 常量 QColor & shadow, 常量 QColor & highlight) // 双色调
    {
        QImage image = 转ARGB32(源图);                                                 // 统一格式
        常量 整数 w = image.width();                                                   // 宽
        常量 整数 sr = shadow.red(), sg = shadow.green(), sb = shadow.blue();          // 暗部颜色
        常量 整数 hr = highlight.red(), hg = highlight.green(), hb = highlight.blue(); // 亮部颜色
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 双精度 t = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    line[x] = qRgba(整数(sr + (hr - sr) * t), 整数(sg + (hg - sg) * t),
                                    整数(sb + (hb - sb) * t), qAlpha(p)); // 插值
                }
            }
        });
        返回 image; // 返回


    
    }

    // 暗角
    QImage vignette(常量 QImage & 源图, 双精度 amount, 双精度 midpoint, 双精度 feather) // 暗角
    {
        QImage image = 转ARGB32(源图);                           // 统一格式
        如果(image.isNull() || std::fabs(amount) < 1e-6) // 无需处理
        返回 image;                                              // 返回
        常量 整数 w = image.width();                             // 宽
        常量 整数 h = image.height();                            // 高
        常量 双精度 cx = (w - 1) / 2.0;                          // 中心
        常量 双精度 cy = (h - 1) / 2.0;                          // 中心
        常量 双精度 maxDist = std::sqrt(cx * cx + cy * cy);      // 最大距离
        常量 双精度 mid = 钳制(midpoint / 100.0, 0.05, 0.95);    // 起始位置
        常量 双精度 featherK = 钳制(feather / 100.0, 0.01, 1.0); // 羽化
        常量 双精度 strength = amount / 100.0;                   // 强度
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 双精度 dx = (x - cx) / maxDist; // 归一化距离 x
                    常量 双精度 dy = (y - cy) / maxDist; // 归一化距离 y
                    常量 双精度 dist = std::sqrt(dx * dx + dy * dy); // 距离
                    常量 双精度 t = 平滑阶梯(mid, mid + featherK, dist); // 平滑遮罩
                    常量 双精度 factor = 1.0 + strength * t; // 正数压暗，负数提亮
                    常量 QRgb p = line[x]; // 像素
                    line[x] = qRgba(单位转字节(qRed(p) / 255.0 * factor),
                                    单位转字节(qGreen(p) / 255.0 * factor),
                                    单位转字节(qBlue(p) / 255.0 * factor), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 柔光
    QImage softGlow(常量 QImage & 源图, 双精度 threshold, 双精度 amount, 双精度 radius) // 柔光
    {
        QImage image = 转ARGB32(源图);                                    // 统一格式
        如果(amount <= 0.0) // 无强度
        返回 image;                                                       // 返回
        常量 QImage blurred = gaussianBlur(image, std::max(2.0, radius)); // 模糊
        常量 双精度 thr = 钳制(threshold / 100.0, 0.0, 1.0);              // 阈值
        常量 双精度 k = 钳制(amount / 100.0, 0.0, 1.0);                   // 强度
        常量 整数 w = image.width();                                      // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                常量 QRgb * bLine = reinterpret_cast<常量QRgb*>(blurred.constScanLine(y)); // 模糊行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 QRgb b = bLine[x]; // 模糊像素
                    常量 双精度 luma = xuLuma709(qRed(b), qGreen(b), qBlue(b)) / 255.0; // 模糊亮度
                    常量 双精度 mask = 平滑阶梯(thr, 1.0, luma); // 只让高光溢出
                    常量 双精度 r = qRed(p) + qRed(b) * mask * k * 0.6; // 红
                    常量 双精度 g = qGreen(p) + qGreen(b) * mask * k * 0.6; // 绿
                    常量 双精度 bl = qBlue(p) + qBlue(b) * mask * k * 0.6; // 蓝
                    line[x] = qRgba(单位转字节(r / 255.0), 单位转字节(g / 255.0),
                                    单位转字节(bl / 255.0), qAlpha(p)); // 写入（屏幕混合）
                }
            }
        });
        返回 image; // 返回


    
    }

    // 光晕
    QImage halation(常量 QImage & 源图, 双精度 amount, 双精度 scale, 双精度 protectEv) // 光晕
    {
        QImage image = 转ARGB32(源图);                                                             // 统一格式
        如果(amount <= 0.0) // 无强度
        返回 image;                                                                                // 返回
        常量 双精度 k = 钳制(amount / 100.0, 0.0, 1.0);                                            // 强度
        常量 双精度 sigma = std::max(2.0, std::min(image.width(), image.height()) / 90.0 * scale); // 扩散半径
        常量 QImage blurred = gaussianBlur(image, sigma);                                          // 模糊高光
        常量 双精度 protect = 钳制(1.0 - protectEv / 10.0, 0.15, 1.0);                             // 高光保护
        常量 整数 w = image.width();                                                               // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                常量 QRgb * bLine = reinterpret_cast<常量QRgb*>(blurred.constScanLine(y)); // 模糊行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 QRgb b = bLine[x]; // 模糊
                    常量 双精度 luma = xuLuma709(qRed(b), qGreen(b), qBlue(b)) / 255.0; // 亮度
                    常量 双精度 mask = 平滑阶梯(0.55, 1.0, luma) * protect; // 高光掩膜
                    常量 整数 r = 钳制整数(整数(qRed(p) + 200 * mask * k), 0, 255); // 红溢出最多
                    常量 整数 g = 钳制整数(整数(qGreen(p) + 70 * mask * k), 0, 255); // 绿少量
                    常量 整数 bl = 钳制整数(整数(qBlue(p) + 25 * mask * k), 0, 255); // 蓝极少
                    line[x] = qRgba(r, g, bl, qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 眩光
    QImage glare(常量 QImage & 源图, 双精度 amount, 双精度 threshold) // 眩光
    {
        QImage image = 转ARGB32(源图);                                                                            // 统一格式
        如果(amount <= 0.0) // 无强度
        返回 image;                                                                                               // 返回
        常量 双精度 k = 钳制(amount / 100.0, 0.0, 1.0);                                                           // 强度
        常量 QImage blurred = gaussianBlur(image, std::max(6.0, std::min(image.width(), image.height()) / 25.0)); // 大范围模糊
        常量 双精度 thr = 钳制(threshold / 100.0, 0.0, 1.0);                                                      // 阈值
        常量 整数 w = image.width();                                                                              // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                常量 QRgb * bLine = reinterpret_cast<常量QRgb*>(blurred.constScanLine(y)); // 模糊行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 QRgb b = bLine[x]; // 模糊
                    常量 双精度 luma = xuLuma709(qRed(b), qGreen(b), qBlue(b)) / 255.0; // 亮度
                    常量 双精度 mask = 平滑阶梯(thr, 1.0, luma); // 高光掩膜
                    常量 整数 r = 钳制整数(整数(qRed(p) + 255 * mask * k * 0.5), 0, 255); // 泛白
                    常量 整数 g = 钳制整数(整数(qGreen(p) + 255 * mask * k * 0.5), 0, 255);
                    常量 整数 bl = 钳制整数(整数(qBlue(p) + 255 * mask * k * 0.5), 0, 255);
                    line[x] = qRgba(r, g, bl, qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 柔光镜
    QImage diffusion(常量 QImage & 源图, 整数 type, 双精度 strength) // 柔光镜
    {
        QImage image = 转ARGB32(源图);                                                                             // 统一格式
        如果(strength <= 0.0) // 无强度
        返回 image;                                                                                                // 返回
        常量 双精度 k = 钳制(strength / 100.0, 0.0, 1.0);                                                          // 强度
        常量 QImage blurred = gaussianBlur(image, std::max(2.0, std::min(image.width(), image.height()) / 120.0)); // 模糊
        常量 整数 w = image.width();                                                                               // 宽
        双精度 tintR = 1.0, tintG = 1.0, tintB = 1.0;                                                              // 颜色倾向
        如果(type == 0)
        {
            tintR = 1.05;
            tintG = 1.0;
            tintB = 0.94;
        
        
        
        
        
        
        
        
        
        } // 黑柔偏暖
        否则 如果(type == 1)
        {
            tintR = 1.02;
            tintG = 1.02;
            tintB = 1.02;
        
        
        
        
        
        
        
        
        
        } // 白柔中性
        否则
        {
            tintR = 1.04;
            tintG = 0.98;
            tintB = 1.06;
        
        
        
        
        
        
        
        
        
        } // 珠光偏洋红
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                常量 QRgb * bLine = reinterpret_cast<常量QRgb*>(blurred.constScanLine(y)); // 模糊行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 原像素
                    常量 QRgb b = bLine[x]; // 模糊
                    常量 双精度 r = qRed(p) * (1 - k * 0.6) + qRed(b) * k * 0.6 * tintR; // 混合
                    常量 双精度 g = qGreen(p) * (1 - k * 0.6) + qGreen(b) * k * 0.6 * tintG;
                    常量 双精度 bl = qBlue(p) * (1 - k * 0.6) + qBlue(b) * k * 0.6 * tintB;
                    line[x] = qRgba(单位转字节(r / 255.0), 单位转字节(g / 255.0),
                                    单位转字节(bl / 255.0), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 场景宽容度
    QImage sceneLatitude(常量 QImage & 源图, 双精度 highlightRoom, 双精度 shadowRoom, 双精度 rolloff) // 宽容度
    {
        QImage image = 转ARGB32(源图);                                        // 统一格式
        如果(std::fabs(highlightRoom) < 1e-6 && std::fabs(shadowRoom) < 1e-6) // 无需处理
        返回 image;                                                           // 返回
        常量 双精度 m = std::max(1.0, rolloff);                               // 过渡指数
        常量 整数 w = image.width();                                          // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 双精度 r = qRed(p) / 255.0; // 红
                    常量 双精度 g = qGreen(p) / 255.0; // 绿
                    常量 双精度 b = qBlue(p) / 255.0; // 蓝
                    常量 双精度 luma = xuLuma709f(r, g, b); // 亮度
                    双精度 mapped = luma; // 映射后亮度
                    如果(highlightRoom > 0.0 && luma > 0.5) // 高光压缩
                    {
                        常量 双精度 xNorm = (luma - 0.5) / 0.5; // 归一化
                        mapped = 0.5 + 0.5 * std::pow(xNorm, 1.0 / (1.0 + highlightRoom * 0.25)); // 软压缩
                    }
                    如果(shadowRoom > 0.0 && luma < 0.5) // 阴影提亮
                    {
                        常量 双精度 xNorm = (0.5 - luma) / 0.5; // 归一化
                        mapped = 0.5 - 0.5 * std::pow(xNorm, 1.0 + shadowRoom * 0.25); // 软提升
                    }
                    常量 双精度 ratio = luma > 1e-5 ? mapped / luma : 1.0; // 亮度比例
                    常量 双精度 scaled = 1.0 + (ratio - 1.0) * (1.0 / m); // 用 rolloff 调整混合
                    line[x] = qRgba(单位转字节(r * scaled), 单位转字节(g * scaled),
                                    单位转字节(b * scaled), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 对比遮罩
    QImage contrastMask(常量 QImage & 源图, 双精度 高光, 双精度 阴影) // 对比遮罩
    {
        QImage image = 转ARGB32(源图);                                                                         // 统一格式
        如果(std::fabs(高光) < 1e-6 && std::fabs(阴影) < 1e-6) // 无需处理
        返回 image;                                                                                            // 返回
        常量 QImage base = gaussianBlur(image, std::max(8.0, std::min(image.width(), image.height()) / 18.0)); // 低频
        常量 双精度 hi = 高光 / 100.0;                                                                         // 高光
        常量 双精度 sh = 阴影 / 100.0;                                                                         // 阴影
        常量 整数 w = image.width();                                                                           // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                常量 QRgb * bLine = reinterpret_cast<常量QRgb*>(base.constScanLine(y)); // 低频行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 QRgb bp = bLine[x]; // 低频
                    常量 双精度 local = xuLuma709(qRed(bp), qGreen(bp), qBlue(bp)) / 255.0; // 局部亮度
                    常量 双精度 highMask = 平滑阶梯(0.5, 1.0, local); // 高光权重
                    常量 双精度 lowMask = 1.0 - highMask; // 阴影权重
                    常量 双精度 delta = hi * highMask * 55.0 + sh * lowMask * 55.0; // 增益
                    line[x] = qRgba(钳制整数(整数(qRed(p) + delta), 0, 255),
                                    钳制整数(整数(qGreen(p) + delta), 0, 255),
                                    钳制整数(整数(qBlue(p) + delta), 0, 255), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 胶片颗粒
    QImage filmGrain(常量 QImage & 源图, 双精度 amount, 双精度 size, 双精度 roughness, 双精度 colorRatio) // 颗粒
    {
        QImage image = 转ARGB32(源图);                                // 统一格式
        如果(amount <= 0.0) // 无强度
        返回 image;                                                   // 返回
        常量 整数 w = image.width();                                  // 宽
        常量 整数 h = image.height();                                 // 高
        常量 双精度 k = 钳制(amount / 100.0, 0.0, 1.0) * 42.0;        // 基础幅度
        常量 双精度 block = 钳制(size, 0.5, 4.0);                     // 颗粒尺寸
        常量 双精度 rough = 钳制(roughness / 100.0, 0.0, 1.0);        // 粗糙度
        常量 双精度 color = 钳制(colorRatio / 100.0, 0.0, 1.0);       // 彩色比例
        常量 整数 step = std::max(1, 整数(std::lround(block * 1.5))); // 采样步长
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 双精度 luma = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    常量 双精度 weight = 0.35 + 0.65 * (1.0 - std::fabs(luma - 0.5) * 2.0); // 中间调颗粒最明显
                    常量 双精度 n0 = noiseHash(x / step, y / step, 1337); // 颗粒噪声
                    常量 双精度 n1 = noiseHash(x / step, y / step, 7331); // 彩色噪声 1
                    常量 双精度 n2 = noiseHash(x / step, y / step, 4242); // 彩色噪声 2
                    常量 双精度 mono = n0 * k * weight * (1.0 - rough * 0.3); // 单色颗粒
                    常量 双精度 cr = 线性插值(mono, n1 * k * weight, color); // 彩色红
                    常量 双精度 cg = 线性插值(mono, n2 * k * weight, color); // 彩色绿
                    常量 双精度 cb = 线性插值(mono, n0 * k * weight, color); // 彩色蓝
                    line[x] = qRgba(钳制整数(整数(qRed(p) + cr), 0, 255),
                                    钳制整数(整数(qGreen(p) + cg), 0, 255),
                                    钳制整数(整数(qBlue(p) + cb), 0, 255), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 八色区 HSL
    QImage applyHslBands(常量 QImage & 源图, 常量 双精度 hue[8], 常量 双精度 sat[8], 常量 双精度 lum[8]) // HSL
    {
        QImage image = 转ARGB32(源图);                   // 统一格式
        常量 整数 w = image.width();                     // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    QRgb p = line[x]; // 像素
                    双精度 r = qRed(p) / 255.0; // 红
                    双精度 g = qGreen(p) / 255.0; // 绿
                    双精度 b = qBlue(p) / 255.0; // 蓝
                    双精度 h = 0, s = 0, v = 0; // HSV
                    RGB转HSV(r, g, b, h, s, v); // 转 HSV
                    常量 整数 band = 钳制整数(整数(h / 45.0), 0, 7); // 45 度一个区
                    常量 双精度 center = band * 45.0 + 22.5; // 区中心
                    双精度 distance = std::fabs(h - center); // 距中心
                    如果(distance > 180.0)
                    distance = 360.0 - distance; // 环形距离
                    常量 双精度 weight = std::max(0.0, 1.0 - distance / 30.0); // 平滑权重
                    如果(weight > 0.0) // 只影响本区
                    {
                        h = std::fmod(h + hue[band] * 0.3 * weight + 360.0, 360.0); // 色相
                        s = 钳制(s * (1.0 + sat[band] / 100.0 * weight), 0.0, 1.0); // 饱和
                        v = 钳制(v * (1.0 + lum[band] / 100.0 * weight), 0.0, 1.0); // 明度
                        HSV转RGB(h, s, v, r, g, b); // 转回 RGB
                    }
                    line[x] = qRgba(单位转字节(r), 单位转字节(g), 单位转字节(b), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 分离色调
    QImage applySplitTone(常量 QImage & 源图, 双精度 shadowHue, 双精度 shadowSat,
                          双精度 highlightHue, 双精度 highlightSat, 双精度 balance) // 分离色调
    {
        QImage image = 转ARGB32(源图);                                     // 统一格式
        如果(shadowSat <= 0.0 && highlightSat <= 0.0) // 无需处理
        返回 image;                                                        // 返回
        双精度 sr = 0, sg = 0, sb = 0, hr = 0, hg = 0, hb = 0;             // 两端颜色
        HSV转RGB(shadowHue, 1.0, 1.0, sr, sg, sb);                         // 阴影颜色
        HSV转RGB(highlightHue, 1.0, 1.0, hr, hg, hb);                      // 高光颜色
        常量 双精度 split = 钳制(0.5 + balance / 200.0, 0.0, 1.0);         // 分界
        常量 双精度 sAmount = 钳制(shadowSat / 100.0, 0.0, 1.0) * 0.35;    // 阴影强度
        常量 双精度 hAmount = 钳制(highlightSat / 100.0, 0.0, 1.0) * 0.35; // 高光强度
        常量 整数 w = image.width();                                       // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 双精度 luma = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    常量 双精度 shadowMask = (1.0 - 平滑阶梯(0.0, split, luma)) * sAmount; // 阴影权重
                    常量 双精度 highMask = 平滑阶梯(split, 1.0, luma) * hAmount; // 高光权重
                    常量 整数 r = 钳制整数(
                        整数(qRed(p) * (1 - shadowMask - highMask) + sr * 255 * shadowMask + hr * 255 * highMask), 0,
                        255); // 红
                    常量 整数 g = 钳制整数(
                        整数(qGreen(p) * (1 - shadowMask - highMask) + sg * 255 * shadowMask + hg * 255 * highMask), 0,
                        255); // 绿
                    常量 整数 b = 钳制整数(
                        整数(qBlue(p) * (1 - shadowMask - highMask) + sb * 255 * shadowMask + hb * 255 * highMask), 0,
                        255); // 蓝
                    line[x] = qRgba(r, g, b, qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 三色调平衡
    QImage applyColorBalance(常量 QImage & 源图, 常量 双精度 shadow[3], 常量 双精度 mid[3], 常量 双精度 high[3]) // 颜色平衡
    {
        QImage image = 转ARGB32(源图);                   // 统一格式
        常量 整数 w = image.width();                     // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 双精度 luma = xuLuma709(qRed(p), qGreen(p), qBlue(p)) / 255.0; // 亮度
                    常量 双精度 sw = (1.0 - luma) * (1.0 - luma); // 阴影权重
                    常量 双精度 mw = 1.0 - std::fabs(luma - 0.5) * 2.0; // 中间调权重
                    常量 双精度 hw = luma * luma; // 高光权重
                    常量 双精度 r = qRed(p) + (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2; // 红偏移
                    常量 双精度 g = qGreen(p) + (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2; // 绿偏移
                    常量 双精度 b = qBlue(p) + (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2; // 蓝偏移
                    line[x] = qRgba(单位转字节(r / 255.0), 单位转字节(g / 255.0),
                                    单位转字节(b / 255.0), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }

    // 灰世界白平衡
    空类型 estimateGrayWorld(常量 QImage & 源图, 双精度 & gainR, 双精度 & gainG, 双精度 & gainB) // 灰世界
    {
        长整型 长整型 sumR = 0, sumG = 0, sumB = 0, count = 0; // 累加器
        常量 整数 stepX = std::max(1, 源图.width() / 320);     // 采样步长
        常量 整数 stepY = std::max(1, 源图.height() / 240);    // 采样步长
        对于(整数 y = 0; y < 源图.height(); y += stepY)        // 逐行采样
        {
            常量 QRgb * line = reinterpret_cast<常量QRgb*>(源图.constScanLine(y)); // 行
            对于(整数 x = 0; x < 源图.width(); x += stepX)                          // 逐列采样
            {
                常量 QRgb p = line[x];                                          // 像素
                常量 整数 luma = 整数(xuLuma709(qRed(p), qGreen(p), qBlue(p))); // 亮度
                如果(luma < 20 || luma > 240) // 排除过黑过白
                继续;                                                           // 跳过
                sumR += qRed(p);                                                // 红
                sumG += qGreen(p);                                              // 绿
                sumB += qBlue(p);                                               // 蓝
                ++count;                                                        // 计数


            
            }
        }
        常量 双精度 avgR = count ? 双精度(sumR) / count : 128.0; // 平均红
        常量 双精度 avgG = count ? 双精度(sumG) / count : 128.0; // 平均绿
        常量 双精度 avgB = count ? 双精度(sumB) / count : 128.0; // 平均蓝
        常量 双精度 gray = (avgR + avgG + avgB) / 3.0;           // 目标灰
        gainR = 钳制(gray / std::max(1.0, avgR), 0.4, 2.5);      // 红增益
        gainG = 钳制(gray / std::max(1.0, avgG), 0.4, 2.5);      // 绿增益
        gainB = 钳制(gray / std::max(1.0, avgB), 0.4, 2.5);      // 蓝增益


    
    }

    // 自动曝光
    双精度 estimateAutoExposureEv(常量 QImage & 源图) // 自动曝光
    {
        常量 整数 stepX = std::max(1, 源图.width() / 400);                                     // 采样步长
        常量 整数 stepY = std::max(1, 源图.height() / 300);                                    // 采样步长
        std::vector<整数> samples;                                                             // 亮度样本
        samples.reserve(size_t(源图.width() / stepX + 1) * size_t(源图.height() / stepY + 1)); // 预分配
        对于(整数 y = 0; y < 源图.height(); y += stepY)                                        // 逐行
        {
            常量 QRgb * line = reinterpret_cast<常量QRgb*>(源图.constScanLine(y)); // 行
            对于(整数 x = 0; x < 源图.width(); x += stepX)                          // 逐列
            {
                常量 QRgb p = line[x];                                            // 像素
                samples.push_back(整数(xuLuma709(qRed(p), qGreen(p), qBlue(p)))); // 收集亮度


            
            }
        }
        如果(samples.empty()) // 没有样本
        返回 0.0;                                                                               // 不调整
        std::nth_element(samples.begin(), samples.begin() + samples.size() / 2, samples.end()); // 中位数
        常量 双精度 median = std::max(1.0, 双精度(samples[samples.size() / 2]));                // 中位亮度
        常量 双精度 target = 0.46 * 255.0;                                                      // 目标中灰
        返回 钳制(std::log2(target / median), -3.0, 3.0);                                       // 计算 EV


    
    }

    // 直方图
    直方图数据 histogram(常量 QImage & 源图) // 直方图
    {
        直方图数据 data;                                                          // 结果
        常量 整数 w = 源图.width();                                               // 宽
        常量 整数 h = 源图.height();                                              // 高
        如果(w <= 0 || h <= 0) // 空图
        返回 data;                                                                // 返回
        std::vector<整数> red(256, 0), green(256, 0), blue(256, 0), luma(256, 0); // 四条曲线
        并行按行(h, [&](整数 y0, 整数 y1)
        {
            // 并行统计
            std::vector<整数> lr(256, 0), lg(256, 0), lb(256, 0), ll(256, 0); // 线程局部
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                常量 QRgb * line = reinterpret_cast<常量QRgb*>(源图.constScanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    ++lr[qRed(p)]; // 红
                    ++lg[qGreen(p)]; // 绿
                    ++lb[qBlue(p)]; // 蓝
                    ++ll[钳制整数(整数(xuLuma709(qRed(p), qGreen(p), qBlue(p))), 0, 255)]; // 亮度
                }
            }
            // 合并到全局（加锁会拖慢，直接分区间并不安全，因此用临界区）
            静态 QMutex mergeMutex; // 合并锁
            QMutexLocker locker(&mergeMutex); // 加锁
            对于(整数 i = 0;
            i < 256;
            ++i
            ) // 合并通道
            {
                red[i] += lr[i]; // 红
                green[i] += lg[i]; // 绿
                blue[i] += lb[i]; // 蓝
                luma[i] += ll[i]; // 亮度
            }
        });
        对于(整数 i = 0; i < 256; ++i) // 复制结果
        {
            data.red[i] = red[i];                                                                   // 红
            data.green[i] = green[i];                                                               // 绿
            data.blue[i] = blue[i];                                                                 // 蓝
            data.luma[i] = luma[i];                                                                 // 亮度
            data.maxCount = std::max(data.maxCount, std::max(red[i], std::max(green[i], blue[i]))); // 最大值


        
        }
        返回 data; // 返回


    
    }

    // 平均颜色
    QColor averageColor(常量 QImage & 源图) // 平均色
    {
        长整型 长整型 r = 0, g = 0, b = 0, n = 0;           // 累加器
        常量 整数 stepX = std::max(1, 源图.width() / 200);  // 步长
        常量 整数 stepY = std::max(1, 源图.height() / 200); // 步长
        对于(整数 y = 0; y < 源图.height(); y += stepY)     // 逐行
        {
            常量 QRgb * line = reinterpret_cast<常量QRgb*>(源图.constScanLine(y)); // 行
            对于(整数 x = 0; x < 源图.width(); x += stepX)                          // 逐列
            {
                常量 QRgb p = line[x]; // 像素
                r += qRed(p);
                g += qGreen(p);
                b += qBlue(p);
                ++n; // 累加


            
            }
        }
        返回 n > 0 ? QColor(整数(r / n), 整数(g / n), 整数(b / n)) : QColor(0, 0, 0); // 返回平均值


    
    }

    // 色彩空间转换
    QImage convertColorSpace(常量 QImage & 源图, 常量 QString & targetSpace) // 色彩空间
    {
        QImage image = 转ARGB32(源图);                                                           // 统一格式
        如果(image.isNull()) // 空图
        返回 image;                                                                              // 返回
        常量 QString space = targetSpace.trimmed();                                              // 目标空间
        如果(space.isEmpty() || space.compare(QStringLiteral("sRGB"), Qt::CaseInsensitive) == 0) // 默认空间
        返回 image;                                                                              // 无需转换
        // 输入 sRGB 的线性化 + 矩阵，这里以 sRGB→目标 的近似矩阵实现
        双精度 targetMatrix[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 目标空间 RGB→XYZ
        双精度 伽马 = 2.2;                                    // 目标传递函数近似
        如果(space.compare(QStringLiteral("AdobeRGB"), Qt::CaseInsensitive) == 0)
        {
            常量 双精度 m[9] = {
                0.5767309, 0.1855540, 0.1881852,
                0.2973769, 0.6273491, 0.0752741,
                0.0270343, 0.0706872, 0.9911085
            }; // AdobeRGB 矩阵
            std::memcpy(targetMatrix, m, sizeof(m));              // 复制
            伽马 = 2.19921875;                                    // Adobe 伽马


        
        }
        否则 如果(space.compare(QStringLiteral("ProPhoto"), Qt::CaseInsensitive) == 0 || space.compare(
            QStringLiteral("ProPhoto RGB"), Qt::CaseInsensitive) == 0)
        {
            常量 双精度 m[9] = {
                0.7976749, 0.1351917, 0.0313534,
                0.2880402, 0.7118741, 0.0000857,
                0.0000000, 0.0000000, 0.8252100
            }; // ProPhoto 矩阵
            std::memcpy(targetMatrix, m, sizeof(m));              // 复制
            伽马 = 1.8;                                           // ProPhoto 伽马


        
        }
        否则 如果(space.compare(QStringLiteral("DisplayP3"), Qt::CaseInsensitive) == 0 || space.compare(
            QStringLiteral("P3"), Qt::CaseInsensitive) == 0)
        {
            常量 双精度 m[9] = {
                0.4865709, 0.2656677, 0.1982173,
                0.2289746, 0.6917385, 0.0792869,
                0.0000000, 0.0451134, 1.0439444
            }; // P3 矩阵
            std::memcpy(targetMatrix, m, sizeof(m));              // 复制
            伽马 = 2.2;                                           // P3 使用 sRGB 曲线，近似 2.2


        
        }
        否则 如果(space.compare(QStringLiteral("Rec2020"), Qt::CaseInsensitive) == 0 || space.compare(
            QStringLiteral("BT.2020"), Qt::CaseInsensitive) == 0)
        {
            常量 双精度 m[9] = {
                0.6369580, 0.1446169, 0.1688810,
                0.2627002, 0.6779981, 0.0593017,
                0.0000000, 0.0280727, 1.0609851
            }; // Rec2020 矩阵
            std::memcpy(targetMatrix, m, sizeof(m));              // 复制
            伽马 = 2.2;                                           // 近似


        
        }
        否则
        返回 image; // 未知空间不转换
        // 计算 sRGB→XYZ 矩阵
        常量 双精度 srgb[9] = {
            0.4124564, 0.3575761, 0.1804375,
            0.2126729, 0.7151522, 0.0721750,
            0.0193339, 0.1191920, 0.9503041
        }; // sRGB→XYZ
        // 计算目标 RGB→XYZ 的逆矩阵（XYZ→目标 RGB）
        自动 invert3x3 = [](常量 双精度 m[9], 双精度 out[9])
        {
            // 3x3 求逆
            常量 双精度 det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] -
                m[4] * m[6]); // 行列式
            如果(std::fabs(det) < 1e-12) // 奇异矩阵
            {
                out[0] = 1;
                out[1] = 0;
                out[2] = 0;
                out[3] = 0;
                out[4] = 1;
                out[5] = 0;
                out[6] = 0;
                out[7] = 0;
                out[8] = 1; // 单位矩阵
                返回; // 返回
            }
            常量 双精度 id = 1.0 / det; // 逆行列式
            out[0] = (m[4] * m[8] - m[5] * m[7]) * id; // 逆矩阵各项
            out[1] = (m[2] * m[7] - m[1] * m[8]) * id; // ...
            out[2] = (m[1] * m[5] - m[2] * m[4]) * id; // ...
            out[3] = (m[5] * m[6] - m[3] * m[8]) * id; // ...
            out[4] = (m[0] * m[8] - m[2] * m[6]) * id; // ...
            out[5] = (m[2] * m[3] - m[0] * m[5]) * id; // ...
            out[6] = (m[3] * m[7] - m[4] * m[6]) * id; // ...
            out[7] = (m[1] * m[6] - m[0] * m[7]) * id; // ...
            out[8] = (m[0] * m[4] - m[1] * m[3]) * id; // ...
        };
        双精度 targetInv[9];                // 目标逆矩阵
        invert3x3(targetMatrix, targetInv); // 求逆
        // 组合矩阵：sRGB→XYZ→目标 RGB
        双精度 combo[9];             // 组合结果
        对于(整数 i = 0; i < 3; ++i) // 行
        对于(整数 j = 0; j < 3; ++j) // 列
        {
            combo[i * 3 + j] = 0.0;                                     // 清零
            对于(整数 k = 0; k < 3; ++k)                                // 累加
            combo[i * 3 + j] += targetInv[i * 3 + k] * srgb[k * 3 + j]; // 矩阵乘法


        
        }
        常量 整数 w = image.width();                     // 宽
        并行按行(image.height(), [&](整数 y0, 整数 y1)
        {
            // 并行
            对于(整数 y = y0;
            y < y1;
            ++y
            ) // 每行
            {
                QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行
                对于(整数 x = 0;
                x < w;
                ++x
                ) // 每像素
                {
                    常量 QRgb p = line[x]; // 像素
                    常量 双精度 r = sRGB转线性(qRed(p) / 255.0); // 线性红
                    常量 双精度 g = sRGB转线性(qGreen(p) / 255.0); // 线性绿
                    常量 双精度 b = sRGB转线性(qBlue(p) / 255.0); // 线性蓝
                    双精度 rr = combo[0] * r + combo[1] * g + combo[2] * b; // 目标红
                    双精度 gg = combo[3] * r + combo[4] * g + combo[5] * b; // 目标绿
                    双精度 bb = combo[6] * r + combo[7] * g + combo[8] * b; // 目标蓝
                    rr = std::pow(钳制(rr, 0.0, 1.0), 1.0 / 伽马); // 目标编码
                    gg = std::pow(钳制(gg, 0.0, 1.0), 1.0 / 伽马); // 目标编码
                    bb = std::pow(钳制(bb, 0.0, 1.0), 1.0 / 伽马); // 目标编码
                    line[x] = qRgba(单位转字节(rr), 单位转字节(gg), 单位转字节(bb), qAlpha(p)); // 写入
                }
            }
        });
        返回 image; // 返回


    
    }
}