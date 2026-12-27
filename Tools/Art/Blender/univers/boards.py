"""The boards of Docs/Art/Univers: what each one is made of, and one command to make it again.

    python boards.py                    lists them
    python boards.py genes tetes        draws the pictures that are missing with Blender, then puts these boards together
    python boards.py all --again        draws every picture again (about an hour and a half on four cores)

Pictures wait in Saved/Univers (WORK= for another folder), boards go to Docs/Art/Univers (BOARDS=). BLENDER= gives the program, JOBS= how many run at once.
Needs Pillow (python -m pip install pillow). The shore of the portraits is rive.blend, next to this file: `python boards.py files` makes the .blend files
again, over the present ones.
"""

import json
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
WORK = os.environ.get("WORK", os.path.join(ROOT, "Saved", "Univers"))
BOARDS = os.environ.get("BOARDS", os.path.join(ROOT, "Docs", "Art", "Univers"))
BLENDER, JOBS = os.environ.get("BLENDER", "blender"), int(os.environ.get("JOBS", 4))
INK, SOFT, BACK, PALE = (240, 240, 232), (190, 206, 203), (16, 30, 36), (214, 232, 228)
font = lambda size, weight="600-Semi": ImageFont.truetype(os.path.join(ROOT, "Tools", "Art", "Fonts", "Jost", f"Jost-{weight}.ttf"), size)

BODY, FACE = "WIDTH=738 HEIGHT=600 SAMPLES=28", "SHOT=face WIDTH=600 HEIGHT=600 SAMPLES=22"
GENE, WIDE = "BOARD=genes WIDTH=520 HEIGHT=390 SAMPLES=16", "WIDTH=1280 HEIGHT=720 SAMPLES=32"
# Board: title, line under it, columns, height of a caption, cells. A cell: caption, second line, script, options.
GRIDS = dict(
    grandes_meches=(
        "Grandes mèches",
        "La direction choisie : un pelage sculpté comme les feuilles, des pupilles rondes pour tous.",
        2,
        66,
        [
            ("Brouteur à cornes", "", "scene_look.py", f"WHO=soloudor {BODY}"),
            ("Mangeur de feuilles", "", "scene_look.py", f"WHO=lumedor {BODY}"),
            ("Chasseur à écailles", "", "scene_look.py", f"WHO=skarfang {BODY}"),
            ("Chasseur à fourrure", "", "scene_look.py", f"WHO=velkar {BODY}"),
            ("Mangeur de graines", "", "scene_look.py", f"WHO=brioumi {BODY}"),
            ("Nageur à branchies", "", "scene_look.py", f"WHO=naloubi {BODY}"),
            ("Laineux des glaces", "", "scene_look.py", f"WHO=nivelou {BODY}"),
            ("Planeur", "", "scene_look.py", f"WHO=volanel {BODY}"),
        ],
    ),
    tetes=(
        "Une tête par mode de vie",
        "Même écriture, même regard. Les gènes changent le reste.",
        3,
        62,
        [
            (name, "", "scene_look.py", f"WHO={who} {FACE}" + ("" if who in ("soloudor", "nivelou") else " ZOOM=1.35"))  # room for the horns
            for name, who in (
                ("Herbe", "soloudor"),
                ("Feuilles", "lumedor"),
                ("Grand froid", "nivelou"),
                ("Chasse, fourrure", "velkar"),
                ("Chasse, écailles", "skarfang"),
                ("Insectes", "fenouko"),
                ("Graines", "brioumi"),
                ("Nage", "naloubi"),
                ("Sans pattes", "sinuel"),
                ("Arbres", "volanel"),
                ("Carapace", "kelbodor"),
                ("Petit brouteur", "pimulis"),
            )
        ],
    ),
    pieces=(
        "Les mêmes pièces, de 0 à 8 paires de membres",
        "Chaque pièce porte ses mèches. En petit : une couleur par pièce.",
        2,
        196,
        [
            (name, "", "scene_pieces.py", f"WHO={who} {BODY}")
            for name, who in (
                ("8 paires de pattes", "millepattes"),
                ("Aucune patte", "serpent"),
                ("4 pattes à sabots, 2 bras", "centaure"),
                ("2 pattes, 2 bras, 2 ailes", "ange"),
                ("4 pattes griffues, 2 ailes", "dragon"),
                ("6 paires, toutes différentes", "mosaique"),
            )
        ],
    ),
    genes=(
        "Un seul corps, un gène à la fois",
        "Tout gène du corps se voit.",
        4,
        52,
        [
            (name, "", "scene_animals.py", f"GENE={gene} {GENE}")
            for name, gene in (
                ("Corps de départ", "founder"),
                ("Longue fourrure", "fur"),
                ("Écailles", "scales"),
                ("Peau humide, nageoires", "wet"),
                ("Grandes oreilles", "ears"),
                ("Grands yeux", "eyes"),
                ("Bosse", "hump"),
                ("Plaques", "plates"),
                ("Cornes", "horns"),
                ("Carapace", "shell"),
                ("Bec", "beak"),
                ("Long museau", "snout"),
                ("Chasseur", "fangs"),
                ("Planeur", "glide"),
                ("Quatre paires", "legs"),
                ("Aucune patte", "snake"),
                ("Taches", "spots"),
                ("Rayures", "stripes"),
                ("Plaques de couleur", "patches"),
                ("Pelage sombre", "pigment"),
            )
        ],
    ),
    os_a_la_peau=(
        "Des os à l'animal",
        "Les os et les couleurs viennent des gènes, les mèches de la pièce.",
        5,
        52,
        [
            (name, "", "scene_animals.py", f"BOARD=steps STAGE={k} PATTERN=patches WIDTH=520 HEIGHT=440 SAMPLES=16")
            for k, name in enumerate(("1. Les os", "2. Une seule peau", "3. Les pigments", "4. Le motif", "5. Mèches et organes"))
        ],
    ),
    animal_allege=(
        "Le même animal, de plus en plus léger",
        "Exemples dessinés. Les nombres du jeu se mesurent dans Unreal.",
        2,
        96,
        [
            ("Tel que choisi", "@", "scene_animals.py", "BOARD=budget WIDTH=738 HEIGHT=560 SAMPLES=20"),
            ("Moins de mèches, plus larges", "@", "scene_animals.py", "BOARD=budget BUDGET=17000 WIDTH=738 HEIGHT=560 SAMPLES=20"),
            ("Seulement celles de la silhouette", "@", "scene_animals.py", "BOARD=budget BUDGET=6000 WIDTH=738 HEIGHT=560 SAMPLES=20"),
            ("Toutes peintes dans la couleur", "@", "scene_animals.py", "BOARD=budget BUDGET=2000 WIDTH=738 HEIGHT=560 SAMPLES=20"),
        ],
    ),
    biomes=(
        "Les huit biomes",
        "Chacun avec ses plantes et ses animaux.",
        2,
        66,
        [
            (name, "", "scene_biomes.py", f"BIOME={who} WIDTH=738 HEIGHT=622 SAMPLES=28")
            for name, who in (
                ("Forêt", "forest"),
                ("Plaine", "plain"),
                ("Désert", "desert"),
                ("Côte", "coast"),
                ("Océan", "ocean"),
                ("Toundra", "tundra"),
                ("Glace", "ice"),
                ("Montagne", "mountain"),
            )
        ],
    ),
)
MODEL = "SIZE=330 SAMPLES=24"
for board, title, line, models in (
    (
        "arbres",
        "Arbres, buissons et pierres",
        "Vingt-quatre modèles. Chaque essence d'arbre aura plusieurs formes, 4 à 6.",
        (
            ("Chêne", "oak"),
            ("Cerisier", "cherry"),
            ("Bouleau", "birch"),
            ("Saule", "willow"),
            ("Sapin", "fir"),
            ("Sapin élancé", "slim"),
            ("Palmier", "palm"),
            ("Arbre parasol", "parasol"),
            ("Arbre mort", "dead"),
            ("Souche", "stump"),
            ("Bois mort", "log"),
            ("Jeune pousse", "sapling"),
            ("Buisson fleuri", "bush"),
            ("Buisson sec", "dry"),
            ("Fourré épineux", "thicket"),
            ("Saule nain", "dwarf"),
            ("Bruyère", "heath"),
            ("Agave", "agave"),
            ("Cactus", "cactus"),
            ("Figuier de Barbarie", "pear"),
            ("Rocher moussu", "rock"),
            ("Rocher à lichen", "lichened"),
            ("Colonne de grès", "mesa"),
            ("Bloc de glace", "ice"),
        ),
    ),
    (
        "petites_plantes",
        "Herbes, fleurs et fonds marins",
        "Vingt-quatre modèles, de la même écriture que les arbres.",
        (
            ("Herbe", "turf"),
            ("Herbe sèche", "straw"),
            ("Trèfle", "clover"),
            ("Petites fleurs", "tiny"),
            ("Feuilles mortes", "litter"),
            ("Fougère", "fern"),
            ("Marguerite", "daisy"),
            ("Coquelicot", "poppy"),
            ("Lupin", "lupin"),
            ("Campanule", "bell"),
            ("Tulipe", "tulip"),
            ("Linaigrette", "cotton"),
            ("Herbe qui soigne", "herb"),
            ("Champignons", "mushroom"),
            ("Massettes", "reeds"),
            ("Nénuphars", "lily"),
            ("Cailloux", "pebbles"),
            ("Laminaire", "kelp"),
            ("Corail corne", "staghorn"),
            ("Corail table", "plate"),
            ("Corail cerveau", "brain"),
            ("Éponge", "sponge"),
            ("Anémone", "anemone"),
            ("Gorgone", "fan"),
        ),
    ),
):
    GRIDS[board] = (title, line, 6, 48, [(name, "", "scene_elements.py", f'ONLY=["{key}"] {MODEL}') for name, key in models])
GRIDS["a_manger"] = (
    "Ce que les animaux mangent",
    "À gauche, plein. À droite, une fois mangé : le joueur voit ce qui reste.",
    6,
    48,
    [
        cell
        for name, gone, key in (
            ("Herbe", "broutée", "grass"),
            ("Feuilles", "broutées", "leaves"),
            ("Fruits", "mangés", "fruit"),
            ("Graines", "mangées", "seeds"),
            ("Tubercules", "déterrés", "tubers"),
            ("Champignons", "mangés", "mushrooms"),
            ("Lichen", "mangé", "lichen"),
            ("Cactus juteux", "mangés", "cacti"),
            ("Algues", "mangées", "algae"),
            ("Laminaires", "mangées", "kelp"),
            ("Insectes", "mangés", "insects"),
            ("Carcasse", "finie", "carcass"),
        )
        for cell in (
            (name, "", "scene_elements.py", f'BOARD=food LEFT=1 ONLY=["{key}"] {MODEL}'),
            (gone, "", "scene_elements.py", f'BOARD=food LEFT=0 ONLY=["{key}"] {MODEL}'),
        )
    ],
)
SINGLES = dict(
    rive_vivante=("scene_shore.py", WIDE),
    rive_peinte=("scene_shore.py", f"STYLE=painted {WIDE}"),
    rive_de_pres=("scene_shore.py", f"VIEW=close {WIDE}"),
    lumiere_doree=("scene_shore.py", f"LIGHT=gold {WIDE}"),
    lumiere_nuit=("scene_shore.py", f"LIGHT=night {WIDE}"),
    lumiere_brume=("scene_shore.py", f"LIGHT=mist {WIDE}"),
    lumiere_hiver=("scene_shore.py", f"LIGHT=winter {WIDE}"),
    famille=("scene_animals.py", "BOARD=family WIDTH=1600 HEIGHT=800 SAMPLES=32"),
    planete=("scene_planet.py", "VIEW=orbit SEED=33 WIDTH=1600 HEIGHT=1000 SAMPLES=20"),
    mi_hauteur=("scene_planet.py", "VIEW=mid SEED=11 WIDTH=1600 HEIGHT=900 SAMPLES=18"),
)
BIOMES = dict(foret="forest", plaine="plain", desert="desert", cote="coast", ocean="ocean", toundra="tundra", glace="ice", montagne="mountain")
SINGLES.update({"biome_" + name: ("scene_close.py", f"BIOME={key} {WIDE}") for name, key in BIOMES.items()})
FILES = dict(
    modeles=("scene_elements.py", "BOARD=all SAMPLES=64"),
    rive=("scene_shore.py", "WIDTH=1600 HEIGHT=900 SAMPLES=64"),
    planete=("scene_planet.py", "SEED=12 DETAIL=7 WIDTH=1600 HEIGHT=1000 SAMPLES=64"),
    biomes=("scene_biomes.py", "BIOME=all WIDTH=1000 HEIGHT=844 SAMPLES=64"),
)


def pictures(board):
    """Pictures of a board: file, script, options."""
    if board in SINGLES:
        return [(board, *SINGLES[board])]
    out = [(f"{board}_{k}", script, options) for k, (_, _, script, options) in enumerate(GRIDS[board][4])]
    if board == "pieces":
        out += [
            (f"{board}_{k}_by", script, options.replace(BODY, "BY=piece WIDTH=330 HEIGHT=268 SAMPLES=16"))
            for k, (_, _, script, options) in enumerate(GRIDS[board][4])
        ]
    return out


def blender(script, options, log, **paths):
    command = [
        BLENDER,
        "-b",
        "-t",
        str(max(1, (os.cpu_count() or 4) // JOBS)),
        "--factory-startup",
        "--python",
        os.path.join(HERE, "headless.py"),
        "--",
        script,
    ]
    with open(log, "w", encoding="utf-8") as f:
        return subprocess.run(
            command + options.split() + [f"{k}={v}" for k, v in paths.items()], cwd=HERE, stdout=f, stderr=subprocess.STDOUT, check=False
        ).returncode


def draw(name, script, options):
    path, started = os.path.join(WORK, name + ".png"), time.time()
    blender(script, options, os.path.join(WORK, name + ".txt"), OUT=path)
    done = os.path.exists(path) and os.path.getmtime(path) >= started
    print(f"{name}: {'drawn' if done else 'FAILED, see ' + name + '.txt'} ({time.time() - started:.0f} s)", flush=True)
    return done


def result(name):
    """What a script said of its picture."""
    with open(os.path.join(WORK, name + ".txt"), encoding="utf-8", errors="replace") as f:
        return json.loads(next(line for line in f if line.startswith("RESULT "))[7:])


def compose(board):
    """Puts the pictures of a board together, with its title and captions."""
    path = os.path.join(BOARDS, board + ".jpg")
    if board in SINGLES:
        Image.open(os.path.join(WORK, board + ".png")).convert("RGB").save(path, quality=90, optimize=True)
        return path
    title, line, columns, foot, cells = GRIDS[board]
    see = lambda name: Image.open(os.path.join(WORK, name + ".png")).convert("RGBA")
    w, h = see(f"{board}_0").size
    gap, big = 12, 46 if columns < 4 else 54
    small, top = round(big * 0.62), round(big * 2.75)
    rows = -(-len(cells) // columns)
    strip = 330 if board == "animal_allege" else 0
    out = Image.new("RGB", (columns * (w + gap) + gap, top + rows * (h + foot) + gap + strip), BACK)
    d = ImageDraw.Draw(out)
    d.text((26, 10), title, font=font(big), fill=INK)
    d.text((26, 14 + big * 1.32), line, font=font(small, "400-Book"), fill=SOFT)
    for k, (name, more, _, _) in enumerate(cells):
        x, y = gap + (k % columns) * (w + gap), top + (k // columns) * (h + foot)
        out.paste(PALE, (x, y, x + w, y + h))
        p = see(f"{board}_{k}")
        out.paste(p, (x, y), p)
        if board == "pieces":  # beside its name, one colour a piece
            p = see(f"{board}_{k}_by").convert("RGB")
            p = p.resize((220, round(220 * p.height / p.width)), Image.LANCZOS)
            out.paste(p, (x, y + h + 6))
            d.text((x + 244, y + h + 6 + p.height / 2), name, font=font(38, "500-Medium"), fill=INK, anchor="lm")
            continue
        if more == "@":  # what this one is really made of
            more = f"{round(result(f'{board}_{k}')['facts']['total'], -2):,} triangles".replace(",", " ")
        size = {2: 36, 3: 32, 4: 30}.get(columns, 26)
        d.text((x + w / 2, y + h + 5), name, font=font(size, "500-Medium"), fill=INK, anchor="ma")
        if more:
            d.text((x + w / 2, y + h + 47), more, font=font(27, "400-Book"), fill=SOFT, anchor="ma")
    if strip:  # the same, at the sizes the game would show them
        y = out.height - strip
        d.text((26, y), "Aux tailles où le jeu les montrerait", font=font(30, "500-Medium"), fill=INK)
        out.paste(PALE, (gap, y + 48, out.width - gap, out.height - gap))
        x = 40
        for k, size in enumerate((0.44, 0.3, 0.17, 0.075)):
            p = see(f"{board}_{k}")
            p = p.resize([round(n * size) for n in p.size], Image.LANCZOS)
            out.paste(p, (x, out.height - gap - 16 - p.height), p)
            x += p.width + (out.width - 80 - round(w * 0.985)) // 3
    out.save(path, quality=89, optimize=True)
    return path


if __name__ == "__main__":
    asked, again = [a for a in sys.argv[1:] if not a.startswith("--")], "--again" in sys.argv
    if not asked:
        print("boards:", " ".join([*GRIDS, *SINGLES]), "\nfiles:", " ".join(FILES))
    os.makedirs(WORK, exist_ok=True)
    if "files" in asked:
        for name, (script, options) in FILES.items():
            code = blender(script, options, os.path.join(WORK, name + "_file.txt"), SAVE=os.path.join(HERE, name + ".blend"))
            print(f"{name}.blend: {'made' if code == 0 else 'FAILED'}", flush=True)
    names = [*GRIDS, *SINGLES] if "all" in asked else [a for a in asked if a != "files"]
    todo = [p for b in names for p in pictures(b) if again or not os.path.exists(os.path.join(WORK, p[0] + ".png"))]
    with ThreadPoolExecutor(JOBS) as pool:
        fine = list(pool.map(lambda p: draw(*p), todo))
    if all(fine):
        for b in names:
            print("board", compose(b))
    sys.exit(0 if all(fine) else 1)
