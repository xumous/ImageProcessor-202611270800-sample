; =============================================================================
; xu_common.asm —— 公共层：手写数学、内存、字符串、UTF-8、文件、INI、日志、迷你 JSON
; 作者：徐某
; 本工程不链接 C 运行库，pow/log/exp/sin/cos 全部由徐某用 SSE2 双精度手写；
; 目标机器只认 Windows 系统 DLL，别的什么都不用装。徐某写下这一行时，
; 反复提醒自己：每一次 call 之前 rsp 必须 16 字节对齐，否则栈会歪。
; =============================================================================
option casemap:none
include xu_defs.inc

; ---------- 系统 API 导入 ----------
EXTERN HeapAlloc:PROC
EXTERN HeapFree:PROC
EXTERN GetProcessHeap:PROC
EXTERN GetTickCount64:PROC
EXTERN GetLocalTime:PROC
EXTERN GetEnvironmentVariableW:PROC
EXTERN MultiByteToWideChar:PROC
EXTERN WideCharToMultiByte:PROC
EXTERN CreateFileW:PROC
EXTERN ReadFile:PROC
EXTERN WriteFile:PROC
EXTERN SetFilePointerEx:PROC
EXTERN GetFileSizeEx:PROC
EXTERN CloseHandle:PROC
EXTERN CreateDirectoryW:PROC
EXTERN GetFileAttributesW:PROC
EXTERN GetPrivateProfileIntW:PROC
EXTERN GetPrivateProfileStringW:PROC
EXTERN WritePrivateProfileStringW:PROC
includelib kernel32.lib

; ---------- 本模块私有浮点常量 ----------
.const
align 8
c_1         REAL8 1.0
c_2         REAL8 2.0
c_3         REAL8 3.0
c_4         REAL8 4.0
c_10        REAL8 10.0
c_19        REAL8 19.0
c_60        REAL8 60.0
c_66        REAL8 66.0
c_100       REAL8 100.0
c_120       REAL8 120.0
c_180       REAL8 180.0
c_240       REAL8 240.0
c_300       REAL8 300.0
c_360       REAL8 360.0
c_255       REAL8 255.0
c_half      REAL8 0.5
c_ln2       REAL8 0.69314718055994530942
c_invln2    REAL8 1.44269504088896340736
c_700       REAL8 700.0
c_m700      REAL8 -700.0
c_sqrt2     REAL8 1.4142135623730951
c_inv2pi    REAL8 0.15915494309189533577
c_2pi       REAL8 6.28318530717958647692
c_1_2       REAL8 0.5
c_1_3       REAL8 0.33333333333333333333
c_1_5       REAL8 0.2
c_1_7       REAL8 0.14285714285714285714
c_1_9       REAL8 0.11111111111111111111
c_1_11      REAL8 0.09090909090909090909
c_1_13      REAL8 0.07692307692307692308
c_1_15      REAL8 0.06666666666666666667
c_1_6       REAL8 0.16666666666666666667
c_1_24      REAL8 0.04166666666666666667
c_1_120     REAL8 0.00833333333333333333
c_1_720     REAL8 0.00138888888888888889
c_1_5040    REAL8 0.00019841269841269841
c_sin3      REAL8 -0.16666666666666666667
c_sin5      REAL8 0.00833333333333333333
c_sin7      REAL8 -0.00019841269841269841
c_sin9      REAL8 0.00000275573192239859
c_sin11     REAL8 -0.00000002505210838544
c_sin13     REAL8 0.00000000016059043837
c_sin15     REAL8 -0.00000000000076471637
c_sin17     REAL8 0.00000000000000281146
c_cos2      REAL8 -0.5
c_cos4      REAL8 0.04166666666666666667
c_cos6      REAL8 -0.00138888888888888889
c_cos8      REAL8 0.00002480158730158730
c_cos10     REAL8 -0.00000027557319223986
c_cos12     REAL8 0.00000000208767569879
c_cos14     REAL8 -0.00000000001147074560
c_cos16     REAL8 0.00000000000004779477
c_k1        REAL8 99.4708025861
c_k2        REAL8 161.1195681661
c_k3        REAL8 138.5177312231
c_k4        REAL8 305.0447927307
c_k5        REAL8 329.698727446
c_k6        REAL8 -0.1332047592
c_k7        REAL8 288.1221695283
c_k8        REAL8 -0.0755148492
c_1000      REAL8 1000.0
c_40000     REAL8 40000.0
c_lr        REAL8 0.2126
c_lg        REAL8 0.7152
c_lb        REAL8 0.0722
c_32767_5   REAL8 32767.5
c_thr1      REAL8 0.04045
c_thr2      REAL8 0.0031308
c_12_92     REAL8 12.92
c_055       REAL8 0.055
c_1055      REAL8 1.055
c_2_4       REAL8 2.4
c_inv24     REAL8 0.41666666666666666667
c_0055      REAL8 0.055
c_eps       REAL8 1.0e-9
c_1e_9      REAL8 1.0e-9
c_1e6       REAL8 1000000.0
c_1e12      REAL8 1000000000000.0

; ---------- 本模块私有数据 ----------
.data
g_ini_path  dw 2048 dup(0)      ; settings.ini 路径缓存（宽字符）
g_ini_ready dd 0                ; 是否已计算
g_log_path  dw 2048 dup(0)      ; 日志路径缓存
g_log_ready dd 0                ; 是否已计算
g_jp_cur    dq 0                ; JSON 解析游标（单线程使用）
sz_appdata  dw 'A','P','P','D','A','T','A',0
sz_userprof dw 'U','S','E','R','P','R','O','F','I','L','E',0
sz_suffix1  dw '\','X','u','M','o','u',' ','S','t','u','d','i','o','\','X','u','V','i','s','i','o','n','S','t','u','d','i','o',0
sz_settings dw '\','s','e','t','t','i','n','g','s','.','i','n','i',0
sz_presets  dw '\','p','r','e','s','e','t','s',0
sz_logdir   dw '\','X','u','V','i','s','i','o','n','S','t','u','d','i','o','\','l','o','g','s',0
sz_logfile  dw '\','x','u','_','v','i','s','i','o','n','.','l','o','g',0
sz_dot      dw '.',0
sz_empty_w  dw 0

.code

; =============================================================================
; 一、手写数学（SSE2 标量双精度）
; =============================================================================

; double xu_sqrt(double x)  入口 xmm0，出口 xmm0
PUBLIC xu_sqrt
xu_sqrt PROC
    sqrtsd xmm0, xmm0               ; 硬件开方，徐某最喜欢这条指令
    ret
xu_sqrt ENDP

; double xu_floor(double x)  向下取整
PUBLIC xu_floor
xu_floor PROC
    cvttsd2si eax, xmm0             ; 先向零截断
    cvtsi2sd xmm1, eax              ; 变回 double
    comisd xmm0, xmm1               ; 原值与截断值比较
    jae  fl_store                   ; 原值更大，截断值就是下界
    subsd xmm1, c_1                 ; 负数被截掉小数，减一
fl_store:
    movsd xmm0, xmm1
    ret
xu_floor ENDP

; double xu_ceil(double x)  向上取整
PUBLIC xu_ceil
xu_ceil PROC
    cvttsd2si eax, xmm0             ; 向零截断
    cvtsi2sd xmm1, eax
    comisd xmm0, xmm1
    jbe  ce_store                   ; 原值更小，截断值就是上界
    addsd xmm1, c_1                 ; 正数还有余量，加一
ce_store:
    movsd xmm0, xmm1
    ret
xu_ceil ENDP

; int xu_round_i(double x)  四舍五入（C 语义）
PUBLIC xu_round_i
xu_round_i PROC
    xorpd xmm1, xmm1                ; 0.0
    comisd xmm0, xmm1               ; 判符号
    jb   ri_neg                     ; 负数分支
    addsd xmm0, c_half              ; 正数加 0.5
    cvttsd2si eax, xmm0             ; 截断
    ret
ri_neg:
    subsd xmm0, c_half              ; 负数减 0.5
    cvttsd2si eax, xmm0
    ret
xu_round_i ENDP

; double xu_clamp(double v,double lo,double hi)  xmm0,xmm1,xmm2
PUBLIC xu_clamp
xu_clamp PROC
    maxsd xmm0, xmm1                ; 下界
    minsd xmm0, xmm2                ; 上界
    ret
xu_clamp ENDP

; int xu_clamp_i(int v,int lo,int hi)  ecx,edx,r8d -> eax
PUBLIC xu_clamp_i
xu_clamp_i PROC
    mov eax, ecx                    ; v
    cmp eax, edx
    jge ci_1
    mov eax, edx                    ; 小于下界
ci_1:
    cmp eax, r8d
    jle ci_2
    mov eax, r8d                    ; 大于上界
ci_2:
    ret
xu_clamp_i ENDP

; int xu_imin(int a,int b)  ecx,edx -> eax
PUBLIC xu_imin
xu_imin PROC
    mov eax, ecx
    cmp eax, edx
    jle mn_done
    mov eax, edx
mn_done:
    ret
xu_imin ENDP

; int xu_imax(int a,int b)  ecx,edx -> eax
PUBLIC xu_imax
xu_imax PROC
    mov eax, ecx
    cmp eax, edx
    jge mx_done
    mov eax, edx
mx_done:
    ret
xu_imax ENDP

; int xu_unit_to_byte(double v)  xmm0 -> eax
PUBLIC xu_unit_to_byte
xu_unit_to_byte PROC
    xorpd xmm1, xmm1                ; 0
    maxsd xmm0, xmm1                ; 下界
    movsd xmm1, c_1
    minsd xmm0, xmm1                ; 上界
    mulsd xmm0, c_255               ; 0..255
    addsd xmm0, c_half              ; 四舍五入
    cvttsd2si eax, xmm0
    ret
xu_unit_to_byte ENDP

; double xu_luma(int r,int g,int b)  ecx,edx,r8d -> xmm0
PUBLIC xu_luma
xu_luma PROC
    cvtsi2sd xmm0, ecx              ; 红
    mulsd xmm0, c_lr                ; 0.2126
    cvtsi2sd xmm1, edx              ; 绿
    mulsd xmm1, c_lg                ; 0.7152
    addsd xmm0, xmm1
    cvtsi2sd xmm1, r8d              ; 蓝
    mulsd xmm1, c_lb                ; 0.0722
    addsd xmm0, xmm1
    ret
xu_luma ENDP

; double xu_luma_f(double r,double g,double b)  xmm0,1,2 -> xmm0
PUBLIC xu_luma_f
xu_luma_f PROC
    mulsd xmm0, c_lr
    mulsd xmm1, c_lg
    mulsd xmm2, c_lb
    addsd xmm0, xmm1
    addsd xmm0, xmm2
    ret
xu_luma_f ENDP

; double xu_srgb_to_linear(double v)  xmm0
PUBLIC xu_srgb_to_linear
xu_srgb_to_linear PROC
    comisd xmm0, c_thr1             ; v <= 0.04045 ?
    ja   sl_pow
    divsd xmm0, c_12_92             ; 线性段
    ret
sl_pow:
    addsd xmm0, c_055               ; v+0.055
    divsd xmm0, c_1055              ; /1.055
    movsd xmm1, c_2_4               ; 指数 2.4
    jmp  xu_pow                     ; 尾调用
xu_srgb_to_linear ENDP

; double xu_linear_to_srgb(double v)  xmm0
PUBLIC xu_linear_to_srgb
xu_linear_to_srgb PROC
    comisd xmm0, c_thr2             ; v <= 0.0031308 ?
    ja   ls_pow
    mulsd xmm0, c_12_92             ; 线性段
    ret
ls_pow:
    movsd xmm1, c_inv24             ; 1/2.4
    sub rsp, 28h                    ; 影子空间，保持对齐
    call xu_pow                     ; v^(1/2.4)
    add rsp, 28h
    mulsd xmm0, c_1055              ; *1.055
    subsd xmm0, c_0055              ; -0.055
    ret
xu_linear_to_srgb ENDP

; double xu_exp(double x)  e^x
PUBLIC xu_exp
xu_exp PROC
    maxsd xmm0, c_m700              ; 下限
    minsd xmm0, c_700               ; 上限
    movsd xmm1, xmm0
    mulsd xmm1, c_invln2            ; x/ln2
    cvtsd2si eax, xmm1              ; 就近取整得 k
    cvtsi2sd xmm2, eax
    movsd xmm3, xmm2
    mulsd xmm3, c_ln2               ; k*ln2
    subsd xmm0, xmm3                ; r
    movsd xmm4, c_1_5040
    mulsd xmm4, xmm0
    addsd xmm4, c_1_720
    mulsd xmm4, xmm0
    addsd xmm4, c_1_120
    mulsd xmm4, xmm0
    addsd xmm4, c_1_24
    mulsd xmm4, xmm0
    addsd xmm4, c_1_6
    mulsd xmm4, xmm0
    addsd xmm4, c_half
    mulsd xmm4, xmm0
    addsd xmm4, c_1
    mulsd xmm4, xmm0
    addsd xmm4, c_1                 ; 多项式结果
    add eax, 1023                   ; 指数偏置
    mov ecx, eax
    shl rcx, 52                     ; 2^k 的位模式
    movq xmm5, rcx
    mulsd xmm4, xmm5
    movsd xmm0, xmm4
    ret
xu_exp ENDP

; double xu_log(double x)  自然对数
PUBLIC xu_log
xu_log PROC
    xorpd xmm1, xmm1
    comisd xmm0, xmm1               ; x<=0 ?
    jbe  lg_neg
    movq rax, xmm0
    mov rcx, rax
    shr rcx, 52
    and ecx, 7FFh
    sub ecx, 1023                   ; e
    mov rdx, 000FFFFFFFFFFFFFh
    and rax, rdx
    mov rdx, 3FF0000000000000h
    or rax, rdx                     ; 尾数到 [1,2)
    movq xmm2, rax
    comisd xmm2, c_sqrt2
    jbe  lg_ok
    mulsd xmm2, c_half
    inc ecx
lg_ok:
    movsd xmm3, xmm2
    subsd xmm3, c_1                 ; m-1
    movsd xmm4, xmm2
    addsd xmm4, c_1                 ; m+1
    divsd xmm3, xmm4                ; t
    movsd xmm5, xmm3
    mulsd xmm5, xmm3                ; t^2
    movsd xmm6, c_1_15
    mulsd xmm6, xmm5
    addsd xmm6, c_1_13
    mulsd xmm6, xmm5
    addsd xmm6, c_1_11
    mulsd xmm6, xmm5
    addsd xmm6, c_1_9
    mulsd xmm6, xmm5
    addsd xmm6, c_1_7
    mulsd xmm6, xmm5
    addsd xmm6, c_1_5
    mulsd xmm6, xmm5
    addsd xmm6, c_1_3
    mulsd xmm6, xmm5
    addsd xmm6, c_1
    mulsd xmm6, xmm3
    addsd xmm6, xmm6                ; 2*(t*p)
    cvtsi2sd xmm7, ecx
    mulsd xmm7, c_ln2
    addsd xmm6, xmm7
    movsd xmm0, xmm6
    ret
lg_neg:
    movsd xmm0, c_m700
    ret
xu_log ENDP

; double xu_pow(double x,double y)  xmm0,xmm1
PUBLIC xu_pow
xu_pow PROC
    sub rsp, 28h
    movsd qword ptr [rsp+20h], xmm1 ; 保存指数
    xorpd xmm2, xmm2
    comisd xmm0, xmm2
    jbe  pw_zero
    call xu_log                     ; ln(x)
    mulsd xmm0, qword ptr [rsp+20h]
    call xu_exp
    add rsp, 28h
    ret
pw_zero:
    xorpd xmm0, xmm0
    add rsp, 28h
    ret
xu_pow ENDP

; double xu_sin(double x)
PUBLIC xu_sin
xu_sin PROC
    movsd xmm1, xmm0
    mulsd xmm1, c_inv2pi
    cvtsd2si eax, xmm1
    cvtsi2sd xmm2, eax
    mulsd xmm2, c_2pi
    subsd xmm0, xmm2                ; r
    movsd xmm3, xmm0
    mulsd xmm3, xmm0                ; r^2
    movsd xmm4, c_sin17
    mulsd xmm4, xmm3
    addsd xmm4, c_sin15
    mulsd xmm4, xmm3
    addsd xmm4, c_sin13
    mulsd xmm4, xmm3
    addsd xmm4, c_sin11
    mulsd xmm4, xmm3
    addsd xmm4, c_sin9
    mulsd xmm4, xmm3
    addsd xmm4, c_sin7
    mulsd xmm4, xmm3
    addsd xmm4, c_sin5
    mulsd xmm4, xmm3
    addsd xmm4, c_sin3
    mulsd xmm4, xmm3
    addsd xmm4, c_1
    mulsd xmm4, xmm0
    movsd xmm0, xmm4
    ret
xu_sin ENDP

; double xu_cos(double x)
PUBLIC xu_cos
xu_cos PROC
    movsd xmm1, xmm0
    mulsd xmm1, c_inv2pi
    cvtsd2si eax, xmm1
    cvtsi2sd xmm2, eax
    mulsd xmm2, c_2pi
    subsd xmm0, xmm2
    movsd xmm3, xmm0
    mulsd xmm3, xmm0
    movsd xmm4, c_cos16
    mulsd xmm4, xmm3
    addsd xmm4, c_cos14
    mulsd xmm4, xmm3
    addsd xmm4, c_cos12
    mulsd xmm4, xmm3
    addsd xmm4, c_cos10
    mulsd xmm4, xmm3
    addsd xmm4, c_cos8
    mulsd xmm4, xmm3
    addsd xmm4, c_cos6
    mulsd xmm4, xmm3
    addsd xmm4, c_cos4
    mulsd xmm4, xmm3
    addsd xmm4, c_cos2
    mulsd xmm4, xmm3
    addsd xmm4, c_1
    movsd xmm0, xmm4
    ret
xu_cos ENDP

; double xu_smoothstep(double x,double e0,double e1)  xmm0,1,2
PUBLIC xu_smoothstep
xu_smoothstep PROC
    subsd xmm0, xmm1                ; x-e0
    subsd xmm2, xmm1                ; e1-e0
    divsd xmm0, xmm2                ; t
    xorpd xmm3, xmm3
    maxsd xmm0, xmm3
    minsd xmm0, c_1
    movsd xmm3, xmm0
    mulsd xmm3, xmm0                ; t^2
    movsd xmm4, c_2
    movsd xmm5, c_2
    mulsd xmm5, xmm0
    subsd xmm4, xmm5                ; 3-2t
    mulsd xmm3, xmm4
    movsd xmm0, xmm3
    ret
xu_smoothstep ENDP

; double xu_lerp(double a,double b,double t)  xmm0,1,2
PUBLIC xu_lerp
xu_lerp PROC
    subsd xmm1, xmm0
    mulsd xmm1, xmm2
    addsd xmm0, xmm1
    ret
xu_lerp ENDP

; double xu_noise_hash(int x,int y,int seed)  ecx,edx,r8d -> xmm0
PUBLIC xu_noise_hash
xu_noise_hash PROC
    imul eax, ecx, 374761393        ; x*素数
    imul r9d, edx, 668265263        ; y*素数
    add  eax, r9d
    imul r9d, r8d, -2048144789      ; seed*2246822519（补码）
    add  eax, r9d
    mov  r9d, eax
    shr  r9d, 13
    xor  eax, r9d
    imul eax, eax, 1274126177
    mov  r9d, eax
    shr  r9d, 16
    xor  eax, r9d
    and  eax, 0FFFFh
    cvtsi2sd xmm0, eax
    divsd xmm0, c_32767_5
    subsd xmm0, c_1
    ret
xu_noise_hash ENDP

; void xu_kelvin_to_rgb(double kelvin,double* r,double* g,double* b)
PUBLIC xu_kelvin_to_rgb
xu_kelvin_to_rgb PROC
    XENTER 60h
    mov rbx, rcx                    ; r 指针
    mov rsi, rdx                    ; g 指针
    mov rdi, r8                     ; b 指针
    maxsd xmm0, c_1000              ; 色温下限
    minsd xmm0, c_40000             ; 色温上限
    divsd xmm0, c_100               ; k=T/100
    movsd qword ptr [rsp+40h], xmm0 ; 保存 k
    comisd xmm0, c_66
    ja   kr_high
    movsd xmm1, c_255
    movsd qword ptr [rsp+48h], xmm1 ; r=255
    movsd xmm0, qword ptr [rsp+40h]
    call xu_log                     ; ln(k)
    mulsd xmm0, c_k1
    subsd xmm0, c_k2
    movsd qword ptr [rsp+50h], xmm0 ; g
    movsd xmm0, qword ptr [rsp+40h]
    comisd xmm0, c_19
    jbe  kr_b0
    subsd xmm0, c_10
    call xu_log
    mulsd xmm0, c_k3
    subsd xmm0, c_k4
    jmp  kr_bstore
kr_b0:
    xorpd xmm0, xmm0                ; 极低温蓝=0
kr_bstore:
    movsd qword ptr [rsp+58h], xmm0 ; b
    jmp  kr_emit
kr_high:
    movsd xmm0, qword ptr [rsp+40h]
    subsd xmm0, c_60                ; k-60
    movsd qword ptr [rsp+60h], xmm0
    movsd xmm1, c_k6
    call xu_pow
    mulsd xmm0, c_k5
    movsd qword ptr [rsp+48h], xmm0 ; r
    movsd xmm0, qword ptr [rsp+60h]
    movsd xmm1, c_k8
    call xu_pow
    mulsd xmm0, c_k7
    movsd qword ptr [rsp+50h], xmm0 ; g
    movsd xmm1, c_255
    movsd qword ptr [rsp+58h], xmm1 ; b=255
kr_emit:
    xorpd xmm7, xmm7
    movsd xmm0, qword ptr [rsp+48h]
    maxsd xmm0, xmm7
    minsd xmm0, c_255
    divsd xmm0, c_255
    movsd qword ptr [rbx], xmm0     ; 写红
    movsd xmm0, qword ptr [rsp+50h]
    maxsd xmm0, xmm7
    minsd xmm0, c_255
    divsd xmm0, c_255
    movsd qword ptr [rsi], xmm0     ; 写绿
    movsd xmm0, qword ptr [rsp+58h]
    maxsd xmm0, xmm7
    minsd xmm0, c_255
    divsd xmm0, c_255
    movsd qword ptr [rdi], xmm0     ; 写蓝
    XLEAVE 60h
xu_kelvin_to_rgb ENDP

; void xu_rgb_to_hsv(double r,double g,double b,double* h,double* s,double* v)
PUBLIC xu_rgb_to_hsv
xu_rgb_to_hsv PROC
    movsd xmm3, xmm0                ; max
    maxsd xmm3, xmm1
    maxsd xmm3, xmm2
    movsd xmm4, xmm0                ; min
    minsd xmm4, xmm1
    minsd xmm4, xmm2
    movsd xmm5, xmm3
    subsd xmm5, xmm4                ; delta
    movsd qword ptr [r8], xmm3      ; *v
    xorpd xmm6, xmm6
    comisd xmm3, xmm6
    jbe  hv_s0
    movsd xmm6, xmm5
    divsd xmm6, xmm3
    movsd qword ptr [rdx], xmm6     ; *s
    jmp  hv_hue
hv_s0:
    movsd qword ptr [rdx], xmm6     ; 饱和 0
hv_hue:
    comisd xmm5, c_eps
    jbe  hv_h0
    comisd xmm3, xmm0
    jne  hv_notr
    movsd xmm6, xmm1
    subsd xmm6, xmm2
    divsd xmm6, xmm5
    mulsd xmm6, c_60
    jmp  hv_fix
hv_notr:
    comisd xmm3, xmm1
    jne  hv_blue
    movsd xmm6, xmm2
    subsd xmm6, xmm0
    divsd xmm6, xmm5
    addsd xmm6, c_2
    mulsd xmm6, c_60
    jmp  hv_fix
hv_blue:
    movsd xmm6, xmm0
    subsd xmm6, xmm1
    divsd xmm6, xmm5
    addsd xmm6, c_4
    mulsd xmm6, c_60
hv_fix:
    xorpd xmm7, xmm7
    comisd xmm6, xmm7
    jae  hv_store
    addsd xmm6, c_360
hv_store:
    movsd qword ptr [rcx], xmm6
    ret
hv_h0:
    xorpd xmm6, xmm6
    movsd qword ptr [rcx], xmm6
    ret
xu_rgb_to_hsv ENDP

; void xu_hsv_to_rgb(double h,double s,double v,double* r,double* g,double* b)
PUBLIC xu_hsv_to_rgb
xu_hsv_to_rgb PROC
    movsd xmm3, xmm0
    divsd xmm3, c_360               ; h/360
    cvttsd2si eax, xmm3
    cvtsi2sd xmm4, eax
    mulsd xmm4, c_360
    subsd xmm0, xmm4                ; h 归约
    xorpd xmm5, xmm5
    comisd xmm0, xmm5
    jae  hs_ok
    addsd xmm0, c_360
hs_ok:
    movsd xmm3, xmm2
    mulsd xmm3, xmm1                ; c=v*s
    movsd xmm4, xmm0
    divsd xmm4, c_60                ; h/60
    movsd xmm5, xmm4
    divsd xmm5, c_2
    cvttsd2si eax, xmm5
    cvtsi2sd xmm6, eax
    mulsd xmm6, c_2
    subsd xmm4, xmm6                ; fmod(h/60,2) 近似
    subsd xmm4, c_1
    movq rax, xmm4
    mov r9, 7FFFFFFFFFFFFFFFh
    and rax, r9                     ; 取绝对值
    movq xmm4, rax
    movsd xmm5, c_1
    subsd xmm5, xmm4
    mulsd xmm5, xmm3                ; x
    movsd xmm6, xmm2
    subsd xmm6, xmm3                ; m=v-c
    comisd xmm0, c_60
    jb   hs_seg0
    comisd xmm0, c_120
    jb   hs_seg1
    comisd xmm0, c_180
    jb   hs_seg2
    comisd xmm0, c_240
    jb   hs_seg3
    comisd xmm0, c_300
    jb   hs_seg4
    movsd xmm7, xmm3                ; r=c
    addsd xmm7, xmm6
    movsd xmm8, xmm6                ; g=m
    movsd xmm9, xmm5                ; b=x
    addsd xmm9, xmm6
    jmp  hs_out
hs_seg0:
    movsd xmm7, xmm3                ; r=c
    addsd xmm7, xmm6
    movsd xmm8, xmm5                ; g=x
    addsd xmm8, xmm6
    movsd xmm9, xmm6                ; b=m
    jmp  hs_out
hs_seg1:
    movsd xmm7, xmm5
    addsd xmm7, xmm6                ; r=x+m
    movsd xmm8, xmm3
    addsd xmm8, xmm6                ; g=c+m
    movsd xmm9, xmm6
    jmp  hs_out
hs_seg2:
    movsd xmm7, xmm6
    movsd xmm8, xmm3
    addsd xmm8, xmm6
    movsd xmm9, xmm5
    addsd xmm9, xmm6
    jmp  hs_out
hs_seg3:
    movsd xmm7, xmm6
    movsd xmm8, xmm5
    addsd xmm8, xmm6
    movsd xmm9, xmm3
    addsd xmm9, xmm6
    jmp  hs_out
hs_seg4:
    movsd xmm7, xmm5
    addsd xmm7, xmm6
    movsd xmm8, xmm6
    movsd xmm9, xmm3
    addsd xmm9, xmm6
hs_out:
    movsd qword ptr [rcx], xmm7
    movsd qword ptr [rdx], xmm8
    movsd qword ptr [r8], xmm9
    ret
xu_hsv_to_rgb ENDP

; =============================================================================
; 二、内存与字符串
; =============================================================================

; void* xu_malloc(size_t n)
PUBLIC xu_malloc
xu_malloc PROC
    sub rsp, 48h
    test rcx, rcx
    jnz  ma_1
    mov ecx, 1
ma_1:
    mov qword ptr [rsp+40h], rcx    ; 保存字节数（避开影子空间）
    call GetProcessHeap
    mov rcx, rax
    mov r8, qword ptr [rsp+40h]
    xor edx, edx
    call HeapAlloc
    add rsp, 48h
    ret
xu_malloc ENDP

; void* xu_calloc(size_t n)（清零）
PUBLIC xu_calloc
xu_calloc PROC
    sub rsp, 48h
    test rcx, rcx
    jnz  ca_1
    mov ecx, 1
ca_1:
    mov qword ptr [rsp+40h], rcx
    call GetProcessHeap
    mov rcx, rax
    mov r8, qword ptr [rsp+40h]
    mov edx, 8                      ; HEAP_ZERO_MEMORY
    call HeapAlloc
    add rsp, 48h
    ret
xu_calloc ENDP

; void xu_free(void* p)
PUBLIC xu_free
xu_free PROC
    test rcx, rcx
    jz   fr_done
    sub rsp, 48h
    mov qword ptr [rsp+40h], rcx
    call GetProcessHeap
    mov rcx, rax
    xor edx, edx
    mov r8, qword ptr [rsp+40h]
    call HeapFree
    add rsp, 48h
fr_done:
    ret
xu_free ENDP

; size_t xu_wcslen(const wchar_t* s)
PUBLIC xu_wcslen
xu_wcslen PROC
    xor eax, eax
wl_loop:
    cmp word ptr [rcx+rax*2], 0
    je  wl_done
    inc rax
    jmp wl_loop
wl_done:
    ret
xu_wcslen ENDP

; size_t xu_wcscpy(wchar_t* dst,const wchar_t* src,size_t cap)
PUBLIC xu_wcscpy
xu_wcscpy PROC
    xor eax, eax
    test r8, r8
    jz  wc_done
wc_loop:
    lea r9, [rax+1]
    cmp r9, r8
    jae wc_term
    mov r9w, word ptr [rdx+rax*2]
    mov word ptr [rcx+rax*2], r9w
    test r9w, r9w
    jz  wc_done
    inc rax
    jmp wc_loop
wc_term:
    mov word ptr [rcx+rax*2], 0
wc_done:
    ret
xu_wcscpy ENDP

; size_t xu_wcscat(wchar_t* dst,const wchar_t* src,size_t cap)
PUBLIC xu_wcscat
xu_wcscat PROC
    XENTER 20h
    mov rbx, rcx
    mov rsi, rdx
    mov rdi, r8
    call xu_wcslen
    lea rdx, [rbx+rax*2]
    mov rcx, rdx
    mov rdx, rsi
    sub rdi, rax
    jns  wcat_1
    xor edi, edi
wcat_1:
    mov r8, rdi
    call xu_wcscpy
    XLEAVE 20h
xu_wcscat ENDP

; int xu_wcscmp(a,b)
PUBLIC xu_wcscmp
xu_wcscmp PROC
        
cc_loop:
    movzx r8d, word ptr [rcx]
    movzx r9d, word ptr [rdx]
    cmp r8d, r9d
    jne cc_diff
    test r8d, r8d
    jz  cc_eq
    add rcx, 2
    add rdx, 2
    jmp cc_loop
cc_diff:
    mov eax, r8d
    sub eax, r9d
    ret
cc_eq:
    xor eax, eax
    ret
xu_wcscmp ENDP

; int xu_wcsicmp(a,b)
PUBLIC xu_wcsicmp
xu_wcsicmp PROC
ci_loop:
    movzx r8d, word ptr [rcx]
    movzx r9d, word ptr [rdx]
    cmp r8d, 'A'
    jb  ci_a
    cmp r8d, 'Z'
    ja  ci_a
    add r8d, 20h
ci_a:
    cmp r9d, 'A'
    jb  ci_b
    cmp r9d, 'Z'
    ja  ci_b
    add r9d, 20h
ci_b:
    cmp r8d, r9d
    jne ci_diff
    test r8d, r8d
    jz  ci_eq
    add rcx, 2
    add rdx, 2
    jmp ci_loop
ci_diff:
    mov eax, r8d
    sub eax, r9d
    ret
ci_eq:
    xor eax, eax
    ret
xu_wcsicmp ENDP

; wchar_t* xu_wcschr(const wchar_t* s,int ch)
PUBLIC xu_wcschr
xu_wcschr PROC
    mov rax, rcx
wc_scan:
    movzx r8d, word ptr [rax]
    cmp r8d, edx
    je  wc_hit
    test r8d, r8d
    jz  wc_miss
    add rax, 2
    jmp wc_scan
wc_hit:
    ret
wc_miss:
    xor eax, eax
    ret
xu_wcschr ENDP

; wchar_t* xu_wcsrchr(const wchar_t* s,int ch)
PUBLIC xu_wcsrchr
xu_wcsrchr PROC
    xor eax, eax
    mov r8, rcx
sr_loop:
    movzx r9d, word ptr [r8]
    test r9d, r9d
    jz  sr_done
    cmp r9d, edx
    jne sr_next
    mov rax, r8
sr_next:
    add r8, 2
    jmp sr_loop
sr_done:
    ret
xu_wcsrchr ENDP

; size_t xu_strlen(const char* s)
PUBLIC xu_strlen
xu_strlen PROC
    xor eax, eax
st_loop:
    cmp byte ptr [rcx+rax], 0
    je  st_done
    inc rax
    jmp st_loop
st_done:
    ret
xu_strlen ENDP

; size_t xu_strcpy(char* dst,const char* src,size_t cap)
PUBLIC xu_strcpy
xu_strcpy PROC
    xor eax, eax
    test r8, r8
    jz  sc_done
sc_loop:
    lea r9, [rax+1]
    cmp r9, r8
    jae sc_term
    mov r9b, byte ptr [rdx+rax]
    mov byte ptr [rcx+rax], r9b
    test r9b, r9b
    jz  sc_done
    inc rax
    jmp sc_loop
sc_term:
    mov byte ptr [rcx+rax], 0
sc_done:
    ret
xu_strcpy ENDP

; size_t xu_strcat(char* dst,const char* src,size_t cap)
PUBLIC xu_strcat
xu_strcat PROC
    XENTER 20h
    mov rbx, rcx
    mov rsi, rdx
    mov rdi, r8
    call xu_strlen
    lea rdx, [rbx+rax]
    mov rcx, rdx
    mov rdx, rsi
    sub rdi, rax
    jns  stc_1
    xor edi, edi
stc_1:
    mov r8, rdi
    call xu_strcpy
    XLEAVE 20h
xu_strcat ENDP

; void xu_wmemcpy8(void* dst,const void* src,size_t bytes)  （内部小工具）
PUBLIC xu_memcpy
xu_memcpy PROC
    xor eax, eax
    test r8, r8
    jz  mc_done
mc_loop:
    mov r9b, byte ptr [rdx+rax]
    mov byte ptr [rcx+rax], r9b
    inc rax
    cmp rax, r8
    jb  mc_loop
mc_done:
    ret
xu_memcpy ENDP

; void xu_memset(void* dst,int value,size_t bytes)
PUBLIC xu_memset
xu_memset PROC
    xor eax, eax
    test r8, r8
    jz  ms_done
ms_loop:
    mov byte ptr [rcx+rax], dl
    inc rax
    cmp rax, r8
    jb  ms_loop
ms_done:
    ret
xu_memset ENDP

; int xu_utf8_to_wide(const char* u8,wchar_t* out,int cap) -> 字符数
PUBLIC xu_utf8_to_wide
xu_utf8_to_wide PROC
    sub rsp, 48h                    ; 影子空间 + 两个栈参数
    mov r10, rcx                    ; u8
    mov r11, rdx                    ; out
    mov eax, r8d                    ; cap
    mov rcx, 65001                  ; CP_UTF8
    xor edx, edx                    ; flags
    mov r8, r10                     ; 源
    mov r9d, -1                     ; 到终止符
    mov qword ptr [rsp+20h], r11    ; 目标
    mov dword ptr [rsp+28h], eax    ; 容量
    call MultiByteToWideChar
    add rsp, 48h
    ret
xu_utf8_to_wide ENDP

; int xu_wide_to_utf8(char* out,const wchar_t* w,int cap) -> 字节数
PUBLIC xu_wide_to_utf8
xu_wide_to_utf8 PROC
    sub rsp, 58h                    ; 影子空间 + 四个栈参数
    mov r10, rdx                    ; 宽串（源）
    mov r11, rcx                    ; UTF-8 输出缓冲
    mov eax, r8d                    ; 容量
    mov rcx, 65001                  ; CP_UTF8
    xor edx, edx                    ; flags
    mov r8, r10                     ; 源
    mov r9d, -1                     ; 到终止符
    mov qword ptr [rsp+20h], r11    ; 目标
    mov dword ptr [rsp+28h], eax    ; 容量
    mov qword ptr [rsp+30h], 0      ; 默认字符
    mov qword ptr [rsp+38h], 0      ; 使用默认标记
    call WideCharToMultiByte
    add rsp, 58h
    ret
xu_wide_to_utf8 ENDP

; =============================================================================
; 三、数字格式化与解析（不依赖 CRT）
; =============================================================================

; size_t xu_u64toa(char* buf, unsigned long long v)  rcx,rdx -> rax
PUBLIC xu_u64toa
xu_u64toa PROC
    XENTER 40h
    mov r8, rcx                     ; 输出
    mov rax, rdx                    ; 数值
    lea r9, [rsp+40h]               ; 数字暂存
    xor r10, r10                    ; 位数
    test rax, rax
    jnz  u_loop
    mov byte ptr [r8], '0'
    mov byte ptr [r8+1], 0
    mov eax, 1
    XLEAVE 40h
u_loop:
    xor edx, edx
    mov rcx, 10
    div rcx                         ; rax=商, rdx=余
    add dl, '0'
    mov byte ptr [r9+r10], dl
    inc r10
    test rax, rax
    jnz u_loop
    xor r11, r11                    ; 写出下标
u_rev:
    dec r10
    mov dl, byte ptr [r9+r10]
    mov byte ptr [r8+r11], dl
    inc r11
    test r10, r10
    jnz u_rev
    mov byte ptr [r8+r11], 0
    mov rax, r11
    XLEAVE 40h
xu_u64toa ENDP

; size_t xu_ftoa(char* buf, double v)  rcx, xmm0 -> rax
PUBLIC xu_ftoa
xu_ftoa PROC
    XENTER 90h
    mov rbx, rcx                    ; 缓冲区
    mov qword ptr [rsp+70h], rcx    ; 另存缓冲区起点，收尾算长度
    mov rdi, rcx                    ; 写出游标
    xorpd xmm1, xmm1
    comisd xmm0, xmm1
    jne  f_nz
    mov byte ptr [rdi], '0'
    inc rdi
    jmp  f_end
f_nz:
    ja   f_pos
    mov byte ptr [rdi], '-'
    inc rdi
    movq rax, xmm0                  ; 取绝对值
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm0, rax
f_pos:
    comisd xmm0, c_1e_9
    jae  f_big
    mov byte ptr [rdi], '0'
    inc rdi
    jmp  f_end
f_big:
    movsd xmm1, xmm0
    cvttsd2si rax, xmm1
    cvtsi2sd xmm2, rax
    comisd xmm1, xmm2
    jne  f_frac
    ; 整数直接输出（含大整数，如颜色值 32 位）
    mov rcx, rdi
    mov rdx, rax
    call xu_u64toa
    add rdi, rax
    jmp  f_end
f_frac:
    xor r8d, r8d                    ; e
    movsd xmm3, xmm0
f_e1:
    comisd xmm3, c_10
    jb   f_e2
    divsd xmm3, c_10
    inc r8d
    jmp  f_e1
f_e2:
    comisd xmm3, c_1
    jae  f_e3
    mulsd xmm3, c_10
    dec r8d
    jmp  f_e2
f_e3:
    mov ecx, 5
    sub ecx, r8d                    ; 小数位=5-e
    cmp ecx, 0
    jge  f_e4
    xor ecx, ecx
f_e4:
    cmp ecx, 12
    jle  f_e5
    mov ecx, 12
f_e5:
    mov r12d, ecx                   ; 保存小数位数
    ; scale = 10^decimals
    movsd xmm4, c_1
    xor eax, eax
f_sc1:
    cmp eax, r12d
    jge  f_sc2
    mulsd xmm4, c_10
    inc eax
    jmp  f_sc1
f_sc2:
    ; pow10 作为整数
    mov r13, 1
    xor eax, eax
f_sc3:
    cmp eax, r12d
    jge  f_sc4
    imul r13, r13, 10
    inc eax
    jmp  f_sc3
f_sc4:
    mulsd xmm0, xmm4
    addsd xmm0, c_half
    cvttsd2si r14, xmm0             ; 放大后的整数
    mov rax, r14
    xor edx, edx
    div r13                         ; rax=整数部分, rdx=小数部分
    mov r15, rdx                    ; 保存小数部分
    mov rcx, rdi
    mov rdx, rax
    call xu_u64toa
    add rdi, rax
    test r12d, r12d
    jz   f_end
    mov byte ptr [rdi], '.'
    inc rdi
    ; 小数部分左补零，位数 r12d
    mov rcx, r12
    sub rcx, 1
    mov rax, 1
f_pad:
    test rcx, rcx
    jz  f_pad_end
    imul rax, rax, 10
    dec rcx
    jmp f_pad
f_pad_end:
    mov rbx, rax                    ; 当前位权
f_dig:
    test rbx, rbx
    jz  f_end
    mov rax, r15
    xor edx, edx
    div rbx                         ; 取一位
    add al, '0'
    mov byte ptr [rdi], al
    inc rdi
    mov r15, rdx                    ; 余数
    mov rax, rbx
    xor edx, edx
    mov rcx, 10
    div rcx
    mov rbx, rax                    ; 位权缩小
    jmp f_dig
f_end:
    mov byte ptr [rdi], 0
    mov rax, rdi
    sub rax, qword ptr [rsp+70h]    ; 长度 = 写指针 - 起点
    XLEAVE 90h
xu_ftoa ENDP

; double xu_atof_core(const char* text, const char** endptr)
; 入口 rcx=文本, rdx=结束指针存放处（可为 0），返回 xmm0
PUBLIC xu_atof_core
xu_atof_core PROC
    XENTER 30h
    mov rsi, rcx                    ; 游标
    xor r11d, r11d                  ; 负号标记
    mov al, byte ptr [rsi]
    cmp al, '-'
    jne  af_plus
    mov r11d, 1
    inc rsi
    jmp  af_int
af_plus:
    cmp al, '+'
    jne  af_int
    inc rsi
af_int:
    xorpd xmm0, xmm0                ; 整数部分
    mov r8d, 0                      ; 是否已有数字
af_iloop:
    movzx eax, byte ptr [rsi]
    cmp al, '0'
    jb  af_frac
    cmp al, '9'
    ja  af_frac
    sub al, '0'
    mulsd xmm0, c_10
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    mov r8d, 1
    inc rsi
    jmp af_iloop
af_frac:
    cmp byte ptr [rsi], '.'
    jne  af_exp
    inc rsi
    movsd xmm2, c_1                 ; 小数位权
af_floop:
    movzx eax, byte ptr [rsi]
    cmp al, '0'
    jb  af_exp
    cmp al, '9'
    ja  af_exp
    sub al, '0'
    divsd xmm2, c_10
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm2
    addsd xmm0, xmm1
    mov r8d, 1
    inc rsi
    jmp af_floop
af_exp:
    xor r9d, r9d                    ; 指数值
    xor r10d, r10d                  ; 指数符号
    mov al, byte ptr [rsi]
    cmp al, 'e'
    je  af_e1
    cmp al, 'E'
    jne  af_sign
af_e1:
    inc rsi
    mov al, byte ptr [rsi]
    cmp al, '-'
    jne  af_e2
    mov r10d, 1
    inc rsi
    jmp af_edig
af_e2:
    cmp al, '+'
    jne  af_edig
    inc rsi
af_edig:
    movzx eax, byte ptr [rsi]
    cmp al, '0'
    jb  af_sign
    cmp al, '9'
    ja  af_sign
    sub al, '0'
    imul r9d, r9d, 10
    movzx eax, al
    add r9d, eax
    inc rsi
    jmp af_edig
af_sign:
    test r11d, r11d
    jz  af_pos
    xorpd xmm3, xmm3
    subsd xmm3, xmm0
    movsd xmm0, xmm3
af_pos:
    test r9d, r9d
    jz  af_store
    ; xmm0 *= 10^±e
    movsd xmm4, c_1
    mov ecx, r9d
af_pow:
    test ecx, ecx
    jz  af_powdone
    mulsd xmm4, c_10
    dec ecx
    jmp af_pow
af_powdone:
    test r10d, r10d
    jz  af_mul
    divsd xmm0, xmm4
    jmp af_store
af_mul:
    mulsd xmm0, xmm4
af_store:
    test rdx, rdx
    jz  af_done
    mov qword ptr [rdx], rsi        ; 结束位置
af_done:
    XLEAVE 30h
xu_atof_core ENDP

; double xu_atof_utf8(const char* text)  rcx -> xmm0
PUBLIC xu_atof_utf8
xu_atof_utf8 PROC
    xor edx, edx
    jmp xu_atof_core
xu_atof_utf8 ENDP

; double xu_atof_w(const wchar_t* text)  rcx -> xmm0
PUBLIC xu_atof_w
xu_atof_w PROC
    sub rsp, 88h
    mov rdx, rcx
    lea rcx, [rsp+20h]              ; 转成 ASCII 数字串
    mov r8d, 64
    call xu_wide_to_utf8
    lea rcx, [rsp+20h]
    xor edx, edx
    call xu_atof_core
    add rsp, 88h
    ret
xu_atof_w ENDP

; int xu_atoi_w(const wchar_t* text)  rcx -> eax
PUBLIC xu_atoi_w
xu_atoi_w PROC
    sub rsp, 28h
    call xu_atof_w
    cvttsd2si eax, xmm0
    add rsp, 28h
    ret
xu_atoi_w ENDP

; =============================================================================
; 四、路径、文件、日志
; =============================================================================

; 取 %APPDATA%（失败时返回 "."）
PUBLIC xu_get_appdata
xu_get_appdata PROC
    sub rsp, 28h
    mov r8d, edx                    ; 容量
    mov rdx, rcx                    ; 目标
    lea rcx, sz_appdata             ; 变量名
    call GetEnvironmentVariableW
    add rsp, 28h
    ret
xu_get_appdata ENDP

; 内部：确保 settings.ini 路径已计算并建好目录
xu_ensure_ini PROC
    XENTER 20h
    cmp dword ptr [g_ini_ready], 0
    jne  ei_done
    lea rcx, g_ini_path
    mov edx, 1024
    call xu_get_appdata
    cmp word ptr [g_ini_path], 0
    jne  ei_1
    lea rcx, g_ini_path
    lea rdx, sz_dot
    mov r8d, 1024
    call xu_wcscpy
ei_1:
    lea rcx, g_ini_path
    lea rdx, sz_suffix1
    mov r8d, 1024
    call xu_wcscat
    lea rcx, g_ini_path
    lea rdx, sz_settings
    mov r8d, 1024
    call xu_wcscat
    lea rcx, g_ini_path
    call xu_make_dirs               ; 顺手把目录建出来
    mov dword ptr [g_ini_ready], 1
ei_done:
    XLEAVE 20h
xu_ensure_ini ENDP

; void xu_get_settings_path(wchar_t* out,int cap)
PUBLIC xu_get_settings_path
xu_get_settings_path PROC
    XENTER 20h
    mov rbx, rcx                    ; 输出
    mov esi, edx                    ; 容量
    call xu_ensure_ini
    mov rcx, rbx
    lea rdx, g_ini_path
    mov r8d, esi
    call xu_wcscpy
    XLEAVE 20h
xu_get_settings_path ENDP

; void xu_get_preset_dir(wchar_t* out,int cap)
PUBLIC xu_get_preset_dir
xu_get_preset_dir PROC
    XENTER 20h
    mov rbx, rcx
    mov esi, edx
    mov rcx, rbx
    mov edx, esi
    call xu_get_appdata
    mov rcx, rbx
    lea rdx, sz_suffix1
    mov r8d, esi
    call xu_wcscat
    mov rcx, rbx
    lea rdx, sz_presets
    mov r8d, esi
    call xu_wcscat
    mov rcx, rbx
    call xu_make_dirs
    XLEAVE 20h
xu_get_preset_dir ENDP

; void xu_get_log_path(wchar_t* out,int cap)
PUBLIC xu_get_log_path
xu_get_log_path PROC
    XENTER 20h
    mov rbx, rcx
    mov esi, edx
    mov rcx, rbx
    mov edx, esi
    lea rcx, sz_userprof
    lea rdx, [rbx]
    mov r8d, esi
    call GetEnvironmentVariableW
    add rsp, 0                      ; 对齐无所谓，下面继续
    mov rcx, rbx
    lea rdx, sz_logdir
    mov r8d, esi
    call xu_wcscat
    mov rcx, rbx
    lea rdx, sz_logfile
    mov r8d, esi
    call xu_wcscat
    XLEAVE 20h
xu_get_log_path ENDP

; int xu_file_exists(const wchar_t* path)
PUBLIC xu_file_exists
xu_file_exists PROC
    sub rsp, 28h
    call GetFileAttributesW
    cmp eax, -1                     ; INVALID_FILE_ATTRIBUTES
    sete al
    movzx eax, al
    xor eax, 1                      ; 存在为 1
    add rsp, 28h
    ret
xu_file_exists ENDP

; void xu_make_dirs(const wchar_t* path)  逐级创建目录
PUBLIC xu_make_dirs
xu_make_dirs PROC
    XENTER 40h
    mov rbx, rcx                    ; 原路径
    mov rcx, 8192                   ; 宽字符副本
    call xu_malloc
    test rax, rax
    jz   md_done
    mov rsi, rax                    ; 副本
    mov rcx, rsi
    mov rdx, rbx
    mov r8d, 4096
    call xu_wcscpy
    xor edi, edi                    ; 下标
md_loop:
    movzx eax, word ptr [rsi+rdi*2]
    test eax, eax
    jz   md_final
    cmp eax, '\'
    je   md_sep
    cmp eax, '/'
    je   md_sep
    inc rdi
    jmp md_loop
md_sep:
    test rdi, rdi
    jz   md_next
    mov word ptr [rsi+rdi*2], 0     ; 临时截断
    mov rcx, rsi
    call CreateDirectoryW
    mov word ptr [rsi+rdi*2], '\'   ; 还原
md_next:
    inc rdi
    jmp md_loop
md_final:
    mov rcx, rsi
    call CreateDirectoryW
    mov rcx, rsi
    call xu_free
md_done:
    XLEAVE 40h
xu_make_dirs ENDP

; void* xu_file_read(const wchar_t* path, unsigned long long* outSize)
PUBLIC xu_file_read
xu_file_read PROC
    XENTER 70h
    mov rbx, rcx                    ; 路径
    mov rsi, rdx                    ; 大小输出
    test rsi, rsi
    jz   fr_1
    mov qword ptr [rsi], 0
fr_1:
    mov rcx, rbx                    ; 路径
    mov edx, 80000000h              ; GENERIC_READ
    mov r8d, 1                      ; FILE_SHARE_READ
    xor r9d, r9d                    ; 安全属性
    mov dword ptr [rsp+20h], 3      ; OPEN_EXISTING
    mov dword ptr [rsp+28h], 80h    ; FILE_ATTRIBUTE_NORMAL
    mov qword ptr [rsp+30h], 0      ; 模板
    call CreateFileW
    cmp rax, -1
    je   fr_fail
    mov rdi, rax                    ; 文件句柄
    lea rdx, [rsp+40h]              ; LARGE_INTEGER
    mov rcx, rdi
    call GetFileSizeEx
    mov r12, qword ptr [rsp+40h]    ; 文件大小
    test r12, r12
    jnz  fr_size
    mov r12d, 1                     ; 空文件也给 1 字节
fr_size:
    lea rcx, [r12+8]
    call xu_malloc
    test rax, rax
    jz   fr_close
    mov r13, rax                    ; 缓冲区
    mov rcx, rdi
    mov rdx, r13
    mov r8, r12
    lea r9, [rsp+48h]               ; 已读字节
    mov qword ptr [rsp+20h], 0
    call ReadFile
    mov rcx, rdi
    call CloseHandle
    mov byte ptr [r13+r12], 0       ; 补终止符
    test rsi, rsi
    jz   fr_ret
    mov qword ptr [rsi], r12
fr_ret:
    mov rax, r13
    XLEAVE 70h
fr_close:
    mov rcx, rdi
    call CloseHandle
fr_fail:
    xor eax, eax
    XLEAVE 70h
xu_file_read ENDP

; int xu_file_write_all(const wchar_t* path,const void* buf,size_t size)
PUBLIC xu_file_write_all
xu_file_write_all PROC
    XENTER 50h
    mov rbx, rcx
    mov rsi, rdx
    mov rdi, r8
    mov rcx, rbx
    mov edx, 40000000h              ; GENERIC_WRITE
    xor r8d, r8d                    ; 不共享
    xor r9d, r9d
    mov dword ptr [rsp+20h], 2      ; CREATE_ALWAYS
    mov dword ptr [rsp+28h], 80h
    mov qword ptr [rsp+30h], 0
    call CreateFileW
    cmp rax, -1
    je   fw_fail
    mov r12, rax
    mov rcx, r12
    mov rdx, rsi
    mov r8, rdi
    lea r9, [rsp+38h]
    mov qword ptr [rsp+20h], 0
    call WriteFile
    mov ebx, eax                    ; 写成功标志
    mov rcx, r12
    call CloseHandle
    mov eax, ebx
    XLEAVE 50h
fw_fail:
    xor eax, eax
    XLEAVE 50h
xu_file_write_all ENDP

; int xu_file_append(const wchar_t* path,const void* buf,size_t size)
PUBLIC xu_file_append
xu_file_append PROC
    XENTER 50h
    mov rbx, rcx
    mov rsi, rdx
    mov rdi, r8
    mov rcx, rbx
    mov edx, 40000000h
    xor r8d, r8d
    xor r9d, r9d
    mov dword ptr [rsp+20h], 4      ; OPEN_ALWAYS
    mov dword ptr [rsp+28h], 80h
    mov qword ptr [rsp+30h], 0
    call CreateFileW
    cmp rax, -1
    je   fa_fail
    mov r12, rax
    mov rcx, r12                    ; 移到文件末尾
    xor edx, edx                    ; 距离 0
    lea r8, [rsp+38h]
    mov r9d, 2                      ; FILE_END
    call SetFilePointerEx
    mov rcx, r12
    mov rdx, rsi
    mov r8, rdi
    lea r9, [rsp+40h]
    mov qword ptr [rsp+20h], 0
    call WriteFile
    mov ebx, eax
    mov rcx, r12
    call CloseHandle
    mov eax, ebx
    XLEAVE 50h
fa_fail:
    xor eax, eax
    XLEAVE 50h
xu_file_append ENDP

; unsigned long long xu_now_ms(void)
PUBLIC xu_now_ms
xu_now_ms PROC
    jmp GetTickCount64
xu_now_ms ENDP

; 内部：把两位十进制写进 [rdi]，rdi 前进
xu_put2 PROC
    movzx eax, cx                   ; 0..99
    xor edx, edx
    mov ecx, 10
    div ecx                         ; al=十位, dl=个位
    add al, '0'
    add dl, '0'
    mov byte ptr [rdi], al
    mov byte ptr [rdi+1], dl
    add rdi, 2
    ret
xu_put2 ENDP

; void xu_log_utf8(const char* text)  追加一行带时间戳的日志
PUBLIC xu_log_utf8
xu_log_utf8 PROC
    XENTER 0B0h
    mov rbx, rcx                    ; 文本
    ; 确保日志路径
    cmp dword ptr [g_log_ready], 0
    jne  lg_have
    lea rcx, g_log_path
    mov edx, 1024
    call xu_get_log_path
    mov dword ptr [g_log_ready], 1
    ; 建日志目录
    mov rcx, 8192
    call xu_malloc
    test rax, rax
    jz   lg_have
    mov rsi, rax
    mov rcx, rsi
    lea rdx, g_log_path
    mov r8d, 4096
    call xu_wcscpy
    ; 截到最后一个反斜杠
    mov rdi, rsi
    xor r13d, r13d
    xor r14d, r14d
lg_scan:
    movzx eax, word ptr [rdi+r13*2]
    test eax, eax
    jz  lg_cut
    cmp eax, '\'
    jne lg_sn
    mov r14, r13                    ; 记录分隔位置
lg_sn:
    inc r13
    jmp lg_scan
lg_cut:
    mov word ptr [rdi+r14*2], 0
    mov rcx, rdi
    call xu_make_dirs
    mov rcx, rsi
    call xu_free
lg_have:
    ; 组装一行
    mov rcx, 2048
    call xu_malloc
    test rax, rax
    jz   lg_done
    mov r12, rax                    ; 行缓冲
    mov rdi, r12
    mov byte ptr [rdi], '['
    inc rdi
    lea rcx, [rsp+40h]              ; SYSTEMTIME 16 字节
    call GetLocalTime
    movzx ecx, word ptr [rsp+40h]   ; 年
    ; 年四位
    mov eax, ecx
    xor edx, edx
    mov ecx, 1000
    div ecx
    add al, '0'
    mov byte ptr [rdi], al
    mov eax, edx
    xor edx, edx
    mov ecx, 100
    div ecx
    add al, '0'
    mov byte ptr [rdi+1], al
    mov eax, edx
    xor edx, edx
    mov ecx, 10
    div ecx
    add al, '0'
    add dl, '0'
    mov byte ptr [rdi+2], al
    mov byte ptr [rdi+3], dl
    add rdi, 4
    mov byte ptr [rdi], '-'
    inc rdi
    movzx ecx, word ptr [rsp+42h]   ; 月
    call xu_put2
    mov byte ptr [rdi], '-'
    inc rdi
    movzx ecx, word ptr [rsp+46h]   ; 日
    call xu_put2
    mov byte ptr [rdi], ' '
    inc rdi
    movzx ecx, word ptr [rsp+48h]   ; 时
    call xu_put2
    mov byte ptr [rdi], ':'
    inc rdi
    movzx ecx, word ptr [rsp+4Ah]   ; 分
    call xu_put2
    mov byte ptr [rdi], ':'
    inc rdi
    movzx ecx, word ptr [rsp+4Ch]   ; 秒
    call xu_put2
    mov byte ptr [rdi], ']'
    mov byte ptr [rdi+1], ' '
    add rdi, 2
    ; 追加正文
    mov rcx, rdi
    mov rdx, rbx
    mov r8d, 1900
    call xu_strcpy
    ; 长度后再补 CRLF
    mov rcx, r12
    call xu_strlen
    lea rdi, [r12+rax]
    mov byte ptr [rdi], 13
    mov byte ptr [rdi+1], 10
    mov byte ptr [rdi+2], 0
    mov rcx, r12
    call xu_strlen
    mov r8, rax
    lea rcx, g_log_path
    mov rdx, r12
    call xu_file_append
    mov rcx, r12
    call xu_free
lg_done:
    XLEAVE 0B0h
xu_log_utf8 ENDP

; void xu_log_path(const char* label,const wchar_t* path)
PUBLIC xu_log_path
xu_log_path PROC
    XENTER 40h
    mov rbx, rcx
    mov rsi, rdx
    mov rcx, rbx
    call xu_log_utf8                ; 先写标签
    mov rcx, 8192
    call xu_malloc
    test rax, rax
    jz  lp_done
    mov rdi, rax
    mov rcx, rdi
    mov rdx, rsi
    mov r8d, 4096
    call xu_wide_to_utf8
    mov rcx, rdi
    call xu_log_utf8
    mov rcx, rdi
    call xu_free
lp_done:
    XLEAVE 40h
xu_log_path ENDP

; =============================================================================
; 五、路径拆分
; =============================================================================

; void xu_path_dirname(wchar_t* out,const wchar_t* path,int cap)
PUBLIC xu_path_dirname
xu_path_dirname PROC
    XENTER 20h
    mov rdi, rdx                    ; 输入路径
    mov rbx, rcx                    ; 输出
    mov esi, r8d                    ; 容量
    mov rcx, rbx                    ; 先复制整串
    mov rdx, rdi
    mov r8d, esi
    call xu_wcscpy
    mov rcx, rbx
    call xu_last_sep                ; 找最后一个分隔符
    test rax, rax
    jz  dn_empty
    cmp rax, rbx                    ; 分隔符在开头（根目录）
    jne dn_cut
    mov word ptr [rax+2], 0         ; 保留 "C:" 之类
    jmp dn_done
dn_cut:
    mov word ptr [rax], 0           ; 截断到分隔符
    jmp dn_done
dn_empty:
    mov word ptr [rbx], 0           ; 无目录
dn_done:
    XLEAVE 20h
xu_path_dirname ENDP

; void xu_path_basename(const wchar_t* path,wchar_t* out,int cap)
PUBLIC xu_path_basename
xu_path_basename PROC
    XENTER 20h
    mov rbx, rdx                    ; 输出
    mov esi, r8d                    ; 容量
    mov rdi, rcx                    ; 输入
    call xu_last_sep                ; 返回最后一个分隔符指针（无则 0）
    test rax, rax
    jz  pb_copy
    add rax, 2                      ; 跳过反斜杠
    jmp pb_do
pb_copy:
    mov rax, rdi
pb_do:
    mov rcx, rbx
    mov rdx, rax
    mov r8d, esi
    call xu_wcscpy
    XLEAVE 20h
xu_path_basename ENDP

; 内部：返回最后一个分隔符指针（无则 0）
xu_last_sep PROC
    xor eax, eax
    mov r8, rcx
ls_loop:
    movzx r9d, word ptr [r8]
    test r9d, r9d
    jz  ls_done
    cmp r9d, '\'
    je  ls_hit
    cmp r9d, '/'
    jne ls_n
ls_hit:
    mov rax, r8
ls_n:
    add r8, 2
    jmp ls_loop
ls_done:
    ret
xu_last_sep ENDP

; void xu_path_stem(const wchar_t* path,wchar_t* out,int cap)
PUBLIC xu_path_stem
xu_path_stem PROC
    XENTER 20h
    mov rbx, rdx                    ; 输出
    mov esi, r8d                    ; 容量
    mov rcx, rcx                    ; 输入
    mov rdx, rbx
    mov r8d, esi
    call xu_path_basename           ; 先取文件名
    ; 去掉最后一个点及其后
    mov rcx, rbx
    mov edx, '.'
    call xu_wcsrchr
    test rax, rax
    jz  ps_done
    mov word ptr [rax], 0
ps_done:
    XLEAVE 20h
xu_path_stem ENDP

; =============================================================================
; 六、INI 设置读写
; =============================================================================

; int xu_ini_get_int(const wchar_t* sec,const wchar_t* key,int def)
PUBLIC xu_ini_get_int
xu_ini_get_int PROC
    XENTER 20h
    mov r10d, r8d                   ; 默认值（GetPrivateProfileIntW 直接收 r8d）
    mov rbx, rcx
    mov rsi, rdx
    call xu_ensure_ini
    mov rcx, rbx
    mov rdx, rsi
    mov r8d, r10d
    lea r9, g_ini_path
    call GetPrivateProfileIntW
    XLEAVE 20h
xu_ini_get_int ENDP

; void xu_ini_get_str(sec,key,def,out,cap in r10d)
PUBLIC xu_ini_get_str
xu_ini_get_str PROC
    XENTER 30h
    mov rbx, rcx
    mov rsi, rdx
    mov rdi, r8
    mov r12, r9
    mov r13d, r10d                  ; 容量
    call xu_ensure_ini
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rdi
    mov r9, r12
    mov dword ptr [rsp+20h], r13d   ; 容量
    lea rax, g_ini_path
    mov qword ptr [rsp+28h], rax    ; 文件名
    call GetPrivateProfileStringW
    XLEAVE 30h
xu_ini_get_str ENDP

; void xu_ini_set_int(sec,key,value)
PUBLIC xu_ini_set_int
xu_ini_set_int PROC
    XENTER 60h
    mov rbx, rcx
    mov rsi, rdx
    movsxd rdx, r8d                 ; 有符号扩展
    lea rcx, [rsp+40h]              ; ASCII 缓冲
    call xu_u64toa
    lea rcx, [rsp+40h]
    lea rdx, [rsp+50h]              ; 宽字符缓冲
    mov r8d, 16
    call xu_utf8_to_wide
    mov rcx, rbx
    mov rdx, rsi
    lea r8, [rsp+50h]
    mov r9d, 1                      ; 1 = 写入
    call xu_ini_set_str
    XLEAVE 60h
xu_ini_set_int ENDP

; void xu_ini_set_str(sec,key,value)
PUBLIC xu_ini_set_str
xu_ini_set_str PROC
    XENTER 20h
    mov rbx, rcx
    mov rsi, rdx
    mov rdi, r8
    call xu_ensure_ini
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rdi
    lea r9, g_ini_path
    call WritePrivateProfileStringW
    XLEAVE 20h
xu_ini_set_str ENDP

; double xu_ini_get_double(sec,key,def in xmm0)
PUBLIC xu_ini_get_double
xu_ini_get_double PROC
    XENTER 110h
    mov rbx, rcx
    mov rsi, rdx
    movsd qword ptr [rsp+40h], xmm0 ; 默认值
    call xu_ensure_ini
    mov rcx, rbx
    mov rdx, rsi
    lea r8, sz_empty_w              ; 默认空串
    lea r9, [rsp+50h]               ; 输出宽缓冲（128 字节）
    mov dword ptr [rsp+20h], 64
    lea rax, g_ini_path
    mov qword ptr [rsp+28h], rax
    mov word ptr [rsp+50h], 0
    call GetPrivateProfileStringW
    cmp word ptr [rsp+50h], 0
    je  gd_def
    lea rcx, [rsp+50h]
    call xu_atof_w
    XLEAVE 110h
gd_def:
    movsd xmm0, qword ptr [rsp+40h]
    XLEAVE 110h
xu_ini_get_double ENDP

; void xu_ini_set_double(sec,key,value in xmm0)
PUBLIC xu_ini_set_double
xu_ini_set_double PROC
    XENTER 80h
    mov rbx, rcx
    mov rsi, rdx
    lea rcx, [rsp+40h]
    call xu_ftoa
    lea rcx, [rsp+40h]
    lea rdx, [rsp+50h]
    mov r8d, 32
    call xu_utf8_to_wide
    mov rcx, rbx
    mov rdx, rsi
    lea r8, [rsp+50h]
    call xu_ini_set_str
    XLEAVE 80h
xu_ini_set_double ENDP

; =============================================================================
; 七、可变字符串缓冲（JSON 输出用）
; =============================================================================
; 结构：ptr(0) len(8) cap(16)
SB_PTR EQU 0
SB_LEN EQU 8
SB_CAP EQU 16

PUBLIC xu_sb_init
xu_sb_init PROC
    XENTER 20h
    mov rbx, rcx
    mov rcx, 256
    call xu_malloc
    mov qword ptr [rbx+SB_PTR], rax
    mov qword ptr [rbx+SB_LEN], 0
    mov qword ptr [rbx+SB_CAP], 256
    test rax, rax
    jz  sb_done
    mov byte ptr [rax], 0
sb_done:
    XLEAVE 20h
xu_sb_init ENDP

PUBLIC xu_sb_free
xu_sb_free PROC
    XENTER 20h
    mov rcx, qword ptr [rcx+SB_PTR]
    call xu_free
    XLEAVE 20h
xu_sb_free ENDP

; 确保容量至少 need 字节（含结尾 0）
xu_sb_ensure PROC
    XENTER 30h
    mov rbx, rcx                    ; 缓冲
    mov rsi, rdx                    ; 需要
    mov rax, qword ptr [rbx+SB_CAP]
    cmp rax, rsi
    jae se_done
    mov r12, rax
se_grow:
    shl r12, 1
    cmp r12, rsi
    jb  se_grow
    mov rcx, r12
    call xu_malloc
    test rax, rax
    jz  se_done
    mov rdi, rax                    ; 新缓冲
    mov rcx, rdi
    mov rdx, qword ptr [rbx+SB_PTR]
    mov r8, qword ptr [rbx+SB_LEN]
    inc r8
    call xu_memcpy
    mov rcx, qword ptr [rbx+SB_PTR]
    call xu_free
    mov qword ptr [rbx+SB_PTR], rdi
    mov qword ptr [rbx+SB_CAP], r12
se_done:
    XLEAVE 30h
xu_sb_ensure ENDP

; void xu_sb_append(sb, const char* text)
PUBLIC xu_sb_append
xu_sb_append PROC
    XENTER 30h
    mov rbx, rcx
    mov rsi, rdx
    test rsi, rsi
    jz  sa_done
    mov rcx, rsi
    call xu_strlen
    mov r12, rax                    ; 文本长度
    mov rcx, rbx
    lea rdx, [rax+1]
    add rdx, qword ptr [rbx+SB_LEN]
    call xu_sb_ensure
    mov rdi, qword ptr [rbx+SB_PTR]
    add rdi, qword ptr [rbx+SB_LEN]
    mov rcx, rdi
    mov rdx, rsi
    mov r8, r12
    call xu_memcpy
    add qword ptr [rbx+SB_LEN], r12
    mov rdi, qword ptr [rbx+SB_PTR]
    add rdi, qword ptr [rbx+SB_LEN]
    mov byte ptr [rdi], 0
sa_done:
    XLEAVE 30h
xu_sb_append ENDP

; void xu_sb_append_w(sb, const wchar_t* text)  转 UTF-8 再追加
PUBLIC xu_sb_append_w
xu_sb_append_w PROC
    XENTER 40h
    mov rbx, rcx
    mov rsi, rdx
    test rsi, rsi
    jz  saw_done
    mov rcx, rsi
    call xu_wcslen
    lea rcx, [rax*4+16]             ; UTF-8 最多 4 倍
    call xu_malloc
    test rax, rax
    jz  saw_done
    mov rdi, rax
    mov rcx, rdi
    mov rdx, rsi
    mov r8d, 8000
    call xu_wide_to_utf8
    mov rcx, rbx
    mov rdx, rdi
    call xu_sb_append
    mov rcx, rdi
    call xu_free
saw_done:
    XLEAVE 40h
xu_sb_append_w ENDP

; void xu_sb_append_escaped_w(sb, const wchar_t* text)  JSON 转义
PUBLIC xu_sb_append_escaped_w
xu_sb_append_escaped_w PROC
    XENTER 60h
    mov rbx, rcx                    ; sb
    mov rsi, rdx                    ; 宽串
    test rsi, rsi
    jz  sae_done
    mov rcx, rsi
    call xu_wcslen
    lea rcx, [rax*4+16]
    call xu_malloc
    test rax, rax
    jz  sae_done
    mov r12, rax                    ; UTF-8 临时
    mov rcx, r12
    mov rdx, rsi
    mov r8d, 8000
    call xu_wide_to_utf8
    mov r13, rax                    ; 字节数
    xor r14, r14                    ; 下标
sae_loop:
    cmp r14, r13
    jae sae_end
    movzx eax, byte ptr [r12+r14]
    cmp al, '"'
    je  sae_esc
    cmp al, '\'
    je  sae_esc
    cmp al, 20h
    jb  sae_ctrl
    ; 普通字节，直接写
    mov rcx, rbx
    lea rdx, [r12+r14]
    mov r8, 1
    call xu_sb_append_n
    inc r14
    jmp sae_loop
sae_esc:
    mov byte ptr [rsp+50h], '\'
    mov byte ptr [rsp+51h], al
    mov byte ptr [rsp+52h], 0
    mov rcx, rbx
    lea rdx, [rsp+50h]
    call xu_sb_append
    inc r14
    jmp sae_loop
sae_ctrl:
    mov byte ptr [rsp+50h], '\'
    mov byte ptr [rsp+51h], 'u'
    mov byte ptr [rsp+52h], '0'
    mov byte ptr [rsp+53h], '0'
    mov ecx, eax
    shr ecx, 4
    and ecx, 0Fh
    lea rdx, [c_hex]
    mov cl, byte ptr [rdx+rcx]
    mov byte ptr [rsp+54h], cl
    mov ecx, eax
    and ecx, 0Fh
    mov cl, byte ptr [rdx+rcx]
    mov byte ptr [rsp+55h], cl
    mov byte ptr [rsp+56h], 0
    mov rcx, rbx
    lea rdx, [rsp+50h]
    call xu_sb_append
    inc r14
    jmp sae_loop
sae_end:
    mov rcx, r12
    call xu_free
sae_done:
    XLEAVE 60h
xu_sb_append_escaped_w ENDP

; void xu_sb_append_n(sb, const char* text, size_t n)  内部：定长追加
PUBLIC xu_sb_append_n
xu_sb_append_n PROC
    XENTER 30h
    mov rbx, rcx
    mov rsi, rdx
    mov r12, r8
    mov rcx, rbx
    lea rdx, [r12+1]
    add rdx, qword ptr [rbx+SB_LEN]
    call xu_sb_ensure
    mov rdi, qword ptr [rbx+SB_PTR]
    add rdi, qword ptr [rbx+SB_LEN]
    mov rcx, rdi
    mov rdx, rsi
    mov r8, r12
    call xu_memcpy
    add qword ptr [rbx+SB_LEN], r12
    mov rdi, qword ptr [rbx+SB_PTR]
    add rdi, qword ptr [rbx+SB_LEN]
    mov byte ptr [rdi], 0
    XLEAVE 30h
xu_sb_append_n ENDP

.data
c_hex db '0123456789abcdef',0

; =============================================================================
; 八、迷你 JSON 解析器
; =============================================================================
; 节点布局
J_TYPE  EQU 0
J_BOOL  EQU 4
J_NUM   EQU 8
J_STR   EQU 16
J_ITEMS EQU 24
J_KEYS  EQU 32
J_COUNT EQU 40
J_CAP   EQU 44
J_SIZE  EQU 48
J_NULL  EQU 0
J_BBOOL EQU 1
J_NUMT  EQU 2
J_STRT  EQU 3
J_ARR   EQU 4
J_OBJ   EQU 5

; 内部：分配节点并置类型（ecx=类型）-> rax
xu_jp_new PROC
    XENTER 20h
    mov ebx, ecx
    mov rcx, J_SIZE
    call xu_calloc
    test rax, rax
    jz  jn_done
    mov dword ptr [rax+J_TYPE], ebx
jn_done:
    XLEAVE 20h
xu_jp_new ENDP

; 内部：跳过空白
xu_jp_skip PROC
    mov rax, qword ptr [g_jp_cur]
js_loop:
    movzx ecx, byte ptr [rax]
    cmp cl, ' '
    je  js_next
    cmp cl, 9
    je  js_next
    cmp cl, 10
    je  js_next
    cmp cl, 13
    je  js_next
    mov qword ptr [g_jp_cur], rax
    ret
js_next:
    inc rax
    jmp js_loop
xu_jp_skip ENDP

; 内部：解析字符串（游标指向开引号）-> rax 宽串
xu_jp_string PROC
    XENTER 70h
    mov rcx, 16384                  ; UTF-8 临时缓冲
    call xu_malloc
    test rax, rax
    jz  jst_fail
    mov rbx, rax                    ; 临时
    mov rsi, qword ptr [g_jp_cur]
    inc rsi                         ; 跳过开引号
    xor r12, r12                    ; 字节数
jst_loop:
    movzx eax, byte ptr [rsi]
    test eax, eax
    jz  jst_end
    cmp al, '"'
    je  jst_close
    cmp al, '\'
    je  jst_esc
    mov byte ptr [rbx+r12], al
    inc r12
    inc rsi
    jmp jst_loop
jst_esc:
    inc rsi
    movzx eax, byte ptr [rsi]
    cmp al, 'u'
    je  jst_uni
    cmp al, 'b'
    jne je_1
    mov eax, 8
    jmp jst_put
je_1:
    cmp al, 'f'
    jne je_2
    mov eax, 12
    jmp jst_put
je_2:
    cmp al, 'n'
    jne je_3
    mov eax, 10
    jmp jst_put
je_3:
    cmp al, 'r'
    jne je_4
    mov eax, 13
    jmp jst_put
je_4:
    cmp al, 't'
    jne jst_put
    mov eax, 9
jst_put:
    mov byte ptr [rbx+r12], al
    inc r12
    inc rsi
    jmp jst_loop
jst_uni:
    inc rsi
    xor r13d, r13d                  ; 码点
    mov ecx, 4
ju_loop:
    movzx eax, byte ptr [rsi]
    shl r13d, 4
    cmp al, '9'
    jbe ju_dig
    or  eax, 20h
    sub eax, 'a'
    add eax, 10
    jmp ju_add
ju_dig:
    sub eax, '0'
ju_add:
    add r13d, eax
    inc rsi
    dec ecx
    jnz ju_loop
    ; 码点编码为 UTF-8
    mov rcx, rbx
    lea rdx, [r12]
    add rcx, rdx
    mov eax, r13d
    cmp eax, 7Fh
    ja  ju_2
    mov byte ptr [rcx], al
    inc r12
    jmp jst_loop
ju_2:
    cmp eax, 7FFh
    ja  ju_3
    mov edx, eax
    shr edx, 6
    or  edx, 0C0h
    mov byte ptr [rcx], dl
    mov edx, eax
    and edx, 3Fh
    or  edx, 80h
    mov byte ptr [rcx+1], dl
    add r12, 2
    jmp jst_loop
ju_3:
    mov edx, eax
    shr edx, 12
    or  edx, 0E0h
    mov byte ptr [rcx], dl
    mov edx, eax
    shr edx, 6
    and edx, 3Fh
    or  edx, 80h
    mov byte ptr [rcx+1], dl
    mov edx, eax
    and edx, 3Fh
    or  edx, 80h
    mov byte ptr [rcx+2], dl
    add r12, 3
    jmp jst_loop
jst_close:
    inc rsi                         ; 跳过闭引号
    mov qword ptr [g_jp_cur], rsi
jst_end:
    mov byte ptr [rbx+r12], 0
    ; 转宽字符
    lea rcx, [r12+2]
    shl rcx, 1
    call xu_malloc
    test rax, rax
    jz  jst_free
    mov r13, rax
    mov rcx, rbx
    mov rdx, r13
    mov r8d, 4096
    call xu_utf8_to_wide
    mov rcx, rbx
    call xu_free
    mov rax, r13
    XLEAVE 70h
jst_free:
    mov rcx, rbx
    call xu_free
jst_fail:
    xor eax, eax
    XLEAVE 70h
xu_jp_string ENDP

; 内部：向容器追加子节点（rcx=父, rdx=键(可0), r8=子）
xu_jp_add PROC
    XENTER 40h
    mov rbx, rcx                    ; 父
    mov rsi, rdx                    ; 键
    mov r12, r8                     ; 子
    mov eax, dword ptr [rbx+J_COUNT]
    cmp eax, dword ptr [rbx+J_CAP]
    jb  ja_room
    ; 扩容
    mov ecx, dword ptr [rbx+J_CAP]
    test ecx, ecx
    jnz ja_cap
    mov ecx, 8
ja_cap:
    shl ecx, 1                      ; 新容量
    mov r13d, ecx
    ; 新 items 数组
    mov ecx, r13d
    shl rcx, 3
    call xu_malloc
    test rax, rax
    jz  ja_fail
    mov r14, rax
    mov rcx, r14
    mov rdx, qword ptr [rbx+J_ITEMS]
    mov r8d, dword ptr [rbx+J_COUNT]
    shl r8, 3
    call xu_memcpy
    mov rcx, qword ptr [rbx+J_ITEMS]
    call xu_free
    mov qword ptr [rbx+J_ITEMS], r14
    ; 新 keys 数组（对象才需要）
    cmp dword ptr [rbx+J_TYPE], J_OBJ
    jne ja_setcap
    mov ecx, r13d
    shl rcx, 3
    call xu_malloc
    test rax, rax
    jz  ja_fail
    mov r15, rax
    mov rcx, r15
    mov rdx, qword ptr [rbx+J_KEYS]
    mov r8d, dword ptr [rbx+J_COUNT]
    shl r8, 3
    call xu_memcpy
    mov rcx, qword ptr [rbx+J_KEYS]
    call xu_free
    mov qword ptr [rbx+J_KEYS], r15
ja_setcap:
    mov dword ptr [rbx+J_CAP], r13d
ja_room:
    mov eax, dword ptr [rbx+J_COUNT]
    mov rcx, qword ptr [rbx+J_ITEMS]
    mov qword ptr [rcx+rax*8], r12
    cmp dword ptr [rbx+J_TYPE], J_OBJ
    jne ja_inc
    mov rcx, qword ptr [rbx+J_KEYS]
    mov qword ptr [rcx+rax*8], rsi
ja_inc:
    inc eax
    mov dword ptr [rbx+J_COUNT], eax
    XLEAVE 40h
ja_fail:
    XLEAVE 40h
xu_jp_add ENDP

; 内部：解析任意值（游标已跳过空白）-> rax
xu_jp_val PROC
    XENTER 30h
    call xu_jp_skip
    mov rsi, qword ptr [g_jp_cur]
    movzx eax, byte ptr [rsi]
    cmp al, '"'
    je  jv_str
    cmp al, '{'
    je  jv_obj
    cmp al, '['
    je  jv_arr
    cmp al, 't'
    je  jv_true
    cmp al, 'f'
    je  jv_false
    cmp al, 'n'
    je  jv_null
    ; 数字
    mov ecx, J_NUMT
    call xu_jp_new
    test rax, rax
    jz  jv_done
    mov rbx, rax
    mov rcx, qword ptr [g_jp_cur]
    lea rdx, [rsp+40h]
    call xu_atof_core
    movsd qword ptr [rbx+J_NUM], xmm0
    mov rax, qword ptr [rsp+40h]
    mov qword ptr [g_jp_cur], rax
    mov rax, rbx
    XLEAVE 30h
jv_str:
    call xu_jp_string
    test rax, rax
    jz  jv_done
    mov rbx, rax
    mov ecx, J_STRT
    call xu_jp_new
    test rax, rax
    jz  jv_done
    mov qword ptr [rax+J_STR], rbx
    XLEAVE 30h
jv_true:
    add rsi, 4
    mov qword ptr [g_jp_cur], rsi
    mov ecx, J_BBOOL
    call xu_jp_new
    test rax, rax
    jz  jv_done
    mov dword ptr [rax+J_BOOL], 1
    XLEAVE 30h
jv_false:
    add rsi, 5
    mov qword ptr [g_jp_cur], rsi
    mov ecx, J_BBOOL
    call xu_jp_new
    test rax, rax
    jz  jv_done
    mov dword ptr [rax+J_BOOL], 0
    XLEAVE 30h
jv_null:
    add rsi, 4
    mov qword ptr [g_jp_cur], rsi
    xor ecx, ecx
    call xu_jp_new
    XLEAVE 30h
jv_arr:
    mov ecx, J_ARR
    call xu_jp_new
    test rax, rax
    jz  jv_done
    mov rbx, rax
    inc rsi
    mov qword ptr [g_jp_cur], rsi
jva_loop:
    call xu_jp_skip
    mov rsi, qword ptr [g_jp_cur]
    movzx eax, byte ptr [rsi]
    cmp al, ']'
    je  jva_close
    call xu_jp_val
    test rax, rax
    jz  jv_done
    mov rcx, rbx
    xor edx, edx
    mov r8, rax
    call xu_jp_add
    call xu_jp_skip
    mov rsi, qword ptr [g_jp_cur]
    movzx eax, byte ptr [rsi]
    cmp al, ','
    jne jva_loop
    inc rsi
    mov qword ptr [g_jp_cur], rsi
    jmp jva_loop
jva_close:
    inc rsi
    mov qword ptr [g_jp_cur], rsi
    mov rax, rbx
    XLEAVE 30h
jv_obj:
    mov ecx, J_OBJ
    call xu_jp_new
    test rax, rax
    jz  jv_done
    mov rbx, rax
    inc rsi
    mov qword ptr [g_jp_cur], rsi
jvo_loop:
    call xu_jp_skip
    mov rsi, qword ptr [g_jp_cur]
    movzx eax, byte ptr [rsi]
    cmp al, '}'
    je  jvo_close
    cmp al, '"'
    jne jvo_close                   ; 非法直接收尾
    call xu_jp_string               ; 键
    test rax, rax
    jz  jv_done
    mov r12, rax
    call xu_jp_skip
    mov rsi, qword ptr [g_jp_cur]
    cmp byte ptr [rsi], ':'
    jne jvo_close
    inc rsi
    mov qword ptr [g_jp_cur], rsi
    call xu_jp_val
    test rax, rax
    jz  jv_done
    mov rcx, rbx
    mov rdx, r12
    mov r8, rax
    call xu_jp_add
    call xu_jp_skip
    mov rsi, qword ptr [g_jp_cur]
    movzx eax, byte ptr [rsi]
    cmp al, ','
    jne jvo_loop
    inc rsi
    mov qword ptr [g_jp_cur], rsi
    jmp jvo_loop
jvo_close:
    mov rsi, qword ptr [g_jp_cur]
    cmp byte ptr [rsi], '}'
    jne jvo_ret
    inc rsi
    mov qword ptr [g_jp_cur], rsi
jvo_ret:
    mov rax, rbx
    XLEAVE 30h
jv_done:
    xor eax, eax
    XLEAVE 30h
xu_jp_val ENDP

; XuJson* xu_json_parse_utf8(const char* text)
PUBLIC xu_json_parse_utf8
xu_json_parse_utf8 PROC
    sub rsp, 28h
    mov qword ptr [g_jp_cur], rcx
    call xu_jp_val
    add rsp, 28h
    ret
xu_json_parse_utf8 ENDP

; XuJson* xu_json_parse_file(const wchar_t* path)
PUBLIC xu_json_parse_file
xu_json_parse_file PROC
    XENTER 30h
    lea rdx, [rsp+40h]
    call xu_file_read
    test rax, rax
    jz  jf_fail
    mov rbx, rax
    mov rcx, rax
    call xu_json_parse_utf8
    mov rsi, rax
    mov rcx, rbx
    call xu_free
    mov rax, rsi
    XLEAVE 30h
jf_fail:
    xor eax, eax
    XLEAVE 30h
xu_json_parse_file ENDP

; void xu_json_free(XuJson* n)
PUBLIC xu_json_free
xu_json_free PROC
    XENTER 40h
    test rcx, rcx
    jz  jfree_done
    mov rbx, rcx
    mov rsi, qword ptr [rbx+J_STR]
    test rsi, rsi
    jz  jfree_items
    mov rcx, rsi
    call xu_free
jfree_items:
    mov rdi, qword ptr [rbx+J_ITEMS]
    test rdi, rdi
    jz  jfree_keys
    xor r12d, r12d
jfree_iloop:
    cmp r12d, dword ptr [rbx+J_COUNT]
    jae jfree_ifree
    mov rcx, qword ptr [rdi+r12*8]
    call xu_json_free
    inc r12d
    jmp jfree_iloop
jfree_ifree:
    mov rcx, rdi
    call xu_free
jfree_keys:
    mov rdi, qword ptr [rbx+J_KEYS]
    test rdi, rdi
    jz  jfree_node
    xor r12d, r12d
jfree_kloop:
    cmp r12d, dword ptr [rbx+J_COUNT]
    jae jfree_kfree
    mov rcx, qword ptr [rdi+r12*8]
    call xu_free
    inc r12d
    jmp jfree_kloop
jfree_kfree:
    mov rcx, rdi
    call xu_free
jfree_node:
    mov rcx, rbx
    call xu_free
jfree_done:
    XLEAVE 40h
xu_json_free ENDP

; XuJson* xu_json_get(const XuJson* obj,const wchar_t* key)
PUBLIC xu_json_get
xu_json_get PROC
    XENTER 30h
    mov rbx, rcx
    mov rsi, rdx
    test rbx, rbx
    jz  jg_none
    cmp dword ptr [rbx+J_TYPE], J_OBJ
    jne jg_none
    xor r12d, r12d
jg_loop:
    cmp r12d, dword ptr [rbx+J_COUNT]
    jae jg_none
    mov rax, qword ptr [rbx+J_KEYS]
    mov rcx, qword ptr [rax+r12*8]
    mov rdx, rsi
    call xu_wcscmp
    test eax, eax
    jz  jg_hit
    inc r12d
    jmp jg_loop
jg_hit:
    mov rax, qword ptr [rbx+J_ITEMS]
    mov rax, qword ptr [rax+r12*8]
    XLEAVE 30h
jg_none:
    xor eax, eax
    XLEAVE 30h
xu_json_get ENDP

; XuJson* xu_json_arr_at(const XuJson* arr,int idx)
PUBLIC xu_json_arr_at
xu_json_arr_at PROC
    test rcx, rcx
    jz  ja_none
    cmp dword ptr [rcx+J_TYPE], J_ARR
    jne ja_none
    cmp edx, dword ptr [rcx+J_COUNT]
    jae ja_none
    mov rax, qword ptr [rcx+J_ITEMS]
    movsxd rdx, edx
    mov rax, qword ptr [rax+rdx*8]
    ret
ja_none:
    xor eax, eax
    ret
xu_json_arr_at ENDP

; double xu_json_get_num(const XuJson* o,const wchar_t* key,double def in xmm0)
PUBLIC xu_json_get_num
xu_json_get_num PROC
    XENTER 30h
    movsd qword ptr [rsp+40h], xmm0
    call xu_json_get
    test rax, rax
    jz  gn_def
    cmp dword ptr [rax+J_TYPE], J_NUMT
    jne gn_def
    movsd xmm0, qword ptr [rax+J_NUM]
    XLEAVE 30h
gn_def:
    movsd xmm0, qword ptr [rsp+40h]
    XLEAVE 30h
xu_json_get_num ENDP

; int xu_json_get_bool(const XuJson* o,const wchar_t* key,int def)
PUBLIC xu_json_get_bool
xu_json_get_bool PROC
    XENTER 30h
    mov r12d, r8d
    call xu_json_get
    test rax, rax
    jz  gb_def
    cmp dword ptr [rax+J_TYPE], J_BBOOL
    jne gb_def
    mov eax, dword ptr [rax+J_BOOL]
    XLEAVE 30h
gb_def:
    mov eax, r12d
    XLEAVE 30h
xu_json_get_bool ENDP

; const wchar_t* xu_json_get_str(const XuJson* o,const wchar_t* key)
PUBLIC xu_json_get_str
xu_json_get_str PROC
    XENTER 30h
    call xu_json_get
    test rax, rax
    jz  gs_none
    cmp dword ptr [rax+J_TYPE], J_STRT
    jne gs_none
    mov rax, qword ptr [rax+J_STR]
    XLEAVE 30h
gs_none:
    xor eax, eax
    XLEAVE 30h
xu_json_get_str ENDP

; double xu_json_num_at(const XuJson* arr,int idx,double def in xmm0)
PUBLIC xu_json_num_at
xu_json_num_at PROC
    XENTER 30h
    movsd qword ptr [rsp+40h], xmm0
    call xu_json_arr_at
    test rax, rax
    jz  gna_def
    cmp dword ptr [rax+J_TYPE], J_NUMT
    jne gna_def
    movsd xmm0, qword ptr [rax+J_NUM]
    XLEAVE 30h
gna_def:
    movsd xmm0, qword ptr [rsp+40h]
    XLEAVE 30h
xu_json_num_at ENDP

; int xu_json_is_obj/is_arr/is_num
PUBLIC xu_json_is_obj
xu_json_is_obj PROC
    test rcx, rcx
    jz  jo_no
    xor eax, eax
    cmp dword ptr [rcx+J_TYPE], J_OBJ
    sete al
    ret
jo_no:
    xor eax, eax
    ret
xu_json_is_obj ENDP

PUBLIC xu_json_is_arr
xu_json_is_arr PROC
    test rcx, rcx
    jz  jr_no
    xor eax, eax
    cmp dword ptr [rcx+J_TYPE], J_ARR
    sete al
    ret
jr_no:
    xor eax, eax
    ret
xu_json_is_arr ENDP

PUBLIC xu_json_arr_count
xu_json_arr_count PROC
    test rcx, rcx
    jz  jc_no
    mov eax, dword ptr [rcx+J_COUNT]
    ret
jc_no:
    xor eax, eax
    ret
xu_json_arr_count ENDP

END



