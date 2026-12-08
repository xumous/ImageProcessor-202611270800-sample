// 徐某：Linux 静态运行验证用 init（PID 1）
// 在 QEMU + Alpine 内核的 initramfs 中运行，无需真实 Linux 机器。
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static int run(char* const argv[])
{
    pid_t pid = fork();
    if (pid == 0)
    {
        execv(argv[0], argv);
        _exit(127);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    fprintf(stderr, "XU_TEST_STATUS=%d\n", st);
    return st;
}

int main(void)
{
    mkdir("/dev", 0755);
    mkdir("/proc", 0755);
    mkdir("/sys", 0755);
    mkdir("/tmp", 0777);
    mkdir("/root", 0777);
    mount("devtmpfs", "/dev", "devtmpfs", 0, "");
    mount("proc", "/proc", "proc", 0, "");
    mount("sysfs", "/sys", "sysfs", 0, "");
    int fd = open("/dev/console", O_RDWR);
    if (fd >= 0)
    {
        dup2(fd, 0);
        dup2(fd, 1);
        dup2(fd, 2);
    }
    setenv("QT_QPA_PLATFORM", "offscreen", 1);
    setenv("HOME", "/root", 1);
    setenv("XDG_RUNTIME_DIR", "/tmp", 1);
    fprintf(stderr, "=== XU LINUX STATIC SELFTEST START ===\n");
    char* a1[] = {(char*)"/XuVisionStudio", (char*)"--self-test", (char*)"/test.jpg", (char*)"/out.jpg", NULL};
    int r1 = run(a1);
    char* a2[] = {(char*)"/XuVisionStudio", (char*)"--lut-test", (char*)"/out.cube", NULL};
    int r2 = run(a2);
    fprintf(stderr, "XU_RESULT_SELFTEST=%d XU_RESULT_LUT=%d\n", r1, r2);
    fprintf(stderr, "=== XU LINUX STATIC SELFTEST DONE ===\n");
    sync();
    reboot(RB_POWER_OFF);
    for (;;)
        sleep(3600);
    return 0;
}