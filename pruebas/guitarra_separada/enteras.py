"""Las 20 canciones con la conversión completa de esta versión, frente a las del diagnóstico (1.0.0).
    python enteras.py convierte [resto de] | compara      -> datos/diagnostico/v110"""
import sys, json
sys.path.insert(0, str(__import__("pathlib").Path(__file__).parents[1] / "diagnostico")); arg = sys.argv[1:]; sys.argv = sys.argv[:1] + ["1", "0"]
from convierte import *
O = D / "v110"; O.mkdir(exist_ok=True); P = lambda *a: print(*a, file=C._protocolo, flush=True)
if arg[0] == "convierte":
    a, b = (int(q) for q in (arg[1:3] or (0, 1)))
    for n in sorted({r["cancion"] for r in refs})[a::b]:
        if (O / f"{n}.json").exists(): continue
        t = time.time(); modo, ps = C.transcribir(lee(S / n / "mix.wav"), SR, "cancion", None, lambda *a: None); (O / f"{n}.json").write_text(json.dumps(dict(modo=modo, cancion=pistas(ps)))); P(n, f"{time.time() - t:.0f} s", [(p.nombre, len(p.notas)) for p in ps])
else:
    from analiza import carga, par, f1, fam, sin_dobles
    T = {}; K = list(carga())
    for i, (n, d, ref, *_) in enumerate(K):
        for v, c in (("1.0.0", d["cancion"]), ("1.1.0", json.loads((O / f"{n}.json").read_text())["cancion"])):
            for f in ("Piano", "Guitarra", "Bajo", "Otros"):
                if f not in ref: continue
                e = sin_dobles([tuple(q) for p in c if fam(p["nombre"]) == f for q in p["notas"] if q[0] < 59.9]); x = np.array([len(par(ref[f], e)), len(ref[f]), len(e)], float)
                for g in ("todas", ("impares", "pares")[i % 2]): T[g, f, v] = T.get((g, f, v), 0) + x
    for g in ("todas", "impares", "pares"):
        for f in ("Piano", "Guitarra", "Bajo", "Otros"): P(g, f, *(f"{v}: {f1(*T[g, f, v]):.4f}" for v in ("1.0.0", "1.1.0")))
