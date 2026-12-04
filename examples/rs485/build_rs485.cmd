@echo off
rem ============================================================
rem  RS485 example - dual channel loopback (U11 <-> U12)
rem  usage: build_rs485.cmd [1|2|3]
rem    1 = U11 only, 2 = U12 only, 3 = dual loop (default)
rem  ASCII only.
rem
rem  Requires Nations N32H7xx_Library 1.2.0:
rem    default ..\..\..\third_party\Nations.N32H7xx_Library.1.2.0
rem    or set N32_SDK
rem ============================================================
setlocal
set CH=%1
if "%CH%"=="" set CH=3

if not defined GCCBIN set GCCBIN=C:\ST\STM32CubeIDE_1.5.1\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.7-2018-q2-update.win32_1.5.0.202011040924\tools\bin
if not defined N32_SDK set N32_SDK=..\..\..\third_party\Nations.N32H7xx_Library.1.2.0
set SDK=%N32_SDK%
set DEV=%SDK%\firmware\CMSIS\device
set CORE=%SDK%\firmware\CMSIS\core

if not exist "%DEV%\n32h7xx.h" (
  echo [ERROR] N32 SDK not found at "%SDK%".
  echo         Extract Nations.N32H7xx_Library.1.2.0 to third_party\
  echo         or set N32_SDK.
  exit /b 1
)

cd /d "%~dp0"
if not exist build mkdir build

set FLAGS=-mcpu=cortex-m7 -mthumb -O2 -g -specs=nosys.specs -mfpu=fpv5-sp-d16 -mfloat-abi=hard -ffp-contract=fast -ffast-math -Wall
set DEFS=-DCORE_CM7 -DN32H78x -DUSE_STDPERIPH_DRIVER -DCHANNEL=%CH%
set INC=-I"%CORE%" -I"%DEV%"

echo [1/5] startup + system
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c src\startup_itcm.s -o build\startup.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c src\system_600std.c -o build\system.o
if errorlevel 1 goto fail

echo [2/5] ordcls
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c src\ordcls.c -o build\ordcls.o
if errorlevel 1 goto fail

echo [3/5] uart.c channel=%CH%
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c src\uart.c -o build\uart%CH%.o
if errorlevel 1 goto fail

echo [4/5] link
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% -T src\jt_itcm.ld ^
  build\startup.o build\system.o build\ordcls.o build\uart%CH%.o ^
  -Wl,-Map=uart%CH%.map -o uart%CH%.elf
if errorlevel 1 goto fail

echo [5/5] hex
"%GCCBIN%\arm-none-eabi-objcopy.exe" -O ihex uart%CH%.elf uart%CH%.hex
if errorlevel 1 goto fail

echo BUILD OK: uart%CH%.elf / uart%CH%.hex
exit /b 0

:fail
echo BUILD FAILED
exit /b 1
