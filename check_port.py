"""Checks astra2d_port against the archived results of the 2D study.
The study's own compiler check gives the yardstick: on another build, the wide bowl gave a median peak of
78.2 to 81.2 mm and 15 to 20 high splashes; Custom #18 gave 75.8 to 77.9 mm and 7 to 10. Archive: 78.67 / 17 and 75.05 / 8.
Usage: python3 check_port.py <path to the study's runs.csv>
"""
import csv, subprocess, sys, statistics as st
from concurrent.futures import ThreadPoolExecutor
WIDE = [128,161,186,194,199,204,206]*2
C18 = [44,152,158,189,194,205,206]*2
rows = list(csv.DictReader(open(sys.argv[1])))
val = [r for r in rows if r["stage"] == "validation"]
arch = {4: val[:120], 23: val[120:]}
def run(args):
    bowl, x, r = args
    return [float(v) for v in subprocess.check_output(["./astra2d_port", *map(str, bowl), x, r]).split()]
for name, bowl, key in (("Wide basin", WIDE, 4), ("Custom #18", C18, 23)):
    a = arch[key]
    assert all(int(r["profile"]) == key for r in a)
    with ThreadPoolExecutor(8) as pool:
        out = list(pool.map(run, [(bowl, r["offset_mm"], r["radius_mm"]) for r in a]))
    ap = [float(r["peak_mm"]) for r in a]; am = [float(r["markers_above_97mm"]) for r in a]
    pp = [o[0] for o in out]; pm = [o[1] for o in out]
    same = sum(abs(x - y) < 0.01 for x, y in zip(ap, pp))
    close = sum(abs(x - y) < 10 for x, y in zip(ap, pp))
    print(f"{name}: archive median {st.median(ap):.2f} mm, high {sum(m >= 3 for m in am)} | port median {st.median(pp):.2f} mm, high {sum(m >= 3 for m in pm)}"
          f" | identical {same}/120, within 10 mm {close}/120")
