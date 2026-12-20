# Evolution — body plans sheet, step 2: composes Docs/Art/Creatures/07_plans_du_corps.png (SVG kept in Saved/BodyPlans) from the
# renders and numbers written by Tools/Art/Blender/body_plans.py (Saved/BodyPlans).
#   py Tools/Art/Concepts/body_plan_sheet.py
# The values are the relative factors of the body plan (1 = default quadruped), as the simulation reads them.

import base64, json, os, shutil, subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SOURCE = os.path.join(ROOT, "Saved", "BodyPlans")
OUT = os.path.join(ROOT, "Docs", "Art", "Creatures")

CARD_W, CARD_H, IMG_W, IMG_H = 1160, 400, 520, 312
COLS, MARGIN, TOP = 2, 40, 150
INK, SOFT = "#2f3a3a", "#5d6b6b"

# Relative factors shown on each card: label, key, higher is better (None: neither).
ROWS = [
    ("Masse", "mass", None),
    ("Vitesse au sol", "ground", True),
    ("Sous-sol", "burrow", True),
    ("Eau", "swim", True),
    ("Prise (grimpe)", "grip", True),
    ("Coût du mouvement", "cost", False),
    ("Stature (vue, feuilles, se fait voir)", "stature", None),
    ("Armure : ralentissement", "load", False),
]


def esc(text):
    return text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def bar(x, y, value, better):
    """A bar centred on 1 (the default body): right of the mark = more, coloured by whether more is better."""
    width, mid = 250, x + 125
    span = max(-1.0, min(1.0, (value - 1.0) / 0.8))
    end = mid + span * 125
    if better is None:
        color = "#8aa0b8"
    else:
        good = (value >= 1.0) == better
        color = "#6fb07a" if good else "#d98a6a"
        if abs(value - 1.0) < 0.02:
            color = "#9aa5a5"
    out = ['<rect x="%d" y="%d" width="%d" height="14" rx="7" fill="#e6eeec"/>' % (x, y, width)]
    out.append('<rect x="%.1f" y="%d" width="%.1f" height="14" rx="7" fill="%s"/>' % (min(mid, end), y, max(3.0, abs(end - mid)), color))
    out.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="2"/>' % (mid, y - 3, mid, y + 17, SOFT))
    return "\n".join(out)


def card(plan, x, y):
    b = plan["plan"]
    g = plan["g"]
    out = ['<rect x="%d" y="%d" width="%d" height="%d" rx="18" fill="#fbfdfc" stroke="#d6e3df" stroke-width="2"/>' % (x, y, CARD_W, CARD_H)]
    out.append('<text x="%d" y="%d" font-size="28" font-weight="600" fill="%s">%s</text>' % (x + 24, y + 42, INK, esc(plan["name"])))
    out.append('<text x="%d" y="%d" font-size="17" fill="%s">%s</text>' % (x + 24, y + 68, SOFT, esc(plan["note"])))
    image = os.path.join(SOURCE, plan["id"] + ".png")
    if os.path.exists(image):
        with open(image, "rb") as f:
            data = base64.b64encode(f.read()).decode("ascii")
        out.append('<image x="%d" y="%d" width="%d" height="%d" href="data:image/png;base64,%s"/>' % (x + 8, y + 70, IMG_W, IMG_H, data))
    forms = {0: "sans pattes", 1: "1 paire", 2: "2 paires", 3: "3 paires", 4: "4 paires"}
    genes = "%s · tronc %.2f · cou %.2f · queue %.2f · pattes %.2f · taille %.2f" % (
        forms.get(g["legs"], "%d paires" % g["legs"]), g["body"], g["neck"], g["tail"], g["leglen"], g.get("size", 0.45))
    out.append('<text x="%d" y="%d" font-size="15" fill="%s">%s</text>' % (x + 24, y + CARD_H - 16, SOFT, esc(genes)))
    tx, ty = x + IMG_W + 40, y + 104
    for label, key, better in ROWS:
        value = b[key]
        out.append('<text x="%d" y="%d" font-size="16" fill="%s">%s</text>' % (tx, ty + 12, INK, esc(label)))
        out.append(bar(tx + 250, ty, value, better))
        out.append('<text x="%d" y="%d" font-size="16" font-weight="600" fill="%s">×%.2f</text>' % (tx + 512, ty + 12, INK, value))
        ty += 30
    extra = "Pâture %d %%" % round(100 * b["graze"])
    if b.get("biped"):
        extra += " · équilibre %d %%" % round(100 * b["balance"])
    if b["undulation"] > 0.0:
        extra += " · ondulation %.2f%s" % (b["undulation"], " (nage et sous-sol sans nageoires ni griffes)" if b["undulation"] >= 0.6 else "")
    out.append('<text x="%d" y="%d" font-size="16" fill="%s">%s</text>' % (tx, ty + 14, SOFT, esc(extra)))
    return "\n".join(out)


def export_png(svg_path, w, h):
    for exe in (r"C:\Program Files\Google\Chrome\Application\chrome.exe", r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe", shutil.which("chrome"), shutil.which("msedge")):
        if exe and os.path.exists(exe):
            png = svg_path[:-4] + ".png"
            subprocess.run([exe, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1", "--window-size=%d,%d" % (w, h),
                            "--screenshot=%s" % png, "file:///" + svg_path.replace("\\", "/")], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
            return png
    return None


def main():
    with open(os.path.join(SOURCE, "plans.json"), encoding="utf-8") as f:
        plans = json.load(f)
    rows = (len(plans) + COLS - 1) // COLS
    w = MARGIN * 2 + COLS * CARD_W + (COLS - 1) * 30
    h = TOP + rows * (CARD_H + 26) + 30
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" font-family="Segoe UI, Helvetica, Arial, sans-serif">' % (w, h, w, h),
             '<rect width="100%" height="100%" fill="#eef4f2"/>',
             '<text x="%d" y="64" font-size="42" font-weight="700" fill="%s">Plans du corps — ce que la forme change</text>' % (MARGIN, INK),
             '<text x="%d" y="102" font-size="20" fill="%s">%s</text>' % (MARGIN, SOFT, esc(
                 "Formes calculées par les formules du jeu (FEvoBodyPlan) ; barres centrées sur le quadrupède fondateur (×1). "
                 "Vert : avantage, orange : coût, bleu : ni l'un ni l'autre en soi.")),
             '<text x="%d" y="128" font-size="18" fill="%s">%s</text>' % (MARGIN, SOFT, esc(
                 "Masse : réserves et dépense de base. Stature : vue et feuilles hautes, mais repéré de loin (et caché dans l'herbe en dessous de 1)."))]
    for index, plan in enumerate(plans):
        x = MARGIN + (index % COLS) * (CARD_W + 30)
        y = TOP + (index // COLS) * (CARD_H + 26)
        parts.append(card(plan, x, y))
    parts.append("</svg>")
    # The SVG embeds the renders (several MB): it stays in Saved/BodyPlans, only the PNG goes to the docs.
    os.makedirs(OUT, exist_ok=True)
    svg = os.path.join(SOURCE, "07_plans_du_corps.svg")
    with open(svg, "w", encoding="utf-8") as f:
        f.write("\n".join(parts))
    png = export_png(svg, w, h)
    if png:
        target = os.path.join(OUT, os.path.basename(png))
        shutil.move(png, target)
        print(target)
    else:
        print("No Chrome or Edge found: open %s and export it as PNG." % svg)


if __name__ == "__main__":
    main()
