"""Measures the same drop in the 2D model and the 3D model. Reads video/dumps/cmp2d.bin and cmp3d.bin.
Writes video/compare.js for the side-by-side page and prints the summary.

wall_mm   rise of the water surface in the zone 130 to 180 mm from the centre (the wall is at 186 mm)
air_pct   share of all the water in the bowl that is more than 20 mm above the still level
gap_mm    width of the hole in the water, 10 mm below the still level
top_mm    height above still water that 19 markers reach at the same time
"""
import json, struct, sys
import numpy as np

def frames(path):
    with open(path, "rb") as f:
        hd = struct.unpack("8f", f.read(32)); f.read(56)
        while True:
            b = f.read(4)
            if len(b) < 4: return
            n = struct.unpack("i", b)[0]
            t, cx, cy, cz, vz = struct.unpack("5f", f.read(20))
            q = np.frombuffer(f.read(6 * n), dtype=np.int16).reshape(n, 3) / 64.0
            f.read(n)
            yield hd, t, (cx, cy, cz, vz), q

def measure(path, flat):
    rows, base = [], None
    edges = np.arange(130, 180.1, 5.0)
    for hd, t, body, q in frames(path):
        water = hd[7]
        d = np.abs(q[:, 0]) if flat else np.hypot(q[:, 0], q[:, 1])
        z = q[:, 2]
        surf = np.array([np.percentile(z[(d >= a) & (d < b)], 99) for a, b in zip(edges[:-1], edges[1:])])
        if base is None: base = surf
        band = (z > water - 15) & (z < water - 5)
        dc = np.abs(q[:, 0] - body[0]) if flat else np.hypot(q[:, 0] - body[0], q[:, 1] - body[1])
        gap = 2 * float(np.sort(dc[band])[20]) if band.sum() > 20 else 0.0
        if body[2] + hd[4] > water - 15: gap = 0.0   # the object is still in this band
        up = z - water
        top = float(np.sort(up)[-19])
        rows.append(dict(t=round(float(t), 4), wall=round(float((surf - base).max()), 1),
                         air=round(100 * float((up > 20).mean()), 2), gap=round(gap, 1), top=round(max(top, 0), 1),
                         vz=round(float(-body[3]) / 1000, 2)))
    return rows

out = {}
for name, path, flat in (("flat", "video/dumps/cmp2d.bin", True), ("round", "video/dumps/cmp3d.bin", False)):
    r = measure(path, flat)
    out[name] = r
    print(name, "frames", len(r), " wall max %.1f mm" % max(x["wall"] for x in r), " air max %.2f %%" % max(x["air"] for x in r),
          " gap max %.1f mm" % max(x["gap"] for x in r), " top max %.1f mm" % max(x["top"] for x in r),
          " speed at 50 ms %.2f m/s" % min(r, key=lambda x: abs(x["t"] - 0.05))["vz"])
open("video/compare.js", "w").write("window.CMP = " + json.dumps(out) + ";\n")
