"""Reparto de los loops de percusión reales: packs de aprendizaje y packs de examen, sin mezclar."""
from pathlib import Path; import zlib; from collections import defaultdict
LCL={"cowbell":"cowbell","conga":"conga","bongo":"bongo","shaker":"shaker","tamb":"tamb","guiro":"guiro","triangle":"triangle","timbale":"timbale","agogo":"agogo","clave":"wood","woodblock":"wood","maraca":"shaker","cabasa":"shaker"}
def reparto():
    a,e=defaultdict(list),defaultdict(list)
    for r,otro in((Path.home()/"Documents/Splice/Samples/packs",False),(Path.home()/"Downloads/drum-machines-collection",True)):
        for p in sorted(r.rglob("*.wav")):
            s=p.stem.lower(); k=[c for c in LCL if c in s]
            try: z=p.stat().st_size
            except OSError: continue
            if len(k)!=1 or not 2e5<z<8e6 or not("loop" in str(p).lower() or z>5e5) or "one" in s: continue
            (a if otro or zlib.crc32(p.relative_to(r).parts[0].encode())%2 else e)[LCL[k[0]]].append(p)
    return a,e
if __name__=="__main__":
    a,e=reparto(); print("aprender",{k:len(v) for k,v in a.items()}); print("examen",{k:len(v) for k,v in e.items()})
