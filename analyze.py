"""Summaries and paired tests for the 3D study. Reads data/*.csv, prints a report, writes data/summary.json.

h8 is the highest level above still water that 0.2 ml of water reaches at the same moment.
It is less noisy than one stray marker.
A "kiss" is 0.2 ml of water at the line 197 mm above the floor. That is 97 mm above the standard 100 mm of water.
The line stays 197 mm above the floor when the water is shallower, because the seat does not move.
"""
import csv
import json
import math
import os
import statistics as st

HERE = os.path.dirname(os.path.abspath(__file__))
LINE_ABS = 197.0


def kiss(r):
    return float(r["water_mm"]) + float(r["h8_mm"]) >= LINE_ABS


def load(name):
    p = f"{HERE}/data/{name}.csv"
    return list(csv.DictReader(open(p))) if os.path.exists(p) else []


def binom_two_sided(k, n):
    """Exact two-sided binomial test against p = 0.5."""
    if n == 0:
        return 1.0
    k = min(k, n - k)
    return min(1.0, 2 * sum(math.comb(n, i) for i in range(k + 1)) / 2 ** n)


def med(xs):
    return st.median(xs) if xs else float("nan")


def paired(rows, a, b):
    A = {(r["offx"], r["radius"]): r for r in rows if r["label"] == a}
    B = {(r["offx"], r["radius"]): r for r in rows if r["label"] == b}
    keys = [k for k in A if k in B]
    ha = [float(A[k]["h8_mm"]) for k in keys]; hb = [float(B[k]["h8_mm"]) for k in keys]
    ka = [kiss(A[k]) for k in keys]; kb = [kiss(B[k]) for k in keys]
    lower_b = sum(y < x for x, y in zip(ha, hb)); lower_a = sum(x < y for x, y in zip(ha, hb))
    only_a = sum(x and not y for x, y in zip(ka, kb)); only_b = sum(y and not x for x, y in zip(ka, kb))
    return {
        "pairs": len(keys), f"median_h8_{a}": round(med(ha), 1), f"median_h8_{b}": round(med(hb), 1),
        f"kisses_{a}": sum(ka), f"kisses_{b}": sum(kb),
        f"lower_in_{b}": lower_b, f"lower_in_{a}": lower_a, "sign_p": round(binom_two_sided(lower_b, lower_a + lower_b), 4),
        "mcnemar_p": round(binom_two_sided(only_a, only_a + only_b), 4),
        f"worst_{a}": round(max(ha), 1) if ha else None, f"worst_{b}": round(max(hb), 1) if hb else None,
    }


out = {}
for name in ("bowls6", "bowls45"):
    rows = load(name)
    if rows:
        out[name] = paired(rows, "wide", "c18")
        print(name, json.dumps(out[name]))

def block(rs):
    return {"n": len(rs), "median_h8": round(med([float(r["h8_mm"]) for r in rs]), 1),
            "max_h8": round(max(float(r["h8_mm"]) for r in rs), 1),
            "median_reach": round(med([float(r["h8_mm"]) + float(r["water_mm"]) for r in rs]), 1),
            "max_reach": round(max(float(r["h8_mm"]) + float(r["water_mm"]) for r in rs), 1),
            "kisses": sum(kiss(r) for r in rs)}


# every screening run on the Wide basin, from the three sweeps. reach = height above the floor.
rows = load("grid") + load("depth") + load("depthfine")
if rows:
    out["grid"] = {}
    for h in sorted({r["h"] for r in rows}, key=float, reverse=True):
        rs = [r for r in rows if r["h"] == h and float(r["water_mm"]) == 100]
        if rs:
            out["grid"][h] = block(rs)
            print("grid h=%s" % h, json.dumps(out["grid"][h]))
    out["depth"] = {}
    for h in sorted({r["h"] for r in rows if float(r["water_mm"]) != 100}, key=float, reverse=True):
        out["depth"][h] = {}
        for d in sorted({r["water_mm"] for r in rows if r["h"] == h}, key=float, reverse=True):
            rs = [r for r in rows if r["h"] == h and r["water_mm"] == d]
            out["depth"][h][d] = block(rs)
            print("depth h=%s water=%s" % (h, d), json.dumps(out["depth"][h][d]))

json.dump(out, open(f"{HERE}/data/summary.json", "w"), indent=1)
