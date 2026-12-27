#!/bin/bash
# Compila WAVIDI para macOS, pasa las pruebas y crea dist/WAVIDI-<versión>-macOS.pkg y .dmg, con el VST3, el AU, el CLAP,
# el programa suelto, las guías y «Preparar WAVIDI», que descarga el motor y los modelos.
#
# Uso, en Terminal, dentro de la carpeta del proyecto:   bash build_mac.sh
#
# Necesita las herramientas de línea de comandos de Xcode (xcode-select --install) y CMake 3.22 o posterior.
# El plugin sale universal (Apple Silicon e Intel, macOS 11). El motor solo funciona en Apple Silicon con macOS 14 o posterior.

set -euo pipefail
cd "$(dirname "$0")"

VERSION=$(sed -n 's/^project(AudioToMidi VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
BUILD=build_mac
ART="$BUILD/AudioToMidi_artefacts/Release"
STAGE="$BUILD/pkg"
OUT="dist/WAVIDI-$VERSION-macOS.pkg"
RES="$BUILD/resultados"
CASA="/Applications/Blackpanda/WAVIDI"

say() { printf '\n== %s\n' "$1"; }
fail() { printf '\nERROR: %s\n' "$1" >&2; exit 1; }

# --- Herramientas -------------------------------------------------------------------------------------------
say "Comprobando herramientas"
xcrun --find clang >/dev/null 2>&1 || fail "faltan las herramientas de Xcode. Ejecuta: xcode-select --install"
command -v cmake >/dev/null 2>&1 || fail "falta CMake. Instálalo desde https://cmake.org/download o con: brew install cmake"
[ -n "$VERSION" ] || fail "no encuentro la versión en CMakeLists.txt"
[ "$(ls docs/manual/*.pdf | wc -l)" -eq 2 ] || fail "faltan los PDF de docs/manual"
for f in oido_bateria oido_guitarra oido_piano; do [ -f modelos/$f.pt ] || fail "falta modelos/$f.pt"; done
echo "macOS $(sw_vers -productVersion), $(uname -m), $(cmake --version | head -1), WAVIDI $VERSION"

# --- Compilar -----------------------------------------------------------------------------------------------
say "Compilando"
cmake -S . -B "$BUILD" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release > "$BUILD.log" 2>&1 || { tail -40 "$BUILD.log"; fail "CMake"; }
cmake --build "$BUILD" --config Release -j "$(sysctl -n hw.ncpu)" -- -k >> "$BUILD.log" 2>&1 || { grep -E "error:|Undefined symbols|referenced from|Error " "$BUILD.log" | sort -u | head -60; fail "no compila (detalle en $BUILD.log)"; }
mkdir -p "$RES"
VST3="$ART/VST3/WAVIDI.vst3"; AU="$ART/AU/WAVIDI.component"; CLAP="$ART/CLAP/WAVIDI.clap"; APP="$ART/Standalone/WAVIDI.app"
for b in "$VST3" "$AU" "$CLAP" "$APP"; do
    [ -d "$b" ] || fail "no se ha generado $b"
    archs=$(lipo -archs "$b/Contents/MacOS/WAVIDI")
    v=$(/usr/libexec/PlistBuddy -c "Print :CFBundleShortVersionString" "$b/Contents/Info.plist")
    echo "$(basename "$b"): $archs, versión $v, $(ls "$b/Contents/Resources" | grep -c '\.pdf$') guías"
    [[ "$archs" == *arm64* && "$archs" == *x86_64* ]] || fail "$b no es universal"
    [ "$v" = "$VERSION" ] || fail "$b no es la versión $VERSION"
    [ "$(ls "$b/Contents/Resources" | grep -c '\.pdf$')" -eq 2 ] || fail "a $b le faltan las guías"
done
[ -x motor/bin/NombrarBateria ] || fail "no se ha generado motor/bin/NombrarBateria"

# --- Firma ad hoc -------------------------------------------------------------------------------------------
# Sin certificado de Apple Developer: firma ad hoc, la mínima para que los Mac con Apple Silicon carguen el plugin.
say "Firma ad hoc"
for b in "$VST3" "$AU" "$CLAP" "$APP"; do
    codesign --force --deep --sign - "$b"
    codesign --verify --deep --strict "$b" || fail "la firma de $b no es válida"
done

# --- Pruebas ------------------------------------------------------------------------------------------------
say "Pruebas"
T=$(find "$BUILD" -type f -perm -u+x -name AtmTests -not -path "*/CMakeFiles/*" | head -1)
MUESTRA="$BUILD/muestra"; rm -rf "$MUESTRA"; mkdir -p "$MUESTRA"; cp -R pruebas/muestra/cancion "$MUESTRA/"
afconvert -f WAVE -d LEI16 "$MUESTRA/cancion/escucha.flac" "$MUESTRA/cancion/escucha.wav"
JSON="$PWD/$MUESTRA/cancion/resultado.json"
FALLAN=""
prueba() {
    local n=$1; shift; mkdir -p "$RES/$n"
    if WAVIDI_SESIONES="$PWD/$RES/$n/sesiones" perl -e 'alarm shift; exec @ARGV' 400 "$T" "$@" > "$RES/$n.txt" 2>&1; then
        echo "$n: $(grep -c '^\[ok\]' "$RES/$n.txt") bien"
    else
        echo "$n: FALLA ($(grep -c '^\[ok\]' "$RES/$n.txt") bien)"; grep '^\[FALLO\]' "$RES/$n.txt" | cut -c1-300 || true; tail -3 "$RES/$n.txt" | cut -c1-300
        FALLAN="$FALLAN $n"
    fi
}
prueba controles controles "$PWD/$RES/controles" "$JSON"
for n in ventana gestos falta avisos oir; do prueba $n flujo "$PWD/$RES/$n" $n "$JSON"; done
WAVIDI_HOME=/no/existe prueba fallo flujo "$PWD/$RES/fallo" fallo "$PWD/pruebas/muestra/cancion.wav"
if [ -n "$FALLAN" ]; then
    [ "${SEGUIR:-0}" = 1 ] || fail "han fallado pruebas:$FALLAN (detalle en $RES)"
    echo "AVISO: han fallado pruebas:$FALLAN"
fi

# --- auval: el validador de Apple para Audio Units ------------------------------------------------------------
# Solo encuentra el AU instalado: se copia un momento y se quita después (si ya había uno, se guarda y se devuelve).
say "auval (validador de Audio Units de Apple)"
USER_AU="$HOME/Library/Audio/Plug-Ins/Components/WAVIDI.component"
mkdir -p "$(dirname "$USER_AU")"
ANTES=""
if [ -e "$USER_AU" ]; then ANTES="$BUILD/WAVIDI.component.antes"; rm -rf "$ANTES"; mv "$USER_AU" "$ANTES"; fi
ditto "$AU" "$USER_AU"
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 2
if auval -v aufx Atmd Bpnd > "$RES/auval.txt" 2>&1; then AUVAL=pasa; else AUVAL=FALLA; fi
rm -rf "$USER_AU"
if [ -n "$ANTES" ]; then mv "$ANTES" "$USER_AU"; fi
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "auval: $AUVAL ($(grep -E "AU VALIDATION (SUCCEEDED|FAILED)" "$RES/auval.txt" | head -1))"
[ "$AUVAL" = pasa ] || { tail -30 "$RES/auval.txt"; fail "auval no da por bueno el AU"; }

# --- Paquete ------------------------------------------------------------------------------------------------
# VST3 y CLAP en la subcarpeta Blackpanda, como en Windows. El AU va suelto: macOS no busca Audio Units en subcarpetas.
say "Creando el instalador"
rm -rf "$STAGE"
mkdir -p "$STAGE/vst3/Library/Audio/Plug-Ins/VST3/Blackpanda" "$STAGE/au/Library/Audio/Plug-Ins/Components" \
         "$STAGE/clap/Library/Audio/Plug-Ins/CLAP/Blackpanda" "$STAGE/app$CASA/Manual" "$STAGE/app$CASA/Motor/motor" \
         "$STAGE/app$CASA/Motor/modelos" "$STAGE/scripts" "$STAGE/components" "$STAGE/resources"
ditto "$VST3" "$STAGE/vst3/Library/Audio/Plug-Ins/VST3/Blackpanda/WAVIDI.vst3"
ditto "$AU" "$STAGE/au/Library/Audio/Plug-Ins/Components/WAVIDI.component"
ditto "$CLAP" "$STAGE/clap/Library/Audio/Plug-Ins/CLAP/Blackpanda/WAVIDI.clap"
A="$STAGE/app$CASA"
ditto "$APP" "$A/WAVIDI.app"
cp docs/manual/*.pdf "$A/Manual/"
cp LICENCIAS_TERCEROS.md "$A/Licencias.txt"
mkdir -p "$A/MASTER LINK" "$STAGE/scripts_app"
L=herramientas_instalador/master_link
cp "$L/MASTER LINK.amxd" "$L/LEEME.txt" "$A/MASTER LINK/"
touch -t "$(tr -d ' :\r\n-' < "$L/fecha.txt" | cut -c1-12)" "$A/MASTER LINK/MASTER LINK.amxd"   # su fecha: no sustituye a uno más nuevo
cp "$L/postinstall_mac.sh" "$STAGE/scripts_app/master_link"
printf '#!/bin/sh\n"$(dirname "$0")/master_link" "%s/MASTER LINK/MASTER LINK.amxd"\nexit 0\n' "$CASA" > "$STAGE/scripts_app/postinstall"
chmod +x "$STAGE/scripts_app/"*
cp herramientas_mac/preparar.sh "$A/Preparar WAVIDI.command"
cp herramientas_mac/requisitos.txt herramientas_mac/requisitos_yourmt3.txt "$A/Motor/"
cp motor/convertir.py motor/yourmt3.py motor/preparar_yourmt3.py "$A/Motor/motor/"
mkdir -p "$A/Motor/motor/atm" "$A/Motor/motor/bin"
cp motor/atm/*.py "$A/Motor/motor/atm/"
cp motor/bin/NombrarBateria "$A/Motor/motor/bin/"
codesign --force --sign - "$A/Motor/motor/bin/NombrarBateria"
cp modelos/oido_bateria.pt modelos/oido_guitarra.pt modelos/oido_piano.pt "$A/Motor/modelos/"
cat > "$A/Desinstalar WAVIDI.command" <<'EOF'
#!/bin/bash
# Quita WAVIDI de este Mac. Las conversiones, en Documentos/Blackpanda/WAVIDI, no se tocan.
echo "Se van a borrar WAVIDI (VST3, AU, CLAP y programa), su motor y sus modelos. Tus conversiones no se tocan."
read -r -p "Escribe s y pulsa Intro para seguir: " r
[ "$r" = s ] || [ "$r" = S ] || { echo "No se ha borrado nada."; exit 0; }
rm -rf "$HOME/Library/Application Support/Blackpanda/WAVIDI" "$HOME/Library/Caches/Blackpanda/WAVIDI"
rmdir "$HOME/Library/Application Support/Blackpanda" "$HOME/Library/Caches/Blackpanda" 2>/dev/null
echo "Ahora pedirá tu contraseña de administrador."
sudo rm -rf "/Library/Audio/Plug-Ins/VST3/Blackpanda/WAVIDI.vst3" "/Library/Audio/Plug-Ins/Components/WAVIDI.component" \
            "/Library/Audio/Plug-Ins/CLAP/Blackpanda/WAVIDI.clap" "/Applications/Blackpanda/WAVIDI"
sudo rmdir "/Library/Audio/Plug-Ins/VST3/Blackpanda" "/Library/Audio/Plug-Ins/CLAP/Blackpanda" "/Applications/Blackpanda" 2>/dev/null
for id in vst3 au clap app; do sudo pkgutil --forget "com.blackpanda.wavidi.$id" >/dev/null 2>&1; done
killall -9 AudioComponentRegistrar 2>/dev/null
echo "WAVIDI desinstalado."
EOF
chmod +x "$A"/*.command "$A/Motor/motor/bin/NombrarBateria"

# Un .pkg solo añade archivos: antes de poner la versión nueva se quita entera la anterior, y cualquier copia suelta.
cat > "$STAGE/scripts/preinstall" <<'EOF'
#!/bin/bash
P=/Library/Audio/Plug-Ins
rm -rf "$P/VST3/Blackpanda/WAVIDI.vst3" "$P/VST3/WAVIDI.vst3" "$P/Components/WAVIDI.component" \
       "$P/CLAP/Blackpanda/WAVIDI.clap" "$P/CLAP/WAVIDI.clap" "/Applications/Blackpanda/WAVIDI"
exit 0
EOF
cat > "$STAGE/scripts/postinstall" <<'EOF'
#!/bin/bash
killall -9 AudioComponentRegistrar 2>/dev/null
exit 0
EOF
chmod +x "$STAGE/scripts/preinstall" "$STAGE/scripts/postinstall"

# pkgbuild marca los paquetes como «reubicables»: si encuentra otro igual en el disco, instala ALLÍ. Se desactiva.
make_component() {
    local name=$1 identifier=$2 scripts=${3:-}
    local plist="$STAGE/components/$name.plist"
    pkgbuild --analyze --root "$STAGE/$name" "$plist" >/dev/null
    local i=0
    while /usr/libexec/PlistBuddy -c "Print :$i" "$plist" >/dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$plist" 2>/dev/null \
            || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$plist"
        i=$((i + 1))
    done
    if [ -n "$scripts" ]; then
        pkgbuild --root "$STAGE/$name" --component-plist "$plist" --identifier "$identifier" --version "$VERSION" \
                 --install-location / --scripts "$scripts" "$STAGE/components/$name.pkg" >/dev/null
    else
        pkgbuild --root "$STAGE/$name" --component-plist "$plist" --identifier "$identifier" --version "$VERSION" \
                 --install-location / "$STAGE/components/$name.pkg" >/dev/null
    fi
}
make_component vst3 com.blackpanda.wavidi.vst3 "$STAGE/scripts"
make_component au com.blackpanda.wavidi.au
make_component clap com.blackpanda.wavidi.clap
make_component app com.blackpanda.wavidi.app "$STAGE/scripts_app"

cat > "$STAGE/resources/bienvenida.html" <<EOF
<html><body style="font-family:-apple-system,Helvetica;font-size:13px">
<h2>WAVIDI $VERSION · Blackpanda</h2>
<p>Convierte audio en MIDI. Cierra tu DAW antes de continuar.</p>
<ul>
<li><b>VST3</b> en /Library/Audio/Plug-Ins/VST3/Blackpanda</li>
<li><b>Audio Unit</b> en /Library/Audio/Plug-Ins/Components</li>
<li><b>CLAP</b> en /Library/Audio/Plug-Ins/CLAP/Blackpanda</li>
<li>El <b>programa suelto</b>, las guías y el desinstalador en /Applications/Blackpanda/WAVIDI</li>
<li><b>MASTER LINK</b>, el dispositivo de Max for Live, en tu User Library: búscalo en el navegador de Live</li>
</ul>
<p><b>Al terminar, abre «Preparar WAVIDI»</b>, en esa última carpeta. Descarga el motor y los modelos, unos 2 GB. Sin ese paso WAVIDI se abre, pero no convierte. Hace falta un Mac con Apple Silicon y macOS 14 o posterior.</p>
</body></html>
EOF
{
    echo '<?xml version="1.0" encoding="utf-8"?>'
    echo '<installer-gui-script minSpecVersion="2">'
    echo "    <title>WAVIDI $VERSION</title>"
    cat <<'EOF'
    <welcome file="bienvenida.html"/>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
    <os-version min="11.0"/>
    <choices-outline><line choice="vst3"/><line choice="au"/><line choice="clap"/><line choice="app"/></choices-outline>
    <choice id="vst3" title="VST3" description="Para Ableton Live, Cubase, Studio One, Reaper, FL Studio…"><pkg-ref id="com.blackpanda.wavidi.vst3"/></choice>
    <choice id="au" title="Audio Unit (AU)" description="Para Logic Pro, GarageBand y Ableton Live (si usas AU)."><pkg-ref id="com.blackpanda.wavidi.au"/></choice>
    <choice id="clap" title="CLAP" description="Para Bitwig, Reaper y otros DAW con CLAP."><pkg-ref id="com.blackpanda.wavidi.clap"/></choice>
    <choice id="app" title="Programa, motor y guías" description="WAVIDI sin DAW, «Preparar WAVIDI», las guías, MASTER LINK para Ableton Live y el desinstalador." enabled="false" selected="true"><pkg-ref id="com.blackpanda.wavidi.app"/></choice>
EOF
    for id in vst3 au clap app; do echo "    <pkg-ref id=\"com.blackpanda.wavidi.$id\" version=\"$VERSION\">$id.pkg</pkg-ref>"; done
    echo '</installer-gui-script>'
} > "$STAGE/distribution.xml"
mkdir -p dist
productbuild --distribution "$STAGE/distribution.xml" --package-path "$STAGE/components" --resources "$STAGE/resources" "$OUT" >/dev/null
pkgutil --payload-files "$OUT" | grep -E "\.(vst3|component|clap|app|pdf|command|pt)$" || fail "el instalador no contiene lo esperado"

# --- Imagen de disco ----------------------------------------------------------------------------------------
say "Creando la imagen de disco"
DMG="dist/WAVIDI-$VERSION-macOS.dmg"; D="$BUILD/dmg"
rm -rf "$D" "$DMG"; mkdir -p "$D"
cp "$OUT" "$D/Instalar WAVIDI.pkg"
sed "s/@VERSION@/$VERSION/" herramientas_mac/LEEME.txt > "$D/LÉEME.txt"
cp docs/manual/*.pdf "$D/"
hdiutil create -volname "WAVIDI $VERSION" -srcfolder "$D" -fs HFS+ -format UDZO -ov "$DMG" >/dev/null
hdiutil verify "$DMG" >/dev/null 2>&1 || fail "la imagen de disco no pasa hdiutil verify"
MNT=$(mktemp -d)
hdiutil attach -nobrowse -readonly -mountpoint "$MNT" "$DMG" >/dev/null
ls -la "$MNT"
cmp -s "$OUT" "$MNT/Instalar WAVIDI.pkg" && IGUAL=1 || IGUAL=0
hdiutil detach "$MNT" >/dev/null
[ "$IGUAL" = 1 ] || fail "el .pkg dentro del .dmg no es igual al original"

say "Listo"
echo "Instalador: $OUT ($(du -h "$OUT" | cut -f1))"
echo "Imagen de disco: $DMG ($(du -h "$DMG" | cut -f1))"
