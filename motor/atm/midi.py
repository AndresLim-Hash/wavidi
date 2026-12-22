"""Tempo, cuantización y escritura del MIDI."""
from __future__ import annotations

from pathlib import Path

import mido
import numpy as np

from .base import MODELOS, Nota, Pista, dispositivo, liberar

PPQ = 960
RANGO_BEND = 2.0


def detectar_ritmo(audio: np.ndarray, sr: int) -> tuple[np.ndarray, np.ndarray]:
    from beat_this.inference import Audio2Beats
    m = Audio2Beats(checkpoint_path=str(MODELOS / "beat_this-final0.ckpt"), device=dispositivo(), dbn=False)
    pulsos, fuertes = m(audio.T, sr)
    del m
    liberar()
    return np.asarray(pulsos, float), np.asarray(fuertes, float)


def _tempo_constante(p: np.ndarray, per: float) -> tuple[float, float, float]:
    """Busca p ~ b + a*k aunque falten o sobren pulsos. Devuelve a, b y la fracción que encaja a +-45 ms."""
    mejor = (per, float(p[0]), 0.0)
    if len(p) < 8:
        return mejor
    # Barrido fino del periodo alrededor de la mediana; la fase sale de la media circular.
    for a in per * np.linspace(0.96, 1.04, 1601):
        z = np.mean(np.exp(2j * np.pi * p / a))
        b = float(np.angle(z) / (2 * np.pi) * a)
        if abs(z) > mejor[2]:
            mejor = (float(a), b, float(abs(z)))
    a, b, _ = mejor
    for _ in range(3):
        k = np.round((p - b) / a)
        ok = np.abs(p - b - a * k) < 0.045
        if ok.sum() < 8:
            break
        a, b = np.polyfit(k[ok], p[ok], 1)
    ok = np.abs(p - b - a * np.round((p - b) / a)) < 0.045
    return float(a), float(b), float(ok.mean())


class Rejilla:
    """Convierte segundos en pulsos siguiendo los pulsos detectados."""

    def __init__(self, pulsos: np.ndarray, fuertes: np.ndarray, bpm: float | None = None):
        if len(pulsos) < 4:
            # Sin pulso claro: rejilla fija al tempo del proyecto.
            per = 60.0 / (bpm or 120.0)
            pulsos, fuertes = np.arange(8) * per, np.array([0.0])
            self.detectada = False
        else:
            self.detectada = True
        per = float(np.median(np.diff(pulsos)))
        a, b, dentro = _tempo_constante(pulsos, per)
        # Con metrónomo, una rejilla perfectamente regular es más exacta que los pulsos sueltos (resolución de 20 ms).
        self.estable = self.detectada and dentro > 0.85
        if self.estable:
            bpm_ = 60.0 / a
            if abs(bpm_ - round(bpm_)) < 0.06:
                a = 60.0 / round(bpm_)
                b = float(np.median(pulsos - a * np.round((pulsos - b) / a)))
            k0, k1 = round((pulsos[0] - b) / a), round((pulsos[-1] - b) / a)
            pulsos = b + a * np.arange(k0, k1 + 1)
            per = a
        self.t = pulsos
        self.periodo = per
        self.bpm = 60.0 / per
        idx = [int(np.argmin(np.abs(self.t - f))) for f in fuertes]
        dif = np.diff(idx)
        dif = dif[(dif >= 2) & (dif <= 7)]
        self.compas = int(np.bincount(dif).argmax()) if len(dif) else 4
        # Fase del compás por mayoría: el primer tiempo fuerte detectado puede ser erróneo.
        primero = int(np.bincount([i % self.compas for i in idx]).argmax()) if idx else 0
        # Desplazamiento para que los tiempos fuertes caigan al principio de compás, sin posiciones negativas.
        antes = int(np.ceil(max(0.0, self.t[0]) / self.periodo))
        self.desfase = antes
        while (self.desfase + primero) % self.compas:
            self.desfase += 1

    def pulso(self, s: float) -> float:
        t = self.t
        if s < t[0]:
            x = (s - t[0]) / self.periodo
        elif s > t[-1]:
            x = len(t) - 1 + (s - t[-1]) / self.periodo
        else:
            x = float(np.interp(s, t, np.arange(len(t))))
        return max(0.0, x + self.desfase)


def cuantizar(pistas: list[Pista], rej: Rejilla) -> list[Pista]:
    """Ajusta los ataques a semicorcheas o tresillos, lo que mejor encaje en cada pulso."""
    todos = [rej.pulso(n.inicio) for p in pistas for n in p.notas]
    por_pulso: dict[int, list[float]] = {}
    for x in todos:
        por_pulso.setdefault(int(np.floor(x + 0.08)), []).append(x)
    division = {}
    for b, xs in por_pulso.items():
        err = {d: np.mean([abs(x * d - round(x * d)) / d for x in xs]) for d in (4, 3)}
        # El tresillo solo gana si encaja claramente mejor y hay notas dentro del pulso que lo justifiquen.
        dentro = [x for x in xs if 0.15 < x - b < 0.85]
        division[b] = 3 if len(dentro) >= 2 and err[3] < 0.6 * err[4] else 4
    salida = []
    for p in pistas:
        q = Pista(p.nombre, p.programa, p.bateria)
        vistos: dict[tuple[float, int], Nota] = {}
        for n in p.notas:
            a, f = rej.pulso(n.inicio), rej.pulso(n.fin)
            d = division.get(int(np.floor(a + 0.08)), 4)
            ini = round(a * d) / d
            dur = 1 / d if p.bateria else max(1 / d, round((f - a) * d) / d)
            m = Nota(ini, ini + dur, n.tono, n.vel)
            otra = vistos.get((ini, n.tono))
            if otra:
                otra.fin, otra.vel = max(otra.fin, m.fin), max(otra.vel, m.vel)
            else:
                vistos[(ini, n.tono)] = m
        q.notas = sorted(vistos.values(), key=lambda n: (n.inicio, n.tono))
        q.pedal = [(round(rej.pulso(a) * 4) / 4, round(rej.pulso(b) * 4) / 4) for a, b in p.pedal]
        q.pedal = [(a, b) for a, b in q.pedal if b > a]
        salida.append(q)
    return salida


def _sin_solapes(notas: list[Nota]) -> list[tuple[float, float, Nota]]:
    """Recorta una nota cuando vuelve a sonar el mismo tono: el MIDI no admite dos a la vez en un canal."""
    sal, ultimo = [], {}
    for n in sorted(notas, key=lambda n: n.inicio):
        if n.tono in ultimo:
            i = ultimo[n.tono]
            a, b, m = sal[i]
            if b > n.inicio:
                sal[i] = (a, n.inicio, m)
        ultimo[n.tono] = len(sal)
        sal.append((n.inicio, n.fin, n))
    return [x for x in sal if x[1] > x[0]]


def escribir(pistas: list[Pista], ruta: Path, bpm: float, compas: int, en_pulsos: bool, bends: bool = True) -> None:
    """en_pulsos=False: tiempos en segundos, exactos al tempo `bpm`. True: ya están en pulsos."""
    a_tick = (lambda x: round(x * PPQ)) if en_pulsos else (lambda x: round(x * bpm / 60 * PPQ))
    mid = mido.MidiFile(type=1, ticks_per_beat=PPQ, charset="utf-8")
    maestra = mido.MidiTrack()
    maestra.append(mido.MetaMessage("set_tempo", tempo=round(60e6 / bpm)))
    maestra.append(mido.MetaMessage("time_signature", numerator=compas, denominator=4))
    mid.tracks.append(maestra)
    canales = [c for c in range(16) if c != 9]
    k = 0
    for p in pistas:
        if not p.notas:
            continue
        c = 9 if p.bateria else canales[k % 15]
        k += 0 if p.bateria else 1
        # (tick, orden, mensaje): en el mismo tick, primero apagar, luego control y al final atacar.
        ev: list[tuple[int, int, mido.Message]] = []
        if not p.bateria:
            ev.append((0, 0, mido.Message("program_change", channel=c, program=p.programa)))
        con_bend = bends and any(n.curva for n in p.notas)
        if con_bend:
            for cc, v in ((101, 0), (100, 0), (6, int(RANGO_BEND)), (38, 0), (101, 127), (100, 127)):
                ev.append((0, 0, mido.Message("control_change", channel=c, control=cc, value=v)))
        for a, b, n in _sin_solapes(p.notas):
            ta, tb = a_tick(a), max(a_tick(a) + 1, a_tick(b))
            ev.append((ta, 3, mido.Message("note_on", channel=c, note=n.tono, velocity=n.vel)))
            ev.append((tb, 1, mido.Message("note_off", channel=c, note=n.tono, velocity=0)))
            if con_bend:
                previo = None
                pts = n.curva or [(a, 0.0)]
                for j, (s, d) in enumerate(pts):
                    v = int(np.clip(round(d / RANGO_BEND * 8192), -8192, 8191))
                    if previo is None or abs(v - previo) >= 40:
                        t = ta if j == 0 else a_tick(s)
                        if ta <= t < tb:
                            ev.append((t, 2, mido.Message("pitchwheel", channel=c, pitch=v)))
                            previo = v
        for a, b in p.pedal:
            ev.append((a_tick(a), 2, mido.Message("control_change", channel=c, control=64, value=127)))
            ev.append((a_tick(b), 1, mido.Message("control_change", channel=c, control=64, value=0)))
        ev.sort(key=lambda e: (e[0], e[1]))
        tr = mido.MidiTrack()
        tr.append(mido.MetaMessage("track_name", name=p.nombre))
        ult = 0
        for t, _, m in ev:
            tr.append(m.copy(time=t - ult))
            ult = t
        mid.tracks.append(tr)
    ruta.parent.mkdir(parents=True, exist_ok=True)
    mid.save(ruta)
