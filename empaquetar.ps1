# Crea dist\Instalar WAVIDI <version>.exe, y su .bin, con el plugin compilado (VST3, CLAP y programa suelto), el motor, los modelos y las guias.
#   powershell -ExecutionPolicy Bypass -File empaquetar.ps1 [-Compilado <carpeta>] [-Compresion lzma2/normal] [-SoloPreparar] [-Motor <carpeta>]
# -Motor: de donde salen el motor y los modelos, y donde quedan build_instalador y dist, si se empaqueta desde otro arbol de trabajo de git.
# Lo que se empaqueta queda en build_instalador (7 GB): la proxima vez solo se copia lo que haya cambiado.
param([string] $Compilado = (Join-Path $PSScriptRoot 'build'), [string] $Compresion = 'lzma2/normal', [switch] $SoloPreparar, [string] $Motor = $PSScriptRoot)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$version = [regex]::Match((Get-Content (Join-Path $root 'CMakeLists.txt') -Raw), 'project\(AudioToMidi VERSION ([\d.]+)').Groups[1].Value
$iscc = @((Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 7\ISCC.exe'), (Join-Path $env:ProgramFiles 'Inno Setup 7\ISCC.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'No encuentro Inno Setup 7 (ISCC.exe): https://jrsoftware.org/isdl.php' }
$art = Join-Path $Compilado 'AudioToMidi_artefacts\Release'
$stage = Join-Path $Motor 'build_instalador'
$out = Join-Path $Motor 'dist'

$bin = "$art\VST3\WAVIDI.vst3\Contents\x86_64-win\WAVIDI.vst3"
foreach ($f in $bin, "$art\Standalone\WAVIDI.exe", "$art\CLAP\WAVIDI.clap") {
    if (-not (Test-Path $f)) { throw "Falta $f. Compila antes con build.bat." }
    if ($f -like '*.clap') { if ((Get-Item $f).LastWriteTime -lt (Get-Item $bin).LastWriteTime.AddMinutes(-30)) { throw "$f es de otra compilacion." }; continue }   # el CLAP no lleva etiqueta de version
    if ((Get-Item $f).VersionInfo.FileVersion -notlike "$version*") { throw "$f no es la version $version." }
}
foreach ($f in 'WAVIDI-Guia-rapida.pdf', 'WAVIDI-Guia-completa.pdf') { if (-not (Test-Path "$root\docs\manual\$f")) { throw "Falta $f. Construyelas con docs\manual\construir.py." } }

function Copy-Tree([string] $Desde, [string] $A, [string[]] $Mas) {
    & robocopy $Desde $A /MIR /MT:12 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP @Mas | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "No se ha podido copiar $Desde ($LASTEXITCODE)" }
}
# El motor, sin lo que solo sirve para desarrollar ni los modelos que no se usan. __pycache__ se hace despues.
$sinCache = '/XD', '__pycache__', '.git', '.cache'
Copy-Tree "$Motor\motor\python" "$stage\motor\python" (@('/XF', '*.pdb', '*.lib', '*.pyc') + $sinCache)
Copy-Tree "$Motor\motor\venv\Lib" "$stage\motor\venv\Lib" (@('/XF', '*.pdb', '*.lib', '*.pyc') + $sinCache + @("$Motor\motor\venv\Lib\site-packages\torch\include", "$Motor\motor\venv\Lib\site-packages\pip"))
foreach ($d in 'atm', 'bin', 'libs_yourmt3') { Copy-Tree "$Motor\motor\$d" "$stage\motor\$d" (@('/XF', '*.pyc') + $sinCache) }
New-Item -ItemType Directory -Force $out, "$stage\motor\venv\Scripts", "$stage\Manual", "$stage\App" | Out-Null
Copy-Item "$Motor\motor\venv\Scripts\python.exe", "$Motor\motor\venv\Scripts\pythonw.exe" "$stage\motor\venv\Scripts" -Force
Copy-Item "$Motor\motor\convertir.py", "$Motor\motor\yourmt3.py" "$stage\motor" -Force
Copy-Tree "$Motor\modelos" "$stage\modelos" ('/XF', 'GAME-1.0-large.zip', 'piano.pth', 'guitar-gaps.pth', 'yourmt3-ps.safetensors', '/XD', 'muscriptor-large', 'comparar')
Remove-Item "$stage\modelos\guitar-gaps.pth" -ErrorAction SilentlyContinue   # robocopy no quita lo excluido que ya estaba de antes
foreach ($v in 'ADTOF-pytorch', 'GAME', 'beat_this', 'bs-roformer-infer', 'hf_midi_transcription', 'piano_transcription_inference', 'YourMT3') {
    Copy-Tree "$Motor\vendor\$v" "$stage\vendor\$v" (@('/XF', '*.pyc') + $sinCache + @("$Motor\vendor\YourMT3\amt\logs"))
}
# Ya compilado: en Archivos de programa el motor no puede guardar sus .pyc, y arrancaria despacio cada vez. Sin mirar fechas, que el instalador redondea.
$python = Get-Item "$stage\motor\python\cpython-*\python.exe"
& $python.FullName -W ignore -m compileall -qq -j 8 --invalidation-mode unchecked-hash -s $stage -p WAVIDI "$stage\motor" "$stage\vendor" | Out-Null   # unos pocos ejemplos en Python 2 no compilan, y da igual
# Las bibliotecas de Visual C++ que pide PyTorch: un Windows recien instalado no las tiene. Junto a python.exe solo las usa el motor.
$crt = Get-ChildItem "${env:ProgramFiles(x86)}\Microsoft Visual Studio\*\*\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT\msvcp140.dll" | Sort-Object { [version] $_.VersionInfo.ProductVersion } | Select-Object -Last 1
if (-not $crt) { throw 'No encuentro las bibliotecas redistribuibles de Visual C++ (VC\Redist).' }
Copy-Item "$($crt.DirectoryName)\*140*.dll" $python.DirectoryName -Force
Copy-Item (Get-ChildItem "$($crt.Directory.Parent.FullName)\Microsoft.VC*.OpenMP\vcomp140.dll").FullName $python.DirectoryName -Force
$versionPython = (& $python.FullName -c 'import platform; print(platform.python_version())').Trim()

Copy-Tree "$art\VST3\WAVIDI.vst3" "$stage\VST3\WAVIDI.vst3" @()
Copy-Item "$art\Standalone\WAVIDI.exe" "$stage\App" -Force
New-Item -ItemType Directory -Force "$stage\CLAP" | Out-Null; Copy-Item "$art\CLAP\WAVIDI.clap" "$stage\CLAP" -Force
foreach ($dir in 'Manual', 'VST3\WAVIDI.vst3\Contents\Resources') { New-Item -ItemType Directory -Force "$stage\$dir" | Out-Null; Copy-Item "$root\docs\manual\*.pdf" "$stage\$dir" -Force }
[IO.File]::WriteAllText("$stage\licencia.txt", (Get-Content "$root\LICENCIAS_TERCEROS.md" -Raw -Encoding UTF8), (New-Object Text.UTF8Encoding $true))
# La fecha del dispositivo decide si se cambia el que ya haya en Live: la suya, no la de cuando git lo escribio.
(Get-Item "$root\herramientas_instalador\master_link\MASTER LINK.amxd").LastWriteTime = [datetime] (Get-Content "$root\herramientas_instalador\master_link\fecha.txt").Trim()
if ($SoloPreparar) { Write-Output "Preparado en $stage"; return }

& $iscc /Q "/DVersion=$version" "/DVersionPython=$versionPython" "/DOrigen=$stage" "/DSalida=$out" "/DCompresion=$Compresion" "$root\herramientas_instalador\wavidi.iss"
if ($LASTEXITCODE -ne 0) { throw "Inno Setup fallo ($LASTEXITCODE)" }
Get-Item "$out\Instalar WAVIDI $version*" | Select-Object Name, Length
