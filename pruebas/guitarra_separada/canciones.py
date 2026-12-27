"""Las 20 canciones de BabySlakh: guitarra separada y aislada con unos pesos, y el resto de notas del diagnóstico.
    python canciones.py separa | nota NOMBRE [de resto]      (NOMBRE: actual, o el de pesos_NOMBRE.pth)
    python canciones.py resumen NOMBRE..."""
import sys, json
sys.path.insert(0, str(__import__("pathlib").Path(__file__).parents[1] / "diagnostico")); arg = sys.argv[1:]; sys.argv = sys.argv[:1] + ["1", "0"]
from convierte import *
O = R / "datos/guitarra_separada/canciones"; O.mkdir(exist_ok=True); P = lambda *a: print(*a, file=C._protocolo, flush=True); N = sorted({r["cancion"] for r in refs})
if arg[0] == "separa":
    for n in N:
        if not (O / f"{n}.npy").exists(): np.save(O / f"{n}.npy", m.separar(lee(S / n / "mix.wav"))["guitar"].astype(np.float16)); P(n)
if arg[0] == "nota":
    v = arg[1]; m._AR["guitarra"] = (str(R / f"datos/guitarra_separada/pesos_{v}.pth") if v != "actual" else "guitar-gaps.pth", "Guitarra", 25); m._LISTON["guitarra"] = .3
    for n in N[int(arg[2]) if len(arg) > 2 else 0 :: int(arg[3]) if len(arg) > 3 else 1]:
        p = m.alta_resolucion(np.load(O / f"{n}.npy").astype(np.float32), SR, "guitarra"); (O / f"{n}_{v}.json").write_text(json.dumps([[q.inicio, q.fin, q.tono, q.vel] for q in p.notas])); P(n, v, len(p.notas))
if arg[0] == "resumen":
    sys.stdout = C._protocolo
    from analiza import carga, par, f1, sin_dobles
    K = [c for c in carga() if "Guitarra" in c[2]]; print("canción", *arg[1:])
    def cuenta(n, ref, est, v):                             # como el motor: la pista del modelo más las guitarras que salen de «otros»
        d = json.loads((R / f"datos/diagnostico/{n}.json").read_text())["cancion"]; pl = [q for p in d if p["nombre"] == "Guitarra" for q in p["notas"]]; act = json.loads((O / f"{n}_actual.json").read_text())
        usa = f1(len(par(act, pl)), len(act), len(pl)) > .8      # si la guitarra separada es muy floja, el motor la saca de «otros» y este modelo no interviene
        e = (json.loads((O / f"{n}_{v}.json").read_text()) if usa else pl) + [q for p in d if p["nombre"].startswith("Guitarra ") for q in p["notas"]]
        e = sin_dobles([tuple(q) for q in e if q[0] < 59.9]); return np.array([len(par(ref, e)), len(ref), len(e)], float)
    T = {v: np.array([cuenta(n, r["Guitarra"], e, v) for n, _, r, e, _ in K]) for v in arg[1:]}
    for i, c in enumerate(K): print(c[0], *(f"{f1(*T[v][i]):.3f}" for v in T))
    for t, s in (("todas", slice(None)), ("impares", slice(0, None, 2)), ("pares", slice(1, None, 2))): print(t, *(f"{f1(*T[v][s].sum(0)):.4f} (P {T[v][s].sum(0)[0] / T[v][s].sum(0)[2]:.3f} R {T[v][s].sum(0)[0] / T[v][s].sum(0)[1]:.3f})" for v in T))
