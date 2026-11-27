; =============================================================================
; xu_params.asm —— 参数默认值、单调三次曲线、参数 JSON 读写
; 作者：徐某
; 曲线严格按 Fritsch-Carlson：切线方向与平均斜率相反时置零，宁可不平滑也
; 绝不过冲。JSON 字段顺序与规格逐项对应，跨版本预设因此可以互读。
; =============================================================================
option casemap:none
include xu_defs.inc

EXTERN xu_malloc:PROC
EXTERN xu_free:PROC
EXTERN xu_memcpy:PROC
EXTERN xu_memset:PROC
EXTERN xu_wcscpy:PROC
EXTERN xu_wcslen:PROC
EXTERN xu_clamp:PROC
EXTERN xu_clamp_i:PROC
EXTERN xu_round_i:PROC
EXTERN xu_utf8_to_wide:PROC
EXTERN xu_sb_append:PROC
EXTERN xu_sb_append_w:PROC
EXTERN xu_sb_append_escaped_w:PROC
EXTERN xu_ftoa:PROC
EXTERN xu_json_get:PROC
EXTERN xu_json_get_num:PROC
EXTERN xu_json_get_bool:PROC
EXTERN xu_json_arr_at:PROC
EXTERN xu_json_arr_count:PROC
EXTERN xu_json_num_at:PROC
EXTERN xu_json_is_obj:PROC
EXTERN xu_json_is_arr:PROC

.const
align 8
d_zero      REAL8 0.0
d_one       REAL8 1.0
d_half      REAL8 0.5
d_255       REAL8 255.0
d_6500      REAL8 6500.0
d_220       REAL8 220.0
d_45        REAL8 45.0
d_25        REAL8 25.0
d_50        REAL8 50.0
d_4         REAL8 4.0
d_70        REAL8 70.0
d_8         REAL8 8.0
d_12        REAL8 12.0
d_60        REAL8 60.0
d_95        REAL8 95.0
d_3         REAL8 3.0
d_2         REAL8 2.0
d_15        REAL8 15.0
d_1e4       REAL8 0.0001
d_1e6       REAL8 0.000001
d_neg1      REAL8 -1.0

.data
s_srgb      dw 's','R','G','B',0
s_none      dw 'n','o','n','e',0
s_yahei     dw 'M','i','c','r','o','s','o','f','t',' ','Y','a','H','e','i',0
s_jpg       dw 'j','p','g',0
s_pattern   dw '%','n','a','m','e','%','_','%','f','i','l','m','%',0
; JSON 键（宽字符）
k_curve     dw 'c','u','r','v','e',0
k_enabled   dw 'e','n','a','b','l','e','d',0
k_rgb       dw 'r','g','b',0
k_red       dw 'r','e','d',0
k_green     dw 'g','r','e','e','n',0
k_blue      dw 'b','l','u','e',0
k_x         dw 'x',0
k_y         dw 'y',0
k_curveen   dw 'c','u','r','v','e','E','n','a','b','l','e','d',0
; 字符串槽位偏移与容量
stroffs     dq 2048,2112,2240,2368,2880,3008,5056,5088
strcaps     dd 32,64,64,256,64,1024,16,128
lit_false   db 'false',0
lit_true    db 'true',0

; 参数 JSON 字段表（Python 生成，40 字节一条：24 名字 + kind/idx + pad）
align 8
ftab LABEL BYTE
include xu_ftab.inc
FT_SIZE EQU 40

.code

; =============================================================================
; 默认参数
; =============================================================================
; 宏：写 double 常量
PSETD MACRO idx:REQ, clab:REQ
    movsd xmm0, qword ptr [clab]
    movsd qword ptr [rbx+idx*8], xmm0
ENDM
; 宏：写整数（以 double 存储）
PSETI MACRO idx:REQ, val:REQ
    mov eax, val
    cvtsi2sd xmm0, eax
    movsd qword ptr [rbx+idx*8], xmm0
ENDM

PUBLIC xu_params_default
xu_params_default PROC
    XENTER 40h
    test rcx, rcx
    jz  pd_done
    mov rbx, rcx
    mov rcx, rbx
    xor edx, edx
    mov r8d, PARAMS_SIZE
    call xu_memset                 ; 先全部清零
    ; 几何
    PSETI P_QUARTER, 0
    PSETD P_STRAIGHTEN, d_zero
    PSETI P_FLIPH, 0
    PSETI P_FLIPV, 0
    PSETI P_CROPEN, 0
    PSETD P_CROPX, d_zero
    PSETD P_CROPY, d_zero
    PSETD P_CROPW, d_one
    PSETD P_CROPH, d_one
    PSETI P_RESIZEEN, 0
    PSETI P_RESIZEW, 0
    PSETI P_RESIZEH, 0
    PSETI P_RESIZEKEEP, 1
    lea rcx, [rbx+PSTR_COLORSPACE]
    lea rdx, s_srgb
    mov r8d, 32
    call xu_wcscpy
    ; 白平衡
    PSETD P_TEMP, d_6500
    PSETD P_TINT, d_zero
    PSETI P_WBEN, 1
    PSETD P_WBSR, d_zero
    PSETD P_WBSG, d_zero
    PSETD P_WBSB, d_zero
    ; 明暗
    PSETD P_EXPOSURE, d_zero
    PSETD P_CONTRAST, d_zero
    PSETD P_HIGHLIGHTS, d_zero
    PSETD P_SHADOWS, d_zero
    PSETD P_WHITES, d_zero
    PSETD P_BLACKS, d_zero
    PSETD P_BRIGHTNESS, d_zero
    PSETD P_GAMMA, d_one
    PSETD P_BLACKPOINT, d_zero
    PSETD P_WHITEPOINT, d_one
    PSETI P_CURVEEN, 0
    mov rcx, rbx
    add rcx, CURVE_RGB
    call xu_curve_reset
    mov rcx, rbx
    add rcx, CURVE_RED
    call xu_curve_reset
    mov rcx, rbx
    add rcx, CURVE_GREEN
    call xu_curve_reset
    mov rcx, rbx
    add rcx, CURVE_BLUE
    call xu_curve_reset
    ; 颜色
    PSETD P_SAT, d_zero
    PSETD P_VIB, d_zero
    PSETD P_HUE, d_zero
    PSETD P_CBSR, d_zero
    PSETD P_CBSG, d_zero
    PSETD P_CBSB, d_zero
    PSETD P_CBMR, d_zero
    PSETD P_CBMG, d_zero
    PSETD P_CBMB, d_zero
    PSETD P_CBHR, d_zero
    PSETD P_CBHG, d_zero
    PSETD P_CBHB, d_zero
    PSETI P_SPLITEN, 0
    PSETD P_SPLITSH, d_220
    PSETD P_SPLITSS, d_zero
    PSETD P_SPLITHH, d_45
    PSETD P_SPLITHS, d_zero
    PSETD P_SPLITBAL, d_zero
    ; 八色区全部为 0（前面已清零）
    ; 细节
    PSETD P_CLARITY, d_zero
    PSETD P_DEHAZE, d_zero
    PSETD P_TEXTURE, d_zero
    PSETD P_SHARPEN, d_zero
    PSETD P_SHARPENR, d_one
    PSETD P_SHARPENT, d_zero
    PSETD P_DENOISEL, d_zero
    PSETD P_DENOISEC, d_zero
    ; 胶片
    lea rcx, [rbx+PSTR_FILM]
    lea rdx, s_none
    mov r8d, 64
    call xu_wcscpy
    PSETD P_FILMSTR, d_one
    PSETD P_FILMEXP, d_zero
    PSETI P_AUTOEXP, 0
    lea rcx, [rbx+PSTR_PRINT]
    lea rdx, s_none
    mov r8d, 64
    call xu_wcscpy
    PSETD P_PRINTEXP, d_zero
    PSETD P_PRINTY, d_zero
    PSETD P_PRINTM, d_zero
    PSETD P_PREFLASH, d_zero
    PSETI P_GRAINEN, 0
    PSETD P_GRAINAMT, d_25
    PSETD P_GRAINSIZE, d_one
    PSETD P_GRAINROUGH, d_50
    PSETD P_GRAINCOLOR, d_zero
    PSETI P_HALEN, 0
    PSETD P_HALAMT, d_50
    PSETD P_HALSCALE, d_one
    PSETD P_HALPROT, d_4
    PSETI P_GLAREEN, 0
    PSETD P_GLAREAMT, d_50
    PSETD P_GLAARETHR, d_70
    PSETI P_DIFFEN, 0
    PSETI P_DIFFTYPE, 0
    PSETD P_DIFFSTR, d_50
    PSETI P_CMASKEN, 0
    PSETD P_CMASKHI, d_zero
    PSETD P_CMASKSH, d_zero
    PSETI P_SCENEEN, 0
    PSETD P_SCENEHI, d_zero
    PSETD P_SCENESH, d_zero
    PSETD P_SCENEROLL, d_2
    PSETD P_LENSBLUR, d_zero
    PSETI P_EDR, 0
    PSETI P_VIGEN, 0
    PSETD P_VIGAMT, d_zero
    PSETD P_VIGMID, d_50
    PSETD P_VIGFEATHER, d_60
    ; 特效
    PSETI P_EFFECT, 0
    PSETD P_EFFAMT, d_50
    PSETD P_EFFRAD, d_8
    PSETD P_EFFANGLE, d_zero
    PSETI P_POSTER, 8
    PSETI P_THRESH, 128
    PSETI P_THRESHAD, 0
    PSETI P_SOBELOV, 0
    PSETD P_PIXELSIZE, d_12
    mov rax, 0
    mov eax, 4279772756             ; #182654 不透明
    cvtsi2sd xmm0, rax
    movsd qword ptr [rbx+P_DUOSH*8], xmm0
    mov eax, 4294231672             ; #F4C678 不透明
    cvtsi2sd xmm0, rax
    movsd qword ptr [rbx+P_DUOHI*8], xmm0
    PSETD P_SOFTGLOW, d_60
    ; 视觉
    PSETI P_CVEN, 0
    PSETI P_CVGRAY, 1
    PSETI P_GWR, 1
    PSETI P_GWG, 1
    PSETI P_GWB, 1
    PSETI P_MEANRAD, 0
    PSETD P_CVGAMMA, d_one
    PSETI P_CVTONE, 0
    PSETI P_CVPARAM, 50
    PSETI P_FACEDET, 0
    PSETI P_FACEENH, 0
    ; 水印
    PSETI P_WMEN, 0
    lea rcx, [rbx+PSTR_WMTEXT]
    mov word ptr [rcx], 0
    lea rcx, [rbx+PSTR_WMFONT]
    lea rdx, s_yahei
    mov r8d, 64
    call xu_wcscpy
    PSETD P_WMSIZE, d_4
    mov rax, 3539992575             ; 0xD2FFFFFF
    cvtsi2sd xmm0, rax
    movsd qword ptr [rbx+P_WMCOLOR*8], xmm0
    PSETD P_WMOPACITY, d_70
    PSETI P_WMPOS, 8
    PSETD P_WMROT, d_zero
    PSETD P_WMMARGIN, d_3
    PSETI P_WMTILE, 0
    lea rcx, [rbx+PSTR_WMIMAGE]
    mov word ptr [rcx], 0
    PSETD P_WMIMGSCALE, d_15
    ; 导出
    PSETI P_EXQUAL, 95
    lea rcx, [rbx+PSTR_EXFMT]
    lea rdx, s_jpg
    mov r8d, 16
    call xu_wcscpy
    PSETI P_EXMETA, 1
    lea rcx, [rbx+PSTR_EXPATTERN]
    lea rdx, s_pattern
    mov r8d, 128
    call xu_wcscpy
pd_done:
    XLEAVE 40h
xu_params_default ENDP

; void xu_params_copy(dst,src)
PUBLIC xu_params_copy
xu_params_copy PROC
    XENTER 20h
    test rcx, rcx
    jz  pc_done
    test rdx, rdx
    jz  pc_done
    mov r8d, PARAMS_SIZE
    call xu_memcpy
pc_done:
    XLEAVE 20h
xu_params_copy ENDP

; int xu_params_equal(a,b)
PUBLIC xu_params_equal
xu_params_equal PROC
    test rcx, rcx
    jz  pe_null
    test rdx, rdx
    jz  pe_zero
    xor eax, eax
pe_loop:
    cmp eax, PARAMS_SIZE
    jge pe_eq
    mov r8b, byte ptr [rcx+rax]
    cmp r8b, byte ptr [rdx+rax]
    jne pe_zero
    inc eax
    jmp pe_loop
pe_eq:
    mov eax, 1
    ret
pe_null:
    test rdx, rdx
    setz al
    movzx eax, al
    ret
pe_zero:
    xor eax, eax
    ret
xu_params_equal ENDP

; =============================================================================
; 曲线
; =============================================================================
PUBLIC xu_curve_reset
xu_curve_reset PROC
    test rcx, rcx
    jz  cr_done
    mov dword ptr [rcx+CUR_COUNT], 2
    movsd xmm0, d_zero
    movsd qword ptr [rcx+CUR_X], xmm0
    movsd qword ptr [rcx+CUR_Y], xmm0
    movsd xmm0, d_one
    movsd qword ptr [rcx+CUR_X+8], xmm0
    movsd qword ptr [rcx+CUR_Y+8], xmm0
cr_done:
    ret
xu_curve_reset ENDP

PUBLIC xu_curve_set_reset
xu_curve_set_reset PROC
    XENTER 20h
    mov rbx, rcx
    test rbx, rbx
    jz  csr_done
    lea rcx, [rbx+CURVE_RGB]
    call xu_curve_reset
    lea rcx, [rbx+CURVE_RED]
    call xu_curve_reset
    lea rcx, [rbx+CURVE_GREEN]
    call xu_curve_reset
    lea rcx, [rbx+CURVE_BLUE]
    call xu_curve_reset
csr_done:
    XLEAVE 20h
xu_curve_set_reset ENDP

; void xu_curve_normalize(XuCurve* c)
PUBLIC xu_curve_normalize
xu_curve_normalize PROC
    XENTER 40h
    test rcx, rcx
    jz  cn_done
    mov rbx, rcx
    mov eax, dword ptr [rbx+CUR_COUNT]
    cmp eax, 2
    jge cn_1
    mov rcx, rbx
    call xu_curve_reset
    XLEAVE 40h
cn_1:
    cmp eax, 16
    jle cn_2
    mov eax, 16
    mov dword ptr [rbx+CUR_COUNT], eax
cn_2:
    xor esi, esi
cn_clamp:
    cmp esi, dword ptr [rbx+CUR_COUNT]
    jge cn_sort
    movsd xmm0, qword ptr [rbx+CUR_X+rsi*8]
    maxsd xmm0, d_zero
    minsd xmm0, d_one
    movsd qword ptr [rbx+CUR_X+rsi*8], xmm0
    movsd xmm0, qword ptr [rbx+CUR_Y+rsi*8]
    maxsd xmm0, d_zero
    minsd xmm0, d_one
    movsd qword ptr [rbx+CUR_Y+rsi*8], xmm0
    inc esi
    jmp cn_clamp
cn_sort:
    mov esi, 1
cn_sort_loop:
    cmp esi, dword ptr [rbx+CUR_COUNT]
    jge cn_dedupe
    movsd xmm0, qword ptr [rbx+CUR_X+rsi*8] ; kx
    movsd xmm1, qword ptr [rbx+CUR_Y+rsi*8] ; ky
    mov edi, esi
    dec edi
cn_shift:
    cmp edi, 0
    jl  cn_insert
    movsd xmm2, qword ptr [rbx+CUR_X+rdi*8]
    comisd xmm2, xmm0
    jbe cn_insert
    movsd qword ptr [rbx+CUR_X+rdi*8+8], xmm2
    movsd xmm2, qword ptr [rbx+CUR_Y+rdi*8]
    movsd qword ptr [rbx+CUR_Y+rdi*8+8], xmm2
    dec edi
    jmp cn_shift
cn_insert:
    inc edi
    movsd qword ptr [rbx+CUR_X+rdi*8], xmm0
    movsd qword ptr [rbx+CUR_Y+rdi*8], xmm1
    inc esi
    jmp cn_sort_loop
cn_dedupe:
    xor esi, esi                    ; 读下标
    xor edi, edi                    ; 写下标
cn_dloop:
    cmp esi, dword ptr [rbx+CUR_COUNT]
    jge cn_dend
    test edi, edi
    jz  cn_keep
    movsd xmm0, qword ptr [rbx+CUR_X+rsi*8]
    mov eax, edi
    dec eax
    subsd xmm0, qword ptr [rbx+CUR_X+rax*8]
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm0, rax
    comisd xmm0, d_1e4             ; 小于 1e-4 视为重复
    jbe cn_skip
cn_keep:
    movsd xmm0, qword ptr [rbx+CUR_X+rsi*8]
    movsd qword ptr [rbx+CUR_X+rdi*8], xmm0
    movsd xmm0, qword ptr [rbx+CUR_Y+rsi*8]
    movsd qword ptr [rbx+CUR_Y+rdi*8], xmm0
    inc edi
cn_skip:
    inc esi
    jmp cn_dloop
cn_dend:
    mov dword ptr [rbx+CUR_COUNT], edi
    cmp edi, 2
    jge cn_done
    mov rcx, rbx
    call xu_curve_reset
cn_done:
    XLEAVE 40h
xu_curve_normalize ENDP

; double xu_curve_sample(const XuCurve* c,double x)  rcx,xmm0
PUBLIC xu_curve_sample
xu_curve_sample PROC
    XENTER 160h
    test rcx, rcx
    jz  cs_ident
    mov rbx, rcx
    movsd qword ptr [rsp+150h], xmm0 ; 保存 x
    ; 复制到本地并规范化
    lea rcx, [rsp+40h]
    mov rdx, rbx
    mov r8d, CUR_SIZE
    call xu_memcpy
    lea rcx, [rsp+40h]
    call xu_curve_normalize
    lea rbx, [rsp+40h]
    mov eax, dword ptr [rbx+CUR_COUNT]
    test eax, eax
    jle cs_ident2
    movsd xmm0, qword ptr [rsp+150h]
    cmp eax, 1
    jne cs_multi
    movsd xmm0, qword ptr [rbx+CUR_Y] ; 单点
    XLEAVE 160h
cs_multi:
    movsd xmm0, qword ptr [rsp+150h]
    comisd xmm0, qword ptr [rbx+CUR_X]
    ja  cs_right
    movsd xmm0, qword ptr [rbx+CUR_Y]
    XLEAVE 160h
cs_right:
    mov ecx, dword ptr [rbx+CUR_COUNT]
    dec ecx
    comisd xmm0, qword ptr [rbx+CUR_X+rcx*8]
    jb  cs_find
    movsd xmm0, qword ptr [rbx+CUR_Y+rcx*8]
    XLEAVE 160h
cs_find:
    xor esi, esi                    ; 区间下标
cs_findloop:
    mov eax, dword ptr [rbx+CUR_COUNT]
    sub eax, 2
    cmp esi, eax
    jge cs_found
    lea eax, [rsi+1]
    movsd xmm1, qword ptr [rbx+CUR_X+rax*8]
    comisd xmm0, xmm1
    jbe cs_found
    inc esi
    jmp cs_findloop
cs_found:
    movsd xmm2, qword ptr [rbx+CUR_X+rsi*8]     ; x0
    lea eax, [rsi+1]
    movsd xmm3, qword ptr [rbx+CUR_X+rax*8]     ; x1
    movsd xmm4, qword ptr [rbx+CUR_Y+rsi*8]     ; y0
    movsd xmm5, qword ptr [rbx+CUR_Y+rax*8]     ; y1
    movsd xmm6, xmm3
    subsd xmm6, xmm2                            ; h
    comisd xmm6, d_1e6
    jae cs_hok
    movsd xmm6, d_1e6
cs_hok:
    subsd xmm0, xmm2
    divsd xmm0, xmm6                            ; t
    movsd qword ptr [rsp+158h], xmm0            ; 保存 t
    ; d0
    movsd xmm7, xmm5
    subsd xmm7, xmm4
    divsd xmm7, xmm6                            ; 默认 (y1-y0)/h
    test esi, esi
    jz  cs_d1
    movsd xmm0, xmm4
    mov eax, esi
    dec eax
    subsd xmm0, qword ptr [rbx+CUR_Y+rax*8]     ; y0-y[i-1]
    movsd xmm1, xmm2
    subsd xmm1, qword ptr [rbx+CUR_X+rax*8]     ; x0-x[i-1]
    comisd xmm1, d_1e6
    jae cs_d0ok
    movsd xmm1, d_1e6
cs_d0ok:
    divsd xmm0, xmm1
    movsd xmm7, xmm0
cs_d1:
    ; d1
    movsd xmm0, xmm5
    subsd xmm0, xmm4
    divsd xmm0, xmm6
    lea eax, [rsi+2]
    cmp eax, dword ptr [rbx+CUR_COUNT]
    jge cs_d1ok
    movsd xmm1, qword ptr [rbx+CUR_Y+rax*8]
    subsd xmm1, xmm5                            ; y[i+2]-y1
    movsd xmm2, qword ptr [rbx+CUR_X+rax*8]
    lea eax, [rsi+1]
    subsd xmm2, qword ptr [rbx+CUR_X+rax*8]     ; x[i+2]-x1
    comisd xmm2, d_1e6
    jae cs_d1b
    movsd xmm2, d_1e6
cs_d1b:
    divsd xmm1, xmm2
    movsd xmm0, xmm1
cs_d1ok:
    ; 保存 d1
    movsd qword ptr [rsp+160h], xmm0
    ; slope
    movsd xmm1, xmm5
    subsd xmm1, xmm4
    divsd xmm1, xmm6                            ; slope
    ; m0
    movsd xmm2, xmm7
    mulsd xmm2, xmm1
    xorpd xmm3, xmm3
    comisd xmm2, xmm3
    ja  cs_m0ok
    xorpd xmm7, xmm7
cs_m0ok:
    ; m1
    movsd xmm2, qword ptr [rsp+160h]
    mulsd xmm2, xmm1
    comisd xmm2, xmm3
    ja  cs_m1ok
    movsd qword ptr [rsp+160h], xmm3
cs_m1ok:
    ; Hermite 基函数
    movsd xmm0, qword ptr [rsp+158h]            ; t
    movsd xmm2, xmm0
    mulsd xmm2, xmm0                            ; t2
    movsd xmm3, xmm2
    mulsd xmm3, xmm0                            ; t3
    ; h00=2t3-3t2+1
    movsd xmm8, d_2
    mulsd xmm8, xmm3
    movsd xmm9, d_3
    mulsd xmm9, xmm2
    subsd xmm8, xmm9
    addsd xmm8, d_one
    ; h10=t3-2t2+t
    movsd xmm9, xmm3
    movsd xmm10, d_2
    mulsd xmm10, xmm2
    subsd xmm9, xmm10
    addsd xmm9, xmm0
    ; h01=-2t3+3t2
    movsd xmm10, d_3
    mulsd xmm10, xmm2
    movsd xmm11, d_2
    mulsd xmm11, xmm3
    subsd xmm10, xmm11
    ; h11=t3-t2
    movsd xmm11, xmm3
    subsd xmm11, xmm2
    ; v=...
    mulsd xmm8, xmm4
    movsd xmm12, xmm9
    mulsd xmm12, xmm6
    mulsd xmm12, xmm7
    addsd xmm8, xmm12
    mulsd xmm10, xmm5
    addsd xmm8, xmm10
    movsd xmm12, xmm11
    mulsd xmm12, xmm6
    mulsd xmm12, qword ptr [rsp+160h]
    addsd xmm8, xmm12
    maxsd xmm8, d_zero
    minsd xmm8, d_one
    movsd xmm0, xmm8
    XLEAVE 160h
cs_ident:
    XLEAVE 160h
cs_ident2:
    movsd xmm0, qword ptr [rsp+150h]
    XLEAVE 160h
xu_curve_sample ENDP

; void xu_curve_lut(const XuCurve* c,int lut[256])
PUBLIC xu_curve_lut
xu_curve_lut PROC
    XENTER 40h
    test rcx, rcx
    jz  cl_done
    test rdx, rdx
    jz  cl_done
    mov rbx, rcx
    mov rsi, rdx
    xor edi, edi
cl_loop:
    cmp edi, 256
    jge cl_done
    cvtsi2sd xmm0, edi
    divsd xmm0, d_255
    mov rcx, rbx
    call xu_curve_sample
    mulsd xmm0, d_255
    addsd xmm0, d_half
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge cl_c1
    xor eax, eax
cl_c1:
    cmp eax, 255
    jle cl_c2
    mov eax, 255
cl_c2:
    mov dword ptr [rsi+rdi*4], eax
    inc edi
    jmp cl_loop
cl_done:
    XLEAVE 40h
xu_curve_lut ENDP

; =============================================================================
; JSON 输出
; =============================================================================
; 内部：写一个字符（rcx=sb, edx=char）
p_putc PROC
    sub rsp, 28h
    mov dword ptr [rsp+20h], edx
    mov byte ptr [rsp+24h], 0
    lea rdx, [rsp+20h]
    call xu_sb_append
    add rsp, 28h
    ret
p_putc ENDP

; 内部：写一个 double（rcx=sb, xmm0=值）
p_putnum PROC
    sub rsp, 68h
    mov qword ptr [rsp+50h], rcx
    lea rcx, [rsp+20h]
    call xu_ftoa
    mov rcx, qword ptr [rsp+50h]
    lea rdx, [rsp+20h]
    call xu_sb_append
    add rsp, 68h
    ret
p_putnum ENDP

; 内部：写曲线数组（rcx=sb, rdx=curve*）
p_putcurve PROC
    XENTER 140h
    mov rbx, rcx
    mov rsi, rdx
    mov rcx, rbx
    mov edx, '['
    call p_putc
    ; 复制并规范化
    lea rdi, [rsp+40h]
    mov rcx, rdi
    mov rdx, rsi
    mov r8d, CUR_SIZE
    call xu_memcpy
    mov rcx, rdi
    call xu_curve_normalize
    xor r12d, r12d
pc_loop:
    cmp r12d, dword ptr [rdi+CUR_COUNT]
    jge pc_end
    test r12d, r12d
    jz  pc_nocomma
    mov rcx, rbx
    mov edx, ','
    call p_putc
pc_nocomma:
    mov rcx, rbx
    mov edx, '{'
    call p_putc
    ; "x":
    lea rdx, [c_qx]
    mov rcx, rbx
    call xu_sb_append
    movsd xmm0, qword ptr [rdi+CUR_X+r12*8]
    mov rcx, rbx
    call p_putnum
    ; ,"y":
    lea rdx, [c_qy]
    mov rcx, rbx
    call xu_sb_append
    movsd xmm0, qword ptr [rdi+CUR_Y+r12*8]
    mov rcx, rbx
    call p_putnum
    mov rcx, rbx
    mov edx, '}'
    call p_putc
    inc r12d
    jmp pc_loop
pc_end:
    mov rcx, rbx
    mov edx, ']'
    call p_putc
    XLEAVE 140h
p_putcurve ENDP

.data
c_qx db ',"x":',0
c_qy db ',"y":',0
c_hex2 db '0123456789abcdef',0

; void xu_params_to_json(const XuParams* p,XuStr* sb)
PUBLIC xu_params_to_json
xu_params_to_json PROC
    XENTER 90h
    test rcx, rcx
    jz  tj_done
    test rdx, rdx
    jz  tj_done
    mov rbx, rcx                    ; 参数
    mov rsi, rdx                    ; 字符串缓冲
    mov dword ptr [rsp+50h], 1      ; first 标记
    mov rcx, rsi
    mov edx, '{'
    call p_putc
    lea r12, [ftab]
    xor r13d, r13d
tj_loop:
    cmp r13d, FT_COUNT
    jge tj_curves
    ; 逗号
    cmp dword ptr [rsp+50h], 0
    jne tj_nocomma
    mov rcx, rsi
    mov edx, ','
    call p_putc
tj_nocomma:
    mov dword ptr [rsp+50h], 0
    ; "name":
    mov rcx, rsi
    mov edx, '"'
    call p_putc
    mov rcx, rsi
    mov rdx, r12                    ; 名字 ASCII
    call xu_sb_append
    mov rcx, rsi
    mov edx, '"'
    call p_putc
    mov rcx, rsi
    mov edx, ':'
    call p_putc
    ; 按类型输出
    mov eax, dword ptr [r12+24]     ; kind
    mov edi, dword ptr [r12+28]     ; idx
    cmp eax, 0
    jne tj_not0
    movsd xmm0, qword ptr [rbx+rdi*8]
    mov rcx, rsi
    call p_putnum
    jmp tj_next
tj_not0:
    cmp eax, 2
    jne tj_not2
    movsd xmm0, qword ptr [rbx+rdi*8]
    mov rcx, rsi
    call p_putnum
    jmp tj_next
tj_not2:
    cmp eax, 1
    jne tj_not1
    movsd xmm1, qword ptr [rbx+rdi*8]
    xorpd xmm0, xmm0
    comisd xmm1, xmm0
    ja  tj_true
    lea rdx, [lit_false]
    jmp tj_boolout
tj_true:
    lea rdx, [lit_true]
tj_boolout:
    mov rcx, rsi
    call xu_sb_append
    jmp tj_next
tj_not1:
    cmp eax, 3
    jne tj_not3
    ; 字符串
    mov rcx, rsi
    mov edx, '"'
    call p_putc
    mov eax, edi
    lea rdx, [stroffs]
    mov rcx, qword ptr [rdx+rax*8]
    add rcx, rbx
    mov rdx, rcx
    mov rcx, rsi
    call xu_sb_append_escaped_w
    mov rcx, rsi
    mov edx, '"'
    call p_putc
    jmp tj_next
tj_not3:
    cmp eax, 4
    jne tj_not4
    ; 三元组
    mov rcx, rsi
    mov edx, '['
    call p_putc
    xor r14d, r14d
tj_tloop:
    cmp r14d, 3
    jge tj_tend
    test r14d, r14d
    jz  tj_t1
    mov rcx, rsi
    mov edx, ','
    call p_putc
tj_t1:
    lea eax, [rdi+r14]
    movsd xmm0, qword ptr [rbx+rax*8]
    mov rcx, rsi
    call p_putnum
    inc r14d
    jmp tj_tloop
tj_tend:
    mov rcx, rsi
    mov edx, ']'
    call p_putc
    jmp tj_next
tj_not4:
    cmp eax, 5
    jne tj_next
    ; 八色区
    mov rcx, rsi
    mov edx, '['
    call p_putc
    xor r14d, r14d
tj_hloop:
    cmp r14d, 8
    jge tj_hend
    test r14d, r14d
    jz  tj_h1
    mov rcx, rsi
    mov edx, ','
    call p_putc
tj_h1:
    mov rcx, rsi
    mov edx, '['
    call p_putc
    xor r15d, r15d
tj_h2:
    cmp r15d, 3
    jge tj_h3
    test r15d, r15d
    jz  tj_h4
    mov rcx, rsi
    mov edx, ','
    call p_putc
tj_h4:
    mov eax, r14d
    imul eax, 3
    add eax, r15d
    add eax, edi                    ; idx 已是 48
    movsd xmm0, qword ptr [rbx+rax*8]
    mov rcx, rsi
    call p_putnum
    inc r15d
    jmp tj_h2
tj_h3:
    mov rcx, rsi
    mov edx, ']'
    call p_putc
    inc r14d
    jmp tj_hloop
tj_hend:
    mov rcx, rsi
    mov edx, ']'
    call p_putc
tj_next:
    add r12, FT_SIZE
    inc r13d
    jmp tj_loop
tj_curves:
    ; ,"curve":{...}
    lea rdx, [c_curve_head]
    mov rcx, rsi
    call xu_sb_append
    movsd xmm1, qword ptr [rbx+P_CURVEEN*8]
    xorpd xmm0, xmm0
    comisd xmm1, xmm0
    ja  tj_cvtrue
    lea rdx, [lit_false]
    jmp tj_cvout
tj_cvtrue:
    lea rdx, [lit_true]
tj_cvout:
    mov rcx, rsi
    call xu_sb_append
    ; 四条曲线
    lea rdx, [c_curve_rgb]
    mov rcx, rsi
    call xu_sb_append
    lea rcx, [rbx+CURVE_RGB]
    mov rdx, rcx
    mov rcx, rsi
    call p_putcurve
    lea rdx, [c_curve_red]
    mov rcx, rsi
    call xu_sb_append
    lea rcx, [rbx+CURVE_RED]
    mov rdx, rcx
    mov rcx, rsi
    call p_putcurve
    lea rdx, [c_curve_green]
    mov rcx, rsi
    call xu_sb_append
    lea rcx, [rbx+CURVE_GREEN]
    mov rdx, rcx
    mov rcx, rsi
    call p_putcurve
    lea rdx, [c_curve_blue]
    mov rcx, rsi
    call xu_sb_append
    lea rcx, [rbx+CURVE_BLUE]
    mov rdx, rcx
    mov rcx, rsi
    call p_putcurve
    mov rcx, rsi
    mov edx, '}'
    call p_putc
    mov rcx, rsi
    mov edx, '}'
    call p_putc
tj_done:
    XLEAVE 90h
xu_params_to_json ENDP

.data
c_curve_head db ',"curve":{"enabled":',0
c_curve_rgb  db ',"rgb":',0
c_curve_red  db ',"red":',0
c_curve_green db ',"green":',0
c_curve_blue db ',"blue":',0

; =============================================================================
; JSON 读取
; =============================================================================
; 内部：读一条曲线数组（rcx=curve*, rdx=XuJson arr）
p_read_curve PROC
    XENTER 50h
    mov rbx, rcx
    mov rsi, rdx
    mov rcx, rsi
    call xu_json_arr_count
    cmp eax, 2
    jl  prc_done
    cmp eax, 16
    jle prc_1
    mov eax, 16
prc_1:
    mov r12d, eax                   ; 点数
    xor r13d, r13d                  ; i
    xor r14d, r14d                  ; 写入数
prc_loop:
    cmp r13d, r12d
    jge prc_fin
    mov rcx, rsi
    mov edx, r13d
    call xu_json_arr_at
    test rax, rax
    jz  prc_next
    cmp dword ptr [rax], 5          ; 必须是对象
    jne prc_next
    mov r15, rax
    mov rcx, r15
    lea rdx, [k_x]
    xorpd xmm0, xmm0
    call xu_json_get_num
    movsd qword ptr [rbx+CUR_X+r14*8], xmm0
    mov rcx, r15
    lea rdx, [k_y]
    xorpd xmm0, xmm0
    call xu_json_get_num
    movsd qword ptr [rbx+CUR_Y+r14*8], xmm0
    inc r14d
prc_next:
    inc r13d
    jmp prc_loop
prc_fin:
    cmp r14d, 2
    jl  prc_done
    mov dword ptr [rbx+CUR_COUNT], r14d
    mov rcx, rbx
    call xu_curve_normalize
prc_done:
    XLEAVE 50h
p_read_curve ENDP

; void xu_params_from_json(XuParams* p,const XuJson* obj)
PUBLIC xu_params_from_json
xu_params_from_json PROC
    XENTER 0C0h
    test rcx, rcx
    jz  fj_done
    test rdx, rdx
    jz  fj_done
    mov rbx, rcx
    mov rsi, rdx
    lea r12, [ftab]
    xor r13d, r13d
fj_loop:
    cmp r13d, FT_COUNT
    jge fj_curve
    ; 名字转宽
    mov rcx, r12
    lea rdx, [rsp+60h]
    mov r8d, 64
    call xu_utf8_to_wide
    mov rcx, rsi
    lea rdx, [rsp+60h]
    call xu_json_get
    test rax, rax
    jz  fj_next
    mov r14, rax                    ; 节点
    mov eax, dword ptr [r12+24]     ; kind
    mov edi, dword ptr [r12+28]     ; idx
    cmp dword ptr [r14], 2          ; 数字
    jne fj_str
    cmp eax, 0
    je  fj_num
    cmp eax, 2
    je  fj_num
    jmp fj_next
fj_num:
    movsd xmm0, qword ptr [r14+8]
    movsd qword ptr [rbx+rdi*8], xmm0
    jmp fj_next
fj_str:
    cmp dword ptr [r14], 1          ; 布尔
    jne fj_str2
    cmp eax, 1
    jne fj_next
    mov ecx, dword ptr [r14+4]
    cvtsi2sd xmm0, ecx
    movsd qword ptr [rbx+rdi*8], xmm0
    jmp fj_next
fj_str2:
    cmp dword ptr [r14], 3          ; 字符串
    jne fj_arr
    cmp eax, 3
    jne fj_next
    mov rax, qword ptr [r14+16]
    test rax, rax
    jz  fj_next
    mov rdx, rax
    mov eax, edi
    lea rcx, [stroffs]
    mov rcx, qword ptr [rcx+rax*8]
    add rcx, rbx
    lea rax, [strcaps]
    mov r8d, dword ptr [rax+rdi*4]
    call xu_wcscpy
    jmp fj_next
fj_arr:
    cmp dword ptr [r14], 4          ; 数组
    jne fj_next
    cmp eax, 4
    jne fj_hsl
    ; 三元组
    mov rcx, r14
    call xu_json_arr_count
    cmp eax, 3
    jl  fj_next
    xor r15d, r15d
fj_tloop:
    cmp r15d, 3
    jge fj_next
    lea eax, [rdi+r15]
    movsd xmm0, qword ptr [rbx+rax*8]
    mov rcx, r14
    mov edx, r15d
    call xu_json_num_at
    lea eax, [rdi+r15]
    movsd qword ptr [rbx+rax*8], xmm0
    inc r15d
    jmp fj_tloop
fj_hsl:
    cmp eax, 5
    jne fj_next
    xor r15d, r15d                  ; band
fj_hloop:
    cmp r15d, 8
    jge fj_next
    mov rcx, r14
    mov edx, r15d
    call xu_json_arr_at
    test rax, rax
    jz  fj_hnext
    mov dword ptr [rsp+58h], r15d   ; 先保存 band
    mov r15, rax                    ; 再占用 r15 存子数组
    mov rcx, r15
    call xu_json_arr_count
    cmp eax, 3
    jl  fj_hrestore
    xor r8d, r8d                    ; 通道
fj_h2:
    cmp r8d, 3
    jge fj_hrestore
    mov dword ptr [rsp+5Ch], r8d
    mov eax, dword ptr [rsp+58h]
    imul eax, 3
    add eax, r8d
    add eax, edi
    movsd xmm0, qword ptr [rbx+rax*8]
    mov rcx, r15
    mov edx, r8d
    call xu_json_num_at
    mov r8d, dword ptr [rsp+5Ch]
    mov eax, dword ptr [rsp+58h]
    imul eax, 3
    add eax, r8d
    add eax, edi
    movsd qword ptr [rbx+rax*8], xmm0
    inc r8d
    jmp fj_h2
fj_hrestore:
    mov r15d, dword ptr [rsp+58h]
fj_hnext:
    inc r15d
    jmp fj_hloop
fj_next:
    add r12, FT_SIZE
    inc r13d
    jmp fj_loop
fj_curve:
    ; 曲线对象
    mov rcx, rsi
    lea rdx, [k_curve]
    call xu_json_get
    test rax, rax
    jz  fj_done
    cmp dword ptr [rax], 5
    jne fj_done
    mov r14, rax
    ; enabled
    mov rcx, r14
    lea rdx, [k_enabled]
    movsd xmm0, qword ptr [rbx+P_CURVEEN*8]
    call xu_json_get_num
    movsd qword ptr [rbx+P_CURVEEN*8], xmm0
    ; 四条曲线
    mov rcx, r14
    lea rdx, [k_rgb]
    call xu_json_get
    test rax, rax
    jz  fj_red
    lea rcx, [rbx+CURVE_RGB]
    mov rdx, rax
    call p_read_curve
fj_red:
    mov rcx, r14
    lea rdx, [k_red]
    call xu_json_get
    test rax, rax
    jz  fj_green
    lea rcx, [rbx+CURVE_RED]
    mov rdx, rax
    call p_read_curve
fj_green:
    mov rcx, r14
    lea rdx, [k_green]
    call xu_json_get
    test rax, rax
    jz  fj_blue
    lea rcx, [rbx+CURVE_GREEN]
    mov rdx, rax
    call p_read_curve
fj_blue:
    mov rcx, r14
    lea rdx, [k_blue]
    call xu_json_get
    test rax, rax
    jz  fj_done
    lea rcx, [rbx+CURVE_BLUE]
    mov rdx, rax
    call p_read_curve
fj_done:
    XLEAVE 0C0h
xu_params_from_json ENDP

END
