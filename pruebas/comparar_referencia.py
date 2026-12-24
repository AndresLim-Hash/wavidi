"""Compara la precisión de dos motores con las mismas grabaciones y las mismas cuentas que medir.py.

    python comparar_referencia.py medir <carpeta motor> <salida.json> [voz=20 guitarra=20 bateria=23 piano=5 mezcla=5]
    python comparar_referencia.py tabla <antes.json> <ahora.json>

Mide lo que sale de una conversión: cada modelo se llama como lo llama convertir.py. Los resultados se van guardando por pieza:
si se corta, al repetir la orden sigue donde estaba.
"""
import json
import sys
from pathlib import Path

import numpy as np

AQUI = Path(__file__).resolve().parent
sys.stdout.reconfigure(encoding="utf-8")


def medidor(motor: Path):
    """medir.py con el motor que se le diga: los casos, las referencias y las cuentas son los de siempre."""
    codigo = (AQUI / "medir.py").read_text(encoding="utf-8")
    codigo = codigo[:codigo.rindex("main()")].replace('sys.path.insert(0, str(R / "motor"))', "sys.path.insert(0, MOTOR)")
    d = {"__file__": str(AQUI / "medir.py"), "__name__": "medir", "MOTOR": str(motor)}
    exec(compile(codigo, "medir.py", "exec"), d)
    assert Path(d["base"].__file__).resolve().is_relative_to(motor.resolve()), d["base"].__file__
    return d


def medir(motor: Path, salida: Path, cuantos: dict) -> None:
    d = medidor(motor)
    m, SR, plano, puntuar, CLASE = d["m"], d["SR"], d["plano"], d["puntuar"], d["CLASE"]
    hecho = json.loads(salida.read_text(encoding="utf-8")) if salida.is_file() else {}

    def guarda(grupo, pieza, r):
        hecho.setdefault(grupo, {})[pieza] = {k: float(v) for k, v in r.items()}
        salida.write_text(json.dumps(hecho, ensure_ascii=False, indent=1), encoding="utf-8")
        print(grupo, pieza, f"F={r['F']:.3f} Fc={r['Fc']:.3f}", flush=True)

    familias = lambda e: [(a, b, CLASE.get(p, 0)) for a, b, p in e]
    for que in ("voz", "guitarra", "bateria", "piano"):
        for nombre, x, ref in d["casos_" + que](cuantos.get(que, 0)) if cuantos.get(que) else ():
            if nombre in hecho.get(que, {}):
                continue
            if que == "voz":
                est = plano(m.voz(x, SR))
                a, b = puntuar(ref[0], est), puntuar(ref[1], est)
                r = {k: (a[k] + b[k]) / 2 for k in a}
                r["entre"] = d["puntuar"](ref[0], ref[1])["F"]
            else:
                est = plano(m.piano(x, SR) if que == "piano" else m.bateria(x, SR) if que == "bateria" else m.alta_resolucion(x, SR, "guitarra"))
                r = puntuar(ref, familias(est) if que == "bateria" else est)
            guarda(que, nombre, r)
    if cuantos.get("mezcla"):
        import yaml
        for c in sorted((d["R"] / "datos/babyslakh_16k").iterdir())[:cuantos["mezcla"]]:
            if all(c.name in hecho.get(g, {}) for g in ("bajo en canción",)):
                continue
            st = m.separar(d["base"].cargar_audio(c / "mix.wav")[:, SR * 20:SR * 65])
            meta = yaml.safe_load((c / "metadata.yaml").read_text())["stems"]
            for k, f, g in (("guitar", "Guitar", "guitarra en canción"), ("piano", "Piano", "piano en canción"), ("bass", "Bass", "bajo en canción")):
                ref = [q for s, i in meta.items() if i["inst_class"] == f and (c / f"MIDI/{s}.mid").exists() for q in d["de_midi"](c / f"MIDI/{s}.mid", 65)]
                ref = [(a - 20, b - 20, p - 12 * (f == "Bass")) for a, b, p in ref if a >= 20]  # el bajo está escrito una octava por encima
                if len(ref) >= 10:
                    guarda(g, c.name, puntuar(ref, plano(m.piano(st[k], SR) if k == "piano" else m.alta_resolucion(st[k], SR, {"guitar": "guitarra", "bass": "bajo"}[k]))))


def tabla(antes: Path, ahora: Path) -> None:
    a, b = (json.loads(p.read_text(encoding="utf-8")) for p in (antes, ahora))
    al = np.random.default_rng(0)
    print("| Material | Piezas | Ataque y tono, antes | Ahora | Nota entera, antes | Ahora | Mejoran / empeoran |\n|---|---|---|---|---|---|---|")
    for g in b:
        ks = [k for k in b[g] if k in a.get(g, {})]
        F = np.array([[a[g][k]["F"], b[g][k]["F"], a[g][k]["Fc"], b[g][k]["Fc"]] for k in ks])
        d = F[:, 1] - F[:, 0]
        boot = np.sort([d[al.integers(0, len(d), len(d))].mean() for _ in range(4000)])
        x = [f"{v:.3f}".replace(".", ",") for v in F.mean(0)]
        fc = (x[2], x[3]) if g != "bateria" else ("no aplicable", "")
        print(f"| {g} | {len(ks)} | {x[0]} | {x[1]} | {fc[0]} | {fc[1]} | {int((d > 0.0005).sum())} / {int((d < -0.0005).sum())} |  diferencia {d.mean():+.3f}, entre {boot[100]:+.3f} y {boot[3899]:+.3f}")


if __name__ == "__main__":
    if sys.argv[1] == "tabla":
        tabla(Path(sys.argv[2]), Path(sys.argv[3]))
    else:
        medir(Path(sys.argv[2]), Path(sys.argv[3]), {k: int(v) for k, v in (x.split("=") for x in sys.argv[4:] or ["voz=20", "guitarra=20", "bateria=23", "piano=5", "mezcla=5"])})
