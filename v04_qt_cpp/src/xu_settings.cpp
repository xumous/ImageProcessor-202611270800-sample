// -----------------------------------------------------------------------------
// xu_settings.cpp —— 设置持久化实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_settings.h"                                                        // 自身接口

#include <QFileInfo>                                                            // 文件信息

// 全局设置对象
QSettings& xuSettings() // 设置对象
{
    static QSettings settings; // 静态实例（构造一次）
    return settings; // 返回引用
}

// 读整数
int xuSettingInt(const char* key, int defaultValue) // 读整数
{
    return xuSettings().value(QLatin1String(key), defaultValue).toInt(); // 带默认值
}

// 读布尔
bool xuSettingBool(const char* key, bool defaultValue) // 读布尔
{
    return xuSettings().value(QLatin1String(key), defaultValue).toBool(); // 带默认值
}

// 读字符串
QString xuSettingString(const char* key, const QString& defaultValue) // 读字符串
{
    return xuSettings().value(QLatin1String(key), defaultValue).toString(); // 带默认值
}

// 写设置
void xuSetSetting(const char* key, const QVariant& value) // 写设置
{
    xuSettings().setValue(QLatin1String(key), value); // 直接写入
}

// 读取最近文件
QStringList xuRecentFiles() // 最近文件
{
    return xuSettings().value(QLatin1String(XuKeys::RecentFiles)).toStringList(); // 读取列表
}

// 添加最近文件
void xuAddRecentFile(const QString& path, int maxCount) // 添加
{
    if (path.isEmpty()) // 空路径
        return; // 返回
    QStringList list = xuRecentFiles(); // 当前列表
    list.removeAll(path); // 去重
    list.prepend(path); // 放到最前
    while (list.size() > maxCount) // 限制数量
        list.removeLast(); // 删除最旧
    xuSettings().setValue(QLatin1String(XuKeys::RecentFiles), list); // 写回
}

// 清空最近文件
void xuClearRecentFiles() // 清空
{
    xuSettings().remove(QLatin1String(XuKeys::RecentFiles)); // 删除键
}