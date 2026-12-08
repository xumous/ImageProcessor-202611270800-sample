// -----------------------------------------------------------------------------
// XuFace.cpp —— 人脸定位实现
// 作者：徐某
// 徐某说：肤色不是万能钥匙，但在这类家庭照片上，它通常比想象中靠谱。
// -----------------------------------------------------------------------------
#include "XuFace.h"                                                            // 自身声明

#include <algorithm>                                                           // 算法
#include <cmath>                                                               // 数学
#include <vector>                                                              // 数组

namespace xu
{
    // 进入命名空间

    namespace
    {
        // 匿名命名空间

        // 处理宽度：360 像素足够看清一张脸。
        constexpr int kProcessWidth = 360; // 处理宽
        constexpr int kSkinMinArea = 160; // 肤色块最小面积
        constexpr int kMinFaceSize = 18; // 最小脸边长

        // 膨胀：横向 + 纵向前缀和，复杂度与半径无关。
        void maskDilate(std::vector<uint8_t>& mask, int w, int h, int radius) // 膨胀
        {
            if (radius < 1 || w < 1 || h < 1) // 无效
                return; // 返回
            std::vector<uint8_t> horizontal(mask.size(), 0); // 横向
            std::vector<int> prefix(size_t(w) + 1, 0); // 前缀
            for (int y = 0; y < h; ++y) // 每行
            {
                prefix[0] = 0; // 重置
                for (int x = 0; x < w; ++x) prefix[x + 1] = prefix[x] + (mask[size_t(y) * w + x] ? 1 : 0); // 前缀
                for (int x = 0; x < w; ++x) // 每列
                {
                    const int left = std::max(0, x - radius); // 左
                    const int right = std::min(w - 1, x + radius); // 右
                    horizontal[size_t(y) * w + x] = (prefix[right + 1] - prefix[left]) > 0 ? 1 : 0; // 有白即白
                }
            }
            std::vector<uint8_t> vertical(mask.size(), 0); // 纵向
            std::vector<int> column(size_t(h) + 1, 0); // 列前缀
            for (int x = 0; x < w; ++x) // 每列
            {
                column[0] = 0; // 重置
                for (int y = 0; y < h; ++y) column[y + 1] = column[y] + (horizontal[size_t(y) * w + x] ? 1 : 0); // 前缀
                for (int y = 0; y < h; ++y) // 每行
                {
                    const int top = std::max(0, y - radius); // 上
                    const int bottom = std::min(h - 1, y + radius); // 下
                    vertical[size_t(y) * w + x] = (column[bottom + 1] - column[top]) > 0 ? 1 : 0; // 有白即白
                }
            }
            mask.swap(vertical); // 写回
        }

        // 腐蚀：反转→膨胀→反转。
        void maskErode(std::vector<uint8_t>& mask, int w, int h, int radius) // 腐蚀
        {
            for (uint8_t& v : mask) v = v ? 0 : 1; // 反转
            maskDilate(mask, w, h, radius); // 膨胀
            for (uint8_t& v : mask) v = v ? 0 : 1; // 反转
        }

        // 连通块。
        struct Blob // 块
        {
            RECT rect = {0, 0, 0, 0}; // 外接矩形
            int area = 0; // 面积
        };

        // 四邻域连通域。
        std::vector<Blob> findBlobs(const std::vector<uint8_t>& mask, int w, int h, int minArea) // 连通域
        {
            std::vector<Blob> blobs; // 结果
            std::vector<uint8_t> visited(mask.size(), 0); // 访问
            std::vector<int> stack; // 栈
            stack.reserve(2048); // 预留
            const int dx[4] = {1, -1, 0, 0}; // 四邻域
            const int dy[4] = {0, 0, 1, -1}; // 四邻域
            for (int start = 0; start < w * h; ++start) // 扫描
            {
                if (!mask[size_t(start)] || visited[size_t(start)]) // 跳过
                    continue; // 继续
                visited[size_t(start)] = 1; // 标记
                stack.clear(); // 清栈
                stack.push_back(start); // 入栈
                int minX = w - 1, maxX = 0, minY = h - 1, maxY = 0, area = 0; // 边界
                while (!stack.empty()) // 深度优先
                {
                    const int index = stack.back(); // 取
                    stack.pop_back(); // 弹
                    const int x = index % w; // x
                    const int y = index / w; // y
                    ++area; // 面积
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x); // 更新 x
                    minY = std::min(minY, y);
                    maxY = std::max(maxY, y); // 更新 y
                    for (int k = 0; k < 4; ++k) // 四邻域
                    {
                        const int nx = x + dx[k]; // 邻居 x
                        const int ny = y + dy[k]; // 邻居 y
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h) // 越界
                            continue; // 跳过
                        const int next = ny * w + nx; // 下标
                        if (mask[size_t(next)] && !visited[size_t(next)]) // 未访问肤色
                        {
                            visited[size_t(next)] = 1; // 标记
                            stack.push_back(next); // 入栈
                        }
                    }
                }
                if (area >= minArea) // 面积达标
                {
                    Blob blob; // 块
                    blob.rect = {minX, minY, maxX + 1, maxY + 1}; // 矩形（右下不含）
                    blob.area = area; // 面积
                    blobs.push_back(blob); // 加入
                }
            }
            return blobs; // 返回
        }

        // 肤色判定：YCbCr 范围 + RGB 约束。
        inline bool isSkinColor(int r, int g, int b) // 肤色
        {
            const int y = (77 * r + 150 * g + 29 * b) >> 8; // 亮度
            if (y < 35) // 过暗
                return false; // 不是
            const int cb = 128 + (-43 * r - 85 * g + 128 * b) / 256; // 蓝色差
            const int cr = 128 + (128 * r - 107 * g - 21 * b) / 256; // 红色差
            if (cb < 77 || cb > 127 || cr < 133 || cr > 173) // 范围
                return false; // 不是
            const int maxV = std::max(r, std::max(g, b)); // 最大
            const int minV = std::min(r, std::min(g, b)); // 最小
            return r > 88 && g > 38 && b > 18 && maxV - minV > 15 && r - g > 10 && r - b > 15; // RGB 约束
        }
    } // namespace                                                                  // 匿名结束

    // 检测全部。
    FaceResult FaceFinder::detect(const Bitmap& image) const // 检测
    {
        FaceResult result; // 结果
        if (image.empty() || image.width < 32 || image.height < 32) // 太小
            return result; // 返回
        const int procW = std::min(kProcessWidth, image.width); // 处理宽
        const int procH = std::max(1, int(std::lround(double(image.height) * procW / image.width))); // 高
        const Bitmap thumb = ops::resample(image, procW, procH); // 缩略图
        std::vector<uint8_t> skin(size_t(procW) * procH, 0); // 掩膜
        int skinCount = 0; // 计数
        for (int y = 0; y < procH; ++y) // 每行
            for (int x = 0; x < procW; ++x) // 每列
            {
                const uint32_t p = thumb.at(x, y); // 像素
                if (isSkinColor(pixR(p), pixG(p), pixB(p))) // 是肤色
                {
                    skin[size_t(y) * procW + x] = 1; // 标记
                    ++skinCount; // 计数
                }
            }
        result.skinPixels = skinCount; // 记录
        maskDilate(skin, procW, procH, 2); // 膨胀
        maskErode(skin, procW, procH, 2); // 腐蚀
        const std::vector<Blob> blobs = findBlobs(skin, procW, procH, kSkinMinArea); // 连通域
        const double scaleX = double(image.width) / procW; // 缩放
        const double scaleY = double(image.height) / procH; // 缩放
        const int edgeX = std::max(2, procW / 60); // 边距
        const int edgeY = std::max(2, procH / 60); // 边距
        int bestArea = 0; // 最大面积
        for (const Blob& blob : blobs) // 遍历
        {
            RECT candidate = blob.rect; // 候选
            int cw = candidate.right - candidate.left; // 宽
            int ch = candidate.bottom - candidate.top; // 高
            if (ch > cw * 3 / 2) // 过长
            {
                ch = cw * 3 / 2; // 截断
                candidate.bottom = candidate.top + ch; // 更新
            }
            const double aspect = double(ch) / std::max(1, cw); // 长宽比
            if (aspect < 0.65 || aspect > 1.8) // 不像脸
                continue; // 跳过
            if (cw < kMinFaceSize || ch < kMinFaceSize) // 太小
                continue; // 跳过
            if (candidate.left <= edgeX || candidate.top <= edgeY
                || candidate.right >= procW - edgeX || candidate.bottom >= procH - edgeY) // 贴边
                continue; // 跳过
            RECT scaled = {
                int(candidate.left * scaleX), int(candidate.top * scaleY),
                int(candidate.right * scaleX), int(candidate.bottom * scaleY)
            }; // 换算
            result.faces.push_back(scaled); // 加入
            if (blob.area > bestArea) // 更新最大
            {
                bestArea = blob.area; // 记录
                result.largest = scaled; // 记录
            }
        }
        return result; // 返回
    }

    // 只取最大。
    RECT FaceFinder::detectLargest(const Bitmap& image) const // 最大
    {
        return detect(image).largest; // 复用
    }
} // namespace xu                                                              // 命名空间结束