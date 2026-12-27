"""Un especialista por instrumento. Cada función carga su modelo, transcribe y libera la GPU."""
from __future__ import annotations

import os
import tempfile
from pathlib import Path
from typing import Callable

import numpy as np
import torch

from .afinacion import arreglar_notas, poner_curvas
from .avance import contar
from .base import MODELOS, Nota, Pista, a_mono, caben_minutos, dispositivo, liberar, velocidades
from .errores import Explicado

Progreso = Callable[[float], None]


def _nada(_: float) -> None:
    pass


# --- Separación de pistas: BS-RoFormer SW (6 pistas) --------------------------------------------
def separar(audio: np.ndarray, solape: int = 2, progreso: Progreso = _nada) -> dict[str, np.ndarray]:
    from bs_roformer.inference import load_run_config
    from bs_roformer.utils import (chunk_geometry, demix_track, get_model_from_config, load_checkpoint_state,
                                   prepare_model_for_inference)
    dev = torch.device(dispositivo())
    cfg = load_run_config(MODELOS / "BS-Rofo-SW-Fixed.yaml")
    cfg.inference.num_overlap = solape
    modelo = get_model_from_config("bs_roformer", cfg)
    modelo.load_state_dict(load_checkpoint_state(MODELOS / "BS-Rofo-SW-Fixed.ckpt", map_location="cpu"))
    modelo = prepare_model_for_inference(modelo.to(dev), dev).eval()
    n = audio.shape[1]
    trozo, veces = chunk_geometry(cfg)
    paso = trozo // veces
    trozos = (n + (2 * (trozo - paso) if n > 2 * (trozo - paso) else 0) + paso - 1) // paso  # como demix_track
    with contar(modelo, "forward", trozos, progreso):
        res, _ = demix_track(cfg, modelo, torch.from_numpy(audio), dev)
    res = {k: np.asarray(v)[:, :n] for k, v in res.items()}
    del modelo
    liberar()
    progreso(1.0)
    return res


# --- Piano: Transkun V2 -------------------------------------------------------------------------
def piano(audio: np.ndarray, sr: int, progreso: Progreso = _nada, separado: bool = False) -> Pista:
    """`separado`: el piano sale de una canción. Lleva pesos afinados con pianos pasados por el separador; con un piano solo aciertan
    algo menos que los originales (docs/wavidi_piano_separado.md)."""
    import moduleconf
    import soxr
    import transkun
    base = Path(transkun.__file__).parent / "pretrained"
    cm = moduleconf.parseFromFile(str(base / "2.0.conf"))
    dev = dispositivo()
    modelo = cm["Model"].module.TransKun(conf=cm["Model"].config).to(dev)
    ck = torch.load(MODELOS / "oido_piano.pt" if separado else base / "2.0.pt", map_location=dev, weights_only=True)
    modelo.load_state_dict(ck.get("best_state_dict", ck.get("state_dict")), strict=False)
    modelo.eval()
    x = audio.T if sr == modelo.fs else soxr.resample(audio.T, sr, modelo.fs, "VHQ")
    # Transkun añade media ventana de silencio a cada lado y avanza a saltos.
    margen = np.ceil((modelo.segmentSizeInSecond - modelo.segmentHopSizeInSecond) * modelo.fs)
    salto = np.ceil(modelo.segmentHopSizeInSecond * modelo.fs / modelo.hopSize) * modelo.hopSize
    with torch.inference_mode(), contar(modelo, "transcribeFrames", int(np.ceil((len(x) + 2 * margen) / salto)), progreso):
        ev = modelo.transcribe(torch.from_numpy(np.ascontiguousarray(x)).float().to(dev),
                               discardSecondHalf=False)
    p = Pista("Piano", 0)
    for e in ev:
        if e.pitch > 0:
            p.notas.append(Nota(float(e.start), float(e.end), int(e.pitch), int(np.clip(e.velocity, 1, 127))))
        elif e.pitch == -64:
            p.pedal.append((float(e.start), float(e.end)))
    p.notas.sort(key=lambda n: (n.inicio, n.tono))
    del modelo
    liberar()
    progreso(1.0)
    return p


# --- Guitarra, bajo y saxo: CRNN de alta resolución (Riley, Edwards y Dixon) ----------------------
_AR = {"guitarra": ("oido_guitarra.pt", "Guitarra", 25), "bajo": ("filobass_20000_iterations.pth", "Bajo", 33),
       "saxo": ("filosax_25k.pth", "Saxo", 66)}
# guitar-gaps afinado con guitarras pasadas por el separador, y el listón que le va: docs/wavidi_guitarra_separada.md
_LISTON = {"guitarra": 0.6}


def alta_resolucion(audio: np.ndarray, sr: int, cual: str, progreso: Progreso = _nada,
                    onset: float | None = None, offset: float = 0.3, frame: float = 0.1,
                    consenso: bool | None = None) -> Pista:
    """Con `consenso` escucha también el audio un semitono más grave y más agudo, y se queda con lo que coincide."""
    from piano_transcription_inference import config
    from piano_transcription_inference.inference import PianoTranscription
    from piano_transcription_inference.models import Regress_onset_offset_frame_velocity_CRNN
    archivo, nombre, programa = _AR[cual]
    onset = _LISTON.get(cual, 0.3) if onset is None else onset
    dev = dispositivo()
    # Se construye a mano para cargar los pesos con weights_only (el paquete usa pickle sin restringir).
    t = object.__new__(PianoTranscription)
    t.segment_samples, t.batch_size = 16000 * 10, 8
    t.frames_per_second, t.classes_num = config.frames_per_second, config.classes_num
    t.onset_threshold, t.offset_threshod, t.frame_threshold = onset, offset, frame
    t.pedal_offset_threshold = 0.2
    t.model = Regress_onset_offset_frame_velocity_CRNN(frames_per_second=t.frames_per_second,
                                                       classes_num=t.classes_num)
    # Los pesos incluyen arrays de NumPy: se admiten solo esos tipos.
    from numpy._core.multiarray import _reconstruct, scalar
    tipos = [(_reconstruct, "numpy.core.multiarray._reconstruct"), (scalar, "numpy.core.multiarray.scalar"),
             np.ndarray, np.dtype, *{type(np.dtype(d)) for d in ("f4", "f8", "i4", "i8", "u4", "u8", "?")}]
    with torch.serialization.safe_globals(tipos):
        pesos = torch.load(MODELOS / archivo, map_location="cpu", weights_only=True)["model"]
    t.model.load_state_dict(pesos, strict=False)
    t.model.to(dev).eval()
    dur = audio.shape[-1] / sr
    p = Pista(nombre, programa)
    if consenso is None:
        consenso = cual in _CONSENSO
    versiones = []
    tonos = (0, -1, 1) if consenso else (0,)
    for k, semitonos in enumerate(tonos):
        # Leído a otra velocidad cambia el tono sin deformar el sonido; después se deshace en los tiempos.
        lento = 2.0 ** (-semitonos / 12)
        mono = a_mono(audio, sr, 16000) if semitonos == 0 else a_mono(audio, sr, round(16000 * lento))
        real = len(mono) / 16000 / dur
        r = t.transcribe(mono, None)
        eventos = [r["est_note_events"]]
        if consenso:  # segunda lectura con el listón bajo: aporta las notas dudosas, que necesitan más apoyo
            eventos.append(_eventos(t, r["output_dict"], onset / 3))
        for ev in eventos:
            versiones.append([Nota(float(e["onset_time"] / real), float(min(e["offset_time"] / real, dur)),
                                   int(e["midi_note"]) - semitonos,
                                   int(np.clip(e["velocity"], 1, 127))) for e in ev if e["onset_time"] / real < dur])
        progreso((k + 1) / len(tonos) * (0.8 if cual in _CURVA else 1.0))
    p.notas = _acuerdo(versiones, 3) if consenso else versiones[0]
    for n in p.notas:
        n.inicio = max(0.0, n.inicio - _ADELANTO.get(cual, 0.0))
    p.notas.sort(key=lambda n: (n.inicio, n.tono))
    del t
    liberar()
    if cual in _CURVA and p.notas:
        mono = a_mono(audio, sr, 44100)
        arreglar_notas(p.notas, mono, 44100, golpe=9.0)
        poner_curvas(p.notas, mono, 44100, dev, *_CURVA[cual], exigente=True, sin_peldanos=True)
    progreso(1.0)
    return p


# Instrumentos de una nota a la vez que se deslizan y vibran, y entre qué frecuencias se les busca la afinación.
_CURVA = {"saxo": (80.0, 1400.0), "bajo": (32.0, 600.0)}
_CONSENSO = ("guitarra",)  # en bajo empeora: docs/wavidi_reconocimiento.md
# El modelo de bajo marca la nota a media subida del ataque; el sonido empieza unos 10 ms antes.
_ADELANTO = {"bajo": 0.010}


def _eventos(t, salida: dict, onset: float) -> list[dict]:
    from piano_transcription_inference.utilities import RegressionPostProcessor
    return RegressionPostProcessor(t.frames_per_second, classes_num=t.classes_num, onset_threshold=onset,
                                   offset_threshold=t.offset_threshod, frame_threshold=t.frame_threshold,
                                   pedal_offset_threshold=t.pedal_offset_threshold).output_dict_to_midi_events(salida)[0]


def _acuerdo(versiones: list[list[Nota]], minimo: int, margen: float = 0.05, tono: float = 0.6) -> list[Nota]:
    """Notas que aparecen en al menos `minimo` versiones, cada una con los valores medianos de las que coinciden."""
    def altura(n: Nota) -> float:
        return n.exacto if n.exacto is not None else n.tono

    grupos: list[tuple[list[Nota], set[int]]] = []
    for n, v in sorted(((n, v) for v, notas in enumerate(versiones) for n in notas), key=lambda q: (q[0].inicio, q[1])):
        for g, de in reversed(grupos[-40:]):
            if n.inicio - g[0].inicio > 0.3:
                continue
            if v not in de and abs(n.inicio - np.median([x.inicio for x in g])) < margen \
                    and abs(altura(n) - np.median([altura(x) for x in g])) < tono:
                g.append(n)
                de.add(v)
                break
        else:
            grupos.append(([n], {v}))
    sal: list[Nota] = []
    ultima: dict[int, float] = {}
    for g in sorted((g for g, de in grupos if len(de) >= minimo), key=lambda g: np.median([x.inicio for x in g])):
        a, b, h, vel = (float(np.median(x)) for x in zip(*((x.inicio, x.fin, altura(x), x.vel) for x in g)))
        if a - ultima.get(round(h), -1.0) < 0.04:  # el mismo golpe partido en dos grupos
            continue
        ultima[round(h)] = a
        sal.append(Nota(a, max(b, a + 0.03), round(h), round(vel), exacto=h if g[0].exacto is not None else None))
    return sal


# --- Voz: GAME (notas) + CREPE (curva de afinación para el pitch bend) -----------------------------
def voz(audio: np.ndarray, sr: int, idioma: str | None = None, pasos: int = 8, curva: bool = True,
        progreso: Progreso = _nada, umbral_borde: float = 0.2, umbral_nota: float = 0.2) -> Pista:
    import json
    from inference.api import load_inference_model
    from inference.slicer2 import Slicer
    from lib.config.schema import ValidationConfig
    dev = dispositivo()
    dir_ = MODELOS / "GAME" / "GAME-1.0-large"
    modelo, idiomas = load_inference_model(dir_ / "model.pt")
    modelo.to(dev)
    fs = modelo.inference_config.features.audio_sample_rate
    cfg = ValidationConfig(d3pm_sample_t0=0.0, d3pm_sample_steps=pasos, d3pm_sample_ts=None,
                           boundary_decoding_threshold=umbral_borde,
                           boundary_decoding_radius=round(0.02 / modelo.timestep),
                           note_presence_threshold=umbral_nota)
    mono = a_mono(audio, sr, fs)
    trozos = Slicer(sr=fs, threshold=-40., min_length=1000, min_interval=200, max_sil_kept=100).slice(mono)
    lang = torch.tensor([(idiomas or {}).get(idioma, 0)], device=dev)
    p = Pista("Voz", 52)
    torch.manual_seed(0)  # la segmentación es generativa: semilla fija para que el resultado sea repetible
    with torch.inference_mode():
        for k, tr in enumerate(trozos):
            w = torch.from_numpy(np.ascontiguousarray(tr["waveform"])).float().to(dev)[None]
            largo = w.shape[1] / fs
            if largo < 0.05:
                continue
            d, pres, tonos = modelo(
                waveform=w, known_durations=torch.tensor([[largo]], device=dev), language=lang,
                t=torch.tensor(cfg.d3pm_sample_ts_resolved, device=dev, dtype=torch.float32),
                boundary_threshold=torch.tensor(cfg.boundary_decoding_threshold, device=dev),
                boundary_radius=torch.tensor(cfg.boundary_decoding_radius, device=dev),
                score_threshold=torch.tensor(cfg.note_presence_threshold, device=dev))
            fin = 0.0
            for dd, pp, tt in zip(d[0].tolist(), pres[0].tolist(), tonos[0].tolist()):
                ini, fin = fin, min(fin + dd, largo)
                if pp and fin - ini > 0.02:
                    p.notas.append(Nota(ini + tr["offset"], fin + tr["offset"], 0, exacto=float(tt)))
            progreso((k + 1) / len(trozos) * 0.6)
    del modelo
    liberar()
    if p.notas:
        afinacion = _afinacion(a_mono(audio, sr, 16000), dev)
        _afinar(p.notas, *afinacion)
        progreso(0.95)
        # Quien canta sin referencia rara vez afina a 440: se resta su desviación global antes de redondear,
        # para no repartir la melodía entre semitonos vecinos. El pitch bend conserva la afinación real.
        x = np.array([n.exacto for n in p.notas])
        z = np.mean(np.exp(2j * np.pi * x) * np.array([n.fin - n.inicio for n in p.notas]))
        desv = float(np.angle(z) / (2 * np.pi))
        for n in p.notas:
            n.tono = int(np.clip(round(n.exacto - desv), 0, 127))
    velocidades(p.notas, mono, fs)
    if p.notas:
        mono44 = a_mono(audio, sr, 44100)
        arreglar_notas(p.notas, mono44, 44100, golpe=12.0)
        if curva:
            poner_curvas(p.notas, mono44, 44100, dev, sin_peldanos=True)
    progreso(1.0)
    return p


def _afinacion(mono16: np.ndarray, dev: str) -> tuple[np.ndarray, np.ndarray]:
    """Afinación real de la voz (en notas MIDI con decimales) y su fiabilidad, medidas con CREPE full cada 10 ms."""
    import torchcrepe
    x = torch.from_numpy(mono16)[None]
    # CREPE suma un ruido de hasta 20 cents para no redondear. Con semilla fija, la misma voz da siempre las mismas notas.
    estado = np.random.get_state()
    np.random.seed(0)
    try:
        f0, per = torchcrepe.predict(x, 16000, 160, 50.0, 1400.0, "full", batch_size=512, device=dev,
                                     return_periodicity=True, decoder=torchcrepe.decode.viterbi)
    finally:
        np.random.set_state(estado)
    f0, per = f0[0].cpu().numpy(), per[0].cpu().numpy()
    return 69 + 12 * np.log2(np.maximum(f0, 1e-3) / 440), per


# De media GAME acierta el ataque, y sus errores grandes son más por tarde que por pronto: 5 ms antes entran más
# notas en el margen sin que se note en el tiempo (docs/wavidi_reconocimiento.md).
_ADELANTO_VOZ = 0.005


def _afinar(notas: list[Nota], midi: np.ndarray, per: np.ndarray) -> None:
    """Cambia el tono estimado de cada nota por el que de verdad se canta en su parte central, y adelanta un poco el ataque."""
    for n in notas:
        d = n.fin - n.inicio
        a, b = int((n.inicio + 0.2 * d) * 100), int((n.inicio + 0.85 * d) * 100) + 1
        vale = (per[a:b] > 0.5) & (np.abs(midi[a:b] - n.exacto) < 1.5)
        if vale.sum() >= 3 and vale.mean() > 0.5:
            n.exacto = float(np.median(midi[a:b][vale]))
        n.inicio = max(0.0, n.inicio - _ADELANTO_VOZ)


# --- Batería: ADTOF -------------------------------------------------------------------------------
_GM = {35: 36, 38: 38, 47: 47, 42: 42, 49: 49}


# Familias de BeatShuffler (orden de DrumClass) -> nota GM, según la familia que localizó ADTOF.
_NOMBRES = {38: {1: 38, 2: 39, 3: 37}, 42: {5: 42, 6: 46}, 49: {7: 51, 8: 49}}
# Percusión que puede esconderse en lo que ADTOF llama tom (47) o charles (42): familia -> nota GM.
_PERCUSION = {47: {9: 56, 10: 63, 11: 60, 15: 76, 16: 65, 17: 67}, 42: {12: 70, 14: 54, 18: 81, 20: 73}}
_OTRA_PERCUSION = 21  # «World Drum»: cuenta como percusión de mano, pero no tiene nota propia


def _nombrar(audio: np.ndarray, sr: int, tiempos: list[float]) -> np.ndarray | None:
    """Probabilidad de cada familia en cada inicio. None si falta el programa: entonces quedan los nombres generales."""
    import subprocess
    import soundfile as sf
    exe = Path(__file__).resolve().parents[1] / "bin" / ("NombrarBateria.exe" if os.name == "nt" else "NombrarBateria")
    if not tiempos or not exe.is_file():
        return None
    with tempfile.TemporaryDirectory() as tmp:
        sf.write(Path(tmp) / "b.wav", audio.T, sr, subtype="FLOAT")
        (Path(tmp) / "inicios.txt").write_text("\n".join(f"{t:.4f}" for t in tiempos))
        # Rutas relativas a la carpeta: el programa no depende de los acentos del nombre de usuario.
        r = subprocess.run([str(exe)], cwd=tmp, stdin=subprocess.DEVNULL, capture_output=True,
                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        sal = Path(tmp) / "nombres.txt"
        x = np.loadtxt(sal, ndmin=2) if r.returncode == 0 and sal.is_file() else np.zeros((0, 0))
    if len(x) != len(tiempos):
        print("NombrarBateria ha fallado:", r.returncode)
        return None
    return x[:, 1:]


def _renombrar(notas: list[Nota], audio: np.ndarray, sr: int) -> None:
    grupos: list[list[Nota]] = []
    for n in sorted(notas, key=lambda n: n.inicio):
        if grupos and n.inicio - grupos[-1][-1].inicio < 0.03:
            grupos[-1].append(n)
        else:
            grupos.append([n])
    prob = _nombrar(audio, sr, [g[0].inicio for g in grupos])
    if prob is None:
        return
    # La percusión se decide para toda la pista: golpe a golpe la red falla demasiado (docs/wavidi_correcciones_informe.md).
    entera = {}
    for tono, op in _PERCUSION.items():
        x = np.array([p for g, p in zip(grupos, prob) if any(n.tono == tono for n in g)])
        if len(x) >= 4 and np.isin(x[:, :23].argmax(1), [*op, _OTRA_PERCUSION] if tono == 47 else [*op]).mean() > 0.5:
            entera[tono] = op[max(op, key=lambda k: x[:, k].mean())]
    for g, x in zip(grupos, prob):
        for n in g:
            if n.tono in entera:
                n.tono = entera[n.tono]
            elif n.tono in _NOMBRES:
                op = _NOMBRES[n.tono]
                n.tono = op[max(op, key=lambda k: x[k])]


_BANDAS = {36: (30, 150), 38: (150, 5000), 47: (70, 1000), 42: (6000, 16000), 49: (4000, 16000)}
_PERC_GM = {9: 56, 10: 63, 11: 60, 12: 70, 13: 54, 14: 76, 15: 81, 16: 73, 17: 65, 18: 67}


def bateria(audio: np.ndarray, sr: int, progreso: Progreso = _nada, umbrales: list[float] | None = None) -> Pista:
    """ADTOF localiza los golpes junto con la red propia (oido.py), que además pone los nombres y añade la percusión."""
    import soundfile as sf
    from adtof_pytorch import (FRAME_RNN_THRESHOLDS, LABELS_5, PeakPicker, calculate_n_bins,
                               create_frame_rnn_model, get_default_weights_path, load_audio_for_model,
                               load_pytorch_weights)
    from scipy.signal import butter, sosfilt
    from . import oido
    dev = dispositivo()
    modelo = load_pytorch_weights(create_frame_rnn_model(calculate_n_bins()), get_default_weights_path())
    modelo.to(dev).eval()
    # ADTOF no iguala el volumen y con audios flojos pierde golpes: se suben a -6 dBFS de pico (12 dB como mucho).
    pico = float(np.abs(audio.mean(axis=0) if audio.ndim == 2 else audio).max()) + 1e-9
    ganancia = float(np.clip(10 ** (-6 / 20) / pico, 1.0, 4.0))
    with tempfile.TemporaryDirectory() as tmp:
        wav = Path(tmp) / "b.wav"
        sf.write(wav, audio.T * ganancia, sr, subtype="FLOAT")
        x = load_audio_for_model(str(wav))
    with torch.inference_mode():
        act = oido.a_trozos(lambda a, b: modelo(x[:, a:b].to(dev))[0].cpu().numpy(), x.shape[1])[None]
    red = None if umbrales else oido.escuchar(x[0, ..., 0].cpu().numpy(), modelo, dev)
    del modelo
    liberar()
    progreso(0.6)
    p = Pista("Batería", 0, True)
    mono = a_mono(audio, sr, sr)
    if red is None:
        picos = PeakPicker(thresholds=umbrales or FRAME_RNN_THRESHOLDS, fps=100).pick(act, labels=LABELS_5)[0]
        golpes = {_GM[k]: list(v) for k, v in picos.items()}
    else:
        # ADTOF da bombo, caja, tom, charles y platos; la red propia ordena bombo, caja, charles, tom y platos.
        golpes = dict(zip((36, 38, 42, 47, 49), oido.familias(act[0][:, [0, 1, 3, 2, 4]], red)))
    for tono, tiempos in golpes.items():
        notas = [Nota(float(t), float(t) + 0.1, tono) for t in tiempos]
        # La velocity se mide solo en la banda de cada pieza, para que un bombo no infle el charles.
        velocidades(notas, sosfilt(butter(4, _BANDAS[tono], "bandpass", fs=sr, output="sos"), mono), sr)
        p.notas += notas
    if red is None:
        _renombrar(p.notas, audio, sr)
    else:
        perc = [Nota(t, t + 0.1, k) for t, k in oido.percusion(red)]
        p.notas = oido.sin_repetir(p.notas, perc, red)
        oido.nombrar(p.notas, red)
        velocidades(perc, mono, sr)
        for n in perc:
            n.tono = _PERC_GM[n.tono]
        p.notas += perc
    p.notas.sort(key=lambda n: (n.inicio, n.tono))
    progreso(1.0)
    return p


# --- Los demás instrumentos ------------------------------------------------------------------------
_FAMILIAS = ((8, "Piano", 0), (16, "Percusión cromática", 11), (24, "Órgano", 16), (32, "Guitarra", 27),
             (40, "Bajo", 33), (56, "Cuerdas", 48), (64, "Metales", 61), (72, "Maderas", 65), (80, "Flauta", 73),
             (88, "Sinte solista", 81), (96, "Sinte pad", 89), (102, "Voz", 52), (129, "Otros", 48))


def otros(audio: np.ndarray, sr: int, progreso: Progreso = _nada) -> list[Pista]:
    """Sintes, cuerdas, vientos...: YourMT3+ y Basic Pitch fusionados (motor/yourmt3.py), en un proceso aparte."""
    import json
    import subprocess
    import sys
    mono = a_mono(audio, sr, 16000)
    guion = Path(__file__).resolve().parents[1] / "yourmt3.py"
    with tempfile.TemporaryDirectory() as tmp:
        ent, sal, reg = Path(tmp) / "a.npy", Path(tmp) / "r.json", Path(tmp) / "log.txt"
        np.save(ent, mono)
        with open(reg, "wb") as log:
            pr = subprocess.Popen([sys.executable, str(guion), "fusion", str(sal), str(ent)], stdin=subprocess.DEVNULL,
                                  stdout=subprocess.PIPE, stderr=log, text=True,
                                  creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            try:
                for linea in pr.stdout:
                    if linea.startswith("P "):
                        progreso(0.95 * float(linea[2:]))
                codigo = pr.wait()
            finally:
                if pr.poll() is None:
                    pr.kill()
        if codigo or not sal.is_file():
            print(reg.read_text(encoding="utf-8", errors="replace")[-4000:])
            raise Explicado("Ha fallado el modelo de sintes, cuerdas y vientos (detalles en AudioToMidi.log).")
        notas = json.loads(sal.read_text())[0]
    familias: dict[int, list[Nota]] = {}
    for a, b, tono, prog, _ in notas:
        k = next((i for i, f in enumerate(_FAMILIAS) if 0 <= prog < f[0]), len(_FAMILIAS) - 1)
        familias.setdefault(k, []).append(Nota(a, max(b, a + 0.03), tono))
    if familias:
        # Una familia con cuatro notas sueltas suele ser una confusión de timbre: pasa a la principal.
        mayor = max(familias, key=lambda k: len(familias[k]))
        for k in [k for k in familias if k != mayor and len(familias[k]) < 0.08 * len(notas)]:
            familias[mayor] += familias.pop(k)
    pistas = []
    for k, ns in sorted(familias.items()):
        ns.sort(key=lambda n: (n.inicio, n.tono))
        ultima: dict[int, Nota] = {}
        for n in ns:  # dos notas del mismo tono no pueden solaparse en una pista
            if n.tono in ultima:
                ultima[n.tono].fin = min(ultima[n.tono].fin, n.inicio)
            ultima[n.tono] = n
        ns = [n for n in ns if n.fin - n.inicio >= 0.02]
        velocidades(ns, mono, 16000)
        pistas.append(Pista(_FAMILIAS[k][1], _FAMILIAS[k][2], notas=ns))
    progreso(1.0)
    return pistas


def equipo() -> str:
    return torch.cuda.get_device_name(0) if dispositivo() == "cuda" else "Procesador"


def hay_otros() -> bool:
    return (MODELOS / "yourmt3-nops.safetensors").is_file()
