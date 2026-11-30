@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set "GXX=C:\MinGW\bin\g++.exe"
set "SRC=test_esp32w.cpp"
set "OUT=test_esp32w.exe"
set "CXXFLAGS=-std=c++17 -g -O2 -Wall"

echo ============================================================
echo   ESP32-WROOM-32 - Pruebas headless del nucleo Xtensa LX6
echo ============================================================
echo.

if not exist "%GXX%" goto :err_gxx
if not exist "%SRC%" goto :err_src
if not exist "blink_gpio2.elf" goto :err_elf
if not exist "blink_gpio2.bin" goto :err_bin
if not exist "Blink_copy.ino.elf" goto :err_arduino
if not exist "Blink_copy.ino.bin" goto :err_arduino_bin

echo [1/3] Compilando %SRC% ...
"%GXX%" %CXXFLAGS% -I"." "%SRC%" -o "%OUT%"
if errorlevel 1 goto :err_compile

echo [2/3] Generando firmware alternativo con Python (si esta disponible) ...
where python >nul 2>&1
if not errorlevel 1 python make_blink_esp32w.py >nul

echo [3/3] Ejecutando pruebas ...
echo.
"%OUT%"
set "RC=%ERRORLEVEL%"

echo.
if "%RC%"=="0" (
    echo RESULTADO FINAL: PASS
) else (
    echo RESULTADO FINAL: FALLO ^(codigo %RC%^)
)

if /I not "%~1"=="noPause" pause
exit /b %RC%

:err_gxx
echo ERROR: no se encuentra el compilador: %GXX%
exit /b 1

:err_src
echo ERROR: no se encuentra %SRC%
exit /b 1

:err_elf
echo ERROR: falta blink_gpio2.elf. Ejecuta build_firmware_esp32w.bat.
exit /b 1

:err_bin
echo ERROR: falta blink_gpio2.bin. Ejecuta build_firmware_esp32w.bat.
exit /b 1

:err_arduino
echo ERROR: falta Blink_copy.ino.elf (firmware Arduino real para WROOM-32).
exit /b 1

:err_arduino_bin
echo ERROR: falta Blink_copy.ino.bin (imagen ESP-IDF para WROOM-32).
exit /b 1

:err_compile
echo ERROR: la compilacion fallo.
exit /b 1
