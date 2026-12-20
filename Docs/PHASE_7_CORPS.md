# Phase 7B — Le corps comme graphe héritable

Document de conception de la tranche 7B, tenu à jour lot par lot. Le lot 7B-1 (B1 et B2) est décrit ici. Les réglages
sont dans `DA_Genome > Body plan > Body Graph` (`FEvoBodyGraphTuning`). Le code se trouve dans
`Source/evolution/Genetics/EvoBodyGraph.*` et `EvoGenomeConfig.cpp`. Pour les anciennes formules, voir
[PLANS_DU_CORPS.md](PLANS_DU_CORPS.md).

## Trois étages

| Étage | Type | Durée de vie |
|---|---|---|
| Hérédité | `FEvoBodyGenome`, dans `FEvoGenome::BodyGraph` | Transmis aux petits, sauvegardé quand il est présent |
| Développement | `FEvoDevelopedBody`, dans `FEvoPhenotype::Developed` | Calculé à la naissance, au chargement et lors d'une édition de test. Jamais modifié pendant la vie |
| Synthèse | `FEvoBodyPlan`, dans `FEvoPhenotype::Body` | Ce que lisent la simulation, le rendu et l'inspecteur |

L'état du moment (couche, mouvement, etc.) reste sur `FEvoCreature`. Les verrous de pieds restent dans le rendu.

## Ce qui s'hérite

- **Axe** : jusqu'à 16 segments listés de la tête au bout de la queue, chacun dans une région (cou, tronc, queue) avec un
  poids. Une région garde la longueur que donnent les traits. Ses segments se la partagent selon leur poids : couper un
  segment en deux, à longueur totale égale, ne change ni le volume ni le centre de masse.
- **Paires d'appendices** : jusqu'à 8. Chacune a une clé, un segment d'ancrage, une position le long de ce segment, une
  identité (patte, bras, aile, nageoire, aucune), une identité ancestrale, une croissance (0 à 1), une robustesse (0 à 1,
  0,5 neutre), une origine et le porteur d'origine.
- **Tête** : jusqu'à 8 emplacements sensoriels (yeux, oreilles, museau, antennes), pairs ou sur la ligne médiane. Ils sont
  préparés pour la 7F et n'ont aucun effet en 7B.
- **Clés** : une clé ne se renumérote jamais. Une clé de segment porte sa région. Une nouvelle paire prend la première clé
  libre. Une paire perdue garde sa clé et son identité ancestrale : elle est **dormante** et pourra se réexprimer.
- **Absent par défaut** : un génome sans graphe (version 0) représente le corps que décrivent les modules `Legs`, `Tail`
  et `Sensors`. `ConvertBodyGenome` reconstruit ce graphe sans aucun tirage :
  - un cou, un tronc, une queue si le module `Tail` est présent ;
  - les paires adultes aux places de l'ancien squelette (de +0,34 à −0,34 longueur de tronc, une paire seule au bassin
    à −0,34) ;
  - yeux, oreilles, museau, et antennes avec `Sensors`.

  Un ancien serpent ne reçoit ni paire dormante ni histoire inventée. Tant qu'aucun changement de structure n'a touché une
  lignée, son génome n'a pas de graphe : la v12 et le banc ne changent pas.
- **Une seule autorité** : une fois le graphe présent, il décide seul des appendices. Le module `Legs` devient sa
  projection : paires porteuses arrondies, saturées à 4. Le tirage `Legs ±1` est encore fait, pour garder la suite
  aléatoire, mais il n'agit plus. Les mutations de structure arrivent en 7B-2.

## Le développement

Dans l'ordre :

1. **Masse** : chaque région garde l'ancien volume (tronc `0,78 × L^0,65`, cou, queue, tête).
2. **Membres** : pour une croissance `g` et une robustesse `r`, on a :
   - longueur `L·g` ;
   - section `g × (1 + 0,6 (r − 0,5))` ;
   - volume ∝ longueur × section².

   Le centre de masse est la moyenne des volumes pondérée par leur position le long de l'axe.
3. **Contact** : il vaut `min(1, longueur / (0,3 × épaisseur du tronc))`. Un membre trop court ne touche pas le sol depuis
   un ventre posé. Seules les pattes cherchent le sol.
4. **Force contre charge** :
   - force d'une paire = `puissance × section² × contact`, avec une puissance de `0,7 + 0,6 × locomotion` (avant toute
     pénalité) ;
   - charge = masse relative bornée comme `MassScale` × `(1 + 0,4 × écart de taille)` ;
   - une paire commence à porter à partir de 45 % de la force d'une paire adulte (`PrincipalFrom`) ;
   - si les paires porteuses donnent moins de `0,3 × charge` (`MinSupport`), le tronc s'affaisse : entre 50 % et 100 % de
     cette force, les pattes ne le portent qu'en partie, et en dessous de 50 % elles ne le lèvent plus du tout.

   Une petite paire seule ne lève jamais le tronc.
5. **Rôles**, nommés d'après des effets continus :
   - **principale** : elle porte au moins la moitié de sa part ;
   - **auxiliaire** : elle touche le sol et pousse sans porter ;
   - **vestigiale** : elle suit le corps et paie sa matière.
6. **Pose** : le nombre de paires porteuses, compté en continu, prend la place de l'ancien nombre entier. Entre deux entiers,
   le plan mélange les deux anciens corps : une paire qui devient porteuse change le corps sans saut. Un corps sur une
   seule paire ne se dresse que si cette paire est au bassin. Avancée de plus de 0,1 longueur de tronc, la paire perd la
   capacité de redresser le corps, et l'a perdue entièrement à 0,4. Le corps n'a alors plus à s'équilibrer, mais son
   arrière traîne : 75 % de la vitesse au sol (`DraggedRearGait`).
7. **Ce que les anciennes formules ne voient pas**, corrections nulles pour un ancien corps :
   - la masse réelle des membres ;
   - la **traction** des membres auxiliaires (`contact × (1 − part portée) × √g`), qui donne :
     - +25 % de vitesse en sous-bois par unité de traction ;
     - +30 % sur une pente raide (écart d'altitude entre deux cases : rien sous 0,03, plein effet à 0,1) ;
     - de la prise (grimpe) ;
     - de la fouille (terriers) ;
     - un peu de nage.
   - la **traîne** des membres qui ne portent pas : coût du mouvement +10 % et ondulation −0,08 par unité.
8. **Entretien** : le coût du module `Legs` (0,04 par niveau) est payé au développement, soit `g³ × facteur de section²`
   par paire. Un bourgeon à 0,15 coûte 0,3 % d'une patte adulte, et une patte adulte exactement ce qu'elle coûtait.

## Compatibilité

L'ancien calcul est conservé tel quel (`ComputeOracleBodyPlan`, `ComputeLegacyBodyPlan`). Un corps dont toutes les paires
sont des pattes adultes, de robustesse neutre et entièrement porteuses est « canonique ». Pour lui :

- le nombre de paires porteuses est un entier exact ;
- le mélange ne s'applique pas ;
- chaque correction vaut exactement zéro.

Ses nombres sont donc identiques **bit à bit** aux anciens. `evo.TestBodyGraph` le vérifie sur plus de 1 000 génomes, et le
banc témoin de la 7A le confirme partie par partie.

**Calibrage à respecter** — Si vous touchez aux réglages, gardez ces deux règles :

- `ContactReach` ne doit pas dépasser la plus courte patte adulte (0,35) ;
- `PowerBase` doit être au moins égal à `MinSupport × 1,8 × (1 + SizeLoad / 2)` (0,65 aujourd'hui).

Sinon, un ancien corps cesserait d'être porté. Le test le signale (« lowest support of a legacy body »).

## Pour la suite de la 7B

- **7B-2** :
  - recombinaison paire par paire par clé ;
  - mutations de structure par classe (bourgeon à `ε`, dédoublement, suppression, réveil) ;
  - croissance et robustesse héritables et mutables ;
  - filtre de viabilité et mortalité « développement » ;
  - représentation simple des bourgeons à l'écran.
- **7B-3** :
  - recherche, mesure de la divergence morphologique ;
  - index de filiation ;
  - sauvegarde v13 (graphe, origines, empreinte).
