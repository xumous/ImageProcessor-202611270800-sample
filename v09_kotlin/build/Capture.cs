using System;                                   // 徐某的临时截屏工具
using System.Drawing;                           // 位图
using System.Drawing.Imaging;                   // PNG 编码
using System.Runtime.InteropServices;           // DPI 声明
using System.Windows.Forms;                     // 屏幕信息

internal static class Capture                   // 临时类
{
    [DllImport("user32.dll")]                   // 声明 DPI 感知
    private static extern bool SetProcessDPIAware();

    private static void Main(string[] args)     // 入口
    {
        SetProcessDPIAware();                   // 先声明 DPI 感知，拿到真实像素
        Rectangle b = Screen.PrimaryScreen.Bounds; // 主屏边界
        using (Bitmap bmp = new Bitmap(b.Width, b.Height)) // 全屏画布
        using (Graphics g = Graphics.FromImage(bmp))       // 画笔
        {
            g.CopyFromScreen(b.Left, b.Top, 0, 0, bmp.Size); // 截全屏
            bmp.Save(args[0], ImageFormat.Png);              // 保存 PNG
        }
    }
}
