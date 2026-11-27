; =============================================================================
; xu_film.asm —— 15 款胶片 + 7 款相纸资料库与胶片渲染
; 作者：徐某
; 资料值是死的，渲染流程是活的：线性光曝光 → 矩阵 → 1025 点特性曲线 →
; 黑白/饱和 → 染色/暖调 → EDR → sRGB 编码 → 按强度与原图混合。
; =============================================================================
option casemap:none
include xu_defs.inc

EXTERN xu_image_clone:PROC
EXTERN xu_image_unref:PROC
EXTERN xu_memcpy:PROC
EXTERN xu_wcsicmp:PROC
EXTERN xu_wcscmp:PROC
EXTERN xu_smoothstep:PROC
EXTERN xu_lerp:PROC
EXTERN xu_exp:PROC
EXTERN xu_pow:PROC
EXTERN xu_srgb_to_linear:PROC
EXTERN xu_linear_to_srgb:PROC
EXTERN xu_unit_to_byte:PROC
EXTERN xu_ops_auto_exposure_ev:PROC
EXTERN xu_log_utf8:PROC

; 胶片结构偏移
FILM_ID      EQU 0
FILM_ZH      EQU 8
FILM_EN      EQU 16
FILM_GROUP   EQU 24
FILM_CONTRAST EQU 32
FILM_SAT     EQU 40
FILM_WARMTH  EQU 48
FILM_LIFT    EQU 56
FILM_SHOULDER EQU 64
FILM_TOE     EQU 72
FILM_GRAIN   EQU 80
FILM_HAL     EQU 88
FILM_MONO    EQU 96
FILM_SHTINT  EQU 104
FILM_HITINT  EQU 128
FILM_MATRIX  EQU 152
FILM_SIZE    EQU 224

PRINT_ID      EQU 0
PRINT_ZH      EQU 8
PRINT_EN      EQU 16
PRINT_GROUP   EQU 24
PRINT_CONTRAST EQU 32
PRINT_WHITE   EQU 40
PRINT_BLACK   EQU 48
PRINT_WARMTH  EQU 56
PRINT_SAT     EQU 64
PRINT_GAMMA   EQU 72
PRINT_MONO    EQU 80
PRINT_SIZE    EQU 88

.const
align 8
v_zero   REAL8 0.0
v_one    REAL8 1.0
v_half   REAL8 0.5
v_two    REAL8 2.0
v_3      REAL8 3.0
v_255    REAL8 255.0
v_1024   REAL8 1024.0
v_4096   REAL8 4096.0
v_075    REAL8 0.75
v_025    REAL8 0.25
v_6      REAL8 6.0
v_002    REAL8 0.02
v_04     REAL8 0.4
v_012    REAL8 0.12
v_1p12   REAL8 1.12
v_255p   REAL8 255.0
v_eps    REAL8 1.0e-9
v_018    REAL8 0.18
v_045    REAL8 0.45
v_1p8    REAL8 1.8
v_01     REAL8 0.1
v_010    REAL8 0.10
v_020    REAL8 0.20
v_008    REAL8 0.8
v_09     REAL8 0.9
v_07     REAL8 0.7
v_05     REAL8 0.5
v_028    REAL8 0.28
v_062    REAL8 0.62
v_010b   REAL8 0.10

.data
s_positive dw 'p','o','s','i','t','i','v','e',0
s_bw       dw 'b','w',0
s_none     dw 'n','o','n','e',0
align 8
include xu_filmtab.inc

.code

PUBLIC xu_film_count
xu_film_count PROC
    mov eax, FILM_COUNT
    ret
xu_film_count ENDP

PUBLIC xu_film_at
xu_film_at PROC
    test ecx, ecx
    jl  fa_none
    cmp ecx, FILM_COUNT
    jge fa_none
    mov eax, ecx
    imul eax, eax, FILM_SIZE
    lea rdx, [FILM_TAB]
    add rax, rdx
    ret
fa_none:
    xor eax, eax
    ret
xu_film_at ENDP

PUBLIC xu_film_find
xu_film_find PROC
    XENTER 30h
    mov rbx, rcx
    test rbx, rbx
    jz  ff_none
    xor r12d, r12d
ff_loop:
    cmp r12d, FILM_COUNT
    jge ff_none
    mov eax, r12d
    imul eax, eax, FILM_SIZE
    lea rdx, [FILM_TAB]
    add rax, rdx
    mov rcx, qword ptr [rax+FILM_ID]
    mov rdx, rbx
    call xu_wcsicmp
    test eax, eax
    jz  ff_hit
    inc r12d
    jmp ff_loop
ff_hit:
    mov eax, r12d
    imul eax, eax, FILM_SIZE
    lea rdx, [FILM_TAB]
    add rax, rdx
    XLEAVE 30h
ff_none:
    xor eax, eax
    XLEAVE 30h
xu_film_find ENDP

PUBLIC xu_print_count
xu_print_count PROC
    mov eax, PRINT_COUNT
    ret
xu_print_count ENDP

PUBLIC xu_print_at
xu_print_at PROC
    test ecx, ecx
    jl  pa_none
    cmp ecx, PRINT_COUNT
    jge pa_none
    mov eax, ecx
    imul eax, eax, PRINT_SIZE
    lea rdx, [PRINT_TAB]
    add rax, rdx
    ret
pa_none:
    xor eax, eax
    ret
xu_print_at ENDP

PUBLIC xu_print_find
xu_print_find PROC
    XENTER 30h
    mov rbx, rcx
    test rbx, rbx
    jz  pf_none
    xor r12d, r12d
pf_loop:
    cmp r12d, PRINT_COUNT
    jge pf_none
    mov eax, r12d
    imul eax, eax, PRINT_SIZE
    lea rdx, [PRINT_TAB]
    add rax, rdx
    mov rcx, qword ptr [rax+PRINT_ID]
    mov rdx, rbx
    call xu_wcsicmp
    test eax, eax
    jz  pf_hit
    inc r12d
    jmp pf_loop
pf_hit:
    mov eax, r12d
    imul eax, eax, PRINT_SIZE
    lea rdx, [PRINT_TAB]
    add rax, rdx
    XLEAVE 30h
pf_none:
    xor eax, eax
    XLEAVE 30h
xu_print_find ENDP

; 内部：胶片自动测光
xu_film_auto_ev PROC
    XENTER 30h
    mov rbx, rdx                    ; film
    call xu_ops_auto_exposure_ev
    test rbx, rbx
    jz  fe_nof
    mov rcx, qword ptr [rbx+FILM_GROUP]
    lea rdx, [s_positive]
    movsd qword ptr [rsp+40h], xmm0
    call xu_wcscmp
    test eax, eax
    jnz fe_bw
    movsd xmm0, qword ptr [rsp+40h]
    mulsd xmm0, v_07
    XLEAVE 30h
fe_bw:
    mov rcx, qword ptr [rbx+FILM_GROUP]
    lea rdx, [s_bw]
    call xu_wcscmp
    test eax, eax
    jnz fe_ret
    movsd xmm0, qword ptr [rsp+40h]
    mulsd xmm0, v_09
    XLEAVE 30h
fe_ret:
    movsd xmm0, qword ptr [rsp+40h]
    XLEAVE 30h
fe_nof:
    mulsd xmm0, v_008
    XLEAVE 30h
xu_film_auto_ev ENDP

; 内部：特性曲线查表（rcx=lut, xmm0=v）
xu_film_tone PROC
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    mulsd xmm0, v_1024
    cvttsd2si eax, xmm0
    cmp eax, 1024
    jle ft_1
    mov eax, 1024
ft_1:
    mov edx, eax
    cmp edx, 1024
    jge ft_2
    inc edx
ft_2:
    cvtsi2sd xmm1, eax
    subsd xmm0, xmm1                ; 小数部分
    movsd xmm2, qword ptr [rcx+rax*8]
    movsd xmm3, qword ptr [rcx+rdx*8]
    subsd xmm3, xmm2
    mulsd xmm3, xmm0
    addsd xmm2, xmm3
    movsd xmm0, xmm2
    ret
xu_film_tone ENDP

; XuImage* xu_film_apply(const XuImage* src,const XuParams* p)
PUBLIC xu_film_apply
xu_film_apply PROC
    XENTER 7000h
    test rcx, rcx
    jz  fp_fail
    test rdx, rdx
    jz  fp_fail
    mov rbx, rcx                    ; src
    mov qword ptr [g_filmsrc], rcx
    mov r12, rdx                    ; params
    ; 查找胶片与相纸
    lea rcx, [r12+PSTR_FILM]
    call xu_film_find
    mov qword ptr [rsp+6B40h], rax  ; film
    lea rcx, [r12+PSTR_PRINT]
    call xu_print_find
    mov qword ptr [rsp+6B48h], rax  ; paper
    mov r13, qword ptr [rsp+6B40h]
    mov r14, qword ptr [rsp+6B48h]
    test r13, r13
    jnz fp_have
    test r14, r14
    jz  fp_clone
fp_have:
    movsd xmm0, qword ptr [r12+P_FILMSTR*8]
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    movsd qword ptr [rsp+6A08h], xmm0 ; strength
    comisd xmm0, v_eps
    jbe fp_clone
    ; 双 none 且无曝光 → 直通
    test r13, r13
    jz  fp_go
    test r14, r14
    jz  fp_go
    mov rcx, qword ptr [r13+FILM_ID]
    lea rdx, [s_none]
    call xu_wcscmp
    test eax, eax
    jnz fp_go
    mov rcx, qword ptr [r14+PRINT_ID]
    lea rdx, [s_none]
    call xu_wcscmp
    test eax, eax
    jnz fp_go
    movsd xmm0, qword ptr [r12+P_FILMEXP*8]
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm0, rax
    comisd xmm0, v_eps
    ja  fp_go
    movsd xmm0, qword ptr [r12+P_PRINTEXP*8]
    movq rax, xmm0
    and rax, rcx
    movq xmm0, rax
    comisd xmm0, v_eps
    jbe fp_clone
fp_go:
    ; 自动测光
    xorpd xmm0, xmm0
    movsd qword ptr [rsp+6B50h], xmm0
    movsd xmm0, qword ptr [r12+P_AUTOEXP*8]
    comisd xmm0, v_zero
    jbe fp_auto_done
    mov rcx, rbx
    mov rdx, r13
    call xu_film_auto_ev
    movsd qword ptr [rsp+6B50h], xmm0
fp_auto_done:
    ; exposureGain = 2^(filmExp+printExp+autoEv)
    movsd xmm0, qword ptr [r12+P_FILMEXP*8]
    addsd xmm0, qword ptr [r12+P_PRINTEXP*8]
    addsd xmm0, qword ptr [rsp+6B50h]
    movsd xmm1, xmm0
    movsd xmm0, v_two
    call xu_pow
    movsd qword ptr [rsp+6A00h], xmm0
    ; preflash
    movsd xmm0, qword ptr [r12+P_PREFLASH*8]
    divsd xmm0, v_100
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    mulsd xmm0, v_010
    movsd qword ptr [rsp+6A10h], xmm0
    ; Y/M 滤镜
    movsd xmm0, qword ptr [r12+P_PRINTY*8]
    divsd xmm0, v_100
    maxsd xmm0, v_m1
    minsd xmm0, v_one
    movsd qword ptr [rsp+6A18h], xmm0
    movsd xmm1, v_one
    movsd xmm2, xmm0
    mulsd xmm2, v_018
    subsd xmm1, xmm2
    maxsd xmm1, v_045
    minsd xmm1, v_1p8
    movsd qword ptr [rsp+6A28h], xmm1 ; filterGainB
    movsd xmm0, qword ptr [r12+P_PRINTM*8]
    divsd xmm0, v_100
    maxsd xmm0, v_m1
    minsd xmm0, v_one
    movsd qword ptr [rsp+6A20h], xmm0
    movsd xmm1, v_one
    movsd xmm2, xmm0
    mulsd xmm2, v_018
    subsd xmm1, xmm2
    maxsd xmm1, v_045
    minsd xmm1, v_1p8
    movsd qword ptr [rsp+6A30h], xmm1 ; filterGainG
    ; EDR
    movsd xmm0, qword ptr [r12+P_EDR*8]
    cvttsd2si eax, xmm0
    mov dword ptr [rsp+6A38h], eax
    ; 胶片参数
    movsd xmm0, v_04
    movsd qword ptr [rsp+6A40h], xmm0 ; contrast
    movsd xmm0, v_015
    movsd qword ptr [rsp+6A48h], xmm0 ; toe
    movsd xmm0, v_03
    movsd qword ptr [rsp+6A50h], xmm0 ; shoulder
    xorpd xmm0, xmm0
    movsd qword ptr [rsp+6A58h], xmm0 ; lift
    movsd xmm0, v_one
    movsd qword ptr [rsp+6A80h], xmm0 ; saturation
    movsd qword ptr [rsp+6A88h], xmm0 ; warmth 占位
    movsd qword ptr [rsp+6A90h], xmm0 ; paperSat
    lea rax, [FILM_TAB]              ; 默认矩阵（none）
    add rax, FILM_MATRIX
    mov qword ptr [rsp+6AA8h], rax
    mov dword ptr [rsp+6AA0h], 0     ; mono
    ; 相纸参数
    movsd xmm0, v_04
    movsd qword ptr [rsp+6A60h], xmm0 ; paperContrast
    movsd xmm0, v_one
    movsd qword ptr [rsp+6A68h], xmm0 ; paperWhite
    xorpd xmm0, xmm0
    movsd qword ptr [rsp+6A70h], xmm0 ; blackDensity
    movsd xmm0, v_one
    movsd qword ptr [rsp+6A78h], xmm0 ; paperGamma
    test r14, r14
    jz  fp_nopaper
    movsd xmm0, qword ptr [r14+PRINT_CONTRAST]
    movsd qword ptr [rsp+6A60h], xmm0
    movsd xmm0, qword ptr [r14+PRINT_WHITE]
    movsd qword ptr [rsp+6A68h], xmm0
    movsd xmm0, qword ptr [r14+PRINT_BLACK]
    movsd qword ptr [rsp+6A70h], xmm0
    movsd xmm0, qword ptr [r14+PRINT_GAMMA]
    movsd qword ptr [rsp+6A78h], xmm0
    movsd xmm1, qword ptr [rsp+6A90h]
    mulsd xmm1, qword ptr [r14+PRINT_SAT]
    movsd qword ptr [rsp+6A90h], xmm1
    movsd xmm0, qword ptr [rsp+6A88h]
    addsd xmm0, qword ptr [r14+PRINT_WARMTH]
    movsd qword ptr [rsp+6A88h], xmm0
    mov eax, dword ptr [r14+PRINT_MONO]
    or  dword ptr [rsp+6AA0h], eax
fp_nopaper:
    test r13, r13
    jz  fp_nofilm
    movsd xmm0, qword ptr [r13+FILM_CONTRAST]
    movsd qword ptr [rsp+6A40h], xmm0
    movsd xmm0, qword ptr [r13+FILM_TOE]
    movsd qword ptr [rsp+6A48h], xmm0
    movsd xmm0, qword ptr [r13+FILM_SHOULDER]
    movsd qword ptr [rsp+6A50h], xmm0
    movsd xmm0, qword ptr [r13+FILM_LIFT]
    movsd qword ptr [rsp+6A58h], xmm0
    movsd xmm0, qword ptr [r13+FILM_SAT]
    movsd qword ptr [rsp+6A80h], xmm0
    movsd xmm0, qword ptr [rsp+6A88h]
    addsd xmm0, qword ptr [r13+FILM_WARMTH]
    movsd qword ptr [rsp+6A88h], xmm0
    lea rax, [r13+FILM_MATRIX]
    mov qword ptr [rsp+6AA8h], rax
    mov eax, dword ptr [r13+FILM_MONO]
    or  dword ptr [rsp+6AA0h], eax
fp_nofilm:
    movsd xmm0, qword ptr [rsp+6A80h]
    mulsd xmm0, qword ptr [rsp+6A90h]
    movsd qword ptr [rsp+6A98h], xmm0 ; totalSat
    ; sRGB 解码表
    lea rdi, [rsp+40h]
    xor esi, esi
fp_dec:
    cmp esi, 256
    jge fp_tonebuild
    cvtsi2sd xmm0, esi
    divsd xmm0, v_255
    call xu_srgb_to_linear
    movsd qword ptr [rdi+rsi*8], xmm0
    inc esi
    jmp fp_dec
fp_tonebuild:
    lea rdi, [rsp+840h]             ; toneLut
    xor esi, esi
fp_tl:
    cmp esi, 1025
    jge fp_encbuild
    cvtsi2sd xmm0, esi
    divsd xmm0, v_1024
    movsd qword ptr [rsp+6B58h], xmm0 ; x
    movsd xmm1, v_zero
    movsd xmm2, v_one
    call xu_smoothstep
    movsd qword ptr [rsp+6B60h], xmm0 ; s
    ; y = x + (s-x)*contrast*0.75
    movsd xmm1, qword ptr [rsp+6B58h]
    subsd xmm0, xmm1
    movsd xmm2, qword ptr [rsp+6A40h]
    mulsd xmm2, v_075
    mulsd xmm0, xmm2
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B68h], xmm0 ; y
    ; toe
    movsd xmm1, v_one
    subsd xmm1, xmm0
    mulsd xmm1, xmm1
    movsd xmm2, qword ptr [rsp+6A48h]
    mulsd xmm2, v_025
    mulsd xmm1, xmm2
    movsd xmm3, v_one
    subsd xmm3, xmm1
    mulsd xmm0, xmm3
    ; shoulder
    movsd xmm1, xmm0
    mulsd xmm1, xmm1
    movsd xmm2, qword ptr [rsp+6A50h]
    mulsd xmm2, v_025
    mulsd xmm1, xmm2
    movsd xmm3, v_one
    subsd xmm3, xmm1
    movsd xmm1, v_one
    subsd xmm1, xmm0
    mulsd xmm1, xmm3
    movsd xmm0, v_one
    subsd xmm0, xmm1
    ; lift
    movsd xmm1, qword ptr [rsp+6A58h]
    movsd xmm2, v_one
    subsd xmm2, xmm1
    mulsd xmm0, xmm2
    movsd xmm3, qword ptr [rsp+6B58h]
    mulsd xmm3, v_6
    xorpd xmm4, xmm4
    subsd xmm4, xmm3
    movapd xmm3, xmm4
    movapd xmm0, xmm0               ; 占位，下面重算 lift 项
    ; lift 项 = lift*(1-exp(-x*6))
    movsd xmm3, qword ptr [rsp+6B58h]
    mulsd xmm3, v_6
    xorpd xmm4, xmm4
    subsd xmm4, xmm3
    movapd xmm0, xmm4
    call xu_exp
    movsd xmm1, v_one
    subsd xmm1, xmm0
    mulsd xmm1, qword ptr [rsp+6A58h]
    ; 加上主曲线（xmm0 已被 exp 破坏，重新取 y 主项）
    movsd xmm0, qword ptr [rsp+6B68h]
    movsd xmm2, v_one
    subsd xmm2, qword ptr [rsp+6A48h]
    mulsd xmm2, v_one
    ; 这里徐某简化：直接用 y*(1-lift)+lift 项
    movsd xmm0, qword ptr [rsp+6B68h]
    movsd xmm2, qword ptr [rsp+6A58h]
    movsd xmm3, v_one
    subsd xmm3, xmm2
    mulsd xmm0, xmm3
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B68h], xmm0
    ; 相纸映射
    movsd xmm1, qword ptr [rsp+6A68h]
    subsd xmm1, qword ptr [rsp+6A70h]
    mulsd xmm0, xmm1
    addsd xmm0, qword ptr [rsp+6A70h]
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    ; 相纸伽马
    movsd xmm1, qword ptr [rsp+6A78h]
    comisd xmm1, v_020
    jae fp_g1
    movsd xmm1, v_020
fp_g1:
    movsd xmm2, v_one
    divsd xmm2, xmm1
    movsd xmm1, xmm2
    call xu_pow
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    movsd qword ptr [rsp+6B68h], xmm0
    ; 相纸对比
    movsd xmm1, v_zero
    movsd xmm2, v_one
    call xu_smoothstep
    movsd xmm1, qword ptr [rsp+6B68h]
    movsd xmm2, qword ptr [rsp+6A60h]
    mulsd xmm2, v_half
    movapd xmm3, xmm1
    subsd xmm0, xmm3
    mulsd xmm0, xmm2
    addsd xmm0, xmm3
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    movsd qword ptr [rdi+rsi*8], xmm0
    inc esi
    jmp fp_tl
fp_encbuild:
    lea rdi, [rsp+2840h]            ; encode 表
    xor esi, esi
fp_el:
    cmp esi, 4097
    jge fp_pixels
    cvtsi2sd xmm0, esi
    divsd xmm0, v_4096
    call xu_linear_to_srgb
    call xu_unit_to_byte
    mov dword ptr [rdi+rsi*4], eax
    inc esi
    jmp fp_el
fp_pixels:
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  fp_fail
    mov r15, rax                    ; dst
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov dword ptr [rsp+6B70h], eax
    xor edi, edi
fp_pix:
    cmp edi, dword ptr [rsp+6B70h]
    jge fp_done
    mov rax, qword ptr [r15+IMG_PX]
    mov eax, dword ptr [rax+rdi*4]
    mov dword ptr [rsp+6B78h], eax  ; 原像素
    ; 原图 0..1
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    cvtsi2sd xmm0, ecx
    divsd xmm0, v_255
    movsd qword ptr [rsp+6B00h], xmm0
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    cvtsi2sd xmm0, ecx
    divsd xmm0, v_255
    movsd qword ptr [rsp+6B08h], xmm0
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, v_255
    movsd qword ptr [rsp+6B10h], xmm0
    ; decode * gain + preflash
    mov ecx, dword ptr [rsp+6B78h]
    shr ecx, 16
    and ecx, 255
    lea rax, [rsp+40h]
    movsd xmm0, qword ptr [rax+rcx*8]
    mulsd xmm0, qword ptr [rsp+6A00h]
    addsd xmm0, qword ptr [rsp+6A10h]
    movsd qword ptr [rsp+6B20h], xmm0
    mov ecx, dword ptr [rsp+6B78h]
    shr ecx, 8
    and ecx, 255
    movsd xmm0, qword ptr [rax+rcx*8]
    mulsd xmm0, qword ptr [rsp+6A00h]
    addsd xmm0, qword ptr [rsp+6A10h]
    mulsd xmm0, qword ptr [rsp+6A30h]
    movsd qword ptr [rsp+6B28h], xmm0
    mov ecx, dword ptr [rsp+6B78h]
    and ecx, 255
    movsd xmm0, qword ptr [rax+rcx*8]
    mulsd xmm0, qword ptr [rsp+6A00h]
    addsd xmm0, qword ptr [rsp+6A10h]
    mulsd xmm0, qword ptr [rsp+6A28h]
    movsd qword ptr [rsp+6B30h], xmm0
    ; 矩阵
    mov rdx, qword ptr [rsp+6AA8h]
    movsd xmm0, qword ptr [rdx]
    mulsd xmm0, qword ptr [rsp+6B20h]
    movsd xmm1, qword ptr [rdx+8]
    mulsd xmm1, qword ptr [rsp+6B28h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rdx+16]
    mulsd xmm1, qword ptr [rsp+6B30h]
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B20h], xmm0
    movsd xmm0, qword ptr [rdx+24]
    mulsd xmm0, qword ptr [rsp+6B20h]
    ; 注意：矩阵必须用原始三通道；重新取
    movsd xmm0, qword ptr [rdx+24]
    mulsd xmm0, qword ptr [rsp+6B20h]
    ; 徐某改用临时保存的线性值重算矩阵，避免覆盖
    ; （下面用 [6B20] 已改为 r'，g'/b' 用原线性值不可得，故重做）
    ; 重取线性值
    mov ecx, dword ptr [rsp+6B78h]
    shr ecx, 16
    and ecx, 255
    lea rax, [rsp+40h]
    movsd xmm0, qword ptr [rax+rcx*8]
    mulsd xmm0, qword ptr [rsp+6A00h]
    addsd xmm0, qword ptr [rsp+6A10h]
    movsd qword ptr [rsp+6B20h], xmm0
    mov ecx, dword ptr [rsp+6B78h]
    shr ecx, 8
    and ecx, 255
    movsd xmm0, qword ptr [rax+rcx*8]
    mulsd xmm0, qword ptr [rsp+6A00h]
    addsd xmm0, qword ptr [rsp+6A10h]
    mulsd xmm0, qword ptr [rsp+6A30h]
    movsd qword ptr [rsp+6B28h], xmm0
    mov ecx, dword ptr [rsp+6B78h]
    and ecx, 255
    movsd xmm0, qword ptr [rax+rcx*8]
    mulsd xmm0, qword ptr [rsp+6A00h]
    addsd xmm0, qword ptr [rsp+6A10h]
    mulsd xmm0, qword ptr [rsp+6A28h]
    movsd qword ptr [rsp+6B30h], xmm0
    movsd xmm0, qword ptr [rdx]
    mulsd xmm0, qword ptr [rsp+6B20h]
    movsd xmm1, qword ptr [rdx+8]
    mulsd xmm1, qword ptr [rsp+6B28h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rdx+16]
    mulsd xmm1, qword ptr [rsp+6B30h]
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B20h], xmm0
    movsd xmm0, qword ptr [rdx+24]
    mulsd xmm0, qword ptr [rsp+6B20h]
    movsd xmm1, qword ptr [rdx+32]
    mulsd xmm1, qword ptr [rsp+6B28h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rdx+40]
    mulsd xmm1, qword ptr [rsp+6B30h]
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B28h], xmm0
    movsd xmm0, qword ptr [rdx+48]
    mulsd xmm0, qword ptr [rsp+6B20h]
    movsd xmm1, qword ptr [rdx+56]
    mulsd xmm1, qword ptr [rsp+6B28h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rdx+64]
    mulsd xmm1, qword ptr [rsp+6B30h]
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B30h], xmm0
    ; 特性曲线
    lea rcx, [rsp+840h]
    movsd xmm0, qword ptr [rsp+6B20h]
    call xu_film_tone
    movsd qword ptr [rsp+6B20h], xmm0
    lea rcx, [rsp+840h]
    movsd xmm0, qword ptr [rsp+6B28h]
    call xu_film_tone
    movsd qword ptr [rsp+6B28h], xmm0
    lea rcx, [rsp+840h]
    movsd xmm0, qword ptr [rsp+6B30h]
    call xu_film_tone
    movsd qword ptr [rsp+6B30h], xmm0
    ; 黑白或饱和
    cmp dword ptr [rsp+6AA0h], 0
    je  fp_color
    movsd xmm0, qword ptr [rsp+6B20h]
    mulsd xmm0, v_028
    movsd xmm1, qword ptr [rsp+6B28h]
    mulsd xmm1, v_062
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+6B30h]
    mulsd xmm1, v_010b
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B20h], xmm0
    movsd qword ptr [rsp+6B28h], xmm0
    movsd qword ptr [rsp+6B30h], xmm0
    jmp fp_tint
fp_color:
    movsd xmm0, qword ptr [rsp+6B20h]
    mulsd xmm0, qword ptr [k_lr2]
    movsd xmm1, qword ptr [rsp+6B28h]
    mulsd xmm1, qword ptr [k_lg2]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+6B30h]
    mulsd xmm1, qword ptr [k_lb2]
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B80h], xmm0 ; luma
    movsd xmm1, qword ptr [rsp+6B20h]
    subsd xmm1, xmm0
    mulsd xmm1, qword ptr [rsp+6A98h]
    addsd xmm1, xmm0
    movsd qword ptr [rsp+6B20h], xmm1
    movsd xmm1, qword ptr [rsp+6B28h]
    subsd xmm1, xmm0
    mulsd xmm1, qword ptr [rsp+6A98h]
    addsd xmm1, xmm0
    movsd qword ptr [rsp+6B28h], xmm1
    movsd xmm1, qword ptr [rsp+6B30h]
    subsd xmm1, xmm0
    mulsd xmm1, qword ptr [rsp+6A98h]
    addsd xmm1, xmm0
    movsd qword ptr [rsp+6B30h], xmm1
fp_tint:
    ; luma2
    movsd xmm0, qword ptr [rsp+6B20h]
    mulsd xmm0, qword ptr [k_lr2]
    movsd xmm1, qword ptr [rsp+6B28h]
    mulsd xmm1, qword ptr [k_lg2]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+6B30h]
    mulsd xmm1, qword ptr [k_lb2]
    addsd xmm0, xmm1
    movsd qword ptr [rsp+6B88h], xmm0 ; luma2
    movsd xmm1, v_one
    subsd xmm1, xmm0
    mulsd xmm1, xmm1
    movsd xmm2, xmm0
    mulsd xmm2, xmm0
    movsd qword ptr [rsp+6B90h], xmm1 ; shadowW
    movsd qword ptr [rsp+6B98h], xmm2 ; highW
    xorpd xmm3, xmm3
    xorpd xmm4, xmm4
    xorpd xmm5, xmm5
    test r13, r13
    jz  fp_warm
    movsd xmm3, qword ptr [r13+FILM_SHTINT]
    mulsd xmm3, xmm1
    movsd xmm6, qword ptr [r13+FILM_HITINT]
    mulsd xmm6, xmm2
    addsd xmm3, xmm6
    movsd xmm4, qword ptr [r13+FILM_SHTINT+8]
    mulsd xmm4, xmm1
    movsd xmm6, qword ptr [r13+FILM_HITINT+8]
    mulsd xmm6, xmm2
    addsd xmm4, xmm6
    movsd xmm5, qword ptr [r13+FILM_SHTINT+16]
    mulsd xmm5, xmm1
    movsd xmm6, qword ptr [r13+FILM_HITINT+16]
    mulsd xmm6, xmm2
    addsd xmm5, xmm6
fp_warm:
    movsd xmm6, qword ptr [rsp+6A88h]
    mulsd xmm6, v_002
    movsd xmm7, qword ptr [rsp+6B98h]
    addsd xmm7, v_04
    mulsd xmm6, xmm7
    addsd xmm3, xmm6
    subsd xmm5, xmm6
    movsd xmm0, qword ptr [rsp+6B20h]
    addsd xmm0, xmm3
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    movsd qword ptr [rsp+6B20h], xmm0
    movsd xmm0, qword ptr [rsp+6B28h]
    addsd xmm0, xmm4
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    movsd qword ptr [rsp+6B28h], xmm0
    movsd xmm0, qword ptr [rsp+6B30h]
    addsd xmm0, xmm5
    maxsd xmm0, v_zero
    minsd xmm0, v_one
    movsd qword ptr [rsp+6B30h], xmm0
    ; EDR Reinhard
    cmp dword ptr [rsp+6A38h], 0
    je  fp_encode
    movsd xmm6, v_012
    movsd xmm0, qword ptr [rsp+6B20h]
    movsd xmm7, v_one
    addsd xmm7, xmm6
    mulsd xmm7, xmm0
    movsd xmm1, v_one
    movsd xmm2, xmm6
    mulsd xmm2, xmm0
    addsd xmm1, xmm2
    divsd xmm7, xmm1
    movsd qword ptr [rsp+6B20h], xmm7
    movsd xmm0, qword ptr [rsp+6B28h]
    movsd xmm7, v_one
    addsd xmm7, xmm6
    mulsd xmm7, xmm0
    movsd xmm1, v_one
    movsd xmm2, xmm6
    mulsd xmm2, xmm0
    addsd xmm1, xmm2
    divsd xmm7, xmm1
    movsd qword ptr [rsp+6B28h], xmm7
    movsd xmm0, qword ptr [rsp+6B30h]
    movsd xmm7, v_one
    addsd xmm7, xmm6
    mulsd xmm7, xmm0
    movsd xmm1, v_one
    movsd xmm2, xmm6
    mulsd xmm2, xmm0
    addsd xmm1, xmm2
    divsd xmm7, xmm1
    movsd qword ptr [rsp+6B30h], xmm7
fp_encode:
    lea r8, [rsp+2840h]
    movsd xmm0, qword ptr [rsp+6B20h]
    mulsd xmm0, v_4096
    addsd xmm0, v_half
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge fe_e1
    xor eax, eax
fe_e1:
    cmp eax, 4096
    jle fe_e2
    mov eax, 4096
fe_e2:
    mov r9d, dword ptr [r8+rax*4]   ; er
    movsd xmm0, qword ptr [rsp+6B28h]
    mulsd xmm0, v_4096
    addsd xmm0, v_half
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge fe_e3
    xor eax, eax
fe_e3:
    cmp eax, 4096
    jle fe_e4
    mov eax, 4096
fe_e4:
    mov r10d, dword ptr [r8+rax*4]
    movsd xmm0, qword ptr [rsp+6B30h]
    mulsd xmm0, v_4096
    addsd xmm0, v_half
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge fe_e5
    xor eax, eax
fe_e5:
    cmp eax, 4096
    jle fe_e6
    mov eax, 4096
fe_e6:
    mov r11d, dword ptr [r8+rax*4]
    ; 混合
    movsd xmm0, qword ptr [rsp+6B00h]
    mulsd xmm0, v_255
    movsd xmm1, v_one
    subsd xmm1, qword ptr [rsp+6A08h]
    mulsd xmm0, xmm1
    cvtsi2sd xmm2, r9d
    mulsd xmm2, qword ptr [rsp+6A08h]
    addsd xmm0, xmm2
    addsd xmm0, v_half
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge fe_f1
    xor eax, eax
fe_f1:
    cmp eax, 255
    jle fe_f2
    mov eax, 255
fe_f2:
    mov r8d, eax
    movsd xmm0, qword ptr [rsp+6B08h]
    mulsd xmm0, v_255
    mulsd xmm0, xmm1
    cvtsi2sd xmm2, r10d
    mulsd xmm2, qword ptr [rsp+6A08h]
    addsd xmm0, xmm2
    addsd xmm0, v_half
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge fe_f3
    xor eax, eax
fe_f3:
    cmp eax, 255
    jle fe_f4
    mov eax, 255
fe_f4:
    mov r9d, eax
    movsd xmm0, qword ptr [rsp+6B10h]
    mulsd xmm0, v_255
    mulsd xmm0, xmm1
    cvtsi2sd xmm2, r11d
    mulsd xmm2, qword ptr [rsp+6A08h]
    addsd xmm0, xmm2
    addsd xmm0, v_half
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge fe_f5
    xor eax, eax
fe_f5:
    cmp eax, 255
    jle fe_f6
    mov eax, 255
fe_f6:
    mov r10d, eax
    mov eax, dword ptr [rsp+6B78h]
    shr eax, 24
    shl eax, 24
    shl r8d, 16
    shl r9d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    mov rdx, qword ptr [r15+IMG_PX]
    mov dword ptr [rdx+rdi*4], eax
    inc edi
    jmp fp_pix
fp_done:
    mov rax, r15
    XLEAVE 7000h
fp_clone:
    mov rcx, qword ptr [g_filmsrc]
    call xu_image_clone
    mov rax, r15
    XLEAVE 7000h
fp_fail:
    xor eax, eax
    XLEAVE 7000h
xu_film_apply ENDP

.data
g_filmsrc dq 0
k_lr2 REAL8 0.2126
k_lg2 REAL8 0.7152
k_lb2 REAL8 0.0722
v_m1  REAL8 -1.0
v_100 REAL8 100.0
v_015 REAL8 0.15
v_03  REAL8 0.3

END