"""Writes video/data.js for film.html. Every number comes from data/summary.json or from a clip's stats.txt.
The captions live in captions.json, so the words and the numbers stay apart.
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
S = json.load(open(f"{HERE}/../data/summary.json"))
C = json.load(open(f"{HERE}/captions.json"))


def clip(name, water):
    rows = [l.split() for l in open(f"{HERE}/clips/{name}/stats.txt")]
    return {"dir": f"clips/{name}", "frames": len(rows), "water": water, "h8": [float(r[1]) for r in rows]}


shallow = C["shallow_mm"]
bowl = S[C["bowl_set"]]
D = {
    "credit": C["credit"], "markers": C["markers"], "damErr": C["dam_err"],
    "clips": {"coarse": clip("coarse", 100), "mid": clip("mid", 100), "fine": clip("fine", 100), "hero": clip("hero", 100),
              "c18": clip("c18", 100), "shallow": clip(f"d{shallow}", shallow)},
    "gridCaption": C["grid_caption"],
    "bowlSub": C["bowl_sub"], "bowlBarTitle": C["bowl_bar_title"], "bowlNote": C["bowl_note"], "bowlCaption": C["bowl_caption"],
    "bowl": {"wide": bowl[C["bowl_metric"] + "_wide"], "c18": bowl[C["bowl_metric"] + "_c18"], "n": bowl["pairs"]},
    "shallow": shallow, "shallowSub": C["shallow_sub"],
    "depthTitle": C["depth_title"], "depthSub": C["depth_sub"], "depthBarTitle": C["depth_bar_title"], "depthNote": C["depth_note"], "depthCaption": C["depth_caption"],
    "depth": [{"mm": int(float(d)), "reach": v["median_reach"], "kiss": v["kisses"] > 0, "kisses": v["kisses"], "n": v["n"]}
              for d, v in sorted({**S["depth"][C["depth_grid"]], "100": S["grid"][C["depth_grid"]]}.items(), key=lambda kv: -float(kv[0]))],
    "endBig": C["end_big"], "endSub": C["end_sub"],
}
open(f"{HERE}/data.js", "w").write("window.DATA = " + json.dumps(D) + ";\n")
print("data.js written:", {k: (v if not isinstance(v, (dict, list)) else "...") for k, v in D.items()})
