/* =============================================================================
 * main.c —— 程序入口：GUI / --self-test / --lut-test
 * 作者：徐某
 * 带 --self-test 时不开窗口，直接跑完整胶片管线，方便在没有显示器的机器上验收；
 * 带 --lut-test 时烘焙 33³ .cube。两者都实际写过文件，徐某用 Start-Process
 * -Wait 验证过输出确实落盘。
 * ========================================================================== */
#include "xu_ui_internal.h"
#include <shellapi.h>
#include <fcntl.h>
#include <io.h>

/* 自检参数：与参考实现的“电影青橙”一致。 */
static void xu_selftest_params(XuParams* p)
{
    xu_params_default(p); /* 默认 */
    p->contrast = 18.0;
    p->highlights = -25.0;
    p->shadows = 18.0;
    p->saturation = -8.0; /* 影调 */
    xu_wide_copy(p->filmStock, 64, L"kodak_portra_400");
    p->filmStrength = 0.6; /* 胶片 */
    p->grainEnabled = TRUE;
    p->grainAmount = 14.0; /* 颗粒 */
    p->vignetteEnabled = TRUE;
    p->vignetteAmount = 22.0; /* 暗角 */
    p->splitToneEnabled = TRUE;
    p->splitShadowHue = 200;
    p->splitShadowSat = 22; /* 分离色调 */
    p->splitHighlightHue = 35;
    p->splitHighlightSat = 18; /* 高光 */
}

/* 自检失败时输出并写日志。 */
static int xu_selftest_fail(const wchar_t* what)
{
    wprintf(L"SELF_TEST_FAIL %ls\n", what ? what : L"unknown"); /* 控制台标记 */
    fflush(stdout); /* 刷新 */
    xu_log(L"自检失败：%s", what ? what : L"未知"); /* 日志 */
    return 2; /* 返回码 */
}

/* 入口。 */
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev;
    (void)cmd;
    (void)show; /* 未使用 */
    SetProcessDPIAware(); /* 高 DPI */
    if (!xu_gdiplus_init())
    {
        MessageBoxW(NULL, L"GDI+ 初始化失败。", L"光影工坊", MB_OK | MB_ICONERROR);
        return 1;
    } /* GDI+ */
    int argc = 0; /* 参数数量 */
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc); /* 解析命令行 */
    if (!argv)
    {
        xu_gdiplus_shutdown();
        return 1;
    } /* 失败 */
    int result = 0; /* 返回值 */
    if (argc >= 4 && wcscmp(argv[1], L"--self-test") == 0)
    {
        /* 自检模式 */
        const wchar_t* input = argv[2]; /* 输入 */
        const wchar_t* output = argv[3]; /* 输出 */
        int sixteen = (argc >= 5 && wcscmp(argv[4], L"--16bit") == 0); /* 16 位 */
        wchar_t err[512]; /* 错误 */
        XuImage* src = xu_image_from_file(input, err, 512); /* 读取 */
        if (!src)
        {
            result = xu_selftest_fail(err);
            goto done;
        } /* 失败 */
        XuParams p;
        xu_selftest_params(&p); /* 参数 */
        XuRenderResult res; /* 结果 */
        XuImage* out = xu_engine_render(src, &p, 0, &res); /* 渲染 */
        xu_image_unref(src); /* 释放源 */
        if (!out)
        {
            result = xu_selftest_fail(L"渲染失败（内存不足）");
            goto done;
        } /* 失败 */
        int ok; /* 保存结果 */
        if (sixteen) ok = xu_image_save_tiff16(out, output, err, 512); /* 16 位 TIFF */
        else
        {
            const wchar_t* dot = wcsrchr(output, L'.');
            wchar_t ext[16] = L"png";
            if (dot && wcslen(dot + 1) < 16) xu_wide_copy(ext, 16, dot + 1);
            ok = xu_image_save(out, output, ext, 95, err, 512);
        } /* 常规 */
        wprintf(L"SELF_TEST_OK %ls %d x %d\n", output, out->w, out->h); /* 成功标记 */
        fflush(stdout); /* 刷新 */
        xu_log(L"自检成功：%s（%d×%d）", output, out->w, out->h); /* 日志 */
        xu_image_unref(out); /* 释放 */
        result = ok ? 0 : 2; /* 返回码 */
        goto done; /* 结束 */
    }
    if (argc >= 3 && wcscmp(argv[1], L"--lut-test") == 0)
    {
        /* LUT 模式 */
        XuParams p;
        xu_selftest_params(&p); /* 参数 */
        wchar_t err[512];
        int ok = xu_engine_export_cube(&p, argv[2], 33, err, 512); /* 烘焙 */
        if (ok) { wprintf(L"LUT_TEST_OK %ls\n", argv[2]); } /* 成功 */
        else { wprintf(L"LUT_TEST_FAIL %ls\n", err); } /* 失败 */
        fflush(stdout); /* 刷新 */
        result = ok ? 0 : 1; /* 返回码 */
        goto done; /* 结束 */
    }
    /* GUI 模式：初始化 COM（文件夹选择框需要），然后进入主界面。 */
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); /* COM */
    const wchar_t* initial = NULL; /* 启动文件 */
    if (argc >= 2 && argv[1][0] != L'-') initial = argv[1]; /* 第一个参数当文件 */
    result = xu_ui_run(inst, initial); /* 主界面 */
    CoUninitialize(); /* 反初始化 COM */
done:
    LocalFree(argv); /* 释放参数 */
    xu_gdiplus_shutdown(); /* 关闭 GDI+ */
    return result; /* 返回 */
}