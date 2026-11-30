@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem ============================================================
rem  Compilador y SDL3 (ajusta estas dos lineas si cambias de PC)
rem ============================================================
set "GXX=C:\MinGW\bin\g++.exe"
set "SDL3_ROOT=C:\SDL3-devel-3.4.20-mingw\SDL3-3.4.20\x86_64-w64-mingw32"

set "SRC=pic16.cpp"
set "OUT=pic16.exe"
set "CXXFLAGS=-std=c++17 -g -O2 -Wall"

echo ============================================================
echo   PIC16F84 Emulator - Compilacion
echo ============================================================
echo.

if not exist "%GXX%" goto :err_gxx
if not exist "%SDL3_ROOT%\include\SDL3\SDL.h" goto :err_sdl_inc
if not exist "%SDL3_ROOT%\lib\libSDL3.dll.a" goto :err_sdl_lib
if not exist "%SRC%" goto :err_src

echo [1/3] Compilando %SRC% ...
"%GXX%" %CXXFLAGS% "%SRC%" -o "%OUT%" -I"%SDL3_ROOT%\include" -L"%SDL3_ROOT%\lib" -lmingw32 -lSDL3
if errorlevel 1 goto :err_compile

echo [2/3] Copiando SDL3.dll ...
if exist "%SDL3_ROOT%\bin\SDL3.dll" (
    copy /Y "%SDL3_ROOT%\bin\SDL3.dll" "%~dp0SDL3.dll" >nul
) else (
    echo   AVISO: no se encontro SDL3.dll en "%SDL3_ROOT%\bin"
)

echo [3/3] Verificando resultado ...
if not exist "%OUT%" goto :err_out

echo.
echo ============================================================
echo   LISTO: %~dp0%OUT%
echo   Ejecuta %OUT% y carga un .HEX de PIC16F84A (led.hex, leds.hex, ports.hex)
echo   Blink.ino.hex es de AVR: este emulador lo rechaza con aviso.
echo ============================================================
exit /b 0

:err_gxx
echo ERROR: no se encuentra el compilador: %GXX%
exit /b 1

:err_sdl_inc
echo ERROR: no se encuentra SDL3/SDL.h en %SDL3_ROOT%\include
exit /b 1

:err_sdl_lib
echo ERROR: no se encuentra libSDL3.dll.a en %SDL3_ROOT%\lib
exit /b 1

:err_src
echo ERROR: no se encuentra %SRC% en %~dp0
exit /b 1

:err_compile
echo.
echo ERROR: la compilacion fallo. Revisa los mensajes de g++.
exit /b 1

:err_out
echo ERROR: no se genero %OUT%
exit /b 1
