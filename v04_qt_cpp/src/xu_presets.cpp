// -----------------------------------------------------------------------------
// xu_presets.cpp —— 预设实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_presets.h"                                                         // 自身接口

#include <QDir>                                                                 // 目录
#include <QFile>                                                                // 文件
#include <QFileInfo>                                                            // 文件信息
#include <QJsonDocument>                                                        // JSON
#include <QJsonObject>                                                          // JSON 对象
#include <QStandardPaths>                                                       // 标准路径

// 预设目录
QString xuPresetDirectory() // 目录
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); // 应用数据目录
    const QString dir = base + QStringLiteral("/presets"); // 预设子目录
    QDir().mkpath(dir); // 自动创建
    return dir; // 返回
}

// 内置预设
QVector<XuPreset> xuBuiltinPresets() // 内置
{
    QVector<XuPreset> list; // 结果
    // 1. 自然通透
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("自然通透"); // 名称
        p.builtin = true; // 内置
        p.params.exposure = 0.15; // 轻微提亮
        p.params.contrast = 12.0; // 轻对比
        p.params.highlights = -18.0; // 压高光
        p.params.shadows = 22.0; // 提阴影
        p.params.saturation = 6.0; // 轻饱和
        p.params.vibrance = 18.0; // 自然饱和
        p.params.clarity = 10.0; // 清晰度
        p.params.sharpenAmount = 35.0; // 锐化
        p.params.denoiseLuma = 10.0; // 轻降噪
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 12.0; // 轻暗角
        list.push_back(p); // 加入
    }
    // 2. 电影青橙
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("电影青橙"); // 名称
        p.builtin = true; // 内置
        p.params.contrast = 18.0; // 对比
        p.params.highlights = -25.0; // 高光
        p.params.shadows = 18.0; // 阴影
        p.params.saturation = -8.0; // 降饱和
        p.params.colorBalanceShadow[2] = 14.0; // 阴影加蓝
        p.params.colorBalanceShadow[1] = 4.0; // 阴影加绿
        p.params.colorBalanceHigh[0] = 12.0; // 高光加红
        p.params.colorBalanceHigh[1] = 4.0; // 高光加绿
        p.params.splitToneEnabled = true; // 分离色调
        p.params.splitShadowHue = 200.0; // 青
        p.params.splitShadowSat = 22.0; // 强度
        p.params.splitHighlightHue = 35.0; // 橙
        p.params.splitHighlightSat = 18.0; // 强度
        p.params.filmStock = QStringLiteral("kodak_portra_400"); // 胶片
        p.params.filmStrength = 0.6; // 胶片强度
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 14.0; // 颗粒量
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 22.0; // 强度
        list.push_back(p); // 加入
    }
    // 3. 黑白经典
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("黑白经典"); // 名称
        p.builtin = true; // 内置
        p.params.saturation = -100.0; // 完全去色
        p.params.contrast = 26.0; // 强对比
        p.params.highlights = -20.0; // 高光
        p.params.shadows = 14.0; // 阴影
        p.params.clarity = 22.0; // 清晰
        p.params.filmStock = QStringLiteral("kodak_trix_400"); // Tri-X
        p.params.filmStrength = 0.85; // 强度
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 30.0; // 颗粒量
        p.params.grainSize = 1.2; // 颗粒大小
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 28.0; // 强度
        list.push_back(p); // 加入
    }
    // 4. 暖阳胶片
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("暖阳胶片"); // 名称
        p.builtin = true; // 内置
        p.params.temperature = 5600.0; // 暖
        p.params.tint = 6.0; // 微洋红
        p.params.exposure = 0.25; // 提亮
        p.params.contrast = 10.0; // 对比
        p.params.saturation = 10.0; // 饱和
        p.params.filmStock = QStringLiteral("kodak_gold_200"); // Gold 200
        p.params.filmStrength = 0.9; // 强度
        p.params.halationEnabled = true; // 光晕
        p.params.halationAmount = 26.0; // 光晕量
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 20.0; // 颗粒量
        p.params.glareEnabled = true; // 眩光
        p.params.glareAmount = 12.0; // 眩光量
        list.push_back(p); // 加入
    }
    // 5. 冷调风光
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("冷调风光"); // 名称
        p.builtin = true; // 内置
        p.params.temperature = 7200.0; // 冷
        p.params.contrast = 20.0; // 对比
        p.params.highlights = -30.0; // 高光
        p.params.shadows = 26.0; // 阴影
        p.params.vibrance = 24.0; // 自然饱和
        p.params.clarity = 26.0; // 清晰
        p.params.dehaze = 18.0; // 去雾
        p.params.filmStock = QStringLiteral("fujifilm_velvia_50"); // Velvia
        p.params.filmStrength = 0.55; // 强度
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 16.0; // 强度
        list.push_back(p); // 加入
    }
    // 6. 高对比街拍
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("高对比街拍"); // 名称
        p.builtin = true; // 内置
        p.params.contrast = 34.0; // 强对比
        p.params.highlights = -35.0; // 压高光
        p.params.shadows = 10.0; // 阴影
        p.params.blacks = -25.0; // 压黑
        p.params.clarity = 30.0; // 清晰
        p.params.saturation = -5.0; // 微降饱和
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 22.0; // 颗粒量
        p.params.filmStock = QStringLiteral("cinestill_800t"); // Cinestill
        p.params.filmStrength = 0.4; // 强度
        p.params.vignetteEnabled = true; // 暗角
        p.params.vignetteAmount = 30.0; // 强度
        list.push_back(p); // 加入
    }
    // 7. 柔光人像
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("柔光人像"); // 名称
        p.builtin = true; // 内置
        p.params.exposure = 0.2; // 提亮
        p.params.highlights = -12.0; // 高光
        p.params.shadows = 16.0; // 阴影
        p.params.vibrance = 10.0; // 自然饱和
        p.params.clarity = -8.0; // 柔化
        p.params.diffusionEnabled = true; // 柔光镜
        p.params.diffusionType = 0; // 黑柔
        p.params.diffusionStrength = 28.0; // 强度
        p.params.filmStock = QStringLiteral("kodak_portra_400"); // Portra
        p.params.filmStrength = 0.75; // 强度
        p.params.faceEnhance = true; // 人脸增强（CV 开关打开时生效）
        list.push_back(p); // 加入
    }
    // 8. 赛博霓虹
    {
        XuPreset p; // 预设
        p.name = QStringLiteral("赛博霓虹"); // 名称
        p.builtin = true; // 内置
        p.params.contrast = 22.0; // 对比
        p.params.saturation = 30.0; // 高饱和
        p.params.vibrance = 20.0; // 自然饱和
        p.params.colorBalanceShadow[0] = 10.0; // 阴影加红
        p.params.colorBalanceShadow[2] = 25.0; // 阴影加蓝
        p.params.colorBalanceHigh[2] = 15.0; // 高光加蓝
        p.params.splitToneEnabled = true; // 分离色调
        p.params.splitShadowHue = 280.0; // 紫
        p.params.splitShadowSat = 30.0; // 强度
        p.params.splitHighlightHue = 190.0; // 青
        p.params.splitHighlightSat = 25.0; // 强度
        p.params.glareEnabled = true; // 辉光
        p.params.glareAmount = 30.0; // 强度
        p.params.grainEnabled = true; // 颗粒
        p.params.grainAmount = 18.0; // 颗粒
        list.push_back(p); // 加入
    }
    return list; // 返回
}

// 全部预设
QVector<XuPreset> xuAllPresets() // 全部
{
    QVector<XuPreset> list = xuBuiltinPresets(); // 先放内置
    const QDir dir(xuPresetDirectory()); // 用户目录
    const QStringList files = dir.entryList(QStringList() << QStringLiteral("*.json"), QDir::Files); // 文件
    for (const QString& file : files) // 遍历用户预设
    {
        QFile f(dir.filePath(file)); // 文件
        if (!f.open(QIODevice::ReadOnly)) // 打开
            continue; // 跳过
        const QJsonDocument document = QJsonDocument::fromJson(f.readAll()); // 解析
        f.close(); // 关闭
        if (!document.isObject()) // 非对象
            continue; // 跳过
        const QJsonObject object = document.object(); // 对象
        XuPreset p; // 预设
        p.name = object.value(QStringLiteral("name")).toString(QFileInfo(file).completeBaseName()); // 名称
        p.builtin = false; // 用户预设
        p.params.fromJson(object.value(QStringLiteral("params")).toObject()); // 参数
        // 同名覆盖内置
        bool replaced = false; // 是否替换
        for (int i = 0; i < list.size(); ++i) // 查找同名
        {
            if (list[i].name == p.name) // 找到
            {
                list[i] = p; // 覆盖
                replaced = true; // 标记
                break; // 结束
            }
        }
        if (!replaced) // 没找到
            list.push_back(p); // 追加
    }
    return list; // 返回
}

// 名称列表
QStringList xuPresetNames() // 名称
{
    QStringList names; // 结果
    for (const XuPreset& p : xuAllPresets()) // 遍历
        names << p.name; // 加入名称
    return names; // 返回
}

// 按名称取
XuParams xuPresetByName(const QString& name, bool* found) // 查找
{
    for (const XuPreset& p : xuAllPresets()) // 遍历
    {
        if (p.name == name) // 匹配
        {
            if (found) *found = true; // 标记
            return p.params; // 返回参数
        }
    }
    if (found) *found = false; // 未找到
    return XuParams(); // 返回默认
}

// 保存用户预设
bool xuSavePreset(const QString& name, const XuParams& params, QString* error) // 保存
{
    if (name.trimmed().isEmpty()) // 名称为空
    {
        if (error) *error = QStringLiteral("预设名称不能为空"); // 错误
        return false; // 失败
    }
    QString safe = name.trimmed(); // 安全名称
    static const QString illegal = QStringLiteral("\\/:*?\"<>|"); // 非法字符
    for (const QChar& ch : illegal) // 替换
        safe.replace(ch, QLatin1Char('_')); // 下划线
    QJsonObject object; // JSON 对象
    object.insert(QStringLiteral("name"), name.trimmed()); // 名称
    object.insert(QStringLiteral("author"), QStringLiteral("徐某")); // 作者署名
    object.insert(QStringLiteral("version"), 1); // 版本
    object.insert(QStringLiteral("params"), params.toJson()); // 参数
    QFile file(QDir(xuPresetDirectory()).filePath(safe + QStringLiteral(".json"))); // 文件
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) // 打开
    {
        if (error) *error = file.errorString(); // 错误
        return false; // 失败
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)); // 写入
    file.close(); // 关闭
    return true; // 成功
}

// 删除用户预设
bool xuDeletePreset(const QString& name, QString* error) // 删除
{
    for (const XuPreset& p : xuBuiltinPresets()) // 遍历内置
    {
        if (p.name == name) // 是内置
        {
            if (error) *error = QStringLiteral("内置预设不可删除"); // 错误
            return false; // 失败
        }
    }
    QString safe = name; // 安全名称
    static const QString illegal = QStringLiteral("\\/:*?\"<>|"); // 非法字符
    for (const QChar& ch : illegal) // 替换
        safe.replace(ch, QLatin1Char('_')); // 下划线
    const QString path = QDir(xuPresetDirectory()).filePath(safe + QStringLiteral(".json")); // 路径
    if (!QFile::exists(path)) // 不存在
    {
        if (error) *error = QStringLiteral("找不到该预设"); // 错误
        return false; // 失败
    }
    return QFile::remove(path); // 删除
}

// 导出预设文件
bool xuExportPresetFile(const QString& name, const XuParams& params, const QString& path, QString* error)
{
    QJsonObject object; // 对象
    object.insert(QStringLiteral("name"), name); // 名称
    object.insert(QStringLiteral("author"), QStringLiteral("徐某")); // 作者
    object.insert(QStringLiteral("params"), params.toJson()); // 参数
    QFile file(path); // 文件
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) // 打开
    {
        if (error) *error = file.errorString(); // 错误
        return false; // 失败
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)); // 写入
    file.close(); // 关闭
    return true; // 成功
}

// 导入预设文件
bool xuImportPresetFile(const QString& path, QString& name, XuParams& params, QString* error)
{
    QFile file(path); // 文件
    if (!file.open(QIODevice::ReadOnly)) // 打开
    {
        if (error) *error = file.errorString(); // 错误
        return false; // 失败
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll()); // 解析
    file.close(); // 关闭
    if (!document.isObject()) // 非法 JSON
    {
        if (error) *error = QStringLiteral("预设文件格式不正确"); // 错误
        return false; // 失败
    }
    const QJsonObject object = document.object(); // 对象
    name = object.value(QStringLiteral("name")).toString(QFileInfo(path).completeBaseName()); // 名称
    params = XuParams(); // 先重置
    params.fromJson(object.value(QStringLiteral("params")).toObject()); // 读取参数
    return true; // 成功
}