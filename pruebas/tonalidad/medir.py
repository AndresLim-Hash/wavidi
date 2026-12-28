"""Cuánto acierta la tonalidad calculada de las notas, con piezas cuya tonalidad está en el título (MAESTRO) y con las armaduras de babyslakh.
   motor/venv/Scripts/python.exe pruebas/tonalidad/medir.py"""
import csv, glob, re, sys
from concurrent.futures import ProcessPoolExecutor
import mido, numpy as np
M = "datos/piano_separado/midi_zip/maestro-v3.0.0/"
PC = dict(C=0, D=2, E=4, F=5, G=7, A=9, B=11)
PERFILES = {
 "krumhansl": ([6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88], [6.33,2.68,3.52,5.38,2.6,3.53,2.54,4.75,3.98,2.69,3.34,3.17]),
 "temperley": ([5,2,3.5,2,4.5,4,2,4.5,2,3.5,1.5,4], [5,2,3.5,4.5,2,4,2,4.5,3.5,2,1.5,4]),
 "albrecht": ([.238,.006,.111,.006,.137,.094,.016,.214,.009,.080,.008,.081], [.220,.006,.104,.123,.019,.103,.012,.214,.062,.022,.061,.052])}

def notas(f):
    t, on, sal = 0.0, {}, []
    for m in mido.MidiFile(f):
        t += m.time
        if m.type == "note_on" and m.velocity > 0 and m.channel != 9: on[m.channel, m.note] = t
        elif m.type in ("note_on", "note_off") and (m.channel, m.note) in on: sal.append((on.pop((m.channel, m.note)), t, m.note))
    return sal

def rango(h, p):
    v = []
    for modo in (0, 1):
        for r in range(12): v.append((float(np.corrcoef(h, np.roll(p[modo], r))[0, 1]), r, modo))
    return sorted(v, reverse=True)

def una(x):
    f, r, modo = x
    try: n = notas(f)
    except Exception: return None
    sal = {}
    for tramo in (30, 90, 1e9):
        q = [a for a in n if a[0] < tramo]
        for tope in (0, 1.0):
            h = np.zeros(12)
            for a, b, p in q: h[p % 12] += min(b - a, tope) if tope else b - a
            if h.sum() == 0: continue
            for k, p in PERFILES.items(): sal[tramo, tope, k] = rango(h, p)[:2]
    return x, sal

if __name__ == "__main__":
    piezas = []
    for l in csv.DictReader(open(M + "maestro-v3.0.0.csv", encoding="utf8")):
        t = l["canonical_title"]
        k = re.findall(r"\bin ([A-G])[ -]?(flat|sharp|#|b)?[ -]?(major|minor|Major|Minor)\b", t)
        if len(k) == 1: piezas.append((M + l["midi_filename"], (PC[k[0][0]] + {"flat": -1, "b": -1, "sharp": 1, "#": 1}.get(k[0][1], 0)) % 12, int(k[0][2].lower() == "minor")))
    if len(sys.argv) > 1: piezas = piezas[::int(sys.argv[1])]
    with ProcessPoolExecutor(8) as e: res = [x for x in e.map(una, piezas, chunksize=4) if x]
    print(len(res), "piezas con la tonalidad en el título")
    for c in res[0][1]:
        ok = rel = 0; margen = []
        for (f, r, m), s in res:
            if c not in s: continue
            (a, r1, m1), (b, _, _) = s[c]
            bien = (r1, m1) == (r, m); ok += bien
            rel += not bien and (r1 + (3 if m1 else 0)) % 12 == (r + (3 if m else 0)) % 12
            margen.append((a - b, a, bien))
        linea = f"{str(c[0]):>6} s tope {c[1]} {c[2]:10} acierta {ok/len(res):.3f}  relativa {rel/len(res):.3f} |"
        for u in (.03, .05, .08, .12): 
            z = [x[2] for x in margen if x[0] >= u]; linea += f" margen>{u}: {np.mean(z) if z else 0:.2f} en {len(z)/len(res):.2f} "
        print(linea)
