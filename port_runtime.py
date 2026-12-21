"""Runs the port of the 2D study's solver for the 120 validation drops, for the study's 340 steps (0.51 s) and for 700 steps (1.05 s).
Shows whether the study's run ends before the splash reaches its top. Writes data/port_runtime.csv and prints the summary."""
import csv, subprocess, statistics as st
from concurrent.futures import ThreadPoolExecutor
from math import comb
WIDE = [128,161,186,194,199,204,206]*2
C18 = [44,152,158,189,194,205,206]*2
drops = list(csv.DictReader(open("data/drops.csv")))
def run(a):
    bowl, x, r = a
    return [float(v) for v in subprocess.check_output(["./astra2d_port", *map(str, bowl), x, r, "/dev/null", "700"]).split()]
res = {}
for name, bowl in (("wide", WIDE), ("c18", C18)):
    with ThreadPoolExecutor(8) as pool:
        res[name] = list(pool.map(run, [(bowl, d["offset_mm"], d["radius_mm"]) for d in drops]))
with open("data/port_runtime.csv", "w", newline="") as f:
    w = csv.writer(f); w.writerow(["bowl", "case", "peak_340", "markers_340", "peak_step", "peak_700", "markers_700"])
    for name in res:
        for i, o in enumerate(res[name]): w.writerow([name, i, *o])
def sign_p(a, b):
    n, k = a + b, min(a, b)
    return min(1.0, 2 * sum(comb(n, i) for i in range(k + 1)) / 2 ** n)
for name, o in res.items():
    print(f"{name}: median peak {st.median(x[0] for x in o):.1f} mm at 340 steps, {st.median(x[3] for x in o):.1f} mm at 700 steps"
          f" | peak in the last 10 steps of the 340: {sum(x[2] >= 330 for x in o)}/120"
          f" | high splashes {sum(x[1] >= 3 for x in o)} at 340, {sum(x[4] >= 3 for x in o)} at 700")
for col, label in ((0, "340 steps"), (3, "700 steps")):
    lo = sum(c[col] < w[col] for w, c in zip(res["wide"], res["c18"])); hi = sum(c[col] > w[col] for w, c in zip(res["wide"], res["c18"]))
    print(f"{label}: Custom #18 lower in {lo}, wide bowl lower in {hi}, sign test p = {sign_p(lo, hi):.3f}")
for col, label in ((1, "340 steps"), (4, "700 steps")):
    b = sum(w[col] >= 3 and c[col] < 3 for w, c in zip(res["wide"], res["c18"])); c_ = sum(w[col] < 3 and c[col] >= 3 for w, c in zip(res["wide"], res["c18"]))
    print(f"{label}: high splash only in wide {b}, only in Custom #18 {c_}, McNemar p = {sign_p(b, c_):.3f}")
