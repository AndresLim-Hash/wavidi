"""Compara, evento por evento, el MIDI que escribe el plugin (src/Exportador.cpp) con el de motor/atm/midi.py.

    python comparar_midi.py inventar carpeta [n]    crea resultados retorcidos al azar
    AtmTests exportar carpeta resultado.json...     escribe los MIDI con el plugin
    python comparar_midi.py comparar carpeta        los contrasta con los de Python
    python comparar_midi.py motor carpeta           y con los que escribió el motor al convertir
"""
import json, struct, sys, tempfile
from pathlib import Path
import mido, numpy as np
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf-8")
from atm import midi
from atm.base import Nota, Pista


def inventar(carpeta: Path, n: int):
    carpeta.mkdir(parents=True, exist_ok=True)
    for k in range(n):
        g = np.random.default_rng(k); dur = float(g.uniform(1.5, 60)); paso = float(g.uniform(0.3, 1.1))
        pulsos = np.arange(g.uniform(0, 1.5), dur, paso)
        tipo = k % 6  # regular, con ruido, variable, casi sin pulsos, sin pulsos, regular con huecos
        if tipo == 1: pulsos = pulsos + g.normal(0, 0.012, len(pulsos))
        if tipo == 2: pulsos = np.cumsum(g.uniform(0.25, 0.9, len(pulsos)))
        if tipo == 3: pulsos = pulsos[:int(g.integers(1, 4))]
        if tipo == 4: pulsos = pulsos[:0]
        if tipo == 5: pulsos = pulsos[g.random(len(pulsos)) > 0.2]
        pulsos = np.unique(np.round(pulsos, 2)); cada = int(g.integers(2, 8)); fuertes = pulsos[int(g.integers(0, cada))::cada]
        pistas = []
        for q in range(int(g.integers(1, 19))):
            m = int(g.integers(0, 160)); bat = q % 7 == 3
            ini = np.sort(g.uniform(0, dur, m))
            if m and g.random() < 0.5:  # en rejilla, a veces de tresillos: caen justo en los empates del redondeo
                d = int(g.choice([3, 4, 8, 6])); ini = np.sort((pulsos[0] if len(pulsos) else 0) + np.round(ini / paso * d) / d * paso)
            notas = []
            for a in ini:
                f = float(a + g.choice([g.uniform(0.001, 0.05), g.uniform(0.05, 0.6), g.uniform(0.6, 4)])); tono = int(g.integers(30, 60) if g.random() < 0.7 else g.integers(0, 128))
                c = None
                if not bat and q % 3 == 0 and g.random() < 0.6:
                    t = np.arange(a, f, 0.01); c = list(zip(t.tolist(), (np.cumsum(g.normal(0, 0.15, len(t))) * float(g.choice([1, 8]))).tolist())) or None
                notas.append(Nota(float(a), f, tono, int(g.integers(1, 128)), c))
            pistas.append(Pista(f"Batería {q}" if bat else f"Órgano «ñ» {q}", int(g.integers(0, 128)), bat, notas,
                                [(float(x), float(x + y)) for x, y in zip(g.uniform(0, dur, 5), g.uniform(0.01, 2, 5))] if q % 4 == 0 else []))
        r = midi.Rejilla(pulsos, fuertes, duracion=dur, ataques=[x.inicio for p in pistas for x in p.notas])
        d = {"duracion": round(dur, 3), "fiel": "", "cuantizado": "", "ritmo": {**r.ritmo, "auto": {"pulsos": r.t.tolist(), "periodo": r.periodo, "desfase": int(r.desfase),
             "compas": r.compas, "origen": r.origen, "estable": bool(r.estable)}},
             "pistas": [{"nombre": p.nombre, "bateria": p.bateria, "programa": p.programa, "notas": [[round(x.inicio, 6), round(x.fin, 6), x.tono, x.vel] for x in p.notas], "exactos": [],
                         "curvas": {str(i): [[round(t, 5), round(s, 4)] for t, s in x.curva] for i, x in enumerate(p.notas) if x.curva}, "pedal": [[round(a, 6), round(b, 6)] for a, b in p.pedal]} for p in pistas]}
        (carpeta / f"inventado_{k:03d}.json").write_text(json.dumps(d, ensure_ascii=False), encoding="utf-8")


def leer(ruta):
    d = json.load(open(ruta, encoding="utf-8"))
    ps = [Pista(p["nombre"], p["programa"], p["bateria"], [Nota(a, b, t, v, [tuple(x) for x in p["curvas"][str(i)]] if str(i) in p["curvas"] else None)
          for i, (a, b, t, v) in enumerate(p["notas"])], [tuple(x) for x in p["pedal"]]) for p in d["pistas"]]
    return d, ps


def eventos(ruta):
    m = mido.MidiFile(ruta, charset="utf-8"); sal = [("ppq", m.ticks_per_beat, m.type)]
    for t in m.tracks:
        x, l = 0, []
        for e in t:
            x += e.time
            l.append((x, *sorted((k, v) for k, v in e.dict().items() if k != "time")))
        sal.append(l)
    return sal


def comparar(carpeta: Path, procesos: int = 4) -> int:
    from concurrent.futures import ProcessPoolExecutor
    ls = (carpeta / "indice.txt").read_text(encoding="utf-8").splitlines()
    with ProcessPoolExecutor(procesos) as p:
        r = list(p.map(_tramo, [carpeta] * procesos, [ls[len(ls) * i // procesos:len(ls) * (i + 1) // procesos] for i in range(procesos)]))
    print(f"{sum(x[0] for x in r)} MIDI, {sum(x[1] for x in r)} eventos: {sum(x[2] for x in r)} distintos")
    return sum(x[2] for x in r)


def _tramo(carpeta: Path, lineas: list[str]) -> tuple[int, int, int]:
    mal = total = ev = 0; ultimo = None; tmp = Path(tempfile.mkdtemp()) / "x.mid"
    for l in lineas:
        n, ruta, tempo, cuant, proyecto, bend, pista = l.split("|")
        tempo, proyecto = (struct.unpack("<d", struct.pack("<q", int(x)))[0] for x in (tempo, proyecto)); cuant, bend, pista = cuant == "1", int(bend), int(pista)
        if ruta != ultimo: d, ps = leer(ruta); ultimo = ruta
        r = d["ritmo"]
        rej = midi.Rejilla(np.array(r["pulsos"]), np.array(r["fuertes"]), manual=tempo, duracion=d["duracion"]) if tempo else midi.Rejilla.__new__(midi.Rejilla)
        if not tempo:
            a = r["auto"]; rej.t, rej.periodo, rej.bpm, rej.desfase, rej.compas = np.array(a["pulsos"]), a["periodo"], 60 / a["periodo"], a["desfase"], a["compas"]
        q = midi.cuantizar(ps, rej) if cuant else ps
        todas = q; q = q if pista < 0 else [q[pista]]
        if cuant: midi.escribir(q, tmp, rej.bpm, rej.compas, en_pulsos=True, bends=False, total=rej.pulso(d["duracion"]), todas=todas)
        else: midi.escribir(q, tmp, proyecto or rej.bpm, rej.compas, en_pulsos=False, rango=bend, total=d["duracion"], todas=todas)
        a, b = eventos(tmp), eventos(carpeta / f"{n}.mid"); total += 1; ev += sum(len(x) for x in a[1:])
        if a != b:
            mal += 1
            if mal <= 6:
                print("DISTINTO", n, Path(ruta).name, dict(tempo=tempo, cuant=cuant, proyecto=proyecto, bend=bend, pista=pista))
                for i, (x, y) in enumerate(zip(a, b)):
                    if x != y:
                        dif = [(u, w) for u, w in zip(x, y) if u != w]; print("  pista", i, "eventos", len(x), len(y), "distintos", len(dif), *dif[:2], sep="\n    "); break
    return total, ev, mal


def motor(carpeta: Path) -> int:
    """Los MIDI que escribió el motor en cada conversión tienen que estar, idénticos, entre los que ha escrito el plugin."""
    mal = 0; grupos: dict[str, list] = {}
    for l in (carpeta / "indice.txt").read_text(encoding="utf-8").splitlines():
        n, ruta, _, cuant, _, _, pista = l.split("|")
        if pista == "-1": grupos.setdefault(ruta, []).append((cuant, carpeta / f"{n}.mid"))
    for ruta, fs in grupos.items():
        d = json.loads(Path(ruta).read_text(encoding="utf-8"))
        for c, clave in (("0", "fiel"), ("1", "cuantizado")):
            if not Path(d.get(clave, "")).is_file(): continue
            e = eventos(Path(d[clave])); bien = any(eventos(f) == e for k, f in fs if k == c); mal += not bien
            print("OK  " if bien else "MAL ", Path(ruta).parent.name.ljust(12), clave.ljust(10), sum(len(x) for x in e[1:]), "eventos")
    return mal


if __name__ == "__main__":
    if sys.argv[1] == "motor": sys.exit(1 if motor(Path(sys.argv[2])) else 0)
    if sys.argv[1] == "inventar": inventar(Path(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) > 3 else 60)
    else: sys.exit(1 if comparar(Path(sys.argv[2])) else 0)
