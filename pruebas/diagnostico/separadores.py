"""Guarda en datos/separadores lo que separa cada modelo (mono, float16, 44,1 kHz): el actual, X-LANCE sobre «otros» y el Mega de 53 pistas, sobre la mezcla y sobre «otros».
    python separadores.py resto de [n]"""
import sys, time
from convierte import *
import copy
from bs_roformer.inference import load_run_config
from bs_roformer.utils import demix_track, get_model_from_config, load_checkpoint_state, prepare_model_for_inference
O = R / "datos/separadores"; O.mkdir(exist_ok=True); Q = R / "modelos/comparar"; P = lambda *a: print(*a, file=C._protocolo, flush=True)
CAB = ["acoustic-guitar", "electric-guitar", "guitar", "piano", "digital-piano", "keys", "harpsichord", "organ", "synth", "strings", "bowed_strings", "brass", "wind", "woodwind", "flute", "saxophone", "harp", "bells", "glockenspiel", "marimba", "accordion", "harmonica", "bass", "vocal"]

def carga(cual):
    if cual == "mega":
        cfg = load_run_config(Q / "mega53.yaml"); ins = list(cfg.training.instruments); idx = [ins.index(k) for k in CAB]
        sd = load_checkpoint_state(Q / "mega53.ckpt", map_location="cpu"); sd = sd.get("state_dict", sd)
        nuevo = {}
        for k, v in sd.items():
            if k.startswith("mask_estimators."):
                _, i, r = k.split(".", 2)
                if int(i) in idx: nuevo[f"mask_estimators.{idx.index(int(i))}.{r}"] = v
            else: nuevo[k] = v
        cfg.model.num_stems = len(CAB); cfg.training.instruments = CAB; sd = nuevo
    else:
        cfg = load_run_config(R / "modelos/BS-Rofo-SW-Fixed.yaml"); cfg.model.num_stems = 1; cfg.training.target_instrument = cual; cfg.training.instruments = [cual]
        sd = torch.load(Q / {"syn": "syn_mss1.pth", "orch": "orch_mss1.pth"}[cual], map_location="cpu", weights_only=True)
    cfg.inference.num_overlap = 2; dev = torch.device("cuda"); mo = get_model_from_config("bs_roformer", cfg); mo.load_state_dict(sd); return cfg, prepare_model_for_inference(mo.to(dev), dev).eval()
def pasa(cm, x): r, _ = demix_track(cm[0], cm[1], torch.from_numpy(x), torch.device("cuda")); return {k: np.asarray(v)[:, :x.shape[1]] for k, v in r.items()}
def guarda(n, k, v): np.save(O / f"{n}_{k}.npy", v.mean(0).astype(np.float16))

if __name__ == "__main__":
    a, b = int(sys.argv[1]), int(sys.argv[2]); L = sorted({r["cancion"] for r in refs})[a::b][: int(sys.argv[3]) if len(sys.argv) > 3 else None]
    L = [n for n in L if not (O / f"{n}_megao_vocal.npy").exists()]; sw = {}
    for n in L:
        x = lee(S / n / "mix.wav"); sw[n] = m.separar(x); [guarda(n, f"sw_{k}", v) for k, v in sw[n].items()]; P(n, "actual")
    for q in ("syn", "orch", "mega"):
        cm = carga(q); torch.cuda.reset_peak_memory_stats()
        for n in L:
            t = time.time(); [guarda(n, f"{'megao' if q == 'mega' else 'x'}_{k}", v) for k, v in pasa(cm, sw[n]["other"]).items()]
            if q == "mega": [guarda(n, f"mega_{k}", v) for k, v in pasa(cm, lee(S / n / "mix.wav")).items()]
            P(n, q, f"{time.time() - t:.0f} s, pico {torch.cuda.max_memory_allocated() / 2**30:.1f} GB")
        del cm; torch.cuda.empty_cache()
