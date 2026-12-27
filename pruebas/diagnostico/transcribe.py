"""Transcribe cada variante de datos/separadores con los modelos del motor -> datos/separadores/notas_*.json.   python transcribe.py guitarra|piano|otros"""
import sys, json, subprocess, tempfile
from convierte import *
O = R / "datos/separadores"; P = lambda *a: print(*a, file=C._protocolo, flush=True); lee_ = lambda n, k: np.load(O / f"{n}_{k}.npy").astype(np.float32)
G = {"actual": lambda n: lee_(n, "sw_guitar"), "mega": lambda n: lee_(n, "mega_guitar"), "media": lambda n: (lee_(n, "sw_guitar") + lee_(n, "mega_guitar")) / 2,
     "actual + mega de otros": lambda n: lee_(n, "sw_guitar") + lee_(n, "megao_guitar")}
K = {"actual": lambda n: lee_(n, "sw_piano"), "mega piano": lambda n: lee_(n, "mega_piano"), "mega teclas": lambda n: lee_(n, "mega_keys"), "media": lambda n: (lee_(n, "sw_piano") + lee_(n, "mega_keys")) / 2,
     "actual + mega de otros": lambda n: lee_(n, "sw_piano") + lee_(n, "megao_keys")}
def x3(n): o, s, q = (lee_(n, k) for k in ("sw_other", "x_syn", "x_orch")); return [s, q, o - s - q]
def m4(n):
    o = lee_(n, "sw_other"); p = [lee_(n, "megao_" + k) for k in ("synth", "bowed_strings", "wind", "organ")]; return [*p, o - sum(p)]
OT = {"actual": lambda n: [lee_(n, "sw_other")], "X-LANCE en 3": x3, "X-LANCE sinte + resto": lambda n: [lee_(n, "x_syn"), lee_(n, "sw_other") - lee_(n, "x_syn")],
      "X-LANCE orquesta + resto": lambda n: [lee_(n, "x_orch"), lee_(n, "sw_other") - lee_(n, "x_orch")], "mega en 5": m4,
      "otros sin teclas ni guitarra": lambda n: [lee_(n, "sw_other") - lee_(n, "megao_guitar") - lee_(n, "megao_keys")]}
N = sorted({r["cancion"] for r in refs}); que = sys.argv[1]; F = O / f"notas_{que}.json"; sal = json.loads(F.read_text()) if F.exists() else {}
e2 = lambda x: np.stack([x, x]); nt = lambda p: [[round(n.inicio, 4), round(n.fin, 4), n.tono, n.vel] for n in p.notas]
if que != "otros":
    for v, f in (G if que == "guitarra" else K).items():
        for n in N:
            if n in sal.setdefault(v, {}): continue
            sal[v][n] = nt(m.alta_resolucion(e2(f(n)), SR, "guitarra") if que == "guitarra" else m.piano(e2(f(n)), SR))
        F.write_text(json.dumps(sal)); P(que, v)
else:
    class Falso:                                            # m.otros con las notas ya calculadas: el reparto por familias es el del motor
        def __init__(s, a, **k): Path(a[3]).write_text(json.dumps([Falso.notas])); s.stdout = []
        def wait(s): return 0
        def poll(s): return 0
    Popen = subprocess.Popen
    for v, f in OT.items():
        if v in sal: continue
        with tempfile.TemporaryDirectory() as t:
            ent, de = [], []
            for n in N:
                for x in f(n):
                    q = Path(t) / f"{len(ent)}.npy"; np.save(q, soxr.resample(x, SR, 16000, "VHQ").astype(np.float32)); ent.append(str(q)); de.append(n)
            r = subprocess.run([sys.executable, str(R / "motor/yourmt3.py"), "fusion", str(Path(t) / "s.json"), *ent], capture_output=True, text=True, creationflags=0x08000000)
            assert r.returncode == 0, r.stderr[-2000:]
            L = json.loads((Path(t) / "s.json").read_text())
        sal[v] = {}
        for n in N:
            z = []
            for q in sorted(q for d, l in zip(de, L) if d == n for q in l):
                if not any(q[2] == p[2] and q[0] - p[0] < .05 for p in z[-40:]): z.append(q)
            Falso.notas = z; subprocess.Popen = Falso; ps = m.otros(e2(lee_(n, "sw_other")), SR) if z else []; subprocess.Popen = Popen
            sal[v][n] = pistas(ps)
        F.write_text(json.dumps(sal)); P(que, v, len(ent))
