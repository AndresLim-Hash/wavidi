"""Pianos de MAESTRO + loops reales sin piano -> separador -> lo que de verdad oirá el modelo.
Reparto de MAESTRO: train para aprender, validation para elegir, test para examinar. Los packs de loops tampoco se comparten. No usa BabySlakh.
    python fabrica.py aprender_e|elegir_e|examen_e CUANTAS [0] [cada desde]   lo mismo con los pianos de electricos.py (sf_ep2 no sale en aprender_e)
    python fabrica.py aprender|elegir|examen VECES [n] [cada desde]   -> datos/piano_separado/QUE/NOMBRE_v.npz (sep estéreo y limpia, 22 kHz int16; notas)
En una canción, al piano le sobran notas de otros: por eso siempre hay algún instrumento con tono que se cuela en su pista, el piano calla a ratos
y una de cada seis de aprender va sin piano."""
import json, re, sys, time, zlib
from pathlib import Path
import numpy as np, soundfile as sf, soxr
R = Path(__file__).parents[2]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf8")
import torch; torch.set_num_threads(2); torch.cuda.set_per_process_memory_fraction(.45)
from scipy.signal import butter, sosfilt
from atm import base, modelos as m
SP = Path.home() / "Documents/Splice/Samples/packs"; SR = 44100
que, VECES = sys.argv[1], int(sys.argv[2]); SAL = R / "datos/piano_separado" / que; ELE = que.endswith("_e"); que = que.removesuffix("_e"); SAL.mkdir(parents=True, exist_ok=True); PARTE = {"aprender": "train", "elegir": "validation", "examen": "test"}[que]
K = {"bajo": r"bass|808|sub_", "guitarra": r"guit|gtr|strum", "sinte": r"synth|pad|lead|arp|pluck", "cuerdas": r"string|violin|cello|brass|horn|flute|sax|trumpet", "bateria": r"drum|beat|top_|perc|break", "voz": r"vocal|vox"}
def loops():
    L = {k: [] for k in K}
    for p in sorted(SP.rglob("*.wav")):
        s = p.stem.lower(); tr = str(p.relative_to(SP)).lower()
        try: z = p.stat().st_size
        except OSError: continue
        if not 8e5 < z < 2e7 or re.search(r"piano|keys|rhodes|organ|wurli|chord|clav|ep_|epiano|melod|music_?loop|full|stack|one.?shot|single|foley|sfx|fx_|hit", tr): continue
        d = zlib.crc32(p.relative_to(SP).parts[0].encode()) % 10; d = "aprender" if d < 7 else "elegir" if d < 8 else "examen"
        c = [k for k, x in K.items() if re.search(x, s)]
        if d == que and len(c) == 1: L[c[0]].append(p)
    return L
MEM = {}; rms = lambda x: float(np.sqrt((x ** 2).mean() + 1e-12))
def suena(p, n, sube):
    if p not in MEM: MEM[p] = base.cargar_audio(p)[:, : SR * 25].astype(np.float32)
    x = MEM[p]; x = soxr.resample(x.T, SR * 2 ** (sube / 12), SR, "HQ").T if sube else x
    return np.tile(x, (1, n // x.shape[1] + 1))[:, :n]
def efecto(x, g):                                           # de piano de concierto a piano de canción: color, compresión, trémolo y algo de saturación
    if g.random() < .6: x = x + sosfilt(butter(1, (g.uniform(200, 1500), g.uniform(2000, 8000)), "bandpass", fs=SR, output="sos"), x).astype(np.float32) * g.uniform(-.7, 1.2)
    if g.random() < .3: x = sosfilt(butter(2, g.uniform(2500, 7000), "lowpass", fs=SR, output="sos"), x).astype(np.float32)
    if g.random() < .4: q = np.abs(x).max() + 1e-9; x = np.tanh(x / q * 10 ** (g.uniform(0, 14) / 20)).astype(np.float32)
    if g.random() < .25: t = np.arange(x.shape[1]) / SR; h, w = g.uniform(.1, .5), g.uniform(2, 7); x = (x * np.stack([1 + h * np.sin(2 * np.pi * w * t), 1 - h * np.sin(2 * np.pi * w * t)])).astype(np.float32)
    return x
def acustico(k, notas, g):
    ref = np.array(notas, float)
    x, sr = sf.read(R / f"datos/asap/{k}.wav", dtype="float32"); s = int(g.integers(-4, 5)) if que == "aprender" else 0; r = 2 ** (-s / 12)
    x = soxr.resample(np.stack([x, x], 1), sr * 2 ** (s / 12), SR, "HQ").T; ref[:, :2] *= r; ref[ref[:, 2] > 0, 2] += s; ref = ref[(ref[:, 2] < 0) | ((ref[:, 2] >= 21) & (ref[:, 2] <= 108))]
    return x, ref
def main():
    L = loops(); print({k: len(v) for k, v in L.items()}, flush=True); N = json.load(open(R / "datos/piano_separado/notas.json")); fs = [k for k in N if N[k]["parte"] == PARTE]
    T = [(k, v) for v in range(VECES) for k in fs]
    if ELE: import electricos as E; Q = [q for q in (*E.SF, *E.PROPIOS, "sf_ep1", "rhodes", "fm", "wurli") if q != "sf_ep2" or que != "aprender"]; T = [(Q[v % len(Q)], v) for v in range(VECES)]
    a = sys.argv[3:]; T = T[: int(a[0]) if a and int(a[0]) else None]; T = T[int(a[2]):: int(a[1])] if len(a) > 2 else T; t0 = time.time()
    for i, (k, v) in enumerate(T):
        sal = SAL / f"{k}_{v}.npz"; g = np.random.default_rng(zlib.crc32((que + sal.name).encode()))
        if sal.exists(): continue
        nada = que == "aprender" and not ELE and g.random() < 1 / 6
        if ELE: x, ref = E.toca(g, PARTE, k)
        else: x, ref = acustico(k, N[k]["notas"], g)
        n = x.shape[1]; x = efecto(x, g)
        x /= rms(x)
        if g.random() < .6:                                 # tramos en los que calla
            G = np.ones(n, "f4")
            for _ in range(int(g.integers(1, 4))):
                a0 = g.uniform(0, n / SR - 5); a1 = min(a0 + g.uniform(4, 18), n / SR); G[int(a0 * SR):int(a1 * SR)] = 0
                corta = (ref[:, 0] < a0) & (ref[:, 1] > a0); ref[corta, 1] = a0; ref[corta, 5] = 1; ref = ref[(ref[:, 0] < a0) | (ref[:, 0] >= a1)]
            w = np.hanning(883); x = (x * np.convolve(G, w / w.sum(), "same")).astype(np.float32); ref = ref[ref[:, 1] - ref[:, 0] > .02]
        y = 0; usa = []
        grupos = [q for q, p in (("bateria", .85), ("bajo", .8), ("voz", .35)) if g.random() < p and L[q]] + [q for q in g.permutation(["guitarra", "sinte", "cuerdas", "sinte"])[: int(g.integers(1, 4))] if L[q]]
        for q in map(str, grupos):
            p = L[q][int(g.integers(len(L[q])))]; z = suena(p, n, 0 if q == "bateria" else int(g.integers(-3, 4)))
            if rms(z) > 1e-4: y = y + z / rms(z) * 10 ** (g.uniform(-8, 0) / 20); usa.append(p.name)
        if not usa: continue
        db = g.uniform(2, 22); y = y / rms(y) * 10 ** (db / 20)
        if nada: x = x * 0; ref = ref[:0]
        e = .9 / np.abs(x + y).max(); st = m.separar(((x + y) * e).astype(np.float32))["piano"]; q16 = lambda w: np.clip(soxr.resample(w.T, SR, 22050, "HQ").T * 32767, -32768, 32767).astype(np.int16)
        err = st[:, :n] - x * e; sdr = 10 * np.log10(((x * e) ** 2).sum() / ((err ** 2).sum() + 1e-9) + 1e-9)
        np.savez(sal, sep=q16(st[:, :n]), limpia=q16((x * e).astype(np.float32)).mean(0).astype(np.int16), notas=ref.astype(np.float32), usa=np.array(usa), db=db, sdr=sdr)
        if i < 3 or i % 10 == 0: print(i, len(T), f"{time.time() - t0:.0f} s", sal.name, usa, f"acompañamiento +{db:.0f} dB, SDR {sdr:.1f}", flush=True)
    print("hecho", len(list(SAL.glob("*.npz"))), flush=True)
main()
