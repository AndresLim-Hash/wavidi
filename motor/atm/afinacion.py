"""La afinación continua de una voz o un instrumento que da una sola nota a la vez, medida cada 5 ms."""
from __future__ import annotations

import numpy as np

PASO = 0.005


def _a_nota(hz):
    return 69 + 12 * np.log2(np.maximum(hz, 1e-3) / 440)


def _a_hz(nota):
    return 440 * 2 ** ((np.asarray(nota) - 69) / 12)


def seguir(mono16: np.ndarray, dev: str, grave: float = 50.0, aguda: float = 1400.0) -> tuple[np.ndarray, np.ndarray]:
    """Primera estimación con CREPE: (nota con decimales, fiabilidad) cada PASO. Sin el ruido de ±20 cents que trae de fábrica:
    en vez de quedarse con la casilla más probable, promedia las de alrededor.

    Por debajo de 45 Hz en la ventana de CREPE caben menos de tres ondas y se pierde. Se le da el audio al doble de velocidad, una octava
    más agudo, y se deshace al final: en 20 bajos, las notas bien seguidas pasan de dos de cada tres a nueve de cada diez."""
    doble = 2 if grave < 45 else 1
    if doble == 2:
        import soxr
        mono16 = soxr.resample(mono16, 2, 1, "VHQ")
    import torch
    import torchcrepe
    centros = 1997.3794084376191 + 20 * torch.arange(360, dtype=torch.float32)  # cents sobre 10 Hz, como torchcrepe.convert

    def decodificar(p):
        casillas = torchcrepe.decode.viterbi(p.clone())[0]
        c = centros.to(p.device)[None, :, None]
        lejos = (torch.arange(360, device=p.device)[None, :, None] - casillas[:, None, :].to(p.device)).abs() > 4
        q = torch.where(lejos | ~torch.isfinite(p), torch.zeros_like(p), p.clamp(min=0))
        cents = (q * c).sum(1) / q.sum(1).clamp(min=1e-9)
        return casillas, 10 * 2 ** (cents / 1200)

    x = torch.from_numpy(np.ascontiguousarray(mono16, dtype=np.float32))[None]
    f, per = torchcrepe.predict(x, 16000, round(16000 * PASO / doble), grave * doble, aguda * doble, "full", batch_size=512, device=dev, return_periodicity=True, decoder=decodificar)
    return _a_nota(f[0].cpu().numpy() / doble), per[0].cpu().numpy()


def refinar(audio: np.ndarray, sr: int, nota: np.ndarray, vale: np.ndarray, vueltas: int = 3, ciclos: float = 5.0, armonicos: int = 10) -> np.ndarray:
    """Corrige la estimación con el propio sonido. Se estira el tiempo para que el tono quede quieto y se mira cuánto gira aún la fase de
    cada armónico: ese giro es el error. La ventana dura `ciclos` periodos, así que sigue un vibrato rápido sin aplanarlo.
    Las correcciones de más de un cuarto de semitono se van dejando de aplicar: CREPE no se equivoca tanto, y suelen ser ruido o aire."""
    from scipy.signal import fftconvolve
    sal = nota.copy()
    vale = np.asarray(vale) & np.isfinite(nota)
    por_ciclo = 64
    ven = np.hanning((int(round(ciclos * por_ciclo)) | 1) + 2)[1:-1]
    for a, b in _tramos(vale):
        t = np.arange(b - a) * PASO
        desde = max(0, int((a * PASO - 0.15) * sr))                      # con algo de margen a cada lado
        x = audio[desde:int((b * PASO + 0.15) * sr)].astype(np.float64)
        tm = (np.arange(len(x)) + desde) / sr - a * PASO
        base = np.interp(t, t[vale[a:b]], nota[a:b][vale[a:b]])
        act = base.copy()
        if len(x) < 0.1 * sr:
            continue
        for _ in range(vueltas):
            fase = np.cumsum(_a_hz(np.interp(tm, t, act))) / sr          # ciclos
            ejes = np.arange(int(fase[0] * por_ciclo) + 1, int(fase[-1] * por_ciclo)) / por_ciclo
            cuando = np.interp(ejes, fase, tm)
            y = _leer(x, (cuando - tm[0]) * sr)
            hz = np.interp(cuando, t, _a_hz(act))
            num, den = np.zeros(len(ejes)), np.full(len(ejes), 1e-12)
            for h in range(1, armonicos + 1):
                z = fftconvolve(y * np.exp(-2j * np.pi * h * ejes), ven, "same")
                giro = np.angle(z[1:] * np.conj(z[:-1])) * por_ciclo / (2 * np.pi)  # ciclos de más por cada ciclo
                w = np.abs(z) ** 2 * (h * hz < 0.42 * sr)                # peso h²·|z|² sobre giro/h
                num += w * h * np.append(giro, giro[-1])
                den += w * h * h
            desv = np.interp(np.interp(t, cuando, np.arange(len(cuando))), np.arange(len(ejes)), np.clip(num / den, -0.08, 0.08))
            act = base + np.clip(act + 12 * np.log2(1 + desv) - base, -0.6, 0.6)
        c = act - base
        sal[a:b] = np.where(vale[a:b], base + c / (1 + (c / 0.3) ** 4), nota[a:b])
    return sal


def _tramos(vale: np.ndarray, hueco: int = 30, corto: int = 6) -> list[tuple[int, int]]:
    """Trozos con sonido, uniendo los que casi se tocan."""
    k = np.flatnonzero(vale)
    if not len(k):
        return []
    cortes = np.flatnonzero(np.diff(k) > hueco)
    return [(int(a), int(b) + 1) for a, b in zip(k[np.r_[0, cortes + 1]], k[np.r_[cortes, len(k) - 1]]) if b - a >= corto]


def _leer(x: np.ndarray, p: np.ndarray) -> np.ndarray:
    """Valor de la señal en posiciones con decimales (interpolación cúbica de Hermite)."""
    i = np.clip(p.astype(np.int64), 1, len(x) - 3)
    f = (p - i).astype(np.float64)
    a, b, c, d = (x[i + k].astype(np.float64) for k in (-1, 0, 1, 2))
    return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)))


def _puntos(d: np.ndarray, hay: np.ndarray, a: int) -> list[tuple[float, float]] | None:
    """Puntos fiables de la curva de una nota, que empieza en el paso `a`: los cercanos a ella y los que se alejan de forma continua (glides).

    Un salto brusco no se sigue: suele ser un error de octava del medidor o la nota de al lado.
    """
    vale = hay & (np.abs(d) < 2.0)
    for orden in (range(1, len(d)), range(len(d) - 2, -1, -1)):
        paso = 1 if orden.step == 1 else -1
        for k in orden:
            if hay[k] and not vale[k] and vale[k - paso] and abs(d[k] - d[k - paso]) < 0.6 and abs(d[k]) <= 24:
                vale[k] = True
    pts = [(round((a + k) * PASO, 3), round(float(d[k]), 4)) for k in np.flatnonzero(vale)]
    return pts if len(pts) >= 6 else None


def poner_curvas(notas: list, audio: np.ndarray, sr: int, dev: str, grave: float = 50.0, aguda: float = 1400.0, exigente: bool = False, sin_peldanos: bool = False) -> None:
    """Añade a cada nota su afinación continua. `audio` es mono.

    exigente: para modelos que no miden la afinación. Solo pone curva si no suena otra nota a la vez y si lo medido es de verdad esa nota.
    sin_peldanos: une en una nota con curva los deslizamientos que el modelo partió en notas de paso.
    """
    import soxr
    m16 = audio if sr == 16000 else soxr.resample(audio, sr, 16000, "VHQ").astype(np.float32)
    nota, per = seguir(m16, dev, grave, aguda)
    nota = refinar(audio, sr, nota, per > 0.4)
    if sin_peldanos:
        quitar_paso(notas, nota, per)
    orden = sorted(notas, key=lambda n: n.inicio)
    for i, n in enumerate(orden):
        a, b = int(np.ceil(n.inicio / PASO - 1e-6)), min(int(np.ceil(n.fin / PASO - 1e-6)), len(nota))
        if b - a < 6:
            continue
        d, hay = nota[a:b] - n.tono, per[a:b] > (0.5 if exigente else 0.4)
        if exigente:
            solapa = sum(max(0.0, min(n.fin, m.fin) - max(n.inicio, m.inicio)) for m in orden[max(0, i - 8):i + 9] if m is not n)
            medio = slice(len(d) // 5, max(len(d) // 5 + 3, len(d) * 4 // 5))
            es_ella = abs(np.median(d[medio])) <= 0.7
            # O empieza en su tono y se va de él sin un solo salto: una nota que se desliza de verdad.
            se_va = hay.mean() > 0.8 and abs(np.median(d[:max(3, len(d) // 4)])) < 0.5 and np.abs(np.diff(d)).max() < 0.5
            if solapa > 0.03 or hay[medio].mean() < 0.6 or not (es_ella or se_va):
                continue
        n.curva = _puntos(d, hay, a)


# --- Notas de instrumentos de una sola voz ---------------------------------------------------------
def arreglar_notas(notas: list, audio: np.ndarray, sr: int, golpe: float) -> None:
    """Los modelos aciertan el ataque, pero alargan las notas y a veces repiten una que vibra. Medido en docs/wavidi_fase5_informe.md."""
    una_a_una(notas)
    unir_repetidas(notas, audio, sr)
    acabar_en_silencio(notas, audio, sr, golpe)


def quitar_paso(notas: list, nota: np.ndarray, per: np.ndarray) -> None:
    """Quita los peldaños de un deslizamiento: notas cortas, entre otras dos, por las que la afinación pasa de largo sin pararse.

    El hueco se lo queda la nota de la que viene, cuya curva cuenta el deslizamiento entero.
    """
    notas.sort(key=lambda n: (n.inicio, n.tono))
    i = 1
    while i + 1 < len(notas):
        ant, n, sig = notas[i - 1:i + 2]
        a, b = int(round(n.inicio / PASO)), min(int(round(n.fin / PASO)), len(nota))
        sentido = np.sign(n.tono - ant.tono)
        ligadas = n.inicio - ant.fin < 0.03 and sig.inicio - n.fin < 0.03
        if sentido and np.sign(sig.tono - n.tono) == sentido and ligadas and b - a >= 4 and n.fin - n.inicio < 0.25 and per[max(0, a - 4):b].min() > 0.4:
            q = nota[a:b]
            medio = q[(b - a) // 5:b - a - (b - a) // 5]
            avanza = (np.diff(medio) * sentido > -0.02).mean() > 0.9 if len(medio) > 2 else False
            quieta = (np.abs(np.gradient(q) / PASO) < 4).sum() * PASO      # segundos a menos de 4 semitonos por segundo
            if avanza and (q[-1] - q[0]) * sentido > 0.45 and np.ptp(medio) > 0.27 and quieta < 0.03:
                ant.fin = n.fin
                notas.pop(i)
                continue
        i += 1


def una_a_una(notas: list) -> None:
    """En un instrumento de una sola voz, cada nota acaba donde empieza la siguiente. Las que atacan a la vez se respetan."""
    notas.sort(key=lambda n: (n.inicio, n.tono))
    for i, n in enumerate(notas):
        for m in notas[i + 1:i + 4]:
            if m.inicio - n.inicio > 0.03 and m.inicio < n.fin:
                n.fin = m.inicio


def _nivel(audio: np.ndarray, sr: int) -> np.ndarray:
    """Nivel en dB cada PASO, en ventanas de 20 ms."""
    suma = np.concatenate([[0.0], np.cumsum(audio.astype(np.float64) ** 2)])
    c = (np.arange(int(len(audio) / sr / PASO) + 1) * PASO * sr).astype(np.int64)
    a, b = np.clip(c - int(sr * 0.01), 0, len(audio)), np.clip(c + int(sr * 0.01), 0, len(audio))
    return 10 * np.log10((suma[b] - suma[a]) / np.maximum(b - a, 1) + 1e-10)


def unir_repetidas(notas: list, audio: np.ndarray, sr: int, sube: float = 2.0, agudos: float = 4.0) -> None:
    """Une dos notas seguidas del mismo tono si entre ellas no hay ataque: ni el nivel ni los agudos suben. Un vibrato ancho hace que el
    modelo repita la nota en cada ondulación. `audio` es mono."""
    from scipy.signal import butter, sosfilt
    niveles = [(_nivel(audio, sr), sube), (_nivel(sosfilt(butter(4, 1500, "hp", fs=sr, output="sos"), audio), sr), agudos)]
    notas.sort(key=lambda n: (n.inicio, n.tono))
    i = 1
    while i < len(notas):
        ant, n = notas[i - 1:i + 1]
        if n.tono == ant.tono and n.inicio - ant.fin < 0.03:
            k = int(round(n.inicio / PASO))
            if all(k + 3 < len(v) and v[k:k + 12].max() - v[max(0, k - 8):k + 3].min() < tope for v, tope in niveles):
                ant.fin = max(ant.fin, n.fin)
                notas.pop(i)
                continue
        i += 1


def acabar_en_silencio(notas: list, audio: np.ndarray, sr: int, golpe: float, caida: float = 25.0, atras: float = 0.12) -> None:
    """Acaba cada nota donde el sonido se corta: 50 ms seguidos `golpe` dB por debajo de lo que sonaba un momento antes, o `caida` dB
    por debajo de su máximo. Una cuerda que se apaga despacio no es un corte. Nunca la alarga. `audio` es mono."""
    nivel = _nivel(audio, sr)
    k, w = round(0.05 / PASO), round(atras / PASO)
    for n in notas:
        v = nivel[int(n.inicio / PASO):int(n.fin / PASO)]
        if len(v) < k + 4:
            continue
        antes = np.lib.stride_tricks.sliding_window_view(np.concatenate([np.full(w, -100.0), v]), w + 1).max(1)
        callado = (v < antes - golpe) | (v < v.max() - caida)
        callado[:4] = False
        seguido = np.convolve(callado, np.ones(k), "valid") >= k
        if seguido.any():
            n.fin = n.inicio + max(0.03, int(np.argmax(seguido)) * PASO)
