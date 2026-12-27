"""Examina pesos de guitarra con el motor tal cual (consenso incluido).   python examina.py elegir|examen PESOS|actual [n] [rapido]"""
import sys
from pathlib import Path
import numpy as np
R = Path(__file__).parents[2]; sys.path.insert(0, str(R / "motor"))
import torch
from mir_eval.transcription import match_notes
from atm import modelos as m
D = R / "datos/guitarra_separada"; hz = lambda p: 440 * 2 ** ((np.asarray(p, float) - 69) / 12)
def cuenta(ref, est):
    if not len(ref) or not len(est): return np.array([0, len(ref), len(est)], float)
    a, b = (np.array([(o, max(f, o + .01)) for o, f, *_ in q], float) for q in (ref, est))
    return np.array([len(match_notes(a, hz([q[2] for q in ref]), b, hz([q[2] for q in est]), onset_tolerance=.05, pitch_tolerance=50, offset_ratio=None)), len(ref), len(est)], float)
def f1(c): return 2 * c[0] / max(c[1] + c[2], 1)
def pon(pesos): m._AR["guitarra"] = (str(Path(pesos).resolve()) if pesos != "actual" else "guitar-gaps.pth", "Guitarra", 25); m._LISTON["guitarra"] = 0.3      # el de la 1.0.0; el afinado va a 0,6
def nota(que, pesos, n=None, consenso=None):
    pon(pesos); s = {}
    for f in sorted((D / que).glob("*.npz"))[:n]:
        z = np.load(f)
        for k in ("limpia", "sep"):
            x = z[k].astype(np.float32) / 32768; p = m.alta_resolucion(np.stack([x, x]), 16000, "guitarra", consenso=consenso)
            c = cuenta(z["notas"], [(q.inicio, q.fin, q.tono) for q in p.notas]); s.setdefault(k, {})[f.stem] = c
    return s
if __name__ == "__main__":
    n = int(sys.argv[3]) if len(sys.argv) > 3 else None; s = nota(sys.argv[1], sys.argv[2], n, False if "rapido" in sys.argv else None)
    for k, v in s.items(): c = sum(v.values()); print(k, len(v), f"F1 {f1(c):.4f} precision {c[0] / c[2]:.3f} recuerdo {c[0] / c[1]:.3f}")
