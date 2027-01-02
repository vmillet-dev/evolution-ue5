"""construit.py -- [pas] : le maillage de la tete finie, garde dans Saved/A2/tete/maille.npz (sommets, triangles, lignes), puis un apercu en fil."""
import sys
sys.path.insert(0, "C:/dev/evolution/.claude/worktrees/lot-v2/Saved/A2/tete")
import time
import numpy as np, bpy
import forme as F, maille as M
import evo_kit as K, evo_look as LK, evo_pieces as P
from evo_kit import smin, unit
from evo_look import smooth

HERE = "C:/dev/evolution/.claude/worktrees/lot-v2/Saved/A2/tete/"
S = P.dummy(F.NAME); s = S["s"]
body = lambda p: smin(P.tube(p), LK.head_distance(S, p), S["neck_k"])
X0 = P.NAPE + 0.13  # jusque-la, une bande cousue a l'anneau
PLANE, LIP, WET, RIM, CUT, EDGE = 1, 2, 4, 8, 16, 32
to = lambda p: LK.to_head(S, p)
lip = lambda p: (lambda q: (q[:, 2] - F.lip_z(q[:, 0])) * s)(to(p))
wet = lambda p: (F.nose(to(p)) - 0.009) * s
rim = lambda p: F.opening(to(p)) * F.EYE["r"] * s
edge = lambda p: F.globe(to(p)) * F.EYE["r"] * s
ahead = lambda p: (to(p) - F.EYE["at"]) @ F.eye_frame()[4] > -0.2 * F.EYE["r"]
t0 = time.time()
# La surface de depart, fine au visage, coupee au plan du milieu et pres de la nuque.
c = S["skull"]
low, high = np.array([X0 - 0.05, -0.03, c[2] - 0.72]), np.array([c[0] + 1.46 * s, 0.56, c[2] + 0.56])
step = float(sys.argv[sys.argv.index("--") + 1]) if len(sys.argv) > sys.argv.index("--") + 1 else 0.0125
v, t = LK.solid(body, low - 2 * step, high, step)
print("DEPART", len(t), round(time.time() - t0, 1), "s")
part = None
import evo_piece as E
part = E.loose(len(v), t); t = t[part[t[:, 0]] == np.bincount(part).argmax()]
used, t = np.unique(t, return_inverse=True); v, t = v[used], t.reshape(-1, 3)
m = M.Mesh(v, t)
M.cut(m, lambda p: p[:, 1], PLANE)
M.cut(m, lambda p: p[:, 0] - X0, CUT)
inside = lambda x: sum(m.v[k][1] for k in x) > 0 and sum(m.v[k][0] for k in x) / 3 > X0
for i in [i for i, x in m.t.items() if not inside(x)]: m.drop(i)
for a in range(len(m.v)):
    if m.bits[a] & PLANE: m.v[a][1] = 0.0
# Les deux plans ne sont des lignes que la ou ils bordent.
from collections import Counter
n = Counter((min(a, b), max(a, b)) for x in m.t.values() for a, b in ((x[0], x[1]), (x[1], x[2]), (x[2], x[0])))
m.line = {e: (PLANE if m.bits[e[0]] & PLANE and m.bits[e[1]] & PLANE else CUT) for e, k in n.items() if k == 1}
corner = F.LIPS[0, 0]
M.cut(m, lip, LIP, lambda p: to(p)[:, 0] > corner)
M.cut(m, wet, WET, lambda p: to(p)[:, 0] > 1.0)
M.cut(m, rim, RIM, lambda p: np.linalg.norm(to(p) - F.EYE["at"], axis=1) < 1.6 * F.EYE["r"])
M.cut(m, edge, EDGE, lambda p: (np.linalg.norm(to(p) - F.EYE["at"], axis=1) < 1.1 * F.EYE["r"]) & ahead(p))
# Un sommet de deux lignes ne bouge plus ; le bout des levres non plus.
ends = Counter(k for e, on in m.line.items() if on == LIP for k in e)
for a in range(len(m.v)):
    kinds = {on for e, on in m.line.items() if a in e} if m.bits[a] else set()
    b = m.bits[a] & (PLANE | LIP | WET | RIM | CUT | EDGE)
    if bin(b).count("1") > 1 or ends.get(a) == 1: m.bits[a] |= M.FIXED
print("LIGNES", Counter(m.line.values()), len(m.t), "triangles")

eye = np.array(F.EYE["at"])
def size(p):
    q = to(p); far = np.linalg.norm(q - eye, axis=1) / F.EYE["r"]
    L = np.interp(q[:, 0], [-1.2, -0.35, 0.15, 0.5, 1.25], [0.13, 0.105, 0.085, 0.055, 0.04])
    L = np.minimum(L, np.interp(far, [1.25, 1.9, 3.2], [0.0165, 0.032, 0.085]))
    L = np.minimum(L, np.interp(np.linalg.norm(q - F.NOSE, axis=1), [0.11, 0.2, 0.4], [0.0165, 0.028, 0.06]))
    l = np.hypot((q[:, 2] - F.lip_z(q[:, 0])), np.maximum(corner - q[:, 0], 0))
    L = np.minimum(L, np.interp(l, [0.03, 0.22], [0.026, 0.07]))
    deep = (far < 1.02) & (F.opening(q) > 0.1)  # le fond de l'orbite, cache par l'oeil
    return np.where(deep, 0.05, L) * s
M.remesh(m, size, body, {PLANE: lambda p: p[:, 1], LIP: lip, WET: wet, RIM: rim, EDGE: edge, CUT: lambda p: p[:, 0] - X0}, passes=8)
# Une arete qui relie deux points des levres sans etre la levre couterait une echarde a la bouche ouverte : un sommet au milieu.
for a, b in sorted(m.edges()):
    if m.bits[a] & LIP and m.bits[b] & LIP and (a, b) not in m.line:
        k = m.split(a, b); m.v[k] = M.project(m.v[k][None], body, {}, np.zeros(1, int), np.zeros(1, bool))[0]
v, t, bits, line = m.arrays()
print("DEMI", M.report(v, t), round(time.time() - t0, 1), "s")
e = np.array([[a, b, on] for (a, b), on in line.items()])
np.savez(HERE + "demi.npz", v=v, t=t, bits=bits, line=e)
