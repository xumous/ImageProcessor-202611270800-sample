// 徐某：qmake 交叉编译器启动器（自定位版本）
// qmake 的 deviceSanityCheckCompiler() 会给 QMAKE_CXX 自动追加 .exe，
// 因此这里提供真正的 exe 启动器，内部再调用同目录下对应的 .bat 包装脚本。
// 旧版本把工程绝对路径写死，工程换目录后就会失效；这里改为从自身 exe 路径推导，
// 任意目录、任意机器都能直接工作。
#include <windows.h>
#include <stdio.h>
#include <string.h>

static void directoryOf(const char* path, char* out, size_t outSize)
{
    strncpy(out, path, outSize - 1);
    out[outSize - 1] = 0;
    char* slash = strrchr(out, '\\');
    char* slash2 = strrchr(out, '/');
    if (slash2 > slash) slash = slash2;
    if (slash) *slash = 0;
}

static const char* chooseScript(const char* exe)
{
    if (strstr(exe, "link")) return "linuxlink_ndk.bat";
    if (strstr(exe, "cxx")) return "linuxcxx_ndk_compile.bat";
    return "linuxcc_ndk.bat";
}

int main(int argc, char** argv)
{
    char self[MAX_PATH];
    char dir[MAX_PATH];
    char script[MAX_PATH];
    char command[32768];
    GetModuleFileNameA(NULL, self, MAX_PATH);
    directoryOf(self, dir, sizeof(dir));
    const char* name = chooseScript(argv[0]);
    snprintf(script, sizeof(script), "%s\\%s", dir, name);
    snprintf(command, sizeof(command), "cmd.exe /c \"\"%s\"", script);
    for (int i = 1; i < argc && strlen(command) + 4 < sizeof(command); ++i)
    {
        strcat(command, " ");
        strcat(command, argv[i]);
    }
    strcat(command, "\"");
    return system(command);
}