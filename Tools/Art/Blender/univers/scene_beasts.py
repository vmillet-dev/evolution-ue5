"""Realistic animals to choose a direction for their heads (owner, 26/12/2026): gentle ones, and strange ones in the same light.
WHO=soloudor OUT=image.png draws one of ANIMALS; VIEW=face closer; OLD=1 with its former head. LIST=1 prints the names.
"""

import importlib
import math
import os
import sys

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from mathutils import Matrix

import evo_kit as K
import evo_animals as A
import evo_heads as H

for module in (K, A, H):
    importlib.reload(module)
from evo_kit import unit

G = globals()
UP = np.array([0.0, 0.0, 1.0])
kind = lambda name, face, **changes: dict(A.SPECIES[name], face=face, mask=0, **changes)


def arch(S):
    """A neck without end: up, over, and down again to look at us."""
    base, r = S["points"][S["kind"] == 1][-1], S["radius"]
    path = K.curve([base + np.array(p) for p in ((0, 0, 0), (0.35, 0, 0.9), (0.15, -0.1, 2.3), (0.75, -0.35, 3.3), (1.65, -0.75, 3.1), (2.0, -0.95, 2.5))], 6)
    keep = S["kind"] != 2
    radii = r * np.interp(np.linspace(0, 1, len(path) - 1), [0, 0.15, 1], [0.86, 0.6, 0.46])
    S["points"], S["radii"] = np.concatenate([S["points"][keep], path[1:]]), np.concatenate([S["radii"][keep], radii])
    S["depth"], S["kind"] = np.concatenate([S["depth"][keep], np.ones(len(radii))]), np.concatenate([S["kind"][keep], np.full(len(radii), 2)])
    S["length"] = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(S["points"], axis=0), axis=1))])
    f = unit(np.array([0.75, -0.6, -0.22]))
    s = unit(np.cross(UP, f))
    S["axes"], S["neck_tip"] = np.array([f, s, np.cross(f, s)]), path[-1]
    S["skull"] = path[-1] + f * S["head"][0] * 0.42 + S["axes"][2] * S["head"][2] * 0.12


CUTE = dict(
    soloudor=dict(genes=kind("soloudor", "fawn")),
    lumedor=dict(genes=kind("lumedor", "kid") | dict(neck=0.62, leglen=0.7)),
    skarfang=dict(genes=kind("skarfang", "gecko", scale_size=0.55), look=dict(head=(0.62, 0.62, 0.6))),
    brioumi=dict(genes=kind("brioumi", "chick") | dict(fur=0.55, seeds=0, tuft=0.8), look=dict(head=(0.6, 0.62, 0.62))),
    naloubi=dict(genes=kind("naloubi", "newt") | dict(body=0.55, tail=0.7), look=dict(head=(0.62, 0.62, 0.6))),
    nivelou=dict(genes=kind("nivelou", "lamb") | dict(fur=0.6, wool=1, horns=0, mane=0), look=dict(head=(0.6, 0.6, 0.6))),
)
WTF = dict(
    echassier=dict(
        genes=A.genome(
            face="fawn", legs=3, body=0.05, neck=0.02, tail=0.08, leglen=1.0, size=0.4, hue=0.55, natural=0.35, fur=0.8, pattern="plain", socks=1, seed=31
        ),
        look=dict(leg_scale=2.1, leg=0.085, foot=2.2),
    ),
    girafou=dict(
        genes=A.genome(
            face="kid", body=0.1, neck=0.5, tail=0.3, leglen=0.12, hue=0.13, coat="short", pattern="stripes", contrast=0.95, tuft=1, heat=0.4, seed=32
        ),
        shape=arch,
    ),
    guetteur=dict(
        genes=A.genome(
            face="stalks", body=0.3, neck=0.12, tail=0.5, leglen=0.25, size=0.4, hue=0.31, natural=0.5, fur=0.35, pattern="rosettes", claws=1, seed=33
        )
    ),
    grandpied=dict(
        genes=A.genome(
            face="lamb",
            legs=1,
            body=0.0,
            neck=0.0,
            tail=0.0,
            tail_level=0,
            leglen=0.55,
            size=0.3,
            hue=0.9,
            natural=0.55,
            fur=0.8,
            wool=0.6,
            pattern="plain",
            climb=1,
            seed=34,
        ),
        look=dict(foot=4.4, leg=0.15, head=(0.72, 0.8, 0.74)),
    ),
    trompignon=dict(
        genes=A.genome(
            face="trunk",
            legs=4,
            body=0.75,
            neck=0.1,
            tail=0.35,
            leglen=0.35,
            hue=0.0,
            natural=0.3,
            coat="short",
            pattern="stripes",
            mane=1,
            tuft=1,
            heat=0.5,
            seed=35,
        )
    ),
    bicephale=dict(
        genes=A.genome(face="fawn", body=0.28, neck=0.4, tail=0.0, tail_level=0, leglen=0.55, hue=0.66, natural=0.4, fur=0.5, pattern="patches", seed=36),
        both=1,
    ),
)
ANIMALS = dict(CUTE, **WTF)
if G.get("LIST"):
    print("ANIMALS", " ".join(ANIMALS))
WHO, CLOSE = G.get("WHO", "soloudor"), G.get("VIEW") == "face"
K.wipe()
a = dict(ANIMALS[WHO])
both, pose = a.pop("both", 0), dict(yaw=G.get("YAW", -0.45), alert=0.25)
way = unit(np.array([5.6, -5.4, 0.0]))  # from the animal to us
if G.get("OLD"):
    root, _ = A.build(WHO, A.SPECIES[WHO], pose)
    objects, S = list(root.children), A.skeleton(A.SPECIES[WHO], pose)
else:
    step = G.get("STEP", 0.024)
    x = float(A.skeleton(a["genes"], pose, a.get("look"))["centre"][0])
    objects, S, _ = H.beast(WHO, pose=pose, watch=way * 9 + UP, step=step, half=x if both else None, **a)
    if both:  # the same animal turned about, that looks elsewhere
        other, _, _ = H.beast(WHO + "_b", pose=dict(yaw=0.5, alert=0.6), watch=np.array([2 * x, 0, 0]) + way * [-9, -9, 0] + UP, step=step, half=x, **a)
        about = Matrix.Translation((2 * x, 0, 0)) @ Matrix.Rotation(math.pi, 4, "Z")
        for o in other:
            o.matrix_world = about @ o.matrix_world
        objects += other

H.stage(objects, S, close=CLOSE, wide=G.get("WIDTH", 700), tall=G.get("HEIGHT", 700), samples=G.get("SAMPLES", 24))
if G.get("SAVE"):
    K.save(G["SAVE"])
if G.get("OUT"):
    K.render(G["OUT"])
result = G.get("OUT")
