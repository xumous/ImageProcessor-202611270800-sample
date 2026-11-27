; =============================================================================
; xu_ops_color.asm —— 颜色分区、统计、色彩空间、人脸定位、水印
; 作者：徐某
; 颜色分区按 HSV 环切 45 度；分离色调与三色调平衡按亮度权重叠加；
; 人脸定位是纯手写肤色连通域，不依赖任何模型；文字水印借 GDI+ 画到透明层，
; 再用我们自己的 alpha 混合合回主图，保证导出与预览完全一致。
; =============================================================================
option casemap:none
include xu_defs.inc

EXTERN xu_image_new:PROC
EXTERN xu_image_clone:PROC
EXTERN xu_image_unref:PROC
EXTERN xu_image_get:PROC
EXTERN xu_image_sample:PROC
EXTERN xu_image_resample:PROC
EXTERN xu_image_blend:PROC
EXTERN xu_image_from_file:PROC
EXTERN xu_malloc:PROC
EXTERN xu_calloc:PROC
EXTERN xu_free:PROC
EXTERN xu_sqrt:PROC
EXTERN xu_log:PROC
EXTERN xu_exp:PROC
EXTERN xu_pow:PROC
EXTERN xu_round_i:PROC
EXTERN xu_clamp_i:PROC
EXTERN xu_imin:PROC
EXTERN xu_imax:PROC
EXTERN xu_unit_to_byte:PROC
EXTERN xu_srgb_to_linear:PROC
EXTERN xu_linear_to_srgb:PROC
EXTERN xu_smoothstep:PROC
EXTERN xu_hsv_to_rgb:PROC
EXTERN xu_rgb_to_hsv:PROC
EXTERN xu_luma:PROC
EXTERN xu_wcscpy:PROC
EXTERN xu_wcslen:PROC
EXTERN xu_wcsicmp:PROC
EXTERN xu_file_exists:PROC
EXTERN xu_memset:PROC

EXTERN GdipCreateBitmapFromScan0:PROC
EXTERN GdipGetImageGraphicsContext:PROC
EXTERN GdipSetSmoothingMode:PROC
EXTERN GdipSetTextRenderingHint:PROC
EXTERN GdipSetCompositingMode:PROC
EXTERN GdipCreateFontFamilyFromName:PROC
EXTERN GdipCreateFont:PROC
EXTERN GdipCreateSolidFill:PROC
EXTERN GdipCreateStringFormat:PROC
EXTERN GdipMeasureString:PROC
EXTERN GdipDrawString:PROC
EXTERN GdipSaveGraphics:PROC
EXTERN GdipRestoreGraphics:PROC
EXTERN GdipTranslateWorldTransform:PROC
EXTERN GdipRotateWorldTransform:PROC
EXTERN GdipDeleteStringFormat:PROC
EXTERN GdipDeleteBrush:PROC
EXTERN GdipDeleteFont:PROC
EXTERN GdipDeleteFontFamily:PROC
EXTERN GdipDeleteGraphics:PROC
EXTERN GdipDisposeImage:PROC
includelib gdiplus.lib

.const
align 8
k_zero      REAL8 0.0
k_one       REAL8 1.0
k_half      REAL8 0.5
k_two       REAL8 2.0
k_three     REAL8 3.0
k_255       REAL8 255.0
k_360       REAL8 360.0
k_180       REAL8 180.0
k_45        REAL8 45.0
k_22p5      REAL8 22.5
k_30        REAL8 30.0
k_100       REAL8 100.0
k_200       REAL8 200.0
k_045       REAL8 0.45
k_035       REAL8 0.35
k_012       REAL8 1.2
k_025       REAL8 0.25
k_005       REAL8 0.05
k_095       REAL8 0.95
k_001       REAL8 0.001
k_0001      REAL8 0.0001
k_320       REAL8 320.0
k_240       REAL8 240.0
k_20        REAL8 20.0
k_240v      REAL8 240.0
k_046       REAL8 0.46
k_03        REAL8 0.3
k_04        REAL8 0.4
k_25        REAL8 2.5
k_220       REAL8 220.0
k_045h      REAL8 0.45
k_13        REAL8 1.3
k_07        REAL8 0.7
k_018       REAL8 0.18
k_1024      REAL8 1024.0
k_1025      REAL8 1025.0
k_4096      REAL8 4096.0
k_4097      REAL8 4097.0
k_inv24     REAL8 0.41666666666666666667
k_0183      REAL8 0.18333333333333333333
; 色彩空间矩阵（行优先，sRGB→XYZ 与各目标→XYZ）
m_srgb      REAL8 0.4124564,0.3575761,0.1804375, 0.2126729,0.7151522,0.0721750, 0.0193339,0.1191920,0.9503041
m_adobe     REAL8 0.5767309,0.1855540,0.1881852, 0.2973769,0.6273491,0.0752741, 0.0270343,0.0706872,0.9911085
m_prophoto  REAL8 0.7976749,0.1351917,0.0313534, 0.2880402,0.7118741,0.0000857, 0.0,0.0,0.8252100
m_p3        REAL8 0.4865709,0.2656677,0.1982173, 0.2289746,0.6917385,0.0792869, 0.0,0.0451134,1.0439444
m_rec2020   REAL8 0.6369580,0.1446169,0.1688810, 0.2627002,0.6779981,0.0593017, 0.0,0.0280727,1.0609851
s_srgb      dw 's','R','G','B',0
s_adobe     dw 'A','d','o','b','e','R','G','B',0
s_prophoto  dw 'P','r','o','P','h','o','t','o',0
s_prophoto2 dw 'P','r','o','P','h','o','t','o',' ','R','G','B',0
s_p3        dw 'D','i','s','p','l','a','y','P','3',0
s_p32       dw 'P','3',0
s_rec2020   dw 'R','e','c','2','0','2','0',0
s_rec2020b  dw 'B','T','.','2','0','2','0',0
s_arial     dw 'A','r','i','a','l',0
s_yahei     dw 'M','i','c','r','o','s','o','f','t',' ','Y','a','H','e','i',0
s_zerow     dw 0

.code

; 宏：钳制到 0..255
CLAMPB2 MACRO reg:REQ
    LOCAL c1, c2
    cmp reg, 0
    jge c1
    xor reg, reg
c1:
    cmp reg, 255
    jle c2
    mov reg, 255
c2:
ENDM

; 宏：钳制到 0..7（HSL 色区）
CLAMPBAND MACRO reg:REQ
    LOCAL c1, c2
    cmp reg, 0
    jge c1
    xor reg, reg
c1:
    cmp reg, 7
    jle c2
    mov reg, 7
c2:
ENDM

; =============================================================================
; 八色区 HSL
; =============================================================================
PUBLIC xu_ops_hsl_bands
xu_ops_hsl_bands PROC
    XENTER 0C0h
    test rcx, rcx
    jz  hb_fail
    mov rbx, rcx
    mov qword ptr [rsp+40h], rdx    ; hue 数组
    mov qword ptr [rsp+48h], r8     ; sat 数组
    mov qword ptr [rsp+50h], r9     ; lum 数组
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  hb_fail
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
hb_loop:
    cmp esi, ebp
    jge hb_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov r15d, r14d
    shr r15d, 24
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, k_255
    movsd qword ptr [rsp+58h], xmm0
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    divsd xmm1, k_255
    movsd qword ptr [rsp+60h], xmm1
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm2, eax
    divsd xmm2, k_255
    movsd qword ptr [rsp+68h], xmm2
    lea rcx, [rsp+70h]              ; h
    lea rdx, [rsp+78h]              ; s
    lea r8, [rsp+80h]               ; v
    call xu_rgb_to_hsv
    movsd xmm0, qword ptr [rsp+70h]
    divsd xmm0, k_45
    cvttsd2si eax, xmm0
    CLAMPBAND eax
    mov r10d, eax                   ; band
    ; center=band*45+22.5
    cvtsi2sd xmm1, r10d
    mulsd xmm1, k_45
    addsd xmm1, k_22p5
    movsd xmm0, qword ptr [rsp+70h]
    subsd xmm0, xmm1
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm0, rax                  ; distance
    comisd xmm0, k_180
    jbe hb_d1
    movsd xmm1, k_360
    subsd xmm1, xmm0
    movapd xmm0, xmm1
hb_d1:
    divsd xmm0, k_30
    movsd xmm1, k_one
    subsd xmm1, xmm0                ; weight
    maxsd xmm1, k_zero
    movsd qword ptr [rsp+88h], xmm1
    comisd xmm1, k_zero
    jbe hb_pack
    ; 色相
    mov rax, qword ptr [rsp+40h]
    movsd xmm2, qword ptr [rax+r10*8]
    mulsd xmm2, k_03
    mulsd xmm2, xmm1
    movsd xmm0, qword ptr [rsp+70h]
    addsd xmm0, xmm2
    addsd xmm0, k_360
    ; fmod 360
    movsd xmm1, k_360
    divsd xmm0, xmm1
    cvttsd2si eax, xmm0
    cvtsi2sd xmm1, eax
    mulsd xmm1, k_360
    movsd xmm0, qword ptr [rsp+70h]
    mov rax, qword ptr [rsp+40h]
    movsd xmm2, qword ptr [rax+r10*8]
    mulsd xmm2, k_03
    mulsd xmm2, qword ptr [rsp+88h]
    addsd xmm0, xmm2
    addsd xmm0, k_360
    subsd xmm0, xmm1
    movsd qword ptr [rsp+70h], xmm0
    ; 饱和
    mov rax, qword ptr [rsp+48h]
    movsd xmm1, qword ptr [rax+r10*8]
    divsd xmm1, k_100
    mulsd xmm1, qword ptr [rsp+88h]
    addsd xmm1, k_one
    movsd xmm0, qword ptr [rsp+78h]
    mulsd xmm0, xmm1
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    movsd qword ptr [rsp+78h], xmm0
    ; 明度
    mov rax, qword ptr [rsp+50h]
    movsd xmm1, qword ptr [rax+r10*8]
    divsd xmm1, k_100
    mulsd xmm1, qword ptr [rsp+88h]
    addsd xmm1, k_one
    movsd xmm0, qword ptr [rsp+80h]
    mulsd xmm0, xmm1
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    movsd qword ptr [rsp+80h], xmm0
    ; 转回 RGB
    movsd xmm0, qword ptr [rsp+70h]
    movsd xmm1, qword ptr [rsp+78h]
    movsd xmm2, qword ptr [rsp+80h]
    lea rcx, [rsp+58h]
    lea rdx, [rsp+60h]
    lea r8, [rsp+68h]
    call xu_hsv_to_rgb
hb_pack:
    movsd xmm0, qword ptr [rsp+58h]
    movsd xmm1, qword ptr [rsp+60h]
    movsd xmm2, qword ptr [rsp+68h]
    call xu_pack3
    shl r15d, 24
    or  eax, r15d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp hb_loop
hb_done:
    mov rax, rdi
    XLEAVE 0C0h
hb_fail:
    xor eax, eax
    XLEAVE 0C0h
xu_ops_hsl_bands ENDP

; 内部：三通道打包（xmm0,1,2 -> eax）
xu_pack3 PROC
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    mulsd xmm0, k_255
    addsd xmm0, k_half
    cvttsd2si eax, xmm0
    CLAMPB2 eax
    maxsd xmm1, k_zero
    minsd xmm1, k_one
    mulsd xmm1, k_255
    addsd xmm1, k_half
    cvttsd2si ecx, xmm1
    CLAMPB2 ecx
    maxsd xmm2, k_zero
    minsd xmm2, k_one
    mulsd xmm2, k_255
    addsd xmm2, k_half
    cvttsd2si edx, xmm2
    CLAMPB2 edx
    shl eax, 16
    shl ecx, 8
    or  eax, ecx
    or  eax, edx
    ret
xu_pack3 ENDP

; =============================================================================
; 分离色调 / 颜色平衡
; =============================================================================
PUBLIC xu_ops_split_tone
xu_ops_split_tone PROC
    XENTER 0C0h
    test rcx, rcx
    jz  st_fail
    mov rbx, rcx
    movsd qword ptr [rsp+40h], xmm0 ; shHue
    movsd qword ptr [rsp+48h], xmm1 ; shSat
    movsd qword ptr [rsp+50h], xmm2 ; hiHue
    movsd qword ptr [rsp+58h], xmm3 ; hiSat
    movsd qword ptr [rsp+60h], xmm4 ; balance
    comisd xmm1, k_zero
    ja  st_go
    comisd xmm3, k_zero
    ja  st_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 0C0h
st_go:
    ; 阴影色
    movsd xmm0, qword ptr [rsp+40h]
    movsd xmm1, k_one
    movsd xmm2, k_one
    lea rcx, [rsp+68h]
    lea rdx, [rsp+70h]
    lea r8, [rsp+78h]
    call xu_hsv_to_rgb
    ; 高光色
    movsd xmm0, qword ptr [rsp+50h]
    movsd xmm1, k_one
    movsd xmm2, k_one
    lea rcx, [rsp+80h]
    lea rdx, [rsp+88h]
    lea r8, [rsp+90h]
    call xu_hsv_to_rgb
    ; split=clamp(0.5+balance/200)
    movsd xmm0, qword ptr [rsp+60h]
    divsd xmm0, k_200
    addsd xmm0, k_half
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    movsd qword ptr [rsp+98h], xmm0 ; split
    movsd xmm0, qword ptr [rsp+48h]
    divsd xmm0, k_100
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    mulsd xmm0, k_035
    movsd qword ptr [rsp+0A0h], xmm0 ; sAmount
    movsd xmm0, qword ptr [rsp+58h]
    divsd xmm0, k_100
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    mulsd xmm0, k_035
    movsd qword ptr [rsp+0A8h], xmm0 ; hAmount
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  st_fail
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
st_loop:
    cmp esi, ebp
    jge st_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov r15d, r14d
    shr r15d, 24
    mov ecx, r14d
    shr ecx, 16
    and ecx, 255
    mov edx, r14d
    shr edx, 8
    and edx, 255
    mov r8d, r14d
    and r8d, 255
    call xu_luma
    divsd xmm0, k_255               ; luma
    movsd qword ptr [rsp+0B0h], xmm0
    ; shadowMask=(1-smoothstep(0,split,luma))*sAmount
    movsd xmm1, qword ptr [rsp+98h]
    xorpd xmm2, xmm2
    movapd xmm2, xmm1
    movsd xmm1, k_zero
    ; 参数：xmm0=x=luma, xmm1=e0=0, xmm2=e1=split
    call xu_smoothstep
    movsd xmm1, k_one
    subsd xmm1, xmm0
    mulsd xmm1, qword ptr [rsp+0A0h]
    movsd qword ptr [rsp+0B8h], xmm1 ; shadowMask
    ; highMask=smoothstep(split,1,luma)*hAmount
    movsd xmm0, qword ptr [rsp+0B0h]
    movsd xmm1, qword ptr [rsp+98h]
    movsd xmm2, k_one
    call xu_smoothstep
    mulsd xmm0, qword ptr [rsp+0A8h]
    movsd qword ptr [rsp+0C0h], xmm0 ; highMask
    ; 混合
    movsd xmm4, k_one
    subsd xmm4, qword ptr [rsp+0B8h]
    subsd xmm4, qword ptr [rsp+0C0h]
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm4
    movsd xmm1, qword ptr [rsp+68h]
    mulsd xmm1, k_255
    mulsd xmm1, qword ptr [rsp+0B8h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+80h]
    mulsd xmm1, k_255
    mulsd xmm1, qword ptr [rsp+0C0h]
    addsd xmm0, xmm1
    cvttsd2si r8d, xmm0
    CLAMPB2 r8d
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm4
    movsd xmm1, qword ptr [rsp+70h]
    mulsd xmm1, k_255
    mulsd xmm1, qword ptr [rsp+0B8h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+88h]
    mulsd xmm1, k_255
    mulsd xmm1, qword ptr [rsp+0C0h]
    addsd xmm0, xmm1
    cvttsd2si r9d, xmm0
    CLAMPB2 r9d
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm4
    movsd xmm1, qword ptr [rsp+78h]
    mulsd xmm1, k_255
    mulsd xmm1, qword ptr [rsp+0B8h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+90h]
    mulsd xmm1, k_255
    mulsd xmm1, qword ptr [rsp+0C0h]
    addsd xmm0, xmm1
    cvttsd2si r10d, xmm0
    CLAMPB2 r10d
    mov eax, r15d
    shl eax, 24
    shl r8d, 16
    shl r9d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp st_loop
st_done:
    mov rax, rdi
    XLEAVE 0C0h
st_fail:
    xor eax, eax
    XLEAVE 0C0h
xu_ops_split_tone ENDP

PUBLIC xu_ops_color_balance
xu_ops_color_balance PROC
    XENTER 0B0h
    test rcx, rcx
    jz  cb_fail
    mov rbx, rcx
    mov qword ptr [rsp+40h], rdx
    mov qword ptr [rsp+48h], r8
    mov qword ptr [rsp+50h], r9
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  cb_fail
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
cb_loop:
    cmp esi, ebp
    jge cb_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov r15d, r14d
    shr r15d, 24
    mov ecx, r14d
    shr ecx, 16
    and ecx, 255
    mov edx, r14d
    shr edx, 8
    and edx, 255
    mov r8d, r14d
    and r8d, 255
    call xu_luma
    divsd xmm0, k_255               ; luma
    movsd qword ptr [rsp+58h], xmm0
    ; sw=(1-luma)^2
    movsd xmm1, k_one
    subsd xmm1, xmm0
    mulsd xmm1, xmm1
    movsd qword ptr [rsp+60h], xmm1
    ; mw=1-|luma-0.5|*2
    subsd xmm0, k_half
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm0, rax
    mulsd xmm0, k_two
    movsd xmm1, k_one
    subsd xmm1, xmm0
    movsd qword ptr [rsp+68h], xmm1
    ; hw=luma^2
    movsd xmm0, qword ptr [rsp+58h]
    mulsd xmm0, xmm0
    movsd qword ptr [rsp+70h], xmm0
    ; 红
    mov rdx, qword ptr [rsp+40h]
    movsd xmm0, qword ptr [rdx]
    mulsd xmm0, qword ptr [rsp+60h]
    mov rdx, qword ptr [rsp+48h]
    movsd xmm1, qword ptr [rdx]
    mulsd xmm1, qword ptr [rsp+68h]
    addsd xmm0, xmm1
    mov rdx, qword ptr [rsp+50h]
    movsd xmm1, qword ptr [rdx]
    mulsd xmm1, qword ptr [rsp+70h]
    addsd xmm0, xmm1
    mulsd xmm0, k_012
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    divsd xmm0, k_255
    movsd qword ptr [rsp+78h], xmm0
    ; 绿
    mov rdx, qword ptr [rsp+40h]
    movsd xmm0, qword ptr [rdx+8]
    mulsd xmm0, qword ptr [rsp+60h]
    mov rdx, qword ptr [rsp+48h]
    movsd xmm1, qword ptr [rdx+8]
    mulsd xmm1, qword ptr [rsp+68h]
    addsd xmm0, xmm1
    mov rdx, qword ptr [rsp+50h]
    movsd xmm1, qword ptr [rdx+8]
    mulsd xmm1, qword ptr [rsp+70h]
    addsd xmm0, xmm1
    mulsd xmm0, k_012
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    divsd xmm0, k_255
    movsd qword ptr [rsp+80h], xmm0
    ; 蓝
    mov rdx, qword ptr [rsp+40h]
    movsd xmm0, qword ptr [rdx+16]
    mulsd xmm0, qword ptr [rsp+60h]
    mov rdx, qword ptr [rsp+48h]
    movsd xmm1, qword ptr [rdx+16]
    mulsd xmm1, qword ptr [rsp+68h]
    addsd xmm0, xmm1
    mov rdx, qword ptr [rsp+50h]
    movsd xmm1, qword ptr [rdx+16]
    mulsd xmm1, qword ptr [rsp+70h]
    addsd xmm0, xmm1
    mulsd xmm0, k_012
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    divsd xmm0, k_255
    movsd xmm2, xmm0
    movsd xmm0, qword ptr [rsp+78h]
    movsd xmm1, qword ptr [rsp+80h]
    call xu_pack3
    shl r15d, 24
    or  eax, r15d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp cb_loop
cb_done:
    mov rax, rdi
    XLEAVE 0B0h
cb_fail:
    xor eax, eax
    XLEAVE 0B0h
xu_ops_color_balance ENDP

; =============================================================================
; 统计
; =============================================================================
PUBLIC xu_ops_estimate_gray_world
xu_ops_estimate_gray_world PROC
    XENTER 60h
    mov r12, rdx
    mov r13, r8
    mov r14, r9
    test r12, r12
    jz  gw_g1
    movsd xmm0, k_one
    movsd qword ptr [r12], xmm0
gw_g1:
    test r13, r13
    jz  gw_g2
    movsd xmm0, k_one
    movsd qword ptr [r13], xmm0
gw_g2:
    test r14, r14
    jz  gw_g3
    movsd xmm0, k_one
    movsd qword ptr [r14], xmm0
gw_g3:
    test rcx, rcx
    jz  gw_done
    mov rbx, rcx
    mov eax, dword ptr [rbx+IMG_W]
    xor edx, edx
    mov ecx, 320
    div ecx
    test eax, eax
    jnz gw_sx
    mov eax, 1
gw_sx:
    mov dword ptr [rsp+40h], eax    ; stepX
    mov eax, dword ptr [rbx+IMG_H]
    xor edx, edx
    mov ecx, 240
    div ecx
    test eax, eax
    jnz gw_sy
    mov eax, 1
gw_sy:
    mov dword ptr [rsp+44h], eax    ; stepY
    mov qword ptr [rsp+48h], 0      ; sumR
    mov qword ptr [rsp+50h], 0      ; sumG
    mov qword ptr [rsp+58h], 0      ; sumB
    mov qword ptr [rsp+60h], 0      ; count
    xor esi, esi                    ; y
gw_y:
    cmp esi, dword ptr [rbx+IMG_H]
    jge gw_calc
    xor edi, edi
gw_x:
    cmp edi, dword ptr [rbx+IMG_W]
    jge gw_yn
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    mov edx, eax
    shr edx, 8
    and edx, 255
    mov r8d, eax
    and r8d, 255
    ; luma
    cvtsi2sd xmm0, ecx
    mulsd xmm0, k_lr
    cvtsi2sd xmm1, edx
    mulsd xmm1, k_lg
    addsd xmm0, xmm1
    cvtsi2sd xmm1, r8d
    mulsd xmm1, k_lb
    addsd xmm0, xmm1
    cvttsd2si r9d, xmm0
    cmp r9d, 20
    jl  gw_next
    cmp r9d, 240
    jg  gw_next
    add qword ptr [rsp+48h], rcx
    add qword ptr [rsp+50h], rdx
    add qword ptr [rsp+58h], r8
    inc qword ptr [rsp+60h]
gw_next:
    add edi, dword ptr [rsp+40h]
    jmp gw_x
gw_yn:
    add esi, dword ptr [rsp+44h]
    jmp gw_y
gw_calc:
    mov rcx, qword ptr [rsp+60h]
    test rcx, rcx
    jnz gw_have
    mov eax, 128
    jmp gw_avg_done
gw_have:
    mov rax, qword ptr [rsp+48h]
    xor edx, edx
    div rcx
    mov r8d, eax                    ; avgR
    mov rax, qword ptr [rsp+50h]
    xor edx, edx
    div rcx
    mov r9d, eax                    ; avgG
    mov rax, qword ptr [rsp+58h]
    xor edx, edx
    div rcx
    mov r10d, eax                   ; avgB
    ; gray=(avgR+avgG+avgB)/3
    mov eax, r8d
    add eax, r9d
    add eax, r10d
    xor edx, edx
    mov ecx, 3
    div ecx
    mov r11d, eax                   ; gray
    ; 增益
    mov eax, r8d
    test eax, eax
    jg  gw_g4
    mov eax, 1
gw_g4:
    cvtsi2sd xmm0, r11d
    cvtsi2sd xmm1, eax
    divsd xmm0, xmm1
    maxsd xmm0, k_04
    minsd xmm0, k_25
    test r12, r12
    jz  gw_g5
    movsd qword ptr [r12], xmm0
gw_g5:
    mov eax, r9d
    test eax, eax
    jg  gw_g6
    mov eax, 1
gw_g6:
    cvtsi2sd xmm0, r11d
    cvtsi2sd xmm1, eax
    divsd xmm0, xmm1
    maxsd xmm0, k_04
    minsd xmm0, k_25
    test r13, r13
    jz  gw_g7
    movsd qword ptr [r13], xmm0
gw_g7:
    mov eax, r10d
    test eax, eax
    jg  gw_g8
    mov eax, 1
gw_g8:
    cvtsi2sd xmm0, r11d
    cvtsi2sd xmm1, eax
    divsd xmm0, xmm1
    maxsd xmm0, k_04
    minsd xmm0, k_25
    test r14, r14
    jz  gw_done
    movsd qword ptr [r14], xmm0
gw_avg_done:
gw_done:
    XLEAVE 60h
xu_ops_estimate_gray_world ENDP

.data
k_lr REAL8 0.2126
k_lg REAL8 0.7152
k_lb REAL8 0.0722

.code

; double xu_ops_auto_exposure_ev(const XuImage* src)
PUBLIC xu_ops_auto_exposure_ev
xu_ops_auto_exposure_ev PROC
    XENTER 480h
    test rcx, rcx
    jz  ae_null
    mov rbx, rcx
    lea rdi, [rsp+40h]
    xor eax, eax
    mov ecx, 1024
    xor edx, edx
ae_zloop:
    mov byte ptr [rdi], 0
    inc rdi
    dec ecx
    jnz ae_zloop
ae_afterzero:
    mov eax, dword ptr [rbx+IMG_W]
    xor edx, edx
    mov ecx, 400
    div ecx
    test eax, eax
    jnz ae_sx
    mov eax, 1
ae_sx:
    mov dword ptr [rsp+0F0h], eax
    mov eax, dword ptr [rbx+IMG_H]
    xor edx, edx
    mov ecx, 300
    div ecx
    test eax, eax
    jnz ae_sy
    mov eax, 1
ae_sy:
    mov dword ptr [rsp+0F4h], eax
    xor r15, r15                    ; total
    xor esi, esi
ae_y:
    cmp esi, dword ptr [rbx+IMG_H]
    jge ae_med
    xor edi, edi
ae_x:
    cmp edi, dword ptr [rbx+IMG_W]
    jge ae_yn
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    mov edx, eax
    shr edx, 8
    and edx, 255
    mov r8d, eax
    and r8d, 255
    cvtsi2sd xmm0, ecx
    mulsd xmm0, k_lr
    cvtsi2sd xmm1, edx
    mulsd xmm1, k_lg
    addsd xmm0, xmm1
    cvtsi2sd xmm1, r8d
    mulsd xmm1, k_lb
    addsd xmm0, xmm1
    cvttsd2si eax, xmm0
    CLAMPB2 eax
    lea rdx, [rsp+40h]
    inc dword ptr [rdx+rax*4]
    inc r15
    add edi, dword ptr [rsp+0F0h]
    jmp ae_x
ae_yn:
    add esi, dword ptr [rsp+0F4h]
    jmp ae_y
ae_med:
    test r15, r15
    jz  ae_zero2
    mov rax, r15
    shr rax, 1
    mov r8, rax                    ; half
    xor r9, r9                      ; acc
    xor r10d, r10d                  ; median
    xor esi, esi
ae_mloop:
    cmp esi, 256
    jge ae_ev
    lea rdx, [rsp+40h]
    movsxd rax, dword ptr [rdx+rsi*4]
    add r9, rax
    cmp r9, r8
    jl  ae_mnext
    mov r10d, esi
    jmp ae_ev
ae_mnext:
    inc esi
    jmp ae_mloop
ae_ev:
    test r10d, r10d
    jg  ae_m1
    mov r10d, 1
ae_m1:
    cvtsi2sd xmm0, r10d
    movsd xmm1, k_046
    mulsd xmm1, k_255
    divsd xmm1, xmm0                ; 0.46*255/median
    movapd xmm0, xmm1
    call xu_log
    movsd xmm1, k_2log
    divsd xmm0, xmm1
    maxsd xmm0, k_m3
    minsd xmm0, k_p3
    XLEAVE 480h
ae_zero2:
    xorpd xmm0, xmm0
    XLEAVE 480h
ae_null:
    xorpd xmm0, xmm0
    XLEAVE 480h
xu_ops_auto_exposure_ev ENDP

.data
k_2log REAL8 0.69314718055994530942
k_m3   REAL8 -3.0
k_p3   REAL8 3.0

.code

; void xu_ops_histogram(const XuImage* src,XuHistogram* out)
PUBLIC xu_ops_histogram
xu_ops_histogram PROC
    XENTER 50h
    test rdx, rdx
    jz  hi_done
    mov rbx, rcx                    ; src
    mov r12, rdx                    ; out
    mov rcx, r12
    xor edx, edx
    mov r8d, 4100
    call xu_memset
    mov dword ptr [r12+HIST_MAX], 1
    test rbx, rbx
    jz  hi_done
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
hi_loop:
    cmp esi, ebp
    jge hi_max
    mov rax, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rax+rsi*4]
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    inc dword ptr [r12+HIST_R+rcx*4]
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    inc dword ptr [r12+HIST_G+rcx*4]
    mov ecx, eax
    and ecx, 255
    inc dword ptr [r12+HIST_B+rcx*4]
    ; 亮度
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    cvtsi2sd xmm0, ecx
    mulsd xmm0, k_lr
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    cvtsi2sd xmm1, ecx
    mulsd xmm1, k_lg
    addsd xmm0, xmm1
    and eax, 255
    cvtsi2sd xmm1, eax
    mulsd xmm1, k_lb
    addsd xmm0, xmm1
    cvttsd2si eax, xmm0
    CLAMPB2 eax
    inc dword ptr [r12+HIST_L+rax*4]
    inc esi
    jmp hi_loop
hi_max:
    mov r13d, dword ptr [r12+HIST_MAX]
    mov r14d, 0                     ; 数组编号
hi_mloop:
    cmp r14d, 4
    jge hi_storemax
    mov edi, r14d
    imul edi, 1024
    lea rdi, [r12+rdi]
    xor ecx, ecx
hi_m256:
    cmp ecx, 256
    jge hi_mnext
    mov eax, dword ptr [rdi+rcx*4]
    cmp eax, r13d
    jle hi_mcont
    mov r13d, eax
hi_mcont:
    inc ecx
    jmp hi_m256
hi_mnext:
    inc r14d
    jmp hi_mloop
hi_storemax:
    mov dword ptr [r12+HIST_MAX], r13d
hi_done:
    XLEAVE 50h
xu_ops_histogram ENDP

; =============================================================================
; 色彩空间
; =============================================================================
; 内部：3×3 求逆（rcx=m, rdx=out）
xu_invert3x3 PROC
    movsd xmm0, qword ptr [rcx+32]  ; m4
    mulsd xmm0, qword ptr [rcx+64]  ; *m8
    movsd xmm1, qword ptr [rcx+40]  ; m5
    mulsd xmm1, qword ptr [rcx+56]  ; *m7
    subsd xmm0, xmm1
    mulsd xmm0, qword ptr [rcx]     ; *m0
    movsd xmm1, qword ptr [rcx+24]  ; m3
    mulsd xmm1, qword ptr [rcx+64]
    movsd xmm2, qword ptr [rcx+40]
    mulsd xmm2, qword ptr [rcx+48]  ; m6
    subsd xmm1, xmm2
    mulsd xmm1, qword ptr [rcx+8]   ; *m1
    subsd xmm0, xmm1
    movsd xmm1, qword ptr [rcx+24]
    mulsd xmm1, qword ptr [rcx+56]
    movsd xmm2, qword ptr [rcx+32]
    mulsd xmm2, qword ptr [rcx+48]
    subsd xmm1, xmm2
    mulsd xmm1, qword ptr [rcx+16]  ; *m2
    addsd xmm0, xmm1                ; det
    movq rax, xmm0
    mov r8, 7FFFFFFFFFFFFFFFh
    and rax, r8
    movq xmm1, rax
    comisd xmm1, k_0001
    jae ix_ok
    ; 奇异矩阵返回单位阵
    movsd xmm0, k_one
    movsd qword ptr [rdx], xmm0
    movsd qword ptr [rdx+8], xmm0
    movsd qword ptr [rdx+16], xmm0
    xorpd xmm0, xmm0
    movsd qword ptr [rdx+24], xmm0
    movsd qword ptr [rdx+32], xmm0
    movsd qword ptr [rdx+40], xmm0
    movsd qword ptr [rdx+48], xmm0
    movsd qword ptr [rdx+56], xmm0
    movsd qword ptr [rdx+64], xmm0
    ret
ix_ok:
    movsd xmm7, k_one
    divsd xmm7, xmm0                ; d
    ; out0
    movsd xmm0, qword ptr [rcx+32]
    mulsd xmm0, qword ptr [rcx+64]
    movsd xmm1, qword ptr [rcx+40]
    mulsd xmm1, qword ptr [rcx+56]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx], xmm0
    ; out1
    movsd xmm0, qword ptr [rcx+16]
    mulsd xmm0, qword ptr [rcx+56]
    movsd xmm1, qword ptr [rcx+8]
    mulsd xmm1, qword ptr [rcx+64]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx+8], xmm0
    ; out2
    movsd xmm0, qword ptr [rcx+8]
    mulsd xmm0, qword ptr [rcx+40]
    movsd xmm1, qword ptr [rcx+16]
    mulsd xmm1, qword ptr [rcx+32]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx+16], xmm0
    ; out3
    movsd xmm0, qword ptr [rcx+40]
    mulsd xmm0, qword ptr [rcx+48]
    movsd xmm1, qword ptr [rcx+24]
    mulsd xmm1, qword ptr [rcx+64]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx+24], xmm0
    ; out4
    movsd xmm0, qword ptr [rcx]
    mulsd xmm0, qword ptr [rcx+64]
    movsd xmm1, qword ptr [rcx+16]
    mulsd xmm1, qword ptr [rcx+48]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx+32], xmm0
    ; out5
    movsd xmm0, qword ptr [rcx+16]
    mulsd xmm0, qword ptr [rcx+24]
    movsd xmm1, qword ptr [rcx]
    mulsd xmm1, qword ptr [rcx+40]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx+40], xmm0
    ; out6
    movsd xmm0, qword ptr [rcx+24]
    mulsd xmm0, qword ptr [rcx+56]
    movsd xmm1, qword ptr [rcx+32]
    mulsd xmm1, qword ptr [rcx+48]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx+48], xmm0
    ; out7
    movsd xmm0, qword ptr [rcx+8]
    mulsd xmm0, qword ptr [rcx+48]
    movsd xmm1, qword ptr [rcx]
    mulsd xmm1, qword ptr [rcx+56]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx+56], xmm0
    ; out8
    movsd xmm0, qword ptr [rcx]
    mulsd xmm0, qword ptr [rcx+32]
    movsd xmm1, qword ptr [rcx+8]
    mulsd xmm1, qword ptr [rcx+24]
    subsd xmm0, xmm1
    mulsd xmm0, xmm7
    movsd qword ptr [rdx+64], xmm0
    ret
xu_invert3x3 ENDP

PUBLIC xu_ops_convert_color_space
xu_ops_convert_color_space PROC
    XENTER 170h
    test rcx, rcx
    jz  cv_fail
    mov rbx, rcx
    mov r12, rdx                    ; 目标空间
    test r12, r12
    jz  cv_clone
    cmp word ptr [r12], 0
    je  cv_clone
    mov rcx, r12
    lea rdx, s_srgb
    call xu_wcsicmp
    test eax, eax
    jz  cv_clone
    ; 默认目标 = sRGB 矩阵、gamma 2.2
    lea r13, [m_srgb]
    movsd xmm0, k_22
    movsd qword ptr [rsp+40h], xmm0
    mov rcx, r12
    lea rdx, s_adobe
    call xu_wcsicmp
    test eax, eax
    jnz cv_c1
    lea r13, [m_adobe]
    movsd xmm0, k_2199
    movsd qword ptr [rsp+40h], xmm0
    jmp cv_mat
cv_c1:
    mov rcx, r12
    lea rdx, s_prophoto
    call xu_wcsicmp
    test eax, eax
    jz  cv_pro
    mov rcx, r12
    lea rdx, s_prophoto2
    call xu_wcsicmp
    test eax, eax
    jnz cv_c2
cv_pro:
    lea r13, [m_prophoto]
    movsd xmm0, k_18
    movsd qword ptr [rsp+40h], xmm0
    jmp cv_mat
cv_c2:
    mov rcx, r12
    lea rdx, s_p3
    call xu_wcsicmp
    test eax, eax
    jz  cv_p3
    mov rcx, r12
    lea rdx, s_p32
    call xu_wcsicmp
    test eax, eax
    jnz cv_c3
cv_p3:
    lea r13, [m_p3]
    movsd xmm0, k_22
    movsd qword ptr [rsp+40h], xmm0
    jmp cv_mat
cv_c3:
    mov rcx, r12
    lea rdx, s_rec2020
    call xu_wcsicmp
    test eax, eax
    jz  cv_rec
    mov rcx, r12
    lea rdx, s_rec2020b
    call xu_wcsicmp
    test eax, eax
    jnz cv_mat
cv_rec:
    lea r13, [m_rec2020]
    movsd xmm0, k_22
    movsd qword ptr [rsp+40h], xmm0
cv_mat:
    ; 逆矩阵
    mov rcx, r13
    lea rdx, [rsp+50h]
    call xu_invert3x3
    ; combo = inv * m_srgb
    xor r14d, r14d                  ; i
cv_i:
    cmp r14d, 3
    jge cv_go
    xor r15d, r15d                  ; j
cv_j:
    cmp r15d, 3
    jge cv_inext
    xorpd xmm0, xmm0
    xor ecx, ecx                    ; k
cv_k:
    cmp ecx, 3
    jge cv_kdone
    ; inv[i*3+k] * srgb[k*3+j]
    mov eax, r14d
    imul eax, 3
    add eax, ecx
    movsd xmm1, qword ptr [rsp+50h+rax*8]
    mov edx, ecx
    imul edx, 3
    add edx, r15d
    lea rax, [m_srgb]
    mulsd xmm1, qword ptr [rax+rdx*8]
    addsd xmm0, xmm1
    inc ecx
    jmp cv_k
cv_kdone:
    mov eax, r14d
    imul eax, 3
    add eax, r15d
    movsd qword ptr [rsp+0A0h+rax*8], xmm0
    inc r15d
    jmp cv_j
cv_inext:
    inc r14d
    jmp cv_i
cv_go:
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  cv_fail
    mov rdi, rax
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    mov ebp, eax
    xor esi, esi
cv_loop:
    cmp esi, ebp
    jge cv_done
    mov rax, qword ptr [rdi+IMG_PX]
    mov r14d, dword ptr [rax+rsi*4]
    mov r15d, r14d
    shr r15d, 24
    mov eax, r14d
    shr eax, 16
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, k_255
    call xu_srgb_to_linear
    movsd qword ptr [rsp+0F0h], xmm0
    mov eax, r14d
    shr eax, 8
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, k_255
    call xu_srgb_to_linear
    movsd qword ptr [rsp+0F8h], xmm0
    mov eax, r14d
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, k_255
    call xu_srgb_to_linear
    movsd qword ptr [rsp+100h], xmm0
    ; rr
    movsd xmm0, qword ptr [rsp+0A0h]
    mulsd xmm0, qword ptr [rsp+0F0h]
    movsd xmm1, qword ptr [rsp+0A8h]
    mulsd xmm1, qword ptr [rsp+0F8h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+0B0h]
    mulsd xmm1, qword ptr [rsp+100h]
    addsd xmm0, xmm1
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    movsd xmm1, k_one
    divsd xmm1, qword ptr [rsp+40h] ; 1/gamma
    call xu_pow
    movsd qword ptr [rsp+108h], xmm0
    ; gg
    movsd xmm0, qword ptr [rsp+0B8h]
    mulsd xmm0, qword ptr [rsp+0F0h]
    movsd xmm1, qword ptr [rsp+0C0h]
    mulsd xmm1, qword ptr [rsp+0F8h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+0C8h]
    mulsd xmm1, qword ptr [rsp+100h]
    addsd xmm0, xmm1
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    movsd xmm1, k_one
    divsd xmm1, qword ptr [rsp+40h]
    call xu_pow
    movsd qword ptr [rsp+110h], xmm0
    ; bb
    movsd xmm0, qword ptr [rsp+0D0h]
    mulsd xmm0, qword ptr [rsp+0F0h]
    movsd xmm1, qword ptr [rsp+0D8h]
    mulsd xmm1, qword ptr [rsp+0F8h]
    addsd xmm0, xmm1
    movsd xmm1, qword ptr [rsp+0E0h]
    mulsd xmm1, qword ptr [rsp+100h]
    addsd xmm0, xmm1
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    movsd xmm1, k_one
    divsd xmm1, qword ptr [rsp+40h]
    call xu_pow
    movsd xmm2, xmm0
    movsd xmm0, qword ptr [rsp+108h]
    movsd xmm1, qword ptr [rsp+110h]
    call xu_pack3
    shl r15d, 24
    or  eax, r15d
    mov rdx, qword ptr [rdi+IMG_PX]
    mov dword ptr [rdx+rsi*4], eax
    inc esi
    jmp cv_loop
cv_done:
    mov rax, rdi
    XLEAVE 170h
cv_clone:
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 170h
cv_fail:
    xor eax, eax
    XLEAVE 170h
xu_ops_convert_color_space ENDP

; =============================================================================
; 人脸定位（肤色连通域）
; =============================================================================
PUBLIC xu_ops_detect_face
xu_ops_detect_face PROC
    XENTER 110h
    mov r12, rdx                    ; 输出矩形
    test r12, r12
    jz  fd_ret
    mov dword ptr [r12+RECT_X], 0
    mov dword ptr [r12+RECT_Y], 0
    mov dword ptr [r12+RECT_W], 0
    mov dword ptr [r12+RECT_H], 0
    mov dword ptr [r12+RECT_EMPTY], 1
    test rcx, rcx
    jz  fd_ret
    mov rbx, rcx                    ; 源图
    mov eax, dword ptr [rbx+IMG_W]
    cmp eax, 160
    jle fd_sw
    mov eax, 160
fd_sw:
    mov dword ptr [rsp+48h], eax    ; sw
    mov eax, dword ptr [rbx+IMG_H]
    cmp eax, 160
    jle fd_sh
    mov eax, 160
fd_sh:
    mov dword ptr [rsp+4Ch], eax    ; sh
    mov rcx, rbx
    mov edx, dword ptr [rsp+48h]
    mov r8d, dword ptr [rsp+4Ch]
    call xu_image_resample
    test rax, rax
    jz  fd_ret
    mov qword ptr [rsp+0F0h], rax   ; thumb
    mov eax, dword ptr [rsp+48h]
    imul eax, dword ptr [rsp+4Ch]
    mov dword ptr [rsp+0F8h], eax   ; 像素数
    movsxd rcx, eax
    call xu_calloc
    mov qword ptr [rsp+50h], rax    ; mask
    movsxd rcx, dword ptr [rsp+0F8h]
    call xu_calloc
    mov qword ptr [rsp+58h], rax    ; visited
    movsxd rcx, dword ptr [rsp+0F8h]
    shl rcx, 2
    call xu_malloc
    mov qword ptr [rsp+60h], rax    ; queue
    cmp qword ptr [rsp+50h], 0
    je  fd_cleanup
    cmp qword ptr [rsp+58h], 0
    je  fd_cleanup
    cmp qword ptr [rsp+60h], 0
    je  fd_cleanup
    ; 肤色掩膜
    xor esi, esi
fd_my:
    cmp esi, dword ptr [rsp+4Ch]
    jge fd_maskdone
    xor edi, edi
fd_mx:
    cmp edi, dword ptr [rsp+48h]
    jge fd_myn
    mov rax, qword ptr [rsp+0F0h]
    mov eax, dword ptr [rsp+48h]
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rsp+0F0h]
    mov rdx, qword ptr [rdx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    mov ecx, eax
    shr ecx, 16
    and ecx, 255                    ; r
    mov edx, eax
    shr edx, 8
    and edx, 255                    ; g
    mov r8d, eax
    and r8d, 255                    ; b
    ; cb=128-0.168736r-0.331264g+0.5b
    cvtsi2sd xmm0, ecx
    mulsd xmm0, k_1687
    cvtsi2sd xmm1, edx
    mulsd xmm1, k_3313
    addsd xmm0, xmm1
    cvtsi2sd xmm1, r8d
    mulsd xmm1, k_half
    subsd xmm1, xmm0
    addsd xmm1, k_128
    movsd qword ptr [rsp+80h], xmm1 ; cb
    ; cr=128+0.5r-0.418688g-0.081312b
    cvtsi2sd xmm0, ecx
    mulsd xmm0, k_half
    addsd xmm0, k_128
    cvtsi2sd xmm1, edx
    mulsd xmm1, k_4187
    subsd xmm0, xmm1
    cvtsi2sd xmm1, r8d
    mulsd xmm1, k_0813
    subsd xmm0, xmm1
    movsd qword ptr [rsp+88h], xmm0 ; cr
    mov eax, 0
    movsd xmm1, qword ptr [rsp+80h]
    comisd xmm1, k_77
    jb  fd_mzero
    comisd xmm1, k_127
    ja  fd_mzero
    movsd xmm1, qword ptr [rsp+88h]
    comisd xmm1, k_133
    jb  fd_mzero
    comisd xmm1, k_173
    ja  fd_mzero
    cmp ecx, 60
    jle fd_mzero
    cmp edx, 30
    jle fd_mzero
    mov eax, 1
fd_mzero:
    mov rdx, qword ptr [rsp+50h]
    mov ecx, dword ptr [rsp+48h]
    imul ecx, esi
    add ecx, edi
    mov byte ptr [rdx+rcx], al
    inc edi
    jmp fd_mx
fd_myn:
    inc esi
    jmp fd_my
fd_maskdone:
    ; 最佳框
    mov dword ptr [rsp+68h], 0      ; bestArea
    mov dword ptr [rsp+6Ch], 0      ; bx
    mov dword ptr [rsp+70h], 0      ; by
    mov dword ptr [rsp+74h], 0      ; bw
    mov dword ptr [rsp+78h], 0      ; bh
    xor r13d, r13d                  ; seed
fd_seed:
    cmp r13d, dword ptr [rsp+0F8h]
    jge fd_mapback
    mov rax, qword ptr [rsp+50h]
    cmp byte ptr [rax+r13], 0
    je  fd_snext
    mov rax, qword ptr [rsp+58h]
    cmp byte ptr [rax+r13], 0
    jne fd_snext
    mov dword ptr [rsp+7Ch], 0      ; head
    mov dword ptr [rsp+80h], 1      ; tail
    mov rax, qword ptr [rsp+60h]
    mov dword ptr [rax], r13d
    mov rax, qword ptr [rsp+58h]
    mov byte ptr [rax+r13], 1
    mov eax, dword ptr [rsp+48h]
    mov dword ptr [rsp+84h], eax    ; minX
    mov eax, dword ptr [rsp+4Ch]
    mov dword ptr [rsp+88h], eax    ; minY
    mov dword ptr [rsp+8Ch], 0      ; maxX
    mov dword ptr [rsp+90h], 0      ; maxY
    mov dword ptr [rsp+94h], 0      ; area
fd_bfs:
    mov eax, dword ptr [rsp+7Ch]
    cmp eax, dword ptr [rsp+80h]
    jge fd_bfsdone
    mov rax, qword ptr [rsp+60h]
    mov ecx, dword ptr [rsp+7Ch]
    mov r10d, dword ptr [rax+rcx*4] ; cur
    inc dword ptr [rsp+7Ch]
    ; cx=cur%sw, cy=cur/sw
    mov eax, r10d
    xor edx, edx
    div dword ptr [rsp+48h]
    mov r11d, edx                   ; cx
    mov r10d, eax                   ; cy
    inc dword ptr [rsp+94h]
    cmp r11d, dword ptr [rsp+84h]
    jge fd_b1
    mov dword ptr [rsp+84h], r11d
fd_b1:
    cmp r11d, dword ptr [rsp+8Ch]
    jle fd_b2
    mov dword ptr [rsp+8Ch], r11d
fd_b2:
    cmp r10d, dword ptr [rsp+88h]
    jge fd_b3
    mov dword ptr [rsp+88h], r10d
fd_b3:
    cmp r10d, dword ptr [rsp+90h]
    jle fd_b4
    mov dword ptr [rsp+90h], r10d
fd_b4:
    mov r14d, -1
fd_dy:
    cmp r14d, 1
    jg  fd_bfs
    mov r15d, -1
fd_dx:
    cmp r15d, 1
    jg  fd_dyn
    mov eax, r11d
    add eax, r15d                   ; nx
    mov ecx, r10d
    add ecx, r14d                   ; ny
    cmp eax, 0
    jl  fd_dxn
    cmp ecx, 0
    jl  fd_dxn
    cmp eax, dword ptr [rsp+48h]
    jge fd_dxn
    cmp ecx, dword ptr [rsp+4Ch]
    jge fd_dxn
    mov edx, ecx
    imul edx, dword ptr [rsp+48h]
    add edx, eax                    ; ni
    mov r8, qword ptr [rsp+50h]
    cmp byte ptr [r8+rdx], 0
    je  fd_dxn
    mov r8, qword ptr [rsp+58h]
    cmp byte ptr [r8+rdx], 0
    jne fd_dxn
    mov byte ptr [r8+rdx], 1
    mov r8, qword ptr [rsp+60h]
    mov ecx, dword ptr [rsp+80h]
    mov dword ptr [r8+rcx*4], edx
    inc dword ptr [rsp+80h]
fd_dxn:
    inc r15d
    jmp fd_dx
fd_dyn:
    inc r14d
    jmp fd_dy
fd_bfsdone:
    ; 评分
    mov eax, dword ptr [rsp+8Ch]
    sub eax, dword ptr [rsp+84h]
    inc eax
    mov r8d, eax                    ; ww
    mov eax, dword ptr [rsp+90h]
    sub eax, dword ptr [rsp+88h]
    inc eax
    mov r9d, eax                    ; hh
    mov eax, dword ptr [rsp+94h]
    cmp eax, dword ptr [rsp+68h]
    jle fd_snext
    cmp eax, 40
    jle fd_snext
    cvtsi2sd xmm0, r8d
    cvtsi2sd xmm1, r9d
    divsd xmm0, xmm1                ; aspect
    comisd xmm0, k_045h
    jbe fd_snext
    comisd xmm0, k_13
    jae fd_snext
    ; hh >= ww*0.7
    cvtsi2sd xmm1, r8d
    mulsd xmm1, k_07
    cvtsi2sd xmm2, r9d
    comisd xmm2, xmm1
    jb  fd_snext
    mov eax, dword ptr [rsp+94h]
    mov dword ptr [rsp+68h], eax
    mov eax, dword ptr [rsp+84h]
    mov dword ptr [rsp+6Ch], eax
    mov eax, dword ptr [rsp+88h]
    mov dword ptr [rsp+70h], eax
    mov dword ptr [rsp+74h], r8d
    mov dword ptr [rsp+78h], r9d
fd_snext:
    inc r13d
    jmp fd_seed
fd_mapback:
    cmp dword ptr [rsp+68h], 0
    jle fd_cleanup
    ; 回原图
    mov eax, dword ptr [rbx+IMG_W]
    xor edx, edx
    div dword ptr [rsp+48h]
    test eax, eax
    jnz fd_sx
    mov eax, 1
fd_sx:
    mov r13d, eax                   ; scaleX
    mov eax, dword ptr [rbx+IMG_H]
    xor edx, edx
    div dword ptr [rsp+4Ch]
    test eax, eax
    jnz fd_sy
    mov eax, 1
fd_sy:
    mov r14d, eax                   ; scaleY
    mov eax, dword ptr [rsp+6Ch]
    imul eax, r13d
    mov r8d, eax                    ; fx
    mov eax, dword ptr [rsp+70h]
    imul eax, r14d
    mov r9d, eax                    ; fy
    mov eax, dword ptr [rsp+74h]
    imul eax, r13d
    mov r10d, eax                   ; fw
    mov eax, dword ptr [rsp+78h]
    imul eax, r14d
    mov r11d, eax                   ; fh
    ; 扩边
    mov eax, r10d
    xor edx, edx
    mov ecx, 10
    div ecx
    sub r8d, eax
    test r8d, r8d
    jge fd_fx1
    xor r8d, r8d
fd_fx1:
    mov eax, r11d
    xor edx, edx
    mov ecx, 10
    div ecx
    sub r9d, eax
    test r9d, r9d
    jge fd_fy1
    xor r9d, r9d
fd_fy1:
    mov eax, r10d
    xor edx, edx
    mov ecx, 5
    div ecx
    add r10d, eax
    mov eax, r11d
    xor edx, edx
    mov ecx, 5
    div ecx
    add r11d, eax
    mov dword ptr [r12+RECT_X], r8d
    mov dword ptr [r12+RECT_Y], r9d
    mov dword ptr [r12+RECT_W], r10d
    mov dword ptr [r12+RECT_H], r11d
    mov dword ptr [r12+RECT_EMPTY], 0
fd_cleanup:
    mov rcx, qword ptr [rsp+50h]
    call xu_free
    mov rcx, qword ptr [rsp+58h]
    call xu_free
    mov rcx, qword ptr [rsp+60h]
    call xu_free
    mov rcx, qword ptr [rsp+0F0h]
    test rcx, rcx
    jz  fd_ret
    call xu_image_unref
fd_ret:
    XLEAVE 110h
xu_ops_detect_face ENDP

.data
k_1687 REAL8 0.168736
k_3313 REAL8 0.331264
k_4187 REAL8 0.418688
k_0813 REAL8 0.081312
k_128  REAL8 128.0
k_77   REAL8 77.0
k_127  REAL8 127.0
k_133  REAL8 133.0
k_173  REAL8 173.0
f_big  REAL4 100000.0
f_zero REAL4 0.0
k_6    REAL8 6.0
k_01   REAL8 0.1
k_015  REAL8 0.15
k_1p4  REAL8 1.4
k_08   REAL8 0.8

.code

; 内部：在透明覆盖层上画文字水印（GDI+ 扁平 API）
; rcx=overlay, rdx=params
xu_draw_text_wm PROC
    XENTER 250h
    mov rbx, rcx                    ; overlay
    mov r12, rdx                    ; params
    mov qword ptr [rsp+40h], 0
    mov qword ptr [rsp+48h], 0
    mov qword ptr [rsp+50h], 0
    mov qword ptr [rsp+58h], 0
    mov qword ptr [rsp+60h], 0
    mov qword ptr [rsp+68h], 0
    mov r13d, dword ptr [rbx+IMG_W]
    mov r14d, dword ptr [rbx+IMG_H]
    mov eax, r13d
    cmp eax, r14d
    jle dw_se
    mov eax, r14d
dw_se:
    mov dword ptr [rsp+0B0h], eax   ; 短边
    ; 建 GDI+ 位图
    mov ecx, r13d
    mov edx, r14d
    mov r8d, r13d
    shl r8d, 2
    mov r9d, 26200Ah
    mov rax, qword ptr [rbx+IMG_PX]
    mov qword ptr [rsp+20h], rax
    lea rax, [rsp+40h]
    mov qword ptr [rsp+28h], rax
    call GdipCreateBitmapFromScan0
    test eax, eax
    jnz dw_done
    mov rcx, qword ptr [rsp+40h]
    lea rdx, [rsp+48h]
    call GdipGetImageGraphicsContext
    test eax, eax
    jnz dw_clean
    mov rcx, qword ptr [rsp+48h]
    mov edx, 4                      ; AntiAlias
    call GdipSetSmoothingMode
    mov rcx, qword ptr [rsp+48h]
    mov edx, 5                      ; AntiAliasGridFit
    call GdipSetTextRenderingHint
    mov rcx, qword ptr [rsp+48h]
    xor edx, edx
    call GdipSetCompositingMode
    ; 字体族
    lea rcx, [r12+PSTR_WMFONT]
    cmp word ptr [rcx], 0
    jne dw_f1
    lea rcx, [s_yahei]
dw_f1:
    xor edx, edx
    lea r8, [rsp+50h]
    call GdipCreateFontFamilyFromName
    test eax, eax
    jz  dw_fok
    lea rcx, [s_yahei]
    xor edx, edx
    lea r8, [rsp+50h]
    call GdipCreateFontFamilyFromName
    test eax, eax
    jz  dw_fok
    lea rcx, [s_arial]
    xor edx, edx
    lea r8, [rsp+50h]
    call GdipCreateFontFamilyFromName
    test eax, eax
    jnz dw_clean
dw_fok:
    ; 字号 = 短边 * wmSize / 100，最小 6
    mov eax, dword ptr [rsp+0B0h]
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [r12+P_WMSIZE*8]
    divsd xmm0, k_100
    maxsd xmm0, k_6
    movsd qword ptr [rsp+0B8h], xmm0
    cvtsd2ss xmm1, xmm0
    mov rcx, qword ptr [rsp+50h]
    mov r8d, 1                      ; Bold
    mov r9d, 2                      ; UnitPixel
    lea rax, [rsp+58h]
    mov qword ptr [rsp+20h], rax
    call GdipCreateFont
    test eax, eax
    jnz dw_clean
    ; 透明度与颜色
    movsd xmm0, qword ptr [r12+P_WMOPACITY*8]
    divsd xmm0, k_100
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    movsd xmm2, qword ptr [r12+P_WMCOLOR*8]
    cvttsd2si eax, xmm2
    mov dword ptr [rsp+0C8h], eax
    mov ecx, eax
    shr ecx, 24
    cvtsi2sd xmm1, ecx
    divsd xmm1, k_255
    mulsd xmm0, xmm1
    mulsd xmm0, k_255
    addsd xmm0, k_half
    cvttsd2si ecx, xmm0
    cmp ecx, 255
    jle dw_a1
    mov ecx, 255
dw_a1:
    cmp ecx, 0
    jge dw_a2
    xor ecx, ecx
dw_a2:
    mov eax, dword ptr [rsp+0C8h]
    and eax, 00FFFFFFh
    shl ecx, 24
    or  ecx, eax
    lea rdx, [rsp+60h]
    call GdipCreateSolidFill
    test eax, eax
    jnz dw_clean
    xor ecx, ecx
    xor edx, edx
    lea r8, [rsp+68h]
    call GdipCreateStringFormat
    ; 文本长度
    lea rcx, [r12+PSTR_WMTEXT]
    call xu_wcslen
    mov dword ptr [rsp+0A8h], eax
    ; 量尺寸
    lea rdi, [rsp+88h]
    movss xmm0, dword ptr [f_zero]
    movss dword ptr [rdi], xmm0
    movss dword ptr [rdi+4], xmm0
    movss xmm0, dword ptr [f_big]
    movss dword ptr [rdi+8], xmm0
    movss dword ptr [rdi+12], xmm0
    movsd xmm0, qword ptr [rsp+0B8h]
    cvtsi2sd xmm1, dword ptr [rsp+0A8h]
    mulsd xmm0, xmm1
    mulsd xmm0, k_06b
    movsd qword ptr [rsp+70h], xmm0 ; 兜底宽
    movsd xmm0, qword ptr [rsp+0B8h]
    mulsd xmm0, k_1p4
    movsd qword ptr [rsp+78h], xmm0 ; 兜底高
    mov rcx, qword ptr [rsp+48h]
    lea rdx, [r12+PSTR_WMTEXT]
    mov r8d, dword ptr [rsp+0A8h]
    mov r9, qword ptr [rsp+58h]
    lea rax, [rsp+88h]
    mov qword ptr [rsp+20h], rax
    mov rax, qword ptr [rsp+68h]
    mov qword ptr [rsp+28h], rax
    lea rax, [rsp+98h]
    mov qword ptr [rsp+30h], rax
    lea rax, [rsp+0D0h]
    mov qword ptr [rsp+38h], rax
    lea rax, [rsp+0D4h]
    mov qword ptr [rsp+40h], rax
    call GdipMeasureString
    cvtss2sd xmm0, dword ptr [rsp+98h+8]
    comisd xmm0, k_two
    jbe dw_w2
    movsd qword ptr [rsp+70h], xmm0
dw_w2:
    cvtss2sd xmm0, dword ptr [rsp+98h+12]
    comisd xmm0, k_two
    jbe dw_h2
    movsd qword ptr [rsp+78h], xmm0
dw_h2:
    ; 边距
    mov eax, dword ptr [rsp+0B0h]
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [r12+P_WMMARGIN*8]
    divsd xmm0, k_100
    movsd qword ptr [rsp+0C0h], xmm0
    ; 旋转与中心
    mov eax, r13d
    cvtsi2sd xmm0, eax
    mulsd xmm0, k_half
    movsd qword ptr [rsp+100h], xmm0 ; ccx
    mov eax, r14d
    cvtsi2sd xmm0, eax
    mulsd xmm0, k_half
    movsd qword ptr [rsp+108h], xmm0 ; ccy
    movsd xmm0, qword ptr [r12+P_WMROT*8]
    movsd qword ptr [rsp+110h], xmm0
    ; 平铺？
    movsd xmm0, qword ptr [r12+P_WMTILE*8]
    comisd xmm0, k_zero
    jbe dw_single
    ; 平铺
    movsd xmm0, qword ptr [rsp+70h]
    mov eax, dword ptr [rsp+0B0h]
    mov ecx, eax
    xor edx, edx
    mov eax, ecx
    xor edx, edx
    mov ecx, 18
    div ecx
    cvtsi2sd xmm1, eax
    addsd xmm0, xmm1
    maxsd xmm0, k_one
    movsd qword ptr [rsp+0F0h], xmm0 ; stepX
    movsd xmm0, qword ptr [rsp+78h]
    mulsd xmm0, k_three
    maxsd xmm0, k_one
    movsd qword ptr [rsp+0F8h], xmm0 ; stepY
    mov eax, r13d
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm0
    mov eax, r14d
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm1
    addsd xmm0, xmm1
    call xu_sqrt
    movsd qword ptr [rsp+0E8h], xmm0 ; span
    ; 变换
    mov rcx, qword ptr [rsp+48h]
    lea rdx, [rsp+80h]
    call GdipSaveGraphics
    movsd xmm1, qword ptr [rsp+100h]
    movsd xmm2, qword ptr [rsp+108h]
    cvtsd2ss xmm1, xmm1
    cvtsd2ss xmm2, xmm2
    mov rcx, qword ptr [rsp+48h]
    xor r8d, r8d
    call GdipTranslateWorldTransform
    movsd xmm1, qword ptr [rsp+110h]
    cvtsd2ss xmm1, xmm1
    mov rcx, qword ptr [rsp+48h]
    xor r8d, r8d
    call GdipRotateWorldTransform
    movsd xmm1, qword ptr [rsp+100h]
    movsd xmm2, qword ptr [rsp+108h]
    xorpd xmm3, xmm3
    subsd xmm3, xmm1
    movapd xmm1, xmm3
    xorpd xmm3, xmm3
    subsd xmm3, xmm2
    movapd xmm2, xmm3
    cvtsd2ss xmm1, xmm1
    cvtsd2ss xmm2, xmm2
    mov rcx, qword ptr [rsp+48h]
    xor r8d, r8d
    call GdipTranslateWorldTransform
    movsd xmm0, qword ptr [rsp+0E8h]
    movsd xmm1, xmm0
    xorpd xmm2, xmm2
    subsd xmm2, xmm1
    movsd qword ptr [rsp+0D8h], xmm2 ; y
dw_ty:
    movsd xmm0, qword ptr [rsp+0D8h]
    comisd xmm0, qword ptr [rsp+0E8h]
    ja  dw_tend
    movsd xmm0, qword ptr [rsp+0E8h]
    xorpd xmm2, xmm2
    subsd xmm2, xmm0
    movsd qword ptr [rsp+0E0h], xmm2 ; x
dw_tx:
    movsd xmm0, qword ptr [rsp+0E0h]
    comisd xmm0, qword ptr [rsp+0E8h]
    ja  dw_txn
    lea rdi, [rsp+88h]
    movsd xmm0, qword ptr [rsp+100h]
    addsd xmm0, qword ptr [rsp+0E0h]
    cvtsd2ss xmm0, xmm0
    movss dword ptr [rdi], xmm0
    movsd xmm0, qword ptr [rsp+108h]
    addsd xmm0, qword ptr [rsp+0D8h]
    cvtsd2ss xmm0, xmm0
    movss dword ptr [rdi+4], xmm0
    movsd xmm0, qword ptr [rsp+70h]
    addsd xmm0, k_two
    cvtsd2ss xmm0, xmm0
    movss dword ptr [rdi+8], xmm0
    movsd xmm0, qword ptr [rsp+78h]
    addsd xmm0, k_two
    cvtsd2ss xmm0, xmm0
    movss dword ptr [rdi+12], xmm0
    mov rcx, qword ptr [rsp+48h]
    lea rdx, [r12+PSTR_WMTEXT]
    mov r8d, dword ptr [rsp+0A8h]
    mov r9, qword ptr [rsp+58h]
    lea rax, [rsp+88h]
    mov qword ptr [rsp+20h], rax
    mov rax, qword ptr [rsp+68h]
    mov qword ptr [rsp+28h], rax
    mov rax, qword ptr [rsp+60h]
    mov qword ptr [rsp+30h], rax
    call GdipDrawString
    movsd xmm0, qword ptr [rsp+0E0h]
    addsd xmm0, qword ptr [rsp+0F0h]
    movsd qword ptr [rsp+0E0h], xmm0
    jmp dw_tx
dw_txn:
    movsd xmm0, qword ptr [rsp+0D8h]
    addsd xmm0, qword ptr [rsp+0F8h]
    movsd qword ptr [rsp+0D8h], xmm0
    jmp dw_ty
dw_tend:
    mov rcx, qword ptr [rsp+48h]
    mov rdx, qword ptr [rsp+80h]
    call GdipRestoreGraphics
    jmp dw_clean
dw_single:
    ; 九宫格定位
    movsd xmm0, qword ptr [r12+P_WMPOS*8]
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge dw_p1
    xor eax, eax
dw_p1:
    cmp eax, 8
    jle dw_p2
    mov eax, 8
dw_p2:
    mov dword ptr [rsp+0D8h], eax   ; pos
    movsd xmm0, qword ptr [rsp+0C0h]
    movsd qword ptr [rsp+0D0h], xmm0 ; x
    movsd qword ptr [rsp+0D8h+0F8h], xmm0 ; y（借用高地址）
    ; 水平
    cmp eax, 1
    je  dw_hc
    cmp eax, 4
    je  dw_hc
    cmp eax, 7
    je  dw_hc
    cmp eax, 2
    je  dw_hr
    cmp eax, 5
    je  dw_hr
    cmp eax, 8
    je  dw_hr
    jmp dw_vy
dw_hc:
    mov eax, r13d
    cvtsi2sd xmm0, eax
    subsd xmm0, qword ptr [rsp+70h]
    mulsd xmm0, k_half
    movsd qword ptr [rsp+0D0h], xmm0
    jmp dw_vy
dw_hr:
    mov eax, r13d
    cvtsi2sd xmm0, eax
    subsd xmm0, qword ptr [rsp+70h]
    subsd xmm0, qword ptr [rsp+0C0h]
    movsd qword ptr [rsp+0D0h], xmm0
dw_vy:
    mov eax, dword ptr [rsp+0D8h]
    cmp eax, 3
    je  dw_vc
    cmp eax, 4
    je  dw_vc
    cmp eax, 5
    je  dw_vc
    cmp eax, 6
    je  dw_vb
    cmp eax, 7
    je  dw_vb
    cmp eax, 8
    je  dw_vb
    jmp dw_draw1
dw_vc:
    mov eax, r14d
    cvtsi2sd xmm0, eax
    subsd xmm0, qword ptr [rsp+78h]
    mulsd xmm0, k_half
    movsd qword ptr [rsp+1D0h], xmm0
    jmp dw_draw1
dw_vb:
    mov eax, r14d
    cvtsi2sd xmm0, eax
    subsd xmm0, qword ptr [rsp+78h]
    subsd xmm0, qword ptr [rsp+0C0h]
    movsd qword ptr [rsp+1D0h], xmm0
dw_draw1:
    ; 以文字中心旋转
    movsd xmm0, qword ptr [rsp+0D0h]
    addsd xmm0, qword ptr [rsp+70h]
    mulsd xmm0, k_half
    movsd qword ptr [rsp+100h], xmm0
    movsd xmm0, qword ptr [rsp+1D0h]
    addsd xmm0, qword ptr [rsp+78h]
    mulsd xmm0, k_half
    movsd qword ptr [rsp+108h], xmm0
    mov rcx, qword ptr [rsp+48h]
    lea rdx, [rsp+80h]
    call GdipSaveGraphics
    movsd xmm1, qword ptr [rsp+100h]
    movsd xmm2, qword ptr [rsp+108h]
    cvtsd2ss xmm1, xmm1
    cvtsd2ss xmm2, xmm2
    mov rcx, qword ptr [rsp+48h]
    xor r8d, r8d
    call GdipTranslateWorldTransform
    movsd xmm1, qword ptr [rsp+110h]
    cvtsd2ss xmm1, xmm1
    mov rcx, qword ptr [rsp+48h]
    xor r8d, r8d
    call GdipRotateWorldTransform
    movsd xmm1, qword ptr [rsp+100h]
    movsd xmm2, qword ptr [rsp+108h]
    xorpd xmm3, xmm3
    subsd xmm3, xmm1
    movapd xmm1, xmm3
    xorpd xmm3, xmm3
    subsd xmm3, xmm2
    movapd xmm2, xmm3
    cvtsd2ss xmm1, xmm1
    cvtsd2ss xmm2, xmm2
    mov rcx, qword ptr [rsp+48h]
    xor r8d, r8d
    call GdipTranslateWorldTransform
    lea rdi, [rsp+88h]
    movsd xmm0, qword ptr [rsp+0D0h]
    cvtsd2ss xmm0, xmm0
    movss dword ptr [rdi], xmm0
    movsd xmm0, qword ptr [rsp+1D0h]
    cvtsd2ss xmm0, xmm0
    movss dword ptr [rdi+4], xmm0
    movsd xmm0, qword ptr [rsp+70h]
    addsd xmm0, k_two
    cvtsd2ss xmm0, xmm0
    movss dword ptr [rdi+8], xmm0
    movsd xmm0, qword ptr [rsp+78h]
    addsd xmm0, k_two
    cvtsd2ss xmm0, xmm0
    movss dword ptr [rdi+12], xmm0
    mov rcx, qword ptr [rsp+48h]
    lea rdx, [r12+PSTR_WMTEXT]
    mov r8d, dword ptr [rsp+0A8h]
    mov r9, qword ptr [rsp+58h]
    lea rax, [rsp+88h]
    mov qword ptr [rsp+20h], rax
    mov rax, qword ptr [rsp+68h]
    mov qword ptr [rsp+28h], rax
    mov rax, qword ptr [rsp+60h]
    mov qword ptr [rsp+30h], rax
    call GdipDrawString
    mov rcx, qword ptr [rsp+48h]
    mov rdx, qword ptr [rsp+80h]
    call GdipRestoreGraphics
dw_clean:
    mov rcx, qword ptr [rsp+68h]
    test rcx, rcx
    jz  dw_c1
    call GdipDeleteStringFormat
dw_c1:
    mov rcx, qword ptr [rsp+60h]
    test rcx, rcx
    jz  dw_c2
    call GdipDeleteBrush
dw_c2:
    mov rcx, qword ptr [rsp+58h]
    test rcx, rcx
    jz  dw_c3
    call GdipDeleteFont
dw_c3:
    mov rcx, qword ptr [rsp+50h]
    test rcx, rcx
    jz  dw_c4
    call GdipDeleteFontFamily
dw_c4:
    mov rcx, qword ptr [rsp+48h]
    test rcx, rcx
    jz  dw_c5
    call GdipDeleteGraphics
dw_c5:
    mov rcx, qword ptr [rsp+40h]
    test rcx, rcx
    jz  dw_done
    call GdipDisposeImage
dw_done:
    XLEAVE 250h
xu_draw_text_wm ENDP

; XuImage* xu_ops_watermark(const XuImage* src,const XuParams* p)
PUBLIC xu_ops_watermark
xu_ops_watermark PROC
    XENTER 90h
    test rcx, rcx
    jz  wm_fail
    test rdx, rdx
    jz  wm_fail
    mov rbx, rcx
    mov r12, rdx
    movsd xmm0, qword ptr [r12+P_WMEN*8]
    comisd xmm0, k_zero
    ja  wm_go
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 90h
wm_go:
    xor r13d, r13d                  ; 是否有文字
    lea rax, [r12+PSTR_WMTEXT]
    cmp word ptr [rax], 0
    je  wm_img
    mov r13d, 1
wm_img:
    xor r14, r14                    ; 图片水印
    lea rcx, [r12+PSTR_WMIMAGE]
    cmp word ptr [rcx], 0
    je  wm_dst
    call xu_file_exists
    test eax, eax
    jz  wm_dst
    lea rcx, [r12+PSTR_WMIMAGE]
    xor edx, edx
    xor r8d, r8d
    call xu_image_from_file
    mov r14, rax
wm_dst:
    test r13d, r13d
    jnz wm_have
    test r14, r14
    jnz wm_have
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 90h
wm_have:
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  wm_cleanup0
    mov r15, rax                    ; dst
    ; 文字
    test r13d, r13d
    jz  wm_doimg
    mov ecx, dword ptr [rbx+IMG_W]
    mov edx, dword ptr [rbx+IMG_H]
    call xu_image_new
    test rax, rax
    jz  wm_doimg
    mov rdi, rax                    ; overlay
    mov rcx, rdi
    mov rdx, r12
    call xu_draw_text_wm
    mov rcx, r15
    mov rdx, rdi
    xor r8d, r8d
    xor r9d, r9d
    movsd xmm0, k_one
    call xu_image_blend
    mov rcx, rdi
    call xu_image_unref
wm_doimg:
    test r14, r14
    jz  wm_ret
    ; 缩放图片水印
    mov eax, dword ptr [rbx+IMG_W]
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [r12+P_WMIMGSCALE*8]
    divsd xmm0, k_100
    cvttsd2si ecx, xmm0             ; targetW
    cmp ecx, 8
    jge wm_tw
    mov ecx, 8
wm_tw:
    mov eax, dword ptr [r14+IMG_H]
    imul eax, ecx
    xor edx, edx
    div dword ptr [r14+IMG_W]
    cmp eax, 1
    jge wm_th
    mov eax, 1
wm_th:
    mov dword ptr [rsp+40h], ecx    ; targetW
    mov dword ptr [rsp+44h], eax    ; targetH
    mov rcx, r14
    mov edx, dword ptr [rsp+40h]
    mov r8d, dword ptr [rsp+44h]
    call xu_image_resample
    test rax, rax
    jz  wm_unrefimg
    mov qword ptr [rsp+48h], rax    ; scaled
    ; 位置
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, dword ptr [rbx+IMG_H]
    cmp eax, ecx
    jle wm_se2
    mov eax, ecx
wm_se2:
    cvtsi2sd xmm0, eax
    mulsd xmm0, qword ptr [r12+P_WMMARGIN*8]
    divsd xmm0, k_100
    cvttsd2si r8d, xmm0             ; margin
    movsd xmm0, qword ptr [r12+P_WMPOS*8]
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge wm_p1
    xor eax, eax
wm_p1:
    cmp eax, 8
    jle wm_p2
    mov eax, 8
wm_p2:
    mov r9d, r8d                    ; x
    mov r10d, r8d                   ; y
    cmp eax, 1
    je  wm_hc
    cmp eax, 4
    je  wm_hc
    cmp eax, 7
    je  wm_hc
    cmp eax, 2
    je  wm_hr
    cmp eax, 5
    je  wm_hr
    cmp eax, 8
    je  wm_hr
    jmp wm_v
wm_hc:
    mov ecx, dword ptr [rbx+IMG_W]
    sub ecx, dword ptr [rsp+40h]
    sar ecx, 1
    mov r9d, ecx
    jmp wm_v
wm_hr:
    mov ecx, dword ptr [rbx+IMG_W]
    sub ecx, dword ptr [rsp+40h]
    sub ecx, r8d
    mov r9d, ecx
wm_v:
    cmp eax, 3
    je  wm_vc
    cmp eax, 4
    je  wm_vc
    cmp eax, 5
    je  wm_vc
    cmp eax, 6
    je  wm_vb
    cmp eax, 7
    je  wm_vb
    cmp eax, 8
    je  wm_vb
    jmp wm_blend
wm_vc:
    mov ecx, dword ptr [rbx+IMG_H]
    sub ecx, dword ptr [rsp+44h]
    sar ecx, 1
    mov r10d, ecx
    jmp wm_blend
wm_vb:
    mov ecx, dword ptr [rbx+IMG_H]
    sub ecx, dword ptr [rsp+44h]
    sub ecx, r8d
    mov r10d, ecx
wm_blend:
    mov rcx, r15
    mov rdx, qword ptr [rsp+48h]
    mov r8d, r9d
    mov r9d, r10d
    movsd xmm0, qword ptr [r12+P_WMOPACITY*8]
    divsd xmm0, k_100
    maxsd xmm0, k_zero
    minsd xmm0, k_one
    call xu_image_blend
    mov rcx, qword ptr [rsp+48h]
    call xu_image_unref
wm_unrefimg:
    mov rcx, r14
    call xu_image_unref
wm_ret:
    mov rax, r15
    XLEAVE 90h
wm_cleanup0:
    test r14, r14
    jz  wm_fail
    mov rcx, r14
    call xu_image_unref
wm_fail:
    xor eax, eax
    XLEAVE 90h
xu_ops_watermark ENDP

.data
k_22    REAL8 2.2
k_2199  REAL8 2.19921875
k_18    REAL8 1.8
k_06b   REAL8 0.6

END