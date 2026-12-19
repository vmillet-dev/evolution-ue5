# Evolution — 2D reference sheets for modelling the creatures (concept art, not game assets).
#
#   python Tools/Art/Concepts/creature_sheets.py            -> Docs/Art/Creatures/*.svg (+ .png when Chrome or Edge is found)
#
# Every creature is drawn from parameters that mirror the visible genes and modules of the game (Size, Proportions,
# Vision, HeatTolerance ears, Fur / ColdTolerance, Pigment, DroughtTolerance hump, LungCapacity chest, Insectivory
# snout, Granivory beak, Browsing head, Claws, Tail, Membrane, Fins, Shell, Horns, Sensors, Defense plates), so the
# sheets stay consistent with what evolution can produce. Style: simple readable shapes (planet seen from orbit),
# soft shading, believable anatomy, a few details (muzzle, nostrils, pads, markings).

import math, os, shutil, subprocess, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "Docs", "Art", "Creatures")

# ------------------------------------------------------------------------------------------------ colour helpers

def hex2rgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) / 255 for i in (0, 2, 4))

def rgb2hex(c):
    return "#%02x%02x%02x" % tuple(max(0, min(255, int(round(v * 255)))) for v in c)

def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))

WHITE, BLACK = (1, 1, 1), (0, 0, 0)
INK = hex2rgb("#2f3a3a")
BONE = hex2rgb("#e9dfc6")
HORN = hex2rgb("#d8b56a")
SHELL = hex2rgb("#8c7a4e")
PINK = hex2rgb("#e8a3a0")

PALETTE = {
    "Ocre": "#e3a25c", "Sauge": "#9cbf78", "Rose": "#d88f8a", "Ardoise": "#86a7c4",
    "Sable": "#d8bf86", "Lilas": "#a993c7", "Roux": "#c9744a", "Menthe": "#7fc2a8",
}

# ------------------------------------------------------------------------------------------------ SVG document

class Svg:
    def __init__(self, w, h, title):
        self.w, self.h, self.title = w, h, title
        self.defs, self.body, self.grads, self.uid = [], [], {}, 0

    def id(self, prefix):
        self.uid += 1
        return "%s%d" % (prefix, self.uid)

    def grad(self, base, light=0.28, dark=0.30, angle=90):
        key = (rgb2hex(base), light, dark, angle)
        if key in self.grads:
            return self.grads[key]
        gid = self.id("g")
        top, bot = mix(base, WHITE, light), mix(base, BLACK, dark)
        self.defs.append('<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="%s"/><stop offset="0.55" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient>'
                         % (gid, rgb2hex(top), rgb2hex(base), rgb2hex(bot)))
        self.grads[key] = gid
        return gid

    def add(self, s):
        self.body.append(s)

    def text(self, x, y, s, size=22, weight=400, color="#2f3a3a", anchor="start", italic=False):
        style = "font-style:italic;" if italic else ""
        self.add('<text x="%.1f" y="%.1f" font-family="Segoe UI, Arial, sans-serif" font-size="%d" font-weight="%d" fill="%s" text-anchor="%s" style="%s">%s</text>'
                 % (x, y, size, weight, color, anchor, style, s.replace("&", "&amp;")))

    def panel(self, x, y, w, h, label=None, sub=None):
        self.add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" rx="18" fill="#ffffff" fill-opacity="0.72" stroke="#c9d8d4" stroke-width="2"/>' % (x, y, w, h))
        if label:
            self.text(x + 18, y + 34, label, 23, 600)
        if sub:
            self.text(x + 18, y + 60, sub, 17, 400, "#5b6b6a")

    def save(self, path):
        head = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">' % (self.w, self.h, self.w, self.h)
                + '<defs><linearGradient id="bg" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#f3f8f6"/><stop offset="1" stop-color="#e2eeea"/></linearGradient>'
                + "".join(self.defs) + "</defs>"
                + '<rect width="100%" height="100%" fill="url(#bg)"/>')
        with open(path, "w", encoding="utf-8") as f:
            f.write(head + "\n".join(self.body) + "</svg>")

# ------------------------------------------------------------------------------------------------ shapes

def pts(points):
    return " ".join("%.1f,%.1f" % p for p in points)

def smooth_path(points, closed=True):
    """Catmull-Rom through the points, as cubic Beziers."""
    n = len(points)
    if n < 3:
        return "M " + pts(points)
    d = "M %.1f,%.1f " % points[0]
    rng = range(n) if closed else range(n - 1)
    for i in rng:
        p0 = points[(i - 1) % n] if closed or i > 0 else points[i]
        p1, p2 = points[i], points[(i + 1) % n]
        p3 = points[(i + 2) % n] if closed or i + 2 < n else p2
        c1 = (p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6)
        d += "C %.1f,%.1f %.1f,%.1f %.1f,%.1f " % (c1 + c2 + p2)
    return d + ("Z" if closed else "")

def ellipse_points(cx, cy, rx, ry, n=48, bumps=0.0, bump_count=0, squash_front=0.0, rot=0.0):
    out = []
    for i in range(n):
        t = 2 * math.pi * i / n
        r = 1 + bumps * (0.5 + 0.5 * math.cos(t * bump_count)) if bump_count else 1
        x = rx * math.cos(t) * r
        y = ry * math.sin(t) * r * (1 - squash_front * math.cos(t))
        xr = x * math.cos(rot) - y * math.sin(rot)
        yr = x * math.sin(rot) + y * math.cos(rot)
        out.append((cx + xr, cy + yr))
    return out

def tube(path, w0, w1):
    """Closed outline around a polyline, width tapering from w0 to w1 (legs, necks, tails)."""
    left, right = [], []
    n = len(path)
    for i, p in enumerate(path):
        a = path[max(i - 1, 0)]
        b = path[min(i + 1, n - 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        l = math.hypot(dx, dy) or 1
        nx, ny = -dy / l, dx / l
        w = (w0 + (w1 - w0) * i / max(1, n - 1)) / 2
        left.append((p[0] + nx * w, p[1] + ny * w))
        right.append((p[0] - nx * w, p[1] - ny * w))
    return left + right[::-1]

def bezier(p0, p1, p2, n=10):
    return [((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0], (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1]) for t in [i / n for i in range(n + 1)]]

# ------------------------------------------------------------------------------------------------ creature

BASE = dict(kind="herb", color="#e3a25c", pattern="spots", size=1.0, legs=2, leg_len=1.0, eye=1.0, ear=1.0, fur=0.0, pigment=0.0,
            hump=0.0, chest=0.0, snout=0.0, beak=0.0, longhead=0.0, claws=0, tail=1, membrane=0, fins=0, shell=0, horns=0, sensors=0,
            plates=0.0, head_dx=0.0, head_dy=0.0, leg_swing=None, eyes_closed=False, ears_back=False, folded=False, tongue=False)

def creature(**kw):
    c = dict(BASE)
    c.update(kw)
    return c

def body_color(c):
    col = hex2rgb(c["color"])
    if c["fur"] > 0:
        col = mix(col, hex2rgb("#e9ecee"), 0.45 * c["fur"])
    if c["pigment"] > 0:
        col = mix(col, hex2rgb("#3b2a22"), 0.6 * c["pigment"])
    return col

def draw_side(svg, c, gx, gy, s, rot=0.0, flip=False):
    """Side view facing right. (gx, gy): ground point under the body centre; s: pixels per unit (body ~1.2 units)."""
    carn = c["kind"] == "carn"
    size = c["size"]
    s = s * size ** 0.85
    col = body_color(c)
    belly = mix(col, hex2rgb("#fbf3e4"), 0.55)
    dark = mix(col, BLACK, 0.42)
    outline = rgb2hex(mix(col, INK, 0.72))
    sw = max(1.6, 2.6 * s / 160)
    g = svg.grad(col)
    gd = svg.grad(mix(col, BLACK, 0.25))

    LL = (0.34 if carn else 0.29) * c["leg_len"] * (1.0 if not c["folded"] else 0.25)
    T = (0.10 if not carn else 0.085) * (1 + 0.25 * (size - 1))
    rx = (0.66 if carn else 0.56) * (1 + 0.06 * c["chest"])
    ry = (0.29 if carn else 0.35) * (1 + 0.10 * c["fur"])
    yb = LL + 0.05
    cy = yb + ry
    def P(x, y):
        return (gx + (x if not flip else -x) * s, gy - y * s)

    joints = {}
    # Contact shadow (stays on the ground whatever the pose).
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="#1c3333" fill-opacity="0.16"/>' % (gx, gy + 2, rx * s * (1.15 if not rot else 0.6), 0.07 * s))
    tf = 'transform="rotate(%.1f %.1f %.1f)"' % (rot, gx, gy - cy * s) if rot else ""
    svg.add('<g %s>' % tf)

    n = max(1, c["legs"])
    xs = {1: [-0.12], 2: [-0.34, 0.30], 3: [-0.38, -0.04, 0.30]}[min(3, n)]
    swing = c["leg_swing"] or [0] * (len(xs) * 2)

    def leg(x, near, k):
        a = math.radians(swing[k % len(swing)])
        top = (x, yb + 0.10)
        hind = x < 0
        knee = (x + (-0.05 if hind else 0.03) + math.sin(a) * LL * 0.45, yb - LL * 0.45)
        foot = (x + math.sin(a) * LL * 0.9 + (0.02 if hind else 0.0), max(0.0, yb - LL - 0.05 + (1 - math.cos(a)) * LL * 0.6))
        if c["folded"]:
            knee = (x + 0.10, 0.06)
            foot = (x + 0.20, 0.03)
        if not near:
            top, knee, foot = (top[0], top[1] + 0.02), (knee[0], knee[1] + 0.02), (foot[0], foot[1] + 0.012)
        path = [P(*top), P(*knee), P(*foot)]
        col_leg = col if near else mix(col, BLACK, 0.3)
        gg = svg.grad(col_leg)
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f" stroke-linejoin="round"/>'
                % (smooth_path(tube(path, T * s * 1.3, T * s * 0.8)), gg, outline, sw))
        if near:
            # Haunch on the hind leg, shoulder on the front one: muscles read through the skin.
            mx_, my_ = P(x + (-0.02 if hind else 0.01), yb + 0.09)
            if hind:
                svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="url(#%s)" stroke="%s" stroke-width="%.1f" stroke-opacity="0.22"/>'
                    % (mx_, my_ + T * s * 0.25, T * s * 0.9, T * s * 0.8, gg, outline, sw * 0.7))
            kx, ky = P(*knee)
            svg.add('<path d="M %.1f,%.1f q %.1f,%.1f %.1f,%.1f" fill="none" stroke="%s" stroke-opacity="0.45" stroke-width="%.1f" stroke-linecap="round"/>'
                    % (kx - T * s * 0.3, ky - T * s * 0.1, T * s * 0.3, T * s * 0.25, T * s * 0.6, 0, outline, sw * 0.8))
            joints["hanche" if hind else "épaule"] = P(x + (-0.02 if hind else 0.01), yb + 0.09)
            joints["jarret" if hind else "genou"] = P(*knee)
        fx, fy = P(*foot)
        paw = mix(col_leg, hex2rgb("#4a3a30"), 0.55)
        fdx = 0.02 * s if not flip else -0.02 * s
        svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="%s" stroke="%s" stroke-width="%.1f"/>' % (fx + fdx, fy - 0.01 * s, T * s * 0.66, T * s * 0.38, rgb2hex(paw), outline, sw * 0.8))
        if near:
            for i in (-1, 0, 1):
                tx_ = fx + fdx + (T * s * 0.25 * i) + T * s * 0.2
                svg.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-opacity="0.6" stroke-width="%.1f"/>' % (tx_, fy - T * s * 0.3, tx_ + T * s * 0.08, fy + T * s * 0.05, outline, sw * 0.6))
        if near and c["claws"] and not hind:
            dirx = 1 if not flip else -1
            for i in range(3):
                L = (0.06 + 0.05 * c["claws"]) * s
                bx, by = fx + fdx + dirx * (T * s * 0.35 + i * 0.02 * s), fy - 0.02 * s
                claw = [(bx, by - 0.012 * s), (bx + dirx * L * 0.8, by - L * 0.05), (bx + dirx * L, by + L * 0.42), (bx + dirx * L * 0.3, by + 0.012 * s)]
                svg.add('<path d="%s" fill="#d9c9a3" stroke="#6b5a40" stroke-width="%.1f"/>' % (smooth_path(claw), sw * 0.8))

    # Far legs.
    for k, x in enumerate(xs):
        leg(x + 0.075, False, k * 2 + 1)

    # Tail (behind the body).
    tl = 0.18 + 0.22 * c["tail"] if not carn else 0.55
    base = (-rx * 0.92, cy + ry * 0.15)
    if c["tail"] >= 2 and not carn:
        # Prehensile tail: a long arc ending in a curl.
        tp = bezier(base, (base[0] - tl * 0.45, base[1] + tl * 0.7), (base[0] - tl * 0.85, base[1] + tl * 0.25), 10)
        ex0, ey0 = tp[-1]
        rr = 0.085
        cxr, cyr = ex0 + rr * 0.2, ey0 - rr
        for i in range(1, 14):
            a = math.pi * 0.9 - i * 0.42
            r2 = rr * (1 - i * 0.04)
            tp.append((cxr + math.cos(a) * r2 - rr * 0.2, cyr + math.sin(a) * r2 + rr * 0.15))
    else:
        tp = bezier(base, (base[0] - tl * 0.6, base[1] + tl * (0.55 if not carn else 0.1)), (base[0] - tl, base[1] + tl * (0.25 if not carn else -0.15)), 12)
    tw = (0.10 if not carn else 0.09) * (1 + 0.6 * c["fur"])
    joints["base queue"] = P(*base)
    if c["tail"] or carn:
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(tube([P(*p) for p in tp], tw * s, 0.025 * s)), g, outline, sw))
        if c["fins"] >= 2:
            ex, ey = P(*tp[-1])
            d = -1 if not flip else 1
            fl = [(ex + 0.02 * s * -d, ey), (ex + d * 0.06 * s, ey - 0.13 * s), (ex + d * 0.09 * s, ey - 0.11 * s), (ex + d * 0.05 * s, ey), (ex + d * 0.09 * s, ey + 0.11 * s), (ex + d * 0.06 * s, ey + 0.13 * s)]
            svg.add('<path d="%s" fill="%s" fill-opacity="0.9" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(fl), rgb2hex(mix(col, hex2rgb("#6fb6c8"), 0.4)), outline, sw))

    # Body.
    bump = 0.035 * c["fur"]
    bp = ellipse_points(0, cy, rx, ry, 64, bump, 26 if c["fur"] else 0, 0.06)
    if c["chest"]:
        bp = [(x, y - (0.07 * c["chest"] * math.exp(-((x - rx * 0.45) / (rx * 0.35)) ** 2) if y < cy else 0)) for (x, y) in bp]
    body_d = smooth_path([P(*p) for p in bp])
    clip = svg.id("clip")
    svg.defs.append('<clipPath id="%s"><path d="%s"/></clipPath>' % (clip, body_d))
    svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (body_d, g, outline, sw))
    # Belly and markings, clipped to the body.
    svg.add('<g clip-path="url(#%s)">' % clip)
    bx, by = P(0.05, cy - ry * 0.85)
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="%s" fill-opacity="0.9"/>' % (bx, by, rx * s * 0.85, ry * s * 0.55, rgb2hex(belly)))
    mark = rgb2hex(mix(col, hex2rgb("#5a3a26"), 0.45))
    if c["pattern"] == "spots":
        for (mx, my, mr) in [(-0.30, 0.78, 0.07), (-0.12, 0.86, 0.055), (0.06, 0.82, 0.06), (-0.42, 0.55, 0.05), (0.2, 0.72, 0.045), (-0.22, 0.62, 0.04)]:
            px, py = P(mx * rx / 0.56, cy + (my - 0.5) * ry * 1.6)
            svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="%s" fill-opacity="0.55"/>' % (px, py, mr * s, mr * s * 0.8, mark))
    elif c["pattern"] == "stripes":
        for i in range(6):
            x0 = -rx * 0.75 + i * rx * 0.28
            a, b2, d2 = P(x0, cy + ry * 1.1), P(x0 + 0.05, cy + ry * 0.55), P(x0 + 0.02, cy + ry * 0.05)
            svg.add('<path d="M %.1f,%.1f Q %.1f,%.1f %.1f,%.1f" fill="none" stroke="%s" stroke-opacity="0.38" stroke-width="%.1f" stroke-linecap="round"/>' % (a[0], a[1], b2[0], b2[1], d2[0], d2[1], mark, 0.055 * s))
    # Soft highlight on the back.
    hx_, hy_ = P(-0.05, cy + ry * 0.62)
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="#ffffff" fill-opacity="0.18"/>' % (hx_, hy_, rx * s * 0.6, ry * s * 0.22))
    svg.add('</g>')

    # Hump (water storage).
    if c["hump"] > 0:
        hp = ellipse_points(-0.12, cy + ry * 0.78, 0.24 * c["hump"] + 0.05, 0.17 * c["hump"] + 0.04, 40)
        hp = [p for p in hp]
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in hp]), g, outline, sw))
    # Shell.
    if c["shell"]:
        lvl = c["shell"]
        srx, sry = rx * (0.95 + 0.08 * lvl), ry * (0.75 + 0.2 * lvl)
        sc = (-0.04, cy + ry * 0.1)
        sp = [(sc[0] + srx * math.cos(t), sc[1] + sry * math.sin(t)) for t in [math.pi * i / 30 for i in range(31)]]
        sp += [(sc[0] - srx * 0.98, sc[1] - 0.03), (sc[0] + srx * 0.98, sc[1] - 0.03)][::-1]
        shell_col = mix(SHELL, col, 0.2)
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in sp]), svg.grad(shell_col, 0.35, 0.35), rgb2hex(mix(shell_col, INK, 0.7)), sw * 1.2))
        # Scutes.
        for row, (yy, cnt) in enumerate([(0.55, 3), (0.22, 4)]):
            for i in range(cnt):
                t = (i + 0.5) / cnt
                xx = sc[0] - srx * 0.8 + t * srx * 1.6
                y0 = sc[1] + sry * yy * (1 - (2 * t - 1) ** 2 * 0.3)
                hexp = [P(xx + 0.09 * math.cos(a) * srx / 0.6, y0 + 0.065 * math.sin(a) * sry / 0.4) for a in [math.pi / 3 * k for k in range(6)]]
                svg.add('<polygon points="%s" fill="%s" fill-opacity="0.55" stroke="%s" stroke-width="%.1f"/>' % (pts(hexp), rgb2hex(mix(shell_col, WHITE, 0.25)), rgb2hex(mix(shell_col, INK, 0.6)), sw * 0.7))
    # Dorsal plates (toughness).
    if c["plates"] > 0:
        for i in range(6):
            t = i / 5
            x = -rx * 0.7 + t * rx * 1.25
            y = cy + ry * math.sqrt(max(0.0, 1 - (x / rx) ** 2)) - 0.02
            h = (0.07 + 0.09 * c["plates"]) * (1 - abs(t - 0.45) * 0.9)
            a, b2, d2 = P(x - 0.05, y), P(x + 0.005, y + h), P(x + 0.06, y)
            svg.add('<path d="M %.1f,%.1f Q %.1f,%.1f %.1f,%.1f Q %.1f,%.1f %.1f,%.1f Z" fill="%s" stroke="%s" stroke-width="%.1f"/>'
                    % (a[0], a[1], b2[0] - 0.03 * s, b2[1], b2[0], b2[1], b2[0] + 0.03 * s, b2[1] + 0.02 * s, d2[0], d2[1], rgb2hex(BONE), rgb2hex(mix(BONE, INK, 0.6)), sw))
    # Fins on the flank.
    if c["fins"]:
        L = 0.22 + 0.12 * c["fins"]
        f0 = P(0.12, cy - ry * 0.15)
        f1 = P(0.12 - L, cy - ry * 0.75)
        f2 = P(0.0 - L * 0.4, cy - ry * 0.05)
        fc = rgb2hex(mix(col, hex2rgb("#5fb0c4"), 0.35))
        svg.add('<path d="M %.1f,%.1f Q %.1f,%.1f %.1f,%.1f Q %.1f,%.1f %.1f,%.1f Z" fill="%s" fill-opacity="0.85" stroke="%s" stroke-width="%.1f"/>'
                % (f0[0], f0[1], f1[0] + 0.1 * s, f1[1] - 0.05 * s, f1[0], f1[1], f2[0], f2[1] - 0.03 * s, f0[0], f0[1], fc, outline, sw))
        for k in range(4):
            t = (k + 1) / 5
            a = P(0.12 - 0.02, cy - ry * 0.18)
            b2 = (f1[0] * (1 - t) + f2[0] * t, f1[1] * (1 - t) + f2[1] * t)
            svg.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-opacity="0.5" stroke-width="%.1f"/>' % (a[0], a[1], b2[0], b2[1], outline, sw * 0.6))
        if c["fins"] >= 2:
            d0, d1, d2 = P(-0.15, cy + ry * 0.92), P(-0.3, cy + ry * 1.5), P(-0.42, cy + ry * 0.8)
            svg.add('<path d="M %.1f,%.1f Q %.1f,%.1f %.1f,%.1f Z" fill="%s" fill-opacity="0.85" stroke="%s" stroke-width="%.1f"/>' % (d0[0], d0[1], d1[0], d1[1], d2[0], d2[1], fc, outline, sw))

    # Near legs.
    for k, x in enumerate(xs):
        leg(x, True, k * 2)

    # Gliding membrane (near side, between the limbs).
    if c["membrane"]:
        lvl = c["membrane"]
        xf, xb = xs[-1], xs[0]
        drop = LL * (0.25 + 0.22 * lvl)
        sag = 0.03 * lvl
        mp = [P(xf + 0.01, yb + 0.14), P(xf + 0.02, yb + 0.1 - drop * 0.95)]
        for i in range(1, 8):
            t = i / 8
            x = xf + (xb - xf) * t
            mp.append(P(x, yb + 0.1 - drop - sag * math.sin(math.pi * t) + 0.012 * math.sin(t * math.pi * 6)))
        mp += [P(xb - 0.01, yb + 0.1 - drop * 0.95), P(xb - 0.01, yb + 0.14)]
        for i in range(1, 6):
            t = i / 6
            x = xb + (xf - xb) * t
            mp.append(P(x, cy - ry * math.sqrt(max(0.0, 1 - (x / rx) ** 2)) + 0.03))
        mc = mix(col, hex2rgb("#7b5a48"), 0.3)
        svg.add('<path d="%s" fill="%s" fill-opacity="0.72" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(mp), rgb2hex(mc), outline, sw))
        for i in range(1, 4):
            t = i / 4
            a = P(xf + (xb - xf) * t, yb + 0.14)
            b2 = P(xf + (xb - xf) * t, yb + 0.1 - drop * 0.95)
            svg.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-opacity="0.35" stroke-width="%.1f"/>' % (a[0], a[1], b2[0], b2[1], outline, sw * 0.7))

    # Neck and head.
    hrx = (0.27 if not carn else 0.33) * (1 + 0.38 * c["longhead"])
    hry = 0.24 if not carn else 0.22
    hx = rx * (0.95 if not carn else 1.0) + 0.06 * c["longhead"] + c["head_dx"]
    hy = cy + ry * (0.5 if not carn else 0.35) + 0.08 * c["longhead"] + c["head_dy"]
    neck = [P(rx * 0.55, cy + ry * 0.55), P(hx - hrx * 0.4, hy + hry * 0.45), P(hx - hrx * 0.2, hy - hry * 0.6), P(rx * 0.75, cy - ry * 0.2)]
    svg.add('<path d="%s" fill="url(#%s)" stroke="none"/>' % (smooth_path(neck), g))
    joints["nuque"] = P(hx - hrx * 0.45, hy + hry * 0.05)

    # Far ear.
    def ear(near):
        size_e = c["ear"]
        L = (0.15 if not carn else 0.13) * size_e ** 0.85
        W = (0.075 if not carn else 0.07) * size_e ** 0.6
        ang = math.radians(115 if not c["ears_back"] else 160) if not carn else math.radians(100)
        bxe, bye = hx - hrx * (0.25 if near else 0.05), hy + hry * 0.78
        tip = (bxe + math.cos(ang) * L, bye + math.sin(ang) * L)
        nrm = (-math.sin(ang), math.cos(ang))
        shape = [P(bxe - nrm[0] * W * 0.5, bye - nrm[1] * W * 0.5), P(bxe + math.cos(ang) * L * 0.55 - nrm[0] * W * 0.7, bye + math.sin(ang) * L * 0.55 - nrm[1] * W * 0.7),
                 P(*tip), P(bxe + math.cos(ang) * L * 0.55 + nrm[0] * W * 0.7, bye + math.sin(ang) * L * 0.55 + nrm[1] * W * 0.7), P(bxe + nrm[0] * W * 0.5, bye + nrm[1] * W * 0.5)]
        ec = col if near else mix(col, BLACK, 0.25)
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(shape), svg.grad(ec), outline, sw))
        if near:
            inner = [P(bxe + math.cos(ang) * L * 0.18, bye + math.sin(ang) * L * 0.18), P(bxe + math.cos(ang) * L * 0.55 - nrm[0] * W * 0.35, bye + math.sin(ang) * L * 0.55 - nrm[1] * W * 0.35),
                     P(bxe + math.cos(ang) * L * 0.85, bye + math.sin(ang) * L * 0.85), P(bxe + math.cos(ang) * L * 0.55 + nrm[0] * W * 0.35, bye + math.sin(ang) * L * 0.55 + nrm[1] * W * 0.35)]
            svg.add('<path d="%s" fill="%s" fill-opacity="0.8"/>' % (smooth_path(inner), rgb2hex(PINK)))
    ear(False)
    # Head shape (carnivores: a longer muzzle and a jaw).
    hp = ellipse_points(hx, hy, hrx, hry, 48, 0.02 * c["fur"], 18 if c["fur"] else 0, -0.12 if not carn else -0.2)
    svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in hp]), g, outline, sw))
    mx, my = hx + hrx * 0.72, hy - hry * 0.3
    if carn:
        mx, my = hx + hrx * 0.8, hy - hry * 0.32
    muz = rgb2hex(mix(belly, col, 0.2))
    muzzle = ellipse_points(mx, my, (0.13 if carn else 0.1), (0.085 if carn else 0.075), 32, squash_front=0.15)
    svg.add('<path d="%s" fill="%s" stroke="%s" stroke-width="%.1f" stroke-opacity="0.7"/>' % (smooth_path([P(*p) for p in muzzle]), muz, outline, sw * 0.7))
    joints["mâchoire"] = P(mx - 0.06, my - 0.04)
    nose = P(mx + (0.1 if carn else 0.075), my + 0.02)
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="#3a2b2b"/>' % (nose[0], nose[1], 0.03 * s, 0.022 * s))
    mouth0, mouth1 = P(mx + 0.02, my - 0.06), P(mx + 0.1, my - 0.03)
    svg.add('<path d="M %.1f,%.1f Q %.1f,%.1f %.1f,%.1f" fill="none" stroke="#4a3434" stroke-width="%.1f" stroke-linecap="round"/>' % (mouth0[0], mouth0[1], (mouth0[0] + mouth1[0]) / 2, mouth0[1] + 0.03 * s, mouth1[0], mouth1[1], sw * 0.9))
    if carn:
        for i in range(3):
            tx, ty = P(mx + 0.02 + i * 0.03, my - 0.045)
            svg.add('<path d="M %.1f,%.1f l %.1f,%.1f l %.1f,%.1f z" fill="#fbf7ee" stroke="#8a7a6a" stroke-width="1"/>' % (tx, ty, 0.012 * s, 0.035 * s, 0.012 * s, -0.035 * s))
    # Cheek.
    ck = P(hx + hrx * 0.25, hy - hry * 0.35)
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="%s" fill-opacity="0.35"/>' % (ck[0], ck[1], 0.06 * s, 0.035 * s, rgb2hex(PINK)))
    # Snout (insects) and beak (seeds).
    if c["snout"] > 0:
        L = 0.12 + 0.22 * c["snout"]
        sp = [(mx + 0.06, my), (mx + 0.06 + L * 0.6, my - L * 0.18), (mx + 0.06 + L, my - L * 0.32)]
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(tube([P(*p) for p in sp], 0.075 * s, 0.035 * s)), svg.grad(muz and mix(belly, col, 0.3)), outline, sw))
        if c["tongue"]:
            tp0 = P(*sp[-1])
            svg.add('<path d="M %.1f,%.1f q %.1f,%.1f %.1f,%.1f" fill="none" stroke="#d9707a" stroke-width="%.1f" stroke-linecap="round"/>' % (tp0[0], tp0[1], 0.06 * s, 0.02 * s, 0.1 * s, 0.07 * s, sw * 1.2))
    if c["beak"] > 0:
        L = 0.12 + 0.1 * c["beak"]
        b0, b1, b2 = P(mx - 0.02, my + 0.07), P(mx + L + 0.06, my - 0.04 - 0.04 * c["beak"]), P(mx - 0.02, my - 0.1)
        svg.add('<path d="M %.1f,%.1f Q %.1f,%.1f %.1f,%.1f Q %.1f,%.1f %.1f,%.1f Z" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>'
                % (b0[0], b0[1], b1[0] - 0.05 * s, b1[1] - 0.06 * s, b1[0], b1[1], b1[0] - 0.08 * s, b1[1] + 0.03 * s, b2[0], b2[1], svg.grad(HORN, 0.35, 0.3), rgb2hex(mix(HORN, INK, 0.6)), sw))
        seam0, seam1 = P(mx, my - 0.02), P(mx + L * 0.8, my - 0.05)
        svg.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="%.1f"/>' % (seam0[0], seam0[1], seam1[0], seam1[1], rgb2hex(mix(HORN, INK, 0.5)), sw * 0.7))
    # Eye.
    er = (0.055 if not carn else 0.048) * c["eye"] ** 0.9
    ex, ey = P(hx + hrx * (0.28 if not carn else 0.42), hy + hry * 0.18)
    if c["eyes_closed"]:
        svg.add('<path d="M %.1f,%.1f q %.1f,%.1f %.1f,0" fill="none" stroke="#3a2b2b" stroke-width="%.1f" stroke-linecap="round"/>' % (ex - er * s, ey, er * s, er * s * 0.8, 2 * er * s, sw * 1.1))
    else:
        svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#fbfaf5" stroke="%s" stroke-width="%.1f"/>' % (ex, ey, er * s, outline, sw * 0.8))
        iris = "#5b3d22" if not carn else "#c98c1e"
        svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="%s"/>' % (ex + er * s * 0.22, ey, er * s * 0.72, iris))
        if carn:
            svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="#151010"/>' % (ex + er * s * 0.25, ey, er * s * 0.18, er * s * 0.55))
        else:
            svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#151010"/>' % (ex + er * s * 0.28, ey, er * s * 0.42))
        svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#ffffff"/>' % (ex + er * s * 0.42, ey - er * s * 0.32, er * s * 0.2))
        # Upper eyelid.
        svg.add('<path d="M %.1f,%.1f q %.1f,%.1f %.1f,%.1f" fill="none" stroke="%s" stroke-width="%.1f" stroke-linecap="round"/>'
                % (ex - er * s * 1.05, ey - er * s * 0.15, er * s, -er * s * 1.25, er * s * 2.1, er * s * 0.1, outline, sw * 1.1))
    # Near ear, horns, sensors.
    ear(True)
    if c["horns"]:
        lvl = c["horns"]
        L = 0.10 + 0.08 * lvl
        h0 = (hx + hrx * 0.22, hy + hry * 0.88)
        hp_ = bezier(h0, (h0[0] - 0.04, h0[1] + L * 0.8), (h0[0] + L * (0.35 + 0.25 * lvl), h0[1] + L * (0.6 + 0.1 * lvl)), 10)
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(tube([P(*p) for p in hp_], 0.075 * s, 0.012 * s)), svg.grad(BONE, 0.2, 0.35), rgb2hex(mix(BONE, INK, 0.6)), sw))
        for i in range(1, 4):
            q = P(*hp_[i * 2])
            svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="none" stroke="%s" stroke-opacity="0.5" stroke-width="1"/>' % (q[0], q[1], 0.02 * s * (1 - i * 0.2), rgb2hex(mix(BONE, INK, 0.5))))
    if c["sensors"]:
        for k in range(2):
            a0 = (hx + hrx * (0.15 + 0.1 * k), hy + hry * 0.9)
            ap = bezier(a0, (a0[0] + 0.04, a0[1] + 0.2), (a0[0] + 0.14 + 0.03 * k, a0[1] + 0.26 - 0.03 * k), 8)
            svg.add('<path d="M %s" fill="none" stroke="%s" stroke-width="%.1f" stroke-linecap="round"/>' % (" L ".join("%.1f,%.1f" % P(*p) for p in ap), rgb2hex(dark), sw * 1.2))
            tx, ty = P(*ap[-1])
            svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#f2c94c" stroke="%s" stroke-width="1"/>' % (tx, ty, 0.025 * s, outline))
    svg.add('</g>')
    return joints


def draw_front(svg, c, gx, gy, s):
    """Front view: proportions in width (legs apart, ears, horns, shell)."""
    size = c["size"]
    s = s * size ** 0.85
    carn = c["kind"] == "carn"
    col = body_color(c)
    belly = mix(col, hex2rgb("#fbf3e4"), 0.55)
    outline = rgb2hex(mix(col, INK, 0.72))
    sw = max(1.6, 2.6 * s / 160)
    g = svg.grad(col)
    LL = (0.34 if carn else 0.29) * c["leg_len"]
    yb = LL + 0.05
    bw = (0.30 if carn else 0.37) * (1 + 0.1 * c["fur"] + 0.1 * c["chest"])
    bh = (0.29 if carn else 0.35) * (1 + 0.1 * c["fur"])
    cy = yb + bh
    P = lambda x, y: (gx + x * s, gy - y * s)
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="#1c3333" fill-opacity="0.16"/>' % (gx, gy + 2, bw * s * 1.3, 0.06 * s))
    T = 0.10 * (1 + 0.25 * (size - 1))
    for side in (-1, 1):
        x = side * bw * 0.55
        path = [P(x, yb + 0.1), P(x + side * 0.01, yb - LL * 0.5), P(x, 0.02)]
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(tube(path, T * s * 1.3, T * s * 0.85)), g, outline, sw))
        fx, fy = P(x, 0.02)
        svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="#5a463a" stroke="%s" stroke-width="%.1f"/>' % (fx, fy, T * s * 0.6, T * s * 0.3, outline, sw * 0.8))
    if c["membrane"]:
        lvl = c["membrane"]
        for side in (-1, 1):
            mp = [P(side * bw * 0.8, cy), P(side * (bw + 0.1 * lvl), cy - bh * 0.4), P(side * bw * 0.62, yb - LL * (0.2 + 0.2 * lvl)), P(side * bw * 0.5, cy - bh * 0.6)]
            svg.add('<path d="%s" fill="%s" fill-opacity="0.8" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(mp), rgb2hex(mix(col, hex2rgb("#7b5a48"), 0.35)), outline, sw))
    bp = ellipse_points(0, cy, bw, bh, 48, 0.035 * c["fur"], 22 if c["fur"] else 0)
    svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in bp]), g, outline, sw))
    bx, by = P(0, cy - bh * 0.35)
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="%s"/>' % (bx, by, bw * s * 0.55, bh * s * 0.55, rgb2hex(belly)))
    if c["hump"]:
        hx_, hy_ = P(0, cy + bh * 0.95)
        svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (hx_, hy_, 0.16 * s * c["hump"] + 0.04 * s, 0.12 * s * c["hump"] + 0.03 * s, g, outline, sw))
    if c["shell"]:
        sp = ellipse_points(0, cy + bh * 0.25, bw * (1.05 + 0.05 * c["shell"]), bh * (0.8 + 0.15 * c["shell"]), 40)
        sp = [p for p in sp if p[1] >= cy - 0.02]
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in sp]), svg.grad(mix(SHELL, col, 0.2), 0.35, 0.35), outline, sw * 1.2))
    # Head.
    hr = (0.25 if not carn else 0.26)
    hy = cy + bh * 0.75
    for side in (-1, 1):
        L = 0.15 * c["ear"] ** 0.85
        W = 0.075 * c["ear"] ** 0.6
        b0 = (side * hr * 0.6, hy + hr * 0.6)
        tip = (b0[0] + side * L * 0.75, b0[1] + L * 0.7)
        shape = [P(b0[0] - side * W * 0.4, b0[1] + W * 0.4), P(*tip), P(b0[0] + side * W * 0.5, b0[1] - W * 0.4)]
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(shape), g, outline, sw))
        if c["horns"]:
            L2 = 0.10 + 0.08 * c["horns"]
            h0 = (side * hr * 0.35, hy + hr * 0.85)
            hp_ = bezier(h0, (h0[0] + side * L2 * 0.6, h0[1] + L2 * 0.6), (h0[0] + side * L2 * 0.4, h0[1] + L2 * 1.1), 8)
            svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(tube([P(*p) for p in hp_], 0.07 * s, 0.012 * s)), svg.grad(BONE, 0.2, 0.35), rgb2hex(mix(BONE, INK, 0.6)), sw))
    hp = ellipse_points(0, hy, hr, hr * 0.92, 40, 0.02 * c["fur"], 16 if c["fur"] else 0)
    svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in hp]), g, outline, sw))
    mx, my = P(0, hy - hr * 0.42)
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="%s" stroke="%s" stroke-width="%.1f"/>' % (mx, my, 0.13 * s, 0.09 * s, rgb2hex(mix(belly, col, 0.15)), outline, sw * 0.8))
    svg.add('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="#3a2b2b"/>' % (mx, my - 0.03 * s, 0.035 * s, 0.022 * s))
    if c["beak"]:
        svg.add('<path d="M %.1f,%.1f l %.1f,%.1f l %.1f,%.1f z" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (mx - 0.07 * s, my - 0.03 * s, 0.07 * s, 0.12 * s, 0.07 * s, -0.12 * s, svg.grad(HORN, 0.35, 0.3), outline, sw))
    er = 0.05 * c["eye"] ** 0.9
    for side in (-1, 1):
        ex, ey = P(side * hr * (0.42 if not carn else 0.32), hy + hr * 0.08)
        svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#fbfaf5" stroke="%s" stroke-width="%.1f"/>' % (ex, ey, er * s, outline, sw * 0.8))
        svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#151010"/>' % (ex, ey, er * s * 0.5))
        svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#ffffff"/>' % (ex + er * s * 0.25, ey - er * s * 0.3, er * s * 0.18))


def draw_top(svg, c, cx, cy, s, spread=False):
    """Top view (head to the right). spread: limbs out and membrane taut (glide)."""
    size = c["size"]
    s = s * size ** 0.85
    col = body_color(c)
    outline = rgb2hex(mix(col, INK, 0.72))
    sw = max(1.6, 2.6 * s / 160)
    g = svg.grad(col, 0.2, 0.2)
    rx, ry = 0.56, 0.37 * (1 + 0.1 * c["fur"])
    P = lambda x, y: (cx + x * s, cy - y * s)
    xs = {1: [-0.12], 2: [-0.34, 0.30], 3: [-0.38, -0.04, 0.30]}[min(3, max(1, c["legs"]))]
    limbs = []
    for x in xs:
        for side in (-1, 1):
            if spread:
                tip = (x + (0.26 if x > 0 else -0.26), side * (ry + 0.36))
            else:
                tip = (x + (0.06 if x > 0 else -0.04), side * (ry + 0.08))
            limbs.append((x, side, tip))
    if c["membrane"] and spread:
        lvl = c["membrane"]
        for side in (-1, 1):
            front = [t for (x, sd, t) in limbs if sd == side and x == xs[-1]][0]
            hind = [t for (x, sd, t) in limbs if sd == side and x == xs[0]][0]
            edge = []
            for i in range(9):
                t = i / 8
                ex_ = front[0] + (hind[0] - front[0]) * t
                ey_ = front[1] + (hind[1] - front[1]) * t - side * (0.09 - 0.025 * lvl) * math.sin(math.pi * t)
                edge.append((ex_, ey_ + side * 0.012 * math.sin(t * math.pi * 8)))
            mp = [P(xs[-1], side * ry * 0.6)] + [P(*e) for e in edge] + [P(xs[0], side * ry * 0.6)]
            svg.add('<path d="%s" fill="%s" fill-opacity="0.8" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(mp), rgb2hex(mix(col, hex2rgb("#7b5a48"), 0.3)), outline, sw))
            for t in (0.25, 0.5, 0.75):
                a = P(xs[-1] + (xs[0] - xs[-1]) * t, side * ry * 0.75)
                b = P(front[0] + (hind[0] - front[0]) * t, side * (ry + 0.3))
                svg.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-opacity="0.3" stroke-width="%.1f"/>' % (a[0], a[1], b[0], b[1], outline, sw * 0.7))
    for (x, side, tip) in limbs:
        path = [P(x, side * ry * 0.55), P((x + tip[0]) / 2, (side * ry * 0.55 + tip[1]) / 2), P(*tip)]
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(tube(path, 0.12 * s, 0.085 * s)), g, outline, sw))
        px_, py_ = P(*tip)
        svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#5a463a" stroke="%s" stroke-width="%.1f"/>' % (px_, py_, 0.045 * s, outline, sw * 0.7))
    if c["tail"]:
        tl = 0.18 + 0.22 * c["tail"]
        tp = bezier((-rx * 0.9, 0), (-rx - tl * 0.5, 0.1), (-rx - tl, -0.02), 10)
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path(tube([P(*p) for p in tp], 0.1 * s, 0.03 * s)), g, outline, sw))
    bp = ellipse_points(0, 0, rx, ry, 48, 0.035 * c["fur"], 24 if c["fur"] else 0)
    svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in bp]), g, outline, sw))
    if c["shell"]:
        sp = ellipse_points(-0.03, 0, rx * 0.95, ry * 0.95, 40)
        svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in sp]), svg.grad(mix(SHELL, col, 0.2), 0.3, 0.3), outline, sw))
    hx = rx * 0.95
    for side in (-1, 1):
        L = 0.15 * c["ear"] ** 0.85
        a = P(hx - 0.05, side * 0.15)
        b = P(hx - 0.05 - L * 0.6, side * (0.15 + L * 0.6))
        svg.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="%.1f" stroke-linecap="round"/>' % (a[0], a[1], b[0], b[1], rgb2hex(col), 0.07 * s * c["ear"] ** 0.6))
    hp = ellipse_points(hx + 0.05, 0, 0.27 * (1 + 0.38 * c["longhead"]), 0.22, 36)
    svg.add('<path d="%s" fill="url(#%s)" stroke="%s" stroke-width="%.1f"/>' % (smooth_path([P(*p) for p in hp]), g, outline, sw))
    for side in (-1, 1):
        ex, ey = P(hx + 0.12, side * 0.12)
        svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#151010"/>' % (ex, ey, 0.03 * s * c["eye"] ** 0.9))

# ------------------------------------------------------------------------------------------------ props

def tree(svg, x, gy, h, kind="round"):
    trunk = hex2rgb("#6b4a32")
    leaf = hex2rgb("#4f9a35")
    svg.add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" rx="4" fill="url(#%s)"/>' % (x - h * 0.05, gy - h * 0.55, h * 0.1, h * 0.55, svg.grad(trunk)))
    if kind == "pine":
        for i in range(4):
            w, y0 = h * (0.42 - i * 0.08), gy - h * (0.25 + i * 0.18)
            svg.add('<path d="M %.1f,%.1f L %.1f,%.1f L %.1f,%.1f Z" fill="url(#%s)"/>' % (x - w, y0, x, y0 - h * 0.32, x + w, y0, svg.grad(mix(leaf, BLACK, 0.15))))
    else:
        for (dx, dy, r) in [(0, -0.72, 0.3), (-0.2, -0.6, 0.22), (0.22, -0.62, 0.22), (0.05, -0.9, 0.2)]:
            svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="url(#%s)"/>' % (x + dx * h, gy + dy * h, r * h, svg.grad(leaf)))

def ground(svg, x0, x1, gy, color="#b9d79a"):
    svg.add('<path d="M %.1f,%.1f Q %.1f,%.1f %.1f,%.1f L %.1f,%.1f L %.1f,%.1f Z" fill="%s"/>' % (x0, gy, (x0 + x1) / 2, gy - 6, x1, gy, x1, gy + 30, x0, gy + 30, color))

# ------------------------------------------------------------------------------------------------ sheets

def sheet_base():
    svg = Svg(2400, 1500, "Herbivore de base")
    svg.text(60, 80, "Herbivore fondateur — planche de modélisation", 44, 700)
    svg.text(60, 122, "Formes simples lisibles depuis l'orbite, détails doux de près : museau clair, coussinets, taches dorsales, oreilles en feuille.", 22, 400, "#5b6b6a")
    base = creature(color=PALETTE["Ocre"])
    # Side view with a proportion grid (1 unit = body length / 1.12).
    svg.panel(40, 160, 1360, 820, "Profil (référence principale)", "Grille : 1 carreau = 0,1 unité. Corps 1,12 × 0,70 ; tête 0,54 × 0,48 ; pattes 0,29 (gène Proportions ×1).")
    gx, gy, s = 700, 900, 430
    for i in range(-8, 9):
        x = gx + i * 0.1 * s
        svg.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#cfe0dc" stroke-width="1"/>' % (x, 250, x, gy))
    for j in range(0, 13):
        y = gy - j * 0.1 * s
        if y > 240:
            svg.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#cfe0dc" stroke-width="1"/>' % (gx - 0.85 * s, y, gx + 0.85 * s, y))
    ground(svg, 90, 1350, gy)
    joints = draw_side(svg, base, gx, gy, s)
    # Joints for rigging (taken from the drawing itself).
    for name, (px, py) in joints.items():
        svg.add('<circle cx="%.1f" cy="%.1f" r="9" fill="#ffffff" fill-opacity="0.85" stroke="#d1495b" stroke-width="3"/>' % (px, py))
        svg.add('<rect x="%.1f" y="%.1f" width="%.1f" height="26" rx="6" fill="#ffffff" fill-opacity="0.85"/>' % (px + 12, py - 34, 11 * len(name) + 10))
        svg.text(px + 17, py - 15, name, 18, 600, "#d1495b")
    # Front and top views.
    svg.panel(1420, 160, 440, 520, "Face", "Largeur du corps 0,74 ; pattes écartées")
    ground(svg, 1440, 1840, 630)
    draw_front(svg, base, 1640, 630, 250)
    svg.panel(1880, 160, 480, 520, "Dessus", "Pattes sous le corps, tête dans l'axe")
    draw_top(svg, base, 2100, 440, 205)
    # Palette of lineage hues.
    svg.panel(1420, 700, 940, 280, "Teinte de lignée (une par espèce, héritée)", "La teinte se transmet ; fourrure et pigment la modulent.")
    for i, (name, hexv) in enumerate(PALETTE.items()):
        x, gy2 = 1540 + (i % 4) * 225, 850 + (i // 4) * 112
        draw_side(svg, creature(color=hexv, pattern="spots" if i % 2 == 0 else "stripes"), x, gy2, 62)
        svg.text(x + 80, gy2 - 12, name, 17, 600, "#5b6b6a")
    # Notes.
    svg.panel(40, 1000, 2320, 460, "Notes de modélisation", None)
    notes = [
        "• Silhouette : un œuf horizontal (arrière plus rond), tête ronde posée en avant, cou court ; lisible à 40 px de haut depuis l'orbite.",
        "• Budget conseillé : 1 500 à 3 000 triangles pour le modèle de près (BP_CreatureCloseUp), 300 à 600 pour la version instanciée.",
        "• Pièces séparées pour suivre les modules du jeu : corps, tête, oreilles, yeux + pupilles, pattes (1 à 3 paires), queue, bosse,",
        "  museau (insectes), bec (graines), carapace, plaques, cornes, nageoires, griffes, antennes, membrane de vol plané (3 niveaux).",
        "• Couleurs : une teinte de base par lignée (vertex color ou paramètre), ventre et museau éclaircis de 55 %, marques assombries.",
        "• Ossature : racine au sol, bassin, colonne (2 os), cou, tête, mâchoire, oreilles, queue (3 à 5 os), 4 à 6 pattes à 3 os.",
        "• Animations clés : marche, course, broutage, cueillette debout, escalade, plané, nage, fouissage, sommeil, guet, défense, fuite (planche 05).",
        "• Le gène Taille agrandit tout et épaissit les pattes ; Proportions allonge les pattes ; Vision grossit les yeux jusqu'à ×2.",
    ]
    for i, n in enumerate(notes):
        svg.text(70, 1070 + i * 46, n, 22, 400)
    return svg


TRAITS = [
    ("Taille +", "Size : plus gros, pattes épaisses", dict(size=1.35)),
    ("Taille −", "Size : petit et vif", dict(size=0.72)),
    ("Longues pattes", "Proportions / Speed : foulée longue", dict(leg_len=1.6)),
    ("Grands yeux", "Vision : voit de plus loin", dict(eye=1.9)),
    ("Grandes oreilles", "HeatTolerance : évacue la chaleur", dict(ear=2.6)),
    ("Fourrure épaisse", "ColdTolerance / Fur : pâle et dense", dict(fur=1.0)),
    ("Pelage sombre", "Pigment : absorbe le soleil", dict(pigment=1.0)),
    ("Bosse", "DroughtTolerance : réserve d'eau", dict(hump=1.0)),
    ("Poitrail large", "LungCapacity : air des montagnes", dict(chest=1.0)),
    ("Long museau", "Insectivory : langue collante", dict(snout=1.0, tongue=True)),
    ("Bec", "Granivory : casse les graines", dict(beak=1.0)),
    ("Tête allongée", "Browsing : feuillages des bois", dict(longhead=1.0, head_dy=0.08)),
    ("Plaques dorsales", "Toughness : repousse les prédateurs", dict(plates=1.0)),
    ("Griffes", "Claws : déterre les tubercules", dict(claws=2)),
    ("Queue préhensile", "Tail niv. 2 : aide à grimper", dict(tail=2)),
    ("Antennes", "Sensors : perception", dict(sensors=1)),
]

def sheet_traits():
    svg = Svg(2400, 1640, "Gènes visibles")
    svg.text(60, 80, "Gènes visibles — chaque innovation se voit sur l'animal", 44, 700)
    svg.text(60, 122, "Même fondateur, un seul trait poussé à fond par vignette. Les valeurs intermédiaires interpolent ces formes.", 22, 400, "#5b6b6a")
    cols, w, h = 4, 575, 345
    for i, (name, sub, kw) in enumerate(TRAITS):
        x, y = 40 + (i % cols) * (w + 10), 160 + (i // cols) * (h + 10)
        svg.panel(x, y, w, h, name, sub)
        ground(svg, x + 20, x + w - 20, y + h - 40)
        draw_side(svg, creature(color=PALETTE["Ocre"], **kw), x + w / 2 - 20, y + h - 40, 190 / max(1.0, kw.get("size", 1.0)) ** 0.85)
    return svg


MODULES = [
    ("Pattes (module Legs)", [("1 paire", dict(legs=1)), ("2 paires", dict(legs=2)), ("3 paires", dict(legs=3))]),
    ("Membrane de vol plané", [("niveau 1", dict(membrane=1)), ("niveau 2", dict(membrane=2)), ("niveau 3", dict(membrane=3))]),
    ("Carapace (Shell)", [("aucune", dict()), ("niveau 1", dict(shell=1)), ("niveau 2", dict(shell=2))]),
    ("Cornes (Horns)", [("aucune", dict()), ("niveau 1", dict(horns=1)), ("niveau 2", dict(horns=2))]),
    ("Nageoires (Fins)", [("aucune", dict()), ("niveau 1", dict(fins=1)), ("niveau 2", dict(fins=2))]),
    ("Queue (Tail)", [("courte", dict(tail=0)), ("niveau 1", dict(tail=1)), ("niveau 2", dict(tail=2))]),
]

def sheet_modules():
    svg = Svg(2400, 1660, "Modules")
    svg.text(60, 80, "Modules morphologiques — niveaux discrets (mutations structurelles rares)", 44, 700)
    svg.text(60, 122, "Chaque niveau coûte de l'énergie ; les formes doivent rester lisibles d'un niveau à l'autre (même attache, taille croissante).", 22, 400, "#5b6b6a")
    for r, (title, levels) in enumerate(MODULES):
        y = 160 + r * 248
        svg.panel(40, y, 2320, 236, None)
        svg.text(70, y + 50, title, 26, 700)
        for k, (lab, kw) in enumerate(levels):
            x = 640 + k * 600
            gy = y + 210
            ground(svg, x - 220, x + 220, gy)
            draw_side(svg, creature(color=PALETTE["Sauge"], pattern="stripes", **kw), x - 30 if kw.get("membrane") else x, gy, 165)
            if kw.get("membrane"):
                draw_top(svg, creature(color=PALETTE["Sauge"], **kw), x + 215, y + 125, 62, spread=True)
            svg.text(x - 200, y + 50, lab, 20, 600, "#5b6b6a")
    return svg


def sheet_predator():
    svg = Svg(2400, 1400, "Prédateur")
    svg.text(60, 80, "Prédateur fondateur — planche de modélisation", 44, 700)
    svg.text(60, 122, "Corps long et bas, tête plus grande avec mâchoire et crocs, yeux frontaux à pupille fendue, oreilles pointues, longue queue d'équilibre.", 22, 400, "#5b6b6a")
    carn = creature(kind="carn", color="#b9a37e", pattern="stripes", ear=1.0, leg_len=1.0)
    svg.panel(40, 160, 1360, 760, "Profil", "Corps 1,32 × 0,58 ; tête 0,60 × 0,44 ; pattes 0,34")
    ground(svg, 90, 1350, 860)
    draw_side(svg, carn, 660, 860, 400)
    svg.panel(1420, 160, 440, 520, "Face", "Yeux rapprochés vers l'avant")
    ground(svg, 1440, 1840, 630)
    draw_front(svg, carn, 1640, 630, 255)
    svg.panel(1880, 160, 480, 520, "Variantes de lignée", None)
    for i, hexv in enumerate(["#b9a37e", "#8f8f99", "#c46f4c", "#6e7f5c"]):
        draw_side(svg, creature(kind="carn", color=hexv, pattern="stripes" if i % 2 == 0 else "spots"), 2000 + (i % 2) * 235, 420 + (i // 2) * 220, 90)
    svg.panel(1420, 700, 940, 220, "Évolutions typiques sous pression", "Vitesse (pattes), vision, agressivité ; les proies répondent par vitesse, vision et cornes.")
    for i, kw in enumerate([dict(leg_len=1.5), dict(eye=1.7), dict(size=1.3, fur=0.8)]):
        draw_side(svg, creature(kind="carn", color="#b9a37e", pattern="stripes", **kw), 1600 + i * 300, 895, 90 / max(1.0, kw.get("size", 1.0)) ** 0.85)
    svg.panel(40, 940, 2320, 420, "Notes", None)
    notes = ["• Même logique de pièces que l'herbivore (corps, tête, yeux, oreilles, pattes, queue) pour partager l'ossature et les animations.",
             "• Mâchoire articulée séparée : capture, partage du repas, défense. Crocs visibles bouche fermée (lecture à distance).",
             "• Pelage rayé ou tacheté selon la lignée ; ventre clair ; bout de queue et oreilles plus sombres.",
             "• Poses propres au chasseur : affût (corps bas), poursuite (corps étiré), saut, curée, chasse en meute (planche 05)."]
    for i, n in enumerate(notes):
        svg.text(70, 1010 + i * 50, n, 22, 400)
    return svg


def sheet_poses():
    svg = Svg(2400, 1700, "Poses")
    svg.text(60, 80, "Poses clés pour l'animation", 44, 700)
    svg.text(60, 122, "Comportements que la simulation enregistre déjà (marche, repas, chasse, guet, fuite, défense, escalade, plané, nage, fouissage, sommeil).", 22, 400, "#5b6b6a")
    base = dict(color=PALETTE["Ocre"])
    w, h = 575, 360
    cells = []
    # Walk cycle (4 keys).
    walk = [[35, -30, -30, 35], [10, -10, -10, 10], [-30, 35, 35, -30], [-10, 10, 10, -10]]
    for k, sw_ in enumerate(walk):
        cells.append(("Marche %d/4" % (k + 1), "Diagonales opposées en phase", dict(leg_swing=sw_)))
    cells += [
        ("Course", "Pattes en extension, oreilles couchées", dict(leg_swing=[40, -35, -35, 40], ears_back=True, head_dy=-0.05)),
        ("Broutage", "Tête au sol, bouchées d'herbe", dict(head_dx=0.12, head_dy=-0.42)),
        ("Cueillette", "Debout sur les pattes arrière", "stand"),
        ("Guet (sentinelle)", "Assis droit, oreilles dressées, yeux grands", "sentinel"),
        ("Escalade", "Agrippé au tronc, queue enroulée", "climb"),
        ("Vol plané", "Membres écartés, membrane tendue", "glide"),
        ("Nage", "Corps à fleur d'eau, nageoires", "swim"),
        ("Fouissage", "Griffes dans la terre, mottes projetées", "dig"),
        ("Défense", "Tête basse, cornes en avant", dict(horns=2, head_dx=0.05, head_dy=-0.2, leg_swing=[-10, 10, 10, -10])),
        ("Fuite", "Bond, queue relevée", dict(leg_swing=[55, -50, -50, 55], ears_back=True, head_dy=0.05)),
        ("Sommeil", "Pattes repliées, yeux clos", dict(folded=True, eyes_closed=True, tail=2)),
        ("Mise bas", "Adulte et jeunes (portée)", "young"),
    ]
    for i, (name, sub, kw) in enumerate(cells):
        x, y = 40 + (i % 4) * (w + 10), 160 + (i // 4) * (h + 10)
        svg.panel(x, y, w, h, name, sub)
        gx, gy = x + w / 2, y + h - 45
        if kw == "stand":
            ground(svg, x + 20, x + w - 20, gy)
            tree(svg, gx + 140, gy, 260)
            draw_side(svg, creature(**base, head_dy=0.05), gx - 40, gy - 10, 170, rot=-55)
        elif kw == "sentinel":
            ground(svg, x + 20, x + w - 20, gy)
            draw_side(svg, creature(**base, eye=1.4, folded=True), gx, gy - 30, 170, rot=-62)
        elif kw == "climb":
            svg.add('<rect x="%.1f" y="%.1f" width="70" height="%.1f" rx="12" fill="url(#%s)"/>' % (gx - 20, y + 70, h - 90, svg.grad(hex2rgb("#6b4a32"))))
            draw_side(svg, creature(**base, tail=2, claws=1, leg_swing=[30, -30, -10, 20]), gx - 70, gy - 5, 130, rot=-75)
        elif kw == "glide":
            draw_top(svg, creature(**base, membrane=3, tail=1), gx, y + 215, 150, spread=True)
        elif kw == "swim":
            draw_side(svg, creature(**base, fins=2, leg_swing=[30, -30, -30, 30]), gx, gy + 10, 170)
            svg.add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="#5fb7c4" fill-opacity="0.55"/>' % (x + 2, gy - 75, w - 4, 115))
            svg.add('<path d="M %.1f,%.1f q 30,-10 60,0 t 60,0 t 60,0 t 60,0 t 60,0 t 60,0 t 60,0 t 60,0 t 60,0" fill="none" stroke="#ffffff" stroke-width="3"/>' % (x + 10, gy - 75))
        elif kw == "dig":
            ground(svg, x + 20, x + w - 20, gy, "#c9a77a")
            draw_side(svg, creature(**base, claws=2, head_dy=-0.25, head_dx=0.05, leg_swing=[10, -10, 40, -10]), gx - 30, gy, 170, rot=12)
            for k in range(7):
                svg.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#8a6a48"/>' % (gx + 120 + k * 12, gy - 40 - (k % 3) * 25, 6 + k % 3 * 2))
        elif kw == "young":
            ground(svg, x + 20, x + w - 20, gy)
            draw_side(svg, creature(**base), gx - 70, gy, 160)
            for k in range(3):
                draw_side(svg, creature(**base, size=0.45, eye=1.6, ear=1.3), gx + 110 + k * 55, gy, 160)
        else:
            ground(svg, x + 20, x + w - 20, gy)
            draw_side(svg, creature(**base, **kw), gx, gy, 170)
    return svg


SPECIES = [
    ("Planeur des canopées", "Petit, grands yeux, queue préhensile, membrane niv. 3 — forêt dense", dict(size=0.75, eye=1.8, tail=2, membrane=3, claws=1, color=PALETTE["Roux"], pattern="stripes")),
    ("Fouisseur des steppes", "Bosse, grandes oreilles, griffes niv. 2 — désert chaud et sec", dict(hump=1.0, ear=2.4, claws=2, color=PALETTE["Sable"])),
    ("Brouteur cuirassé", "Carapace niv. 2, cornes, plaques, pattes courtes — sous la pression des prédateurs", dict(shell=2, horns=1, plates=0.8, leg_len=0.8, size=1.25, color=PALETTE["Ardoise"])),
    ("Grimpeur des cimes", "Fourrure dense, poitrail large, cornes niv. 2 — haute montagne froide", dict(fur=1.0, chest=1.0, horns=2, size=1.2, color="#9c8b7a")),
    ("Fourmilier des marais", "Long museau, langue, queue niv. 2 — forêt chaude et humide", dict(snout=1.0, tongue=True, tail=2, eye=1.3, color=PALETTE["Menthe"], pattern="stripes")),
    ("Nageur des lagons", "Nageoires niv. 2, membrane niv. 1, pelage sombre — côtes", dict(fins=2, membrane=1, pigment=0.6, color=PALETTE["Ardoise"], pattern="spots")),
    ("Picoreur des prairies", "Bec, petite taille, 1 paire de pattes — graines des prairies sèches", dict(beak=1.0, size=0.7, legs=1, leg_len=1.4, color=PALETTE["Ocre"])),
    ("Géant des sous-bois", "Grande taille, tête allongée, 3 paires de pattes — feuillages", dict(size=1.45, longhead=1.0, legs=3, head_dy=0.1, color=PALETTE["Sauge"], pattern="stripes")),
]

def sheet_species():
    svg = Svg(2400, 1560, "Espèces possibles")
    svg.text(60, 80, "Formes émergentes — combinaisons que l'évolution peut produire", 44, 700)
    svg.text(60, 122, "Exemples d'espèces issues du même fondateur selon le milieu ; à modéliser comme combinaisons des pièces des planches 02 et 03.", 22, 400, "#5b6b6a")
    w, h = 1150, 330
    for i, (name, sub, kw) in enumerate(SPECIES):
        x, y = 40 + (i % 2) * (w + 20), 160 + (i // 2) * (h + 15)
        svg.panel(x, y, w, h, name, sub)
        gy = y + h - 40
        ground(svg, x + 20, x + w - 20, gy)
        if kw.get("membrane", 0) >= 3:
            tree(svg, x + 110, gy, 190)
            tree(svg, x + w - 110, gy, 200, "pine")
        k = 1.0 / max(1.0, kw.get("size", 1.0)) ** 0.85
        draw_side(svg, creature(**kw), x + w / 2 - 120, gy, 185 * k)
        draw_front(svg, creature(**kw), x + w / 2 + 250, gy, 150 * k)
    return svg


def export_png(svg_path, w, h):
    for exe in (r"C:\Program Files\Google\Chrome\Application\chrome.exe", r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe", shutil.which("chrome"), shutil.which("msedge")):
        if exe and os.path.exists(exe):
            png = svg_path[:-4] + ".png"
            subprocess.run([exe, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1", "--window-size=%d,%d" % (w, h),
                            "--screenshot=%s" % png, "file:///" + svg_path.replace("\\", "/")], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
            return os.path.exists(png)
    return False


def main():
    os.makedirs(OUT, exist_ok=True)
    sheets = [("01_herbivore_fondateur", sheet_base()), ("02_genes_visibles", sheet_traits()), ("03_modules", sheet_modules()),
              ("04_predateur", sheet_predator()), ("05_poses_animation", sheet_poses()), ("06_especes_emergentes", sheet_species())]
    for name, svg in sheets:
        path = os.path.join(OUT, name + ".svg")
        svg.save(path)
        ok = export_png(path, svg.w, svg.h)
        print(name, "png" if ok else "svg only")


if __name__ == "__main__":
    main()
