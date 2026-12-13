@echo off
REM ============================================================
REM SteamTools - Windows build (x86 + x64)
REM
REM Requirements: Visual Studio 2019/2022/2026 (C++), Python 3, AMBuild 2.2,
REM and source checkouts of SourceMod and the Steamworks SDK.
REM Metamod:Source is not required (this is a pure SourceMod extension).
REM Paths can be supplied via SM_PATH and STEAMWORKS_PATH, or placed under
REM deps\, in the repo root, or in ..\
REM
REM Usage: build.bat [--no-zip]
REM ============================================================

setlocal EnableDelayedExpansion
echo [START] SteamTools Windows Build

set SCRIPT_DIR=%~dp0
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"

set DO_ZIP=1
if /I "%~1"=="--no-zip" set DO_ZIP=0

REM ---------- dependencies ----------
if not defined SM_PATH if exist "%SCRIPT_DIR%\deps\sourcemod\public\smsdk_ext.h" set "SM_PATH=%SCRIPT_DIR%\deps\sourcemod"
if not defined SM_PATH if exist "%SCRIPT_DIR%\sourcemod\public\smsdk_ext.h" set "SM_PATH=%SCRIPT_DIR%\sourcemod"
if not defined SM_PATH if exist "%SCRIPT_DIR%\..\sourcemod\public\smsdk_ext.h" set "SM_PATH=%SCRIPT_DIR%\..\sourcemod"

if not defined STEAMWORKS_PATH if exist "%SCRIPT_DIR%\deps\steamworkssdk\public\steam\steam_api.h" set "STEAMWORKS_PATH=%SCRIPT_DIR%\deps\steamworkssdk"
if not defined STEAMWORKS_PATH if exist "%SCRIPT_DIR%\steamworkssdk\public\steam\steam_api.h" set "STEAMWORKS_PATH=%SCRIPT_DIR%\steamworkssdk"
if not defined STEAMWORKS_PATH if exist "%SCRIPT_DIR%\..\steamworkssdk\public\steam\steam_api.h" set "STEAMWORKS_PATH=%SCRIPT_DIR%\..\steamworkssdk"

echo   SourceMod     : %SM_PATH%
echo   Steamworks SDK: %STEAMWORKS_PATH%
echo.

if not defined SM_PATH goto :error
if not defined STEAMWORKS_PATH goto :error

REM ---------- vcvarsall ----------
set "VCBAT="
for %%P in (
  "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files\Microsoft Visual Studio\18\Professional\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvarsall.bat"
  "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"
) do (
  if exist %%P if not defined VCBAT set "VCBAT=%%~P"
)
if not defined VCBAT (
  echo [ERROR] vcvarsall.bat not found.
  goto :error
)

python --version 2>&1
if errorlevel 1 ( echo [ERROR] Python not found. & goto :error )
python -c "from ambuild2 import run" >nul 2>&1
if errorlevel 1 (
  python -m pip install --upgrade pip setuptools wheel
  python -m pip install --upgrade git+https://github.com/alliedmodders/ambuild || goto :error
)

REM ---------- build both architectures ----------
call :build_one x86 x86 || goto :error
call :build_one x64 x64 || goto :error

REM ---------- stage dist ----------
echo.
echo [STAGE] Assembling release folder...
set "DIST=%SCRIPT_DIR%\dist"
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%DIST%" 2>nul

xcopy /E /I /Y /Q "%SCRIPT_DIR%\build_x86\package\addons" "%DIST%\addons\" >nul
xcopy /E /I /Y /Q "%SCRIPT_DIR%\build_x64\package\addons" "%DIST%\addons\" >nul

if not exist "%DIST%\addons\sourcemod\extensions\steamtools.ext.dll" (
  echo [ERROR] 32-bit binary missing.
  goto :error
)
if not exist "%DIST%\addons\sourcemod\extensions\x64\steamtools.ext.dll" (
  echo [ERROR] 64-bit binary missing.
  goto :error
)
if not exist "%DIST%\addons\sourcemod\extensions\steamtools.autoload" (
  copy /Y NUL "%DIST%\addons\sourcemod\extensions\steamtools.autoload" >nul
)

REM ---------- version ----------
set "VERSION=1.0"
for /f "tokens=3" %%V in ('findstr /R /C:"#define SMEXT_CONF_VERSION" "%SCRIPT_DIR%\Extension\sdk\smsdk_config.h"') do (
  set "RAWVER=%%~V"
)
if defined RAWVER set "VERSION=%RAWVER%"

if "%DO_ZIP%"=="1" (
  powershell -NoProfile -Command "Compress-Archive -Path '%DIST%\*' -DestinationPath '%SCRIPT_DIR%\SteamTools-%VERSION%-all-windows.zip' -Force"
)

echo [OK] Built version %VERSION%
echo   dist\ -^> %DIST%
exit /b 0

:build_one
set "ARCH=%1"
set "VCVARS=%2"
echo ----------------------------------------
echo   Building for %ARCH%
echo ----------------------------------------
if exist "%SCRIPT_DIR%\build_%ARCH%" rmdir /s /q "%SCRIPT_DIR%\build_%ARCH%"
mkdir "%SCRIPT_DIR%\build_%ARCH%"
call "%VCBAT%" %VCVARS%
if errorlevel 1 exit /b 1
cd /d "%SCRIPT_DIR%\build_%ARCH%"
python "%SCRIPT_DIR%\configure.py" --sm-path "%SM_PATH%" --steamworks-path "%STEAMWORKS_PATH%" --enable-optimize --arch=%ARCH%
if errorlevel 1 exit /b 1
ambuild
if errorlevel 1 exit /b 1
cd /d "%SCRIPT_DIR%"
echo   [OK] %ARCH% complete.
exit /b 0

:error
echo [BUILD FAILED]
endlocal
exit /b 1
