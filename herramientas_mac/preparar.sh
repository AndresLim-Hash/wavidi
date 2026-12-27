#!/bin/bash
# Prepara el motor de WAVIDI en este Mac: descarga Python, sus librerías y los modelos desde los sitios de sus autores,
# comprueba que cada archivo es el que tiene que ser y lo deja todo en ~/Library/Application Support/Blackpanda/WAVIDI.
# No pide contraseña ni toca nada más. Si se corta, vuelve a abrirlo: sigue donde se quedó.
set -Eeuo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
ORIGEN="${WAVIDI_ORIGEN:-$AQUI/Motor}"
DESTINO="${WAVIDI_DESTINO:-$HOME/Library/Application Support/Blackpanda/WAVIDI}"
MODELOS="$DESTINO/modelos"
VENDOR="$DESTINO/vendor"
PY="$DESTINO/motor/python/bin/python3"
NOPS=mc13_256_g4_all_v7_mt3f_sqr_rms_moe_wf4_n8k2_silu_rope_rp_b36_nops

di() { printf '\n== %s\n' "$1"; }
falla() { printf '\nNo se ha podido terminar: %s\n' "$1" >&2; exit 1; }
trap 'falla "ha fallado un paso (línea $LINENO). Comprueba la conexión y el espacio libre, y vuelve a abrir «Preparar WAVIDI»."' ERR

[ "$(sysctl -n hw.optional.arm64 2>/dev/null || echo 0)" = 1 ] || falla "el motor solo funciona en Mac con Apple Silicon (M1 o posterior). PyTorch ya no se publica para Mac con Intel."
[ "$(sw_vers -productVersion | cut -d. -f1)" -ge 14 ] || falla "hace falta macOS 14 o posterior."
[ -f "$ORIGEN/motor/convertir.py" ] || falla "no encuentro los archivos de WAVIDI en $ORIGEN. Vuelve a pasar el instalador."
mkdir -p "$DESTINO/descargas" "$DESTINO/motor" "$MODELOS" "$VENDOR"
libre=$(df -g "$DESTINO" | awk 'NR==2 {print $4}')
[ -x "$PY" ] || [ "$libre" -ge 8 ] || falla "hacen falta 8 GB libres y quedan $libre."

# Mientras no esté todo, el plugin no debe dar el motor por bueno: convertir.py se pone lo último.
rm -f "$DESTINO/motor/convertir.py"

huella() { shasum -a 256 "$1" | cut -d' ' -f1; }
# bajar <dirección> <archivo> <huella>
bajar() {
    local url=$1 f=$2 h=$3
    if [ -f "$f" ] && [ "$(huella "$f")" = "$h" ]; then echo "  ya está: $(basename "$f")"; return; fi
    mkdir -p "$(dirname "$f")"
    echo "  $(basename "$f")"
    curl -fL --retry 5 --retry-delay 3 --connect-timeout 30 -C - --progress-bar -o "$f.parte" "$url" \
        || { rm -f "$f.parte"; curl -fL --retry 5 --retry-delay 3 --connect-timeout 30 --progress-bar -o "$f.parte" "$url"; }
    [ "$(huella "$f.parte")" = "$h" ] || { rm -f "$f.parte"; falla "$(basename "$f") no ha llegado bien o ha cambiado en su origen."; }
    mv "$f.parte" "$f"
}
# codigo <carpeta> <repositorio> <commit>
codigo() {
    local d="$VENDOR/$1"
    if [ "$(cat "$d/.commit" 2>/dev/null || true)" = "$3" ]; then echo "  ya está: $1"; return; fi
    echo "  $1"
    rm -rf "${VENDOR:?}/$1" "$DESTINO/descargas/$1.tar.gz"
    curl -fsSL --retry 5 --retry-delay 3 -o "$DESTINO/descargas/$1.tar.gz" "https://codeload.github.com/$2/tar.gz/$3"
    mkdir -p "$d"
    tar -xzf "$DESTINO/descargas/$1.tar.gz" -C "$d" --strip-components 1
    echo "$3" > "$d/.commit"
    rm -f "$DESTINO/descargas/$1.tar.gz"
}

di "1 de 5 · Python"
PAQUETE=cpython-3.12.16+20261215-aarch64-apple-darwin-install_only_stripped.tar.gz
if ! "$PY" -c 'import sys; assert sys.version_info[:3] == (3, 12, 16)' 2>/dev/null; then
    bajar "https://github.com/astral-sh/python-build-standalone/releases/download/20261215/${PAQUETE/+/%2B}" "$DESTINO/descargas/$PAQUETE" \
          608715a9847420a9928bdf8d2fb8138b85fdd688880a5f957c25513160597255
    rm -rf "${DESTINO:?}/motor/python"
    tar -xzf "$DESTINO/descargas/$PAQUETE" -C "$DESTINO/motor"
fi
"$PY" --version

di "2 de 5 · Librerías (unos 400 MB)"
export PIP_DISABLE_PIP_VERSION_CHECK=1 PIP_NO_INPUT=1 PYTHONNOUSERSITE=1 PYTHONDONTWRITEBYTECODE=1
unset PYTHONPATH PYTHONHOME PIP_REQUIRE_VIRTUALENV PIP_TARGET PIP_USER || true
export PIP_CONFIG_FILE=/dev/null
"$PY" -m pip install -q --no-deps --cache-dir "$DESTINO/descargas/pip" -r "$ORIGEN/requisitos.txt"
if ! cmp -s "$ORIGEN/requisitos_yourmt3.txt" "$DESTINO/motor/libs_yourmt3/.requisitos"; then
    rm -rf "${DESTINO:?}/motor/libs_yourmt3"
    "$PY" -m pip install -q --no-deps --cache-dir "$DESTINO/descargas/pip" --target "$DESTINO/motor/libs_yourmt3" -r "$ORIGEN/requisitos_yourmt3.txt"
    cp "$ORIGEN/requisitos_yourmt3.txt" "$DESTINO/motor/libs_yourmt3/.requisitos"
fi

di "3 de 5 · Código de los modelos"
codigo ADTOF-pytorch xavriley/ADTOF-pytorch 85c192e78f716ea0b111cc8a5ee4a8f6a3a4f8a9
codigo GAME openvpi/GAME 69ba01ded0ddda5495e51ba373685f1be1a67ea2
codigo beat_this CPJKU/beat_this b95c8ab0c58c2d9fcfd40508ae8dffbc05ac4f5c
codigo bs-roformer-infer openmirlab/bs-roformer-infer c2bbac922fc693e470d0d29e0b1fc346bf050afc
codigo piano_transcription_inference xavriley/piano_transcription_inference 7568dc7f78b625e40cf9776e2806d164006610e3

di "4 de 5 · Modelos (unos 1,6 GB)"
HF=https://huggingface.co
bajar "$HF/enerjazzer/BS-ROFO-SW-Fixed/resolve/a443a2985534b3bc815ef54a5d446c6a0390f974/BS-Rofo-SW-Fixed.ckpt" "$MODELOS/BS-Rofo-SW-Fixed.ckpt" 24e7d35ee9c64415673d3fd33e06a67cac2c103c5df6267ba1576459c775916e
bajar "$HF/enerjazzer/BS-ROFO-SW-Fixed/resolve/a443a2985534b3bc815ef54a5d446c6a0390f974/BS-Rofo-SW-Fixed.yaml" "$MODELOS/BS-Rofo-SW-Fixed.yaml" f9fada9f94e5ba2d2e4600196299459294bc5f532b314c209cc156ac63e4329b
T="$HF/xavriley/midi-transcription-models/resolve/b7bec65a2b860aca72856b0feef58b5df407b777"
bajar "$T/filobass_20000_iterations.pth" "$MODELOS/filobass_20000_iterations.pth" cbc792a1b6b6002a73ee0a433c0fe5e097ee728034fe2ea70b24bd06b5026e84
bajar "$T/filosax_25k.pth" "$MODELOS/filosax_25k.pth" 448cf2c8ea6d4b77f7435f5b9a496211ea60300c5c17fa9c754da764f75f3a6a
bajar "https://cloud.cp.jku.at/public.php/dav/files/7ik4RrBKTS273gp/final0.ckpt" "$MODELOS/beat_this-final0.ckpt" 8c328b45f59d8dd3dff219253ff6a8d6482be57d0133a29140e2febbf8eb8331
if [ ! -f "$MODELOS/GAME/.listo" ]; then
    bajar "https://github.com/openvpi/GAME/releases/download/v1.0.0/GAME-1.0-large.zip" "$DESTINO/descargas/GAME-1.0-large.zip" f45eac9fbb92b82fe67c00f29efad52954469897eb64e5bd5924a43dc5deb9b6
    rm -rf "${MODELOS:?}/GAME"; mkdir -p "$MODELOS/GAME"
    unzip -q "$DESTINO/descargas/GAME-1.0-large.zip" -d "$MODELOS/GAME"
    touch "$MODELOS/GAME/.listo"; rm -f "$DESTINO/descargas/GAME-1.0-large.zip"
fi
# YourMT3+: de su archivo original solo se sacan los pesos, sin ejecutar nada de lo que trae dentro.
Y=f74ae1d28cf937eaec84ceb2b794320e299df62fafae3125f8daa82a99afcd07
if [ ! -f "$VENDOR/YourMT3/.listo" ] || [ ! -f "$MODELOS/yourmt3-nops.safetensors" ] || [ "$(huella "$MODELOS/yourmt3-nops.safetensors")" != "$Y" ]; then
    echo "  YourMT3+"
    REV=5e66c1ea173a8186e0d20432b841d3180cc015b5
    HF_HUB_DISABLE_TELEMETRY=1 "$PY" - "$VENDOR/YourMT3" $REV <<'EOF'
import sys
from huggingface_hub import snapshot_download
snapshot_download("mimbres/YourMT3", repo_type="space", revision=sys.argv[2], local_dir=sys.argv[1], token=False,
                  allow_patterns=["*.py", "README.md", "amt/src/**"])
EOF
    CK="$VENDOR/YourMT3/amt/logs/2024/$NOPS/checkpoints/last.ckpt"
    bajar "$HF/spaces/mimbres/YourMT3/resolve/$REV/amt/logs/2024/$NOPS/checkpoints/last.ckpt" "$CK" ae38e415c79efd5592dcb9b658cdb99ddb11d4c4e1eaa364cab04a052473fc25
    mkdir -p "$DESTINO/motor"; cp "$ORIGEN/motor/preparar_yourmt3.py" "$DESTINO/motor/"
    "$PY" -W ignore "$DESTINO/motor/preparar_yourmt3.py"
    [ "$(huella "$MODELOS/yourmt3-nops.safetensors")" = "$Y" ] || falla "los pesos de YourMT3+ no han salido como debían."
    : > "$CK"      # el programa solo mira que exista
    touch "$VENDOR/YourMT3/.listo"
fi

di "5 de 5 · WAVIDI"
rm -rf "${DESTINO:?}/motor/atm" "${DESTINO:?}/motor/bin"
cp -R "$ORIGEN/motor/atm" "$ORIGEN/motor/bin" "$DESTINO/motor/"
cp "$ORIGEN/motor/yourmt3.py" "$DESTINO/motor/"
cp "$ORIGEN/modelos/oido_bateria.pt" "$ORIGEN/modelos/oido_guitarra.pt" "$ORIGEN/modelos/oido_piano.pt" "$MODELOS/"
rm -f "$MODELOS/guitar-gaps.pth"      # el de la 1.0.0
chmod +x "$DESTINO/motor/bin/NombrarBateria"
"$PY" -W ignore -c 'import torch, torchaudio, librosa, transkun, torchcrepe, lightning, soundfile, imageio_ffmpeg; print("PyTorch", torch.__version__)'
unset PYTHONDONTWRITEBYTECODE
"$PY" -m compileall -qq "$DESTINO/motor/atm" "$DESTINO/motor/yourmt3.py" >/dev/null 2>&1 || true
cp "$ORIGEN/motor/convertir.py" "$DESTINO/motor/convertir.py.parte" && mv "$DESTINO/motor/convertir.py.parte" "$DESTINO/motor/convertir.py"
rm -rf "${DESTINO:?}/descargas"
trap - ERR
printf '\nListo. WAVIDI ya puede convertir. Ocupa %s en %s\n' "$(du -sh "$DESTINO" | cut -f1)" "$DESTINO"
