# Phase 7 — Les instruments de la 7A

La tranche 7A ne change pas le jeu : elle construit de quoi juger les tranches suivantes. Ce document explique, pour le
propriétaire, à quoi sert chaque instrument, comment le lancer et comment remplir les fiches dans Unreal. Les chiffres
mesurés sont dans le [journal](JOURNAL.md).

## Les témoins

Avant toute modification, on a figé ce que le jeu produit, pour savoir plus tard si un changement a touché la biologie.

- `Tools/Fixtures/Witness/7A` : les 30 parties des trois bancs de référence (chaque graine rejouée), 139 corps fixes
  (génome par défaut, fondateurs réels, chaque niveau de chaque structure, limites des quatre longueurs pour 0 à 4 paires
  de pattes) avec leur plan du corps, leur physiologie et la position de leurs articulations au repos.
- `Tools/Fixtures/Saves/EvoV12.sav` : une partie au format v12, relue par `.\Tools\TestSaves.ps1`.
- Comparer une révision : `.\Tools\Witness.ps1 -Name essai -Scripts bench_witness`, puis
  `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\7A essai`. Le verdict porte sur toutes les colonnes biologiques,
  graine par graine ; les coûts (`step_ms`) sont seulement affichés.

## Les deux chartes

Une pièce du corps, un champ du monde ou un sens n'entre dans le jeu qu'avec une fiche complète. Les fiches sont dans
`Content/Charters` (dossier que la régénération forcée ne supprime jamais) :

| Asset | Contenu |
|---|---|
| `DA_PartCharter` | Une fiche par pièce : gènes qui la font pousser (courbes), ancrage, symétrie, effets sur les six mécanismes, bénéfice et coût, ce qui la montre sur chaque apparence, rôle dans la pose, détail de près et de loin, voie qui prouve son utilité, coût mesuré. |
| `DA_FieldSenseCharter` | Une fiche par champ ou sens : unité et plage, sources, période en pas, propagation, effet, qui le lit, carte et légende, organes (sens), coût en énergie (sens), voie, coût mesuré. |
| `DA_FormCatalog` | Les noms de formes, reconnus après coup sur le corps exprimé. |
| `DA_PathCatalog` | Les voies de référence et leurs marches. |

Deux fiches complètes servent de modèle : **Legs** (les pattes actuelles) et **Temperature**. Deux brouillons montrent ce
qui reste à écrire pour la suite : **ForelimbBud** (7B) et **Noise** (7E). Pour une nouvelle pièce : dupliquer `Legs`
dans la liste, changer l'Id, laisser le statut en **Draft** tant que tout n'est pas rempli et mesuré.

Une fiche **Draft** peut être incomplète : le validateur liste ce qui manque sans la refuser, mais le jeu ne peut pas
l'utiliser. Une fiche **Ready** doit tout avoir. Ne jamais écrire zéro à la place d'une mesure : laisser *Measured*
décoché. `DA_Genome > Charters > ActiveParts` et `DA_SimulationConfig > Charters > ActiveFields` listent ce qui est en
service : seules des fiches Ready peuvent y figurer.

Les fiches par défaut arrivent par version (`DefaultsVersion`) : la génération n'ajoute que les Id manquants et ne touche
jamais une fiche existante, ni ne recrée une fiche supprimée volontairement d'une version déjà reçue.

## Le validateur

```powershell
.\Tools\BuildContent.ps1 "-ValidateEvolution"
```

Il charge les vrais assets et refuse, avec l'asset, l'entrée, le champ, la valeur et ce qui était attendu : doublons,
références absentes, ancrages en boucle, pièce sans effet, bénéfice sans contrepartie, sens sans organe dessiné sur les
deux apparences, carte sans légende, période nulle, courbe non finie, détail sans solution de loin, voie sans témoin,
mesure sans origine, capacités dépassées (64 gènes, 48 traits, 16 modules, 8 facteurs, 16 aliments, plafonds du corps).
Les effets déclarés sont vérifiés dans les vraies formules : la pièce est poussée de son minimum à son maximum et le
nombre annoncé doit bouger dans le bon sens. Il se contrôle lui-même sur 35 copies fausses exprès, et code de sortie
non nul au moindre défaut.

## Les budgets

`DA_Genome > Charters > Complexity` porte les plafonds validés (16 segments axiaux, 8 paires, 2 os longs par membre,
5 doigts, 8 places sensorielles, pièces dessinées par corps) et l'entretien de la complexité (tissu, articulation,
organe, en énergie par seconde). En 7A, l'entretien est **mesuré** seulement, en retirant ce que les modules paient déjà
dans la dépense de base : aucun animal ne le paie encore.

## La galerie des extrêmes

```powershell
.\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\gallery_extremes.txt
py Tools\Art\Concepts\gallery_sheet.py
```

1 000 génomes tirés selon cinq strates (gènes aux deux bouts, tirage uniforme, mutations successives fortes, un seul
extrême, formes extrêmes), chacun reproductible par sa graine et son numéro (`evo.GalleryExtremes 1000 7 <numéro>`).
Chaque corps est construit par les vraies formules et le vrai squelette, dans toutes les actions (repos, marche, repas,
alerte, nage, vol plané, sol ondulé), à six moments du pas, de près et de loin, sur les deux apparences. Les contrôles
(nombres finis, rotations, tailles, membres attachés, genoux, tête, gauche et droite, nombre d'os et de pieds, budget de
pièces) sont eux-mêmes éprouvés sur dix poses abîmées. Un refus biologique (« brûle plus que le sol ne nourrit ») est un
résultat, pas une erreur. La planche `Docs/Art/Creatures/09_galerie_des_extremes.png` montre les corps aux deux bouts de
chaque grandeur, photographiés dans le jeu ; `Saved/Gallery/index.html` liste les 1 000 et se trie par colonne.

## Les noms de formes

`DA_FormCatalog` : chaque nom est une liste de conditions sur le corps exprimé (« Ophidien » : sans pattes, allongé,
ondulant). Un nom peut exiger une histoire (« Pattes retrouvées » : des ancêtres à pattes, puis sans, puis de nouveau à
pattes). Les noms ne changent rien : `evo.TestForms` joue cinq minutes avec et sans eux et compare les empreintes.
« Préhenseur » attend les mains de la 7D.

## Le banc des voies

```powershell
.\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\paths.txt -Timeout 3600
```

Chaque marche d'une voie compare deux populations qui ne diffèrent que par le caractère étudié (A : l'état précédent,
B : le pas suivant), sur une île coupée du reste de la planète, dans le milieu où la pression agit et dans un milieu
témoin. Pour chaque graine et chaque répétition, même départ et mêmes tirages pour A et B ; tout est restauré à la fin.

- Mesure : `W` = vivants de la lignée à la fin / fondateurs. Coefficient `s = moyenne(W_B) / moyenne(W_A) − 1`.
- Intervalle à 95 % : rééchantillonnage de graines entières.
- Verdict : **avantage** si la borne basse est positive, **désavantage** si la borne haute est négative, **neutre** si
  tout l'intervalle tient dans ±2 %, sinon **à confirmer**. **Indéterminé** si tous les A meurent (revoir le milieu),
  **saturé** si une population touche le plafond.
- La marche est conforme quand la cible donne ce qui était fixé d'avance et le témoin ne donne pas d'avantage.
- `evo.TestPathStats` vérifie les verdicts sur des résultats inventés dont on connaît la réponse.
- Les marches qui attendent du code des tranches suivantes sont listées avec ce qui leur manque.

Résultats : `Saved/Paths/summary_*.csv` (une ligne par marche) et un CSV par marche avec chaque essai (voie, étape,
milieu, graine, répétition, bras, N0, NT, porteurs, naissances, décès, coût, effet, pas, ms, empreinte).

## Les coûts

- `evo.StepCost <minutes>` : temps de chaque système par pas (moyenne, p95, p99, maximum).
- `evo.Memory` : taille d'un génome, d'un phénotype, d'un individu, d'une pose, d'une sauvegarde, au plafond de population.
- `evo.PhenotypeCost` : temps pour passer d'un génome à un corps (une fois par naissance).
- `evo.FrameCost <secondes> [population] [vitesse]` et `Tools/Scripts/frames.txt` : images par seconde, fils de jeu et de
  rendu, GPU, simulation et vitesse réellement atteinte.

## Instruments ajoutés en 7B

- `evo.TestBodyGraph` (`Tools/Scripts/body_graph.txt`) : autotest du graphe du corps (voir
  [PHASE_7_CORPS.md](PHASE_7_CORPS.md)). Il vérifie :
  - que plus de 1 000 anciens corps sont identiques bit à bit à l'ancien calcul ;
  - le découpage d'un segment ;
  - la croissance d'une paire de 0 à 1 sans saut, à l'avant et au bassin ;
  - les rôles (le bourgeon pousse sans porter, une petite paire seule ne lève pas le tronc, une paire à l'avant ne se
    dresse pas) ;
  - la charge, la perte d'un appui, de 5 à 8 paires, les données abîmées ;
  - l'hérédité sans tirage nouveau.
- `.\Tools\CompareBodies.ps1 <référence> <archive>` : compare les corps fixes de `evo.WitnessBodies` colonne par colonne.
  Les colonnes ajoutées depuis sont listées sans être jugées, et les articulations doivent être identiques.
  Exemple : `.\Tools\CompareBodies.ps1 Tools\Fixtures\Witness\7A bodies`.
- Banc des voies :
  - une variante peut ajouter des paires au graphe (`Appendages` : place, identité, croissance, robustesse) ;
  - un milieu a un relief réglable (`Relief`, 0,02 presque plat, 0,12 pente rocheuse) ;
  - les marches « bourgeon » et « patte auxiliaire » de la voie des pattes sont maintenant exécutables.
- `evo.Creature` affiche le graphe développé : chaque paire, sa place, sa croissance, son contact, sa part portée et sa
  poussée.

## Le podium des allures (7C)

`.\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\gaits.txt` lance `evo.TestGaits`.

**Les corps** : douze corps de référence :
- serpent, serpent à bourgeons, saurien bas, quadrupède ;
- deux bipèdes (queue longue, queue courte) ;
- hexapode, octopode, axe long à huit paires ;
- long cou, grimpeur, planeur, nageur.

**Les trajets** : chacun marche droit, démarre et s'arrête, tourne (60° par seconde), monte une pente, et nage ou plane
pour ceux qui le peuvent. Depuis la 7C-2, dix passages entre couches (`EvoLayerMoves`) : le grimpeur monte, descend et passe
de branche en branche ; le quadrupède creuse un terrier, entre dans l'eau et en sort ; le planeur s'envole et se pose ; le
nageur plonge, remonte, entre dans l'eau et en sort. Les contacts y sont mesurés sur l'écorce, le sol au pied de l'arbre ou
le relief ; la colonne `worst_stages` donne l'étape du trajet de la pire image. Chaque trajet est échantillonné à 30, 60, 120 et 144 images par seconde, avec les pieds ancrés
comme le rendu les tient près de la caméra.

**Les mesures et leurs seuils** :

| Mesure | Seuil |
|---|---|
| Glissement d'un pied posé depuis son ancre | p95 ≤ 0,03 longueur de membre |
| Pénétration des pieds et du ventre | p95 ≤ 0,02, maximum ≤ 0,05 |
| Genoux au-delà de leur butée | aucun |
| Pied passé de l'autre côté du corps | aucun |
| Genoux au bout de leur portée | alerte au-delà de 1 % |

Les saccades (troisième différence dans le repère du corps) et les pas rapides forcés sont publiés sans être jugés.

**Les passages** (lignes « passing ») : chaque corps part, tourne de 60°, s'arrête, mange, s'alarme et repart, avec les ressorts du
rendu (`EvoMotion`) puis sans eux. La mesure est l'à-coup : le changement de mouvement d'une image à l'autre, dans le repère où il est
le plus petit (porté par le corps, ou posé dans le monde). Seuils à 60 images par seconde : tête et bout de la queue ≤ 0,15 épaisseur de
corps, pieds ≤ 0,25 longueur de membre ; pieds posés sans glisser, aucun laissé en l'air à l'arrêt. Une ligne « gestures » vérifie
qu'un geste en courbes se joue quand il faut et laisse le corps tranquille le reste du temps.

**Les sorties** : `Saved/Gaits/gaits.csv` (une ligne par corps, trajet et fréquence d'image). `evo.Podium <corps> [altitude]`
donne un corps du podium à un adulte en terrain dégagé et le suit. `podium.txt` en capture trois images par corps
(`podium_*.png`). `evo.Podium <corps> [altitude] [forest|shore]` choisit l'adulte en forêt ou au bord de la mer ;
`evo.PodiumMove canopy|ground|branch|burrow|air|water|seabed` envoie l'animal suivi vers une autre couche (un déplacement
en cours est abandonné). `podium_moves.txt` filme les passages, une image par huitième de seconde (`moves_*.png`).
`cost_scene.txt` (dans une copie du projet d'avant la 7B) écrit la scène `CostScene` ; `cost_compare.txt` la charge et mesure
`evo.Visuals` sur scène figée puis en partie : même scène, même cadrage, mêmes membres dans les deux versions. `evo.FootAnchors 0|1`
coupe ou remet les ancres ; `visuals_anchors.txt` mesure leur coût sur une même scène. `evo.EasedPoses 0|1` coupe ou remet les
ressorts, `evo.PieceMotion 0|1` le mouvement des pièces donné à l'anti-crénelage ; `frames_motion.txt` mesure leur coût à 2 000
animaux, `motion_views.txt` en montre l'effet (flèches de mouvement du moteur comprises).
