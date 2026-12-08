@echo off
rem ============================================================================
rem XuVision Studio - pure C / Win32 build script
rem Author: Xu Mou (XuVision Studio)
rem Static /MT build -> single EXE, no runtime DLLs required.
rem ============================================================================
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist build mkdir build
cl /nologo /std:c11 /utf-8 /MT /O2 /DUNICODE /D_UNICODE /W3 ^
   src\xu_common.c src\xu_image.c src\xu_params.c src\xu_film.c src\xu_ops.c src\xu_ops_color.c ^
   src\xu_engine.c src\xu_ui.c src\xu_ui_paint.c src\xu_ui_dialogs.c src\main.c ^
   /Fe:build\XuVisionStudio_C.exe ^
   /link /SUBSYSTEM:WINDOWS ^
   gdiplus.lib comdlg32.lib shell32.lib dwmapi.lib ole32.lib user32.lib gdi32.lib ^
   comctl32.lib shlwapi.lib msimg32.lib advapi32.lib uxtheme.lib > build.log 2>&1
exit /b %ERRORLEVEL%
