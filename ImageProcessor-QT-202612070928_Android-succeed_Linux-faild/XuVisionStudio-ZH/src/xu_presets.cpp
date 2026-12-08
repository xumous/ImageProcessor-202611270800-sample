#include "xu_cn_keywords.h"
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
QString 预设目录() // 目录
{
    常量 QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); // 应用数据目录
    常量 QString dir = base + QStringLiteral("/presets"); // 预设子目录
    QDir().mkpath(dir); // 自动创建
    返回 dir; // 返回
}

// 内置预设
QVector<风格预设> 内置预设列表() // 内置
{
    QVector<风格预设> list; // 结果
    // 1. 自然通透
    {
        风格预设 p; // 预设
        p.name = QStringLiteral("自然通透"); // 名称
        p.builtin = 真; // 内置
        p.params.曝光 = 0.15; // 轻微提亮
        p.params.对比度 = 12.0; // 轻对比
        p.params.高光 = -18.0; // 压高光
        p.params.阴影 = 22.0; // 提阴影
        p.params.饱和度 = 6.0; // 轻饱和
        p.params.自然饱和度 = 18.0; // 自然饱和
        p.params.清晰度 = 10.0; // 清晰度
        p.params.锐化强度 = 35.0; // 锐化
        p.params.亮度降噪 = 10.0; // 轻降噪
        p.params.暗角启用 = 真; // 暗角
        p.params.暗角强度 = 12.0; // 轻暗角
        list.push_back(p); // 加入
    }
    // 2. 电影青橙
    {
        风格预设 p; // 预设
        p.name = QStringLiteral("电影青橙"); // 名称
        p.builtin = 真; // 内置
        p.params.对比度 = 18.0; // 对比
        p.params.高光 = -25.0; // 高光
        p.params.阴影 = 18.0; // 阴影
        p.params.饱和度 = -8.0; // 降饱和
        p.params.阴影颜色平衡[2] = 14.0; // 阴影加蓝
        p.params.阴影颜色平衡[1] = 4.0; // 阴影加绿
        p.params.高光颜色平衡[0] = 12.0; // 高光加红
        p.params.高光颜色平衡[1] = 4.0; // 高光加绿
        p.params.分离色调启用 = 真; // 分离色调
        p.params.分离阴影色相 = 200.0; // 青
        p.params.分离阴影饱和 = 22.0; // 强度
        p.params.分离高光色相 = 35.0; // 橙
        p.params.分离高光饱和 = 18.0; // 强度
        p.params.胶片型号 = QStringLiteral("kodak_portra_400"); // 胶片
        p.params.胶片强度 = 0.6; // 胶片强度
        p.params.颗粒启用 = 真; // 颗粒
        p.params.颗粒强度 = 14.0; // 颗粒量
        p.params.暗角启用 = 真; // 暗角
        p.params.暗角强度 = 22.0; // 强度
        list.push_back(p); // 加入
    }
    // 3. 黑白经典
    {
        风格预设 p; // 预设
        p.name = QStringLiteral("黑白经典"); // 名称
        p.builtin = 真; // 内置
        p.params.饱和度 = -100.0; // 完全去色
        p.params.对比度 = 26.0; // 强对比
        p.params.高光 = -20.0; // 高光
        p.params.阴影 = 14.0; // 阴影
        p.params.清晰度 = 22.0; // 清晰
        p.params.胶片型号 = QStringLiteral("kodak_trix_400"); // Tri-X
        p.params.胶片强度 = 0.85; // 强度
        p.params.颗粒启用 = 真; // 颗粒
        p.params.颗粒强度 = 30.0; // 颗粒量
        p.params.颗粒大小 = 1.2; // 颗粒大小
        p.params.暗角启用 = 真; // 暗角
        p.params.暗角强度 = 28.0; // 强度
        list.push_back(p); // 加入
    }
    // 4. 暖阳胶片
    {
        风格预设 p; // 预设
        p.name = QStringLiteral("暖阳胶片"); // 名称
        p.builtin = 真; // 内置
        p.params.色温 = 5600.0; // 暖
        p.params.色调 = 6.0; // 微洋红
        p.params.曝光 = 0.25; // 提亮
        p.params.对比度 = 10.0; // 对比
        p.params.饱和度 = 10.0; // 饱和
        p.params.胶片型号 = QStringLiteral("kodak_gold_200"); // Gold 200
        p.params.胶片强度 = 0.9; // 强度
        p.params.光晕启用 = 真; // 光晕
        p.params.光晕强度 = 26.0; // 光晕量
        p.params.颗粒启用 = 真; // 颗粒
        p.params.颗粒强度 = 20.0; // 颗粒量
        p.params.眩光启用 = 真; // 眩光
        p.params.眩光强度 = 12.0; // 眩光量
        list.push_back(p); // 加入
    }
    // 5. 冷调风光
    {
        风格预设 p; // 预设
        p.name = QStringLiteral("冷调风光"); // 名称
        p.builtin = 真; // 内置
        p.params.色温 = 7200.0; // 冷
        p.params.对比度 = 20.0; // 对比
        p.params.高光 = -30.0; // 高光
        p.params.阴影 = 26.0; // 阴影
        p.params.自然饱和度 = 24.0; // 自然饱和
        p.params.清晰度 = 26.0; // 清晰
        p.params.去雾 = 18.0; // 去雾
        p.params.胶片型号 = QStringLiteral("fujifilm_velvia_50"); // Velvia
        p.params.胶片强度 = 0.55; // 强度
        p.params.暗角启用 = 真; // 暗角
        p.params.暗角强度 = 16.0; // 强度
        list.push_back(p); // 加入
    }
    // 6. 高对比街拍
    {
        风格预设 p; // 预设
        p.name = QStringLiteral("高对比街拍"); // 名称
        p.builtin = 真; // 内置
        p.params.对比度 = 34.0; // 强对比
        p.params.高光 = -35.0; // 压高光
        p.params.阴影 = 10.0; // 阴影
        p.params.黑色色阶 = -25.0; // 压黑
        p.params.清晰度 = 30.0; // 清晰
        p.params.饱和度 = -5.0; // 微降饱和
        p.params.颗粒启用 = 真; // 颗粒
        p.params.颗粒强度 = 22.0; // 颗粒量
        p.params.胶片型号 = QStringLiteral("cinestill_800t"); // Cinestill
        p.params.胶片强度 = 0.4; // 强度
        p.params.暗角启用 = 真; // 暗角
        p.params.暗角强度 = 30.0; // 强度
        list.push_back(p); // 加入
    }
    // 7. 柔光人像
    {
        风格预设 p; // 预设
        p.name = QStringLiteral("柔光人像"); // 名称
        p.builtin = 真; // 内置
        p.params.曝光 = 0.2; // 提亮
        p.params.高光 = -12.0; // 高光
        p.params.阴影 = 16.0; // 阴影
        p.params.自然饱和度 = 10.0; // 自然饱和
        p.params.清晰度 = -8.0; // 柔化
        p.params.柔光镜启用 = 真; // 柔光镜
        p.params.柔光镜类型 = 0; // 黑柔
        p.params.柔光镜强度 = 28.0; // 强度
        p.params.胶片型号 = QStringLiteral("kodak_portra_400"); // Portra
        p.params.胶片强度 = 0.75; // 强度
        p.params.人脸增强 = 真; // 人脸增强（CV 开关打开时生效）
        list.push_back(p); // 加入
    }
    // 8. 赛博霓虹
    {
        风格预设 p; // 预设
        p.name = QStringLiteral("赛博霓虹"); // 名称
        p.builtin = 真; // 内置
        p.params.对比度 = 22.0; // 对比
        p.params.饱和度 = 30.0; // 高饱和
        p.params.自然饱和度 = 20.0; // 自然饱和
        p.params.阴影颜色平衡[0] = 10.0; // 阴影加红
        p.params.阴影颜色平衡[2] = 25.0; // 阴影加蓝
        p.params.高光颜色平衡[2] = 15.0; // 高光加蓝
        p.params.分离色调启用 = 真; // 分离色调
        p.params.分离阴影色相 = 280.0; // 紫
        p.params.分离阴影饱和 = 30.0; // 强度
        p.params.分离高光色相 = 190.0; // 青
        p.params.分离高光饱和 = 25.0; // 强度
        p.params.眩光启用 = 真; // 辉光
        p.params.眩光强度 = 30.0; // 强度
        p.params.颗粒启用 = 真; // 颗粒
        p.params.颗粒强度 = 18.0; // 颗粒
        list.push_back(p); // 加入
    }
    返回 list; // 返回
}

// 全部预设
QVector<风格预设> 全部预设列表() // 全部
{
    QVector<风格预设> list = 内置预设列表(); // 先放内置
    常量 QDir dir(预设目录()); // 用户目录
    常量 QStringList 文件集合 = dir.entryList(QStringList() << QStringLiteral("*.json"), QDir::Files); // 文件
    对于(常量 QString & file: 文件集合) // 遍历用户预设
    {
        QFile f(dir.filePath(file)); // 文件
        如果(!f.open(QIODevice::ReadOnly)) // 打开
        继续; // 跳过
        常量 QJsonDocument document = QJsonDocument::fromJson(f.readAll()); // 解析
        f.close(); // 关闭
        如果(!document.isObject()) // 非对象
        继续; // 跳过
        常量 QJsonObject object = document.object(); // 对象
        风格预设 p; // 预设
        p.name = object.value(QStringLiteral("name")).toString(QFileInfo(file).completeBaseName()); // 名称
        p.builtin = 假; // 用户预设
        p.params.fromJson(object.value(QStringLiteral("params")).toObject()); // 参数
        // 同名覆盖内置
        布尔 replaced = 假; // 是否替换
        对于(整数 i = 0;
        i < list.size();
        ++i
        ) // 查找同名
        {
            如果(list[i].name == p.name) // 找到
            {
                list[i] = p; // 覆盖
                replaced = 真; // 标记
                中断; // 结束
            }
        }
        如果(!replaced) // 没找到
        list.push_back(p); // 追加
    }
    返回 list; // 返回
}

// 名称列表
QStringList 预设名称列表() // 名称
{
    QStringList names; // 结果
    对于(常量 风格预设 & p: 全部预设列表()) // 遍历
    names << p.name; // 加入名称
    返回 names; // 返回
}

// 按名称取
参数集合 按名称取预设(常量 QString& name, 布尔* found) // 查找
{
    对于(常量 风格预设 & p: 全部预设列表()) // 遍历
    {
        如果(p.name == name) // 匹配
        {
            如果(found) * found = 真; // 标记
            返回
            p.params; // 返回参数
        }
    }
    如果(found) * found = 假; // 未找到
    返回 参数集合(); // 返回默认
}

// 保存用户预设
布尔 保存预设(常量 QString& name, 常量 参数集合& params, QString* error) // 保存
{
    如果(name.trimmed().isEmpty()) // 名称为空
    {
        如果(error) * error = QStringLiteral("预设名称不能为空"); // 错误
        返回 假; // 失败
    }
    QString safe = name.trimmed(); // 安全名称
    静态 常量 QString illegal = QStringLiteral("\\/:*?\"<>|"); // 非法字符
    对于(常量 QChar & ch: illegal) // 替换
    safe.replace(ch, QLatin1Char('_')); // 下划线
    QJsonObject object; // JSON 对象
    object.insert(QStringLiteral("name"), name.trimmed()); // 名称
    object.insert(QStringLiteral("author"), QStringLiteral("徐某")); // 作者署名
    object.insert(QStringLiteral("version"), 1); // 版本
    object.insert(QStringLiteral("params"), params.toJson()); // 参数
    QFile file(QDir(预设目录()).filePath(safe + QStringLiteral(".json"))); // 文件
    如果(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) // 打开
    {
        如果(error) * error = file.errorString(); // 错误
        返回 假; // 失败
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)); // 写入
    file.close(); // 关闭
    返回 真; // 成功
}

// 删除用户预设
布尔 删除预设(常量 QString& name, QString* error) // 删除
{
    对于(常量 风格预设 & p: 内置预设列表()) // 遍历内置
    {
        如果(p.name == name) // 是内置
        {
            如果(error) * error = QStringLiteral("内置预设不可删除"); // 错误
            返回 假; // 失败
        }
    }
    QString safe = name; // 安全名称
    静态 常量 QString illegal = QStringLiteral("\\/:*?\"<>|"); // 非法字符
    对于(常量 QChar & ch: illegal) // 替换
    safe.replace(ch, QLatin1Char('_')); // 下划线
    常量 QString path = QDir(预设目录()).filePath(safe + QStringLiteral(".json")); // 路径
    如果(!QFile::exists(path)) // 不存在
    {
        如果(error) * error = QStringLiteral("找不到该预设"); // 错误
        返回 假; // 失败
    }
    返回 QFile::remove(path); // 删除
}

// 导出预设文件
布尔 导出预设文件(常量 QString& name, 常量 参数集合& params, 常量 QString& path, QString* error)
{
    QJsonObject object; // 对象
    object.insert(QStringLiteral("name"), name); // 名称
    object.insert(QStringLiteral("author"), QStringLiteral("徐某")); // 作者
    object.insert(QStringLiteral("params"), params.toJson()); // 参数
    QFile file(path); // 文件
    如果(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) // 打开
    {
        如果(error) * error = file.errorString(); // 错误
        返回 假; // 失败
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)); // 写入
    file.close(); // 关闭
    返回 真; // 成功
}

// 导入预设文件
布尔 导入预设文件(常量 QString& path, QString& name, 参数集合& params, QString* error)
{
    QFile file(path); // 文件
    如果(!file.open(QIODevice::ReadOnly)) // 打开
    {
        如果(error) * error = file.errorString(); // 错误
        返回 假; // 失败
    }
    常量 QJsonDocument document = QJsonDocument::fromJson(file.readAll()); // 解析
    file.close(); // 关闭
    如果(!document.isObject()) // 非法 JSON
    {
        如果(error) * error = QStringLiteral("预设文件格式不正确"); // 错误
        返回 假; // 失败
    }
    常量 QJsonObject object = document.object(); // 对象
    name = object.value(QStringLiteral("name")).toString(QFileInfo(path).completeBaseName()); // 名称
    params = 参数集合(); // 先重置
    params.fromJson(object.value(QStringLiteral("params")).toObject()); // 读取参数
    返回 真; // 成功
}