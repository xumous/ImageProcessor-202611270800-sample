/* =============================================================================
 * xu_engine.h —— 渲染流水线、预设、设置、LUT、文件名模板
 * 作者：徐某
 * 预览与导出共用同一条流水线，顺序写死在这里，谁也别想偷偷改：
 * 几何 → 白平衡 → 曝光 → 胶片 → 明暗/曲线 → 颜色 → 细节 → 特效 → CV
 * → 颗粒 → 水印 → 色彩空间 → 缩放。
 * ========================================================================== */
#ifndef XU_ENGINE_H
#define XU_ENGINE_H

#include "xu_image.h"
#include "xu_params.h"
#include "xu_ops.h"
#include "xu_film.h"

/* 设置结构：全部持久化到 settings.ini。 */
typedef struct XuSettings
{
    int theme; /* 主题 0..7 */
    int glassOpacity; /* 玻璃透明度 0..100 */
    int previewEdge; /* 预览长边 */
    int threads; /* 线程数（0=自动） */
    int undoLevels; /* 撤销层数 */
    wchar_t exportDir[XU_MAX_PATH]; /* 导出目录 */
    wchar_t recent[12][XU_MAX_PATH]; /* 最近文件 */
    int recentCount; /* 最近文件数量 */
    int windowW, windowH; /* 窗口尺寸 */
    wchar_t exportFormat[16]; /* 默认导出格式 */
    int exportQuality; /* 默认质量 */
} XuSettings;

/* 一个预设：名称 + 是否内置 + 参数快照。 */
typedef struct XuPreset
{
    wchar_t name[128]; /* 名称 */
    BOOL builtin; /* 是否内置 */
    XuParams params; /* 参数 */
} XuPreset;

/* 渲染结果。 */
typedef struct XuRenderResult
{
    XuImage* image; /* 结果图 */
    double elapsedMs; /* 耗时毫秒 */
    XuRect face; /* 人脸区域 */
    int preview; /* 是否预览 */
} XuRenderResult;

/* 设置。 */
void xu_settings_default(XuSettings* s); /* 默认设置 */
void xu_settings_load(XuSettings* s); /* 从 ini 读 */
void xu_settings_save(const XuSettings* s); /* 写 ini */
void xu_settings_add_recent(XuSettings* s, const wchar_t* path); /* 加最近文件 */

/* 预设。 */
int xu_presets_builtin(XuPreset* out, int max); /* 取内置 8 个 */
int xu_presets_all(XuPreset* out, int max); /* 内置 + 用户 */
int xu_presets_find(const wchar_t* name, XuParams* out); /* 按名称查 */
int xu_presets_save(const wchar_t* name, const XuParams* p, wchar_t* err, size_t errCap); /* 保存用户预设 */
int xu_presets_delete(const wchar_t* name, wchar_t* err, size_t errCap); /* 删除用户预设 */
int xu_presets_export(const wchar_t* name, const XuParams* p, const wchar_t* path, wchar_t* err, size_t errCap);
/* 导出文件 */
int xu_presets_import(const wchar_t* path, wchar_t* name, size_t nameCap, XuParams* p, wchar_t* err, size_t errCap);
/* 导入文件 */

/* 渲染。 */
XuImage* xu_engine_render(const XuImage* src, const XuParams* p, int preview, XuRenderResult* result); /* 完整流水线 */
int xu_engine_export_cube(const XuParams* p, const wchar_t* path, int size, wchar_t* err, size_t errCap);
/* 33³ .cube */
void xu_engine_build_filename(const wchar_t* pattern, const wchar_t* sourcePath, const XuParams* p, int index,
                              wchar_t* out, size_t cap); /* 文件名模板 */
int xu_engine_save_image(XuImage* img, const wchar_t* path, int quality, int sixteenBit, wchar_t* err, size_t errCap);
/* 按扩展名保存 */

#endif /* XU_ENGINE_H */