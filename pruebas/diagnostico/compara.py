"""Junta las variantes como lo hace el motor y puntúa por familias. Se elige en las canciones impares y se confirma en las pares."""
import itertools, numpy as np
from analiza import *
O = D.parent / "separadores"; g, k, o = (json.loads((O / f"notas_{q}.json").read_text()) for q in ("guitarra", "piano", "otros")); C = list(carga()); MEL = ("Piano", "Guitarra", "Bajo", "Otros")
memo = {}
def cuenta(n, ref, est, vg, vk, vo, f):
    c = (n, vg if f == "Guitarra" else vk if f == "Piano" else "", vo, f)
    if c not in memo:
        e = [q for p in o[vo][n] if fam(p["nombre"]) == f for q in p["notas"]]
        e += g[vg][n] if f == "Guitarra" else k[vk][n] if f == "Piano" else []
        if f == "Bajo": e = est["Bajo"]
        e = sin_dobles([tuple(q) for q in e if q[0] < 59.9]); memo[c] = np.array([len(par(ref[f], e)), len(ref[f]), len(e)], float)
    return memo[c]
def nota(v, cs):
    s = {f: sum((cuenta(n, r, e, *v, f) for n, _, r, e, _ in C if n in cs and f in r), np.zeros(3)) for f in MEL}; F = {f: f1(*x) for f, x in s.items()}; return float(np.mean(list(F.values()))), F
nom = [c[0] for c in C]; imp, pares = nom[::2], nom[1::2]; act = ("actual",) * 3
def fila(v, t=""): print(f"{t:38}", *(f"{nota(v, c)[0]:.4f}" for c in (imp, pares, nom)), {f: round(x, 3) for f, x in nota(v, nom)[1].items()})
print("variante, media en impares, en pares, en todas"); fila(act, "actual")
for i, (t, d) in enumerate((("guitarra", g), ("piano", k), ("otros", o))):
    for v in d:
        if v != "actual": w = list(act); w[i] = v; fila(tuple(w), f"{t}: {v}")
T = list(itertools.product(g, k, o))
for a, b, t in ((imp, pares, "impares"), (pares, imp, "pares")):
    w = max(T, key=lambda v: nota(v, a)[0]); print(f"mejor eligiendo en {t}: {w}\n   ahi {nota(act, a)[0]:.4f} -> {nota(w, a)[0]:.4f}; en la otra mitad {nota(act, b)[0]:.4f} -> {nota(w, b)[0]:.4f}")
