"""Pasa las canciones de BabySlakh (60 s) por el motor de verdad: la mezcla entera y cada familia ya aislada.
    python convierte.py resto de      (reparte las canciones entre procesos) -> datos/diagnostico/TrackNN.json"""
import json, sys, time
from pathlib import Path
import numpy as np, soundfile as sf
R = Path(__file__).parents[2]; D = R / "datos/diagnostico"; S = R / "datos/babyslakh_16k"; sys.path.insert(0, str(R / "motor"))
sys.stdout.reconfigure(encoding="utf8")
import torch, soxr
torch.cuda.set_per_process_memory_fraction(.75); torch.set_num_threads(3)
import convertir as C
from atm import modelos as m
DESDE, LARGO, SR = 40, 60, 44100
QUE = {"Piano": "piano", "Guitar": "guitar", "Bass": "bass", "Drums": "drums"}
A = {"vocals": "voz", "piano": "piano", "guitar": "guitarra", "bass": "bajo", "drums": "bateria", "other": "otro"}
refs = json.loads((D / "refs_crudas.json").read_text())

def lee(p):
    x, sr = sf.read(p, dtype="float32", start=DESDE * 16000, frames=LARGO * 16000)
    x = x if x.ndim == 1 else x.mean(1); x = np.pad(x, (0, LARGO * 16000 - len(x)))
    y = soxr.resample(x, 16000, SR, "VHQ").astype(np.float32); return np.stack([y, y])
def pistas(ps): return [dict(nombre=p.nombre, bateria=p.bateria, notas=[[round(n.inicio, 4), round(n.fin, 4), n.tono, n.vel] for n in p.notas]) for p in ps]
def sisdr(e, r):
    e, r = e.mean(0), r.mean(0); a = (e @ r) / (r @ r + 1e-9); return float(10 * np.log10(((a * r) ** 2).sum() / (((e - a * r) ** 2).sum() + 1e-9) + 1e-9))

def cancion(n):
    sal = D / f"{n}.json"
    if sal.exists(): return
    t = time.time(); mix = lee(S / n / "mix.wav"); mia = [r for r in refs if r["cancion"] == n]; limpio = {}
    for r in mia:
        k = QUE.get(r["clase"], "other"); x = lee(S / n / f"stems/{r['pista']}.wav"); limpio[k] = limpio.get(k, 0) + x
    suma = sum(limpio.values()); g = float((mix * suma).sum() / (suma ** 2).sum()); limpio = {k: v * g for k, v in limpio.items()}
    resto = float(((mix - g * suma) ** 2).mean() / (mix ** 2).mean())
    st = m.separar(mix); en = {k: float((v ** 2).mean()) for k, v in st.items()}; tot = sum(en.values())
    d = dict(resto_mezcla=resto, energia={k: v / tot for k, v in en.items()}, sdr={k: sisdr(st[k], v) for k, v in limpio.items()}, energia_real={k: float((v ** 2).mean()) / tot for k, v in limpio.items()})
    m_sep, m.separar = m.separar, lambda *a, **k: st           # la misma separacion, sin repetirla
    d["modo"], ps = C.transcribir(mix, SR, "cancion", None, lambda *a: None); d["cancion"] = pistas(ps); m.separar = m_sep
    d["limpio"] = {k: pistas(C.transcribir(v, SR, A[k], None, lambda *a: None)[1]) for k, v in limpio.items()}
    d["s"] = time.time() - t; sal.write_text(json.dumps(d)); print(n, f"{d['s']:.0f} s resto {resto:.3f}", {k: round(v, 1) for k, v in d["sdr"].items()}, [(p["nombre"], len(p["notas"])) for p in d["cancion"]], file=C._protocolo, flush=True)

if __name__ == "__main__":
    a, b = int(sys.argv[1]), int(sys.argv[2])
    for n in sorted({r["cancion"] for r in refs})[a::b][: int(sys.argv[3]) if len(sys.argv) > 3 else None]: cancion(n)
