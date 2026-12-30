# Audit de code — état des 34 constats

Revues des 23 et 24 décembre 2026 sur la révision [`1d7ff28`](https://github.com/vmillet-dev/evolution-ue5/tree/1d7ff28676456b3e9d500df0d0dc229ac3022935),
corrections du 29 et du 30 décembre. **Les 34 constats sont traités.** Chaque ligne dit ce qui était en cause, ce qui a été fait et ce qui le prouve.
Les tests cités se relancent depuis l’éditeur ([comment](TESTS.md#lancer)).

L’analyse complète d’origine, avec ses extraits de code et ses calculs, se lit avec `git show 4d87c28:Docs/AUDIT.md`.

[Constats](#index) · [Trouvés en chemin](#trouvailles) · [Décisions rendues](#decisions) · [Limites](#limites)

**État.** *Corrigé* : le défaut n’existe plus. *Conservé* : le choix d’origine reste, une mesure le justifie.

<a id="index"></a>

## Livraison et contenu

| N° | En cause | Fait | Preuve |
|---|---|---|---|
| <a id="c1"></a>1 | Le jeu n’avait jamais été compilé ni empaqueté hors de l’éditeur. | **Corrigé.** Un constructeur réservé à l’éditeur et une densité de texture absente empêchaient le paquet. Cartes, langues, nom et version sont dans les réglages du projet. `eade2e5` | Deux paquets sans erreur ni avertissement. En Development, même empreinte à la reprise. Shipping joué au clavier : planète créée, fermée, reprise, 220 animaux à l’écran en partant et 220 dans le moment gardé. [Limites](#limites) |
| <a id="c2"></a>2 | Les cartes du monde (`DA_Lenses`) étaient déchargées puis relues en pleine partie. | **Corrigé.** L’instance de jeu tient tous les assets par défaut et signale ceux qui manquent. `b4b57e1` | Après une collecte mémoire : 0 `DA_Lenses` avant, 1 après. |
| <a id="c3"></a>3 | Un enregistrement refusé par le disque passait pour un succès. | **Corrigé**, puis le générateur a disparu avec le constat 4. `1fc484b` | Dossier interdit en écriture : échec, fichier nommé. |
| <a id="c4"></a>4 | Une génération pouvait effacer les retouches faites dans l’éditeur. | **Corrigé.** Les assets sont la référence, 10 000 lignes de générateurs C++ n’existent plus. Le style reste applicable : une pièce porte un rôle, pas une couleur. `ee910a4` `a49d7a6` | 40 parcours d’interface et 276 images comparés avant et après. |
| <a id="c19"></a>19 | `-Force` supprimait des dossiers entiers. | **Corrigé.** L’option n’existe plus. `1fc484b` | Refusée, aucun fichier supprimé. |

## Interface

| N° | En cause | Fait | Preuve |
|---|---|---|---|
| <a id="c5"></a>5 | 279 pièces retrouvées par un nom et un numéro. Un renommage vidait une rangée sans le dire. | **Corrigé.** 58 Widget Blueprints de rangées, tenus par référence. Une rangée qui manque est signalée. Trois pages perdent 2,3 Mo sur 3,2. `a49d7a6` | `Evolution.Interface.Pages`, `.Menus` |
| <a id="c6"></a>6 | Le contraste et le grand texte reconnaissaient les couleurs pour deviner un rôle. | **Corrigé.** Le rôle est écrit sur la pièce, `DA_UIStyle` dit à quoi il ressemble. `ee910a4` | `Evolution.Interface.MiseEnPage` : deux langues, trois fenêtres, grand texte |
| <a id="c7"></a>7 | Un HUD de 1 467 lignes, dix pages construites d’avance. | **Corrigé.** HUD, couche du monde, pages et infobulle sont séparés. Une page naît à sa première ouverture. `0fca9a6` | HUD : 4 929 pièces en 62 à 66 ms, puis 1 074 en 19 à 35 ms |
| <a id="c8"></a>8 | Options et touches écrites deux fois, à la main et dans le moteur. | **Corrigé.** `UEvoOptions` est le `UGameUserSettings` du projet, Enhanced Input garde les touches. Les anciens réglages sont repris. `7fa506a` | `Evolution.Interface.Menus` ; ancien fichier, second lancement, joueur neuf |
| <a id="c9"></a>9 | Menus impossibles à parcourir sans souris. | **Corrigé.** Menus et pages au clavier et à la manette. La planète se joue à la souris et au clavier. `277ee80` | `Evolution.Interface.Parcours` : du menu à la reprise puis au retour, sans souris |

## Architecture, moteur, diagnostics

| N° | En cause | Fait | Preuve |
|---|---|---|---|
| <a id="c10"></a>10 | Les aperçus créaient un sous-système de monde à la main, hors d’un monde. | **Corrigé.** `UEvoSimulation` est la planète, le service n’en règle que le temps. Un en-tête et un fichier par sujet. `de04461` `2fa6f1c` | 30 parties témoins identiques |
| <a id="c12"></a>12 | La simulation, les sauvegardes et les pouvoirs incluaient des en-têtes d’interface. | **Corrigé.** Le [sens des dépendances](ARCHITECTURE.md#dossiers) est écrit et respecté. `14e2876` | Lecture des inclusions, compilation sans regroupement |
| <a id="c13"></a>13 | Quatre dépendances au fonctionnement interne du moteur. | **Corrigé** pour le champ privé lu par réflexion. **Conservé** pour les ombres du terrain, les portraits et l’écriture en arrière-plan. `c6cb1d0` | [Mesures contre les solutions d’Unreal 5.9](PERFORMANCES.md#moteur), `Evolution.Rapide.Moteur` |
| <a id="c14"></a>14 | Effets, matériaux et dégradés réglables seulement dans le code. | **Corrigé** : les dégradés sont trois matériaux et leurs instances, les matériaux se modifient dans l’éditeur. **Conservé** : les particules des cases, 0,19 ms par image. Un nouvel effet se crée dans Niagara. `ee910a4` `c6cb1d0` | [Guide des performances](PERFORMANCES.md#moteur) |
| <a id="c15"></a>15 | Peu de contrôles, minuteurs maison. | **Corrigé.** Un effectif faux, un asset absent ou un gène perdu se signalent. Une trentaine de minuteurs `Evo_` se lisent dans Unreal Insights. `c6cb1d0` | Trace d’une partie |

## Sauvegardes et reprises

| N° | En cause | Fait | Preuve |
|---|---|---|---|
| <a id="c16"></a>16 | « Restaurée » annoncé avant l’écriture. | **Corrigé.** Un changement de la liste n’est annoncé qu’une fois écrit. Refusé, il est annulé et la page dit pourquoi. `0cfe14a` | `Evolution.Sauvegardes.Disque` |
| <a id="c20"></a>20 | Une météorite payée disparaissait à la reprise. | **Corrigé.** Elle garde le temps qui lui reste et tombe une seule fois. `7eedf8e` | `Evolution.Sauvegardes.Reprise` |
| <a id="c21"></a>21 | Le droit d’annuler un relief revenait ou se perdait à la reprise. | **Corrigé.** Il garde ses secondes restantes. Inconnu dans une ancienne sauvegarde, il est passé. `7eedf8e` | `Evolution.Sauvegardes.Reprise` |
| <a id="c22"></a>22 | Des génomes historiques échappaient à la migration. | **Corrigé.** Changements de forme et jalons suivent leurs gènes. `7eedf8e` | `Evolution.Sauvegardes.AnciennesVersions` : gènes permutés, un gène ajouté |
| <a id="c26"></a>26 | La reprise effaçait le reste d’un bonus de mutation. | **Corrigé.** Un temps nul ne change plus rien. `7eedf8e` | `Evolution.Sauvegardes.Reprise` |
| <a id="c27"></a>27 | Le récit divergeait après une reprise. | **Corrigé.** Les cumuls et leur échéance sont gardés. `7eedf8e` | `Evolution.Sauvegardes.Reprise` : récit comparé champ par champ |
| <a id="c31"></a>31 | « Premier jour » ouvrait le dernier moment quand l’écran de chargement manquait. | **Corrigé.** Un seul chemin, avec ou sans écran. Un modèle illisible est refusé avant de quitter le monde. `ef51fc7` | `Evolution.Gameplay.Depart` |
| <a id="c32"></a>32 | Le meilleur résultat d’un modèle restait introuvable. | **Corrigé.** Une seule fonction calcule la clé, les anciens records sont retrouvés. `ef51fc7` | `Evolution.Gameplay.Depart` |

## Règles du vivant et du temps

| N° | En cause | Fait | Preuve |
|---|---|---|---|
| <a id="c23"></a>23 | Le refroidissement dépendait de la vitesse de la machine. | **Corrigé.** Les objectifs sont jugés à pas fixes. `7eedf8e` | `Evolution.Gameplay.Horloge` : même pas à 10, 30, 60 et 120 images/s, de ×1 à ×100 |
| <a id="c24"></a>24 | Glaciation commençait avec −0,72 °C déjà appliqués. | **Corrigé.** 0 °C au premier pas. `7eedf8e` | `Evolution.Gameplay.Depart` |
| <a id="c25"></a>25 | La récompense de biodiversité dépendait de la fréquence de lecture. | **Corrigé.** Elle paie le temps vécu par les espèces établies. `7eedf8e` | `Evolution.Gameplay.Horloge` |
| <a id="c28"></a>28 | Une source de chaleur aidait l’activité sans protéger du froid. | **Corrigé.** Elle réchauffe le corps entier, dès la pose. `d181df5` | `Evolution.Environnement.Chaleur` |
| <a id="c29"></a>29 | Un parent juste en énergie retirait ses petits jusqu’à en avoir d’assez légers. | **Corrigé.** La portée est décidée sur les parents puis tirée une fois. Le biais de taille passe de −0,0187 à +0,0002. `ecf778d` | `Evolution.Experiences.Naissances`, 60 parties |
| <a id="c30"></a>30 | Un hybride cessait d’empêcher la séparation à la mort d’un parent. | **Corrigé.** Les gènes d’un parent mort restent connus tant qu’il a un petit vivant : 24 séparations sur 72, puis 0 sur 47. `ecf778d` | `Evolution.Experiences.Naissances` |
| <a id="c33"></a>33 | L’aperçu d’habitabilité comptait autrement que la simulation. | **Corrigé.** Un seul calcul du bilan, annoncé comme une estimation. `d181df5` | `Evolution.Environnement.Chaleur` : bilan annoncé et bilan appliqué égaux |

## Tests

| N° | En cause | Fait | Preuve |
|---|---|---|---|
| <a id="c11"></a>11 | 164 scripts, 143 commandes et des lanceurs PowerShell, invisibles pour Unreal. | **Corrigé.** Tout est dans l’Automation Test Framework, l’ancien dispositif est retiré. `6d20ef0` à `79b962e` | [Guide des tests](TESTS.md) |
| <a id="c17"></a>17 | Un premier « PASSED » suffisait, même après une interruption. | **Corrigé.** Le moteur rend le verdict. Délai dépassé, erreur ou arrêt sont des échecs. | Chaque cas provoqué puis constaté |
| <a id="c18"></a>18 | L’empreinte de la simulation oubliait des délais, des sens et des bonus. | **Corrigé.** Deux mondes se comparent champ par champ, en trois parts : biologie, règles, récit. Le premier écart est nommé. | `Evolution.Rapide.Comparaison` : un sens, un délai et un événement changés sont chacun reconnus |
| <a id="c34"></a>34 | Trois compromis génétiques étaient admis sans mesure. | **Corrigé.** Sociabilité, prudence et agressivité sont mesurées. `79b962e` | `Evolution.Genetique.Comportements` |

<a id="trouvailles"></a>

## Trouvés en chemin

| En cause | Fait |
|---|---|
| L’arbre de recherche et les premières fois de la collection ne répondaient pas à la souris, la petite planète non plus. | Corrigé. `0bb0512` |
| Une piste de recherche ne retrouvait pas l’outil qu’elle ouvre quand il a des réglages. | Corrigé. `0576394` |
| La meilleure partie d’une planète disparaissait des résultats après huit parties plus récentes. | Corrigé. `0576394` |
| La carte des enjeux arrêtait un clic pendant qu’elle se plaçait. | Corrigé. `0bb0512` |
| Fermer la fenêtre moins de cinq secondes après une sauvegarde automatique perdait ce qui avait été vécu depuis : cinq minutes de planète à ×100. | Corrigé. La planète est gardée telle qu’on la quitte. Test `Evolution.Interface.Parcours` |
| Une pièce qui apparaissait pendant le dessin de l’interface provoquait une alerte du moteur et un à-coup. | Corrigé pour toutes les pages. `142500b` |
| Les défis de l’Archipel et du Dernier refuge ne se perdaient plus sans joueur après la correction des naissances. | Nouvelle planète pour chacun, règles du vivant inchangées. `ecf778d` |

<a id="decisions"></a>

## Décisions rendues

1. **Retouches.** Les assets de `Content` sont la référence. Aucune commande ne les réécrit.
2. **Périphériques.** Menus et pages au clavier et à la manette, planète à la souris et au clavier. Common UI sera reconsidéré pour une version console.
3. **Reprendre à l’identique.** Même biologie, mêmes règles et même récit, au même pas.
4. **Règles du vivant.** Une source de chaleur est un refuge. Un hybride vivant empêche la séparation, même après la mort d’un parent.

La [régulation thermique](MONDE.md#thermique) reste à trancher avant les organes sensoriels, voir la [feuille de route](../ROADMAP.md#travail).

<a id="limites"></a>

## Limites

- Tout a été vérifié sur une seule machine (Windows 11, Ryzen 7 9800X3D, RTX 5070 Ti). Les performances du jeu empaqueté n’ont pas été mesurées.
- La manette a été éprouvée par des touches envoyées au jeu, sans manette en main.
- Personne n’a encore joué une longue partie avec cette version. Les tests ne disent pas si elle plaît.
- À chaque reprise, les conseils du début de partie se répètent, comme avant. Les options permettent de les couper.
