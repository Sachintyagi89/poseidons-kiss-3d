"""Measures the same drop in the port of the 2D study's solver and in the 3D solver.
Reads video/dumps/astra.bin (astra2d_port, 700 steps of 1.5 ms; the study stops at step 340),
video/dumps/mine.bin (solve3d, a frame each 1.5 ms, 0.3 s) and video/dumps/cmp3d.bin (the same 3D run, a frame each 3.5 ms, 0.7 s).
The 2D run starts with the object 230 mm above the water. The 3D run starts 4.5 mm above the water.
So 3D frame i sits next to 2D step 143 + i. After step 343 the 3D values come from the 0.7 s dump.
Writes video/astra.js and prints the summary. Run from the project root.

speed  speed of the object, m/s
wall   rise of the water surface 130 to 180 mm from the centre (the wall is at 186 mm), mm
air    share of all the water that is more than 20 mm above the still level, %
gap    width of the hole in the water, 10 mm below the still level, mm
top    height of the highest marker above the still level, mm
over   share of all the water that is above the line 97 mm over the still level, %
"""
import json, struct
import numpy as np

LEAD = 143          # 2D steps before the 3D run starts
IMPACT = 144.4      # 2D step at which the object touches the water

def frames(path):
    with open(path, "rb") as f:
        hd = struct.unpack("8f", f.read(32)); f.read(56)
        while True:
            b = f.read(4)
            if len(b) < 4: return
            n = struct.unpack("i", b)[0]
            body = struct.unpack("5f", f.read(20))
            q = np.frombuffer(f.read(6 * n), dtype=np.int16).reshape(n, 3) / 64.0
            f.read(n)
            yield hd, body, q

def measure(path, flat):
    rows, base = [], None
    edges = np.arange(130, 180.1, 10.0)
    for hd, (t, cx, cy, cz, vz), q in frames(path):
        water, rad = hd[7], hd[4]
        d = np.abs(q[:, 0]) if flat else np.hypot(q[:, 0], q[:, 1])
        z = q[:, 2]
        surf = np.array([np.percentile(z[(d >= a) & (d < b)], 98) for a, b in zip(edges[:-1], edges[1:])])
        if base is None: base = surf
        band = (z > water - 15) & (z < water - 5)
        dc = np.abs(q[:, 0] - cx) if flat else np.hypot(q[:, 0] - cx, q[:, 1] - cy)
        k = 2 if flat else 20
        gap = 2 * float(np.sort(dc[band])[k]) if band.sum() > k else 0.0
        if cz + rad > water - 15: gap = 0.0   # the object is still in this band
        up = z - water
        rows.append(dict(speed=round(abs(vz) / 1000, 2), wall=round(max(float((surf - base).max()), 0), 1),
                         air=round(100 * float((up > 20).mean()), 2), gap=round(gap, 1),
                         top=round(max(float(up.max()), 0), 1), over=round(100 * float((up >= 97).mean()), 3)))
    return rows

a = measure("video/dumps/astra.bin", True)
m = measure("video/dumps/mine.bin", False)
v0 = m[0]["speed"]
lead = [dict(speed=round(max(v0 - 9.81 * (LEAD - i) * 0.0015, 0), 2), wall=0, air=0, gap=0, top=0, over=0) for i in range(LEAD)]
m = lead + m
late = measure("video/dumps/cmp3d.bin", False)
EXT = [min(len(late) - 1, round(((s - IMPACT) * 1.5 - 2.1) / 3.5)) for s in range(len(a))]   # 3D late frame for each 2D step
m = m + [late[EXT[s]] for s in range(len(m), len(a))]
tau = [round((i - IMPACT) * 1.5, 1) for i in range(len(a))]
json.dump(dict(tau=tau, astra=a, mine=m, lead=LEAD, ext=EXT, mineFrames=len(lead) + 201), open("video/astra.js", "w"))
s = open("video/astra.js").read(); open("video/astra.js", "w").write("window.AST = " + s + ";\n")
i50 = min(range(len(tau)), key=lambda i: abs(tau[i] - 50))
for name, r in (("2D study (port), first 340 steps", a[:340]), ("2D study (port), 700 steps", a), ("3D", m)):
    mx = lambda k: max(x[k] for x in r)
    arg = lambda k: tau[max(range(len(r)), key=lambda i: r[i][k])]
    print(f"{name}: frames {len(r)} | speed at +50 ms {r[i50]['speed']} m/s | wall {mx('wall')} mm at {arg('wall')} ms | air {mx('air')} % at {arg('air')} ms"
          f" | gap {mx('gap')} mm at {arg('gap')} ms | top {mx('top')} mm at {arg('top')} ms | over line {mx('over')} % at {arg('over')} ms")
