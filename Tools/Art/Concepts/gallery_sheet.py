# Evolution — sheet of the gallery of extremes: the bodies at both ends of 1 000 random genomes, with what they cost.
# Reads what the game wrote: Saved/Gallery/manifest.json (evo.GalleryExtremes) and the screenshots gallery_*.png
# (Tools/Scripts/gallery_extremes.txt). Nothing is computed here: every number and every pose comes from the C++ formulas.
#   .\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\gallery_extremes.txt
#   py Tools\Art\Concepts\gallery_sheet.py        -> Docs/Art/Creatures/09_galerie_des_extremes.png, Saved/Gallery/index.html

import base64, colorsys, html, json, math, os, shutil

from body_plan_sheet import ROOT, OUT, INK, SOFT, export_png

SOURCE = os.path.join(ROOT, "Saved", "Gallery")
SHOTS = os.path.join(ROOT, "Saved", "Screenshots", "WindowsEditor", "Evolution")
CARD_W, CARD_H, SHOT_W = 1160, 386, 430
COLS, MARGIN, TOP = 2, 40, 222
REFUSALS = {
    "burns more than the ground feeds": "brûle plus que le sol ne nourrit",
    "no comfortable climate": "aucun climat supportable",
    "food only where the climate harms it": "à manger seulement là où le climat le blesse",
}
STRATA = {"corners": "gènes aux deux bouts", "uniform": "tirage uniforme", "mutations": "mutations successives", "single": "un seul extrême", "shape": "formes extrêmes"}


def num(value, digits=2):
    return ("%.*f" % (digits, value)).replace(".", ",")


def color(hue, shade):
    r, g, b = colorsys.hsv_to_rgb(hue % 1.0, 0.42, min(1.0, 0.86 * shade))
    return "#%02x%02x%02x" % (int(r * 255), int(g * 255), int(b * 255))


def silhouette(pose, hue, x, y, w, h):
    """Side view of the pose the game builds (pieces as ellipses), standing on a ground line, with a girth-high scale."""
    lo_x = min(p[1] - p[4] for p in pose)
    hi_x = max(p[1] + p[4] for p in pose)
    hi_z = max(p[3] + p[6] for p in pose)
    scale = min(w / max(hi_x - lo_x, 0.1), (h - 14) / max(hi_z, 0.1), 46.0)
    ox = x + (w - (hi_x - lo_x) * scale) / 2 - lo_x * scale
    base = y + h - 10
    out = ['<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#b9cbc5" stroke-width="2"/>' % (x, base, x + w, base)]
    # Far side first, then near side, so the legs overlap as in the game.
    for piece, cx, cy, cz, ex, ey, ez, dx, dy, dz in sorted(pose, key=lambda p: p[2]):
        shade = {0: 1.0, 1: 0.74, 2: 1.06, 3: 0.7}.get(int(piece), 1.0) * (0.82 if cy < -0.05 and piece in (1, 3) else 1.0)
        angle = math.degrees(math.atan2(dz, dx))
        # A bead seen from the side: its long half axis shortens when it points at us.
        along = max(ez, ex * math.hypot(dx, dz))
        out.append('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="%s" transform="rotate(%.1f %.1f %.1f)"/>' % (
            ox + cx * scale, base - cz * scale, along * scale, ez * scale, color(hue, shade), -angle, ox + cx * scale, base - cz * scale))
    return "\n".join(out)


def facts(entry, names):
    n, m, u = entry["numbers"], entry["modules"], entry["upkeep"]
    home = "vit sur %s %% des terres" % num(100 * entry["homeShare"], 0) if entry["homeShare"] > 0 else "sans foyer : " + REFUSALS.get(entry["refusal"], entry["refusal"])
    present = ["%s %d" % (k, v) for k, v in m.items() if v > 0 and k not in ("Legs", "Tail")]
    return [
        "Paires de pattes %d · longueur %s · stature ×%s" % (n["LegPairs"], num(n["TotalLength"], 1), num(n["Stature"])),
        "Masse %s · vitesse %s case/s · dépense %s énergie/s" % (num(n["BodyMass"]), num(n["Speed"]), num(n["BaseBurn"])),
        home,
        "Entretien de la structure %s, non payé aujourd'hui %s" % (num(u["tissue"] + u["joints"] + u["organs"]), num(u["missing"])),
        "Structures : " + (", ".join(present) if present else "aucune"),
        "Formes : " + (", ".join(names.get(f, {}).get("name", f) for f in entry["forms"]) or "aucune étiquette"),
    ]


def wrap(text, size):
    lines, line = [], ""
    for word in text.split():
        if len(line) + len(word) + 1 > size:
            lines.append(line)
            line = word
        else:
            line = (line + " " + word).strip()
    return lines + [line]


def card(show, index, names, x, y):
    entry = show["entry"]
    esc = html.escape
    out = ['<rect x="%d" y="%d" width="%d" height="%d" rx="18" fill="#fbfdfc" stroke="#d6e3df" stroke-width="2"/>' % (x, y, CARD_W, CARD_H)]
    title = show["title"][0].upper() + show["title"][1:]
    out.append('<text x="%d" y="%d" font-size="26" font-weight="600" fill="%s">%s</text>' % (x + 24, y + 40, INK, esc(title)))
    out.append('<text x="%d" y="%d" font-size="16" fill="%s">%s</text>' % (x + 24, y + 64, SOFT, esc("Génome %d · %s %s" % (entry["index"], STRATA.get(entry["stratum"], ""), "· " + entry["history"].replace("births", "naissances") if entry["history"] else ""))))
    out.append(silhouette(entry["pose"], entry["hue"], x + 24, y + 78, 320, 150))
    shot = os.path.join(SHOTS, "gallery_%02d.png" % index)
    if os.path.exists(shot):
        with open(shot, "rb") as f:
            data = base64.b64encode(f.read()).decode("ascii")
        # The middle of the capture, where the followed animal stands.
        clip = "clip%d" % index
        out.append('<clipPath id="%s"><rect x="%d" y="%d" width="%d" height="%d" rx="12"/></clipPath>' % (clip, x + CARD_W - SHOT_W - 20, y + 20, SHOT_W, CARD_H - 40))
        height = (CARD_H - 40) * 1.9
        width = height * 16 / 9
        out.append('<image clip-path="url(#%s)" x="%.1f" y="%.1f" width="%.1f" height="%.1f" href="data:image/png;base64,%s"/>' % (
            clip, x + CARD_W - 20 - SHOT_W / 2 - width / 2, y + CARD_H / 2 - height / 2, width, height, data))
    line = y + 252
    for fact in facts(entry, names):
        for part in wrap(fact, 84):
            out.append('<text x="%d" y="%d" font-size="16" fill="%s">%s</text>' % (x + 24, line, INK, esc(part)))
            line += 20
    return "\n".join(out)


def write_index(data):
    """Every genome in one page: sort by any column, click a name to read how to play it again."""
    keys = ["LegPairs", "TotalLength", "Stature", "Elongation", "BodyMass", "Speed", "BaseBurn", "Climbing"]
    rows = []
    for e in data["entries"]:
        cells = [str(e["index"]), STRATA.get(e["stratum"], e["stratum"])]
        cells += ["%.3g" % e["numbers"].get(k, 0) for k in keys if k in e["numbers"]]
        cells += ["%.0f" % (100 * e["homeShare"]), "%.3f" % e["upkeep"]["missing"], str(e["beads"]), ", ".join(data["forms"].get(f, {}).get("name", f) for f in e["forms"]),
                  REFUSALS.get(e["refusal"], e["refusal"]), "; ".join(e["errors"])]
        rows.append("<tr>" + "".join("<td>%s</td>" % html.escape(c) for c in cells) + "</tr>")
    shown = [k for k in keys if k in data["entries"][0]["numbers"]]
    heads = ["n°", "tirage"] + shown + ["foyers %", "entretien non payé", "pièces", "formes", "refus biologique", "erreurs"]
    page = """<!doctype html><html lang="fr"><meta charset="utf-8"><title>Galerie des extrêmes</title>
<style>body{font:14px Segoe UI,sans-serif;color:#2f3a3a;margin:24px}table{border-collapse:collapse}td,th{padding:3px 9px;border-bottom:1px solid #dfe9e6;text-align:left}
th{position:sticky;top:0;background:#eef4f2;cursor:pointer}</style>
<h1>Galerie des extrêmes</h1><p>%d génomes, graine %d, monde %d. Cliquer un titre pour trier. Rejouer un génome : <code>evo.GalleryExtremes %d %d &lt;n°&gt;</code></p>
<table><thead><tr>%s</tr></thead><tbody>%s</tbody></table>
<script>document.querySelectorAll('th').forEach((h,i)=>{let up=1;h.onclick=()=>{const b=document.querySelector('tbody');const v=r=>{const t=r.cells[i].textContent;const n=parseFloat(t);return isNaN(n)?t:n};
[...b.rows].sort((p,q)=>{const a=v(p),c=v(q);return (a>c?1:a<c?-1:0)*up}).forEach(r=>b.append(r));up=-up}})</script></html>""" % (
        data["count"], data["seed"], data["worldSeed"], data["count"], data["seed"], "".join("<th>%s</th>" % h for h in heads), "\n".join(rows))
    with open(os.path.join(SOURCE, "index.html"), "w", encoding="utf-8") as f:
        f.write(page)


def main():
    with open(os.path.join(SOURCE, "manifest.json"), encoding="utf-8") as f:
        data = json.load(f)
    write_index(data)
    shows, names = data["shows"], data["forms"]
    rows = (len(shows) + COLS - 1) // COLS
    w = MARGIN * 2 + COLS * CARD_W + (COLS - 1) * 30
    h = TOP + rows * (CARD_H + 26) + 20
    refused = sum(1 for e in data["entries"] if e["refusal"])
    broken = sum(1 for e in data["entries"] if e["errors"])
    counts = ", ".join("%s %d" % (v["name"], v["count"]) for v in names.values() if v["count"])
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" font-family="Segoe UI, Helvetica, Arial, sans-serif">' % (w, h, w, h),
             '<rect width="100%" height="100%" fill="#eef4f2"/>',
             '<text x="%d" y="64" font-size="42" font-weight="700" fill="%s">Galerie des extrêmes</text>' % (MARGIN, INK),
             '<text x="%d" y="100" font-size="20" fill="%s">%s</text>' % (MARGIN, SOFT, html.escape(
                 "%d génomes tirés au hasard (graine %d), vérifiés dans toutes les poses, de près et de loin, sur les deux apparences : %d pose invalide, %d corps sans foyer dans ce monde."
                 % (data["count"], data["seed"], broken, refused)))]
    for k, part in enumerate(wrap("Formes reconnues : " + counts + ".", 190)):
        parts.append('<text x="%d" y="%d" font-size="18" fill="%s">%s</text>' % (MARGIN, 132 + 26 * k, SOFT, html.escape(part)))
    for index, show in enumerate(shows):
        parts.append(card(show, index, names, MARGIN + (index % COLS) * (CARD_W + 30), TOP + (index // COLS) * (CARD_H + 26)))
    parts.append("</svg>")
    # The SVG embeds the captures (several MB): it stays in Saved, only the PNG goes to the docs.
    svg = os.path.join(SOURCE, "09_galerie_des_extremes.svg")
    with open(svg, "w", encoding="utf-8") as f:
        f.write("\n".join(parts))
    png = export_png(svg, w, h)
    if not png:
        print("No Chrome or Edge found: open %s and export it as PNG." % svg)
        return
    target = os.path.join(OUT, os.path.basename(png))
    shutil.move(png, target)
    print(target)


if __name__ == "__main__":
    main()
