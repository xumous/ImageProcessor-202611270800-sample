// -----------------------------------------------------------------------------
// xu_exif.h —— 轻量 EXIF 信息读取
// 作者：徐某
// 说明：只解析最常用的拍摄参数，用于界面信息面板；不依赖任何第三方库。
// -----------------------------------------------------------------------------
#ifndef XU_EXIF_H                                                               // 防止重复包含
#define XU_EXIF_H                                                               // 包含标记

#include <QString>                                                              // 字符串

// 常用 EXIF 信息
struct XuExifInfo // EXIF 结构
{
    int orientation = 1; // 方向 1..8
    QString make; // 相机厂商
    QString model; // 相机型号
    QString lens; // 镜头
    QString dateTime; // 拍摄时间
    QString exposure; // 快门
    QString aperture; // 光圈
    QString iso; // 感光度
    QString focal; // 焦距
    QString software; // 软件

    // 是否没有任何信息
    bool isEmpty() const { return make.isEmpty() && model.isEmpty() && dateTime.isEmpty(); }

    // 生成一行摘要
    QString summary() const; // 摘要
};

// 读取 EXIF（只支持 JPEG；其它格式返回空结构）
XuExifInfo xuReadExif(const QString& path); // 读取

#endif // XU_EXIF_H                                                             // 结束包含保护