---
title: Vidéo
description: Transformer un son en formes animées et les écrire en MP4, jusqu'en 4K.
source: 96344d5b5d67
---

L'onglet **Vidéo** dessine des formes à partir des notes et du spectre d'un son, et les écrit dans un fichier **MP4** avec le son.

## Faire une vidéo

1. **Choisir un son…** ouvre un fichier audio (WAV, AIFF, FLAC, OGG ou MP3, 30 minutes au plus), prend l'enregistrement de l'onglet Analyse audio, ou la composition telle que Play la joue. Après avoir modifié la composition, choisis-la à nouveau.
2. Prends un **motif** dans la bibliothèque, en bas.
3. Règle-le à droite. La page *Motif* a les réglages communs à tous (couleurs, réaction au son, halo, mouvement), puis ceux du motif choisi. Un double-clic sur un curseur le remet à sa valeur de départ.
4. La page **Effets** retouche l'image finie : objectif (kaléidoscope, ondulation, zoom des graves, glitch…), couleur, et texture (vignette, grain, lignes d'écran). **Ambiance** a des combinaisons toutes prêtes.
5. **Lancer un rendu…** ajoute la vidéo à une file : paysage, portrait ou carré, jusqu'en 4K, à 30 ou 60 images par seconde. Les rendus continuent en tâche de fond même fenêtre fermée, sauf si le plugin est retiré du projet.

Sous Windows, les encodeurs du système sont utilisés : rien à installer, sauf le *Media Feature Pack* sur les éditions N. Sous Linux et macOS, il faut la commande `ffmpeg`.

## Les motifs

| Famille | Motif | Ce qu'il montre |
|---|---|---|
| Spectre | Halo | le spectre autour d'un cercle, son passé en ondes |
| Spectre | Spirale des octaves | un tour par octave : une note et ses octaves sur le même rayon |
| Spectre | Relief | les dernières secondes du spectre en montagnes |
| Spectre | Tunnel | le spectre en kaléidoscope, le passé au fond |
| Spectre | Plaque de Chladni | les lignes immobiles d'une plaque qui vibre, un mode par zone du spectre |
| Spectre | Éclosion | une fleur par attaque, aux couleurs des notes |
| Spectre | Égaliseur | une barre par bande de fréquences, avec crêtes et reflet |
| Spectre | Étincelles | une fontaine où chaque fréquence lance les siennes, un feu d'artifice par attaque |
| Spectre | Lave | une goutte par zone du spectre, qui gonfle et se fond dans ses voisines |
| Spectre | Planète 3D | une boule dont chaque région se soulève avec sa fréquence |
| Spectre | Ville 3D | des tours, les graves au centre et les aigus en périphérie |
| Spectre | Nœud 3D | un tube noué qui gonfle là où sa fréquence sonne |
| Particules | Galaxie 3D | des milliers d'étoiles, les graves au cœur, une onde par attaque |
| Particules | Attracteur 3D | des particules emportées par un courant chaotique, écartées par leur fréquence |
| Particules | Tornade 3D | un entonnoir, les graves au sol et les aigus au sommet |
| Particules | Océan 3D | le son tombe au centre et s'éloigne en vagues |
| Particules | Hyperespace 3D | des étoiles foncent vers l'écran et s'étirent quand leur fréquence sonne |
| Particules | Métamorphose 3D | un nuage passe de la sphère au tore, au cube et à la double hélice |
| Particules | Supernova 3D | chaque attaque fait exploser une étoile |
| Accords | Polygones d'accords | chaque accord relie ses notes sur le cercle, les précédents s'enfoncent derrière |
| Accords | Tonnetz | les triangles des accords s'allument sur le réseau |
| Accords | Rosace | une roue par note, nette sur une consonance, brouillée sur un accord tendu |
| Accords | Fractale d'accord | l'accord, puis le même transposé sur chacune de ses notes, et ainsi de suite |
| Voix | Lignes des voix | le temps défile, une ligne par voix ; la suite apparaît en pâle |
| Voix | Glissements | chaque note glisse vers sa place dans l'accord suivant |
| Voix | Tresse | les voix en fils tendus d'accord en accord |
| Tempérament | Étoiles d'intervalles | chaque intervalle répété jusqu'à se refermer : `{12/4}` fait des triangles, `{31/10}` une étoile à 31 branches |
| Tempérament | Mosaïque | une rosace de losanges, une tuile par paire de notes |
| Tempérament | Quasi-cristal | une onde par note du tempérament, un ordre qui ne se répète jamais |
| Tempérament | Tore | les notes sur un anneau où quintes et tierces sont voisines |

Les motifs *Particules*, et ceux de l'Égaliseur au Nœud 3D, ne suivent que les fréquences. Les motifs *Tempérament* et la fractale d'accord tirent leur forme du tempérament lui-même : la même musique dessine autre chose en 12, 19 ou 31 notes.

Dans la famille *Voix*, les accords sont repérés dans le son et chaque note va à l'accord suivant avec le plus petit mouvement total. L'octave réelle de chaque voix n'est pas connue.

Il existe aussi un [rendu en ligne de commande](development.md#motifs-et-effets-video).
