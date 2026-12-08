#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_engine.cpp —— 渲染引擎与完整流水线
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_engine.h"                                                          // 自身接口
#include "xu_common.h"                                                          // 公共工具
#include "xu_image.h"                                                           // 图像算子
#include "xu_film.h"                                                            // 胶片渲染
#include "xu_face.h"                                                            // 人脸检测

#include <QFont>                                                                // 字体
#include <QFontMetrics>                                                         // 字体度量
#include <QFile>                                                                // 文件
#include <QTextStream>                                                          // 文本流
#include <QImageReader>                                                         // 图片读取
#include <QPainter>                                                             // 绘制
#include <QPixmap>                                                              // 位图

// 构造函数
渲染引擎::渲染引擎() // 实现构造
{
}

// 设置源图：同时清空缓存，避免渲染出上一张图
空类型 渲染引擎::设置源图(常量 QImage& 源图) // 设置源图
{
    QMutexLocker locker(&m_互斥锁); // 加锁
    m_源图 = 转ARGB32(源图); // 统一格式并保存
    m_预览缓存 = QImage(); // 清空预览缓存
    m_全尺寸缓存 = QImage(); // 清空全尺寸缓存
    m_预览缓存键.clear(); // 清空键
    m_全尺寸缓存键.clear(); // 清空键
}

// 获取源图
QImage 渲染引擎::源图() 常量 // 返回源图
{
    QMutexLocker locker(&m_互斥锁); // 加锁
    返回 m_源图; // 返回副本
}

// 是否有源图
布尔 渲染引擎::是否有源图() 常量 // 是否已加载
{
    QMutexLocker locker(&m_互斥锁); // 加锁
    返回
    !m_源图.isNull(); // 判断
}

// 清空缓存
空类型 渲染引擎::清空缓存() // 清缓存
{
    QMutexLocker locker(&m_互斥锁); // 加锁
    m_预览缓存 = QImage(); // 清空
    m_全尺寸缓存 = QImage(); // 清空
    m_预览缓存键.clear(); // 清键
    m_全尺寸缓存键.clear(); // 清键
}

// 渲染入口
渲染结果 渲染引擎::渲染(常量 参数集合& params, 布尔 preview, 整数 previewMaxEdge)
{
    渲染结果 result; // 结果
    QMutexLocker locker(&m_互斥锁); // 加锁（同一时刻只允许一个渲染）
    如果(m_源图.isNull()) // 没有源图
    {
        result.note = QStringLiteral("尚未加载图像"); // 说明
        返回 result; // 返回空结果
    }
    result.sourceSize = m_源图.size(); // 记录源尺寸
    result.preview = preview; // 记录是否预览
    // 计算缓存键：参数 + 预览设置
    QByteArray key = params.转二进制(); // 参数序列化
    key.append(preview ? 字符(1) : 字符(0)); // 预览标记
    key.append(reinterpret_cast<常量字符*>(&previewMaxEdge), sizeof(previewMaxEdge)); // 预览尺寸
    如果(preview && !m_预览缓存.isNull() && key == m_预览缓存键) // 命中预览缓存
    {
        result.image = m_预览缓存; // 取缓存
        result.elapsedMs = 0.0; // 缓存命中视为 0 毫秒
        返回 result; // 返回
    }
    如果(!preview && !m_全尺寸缓存.isNull() && key == m_全尺寸缓存键) // 命中全尺寸缓存
    {
        result.image = m_全尺寸缓存; // 取缓存
        result.elapsedMs = 0.0; // 0 毫秒
        返回 result; // 返回
    }
    计时器 timer; // 开始计时
    QImage input = m_源图; // 输入
    如果(preview) // 预览模式
    input = XuImageOps::fitPreview(m_源图, std::max(320, previewMaxEdge)); // 缩小加速
    QImage output = 渲染流水线(input, params, preview); // 执行完整流水线
    result.image = output; // 保存结果
    result.elapsedMs = timer.elapsedMs(); // 记录耗时
    如果(preview) // 预览缓存
    {
        m_预览缓存 = output; // 存图
        m_预览缓存键 = key; // 存键
    }
    否则 // 全尺寸缓存
    {
        m_全尺寸缓存 = output;                                                   // 存图
        m_全尺寸缓存键 = key;                                                        // 存键


    
    }
    返回 result; // 返回
}

// 去掉旋转后产生的透明边缘：取不透明像素的外接矩形
静态 QImage xuTrimTransparent(常量 QImage& image) // 裁剪透明边
{
    如果(image.isNull()) // 空图
    返回 image; // 返回
    整数 minX = image.width(), minY = image.height(), maxX = -1, maxY = -1; // 边界
    对于(整数 y = 0;
    y < image.height();
    ++y
    ) // 逐行
    {
        常量 QRgb* line = reinterpret_cast<常量QRgb*>(image.constScanLine(y)); // 行
        对于(整数 x = 0;
        x < image.width();
        ++x
        ) // 逐像素
        {
            如果(qAlpha(line[x]) > 8) // 不透明像素
            {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x); // 更新横向
                minY = std::min(minY, y);
                maxY = std::max(maxY, y); // 更新纵向
            }
        }
    }
    如果(maxX < minX || maxY < minY) // 全透明
    返回 image; // 返回原图
    如果(minX == 0 && minY == 0 && maxX == image.width() - 1 && maxY == image.height() - 1) // 没有透明边
    返回 image; // 返回原图
    返回
    image.copy(minX, minY, maxX - minX + 1, maxY - minY + 1); // 裁掉透明边
}

// 几何变换
QImage 应用几何变换(常量 QImage& 源图, 常量 参数集合& params) // 几何
{
    QImage image = 转ARGB32(源图); // 统一格式
    如果(image.isNull()) // 空图
    返回 image; // 返回
    image = XuImageOps::rotateQuarter(image, params.四分之一转); // 90 度旋转
    如果(params.水平翻转 || params.垂直翻转) // 翻转
    image = XuImageOps::flip(image, params.水平翻转, params.垂直翻转); // 执行翻转
    如果(std::fabs(params.校正角度) > 1e-6) // 校正角度
    {
        image = XuImageOps::rotateFree(image, params.校正角度); // 自由旋转
        image = xuTrimTransparent(image); // 去掉透明角
    }
    如果(params.裁剪启用) // 裁剪
    {
        双精度 x = 钳制(params.裁剪左, 0.0, 0.999); // 左
        双精度 y = 钳制(params.裁剪上, 0.0, 0.999); // 上
        双精度 w = 钳制(params.裁剪宽, 0.001, 1.0 - x); // 宽
        双精度 h = 钳制(params.裁剪高, 0.001, 1.0 - y); // 高
        image = XuImageOps::cropNormalized(image, x, y, w, h); // 裁剪
    }
    返回 image; // 返回
}

// 基色调整与胶片
QImage 应用明暗调整(常量 QImage& 源图, 常量 参数集合& params) // 调整
{
    QImage image = 转ARGB32(源图); // 统一格式
    如果(image.isNull()) // 空图
    返回 image; // 返回
    // 白平衡
    如果(params.白平衡启用) // 开关
    image = XuImageOps::applyWhiteBalance(image, params.色温, params.色调,
                                          params.白平衡红偏移, params.白平衡绿偏移, params.白平衡蓝偏移); // 白平衡
    // 数字曝光
    如果(std::fabs(params.曝光) > 1e-6) // 曝光
    image = XuImageOps::applyExposure(image, params.曝光); // 应用
    // 胶片与相纸
    image = 应用胶片(image, params); // 胶片外观
    // 胶片侧空间效果：宽容度、镜头柔化、对比遮罩、光晕、眩光、柔光镜
    如果(params.宽容度启用) // 宽容度
    image = XuImageOps::sceneLatitude(image, params.高光容纳, params.阴影容纳, params.宽容度过渡);
    如果(params.镜头柔化 > 0.0) // 镜头柔化
    image = XuImageOps::gaussianBlur(image, std::max(0.4, params.镜头柔化 * 0.15)); // 柔化
    如果(params.对比遮罩启用) // 对比遮罩
    image = XuImageOps::contrastMask(image, params.对比遮罩高光, params.对比遮罩阴影);
    如果(params.光晕启用) // 光晕
    image = XuImageOps::halation(image, params.光晕强度, params.光晕范围, params.光晕高光保护);
    如果(params.眩光启用) // 眩光
    image = XuImageOps::glare(image, params.眩光强度, params.眩光阈值);
    如果(params.柔光镜启用) // 柔光镜
    image = XuImageOps::diffusion(image, params.柔光镜类型, params.柔光镜强度);
    // 明暗与层次
    image = XuImageOps::applyBrightnessContrast(image, params.亮度, params.对比度); // 亮度对比
    image = XuImageOps::applyHighlightsShadows(image, params.高光, params.阴影); // 高光阴影
    // 黑场/白场/伽马/曲线：合成为三条 LUT，一次遍历完成
    如果(std::fabs(params.黑场) > 1e-6 || std::fabs(params.白场 - 1.0) > 1e-6
        || std::fabs(params.伽马 - 1.0) > 1e-6
        || std::fabs(params.白色色阶) > 1e-6 || std::fabs(params.黑色色阶) > 1e-6
        || params.曲线.enabled) // 需要 LUT
    {
        整数 masterLut[256]; // 主曲线
        整数 redLut[256]; // 红曲线
        整数 greenLut[256]; // 绿曲线
        整数 blueLut[256]; // 蓝曲线
        整数 baseLut[256]; // 基础映射
        对于(整数 i = 0;
        i < 256;
        ++i
        ) // 逐级
        {
            双精度 v = i / 255.0; // 归一化
            v = (v - params.黑场) / std::max(1e-4, params.白场 - params.黑场); // 黑白场
            v = 钳制(v, 0.0, 1.0); // 钳制
            // 白色 / 黑色色阶：分别加权到高光与阴影，正负值都有明显效果
            v += (params.白色色阶 / 100.0) * 0.35 * v * v * v; // 正值提亮白场
            v += (params.黑色色阶 / 100.0) * 0.35 * (1.0 - v) * (1.0 - v) * (1.0 - v); // 正值提亮黑场
            v = 钳制(v, 0.0, 1.0); // 再次钳制
            如果(std::fabs(params.伽马 - 1.0) > 1e-6) // 伽马
            v = std::pow(v, 1.0 / std::max(0.05, params.伽马)); // 幂函数
            baseLut[i] = 单位转字节(v); // 存基础值
        }
        如果(params.曲线.enabled) // 曲线启用
        {
            构建曲线查找表(params.曲线.rgb, masterLut); // 主曲线
            构建曲线查找表(params.曲线.red, redLut); // 红曲线
            构建曲线查找表(params.曲线.green, greenLut); // 绿曲线
            构建曲线查找表(params.曲线.blue, blueLut); // 蓝曲线
            // 注意：组合时必须写入临时数组。若直接在 redLut 上原地覆盖，
            // 当主曲线把 i 映射到更小的 j 时（曲线低于斜线），j 处的值已经被覆盖，
            // 等于反复套用曲线，画面会急剧变暗直至全黑。
            整数 outR[256], outG[256], outB[256]; // 组合结果
            对于(整数 i = 0;
            i < 256;
            ++i
            ) // 组合
            {
                outR[i] = redLut[masterLut[baseLut[i]]]; // 红=通道曲线(主曲线(基础))
                outG[i] = greenLut[masterLut[baseLut[i]]]; // 绿
                outB[i] = blueLut[masterLut[baseLut[i]]]; // 蓝
            }
            对于(整数 i = 0;
            i < 256;
            ++i
            ) // 写回
            {
                redLut[i] = outR[i]; // 红
                greenLut[i] = outG[i]; // 绿
                blueLut[i] = outB[i]; // 蓝
            }
        }
        否则 // 不启用曲线
        {
            对于(整数 i = 0; i < 256; ++i)                                       // 直接使用基础映射
            {
                redLut[i] = baseLut[i];                                         // 红
                greenLut[i] = baseLut[i];                                       // 绿
                blueLut[i] = baseLut[i];                                        // 蓝


            
            }
        }
        image = XuImageOps::applyChannelLuts(image, redLut, greenLut, blueLut); // 应用 LUT
    }
    // 颜色层
    image = XuImageOps::applyColorAdjust(image, params.饱和度, params.自然饱和度, params.色相偏移); // 饱和度/色相
    {
        双精度 hue[8], sat[8], lum[8]; // 八色区
        布尔 any = 假; // 是否有调整
        对于(整数 i = 0;
        i < 色区数量;
        ++i
        ) // 复制参数
        {
            hue[i] = params.hsl[i].hue; // 色相
            sat[i] = params.hsl[i].饱和度; // 饱和
            lum[i] = params.hsl[i].luminance; // 明度
            如果(std::fabs(hue[i]) > 1e-6 || std::fabs(sat[i]) > 1e-6 || std::fabs(lum[i]) > 1e-6) // 有调整
            any = 真; // 标记
        }
        如果(any) // 有调整才处理
        image = XuImageOps::applyHslBands(image, hue, sat, lum); // HSL 八色区
    }
    如果(std::fabs(params.阴影颜色平衡[0]) + std::fabs(params.阴影颜色平衡[1])
        + std::fabs(params.阴影颜色平衡[2]) + std::fabs(params.中间调颜色平衡[0])
        + std::fabs(params.中间调颜色平衡[1]) + std::fabs(params.中间调颜色平衡[2])
        + std::fabs(params.高光颜色平衡[0]) + std::fabs(params.高光颜色平衡[1])
        + std::fabs(params.高光颜色平衡[2]) > 1e-6) // 有颜色平衡
    image = XuImageOps::applyColorBalance(image, params.阴影颜色平衡, params.中间调颜色平衡, params.高光颜色平衡);
    如果(params.分离色调启用) // 分离色调
    image = XuImageOps::applySplitTone(image, params.分离阴影色相, params.分离阴影饱和,
                                       params.分离高光色相, params.分离高光饱和, params.分离平衡);
    // 细节层
    如果(std::fabs(params.去雾) > 1e-6) // 去雾
    image = XuImageOps::去雾(image, params.去雾); // 应用
    如果(std::fabs(params.清晰度) > 1e-6) // 清晰度
    image = XuImageOps::清晰度(image, params.清晰度, std::max(3, std::min(image.width(), image.height()) / 60));
    如果(std::fabs(params.纹理) > 1e-6) // 纹理
    image = XuImageOps::unsharpMask(image, 1.2, params.纹理 / 100.0, 0.0);
    如果(params.锐化强度 > 0.0) // 锐化
    image = XuImageOps::unsharpMask(image, params.锐化半径, params.锐化强度 / 100.0 * 1.5, params.锐化阈值);
    如果(params.亮度降噪 > 0.0 || params.色彩降噪 > 0.0) // 降噪
    image = XuImageOps::denoise(image, params.亮度降噪, params.色彩降噪);
    如果(params.暗角启用) // 暗角
    image = XuImageOps::vignette(image, params.暗角强度, params.暗角中心, params.暗角羽化);
    返回 image; // 返回
}

// 特效
QImage 应用特效(常量 QImage& 源图, 常量 参数集合& params) // 特效
{
    QImage image = 转ARGB32(源图); // 统一格式
    如果(image.isNull() || params.特效类型 == 特效无) // 无特效
    返回 image; // 返回
    常量 双精度 amount = 钳制(params.特效强度, 0.0, 100.0) / 100.0; // 强度
    切换(params.特效类型) // 分发
    {
        情况 特效模糊
        : // 高斯模糊
        返回 XuImageOps::gaussianBlur(image, std::max(0.5, params.特效半径 * amount * 3.0)); // 模糊
        情况 特效动感模糊
        : // 动感模糊
        返回 XuImageOps::motionBlur(image, params.特效角度, 整数(std::max(2.0, params.特效半径 * amount * 4.0))); // 动感
        情况 特效径向模糊
        : // 径向模糊
        返回 XuImageOps::radialBlur(image, 整数(params.特效强度)); // 径向
        情况 特效像素化
        : // 像素化
        返回 XuImageOps::pixelate(image, 整数(std::max(2.0, params.像素块大小))); // 像素
        情况 特效色调分离
        : // 色调分离
        返回 XuImageOps::posterize(image, params.色调分离级数); // 分离
        情况 特效伪彩色
        : // 伪彩色
        返回 XuImageOps::pseudoColor(image); // 伪彩
        情况 特效边缘
        : // 边缘
        返回
        params.边缘叠加
            ? XuImageOps::边缘叠加(image, params.阈值, 0.85)
            : XuImageOps::sobel(image); // 边缘或叠加
        情况 特效二值化
        : // 二值化
        如果(params.自适应阈值) // 自适应
        {
            整数 used = params.阈值; // 实际阈值
            返回 XuImageOps::自适应阈值(image, used); // 自适应阈值
        }
        返回 XuImageOps::thresholdFixed(image, params.阈值); // 固定阈值
        情况 特效浮雕
        : // 浮雕
        返回 XuImageOps::emboss(image); // 浮雕
        情况 特效柔光
        : // 柔光
        返回 XuImageOps::softGlow(image, params.柔光阈值, params.特效强度, std::max(2.0, params.特效半径)); // 柔光
        情况 特效双色调
        : // 双色调
        返回 XuImageOps::duotone(image, params.双色调暗部, params.双色调亮部); // 双色
        情况 特效素描
        : // 素描
        返回 XuImageOps::sketch(image); // 素描
        情况 特效反色
        : // 反色
        返回 XuImageOps::invert(image); // 反色
    默认: // 其它
        返回 image; // 原图
    }
}

// CV 工具
QImage 应用视觉工具(常量 QImage& 源图, 常量 参数集合& params) // CV
{
    QImage image = 转ARGB32(源图); // 统一格式
    如果(image.isNull() || !params.视觉工具启用) // 未启用
    返回 image; // 返回
    如果(params.视觉先灰度) // 灰度化
    image = XuImageOps::toGrayscale(image, params.灰度红权重, params.灰度绿权重, params.灰度蓝权重);
    如果(params.均值半径 > 0) // 均值滤波
    image = XuImageOps::meanFilter(image, params.均值半径); // 滤波
    如果(std::fabs(params.视觉伽马 - 1.0) > 1e-6) // 伽马
    image = XuImageOps::applyGamma(image, params.视觉伽马); // 应用
    切换(params.视觉函数) // 函数变换
    {
        情况 函数对数
        : // 对数
        image = XuImageOps::toneLog(image, std::max(0.01, params.视觉函数参数 / 100.0)); // 对数
        中断; // 结束
        情况 函数反色
        : // 反色
        image = XuImageOps::invert(image); // 反色
        中断; // 结束
        情况 函数对比拉伸
        : // 对比拉伸
        image = XuImageOps::contrastStretch(image, params.视觉函数参数); // 拉伸
        中断; // 结束
        情况 函数色调分离
        : // 色调分离
        image = XuImageOps::posterize(image, std::max(2, params.视觉函数参数 / 10)); // 分离
        中断; // 结束
        情况 函数伪彩色
        : // 伪彩色
        image = XuImageOps::pseudoColor(image); // 伪彩
        中断; // 结束
    默认: // 默认
        中断; // 不处理
    }
    如果(params.人脸增强) // 人脸增强
    {
        人脸定位器 finder; // 检测器
        常量 QRect face = finder.detectLargestFace(image); // 检测
        如果(!face.isNull()) // 找到人脸
        {
            QImage region = image.copy(face); // 抠出人脸
            region = XuImageOps::denoise(region, 28.0, 18.0); // 轻柔降噪
            region = XuImageOps::softGlow(region, 45.0, 18.0, std::max(2.0, face.width() / 30.0)); // 柔光
            QPainter painter(&image); // 画笔
            painter.setOpacity(0.85); // 轻微混合
            painter.drawImage(face.topLeft(), region); // 绘制
            painter.end(); // 结束
        }
    }
    返回 image; // 返回
}

// 水印
QImage 应用水印(常量 QImage& 源图, 常量 参数集合& params) // 水印
{
    QImage image = 转ARGB32(源图); // 统一格式
    如果(image.isNull() || !params.水印启用) // 未启用
    返回 image; // 返回
    常量 布尔 hasText = !params.水印文字.trimmed().isEmpty(); // 是否有文字
    QImage wmImage; // 图片水印
    如果(!params.水印图片.isEmpty()) // 有图片路径
    {
        QImageReader reader(params.水印图片); // 读取器
        wmImage = reader.read(); // 读取
        如果(!wmImage.isNull()) // 读取成功
        wmImage = 转ARGB32(wmImage); // 统一格式
    }
    如果(!hasText && wmImage.isNull()) // 没有内容
    返回 image; // 返回
    常量 整数 w = image.width(); // 宽度
    常量 整数 h = image.height(); // 高度
    常量 整数 shortEdge = std::max(1, std::min(w, h)); // 短边
    常量 整数 margin = 整数(params.水印边距 / 100.0 * shortEdge); // 边距
    常量 双精度 opacity = 钳制(params.水印不透明度 / 100.0, 0.0, 1.0); // 不透明度
    QPainter painter(&image); // 画笔
    painter.setRenderHint(QPainter::Antialiasing, 真); // 抗锯齿
    painter.setRenderHint(QPainter::TextAntialiasing, 真); // 文字抗锯齿
    如果(hasText) // 文字水印
    {
        QFont font(params.水印字体); // 字体
        font.setPixelSize(std::max(6, 整数(shortEdge * params.水印字号 / 100.0))); // 字号
        font.setBold(真); // 粗体
        painter.setFont(font); // 设置字体
        QColor color = params.水印颜色; // 颜色
        color.setAlpha(整数(255 * opacity * color.alphaF())); // 叠加不透明度
        painter.setPen(color); // 画笔颜色
        常量 QFontMetrics metrics(font); // 度量
        常量 整数 textWidth = metrics.horizontalAdvance(params.水印文字); // 文字宽
        常量 整数 textHeight = metrics.height(); // 文字高
        如果(params.水印平铺) // 平铺模式
        {
            painter.save(); // 保存状态
            painter.translate(w / 2.0, h / 2.0); // 移到中心
            painter.rotate(params.水印旋转); // 旋转
            常量 整数 stepX = textWidth + shortEdge / 18; // 水平间距
            常量 整数 stepY = textHeight * 3; // 垂直间距
            常量 整数 span = 整数(std::hypot(w, h)); // 覆盖对角线
            对于(整数 y = -span;
            y <= span;
            y += stepY
            ) // 逐行
            对于(整数 x = -span;
            x <= span;
            x += stepX
            ) // 逐列
            painter.drawText(x, y, params.水印文字); // 绘制
            painter.restore(); // 恢复
        }
        否则 // 单点位置
        {
            整数 x = margin, y = margin;                                         // 初始左上
            常量 整数 pos = params.水印位置;                                  // 位置
            如果(pos == 水印上中 || pos == 水印正中 || pos == 水印下中) // 水平居中
            x = (w - textWidth) / 2;                                        // 居中
            否则 如果(pos == 水印右上 || pos == 水印右中 || pos == 水印右下) // 靠右
            x = w - textWidth - margin;                                     // 右对齐
            如果(pos == 水印左中 || pos == 水印正中 || pos == 水印右中) // 垂直居中
            y = (h - textHeight) / 2 + metrics.ascent();                    // 居中
            否则 如果(pos == 水印左下 || pos == 水印下中 || pos == 水印右下) // 靠下
            y = h - margin;                                                 // 底部基线
            否则                                                                // 靠上
            y = margin + metrics.ascent();                                  // 顶部基线
            painter.save();                                                     // 保存状态
            painter.translate(x + textWidth / 2.0, y - metrics.ascent() + textHeight / 2.0); // 中心
            painter.rotate(params.水印旋转);                                  // 旋转
            painter.drawText(-textWidth / 2, metrics.ascent() - textHeight / 2.0, params.水印文字); // 绘制
            painter.restore();                                                  // 恢复


        
        }
    }
    如果(!wmImage.isNull()) // 图片水印
    {
        常量 整数 targetW = std::max(8, 整数(w * params.水印图片比例 / 100.0)); // 目标宽
        常量 整数 targetH = std::max(1, 整数(双精度(wmImage.height()) * targetW / wmImage.width())); // 目标高
        QImage scaled = wmImage.scaled(targetW, targetH, Qt::KeepAspectRatio, Qt::SmoothTransformation); // 缩放
        painter.setOpacity(opacity); // 透明度
        整数 x = margin, y = margin; // 位置
        常量 整数 pos = params.水印位置; // 枚举
        如果(pos == 水印上中 || pos == 水印正中 || pos == 水印下中) // 水平居中
        x = (w - targetW) / 2; // 居中
        否则 如果(pos == 水印右上 || pos == 水印右中 || pos == 水印右下) // 靠右
        x = w - targetW - margin; // 右对齐
        如果(pos == 水印左中 || pos == 水印正中 || pos == 水印右中) // 垂直居中
        y = (h - targetH) / 2; // 居中
        否则 如果(pos == 水印左下 || pos == 水印下中 || pos == 水印右下) // 靠下
        y = h - targetH - margin; // 底部
        painter.drawImage(x, y, scaled); // 绘制
        painter.setOpacity(1.0); // 恢复
    }
    painter.end(); // 结束
    返回 image; // 返回
}

// 完整流水线
QImage 渲染引擎::渲染流水线(常量 QImage& 源图, 常量 参数集合& params, 布尔 preview)
{
    如果(源图.isNull()) // 空图
    返回 源图; // 返回
    QImage image = 应用几何变换(源图, params); // 1. 几何
    image = 应用明暗调整(image, params); // 2. 明暗/胶片/颜色/细节
    image = 应用特效(image, params); // 3. 特效
    image = 应用视觉工具(image, params); // 4. CV 工具
    如果(params.颗粒启用) // 5. 颗粒（最后叠加，保留细节）
    image = XuImageOps::filmGrain(image, params.颗粒强度, params.颗粒大小,
                                  params.颗粒粗糙度, params.彩色颗粒); // 颗粒
    image = 应用水印(image, params); // 6. 水印
    如果(params.色彩空间.compare(QStringLiteral("sRGB"), Qt::CaseInsensitive) != 0) // 7. 色彩空间
    image = XuImageOps::convertColorSpace(image, params.色彩空间); // 转换
    如果(params.缩放启用) // 8. 缩放
    {
        整数 targetW = params.缩放宽; // 目标宽
        整数 targetH = params.缩放高; // 目标高
        如果(params.缩放保持比例) // 保持比例
        {
            如果(targetW > 0 && targetH <= 0) // 只给宽
            targetH = 整数(双精度(image.height()) * targetW / image.width()); // 算高
            否则 如果(targetH > 0 && targetW <= 0) // 只给高
            targetW = 整数(双精度(image.width()) * targetH / image.height()); // 算宽
            否则 如果(targetW > 0 && targetH > 0) // 都给了
            targetH = 整数(双精度(image.height()) * targetW / image.width()); // 以宽为准
        }
        如果(targetW > 0 || targetH > 0) // 有目标
        {
            如果(targetW <= 0)
            targetW = image.width(); // 补宽
            如果(targetH <= 0)
            targetH = image.height(); // 补高
            image = XuImageOps::resample(image, targetW, targetH); // 缩放
        }
    }
    如果(preview) // 预览标识（预留）
    image.setText(QStringLiteral("xu.preview"), QStringLiteral("1")); // 打标记
    返回 image; // 返回
}

// 只应用几何
QImage 渲染引擎::applyGeometry(常量 QImage& 源图, 常量 参数集合& params) 常量
{
    返回 应用几何变换(源图, params); // 调用自由函数
}

// 导出 3D LUT
布尔 xuExportCubeLut(常量 参数集合& params, 常量 QString& path, 整数 size, QString* error)
{
    常量 整数 n = 钳制整数(size, 2, 64); // LUT 边长
    // 构造一张“LUT 网格图”：宽 n*n，高 n；每个像素就是一个 (r,g,b) 采样点
    QImage grid(n * n, n, QImage::Format_ARGB32); // 网格图
    对于(整数 b = 0;
    b < n;
    ++b
    ) // 蓝轴
    {
        对于(整数 g = 0;
        g < n;
        ++g
        ) // 绿轴
        {
            QRgb* line = reinterpret_cast<QRgb*>(grid.scanLine(g)); // 行
            对于(整数 r = 0;
            r < n;
            ++r
            ) // 红轴
            {
                常量 整数 vr = 整数(std::lround(255.0 * r / (n - 1))); // 红值
                常量 整数 vg = 整数(std::lround(255.0 * g / (n - 1))); // 绿值
                常量 整数 vb = 整数(std::lround(255.0 * b / (n - 1))); // 蓝值
                line[b * n + r] = qRgba(vr, vg, vb, 255); // 写入网格
            }
        }
    }
    参数集合 pointwise = params; // 只保留逐像素参数
    pointwise.四分之一转 = 0; // 不旋转
    pointwise.校正角度 = 0.0; // 不校正
    pointwise.水平翻转 = 假; // 不翻转
    pointwise.垂直翻转 = 假; // 不翻转
    pointwise.裁剪启用 = 假; // 不裁剪
    pointwise.缩放启用 = 假; // 不缩放
    pointwise.颗粒启用 = 假; // 不烘焙颗粒
    pointwise.光晕启用 = 假; // 不烘焙光晕
    pointwise.眩光启用 = 假; // 不烘焙眩光
    pointwise.柔光镜启用 = 假; // 不烘焙柔光镜
    pointwise.对比遮罩启用 = 假; // 不烘焙对比遮罩
    pointwise.宽容度启用 = 假; // 不烘焙宽容度
    pointwise.暗角启用 = 假; // 不烘焙暗角
    pointwise.镜头柔化 = 0.0; // 不烘焙镜头柔化
    pointwise.锐化强度 = 0.0; // 不烘焙锐化
    pointwise.亮度降噪 = 0.0; // 不烘焙降噪
    pointwise.色彩降噪 = 0.0; // 不烘焙降噪
    pointwise.清晰度 = 0.0; // 不烘焙清晰度
    pointwise.纹理 = 0.0; // 不烘焙纹理
    pointwise.去雾 = 0.0; // 不烘焙去雾
    pointwise.水印启用 = 假; // 不烘焙水印
    pointwise.特效类型 = 特效无; // 不烘焙特效
    pointwise.视觉工具启用 = 假; // 不烘焙视觉工具
    pointwise.色彩空间 = QStringLiteral("sRGB"); // 固定 sRGB
    常量 QImage rendered = 渲染引擎::渲染流水线(grid, pointwise, 假); // 跑一次管线
    如果(rendered.isNull()) // 失败
    {
        如果(error) * error = QStringLiteral("LUT 网格渲染失败"); // 错误
        返回 假; // 失败
    }
    QFile file(path); // 文件
    如果(!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) // 打开
    {
        如果(error) * error = file.errorString(); // 错误
        返回 假; // 失败
    }
    QTextStream stream(&file); // 文本流
    stream << "TITLE \"XuVision Studio LUT\"\n"; // 标题
    stream << "LUT_3D_SIZE " << n << "\n"; // 尺寸
    stream << "DOMAIN_MIN 0.0 0.0 0.0\n"; // 输入范围
    stream << "DOMAIN_MAX 1.0 1.0 1.0\n"; // 输入范围
    stream.setRealNumberPrecision(6); // 精度
    对于(整数 b = 0;
    b < n;
    ++b
    ) // 蓝
    {
        对于(整数 g = 0;
        g < n;
        ++g
        ) // 绿
        {
            常量 QRgb* line = reinterpret_cast<常量QRgb*>(rendered.constScanLine(g)); // 行
            对于(整数 r = 0;
            r < n;
            ++r
            ) // 红（红变化最快）
            {
                常量 QRgb p = line[b * n + r]; // 结果像素
                stream << QString::number(qRed(p) / 255.0, 'f', 6) << ' '
                    << QString::number(qGreen(p) / 255.0, 'f', 6) << ' '
                    << QString::number(qBlue(p) / 255.0, 'f', 6) << '\n'; // 写一行
            }
        }
    }
    file.close(); // 关闭
    返回 真; // 成功
}