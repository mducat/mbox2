---
title: L'onglet Composition
description: Écrire des accords, changer leurs notes, choisir un accompagnement et organiser la forme.
source: d13128a11fa1
---

![L'onglet Composition : portée, tablature et suggestions pour le prochain accord](/img/composition-fr.webp)

La **barre du haut** concerne tout le morceau : lecture, tempo, DAW, mesure, boucle, son et accompagnement, puis **Saisir…**, **Moduler…** et **MIDI…**. Le **menu de gauche** est fait de sections, une seule ouverte à la fois. Leurs titres suivent la sélection : « Gammes sur G7 ».

Sous la portée n'apparaissent que les affichages activés dans **Affichage et analyses**.

## Saisir des accords en texte

**Saisir…**, onglet *Accords*, prend une progression tapée en symboles d'accords : `Ebm7 Em7 GbM7 Bb7sus4`.

- Sans barres de mesure, chaque accord dure une mesure. Avec des barres, les accords d'une mesure se la partagent : `| Dm7 G7 | Cmaj7 |`.
- `%` répète la mesure précédente. `/` ou `.` après un accord le prolonge d'une part de la mesure : `| C / G7 . |`.
- Les accords vont à la fin, après l'accord sélectionné, ou à la place de la progression. Ce qui n'a pas pu être lu est indiqué.

## Saisir des accords en tablature

**Saisir…**, onglet *Tablature*, montre la même tablature de trois façons :

- **Les cases :** une colonne par accord, une ligne par corde. Tape une case (deux chiffres de suite : `12`), `x` ou Suppr pour étouffer la corde, les flèches pour te déplacer, Entrée pour l'accord suivant. Le nom de l'accord s'affiche au-dessus au fur et à mesure (un clic le joue), sa durée au-dessous (un clic la change).
- **Le manche :** un clic pose ou lève un doigt de l'accord choisi.
- **Le texte :** une tablature collée, une ligne par corde, ou des doigtés depuis la corde grave, avec ou sans noms et barres de mesure : `x02210 320003`, `| Am x02210 G 320003 | C x32010 |`, `x-10-12-12-11-10`.

Dans une tablature collée, les chiffres d'une même colonne sonnent ensemble, un arpège forme un seul accord, un accord répété est tenu, et la place dans la mesure donne la durée. Les notes seules de la mélodie sont laissées de côté. Les lettres au début des lignes choisissent l'accordage (Drop D, DADGAD, basse, ukulélé…).

**Insérer** écrit les accords avec exactement ces notes et ces doigtés. Dans un autre tempérament, les numéros sont les frettes d'un manche dans ce tempérament ; **Convertir depuis 12-TET** y transpose une tablature de guitare ordinaire.

## Changer les notes d'un accord

La section **Accord sélectionné** règle la durée, le voicing, l'octave et le jeu de l'accord. **Notes…** ouvre une grille de tous les intervalles au-dessus de la fondamentale, ceux de l'accord allumés. Un clic en ajoute ou en retire un, et l'accord change de nom : C, + b7 = C7, + 9 = C9, + 13 = C13.

Le rôle de chaque note est écrit dessous. Les notes optionnelles (la quinte, la fondamentale d'un accord de septième, la 9e et la 11e d'un accord de 13e) peuvent partir sans changer le nom. Changer de voicing garde les intervalles ajoutés.

## Doigtés et tablature

Les accords dont tu n'as pas choisi le doigté en reçoivent un automatiquement, de deux façons :

- **Auto : les plus faciles** prend des positions simples, avec peu de déplacements de la main.
- **Auto : proches de la portée** garde les notes écrites, aux mêmes octaves, avec la même basse et la même note du haut. Quand la main ne peut pas toutes les prendre, le doigté le plus proche est retenu, la basse et la note du haut comptant plus que les voix intérieures.

Le panneau indique combien de notes de la portée sont jouées et liste d'autres doigtés. **Exporter…** écrit les diagrammes et la tablature en PDF, PNG, SVG ou texte.

## Accompagnement

Le menu d'accompagnement, à côté du son, choisit comment **Play** joue les accords :

| Style | Ce qu'il joue |
|---|---|
| **Accords plaqués** | chaque accord tenu (par défaut), ou répété à chaque temps |
| **Arpèges** | montant, ou montant-descendant, en croches, tenu comme avec la pédale |
| **Basse d'Alberti** | grave, aigu, milieu, aigu |
| **Basse et accords (pompe)** | basse sur 1 et 3, voix supérieures sur 2 et 4 |
| **Comping jazz** | le rythme Charleston : 1, puis le « et » de 2 |
| **Strumming guitare** | bas, bas-haut, haut-bas-haut ; les coups vers le haut laissent la basse |
| **Accords arpégés, trémolo** | notes égrenées du grave à l'aigu, ou en alternance rapide |
| **Rythme du morceau** | ce que le compositeur a écrit, pour les morceaux de la [bibliothèque](library.md) |

**Jeu**, dans *Accord sélectionné*, arpège un seul accord ou le met en trémolo. La portée écrit ce qui est vraiment joué ; décoche **Rythme joué** dans *Affichage et analyses* pour voir chaque accord en un bloc tenu.

## Forme

Avec **Forme**, le morceau se découpe en sections : A, B, A', pont, intro, couplet, refrain, coda… Une section commence sur un accord, va jusqu'à la suivante, et suit ses accords quand on en insère ou en supprime.

- **Section ici**, ou un clic droit sur un accord → **Commencer une section ici**, en commence une. La lettre suivante est proposée.
- **Jouée** répète une section jusqu'à quatre fois, avec des barres de reprise sur la portée.
- **Dupliquer** copie la section à la fin du morceau, avec les notes écrites dessus, pour construire un AABA à partir d'un A.
- **Retirer** enlève la séparation ; les accords restent.

Les phrases de 4 ou 8 mesures sont marquées au-dessus des accords avec leur cadence. Le panneau nomme la forme (AABA, ternaire, rondo, couplet et refrain…), compte les mesures avec les reprises, et décrit chaque section : tonalités, cadences, périodes, fin close ou suspendue, ressemblance avec les sections précédentes.

Ces découpes restent dans un seul espace de travail. Pour écrire les parties d'un morceau séparément, voir [Projets et sections](projects.md).
