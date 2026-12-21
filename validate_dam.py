"""Dam-break check against Martin & Moyce (1952), Phil. Trans. R. Soc. A 244, 312.
A water column of base a = 72 mm and height n^2 * a collapses on a dry floor. The script compares the time
at which the front reaches Z = x/a with the measured time. Times are aligned at Z = 1.44, because the
experiment has an uncertain release moment.

  python3 validate_dam.py          compare the stored runs in data/dam/
  python3 validate_dam.py run      run the solver again first (about 10 minutes)
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
S = HERE + "/data/dam"
if len(sys.argv) > 1 and sys.argv[1] == "run":
    for n2 in (1, 2):
        for h in (6, 3):
            out = subprocess.run([HERE + "/solve3d", "dam", "72", str(n2), str(h)], capture_output=True, text=True).stdout
            open(f"{S}/dam_n{n2}_h{h}.txt", "w").write(out)
# measured (Z, T) pairs, T = n * t * sqrt(g / a)
exp={2:[(1.11,0.41),(1.22,0.84),(1.44,1.19),(1.67,1.43),(1.89,1.63),(2.11,1.83),(2.33,1.98),(2.56,2.20),(2.78,2.32),(3.00,2.51),(3.22,2.65),(3.44,2.83),(3.67,2.97),(3.89,3.11),(4.11,3.33),(5.00,4.02)],
     1:[(1.11,0.43),(1.22,0.62),(1.44,0.80),(1.67,0.97),(1.89,1.14),(2.11,1.29),(2.33,1.45),(2.56,1.62),(2.78,1.76),(3.00,1.93),(3.22,2.07),(3.44,2.24),(3.67,2.40),(3.89,2.54),(4.11,2.71),(4.33,2.87),(4.56,3.04),(4.78,3.21),(5.0,3.32)]}
for n2 in (1,2):
  for h in (6,3):
    rows=[tuple(map(float,l.split())) for l in open(f"{S}/dam_n{n2}_h{h}.txt")]
    def T_at(Z):
      for (t0,x0,T0,Z0),(t1,x1,T1,Z1) in zip(rows,rows[1:]):
        if Z0<=Z<=Z1: return T0+(T1-T0)*(Z-Z0)/(Z1-Z0) if Z1>Z0 else T0
      return None
    ref=T_at(1.44); shift=dict(exp[n2])[1.44]-ref
    errs=[]; out=[]
    for Z,Te in exp[n2]:
      Ts=T_at(Z)
      if Ts is None: continue
      Ts+=shift; out.append(f"{Z:.2f}:{Te:.2f}/{Ts:.2f}")
      if Z>1.44: errs.append((Ts-Te)/Te*100)
    print(f"n2={n2} h={h}mm shift={shift:+.2f}  mean err {sum(errs)/len(errs):+.1f}%  max |err| {max(abs(e) for e in errs):.1f}%")
    