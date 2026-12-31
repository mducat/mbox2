---
title: Spectre et timbre
description: Voir les partiels d'un accord, entendre où ils battent, et trouver la gamme qui convient à un son.
source: aa15b131020c
---

## Spectre harmonique

L'onglet **Spectre harmonique** décompose le son en partiels.

- À gauche, un spectrogramme défile ; à droite, le spectre du moment. Par-dessus : les partiels théoriques des notes actives (une couleur par note), ceux qu'elles partagent (cercles jaunes) et les pics détectés (points blancs).
- **Onde** montre la forme d'onde, immobile sur quatre périodes de la note la plus grave.
- **Interférences** montre la somme de toutes les ondes de l'accord au fil du temps. Dessous, pour chaque paire de partiels proches de deux notes, le vert dit où ils s'additionnent et le rouge où ils s'annulent. La vitesse de l'alternance est le battement, en Hz. Compare 12-TET et 31-TET : les battements ralentissent quand les intervalles s'approchent de l'intonation juste.
- En bas, la fondamentale virtuelle de l'accord, sa rugosité et le nombre de partiels communs.

Le signal se choisit en haut à gauche :

- **Synthé interne** joue les notes reçues en MIDI et celles cliquées dans les onglets, dans le tempérament courant. Il est muet tant que **Audible** n'est pas coché. **Partiels** règle son nombre d'harmoniques.
- **Entrée sidechain** analyse un vrai instrument : voir [Dans ton DAW](daw.md#analyser-un-son-du-daw).

## Dissonance et timbre

Quels intervalles, et donc quelle gamme, conviennent à un son ? L'onglet **Dissonance** trace la **courbe de dissonance** de Sethares : la rugosité entre deux notes, de l'unisson à un peu plus d'une octave. Elle a un creux partout où des partiels des deux notes se rejoignent. Avec des sons harmoniques, les creux sont les rapports justes (3/2, 5/4…) ; avec une cloche ou un gong, ils tombent ailleurs.

- **Timbres** de la note grave et de la note aiguë : harmonique, piano et guitare de Music Box, clarinette, cloche d'église, barre métallique, renat thaï et bonang. Les deux peuvent différer : une voix et un bonang donnent à peu près le slendro. **Étirement** écarte ou resserre les partiels.
- **Mesurer un son** relève les partiels d'une note dans un fichier audio, ou sur l'entrée sidechain.
- Sur la **courbe**, les points verts sont les intervalles consonants et les traits orange les pas du tempérament courant. Un clic fait entendre l'intervalle avec ces timbres.
- Glisse un **partiel** de la note grave pour changer sa fréquence et son niveau (il s'accroche aux multiples entiers, sauf avec Maj). Un double-clic en ajoute un, un clic droit le retire.

À droite, les **intervalles consonants** avec le pas le plus proche du tempérament courant, la **gamme du timbre**, faite des creux les plus profonds, et les **divisions égales** qui s'en approchent le mieux. **Utiliser** fait de cette gamme le tempérament de toute l'application, et le [bouton Scala](tunings.md#fichiers-scala) peut ensuite l'exporter.
