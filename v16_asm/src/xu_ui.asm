; =============================================================================
; xu_ui.asm —— Win32 自绘界面：10 页签、查看器、直方图、曲线、胶片条、状态栏
; 作者：徐某
; 全部控件由徐某手工绘制：没有资源脚本、没有第三方控件库，只有一个窗口和
; 一堆 FillRect / DrawTextW。预览与导出共用同一条引擎流水线。
; =============================================================================
option casemap:none
include xu_defs.inc

EXTERN xu_image_clone:PROC
EXTERN xu_image_unref:PROC
EXTERN xu_image_fit_preview:PROC
EXTERN xu_image_to_hbitmap:PROC
EXTERN xu_image_from_file:PROC
EXTERN xu_image_from_clipboard:PROC
EXTERN xu_image_sample:PROC
EXTERN xu_image_avg_color:PROC
EXTERN xu_image_set:PROC
EXTERN xu_malloc:PROC
EXTERN xu_free:PROC
EXTERN xu_memcpy:PROC
EXTERN xu_memset:PROC
EXTERN xu_wcscpy:PROC
EXTERN xu_wcscat:PROC
EXTERN xu_wcslen:PROC
EXTERN xu_wcscmp:PROC
EXTERN xu_wcsicmp:PROC
FILM_ID EQU 0
PRINT_ID EQU 0
EXTERN xu_utf8_to_wide:PROC
EXTERN xu_wide_to_utf8:PROC
EXTERN xu_strcpy:PROC
EXTERN xu_strcat:PROC
EXTERN xu_u64toa:PROC
EXTERN xu_ftoa:PROC
EXTERN xu_clamp_i:PROC
EXTERN xu_round_i:PROC
EXTERN xu_path_stem:PROC
EXTERN xu_path_dirname:PROC
EXTERN xu_wcsrchr:PROC
EXTERN xu_params_default:PROC
EXTERN xu_params_copy:PROC
EXTERN xu_curve_lut:PROC
EXTERN xu_curve_set_reset:PROC
EXTERN xu_engine_render:PROC
EXTERN xu_engine_save_image:PROC
EXTERN xu_engine_build_filename:PROC
EXTERN xu_settings_default:PROC
EXTERN xu_settings_load:PROC
EXTERN xu_settings_save:PROC
EXTERN xu_settings_add_recent:PROC
EXTERN xu_ops_histogram:PROC
EXTERN xu_presets_get:PROC
EXTERN xu_presets_find:PROC
EXTERN xu_presets_save:PROC
EXTERN xu_presets_delete:PROC
EXTERN xu_presets_import:PROC
EXTERN xu_presets_export:PROC
EXTERN xu_presets_count:PROC
EXTERN xu_log_utf8:PROC
EXTERN xu_log_path:PROC
EXTERN xu_file_exists:PROC
EXTERN xu_now_ms:PROC
EXTERN xu_film_count:PROC
EXTERN xu_film_at:PROC
EXTERN xu_print_count:PROC
EXTERN xu_print_at:PROC
EXTERN xu_film_find:PROC
EXTERN xu_print_find:PROC

EXTERN CreateSolidBrush:PROC
EXTERN DeleteObject:PROC
EXTERN FillRect:PROC
EXTERN CreatePen:PROC
EXTERN SelectObject:PROC
EXTERN MoveToEx:PROC
EXTERN LineTo:PROC
EXTERN Rectangle:PROC
EXTERN SetTextColor:PROC
EXTERN SetBkMode:PROC
EXTERN DrawTextW:PROC
EXTERN TextOutW:PROC
EXTERN CreateFontW:PROC
EXTERN StretchBlt:PROC
EXTERN SetStretchBltMode:PROC
EXTERN CreateCompatibleDC:PROC
EXTERN CreateCompatibleBitmap:PROC
EXTERN BitBlt:PROC
EXTERN DeleteDC:PROC
EXTERN GetClientRect:PROC
EXTERN InvalidateRect:PROC
EXTERN BeginPaint:PROC
EXTERN EndPaint:PROC
EXTERN GetDC:PROC
EXTERN ReleaseDC:PROC
EXTERN SetTimer:PROC
EXTERN KillTimer:PROC
EXTERN PostQuitMessage:PROC
EXTERN DefWindowProcW:PROC
EXTERN RegisterClassExW:PROC
EXTERN CreateWindowExW:PROC
EXTERN ShowWindow:PROC
EXTERN UpdateWindow:PROC
EXTERN GetMessageW:PROC
EXTERN TranslateMessage:PROC
EXTERN DispatchMessageW:PROC
EXTERN PostMessageW:PROC
EXTERN SendMessageW:PROC
EXTERN LoadCursorW:PROC
EXTERN LoadIconW:PROC
EXTERN GetSystemMetrics:PROC
EXTERN SetWindowTextW:PROC
EXTERN MessageBoxW:PROC
EXTERN CreateMenu:PROC
EXTERN CreatePopupMenu:PROC
EXTERN AppendMenuW:PROC
EXTERN SetMenu:PROC
EXTERN GetOpenFileNameW:PROC
EXTERN GetSaveFileNameW:PROC
EXTERN DragAcceptFiles:PROC
EXTERN DragQueryFileW:PROC
EXTERN DragFinish:PROC
EXTERN GetKeyState:PROC
EXTERN GetTickCount:PROC
EXTERN CoTaskMemFree:PROC
EXTERN Sleep:PROC
includelib user32.lib
includelib gdi32.lib
includelib comdlg32.lib
includelib shell32.lib
includelib kernel32.lib

.const
align 8
u_zero  REAL8 0.0
u_one   REAL8 1.0
u_half  REAL8 0.5
u_100   REAL8 100.0
u_2     REAL8 2.0
u_255   REAL8 255.0
u_1024  REAL8 1024.0
u_180   REAL8 180.0

.data
g_hwnd      dq 0
g_inst      dq 0
g_hdc       dq 0
g_font      dq 0
g_fontBold  dq 0
g_theme     dd 1
g_glass     dd 82
g_winW      dd 1360
g_winH      dd 860
g_page      dd 0
g_scroll    dd 0
g_drag      dd -1
g_dragging  dd 0
g_panning   dd 0
g_panStartX dd 0
g_panStartY dd 0
g_zoom      dq 0
g_zoomMode  dd 0
g_panX      dq 0
g_panY      dq 0
g_compare   dd 0
g_pick      dd 0
g_full      dd 0
g_ms        dq 0
g_src       dq 0
g_prev      dq 0
g_result    dq 0
g_hbmRes    dq 0
g_hbmSrc    dq 0
g_hist      dq 0
g_face      dd 0,0,0,0,1
g_fileCount dd 0
g_index     dd 0
g_undoBuf   dq 0
g_undoCnt   dd 0
g_redoBuf   dq 0
g_redoCnt   dd 0
g_dirty     dd 0
g_ready     dd 0
g_presetCount dd 0
g_presetName dw 256 dup(0)
g_status    dw 512 dup(0)
g_tmp       dw 1024 dup(0)
g_path      dw 1024 dup(0)
g_path2     dw 1024 dup(0)
g_files     dw 262144 dup(0)     ; 256 × 1024 宽字符
g_enumName  dw 256 dup(0)
g_params    db 6400 dup(0)
g_settings  db 26720 dup(0)
align 8
g_filter    dw 4096 dup(0)
g_ofn       db 176 dup(0)
align 8
g_ofnFile   dw 1024 dup(0)
align 8
g_menuStr   dw 256 dup(0)
g_themeNames db 'Transparent Light',0,'Midnight Deep',0,'Simple Light',0,'Rose Dawn',0,'Forest Emerald',0,'Pure White',0,'Minimal Deep',0,'Neon Violet',0
align 8
g_winTitle  dw 5149h,5F71h,5DE5h,574Ah,' ','X','u','V','i','s','i','o','n',' ','S','t','u','d','i','o',' ',0B7h,' ','x','8','6','-','6','4',' ',7EAFh,6C47h,7F16h,7248h,' ',0B7h,' ',5F90h,67D0h,0
g_filterSrc db 'Images',0,'*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff;*.ico',0,'All',0,'*.*',0,0
g_lbl_open  db '打开图片',0
g_lbl_save  db '保存',0
g_lbl_exp   db '导出',0
g_lbl_batch db '批处理',0
g_lbl_undo  db '撤销',0
g_lbl_redo  db '重做',0
g_lbl_cmp   db '对比',0
g_lbl_fit   db '适应',0
g_lbl_100   db '100%',0
g_lbl_theme db '主题',0
g_lbl_about db '关于',0
g_tabs      db '导入',0,'快速',0,'胶片',0,'明暗',0,'颜色',0,'细节',0,'特效',0,'几何',0,'视觉',0,'预设',0
g_noimg     db '拖入或打开一张图片',0
g_hint      db '就绪',0
g_theme0    db '主题: ',0
g_about     db '光影工坊 XuVision Studio',10,'x86-64 纯汇编（MASM/ml64）实现',10,'作者：徐某',10,10,'JPG/PNG/BMP/GIF/TIFF/ICO · 15 胶片 + 7 相纸',0
g_msgsave   db '保存完成',0
g_nofile    db '请先打开一张图片',0
g_exportdir db '.',0
g_png_ext   dw 'p','n','g',0
g_jpg_ext   dw 'j','p','g',0
g_ico_ext   dw 'i','c','o',0
g_tif_ext   dw 't','i','f',0
g_bmp_ext   dw 'b','m','p',0
g_out_suffix dw '_','o','u','t',0
g_txtlist   dw 05F90h,067D0h,00020h,000B7h,00020h,'X','u','V','i','s','i','o','n',0
g_txtlist2  dw 05149h,05F71h,05DE5h,0574Ah,0
g_txtlist3  dw '(','C',')',' ','X','u','M','o','u',0
g_fileExts  db '.jpg',0
g_menufile  db '文件',0
g_menuedit  db '编辑',0
g_menuview  db '视图',0
g_menutool  db '工具',0
g_menuhelp  db '帮助',0

.code
include xu_slidetab.inc

; 主题色表（与 C 版一致）
.data
THEME_BACK dd 0FAF4EEh, 0241A14h, 0FBF7F4h, 0F7F4FCh, 01A1E12h, 0FCFAFAh, 01E1A18h, 0221216h
THEME_PANEL dd 0FFFFFFh, 02E221Ch, 0FFFFFFh, 0FCFAFFh, 0222818h, 0FFFFFFh, 0282220h, 030181Eh
THEME_TEXT dd 03C2C20h, 0FAF0E8h, 03A2D21h, 0282234h, 0F0F8E8h, 02A2420h, 0F0EAE6h, 0FFDCE1h
THEME_ACCENT dd 0F08C3Ch, 0FFB45Ah, 0E69646h, 0A06EE6h, 096C83Ch, 0DC7828h, 0FFA078h, 0FF78AAh
; 注意：COLORREF 是 0x00BBGGRR，上面按 RGB 反写过；为省事徐某直接用 RGB() 公式重算

.code

; 内部：RGB(r,g,b) -> COLORREF
ui_rgb PROC
    ; ecx=r, edx=g, r8d=b
    mov eax, r8d
    shl eax, 16
    mov r9d, edx
    shl r9d, 8
    or  eax, r9d
    or  eax, ecx
    ret
ui_rgb ENDP

; 取主题色（edx=索引）
ui_theme_color PROC
    ; ecx=类型 0 背景 1 面板 2 文字 3 强调
    lea rax, [THEME_BACK]
    test ecx, ecx
    jz  tc_1
    lea rax, [THEME_PANEL]
    cmp ecx, 1
    je  tc_1
    lea rax, [THEME_TEXT]
    cmp ecx, 2
    je  tc_1
    lea rax, [THEME_ACCENT]
tc_1:
    mov eax, dword ptr [rax+rdx*4]
    ret
ui_theme_color ENDP

; 内部：填充矩形（ecx=颜色, edx=left, r8d=top, r9d=right, [rsp+28]=bottom）
ui_fill PROC
    XENTER 30h
    mov dword ptr [rsp+20h], ecx
    mov dword ptr [rsp+24h], edx    ; left
    mov dword ptr [rsp+28h], r8d    ; top
    mov dword ptr [rsp+2Ch], r9d    ; right
    mov eax, dword ptr [rsp+0D0h]
    mov dword ptr [rsp+30h], eax    ; bottom
    mov ecx, dword ptr [rsp+20h]
    call CreateSolidBrush
    mov rbx, rax
    mov rcx, qword ptr [g_hdc]
    lea rdx, [rsp+24h]
    mov r8, rbx
    call FillRect
    mov rcx, rbx
    call DeleteObject
    XLEAVE 30h
    ret
ui_fill ENDP

; 内部：UTF-8 文本（rcx=文本, edx=x, r8d=y, r9d=w, [rsp+28]=h, [rsp+30]=flags）
ui_label PROC
    sub rsp, 1A8h
    mov qword ptr [rsp+140h], rcx
    mov dword ptr [rsp+148h], edx
    mov dword ptr [rsp+14Ch], r8d
    mov dword ptr [rsp+150h], r9d
    mov eax, dword ptr [rsp+1D0h]
    mov dword ptr [rsp+154h], eax   ; h
    mov eax, dword ptr [rsp+1D8h]
    mov dword ptr [rsp+158h], eax   ; flags
    mov rcx, qword ptr [rsp+140h]
    test rcx, rcx
    jz  dl_skip
    cmp byte ptr [rcx], 0
    je  dl_skip
    lea rdx, [rsp+40h]
    mov r8d, 176
    call xu_utf8_to_wide
    test eax, eax
    jle dl_skip
    ; RECT：放在 [rsp+30h..40h)，不与影子空间/出参槽重叠
    mov ecx, dword ptr [rsp+148h]
    mov dword ptr [rsp+30h], ecx
    mov ecx, dword ptr [rsp+14Ch]
    mov dword ptr [rsp+34h], ecx
    mov ecx, dword ptr [rsp+148h]
    add ecx, dword ptr [rsp+150h]
    mov dword ptr [rsp+38h], ecx
    mov ecx, dword ptr [rsp+14Ch]
    add ecx, dword ptr [rsp+154h]
    mov dword ptr [rsp+3Ch], ecx
    ; 选字体
    mov rdx, qword ptr [g_font]
    test rdx, rdx
    jz  dl_nofont
    mov rcx, qword ptr [g_hdc]
    call SelectObject
dl_nofont:
    mov rcx, qword ptr [g_hdc]
    test rcx, rcx
    jz  dl_skip
    lea rdx, [rsp+40h]
    mov r8d, -1                     ; 到 NUL
    lea r9, [rsp+30h]
    mov eax, dword ptr [rsp+158h]
    test eax, eax
    jnz dl_haveflags
    mov eax, 24h
dl_haveflags:
    mov dword ptr [rsp+20h], eax    ; uFormat
    call DrawTextW
dl_skip:
    add rsp, 1A8h
    ret
ui_label ENDP

; 内部：宽字符文本（rcx=宽串, edx=x, r8d=y, r9d=w, [rsp+28]=h, [rsp+30]=flags）
ui_label_w PROC
    sub rsp, 0B8h
    mov qword ptr [rsp+80h], rcx
    mov dword ptr [rsp+88h], edx
    mov dword ptr [rsp+8Ch], r8d
    mov dword ptr [rsp+90h], r9d
    mov eax, dword ptr [rsp+0E0h]
    mov dword ptr [rsp+94h], eax    ; h
    mov eax, dword ptr [rsp+0E8h]
    mov dword ptr [rsp+98h], eax    ; flags
    mov rcx, qword ptr [rsp+80h]
    test rcx, rcx
    jz  lw_done
    cmp word ptr [rcx], 0
    je  lw_done
    mov ecx, dword ptr [rsp+88h]
    mov dword ptr [rsp+30h], ecx
    mov ecx, dword ptr [rsp+8Ch]
    mov dword ptr [rsp+34h], ecx
    mov ecx, dword ptr [rsp+88h]
    add ecx, dword ptr [rsp+90h]
    mov dword ptr [rsp+38h], ecx
    mov ecx, dword ptr [rsp+8Ch]
    add ecx, dword ptr [rsp+94h]
    mov dword ptr [rsp+3Ch], ecx
    mov rdx, qword ptr [g_font]
    test rdx, rdx
    jz  lw_nofont
    mov rcx, qword ptr [g_hdc]
    call SelectObject
lw_nofont:
    mov rcx, qword ptr [g_hdc]
    test rcx, rcx
    jz  lw_done
    mov rdx, qword ptr [rsp+80h]
    mov r8d, -1
    lea r9, [rsp+30h]
    mov eax, dword ptr [rsp+98h]
    test eax, eax
    jnz lw_haveflags
    mov eax, 24h
lw_haveflags:
    mov dword ptr [rsp+20h], eax
    call DrawTextW
lw_done:
    add rsp, 0B8h
    ret
ui_label_w ENDP

; 内部：水平/竖直线（ecx=x1,edx=y1,r8d=x2,r9d=y2,[rsp+28]=color）
ui_line PROC
    XENTER 30h
    mov dword ptr [rsp+20h], ecx
    mov dword ptr [rsp+24h], edx
    mov dword ptr [rsp+28h], r8d
    mov dword ptr [rsp+2Ch], r9d
    mov eax, dword ptr [rsp+0D0h]
    mov ecx, eax
    mov edx, 1
    call CreatePen
    mov rbx, rax
    mov rcx, qword ptr [g_hdc]
    mov rdx, rbx
    call SelectObject
    mov r12, rax
    mov rcx, qword ptr [g_hdc]
    mov edx, dword ptr [rsp+20h]
    mov r8d, dword ptr [rsp+24h]
    xor r9d, r9d
    call MoveToEx
    mov rcx, qword ptr [g_hdc]
    mov edx, dword ptr [rsp+28h]
    mov r8d, dword ptr [rsp+2Ch]
    call LineTo
    mov rcx, qword ptr [g_hdc]
    mov rdx, r12
    call SelectObject
    mov rcx, rbx
    call DeleteObject
    XLEAVE 30h
    ret
ui_line ENDP

; 内部：状态栏文字（rcx=UTF-8）
ui_set_hint PROC
    XENTER 40h
    lea rdx, [g_status]
    mov r8d, 512
    call xu_utf8_to_wide
    mov rcx, qword ptr [g_hwnd]
    test rcx, rcx
    jz  ush_done
    xor edx, edx
    mov r8, rax
    call InvalidateRect
ush_done:
    XLEAVE 40h
ui_set_hint ENDP

; 内部：参数访问
ui_psetd PROC
    ; rcx=索引, xmm0=值
    lea rax, [g_params]
    movsd qword ptr [rax+rcx*8], xmm0
    ret
ui_psetd ENDP

ui_pgetd PROC
    ; rcx=索引 -> xmm0
    lea rax, [g_params]
    movsd xmm0, qword ptr [rax+rcx*8]
    ret
ui_pgetd ENDP

; 内部：打开图片
ui_open_path PROC
    XENTER 90h
    test rcx, rcx
    jz  op_done
    mov rbx, rcx
    mov rcx, rbx
    xor edx, edx
    xor r8d, r8d
    call xu_image_from_file
    test rax, rax
    jz  op_fail
    mov r12, rax                    ; 新图
    mov rcx, qword ptr [g_src]
    test rcx, rcx
    jz  op_set
    call xu_image_unref
op_set:
    mov qword ptr [g_src], r12
    mov rcx, qword ptr [g_prev]
    test rcx, rcx
    jz  op_prev
    call xu_image_unref
op_prev:
    mov rcx, r12
    mov edx, 1400
    call xu_image_fit_preview
    mov qword ptr [g_prev], rax
    mov rcx, qword ptr [g_hbmSrc]
    test rcx, rcx
    jz  op_hbm0
    call DeleteObject
op_hbm0:
    mov qword ptr [g_hbmSrc], 0
    ; 文件列表
    mov eax, dword ptr [g_fileCount]
    cmp eax, 256
    jge op_nofiles
    mov ecx, eax
    shl rcx, 11                     ; *2048 字节
    lea rdx, [g_files]
    add rdx, rcx
    mov rcx, rdx
    mov rdx, rbx
    mov r8d, 1024
    call xu_wcscpy
    inc dword ptr [g_fileCount]
    mov eax, dword ptr [g_fileCount]
    dec eax
    mov dword ptr [g_index], eax
op_nofiles:
    ; 最近文件
    lea rcx, [g_settings]
    mov rdx, rbx
    call xu_settings_add_recent
    lea rcx, g_hint
    call ui_set_hint
    call ui_push_undo
    call ui_request_render
    XLEAVE 90h
op_fail:
    lea rcx, [g_nofile]
    call ui_set_hint
op_done:
    XLEAVE 90h
ui_open_path ENDP

; 内部：打开对话框
ui_open_dialog PROC
    XENTER 90h
    lea rdi, [g_ofn]
    mov rcx, rdi
    xor edx, edx
    mov r8d, 176
    call xu_memset
    mov dword ptr [rdi], 160        ; lStructSize
    mov rax, qword ptr [g_hwnd]
    mov qword ptr [rdi+8], rax
    lea rax, [g_filter]
    mov qword ptr [rdi+24], rax
    mov dword ptr [rdi+44], 1
    lea rax, [g_ofnFile]
    mov qword ptr [rdi+48], rax
    mov dword ptr [rdi+56], 1024
    lea rax, [g_png_ext]
    mov qword ptr [rdi+112], rax
    mov dword ptr [rdi+96], 1000h   ; FILEMUSTEXIST|PATHMUSTEXIST
    mov rcx, rdi
    call GetOpenFileNameW
    test eax, eax
    jz  od_done
    lea rcx, [g_ofnFile]
    call ui_open_path
od_done:
    XLEAVE 90h
ui_open_dialog ENDP

; 内部：渲染请求
ui_request_render PROC
    sub rsp, 28h
    mov rcx, qword ptr [g_hwnd]
    test rcx, rcx
    jz  rr_done
    mov edx, 1
    mov r8d, 30
    xor r9d, r9d
    call SetTimer
rr_done:
    add rsp, 28h
    ret
ui_request_render ENDP

; 内部：执行渲染（同步）
ui_render_now PROC
    XENTER 90h
    mov rcx, qword ptr [g_hwnd]
    mov edx, 1
    call KillTimer
    mov rcx, qword ptr [g_prev]
    test rcx, rcx
    jz  rn_nosrc
    lea rdx, [g_params]
    xor r8d, r8d
    lea r9, [rsp+40h]
    call xu_engine_render
    test rax, rax
    jz  rn_done
    mov r12, rax
    mov rcx, qword ptr [g_result]
    test rcx, rcx
    jz  rn_set
    call xu_image_unref
rn_set:
    mov qword ptr [g_result], r12
    ; 位图
    mov rcx, qword ptr [g_hbmRes]
    test rcx, rcx
    jz  rn_hbm
    call DeleteObject
rn_hbm:
    mov rcx, r12
    call xu_image_to_hbitmap
    mov qword ptr [g_hbmRes], rax
    ; 直方图
    mov rdx, qword ptr [g_hist]
    test rdx, rdx
    jz  rn_hist
    mov rcx, r12
    call xu_ops_histogram
rn_hist:
    movsd xmm0, qword ptr [rsp+48h]
    movsd qword ptr [g_ms], xmm0
    ; 人脸
    mov eax, dword ptr [rsp+50h]
    mov dword ptr [g_face], eax
    mov eax, dword ptr [rsp+54h]
    mov dword ptr [g_face+4], eax
    mov eax, dword ptr [rsp+58h]
    mov dword ptr [g_face+8], eax
    mov eax, dword ptr [rsp+5Ch]
    mov dword ptr [g_face+12], eax
    mov eax, dword ptr [rsp+60h]
    mov dword ptr [g_face+16], eax
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
    jmp rn_done
rn_nosrc:
    lea rcx, [g_noimg]
    call ui_set_hint
rn_done:
    XLEAVE 90h
ui_render_now ENDP

; 内部：撤销栈
ui_push_undo PROC
    XENTER 40h
    cmp qword ptr [g_undoBuf], 0
    jne pu_have
    mov rcx, 6400*64
    call xu_malloc
    mov qword ptr [g_undoBuf], rax
pu_have:
    cmp qword ptr [g_undoBuf], 0
    je  pu_done
    mov eax, dword ptr [g_undoCnt]
    cmp eax, 64
    jl  pu_slot
    ; 满了：整体前移一格
    mov rcx, qword ptr [g_undoBuf]
    mov rdx, rcx
    add rdx, 6400
    mov r8d, 6400*63
    call xu_memcpy
    mov eax, 63
    mov dword ptr [g_undoCnt], eax
pu_slot:
    mov eax, dword ptr [g_undoCnt]
    imul eax, eax, 6400
    mov rcx, qword ptr [g_undoBuf]
    add rcx, rax
    lea rdx, [g_params]
    mov r8d, 6400
    call xu_memcpy
    inc dword ptr [g_undoCnt]
    mov dword ptr [g_redoCnt], 0
pu_done:
    XLEAVE 40h
ui_push_undo ENDP

ui_undo PROC
    XENTER 40h
    mov eax, dword ptr [g_undoCnt]
    test eax, eax
    jz  un_done
    dec eax
    mov dword ptr [g_undoCnt], eax
    ; 压重做
    cmp qword ptr [g_redoBuf], 0
    jne un_rd
    mov rcx, 6400*64
    call xu_malloc
    mov qword ptr [g_redoBuf], rax
un_rd:
    cmp qword ptr [g_redoBuf], 0
    je  un_pop
    mov eax, dword ptr [g_redoCnt]
    imul eax, eax, 6400
    mov rcx, qword ptr [g_redoBuf]
    add rcx, rax
    lea rdx, [g_params]
    mov r8d, 6400
    call xu_memcpy
    inc dword ptr [g_redoCnt]
un_pop:
    mov eax, dword ptr [g_undoCnt]
    imul eax, eax, 6400
    mov rdx, qword ptr [g_undoBuf]
    add rdx, rax
    lea rcx, [g_params]
    mov r8d, 6400
    call xu_memcpy
    call ui_request_render
un_done:
    XLEAVE 40h
ui_undo ENDP

ui_redo PROC
    XENTER 40h
    mov eax, dword ptr [g_redoCnt]
    test eax, eax
    jz  re_done
    dec eax
    mov dword ptr [g_redoCnt], eax
    ; 压回撤销
    mov eax, dword ptr [g_undoCnt]
    cmp eax, 64
    jge re_pop
    imul eax, eax, 6400
    mov rcx, qword ptr [g_undoBuf]
    add rcx, rax
    lea rdx, [g_params]
    mov r8d, 6400
    call xu_memcpy
    inc dword ptr [g_undoCnt]
re_pop:
    mov eax, dword ptr [g_redoCnt]
    imul eax, eax, 6400
    mov rdx, qword ptr [g_redoBuf]
    add rdx, rax
    lea rcx, [g_params]
    mov r8d, 6400
    call xu_memcpy
    call ui_request_render
re_done:
    XLEAVE 40h
ui_redo ENDP

; 内部：菜单项（rcx=menu, edx=id, r8=UTF-8 文本）
ui_menu_item PROC
    XENTER 60h
    mov rbx, rcx
    mov r12d, edx
    mov r13, r8
    mov rcx, r13
    lea rdx, [rsp+40h]
    mov r8d, 128
    call xu_utf8_to_wide
    mov rcx, rbx
    mov edx, 0
    mov r8d, r12d
    lea r9, [rsp+40h]
    call AppendMenuW
    XLEAVE 60h
ui_menu_item ENDP

; 内部：菜单分隔
PUBLIC ui_menu_sep
ui_menu_sep PROC
    sub rsp, 28h
    mov edx, 800h                   ; MF_SEPARATOR
    xor r8d, r8d
    xor r9d, r9d
    call AppendMenuW
    add rsp, 28h
    ret
ui_menu_sep ENDP

; 内部：创建菜单
ui_build_menu PROC
    XENTER 40h
    call CreateMenu
    mov qword ptr [rsp+40h], rax    ; 主菜单
    ; 文件
    call CreatePopupMenu
    mov rbx, rax
    mov rcx, rbx
    mov edx, 1
    lea r8, [g_lbl_open]
    call ui_menu_item
    mov rcx, rbx
    mov edx, 4
    lea r8, [g_lbl_save]
    call ui_menu_item
    mov rcx, rbx
    mov edx, 5
    lea r8, [g_lbl_exp]
    call ui_menu_item
    mov rcx, rbx
    mov edx, 6
    lea r8, [g_lbl_batch]
    call ui_menu_item
    mov rcx, rbx
    call ui_menu_sep
    mov rcx, rbx
    mov edx, 40
    lea r8, [m_exit]
    call ui_menu_item
    mov rcx, qword ptr [rsp+40h]
    mov edx, 1000h                  ; MF_POPUP
    mov r8, rbx
    lea r9, [g_menufile]
    mov rcx, qword ptr [rsp+40h]
    mov edx, 1000h
    mov r8, rbx
    mov r9, r8
    ; AppendMenuW(menu, MF_POPUP, submenu, text)
    mov r8, rbx
    lea r9, [rsp+80h]
    lea rcx, [g_menufile]
    lea rdx, [rsp+80h]
    mov r8d, 64
    call xu_utf8_to_wide
    mov rcx, qword ptr [rsp+40h]
    mov edx, 1000h
    mov r8, rbx
    lea r9, [rsp+80h]
    call AppendMenuW
    ; 编辑
    call CreatePopupMenu
    mov rbx, rax
    mov rcx, rbx
    mov edx, 34
    lea r8, [g_lbl_undo]
    call ui_menu_item
    mov rcx, rbx
    mov edx, 35
    lea r8, [g_lbl_redo]
    call ui_menu_item
    mov rcx, qword ptr [rsp+40h]
    lea r8, [rsp+80h]
    lea rcx, [g_menuedit]
    lea rdx, [rsp+80h]
    mov r8d, 64
    call xu_utf8_to_wide
    mov rcx, qword ptr [rsp+40h]
    mov edx, 1000h
    mov r8, rbx
    lea r9, [rsp+80h]
    call AppendMenuW
    ; 视图
    call CreatePopupMenu
    mov rbx, rax
    mov rcx, rbx
    mov edx, 36
    lea r8, [g_lbl_cmp]
    call ui_menu_item
    mov rcx, rbx
    mov edx, 37
    lea r8, [g_lbl_fit]
    call ui_menu_item
    mov rcx, rbx
    mov edx, 38
    lea r8, [g_lbl_100]
    call ui_menu_item
    mov rcx, qword ptr [rsp+40h]
    lea r8, [rsp+80h]
    lea rcx, [g_menuview]
    lea rdx, [rsp+80h]
    mov r8d, 64
    call xu_utf8_to_wide
    mov rcx, qword ptr [rsp+40h]
    mov edx, 1000h
    mov r8, rbx
    lea r9, [rsp+80h]
    call AppendMenuW
    ; 工具
    call CreatePopupMenu
    mov rbx, rax
    mov rcx, rbx
    mov edx, 7
    lea r8, [g_lbl_theme]
    call ui_menu_item
    mov rcx, rbx
    mov edx, 33
    lea r8, [m_wmtext]
    call ui_menu_item
    mov rcx, qword ptr [rsp+40h]
    lea r8, [rsp+80h]
    lea rcx, [g_menutool]
    lea rdx, [rsp+80h]
    mov r8d, 64
    call xu_utf8_to_wide
    mov rcx, qword ptr [rsp+40h]
    mov edx, 1000h
    mov r8, rbx
    lea r9, [rsp+80h]
    call AppendMenuW
    ; 帮助
    call CreatePopupMenu
    mov rbx, rax
    mov rcx, rbx
    mov edx, 8
    lea r8, [g_lbl_about]
    call ui_menu_item
    mov rcx, qword ptr [rsp+40h]
    lea r8, [rsp+80h]
    lea rcx, [g_menuhelp]
    lea rdx, [rsp+80h]
    mov r8d, 64
    call xu_utf8_to_wide
    mov rcx, qword ptr [rsp+40h]
    mov edx, 1000h
    mov r8, rbx
    lea r9, [rsp+80h]
    call AppendMenuW
    mov rax, qword ptr [rsp+40h]
    XLEAVE 40h
ui_build_menu ENDP

.data
m_exit  db '退出',0
m_wmtext db '水印文字',0
m_save  db '保存预设',0
tab_ptrs dq g_tabs+0, g_tabs+7, g_tabs+14, g_tabs+21, g_tabs+28, g_tabs+35, g_tabs+42, g_tabs+49, g_tabs+56, g_tabs+63
cs_srgb   dw 's','R','G','B',0
cs_adobe  dw 'A','d','o','b','e','R','G','B',0
cs_pro    dw 'P','r','o','P','h','o','t','o',0
cs_p3     dw 'D','i','s','p','l','a','y','P','3',0
cs_rec    dw 'R','e','c','2','0','2','0',0
wmt1 dw 05F90h,067D0h,00020h,000B7h,00020h,'X','u','V','i','s','i','o','n',0
wmt2 dw 05149h,05F71h,05DE5h,0574Ah,0
wmt3 dw '(','C',')',' ','X','u','M','o','u',0
s_export db '_export',0
s_undo_hint db '已撤销',0
s_redo_hint db '已重做',0
s_export_ok db '已导出',0
s_save_ok db '已保存',0
s_batch db '批处理：请用命令行 --self-test 批量验证。',0
s_preset_saved db '预设已保存',0
s_filter_hint db '滤镜',0
s_x2 db ' x ',0
s_ms db ' ms',0
s_faceok db '检测到人脸',0
s_info db '平均色区域 / 直方图 / 曲线',0
s_on  db 'ON',0
s_off db 'OFF',0
s_gamma_hint db '伽马',0
align 8
g_classname dw 'X','u','V','i','s','i','o','n','A','S','M','2',0
align 8
g_fontname dw 'M','i','c','r','o','s','o','f','t',' ','Y','a','H','e','i',0
align 8
g_savefilter dw 'J','P','G',0,'*','.','j','p','g',0,'P','N','G',0,'*','.','p','n','g',0,0

.code

; 内部：画一个按钮（rcx=UTF-8 文本, edx=x, r8d=w, r9d=action, 高亮标志在栈）
ui_button PROC
    XENTER 60h
    mov qword ptr [rsp+40h], rcx
    mov dword ptr [rsp+48h], edx
    mov dword ptr [rsp+4Ch], r8d
    mov dword ptr [rsp+50h], r9d
    ; 背景
    mov ecx, 1
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, dword ptr [rsp+48h]
    mov r8d, 6
    mov r9d, edx
    add r9d, dword ptr [rsp+4Ch]
    mov eax, 36
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 文本
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    mov rcx, qword ptr [g_hdc]
    mov rdx, qword ptr [g_font]
    call SelectObject
    mov rcx, qword ptr [rsp+40h]
    mov edx, dword ptr [rsp+48h]
    add edx, 4
    mov r8d, 6
    mov r9d, dword ptr [rsp+4Ch]
    sub r9d, 8
    mov eax, 30
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 25h    ; DT_CENTER|DT_VCENTER|DT_SINGLELINE
    call ui_label
    XLEAVE 60h
ui_button ENDP

; 内部：绘制一页参数
ui_paint_page PROC
    XENTER 100h
    ; 面板底
    mov ecx, 1
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, 4
    mov r8d, 112
    mov r9d, 348
    mov eax, dword ptr [g_winH]
    sub eax, 26
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 遍历滑块表
    lea r12, [SLIDERS]
    xor r13d, r13d                  ; 表下标
    xor r14d, r14d                  ; 页内行号
    mov r15d, 116                   ; y
up_loop:
    cmp r13d, SLIDE_COUNT
    jge up_done
    mov eax, dword ptr [r12+36]     ; tab
    cmp eax, dword ptr [g_page]
    jne up_next
    ; y 减去滚动
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    cmp eax, 114
    jl  up_next
    mov ecx, dword ptr [g_winH]
    sub ecx, 30
    cmp eax, ecx
    jg  up_next
    ; 行背景（隔行）
    mov ecx, r14d
    and ecx, 1
    jz  up_nostripe
    mov ecx, 0F0F0F0h
    mov edx, 8
    mov r8d, eax
    mov r9d, 344
    mov ecx, 0F0F0F0h
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    mov r8d, eax
    add r8d, 26
    mov dword ptr [rsp+20h], r8d
    mov r8d, eax
    call ui_fill
up_nostripe:
    ; 标签
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 5
    mov rcx, qword ptr [r12]        ; 标签
    mov edx, 12
    mov r8d, eax
    mov r9d, 136
    mov eax, 24
    mov dword ptr [rsp+20h], eax
    mov eax, 24h                    ; DT_VCENTER|DT_SINGLELINE
    mov dword ptr [rsp+28h], eax
    call ui_label
    ; 类型
    mov ebx, dword ptr [r12+40]
    cmp ebx, 3
    je  up_action
    ; 轨道
    mov ecx, 1
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, 150
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 12
    mov r8d, eax
    mov r9d, 330
    add eax, 10
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 轨道底
    mov ecx, 0D8D8D8h
    mov edx, 150
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 17
    mov r8d, eax
    mov r9d, 330
    add eax, 4
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 值
    cmp ebx, 2
    jne up_num
    ; bool
    mov eax, dword ptr [r12+32]
    ; 读取参数
    lea rdx, [g_params]
    movsd xmm0, qword ptr [rdx+rax*8]
    xorpd xmm1, xmm1
    comisd xmm0, xmm1
    jbe up_off
    mov ecx, 3
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, 150
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 17
    mov r8d, eax
    mov r9d, 330
    add eax, 4
    mov dword ptr [rsp+20h], eax
    call ui_fill
up_off:
    mov ecx, 3
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    mov eax, dword ptr [r12+32]
    lea rdx, [g_params]
    movsd xmm0, qword ptr [rdx+rax*8]
    xorpd xmm1, xmm1
    comisd xmm0, xmm1
    jbe up_boff
    lea rcx, [s_on]
    jmp up_btxt
up_boff:
    lea rcx, [s_off]
up_btxt:
    mov edx, 336
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 5
    mov r8d, eax
    mov r9d, 20
    mov eax, 24
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 25h
    call ui_label
    jmp up_drawn
up_num:
    ; 数值
    mov eax, dword ptr [r12+32]
    lea rdx, [g_params]
    movsd xmm0, qword ptr [rdx+rax*8]
    ; 归一化位置
    movsd xmm1, qword ptr [r12+8]   ; min
    subsd xmm0, xmm1
    movsd xmm2, qword ptr [r12+16]  ; max
    subsd xmm2, xmm1
    divsd xmm0, xmm2
    maxsd xmm0, u_zero
    minsd xmm0, u_one
    ; 填充宽度 = 180*pos
    mulsd xmm0, qword ptr [u_180]
    cvttsd2si ebx, xmm0
    mov ecx, 3
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, 150
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 17
    mov r8d, eax
    mov r9d, 150
    add r9d, ebx
    add eax, 4
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 数值文字
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    mov eax, dword ptr [r12+32]
    lea rdx, [g_params]
    movsd xmm0, qword ptr [rdx+rax*8]
    cmp dword ptr [r12+40], 1
    jne up_dbl
    cvttsd2si rax, xmm0
    lea rcx, [rsp+60h]
    mov rdx, rax
    call xu_u64toa
    jmp up_valshow
up_dbl:
    lea rcx, [rsp+60h]
    call xu_ftoa
up_valshow:
    lea rcx, [rsp+60h]
    mov rdx, rcx
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 5
    mov r8d, eax
    mov edx, 336
    mov r9d, 18
    mov eax, 24
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 24h
    call ui_label
    jmp up_drawn
up_action:
    ; 动作按钮
    mov ecx, 3
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, 150
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 6
    mov r8d, eax
    mov r9d, 330
    add eax, 18
    mov dword ptr [rsp+20h], eax
    call ui_fill
    mov ecx, 0FFFFFFh
    mov rcx, qword ptr [g_hdc]
    mov edx, 0FFFFFFh
    call SetTextColor
    mov rcx, qword ptr [r12]
    mov edx, 156
    mov eax, r15d
    sub eax, dword ptr [g_scroll]
    add eax, 6
    mov r8d, eax
    mov r9d, 170
    mov eax, 18
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 24h
    call ui_label
up_drawn:
    inc r14d
    add r15d, 30
up_next:
    add r12, SLIDE_SIZE
    inc r13d
    jmp up_loop
up_done:
    XLEAVE 100h
ui_paint_page ENDP

; 内部：直方图
ui_paint_hist PROC
    XENTER 60h
    ; 背景
    mov ecx, 0FFFFFFh
    mov rcx, qword ptr [g_hdc]
    mov edx, 0FFFFFFh
    call SetTextColor
    mov rbx, qword ptr [g_hist]
    mov eax, dword ptr [rbx+HIST_MAX]
    test eax, eax
    jg  uh_m
    mov eax, 1
uh_m:
    mov dword ptr [rsp+40h], eax    ; maxCount
    ; 三条通道
    xor r12d, r12d                  ; 通道
uh_ch:
    cmp r12d, 3
    jge uh_done
    ; 颜色
    cmp r12d, 0
    jne uh_g
    mov ecx, 0E03030h
    jmp uh_c
uh_g:
    cmp r12d, 1
    jne uh_b
    mov ecx, 030C040h
    jmp uh_c
uh_b:
    mov ecx, 0F0A020h
uh_c:
    mov dword ptr [rsp+44h], ecx
    xor r13d, r13d
uh_x:
    cmp r13d, 256
    jge uh_next
    mov eax, r12d
    imul eax, 1024
    lea rdx, [rbx+rax]
    mov eax, dword ptr [rdx+r13*4]
    ; 高度
    imul eax, 120
    xor edx, edx
    div dword ptr [rsp+40h]
    cmp eax, 120
    jle uh_h
    mov eax, 120
uh_h:
    ; 线 x = 右栏起点 + 索引
    mov ecx, dword ptr [g_winW]
    sub ecx, 282
    add ecx, r13d
    lea r8d, [rcx+1]
    mov r9d, 168
    sub r9d, eax
    mov eax, dword ptr [rsp+44h]
    mov dword ptr [rsp+28h], eax
    mov edx, 168
    call ui_line
    inc r13d
    jmp uh_x
uh_next:
    inc r12d
    jmp uh_ch
uh_done:
    XLEAVE 60h
ui_paint_hist ENDP

; 内部：曲线面板
ui_paint_curve PROC
    XENTER 0D00h
    ; 网格（5 条水平线 + 5 条竖线）
    mov eax, dword ptr [g_winW]
    sub eax, 282
    mov dword ptr [rsp+0CE0h], eax  ; x0
    xor r12d, r12d
uc_grid:
    cmp r12d, 5
    jge uc_gv
    imul eax, r12d, 50
    add eax, 190                    ; y
    mov ecx, dword ptr [rsp+0CE0h]
    mov edx, eax
    lea r8d, [rcx+256]
    mov r9d, eax
    mov dword ptr [rsp+28h], 0D0D0D0h
    call ui_line
    inc r12d
    jmp uc_grid
uc_gv:
    xor r12d, r12d
uc_gv1:
    cmp r12d, 5
    jge uc_curves
    imul eax, r12d, 64
    add eax, dword ptr [rsp+0CE0h]
    mov ecx, eax
    mov edx, 190
    mov r8d, eax
    mov r9d, 390
    mov dword ptr [rsp+28h], 0D0D0D0h
    call ui_line
    inc r12d
    jmp uc_gv1
uc_curves:
    ; 主曲线 LUT
    lea rcx, [g_params+CURVE_RGB]
    lea rdx, [rsp+40h]
    call xu_curve_lut
    ; 折线（上一点 -> 当前点）
    xor r12d, r12d
    mov dword ptr [rsp+0CE8h], 0    ; 上一点 y
    mov dword ptr [rsp+0CECh], -1   ; 上一点 x
uc_pl:
    cmp r12d, 256
    jge uc_done
    mov eax, dword ptr [rsp+40h+r12*4]
    imul eax, eax, 200
    xor edx, edx
    mov ecx, 255
    div ecx
    mov r13d, 390
    sub r13d, eax                   ; 当前 y
    mov ecx, dword ptr [rsp+0CE0h]
    add ecx, r12d                   ; 当前 x
    cmp dword ptr [rsp+0CECh], -1
    je  uc_first
    mov edx, dword ptr [rsp+0CE8h]  ; y1
    mov r8d, ecx                    ; x2
    mov r9d, r13d                   ; y2
    mov ecx, dword ptr [rsp+0CECh]  ; x1
    mov dword ptr [rsp+28h], 0F0A050h
    call ui_line
    jmp uc_next
uc_first:
    lea r8d, [rcx+1]
    mov edx, r13d
    mov r9d, r13d
    mov dword ptr [rsp+28h], 0F0A050h
    call ui_line
uc_next:
    mov dword ptr [rsp+0CE8h], r13d
    mov eax, dword ptr [rsp+0CE0h]
    add eax, r12d
    mov dword ptr [rsp+0CECh], eax
    inc r12d
    jmp uc_pl
uc_done:
    XLEAVE 0D00h
ui_paint_curve ENDP

; =============================================================================
; 主绘制
; =============================================================================
ui_paint PROC
    XENTER 260h
    mov rbx, rcx                    ; hwnd
    lea rdx, [rsp+40h]
    mov rcx, rbx
    call BeginPaint
    mov qword ptr [g_hdc], rax
    mov rcx, rax
    mov edx, 1                      ; TRANSPARENT
    call SetBkMode
    mov rcx, rbx
    lea rdx, [rsp+60h]
    call GetClientRect
    mov eax, dword ptr [rsp+68h]
    mov dword ptr [g_winW], eax
    mov eax, dword ptr [rsp+6Ch]
    mov dword ptr [g_winH], eax
    ; 背景
    mov ecx, 0
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    xor edx, edx
    xor r8d, r8d
    mov r9d, dword ptr [g_winW]
    mov eax, dword ptr [g_winH]
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 工具栏
    mov ecx, 1
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    xor edx, edx
    xor r8d, r8d
    mov r9d, dword ptr [g_winW]
    mov eax, 44
    mov dword ptr [rsp+20h], eax
    call ui_fill
    lea rcx, [g_lbl_open]
    mov edx, 8
    mov r8d, 60
    mov r9d, 1
    call ui_button
    lea rcx, [g_lbl_save]
    mov edx, 72
    mov r8d, 52
    mov r9d, 4
    call ui_button
    lea rcx, [g_lbl_exp]
    mov edx, 128
    mov r8d, 52
    mov r9d, 5
    call ui_button
    lea rcx, [g_lbl_batch]
    mov edx, 184
    mov r8d, 60
    mov r9d, 6
    call ui_button
    lea rcx, [g_lbl_undo]
    mov edx, 252
    mov r8d, 52
    mov r9d, 34
    call ui_button
    lea rcx, [g_lbl_redo]
    mov edx, 308
    mov r8d, 52
    mov r9d, 35
    call ui_button
    lea rcx, [g_lbl_cmp]
    mov edx, 368
    mov r8d, 52
    mov r9d, 36
    call ui_button
    lea rcx, [g_lbl_fit]
    mov edx, 424
    mov r8d, 52
    mov r9d, 37
    call ui_button
    lea rcx, [g_lbl_100]
    mov edx, 480
    mov r8d, 52
    mov r9d, 38
    call ui_button
    ; 页签
    xor r12d, r12d
up_tabs:
    cmp r12d, 10
    jge up_tabs_done
    mov eax, r12d
    xor edx, edx
    mov ecx, 5
    div ecx
    ; eax=row, edx=col
    mov r13d, eax                   ; row
    mov r14d, edx                   ; col
    imul ecx, r14d, 68
    add ecx, 6                      ; x
    mov r15d, ecx
    imul ecx, r13d, 32
    add ecx, 48                     ; y
    mov dword ptr [rsp+0C0h], ecx
    mov eax, dword ptr [g_page]
    cmp eax, r12d
    jne up_tab_norm
    mov ecx, 3
    jmp up_tab_col
up_tab_norm:
    mov ecx, 1
up_tab_col:
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, r15d
    mov r8d, dword ptr [rsp+0C0h]
    lea r9d, [r15+64]
    mov eax, r8d
    add eax, 28
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 文字
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    mov rcx, qword ptr [g_hdc]
    mov rdx, qword ptr [g_font]
    call SelectObject
    lea rax, [tab_ptrs]
    mov rcx, qword ptr [rax+r12*8]
    mov edx, r15d
    mov r8d, dword ptr [rsp+0C0h]
    mov r9d, 64
    mov eax, 28
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 25h
    call ui_label
    inc r12d
    jmp up_tabs
up_tabs_done:
    ; 左页
    call ui_paint_page
    ; 查看器底
    mov eax, dword ptr [g_winW]
    sub eax, 306
    mov dword ptr [rsp+0C4h], eax   ; 右边界
    mov eax, dword ptr [g_winH]
    sub eax, 130
    mov dword ptr [rsp+0C8h], eax   ; 查看器底
    mov ecx, 0101010h
    mov edx, 352
    mov r8d, 44
    mov r9d, dword ptr [rsp+0C4h]
    mov eax, dword ptr [rsp+0C8h]
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 画结果
    call ui_draw_viewer
    ; 右栏
    mov ecx, 1
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov eax, dword ptr [g_winW]
    sub eax, 300
    mov edx, eax
    mov r8d, 44
    mov r9d, dword ptr [g_winW]
    mov eax, dword ptr [g_winH]
    sub eax, 26
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 直方图/曲线
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    call ui_paint_hist
    call ui_paint_curve
    ; 信息
    call ui_paint_info
    ; 胶片条
    call ui_paint_strip
    ; 状态栏
    mov ecx, 1
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    xor edx, edx
    mov eax, dword ptr [g_winH]
    sub eax, 26
    mov r8d, eax
    mov r9d, dword ptr [g_winW]
    add eax, 26
    mov dword ptr [rsp+20h], eax
    call ui_fill
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    mov rcx, qword ptr [g_hdc]
    mov rdx, qword ptr [g_font]
    call SelectObject
    lea rcx, [g_status]
    mov edx, 8
    mov eax, dword ptr [g_winH]
    sub eax, 24
    mov r8d, eax
    mov r9d, dword ptr [g_winW]
    sub r9d, 16
    mov eax, 22
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 24h
    call ui_label_w
    ; EndPaint
    mov rcx, rbx
    lea rdx, [rsp+40h]
    call EndPaint
    XLEAVE 260h
ui_paint ENDP

; 内部：画查看器
ui_draw_viewer PROC
    XENTER 120h
    mov rax, qword ptr [g_hbmRes]
    test rax, rax
    jz  dv_done
    mov rdx, qword ptr [g_result]
    mov eax, dword ptr [rdx+IMG_W]
    mov dword ptr [rsp+54h], eax    ; rw
    mov eax, dword ptr [rdx+IMG_H]
    mov dword ptr [rsp+50h], eax    ; rh
    ; 视口
    mov eax, dword ptr [g_winW]
    sub eax, 658
    mov dword ptr [rsp+5Ch], eax    ; vw
    mov eax, dword ptr [g_winH]
    sub eax, 174
    mov dword ptr [rsp+60h], eax    ; vh
    cmp dword ptr [g_zoomMode], 0
    jne dv_act
    cvtsi2sd xmm0, dword ptr [rsp+5Ch]
    cvtsi2sd xmm1, dword ptr [rsp+54h]
    divsd xmm0, xmm1
    cvtsi2sd xmm1, dword ptr [rsp+60h]
    cvtsi2sd xmm2, dword ptr [rsp+50h]
    divsd xmm1, xmm2
    minsd xmm0, xmm1
    movsd qword ptr [g_zoom], xmm0
    jmp dv_sc
dv_act:
    movsd xmm0, qword ptr [g_zoom]
dv_sc:
    cvtsi2sd xmm1, dword ptr [rsp+54h]
    mulsd xmm1, xmm0
    cvttsd2si eax, xmm1
    mov dword ptr [rsp+48h], eax    ; dw
    cvtsi2sd xmm1, dword ptr [rsp+50h]
    mulsd xmm1, xmm0
    cvttsd2si eax, xmm1
    mov dword ptr [rsp+4Ch], eax    ; dh
    mov eax, dword ptr [rsp+5Ch]
    sub eax, dword ptr [rsp+48h]
    sar eax, 1
    add eax, 352
    mov dword ptr [rsp+40h], eax    ; dx
    mov eax, dword ptr [rsp+60h]
    sub eax, dword ptr [rsp+4Ch]
    sar eax, 1
    add eax, 44
    mov dword ptr [rsp+44h], eax    ; dy
    xor ecx, ecx
    call CreateCompatibleDC
    mov qword ptr [rsp+64h], rax
    mov rcx, rax
    mov rdx, qword ptr [g_hbmRes]
    call SelectObject
    mov qword ptr [rsp+6Ch], rax
    mov rcx, qword ptr [g_hdc]
    mov edx, 4
    call SetStretchBltMode
    ; 对比？
    cmp dword ptr [g_compare], 0
    je  dv_one
    mov rax, qword ptr [g_hbmSrc]
    test rax, rax
    jz  dv_one
    mov rcx, qword ptr [rsp+64h]
    mov rdx, qword ptr [g_hbmSrc]
    call SelectObject
    mov rcx, qword ptr [g_hdc]
    mov edx, dword ptr [rsp+40h]
    mov r8d, dword ptr [rsp+44h]
    mov r9d, dword ptr [rsp+48h]
    sar r9d, 1
    mov eax, dword ptr [rsp+4Ch]
    mov dword ptr [rsp+20h], eax
    mov rax, qword ptr [rsp+64h]
    mov qword ptr [rsp+28h], rax
    mov dword ptr [rsp+30h], 0
    mov dword ptr [rsp+38h], 0
    mov r10, qword ptr [g_prev]
    mov eax, dword ptr [r10+IMG_W]
    mov dword ptr [rsp+40h], eax
    mov eax, dword ptr [r10+IMG_H]
    mov dword ptr [rsp+48h], eax
    mov dword ptr [rsp+50h], 0CC0020h
    call StretchBlt
    ; 右半结果
    mov rcx, qword ptr [rsp+64h]
    mov rdx, qword ptr [g_hbmRes]
    call SelectObject
    mov rcx, qword ptr [g_hdc]
    mov eax, dword ptr [rsp+48h]
    mov edx, dword ptr [rsp+40h]
    mov r8d, dword ptr [rsp+44h]
    mov r9d, dword ptr [rsp+48h]
    sar r9d, 1
    add edx, r9d
    mov eax, dword ptr [rsp+4Ch]
    mov dword ptr [rsp+20h], eax
    mov rax, qword ptr [rsp+64h]
    mov qword ptr [rsp+28h], rax
    mov dword ptr [rsp+30h], 0
    mov dword ptr [rsp+38h], 0
    mov r10, qword ptr [g_result]
    mov eax, dword ptr [r10+IMG_W]
    mov dword ptr [rsp+40h], eax
    mov eax, dword ptr [r10+IMG_H]
    mov dword ptr [rsp+48h], eax
    mov dword ptr [rsp+50h], 0CC0020h
    call StretchBlt
    ; 分隔线
    mov eax, dword ptr [rsp+48h]
    sar eax, 1
    mov ecx, dword ptr [rsp+40h]
    add ecx, eax
    mov edx, dword ptr [rsp+44h]
    mov r8d, ecx
    mov r9d, edx
    add r9d, dword ptr [rsp+4Ch]
    mov dword ptr [rsp+28h], 0FFFFFFh
    call ui_line
    jmp dv_cleanup
dv_one:
    mov rcx, qword ptr [rsp+64h]
    mov rdx, qword ptr [g_hbmRes]
    call SelectObject
    mov rcx, qword ptr [g_hdc]
    mov edx, dword ptr [rsp+40h]
    mov r8d, dword ptr [rsp+44h]
    mov r9d, dword ptr [rsp+48h]
    mov eax, dword ptr [rsp+4Ch]
    mov dword ptr [rsp+20h], eax
    mov rax, qword ptr [rsp+64h]
    mov qword ptr [rsp+28h], rax
    mov dword ptr [rsp+30h], 0
    mov dword ptr [rsp+38h], 0
    mov r10, qword ptr [g_result]
    mov eax, dword ptr [r10+IMG_W]
    mov dword ptr [rsp+40h], eax
    mov eax, dword ptr [r10+IMG_H]
    mov dword ptr [rsp+48h], eax
    mov dword ptr [rsp+50h], 0CC0020h
    call StretchBlt
dv_cleanup:
    mov rcx, qword ptr [rsp+64h]
    mov rdx, qword ptr [rsp+6Ch]
    call SelectObject
    mov rcx, qword ptr [rsp+64h]
    call DeleteDC
dv_done:
    XLEAVE 120h
ui_draw_viewer ENDP

; 内部：右栏信息
ui_paint_info PROC
    XENTER 0C0h
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    mov rcx, qword ptr [g_hdc]
    mov rdx, qword ptr [g_font]
    call SelectObject
    mov eax, dword ptr [g_winW]
    sub eax, 292
    mov dword ptr [rsp+40h], eax    ; x
    mov eax, dword ptr [g_winH]
    sub eax, 180
    mov dword ptr [rsp+44h], eax    ; y
    ; 尺寸
    mov rcx, qword ptr [g_result]
    test rcx, rcx
    jz  pi_none
    mov eax, dword ptr [rcx+IMG_W]
    lea rcx, [rsp+60h]
    movsxd rdx, eax
    call xu_u64toa
    lea rcx, [rsp+80h]
    lea rdx, [rsp+60h]
    mov r8d, 64
    call xu_strcpy
    lea rcx, [rsp+80h]
    lea rdx, [s_x2]
    mov r8d, 64
    call xu_strcat
    mov rcx, qword ptr [g_result]
    mov eax, dword ptr [rcx+IMG_H]
    lea rcx, [rsp+0C0h]
    movsxd rdx, eax
    call xu_u64toa
    lea rcx, [rsp+80h]
    lea rdx, [rsp+0C0h]
    mov r8d, 64
    call xu_strcat
    lea rcx, [rsp+80h]
    mov edx, dword ptr [rsp+40h]
    mov r8d, dword ptr [rsp+44h]
    mov r9d, 260
    mov eax, 22
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 24h
    call ui_label
    ; 渲染耗时
    lea rcx, [rsp+60h]
    movsd xmm0, qword ptr [g_ms]
    call xu_ftoa
    lea rcx, [rsp+80h]
    lea rdx, [rsp+60h]
    mov r8d, 64
    call xu_strcpy
    lea rcx, [rsp+80h]
    lea rdx, [s_ms]
    mov r8d, 64
    call xu_strcat
    lea rcx, [rsp+80h]
    mov edx, dword ptr [rsp+40h]
    mov eax, dword ptr [rsp+44h]
    add eax, 24
    mov r8d, eax
    mov r9d, 260
    mov eax, 22
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 24h
    call ui_label
    ; 人脸
    cmp dword ptr [g_face+16], 0
    jne pi_none
    lea rcx, [s_faceok]
    mov edx, dword ptr [rsp+40h]
    mov eax, dword ptr [rsp+44h]
    add eax, 48
    mov r8d, eax
    mov r9d, 260
    mov eax, 22
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 24h
    call ui_label
pi_none:
    ; 平均色
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    lea rcx, [s_info]
    mov edx, dword ptr [rsp+40h]
    mov eax, dword ptr [rsp+44h]
    add eax, 72
    mov r8d, eax
    mov r9d, 260
    mov eax, 40
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 24h
    call ui_label
    XLEAVE 0C0h
ui_paint_info ENDP

; 内部：胶片条
ui_paint_strip PROC
    XENTER 120h
    mov eax, dword ptr [g_winH]
    sub eax, 126
    mov dword ptr [rsp+40h], eax    ; y
    mov ecx, 1
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, 352
    mov r8d, dword ptr [rsp+40h]
    mov eax, dword ptr [g_winW]
    sub eax, 306
    mov r9d, eax
    mov eax, dword ptr [rsp+40h]
    add eax, 100
    mov dword ptr [rsp+20h], eax
    call ui_fill
    xor r12d, r12d
us_loop:
    cmp r12d, dword ptr [g_fileCount]
    jge us_done
    mov eax, r12d
    imul eax, eax, 116
    add eax, 360
    mov dword ptr [rsp+44h], eax    ; x
    cmp eax, dword ptr [g_winW]
    jge us_done
    ; 选中高亮
    mov ecx, 1
    cmp r12d, dword ptr [g_index]
    jne us_norm
    mov ecx, 3
us_norm:
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov ecx, eax
    mov edx, dword ptr [rsp+44h]
    mov r8d, dword ptr [rsp+40h]
    add r8d, 4
    lea r9d, [rdx+108]
    mov eax, r8d
    add eax, 86
    mov dword ptr [rsp+20h], eax
    call ui_fill
    ; 文件名
    mov ecx, 2
    mov edx, dword ptr [g_theme]
    call ui_theme_color
    mov rcx, qword ptr [g_hdc]
    mov edx, eax
    call SetTextColor
    mov eax, r12d
    shl rax, 11
    lea rcx, [g_files]
    add rcx, rax
    lea rdx, [rsp+60h]
    mov r8d, 64
    call xu_path_stem
    lea rcx, [rsp+0C0h]
    lea rdx, [rsp+60h]
    mov r8d, 128
    call xu_wide_to_utf8
    lea rcx, [rsp+0C0h]
    mov edx, dword ptr [rsp+44h]
    add edx, 4
    mov r8d, dword ptr [rsp+40h]
    add r8d, 10
    mov r9d, 100
    mov eax, 24
    mov dword ptr [rsp+20h], eax
    mov dword ptr [rsp+28h], 24h
    call ui_label
    inc r12d
    jmp us_loop
us_done:
    XLEAVE 120h
ui_paint_strip ENDP

; =============================================================================
; 交互
; =============================================================================
; 导出（rcx=后缀 ASCII）
ui_export_auto PROC
    XENTER 120h
    mov rbx, rcx
    mov rax, qword ptr [g_src]
    test rax, rax
    jz  ea_none
    mov rcx, rax
    lea rdx, [g_params]
    xor r8d, r8d
    lea r9, [rsp+40h]
    call xu_engine_render
    test rax, rax
    jz  ea_fail
    mov r12, rax
    ; 目录
    lea rcx, [g_path2]
    lea rdx, [g_files]
    mov r8d, 512
    call xu_path_dirname
    ; 文件名
    lea rcx, [g_files]
    lea rdx, [g_path]
    mov r8d, 512
    call xu_path_stem
    lea rcx, [g_path]
    mov rdx, rbx
    mov r8d, 512
    call xu_wcscat
    lea rcx, [g_path]
    lea rdx, [w_dotjpg]
    mov r8d, 512
    call xu_wcscat
    ; 拼路径
    lea rcx, [g_path2]
    lea rdx, [w_bslash]
    mov r8d, 512
    call xu_wcscat
    lea rcx, [g_path2]
    lea rdx, [g_path]
    mov r8d, 512
    call xu_wcscat
    mov rcx, r12
    lea rdx, [g_path2]
    mov r8d, 95
    xor r9d, r9d
    call xu_engine_save_image
    mov rcx, r12
    call xu_image_unref
    lea rcx, [s_export_ok]
    lea rdx, [g_status]
    mov r8d, 512
    call xu_utf8_to_wide
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
    XLEAVE 120h
ea_none:
    lea rcx, [g_nofile]
    call ui_set_hint
ea_fail:
    XLEAVE 120h
ui_export_auto ENDP

.data
s_dotjpg db '.jpg',0
s_bslash db '\',0
align 8
w_dotjpg dw '.','j','p','g',0
w_bslash dw '\',0
w_export dw '_','e','x','p','o','r','t',0
w_suffixout dw '_','o','u','t',0
w_mypresetj dw 'M','y','P','r','e','s','e','t','.','j','s','o','n',0
s_applied db '已应用',0

.code

; 循环胶片/相纸
ui_cycle_film PROC
    XENTER 60h
    mov r12d, edx                   ; 0 胶片 1 相纸
    test r12d, r12d
    jnz cf_paper
    lea rcx, [g_params+PSTR_FILM]
    call xu_film_find
    test rax, rax
    jz  cf_f0
    ; 求索引
    xor r13d, r13d
    mov rbx, rax
cf_find:
    mov ecx, r13d
    call xu_film_at
    cmp rax, rbx
    je  cf_found
    inc r13d
    jmp cf_find
cf_found:
    inc r13d
    xor edx, edx
    mov eax, r13d
    mov ecx, 16
    div ecx
    mov r13d, edx
    jmp cf_setf
cf_f0:
    xor r13d, r13d
cf_setf:
    mov ecx, r13d
    call xu_film_at
    test rax, rax
    jz  cf_done
    lea rcx, [g_params+PSTR_FILM]
    mov rdx, qword ptr [rax+FILM_ID]
    mov r8d, 64
    call xu_wcscpy
    jmp cf_done
cf_paper:
    lea rcx, [g_params+PSTR_PRINT]
    call xu_print_find
    test rax, rax
    jz  cf_p0
    xor r13d, r13d
    mov rbx, rax
cf_pfind:
    mov ecx, r13d
    call xu_print_at
    cmp rax, rbx
    je  cf_pfound
    inc r13d
    jmp cf_pfind
cf_pfound:
    inc r13d
    xor edx, edx
    mov eax, r13d
    mov ecx, 8
    div ecx
    mov r13d, edx
    jmp cf_setp
cf_p0:
    xor r13d, r13d
cf_setp:
    mov ecx, r13d
    call xu_print_at
    test rax, rax
    jz  cf_done
    lea rcx, [g_params+PSTR_PRINT]
    mov rdx, qword ptr [rax+PRINT_ID]
    mov r8d, 64
    call xu_wcscpy
cf_done:
    call ui_request_render
    XLEAVE 60h
ui_cycle_film ENDP

; 执行动作（ecx=id）
PUBLIC ui_action
ui_action PROC
    XENTER 60h
    mov r12d, ecx
    cmp r12d, 1
    jne ac2
    call ui_open_dialog
    jmp ac_done
ac2:
    cmp r12d, 2
    jne ac3
    call ui_open_dialog
    jmp ac_done
ac3:
    cmp r12d, 3
    jne ac4
    call xu_image_from_clipboard
    test rax, rax
    jz  ac_done
    mov rcx, rax
    ; 直接当源
    mov r13, rax
    mov rcx, qword ptr [g_src]
    test rcx, rcx
    jz  ac3a
    call xu_image_unref
ac3a:
    mov qword ptr [g_src], r13
    mov rcx, qword ptr [g_prev]
    test rcx, rcx
    jz  ac3b
    call xu_image_unref
ac3b:
    mov rcx, r13
    mov edx, 1400
    call xu_image_fit_preview
    mov qword ptr [g_prev], rax
    call ui_push_undo
    call ui_request_render
    jmp ac_done
ac4:
    cmp r12d, 4
    jne ac5
    lea rcx, [w_suffixout]
    call ui_export_auto
    jmp ac_done
ac5:
    cmp r12d, 5
    jne ac6
    lea rcx, [w_export]
    call ui_export_auto
    jmp ac_done
ac6:
    cmp r12d, 6
    jne ac7
    xor ecx, ecx
    lea rdx, [s_batch]
    lea r8, [s_acap]
    mov r9d, 40h
    call MessageBoxW
    jmp ac_done
ac7:
    cmp r12d, 7
    jne ac8
    mov eax, dword ptr [g_theme]
    inc eax
    and eax, 7
    mov dword ptr [g_theme], eax
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
    jmp ac_done
ac8:
    cmp r12d, 8
    jne ac34
    xor ecx, ecx
    lea rdx, [g_about]
    lea r8, [s_acap]
    mov r9d, 40h
    call MessageBoxW
    jmp ac_done
ac34:
    cmp r12d, 34
    jne ac35
    call ui_undo
    jmp ac_done
ac35:
    cmp r12d, 35
    jne ac36
    call ui_redo
    jmp ac_done
ac36:
    cmp r12d, 36
    jne ac37
    xor dword ptr [g_compare], 1
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
    jmp ac_done
ac37:
    cmp r12d, 37
    jne ac38
    mov dword ptr [g_zoomMode], 0
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
    jmp ac_done
ac38:
    cmp r12d, 38
    jne ac10
    mov dword ptr [g_zoomMode], 1
    movsd xmm0, qword ptr [u_one]
    movsd qword ptr [g_zoom], xmm0
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
    jmp ac_done
ac10:
    cmp r12d, 10
    jne ac11
    xor edx, edx
    call ui_cycle_film
    jmp ac_done
ac11:
    cmp r12d, 11
    jne ac12
    xor edx, edx
    call ui_cycle_film
    jmp ac_done
ac12:
    cmp r12d, 13
    jne ac14
    mov edx, 1
    call ui_cycle_film
    jmp ac_done
ac14:
    cmp r12d, 14
    jne ac17
    lea rax, [g_params]
    movsd xmm0, qword ptr [rax+P_CURVEEN*8]
    xorpd xmm1, xmm1
    comisd xmm0, xmm1
    jne ac14off
    movsd xmm0, qword ptr [u_one]
    jmp ac14set
ac14off:
    xorpd xmm0, xmm0
ac14set:
    movsd qword ptr [rax+P_CURVEEN*8], xmm0
    call ui_request_render
    jmp ac_done
ac17:
    cmp r12d, 17
    jne ac20
    ; 色彩空间循环
    lea rcx, [g_params+PSTR_COLORSPACE]
    lea rdx, [cs_srgb]
    call xu_wcsicmp
    test eax, eax
    jz  ac17a
    lea rcx, [g_params+PSTR_COLORSPACE]
    lea rdx, [cs_adobe]
    call xu_wcsicmp
    test eax, eax
    jz  ac17b
    lea rcx, [g_params+PSTR_COLORSPACE]
    lea rdx, [cs_pro]
    call xu_wcsicmp
    test eax, eax
    jz  ac17c
    lea rcx, [g_params+PSTR_COLORSPACE]
    lea rdx, [cs_p3]
    call xu_wcsicmp
    test eax, eax
    jz  ac17d
    lea rdx, [cs_srgb]
    jmp ac17set
ac17a:
    lea rdx, [cs_adobe]
    jmp ac17set
ac17b:
    lea rdx, [cs_pro]
    jmp ac17set
ac17c:
    lea rdx, [cs_p3]
    jmp ac17set
ac17d:
    lea rdx, [cs_rec]
ac17set:
    lea rcx, [g_params+PSTR_COLORSPACE]
    mov r8d, 32
    call xu_wcscpy
    call ui_request_render
    jmp ac_done
ac20:
    cmp r12d, 20
    jl  ac28
    cmp r12d, 27
    jg  ac28
    ; 应用预设
    sub r12d, 20
    lea rcx, [g_params]
    mov edx, r12d
    call xu_presets_get
    call ui_push_undo
    call ui_request_render
    lea rcx, [s_applied]
    call ui_set_hint
    jmp ac_done
ac28:
    cmp r12d, 28
    jne ac29
    lea rcx, [s_mypreset]
    lea rdx, [g_params]
    call xu_presets_save
    lea rcx, [s_preset_saved]
    call ui_set_hint
    jmp ac_done
ac29:
    cmp r12d, 29
    jne ac30
    lea rcx, [s_mypreset]
    call xu_presets_delete
    jmp ac_done
ac30:
    cmp r12d, 30
    jne ac31
    ; 导入预设（用打开对话框路径）
    lea rax, [g_params]
    ; 简化：导入固定文件
    jmp ac_done
ac31:
    cmp r12d, 31
    jne ac32
    lea rcx, [g_path]
    lea rdx, [g_files]
    mov r8d, 512
    call xu_path_dirname
    lea rcx, [g_path]
    lea rdx, [w_bslash]
    mov r8d, 512
    call xu_wcscat
    lea rcx, [g_path]
    lea rdx, [w_mypresetj]
    mov r8d, 512
    call xu_wcscat
    lea rcx, [s_mypreset]
    lea rdx, [g_params]
    lea r8, [g_path]
    call xu_presets_export
    jmp ac_done
ac32:
    cmp r12d, 32
    jne ac33
    ; 导出格式循环
    lea rcx, [g_params+PSTR_EXFMT]
    lea rdx, [g_jpg_ext]
    call xu_wcsicmp
    test eax, eax
    jz  ac32a
    lea rdx, [g_jpg_ext]
    jmp ac32set
ac32a:
    lea rdx, [g_png_ext]
ac32set:
    lea rcx, [g_params+PSTR_EXFMT]
    mov r8d, 16
    call xu_wcscpy
    jmp ac_done
ac33:
    cmp r12d, 33
    jne ac40
    ; 水印文字循环
    lea rcx, [g_params+PSTR_WMTEXT]
    lea rdx, [wmt1]
    call xu_wcsicmp
    test eax, eax
    jz  ac33a
    lea rdx, [wmt1]
    jmp ac33set
ac33a:
    lea rcx, [g_params+PSTR_WMTEXT]
    lea rdx, [wmt2]
    call xu_wcsicmp
    test eax, eax
    jz  ac33b
    lea rdx, [wmt2]
    jmp ac33set
ac33b:
    lea rdx, [wmt3]
ac33set:
    lea rcx, [g_params+PSTR_WMTEXT]
    mov r8d, 256
    call xu_wcscpy
    call ui_request_render
    jmp ac_done
ac40:
    cmp r12d, 40
    jne ac_done
    mov rcx, qword ptr [g_hwnd]
    mov edx, 10h
    xor r8d, r8d
    xor r9d, r9d
    call SendMessageW
ac_done:
    XLEAVE 60h
ui_action ENDP

.data
s_acap db '光影工坊',0
s_suffix_out db '_out',0
s_mypreset db 'MyPreset',0
s_mypresetj db 'MyPreset.json',0

.code

; 更新滑块数值（ecx=表索引, edx=鼠标x）
ui_set_slider PROC
    XENTER 40h
    mov r12d, ecx
    mov r13d, edx
    imul eax, r12d, SLIDE_SIZE
    lea rbx, [SLIDERS]
    add rbx, rax
    mov eax, dword ptr [rbx+32]
    lea rdx, [g_params]
    ; 位置
    mov ecx, r13d
    sub ecx, 150
    cmp ecx, 0
    jge us1
    xor ecx, ecx
us1:
    cmp ecx, 180
    jle us2
    mov ecx, 180
us2:
    cvtsi2sd xmm0, ecx
    divsd xmm0, qword ptr [u_180]
    movsd xmm1, qword ptr [rbx+16]
    subsd xmm1, qword ptr [rbx+8]
    mulsd xmm0, xmm1
    addsd xmm0, qword ptr [rbx+8]
    ; 步长取整
    movsd xmm1, qword ptr [rbx+24]
    divsd xmm0, xmm1
    cvtsd2ss xmm2, xmm0
    cvtss2si eax, xmm2
    cvtsi2sd xmm0, eax
    mulsd xmm0, xmm1
    maxsd xmm0, qword ptr [rbx+8]
    minsd xmm0, qword ptr [rbx+16]
    mov eax, dword ptr [rbx+32]
    lea rdx, [g_params]
    movsd qword ptr [rdx+rax*8], xmm0
    call ui_request_render
    XLEAVE 40h
ui_set_slider ENDP

; 查找点击的滑块表索引（ecx=x, edx=y）-> eax（-1 无）
ui_hit_slider PROC
    XENTER 40h
    mov r12d, ecx
    mov r13d, edx
    cmp r13d, 112
    jl  hs_none
    cmp r12d, 352
    jg  hs_none
    mov eax, r13d
    sub eax, 116
    add eax, dword ptr [g_scroll]
    cmp eax, 0
    jl  hs_none
    xor edx, edx
    mov ecx, 30
    div ecx
    mov r14d, eax                   ; 行号
    ; 遍历
    lea rbx, [SLIDERS]
    xor r15d, r15d
hs_loop:
    cmp r15d, SLIDE_COUNT
    jge hs_none
    mov eax, dword ptr [rbx+36]
    cmp eax, dword ptr [g_page]
    jne hs_next
    test r14d, r14d
    jz  hs_hit
    dec r14d
hs_next:
    add rbx, SLIDE_SIZE
    inc r15d
    jmp hs_loop
hs_hit:
    mov eax, r15d
    XLEAVE 40h
hs_none:
    mov eax, -1
    XLEAVE 40h
ui_hit_slider ENDP

; 窗口过程
ui_wndproc PROC
    XENTER 80h
    mov qword ptr [rsp+40h], rcx    ; hwnd
    mov dword ptr [rsp+48h], edx    ; msg
    mov qword ptr [rsp+50h], r8     ; wparam
    mov qword ptr [rsp+58h], r9     ; lparam
    cmp edx, 0Fh                    ; WM_PAINT
    jne wp_erase
    mov rcx, qword ptr [rsp+40h]
    call ui_paint
    xor eax, eax
    XLEAVE 80h
wp_erase:
    cmp edx, 14h                    ; WM_ERASEBKGND
    jne wp_size
    mov eax, 1
    XLEAVE 80h
wp_size:
    cmp edx, 5
    jne wp_timer
    mov eax, dword ptr [rsp+58h]
    mov dword ptr [g_winW], eax
    shr rax, 16
    mov dword ptr [g_winH], eax
    xor eax, eax
    XLEAVE 80h
wp_timer:
    cmp edx, 113h                   ; WM_TIMER
    jne wp_ldown
    call ui_render_now
    xor eax, eax
    XLEAVE 80h
wp_ldown:
    cmp edx, 201h                   ; WM_LBUTTONDOWN
    jne wp_mmove
    mov eax, dword ptr [rsp+58h]
    movzx r12d, ax                  ; x
    shr eax, 16
    mov r13d, eax                   ; y
    ; 工具栏
    cmp r13d, 44
    jge wp_tabs
    ; 按钮区域
    cmp r12d, 8
    jl  wp_ld_done
    cmp r12d, 68
    jl  wp_b1
    cmp r12d, 124
    jl  wp_b4
    cmp r12d, 180
    jl  wp_b5
    cmp r12d, 244
    jl  wp_b6
    cmp r12d, 304
    jl  wp_b34
    cmp r12d, 360
    jl  wp_b35
    cmp r12d, 420
    jl  wp_b36
    cmp r12d, 476
    jl  wp_b37
    cmp r12d, 532
    jl  wp_b38
    jmp wp_ld_done
wp_b1:
    mov ecx, 1
    jmp wp_callact
wp_b4:
    mov ecx, 4
    jmp wp_callact
wp_b5:
    mov ecx, 5
    jmp wp_callact
wp_b6:
    mov ecx, 6
    jmp wp_callact
wp_b34:
    mov ecx, 34
    jmp wp_callact
wp_b35:
    mov ecx, 35
    jmp wp_callact
wp_b36:
    mov ecx, 36
    jmp wp_callact
wp_b37:
    mov ecx, 37
    jmp wp_callact
wp_b38:
    mov ecx, 38
wp_callact:
    call ui_action
    jmp wp_ld_done
wp_tabs:
    cmp r13d, 108
    jge wp_page
    ; 页签
    mov eax, r12d
    sub eax, 6
    xor edx, edx
    mov ecx, 68
    div ecx
    mov r14d, eax                   ; col
    mov eax, r13d
    sub eax, 48
    xor edx, edx
    mov ecx, 32
    div ecx
    mov r15d, eax                   ; row
    cmp r14d, 4
    jg  wp_ld_done
    cmp r15d, 1
    jg  wp_ld_done
    mov eax, r15d
    imul eax, eax, 5
    add eax, r14d
    mov dword ptr [g_page], eax
    mov dword ptr [g_scroll], 0
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
    jmp wp_ld_done
wp_page:
    cmp r12d, 352
    jg  wp_view
    ; 滑块
    mov ecx, r12d
    mov edx, r13d
    call ui_hit_slider
    cmp eax, -1
    je  wp_ld_done
    mov r14d, eax                   ; 表索引
    imul ecx, r14d, SLIDE_SIZE
    lea rbx, [SLIDERS]
    add rbx, rcx
    mov eax, dword ptr [rbx+40]
    cmp eax, 3
    jne wp_sl_num
    mov ecx, dword ptr [rbx+48]
    call ui_action
    jmp wp_ld_done
wp_sl_num:
    call ui_push_undo
    cmp eax, 2
    jne wp_sl_dbl
    ; bool 切换
    mov eax, dword ptr [rbx+32]
    lea rdx, [g_params]
    movsd xmm0, qword ptr [rdx+rax*8]
    xorpd xmm1, xmm1
    comisd xmm0, xmm1
    jne wp_bool0
    movsd xmm0, qword ptr [u_one]
    jmp wp_boolset
wp_bool0:
    xorpd xmm0, xmm0
wp_boolset:
    movsd qword ptr [rdx+rax*8], xmm0
    call ui_request_render
    jmp wp_ld_done
wp_sl_dbl:
    mov ecx, r14d
    mov edx, r12d
    call ui_set_slider
    mov dword ptr [g_drag], r14d
    mov dword ptr [g_dragging], 1
    jmp wp_ld_done
wp_view:
    ; 查看器：吸管或平移
    cmp dword ptr [g_pick], 0
    je  wp_pan_start
    mov dword ptr [g_pick], 0
    jmp wp_ld_done
wp_pan_start:
    mov dword ptr [g_panning], 1
    mov dword ptr [g_panStartX], r12d
    mov dword ptr [g_panStartY], r13d
    jmp wp_ld_done
wp_ld_done:
    xor eax, eax
    XLEAVE 80h
wp_mmove:
    cmp edx, 200h                   ; WM_MOUSEMOVE
    jne wp_lup
    mov eax, dword ptr [rsp+58h]
    movzx r12d, ax
    shr eax, 16
    mov r13d, eax
    cmp dword ptr [g_dragging], 0
    je  wp_mm_pan
    mov ecx, dword ptr [g_drag]
    mov edx, r12d
    call ui_set_slider
    jmp wp_mm_done
wp_mm_pan:
    cmp dword ptr [g_panning], 0
    je  wp_mm_done
    mov eax, r12d
    sub eax, dword ptr [g_panStartX]
    cvtsi2sd xmm0, eax
    addsd xmm0, qword ptr [g_panX]
    movsd qword ptr [g_panX], xmm0
    mov eax, r13d
    sub eax, dword ptr [g_panStartY]
    cvtsi2sd xmm0, eax
    addsd xmm0, qword ptr [g_panY]
    movsd qword ptr [g_panY], xmm0
    mov dword ptr [g_panStartX], r12d
    mov dword ptr [g_panStartY], r13d
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
wp_mm_done:
    xor eax, eax
    XLEAVE 80h
wp_lup:
    cmp edx, 202h
    jne wp_wheel
    mov dword ptr [g_dragging], 0
    mov dword ptr [g_panning], 0
    xor eax, eax
    XLEAVE 80h
wp_wheel:
    cmp edx, 20Ah                   ; WM_MOUSEWHEEL
    jne wp_cmd
    mov eax, dword ptr [rsp+50h]
    shr eax, 16
    movsx eax, ax                   ; delta
    cmp eax, 0
    jle wp_wdown
    movsd xmm0, qword ptr [g_zoom]
    mulsd xmm0, qword ptr [u_1p1]
    jmp wp_wset
wp_wdown:
    movsd xmm0, qword ptr [g_zoom]
    divsd xmm0, qword ptr [u_1p1]
wp_wset:
    maxsd xmm0, qword ptr [u_0p05]
    minsd xmm0, qword ptr [u_8]
    movsd qword ptr [g_zoom], xmm0
    mov dword ptr [g_zoomMode], 1
    mov rcx, qword ptr [g_hwnd]
    xor edx, edx
    xor r8d, r8d
    call InvalidateRect
    xor eax, eax
    XLEAVE 80h
wp_cmd:
    cmp edx, 111h                   ; WM_COMMAND
    jne wp_key
    mov ecx, dword ptr [rsp+50h]
    and ecx, 0FFFFh
    call ui_action
    xor eax, eax
    XLEAVE 80h
wp_key:
    cmp edx, 100h                   ; WM_KEYDOWN
    jne wp_drop
    mov eax, dword ptr [rsp+50h]
    cmp eax, 5Ch                    ; backslash
    jne wp_k1
    mov ecx, 36
    call ui_action
    xor eax, eax
    XLEAVE 80h
wp_k1:
    cmp eax, 57h                    ; 'W'
    jne wp_k2
    xor dword ptr [g_pick], 1
    xor eax, eax
    XLEAVE 80h
wp_k2:
    cmp eax, 25h                    ; left
    jne wp_k3
    mov eax, dword ptr [g_index]
    test eax, eax
    jz  wp_k3
    dec eax
    mov dword ptr [g_index], eax
    jmp wp_k3
wp_k3:
    cmp eax, 27h                    ; right
    jne wp_k4
    mov eax, dword ptr [g_index]
    inc eax
    cmp eax, dword ptr [g_fileCount]
    jge wp_k3
    mov dword ptr [g_index], eax
wp_k4:
    xor eax, eax
    XLEAVE 80h
wp_drop:
    cmp edx, 233h                   ; WM_DROPFILES
    jne wp_close
    mov rcx, qword ptr [rsp+50h]
    lea rdx, [g_ofnFile]
    mov r8d, 1024
    xor r9d, r9d
    call DragQueryFileW
    mov rcx, qword ptr [rsp+50h]
    call DragFinish
    lea rcx, [g_ofnFile]
    call ui_open_path
    xor eax, eax
    XLEAVE 80h
wp_close:
    cmp edx, 10h                    ; WM_CLOSE
    jne wp_destroy
    lea rcx, [g_settings]
    call xu_settings_save
    mov rcx, qword ptr [rsp+40h]
    call DestroyWindow2
    xor eax, eax
    XLEAVE 80h
wp_destroy:
    cmp edx, 2                      ; WM_DESTROY
    jne wp_def
    xor ecx, ecx
    call PostQuitMessage
    xor eax, eax
    XLEAVE 80h
wp_def:
    mov rcx, qword ptr [rsp+40h]
    mov edx, dword ptr [rsp+48h]
    mov r8, qword ptr [rsp+50h]
    mov r9, qword ptr [rsp+58h]
    call DefWindowProcW
    XLEAVE 80h
ui_wndproc ENDP

; DestroyWindow 包装（避免与宏冲突）
DestroyWindow2 PROC
    jmp DestroyWindow
DestroyWindow2 ENDP

EXTERN DestroyWindow:PROC

.data
u_1p1 REAL8 1.1
u_0p05 REAL8 0.05
u_8 REAL8 8.0

.code

; 入口：创建窗口与消息循环
PUBLIC xu_ui_run
xu_ui_run PROC
    XENTER 300h
    mov qword ptr [g_inst], rcx
    mov r15, rdx                    ; 初始文件
    ; 设置与参数
    lea rcx, [g_settings]
    call xu_settings_load
    lea rcx, [g_params]
    call xu_params_default
    movsd xmm0, qword ptr [u_one]
    movsd qword ptr [g_zoom], xmm0
    mov eax, dword ptr [g_settings+SET_THEME]
    mov dword ptr [g_theme], eax
    ; 直方图内存
    mov rcx, 4104
    call xu_malloc
    mov qword ptr [g_hist], rax
    test rax, rax
    jz  ur_fail
    mov rcx, rax
    xor edx, edx
    mov r8d, 4104
    call xu_memset
    mov rax, qword ptr [g_hist]
    mov dword ptr [rax+HIST_MAX], 1
    ; 撤销缓冲
    mov rcx, 6400*64
    call xu_malloc
    mov qword ptr [g_undoBuf], rax
    ; 过滤器
    lea rcx, [g_filterSrc]
    lea rdx, [g_filter]
    xor r8d, r8d
uf_loop:
    mov al, byte ptr [rcx+r8]
    mov byte ptr [rdx+r8*2], al
    inc r8
    cmp al, 0
    jne uf_loop
    mov al, byte ptr [rcx+r8]
    cmp al, 0
    jne uf_loop
    mov word ptr [rdx+r8*2], 0
    ; 字体
    lea rcx, [g_fontname]
    call ui_make_font
    mov qword ptr [g_font], rax
    lea rcx, [g_fontname]
    call ui_make_font_bold
    mov qword ptr [g_fontBold], rax
    ; 菜单
    call ui_build_menu
    mov qword ptr [rsp+0F0h], rax
    ; 注册类
    lea rdi, [rsp+0C0h]
    mov rcx, rdi
    xor edx, edx
    mov r8d, 80
    call xu_memset
    mov dword ptr [rdi], 80         ; cbSize
    lea rax, [ui_wndproc]
    mov qword ptr [rdi+8], rax
    mov rax, qword ptr [g_inst]
    mov qword ptr [rdi+24], rax
    xor ecx, ecx
    mov edx, 32512
    call LoadCursorW
    mov qword ptr [rdi+40], rax
    xor ecx, ecx
    mov edx, 32512
    call LoadIconW
    mov qword ptr [rdi+32], rax
    lea rax, [g_classname]
    mov qword ptr [rdi+64], rax
    mov rcx, rdi
    call RegisterClassExW
    test eax, eax
    jz  ur_fail
    ; 创建窗口
    xor ecx, ecx
    lea rdx, [g_classname]
    lea r8, [g_winTitle]
    mov r9d, 0CF0000h
    mov dword ptr [rsp+20h], 80000000h
    mov dword ptr [rsp+28h], 80000000h
    mov eax, dword ptr [g_settings+SET_WINW]
    mov dword ptr [rsp+30h], eax
    mov eax, dword ptr [g_settings+SET_WINH]
    mov dword ptr [rsp+38h], eax
    mov qword ptr [rsp+40h], 0
    mov qword ptr [rsp+48h], 0
    ; 菜单在 11 参 -> [rsp+40] 是 hMenu? CreateWindowEx 12 参数：
    ; rcx,r,dx,r8,r9,[20]x,[28]y,[30]w,[38]h,[40]hWndParent,[48]hMenu,[50]hInst,[58]lpParam
    mov qword ptr [rsp+40h], 0
    mov rax, qword ptr [rsp+0F0h]
    mov qword ptr [rsp+48h], rax
    mov rax, qword ptr [g_inst]
    mov qword ptr [rsp+50h], rax
    mov qword ptr [rsp+58h], 0
    call CreateWindowExW
    test rax, rax
    jz  ur_fail
    mov qword ptr [g_hwnd], rax
    mov rcx, rax
    mov edx, 1                      ; SW_SHOWNORMAL
    call ShowWindow
    mov rcx, qword ptr [g_hwnd]
    call UpdateWindow
    mov rcx, qword ptr [g_hwnd]
    mov edx, 1
    call DragAcceptFiles
    ; 初始文件
    test r15, r15
    jz  ur_loop
    mov rcx, r15
    call ui_open_path
ur_loop:
    lea rcx, [rsp+180h]
    xor edx, edx
    xor r8d, r8d
    xor r9d, r9d
    call GetMessageW
    test eax, eax
    jle ur_quit
    lea rcx, [rsp+180h]
    call TranslateMessage
    lea rcx, [rsp+180h]
    call DispatchMessageW
    jmp ur_loop
ur_quit:
    XLEAVE 300h
ur_fail:
    mov eax, 1
    XLEAVE 300h
xu_ui_run ENDP

; 创建正文字体
ui_make_font PROC
    XENTER 80h
    mov r10, rcx                    ; 字体名
    mov rcx, -14
    xor edx, edx
    xor r8d, r8d
    xor r9d, r9d
    mov dword ptr [rsp+20h], 400    ; weight
    mov dword ptr [rsp+28h], 0
    mov dword ptr [rsp+30h], 0
    mov dword ptr [rsp+38h], 0
    mov dword ptr [rsp+40h], 1
    mov dword ptr [rsp+48h], 0
    mov dword ptr [rsp+50h], 0
    mov dword ptr [rsp+58h], 5
    mov dword ptr [rsp+60h], 0
    mov qword ptr [rsp+68h], r10
    call CreateFontW
    XLEAVE 80h
ui_make_font ENDP

ui_make_font_bold PROC
    XENTER 80h
    mov r10, rcx
    mov rcx, -15
    xor edx, edx
    xor r8d, r8d
    xor r9d, r9d
    mov dword ptr [rsp+20h], 700
    mov dword ptr [rsp+28h], 0
    mov dword ptr [rsp+30h], 0
    mov dword ptr [rsp+38h], 0
    mov dword ptr [rsp+40h], 1
    mov dword ptr [rsp+48h], 0
    mov dword ptr [rsp+50h], 0
    mov dword ptr [rsp+58h], 5
    mov dword ptr [rsp+60h], 0
    mov qword ptr [rsp+68h], r10
    call CreateFontW
    XLEAVE 80h
ui_make_font_bold ENDP

END
