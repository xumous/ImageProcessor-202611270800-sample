#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_face.cpp —— 人脸定位实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_face.h"                                                            // 自身接口
#include "xu_common.h"                                                          // 公共工具

#include <algorithm>                                                            // 算法
#include <cmath>                                                                // 数学
#include <vector>                                                               // 动态数组

命名空间 // 匿名命名空间，内部实现



{
    // 检测统一在 360 像素宽的缩略图上进行
    常量 整数 kProcessWidth = 360; // 处理宽度
    常量 整数 kSkinMinArea = 160; // 肤色块最小面积
    常量 整数 kMinFaceSize = 18; // 最小人脸边长

    // 掩膜膨胀：横向 + 纵向前缀和，复杂度与半径无关
    空类型 maskDilate(std::vector < 无符号 字符 > &mask, 整数 w, 整数 h, 整数 radius)
    {
        如果(radius < 1 || w < 1 || h < 1) // 参数无效
        返回; // 返回
        std::vector < 无符号
        字符 > horizontal(mask.size(), 0); // 横向结果
        std::vector<整数> prefix(w + 1, 0); // 行前缀
        对于(整数 y = 0;
        y < h;
        ++y
        ) // 逐行
        {
            prefix[0] = 0; // 重置
            对于(整数 x = 0;
            x < w;
            ++x
            ) // 构建前缀
            prefix[x + 1] = prefix[x] + (mask[y * w + x] ? 1 : 0); // 累加
            对于(整数 x = 0;
            x < w;
            ++x
            ) // 每列
            {
                常量 整数 left = std::max(0, x - radius); // 左边界
                常量 整数 right = std::min(w - 1, x + radius); // 右边界
                horizontal[y * w + x] = (prefix[right + 1] - prefix[left]) > 0 ? 1 : 0; // 有任意白点即白
            }
        }
        std::vector < 无符号
        字符 > vertical(mask.size(), 0); // 纵向结果
        std::vector<整数> column(h + 1, 0); // 列前缀
        对于(整数 x = 0;
        x < w;
        ++x
        ) // 逐列
        {
            column[0] = 0; // 重置
            对于(整数 y = 0;
            y < h;
            ++y
            ) // 构建前缀
            column[y + 1] = column[y] + (horizontal[y * w + x] ? 1 : 0); // 累加
            对于(整数 y = 0;
            y < h;
            ++y
            ) // 每行
            {
                常量 整数 top = std::max(0, y - radius); // 上边界
                常量 整数 bottom = std::min(h - 1, y + radius); // 下边界
                vertical[y * w + x] = (column[bottom + 1] - column[top]) > 0 ? 1 : 0; // 有白点即白
            }
        }
        mask.swap(vertical); // 写回
    }

    // 掩膜腐蚀：反转 → 膨胀 → 反转
    空类型 maskErode(std::vector < 无符号 字符 > &mask, 整数 w, 整数 h, 整数 radius)
    {
        对于(无符号 字符 & value: mask) // 遍历
        value = value ? 0 : 1; // 反转
        maskDilate(mask, w, h, radius); // 膨胀
        对于(无符号 字符 & value: mask) // 再反转
        value = value ? 0 : 1; // 恢复
    }

    // 连通域
    结构体 Blob // 连通块
    {
        QRect rect; // 外接矩形
        整数 area = 0; // 面积
    };

    // 四邻域连通域标记，返回面积不小于 minArea 的块
    std::vector < Blob > findBlobs(常量 std::vector < 无符号 字符 > &mask, 整数 w, 整数 h, 整数 minArea)
    {
        std::vector < Blob > blobs; // 结果
        std::vector < 无符号
        字符 > visited(mask.size(), 0); // 访问标记
        std::vector<整数> stack; // 栈
        stack.reserve(2048); // 预分配
        常量 整数 dx[4] = {1, -1, 0, 0}; // 四邻域
        常量 整数 dy[4] = {0, 0, 1, -1}; // 四邻域
        对于(整数 start = 0;
        start < w * h;
        ++start
        ) // 扫描种子
        {
            如果(!mask[start] || visited[start]) // 跳过
            继续; // 继续
            visited[start] = 1; // 标记
            stack.clear(); // 清栈
            stack.push_back(start); // 入栈
            整数 minX = w - 1, maxX = 0, minY = h - 1, maxY = 0, area = 0; // 边界与面积
            当(!stack.empty()) // 深度优先
            {
                常量 整数 index = stack.back(); // 取栈顶
                stack.pop_back(); // 弹出
                常量 整数 x = index % w; // 坐标 x
                常量 整数 y = index / w; // 坐标 y
                ++area; // 面积增加
                minX = std::min(minX, x);
                maxX = std::max(maxX, x); // 更新边界
                minY = std::min(minY, y);
                maxY = std::max(maxY, y); // 更新边界
                对于(整数 k = 0;
                k < 4;
                ++k
                ) // 四邻域
                {
                    常量 整数 nx = x + dx[k]; // 邻居 x
                    常量 整数 ny = y + dy[k]; // 邻居 y
                    如果(nx < 0 || nx >= w || ny < 0 || ny >= h) // 越界
                    继续; // 跳过
                    常量 整数 next = ny * w + nx; // 下标
                    如果(mask[next] && !visited[next]) // 未访问的肤色
                    {
                        visited[next] = 1; // 标记
                        stack.push_back(next); // 入栈
                    }
                }
            }
            如果(area >= minArea) // 面积达标
            {
                Blob blob; // 构造块
                blob.rect = QRect(minX, minY, maxX - minX + 1, maxY - minY + 1); // 外接矩形
                blob.area = area; // 面积
                blobs.push_back(blob); // 加入
            }
        }
        返回 blobs; // 返回
    }

    // 肤色判定：YCbCr 范围 + RGB 约束
    内联 布尔 isSkinColor(整数 r, 整数 g, 整数 b) // 肤色判断
    {
        常量 整数 y = (77 * r + 150 * g + 29 * b) >> 8; // 亮度
        如果(y < 35) // 过暗
        返回 假; // 不是肤色
        常量 整数 cb = 128 + (-43 * r - 85 * g + 128 * b) / 256; // 蓝色差
        常量 整数 cr = 128 + (128 * r - 107 * g - 21 * b) / 256; // 红色差
        如果(cb < 77 || cb > 127 || cr < 133 || cr > 173) // 色度范围
        返回 假; // 不是肤色
        常量 整数 maxV = std::max(r, std::max(g, b)); // 最大通道
        常量 整数 minV = std::min(r, std::min(g, b)); // 最小通道
        返回 r
        >
        88 && g > 38 && b > 18 && maxV - minV > 15 && r - g > 10 && r - b > 15; // RGB 约束
    }

    // 掩膜转灰度图
    QImage maskToImage(常量 std::vector<无符号 字符>& mask, 整数 w, 整数 h)
    {
        QImage image(w, h, QImage::Format_Grayscale8); // 灰度图
        对于(整数 y = 0;
        y < h;
        ++y
        ) // 逐行
        std::copy(mask.begin() + size_t(y) * w, mask.begin() + size_t(y) * w + w, image.scanLine(y)); // 复制
        返回 image; // 返回
    }
}

// 构造
人脸定位器::人脸定位器() // 构造
{
}

// 检测所有人脸
人脸检测结果 人脸定位器::detect(常量 QImage& image) 常量 // 检测
{
    人脸检测结果 result; // 结果
    如果(image.isNull() || image.width() < 32 || image.height() < 32) // 图太小
    返回 result; // 返回
    常量 QImage 源图 = 转ARGB32(image); // 统一格式
    常量 整数 procW = std::min(kProcessWidth, 源图.width()); // 处理宽
    常量 整数 procH = std::max(1, 整数(std::lround(双精度(源图.height()) * procW / 源图.width()))); // 处理高
    常量 QImage small = 源图.scaled(procW, procH, Qt::IgnoreAspectRatio, Qt::FastTransformation); // 缩略图
    std::vector < 无符号
    字符 > skin(size_t(procW) * procH, 0); // 肤色掩膜
    整数 skinCount = 0; // 肤色像素数
    对于(整数 y = 0;
    y < procH;
    ++y
    ) // 逐行
    {
        常量 QRgb* line = reinterpret_cast<常量QRgb*>(small.constScanLine(y)); // 行
        对于(整数 x = 0;
        x < procW;
        ++x
        ) // 逐列
        {
            常量 QRgb p = line[x]; // 像素
            如果(isSkinColor(qRed(p), qGreen(p), qBlue(p))) // 是肤色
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
    常量 std::vector<Blob> blobs = findBlobs(skin, procW, procH, kSkinMinArea); // 连通域
    常量 双精度 scaleX = 双精度(源图.width()) / procW; // 坐标缩放
    常量 双精度 scaleY = 双精度(源图.height()) / procH; // 坐标缩放
    常量 整数 edgeX = std::max(2, procW / 60); // 边缘忽略
    常量 整数 edgeY = std::max(2, procH / 60); // 边缘忽略
    整数 bestArea = 0; // 最大面积
    对于(常量 Blob & blob: blobs) // 遍历块
    {
        QRect candidate = blob.rect; // 候选框
        如果(candidate.height() > candidate.width() * 3 / 2) // 过长
        candidate.setHeight(candidate.width() * 3 / 2); // 截断
        常量 双精度 aspect = 双精度(candidate.height()) / std::max(1, candidate.width()); // 长宽比
        如果(aspect < 0.65 || aspect > 1.8) // 不像人脸
        继续; // 跳过
        如果(candidate.width() < kMinFaceSize || candidate.height() < kMinFaceSize) // 太小
        继续; // 跳过
        如果(candidate.left() <= edgeX || candidate.top() <= edgeY
            || candidate.right() >= procW - edgeX || candidate.bottom() >= procH - edgeY) // 贴边
        继续; // 跳过
        常量 QRect scaledRect(整数(candidate.x() * scaleX), 整数(candidate.y() * scaleY),
                            整数(candidate.width() * scaleX), 整数(candidate.height() * scaleY)); // 换算
        result.faces.append(scaledRect); // 加入
        如果(blob.area > bestArea) // 更新最大
        {
            bestArea = blob.area; // 记录面积
            result.largest = scaledRect; // 记录矩形
        }
    }
    返回 result; // 返回
}

// 只取最大人脸
QRect 人脸定位器::detectLargestFace(常量 QImage& image) 常量 // 最大人脸
{
    返回 detect(image)
    .
    largest; // 复用检测
}