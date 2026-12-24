@echo off
rem Compila las pruebas con AddressSanitizer en build_asan\. Detecta accesos fuera de sitio y memoria ya liberada, que en una compilacion normal pasan sin avisar.
rem Despues: build_asan\AtmTests_artefacts\Release\AtmTests.exe con las mismas opciones de siempre.

setlocal
set "VSDIR=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
set "CMAKE=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"

call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || goto :fail

cd /d "%~dp0"
"%CMAKE%" -S . -B build_asan -G Ninja -DCMAKE_BUILD_TYPE=Release -DATM_ASAN=ON || goto :fail
"%CMAKE%" --build build_asan --config Release --target AtmTests || goto :fail
copy /y "%VCToolsInstallDir%bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll" build_asan\AtmTests_artefacts\Release\ >nul
echo Compilado correctamente.
exit /b 0

:fail
echo ERROR: la compilacion ha fallado.
exit /b 1
