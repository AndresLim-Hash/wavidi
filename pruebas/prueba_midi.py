"""Pruebas de tempo, cuantización y escritura con casos de solución conocida."""
import sys, tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parents[1] / "motor"))
import numpy as np, mido, pretty_midi
from atm.base import Nota, Pista
from atm import midi as M
rng = np.random.default_rng(1)
def pulsos(bpm, n, t0, compas=4, quita=0.0):
    t = t0 + np.arange(n) * 60 / bpm; r = np.round((t + rng.normal(0, .008, n)) / .02) * .02
    keep = rng.random(n) >= quita
    return r[keep], r[::compas][keep[::compas]]
for bpm in (63, 80, 97.5, 120, 150, 174):
    for compas in (3, 4):
        r = M.Rejilla(*pulsos(bpm, 200, 1.37, compas, .05))
        assert r.estable and abs(r.bpm - bpm) < .05 and r.compas == compas, (bpm, compas, r.bpm, r.compas, r.estable)
        x = r.pulso(1.37); assert abs(x - round(x)) < .05 and round(x) % compas == 0, (bpm, x)
# Tempo que se acelera: no debe declararse estable y cada pulso cae en un entero.
t = np.cumsum(np.linspace(.6, .45, 150)); r = M.Rejilla(t, t[::4]); assert not r.estable
assert max(abs(r.pulso(s) - round(r.pulso(s))) for s in t) < 1e-6
# Semicorcheas y tresillos con error humano de ~10 ms vuelven a su sitio.
r = M.Rejilla(*pulsos(100, 64, .5)); per = .6
buenos = [(k, k + f) for k in range(4, 40) for f in ((0, 1/3, 2/3) if k % 8 == 0 else (0, .25, .5, .75))]
ns = [Nota(.5 + b * per + rng.normal(0, .010), .5 + b * per + .1, 60) for _, b in buenos]
q = M.cuantizar([Pista("x", notas=ns)], r)[0].notas; d = r.pulso(.5)
ac = np.mean([min(abs(n.inicio - round(d) - b) for n in q) < 1e-6 for _, b in buenos]); assert ac > .97, ac
# Pulsos de más: un golpe doble a 80 ms se quita (el menos seguro) y el tiempo fuerte pasa al que queda; una música rápida de verdad no se toca.
t = np.arange(20) * .5; dobles = np.sort(np.append(t, [2.08, 6.42])); fz = np.where(np.isin(dobles, t), 3., 1.)
p, q = M.limpiar_pulsos(dobles, np.array([2.08, 4.0]), fz); assert np.allclose(p, t) and np.allclose(q, [2, 4])
t = np.sort(np.concatenate([np.arange(40) * .4, 8 + np.arange(1, 25) * .08])); p, _ = M.limpiar_pulsos(t, t[:1], np.where(np.abs(t / .4 - np.round(t / .4)) < 1e-6, 3., 1.))
assert np.diff(p).min() >= .15 and abs(np.median(np.diff(p)) - .4) < 1e-6 and len(p) == 40  # una ráfaga larga de pulsos falsos
for paso in (.2, .5): t = np.arange(40) * paso; assert len(M.limpiar_pulsos(t, t[::4], np.ones(40))[0]) == 40
t = np.delete(np.arange(30) * .75, [2, 5, 6, 9, 12, 15, 16, 20, 23]); assert len(M.limpiar_pulsos(t, t[:1], np.ones(len(t)))[0]) == len(t)  # faltan pulsos: los que hay valen
assert len(M.limpiar_pulsos([], [], [])[0]) == 0 and len(M.limpiar_pulsos([1., 1.05], [1.], [1, 2])[0]) == 2
# Sin pulso: usa el tempo del proyecto.
assert M.Rejilla(np.array([]), np.array([]), 90).bpm == 90
# Escritura: notas repetidas solapadas, nunca una nota colgada, 18 pistas sin invadir el canal de batería.
ps = [Pista(f"p{i}", i, notas=[Nota(0, 1, 60), Nota(.5, 1.5, 60), Nota(.5, .5001, 64)]) for i in range(18)] + [Pista("b", bateria=True, notas=[Nota(0, .1, 36)])]
f = Path(tempfile.mkdtemp()) / "x.mid"; M.escribir(ps, f, 123.4, 3, False); m = mido.MidiFile(f)
for tr in m.tracks[1:]:
    on = set()
    for e in tr:
        assert e.time >= 0
        if e.type == "note_on" and e.velocity: assert e.note not in on; on.add(e.note)
        elif e.type == "note_off": on.discard(e.note)
    assert not on
    assert all((e.channel == 9) == (tr.name == "b") for e in tr if hasattr(e, "channel"))
# Todas las pistas acaban a la vez, en un final de compás, también si se lleva una sola: si no, en bucle se desfasan.
def finales(ps, total, compas=4, **k):
    M.escribir(ps, f, 120, compas, False, total=total, **k); return [sum(e.time for e in t if e.type != "end_of_track") / 960 for t in mido.MidiFile(f).tracks[1:]]  # Live no mira la marca de fin
corta, larga = Pista("a", notas=[Nota(0, 1, 60)]), Pista("b", notas=[Nota(0, 7.9, 62)])
assert finales([corta, larga], 8.0) == [16, 16] and finales([corta], 8.0, todas=[corta, larga]) == [16] and finales([corta], 8.0) == [16]
assert finales([corta], 8.04) == [16] and finales([corta], 8.3) == [20] and finales([corta], 8.0, 3) == [18]  # sobran 40 ms: es un bucle de 4 compases
assert finales([Pista("a", notas=[Nota(7.5, 8.1, 60)])], 8.0) == [16]  # la última nota no alarga el bucle
assert finales([Pista("a", notas=[Nota(8.1, 9, 60)])], 8.0) == [20]    # pero ninguna se pierde
M.escribir(ps, f, 123.4, 3, False)
s = [n.start for n in pretty_midi.PrettyMIDI(str(f)).instruments[0].notes if n.pitch == 60]; assert abs(s[1] - .5) < 1e-3
# Orden de confianza del tempo.
r = M.Rejilla(*pulsos(80, 100, .3), manual=91.5, duracion=80); assert (r.bpm, r.compas, r.origen) == (91.5, 4, "manual")
r = M.Rejilla(*pulsos(100, 64, .5, 3), manual=100, duracion=40); assert r.compas == 3 and abs(r.pulso(.5) % 3) < .02
r = M.Rejilla(np.array([1.1, 1.8, 4.3, 5., 8.]), np.array([1.1]), 100, nombre="Hook_115_Em", duracion=20 * 60 / 115); assert (r.bpm, r.origen) == (115, "nombre")
r = M.Rejilla(*pulsos(122, 64, .5), 90, nombre="tema 77", duracion=31.3); assert abs(r.bpm - 122) < .1 and r.origen == "detectado"
r = M.Rejilla(*pulsos(120, 16, .01), duracion=8); assert abs(r.pulso(.01)) < .03  # sin compás de retraso
print("prueba_midi: correcto")
