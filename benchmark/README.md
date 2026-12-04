# Banc d'essai : reconnaissance d'accords sur de vrais morceaux

Objectif : mesurer (et améliorer) la progression d'accords que retrouve
`mbox::analysis::analyseRecording` sur des enregistrements dont on connaît la
grille, plutôt que sur des sons synthétiques seulement.

## Jeu de test

Trois jeux de données publics (réutilisation libre, citation obligatoire). L'audio n'est pas dans le dépôt (taille) : le script le
télécharge dans `benchmark/data/` (ignoré par git).

| Jeu | Contenu | Accords de référence | Par défaut |
|-----|---------|----------------------|------------|
| **AAM** — Artificial Audio Multitracks ([zenodo 5794629](https://zenodo.org/records/5794629)) | morceaux originaux de 2 à 3 min, joués avec des échantillons de vrais instruments (cordes frottées, cuivres, flûtes, guitares, sitar, claviers, saxophones, basse, batterie), mélodie + accords plaqués ou arpégés + basse | grille générée avec le morceau (exacte), triades majeures / mineures, changements de tempo et de tonalité entre sections | pistes 0001 à 0040 |
| **GuitarSet** ([zenodo 3371780](https://zenodo.org/records/3371780)) | vraie guitare acoustique, accompagnement (comping) de 6 guitaristes en 5 styles (bossa, funk, jazz, rock, singer-songwriter) | grille donnée au guitariste (lead sheet) : maj, min, 7, hdim7 | 20 pistes `_comp` (180 en tout) |
| **Schubert Winterreise** ([zenodo 10839767](https://zenodo.org/records/10839767)) | le cycle de 24 lieder, voix + piano, 2 interprétations : HU33 (domaine public) et SC06 (licence CC BY-NC-ND 3.0 : ne jamais la redistribuer ni la modifier) | analyse harmonique alignée sur l'audio : 7, 7(b9), dim7, hdim7, m7, aug, accords renversés | option `--winterreise` (48 pistes) |

Citations :

- F. Ostermann, I. Vatolkin, M. Ebeling, *AAM: a dataset of Artificial Audio
  Multitracks for diverse music information retrieval tasks*, EURASIP Journal
  on Audio, Speech, and Music Processing, 2023.
- Q. Xi, R. Bittner, J. Pauwels, X. Ye, J. P. Bello, *GuitarSet: A Dataset for
  Guitar Transcription*, ISMIR 2018.
- C. Weiß, F. Zalkow, V. Arifi-Müller, M. Müller, H. V. Koops, A. Volk,
  H. Grohganz, *Schubert Winterreise Dataset: A Multimodal Scenario for Music
  Analysis*, ACM Journal on Computing and Cultural Heritage, 2021.

### Télécharger

```powershell
python benchmark/download_dataset.py                 # 40 AAM + 20 GuitarSet (~650 Mo)
python benchmark/download_dataset.py --aam 200 --guitarset 180   # grand jeu (~3 Go)
python benchmark/download_dataset.py --aam 0 --guitarset 0 --winterreise   # Schubert (~360 Mo)
```

Python 3.8+, bibliothèque standard seulement. Seules les pistes demandées sont
extraites des archives Zenodo (requêtes HTTP partielles dans le zip distant :
l'archive des mixages AAM fait 14,7 Go). Chaque piste donne `X.wav` (ou
`X.flac`) et `X.lab` (format MIREX : `début fin accord`, notation de Harte
`C:maj`, `A:min7`, `N`).

`mbox_chord_bench` lit le WAV seulement : les FLAC d'AAM sont convertis si
`ffmpeg` est dans le PATH, sinon à la main :
`ffmpeg -i aam-0001.flac -ac 1 aam-0001.wav`.

## Mesurer

```powershell
cmake --build build --target mbox_chord_bench --config Release
build/benchmark/Release/mbox_chord_bench benchmark/data            # Windows
build/benchmark/mbox_chord_bench benchmark/data --labs out --csv scores.csv
```

Le score est le WCSR de MIREX (calculé comme `mir_eval`) : la part de la durée
annotée où l'accord estimé est le bon, selon le vocabulaire :

- `root` : même fondamentale ;
- `majmin` : triades majeure / mineure (une septième compte comme sa triade ;
  les références dim, sus... sont écartées). **C'est la mesure principale** ;
- `thirds` : même fondamentale et même tierce ;
- `7ths` : maj, min, 7, maj7, m7 (sur AAM, qui n'a que des triades, une
  septième estimée compte comme une erreur).

`--labs DIR` écrit les accords estimés (`.lab`) pour les comparer à la
référence, `--no-sevenths` et `--stability X` changent les options de
l'analyse.

## Résultats

Analyse en 12-TET, options par défaut, 40 pistes AAM (101 min) + 20 pistes
GuitarSet (12 min).

| WCSR `majmin` | AAM (mixages) | GuitarSet (guitare) | `root` AAM | `7ths` GuitarSet |
|---------------|---------------|---------------------|------------|------------------|
| Départ        | 63,2 %        | 71,7 %              | 65,8 %     | 43,1 %           |
| 1re passe     | 86,4 %        | 74,1 %              | 88,8 %     | 56,8 %           |
| 2e passe      | **86,6 %**    | **75,2 %**          | 89,4 %     | 58,2 %           |

Ce qui a compté, dans l'ordre :

1. **Lissage moins fort** (`chordStability` 0,35 → 0,2 par temps) : l'ancien
   réglage gardait parfois le même accord 40 s.
2. **Chroma de basse** (notes sous 200 Hz) : bonus quand la fondamentale de
   l'accord est la note la plus forte à la basse. Corrige surtout les
   confusions relatif majeur / mineur (do majeur pris pour la mineur).
3. **Grille au quart de temps** : AAM change de tempo entre sections et le
   suivi des temps se trompe parfois d'un rapport 3:2 ; avec des cases d'un
   quart de temps, un changement d'accord n'est plus étalé sur tout un temps.
4. Pénalités plus fortes pour **sus2 / sus4** et pour les **septièmes** (une
   note de passage de la mélodie ne suffit plus à en faire une septième),
   petit bonus pour les **accords de la tonalité**, harmoniques du
   dictionnaire de notes moins fortes (0,6 → 0,5 par rang).

2e passe :

5. **Tonalité locale** (fenêtre de ±20 s, suit les modulations) avec un bonus
   plus fort, et les **dominantes secondaires** (ré7 en do majeur) comptées
   dans la tonalité.
6. **Mélodie retirée** en grande partie du chroma : la note tenue par la
   mélodie est souvent une note de passage pour l'accord.

Essayé sans gain : blanchiment spectral, pénalité des notes hors accord,
ignorer les trames qui chevauchent le temps suivant, durée minimale de deux
temps par accord, préférence de tempo appuyée sur les multiples de la
période (contre les erreurs 3:2), poids différents pour la quinte ou la
septième dans les gabarits.

Un bonus de tonalité plus fort (0,1) monte GuitarSet à ~79 % mais fait perdre
AAM, et il pénaliserait la musique chromatique : on reste à 0,06.

### Grand jeu : 198 AAM + 180 GuitarSet

Les réglages ci-dessus ont été choisis sur 40 + 20 pistes. Sur le grand jeu
(198 pistes AAM, soit 0001 à 0200 sauf 0187 et 0188 dont le FLAC ne se décode
pas, et les 180 pistes `_comp` de GuitarSet), découpé en 3 plis sans fuite
(AAM par numéro, GuitarSet par grille : les 6 guitaristes et les 2 tempos
d'une même grille restent dans le même pli), moyenne des 3 plis :

| WCSR                         | AAM `majmin` | GuitarSet `majmin` | AAM `7ths` | GuitarSet `7ths` |
|------------------------------|--------------|--------------------|------------|------------------|
| Réglages actuels             | 87,0 %       | 72,8 %             | 84,0 %     | 59,1 %           |
| Gabarits appris (validation croisée) | 88,0 % | 74,8 %          | 88,0 %     | 67,2 %           |

- Les réglages faits à la main tiennent sur les pistes jamais vues pour AAM
  (87,0 % contre 86,6 % sur les 40 premières). GuitarSet baisse (72,8 % contre
  75,2 % sur les 20 premières) : ces 20 pistes étaient un peu faciles.
  `chordStability` 0,2 reste le meilleur réglage (0,15 et 0,3 font moins bien
  sur les deux jeux).
- **Gabarits appris** : régression logistique sur le chroma et la basse
  tournés sur la fondamentale, plus une classe « pas d'accord » selon
  l'énergie, entraînée sur deux plis et mesurée sur le troisième, puis
  lissage de Viterbi. Elle gagne 1 point sur AAM et 2 sur GuitarSet.
  **Non retenue** : les deux jeux n'annotent que maj, min, 7 et hdim7, et les
  guitaristes ajoutent des couleurs aux triades de la grille. Le modèle
  apprend donc à répondre « triade » : sur des accords de synthèse propres, il
  prend do7, do maj7 et do m7 pour do majeur, et il ne peut rien apprendre de
  sus, dim, aug ou maj7. Le gain mesuré vient en bonne partie de ce
  vocabulaire réduit, qui ne convient pas à un outil de composition. Même
  mélangé en petite dose aux scores actuels, il fait perdre maj7 et m7.

### Schubert Winterreise : septièmes et accords altérés

Voix + piano, 48 pistes (2 h 15), une harmonie de musique savante bien plus
riche (dominantes avec neuvième mineure, septièmes diminuées, sixtes
augmentées, renversements) : c'est le jeu le plus dur.

| WCSR (moyenne des 3 plis, découpés par lied) | `root` | `majmin` | `thirds` | `7ths` |
|-----------------------------------------------|--------|----------|----------|--------|
| Réglages actuels                              | 67,7 % | 68,8 %   | 63,2 %   | 58,8 % |
| Gabarits appris (AAM + GuitarSet + HU33)      | 72,0 % | 72,5 %   | 66,9 %   | 61,6 % |

Les gabarits appris, entraînés avec les lieder de HU33 en plus (SC06 sert
seulement au test, à cause de sa licence), gagnent sur les trois jeux (AAM
88,2 %, GuitarSet 74,5 % en `majmin`). Mais ils prennent toujours do maj7 et
do m7 pour do majeur sur les accords de synthèse : même avec Schubert, maj7
ne compte que 0,02 % de la durée annotée et m7 0,2 %, contre 50 % pour les
accords majeurs. En relevant les biais de ces accords jusqu'à ce que chaque
accord propre soit reconnu, on perd plus que le gain sur tous les jeux (AAM
84,4 %, GuitarSet 68,4 %, Schubert 62,5 %). Les réglages actuels restent le
meilleur compromis : ils reconnaissent les accords de synthèse, pour 1 à 4 points de
moins sur les enregistrements.

### Modèle de notes neuronal (Basic Pitch) : retenu

Plutôt que d'apprendre les accords, on améliore les notes : [Basic
Pitch](https://github.com/spotify/basic-pitch) (Spotify, ICASSP 2022,
Apache 2.0) est un petit réseau (36 000 poids) qui donne, toutes les 11,6 ms,
la probabilité que chacune des 88 touches du piano sonne, quel que soit
l'instrument. Il a été porté en C++ pur (`core/src/analysis/NoteModel.cpp`,
poids exportés par `tools/export_basic_pitch.py`, résultats identiques au
modèle d'origine à 2·10⁻⁵ près) : pas de dépendance nouvelle. En 12-TET, ses
probabilités (moyennées sur le quart de temps, au cube pour ne garder que les
notes sûres) sont mélangées à 70 % aux notes des moindres carrés ; la suite
(gabarits, basse, tonalité, Viterbi) ne change pas. Le vocabulaire non plus :
les accords de synthèse (7, maj7, m7, sus, dim, aug) sont reconnus comme
avant.

| WCSR, toutes les pistes | AAM `majmin` | GuitarSet `majmin` | Schubert `majmin` | AAM `7ths` | GuitarSet `7ths` | Schubert `7ths` |
|-------------------------|--------------|--------------------|-------------------|------------|------------------|-----------------|
| Sans le modèle de notes | 86,9 %       | 72,8 %             | 68,9 %            | 83,9 %     | 59,1 %           | 58,8 %          |
| **Avec**                | **89,2 %**   | **76,6 %**         | **69,1 %**        | **87,0 %** | **62,7 %**       | 58,5 %          |

Deux réglages seulement (part du mélange 0,3 / 0,5 / 0,7 / 1, puissance 1 à
4), choisis sur l'ensemble des trois jeux. Le modèle seul (sans les moindres
carrés) ou sans la puissance fait moins bien que l'analyse actuelle. Coût :
l'analyse est environ 2,5 fois plus lente sur un cœur (≈ 1 s de calcul pour
13 s d'audio), répartie sur tous les cœurs. `--no-note-model` dans
`mbox_chord_bench` (option `noteModel` de l'analyse) le désactive.

Séparation de sources (Demucs, pour retirer voix et batterie) : pas essayée,
le modèle (≈ 80 Mo, lent sur CPU) est trop lourd pour le plugin.

Pistes pour la suite : un corpus libre où maj7, m7 et sus sont fréquents (jazz,
pop) ; suivi des temps à tempo variable (plusieurs lieder ont un tempo estimé
double, 190 à 210 bpm).
