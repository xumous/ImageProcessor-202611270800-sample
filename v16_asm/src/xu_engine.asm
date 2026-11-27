; =============================================================================
; xu_engine.asm —— 渲染流水线、设置、预设、33³ LUT、文件名模板、保存
; 作者：徐某
; 流水线顺序写死在这里，谁也别想偷偷改：
; 几何 → 白平衡 → 曝光 → 胶片 → 明暗/曲线 → 颜色 → 细节 → 特效 → CV
; → 颗粒 → 水印 → 色彩空间 → 缩放。
; =============================================================================
option casemap:none
include xu_defs.inc

EXTERN xu_image_new:PROC
EXTERN xu_image_clone:PROC
EXTERN xu_image_unref:PROC
EXTERN xu_image_resample:PROC
EXTERN xu_image_fit_preview:PROC
EXTERN xu_image_rotate_quarter:PROC
EXTERN xu_image_flip:PROC
EXTERN xu_image_rotate_free:PROC
EXTERN xu_image_crop:PROC
EXTERN xu_image_blend:PROC
EXTERN xu_image_save:PROC
EXTERN xu_image_save_tiff16:PROC
EXTERN xu_image_save_ico:PROC
EXTERN xu_image_from_file:PROC
EXTERN xu_malloc:PROC
EXTERN xu_free:PROC
EXTERN xu_memcpy:PROC
EXTERN xu_memset:PROC
EXTERN xu_wcscpy:PROC
EXTERN xu_wcscat:PROC
EXTERN xu_wcslen:PROC
EXTERN xu_wcscmp:PROC
EXTERN xu_wcsicmp:PROC
EXTERN xu_wcsrchr:PROC
EXTERN xu_path_stem:PROC
EXTERN xu_path_dirname:PROC
EXTERN xu_path_basename:PROC
EXTERN xu_ftoa:PROC
EXTERN xu_utf8_to_wide:PROC
EXTERN xu_wide_to_utf8:PROC
EXTERN xu_u64toa:PROC
EXTERN xu_clamp_i:PROC
EXTERN xu_round_i:PROC
EXTERN xu_imin:PROC
EXTERN xu_imax:PROC
EXTERN xu_sb_init:PROC
EXTERN xu_sb_free:PROC
EXTERN xu_sb_append:PROC
EXTERN xu_sb_append_w:PROC
EXTERN xu_sb_append_n:PROC
EXTERN xu_ini_get_int:PROC
EXTERN xu_ini_set_int:PROC
EXTERN xu_ini_get_str:PROC
EXTERN xu_ini_set_str:PROC
EXTERN xu_pow:PROC
EXTERN xu_unit_to_byte:PROC
EXTERN xu_file_exists:PROC
EXTERN xu_file_write_all:PROC
EXTERN xu_file_read:PROC
EXTERN xu_now_ms:PROC
EXTERN xu_get_preset_dir:PROC
EXTERN xu_log_utf8:PROC
EXTERN xu_log_path:PROC
EXTERN xu_json_parse_file:PROC
EXTERN xu_json_free:PROC
EXTERN xu_json_get:PROC
EXTERN xu_json_is_obj:PROC
EXTERN xu_json_is_arr:PROC
EXTERN xu_json_get_str:PROC
EXTERN xu_json_get_bool:PROC

EXTERN xu_params_default:PROC
EXTERN xu_params_copy:PROC
EXTERN xu_params_to_json:PROC
EXTERN xu_params_from_json:PROC
EXTERN xu_curve_lut:PROC
EXTERN xu_curve_reset:PROC
EXTERN xu_curve_set_reset:PROC

EXTERN xu_ops_apply_channel_luts:PROC
EXTERN xu_ops_exposure:PROC
EXTERN xu_ops_brightness_contrast:PROC
EXTERN xu_ops_highlights_shadows:PROC
EXTERN xu_ops_white_balance:PROC
EXTERN xu_ops_color_adjust:PROC
EXTERN xu_ops_gamma:PROC
EXTERN xu_ops_grayscale:PROC
EXTERN xu_ops_box_blur:PROC
EXTERN xu_ops_mean_filter:PROC
EXTERN xu_ops_gaussian_blur:PROC
EXTERN xu_ops_motion_blur:PROC
EXTERN xu_ops_radial_blur:PROC
EXTERN xu_ops_unsharp_mask:PROC
EXTERN xu_ops_denoise:PROC
EXTERN xu_ops_clarity:PROC
EXTERN xu_ops_dehaze:PROC
EXTERN xu_ops_convolve3x3:PROC
EXTERN xu_ops_sobel:PROC
EXTERN xu_ops_sobel_overlay:PROC
EXTERN xu_ops_threshold_fixed:PROC
EXTERN xu_ops_threshold_adaptive:PROC
EXTERN xu_ops_posterize:PROC
EXTERN xu_ops_pseudocolor:PROC
EXTERN xu_ops_tone_log:PROC
EXTERN xu_ops_invert:PROC
EXTERN xu_ops_contrast_stretch:PROC
EXTERN xu_ops_pixelate:PROC
EXTERN xu_ops_emboss:PROC
EXTERN xu_ops_sketch:PROC
EXTERN xu_ops_duotone:PROC
EXTERN xu_ops_vignette:PROC
EXTERN xu_ops_soft_glow:PROC
EXTERN xu_ops_halation:PROC
EXTERN xu_ops_glare:PROC
EXTERN xu_ops_diffusion:PROC
EXTERN xu_ops_scene_latitude:PROC
EXTERN xu_ops_contrast_mask:PROC
EXTERN xu_ops_film_grain:PROC
EXTERN xu_ops_hsl_bands:PROC
EXTERN xu_ops_split_tone:PROC
EXTERN xu_ops_color_balance:PROC
EXTERN xu_ops_convert_color_space:PROC
EXTERN xu_ops_detect_face:PROC
EXTERN xu_ops_watermark:PROC
EXTERN xu_ops_histogram:PROC
EXTERN xu_film_apply:PROC

EXTERN wsprintfW:PROC
EXTERN GetLocalTime:PROC
EXTERN FindFirstFileW:PROC
EXTERN FindNextFileW:PROC
EXTERN FindClose:PROC
EXTERN DeleteFileW:PROC
includelib user32.lib

.const
align 8
e_zero   REAL8 0.0
e_one    REAL8 1.0
e_half   REAL8 0.5
e_two    REAL8 2.0
e_three  REAL8 3.0
e_100    REAL8 100.0
e_255    REAL8 255.0
e_0001   REAL8 0.0001
e_1e6    REAL8 0.000001
e_09     REAL8 0.9
e_15     REAL8 1.5
e_03     REAL8 0.3
e_12     REAL8 1.2
e_03f    REAL8 0.03
e_036    REAL8 0.36
e_015    REAL8 0.15
e_06     REAL8 0.6
e_05     REAL8 0.5
e_0p999  REAL8 0.999
e_01     REAL8 0.01
e_045    REAL8 0.45
e_0p35   REAL8 0.35
e_16     REAL8 16.0
e_25     REAL8 25.0
e_45     REAL8 45.0

.data
g_rimg dq 0
s_general   dw 'G','e','n','e','r','a','l',0
s_recent    dw 'R','e','c','e','n','t',0
s_theme     dw 'T','h','e','m','e',0
s_glass     dw 'G','l','a','s','s','O','p','a','c','i','t','y',0
s_preview   dw 'P','r','e','v','i','e','w','E','d','g','e',0
s_threads   dw 'T','h','r','e','a','d','s',0
s_undo      dw 'U','n','d','o','L','e','v','e','l','s',0
s_winw      dw 'W','i','n','d','o','w','W','i','d','t','h',0
s_winh      dw 'W','i','n','d','o','w','H','e','i','g','h','t',0
s_expq      dw 'E','x','p','o','r','t','Q','u','a','l','i','t','y',0
s_expdir    dw 'E','x','p','o','r','t','D','i','r',0
s_expfmt    dw 'E','x','p','o','r','t','F','o','r','m','a','t',0
s_recentcnt dw 'R','e','c','e','n','t','C','o','u','n','t',0
s_jpg       dw 'j','p','g',0
s_png       dw 'p','n','g',0
s_bmp       dw 'b','m','p',0
s_tif       dw 't','i','f',0
s_ico       dw 'i','c','o',0
s_none      dw 'n','o','n','e',0
s_srgb      dw 's','R','G','B',0
s_title     db 'TITLE "XuVision Studio LUT"',10,0
s_lut       db 'LUT_3D_SIZE ',0
s_dmin      db 'DOMAIN_MIN 0.0 0.0 0.0',10,0
s_dmax      db 'DOMAIN_MAX 1.0 1.0 1.0',10,0
s_nl        db 10,0
s_space     db ' ',0
s_p1        db '{"name":"',0
s_p2        db '","author":"',0
s_xumo      db 0E5h,0BEh,090h,0E6h,09Fh,090h,0
s_p3        db '","version":1,"params":',0
s_p4        db '}',0
s_curve     db '"curve"',0
s_params    db '"params"',0
s_name      db '"name"',0
s_default   db 'preset',0
s_err_noname db 'preset name empty',0
s_err_nofile db 'cannot create file',0

.code

; =============================================================================
; 设置
; =============================================================================
PUBLIC xu_settings_default
xu_settings_default PROC
    XENTER 20h
    test rcx, rcx
    jz  sd_done
    mov rbx, rcx
    mov rcx, rbx
    xor edx, edx
    mov r8d, SET_SIZE
    call xu_memset
    mov dword ptr [rbx+SET_THEME], 1
    mov dword ptr [rbx+SET_GLASS], 82
    mov dword ptr [rbx+SET_PREVIEW], 1400
    mov dword ptr [rbx+SET_THREADS], 0
    mov dword ptr [rbx+SET_UNDO], 60
    mov dword ptr [rbx+SET_WINW], 1360
    mov dword ptr [rbx+SET_WINH], 860
    mov dword ptr [rbx+SET_EXPORTQ], 95
    lea rcx, [rbx+SET_EXFMT]
    lea rdx, [s_jpg]
    mov r8d, 16
    call xu_wcscpy
sd_done:
    XLEAVE 20h
xu_settings_default ENDP

PUBLIC xu_settings_load
xu_settings_load PROC
    XENTER 40h
    test rcx, rcx
    jz  sl_done
    mov rbx, rcx
    mov rcx, rbx
    call xu_settings_default
    mov rcx, rbx
    mov edx, dword ptr [rbx+SET_THEME]
    lea rcx, [s_general]
    lea rdx, [s_theme]
    mov r8d, 1
    call xu_ini_get_int
    mov dword ptr [rbx+SET_THEME], eax
    lea rcx, [s_general]
    lea rdx, [s_glass]
    mov r8d, 82
    call xu_ini_get_int
    mov dword ptr [rbx+SET_GLASS], eax
    lea rcx, [s_general]
    lea rdx, [s_preview]
    mov r8d, 1400
    call xu_ini_get_int
    mov dword ptr [rbx+SET_PREVIEW], eax
    lea rcx, [s_general]
    lea rdx, [s_threads]
    xor r8d, r8d
    call xu_ini_get_int
    mov dword ptr [rbx+SET_THREADS], eax
    lea rcx, [s_general]
    lea rdx, [s_undo]
    mov r8d, 60
    call xu_ini_get_int
    mov dword ptr [rbx+SET_UNDO], eax
    lea rcx, [s_general]
    lea rdx, [s_winw]
    mov r8d, 1360
    call xu_ini_get_int
    mov dword ptr [rbx+SET_WINW], eax
    lea rcx, [s_general]
    lea rdx, [s_winh]
    mov r8d, 860
    call xu_ini_get_int
    mov dword ptr [rbx+SET_WINH], eax
    lea rcx, [s_general]
    lea rdx, [s_expq]
    mov r8d, 95
    call xu_ini_get_int
    mov dword ptr [rbx+SET_EXPORTQ], eax
    lea rcx, [s_general]
    lea rdx, [s_expdir]
    lea r8, [s_none]
    lea r9, [rbx+SET_EXPORTDIR]
    mov r10d, 1024
    call xu_ini_get_str
    lea rcx, [s_general]
    lea rdx, [s_expfmt]
    lea r8, [s_jpg]
    lea r9, [rbx+SET_EXFMT]
    mov r10d, 16
    call xu_ini_get_str
    lea rcx, [s_general]
    lea rdx, [s_recentcnt]
    xor r8d, r8d
    call xu_ini_get_int
    mov dword ptr [rbx+SET_RECENTCNT], eax
    cmp eax, 0
    jge sl_r1
    xor eax, eax
sl_r1:
    cmp eax, 12
    jle sl_r2
    mov eax, 12
sl_r2:
    mov dword ptr [rbx+SET_RECENTCNT], eax
    xor r12d, r12d
sl_loop:
    cmp r12d, dword ptr [rbx+SET_RECENTCNT]
    jge sl_done
    mov eax, r12d
    imul eax, 1024
    lea r15, [rbx+SET_RECENT]
    add r15, rax
    lea rcx, [rsp+40h]
    lea rdx, [s_recentkey]
    mov r8d, r12d
    call wsprintfW
    lea rcx, [s_recent]
    lea rdx, [rsp+40h]
    lea r8, [s_none]
    mov r9, r15
    mov r10d, 1024
    call xu_ini_get_str
    inc r12d
    jmp sl_loop
sl_done:
    XLEAVE 40h
xu_settings_load ENDP

PUBLIC xu_settings_save
xu_settings_save PROC
    XENTER 30h
    test rcx, rcx
    jz  ss_done
    mov rbx, rcx
    lea rcx, [s_general]
    lea rdx, [s_theme]
    mov r8d, dword ptr [rbx+SET_THEME]
    call xu_ini_set_int
    lea rcx, [s_general]
    lea rdx, [s_glass]
    mov r8d, dword ptr [rbx+SET_GLASS]
    call xu_ini_set_int
    lea rcx, [s_general]
    lea rdx, [s_preview]
    mov r8d, dword ptr [rbx+SET_PREVIEW]
    call xu_ini_set_int
    lea rcx, [s_general]
    lea rdx, [s_threads]
    mov r8d, dword ptr [rbx+SET_THREADS]
    call xu_ini_set_int
    lea rcx, [s_general]
    lea rdx, [s_undo]
    mov r8d, dword ptr [rbx+SET_UNDO]
    call xu_ini_set_int
    lea rcx, [s_general]
    lea rdx, [s_winw]
    mov r8d, dword ptr [rbx+SET_WINW]
    call xu_ini_set_int
    lea rcx, [s_general]
    lea rdx, [s_winh]
    mov r8d, dword ptr [rbx+SET_WINH]
    call xu_ini_set_int
    lea rcx, [s_general]
    lea rdx, [s_expq]
    mov r8d, dword ptr [rbx+SET_EXPORTQ]
    call xu_ini_set_int
    lea rcx, [s_general]
    lea rdx, [s_expdir]
    lea r8, [rbx+SET_EXPORTDIR]
    call xu_ini_set_str
    lea rcx, [s_general]
    lea rdx, [s_expfmt]
    lea r8, [rbx+SET_EXFMT]
    call xu_ini_set_str
    lea rcx, [s_general]
    lea rdx, [s_recentcnt]
    mov r8d, dword ptr [rbx+SET_RECENTCNT]
    call xu_ini_set_int
    xor r12d, r12d
ss_loop:
    cmp r12d, dword ptr [rbx+SET_RECENTCNT]
    jge ss_done
    cmp r12d, 12
    jge ss_done
    lea rcx, [rsp+40h]
    lea rdx, [s_recentkey]
    mov r8d, r12d
    call wsprintfW
    mov eax, r12d
    imul eax, 1024
    lea r8, [rbx+SET_RECENT]
    add r8, rax
    lea rcx, [s_recent]
    lea rdx, [rsp+40h]
    call xu_ini_set_str
    inc r12d
    jmp ss_loop
ss_done:
    XLEAVE 30h
xu_settings_save ENDP

PUBLIC xu_settings_add_recent
xu_settings_add_recent PROC
    XENTER 40h
    test rcx, rcx
    jz  ar_done
    test rdx, rdx
    jz  ar_done
    cmp word ptr [rdx], 0
    je  ar_done
    mov rbx, rcx
    mov r12, rdx
    mov eax, dword ptr [rbx+SET_RECENTCNT]
    mov dword ptr [rsp+40h], eax
    xor r13d, r13d
    xor r14d, r14d                  ; found
    mov r15d, -1
ar_find:
    cmp r13d, dword ptr [rbx+SET_RECENTCNT]
    jge ar_found
    mov ecx, 1024
    imul ecx, r13d
    lea rcx, [rbx+SET_RECENT]
    add rcx, rcx
    ; 上面的 lea 已包含基址，这里修正
    lea rcx, [rbx+SET_RECENT]
    mov eax, r13d
    imul eax, 1024
    add rcx, rax
    mov rdx, r12
    call xu_wcsicmp
    test eax, eax
    jz  ar_hit
    inc r13d
    jmp ar_find
ar_hit:
    mov r15d, r13d
ar_found:
    cmp r15d, 0
    jl  ar_new
    ; 前移
    mov esi, r15d
ar_shift:
    test esi, esi
    jle ar_place
    mov eax, esi
    dec eax
    imul eax, 1024
    lea rcx, [rbx+SET_RECENT]
    add rcx, rax
    mov eax, esi
    imul eax, 1024
    lea rdx, [rbx+SET_RECENT]
    add rdx, rax
    mov r8d, 1024
    call xu_memcpy
    dec esi
    jmp ar_shift
ar_new:
    mov eax, dword ptr [rbx+SET_RECENTCNT]
    cmp eax, 12
    jge ar_shiftnew
    inc eax
    mov dword ptr [rbx+SET_RECENTCNT], eax
ar_shiftnew:
    mov esi, dword ptr [rbx+SET_RECENTCNT]
    dec esi
ar_shift2:
    test esi, esi
    jle ar_place
    mov eax, esi
    dec eax
    imul eax, 1024
    lea rcx, [rbx+SET_RECENT]
    add rcx, rax
    ; 目标是 eax+1024
    mov rdx, rcx
    add rdx, 1024
    mov r8d, 1024
    call xu_memcpy
    dec esi
    jmp ar_shift2
ar_place:
    lea rcx, [rbx+SET_RECENT]
    mov rdx, r12
    mov r8d, 1024
    call xu_wcscpy
ar_done:
    XLEAVE 40h
xu_settings_add_recent ENDP

; =============================================================================
; 预设
; =============================================================================
; 内置预设：index 0..7 依次套用参数（rcx=目标参数块）
PUBLIC xu_preset_builtin
xu_preset_builtin PROC
    XENTER 40h
    mov rbx, rcx
    test rbx, rbx
    jz  pb_done
    mov r12d, edx                   ; index
    mov rcx, rbx
    call xu_params_default
    cmp r12d, 0
    jne pb_1
    ; 自然通透
    movsd xmm0, e_015
    movsd qword ptr [rbx+P_EXPOSURE*8], xmm0
    movsd xmm0, e_12
    movsd qword ptr [rbx+P_CONTRAST*8], xmm0
    movsd xmm0, qword ptr [e_m18]
    movsd qword ptr [rbx+P_HIGHLIGHTS*8], xmm0
    movsd xmm0, e_22
    movsd qword ptr [rbx+P_SHADOWS*8], xmm0
    movsd xmm0, e_6
    movsd qword ptr [rbx+P_SAT*8], xmm0
    movsd xmm0, e_18
    movsd qword ptr [rbx+P_VIB*8], xmm0
    movsd xmm0, e_10
    movsd qword ptr [rbx+P_CLARITY*8], xmm0
    movsd xmm0, e_35
    movsd qword ptr [rbx+P_SHARPEN*8], xmm0
    movsd xmm0, e_10
    movsd qword ptr [rbx+P_DENOISEL*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_VIGEN*8], xmm0
    movsd xmm0, e_12
    movsd qword ptr [rbx+P_VIGAMT*8], xmm0
    XLEAVE 40h
pb_1:
    cmp r12d, 1
    jne pb_2
    movsd xmm0, e_18
    movsd qword ptr [rbx+P_CONTRAST*8], xmm0
    movsd xmm0, qword ptr [e_m25]
    movsd qword ptr [rbx+P_HIGHLIGHTS*8], xmm0
    movsd xmm0, e_18
    movsd qword ptr [rbx+P_SHADOWS*8], xmm0
    movsd xmm0, qword ptr [e_m8]
    movsd qword ptr [rbx+P_SAT*8], xmm0
    movsd xmm0, e_4
    movsd qword ptr [rbx+P_CBSG*8], xmm0
    movsd xmm0, e_14
    movsd qword ptr [rbx+P_CBSB*8], xmm0
    movsd xmm0, e_12
    movsd qword ptr [rbx+P_CBHR*8], xmm0
    movsd xmm0, e_4
    movsd qword ptr [rbx+P_CBHG*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_SPLITEN*8], xmm0
    movsd xmm0, e_200
    movsd qword ptr [rbx+P_SPLITSH*8], xmm0
    movsd xmm0, e_22
    movsd qword ptr [rbx+P_SPLITSS*8], xmm0
    movsd xmm0, e_35
    movsd qword ptr [rbx+P_SPLITHH*8], xmm0
    movsd xmm0, e_18
    movsd qword ptr [rbx+P_SPLITHS*8], xmm0
    lea rcx, [rbx+PSTR_FILM]
    lea rdx, [preset_film1]
    mov r8d, 64
    call xu_wcscpy
    movsd xmm0, qword ptr [e_06]
    movsd qword ptr [rbx+P_FILMSTR*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_GRAINEN*8], xmm0
    movsd xmm0, e_14
    movsd qword ptr [rbx+P_GRAINAMT*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_VIGEN*8], xmm0
    movsd xmm0, e_22
    movsd qword ptr [rbx+P_VIGAMT*8], xmm0
    XLEAVE 40h
pb_2:
    cmp r12d, 2
    jne pb_3
    movsd xmm0, qword ptr [e_m100]
    movsd qword ptr [rbx+P_SAT*8], xmm0
    movsd xmm0, e_26
    movsd qword ptr [rbx+P_CONTRAST*8], xmm0
    movsd xmm0, qword ptr [e_m20]
    movsd qword ptr [rbx+P_HIGHLIGHTS*8], xmm0
    movsd xmm0, e_14
    movsd qword ptr [rbx+P_SHADOWS*8], xmm0
    movsd xmm0, e_22
    movsd qword ptr [rbx+P_CLARITY*8], xmm0
    lea rcx, [rbx+PSTR_FILM]
    lea rdx, [preset_film3]
    mov r8d, 64
    call xu_wcscpy
    movsd xmm0, qword ptr [e_085]
    movsd qword ptr [rbx+P_FILMSTR*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_GRAINEN*8], xmm0
    movsd xmm0, e_30
    movsd qword ptr [rbx+P_GRAINAMT*8], xmm0
    movsd xmm0, e_12
    movsd qword ptr [rbx+P_GRAINSIZE*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_VIGEN*8], xmm0
    movsd xmm0, e_28
    movsd qword ptr [rbx+P_VIGAMT*8], xmm0
    XLEAVE 40h
pb_3:
    cmp r12d, 3
    jne pb_4
    movsd xmm0, e_5600
    movsd qword ptr [rbx+P_TEMP*8], xmm0
    movsd xmm0, e_6
    movsd qword ptr [rbx+P_TINT*8], xmm0
    movsd xmm0, e_025
    movsd qword ptr [rbx+P_EXPOSURE*8], xmm0
    movsd xmm0, e_10
    movsd qword ptr [rbx+P_CONTRAST*8], xmm0
    movsd xmm0, e_10
    movsd qword ptr [rbx+P_SAT*8], xmm0
    lea rcx, [rbx+PSTR_FILM]
    lea rdx, [preset_film4]
    mov r8d, 64
    call xu_wcscpy
    movsd xmm0, e_09
    movsd qword ptr [rbx+P_FILMSTR*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_HALEN*8], xmm0
    movsd xmm0, e_26
    movsd qword ptr [rbx+P_HALAMT*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_GRAINEN*8], xmm0
    movsd xmm0, e_20
    movsd qword ptr [rbx+P_GRAINAMT*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_GLAREEN*8], xmm0
    movsd xmm0, e_12
    movsd qword ptr [rbx+P_GLAREAMT*8], xmm0
    XLEAVE 40h
pb_4:
    cmp r12d, 4
    jne pb_5
    movsd xmm0, e_7200
    movsd qword ptr [rbx+P_TEMP*8], xmm0
    movsd xmm0, e_20
    movsd qword ptr [rbx+P_CONTRAST*8], xmm0
    movsd xmm0, qword ptr [e_m30]
    movsd qword ptr [rbx+P_HIGHLIGHTS*8], xmm0
    movsd xmm0, e_26
    movsd qword ptr [rbx+P_SHADOWS*8], xmm0
    movsd xmm0, e_24
    movsd qword ptr [rbx+P_VIB*8], xmm0
    movsd xmm0, e_26
    movsd qword ptr [rbx+P_CLARITY*8], xmm0
    movsd xmm0, e_18
    movsd qword ptr [rbx+P_DEHAZE*8], xmm0
    lea rcx, [rbx+PSTR_FILM]
    lea rdx, [preset_film5]
    mov r8d, 64
    call xu_wcscpy
    movsd xmm0, qword ptr [e_055]
    movsd qword ptr [rbx+P_FILMSTR*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_VIGEN*8], xmm0
    movsd xmm0, e_16
    movsd qword ptr [rbx+P_VIGAMT*8], xmm0
    XLEAVE 40h
pb_5:
    cmp r12d, 5
    jne pb_6
    movsd xmm0, e_34
    movsd qword ptr [rbx+P_CONTRAST*8], xmm0
    movsd xmm0, qword ptr [e_m35]
    movsd qword ptr [rbx+P_HIGHLIGHTS*8], xmm0
    movsd xmm0, e_10
    movsd qword ptr [rbx+P_SHADOWS*8], xmm0
    movsd xmm0, qword ptr [e_m25]
    movsd qword ptr [rbx+P_BLACKS*8], xmm0
    movsd xmm0, e_30
    movsd qword ptr [rbx+P_CLARITY*8], xmm0
    movsd xmm0, qword ptr [e_m5]
    movsd qword ptr [rbx+P_SAT*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_GRAINEN*8], xmm0
    movsd xmm0, e_22
    movsd qword ptr [rbx+P_GRAINAMT*8], xmm0
    lea rcx, [rbx+PSTR_FILM]
    lea rdx, [preset_film6]
    mov r8d, 64
    call xu_wcscpy
    movsd xmm0, e_04
    movsd qword ptr [rbx+P_FILMSTR*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_VIGEN*8], xmm0
    movsd xmm0, e_30
    movsd qword ptr [rbx+P_VIGAMT*8], xmm0
    XLEAVE 40h
pb_6:
    cmp r12d, 6
    jne pb_7
    movsd xmm0, e_02
    movsd qword ptr [rbx+P_EXPOSURE*8], xmm0
    movsd xmm0, qword ptr [e_m12]
    movsd qword ptr [rbx+P_HIGHLIGHTS*8], xmm0
    movsd xmm0, e_16
    movsd qword ptr [rbx+P_SHADOWS*8], xmm0
    movsd xmm0, e_10
    movsd qword ptr [rbx+P_VIB*8], xmm0
    movsd xmm0, qword ptr [e_m8]
    movsd qword ptr [rbx+P_CLARITY*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_DIFFEN*8], xmm0
    movsd xmm0, e_28
    movsd qword ptr [rbx+P_DIFFSTR*8], xmm0
    lea rcx, [rbx+PSTR_FILM]
    lea rdx, [preset_film1]
    mov r8d, 64
    call xu_wcscpy
    movsd xmm0, qword ptr [e_075]
    movsd qword ptr [rbx+P_FILMSTR*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_FACEENH*8], xmm0
    XLEAVE 40h
pb_7:
    ; 赛博霓虹
    movsd xmm0, e_22
    movsd qword ptr [rbx+P_CONTRAST*8], xmm0
    movsd xmm0, e_30
    movsd qword ptr [rbx+P_SAT*8], xmm0
    movsd xmm0, e_20
    movsd qword ptr [rbx+P_VIB*8], xmm0
    movsd xmm0, e_10
    movsd qword ptr [rbx+P_CBSR*8], xmm0
    movsd xmm0, e_25
    movsd qword ptr [rbx+P_CBSB*8], xmm0
    movsd xmm0, e_15
    movsd qword ptr [rbx+P_CBHB*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_SPLITEN*8], xmm0
    movsd xmm0, e_280
    movsd qword ptr [rbx+P_SPLITSH*8], xmm0
    movsd xmm0, e_30
    movsd qword ptr [rbx+P_SPLITSS*8], xmm0
    movsd xmm0, e_190
    movsd qword ptr [rbx+P_SPLITHH*8], xmm0
    movsd xmm0, e_25
    movsd qword ptr [rbx+P_SPLITHS*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_GLAREEN*8], xmm0
    movsd xmm0, e_30
    movsd qword ptr [rbx+P_GLAREAMT*8], xmm0
    movsd xmm0, e_one
    movsd qword ptr [rbx+P_GRAINEN*8], xmm0
    movsd xmm0, e_18
    movsd qword ptr [rbx+P_GRAINAMT*8], xmm0
pb_done:
    XLEAVE 40h
xu_preset_builtin ENDP

; 预设名（宽字符）
.data
preset_film1 dw 'k','o','d','a','k','_','p','o','r','t','r','a','_','4','0','0',0
preset_film3 dw 'k','o','d','a','k','_','t','r','i','x','_','4','0','0',0
preset_film4 dw 'k','o','d','a','k','_','g','o','l','d','_','2','0','0',0
preset_film5 dw 'f','u','j','i','f','i','l','m','_','v','e','l','v','i','a','_','5','0',0
preset_film6 dw 'c','i','n','e','s','t','i','l','l','_','8','0','0','t',0
preset_names dw 'Z','i','R','a','n','T','o','n','g','T','o','u',0
             dw 'D','i','a','n','Y','i','n','g','Q','i','n','g','C','h','e','n','g',0
             dw 'H','e','i','B','a','i','J','i','n','g','D','i','a','n',0
             dw 'N','u','a','n','Y','a','n','g','J','i','a','o','P','i','a','n',0
             dw 'L','e','n','g','D','i','a','o','F','e','n','g','G','u','a','n','g',0
             dw 'G','a','o','D','u','i','B','i','J','i','e','P','a','i',0
             dw 'R','o','u','G','u','a','n','g','R','e','n','X','i','a','n','g',0
             dw 'S','a','i','B','o','N','i','H','o','n','g',0
s_recentkey dw 'R','e','c','e','n','t','%','d',0
e_m18 REAL8 -18.0
e_22 REAL8 22.0
e_6 REAL8 6.0
e_18 REAL8 18.0
e_10 REAL8 10.0
e_35 REAL8 35.0
e_12b REAL8 12.0
e_m25 REAL8 -25.0
e_m8 REAL8 -8.0
e_4 REAL8 4.0
e_14 REAL8 14.0
e_200 REAL8 200.0
e_m100 REAL8 -100.0
e_26 REAL8 26.0
e_m20 REAL8 -20.0
e_085 REAL8 0.85
e_28 REAL8 28.0
e_30 REAL8 30.0
e_5600 REAL8 5600.0
e_025 REAL8 0.25
e_09b REAL8 0.9
e_20 REAL8 20.0
e_7200 REAL8 7200.0
e_m30 REAL8 -30.0
e_24 REAL8 24.0
e_34 REAL8 34.0
e_m35 REAL8 -35.0
e_m5 REAL8 -5.0
e_04 REAL8 0.4
e_02 REAL8 0.2
e_m12 REAL8 -12.0
e_075 REAL8 0.75
e_280 REAL8 280.0
e_190 REAL8 190.0
e_055 REAL8 0.55

.code

; 预设名（宽字符，八套）
pn0 dw 'Z','i','R','a','n','T','o','n','g','T','o','u',0
pn1 dw 'D','i','a','n','Y','i','n','g','Q','i','n','g','C','h','e','n','g',0
pn2 dw 'H','e','i','B','a','i','J','i','n','g','D','i','a','n',0
pn3 dw 'N','u','a','n','Y','a','n','g','J','i','a','o','P','i','a','n',0
pn4 dw 'L','e','n','g','D','i','a','o','F','e','n','g','G','u','a','n','g',0
pn5 dw 'G','a','o','D','u','i','B','i','J','i','e','P','a','i',0
pn6 dw 'R','o','u','G','u','a','n','g','R','e','n','X','i','a','n','g',0
pn7 dw 'S','a','i','B','o','N','i','H','o','n','g',0
pn_tab dq pn0,pn1,pn2,pn3,pn4,pn5,pn6,pn7

.data
g_pdir      dw 1024 dup(0)
g_pdir_rdy  dd 0
s_dotjson   dw '\','*','.','j','s','o','n',0
s_dotjson2  dw '.','j','s','o','n',0
s_json      dw 'j','s','o','n',0
s_image     dw 'i','m','a','g','e',0
s_under     dw '_',0
s_catname   dw '%','n','a','m','e','%',0
s_tok_name  dw 'n','a','m','e',0
s_tok_film  dw 'f','i','l','m',0
s_tok_paper dw 'p','a','p','e','r',0
s_tok_date  dw 'd','a','t','e',0
s_tok_time  dw 't','i','m','e',0
s_tok_index dw 'i','n','d','e','x',0
s_fmt_date  dw '%','0','4','d','%','0','2','d','%','0','2','d',0
s_fmt_time  dw '%','0','2','d','%','0','2','d','%','0','2','d',0
s_fmt_idx   dw '%','0','4','d',0

.code

; 内部：确保预设目录
eng_ensure_pdir PROC
    sub rsp, 28h
    cmp dword ptr [g_pdir_rdy], 0
    jne epd_done
    lea rcx, [g_pdir]
    mov edx, 1024
    call xu_get_preset_dir
    mov dword ptr [g_pdir_rdy], 1
epd_done:
    add rsp, 28h
    ret
eng_ensure_pdir ENDP

; int xu_presets_count(void)
PUBLIC xu_presets_count
xu_presets_count PROC
    XENTER 900h
    call eng_ensure_pdir
    call xu_presets_builtin_count
    mov dword ptr [rsp+40h], eax    ; 8
    ; 通配符
    lea rcx, [rsp+50h]
    lea rdx, [g_pdir]
    mov r8d, 1024
    call xu_wcscpy
    lea rcx, [rsp+50h]
    lea rdx, [s_dotjson]
    mov r8d, 1024
    call xu_wcscat
    lea rcx, [rsp+50h]
    lea rdx, [rsp+450h]
    call FindFirstFileW
    cmp rax, -1
    je  pc_done
    mov rbx, rax
    mov r12d, 0
pc_loop:
    mov eax, dword ptr [rsp+450h] ; dwFileAttributes
    test eax, 10h                    ; FILE_ATTRIBUTE_DIRECTORY
    jnz pc_next
    inc r12d
pc_next:
    mov rcx, rbx
    lea rdx, [rsp+450h]
    call FindNextFileW
    test eax, eax
    jnz pc_loop
    mov rcx, rbx
    call FindClose
pc_done:
    mov eax, dword ptr [rsp+40h]
    add eax, r12d
    XLEAVE 900h
xu_presets_count ENDP

PUBLIC xu_presets_builtin_count
xu_presets_builtin_count PROC
    mov eax, 8
    ret
xu_presets_builtin_count ENDP

; int xu_presets_get(int idx, XuParams* out, wchar_t* name, int cap)
PUBLIC xu_presets_get
xu_presets_get PROC
    XENTER 900h
    mov ebx, ecx                    ; idx
    mov r12, rdx                    ; out
    mov r13, r8                     ; name
    mov r14d, r9d                   ; cap
    cmp ebx, 8
    jge pg_user
    mov rcx, r12
    mov edx, ebx
    call xu_preset_builtin
    test r13, r13
    jz  pg_ok
    lea rax, [pn_tab]
    mov rdx, qword ptr [rax+rbx*8]
    mov rcx, r13
    mov r8d, r14d
    call xu_wcscpy
pg_ok:
    mov eax, 1
    XLEAVE 900h
pg_user:
    sub ebx, 8
    call eng_ensure_pdir
    lea rcx, [rsp+50h]
    lea rdx, [g_pdir]
    mov r8d, 1024
    call xu_wcscpy
    lea rcx, [rsp+50h]
    lea rdx, [s_dotjson]
    mov r8d, 1024
    call xu_wcscat
    lea rcx, [rsp+50h]
    lea rdx, [rsp+450h]
    call FindFirstFileW
    cmp rax, -1
    je  pg_fail
    mov r15, rax
pg_scan:
    mov eax, dword ptr [rsp+450h]
    test eax, 10h
    jnz pg_snext
    test ebx, ebx
    jz  pg_found
    dec ebx
pg_snext:
    mov rcx, r15
    lea rdx, [rsp+450h]
    call FindNextFileW
    test eax, eax
    jnz pg_scan
    mov rcx, r15
    call FindClose
    jmp pg_fail
pg_found:
    mov rcx, r15
    call FindClose
    ; 完整路径
    lea rcx, [rsp+50h]
    lea rdx, [g_pdir]
    mov r8d, 1024
    call xu_wcscpy
    lea rcx, [rsp+50h]
    lea rdx, [rsp+47Ch]            ; cFileName 在 WIN32_FIND_DATA 的偏移 44
    mov r8d, 1024
    call xu_wcscat
    lea rcx, [rsp+50h]
    call xu_json_parse_file
    test rax, rax
    jz  pg_fail
    mov rbx, rax
    mov rcx, r12
    call xu_params_default
    mov rcx, rbx
    lea rdx, [s_params]
    call xu_json_get
    test rax, rax
    jz  pg_root
    mov rcx, r12
    mov rdx, rax
    call xu_params_from_json
    jmp pg_name
pg_root:
    mov rcx, r12
    mov rdx, rbx
    call xu_params_from_json
pg_name:
    test r13, r13
    jz  pg_free
    mov rcx, rbx
    lea rdx, [s_name]
    call xu_json_get_str
    test rax, rax
    jz  pg_free
    mov rcx, r13
    mov rdx, rax
    mov r8d, r14d
    call xu_wcscpy
pg_free:
    mov rcx, rbx
    call xu_json_free
    mov eax, 1
    XLEAVE 900h
pg_fail:
    xor eax, eax
    XLEAVE 900h
xu_presets_get ENDP

; int xu_presets_find(const wchar_t* name, XuParams* out)
PUBLIC xu_presets_find
xu_presets_find PROC
    XENTER 40h
    mov rbx, rcx
    mov r12, rdx
    test rbx, rbx
    jz  pfind_no
    ; 内置
    xor r13d, r13d
pfind_b:
    cmp r13d, 8
    jge pfind_user
    lea rax, [pn_tab]
    mov rcx, qword ptr [rax+r13*8]
    mov rdx, rbx
    call xu_wcscmp
    test eax, eax
    jz  pfind_hitb
    inc r13d
    jmp pfind_b
pfind_hitb:
    mov rcx, r12
    mov edx, r13d
    call xu_preset_builtin
    mov eax, 1
    XLEAVE 40h
pfind_user:
    ; 逐个读用户预设名比对
    mov r14d, 8
pfind_loop:
    mov ecx, r14d
    call xu_presets_name_of
    test rax, rax
    jz  pfind_next
    mov r15, rax
    mov rcx, rax
    mov rdx, rbx
    call xu_wcscmp
    mov r13d, eax
    mov rcx, r15
    call xu_free
    test r13d, r13d
    jz  pfind_hitu
pfind_next:
    inc r14d
    cmp r14d, 128
    jge pfind_no
    jmp pfind_loop
pfind_hitu:
    mov ecx, r14d
    mov rdx, r12
    xor r8d, r8d
    xor r9d, r9d
    call xu_presets_get
    mov eax, 1
    XLEAVE 40h
pfind_no:
    xor eax, eax
    XLEAVE 40h
xu_presets_find ENDP

; 内部：取用户预设名（返回 malloc 的宽串，调用者 free）——索引是含内置的总索引
PUBLIC xu_presets_name_of
xu_presets_name_of PROC
    XENTER 900h
    mov ecx, ecx
    ; 内置直接返回静态指针
    cmp ecx, 8
    jge pno_user
    lea rax, [pn_tab]
    mov rax, qword ptr [rax+rcx*8]
    XLEAVE 60h
pno_user:
    sub ecx, 8
    mov dword ptr [rsp+40h], ecx
    call eng_ensure_pdir
    lea rcx, [rsp+50h]
    lea rdx, [g_pdir]
    mov r8d, 1024
    call xu_wcscpy
    lea rcx, [rsp+50h]
    lea rdx, [s_dotjson]
    mov r8d, 1024
    call xu_wcscat
    lea rcx, [rsp+50h]
    lea rdx, [rsp+450h]
    call FindFirstFileW
    cmp rax, -1
    je  pno_fail
    mov rbx, rax
pno_loop:
    mov eax, dword ptr [rsp+450h]
    test eax, 10h
    jnz pno_next
    cmp dword ptr [rsp+40h], 0
    je  pno_found
    dec dword ptr [rsp+40h]
pno_next:
    mov rcx, rbx
    lea rdx, [rsp+450h]
    call FindNextFileW
    test eax, eax
    jnz pno_loop
    mov rcx, rbx
    call FindClose
    jmp pno_fail
pno_found:
    mov rcx, rbx
    call FindClose
    lea rcx, [rsp+50h]
    lea rdx, [g_pdir]
    mov r8d, 1024
    call xu_wcscpy
    lea rcx, [rsp+50h]
    lea rdx, [rsp+47Ch]
    mov r8d, 1024
    call xu_wcscat
    lea rcx, [rsp+50h]
    call xu_json_parse_file
    test rax, rax
    jz  pno_fail
    mov rbx, rax
    mov rcx, rbx
    lea rdx, [s_name]
    call xu_json_get_str
    test rax, rax
    jz  pno_free
    mov r12, rax
    mov rcx, rax
    call xu_wcslen
    lea rcx, [rax*2+8]
    call xu_malloc
    test rax, rax
    jz  pno_free
    mov r13, rax
    mov rcx, r13
    mov rdx, r12
    mov r8d, 256
    call xu_wcscpy
    mov rcx, rbx
    call xu_json_free
    mov rax, r13
    XLEAVE 900h
pno_free:
    mov rcx, rbx
    call xu_json_free
pno_fail:
    xor eax, eax
    XLEAVE 900h
xu_presets_name_of ENDP

; 内部：安全文件名（把非法字符换成下划线）
eng_safe_name PROC
    XENTER 20h
    mov r13, rcx                    ; 输入名
    mov rbx, rdx                    ; 输出
    mov r12d, r8d                   ; 容量
    mov rcx, rbx
    mov rdx, r13
    mov r8d, r12d
    call xu_wcscpy
    xor esi, esi
esn_loop:
    movzx eax, word ptr [rbx+rsi*2]
    test eax, eax
    jz  esn_done
    cmp eax, '\'
    je  esn_bad
    cmp eax, '/'
    je  esn_bad
    cmp eax, ':'
    je  esn_bad
    cmp eax, '*'
    je  esn_bad
    cmp eax, '?'
    je  esn_bad
    cmp eax, '"'
    je  esn_bad
    cmp eax, '<'
    je  esn_bad
    cmp eax, '>'
    je  esn_bad
    cmp eax, '|'
    je  esn_bad
    jmp esn_next
esn_bad:
    mov word ptr [rbx+rsi*2], '_'
esn_next:
    inc esi
    jmp esn_loop
esn_done:
    XLEAVE 20h
eng_safe_name ENDP

; int xu_presets_save(const wchar_t* name,const XuParams* p)
PUBLIC xu_presets_save
xu_presets_save PROC
    XENTER 700h
    test rcx, rcx
    jz  ps_fail
    cmp word ptr [rcx], 0
    je  ps_fail
    test rdx, rdx
    jz  ps_fail
    mov rbx, rcx
    mov r12, rdx
    call eng_ensure_pdir
    ; 安全名
    lea rdx, [rsp+40h]
    mov r8d, 128
    mov rcx, rbx
    call eng_safe_name
    ; 路径
    lea rcx, [rsp+0C0h]
    lea rdx, [g_pdir]
    mov r8d, 512
    call xu_wcscpy
    lea rcx, [rsp+0C0h]
    lea rdx, [s_backslash]
    mov r8d, 512
    call xu_wcscat
    lea rcx, [rsp+0C0h]
    lea rdx, [rsp+40h]
    mov r8d, 512
    call xu_wcscat
    lea rcx, [rsp+0C0h]
    lea rdx, [s_dotjson2]
    mov r8d, 512
    call xu_wcscat
    ; 生成 JSON
    lea rsi, [rsp+160h]
    mov rcx, rsi
    call xu_sb_init
    mov rcx, rsi
    lea rdx, [s_p1]
    call xu_sb_append
    mov rcx, rsi
    mov rdx, rbx
    call xu_sb_append_w
    mov rcx, rsi
    lea rdx, [s_p2]
    call xu_sb_append
    mov rcx, rsi
    lea rdx, [s_xumo]
    call xu_sb_append
    mov rcx, rsi
    lea rdx, [s_p3]
    call xu_sb_append
    mov rcx, r12
    mov rdx, rsi
    call xu_params_to_json
    mov rcx, rsi
    lea rdx, [s_p4]
    call xu_sb_append
    ; 写文件
    lea rcx, [rsp+0C0h]
    mov rdx, qword ptr [rsi]
    mov r8, qword ptr [rsi+8]
    call xu_file_write_all
    mov r12d, eax
    mov rcx, rsi
    call xu_sb_free
    mov eax, r12d
    XLEAVE 700h
ps_fail:
    xor eax, eax
    XLEAVE 700h
xu_presets_save ENDP

.data
s_backslash dw '\',0

.code

; int xu_presets_delete(const wchar_t* name)
PUBLIC xu_presets_delete
xu_presets_delete PROC
    XENTER 500h
    test rcx, rcx
    jz  pd_fail
    mov rbx, rcx
    ; 内置不可删
    xor r12d, r12d
pd_b:
    cmp r12d, 8
    jge pd_try
    lea rax, [pn_tab]
    mov rcx, qword ptr [rax+r12*8]
    mov rdx, rbx
    call xu_wcscmp
    test eax, eax
    jz  pd_fail
    inc r12d
    jmp pd_b
pd_try:
    lea rdx, [rsp+40h]
    mov r8d, 64
    mov rcx, rbx
    call eng_safe_name
    lea rcx, [rsp+80h]
    lea rdx, [g_pdir]
    mov r8d, 512
    call xu_wcscpy
    lea rcx, [rsp+80h]
    lea rdx, [s_backslash]
    mov r8d, 512
    call xu_wcscat
    lea rcx, [rsp+80h]
    lea rdx, [rsp+40h]
    mov r8d, 512
    call xu_wcscat
    lea rcx, [rsp+80h]
    lea rdx, [s_dotjson2]
    mov r8d, 512
    call xu_wcscat
    lea rcx, [rsp+80h]
    call DeleteFileW
    test eax, eax
    jz  pd_fail
    mov eax, 1
    XLEAVE 500h
pd_fail:
    xor eax, eax
    XLEAVE 500h
xu_presets_delete ENDP

; int xu_presets_export(const wchar_t* name,const XuParams* p,const wchar_t* path)
PUBLIC xu_presets_export
xu_presets_export PROC
    XENTER 0B0h
    test rdx, rdx
    jz  pe_fail
    test r8, r8
    jz  pe_fail
    mov rbx, rcx
    mov r12, rdx
    mov r13, r8
    lea rsi, [rsp+40h]
    mov rcx, rsi
    call xu_sb_init
    mov rcx, rsi
    lea rdx, [s_p1]
    call xu_sb_append
    mov rcx, rsi
    mov rdx, rbx
    call xu_sb_append_w
    mov rcx, rsi
    lea rdx, [s_p2]
    call xu_sb_append
    mov rcx, rsi
    lea rdx, [s_xumo]
    call xu_sb_append
    mov rcx, rsi
    lea rdx, [s_p3]
    call xu_sb_append
    mov rcx, r12
    mov rdx, rsi
    call xu_params_to_json
    mov rcx, rsi
    lea rdx, [s_p4]
    call xu_sb_append
    mov rcx, r13
    mov rdx, qword ptr [rsi]
    mov r8, qword ptr [rsi+8]
    call xu_file_write_all
    mov ebx, eax
    mov rcx, rsi
    call xu_sb_free
    mov eax, ebx
    XLEAVE 0B0h
pe_fail:
    xor eax, eax
    XLEAVE 0B0h
xu_presets_export ENDP

; int xu_presets_import(const wchar_t* path,wchar_t* name,int cap,XuParams* p)
PUBLIC xu_presets_import
xu_presets_import PROC
    XENTER 60h
    test rcx, rcx
    jz  pi_fail
    test r9, r9
    jz  pi_fail
    mov rbx, rcx
    mov r12, rdx
    mov r13d, r8d
    mov r14, r9
    mov rcx, rbx
    call xu_json_parse_file
    test rax, rax
    jz  pi_fail
    mov rbx, rax
    mov rcx, r14
    call xu_params_default
    mov rcx, rbx
    lea rdx, [s_params]
    call xu_json_get
    test rax, rax
    jz  pi_root
    mov rcx, r14
    mov rdx, rax
    call xu_params_from_json
    jmp pi_name
pi_root:
    mov rcx, r14
    mov rdx, rbx
    call xu_params_from_json
pi_name:
    test r12, r12
    jz  pi_ok
    mov rcx, rbx
    lea rdx, [s_name]
    call xu_json_get_str
    test rax, rax
    jz  pi_ok
    mov rcx, r12
    mov rdx, rax
    mov r8d, r13d
    call xu_wcscpy
pi_ok:
    mov rcx, rbx
    call xu_json_free
    mov eax, 1
    XLEAVE 60h
pi_fail:
    xor eax, eax
    XLEAVE 60h
xu_presets_import ENDP

; =============================================================================
; 渲染
; =============================================================================
; 内部：替换当前图（rcx=槽, rdx=新图）
eng_replace PROC
    sub rsp, 38h
    test rdx, rdx
    jz  er_done
    mov qword ptr [rsp+20h], rcx
    mov qword ptr [rsp+28h], rdx
    mov rcx, qword ptr [rcx]
    test rcx, rcx
    jz  er_store
    call xu_image_unref
er_store:
    mov rcx, qword ptr [rsp+20h]
    mov rdx, qword ptr [rsp+28h]
    mov qword ptr [rcx], rdx
er_done:
    add rsp, 38h
    ret
eng_replace ENDP

; 特效分发：rcx=src, rdx=p -> rax
eng_effects PROC
    XENTER 60h
    test rcx, rcx
    jz  ef_null
    mov rbx, rcx
    mov r12, rdx
    movsd xmm0, qword ptr [r12+P_EFFECT*8]
    cvttsd2si eax, xmm0
    cmp eax, 0
    jne ef_1
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 60h
ef_1:
    mov dword ptr [rsp+40h], eax    ; 类型
    movsd xmm0, qword ptr [r12+P_EFFAMT*8]
    maxsd xmm0, e_zero
    minsd xmm0, e_100
    divsd xmm0, e_100
    movsd qword ptr [rsp+48h], xmm0 ; amount
    mov eax, dword ptr [rsp+40h]
    cmp eax, 1
    jne ef_2
    movsd xmm0, qword ptr [r12+P_EFFRAD*8]
    mulsd xmm0, qword ptr [rsp+48h]
    mulsd xmm0, e_three
    maxsd xmm0, e_half
    mov rcx, rbx
    call xu_ops_gaussian_blur
    XLEAVE 60h
ef_2:
    cmp eax, 2
    jne ef_3
    movsd xmm0, qword ptr [r12+P_EFFRAD*8]
    mulsd xmm0, qword ptr [rsp+48h]
    mulsd xmm0, e_4
    maxsd xmm0, e_two
    cvttsd2si edx, xmm0
    movsd xmm0, qword ptr [r12+P_EFFANGLE*8]
    mov rcx, rbx
    call xu_ops_motion_blur
    XLEAVE 60h
ef_3:
    cmp eax, 3
    jne ef_4
    movsd xmm0, qword ptr [r12+P_EFFAMT*8]
    cvttsd2si edx, xmm0
    mov rcx, rbx
    call xu_ops_radial_blur
    XLEAVE 60h
ef_4:
    cmp eax, 4
    jne ef_5
    movsd xmm0, qword ptr [r12+P_PIXELSIZE*8]
    maxsd xmm0, e_two
    cvttsd2si edx, xmm0
    mov rcx, rbx
    call xu_ops_pixelate
    XLEAVE 60h
ef_5:
    cmp eax, 5
    jne ef_6
    movsd xmm0, qword ptr [r12+P_POSTER*8]
    cvttsd2si edx, xmm0
    mov rcx, rbx
    call xu_ops_posterize
    XLEAVE 60h
ef_6:
    cmp eax, 6
    jne ef_7
    mov rcx, rbx
    call xu_ops_pseudocolor
    XLEAVE 60h
ef_7:
    cmp eax, 7
    jne ef_8
    movsd xmm0, qword ptr [r12+P_SOBELOV*8]
    comisd xmm0, e_zero
    jbe ef_7b
    movsd xmm0, qword ptr [r12+P_THRESH*8]
    cvttsd2si edx, xmm0
    movsd xmm0, e_085
    mov rcx, rbx
    call xu_ops_sobel_overlay
    XLEAVE 60h
ef_7b:
    mov rcx, rbx
    call xu_ops_sobel
    XLEAVE 60h
ef_8:
    cmp eax, 8
    jne ef_9
    movsd xmm0, qword ptr [r12+P_THRESHAD*8]
    comisd xmm0, e_zero
    jbe ef_8b
    mov rcx, rbx
    xor edx, edx
    call xu_ops_threshold_adaptive
    XLEAVE 60h
ef_8b:
    movsd xmm0, qword ptr [r12+P_THRESH*8]
    cvttsd2si edx, xmm0
    mov rcx, rbx
    call xu_ops_threshold_fixed
    XLEAVE 60h
ef_9:
    cmp eax, 9
    jne ef_10
    mov rcx, rbx
    call xu_ops_emboss
    XLEAVE 60h
ef_10:
    cmp eax, 10
    jne ef_11
    movsd xmm0, qword ptr [r12+P_SOFTGLOW*8]
    movsd xmm1, qword ptr [r12+P_EFFAMT*8]
    movsd xmm2, qword ptr [r12+P_EFFRAD*8]
    maxsd xmm2, e_two
    mov rcx, rbx
    call xu_ops_soft_glow
    XLEAVE 60h
ef_11:
    cmp eax, 11
    jne ef_12
    movsd xmm0, qword ptr [r12+P_DUOSH*8]
    cvttsd2si edx, xmm0
    movsd xmm0, qword ptr [r12+P_DUOHI*8]
    cvttsd2si r8d, xmm0
    mov rcx, rbx
    call xu_ops_duotone
    XLEAVE 60h
ef_12:
    cmp eax, 12
    jne ef_13
    mov rcx, rbx
    call xu_ops_sketch
    XLEAVE 60h
ef_13:
    cmp eax, 13
    jne ef_null2
    mov rcx, rbx
    call xu_ops_invert
    XLEAVE 60h
ef_null2:
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 60h
ef_null:
    xor eax, eax
    XLEAVE 60h
eng_effects ENDP

; 视觉工具：rcx=src, rdx=p, r8=face -> rax
eng_cv PROC
    XENTER 90h
    test rcx, rcx
    jz  cvx_null
    mov rbx, rcx
    mov r12, rdx
    mov r13, r8
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  cvx_null
    mov qword ptr [rsp+40h], rax    ; img
    test r13, r13
    jz  cvx_en
    mov dword ptr [r13+RECT_X], 0
    mov dword ptr [r13+RECT_Y], 0
    mov dword ptr [r13+RECT_W], 0
    mov dword ptr [r13+RECT_H], 0
    mov dword ptr [r13+RECT_EMPTY], 1
cvx_en:
    movsd xmm0, qword ptr [r12+P_CVEN*8]
    comisd xmm0, e_zero
    ja  cvx_go
    mov rax, qword ptr [rsp+40h]
    XLEAVE 90h
cvx_go:
    ; 灰度
    movsd xmm0, qword ptr [r12+P_CVGRAY*8]
    comisd xmm0, e_zero
    jbe cvx_gray_done
    mov rcx, qword ptr [rsp+40h]
    movsd xmm0, qword ptr [r12+P_GWR*8]
    cvttsd2si edx, xmm0
    movsd xmm0, qword ptr [r12+P_GWG*8]
    cvttsd2si r8d, xmm0
    movsd xmm0, qword ptr [r12+P_GWB*8]
    cvttsd2si r9d, xmm0
    call xu_ops_grayscale
    mov rdx, rax
    lea rcx, [rsp+40h]
    call eng_replace
cvx_gray_done:
    movsd xmm0, qword ptr [r12+P_MEANRAD*8]
    comisd xmm0, e_zero
    jbe cvx_mean_done
    cvttsd2si edx, xmm0
    mov rcx, qword ptr [rsp+40h]
    call xu_ops_mean_filter
    mov rdx, rax
    lea rcx, [rsp+40h]
    call eng_replace
cvx_mean_done:
    movsd xmm0, qword ptr [r12+P_CVGAMMA*8]
    comisd xmm0, e_one
    je  cvx_gamma_done
    mov rcx, qword ptr [rsp+40h]
    call xu_ops_gamma
    mov rdx, rax
    lea rcx, [rsp+40h]
    call eng_replace
cvx_gamma_done:
    movsd xmm0, qword ptr [r12+P_CVTONE*8]
    cvttsd2si eax, xmm0
    cmp eax, 0
    jne cvx_t1
    movsd xmm0, qword ptr [r12+P_CVPARAM*8]
    divsd xmm0, e_100
    maxsd xmm0, e_01
    mov rcx, qword ptr [rsp+40h]
    call xu_ops_tone_log
    jmp cvx_tdone
cvx_t1:
    cmp eax, 1
    jne cvx_t2
    mov rcx, qword ptr [rsp+40h]
    call xu_ops_invert
    jmp cvx_tdone
cvx_t2:
    cmp eax, 2
    jne cvx_t3
    movsd xmm0, qword ptr [r12+P_CVPARAM*8]
    cvttsd2si edx, xmm0
    mov rcx, qword ptr [rsp+40h]
    call xu_ops_contrast_stretch
    jmp cvx_tdone
cvx_t3:
    cmp eax, 3
    jne cvx_t4
    movsd xmm0, qword ptr [r12+P_CVPARAM*8]
    divsd xmm0, e_10
    maxsd xmm0, e_two
    cvttsd2si edx, xmm0
    mov rcx, qword ptr [rsp+40h]
    call xu_ops_posterize
    jmp cvx_tdone
cvx_t4:
    cmp eax, 4
    jne cvx_tdone
    mov rcx, qword ptr [rsp+40h]
    call xu_ops_pseudocolor
    jmp cvx_tdone
cvx_tdone:
    mov rdx, rax
    lea rcx, [rsp+40h]
    call eng_replace
    ; 人脸
    movsd xmm0, qword ptr [r12+P_FACEDET*8]
    comisd xmm0, e_zero
    ja  cvx_face
    movsd xmm0, qword ptr [r12+P_FACEENH*8]
    comisd xmm0, e_zero
    jbe cvx_ret
cvx_face:
    lea r14, [rsp+60h]              ; face 结构
    mov rcx, qword ptr [rsp+40h]
    mov rdx, r14
    call xu_ops_detect_face
    test r13, r13
    jz  cvx_enh
    mov rax, qword ptr [r14]
    mov qword ptr [r13], rax
    mov rax, qword ptr [r14+8]
    mov qword ptr [r13+8], rax
    mov eax, dword ptr [r14+16]
    mov dword ptr [r13+16], eax
cvx_enh:
    movsd xmm0, qword ptr [r12+P_FACEENH*8]
    comisd xmm0, e_zero
    jbe cvx_ret
    cmp dword ptr [r14+RECT_EMPTY], 0
    jne cvx_ret
    cmp dword ptr [r14+RECT_W], 4
    jle cvx_ret
    mov rcx, qword ptr [rsp+40h]
    mov edx, dword ptr [r14+RECT_X]
    mov r8d, dword ptr [r14+RECT_Y]
    mov r9d, dword ptr [r14+RECT_W]
    mov r10d, dword ptr [r14+RECT_H]
    call xu_image_crop
    test rax, rax
    jz  cvx_ret
    mov r15, rax                    ; patch
    mov rcx, r15
    movsd xmm0, e_28
    movsd xmm1, e_18
    call xu_ops_denoise
    mov rcx, r15
    call xu_image_unref
    test rax, rax
    jz  cvx_ret
    mov r15, rax
    movsd xmm0, e_45
    movsd xmm1, e_18
    movsd xmm2, e_two
    mov rcx, r15
    call xu_ops_soft_glow
    mov rcx, r15
    call xu_image_unref
    test rax, rax
    jz  cvx_ret
    mov rcx, qword ptr [rsp+40h]
    mov rdx, rax
    mov r8d, dword ptr [r14+RECT_X]
    mov r9d, dword ptr [r14+RECT_Y]
    movsd xmm0, e_085
    mov r15, rdx
    call xu_image_blend
    mov rcx, r15
    call xu_image_unref
cvx_ret:
    mov rax, qword ptr [rsp+40h]
    XLEAVE 90h
cvx_null:
    xor eax, eax
    XLEAVE 90h
eng_cv ENDP

; XuImage* xu_engine_render(const XuImage* src,const XuParams* p,int preview,XuRenderResult* result)
PUBLIC xu_engine_render
xu_engine_render PROC
    XENTER 1600h
    test rcx, rcx
    jz  rd_null
    test rdx, rdx
    jz  rd_null
    mov rbx, rcx                    ; src
    mov r12, rdx                    ; params
    mov r13d, r8d                   ; preview
    mov r14, r9                     ; result
    test r14, r14
    jz  rd_start
    mov rcx, r14
    xor edx, edx
    mov r8d, 48
    call xu_memset
    mov dword ptr [r14+40], r13d
rd_start:
    call xu_now_ms2
    mov qword ptr [rsp+50h], rax    ; 起始时间
    mov rcx, rbx
    call xu_image_clone
    test rax, rax
    jz  rd_null
    mov qword ptr [g_rimg], rax    ; img
    ; 几何：90 度
    movsd xmm0, qword ptr [r12+P_QUARTER*8]
    cvttsd2si edx, xmm0
    test edx, edx
    jz  rd_flip
    mov rcx, qword ptr [g_rimg]
    call xu_image_rotate_quarter
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_flip:
    movsd xmm0, qword ptr [r12+P_FLIPH*8]
    movsd xmm1, qword ptr [r12+P_FLIPV*8]
    comisd xmm0, e_zero
    ja  rd_flipdo
    comisd xmm1, e_zero
    jbe rd_rot
rd_flipdo:
    cvttsd2si edx, xmm0
    cvttsd2si r8d, xmm1
    mov rcx, qword ptr [g_rimg]
    call xu_image_flip
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_rot:
    movsd xmm0, qword ptr [r12+P_STRAIGHTEN*8]
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    ja  rd_rotdo
    jmp rd_crop
rd_rotdo:
    mov rcx, qword ptr [g_rimg]
    call xu_image_rotate_free
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_crop:
    movsd xmm0, qword ptr [r12+P_CROPEN*8]
    comisd xmm0, e_zero
    jbe rd_adjust
    ; 归一化裁剪
    movsd xmm0, qword ptr [r12+P_CROPX*8]
    maxsd xmm0, e_zero
    minsd xmm0, e_0p999
    mov rcx, qword ptr [g_rimg]
    mov eax, dword ptr [rcx+IMG_W]
    cvtsi2sd xmm1, eax
    mulsd xmm0, xmm1
    addsd xmm0, e_half
    cvttsd2si edx, xmm0
    movsd xmm0, qword ptr [r12+P_CROPY*8]
    maxsd xmm0, e_zero
    minsd xmm0, e_0p999
    cvtsi2sd xmm1, dword ptr [rcx+IMG_H]
    mulsd xmm0, xmm1
    addsd xmm0, e_half
    cvttsd2si r8d, xmm0
    movsd xmm0, qword ptr [r12+P_CROPW*8]
    maxsd xmm0, e_zero
    cvtsi2sd xmm1, dword ptr [rcx+IMG_W]
    mulsd xmm0, xmm1
    addsd xmm0, e_half
    cvttsd2si r9d, xmm0
    cmp r9d, 1
    jge rd_cw
    mov r9d, 1
rd_cw:
    movsd xmm0, qword ptr [r12+P_CROPH*8]
    maxsd xmm0, e_zero
    cvtsi2sd xmm1, dword ptr [rcx+IMG_H]
    mulsd xmm0, xmm1
    addsd xmm0, e_half
    cvttsd2si r10d, xmm0
    cmp r10d, 1
    jge rd_ch
    mov r10d, 1
rd_ch:
    call xu_image_crop
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_adjust:
    ; 白平衡
    movsd xmm0, qword ptr [r12+P_WBEN*8]
    comisd xmm0, e_zero
    jbe rd_exposure
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_TEMP*8]
    movsd xmm1, qword ptr [r12+P_TINT*8]
    movsd xmm2, qword ptr [r12+P_WBSR*8]
    movsd xmm3, qword ptr [r12+P_WBSG*8]
    movsd xmm4, qword ptr [r12+P_WBSB*8]
    call xu_ops_white_balance
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_exposure:
    movsd xmm0, qword ptr [r12+P_EXPOSURE*8]
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    jbe rd_film
    mov rcx, qword ptr [g_rimg]
    call xu_ops_exposure
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_film:
    mov rcx, qword ptr [g_rimg]
    mov rdx, r12
    call xu_film_apply
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
    ; 宽容度
    movsd xmm0, qword ptr [r12+P_SCENEEN*8]
    comisd xmm0, e_zero
    jbe rd_lens
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_SCENEHI*8]
    movsd xmm1, qword ptr [r12+P_SCENESH*8]
    movsd xmm2, qword ptr [r12+P_SCENEROLL*8]
    call xu_ops_scene_latitude
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_lens:
    movsd xmm0, qword ptr [r12+P_LENSBLUR*8]
    comisd xmm0, e_zero
    jbe rd_cmask
    mulsd xmm0, e_015
    maxsd xmm0, e_04
    mov rcx, qword ptr [g_rimg]
    call xu_ops_gaussian_blur
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_cmask:
    movsd xmm0, qword ptr [r12+P_CMASKEN*8]
    comisd xmm0, e_zero
    jbe rd_hal
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_CMASKHI*8]
    movsd xmm1, qword ptr [r12+P_CMASKSH*8]
    call xu_ops_contrast_mask
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_hal:
    movsd xmm0, qword ptr [r12+P_HALEN*8]
    comisd xmm0, e_zero
    jbe rd_glare
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_HALAMT*8]
    movsd xmm1, qword ptr [r12+P_HALSCALE*8]
    movsd xmm2, qword ptr [r12+P_HALPROT*8]
    call xu_ops_halation
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_glare:
    movsd xmm0, qword ptr [r12+P_GLAREEN*8]
    comisd xmm0, e_zero
    jbe rd_diff
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_GLAREAMT*8]
    movsd xmm1, qword ptr [r12+P_GLAARETHR*8]
    call xu_ops_glare
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_diff:
    movsd xmm0, qword ptr [r12+P_DIFFEN*8]
    comisd xmm0, e_zero
    jbe rd_bc
    movsd xmm0, qword ptr [r12+P_DIFFTYPE*8]
    cvttsd2si edx, xmm0
    movsd xmm0, qword ptr [r12+P_DIFFSTR*8]
    mov rcx, qword ptr [g_rimg]
    call xu_ops_diffusion
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_bc:
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_BRIGHTNESS*8]
    movsd xmm1, qword ptr [r12+P_CONTRAST*8]
    call xu_ops_brightness_contrast
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_HIGHLIGHTS*8]
    movsd xmm1, qword ptr [r12+P_SHADOWS*8]
    call xu_ops_highlights_shadows
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
    ; 黑白场/伽马/曲线
    lea rcx, [g_rimg]
    mov rdx, r12
    call eng_lut
    ; 颜色
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_SAT*8]
    movsd xmm1, qword ptr [r12+P_VIB*8]
    movsd xmm2, qword ptr [r12+P_HUE*8]
    call xu_ops_color_adjust
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
    ; HSL
    xor eax, eax
    mov dword ptr [rsp+40h], eax
    xor ecx, ecx
rd_hsl_chk:
    cmp ecx, 8
    jge rd_hsl_done
    mov eax, ecx
    imul eax, 3
    add eax, P_HSL
    movsd xmm0, qword ptr [r12+rax*8]
    movq rax, xmm0
    mov rdx, 7FFFFFFFFFFFFFFFh
    and rax, rdx
    movq xmm0, rax
    comisd xmm0, e_1e6
    ja  rd_hsl_yes
    inc ecx
    jmp rd_hsl_chk
rd_hsl_yes:
    mov dword ptr [rsp+40h], 1
rd_hsl_done:
    cmp dword ptr [rsp+40h], 0
    je  rd_cbal
    ; 复制成三条连续数组
    xor ecx, ecx
rd_hsl_copy:
    cmp ecx, 8
    jge rd_hsl_call
    mov eax, ecx
    imul eax, 3
    add eax, P_HSL
    movsd xmm0, qword ptr [r12+rax*8]
    movsd qword ptr [rsp+0C0h+rcx*8], xmm0
    inc eax
    movsd xmm0, qword ptr [r12+rax*8]
    movsd qword ptr [rsp+0E0h+rcx*8], xmm0
    inc eax
    movsd xmm0, qword ptr [r12+rax*8]
    movsd qword ptr [rsp+100h+rcx*8], xmm0
    inc ecx
    jmp rd_hsl_copy
rd_hsl_call:
    lea rdx, [rsp+0C0h]
    lea r8, [rsp+0E0h]
    lea r9, [rsp+100h]
    mov rcx, qword ptr [g_rimg]
    call xu_ops_hsl_bands
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_cbal:
    ; 色彩平衡总量
    xorpd xmm0, xmm0
    xor eax, eax
rd_csum:
    cmp eax, 3
    jge rd_cdone
    mov ecx, eax
    add ecx, P_CBSR
    movsd xmm1, qword ptr [r12+rcx*8]
    movq rdx, xmm1
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rdx, rcx
    movq xmm1, rdx
    addsd xmm0, xmm1
    mov ecx, eax
    add ecx, P_CBMR
    movsd xmm1, qword ptr [r12+rcx*8]
    movq rdx, xmm1
    and rdx, rcx
    movq xmm1, rdx
    addsd xmm0, xmm1
    mov ecx, eax
    add ecx, P_CBHR
    movsd xmm1, qword ptr [r12+rcx*8]
    movq rdx, xmm1
    and rdx, rcx
    movq xmm1, rdx
    addsd xmm0, xmm1
    inc eax
    jmp rd_csum
rd_cdone:
    comisd xmm0, e_1e6
    jbe rd_split
    lea rdx, [r12+P_CBSR*8]
    lea r8, [r12+P_CBMR*8]
    lea r9, [r12+P_CBHR*8]
    mov rcx, qword ptr [g_rimg]
    call xu_ops_color_balance
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_split:
    movsd xmm0, qword ptr [r12+P_SPLITEN*8]
    comisd xmm0, e_zero
    jbe rd_dehaze
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_SPLITSH*8]
    movsd xmm1, qword ptr [r12+P_SPLITSS*8]
    movsd xmm2, qword ptr [r12+P_SPLITHH*8]
    movsd xmm3, qword ptr [r12+P_SPLITHS*8]
    movsd xmm4, qword ptr [r12+P_SPLITBAL*8]
    call xu_ops_split_tone
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_dehaze:
    movsd xmm0, qword ptr [r12+P_DEHAZE*8]
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    jbe rd_clarity
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_DEHAZE*8]
    call xu_ops_dehaze
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_clarity:
    movsd xmm0, qword ptr [r12+P_CLARITY*8]
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    jbe rd_texture
    mov rcx, qword ptr [g_rimg]
    mov eax, dword ptr [rcx+IMG_W]
    mov edx, dword ptr [rcx+IMG_H]
    cmp eax, edx
    jle rd_cl1
    mov eax, edx
rd_cl1:
    xor edx, edx
    mov ecx, 60
    div ecx
    cmp eax, 3
    jge rd_cl2
    mov eax, 3
rd_cl2:
    mov edx, eax
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_CLARITY*8]
    call xu_ops_clarity
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_texture:
    movsd xmm0, qword ptr [r12+P_TEXTURE*8]
    movq rax, xmm0
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    jbe rd_sharpen
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, e_12
    movsd xmm1, qword ptr [r12+P_TEXTURE*8]
    divsd xmm1, e_100
    xorpd xmm2, xmm2
    call xu_ops_unsharp_mask
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_sharpen:
    movsd xmm0, qword ptr [r12+P_SHARPEN*8]
    comisd xmm0, e_zero
    jbe rd_denoise
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_SHARPENR*8]
    movsd xmm1, qword ptr [r12+P_SHARPEN*8]
    divsd xmm1, e_100
    mulsd xmm1, e_15
    movsd xmm2, qword ptr [r12+P_SHARPENT*8]
    call xu_ops_unsharp_mask
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_denoise:
    movsd xmm0, qword ptr [r12+P_DENOISEL*8]
    comisd xmm0, e_zero
    ja  rd_dn
    movsd xmm0, qword ptr [r12+P_DENOISEC*8]
    comisd xmm0, e_zero
    jbe rd_vig
rd_dn:
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_DENOISEL*8]
    movsd xmm1, qword ptr [r12+P_DENOISEC*8]
    call xu_ops_denoise
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_vig:
    movsd xmm0, qword ptr [r12+P_VIGEN*8]
    comisd xmm0, e_zero
    jbe rd_effects
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_VIGAMT*8]
    movsd xmm1, qword ptr [r12+P_VIGMID*8]
    movsd xmm2, qword ptr [r12+P_VIGFEATHER*8]
    call xu_ops_vignette
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_effects:
    mov rcx, qword ptr [g_rimg]
    mov rdx, r12
    call eng_effects
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
    ; CV
    lea r8, [rsp+0A0h]              ; face
    mov dword ptr [r8+RECT_EMPTY], 1
    mov rcx, qword ptr [g_rimg]
    mov rdx, r12
    call eng_cv
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
    ; 颗粒
    movsd xmm0, qword ptr [r12+P_GRAINEN*8]
    comisd xmm0, e_zero
    jbe rd_wm
    mov rcx, qword ptr [g_rimg]
    movsd xmm0, qword ptr [r12+P_GRAINAMT*8]
    movsd xmm1, qword ptr [r12+P_GRAINSIZE*8]
    movsd xmm2, qword ptr [r12+P_GRAINROUGH*8]
    movsd xmm3, qword ptr [r12+P_GRAINCOLOR*8]
    call xu_ops_film_grain
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_wm:
    mov rcx, qword ptr [g_rimg]
    mov rdx, r12
    call xu_ops_watermark
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
    ; 色彩空间
    lea rcx, [r12+PSTR_COLORSPACE]
    lea rdx, [s_srgb]
    call xu_wcsicmp
    test eax, eax
    jz  rd_resize
    mov rcx, qword ptr [g_rimg]
    lea rdx, [r12+PSTR_COLORSPACE]
    call xu_ops_convert_color_space
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_resize:
    movsd xmm0, qword ptr [r12+P_RESIZEEN*8]
    comisd xmm0, e_zero
    jbe rd_finish
    movsd xmm0, qword ptr [r12+P_RESIZEW*8]
    cvttsd2si edx, xmm0
    movsd xmm0, qword ptr [r12+P_RESIZEH*8]
    cvttsd2si r8d, xmm0
    mov rcx, qword ptr [g_rimg]
    ; 保持比例
    movsd xmm0, qword ptr [r12+P_RESIZEKEEP*8]
    comisd xmm0, e_zero
    jbe rd_rz
    test edx, edx
    jle rd_rzh
    mov r9d, edx                    ; 保存目标宽
    mov eax, dword ptr [rcx+IMG_H]
    imul eax, r9d
    xor edx, edx
    div dword ptr [rcx+IMG_W]
    mov r8d, eax
    mov edx, r9d
    jmp rd_rz
rd_rzh:
    test r8d, r8d
    jle rd_rz
    mov r9d, r8d                    ; 保存目标高
    mov eax, dword ptr [rcx+IMG_W]
    imul eax, r9d
    xor edx, edx
    div dword ptr [rcx+IMG_H]
    mov edx, eax
    mov r8d, r9d
rd_rz:
    test edx, edx
    jg  rd_rz2
    mov edx, dword ptr [rcx+IMG_W]
rd_rz2:
    test r8d, r8d
    jg  rd_rz3
    mov r8d, dword ptr [rcx+IMG_H]
rd_rz3:
    call xu_image_resample
    mov rdx, rax
    lea rcx, [g_rimg]
    call eng_replace
rd_finish:
    mov rax, qword ptr [g_rimg]
    test r14, r14
    jz  rd_ret
    mov qword ptr [r14], rax
    call xu_now_ms2
    sub rax, qword ptr [rsp+50h]
    cvtsi2sd xmm0, rax
    movsd qword ptr [r14+8], xmm0
    mov rax, qword ptr [rsp+0A0h]
    mov qword ptr [r14+16], rax
    mov rax, qword ptr [rsp+0A0h+8]
    mov qword ptr [r14+24], rax
    mov eax, dword ptr [rsp+0A0h+16]
    mov dword ptr [r14+32], eax
rd_ret:
    mov rax, qword ptr [g_rimg]
    XLEAVE 1600h
rd_null:
    xor eax, eax
    XLEAVE 1600h
xu_engine_render ENDP

; 内部：时间
PUBLIC xu_now_ms2
xu_now_ms2 PROC
    sub rsp, 28h
    call xu_now_ms
    add rsp, 28h
    ret
xu_now_ms2 ENDP

; 内部：黑白场 + 伽马 + 曲线合成 LUT（rcx=槽, rdx=p）
eng_lut PROC
    XENTER 2100h
    mov rbx, rcx
    mov r12, rdx
    mov r13, qword ptr [rbx]        ; img
    test r13, r13
    jz  el_done
    ; 是否需要
    xorpd xmm0, xmm0
    movsd xmm1, qword ptr [r12+P_BLACKPOINT*8]
    movq rax, xmm1
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    ja  el_need
    movsd xmm1, qword ptr [r12+P_WHITEPOINT*8]
    subsd xmm1, e_one
    movq rax, xmm1
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    ja  el_need
    movsd xmm1, qword ptr [r12+P_GAMMA*8]
    subsd xmm1, e_one
    movq rax, xmm1
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    ja  el_need
    movsd xmm1, qword ptr [r12+P_WHITES*8]
    movq rax, xmm1
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    ja  el_need
    movsd xmm1, qword ptr [r12+P_BLACKS*8]
    movq rax, xmm1
    and rax, rcx
    movq xmm1, rax
    comisd xmm1, e_1e6
    ja  el_need
    movsd xmm1, qword ptr [r12+P_CURVEEN*8]
    comisd xmm1, e_zero
    jbe el_done
el_need:
    ; denom
    movsd xmm0, qword ptr [r12+P_WHITEPOINT*8]
    subsd xmm0, qword ptr [r12+P_BLACKPOINT*8]
    maxsd xmm0, e_0001
    movsd qword ptr [rsp+2040h], xmm0
    lea rdi, [rsp+40h]
    xor esi, esi
el_loop:
    cmp esi, 256
    jge el_after
    cvtsi2sd xmm0, esi
    divsd xmm0, e_255
    subsd xmm0, qword ptr [r12+P_BLACKPOINT*8]
    divsd xmm0, qword ptr [rsp+2040h]
    maxsd xmm0, e_zero
    minsd xmm0, e_one
    ; whites
    movsd xmm1, qword ptr [r12+P_WHITES*8]
    divsd xmm1, e_100
    mulsd xmm1, e_0p35
    movsd xmm2, xmm0
    mulsd xmm2, xmm0
    mulsd xmm2, xmm0
    mulsd xmm1, xmm2
    addsd xmm0, xmm1
    ; blacks
    movsd xmm1, e_one
    subsd xmm1, xmm0
    mulsd xmm1, xmm1
    movsd xmm2, e_one
    subsd xmm2, xmm0
    mulsd xmm1, xmm2
    movsd xmm2, qword ptr [r12+P_BLACKS*8]
    divsd xmm2, e_100
    mulsd xmm2, e_0p35
    mulsd xmm1, xmm2
    addsd xmm0, xmm1
    maxsd xmm0, e_zero
    minsd xmm0, e_one
    ; gamma
    movsd xmm1, qword ptr [r12+P_GAMMA*8]
    movsd xmm2, e_one
    subsd xmm2, xmm1
    movq rax, xmm2
    mov rcx, 7FFFFFFFFFFFFFFFh
    and rax, rcx
    movq xmm2, rax
    comisd xmm2, e_1e6
    jbe el_nog
    comisd xmm1, e_05
    jae el_g1
    movsd xmm1, e_05
el_g1:
    movsd xmm2, e_one
    divsd xmm2, xmm1
    movsd xmm1, xmm2
    call xu_pow
el_nog:
    call xu_unit_to_byte
    mov dword ptr [rdi+rsi*4], eax
    inc esi
    jmp el_loop
el_after:
    movsd xmm0, qword ptr [r12+P_CURVEEN*8]
    comisd xmm0, e_zero
    jbe el_plain
    ; 四条曲线
    lea rcx, [r12+CURVE_RGB]
    lea rdx, [rsp+440h]
    call xu_curve_lut
    lea rcx, [r12+CURVE_RED]
    lea rdx, [rsp+840h]
    call xu_curve_lut
    lea rcx, [r12+CURVE_GREEN]
    lea rdx, [rsp+0C40h]
    call xu_curve_lut
    lea rcx, [r12+CURVE_BLUE]
    lea rdx, [rsp+1040h]
    call xu_curve_lut
    xor esi, esi
el_c1:
    cmp esi, 256
    jge el_applyc
    mov eax, dword ptr [rdi+rsi*4]  ; base
    lea rdx, [rsp+440h]
    mov eax, dword ptr [rdx+rax*4]  ; master
    lea rdx, [rsp+840h]
    mov ecx, dword ptr [rdx+rax*4]
    lea rdx, [rsp+0C40h]
    mov r8d, dword ptr [rdx+rax*4]
    lea rdx, [rsp+1040h]
    mov r9d, dword ptr [rdx+rax*4]
    ; 写入三条独立输出表
    lea rdx, [rsp+1440h]
    mov dword ptr [rdx+rsi*4], ecx
    lea rdx, [rsp+1840h]
    mov dword ptr [rdx+rsi*4], r8d
    lea rdx, [rsp+1C40h]
    mov dword ptr [rdx+rsi*4], r9d
    inc esi
    jmp el_c1
el_applyc:
    mov rcx, r13
    lea rdx, [rsp+1440h]
    lea r8, [rsp+1840h]
    lea r9, [rsp+1C40h]
    call xu_ops_apply_channel_luts
    jmp el_store
el_plain:
    mov rcx, r13
    lea rdx, [rsp+40h]
    mov r8, rdx
    mov r9, rdx
    call xu_ops_apply_channel_luts
el_store:
    mov rdx, rax
    mov rcx, rbx
    call eng_replace
el_done:
    XLEAVE 2100h
eng_lut ENDP

; int xu_engine_export_cube(const XuParams* p,const wchar_t* path,int size)
PUBLIC xu_engine_export_cube
xu_engine_export_cube PROC
    XENTER 500h
    test rcx, rcx
    jz  cb_fail
    test rdx, rdx
    jz  cb_fail
    mov r12, rcx                    ; p
    mov r13, rdx                    ; path
    mov qword ptr [rsp+158h], rdx   ; 保存路径，循环会覆盖 r13
    mov ecx, r8d
    cmp ecx, 2
    jge cbn1
    mov ecx, 2
cbn1:
    cmp ecx, 64
    jle cbn2
    mov ecx, 64
cbn2:
    mov dword ptr [rsp+40h], ecx    ; n
    mov edx, ecx
    imul edx, ecx
    mov dword ptr [rsp+44h], edx    ; n*n
    mov r14d, edx
    imul edx, ecx
    mov dword ptr [rsp+48h], edx    ; n*n*n
    ; 网格图 n*n 宽 n 高
    mov ecx, r14d
    mov edx, dword ptr [rsp+40h]
    call xu_image_new
    test rax, rax
    jz  cb_fail
    mov r15, rax                    ; grid
    xor r8d, r8d                    ; b
cb_gb:
    cmp r8d, dword ptr [rsp+40h]
    jge cb_fill_done
    xor r9d, r9d                    ; g
cb_gg:
    cmp r9d, dword ptr [rsp+40h]
    jge cb_gbn
    xor r10d, r10d                  ; r
cb_gr:
    cmp r10d, dword ptr [rsp+40h]
    jge cb_ggn
    ; vr=round(255*r/(n-1))
    mov eax, 255
    imul eax, r10d
    mov ecx, dword ptr [rsp+40h]
    dec ecx
    xor edx, edx
    div ecx
    mov r11d, eax
    mov eax, 255
    imul eax, r9d
    xor edx, edx
    div ecx
    mov ebx, eax
    mov eax, 255
    imul eax, r8d
    xor edx, edx
    div ecx
    ; 像素
    mov ecx, r9d
    imul ecx, dword ptr [rsp+44h]
    mov edx, r8d
    imul edx, dword ptr [rsp+40h]
    add ecx, edx
    add ecx, r10d
    mov edx, 0FF000000h
    shl r11d, 16
    shl ebx, 8
    or  edx, r11d
    or  edx, ebx
    or  edx, eax
    mov rsi, qword ptr [r15+IMG_PX]
    mov dword ptr [rsi+rcx*4], edx
    inc r10d
    jmp cb_gr
cb_ggn:
    inc r9d
    jmp cb_gg
cb_gbn:
    inc r8d
    jmp cb_gb
cb_fill_done:
    ; 克隆参数并关掉空间效果
    mov rcx, 6400
    call xu_malloc
    test rax, rax
    jz  cb_unrefgrid
    mov qword ptr [rsp+50h], rax
    mov rcx, rax
    mov rdx, r12
    mov r8d, 6400
    call xu_memcpy
    mov rbx, qword ptr [rsp+50h]
    xorpd xmm0, xmm0
    movsd qword ptr [rbx+P_QUARTER*8], xmm0
    movsd qword ptr [rbx+P_STRAIGHTEN*8], xmm0
    movsd qword ptr [rbx+P_FLIPH*8], xmm0
    movsd qword ptr [rbx+P_FLIPV*8], xmm0
    movsd qword ptr [rbx+P_CROPEN*8], xmm0
    movsd qword ptr [rbx+P_RESIZEEN*8], xmm0
    movsd qword ptr [rbx+P_GRAINEN*8], xmm0
    movsd qword ptr [rbx+P_HALEN*8], xmm0
    movsd qword ptr [rbx+P_GLAREEN*8], xmm0
    movsd qword ptr [rbx+P_DIFFEN*8], xmm0
    movsd qword ptr [rbx+P_CMASKEN*8], xmm0
    movsd qword ptr [rbx+P_SCENEEN*8], xmm0
    movsd qword ptr [rbx+P_VIGEN*8], xmm0
    movsd qword ptr [rbx+P_LENSBLUR*8], xmm0
    movsd qword ptr [rbx+P_SHARPEN*8], xmm0
    movsd qword ptr [rbx+P_DENOISEL*8], xmm0
    movsd qword ptr [rbx+P_DENOISEC*8], xmm0
    movsd qword ptr [rbx+P_CLARITY*8], xmm0
    movsd qword ptr [rbx+P_TEXTURE*8], xmm0
    movsd qword ptr [rbx+P_DEHAZE*8], xmm0
    movsd qword ptr [rbx+P_WMEN*8], xmm0
    movsd qword ptr [rbx+P_EFFECT*8], xmm0
    movsd qword ptr [rbx+P_CVEN*8], xmm0
    lea rcx, [rbx+PSTR_COLORSPACE]
    lea rdx, [s_srgb]
    mov r8d, 32
    call xu_wcscpy
    ; 渲染
    mov rcx, r15
    mov rdx, rbx
    xor r8d, r8d
    lea r9, [rsp+60h]               ; 结果结构
    call xu_engine_render
    mov qword ptr [rsp+58h], rax    ; rendered
    mov rcx, r15
    call xu_image_unref
    mov rcx, rbx
    call xu_free
    cmp qword ptr [rsp+58h], 0
    je  cb_fail
    ; 写 .cube
    lea rsi, [rsp+0B0h]
    mov rcx, rsi
    call xu_sb_init
    mov rcx, rsi
    lea rdx, [s_title]
    call xu_sb_append
    mov rcx, rsi
    lea rdx, [s_lut]
    call xu_sb_append
    lea rcx, [rsp+180h]
    movsxd rdx, dword ptr [rsp+40h]
    call xu_u64toa
    mov rcx, rsi
    lea rdx, [rsp+180h]
    call xu_sb_append
    mov rcx, rsi
    lea rdx, [s_nl]
    call xu_sb_append
    mov rcx, rsi
    lea rdx, [s_dmin]
    call xu_sb_append
    mov rcx, rsi
    lea rdx, [s_dmax]
    call xu_sb_append
    xor r12d, r12d                  ; b
cb_wb:
    cmp r12d, dword ptr [rsp+40h]
    jge cb_wdone
    xor r13d, r13d                  ; g
cb_wg:
    cmp r13d, dword ptr [rsp+40h]
    jge cb_wbn
    xor r14d, r14d                  ; r
cb_wr:
    cmp r14d, dword ptr [rsp+40h]
    jge cb_wgn
    mov eax, r13d
    imul eax, dword ptr [rsp+44h]
    mov ecx, r12d
    imul ecx, dword ptr [rsp+40h]
    add eax, ecx
    add eax, r14d
    mov rdx, qword ptr [rsp+58h]
    mov rdx, qword ptr [rdx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    cvtsi2sd xmm0, ecx
    divsd xmm0, e_255
    mov rcx, rsi
    call ecb_putnum
    mov eax, dword ptr [rdx+rax*4]
    ; 重新取绿蓝
    mov eax, r13d
    imul eax, dword ptr [rsp+44h]
    mov ecx, r12d
    imul ecx, dword ptr [rsp+40h]
    add eax, ecx
    add eax, r14d
    mov rdx, qword ptr [rsp+58h]
    mov rdx, qword ptr [rdx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    cvtsi2sd xmm0, ecx
    divsd xmm0, e_255
    mov rcx, rsi
    call ecb_putnum
    mov eax, r13d
    imul eax, dword ptr [rsp+44h]
    mov ecx, r12d
    imul ecx, dword ptr [rsp+40h]
    add eax, ecx
    add eax, r14d
    mov rdx, qword ptr [rsp+58h]
    mov rdx, qword ptr [rdx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    and eax, 255
    cvtsi2sd xmm0, eax
    divsd xmm0, e_255
    mov rcx, rsi
    call ecb_putnum
    mov rcx, rsi
    lea rdx, [s_nl]
    call xu_sb_append
    inc r14d
    jmp cb_wr
cb_wgn:
    inc r13d
    jmp cb_wg
cb_wbn:
    inc r12d
    jmp cb_wb
cb_wdone:
    mov rcx, r13                    ; path（注意 r13 已被覆盖）
    ; 保存路径到栈
    mov rcx, qword ptr [rsp+158h]
    mov rdx, qword ptr [rsi]
    mov r8, qword ptr [rsi+8]
    call xu_file_write_all
    mov ebx, eax
    mov rcx, rsi
    call xu_sb_free
    mov rcx, qword ptr [rsp+58h]
    call xu_image_unref
    mov eax, ebx
    XLEAVE 500h
cb_unrefgrid:
    mov rcx, r15
    call xu_image_unref
cb_fail:
    xor eax, eax
    XLEAVE 500h
xu_engine_export_cube ENDP

; 内部：写一个 double + 空格（rcx=sb, xmm0）
ecb_putnum PROC
    sub rsp, 68h
    mov qword ptr [rsp+50h], rcx
    lea rcx, [rsp+20h]
    call xu_ftoa
    mov rcx, qword ptr [rsp+50h]
    lea rdx, [rsp+20h]
    call xu_sb_append
    mov rcx, qword ptr [rsp+50h]
    lea rdx, [s_space]
    call xu_sb_append
    add rsp, 68h
    ret
ecb_putnum ENDP

; void xu_engine_build_filename(pattern, source, p, index, out, cap)
; 自定义：rcx=pattern, rdx=source, r8=p, r9d=index, r10=out, r11d=cap
PUBLIC xu_engine_build_filename
xu_engine_build_filename PROC
    XENTER 700h
    mov qword ptr [rsp+150h], rcx   ; pattern
    mov qword ptr [rsp+158h], rdx   ; source
    mov qword ptr [rsp+160h], r8    ; params
    mov dword ptr [rsp+168h], r9d   ; index
    mov qword ptr [rsp+170h], r10   ; out
    mov dword ptr [rsp+178h], r11d  ; cap
    test r10, r10
    jz  bf_done
    cmp r11d, 1
    jl  bf_done
    mov word ptr [r10], 0
    mov rcx, qword ptr [rsp+150h]
    test rcx, rcx
    jz  bf_default
    cmp word ptr [rcx], 0
    jne bf_havepat
bf_default:
    lea rcx, [s_catname]
    mov qword ptr [rsp+150h], rcx
bf_havepat:
    ; stem
    lea rcx, [rsp+40h]
    mov rdx, qword ptr [rsp+158h]
    test rdx, rdx
    jnz bf_stem
    lea rdx, [s_image]
bf_stem:
    mov r8d, 512
    call xu_path_stem
    ; 时间
    lea rcx, [rsp+300h]
    call GetLocalTime
    ; 扫描
    mov r12, qword ptr [rsp+150h]
bf_scan:
    movzx eax, word ptr [r12]
    test eax, eax
    jz  bf_finish
    cmp eax, '%'
    jne bf_char
    ; 找闭合
    lea r13, [r12+2]
    xor r14d, r14d
bf_findc:
    movzx eax, word ptr [r13]
    test eax, eax
    jz  bf_char
    cmp eax, '%'
    je  bf_token
    inc r14d
    cmp r14d, 31
    jge bf_char
    add r13, 2
    jmp bf_findc
bf_token:
    ; 复制 token
    mov eax, r14d
    mov dword ptr [rsp+180h], eax
    lea rcx, [rsp+200h]
    lea rdx, [r12+2]
    mov r8d, r14d
    shl r8, 1
    call xu_memcpy
    ; 终止
    lea rcx, [rsp+200h]
    mov eax, dword ptr [rsp+180h]
    mov word ptr [rcx+rax*2], 0
    ; 比较
    lea rcx, [rsp+200h]
    lea rdx, [s_tok_name]
    call xu_wcscmp
    test eax, eax
    jz  bf_name
    lea rcx, [rsp+200h]
    lea rdx, [s_tok_film]
    call xu_wcscmp
    test eax, eax
    jz  bf_film
    lea rcx, [rsp+200h]
    lea rdx, [s_tok_paper]
    call xu_wcscmp
    test eax, eax
    jz  bf_paper
    lea rcx, [rsp+200h]
    lea rdx, [s_tok_date]
    call xu_wcscmp
    test eax, eax
    jz  bf_date
    lea rcx, [rsp+200h]
    lea rdx, [s_tok_time]
    call xu_wcscmp
    test eax, eax
    jz  bf_time
    lea rcx, [rsp+200h]
    lea rdx, [s_tok_index]
    call xu_wcscmp
    test eax, eax
    jz  bf_index
    jmp bf_adv
bf_name:
    lea rdx, [rsp+40h]
    jmp bf_app
bf_film:
    mov rax, qword ptr [rsp+160h]
    test rax, rax
    jz  bf_app
    lea rdx, [rax+PSTR_FILM]
    jmp bf_app
bf_paper:
    mov rax, qword ptr [rsp+160h]
    test rax, rax
    jz  bf_app
    lea rdx, [rax+PSTR_PRINT]
    jmp bf_app
bf_date:
    lea rcx, [rsp+500h]
    lea rdx, [s_fmt_date]
    movzx r8d, word ptr [rsp+300h]
    movzx r9d, word ptr [rsp+302h]
    movzx eax, word ptr [rsp+306h]
    mov dword ptr [rsp+190h], eax
    mov eax, dword ptr [rsp+190h]
    mov dword ptr [rsp+20h], eax
    call wsprintfW
    lea rdx, [rsp+500h]
    jmp bf_app
bf_time:
    lea rcx, [rsp+500h]
    lea rdx, [s_fmt_time]
    movzx r8d, word ptr [rsp+308h]
    movzx r9d, word ptr [rsp+30Ah]
    movzx eax, word ptr [rsp+30Ch]
    mov dword ptr [rsp+20h], eax
    call wsprintfW
    lea rdx, [rsp+500h]
    jmp bf_app
bf_index:
    lea rcx, [rsp+500h]
    lea rdx, [s_fmt_idx]
    mov r8d, dword ptr [rsp+168h]
    call wsprintfW
    lea rdx, [rsp+500h]
bf_app:
    mov rcx, qword ptr [rsp+170h]
    mov r8d, dword ptr [rsp+178h]
    call xu_wcscat
bf_adv:
    lea r12, [r13+2]
    jmp bf_scan
bf_char:
    lea rcx, [rsp+520h]
    mov word ptr [rcx], ax
    mov word ptr [rcx+2], 0
    mov rcx, qword ptr [rsp+170h]
    lea rdx, [rsp+520h]
    mov r8d, dword ptr [rsp+178h]
    call xu_wcscat
    add r12, 2
    jmp bf_scan
bf_finish:
    mov rcx, qword ptr [rsp+170h]
    cmp word ptr [rcx], 0
    jne bf_done
    lea rdx, [rsp+40h]
    mov r8d, dword ptr [rsp+178h]
    call xu_wcscat
bf_done:
    XLEAVE 700h
xu_engine_build_filename ENDP

; int xu_engine_save_image(XuImage* img,const wchar_t* path,int quality,int sixteenBit)
PUBLIC xu_engine_save_image
xu_engine_save_image PROC
    XENTER 60h
    test rcx, rcx
    jz  sv_fail
    test rdx, rdx
    jz  sv_fail
    test r9d, r9d
    jz  sv_normal
    call xu_image_save_tiff16
    XLEAVE 60h
sv_normal:
    mov rbx, rcx
    mov r12, rdx
    mov r13d, r8d
    mov rcx, r12
    mov edx, '.'
    call xu_wcsrchr
    test rax, rax
    jz  sv_png
    add rax, 2
    mov rcx, rax
    lea rdx, [s_ico]
    call xu_wcsicmp
    test eax, eax
    jnz sv_png
    mov rcx, rbx
    mov rdx, r12
    call xu_image_save_ico
    XLEAVE 60h
sv_png:
    mov rcx, r12
    mov edx, '.'
    call xu_wcsrchr
    test rax, rax
    jz  sv_dpng
    add rax, 2
    mov r8, rax
    jmp sv_go
sv_dpng:
    lea r8, [s_png]
sv_go:
    mov rcx, rbx
    mov rdx, r12
    mov r9d, r13d
    call xu_image_save
    XLEAVE 60h
sv_fail:
    xor eax, eax
    XLEAVE 60h
xu_engine_save_image ENDP

END