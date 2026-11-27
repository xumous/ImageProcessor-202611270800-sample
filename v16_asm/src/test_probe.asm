; 探针：验证 ml64 + link + gdiplus 链接是否可用（徐某）
option casemap:none
EXTERN GetStdHandle:PROC
EXTERN WriteFile:PROC
EXTERN ExitProcess:PROC
EXTERN GdiplusStartup:PROC
EXTERN GdiplusShutdown:PROC
includelib kernel32.lib
includelib gdiplus.lib
.data
msg db "probe ok",13,10
.code
XuProbeEntry PROC
    sub rsp, 68h                     ; 留 32 字节影子空间与局部变量
    lea rcx, [rsp+40h]               ; token 指针
    lea rdx, [rsp+48h]               ; startup input
    xor eax, eax
    mov qword ptr [rsp+48h], 1       ; version=1
    mov qword ptr [rsp+50h], 0
    mov qword ptr [rsp+58h], 0
    lea r8, [rsp+60h]                ; output
    call GdiplusStartup
    mov ecx, -11                     ; STD_OUTPUT_HANDLE
    call GetStdHandle
    mov rcx, rax
    lea rdx, msg
    mov r8d, 10
    lea r9, [rsp+30h]
    mov qword ptr [rsp+20h], 0
    call WriteFile
    xor ecx, ecx
    call ExitProcess
XuProbeEntry ENDP
END
