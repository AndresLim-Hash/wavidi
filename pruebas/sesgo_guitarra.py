"""¿Quién se adelanta, el modelo o la anotación? Compara ambos con la subida de energía del propio audio."""
import sys, types
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parents[1] / "motor"))
src = (Path(__file__).parent / "medir.py").read_text(encoding="utf-8").replace('\nif __name__ == "__main__": main()', "\n")
M = types.ModuleType("m"); M.__file__ = str(Path(__file__).parent / "medir.py"); exec(compile(src, M.__file__, "exec"), M.__dict__)
import numpy as np
a, b = [], []
for nom, x, ref in M.casos_guitarra(14):
    if "solo" not in nom: continue
    y = x.mean(0); h = 44
    e = np.convolve(np.r_[0, np.diff(y)] ** 2, np.ones(132) / 132, "same")[::h]   # agudos cada 1 ms
    db = 10 * np.log10(e + 1e-9)
    est = M.plano(M.m.alta_resolucion(x, 44100, "guitarra"))
    for lista, sal in ((ref, a), (est, b)):
        for t, *_ in lista:
            i = int(t * 44100 / h)
            v = db[max(0, i - 40):i + 60]
            if len(v) < 100: continue
            s = v[8:] - v[:-8]; k = int(s.argmax())
            if s[k] > 10: sal.append((k + 4 - 40) - 0.0)
print("ataque real - anotación (ms):", np.median(a), len(a)); print("ataque real - modelo (ms):", np.median(b), len(b))
