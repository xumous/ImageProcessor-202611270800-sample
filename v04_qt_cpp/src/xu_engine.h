// -----------------------------------------------------------------------------
// xu_engine.h —— 渲染引擎：把参数表变成最终图像
// 作者：徐某
// 说明：引擎是纯 CPU + 多线程 + SIMD 友好循环的实现，不依赖 GPU；
//       预览渲染会自动缩小图像，导出渲染使用原始分辨率，
//       两者共用完全相同的算法链，保证“所见即所得”。
// -----------------------------------------------------------------------------
#ifndef XU_ENGINE_H                                                              // 防止重复包含
#define XU_ENGINE_H                                                              // 包含标记

#include <QImage>                                                               // 图像
#include <QMutex>                                                               // 互斥锁
#include <QSize>                                                                // 尺寸
#include <QString>                                                              // 字符串

#include "xu_params.h"                                                         // 参数

// 渲染结果：图像 + 耗时 + 尺寸信息
struct XuRenderResult // 渲染结果
{
    QImage image; // 渲染后的图像
    double elapsedMs = 0.0; // 渲染耗时（毫秒）
    QSize sourceSize; // 源图尺寸
    bool preview = false; // 是否预览渲染
    QString note; // 附加说明（错误信息等）
};

// 渲染引擎
class XuEngine // 引擎类
{
public:
    XuEngine(); // 构造函数

    // 设置源图（会复制一份，调用者可以立即释放自己的引用）
    void setSource(const QImage& source); // 设置源图

    // 获取源图
    QImage source() const; // 返回源图

    // 是否有图
    bool hasSource() const; // 是否已加载

    // 渲染：preview=true 时按 previewMaxEdge 缩小以加快速度
    XuRenderResult render(const XuParams& params, bool preview, int previewMaxEdge);

    // 只应用几何变换（用于裁剪预览等交互，不跑完整链路）
    QImage applyGeometry(const QImage& source, const XuParams& params) const; // 几何变换

    // 完整静态流水线：不经过引擎缓存，供批量处理调用
    static QImage renderPipeline(const QImage& source, const XuParams& params, bool preview);

    // 清空缓存
    void clearCache(); // 清缓存

private:
    QImage m_source; // 源图
    QImage m_cachePreview; // 预览缓存
    QImage m_cacheFull; // 全尺寸缓存
    QByteArray m_previewKey; // 预览缓存键
    QByteArray m_fullKey; // 全尺寸缓存键
    mutable QMutex m_mutex; // 线程安全锁
};

// 把参数表里的几何变换应用到图像
QImage xuApplyGeometry(const QImage& source, const XuParams& params); // 几何

// 把“基础调整 + 细节 + 颜色”等 Layer 2 操作应用到图像
QImage xuApplyAdjustments(const QImage& source, const XuParams& params); // 调整

// 应用内置特效
QImage xuApplyEffects(const QImage& source, const XuParams& params); // 特效

// 应用计算机视觉工具（灰度、均值、阈值、Sobel、函数变换）
QImage xuApplyCvTools(const QImage& source, const XuParams& params); // CV 工具

// 应用水印
QImage xuApplyWatermark(const QImage& source, const XuParams& params); // 水印

// 把当前显色管线的“逐像素部分”烘焙成 33³ .cube 3D LUT
// 说明：颗粒、光晕、眩光、暗角、锐化、水印等与坐标相关的效果不会被烘焙，
//       这与电影调色软件里 LUT 只承载色彩变换的惯例一致。
bool xuExportCubeLut(const XuParams& params, const QString& path, int size = 33, QString* error = nullptr);

#endif // XU_ENGINE_H                                                           // 结束包含保护