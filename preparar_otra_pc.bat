@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem Origen: una carpeta por emulador. Destino: una carpeta plana y portable.
set "C3=%~dp0esp32-c3"
set "WROOM=%~dp0esp32-wroom-32"
set "PIC=%~dp0pic16f84"
set "R3=%~dp0arduino-uno-r3"
set "DEST=%~dp0EMULADOR_PARA_OTRA_PC"

echo ============================================================
echo  Preparar carpeta para ejecutar en otra PC (Windows x64)
echo ============================================================
echo.

if not exist "%C3%\esp32.exe" goto :err_exe
if not exist "%C3%\SDL3.dll" goto :err_dll

if exist "%DEST%" rmdir /s /q "%DEST%"
mkdir "%DEST%" || goto :err_dir

copy /Y "%C3%\esp32.exe"     "%DEST%\" >nul
copy /Y "%C3%\SDL3.dll"      "%DEST%\" >nul
if exist "%WROOM%\esp32w.exe" copy /Y "%WROOM%\esp32w.exe" "%DEST%\" >nul
if exist "%PIC%\pic16.exe"    copy /Y "%PIC%\pic16.exe"    "%DEST%\" >nul
if exist "%R3%\r3v1.exe"      copy /Y "%R3%\r3v1.exe"      "%DEST%\" >nul

for %%H in (led.hex leds.hex ports.hex) do if exist "%PIC%\%%H" copy /Y "%PIC%\%%H" "%DEST%\" >nul
if exist "%R3%\Blink.ino.hex" copy /Y "%R3%\Blink.ino.hex" "%DEST%\" >nul
if exist "%~dp0LEEME.txt" copy /Y "%~dp0LEEME.txt" "%DEST%\" >nul

rem Firmware del ESP32-C3 y del ESP32-WROOM-32 junto a los .exe
for %%F in ("%C3%\*.bin" "%C3%\*.elf" "%WROOM%\*.bin" "%WROOM%\*.elf") do (
    if exist "%%~fF" copy /Y "%%~fF" "%DEST%\" >nul
)

echo.
echo LISTO: %DEST%
echo.
echo Contenido:
dir /b "%DEST%"
echo.
echo Copia ESA CARPETA a la otra PC y ejecuta esp32.exe, esp32w.exe, pic16.exe o r3v1.exe.
echo ESP32-C3 = esp32.exe ; ESP32-WROOM-32 = esp32w.exe ; PIC16 = pic16.exe ; R3 = r3v1.exe.
echo WROOM firmware: Blink_copy.ino.* (Arduino real) y blink_gpio2.* (bare-metal).
echo HEX: led/leds/ports -^> PIC16 ; Blink.ino.hex -^> Arduino R3.
echo No necesitas instalar MinGW, Python ni SDL3 en la otra PC.
echo.
if /I not "%~1"=="noPause" pause
exit /b 0

:err_exe
echo ERROR: falta esp32-c3\esp32.exe. Ejecuta primero esp32-c3\build.bat.
goto :fail

:err_dll
echo ERROR: falta esp32-c3\SDL3.dll. Ejecuta primero esp32-c3\build.bat.
goto :fail

:err_dir
echo ERROR: no se pudo crear "%DEST%".
goto :fail

:fail
echo.
echo RESULTADO FINAL: FALLO
if /I not "%~1"=="noPause" pause
exit /b 1
