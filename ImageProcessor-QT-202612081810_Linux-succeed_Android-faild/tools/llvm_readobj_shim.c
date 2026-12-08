// 徐某：llvm-readobj 兼容垫片
// Qt 5.14 的 androiddeployqt 会调用 llvm-readobj --libs；
// NDK r27 已把该选项改名为 --needed-libs，直接报 “unknown argument '--libs'”。
// 本程序放在 NDK bin 目录并命名为 llvm-readobj.exe，把参数翻译后再调用真实工具，
// 输出格式保持不变，androiddeployqt 无需修改。
#include <windows.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char** argv)
{
    char self[MAX_PATH];
    char real[MAX_PATH];
    char command[32768];
    GetModuleFileNameA(NULL, self, MAX_PATH);
    // 真实工具放在子目录，避免 androiddeployqt 用通配符再次选中带 --libs 的原始程序
    char dir[MAX_PATH];
    strncpy(dir, self, MAX_PATH - 1);
    dir[MAX_PATH - 1] = 0;
    char* slash = strrchr(dir, '\\');
    if (slash) *slash = 0;
    // 真实工具放在 NDK 之外的固定目录，androiddeployqt 不会再扫描到它
    snprintf(real, sizeof(real), "C:\\xu-tools\\elfinfo-real.exe");
    FILE* log = fopen("C:\\xu-tools\\shim.log", "a");
    if (log)
    {
        fprintf(log, "CALL:");
        for (int i = 1; i < argc; ++i) fprintf(log, " [%s]", argv[i]);
        fprintf(log, "\n");
        fclose(log);
    }
    snprintf(command, sizeof(command), "\"%s\"", real);
    for (int i = 1; i < argc; ++i)
    {
        const char* arg = argv[i];
        if (strcmp(arg, "--libs") == 0 || strcmp(arg, "-libs") == 0 || strcmp(arg, "/libs") == 0
            || strcmp(arg, "-needed-libs") == 0 || strcmp(arg, "--needed-libs") == 0)
            arg = "--needed-libs";
        if (strlen(command) + strlen(arg) + 4 >= sizeof(command)) break;
        strcat(command, " ");
        strcat(command, arg);
    }
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));
    if (!CreateProcessA(NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
        return 127;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return (int)code;
}