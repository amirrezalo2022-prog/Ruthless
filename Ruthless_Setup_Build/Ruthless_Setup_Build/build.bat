@echo off
setlocal
cd /d "%~dp0"

echo ========================================
echo          Ruthless Setup Builder
echo ========================================
echo.

where cl >nul 2>nul
if errorlevel 1 (
  echo ERROR: MSVC compiler not found.
  echo Open "x64 Native Tools Command Prompt for VS 2022"
  echo or install Visual Studio Build Tools with C++ desktop tools.
  pause
  exit /b 1
)

if not exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" (
  echo ERROR: Inno Setup 6 was not found.
  echo Install Inno Setup 6, then run this file again.
  pause
  exit /b 1
)

echo [1/2] Compiling Ruthless...
cl /nologo /O2 /EHsc /MT /std:c++17 /Fe:Ruthless.exe ruthless.cpp /link /SUBSYSTEM:WINDOWS /MACHINE:X64 d3d11.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib shell32.lib advapi32.lib powrprof.lib winmm.lib
if errorlevel 1 (
  echo.
  echo Compilation failed. No installer was created.
  pause
  exit /b 1
)

echo.
echo [2/2] Creating installer...
"%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" installer.iss
if errorlevel 1 (
  echo Installer creation failed.
  pause
  exit /b 1
)

echo.
echo SUCCESS: RuthlessSetup.exe was created in this folder.
pause
