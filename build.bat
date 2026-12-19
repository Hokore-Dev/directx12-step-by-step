@echo off
REM ============================================================================
REM  DirectX 12 typing course - build one step
REM
REM  NOTE: This file is intentionally ASCII-only.
REM        cmd.exe reads .bat files in the system codepage (CP949 on Korean
REM        Windows), so Korean text inside a UTF-8 .bat breaks the parser.
REM        Korean documentation lives in README.md instead.
REM
REM  Usage:
REM     build.bat 01              build step 01 and run it
REM     build.bat 01 --build      build only, do not run
REM
REM  The programs run until you press ESC.
REM
REM  Each step folder is a complete, self-contained program.
REM  The build output goes to  <step folder>\build\  so steps never collide.
REM ============================================================================
setlocal

if "%~1"=="" (
    echo Usage: build.bat ^<step number^>   e.g.  build.bat 01
    echo.
    dir /b /ad "%~dp0" 2>nul
    exit /b 1
)

REM ---- locate the step folder: the one whose name starts with the number ----
set "STEP="
for /d %%D in ("%~dp0%~1_*") do set "STEP=%%~fD"
if not defined STEP (
    echo [ERROR] no step folder starting with "%~1"
    exit /b 1
)

REM ---- make sure cl.exe is available ----
where cl.exe >nul 2>&1
if not errorlevel 1 goto have_cl

set "VS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" set "VS=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" set "VS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" set "VS=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" set "VS=C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VS%" (
    echo [ERROR] Visual Studio 2026 or 2022 with "Desktop development with C++" not found.
    exit /b 1
)
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%VS%" >nul

:have_cl
REM  The working directory must be the step folder: shaders are loaded with a
REM  relative path, so "shaders/x.hlsl" has to resolve from here.
cd /d "%STEP%"
if not exist build mkdir build

REM  /std:c++17  the standard this course uses
REM  /EHsc       C++ exceptions - Check() throws
REM  /Zi         debug info (.pdb) for the debugger and PIX
REM  /utf-8      the sources are UTF-8 (Korean comments); without it: C4819
REM  /DUNICODE   we call the ...W Win32 APIs
cl /nologo /std:c++17 /EHsc /W4 /Zi /utf-8 /DUNICODE /D_UNICODE ^
   /Fobuild\ /Fdbuild\step.pdb ^
   *.cpp ^
   /Fe:build\step.exe ^
   /link d3d12.lib dxgi.lib d3dcompiler.lib dxguid.lib user32.lib
if errorlevel 1 goto fail

echo.
echo [build ok] %STEP%\build\step.exe

if "%~2"=="--build" exit /b 0

echo.
echo ---------- run ----------
REM UTF-8 console so the Korean output renders correctly.
REM The program also calls SetConsoleOutputCP(CP_UTF8) itself, so running the
REM exe directly (Explorer, F5) works too - this is belt and braces.
chcp 65001 >nul
build\step.exe %2 %3 %4
exit /b %ERRORLEVEL%

:fail
echo.
echo [build FAILED]
exit /b 1
