// -----------------------------------------------------------------------------
// XuTheme.h —— 8 套主题配色
// 作者：徐某
// 徐某给每套主题都起了名字：玻璃、深玻璃、简约、玫瑰、翡翠、纯白、深空、霓虹。
// 颜色是死的，但切换主题时，整个窗口像换了一件外套。
// -----------------------------------------------------------------------------
#pragma once                                                                   // 只展开一次
#include "XuCommon.h"                                                          // 基础

namespace xu
{
    // 进入命名空间

    // 一套主题。
    struct Theme // 主题
    {
        std::wstring nameZh; // 中文名
        bool dark = false; // 是否深色
        uint32_t back = 0; // 窗口背景
        uint32_t panel = 0; // 面板
        uint32_t panelAlt = 0; // 次级面板
        uint32_t text = 0; // 主文字
        uint32_t subText = 0; // 次文字
        uint32_t accent = 0; // 强调
        uint32_t accentSoft = 0; // 柔和强调
        uint32_t well = 0; // 凹槽
        uint32_t border = 0; // 描边
        uint32_t button = 0; // 按钮
        uint32_t buttonHover = 0; // 按钮悬停
        uint32_t viewerBack = 0; // 查看器背景
    };

    // 数量与取用。
    int themeCount(); // 主题数量
    const Theme& themeAt(int index); // 取主题
    std::vector<std::wstring> themeNames(); // 全部名称
} // namespace xu                                                              // 命名空间结束