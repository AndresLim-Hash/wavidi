import sys; from pathlib import Path; T=Path(__file__).parent; k0=int(sys.argv[1]); sys.argv=["x","val","1",str(900+k0)]; s=(T/"fabrica.py").read_text(encoding="utf8").split('if __name__')[0]; exec(s); n=0
while n<14:
    try: r=clip()
    except Exception: continue
    if r is None: continue
    y,lab=r; ks={c for _,c in lab}
    if not ks&{I["clap"],I["rim"],I["ohh"],I["crash"],I["ride"]} : continue
    sf.write(T/"sint"/f"{k0}_{n}.wav",y,SR); json.dump([(float(t),int(c)) for t,c in lab],open(T/"sint"/f"{k0}_{n}.json","w")); n+=1
