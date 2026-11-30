@echo off
setlocal EnableExtensions
cd /d "%~dp0"

echo ============================================================
echo   Verificacion de inmediatos RV32C contra Capstone
echo ============================================================
echo.

where python >nul 2>nul
if errorlevel 1 goto :err_python

python -c "import capstone" >nul 2>nul
if errorlevel 1 goto :err_capstone

python verify_isa.py
set "RC=%ERRORLEVEL%"

echo.
if "%RC%"=="0" (
    echo RESULTADO FINAL: PASS
) else (
    echo RESULTADO FINAL: FALLO ^(codigo %RC%^)
)

if /I not "%~1"=="noPause" pause
exit /b %RC%

:err_python
echo ERROR: no se encuentra python en el PATH.
goto :fail

:err_capstone
echo ERROR: falta el modulo capstone. Instalar con: pip install capstone
goto :fail

:fail
echo RESULTADO FINAL: FALLO
if /I not "%~1"=="noPause" pause
exit /b 1
