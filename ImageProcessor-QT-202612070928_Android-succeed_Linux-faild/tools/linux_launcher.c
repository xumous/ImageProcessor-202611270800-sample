// 徐某：qmake 交叉编译器启动器
// qmake 的 deviceSanityCheckCompiler() 会给 QMAKE_CXX 自动追加 .exe，
// 因此这里提供真正的 exe 启动器，内部再调用对应的 .bat 包装脚本。
#include <windows.h>
#include <stdio.h>
#include <string.h>

static const char* chooseScript(const char* exe)
{
    if (strstr(exe, "link")) return
        "C:/Users/Happy/Pictures/watermark/ImageProcessor-202611302156-kuapingtai1/tools/linuxlink_ndk.bat";
    if (strstr(exe, "cxx")) return
        "C:/Users/Happy/Pictures/watermark/ImageProcessor-202611302156-kuapingtai1/tools/linuxcxx_ndk_compile.bat";
    return "C:/Users/Happy/Pictures/watermark/ImageProcessor-202611302156-kuapingtai1/tools/linuxcc_ndk.bat";
}

int main(int argc, char** argv)
{
    char command[32768];
    const char* script = chooseScript(argv[0]);
    snprintf(command, sizeof(command), "cmd.exe /c \"%s\"", script);
    for (int i = 1; i < argc && strlen(command) + 4 < sizeof(command); ++i)
    {
        strcat(command, " ");
        strcat(command, argv[i]);
    }
    return system(command);
}