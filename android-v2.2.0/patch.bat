@echo off
setlocal
if "%~1"=="" (
    echo Drag and drop your REDCON v2.2.0 .apk ^(or .apks / split APKs^) onto this file.
    pause
    exit /b 1
)
python "%~dp0patch_apk.py" %*
echo.
pause
