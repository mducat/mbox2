---
title: Tempéraments
description: "Travailler en 19, 31 ou n'importe quel nombre de notes : comparer, explorer l'intonation juste, importer des fichiers Scala."
source: 776c6e7436a0
---

![La comparaison des tempéraments : écart de chaque intervalle juste, de 12 à 72 notes par octave](/img/temperaments-fr.webp)

Le tempérament se choisit dans l'en-tête, et tout le suit : gammes, accords, portée, clavier, manche, analyses et son. **N-TET** désigne l'octave divisée en N pas égaux ; le 12-TET est l'accord habituel du piano. Un tempérament peut aussi être une table de cents : intonation juste, tempérament historique ou fichier Scala importé.

## Comparer les tempéraments

La vue **Comparer** de l'onglet **Tempéraments** montre l'écart de chaque tempérament avec les intervalles justes, du vert (juste) au rouge (30 cents ou plus). La **limite** choisit les intervalles : 3 (pythagoricien), 5 (tierces justes 5/4), 7 (septième harmonique 7/4), 11 (intervalles neutres) ou 13.

- Un clic sur une case fait entendre l'intervalle juste, puis tempéré.
- Un clic sur un en-tête détaille un tempérament : son pas, ses écarts moyen et maximal, son meilleur et son pire intervalle, sa **cohérence** et ses **commas tempérés**. Quand 81/80 disparaît, par exemple, quatre quintes font une tierce majeure.
- **Utiliser** passe toute l'application dans ce tempérament.
- En bas, l'écart moyen de chaque N-TET de 5 à 72, en % d'un pas. Les divisions qui ressortent sont en bleu : 12, 19, 22, 31, 41, 53, 72…

## Treillis juste

**Treillis juste** est la carte des hauteurs justes autour de la tonique : quintes vers la droite, tierces majeures en haut, tierces mineures en bas. Chaque nœud a son rapport. L'accord analysé (accord sélectionné, notes jouées, gamme de la tonalité ou toute la progression) y est placé dans sa lecture juste la plus simple : do mi sol si♭ = **4:5:6:7**, avec la fondamentale commune et l'écart de chaque note tempérée.

Avec **Progression**, chaque accord garde les notes qu'il partage avec le précédent, et la **dérive** apparaît : I – vi – ii – V – I revient un comma syntonique (21,5 cents) plus bas. **Écouter juste** le joue avec sa dérive, **Juste puis tempéré** enchaîne les deux.

## Intonation adaptative

La section **Intonation** de l'onglet Composition ajuste chaque accord vers des rapports justes pendant la lecture, comme le font un chœur ou un quatuor à cordes.

- **Tempéré / Juste** change ce que tu entends tout de suite, même au milieu d'un accord. Cela vaut aussi pour l'export WAV.
- **Comparer** joue l'accord sélectionné tempéré, puis juste.
- **Justesse**, de 0 à 100 %, ne fait qu'une partie du chemin.
- **Tierces pures** utilise 5/4 et 6/5. **Septièmes pures aussi** change un accord de septième en 4:5:6:7, dont la septième est 31 cents plus basse qu'en 12-TET.
- **Stable** garde la hauteur du morceau, et une note commune à deux accords peut bouger de quelques cents. **Notes communes tenues** ne les bouge jamais, mais le morceau peut dériver.

Pour l'accord sélectionné, le panneau donne le rapport de chaque note, son écart, et les battements par seconde de l'intervalle le plus rugueux, avant et après. Les fichiers MIDI exportés restent tempérés.

## Fichiers Scala

Le bouton **Scala**, à côté du tempérament, importe et exporte le format de [Scala](https://www.huygens-fokker.org/scala/), qui compte plusieurs milliers d'accordages.

- **L'import** lit un `.scl`, avec le degré 0 sur le do central. Un `.kbm` du même nom à côté est lu aussi, pour la note du degré 0 et la fréquence de référence. Un mapping de clavier non linéaire est signalé, puis ignoré. Les gammes importées rejoignent la liste des tempéraments et sont enregistrées avec le projet.
- **L'export** écrit le `.scl` et un `.kbm` linéaire, pour un synthé qui lit Scala.

Pour jouer ces tempéraments sur un autre synthé, voir [MIDI microtonal](microtonal-midi.md).
