---
title: Dans ton DAW
description: Charger le plugin dans FL Studio, suivre sa lecture et échanger des notes dans les deux sens.
source: 78cedae0e3c2
---

## Charger le plugin dans FL Studio

1. Copie `Music Box 2.vst3` dans `C:\Program Files\Common Files\VST3\`, ou ajoute son dossier à *Options → Manage plugins → Plugin search paths*.
2. Dans *Manage plugins*, clique sur **Find installed plugins**.
3. Ajoute **Music Box 2** comme instrument (*Channel rack → Add*). Il reçoit les notes du piano roll ou du clavier MIDI et les montre dans tous les onglets.

## Glisser le MIDI vers une piste

Attrape un bouton et lâche-le sur une piste du DAW, comme un `.mid` venu de l'explorateur. Dans FL Studio, lâche-le sur un canal du **Channel rack**, sur le **piano roll** ou sur le fond de la fenêtre (Maj saute la fenêtre d'import, Alt la force).

- Onglet **Composition**, section **Glisser vers le DAW** : **Tout** (une piste par ligne, avec les voix de l'onglet Rythmes envoyées à la composition), **Accords**, **Mélodie** ou **Basse**. Le bouton **MIDI…** de la barre du haut se glisse aussi, et dépose tout.
- Onglet **Blocs mélodiques** : **Vers le DAW** glisse la ligne affichée, ou le bloc choisi.

Chaque ligne garde sa place depuis le début du morceau, et le fichier contient le tempo et la mesure. Les notes suivent les réglages de la [sortie MIDI microtonale](microtonal-midi.md).

## Suivre la lecture du DAW

Le bouton **DAW**, à côté du tempo dans **Composition** et à côté de la lecture dans **Rythmes**, cale le plugin sur le transport de l'hôte.

- Play et Stop du DAW jouent la composition, ou les voix du rythme en boucle, au **tempo** du DAW et depuis sa **position**. Déplacer le curseur, boucler une zone ou automatiser le tempo est suivi à l'échantillon près.
- Le morceau commence à la mesure 1 du DAW. Un **clic droit** sur le bouton le fait commencer à la mesure où se trouve le curseur du DAW.
- **Boucle** répète la composition jusqu'à l'arrêt du DAW.
- L'accord entendu est sélectionné, et les modifications s'entendent sans arrêter la lecture.
- DAW arrêté, le Play du plugin marche encore, au tempo du DAW.
- Un seul onglet suit le DAW à la fois. Pour entendre les rythmes et la composition ensemble, coche **Jouer avec la composition** dans Rythmes.

Cela marche fenêtre fermée et pendant l'export du DAW, et le réglage est enregistré avec le projet.

Dans FL Studio, utilise le mode **Song** : en mode *Pattern*, la position repart de zéro à chaque tour du pattern, et seul le début du morceau est joué. L'application autonome n'a pas ce bouton, puisqu'elle n'a pas de DAW à suivre.

## Envoyer ses notes à un autre instrument

1. Dans le wrapper du plugin, ouvre l'onglet *Settings* (icône engrenage) et donne un numéro au **port de sortie MIDI**.
2. Mets le même numéro au **port d'entrée MIDI**, dans les réglages du wrapper de l'instrument cible.
3. En 19 ou 31-TET, choisis comment les notes sont accordées avec le bouton **MIDI** de l'en-tête : voir [MIDI microtonal](microtonal-midi.md).

## Analyser un son du DAW

Le plugin a une entrée audio stéréo optionnelle, désactivée par défaut. Route la piste de mixage de la source vers elle (*wrapper → Processing*, ou un envoi sidechain vers la piste du plugin) pour observer un vrai instrument dans l'onglet [Spectre harmonique](timbre.md#spectre-harmonique), ou pour mesurer son timbre dans [Dissonance](timbre.md#dissonance-et-timbre).
