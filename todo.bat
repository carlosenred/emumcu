@echo off
setlocal EnableExtensions
cd /d "%~dp0"

echo ############################################################
echo   TODO EN UNO: ESP32-C3 + ESP32-WROOM-32 + PIC16 + ARDUINO R3 + pruebas + ISA
echo ############################################################
echo.

call "%~dp0build.bat" noPause
if errorlevel 1 goto :fail

echo.
call "%~dp0build_pic16.bat" noPause
if errorlevel 1 goto :fail

echo.
call "%~dp0build_r3.bat" noPause
if errorlevel 1 goto :fail

echo.
call "%~dp0build_esp32w.bat" noPause
if errorlevel 1 goto :fail

echo.
call "%~dp0test.bat" noPause
if errorlevel 1 goto :fail

echo.
call "%~dp0test_pic16.bat" noPause
if errorlevel 1 goto :fail

echo.
call "%~dp0test_r3.bat" noPause
if errorlevel 1 goto :fail

echo.
call "%~dp0test_esp32w.bat" noPause
if errorlevel 1 goto :fail

echo.
call "%~dp0verify_isa.bat" noPause
if errorlevel 1 goto :fail

echo.
echo ============================================================
echo   TODO CORRECTO: esp32.exe + esp32w.exe + pic16.exe + r3v1.exe + tests + ISA OK
echo ============================================================
if /I not "%~1"=="noPause" pause
exit /b 0

:fail
echo.
echo RESULTADO FINAL: FALLO
if /I not "%~1"=="noPause" pause
exit /b 1
