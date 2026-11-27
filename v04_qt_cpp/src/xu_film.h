// -----------------------------------------------------------------------------
// xu_film.h —— 胶片与相纸模拟资料库
// 作者：徐某
// 说明：资料库里的每一款胶片/相纸都带有一组“可测量的外观参数”：
//       对比、饱和、暖调、暗部染色、高光染色、颗粒倾向、光晕倾向等。
//       渲染时按这些参数做逐像素的色彩与密度变换，再叠加空间效果。
// -----------------------------------------------------------------------------
#ifndef XU_FILM_H                                                               // 防止重复包含
#define XU_FILM_H                                                               // 包含标记

#include <QImage>                                                               // 图像
#include <QString>                                                              // 字符串
#include <vector>                                                               // 动态数组

#include "xu_params.h"                                                         // 参数表

// 胶片资料：一款胶片对应一条记录
struct XuFilmProfile // 胶片资料
{
    QString id; // 内部 id（保存到参数）
    QString nameZh; // 中文名
    QString nameEn; // 英文名
    QString group; // 分组：negative/positive/bw
    double contrast = 0.5; // 对比强度 0..1
    double saturation = 1.0; // 饱和度倍率
    double warmth = 0.0; // 暖调 -1..1
    double lift = 0.0; // 暗部抬升 0..0.15
    double shoulder = 0.3; // 高光肩部压缩 0..1
    double toe = 0.2; // 暗部趾部压缩 0..1
    double redBias = 0.0; // 红通道偏置
    double greenBias = 0.0; // 绿通道偏置
    double blueBias = 0.0; // 蓝通道偏置
    bool monochrome = false; // 是否黑白胶片
    double grainHint = 0.0; // 默认颗粒建议 0..100
    double halationHint = 0.0; // 默认光晕建议 0..100
    double shadowTint[3] = {0.0, 0.0, 0.0}; // 暗部染色
    double highlightTint[3] = {0.0, 0.0, 0.0}; // 高光染色
    double matrix[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 色彩交叉矩阵
};

// 相纸资料：一款相纸对应一条记录
struct XuPrintProfile // 相纸资料
{
    QString id; // 内部 id
    QString nameZh; // 中文名
    QString nameEn; // 英文名
    QString group; // 分组：still/cine/bw
    double contrast = 0.5; // 相纸对比
    double paperWhite = 0.96; // 纸白亮度
    double blackDensity = 0.04; // 最大黑密度
    double warmth = 0.0; // 暖调
    double saturation = 1.0; // 饱和倍率
    double gamma = 1.0; // 相纸伽马
    bool monochrome = false; // 黑白相纸
};

// 获取全部胶片资料（只读）
const std::vector<XuFilmProfile>& xuFilmProfiles(); // 胶片列表

// 获取全部相纸资料（只读）
const std::vector<XuPrintProfile>& xuPrintProfiles(); // 相纸列表

// 按 id 查找胶片，找不到返回 nullptr
const XuFilmProfile* xuFindFilm(const QString& id); // 查找胶片

// 按 id 查找相纸，找不到返回 nullptr
const XuPrintProfile* xuFindPrint(const QString& id); // 查找相纸

// 胶片渲染器：把参数表里的胶片/相纸部分应用到图像上
QImage xuApplyFilm(const QImage& source, const XuParams& params); // 渲染胶片外观

// 自动测光：返回让画面中灰落到胶片中灰所需的 EV
double xuFilmAutoExposureEv(const QImage& source, const XuFilmProfile* film); // 自动测光

#endif // XU_FILM_H                                                             // 结束包含保护