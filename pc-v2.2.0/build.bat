@echo off
setlocal
set MINGW64=C:\msys64\ucrt64\bin
set PATH=%MINGW64%;%PATH%

echo Building 64-bit d3d11.dll proxy modloader for REDCON v2.2.0...
"%MINGW64%\g++.exe" -shared -O2 -s -std=c++17 ^
    -static -static-libgcc -static-libstdc++ ^
    -o "..\d3d11.dll" ^
    modloader.cpp d3d11_proxy.cpp d3d11_proxy.def ^
    -lkernel32 -luser32

if %ERRORLEVEL% NEQ 0 (
    echo Build FAILED!
    exit /b %ERRORLEVEL%
)
echo Build SUCCEEDED: ..\d3d11.dll
