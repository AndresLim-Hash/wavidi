"""Junta lo de convierte.py: qué se acierta, qué va a parar a otra pista, qué se pierde y por qué."""
import json, sys, collections
from pathlib import Path
import numpy as np, mir_eval
sys.stdout.reconfigure(encoding="utf8")
D = Path(__file__).parents[2] / "datos/diagnostico"; T = .05
FAM = ("Piano", "Guitarra", "Bajo", "Bateria", "Otros", "Voz"); CL = {"Piano": "Piano", "Guitar": "Guitarra", "Bass": "Bajo", "Drums": "Bateria"}; ST = {"Piano": "piano", "Guitarra": "guitar", "Bajo": "bass", "Bateria": "drums", "Otros": "other"}
BAT = {**{p: 36 for p in (35, 36)}, **{p: 38 for p in (37, 38, 39, 40)}, **{p: 42 for p in (42, 44, 46)}, **{p: 47 for p in (41, 43, 45, 47, 48, 50)}, **{p: 49 for p in (49, 51, 52, 53, 55, 57, 59)}}
def fam(n): n = n.split(" ")[0]; return n if n in ("Piano", "Guitarra", "Bajo", "Voz") else "Bateria" if n.startswith("Bater") else "Otros"
def octava(r):
    if r["bateria"]: return 0
    v = {int(k): x for k, x in r["nivel_por_octava"].items()}
    if r["clase"] == "Bass": return -12
    if v[-12] > v[0] - 3: return -12
    if v[-24] > v[0] + 15: return -24
    return 12 if v[12] > v[0] + 25 and r["clase"] != "Guitar" else 0
def par(r, e, t=T):                                    # emparejado 1 a 1 por tono exacto y ataque
    if not r or not e: return []
    f = lambda z: (np.array([[a, max(b, a + .01)] for a, b, *_ in z]), 440 * 2 ** ((np.array([q[2] for q in z], float) - 69) / 12))
    return mir_eval.transcription.match_notes(*f(r), *f(e), onset_tolerance=t, offset_ratio=None)
def sin_dobles(n):
    s = []
    for q in sorted(n):
        if not any(q[2] == p[2] and q[0] - p[0] < .03 for p in s[-30:]): s.append(q)
    return s
def f1(a, r, e): return 2 * a / max(1, r + e)
def carga():
    refs = json.loads((D / "refs_crudas.json").read_text())
    mal = json.loads((D / "dudosas.json").read_text()) if (D / "dudosas.json").exists() else {}
    for p in sorted(D.glob("Track*.json")):
        d = json.loads(p.read_text()); ref = collections.defaultdict(list)
        for r in refs:
            if r["cancion"] != p.stem: continue
            o = octava(r)
            for a, b, h, v in r["notas"]:
                h = BAT.get(h, 0) if r["bateria"] else h + o
                if h: ref[CL.get(r["clase"], "Otros")].append((a, b, h, v, r["nombre"], r["rms"]))
        # Las pistas dudosas suenan igualmente: sus familias no se puntuan en esa cancion, para no contar como inventadas sus notas.
        fuera = {CL.get(r["clase"], "Otros") for r in refs if f"{r['cancion']}/{r['pista']}" in mal and r["cancion"] == p.stem and len(r["notas"]) >= 5}
        ref = {k: sin_dobles(v) for k, v in ref.items() if k not in fuera}; j = lambda ps: {f: [(a, b, BAT.get(h, 0) if f == "Bateria" else h, v) for q in ps if fam(q["nombre"]) == f for a, b, h, v in q["notas"] if a < 59.9] for f in FAM}
        limpio = {f: [(a, b, BAT.get(h, 0) if f == "Bateria" else h, v) for q in d["limpio"].get(ST[f], []) for a, b, h, v in q["notas"]] for f in ST}
        yield p.stem, d, ref, {k: sin_dobles(v) for k, v in j(d["cancion"]).items()}, {k: sin_dobles(v) for k, v in limpio.items()}
def causa(n, est):                                     # por que no esta (o por que sobra) la nota n mirando las de est
    a, b, h = n[:3]
    if any(q[2] == h and .05 <= abs(q[0] - a) < .15 for q in est): return "a destiempo (50-150 ms)"
    if any(q[2] == h and q[0] < a and q[1] > a + .02 for q in est): return "ya sonaba: repeticion unida o partida"
    if any(abs(q[2] - h) == 12 and abs(q[0] - a) < T for q in est): return "octava"
    if any(abs(q[2] - h) in (19, 24, 7, 28) and abs(q[0] - a) < T for q in est): return "otro armonico"
    if any(abs(q[2] - h) in (1, 2) and abs(q[0] - a) < T for q in est): return "1-2 semitonos"
    return "nada parecido"
if __name__ == "__main__":
    S = collections.defaultdict(lambda: np.zeros(3)); L = collections.defaultdict(list); des = collections.defaultdict(collections.Counter); falta = collections.defaultdict(collections.Counter); sobra = collections.defaultdict(collections.Counter)
    faltaL = collections.defaultdict(collections.Counter); sobraL = collections.defaultdict(collections.Counter); inst = collections.defaultdict(lambda: np.zeros(3)); feno = []; voz = 0; sdr = collections.defaultdict(list); n = 0
    for nom, d, ref, est, lim in carga():
        n += 1; voz += len(est["Voz"])
        for f, r in ref.items():
            e, l = est[f], lim[f]; pc, pl = par(r, e), par(r, l); pc1, pl1 = par(r, e, .1), par(r, l, .1)
            S[f, "cancion"] += len(pc), len(r), len(e); S[f, "limpio"] += len(pl), len(r), len(l); S[f, "cancion100"] += len(pc1), len(r), len(e); S[f, "limpio100"] += len(pl1), len(r), len(l)
            if len(r) >= 10: L[f].append((nom[-2:], f1(len(pc), len(r), len(e)), f1(len(pl), len(r), len(l)), d["sdr"][ST[f]]))
            si, sil = {i for i, _ in pc}, {i for i, _ in pl}; quedan = [i for i in range(len(r)) if i not in si]
            otro = {}
            if f != "Bateria":
                for g in FAM:
                    if g in (f, "Bateria"): continue
                    # solo cuentan las notas de g que no son acierto de g
                    ig = {j for _, j in par(ref.get(g, []), est[g])}; lib = [q for j, q in enumerate(est[g]) if j not in ig]; rr = [r[i] for i in quedan if i not in otro]; ii = [i for i in quedan if i not in otro]
                    for i, _ in par(rr, lib): otro[ii[i]] = g
            for i in range(len(r)):
                des[f]["en su pista" if i in si else "en " + otro[i] if i in otro else "perdida"] += 1
                inst[f, r[i][4]] += (i in si), (i in si or i in otro), 1
                if i not in si and i not in otro: falta[f][causa(r[i], e)] += 1
                if i not in sil: faltaL[f][causa(r[i], l)] += 1
                ac = sum(abs(q[0] - r[i][0]) < .03 for q in r); feno.append((f, i in si, i in si or i in otro, i in sil, r[i][1] - r[i][0], r[i][3], ac, r[i][2]))
            jc, jl = {j for _, j in pc}, {j for _, j in pl}; todo = [q for g in ref if g not in ("Bateria", f) for q in ref[g]] if f != "Bateria" else []
            sob = [q for j, q in enumerate(e) if j not in jc]; de = {j for _, j in par(todo, sob)}
            for j, q in enumerate(sob): sobra[f]["es de otro instrumento" if j in de else causa(q, r)] += 1
            for j, q in enumerate(l):
                if j not in jl: sobraL[f][causa(q, r)] += 1
            sdr[f].append(d["sdr"][ST[f]])
    print(n, "canciones; notas en la pista Voz, donde no canta nadie:", voz)
    print("\nFAMILIA   notas | F cancion  P    R  | F aislado  P    R  | con 100 ms: cancion aislado | SDR mediano")
    for f in ST:
        x, y, u, w = (S[f, k] for k in ("cancion", "limpio", "cancion100", "limpio100")); g = lambda z: f"{f1(*z):.3f} {z[0]/max(1,z[2]):.2f} {z[0]/max(1,z[1]):.2f}"
        print(f"{f:9} {int(x[1]):5} | {g(x)} | {g(y)} | {f1(*u):.3f} {f1(*w):.3f} | {np.median(sdr[f]):.1f}")
    for f in ST:
        p = lambda c: ", ".join(f"{k} {v} ({100*v/max(1,sum(c.values())):.0f} %)" for k, v in c.most_common())
        print(f"\n== {f}\n destino de las notas reales: {p(des[f])}\n perdidas en cancion: {p(falta[f])}\n perdidas aislado: {p(faltaL[f])}\n de mas en cancion: {p(sobra[f])}\n de mas aislado: {p(sobraL[f])}")
        print("  por cancion (cancion/aislado/SDR):", " ".join(f"{a}:{b:.2f}/{c:.2f}/{s:.0f}" for a, b, c, s in L[f]))
        print("  por instrumento (en su pista / en alguna):", "; ".join(f"{k[1]} {v[0]/v[2]:.2f}/{v[1]/v[2]:.2f} n={int(v[2])}" for k, v in sorted(inst.items(), key=lambda z: -z[1][2]) if k[0] == f and v[2] >= 15))
        q = [z for z in feno if z[0] == f]
        for t, k, co in (("duracion s", 4, (0, .1, .2, .4, .8, 99)), ("intensidad", 5, (0, 50, 70, 90, 110, 128)), ("notas a la vez", 6, (1, 2, 3, 4, 6, 99)), ("altura", 7, (0, 40, 52, 64, 76, 128))):
            if f == "Bateria" and k == 7: print("  pieza:", " ".join(f"{h}: {np.mean([z[1] for z in q if z[7]==h]):.2f}/{np.mean([z[3] for z in q if z[7]==h]):.2f} n={sum(z[7]==h for z in q)}" for h in (36, 38, 42, 47, 49) if any(z[7]==h for z in q))); continue
            print(f"  acierto por {t} (cancion/aislado):", " ".join(f"[{a},{b}) {np.mean([z[1] for z in s]):.2f}/{np.mean([z[3] for z in s]):.2f} n={len(s)}" for a, b in zip(co, co[1:]) if len(s := [z for z in q if a <= z[k] < b]) >= 20))
