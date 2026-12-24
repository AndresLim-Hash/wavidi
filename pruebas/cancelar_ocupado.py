"""Cancelar cuando Windows tarda en soltar lo que el motor estaba escribiendo: no debe quedar nada en la carpeta de conversiones.

    python pruebas/cancelar_ocupado.py <carpeta de trabajo> <audio.wav> [veces]

Usa un motor de mentira: anuncia un paso y, al morir, un archivo suyo sigue cogido 250 ms. Asi se ve en segundos lo que con el
motor de verdad solo pasa a veces. No usa la tarjeta grafica.
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
MOTOR = r'''
import json, os, subprocess, sys, time
a = sys.argv; d = a[a.index("--separadas") + 1]; os.makedirs(d, exist_ok=True)
def di(**k): print(json.dumps(k), flush=True)
ayuda = """
import ctypes, sys, time
f = open(sys.argv[1], "wb"); f.write(b"x" * 80000); f.flush()
k = ctypes.windll.kernel32; h = k.OpenProcess(0x100000, False, int(sys.argv[2]))
open(sys.argv[1] + ".listo", "w").close()
k.WaitForSingleObject(h, 30000); time.sleep(0.25)
"""
f = os.path.join(d, "bateria.flac")
subprocess.Popen([sys._base_executable, "-c", ayuda, f, str(os.getpid())], creationflags=0x08000000, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
while not os.path.exists(f + ".listo"): time.sleep(0.01)
di(tipo="plan", pasos=[{"id": "guitarra", "nombre": "Guitarra", "modelo": "x"}])
di(tipo="paso", id="guitarra", estado="ahora")
time.sleep(60)
'''


def main() -> int:
    trabajo, audio, veces = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), int(sys.argv[3]) if len(sys.argv) > 3 else 8
    casa = trabajo / "motor_falso"
    (casa / "motor/venv/Scripts").mkdir(parents=True, exist_ok=True)
    for f in ("venv/Scripts/python.exe", "venv/pyvenv.cfg"):
        shutil.copy2(RAIZ / "motor" / f, casa / "motor" / f)
    (casa / "motor/convertir.py").write_text(MOTOR, encoding="utf8")
    mal = 0
    for k in range(veces):
        sesiones = trabajo / f"sesiones_{k}"
        sesiones.mkdir(exist_ok=True)
        p = subprocess.run([str(RAIZ / "build/AtmTests_artefacts/Release/AtmTests.exe"), "flujo", str(trabajo), "cancelar", str(audio)], capture_output=True, timeout=60,
                           env={**os.environ, "PASO": "guitarra", "WAVIDI_HOME": str(casa), "WAVIDI_SESIONES": str(sesiones)})
        mal += p.returncode != 0 or any(sesiones.iterdir())
    print(f"{veces} cancelaciones, {mal} dejan algo sin borrar")
    return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main())
