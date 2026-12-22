@echo off
rem Inicia sesion en HuggingFace y descarga MuScriptor large dentro del proyecto.
rem Antes hay que aceptar la licencia en https://huggingface.co/MuScriptor/muscriptor-large
setlocal
cd /d "%~dp0"
set "PY=motor\venv\Scripts\python.exe"
"%PY%" -c "from huggingface_hub import whoami; whoami()" >nul 2>&1
if errorlevel 1 (
    "%PY%" -c "from huggingface_hub import login; login()" || goto :fail
)
"%PY%" -c "from huggingface_hub import snapshot_download as d; d('MuScriptor/muscriptor-large', local_dir='modelos/muscriptor-large')" || goto :fail
echo.
echo MuScriptor instalado.
exit /b 0
:fail
echo.
echo ERROR: no se pudo descargar. Comprueba que has aceptado la licencia y que el token es valido.
exit /b 1
