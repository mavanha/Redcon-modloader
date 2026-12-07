@echo off
setlocal
set MINGW32=C:\msys64\mingw32\bin
set PATH=%MINGW32%;%PATH%

echo Building 32-bit CrashRpt1402.dll proxy modloader for REDCON v1.3.0-277...
"%MINGW32%\g++.exe" -shared -O2 -s -std=c++17 ^
    -static -static-libgcc -static-libstdc++ ^
    -Wl,--enable-stdcall-fixup ^
    -o "..\CrashRpt1402.dll" ^
    modloader.cpp crashrpt_proxy.cpp crashrpt.def ^
    -lkernel32 -luser32

if %ERRORLEVEL% NEQ 0 (
    echo Build FAILED!
    exit /b %ERRORLEVEL%
)
echo Build SUCCEEDED: ..\CrashRpt1402.dll
