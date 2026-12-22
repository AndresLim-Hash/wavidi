"""Guarda el stem «other» separado de mezclas: canciones de BabySlakh y piezas inéditas + batería, bajo y guitarra."""
import sys, json, yaml
from pathlib import Path
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor"))
import numpy as np, soxr
from atm import base, modelos as m
O, D = Path(sys.argv[1]), Path(sys.argv[2]); ref = json.load(open(O / "refo.json")); out = {}
B = sorted((R / "datos/babyslakh_16k").iterdir())
def guarda(n, x, r): np.save(D / f"{n}.npy", base.a_mono(m.separar(x)["other"], 44100, 16000)); out[n] = r; print(n, flush=True)
for k in ("01", "02", "04", "06", "08", "09"): guarda("slakh_" + k, base.cargar_audio(B[int(k) - 1] / "mix.wav")[:, 44100 * 40:44100 * 70], ref["slakh_" + k])
for j, k in enumerate(["sint_00", "sint_01", "sint_02", "sint_03", "sint_04", "sint_05", "sibe_01", "sibe_03", "bach_05", "bach_07"]):
    d = B[10 + j]; st = yaml.safe_load((d / "metadata.yaml").read_text())["stems"]; f = 0
    for s, i in st.items():
        w = d / f"stems/{s}.wav"
        if i["inst_class"] in ("Bass", "Drums", "Guitar") and w.exists(): f = f + base.cargar_audio(w)[:, 44100 * 40:44100 * 70]
    y = soxr.resample(np.load(O / f"{k}.npy"), 16000, 44100, "VHQ").astype(np.float32); n = min(len(y), f.shape[1]); y, f = y[:n], f[:, :n]
    x = f / (f.std() + 1e-9) * .08 + y / y.std() * .05   # el fondo suena 4 dB más fuerte
    guarda("nuev_" + k[:2] + k[-2:], (x / max(1, abs(x).max())).astype(np.float32), ref[k])
json.dump(out, open(D / "refo.json", "w"))
