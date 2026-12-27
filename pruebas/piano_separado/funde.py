"""Pesos a medio camino entre los de serie y los afinados.   python funde.py NOMBRE parte... -> pesos_NOMBRE_50.pt para la parte 0.5"""
import sys; from pathlib import Path; import torch, transkun
D = Path(__file__).parents[2] / "datos/piano_separado"; c = torch.load(Path(transkun.__file__).parent / "pretrained/2.0.pt", map_location="cpu", weights_only=True); a = c.get("best_state_dict", c.get("state_dict")); n = sys.argv[1]
b = torch.load(D / f"pesos_{n}.pt", map_location="cpu", weights_only=True)["state_dict"]
for p in map(float, sys.argv[2:]): torch.save({"state_dict": {k: (a[k].float() * (1 - p) + b[k].float() * p).half() if a[k].is_floating_point() else a[k] for k in b}}, D / f"pesos_{n}_{round(p * 100)}.pt")
