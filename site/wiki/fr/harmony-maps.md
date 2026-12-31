---
title: Cartes de l'harmonie
description: "La carte tonale, le cercle des quintes, le Tonnetz et l'espace 3D des accords."
source: aa3e6d94d2ed
---

## Carte tonale

![La frise de la carte tonale : les accords placés sur les lignes de tonique, sous-dominante et dominante](/img/carte-tonale-fr.webp)

La carte place chaque accord de la tonalité selon sa fonction : tonique, sous-dominante ou dominante. **Cible** met la tonique au centre, avec les accords de la tonalité sur l'anneau intérieur, puis les emprunts, puis les dominantes secondaires et les accords chromatiques. **Colonnes** montre les trois fonctions côte à côte.

- Clique sur un accord pour l'entendre et l'ajouter à la progression. Clic droit, ou Ctrl+molette, pour son renversement.
- **Mouvements** trace des flèches vers les accords qui suivent d'habitude, selon leur force.
- **Enchaînement…** dessine une progression courante comme un trajet numéroté, à jouer ou à ajouter.
- **Moduler vers…** entoure les accords pivots vers un ton voisin et trace le chemin. *Plan détaillé, autre tonalité…* ouvre [Planifier une modulation](chords.md#planifier-une-modulation).

### Analyse

**Analyse** retrace une progression sur la carte : celle qui est ouverte dans les autres onglets, ou une progression célèbre de la liste. Rien n'est modifié dans ce mode.

Quand le projet a des sections, la liste contient aussi le morceau complet et chaque section. Choisis-en une pour continuer à l'étudier pendant que tu en écris une autre dans **Composition**, par exemple avec la carte dans [sa propre fenêtre](getting-started.md#un-onglet-dans-sa-propre-fenetre). Elle n'est redessinée que si ses propres accords changent.

- La **Frise** se lit de gauche à droite, chaque accord sur la ligne de sa fonction et dans sa tonalité. Les tonalités sont notées au-dessus, les progressions célèbres et les ii – V au-dessous ; clique sur l'une d'elles pour n'étudier que ce passage.
- **Cible** et **Colonnes** montrent le même trajet sur la carte. Chaque accord porte ses numéros dans la progression, et la couleur de chaque flèche dit le genre de mouvement : fort, fréquent, rompu, retour de la dominante vers la sous-dominante, autre.
- **Accord par accord :** ‹ et ›, un clic sur un accord, ou **Écouter** pour avancer avec le son. La carte change de tonalité d'elle-même quand la progression module.
- La liste donne le degré dans la tonalité locale, le mouvement qui mène à l'accord, les pivots, cadences, emprunts et dominantes secondaires. Glisse sur plusieurs accords pour n'étudier que ceux-là.
- **Passages** liste les tonalités, les progressions célèbres, les ii – V – I et les cadences. La barre T / SD / D montre la part du temps passée dans chaque fonction.

## Cercle des quintes

Montre les notes jouées sur le cercle des quintes du tempérament courant, reliées en polygone, avec la tonalité et le nom de l'accord. Un clic sur une note l'allume ou l'éteint.

## Tonnetz

![Le Tonnetz : un réseau de triangles et le trajet d'une progression](/img/tonnetz.webp)

Le Tonnetz place les notes sur un réseau triangulaire, quintes vers la droite et tierces majeures en diagonale. Chaque triangle est une triade, majeure vers le haut et mineure vers le bas. Deux triangles voisins partagent deux notes, donc une seule voix bouge de l'un à l'autre :

| Transformation | Exemple |
|---|---|
| **P** (parallèle) | do ↔ do mineur |
| **L** (sensible) | do ↔ mi mineur |
| **R** (relatif) | do ↔ la mineur |
| **N** = RLP | do ↔ fa mineur |
| **S** = LPR | do ↔ do♯ mineur |
| **H** = LPL | do ↔ la♭ mineur |

- La triade courante est allumée et ses voisines portent leur lettre. Les triades de la tonalité sont plus claires.
- Les boutons P, L, R, N, S et H transforment la triade courante. Avec **Enchaîner dans la progression**, le résultat est inséré après l'accord sélectionné : tu composes en marchant sur le réseau.
- Clic sur un triangle pour le jouer, Maj+clic pour l'insérer.
- La progression est tracée sur le réseau, chaque pas étiqueté par son mot P/L/R le plus court.

Le réseau est bâti sur les quintes et les tierces du tempérament. En 24-TET, les quintes n'atteignent qu'un pas sur deux : il y a deux familles de triades sans chemin entre elles. Les tempéraments dont les tierces majeure et mineure ne s'additionnent pas en une quinte, comme le 22-TET, n'ont pas de Tonnetz.

## Espace des accords 3D

![L'espace des accords de trois notes en 3D](/img/espace-accords.webp)

Chaque accord de trois notes est un point d'un prisme triangulaire, l'orbifold décrit par Dmitri Tymoczko dans *The Geometry of Musical Chords* (Science, 2006). Il y en a 364 en 12-TET.

- L'axe vertical est la transposition. Le haut rejoint le bas après un tiers de tour.
- Les accords augmentés sont sur l'axe central, les majeurs et les mineurs tournent autour, les accords à note doublée sont sur les faces et les unissons sur les arêtes.
- La distance entre deux points est la taille de la conduite des voix qui les relie. Les traits fins joignent les accords à un pas de distance.

Les notes jouées allument tous les accords de trois notes qu'elles contiennent, et la progression est tracée en orange. Un clic sur un point le joue. Glisse pour tourner, Maj ou clic droit pour déplacer, molette pour zoomer, double-clic pour recentrer.

**Transformations P/L/R** relie chaque triade majeure à ses trois voisines (P rose, L cyan, R jaune), qui forment une chaîne autour de l'axe.
