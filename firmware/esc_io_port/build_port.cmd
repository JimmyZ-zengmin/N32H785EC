@echo off
rem ============================================================
rem  esc_io_port - official ESC_IO board layer, GCC build
rem  ASCII only.
rem ============================================================
setlocal

set GCCBIN=C:\ST\STM32CubeIDE_1.5.1\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.7-2018-q2-update.win32_1.5.0.202011040924\tools\bin
set SDK=..\..\.audit\nations_ecat_sdk\Nations.N32H7x5_EtherCAT.1.5.0
set DEV=%SDK%\firmware\CMSIS\device
set CORE=%SDK%\firmware\CMSIS\core
set STD=%SDK%\firmware\n32h7xx_std_periph_driver

cd /d "%~dp0"

set FLAGS=-mcpu=cortex-m7 -mthumb -O2 -g -specs=nosys.specs -mfpu=fpv5-sp-d16 -mfloat-abi=hard
set DEFS=-DCORE_CM7 -DN32H78x -DUSE_STDPERIPH_DRIVER
rem NOTE: do NOT use -I"%~dp0" here: trailing backslash escapes the closing quote
rem and swallows the following source file argument.
set INC=-I"%CORE%" -I"%DEV%" -I"%STD%\inc" -I"%SDK%\eschw" -I.

if not exist build mkdir build

echo [1/7] startup
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c ..\ecatslave\startup_itcm.s -o build\startup.o
if errorlevel 1 goto fail

echo [2/7] system
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c ..\ecatslave\system_600std.c -o build\system.o
if errorlevel 1 goto fail

echo [3/7] main_port
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c main_port.c -o build\main.o
if errorlevel 1 goto fail

echo [4/7] bsp_esc_port
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c bsp_esc_port.c -o build\bsp.o
if errorlevel 1 goto fail

echo [5/7] n32h7x5ec_esc
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%SDK%\eschw\n32h7x5ec_esc.c" -o build\esc.o
if errorlevel 1 goto fail

echo [6/7] std periph
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%STD%\src\n32h7xx_gpio.c" -o build\gpio.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%STD%\src\n32h7xx_rcc.c" -o build\rcc.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%STD%\src\n32h7xx_pwr.c" -o build\pwr.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%STD%\src\misc.c" -o build\misc.o
if errorlevel 1 goto fail

echo [7/7] link
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% -T ..\ecatslave\jt_itcm.ld ^
  build\startup.o build\system.o build\main.o build\bsp.o build\esc.o ^
  build\gpio.o build\rcc.o build\pwr.o build\misc.o ^
  -Wl,-Map=esc_io_port.map -o esc_io_port.elf
if errorlevel 1 goto fail

"%GCCBIN%\arm-none-eabi-objcopy.exe" -O binary esc_io_port.elf esc_io_port.bin
echo BUILD OK: esc_io_port.elf / esc_io_port.bin
exit /b 0

:fail
echo BUILD FAILED
exit /b 1
