"""El motor tal cual (oido_guitarra.pt) frente a los pesos sin comprimir con el mismo listón.   python igual.py b@0.6 [n]"""
import json; from examina import *
O = D / "canciones"; tot = 0; peor = 0
for f in sorted(O.glob("*.npy"))[:: int(sys.argv[2]) if len(sys.argv) > 2 else 1]:
    a = [(q.inicio, q.fin, q.tono) for q in m.alta_resolucion(np.load(f).astype(np.float32), 44100, "guitarra").notas]; b = json.loads((O / f"{f.stem}_{sys.argv[1]}.json").read_text()); c = cuenta(b, a) if a or b else np.zeros(3); tot = tot + c; print(f.stem, *map(int, c), flush=True)
print("coinciden", f"{f1(tot):.4f}")
