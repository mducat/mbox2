---
title: Mélodie et basse
description: Écrire des lignes à la main, les générer, varier un motif, créer des blocs et harmoniser une mélodie.
source: 6738297d0102
---

## Écrire à la main

Dans la section **Mélodie et basse** de l'onglet Composition, le choix **Écrite à la main** donne une portée alignée sur les accords : la mélodie en vert au-dessus, la basse en orange en dessous.

| Geste | Effet |
|---|---|
| Clic sur la portée | écrit une note de la **Valeur** choisie ; une note fantôme montre où |
| Glisser une note vers le haut ou le bas, ou ↑ ↓ | la déplace de degré en degré |
| Maj + ↑ ↓ | d'un pas du tempérament |
| Ctrl + ↑ ↓ | d'une octave |
| ← → | note précédente ou suivante |
| 1 à 4, 8, `.` | noire à ronde, croche, pointée |
| Suppr | efface la note |
| Clic droit | durée, suppression, effacer la ligne, repartir d'une ligne générée |

Chaque note appartient à son accord et le suit quand on insère, déplace ou supprime des accords. Modifier une ligne générée en fait une ligne écrite : tu peux partir d'une basse générée et la retoucher.

## Basse et contrechant générés

Les menus **Basse** et **Mélodie** écrivent aussi une ligne pour toi : une note par accord, en blanches, ou en noires (walking bass). Chacune a sa portée, se joue avec les accords, et se réécrit quand les accords, la tonalité ou le tempérament changent. **↻** propose une autre version.

Les lignes suivent les règles de conduite des voix du contrepoint tonal : notes de l'accord sur le premier temps, notes de passage et broderies par degré conjoint, sauts compensés, pas de quintes ni d'octaves parallèles avec les voix extrêmes, septièmes qui descendent et sensibles qui montent.

## Générer une mélodie

Cette section écrit des mélodies sur la grille. Réglages :

- **Contour :** arc avec climax aux deux tiers, montée, descente, vallée, une vague par phrase, ou libre.
- **Densité :** des blanches et des rondes jusqu'aux croches et doubles croches.
- **Sauts :** mélodie conjointe, ou arpèges et grands sauts, toujours compensés dans l'autre sens.
- **Registre :** grave, médium ou aigu.
- **Tension :** la mélodie monte, se resserre et ose des appoggiatures là où la [courbe de tension](analysis.md#tension) est haute.
- **Motif :** le rythme et la forme des premières mesures reviennent dans la phrase et d'une phrase à l'autre.
- **Sur :** toute la progression, à partir de l'accord sélectionné, ou seulement les accords qui n'ont pas encore de mélodie.

Quatre propositions s'affichent en petits rouleaux de piano. Un clic en joue une avec les accords ; **Écrire** la pose sur la portée de mélodie, prête à être retouchée.

## Variations de motif

**Maj+clic** sur une autre note de la ligne (ou Maj + ← →) sélectionne plusieurs notes à la suite. Les flèches déplacent alors tout le motif, et la section **Variations du motif** propose :

- le renversement tonal (miroir dans la gamme) et réel (intervalles exacts), le rétrograde, le rétrograde du renversement ;
- l'augmentation (durées doublées) et la diminution (divisées par deux) ;
- des séquences tonales et réelles, montantes ou descendantes, 2 à 6 fois ;
- des transpositions diatoniques et réelles.

Chaque carte dessine la variation sur le motif en gris. Un clic la joue ; un double-clic ou **Remplacer le motif** l'écrit à sa place, **Écrire après le motif** juste après. Ce qui vient d'être écrit reste sélectionné, pour le varier à son tour.

## Blocs mélodiques

L'onglet **Blocs mélodiques** est un rouleau de piano pour la mélodie ou la basse, avec l'autre ligne en gris, et une bibliothèque de blocs à réutiliser.

- **Écrire :** clic dans la grille pour une note, glisser une note pour la déplacer, glisser son bord droit pour sa durée, clic dessus pour l'effacer. Glisser dans le vide sélectionne (Maj+clic ajoute). ↑ ↓ déplacent d'un degré, avec Maj d'un pas du tempérament, avec Ctrl d'une octave.
- **Créer un bloc** à partir des notes sélectionnées. Il retient l'accord sur lequel il a été pris. **Nouveau** fait un bloc vide d'une mesure, à écrire dans le petit rouleau de la bibliothèque.
- **Coller :** clique sur un bloc, puis dans la grille autant de fois que tu veux ; Échap ou un clic droit arrête. **Coller à la fin** le pose après la dernière note. Le bloc remplace ce qu'il recouvre.

Comment le bloc s'adapte au collage :

| Choix | Effet |
|---|---|
| **Suit l'accord** | le bloc garde son rôle : un arpège de do collé sur fa devient un arpège de fa |
| **Dans la gamme** | transposition tonale |
| **Intervalles exacts** | transposition réelle |
| **Hauteurs exactes** | les notes telles quelles |

**Ajuster aux accords** amène aussi sur la note d'accord la plus proche les notes qui tombent sur un temps hors de l'accord.

## Harmoniser une mélodie

Dans l'onglet **Harmonisation**, tu écris une mélodie et il propose des accords dans la tonalité courante.

1. **Écris la mélodie :** clique dans la grille, joue sur le clavier MIDI (**Saisie MIDI**) ou clique sur le piano à gauche. Un clic droit sur une note change sa durée. Une mélodie trouvée par l'[analyse audio](audio-analysis.md), ou écrite dans Composition (**Harmoniser…**), peut être envoyée ici. **Détecter** devine la tonalité.
2. **Choisis le rythme harmonique :** un accord par temps, deux par mesure, un par mesure ou un toutes les deux mesures.
3. **Compare les harmonisations :** *Classique* (I, IV, V), *Fonctionnelle* (septièmes, ii – V – I), *Dominantes secondaires*, *Emprunts modaux* (iv, bVI, bVII…), *Jazz* (la mélodie peut être une 9e, une 11e ou une 13e), puis des variantes. Les notes de la mélodie sont bleues quand elles appartiennent à l'accord, rouges sinon.
4. **Ajuste :** un clic sur un accord passe au suivant possible, un clic droit ouvre la liste classée.
5. **Insère** le résultat dans la composition, à la place de la progression ou à la suite, avec un voicing sous la mélodie.
