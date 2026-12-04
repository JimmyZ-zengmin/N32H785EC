@echo off
rem Copy this file to env.cmd and edit the three paths.
rem Then: call tools\env.cmd
rem
rem GCCBIN   = directory containing arm-none-eabi-gcc.exe
rem N32_SDK  = Nations N32H7x5_EtherCAT 1.5.0 (SOES build)
rem N32_LIB  = Nations N32H7xx_Library 1.2.0 (RS485/CAN examples)
rem N32_PACK = Nationstech.N32H7xx_DFP.1.2.0.pack

set GCCBIN=C:\ST\STM32CubeIDE_1.5.1\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.7-2018-q2-update.win32_1.5.0.202011040924\tools\bin
set N32_SDK=%~dp0..\third_party\Nations.N32H7x5_EtherCAT.1.5.0
set N32_LIB=%~dp0..\third_party\Nations.N32H7xx_Library.1.2.0
set N32_PACK=%~dp0..\third_party\packs\Nationstech.N32H7xx_DFP.1.2.0.pack

set PATH=%GCCBIN%;%PATH%
echo GCCBIN  = %GCCBIN%
echo N32_SDK = %N32_SDK%
echo N32_LIB = %N32_LIB%
echo N32_PACK= %N32_PACK%
