; =============================================================================
; main.asm —— 程序入口：GUI / --self-test / --lut-test
; 作者：徐某
; 自检模式不开窗口，直接跑完整胶片管线；LUT 模式烘焙 33³ .cube。
; 两者都实际写文件，徐某用 Start-Process -Wait 验证过输出确实落盘。
; =============================================================================
option casemap:none
include xu_defs.inc

EXTERN xu_gdiplus_init:PROC
EXTERN xu_gdiplus_shutdown:PROC
EXTERN xu_image_from_file:PROC
EXTERN xu_image_unref:PROC
EXTERN xu_image_save:PROC
EXTERN xu_image_save_tiff16:PROC
EXTERN xu_engine_render:PROC
EXTERN xu_engine_export_cube:PROC
EXTERN xu_params_default:PROC
EXTERN xu_wcscmp:PROC
EXTERN xu_wcscpy:PROC
EXTERN xu_strlen:PROC
EXTERN xu_strcpy:PROC
EXTERN xu_strcat:PROC
EXTERN xu_u64toa:PROC
EXTERN xu_wide_to_utf8:PROC
EXTERN xu_wcsrchr:PROC
EXTERN xu_log_utf8:PROC
EXTERN xu_log_path:PROC
EXTERN xu_malloc:PROC
EXTERN xu_free:PROC
EXTERN xu_memset:PROC
EXTERN xu_ui_run:PROC
EXTERN xu_now_ms:PROC

EXTERN GetModuleHandleW:PROC
EXTERN GetCommandLineW:PROC
EXTERN CommandLineToArgvW:PROC
EXTERN LocalFree:PROC
EXTERN SetProcessDPIAware:PROC
EXTERN ExitProcess:PROC
EXTERN GetStdHandle:PROC
EXTERN WriteFile:PROC
EXTERN AttachConsole:PROC
EXTERN CoInitializeEx:PROC
EXTERN CoUninitialize:PROC
includelib kernel32.lib
includelib shell32.lib
includelib ole32.lib

.const
align 8
m_zero REAL8 0.0

.data
g_inst      dq 0
s_selftest  dw '-','-','s','e','l','f','-','t','e','s','t',0
s_luttest   dw '-','-','l','u','t','-','t','e','s','t',0
s_16bit     dw '-','-','1','6','b','i','t',0
s_film      dw 'k','o','d','a','k','_','p','o','r','t','r','a','_','4','0','0',0
s_png       dw 'p','n','g',0
s_ok        db 'SELF_TEST_OK ',0
s_fail      db 'SELF_TEST_FAIL render or io',10,0
s_lok       db 'LUT_TEST_OK ',0
s_lfail     db 'LUT_TEST_FAIL',10,0
s_nl        db 10,0
s_x         db ' x ',0
s_dot       db '.',0

.code

; 内部：输出 ASCII 到 stdout
out_ascii PROC
    sub rsp, 48h
    mov rbx, rcx
    mov rcx, rbx
    call xu_strlen
    mov r8, rax
    mov ecx, -11                    ; STD_OUTPUT_HANDLE
    call GetStdHandle
    mov rcx, rax
    mov rdx, rbx
    lea r9, [rsp+40h]               ; 写入字节数
    mov qword ptr [rsp+20h], 0      ; lpOverlapped = NULL
    call WriteFile
    add rsp, 48h
    ret
out_ascii ENDP

; 内部：输出宽串（转 UTF-8）
out_wide PROC
    sub rsp, 38h
    mov rbx, rcx
    mov rcx, 8192
    call xu_malloc
    test rax, rax
    jz  ow_done
    mov r12, rax
    mov rcx, r12
    mov rdx, rbx
    mov r8d, 4096
    call xu_wide_to_utf8
    mov rcx, r12
    call out_ascii
    mov rcx, r12
    call xu_free
ow_done:
    add rsp, 38h
    ret
out_wide ENDP

; 内部：自检参数（电影青橙）
selftest_params PROC
    XENTER 20h
    mov rbx, rcx
    mov rcx, rbx
    call xu_params_default
    movsd xmm0, qword ptr [c_18]
    movsd qword ptr [rbx+P_CONTRAST*8], xmm0
    movsd xmm0, qword ptr [c_m25]
    movsd qword ptr [rbx+P_HIGHLIGHTS*8], xmm0
    movsd xmm0, qword ptr [c_18]
    movsd qword ptr [rbx+P_SHADOWS*8], xmm0
    movsd xmm0, qword ptr [c_m8]
    movsd qword ptr [rbx+P_SAT*8], xmm0
    lea rcx, [rbx+PSTR_FILM]
    lea rdx, [s_film]
    mov r8d, 64
    call xu_wcscpy
    movsd xmm0, qword ptr [c_06]
    movsd qword ptr [rbx+P_FILMSTR*8], xmm0
    movsd xmm0, qword ptr [c_1]
    movsd qword ptr [rbx+P_GRAINEN*8], xmm0
    movsd xmm0, qword ptr [c_14]
    movsd qword ptr [rbx+P_GRAINAMT*8], xmm0
    movsd xmm0, qword ptr [c_1]
    movsd qword ptr [rbx+P_VIGEN*8], xmm0
    movsd xmm0, qword ptr [c_22]
    movsd qword ptr [rbx+P_VIGAMT*8], xmm0
    movsd xmm0, qword ptr [c_1]
    movsd qword ptr [rbx+P_SPLITEN*8], xmm0
    movsd xmm0, qword ptr [c_200]
    movsd qword ptr [rbx+P_SPLITSH*8], xmm0
    movsd xmm0, qword ptr [c_22]
    movsd qword ptr [rbx+P_SPLITSS*8], xmm0
    movsd xmm0, qword ptr [c_35]
    movsd qword ptr [rbx+P_SPLITHH*8], xmm0
    movsd xmm0, qword ptr [c_18]
    movsd qword ptr [rbx+P_SPLITHS*8], xmm0
    XLEAVE 20h
selftest_params ENDP

.data
c_18  REAL8 18.0
c_m25 REAL8 -25.0
c_m8  REAL8 -8.0
c_06  REAL8 0.6
c_1   REAL8 1.0
c_14  REAL8 14.0
c_22  REAL8 22.0
c_200 REAL8 200.0
c_35  REAL8 35.0

.code

; 入口
PUBLIC XuMainEntry
XuMainEntry PROC
    XENTER 2500h
    call SetProcessDPIAware
    xor ecx, ecx
    call GetModuleHandleW
    mov qword ptr [g_inst], rax
    call xu_gdiplus_init
    test eax, eax
    jz  entry_exit1
    call GetCommandLineW
    mov rcx, rax
    lea rdx, [rsp+1C80h]            ; argc
    call CommandLineToArgvW
    test rax, rax
    jz  entry_exit1
    mov qword ptr [rsp+1C88h], rax  ; argv
    mov r12d, dword ptr [rsp+1C80h]
    mov r13, rax
    ; --self-test
    cmp r12d, 4
    jl  entry_lut
    mov rcx, qword ptr [r13+8]
    lea rdx, [s_selftest]
    call xu_wcscmp
    test eax, eax
    jnz entry_lut
    ; 附加控制台
    mov ecx, -1
    call AttachConsole
    mov rcx, qword ptr [r13+16]     ; 输入
    xor edx, edx
    xor r8d, r8d
    call xu_image_from_file
    test rax, rax
    jz  entry_self_fail
    mov qword ptr [rsp+1C90h], rax  ; src
    lea rcx, [rsp+100h]             ; params
    call selftest_params
    mov rcx, qword ptr [rsp+1C90h]
    lea rdx, [rsp+100h]
    xor r8d, r8d
    lea r9, [rsp+1C00h]             ; result
    call xu_engine_render
    mov qword ptr [rsp+1C98h], rax  ; out
    mov rcx, qword ptr [rsp+1C90h]
    call xu_image_unref
    cmp qword ptr [rsp+1C98h], 0
    je  entry_self_fail
    ; 16 位？
    mov r14d, 0
    cmp r12d, 5
    jl  entry_save
    mov rcx, qword ptr [r13+32]
    lea rdx, [s_16bit]
    call xu_wcscmp
    test eax, eax
    jnz entry_save
    mov r14d, 1
entry_save:
    test r14d, r14d
    jnz entry_save16
    ; 取扩展名
    mov rcx, qword ptr [r13+24]
    mov edx, '.'
    call xu_wcsrchr
    test rax, rax
    jz  entry_savepng
    add rax, 2
    lea rcx, [rsp+1CA0h]
    mov rdx, rax
    mov r8d, 16
    call xu_wcscpy
    jmp entry_savedo
entry_savepng:
    lea rcx, [rsp+1CA0h]
    lea rdx, [s_png]
    mov r8d, 16
    call xu_wcscpy
entry_savedo:
    mov rcx, qword ptr [rsp+1C98h]
    mov rdx, qword ptr [r13+24]
    lea r8, [rsp+1CA0h]
    mov r9d, 95
    call xu_image_save
    mov r15d, eax
    jmp entry_savedone
entry_save16:
    mov rcx, qword ptr [rsp+1C98h]
    mov rdx, qword ptr [r13+24]
    call xu_image_save_tiff16
    mov r15d, eax
entry_savedone:
    lea rcx, [s_ok]
    call out_ascii
    mov rcx, qword ptr [r13+24]
    call out_wide
    mov rax, qword ptr [rsp+1C98h]
    mov ecx, dword ptr [rax+IMG_W]
    mov dword ptr [rsp+1CC0h], ecx
    mov ecx, dword ptr [rax+IMG_H]
    mov dword ptr [rsp+1CC4h], ecx
    lea rcx, [rsp+1CD0h]
    movsxd rdx, dword ptr [rsp+1CC0h]
    call xu_u64toa
    lea rcx, [s_x]
    call out_ascii
    lea rcx, [rsp+1CD0h]
    call out_ascii
    lea rcx, [s_nl]
    call out_ascii
    mov rcx, qword ptr [rsp+1C98h]
    call xu_image_unref
    test r15d, r15d
    jz  entry_self_fail
    xor r12d, r12d
    jmp entry_done
entry_self_fail:
    lea rcx, [s_fail]
    call out_ascii
    mov r12d, 2
    jmp entry_done

entry_lut:
    cmp r12d, 3
    jl  entry_gui
    mov rcx, qword ptr [r13+8]
    lea rdx, [s_luttest]
    call xu_wcscmp
    test eax, eax
    jnz entry_gui
    mov ecx, -1
    call AttachConsole
    lea rcx, [rsp+100h]
    call selftest_params
    lea rcx, [rsp+100h]
    mov rdx, qword ptr [r13+16]
    mov r8d, 33
    xor r9d, r9d
    call xu_engine_export_cube
    test eax, eax
    jz  entry_lutfail
    lea rcx, [s_lok]
    call out_ascii
    mov rcx, qword ptr [r13+16]
    call out_wide
    lea rcx, [s_nl]
    call out_ascii
    xor r12d, r12d
    jmp entry_done
entry_lutfail:
    lea rcx, [s_lfail]
    call out_ascii
    mov r12d, 1
    jmp entry_done

entry_gui:
    xor ecx, ecx
    mov edx, 2                      ; COINIT_APARTMENTTHREADED
    call CoInitializeEx
    xor r14d, r14d                  ; initial file
    cmp r12d, 2
    jl  entry_gui2
    mov rdx, qword ptr [r13+8]
    cmp word ptr [rdx], '-'
    je  entry_gui2
    mov r14, rdx
entry_gui2:
    mov rcx, qword ptr [g_inst]
    mov rdx, r14
    call xu_ui_run
    mov r12d, eax
    call CoUninitialize
entry_done:
    mov rcx, qword ptr [rsp+1C88h]
    test rcx, rcx
    jz  entry_nofree
    call LocalFree
entry_nofree:
    call xu_gdiplus_shutdown
    mov ecx, r12d
    call ExitProcess
entry_exit1:
    call xu_gdiplus_shutdown
    mov ecx, 1
    call ExitProcess
XuMainEntry ENDP

END