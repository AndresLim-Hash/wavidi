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
s = [n.start for n in pretty_midi.PrettyMIDI(str(f)).instruments[0].notes if n.pitch == 60]; assert abs(s[1] - .5) < 1e-3
print("prueba_midi: correcto")
