"""Ajuste de los umbrales de GAME: se elige con clips impares y se comprueba con los pares."""
import sys, itertools, types
sys.argv = ["x"]; import runpy
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent)); sys.path.insert(0, str(Path(__file__).parents[1] / "motor"))
import numpy as np, torch
R_ = open(Path(__file__).parent / "salida_voz.log", "w", encoding="utf-8")
src = (Path(__file__).parent / "medir.py").read_text(encoding="utf-8").replace('\nif __name__ == "__main__": main()', "\n")
M = types.ModuleType("medir"); M.__file__ = str(Path(__file__).parent / "medir.py"); exec(compile(src, M.__file__, "exec"), M.__dict__)
from inference.api import load_inference_model
from inference.slicer2 import Slicer
mod, idi = load_inference_model(M.m.MODELOS / "GAME/GAME-1.0-large/model.pt"); mod.cuda()
casos = list(M.casos_voz(40))
S = Slicer(sr=44100, threshold=-40., min_length=1000, min_interval=200, max_sil_kept=100)
def correr(x, b, n, r, l, pasos=8):
    out = []; torch.manual_seed(0)
    for tr in S.slice(x):
        w = torch.from_numpy(np.ascontiguousarray(tr["waveform"])).float().cuda()[None]; L = w.shape[1] / 44100
        if L < .05: continue
        T = lambda v: torch.tensor(v, device="cuda")
        d, p, t = mod(waveform=w, known_durations=T([[L]]), language=T([l]), t=T([i / pasos for i in range(pasos)]),
                      boundary_threshold=T(b), boundary_radius=T(r), score_threshold=T(n))
        f = 0.
        for dd, pp, tt in zip(d[0].tolist(), p[0].tolist(), t[0].tolist()):
            i, f = f, min(f + dd, L)
            if pp and f - i > .02: out.append((i + tr["offset"], f + tr["offset"], tt))
    return out
mono = [M.base.a_mono(x, 44100, 44100) for _, x, _ in casos]
def nota(ref, e): return np.mean([[M.puntuar(r, e)[k] for k in ("F", "Fc", "P", "R")] for r in ref], axis=0)
with torch.inference_mode():
    for b, n, r, l, ps in [(.2,.2,2,0,8),(.2,.2,2,0,16)]:
        v = np.array([nota(c[2], correr(x, b, n, r, l, ps)) for c, x in zip(casos, mono)])
        print(b, n, r, l, ps, "impares F/Fc/P/R", v[0::2].mean(0).round(3), "pares", v[1::2].mean(0).round(3), flush=True, file=R_)
print("entre anotadores", np.mean([M.puntuar(c[2][0], c[2][1])["F"] for c in casos]).round(3), np.mean([M.puntuar(c[2][0], c[2][1])["Fc"] for c in casos]).round(3), file=R_); R_.close()
