"""Extrae solo los pesos de los archivos de YourMT3+ a modelos/yourmt3-*.safetensors (sin pickle). «ps» no se usa: solo si está."""
import sys
from pathlib import Path
R = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(R / "motor/libs_yourmt3"), str(R / "vendor/YourMT3/amt/src")]
import numpy as np, torch
from numpy._core.multiarray import _reconstruct, scalar
from safetensors.torch import save_file
from utils.event_codec import FastCodec
from utils.note_event_dataclasses import Event, EventRange
from utils.task_manager import TaskManager
from utils.tokenizer import NoteEventTokenizer
tipos = [FastCodec, Event, EventRange, TaskManager, NoteEventTokenizer, np.ndarray, np.dtype,
         (_reconstruct, "numpy.core.multiarray._reconstruct"), (scalar, "numpy.core.multiarray.scalar"),
         *{type(np.dtype(d)) for d in ("f4", "f8", "i2", "i4", "i8", "u1", "?", "U1")}]
for nombre, carpeta in (("nops", "*_b36_nops"), ("ps", "*_b80_ps2")):
    ck = next((R / "vendor/YourMT3/amt/logs/2024").glob(carpeta + "/checkpoints/*.ckpt"), None)
    if ck is None and nombre == "ps":
        continue
    with torch.serialization.safe_globals(tipos):
        sd = torch.load(ck, map_location="cpu", weights_only=True)["state_dict"]
    save_file({k: v.clone().contiguous() for k, v in sd.items() if "pitchshift" not in k},
              R / f"modelos/yourmt3-{nombre}.safetensors")
    print(nombre, len(sd))
