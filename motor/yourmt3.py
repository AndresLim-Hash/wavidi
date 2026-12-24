"""Sintes, cuerdas y vientos: YourMT3+ (YPTF.MoE+Multi) fusionado con Basic Pitch.

    python yourmt3.py nops|ps|fusion salida.json entrada1.npy [entrada2.npy ...]      (mono, float32, 16 kHz)

Va en un proceso propio porque necesita una versión antigua de transformers. «nops» y «ps» dan YourMT3+ solo.

Escribe en stdout «P <0..1>» según avanza y en salida.json una lista de notas por entrada:
[inicio, fin, tono, programa, es_bateria].
"""
import json
import os
import sys
import types
from collections import Counter
from pathlib import Path

AQUI = Path(__file__).resolve().parent
CODIGO = AQUI.parent / "vendor" / "YourMT3"
sys.path[:0] = [str(AQUI / "libs_yourmt3"), str(CODIGO), str(CODIGO / "amt" / "src")]
os.environ.update(TRANSFORMERS_OFFLINE="1", HF_HUB_OFFLINE="1", TRANSFORMERS_NO_ADVISORY_WARNINGS="1")
_w = types.ModuleType("wandb")  # solo se usa al entrenar
_w.Table = lambda *a, **k: None
sys.modules["wandb"] = _w

if os.name != "nt":  # en Windows lo hace atar_hijos(), en convertir.py: si se cancela la conversión, este proceso también termina
    import threading
    import time

    def _vigilar(padre=os.getppid()):
        while os.getppid() == padre:
            time.sleep(0.3)
        os._exit(1)

    threading.Thread(target=_vigilar, daemon=True).start()

# El protocolo va por el stdout original; lo que impriman las librerías, a stderr.
canal = os.fdopen(os.dup(1), "w", buffering=1)
os.dup2(2, 1)

import numpy as np
import torch

MODELOS = {"nops": "mc13_256_g4_all_v7_mt3f_sqr_rms_moe_wf4_n8k2_silu_rope_rp_b36_nops@last.ckpt",
           "ps": "mc13_256_g4_all_v7_mt3f_sqr_rms_moe_wf4_n8k2_silu_rope_rp_b80_ps2@model.ckpt"}
OPCIONES = ("-p 2024 -tk mc13_full_plus_256 -dec multi-t5 -nl 26 -enc perceiver-tf -sqr 1 -ff moe -wf 4 -nmoe 8 "
            "-kmoe 2 -act silu -epe rope -rp 1 -ac spec -hop 300 -atc 1 -pr 32 -g 1").split()


def _suena(notas, n, tono, tol=0.1) -> bool:
    """¿Hay ya una nota de ese tono con el mismo ataque o que cubra más de la mitad de `n`?"""
    return any(m[2] == tono and (abs(m[0] - n[0]) < tol or min(m[1], n[1]) - max(m[0], n[0]) > 0.5 * (n[1] - n[0]))
               for m in notas)


def basic_pitch(x):
    import tempfile

    import scipy.signal
    import soundfile as sf
    if not hasattr(scipy.signal, "gaussian"):  # retirada en SciPy 1.13
        scipy.signal.gaussian = scipy.signal.windows.gaussian
    import basic_pitch as bp
    from basic_pitch.inference import Model, run_inference
    from basic_pitch.note_creation import model_output_to_notes
    with tempfile.TemporaryDirectory() as t:
        w = Path(t) / "a.wav"
        sf.write(w, x, 16000, subtype="FLOAT")
        crudo = run_inference(w, Model(Path(bp.__file__).parent / "saved_models/icassp_2022/nmp.onnx"))
    # Umbrales medidos con pruebas/otros_fusion.py
    return [[float(a), float(b), int(p), -1, False] for a, b, p, *_ in
            model_output_to_notes(crudo, 0.6, 0.4, min_note_len=11, include_pitch_bends=False)[1]]


def corregir_octava(notas, x):
    """YourMT3+ aprendió de Slakh a escribir muchos sintes una octava por encima de lo que suena.
    Baja la nota si en el audio hay energía clara una octava por debajo y ninguna otra nota la explica."""
    import librosa
    c = np.abs(librosa.cqt(x, sr=16000, hop_length=256, fmin=librosa.midi_to_hz(12), n_bins=90))

    def energia(n, p):
        a, b = int((n[0] + 0.03) * 62.5), int(min(n[1], n[0] + 1) * 62.5)
        t = c[:, a:max(b, a + 1)]
        return float(t[p - 12].mean()) if t.shape[1] and 0 <= p - 12 < 90 else 0.0

    res = []
    for n in notas:
        p = n[2]
        if energia(n, p - 12) > 0.5 * energia(n, p) and not _suena(notas, n, p - 12):
            p -= 12
        if not _suena(res, n, p, 0.05):
            res.append([n[0], n[1], p, *n[3:]])
    return res


def fusionar(notas, x):
    """Suma las notas que solo ve Basic Pitch y les asigna el instrumento más cercano en tiempo y tono."""
    a = corregir_octava([n for n in notas if not n[4]], x)
    res = list(a)
    for n in basic_pitch(x):
        if not _suena(a, n, n[2]):
            if a:
                n[3] = min(a, key=lambda m: 3 * max(0, m[0] - n[1], n[0] - m[1]) + abs(m[2] - n[2]))[3]
            res.append(n)
    return sorted(res)


def main() -> None:
    cual, salida, entradas = sys.argv[1], Path(sys.argv[2]).resolve(), [Path(p).resolve() for p in sys.argv[3:]]
    os.chdir(CODIGO)
    from model_helper import (load_model_checkpoint, merge_zipped_note_events_and_ties_to_notes, mix_notes,
                              slice_padded_array)
    fusion, cual = cual == "fusion", "nops" if cual == "fusion" else cual
    dev = "cuda" if torch.cuda.is_available() else "cpu"
    from safetensors.torch import load_file
    pesos = load_file(AQUI.parent / "modelos" / f"yourmt3-{cual}.safetensors", device=dev)
    # El código original abre su archivo con pickle sin restricciones: aquí recibe los pesos ya extraídos.
    torch.load = lambda *a, **k: {"state_dict": pesos}
    modelo = load_model_checkpoint([MODELOS[cual], *OPCIONES], device=dev)
    faltan = set(modelo.state_dict()) - set(pesos)
    if faltan:
        raise RuntimeError(f"Faltan pesos de YourMT3+: {sorted(faltan)[:5]}")
    largo, fs, tm = modelo.audio_cfg["input_frames"], modelo.audio_cfg["sample_rate"], modelo.task_manager
    res = []
    for k, e in enumerate(entradas):
        x = np.load(e)
        seg = torch.from_numpy(slice_padded_array(x[None], largo, largo).astype("float32")).unsqueeze(1)
        lotes = []
        with torch.inference_mode():
            for i in range(0, len(seg), 8):
                lotes += modelo.inference_file(bsz=8, audio_segments=seg[i:i + 8].to(dev))[0]
                print("P", round((k + min(1, (i + 8) / len(seg))) / len(entradas), 3), file=canal)
        inicios = [largo * i / fs for i in range(len(seg))]
        canales, errores = [], Counter()
        for ch in range(tm.num_decoding_channels):
            z, _, _ = tm.detokenize_list_batches([a[:, ch, :] for a in lotes], inicios, return_events=True)
            n, err = merge_zipped_note_events_and_ties_to_notes(z)
            canales.append(n)
            errores += err
        res.append([[float(n.onset), float(n.offset), int(n.pitch), int(n.program), bool(n.is_drum)]
                    for n in mix_notes(canales)])
        if fusion:
            res[-1] = fusionar(res[-1], x)
        print(e.name, len(res[-1]), dict(errores), file=sys.stderr)
    salida.write_text(json.dumps(res))


if __name__ == "__main__":
    main()
