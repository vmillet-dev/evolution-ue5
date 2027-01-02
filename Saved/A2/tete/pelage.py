"""Le pelage de la tête finie : où poussent les mèches, leur sens, leur longueur. Semis régulier (aucune à moins de son écart d'une autre), puis la forme de `evo_look.locks`."""
import math

import numpy as np

import evo_kit as K
import evo_look as LK
import evo_pieces as P
import forme as F
from evo_kit import unit
from evo_look import smooth


def spread(v, t, n, gap, seed=3, tries=60000):
    """Points sur la peau, chacun à plus de gap(point) des autres : place, direction de la surface, triangle, écart."""
    rng = np.random.default_rng(seed)
    a = np.linalg.norm(np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]), axis=1)
    tri = rng.choice(len(t), tries, p=a / a.sum())
    r1, r2 = np.sqrt(rng.random(tries)), rng.random(tries)
    w = np.stack([1 - r1, r1 * (1 - r2), r1 * r2], 1)
    p, m = np.einsum("nk,nki->ni", w, v[t[tri]]), unit(np.einsum("nk,nki->ni", w, n[t[tri]]))
    g = gap(p, m)
    keep, cell, grid = [], max(g.max(), 1e-3), {}
    # Les plus serrées d'abord : les grandes laissent la place aux petites.
    for i in np.argsort(g + rng.random(tries) * 0.15 * np.maximum(g, 1e-3)):
        if g[i] <= 1e-4:
            continue
        key = tuple((p[i] // cell).astype(int))
        ok = True
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for j in grid.get((key[0] + dx, key[1] + dy, key[2] + dz), ()):
                        d = p[i] - p[j]
                        if d @ d < (0.5 * (g[i] + g[j])) ** 2:
                            ok = False
                            break
                    if not ok:
                        break
                if not ok:
                    break
            if not ok:
                break
        if ok:
            keep.append(i)
            grid.setdefault(key, []).append(i)
    keep = np.array(keep)
    return p[keep], m[keep], tri[keep], w[keep], g[keep]


def bald(q):
    """Où la peau reste nue, 0..1 : le museau, le tour de l'œil, les lèvres."""
    m = q * [1, 1, 1]
    m[:, 1] = np.abs(m[:, 1])
    eye = np.linalg.norm(m - F.EYE["at"], axis=1) / F.EYE["r"]
    edge = np.interp(q[:, 2], [-0.45, -0.3, 0.0, 0.2], [0.58, 0.5, 0.52, 0.66])  # la limite du museau : plus haut sur le front, elle recule à la joue
    return np.maximum(smooth(edge - 0.07, edge + 0.07, q[:, 0]), smooth(2.15, 1.7, eye))


def rules(S):
    s, r = S["s"], S["radius"]

    def gap(p, n):
        B = LK.where(S, p, n)
        q, head = B["q"], smooth(0.02, 0.5, B["head"])
        bare = bald(q)
        face = np.interp(q[:, 0], [-0.55, -0.2, 0.15, 0.5], [0.08, 0.062, 0.049, 0.04]) * s
        face = face * (1 - 0.3 * smooth(0.05, 0.5, bare))  # plus menues au bord de la peau nue
        neck = r * np.interp(B["round"], [-1, -0.2, 0.7, 1], [0.235, 0.215, 0.195, 0.175])
        a = neck + (face - neck) * head
        return np.where(bare > 0.5, 0.0, a)

    return gap


def grow(S, made, seed=3):
    """Les mèches : sommets, triangles, en travers, le long, à qui, place et os de chaque racine."""
    v, t, n = made["v"], made["t"], made["n"]
    skin = (made["matter"] == 0) & ~made["pocket"]
    p, m, tri, w, a = spread(v, t[skin], n, rules(S), seed)
    tri = np.flatnonzero(skin)[tri]
    B = LK.where(S, p, m)
    q, head = B["q"], smooth(0.02, 0.5, B["head"])
    neck, rng = 1 - head, np.random.default_rng(seed + 9)
    under = smooth(0.2, -0.7, B["round"])
    # Le sens : du museau vers la nuque, et l'on contourne l'œil ; sur la joue, un peu vers le bas.
    way = B["flow"].copy()
    eye = np.array(F.EYE["at"])
    k = np.sign(q[:, 1])
    d = (q - eye * np.stack([1 + 0 * k, k, 1 + 0 * k], 1)) @ S["axes"]
    far = np.linalg.norm(d, axis=1, keepdims=True) / F.EYE["r"]
    way = way + unit(d) * 0.9 * smooth(3.4, 1.7, far) * head[:, None]
    way = unit(way - m * (way * m).sum(1, keepdims=True))
    cheek = head * smooth(0.02, -0.3, q[:, 2]) * smooth(0.45, 0.1, q[:, 0]) * smooth(-0.7, -0.25, q[:, 0])
    long = a * (1.95 * head + (3.3 + 1.1 * under) * neck) * (1 + 0.55 * cheek) * np.exp(rng.normal(0, 0.1, len(a)))
    wide = a * (1.62 * head + 1.75 * neck)
    lift = 0.2 * head + 0.42 * neck + 0.1 * cheek
    blunt = 0.55 * head * (1 - 0.6 * cheek)
    parts = []
    # `locks` prend une seule forme de pointe à la fois : trois paquets.
    for lo, hi in ((-1, 0.12), (0.12, 0.36), (0.36, 2)):
        on = np.flatnonzero((blunt > lo) & (blunt <= hi))
        if not len(on):
            continue
        lv, lt, ln, u, l, who = LK.locks(p[on] - m[on] * 0.1 * a[on, None], way[on] + m[on] * lift[on, None], m[on], long[on], wide[on], curl=(0.2 * head + 0.26 * neck)[on], sway=0.22 if hi < 0.2 else 0.1,
                                         seed=seed + int(100 * hi), blunt=float(blunt[on].mean()), detail=0, ridge=0.3)
        parts.append((lv, lt, ln, u, l, on[who]))
    size = np.cumsum([0] + [len(x[0]) for x in parts])
    lv, ln, u, l, who = (np.concatenate([x[i] for x in parts]) for i in (0, 2, 3, 4, 5))
    lt = np.concatenate([x[1] + s_ for x, s_ in zip(parts, size)])
    # Aucune devant l'œil.
    Q = LK.to_head(S, lv)
    Q[:, 1] = np.abs(Q[:, 1])
    c, r_, aside, up, look = F.eye_frame()
    e = (Q - c) / r_
    bad = np.unique(who[(np.linalg.norm(e, axis=1) < 1.5) & (e @ look > -0.1)])
    ok = ~np.isin(who, bad)
    back = np.cumsum(ok) - 1
    lt = back[lt[ok[lt].all(1)]]
    print("PELAGE", len(p), "meches,", len(bad), "devant l'oeil retirees,", len(lt), "triangles")
    return dict(v=lv[ok], t=lt, n=ln[ok], across=u[ok], along=l[ok], who=who[ok], root=p, normal=m, tri=tri, bary=w, B=B, kept=np.setdiff1d(np.arange(len(p)), bad))
