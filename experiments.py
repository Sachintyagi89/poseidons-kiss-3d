"""The experiments of the 3D study. Usage: python3 experiments.py <name> [workers]

  bowls6    Astra's own comparison (Wide basin vs Custom #18) in 3D on Astra's 6 mm grid, its first 60 drops
  bowls45   the same comparison on a 4.5 mm grid, its first 30 drops
  grid      12 screening drops on 6 and 3.75 mm grids (the 4.5 mm grid is the 100 mm rows of "depth")
  depth     12 screening drops at four water depths, 4.5 mm grid
  depthfine 12 screening drops in 70, 40 and 20 mm of water, 3.75 mm grid
"""
import csv
import sys

import runner

RHO = 1.06   # measured stool density is 1.06 to 1.09 g/ml (Penn et al. 2018, Water Research 132)
T = 0.7
# Bowl walls from noclipepe/poseidons-kiss: left and right wall distance (mm) at heights 0, 40, 100, 150, 210, 260, 300 mm.
WIDE = [128, 161, 186, 194, 199, 204, 206] * 2   # "Wide basin", the best standard bowl in the study
C18 = [44, 152, 158, 189, 194, 205, 206] * 2     # "Custom #18", the winner of the study
# The first 60 (offset, radius) pairs of the study's 120 validation drops (seed 1791).
DROPS = [(float(r["offset_mm"]), float(r["radius_mm"])) for r in csv.DictReader(open(runner.HERE + "/data/drops.csv"))]
SCREEN = [(x, r) for r in (18, 23, 27, 31) for x in (-15, 0, 15)]   # Astra's 12 screening drops


def tasks(name):
    if name in ("bowls6", "bowls45"):
        h, n = (6, 60) if name == "bowls6" else (4.5, 30)   # pairs are run together, the first n of Astra's 120 drops
        return [(lab, p, x, 0.0, r, RHO, h, T, 1, 100) for x, r in DROPS[:n] for lab, p in (("wide", WIDE), ("c18", C18))]
    if name == "grid":
        return [("wide", WIDE, x, 0.0, r, RHO, h, T, 1, 100) for h in (6, 3.75) for x, r in SCREEN]
    if name == "depth":
        return [("wide", WIDE, x, 0.0, r, RHO, 4.5, T, 1, d) for d in (100, 70, 40, 20) for x, r in SCREEN]
    if name == "depthfine":
        return [("wide", WIDE, x, 0.0, r, RHO, 3.75, T, 1, d) for d in (20, 40, 70) for x, r in SCREEN]
    raise SystemExit(__doc__)


if __name__ == "__main__":
    name = sys.argv[1]
    runner.run(tasks(name), f"{runner.HERE}/data/{name}.csv", int(sys.argv[2]) if len(sys.argv) > 2 else 9)
