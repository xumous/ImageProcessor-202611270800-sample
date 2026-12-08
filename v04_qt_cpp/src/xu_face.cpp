// -----------------------------------------------------------------------------
// xu_face.cpp —— 人脸定位实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_face.h"                                                            // 自身接口
#include "xu_common.h"                                                          // 公共工具

#include <algorithm>                                                            // 算法
#include <cmath>                                                                // 数学
#include <vector>                                                               // 动态数组

namespace // 匿名命名空间，内部实现
{
    // 检测统一在 360 像素宽的缩略图上进行
    const int kProcessWidth = 360; // 处理宽度
    const int kSkinMinArea = 160; // 肤色块最小面积
    const int kMinFaceSize = 18; // 最小人脸边长

    // 掩膜膨胀：横向 + 纵向前缀和，复杂度与半径无关
    void maskDilate(std::vector<unsigned char>& mask, int w, int h, int radius)
    {
        if (radius < 1 || w < 1 || h < 1) // 参数无效
            return; // 返回
        std::vector<unsigned char> horizontal(mask.size(), 0); // 横向结果
        std::vector<int> prefix(w + 1, 0); // 行前缀
        for (int y = 0; y < h; ++y) // 逐行
        {
            prefix[0] = 0; // 重置
            for (int x = 0; x < w; ++x) // 构建前缀
                prefix[x + 1] = prefix[x] + (mask[y * w + x] ? 1 : 0); // 累加
            for (int x = 0; x < w; ++x) // 每列
            {
                const int left = std::max(0, x - radius); // 左边界
                const int right = std::min(w - 1, x + radius); // 右边界
                horizontal[y * w + x] = (prefix[right + 1] - prefix[left]) > 0 ? 1 : 0; // 有任意白点即白
            }
        }
        std::vector<unsigned char> vertical(mask.size(), 0); // 纵向结果
        std::vector<int> column(h + 1, 0); // 列前缀
        for (int x = 0; x < w; ++x) // 逐列
        {
            column[0] = 0; // 重置
            for (int y = 0; y < h; ++y) // 构建前缀
                column[y + 1] = column[y] + (horizontal[y * w + x] ? 1 : 0); // 累加
            for (int y = 0; y < h; ++y) // 每行
            {
                const int top = std::max(0, y - radius); // 上边界
                const int bottom = std::min(h - 1, y + radius); // 下边界
                vertical[y * w + x] = (column[bottom + 1] - column[top]) > 0 ? 1 : 0; // 有白点即白
            }
        }
        mask.swap(vertical); // 写回
    }

    // 掩膜腐蚀：反转 → 膨胀 → 反转
    void maskErode(std::vector<unsigned char>& mask, int w, int h, int radius)
    {
        for (unsigned char& value : mask) // 遍历
            value = value ? 0 : 1; // 反转
        maskDilate(mask, w, h, radius); // 膨胀
        for (unsigned char& value : mask) // 再反转
            value = value ? 0 : 1; // 恢复
    }

    // 连通域
    struct Blob // 连通块
    {
        QRect rect; // 外接矩形
        int area = 0; // 面积
    };

    // 四邻域连通域标记，返回面积不小于 minArea 的块
    std::vector<Blob> findBlobs(const std::vector<unsigned char>& mask, int w, int h, int minArea)
    {
        std::vector<Blob> blobs; // 结果
        std::vector<unsigned char> visited(mask.size(), 0); // 访问标记
        std::vector<int> stack; // 栈
        stack.reserve(2048); // 预分配
        const int dx[4] = {1, -1, 0, 0}; // 四邻域
        const int dy[4] = {0, 0, 1, -1}; // 四邻域
        for (int start = 0; start < w * h; ++start) // 扫描种子
        {
            if (!mask[start] || visited[start]) // 跳过
                continue; // 继续
            visited[start] = 1; // 标记
            stack.clear(); // 清栈
            stack.push_back(start); // 入栈
            int minX = w - 1, maxX = 0, minY = h - 1, maxY = 0, area = 0; // 边界与面积
            while (!stack.empty()) // 深度优先
            {
                const int index = stack.back(); // 取栈顶
                stack.pop_back(); // 弹出
                const int x = index % w; // 坐标 x
                const int y = index / w; // 坐标 y
                ++area; // 面积增加
                minX = std::min(minX, x);
                maxX = std::max(maxX, x); // 更新边界
                minY = std::min(minY, y);
                maxY = std::max(maxY, y); // 更新边界
                for (int k = 0; k < 4; ++k) // 四邻域
                {
                    const int nx = x + dx[k]; // 邻居 x
                    const int ny = y + dy[k]; // 邻居 y
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) // 越界
                        continue; // 跳过
                    const int next = ny * w + nx; // 下标
                    if (mask[next] && !visited[next]) // 未访问的肤色
                    {
                        visited[next] = 1; // 标记
                        stack.push_back(next); // 入栈
                    }
                }
            }
            if (area >= minArea) // 面积达标
            {
                Blob blob; // 构造块
                blob.rect = QRect(minX, minY, maxX - minX + 1, maxY - minY + 1); // 外接矩形
                blob.area = area; // 面积
                blobs.push_back(blob); // 加入
            }
        }
        return blobs; // 返回
    }

    // 肤色判定：YCbCr 范围 + RGB 约束
    inline bool isSkinColor(int r, int g, int b) // 肤色判断
    {
        const int y = (77 * r + 150 * g + 29 * b) >> 8; // 亮度
        if (y < 35) // 过暗
            return false; // 不是肤色
        const int cb = 128 + (-43 * r - 85 * g + 128 * b) / 256; // 蓝色差
        const int cr = 128 + (128 * r - 107 * g - 21 * b) / 256; // 红色差
        if (cb < 77 || cb > 127 || cr < 133 || cr > 173) // 色度范围
            return false; // 不是肤色
        const int maxV = std::max(r, std::max(g, b)); // 最大通道
        const int minV = std::min(r, std::min(g, b)); // 最小通道
        return r > 88 && g > 38 && b > 18 && maxV - minV > 15 && r - g > 10 && r - b > 15; // RGB 约束
    }

    // 掩膜转灰度图
    QImage maskToImage(const std::vector<unsigned char>& mask, int w, int h)
    {
        QImage image(w, h, QImage::Format_Grayscale8); // 灰度图
        for (int y = 0; y < h; ++y) // 逐行
            std::copy(mask.begin() + size_t(y) * w, mask.begin() + size_t(y) * w + w, image.scanLine(y)); // 复制
        return image; // 返回
    }
}

// 构造
XuFaceFinder::XuFaceFinder() // 构造
{
}

// 检测所有人脸
XuFaceResult XuFaceFinder::detect(const QImage& image) const // 检测
{
    XuFaceResult result; // 结果
    if (image.isNull() || image.width() < 32 || image.height() < 32) // 图太小
        return result; // 返回
    const QImage source = xuToArgb32(image); // 统一格式
    const int procW = std::min(kProcessWidth, source.width()); // 处理宽
    const int procH = std::max(1, int(std::lround(double(source.height()) * procW / source.width()))); // 处理高
    const QImage small = source.scaled(procW, procH, Qt::IgnoreAspectRatio, Qt::FastTransformation); // 缩略图
    std::vector<unsigned char> skin(size_t(procW) * procH, 0); // 肤色掩膜
    int skinCount = 0; // 肤色像素数
    for (int y = 0; y < procH; ++y) // 逐行
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(small.constScanLine(y)); // 行
        for (int x = 0; x < procW; ++x) // 逐列
        {
            const QRgb p = line[x]; // 像素
            if (isSkinColor(qRed(p), qGreen(p), qBlue(p))) // 是肤色
            {
                skin[size_t(y) * procW + x] = 1; // 标记
                ++skinCount; // 计数
            }
        }
    }
    result.skinPixels = skinCount; // 记录
    // 闭运算填补高光/阴影小洞
    maskDilate(skin, procW, procH, 2); // 膨胀
    maskErode(skin, procW, procH, 2); // 腐蚀
    result.skinMask = maskToImage(skin, procW, procH); // 保存掩膜
    const std::vector<Blob> blobs = findBlobs(skin, procW, procH, kSkinMinArea); // 连通域
    const double scaleX = double(source.width()) / procW; // 坐标缩放
    const double scaleY = double(source.height()) / procH; // 坐标缩放
    const int edgeX = std::max(2, procW / 60); // 边缘忽略
    const int edgeY = std::max(2, procH / 60); // 边缘忽略
    int bestArea = 0; // 最大面积
    for (const Blob& blob : blobs) // 遍历块
    {
        QRect candidate = blob.rect; // 候选框
        if (candidate.height() > candidate.width() * 3 / 2) // 过长
            candidate.setHeight(candidate.width() * 3 / 2); // 截断
        const double aspect = double(candidate.height()) / std::max(1, candidate.width()); // 长宽比
        if (aspect < 0.65 || aspect > 1.8) // 不像人脸
            continue; // 跳过
        if (candidate.width() < kMinFaceSize || candidate.height() < kMinFaceSize) // 太小
            continue; // 跳过
        if (candidate.left() <= edgeX || candidate.top() <= edgeY
            || candidate.right() >= procW - edgeX || candidate.bottom() >= procH - edgeY) // 贴边
            continue; // 跳过
        const QRect scaledRect(int(candidate.x() * scaleX), int(candidate.y() * scaleY),
                               int(candidate.width() * scaleX), int(candidate.height() * scaleY)); // 换算
        result.faces.append(scaledRect); // 加入
        if (blob.area > bestArea) // 更新最大
        {
            bestArea = blob.area; // 记录面积
            result.largest = scaledRect; // 记录矩形
        }
    }
    return result; // 返回
}

// 只取最大人脸
QRect XuFaceFinder::detectLargestFace(const QImage& image) const // 最大人脸
{
    return detect(image).largest; // 复用检测
}