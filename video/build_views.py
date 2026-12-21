"""Builds video/views.js for views.html: for each of the 450 frames of one half of the film, which clip frame each side shows,
and the highest water so far on each side. Run from the project root after the two dumps exist.
One half: 15 frames at the release, 30 frames of fall, then 405 frames of 2 ms each after the object reaches the water."""
import json, struct
import numpy as np

IMPACT = 144.4        # step of the 2D run at which the object touches the water
STOP = 339            # last step of the 2D study's own run (0.51 s)
PRE = 30              # free-fall frames that render adds before the 3D dump

def tops(path):
    out = []
    with open(path, "rb") as f:
        hd = struct.unpack("8f", f.read(32)); f.read(56)
        while True:
            b = f.read(4)
            if len(b) < 4: break
            n = struct.unpack("i", b)[0]; f.read(20)
            z = np.frombuffer(f.read(6 * n), dtype=np.int16).reshape(n, 3)[:, 2] / 64.0
            f.read(n)
            out.append(max(float(z.max()) - hd[7], 0.0))
    return out

a, m = tops("video/dumps/astra_c18.bin"), tops("video/dumps/mine_c18.bin")
frames = []
for f in range(450):
    if f < 15: tau, sa, im = None, 0, 0
    elif f < 45: k = f - 15; tau, sa, im = None, round(k * IMPACT / 30), k
    else:
        tau = (f - 45) * 2.0
        sa, im = round(IMPACT + tau / 1.5), PRE + min(len(m) - 1, round((tau + 2.1) / 2))
    frames.append(dict(tau=tau, a=sa, m=im, aTop=round(max(a[:sa + 1]), 0), mTop=round(max(m[:max(im - PRE, 0) + 1]) if im >= PRE else 0, 0)))
stopFrame = next(i for i, r in enumerate(frames) if r["a"] >= STOP)
out = dict(frames=frames, stopFrame=stopFrame, aStopTop=round(max(a[:STOP + 1])), aMax=round(max(a)), mMax=round(max(m)))
open("video/views.js", "w").write("window.VW = " + json.dumps(out) + ";\n")
print("2D at its own stop:", out["aStopTop"], "mm | 2D with more time:", out["aMax"], "mm | 3D:", out["mMax"], "mm | stop at film frame", stopFrame,
      "| last clip frames used:", frames[-1]["a"], frames[-1]["m"])
