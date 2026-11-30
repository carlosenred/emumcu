@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem ============================================================
rem  ESP32-WROOM-32 - compilar el sketch Blink con Arduino IDE
rem  (usa el arduino-cli interno que instala Arduino IDE 2.x)
rem ============================================================
set "CLI=C:\Users\Carlos\AppData\Local\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
set "XTENSA=C:\Users\Carlos\AppData\Local\Arduino15\packages\esp32\tools\esp-x32\2601\bin"
set "OBJCOPY=%XTENSA%\xtensa-esp32-elf-objcopy.exe"
set "SKETCH=%~dp0blink_wroom_arduino"
set "BUILD=%~dp0build_blink_wroom_arduino"

echo ============================================================
echo   ESP32-WROOM-32 - Sketch Arduino (GPIO2 Blink)
echo ============================================================
echo.

if not exist "%CLI%" goto :err_cli
if not exist "%SKETCH%\blink_wroom_arduino.ino" goto :err_sketch

echo [1/3] Compilando con FQBN esp32:esp32:esp32 ...
"%CLI%" compile --fqbn esp32:esp32:esp32 --build-path "%BUILD%" "%SKETCH%"
if errorlevel 1 goto :err_compile

echo [2/3] Copiando ELF y BIN al proyecto ...
copy /Y "%BUILD%\blink_wroom_arduino.ino.bin" "%~dp0blink_wroom_arduino.bin" >nul
if errorlevel 1 goto :err_copy
if exist "%OBJCOPY%" (
    "%OBJCOPY%" --strip-debug "%BUILD%\blink_wroom_arduino.ino.elf" "%~dp0blink_wroom_arduino.elf" >nul
) else (
    copy /Y "%BUILD%\blink_wroom_arduino.ino.elf" "%~dp0blink_wroom_arduino.elf" >nul
)
if errorlevel 1 goto :err_copy

echo [3/3] Verificando simbolos setup/loop ...
if exist "%XTENSA%\xtensa-esp32-elf-nm.exe" (
    "%XTENSA%\xtensa-esp32-elf-nm.exe" "%~dp0blink_wroom_arduino.elf" | findstr /C:"_Z5setupv" >nul
    if errorlevel 1 echo   AVISO: no se encontro _Z5setupv
)

echo.
echo LISTO: blink_wroom_arduino.elf + blink_wroom_arduino.bin
echo   El emulador entra por setup() y repite loop() mediante un trampolin RTC.
echo.
if /I not "%~1"=="noPause" pause
exit /b 0

:err_cli
echo ERROR: no se encuentra arduino-cli.exe en la ruta esperada.
exit /b 1

:err_sketch
echo ERROR: falta %SKETCH%\blink_wroom_arduino.ino
exit /b 1

:err_compile
echo ERROR: fallo la compilacion Arduino (revisa mensajes de arduino-cli).
exit /b 1

:err_copy
echo ERROR: no se pudieron copiar los archivos generados.
exit /b 1
