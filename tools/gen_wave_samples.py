#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""In place of the factory samples: one looped sound made from our own wavetables (tools/gen_wt.py), so SAMPLE
and GRAIN have material until the user loads samples in USR1..USR4. No recordings."""
import math, runpy, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_samples as gs
TR, N, F = 22050, 22050, 262.0                    # 1 s; whole cycles, so the loop closes
def main(out):
    argv = sys.argv; sys.argv = ["gen_wt.py", str(Path(out).with_name("felucca_wt.h"))]
    T = dict(runpy.run_path(str(Path(__file__).with_name("gen_wt.py")))["T"]); sys.argv = argv
    K, nh = 33, int(10000 / F)                    # the spectrum at 33 points, there and back
    seq = []
    for k in range(K):
        p = 0.5 - 0.5 * math.cos(2 * math.pi * k / (K - 1))
        s = [T["SIERRA"](h, 0.15 + 0.7 * p)[0] * 0.7 + T["VOZ"](h, p)[0] * 0.3 for h in range(1, nh + 1)]
        e = math.sqrt(sum(a * a for a in s)); seq.append([a / e for a in s])
    x = []
    for n in range(N):
        u = n / N * (K - 1); k = int(u); f = u - k; w = 2 * math.pi * F * n / TR
        x.append(sum((a + (b - a) * f) * math.sin(w * h + h * h * .7) for h, (a, b) in enumerate(zip(seq[k], seq[k + 1]), 1)))
    pk = max(abs(v) for v in x); s = [int(v * 30000 / pk) for v in x]
    b = gs.Builder(); off, _ = b.add(s + s[:2], 0)
    import sampleio as sio
    enc, st = sio.ima_encode(s, 1)                # loop from sample 1: the decoder has settled by the state stored
    root = 69 + 12 * math.log2(F / 440)
    b.add_set("WAVE", "sus", [dict(off=off, n=N, ls=1, le=N, looped=True, sr=TR, root16=round(root * 16), pred=st[0], idx=st[1])])
    gs.SET_PRESETS["WAVE"] = ("WAVE KEYS", [0, 0, 0, 0, 100, 0, 0, 0], (2, 100, 100, 50), 0, (0, 16, 14, 24), ())
    Path(out).write_text(b.header()); print(b.summary())
main(sys.argv[1])
