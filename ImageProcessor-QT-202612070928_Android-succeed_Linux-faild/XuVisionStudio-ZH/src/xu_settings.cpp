#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_settings.cpp —— 设置持久化实现
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_settings.h"                                                        // 自身接口

#include <QFileInfo>                                                            // 文件信息

// 全局设置对象
QSettings& 全局设置() // 设置对象
{
    静态 QSettings settings; // 静态实例（构造一次）
    返回 settings; // 返回引用
}

// 读整数
整数 读取整数设置(常量 字符* key, 整数 defaultValue) // 读整数
{
    返回 全局设置()
    .
    value(QLatin1String(key), defaultValue).toInt(); // 带默认值
}

// 读布尔
布尔 读取布尔设置(常量 字符* key, 布尔 defaultValue) // 读布尔
{
    返回 全局设置()
    .
    value(QLatin1String(key), defaultValue).toBool(); // 带默认值
}

// 读字符串
QString 读取字符串设置(常量 字符* key, 常量 QString& defaultValue) // 读字符串
{
    返回 全局设置()
    .
    value(QLatin1String(key), defaultValue).toString(); // 带默认值
}

// 写设置
空类型 写入设置(常量 字符* key, 常量 QVariant& value) // 写设置
{
    全局设置().setValue(QLatin1String(key), value); // 直接写入
}

// 读取最近文件
QStringList 最近文件() // 最近文件
{
    返回 全局设置()
    .
    value(QLatin1String(XuKeys::最近文件键)).toStringList(); // 读取列表
}

// 添加最近文件
空类型 添加最近文件(常量 QString& path, 整数 maxCount) // 添加
{
    如果(path.isEmpty()) // 空路径
    返回; // 返回
    QStringList list = 最近文件(); // 当前列表
    list.removeAll(path); // 去重
    list.prepend(path); // 放到最前
    当(list.size() > maxCount) // 限制数量
    list.removeLast(); // 删除最旧
    全局设置().setValue(QLatin1String(XuKeys::最近文件键), list); // 写回
}

// 清空最近文件
空类型 清空最近文件() // 清空
{
    全局设置().remove(QLatin1String(XuKeys::最近文件键)); // 删除键
}