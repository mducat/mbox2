---
title: MIDI microtonal
description: Envoyer du 19-TET, du 31-TET ou de l'intonation juste à un synthé externe avec MPE, pitch bend, MTS ou MTS-ESP.
source: abe567cbdc87
---

Le MIDI ne connaît que 128 touches, à un demi-ton l'une de l'autre. Le bouton **MIDI** de l'en-tête choisit comment les notes du tempérament arrivent à un synthé. Le réglage vaut pour les notes cliquées dans les onglets **et** pour les exports MIDI, et il est enregistré avec le projet.

## Quel mode choisir

Si ton synthé est compatible MTS-ESP (Surge XT, Vital…), **Touches mappées** est le plus simple. Sinon, prends **MPE**, ou **Pitch bend multicanal**.

| Mode | Ce qui est envoyé | Côté synthé | Précision |
|---|---|---|---|
| **12-TET arrondi** | la touche la plus proche | n'importe lequel | jusqu'à ±50 cents |
| **Pitch bend multicanal** | touche la plus proche et pitch bend, un canal par note (le canal 10 est sauté) | multitimbral, même son sur ces canaux, même plage de bend | 0,01 cent à ±2 demi-tons |
| **MPE** | zone basse : maître 1, notes sur 2 à 16, plage ±48 | un synthé MPE (Surge XT, Vital, Pigments, Equator, Kontakt…) | 0,3 cent |
| **MTS SysEx** | un canal ; un message d'accord en temps réel avant chaque note | un synthé qui lit le MIDI Tuning Standard (Surge XT, Pianoteq, matériel), dans un hôte qui transmet les SysEx | 0,003 cent |
| **Touches mappées** | une touche par note : do central sur 60, N touches par octave | accordé par **MTS-ESP** ou par l'export Scala `.scl` + `.kbm` | exacte |

Le panneau indique ce qu'il faut régler sur le synthé et la précision obtenue dans le tempérament courant. **Renvoyer la configuration** répète les plages de bend et la zone MPE, ce qui est utile après avoir chargé le synthé.

## MTS-ESP

En mode **Touches mappées**, le plugin peut être le maître MTS-ESP de la session et accorder tous les synthés compatibles. Il faut pour cela la bibliothèque `libMTS` d'ODDSound, gratuite et installée avec MTS-ESP Mini. Si elle manque, ou si un autre maître est déjà actif, le panneau le dit, et l'[export Scala](tunings.md#fichiers-scala) prend le relais.

## Les fichiers

Dans un fichier exporté, chaque piste est encodée seule. En pitch bend ou en MPE, elle utilise toute la plage de canaux : compte un synthé par piste. L'import MIDI relit ces fichiers et retrouve les notes du tempérament.
