// -----------------------------------------------------------------------------
// XuTheme.cpp —— 主题颜色表
// 作者：徐某
// 徐某把颜色写成 0xAARRGGBB，和像素格式一致；这样自绘时不用再转来转去。
// -----------------------------------------------------------------------------
#include "XuTheme.h"                                                          // 自身声明

namespace xu
{
    // 进入命名空间

    // 内部：ARGB。
    static constexpr uint32_t argb(int r, int g, int b, int a = 255) // 合成颜色
    {
        return (uint32_t(a) << 24) | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b); // 组合
    }

    // 内部：构造主题。
    static Theme makeTheme(const wchar_t* name, bool dark, uint32_t back, uint32_t panel, uint32_t text,
                           uint32_t sub, uint32_t accent, uint32_t well, uint32_t border, uint32_t button) // 构造
    {
        Theme t; // 结果
        t.nameZh = name;
        t.dark = dark; // 名称
        t.back = back;
        t.panel = panel; // 背景
        t.text = text;
        t.subText = sub;
        t.accent = accent; // 文字/强调
        t.well = well;
        t.border = border; // 凹槽/描边
        t.button = button; // 按钮
        t.panelAlt = dark ? argb(38, 44, 58) : argb(242, 246, 251); // 次级
        t.accentSoft = (accent & 0x00FFFFFF) | 0x40000000; // 柔和强调（25%）
        int r = int((button >> 16) & 0xFF), g = int((button >> 8) & 0xFF), b = int(button & 0xFF); // 拆色
        t.buttonHover = argb(std::min(255, r + 20), std::min(255, g + 20), std::min(255, b + 24)); // 悬停
        t.viewerBack = dark ? argb(10, 12, 18) : argb(232, 236, 242); // 查看器
        return t; // 返回
    }

    // 主题列表。
    int themeCount() // 数量
    {
        return 8; // 固定 8 套
    }

    // 取主题。
    const Theme& themeAt(int index) // 取
    {
        static const std::vector<Theme> list = {
            // 静态列表
            makeTheme(L"透明浅玻璃", false, argb(238, 244, 250), argb(255, 255, 255), argb(32, 44, 60),
                      argb(84, 102, 124), argb(80, 132, 204), argb(242, 246, 250), argb(214, 224, 236),
                      argb(232, 239, 247)),
            makeTheme(L"午夜深玻璃", true, argb(20, 26, 36), argb(28, 34, 46), argb(232, 240, 250),
                      argb(160, 178, 200), argb(110, 168, 240), argb(12, 18, 28), argb(58, 70, 88), argb(36, 48, 64)),
            makeTheme(L"简约浅玻璃", false, argb(244, 247, 251), argb(255, 255, 255), argb(33, 45, 58),
                      argb(96, 110, 128), argb(70, 125, 200), argb(242, 245, 250), argb(214, 222, 234),
                      argb(234, 240, 248)),
            makeTheme(L"玫瑰晨光", false, argb(252, 244, 247), argb(255, 250, 252), argb(52, 34, 40),
                      argb(122, 92, 104), argb(214, 112, 132), argb(252, 240, 244), argb(238, 214, 222),
                      argb(250, 232, 238)),
            makeTheme(L"森林翡翠", true, argb(18, 30, 26), argb(24, 40, 34), argb(232, 248, 240),
                      argb(160, 196, 180), argb(46, 196, 138), argb(8, 24, 20), argb(78, 138, 114), argb(38, 62, 54)),
            makeTheme(L"极简纯白", false, argb(250, 250, 252), argb(255, 255, 255), argb(32, 36, 42),
                      argb(96, 104, 116), argb(0, 122, 204), argb(242, 244, 248), argb(214, 218, 224),
                      argb(238, 240, 244)),
            makeTheme(L"极简深空", true, argb(24, 26, 30), argb(32, 34, 40), argb(230, 234, 240),
                      argb(150, 158, 170), argb(90, 160, 255), argb(20, 22, 26), argb(64, 70, 80), argb(40, 44, 50)),
            makeTheme(L"蓝紫霓虹", true, argb(22, 18, 34), argb(30, 24, 48), argb(225, 220, 255),
                      argb(156, 146, 196), argb(176, 108, 255), argb(16, 12, 28), argb(74, 58, 120), argb(44, 34, 72))
        };
        return list[size_t(clampi(index, 0, int(list.size()) - 1))]; // 返回
    }

    // 全部名称。
    std::vector<std::wstring> themeNames() // 名称
    {
        std::vector<std::wstring> names; // 结果
        for (int i = 0; i < themeCount(); ++i) names.push_back(themeAt(i).nameZh); // 收集
        return names; // 返回
    }
} // namespace xu                                                              // 命名空间结束