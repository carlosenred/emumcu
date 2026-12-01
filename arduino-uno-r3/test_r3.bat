@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set "GXX=C:\MinGW\bin\g++.exe"
set "SDL3_ROOT=C:\SDL3-devel-3.4.20-mingw\SDL3-3.4.20\x86_64-w64-mingw32"
set "TEST_EXE=test_r3.exe"

echo ============================================================
echo   Arduino Uno R3 - Pruebas headless (sin abrir ventana)
echo ============================================================
echo.

if not exist "%GXX%" goto :err_gxx
if not exist "r3v1.cpp" goto :err_src
if not exist "test_r3.cpp" goto :err_src

"%GXX%" -std=c++17 -O1 -Wall -I. -I"%SDL3_ROOT%\include" test_r3.cpp -o "%TEST_EXE%" -L"%SDL3_ROOT%\lib" -lmingw32 -lSDL3
if errorlevel 1 goto :err_compile

"%TEST_EXE%"
if errorlevel 1 goto :fail

echo   PRUEBAS ARDUINO UNO R3: PASS
if /I not "%~1"=="noPause" pause
exit /b 0

:err_gxx
echo ERROR: no se encuentra %GXX%
exit /b 1

:err_src
echo ERROR: falta r3v1.cpp o test_r3.cpp
exit /b 1

:err_compile
echo ERROR: no se pudo compilar test_r3.cpp
exit /b 1

:fail
echo RESULTADO FINAL: FALLO (Arduino Uno R3)
if /I not "%~1"=="noPause" pause
exit /b 1
