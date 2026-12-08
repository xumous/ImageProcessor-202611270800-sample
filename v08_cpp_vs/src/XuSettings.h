// -----------------------------------------------------------------------------
// XuSettings.h —— 设置持久化
// 作者：徐某
// 徐某说：一个成熟的软件应该记得你上次坐在哪把椅子上；所以窗口几何、
// 主题、预览长边、线程数、撤销层数与最近文件都写进 settings.json。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuCommon.h"                                                          // 公共

namespace xu
{
    // 进入命名空间

    // 持久化设置。
    struct Settings // 设置
    {
        int theme = 1; // 主题 0..7
        int glassOpacity = 82; // 玻璃不透明度
        int previewEdge = 1400; // 预览长边
        int threads = 0; // 线程数（0 自动）
        int undoLevels = 60; // 撤销层数
        std::wstring exportDir; // 默认导出目录
        std::wstring lastDir; // 上次目录
        std::vector<std::wstring> recent; // 最近文件
        int windowWidth = 1360; // 窗口宽
        int windowHeight = 860; // 窗口高
        bool filmstripVisible = true; // 胶片条
        int checkerSize = 12; // 棋盘格大小（预留）

        static std::wstring filePath(); // 设置文件路径
        static Settings load(); // 读取
        void save() const; // 保存
        void addRecent(const std::wstring& path, int maxCount = 12); // 添加最近
    };
} // namespace xu                                                              // 命名空间结束