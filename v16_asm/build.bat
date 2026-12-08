@echo off
rem XuVisionStudio_ASM build script: MASM x64 (ml64 + link + rc), no CRT.
rem Author: XuMou.
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 ( echo VCVARS_FAILED & exit /b 1 )
if not exist build mkdir build
if not exist ..\..\dist mkdir ..\..\dist

rem step 1: resources (icon + version info)
rc /nologo /fo build\xu.res resources.rc
if errorlevel 1 ( echo RC_FAILED & exit /b 1 )

rem step 2: assemble all modules (objects go next to sources)
cd src
ml64 /nologo /c /W3 /Zi xu_common.asm xu_image.asm xu_ops.asm xu_ops_color.asm xu_film.asm xu_params.asm xu_engine.asm xu_ui.asm main.asm
if errorlevel 1 ( cd .. & echo ML64_FAILED & exit /b 1 )
cd ..

rem step 3: link single EXE; only system import libraries
link /nologo /SUBSYSTEM:WINDOWS /ENTRY:XuMainEntry /NODEFAULTLIB /OPT:REF /DEBUG /PDB:build\xu.pdb /MAP:build\xu.map ^
  /OUT:build\XuVisionStudio_ASM.exe ^
  build\xu.res src\xu_common.obj src\xu_image.obj src\xu_ops.obj src\xu_ops_color.obj ^
  src\xu_film.obj src\xu_params.obj src\xu_engine.obj src\xu_ui.obj src\main.obj ^
  kernel32.lib user32.lib gdi32.lib gdiplus.lib comdlg32.lib shell32.lib ^
  shlwapi.lib dwmapi.lib ole32.lib comctl32.lib advapi32.lib msimg32.lib uxtheme.lib
if errorlevel 1 ( echo LINK_FAILED & exit /b 1 )

copy /Y build\XuVisionStudio_ASM.exe ..\..\dist\XuVisionStudio_ASM.exe >nul
echo BUILD_OK
endlocal
