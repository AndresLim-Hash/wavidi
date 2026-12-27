import sys; from examina import *
def si(r, e): a = (r @ e) / (r @ r); return 10 * np.log10(((a * r) ** 2).sum() / ((e - a * r) ** 2).sum())
print(sys.argv[1], "dB: percentiles 10 25 50 75 90", np.percentile([si(z["limpia"].astype("f8"), z["sep"].astype("f8")) for z in map(np.load, (D / sys.argv[1]).glob("*.npz"))], (10, 25, 50, 75, 90)).round(1))
