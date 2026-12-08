// -----------------------------------------------------------------------------
// XuFace.h —— 纯手写人脸定位（肤色分割 + 连通域 + 长宽比打分）
// 作者：徐某
// 徐某不想为了“找人脸”背一整个深度学习框架，于是用最朴素的办法：
// 把人缩到 360 像素宽，找肤色，连成块，挑最像脸的那一块。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuImage.h"                                                           // 位图

namespace xu
{
    // 进入命名空间

    // 人脸检测结果。
    struct FaceResult // 结果
    {
        RECT largest = {0, 0, 0, 0}; // 最大人脸
        std::vector<RECT> faces; // 全部候选
        int skinPixels = 0; // 肤色像素数
    };

    // 检测器。
    class FaceFinder // 人脸定位
    {
    public:
        FaceResult detect(const Bitmap& image) const; // 检测全部
        RECT detectLargest(const Bitmap& image) const; // 最大一个
    };
} // namespace xu                                                              // 命名空间结束