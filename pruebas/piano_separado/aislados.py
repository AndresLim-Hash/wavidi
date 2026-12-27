"""El piano de BabySlakh sin nada más (el caso «es un piano solo», con pianos que no son de concierto).   python aislados.py NOMBRE"""
import sys, json
sys.path.insert(0, str(__import__("pathlib").Path(__file__).parents[1] / "diagnostico")); v = sys.argv[1]; sys.argv = sys.argv[:1] + ["1", "0"]
from convierte import *; sys.argv = ["x"]
from analiza import carga, par, f1, sin_dobles
P = lambda *a: print(*a, file=C._protocolo, flush=True); carga_ = torch.load; w = R / f"datos/piano_separado/pesos_{v}.pt"
torch.load = lambda p, **k: carga_(w if str(p).endswith("2.0.pt") else p, **k); T = []
for n, _, r, _, l in carga():
    if "Piano" not in r: continue
    x = sum(lee(S / n / f"stems/{q['pista']}.wav") for q in refs if q["cancion"] == n and QUE.get(q["clase"]) == "piano"); x = x / (np.abs(x).max() + 1e-9) * .5
    e = sin_dobles([(q.inicio, q.fin, q.tono, q.vel) for q in m.piano(x, SR).notas]); c = lambda z: np.array([len(par(r["Piano"], z)), len(r["Piano"]), len(z)], float); a, b = c(l["Piano"]), c(e); T.append((a, b)); P(n, f"{f1(*a):.3f} {f1(*b):.3f}", len(r["Piano"]))
for i, t in enumerate(("actual", v)): c = sum(q[i] for q in T); P(t, f"{f1(*c):.4f} P {c[0] / c[2]:.3f} R {c[0] / c[1]:.3f}")
