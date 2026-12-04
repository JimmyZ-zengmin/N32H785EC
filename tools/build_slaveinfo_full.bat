@echo off
rem Build slaveinfo_patch.exe fully from source (patched ec_config + nicdrv).
rem ASCII only.
setlocal

set VCTOOLS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.39.33519
set SDKINC=C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0
set SDKLIB=C:\Program Files (x86)\Windows Kits\10\Lib\10.0.22621.0

set PATH=%VCTOOLS%\bin\Hostx64\x64;%PATH%
set INCLUDE=%VCTOOLS%\include;%SDKINC%\ucrt;%SDKINC%\um;%SDKINC%\shared;%SDKINC%\winrt
set LIB=%VCTOOLS%\lib\x64;%SDKLIB%\ucrt\x64;%SDKLIB%\um\x64

cd /d "%~dp0.."
set S=third_party\soem\SOEM

cl /nologo /O2 /D_CRT_SECURE_NO_WARNINGS ^
  /I"%S%\include" /I"%S%\build\include" /I"%S%\osal" /I"%S%\osal\win32" ^
  /I"%S%\oshw\win32" /I"%S%\oshw\win32\wpcap\Include" ^
  "%S%\src\ec_base.c" "%S%\src\ec_coe.c" "%S%\src\ec_dc.c" ^
  "%S%\src\ec_eoe.c" "%S%\src\ec_foe.c" "%S%\src\ec_main.c" ^
  "%S%\src\ec_print.c" "%S%\src\ec_soe.c" ^
  tools\ec_config_patch.c tools\nicdrv_patch.c ^
  "%S%\osal\win32\osal.c" "%S%\oshw\win32\oshw.c" ^
  "%S%\samples\slaveinfo\slaveinfo.c" tools\soem_ts_stub.c ^
  /link "%S%\oshw\win32\wpcap\Lib\x64\wpcap.lib" ^
  "%S%\oshw\win32\wpcap\Lib\x64\Packet.lib" ^
  ws2_32.lib iphlpapi.lib winmm.lib /out:tools\slaveinfo_full.exe
if errorlevel 1 exit /b 1
echo BUILD OK tools\slaveinfo_full.exe
