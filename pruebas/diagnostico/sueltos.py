"""Instrumentos sueltos grabados de verdad, a calidad completa y pasados por 16 kHz como BabySlakh; y la voz dentro de una canción.
    python sueltos.py guitarra|voz|bateria|piano -> datos/diagnostico/sueltos_X.json"""
import json, sys, time
from pathlib import Path
import numpy as np
R = Path(__file__).parents[2]; D = R / "datos/diagnostico"; sys.path[:0] = [str(R / "motor"), str(R / "pruebas")]
import torch, soxr
torch.cuda.set_per_process_memory_fraction(.4); torch.set_num_threads(3)
import medir as M
from atm import base, modelos as m
SR = 44100
def a16(x): return np.stack([soxr.resample(soxr.resample(c, SR, 16000, "VHQ"), 16000, SR, "VHQ") for c in x]).astype("float32")
def nt(p): return [[n.inicio, n.fin, n.exacto or n.tono, n.vel] for n in p.notas]
que = sys.argv[1]; sal = []
if que == "guitarra":
    fs = sorted((M.VC / "guitarset/raw_ann").glob("*.jams")); casos = []
    for f in fs[3::24]:
        casos.append((f.stem, base.cargar_audio(M.VC / "guitarset/audio_mono-mic" / (f.stem + "_mic.wav")), [(o["time"], o["time"] + o["duration"], round(o["value"])) for a in json.loads(f.read_text())["annotations"] if a["namespace"] == "note_midi" for o in a["data"]]))
    f = lambda x: m.alta_resolucion(x, SR, "guitarra")
elif que == "voz": casos, f = list(M.casos_voz(12)), lambda x: m.voz(x, SR, curva=False)
elif que == "bateria": casos, f = list(M.casos_bateria(12)), lambda x: m.bateria(x, SR)
else: casos, f = list(M.casos_piano(4)), lambda x: m.piano(x, SR)
cn = sorted((R / "datos/babyslakh_16k").iterdir())
for i, (n, x, ref) in enumerate(casos):
    d = dict(nombre=n, ref=ref, est=nt(f(x)), est16=nt(f(a16(x))))
    if que == "voz":
        b = base.cargar_audio(cn[i % 20] / "mix.wav")[:, SR * 40:]; b = np.pad(b, ((0, 0), (0, max(0, x.shape[1] - b.shape[1]))))[:, :x.shape[1]]
        r = lambda z: np.sqrt((z ** 2).mean() + 1e-12)
        y = x / r(x) + b / r(b); y = (y / np.abs(y).max() * .9).astype("float32"); s = m.separar(y); d["estmix"] = nt(f(s["vocals"]))
    sal.append(d); print(n, len(ref), len(d["est"]), len(d["est16"]), flush=True)
(D / f"sueltos_{que}.json").write_text(json.dumps(sal))
