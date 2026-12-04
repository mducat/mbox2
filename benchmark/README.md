# Banc d'essai : reconnaissance d'accords sur de vrais morceaux

Objectif : mesurer (et améliorer) la progression d'accords que retrouve
`mbox::analysis::analyseRecording` sur des enregistrements dont on connaît la
grille, plutôt que sur des sons synthétiques seulement.

## Jeu de test

Deux jeux de données publics, **CC BY 4.0** (réutilisation libre, citation
obligatoire). L'audio n'est pas dans le dépôt (taille) : le script le
télécharge dans `benchmark/data/` (ignoré par git).

| Jeu | Contenu | Accords de référence | Par défaut |
|-----|---------|----------------------|------------|
| **AAM** — Artificial Audio Multitracks ([zenodo 5794629](https://zenodo.org/records/5794629)) | morceaux originaux de 2 à 3 min, joués avec des échantillons de vrais instruments (cordes frottées, cuivres, flûtes, guitares, sitar, claviers, saxophones, basse, batterie), mélodie + accords plaqués ou arpégés + basse | grille générée avec le morceau (exacte), triades majeures / mineures, changements de tempo et de tonalité entre sections | pistes 0001 à 0040 |
| **GuitarSet** ([zenodo 3371780](https://zenodo.org/records/3371780)) | vraie guitare acoustique, accompagnement (comping) de 6 guitaristes en 5 styles (bossa, funk, jazz, rock, singer-songwriter) | grille donnée au guitariste (lead sheet) : 7, maj7, m7, hdim7... | 20 pistes `_comp` |

Citations :

- F. Ostermann, I. Vatolkin, M. Ebeling, *AAM: a dataset of Artificial Audio
  Multitracks for diverse music information retrieval tasks*, EURASIP Journal
  on Audio, Speech, and Music Processing, 2023.
- Q. Xi, R. Bittner, J. Pauwels, X. Ye, J. P. Bello, *GuitarSet: A Dataset for
  Guitar Transcription*, ISMIR 2018.

### Télécharger

```powershell
python benchmark/download_dataset.py                 # 40 AAM + 20 GuitarSet (~650 Mo)
python benchmark/download_dataset.py --aam 200 --guitarset 0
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

Gabarits appris : un classifieur linéaire (chroma et basse tournés sur la
fondamentale, régression logistique) entraîné sur la moitié des pistes gagne
environ 3 points sur l'autre moitié d'AAM, avant lissage, mais en perd 4 sur
GuitarSet. Il apprend surtout les habitudes d'AAM (triades seulement, mêmes
instruments). Non retenu : il faudrait un corpus annoté plus varié.

Un bonus de tonalité plus fort (0,1) monte GuitarSet à ~79 % mais fait perdre
AAM, et il pénaliserait la musique chromatique : on reste à 0,06.

Pistes pour la suite : un corpus annoté plus varié (plus de pistes GuitarSet,
d'autres jeux libres) pour entraîner des gabarits sans sur-apprendre ;
septièmes et extensions en jazz (GuitarSet `7ths` à 58 %) ; suivi des temps à
tempo variable.
