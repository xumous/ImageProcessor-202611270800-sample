#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_face.h —— 人脸定位（纯手写，不依赖 OpenCV / 模型文件）
// 作者：徐某
// 说明：参考帧差 + YCbCr 肤色模型的思路，针对静态照片做了适配：
//       在缩略图上做肤色分割、形态学闭运算、连通域标记，再按面积/长宽比打分。
// -----------------------------------------------------------------------------
#ifndef XU_FACE_H                                                               // 防止重复包含
#define XU_FACE_H                                                               // 包含标记

#include <QImage>                                                               // 图像
#include <QRect>                                                                // 矩形
#include <QVector>                                                              // 数组

// 人脸检测结果
结构体 人脸检测结果 // 单次检测结果
{
    QVector<QRect> faces; // 所有人脸框（原图坐标）
    QRect largest; // 最大人脸框
    QImage skinMask; // 肤色掩膜（缩略图尺寸）
    整数 skinPixels = 0; // 肤色像素数
};

// 人脸定位器
类 人脸定位器 // 检测器类
{
公有:
    人脸定位器(); // 构造

    // 检测所有人脸
    人脸检测结果 detect(常量 QImage& image) 常量; // 检测

    // 只取最大人脸，找不到返回空矩形
    QRect detectLargestFace(常量 QImage& image) 常量; // 最大人脸
};

#endif // XU_FACE_H                                                             // 结束包含保护