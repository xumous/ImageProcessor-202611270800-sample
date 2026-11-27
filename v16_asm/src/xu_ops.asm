; =============================================================================
; xu_ops.asm —— 手写像素算子：基础 LUT、模糊族、卷积、风格、氛围
; 作者：徐某
; 每个函数都遵守同一条纪律：绝不原地改输入，永远返回新图。模糊族用行/列
; 前缀和把复杂度压到 O(1)/像素，这是徐某当年把 24MP 预览拖到能跑的手艺。
; =============================================================================
option casemap:none
include xu_defs.inc

EXTERN xu_image_new:PROC
EXTERN xu_image_clone:PROC
EXTERN xu_image_unref:PROC
EXTERN xu_image_get:PROC
EXTERN xu_image_sample:PROC
EXTERN xu_image_avg_color:PROC
EXTERN xu_malloc:PROC
EXTERN xu_free:PROC
EXTERN xu_sqrt:PROC
EXTERN xu_pow:PROC
EXTERN xu_exp:PROC
EXTERN xu_log:PROC
EXTERN xu_sin:PROC
EXTERN xu_cos:PROC
EXTERN xu_floor:PROC
EXTERN xu_round_i:PROC
EXTERN xu_unit_to_byte:PROC
EXTERN xu_srgb_to_linear:PROC
EXTERN xu_linear_to_srgb:PROC
EXTERN xu_smoothstep:PROC
EXTERN xu_lerp:PROC
EXTERN xu_noise_hash:PROC
EXTERN xu_hsv_to_rgb:PROC
EXTERN xu_rgb_to_hsv:PROC
EXTERN xu_clamp_i:PROC
EXTERN xu_imin:PROC
EXTERN xu_imax:PROC
EXTERN xu_kelvin_to_rgb:PROC
EXTERN xu_log_utf8:PROC
EXTERN xu_luma:PROC

.const
align 8
o_zero      REAL8 0.0
o_one       REAL8 1.0
o_two       REAL8 2.0
o_half      REAL8 0.5
o_255       REAL8 255.0
o_inv255    REAL8 0.0039215686274509803
o_045       REAL8 0.45
o_09        REAL8 0.9
o_085       REAL8 0.85
o_015       REAL8 0.15
o_055       REAL8 0.55
o_025       REAL8 0.25
o_006       REAL8 0.6
o_035       REAL8 0.35
o_065       REAL8 0.65
o_042       REAL8 42.0
o_3         REAL8 3.0
o_5         REAL8 5.0
o_10        REAL8 10.0
o_18        REAL8 18.0
o_025c      REAL8 0.25
o_015c      REAL8 0.15
o_07        REAL8 0.7
o_08        REAL8 0.8
o_12        REAL8 1.2
o_15        REAL8 1.5
o_055c      REAL8 0.055
o_016       REAL8 0.16
o_055d      REAL8 0.55
o_0136      REAL8 0.0136
o_002       REAL8 0.002
o_245       REAL8 245.0
o_200       REAL8 200.0
o_070       REAL8 70.0
o_025f      REAL8 0.25
o_030       REAL8 0.30
o_06b       REAL8 0.6
o_045b      REAL8 0.45
o_004       REAL8 0.04
o_08f       REAL8 0.8
o_256       REAL8 256.0
o_1024      REAL8 1024.0
o_16        REAL8 16.0
o_12f       REAL8 12.0
o_9         REAL8 9.0
o_11        REAL8 1.1
o_1_9       REAL8 0.11111111111111111111
o_1_3       REAL8 0.33333333333333333333
o_1_6       REAL8 0.16666666666666666667
o_1_2       REAL8 0.5
o_100       REAL8 100.0
o_60        REAL8 60.0
o_120       REAL8 120.0
o_90        REAL8 90.0
o_30        REAL8 30.0
o_20        REAL8 20.0
o_50        REAL8 50.0
o_40        REAL8 40.0
o_24        REAL8 24.0
o_4         REAL8 4.0
o_1_24      REAL8 0.04166666666666666667
o_2_55      REAL8 2.55
o_55        REAL8 55.0
o_2_255     REAL8 0.00666666666666666667
o_1337      REAL8 1337.0
o_6500      REAL8 6500.0
o_001       REAL8 0.001
o_0001      REAL8 0.0001
o_005       REAL8 0.05
o_1p6       REAL8 1.6
o_360       REAL8 360.0
o_lr        REAL8 0.2126
o_lg        REAL8 0.7152
o_lb        REAL8 0.0722
o_02        REAL8 0.2
o_500       REAL8 500.0
o_01        REAL8 0.1
o_075       REAL8 0.75
o_deg2rad   REAL8 0.017453292519943295
o_09f       REAL8 0.9
o_04        REAL8 0.04
o_000001    REAL8 0.000001
o_110       REAL8 110.25
o_0p01      REAL8 0.01
o_0p95      REAL8 0.95
o_270       REAL8 270.0
o_6         REAL8 6.0
o_128       REAL8 128.0
o_033       REAL8 0.33333333333333333333
o_027       REAL8 0.27
o_200m      REAL8 200.0
o_035m      REAL8 35.0
o_25        REAL8 25.0
o_105       REAL8 1.05
o_094       REAL8 0.94
o_102       REAL8 1.02
o_098       REAL8 0.98
o_104       REAL8 1.04
o_106       REAL8 1.06
o_0039      REAL8 0.00390625
o_1p5       REAL8 1.5

; 宏：把 32 位整数钳制到 0..255
CLAMPB MACRO reg:REQ
    LOCAL cb1, cb2
    cmp reg, 0
    jge cb1
    xor reg, reg
cb1:
    cmp reg, 255
    jle cb2
    mov reg, 255
cb2:
ENDM

.code
; 宏：三通道查表应用（同表），rcx=src, rdx=lut
APPLY_LUT PROC
    XENTER 40h
    mov rbx, rcx
    mov rsi, rdx
    test rbx, rbx
    jz  al_fail
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  al_fail
    mov rdi, rax
    mov r8d, dword ptr [rbx+IMG_W]
    imul r8d, dword ptr [rbx+IMG_H]
    xor r9d, r9d
al_loop:
    cmp r9d, r8d
    jge al_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+r9*4]
    mov r10d, eax
    shr r10d, 24                    ; alpha
    mov r11d, eax
    shr r11d, 16
    and r11d, 255
    mov r11d, dword ptr [rsi+r11*4]
    shl r11d, 16
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    mov ecx, dword ptr [rsi+rcx*4]
    shl ecx, 8
    and eax, 255
    mov eax, dword ptr [rsi+rax*4]
    or  eax, ecx
    or  eax, r11d
    shl r10d, 24
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+r9*4], eax
    inc r9d
    jmp al_loop
al_done:
    mov rax, rdi
    XLEAVE 40h
al_fail:
    xor eax, eax
    XLEAVE 40h
APPLY_LUT ENDP

; XuImage* xu_ops_apply_channel_luts(src, lr, lg, lb)
PUBLIC xu_ops_apply_channel_luts
xu_ops_apply_channel_luts PROC
    XENTER 50h
    mov rbx, rcx
    mov qword ptr [rsp+40h], rdx    ; lr
    mov qword ptr [rsp+48h], r8     ; lg
    mov qword ptr [rsp+50h], r9     ; lb
    test rbx, rbx
    jz  cl_fail
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  cl_fail
    mov rdi, rax
    mov r8d, dword ptr [rbx+IMG_W]
    imul r8d, dword ptr [rbx+IMG_H]
    xor r9d, r9d
cl_loop:
    cmp r9d, r8d
    jge cl_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+r9*4]
    mov r10d, eax
    shr r10d, 24
    mov r11d, eax
    shr r11d, 16
    and r11d, 255
    mov rdx, qword ptr [rsp+40h]
    mov r11d, dword ptr [rdx+r11*4]
    shl r11d, 16
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    mov rdx, qword ptr [rsp+48h]
    mov ecx, dword ptr [rdx+rcx*4]
    shl ecx, 8
    and eax, 255
    mov rdx, qword ptr [rsp+50h]
    mov eax, dword ptr [rdx+rax*4]
    or  eax, ecx
    or  eax, r11d
    shl r10d, 24
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+r9*4], eax
    inc r9d
    jmp cl_loop
cl_done:
    mov rax, rdi
    XLEAVE 50h
cl_fail:
    xor eax, eax
    XLEAVE 50h
xu_ops_apply_channel_luts ENDP

; 内部：把三个 0..1 通道打包成 0x00RRGGBB（xmm0,1,2 -> eax）
PUBLIC xu_pack_rgb
xu_pack_rgb PROC
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    mulsd xmm0, o_255
    addsd xmm0, o_half
    cvttsd2si eax, xmm0
    cmp eax, 255
    jle pk_r1
    mov eax, 255
pk_r1:
    maxsd xmm1, o_zero
    minsd xmm1, o_one
    mulsd xmm1, o_255
    addsd xmm1, o_half
    cvttsd2si ecx, xmm1
    cmp ecx, 255
    jle pk_g1
    mov ecx, 255
pk_g1:
    maxsd xmm2, o_zero
    minsd xmm2, o_one
    mulsd xmm2, o_255
    addsd xmm2, o_half
    cvttsd2si edx, xmm2
    cmp edx, 255
    jle pk_b1
    mov edx, 255
pk_b1:
    shl eax, 16
    shl ecx, 8
    or  eax, ecx
    or  eax, edx
    ret
xu_pack_rgb ENDP

; =============================================================================
; LUT 族
; =============================================================================
PUBLIC xu_ops_exposure
xu_ops_exposure PROC
    XENTER 4A0h
    test rcx, rcx
    jz  ex_fail
    mov rbx, rcx
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, o_zero
    ja  ex_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 4A0h
ex_go:
    movsd qword ptr [rsp+40h], xmm0 ; ev
    movsd xmm0, o_two
    movsd xmm1, qword ptr [rsp+40h]
    call xu_pow                      ; 2^ev
    movsd qword ptr [rsp+48h], xmm0
    lea rsi, [rsp+80h]              ; lut
    xor edi, edi
ex_loop:
    cmp edi, 256
    jge ex_apply
    cvtsi2sd xmm0, edi
    divsd xmm0, o_255
    call xu_srgb_to_linear
    mulsd xmm0, qword ptr [rsp+48h]
    call xu_linear_to_srgb
    call xu_unit_to_byte
    mov dword ptr [rsi+rdi*4], eax
    inc edi
    jmp ex_loop
ex_apply:
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rsi
    mov r9, rsi
    call xu_ops_apply_channel_luts
    XLEAVE 4A0h
ex_fail:
    xor eax, eax
    XLEAVE 4A0h
xu_ops_exposure ENDP

PUBLIC xu_ops_brightness_contrast
xu_ops_brightness_contrast PROC
    XENTER 480h
    test rcx, rcx
    jz  bc_fail
    mov rbx, rcx
    divsd xmm0, o_100               ; b=brightness/100
    movsd qword ptr [rsp+40h], xmm0
    divsd xmm1, o_100
    addsd xmm1, o_one               ; c=1+contrast/100
    movsd qword ptr [rsp+48h], xmm1
    lea rsi, [rsp+80h]
    xor edi, edi
bc_loop:
    cmp edi, 256
    jge bc_apply
    cvtsi2sd xmm0, edi
    divsd xmm0, o_255               ; v
    subsd xmm0, o_half
    mulsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, o_half
    movsd xmm1, qword ptr [rsp+40h]
    mulsd xmm1, o_half
    addsd xmm0, xmm1
    call xu_unit_to_byte
    mov dword ptr [rsi+rdi*4], eax
    inc edi
    jmp bc_loop
bc_apply:
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rsi
    mov r9, rsi
    call xu_ops_apply_channel_luts
    XLEAVE 480h
bc_fail:
    xor eax, eax
    XLEAVE 480h
xu_ops_brightness_contrast ENDP

PUBLIC xu_ops_gamma
xu_ops_gamma PROC
    XENTER 480h
    test rcx, rcx
    jz  gm_fail
    mov rbx, rcx
    movsd xmm1, o_one
    comisd xmm0, xmm1
    jne gm_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 480h
gm_go:
    comisd xmm0, o_001
    jae gm_g2
    movsd xmm0, o_001
gm_g2:
    movsd xmm1, o_one
    divsd xmm1, xmm0                ; 1/gamma
    movsd qword ptr [rsp+40h], xmm1
    lea rsi, [rsp+80h]
    xor edi, edi
gm_loop:
    cmp edi, 256
    jge gm_apply
    cvtsi2sd xmm0, edi
    divsd xmm0, o_255
    movsd xmm1, qword ptr [rsp+40h]
    call xu_pow
    call xu_unit_to_byte
    mov dword ptr [rsi+rdi*4], eax
    inc edi
    jmp gm_loop
gm_apply:
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rsi
    mov r9, rsi
    call xu_ops_apply_channel_luts
    XLEAVE 480h
gm_fail:
    xor eax, eax
    XLEAVE 480h
xu_ops_gamma ENDP

PUBLIC xu_ops_posterize
xu_ops_posterize PROC
    XENTER 480h
    test rcx, rcx
    jz  po_fail
    mov rbx, rcx
    mov r12d, edx
    cmp r12d, 2
    jge po_n1
    mov r12d, 2
po_n1:
    cmp r12d, 32
    jle po_n2
    mov r12d, 32
po_n2:
    lea rsi, [rsp+80h]
    xor edi, edi
po_loop:
    cmp edi, 256
    jge po_apply
    cvtsi2sd xmm0, edi
    divsd xmm0, o_255
    mov eax, r12d
    dec eax
    cvtsi2sd xmm1, eax
    mulsd xmm0, xmm1                ; i/255*(n-1)
    call xu_round_i
    cvtsi2sd xmm0, eax
    mov eax, r12d
    dec eax
    cvtsi2sd xmm1, eax
    divsd xmm0, xmm1                ; level/(n-1)
    mulsd xmm0, o_255
    call xu_round_i
    mov dword ptr [rsi+rdi*4], eax
    inc edi
    jmp po_loop
po_apply:
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rsi
    mov r9, rsi
    call xu_ops_apply_channel_luts
    XLEAVE 480h
po_fail:
    xor eax, eax
    XLEAVE 480h
xu_ops_posterize ENDP

PUBLIC xu_ops_invert
xu_ops_invert PROC
    XENTER 480h
    test rcx, rcx
    jz  iv_fail
    mov rbx, rcx
    lea rsi, [rsp+80h]
    xor edi, edi
iv_loop:
    cmp edi, 256
    jge iv_apply
    mov eax, 255
    sub eax, edi
    mov dword ptr [rsi+rdi*4], eax
    inc edi
    jmp iv_loop
iv_apply:
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rsi
    mov r9, rsi
    call xu_ops_apply_channel_luts
    XLEAVE 480h
iv_fail:
    xor eax, eax
    XLEAVE 480h
xu_ops_invert ENDP

PUBLIC xu_ops_tone_log
xu_ops_tone_log PROC
    XENTER 4A0h
    test rcx, rcx
    jz  tl_fail
    mov rbx, rcx
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+40h], xmm0 ; k
    ; denom=log(256)
    movsd xmm0, o_256
    call xu_log
    movsd qword ptr [rsp+48h], xmm0
    lea rsi, [rsp+80h]
    xor edi, edi
tl_loop:
    cmp edi, 256
    jge tl_apply
    cvtsi2sd xmm0, edi
    addsd xmm0, o_one
    call xu_log
    divsd xmm0, qword ptr [rsp+48h]
    mulsd xmm0, o_255
    divsd xmm0, o_255               ; 归一
    movsd qword ptr [rsp+50h], xmm0 ; logV/255
    cvtsi2sd xmm0, edi
    divsd xmm0, o_255
    movsd xmm1, qword ptr [rsp+50h]
    movsd xmm2, qword ptr [rsp+40h]
    call xu_lerp
    call xu_unit_to_byte
    mov dword ptr [rsi+rdi*4], eax
    inc edi
    jmp tl_loop
tl_apply:
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rsi
    mov r9, rsi
    call xu_ops_apply_channel_luts
    XLEAVE 4A0h
tl_fail:
    xor eax, eax
    XLEAVE 4A0h
xu_ops_tone_log ENDP

PUBLIC xu_ops_contrast_stretch
xu_ops_contrast_stretch PROC
    XENTER 480h
    test rcx, rcx
    jz  csx_fail
    mov rbx, rcx
    cvtsi2sd xmm0, edx
    divsd xmm0, o_100
    maxsd xmm0, o_005
    minsd xmm0, o_045b
    movsd qword ptr [rsp+40h], xmm0 ; knee
    lea rsi, [rsp+80h]
    xor edi, edi
csx_loop:
    cmp edi, 256
    jge csx_apply
    cvtsi2sd xmm0, edi
    divsd xmm0, o_255               ; x
    movsd xmm1, qword ptr [rsp+40h]
    comisd xmm0, xmm1
    jae csx_mid
    mulsd xmm0, o_half
    jmp csx_out
csx_mid:
    movsd xmm2, o_one
    subsd xmm2, xmm1                ; 1-knee
    comisd xmm0, xmm2
    jbe csx_mid2
    movsd xmm3, o_one
    subsd xmm3, xmm0
    mulsd xmm3, o_half
    movsd xmm0, o_one
    subsd xmm0, xmm3
    jmp csx_out
csx_mid2:
    subsd xmm0, o_half
    mulsd xmm0, o_1p6
    addsd xmm0, o_half
csx_out:
    call xu_unit_to_byte
    mov dword ptr [rsi+rdi*4], eax
    inc edi
    jmp csx_loop
csx_apply:
    mov rcx, rbx
    mov rdx, rsi
    mov r8, rsi
    mov r9, rsi
    call xu_ops_apply_channel_luts
    XLEAVE 480h
csx_fail:
    xor eax, eax
    XLEAVE 480h
xu_ops_contrast_stretch ENDP

; =============================================================================
; 逐像素族
; =============================================================================
PUBLIC xu_ops_highlights_shadows
xu_ops_highlights_shadows PROC
    XENTER 60h
    test rcx, rcx
    jz  hs_fail
    mov rbx, rcx
    ; 两个系数
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  hs_do
    movq rax, xmm1
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    jbe hs_clone
hs_do:
    divsd xmm0, o_100
    divsd xmm1, o_100
    movsd qword ptr [rsp+40h], xmm0 ; hi
    movsd qword ptr [rsp+48h], xmm1 ; sh
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  hs_fail
    mov rdi, rax
    mov r8d, dword ptr [rbx+IMG_W]
    imul r8d, dword ptr [rbx+IMG_H]
    xor r9d, r9d
hs_loop:
    cmp r9d, r8d
    jge hs_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+r9*4]
    mov r10d, eax
    shr r10d, 24                    ; alpha
    mov r11d, eax
    shr r11d, 16
    and r11d, 255
    cvtsi2sd xmm0, r11d
    divsd xmm0, o_255               ; r
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    cvtsi2sd xmm1, ecx
    divsd xmm1, o_255               ; g
    mov ecx, eax
    and ecx, 255
    cvtsi2sd xmm2, ecx
    divsd xmm2, o_255               ; b
    movsd qword ptr [rsp+50h], xmm0
    movsd qword ptr [rsp+58h], xmm1
    movsd qword ptr [rsp+60h], xmm2
    call xu_luma_frac               ; xmm0=luma
    movsd xmm4, xmm0
    mulsd xmm4, xmm0                ; luma^2
    mulsd xmm4, o_045
    mulsd xmm4, qword ptr [rsp+40h] ; hi 部分
    movsd xmm5, o_one
    subsd xmm5, xmm0                ; 1-luma
    mulsd xmm5, xmm5
    mulsd xmm5, o_045
    mulsd xmm5, qword ptr [rsp+48h] ; sh 部分
    addsd xmm4, xmm5                ; delta
    movsd xmm0, qword ptr [rsp+50h]
    addsd xmm0, xmm4
    movsd xmm1, qword ptr [rsp+58h]
    addsd xmm1, xmm4
    movsd xmm2, qword ptr [rsp+60h]
    addsd xmm2, xmm4
    call xu_pack_rgb
    shl r10d, 24
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+r9*4], eax
    inc r9d
    jmp hs_loop
hs_done:
    mov rax, rdi
    XLEAVE 60h
hs_clone:
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 60h
hs_fail:
    xor eax, eax
    XLEAVE 60h
xu_ops_highlights_shadows ENDP

; 内部：xmm0,1,2 = r,g,b，返回 xmm0=luma709
xu_luma_frac PROC
    mulsd xmm0, qword ptr [o_lr]
    mulsd xmm1, qword ptr [o_lg]
    mulsd xmm2, qword ptr [o_lb]
    addsd xmm0, xmm1
    addsd xmm0, xmm2
    ret
xu_luma_frac ENDP

PUBLIC xu_ops_white_balance
xu_ops_white_balance PROC
    XENTER 80h
    test rcx, rcx
    jz  wb_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0 ; temp
    movsd qword ptr [rsp+48h], xmm1 ; tint
    movsd qword ptr [rsp+50h], xmm2 ; sR
    movsd qword ptr [rsp+58h], xmm3 ; sG
    movsd qword ptr [rsp+60h], xmm4 ; sB
    ; 基准与目标白点（6500K 只需算一次）
    movsd xmm0, qword ptr [o_6500]
    lea rcx, [rsp+68h]
    lea rdx, [rsp+70h]
    lea r8, [rsp+78h]
    call xu_kelvin_to_rgb
    movsd xmm0, qword ptr [rsp+68h]
    movsd qword ptr [rsp+88h], xmm0 ; br
    movsd xmm0, qword ptr [rsp+70h]
    movsd qword ptr [rsp+90h], xmm0 ; bg
    movsd xmm0, qword ptr [rsp+78h]
    movsd qword ptr [rsp+98h], xmm0 ; bb
    ; 目标白点
    movsd xmm0, qword ptr [rsp+40h]
    lea rcx, [rsp+68h]
    lea rdx, [rsp+70h]
    lea r8, [rsp+78h]
    call xu_kelvin_to_rgb
    ; gainR=br/tr
    movsd xmm0, qword ptr [rsp+88h]
    movsd xmm1, qword ptr [rsp+68h]
    comisd xmm1, o_0001
    ja  wb_r1
    movsd xmm0, o_4
    jmp wb_r2
wb_r1:
    divsd xmm0, xmm1
wb_r2:
    movsd qword ptr [rsp+0A0h], xmm0
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+70h]
    comisd xmm1, o_0001
    ja  wb_g1
    movsd xmm0, o_4
    jmp wb_g2
wb_g1:
    divsd xmm0, xmm1
wb_g2:
    ; / (1+tint/200)
    movsd xmm2, qword ptr [rsp+48h]
    divsd xmm2, o_200
    addsd xmm2, o_one
    divsd xmm0, xmm2
    movsd qword ptr [rsp+0A8h], xmm0
    movsd xmm0, qword ptr [rsp+98h]
    movsd xmm1, qword ptr [rsp+78h]
    comisd xmm1, o_0001
    ja  wb_b1
    movsd xmm0, o_4
    jmp wb_b2
wb_b1:
    divsd xmm0, xmm1
wb_b2:
    movsd qword ptr [rsp+0B0h], xmm0
    ; exp 微调
    movsd xmm0, qword ptr [rsp+50h]
    divsd xmm0, o_100
    call xu_exp
    mulsd xmm0, qword ptr [rsp+0A0h]
    movsd qword ptr [rsp+0A0h], xmm0
    movsd xmm0, qword ptr [rsp+58h]
    divsd xmm0, o_100
    call xu_exp
    mulsd xmm0, qword ptr [rsp+0A8h]
    movsd qword ptr [rsp+0A8h], xmm0
    movsd xmm0, qword ptr [rsp+60h]
    divsd xmm0, o_100
    call xu_exp
    mulsd xmm0, qword ptr [rsp+0B0h]
    movsd qword ptr [rsp+0B0h], xmm0
    ; clamp 0.2..5
    movsd xmm0, qword ptr [rsp+0A0h]
    maxsd xmm0, o_02
    minsd xmm0, o_5
    movsd qword ptr [rsp+0A0h], xmm0
    movsd xmm0, qword ptr [rsp+0A8h]
    maxsd xmm0, o_02
    minsd xmm0, o_5
    movsd qword ptr [rsp+0A8h], xmm0
    movsd xmm0, qword ptr [rsp+0B0h]
    maxsd xmm0, o_02
    minsd xmm0, o_5
    movsd qword ptr [rsp+0B0h], xmm0
    ; 应用
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  wb_fail
    mov rdi, rax
    mov r8d, dword ptr [rbx+IMG_W]
    imul r8d, dword ptr [rbx+IMG_H]
    xor r9d, r9d
wb_loop:
    cmp r9d, r8d
    jge wb_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+r9*4]
    mov r10d, eax
    shr r10d, 24
    mov r11d, eax
    shr r11d, 16
    and r11d, 255
    cvtsi2sd xmm0, r11d
    divsd xmm0, o_255
    mulsd xmm0, qword ptr [rsp+0A0h]
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    cvtsi2sd xmm1, ecx
    divsd xmm1, o_255
    mulsd xmm1, qword ptr [rsp+0A8h]
    and eax, 255
    cvtsi2sd xmm2, eax
    divsd xmm2, o_255
    mulsd xmm2, qword ptr [rsp+0B0h]
    call xu_pack_rgb
    shl r10d, 24
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+r9*4], eax
    inc r9d
    jmp wb_loop
wb_done:
    mov rax, rdi
    XLEAVE 80h
wb_fail:
    xor eax, eax
    XLEAVE 80h
xu_ops_white_balance ENDP

PUBLIC xu_ops_color_adjust
xu_ops_color_adjust PROC
    XENTER 80h
    test rcx, rcx
    jz  ca_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0 ; sat
    movsd qword ptr [rsp+48h], xmm1 ; vib
    movsd qword ptr [rsp+50h], xmm2 ; hue
    ; 是否全零
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  ca_go
    movq rax, xmm1
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  ca_go
    movq rax, xmm2
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  ca_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 80h
ca_go:
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  ca_fail
    mov rdi, rax
    mov r8d, dword ptr [rbx+IMG_W]
    imul r8d, dword ptr [rbx+IMG_H]
    xor r9d, r9d
ca_loop:
    cmp r9d, r8d
    jge ca_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+r9*4]
    mov r10d, eax
    shr r10d, 24
    mov r11d, eax
    shr r11d, 16
    and r11d, 255
    cvtsi2sd xmm0, r11d
    divsd xmm0, o_255
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    cvtsi2sd xmm1, ecx
    divsd xmm1, o_255
    mov ecx, eax
    and ecx, 255
    cvtsi2sd xmm2, ecx
    divsd xmm2, o_255
    movsd qword ptr [rsp+58h], xmm0
    movsd qword ptr [rsp+60h], xmm1
    movsd qword ptr [rsp+68h], xmm2
    mov dword ptr [rsp+70h], r10d   ; 保存 alpha
    ; 色相旋转
    movsd xmm0, qword ptr [rsp+50h]
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    jbe ca_nohue
    movsd xmm0, qword ptr [rsp+58h]
    movsd xmm1, qword ptr [rsp+60h]
    movsd xmm2, qword ptr [rsp+68h]
    lea rcx, [rsp+78h]
    lea rdx, [rsp+80h]
    lea r8, [rsp+88h]
    call xu_rgb_to_hsv
    movsd xmm0, qword ptr [rsp+78h]
    addsd xmm0, qword ptr [rsp+50h]
    addsd xmm0, qword ptr [o_360]
    ; h = fmod(h,360)
    movsd xmm1, o_360
    divsd xmm0, xmm1
    call xu_floor
    mulsd xmm0, o_360
    movsd xmm1, qword ptr [rsp+78h]
    addsd xmm1, qword ptr [rsp+50h]
    addsd xmm1, qword ptr [o_360]
    subsd xmm1, xmm0
    movsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+80h]
    movsd xmm2, qword ptr [rsp+88h]
    lea rcx, [rsp+58h]
    lea rdx, [rsp+60h]
    lea r8, [rsp+68h]
    call xu_hsv_to_rgb
ca_nohue:
    ; 饱和度
    movsd xmm0, qword ptr [rsp+58h]
    movsd xmm1, qword ptr [rsp+60h]
    movsd xmm2, qword ptr [rsp+68h]
    call xu_luma_frac
    movsd qword ptr [rsp+90h], xmm0 ; luma
    movsd xmm3, qword ptr [rsp+40h]
    divsd xmm3, o_100
    addsd xmm3, o_one               ; satFactor
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+58h]
    movsd xmm2, xmm3
    call xu_lerp
    movsd qword ptr [rsp+58h], xmm0
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+60h]
    movsd xmm2, xmm3
    call xu_lerp
    movsd qword ptr [rsp+60h], xmm0
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+68h]
    movsd xmm2, xmm3
    call xu_lerp
    movsd qword ptr [rsp+68h], xmm0
    ; 自然饱和度
    movsd xmm0, qword ptr [rsp+58h]
    movsd xmm1, qword ptr [rsp+60h]
    movsd xmm2, qword ptr [rsp+68h]
    maxsd xmm0, xmm1
    maxsd xmm0, xmm2                ; maxC
    movsd xmm3, qword ptr [rsp+58h]
    minsd xmm3, xmm1
    minsd xmm3, xmm2                ; minC
    movsd xmm4, xmm0
    subsd xmm4, xmm3                ; delta
    xorpd xmm5, xmm5
    comisd xmm0, xmm5
    jbe ca_cur0
    divsd xmm4, xmm0
    jmp ca_cur1
ca_cur0:
    xorpd xmm4, xmm4
ca_cur1:
    movsd xmm0, o_one
    subsd xmm0, xmm4                ; 1-curSat
    movsd xmm1, qword ptr [rsp+48h]
    divsd xmm1, o_100
    mulsd xmm0, xmm1
    mulsd xmm0, o_08f               ; vibFactor*(1-curSat)*0.8
    addsd xmm0, o_one               ; 1+vv
    movsd qword ptr [rsp+98h], xmm0
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+58h]
    movsd xmm2, qword ptr [rsp+98h]
    call xu_lerp
    movsd qword ptr [rsp+58h], xmm0
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+60h]
    movsd xmm2, qword ptr [rsp+98h]
    call xu_lerp
    movsd qword ptr [rsp+60h], xmm0
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+68h]
    movsd xmm2, qword ptr [rsp+98h]
    call xu_lerp
    movsd qword ptr [rsp+68h], xmm0
    ; 打包
    movsd xmm0, qword ptr [rsp+58h]
    movsd xmm1, qword ptr [rsp+60h]
    movsd xmm2, qword ptr [rsp+68h]
    call xu_pack_rgb
    mov r10d, dword ptr [rsp+70h]
    shl r10d, 24
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+r9*4], eax
    inc r9d
    jmp ca_loop
ca_done:
    mov rax, rdi
    XLEAVE 80h
ca_fail:
    xor eax, eax
    XLEAVE 80h
xu_ops_color_adjust ENDP

; =============================================================================
; 灰度与模糊族
; =============================================================================
PUBLIC xu_ops_grayscale
xu_ops_grayscale PROC
    XENTER 60h
    test rcx, rcx
    jz  gy_fail
    mov rbx, rcx
    mov r12d, edx                   ; wr
    mov r13d, r8d                   ; wg
    mov r14d, r9d                   ; wb
    mov eax, r12d
    cdq
    xor eax, edx
    sub eax, edx
    mov r15d, eax
    mov eax, r13d
    cdq
    xor eax, edx
    sub eax, edx
    add r15d, eax
    mov eax, r14d
    cdq
    xor eax, edx
    sub eax, edx
    add r15d, eax
    test r15d, r15d
    jg  gy_sum
    mov r15d, 1
gy_sum:
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  gy_fail
    mov rdi, rax
    mov r8d, dword ptr [rbx+IMG_W]
    imul r8d, dword ptr [rbx+IMG_H]
    xor esi, esi
gy_loop:
    cmp esi, r8d
    jge gy_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]
    mov ebp, eax
    shr ebp, 24                     ; alpha
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    imul ecx, r12d
    mov edx, eax
    shr edx, 8
    and edx, 255
    imul edx, r13d
    add ecx, edx
    and eax, 255
    imul eax, r14d
    add eax, ecx
    cdq
    idiv r15d
    cmp eax, 0
    jge gy_c1
    xor eax, eax
gy_c1:
    cmp eax, 255
    jle gy_c2
    mov eax, 255
gy_c2:
    mov ecx, eax
    shl eax, 16
    mov edx, ecx
    shl edx, 8
    or  eax, edx
    or  eax, ecx
    shl ebp, 24
    or  eax, ebp
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp gy_loop
gy_done:
    mov rax, rdi
    XLEAVE 60h
gy_fail:
    xor eax, eax
    XLEAVE 60h
xu_ops_grayscale ENDP

; 内部：单通道平面盒式模糊（前缀和）
; rcx=plane, rdx=out, r8d=w, r9d=h, r10d=r
xu_blur_plane PROC
    XENTER 70h
    mov rbx, rcx                    ; 平面
    mov qword ptr [rsp+50h], rdx    ; 输出
    mov r12d, r8d                   ; 宽
    mov r13d, r9d                   ; 高
    mov r14d, r10d                  ; 半径
    cmp r12d, 1
    jl  bp_done
    cmp r13d, 1
    jl  bp_done
    test r14d, r14d
    jge bp_r
    xor r14d, r14d
bp_r:
    mov eax, r12d
    cmp r13d, eax
    jle bp_max
    mov eax, r13d
bp_max:
    inc eax
    movsxd rcx, eax
    shl rcx, 3                      ; 前缀数组字节数
    call xu_malloc
    test rax, rax
    jz  bp_done
    mov qword ptr [rsp+40h], rax    ; 前缀
    mov eax, r12d
    imul eax, r13d
    shl rax, 2
    mov rcx, rax
    call xu_malloc
    test rax, rax
    jz  bp_freep
    mov qword ptr [rsp+48h], rax    ; 临时
    ; 横向
    xor r15d, r15d
bp_hy:
    cmp r15d, r13d
    jge bp_vstart
    mov eax, r15d
    imul eax, r12d
    lea rbp, [rbx+rax*4]            ; 源行
    mov rdi, qword ptr [rsp+40h]
    mov qword ptr [rdi], 0
    xor ecx, ecx
    xor eax, eax
bp_hp1:
    cmp ecx, r12d
    jge bp_hp2
    movsxd r8, dword ptr [rbp+rcx*4]
    add rax, r8
    mov qword ptr [rdi+rcx*8+8], rax
    inc ecx
    jmp bp_hp1
bp_hp2:
    xor r11d, r11d
bp_hx:
    cmp r11d, r12d
    jge bp_hyn
    mov eax, r11d
    sub eax, r14d
    jge bp_hl
    xor eax, eax
bp_hl:
    mov r8d, r11d
    add r8d, r14d
    mov r9d, r12d
    dec r9d
    cmp r8d, r9d
    jle bp_hr
    mov r8d, r9d
bp_hr:
    mov r10, qword ptr [rdi+r8*8+8]
    sub r10, qword ptr [rdi+rax*8]
    mov r9d, r8d
    sub r9d, eax
    inc r9d
    mov rax, r10
    xor edx, edx
    div r9
    mov ecx, r15d
    imul ecx, r12d
    add ecx, r11d
    mov rdx, qword ptr [rsp+48h]
    mov dword ptr [rdx+rcx*4], eax
    inc r11d
    jmp bp_hx
bp_hyn:
    inc r15d
    jmp bp_hy
bp_vstart:
    xor r11d, r11d
bp_vx:
    cmp r11d, r12d
    jge bp_vdone
    mov rdi, qword ptr [rsp+40h]
    mov qword ptr [rdi], 0
    xor ecx, ecx
    xor eax, eax
bp_vp1:
    cmp ecx, r13d
    jge bp_vp2
    mov edx, ecx
    imul edx, r12d
    add edx, r11d
    mov rsi, qword ptr [rsp+48h]
    movsxd r8, dword ptr [rsi+rdx*4]
    add rax, r8
    mov qword ptr [rdi+rcx*8+8], rax
    inc ecx
    jmp bp_vp1
bp_vp2:
    xor r15d, r15d
bp_vy:
    cmp r15d, r13d
    jge bp_vxn
    mov eax, r15d
    sub eax, r14d
    jge bp_vt
    xor eax, eax
bp_vt:
    mov r8d, r15d
    add r8d, r14d
    mov r9d, r13d
    dec r9d
    cmp r8d, r9d
    jle bp_vb
    mov r8d, r9d
bp_vb:
    mov r10, qword ptr [rdi+r8*8+8]
    sub r10, qword ptr [rdi+rax*8]
    mov r9d, r8d
    sub r9d, eax
    inc r9d
    mov rax, r10
    xor edx, edx
    div r9
    mov edx, r15d
    imul edx, r12d
    add edx, r11d
    mov rsi, qword ptr [rsp+50h]
    mov dword ptr [rsi+rdx*4], eax
    inc r15d
    jmp bp_vy
bp_vxn:
    inc r11d
    jmp bp_vx
bp_vdone:
    mov rcx, qword ptr [rsp+40h]
    call xu_free
    mov rcx, qword ptr [rsp+48h]
    call xu_free
    XLEAVE 70h
bp_freep:
    mov rcx, qword ptr [rsp+40h]
    call xu_free
bp_done:
    XLEAVE 70h
xu_blur_plane ENDP

; XuImage* xu_ops_box_blur(const XuImage* src,int radius)
PUBLIC xu_ops_box_blur
xu_ops_box_blur PROC
    XENTER 90h
    test rcx, rcx
    jz  bb_fail
    mov rbx, rcx
    mov r14d, edx                   ; 半径
    cmp r14d, 0
    jg  bb_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 90h
bb_go:
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, dword ptr [rbx+IMG_H]
    cmp eax, ecx
    jge bb_m1
    mov eax, ecx
bb_m1:
    shr eax, 1
    test eax, eax
    jg  bb_m2
    mov eax, 1
bb_m2:
    cmp r14d, eax
    jle bb_r
    mov r14d, eax
bb_r:
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  bb_fail
    mov rdi, rax                    ; 结果
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    shl rax, 2
    mov rcx, rax
    call xu_malloc
    test rax, rax
    jz  bb_ret
    mov qword ptr [rsp+40h], rax    ; 平面
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    shl rax, 2
    mov rcx, rax
    call xu_malloc
    test rax, rax
    jz  bb_freep
    mov qword ptr [rsp+48h], rax    ; 模糊结果
    xor r12d, r12d                  ; 通道 0..2
bb_ch:
    cmp r12d, 3
    jge bb_freedone
    ; 提取通道
    mov r13d, dword ptr [rbx+IMG_W]
    imul r13d, dword ptr [rbx+IMG_H]
    xor esi, esi
bb_ex:
    cmp esi, r13d
    jge bb_blur
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]
    cmp r12d, 0
    jne bb_exg
    shr eax, 16
    jmp bb_exst
bb_exg:
    cmp r12d, 1
    jne bb_exb
    shr eax, 8
    jmp bb_exst
bb_exb:
    jmp bb_exst
bb_exst:
    and eax, 255
    mov rdx, qword ptr [rsp+40h]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp bb_ex
bb_blur:
    mov rcx, qword ptr [rsp+40h]
    mov rdx, qword ptr [rsp+48h]
    mov r8d, dword ptr [rbx+IMG_W]
    mov r9d, dword ptr [rbx+IMG_H]
    mov r10d, r14d
    call xu_blur_plane
    ; 写回通道
    xor esi, esi
bb_wb:
    cmp esi, r13d
    jge bb_chnext
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]
    mov ecx, eax
    shr ecx, 24                     ; alpha
    mov edx, eax
    shr edx, 16
    and edx, 255                    ; r
    mov r8d, eax
    shr r8d, 8
    and r8d, 255                    ; g
    and eax, 255                    ; b
    mov r9, qword ptr [rsp+48h]
    mov r9d, dword ptr [r9+rsi*4]   ; 模糊值
    cmp r12d, 0
    jne bb_wg
    mov edx, r9d
    jmp bb_wst
bb_wg:
    cmp r12d, 1
    jne bb_wb2
    mov r8d, r9d
    jmp bb_wst
bb_wb2:
    mov eax, r9d
bb_wst:
    shl edx, 16
    shl r8d, 8
    or  edx, r8d
    or  edx, eax
    shl ecx, 24
    or  edx, ecx
    mov rax, qword ptr [rdi+IMG_PX]
    mov dword ptr [rax+rsi*4], edx
    inc esi
    jmp bb_wb
bb_chnext:
    inc r12d
    jmp bb_ch
bb_freedone:
    mov rcx, qword ptr [rsp+40h]
    call xu_free
    mov rcx, qword ptr [rsp+48h]
    call xu_free
bb_ret:
    mov rax, rdi
    XLEAVE 90h
bb_freep:
    mov rcx, qword ptr [rsp+40h]
    call xu_free
    mov rax, rdi
    XLEAVE 90h
bb_fail:
    xor eax, eax
    XLEAVE 90h
xu_ops_box_blur ENDP

PUBLIC xu_ops_mean_filter
xu_ops_mean_filter PROC
    test rcx, rcx
    jz  mf_zero
    test edx, edx
    jg  xu_ops_box_blur
    jmp xu_image_clone
mf_zero:
    xor eax, eax
    ret
xu_ops_mean_filter ENDP

PUBLIC xu_ops_gaussian_blur
xu_ops_gaussian_blur PROC
    XENTER 60h
    test rcx, rcx
    jz  gb_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0
    comisd xmm0, o_01
    ja  gb_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 60h
gb_go:
    movsd xmm0, qword ptr [rsp+40h]
    mulsd xmm0, o_075
    call xu_round_i
    cmp eax, 1
    jge gb_r1
    mov eax, 1
gb_r1:
    mov r12d, eax                   ; r1
    movsd xmm0, qword ptr [rsp+40h]
    mulsd xmm0, o_06b
    call xu_round_i
    cmp eax, 1
    jge gb_r2
    mov eax, 1
gb_r2:
    mov r13d, eax                   ; r2
    mov rcx, rbx
    mov edx, r12d
    call xu_ops_box_blur
    test rax, rax
    jz  gb_fail
    mov r14, rax
    mov rcx, r14
    mov edx, r13d
    call xu_ops_box_blur
    mov r15, rax
    mov rcx, r14
    call xu_image_unref
    test r15, r15
    jz  gb_fail
    mov rcx, r15
    mov edx, r12d
    call xu_ops_box_blur
    mov r14, rax
    mov rcx, r15
    call xu_image_unref
    mov rax, r14
    XLEAVE 60h
gb_fail:
    xor eax, eax
    XLEAVE 60h
xu_ops_gaussian_blur ENDP

PUBLIC xu_ops_motion_blur
xu_ops_motion_blur PROC
    XENTER 0A0h
    test rcx, rcx
    jz  mb_fail
    mov rbx, rcx
    mov r12d, edx                   ; 长度
    cmp r12d, 1
    jg  mb_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0A0h
mb_go:
    mulsd xmm0, o_deg2rad
    movsd qword ptr [rsp+40h], xmm0 ; 弧度
    call xu_cos
    movsd qword ptr [rsp+48h], xmm0 ; dx
    movsd xmm0, qword ptr [rsp+40h]
    call xu_sin
    movsd qword ptr [rsp+50h], xmm0 ; dy
    mov r13d, r12d
    shr r13d, 1
    test r13d, r13d
    jg  mb_h
    mov r13d, 1
mb_h:
    lea r14d, [r13*2+1]             ; 样本数
    cvtsi2sd xmm0, r14d
    movsd qword ptr [rsp+58h], xmm0
    mov ecx, dword ptr [rbx+IMG_W]
    mov edx, dword ptr [rbx+IMG_H]
    call xu_image_new
    test rax, rax
    jz  mb_fail
    mov rdi, rax
    xor esi, esi                    ; y
mb_y:
    cmp esi, dword ptr [rbx+IMG_H]
    jge mb_done
    xor ebp, ebp                    ; x
mb_x:
    cmp ebp, dword ptr [rbx+IMG_W]
    jge mb_yn
    movsd xmm0, o_zero
    movsd qword ptr [rsp+60h], xmm0 ; a
    movsd qword ptr [rsp+68h], xmm0 ; r
    movsd qword ptr [rsp+70h], xmm0 ; g
    movsd qword ptr [rsp+78h], xmm0 ; b
    mov r15d, r13d
    neg r15d                        ; k
mb_k:
    cmp r15d, r13d
    jg  mb_kdone
    cvtsi2sd xmm0, r15d
    mulsd xmm0, qword ptr [rsp+48h]
    cvtsi2sd xmm1, ebp
    addsd xmm0, xmm1                ; x+dx*k
    cvtsi2sd xmm1, r15d
    mulsd xmm1, qword ptr [rsp+50h]
    cvtsi2sd xmm2, esi
    addsd xmm1, xmm2                ; y+dy*k
    mov rcx, rbx
    call xu_image_sample
    mov ecx, eax
    shr ecx, 24
    cvtsi2sd xmm0, ecx
    addsd xmm0, qword ptr [rsp+60h]
    movsd qword ptr [rsp+60h], xmm0
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    cvtsi2sd xmm0, ecx
    addsd xmm0, qword ptr [rsp+68h]
    movsd qword ptr [rsp+68h], xmm0
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    cvtsi2sd xmm0, ecx
    addsd xmm0, qword ptr [rsp+70h]
    movsd qword ptr [rsp+70h], xmm0
    mov ecx, eax
    and ecx, 255
    cvtsi2sd xmm0, ecx
    addsd xmm0, qword ptr [rsp+78h]
    movsd qword ptr [rsp+78h], xmm0
    inc r15d
    jmp mb_k
mb_kdone:
    movsd xmm0, qword ptr [rsp+68h]
    divsd xmm0, qword ptr [rsp+58h]
    divsd xmm0, o_255
    movsd xmm1, qword ptr [rsp+70h]
    divsd xmm1, qword ptr [rsp+58h]
    divsd xmm1, o_255
    movsd xmm2, qword ptr [rsp+78h]
    divsd xmm2, qword ptr [rsp+58h]
    divsd xmm2, o_255
    call xu_pack_rgb
    movsd xmm0, qword ptr [rsp+60h]
    divsd xmm0, qword ptr [rsp+58h]
    addsd xmm0, o_half
    cvttsd2si ecx, xmm0
    shl ecx, 24
    or  eax, ecx
    mov edx, esi
    imul edx, dword ptr [rdi+IMG_W]
    add edx, ebp
    mov rcx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rcx+rdx*4], eax
    inc ebp
    jmp mb_x
mb_yn:
    inc esi
    jmp mb_y
mb_done:
    mov rax, rdi
    XLEAVE 0A0h
mb_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_motion_blur ENDP

PUBLIC xu_ops_radial_blur
xu_ops_radial_blur PROC
    XENTER 0B0h
    test rcx, rcx
    jz  rb_fail
    mov rbx, rcx
    mov r12d, edx                   ; 强度
    cmp r12d, 0
    jg  rb_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0B0h
rb_go:
    mov eax, dword ptr [rbx+IMG_W]
    dec eax
    cvtsi2sd xmm0, eax
    mulsd xmm0, o_half
    movsd qword ptr [rsp+40h], xmm0 ; cx
    mov eax, dword ptr [rbx+IMG_H]
    dec eax
    cvtsi2sd xmm0, eax
    mulsd xmm0, o_half
    movsd qword ptr [rsp+48h], xmm0 ; cy
    mov eax, r12d
    cmp eax, 4
    jge rb_s1
    mov eax, 4
rb_s1:
    cmp eax, 24
    jle rb_s2
    mov eax, 24
rb_s2:
    mov r13d, eax                   ; 样本数
    cvtsi2sd xmm0, r13d
    movsd qword ptr [rsp+50h], xmm0
    cvtsi2sd xmm0, r12d
    divsd xmm0, o_100
    movsd qword ptr [rsp+58h], xmm0 ; strength/100
    mov ecx, dword ptr [rbx+IMG_W]
    mov edx, dword ptr [rbx+IMG_H]
    call xu_image_new
    test rax, rax
    jz  rb_fail
    mov rdi, rax
    xor esi, esi
rb_y:
    cmp esi, dword ptr [rbx+IMG_H]
    jge rb_done
    xor ebp, ebp
rb_x:
    cmp ebp, dword ptr [rbx+IMG_W]
    jge rb_yn
    movsd xmm0, o_zero
    movsd qword ptr [rsp+60h], xmm0
    movsd qword ptr [rsp+68h], xmm0
    movsd qword ptr [rsp+70h], xmm0
    movsd qword ptr [rsp+78h], xmm0
    xor r14d, r14d
rb_k:
    cmp r14d, r13d
    jge rb_kdone
    cvtsi2sd xmm0, r14d
    divsd xmm0, qword ptr [rsp+50h]
    mulsd xmm0, qword ptr [rsp+58h]
    movsd xmm1, o_one
    subsd xmm1, xmm0                ; t
    ; sx=cx+(x-cx)*t
    cvtsi2sd xmm0, ebp
    subsd xmm0, qword ptr [rsp+40h]
    mulsd xmm0, xmm1
    addsd xmm0, qword ptr [rsp+40h]
    movsd qword ptr [rsp+80h], xmm0
    cvtsi2sd xmm0, esi
    subsd xmm0, qword ptr [rsp+48h]
    mulsd xmm0, xmm1
    addsd xmm0, qword ptr [rsp+48h]
    movapd xmm1, xmm0
    movsd xmm0, qword ptr [rsp+80h]
    mov rcx, rbx
    call xu_image_sample
    mov ecx, eax
    shr ecx, 24
    cvtsi2sd xmm0, ecx
    addsd xmm0, qword ptr [rsp+60h]
    movsd qword ptr [rsp+60h], xmm0
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    cvtsi2sd xmm0, ecx
    addsd xmm0, qword ptr [rsp+68h]
    movsd qword ptr [rsp+68h], xmm0
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    cvtsi2sd xmm0, ecx
    addsd xmm0, qword ptr [rsp+70h]
    movsd qword ptr [rsp+70h], xmm0
    mov ecx, eax
    and ecx, 255
    cvtsi2sd xmm0, ecx
    addsd xmm0, qword ptr [rsp+78h]
    movsd qword ptr [rsp+78h], xmm0
    inc r14d
    jmp rb_k
rb_kdone:
    movsd xmm0, qword ptr [rsp+68h]
    divsd xmm0, qword ptr [rsp+50h]
    divsd xmm0, o_255
    movsd xmm1, qword ptr [rsp+70h]
    divsd xmm1, qword ptr [rsp+50h]
    divsd xmm1, o_255
    movsd xmm2, qword ptr [rsp+78h]
    divsd xmm2, qword ptr [rsp+50h]
    divsd xmm2, o_255
    call xu_pack_rgb
    movsd xmm0, qword ptr [rsp+60h]
    divsd xmm0, qword ptr [rsp+50h]
    addsd xmm0, o_half
    cvttsd2si ecx, xmm0
    shl ecx, 24
    or  eax, ecx
    mov edx, esi
    imul edx, dword ptr [rdi+IMG_W]
    add edx, ebp
    mov rcx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rcx+rdx*4], eax
    inc ebp
    jmp rb_x
rb_yn:
    inc esi
    jmp rb_y
rb_done:
    mov rax, rdi
    XLEAVE 0B0h
rb_fail:
    xor eax, eax
    XLEAVE 0B0h
xu_ops_radial_blur ENDP

PUBLIC xu_ops_unsharp_mask
xu_ops_unsharp_mask PROC
    XENTER 80h
    test rcx, rcx
    jz  um_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm1 ; amount
    movsd qword ptr [rsp+48h], xmm2 ; threshold
    movq rax, xmm1
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  um_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 80h
um_go:
    comisd xmm0, o_030
    jae um_r
    movsd xmm0, o_030
um_r:
    mov rcx, rbx
    call xu_ops_gaussian_blur
    test rax, rax
    jz  um_fail
    mov r12, rax                    ; 模糊图
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  um_free
    mov rdi, rax
    movsd xmm0, qword ptr [rsp+48h]
    mulsd xmm0, o_2_55
    movsd qword ptr [rsp+50h], xmm0 ; 阈值
    mov r8d, dword ptr [rbx+IMG_W]
    imul r8d, dword ptr [rbx+IMG_H]
    xor esi, esi
um_loop:
    cmp esi, r8d
    jge um_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]  ; p
    mov rdx, qword ptr [r12+IMG_PX]
    mov edx, dword ptr [rdx+rsi*4]  ; bp
    mov ecx, eax
    shr ecx, 24                     ; alpha
    mov r9d, eax
    shr r9d, 16
    and r9d, 255                    ; R
    mov r10d, edx
    shr r10d, 16
    and r10d, 255
    sub r9d, r10d                   ; dr
    mov r11d, eax
    shr r11d, 8
    and r11d, 255
    mov r10d, edx
    shr r10d, 8
    and r10d, 255
    sub r11d, r10d                  ; dg
    and eax, 255
    and edx, 255
    sub eax, edx                    ; db
    ; 最大差
    mov edx, r9d
    cdq
    xor edx, edx
    ; 取绝对值（三通道）
    mov edx, r9d
    sar edx, 31
    xor r9d, edx
    sub r9d, edx                    ; |dr|
    mov edx, r11d
    sar edx, 31
    xor r11d, edx
    sub r11d, edx                   ; |dg|
    mov edx, eax
    sar edx, 31
    xor eax, edx
    sub eax, edx                    ; |db|
    mov edx, r9d
    cmp r11d, edx
    jle um_m1
    mov edx, r11d
um_m1:
    cmp eax, edx
    jle um_m2
    mov edx, eax
um_m2:
    cvtsi2sd xmm0, edx
    comisd xmm0, qword ptr [rsp+50h]
    jb  um_next
    ; 重新取差分（绝对值破坏了原值）
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]
    mov rdx, qword ptr [r12+IMG_PX]
    mov edx, dword ptr [rdx+rsi*4]
    mov r9d, eax
    shr r9d, 16
    and r9d, 255
    mov r10d, edx
    shr r10d, 16
    and r10d, 255
    sub r9d, r10d
    cvtsi2sd xmm0, r9d
    mulsd xmm0, qword ptr [rsp+40h]
    mov r9d, eax
    shr r9d, 16
    and r9d, 255
    cvtsi2sd xmm1, r9d
    addsd xmm0, xmm1
    cvttsd2si r9d, xmm0
    CLAMPB r9d
    mov r11d, eax
    shr r11d, 8
    and r11d, 255
    mov r10d, edx
    shr r10d, 8
    and r10d, 255
    sub r11d, r10d
    cvtsi2sd xmm0, r11d
    mulsd xmm0, qword ptr [rsp+40h]
    mov r11d, eax
    shr r11d, 8
    and r11d, 255
    cvtsi2sd xmm1, r11d
    addsd xmm0, xmm1
    cvttsd2si r11d, xmm0
    CLAMPB r11d
    and eax, 255
    and edx, 255
    sub eax, edx
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [rsp+40h]
    mov eax, dword ptr [rdi+IMG_PX]
    mov rax, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]
    and eax, 255
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    cvttsd2si eax, xmm0
    CLAMPB eax
    ; 打包（alpha 从原像素重新取）
    mov rdx, qword ptr [rdi+IMG_PX]
    mov edx, dword ptr [rdx+rsi*4]
    shr edx, 24
    shl r9d, 16
    shl r11d, 8
    or  eax, r9d
    or  eax, r11d
    shl edx, 24
    or  eax, edx
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
um_next:
    inc esi
    jmp um_loop
um_done:
    mov rcx, r12
    call xu_image_unref
    mov rax, rdi
    XLEAVE 80h
um_free:
    mov rcx, r12
    call xu_image_unref
um_fail:
    xor eax, eax
    XLEAVE 80h
xu_ops_unsharp_mask ENDP

PUBLIC xu_ops_clarity
xu_ops_clarity PROC
    test rcx, rcx
    jz  cy_zero
    movq rax, xmm0
    mov r9, 7FFFFFFFFFFFFFFFh
    and rax, r9
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  cy_go
    jmp xu_image_clone
cy_go:
    divsd xmm0, o_100
    mulsd xmm0, o_09f               ; amount/100*0.9
    movapd xmm1, xmm0               ; amount 放到 xmm1
    cvtsi2sd xmm0, edx              ; radius
    comisd xmm0, o_two
    jae cy_r
    movsd xmm0, o_two
cy_r:
    xorpd xmm2, xmm2                ; threshold=0
    jmp xu_ops_unsharp_mask
cy_zero:
    xor eax, eax
    ret
xu_ops_clarity ENDP

; =============================================================================
; 降噪、去雾、卷积
; =============================================================================
PUBLIC xu_ops_denoise
xu_ops_denoise PROC
    XENTER 0E0h
    test rcx, rcx
    jz  dn_fail
    mov qword ptr [rsp+98h], rcx    ; src
    movsd qword ptr [rsp+78h], xmm0 ; luma
    movsd qword ptr [rsp+80h], xmm1 ; chroma
    comisd xmm0, o_zero
    ja  dn_go
    comisd xmm1, o_zero
    ja  dn_go
    call xu_image_clone
    XLEAVE 0E0h
dn_go:
    movsd xmm0, qword ptr [rsp+78h]
    divsd xmm0, o_100
    mulsd xmm0, o_55
    comisd xmm0, o_one
    jae dn_s1
    movsd xmm0, o_one
dn_s1:
    movsd xmm1, o_two
    mulsd xmm1, xmm0
    mulsd xmm1, xmm0
    addsd xmm1, o_000001
    movsd qword ptr [rsp+40h], xmm1 ; sigma2
    movsd xmm0, qword ptr [rsp+78h]
    divsd xmm0, o_200
    movsd xmm1, o_one
    subsd xmm1, xmm0
    movsd qword ptr [rsp+48h], xmm1 ; keep
    mov rcx, qword ptr [rsp+98h]
    mov eax, dword ptr [rcx+IMG_W]
    mov dword ptr [rsp+88h], eax
    mov eax, dword ptr [rcx+IMG_H]
    mov dword ptr [rsp+90h], eax
    mov ecx, dword ptr [rsp+88h]
    mov edx, dword ptr [rsp+90h]
    call xu_image_new
    test rax, rax
    jz  dn_fail
    mov rbx, rax
    xor esi, esi                    ; y
dn_y:
    cmp esi, dword ptr [rsp+90h]
    jge dn_lumadone
    xor edi, edi                    ; x
dn_x:
    cmp edi, dword ptr [rsp+88h]
    jge dn_yn
    ; 中心像素
    mov rcx, qword ptr [rsp+98h]
    mov edx, edi
    mov r8d, esi
    call xu_image_get
    mov r14d, eax                   ; center
    mov r15d, eax
    shr r15d, 24                    ; alpha
    movsd xmm0, o_zero
    movsd qword ptr [rsp+50h], xmm0 ; sumW
    movsd qword ptr [rsp+58h], xmm0 ; sumR
    movsd qword ptr [rsp+60h], xmm0 ; sumG
    movsd qword ptr [rsp+68h], xmm0 ; sumB
    mov r12d, -1                    ; dy
dn_dy:
    cmp r12d, 1
    jg  dn_kdone
    mov r13d, -1                    ; dx
dn_dx:
    cmp r13d, 1
    jg  dn_dyn
    mov rcx, qword ptr [rsp+98h]
    mov edx, edi
    add edx, r13d
    mov r8d, esi
    add r8d, r12d
    call xu_image_get
    mov r11d, eax                   ; p
    ; diff = |Rp-Rc|+|Gp-Gc|+|Bp-Bc|
    mov eax, r14d
    shr eax, 16
    and eax, 255
    mov ecx, r11d
    shr ecx, 16
    and ecx, 255
    sub ecx, eax
    mov edx, ecx
    sar edx, 31
    xor ecx, edx
    sub ecx, edx
    mov r10d, ecx
    mov eax, r14d
    shr eax, 8
    and eax, 255
    mov ecx, r11d
    shr ecx, 8
    and ecx, 255
    sub ecx, eax
    mov edx, ecx
    sar edx, 31
    xor ecx, edx
    sub ecx, edx
    add r10d, ecx
    mov eax, r14d
    and eax, 255
    mov ecx, r11d
    and ecx, 255
    sub ecx, eax
    mov edx, ecx
    sar edx, 31
    xor ecx, edx
    sub ecx, edx
    add r10d, ecx                   ; diff
    cvtsi2sd xmm0, r10d
    mulsd xmm0, xmm0
    divsd xmm0, qword ptr [rsp+40h]
    xorpd xmm1, xmm1
    subsd xmm1, xmm0
    movapd xmm0, xmm1
    call xu_exp
    movsd qword ptr [rsp+70h], xmm0 ; weight
    mov eax, r11d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm0
    addsd xmm1, qword ptr [rsp+58h]
    movsd qword ptr [rsp+58h], xmm1
    mov eax, r11d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm0
    addsd xmm1, qword ptr [rsp+60h]
    movsd qword ptr [rsp+60h], xmm1
    mov eax, r11d
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm0
    addsd xmm1, qword ptr [rsp+68h]
    movsd qword ptr [rsp+68h], xmm1
    addsd xmm0, qword ptr [rsp+50h]
    movsd qword ptr [rsp+50h], xmm0
    inc r13d
    jmp dn_dx
dn_dyn:
    inc r12d
    jmp dn_dy
dn_kdone:
    movsd xmm5, qword ptr [rsp+50h]
    comisd xmm5, o_000001
    ja  dn_wok
    movsd xmm5, o_one
dn_wok:
    ; R = Rc*keep + sumR/sumW*(1-keep)
    movsd xmm4, o_one
    subsd xmm4, qword ptr [rsp+48h] ; 1-keep
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [rsp+48h]
    movsd xmm1, qword ptr [rsp+58h]
    divsd xmm1, xmm5
    mulsd xmm1, xmm4
    addsd xmm0, xmm1
    divsd xmm0, o_255
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, qword ptr [rsp+48h]
    movsd xmm2, qword ptr [rsp+60h]
    divsd xmm2, xmm5
    mulsd xmm2, xmm4
    addsd xmm1, xmm2
    divsd xmm1, o_255
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm2, eax
    mulsd xmm2, qword ptr [rsp+48h]
    movsd xmm3, qword ptr [rsp+68h]
    divsd xmm3, xmm5
    mulsd xmm3, xmm4
    addsd xmm2, xmm3
    divsd xmm2, o_255
    call xu_pack_rgb
    shl r15d, 24
    or  eax, r15d
    mov edx, esi
    imul edx, dword ptr [rbx+IMG_W]
    add edx, edi
    mov rcx, qword ptr [rbx+IMG_PX]
    mov dword ptr [rcx+rdx*4], eax
    inc edi
    jmp dn_x
dn_yn:
    inc esi
    jmp dn_y
dn_lumadone:
    ; 色度降噪
    movsd xmm0, qword ptr [rsp+80h]
    comisd xmm0, o_zero
    ja  dn_chroma
    mov rax, rbx
    XLEAVE 0E0h
dn_chroma:
    mov rcx, rbx
    mov edx, 1
    call xu_ops_box_blur
    test rax, rax
    jz  dn_ret
    mov r12, rax                    ; 模糊
    movsd xmm0, qword ptr [rsp+80h]
    divsd xmm0, o_100
    mulsd xmm0, o_07
    movsd qword ptr [rsp+48h], xmm0 ; mix
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov dword ptr [rsp+88h], eax
    xor esi, esi
dn_cloop:
    cmp esi, dword ptr [rsp+88h]
    jge dn_cdone
    mov rax, qword ptr [rbx+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4] ; p
    mov rdx, qword ptr [r12+IMG_PX]
    mov r15d, dword ptr [rdx+rsi*4] ; bp
    ; y0=luma(p), y1=luma(bp)
    mov ecx, r14d
    shr ecx, 16
    and ecx, 255
    mov edx, r14d
    shr edx, 8
    and edx, 255
    mov r8d, r14d
    and r8d, 255
    call xu_luma
    movsd qword ptr [rsp+50h], xmm0 ; y0
    mov ecx, r15d
    shr ecx, 16
    and ecx, 255
    mov edx, r15d
    shr edx, 8
    and edx, 255
    mov r8d, r15d
    and r8d, 255
    call xu_luma
    movsd qword ptr [rsp+58h], xmm0 ; y1
    ; 红
    mov eax, r15d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    subsd xmm0, qword ptr [rsp+58h]
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm1, eax
    subsd xmm1, qword ptr [rsp+50h]
    subsd xmm0, xmm1
    mulsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, xmm1
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    cvttsd2si r8d, xmm0
    CLAMPB r8d
    ; 绿
    mov eax, r15d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    subsd xmm0, qword ptr [rsp+58h]
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    subsd xmm1, qword ptr [rsp+50h]
    subsd xmm0, xmm1
    mulsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, xmm1
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    cvttsd2si r9d, xmm0
    CLAMPB r9d
    ; 蓝
    mov eax, r15d
    and eax, 255
    cvtsi2sd xmm0, eax
    subsd xmm0, qword ptr [rsp+58h]
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm1, eax
    subsd xmm1, qword ptr [rsp+50h]
    subsd xmm0, xmm1
    mulsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, xmm1
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    cvttsd2si r10d, xmm0
    CLAMPB r10d
    mov eax, r14d
    shr eax, 24
    shl eax, 24
    shl r8d, 16
    shl r9d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    mov rdx, qword ptr [rbx+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp dn_cloop
dn_cdone:
    mov rcx, r12
    call xu_image_unref
dn_ret:
    mov rax, rbx
    XLEAVE 0E0h
dn_fail:
    xor eax, eax
    XLEAVE 0E0h
xu_ops_denoise ENDP

PUBLIC xu_ops_dehaze
xu_ops_dehaze PROC
    XENTER 90h
    test rcx, rcx
    jz  dz_fail
    mov rbx, rcx
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  dz_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 90h
dz_go:
    divsd xmm0, o_100
    movsd qword ptr [rsp+40h], xmm0 ; k
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, dword ptr [rbx+IMG_H]
    cmp eax, ecx
    jle dz_m1
    mov eax, ecx
dz_m1:
    xor edx, edx
    mov ecx, 40
    div ecx
    cmp eax, 2
    jge dz_m2
    mov eax, 2
dz_m2:
    mov rcx, rbx
    mov edx, eax
    call xu_ops_box_blur
    test rax, rax
    jz  dz_fail
    mov r12, rax                    ; veil
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  dz_free
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax                    ; 像素总数
    xor esi, esi
dz_loop:
    cmp esi, ebp
    jge dz_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4] ; p
    mov rax, qword ptr [r12+IMG_PX]
    mov r15d, dword ptr [rax+rsi*4] ; v
    movsd xmm0, qword ptr [rsp+40h]
    comisd xmm0, o_zero
    jae dz_positive
    ; 加雾
    xorpd xmm1, xmm1
    subsd xmm1, xmm0                ; -k
    maxsd xmm1, o_zero
    minsd xmm1, o_one
    mulsd xmm1, o_085               ; mix
    movsd qword ptr [rsp+48h], xmm1
    mov eax, r15d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, o_055
    addsd xmm0, o_110               ; tr
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm1, eax
    movsd xmm2, o_one
    subsd xmm2, qword ptr [rsp+48h]
    mulsd xmm1, xmm2
    mulsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd qword ptr [rsp+50h], xmm0
    mov eax, r15d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, o_055
    addsd xmm0, o_110
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm2
    mulsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd qword ptr [rsp+58h], xmm0
    mov eax, r15d
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, o_055
    addsd xmm0, o_110
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm2
    mulsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd xmm2, xmm0
    movsd xmm0, qword ptr [rsp+50h]
    movsd xmm1, qword ptr [rsp+58h]
    call xu_pack_rgb
    jmp dz_store
dz_positive:
    ; 暗通道
    mov eax, r15d
    shr eax, 16
    and eax, 255
    mov ecx, r15d
    shr ecx, 8
    and ecx, 255
    cmp ecx, eax
    jge dz_d1
    mov eax, ecx
dz_d1:
    mov ecx, r15d
    and ecx, 255
    cmp ecx, eax
    jge dz_d2
    mov eax, ecx
dz_d2:
    cvtsi2sd xmm1, eax
    divsd xmm1, o_255
    mulsd xmm1, qword ptr [rsp+40h]
    mulsd xmm1, o_085
    movsd xmm0, o_one
    subsd xmm0, xmm1
    movsd xmm2, o_025                ; 下限
    maxsd xmm0, xmm2
    movsd xmm2, o_one
    minsd xmm0, xmm2
    movsd qword ptr [rsp+48h], xmm0 ; t
    movsd xmm1, o_one
    subsd xmm1, xmm0
    mulsd xmm1, o_09f
    movsd qword ptr [rsp+50h], xmm1 ; 0.9*(1-t)
    movsd xmm0, o_one
    subsd xmm0, qword ptr [rsp+48h]
    mulsd xmm0, o_015
    movsd qword ptr [rsp+58h], xmm0 ; add
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, o_255
    subsd xmm0, qword ptr [rsp+50h]
    divsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, qword ptr [rsp+58h]
    movsd qword ptr [rsp+60h], xmm0
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, o_255
    subsd xmm0, qword ptr [rsp+50h]
    divsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, qword ptr [rsp+58h]
    movsd qword ptr [rsp+68h], xmm0
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, o_255
    subsd xmm0, qword ptr [rsp+50h]
    divsd xmm0, qword ptr [rsp+48h]
    addsd xmm0, qword ptr [rsp+58h]
    movsd xmm2, xmm0
    movsd xmm0, qword ptr [rsp+60h]
    movsd xmm1, qword ptr [rsp+68h]
    call xu_pack_rgb
dz_store:
    mov r8d, eax                    ; 先保存打包好的 RGB
    mov edx, r14d
    shr edx, 24
    shl edx, 24
    or  r8d, edx                    ; 拼回 alpha
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], r8d
    inc esi
    jmp dz_loop
dz_done:
    mov rcx, r12
    call xu_image_unref
    mov rax, rdi
    XLEAVE 90h
dz_free:
    mov rcx, r12
    call xu_image_unref
dz_fail:
    xor eax, eax
    XLEAVE 90h
xu_ops_dehaze ENDP

; XuImage* xu_ops_convolve3x3(src,kernel,bias,gray)  rcx,rdx,xmm0,r8d
PUBLIC xu_ops_convolve3x3
xu_ops_convolve3x3 PROC
    XENTER 0A0h
    test rcx, rcx
    jz  cv_fail
    test rdx, rdx
    jz  cv_fail
    mov rbx, rcx
    mov qword ptr [rsp+40h], rdx    ; kernel
    movsd qword ptr [rsp+48h], xmm0 ; bias
    mov dword ptr [rsp+50h], r8d    ; gray
    mov eax, dword ptr [rbx+IMG_W]
    mov dword ptr [rsp+58h], eax
    mov eax, dword ptr [rbx+IMG_H]
    mov dword ptr [rsp+60h], eax
    mov ecx, dword ptr [rsp+58h]
    mov edx, dword ptr [rsp+60h]
    call xu_image_new
    test rax, rax
    jz  cv_fail
    mov rdi, rax
    xor esi, esi                    ; y
cv_y:
    cmp esi, dword ptr [rsp+60h]
    jge cv_done
    xor ebp, ebp                    ; x
cv_x:
    cmp ebp, dword ptr [rsp+58h]
    jge cv_yn
    movsd xmm0, o_zero
    movsd qword ptr [rsp+68h], xmm0 ; sumR
    movsd qword ptr [rsp+70h], xmm0 ; sumG
    movsd qword ptr [rsp+78h], xmm0 ; sumB
    mov r12d, -1
cv_ky:
    cmp r12d, 1
    jg  cv_kyend
    mov r13d, -1
cv_kx:
    cmp r13d, 1
    jg  cv_kxend
    mov rcx, rbx
    mov edx, ebp
    add edx, r13d
    mov r8d, esi
    add r8d, r12d
    call xu_image_get
    mov r14d, eax                   ; 像素
    lea eax, [r12+1]
    imul eax, 3
    lea ecx, [r13+1]
    add eax, ecx
    mov rdx, qword ptr [rsp+40h]
    movsd xmm3, qword ptr [rdx+rax*8] ; 系数
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm3
    addsd xmm0, qword ptr [rsp+68h]
    movsd qword ptr [rsp+68h], xmm0
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm3
    addsd xmm0, qword ptr [rsp+70h]
    movsd qword ptr [rsp+70h], xmm0
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm3
    addsd xmm0, qword ptr [rsp+78h]
    movsd qword ptr [rsp+78h], xmm0
    inc r13d
    jmp cv_kx
cv_kxend:
    inc r12d
    jmp cv_ky
cv_kyend:
    ; alpha
    mov eax, dword ptr [rsp+58h]
    imul eax, esi
    add eax, ebp
    mov rdx, qword ptr [rbx+IMG_PX]
    mov r14d, dword ptr [rdx+rax*4]
    shr r14d, 24
    cmp dword ptr [rsp+50h], 0
    je  cv_color
    ; 灰度输出
    movsd xmm0, qword ptr [rsp+68h]
    addsd xmm0, qword ptr [rsp+70h]
    addsd xmm0, qword ptr [rsp+78h]
    divsd xmm0, o_3
    addsd xmm0, qword ptr [rsp+48h]
    divsd xmm0, o_255
    movapd xmm1, xmm0
    movapd xmm2, xmm0
    call xu_pack_rgb
    jmp cv_store
cv_color:
    movsd xmm0, qword ptr [rsp+68h]
    addsd xmm0, qword ptr [rsp+48h]
    divsd xmm0, o_255
    movsd xmm1, qword ptr [rsp+70h]
    addsd xmm1, qword ptr [rsp+48h]
    divsd xmm1, o_255
    movsd xmm2, qword ptr [rsp+78h]
    addsd xmm2, qword ptr [rsp+48h]
    divsd xmm2, o_255
    call xu_pack_rgb
cv_store:
    shl r14d, 24
    or  eax, r14d
    mov edx, esi
    imul edx, dword ptr [rdi+IMG_W]
    add edx, ebp
    mov rcx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rcx+rdx*4], eax
    inc ebp
    jmp cv_x
cv_yn:
    inc esi
    jmp cv_y
cv_done:
    mov rax, rdi
    XLEAVE 0A0h
cv_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_convolve3x3 ENDP

PUBLIC xu_ops_sobel
xu_ops_sobel PROC
    XENTER 0A0h
    test rcx, rcx
    jz  sb_fail
    mov rbx, rcx
    mov edx, 1
    mov r8d, 1
    mov r9d, 1
    call xu_ops_grayscale
    test rax, rax
    jz  sb_fail
    mov qword ptr [rsp+40h], rax    ; 灰度图
    mov eax, dword ptr [rbx+IMG_W]
    mov dword ptr [rsp+48h], eax
    mov eax, dword ptr [rbx+IMG_H]
    mov dword ptr [rsp+50h], eax
    mov ecx, dword ptr [rsp+48h]
    mov edx, dword ptr [rsp+50h]
    call xu_image_new
    test rax, rax
    jz  sb_freeg
    mov rdi, rax
    xor esi, esi
sb_y:
    cmp esi, dword ptr [rsp+50h]
    jge sb_done
    xor ebp, ebp
sb_x:
    cmp ebp, dword ptr [rsp+48h]
    jge sb_yn
    xor r10d, r10d                  ; gx
    xor r11d, r11d                  ; gy
    mov r12d, -1
sb_ky:
    cmp r12d, 1
    jg  sb_mag
    mov r13d, -1
sb_kx:
    cmp r13d, 1
    jg  sb_kyn
    mov rcx, qword ptr [rsp+40h]
    mov edx, ebp
    add edx, r13d
    mov r8d, esi
    add r8d, r12d
    call xu_image_get
    shr eax, 16
    and eax, 255                    ; 灰度值
    lea ecx, [r12+1]
    imul ecx, 3
    lea edx, [r13+1]
    add ecx, edx
    lea rdx, [kx9]
    movsxd rdx, dword ptr [rdx+rcx*4]
    imul edx, eax
    add r10d, edx
    lea rdx, [ky9]
    movsxd rdx, dword ptr [rdx+rcx*4]
    imul edx, eax
    add r11d, edx
    inc r13d
    jmp sb_kx
sb_kyn:
    inc r12d
    jmp sb_ky
sb_mag:
    movsxd rax, r10d
    imul rax, rax
    movsxd rdx, r11d
    imul rdx, rdx
    add rax, rdx
    cvtsi2sd xmm0, rax
    call xu_sqrt
    cvttsd2si eax, xmm0
    CLAMPB eax
    mov ecx, eax
    shl eax, 16
    mov edx, ecx
    shl edx, 8
    or  eax, edx
    or  eax, ecx
    or  eax, 0FF000000h
    mov edx, esi
    imul edx, dword ptr [rdi+IMG_W]
    add edx, ebp
    mov rcx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rcx+rdx*4], eax
    inc ebp
    jmp sb_x
sb_yn:
    inc esi
    jmp sb_y
sb_done:
    mov rcx, qword ptr [rsp+40h]
    call xu_image_unref
    mov rax, rdi
    XLEAVE 0A0h
sb_freeg:
    mov rcx, qword ptr [rsp+40h]
    call xu_image_unref
sb_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_sobel ENDP

PUBLIC xu_ops_sobel_overlay
xu_ops_sobel_overlay PROC
    XENTER 80h
    test rcx, rcx
    jz  so_fail
    mov rbx, rcx
    mov r13d, edx                   ; 阈值
    movsd qword ptr [rsp+40h], xmm0 ; 不透明度
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+40h], xmm0
    call xu_ops_sobel
    test rax, rax
    jz  so_fail
    mov r12, rax
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  so_free
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
so_loop:
    cmp esi, ebp
    jge so_done
    mov rax, qword ptr [r12+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]
    shr eax, 16
    and eax, 255
    cmp eax, r13d
    jl  so_next
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    movsd xmm0, qword ptr [rsp+40h]
    movsd xmm1, o_one
    subsd xmm1, xmm0                ; 1-a
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm2, eax
    mulsd xmm2, xmm1
    movsd xmm3, o_255
    mulsd xmm3, xmm0
    addsd xmm2, xmm3
    divsd xmm2, o_255
    movsd qword ptr [rsp+48h], xmm2 ; 红
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm2, eax
    movapd xmm3, xmm1
    mulsd xmm3, xmm1                ; 占位
    ; g = G*(1-a)*0.6 + G*0.4
    movsd xmm4, xmm1
    mulsd xmm4, o_06b
    addsd xmm4, o_04                ; (1-a)*0.6+0.4
    mulsd xmm2, xmm4
    divsd xmm2, o_255
    movsd qword ptr [rsp+50h], xmm2
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm2, eax
    mulsd xmm2, xmm4
    divsd xmm2, o_255
    movsd xmm0, qword ptr [rsp+48h]
    movsd xmm1, qword ptr [rsp+50h]
    call xu_pack_rgb
    mov edx, r14d
    shr edx, 24
    shl edx, 24
    or  eax, edx
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
so_next:
    inc esi
    jmp so_loop
so_done:
    mov rcx, r12
    call xu_image_unref
    mov rax, rdi
    XLEAVE 80h
so_free:
    mov rcx, r12
    call xu_image_unref
so_fail:
    xor eax, eax
    XLEAVE 80h
xu_ops_sobel_overlay ENDP

PUBLIC xu_ops_threshold_fixed
xu_ops_threshold_fixed PROC
    XENTER 50h
    test rcx, rcx
    jz  tf_fail
    mov r12d, edx                   ; 阈值
    mov edx, 1
    mov r8d, 1
    mov r9d, 1
    call xu_ops_grayscale
    test rax, rax
    jz  tf_fail
    mov rdi, rax
    mov eax, dword ptr [rdi+IMG_W]
    imul eax, dword ptr [rdi+IMG_H]
    mov ebp, eax
    xor esi, esi
tf_loop:
    cmp esi, ebp
    jge tf_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cmp eax, r12d
    jle tf_zero
    mov eax, 255
    jmp tf_pack
tf_zero:
    xor eax, eax
tf_pack:
    mov ecx, eax
    shl eax, 16
    mov edx, ecx
    shl edx, 8
    or  eax, edx
    or  eax, ecx
    mov edx, r14d
    shr edx, 24
    shl edx, 24
    or  eax, edx
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp tf_loop
tf_done:
    mov rax, rdi
    XLEAVE 50h
tf_fail:
    xor eax, eax
    XLEAVE 50h
xu_ops_threshold_fixed ENDP

PUBLIC xu_ops_threshold_adaptive
xu_ops_threshold_adaptive PROC
    XENTER 60h
    test rcx, rcx
    jz  ta_fail
    mov r12, rdx                    ; used 输出
    mov edx, 1
    mov r8d, 1
    mov r9d, 1
    call xu_ops_grayscale
    test rax, rax
    jz  ta_fail
    mov rdi, rax
    mov eax, dword ptr [rdi+IMG_W]
    mov dword ptr [rsp+40h], eax
    mov eax, dword ptr [rdi+IMG_H]
    mov dword ptr [rsp+48h], eax
    xor r14, r14                    ; 总和
    xor r15d, r15d                  ; 计数
    xor esi, esi                    ; y
ta_y:
    cmp esi, dword ptr [rsp+48h]
    jge ta_calc
    xor ebp, ebp
ta_x:
    cmp ebp, dword ptr [rsp+40h]
    jge ta_yn
    mov eax, dword ptr [rsp+40h]
    imul eax, esi
    add eax, ebp
    mov rdx, qword ptr [rdi+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    shr eax, 16
    and eax, 255
    add r14, rax
    inc r15d
    add ebp, 2
    jmp ta_x
ta_yn:
    add esi, 2
    jmp ta_y
ta_calc:
    mov eax, 128
    test r15d, r15d
    jz  ta_thr
    mov rax, r14
    xor edx, edx
    mov ecx, r15d
    div rcx
    mov ecx, eax
    jmp ta_thr2
ta_thr:
    mov ecx, 128
ta_thr2:
    mov r13d, ecx                   ; 阈值
    test r12, r12
    jz  ta_bin
    mov dword ptr [r12], r13d
ta_bin:
    mov eax, dword ptr [rsp+40h]
    imul eax, dword ptr [rsp+48h]
    mov ebp, eax
    xor esi, esi
ta_bloop:
    cmp esi, ebp
    jge ta_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cmp eax, r13d
    jle ta_b0
    mov eax, 255
    jmp ta_b1
ta_b0:
    xor eax, eax
ta_b1:
    mov ecx, eax
    shl eax, 16
    mov edx, ecx
    shl edx, 8
    or  eax, edx
    or  eax, ecx
    mov edx, r14d
    shr edx, 24
    shl edx, 24
    or  eax, edx
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp ta_bloop
ta_done:
    mov rax, rdi
    XLEAVE 60h
ta_fail:
    xor eax, eax
    XLEAVE 60h
xu_ops_threshold_adaptive ENDP

; =============================================================================
; 风格与氛围
; =============================================================================
PUBLIC xu_ops_pseudocolor
xu_ops_pseudocolor PROC
    XENTER 80h
    test rcx, rcx
    jz  pc_fail
    mov rbx, rcx
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  pc_fail
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
pc_loop:
    cmp esi, ebp
    jge pc_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov r15d, r14d
    shr r15d, 24
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm2, eax
    mulsd xmm0, qword ptr [o_lr]
    mulsd xmm1, qword ptr [o_lg]
    mulsd xmm2, qword ptr [o_lb]
    addsd xmm0, xmm1
    addsd xmm0, xmm2
    divsd xmm0, o_255               ; luma
    movsd qword ptr [rsp+40h], xmm0
    movsd xmm1, o_270
    movsd xmm2, xmm1
    mulsd xmm2, xmm0
    subsd xmm1, xmm2                ; hue=270-270*luma
    movapd xmm0, xmm1
    movsd xmm1, o_085               ; s=0.85
    movsd xmm2, qword ptr [rsp+40h]
    mulsd xmm2, o_09f
    addsd xmm2, o_025
    maxsd xmm2, o_zero
    minsd xmm2, o_one               ; v
    lea rcx, [rsp+48h]
    lea rdx, [rsp+50h]
    lea r8, [rsp+58h]
    call xu_hsv_to_rgb
    movsd xmm0, qword ptr [rsp+48h]
    movsd xmm1, qword ptr [rsp+50h]
    movsd xmm2, qword ptr [rsp+58h]
    call xu_pack_rgb
    shl r15d, 24
    or  eax, r15d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp pc_loop
pc_done:
    mov rax, rdi
    XLEAVE 80h
pc_fail:
    xor eax, eax
    XLEAVE 80h
xu_ops_pseudocolor ENDP

PUBLIC xu_ops_pixelate
xu_ops_pixelate PROC
    XENTER 90h
    test rcx, rcx
    jz  px_fail
    mov rbx, rcx
    mov r14d, edx
    cmp r14d, 2
    jge px_b1
    mov r14d, 2
px_b1:
    cmp r14d, 256
    jle px_b2
    mov r14d, 256
px_b2:
    mov r12d, dword ptr [rbx+IMG_W]
    mov r13d, dword ptr [rbx+IMG_H]
    mov ecx, r12d
    mov edx, r13d
    call xu_image_new
    test rax, rax
    jz  px_fail
    mov rdi, rax
    xor r15d, r15d                  ; by
px_by:
    cmp r15d, r13d
    jge px_done
    xor ebp, ebp                    ; bx
px_bx:
    cmp ebp, r12d
    jge px_byn
    ; 块边界
    mov eax, ebp
    add eax, r14d
    cmp eax, r12d
    jle px_x1
    mov eax, r12d
px_x1:
    mov dword ptr [rsp+40h], eax    ; x1
    mov eax, r15d
    add eax, r14d
    cmp eax, r13d
    jle px_y1
    mov eax, r13d
px_y1:
    mov dword ptr [rsp+44h], eax    ; y1
    mov qword ptr [rsp+48h], 0      ; sumR
    mov qword ptr [rsp+50h], 0      ; sumG
    mov qword ptr [rsp+58h], 0      ; sumB
    mov qword ptr [rsp+60h], 0      ; sumA
    mov qword ptr [rsp+68h], 0      ; count
    mov esi, r15d                   ; y
px_ay:
    cmp esi, dword ptr [rsp+44h]
    jge px_avg
    mov edi, ebp                    ; x
px_ax:
    cmp edi, dword ptr [rsp+40h]
    jge px_ayn
    mov eax, r12d
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    add qword ptr [rsp+48h], rcx
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    add qword ptr [rsp+50h], rcx
    mov ecx, eax
    and ecx, 255
    add qword ptr [rsp+58h], rcx
    shr eax, 24
    add qword ptr [rsp+60h], rax
    inc qword ptr [rsp+68h]
    inc edi
    jmp px_ax
px_ayn:
    inc esi
    jmp px_ay
px_avg:
    mov rcx, qword ptr [rsp+68h]
    mov rax, qword ptr [rsp+48h]
    xor edx, edx
    div rcx
    mov r8d, eax
    mov rax, qword ptr [rsp+50h]
    xor edx, edx
    div rcx
    mov r9d, eax
    mov rax, qword ptr [rsp+58h]
    xor edx, edx
    div rcx
    mov r10d, eax
    mov rax, qword ptr [rsp+60h]
    xor edx, edx
    div rcx
    shl eax, 24
    shl r8d, 16
    shl r9d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    mov dword ptr [rsp+70h], eax    ; 平均色
    mov esi, r15d
px_fy:
    cmp esi, dword ptr [rsp+44h]
    jge px_bxn
    mov edi, ebp
px_fx:
    cmp edi, dword ptr [rsp+40h]
    jge px_fyn
    mov eax, r12d
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rdi+IMG_PX]
    mov ecx, dword ptr [rsp+70h]
    mov dword ptr [rdx+rax*4], ecx
    inc edi
    jmp px_fx
px_fyn:
    inc esi
    jmp px_fy
px_bxn:
    add ebp, r14d
    jmp px_bx
px_byn:
    add r15d, r14d
    jmp px_by
px_done:
    mov rax, rdi
    XLEAVE 90h
px_fail:
    xor eax, eax
    XLEAVE 90h
xu_ops_pixelate ENDP

PUBLIC xu_ops_emboss
xu_ops_emboss PROC
    test rcx, rcx
    jz  eb_zero
    lea rdx, [k_emboss]
    movsd xmm0, o_128
    mov r8d, 1
    jmp xu_ops_convolve3x3
eb_zero:
    xor eax, eax
    ret
xu_ops_emboss ENDP

PUBLIC xu_ops_sketch
xu_ops_sketch PROC
    XENTER 70h
    test rcx, rcx
    jz  sk_fail
    mov rbx, rcx
    mov edx, 1
    mov r8d, 1
    mov r9d, 1
    call xu_ops_grayscale
    test rax, rax
    jz  sk_fail
    mov r12, rax                    ; 灰度
    mov rcx, r12
    call xu_ops_invert
    test rax, rax
    jz  sk_freeg
    mov r13, rax                    ; 反相
    mov rcx, r13
    movsd xmm0, o_6
    call xu_ops_gaussian_blur
    mov r14, rax                    ; 模糊
    mov rcx, r13
    call xu_image_unref
    test r14, r14
    jz  sk_freeg
    mov eax, dword ptr [r12+IMG_W]
    imul eax, dword ptr [r12+IMG_H]
    mov ebp, eax
    xor esi, esi
sk_loop:
    cmp esi, ebp
    jge sk_done
    mov rax, qword ptr [r12+IMG_PX]
    mov r15d, dword ptr [rax+rsi*4]
    mov rax, qword ptr [r14+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]
    shr eax, 16
    and eax, 255                    ; b
    mov ecx, r15d
    shr ecx, 16
    and ecx, 255                    ; g
    cmp eax, 255
    jge sk_255
    cvtsi2sd xmm0, ecx
    mulsd xmm0, o_255
    mov edx, 255
    sub edx, eax
    inc edx
    cvtsi2sd xmm1, edx
    divsd xmm0, xmm1
    cvttsd2si eax, xmm0
    cmp eax, 255
    jle sk_pack
    mov eax, 255
    jmp sk_pack
sk_255:
    mov eax, 255
sk_pack:
    mov ecx, eax
    shl eax, 16
    mov edx, ecx
    shl edx, 8
    or  eax, edx
    or  eax, ecx
    mov edx, r15d
    shr edx, 24
    shl edx, 24
    or  eax, edx
    mov rdx, qword ptr [r12+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp sk_loop
sk_done:
    mov rcx, r14
    call xu_image_unref
    mov rax, r12
    XLEAVE 70h
sk_freeg:
    mov rcx, r12
    call xu_image_unref
sk_fail:
    xor eax, eax
    XLEAVE 70h
xu_ops_sketch ENDP

PUBLIC xu_ops_duotone
xu_ops_duotone PROC
    XENTER 90h
    test rcx, rcx
    jz  dt_fail
    mov rbx, rcx
    mov r12d, edx                   ; 暗部色
    mov r13d, r8d                   ; 亮部色
    mov eax, r12d
    shr eax, 16
    and eax, 255
    mov dword ptr [rsp+40h], eax    ; sr
    mov eax, r12d
    shr eax, 8
    and eax, 255
    mov dword ptr [rsp+44h], eax    ; sg
    mov eax, r12d
    and eax, 255
    mov dword ptr [rsp+48h], eax    ; sb
    mov eax, r13d
    shr eax, 16
    and eax, 255
    mov dword ptr [rsp+4Ch], eax    ; hr
    mov eax, r13d
    shr eax, 8
    and eax, 255
    mov dword ptr [rsp+50h], eax    ; hg
    mov eax, r13d
    and eax, 255
    mov dword ptr [rsp+54h], eax    ; hb
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  dt_fail
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
dt_loop:
    cmp esi, ebp
    jge dt_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov ecx, r14d
    shr ecx, 16
    and ecx, 255
    mov edx, r14d
    shr edx, 8
    and edx, 255
    mov r8d, r14d
    and r8d, 255
    call xu_luma
    divsd xmm0, o_255               ; t
    movsd xmm1, o_one
    subsd xmm1, xmm0                ; 1-t
    mov eax, dword ptr [rsp+4Ch]
    sub eax, dword ptr [rsp+40h]
    cvtsi2sd xmm2, eax
    mulsd xmm2, xmm0
    cvtsi2sd xmm3, dword ptr [rsp+40h]
    addsd xmm2, xmm3
    cvttsd2si r8d, xmm2
    CLAMPB r8d
    mov eax, dword ptr [rsp+50h]
    sub eax, dword ptr [rsp+44h]
    cvtsi2sd xmm2, eax
    mulsd xmm2, xmm0
    cvtsi2sd xmm3, dword ptr [rsp+44h]
    addsd xmm2, xmm3
    cvttsd2si r9d, xmm2
    CLAMPB r9d
    mov eax, dword ptr [rsp+54h]
    sub eax, dword ptr [rsp+48h]
    cvtsi2sd xmm2, eax
    mulsd xmm2, xmm0
    cvtsi2sd xmm3, dword ptr [rsp+48h]
    addsd xmm2, xmm3
    cvttsd2si r10d, xmm2
    CLAMPB r10d
    mov eax, r14d
    shr eax, 24
    shl eax, 24
    shl r8d, 16
    shl r9d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp dt_loop
dt_done:
    mov rax, rdi
    XLEAVE 90h
dt_fail:
    xor eax, eax
    XLEAVE 90h
xu_ops_duotone ENDP

PUBLIC xu_ops_vignette
xu_ops_vignette PROC
    XENTER 0A0h
    test rcx, rcx
    jz  vg_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0 ; amount
    movsd qword ptr [rsp+0B0h], xmm1
    movsd qword ptr [rsp+0B8h], xmm2
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  vg_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0A0h
vg_go:
    mov r12d, dword ptr [rbx+IMG_W]
    mov r13d, dword ptr [rbx+IMG_H]
    mov eax, r12d
    dec eax
    cvtsi2sd xmm0, eax
    mulsd xmm0, o_half
    movsd qword ptr [rsp+48h], xmm0 ; cx
    mov eax, r13d
    dec eax
    cvtsi2sd xmm0, eax
    mulsd xmm0, o_half
    movsd qword ptr [rsp+50h], xmm0 ; cy
    movsd xmm0, qword ptr [rsp+48h]
    mulsd xmm0, xmm0
    movsd xmm1, qword ptr [rsp+50h]
    mulsd xmm1, xmm1
    addsd xmm0, xmm1
    call xu_sqrt
    comisd xmm0, o_000001
    jae vg_md
    movsd xmm0, o_one
vg_md:
    movsd qword ptr [rsp+58h], xmm0 ; maxDist
    movsd xmm0, qword ptr [rsp+0B0h]
    divsd xmm0, o_100
    maxsd xmm0, o_005
    minsd xmm0, o_0p95
    movsd qword ptr [rsp+60h], xmm0 ; mid
    movsd xmm0, qword ptr [rsp+0B8h]
    divsd xmm0, o_100
    maxsd xmm0, o_0p01
    minsd xmm0, o_one
    movsd qword ptr [rsp+68h], xmm0 ; feather
    movsd xmm0, qword ptr [rsp+40h]
    divsd xmm0, o_100
    movsd qword ptr [rsp+70h], xmm0 ; strength
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  vg_fail
    mov rdi, rax
    xor esi, esi
vg_y:
    cmp esi, r13d
    jge vg_done
    xor ebp, ebp
vg_x:
    cmp ebp, r12d
    jge vg_yn
    cvtsi2sd xmm0, ebp
    subsd xmm0, qword ptr [rsp+48h]
    divsd xmm0, qword ptr [rsp+58h]
    cvtsi2sd xmm1, esi
    subsd xmm1, qword ptr [rsp+50h]
    divsd xmm1, qword ptr [rsp+58h]
    movsd qword ptr [rsp+78h], xmm0
    movsd qword ptr [rsp+80h], xmm1
    mulsd xmm0, xmm0
    mulsd xmm1, xmm1
    addsd xmm0, xmm1
    call xu_sqrt
    movsd qword ptr [rsp+88h], xmm0 ; dist
    movsd xmm1, qword ptr [rsp+60h]
    movsd xmm2, xmm1
    addsd xmm2, qword ptr [rsp+68h]
    movsd xmm0, qword ptr [rsp+88h]
    call xu_smoothstep
    movsd xmm1, qword ptr [rsp+70h]
    mulsd xmm1, xmm0
    addsd xmm1, o_one               ; factor
    movsd qword ptr [rsp+90h], xmm1
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov r15d, r14d
    shr r15d, 24
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, o_255
    mulsd xmm0, qword ptr [rsp+90h]
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    divsd xmm1, o_255
    mulsd xmm1, qword ptr [rsp+90h]
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm2, eax
    divsd xmm2, o_255
    mulsd xmm2, qword ptr [rsp+90h]
    call xu_pack_rgb
    shl r15d, 24
    or  eax, r15d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc ebp
    jmp vg_x
vg_yn:
    inc esi
    jmp vg_y
vg_done:
    mov rax, rdi
    XLEAVE 0A0h
vg_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_vignette ENDP

PUBLIC xu_ops_soft_glow
xu_ops_soft_glow PROC
    XENTER 0A0h
    test rcx, rcx
    jz  sg_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0 ; threshold
    movsd qword ptr [rsp+48h], xmm1 ; amount
    movsd qword ptr [rsp+0B0h], xmm2
    comisd xmm1, o_zero
    ja  sg_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0A0h
sg_go:
    movsd xmm0, qword ptr [rsp+0B0h]
    comisd xmm0, o_two
    jae sg_r
    movsd xmm0, o_two
sg_r:
    mov rcx, rbx
    call xu_ops_gaussian_blur
    test rax, rax
    jz  sg_fail
    mov r12, rax
    movsd xmm0, qword ptr [rsp+40h]
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+40h], xmm0 ; thr
    movsd xmm0, qword ptr [rsp+48h]
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+48h], xmm0 ; k
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  sg_free
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
sg_loop:
    cmp esi, ebp
    jge sg_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov rax, qword ptr [r12+IMG_PX]
    mov r15d, dword ptr [rax+rsi*4]
    mov ecx, r15d
    shr ecx, 16
    and ecx, 255
    mov edx, r15d
    shr edx, 8
    and edx, 255
    mov r8d, r15d
    and r8d, 255
    call xu_luma
    divsd xmm0, o_255
    movsd xmm1, qword ptr [rsp+40h]
    movsd xmm2, o_one
    call xu_smoothstep
    movsd qword ptr [rsp+50h], xmm0 ; mask
    ; 计算三通道
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    mov eax, r15d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, qword ptr [rsp+50h]
    mulsd xmm1, qword ptr [rsp+48h]
    mulsd xmm1, o_06b
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd qword ptr [rsp+58h], xmm0
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    mov eax, r15d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, qword ptr [rsp+50h]
    mulsd xmm1, qword ptr [rsp+48h]
    mulsd xmm1, o_06b
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd qword ptr [rsp+60h], xmm0
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    mov eax, r15d
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, qword ptr [rsp+50h]
    mulsd xmm1, qword ptr [rsp+48h]
    mulsd xmm1, o_06b
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd xmm2, xmm0
    movsd xmm0, qword ptr [rsp+58h]
    movsd xmm1, qword ptr [rsp+60h]
    call xu_pack_rgb
    mov edx, r14d
    shr edx, 24
    shl edx, 24
    or  eax, edx
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp sg_loop
sg_done:
    mov rcx, r12
    call xu_image_unref
    mov rax, rdi
    XLEAVE 0A0h
sg_free:
    mov rcx, r12
    call xu_image_unref
sg_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_soft_glow ENDP

PUBLIC xu_ops_halation
xu_ops_halation PROC
    XENTER 0A0h
    test rcx, rcx
    jz  hl_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0 ; amount
    movsd qword ptr [rsp+0B0h], xmm1
    movsd qword ptr [rsp+0B8h], xmm2
    comisd xmm0, o_zero
    ja  hl_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0A0h
hl_go:
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+40h], xmm0 ; k
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, dword ptr [rbx+IMG_H]
    cmp eax, ecx
    jle hl_sh
    mov eax, ecx
hl_sh:
    cvtsi2sd xmm0, eax
    divsd xmm0, o_90
    mulsd xmm0, qword ptr [rsp+0B0h]
    comisd xmm0, o_two
    jae hl_sig
    movsd xmm0, o_two
hl_sig:
    mov rcx, rbx
    call xu_ops_gaussian_blur
    test rax, rax
    jz  hl_fail
    mov r12, rax
    movsd xmm0, qword ptr [rsp+0B8h]
    divsd xmm0, o_10
    movsd xmm1, o_one
    subsd xmm1, xmm0
    maxsd xmm1, o_015
    minsd xmm1, o_one
    movsd qword ptr [rsp+48h], xmm1 ; protect
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  hl_free
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
hl_loop:
    cmp esi, ebp
    jge hl_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov rax, qword ptr [r12+IMG_PX]
    mov r15d, dword ptr [rax+rsi*4]
    mov ecx, r15d
    shr ecx, 16
    and ecx, 255
    mov edx, r15d
    shr edx, 8
    and edx, 255
    mov r8d, r15d
    and r8d, 255
    call xu_luma
    divsd xmm0, o_255
    movsd xmm1, o_055
    movsd xmm2, o_one
    call xu_smoothstep
    mulsd xmm0, qword ptr [rsp+48h] ; mask
    movsd qword ptr [rsp+50h], xmm0
    ; 红 +200*mask*k
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    movsd xmm1, qword ptr [rsp+50h]
    mulsd xmm1, qword ptr [rsp+40h]
    mulsd xmm1, o_200
    addsd xmm0, xmm1
    cvttsd2si r8d, xmm0
    CLAMPB r8d
    ; 绿 +70
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    movsd xmm1, qword ptr [rsp+50h]
    mulsd xmm1, qword ptr [rsp+40h]
    mulsd xmm1, o_070
    addsd xmm0, xmm1
    cvttsd2si r9d, xmm0
    CLAMPB r9d
    ; 蓝 +25
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    movsd xmm1, qword ptr [rsp+50h]
    mulsd xmm1, qword ptr [rsp+40h]
    mulsd xmm1, o_025f
    addsd xmm0, xmm1
    cvttsd2si r10d, xmm0
    CLAMPB r10d
    mov eax, r14d
    shr eax, 24
    shl eax, 24
    shl r8d, 16
    shl r9d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp hl_loop
hl_done:
    mov rcx, r12
    call xu_image_unref
    mov rax, rdi
    XLEAVE 0A0h
hl_free:
    mov rcx, r12
    call xu_image_unref
hl_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_halation ENDP

PUBLIC xu_ops_glare
xu_ops_glare PROC
    XENTER 0A0h
    test rcx, rcx
    jz  gl_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0
    movsd qword ptr [rsp+0B0h], xmm1
    comisd xmm0, o_zero
    ja  gl_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0A0h
gl_go:
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+40h], xmm0 ; k
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, dword ptr [rbx+IMG_H]
    cmp eax, ecx
    jle gl_sh
    mov eax, ecx
gl_sh:
    cvtsi2sd xmm0, eax
    divsd xmm0, o_25
    comisd xmm0, o_6
    jae gl_big
    movsd xmm0, o_6
gl_big:
    mov rcx, rbx
    call xu_ops_gaussian_blur
    test rax, rax
    jz  gl_fail
    mov r12, rax
    movsd xmm0, qword ptr [rsp+0B0h]
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+48h], xmm0 ; thr
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  gl_free
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
gl_loop:
    cmp esi, ebp
    jge gl_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov rax, qword ptr [r12+IMG_PX]
    mov r15d, dword ptr [rax+rsi*4]
    mov ecx, r15d
    shr ecx, 16
    and ecx, 255
    mov edx, r15d
    shr edx, 8
    and edx, 255
    mov r8d, r15d
    and r8d, 255
    call xu_luma
    divsd xmm0, o_255
    movsd xmm1, qword ptr [rsp+48h]
    movsd xmm2, o_one
    call xu_smoothstep
    mulsd xmm0, qword ptr [rsp+40h]
    mulsd xmm0, o_half
    mulsd xmm0, o_255
    cvttsd2si r8d, xmm0             ; add
    CLAMPB r8d
    mov eax, r14d
    shr eax, 16
    and eax, 255
    add eax, r8d
    CLAMPB eax
    mov r9d, eax
    mov eax, r14d
    shr eax, 8
    and eax, 255
    add eax, r8d
    CLAMPB eax
    mov r10d, eax
    mov eax, r14d
    and eax, 255
    add eax, r8d
    CLAMPB eax
    mov r11d, eax
    mov eax, r14d
    shr eax, 24
    shl eax, 24
    shl r9d, 16
    shl r10d, 8
    or  eax, r9d
    or  eax, r10d
    or  eax, r11d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp gl_loop
gl_done:
    mov rcx, r12
    call xu_image_unref
    mov rax, rdi
    XLEAVE 0A0h
gl_free:
    mov rcx, r12
    call xu_image_unref
gl_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_glare ENDP

PUBLIC xu_ops_diffusion
xu_ops_diffusion PROC
    XENTER 0A0h
    test rcx, rcx
    jz  df_fail
    mov rbx, rcx
    mov r13d, edx                   ; 类型
    movsd qword ptr [rsp+40h], xmm0
    comisd xmm0, o_zero
    ja  df_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0A0h
df_go:
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+40h], xmm0 ; k
    mulsd xmm0, o_06b
    movsd qword ptr [rsp+48h], xmm0 ; k*0.6
    movsd xmm1, o_one
    subsd xmm1, xmm0
    movsd qword ptr [rsp+50h], xmm1 ; 1-k*0.6
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, dword ptr [rbx+IMG_H]
    cmp eax, ecx
    jle df_sh
    mov eax, ecx
df_sh:
    cvtsi2sd xmm0, eax
    divsd xmm0, o_120
    comisd xmm0, o_two
    jae df_sig
    movsd xmm0, o_two
df_sig:
    mov rcx, rbx
    call xu_ops_gaussian_blur
    test rax, rax
    jz  df_fail
    mov r12, rax
    ; 色偏
    movsd xmm0, o_one
    movsd xmm1, o_one
    movsd xmm2, o_one
    cmp r13d, 0
    jne df_t1
    movsd xmm0, o_105
    movsd xmm1, o_one
    movsd xmm2, o_094
    jmp df_tdone
df_t1:
    cmp r13d, 1
    jne df_t2
    movsd xmm0, o_102
    movsd xmm1, o_102
    movsd xmm2, o_102
    jmp df_tdone
df_t2:
    movsd xmm0, o_104
    movsd xmm1, o_098
    movsd xmm2, o_106
df_tdone:
    movsd qword ptr [rsp+58h], xmm0
    movsd qword ptr [rsp+60h], xmm1
    movsd qword ptr [rsp+68h], xmm2
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  df_free
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
df_loop:
    cmp esi, ebp
    jge df_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov rax, qword ptr [r12+IMG_PX]
    mov r15d, dword ptr [rax+rsi*4]
    ; 红
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [rsp+50h]
    mov eax, r15d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, qword ptr [rsp+48h]
    mulsd xmm1, qword ptr [rsp+58h]
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd qword ptr [rsp+70h], xmm0
    ; 绿
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [rsp+50h]
    mov eax, r15d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, qword ptr [rsp+48h]
    mulsd xmm1, qword ptr [rsp+60h]
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd qword ptr [rsp+78h], xmm0
    ; 蓝
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [rsp+50h]
    mov eax, r15d
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, qword ptr [rsp+48h]
    mulsd xmm1, qword ptr [rsp+68h]
    addsd xmm0, xmm1
    divsd xmm0, o_255
    movsd xmm2, xmm0
    movsd xmm0, qword ptr [rsp+70h]
    movsd xmm1, qword ptr [rsp+78h]
    call xu_pack_rgb
    mov edx, r14d
    shr edx, 24
    shl edx, 24
    or  eax, edx
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp df_loop
df_done:
    mov rcx, r12
    call xu_image_unref
    mov rax, rdi
    XLEAVE 0A0h
df_free:
    mov rcx, r12
    call xu_image_unref
df_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_diffusion ENDP

PUBLIC xu_ops_scene_latitude
xu_ops_scene_latitude PROC
    XENTER 0B0h
    test rcx, rcx
    jz  sc_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0
    movsd qword ptr [rsp+48h], xmm1
    movsd qword ptr [rsp+50h], xmm2
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  sc_go
    movq rax, xmm1
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  sc_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0B0h
sc_go:
    movsd xmm0, qword ptr [rsp+50h]
    comisd xmm0, o_one
    jae sc_m
    movsd xmm0, o_one
sc_m:
    movsd qword ptr [rsp+58h], xmm0 ; m
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  sc_fail
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
sc_loop:
    cmp esi, ebp
    jge sc_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov r15d, r14d
    shr r15d, 24
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, o_255
    movsd qword ptr [rsp+68h], xmm0
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, o_255
    movsd qword ptr [rsp+70h], xmm0
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, o_255
    movsd qword ptr [rsp+78h], xmm0
    movsd xmm0, qword ptr [rsp+68h]
    movsd xmm1, qword ptr [rsp+70h]
    movsd xmm2, qword ptr [rsp+78h]
    call xu_luma_frac
    movsd qword ptr [rsp+80h], xmm0 ; luma
    movsd qword ptr [rsp+88h], xmm0 ; mapped
    ; 高光压缩
    movsd xmm1, qword ptr [rsp+40h]
    comisd xmm1, o_zero
    jbe sc_shadow
    comisd xmm0, o_half
    jbe sc_shadow
    subsd xmm0, o_half
    divsd xmm0, o_half
    movsd qword ptr [rsp+90h], xmm0 ; base
    movsd xmm1, qword ptr [rsp+40h]
    mulsd xmm1, o_025
    addsd xmm1, o_one
    movsd xmm2, o_one
    divsd xmm2, xmm1
    movsd qword ptr [rsp+98h], xmm2 ; exp
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+98h]
    call xu_pow
    mulsd xmm0, o_half
    addsd xmm0, o_half
    movsd qword ptr [rsp+88h], xmm0
sc_shadow:
    movsd xmm1, qword ptr [rsp+48h]
    comisd xmm1, o_zero
    jbe sc_ratio
    movsd xmm0, qword ptr [rsp+80h]
    comisd xmm0, o_half
    jae sc_ratio
    movsd xmm1, o_half
    subsd xmm1, xmm0
    divsd xmm1, o_half
    movsd qword ptr [rsp+90h], xmm1
    movsd xmm2, qword ptr [rsp+48h]
    mulsd xmm2, o_025
    addsd xmm2, o_one
    movsd qword ptr [rsp+98h], xmm2
    movsd xmm0, qword ptr [rsp+90h]
    movsd xmm1, qword ptr [rsp+98h]
    call xu_pow
    movsd xmm1, o_half
    subsd xmm1, xmm0
    movsd qword ptr [rsp+88h], xmm1
sc_ratio:
    movsd xmm0, qword ptr [rsp+80h]
    comisd xmm0, o_000001
    ja  sc_r1
    movsd xmm0, o_one
    jmp sc_r2
sc_r1:
    movsd xmm1, qword ptr [rsp+88h]
    divsd xmm1, xmm0
    movapd xmm0, xmm1
sc_r2:
    subsd xmm0, o_one
    divsd xmm0, qword ptr [rsp+58h]
    addsd xmm0, o_one
    movsd qword ptr [rsp+0A0h], xmm0 ; scaled
    movsd xmm0, qword ptr [rsp+68h]
    mulsd xmm0, qword ptr [rsp+0A0h]
    movsd xmm1, qword ptr [rsp+70h]
    mulsd xmm1, qword ptr [rsp+0A0h]
    movsd xmm2, qword ptr [rsp+78h]
    mulsd xmm2, qword ptr [rsp+0A0h]
    call xu_pack_rgb
    shl r15d, 24
    or  eax, r15d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp sc_loop
sc_done:
    mov rax, rdi
    XLEAVE 0B0h
sc_fail:
    xor eax, eax
    XLEAVE 0B0h
xu_ops_scene_latitude ENDP

PUBLIC xu_ops_contrast_mask
xu_ops_contrast_mask PROC
    XENTER 0A0h
    test rcx, rcx
    jz  cm_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0
    movsd qword ptr [rsp+48h], xmm1
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  cm_go
    movq rax, xmm1
    and rax, rcx
    movq xmm3, rax
    comisd xmm3, o_zero
    ja  cm_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0A0h
cm_go:
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, dword ptr [rbx+IMG_H]
    cmp eax, ecx
    jle cm_sh
    mov eax, ecx
cm_sh:
    xor edx, edx
    mov ecx, 18
    div ecx
    cmp eax, 8
    jge cm_big
    mov eax, 8
cm_big:
    cvtsi2sd xmm0, eax
    mov rcx, rbx
    call xu_ops_gaussian_blur
    test rax, rax
    jz  cm_fail
    mov r12, rax
    movsd xmm0, qword ptr [rsp+40h]
    divsd xmm0, o_100
    movsd qword ptr [rsp+40h], xmm0
    movsd xmm0, qword ptr [rsp+48h]
    divsd xmm0, o_100
    movsd qword ptr [rsp+48h], xmm0
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  cm_free
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
cm_loop:
    cmp esi, ebp
    jge cm_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov rax, qword ptr [r12+IMG_PX]
    mov r15d, dword ptr [rax+rsi*4]
    mov ecx, r15d
    shr ecx, 16
    and ecx, 255
    mov edx, r15d
    shr edx, 8
    and edx, 255
    mov r8d, r15d
    and r8d, 255
    call xu_luma
    divsd xmm0, o_255
    movsd xmm1, o_half
    movsd xmm2, o_one
    call xu_smoothstep
    movsd qword ptr [rsp+50h], xmm0 ; highMask
    movsd xmm1, o_one
    subsd xmm1, xmm0                ; 1-mask
    movsd xmm2, qword ptr [rsp+40h]
    mulsd xmm2, xmm0
    mulsd xmm2, o_55                ; hi*mask*55
    movsd xmm3, qword ptr [rsp+48h]
    mulsd xmm3, xmm1
    mulsd xmm3, o_55
    addsd xmm2, xmm3
    movsd qword ptr [rsp+58h], xmm2 ; delta
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    addsd xmm0, xmm2
    divsd xmm0, o_255
    movsd qword ptr [rsp+60h], xmm0
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    addsd xmm0, xmm2
    divsd xmm0, o_255
    movsd qword ptr [rsp+68h], xmm0
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    addsd xmm0, xmm2
    divsd xmm0, o_255
    movsd xmm2, xmm0
    movsd xmm0, qword ptr [rsp+60h]
    movsd xmm1, qword ptr [rsp+68h]
    call xu_pack_rgb
    mov edx, r14d
    shr edx, 24
    shl edx, 24
    or  eax, edx
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp cm_loop
cm_done:
    mov rcx, r12
    call xu_image_unref
    mov rax, rdi
    XLEAVE 0A0h
cm_free:
    mov rcx, r12
    call xu_image_unref
cm_fail:
    xor eax, eax
    XLEAVE 0A0h
xu_ops_contrast_mask ENDP

PUBLIC xu_ops_film_grain
xu_ops_film_grain PROC
    XENTER 0C0h
    test rcx, rcx
    jz  fg_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0 ; amount
    movsd qword ptr [rsp+48h], xmm1 ; size
    movsd qword ptr [rsp+50h], xmm2 ; roughness
    movsd qword ptr [rsp+58h], xmm3 ; colorRatio
    comisd xmm0, o_zero
    ja  fg_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0C0h
fg_go:
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    mulsd xmm0, o_042
    movsd qword ptr [rsp+60h], xmm0 ; k
    movsd xmm0, qword ptr [rsp+48h]
    maxsd xmm0, o_half
    minsd xmm0, o_4
    mulsd xmm0, o_1p5
    call xu_round_i
    cmp eax, 1
    jge fg_st
    mov eax, 1
fg_st:
    mov r14d, eax                   ; step
    movsd xmm0, qword ptr [rsp+50h]
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+68h], xmm0 ; rough
    movsd xmm0, qword ptr [rsp+58h]
    divsd xmm0, o_100
    maxsd xmm0, o_zero
    minsd xmm0, o_one
    movsd qword ptr [rsp+70h], xmm0 ; color
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  fg_fail
    mov rdi, rax
    xor esi, esi                    ; y
fg_y:
    cmp esi, dword ptr [rbx+IMG_H]
    jge fg_done
    xor ebp, ebp                    ; x
fg_x:
    cmp ebp, dword ptr [rbx+IMG_W]
    jge fg_yn
    mov rax, qword ptr [rdi+IMG_PX]
    mov r15d, dword ptr [rax+rsi*4]
    mov ecx, r15d
    shr ecx, 16
    and ecx, 255
    mov edx, r15d
    shr edx, 8
    and edx, 255
    mov r8d, r15d
    and r8d, 255
    call xu_luma
    divsd xmm0, o_255               ; luma
    movsd qword ptr [rsp+80h], xmm0
    subsd xmm0, o_half
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm1, rax
    mulsd xmm1, o_two               ; |luma-0.5|*2
    movsd xmm2, o_one
    subsd xmm2, xmm1
    mulsd xmm2, o_065
    addsd xmm2, o_035               ; weight
    movsd qword ptr [rsp+88h], xmm2
    ; ix, iy
    mov eax, ebp
    xor edx, edx
    div r14d
    mov dword ptr [rsp+90h], eax
    mov eax, esi
    xor edx, edx
    div r14d
    mov dword ptr [rsp+94h], eax
    ; n0
    mov ecx, dword ptr [rsp+90h]
    mov edx, dword ptr [rsp+94h]
    mov r8d, 1337
    call xu_noise_hash
    movsd qword ptr [rsp+98h], xmm0
    ; n1
    mov ecx, dword ptr [rsp+90h]
    mov edx, dword ptr [rsp+94h]
    mov r8d, 7331
    call xu_noise_hash
    movsd qword ptr [rsp+0A0h], xmm0
    ; n2
    mov ecx, dword ptr [rsp+90h]
    mov edx, dword ptr [rsp+94h]
    mov r8d, 4242
    call xu_noise_hash
    movsd qword ptr [rsp+0A8h], xmm0
    ; mono = n0*k*weight*(1-rough*0.3)
    movsd xmm0, qword ptr [rsp+98h]
    mulsd xmm0, qword ptr [rsp+60h]
    mulsd xmm0, qword ptr [rsp+88h]
    movsd xmm1, qword ptr [rsp+68h]
    mulsd xmm1, o_030
    movsd xmm2, o_one
    subsd xmm2, xmm1
    mulsd xmm0, xmm2
    movsd qword ptr [rsp+0B0h], xmm0 ; mono
    ; cr
    movsd xmm0, qword ptr [rsp+0A0h]
    mulsd xmm0, qword ptr [rsp+60h]
    mulsd xmm0, qword ptr [rsp+88h]
    subsd xmm0, qword ptr [rsp+0B0h]
    mulsd xmm0, qword ptr [rsp+70h]
    addsd xmm0, qword ptr [rsp+0B0h]
    movsd qword ptr [rsp+0B8h], xmm0
    ; cg
    movsd xmm0, qword ptr [rsp+0A8h]
    mulsd xmm0, qword ptr [rsp+60h]
    mulsd xmm0, qword ptr [rsp+88h]
    subsd xmm0, qword ptr [rsp+0B0h]
    mulsd xmm0, qword ptr [rsp+70h]
    addsd xmm0, qword ptr [rsp+0B0h]
    movsd qword ptr [rsp+0C0h], xmm0
    ; cb
    movsd xmm0, qword ptr [rsp+98h]
    mulsd xmm0, qword ptr [rsp+60h]
    mulsd xmm0, qword ptr [rsp+88h]
    subsd xmm0, qword ptr [rsp+0B0h]
    mulsd xmm0, qword ptr [rsp+70h]
    addsd xmm0, qword ptr [rsp+0B0h]
    movsd qword ptr [rsp+0C8h], xmm0
    ; 加回原图
    mov eax, r15d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    addsd xmm0, qword ptr [rsp+0B8h]
    cvttsd2si r8d, xmm0
    CLAMPB r8d
    mov eax, r15d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    addsd xmm0, qword ptr [rsp+0C0h]
    cvttsd2si r9d, xmm0
    CLAMPB r9d
    mov eax, r15d
    and eax, 255
    cvtsi2sd xmm0, eax
    addsd xmm0, qword ptr [rsp+0C8h]
    cvttsd2si r10d, xmm0
    CLAMPB r10d
    mov eax, r15d
    shr eax, 24
    shl eax, 24
    shl r8d, 16
    shl r9d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc ebp
    jmp fg_x
fg_yn:
    inc esi
    jmp fg_y
fg_done:
    mov rax, rdi
    XLEAVE 0C0h
fg_fail:
    xor eax, eax
    XLEAVE 0C0h
xu_ops_film_grain ENDP

; =============================================================================
; 内嵌数据：浮雕核与 Sobel 核
; =============================================================================
.data
align 8
k_emboss REAL8 -2.0,-1.0,0.0,-1.0,1.0,1.0,0.0,1.0,2.0
kx9      dd -1,0,1,-2,0,2,-1,0,1
ky9      dd -1,-2,-1,0,0,0,1,2,1

END

