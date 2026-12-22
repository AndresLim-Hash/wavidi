@echo off
rem Compila AudioToMidi en modo Release. Doble clic para compilar; el resultado queda en build\.
rem Uso opcional: build.bat <objetivo>   (por ejemplo: build.bat AtmTests)

setlocal
set "VSDIR=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
set "CMAKE=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"

call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || goto :fail

cd /d "%~dp0"
"%CMAKE%" -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || goto :fail
if "%1"=="" (
    "%CMAKE%" --build build --config Release || goto :fail
) else (
    "%CMAKE%" --build build --config Release --target %1 || goto :fail
)

echo.
echo Compilado correctamente.
if "%2"=="" if "%1"=="" pause
exit /b 0

:fail
echo.
echo ERROR: la compilacion ha fallado.
if "%2"=="" if "%1"=="" pause
exit /b 1
