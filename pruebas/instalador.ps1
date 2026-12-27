<# Prueba el instalador de dist\ aislado: no toca los VST3 del sistema, ni el registro, ni el menú Inicio.

   .\pruebas\instalador.ps1 -Carpeta C:\una\carpeta\corta [-Audio cancion.wav]

   Se niega en una carpeta con cosas ajenas; sustituye una 0.8.0 suelta y la guarda; se instala encima de una 0.9.0; convierte sin
   poder escribir en su carpeta, como en Archivos de programa; y al desinstalar no deja nada suyo ni toca lo de los demás.
   La carpeta tiene que ser nueva: al terminar bien se borra. Hacen falta 8 GB libres y unos diez minutos. #>
param([Parameter(Mandatory)] [string] $Carpeta, [string] $Audio = '', [string] $Raiz = (Split-Path $PSScriptRoot))
$ErrorActionPreference = 'Stop'; [Console]::OutputEncoding = [Text.Encoding]::UTF8
$app = "$Carpeta\app"; $fallos = 0; $yo = '*' + [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$exe = (Get-ChildItem "$raiz\dist\Instalar WAVIDI *.exe" | Sort-Object LastWriteTime | Select-Object -Last 1).FullName
if (Test-Path $Carpeta) { throw "$Carpeta ya existe: aqui se borra al terminar, asi que tiene que ser nueva." }

function Ok([bool] $bien, [string] $que) { if ($bien) { "[ok]    $que" } else { "[FALLO] $que"; $script:fallos++ } }
function Instala([string] $dir, [string] $log) { (Start-Process $exe -ArgumentList "/CURRENTUSER /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /PRUEBA=`"$Carpeta`" /DIR=`"$dir`" /LOG=`"$Carpeta\$log`"" -PassThru -Wait).ExitCode }
function Version([string] $vst3, [bool] $suelto = $false) { if ($suelto) { return $(if (Test-Path $vst3 -PathType Leaf) { 'esta' } else { 'no esta' }) }; $f = "$vst3\Contents\x86_64-win\WAVIDI.vst3"; if (Test-Path $f) { (Get-Item $f).VersionInfo.FileVersion } else { 'no esta' } }
function Archivos { @(Get-ChildItem "$app\motor", "$app\vendor", "$app\modelos" -Recurse -File -Force).Count }
function Rastro { "$(Test-Path 'HKCU:\Software\Blackpanda\WAVIDI') $(Test-Path 'HKLM:\Software\Blackpanda\WAVIDI') $((Get-ItemProperty 'HKLM:\Software\Blackpanda\WAVIDI' -ErrorAction SilentlyContinue).Motor) $(@(Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*' -ErrorAction SilentlyContinue | Where-Object { $_.DisplayName -like 'WAVIDI*' }).Count)" }

$nueva = (Get-Item $exe).VersionInfo.FileVersion.Trim(); $antes = Rastro
"$exe  ($nueva)"
New-Item -ItemType Directory "$Carpeta\VST3", "$Carpeta\cosas" | Out-Null
Set-Content "$Carpeta\cosas\importante.txt" 'hola'
$c = Instala "$Carpeta\cosas" 'ocupada.txt'
Ok ($c -ne 0 -and (Get-ChildItem "$Carpeta\cosas").Count -eq 1) "en una carpeta con cosas ajenas se niega y no toca nada (codigo $c)"

Copy-Item "$raiz\respaldos\plugin-0.8.0\WAVIDI.vst3" "$Carpeta\VST3" -Recurse
New-Item -ItemType Directory "$Carpeta\VST3\Blackpanda\Otro.vst3" -Force | Out-Null
$t = Get-Date; $c = Instala $app 'primera.txt'; $n = Archivos; $s = [int]((Get-Date) - $t).TotalSeconds
Ok ($c -eq 0 -and (Version "$Carpeta\VST3\Blackpanda\WAVIDI.vst3") -like "$nueva*") "instala en $s s: $n archivos del motor y el plugin $(Version "$Carpeta\VST3\Blackpanda\WAVIDI.vst3")"
Ok (-not (Test-Path "$Carpeta\VST3\WAVIDI.vst3") -and (Version "$Carpeta\copia_anterior\WAVIDI.vst3") -like '0.8.0*') 'retira la 0.8.0 suelta, y la guarda antes'
Ok ((Version "$Carpeta\CLAP\Blackpanda\WAVIDI.clap" $true) -eq 'esta' -and (Get-ChildItem "$app\Manual\*.pdf").Count -eq 2) 'pone tambien el CLAP y las dos guias'
$link = "$Carpeta\User Library\Presets\MIDI Effects\Max MIDI Effect\MASTER LINK.amxd"; $bueno = (Get-FileHash "$PSScriptRoot\..\herramientas_instalador\master_link\MASTER LINK.amxd").Hash
Ok ((Get-FileHash $link).Hash -eq $bueno -and (Get-FileHash "$app\MASTER LINK\MASTER LINK.amxd").Hash -eq $bueno -and (Test-Path "$app\MASTER LINK\LEEME.txt")) 'pone MASTER LINK en la biblioteca de Live y en su carpeta'
Set-Content $link 'uno mas viejo'; (Get-Item $link).LastWriteTime = [datetime] '2026-01-01'
# El programa suelto, abierto de verdad: tiene que sacar su ventana, seguir vivo y cerrarse solo cuando se le pide.
$p = Start-Process "$app\WAVIDI.exe" -PassThru; $null = $p.Handle
for ($i = 0; $i -lt 60 -and -not $p.HasExited -and -not $p.MainWindowTitle; ++$i) { Start-Sleep -Milliseconds 250; $p.Refresh() }
$titulo = $p.MainWindowTitle; Start-Sleep 2; $vivo = -not $p.HasExited; if ($vivo) { $null = $p.CloseMainWindow() }
$cerrado = $p.WaitForExit(10000); if (-not $cerrado) { $p.Kill() }
Ok ($vivo -and $titulo -like 'WAVIDI*' -and $cerrado -and $p.ExitCode -eq 0 -and (Get-Item "$app\WAVIDI.exe").VersionInfo.FileVersion -like "$nueva*") "y el programa suelto: abre su ventana ('$titulo') y se cierra bien"

# Encima de una 0.9.0, que ya estaba en su sitio, y con un archivo que la nueva no trae.
Set-Content "$app\motor\de_la_version_vieja.py" '# sobra'
Remove-Item "$Carpeta\VST3\Blackpanda\WAVIDI.vst3" -Recurse -Force; Copy-Item "$raiz\respaldos\plugin-0.9.0\WAVIDI.vst3" "$Carpeta\VST3\Blackpanda" -Recurse
$c = Instala $app 'encima.txt'
Ok ($c -eq 0 -and (Archivos) -eq $n) "encima de la anterior queda igual, sin restos suyos ($(Archivos) archivos)"
Ok ((Version "$Carpeta\VST3\Blackpanda\WAVIDI.vst3") -like "$nueva*" -and (Version "$Carpeta\copia_anterior\WAVIDI.vst3") -like '0.9.0*') 'la 0.9.0 pasa a la nueva, y queda guardada'
Ok ((Get-FileHash $link).Hash -eq $bueno) 'un MASTER LINK mas viejo se actualiza'
Set-Content $link 'uno mas nuevo'; (Get-Item $link).LastWriteTime = (Get-Date).AddDays(1)
$c = Instala $app 'tercera.txt'
Ok ($c -eq 0 -and (Get-Content $link) -eq 'uno mas nuevo') 'uno mas nuevo se respeta'

icacls $app /deny "${yo}:(OI)(CI)(WD,AD,WEA,WA,DC)" /T /C /Q | Out-Null
$protegida = try { Set-Content "$app\motor\x.txt" 'x'; $false } catch { $true }
Ok $protegida 'su carpeta queda protegida, como Archivos de programa'
if ($Audio) {
  $sal = "$Carpeta\salida"; New-Item -ItemType Directory $sal | Out-Null; $env:LOCALAPPDATA_ANTES = $env:LOCALAPPDATA; $env:LOCALAPPDATA = "$sal\local"
  foreach ($modo in 'auto', 'voz') {
    $t = Get-Date; $p = Start-Process "$app\motor\venv\Scripts\python.exe" -ArgumentList "`"$app\motor\convertir.py`" `"$Audio`" --modo $modo --salida `"$sal`" --json `"$sal\$modo.json`"" -WindowStyle Hidden -PassThru
    if (-not $p.WaitForExit(600000)) { & taskkill /T /F /PID $p.Id | Out-Null }
    Ok ((Test-Path "$sal\$modo.json")) "convierte sin poder escribir en su carpeta: $modo, $([int]((Get-Date) - $t).TotalSeconds) s"
  }
  $env:LOCALAPPDATA = $env:LOCALAPPDATA_ANTES
}
icacls $app /remove:d $yo /T /C /Q | Out-Null

Set-Content "$app\mis notas.txt" 'esto no es de WAVIDI'
$c = (Start-Process (Get-ChildItem "$app\unins*.exe" | Select-Object -Last 1).FullName -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /PRUEBA=`"$Carpeta`"" -PassThru -Wait).ExitCode
for ($i = 0; $i -lt 90 -and (Get-ChildItem $app -Force).Count -gt 1; ++$i) { Start-Sleep 1 }
Ok ($c -eq 0 -and ((Get-ChildItem $app -Force).Name -join ',') -eq 'mis notas.txt') "al desinstalar solo queda lo que no era suyo: $((Get-ChildItem $app -Force).Name -join ', ')"
Ok (((Get-ChildItem "$Carpeta\VST3\Blackpanda").Name -join ',') -eq 'Otro.vst3' -and -not (Test-Path "$Carpeta\CLAP\Blackpanda\WAVIDI.clap") -and (Test-Path "$Carpeta\copia_anterior\WAVIDI.vst3")) 'quita su plugin, deja los demas, y la copia de la version anterior sigue ahi'
Ok (Test-Path $link) 'MASTER LINK sigue en la biblioteca de Live: lo comparten otros plugins'
Ok ((Rastro) -eq $antes) 'el registro y la lista de programas estan como antes'
if ($fallos -eq 0) { Remove-Item $Carpeta -Recurse -Force; 'TODO CORRECTO 0' } else { "FALLOS: $fallos (los registros quedan en $Carpeta)"; exit 1 }
