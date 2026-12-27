"""Cuánto se ganaría con cada arreglo, sobre las conversiones guardadas. «Techo» usa la referencia; «regla» no la usa y se elige en canciones impares y se mide en pares (y al revés)."""
import collections, itertools, numpy as np
from analiza import *
C = list(carga()); MEL = ("Piano", "Guitarra", "Bajo", "Otros")
def total(E, fams=MEL, cs=None):
    s = {f: np.zeros(3) for f in fams}
    for c, e in zip(C, E):
        if cs is not None and c[0] not in cs: continue
        for f in fams:
            if f in c[2]: s[f] += len(par(c[2][f], e[f])), len(c[2][f]), len(e[f])
    return {f: round(float(f1(*v)), 3) for f, v in s.items()}, round(float(np.mean([f1(*v) for v in s.values()])), 4)
base = [c[3] for c in C]; print("ahora", *total(base)); print("aislado", *total([c[4] for c in C]))
# notas repetidas en dos pistas
def gemelas(e, t=.05):
    L = [(f, i, q) for f in MEL + ("Voz",) for i, q in enumerate(e[f])]; por = collections.defaultdict(list)
    for x in L: por[x[2][2]].append(x)
    return [(a, b) for v in por.values() for a, b in itertools.combinations(sorted(v, key=lambda x: x[2][0]), 2) if a[0] != b[0] and abs(a[2][0] - b[2][0]) < t]
n = 0; cuenta = collections.Counter(); techo = []; reglas = {k: [] for k in ("menos fuerte", "menos fuerte y muy floja")}
for c in C:
    ref, e = c[2], c[3]; ok = {(f, j) for f in MEL for _, j in par(ref.get(f, []), e[f])}; G = gemelas(e); fuera = set(); f1_, f2_ = set(), set()
    for a, b in G:
        ka, kb = a[:2], b[:2]; cuenta["las dos reales" if ka in ok and kb in ok else "una sobra" if (ka in ok) != (kb in ok) else "sobran las dos"] += 1
        if (ka in ok) != (kb in ok): fuera.add(kb if ka in ok else ka)
        m = a if a[2][3] < b[2][3] else b; f1_.add(m[:2])
        if abs(a[2][3] - b[2][3]) >= 25: f2_.add(m[:2])
    q = lambda S: {f: [z for j, z in enumerate(v) if (f, j) not in S] for f, v in e.items()}
    techo.append(q(fuera)); reglas["menos fuerte"].append(q(f1_)); reglas["menos fuerte y muy floja"].append(q(f2_))
print("parejas repetidas en dos pistas:", dict(cuenta)); print("  techo quitando la que sobra", *total(techo)); [print("  regla", k, *total(v)) for k, v in reglas.items()]
# reparto perfecto entre pistas (el tono y el ataque son los que hay)
x = np.zeros(3)
for c in C:
    if any(f not in c[2] for f in MEL if c[3][f] and len(c[3][f]) > 20): continue
    r = sin_dobles([q for f in MEL if f in c[2] for q in c[2][f]]); e = sin_dobles([q for f in MEL for q in c[3][f]]); x += len(par(r, e)), len(r), len(e)
print("todas las notas, sin mirar en que pista caen: F", round(f1(*x), 3), "P", round(x[0] / x[2], 2), "R", round(x[0] / x[1], 2))
# quitar las flojas de cada pista
nom = [c[0] for c in C]
for f in MEL:
    F = lambda u, cs: total([{**e, f: [z for z in e[f] if z[3] >= u]} for e in base], (f,), cs)[1]; res = []; us = []
    for a, b in ((nom[::2], nom[1::2]), (nom[1::2], nom[::2])):
        u = max(range(0, 70, 5), key=lambda u: F(u, a)); us.append(u); res.append((F(0, b), F(u, b)))
    print(f"quitar las flojas de {f}: umbrales {us}, antes->despues", [f"{a:.3f}->{b:.3f}" for a, b in res])
# margen de tiempo
for f in MEL + ("Bateria",):
    s = [c[3][f][j][0] - c[2][f][i][0] for c in C if f in c[2] for i, j in par(c[2][f], c[3][f], .1)]; print("sesgo", f, f"{1000*np.median(s):.0f} ms, p10 {1000*np.percentile(s,10):.0f} p90 {1000*np.percentile(s,90):.0f}")
# familias fantasma: pistas que salen y no existen
for f in MEL + ("Voz",):
    z = [(c[0][-2:], len(c[3][f]), round(100 * c[1]["energia"][{**ST, "Voz": "vocals"}[f]], 1)) for c in C if f not in c[2] and c[3][f] and not any(CL.get(r["clase"], "Otros") == f and r["cancion"] == c[0] for r in json.loads((D / "refs_crudas.json").read_text()))]
    print("pista fantasma", f, "(cancion, notas, % de energia)", z)
