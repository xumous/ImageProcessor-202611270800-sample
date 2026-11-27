/* =============================================================================
 * xu_film.h —— 15 款胶片 + 7 款相纸资料库与外观渲染
 * 作者：徐某
 * 每款胶片是一组可测量参数：对比、饱和、暖调、肩/趾、颗粒倾向、光晕倾向、
 * 暗部/高光染色、3×3 矩阵。资料值与 shared/data/films.json 逐项核对过。
 * ========================================================================== */
#ifndef XU_FILM_H
#define XU_FILM_H

#include "xu_image.h"
#include "xu_params.h"

/* 一款胶片的资料。 */
typedef struct XuFilmProfile
{
    const wchar_t* id; /* 内部 id */
    const wchar_t* nameZh; /* 中文名 */
    const wchar_t* nameEn; /* 英文名 */
    const wchar_t* group; /* negative/positive/bw/none */
    double contrast; /* 对比 0..1 */
    double saturation; /* 饱和倍率 */
    double warmth; /* 暖调 -1..1 */
    double lift; /* 暗部抬升 */
    double shoulder; /* 高光肩部 */
    double toe; /* 暗部趾部 */
    double grainHint; /* 颗粒建议 */
    double halationHint; /* 光晕建议 */
    BOOL monochrome; /* 是否黑白 */
    double shadowTint[3]; /* 暗部染色 RGB */
    double highlightTint[3]; /* 高光染色 RGB */
    double matrix[9]; /* 色彩矩阵 */
} XuFilmProfile;

/* 一款相纸的资料。 */
typedef struct XuPrintProfile
{
    const wchar_t* id; /* 内部 id */
    const wchar_t* nameZh; /* 中文名 */
    const wchar_t* nameEn; /* 英文名 */
    const wchar_t* group; /* still/cine/bw/none */
    double contrast; /* 对比 */
    double paperWhite; /* 纸白亮度 */
    double blackDensity; /* 最大黑密度 */
    double warmth; /* 暖调 */
    double saturation; /* 饱和倍率 */
    double gamma; /* 相纸伽马 */
    BOOL monochrome; /* 是否黑白 */
} XuPrintProfile;

/* 资料库访问。 */
int xu_film_count(void); /* 胶片数量（含 none） */
const XuFilmProfile* xu_film_at(int index); /* 按序号取胶片 */
const XuFilmProfile* xu_film_find(const wchar_t* id); /* 按 id 找胶片 */
int xu_print_count(void); /* 相纸数量 */
const XuPrintProfile* xu_print_at(int index); /* 按序号取相纸 */
const XuPrintProfile* xu_print_find(const wchar_t* id); /* 按 id 找相纸 */

/* 渲染：把胶片/相纸/曝光/预闪/EDR 应用到图像。 */
XuImage* xu_film_apply(const XuImage* src, const XuParams* p);

#endif /* XU_FILM_H */