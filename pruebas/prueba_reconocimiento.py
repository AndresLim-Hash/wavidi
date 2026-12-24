"""Comprueba las piezas nuevas del reconocimiento. No mide precisión: de eso se ocupa medir.py.

    python prueba_reconocimiento.py
"""
import sys
from pathlib import Path
import numpy as np
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf-8")
from atm import modelos as m, oido
from atm.base import Nota


def bien(que, ok):
    print("OK  " if ok else "MAL ", que); bien.mal += not ok


bien.mal = 0

from atm import afinacion as af

# Consenso: se queda lo que coincide en 3 de 6 versiones, con valores medianos, y separa dos notas repetidas.
v = [[Nota(1.00 + d, 1.5, 60, 80), Nota(1.30 + d, 1.8, 60, 90)] for d in (0, 0.01, -0.01, 0.005)] + [[Nota(3, 4, 72)], [Nota(3, 4, 72)]]
r = m._acuerdo(v, 3)
bien("consenso: conserva las dos repetidas y quita la nota con dos votos", [n.tono for n in r] == [60, 60])
bien("consenso: el tiempo es el mediano", abs(r[0].inicio - 1.0025) < 1e-6)
bien("consenso: una lista vacía no falla", m._acuerdo([[], [], []], 2) == [])

# Instrumentos de una sola voz: finales de nota y peldaños de un deslizamiento.
SR = 44100
def tocar(tramos, dura):  # (inicio, fin, dB por segundo que pierde sonando); al acabar se apaga en 30 ms
    t = np.arange(int(dura * SR)) / SR; y = np.zeros(len(t))
    for a, b, baja in tramos:
        e = np.where(t < a, 0, 10 ** (-baja * (t - a) / 20)) * np.where(t > b, np.exp(-(t - b) / 0.01), 1)
        y += 0.3 * e * np.sin(2 * np.pi * 80 * t)
    return y.astype("float32")
ns = [Nota(0.5, 1.6, 40), Nota(2.0, 4.9, 40), Nota(5.0, 5.9, 40)]
af.acabar_en_silencio(ns, tocar([(0.5, 0.7, 10), (2.0, 4.9, 7), (5.0, 5.9, 0)], 6), SR, 9.0)
bien(f"finales: la nota corta acaba donde se corta el sonido ({ns[0].fin:.3f} s)", 0.7 <= ns[0].fin < 0.74)
bien("finales: la que se apaga despacio (20 dB) y la que no se corta quedan igual", ns[1].fin == 4.9 and ns[2].fin == 5.9)
ns = [Nota(0.0, 1.0, 40)]; af.arreglar_notas(ns, np.zeros(SR, "float32"), SR, 9.0)
bien("finales: en silencio total no falla ni deja notas al revés", 0 < ns[0].fin <= 1.0)
ns = [Nota(0.0, 1.0, 40), Nota(0.01, 1.2, 47), Nota(0.9, 2.0, 43)]; af.una_a_una(ns)
bien("una a una: acaban donde empieza la siguiente y las simultáneas se respetan", [n.fin for n in ns] == [0.9, 0.9, 2.0])
y = tocar([(0.0, 1.0, 5), (1.0, 2.0, 5)], 2.5)
ns = [Nota(0.0, 0.5, 40), Nota(0.5, 1.0, 40), Nota(1.0, 2.0, 40)]; af.unir_repetidas(ns, y, SR)
bien("repetidas: se unen las dos sin ataque y se respeta la que se vuelve a pulsar", [(n.inicio, n.fin) for n in ns] == [(0.0, 1.0), (1.0, 2.0)])
ns = [Nota(0.0, 0.5, 40), Nota(0.5, 1.0, 41)]; af.unir_repetidas(ns, y, SR)
bien("repetidas: dos tonos distintos no se unen", len(ns) == 2)
t = np.arange(0, 3, af.PASO); per = np.ones(len(t))
def escalera(tonos, cortes): return [Nota(a, b, h) for a, b, h in zip(cortes, cortes[1:], tonos)]
ns = escalera([60, 61, 62, 63, 64], [0, 1.05, 1.15, 1.25, 1.35, 3]); af.quitar_paso(ns, np.interp(t, [1, 1.4], [60.0, 64.0]), per)
bien("peldaños: un deslizamiento de 60 a 64 queda en dos notas pegadas", [n.tono for n in ns] == [60, 64] and ns[0].fin == ns[1].inicio == 1.35)
ns = escalera([60, 61, 62, 63, 64], [0, 1.0, 1.1, 1.2, 1.3, 3]); af.quitar_paso(ns, np.select([t < 1, t < 1.1, t < 1.2, t < 1.3], [60.0, 61, 62, 63], 64.0), per)
bien("peldaños: una escala rápida de verdad se queda entera", len(ns) == 5)
ns = escalera([60, 62, 60], [0, 1.0, 1.1, 3]); af.quitar_paso(ns, np.interp(t, [0.95, 1.05, 1.15], [60.0, 62.0, 60.0]), per)
bien("peldaños: un adorno de ida y vuelta se queda", len(ns) == 3)

# Percusión: cuatro golpes claros de conga y uno dudoso con bongó se nombran igual.
red = np.full((600, 19), 0.002, "float32")
for k in range(5):
    red[100 + 80 * k, 10] = 0.9 if k < 4 else 0.45
red[420, 11] = 0.5
p = oido.percusion(red)
bien("percusión: cinco golpes", len(p) == 5)
bien("percusión: el dudoso toma el nombre de la pista", {c for _, c in p} == {10})
bien("percusión: menos de cuatro golpes no cuentan", oido.percusion(np.where(np.arange(600)[:, None] < 300, red, 0.002)) == [])
bateria = [Nota(1.01, 1.1, 47), Nota(2.2, 2.3, 47)]
bien("un tom que en realidad es la conga se quita, y el que va solo se queda",
     [n.inicio for n in oido.sin_repetir(bateria, [Nota(t, t + 0.1, c) for t, c in p], red)] == [2.2])

# Audio real: lo inaudible no se convierte en batería, y sin la red propia sigue funcionando como antes.
rng = np.random.default_rng(0)
bien("batería: silencio", m.bateria(np.zeros((2, 44100 * 4), "float32"), 44100).notas == [])
resto = (rng.standard_normal((2, 44100 * 6)) * 1e-3).astype("float32")
bien("batería: restos de la separación a -60 dB", len(m.bateria(resto, 44100).notas) == 0)
bombo = np.zeros((2, 44100 * 6), "float32"); t = np.arange(8000) / 44100
for k in range(8):
    a = 22050 + k * 26460; bombo[:, a:a + 8000] += (np.sin(2 * np.pi * (50 * t + 4 * (1 - np.exp(-t * 40)))) * np.exp(-t * 18) * 0.8).astype("float32")
a, b = m.bateria(bombo, 44100).notas, m.bateria(bombo, 44100).notas
bien("batería: 8 bombos en su sitio", sum(n.tono == 36 and min(abs(n.inicio - 0.5 - 0.6 * k) for k in range(8)) < 0.02 for n in a) == 8)
bien("batería: dos conversiones iguales dan lo mismo", [(n.inicio, n.tono, n.vel) for n in a] == [(n.inicio, n.tono, n.vel) for n in b])
# Se suben 12 dB como mucho: más arriba, los restos de una separación empezarían a parecer golpes.
g = m.bateria(bombo * 0.2, 44100).notas
bien("batería: 14 dB más flojo, mismos bombos", sum(n.tono == 36 for n in g) == 8)
guarda = oido.MODELOS; oido.MODELOS = Path("no-existe")
s = m.bateria(bombo, 44100).notas  # solo ADTOF, que de estos bombos sintéticos oye tres
bien("batería: sin el modelo propio no falla y usa el método anterior", 0 < len(s) < 8 and all(n.tono == 36 for n in s))
oido.MODELOS = guarda
# Audios largos: la red de batería no admite más de 10:55 de una vez. Un golpe cada segundo durante 25 minutos, y en los cortes también.
bien("a trozos: sale cada trama en su sitio", all((oido.a_trozos(lambda a, b: np.arange(a, b)[:, None], n)[:, 0] == np.arange(n)).all() for n in (1, 60000, 60001, 116000, 150000)))
dura = 25 * 60; x = np.zeros(SR * dura, np.float32); t = np.arange(int(0.25 * SR)) / SR
bombo = (0.8 * np.exp(-t * 18) * np.sin(2 * np.pi * (50 * t + 2.5 * (1 - np.exp(-t * 45))))).astype(np.float32)
for i in range(1, dura - 1): x[i * SR:i * SR + len(bombo)] += bombo
g = [n.inicio for n in m.bateria(np.stack([x, x]), SR).notas if n.tono == 36]
bien(f"25 minutos de bombo: {len(g)} golpes de {dura - 2}, todos en su sitio", len(g) == dura - 2 and all(abs(q - round(q)) < 0.03 for q in g))

print("TODO BIEN" if not bien.mal else f"{bien.mal} FALLOS"); sys.exit(bien.mal)
