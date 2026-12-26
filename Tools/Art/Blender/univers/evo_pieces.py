"""Evolution, 3D universe proposals: as many pieces as one likes, and still one skin.

The pieces are free, the joints are standard. A piece is modelled once, on the same straight dummy as all the others, and ends with the collar
of its joint: same vertices, normals and weights in every piece that ends there, like the stud of a building brick. It fits every other one
without knowing it: n pieces are n models, never n x n. A limb goes to any place of any trunk, on both sides; a place without a limb gets a cap.
There are as many places as the genome has pairs (EvoCapAppendagePairs), and each pair is its own: leg, arm, wing or fin, anywhere along the
trunk, from a bud to a full limb, with its digits, claws, thumb, membrane and webbing. The overhaul takes no form away from evolution.
Moved by the same bones, both sides of a collar land on the same points: nothing opens, and nothing has to be welded.

Here the pieces come from formulas; in the game they are modelled in Blender around collars that are given and locked. Their bones are those of
evo_skin.py. Section 4 of Docs/Art/UNIVERS.md; scene_pieces.py checks and draws.
"""

import itertools

import numpy as np

import evo_animals as A
import evo_heads as H
import evo_kit as K
import evo_skin as X
from evo_kit import smin, smooth, unit

# ------------------------------------------------------------------ the library: one word more is one piece more, and nothing else changes
HEADS = ("fawn", "kid", "lamb", "gecko", "newt", "chick")  # the faces the owner approved (evo_heads.py)
TRUNKS = ("plain", "ridge", "hump", "folds", "knobs")
TAILS = ("plain", "whip", "stout", "paddle", "club")
LIMBS = ("plain", "slender", "stout", "spur")
ENDS = dict(  # by number of separate digits; claw, thumb and webbing are set by bones on any of them
    hoof=dict(hoof=1),
    paw=dict(digits=4, length=0.62, thick=0.38, spread=0.36),  # none: a paw, its digits fused
    one=dict(digits=1, length=1.0, thick=0.42, spread=0.4),
    two=dict(digits=2, length=0.9, thick=0.38, spread=0.44),
    three=dict(digits=3, length=1.1, thick=0.32, spread=0.42),
    four=dict(digits=4, length=1.3, thick=0.28, spread=0.38),
    five=dict(digits=5, length=1.9, thick=0.24, spread=0.34),
    fin=dict(digits=5, length=2.3, thick=0.2, spread=0.32),
)
HORNS = tuple(X.HORNS)
FAMILIES = dict(trunk=TRUNKS, cap=("plain",), tail=TAILS, head=tuple(HEADS), limb=LIMBS, end=tuple(ENDS))

# ------------------------------------------------------------------ the dummy: straight and even, with a big head and big hands. Bones give the real sizes
STEP = 0.036  # the grid shared by all the pieces: the same field gives the same vertices
R, DEPTH = 0.5, 1.08  # its section
PLACES, PITCH = 8, 2  # places for a limb on each side, from the rear: the pairs a genome may hold; bones of the trunk from one to the next
GAP = 16 * STEP  # between two bones of the trunk: a whole number of steps, so that all the places are alike
X.TRUNK, X.SPINE = PITCH * PLACES + 1, X.TAIL + PITCH * PLACES + 1 + X.NECK  # a trunk for that many places
X.FIN_RAYS = dict(X.FIN_RAYS, back=tuple(X.TAIL + f * (X.TRUNK - 1) for f in (0.04, 0.33, 0.67, 1.06)))
centre = lambda k: PITCH * (k + 0.5)  # bone of the trunk in the middle of a place
TRUNK, TAIL, NECK = (X.TRUNK - 1) * GAP, 3.0, 1.2
HEAD = np.array([0.57, 0.47, 0.48]) * 1.5
TIP = TRUNK + NECK + 0.48 * HEAD[0]
WIDE, TALL, LOW = 0.5, 0.52, -0.35  # collar of a limb on the flank: half length, half height, angle of its middle
RUMP, NAPE, ANKLE = -0.45, TRUNK + 0.5, 0.5  # the other collars: along the body, and along the shin
LIMB_BONES = ("thigh", "shin", "palm", "digit", "claw", "hoof", "web", "ray")
_x = np.linspace(-TAIL - 0.5, TIP + 0.5, 600)
_r = np.interp(_x, [-TAIL, RUMP, -0.05, TRUNK + 0.05, NAPE, TIP], [0.07, 0.38, R, R, 0.36, 0.3])
_r[(_x > -TAIL + 0.2) & (_x < TIP - 0.2)] = np.convolve(_r, np.full(25, 0.04), "same")[(_x > -TAIL + 0.2) & (_x < TIP - 0.2)]
_r[(_x > 0.06) & (_x < TRUNK - 0.06)] = R


def tube(p, tail="plain", trunk="plain"):
    """Distance to the dummy without head nor limbs. A tail is free behind its collar, a trunk on its back."""
    x, y, z = p.T
    r, depth, up, free = np.interp(x, _x, _r), DEPTH, 0.0, smooth(0.16, 0.36, RUMP - x)
    if tail != "plain":
        u = np.clip(-x / TAIL, 0, 1)
        r = r * (1 + free * dict(whip=-0.45, stout=0.7, paddle=-0.2, club=2.2 * np.exp(-(((u - 0.9) / 0.1) ** 2)))[tail])
        depth = depth * (1 + free * (2.2 if tail == "paddle" else 0))
    if trunk != "plain":
        s, side = x / TRUNK, np.abs(y)
        wave = 0.5 + 0.5 * np.cos(2 * np.pi * s * (4 if trunk == "knobs" else 8))
        up = dict(
            ridge=0.2 * np.exp(-((side / 0.075) ** 2)),
            hump=0.42 * np.exp(-(((s - 0.58) / 0.2) ** 2) - (side / 0.3) ** 2),
            folds=0.085 * wave - 0.02,
            knobs=0.2 * wave**2 * np.exp(-(((side - 0.17) / 0.07) ** 2)),
        )[trunk]
        up = up * smooth(0.16, 0.5, x - RUMP) * smooth(0.16, 0.5, NAPE - x) * smooth(0.44, 0.53, z)
    return np.hypot(np.hypot(y, z / depth), np.maximum(0, np.maximum(-TAIL - x, x - TIP))) - r - up


def hole(p, k=0, side=1):
    """A point of the flank inside the collar of a limb: 1 in the middle, 0 on the collar (a hair off, so that no square of the grid is cut in the middle)."""
    angle = np.arctan2(p[:, 2] / DEPTH, p[:, 1] * side) - LOW
    return 0.9993 - np.hypot((p[:, 0] - centre(k) * GAP) / WIDE, angle * R / TALL)


def dress(S, head, horn, ends, **parts):
    """Gives a body the bones of its pieces: shape of the head, digits of each pair of limbs. Its proportions stay those of its genes."""
    S["genes"] = dict(S["genes"], face=head)
    S["head_shape"] = A.head_shape(S)
    S["parts"] = dict(parts, horn=horn)
    S["ends"] = [X.hand(S, L, ends[L["pair"]] if isinstance(ends[L["pair"]], dict) else ENDS[ends[L["pair"]]]) for L in S["legs"]]
    return S


def dummy(head="fawn", end="paw", horn="lyre", **parts):
    x = np.concatenate([np.linspace(-TAIL, 0, 15)[:-1], np.linspace(0, TRUNK, 13), np.linspace(TRUNK, TIP, 8)[1:]])
    hip = np.array([centre(0) * GAP, 0.6 * R, -0.28 * R])
    knee = hip + unit([0, 0.8, -0.6]) * 0.75
    S = dict(
        points=np.stack([x, 0 * x, 0 * x], 1),
        radii=np.interp(x, _x, _r),
        depth=np.full(len(x), DEPTH),
        kind=np.repeat([0, 1, 2], [14, 13, 7]),
        legs=[dict(hip=hip, knee=knee, foot=knee + unit([0, 0.45, -0.89]), thigh=0.2, shin=0.19, ankle=0.15, side=1, pair=0)],
        skull=np.array([TIP + HEAD[0] * 0.42, 0, HEAD[2] * 0.12]),
        axes=np.eye(3),
        head=HEAD,
        radius=R,
        trunk=TRUNK,
        foot=2.0,
        pairs=2,
        genes=A.genome(vision=0.4, heat=0.0, hunter=0),
    )
    return dress(S, head, horn, [end], **parts)


# ------------------------------------------------------------------ making a piece
def surface(field, low, high):
    """Surface of a field on the shared grid, and the middle of the square each triangle is half of: cutting whole squares, both sides of an animal
    are cut alike."""
    low, high = (np.round(np.asarray(e, float) / STEP) * STEP for e in (low, high))
    v, t = K.mesh_field(field, low, high, STEP)
    a, b = np.split(t, 2)
    last = b[(b[:, :, None] != a[:, None]).all(2)]
    middle = (v[a].sum(1) + v[last]) / 4
    return v, t, np.concatenate([middle, middle])


def shaft(S, p, label):
    """A limb without its end, and how far down it a point is. Its thickness is free between its collars."""
    L = S["legs"][0]
    th, sh = L["knee"] - L["hip"], L["foot"] - L["knee"]
    s, u = (p - L["hip"]) @ th / (th @ th), (p - L["knee"]) @ sh / (sh @ sh)
    d = A.leg_distance(S, L, p)
    if label != "plain":
        free = smooth(0.45, 0.85, s) * smooth(ANKLE - 0.14, ANKLE - 0.34, u)
        size = dict(slender=0.62, stout=1.45, spur=1.0)[label]
        own = A.leg_distance(S, dict(L, shin=L["shin"] * size, ankle=L["ankle"] * size), p)
        if label == "spur":
            own = smin(own, A.bone(p, L["knee"], L["knee"] + np.array([-0.5, 0.1, 0.16]), 0.13, 0.02), 0.12)
        d = d + free * (own - d)
    return d, u


def weights(S, B, v, t, family):
    """Bones of the vertices. Next to a collar they only depend on the place: the spine alone, or the shin alone at the ankle."""
    name = {n: k for k, n in enumerate(B["names"])}
    # Three bones of the spine for each point, melted into each other: no facet at a bone.
    x = np.interp(v[:, 0], B["place"][: X.SPINE, 0], np.arange(X.SPINE))
    i = np.clip(np.round(x).astype(int), 0, X.SPINE - 1)
    f, spine = x - i, np.zeros((len(v), len(name)))
    for j, w in ((-1, 0.5 * (0.5 - f) ** 2), (0, 0.75 - f * f), (1, 0.5 * (0.5 + f) ** 2)):
        np.add.at(spine, (np.arange(len(v)), np.clip(i + j, 0, X.SPINE - 1)), w)
    if family in ("trunk", "cap", "tail"):
        return spine
    W = X.flesh(dict(S, legs=[], ends=[]) if family == "head" else S, B, v, t)
    W[:, : X.SPINE] = spine[:, : X.SPINE] * W[:, : X.SPINE].sum(1, keepdims=True)
    if family == "head":
        far = v[:, 0] - NAPE
    else:
        far = np.maximum(hole(v) * WIDE, tube(v))
        shin, u = np.zeros_like(W), shaft(S, v, "plain")[1] - ANKLE
        shin[:, name["shin_0"]] = 1
        near = smooth(0.3, 0.05, np.abs(u))[:, None]
        W = shin * near + W * (1 - near)
    near = smooth(0.24, 0.04, far)[:, None]
    return W if family == "end" else spine * near + W * (1 - near)


def rim(t):
    """Vertices on the open edges of a piece."""
    e, n = np.unique(np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), axis=1), axis=0, return_counts=True)
    return np.unique(e[n == 1])


def trim(S, v, t, n, W, material, keep=None):
    """A piece: only what is kept, with its own short list of bones and where they rest."""
    B, t = X.bones(S), t if keep is None else t[keep]
    used, back = np.unique(t, return_inverse=True)
    which = np.argsort(-W[used], axis=1, kind="stable")[:, : X.INFLUENCES]
    w = np.take_along_axis(W[used], which, 1)
    bones, which = np.unique(np.where(w > 1e-6, which, which[:, :1]), return_inverse=True)
    rest = {k: B[k][bones] for k in ("place", "axes", "size")}
    which = which.reshape(w.shape)
    return dict(
        v=v[used],
        t=back.reshape(-1, 3),
        n=n[used],
        which=which,
        w=w / w.sum(1, keepdims=True),
        bones=[B["names"][b] for b in bones],
        rest=rest,
        material=material,
    )


def make(family, label):
    """One piece of flesh, cut at its collars. The other pieces play no part in it."""
    S = dummy(label if family == "head" else "fawn", label if family == "end" else "paw")
    L, E = S["legs"][0], S["ends"][0]
    ring = L["knee"] + (L["foot"] - L["knee"]) * ANKLE
    if family == "trunk":
        v, t, c = surface(lambda p: tube(p, trunk=label), (RUMP - 0.3, -0.7, -0.7), (NAPE + 0.3, 0.7, 1.1))
        keep = (c[:, 0] > RUMP) & (c[:, 0] < NAPE)
        for k, side in itertools.product(range(PLACES), (1, -1)):
            keep &= hole(c, k, side) < 0
    elif family == "cap":
        v, t, c = surface(tube, (centre(0) * GAP - 0.8, -0.2, -0.8), (centre(0) * GAP + 0.8, 0.8, 0.8))
        keep = (hole(c) > 0) & (np.abs(tube(c)) < 0.02)
    elif family == "tail":
        v, t, c = surface(lambda p: tube(p, tail=label), (-TAIL - 0.5, -0.8, -1.2), (RUMP + 0.3, 0.8, 1.2))
        keep = c[:, 0] < RUMP
    elif family == "head":
        far = max(e[0][0] + e[1][0] for e in S["head_shape"]["eggs"]) * HEAD[0]
        body = lambda p: smin(tube(p), A.head_distance(S, p), 0.3 * R)
        v, t, c = surface(body, (NAPE - 0.3, -1, -1), (S["skull"][0] + far + 0.2, 1, 1.1))
        keep = c[:, 0] > NAPE
    elif family == "limb":
        body = lambda p: smin(tube(p), shaft(S, p, label)[0], 0.3 * R)
        v, t, c = surface(body, (centre(0) * GAP - 0.8, -0.2, -1.6), (centre(0) * GAP + 0.8, 1.7, 0.8))
        out = tube(c)
        keep = ((hole(c) > 0) & (out > -0.02) | (out > 0.05)) & (shaft(S, c, label)[1] < ANKLE)
    else:
        digits = X.digit_bones(E)

        def body(p):
            d = smin(shaft(S, p, "plain")[0], A.egg(p, E["palm"], np.array([0.75, 0.72, 0.5]) * E["size"], E["axes"]), L["ankle"] * 0.5)
            for k, (a, b, ra, rb) in enumerate(digits):
                if E["digits"][k // 2][4]:
                    d = smin(d, A.bone(p, a, b, ra, rb), 0.17 * E["size"])
            return d

        ends = np.array([ring, L["foot"], *[b for _, b, _, _ in digits]])
        v, t, c = surface(body, ends.min(0) - 0.4, ends.max(0) + 0.4)
        keep = shaft(S, c, "plain")[1] > ANKLE
    return trim(S, v, t, K.vertex_normals(v, t), weights(S, X.bones(S), v, t, family), X.FLESH, keep)


# ------------------------------------------------------------------ the collars
def moved(v, k, side):
    """A model carried from the first place of the left side to another one."""
    return v * [1, side, 1] + [PITCH * k * GAP, 0, 0]


def renamed(bone, k, n):
    """The bone that a piece finds under this name once it stands at the place k, on the limb n."""
    kind, *rest = bone.split("_")
    if kind == "spine":
        return f"spine_{int(rest[0]) + PITCH * k}"
    return "_".join([kind, str(n), *rest[1:]]) if kind in LIMB_BONES else bone


JOINTS = dict(
    trunk=[("rump", 0, 1), ("nape", 0, 1), *(("flank", k, side) for k in range(PLACES) for side in (1, -1))],
    cap=[("flank", 0, 1)],
    tail=[("rump", 0, 1)],
    head=[("nape", 0, 1)],
    limb=[("flank", 0, 1), ("ankle", 0, 1)],
    end=[("ankle", 0, 1)],
)


def collars():
    """The four collars, taken from plain pieces. In the game: a file that is given, and that nobody edits."""
    out = {}
    trunk, cap, limb = make("trunk", "plain"), make("cap", "plain"), make("limb", "plain")
    for name, p, mine in (
        ("rump", trunk, lambda v: v[:, 0] < RUMP + 0.1),
        ("nape", trunk, lambda v: v[:, 0] > NAPE - 0.1),
        ("flank", cap, lambda v: v[:, 0] > -9),
        ("ankle", limb, lambda v: v[:, 2] < -0.8),
    ):
        edge = rim(p["t"])
        edge = edge[mine(p["v"][edge])]
        out[name] = dict(v=p["v"][edge], n=p["n"][edge], w=p["w"][edge], bones=[[p["bones"][b] for b in row] for row in p["which"][edge]])
    return out


def lock(p, family, given):
    """Checks that a piece ends with the collars of its family and gives it their exact numbers. Returns what is wrong, in words."""
    edge, wrong = rim(p["t"]), []
    left, p["rim"] = set(edge.tolist()), {}
    for name, k, side in JOINTS[family]:
        c = given[name]
        far = np.linalg.norm(p["v"][edge][:, None] - moved(c["v"], k, side)[None], axis=2)
        close = far.argmin(0)
        missing = int((far.min(0) > 1e-4).sum())
        if missing:
            wrong.append(f"{name}: {missing} vertices out of {len(close)} are not at their place")
            continue
        mine = edge[close]
        left -= set(mine.tolist())
        p["v"][mine], p["n"][mine], p["w"][mine] = moved(c["v"], k, side), c["n"] * [1, side, 1], c["w"]
        for vertex, row in zip(mine, c["bones"]):
            for j, bone in enumerate(row):
                bone = renamed(bone, k, 0)
                if bone not in p["bones"]:
                    wrong.append(f"{name}: does not hold the bone {bone}")
                else:
                    p["which"][vertex, j] = p["bones"].index(bone)
        p["rim"].update({int(i): (name, k, side, j) for j, i in enumerate(mine)})
    if left:
        wrong.append(f"{len(left)} open vertices belong to no collar")
    return wrong


# ------------------------------------------------------------------ the library
def library(families=FAMILIES):
    """Every piece, and what is wrong with those that do not fit."""
    given, pieces, refused = collars(), {}, {}
    for family, labels in families.items():
        for label in labels:
            p = make(family, label)
            wrong = lock(p, family, given)
            if wrong:
                refused[family, label] = wrong
            else:
                pieces[family, label] = p
    # What stands on the flesh: eyes with their head, claws, hooves and webs with their end, the rest apart.
    for family, labels in (("head", HEADS), ("end", ENDS), ("horn", HORNS), ("more", ("ears", "fins", "shell", "plates", "wing"))):
        for label in labels:
            wanted = dict(head=("eye",), end=("claw", "hoof", "web"), horn=("horn",)).get(family) or dict(ears=("ear",), fins=("fin",), wing=("ray",)).get(
                label, (label,)
            )
            S = dummy(
                label if family == "head" else "fawn",
                dict(ENDS[label], claw=1, web=1) if family == "end" else "paw",  # every end can have them: an animal without any hides them
                label if family == "horn" else "lyre",
                horns=1,
                ears=1,
                fins=1,
                shell=1,
                plates=1,
                vane=1,
            )
            B = X.bones(S)
            size = dict(zip(B["names"], B["size"]))
            own = pieces.setdefault((family + " organs", label), [])
            for v, t, material, W, bone in X.organs(S, B):
                if bone.split("_")[0] in wanted and size[bone][0] > 0.02:
                    own.append(dict(trim(S, v, t, K.vertex_normals(v, t), W, material), rim={}))
            if family == "head":  # nose, beak and gills of the approved faces
                held = lambda v, bone: np.tile(np.eye(len(size))[B["names"].index(bone)], (len(v), 1))
                if H.face(S)["nose"]:
                    v, t = H.leather(S, *H.face(S)["nose"])
                    own.append(dict(trim(S, v, t, K.vertex_normals(v, t), held(v, "muzzle"), X.EYE), rim={}))
                more = H.details(dict(S, genes=dict(S["genes"], coat="bare")), np.random.default_rng(1))
                if more.count:
                    (v, t, n, _), slot = more.arrays(), np.concatenate(more.m)
                    for k, material, bone in ((1, X.HORN, "muzzle"), (2, X.VEIL, "skull")):
                        if (slot == k).any():
                            own.append(dict(trim(S, v, t[slot == k], n, held(v, bone), material), rim={}))
    return pieces, refused


# ------------------------------------------------------------------ an animal
_spine = None


def wear(p, B, k=0, side=1, n=0):
    """A piece at its place on the bones of a body: positions and normals, as the graphics card computes them."""
    global _spine
    _spine = _spine or X.spine(dummy())
    row = {name: i for i, name in enumerate(B["names"])}
    v, normal = moved(p["v"], k, side), p["n"] * [1, side, 1]
    out, turned = np.zeros_like(v), np.zeros_like(v)
    for b, name in enumerate(p["bones"]):
        place, axes, size = (p["rest"][key][b] for key in ("place", "axes", "size"))
        new = renamed(name, k, n)
        if name.startswith("spine"):
            place, axes, size = (_spine[key][int(new[6:])] for key in ("place", "axes", "size"))
        elif name.split("_")[0] in LIMB_BONES:
            place, axes = moved(place, k, side), axes * [1, side, 1] * np.array([[1], [side], [1]])
        i = row[new]
        ratio = B["size"][i] / size
        for j in range(p["which"].shape[1]):
            of = np.flatnonzero((p["which"][:, j] == b) & (p["w"][:, j] > 0))
            w = p["w"][of, j, None]
            out[of] += w * (((v[of] - place) @ axes.T * ratio) @ B["axes"][i] + B["place"][i])
            turned[of] += w * unit((normal[of] @ axes.T / np.maximum(ratio, 1e-4)) @ B["axes"][i])
    return out, unit(turned)


def pairs_of(S, plan):
    """Gives a body the pairs of its genome (FEvoAppendageGene), each on its own. plan: one dict a pair, with `at` (along the trunk from its middle,
    -0.45..0.45), `growth` (0..1), `thick` (1 = the usual section) and `free` (elbow then hand of a limb that does not walk, in lengths of a leg).
    The body itself was made with as many leg pairs as there are pairs that walk."""
    P, r = S["points"][S["kind"] == 1], S["radius"]
    arc = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    walk = sorted((i for i, p in enumerate(plan) if not p.get("free")), key=lambda i: -plan[i]["at"])
    old, S["legs"] = S["legs"], []
    leg, thigh = max(S["plan"]["leg"] * A.LOOK["leg_scale"], 0.45), 0.155 * A.LOOK["thigh"] * 1.05

    def spot(at):
        x = (0.5 + at) * arc[-1]
        p = np.array([np.interp(x, arc, P[:, k]) for k in range(3)])
        way = unit(np.array([np.interp(x + 0.05, arc, P[:, k]) - np.interp(x - 0.05, arc, P[:, k]) for k in range(3)]))
        side = unit(np.cross(A.UP, way))
        return p, np.array([way, side, np.cross(way, side)])

    for i, p in enumerate(plan):
        c, F = spot(p["at"])
        for sgn in (1, -1):
            if p.get("free"):
                hip = c + (np.array([0, 0.6 * sgn, -0.35]) * r) @ F
                knee = hip + (np.array(p["free"][0]) * [1, sgn, 1] * leg) @ F
                L = dict(hip=hip, knee=knee, foot=knee + (np.array(p["free"][1]) * [1, sgn, 1] * leg) @ F, thigh=thigh * 0.8, shin=0.14, ankle=0.105)
            else:
                L = next(L for L in old if L["pair"] == walk.index(i) and L["side"] == sgn)
                shift = (c - spot(((L["hip"] - P[0]) @ unit(P[-1] - P[0])) / np.linalg.norm(P[-1] - P[0]) - 0.5)[0]) * [1, 1, 0]
                L = dict(L, **{k: L[k] + shift for k in ("hip", "knee", "foot")})
            for k in ("thigh", "shin", "ankle"):
                L[k] = L[k] * p.get("thick", 1)
            g = p.get("growth", 1)
            if g < 1:
                L["growth"] = g
                for k in ("knee", "foot"):
                    L[k] = L["hip"] + (L[k] - L["hip"]) * g
                for k in ("thigh", "shin", "ankle"):
                    L[k] = L[k] * g
            S["legs"].append(dict(L, side=sgn, pair=i, at=0.5 + p["at"], vane=p.get("vane", 0)))
    S["pairs"] = len(plan)


def sit(S):
    """Gives each pair of limbs of a body its place on the trunk, and moves the bones of the trunk: every place in use stands where its limb starts,
    with room for its collar, and those left empty share the rest. Pairs that grow at the same spot stand side by side."""
    P = S["points"][S["kind"] == 1]
    way, long = unit(P[-1] - P[0]), np.linalg.norm(np.diff(P, axis=0), axis=1).sum()
    first = {L["pair"]: L for L in S["legs"]}
    at = sorted((float(L.get("at", (L["hip"] - P[0]) @ way / long)), pair) for pair, L in first.items())
    f = np.clip([x for x, _ in at], 0.06, 0.94)
    least = min(0.24 / long, 0.86 / max(len(f), 1))  # between two of them
    for _ in range(60):
        for i in range(len(f) - 1):
            lack = max(0.0, least - (f[i + 1] - f[i])) / 2
            f[i], f[i + 1] = f[i] - lack, f[i + 1] + lack
        f = np.clip(f, 0.06, 0.94)
    miss = lambda c: sum((x - centre(k) / (X.TRUNK - 1)) ** 2 for x, k in zip(f, c))
    places = min(itertools.combinations(range(PLACES), len(f)), key=miss)
    old, new, edges = [0.0], [0.0], [0.0, *f, 1.0]
    for i, k in enumerate(places):
        room = min((f[i] - edges[i]) * (0.5 if i else 1), (edges[i + 2] - f[i]) * (0.5 if i + 1 < len(f) else 1)) * 0.92
        half = min(WIDE * max(1, first[at[i][1]]["thigh"] / 0.2) / long, room)
        old += [centre(k) - WIDE / GAP, centre(k) + WIDE / GAP]
        new += [f[i] - half, f[i] + half]
    S["share"] = np.interp(np.arange(X.TRUNK), [*old, X.TRUNK - 1], [*new, 1.0])
    return {pair: k for (_, pair), k in zip(at, places)}


def assemble(pieces, S, trunk, tail, limbs):
    """An animal: its pieces, each at its place on its bones. S: a body dressed for these pieces; limbs: a label for each pair."""
    places = sit(S)
    B, out, head = X.bones(S), [], S["wears"]["head"]

    def put(family, label, k=0, side=1, n=0, without=()):
        found = pieces[family, label]
        for p in found if isinstance(found, list) else [found]:
            if p["bones"][0].split("_")[0] in without:
                continue
            v, normal = wear(p, B, k, side, n)
            rims = {i: (c, a, b, j) if family in ("trunk", "tail", "head") else (c, k, side, j) for i, (c, a, b, j) in p["rim"].items()}
            rest = moved(p["v"], k, side)
            out.append(dict(family=family, label=label, v=v, n=normal, t=p["t"][:, ::side], rim=rims, material=p["material"], rest=rest))

    put("trunk", trunk), put("tail", tail), put("head", head), put("head organs", head)
    for n, L in enumerate(S["legs"]):
        spot = places[L["pair"]], L["side"], n
        end = S["wears"]["ends"][L["pair"]]
        put("limb", limbs[L["pair"]], *spot), put("end", end, *spot)
        put("end organs", end, *spot, without=[o for o in ("claw", "web") if S["ends"][n]["parts"].get(o, 0) < 0.02])
        if L.get("vane", S["parts"].get("vane", 0) if L["pair"] == 0 else 0) > 0:
            put("more organs", "wing", *spot)
    for k, side in itertools.product(range(PLACES), (1, -1)):
        if k not in places.values():
            put("cap", "plain", k, side)
    if S["parts"].get("horns"):
        put("horn organs", S["parts"]["horn"])
    for more in ("ears", "fins", "shell", "plates"):
        if S["parts"].get(more):
            put("more organs", more)
    return out


def joints(worn):
    """Checks the flesh of one animal once its pieces are side by side: edges left open, widest gap and angle of the normals at the collars, and how much the
    surface folds from one triangle to the next, across the collars and elsewhere (degrees)."""
    seen, gap, angle, faces, sides, shift = {}, 0.0, 0.0, [], [], 0
    for part in worn:
        if not part["rim"]:
            continue
        ids = np.arange(len(part["v"])) + shift
        shift += len(ids)
        for i, key in part["rim"].items():
            if key in seen:
                same, v, n = seen[key]
                gap = max(gap, float(np.linalg.norm(v - part["v"][i])))
                angle = max(angle, float(np.degrees(np.arccos(np.clip(n @ part["n"][i], -1, 1)))))
                ids[i] = same
            else:
                seen[key] = ids[i], part["v"][i], part["n"][i]
        v, t = part["v"], part["t"]
        faces.append((ids[t], np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])))
        sides.append(np.full(len(t), len(sides)))
    t, normal, side = np.concatenate([f[0] for f in faces]), np.concatenate([f[1] for f in faces]), np.concatenate(sides)
    normal, size = unit(normal), np.linalg.norm(normal, axis=1)
    e = np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), axis=1)
    order = np.lexsort(e.T)
    e, of = e[order], np.tile(np.arange(len(t)), 3)[order]
    _, start, n = np.unique(e, axis=0, return_index=True, return_counts=True)
    a, b = of[start[n == 2]], of[start[n == 2] + 1]
    fold = np.degrees(np.arccos(np.clip((normal[a] * normal[b]).sum(1), -1, 1)))
    fair = (size[a] > 1e-7) & (size[b] > 1e-7)
    across = side[a] != side[b]
    return dict(
        open=int((n != 2).sum()),
        gap=gap,
        angle=angle,
        across=float(fold[across & fair].mean()),
        elsewhere=float(fold[~across & fair].mean()),
        collars=int(across.sum()),
    )


def animal(
    pieces, genes, head="fawn", trunk="plain", tail="plain", limbs="plain", ends="paw", horn="lyre", pose=None, move=None, hold=None, pairs=None, **parts
):
    """A body with these genes, wearing these pieces. limbs, ends: one label, or one for each pair. hold: how each pair holds its hands (see hand).
    pairs: the pairs of its genome one by one (see pairs_of), each with its own limb, end and hand."""
    if pairs is not None:
        genes, move = dict(genes, legs=sum(not p.get("free") for p in pairs)), lambda S: pairs_of(S, pairs)
        limbs, ends = [p.get("limb", "plain") for p in pairs], [p.get("end", "paw") for p in pairs]
        hold = {i: {k: p[k] for k in ("claw", "thumb", "web", "curl", "axes") if k in p} for i, p in enumerate(pairs)}
    each = lambda x: [x] * PLACES if isinstance(x, str) else list(x)
    limbs, ends, hold = each(limbs), each(ends), hold or {}
    S = X.body(genes, dict(front={}, rear={}), pose, move, flank=1.0, look=dict(head=(0.57, 0.545, 0.55)))
    for L in S["legs"]:
        L.pop("growth", None)  # a limb that grows is born tiny on the flank, inside its collar: no need to lay it flat as in evo_skin.py
    dress(S, head, horn, [ENDS[e] | hold.get(pair, {}) for pair, e in enumerate(ends)], **parts)
    S["wears"] = dict(head=head, ends=ends)
    return S, assemble(pieces, S, trunk, tail, limbs)
