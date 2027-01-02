"""La peau entière de la tête, depuis demi.npz : les lèvres fendues et l'intérieur de la bouche, le miroir, la bande jusqu'à l'anneau de la nuque, les os et les matières.
Rend un dictionnaire : v, t, n, w (os de `names`), matter (par triangle), q (repère de la tête)."""

import math

import numpy as np

import forme as F
import evo_guide as G
import evo_kit as K
import evo_look as LK
import evo_piece as E
import evo_pieces as P
import evo_skin as X
from evo_kit import unit
from evo_look import smooth

HERE = "C:/dev/evolution/.claude/worktrees/lot-v2/"
PLANE, LIP, WET, RIM, CUT, EDGE = 1, 2, 4, 8, 16, 32
COLUMNS = 4  # de la lèvre au milieu de la bouche


def path_of(line, kind):
    """Les sommets d'une ligne ouverte, dans l'ordre."""
    near = {}
    for a, b, on in line:
        if on == kind:
            near.setdefault(int(a), []).append(int(b)), near.setdefault(int(b), []).append(int(a))
    ends = [a for a, x in near.items() if len(x) == 1]
    out = [ends[0]]
    while True:
        more = [b for b in near[out[-1]] if b not in out[-2:]]
        if not more or len(out) > len(near):
            return out
        out.append(more[0])


def mouth(S, v, t, line):
    """Fend les lèvres et pose l'intérieur de la bouche : deux feuilles qui se touchent presque, palais et langue, fermées au fond."""
    q = LK.to_head(S, v)
    way = path_of(line, LIP)
    if q[way[0], 0] > q[way[-1], 0]:
        way = way[::-1]  # de la commissure au bout
    at = {a: i for i, a in enumerate(way)}
    v, t, low = list(v), t.copy(), {}
    for a in way[1:]:
        low[a] = len(v)
        v.append(v[a].copy())
    c = q[t].mean(1)
    side = c[:, 2] - F.lip_z(c[:, 0])
    for i in np.flatnonzero(np.isin(t, way[1:]).any(1)):
        if side[i] < 0:
            t[i] = [low.get(int(k), int(k)) for k in t[i]]
    p = q[way]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    run /= run[-1]
    throat = np.array([0.47, 0, F.LIPS[0, 1] + 0.01])
    middle = throat + (p[-1] - throat) * run[:, None] ** 1.1
    middle[:, 1] = 0
    sheets, inside, roof, floor = [], [], set(), set()
    for up in (1, -1):
        rows = []
        for i, a in enumerate(way):
            first = a if up > 0 or i == 0 else low[a]
            row = [first]
            if i < len(way) - 1:
                for j in range(1, COLUMNS + 1):
                    f = (j / COLUMNS) ** 1.25
                    x = p[i] + (middle[i] - p[i]) * f
                    if i == 0:
                        if up > 0:
                            row.append(len(v)), v.append(x)
                        else:
                            row.append(sheets[0][0][j])
                        continue
                    # Le palais monte en voûte ; la langue remplit presque toute la place.
                    deep = math.sin(min(f, 1) * math.pi / 2)
                    x = x + np.array([0, 0, (0.008 + 0.034 * deep) if up > 0 else (-0.007 + 0.022 * deep * smooth(0.15, 0.6, f))]) * min(1, 3 * run[i])
                    x[1] = 0 if j == COLUMNS else x[1]
                    (roof if up > 0 else floor).add(len(v))
                    row.append(len(v)), v.append(x)
            rows.append(row)
        sheets.append(rows)
        tris = []
        for i in range(len(way) - 1):
            a, b = rows[i], rows[i + 1]
            if len(b) == 1:
                tris += [(a[j], a[j + 1], b[0]) for j in range(COLUMNS)]
            else:
                for j in range(COLUMNS):
                    tris += [(a[j], a[j + 1], b[j + 1]), (a[j], b[j + 1], b[j])]
        # Vers le creux de la bouche : le palais regarde en bas, la langue en haut.
        x = np.array([v[k] if k >= len(q) and k not in low.values() else q[[a for a in way if a == k or low.get(a) == k][0]] for k in tris[len(tris) // 2]])
        if np.cross(x[1] - x[0], x[2] - x[0])[2] * up > 0:
            tris = [(a, c, b) for a, b, c in tris]
        inside += tris
    out = np.array(v)
    new = np.arange(len(out)) >= len(q) + len(low)
    out[new] = LK.from_head(S, out[new])
    return out, np.concatenate([t, inside]), np.repeat([False, True], [len(t), len(inside)]), set(way[1:]) | roof, set(low.values()) | floor, new


def mirror(v, t, marks):
    """L'autre moitié ; les sommets du plan du milieu sont communs."""
    on = np.abs(v[:, 1]) < 1e-9
    other = np.where(on, np.arange(len(v)), 0)
    other[~on] = len(v) + np.arange((~on).sum())
    return np.concatenate([v, v[~on] * [1, -1, 1]]), np.concatenate([t, other[t][:, ::-1]]), [np.concatenate([x, x[~on]]) if len(x) == len(v) else np.concatenate([x, x]) for x in marks]


def sew(v, t, ring):
    """Une bande de triangles entre le bord ouvert de la tête et l'anneau de la nuque."""
    e, n = E.edges(t)
    near = {}
    for a, b in e[n == 1].tolist():
        near.setdefault(a, []).append(b), near.setdefault(b, []).append(a)
    loop = [min(near)]
    while len(loop) < 2 or loop[-1] != loop[0]:
        loop.append(next((b for b in near[loop[-1]] if b not in loop[-2:-1]), loop[0]))
    loop = np.array(loop[:-1])
    assert len(loop) == len(near), "le bord n'est pas d'un seul tenant"
    turn = lambda p: np.arctan2(p[:, 2], p[:, 1])
    a = np.unwrap(turn(v[loop]))
    if a[-1] < a[0]:
        loop = loop[::-1]
        a = np.unwrap(turn(v[loop]))
    order = np.argsort(turn(ring))
    b = turn(ring)[order]
    first = int(np.argmin(np.abs(np.angle(np.exp(1j * (b - a[0]))))))
    order, b = np.roll(order, -first), np.unwrap(np.roll(b, -first))
    b += 2 * np.pi * np.round((a[0] - b[0]) / (2 * np.pi))
    a, b, row = np.append(a, a[0] + 2 * np.pi), np.append(b, b[0] + 2 * np.pi), order + len(v)
    i, j, out = 0, 0, []
    while i < len(loop) or j < len(row):
        if j == len(row) or (i < len(loop) and a[i + 1] <= b[j + 1]):
            out.append((loop[i], loop[(i + 1) % len(loop)], row[j % len(row)]))
            i += 1
        else:
            out.append((loop[i % len(loop)], row[(j + 1) % len(row)], row[j]))
            j += 1
    v = np.concatenate([v, ring])
    out = np.array(out)
    x = v[out]
    n = np.cross(x[:, 1] - x[:, 0], x[:, 2] - x[:, 0])
    if (n * (x.mean(1) * [0, 1, 1])).sum() < 0:
        out = out[:, ::-1]
    return v, np.concatenate([t, out])


def bones_of(S, v, t, upper, lower, pocket, collar, row):
    """Les os de chaque sommet : ceux de l'essai, sauf aux lèvres et aux paupières."""
    B = X.bones(S)
    names = B["names"]
    W = P.weights(S, B, v, t, "head")
    at, q = {n: i for i, n in enumerate(names)}, LK.to_head(S, v)
    # Devant la commissure, la fente sépare : la lèvre du haut au museau, celle du bas à la mâchoire. Derrière, la joue passe de l'une à l'autre.
    (hx, _, hz), tip = LK.to_head(S, np.array(LK.jaw(S)))
    line = np.array([(hx, hz), *F.LIPS])
    gap = q[:, 2] - np.interp(q[:, 0], line[:, 0], line[:, 1])
    wide = np.interp(q[:, 0], [hx, F.LIPS[0, 0] - 0.02, F.LIPS[0, 0] + 0.05], [0.16, 0.07, 0.006])
    jaw = smooth(wide, -wide, gap) * smooth(hx - 0.06, hx + 0.34, q[:, 0])
    jaw[upper], jaw[lower] = 0, 1
    muzzle = smooth(0.45, 0.8, q[:, 0])
    # Les paupières : tout au bord, plus rien au pli.
    lids = {}
    for side in (1, -1):
        c, r, aside, up, look = F.eye_frame(side)
        w = (q - c) / r
        far, a, b = np.linalg.norm(w, axis=1), w @ aside, w @ up
        u = (a - 0.5 * (F.INNER[0] + F.OUTER[0])) / (0.5 * (F.OUTER[0] - F.INNER[0]))
        corner = F.INNER[1] + (F.OUTER[1] - F.INNER[1]) * np.clip(0.5 + 0.5 * u, 0, 1)
        hold = smooth(1.62, 1.16, far) * smooth(1.25, 0.75, np.abs(u)) * (w @ look > -0.6)
        over = smooth(-0.12, 0.12, b - corner)
        lids[f"lid_{side}_0"], lids[f"lid_{side}_1"] = hold * over, hold * (1 - over) * 0.85
    head = W[:, [at[n] for n in ("skull", "muzzle", "jaw", *lids)]].sum(1)
    rest = 1 - np.clip(sum(lids.values()), 0, 1)
    for n, x in dict(skull=rest * (1 - jaw) * (1 - muzzle), muzzle=rest * (1 - jaw) * muzzle, jaw=rest * jaw, **lids).items():
        W[:, at[n]] = head * x
    # Le raccord : les nombres du gabarit, tels quels.
    W[row] = 0
    for j, bone in enumerate(collar.bones):
        W[row, at[bone]] = collar.w[:, j]
    W[W < 2e-3] = 0
    top = np.sort(W, axis=1)[:, -E.INFLUENCES][:, None]
    W = np.where(W >= top, W, 0)
    W[row] = 0
    for j, bone in enumerate(collar.bones):
        W[row, at[bone]] = collar.w[:, j]
    return names, W / W.sum(1, keepdims=True), B


def skin(S, data=HERE + "Saved/A2/tete/demi.npz"):
    d = np.load(data)
    v, t, line = d["v"], d["t"], d["line"]
    v, t, pocket, up, low, new = mouth(S, v, t, line)
    marks = [np.isin(np.arange(len(v)), list(x)) for x in (up, low)] + [new, pocket]
    v, t, (upper, lower, new, pocket) = mirror(v, t, marks)
    guide = G.Guide(HERE + "Tools/Art/Blender/animaux/gabarit.blend")
    collar = next(iter(guide.of("Head")))
    size = len(v)
    strip = len(t)
    v, t = sew(v, t, collar.v)
    row = np.arange(size, len(v))
    pad = lambda x, n: np.concatenate([x, np.zeros(n - len(x), bool)])
    upper, lower, new, pocket = pad(upper, len(v)), pad(lower, len(v)), pad(new, len(v)), pad(pocket, len(t))
    e, n = E.edges(t)
    assert (n <= 2).all() and set(e[n == 1].ravel().tolist()) == set(row.tolist()), "la peau est ouverte ailleurs qu'au raccord"
    names, w, B = bones_of(S, v, t, upper, lower, new, collar, row)
    n = normals(S, v, t, upper | lower | new)
    n[row] = collar.n
    q = LK.to_head(S, v)
    c = q[t].mean(1)
    matter = np.full(len(t), E.SKIN)
    m = c * [1, 1, 1]
    m[:, 1] = np.abs(m[:, 1])
    matter[(F.nose(c) < 0.009) & (c[:, 0] > 1.0)] = E.WET
    matter[(np.linalg.norm(m - F.EYE["at"], axis=1) < 1.6 * F.EYE["r"]) & (F.opening(m) > 0)] = E.WET
    matter[pocket] = E.WET
    return dict(v=v, t=t, n=n, w=w, names=names, bones=B, matter=matter, q=q, pocket=pocket, row=row, upper=upper, lower=lower)


def normals(S, v, t, own):
    """La direction de la surface : celle de la forme elle-même, pas celle des triangles. own : sommets de la bouche, pour qui seuls les triangles comptent."""
    import maille as M

    body = lambda p: K.smin(P.tube(p), LK.head_distance(S, p), S["neck_k"])
    flat = K.vertex_normals(v, t)
    g = M.gradient(body, v, 2e-3)
    g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-9)
    same = (g * flat).sum(1)
    m = LK.to_head(S, v)
    m[:, 1] = np.abs(m[:, 1])
    use = ~own & (same > 0.3) & (np.linalg.norm(m - F.EYE["at"], axis=1) < 1.3 * F.EYE["r"])  # seulement au bord des paupières, où les triangles cachés derrière l'œil fausseraient la lumière
    return np.where(use[:, None], g, flat)


def moved(made, B, turns):
    """La peau quand des os tournent autour de leur place. turns : os -> (axe, degrés)."""
    v, w = made["v"], made["w"]
    out = np.zeros_like(v)
    for i, n in enumerate(made["names"]):
        on = w[:, i] > 0
        if not on.any():
            continue
        p = v[on]
        if n in turns:
            axis, deg = turns[n]
            k, c, a = unit(np.asarray(axis, float)), B["place"][i], math.radians(deg)
            x = p - c
            p = c + x * math.cos(a) + np.cross(k, x) * math.sin(a) + k * (x @ k)[:, None] * (1 - math.cos(a))
        out[on] += w[on, i : i + 1] * p
    return out
