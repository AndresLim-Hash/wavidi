; Instalador de WAVIDI para Windows (Inno Setup 7). Lo construye empaquetar.ps1.
; Prueba sin permisos ni tocar el sistema:  "Instalar WAVIDI.exe" /CURRENTUSER /PRUEBA=C:\carpeta /DIR=C:\carpeta\app /VERYSILENT
#ifndef Version
  #error Falta /DVersion
#endif
#define MasterLink SourcePath + "master_link"
#define Yptf "vendor\YourMT3\amt\logs\2024\mc13_256_g4_all_v7_mt3f_sqr_rms_moe_wf4_n8k2_silu_rope_rp_b36_nops\checkpoints"

[Setup]
AppId={{8C1F5E32-6A47-4D0B-9E25-B7A3D4C81F60}
AppName=WAVIDI
AppVersion={#Version}
AppVerName=WAVIDI {#Version}
AppPublisher=Blackpanda
AppCopyright=Blackpanda · uso personal, no comercial
VersionInfoVersion={#Version}
VersionInfoCompany=Blackpanda
VersionInfoDescription=Instalador de WAVIDI {#Version}
VersionInfoProductName=WAVIDI
DefaultDirName={autopf}\Blackpanda\WAVIDI
DefaultGroupName=Blackpanda\WAVIDI
DisableProgramGroupPage=yes
DisableDirPage=no
UsePreviousAppDir=yes
AppendDefaultDirName=yes
DirExistsWarning=no
InfoBeforeFile={#Origen}\licencia.txt
OutputDir={#Salida}
OutputBaseFilename=Instalar WAVIDI {#Version}
SetupIconFile=wavidi.ico
UninstallDisplayIcon={app}\wavidi.ico
UninstallDisplayName=WAVIDI {#Version}
WizardStyle=modern dynamic
WizardImageFile=lateral_100.bmp,lateral_125.bmp,lateral_150.bmp,lateral_175.bmp,lateral_200.bmp
WizardSmallImageFile=mini_100.bmp,mini_125.bmp,mini_150.bmp,mini_175.bmp,mini_200.bmp
WizardImageStretch=no
Compression={#Compresion}
LZMAUseSeparateProcess=yes
LZMANumBlockThreads=6
SolidCompression=yes
; pasa de 4 GB: Windows no admite un .exe tan grande, y lo que sobra va en un .bin al lado
DiskSpanning=yes
DiskSliceSize=max
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
ShowLanguageDialog=auto
CloseApplications=no
UsedUserAreasWarning=no

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
es.SelectDirLabel3=Aquí van el motor y sus modelos, unos 7 GB. Los plugins van en las carpetas comunes de VST3 y CLAP.
en.SelectDirLabel3=The engine and its models go here, about 7 GB. The plugins go in the shared VST3 and CLAP folders.

[CustomMessages]
es.CompVst3=Plugin VST3, para tu DAW
en.CompVst3=VST3 plugin, for your DAW
es.CompClap=Plugin CLAP (Bitwig, REAPER, FL Studio...)
en.CompClap=CLAP plugin (Bitwig, REAPER, FL Studio...)
es.CompMotor=Motor y modelos. Sin ellos no puede convertir
en.CompMotor=Engine and models. It cannot convert without them
es.CompApp=Programa suelto, para usarlo sin DAW
en.CompApp=Standalone program, to use it without a DAW
es.CompManual=Guía rápida y Guía completa (PDF)
en.CompManual=Quick guide and full guide (PDF, in Spanish)
es.TypeFull=Instalación completa
en.TypeFull=Full installation
es.TypeCustom=Personalizada
en.TypeCustom=Custom
es.CloseLive=Cierra Ableton Live y WAVIDI antes de continuar.%n%nCuando los hayas cerrado, pulsa Reintentar.
en.CloseLive=Please close Ableton Live and WAVIDI before continuing.%n%nPress Retry once they are closed.
es.NeedAdmin=Hace falta permiso de administrador para instalar el plugin.
en.NeedAdmin=Administrator permission is needed to install the plugin.
es.BackupFailed=No se ha podido guardar una copia de la versión instalada. Cierra tu DAW y vuelve a intentarlo.
en.BackupFailed=The installed version could not be backed up. Close your DAW and try again.
es.DirBusy=En esa carpeta ya hay otras cosas:%n%1%n%nElige una vacía o una nueva, para que al desinstalar no se pierda nada tuyo.
en.DirBusy=That folder already holds other files:%n%1%n%nChoose an empty or a new one, so that uninstalling never removes anything of yours.
es.DirLong=La ruta es demasiado larga. Elige una carpeta más cerca de la raíz del disco.
en.DirLong=The path is too long. Choose a folder closer to the root of the drive.
es.WriteFailed=No se ha podido preparar el motor. Vuelve a pasar el instalador.
en.WriteFailed=The engine could not be set up. Run the installer again.
es.Done=WAVIDI {#Version} está instalado.%n%nAbre tu DAW y búscalo entre los efectos de audio, en Blackpanda. Si no aparece, vuelve a escanear los plugins.%n%nEl botón ? de la ventana tiene una visita guiada y las dos guías.
en.Done=WAVIDI {#Version} is installed.%n%nOpen your DAW and look for it among the audio effects, under Blackpanda. If it does not show up, rescan your plugins.%n%nThe ? button in its window has a guided tour and both guides (in Spanish).
es.OpenQuick=Abrir la Guía rápida
en.OpenQuick=Open the quick guide

[Types]
Name: "full"; Description: "{cm:TypeFull}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "vst3"; Description: "{cm:CompVst3}"; Types: full custom
Name: "clap"; Description: "{cm:CompClap}"; Types: full
Name: "motor"; Description: "{cm:CompMotor}"; Types: full custom
Name: "app"; Description: "{cm:CompApp}"; Types: full
Name: "manual"; Description: "{cm:CompManual}"; Types: full

[InstallDelete]
; la versión anterior, ya copiada en copia_anterior; también una copia suelta en la raíz de VST3, que es donde estaba hasta la 0.8
Type: filesandordirs; Name: "{code:Comun}\VST3\Blackpanda\WAVIDI.vst3"; Components: vst3
Type: filesandordirs; Name: "{code:Comun}\VST3\WAVIDI.vst3"; Components: vst3
; el motor anterior de esta misma carpeta: mezclar paquetes de dos versiones no funciona. PrepareToInstall ha comprobado que la carpeta es de WAVIDI
Type: filesandordirs; Name: "{app}\motor"; Components: motor
Type: filesandordirs; Name: "{app}\modelos"; Components: motor
Type: filesandordirs; Name: "{app}\vendor"; Components: motor

[Dirs]
Name: "{app}\{#Yptf}"; Components: motor

[Files]
; primero lo pequeño: si algo falla, falla pronto
Source: "wavidi.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Origen}\licencia.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Origen}\VST3\WAVIDI.vst3\*"; DestDir: "{code:Comun}\VST3\Blackpanda\WAVIDI.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Origen}\CLAP\WAVIDI.clap"; DestDir: "{code:Comun}\CLAP\Blackpanda"; Components: clap; Flags: ignoreversion
Source: "{#Origen}\App\WAVIDI.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Origen}\Manual\*.pdf"; DestDir: "{app}\Manual"; Components: manual; Flags: ignoreversion
Source: "{#Origen}\motor\*"; DestDir: "{app}\motor"; Components: motor; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Origen}\vendor\*"; DestDir: "{app}\vendor"; Components: motor; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Origen}\modelos\*"; DestDir: "{app}\modelos"; Components: motor; Flags: ignoreversion recursesubdirs createallsubdirs

[Registry]
; dónde está el motor. En las pruebas no se escribe
Root: HKA; Subkey: "Software\Blackpanda\WAVIDI"; ValueType: string; ValueName: "Motor"; ValueData: "{app}"; Components: motor; Check: not EnPrueba; Flags: uninsdeletevalue uninsdeletekeyifempty

[Icons]
Name: "{group}\WAVIDI"; Filename: "{app}\WAVIDI.exe"; IconFilename: "{app}\wavidi.ico"; Components: app; Check: not EnPrueba
Name: "{group}\WAVIDI · Guía rápida"; Filename: "{app}\Manual\WAVIDI-Guia-rapida.pdf"; Components: manual; Check: not EnPrueba
Name: "{group}\WAVIDI · Guía completa"; Filename: "{app}\Manual\WAVIDI-Guia-completa.pdf"; Components: manual; Check: not EnPrueba
Name: "{group}\{cm:UninstallProgram,WAVIDI}"; Filename: "{uninstallexe}"; IconFilename: "{app}\wavidi.ico"; Check: not EnPrueba

[Run]
Filename: "{app}\Manual\WAVIDI-Guia-rapida.pdf"; Description: "{cm:OpenQuick}"; Components: manual; Flags: postinstall shellexec nowait skipifsilent unchecked

[UninstallDelete]
; lo que el motor haya podido dejar en su carpeta. Las conversiones, en Documentos, no se tocan
Type: filesandordirs; Name: "{app}\motor"; Components: motor
Type: filesandordirs; Name: "{app}\modelos"; Components: motor
Type: filesandordirs; Name: "{app}\vendor"; Components: motor
Type: files; Name: "{localappdata}\Blackpanda\WAVIDI\tiempos.json"; Check: not EnPrueba
Type: filesandordirs; Name: "{localappdata}\Blackpanda\WAVIDI\numba"; Check: not EnPrueba
Type: dirifempty; Name: "{app}"
Type: dirifempty; Name: "{code:Comun}\VST3\Blackpanda"
Type: dirifempty; Name: "{code:Comun}\CLAP\Blackpanda"

[Code]
function EnPrueba(): Boolean;
begin
  Result := ExpandConstant('{param:PRUEBA|}') <> '';
end;

function Comun(Param: String): String;
begin
  Result := ExpandConstant('{param:PRUEBA|}');
  if Result = '' then Result := ExpandConstant('{commoncf64}');
end;

{ En CSV: la lista normal recorta los nombres largos, como el de Ableton Live 12 Standard. }
function EnMarcha(): Boolean;
var Code: Integer;
begin
  Result := Exec(ExpandConstant('{cmd}'), '/c (tasklist /FI "IMAGENAME eq Ableton*" /NH /FO CSV & tasklist /FI "IMAGENAME eq WAVIDI.exe" /NH /FO CSV) | find /I ".exe" >nul', '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0);
end;

function Esperar(): Boolean;
begin
  Result := True;
  while EnMarcha() do
    if SuppressibleMsgBox(CustomMessage('CloseLive'), mbError, MB_RETRYCANCEL, IDCANCEL) = IDCANCEL then
    begin
      Result := False;
      Exit;
    end;
end;

function InitializeSetup(): Boolean;
begin
  if EnPrueba() then begin Result := True; Exit; end;
  if not IsAdmin() then
  begin
    SuppressibleMsgBox(CustomMessage('NeedAdmin'), mbError, MB_OK, IDOK);
    Result := False;
    Exit;
  end;
  Result := Esperar();
end;

function InitializeUninstall(): Boolean;
begin
  Result := (not IsAdmin()) or Esperar();
end;

function Vacia(Carpeta: String): Boolean;
var F: TFindRec;
begin
  Result := True;
  if FindFirst(Carpeta + '\*', F) then
  try
    repeat
      if (F.Name <> '.') and (F.Name <> '..') then Result := False;
    until (not Result) or (not FindNext(F));
  finally
    FindClose(F);
  end;
end;

{ Al desinstalar se borra el motor entero: su carpeta tiene que ser solo de WAVIDI. }
function MalaCarpeta(): String;
var D: String;
begin
  Result := '';
  D := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  if Length(D) > 80 then Result := CustomMessage('DirLong')
  else if DirExists(D) and (not Vacia(D)) and (not FileExists(D + '\wavidi.ico')) then Result := FmtMessage(CustomMessage('DirBusy'), [D]);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var Motivo: String;
begin
  Result := True;
  if CurPageID <> wpSelectDir then Exit;
  Motivo := MalaCarpeta();
  if Motivo = '' then Exit;
  SuppressibleMsgBox(Motivo, mbError, MB_OK, IDOK);
  Result := False;
end;

function CopiarCarpeta(Desde, A: String): Boolean;
var Code: Integer;
begin
  { robocopy: de 0 a 7 es correcto }
  Result := Exec(ExpandConstant('{sys}\robocopy.exe'), '"' + Desde + '" "' + A + '" /E /NFL /NDL /NJH /NJS /NP /R:2 /W:1', '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code < 8);
end;

{ Antes de quitar nada: una copia del plugin instalado. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var Copia, Instalado, Suelto, Clap: String; Bien: Boolean;
begin
  Result := MalaCarpeta();
  if Result <> '' then Exit;
  Copia := ExpandConstant('{localappdata}\Blackpanda\WAVIDI\copia_anterior');
  if EnPrueba() then Copia := Comun('') + '\copia_anterior';
  Instalado := Comun('') + '\VST3\Blackpanda\WAVIDI.vst3';
  Suelto := Comun('') + '\VST3\WAVIDI.vst3';
  Clap := Comun('') + '\CLAP\Blackpanda\WAVIDI.clap';
  if not (DirExists(Instalado) or DirExists(Suelto) or FileExists(Clap)) then Exit;
  DelTree(Copia, True, True, True);
  ForceDirectories(Copia);
  Bien := True;
  if DirExists(Instalado) then Bien := CopiarCarpeta(Instalado, Copia + '\WAVIDI.vst3')
  else if DirExists(Suelto) then Bien := CopiarCarpeta(Suelto, Copia + '\WAVIDI.vst3');
  if FileExists(Clap) then Bien := FileCopy(Clap, Copia + '\WAVIDI.clap', False) and Bien;
  if not Bien then Result := CustomMessage('BackupFailed');
end;

{ El Python del motor apunta con la ruta completa a su carpeta: se escribe al saber cuál es. }
procedure CurStepChanged(CurStep: TSetupStep);
var F: TFindRec; Python, App: String; Bien: Boolean;
begin
  if (CurStep <> ssPostInstall) or (not WizardIsComponentSelected('motor')) then Exit;
  App := ExpandConstant('{app}');
  Bien := False;
  if FindFirst(App + '\motor\python\cpython-*', F) then
  begin
    Python := App + '\motor\python\' + F.Name;
    FindClose(F);
    Bien := SaveStringsToUTF8FileWithoutBOM(App + '\motor\venv\pyvenv.cfg', ['home = ' + Python, 'include-system-site-packages = false', 'version = {#VersionPython}'], False);
  end;
  { YourMT3 solo mira que exista; los pesos de verdad estan en modelos }
  Bien := SaveStringToFile(App + '\{#Yptf}\last.ckpt', '', False) and Bien;
  if not Bien then SuppressibleMsgBox(CustomMessage('WriteFailed'), mbError, MB_OK, IDOK);
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID <> wpFinished then Exit;
  WizardForm.FinishedLabel.Caption := CustomMessage('Done');
  if WizardIsComponentSelected('masterlink') then WizardForm.FinishedLabel.Caption := WizardForm.FinishedLabel.Caption + CustomMessage('DoneMasterLink');
end;

#include "master_link\masterlink.iss"
