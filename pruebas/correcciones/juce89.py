import subprocess,tempfile,shutil,sys,numpy as np; from pathlib import Path
B=Path(sys.argv[1]); m=0;n=0;c=0
for w in sorted((B/"wav").glob("*.wav"))[::4]:
    with tempfile.TemporaryDirectory() as t:
        shutil.copy(w,Path(t)/"b.wav"); shutil.copy(B/"ons"/(w.stem+".txt"),Path(t)/"inicios.txt")
        subprocess.run([r"H:\Proyectos de IA\AudioToMidi\motor\bin\NombrarBateria.exe"],cwd=t,check=True)
        a=np.loadtxt(Path(t)/"nombres.txt",ndmin=2); b=np.loadtxt(B/"nom"/(w.stem+".txt"),ndmin=2)
        m=max(m,np.abs(a-b).max()); n+=len(a); c+=(a[:,1:24].argmax(1)!=b[:,1:24].argmax(1)).sum()
print("golpes",n,"diferencia maxima",m,"nombres distintos",c)
