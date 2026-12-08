// -----------------------------------------------------------------------------
// XuEngine.h —— 渲染引擎：把参数表变成最终图像
// 作者：徐某
// 徐某把引擎比作老式冲印机的传送带：几何、白平衡、胶片、颜色、细节、特效、
// 视觉工具、颗粒、水印、色彩空间、缩放，一个齿轮咬着一个齿轮，谁也不能跳过。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuFilm.h"                                                            // 胶片
#include "XuImage.h"                                                           // 图像
#include "XuParams.h"                                                          // 参数

namespace xu
{
    // 进入命名空间

    // 渲染结果。
    struct RenderResult // 结果
    {
        Bitmap image; // 图像
        double elapsedMs = 0.0; // 耗时
        int sourceWidth = 0; // 源宽
        int sourceHeight = 0; // 源高
        bool preview = false; // 是否预览
        std::wstring note; // 说明
    };

    // 渲染引擎（带预览/全尺寸缓存）。
    class Engine // 引擎
    {
    public:
        void setSource(const Bitmap& source); // 设置源图
        bool hasSource() const { return !m_source.empty(); } // 是否已加载
        const Bitmap& source() const { return m_source; } // 源图
        RenderResult render(const Params& params, bool preview, int previewMaxEdge); // 渲染
        void clearCache(); // 清缓存
        // 完整静态流水线：批量处理与自检共用。
        static Bitmap renderPipeline(const Bitmap& source, const Params& params, bool preview);

    private:
        Bitmap m_source; // 源图
        Bitmap m_cachePreview; // 预览缓存
        Bitmap m_cacheFull; // 全尺寸缓存
        std::string m_previewKey; // 预览键
        std::string m_fullKey; // 全尺寸键
    };

    // 几何变换。
    Bitmap applyGeometry(const Bitmap& source, const Params& params); // 几何
    // 基础调整（白平衡/曝光/胶片/颜色/细节）。
    Bitmap applyAdjustments(const Bitmap& source, const Params& params); // 调整
    // 特效。
    Bitmap applyEffects(const Bitmap& source, const Params& params); // 特效
    // CV 工具。
    Bitmap applyCvTools(const Bitmap& source, const Params& params); // 视觉
    // 水印。
    Bitmap applyWatermark(const Bitmap& source, const Params& params); // 水印
    // 导出 33³ .cube。
    bool exportCubeLut(const Params& params, const std::wstring& path, int size, std::wstring* error = nullptr); // LUT
} // namespace xu                                                              // 命名空间结束