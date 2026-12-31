# Music Box 2

Aide à la composition centrée sur la théorie musicale et ses représentations
géométriques (cercle des quintes, Tonnetz, polygones d'accords), sous forme de
plugin **VST3** / application **Standalone**, pensé pour **FL Studio**.

> État actuel : squelette. Le plugin reçoit du MIDI, le renvoie tel quel, et
> affiche les notes jouées sur le cercle des quintes avec le nom de l'accord
> reconnu.

## Architecture

```
mbox2/
├── core/                 # Bibliothèque C++20 pure (aucune dépendance JUCE ni UI)
│   ├── include/mbox/theory/
│   │   ├── PitchClass.h  # classes de hauteur sur N pas par octave, ensembles, cercle des quintes
│   │   ├── Tuning.h      # tempéraments : N-TET, tables de cents, fréquences, noms de notes
│   │   ├── JustIntonation.h # rapports justes, écarts des tempéraments, commas, cohérence, treillis, dérive des progressions
│   │   ├── AdaptiveIntonation.h # intonation adaptative : chaque accord ajusté vers les rapports justes, battements
│   │   ├── Scala.h       # import / export des fichiers Scala (.scl, .kbm)
│   │   ├── Scale.h       # gammes et modes, degrés, quantification
│   │   ├── Chord.h       # qualités d'accords, reconnaissance d'accords
│   │   ├── ChordScale.h  # gammes d'accord : quelle gamme jouer sur chaque accord, notes à éviter
│   │   ├── UpperStructures.h # triades superposées : structures supérieures (E sur G7 = G13(b9)), polyaccords (F#|C)
│   │   ├── ChordTones.h  # intervalles d'un accord : en ajouter, en retirer, renommer l'accord ; notes optionnelles (quinte, fondamentale, 9e/11e d'un 13e) et pourquoi
│   │   ├── Reharmonization.h # harmonisation d'une mélodie (plusieurs styles)
│   │   ├── NegativeHarmony.h # harmonie négative : reflet des accords et des lignes autour de l'axe tonique-quinte
│   │   ├── PieceLibrary.h     # bibliothèque de morceaux : thèmes du domaine public et exemples de style (accords, mélodie, basse)
│   │   ├── StylePiece.h       # générateur de petits morceaux complets dans un style (bossa, funk, pop, blues, swing, son, house)
│   │   ├── StyleProgression.h # grilles d'accords complètes par style (jazz, pop, modal, baroque)
│   │   ├── LineWriter.h  # basse / contrechant générés avec conduite des voix
│   │   ├── MelodyGenerator.h # mélodie générée sur la grille : contour, densité, sauts, courbe de tension
│   │   ├── VoiceLeadingCheck.h # fautes de conduite des voix (quintes parallèles, sensible...)
│   │   ├── FourPartWriting.h # harmonisation à quatre voix (SATB) : redoublements, tessitures, conduite des voix sans fautes
│   │   ├── Modulation.h  # tonalités voisines, accords pivots, plans de modulation (pivot, emprunt, enharmonie, chromatisme...)
│   │   ├── SpeciesCounterpoint.h # contrepoint par espèces (Fux) : vérification, indices, solutions
│   │   ├── Tension.h     # tension des accords (rugosité + fonction), courbe de tension, suggestions qui la suivent
│   │   ├── Schenker.h    # analyse schenkérienne simplifiée (Urlinie, Bassbrechung, niveaux de réduction)
│   │   ├── Form.h        # forme : sections (A, B, pont...), reprises, phrases et cadences par section
│   │   ├── ProjectPlan.h # plan d'un projet : arbre de groupes, de sections placées et de passages, qui suit les accords du morceau
│   │   ├── ToneRow.h     # séries (dodécaphonisme généralisé à N sons) : formes P, R, I, RI, matrice
│   │   ├── MotifVariations.h # variations d'un motif : renversement, rétrograde, séquences...
│   │   ├── FamousProgressions.h # progressions célèbres (anatole, Pachelbel, blues...) : écriture dans tout ton, reconnaissance
│   │   ├── NeoRiemannian.h # transformations P, L, R (et N, S, H), chemins, Tonnetz
│   │   ├── SetTheory.h   # théorie des ensembles : formes normale / première, numéros de Forte, vecteur d'intervalles, relation Z, Fourier (N-TET)
│   │   ├── SightReading.h # lecture de notes : partitions par exercice / niveau / clé, correction à son rythme ou en mesure
│   │   ├── PianoPractice.h # entraînement au piano : notes de chaque main, touches jouées comparées aux notes attendues, score de justesse
│   │   └── EarTraining.h # entraînement de l'oreille : intervalles, accords, degrés, cadences (N-TET, niveau microtonal), score adaptatif
│   ├── include/mbox/analysis/
│   │   ├── Harmonics.h   # partiels, rugosité, fondamentale virtuelle, pics spectraux (en Hz)
│   │   ├── Dissonance.h  # rugosité d'un accord joué (spectres piano / guitare), courbe de dissonance
│   │   ├── TimbreScale.h # intervalles consonants, gamme et divisions égales adaptées à un timbre ; mesure d'un spectre
│   │   └── Transcription.h # analyse d'un enregistrement : tempo, accords, mélodie, basse, tonalité
│   ├── include/mbox/instrument/
│   │   ├── Keyboard.h    # disposition d'un clavier pour n'importe quel N-TET
│   │   ├── Fretboard.h   # manche (accordages de cordes, frettes en N-TET)
│   │   ├── GuitarVoicing.h # recherche de doigtés jouables d'un accord
│   │   └── ShapeChord.h  # l'accord joué par un doigté
│   ├── include/mbox/sound/
│   │   ├── Instruments.h # piano et guitare modaux, sans échantillons, polyphonie
│   │   └── Percussion.h  # percussions synthétisées (grosse caisse, caisse claire, charleston, clave...)
│   ├── include/mbox/midi/
│   │   └── MicrotonalOutput.h # sortie MIDI microtonale : pitch bend multicanal, MPE, MTS SysEx, touches mappées
│   ├── include/mbox/rhythm/
│   │   └── Rhythm.h      # mesures, poids métriques, euclidiens, claves, syncope, swing, section multi-voix
│   ├── include/mbox/notation/
│   │   └── MusicXml.h    # export de la partition en MusicXML 4.0 (MuseScore, Dorico, Finale...)
│   ├── include/mbox/i18n/
│   │   └── Translation.h # langue courante et traductions, compilées dans le programme (src/i18n)
│   ├── include/mbox/geometry/
│   │   └── TrichordSpace.h  # espace des accords de 3 notes (orbifold de Tymoczko), conduites de voix
│   ├── src/
│   └── tests/            # tests unitaires (Catch2)
├── video/                # Vidéos dessinées par l'analyse spectrale (sans JUCE)
│   ├── include/mbox/video/
│   │   ├── FeatureTrack.h  # spectre, notes et attaques d'un son, lisibles à tout instant
│   │   ├── Canvas.h        # dessin logiciel : lumière additive, halo, sortie BGRA / NV12
│   │   ├── Motifs.h        # bibliothèque de motifs et palettes
│   │   ├── Mp4Writer.h     # H.264 + AAC : Media Foundation sous Windows, ffmpeg ailleurs
│   │   └── VideoRenderer.h # rendu complet, images réparties sur les cœurs
│   ├── tools/            # mbox_render_video : rendu en ligne de commande
│   └── tests/
├── plugin/               # Plugin JUCE qui utilise mbox::theory
│   └── Source/
│       ├── PluginProcessor.*  # MIDI + état sauvegardé avec le projet
│       ├── PluginEditor.*     # fenêtre : en-tête (tempérament, tonalité) + navigation groupes / onglets
│       ├── state/AppState.*   # état partagé par les widgets
│       ├── state/ProjectFiles.* # projets en fichiers .mbox2 : enregistrer, ouvrir, projets récents
│       ├── state/StateFormat.* # numéro de format des sauvegardes et mise à jour des anciennes
│       ├── spectrum/          # synthé additif, entrée sidechain et FFT du spectrogramme
│       ├── video/             # VideoStudio : son choisi, réglages et file de rendus de l'onglet Vidéo
│       ├── sound/             # InstrumentPlayer : notes piano / guitare jouées depuis les widgets ;
│       │                      # HostPlayback : composition / rythmes joués avec le DAW
│       └── widgets/           # Widget.h (classe de base), WidgetRegistry.cpp (liste et groupes),
│                              # TabNavigator (navigation), Toolbar (icônes, boutons, groupes), widgets
└── CMakeLists.txt
```

### Navigation : groupes et onglets

Les 23 onglets sont rangés en cinq groupes, choisis sur la première ligne
sous l'en-tête ; la seconde ligne montre les onglets du groupe :

| Groupe | Onglets |
|---|---|
| **Composer** | Projet, Composition, Blocs mélodiques, Harmonisation, Contrepoint, Rythmes |
| **Harmonie** | Carte tonale, Cercle des quintes, Tonnetz, Espace des accords 3D |
| **Gammes et tempéraments** | Modes et gammes, Tempéraments, Spectre harmonique, Dissonance |
| **Analyser** | Statistiques, Ensembles (Forte), Matrice sérielle, Analyse audio, Vidéo |
| **Pratiquer** | Piano / guitare, Oreille, Lecture, Entraînement |

Chaque groupe retient son dernier onglet : y revenir rouvre cet onglet.
Les onglets gardent leur état en changeant de groupe, et l'onglet courant
est sauvegardé avec le projet (par son identifiant ; un projet enregistré
avec l'ancienne barre d'onglets rouvre le même onglet).

Les barres d'outils chargées (Carte tonale, Harmonisation) rangent leurs
boutons en groupes titrés avec des icônes ; dans une fenêtre étroite, certains
boutons ne gardent que leur icône (le nom et l'explication restent dans
l'info-bulle).

### Langues

L'interface existe en français, anglais, allemand, espagnol, italien, portugais
et polonais. Elle prend la langue du système, ou l'anglais si celle-ci n'est pas
traduite ; le menu « Fichier », *Langue*, en choisit une autre. Ce choix est
propre à l'ordinateur : il n'est pas enregistré dans les projets, qui sont les
mêmes dans toutes les langues. Les noms de notes ont leur propre réglage
(C D E / Do Ré Mi) ; en allemand et en polonais aussi, si s'y écrit B et si bémol
Bb, et non H et B.

Les traductions sont compilées dans le programme, sans fichier à côté
(`core/include/mbox/i18n/Translation.h`, `core/src/i18n/`). Le texte français
écrit dans le code sert de clé :

- **écrire un texte** : `tr ("Gamme")` ou `trf ("Mesure {0}", n)` dans le cœur,
  `loc ("Mesure {0}", n)` dans le plugin, puis sa traduction dans chaque
  catalogue (`en.cpp`, `de.cpp`...). Un même mot traduit de deux façons se
  distingue par un contexte : `"Mode@@menu"` ;
- **les pluriels** : le code choisit entre « accord » et « accords ». Quand une
  langue en a davantage, la traduction du pluriel les donne tous,
  `{0|un|quelques|beaucoup}` : `{0} {0|akord|akordy|akordów}`. Le nombre doit
  donc être passé même si le texte français ne l'affiche pas :
  `loc (" accords", n)` ;
- **vérifier** : `python3 tools/check_translations.py` signale les textes
  manquants, inutiles, en double, ou dont les `{0}` ne correspondent plus. Il
  fait partie des tests ;
- **ne jamais traduire** ce qui est enregistré (identifiants, noms de gammes) :
  on ne le traduit qu'à l'affichage.

### Projet : sections et morceau complet (onglet « Projet »)

Le **nom du projet** s'écrit sous le bouton « Fichier », dans l'en-tête ; il sert
aussi de nom de fichier par défaut aux exports de la composition.

Le menu **« Fichier »** enregistre le projet dans un fichier `.mbox2` et le
rouvre : *Nouveau projet*, *Ouvrir…*, *Projets récents*, *Enregistrer*,
*Enregistrer sous…*. Dans l'application autonome, les raccourcis sont Ctrl+N,
Ctrl+O, Ctrl+S et Ctrl+Maj+S (Cmd sur Mac) ; « modifié » s'affiche à côté du
menu tant que le projet diffère de son fichier, et *Nouveau* / *Ouvrir*
proposent d'enregistrer avant de le remplacer. L'application rouvre au
démarrage le travail en cours, avec son fichier. Le fichier contient la
musique, les sections, les sons et les réglages vidéo, mais pas la disposition
de la fenêtre. Un projet sans nom prend celui de son premier fichier.

Les sauvegardes sont **rétrocompatibles** : un fichier `.mbox2`, un projet du
DAW ou la session de l'application enregistrés par une version plus ancienne
s'ouvrent toujours, et sont réenregistrés au format actuel. Un fichier venu
d'une version plus récente, au format encore inconnu, est refusé avec un
message plutôt qu'ouvert à moitié. La marche à suivre quand les données
changent est dans `plugin/Source/state/StateFormat.h` ; les tests rouvrent de
vraies sauvegardes d'anciennes versions (`plugin/tests/saves/`).

Un projet a plusieurs **espaces de travail** : le *morceau complet*, et autant
de *sections* que voulu, écrites chacune à part (« Couplet », « Idée du
soir »). La liste à droite des onglets montre l'espace ouvert et en change ; tous
les onglets travaillent dessus. Chaque espace a sa tonalité, sa mesure, ses
accords, ses lignes, sa forme, son accompagnement et ses rythmes. Le
tempérament et les blocs mélodiques sont communs au projet.

L'onglet **Projet** montre les sections à gauche, et à droite le morceau : une
frise à l'échelle et un plan hiérarchique. On place une section avec
« Placer » ou en la glissant dans le plan, on réunit les lignes en *groupes*
(« Première partie »), eux-mêmes imbriquables, et on les réordonne en les
glissant. Un clic droit ouvre les autres actions.

- Les sections placées sont **liées** : modifier une section la change partout
  où elle est placée, et modifier ses accords dans le morceau modifie la
  section. « Rendre indépendante » en fait une variante. Si une même action donne
  des contenus différents à deux placements, le second devient une variante.
- Un *passage libre* contient des accords qui n'appartiennent qu'au morceau
  (une transition). Les accords ajoutés à la fin du morceau vont dans un passage
  libre. « Transformer en sections » le découpe selon sa forme (A, B, pont...).
- Effacer des accords ou retirer une ligne du plan garde la section dans le projet.
- Le projet a un **tempo**, celui du morceau, que ses sections suivent. Changer
  le tempo dans une section lui donne le sien, qu'elle garde partout où elle est
  placée : la lecture et les exports (audio, MIDI, MusicXML, vidéo) changent
  alors de tempo d'une section à l'autre. Le bouton « Projet », à côté du tempo,
  la fait suivre à nouveau celui du projet. Synchronisé avec le DAW, c'est
  toujours le tempo du DAW. Les tempos sont gardés en noires par minute
  (`AppState::getTempo`, `AppState::chordTempos`) et affichés en temps de la mesure.
- Le morceau garde sa propre mesure, son accompagnement et ses rythmes, pris à la
  première section placée dans un morceau vide.

Un projet enregistré avant les sections s'ouvre comme un seul passage libre
(`mbox::theory::ProjectPlan`, `AppState::getProject`,
`plugin/Source/state/AppStateProject.cpp`).

### Bibliothèque de morceaux (onglet « Composition »)

La section « Bibliothèque de morceaux » du menu contient des morceaux complets,
avec accords, mélodie, basse et tempo. Un clic en fait entendre un (un second
l'arrête) ; « Ouvrir » ou un double-clic l'écrit dans une nouvelle section du
projet, à son propre tempo et sans toucher à ce qui est déjà écrit (un seul
Ctrl+Z l'enlève). Tout y
est ensuite modifiable et analysable comme le reste, dans tout tempérament.

- **Inventer un morceau** (`mbox::theory::generateStylePiece`,
  `core/include/mbox/theory/StylePiece.h`) : choisis un style (bossa nova, funk,
  pop, blues, swing, son cubain, house) et « Générer » écrit et joue un petit
  morceau de 16 mesures (12 pour le blues), un autre à chaque clic. Les accords
  viennent des grilles par style ou de boucles, la basse est une walking bass ou
  une figure du style, la mélodie reprend des cellules rythmiques du style d'une
  phrase à l'autre et suit les notes des accords sur les temps forts.
- **Morceaux connus** (`mbox::theory::pieceLibrary`,
  `core/include/mbox/theory/PieceLibrary.h`) : 51 thèmes, du baroque au ragtime
  et aux chants traditionnels, rangés par genre. Ce sont de courts extraits.
  Les pièces pour piano ou orchestre gardent les accords, le rythme
  d'accompagnement et les ornements de l'original (accompagnement « Rythme du
  morceau ») ; les airs traditionnels, l'« Hymne à la joie » et la berceuse de
  Brahms sont accompagnés par des accords choisis ici.
- **Exemples de style** : sept petites pièces originales pour les genres dont les
  morceaux connus sont encore protégés.

N'ajoute à la bibliothèque que des œuvres du domaine public (auteurs morts
depuis plus de 70 ans, ou airs traditionnels sans auteur connu), notées ici et
non recopiées d'une édition moderne. Un nouveau morceau est une entrée de
`core/src/PieceLibrary.cpp` : les accords, la mélodie, la basse, puis `texture`,
les autres notes telles que le compositeur les a placées. `~` après une valeur
égrène l'accord, `%` le joue en trémolo. Compare toujours les
voicings, les petites notes et les octaves à une partition. Les tests vérifient ses mesures, et que ses notes
vont avec ses accords.

### Panneau « Composition » : une barre et un menu à sections

- **Barre du haut** : ce qui concerne toute la pièce. Lecture, tempo,
  suivi du DAW (dans le plugin), mesure, boucle, son et accompagnement à gauche ; « Saisir… », « Moduler… » et
  « MIDI… » à droite.
- **Menu de gauche** (`SectionMenu`) : des sections nommées, une seule ouverte
  à la fois. Un clic sur un titre l'ouvre et ferme la précédente, un second
  clic la referme. Dans l'ordre : *Accord sélectionné* (durée, voicing, octave,
  notes, supprimer), *Générer une grille*, *Prochain accord*, *Progressions
  célèbres*, *Bibliothèque de morceaux*, *Réharmoniser*, *Harmonie négative*, *Gammes*, *Polyaccords*,
  *Doigtés et tablature*, *Mélodie et basse*, *Générer une mélodie*, *Choral à
  4 voix*, *Intonation*, *Affichage et analyses*, *Glisser vers le DAW*.
  Les titres suivent la sélection (« Accord G7, mesure 4 », « Gammes sur G7 »).
  *Variations du motif* s'ajoute tant qu'un motif est sélectionné.
- **« Notes… »** (dans *Accord sélectionné*) : une grille de tous les intervalles
  au-dessus de la fondamentale (tous les pas du tempérament), ceux de l'accord
  allumés. Un clic en ajoute ou en retire un, et l'accord change de nom : C,
  + b7 = C7, + 9 = C9, + 13 = C13. Dessous, le rôle de chaque note ; les notes
  optionnelles (quinte, fondamentale d'un accord de septième, 9e et 11e d'un
  13e) partent sans changer le nom. Changer de « Voicing » garde les
  intervalles ajoutés.
- **Sous la portée** : seulement les affichages activés. Les fautes de conduite
  des voix tiennent sur une ligne, « Tout voir » ouvre la liste.

### Annuler / rétablir (tous les onglets)

Les flèches ↶ ↷ de l'en-tête, **Ctrl+Z** et **Ctrl+Y** (ou **Ctrl+Maj+Z** ;
Cmd sur macOS) annulent et rétablissent toute modification du morceau, quel
que soit l'onglet qui l'a faite : tempérament, tonalité, mesure, accords
(ajout, suppression, déplacement, voicing, réharmonisation...), basse et
mélodie écrites ou générées, mélodie de l'harmonisation, courbe de tension,
accompagnement, forme, rythmes et blocs mélodiques. Un **clic droit** sur une flèche liste les
étapes (« insérer un accord », « changer de tonalité »...) pour revenir
plusieurs pas en arrière d'un coup. Un glisser (une note, un accord, un
curseur) compte pour une seule étape, tout comme une action qui change
plusieurs choses à la fois : « écrire la mélodie générée »,
« écrire le choral », « insérer une modulation » (Moduler…),
« changer de tempérament » (onglet Tempéraments) s'annulent d'un seul Ctrl+Z
(`AppState::NamedUndoStep`). Les exercices des onglets Contrepoint,
Oreille, Lecture et Entraînement, et les réglages de la sortie MIDI, ne font pas partie du morceau ni
de l'historique. L'accord sélectionné, les notes jouées
et la notation (C D E / Do Ré Mi) ne font pas partie de l'historique, qui
repart de zéro au chargement d'un projet (`AppState::undo`, `AppState::redo`).

### Tempéraments (microtonal)

Le cœur ne suppose plus 12 notes par octave. Une `PitchClass` est un pas
`0..N-1` d'une octave divisée en N (`PitchClass (6, 19)` = mi en 19-TET) ; N
vaut 12 par défaut, donc tout le code 12-TET existant reste valide. Les gammes
et accords sont définis en demi-tons et réalisés au pas le plus proche dans
n'importe quel N (`Scale (PitchClass (0, 31), scales::major)`), ou directement
dans leur propre N (`ChordQuality { "Neutral", "n", kNeutral, 24 }`).
`Tuning` dit comment sonnent les pas : division égale (`Tuning::equal (19)`) ou
table de cents (intonation juste, tempéraments historiques...). Les numéros de
note suivent la convention MIDI (`octave * N + pas`, do central = `5 * N`, soit
60 en 12-TET).

### Gammes Scala (.scl, .kbm)

Le bouton **Scala**, à côté du tempérament, importe une gamme du format
[Scala](https://www.huygens-fokker.org/scala/) (plusieurs milliers
d'accordages : intonation juste, tempéraments historiques, gammes non
octaviantes...) et exporte le tempérament courant
(`mbox::theory::scala`, `core/include/mbox/theory/Scala.h`) :

- **import** : un `.scl` devient une table de cents (une division égale de
  l'octave redevient un N-TET, avec ses noms de notes). Le degré 0 est placé
  sur le do central. Le `.kbm` du même nom, s'il est à côté, est repris
  automatiquement ; on peut aussi choisir les deux fichiers ensemble, ou un
  `.kbm` seul pour changer la référence du tempérament courant. Du `.kbm`,
  seules la note du degré 0 et la fréquence de référence comptent : les
  touches MIDI rejoignent le tempérament par hauteur, donc un mapping non
  linéaire est signalé puis ignoré. Les gammes importées s'ajoutent à la liste
  des tempéraments (section « Importés ») et sont sauvegardées avec le projet ;
- **export** : écrit le `.scl` (intervalles justes en rapports `3/2`, le reste
  en cents) et un `.kbm` linéaire à côté (degré 0 sur MIDI 60, à la fréquence
  du do central), pour un synthé qui lit Scala.

### Sortie MIDI microtonale (bouton « MIDI »)

Le bouton **MIDI**, à côté de Scala, règle comment les notes du tempérament
(19-TET, 31-TET, intonation juste...) partent vers un synthé externe, qui ne
connaît que 128 touches au demi-ton (`mbox::midi`,
`core/include/mbox/midi/MicrotonalOutput.h`). Le réglage vaut pour les notes
cliquées dans les onglets **et** pour les exports MIDI (Composition, Analyse
audio), et il est sauvegardé avec le projet :

| Mode | Ce qui est envoyé | Côté synthé | Précision |
|------|-------------------|-------------|-----------|
| **12-TET arrondi** | la touche la plus proche (comportement d'avant) | n'importe lequel | jusqu'à ±50 cents |
| **Pitch bend multicanal** | touche la plus proche + pitch bend, un canal par note (canaux au choix, le 10 des percussions est sauté) | multitimbral, même son sur ces canaux, plage de bend réglée (envoyée par RPN 0) | 0,01 cent à ±2 demi-tons |
| **MPE** | zone basse : maître 1, notes sur 2..16, plage ±48 annoncée (MCM + RPN 0) | synthé MPE (Surge XT, Vital, Pigments, Equator, Kontakt...) | 0,3 cent |
| **MTS SysEx** | un canal ; avant chaque note, un *single note tuning change* temps réel réaccorde la touche choisie | synthés qui lisent le MIDI Tuning Standard (Surge XT, Pianoteq, matériel) ; l'hôte doit transmettre les SysEx | 0,003 cent |
| **Touches mappées** | une touche par note : do central sur 60, N touches par octave | accordé par **MTS-ESP** (le plugin devient le maître de la session) ou par l'export Scala `.scl` + `.kbm` | exacte |

- Les canaux ne sont partagés que par des notes de même bend ; quand ils sont
  tous pris, la note la plus ancienne est relâchée. En MTS SysEx, une touche
  déjà accordée sur la bonne hauteur est réutilisée sans nouveau message.
- **MTS-ESP** : la bibliothèque `libMTS` d'ODDSound (gratuite, installée avec
  MTS-ESP Mini ou leurs installeurs) est chargée à l'exécution ; sans elle, ou
  si un autre maître est déjà actif, le panneau le dit et l'export Scala prend
  le relais. Option CMake `MBOX_WITH_MTS_ESP` (activée par défaut).
- Le panneau indique ce qu'il faut régler sur le synthé et la précision obtenue
  dans le tempérament courant ; « Renvoyer la configuration » renvoie les
  plages de bend et la zone MPE (après avoir chargé le synthé).
- À l'export, chaque piste est encodée seule (en pitch bend ou MPE elle utilise
  toute la plage de canaux : une piste = un synthé). L'**import MIDI** relit
  ces fichiers : plage de bend (RPN 0), zone MPE, accords MTS et pistes à
  touches mappées sont reconnus, et les notes retrouvent le tempérament.

### Écrire des accords en tablature (« Saisir… », onglet « Tablature »)

La fenêtre « Saisir… » a deux onglets : *Accords* (symboles tapés) et
*Tablature*. Dans le second, trois vues de la même tablature se suivent :

- **les cases** : une colonne par accord, une ligne par corde. Un chiffre écrit
  la case (deux chiffres de suite : `12`), `x` ou Suppr étouffe la corde, les
  flèches déplacent, Entrée ajoute l'accord suivant. Le nom de l'accord
  s'affiche au-dessus au fur et à mesure (un clic le joue), sa durée
  au-dessous (un clic la change) ;
- **le manche** : un clic pose ou lève un doigt de l'accord choisi ;
- **le texte** : une tablature collée (une ligne par corde) ou des doigtés
  depuis la corde grave, avec ou sans nom et barres de mesure :
  `x02210 320003`, `| Am x02210 G 320003 | C x32010 |`, `x-10-12-12-11-10`.

Lecture d'une tablature collée (`mbox::notation::parseTab`,
`core/include/mbox/notation/TabReader.h`) : les chiffres d'une même colonne
sonnent ensemble, un arpège forme un accord tant que ses notes peuvent résonner
ensemble dans la mesure, un accord répété est tenu, et la place dans la mesure
donne la durée. Les notes seules (mélodie) sont laissées de côté. Les noms
d'accords écrits au-dessus sont gardés s'ils contiennent les notes jouées. Les
lettres au début des lignes choisissent l'accordage (Drop D, DADGAD, basse,
ukulélé...). La tablature en texte exportée par « Doigtés et tablature » se relit.

« Insérer » écrit les accords avec exactement ces notes et ces doigtés
(`mbox::instrument::chordOfShape`), et affiche la tablature sous la portée. Dans
un autre tempérament, les numéros sont les frettes d'un manche en N-TET ;
« Convertir depuis 12-TET » y transpose une tablature de guitare ordinaire.

### Doigtés automatiques (section « Doigtés et tablature »)

Les accords sans doigté choisi à la main en reçoivent un automatiquement, de
deux façons au choix (enregistré avec le projet) :

- **les plus faciles** : positions simples, avec peu de déplacements de la main ;
- **proches de la portée** : les notes écrites pour le piano, aux mêmes octaves,
  avec la même basse et la même note du haut. Quand la main ne peut pas toutes
  les prendre, le doigté le plus proche est retenu
  (`mbox::instrument::writtenDistance`,
  `core/include/mbox/instrument/ChordFretting.h`) : la basse et la note du haut
  comptent plus que les voix intérieures, et un accord hors du manche est joué
  à une autre octave. Entre deux doigtés aussi proches, la main se déplace le
  moins possible sur toute la progression. Le panneau indique combien de notes de la
  portée sont jouées, et range les autres doigtés du plus proche au plus éloigné.

### Générer une grille par style (onglet « Composition », section « Générer une grille »)

Pour partir d'une progression complète plutôt que d'un accord à la fois
(`mbox::theory::generateStyleProgressions`,
`core/include/mbox/theory/StyleProgression.h`). Réglages :

- **style** :
  - *jazz* : cellules de quatre mesures (ii – V – I, anatole, dominantes
    secondaires, backdoor...) enchaînées selon ce qu'elles appellent ; blues
    en 12 mesures, AA' en 16, AABA avec pont en 32 ;
  - *pop* : boucles de quatre accords tirées des enchaînements usuels, une par
    section (couplet, pré-refrain, refrain, pont) ;
  - *modal* (dorien, phrygien, lydien, mixolydien, éolien) : la tonique et les
    accords qui portent la note caractéristique du mode, sans V7 – I ;
  - *baroque* : une ouverture, une marche (quintes descendantes, romanesca,
    folia, lamento...), une cadence dans un ton voisin et la cadence finale,
    avec les renversements chiffrés, écrites à quatre voix sans quintes ni
    octaves parallèles ;
- **mode**, sur la tonique de la tonalité de l'en-tête ;
- **longueur** : 4, 8, 12, 16 ou 32 mesures ;
- **couleur** : simple, courante ou riche. Les grilles gardent leur squelette
  et sont plus ou moins habillées (extensions, substitutions tritoniques,
  diminués de passage, emprunts, sixte napolitaine, tierce picarde...) ;
- **où** l'écrire : à la fin, après l'accord sélectionné, ou à la place de tout.

Trois grilles s'affichent mesure par mesure, avec leurs sections et ce qui les
compose (les degrés sont dans l'info-bulle). Un clic en joue une au tempo de la
composition (un second clic l'arrête), un double-clic ou « Écrire » l'écrit,
« ↻ » en propose trois autres. Sur une composition vide ou « à la place de
tout », le mode devient celui de la tonalité et les sections celles de la forme.

Les accords sont calculés en degrés : en 19-TET ou 31-TET, chaque fondamentale
tombe sur le pas de son nom (mi♭ et ré♯ y diffèrent).

### Prochain accord (onglet « Composition »)

La section « Prochain accord » du menu liste des suggestions classées pour l'accord à insérer
après l'accord sélectionné (ou après le dernier). La progression est d'abord
découpée en tonalités, puis l'accord est entendu dans sa tonalité locale
(`mbox::theory::suggestNextChords`, `core/include/mbox/theory/NextChord.h`) :

- **cadences** : parfaite, plagale, rompue, demi-cadence, quarte et sixte de
  cadence, cadence évitée (I7 = V7/IV) ;
- enchaînements fonctionnels (quinte descendante, tierce descendante...),
  **emprunts** au mode homonyme, sixte napolitaine et sixtes augmentées ;
- **dominantes secondaires** (V7/x) des bons accords suivants ;
- **substitution tritonique** (subV7) de chaque septième de dominante proposée ;
- **modulation** vers les tons voisins : si l'accord courant appartient aussi
  à la nouvelle tonalité, il sert de pivot et son V7 est proposé ; sinon un
  accord pivot commun aux deux tonalités.

Insérer entre deux accords favorise ce qui mène bien vers l'accord suivant.
Chaque carte montre l'accord, son degré et la raison (survol) ; un clic fait
entendre l'accord courant puis la suggestion, « + » ou un double-clic
l'insère avec une conduite des voix proche du précédent et la sélectionne,
pour enchaîner les suggestions.

### Progressions célèbres (onglet « Composition »)

La section « Progressions célèbres » du menu est une bibliothèque de grilles
connues (`mbox::theory::famousProgressions`,
`core/include/mbox/theory/FamousProgressions.h`), rangées par style :

- **Jazz** : II – V – I majeur et mineur, anatole, backdoor, turnaround de Tadd
  Dameron, I – II7 – ii – V, cycle des quintes, chaîne de dominantes, Coltrane
  changes, rhythm changes (32 mesures), AABA modal ;
- **Blues** : 12 mesures, quick change, jazz, Charlie Parker, mineur, 8 mesures ;
- **Pop et rock** : I – V – vi – IV et sa version mineure, doo-wop, I – IV – V,
  I – bVII – IV, royal road, I – III – IV – iv, i – VII – VI – VII, Hotel California ;
- **Baroque et traditions** : canon de Pachelbel, cadence andalouse, Folia,
  passamezzo antico, romanesca, House of the Rising Sun.

Un clic fait entendre une progression (un second l'arrête), « + » ou un
double-clic l'insère après l'accord sélectionné (un seul Ctrl+Z la retire).
Elle est écrite dans la tonalité du morceau, ou dans son relatif quand les
modes diffèrent, ou sur la tonique choisie ; une mesure de la grille dure une
mesure du morceau, quel que soit le chiffrage.

« **Dans ce morceau** » liste les progressions reconnues dans la composition,
importée ou non (`recogniseFamous`), avec leur tonalité et leurs mesures ; un
clic y mène. L'import MIDI les annonce aussi. Triades et septièmes sont
confondues, pas majeur et mineur. Les progressions se reconnaissent à l'ordre
de leurs accords, quelles que soient les durées, et les plus longues tolèrent un
accord changé ou ajouté (« variante ») ; les formes (blues, rhythm changes)
se reconnaissent mesure par mesure, à 75 % du temps au moins. Les boucles de
trois accords ne comptent que répétées. L'analyse lit les accords au plus près
en 12-TET.

### Analyser une progression sur la carte tonale (onglet « Carte tonale », bouton « Analyse »)

Le bouton « Analyse » retrace sur la carte une suite d'accords déjà écrite :
celle du morceau (ou de la section ouverte), ou une progression célèbre choisie
dans la liste, sans l'ajouter au morceau. Rien n'est modifié dans ce mode.

- **Frise** (disposition par défaut du mode) : les accords se lisent de gauche à
  droite, chacun sur la ligne de sa fonction (T, SD, D) et dans sa tonalité. Un
  accord qui revient est redessiné, donc aucune flèche n'en croise une autre.
  Les tonalités sont notées au-dessus, les progressions célèbres et les ii – V
  au-dessous (clic : n'étudier que ce passage). Une longue progression passe à la
  ligne, de préférence après une cadence ou à un changement de tonalité.
- **Cible** et **Colonnes** : le même trajet sur la carte. Chaque accord porte ses
  numéros dans la progression, une flèche joint les accords qui se suivent, plus épaisse quand l'enchaînement
  revient. Sa couleur dit la force du mouvement : forte, fréquente, rompue, retour
  de la dominante vers la sous-dominante, autre.
- **Accord par accord** : ‹ et ›, un clic dans la liste ou sur un accord de la
  carte (son passage suivant), ou « Écouter », qui avance avec le son. La cible
  montre les quatre derniers mouvements et, en pâle, le prochain ; elle passe
  d'elle-même dans la tonalité de l'accord quand la progression module.
- **Accords** : la liste donne le degré dans la tonalité locale, le mouvement qui
  mène à l'accord, les pivots, cadences, emprunts et dominantes secondaires.
  Glisser sur plusieurs accords n'étudie que ce passage.
- **Passages** : tonalités, progressions célèbres reconnues, ii – V – I et
  cadences ; un clic en montre un seul. La barre T / SD / D donne la part du temps
  passée dans chaque fonction, pour le passage montré.

Le calcul est dans `core/` (`mbox::theory::traceJourney`, `Journey.h`, testé dans
`JourneyTests.cpp`) ; il réunit l'analyse fonctionnelle, la force des mouvements
et la reconnaissance des progressions célèbres, au plus près en 12-TET.

### Planifier une modulation (onglet « Composition », bouton « Moduler… »)

La fenêtre « Planifier une modulation » trace le chemin d'une tonalité à une
autre et l'écrit dans la composition (`mbox::theory::modulationPlans`,
`core/include/mbox/theory/Modulation.h`). Elle s'ouvre aussi depuis la carte
tonale (« Moduler vers… » → « Plan détaillé, autre tonalité… »).

- **De** : la tonalité qu'on entend à l'endroit de l'insertion (analyse des
  tonalités de la progression jusque-là), **vers** : n'importe laquelle des
  24 tonalités, les voisines en tête.
- Les plans proposés, du plus doux au plus radical (deux par technique au
  plus), partent tous de la tonique et finissent par V7 - I dans la nouvelle
  tonalité :
  - **accord pivot** : un accord diatonique dans les deux tonalités (la mineur
    = vi de do = ii de sol) ;
  - **pivot chromatique** : un accord commun emprunté, appliqué ou napolitain
    d'un côté (fa mineur, iv emprunté de do = ii de mi♭) ;
  - **enharmonie** : les mêmes notes réécrites, septième diminuée (vii°7 d'une
    tonalité = vii°7 d'une autre) ou sixte allemande = septième de dominante
    (la♭7, Ger+6 de do = V7 de ré♭) ;
  - **glissement chromatique** : pas d'accord commun, une voix monte ou
    descend d'un demi-ton chromatique vers un accord de la nouvelle tonalité ;
  - **médiante chromatique** : les toniques à distance de tierce, reliées par
    leur note commune ;
  - **chaîne de dominantes** le long du cercle des quintes ;
  - **par une tonalité voisine** (deux pivots) quand il n'y a pas d'accord
    commun simple, et la **modulation directe** (de phrase) en dernier recours.
- Chaque plan est montré accord par accord sous les tonalités auxquelles il
  appartient (le pivot sous les deux, avec ses deux degrés), avec une
  explication. Un clic sur un accord le joue, « Écouter » joue tout le plan,
  « Insérer » l'écrit à la fin, après l'accord sélectionné ou à la place de la
  progression, un ou deux accords par mesure (la tonique de départ est sautée
  si l'accord précédent l'est déjà).
- **N-TET** : les accords sont voicés avec une conduite des voix douce et
  chaque note est placée selon son nom sur la chaîne de quintes du tempérament
  (sol♯ et la♭ sont deux notes en 19 ou 31-TET). L'enharmonie n'existe qu'en
  12-TET : en 31-TET la sixte allemande (fa♯) et la septième de dominante
  (sol♭) diffèrent d'un diésis, donc l'accord pivot est écrit deux fois et la
  voix glisse d'un pas, ce que la fenêtre explique.

### Forme : sections, reprises et phrases (onglet « Composition », bouton « Forme »)

Le morceau se découpe en **sections** (`mbox::theory::FormSection`,
`core/include/mbox/theory/Form.h`) : A, B, A', pont, intro, couplet, refrain,
coda... Une section commence sur un accord et va jusqu'à la suivante ; elle
suit les accords quand on en insère ou en supprime (un accord inséré au début
d'une section termine la précédente).

- **Nouvelle section** (panneau « Forme », ou clic droit sur un accord →
  « Commencer une section ici ») : la lettre suivante est proposée, la case
  renomme la section de l'accord sélectionné ;
- **Jouée 1 à 4 fois** : barres de reprise sur la portée, et la lecture
  (« Play ») répète la section ;
- **Dupliquer** : copie les accords de la section (et les notes écrites
  dessus) à la fin du morceau, comme une nouvelle section du même nom, pour
  construire un AABA à partir d'un A ;
- **Retirer** : enlève la séparation, les accords restent.

Sur la portée : un repère coloré au début de chaque section, une double barre
entre les sections. Avec « Forme » cochée, les **phrases** de 4 ou 8 mesures
(au choix) sont marquées au-dessus des accords avec leur cadence ; le
découpage s'ajuste aux cadences proches (`mbox::theory::analyseForm`).

Le panneau nomme la forme (AABA « chanson », ternaire ABA, binaire, rondo,
couplet–refrain, avec introduction / coda), compte les mesures avec les
reprises, et analyse chaque section : mesures, tonalités (et modulation),
phrases et cadences, **périodes** (antécédent sur une demi-cadence,
conséquent sur la cadence parfaite ; parallèle ou contrastante), section
close ou suspendue, longueur qui n'est pas un multiple de 4 mesures, et
ressemblance avec les sections précédentes (« Reprend A à 75 % », ou une
section identique à une autre qui porte une autre lettre).

### Tension et rugosité (onglet « Composition », bouton « Tension »)

Une bande sous la portée montre la **tension de chaque accord** de
la progression (`mbox::theory::progressionTension`,
`core/include/mbox/theory/Tension.h`), mélange de deux mesures entre 0 et 1 :

- **rugosité** (partie sombre de chaque colonne) : le spectre de chaque note
  telle qu'elle sonne (piano ou guitare du sélecteur « Son », ou sons
  harmoniques) est calculé en Hz, puis chaque paire de partiels de deux notes
  différentes ajoute sa rugosité selon la courbe de Plomp et Levelt
  paramétrée par Sethares (`mbox::analysis::chordRoughness`,
  `core/include/mbox/analysis/Dissonance.h`). Le calcul suit le vrai
  tempérament (12, 19, 31-TET...) et le voicing (registre, écartement) ;
- **tension tonale** (partie claire) : tonique < sous-dominante < dominante,
  augmentée par les septièmes, les renversements, les dominantes secondaires,
  emprunts et accords chromatiques, et par l'éloignement de la tonalité
  locale par rapport à la tonalité principale.

Le curseur « Fonction ↔ Rugosité » règle le mélange. Le survol d'une colonne
détaille les deux valeurs et leurs raisons.

La **courbe jaune** est la tension voulue : on la dessine en glissant sur la
bande, ou on choisit une forme (arc avec climax aux 2/3, montée, détente,
deux vagues). Elle est sauvegardée avec le projet. Avec une courbe :

- « Prochain accord » classe ses suggestions par proximité avec la courbe à
  l'endroit où l'accord sera inséré (cadre pointillé), toute la tonalité
  rejoignant les enchaînements habituels (`theory::suggestForTension`) ; la
  jauge de chaque carte montre sa tension, le trait jaune la cible ;
- « Compléter » écrit des accords après la fin de la progression jusqu'au
  bout de la courbe, en la suivant et en revenant à la tonique
  (`theory::completeAlongCurve`, recherche en faisceau sur les suggestions).

### Générer une mélodie (onglet « Composition », section « Générer une mélodie »)

Cette section du menu écrit des mélodies sur la grille
d'accords (`mbox::theory::generateMelody`,
`core/include/mbox/theory/MelodyGenerator.h`). Réglages :

- **contour** : arc (climax aux 2/3), montée, descente, vallée, une vague par
  phrase, ou libre ;
- **densité** : des blanches et des rondes jusqu'aux croches et doubles
  croches (cellules rythmiques choisies mesure par mesure, pointées et
  triolets compris, en 4/4, 3/4, 6/8, 7/8...) ;
- **sauts** : mélodie conjointe ou arpèges et grands sauts (toujours rattrapés
  par un degré en sens inverse, jamais de septième ni de triton) ;
- **registre** (grave, médium, aigu) ;
- **Tension** : le registre, la densité et la dissonance suivent la courbe de
  tension (bande « Tension ») : la mélodie monte, se resserre et ose des
  appoggiatures où la courbe est haute. Sans courbe dessinée, elle suit la
  tension mesurée des accords ;
- **Motif** : le rythme et la forme des premières mesures reviennent dans la
  phrase (mesures 1-2-1'-cadence, séquences tonales) et d'une phrase à l'autre ;
- **sur** : toute la grille, de l'accord sélectionné à la fin, ou seulement
  les accords qui n'ont pas encore de mélodie.

Les hauteurs sont le chemin le moins coûteux parmi les notes de la gamme et
de chaque accord (programmation dynamique sur les paires de notes) : notes de
l'accord aux changements d'accord et sur les temps forts, notes de passage et
broderies sur les temps faibles, sensible qui monte, note longue et respiration
à chaque fin de phrase, tonique à la fin. La mélodie reste au-dessus des
voicings, sans quintes ni octaves parallèles avec leurs voix. Tout est compté
en pas du tempérament : 19-TET et 31-TET compris.

Quatre propositions s'affichent en petits rouleaux de piano (changements
d'accord, courbe de tension en jaune, point jaune sur le climax). Un clic en
joue une avec les accords ; un double-clic ou « Écrire » la pose sur la portée
de la mélodie comme une ligne écrite à la main, à retoucher note par note
(« Fautes » la vérifie, « Harmoniser… » peut la réharmoniser) ; « ↻ » propose
quatre autres mélodies.

### Réharmoniser (onglet « Composition »)

La section « Réharmoniser » du menu propose des réharmonisations de l'accord
sélectionné. Chaque
proposition remplace l'accord, parfois avec ses voisins, par d'autres accords
qui durent exactement le même nombre de temps
(`mbox::theory::suggestReharmonizations`, `core/include/mbox/theory/Substitutions.h`) :

- **dominantes** : substitution tritonique (G7 → Db7), dominante *backdoor*
  (iv7 – bVII7 → I), cadence éolienne (bVI – bVII → I), bVII mixolydien ;
- **préparations** de l'accord suivant : dominante secondaire, ii – V (et
  ii – subV7, ii relatif devant une dominante), cycle des dominantes
  (E7 – A7 – D7 – G7), changements de Coltrane (Eb7 – Abmaj7 – B7 – Emaj7 – G7) ;
- **passages** : diminué de passage (C – C#°7 – Dm), diminué de sensible,
  diminué à note commune et broderie diminuée, *line cliché*
  (Am – Am(maj7) – Am7 – Am6, ou montant sur un accord majeur), pédales de
  tonique et de dominante ;
- **couleurs** : substitution diatonique de même fonction (I / vi / iii,
  IV / ii, V / vii°), emprunts au mode homonyme (iv, bVI, iiø7...),
  médiantes chromatiques, sixte napolitaine et sixtes augmentées à la place
  d'une pré-dominante.

Quand une mélodie est écrite à la main, chaque proposition est vérifiée
contre elle (notes de l'accord et tensions disponibles, temps forts d'abord) :
ce qui frotte plus que l'original est écarté, le reste est classé avec, et la
carte affiche la part de la mélodie tenue (♪ %). Un clic sur une carte joue
le passage **avant puis après** (avec l'accord qui précède, celui qui suit et
la mélodie) ; « Avant » et « Après » jouent une seule version ; « + » ou un
double-clic remplace les accords dans la progression, avec une conduite des
voix proche : les notes écrites à la main restent à leur place dans le temps
et passent à l'accord qui sonne sous elles.

### Harmonie négative (onglet « Composition »)

La section « Harmonie négative » du menu reflète la progression autour de
l'axe qui passe entre la tonique et la quinte
(`mbox::theory::negativeChord`, `core/include/mbox/theory/NegativeHarmony.h`).
En do : do ↔ sol, ré ↔ fa, mi ↔ mib, la ↔ sib, si ↔ lab, fa# ↔ réb. Majeur et
mineur s'échangent : Dm7 – G7 – Cmaj7 devient Gm7 – Fm6 – Abmaj7.

- **Axe** : la tonalité du morceau, ou la tonalité locale de chaque accord
  quand la progression module ;
- **Portée** : toute la progression, la section (« Forme ») de l'accord
  sélectionné, ou cet accord seul ;
- la liste montre chaque accord **avant → après**, avec ses degrés. La case
  d'un accord le garde tel quel, pour n'emprunter que quelques reflets (Fm6 à
  la place de G7, par exemple) ; un clic sur la ligne joue l'accord puis son
  reflet ;
- « Avant » et « Après » jouent tout le passage, avec les lignes écrites ;
- **Mélodie et basse aussi** retourne les lignes écrites à la main dans leur
  registre : ce qui monte descend ;
- « Écrire » remplace les accords, fondamentale à la basse et voix proches de
  l'accord précédent (un seul Ctrl+Z). Refléter deux fois redonne les notes de
  départ.

Les notes sont inversées exactement dans tous les tempéraments (en 31-TET, le
pas p devient 18 - p en do) ; un accord simple devient l'accord correspondant
du tempérament. Les notes ajoutées aux accords (9e, 13e,
pédale) sont reflétées aussi : G9 devient Bb9.

### Blocs mélodiques (onglet « Blocs mélodiques »)

Un rouleau de piano, comme celui de l'onglet Harmonisation, pour écrire la
**mélodie** ou la **basse** de la composition sur ses accords (la ligne de la
portée écrite à la main ; une ligne générée devient écrite dès qu'on la
retouche), avec l'autre ligne en gris. On y construit une **bibliothèque de
blocs** réutilisables (`mbox::theory::MelodyPattern`,
`core/include/mbox/theory/MelodyPattern.h`) :

- **écrire** : clic dans la grille pour une note (la ligne reste monophonique),
  glisser une note pour la déplacer avec la sélection, glisser son bord droit
  pour sa durée, clic sur une note pour l'effacer ; glisser dans le vide
  sélectionne (Maj+clic ajoute), Suppr efface la sélection, ↑ ↓ la montent ou
  la descendent d'un degré (Maj : un pas du tempérament, Ctrl : une octave) ;
- **créer un bloc** avec les notes sélectionnées (ou clic droit) : il retient
  l'accord sur lequel il a été pris ; « Nouveau » fait un bloc vide d'une
  mesure, pensé sur la tonique, à écrire dans le petit rouleau de la
  bibliothèque (nom, longueur en temps, écoute, dupliquer, supprimer) ;
- **coller** : un clic sur un bloc l'arme, ses notes suivent la souris au-dessus
  du rouleau (le moment et la hauteur de départ) et chaque clic le colle ;
  Échap ou clic droit arrête. Un double-clic ou « Coller à la fin » le pose
  après la dernière note. Le bloc remplace ce qu'il recouvre, sur toute sa
  longueur ; ce qui dépasse la fin de la progression est signalé ;
- **transposition** au collage : *suit l'accord* (le bloc garde son rôle :
  un arpège de do collé sur fa devient un arpège de fa, par degrés de la
  gamme, à l'octave la plus proche de la souris ; une fondamentale hors de la
  gamme, comme la♭, prend l'intervalle exact), *dans la gamme*
  (transposition tonale), *intervalles exacts* (réelle) ou *hauteurs
  exactes* ; « Ajuster aux accords » amène sur la note de l'accord la plus
  proche les notes du bloc qui tombent sur un temps hors de l'accord.

Chaque écriture, chaque collage et chaque changement de la bibliothèque est
une étape d'annuler / rétablir. Les blocs sont sauvegardés avec le projet et
suivent le tempérament (19-TET, 31-TET... : tout est compté en pas).

### Rythmes (onglet « Rythmes »)

Plusieurs lignes rythmiques superposées sur la même mesure, une par
instrument ou voix, comme un séquenceur pas à pas
(`core/include/mbox/rhythm/Rhythm.h`, `plugin/Source/widgets/RhythmWidget.*`) :

- **voix** : jusqu'à 12, chacune avec son son (percussion synthétisée, ou
  piano / guitare : note fixe, **basse** sur la fondamentale de l'accord,
  **accords**), mute / solo, volume. Clic sur un pas pour l'allumer (glisser
  pour en peindre plusieurs), clic droit ou Maj+clic pour un **accent** ;
- **mesure** : 4/4, 3/4, 2/4, 5/4, 6/8, 9/8, 12/8, 5/8 et 7/8 avec leur
  groupement (2+2+3, 3+2+2...). Les temps sont grisés en alternance et la
  petite barre sous chaque pas donne son **poids métrique** ;
- **polyrythmie** : chaque voix a son propre nombre de pas sur la mesure
  (12 pas contre 16 = 3 contre 4) ;
- **générateurs** (voix sélectionnée) : rythme **euclidien** E(k, n) avec
  rotation (Bjorklund, Toussaint 2005), **claves et cloches** (son et rumba
  3-2 / 2-3, bossa nova, tresillo, habanera, cinquillo, shiko, gahu,
  soukous, cloche bembé), **syncoper** (anticipe d'un pas les coups des temps
  forts), **contretemps**, décalage, effacer / remplir ;
- **grooves** qui remplissent toutes les voix : rock, house, funk, swing
  jazz, bossa nova, son cubain (basse tumbao anticipée), bembé 12/8,
  polyrythmie 3 contre 4 ;
- **swing** de 50 % (droit) à 75 % (pointé), sur les croches ou les doubles ;
  les coups sont dessinés là où ils sonnent ;
- **lecture** en boucle au tempo choisi, calée à l'échantillon sur l'horloge
  audio. « Suivre la progression » fait jouer basse et accords sur les
  accords de la composition, une mesure après l'autre ; sinon l'accord
  sélectionné, ou l'accord de tonique ;
- **lecture de la voix** : motif, intervalles entre coups (3-3-4-2-4),
  euclidien ou clave reconnus, **syncope** mesurée (Longuet-Higgins & Lee :
  somme des écarts de poids quand un silence plus fort suit un coup).

- **jouer avec la composition** : la case « Jouer avec la composition »
  envoie les voix sur la pièce. « Play » de l'onglet Composition les joue
  alors sur toute la progression (sections répétées comprises, au tempo de la
  composition) : percussions telles quelles, voix « basse » sur la
  fondamentale de chaque accord, voix « accords » sur ses voicings (elles
  remplacent alors l'accompagnement choisi). L'export MIDI ajoute une piste
  « Percussions » sur le canal 10 (General MIDI) et une piste par voix jouée.

La section est enregistrée avec le projet (AppState). Sa signature est celle
de la composition : la changer dans l'onglet Rythmes la change partout (les
mesures impaires y gardent leur groupement, 7/8 = 2+2+3 ou 3+2+2).

### Gammes d'accord (onglet « Composition », section « Gammes »)

La section « Gammes » du menu montre **quelle gamme jouer sur chaque accord** de
la progression (`mbox::theory::progressionChordScales`,
`core/include/mbox/theory/ChordScale.h`). Une gamme d'accord est une gamme sur
la fondamentale qui contient toutes les notes de l'accord (ré dorien sur Dm7,
sol mixolydien sur G7) ; ses autres notes sont :

- des **tensions disponibles** (9, 11, 13 et leurs altérations), en vert ;
- des **notes à éviter**, en rouge barré : un demi-ton au-dessus d'une note de
  l'accord (la 4 de l'ionien sur la tierce, la b6 de l'éolien sur la quinte,
  la b2 du phrygien et du locrien sur la fondamentale). Sur une dominante, b9
  et b13 restent des tensions.

Les gammes sont classées selon le contexte donné par l'analyse fonctionnelle :
un accord diatonique préfère le mode de sa tonalité locale (iii en do : mi
phrygien) ; une dominante prend la gamme de la tonalité qu'elle annonce (A7 →
Dm : ré mineur harmonique, donc la phrygien dominant ; l'altéré, la diminuée
demi-ton/ton et le lydien dominant suivent) ; une substitution tritonique
prend le lydien dominant ; un emprunt prend le mode homonyme (Fm en do : fa
dorien). Les notes de la mélodie écrite à la main sur l'accord doivent être
dans la gamme. Toutes les gammes du tempérament sont candidates (celles du
19-TET et du 31-TET comprises).

« Tous les accords », sous les cartes, résume la progression (chaque accord et
sa première gamme, clic : sélectionner l'accord). Les cartes de l'accord sélectionné montrent le
nom de la gamme, la gamme dont elle est un mode (« mode V de do majeur »),
ses notes en pastilles (notes de l'accord pleines, note caractéristique
cerclée d'orange, notes de la mélodie pointées) ; le survol explique le choix.
Un clic joue l'accord puis la gamme par-dessus ; « ↗ » ouvre la gamme dans
« Modes et gammes » **sans changer la tonalité** : l'en-tête indique l'accord
d'origine, « Revenir à la tonalité » ramène la tonalité de l'éditeur et « En
faire la tonalité » adopte la gamme.

### Polyaccords et structures supérieures (onglet « Composition », section « Polyaccords »)

Cette section du menu superpose une triade à l'accord sélectionné
(`core/include/mbox/theory/UpperStructures.h`). Deux listes au choix :

- **Structures supérieures** (`mbox::theory::upperStructures`) : des triades
  faites de notes de l'accord et de ses tensions, avec au moins une tension.
  L'accord s'enrichit sans changer de fonction : mi majeur sur G7 donne 13, b9
  et 3, donc G13(b9). Main gauche : basse, tierce, septième ; main droite : la
  triade en position serrée. La quinte juste est laissée de côté (« Notes… »
  la remet). L'ordre suit la place de l'accord : notes de la tonalité locale ou
  de la tonalité visée d'abord, tensions altérées bienvenues sur une dominante
  qui se résout, triades qui frottent contre la mélodie écrite en dernier. Une
  simple triade reçoit la septième sous-entendue (V devient V7, un autre
  accord majeur maj7, un mineur m7). La gamme qui contient le tout est indiquée.
- **Polyaccords** (`mbox::theory::polychords`) : toutes les triades majeures et
  mineures par-dessus l'accord complet, de la plus douce à la plus dure
  (demi-tons et tritons entre les deux accords), avec les cas connus (accord
  de Pétrouchka, accord d'Elektra). Le symbole est `F#|C`, écrit en fraction
  sur la portée.

Chaque carte montre les deux accords l'un sur l'autre, le nom du tout et le
rôle de chaque note de la triade : bleu, déjà dans l'accord ; vert, tension
dans la tonalité ; orange, hors de la tonalité. La barre du bas va du doux au
dur. Un clic fait entendre l'accord, puis la triade par-dessus, puis l'accord
suivant ; « ↻ » renverse la triade ; « + » ou un double-clic l'écrit. La carte
déjà écrite est marquée « en place ». La basse de l'accord est gardée. Changer
de « Voicing » dans *Accord sélectionné* garde une structure supérieure
(l'accord reste G13(b9), autrement disposé) ; un polyaccord revient à l'accord
simple.

En N-TET, la triade est posée de façon à partager exactement les pas de
l'accord (en 31-TET, le mi majeur sur G7 prend le si de l'accord, donc un sol♯
et non un la♭). L'export MusicXML garde toutes les notes d'un polyaccord, mais
n'en chiffre que l'accord du bas.

### Widget « Piano / guitare »

Affiche les notes actives sur un clavier et un manche, nomme l'accord et montre
où ses notes se trouvent ailleurs sur le manche. Un clic sur une touche ou une
case active/désactive une note (une case par corde, comme sur une vraie
guitare). Les boutons `<` `>` parcourent les doigtés jouables de l'accord
courant (ou de l'accord sélectionné dans la progression si rien ne joue). Les
notes activées à la main sont jouées sur la sortie MIDI (case « Sortie MIDI »,
dans n'importe quel tempérament : voir « Sortie MIDI microtonale »). Les deux instruments se redessinent pour le
tempérament choisi : N touches et N frettes par octave.

### Son piano / guitare

Les widgets jouent un vrai son, sans échantillons (rien à embarquer, aucune
licence). Les deux sont des modèles modaux : chaque partiel a son niveau et sa
durée, les aigus s'éteignant bien avant les graves, comme sur une vraie corde.
Pour la guitare, le niveau dépend de l'endroit où la corde est pincée, de la
douceur du doigt et des résonances de la caisse ; pour le piano, de la position
et du feutre du marteau et de la table d'harmonie, avec une corde raide
(partiels inharmoniques) et deux ou trois cordes légèrement désaccordées par
note. Les niveaux et les durées sont calés sur des mesures de vrais instruments. Chaque note
est jouée à sa fréquence exacte dans le tempérament courant, N-TET compris.

- Piano / guitare : un clic sur une touche joue du piano, un clic sur une case
  joue de la guitare, un doigté choisi avec `<` `>` est gratté.
- Carte tonale : l'accord cliqué est joué en plus d'être ajouté à la progression.
- Composition : bouton « Play » (une mesure de 4 temps par accord, tempo
  réglable, « Boucle »), qui sélectionne l'accord joué pour que les autres
  onglets suivent. Un clic sur une mesure joue l'accord.
- Composition, menu « Accompagnement » (à côté du son) : comment « Play » joue
  les accords (`mbox::theory::realiseAccompaniment`,
  `core/include/mbox/theory/Accompaniment.h`) :
  - **accords plaqués** (par défaut) ou **répétés** à chaque temps ;
  - **arpège montant** ou **montant-descendant** en croches, tenu comme
    avec la pédale ;
  - **basse d'Alberti** (grave - aigu - milieu - aigu, en croches) ;
  - **basse et accords** (« pompe ») : basse seule sur 1 et 3 (la quinte en
    dessous sur 3), voix supérieures sur 2 et 4 ;
  - **comping jazz** sur le rythme Charleston (1, puis le « et » de 2
    anticipé) ;
  - **strumming guitare** : bas, bas-haut, haut-bas-haut en croches, les
    coups vers le haut grattés de l'aigu vers le grave sans la basse ;
  - **accords arpégés** : les notes égrenées de la plus grave à la plus aiguë ;
  - **trémolo** : notes graves et aiguës en alternance rapide ;
  - **rythme du morceau** : celui que le compositeur a écrit, pour les morceaux
    de la bibliothèque.

  « Jeu », dans « Accord sélectionné », arpège ou met en trémolo un seul accord.

  La portée écrit ce qui est joué : les notes d'un arpège, le rythme de
  l'accompagnement ou du morceau, les signes d'arpège et de trémolo. « Rythme
  joué » (section « Affichage et analyses »), décoché, réécrit chaque accord en
  un bloc tenu.

  Le motif repart à chaque accord, reprend son voicing tel qu'il est écrit
  (donc dans n'importe quel N-TET) et s'arrête à la fin de l'accord. Le choix
  est sauvegardé avec le projet ; le changer pendant la lecture repart de
  l'accord joué.
- Le sélecteur « Son : piano / guitare / muet » est partagé par tous les
  onglets et sauvegardé avec le projet ; « muet » coupe tous ces sons.

Ces notes passent par la même voie audio que le synthé du spectrogramme : elles
sortent sur la sortie audio du plugin (indépendamment de la case « Audible »)
et apparaissent dans le spectrogramme quand sa source est le synthé interne.

### Modes et gammes (onglet « Modes et gammes »)

Explore les gammes et leurs modes, et fixe la tonalité de tout l'éditeur.

- **Catalogue** (`core/include/mbox/theory/Scale.h`) : 54 gammes en 9 familles —
  modes du majeur, du mineur mélodique et du mineur harmonique, autres gammes à
  7 notes (majeur harmonique, double harmonique, hongroise...), pentatoniques et
  blues, gammes symétriques (par tons, diminuées, augmentée), maqamat en quarts
  de ton (rast, bayati, saba, sikah), gammes propres au **19-TET** (mésotonique
  12 notes, kleismique, sensi, négri, sémaphore, magique, godzilla) et au
  **31-TET** (mohajira / diatonique neutre, orwell, miracle, harmoniques 8 à 15,
  mineur septimal). Une gamme n'est proposée que dans les tempéraments où elle
  sonne comme prévu (`scales::usableIn` : degrés distincts, moins de 18 cents
  d'écart) ; les gammes 12-TET restent proposées partout. Chaque mode sans nom
  d'une gamme existe aussi (`scales::modeOf`, « Kleismique [7], mode 3 ») et se
  sauvegarde avec le projet.
- **Analyse** (`core/include/mbox/theory/Modes.h`) : noms de notes lus sur la
  chaîne de quintes du tempérament (do# et réb distincts en 19-TET, demi-dièses
  du 31-TET), degrés (`b3`, `#4`, `½b3` pour une tierce neutre), structure en pas
  et en cents, notes caractéristiques d'un mode par rapport au majeur / mineur
  naturel, gamme parente (« Mode II de do majeur »), modes sur la même tonique
  classés du plus lumineux au plus sombre, triades et septièmes sur chaque degré.
- **Widget** : liste des gammes à gauche (clic = tonalité), cercle des N pas de
  l'octave avec la gamme en polygone (clic sur une note = l'écouter), modes en
  pastilles (clic = passer à ce mode), accords des degrés (clic = écouter et
  ajouter à la progression), bouton « Écouter la gamme ».
- **Ailleurs** : le piano et le manche montrent les notes de la gamme en vert
  (tonique cerclée, case « Gamme ») ; la carte tonale marque d'un point vert les
  accords qui appartiennent au mode choisi (dorien, lydien...) ; le sélecteur de
  gamme de l'en-tête est groupé par famille et filtré selon le tempérament.

### Harmonisation d'une mélodie (onglet « Harmonisation »)

On écrit une mélodie et l'onglet propose plusieurs harmonisations dans la
tonalité courante :

- **Saisie** : clic dans la grille pour poser une note (durée choisie dans
  « Note »), glisser une note pour la déplacer, clic sur une note pour
  l'effacer, clic droit pour changer sa durée ; clic sur le clavier à gauche
  ou note jouée sur l'entrée MIDI (« Saisie MIDI ») pour l'ajouter à la fin ;
  `⌫` retire la dernière note. La mélodie détectée par l'**analyse audio**
  peut aussi être envoyée ici (menu « Importer dans la composition »).
  « Détecter » devine la tonalité de la mélodie (profils de Krumhansl-Kessler).
- **Rythme harmonique** : un accord par temps, deux par mesure, un par mesure
  ou toutes les deux mesures.
- **Propositions**, une par style puis des variantes : *Classique* (I, IV, V),
  *Fonctionnelle* (septièmes, ii - V - I), *Dominantes secondaires* (qui
  résolvent sur leur cible), *Emprunts modaux* (iv, bVI, bVII...), *Jazz*
  (septièmes, la mélodie peut être une 9e / 11e / 13e : Cmaj9, Dm11...). Chaque
  accord est noté selon les notes de la mélodie qu'il porte (notes de l'accord
  sur les temps forts, notes étrangères tenues pénalisées, notes de passage
  tolérées) et chaque enchaînement selon sa force fonctionnelle ; un Viterbi
  à k meilleurs chemins trouve les progressions, qui finissent sur la tonique.
- **Écouter** (Play, ou double-clic sur une proposition) : mélodie et accords,
  chacun activable. Dans la grille, les notes de la mélodie sont bleues quand
  elles appartiennent à l'accord, rouges sinon, et les notes de chaque accord
  sont teintées en fond.
- **Modifier un accord** : clic sur un accord de la bande « Accords » pour
  l'accord possible suivant, clic droit pour la liste classée.
- **Insérer dans la progression** (remplacer ou ajouter) : les accords
  arrivent dans l'onglet Composition avec leur durée et un voicing sous la
  mélodie, enchaîné au plus près.

La mélodie est sauvegardée avec le projet. Le moteur est dans `core/`
(`mbox::theory::harmonizeMelody`, `Reharmonization.h`) et testé ; il marche
dans tous les tempéraments (la mélodie est lue au plus proche en 12-TET pour
l'harmonie fonctionnelle, les accords sont réalisés en N-TET).

### Mélodie et basse écrites à la main (onglet « Composition »)

Dans la section « Mélodie et basse », les listes « Mélodie » et « Basse » ont
un choix « Écrite à la main », qui donne une portée où écrire soi-même, en phase avec les accords (mélodie en vert au-dessus du
grand système, basse en orange en dessous) :

- **clic** sur la portée : écrit une note de la « Valeur » choisie (croche à
  ronde) à cet endroit, hauteur dans la tonalité ; une note fantôme montre où
  le clic écrira, les silences s'écrivent en soupirs / pauses ;
- **glisser** une note vers le haut ou le bas la déplace de degré en degré ;
  **↑ / ↓** : degré suivant de la gamme, **Maj** : un pas du tempérament
  (demi-ton en 12-TET, ½ dièse en 19 / 31-TET), **Ctrl** : octave ;
  **← / →** : note précédente / suivante ;
- **1 à 4** : noire à ronde, **8** : croche, **.** : pointée ; **Suppr** efface ;
  clic droit : valeur, suppression, effacer la ligne, repartir d'une ligne générée.

Modifier une ligne générée la fait passer en « Écrite à la main » avec ses
notes : on peut partir d'une basse ou d'un contrechant généré et le retoucher.
Chaque note appartient à son accord et le suit quand on insère, déplace ou
supprime des accords. Une ligne générée est écrite contre la ligne écrite à la
main (pas de quintes ni d'octaves parallèles avec elle). « Fautes » vérifie
aussi ces lignes contre les accords, à chaque note. « Harmoniser… » envoie la
mélodie à l'onglet Harmonisation ; y insérer une harmonisation ramène les
accords et la mélodie sur la portée. Tout est sauvegardé avec le projet et
converti quand le tempérament change.

### Variations de motif (onglet « Composition »)

Sur la portée de la mélodie (ou de la basse), **Maj + clic** sur une autre note
(ou **Maj + ← / →**) sélectionne un motif : plusieurs notes à la suite. Les
flèches **↑ / ↓** déplacent alors tout le motif (degré de la gamme, Maj : un
pas du tempérament, Ctrl : octave) et **Suppr** l'efface. La section
« Variations du motif » s'ouvre alors dans le menu de gauche et propose :

- **renversement** tonal (miroir dans la gamme autour de la première note) et
  réel (intervalles exacts), **rétrograde**, **rétrograde du renversement** ;
- **augmentation** (valeurs doublées) et **diminution** (divisées par deux,
  quand le motif n'a pas de croches) ;
- **séquences** tonales (copies transposées dans la gamme) et réelles (chaque
  copie garde ses intervalles exacts), montantes ou descendantes, 2 à 6 fois ;
- **transpositions** diatonique et réelle.

L'intervalle (seconde à octave, en degrés de la gamme), le sens et le nombre
de répétitions des séquences se règlent au-dessus des cartes. Chaque carte
dessine la variation sur le motif (en gris). **Clic** : l'écouter (avec les
accords dessous si « Avec les accords » est coché), **double-clic** ou
« Remplacer le motif » : l'écrire à sa place, « Écrire après le motif » : juste
après, à la place des notes qui y étaient. Une note qui passe un changement
d'accord est répétée sur le nouvel accord ; ce qui dépasse la fin de la
progression est signalé. La variation écrite reste sélectionnée : on peut la
varier à son tour. Une variation réelle identique à la tonale n'est pas
répétée. Le moteur est dans `core/` (`mbox::theory::motifVariations`,
`MotifVariations.h`), testé, et marche dans tout N-TET.

### Basse et contrechant générés (onglet « Composition »)

Les menus « Basse » et « Mélodie » (contrechant) écrivent une ligne de basse et/ou un
contrechant sur la progression : une note par accord, en blanches ou en noires
(walking bass). Chaque ligne a sa propre portée en couleur (contrechant au-dessus
du grand système, basse en dessous), est jouée avec les accords par « Play » et
est réécrite dès que les accords, la tonalité ou le tempérament changent ;
« ↻ » propose une autre version. Le réglage est sauvegardé avec le projet.

Les lignes suivent les règles de conduite des voix du contrepoint tonal
(`mbox::theory::writeLine`, programmation dynamique sur les paires de notes) :
note de l'accord sur le premier temps (la basse garde le renversement du
voicing, le contrechant préfère tierces et septièmes), notes de passage et
broderies amenées et quittées par degré conjoint, approches chromatiques en
noires, pas de sauts augmentés ni de septième ni au-delà de l'octave, saut
compensé, pas de quintes ni d'octaves parallèles avec les voix extrêmes (le
contrechant est écrit contre la basse générée), mouvement contraire préféré,
septième qui descend, sensible qui monte à la tonique, fin sur la fondamentale.
Fonctionne dans tout N-TET.

### Analyse schenkérienne (onglet « Composition »)

Le menu « Schenker » (section « Affichage et analyses ») lit la mélodie (écrite à la main ou générée ; sans
mélodie, la voix supérieure des accords) comme le ferait une analyse
schenkérienne simplifiée, et l'affiche sur la portée :

- **ligne fondamentale (Urlinie)** : la descente par degrés conjoints de la
  note de tête (Kopfton ^3, ^5 ou ^8) jusqu'à la tonique, notes cerclées en
  violet, hampes reliées par une barre et degrés (^3 ^2 ^1) au-dessus. Elle
  est choisie par programmation dynamique : notes de l'accord, temps forts,
  durée, ^2 sur la dominante, ^1 sur la tonique finale, même registre. Une
  pièce qui s'arrête sur la dominante donne une **interruption** (3-2 ||) ;
- **arpègement de la basse (Bassbrechung)** : I - V - I sous la basse (la
  ligne de basse si elle existe), avec la prédominante (IV, ii) au plan moyen ;
- **plan moyen** : une note structurelle par harmonie (par demi-mesure pour
  les accords longs), la **montée initiale** (Anstieg) vers la note de tête et
  les **progressions linéaires** (Terzzug, Quartzug, Quintzug...) en liaisons ;
- **premier plan** : chaque ornement est nommé sous sa note — note de passage
  (np), broderie (br), appoggiature (app), retard (ret), anticipation (ant),
  échappée (éch), arpègement (arp), répétition (rép) — et rattaché à la note
  structurelle qu'il prolonge.

« Premier plan », « Plan moyen » et « Arrière-plan » estompent les notes des
niveaux inférieurs, pour lire la réduction couche par couche (les accords
s'effacent aussi derrière la mélodie). Un panneau sous la portée explique la
structure trouvée (complète ou non, et pourquoi) ; un clic sur une ligne
sélectionne l'accord. Les intervalles sont jugés en cents, donc l'analyse
marche dans tout N-TET ; la ligne fondamentale demande une gamme à 7 degrés.
C'est une lecture mécanique, pas celle d'un analyste : elle propose une
réduction plausible, à discuter. Le moteur est dans `core/`
(`mbox::theory::analyseSchenker`, `Schenker.h`) et testé.

### Fautes de conduite des voix (onglet « Composition »)

Le bouton « Fautes » (section « Affichage et analyses ») vérifie la conduite des voix de la progression, telle
qu'elle est écrite sur la portée (avec « Conduite des voix », les voicings
recalculés ; sinon ceux de la progression, dans le vrai tempérament). Les
notes en cause sont entourées et reliées d'un accord à l'autre (rouge :
faute, orange : avertissement). Une ligne sous la portée les compte et cite la
première ; « Tout voir » ouvre le panneau qui explique chaque
cas : ce qui se passe, pourquoi c'est un problème et comment le corriger. Un
clic sur une ligne sélectionne l'accord.

| Règle | Gravité |
| --- | --- |
| Quintes / octaves (ou unissons) parallèles, entre toutes les paires de voix | faute |
| Quintes / octaves par mouvement contraire | avertissement |
| Quinte / octave directe (basse et soprano, soprano par saut) | avertissement |
| Sensible de la dominante qui ne monte pas à la tonique (V, V7, vii°, dominantes secondaires, cadence rompue) | faute aux voix extrêmes, avertissement aux voix intérieures (permis si elle descend sur la quinte de I) |
| Sensible doublée dans l'accord de dominante | faute |
| Septième d'accord qui ne descend pas par degré conjoint | faute |
| Chevauchement : une voix dépasse la note précédente de sa voisine | avertissement |
| Plus d'une octave entre deux voix supérieures voisines | avertissement |
| Saut de plus d'une octave, triton mélodique | avertissement |

Les voix sont les notes de chaque accord de la plus grave à la plus aiguë
(basse, ténor, alto, soprano à 4 voix). Quand deux accords n'ont pas le même
nombre de notes, seules la basse et le soprano sont comparées. Comme un accord
est un ensemble de notes, un croisement de voix apparaît comme un
chevauchement. Les intervalles sont comptés dans le tempérament courant (la
quinte vaut 11 pas en 19-TET, 18 en 31-TET). Le moteur est dans `core/`
(`mbox::theory::checkVoiceLeading`) et testé.

### Contrepoint par espèces (onglet « Contrepoint »)

Un exercice guidé de contrepoint à deux voix, d'après Fux (*Gradus ad
Parnassum*) : on écrit une voix contre un cantus firmus en rondes, au-dessus
ou au-dessous, et l'onglet corrige.

- **Cantus** : les six cantus de Fux (un par mode : dorien, phrygien, lydien,
  mixolydien, éolien, ionien) ou le sien (« Modifier le cantus » : clic après
  la dernière note pour ajouter une ronde ; le mode est celui de la finale).
- **Espèces** : 1re (note contre note), 2e (deux blanches, note de passage),
  3e (quatre noires : passage, broderie, double broderie, cambiata),
  4e (syncopes et retards 7-6, 4-3, 2-3 à la basse), 5e (contrepoint fleuri,
  croches par paires).
- **Écrire** : un clic sur la portée écrit la note suivante (valeur de
  l'espèce, ou choisie en 5e espèce) ; glisser ou ↑↓ change la hauteur, `#`,
  `b`, `n` altèrent (la sensible à la cadence), Retour arrière efface la
  dernière note. Chaque note est jouée avec la note du cantus. Les intervalles
  sont chiffrés entre les portées (dissonances en orange, retards entre
  parenthèses).
- **Indice** : des points verts montrent les hauteurs possibles pour la note
  suivante, sans faute. **Correction en direct** signale les fautes au fil de
  l'écriture.
- **Vérifier** : fautes (rouge) et maladresses (orange), avec la mesure, les
  notes, l'intervalle et une explication ; un clic sur une ligne entoure les
  notes en cause. Note sur 20 (3 points par faute, 1 par remarque).
- **Solution** : écrit un contrepoint sans faute (recherche avec retour
  arrière sous les règles du vérificateur) ; un autre clic en donne un autre.

Règles vérifiées : consonances (la quarte est dissonante à deux voix), début
sur une consonance parfaite (pas de quinte sous le cantus), fin à l'unisson ou
à l'octave, cadence par mouvement contraire conjoint (sixte majeure → octave,
tierce mineure → unisson, sensible haussée en dorien, mixolydien et éolien),
traitement des dissonances selon l'espèce, retards (2-1 et 7-8 à la basse
interdits, 4-5 faible), quintes et octaves parallèles, par mouvement contraire,
sur des temps successifs (et sur les résolutions de syncopes), quintes et
octaves directes, unisson au milieu, croisement, écart, plus de trois tierces
ou sixtes parallèles, notes répétées, intervalles mélodiques interdits (triton,
seconde augmentée, septième, plus d'une octave), sauts non compensés, sauts
successifs, triton contourné, point culminant répété, ambitus, notes étrangères
au mode, valeurs de l'espèce.

L'exercice est modal et diatonique : les notes sont épelées (une quinte
diminuée n'est pas une quinte juste, quel que soit le tempérament). Il marche
dans tout N-TET : les deux voix sont jouées et mesurées dans le tempérament
courant (le panneau donne la taille de l'intervalle en cents et en pas, par
ex. sixte majeure = 890 cents, 23 pas en 31-TET). Le moteur est dans `core/`
(`mbox::theory::checkCounterpoint`, `writeCounterpoint`,
`SpeciesCounterpoint.h`) et testé.

### Lecture de notes au clavier MIDI (onglet « Lecture »)

De courtes partitions de quatre mesures à jouer sur le clavier MIDI, ou à la
souris sur le clavier dessiné en bas. Le menu de gauche choisit trois choses ;
chaque choix s'explique dans son info-bulle :

- **Exercice** : *Notes*, *Intervalles* et *Accords* se lisent à son rythme (la
  partition attend la bonne touche) ; *Rythme* (n'importe quelle touche) et
  *Mélodie* se jouent au métronome, après une mesure pour rien ;
- **Niveau**, de *Débutant* (cinq notes à partir du do, noires et blanches) à
  *Expert* (trois lignes supplémentaires, toutes les armures, doubles
  altérations, triolets) ;
- **Clé** : sol, fa, les deux portées du piano, ut 3, ut 4, ou une clé au hasard
  à chaque partition.

Une note lue du premier coup devient verte, orange après une erreur ; la touche
jouée par erreur s'affiche en rouge à côté. En mesure, une note compte jusqu'à
140 ms du temps ; au-delà de 60 ms elle est marquée « tôt » ou « tard », et le
bilan donne l'écart moyen. Une lecture arrêtée en route, ou sans aucune note
reçue, ne compte pas dans le score.

- **Aide** : noms des notes jamais, après une erreur (la touche s'allume aussi
  au bout de trois erreurs) ou toujours ; C D E ou Do Ré Mi selon l'en-tête.
- **Armure** : tirée au sort selon le niveau, ou celle de la tonalité de l'appli.
- **Octave exacte** : à décocher pour jouer sur un petit clavier.
- Dans « Notes », les positions souvent ratées reviennent plus souvent et sont
  listées sous la partition.
- **Raccourcis** : Entrée pour une nouvelle partition, Espace pour démarrer,
  arrêter ou recommencer.

Les partitions sont écrites pour un clavier de 12 touches par octave ; dans un
autre tempérament, chaque touche sonne au pas le plus proche. La génération et
la correction sont dans `core/` (`mbox::theory::reading`, testées dans
`SightReadingTests.cpp`). `NoteOnLog` garde l'instant exact de chaque touche,
mesuré par le thread audio, pour juger le rythme.

### S'entraîner sur un morceau au piano (onglet « Entraînement »)

Les notes du morceau descendent en blocs au-dessus d'un clavier ; il faut les
jouer, sur le clavier MIDI ou à la souris, quand elles touchent les touches.
Bleu : main droite, orange : main gauche. Une note jouée à temps devient verte, une
note manquée rouge ; une fausse touche s'allume en rouge, et « tôt » ou « tard »
s'affiche au-dessus d'une note en avance ou en retard.

- **Morceau** : le morceau complet ou une section du projet (avec les reprises),
  ou un morceau de la bibliothèque, joué ici sans être ajouté au projet. Le choix
  se fait par genre, par compositeur ou par recherche ; les accents sont
  facultatifs, et le meilleur score s'affiche à côté de chaque morceau.
- **Vitesse** : ×0,1, ×0,25, ×0,5, ×0,75, ×1, ou n'importe laquelle de 10 à 150 %
  avec le curseur, même en cours de route.
- **M'attendre** : le morceau s'arrête sur chaque note jusqu'à la bonne touche ;
  un point montre laquelle.
- **Main droite, main gauche ou les deux** : avec « Accompagnement »,
  l'application joue l'autre main et les percussions. La mélodie est à droite,
  la basse à gauche ; les accords sont répartis selon ce que la main atteint
  (une neuvième), ce n'est donc pas toujours le choix d'un pianiste.
- **Frise** : tout le morceau, coloré par ce qui a été joué. Un clic part d'une
  mesure, un glissement choisit un passage ; « En boucle » le répète.
- **Score de justesse**, quand le morceau est joué en mesure du début à la fin :
  chaque note vaut de 1 (à temps) à 0,5 (à la limite), 0 si elle est
  manquée, et une fausse touche compte comme une note manquée de plus. Une note
  compte jusqu'à 150 ms de son temps, et jusqu'à 400 ms au ralenti. Le record est
  retenu par morceau, main et vitesse, sur l'ordinateur pour la bibliothèque et
  jusqu'à la fermeture de la fenêtre pour les morceaux du projet.
- **Raccourcis** : Espace pour démarrer ou arrêter, Entrée pour revenir au début.

La durée des notes tenues n'est pas jugée. Dans un autre tempérament que le
12-TET, une note se joue sur la touche la plus proche et garde sa hauteur exacte.

Le calcul est dans `core/` (`mbox::theory::practice`, testé dans
`PianoPracticeTests.cpp`) ; `state/PracticePiece` prépare le morceau et
`widgets/practice/` le dessine.

### Espace des accords de 3 notes (onglet « Espace des accords 3D »)

Chaque accord de 3 notes (multiensemble de classes de hauteur du N-TET courant,
364 en 12-TET) est un point de l'orbifold de Tymoczko (*The Geometry of Musical
Chords*, Science 2006), un prisme à section triangulaire :

- l'axe vertical est la transposition (la somme des notes) ; le haut est
  recollé au bas après un tiers de tour ;
- les accords augmentés (équidistants) sont sur l'axe central, les majeurs et
  mineurs tournent autour, les accords à note doublée sont sur les faces et les
  unissons sur les arêtes ;
- la distance entre deux points est la taille de la conduite de voix qui les
  relie ; les traits fins joignent les accords à un pas de distance.

Les notes actives allument tous les accords de 3 notes qu'elles contiennent
(un accord de septième en allume quatre), la progression est tracée en orange,
et un clic sur un point joue cet accord. Navigation : glisser pour tourner,
Maj/clic droit pour déplacer, molette pour zoomer, double-clic pour recentrer.
Toute la géométrie (`mbox::geometry`) est dans `core/` et testée ; elle accepte
des hauteurs fractionnaires, donc n'importe quel tempérament.

Avec « Transformations P/L/R », chaque triade majeure est reliée à ses trois
voisines néo-riemanniennes (P rose, L cyan, R jaune) : elles forment une
chaîne autour de l'axe central. La triade courante (jouée, sinon l'accord
sélectionné de la progression) montre ses trois voisines et leur nom. Les
traits de la progression et des transformations suivent la vraie conduite de
voix et passent par les faces recollées quand elle fait le tour du prisme.

### Transformations néo-riemanniennes et Tonnetz (onglet « Tonnetz »)

P (parallèle : do ↔ do mineur), L (sensible : do ↔ mi mineur) et R (relatif :
do ↔ la mineur) relient deux triades qui partagent deux notes : une seule voix
bouge. N (= RLP, do ↔ fa mineur), S (= LPR, do ↔ do# mineur) et H (= LPL,
do ↔ lab mineur) en sont des composées. Le cœur (`mbox::theory::neo`) calcule
ces transformations, la voix qui bouge et le plus court chemin P/L/R entre
deux triades.

Le Tonnetz place les notes sur un réseau triangulaire (quintes vers la droite,
tierces majeures en diagonale) : chaque triangle est une triade (majeure vers le
haut, mineure vers le bas) et P, L, R la retournent sur l'un de ses côtés.

- La triade courante est allumée, ses voisines P, L, R portent leur lettre ;
  les triades de la tonalité sont plus claires.
- Les boutons P, L, R, N, S, H transforment la triade courante en ne bougeant
  que la voix concernée. « Enchaîner dans la progression » insère directement
  le résultat après l'accord sélectionné : on compose en marchant sur le réseau.
- Clic sur un triangle : jouer la triade ; Maj+clic : l'insérer dans la
  progression.
- La progression est tracée sur le réseau, chaque pas étiqueté par son mot
  P/L/R le plus court ; le panneau de droite en donne l'analyse
  (do → la mineur : R, fa → fa mineur : P, fa mineur → do : N (RLP)...).

En N-TET, les triades sont construites sur la tierce majeure M et la quinte F du
tempérament (tierce mineure = F − M) : P, L, R restent des involutions qui ne
bougent qu'une voix, d'un nombre de pas différent (P bouge la tierce d'1 pas en
12- et 19-TET, de 2 en 31-TET). Le Tonnetz est tracé avec les quintes et tierces
du tempérament. En 24-TET, les quintes n'atteignent qu'un pas sur deux : deux
familles de triades sans chemin P/L/R entre elles. Les tempéraments où M + m ≠ F
pour les accords de la bibliothèque (22-TET...) n'ont pas de Tonnetz.

### Statistiques d'un morceau (onglet « Statistiques »)

Les habitudes d'écriture de la composition en cours (accords, mélodie et basse
écrites à la main), calculées par `mbox::theory::computePieceStatistics`
(`core/include/mbox/theory/PieceStatistics.h`) :

- **habitudes** : quelques phrases qui résument ce qui ressort (mélodie
  conjointe ou disjointe, enchaînement favori, mouvements de fondamentale,
  part du temps passée hors de la gamme) ;
- **hauteurs** : combien de temps sonne chaque classe de hauteur (accords,
  mélodie, basse ou tout), dans l'ordre chromatique ou des quintes, notes de la
  gamme en bleu, les autres en orange ; fonctionne en 19 et 31-TET ;
- **intervalles mélodiques** de la mélodie ou de la basse (descendants à
  gauche, montants à droite), part des mouvements conjoints, des sauts, des
  notes répétées, ambitus. Sans ligne écrite à la main : la voix supérieure
  (ou la plus grave) des accords ;
- **mouvements de fondamentale** classés selon Schoenberg (forts : quinte et
  tierce descendantes ; superforts : secondes ; faibles : quinte et tierce
  montantes) et matrice des fonctions T / SD / D ;
- **enchaînements fréquents** de deux et trois accords (chiffrage dans la
  tonalité locale de l'analyse fonctionnelle) : un clic sélectionne
  l'occurrence suivante dans la composition. Dessous : qualités d'accords,
  origines (diatoniques, secondaires, emprunts...), renversements, rythme
  harmonique, cadences et modulations.

### Matrice sérielle (onglet « Matrice sérielle »)

Le dodécaphonisme généralisé à n'importe quel tempérament : une série de 12,
19, 31... sons (ou plus courte : 7 sons en 12-TET, 12 sons en 31-TET) et ses
4 × N formes.

- **Saisie** : numéros de pas (`0 11 7 8 3...`, `t`/`e` pour 10/11 en 12-TET)
  ou noms de notes (`G Bb D F#...`, `Sol Sib Ré Fa#...`) ; bouton
  **Aléatoire**, **Tous-intervalles** (tous les intervalles successifs
  différents, possible seulement quand N est pair) et une liste de **séries
  célèbres** (Berg, Schoenberg, Webern, Nono). Les notes répétées sont
  retirées et signalées ; chaque tempérament garde sa propre série.
- **Matrice** : la série en première ligne, son renversement en première
  colonne. Étiquettes P à gauche, R à droite, I en haut, RI en bas, en
  indices absolus (P n commence sur le pas n, R n est le rétrograde de P n)
  ou relatifs (case « P0 = la série »). Numéros de pas ou noms de notes.
- **Clic sur une étiquette** : sélectionne la forme (numérotée dans son sens
  de lecture) et la joue ; **Ajouter à la mélodie** la place à la suite de la
  mélodie de l'onglet Harmonisation, **Afficher sur les instruments** allume
  ses notes sur le piano et la guitare. **Clic sur une case** : toutes les
  occurrences de cette note.
- **Analyse** : série complète ou non (notes absentes), intervalles
  successifs, série tous-intervalles, symétries (formes égales à la série,
  comme le rétrograde transposé de la Symphonie op. 21 de Webern) et
  combinatorialité hexacordale (formes dont le premier hexacorde complète
  celui de la série).

Le calcul est dans `mbox::theory::ToneRow` / `rowMatrix`
(`core/include/mbox/theory/ToneRow.h`) et testé, y compris la recherche des
formes qui contiennent un fragment (`formsContaining`).

### Théorie des ensembles (onglet « Ensembles (Forte) »)

L'onglet analyse un ensemble de classes de hauteurs : les notes jouées ou
cliquées sur le cercle chromatique, l'accord sélectionné de la progression ou
la gamme de la tonalité. On peut aussi taper un numéro de Forte (`4-Z15`) ou une
liste de pas (`0 4 7`). Le cœur (`mbox::theory::sets`) calcule :

- la **forme normale** et la **forme première** (convention de Rahn, et celle
  de Forte quand elle diffère : 5-20, 6-Z29, 6-31, 7-18, 7-20, 8-26) ;
- le **numéro de Forte** en 12-TET, avec le Z, et un nom usuel quand il y en a
  un (4-27 : 7e de dominante / semi-diminuée, 6-34 : accord mystique, 8-28 :
  octatonique...) ; dans les autres tempéraments, un numéro de catalogue bâti
  de la même façon (classes d'une taille classées par forme première), avec le
  nombre total de classes (lemme de Burnside : 12 trichordes en 12-TET, 30 en
  19-TET, 80 en 31-TET) ;
- le **vecteur d'intervalles** (floor(N/2) classes d'intervalles) ;
- l'**invariance** : les Tn et TnI qui laissent l'ensemble inchangé (les axes de
  symétrie sont tracés en pointillés sur le cercle) et le nombre d'ensembles de
  la classe ; les Tn / TnI qui gardent le plus de notes communes ;
- le **complément** et les partenaires de la **relation Z** (même vecteur
  d'intervalles, autre classe), cherchés par retour arrière dans n'importe
  quel N-TET ;
- les **sous-ensembles** de 3 et 4 notes contenus (la gamme majeure contient
  six accords parfaits 3-11) ;
- les modules des **coefficients de Fourier** |f(k)| (Quinn, Amiot, Yust), en %
  du maximum possible pour cette taille : en 12-TET f5 mesure le caractère
  diatonique, f3 l'hexatonique, f4 l'octatonique, f6 la gamme par tons.

Les boutons remplacent les notes par la forme première, le complément, le
renversement ou un partenaire Z. En bas, chaque accord de la progression porte
sa classe et l'opération qui mène au suivant (do → la mineur : T4I, sol → do : T5).

### Glisser-déposer le MIDI vers le DAW

Sans passer par un fichier à exporter, on attrape un bouton et on le lâche
sur une piste du DAW, comme un `.mid` venu de l'explorateur. Dans FL Studio :
sur un canal du **Channel rack**, sur le **piano roll** ou sur le fond de la
fenêtre (Maj saute la fenêtre d'import, Alt la force).

- Onglet **Composition**, section « Glisser vers le DAW » du menu : **Tout** (une piste
  par ligne, avec les voix de l'onglet Rythmes envoyées à la composition),
  **Accords**, **Mélodie** ou **Basse**. Le bouton « MIDI… » de la barre du
  haut se glisse aussi (tout).
- Onglet **Blocs mélodiques** : « Vers le DAW » glisse la ligne affichée
  (groupe « Écrire ») ou le bloc choisi (au-dessus de son nom).

Chaque ligne garde sa place depuis le début du morceau. Le tempo et la mesure
sont dans le fichier, et une ligne seule tient en une seule piste. Les notes
suivent le réglage du bouton MIDI de l'en-tête (pitch bend, MPE...), comme les
exports. Le fichier temporaire est gardé un jour puis effacé
(`MidiDragButton`, `state/CompositionMidi.h`).

### Exporter la partition en MusicXML (onglet « Composition », bouton « MIDI »)

« Exporter la partition en MusicXML… » écrit un fichier `.musicxml`
(MusicXML 4.0, validé par le schéma officiel) pour reprendre la composition
dans MuseScore, Dorico, Finale ou Sibelius :

- **Parties** : « Mélodie » (clé de sol, si une mélodie est écrite ou
  générée), « Accords » (piano, grand portée : le voicing de chaque accord,
  les notes sous le do central en clé de fa) et « Basse » (clé de fa, si une
  ligne de basse est affichée).
- **Accords** : chaque accord devient un symbole d'accord (`<harmony>`, au
  dessus de la partie du haut : racine, qualité, basse en renversement ; un
  symbole tapé à la main comme `Bb7sus4/Ab` ou `C6/9` est gardé tel quel) ;
  les chiffres romains sont écrits en paroles sous les portées d'accords.
- **Mesures** : armure, chiffrage (3/4, 6/8, 7/8...), tempo (la noire pointée
  en 6/8). Les durées sont coupées aux barres de mesure et liées comme sur la
  portée de l'application ; triolets, liaisons de la mélodie, silences et
  pauses de mesure entière sont écrits.
- **Forme** : un repère (A, B, Pont...) au début de chaque section, une double
  barre avant elle, des barres de reprise quand elle est jouée plusieurs fois
  (si elle commence et finit sur une barre de mesure ; sinon « A (×2) »).
- **Orthographe** : les notes des accords comme dans l'accord (Cb dans Db7),
  les autres par leur degré dans la tonalité, les notes de passage vers la
  note suivante (do# qui monte au ré).
- **Tempéraments** : en 19, 31-TET... chaque note est écrite par la note
  12-TET la plus proche (un quart de ton avec une altération de quart de ton),
  l'écart en cents sous les notes de la mélodie et de la basse (« -21 »), et
  le nom du tempérament au début. MuseScore (3 et 4) ne lit pas les
  altérations décimales du standard : la case « MusicXML : hauteurs exactes »
  les écrit quand même (`<alter>-0.211</alter>`) pour Dorico ou Finale.

Les percussions de l'onglet « Rythmes » ne sont pas exportées (l'export MIDI
les contient). Le format est écrit par `mbox::notation::writeMusicXml` dans
`core/` (testé dans `MusicXmlTests.cpp`).

### Intonation adaptative (onglet « Composition », section « Intonation »)

Pendant la lecture, chaque accord s'ajuste vers des rapports justes, comme le
font un chœur ou un quatuor à cordes, et se compare à l'oreille avec le
tempérament courant.

- **Tempéré / Juste** : change ce qu'on entend tout de suite, même au milieu
  d'un accord ; les notes qui sonnent glissent vers leur nouvelle hauteur
  (0,12 s). Vaut pour « Play », le suivi du DAW, le clic sur un accord de la
  portée et l'export WAV.
- **Comparer** : joue l'accord sélectionné tempéré, puis juste.
- **Justesse** : de 0 à 100 %, pour n'aller qu'une partie du chemin.
- **Accords** : *tierces pures* (5-limite : 5/4, 6/5) ou *septièmes pures
  aussi* (7-limite) : un accord de septième devient 4:5:6:7 et sa septième
  baisse de 31 cents par rapport au 12-TET.
- **Hauteur** : *stable* (les notes de l'accord bougent le moins possible, le
  morceau garde sa hauteur, une note commune à deux accords peut bouger de
  quelques cents) ou *notes communes tenues* (elles ne bougent pas, mais le
  morceau peut dériver : I vi ii V I finit un comma syntonique, 21,5 cents,
  plus bas).
- **L'accord sélectionné** : rapport de chaque note à la fondamentale, écart en
  cents avec le tempérament, et battements par seconde de l'intervalle le plus
  rugueux avant et après.

La mélodie et la basse suivent l'accord sur lequel elles commencent ; une note
étrangère à l'accord prend le rapport le plus simple avec lui. Tout part du
tempérament courant (12, 19, 31-TET, gamme Scala...) tant qu'il se répète à
l'octave. Les réglages sont sauvegardés avec le projet, hors de l'historique
d'annulation. Les fichiers MIDI exportés restent tempérés.

Le calcul est dans `core/` (`mbox::theory::ji::adaptProgression`, testé dans
`AdaptiveIntonationTests.cpp`) ; le glissement des voix est dans
`VoicePool::intonation`.

### Exporter l'audio en WAV (onglet « Composition », bouton « MIDI »)

« Exporter l'audio en WAV… » écrit le morceau entier tel que « Play » le joue :
accords avec leur accompagnement, basse, mélodie, voix de l'onglet « Rythmes »
envoyées à la composition et reprises des sections, au tempo choisi et avec
le son de la boîte « Son » (le piano si elle est sur « muet »).

- **Microtonal** : les notes sont synthétisées à leur fréquence exacte dans le
  tempérament courant (19, 31-TET, gamme Scala...), sans passer par le MIDI.
- **Fichier** : mono, 24 bits, à la fréquence d'échantillonnage de la session ;
  il se termine quand la dernière note s'est éteinte. Si le mixage dépasse
  -1 dBFS, tout le morceau est baissé d'autant (indiqué après l'export).
- Le rendu se fait en tâche de fond, plus vite que le temps réel ; il continue
  si la fenêtre du plugin est fermée, et s'annule depuis le même menu.

Le rendu est dans `core/` (`mbox::sound::renderOffline`, testé dans
`OfflineRenderTests.cpp`) ; la liste des notes vient de `performComposition`
(`plugin/Source/state/CompositionPerformance.h`), que « Play » utilise aussi.

### Tempéraments et intonation juste (onglet « Tempéraments »)

Deux vues, sur la **limite** choisie à côté (3 = pythagoricien, 5 = tierces
justes 5/4, 7 = septième harmonique 7/4, 11 = intervalles neutres 11/9, 13)
(`mbox::theory::ji`, `core/include/mbox/theory/JustIntonation.h`) :

- **Comparer** : un tableau donne l'écart en cents de chaque tempérament
  (le courant, marqué « * », puis 12, 17, 19, 22, 24, 31, 41, 53 et 72-TET)
  sur chaque intervalle juste de la limite, du vert (juste) au rouge (30 c et
  plus). Un clic sur une case fait entendre l'intervalle juste puis tempéré ;
  un clic sur un en-tête détaille le tempérament : pas, écart moyen et
  maximal, meilleur et pire intervalle, **cohérence** (limite impaire jusqu'à
  laquelle les meilleures approximations s'additionnent : 5/4 × 6/5 = 3/2) et
  **commas tempérés**, avec ce qui disparaît (81/80 : quatre quintes font une
  tierce majeure, tempérament mésotonique ; 128/125, 225/224, 243/242...).
  « Utiliser » passe tout l'éditeur dans ce tempérament. En bas, l'écart
  moyen de chaque N-TET de 5 à 72, en % d'un pas : les divisions qui
  ressortent (sous 20 %, quand une division prise au hasard tourne autour de
  25 %) sont en bleu (12, 19, 22, 31, 41, 53, 72...). Clic : ajoute la
  colonne, double-clic : l'utilise.
- **Treillis juste** : le plan des hauteurs justes autour de la tonique
  (quintes vers la droite, tierces majeures en haut, tierces mineures en bas ;
  7, 11 et 13 en pas de côté), chaque nœud nommé à la manière de Ben Johnston
  (mi⁻ = 5/4, un comma syntonique sous le mi pythagoricien ; sib⁷ = 7/4) avec
  son rapport. L'accord analysé (accord sélectionné, notes jouées, gamme de
  la tonalité, ou toute la progression) y est placé dans sa lecture juste la
  plus simple : une forme compacte, ses rapports (do mi sol sib = **4:5:6:7**,
  la mineur = 10:12:15 = 1/6 : 1/5 : 1/4, série sous-harmonique), la
  fondamentale commune et l'écart de chaque note tempérée. Avec
  « Progression », chaque accord garde les notes communes avec le précédent et
  la **dérive** apparaît : I – vi – ii – V – I revient un comma syntonique
  (21,5 c) plus bas. « Écouter juste » joue la progression avec sa dérive,
  « Juste puis tempéré » enchaîne les deux. Un clic sur un nœud ajoute ou
  retire la note (notes jouées).

### Dissonance selon le timbre (onglet « Dissonance »)

Quels intervalles, et donc quelle gamme, conviennent à un son ? L'onglet trace
la **courbe de dissonance** de Sethares : la rugosité entre deux notes, de
l'unisson à un peu plus d'une octave. Elle a un creux partout où des partiels
des deux notes se rejoignent (`mbox::analysis::consonantIntervals`,
`core/include/mbox/analysis/TimbreScale.h`). Avec des sons harmoniques, les
creux sont les rapports justes (3/2, 5/4...) ; avec une cloche ou un gong, ils
tombent ailleurs.

- **Timbres** de la note grave et de la note aiguë : harmonique, piano et
  guitare de Music Box, clarinette (harmoniques impairs), cloche d'église,
  barre métallique, renat thaï et bonang (mesures de Sethares). Les deux notes
  peuvent avoir des timbres différents : une voix et un bonang donnent à peu
  près le slendro (5 notes presque égales). **Étirement** écarte ou resserre
  les partiels ; à 1284 c (2,1 au lieu de 2), l'octave consonante est étirée
  elle aussi ;
- **Mesurer un son** relève les partiels d'une note dans un fichier audio, ou
  de ce qui arrive sur l'entrée sidechain (un synthé de la DAW) ;
- **Courbe** : points verts = intervalles consonants (pleins s'ils sont dans la
  gamme proposée), traits orange = pas du tempérament courant, courbe grise =
  son harmonique. Un clic fait entendre l'intervalle avec ces timbres ;
- **Partiels** des deux notes à l'intervalle pointé : en vert, ceux qui se
  rejoignent. Glisser un partiel de la note grave change sa fréquence et son
  niveau (il s'accroche aux multiples entiers, sauf avec Maj), double-clic en
  ajoute un, clic droit le retire ;
- à droite, les **intervalles consonants** avec le pas le plus proche du
  tempérament courant et son écart ; la **gamme du timbre**, faite des creux
  les plus profonds (3 à 24 notes ; « Utiliser » en fait le tempérament de tout
  l'éditeur, exportable ensuite avec le bouton « Scala ») ; et les **divisions
  égales** qui s'approchent le mieux de ces intervalles (12, 19, 31, 41, 53
  pour un son harmonique ; 13 pas pour 3/1, la gamme de Bohlen-Pierce, pour la
  clarinette).

La gamme se répète à l'octave si le timbre la rend consonante, sinon à son
creux le plus profond (octave étirée, 3/1...). Les réglages et le son mesuré
sont sauvegardés avec le projet.

### Analyse audio (onglet « Analyse audio »)

Charge un enregistrement (bouton « Ouvrir un fichier… » ou glisser-déposer ;
WAV, AIFF, FLAC, OGG, MP3, 30 minutes au plus) et retrouve, en tâche de fond :

- le **tempo** et les **temps** (flux spectral, autocorrélation, suivi des
  temps par programmation dynamique), et le premier temps des mesures (là où
  les accords changent le plus souvent) ;
- le **diapason** de l'enregistrement (A4 = 442 Hz...), compensé ensuite ;
- la **progression d'accords** : à chaque quart de temps, les notes présentes sont
  estimées par moindres carrés non négatifs (chaque note du tempérament est
  modélisée avec ses harmoniques, pour ne pas prendre la quinte et la tierce
  harmoniques d'une fondamentale pour des notes jouées) et, en 12-TET, par
  un petit réseau de neurones de transcription de notes (portage C++ de
  [Basic Pitch](https://github.com/spotify/basic-pitch), Spotify, Apache 2.0,
  voir `THIRD_PARTY_NOTICES.md`), qui démêle bien mieux les mixages denses ;
  elles sont comparées à un
  dictionnaire d'accords (majeur, mineur, dim, aug, sus2, sus4 et, case
  « Septièmes », 7, maj7, m7, m7b5, dim7), avec un bonus quand la basse joue
  la fondamentale et quand l'accord appartient à la tonalité locale (dominantes
  secondaires comprises), la note de mélodie étant en grande partie retirée,
  puis lissées
  (Viterbi) pour que la grille ne scintille pas. Le renversement vient de la
  basse détectée ;
- la **basse** et la **mélodie** : saillance des fondamentales par sommation
  d'harmoniques, suivie dans le temps (Viterbi : les grands sauts coûtent, un
  état « silence »), puis découpée en notes du tempérament (avec l'écart en
  cents) ;
- la **tonalité** (profils de Krumhansl-Kessler).

Le résultat s'affiche sur une frise : mesures, accords avec leur chiffrage
romain, chroma (énergie de chaque note du tempérament à chaque temps), et un
piano roll mélodie (bleu) / basse (orange). Molette = zoom, glisser = défiler,
clic = déplacer la tête de lecture, clic sur un accord = l'entendre.

- **Play** joue l'enregistrement sur la sortie du plugin (il passe aussi dans
  le spectrogramme) ; « Accords », « Mélodie », « Basse » rejouent la
  transcription avec le son piano / guitare, pour comparer à l'oreille.
- **Importer dans la composition** remplace la progression (ou s'y ajoute) :
  chaque accord avec sa durée en temps et un voicing sur la basse détectée,
  enchaîné au plus près du précédent ; la tonalité détectée peut être
  appliquée en même temps (bouton « Tonalité » pour le faire seul).
- **Exporter MIDI** écrit un fichier à 3 pistes (accords, mélodie, basse) calé
  sur les mesures détectées, au tempo détecté, prêt pour le piano roll de FL
  Studio (les notes N-TET sont arrondies en 12-TET).

Tout est calculé dans le tempérament courant : en 19 ou 31-TET les accords et
les notes sont des pas de ce tempérament (changer de tempérament relance
l'analyse). C'est une transcription « au mieux » : un mixage dense, des
guitares saturées ou beaucoup de batterie produiront des erreurs, et la
mélodie est la ligne prédominante (voix ou instrument soliste). L'analyse est
dans `core/` (`mbox::analysis::analyseRecording`) et testée sur des
enregistrements synthétiques (12-TET, 19-TET, diapason décalé).

La reconnaissance d'accords est mesurée sur un jeu de vrais morceaux libres de
droit dont les accords sont connus (mixages multi-instruments AAM, guitare
GuitarSet, voix et piano du Winterreise de Schubert) : voir [`benchmark/README.md`](benchmark/README.md)
pour le télécharger et lancer `mbox_chord_bench`.

### Vidéos dessinées par le son (onglet « Vidéo »)

L'onglet transforme un son en formes animées et les écrit en **MP4** (H.264 et
AAC, avec le son).

- **Le son** : « Choisir un son… » ou un fichier glissé dans l'onglet (WAV, AIFF,
  FLAC, OGG, MP3, 30 minutes au plus), l'enregistrement de l'onglet « Analyse
  audio », ou la composition telle que « Play » la joue (à son tempo, réglable dans l'onglet ;
  après une modification, la choisir à nouveau pour la mettre à jour).
  Sans son choisi, quelques accords montrent ce que font les motifs.
- **La bibliothèque**, en bas : trente motifs animés en miniature, rangés par
  famille. La liste défile.

| Famille | Motif | Ce qu'il montre |
|---|---|---|
| Spectre | Halo | le spectre autour d'un cercle, son passé en ondes |
| Spectre | Spirale des octaves | un tour par octave : une note et ses octaves sur le même rayon |
| Spectre | Relief | les dernières secondes du spectre en montagnes |
| Spectre | Tunnel | le spectre en kaléidoscope, le passé au fond |
| Spectre | Plaque de Chladni | les lignes immobiles d'une plaque qui vibre, un mode par zone du spectre |
| Spectre | Éclosion | une fleur par attaque, aux couleurs des notes |
| Spectre | Égaliseur | une barre par bande de fréquences, avec ses crêtes et son reflet |
| Spectre | Étincelles | une fontaine où chaque fréquence lance les siennes, un feu d'artifice par attaque |
| Spectre | Lave | une goutte par zone du spectre, qui gonfle et se fond dans ses voisines |
| Spectre | Planète 3D | une boule dont chaque région se soulève avec sa fréquence |
| Spectre | Ville 3D | des tours : les graves au centre, les aigus en périphérie |
| Spectre | Nœud 3D | un tube noué qui gonfle là où sa fréquence sonne |
| Particules | Galaxie 3D | des milliers d'étoiles, les graves au cœur, une onde par attaque |
| Particules | Attracteur 3D | des particules emportées par un courant chaotique, écartées par leur fréquence |
| Particules | Tornade 3D | un entonnoir : les graves au sol, les aigus au sommet |
| Particules | Océan 3D | une nappe : le son tombe au centre et s'éloigne en vagues |
| Particules | Hyperespace 3D | des étoiles foncent vers l'écran et s'étirent quand leur fréquence sonne |
| Particules | Métamorphose 3D | un nuage passe de la sphère au tore, au cube et à la double hélice |
| Particules | Supernova 3D | chaque attaque fait exploser une étoile, chaque fréquence y lance ses éclats |
| Accords | Polygones d'accords | chaque accord relie ses notes sur le cercle des quintes, les précédents s'enfoncent derrière |
| Accords | Tonnetz | les triangles des accords s'allument sur le réseau quintes / tierces |
| Accords | Rosace | une roue par note : nette sur une consonance, brouillée sur un accord tendu |
| Accords | Fractale d'accord | l'accord, puis le même transposé sur chacune de ses notes, et ainsi de suite |
| Voix | Lignes des voix | le temps défile, une ligne par voix, d'un accord au suivant ; la suite apparaît en pâle |
| Voix | Glissements | sur le cercle des hauteurs, chaque note glisse vers sa place dans l'accord suivant |
| Voix | Tresse | les voix en fils tendus d'accord en accord, le passé au fond |
| Tempérament | Étoiles d'intervalles | chaque intervalle entendu, répété jusqu'à se refermer : `{12/4}` fait des triangles, `{31/10}` une étoile à 31 branches |
| Tempérament | Mosaïque | une rosace de losanges : une tuile par paire de notes, un anneau par taille d'intervalle |
| Tempérament | Quasi-cristal | une onde par note du tempérament, un ordre qui ne se répète jamais, attiré par les notes jouées |
| Tempérament | Tore | les notes sur un anneau où quintes et tierces sont voisines ; les accords allument leurs triangles |

La famille « Particules » et, dans « Spectre », les motifs de l'égaliseur au nœud ne
suivent que les fréquences : ils ignorent les notes, les accords et le tempérament
(`video/src/SpectrumMotifs.cpp` et `ParticleMotifs.cpp`).

Dans la famille « Voix », les accords sont repérés dans le son, puis chaque note
va à l'accord suivant de façon que le mouvement total soit le plus petit. Quand
deux accords n'ont pas autant de notes, des voix se séparent ou se rejoignent.
L'octave réelle de chaque voix n'est pas connue : c'est le mouvement qui compte.

La famille « Tempérament » et la fractale tirent leur forme du tempérament lui-même : la même musique ne
dessine pas la même chose en 12, 19 ou 31 notes, ni dans une gamme inégale
(les directions suivent les cents réels).

- **Les réglages**, à droite, tiennent en deux pages. En haut de « Motif », ceux qui valent pour tous : couleurs (une par note, ou une palette),
  réaction au son, halo, mouvement. Les notes sont celles du tempérament courant.
  « Polygones d'accords » et « Fractale d'accord » dessinent une figure par
  accord, repéré dans le son, et la gardent jusqu'au suivant ; « Mouvement » règle
  la durée du passage de l'un à l'autre, « Noms des notes » écrit les notes et
  l'accord. En dessous, les trois ou quatre réglages **propres au motif** choisi
  (nombre de particules, hauteur des tours, forme du nuage…). Chaque motif garde
  les siens quand on en choisit un autre.
- **« Effets »** retouche l'image finie, quel que soit le motif, comme des shaders
  de post-production : objectif (kaléidoscope, lentille, ondulation, zoom des
  graves, secousse, glitch, aberration, pixels, rayons, contours), couleur
  (exposition, contraste, saturation, teinte, aplats, négatif, flash) et texture
  (vignette, grain, lignes d'écran). « Ambiance » propose des combinaisons toutes
  prêtes. L'aperçu et la vidéo passent par le même calcul ; les miniatures restent
  sans effet.
- Un double clic sur un curseur le remet à sa valeur de départ. Tous ces réglages
  sont enregistrés avec le projet.
- **« Lancer un rendu… »** ajoute la vidéo à une file : paysage, portrait ou
  carré, jusqu'en 4K, à 30 ou 60 images par seconde. Les rendus passent l'un
  après l'autre en tâche de fond et continuent si la fenêtre est fermée (pas si
  le plugin est retiré du projet). Le fichier n'apparaît qu'une fois complet.

Sous Windows, l'encodage utilise les encodeurs du système (Media Foundation) :
rien à installer, sauf le « Media Feature Pack » sur les éditions N. Sous Linux
et macOS, il faut la commande `ffmpeg`.

Pour ajouter un motif, il suffit d'une fonction de dessin et d'une ligne dans la
liste de `video/src/Motifs.cpp`, avec ses réglages (identifiant, nom, bornes, valeur
de départ) : l'onglet, l'enregistrement et les tests suivent. Un effet s'ajoute de
même dans `video/src/Effects.cpp`, à la fin de sa liste. L'outil `mbox_render_video` permet de l'essayer
sans le plugin :

```
mbox_render_video son.wav video.mp4 --motif spiral --size 1080x1920 --fps 60
mbox_render_video son.wav image.ppm --motif spiral --at 12.5
mbox_render_video son.wav video.mp4 --motif knot --set loops=2 --effect kaleidoscope=8 --effect grain=0.4
```

### Ajouter un widget

1. Créer `plugin/Source/widgets/MonWidget.{h,cpp}` dérivant de `mbox::Widget`
   (qui donne accès à `state`, l'`AppState` partagé, et repeint à chaque
   changement). Les nouveaux `.cpp` sont compilés automatiquement.
2. Ajouter une ligne dans la liste de `WidgetRegistry.cpp`, avec le groupe
   où il apparaît (`compose`, `harmony`, `scales`, `analyse`, `practice`).

`AppState` contient le tempérament courant, la tonalité, la progression
d'accords (avec un accord sélectionné) et les notes actives (MIDI + notes
activées à la main), et prévient ses `Listener` avec un masque de changements.

Toute la logique musicale vit dans `core/` (cible CMake `mbox::theory`) : elle se
teste sans DAW et pourra être réutilisée ailleurs. Le plugin n'est qu'une
enveloppe JUCE (MIDI, état, interface).

## Prérequis (Windows)

- **Visual Studio 2022 ou plus récent** (ou Build Tools) avec la charge de travail
  « Développement Desktop en C++ »
- **CMake ≥ 3.22** (inclus avec Visual Studio, ou https://cmake.org)
- **Git**

JUCE 8 et Catch2 sont téléchargés automatiquement par CMake au premier configure
(FetchContent), rien à installer à la main.

## Compiler

Depuis une invite « Developer PowerShell for VS » à la racine du repo :

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```

CMake choisit automatiquement la version de Visual Studio la plus récente
installée (pour en forcer une : `-G "Visual Studio 17 2022"`). Le premier
configure prend une minute (téléchargement de JUCE). Résultats :

| Cible       | Emplacement                                                         |
|-------------|---------------------------------------------------------------------|
| VST3        | `build\plugin\MusicBox2_artefacts\Release\VST3\Music Box 2.vst3`    |
| Standalone  | `build\plugin\MusicBox2_artefacts\Release\Standalone\Music Box 2.exe` |

Pour recompiler seulement l'application, sans le VST3 ni les tests, ajoutez
`--target MusicBox2_Standalone`.

Pour travailler dans l'IDE, ouvrez la solution `MusicBox2` générée dans `build\`, ou ouvrez directement
le dossier dans Visual Studio / CLion / VS Code (support CMake natif).

### Tests unitaires

```powershell
ctest --test-dir build -C Release --output-on-failure
```

Pour ne compiler que la bibliothèque et ses tests (rapide, sans JUCE) :

```powershell
cmake -S . -B build-core -DMBOX_BUILD_PLUGIN=OFF
cmake --build build-core --config Release
ctest --test-dir build-core -C Release
```

### Options CMake

| Option              | Défaut | Rôle                                                  |
|---------------------|--------|-------------------------------------------------------|
| `MBOX_BUILD_PLUGIN` | `ON`   | Plugin JUCE (VST3 + Standalone)                       |
| `MBOX_BUILD_TESTS`  | `ON`   | Tests unitaires de `core/`                            |
| `MBOX_BUILD_BENCHMARK` | `ON` | Outil `mbox_chord_bench` (mesure des accords, `benchmark/`) |
| `MBOX_LTO`          | `OFF`  | Optimisation à l'édition de liens du plugin en Release (lente ; activée par `tools/release.ps1`) |
| `MBOX_BUILD_CLAP`   | `OFF`  | Version CLAP en plus, via `clap-juce-extensions`      |
| `MBOX_WITH_MTS_ESP` | `ON`   | Maître MTS-ESP (télécharge le SDK MTS-ESP d'ODDSound)  |

Pour utiliser une copie locale de JUCE au lieu du téléchargement :
`-DFETCHCONTENT_SOURCE_DIR_JUCE=C:/chemin/vers/JUCE`.

## Publier une release

Le plus simple : double-cliquer sur `tools\Publier une release.cmd`. La fenêtre
montre la dernière version publiée, propose le numéro suivant (dernier chiffre par
défaut) et signale ce qui empêcherait la release. Trois boutons : tester sans
publier, envoyer un brouillon, ou publier.

La fenêtre (`tools/release-gui.ps1`) lance `tools/release.ps1`, utilisable aussi
dans un terminal. Il compile en Release dans `build-release\`, lance les tests et
crée `build-release\dist\MusicBox2-x.y.z-Windows-x64.zip` (application, VST3,
licences). Rien n'est publié sans `-Publish` :

```powershell
powershell -ExecutionPolicy Bypass -File tools\release.ps1 -Publish
```

Avec `-Draft`, la release est envoyée en brouillon, à relire et publier sur GitHub.

- La première fois, installer GitHub CLI (`winget install --id GitHub.cli`), puis
  se connecter dans un nouveau terminal (`gh auth login`).
- La version augmente toute seule : 0.1.0 devient 0.1.1, ou 0.2.0 avec `-Minor`,
  ou 1.0.0 avec `-Major`. Une fois les tests passés, le script l'écrit dans
  `CMakeLists.txt`, la commite et la pousse sur `main`, puis crée le tag
  `vx.y.z`. Relancer après un échec garde le même numéro.
- Les notes sont en **anglais** : un court texte écrit par le script, puis les titres des
  PR fusionnées depuis la release précédente, listés par GitHub. Un titre de PR s'écrit
  donc en anglais ; il peut encore être corrigé après la fusion, avant la release.
- Les binaires ne sont pas signés : Windows affiche un avertissement au premier
  lancement.

## Utiliser dans FL Studio

1. Copiez `Music Box 2.vst3` dans `C:\Program Files\Common Files\VST3\`
   (ou ajoutez le dossier de build aux chemins de recherche de FL :
   *Options → Manage plugins → Plugin search paths*).
2. Dans *Manage plugins*, cliquez sur **Find installed plugins**.
3. Ajoutez **Music Box 2** comme instrument (*Channel rack → Add*). C'est un
   « instrument » silencieux : il reçoit les notes du piano roll ou du clavier
   MIDI et les affiche.
4. Pour envoyer sa sortie MIDI vers un autre instrument : dans la fenêtre du
   wrapper, onglet *Settings* (icône engrenage), donnez un numéro de **port de
   sortie MIDI**, puis mettez le même numéro comme **port d'entrée MIDI** dans
   les réglages du wrapper de l'instrument cible.
5. En 19 ou 31-TET, choisissez le mode de sortie avec le bouton **MIDI** :
   « Touches mappées » + MTS-ESP est le plus simple avec un synthé compatible
   (Surge XT, Vital...), sinon MPE ou pitch bend multicanal.

### Suivre la lecture du DAW

Le bouton **DAW** (à côté du tempo dans **Composition**, à côté de « Lecture »
dans **Rythmes**) cale le plugin sur le transport de l'hôte :

- Play / Stop du DAW joue la composition (ou les voix du rythme, en boucle), à
  son **tempo** et depuis sa **position** : déplacer le curseur, boucler une
  zone ou automatiser le tempo est suivi à l'échantillon près ;
- la pièce commence à la mesure 1 du DAW. Un **clic droit** sur le bouton la
  fait commencer à la mesure où se trouve le curseur du DAW ;
- **Boucle** répète la composition jusqu'à l'arrêt du DAW ;
- l'accord entendu est sélectionné, comme avec « Play ». Les modifications
  s'entendent sans arrêter la lecture ;
- DAW arrêté, « Play » du plugin sert encore à écouter, au tempo du DAW ;
- un seul onglet suit le DAW à la fois. Pour entendre rythmes et composition
  ensemble, cochez « Jouer avec la composition » dans Rythmes ;
- cela marche fenêtre fermée et à l'export du DAW, et le réglage est sauvegardé
  avec le projet.

Dans FL Studio, utilisez le mode **Song** : en mode *Pattern*, la position
repart de zéro à chaque tour du pattern et seul le début de la pièce est joué.
Le bouton n'existe pas dans la version Standalone, qui n'a pas de DAW à suivre.

Le suivi du transport (`core/include/mbox/sound/TransportFollower.h`) est
testé sans JUCE ; `plugin/Source/sound/HostPlayback` écrit les notes et lit la
position de l'hôte.

Astuce de développement : la version Standalone permet de tester l'interface
avec un clavier MIDI sans lancer FL Studio (*Options → Audio/MIDI settings*).

### Spectre harmonique (spectrogramme)

L'onglet **Spectre harmonique** décompose le son en partiels :

- à gauche, un spectrogramme défilant (fréquence en échelle logarithmique) ;
- à droite, le spectre instantané, avec par-dessus les partiels théoriques des
  notes actives (une couleur par note), les partiels communs à plusieurs notes
  (cercles jaunes) et les pics détectés (points blancs) ;
- sous le spectrogramme, la forme d'onde du signal (case **Onde**), calée sur
  4 périodes de la note la plus grave pour rester immobile ;
- la bande **Interférences** (case du même nom) : en haut, l'amplitude de la
  somme de toutes les ondes de l'accord au fil du temps (avec sa valeur au
  curseur, « A = … », et le maximum possible quand tout est en phase) ; puis, pour chaque paire de
  partiels proches de deux notes différentes, l'amplitude de leur somme au fil
  du temps. Vert quand ils s'additionnent (constructif), rouge quand ils
  s'annulent (destructif) ; la vitesse de l'alternance est le battement
  (|f1 − f2|, affiché en Hz). Ces paires sont aussi reliées en rouge sur le
  spectre. Comparez 12-TET et 31-TET : les battements ralentissent quand les
  intervalles se rapprochent de l'intonation juste ;
- en bas, la fondamentale virtuelle de l'accord, sa rugosité (dissonance
  sensorielle, modèle de Plomp-Levelt / Sethares) et le nombre de partiels
  communs.

Le signal analysé se choisit en haut à gauche :

- **Synthé interne** : un petit synthé additif joue les notes reçues en MIDI et
  les notes activées à la main dans les widgets, dans le tempérament courant.
  Il est muet par défaut ; cochez **Audible** pour l'entendre sur la sortie du
  plugin. Le curseur **Partiels** règle son nombre d'harmoniques.
- **Entrée sidechain** : le plugin a une entrée audio stéréo optionnelle
  (désactivée par défaut). Dans FL Studio, routez la piste de mixage de la
  source vers l'entrée du plugin (*wrapper → Processing → entrées*, ou envoi
  « sidechain » vers la piste du plugin) pour analyser un vrai instrument.

Tout est calculé en Hz à partir du `Tuning` courant : le widget fonctionne tel
quel en 19, 31 ou 53-TET (on voit d'ailleurs les partiels communs augmenter
quand le tempérament se rapproche de l'intonation juste).

## Feuille de route (idées)

- Sélection de gamme / tonalité et quantification des notes entrantes
- Visualisations : polygones d'accords sur le cercle chromatique
- Génération de progressions d'accords (sortie MIDI)
- Paramètres automatisables et sauvegarde d'état

## Site

Le site [musicbox2.com](https://musicbox2.com) est dans `site/` : une page statique, qui
affiche toute seule les releases publiées sur GitHub (voir `site/README.md`).

## Licence

Copyright (C) 2026 Mathias Ducatillon

Music Box 2 est un logiciel libre, distribué selon les termes de la licence
publique générale GNU Affero, version 3 (`AGPL-3.0-only`) : voir
[LICENSE](LICENSE). Il est fourni sans aucune garantie.

Les composants tiers gardent leur propre licence, compatible avec l'AGPLv3 :
voir [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
