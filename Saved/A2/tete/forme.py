"""La forme de la tête finie « Meadow » (celle qui mange l'herbe) : un champ de distance, dans le repère de la tête (x vers le museau, y à gauche, z en haut, unité = échelle de la tête).
Part des nombres de `grazer` (evo_look.py), puis l'anatomie : arcade, pommette, mâchoire, pont du nez, coussinets, lèvres, menton, truffe avec ses narines, paupières."""

import math
import sys

import numpy as np

W = "C:/dev/evolution/.claude/worktrees/lot-v2/"
sys.path[:0] = [W + "Tools/Art/Blender/passage", W + "Tools/Art/Blender/univers"]
import evo_animals as A
import evo_kit as K
import evo_look as LK
import evo_pieces as P
import evo_skin as X
from evo_kit import smin, unit
from evo_look import smooth

NAME = "meadow"
egg, cap, tilted = LK.egg, LK.cap, LK.tilted
smax = lambda a, b, k: -smin(-a, -b, k)

EYE = dict(at=(0.358, 0.31, 0.085), r=0.125, look=(0.66, 0.745, 0.05), lids=(50, -36), tilt=0.1)
# La ligne des lèvres, de la commissure au bout du museau : x, z.
LIPS = np.array([(0.56, -0.33), (0.66, -0.363), (0.8, -0.383), (0.95, -0.389), (1.07, -0.378), (1.15, -0.363), (1.25, -0.363)])
NOSE = np.array([1.262, 0, -0.165])
# L'ouverture de l'œil, vue de face, en rayons du globe : ses deux coins (vers le museau, vers l'oreille), sa hauteur au-dessus et au-dessous.
INNER, OUTER, TOP, LOW = (-0.98, -0.16), (0.94, 0.06), 0.78, 0.6

LOOK = dict(
    LK.HEADS["grazer"],
    eyes=EYE,
    mouth=dict(line=[tuple(x) for x in LIPS], split=None),
    nose=None,
    bare=0.62,
    parts=[
        ("egg", (-0.26, 0, 0.09), ((0.57, 0.45, 0.44),), 0),
        ("egg", (0.07, 0, 0.145), ((0.45, 0.365, 0.3),), 0.2),
    ],
)


def chain(p, points, radii):
    """Une suite de gélules."""
    d = np.full(len(p), 9.0)
    for a, b, ra, rb in zip(points[:-1], points[1:], radii[:-1], radii[1:]):
        d = np.minimum(d, cap(p, a, b, ra, rb))
    return d


def lip_z(x):
    return np.interp(x, LIPS[:, 0], LIPS[:, 1])


def flesh(q):
    """Crâne, museau et mâchoire, sans les yeux, la bouche ni la truffe."""
    m = q * [1, 1, 1]
    m[:, 1] = np.abs(m[:, 1])
    x, y, z = m.T
    d = egg(q, (-0.27, 0, 0.09), (0.56, 0.45, 0.435))  # le crâne
    d = smin(d, egg(q, (0.07, 0, 0.145), (0.45, 0.355, 0.295)), 0.2)  # le front
    d = smin(d, egg(m, (0.12, 0.285, -0.09), (0.38, 0.15, 0.2)), 0.2)  # la joue
    d = smin(d, egg(m, (-0.14, 0.25, -0.2), (0.28, 0.16, 0.25), tilted(0, 14)), 0.18)  # le muscle de la mâchoire
    # Le museau : plus haut que large à sa base, puis un pont plat, et il s'affine.
    d = smin(d, cap(q, (0.3, 0, -0.03), (1.1, 0, -0.225), 0.275, 0.165), 0.18)
    d = smin(d, egg(q, (1.14, 0, -0.205), (0.16, 0.155, 0.13)), 0.1)
    bridge = (z - np.interp(x, [0.46, 0.66, 1.2], [0.262, 0.152, -0.062])) * 0.95  # au-dessus : rien
    d = np.where(x > 0.3, d + (smax(d, bridge, 0.16) - d) * smooth(0.42, 0.7, x), d)
    # Coussinets de la lèvre du haut, et la mâchoire du bas, un peu en retrait.
    d = smin(d, egg(m, (1.0, 0.088, -0.31), (0.235, 0.105, 0.088), tilted(-4, -6)), 0.1)
    d = smin(d, cap(m, (-0.12, 0.2, -0.35), (0.96, 0.07, -0.446), 0.135, 0.07), 0.09)
    d = smin(d, egg(q, (1.045, 0, -0.445), (0.15, 0.115, 0.07)), 0.07)  # le menton
    d = smin(d, chain(m, np.array([(0.55, 0.19, -0.365), (0.85, 0.135, -0.415), (1.03, 0.09, -0.41), (1.12, 0.03, -0.4)]), (0.03, 0.036, 0.036, 0.036)), 0.06)  # la lèvre du bas
    d = smin(d, cap(q, (0.4, 0, -0.29), (1.08, 0, -0.355), 0.19, 0.125), 0.05)  # plein entre les deux : la bouche est une fente, pas un creux
    # Arcade : du coin de l'œil vers l'oreille, le bout du dedans un peu relevé, ce qui adoucit le regard.
    d = smin(d, chain(m, np.array([(0.47, 0.205, 0.215), (0.39, 0.262, 0.262), (0.25, 0.318, 0.272), (0.1, 0.352, 0.235)]), (0.012, 0.03, 0.034, 0.02)), 0.18)
    # Pommette : une arête douce sous l'œil, qui va mourir vers l'oreille.
    d = smin(d, chain(m, np.array([(0.5, 0.235, -0.07), (0.32, 0.345, -0.095), (0.1, 0.405, -0.065), (-0.12, 0.41, 0.0)]), (0.03, 0.045, 0.045, 0.03)), 0.13)
    # Creux : devant l'œil le long du museau, sous la pommette, à la tempe, entre les arcades.
    d = smax(d, -egg(m, (0.68, 0.3, -0.055), (0.2, 0.085, 0.085), tilted(-12, -12)), 0.12)
    d = smax(d, -egg(m, (0.36, 0.44, -0.27), (0.24, 0.085, 0.075), tilted(-16, -4)), 0.14)
    d = smax(d, -egg(m, (0.03, 0.5, 0.17), (0.17, 0.085, 0.085)), 0.12)
    d = d + 0.012 * np.exp(-((y / 0.07) ** 2)) * smooth(0.2, 0.34, x) * smooth(0.66, 0.5, x) * (z > 0)
    return d


def nose(q):
    """La truffe, moulée dans le museau : large en haut, une gouttière au milieu, deux narines en virgule."""
    m = q - NOSE
    m[:, 1] = np.abs(m[:, 1])
    d = smin(egg(m, (-0.02, 0, 0.012), (0.085, 0.1, 0.064)), egg(m, (-0.018, 0.064, 0.012), (0.066, 0.058, 0.05)), 0.03)
    d = smin(d, egg(m, (-0.02, 0, -0.055), (0.062, 0.05, 0.045)), 0.04)
    return d


def nostrils(q):
    m = q - NOSE
    m[:, 1] = np.abs(m[:, 1])
    hole = chain(m, np.array([(0.078, 0.045, -0.004), (0.064, 0.078, 0.004), (0.02, 0.118, 0.022), (-0.03, 0.128, 0.03)]), (0.024, 0.03, 0.02, 0.008))
    return hole


def head(q, eyes=True):
    """Toute la tête, distances dans son repère."""
    m = q * [1, 1, 1]
    m[:, 1] = np.abs(m[:, 1])
    x, y, z = m.T
    d = smin(flesh(q), nose(q), 0.035)
    d = smax(d, -nostrils(q), 0.01)
    # La gouttière sous la truffe, jusqu'à la lèvre.
    low = lip_z(np.full(len(q), 1.25))
    d = d + 0.016 * np.exp(-((y / 0.013) ** 2)) * smooth(1.08, 1.16, x) * smooth(low - 0.01, low + 0.02, z) * smooth(0.02, -0.02, z - NOSE[2])
    # Les lèvres : un sillon net, la lèvre du haut roule dessus, celle du bas est un peu rentrée.
    up = z - lip_z(x)
    on = smooth(0.5, 0.62, x)
    d = d + on * (0.016 * np.exp(-((up / 0.013) ** 2)) - 0.009 * np.exp(-(((up - 0.036) / 0.028) ** 2)) + 0.004 * np.exp(-(((up + 0.03) / 0.025) ** 2)))
    d = d + 0.014 * np.exp(-(((x - 0.54) / 0.035) ** 2 + ((z + 0.325) / 0.03) ** 2)) * (y > 0.02)  # le pli de la commissure
    return d


def eye_frame(side=1):
    """L'œil d'un côté : centre, rayon, et ses axes (vers l'oreille, vers le haut, vers le dehors)."""
    c, look = np.array(EYE["at"]) * [1, side, 1], unit(np.array(EYE["look"], float) * [1, side, 1])
    up = unit(np.array([0, 0, 1.0]) - look * look[2])
    aside = np.cross(look, up) * -side
    up = unit(up - aside * EYE["tilt"])
    return c, EYE["r"], unit(aside - up * (aside @ up)), up, look


def slot(a, b, inner=INNER, outer=OUTER, high=TOP, low=LOW):
    """L'ouverture en amande, vue de face, en rayons du globe : positif dedans, 0 au bord de la paupière."""
    u = (a - 0.5 * (inner[0] + outer[0])) / (0.5 * (outer[0] - inner[0]))
    bend = np.maximum(1 - u * u, 0)
    corner = inner[1] + (outer[1] - inner[1]) * np.clip(0.5 + 0.5 * u, 0, 1)
    top, bottom = corner + high * bend**0.62 * (1 - 0.1 * u), corner - low * bend**0.7 * (1 - 0.12 * u)
    return np.where(np.abs(u) < 1, np.minimum(top - b, b - bottom), -np.hypot(np.abs(u) - 1, b - corner))


def opening(q):
    """La même amande, un peu plus grande, pour l'œil gauche : 0 où le bord sombre et mouillé de la paupière rejoint la peau. Le coin du dedans s'étire en larmier."""
    c, r, aside, up, look = eye_frame()
    w = (q - c) / r
    return np.where(w @ look > -0.25, slot(w @ aside, w @ up, (-1.24, -0.27), (1.1, 0.08), TOP + 0.13, LOW + 0.13), -1.0)


def globe(q):
    """Où la paupière touche le globe : 0 sur cette ligne."""
    c, r, aside, up, look = eye_frame()
    return np.linalg.norm(q - c, axis=1) / r - 1.0


def lids(d, q):
    """Les paupières autour de chaque œil : un bourrelet qui suit le globe, ouvert en amande, le coin du dedans qui descend vers le museau."""
    e, out = EYE, d
    for side in (1, -1):
        c, r, aside, up, look = eye_frame(side)
        w = (q - c) / r
        far = np.linalg.norm(w, axis=1)
        a, b, f = w @ aside, w @ up, w @ look
        near = far < 3.2
        if not near.any():
            continue
        inside = slot(a, b)
        # Le bourrelet : une coque autour du globe, plus épaisse en haut.
        shell = far - (1.15 + 0.05 * smooth(-0.2, 0.6, b))
        shell = np.maximum(shell, -f - 0.1)
        flesh_ = smin(out / r, shell, 0.34)
        # Le pli au-dessus de la paupière du haut.
        fold = 1.42 + 0.1 * smooth(0.0, 0.9, np.abs(a))
        flesh_ = flesh_ + 0.055 * np.exp(-(((far - fold) / 0.065) ** 2)) * smooth(0.25, 0.6, b) * (f > -0.2)
        # On ouvre : le bord de la paupière est arrondi, et l'on creuse derrière jusqu'au globe.
        open_ = smax(flesh_, smin(inside, f * 2.0 + 0.3, 0.05), 0.07)
        open_ = np.maximum(open_, -(far - 0.9))  # le bord plonge bien derrière le globe
        out = np.where(near, open_ * r, out)
    return out


def distance(S, p):
    """Remplace `evo_look.head_distance` pour cette tête."""
    q = LK.to_head(S, p)
    return lids(head(q), q) * S["s"]


_ordinary = LK.head_distance
LK.HEADS[NAME] = LOOK
LK.head_distance = lambda S, p: distance(S, p) if S["head_kind"] == NAME else _ordinary(S, p)
