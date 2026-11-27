// -----------------------------------------------------------------------------
// XuFilm.h —— 胶片与相纸资料库
// 作者：徐某
// 徐某说：每款胶片都有自己的脾气——有的宽容，有的暴躁，有的偏爱红色。
// 这些脾气被抄成可测量的参数，再由逐像素的密度曲线重新演出来。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuImage.h"                                                           // 位图
#include "XuParams.h"                                                          // 参数

namespace xu
{
    // 进入命名空间

    // 一款胶片。
    struct FilmProfile // 胶片资料
    {
        std::string id; // 内部 id
        std::string nameZh; // 中文名
        std::string nameEn; // 英文名
        std::string group; // 分组
        double contrast = 0.5; // 对比
        double saturation = 1.0; // 饱和
        double warmth = 0.0; // 暖调
        double lift = 0.0; // 抬升
        double shoulder = 0.3; // 肩部
        double toe = 0.2; // 趾部
        double grainHint = 0.0; // 颗粒倾向
        double halationHint = 0.0; // 光晕倾向
        bool monochrome = false; // 黑白
        double shadowTint[3] = {0, 0, 0}; // 暗部染色
        double highlightTint[3] = {0, 0, 0}; // 高光染色
        double matrix[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 色彩矩阵
    };

    // 一款相纸。
    struct PrintProfile // 相纸资料
    {
        std::string id; // id
        std::string nameZh; // 中文名
        std::string nameEn; // 英文名
        std::string group; // 分组
        double contrast = 0.5; // 对比
        double paperWhite = 0.96; // 纸白
        double blackDensity = 0.04; // 黑密度
        double warmth = 0.0; // 暖调
        double saturation = 1.0; // 饱和
        double gamma = 1.0; // 伽马
        bool monochrome = false; // 黑白
    };

    // 取全部胶片/相纸。
    const std::vector<FilmProfile>& filmProfiles(); // 胶片列表
    const std::vector<PrintProfile>& printProfiles(); // 相纸列表
    const FilmProfile* findFilm(const std::string& id); // 查找胶片
    const PrintProfile* findPrint(const std::string& id); // 查找相纸

    // 应用胶片外观。
    Bitmap applyFilm(const Bitmap& src, const Params& params); // 渲染
    // 自动测光。
    double filmAutoExposureEv(const Bitmap& src, const FilmProfile* film); // 自动曝光
} // namespace xu                                                              // 命名空间结束