"""Genera 10 piezas de sintetizador inéditas (30 s) con sus notas exactas: pad, órgano, arpegio y solista."""
import json, sys
from pathlib import Path
import numpy as np
from scipy.signal import butter, sosfilt, fftconvolve
D = Path(sys.argv[1]); SR = 16000; N = SR * 30; ref = {}
def osc(tipo, f, t, g):
    if tipo == "organo": return sum(a * np.sin(2*np.pi*f*h*t) for h, a in ((1, 1), (2, .6), (3, .35), (4, .3), (6, .15)) if f*h < 7500)
    y = 0
    for d in (-.006, 0, .007):   # tres osciladores desafinados
        ph = g.random() * 6.28; H = np.arange(1, int(7500 / f) + 1); H = H[::2] if tipo == "cuadrada" else H
        y = y + sum(np.sin(2*np.pi*f*(1+d)*h*t + ph*h) / h for h in H[:40])
    return y / 3
for k in range(10):
    g = np.random.default_rng(100 + k); mezcla = np.zeros(N + SR); notas = []
    bpm = g.uniform(75, 135); neg = 60 / bpm; ton = g.integers(0, 12); esc = [0, 2, 4, 5, 7, 9, 11] if g.random() < .5 else [0, 2, 3, 5, 7, 8, 10]
    gr = lambda i: esc[i % 7] + 12 * (i // 7)
    pad = ["sierra", "organo", "cuadrada"][k % 3]; ata = {"organo": .008}.get(pad, g.uniform(.02, .15)); capas = []
    acordes = g.integers(0, 7, 4)
    for c in range(int(30 / (4 * neg)) + 1):
        r = acordes[c % 4]
        for j in (0, 2, 4, 6)[:g.integers(3, 5)]: capas.append((c*4*neg, 3.8*neg, 48 + ton + gr(r + j), pad, ata, .25, 1800))
        if k % 2:
            for q in range(8): capas.append(((c*4 + q/2)*neg, .4*neg, 60 + ton + gr(r + [0, 2, 4, 7][q % 4]), "cuadrada", .004, .2, 3500))
        else:
            t = 0.
            while t < 4:
                d = g.choice([.5, 1, 1.5])
                if g.random() < .8: capas.append(((c*4 + t)*neg, min(d, 4-t)*.9*neg, 72 + ton % 7 + gr(int(g.integers(0, 7))), "sierra", .01, .22, 4000))
                t += d
    for a, d, p, tipo, at, v, fc in capas:
        if a > 29: continue
        t = np.arange(int((d + .15) * SR)) / SR; env = np.minimum(1, t / at) * np.clip((d + .12 - t) / .12, 0, 1); y = osc(tipo, 440 * 2 ** ((p - 69) / 12), t, g) * env * v
        y = sosfilt(butter(2, fc, fs=SR, output="sos"), y); i = int(a * SR); m = min(len(y), len(mezcla) - i); mezcla[i:i+m] += y[:m]; notas.append((float(a), float(min(a + d, 30)), int(p)))
    ir = g.standard_normal(SR) * np.exp(-np.arange(SR) / SR * 6) ; ir /= np.sqrt((ir**2).sum())
    x = mezcla + .2 * fftconvolve(mezcla, ir)[:len(mezcla)]; x = x[:N]; np.save(D / f"sint_{k:02}.npy", (x / abs(x).max() * .5).astype(np.float32)); ref[f"sint_{k:02}"] = notas
for f in ("ref.json", "refo.json"):
    r = json.load(open(D / f)); r.update(ref); json.dump(r, open(D / f, "w"))
print({k: len(v) for k, v in ref.items()})
