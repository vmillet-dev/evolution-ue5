"""One animal in the chosen look (evo_look.py), on the shore of the planet. WHO= a species of evo_animals.SPECIES, OUT=image.png; SHOT=face for its head.
WIDTH, HEIGHT, SAMPLES, STEP set the time it takes. The shore is rive.blend, made by scene_shore.py (PLACE= for another file)."""

import importlib
import os
import sys

sys.path.insert(0, globals().get("HERE") or os.path.dirname(os.path.abspath(__file__)))
import evo_kit as K
import evo_animals as A
import evo_look as L
import evo_stage as T

for module in (K, A, L, T):
    importlib.reload(module)

G = globals()
WHO, CLOSE = G.get("WHO", "soloudor"), G.get("SHOT") == "face"
# How each stands: the head a little towards us. Low animals are shown larger.
POSE = dict(yaw=-0.3, alert=0.35, tail=0.15)
OWN = dict(sinuel=dict(yaw=-0.5, alert=1.0), naloubi=dict(yaw=-0.4, alert=0.6), corallin=dict(yaw=-0.4, alert=0.6), kelbodor=dict(yaw=-0.45, alert=0.5))
ground = T.shore(G.get("PLACE"))
root, facts = L.build(WHO, A.SPECIES[WHO], dict(POSE, **OWN.get(WHO, {})), G.get("STEP", 0.0115), detail=2)
T.show(root, ground, CLOSE, turn=G.get("TURN", -62), wide=G.get("WIDTH", 738), high=G.get("HEIGHT", 600), samples=G.get("SAMPLES", 34), zoom=G.get("ZOOM", 1.0))
if G.get("SAVE"):
    K.save(G["SAVE"])
if G.get("OUT"):
    K.render(G["OUT"])
result = facts
