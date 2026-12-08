// -----------------------------------------------------------------------------
// XuSettings.cpp —— 设置读写
// 作者：徐某
// 徐某把设置文件放在 %USERPROFILE%\XuVisionStudio\settings.json，
// 不碰注册表，不写系统目录；删掉它，程序也只是回到出厂状态。
// -----------------------------------------------------------------------------
#include "XuSettings.h"                                                        // 自身声明
#include "XuJson.h"                                                           // JSON

namespace xu
{
    // 进入命名空间

    // 设置文件路径。
    std::wstring Settings::filePath() // 路径
    {
        ensureDir(userDataDir()); // 确保目录
        return joinPath(userDataDir(), L"settings.json"); // 返回
    }

    // 读取设置。
    Settings Settings::load() // 读取
    {
        Settings s; // 默认
        std::string text; // 文本
        if (!readFileText(filePath(), text)) // 读取失败
            return s; // 返回默认
        std::string error; // 错误
        Json root = Json::parse(text, &error); // 解析
        if (!error.empty() || !root.isObject()) // 非法
            return s; // 默认
        s.theme = clampi(root.getInt("theme", s.theme), 0, 7); // 主题
        s.glassOpacity = clampi(root.getInt("glassOpacity", s.glassOpacity), 15, 100); // 玻璃
        s.previewEdge = clampi(root.getInt("previewEdge", s.previewEdge), 320, 6000); // 预览
        s.threads = clampi(root.getInt("threads", s.threads), 0, 128); // 线程
        s.undoLevels = clampi(root.getInt("undoLevels", s.undoLevels), 5, 300); // 撤销
        s.exportDir = utf8ToWide(root.getString("exportDir", "")); // 导出目录
        s.lastDir = utf8ToWide(root.getString("lastDir", "")); // 上次目录
        s.windowWidth = clampi(root.getInt("windowWidth", s.windowWidth), 900, 10000); // 宽
        s.windowHeight = clampi(root.getInt("windowHeight", s.windowHeight), 520, 10000); // 高
        s.filmstripVisible = root.getBool("filmstripVisible", s.filmstripVisible); // 胶片条
        s.checkerSize = clampi(root.getInt("checkerSize", s.checkerSize), 4, 64); // 棋盘格
        const Json& recent = root.get("recent"); // 最近
        if (recent.isArray()) // 是数组
            for (const Json& item : recent.m_array) // 遍历
                if (item.isString()) s.recent.push_back(utf8ToWide(item.m_string)); // 加入
        return s; // 返回
    }

    // 保存设置。
    void Settings::save() const // 保存
    {
        Json root = Json::object(); // 根
        root.set("theme", Json(theme)); // 主题
        root.set("glassOpacity", Json(glassOpacity)); // 玻璃
        root.set("previewEdge", Json(previewEdge)); // 预览
        root.set("threads", Json(threads)); // 线程
        root.set("undoLevels", Json(undoLevels)); // 撤销
        root.set("exportDir", Json(wideToUtf8(exportDir))); // 导出目录
        root.set("lastDir", Json(wideToUtf8(lastDir))); // 上次目录
        root.set("windowWidth", Json(windowWidth)); // 宽
        root.set("windowHeight", Json(windowHeight)); // 高
        root.set("filmstripVisible", Json(filmstripVisible)); // 胶片条
        root.set("checkerSize", Json(checkerSize)); // 棋盘格
        Json array = Json::array(); // 最近数组
        for (const std::wstring& path : recent) array.push(Json(wideToUtf8(path))); // 加入
        root.set("recent", array); // 写入
        writeFileText(filePath(), root.dump(true)); // 写文件
    }

    // 添加最近文件。
    void Settings::addRecent(const std::wstring& path, int maxCount) // 添加
    {
        if (path.empty()) return; // 空路径
        recent.erase(std::remove(recent.begin(), recent.end(), path), recent.end()); // 去重
        recent.insert(recent.begin(), path); // 放最前
        while (int(recent.size()) > maxCount) recent.pop_back(); // 限制
    }
} // namespace xu                                                              // 命名空间结束