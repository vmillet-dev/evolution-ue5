"""Animals put together from a library of pieces with standard collars (evo_pieces.py), with every form a genome of the game allows.
CHECK=45 puts that many animals together at random (SEED), from no limb to eight pairs, each pair its own (leg, arm, wing or fin, anywhere on the
trunk, bud or full limb, with or without claws, digits, thumb and webbing), in any posture, and looks for openings; then it measures how close the
skin stands to each body and how well the coat covers it, watches a pair of legs grow, and spoils a few pieces, which must be refused.
WHO=centaure OUT=image.png draws one of ANIMALS (LIST=1 prints the names; WHO=any PAIRS=8 SEED=3 draws one at random) on the shore of the planet, or
a colour per piece (BY=piece).
"""

import importlib
import os
import sys
import time

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import evo_kit as K
import evo_animals as A
import evo_look as L
import evo_skin as X
import evo_pieces as P
import evo_stage as T

for module in (K, A, L, X, P, T):
    importlib.reload(module)

G = globals()
OUT, CHECK = G.get("OUT"), G.get("CHECK", 0)
genome = lambda **g: A.genome(**dict(dict(vision=0.4, heat=0.3, hunter=0), **g))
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
        genes=genome(body=0.72, neck=0.12, tail=0.35, leglen=0.22, size=0.35, hue=0.07, fur=0.35, pattern="spots", socks=1, tuft=0.6),
        wears=dict(head="small", pairs=row(8, 0.44, -0.44, end="paw", claw=0.35)),
    ),
    centaure=dict(
        genes=genome(body=0.22, neck=0.3, tail=0.35, leglen=0.62, size=0.5, hue=0.13, fur=0.3, pattern="patches", tuft=1, heat=0.6),
        wears=dict(head="browser", pairs=[leg(0.06, end="hoof"), leg(-0.36, end="hoof"), arm(0.42)]),
    ),
    ange=dict(
        genes=genome(body=0.05, neck=0.2, tail=0.4, leglen=0.45, size=0.3, hue=0.62, fur=0.35, pattern="speckles"),
        wears=dict(head="beak", tail="stout", pairs=[leg(-0.2, end="three", claw=1), arm(0.3, HANG, claw=0.3), wing(0.36, SPREAD)]),
    ),
    dragon=dict(
        genes=genome(body=0.3, neck=0.5, tail=0.8, leglen=0.5, size=0.5, hue=0.0, coat="scales", fur=0, pattern="stripes"),
        wears=dict(head="raptor", trunk="ridge", tail="whip", pairs=[leg(0.18, end="three", claw=1), leg(-0.36, end="three", claw=1), wing(0.4, claw=1)]),
    ),
    serpent=dict(
        genes=genome(body=0.55, neck=0.5, tail=1.0, size=0.45, hue=0.45, coat="smooth", fur=0, pattern="spots"),
        wears=dict(head="swimmer", tail="whip", pairs=[]),
        pose=dict(yaw=-0.45, alert=1.0),
    ),
    mosaique=dict(
        genes=genome(body=0.6, neck=0.2, tail=0.5, leglen=0.45, size=0.5, hue=0.78, fur=0.45, pattern="stripes", tuft=0.8),
        wears=dict(
            head="climber",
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
    wears = {} if plain else dict(trunk=pick(P.TRUNKS), tail=pick(P.TAILS))
    return P.animal(pieces, genes, head=pick(P.HEADS), pose=pose or random, pairs=plan, **wears)


if CHECK:
    rng, most = np.random.default_rng(G.get("SEED", 1)), P.PLACES
    found = {k: [] for k in range(most + 1)}
    for i in range(CHECK):
        found[i % (most + 1)].append(P.seams(draw(rng, i % (most + 1))[1]))
    for pairs, r in found.items():
        if r:
            worst = {k: max(x[k] for x in r) for k in ("open", "gap", "angle")}
            across, elsewhere = (np.mean([x[k] for x in r]) for k in ("across", "elsewhere"))
            print(
                f"JOINTS {pairs} pairs, {len(r)} animals: {worst['open']} open edges, widest gap {worst['gap']:.1e} girths, normals"
                f" {worst['angle']:.1e} degrees apart; the surface folds by {across:.1f} degrees across the collars, {elsewhere:.1f} elsewhere"
            )

    # Plain pieces against the skin made for each body alone. A pit is not an opening: it shows here,
    # as skin that is inside out.
    def cover(label, animals, only=lambda part: True):
        gaps, turned = [], np.zeros(2)
        for S, worn in animals:
            far, r = X.field(S), S["radius"]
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
    # The coat: how far each point of the skin is from the nearest root, against what is wanted there, and what the locks would undergo if they were stretched
    # with the skin instead of standing on their root.
    for pairs in (0, 1, 2, 4, 8):
        far, stretch, count = [], [], []
        for _ in range(2):
            S, worn = draw(rng, pairs, plain=True)
            coat, _, pull = P.clothe(S, worn, 0)
            skins = sum(1 for part in worn if part["rim"])
            roots = np.concatenate([row[0][:: 3 * 3 + 1] for row in coat.rows if row[6].max() > 0])
            for part in worn:
                if part["rim"] and part["family"] != "end":
                    B = part["piece"]["B"]
                    v = part["v"][(L.bare(S, B) < 0.4) & (B["head"] < 0.05) & (B["leg"] < 0.8)][::23]
                    if len(v):
                        far.append(
                            np.sqrt(np.min([((v[:, None] - roots[i : i + 1500][None]) ** 2).sum(2).min(1) for i in range(0, len(roots), 1500)], axis=0))
                            / S["radius"]
                        )
            stretch.append(pull), count.append(coat.pieces)
        far, stretch = np.concatenate(far), np.concatenate(stretch)
        print(
            f"COAT {pairs} pairs: {np.mean(count):.0f} locks; nearest root at {far.mean():.2f} body radii, {np.mean(far > 0.4):.2%} of the skin beyond 0.4;"
            f" stretched with the skin, half of the locks would be deformed {np.median(stretch):.1f} times or more, the worst {stretch.max():.0f}"
        )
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
    WHO, BY = G.get("WHO", "centaure"), G.get("BY")
    if WHO == "any":  # one of those the check draws at random: PAIRS=8 SEED=3
        S, worn = draw(np.random.default_rng(G.get("SEED", 1)), G.get("PAIRS", 8), pose=dict(yaw=-0.35, alert=0.25))
    else:
        a = ANIMALS[WHO]
        S, worn = P.animal(pieces, a["genes"], pose=a.get("pose", dict(yaw=-0.35, alert=0.25)), **a["wears"])
    print("SEAMS", WHO, P.seams(worn))
    flesh = [p for p in worn if p["rim"]]
    ground = T.shore(G.get("PLACE"))
    import bpy

    root = bpy.data.objects.new("animal", None)
    bpy.context.scene.collection.objects.link(root)
    if BY == "piece":
        FAMILY = dict(trunk="#d9b36c", cap="#a3563f", tail="#7d6bb0", head="#5f9e6e", limb="#4f86b8", end="#d9783f")
        coat, parts = L.Coat(S), K.Parts()
        for p in flesh:
            coat.add(p["v"], p["t"], p["n"], np.tile(L.col(FAMILY[p["family"]]), (len(p["v"]), 1)))
        L.head_organs(parts, S, L.palette(S["genes"]))
    else:
        coat, parts, _ = P.clothe(S, worn, 2)
    print(f"DRAWN {WHO}: {len(flesh)} pieces of flesh, {len(worn) - len(flesh)} organs, {coat.pieces} locks, {coat.triangles} triangles")
    sort = "fur" if BY == "piece" else S["genes"].get("coat", "fur")
    objects = [K.add_object("animal_coat", coat.mesh("animal_coat", L.coat_material(sort)))]
    if parts.count:
        objects.append(K.add_object("animal_organs", parts.mesh("animal_organs", L.materials())))
    for o in objects + L.place_eyes("animal", S):
        o.parent = root
    root["skull"], root["scale_of_head"] = tuple(S["skull"]), float(S["s"])
    T.show(root, ground, G.get("SHOT") == "face", wide=G.get("WIDTH", 738), high=G.get("HEIGHT", 600), samples=G.get("SAMPLES", 34))
    if G.get("SAVE"):
        K.save(G["SAVE"])
    K.render(OUT)
result = OUT
