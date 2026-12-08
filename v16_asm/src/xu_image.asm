; =============================================================================
; xu_image.asm —— 图像容器、GDI+ 编解码、几何、16 位 TIFF、ICO 与 RAW 兜底
; 作者：徐某
; 这一份是“进出图片”的总闸门：先统一解成 32 位 ARGB，算法只在数组上跑；
; GDI+ 只负责编解码与最终落盘，数值计算一概不交给它。
; =============================================================================
option casemap:none
include xu_defs.inc

EXTERN xu_malloc:PROC
EXTERN xu_calloc:PROC
EXTERN xu_free:PROC
EXTERN xu_memcpy:PROC
EXTERN xu_memset:PROC
EXTERN xu_wcscpy:PROC
EXTERN xu_wcslen:PROC
EXTERN xu_wcsicmp:PROC
EXTERN xu_wcsrchr:PROC
EXTERN xu_log_utf8:PROC
EXTERN xu_log_path:PROC
EXTERN xu_file_read:PROC
EXTERN xu_file_write_all:PROC
EXTERN xu_make_dirs:PROC
EXTERN xu_path_dirname:PROC
EXTERN xu_sqrt:PROC
EXTERN xu_sin:PROC
EXTERN xu_cos:PROC
EXTERN xu_floor:PROC
EXTERN xu_ceil:PROC
EXTERN xu_round_i:PROC
EXTERN xu_clamp_i:PROC
EXTERN xu_imin:PROC

EXTERN GdiplusStartup:PROC
EXTERN GdiplusShutdown:PROC
EXTERN GdipCreateBitmapFromFile:PROC
EXTERN GdipCreateBitmapFromScan0:PROC
EXTERN GdipCreateBitmapFromHBITMAP:PROC
EXTERN GdipGetImageWidth:PROC
EXTERN GdipGetImageHeight:PROC
EXTERN GdipGetImageGraphicsContext:PROC
EXTERN GdipDrawImageRectI:PROC
EXTERN GdipSetInterpolationMode:PROC
EXTERN GdipSetPixelOffsetMode:PROC
EXTERN GdipSetCompositingMode:PROC
EXTERN GdipDeleteGraphics:PROC
EXTERN GdipDisposeImage:PROC
EXTERN GdipSaveImageToFile:PROC
EXTERN CreateFileW:PROC
EXTERN WriteFile:PROC
EXTERN CloseHandle:PROC
EXTERN GetTempPathW:PROC
EXTERN GetTempFileNameW:PROC
EXTERN DeleteFileW:PROC
EXTERN OpenClipboard:PROC
EXTERN GetClipboardData:PROC
EXTERN IsClipboardFormatAvailable:PROC
EXTERN CloseClipboard:PROC
EXTERN CreateDIBSection:PROC
EXTERN DeleteObject:PROC
includelib gdiplus.lib
includelib gdi32.lib
includelib user32.lib
includelib kernel32.lib

.const
align 8
i_zero      REAL8 0.0
i_one       REAL8 1.0
i_half      REAL8 0.5
i_255       REAL8 255.0
i_deg2rad   REAL8 0.017453292519943295
; GDI+ 编码器 CLSID（按 GUID 内存布局书写）
clsid_jpeg  db 01h,0F4h,7Ch,55h, 04h,1Ah, 0D3h,11h, 9Ah,73h,00h,00h,0F8h,1Eh,0F3h,2Eh
clsid_png   db 06h,0F4h,7Ch,55h, 04h,1Ah, 0D3h,11h, 9Ah,73h,00h,00h,0F8h,1Eh,0F3h,2Eh
clsid_bmp   db 00h,0F4h,7Ch,55h, 04h,1Ah, 0D3h,11h, 9Ah,73h,00h,00h,0F8h,1Eh,0F3h,2Eh
clsid_gif   db 02h,0F4h,7Ch,55h, 04h,1Ah, 0D3h,11h, 9Ah,73h,00h,00h,0F8h,1Eh,0F3h,2Eh
clsid_tiff  db 05h,0F4h,7Ch,55h, 04h,1Ah, 0D3h,11h, 9Ah,73h,00h,00h,0F8h,1Eh,0F3h,2Eh
guid_quality db 0B5h,0E4h,5Bh,1Dh, 4Ah,0FAh, 2Dh,45h, 9Ch,0DDh,5Dh,0B3h,51h,05h,0E7h,0EBh

.data
g_gp_token  dq 0
g_gp_ready  dd 0
sz_jpg      dw 'j','p','g',0
sz_jpeg     dw 'j','p','e','g',0
sz_bmp      dw 'b','m','p',0
sz_gif      dw 'g','i','f',0
sz_tif      dw 't','i','f',0
sz_tiff     dw 't','i','f','f',0
sz_ico      dw 'i','c','o',0
sz_png      dw 'p','n','g',0
sz_tmp_tag  dw 'x','u','_',0
sz_openfail db 'open failed',0
sz_ok       db 'saved',0

.code

; =============================================================================
; GDI+ 生命周期
; =============================================================================
PUBLIC xu_gdiplus_init
xu_gdiplus_init PROC
    XENTER 50h
    cmp dword ptr [g_gp_ready], 0
    jne  gi_ok
    lea rcx, [rsp+40h]              ; token 输出
    lea rdx, [rsp+48h]              ; 启动参数
    mov qword ptr [rsp+48h], 1      ; 版本 1
    mov qword ptr [rsp+50h], 0
    mov qword ptr [rsp+58h], 0
    mov qword ptr [rsp+60h], 0
    lea r8, [rsp+70h]               ; 输出结构
    mov qword ptr [rsp+70h], 0
    mov qword ptr [rsp+78h], 0
    call GdiplusStartup
    test eax, eax
    jnz  gi_fail
    mov dword ptr [g_gp_ready], 1
gi_ok:
    mov eax, 1
    XLEAVE 50h
gi_fail:
    xor eax, eax
    XLEAVE 50h
xu_gdiplus_init ENDP

PUBLIC xu_gdiplus_shutdown
xu_gdiplus_shutdown PROC
    sub rsp, 28h
    cmp dword ptr [g_gp_ready], 0
    je  gsd_done
    mov rcx, qword ptr [g_gp_token]
    test rcx, rcx
    jz  gsd_clear
    call GdiplusShutdown
gsd_clear:
    mov qword ptr [g_gp_token], 0
    mov dword ptr [g_gp_ready], 0
gsd_done:
    add rsp, 28h
    ret
xu_gdiplus_shutdown ENDP

; =============================================================================
; 容器
; =============================================================================
PUBLIC xu_image_new
xu_image_new PROC
    XENTER 40h
    mov ebx, ecx
    mov esi, edx
    cmp ebx, 1
    jge in_w
    mov ebx, 1
in_w:
    cmp esi, 1
    jge in_h
    mov esi, 1
in_h:
    mov rcx, IMG_SIZE
    call xu_calloc
    test rax, rax
    jz  in_fail
    mov r12, rax
    mov dword ptr [r12+IMG_W], ebx
    mov dword ptr [r12+IMG_H], esi
    mov dword ptr [r12+IMG_REFS], 1
    mov eax, ebx
    imul eax, esi
    shl rax, 2
    mov rcx, rax
    call xu_calloc
    mov qword ptr [rsp+48h], rax
    mov rax, qword ptr [rsp+48h]
    test rax, rax
    jz  in_free
    mov qword ptr [r12+IMG_PX], rax
    mov rax, r12
    XLEAVE 40h
in_free:
    mov rcx, r12
    call xu_free
in_fail:
    xor eax, eax
    XLEAVE 40h
xu_image_new ENDP

PUBLIC xu_image_clone
xu_image_clone PROC
    XENTER 30h
    test rcx, rcx
    jz  ic_fail
    mov rbx, rcx
    mov ecx, dword ptr [rbx+IMG_W]
    mov edx, dword ptr [rbx+IMG_H]
    mov rcx, rbx
    mov ecx, dword ptr [rbx+IMG_W]
    mov edx, dword ptr [rbx+IMG_H]
    call xu_image_new
    mov qword ptr [rsp+48h], rax
    mov rax, qword ptr [rsp+48h]
    test rax, rax
    jz  ic_fail
    mov rsi, rax
    mov rcx, qword ptr [rsi+IMG_PX]
    mov rdx, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    shl rax, 2
    mov r8, rax
    call xu_memcpy
    mov rax, rsi
    XLEAVE 30h
ic_fail:
    xor eax, eax
    XLEAVE 30h
xu_image_clone ENDP

PUBLIC xu_image_ref
xu_image_ref PROC
    test rcx, rcx
    jz  ir_done
    lock inc dword ptr [rcx+IMG_REFS]
ir_done:
    ret
xu_image_ref ENDP

PUBLIC xu_image_unref
xu_image_unref PROC
    test rcx, rcx
    jz  iu_done
    mov eax, -1
    lock xadd dword ptr [rcx+IMG_REFS], eax
    cmp eax, 1
    jne iu_done
    push rbx                        ; 保存结构指针
    mov rbx, rcx
    mov rcx, qword ptr [rbx+IMG_PX]
    call xu_free                    ; 释放像素
    mov rcx, rbx
    call xu_free                    ; 释放结构
    pop rbx
iu_done:
    ret
xu_image_unref ENDP

PUBLIC xu_image_get
xu_image_get PROC
    test rcx, rcx
    jz  ig_zero
    cmp edx, 0
    jge ig_x1
    xor edx, edx
ig_x1:
    mov eax, dword ptr [rcx+IMG_W]
    dec eax
    cmp edx, eax
    jle ig_x2
    mov edx, eax
ig_x2:
    cmp r8d, 0
    jge ig_y1
    xor r8d, r8d
ig_y1:
    mov eax, dword ptr [rcx+IMG_H]
    dec eax
    cmp r8d, eax
    jle ig_y2
    mov r8d, eax
ig_y2:
    mov eax, dword ptr [rcx+IMG_W]
    imul eax, r8d
    add eax, edx
    mov rdx, qword ptr [rcx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    ret
ig_zero:
    xor eax, eax
    ret
xu_image_get ENDP

PUBLIC xu_image_set
xu_image_set PROC
    test rcx, rcx
    jz  is_done
    cmp edx, 0
    jl  is_done
    cmp r8d, 0
    jl  is_done
    cmp edx, dword ptr [rcx+IMG_W]
    jge is_done
    cmp r8d, dword ptr [rcx+IMG_H]
    jge is_done
    mov eax, dword ptr [rcx+IMG_W]
    imul eax, r8d
    add eax, edx
    mov rdx, qword ptr [rcx+IMG_PX]
    mov dword ptr [rdx+rax*4], r9d
is_done:
    ret
xu_image_set ENDP

; 内部：四邻域单通道加权（不访问栈局部）
; r14d=p00 edi=p10 ebp=p01 r11d=p11 xmm2=fx xmm3=fy ecx=移位 -> eax
xu_blend_ch PROC
    movsd xmm4, i_one
    subsd xmm4, xmm2                ; 1-fx
    movsd xmm5, i_one
    subsd xmm5, xmm3                ; 1-fy
    mov eax, r14d
    shr eax, cl
    and eax, 0FFh
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm4
    mulsd xmm0, xmm5
    mov eax, edi
    shr eax, cl
    and eax, 0FFh
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm2
    mulsd xmm1, xmm5
    addsd xmm0, xmm1
    mov eax, ebp
    shr eax, cl
    and eax, 0FFh
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm4
    mulsd xmm1, xmm3
    addsd xmm0, xmm1
    mov eax, r11d
    shr eax, cl
    and eax, 0FFh
    cvtsi2sd xmm1, eax
    mulsd xmm1, xmm2
    mulsd xmm1, xmm3
    addsd xmm0, xmm1
    addsd xmm0, i_half
    cvttsd2si eax, xmm0
    ret
xu_blend_ch ENDP

; XuPixel xu_image_sample(const XuImage* img,double x,double y)  rcx,xmm0,xmm1
PUBLIC xu_image_sample
xu_image_sample PROC
    XENTER 60h
    test rcx, rcx
    jz  sm_zero
    mov rbx, rcx
    mov eax, dword ptr [rbx+IMG_W]
    dec eax
    cvtsi2sd xmm2, eax
    maxsd xmm0, i_zero
    minsd xmm0, xmm2                ; cx
    mov eax, dword ptr [rbx+IMG_H]
    dec eax
    cvtsi2sd xmm3, eax
    maxsd xmm1, i_zero
    minsd xmm1, xmm3                ; cy
    movsd qword ptr [rsp+40h], xmm0
    movsd qword ptr [rsp+48h], xmm1
    call xu_floor
    cvttsd2si r12d, xmm0            ; x0
    movsd xmm0, qword ptr [rsp+48h]
    call xu_floor
    cvttsd2si r13d, xmm0            ; y0
    mov eax, dword ptr [rbx+IMG_W]
    lea r15d, [r12+1]
    cmp r15d, eax
    jl  sm_x1
    mov r15d, r12d                  ; x1
sm_x1:
    mov eax, dword ptr [rbx+IMG_H]
    lea r10d, [r13+1]
    cmp r10d, eax
    jl  sm_y1
    mov r10d, r13d                  ; y1
sm_y1:
    cvtsi2sd xmm2, r12d
    movsd xmm0, qword ptr [rsp+40h]
    subsd xmm0, xmm2
    movsd qword ptr [rsp+50h], xmm0 ; fx
    cvtsi2sd xmm2, r13d
    movsd xmm0, qword ptr [rsp+48h]
    subsd xmm0, xmm2
    movsd qword ptr [rsp+58h], xmm0 ; fy
    ; 取四点
    mov rcx, rbx
    mov edx, r12d
    mov r8d, r13d
    call xu_image_get
    mov r14d, eax                   ; p00
    mov rcx, rbx
    mov edx, r15d
    mov r8d, r13d
    call xu_image_get
    mov edi, eax                    ; p10
    mov rcx, rbx
    mov edx, r12d
    mov r8d, r10d
    call xu_image_get
    mov ebp, eax                    ; p01
    mov rcx, rbx
    mov edx, r15d
    mov r8d, r10d
    call xu_image_get
    mov r11d, eax                   ; p11
    movsd xmm2, qword ptr [rsp+50h]
    movsd xmm3, qword ptr [rsp+58h]
    mov ecx, 24
    call xu_blend_ch
    mov r8d, eax                    ; a
    mov ecx, 16
    call xu_blend_ch
    mov r9d, eax                    ; r
    mov ecx, 8
    call xu_blend_ch
    mov r10d, eax                   ; g
    xor ecx, ecx
    call xu_blend_ch
    shl r8d, 24
    shl r9d, 16
    shl r10d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    XLEAVE 60h
sm_zero:
    xor eax, eax
    XLEAVE 60h
xu_image_sample ENDP

; XuPixel xu_image_avg_color(const XuImage* img)
PUBLIC xu_image_avg_color
xu_image_avg_color PROC
    XENTER 40h
    test rcx, rcx
    jz  ac_zero
    mov rbx, rcx
    mov eax, dword ptr [rbx+IMG_W]
    xor edx, edx
    mov ecx, 200
    div ecx
    test eax, eax
    jnz  ac_sx
    mov eax, 1
ac_sx:
    mov r13d, eax
    mov eax, dword ptr [rbx+IMG_H]
    xor edx, edx
    mov ecx, 200
    div ecx
    test eax, eax
    jnz  ac_sy
    mov eax, 1
ac_sy:
    mov r14d, eax
    xor r15d, r15d
    xor r8d, r8d
    xor r9d, r9d
    xor r10d, r10d
    xor r11d, r11d
ac_yloop:
    cmp r15d, dword ptr [rbx+IMG_H]
    jge ac_done
    xor esi, esi
ac_xloop:
    cmp esi, dword ptr [rbx+IMG_W]
    jge ac_ynext
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, r15d
    add eax, esi
    mov rdx, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    mov ecx, eax
    shr ecx, 16
    and ecx, 0FFh
    add r8d, ecx
    mov ecx, eax
    shr ecx, 8
    and ecx, 0FFh
    add r9d, ecx
    and eax, 0FFh
    add r10d, eax
    inc r11d
    add esi, r13d
    jmp ac_xloop
ac_ynext:
    add r15d, r14d
    jmp ac_yloop
ac_done:
    test r11d, r11d
    jz  ac_zero
    mov eax, r8d
    xor edx, edx
    div r11d
    mov r8d, eax
    mov eax, r9d
    xor edx, edx
    div r11d
    mov r9d, eax
    mov eax, r10d
    xor edx, edx
    div r11d
    mov r10d, eax
    mov eax, 0FF000000h
    shl r8d, 16
    shl r9d, 8
    or  eax, r8d
    or  eax, r9d
    or  eax, r10d
    XLEAVE 40h
ac_zero:
    xor eax, eax
    XLEAVE 40h
xu_image_avg_color ENDP

; XuImage* xu_image_resample(const XuImage* src,int w,int h)
PUBLIC xu_image_resample
xu_image_resample PROC
    XENTER 60h
    mov rbx, rcx
    mov r12d, edx
    mov r13d, r8d
    cmp r12d, 1
    jge rs_w
    mov r12d, 1
rs_w:
    cmp r13d, 1
    jge rs_h
    mov r13d, 1
rs_h:
    mov ecx, r12d
    mov edx, r13d
    call xu_image_new
    test rax, rax
    jz  rs_fail
    mov r14, rax
    cvtsi2sd xmm4, dword ptr [rbx+IMG_W]
    cvtsi2sd xmm5, r12d
    divsd xmm4, xmm5
    cvtsi2sd xmm6, dword ptr [rbx+IMG_H]
    cvtsi2sd xmm7, r13d
    divsd xmm6, xmm7
    movsd qword ptr [rsp+40h], xmm4 ; sx
    movsd qword ptr [rsp+48h], xmm6 ; sy
    xor esi, esi
rs_yloop:
    cmp esi, r13d
    jge rs_done
    xor edi, edi
rs_xloop:
    cmp edi, r12d
    jge rs_ynext
    cvtsi2sd xmm1, esi
    addsd xmm1, i_half
    mulsd xmm1, qword ptr [rsp+48h]
    subsd xmm1, i_half              ; srcY
    cvtsi2sd xmm0, edi
    addsd xmm0, i_half
    mulsd xmm0, qword ptr [rsp+40h]
    subsd xmm0, i_half              ; srcX
    mov rcx, rbx
    call xu_image_sample
    mov rcx, qword ptr [r14+IMG_PX]
    mov edx, esi
    imul edx, r12d
    add edx, edi
    mov dword ptr [rcx+rdx*4], eax
    inc edi
    jmp rs_xloop
rs_ynext:
    inc esi
    jmp rs_yloop
rs_done:
    mov rax, r14
    XLEAVE 60h
rs_fail:
    xor eax, eax
    XLEAVE 60h
xu_image_resample ENDP

; XuImage* xu_image_fit_preview(const XuImage* src,int maxEdge)
PUBLIC xu_image_fit_preview
xu_image_fit_preview PROC
    XENTER 30h
    test rcx, rcx
    jz  fp_fail
    mov rbx, rcx
    mov r12d, edx
    cmp r12d, 64
    jge fp_e
    mov r12d, 64
fp_e:
    mov r13d, dword ptr [rbx+IMG_W]
    cmp dword ptr [rbx+IMG_H], r13d
    jle fp_l
    mov r13d, dword ptr [rbx+IMG_H]
fp_l:
    cmp r13d, r12d
    jg  fp_scale
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 30h
fp_scale:
    cvtsi2sd xmm0, r12d
    cvtsi2sd xmm1, r13d
    divsd xmm0, xmm1
    movsd qword ptr [rsp+40h], xmm0
    cvtsi2sd xmm0, dword ptr [rbx+IMG_W]
    mulsd xmm0, qword ptr [rsp+40h]
    call xu_round_i
    mov r12d, eax
    cmp r12d, 1
    jge fp_w
    mov r12d, 1
fp_w:
    cvtsi2sd xmm0, dword ptr [rbx+IMG_H]
    mulsd xmm0, qword ptr [rsp+40h]
    call xu_round_i
    mov r13d, eax
    cmp r13d, 1
    jge fp_h
    mov r13d, 1
fp_h:
    mov rcx, rbx
    mov edx, r12d
    mov r8d, r13d
    call xu_image_resample
    XLEAVE 30h
fp_fail:
    xor eax, eax
    XLEAVE 30h
xu_image_fit_preview ENDP

; XuImage* xu_image_rotate_quarter(const XuImage* src,int turns)
PUBLIC xu_image_rotate_quarter
xu_image_rotate_quarter PROC
    XENTER 50h
    test rcx, rcx
    jz  rq_fail
    mov rbx, rcx
    mov eax, edx
    cdq
    mov ecx, 4
    idiv ecx
    add edx, 4
    and edx, 3
    mov r12d, edx
    test r12d, r12d
    jnz rq_1
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 50h
rq_1:
    mov r13d, dword ptr [rbx+IMG_W]
    mov r14d, dword ptr [rbx+IMG_H]
    cmp r12d, 2
    je  rq_swapdone
    mov r13d, dword ptr [rbx+IMG_H]
    mov r14d, dword ptr [rbx+IMG_W]
rq_swapdone:
    mov ecx, r13d
    mov edx, r14d
    call xu_image_new
    test rax, rax
    jz  rq_fail
    mov r15, rax
    xor esi, esi
rq_yloop:
    cmp esi, dword ptr [rbx+IMG_H]
    jge rq_done
    xor edi, edi
rq_xloop:
    cmp edi, dword ptr [rbx+IMG_W]
    jge rq_ynext
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rbx+IMG_PX]
    mov r8d, dword ptr [rdx+rax*4]
    cmp r12d, 2
    jne rq_90
    mov eax, dword ptr [rbx+IMG_H]
    dec eax
    sub eax, esi
    mov ecx, dword ptr [rbx+IMG_W]
    dec ecx
    sub ecx, edi
    jmp rq_store
rq_90:
    cmp r12d, 1
    jne rq_ccw
    mov eax, dword ptr [rbx+IMG_H]
    dec eax
    sub eax, esi                    ; nx
    mov ecx, edi                    ; ny
    jmp rq_store
rq_ccw:
    mov eax, esi                    ; nx
    mov ecx, dword ptr [rbx+IMG_W]
    dec ecx
    sub ecx, edi                    ; ny
rq_store:
    mov edx, dword ptr [r15+IMG_W]
    imul edx, ecx
    add edx, eax
    mov rcx, qword ptr [r15+IMG_PX]
    mov dword ptr [rcx+rdx*4], r8d
    inc edi
    jmp rq_xloop
rq_ynext:
    inc esi
    jmp rq_yloop
rq_done:
    mov rax, r15
    XLEAVE 50h
rq_fail:
    xor eax, eax
    XLEAVE 50h
xu_image_rotate_quarter ENDP

; XuImage* xu_image_flip(const XuImage* src,int horiz,int vert)
PUBLIC xu_image_flip
xu_image_flip PROC
    XENTER 50h
    test rcx, rcx
    jz  fq_fail
    mov rbx, rcx
    mov r12d, edx
    mov r13d, r8d
    mov ecx, dword ptr [rbx+IMG_W]
    mov edx, dword ptr [rbx+IMG_H]
    call xu_image_new
    test rax, rax
    jz  fq_fail
    mov r14, rax
    xor esi, esi
fq_yloop:
    cmp esi, dword ptr [rbx+IMG_H]
    jge fq_done
    mov r15d, esi
    test r13d, r13d
    jz  fq_y1
    mov eax, dword ptr [rbx+IMG_H]
    dec eax
    sub eax, esi
    mov r15d, eax
fq_y1:
    xor edi, edi
fq_xloop:
    cmp edi, dword ptr [rbx+IMG_W]
    jge fq_ynext
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rbx+IMG_PX]
    mov r8d, dword ptr [rdx+rax*4]
    mov ecx, edi
    test r12d, r12d
    jz  fq_x1
    mov ecx, dword ptr [rbx+IMG_W]
    dec ecx
    sub ecx, edi
fq_x1:
    mov eax, dword ptr [r14+IMG_W]
    imul eax, r15d
    add eax, ecx
    mov rdx, qword ptr [r14+IMG_PX]
    mov dword ptr [rdx+rax*4], r8d
    inc edi
    jmp fq_xloop
fq_ynext:
    inc esi
    jmp fq_yloop
fq_done:
    mov rax, r14
    XLEAVE 50h
fq_fail:
    xor eax, eax
    XLEAVE 50h
xu_image_flip ENDP

; XuImage* xu_image_crop(src,x,y,w,h)  rcx,edx,r8d,r9d,r10d
PUBLIC xu_image_crop
xu_image_crop PROC
    XENTER 50h
    test rcx, rcx
    jz  cp_fail
    mov rbx, rcx
    mov r12d, edx
    mov r13d, r8d
    mov r14d, r9d
    mov r15d, r10d
    cmp r14d, 1
    jge cp_w
    mov r14d, 1
cp_w:
    cmp r15d, 1
    jge cp_h
    mov r15d, 1
cp_h:
    cmp r14d, dword ptr [rbx+IMG_W]
    jle cp_w2
    mov r14d, dword ptr [rbx+IMG_W]
cp_w2:
    cmp r15d, dword ptr [rbx+IMG_H]
    jle cp_h2
    mov r15d, dword ptr [rbx+IMG_H]
cp_h2:
    test r12d, r12d
    jge cp_x1
    xor r12d, r12d
cp_x1:
    mov eax, dword ptr [rbx+IMG_W]
    sub eax, r14d
    cmp r12d, eax
    jle cp_x2
    mov r12d, eax
cp_x2:
    test r13d, r13d
    jge cp_y1
    xor r13d, r13d
cp_y1:
    mov eax, dword ptr [rbx+IMG_H]
    sub eax, r15d
    cmp r13d, eax
    jle cp_y2
    mov r13d, eax
cp_y2:
    mov ecx, r14d
    mov edx, r15d
    call xu_image_new
    test rax, rax
    jz  cp_fail
    mov rbp, rax
    xor esi, esi
cp_loop:
    cmp esi, r15d
    jge cp_done
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, r13d
    add ecx, esi
    imul eax, ecx
    add eax, r12d
    mov rdx, qword ptr [rbx+IMG_PX]
    lea rdx, [rdx+rax*4]
    mov eax, dword ptr [rbp+IMG_W]
    imul eax, esi
    mov rcx, qword ptr [rbp+IMG_PX]
    lea rcx, [rcx+rax*4]
    mov r8d, r14d
    shl r8, 2
    call xu_memcpy
    inc esi
    jmp cp_loop
cp_done:
    mov rax, rbp
    XLEAVE 50h
cp_fail:
    xor eax, eax
    XLEAVE 50h
xu_image_crop ENDP

; XuImage* xu_image_trim_transparent(const XuImage* src)
PUBLIC xu_image_trim_transparent
xu_image_trim_transparent PROC
    XENTER 60h
    test rcx, rcx
    jz  tp_fail
    mov rbx, rcx
    mov r12d, dword ptr [rbx+IMG_W]
    mov r13d, dword ptr [rbx+IMG_H]
    mov r14d, -1
    mov r15d, -1
    xor esi, esi
tp_yloop:
    cmp esi, dword ptr [rbx+IMG_H]
    jge tp_scan_done
    xor edi, edi
tp_xloop:
    cmp edi, dword ptr [rbx+IMG_W]
    jge tp_ynext
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    shr eax, 24
    cmp eax, 8
    jbe tp_next
    cmp edi, r12d
    jge tp_a
    mov r12d, edi
tp_a:
    cmp edi, r14d
    jle tp_b
    mov r14d, edi
tp_b:
    cmp esi, r13d
    jge tp_c
    mov r13d, esi
tp_c:
    cmp esi, r15d
    jle tp_next
    mov r15d, esi
tp_next:
    inc edi
    jmp tp_xloop
tp_ynext:
    inc esi
    jmp tp_yloop
tp_scan_done:
    cmp r14d, r12d
    jl  tp_clone
    test r12d, r12d
    jnz tp_crop
    test r13d, r13d
    jnz tp_crop
    mov eax, dword ptr [rbx+IMG_W]
    dec eax
    cmp r14d, eax
    jne tp_crop
    mov eax, dword ptr [rbx+IMG_H]
    dec eax
    cmp r15d, eax
    je  tp_clone
tp_crop:
    mov rcx, rbx
    mov edx, r12d
    mov r8d, r13d
    mov r9d, r14d
    sub r9d, r12d
    inc r9d
    mov r10d, r15d
    sub r10d, r13d
    inc r10d
    call xu_image_crop
    XLEAVE 60h
tp_clone:
    mov rcx, rbx
    call xu_image_clone
    XLEAVE 60h
tp_fail:
    xor eax, eax
    XLEAVE 60h
xu_image_trim_transparent ENDP

; XuImage* xu_image_rotate_free(const XuImage* src,double degrees)
PUBLIC xu_image_rotate_free
xu_image_rotate_free PROC
    XENTER 90h
    test rcx, rcx
    jz  rf_fail
    mov rbx, rcx
    mulsd xmm0, i_deg2rad
    movsd qword ptr [rsp+40h], xmm0
    call xu_cos
    movsd qword ptr [rsp+48h], xmm0 ; cs
    movsd xmm0, qword ptr [rsp+40h]
    call xu_sin
    movsd qword ptr [rsp+50h], xmm0 ; sn
    mov rdi, 7FFFFFFFFFFFFFFFh      ; 绝对值掩码
    cvtsi2sd xmm0, dword ptr [rbx+IMG_W]
    mulsd xmm0, qword ptr [rsp+48h]
    movq rax, xmm0
    and rax, rdi
    movq xmm0, rax
    cvtsi2sd xmm1, dword ptr [rbx+IMG_H]
    mulsd xmm1, qword ptr [rsp+50h]
    movq rax, xmm1
    and rax, rdi
    movq xmm1, rax
    addsd xmm0, xmm1
    call xu_ceil
    cvttsd2si r12d, xmm0
    cmp r12d, 1
    jge rf_w
    mov r12d, 1
rf_w:
    cvtsi2sd xmm0, dword ptr [rbx+IMG_W]
    mulsd xmm0, qword ptr [rsp+50h]
    movq rax, xmm0
    and rax, rdi
    movq xmm0, rax
    cvtsi2sd xmm1, dword ptr [rbx+IMG_H]
    mulsd xmm1, qword ptr [rsp+48h]
    movq rax, xmm1
    and rax, rdi
    movq xmm1, rax
    addsd xmm0, xmm1
    call xu_ceil
    cvttsd2si r13d, xmm0
    cmp r13d, 1
    jge rf_h
    mov r13d, 1
rf_h:
    mov ecx, r12d
    mov edx, r13d
    call xu_image_new
    test rax, rax
    jz  rf_fail
    mov r14, rax
    cvtsi2sd xmm0, dword ptr [rbx+IMG_W]
    subsd xmm0, i_one
    mulsd xmm0, i_half
    movsd qword ptr [rsp+58h], xmm0 ; cx
    cvtsi2sd xmm0, dword ptr [rbx+IMG_H]
    subsd xmm0, i_one
    mulsd xmm0, i_half
    movsd qword ptr [rsp+60h], xmm0 ; cy
    cvtsi2sd xmm0, r12d
    subsd xmm0, i_one
    mulsd xmm0, i_half
    movsd qword ptr [rsp+68h], xmm0 ; ncx
    cvtsi2sd xmm0, r13d
    subsd xmm0, i_one
    mulsd xmm0, i_half
    movsd qword ptr [rsp+70h], xmm0 ; ncy
    xor esi, esi
rf_yloop:
    cmp esi, r13d
    jge rf_done
    xor edi, edi
rf_xloop:
    cmp edi, r12d
    jge rf_ynext
    cvtsi2sd xmm0, edi
    subsd xmm0, qword ptr [rsp+68h]
    cvtsi2sd xmm1, esi
    subsd xmm1, qword ptr [rsp+70h]
    movsd xmm2, xmm0
    mulsd xmm2, qword ptr [rsp+48h]
    movsd xmm3, xmm1
    mulsd xmm3, qword ptr [rsp+50h]
    addsd xmm2, xmm3
    addsd xmm2, qword ptr [rsp+58h] ; sx
    movsd xmm3, xmm0
    mulsd xmm3, qword ptr [rsp+50h]
    movsd xmm4, xmm1
    mulsd xmm4, qword ptr [rsp+48h]
    subsd xmm4, xmm3
    addsd xmm4, qword ptr [rsp+60h] ; sy
    xorpd xmm5, xmm5
    comisd xmm2, xmm5
    jb  rf_skip
    comisd xmm4, xmm5
    jb  rf_skip
    cvtsi2sd xmm5, dword ptr [rbx+IMG_W]
    subsd xmm5, i_one
    comisd xmm2, xmm5
    ja  rf_skip
    cvtsi2sd xmm5, dword ptr [rbx+IMG_H]
    subsd xmm5, i_one
    comisd xmm4, xmm5
    ja  rf_skip
    movapd xmm0, xmm2
    movapd xmm1, xmm4
    mov rcx, rbx
    call xu_image_sample
    mov edx, dword ptr [r14+IMG_W]
    imul edx, esi
    add edx, edi
    mov rcx, qword ptr [r14+IMG_PX]
    mov dword ptr [rcx+rdx*4], eax
rf_skip:
    inc edi
    jmp rf_xloop
rf_ynext:
    inc esi
    jmp rf_yloop
rf_done:
    mov rcx, r14
    call xu_image_trim_transparent
    mov r15, rax
    mov rcx, r14
    call xu_image_unref
    mov rax, r15
    XLEAVE 90h
rf_fail:
    xor eax, eax
    XLEAVE 90h
xu_image_rotate_free ENDP

; void xu_image_blend(dst,src,ox,oy,opacity)  rcx,rdx,r8d,r9d,xmm0
PUBLIC xu_image_blend
xu_image_blend PROC
    XENTER 60h
    test rcx, rcx
    jz  bd_done
    test rdx, rdx
    jz  bd_done
    mov qword ptr [rsp+40h], rcx   ; dst
    mov qword ptr [rsp+48h], rdx   ; src
    mov dword ptr [rsp+50h], r8d   ; ox
    mov dword ptr [rsp+54h], r9d   ; oy
    mulsd xmm0, i_255
    addsd xmm0, i_half
    cvttsd2si eax, xmm0
    cmp eax, 0
    jge bd_a1
    xor eax, eax
bd_a1:
    cmp eax, 255
    jle bd_a2
    mov eax, 255
bd_a2:
    mov dword ptr [rsp+58h], eax   ; 全局 alpha
    xor esi, esi                    ; j
bd_yloop:
    mov rdx, qword ptr [rsp+48h]
    cmp esi, dword ptr [rdx+IMG_H]
    jge bd_done
    mov eax, dword ptr [rsp+54h]
    add eax, esi                    ; ty
    cmp eax, 0
    jl  bd_ynext
    mov rcx, qword ptr [rsp+40h]
    cmp eax, dword ptr [rcx+IMG_H]
    jge bd_done
    mov dword ptr [rsp+5Ch], eax   ; ty
    xor edi, edi
bd_xloop:
    mov rdx, qword ptr [rsp+48h]
    cmp edi, dword ptr [rdx+IMG_W]
    jge bd_ynext
    mov eax, dword ptr [rsp+50h]
    add eax, edi                    ; tx
    cmp eax, 0
    jl  bd_xnext
    mov rcx, qword ptr [rsp+40h]
    cmp eax, dword ptr [rcx+IMG_W]
    jge bd_xnext
    mov dword ptr [rsp+60h], eax   ; tx
    ; 源像素
    mov eax, dword ptr [rdx+IMG_W]
    imul eax, esi
    add eax, edi
    mov rdx, qword ptr [rdx+IMG_PX]
    mov r11d, dword ptr [rdx+rax*4]
    ; sa
    mov eax, r11d
    shr eax, 24
    imul eax, dword ptr [rsp+58h]
    xor edx, edx
    mov ecx, 255
    div ecx
    test eax, eax
    jz  bd_xnext
    mov r8d, eax                    ; sa
    ; 目标像素
    mov rcx, qword ptr [rsp+40h]
    mov eax, dword ptr [rcx+IMG_W]
    imul eax, dword ptr [rsp+5Ch]
    add eax, dword ptr [rsp+60h]
    mov rdx, qword ptr [rcx+IMG_PX]
    mov r9d, dword ptr [rdx+rax*4]  ; dp
    mov r10d, 255
    sub r10d, r8d                   ; 255-sa
    ; 红
    mov eax, r11d
    shr eax, 16
    and eax, 0FFh
    imul eax, r8d
    mov ecx, r9d
    shr ecx, 16
    and ecx, 0FFh
    imul ecx, r10d
    add eax, ecx
    xor edx, edx
    mov ecx, 255
    div ecx
    mov r13d, eax
    ; 绿
    mov eax, r11d
    shr eax, 8
    and eax, 0FFh
    imul eax, r8d
    mov ecx, r9d
    shr ecx, 8
    and ecx, 0FFh
    imul ecx, r10d
    add eax, ecx
    xor edx, edx
    mov ecx, 255
    div ecx
    mov r14d, eax
    ; 蓝
    mov eax, r11d
    and eax, 0FFh
    imul eax, r8d
    mov ecx, r9d
    and ecx, 0FFh
    imul ecx, r10d
    add eax, ecx
    xor edx, edx
    mov ecx, 255
    div ecx
    mov r15d, eax
    ; alpha 取大
    mov eax, r9d
    shr eax, 24
    cmp eax, r8d
    jge bd_alpha
    mov eax, r8d
bd_alpha:
    shl eax, 24
    shl r13d, 16
    shl r14d, 8
    or  eax, r13d
    or  eax, r14d
    or  eax, r15d
    ; 写回
    mov rcx, qword ptr [rsp+40h]
    mov edx, dword ptr [rcx+IMG_W]
    imul edx, dword ptr [rsp+5Ch]
    add edx, dword ptr [rsp+60h]
    mov rcx, qword ptr [rcx+IMG_PX]
    mov dword ptr [rcx+rdx*4], eax
bd_xnext:
    inc edi
    jmp bd_xloop
bd_ynext:
    inc esi
    jmp bd_yloop
bd_done:
    XLEAVE 60h
xu_image_blend ENDP

; =============================================================================
; GDI+ 编解码
; =============================================================================
; 内部：GDI+ 位图转 XuImage（会接管位图所有权）
xu_image_from_gpbitmap PROC
    XENTER 70h
    mov rbx, rcx                    ; GpBitmap*
    test rbx, rbx
    jz  fg_fail
    mov rcx, rbx
    lea rdx, [rsp+40h]
    call GdipGetImageWidth
    test eax, eax
    jnz fg_dispose
    lea rdx, [rsp+44h]
    mov rcx, rbx
    call GdipGetImageHeight
    test eax, eax
    jnz fg_dispose
    mov ecx, dword ptr [rsp+40h]
    mov edx, dword ptr [rsp+44h]
    call xu_image_new
    test rax, rax
    jz  fg_dispose
    mov rsi, rax                    ; 目标图像
    ; 引用内存建 GDI+ 位图
    mov ecx, dword ptr [rsi+IMG_W]
    mov edx, dword ptr [rsi+IMG_H]
    mov r8d, ecx
    shl r8d, 2                      ; stride
    mov r9d, 26200Ah                ; PixelFormat32bppARGB
    mov rax, qword ptr [rsi+IMG_PX]
    mov qword ptr [rsp+20h], rax
    lea rax, [rsp+48h]
    mov qword ptr [rsp+28h], rax    ; 输出位图
    call GdipCreateBitmapFromScan0
    test eax, eax
    jnz fg_freeimg
    mov rcx, qword ptr [rsp+48h]
    lea rdx, [rsp+50h]
    call GdipGetImageGraphicsContext
    test eax, eax
    jnz fg_dispose_dst
    mov r12, qword ptr [rsp+50h]    ; graphics
    mov rcx, r12
    mov edx, 7                      ; HighQualityBicubic
    call GdipSetInterpolationMode
    mov rcx, r12
    mov edx, 4                      ; HighQuality pixel offset
    call GdipSetPixelOffsetMode
    mov rcx, r12
    xor edx, edx                    ; SourceOver
    call GdipSetCompositingMode
    mov rcx, r12
    mov rdx, rbx
    xor r8d, r8d
    xor r9d, r9d
    mov eax, dword ptr [rsp+40h]
    mov dword ptr [rsp+20h], eax
    mov eax, dword ptr [rsp+44h]
    mov dword ptr [rsp+28h], eax
    call GdipDrawImageRectI
    mov rcx, r12
    call GdipDeleteGraphics
    mov rcx, qword ptr [rsp+48h]
    call GdipDisposeImage
    mov rcx, rbx
    call GdipDisposeImage
    ; 检测 alpha 是否全零
    mov rcx, qword ptr [rsi+IMG_PX]
    mov eax, dword ptr [rcx]
    shr eax, 24
    test eax, eax
    jnz fg_ret
    mov r12d, dword ptr [rsi+IMG_W]
    imul r12d, dword ptr [rsi+IMG_H]
    xor edi, edi
fg_any:
    cmp edi, r12d
    jge fg_fill
    mov rcx, qword ptr [rsi+IMG_PX]
    mov eax, dword ptr [rcx+rdi*4]
    shr eax, 24
    test eax, eax
    jnz fg_ret
    inc edi
    jmp fg_any
fg_fill:
    xor edi, edi
fg_floop:
    cmp edi, r12d
    jge fg_ret
    mov rcx, qword ptr [rsi+IMG_PX]
    or  dword ptr [rcx+rdi*4], 0FF000000h
    inc edi
    jmp fg_floop
fg_ret:
    mov rax, rsi
    XLEAVE 70h
fg_freeimg:
    mov rcx, rsi
    call xu_image_unref
    mov rcx, rbx
    call GdipDisposeImage
fg_fail:
    xor eax, eax
    XLEAVE 70h
fg_dispose_dst:
    mov rcx, qword ptr [rsp+48h]
    call GdipDisposeImage
    mov rcx, rsi
    call xu_image_unref
fg_dispose:
    mov rcx, rbx
    call GdipDisposeImage
    xor eax, eax
    XLEAVE 70h
xu_image_from_gpbitmap ENDP

; XuImage* xu_image_from_file(const wchar_t* path,wchar_t* err,int errCap)
PUBLIC xu_image_from_file
xu_image_from_file PROC
    XENTER 40h
    mov rbx, rcx
    mov r12, rdx
    mov r13d, r8d
    test rcx, rcx
    jz  ff_empty
    cmp word ptr [rcx], 0
    je  ff_empty
    lea rdx, [rsp+40h]
    mov rcx, rbx
    call GdipCreateBitmapFromFile
    test eax, eax
    jnz ff_raw
    mov rcx, qword ptr [rsp+40h]
    test rcx, rcx
    jz  ff_raw
    call xu_image_from_gpbitmap
    test rax, rax
    jz  ff_raw
    XLEAVE 40h
ff_raw:
    mov rcx, rbx
    call xu_image_extract_embedded_preview
    test rax, rax
    jnz ff_done
ff_empty:
    test r12, r12
    jz  ff_null
    test r13d, r13d
    jz  ff_null
    mov rcx, r12
    mov rdx, 1
    mov r8d, r13d
    ; 写一句简单错误
    mov word ptr [r12], '?'
    mov word ptr [r12+2], 0
ff_null:
    xor eax, eax
ff_done:
    XLEAVE 40h
xu_image_from_file ENDP

; XuImage* xu_image_from_hbitmap(HBITMAP)
PUBLIC xu_image_from_hbitmap
xu_image_from_hbitmap PROC
    XENTER 30h
    test rcx, rcx
    jz  fh_fail
    mov r8, rcx                     ; hbm
    xor edx, edx                    ; 调色板
    lea rcx, [rsp+40h]
    ; 调用顺序：GdipCreateBitmapFromHBITMAP(hbm, hpal, &bmp)
    mov rcx, r8
    xor edx, edx
    lea r8, [rsp+40h]
    call GdipCreateBitmapFromHBITMAP
    test eax, eax
    jnz fh_fail
    mov rcx, qword ptr [rsp+40h]
    call xu_image_from_gpbitmap
    XLEAVE 30h
fh_fail:
    xor eax, eax
    XLEAVE 30h
xu_image_from_hbitmap ENDP

; XuImage* xu_image_from_clipboard(void)
PUBLIC xu_image_from_clipboard
xu_image_from_clipboard PROC
    XENTER 30h
    xor ecx, ecx
    call OpenClipboard
    test eax, eax
    jz  fc_fail
    mov ecx, 2                      ; CF_BITMAP
    call IsClipboardFormatAvailable
    test eax, eax
    jz  fc_close
    mov ecx, 2
    call GetClipboardData
    test rax, rax
    jz  fc_close
    mov rcx, rax
    call xu_image_from_hbitmap
    mov rbx, rax
    call CloseClipboard
    mov rax, rbx
    XLEAVE 30h
fc_close:
    call CloseClipboard
fc_fail:
    xor eax, eax
    XLEAVE 30h
xu_image_from_clipboard ENDP

; HBITMAP xu_image_to_hbitmap(const XuImage* img)
PUBLIC xu_image_to_hbitmap
xu_image_to_hbitmap PROC
    XENTER 70h
    test rcx, rcx
    jz  hb_fail
    mov rbx, rcx
    ; BITMAPINFO（40 字节头）放在栈上
    lea rdi, [rsp+40h]
    mov dword ptr [rdi], 40         ; biSize
    mov eax, dword ptr [rbx+IMG_W]
    mov dword ptr [rdi+4], eax      ; 宽
    mov eax, dword ptr [rbx+IMG_H]
    neg eax
    mov dword ptr [rdi+8], eax      ; 负高 = 自上而下
    mov word ptr [rdi+12], 1        ; 平面
    mov word ptr [rdi+14], 32       ; 位深
    mov dword ptr [rdi+16], 0       ; BI_RGB
    mov dword ptr [rdi+20], 0
    xor ecx, ecx                    ; hdc
    lea rdx, [rsp+40h]
    xor r8d, r8d                    ; DIB_RGB_COLORS
    lea r9, [rsp+60h]               ; bits
    mov qword ptr [rsp+20h], 0
    mov dword ptr [rsp+28h], 0
    call CreateDIBSection
    test rax, rax
    jz  hb_fail
    mov r12, rax                    ; HBITMAP
    mov rdi, qword ptr [rsp+60h]
    test rdi, rdi
    jz  hb_del
    mov rcx, rdi
    mov rdx, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, dword ptr [rbx+IMG_H]
    shl rax, 2
    mov r8, rax
    call xu_memcpy
    mov rax, r12
    XLEAVE 70h
hb_del:
    mov rcx, r12
    call DeleteObject
hb_fail:
    xor eax, eax
    XLEAVE 70h
xu_image_to_hbitmap ENDP

; 内部：根据扩展名取编码器 CLSID
xu_image_codec_for PROC
    ; rcx = 扩展名（宽），返回 rax = CLSID 指针
    XENTER 20h
    mov rbx, rcx
    test rbx, rbx
    jz  cf_png
    mov rcx, rbx
    lea rdx, sz_jpg
    call xu_wcsicmp
    test eax, eax
    jz  cf_jpeg
    mov rcx, rbx
    lea rdx, sz_jpeg
    call xu_wcsicmp
    test eax, eax
    jz  cf_jpeg
    mov rcx, rbx
    lea rdx, sz_bmp
    call xu_wcsicmp
    test eax, eax
    jz  cf_bmp
    mov rcx, rbx
    lea rdx, sz_gif
    call xu_wcsicmp
    test eax, eax
    jz  cf_gif
    mov rcx, rbx
    lea rdx, sz_tif
    call xu_wcsicmp
    test eax, eax
    jz  cf_tiff
    mov rcx, rbx
    lea rdx, sz_tiff
    call xu_wcsicmp
    test eax, eax
    jz  cf_tiff
cf_png:
    lea rax, clsid_png
    XLEAVE 20h
cf_jpeg:
    lea rax, clsid_jpeg
    XLEAVE 20h
cf_bmp:
    lea rax, clsid_bmp
    XLEAVE 20h
cf_gif:
    lea rax, clsid_gif
    XLEAVE 20h
cf_tiff:
    lea rax, clsid_tiff
    XLEAVE 20h
xu_image_codec_for ENDP

; int xu_image_save(XuImage* img,const wchar_t* path,const wchar_t* format,int quality)
PUBLIC xu_image_save
xu_image_save PROC
    XENTER 8C0h
    test rcx, rcx
    jz  sv_fail
    test rdx, rdx
    jz  sv_fail
    mov qword ptr [rsp+40h], rcx   ; 图像
    mov qword ptr [rsp+48h], rdx   ; 路径
    mov r12, r8                     ; 格式串
    mov r13d, r9d                   ; 质量
    ; 确保目录存在
    lea rcx, [rsp+50h]
    mov rdx, qword ptr [rsp+48h]
    mov r8d, 1024
    call xu_path_dirname
    cmp word ptr [rsp+50h], 0
    je  sv_nodir
    lea rcx, [rsp+50h]
    call xu_make_dirs
sv_nodir:
    ; 取编码器
    mov rcx, r12
    call xu_image_codec_for
    mov qword ptr [rsp+58h], rax   ; CLSID
    ; 建 GDI+ 位图
    mov rbx, qword ptr [rsp+40h]
    mov ecx, dword ptr [rbx+IMG_W]
    mov edx, dword ptr [rbx+IMG_H]
    mov r8d, ecx
    shl r8d, 2
    mov r9d, 26200Ah
    mov rax, qword ptr [rbx+IMG_PX]
    mov qword ptr [rsp+20h], rax
    lea rax, [rsp+60h]
    mov qword ptr [rsp+28h], rax
    call GdipCreateBitmapFromScan0
    test eax, eax
    jnz sv_fail
    ; 质量参数
    cmp r13d, 1
    jge sv_q1
    mov r13d, 1
sv_q1:
    cmp r13d, 100
    jle sv_q2
    mov r13d, 100
sv_q2:
    mov dword ptr [rsp+70h], r13d  ; 质量值
    xor r14, r14                   ; 参数指针（默认 0）
    mov rax, qword ptr [rsp+58h]
    lea rcx, clsid_jpeg
    cmp rax, rcx
    jne sv_save
    ; 组装 EncoderParameters
    mov dword ptr [rsp+78h], 1     ; Count
    lea rdi, [rsp+80h]             ; Parameter[0]
    lea rsi, guid_quality
    mov ecx, 16
sv_gcopy:
    mov al, byte ptr [rsi]
    mov byte ptr [rdi], al
    inc rsi
    inc rdi
    dec ecx
    jnz sv_gcopy
    mov dword ptr [rdi], 1         ; NumberOfValues
    mov dword ptr [rdi+4], 4       ; EncoderParameterValueTypeLong
    lea rax, [rsp+70h]
    mov qword ptr [rdi+8], rax     ; 指向质量
    lea r14, [rsp+78h]
sv_save:
    mov rcx, qword ptr [rsp+60h]   ; 位图
    mov rdx, qword ptr [rsp+48h]   ; 路径
    mov r8, qword ptr [rsp+58h]    ; CLSID
    mov r9, r14                    ; 参数
    call GdipSaveImageToFile
    mov r15d, eax
    mov rcx, qword ptr [rsp+60h]
    call GdipDisposeImage
    test r15d, r15d
    jnz sv_fail
    lea rcx, sz_ok
    call xu_log_utf8
    mov eax, 1
    XLEAVE 8C0h
sv_fail:
    xor eax, eax
    XLEAVE 8C0h
xu_image_save ENDP

; int xu_image_save_tiff16(const XuImage* img,const wchar_t* path)
PUBLIC xu_image_save_tiff16
xu_image_save_tiff16 PROC
    XENTER 8C0h
    test rcx, rcx
    jz  t6_fail
    test rdx, rdx
    jz  t6_fail
    mov rbx, rcx                    ; 图像
    mov qword ptr [rsp+40h], rdx    ; 路径
    lea rcx, [rsp+50h]
    mov rdx, qword ptr [rsp+40h]
    mov r8d, 1024
    call xu_path_dirname
    cmp word ptr [rsp+50h], 0
    je  t6_hdr
    lea rcx, [rsp+50h]
    call xu_make_dirs
t6_hdr:
    ; 组装 152 字节头
    lea rdi, [rsp+450h]
    mov byte ptr [rdi], 'I'
    mov byte ptr [rdi+1], 'I'
    mov word ptr [rdi+2], 42
    mov dword ptr [rdi+4], 8
    mov word ptr [rdi+8], 11
    mov eax, dword ptr [rbx+IMG_W]
    mov dword ptr [rsp+80h], eax    ; 保存宽
    mov eax, dword ptr [rbx+IMG_H]
    mov dword ptr [rsp+84h], eax    ; 保存高
    ; 数据字节数
    mov eax, dword ptr [rsp+80h]
    imul eax, dword ptr [rsp+84h]
    imul eax, 6
    mov dword ptr [rsp+88h], eax
    ; 条目 0：宽
    mov word ptr [rdi+10], 256
    mov word ptr [rdi+12], 4
    mov dword ptr [rdi+14], 1
    mov eax, dword ptr [rsp+80h]
    mov dword ptr [rdi+18], eax
    ; 条目 1：高
    mov word ptr [rdi+22], 257
    mov word ptr [rdi+24], 4
    mov dword ptr [rdi+26], 1
    mov eax, dword ptr [rsp+84h]
    mov dword ptr [rdi+30], eax
    ; 条目 2：BitsPerSample -> 146
    mov word ptr [rdi+34], 258
    mov word ptr [rdi+36], 3
    mov dword ptr [rdi+38], 3
    mov dword ptr [rdi+42], 146
    ; 条目 3：不压缩
    mov word ptr [rdi+46], 259
    mov word ptr [rdi+48], 3
    mov dword ptr [rdi+50], 1
    mov dword ptr [rdi+54], 1
    ; 条目 4：RGB
    mov word ptr [rdi+58], 262
    mov word ptr [rdi+60], 3
    mov dword ptr [rdi+62], 1
    mov dword ptr [rdi+66], 2
    ; 条目 5：StripOffsets -> 152
    mov word ptr [rdi+70], 273
    mov word ptr [rdi+72], 4
    mov dword ptr [rdi+74], 1
    mov dword ptr [rdi+78], 152
    ; 条目 6：三样本
    mov word ptr [rdi+82], 277
    mov word ptr [rdi+84], 3
    mov dword ptr [rdi+86], 1
    mov dword ptr [rdi+90], 3
    ; 条目 7：RowsPerStrip
    mov word ptr [rdi+94], 278
    mov word ptr [rdi+96], 4
    mov dword ptr [rdi+98], 1
    mov eax, dword ptr [rsp+84h]
    mov dword ptr [rdi+102], eax
    ; 条目 8：数据字节数
    mov word ptr [rdi+106], 279
    mov word ptr [rdi+108], 4
    mov dword ptr [rdi+110], 1
    mov eax, dword ptr [rsp+88h]
    mov dword ptr [rdi+114], eax
    ; 条目 9：平面配置
    mov word ptr [rdi+118], 284
    mov word ptr [rdi+120], 3
    mov dword ptr [rdi+122], 1
    mov dword ptr [rdi+126], 1
    ; 条目 10：方向
    mov word ptr [rdi+130], 274
    mov word ptr [rdi+132], 3
    mov dword ptr [rdi+134], 1
    mov dword ptr [rdi+138], 1
    ; 下一个 IFD
    mov dword ptr [rdi+142], 0
    ; 三个 16
    mov word ptr [rdi+146], 16
    mov word ptr [rdi+148], 16
    mov word ptr [rdi+150], 16
    ; 打开文件
    mov rcx, qword ptr [rsp+40h]
    mov edx, 40000000h
    xor r8d, r8d
    xor r9d, r9d
    mov dword ptr [rsp+20h], 2
    mov dword ptr [rsp+28h], 80h
    mov qword ptr [rsp+30h], 0
    call CreateFileW
    cmp rax, -1
    je  t6_fail
    mov qword ptr [rsp+90h], rax    ; 句柄
    mov rcx, rax
    lea rdx, [rsp+450h]
    mov r8d, 152
    lea r9, [rsp+98h]
    mov qword ptr [rsp+20h], 0
    call WriteFile
    ; 行缓冲
    mov eax, dword ptr [rsp+80h]
    imul eax, 6
    mov ecx, eax
    call xu_malloc
    test rax, rax
    jz  t6_close
    mov qword ptr [rsp+0A0h], rax
    xor r12d, r12d                  ; y
t6_yloop:
    cmp r12d, dword ptr [rsp+84h]
    jge t6_pixels
    xor r13d, r13d                  ; x
    mov r14, qword ptr [rsp+0A0h]   ; 行缓冲
t6_xloop:
    cmp r13d, dword ptr [rsp+80h]
    jge t6_wrow
    mov eax, dword ptr [rsp+80h]
    imul eax, r12d
    add eax, r13d
    mov rdx, qword ptr [rbx+IMG_PX]
    mov eax, dword ptr [rdx+rax*4]
    mov ecx, eax
    shr ecx, 16
    and ecx, 0FFh
    imul ecx, 257
    mov word ptr [r14], cx
    mov ecx, eax
    shr ecx, 8
    and ecx, 0FFh
    imul ecx, 257
    mov word ptr [r14+2], cx
    and eax, 0FFh
    imul eax, 257
    mov word ptr [r14+4], ax
    add r14, 6
    inc r13d
    jmp t6_xloop
t6_wrow:
    mov rcx, qword ptr [rsp+90h]
    mov rdx, qword ptr [rsp+0A0h]
    mov eax, dword ptr [rsp+80h]
    imul eax, 6
    mov r8d, eax
    lea r9, [rsp+98h]
    mov qword ptr [rsp+20h], 0
    call WriteFile
    inc r12d
    jmp t6_yloop
t6_pixels:
    mov rcx, qword ptr [rsp+0A0h]
    call xu_free
t6_close:
    mov rcx, qword ptr [rsp+90h]
    call CloseHandle
    lea rcx, sz_ok
    call xu_log_utf8
    mov eax, 1
    XLEAVE 8C0h
t6_fail:
    xor eax, eax
    XLEAVE 8C0h
xu_image_save_tiff16 ENDP

; int xu_image_save_ico(const XuImage* img,const wchar_t* path)
PUBLIC xu_image_save_ico
xu_image_save_ico PROC
    XENTER 5D0h
    test rcx, rcx
    jz  ic_fail
    test rdx, rdx
    jz  ic_fail
    mov rbx, rcx
    mov qword ptr [rsp+40h], rdx
    mov r14, rbx                    ; 默认用原图
    mov qword ptr [rsp+0A8h], 0     ; 是否新建了缩放图
    ; 超过 256 先按长边缩到 256
    cmp dword ptr [rbx+IMG_W], 256
    jg  ic_shrink
    cmp dword ptr [rbx+IMG_H], 256
    jle ic_noshrink
ic_shrink:
    mov eax, dword ptr [rbx+IMG_W]
    mov ecx, dword ptr [rbx+IMG_H]
    cmp eax, ecx
    jge ic_longok
    mov eax, ecx                    ; 长边
ic_longok:
    mov r12d, eax                   ; 长边
    mov eax, dword ptr [rbx+IMG_W]
    imul eax, 256
    xor edx, edx
    div r12d
    mov r13d, eax                   ; 目标宽
    mov eax, dword ptr [rbx+IMG_H]
    imul eax, 256
    xor edx, edx
    div r12d
    mov r15d, eax                   ; 目标高
    cmp r13d, 1
    jge ic_tw
    mov r13d, 1
ic_tw:
    cmp r15d, 1
    jge ic_th
    mov r15d, 1
ic_th:
    mov rcx, rbx
    mov edx, r13d
    mov r8d, r15d
    call xu_image_resample
    test rax, rax
    jz  ic_noshrink
    mov r14, rax
    mov qword ptr [rsp+0A8h], rax
ic_noshrink:
    ; 目录与文件
    lea rcx, [rsp+50h]
    mov rdx, qword ptr [rsp+40h]
    mov r8d, 1024
    call xu_path_dirname
    cmp word ptr [rsp+50h], 0
    je  ic_hdr
    lea rcx, [rsp+50h]
    call xu_make_dirs
ic_hdr:
    mov eax, dword ptr [r14+IMG_W]
    mov dword ptr [rsp+80h], eax
    mov eax, dword ptr [r14+IMG_H]
    mov dword ptr [rsp+84h], eax
    ; AND 掩码行字节数与大小
    mov eax, dword ptr [rsp+80h]
    add eax, 31
    shr eax, 5
    shl eax, 2
    mov dword ptr [rsp+88h], eax    ; andStride
    imul eax, dword ptr [rsp+84h]
    mov dword ptr [rsp+8Ch], eax    ; andSize
    ; bytesInRes = 40 + w*h*4 + andSize
    mov eax, dword ptr [rsp+80h]
    imul eax, dword ptr [rsp+84h]
    shl eax, 2
    add eax, 40
    add eax, dword ptr [rsp+8Ch]
    mov dword ptr [rsp+90h], eax
    ; 组装 22 字节 ICO 头
    lea rdi, [rsp+450h]
    mov word ptr [rdi], 0
    mov word ptr [rdi+2], 1
    mov word ptr [rdi+4], 1
    mov eax, dword ptr [rsp+80h]
    cmp eax, 256
    jne ic_w8
    xor eax, eax
ic_w8:
    mov byte ptr [rdi+6], al
    mov eax, dword ptr [rsp+84h]
    cmp eax, 256
    jne ic_h8
    xor eax, eax
ic_h8:
    mov byte ptr [rdi+7], al
    mov byte ptr [rdi+8], 0
    mov byte ptr [rdi+9], 0
    mov word ptr [rdi+10], 1        ; planes
    mov word ptr [rdi+12], 32       ; bpp
    mov eax, dword ptr [rsp+90h]
    mov dword ptr [rdi+14], eax
    mov dword ptr [rdi+18], 22
    ; BITMAPINFOHEADER 紧随其后（偏移 22）
    mov dword ptr [rdi+22], 40
    mov eax, dword ptr [rsp+80h]
    mov dword ptr [rdi+26], eax
    mov eax, dword ptr [rsp+84h]
    shl eax, 1                      ; 双倍高度
    mov dword ptr [rdi+30], eax
    mov word ptr [rdi+34], 1
    mov word ptr [rdi+36], 32
    mov dword ptr [rdi+38], 0
    mov eax, dword ptr [rsp+80h]
    imul eax, dword ptr [rsp+84h]
    shl eax, 2
    mov dword ptr [rdi+42], eax
    ; 打开文件
    mov rcx, qword ptr [rsp+40h]
    mov edx, 40000000h
    xor r8d, r8d
    xor r9d, r9d
    mov dword ptr [rsp+20h], 2
    mov dword ptr [rsp+28h], 80h
    mov qword ptr [rsp+30h], 0
    call CreateFileW
    cmp rax, -1
    je  ic_fail
    mov qword ptr [rsp+98h], rax
    ; 写 62 字节头
    mov rcx, rax
    lea rdx, [rsp+450h]
    mov r8d, 62
    lea r9, [rsp+0A0h]
    mov qword ptr [rsp+20h], 0
    call WriteFile
    ; 逐行写 XOR（自下而上）
    mov r12d, dword ptr [rsp+84h]
    dec r12d
ic_yloop:
    cmp r12d, 0
    jl  ic_mask
    mov eax, dword ptr [rsp+80h]
    imul eax, r12d
    mov rdx, qword ptr [r14+IMG_PX]
    lea rdx, [rdx+rax*4]
    mov rcx, qword ptr [rsp+98h]
    mov eax, dword ptr [rsp+80h]
    shl eax, 2
    mov r8d, eax
    lea r9, [rsp+0A0h]
    mov qword ptr [rsp+20h], 0
    call WriteFile
    dec r12d
    jmp ic_yloop
ic_mask:
    ; 写 AND 掩码（清零）
    mov ecx, dword ptr [rsp+8Ch]
    call xu_calloc
    test rax, rax
    jz  ic_close
    mov r15, rax
    mov rcx, qword ptr [rsp+98h]
    mov rdx, r15
    mov r8d, dword ptr [rsp+8Ch]
    lea r9, [rsp+0A0h]
    mov qword ptr [rsp+20h], 0
    call WriteFile
    mov rcx, r15
    call xu_free
ic_close:
    mov rcx, qword ptr [rsp+98h]
    call CloseHandle
    mov rcx, qword ptr [rsp+0A8h]
    test rcx, rcx
    jz  ic_ok
    call xu_image_unref
ic_ok:
    mov eax, 1
    XLEAVE 5D0h
ic_fail:
    mov rcx, qword ptr [rsp+0A8h]
    test rcx, rcx
    jz  ic_fail2
    call xu_image_unref
ic_fail2:
    xor eax, eax
    XLEAVE 5D0h
xu_image_save_ico ENDP

; XuImage* xu_image_extract_embedded_preview(const wchar_t* path)
PUBLIC xu_image_extract_embedded_preview
xu_image_extract_embedded_preview PROC
    XENTER 5D0h
    test rcx, rcx
    jz  ep_fail
    mov qword ptr [rsp+40h], rcx
    lea rdx, [rsp+48h]
    call xu_file_read
    test rax, rax
    jz  ep_fail
    mov rbx, rax                    ; 文件内容
    mov r12, qword ptr [rsp+48h]    ; 大小
    cmp r12, 4
    jl  ep_free
    xor r13, r13                    ; 最佳起点
    xor r14, r14                    ; 最佳长度
    xor r15, r15                    ; 扫描下标
ep_scan:
    lea rax, [r15+1]
    cmp rax, r12
    jge ep_scandone
    mov al, byte ptr [rbx+r15]
    cmp al, 0FFh
    jne ep_next
    mov al, byte ptr [rbx+r15+1]
    cmp al, 0D8h                    ; SOI
    jne ep_next
    mov rcx, r15
    add rcx, 2                      ; EOI 搜索
ep_eoi:
    lea rax, [rcx+1]
    cmp rax, r12
    jge ep_next
    mov al, byte ptr [rbx+rcx]
    cmp al, 0FFh
    jne ep_econt
    mov al, byte ptr [rbx+rcx+1]
    cmp al, 0D9h                    ; EOI
    je  ep_cand
ep_econt:
    inc rcx
    jmp ep_eoi
ep_cand:
    mov rax, rcx
    add rax, 2
    sub rax, r15                    ; 段长
    cmp rax, r14
    jle ep_skip
    mov r13, r15
    mov r14, rax
ep_skip:
    add r15, rax
    jmp ep_scan
ep_next:
    inc r15
    jmp ep_scan
ep_scandone:
    cmp r14, 1024
    jl  ep_free                     ; 太小当缩略图，放弃
    ; 写临时文件
    lea rcx, [rsp+60h]
    mov edx, 260
    call GetTempPathW
    lea rcx, [rsp+60h]
    lea rdx, sz_tmp_tag
    xor r8d, r8d
    lea r9, [rsp+2C0h]
    call GetTempFileNameW
    test eax, eax
    jz  ep_free
    ; 先把内嵌 JPEG 写到临时文件（path, buf, size）
    lea rcx, [rsp+2C0h]
    mov rdx, rbx
    add rdx, r13
    mov r8, r14
    call xu_file_write_all
    lea rcx, [rsp+2C0h]
    call xu_image_from_file
    mov r12, rax
    lea rcx, [rsp+2C0h]
    call DeleteFileW
    mov rcx, rbx
    call xu_free
    mov rax, r12
    XLEAVE 5D0h
ep_free:
    mov rcx, rbx
    call xu_free
ep_fail:
    xor eax, eax
    XLEAVE 5D0h
xu_image_extract_embedded_preview ENDP

END
