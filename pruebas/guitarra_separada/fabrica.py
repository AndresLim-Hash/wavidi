"""Guitarras de GuitarSet + loops reales sin guitarra -> separador -> lo que de verdad oirá el modelo.
Guitarristas 00-03 aprender (una mezcla cada una), 04 elegir, 05 examen. Los packs de loops se reparten igual, sin compartir ninguno. No usa BabySlakh.
    python fabrica.py aprender|elegir|examen [n]   -> datos/guitarra_separada/QUE/NOMBRE.npz (sep y limpia, 16 kHz int16; notas)"""
import json, re, sys, time, zlib
from pathlib import Path
import numpy as np, soxr
R = Path(__file__).parents[2]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf8")
import torch; torch.set_num_threads(2); torch.cuda.set_per_process_memory_fraction(.5)
from scipy.signal import butter, sosfilt
from atm import base, modelos as m
GS = R.parent / "VocalChief/data/guitarset"; SP = Path.home() / "Documents/Splice/Samples/packs"; SR = 44100
que = sys.argv[1]; SAL = R / "datos/guitarra_separada" / que; SAL.mkdir(parents=True, exist_ok=True)
JUG = {"aprender": ("00", "01", "02", "03"), "elegir": ("04",), "examen": ("05",)}[que]; VECES = 1
K = {"bajo": r"bass|808|sub_", "teclas": r"piano|keys|rhodes|organ|wurli|chord", "sinte": r"synth|pad|lead|arp|pluck", "cuerdas": r"string|violin|cello|brass|horn|flute|sax|trumpet", "bateria": r"drum|beat|top_|perc|break", "voz": r"vocal|vox"}
TONO = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}

def clave(s):
    c = re.findall(r"(?:^|[_\s\-])([a-gA-G])([#b]?)_?(maj|min|m|major|minor)?(?=$|[_\s\-.])", s)
    if not c: return None
    n, a, q = c[-1]; return (TONO[n.lower()] + (a == "#") - (a == "b") + (3 if q in ("min", "m", "minor") else 0)) % 12      # relativo mayor
def loops():
    L = {k: [] for k in K}
    for p in sorted(SP.rglob("*.wav")):
        s = p.stem.lower(); tr = str(p.relative_to(SP)).lower()
        try: z = p.stat().st_size
        except OSError: continue
        if not 8e5 < z < 2e7 or re.search(r"guit|gtr|strum|riff|one.?shot|single|foley|sfx|fx_|hit", tr): continue
        d = zlib.crc32(p.relative_to(SP).parts[0].encode()) % 10; d = "aprender" if d < 7 else "elegir" if d < 8 else "examen"
        c = [k for k, x in K.items() if re.search(x, s)]
        if d == que and len(c) == 1: L[c[0]].append(p)
    return L
rng = np.random.default_rng({"aprender": 1, "elegir": 2, "examen": 3}[que]); MEM = {}
rms = lambda x: float(np.sqrt((x ** 2).mean() + 1e-12))
def suena(p, n, sube):                                       # el loop entero repetido hasta n muestras, transportado `sube` semitonos
    if p not in MEM: MEM[p] = base.cargar_audio(p)[:, : SR * 25].astype(np.float32)
    x = MEM[p]; x = soxr.resample(x.T, SR * 2 ** (sube / 12), SR, "HQ").T if sube else x
    return np.tile(x, (1, n // x.shape[1] + 1))[:, :n]
def efecto(x):                                               # GuitarSet es acústica: a veces, algo de ampli
    if rng.random() < .5:
        g = 10 ** (rng.uniform(0, 26) / 20); y = np.tanh(x / (np.abs(x).max() + 1e-9) * g); y = sosfilt(butter(2, (rng.uniform(70, 160), rng.uniform(3500, 7500)), "bandpass", fs=SR, output="sos"), y); x = y.astype(np.float32)
    elif rng.random() < .5: x = x + sosfilt(butter(1, (rng.uniform(200, 1500), rng.uniform(2000, 8000)), "bandpass", fs=SR, output="sos"), x).astype(np.float32) * rng.uniform(-.6, 1.2)
    return x
def main():
    L = loops(); print({k: len(v) for k, v in L.items()}, flush=True); fs = [f for f in sorted((GS / "raw_ann").glob("*.jams")) if f.stem[:2] in JUG]
    T = [(f, v) for v in range(VECES) for f in fs][: int(sys.argv[2]) if len(sys.argv) > 2 else None]; t0 = time.time()
    for i, (f, v) in enumerate(T):
        sal = SAL / f"{f.stem}_{v}.npz"; g = np.random.default_rng(zlib.crc32(sal.name.encode())); globals()["rng"] = g
        if sal.exists(): continue
        ref = [(o["time"], o["time"] + o["duration"], round(o["value"])) for a in json.loads(f.read_text())["annotations"] if a["namespace"] == "note_midi" for o in a["data"]]
        x = base.cargar_audio(GS / "audio_mono-mic" / (f.stem + "_mic.wav")).astype(np.float32); s = int(g.integers(-3, 4)) if que == "aprender" else 0
        if s: x = soxr.resample(x.T, SR * 2 ** (s / 12), SR, "HQ").T; r = 2 ** (-s / 12); ref = [(a * r, b * r, p + s) for a, b, p in ref]
        n = x.shape[1]; x = efecto(x); x /= rms(x); c = re.search(r"-([A-G][#b]?)_", f.stem).group(1); tg = (TONO[c[0].lower()] + (c[1:] == "#") - (c[1:] == "b") + s) % 12
        grupos = [k for k, p in (("bateria", .85), ("bajo", .85), ("teclas", .8), ("sinte", .7), ("cuerdas", .3), ("voz", .35)) if g.random() < p and L[k]] or ["bajo", "teclas"]; y = 0; usa = []
        for k in grupos:
            p = L[k][int(g.integers(len(L[k])))]; q = clave(p.stem); d = 0 if k == "bateria" or q is None else (tg - q + 6) % 12 - 6
            z = suena(p, n, d)
            if rms(z) > 1e-4: y = y + z / rms(z) * 10 ** (g.uniform(-8, 0) / 20); usa.append(p.name)
        if not usa: continue
        y = y / rms(y) * 10 ** (g.uniform(8, 28) / 20); e = .9 / np.abs(x + y).max(); st = m.separar(((x + y) * e).astype(np.float32))["guitar"]
        z = lambda w: np.clip(base.a_mono(w, SR, 16000) * 32767, -32768, 32767).astype(np.int16)
        np.savez(sal, sep=z(st), limpia=z((x * e).astype(np.float32)), notas=np.array(ref, np.float32), usa=np.array(usa))
        if i < 3 or i % 20 == 0: print(i, len(T), f"{time.time() - t0:.0f} s", sal.name, usa, f"rms sep/limpia {rms(st) / rms(x * e):.2f}", flush=True)
    print("hecho", len(list(SAL.glob("*.npz"))), flush=True)
main()
