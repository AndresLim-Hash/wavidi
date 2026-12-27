"""Examina pesos de piano por el mismo camino que el motor (atm.modelos.piano).
    python examina.py puro [n] [PESOS]            los tramos de MAESTRO tal cual: comprueba que los MIDI cuadran
    python examina.py elegir|examen PESOS|actual  las mezclas de fabrica.py, separadas y limpias"""
import json, sys, time
from pathlib import Path
import numpy as np, soundfile as sf
R = Path(__file__).parents[2]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf8")
import torch; torch.cuda.set_per_process_memory_fraction(.45)
from mir_eval.transcription import match_notes
from atm import modelos as m
D = R / "datos/piano_separado"; hz = lambda p: 440 * 2 ** ((np.asarray(p, float) - 69) / 12)
def cuenta(ref, est):                                       # ataque a 50 ms y tono exacto
    if not len(ref) or not len(est): return np.array([0, len(ref), len(est)], float)
    a, b = (np.array([(o, max(f, o + .01)) for o, f, *_ in q], float) for q in (ref, est))
    return np.array([len(match_notes(a, hz([q[2] for q in ref]), b, hz([q[2] for q in est]), onset_tolerance=.05, pitch_tolerance=50, offset_ratio=None)), len(ref), len(est)], float)
def f1(c): return 2 * c[0] / max(c[1] + c[2], 1)
CARGA = torch.load
def pon(pesos):                                             # el motor carga «2.0.pt»: aquí, los que se digan
    torch.load = CARGA if pesos == "actual" else lambda p, **k: CARGA(pesos if str(p).endswith("2.0.pt") else p, **k)
def oye(x, sr): return [(q.inicio, q.fin, q.tono) for q in m.piano(x, sr).notas]
def refs(n): return [q for q in n if q[2] > 0 and q[4]]
if __name__ == "__main__":
    que, s, t0 = sys.argv[1], {}, time.time()
    if que == "puro":
        N = json.load(open(D / "notas.json"))
        if len(sys.argv) > 3: pon(sys.argv[3]); N = {k: v for k, v in N.items() if v["parte"] != "train"}   # con pesos nuevos, solo lo que no han visto
        for k in list(N)[: int(sys.argv[2]) if len(sys.argv) > 2 else None]:
            x, sr = sf.read(R / f"datos/asap/{k}.wav", dtype="float32"); c = cuenta(refs(N[k]["notas"]), oye(np.stack([x, x]), sr)); s.setdefault(N[k]["parte"], []).append(c)
            if f1(c) < .9: print(k, N[k]["parte"], f"{f1(c):.3f}", flush=True)
    else:
        pon(sys.argv[2])
        for f in sorted((D / que).glob("*.npz")):
            z = np.load(f)
            for k in ("sep", "limpia"):
                x = z[k].astype(np.float32) / 32768; x = x if x.ndim == 2 else np.stack([x, x]); s.setdefault(k, []).append(cuenta(refs(z["notas"]), oye(x, 22050)))
    for k, v in s.items(): c = sum(v); print(k, len(v), f"F1 {f1(c):.4f} P {c[0] / c[2]:.3f} R {c[0] / c[1]:.3f} · peor {min(map(f1, v)):.3f}", f"{time.time() - t0:.0f} s")
