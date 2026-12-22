"""Un especialista por instrumento. Cada función carga su modelo, transcribe y libera la GPU."""
from __future__ import annotations

import tempfile
from pathlib import Path
from typing import Callable

import numpy as np
import torch

from .base import MODELOS, VENDOR, Nota, Pista, a_mono, dispositivo, liberar, velocidades

Progreso = Callable[[float], None]
STEMS = ("bass", "drums", "other", "vocals", "guitar", "piano")


def _nada(_: float) -> None:
    pass


# --- Separación de pistas: BS-RoFormer SW (6 pistas) --------------------------------------------
def separar(audio: np.ndarray, solape: int = 2, progreso: Progreso = _nada) -> dict[str, np.ndarray]:
    from bs_roformer.inference import load_run_config
    from bs_roformer.utils import (demix_track, get_model_from_config, load_checkpoint_state,
                                   prepare_model_for_inference)
    dev = torch.device(dispositivo())
    cfg = load_run_config(MODELOS / "BS-Rofo-SW-Fixed.yaml")
    cfg.inference.num_overlap = solape
    modelo = get_model_from_config("bs_roformer", cfg)
    modelo.load_state_dict(load_checkpoint_state(MODELOS / "BS-Rofo-SW-Fixed.ckpt", map_location="cpu"))
    modelo = prepare_model_for_inference(modelo.to(dev), dev).eval()
    res, _ = demix_track(cfg, modelo, torch.from_numpy(audio), dev)
    n = audio.shape[1]
    res = {k: np.asarray(v)[:, :n] for k, v in res.items()}
    del modelo
    liberar()
    progreso(1.0)
    return res


# --- Piano: Transkun V2 -------------------------------------------------------------------------
def piano(audio: np.ndarray, sr: int, progreso: Progreso = _nada) -> Pista:
    import moduleconf
    import soxr
    import transkun
    base = Path(transkun.__file__).parent / "pretrained"
    cm = moduleconf.parseFromFile(str(base / "2.0.conf"))
    dev = dispositivo()
    modelo = cm["Model"].module.TransKun(conf=cm["Model"].config).to(dev)
    ck = torch.load(base / "2.0.pt", map_location=dev, weights_only=True)
    modelo.load_state_dict(ck.get("best_state_dict", ck.get("state_dict")), strict=False)
    modelo.eval()
    x = audio.T if sr == modelo.fs else soxr.resample(audio.T, sr, modelo.fs, "VHQ")
    with torch.inference_mode():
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
_AR = {"guitarra": ("guitar-gaps.pth", "Guitarra", 25), "bajo": ("filobass_20000_iterations.pth", "Bajo", 33),
       "saxo": ("filosax_25k.pth", "Saxo", 66)}


def alta_resolucion(audio: np.ndarray, sr: int, cual: str, progreso: Progreso = _nada,
                    onset: float = 0.3, offset: float = 0.3, frame: float = 0.1) -> Pista:
    from piano_transcription_inference import config
    from piano_transcription_inference.inference import PianoTranscription
    from piano_transcription_inference.models import Regress_onset_offset_frame_velocity_CRNN
    archivo, nombre, programa = _AR[cual]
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
    mono = a_mono(audio, sr, 16000)
    dur = len(mono) / 16000
    ev = t.transcribe(mono, None)["est_note_events"]
    p = Pista(nombre, programa)
    for e in ev:
        if e["onset_time"] < dur:
            p.notas.append(Nota(float(e["onset_time"]), float(min(e["offset_time"], dur)), int(e["midi_note"]),
                                int(np.clip(e["velocity"], 1, 127))))
    p.notas.sort(key=lambda n: (n.inicio, n.tono))
    del t
    liberar()
    progreso(1.0)
    return p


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
            progreso((k + 1) / len(trozos) * (0.6 if curva else 1.0))
    del modelo
    liberar()
    if p.notas:
        # Quien canta sin referencia rara vez afina a 440: se resta su desviación global antes de redondear,
        # para no repartir la melodía entre semitonos vecinos. El pitch bend conserva la afinación real.
        x = np.array([n.exacto for n in p.notas])
        z = np.mean(np.exp(2j * np.pi * x) * np.array([n.fin - n.inicio for n in p.notas]))
        desv = float(np.angle(z) / (2 * np.pi))
        for n in p.notas:
            n.tono = int(np.clip(round(n.exacto - desv), 0, 127))
    velocidades(p.notas, mono, fs)
    if curva and p.notas:
        _curvas(p.notas, a_mono(audio, sr, 16000), dev)
    progreso(1.0)
    return p


def _curvas(notas: list[Nota], mono16: np.ndarray, dev: str) -> None:
    """Añade a cada nota la afinación real (vibrato, portamento) medida con CREPE full cada 10 ms."""
    import torchcrepe
    x = torch.from_numpy(mono16)[None]
    f0, per = torchcrepe.predict(x, 16000, 160, 50.0, 1400.0, "full", batch_size=512, device=dev,
                                 return_periodicity=True, decoder=torchcrepe.decode.viterbi)
    f0, per = f0[0].cpu().numpy(), per[0].cpu().numpy()
    midi = 69 + 12 * np.log2(np.maximum(f0, 1e-3) / 440)
    for n in notas:
        a, b = int(np.ceil(n.inicio * 100)), int(n.fin * 100)
        pts = [(k / 100, float(midi[k] - n.tono)) for k in range(a, min(b, len(midi)))
               if per[k] > 0.4 and abs(midi[k] - n.tono) < 2.0]
        n.curva = pts if len(pts) >= 3 else None


# --- Batería: ADTOF -------------------------------------------------------------------------------
_GM = {35: 36, 38: 38, 47: 47, 42: 42, 49: 49}


def bateria(audio: np.ndarray, sr: int, progreso: Progreso = _nada, umbrales: list[float] | None = None) -> Pista:
    import soundfile as sf
    from adtof_pytorch import (FRAME_RNN_THRESHOLDS, LABELS_5, PeakPicker, calculate_n_bins,
                               create_frame_rnn_model, get_default_weights_path, load_audio_for_model,
                               load_pytorch_weights)
    dev = dispositivo()
    modelo = load_pytorch_weights(create_frame_rnn_model(calculate_n_bins()), get_default_weights_path())
    modelo.to(dev).eval()
    with tempfile.TemporaryDirectory() as tmp:
        wav = Path(tmp) / "b.wav"
        sf.write(wav, audio.T, sr, subtype="FLOAT")
        x = load_audio_for_model(str(wav)).to(dev)
    with torch.inference_mode():
        act = modelo(x).cpu().numpy()
    picos = PeakPicker(thresholds=umbrales or FRAME_RNN_THRESHOLDS, fps=100).pick(act, labels=LABELS_5)[0]
    p = Pista("Batería", 0, True)
    mono = a_mono(audio, sr, sr)
    bandas = {36: (30, 150), 38: (150, 5000), 47: (70, 1000), 42: (6000, 16000), 49: (4000, 16000)}
    from scipy.signal import butter, sosfilt
    for etiqueta, tiempos in picos.items():
        tono = _GM[etiqueta]
        notas = [Nota(float(t), float(t) + 0.1, tono) for t in tiempos]
        # La velocity se mide solo en la banda de cada pieza, para que un bombo no infle el charles.
        velocidades(notas, sosfilt(butter(4, bandas[tono], "bandpass", fs=sr, output="sos"), mono), sr)
        p.notas += notas
    p.notas.sort(key=lambda n: (n.inicio, n.tono))
    del modelo
    liberar()
    progreso(1.0)
    return p


# --- Multiinstrumento: MuScriptor -----------------------------------------------------------------
_GRUPOS = {
    "acoustic_piano": ("Piano", 0), "electric_piano": ("Piano eléctrico", 4),
    "chromatic_percussion": ("Percusión cromática", 11), "organ": ("Órgano", 16),
    "acoustic_guitar": ("Guitarra acústica", 25), "clean_electric_guitar": ("Guitarra eléctrica", 27),
    "distorted_electric_guitar": ("Guitarra distorsionada", 30), "acoustic_bass": ("Contrabajo jazz", 32),
    "electric_bass": ("Bajo", 33), "violin": ("Violín", 40), "viola": ("Viola", 41), "cello": ("Chelo", 42),
    "contrabass": ("Contrabajo", 43), "orchestral_harp": ("Arpa", 46), "timpani": ("Timbales", 47),
    "string_ensemble": ("Cuerdas", 48), "synth_strings": ("Cuerdas sintéticas", 50), "voice": ("Voz", 52),
    "orchestra_hit": ("Golpe de orquesta", 55), "trumpet": ("Trompeta", 56), "trombone": ("Trombón", 57),
    "tuba": ("Tuba", 58), "french_horn": ("Trompa", 60), "brass_section": ("Metales", 61),
    "soprano_and_alto_sax": ("Saxo alto", 65), "tenor_sax": ("Saxo tenor", 66), "baritone_sax": ("Saxo barítono", 67),
    "oboe": ("Oboe", 68), "english_horn": ("Corno inglés", 69), "bassoon": ("Fagot", 70),
    "clarinet": ("Clarinete", 71), "flutes": ("Flautas", 73), "synth_lead": ("Sinte solista", 81),
    "synth_pad": ("Sinte pad", 89), "drums": ("Batería", 0),
}


def ruta_muscriptor() -> Path | None:
    for t in ("large", "medium", "small"):
        d = MODELOS / f"muscriptor-{t}"
        if d.is_dir():
            for f in d.glob("*.safetensors"):
                return f
    return None


def multi(audio: np.ndarray, sr: int, instrumentos: list[str] | None = None, progreso: Progreso = _nada,
          haz: int = 1) -> list[Pista]:
    from muscriptor import NoteEndEvent, TranscriptionModel
    from muscriptor.events import ProgressEvent
    pesos = ruta_muscriptor()
    if pesos is None:
        raise RuntimeError("Falta MuScriptor: ejecuta instalar_muscriptor.bat")
    dev = dispositivo()
    modelo = TranscriptionModel.load_model(pesos, device=dev)
    mono = a_mono(audio, sr, 16000)
    pistas: dict[str, Pista] = {}
    with torch.inference_mode():
        for e in modelo.transcribe((torch.from_numpy(mono)[None], 16000), instruments=instrumentos, beam_size=haz):
            if isinstance(e, ProgressEvent):
                progreso(e.completed / max(1, e.total))
            elif isinstance(e, NoteEndEvent):
                s = e.start_event
                nombre, prog = _GRUPOS.get(s.instrument, (s.instrument, 0))
                bat = s.instrument == "drums"
                p = pistas.setdefault(s.instrument, Pista(nombre, prog, bat))
                fin = s.start_time + 0.1 if bat else max(e.end_time, s.start_time + 0.03)
                p.notas.append(Nota(float(s.start_time), float(fin), int(s.pitch)))
    del modelo
    liberar()
    for p in pistas.values():
        p.notas.sort(key=lambda n: (n.inicio, n.tono))
        velocidades(p.notas, mono, 16000)
    progreso(1.0)
    return list(pistas.values())


# --- Los demás instrumentos ------------------------------------------------------------------------
_FAMILIAS = ((8, "Piano", 0), (16, "Percusión cromática", 11), (24, "Órgano", 16), (32, "Guitarra", 27),
             (40, "Bajo", 33), (56, "Cuerdas", 48), (64, "Metales", 61), (72, "Maderas", 65), (80, "Flauta", 73),
             (88, "Sinte solista", 81), (96, "Sinte pad", 89), (102, "Voz", 52), (129, "Otros", 48))


def _yourmt3(audio: np.ndarray, sr: int, progreso: Progreso = _nada) -> list[Pista]:
    """YourMT3+ y Basic Pitch fusionados (motor/yourmt3.py), en un proceso aparte."""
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
            raise RuntimeError("Ha fallado el modelo de sintes, cuerdas y vientos (detalles en AudioToMidi.log).")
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


def hay_otros() -> bool:
    return ruta_muscriptor() is not None or (MODELOS / "yourmt3-nops.safetensors").is_file()


def otros(audio: np.ndarray, sr: int, progreso: Progreso = _nada) -> list[Pista]:
    """Sintes, cuerdas, vientos...: MuScriptor si está instalado; si no, YourMT3+ con Basic Pitch."""
    return multi(audio, sr, None, progreso) if ruta_muscriptor() else _yourmt3(audio, sr, progreso)
