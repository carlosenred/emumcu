@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem Mismos paths que build.bat
set "GXX=C:\MinGW\bin\g++.exe"
set "SDL3_ROOT=C:\SDL3-devel-3.4.20-mingw\SDL3-3.4.20\x86_64-w64-mingw32"

set "SRC=test_sim.cpp"
set "OUT=test_sim.exe"
set "CXXFLAGS=-std=c++17 -g -O2 -Wall"

echo ============================================================
echo   ESP32-C3 Emulator - Pruebas de regresion
echo ============================================================
echo.

if not exist "%GXX%" goto :err_gxx
if not exist "%SDL3_ROOT%\include\SDL3\SDL.h" goto :err_sdl
if not exist "%SDL3_ROOT%\lib\libSDL3.dll.a" goto :err_sdl
if not exist "%SRC%" goto :err_src
if not exist "led.ino.elf" goto :err_elf
if not exist "led.ino.bin" goto :err_bin

if exist "%SDL3_ROOT%\bin\SDL3.dll" (
    copy /Y "%SDL3_ROOT%\bin\SDL3.dll" "%~dp0SDL3.dll" >nul
)

echo [1/2] Compilando %SRC% ...
"%GXX%" %CXXFLAGS% "%SRC%" -o "%OUT%" -I"%SDL3_ROOT%\include" -L"%SDL3_ROOT%\lib" -lmingw32 -lSDL3
if errorlevel 1 goto :err_compile

echo [2/2] Ejecutando pruebas ...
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
echo ERROR: no se encuentra %GXX%
goto :fail

:err_sdl
echo ERROR: faltan includes o librerias de SDL3 en %SDL3_ROOT%
goto :fail

:err_src
echo ERROR: no se encuentra %SRC%
goto :fail

:err_elf
echo ERROR: no se encuentra led.ino.elf en %~dp0
goto :fail

:err_bin
echo ERROR: no se encuentra led.ino.bin en %~dp0
goto :fail

:err_compile
echo ERROR: la compilacion de las pruebas fallo.
goto :fail

:fail
echo RESULTADO FINAL: FALLO
if /I not "%~1"=="noPause" pause
exit /b 1
