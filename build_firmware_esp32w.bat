@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem Ensambla el blink de prueba con el toolchain Xtensa que instala Arduino IDE.
set "XTENSA=C:\Users\Carlos\AppData\Local\Arduino15\packages\esp32\tools\esp-x32\2601\bin"
set "GCC=%XTENSA%\xtensa-esp32-elf-gcc.exe"
set "OBJCOPY=%XTENSA%\xtensa-esp32-elf-objcopy.exe"
set "OBJDUMP=%XTENSA%\xtensa-esp32-elf-objdump.exe"

echo ============================================================
echo   ESP32-WROOM-32 - Firmware de prueba (GPIO2 Blink)
echo ============================================================
echo.

if not exist "%GCC%" goto :err_toolchain
if not exist "blink_gpio2.S" goto :err_src

echo [1/3] Ensamblando blink_gpio2.S ...
"%GCC%" -nostdlib "-Wl,-Ttext=0x400D0000" "-Wl,-e,start" -o "blink_gpio2.elf" "blink_gpio2.S"
if errorlevel 1 goto :err_compile

echo [2/3] Extrayendo blink_gpio2.bin ...
"%OBJCOPY%" -O binary --only-section=.text "blink_gpio2.elf" "blink_gpio2.bin"
if errorlevel 1 goto :err_objcopy

echo [3/3] Verificando despieces ...
if exist "%OBJDUMP%" "%OBJDUMP%" -d "blink_gpio2.elf" | findstr /C:"400d0008 <start>" >nul
if errorlevel 1 echo   AVISO: no se encontro la etiqueta start en el listado.

echo.
echo LISTO: blink_gpio2.elf + blink_gpio2.bin (entry 0x400D0008)
echo.
if /I not "%~1"=="noPause" pause
exit /b 0

:err_toolchain
echo ERROR: no se encuentra %GCC%
echo        Instala el core esp32 en Arduino IDE (paquete esp-x32 2601).
exit /b 1

:err_src
echo ERROR: falta blink_gpio2.S
exit /b 1

:err_compile
echo ERROR: fallo el ensamblado Xtensa.
exit /b 1

:err_objcopy
echo ERROR: fallo objcopy.
exit /b 1
