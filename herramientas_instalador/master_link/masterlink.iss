[CustomMessages]
; MASTER LINK en el instalador de un plugin. Copia de MasterLink/instalador: los cambios se hacen allí.
; Se incluye al final del .iss, que tiene que definir EnPrueba() y Comun(). El dispositivo queda en la carpeta del plugin y, para que
; salga en el navegador de Live, en la User Library. Esa copia la comparten varios plugins: no se quita al desinstalar, y solo se
; cambia por una más nueva (empaquetar.ps1 le pone al archivo la fecha de fecha.txt).
es.CompMasterLink=MASTER LINK (dispositivo de Max for Live: comunica Ableton Live con el plugin)
en.CompMasterLink=MASTER LINK (Max for Live device: connects Ableton Live with the plugin)
es.DoneMasterLink=%n%nPara comunicarlo con Ableton Live, busca MASTER LINK en el navegador de Live y ponlo en una pista MIDI. Hace falta Max for Live.
en.DoneMasterLink=%n%nTo connect it with Ableton Live, search for MASTER LINK in Live's browser and drop it on a MIDI track. Max for Live is required.

[Components]
Name: "masterlink"; Description: "{cm:CompMasterLink}"; Types: full

[Files]
Source: "{#MasterLink}\MASTER LINK.amxd"; DestDir: "{app}\MASTER LINK"; Components: masterlink; Flags: ignoreversion
Source: "{#MasterLink}\LEEME.txt"; DestDir: "{app}\MASTER LINK"; Components: masterlink; Flags: ignoreversion
Source: "{#MasterLink}\MASTER LINK.amxd"; DestDir: "{code:CarpetaMasterLink}"; Components: masterlink; Flags: comparetimestamp uninsneveruninstall

[Code]
{ La User Library de las preferencias del Live usado más recientemente (Library.cfg) o, si no hay, la de siempre en Documentos. }
function BibliotecaDeLive(): String;
var
  Rec: TFindRec;
  Base, Cfg, Found, Path: String;
  Text: AnsiString;
  NewestHigh, NewestLow: Cardinal;
  P: Integer;
begin
  Result := ExpandConstant('{userdocs}\Ableton\User Library');
  Base := ExpandConstant('{userappdata}\Ableton\');
  Found := '';
  NewestHigh := 0;
  NewestLow := 0;
  if FindFirst(Base + 'Live*', Rec) then
  begin
    try
      repeat
        Cfg := Base + Rec.Name + '\Preferences\Library.cfg';
        if FileExists(Cfg) and ((Found = '') or (Rec.LastWriteTime.dwHighDateTime > NewestHigh)
           or ((Rec.LastWriteTime.dwHighDateTime = NewestHigh) and (Rec.LastWriteTime.dwLowDateTime > NewestLow))) then
        begin
          Found := Cfg;
          NewestHigh := Rec.LastWriteTime.dwHighDateTime;
          NewestLow := Rec.LastWriteTime.dwLowDateTime;
        end;
      until not FindNext(Rec);
    finally
      FindClose(Rec);
    end;
  end;
  if (Found <> '') and LoadStringFromFile(Found, Text) then
  begin
    P := Pos('<UserLibrary>', Text);
    if P > 0 then
    begin
      Text := Copy(Text, P, Length(Text));
      P := Pos('ProjectPath Value="', Text);
      if P > 0 then
      begin
        Text := Copy(Text, P + Length('ProjectPath Value="'), Length(Text));
        P := Pos('"', Text);
        if P > 1 then
        begin
          Path := Copy(Text, 1, P - 1);
          StringChangeEx(Path, '/', '\', True);
          if DirExists(Path) then
            Result := RemoveBackslashUnlessRoot(Path);
        end;
      end;
    end;
  end;
end;

function CarpetaMasterLink(Param: String): String;
begin
  if EnPrueba() then Result := Comun('') + '\User Library' else Result := BibliotecaDeLive();
  Result := Result + '\Presets\MIDI Effects\Max MIDI Effect';
end;
