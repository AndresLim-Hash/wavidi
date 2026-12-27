import json, collections, numpy as np
from analiza import D, par, f1, causa, BAT, sin_dobles
import mir_eval
for q in ("piano", "guitarra", "voz", "bateria"):
    d = json.loads((D / f"sueltos_{q}.json").read_text())
    for c in ("est", "est16", "estmix"):
        if c not in d[0]: continue
        F = []; T = np.zeros(3); fal = collections.Counter(); sob = collections.Counter(); pz = collections.defaultdict(lambda: np.zeros(3)); grupos = collections.defaultdict(list); ses = []
        for x in d:
            e = [tuple(z) for z in x[c]]; refs = x["ref"] if q == "voz" else [x["ref"]]
            if q == "bateria": e = [(a, b, BAT.get(int(h), 0), v) for a, b, h, v in e]; e = sin_dobles([z for z in e if z[2]])
            f = []
            for r in refs:
                r = [tuple(z) for z in r]; p = par(r, e); f.append(f1(len(p), len(r), len(e))); T += len(p), len(r), len(e); i1 = {i for i, _ in p}; j1 = {j for _, j in p}; ses += [e[j][0] - r[i][0] for i, j in p]
                R_ = [(a, b, round(h)) for a, b, h in r]; E_ = [(z[0], z[1], round(z[2])) for z in e]
                fal.update(causa(z, E_) for i, z in enumerate(R_) if i not in i1); sob.update(causa(z, R_) for j, z in enumerate(E_) if j not in j1)
                if q == "bateria":
                    for h in (36, 38, 42, 47, 49): pz[h] += sum(r[i][2] == h for i in i1), sum(z[2] == h for z in r), sum(z[2] == h for z in e)
            F.append(np.mean(f)); grupos["comp" if "comp" in x["nombre"] else "solo" if "solo" in x["nombre"] else ""].append(np.mean(f))
        print(f"{q:9}{c:7} n={len(d)} F medio {np.mean(F):.3f} global {f1(*T):.3f} P {T[0]/T[2]:.2f} R {T[0]/T[1]:.2f} sesgo {1000*np.median(ses):.0f} ms", {k: round(float(np.mean(v)), 3) for k, v in grupos.items() if k}, {h: f"{f1(*v):.2f} (R {v[0]/max(1,v[1]):.2f})" for h, v in pz.items()})
        if c != "est16": print("    faltan", dict(fal.most_common()), "\n    sobran", dict(sob.most_common()), "\n    por pieza", " ".join(f"{x['nombre'][:14]}:{v:.2f}" for x, v in zip(d, F)))
