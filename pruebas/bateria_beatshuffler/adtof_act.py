import sys; sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor")
import numpy as np, torch, tempfile, glob, os, shutil
from pathlib import Path
from atm import base
torch.cuda.set_per_process_memory_fraction(.15)
from adtof_pytorch import FRAME_RNN_THRESHOLDS,LABELS_5,calculate_n_bins,create_frame_rnn_model,get_default_weights_path,load_audio_for_model,load_pytorch_weights
print(LABELS_5,FRAME_RNN_THRESHOLDS)
T=Path(sys.argv[1]); m=load_pytorch_weights(create_frame_rnn_model(calculate_n_bins()),get_default_weights_path()).cuda().eval()
D=Path(r"H:\Proyectos de IA\_datos\BeatShuffler\BeatShufflerData_D\IDMT-SMT-Drums\datos\audio")
fs=sorted(Path(r"H:\Proyectos de IA\AudioToMidi\vendor\MDBDrumsPlusPlus\audio").glob("*.wav"))+sorted(D.glob("RealDrum*MIX.wav"))+sorted(D.glob("TechnoDrum*MIX.wav"))+sorted(D.glob("WaveDrum*MIX.wav"))[::6]
import soundfile as sf
for f in fs:
    w=T/"wav"/(f.stem.replace("#","_")+".wav"); x=base.cargar_audio(f); sf.write(w,x.T,44100,subtype="FLOAT")
    with torch.inference_mode(): a=m(load_audio_for_model(str(w)).cuda()).cpu().numpy()
    np.save(T/"adt"/(w.stem+".npy"),np.squeeze(a))
print(len(fs),a.shape)
