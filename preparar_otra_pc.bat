@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set "DEST=%~dp0EMULADOR_PARA_OTRA_PC"

echo ============================================================
echo  Preparar carpeta para ejecutar en otra PC (Windows x64)
echo ============================================================
echo.

if not exist "esp32.exe" goto :err_exe
if not exist "SDL3.dll" goto :err_dll

if exist "%DEST%" rmdir /s /q "%DEST%"
mkdir "%DEST%" || goto :err_dir

copy /Y "esp32.exe"  "%DEST%\" >nul
copy /Y "SDL3.dll"   "%DEST%\" >nul
if exist "esp32w.exe" copy /Y "esp32w.exe" "%DEST%\" >nul
if exist "pic16.exe" copy /Y "pic16.exe" "%DEST%\" >nul
if exist "r3v1.exe" copy /Y "r3v1.exe" "%DEST%\" >nul
for %%H in (led.hex leds.hex ports.hex Blink.ino.hex) do if exist "%%H" copy /Y "%%H" "%DEST%\" >nul
if exist "LEEME.txt" copy /Y "LEEME.txt" "%DEST%\" >nul

set "N=0"
for %%F in (*.bin *.elf) do (
    copy /Y "%%F" "%DEST%\" >nul
    set /a N+=1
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
echo HEX: led/leds/ports -> PIC16 ; Blink.ino.hex -> Arduino R3.
echo No necesitas instalar MinGW, Python ni SDL3 en la otra PC.
echo.
if /I not "%~1"=="noPause" pause
exit /b 0

:err_exe
echo ERROR: falta esp32.exe. Ejecuta primero build.bat.
goto :fail

:err_dll
echo ERROR: falta SDL3.dll. Ejecuta primero build.bat.
goto :fail

:err_dir
echo ERROR: no se pudo crear "%DEST%".
goto :fail

:fail
echo.
echo RESULTADO FINAL: FALLO
if /I not "%~1"=="noPause" pause
exit /b 1
