#include "mbox/theory/PieceLibrary.h"

#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace mbox::theory
{

const char* genreName (PieceGenre genre) noexcept
{
    using i18n::tr;
    switch (genre)
    {
        case PieceGenre::Baroque:     return tr ("Baroque");
        case PieceGenre::Classical:   return tr ("Classique");
        case PieceGenre::Romantic:    return tr ("Romantique et début du XXe siècle");
        case PieceGenre::Ragtime:     return tr ("Ragtime");
        case PieceGenre::Traditional: return tr ("Chants et traditions");
        case PieceGenre::Style:       return tr ("Exemples de style (morceaux originaux)");
    }
    return "";
}

const std::vector<LibraryPiece>& pieceLibrary()
{
    using G = PieceGenre;
    using A = AccompanimentStyle;
    constexpr auto Major = Mode::Major;
    constexpr auto Minor = Mode::Minor;

    // In a piece that starts with an upbeat, the first bar holds the upbeat alone, over the first chord.
    static const std::vector<LibraryPiece> library {

        // ---- Baroque ----------------------------------------------------------

        { "bach-prelude-c", "Prélude en do majeur (Le Clavier bien tempéré, BWV 846)", "Johann Sebastian Bach (1685–1750)",
          G::Baroque, "C", Major, { 4, 4 }, 66, A::block, "",
          "Une harmonie entière dite par un seul arpège : la basse descend par degrés jusqu'à la dominante.",
          "| C | Dm7/C | G7/B | C | Am/C | D7/C | G/B | Cmaj7/B | Am7 | D7 | G |",
          "rs E4 G4 C5 E5 G4 C5 E5 r E4 G4 C5 E5 G4 C5 E5 | r D4 A4 D5 F5 A4 D5 F5 r D4 A4 D5 F5 A4 D5 F5 |"
          "r D4 G4 D5 F5 G4 D5 F5 r D4 G4 D5 F5 G4 D5 F5 | r E4 G4 C5 E5 G4 C5 E5 r E4 G4 C5 E5 G4 C5 E5 |"
          "r E4 A4 E5 A5 A4 E5 A5 r E4 A4 E5 A5 A4 E5 A5 | r D4 F#4 A4 D5 F#4 A4 D5 r D4 F#4 A4 D5 F#4 A4 D5 |"
          "r D4 G4 D5 G5 G4 D5 G5 r D4 G4 D5 G5 G4 D5 G5 | r C4 E4 G4 C5 E4 G4 C5 r C4 E4 G4 C5 E4 G4 C5 |"
          "r C4 E4 G4 C5 E4 G4 C5 r C4 E4 G4 C5 E4 G4 C5 | r A3 D4 F#4 C5 D4 F#4 C5 r A3 D4 F#4 C5 D4 F#4 C5 |"
          "r B3 D4 G4 B4 D4 G4 B4 r B3 D4 G4 B4 D4 G4 B4",
          "C4h C4 | C4 C4 | B3 B3 | C4 C4 | C4 C4 | C4 C4 | B3 B3 | B3 B3 | A3 A3 | D3 D3 | G3 G3" },

        { "petzold-minuet-g", "Menuet en sol majeur (Petit livre d'Anna Magdalena Bach)", "Christian Petzold (1677–1733)",
          G::Baroque, "G", Major, { 3, 4 }, 112, A::block, "",
          "Longtemps attribué à Bach. Deux phrases de huit mesures : la première s'arrête sur la dominante, la seconde conclut.",
          "| G | G/B | C | G/B | Am | G | D7 | D7 | G | G | C | G/B | Am / D7/F# | G | Am/C G/D D7 | G |",
          "D5q G4e A4 B4 C5 | D5q G4 G4 | E5 C5e D5 E5 F#5 | G5q G4 G4 | C5 D5e C5 B4 A4 | B4q C5e B4 A4 G4 | F#4q G4e A4 B4 G4 | A4h. |"
          "D5q G4e A4 B4 C5 | D5q G4 G4 | E5 C5e D5 E5 F#5 | G5q G4 G4 | C5 D5e C5 B4 A4 | B4q C5e B4 A4 G4 | A4q B4e A4 G4 F#4 | G4h.",
          "G3h A3q | B3h. | C4 | B3 | A3 | G3 | D4q B3 G3 | D4 D3e C4 B3 A3 |"
          "B3h A3q | G3 B3 G3 | C4h. | B3q C4e B3 A3 G3 | A3h F#3q | G3h B3q | C4 D4 D3 | G3h G2q" },

        { "pachelbel-canon", "Canon en ré majeur (début)", "Johann Pachelbel (1653–1706)",
          G::Baroque, "D", Major, { 4, 4 }, 56, A::block, "",
          "Huit notes de basse répétées du début à la fin, et une mélodie qui s'anime à chaque tour.",
          "| D A Bm F#m | G D G A | D A Bm F#m | G D G A | D A Bm F#m | G D G A | D A Bm F#m | G D G A |",
          "rw | r | F#5q E5 D5 C#5 | B4 A4 B4 C#5 | D5 C#5 B4 A4 | G4 F#4 G4 E4 |"
          "D4e F#4 A4 G4 F#4 D4 F#4 E4 | D4 B3 D4 A4 G4 B4 A4 G4",
          "D3q A2 B2 F#2 | G2 D2 G2 A2 | D3 A2 B2 F#2 | G2 D2 G2 A2 | D3 A2 B2 F#2 | G2 D2 G2 A2 | D3 A2 B2 F#2 | G2 D2 G2 A2" },

        { "bach-passion-chorale", "Choral « O Haupt voll Blut und Wunden » (Passion selon saint Matthieu)",
          "Hans Leo Hassler (1564–1612), Johann Sebastian Bach (1685–1750)",
          G::Baroque, "D", Minor, { 4, 4 }, 66, A::block, "",
          "Un accord par temps : le choral à quatre voix, école de l'harmonie classique. Il hésite entre ré mineur et fa majeur.",
          "| Dm | Bb F/A Gm F | Gm7/Bb C F A7/C# | Dm Dm/F Dm/A A | Dm | Em7b5/G F/A Bb C7/G | Bb/F F F F7 | Bbmaj7 D7/F# Gm Gm | D |",
          "rh. A4q | D5 C5 Bb4 A4 | G4h A4q E5 | F5 F5 E5e D5 E5q | D5h. F5q | E5e D5 C5q D5 E5 | F5h F5q C5 | D5 C5 Bb4e A4 Bb4q | A4h. rq",
          "rh. D4e C4 | Bb3q A3 G3 F3 | Bb2 C3 F3 C#3 | D3e E3 F3 G3 A3q A2 | D3h. D3q | G3 A3 Bb3e A3 G3q | F3h F3q F3 | Bb3 F#3 G3 G2 | D3h. rq" },

        // ---- Classical --------------------------------------------------------

        { "mozart-k545", "Sonate facile en do majeur, K. 545 (début)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "C", Major, { 4, 4 }, 120, A::block, "",
          "Une mélodie claire sur une basse d'Alberti, puis des gammes qui descendent d'un degré à chaque mesure.",
          "| C | G7/D C | F/C C | G7/B C | F | C/E | Bdim/D | C |",
          "C5h E5q G5 | B4q. C5s D5 C5q r | A5h G5q C6 | G5 F5e E5s F5 E5q r |"
          "A4e B4s C5 D5 E5 F5 G5 A5 G5 F5 E5 D5 C5 B4 A4 | G4e A4s B4 C5 D5 E5 F5 G5 F5 E5 D5 C5 B4 A4 G4 |"
          "F4e G4s A4 B4 C5 D5 E5 F5 E5 D5 C5 B4 A4 G4 F4 | E4e F4s G4 A4 B4 C5 D5 E5 D5 C5 B4 A4 G4 F4 E4",
          "C4e G4 E4 G4 C4 G4 E4 G4 | D4 G4 F4 G4 C4 G4 E4 G4 | C4 A4 F4 A4 C4 G4 E4 G4 | B3 G4 D4 G4 C4 G4 E4 G4 |"
          "F3q rh F3q | E3 rh E3q | D3 rh D3q | C3 rh C3q" },

        { "mozart-k331", "Sonate en la majeur, K. 331 (thème)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "A", Major, { 6, 8 }, 46, A::block, "",
          "Une période parfaite : quatre mesures qui posent la question sur la dominante, quatre qui y répondent sur la tonique.",
          "| A | E/G# | F#m E/G# | A E | A | E/G# | F#m A | E A |",
          "C#5e. D5s C#5e E5q E5e | B4e. C#5s B4e D5q D5e | A4q A4e B4q B4e | C#5q E5s D5 C#5q B4e |"
          "C#5e. D5s C#5e E5q E5e | B4e. C#5s B4e D5q D5e | A4q B4e C#5q D5e | C#5q B4e A4q re",
          "A3e. B3s A3e C#4q C#4e | G#3e. A3s G#3e B3q B3e | F#3q F#3e G#3q G#3e | A3q D3e E3q. |"
          "A3e. B3s A3e C#4q C#4e | G#3e. A3s G#3e B3q B3e | F#3q G#3e A3q D3e | E3q. A2q re" },

        { "haydn-surprise", "Symphonie « La Surprise » (thème de l'andante)", "Joseph Haydn (1732–1809)",
          G::Classical, "C", Major, { 2, 4 }, 76, A::block, "",
          "Un thème presque enfantin fait d'accords arpégés, qui module à la dominante. La basse est simplifiée.",
          "| C | C | G7 | G7 | C | C | Am/C D7 | G |",
          "C5e C5 E5 E5 | G5 G5 E5q | F5e F5 D5 D5 | B4 B4 G4q | C5e C5 E5 E5 | G5 G5 C6q | C6e C6 F#5 F#5 | G5q r",
          "C3q r | C3 r | G2 r | G2 r | C3 r | E3 r | C3 D3 | G2 r" },

        { "beethoven-ode-to-joy", "Hymne à la joie (9e symphonie)", "Ludwig van Beethoven (1770–1827)",
          G::Classical, "D", Major, { 4, 4 }, 120, A::block, "",
          "Une mélodie par degrés conjoints en forme AABA. La basse et les accords suivent une version de choral.",
          "| D | Bm7 / D A | D/F# / A/E D | A | D | Bm7 / D A | D/F# / A/E D | A / D / |"
          "| A | A | A / F#7/A# / | Bm E7 A / | D / D7/C / | Bm7 / D Em/G | G D/F# Em D | A / D / |",
          "F#4q F#4 G4 A4 | A4 G4 F#4 E4 | D4 D4 E4 F#4 | F#4q. E4e E4h | F#4q F#4 G4 A4 | A4 G4 F#4 E4 | D4 D4 E4 F#4 | E4q. D4e D4h |"
          "E4q E4 F#4 D4 | E4 F#4e G4 F#4q D4 | E4 F#4e G4 F#4q E4 | D4 E4 A3h | F#4q F#4 G4 A4 | A4 G4 F#4 E4 | D4 D4 E4 F#4 | E4q. D4e D4h",
          "D3q D3 D3 D3 | B2q. C#3e D3q A2 | F#3 F#3 E3 D3 | A2q. A2e A2h | D3q D3 D3 D3 | B2q. C#3e D3q A2 | F#3 F#3 E3 D3 | A2 A2 D2h |"
          "A2q A2 A2 A2 | A2 A2 A2 A2 | A2 A2 A#2 A#2 | B2 E2 A2h | D3q D3 C3 C3 | B2q. C#3e D3q G2 | G2 F#2 E2 D2 | A2 A2 D2h" },

        { "beethoven-fur-elise", "Lettre à Élise (thème)", "Ludwig van Beethoven (1770–1827)",
          G::Classical, "A", Minor, { 3, 8 }, 132, A::block, "",
          "Le balancement mi – ré dièse retarde la tonique ; ensuite, seulement i et V, en arpèges partagés entre les deux mains.",
          "| E7 | E7 | Am | E7 | Am | E7 | Am | E7 | Am |",
          "rq E5s D#5 | E5 D#5 E5 B4 D5 C5 | A4e rs C4 E4 A4 | B4e rs E4 G#4 B4 | C5e rs E4 E5 D#5 |"
          "E5 D#5 E5 B4 D5 C5 | A4e rs C4 E4 A4 | B4e rs E4 C5 B4 | A4q re",
          "rq. | r | A2s E3 A3 r re | E2s E3 G#3 r re | A2s E3 A3 r re | rq. | A2s E3 A3 r re | E2s E3 G#3 r re | A2s E3 A3 r re" },

        // ---- Romantic, turn of the 20th century --------------------------------

        { "chopin-nocturne-op9-2", "Nocturne en mi bémol majeur, op. 9 no 2 (début)", "Frédéric Chopin (1810–1849)",
          G::Romantic, "Eb", Major, { 12, 8 }, 44, A::repeated, "",
          "Des dominantes secondaires mènent à fa mineur puis à do mineur, sous un chant de bel canto.",
          "| Eb | Eb Bdim7/Eb Eb Eb/D | C7 C7 Edim7/F Fm | Bb7 G7/B Cm Adim7 | Bb7 Bb7 Eb Eb |",
          "rh. rq. rq Bb4e | G5h F5e G5 F5q. Eb5q Bb4e | G5q C5e C6q G5e Bb5q. Ab5q G5e | F5q. G5q D5e Eb5q. C5 |"
          "Bb4e D6 C6 Bb5s Ab5 G5 Ab5 C5 D5 Eb5q. rq Bb4e",
          "rh. r | Eb2q. Eb2 Eb2 D2 | C2 C2 F2 F2 | Bb2 B2 C3 A2 | Bb2 Bb1 Eb2 Eb2" },

        { "chopin-prelude-op28-4", "Prélude en mi mineur, op. 28 no 4 (début)", "Frédéric Chopin (1810–1849)",
          G::Romantic, "E", Minor, { 4, 4 }, 60, A::repeated, "",
          "La mélodie bouge à peine ; tout vient des accords répétés, dont les notes descendent une à une par demi-tons.",
          "| Em | Em/G | B7sus4/F# B7/F# | F7b5 F7b5 Dm/F Fdim7 | E7 E7 Em7 C#dim7/E | Am7/E F#m7b5/E | F#m7b5/E D#dim7 |"
          "D7 | Dm7 G#dim7/D | Am/C | B7sus4 B7 Am/C Am/C | B7 Am/C | B7 | Em/G |",
          "rh. B3e. B4s | B4h. C5q | B4h. C5q | B4h. C5q | B4h. Bb4q | A4h. B4q | A4h. B4q |"
          "A4h. B4e. A4s | A4h. G#4q | -q A4e B4 D5 C5 E4 A4 | F#4h. A4q | F#4h. A4q | G4e F#4 C4 B3 D#4 F#4 D5et C5 B4 | B4w",
          "rw | G3w | F#3 | F3 | E3 | E3 | E3h D#3 |"
          "D3w | D3 | C3 | B2h C3 | B2 C3 | B2q rh. | G3w" },

        { "chopin-prelude-op28-7", "Prélude en la majeur, op. 28 no 7", "Frédéric Chopin (1810–1849)",
          G::Romantic, "A", Major, { 3, 4 }, 76, A::block, "",
          "Le prélude entier, seize mesures : huit fois le même rythme, et un seul accord inattendu, fa dièse 7, au sommet.",
          "| E7 | E7 | E7 | A | A | E9 | E9 | A | A | E7 | E7 | A | F#7 | Bm | E7 | A | A |",
          "rh E4q | C#5e. D5s B4q B4 | B4h F#5q | D#5e. E5s A5q A5 | A5h C#5q | A#4e. B4s D5q D5 | D5h G#4q | G#4e. A4s C#5q C#5 | C#5h E4q |"
          "C#5e. D5s B4q B4 | B4h F#5q | D#5e. E5s C#6q C#6 | C#6h C#5q | C#5e. D5s F#5q F#5 | F#5h G#4q | B4e. A4s A5q A5 | A5h rq",
          "rh. | E2q E3 E3 | E3h rq | A2q A3 A3 | A3h rq | E2q E3 E3 | E3h rq | A1q E3 E3 | E3h rq |"
          "E2q E3 E3 | E3h rq | A2q A3 A3 | F#3h rq | B1q F#3 F#3 | E3h rq | A1q E3 A3 | A3h rq" },

        { "chopin-prelude-op28-20", "Prélude en do mineur, op. 28 no 20", "Frédéric Chopin (1810–1849)",
          G::Romantic, "C", Minor, { 4, 4 }, 42, A::block, "",
          "Un accord par temps, comme un choral : une cadence par mesure, puis une basse qui descend par demi-tons.",
          "| Cm Fm7 G7 Cm | Ab Db Eb7 Ab | G7 C7 Fm Cm | D7 G D7 G |"
          "Cm Ab/C Bdim7 Gm/Bb | Am7 D7b5/Ab G G7/F | Cm/Eb Fm G7/B Cm | Ab Db G7 Cm | Cm |",
          "G4q Ab4 G4e. F4s Eb4q | Eb4q F4 Eb4e. Db4s C4q | D4q E4 G4e. F4s Eb4q | D4q G4 B4e. A4s G4q |"
          "Eb5q Eb5 D5 D5 | C5q D5 B4e. A4s G4q | C5q Ab4 G4e. F4s Eb4q | Eb4q F4 Eb4e. D4s C4q | C5w",
          "C3q F2 G2 C3 | Ab2 Db2 Eb2 Ab2 | G2 C2 F2 C3 | D3 G2 D2 G2 |"
          "C3 C4 B3 Bb3 | A3 Ab3 G3 F3 | Eb3 F3 B2 C3 | Ab2 Db2 G2 C2 | C3w" },

        { "verdi-la-donna-e-mobile", "La donna è mobile (Rigoletto)", "Giuseppe Verdi (1813–1901)",
          G::Romantic, "Bb", Major, { 3, 4 }, 144, A::bassChord, "",
          "Deux accords suffisent : la mélodie avance en répétant le même motif un degré plus bas. Écrit ici en valeurs doublées.",
          "| Bb | F7 | F7 | Bb/F | Bb/F | F7 | F7 | Bb |",
          "D5q D5 D5 | F5e. Eb5s C5h | C5q C5 C5 | Eb5e. D5s Bb4h | D5q C5 Bb4 | Bb4e. A4s A4h | C5q Bb4 G4 | G4e. F4s F4h",
          "Bb2q rh | F2q rh | F2q rh | F2q rh | F2q rh | F2q rh | F2q rh | Bb2q rh" },

        { "brahms-lullaby", "Berceuse, op. 49 no 4", "Johannes Brahms (1833–1897)",
          G::Romantic, "Eb", Major, { 3, 4 }, 76, A::block, "",
          "Une basse qui ne bouge presque pas berce la mélodie ; le refrain passe par la sous-dominante.",
          "| Eb | Eb | Eb | Eb | Eb / Bb7 | Bb7 | Bb7 | Bb7 | Eb / Eb7 | Ab | Eb | Fm / Bb7 | Eb / Eb7 | Ab | Eb | Fm Eb/Bb Bb7 | Eb |",
          "rh G4e G4 | Bb4q. G4e G4q | Bb4h G4e Bb4 | Eb5q D5q. C5e | C5q Bb4 F4e G4 | Ab4q F4 F4e G4 | Ab4h F4e Ab4 | D5 C5 Bb4q D5 | Eb5h Eb4e Eb4 |"
          "Eb5h C5e Ab4 | Bb4h G4e Eb4 | Ab4q Bb4 C5 | G4e Bb4q. Eb4e Eb4 | Eb5h C5e Ab4 | Bb4h G4e Eb4 | Ab4 Bb4s Ab4 G4q F4 | Eb4h rq",
          "rh. | Eb2q Bb2 Bb2 | Eb2 Bb2 Bb2 | Eb2 Bb2 Bb2 | Eb2 Bb2 Bb2 | Bb1 F2 F2 | Bb1 F2 F2 | Bb1 F2 F2 | Eb2 Bb2 Bb2 |"
          "Ab2 Eb3 Eb3 | Eb2 Bb2 Bb2 | F2 C3 Bb2 | Eb2 Bb2 Db3 | Ab2 Eb3 Eb3 | Eb2 Bb2 Bb2 | Ab2 Bb2 Bb1 | Eb2h rq" },

        { "grieg-mountain-king", "Dans l'antre du roi de la montagne (Peer Gynt)", "Edvard Grieg (1843–1907)",
          G::Romantic, "B", Minor, { 4, 4 }, 138, A::block, "",
          "Un motif obstiné sur une quinte de basse qui ne lâche jamais, puis le même transposé sur la dominante.",
          "| Bm | C#/B C/B | Bm | D | Bm | C#/B C/B | Bm | D | F# | D+ F# | F# | D+ F# | F# | D+ F# | F# | D+ F# |",
          "B3e C#4 D4 E4 F#4 D4 F#4q | E#4e C#4 E#4q E4e C4 E4q | B3e C#4 D4 E4 F#4 D4 F#4 B4 | A4 F#4 D4 F#4 A4h |"
          "B3e C#4 D4 E4 F#4 D4 F#4q | E#4e C#4 E#4q E4e C4 E4q | B3e C#4 D4 E4 F#4 D4 F#4 B4 | A4 F#4 D4 F#4 A4h |"
          "F#4e G#4 A#4 B4 C#5 A#4 C#5q | D5e A#4 D5q C#5e A#4 C#5q | F#4e G#4 A#4 B4 C#5 A#4 C#5q | D5e A#4 D5q C#5h |"
          "F#4e G#4 A#4 B4 C#5 A#4 C#5q | D5e A#4 D5q C#5e A#4 C#5q | F#4e G#4 A#4 B4 C#5 A#4 C#5q | D5e A#4 D5q C#5h",
          "B1q F#2 B1 F#2 | B1 F#2 B1 F#2 | B1 F#2 B1 F#2 | D2 A2 D2 A2 | B1 F#2 B1 F#2 | B1 F#2 B1 F#2 | B1 F#2 B1 F#2 | D2 A2 D2 A2 |"
          "F#2 C#3 F#2 C#3 | D2 A#2 F#2 C#3 | F#2 C#3 F#2 C#3 | D2 A#2 F#2 C#3 | F#2 C#3 F#2 C#3 | D2 A#2 F#2 C#3 | F#2 C#3 F#2 C#3 | D2 A#2 F#2 C#3" },

        { "satie-gymnopedie-1", "Gymnopédie no 1 (début)", "Erik Satie (1866–1925)",
          G::Romantic, "D", Major, { 3, 4 }, 72, A::block, "",
          "Deux accords de septième majeure qui alternent sans jamais se résoudre : l'harmonie devient une couleur.",
          "| Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 |",
          "rh. | r | r | r | rq F#5 A5 | G5 F#5 C#5 | B4 C#5 D5 | A4h. | F#4 | - | - | - | rq F#5 A5 | G5 F#5 C#5 | B4 C#5 D5 | A4h.",
          "G2h. | D2 | G2 | D2 | G2 | D2 | G2 | D2 | G2 | D2 | G2 | D2 | G2 | D2 | G2 | D2" },

        { "satie-gnossienne-1", "Gnossienne no 1 (début)", "Erik Satie (1866–1925)",
          G::Romantic, "F", Minor, { 4, 4 }, 70, A::block, "",
          "Presque un seul accord, et une gamme aux couleurs d'Europe de l'Est. Satie n'écrit pas de barres de mesure ; les petites notes sont omises.",
          "| Fm | Fm | Fm | Fm | Fm | Fm | Cm | Fm | Fm |",
          "rq C5e Eb5 D5q C5 | B4h B4 | rq C5e Eb5 D5q C5 | F5h F5 | rq C5e Eb5 D5q C5 | B4h G4 | G4q G4h. | G4q F4h F4q | -q F4h F4q",
          "F2w | F2 | F2 | F2 | F2 | F2 | C3 | F2 | F2" },

        { "debussy-arabesque-1", "Première arabesque (thème)", "Claude Debussy (1862–1918)",
          G::Romantic, "E", Major, { 4, 4 }, 108, A::block, "",
          "Des triolets à la main droite contre des croches à la gauche, trois contre deux, sur la gamme pentatonique. La dernière mesure est ajoutée pour conclure.",
          "| E | C#m/E | E | C#m/E | F#m7 | C#m7/G# | F#m7/A | A#m7b5 F#7/C# | E |",
          "rq E5et F#5 C#5 E5 B4 C#5 G#4 B4 F#4 | G#4et E4 G#4 D#4h C#4q | B3q E5et F#5 C#5 E5 B4 C#5 G#4 B4 F#4 | G#4et E4 G#4 D#4h C#4q |"
          "B3et A3 B3 C#4q. E4e D#4 E4 | C#4q G#4h E4q | D#4et C#4 D#4 E4q. G#4e F#4 G#4 | E4q C#5h A#4et C#5 A#4 | G#4w",
          "E2e B2 E3 G#3 B3 G#3 E3 B2 | E2 C#3 E3 G#3 C#4 G#3 E3 B2 | E2 B2 E3 G#3 B3 G#3 E3 B2 | E2 C#3 E3 G#3 C#4 G#3 E3 B2 |"
          "F#2 C#3 E3 F#3 A3 F#3 E3 C#3 | G#2 C#3 E3 G#3 B3 G#3 E3 C#3 | A2 E3 F#3 A3 C#4 A3 F#3 E3 | A#2 E3 G#3 C#4 C#3 F#3 A#3 E4 | E3w" },

        { "debussy-clair-de-lune", "Clair de lune (Suite bergamasque, début)", "Claude Debussy (1862–1918)",
          G::Romantic, "Db", Major, { 9, 8 }, 46, A::block, "",
          "La mélodie entre après le temps et flotte au-dessus de la mesure. La basse, très haute au début, est écrite ici une octave plus bas.",
          "| Db | Adim7 | Bbm7 | Ab7 | Ebm7 Ebm7 Ab7/C | Ebm7/Bb Ebm7/Bb F7/A | Bbm7/Ab Bbm7/Ab Gb6 | Db6/F Db6/F Ab7/Eb | Db |",
          "rq Ab5h F5q. | -e Eb5e F5 Eb5h. | -e Db5e Eb5 Db5e. F5q. Db5e. | -e C5 Db5 C5h. |"
          "-e Bb4 C5 Bb4 Eb5 Bb4 Ab4 Bb4 Ab4 | -e Gb4 Ab4 Gb4q. F4 | -e F4 Gb4 F4 Bb4 F4 Eb4 F4 Eb4 | -e Db4 Eb4 Db4q. C4 | re Ab3q Ab5h.",
          "re F3h. -q | Gb3h. -q. | F3h. -q. | Eb3h. -q. | Db3h. C3q. | Bb2h. A2q. | Ab2h. Gb2q. | F2h. Eb2e. Ab2 | Db2h. -q." },

        { "ravel-pavane", "Pavane pour une infante défunte (thème)", "Maurice Ravel (1875–1937)",
          G::Romantic, "G", Major, { 4, 4 }, 54, A::block, "",
          "Une mélodie modale, portée par des accords de septième et de neuvième qui coulent les uns dans les autres.",
          "| G Cmaj7 | Bm/D Em | Cmaj7 Am7 | D7 G | Cmaj7 F#m7b5 | Bm Bm F#m7b5 Gmaj7 | Bm/D Bm | Am9 | D9 | Em/G Em/G Em7 D7/F# | Em7 Em7 E9 D7 | Bm |",
          "G4h -e A4 F#4 E4 | D4q E4e F#4 F#4 E4 E4q | B4h -e C5 A4 G4 | F#4q G4e A4 - B4 G4 F#4 | E4q F#4e G4 - A4 F#4 E4 | F#4h re A4 F#4 E4 |"
          "F#4e r B4h B4q | B4h -e A4 D5 B4 | B4q A4 G4 A4 | E4h -e D4 G4 F#4 | E4e r B4q F#4 E4 | F#4h rh",
          "G2q G2 C2 E3 | D2 B2 E2 D3 | C3 G3 A2 G3 | D3 C4 G2 F#3 | C3 B3 F#2 E3 | B2h F#2q G2e A2 |"
          "D3h B1 | A1w | D2 | G3h E2e D2 G2 F#2 | E2h E2q D2 | B1h rh" },

        // ---- Ragtime ----------------------------------------------------------

        { "joplin-maple-leaf-rag", "Maple Leaf Rag (premier thème)", "Scott Joplin (1868–1917)",
          G::Ragtime, "Ab", Major, { 2, 4 }, 84, A::block, "",
          "La main droite, syncopée, joue par groupes de trois doubles croches contre une basse régulière.",
          "| Ab | Eb7/Bb | Ab | Eb7/Bb | Fb Eb | Fb Eb | Abm | Abm | Ddim7 | Ab/Eb | Fb Ab/Eb | Ab/Eb Eb7 Ab / | Ddim7 | Ab/Eb | Fb Ab/Eb | Ab/Eb Eb7 Ab / |",
          "rs Ab4 Eb5 Ab4 C5 Eb5e G4s | Eb5 G4 Bb4 Eb5 Eb5q | rs Ab4 Eb5 Ab4 C5 Eb5e G4s | Eb5 G4 Bb4 Eb5 Eb5e rs Eb5 |"
          "r Ab4 Cb5 Fb5 r Eb5 r Eb5 | r Ab4 Cb5 Fb5 r Eb5 re | rh | rs Ab4 Cb5 Ab5 r Ab5 Cb6 Ab6 |"
          "Ab6e Ab6 Ab6 Ab6s Ab6 | Ab6 Eb6 F6 C6 Eb6 F6e Ab5s | Ab5 Bb5 Cb6 Ab5 Bb5 C6e Ab5s | C6 Ab5 Bb5e Ab5 rs Ab5 |"
          "Ab5e Ab5 Ab5 Ab5s Ab5 | Ab5 Eb5 F5 C5 Eb5 F5e Ab4s | Ab4 Bb4 Cb5 Ab4 Bb4 C5e Ab4s | C5 Ab4 Bb4e Ab4 r",
          "Ab2e rq A2e | Bb2 rq Eb2e | Ab2 rq A2e | Bb2 rq Eb2e | Fb2q Eb2e Eb2 | Fb2q Eb2e r | rs Ab2 Cb3 Ab3 r Ab3 Cb4 Ab4 | Ab3e r Ab4 r |"
          "D4 D4 D4 D4 | Eb4 Eb4 Eb4 Eb4 | Fb4 Fb4 Eb4 Eb4 | Eb4 Eb4 Ab3 r | D3 D3 D3 D3 | Eb3 Eb3 Eb3 Eb3 | Fb3 Fb3 Eb3 Eb3 | Eb3 Eb3 Ab3 Eb2" },

        { "joplin-entertainer", "The Entertainer (premier thème)", "Scott Joplin (1868–1917)",
          G::Ragtime, "C", Major, { 2, 4 }, 72, A::block, "",
          "Questions dans le grave, réponses dans l'aigu ; à la fin, IV puis iv mineur ramènent à la tonique.",
          "| C | C C7 | F C/E | C/G G7 | C | C C7 | F C/E | D7 | G | C C7 | F C/E | C/G G7 | C | C C7/Bb | F/A Fm/Ab | C/G G7 | C |",
          "rq re D4s D#4 | E4 C5e E4s C5e E4s C5 | -q -s C6 D6 D#6 | E6 C6 D6 E6e B5s D6e | C6q -e D4s D#4 |"
          "E4 C5e E4s C5e E4s C5 | -q -e A5s G5 | F#5 A5 C6 E6e D6s C6 A5 | D6q -e D4s D#4 |"
          "E4 C5e E4s C5e E4s C5 | -q -s C6 D6 D#6 | E6 C6 D6 E6e B5s D6e | C6q -e C6s D6 |"
          "E6 C6 D6 E6e C6s D6 C6 | E6 C6 D6 E6e C6s D6 C6 | E6 C6 D6 E6e B5s D6e | C6q. re",
          "rh | C3e r G2 r | F2 r E2 r | G2 r G2 r | C3 r C3 r | C3 r G2 r | F2 r E2 Eb2 | D2 r D2 r | G2 G2 A2 B2 |"
          "C3 r G2 r | F2 r E2 r | G2 r G2 r | C3 r C3 r | C3 r Bb2 r | A2 r Ab2 r | G2 r G2 r | C3 G2 C3 r" },

        // ---- Folk songs, dances and hymns ---------------------------------------

        { "greensleeves", "Greensleeves", "Traditionnel (Angleterre, XVIe siècle)",
          G::Traditional, "A", Minor, { 6, 8 }, 52, A::block, "",
          "Entre mineur et mode dorien, sur les basses du passamezzo antico puis de la romanesca, très en vogue à la Renaissance.",
          "| Am | Am | G | Am | E | Am | G | Am E | Am | C | G | Am | E | C | G | Am E | Am |",
          "rq. rq A4e | C5q D5e E5e. F5s E5e | D5q B4e G4e. A4s B4e | C5q A4e A4e. G#4s A4e | B4q G#4e E4q A4e |"
          "C5q D5e E5e. F5s E5e | D5q B4e G4e. A4s B4e | C5e. B4s A4e G#4e. F#4s G#4e | A4q. - |"
          "G5 G5e. F5s E5e | D5q B4e G4e. A4s B4e | C5q A4e A4e. G#4s A4e | B4q G#4e E4q. |"
          "G5 G5e. F5s E5e | D5q B4e G4e. A4s B4e | C5e. B4s A4e G#4e. F#4s G#4e | A4q. -",
          "rq. r | A2 E3 | G2 D3 | A2 E3 | E2 E3 | A2 E3 | G2 D3 | A2 E2 | A2 A2 | C3 G2 | G2 D3 | A2 E3 | E2 B2 | C3 G2 | G2 D3 | A2 E2 | A2 A2" },

        { "irish-washerwoman", "The Irish Washerwoman (gigue)", "Traditionnel (Irlande, XVIIIe siècle)",
          G::Traditional, "G", Major, { 6, 8 }, 112, A::bassChord, "",
          "Une gigue en croches continues. La seconde partie glisse sur fa majeur : la septième abaissée du mode de sol.",
          "| G | G | Am | Am | G | G | Am D7 | G | G | G | F | F | C G/B | C G/B | Am D7 | G |",
          "B4e G4 G4 D4 G4 G4 | B4 G4 B4 D5 C5 B4 | C5 A4 A4 E4 A4 A4 | C5 A4 C5 E5 D5 C5 | B4 G4 G4 D4 G4 G4 | B4 G4 B4 D5 C5 B4 | C5 B4 C5 A4 D5 C5 | B4 G4 G4 G4q G5e |"
          "G5 D5 G5 G5 D5 G5 | G5 D5 G5 B5 A5 G5 | F5 C5 F5 F5 C5 F5 | F5 C5 F5 A5 G5 F5 | E5 G5 G5 D5 G5 G5 | C5 G5 G5 B4 G5 G5 | C5 B4 C5 A4 D5 C5 | B4 G4 G4 G4q re",
          "G2q. D3 | G2 D3 | A2 E3 | A2 E3 | G2 D3 | G2 D3 | A2 D3 | G2 G2 | G2 D3 | G2 D3 | F2 C3 | F2 C3 | C3 B2 | C3 B2 | A2 D3 | G2 G2" },

        { "auld-lang-syne", "Ce n'est qu'un au revoir (Auld Lang Syne)", "Traditionnel (Écosse, XVIIIe siècle)",
          G::Traditional, "F", Major, { 4, 4 }, 92, A::block, "",
          "Une mélodie sur cinq notes seulement, la gamme pentatonique majeure, portée par trois accords.",
          "| F | F | C7 | F | Bb | F | C7 | Bb C7 | F | F | C7 | F | Bb | F | C7 | Bb C7 | F |",
          "rh. C4q | F4q. F4e F4q A4 | G4q. F4e G4q A4 | F4q. F4e A4q C5 | D5h. D5q | C5q. A4e A4q F4 | G4q. F4e G4q A4 | F4q. D4e D4q C4 | F4h. D5q |"
          "C5q. A4e A4q F4 | G4q. F4e G4q D5 | C5q. A4e A4q C5 | D5h. D5q | C5q. A4e A4q F4 | G4q. F4e G4q A4 | F4q. D4e D4q C4 | F4h. rq",
          "rw | F2h C3 | C3 G2 | F2 A2 | Bb2 F2 | F2 A2 | C3 G2 | Bb2 C3 | F2 C3 | F2 A2 | C3 G2 | F2 A2 | Bb2 F2 | F2 A2 | C3 G2 | Bb2 C3 | F2h. rq" },

        { "silent-night", "Douce nuit", "Franz Xaver Gruber (1787–1863)",
          G::Traditional, "C", Major, { 6, 8 }, 44, A::arpeggioUpDown, "",
          "Trois accords et un rythme de berceuse : tonique, dominante, sous-dominante, chacune bien installée.",
          "| C | C | G7 | C | F | C | F | C | G7 | C | C G7 | C |",
          "G4e. A4s G4e E4q. | G4e. A4s G4e E4q. | D5q D5e B4q. | C5q C5e G4q. | A4q A4e C5e. B4s A4e | G4e. A4s G4e E4q. |"
          "A4q A4e C5e. B4s A4e | G4e. A4s G4e E4q. | D5q D5e F5e. D5s B4e | C5q. E5q re | C5 G4 E4 G4e. F4s D4e | C4q. -",
          "C3q. C3 | C3 C3 | G2 G2 | C3 C3 | F2 F2 | C3 C3 | F2 F2 | C3 C3 | G2 G2 | C3 C3 | G2 G2 | C3 C3" },

        { "korobeiniki", "Korobeïniki", "Traditionnel (Russie, XIXe siècle)",
          G::Traditional, "A", Minor, { 4, 4 }, 144, A::bassChord, "",
          "La chanson des colporteurs, devenue célèbre grâce à un jeu vidéo : i, iv et V7 en mineur harmonique.",
          "| E7 | Am | E7 | Am | Dm | Am | E7 | Am |",
          "E5q B4e C5 D5q C5e B4 | A4q A4e C5 E5q D5e C5 | B4q. C5e D5q E5 | C5 A4 A4h |"
          "D5q. F5e A5q G5e F5 | E5q. C5e E5q D5e C5 | B4q. C5e D5q E5 | C5 A4 A4h",
          "E2q B2 E2 B2 | A2 E3 A2 E3 | E2 B2 E2 G#2 | A2 E3 A2h | D3q A2 D3 A2 | A2 E3 A2 E3 | E2 B2 E2 G#2 | A2 E3 A2h" },

        { "sakura", "Sakura", "Traditionnel (Japon, époque d'Edo)",
          G::Traditional, "A", Minor, { 4, 4 }, 76, A::block, "",
          "La gamme japonaise à cinq notes et deux demi-tons. L'original n'a pas d'accords : ceux-ci sont ajoutés pour l'application.",
          "| Am | Am | Am | Dm | Am | Esus4 | Am | Dm | Am | Esus4 | Am | Am | F | F Am/E |",
          "A4q A4 B4h | A4q A4 B4h | A4q B4 C5 B4 | A4 B4e A4 F4h | E4q C4 E4 F4 | E4 E4e C4 B3h |"
          "A4q B4 C5 B4 | A4 B4e A4 F4h | E4q C4 E4 F4 | E4 E4e C4 B3h | A4q A4 B4h | A4q A4 B4h | rq E4 F4h | B4e A4 F4q E4h",
          "A2w | A2 | A2 | D2 | A2 | E2 | A2 | D2 | A2 | E2 | A2 | A2 | F2 | F2h E2" },

        { "amazing-grace", "Amazing Grace", "Traditionnel (États-Unis, 1829)",
          G::Traditional, "G", Major, { 3, 4 }, 84, A::block, "",
          "Le cantique « New Britain », pentatonique lui aussi : il supporte très bien d'autres accords, à essayer avec « Réharmoniser ».",
          "| G | G | G7 | C | G | G | Em | D | D7 | G | G7 | C | G | G | G / D7 | G | G |",
          "rh D4q | G4h B4e G4 | B4h A4q | G4h E4q | D4h D4q | G4h B4e G4 | B4h A4q | D5h. | -q r B4 |"
          "D5q. B4e D5 B4 | G4h D4q | E4q. G4e G4 E4 | D4h D4q | G4h B4e G4 | B4h A4q | G4h. | -",
          "rh. | G2 | F2 | C3 | G2 | G2 | E2 | D2 | D3 | G2 | F2 | C3 | G2 | G2 | G2h D3q | G2h. | G2" },

        { "aloha-oe", "Aloha ʻOe (couplet)", "Liliʻuokalani, reine d'Hawaï (1838–1917)",
          G::Traditional, "G", Major, { 4, 4 }, 84, A::strumming, "",
          "La sous-dominante posée au milieu de la mesure donne le balancement ; la mélodie s'appuie sur des sensibles chromatiques.",
          "| G | G C | G | D7 | D7 | G C | G | Am/C D7 | G |",
          "rh. D4e G4 | B4q. A4e G4 F#4 G4 E4 | D4h rq B4 | A4q. G#4e A4 A4 C5 B4 | A4h. D4e G4 |"
          "B4q. A4e G4 F#4 G4 E4 | D4h rq D4e D4 | E4q A4e G4 F#4 B4 A4 F#4 | G4h. rq",
          "rw | G2h C3 | G2 G2 | D3 D3 | D3 D2 | G2 C3 | G2 G2 | C3 D3 | G2h. rq" },

        // ---- Original pieces, in a style ----------------------------------------

        { "style-bossa", "Exemple de bossa nova", "Morceau original de Music Box 2",
          G::Style, "C", Major, { 4, 4 }, 126, A::block, "Bossa nova",
          "Accords de neuvième et de treizième enchaînés par quintes, basse fondamentale – quinte, mélodie qui évite les temps forts.",
          "| Cmaj9 | A7b13 | Dm9 | G13 | Em7 | A7b9 | Dm7 G7 | C6/9 |",
          "re E5 D5 B4 -q G4 | re F5 E5 C#5 -h | re E5 D5 A4 -q F4 | re E5 D5 B4 -h |"
          "re D5 B4 G4 -q E4 | re Bb4 A4 G4 -q C#5 | D5q. C5e B4q. A4e | G4q. E4e -h",
          "C3q. G2e G2q. C3e | A2q. E2e E2q. A2e | D3q. A2e A2q. D3e | G2q. D3e D3q. G2e |"
          "E2q. B2e B2q. E2e | A2q. E2e E2q. A2e | D3q. A2e G2q. D3e | C3q. G2e C3h" },

        { "style-funk", "Exemple de funk", "Morceau original de Music Box 2",
          G::Style, "E", Minor, { 4, 4 }, 100, A::block, "Funk",
          "Deux accords suffisent (i7 – IV7, le mode dorien) : tout est dans les doubles croches et les silences.",
          "| Em7 | A7 | Em7 | A7 | Em7 | A7 | Cmaj7 | B7#9 |",
          "E5s r G5 E5 r D5e B4s rq B4s D5 E5e | G5 E5s C#5 -e A4 rh | E5s r G5 E5 r D5e B4s rq B4s D5 E5e | C#5 E5s G5 -e E5 rh |"
          "E5s r G5 E5 r D5e B4s rq B4s D5 E5e | G5 E5s C#5 -e A4 rh | B4e C5s E5 -q G5e E5s D5 -q | D#5s r F#5 D#5 r A4e F#4s B4h",
          "E2e rs E2 re D2s E2 rq G2e A2 | A2 rs A2 re G2s A2 rq C#3e E3 | E2 rs E2 re D2s E2 rq G2e A2 | A2 rs A2 re G2s A2 rq C#3e E3 |"
          "E2 rs E2 re D2s E2 rq G2e A2 | A2 rs A2 re G2s A2 rq C#3e E3 | C3 rs C3 re B2s C3 rq G2e C3 | B2 rs B2 re A2s B2 rq D#3e F#3" },

        { "style-pop", "Exemple de pop", "Morceau original de Music Box 2",
          G::Style, "G", Major, { 4, 4 }, 96, A::block, "Rock",
          "Une basse qui descend par degrés sous la même mélodie, et le IV « add9 » à la place de la dominante.",
          "| G | D/F# | Em7 | Cadd9 | G | D | Cadd9 | G |",
          "B4e B4 A4 G4 - D4 G4q | A4q. F#4e -q D4 | G4e G4 A4 B4 - D5 B4q | D5q. C5e -q G4 |"
          "D5e E5 D5 B4 - A4 B4q | A4q. F#4e -q A4 | G4e E4 G4 C5 - B4 A4q | G4h. rq",
          "G2q. G2e G2q B2 | F#2q. F#2e F#2q D2 | E2q. E2e E2q B2 | C3q. C3e C3q G2 |"
          "G2q. G2e G2q B2 | D3q. D3e D3q A2 | C3q. C3e C3q D3 | G2h. rq" },

        { "style-blues", "Exemple de blues", "Morceau original de Music Box 2",
          G::Style, "A", Major, { 4, 4 }, 108, A::block, "Swing jazz",
          "La grille de douze mesures, tout en septièmes. La mélodie frotte la tierce mineure contre la majeure.",
          "| A7 | D7 | A7 | A7 | D7 | D7 | A7 | A7 | E7 | D7 | A7 | E7 |",
          "C5et C#5 E5 G5q E5qt C5et A4q | C5et D5 F5 A5q F5qt D5et C5q | C5et C#5 E5 G5q E5qt C5et A4q | rq G4qt A4et C#5q A4 |"
          "C5et D5 F5 A5q F5qt D5et C5q | rq C5qt D5et F5q D5 | C5et C#5 E5 G5q E5qt C5et A4q | rq G4qt A4et E4h |"
          "B4et D5 E5 G#5q E5qt D5et B4q | A4et C5 D5 F#5q D5qt C5et A4q | C5et C#5 E5 A5q G5qt E5et C#5q | E5qt D5et B4q G#4 E4",
          "A2q C#3 E3 F#3 | D3 F#3 A3 F#3 | A2 C#3 E3 F#3 | G3 F#3 E3 C#3 | D3 F#3 A3 B3 | C4 B3 A3 F#3 |"
          "A2 C#3 E3 F#3 | G3 F#3 E3 C#3 | E3 G#3 B3 G#3 | D3 F#3 A3 F#3 | A2 C#3 D3 D#3 | E3 B2 G#2 E2" },

        { "style-swing", "Exemple de jazz swing", "Morceau original de Music Box 2",
          G::Style, "F", Major, { 4, 4 }, 140, A::comping, "Swing jazz",
          "Des ii – V – I en croches ternaires sur une walking bass, avec un VI7 qui relance la grille.",
          "| Gm7 | C7 | Fmaj7 | D7b9 | Gm7 | C7 | F6 | F6 |",
          "rq Bb4qt D5et F5qt D5et Bb4q | E5qt D5et C5qt Bb4et G4q r | A4qt C5et E5q C5qt A4et G4q | F#4qt A4et C5q Eb5qt C5et A4q |"
          "Bb4qt A4et Bb4qt D5et F5h | E5qt C5et Bb4qt G4et A4q Bb4 | A4qt C5et D5qt C5et F5q C5 | A4 F4 -h",
          "G2q Bb2 D3 Db3 | C3 E3 G3 E3 | F2 A2 C3 E3 | D3 C3 A2 F#2 | G2 A2 Bb2 B2 | C3 Bb2 G2 E2 | F2 A2 C3 D3 | C3 A2 F2h" },

        { "style-son", "Exemple de son cubain", "Morceau original de Music Box 2",
          G::Style, "A", Minor, { 4, 4 }, 92, A::block, "Son cubain",
          "Un montuno : la même figure syncopée suit i, iv et V7, sur la clave et une basse qui évite le deuxième temps.",
          "| Am | Dm | E7 | Am | Am | Dm | E7 | Am |",
          "A4e C5s E5 -e A5 - E5 C5q | A4e D5s F5 -e A5 - F5 D5q | G#4e B4s D5 -e E5 - D5 B4q | A4e C5s E5 -e C5 -q r |"
          "A4e C5s E5 -e A5 - E5 C5q | A4e D5s F5 -e A5 - F5 D5q | E5e D5s B4 -e G#4 - B4 D5q | C5e A4 -q -h",
          "A2q. E2e -q A2 | D3q. A2e -q D3 | E3q. B2e -q E3 | A2q. E2e -q A2 | A2q. E2e -q A2 | D3q. A2e -q D3 | E3q. B2e -q E3 | A2q. E2e A2h" },

        { "style-house", "Exemple de house", "Morceau original de Music Box 2",
          G::Style, "F", Minor, { 4, 4 }, 124, A::comping, "House (four on the floor)",
          "La grosse caisse marque chaque temps, la basse répond à contretemps, et quatre accords tournent en boucle.",
          "| Fm9 | Dbmaj7 | Abmaj7 | Eb | Fm9 | Dbmaj7 | Abmaj7 | Eb |",
          "re C5 - Ab4 r G4 Ab4q | re C5 - Ab4 r F4 Ab4q | re Eb5 - C5 r Bb4 C5q | re Bb4 - G4 r Eb4 G4q |"
          "re C5 - Ab4 r G4 Ab4q | re C5 - Ab4 r F4 Ab4q | re Eb5 - C5 r G5 Eb5q | Bb4q. G4e -h",
          "re F2 r F2 r F2 r F2 | r Db2 r Db2 r Db2 r Db2 | r Ab2 r Ab2 r Ab2 r Ab2 | r Eb2 r Eb2 r Eb2 r Eb2 |"
          "r F2 r F2 r F2 r F2 | r Db2 r Db2 r Db2 r Db2 | r Ab2 r Ab2 r Ab2 r Ab2 | r Eb2 r Eb2 r Eb2 r Eb2" },
    };
    return library;
}

const LibraryPiece* findLibraryPiece (std::string_view id)
{
    const auto& library = pieceLibrary();
    const auto it = std::find_if (library.begin(), library.end(), [id] (const auto& p) { return p.id == id; });
    return it != library.end() ? &*it : nullptr;
}

namespace
{
    /** Ticks of "q.", "et", "s"...; 0 when it is not a value. */
    int valueTicks (std::string_view value) noexcept
    {
        if (value.empty())
            return 0;
        int ticks = 0;
        switch (value.front())
        {
            case 'w': ticks = 48; break;
            case 'h': ticks = 24; break;
            case 'q': ticks = 12; break;
            case 'e': ticks = 6; break;
            case 's': ticks = 3; break;
            default:  return 0;
        }
        const auto modifier = value.substr (1);
        if (modifier.empty())
            return ticks;
        if (modifier == "." && ticks % 2 == 0)
            return ticks * 3 / 2;
        return modifier == "t" && ticks % 3 == 0 ? ticks * 2 / 3 : 0;
    }

    /** Reads "Bb4" at the start of `token`; returns the number of characters read, 0 if there is no note. */
    std::size_t readNote (std::string_view token, int& note)
    {
        constexpr int naturals[] { 9, 11, 0, 2, 4, 5, 7 }; // A to G
        if (token.empty() || token.front() < 'A' || token.front() > 'G')
            return 0;
        int semitones = naturals[token.front() - 'A'];
        std::size_t i = 1;
        if (i < token.size() && (token[i] == '#' || token[i] == 'b'))
            semitones += token[i++] == '#' ? 1 : -1;
        if (i >= token.size() || std::isdigit (static_cast<unsigned char> (token[i])) == 0)
            return 0;
        note = 12 * (token[i] - '0' + 1) + semitones; // Cb5 is the B under C5
        return i + 1;
    }
} // namespace

LibraryLine parseLibraryLine (std::string_view text, const TimeSignature& meter)
{
    LibraryLine line;
    std::string spaced;
    for (const char c : text)
        if (c == '|')
            spaced += " | ";
        else
            spaced += c;

    std::istringstream tokens (spaced);
    std::string token;
    int ticks = kTicksPerQuarter, bar = 1, barStart = 0;
    bool afterNote = false;

    const auto checkBar = [&]
    {
        if (line.ticks - barStart != meter.barTicks())
            line.errors.push_back ("bar " + std::to_string (bar) + ": " + std::to_string (line.ticks - barStart) + " ticks");
        barStart = line.ticks;
        ++bar;
    };

    while (tokens >> token)
    {
        if (token == "|")
        {
            checkBar();
            continue;
        }

        const bool rest = token.front() == 'r', tie = token.front() == '-';
        int note = 0;
        const std::size_t read = rest || tie ? 1 : readNote (token, note);
        const auto value = std::string_view (token).substr (read);
        const int newTicks = value.empty() ? ticks : valueTicks (value);
        if (read == 0 || newTicks == 0 || (tie && ! afterNote))
        {
            line.errors.push_back ("bar " + std::to_string (bar) + ": " + token);
            continue;
        }

        ticks = newTicks;
        if (tie)
            line.notes.back().length += ticks;
        else if (! rest)
            line.notes.push_back ({ note, line.ticks, ticks });
        afterNote = ! rest;
        line.ticks += ticks;
    }
    if (line.ticks != barStart)
        checkBar();
    return line;
}

ParsedProgression libraryChords (const LibraryPiece& piece)
{
    auto parsed = parseChordProgression (piece.chords, piece.meter, NoteNaming::English);
    for (auto& c : parsed.chords)
    {
        if (c.ticks <= 0)
            c.ticks = piece.meter.barTicks();
        c.symbol.text = convertNoteNames (c.symbol.text, NoteNaming::English, noteNaming());
    }
    return parsed;
}

} // namespace mbox::theory
