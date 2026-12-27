"""El timbre que no se usó para aprender (sf_ep2), con varios pesos."""
from examina import *
for v in ("actual", "a_50", "b_50"):
    pon(v if v == "actual" else str(D / f"pesos_{v}.pt"))
    for q in ("elegir_e", "examen_e"):
        for f in sorted((D / q).glob("sf_ep2*.npz")):
            z = np.load(f); print(v, q, f.stem, *(f"{k} {f1(cuenta(refs(z['notas']), oye(x if (x := z[k].astype(np.float32) / 32768).ndim == 2 else np.stack([x, x]), 22050))):.3f}" for k in ("sep", "limpia")), len(refs(z["notas"])), flush=True)
