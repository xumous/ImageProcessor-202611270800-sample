using System;                                   // 徐某的临时窗口截屏工具
using System.Drawing;                           // 位图
using System.Drawing.Imaging;                   // PNG 编码
using System.Runtime.InteropServices;           // 窗口 API

internal static class CaptureWindow             // 临时类
{
    [DllImport("user32.dll")]                   // 声明 DPI 感知
    private static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")]                   // 取窗口尺寸
    private static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")]                   // 直接绘制窗口内容
    private static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);

    [StructLayout(LayoutKind.Sequential)]       // 顺序布局
    private struct RECT { public int Left, Top, Right, Bottom; }

    private static void Main(string[] args)     // 入口
    {
        SetProcessDPIAware();                   // 真实像素
        IntPtr hwnd = new IntPtr(long.Parse(args[0])); // 目标窗口句柄
        RECT r;                                 // 尺寸容器
        GetWindowRect(hwnd, out r);             // 取尺寸
        int w = r.Right - r.Left;               // 宽
        int h = r.Bottom - r.Top;               // 高
        using (Bitmap bmp = new Bitmap(w, h))   // 画布
        using (Graphics g = Graphics.FromImage(bmp)) // 画笔
        {
            IntPtr hdc = g.GetHdc();            // 设备上下文
            PrintWindow(hwnd, hdc, 2);          // 2 = PW_RENDERFULLCONTENT
            g.ReleaseHdc(hdc);                  // 释放
            bmp.Save(args[1], ImageFormat.Png); // 保存
        }
    }
}
