"""Las pistas «Piano 2», «Guitarra 2»...: ¿aportan notas o sobran?  Vienen del modelo de sintes (otros)."""
import collections, itertools, numpy as np
from analiza import *
MEL = ("Piano", "Guitarra", "Bajo", "Otros"); C = list(carga()); filas = []
def pist(d): return [(p["nombre"], fam(p["nombre"]), sin_dobles([tuple(q) for q in p["notas"] if q[0] < 59.9])) for p in d["cancion"] if not p["bateria"]]
def suma(quita, cs=None, fams=("Piano", "Guitarra", "Bajo")):
    s = {f: np.zeros(3) for f in fams}
    for nom, d, ref, est, lim in C:
        if cs is not None and nom not in cs: continue
        P = [p for p in pist(d) if not quita(nom, d, p)]
        for f in s:
            if f in ref: e = sin_dobles([q for p in P if p[1] == f for q in p[2]]); s[f] += len(par(ref[f], e)), len(ref[f]), len(e)
    return {f: round(float(f1(*v)), 3) for f, v in s.items()}
segunda = lambda p: p[0].split(" ")[-1].isdigit() and p[1] in ("Piano", "Guitarra", "Bajo")
for nom, d, ref, est, lim in C:
    P = pist(d); todo = [q for f in MEL if f in ref for q in ref[f]]
    for p in P:
        if segunda(p):
            pri = [q for x in P if x[1] == p[1] and x[0] != p[0] for q in x[2]]; r = ref.get(p[1], []); ya = {i for i, _ in par(r, pri)}; nuevas = len(par([q for i, q in enumerate(r) if i not in ya], p[2]))
            otros = [x for x in P if x[0] != p[0]]; rep = len(par([q for x in otros for q in x[2]], p[2]))
            filas.append((nom[-2:], p[0], len(p[2]), nuevas, rep)); 
print("cancion, pista, notas, aciertos que aporta a su familia, ya estaban en otra pista"); [print(" ", *f) for f in filas]
print("total", sum(f[2] for f in filas), "notas; aportan", sum(f[3] for f in filas), "; repetidas", sum(f[4] for f in filas))
print("ahora                 ", suma(lambda *a: False)); print("sin segundas          ", suma(lambda n, d, p: segunda(p)))
# regla: quitar de las segundas solo las notas que ya estan en otra pista
def dep(margen):
    s = {f: np.zeros(3) for f in ("Piano", "Guitarra", "Bajo")}
    for nom, d, ref, est, lim in C:
        P = pist(d)
        for f in s:
            if f not in ref: continue
            e = []
            for p in P:
                if p[1] != f: continue
                if segunda(p): j = {b for _, b in par([q for x in P if x[0] != p[0] for q in x[2]], p[2], margen)}; e += [q for i, q in enumerate(p[2]) if i not in j]
                else: e += p[2]
            e = sin_dobles(e); s[f] += len(par(ref[f], e)), len(ref[f]), len(e)
    return {f: round(float(f1(*v)), 3) for f, v in s.items()}
print("quitando las repetidas", dep(.05), dep(.1))
