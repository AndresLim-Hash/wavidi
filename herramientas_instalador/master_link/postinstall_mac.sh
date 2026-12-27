#!/bin/sh
# MASTER LINK: del plugin a la User Library de quien tiene la sesión abierta, donde lo enseña el navegador de Live.
# Copia de MasterLink/instalador. No sustituye a uno más nuevo: lo comparten varios plugins. Sin probar en un Mac.
SRC="$1"
U="$(stat -f%Su /dev/console 2>/dev/null)"
if [ -z "$U" ] || [ "$U" = "root" ]; then U="${SUDO_USER:-}"; fi
if [ -z "$U" ] || [ "$U" = "root" ] || [ ! -f "$SRC" ]; then exit 0; fi
H="$(dscl . -read "/Users/$U" NFSHomeDirectory 2>/dev/null | awk '{print $2}')"
[ -d "$H" ] || H="/Users/$U"
LIB=""
CFG="$(ls -t "$H"/Library/Preferences/Ableton/Live*/Library.cfg 2>/dev/null | head -1)"
if [ -n "$CFG" ]; then
    LIB="$(awk '/<UserLibrary>/ { f = 1 } f && /ProjectPath Value="/ { sub(/.*ProjectPath Value="/, ""); sub(/".*/, ""); print; exit }' "$CFG")"
fi
if [ -z "$LIB" ] || [ ! -d "$LIB" ]; then LIB="$H/Music/Ableton/User Library"; fi
D="$LIB/Presets/MIDI Effects/Max MIDI Effect"
if [ -f "$D/MASTER LINK.amxd" ] && [ "$D/MASTER LINK.amxd" -nt "$SRC" ]; then exit 0; fi
sudo -u "$U" mkdir -p "$D" && sudo -u "$U" cp -pf "$SRC" "$D/" && echo "MASTER LINK -> $D"
exit 0
