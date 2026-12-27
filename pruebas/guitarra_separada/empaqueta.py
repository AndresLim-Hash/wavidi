"""pesos_NOMBRE.pth -> modelos/oido_guitarra.pt: a media precisión y sin lo que la red calcula sola al crearse.   python empaqueta.py b"""
from examina import *; from piano_transcription_inference.models import Regress_onset_offset_frame_velocity_CRNN as Red
P = torch.load(D / f"pesos_{sys.argv[1]}.pth", map_location="cpu", weights_only=True)["model"]; nueva = Red(100, 88).state_dict(); sal = {}
for k, v in P.items():
    if k.startswith(("spectrogram_extractor", "logmel_extractor")): assert torch.allclose(v, nueva[k], atol=1e-6), k; continue
    sal[k] = v.half() if v.is_floating_point() and v.ndim > 1 else v.clone()
torch.save({"model": sal}, m.MODELOS / "oido_guitarra.pt"); print(len(sal), "de", len(P), (m.MODELOS / "oido_guitarra.pt").stat().st_size / 2**20, "MB")
