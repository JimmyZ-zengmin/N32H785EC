@echo off
rem Build both Windows test tools from the vendored SOEM source.
rem Requires MSVC x64 (the script sets the default VS2022 paths).
rem ASCII only.
setlocal
cd /d "%~dp0.."

if not exist "third_party\soem\SOEM\src\ec_main.c" (
  echo [ERROR] third_party\soem is missing.
  exit /b 1
)

call tools\build_master_app.bat
if errorlevel 1 exit /b 1

call tools\build_slaveinfo_full.bat
if errorlevel 1 exit /b 1

copy /y tools\ecat_master_app.exe tools\selftest\ >nul
copy /y tools\slaveinfo_full.exe tools\selftest\ >nul
echo.
echo BUILD OK: tools\selftest\ecat_master_app.exe
echo           tools\selftest\slaveinfo_full.exe
