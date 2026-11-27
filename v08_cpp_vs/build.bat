@echo off
rem ---------------------------------------------------------------------------
rem build.bat -- XuVision Studio (C++/Win32) one-click build
rem Author: Xu Mou
rem Static runtime /MT, /O2, /DUNICODE: the target machine needs no runtime.
rem ---------------------------------------------------------------------------
setlocal
cd /d "%~dp0"

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [ERROR] Cannot initialize Visual Studio build environment.
    exit /b 1
)

if not exist build mkdir build

echo [1/3] Compiling resources...
rc /nologo /fo build\app.res resources.rc
if errorlevel 1 exit /b 1

echo [2/3] Compiling C++ sources (/MT /O2 /DUNICODE /std:c++17)...
cl /nologo /c /std:c++17 /O2 /MT /EHsc /utf-8 /DUNICODE /D_UNICODE ^
   /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0A00 /DNOMINMAX ^
   /Fo:build\ ^
   src\XuCommon.cpp src\XuJson.cpp src\XuParams.cpp src\XuImage.cpp ^
   src\XuFilm.cpp src\XuFace.cpp src\XuEngine.cpp src\XuIO.cpp ^
   src\XuPresets.cpp src\XuSettings.cpp src\XuTheme.cpp src\XuUi.cpp src\main.cpp
if errorlevel 1 exit /b 1

echo [3/3] Linking single EXE...
link /nologo /SUBSYSTEM:WINDOWS /OUT:build\XuVisionStudio_CPP.exe ^
     build\*.obj build\app.res ^
     gdiplus.lib windowscodecs.lib ole32.lib oleaut32.lib uuid.lib ^
     shell32.lib shlwapi.lib comdlg32.lib comctl32.lib dwmapi.lib ^
     user32.lib gdi32.lib advapi32.lib
if errorlevel 1 exit /b 1

echo.
echo Build finished: build\XuVisionStudio_CPP.exe
for %%F in (build\XuVisionStudio_CPP.exe) do echo Size: %%~zF bytes
endlocal
