"""¿Ayuda separar con más solape, o promediar con la mezcla invertida de polaridad y de canales? Piano y guitarra, una canción de cada tres."""
import sys, json, time
sys.argv = ["x", "0", "1", "0"]
from convierte import *
from analiza import carga, par, f1
tot = {}
for nom, d, ref, est, lim in list(carga())[::3]:
    x = lee(S / nom / "mix.wav"); t = time.time(); s8 = m.separar(x, 6); t8 = time.time() - t; t = time.time(); s2 = m.separar(x, 2); t2 = time.time() - t
    y = np.stack([-x[1], -x[0]]); a = m.separar(y, 3); m3 = {k: (s2[k] + np.stack([-a[k][1], -a[k][0]])) / 2 for k in s2}
    for q, st in (("solape 2 (actual)", s2), ("solape 6", s8), ("media de dos", m3)):
        for f, k in (("Piano", "piano"), ("Guitarra", "guitar")):
            if f not in ref: continue
            p = m.piano(st[k], SR) if f == "Piano" else m.alta_resolucion(st[k], SR, "guitarra"); e = [(n.inicio, n.fin, n.tono) for n in p.notas]
            v = tot.setdefault((q, f), np.zeros(3)); v += len(par(ref[f], e)), len(ref[f]), len(e); tot.setdefault((q, f, "c"), []).append(round(f1(len(par(ref[f], e)), len(ref[f]), len(e)), 3))
    print(nom, f"{t2:.0f} s / {t8:.0f} s", file=C._protocolo, flush=True)
for k, v in tot.items():
    if len(k) == 2: print(k, round(f1(*v), 4), tot[k + ("c",)], file=C._protocolo, flush=True)
