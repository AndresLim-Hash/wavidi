"""Tempo, cuantización y escritura del MIDI."""
from __future__ import annotations

import re
from pathlib import Path

import mido
import numpy as np

from .base import MODELOS, Nota, Pista, dispositivo, liberar

PPQ = 960
RANGOS = (2, 12, 24, 48)


def rango_necesario(p: Pista) -> int:
    """El menor rango de pitch bend habitual que recoge toda la curva de la pista."""
    m = max((abs(d) for n in p.notas for _, d in n.curva or ()), default=0.0)
    return next((r for r in RANGOS if m <= r + 0.05), RANGOS[-1])


def limpiar_pulsos(pulsos: np.ndarray, fuertes: np.ndarray, fuerza: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Quita los pulsos de más. En un piano tocado con libertad, el detector da por pulso dos ataques seguidos, a veces a 80 ms.

    De cada pareja demasiado junta para lo que hay alrededor se queda el más seguro. No hay un tope fijo de tempo: hay música
    escrita a más de 300 pulsos por minuto. Un pulso que parte su intervalo por la mitad es bueno: lo que falta son otros.
    `fuerza`: seguridad del detector en cada pulso. Medido con pruebas/medir_pulsos.py.
    """
    p, f = np.asarray(pulsos, float), np.asarray(fuerza, float)
    sigue = True
    while sigue and len(p) > 8:
        sigue = False
        d, c = np.diff(p), (p[1:] + p[:-1]) / 2
        r = d / [np.median(d[np.abs(c - x) < 10]) for x in c]  # lo normal en los 10 s de antes y de después
        r[d < 0.15] -= 100  # tan juntos no son dos pulsos, por muchos que haya seguidos
        for i in np.argsort(r, kind="stable"):
            if r[i] >= 0.55:
                break
            j = i if f[i] < f[i + 1] else i + 1
            if d[i] >= 0.15 and 0 < j < len(p) - 1 and min(d[j - 1], d[j]) >= 0.85 * max(d[j - 1], d[j]):
                continue
            p, f, sigue = np.delete(p, j), np.delete(f, j), True
            break
    fuertes = np.asarray(fuertes, float)
    if len(p) and len(fuertes):  # un tiempo fuerte sobre un pulso quitado pasa al de al lado
        cerca = p[np.abs(p[:, None] - fuertes).argmin(0)]
        fuertes = np.unique(cerca[np.abs(cerca - fuertes) < 0.15])
    return p, fuertes


def detectar_ritmo(audio: np.ndarray, sr: int) -> tuple[np.ndarray, np.ndarray]:
    from beat_this.inference import Audio2Frames
    from beat_this.model.postprocessor import Postprocessor
    m = Audio2Frames(checkpoint_path=str(MODELOS / "beat_this-final0.ckpt"), device=dispositivo())
    golpe, fuerte = m(audio.T, sr)
    pulsos, fuertes = Postprocessor("minimal")(golpe, fuerte)
    golpe = golpe.cpu().numpy()
    del m
    liberar()
    return limpiar_pulsos(pulsos, fuertes, golpe[np.round(np.asarray(pulsos) * 50).astype(int).clip(0, len(golpe) - 1)] if len(pulsos) else [])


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


def regularidad(p: np.ndarray) -> float:
    """Fracción de intervalos entre pulsos que se parecen al anterior: distingue un pulso real de detecciones sueltas."""
    d = np.diff(p)
    return float(np.mean(np.abs(d[1:] / d[:-1] - 1) < 0.25)) if len(d) > 2 and d.min() > 0 else 0.0


def _misma(x: float, y: float, tol: float) -> bool:
    """¿Son el mismo tempo, salvo que uno sea el doble del otro?"""
    return any(abs(x * k / y - 1) < tol for k in (0.5, 1.0, 2.0))


def tempo_en_nombre(nombre: str, duracion: float, detectado: float | None) -> tuple[float, bool] | None:
    """Tempo escrito en el nombre del archivo, solo si algo más lo confirma. Devuelve (bpm, mide compases exactos)."""
    posibles = []
    for m in re.finditer(r"(?<![\d.])(\d{2,3}(?:\.\d+)?)(?![\d.]*\d)", nombre):
        v = float(m[1])
        if not 60 <= v <= 200:
            continue
        pulsos = duracion * v / 60
        exacto = duracion < 120 and pulsos > 1.9 and (abs(pulsos - 4 * round(pulsos / 4)) < 0.03
                                                      or abs(pulsos - round(pulsos)) < 0.01)
        escrito = bool(re.match(r"[ _-]?bpm", nombre[m.end():], re.I) or re.search(r"bpm[ _-]?$", nombre[:m.start()], re.I))
        if exacto or (_misma(v, detectado, 0.015) if detectado else escrito):
            posibles.append((exacto + escrito, v, exacto))
    if not posibles:
        return None
    _, v, exacto = max(posibles, key=lambda x: x[0])
    return v, exacto


def _encaja(ataques, per: float) -> bool:
    """¿Caen los ataques en las semicorcheas de una rejilla que empieza en 0, más de lo que lo harían por azar?"""
    x = np.asarray(ataques, float)
    return len(x) >= 6 and len(x) * float(np.mean(np.cos(2 * np.pi * x / (per / 4)))) ** 2 > 3.0 \
        and float(np.mean(np.cos(2 * np.pi * x / (per / 4)))) > 0.25


class Rejilla:
    """Convierte segundos en pulsos.

    Orden de confianza: tempo escrito a mano, nombre del archivo confirmado, pulso detectado con claridad,
    tempo del proyecto y, en último caso, los pulsos dudosos.
    """

    def __init__(self, pulsos: np.ndarray, fuertes: np.ndarray, bpm: float | None = None, *,
                 manual: float | None = None, nombre: str = "", duracion: float = 0.0, ataques=()):
        pulsos, fuertes = np.asarray(pulsos, float), np.asarray(fuertes, float)
        n = len(pulsos)
        dif = np.diff(pulsos)
        reg = regularidad(pulsos)
        per = float(np.median(dif)) if n > 1 else 0.5
        a, b, dentro = _tempo_constante(pulsos, per) if n >= 4 else (per, 0.0, 0.0)
        firme = dentro > 0.85 and reg >= 0.6
        corto = 4 <= n < 8 and float(np.std(dif) / np.mean(dif)) < 0.06
        claro = (firme and reg >= 0.8) or corto
        # Lo detectado, tal cual: con esto el plugin puede rehacer la rejilla a otro tempo (src/Exportador.cpp, conTempo).
        self.ritmo = {"pulsos": pulsos.tolist(), "fuertes": fuertes.tolist(), "paso": float(a), "claro": bool(claro)}
        self.estable = firme
        self.detectada = firme or corto or n >= 8

        fijo, fase = None, None
        escrito = tempo_en_nombre(nombre, duracion, 60 / a if claro else None) if nombre else None
        if manual:
            fijo, self.origen = manual, "manual"
        elif escrito:
            fijo, self.origen = escrito[0], "nombre"
            fase = 0.0 if escrito[1] else None  # un loop de compases exactos empieza en el primer tiempo
        elif claro:
            self.origen = "detectado"
            if bpm and abs(60 / a / bpm - 1) < (0.03 if corto else 0.005):
                fijo = bpm
        elif bpm and (n < 8 or _encaja(ataques, 60 / bpm)):
            fijo, self.origen = bpm, "proyecto"
            fase = 0.0
        elif self.detectada:
            self.origen = "detectado" if firme else "variable"
        else:
            fijo, fase, self.origen = 120.0, 0.0, "ninguno"

        if fijo:
            nuevo = 60 / fijo
            if fase is None and claro and _misma(60 / a, fijo, 0.005):
                x = pulsos / nuevo
                fase = float(np.angle(np.mean(np.exp(2j * np.pi * x))) / (2 * np.pi) * nuevo)
                if abs(a / nuevo - 1) > 0.25:  # los pulsos van al doble o a la mitad: basta con uno que caiga en la rejilla
                    fase = float(pulsos[0] % nuevo)
            fase = fase or 0.0
            fin = max(duracion, float(pulsos[-1]) if n else 0.0, 8 * nuevo)
            t = fase + nuevo * np.arange(int(np.ceil((fin - fase) / nuevo)) + 1)
            t = t[t > -0.1 * nuevo]
            # Los tiempos fuertes solo valen si el pulso detectado va a este mismo tempo; si no, 4/4 desde el principio.
            if claro and abs(60 / a / fijo - 1) < 0.005 and self.origen != "nombre":
                fuertes = np.array([f for f in fuertes if np.min(np.abs(t - f)) < 0.07])
            elif fase and n:
                fuertes = np.array([x for x in pulsos if np.min(np.abs(t - x)) < 0.07][:1])
            else:
                fuertes = t[:1]
            if not len(fuertes):
                fuertes = t[:1]
            pulsos, per = t, nuevo
            self.estable = True
        elif firme:
            # Con metrónomo, una rejilla perfectamente regular es más exacta que los pulsos sueltos (resolución de 20 ms).
            if abs(60 / a - round(60 / a)) < 0.06:
                a = 60.0 / round(60 / a)
                b = float(np.median(pulsos - a * np.round((pulsos - b) / a)))
            k0, k1 = round((pulsos[0] - b) / a), round((pulsos[-1] - b) / a)
            pulsos, per = b + a * np.arange(k0, k1 + 1), a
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
        # Una décima de pulso de margen: un primer pulso en 0,01 s no debe retrasar todo un compás.
        antes = max(0, int(np.ceil(self.t[0] / self.periodo - 0.1)))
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


def _ligar(notas: list[tuple[float, float, Nota]]) -> list[tuple[float, float, Nota]]:
    """Con pitch bend, una nota acaba donde empieza la siguiente si se pisan por muy poco: el bend es de todo el canal y le daría un tirón."""
    return [(a, s[0] if s and s[2].curva and a < s[0] < b <= s[0] + 0.03 else b, n) for (a, b, n), s in zip(notas, [*notas[1:], None])]


def escribir(pistas: list[Pista], ruta: Path, bpm: float, compas: int, en_pulsos: bool, bends: bool = True,
             rango: int | None = None, total: float | None = None, todas: list[Pista] | None = None) -> None:
    """en_pulsos=False: tiempos en segundos, exactos al tempo `bpm`. True: ya están en pulsos.
    rango: semitonos del pitch bend; None elige el menor que recoge toda la curva de cada pista.
    total: duración del audio, en la misma unidad que las notas. Con ella todas las pistas acaban a la vez, en un final de compás:
    los DAW cortan cada clip en su última nota, y en bucle se irían desfasando. todas: las del resultado, si solo se escriben algunas."""
    a_tick = (lambda x: round(x * PPQ)) if en_pulsos else (lambda x: round(x * bpm / 60 * PPQ))
    mid = mido.MidiFile(type=1, ticks_per_beat=PPQ, charset="utf-8")
    maestra = mido.MidiTrack()
    maestra.append(mido.MetaMessage("set_tempo", tempo=round(60e6 / bpm)))
    maestra.append(mido.MetaMessage("time_signature", numerator=compas, denominator=4))
    mid.tracks.append(maestra)
    compas_tick = compas * PPQ
    # Un audio que se pasa por muy poco de un compás exacto es un bucle de ese largo.
    fin = max(1, -(-(a_tick(total) - PPQ // 10) // compas_tick)) * compas_tick if total is not None else None
    recorte = lambda a, b: fin if fin is not None and a < fin < b <= fin + PPQ // 2 else b
    ligar = _ligar if bends and not en_pulsos else (lambda x: x)
    tramos = lambda p: [(a_tick(a), recorte(a_tick(a), max(a_tick(a) + 1, a_tick(b))), n) for a, b, n in ligar(_sin_solapes(p.notas))]
    pedales = lambda p: [(a_tick(a), recorte(a_tick(a), a_tick(b))) for a, b in p.pedal]
    if fin is not None:
        ultimo = max([x[1] for p in todas or pistas for x in tramos(p) + pedales(p)], default=0)
        final = max(fin, -(-ultimo // compas_tick) * compas_tick)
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
        rb = rango or rango_necesario(p)
        if con_bend:
            for cc, v in ((101, 0), (100, 0), (6, rb), (38, 0), (101, 127), (100, 127)):
                ev.append((0, 0, mido.Message("control_change", channel=c, control=cc, value=v)))
        for ta, tb, n in tramos(p):
            ev.append((ta, 3, mido.Message("note_on", channel=c, note=n.tono, velocity=n.vel)))
            ev.append((tb, 1, mido.Message("note_off", channel=c, note=n.tono, velocity=0)))
            if con_bend:
                previo = None
                pts = n.curva or [(0.0, 0.0)]
                for j, (s, d) in enumerate(pts):
                    v = int(np.clip(round(d / rb * 8192), -8192, 8191))
                    if previo is None or abs(v - previo) >= max(2, 80 // rb):
                        t = ta if j == 0 else a_tick(s)
                        if ta <= t < tb:
                            ev.append((t, 2, mido.Message("pitchwheel", channel=c, pitch=v)))
                            previo = v
        for a, b in pedales(p):
            ev.append((a, 2, mido.Message("control_change", channel=c, control=64, value=127)))
            ev.append((b, 1, mido.Message("control_change", channel=c, control=64, value=0)))
        ev.sort(key=lambda e: (e[0], e[1]))
        tr = mido.MidiTrack()
        tr.append(mido.MetaMessage("track_name", name=p.nombre))
        ult = 0
        for t, _, m in ev:
            tr.append(m.copy(time=t - ult))
            ult = t
        # Live no hace caso a la marca de fin de pista, pero sí a un evento: se repite el apagado de la última nota, que ni suena ni se ve.
        if fin is not None and ult < final and (t := tramos(p)):
            tr.append(mido.Message("note_off", channel=c, note=t[-1][2].tono, velocity=0, time=final - ult))
        mid.tracks.append(tr)
    ruta.parent.mkdir(parents=True, exist_ok=True)
    mid.save(ruta)
