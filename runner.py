"""Run many drops in parallel and append the results to a CSV.

Each task is (label, profile[14], offx, offy, radius, density, h, T, seed, water_mm).
Finished rows are kept, so an interrupted batch resumes where it stopped.
"""
import concurrent.futures as cf
import csv
import os
import subprocess as sp

HERE = os.path.dirname(os.path.abspath(__file__))
SOLVER = os.path.join(HERE, "solve3d")
ENV = dict(os.environ, POS_DRIFT="0.15", POS_DRIFT_T="1.5", POS_TOP="640")
COLS = ["label", "offx", "offy", "radius", "density", "h", "T", "seed", "water_mm",
        "peak_mm", "h8_mm", "n97", "vol97_ml", "escaped_ml", "maxdepth_mm", "steps", "cells"]


def key(t):
    label, prof, ox, oy, r, rho, h, T, seed, water = t
    return (label, f"{ox:.4f}", f"{oy:.4f}", f"{r:.4f}", f"{rho:.3f}", f"{h:g}", f"{T:g}", str(seed), f"{water:g}")


def one(t):
    label, prof, ox, oy, r, rho, h, T, seed, water = t
    args = [SOLVER] + [str(x) for x in prof] + [f"{ox:.4f}", f"{oy:.4f}", f"{r:.4f}", f"{rho:.3f}", f"{h:g}", f"{T:g}", str(seed)]
    out = sp.check_output(args, env=dict(ENV, POS_WATER=f"{water:g}")).decode().split()
    return list(key(t)) + out


def run(tasks, path, workers=9):
    done = set()
    if os.path.exists(path):
        with open(path) as f:
            for row in csv.DictReader(f):
                done.add(tuple(row[c] for c in COLS[:9]))
    todo = [t for t in tasks if key(t) not in done]
    new = not os.path.exists(path)
    with open(path, "a", newline="") as f:
        w = csv.writer(f)
        if new:
            w.writerow(COLS)
        with cf.ThreadPoolExecutor(workers) as pool:
            for i, row in enumerate(pool.map(one, todo)):
                w.writerow(row)
                f.flush()
                if (i + 1) % 20 == 0:
                    print(f"{path}: {i + 1}/{len(todo)}", flush=True)
    print(f"{path}: done, {len(todo)} new rows", flush=True)


def load(path):
    with open(path) as f:
        return list(csv.DictReader(f))
