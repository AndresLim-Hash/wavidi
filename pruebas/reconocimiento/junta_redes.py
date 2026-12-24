import torch,sys; r="H:/Proyectos de IA/AudioToMidi/datos/oido/red_"   # media de pesos de redes que parten del mismo punto
q=[torch.load(f"{r}{a}.pt") for a in sys.argv[2:]]; torch.save({k:(sum(x[k].float() for x in q)/len(q)).to(q[0][k].dtype) for k in q[0]},f"{r}{sys.argv[1]}.pt")
