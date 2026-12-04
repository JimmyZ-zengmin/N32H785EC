@echo off
rem ============================================================
rem  CAN example - CAN1 (FDCAN2) <-> CAN2 (FDCAN7) on-board test
rem  ASCII only.
rem
rem  Requires Nations N32H7xx_Library 1.2.0:
rem    default ..\..\..\third_party\Nations.N32H7xx_Library.1.2.0
rem    or set N32_SDK
rem ============================================================
setlocal

if not defined GCCBIN set GCCBIN=C:\ST\STM32CubeIDE_1.5.1\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.7-2018-q2-update.win32_1.5.0.202011040924\tools\bin
if not defined N32_SDK set N32_SDK=..\..\..\third_party\Nations.N32H7xx_Library.1.2.0
set SDK=%N32_SDK%
set DEV=%SDK%\firmware\CMSIS\device
set CORE=%SDK%\firmware\CMSIS\core
set DRV=%SDK%\firmware\n32h7xx_std_periph_driver

if not exist "%DRV%\src\n32h7xx_fdcan.c" (
  echo [ERROR] N32 SDK not found at "%SDK%".
  echo         Extract Nations.N32H7xx_Library.1.2.0 to third_party\
  echo         or set N32_SDK.
  exit /b 1
)

cd /d "%~dp0"
if not exist build mkdir build

set FLAGS=-mcpu=cortex-m7 -mthumb -O2 -g -specs=nosys.specs -mfpu=fpv5-sp-d16 -mfloat-abi=hard -ffp-contract=fast -ffast-math
set DEFS=-DCORE_CM7 -DN32H78x -DUSE_STDPERIPH_DRIVER
set INC=-I"%CORE%" -I"%DEV%" -I"%SDK%\firmware" -I"%DRV%\inc"

echo [1/6] startup + system
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c src\startup_itcm.s -o build\startup.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c src\system_600std.c -o build\system.o
if errorlevel 1 goto fail

echo [2/6] rcc
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%DRV%\src\n32h7xx_rcc.c" -o build\rcc.o
if errorlevel 1 goto fail

echo [3/6] fdcan
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%DRV%\src\n32h7xx_fdcan.c" -o build\fdcan.o
if errorlevel 1 goto fail

echo [4/6] can.c
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c src\can.c -o build\can.o
if errorlevel 1 goto fail

echo [5/6] link
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% -T src\jt_itcm.ld ^
  build\startup.o build\system.o build\rcc.o build\fdcan.o build\can.o ^
  -Wl,-Map=can.map -o can.elf
if errorlevel 1 goto fail

echo [6/6] hex
"%GCCBIN%\arm-none-eabi-objcopy.exe" -O ihex can.elf can.hex
if errorlevel 1 goto fail

echo BUILD OK: can.elf / can.hex
exit /b 0

:fail
echo BUILD FAILED
exit /b 1
