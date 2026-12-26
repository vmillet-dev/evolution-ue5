"""Animals put together from a library of pieces with standard collars (evo_pieces.py), with every form a genome of the game allows.
CHECK=45 puts that many animals together at random (SEED), from no limb to eight pairs, each pair its own (leg, arm, wing or fin, anywhere on the
trunk, bud or full limb, with or without claws, digits, thumb and webbing), in any posture, and looks for openings; then it measures how close the
skin stands to each body, watches a pair of legs grow, and spoils a few pieces, which must be refused.
WHO=centaure OUT=image.png draws one of ANIMALS (LIST=1 prints the names; WHO=any PAIRS=8 SEED=3 draws one at random) with the realistic coat of
evo_heads.py, or a colour per piece (BY=piece).
"""

import importlib
import os
import sys
import time

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_heads as H
import evo_skin as X
import evo_pieces as P

for module in (K, A, H, X, P):
    importlib.reload(module)

G = globals()
OUT, CHECK = G.get("OUT"), G.get("CHECK", 0)
genome = lambda **g: A.genome(**dict(dict(vision=0.4, heat=0.0, hunter=0), **g))
# What a limb that does not walk does: elbow from the shoulder, hand from the elbow, in lengths of a leg.
ARM, HANG = ((0.34, 0.12, -0.2), (0.44, 0.02, 0.2)), ((0.04, 0.14, -0.42), (0.16, 0.02, -0.34))
FOLDED, OPEN = ((-0.08, 0.3, 0.42), (-0.4, 0.42, 0.3)), ((-0.12, 0.72, 0.6), (-0.5, 1.0, 0.36))  # wings
SPREAD = ((-0.1, 0.55, 1.05), (-1.0, 0.75, 0.55))
FIN = ((-0.05, 0.5, -0.3), (-0.3, 0.42, -0.24))
PALM = X.palm((0.95, 0, 0.3), (-0.3, 0, 0.95))
leg = lambda at, **more: dict(at=at, **more)
arm = lambda at, free=ARM, **more: dict(dict(at=at, free=free, end="five", limb="slender", curl=0.25, thumb=1, axes=PALM), **more)
wing = lambda at, free=OPEN, **more: dict(dict(at=at, free=free, end="three", limb="slender", vane=1, claw=0.5), **more)
fin = lambda at, **more: dict(dict(at=at, free=FIN, end="fin", web=1), **more)
row = lambda n, front, rear, **more: [leg(front + (rear - front) * i / max(n - 1, 1), **more) for i in range(n)]
ANIMALS = dict(
    millepattes=dict(
        genes=genome(body=0.72, neck=0.12, tail=0.35, leglen=0.22, size=0.35, hue=0.07, fur=0.35, pattern="spots", socks=1),
        wears=dict(head="fawn", tail="plain", ears=0.75, pairs=row(8, 0.44, -0.44, end="paw", claw=0.35)),
    ),
    centaure=dict(
        genes=genome(body=0.22, neck=0.3, tail=0.35, leglen=0.62, size=0.5, hue=0.13, fur=0.3, pattern="patches", tuft=1),
        wears=dict(head="kid", ears=0.9, pairs=[leg(0.06, end="hoof"), leg(-0.36, end="hoof"), arm(0.42)]),
    ),
    ange=dict(
        genes=genome(body=0.05, neck=0.2, tail=0.4, leglen=0.45, size=0.3, hue=0.62, fur=0.45, pattern="speckles", tuft=1),
        wears=dict(head="chick", tail="stout", pairs=[leg(-0.2, end="three", claw=1), arm(0.3, HANG, claw=0.3), wing(0.36, SPREAD)]),
    ),
    dragon=dict(
        genes=genome(body=0.3, neck=0.5, tail=0.8, leglen=0.5, size=0.5, hue=0.0, coat="smooth", fur=0, pattern="stripes", natural=0.2),
        wears=dict(head="gecko", trunk="ridge", tail="whip", pairs=[leg(0.18, end="three", claw=1), leg(-0.36, end="three", claw=1), wing(0.4, claw=1)]),
    ),
    serpent=dict(
        genes=genome(body=0.55, neck=0.5, tail=1.0, size=0.45, hue=0.45, coat="smooth", fur=0, pattern="spots"),
        wears=dict(head="newt", tail="whip", pairs=[]),
        pose=dict(yaw=-0.45, alert=1.0),
    ),
    mosaique=dict(
        genes=genome(body=0.6, neck=0.2, tail=0.5, leglen=0.45, size=0.5, hue=0.22, pigment=0.6, coat="smooth", fur=0, pattern="stripes", contrast=0.9),
        wears=dict(
            head="gecko",
            tail="paddle",
            pairs=[
                arm(0.43),
                leg(0.28, end="five", claw=0.5),
                leg(0.05, end="hoof"),
                fin(-0.13),
                leg(-0.28, end="two", growth=0.35, claw=0.6),
                leg(-0.41, limb="stout", end="three", claw=1),
            ],
        ),
    ),
)
if G.get("LIST"):
    print("ANIMALS", " ".join(ANIMALS))
started = time.time()
pieces, refused = P.library()
models = {k: p for k, p in pieces.items() if not k[0].endswith("organs")}
print(f"LIBRARY {len(models)} pieces of flesh in {time.time() - started:.0f} s, {len(refused)} refused: {refused or 'none'}")
for family in P.FAMILIES:
    own = {label: p for (f, label), p in models.items() if f == family}
    if own:
        most = max(len(p["bones"]) for p in own.values())
        print(f"  {family:6s} {len(own)} models, {most:3d} bones at most: " + ", ".join(f"{k} {len(p['t'])}" for k, p in own.items()))


def draw(rng, pairs, plain=False, pose=None):
    """An animal at random: genes, posture, and each pair of its genome on its own. plain: with plain pieces, to compare with a skin made for it alone."""
    pick, u = lambda x: list(x)[rng.integers(len(x))], lambda a, b: float(rng.uniform(a, b))
    genes = genome(body=u(0, 1), neck=u(0, 1), tail=u(0.05, 1), leglen=u(0, 1), size=u(0.1, 0.9), hump=0 if plain else u(0, 0.8))
    genes["hue"], random = u(0, 1), (
        dict(step=u(0, 1)) if plain else dict(step=u(0, 1), graze=u(0, 1) * rng.integers(2), yaw=u(-0.6, 0.6), curl=u(-0.4, 0.4), twist=u(-0.6, 0.6))
    )
    plan = []
    for _ in range(pairs):
        way = pick(("leg", "leg", "leg", "arm", "wing", "fin"))
        p = dict(at=u(-0.45, 0.45), growth=1.0 if rng.integers(3) else u(0.03, 1), thick=u(0.7, 1.3))
        if way != "leg":
            p["free"] = dict(arm=(ARM, HANG)[rng.integers(2)], wing=(FOLDED, OPEN)[rng.integers(2)], fin=FIN)[way]
        if not plain:
            p.update(
                limb=pick(P.LIMBS),
                end=pick(P.ENDS),
                claw=u(0, 1) * rng.integers(2),
                thumb=u(0, 1) * rng.integers(2),
                web=u(0, 1) * rng.integers(2),
                vane=float(way == "wing"),
            )
        plan.append(p)
    wears = {} if plain else dict(trunk=pick(P.TRUNKS), tail=pick(P.TAILS), horn=pick(P.HORNS))
    return P.animal(pieces, genes, head=pick(P.HEADS), pose=pose or random, pairs=plan, **wears)


if CHECK:
    rng, most = np.random.default_rng(G.get("SEED", 1)), P.PLACES
    found = {k: [] for k in range(most + 1)}
    for i in range(CHECK):
        found[i % (most + 1)].append(P.joints(draw(rng, i % (most + 1))[1]))
    for pairs, r in found.items():
        if r:
            worst = {k: max(x[k] for x in r) for k in ("open", "gap", "angle")}
            across, elsewhere = (np.mean([x[k] for x in r]) for k in ("across", "elsewhere"))
            print(
                f"JOINTS {pairs} pairs, {len(r)} animals: {worst['open']} open edges, widest gap {worst['gap']:.1e} girths, normals"
                f" {worst['angle']:.1e} degrees apart; the surface folds by {across:.1f} degrees across the collars, {elsewhere:.1f} elsewhere"
            )

    # Plain pieces against the skin made for each body alone, as scene_skin.py does for the skin in one piece. A pit is not an opening: it shows here,
    # as skin that is inside out.
    def cover(label, animals, only=lambda part: True):
        gaps, turned = [], np.zeros(2)
        for S, worn in animals:
            far, r = X.field(S, missing=False), S["radius"]
            for part in worn:
                if part["rim"] and only(part):
                    gaps.append(far(part["v"][::7]) / r)
                    v, t = part["v"], part["t"][::7]
                    c, n = v[t].mean(1), np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
                    size, seen = np.linalg.norm(n, axis=1), far(c) > -0.04 * r
                    e = n / np.maximum(size, 1e-12)[:, None] * 0.02 * r
                    turned += size[seen].sum(), size[seen & (far(c + e) < far(c - e))].sum()
        g = np.abs(np.concatenate(gaps))
        print(
            f"COVER {label}: {g.mean():.1%} of the radius of the body from the skin made for it alone, 95 % under {np.percentile(g, 95):.1%},"
            f" inside out {turned[1] / turned[0]:.2%}"
        )

    for pairs in range(most + 1):
        cover(f"{pairs} pairs", [draw(rng, pairs, plain=True) for _ in range(max(CHECK // 30, 2))])
    for g in (0.6, 0.35, 0.15, 0.04):
        S, worn = P.animal(pieces, genome(leglen=0.55, neck=0.4, body=0.45), pairs=[leg(0.34), leg(0.0, growth=g), leg(-0.34)])
        mine = {key[1] for part in worn if part["family"] == "limb" for key in part["rim"].values()} - {0, P.PLACES - 1}
        cover(f"legs grown to {g:.0%}, alone", [(S, worn)], lambda part: part["family"] in ("limb", "end") and any(k[1] in mine for k in part["rim"].values()))
    # Spoilt pieces: they must not get through.
    given = P.collars()

    def spoilt(label, family, change):
        p = P.make(family, "plain" if family != "end" else "paw")
        edge = P.rim(p["t"])
        change(p, edge)
        print(f"SPOILT {label}: {P.lock(p, family, given) or 'NOT SEEN'}")

    def nudge(p, edge):
        p["v"][edge[3]] += 0.002

    def cut(p, edge):
        p["t"] = p["t"][1:] if not np.isin(p["t"][0], edge).any() else p["t"][~np.isin(p["t"], edge).any(1)]

    def short(p, edge):
        p["t"] = p["t"][p["v"][p["t"]][:, :, 0].mean(1) < P.RUMP - 0.1]

    spoilt("one vertex of a collar moved by 0.002 girth", "limb", nudge)
    spoilt("a hole in the skin", "end", cut)
    spoilt("a tail that stops before its collar", "tail", short)

if OUT:
    K.wipe()
    WHO = G.get("WHO", "centaure")
    if WHO == "any":  # one of those the check draws at random: PAIRS=8 SEED=3
        S, worn = draw(np.random.default_rng(G.get("SEED", 1)), G.get("PAIRS", 8), pose=dict(yaw=-0.45, alert=0.25))
    else:
        a = ANIMALS[WHO]
        S, worn = P.animal(pieces, a["genes"], pose=a.get("pose", dict(yaw=-0.45, alert=0.25)), **a["wears"])
    print("JOINTS", WHO, P.joints(worn))
    flesh = [p for p in worn if p["rim"]]
    print(f"DRAWN {WHO}: {len(flesh)} pieces of flesh, {len(worn) - len(flesh)} organs, {sum(len(p['t']) for p in worn)} triangles")
    genes, mats, objects = S["genes"], A.shared_materials(), []
    way = K.unit(np.array([5.6, -5.4, 0.0]))

    def join(parts):
        start = np.cumsum([0] + [len(p["v"]) for p in parts])
        return np.concatenate([p["v"] for p in parts]), np.concatenate([p["t"] + k for p, k in zip(parts, start)]), np.concatenate([p["n"] for p in parts])

    v, t, n = join(flesh)
    if G.get("BY") == "piece":
        FAMILY = dict(trunk="#d9b36c", cap="#a3563f", tail="#7d6bb0", head="#5f9e6e", limb="#4f86b8", end="#d9783f")
        color = np.concatenate([np.tile(K.col(FAMILY[p["family"]])[:3], (len(p["v"]), 1)) for p in flesh])
    else:
        color = H.paint(S, A.locate(S, v, n)) * (0.8 if genes.get("coat", "fur") == "fur" else 1)
    smooth_ = genes.get("coat", "fur") == "smooth" and G.get("BY") != "piece"
    # The pieces lie side by side in one object, not welded.
    objects.append(K.add_object("flesh", K.make_mesh("flesh", v, t, normals=n, attrs=dict(paint=color), material=mats["smooth" if smooth_ else "short"])))
    if G.get("BY") != "piece" and genes.get("coat", "fur") == "fur":
        # Planted on the real surface: the normals given by the bones lean where the skin is stretched, and locks would lie under it.
        v, t, _ = join([p for p in flesh if p["family"] != "end"])
        w, tt, nw, c = H.pelt(S, v, t, K.vertex_normals(v, t), np.random.default_rng(5))
        objects.append(K.add_object("coat", K.make_mesh("coat", w, tt, normals=nw, attrs=dict(paint=c), material=mats["fur"])))
    coat, dark, *_ = A.pigments(genes["hue"], genes.get("pigment", 0.5))
    for k, (material, tint) in {X.FLESH: ("short", coat * 0.85), X.HORN: ("horn", K.col("#cdb78c")), X.VEIL: ("wet", dark * 0.6 + coat * 0.4)}.items():
        parts = [p for p in worn if not p["rim"] and p["material"] == k]
        if parts:
            v, t, n = join(parts)
            objects.append(
                K.add_object(
                    f"organs_{k}", K.make_mesh(f"organs_{k}", v, t, normals=n, attrs=dict(paint=np.tile(tint[:3], (len(v), 1))), material=mats[material])
                )
            )
    objects += H.gaze(WHO, S, watch=way * 9 + A.UP)
    H.stage(objects, S, wide=G.get("WIDTH", 700), tall=G.get("HEIGHT", 700), samples=G.get("SAMPLES", 24))
    if G.get("SAVE"):
        K.save(G["SAVE"])
    K.render(OUT)
result = OUT
