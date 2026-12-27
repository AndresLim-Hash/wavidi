"""Las 20 canciones de BabySlakh: el piano separado con unos pesos, y el resto de notas del diagnóstico. No se han usado para aprender ni para elegir.
    python canciones.py separa | nota NOMBRE [de resto] | resumen NOMBRE...      (NOMBRE: actual, o el de pesos_NOMBRE.pt)"""
import sys, json
sys.path.insert(0, str(__import__("pathlib").Path(__file__).parents[1] / "diagnostico")); arg = sys.argv[1:]; sys.argv = sys.argv[:1] + ["1", "0"]
from convierte import *
O = R / "datos/piano_separado/canciones"; O.mkdir(exist_ok=True); P = lambda *a: print(*a, file=C._protocolo, flush=True); N = sorted({r["cancion"] for r in refs})
if arg[0] == "separa":
    for n in N:
        if not (O / f"{n}.npy").exists(): np.save(O / f"{n}.npy", m.separar(lee(S / n / "mix.wav"))["piano"].astype(np.float16)); P(n)
if arg[0] == "nota":
    v = arg[1]; sys.argv = ["x"]; carga_ = torch.load; pesos = R / f"datos/piano_separado/pesos_{v}.pt"
    if v != "actual": torch.load = lambda p, **k: carga_(pesos if str(p).endswith("2.0.pt") else p, **k)
    for n in N[int(arg[2]) if len(arg) > 2 else 0 :: int(arg[3]) if len(arg) > 3 else 1]:
        p = m.piano(np.load(O / f"{n}.npy").astype(np.float32), SR); (O / f"{n}_{v}.json").write_text(json.dumps([[q.inicio, q.fin, q.tono, q.vel] for q in p.notas])); P(n, v, len(p.notas))
if arg[0] == "resumen":
    sys.stdout = C._protocolo
    from analiza import carga, par, f1, sin_dobles
    K = [c for c in carga() if "Piano" in c[2]]; T = {v: [] for v in arg[1:]}; print("canción", *arg[1:])
    for n, _, r, _, _ in K:
        d = json.loads((R / f"datos/diagnostico/{n}.json").read_text())["cancion"]; pl = [q for p in d if p["nombre"] == "Piano" for q in p["notas"]]; act = json.loads((O / f"{n}_actual.json").read_text())
        usa = f1(len(par(act, pl)), len(act), len(pl)) > .8 # si el piano separado es muy flojo, el motor no pasa este modelo
        for v in T:
            e = (json.loads((O / f"{n}_{v}.json").read_text()) if usa else pl) + [q for p in d if p["nombre"].startswith("Piano ") for q in p["notas"]]
            e = sin_dobles([tuple(q) for q in e if q[0] < 59.9]); T[v].append(np.array([len(par(r["Piano"], e)), len(r["Piano"]), len(e)], float))
        print(n, *(f"{f1(*T[v][-1]):.3f}" for v in T), len(r["Piano"]), "" if usa else "(sale de «otros»)")
    for t, s in (("todas", slice(None)), ("impares", slice(0, None, 2)), ("pares", slice(1, None, 2))): print(t, *(f"{f1(*(c := sum(T[v][s]))):.4f} (P {c[0] / c[2]:.3f} R {c[0] / c[1]:.3f})" for v in T))
