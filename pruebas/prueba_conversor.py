"""Pasa audios reales cortos por el conversor que usa el plugin y comprueba que el resultado se guarda y se puede leer.

    python prueba_conversor.py [guitarra voz bajo bateria platillos piano]
"""
import json, subprocess, sys, tempfile
from pathlib import Path
import numpy as np, soundfile as sf, pretty_midi
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf-8")
from atm import base
VC = R.parent / "VocalChief/data"
AUDIOS = {"guitarra": VC / "guitarset/audio_mono-mic/00_BN1-129-Eb_comp_mic.wav", "voz": VC / "vocadito/Audio/vocadito_1.wav",
          "bajo": R / "datos/babyslakh_16k/Track00001/stems", "bateria": R / "vendor/MDBDrumsPlusPlus/audio/MusicDelta_Britpop_Drum.wav",
          "platillos": R / "vendor/MDBDrumsPlusPlus/audio/MusicDelta_Shadows_Drum.wav",  # crash y ride desde el primer compás
          "piano": next((R / "datos/maestro").glob("*.wav"))}
mal = 0
for modo in sys.argv[1:] or AUDIOS:
    f = AUDIOS[modo]
    if f.is_dir():
        import yaml
        f = next(f / f"{k}.wav" for k, i in yaml.safe_load((f.parent / "metadata.yaml").read_text())["stems"].items() if i["inst_class"] == "Bass")
    with tempfile.TemporaryDirectory() as t:
        t = Path(t); x = base.cargar_audio(f); a = 44100 * (20 if modo == "bajo" else 0); sf.write(t / "audio de prueba.wav", x[:, a:a + 44100 * 12].T, 44100)
        r = subprocess.run([sys.executable, "-W", "ignore", str(R / "motor/convertir.py"), str(t / "audio de prueba.wav"), "--modo", "bateria" if modo == "platillos" else modo, "--salida", str(t), "--json", str(t / "r.json"),
                            "--escucha", str(t / "escucha.wav")],
                           capture_output=True, encoding="utf-8")
        fin = json.loads(r.stdout.strip().splitlines()[-1]); ok = r.returncode == 0 and fin["tipo"] == "resultado"; n = 0
        if ok:
            d = json.load(open(t / "r.json", encoding="utf-8")); n = sum(len(p["notas"]) for p in d["pistas"])
            m = [sum(len(i.notes) for i in pretty_midi.PrettyMIDI(d[k]).instruments) for k in ("fiel", "cuantizado")]
            e = base.cargar_audio(d["escucha"]) if d.get("escucha") else None  # el plugin siempre la pide
            ok = e is not None and abs(e.shape[1] / 44100 - d["duracion"]) < 0.01 and n > 5 and m[0] == n and all(0 <= q[0] < q[1] and 0 <= q[2] < 128 and 0 < q[3] < 128 for p in d["pistas"] for q in p["notas"])
            if modo == "platillos": ok = ok and {49, 51} & {q[2] for p in d["pistas"] for q in p["notas"]}
        print("OK  " if ok else "MAL ", modo, n, "notas" if ok else fin, flush=True); mal += not ok
sys.exit(mal)
