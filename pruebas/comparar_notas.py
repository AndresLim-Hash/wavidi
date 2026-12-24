"""Compara las notas de dos conversiones del mismo audio, hechas en ordenadores distintos.

    python comparar_notas.py referencia/resultado.json nueva/resultado.json [mínimo]

Una nota es la misma si coincide el tono y empieza a menos de 50 ms. Falla si coinciden menos que el mínimo (0,95).
"""
import json
import sys


def notas(ruta, bateria):
    with open(ruta, encoding="utf8") as f:
        r = json.load(f)
    return sorted((int(n[2]), float(n[0])) for p in r["pistas"] if bool(p.get("bateria")) == bateria for n in lista(p)), r


def lista(p):
    return [(n["inicio"], n["fin"], n["tono"]) if isinstance(n, dict) else n for n in p["notas"]]


def iguales(a, b, margen=0.05):
    """Empareja en orden, tono a tono: con las dos listas ordenadas es el mayor emparejamiento posible."""
    i = j = n = 0
    while i < len(a) and j < len(b):
        if a[i][0] != b[j][0]:
            i, j = (i + 1, j) if a[i][0] < b[j][0] else (i, j + 1)
        elif abs(a[i][1] - b[j][1]) <= margen:
            i, j, n = i + 1, j + 1, n + 1
        else:
            i, j = (i + 1, j) if a[i][1] < b[j][1] else (i, j + 1)
    return n


minimo, mal = float(sys.argv[3]) if len(sys.argv) > 3 else 0.95, False
for nombre, bat in (("notas", False), ("batería", True)):
    (a, ra), (b, rb) = notas(sys.argv[1], bat), notas(sys.argv[2], bat)
    if not a and not b:
        continue
    n = iguales(a, b)
    f = 2 * n / (len(a) + len(b))
    mal |= f < minimo
    print(f"{nombre}: {len(a)} en la referencia, {len(b)} en la nueva, {n} iguales, coinciden el {100 * f:.1f} %")
print(f"tempo: {ra.get('bpm')} y {rb.get('bpm')}. La nueva, con {rb.get('equipo')}, en {rb.get('segundos')} s")
sys.exit(mal)
