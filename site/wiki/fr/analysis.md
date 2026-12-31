---
title: Analyser un morceau
description: "Tension, fautes de conduite des voix, lecture schenkérienne, statistiques, ensembles de notes et séries."
source: d59bbbf5d935
---

Les trois premières analyses sont dans la section **Affichage et analyses** de l'onglet Composition, les autres dans le groupe **Analyser**. Pour suivre une progression sur une carte, voir la [carte tonale](harmony-maps.md#analyse).

## Tension

**Tension** montre sous la portée une bande avec la tension de chaque accord, mélange de deux mesures :

- La **rugosité** (partie sombre) : combien les partiels des notes frottent entre eux, selon la courbe de Plomp et Levelt formulée par Sethares. Elle suit le vrai tempérament, le voicing et le son choisi.
- La **tension tonale** (partie claire) : tonique < sous-dominante < dominante, augmentée par les septièmes, les renversements, les dominantes secondaires, les emprunts et accords chromatiques, et par l'éloignement de la tonalité principale.

Le curseur **Fonction ↔ Rugosité** règle le mélange. Survole une colonne pour en voir les raisons.

La **courbe jaune** est la tension que tu veux. Dessine-la en glissant sur la bande, ou choisis une forme. **Prochain accord** classe alors ses suggestions selon leur proximité avec la courbe, et **Compléter** écrit des accords jusqu'au bout de la courbe, en revenant à la tonique.

## Fautes de conduite des voix

**Fautes** vérifie la conduite des voix de la progression telle qu'elle est écrite, et celle des lignes écrites à la main. Les notes en cause sont entourées et reliées, en rouge pour une faute, en orange pour un avertissement. **Tout voir** explique chaque cas : ce qui se passe, pourquoi c'est un problème et comment le corriger.

| Règle | Gravité |
|---|---|
| Quintes, octaves ou unissons parallèles, entre deux voix quelconques | faute |
| Quintes ou octaves par mouvement contraire | avertissement |
| Quinte ou octave directe (voix extrêmes, soprano par saut) | avertissement |
| Sensible qui ne monte pas à la tonique | faute à une voix extrême, avertissement à une voix intérieure (permis si elle descend sur la quinte de I) |
| Sensible doublée dans un accord de dominante | faute |
| Septième qui ne descend pas par degré conjoint | faute |
| Chevauchement : une voix dépasse la note précédente de sa voisine | avertissement |
| Plus d'une octave entre deux voix supérieures voisines | avertissement |
| Saut de plus d'une octave, triton mélodique | avertissement |

Les voix sont les notes de chaque accord, de la plus grave à la plus aiguë. Quand deux accords n'ont pas le même nombre de notes, seules la basse et le soprano sont comparées.

## Schenker

Le menu **Schenker** lit la mélodie (ou la voix supérieure des accords) comme une analyse schenkérienne simplifiée, et la dessine sur la portée :

- **Ligne fondamentale (Urlinie) :** la descente par degrés conjoints de ^3, ^5 ou ^8 à la tonique, cerclée de violet. Un morceau qui s'arrête sur la dominante donne une interruption.
- **Arpègement de la basse (Bassbrechung) :** I – V – I sous la basse.
- **Plan moyen :** une note structurelle par harmonie, la montée initiale et les progressions linéaires, en liaisons.
- **Premier plan :** chaque ornement est nommé sous sa note (note de passage, broderie, appoggiature, retard, anticipation, échappée…) et rattaché à la note qu'il prolonge.

**Premier plan**, **Plan moyen** et **Arrière-plan** estompent les niveaux inférieurs, pour lire la réduction couche par couche. C'est une lecture mécanique, pas celle d'un analyste : une réduction plausible, à discuter. Elle demande une gamme à sept notes.

## Statistiques

L'onglet **Statistiques** résume les habitudes d'écriture du morceau :

- quelques phrases sur ce qui ressort ;
- les **hauteurs** : combien de temps chacune sonne, dans l'ordre chromatique ou des quintes, notes de la gamme en bleu ;
- les **intervalles mélodiques** de la mélodie ou de la basse, avec la part des mouvements conjoints, des sauts et des notes répétées, et l'ambitus ;
- les **mouvements de fondamentale** selon Schoenberg (forts, superforts, faibles) et la matrice des fonctions T / SD / D ;
- les **enchaînements fréquents** de deux et trois accords : un clic sélectionne l'occurrence suivante. Dessous, qualités d'accords, origines, renversements, rythme harmonique, cadences et modulations.

## Ensembles de notes

L'onglet **Ensembles (Forte)** analyse un ensemble de notes : celles jouées ou cliquées sur le cercle, l'accord sélectionné, ou la gamme de la tonalité. Tu peux aussi taper un numéro de Forte (`4-Z15`) ou une liste de pas (`0 4 7`). Il donne :

- la **forme normale** et la **forme première** (celle de Rahn, et celle de Forte quand elle diffère) ;
- le **numéro de Forte** en 12-TET, avec le nom usuel ; dans les autres tempéraments, un numéro de catalogue bâti de la même façon ;
- le **vecteur d'intervalles**, l'**invariance** par Tn et TnI, avec les axes de symétrie sur le cercle, le **complément** et les partenaires de la **relation Z** ;
- les **sous-ensembles** de trois et quatre notes ;
- la taille des **coefficients de Fourier** : en 12-TET, f5 mesure le caractère diatonique, f3 l'hexatonique, f4 l'octatonique, f6 la gamme par tons.

Des boutons remplacent les notes par la forme première, le complément, le renversement ou un partenaire Z. En bas, chaque accord de la progression porte sa classe et l'opération qui mène au suivant (do → la mineur : T4I).

## Matrice sérielle

Le dodécaphonisme dans n'importe quel tempérament : une série de 12, 19, 31… notes, ou plus courte, et toutes ses formes.

- **Saisis** une série en numéros de pas (`0 11 7 8 3…`, `t` et `e` pour 10 et 11) ou en noms de notes. **Aléatoire** et **Tous-intervalles** en fabriquent une, et **Séries célèbres** en propose de Berg, Schoenberg, Webern et Nono.
- La **matrice** a la série en première ligne et son renversement en première colonne. P se lit depuis la gauche, R depuis la droite, I depuis le haut, RI depuis le bas. **P0 = la série** passe de la numérotation absolue à la relative.
- **Un clic sur une étiquette** sélectionne une forme et la joue ; ensuite, **Ajouter à la mélodie** (de l'onglet Harmonisation) ou **Afficher sur les instruments**. Un clic sur une case montre toutes les occurrences de la note.
- L'analyse donne les notes absentes, les intervalles successifs, les symétries et la combinatorialité hexacordale.
