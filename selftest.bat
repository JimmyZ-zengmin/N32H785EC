@echo off
rem N32H785EC EtherCAT board self-test. ASCII only.
setlocal
cd /d "%~dp0"

echo ============================================
echo  N32H785EC EtherCAT IO Board - Self Test
echo ============================================
echo.

if not exist "tools\selftest\ecat_master_app.exe" (
  echo [FAIL] tools\selftest\ecat_master_app.exe not found.
  pause
  exit /b 1
)

echo [1/2] Checking Npcap / Ethernet adapter...
echo       (if this fails, install Npcap from https://npcap.com)
echo.

echo [2/2] Running 5 s / 1 kHz link test...
tools\selftest\ecat_master_app.exe auto 1000 5 --out 1
if errorlevel 1 goto fail

echo.
echo [PASS] Board is alive: SII, PREOP/SAFEOP/OP, PDO and WKC all OK.
echo        LED2 should blink with the output pattern.
echo.
pause
exit /b 0

:fail
echo.
echo [FAIL] Link test failed.
echo.
echo Check in this order:
echo   1. Npcap installed?  https://npcap.com
echo   2. J1 connected to PC, J2 left open (single-slave loopback)
echo   3. Board powered, LED1 on
echo   4. Another program using the same Ethernet adapter?
echo   5. ESI/SII mismatch? Use the SII image shipped with this release.
echo.
pause
exit /b 1
