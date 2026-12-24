"""Contrasta lo que WAVIDI enseña como «dentro del MIDI» con lo que otro lector (mido) encuentra en el archivo que se lleva al DAW.

    AtmTests afinacion vista carpeta resultado.json...
    python prueba_vista_midi.py carpeta/leido.json
"""
import json, sys
import mido, numpy as np

casos = json.load(open(sys.argv[1], encoding="utf8")); mal = notas = bends = 0
for c in casos:
    m = mido.MidiFile(c["archivo"], charset="utf-8"); bpm = next(60e6 / e.tempo for e in m.tracks[0] if e.type == "set_tempo")
    t = np.array(c["pulsos"])
    def seg(tick):
        x = tick / m.ticks_per_beat
        if not c["cuantizado"]: return x * 60 / bpm
        x -= c["desfase"]
        if len(t) < 2: return x * c["periodo"]
        return float(np.interp(x, np.arange(len(t)), t)) if 0 <= x <= len(t) - 1 else (t[0] + x * c["periodo"] if x < 0 else t[-1] + (x - len(t) + 1) * c["periodo"])
    for tr, (nombre, ns, bs, rango) in zip(m.tracks[1:], c["pistas"], strict=True):
        k, ab, n2, b2, r, rpn = 0, {}, [], [], 0, {}
        for e in tr:
            k += e.time
            if e.type == "note_on" and e.velocity: ab[e.note] = len(n2); n2.append([seg(k), seg(k), e.note, e.velocity])
            elif e.type in ("note_on", "note_off") and e.note in ab: n2[ab.pop(e.note)][1] = seg(k)
            elif e.type == "control_change":
                rpn[e.control] = e.value
                if e.control == 6 and rpn.get(101) == 0 and rpn.get(100) == 0: r = e.value
            elif e.type == "pitchwheel": b2.append([seg(k), e.pitch / 8192 * (r or 2)])
        igual = lambda a, b: len(a) == len(b) and (not a or np.abs(np.array(a, float) - np.array(b, float)).max() < 1e-6)
        bien = r == rango and nombre == tr.name and igual(ns, n2) and igual(bs, b2); mal += not bien; notas += len(ns); bends += len(bs)
        if not bien: print("DISTINTO", c["archivo"], nombre, len(ns), len(n2), len(bs), len(b2), rango, r)
print(f"{len(casos)} MIDI, {notas} notas y {bends} cambios de pitch bend:", "TODO CORRECTO" if not mal else f"{mal} MAL")
sys.exit(mal > 0)
