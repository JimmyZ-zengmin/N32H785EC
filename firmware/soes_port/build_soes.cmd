@echo off
rem ============================================================
rem  N32H785EC EtherCAT IO - firmware build (GCC)
rem  ASCII only.
rem
rem  Requires:
rem    - arm-none-eabi-gcc (set GCCBIN if not in the default path)
rem    - Nations N32H7x5_EtherCAT SDK 1.5.0
rem      default: ..\..\third_party\Nations.N32H7x5_EtherCAT.1.5.0
rem      or set N32_SDK to its path
rem    - SOES core (vendored under ..\..\third_party\soes\soes)
rem ============================================================
setlocal

if not defined GCCBIN set GCCBIN=C:\ST\STM32CubeIDE_1.5.1\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.7-2018-q2-update.win32_1.5.0.202011040924\tools\bin
if not defined N32_SDK set N32_SDK=..\..\third_party\Nations.N32H7x5_EtherCAT.1.5.0
set SDK=%N32_SDK%
set SOES=..\..\third_party\soes\soes

if not exist "%SDK%\eschw\n32h7x5ec_esc.c" (
  echo.
  echo [ERROR] N32 SDK not found at "%SDK%".
  echo         Download Nations.N32H7x5_EtherCAT.1.5.0 and either
  echo         extract it to third_party\ or set N32_SDK.
  echo.
  exit /b 1
)

set DEV=%SDK%\firmware\CMSIS\device
set CORE=%SDK%\firmware\CMSIS\core
set STD=%SDK%\firmware\n32h7xx_std_periph_driver

cd /d "%~dp0"

set FLAGS=-mcpu=cortex-m7 -mthumb -O2 -g -specs=nosys.specs -mfpu=fpv5-sp-d16 -mfloat-abi=hard
set DEFS=-DCORE_CM7 -DN32H78x -DUSE_STDPERIPH_DRIVER
set INC=-I. -Iboard -I"%CORE%" -I"%DEV%" -I"%STD%\inc" -I"%SDK%\eschw" -I"%SOES%"

if not exist build mkdir build

echo [1/9] startup + system
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c board\startup_itcm.s -o build\startup.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c board\system_600std.c -o build\system.o
if errorlevel 1 goto fail

echo [2/9] app
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c main_soes.c -o build\main.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c esc_hw.c -o build\esc_hw.o
if errorlevel 1 goto fail
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c objectlist.c -o build\objectlist.o
if errorlevel 1 goto fail

echo [3/9] board
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c board\bsp_esc_port.c -o build\bsp.o
if errorlevel 1 goto fail

echo [4/9] soes core
for %%F in (esc ecat_slv esc_coe esc_eep esc_foe esc_eoe) do (
  "%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%SOES%\%%F.c" -o build\%%F.o
  if errorlevel 1 goto fail
)

echo [5/9] esc wrapper
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%SDK%\eschw\n32h7x5ec_esc.c" -o build\esc_wrap.o
if errorlevel 1 goto fail

echo [6/9] std periph
for %%F in (n32h7xx_gpio n32h7xx_rcc n32h7xx_pwr misc) do (
  "%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% %INC% -c "%STD%\src\%%F.c" -o build\%%F.o
  if errorlevel 1 goto fail
)

echo [7/9] link
"%GCCBIN%\arm-none-eabi-gcc.exe" %FLAGS% %DEFS% -T board\jt_itcm.ld ^
  build\startup.o build\system.o build\main.o build\esc_hw.o build\objectlist.o ^
  build\bsp.o build\esc.o build\ecat_slv.o build\esc_coe.o build\esc_eep.o ^
  build\esc_foe.o build\esc_eoe.o build\esc_wrap.o ^
  build\n32h7xx_gpio.o build\n32h7xx_rcc.o build\n32h7xx_pwr.o build\misc.o ^
  -Wl,-Map=soes_port.map -o soes_port.elf
if errorlevel 1 goto fail

"%GCCBIN%\arm-none-eabi-objcopy.exe" -O binary soes_port.elf soes_port.bin
echo BUILD OK: soes_port.elf / soes_port.bin
exit /b 0

:fail
echo BUILD FAILED
exit /b 1
