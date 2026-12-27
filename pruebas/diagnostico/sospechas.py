"""Por pista de referencia: con qué transposición y retraso coincide mejor con lo que se oye en su familia aislada (y en cualquier pista de la canción)."""
import json, collections, numpy as np
from analiza import *
for nom, d, ref, est, lim in carga():
    g = collections.defaultdict(list)
    for f, r in ref.items():
        if f == "Bateria": continue
        for q in r: g[f, q[4], round(q[5], 6)].append(q)
    for (f, n, _), r in g.items():
        if len(r) < 15: continue
        l = lim[f]; res = []
        for s in range(-24, 25):
            res.append((len(par([(a, b, h + s) for a, b, h, *_ in r], l)) / len(r), s))
        b = max(res); cero = res[24][0]
        rt = max((len(par([(a + x, b_ + x, h + b[1]) for a, b_, h, *_ in r], l)) / len(r), int(x * 1000)) for x in np.arange(-.1, .21, .02) if min(q[0] for q in r) + x >= 0) if True else 0
        if b[1] and b[0] > cero + .1 or cero < .4 or rt[0] > b[0] + .12: print(nom[-2:], f[:8], n[:22].ljust(22), f"n={len(r)} sin mover {cero:.2f} | mejor transposicion {b[1]:+d}: {b[0]:.2f} | con retraso {rt[1]} ms: {rt[0]:.2f}")
