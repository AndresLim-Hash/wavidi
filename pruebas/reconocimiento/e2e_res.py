import sys; from pathlib import Path; from collections import defaultdict; T=Path(__file__).parent; D=defaultdict(lambda:[0]*14)
for f in T.glob(sys.argv[1]):
    for l in open(f,encoding="utf8",errors="replace"):
        q=l.split()
        if q[:1]==["R"]: D[q[1],q[2]]=[a+int(b) for a,b in zip(D[q[1],q[2]],q[3:])]
F=lambda a,b,c:2*a/max(1,b+c)
for (c,m),v in sorted(D.items(),key=lambda z:(z[0][1],z[0][0])): print(f"{m:7}{c:8} ataques {v[1]:4} | antes: bien {v[0]:4} F {F(*v[:3]):.2f} otros golpes {v[3]:4} | nuevo: bien {v[7]:4} F {F(*v[7:10]):.2f} otros golpes {v[10]:4}"+(f" | batería F {F(*v[4:7]):.3f} -> {F(*v[11:14]):.3f}" if m=="mezcla" else ""))
