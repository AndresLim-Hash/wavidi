"""¿Queda vivo algún proceso del motor al cancelar? Imita a juce::ChildProcess::kill (TerminateProcess sobre el proceso lanzado)."""
import json, subprocess, sys, time
from pathlib import Path
R = Path(r"H:\Proyectos de IA\AudioToMidi"); T = Path(sys.argv[1])

def vivos():
    s = subprocess.run(["powershell", "-NoProfile", "-Command",
        "Get-CimInstance Win32_Process -Filter \"Name='python.exe'\" | Where-Object { $_.CommandLine -match 'AudioToMidi' } | "
        "ForEach-Object { \"$($_.ProcessId)|$($_.CommandLine)\" }"], capture_output=True, text=True).stdout
    return [l for l in s.splitlines() if "convertir.py" in l or "yourmt3.py" in l]

print("antes", vivos())
p = subprocess.Popen([str(R / "motor/venv/Scripts/python.exe"), str(R / "motor/convertir.py"), sys.argv[2], "--salida", str(T), "--modo", "otro"],
                     stdout=subprocess.DEVNULL)
for _ in range(60):
    v = vivos()
    if any("yourmt3.py" in x for x in v): break
    time.sleep(0.5)
print("en marcha", len(v)); [print("  ", x[:140]) for x in v]
t = time.time(); p.kill(); p.wait(); time.sleep(1.5)
v = vivos(); print("1,5 s tras cancelar", len(v)); [print("  ", x[:140]) for x in v]
while vivos() and time.time() - t < 60: time.sleep(1)
print("vivos al final", len(vivos()), "tras", round(time.time() - t, 1), "s")
