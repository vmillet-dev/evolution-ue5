import sys; W = "C:/dev/evolution/.claude/worktrees/lot-v2/"; sys.path[:0] = [W + "Tools/Art/Blender/passage", W + "Tools/Art/Blender/univers"]
import numpy as np, evo_guide as G, evo_pieces as P
g = G.Guide(W + "Tools/Art/Blender/animaux/gabarit.blend")
c = next(c for c in g.of("Head")); v = c.v
print("ANNEAU", c.name, len(v), "x", v[:, 0].min().round(4), v[:, 0].max().round(4), "NAPE", P.NAPE)
o = np.argsort(np.arctan2(v[:, 2], v[:, 1])); print(np.round(v[o], 4)[:, 1:].tolist())
m = v * [1, -1, 1]; print("symetrie", np.linalg.norm(m[:, None] - v[None], axis=2).min(1).max())
S = P.dummy("grazer"); print("s", S["s"], "crane", S["skull"], "axes", S["axes"].tolist(), "neck_k", S["neck_k"], "TIP", P.TIP)
