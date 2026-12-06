@echo off
rem ============================================================
rem  fixed_time_ai board WCET test - GCC build
rem  ASCII only. Builds board_wcet_test.elf/.bin next to this file.
rem ============================================================
setlocal
set GCCBIN=C:\ST\STM32CubeIDE_1.5.1\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.7-2018-q2-update.win32_1.5.0.202011040924\tools\bin
set SDK=..\..\..\.audit\nations_ecat_sdk\Nations.N32H7x5_EtherCAT.1.5.0
set DEV=%SDK%\firmware\CMSIS\device
set CORE=%SDK%\firmware\CMSIS\core
set STD=%SDK%\firmware\n32h7xx_std_periph_driver
set ROOT=..\..
cd /d "%~dp0"
if not exist build mkdir build

set FLAGS=-mcpu=cortex-m7 -mthumb -O2 -g -specs=nosys.specs -mfpu=fpv5-sp-d16 -mfloat-abi=hard -ffast-math
set DEFS=-DCORE_CM7 -DN32H78x -DUSE_STDPERIPH_DRIVER
set INC=-I. -I"%CORE%" -I"%DEV%" -I"%STD%\inc"

echo [1/4] startup + system
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%ROOT%\firmware\ecatslave\startup_itcm.s" -o build\startup.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%ROOT%\firmware\ecatslave\system_600std.c" -o build\system.o
if errorlevel 1 goto fail

echo [2/4] test + runtime
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c board_wcet_test.c -o build\test.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c ft_runtime.c -o build\runtime.o
if errorlevel 1 goto fail

echo [3/4] link
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% -T "%ROOT%\firmware\ecatslave\jt_itcm.ld" ^
  build\startup.o build\system.o build\test.o build\runtime.o ^
  -Wl,-Map=board_wcet_test.map -o board_wcet_test.elf
if errorlevel 1 goto fail

echo [4/4] bin
"%GCCBIN%\arm-none-eabi-objcopy.exe" -O binary board_wcet_test.elf board_wcet_test.bin
"%GCCBIN%\arm-none-eabi-size.exe" board_wcet_test.elf
echo BUILD OK
exit /b 0

:fail
echo BUILD FAILED
exit /b 1
