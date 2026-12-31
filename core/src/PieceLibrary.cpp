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
          "C4h C4 | C4 C4 | B3 B3 | C4 C4 | C4 C4 | C4 C4 | B3 B3 | B3 B3 | A3 A3 | D3 D3 | G3 G3",
          "-" },

        { "petzold-minuet-g", "Menuet en sol majeur (Petit livre d'Anna Magdalena Bach)", "Christian Petzold (1677–1733)",
          G::Baroque, "G", Major, { 3, 4 }, 112, A::block, "",
          "Longtemps attribué à Bach. Deux phrases de huit mesures : la première s'arrête sur la dominante, la seconde conclut.",
          "| G | G/B | C | G/B | Am | G | D G/B G | D7 | G | G | C | G/B | Am / D7/F# | G | Am/C G/D D7 | G |",
          "D5q G4e A4 B4 C5 | D5q G4 G4 | E5 C5e D5 E5 F#5 | G5q G4 G4 | C5 D5e C5 B4 A4 | B4q C5e B4 A4 G4 | F#4q G4e A4 B4 G4 | A4h. |"
          "D5q G4e A4 B4 C5 | D5q G4 G4 | E5 C5e D5 E5 F#5 | G5q G4 G4 | C5 D5e C5 B4 A4 | B4q C5e B4 A4 G4 | A4q B4e A4 G4 F#4 | G4h.",
          "G3h A3q | B3h. | C4 | B3 | A3 | G3 | D4q B3 G3 | D4 D3e C4 B3 A3 |"
          "B3h A3q | G3 B3 G3 | C4h. | B3q C4e B3 A3 G3 | A3h F#3q | G3h B3q | C4 D4 D3 | G3h G2q",
          "[B3 D4]h rq | rh. | r | r | r | r | r | r | G3h rq | rh. | r | r | r | r | r | r" },

        { "pachelbel-canon", "Canon en ré majeur (début)", "Johann Pachelbel (1653–1706)",
          G::Baroque, "D", Major, { 4, 4 }, 56, A::block, "",
          "Huit notes de basse répétées du début à la fin, et trois violons qui jouent la même mélodie à deux mesures d'écart.",
          "| D A Bm F#m | G D G A | D A Bm F#m | G D G A | D A Bm F#m | G D G A | D A Bm F#m | G D G A |",
          "rw | r | F#5q E5 D5 C#5 | B4 A4 B4 C#5 | D5 C#5 B4 A4 | G4 F#4 G4 E4 |"
          "D4e F#4 A4 G4 F#4 D4 F#4 E4 | D4 B3 D4 A4 G4 B4 A4 G4",
          "D3q A2 B2 F#2 | G2 D2 G2 A2 | D3 A2 B2 F#2 | G2 D2 G2 A2 | D3 A2 B2 F#2 | G2 D2 G2 A2 | D3 A2 B2 F#2 | G2 D2 G2 A2",
          "rw | r | r | r | F#5q E5 D5 C#5 | B4 A4 B4 C#5 | D5 C#5 B4 A4 | G4 F#4 G4 E4 ;"
          "rw | r | r | r | r | r | F#5q E5 D5 C#5 | B4 A4 B4 C#5" },

        { "bach-passion-chorale", "Choral « O Haupt voll Blut und Wunden » (Passion selon saint Matthieu)",
          "Hans Leo Hassler (1564–1612), Johann Sebastian Bach (1685–1750)",
          G::Baroque, "D", Minor, { 4, 4 }, 66, A::block, "",
          "Un accord par temps : le choral à quatre voix, école de l'harmonie classique. Il hésite entre ré mineur et fa majeur.",
          "| Dm | Bb F/A Gm F | Gm7/Bb C F A/C# | Dm Dm/F Dm/A A7 | Dm | Em7b5/G F/A Bb C7/G | Bb/F F F F7 | Bbmaj7 D7/F# Gm Gm | D |",
          "rh. A4q | D5 C5 Bb4 A4 | G4h A4q E5 | F5 F5 E5e D5 E5q | D5h. F5q | E5e D5 C5q D5 E5 | F5h F5q C5 | D5 C5 Bb4e A4 Bb4q | A4h. rq",
          "rh. D4q | Bb3 A3 G3 F3 | Bb2 C3 F3 C#3 | D3e E3 F3 G3 A3q A2 | D3h. D3q | G3 A3 Bb3e A3 G3q | F3 C4e Bb3 F3q F3 | Bb3 F#3 G3 G2 |"
          "D3h. rq",
          "rh. F4q | [D4 F4]e [E4 G4] [F4 A4]q G4 r | rh. [E4 A4]q | [E4 A4] [D4 A4] [D4 A4] A4e G4 | rh. A4q | r G4e F4 [C4 F4]q Bb4 |"
          "[D4 Bb4] A4e G4 [C4 A4]q A4 | A4e G4 [D4 A4]q G4e F#4 [D4 G4]q | [D4 F#4]h. rq ;"
          "rh. re C4 | rh D4e E4 [C4 F4]q | [D4 F4] [C4 E4] [C4 F4] r | rh. C#4q | [A3 F4]h. D4e C4 | [Bb3 G4]q C4 r Bb3e C4 | rh. F4e Eb4 |"
          "D4q r D4 r | rw" },

        // ---- Classical --------------------------------------------------------

        { "mozart-k545", "Sonate facile en do majeur, K. 545 (début)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "C", Major, { 4, 4 }, 120, A::block, "",
          "Une mélodie claire sur une basse d'Alberti, puis des gammes qui descendent d'un degré à chaque mesure.",
          "| C | G7/D C | F/C C | G7/B C | F | C/E | Bdim/D | C |",
          "C5h E5q G5 | B4q. C5s D5 C5q r | A5h G5q C6 | G5 F5e E5s F5 E5q r |"
          "A4e B4s C5 D5 E5 F5 G5 A5 G5 F5 E5 D5 C5 B4 A4 | G4e A4s B4 C5 D5 E5 F5 G5 F5 E5 D5 C5 B4 A4 G4 |"
          "F4e G4s A4 B4 C5 D5 E5 F5 E5 D5 C5 B4 A4 G4 F4 | E4e F4s G4 A4 B4 C5 D5 E5 D5 C5 B4 A4 G4 F4 E4",
          "C4e G4 E4 G4 C4 G4 E4 G4 | D4 G4 F4 G4 C4 G4 E4 G4 | C4 A4 F4 A4 C4 G4 E4 G4 | B3 G4 D4 G4 C4 G4 E4 G4 |"
          "F3q rh F3q | E3 rh E3q | D3 rh D3q | C3 rh C3q",
          "-" },

        { "mozart-k331", "Sonate en la majeur, K. 331 (thème)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "A", Major, { 6, 8 }, 46, A::block, "",
          "Une période parfaite : quatre mesures qui posent la question sur la dominante, quatre qui y répondent sur la tonique.",
          "| A | E/G# | F#m E/G# | A E | A | E/G# | F#m A | E A |",
          "C#5e. D5s C#5e E5q E5e | B4e. C#5s B4e D5q D5e | A4q A4e B4q B4e | C#5q E5s D5 C#5q B4e | C#5e. D5s C#5e E5q E5e |"
          "B4e. C#5s B4e D5q D5e | A4q B4e C#5q D5e | C#5q B4e A4q re",
          "A3e. B3s A3e C#4q C#4e | G#3e. A3s G#3e B3q B3e | F#3q F#3e G#3q G#3e | A3q D3e E3q. | A3e. B3s A3e C#4q C#4e |"
          "G#3e. A3s G#3e B3q B3e | F#3q G#3e A3q D3e | E3q E2e A2q re",
          "E4q E4e E4q E4e | E4q E4e E4q E4e | E4q E4e E4q E4e | E4q B4e A4q G#4e | E4q E4e E4q E4e | E4q E4e E4q E4e | E4q E4e E4q [F#4 B4]e |"
          "[E4 A4]q [D4 E4 G#4]e [C#4 E4]q re" },

        { "mozart-turkish-march", "Marche turque (Sonate K. 331, début)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "A", Minor, { 2, 4 }, 126, A::block, "",
          "Le tour en doubles croches monte de tierce en tierce ; au refrain en la majeur, la basse roulée imite les tambours des janissaires.",
          "| Am | Am | Am | Am | Am | Em | Em | Em B7 | Em | C C/E | G | C C/E | G | Am Am/C | E | Am Am/C |"
          " E | Am | Am | Am | F7 | Am/E Bdim7/D | Am/C Bdim/D | Am/E E | Am | A | A | D D#dim7 | E | A | A | Bm/D E | A |",
          "rq B4s A4 G#4 A4 | C5e r D5s C5 B4 C5 | E5e r F5s E5 D#5 E5 | B5 A5 G#5 A5 B5 A5 G#5 A5 | C6q A5e C6:4 G5:1 A5:1 | B5e A5 G5 A5:4 G5:1 A5:1 |"
          "B5e A5 G5 A5:4 G5:1 A5:1 | B5e A5 G5 F#5 | E5q E5e F5 | G5 G5 A5s G5 F5 E5 | D5q E5e F5 | G5 G5 A5s G5 F5 E5 | D5q C5e D5 |"
          "E5 E5 F5s E5 D5 C5 | B4q C5e D5 | E5 E5 F5s E5 D5 C5 | B4q B4s A4 G#4 A4 | C5e r D5s C5 B4 C5 | E5e r F5s E5 D#5 E5 |"
          "B5 A5 G#5 A5 B5 A5 G#5 A5 | C6e r A5 B5 | C6 B5 A5 G#5 | A5 E5 F5 D5 | C5q B4e. A4:1 B4st | A4q A5e B5 | C#6q A5e B5 | C#6 B5 A5 G#5 |"
          "F#5 G#5 A5 B5 | G#5 E5 A5 B5 | C#6q A5e B5 | C#6 B5 A5 G#5 | F#5 B5 G#5 E5 | A5q r",
          "rh | A3e C4 C4 C4 | A3 C4 C4 C4 | A3 C4 A3 C4 | A3 C4 C4 C4 | E3 B3 B3 B3 | E3 B3 B3 B3 | E3 B3 B2 B3 | E3q r | C3e C4 E3 E4 | G3q r |"
          "C3e C4 E3 E4 | G3q r | A2e A3 C3 C4 | E3q r | A2e A3 C3 C4 | E3q r | A3e C4 C4 C4 | A3 C4 C4 C4 | A3 C4 A3 C4 | F3 A3 A3 A3 |"
          "E3 A3 D3 F3 | C3 E3 D3 F3 | E3 E3 E3 E3 | A2q re. A2:1 C#3 E3 | A3e A3 A3 A3s A2:1 C#3 E3 | A3e A3 A3 A3s D2:1 F#2 A2 |"
          "D3e D3s D#2:1 F#2 A2 D#3e D#3s E2:1 G#2 B2 | E3e E3 E3 E3s A2:1 C#3 E3 | A3e A3 A3 A3s A2:1 C#3 E3 | A3e A3 A3 A3s D2:1 F#2 A2 |"
          "D3e D3s E2:1 G#2 B2 E3e E3 | A2q r",
          "rh | re E4 E4 E4 | r E4 E4 E4 | r E4 r E4 | r E4 E4 E4 | r [E4 F#5] [E4 E5] [E4 F#5] | r [E4 F#5] [E4 E5] [E4 F#5] | r [E4 F#5] rq |"
          "r C5e r | rh | B4e G4 rq | rh | B4q A4e B4 | C5 C5 rq | G#4e E4 A4 B4 | C5 C5 rq | G#4 r | re E4 E4 E4 | r E4 E4 E4 | r E4 r E4 |"
          "r D#4 D#4 D#4 | r E4 r B3 | r A3 r B3 | A3 A3 G#3 G#3 | A3q r | rh | r | r | r | r | r | r | r ;"
          "rh | r | r | r | r | r | r | rq E5e D#5 | rq. D5e | E5 E5 rq | r C5e D5 | E5 E5 rq | rh | r | r | r | r |"
          "r | r | r | r | r | r | r | rq A4e B4 | C#5q A4e B4 | C#5 B4 A4 G#4 | F#4 G#4 A4 B4 | G#4 E4 A4 B4 | C#5q A4e B4 | C#5 B4 A4 G#4 |"
          "F#4 B4 G#4 E4 | A4q r" },

        { "mozart-eine-kleine-nachtmusik", "Une petite musique de nuit, K. 525 (début)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "G", Major, { 4, 4 }, 132, A::block, "",
          "Une fanfare faite des seules notes de l'accord : sol majeur pour la question, ré 7 pour la réponse.",
          "| G | G | D7 | D7 | G | D7/G | G | D7/G | G D7/A G/B D7/F# | G D7/A G/B / |",
          "G5q re D5 G5q re D5 | G5 D5 G5 B5 D6q r | C6 re A5 C6q re A5 | C6 A5 F#5 A5 D5q r | G5e r G5q. B5e A5 G5 |"
          "A5st G5:1 A5 G5st F#5e F#5q. A5e C6 F#5 | A5 G5 G5q. B5e A5 G5 | A5st G5:1 A5 G5st F#5e F#5q. A5e C6 F#5 |"
          "G5 G5e. rs E5 F#5 G5e G5:5 B5:1 A5e G5s A5 | B5e B5:5 D6:1 C6e B5s C6 D6q r",
          "G3q re D3 G3q re D3 | G3 D3 G3 B3 D4q r | C4 re A3 C4q re A3 | C4 A3 F#3 A3 D3q r | G3e G3 G3 G3 G3 G3 G3 G3 |"
          "G3 G3 G3 G3 G3 G3 G3 G3 | G3 G3 G3 G3 G3 G3 G3 G3 | G3 G3 G3 G3 G3 G3 G3 G3 | G3 G3 A3 A3 B3 B3 F#3 F#3 | G3 G3 A3 A3 B3q r",
          "[D4 G4 B4]q re D4 G4q re D4 | G4 D4 G4 B4 D5q r | C5 re A4 C5q re A4 | C5 A4 F#4 A4 D4q r | [D4 G4 B4]e G4 G4 G4 G4 G4 G4 G4 |"
          "A4 A4 A4 A4 A4 C5 [C4 D4]s [C4 D4] [C4 D4] [C4 D4] |"
          "[B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] |"
          "[C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] F#4e A4 |"
          "rs D4 D4 D4 [C5 F#5]e C5 D5 D5 C5 r | D4s D4 D4 D4 D4 D4 D4 D4 rh ;"
          "rw | r | r | r |"
          "B3s [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] [B3 D4] |"
          "[C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] [C4 D4] F#4e A4 | G4 G4 G4 G4 G4 G4 G4 G4 |"
          "A4 A4 A4 A4 A4 C5 [C4 D4]s [C4 D4] [C4 D4] [C4 D4] | [B3 D4]q D4s D4 D4 D4 D4 D4 D4 D4 D4 D4 [D4 B4] [D4 A4] |"
          "G4e G4 F#4 F#4 [D4 G4]q r" },

        { "mozart-fantasia-k397-andante", "Fantaisie en ré mineur, K. 397 (introduction)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "D", Minor, { 4, 4 }, 72, A::block, "",
          "Rien que des arpèges : chaque accord monte du grave et redescend, puis un trait sur la dominante ouvre la porte à l'adagio.",
          "| Dm | Dm | Gm6/D | Gm6/D | D7/C | D7/C | Gm/Bb F/A | Eb/G G#dim7 | A | A | A |",
          "rht F3et A3 D4 A3 F4 D4 A3 F3 | rht F3et A3 D4 A3 F4 D4 A3 F3 | rht G3et Bb3 E4 Bb3 G4 E4 Bb3 G3 | rht G3et Bb3 E4 Bb3 G4 E4 Bb3 G3 |"
          "rht A3et D4 F#4 D4 A4 F#4 D4 A3 | rht A3et D4 F#4 D4 A4 F#4 D4 A3 | rq D4et A4 G4ht C4et G4 F4 | -q Bb3et F4 Eb4ht B3et E4 D4 |"
          "rht C#4et E4 A4 C#5 E5 A5 C#6 E6 | D#6 E6 B#5 C#6 G#5 A5 D#5 E5 B#4 C#5 G#4 A4 | rw",
          "D2w | D2 | D2 | D2 | C2 | C2 | Bb2h A2 | G2 G#2 | A2et r:44 | rw | A1h r",
          "ret F2 A2 D3h. | ret F2 A2 D3h. | ret G2 Bb2 D3h. | ret G2 Bb2 D3h. | ret F#2 A2 C3h. | ret F#2 A2 C3h. | ret D3 G3ht ret C3 F3ht |"
          "ret Bb2 Eb3ht ret B2 F3ht | ret C#3 E3 A3q rh | rw | r" },

        { "mozart-fantasia-k397", "Fantaisie en ré mineur, K. 397 (adagio)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "D", Minor, { 4, 4 }, 50, A::block, "",
          "Un chant d'opéra au piano : les silences comptent autant que les notes, et l'accord diminué prépare la dominante.",
          "| Dm | A7/E | A7/C# | Dm | Dm/F / C#dim7/E / | Dm Bdim/F Gdim7 Dm/F | A/E A7 D G#dim7 | A |",
          "F5q. -s E5:1 F5st G5e F5 E5 D5 | C#5q re. D5s D#5e E5 rq | G5q. -s F#5:1 G5st A5e G5 F5 E5 | D5q re. E5s G5e F5 rq | A5h Bb5e rq. |"
          "A5e. D6s C#6et C6 B5 Bb5q re. A5s | A5e G#5 r G5 r F#5 r F5 | r E5 A5 C#6 E6 rq.",
          "D4e F4 F4 F4 D4 F4 F4 F4 | E4 G4 G4 G4 E4 G4 G4 G4 | C#4 E4 E4 E4 C#4 E4 E4 E4 | D4 F4 F4 F4 D4 F4 F4 F4 | rq F3 E3e rq. |"
          "rq F4 G4 re. F4s | E4e r A4 r D4 r G#4 r | A4q rh.",
          "re A4 A4 A4 r A4 A4 A4 | r A4 A4 A4 r A4 A4 A4 | r A4 A4 A4 r A4 A4 A4 | r A4 A4 A4 r A4 A4 A4 | A4h r | rq D5 C#5 re. D5s |"
          "E5e r C#5 r D5 r B4 D5 | r C#5 E5 A5 C#6 rq. ;"
          "rw | r | r | r | rq [A3 D4] [G3 C#4 Bb4]e rq. | rw | r | r" },

        { "mozart-ave-verum", "Ave verum corpus, K. 618 (début)", "Wolfgang Amadeus Mozart (1756–1791)",
          G::Classical, "D", Major, { 4, 4 }, 60, A::block, "",
          "Un chœur presque immobile : la basse tient le ré pendant que les accords bougent au-dessus, avant la cadence sur la dominante.",
          "| D | E7sus4/D E7/D Em7/D / | A7/C# / F#m/C# A7/C# | A7/D D / / | A | D A7/C# | A7/D D | A |",
          "A4h D5q F#4 | A4 G#4 G4h | G4q B4 A4 G4 | G4 F#4 F#4h | E4h. E4q | F#4 F#4 G4 G4 | G4h F#4q F#4 | E4w",
          "D3h D3 | D3 D3 | C#3 C#3 | D3 D3 | A3h. A3q | D3 D3 C#3 C#3 | D3h. D3q | A3w",
          "[A3 F#4]h F#4q r | [B3 E4]h [B3 E4] | E4q G4 F#4 E4 | E4 D4 [A3 D4]h | C#4h. C#4q | [A3 D4] [A3 D4] [A3 E4] [A3 E4] | E4h D4q [A3 D4] |"
          "C#4w ;"
          "rh A3 | rw | A3h A3 | A3 r | rw | r | A3h. rq | rw" },

        { "haydn-surprise", "Symphonie « La Surprise » (thème de l'andante)", "Joseph Haydn (1732–1809)",
          G::Classical, "C", Major, { 2, 4 }, 76, A::block, "",
          "Un thème presque enfantin, joué deux fois tout bas ; à la dernière mesure, l'orchestre entier frappe l'accord qui réveille la salle.",
          "| C | C | Dm/F | G | C | C | Am D | G | C | C | Dm/F | G | C | C | Am D | G |",
          "C4e C4 E4 E4 | G4 G4 E4q | F4e F4 D4 D4 | B3 B3 G3q | C4e C4 E4 E4 | G4 G4 E4q | C5e C5 F#4 F#4 | G4q G3e r | C4 C4 E4 E4 | G4 G4 E4q |"
          "F4e F4 D4 D4 | B3 B3 G3q | C4e C4 E4 E4 | G4 G4 E4q | C5e C5 F#4 F#4 | G4 r G5q",
          "C3q r | C3 r | F2 r | G2 r | C2 r | C3 r | A2 D3e r | G2q r | C3 r | C3 r | F2 r | G2 r | C2 r | C3 r | A2 D3e r | G2 r G2q",
          "rh | C4q r | F3 r | G3 r | C3 r | C4 r | A3 D4e r | G3q r | [G3 E4] r | [G3 C4 E4] r | [F3 A3] r | [G3 D4] r | [C3 G3 E4] r |"
          "[G3 C4 E4] r | [A3 E4] D4e r | rh ;"
          "rh | r | r | r | r | r | r | r | r | r | r | r | r | r | rq A3 | G3e r [G1 G3 D4 G4 B4]q" },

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
          "rq. | r | A2s E3 A3 r re | E2s E3 G#3 r re | A2s E3 A3 r re | rq. | A2s E3 A3 r re | E2s E3 G#3 r re | A2s E3 A3 r re",
          "-" },

        // ---- Romantic, turn of the 20th century --------------------------------

        { "chopin-nocturne-op9-2", "Nocturne en mi bémol majeur, op. 9 no 2 (début)", "Frédéric Chopin (1810–1849)",
          G::Romantic, "Eb", Major, { 12, 8 }, 44, A::repeated, "",
          "Des dominantes secondaires mènent à fa mineur puis à do mineur. À la reprise, le chant se couvre d'ornements et d'un trille.",
          "| Eb | Eb Bdim7/Eb Eb Eb/D | C7 C7 Edim7/F Fm | Bb7 G7/B Cm Adim7 |"
          " Bb7sus4 Bb7 Eb Eb | Eb Bdim7/Eb Eb Eb/D | C7 C7 Edim7/F Fm | Bb7 G7/B Cm Adim7 | Bb7sus4 Bb7 Eb Eb |",
          "rw rq. Bb4e | G5h F5e G5 F5q. Eb5q Bb4e | G5q C5e C6q G5e Bb5q. Ab5q G5e | F5q. G5q D5e Eb5q. C5 |"
          "Bb4e D6 C6 Bb5s Ab5 G5 Ab5 C5 D5 Eb5q. rq Bb4e | G5q. F5s G5 F5:1 G5:1 F5:1 E5s F5 G5 F5e Eb5q -s F5 Eb5:1 F5:1 Eb5:1 D5s Eb5 F5 |"
          "G5 B4 C5 Db5 C5 F5 E5 Ab5 G5 Db6 C6 G5 Bb5q. Ab5q G5e | F5st G5 F5 G5 F5 G5 F5 E5 F5 G5e G5 D5 Eb5q. C5 |"
          "Bb4e D6 C6 Bb5s Ab5 G5 Ab5st Ab5:1 C5s D5 Eb5h D5e Eb5",
          "rw. | Eb2e rq Eb3e rq Eb2e rq D2e rq | C2e rq C3e rq F2e rq F2e rq | Bb2e rq B2e rq C3e rq A2e rq | Bb2e rq Bb1e rq Eb2e rq Eb3e rq |"
          "Eb3e rq Eb3e rq Eb3e rq D3e rq | C3e rq C3e rq F2e rq F2e rq | Bb2e rq B2e rq C3e rq A2e rq | Bb2e rq Bb1e rq Eb2e rq Eb3e rq",
          "rw. | re [G3 Eb4] [Bb3 Eb4 G4] r [Ab3 D4] [B3 D4 Ab4] r [G3 Eb4] [Bb3 Eb4 G4] r [G3 Eb4] [Bb3 Eb4 G4] |"
          "r [G3 E4] [Bb3 E4 G4] r [G3 E4] [C4 E4 Bb4] r [F3 Db4] [Bb3 Db4 E4] r [F3 C4] [Ab3 C4 F4] |"
          "r [F3 D4] [Bb3 D4 Ab4] r [G3 F4] [D4 F4 G4] r [G3 Eb4] [C4 Eb4 G4] r [Gb3 Eb4] [C4 Eb4 Gb4] |"
          "r [F3 Eb4] [Bb3 Eb4 Ab4] r [F3 D4] [Bb3 Ab4] r [G3 Eb4] [Bb3 Eb4 G4] r [G3 Eb4] [Bb3 Eb4 G4] |"
          "r [G3 Eb4] [Bb3 Eb4 G4] r [Ab3 D4] [B3 D4 Ab4] r [G3 Eb4] [Bb3 Eb4 G4] r [G3 Eb4] [Bb3 Eb4 G4] |"
          "r [G3 E4] [Bb3 E4 G4] r [G3 E4] [C4 E4 Bb4] r [F3 Db4] [Bb3 Db4 E4] r [F3 C4] [Ab3 C4 F4] |"
          "r [F3 D4] [Bb3 D4 Ab4] r [G3 F4] [D4 F4 G4] r [G3 Eb4] [C4 Eb4 G4] r [Gb3 Eb4] [C4 Eb4 Gb4] |"
          "r [F3 Eb4] [Bb3 Eb4 Ab4] r [F3 D4] [Bb3 Ab4] r [G3 Eb4] [Bb3 Eb4 G4] r [G3 Eb4] [Bb3 Eb4 G4]" },

        { "chopin-prelude-op28-4", "Prélude en mi mineur, op. 28 no 4 (début)", "Frédéric Chopin (1810–1849)",
          G::Romantic, "E", Minor, { 4, 4 }, 60, A::repeated, "",
          "La mélodie bouge à peine ; tout vient des accords répétés, dont les notes descendent une à une par demi-tons.",
          "| Em | Em/G | B7sus4/F# B7/F# | F7b5 F7b5 Dm/F Fdim7 | E7 E7 Em7 C#dim7/E | Am7/E F#m7b5/E | F#m7b5/E D#dim7 |"
          "D7 | Dm7 G#dim7/D | Am/C | B7sus4 B7 Am/C Am/C | B7 Am/C | B7 | Em/G |",
          "rh. B3e. B4s | B4h. C5q | B4h. C5q | B4h. C5q | B4h. A#4q | A4h. B4q | A4h. B4q | A4h. B4e. A4s | A4h. G#4q | - A4e B4 D5 C5 E4 A4 |"
          "F#4h. A4q | F#4:35 B4:1 A4q | G4e F#4 C4 B3 D#4 F#4 D5et C5 B4 | B4h. C5q",
          "rw | G3e G3 G3 G3 G3 G3 G3 G3 | F#3 F#3 F#3 F#3 F#3 F#3 F#3 F#3 | F3 F3 F3 F3 F3 F3 F3 F3 | E3 E3 E3 E3 E3 E3 E3 E3 |"
          "E3 E3 E3 E3 E3 E3 E3 E3 | E3 E3 E3 E3 D#3 D#3 D#3 D#3 | D3 D3 D3 D3 D3 D3 D3 D3 | D3 D3 D3 D3 D3 D3 D3 D3 | C3 C3 C3 C3 C3 C3 C3 C3 |"
          "B2 B2 B2 B2 C3 C3 C3 C3 | B2 B2 B2 B2 C3 C3 C3 C3 | B2q rh. | G3e G3 G3 G3 G3 G3 G3 G3",
          "rw | [B3 E4]e [B3 E4] [B3 E4] [B3 E4] [B3 E4] [B3 E4] [B3 E4] [B3 E4] |"
          "[A3 E4] [A3 E4] [A3 E4] [A3 E4] [A3 D#4] [A3 D#4] [A3 D#4] [A3 D#4] |"
          "[A3 D#4] [A3 D#4] [A3 D#4] [A3 D#4] [A3 D4] [A3 D4] [G#3 D4] [G#3 D4] |"
          "[G#3 D4] [G#3 D4] [G#3 D4] [G#3 D4] [G3 D4] [G3 D4] [G3 C#4] [G3 C#4] |"
          "[G3 C4] [G3 C4] [G3 C4] [G3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] |"
          "[F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] |"
          "[F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] [F#3 C4] |"
          "[F3 C4] [F3 C4] [F3 C4] [F3 C4] [F3 B3] [F3 B3] [F3 B3] [F3 B3] | [E3 B3] [E3 B3] [E3 A3] [E3 A3] [E3 A3] [E3 A3] [E3 A3] [E3 A3] |"
          "[E3 A3] [E3 A3] [D#3 A3] [D#3 A3] [E3 A3] [E3 A3] [E3 A3] [E3 A3] |"
          "[D#3 A3] [D#3 A3] [D#3 A3] [D#3 A3] [E3 A3] [E3 A3] [E3 A3] [E3 A3] | [D#3 A3]q rh. |"
          "[B3 E4]e [B3 E4] [B3 E4] [B3 E4] [B3 E4] [B3 E4] [B3 E4] [B3 E4]" },

        { "chopin-prelude-op28-7", "Prélude en la majeur, op. 28 no 7", "Frédéric Chopin (1810–1849)",
          G::Romantic, "A", Major, { 3, 4 }, 76, A::block, "",
          "Le prélude entier, seize mesures : huit fois le même rythme, et un seul accord inattendu, fa dièse 7, au sommet.",
          "| E7 | E7 | E7 | A | A | E9 | E9 | A | A | E7 | E7 | A | F#7 | Bm | E7 | A | A |",
          "rh E4q | C#5e. D5s B4q B4 | B4h F#5q | D#5e. E5s A5q A5 | A5h C#5q | A#4e. B4s D5q D5 | D5h G#4q | G#4e. A4s C#5q C#5 | C#5h E4q |"
          "C#5e. D5s B4q B4 | B4h F#5q | D#5e. E5s C#6q C#6 | C#6h C#5q | C#5e. D5s F#5q F#5 | F#5h G#4q | B4e. A4st A4:1 A5q A5 | A5h rq",
          "rh. | E2q rh | E3 rq | A2 rh | rh. | E2q rh | E3 rq | A1 rh | E3 rq | E2 rh | E3 rq | A2 rh | F#3 rq | B1 rh | E3 rq | A1 rh | rh.",
          "rh. | rq [E3 D4 E4 G#4] [E3 D4 E4 G#4] | [D4 E4 G#4]h D5q | B#4e. C#5s [A3 E4 C#5]q [A3 E4 C#5] | [A3 E4 C#5]h E4q | C#4e. D4h -s |"
          "-h D4q | D4e. C#4s [E3 A3 C#4 E4]q [E3 A3 C#4 E4] | rh. | rq [E3 D4 E4 G#4] [E3 D4 E4 G#4] | [D4 E4 G#4]h rq |"
          "r [A3 E4 A4 A5] [A3 E4 A4 A5] | [C#4 E4 F#4 A#4 C#5 E5 A#5]h A#4q | A#4e. B4s [F#3 D4 B4]q [F#3 B3 D4 A4] | [B3 D4 G#4]h D4q |"
          "D4e. C#4s [E3 A3 E4 C#5]q [A3 E4 C#5] | [A3 E4 C#5]h rq ;"
          "rh. | r | r | r | r | rq [E3 B3 F#4] [E3 B3 F#4] | [B3 F#4]h rq | rh. | [A3 C#4 E4]h rq | G#4 rh | r D5q | B#4e. C#5h -s | rh. | r | r |"
          "rq A4h | - rq" },

        { "chopin-prelude-op28-20", "Prélude en do mineur, op. 28 no 20", "Frédéric Chopin (1810–1849)",
          G::Romantic, "C", Minor, { 4, 4 }, 42, A::block, "",
          "Un accord par temps, comme un choral : une cadence par mesure, puis une basse qui descend par demi-tons.",
          "| Cm Fm7 G7 Cm | Ab Db Eb7 Ab | G7 C7 Fm Cm | D7 G D7 G | Cm Ab/C Bdim7 Gm/Bb | Am7 D7b5/Ab G G7/F |"
          " Cm/Eb Fm G7/B Cm | Ab Db G7 Cm | Cm Ab/C Bdim7 Gm/Bb | Am7 D7b5/Ab G G7/F | Cm/Eb Fm G7/B Cm | Ab Db G7 Cm | Cm |",
          "G4q Ab4 G4e. F4s Eb4q | Eb4 F4 Eb4e. Db4s C4q | D4 E4 G4e. F4s Eb4q | D4 G4 B4e. A4s G4q | Eb5 Eb5 D5 D5 | C5 D5 B4e. A4s G4q |"
          "C5 Ab4 G4e. F4s Eb4q | Eb4 F4 Eb4e. D4s C4q | Eb5 Eb5 D5 D5 | C5 D5 B4e. A4s G4q | C5 Ab4 G4e. F4s Eb4q | Eb4 F4 Eb4e. D4s C4q | C5w",
          "C3q F2 G2 C3 | Ab2 Db2 Eb2 Ab2 | G2 C2 F2 C3 | D3 G2 D2 G2 | C3 C4 B3 Bb3 | A3 Ab3 G3 F3 | Eb3 F3 B2 C3 | Ab2 Db2 G2 C2 |"
          "C3 C4 B3 Bb3 | A3 Ab3 G3 F3 | Eb3 F3 B2 C3 | Ab2 Db2 G2 C2 | G3w",
          "[C2 G3 C4 Eb4]q [F1 Ab3 C4 Eb4] Eb4e. D4s rq | rh C4e. Bb3s rq | rw | r | [C2 Eb4 G4]q [C3 Eb4 Ab4] Ab4e. F#4s rq |"
          "rh [D4 G4]e. C4s [F2 B3 D4]q | [Eb2 C4 G4] [F2 Ab3 C4] [B1 G3 D4] [C2 G3 C4] | [Ab1 Eb3 Ab3 C4] [Db1 F3 Ab3 Db4] [G1 F3 G3 B3] r |"
          "[C2 Eb4 G4] [C3 Eb4 Ab4] Ab4e. F#4s rq | rh [D4 G4]e. C4s [F2 B3 D4]q | [Eb2 C4 G4] [F2 Ab3 C4] [B1 G3 D4] [C2 G3 C4] |"
          "[Ab1 Eb3 Ab3 C4] [Db1 F3 Ab3 Db4] [G1 F3 G3 B3] r | [C3 C4 Eb4 G4]w ;"
          "rh [G1 G3 B3]q [C2 G2 Eb3 G3 C4] | [Ab1 Eb3 Ab3 C4] [Db1 F3 Ab3 Db4] [Eb1 Db3 Eb3 G3] [Ab1 C3 Eb3 Ab3] |"
          "[G1 D3 F3 B3] [C1 E3 G3 Bb3 C4] [F1 Ab3 C4] [C2 G3 C4] | [D2 A2 F#3 C4] [G1 G3 B3 D4] [D1 C4 D4 F#4] [G1 B3 D4] |"
          "rh [B2 D4]q [Bb2 D4 G4] | [A2 C4 G4] [Ab2 C4 D4 F#4] G2 r | rw | rh. [C1 Eb3 G3]q | rh [B2 D4]q [Bb2 D4 G4] |"
          "[A2 C4 G4] [Ab2 C4 D4 F#4] G2 r | rw | rh. [C1 Eb3 G3]q | rw" },

        { "liszt-consolation-1", "Consolation no 1", "Franz Liszt (1811–1886)",
          G::Romantic, "E", Major, { 4, 4 }, 66, A::block, "",
          "Un choral de quelques mesures ; la fin glisse vers sol dièse mineur au lieu de conclure.",
          "| E / / E/G# | E/G# B7sus4/F# / B9/A | B9/A / E/G# C#m7/E | F#9sus4 F#9 B7 / |"
          " E / / E/G# | E/G# B7sus4/F# / B9/A | B9/A / E/G# A#m7b5/E | A#m7b5/D# / D#7 / | G#m/D# / / G#m/B |",
          "rq G#4h B4q | - A4h F#4q | - C#4 E4 G#4 | G#4h -e F#4 A4 A#4 | B4h B4 | B4 B4 | -q C#4 E4 G#4 | G#4h -e F##4 A#4 C#5 | E5h D#5q r",
          "rq E2h G#2q | - F#2h A2q | - A2 G#2 E2 | F#2h B2q r | r E2 r G#2 | r F#2 r A2 | r A2 G#2 E2 | D#2h D#3q r | r D#4h B3q",
          "rq [B2 B3 E4]h [B2 B3 E4]q | - [B2 B3 E4]h [B2 B3 C#4]q | - [B2 B3] [B2 B3] [C#3 B3] | [C#3 E4]h A3q r |"
          "r [B2 B3 E4 G#4] r [B2 B3 E4] | r [B2 B3 E4 A4] r [B2 B3 C#4 F#4] | r [B2 B3] [B2 B3] [C#3 A#3] | [E3 A#3 C#4]h r | rw ;"
          "rw | r | r | B3q A#3 D#4e rq. | rw | r | r | r | rq [G#4 B4]h G#4q" },

        { "liszt-consolation-3", "Consolation no 3 (début)", "Franz Liszt (1811–1886)",
          G::Romantic, "Db", Major, { 4, 4 }, 63, A::block, "",
          "Hommage à Chopin : un ré bémol tenu très grave, des arpèges de triolets, et un chant qui semble flotter au-dessus.",
          "| Db | Db | Db | Gm7b5/Db | Ab7/Db | Db | Db | Gm7b5/Db | Gm7b5/Db C7b9 | Fm | Fm |",
          "rw | r | rh. F5q | F5h Bb4e C5 Db5 F5 | F5h -e Eb5 F5 Eb5 | Db5h. -s F5 Db5 Bb5 | Ab5q rh F5q | F5h Bb4e C5 Db5 F5 | F5h -e E5 Ab5 G5 |"
          "F5h. -s Ab5 F5 Db6 | C6q rh.",
          "Db2w | Db2 | Db2 | - | - | - | - | Db2 | -h C2 | F2w | -",
          "ret F3 Db4 Ab3 F4 Db4 Ab3 F3 Db4 Ab3 F4 Db4 | r F3 Db4 Ab3 F4 Db4 Ab3 F3 Db4 Ab3 F4 Db4 | r F3 Db4 Ab3 F4 Db4 Ab3 F3 Db4 Ab3 F4 Db4 |"
          "r G3 Db4 Bb3 F4 Db4 Bb3 G3 Db4 Bb3 F4 Db4 | r Gb3 C4 Ab3 F4 C4 Ab3 Gb3 C4 Ab3 Eb4 C4 | r F3 Db4 Ab3 F4 Db4 Ab3 F3 Db4 Ab3 F4 Db4 |"
          "r F3 Db4 Ab3 F4 Db4 Ab3 F3 Db4 Ab3 F4 Db4 | r G3 Db4 Bb3 F4 Db4 Bb3 G3 Db4 Bb3 F4 Db4 | r G3 Db4 Bb3 F4 Db4 r G3 Db4 Bb3 E4 C4 |"
          "r Ab3 F4 C4 Ab4 F4 C4 Ab3 F4 C4 Ab4 F4 | r Ab3 F4 C4 Ab4 F4 C4 Ab3 F4 C4 Ab4 F4" },

        { "liszt-liebestraum-3", "Rêve d'amour no 3 (début)", "Franz Liszt (1811–1886)",
          G::Romantic, "Ab", Major, { 6, 4 }, 34, A::block, "",
          "Le chant est au milieu, partagé entre les deux pouces. Les dominantes s'enchaînent par quintes : do 7, fa 7, si bémol 7, mi bémol 7.",
          "| Ab | Ab | C7/G | F7 | Bb7 | Eb7 | Ab |",
          "rw rq Eb3 | C4h. C4 | C4w -q C4 | C4h C4q Db4h C4q | C4h. F3q r F3 | F3 G3 Ab3 C4h Bb3q | Ab3w -q r",
          "rw. | Ab3h. Ab2 | G3 G2 | F3 F2 | Bb2 Bb1 | Eb2 Eb3 | Ab2 Ab1",
          "rw. | re Eb4 Ab4 C5 Ab4 Eb4 r Eb4 Ab4 C5 Ab4 Eb4 | r E4 Bb4 C5 Bb4 E4 r E4 Bb4 C5 Bb4 E4 | r Eb4 A4 C5 A4 Eb4 r Eb4 A4 C5 A4 Eb4 |"
          "r D4 Ab4 C5 Ab4 D4 r D4 Ab4 C5 Ab4 D4 | r Db4 Eb4 C5 Eb4 Db4 r Db4 Eb4 G4 Eb4 Db4 | r C4 Eb4 Ab4 Eb4 C4 r Ab3 C4 Ab4 Eb3 Ab3" },

        { "tchaikovsky-swan-lake", "Le Lac des cygnes (scène de l'acte II, thème)", "Piotr Ilitch Tchaïkovski (1840–1893)",
          G::Romantic, "B", Minor, { 4, 4 }, 84, A::block, "",
          "Le thème des cygnes, au hautbois, sur le trémolo des cordes : quatre mesures qui tournent autour de la tonique, puis reviennent.",
          "| Bm | Bm | Bm / Bdim/F Em7 | Bm/D Bm | Bm | Bm | Bm / Bdim/F Em7 | Bm/D Bm |",
          "F#5h B4e C#5 D5 E5 | F#5q. D5e F#5q. D5e | F#5q. B4e D5 B4 G4 D5 | B4h -e E5 D5 C#5 |"
          "F#5h B4e C#5 D5 E5 | F#5q. D5e F#5q. D5e | F#5q. B4e D5 B4 G4 D5 | B4h. rq",
          "B2w | B2 | B2h F2q E2 | D3h B2 | B2w | B2 | B2h F2q E2 | D3h B2",
          "[F#3 B3 D4]w% | [F#3 B3 D4]w% | [F#3 B3 D4]h% [F3 B3 D4]q% [G3 B3 D4]q% | [F#3 B3 D4]h% [F#3 B3 D4]h% |"
          "[F#3 B3 D4]w% | [F#3 B3 D4]w% | [F#3 B3 D4]h% [F3 B3 D4]q% [G3 B3 D4]q% | [F#3 B3 D4]h% [F#3 B3 D4]h%" },

        { "tchaikovsky-old-french-song", "Vieille chanson française (Album pour enfants, op. 39)", "Piotr Ilitch Tchaïkovski (1840–1893)",
          G::Romantic, "G", Minor, { 2, 4 }, 70, A::block, "",
          "La pièce entière : une mélodie simple sur une pédale de tonique, un milieu plus animé, puis le retour du début.",
          "| Gm | Gm | Gm | Cm/G | Gm | Cm/G | Gm | D7/F# D7 | Gm | Gm | Gm | Cm/G | Gm | Cm/G | Gm | D7/F# D7 |"
          " Gm | Cm | Cm7/G | Cm | D7 | Gm | Cm | Gm/D | D | Gm | Gm | Cm/G | Gm | Cm/G | Gm | Am7b5/C D7 | Gm |",
          "rq. D4e | G4 A4 Bb4 C5 | D5q. D5e | C5 D5 Eb5 C5 | D5q. D5e | C5 D5 Eb5 C5 | D5 Eb5s D5 C5e Bb4 | A4q. -s G4 | G4q. D4e |"
          "G4 A4 Bb4 C5 | D5q. D5e | C5 D5 Eb5 C5 | D5q. D5e | C5 D5 Eb5 C5 | D5 Eb5s D5 C5e Bb4 | A4q. -s G4 | G4h | G4q G4e A4 | Bb4q. Bb4e |"
          "C5q C5 | A4q. A4e | D5q. D5e | Eb5 F5s Eb5 D5e C5 | Bb4q A4e G4 | A4q. D4e | G4 A4 Bb4 C5 | D5q. D5e | C5 D5 Eb5 C5 | D5q. D5e |"
          "C5 D5 Eb5 C5 | D5 Eb5s D5 C5e Bb4 | A4q. -s G4 | G4h",
          "rh | G3 | -q G3 | -h | -q G3 | -h | -q G3 | F#3 D3 | G3 G2 | G3h | -q G3 | -h | -q G3 | -h | -q G3 | F#3 D3 | G3h | C3e rq. | G2e rq. |"
          "C3e rq. | D3e rq. | G3e rq. | rh | r | rq D3 | G3h | -q G3 | -h | -q G3 | -h | -q G3 | C3 D3 | G2h",
          "rh | Bb3e C4 D4 C4 | Bb3h | Eb4q C4 | Bb3 r | Eb4 C4 | Bb3 r | C4h | Bb3q r | Bb3e C4 D4 C4 | Bb3h | Eb4q C4 | Bb3 r | Eb4 C4 | Bb3 r |"
          "C4h | Bb3 | re G3 C4 Eb4 | r G3 C4 Eb4 | r G3 C4 Eb4 | r A3 C4 F#4 | Bb3 D4 G4 r | [C4 Eb4 G4]h | [D4 G4]q r | F#4q. re | rh | r |"
          "Eb4q r | rh | Eb4q r | rh | r | r ;"
          "rh | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | D4q r | Bb3e C4 D4 C4 | Bb3h | rq C4 |"
          "Bb3 r | r C4 | Bb3 r | [G3 Eb4] [F#3 D4] | [D3 Bb3]h" },

        { "tchaikovsky-june", "Barcarolle, juin (Les Saisons, op. 37a, début)", "Piotr Ilitch Tchaïkovski (1840–1893)",
          G::Romantic, "G", Minor, { 4, 4 }, 85, A::block, "",
          "La main gauche balance comme une barque ; la mélodie monte par degrés, puis redescend en séquence.",
          "| Gm | Gm | Gm / / D/A | Gm/Bb / / Am7b5/C | Gm/D Eb7/G Gm D7 | Cm/G / Gm A7/G |"
          " Gm / / F7/A | Bb / / Eb/G | Am7b5 / / D7/F# | Gm / / Am7b5/C | Gm/D / C#dim7/D D7 | Gm |",
          "rw | rh re D4 E4 F#4 | G4 A4 Bb4 C5 D5 G5 F#5 G5 | D5h re D5 A4 C5 | Bb4 rh Bb4e F#4 A4 | G4h re D4 E4 F#4 | G4 A4 Bb4 C5 D5 F5 F5 G5 |"
          "D5h re F5 Eb5 F5 | C5h re Eb5 D5 Eb5 | Bb4q rq. D5e C5 D5 | C5 Bb4 A4 G4 Bb4q. A4e | G4q rh.",
          "G2q D3 rh | G2q D3 rh | G2q D3 r A2 | Bb2 rh C3q | D3e rh re D3q | G2w | G2q D3 r A2 | Bb2 rh G2q | A2 rh F#2q | G2 D3 r C3 | D3w |"
          "rq. D3e G2q r",
          "rh [G3 Bb3 D4] | r [G3 Bb3 D4] | r [G3 Bb3 D4]q r | r G3 [Bb3 D4 G4] [Eb4 G4] | [D4 G4]e Eb4 [G3 Bb3 C#4] Eb4 [G3 Bb3 D4] r C4q |"
          "C4h rq C#4 | Bb3e rq. [G3 Bb3 D4]q [F4 C5 Eb5] | [F4 Bb4]h [Bb3 D4 F4]q [Eb4 Bb4 D5] | [Eb4 A4]h [C4 Eb4 G4]q [D4 A4 C5] |"
          "[D4 G4] rh [Eb4 A4]q | [D4 G4] r [C#4 E4] [C4 Eb4 F#4] | C4e Bb3 G3 rh re ;"
          "rw | r | r | r | r | re Eb3 C#3 Eb3 D3h | rw | rq F3 rh | rq A3 rh | r [G3 Bb3 D4]q r | r [Bb3 D4] rh | [G3 D4]q rh." },

        { "tchaikovsky-sugar-plum-fairy", "Danse de la Fée Dragée (Casse-Noisette, début)", "Piotr Ilitch Tchaïkovski (1840–1893)",
          G::Romantic, "E", Minor, { 2, 4 }, 58, A::block, "",
          "Le célesta descend par demi-tons sur des accords diminués, au-dessus d'une basse en pizzicato qui ne quitte presque pas la tonique.",
          "| Em F#m7b5/E | A#dim7/E Adim/E | Em F#m7b5/E | A#dim7/E Adim/E | Em F#m7b5/E | D#dim7/E A#dim7/E G#dim7/E / | A#dim7/E D#dim7/E | Em F#m7b5/E Em / |"
          " C7/Bb D#dim7/A | Em/G F#7 | G#m7b5/F# F#7 | B F#7/C B / | Em F#m7b5/E | D#dim7/E A#dim7/E G#dim7/E / | A#dim7/E D#dim7/E | Em F#m7b5/E Em / |",
          "rh | r | r | r | re G6s E6 G6e F#6 | D#6 E6 D6s D6 D6e | C#6s C#6 C#6e C6s C6 C6e | B5s E6 C6 E6 B5e r |"
          "re G5s E5 G5e F#5 | C6 B5 G6s G6 G6e | F#6s F#6 F#6e E6s E6 E6e | D#6s F#6 E6 F#6 D#6e r |"
          "re G6s E6 G6e F#6 | D#6 E6 D6s D6 D6e | C#6s C#6 C#6e C6s C6 C6e | B5s E6 C6 E6 B5e r",
          "E2e r E2 r | E2 r E2 r | E2e r E2 r | E2 r E2 r | E2e r E2 r | E2 r E2 r | E2 r E2 r | E3 E3 E3 r |"
          "Bb2 r A2 r | G2 r F#2 r | F#3 r F#2 r | B2 C3 B2 r | E2e r E2 r | E2 r E2 r | E2 r E2 r | E3 E3 E3 r",
          "re [G3 B3 E4] r [A3 C4 F#4] | r [A#3 C#4 G4] r [A3 C4 D#4] | r [G3 B3 E4] r [A3 C4 F#4] | r [A#3 C#4 G4] r [A3 C4 D#4] | "
          "r [G3 B3 E4] r [A3 C4 F#4] | r [A#3 C#4 G4] r [B3 D4 G#4] | r [C#4 E4 A#4] r [D#4 F#4 C5] | [B3 G4 B4] [A3 F#4 C5] [B3 G4 B4] E3st D3:1 C3st B2:1 |"
          "re [E3 G3 C4] r [F#3 C4 D#4] | r [E3 G3 B3] r [A#3 C#4 E4] | r [G#3 B3 D4] r [A#3 C#4 E4] |"
          "[F#3 B3 D#4] [F#3 A#3 E4] [F#3 B3 D#4] B2st A2:1 G2st F#2:1 |"
          "re [G3 B3 E4] r [A3 C4 F#4] | r [A#3 C#4 G4] r [B3 D4 G#4] | r [C#4 E4 A#4] r [D#4 F#4 C5] | [B3 G4 B4] [A3 F#4 C5] [B3 G4 B4] r ;"
          "rh | r | r | r | re B5s r B5e A5 | F#5 G5 G#5s G#5 G#5e | G5s G5 G5e F#5s F#5 F#5e | rs G5 r E5 rq |"
          "re C5s r C5e C5 | [D#5 F#5] [E5 G5] C#6s C#6 C#6e | [B5 D6]s [B5 D6] [B5 D6]e A#5s A#5 A#5e | B5s r A#5 r B5e r |"
          "re B5s r B5e A5 | F#5 G5 G#5s G#5 G#5e | G5s G5 G5e F#5s F#5 F#5e | rs G5 r E5 rq" },

        { "tchaikovsky-waltz-of-the-flowers", "Valse des fleurs (Casse-Noisette, thème)", "Piotr Ilitch Tchaïkovski (1840–1893)",
          G::Romantic, "D", Major, { 3, 4 }, 160, A::block, "",
          "Le thème des cors, en accords, sur la basse de valse ; la clarinette lui répond en croches.",
          "| D | C#dim7/D | D | D | D | C#dim7/D | D | D | A/C# | C7 | Em/B |"
          " Em/G | Em | Em/B | E7b5/Bb | A7 | D | C#dim7/D | D | D | D | C#dim7/D | D |",
          "A3q D4 F#4 | G4h -e. F#4s | F#4h. | - | A3q D4 F#4 | G4 F#4q. -s E4 | A4h D4q | r A3e B3 C#4 D4 | D#4 F#4 D#4 F#4 E4q |"
          "r C4e D4 D#4 E4 | F#4 A4 F#4 A4 G4q | r E4e F#4 G4 A4 | A#4 C#5 B4 A#4 B4 C#5 | E5 D5 C#5 D5 B4 G4 | F#4h E4q | - D4e C#4 B3 A#3 |"
          "A3q D4 F#4 | G4h -e. F#4s | F#4h. | - | A3q D4 F#4 | G4 F#4q. -s E4 | A4h D4q",
          "D2q rh | D2q rh | D2q rh | D2q rh | D2q rh | D2q rh | D2q rh | D3q rh | C#3q rh | C3q rh | B2q rh | G2q rh | E2q rh | B1q rh |"
          "Bb1q rh | A1q rh | D2q rh | D2q rh | D2q rh | D2q rh | D2q rh | D2q rh | D2q rh",
          "[D3 F#3]q [D3 F#3 A3] [D3 F#3 A3 D4] | [Bb3 C#4 E4]h -e. [A3 D4]s | [A3 D4]h. | - | r |"
          "[D3 Bb3 C#4 E4]q [G3 Bb3 C#4]q. -s [G3 Bb3 C#4] | [F#3 A3 D4]h rq | rh. | r | r | r | r | rq [G3 B3 E4] [G3 B3 E4] |"
          "r [G3 E4 G4] [G3 E4 G4] | r [G#3 D4 G#4] [G#3 D4 G#4] | [A2 G3 C#4 A4] rh | r [D3 F#3 A3 D4]q | r [D3 E3 G3 Bb3] [D3 E3 G3 Bb3] |"
          "r [D3 F#3 A3] [D3 F#3 A3] | r [D3 F#3 A3] [D3 F#3 A3] | [D3 F#3] [D3 F#3 A3] [D3 F#3 A3 D4] | rh [D3 E3 G3 Bb3]q |"
          "r [D3 F#3 A3] [D3 F#3 A3] ;"
          "rh. | D3q [D3 E3 G3 Bb3] [D3 E3 G3 Bb3] | D3 [D3 F#3 A3] [D3 F#3 A3] | D3 [D3 F#3 A3] [D3 F#3 A3] |"
          "[D3 F#3] [D3 F#3 A3] [D3 F#3 A3 D4] | r [D3 E3] [D3 E3 G3 Bb3] | D3 [D3 F#3 A3] [D3 F#3 A3] | r F#3 [F#3 A3] | r [E3 A3] [E3 A3] |"
          "r [E3 G3 Bb3] [E3 G3 Bb3] | r [E3 G3 B3] [E3 G3 B3] | r [E3 G3 B3] [E3 G3 B3] | E3h. | B2 | Bb2 | re D#4 rh | rh. |"
          "[Bb3 C#4 E4]h -e. [A3 D4]s | [A3 D4]h. | - | r | [D3 Bb3 C#4 E4]q [G3 Bb3 C#4]q. -s [G3 Bb3 C#4] | [F#3 A3 D4]h rq ;"
          "rh. | r | r | r | r | r | r | r | r | r | r | r | r | rq E3h | rq E3h | -e. rh rs | [D3 F#3]q [D3 F#3 A3] r | D3 rh | D3q rh | D3q rh |"
          "rh. | rq [D3 E3] r | D3 rh" },

        { "tchaikovsky-trepak", "Trépak, danse russe (Casse-Noisette, début)", "Piotr Ilitch Tchaïkovski (1840–1893)",
          G::Romantic, "G", Major, { 2, 4 }, 150, A::block, "",
          "Une danse lancée à toute vitesse : la phrase descend une octave, puis les basses frappent à contretemps.",
          "| G | Am G Am / | G | Em D7/F# G / | D/G G6 | D/G | G G6 | D/G |"
          " G | Am G Am / | G | Em D7/F# G / | D/G G6 | D/G | G G6 | G C G / |",
          "G5e G5s F#5 G5e G5 | E5 D5 C5 E5 | D5 D5s C#5 D5e D5 | B4 A4 G4 B4s D5 | A4e A4s D5 G4e G4s D5 | F#4e F#4s D5 A4e A4s D5 |"
          "B4e B4s D5 G4e G4s D5 | A4e G4 A4s D5 E5 F#5 | G5e G5s F#5 G5e G5 | E5 D5 C5 E5 | D5 D5s C#5 D5e D5 | B4 A4 G4 B4s D5 |"
          "A4e A4s D5 G4e G4s D5 | F#4e F#4s D5 A4e A4s D5 | B4e B4s D5 G4e G4s D5 | G4e E4 G4 r",
          "G2e rq. | rh | G2e rq. | r G1e | r G1 r G1 | r G1 r G1 | r G1 r G1 | r G1 G1 r | G2 rq. | rh | G2e rq. | r G1e | r G1 r G1 |"
          "r G1 r G1 | r G1 r G1 | r C2 G1 r",
          "[D3 G3 B3 D4 G4 B4 D5]e rq. | [A3 C4 C5]e [B3 D4 B4] [C4 E4 A4] C5 | [D3 B3 G4] rq. | [E3 G3 C#4]e [F#3 A3 C4] [G3 B3] G4s B4 |"
          "F#4e F#4s A4 E4e E4s B4 | D4e D4s F#4 F#4e F#4s A4 | G4e G4s B4 E4e E4s G4 | F#4e r F#4s re. | [D3 G3 B3 D4 G4 B4 D5]e rq. |"
          "[A3 C4 C5]e [B3 D4 B4] [C4 E4 A4] C5 | [D3 B3 G4] rq. | [E3 G3 C#4]e [F#3 A3 C4] [G3 B3] G4s B4 | F#4e F#4s A4 E4e E4s B4 |"
          "D4e D4s F#4 F#4e F#4s A4 | G4e G4s B4 E4e E4s G4 | rh ;"
          "rh | r | r | rq. [D2 G2 D3]e | r [D2 G2 D3] r [D2 G2 D3] | r [D2 G2 D3] r [D2 G2 D3] | r [D2 G2 D3] r [D2 G2 D3] |"
          "r [D2 G2 D3 E4] [D2 G2 D3] r | rh | r | r | rq. [D2 G2 D3]e | r [D2 G2 D3] r [D2 G2 D3] | r [D2 G2 D3] r [D2 G2 D3] |"
          "r [D2 G2 D3] r [D2 G2 D3] | r [G2 C3 G3] [D2 G2 D3 G3] r" },

        { "verdi-la-donna-e-mobile", "La donna è mobile (Rigoletto)", "Giuseppe Verdi (1813–1901)",
          G::Romantic, "Bb", Major, { 3, 4 }, 144, A::bassChord, "",
          "Deux accords suffisent : la mélodie avance en répétant le même motif un degré plus bas. Écrit ici en valeurs doublées.",
          "| Bb | F7 | F7 | Bb/F | Bb/F | F7 | F7 | Bb |",
          "D5q D5 D5 | F5e. Eb5s C5h | C5q C5 C5 | Eb5e. D5s Bb4h | D5q C5 Bb4 | Bb4e. A4s A4h | C5q Bb4 G4 | G4e. F4s F4h",
          "Bb2q rh | F2q rh | F2q rh | F2q rh | F2q rh | F2q rh | F2q rh | Bb2q rh",
          "rq [F3 Bb3 D4] [F3 Bb3 D4] | r [A3 C4 Eb4] [A3 C4 Eb4] | r [A3 C4 Eb4] [A3 C4 Eb4] | r [Bb3 D4 F4] [Bb3 D4 F4] |"
          "r [Bb3 D4 F4] [Bb3 D4 F4] | r [A3 C4 Eb4] [A3 C4 Eb4] | r [A3 C4 Eb4] [A3 C4 Eb4] | r [Bb3 D4 F4] [Bb3 D4 F4]" },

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
          "F#2 C#3 F#2 C#3 | D2 A#2 F#2 C#3 | F#2 C#3 F#2 C#3 | D2 A#2 F#2 C#3 | F#2 C#3 F#2 C#3 | D2 A#2 F#2 C#3 | F#2 C#3 F#2 C#3 | D2 A#2 F#2 C#3",
          "-" },

        { "satie-gymnopedie-1", "Gymnopédie no 1 (début)", "Erik Satie (1866–1925)",
          G::Romantic, "D", Major, { 3, 4 }, 72, A::block, "",
          "Deux accords de septième majeure qui alternent sans jamais se résoudre : l'harmonie devient une couleur. La basse sonne seule, l'accord vient au deuxième temps.",
          "| Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 | Gmaj7 | Dmaj7 |",
          "rh. | r | r | r | rq F#5 A5 | G5 F#5 C#5 | B4 C#5 D5 | A4h. | F#4 | - | - | - | rq F#5 A5 | G5 F#5 C#5 | B4 C#5 D5 | A4h.",
          "G2h. | D2 | G2 | D2 | G2 | D2 | G2 | D2 | G2 | D2 | G2 | D2 | G2 | D2 | G2 | D2",
          "rq [B3 D4 F#4]h | rq [A3 C#4 F#4]h | rq [B3 D4 F#4]h | rq [A3 C#4 F#4]h | rq [B3 D4 F#4]h | rq [A3 C#4 F#4]h | rq [B3 D4 F#4]h |"
          "rq [A3 C#4 F#4]h | rq [B3 D4 F#4]h | rq [A3 C#4 F#4]h | rq [B3 D4 F#4]h | rq [A3 C#4 F#4]h | rq [B3 D4 F#4]h | rq [A3 C#4 F#4]h |"
          "rq [B3 D4 F#4]h | rq [A3 C#4 F#4]h" },

        { "satie-gnossienne-1", "Gnossienne no 1 (début)", "Erik Satie (1866–1925)",
          G::Romantic, "F", Minor, { 4, 4 }, 70, A::block, "",
          "Presque un seul accord, et une gamme aux couleurs d'Europe de l'Est. Satie n'écrit pas de barres de mesure.",
          "| Fm | Fm | Fm | Fm | Fm | Fm | Cm | Fm | Fm |",
          "rq C5e Eb5 D5q C5:11 C5:1 | B4:23 C5:1 B4h | rq C5e Eb5 D5q C5:11 E5:1 | F5:23 E5:1 F5h | rq C5e Eb5 D5q C5:11 C5:1 |"
          "B4:23 Ab4:1 G4:23 F4:1 | G4:11 F4:1 G4:35 Ab4:1 | G4:11 G4:1 F4h F4q | - F4h F4e r",
          "F2w | F2 | F2 | F2 | F2 | F2 | C3 | F2 | F2",
          "rq [Ab3 C4 F4]h [Ab3 C4 F4]q | r [Ab3 C4 F4]h [Ab3 C4 F4]q | r [Ab3 C4 F4]h [Ab3 C4 F4]q | r [Ab3 C4 F4]h [Ab3 C4 F4]q |"
          "r [Ab3 C4 F4]h [Ab3 C4 F4]q | r [Ab3 C4 F4]h [Ab3 C4 F4]q | r [Eb3 G3 C4]h [Eb3 G3 C4]q | r [Ab3 C4]h [Ab3 C4]q | r [Ab3 C4]h [Ab3 C4]q" },

        { "debussy-arabesque-1", "Première arabesque (thème)", "Claude Debussy (1862–1918)",
          G::Romantic, "E", Major, { 4, 4 }, 108, A::block, "",
          "Des triolets à la main droite contre des croches à la gauche, trois contre deux, sur la gamme pentatonique. Le dernier accord est ajouté pour conclure.",
          "| A/C# G#m7/B | F#m/A E/G# | F#m F#m/E | D#m7b5 A/C# | B9 | E | C#m/E |"
          " E | C#m/E | F#m7 | C#m7/G# | F#m7/A | A#m7b5 F#7/C# | E |",
          "C#4et rqt C#5et E5 F#5 G#5 D#5 B4 rqt B3et | A3 rqt A4et C#5 D#5 E5 B4 G#4 rqt G#3et | rq C#5 F#5 C#5 | - C#5 F#5 A5 |"
          "- A5:28 G#5et F#5 | rq E5et F#5 C#5 E5 B4 C#5 G#4 B4 F#4 | G#4 E4 G#4 D#4h C#4q | B3e r E5et F#5 C#5 E5 B4 C#5 G#4 B4 F#4 |"
          "G#4 E4 G#4 D#4h C#4q | B3et A3 B3 C#4q. E4e D#4 E4 | C#4q G#4h E4q | D#4et C#4 D#4 E4q. G#4e F#4 G#4 | E4q C#5h A#4et C#5 A#4 | G#4w",
          "ret E4 A4 rh G#4et D#4 r | r C#4 F#4 rh E4et B3 r | F#3 A3 C#4q ret E3 A3 C#4q ret | D#3 A3 C#4q ret C#3 A3 E4q ret |"
          "B2 F#3 A3 C#4 D#4 F#4 A4 C#5 D#5 C#5 B4 A4 | E2e B2 E3 G#3 B3 G#3 E3 B2 | E2 C#3 E3 G#3 C#4 G#3 E3 B2 | E2 B2 E3 G#3 B3 G#3 E3 B2 |"
          "E2 C#3 E3 G#3 C#4 G#3 E3 B2 | F#2 C#3 E3 F#3 A3 F#3 E3 C#3 | G#2 C#3 E3 G#3 B3 G#3 E3 C#3 | A2 E3 F#3 A3 C#4 A3 F#3 E3 |"
          "A#2 E3 G#3 C#4 C#3 F#3 A#3 E4 | E3w",
          "rw | r | rht F#4et A4ht ret F#4 A4 | -q ret F#4 A4ht ret A4 C#5 | rw | r | r | r | r | r | r | r | r | [B3 E4]" },

        { "debussy-clair-de-lune", "Clair de lune (Suite bergamasque, début)", "Claude Debussy (1862–1918)",
          G::Romantic, "Db", Major, { 9, 8 }, 46, A::block, "",
          "La mélodie flotte au-dessus de la mesure, doublée à la tierce ; de grands accords arpégés mènent aux vagues de doubles croches du milieu.",
          "| Db | Adim7 | Bbm7 | Ab7 | Ebm7 Ebm7 Ab7/C | Ebm7/Bb Ebm7/Bb F7/A | Bbm7/Ab Bbm7/Ab Gb6 | Db6/F Db6/F Ab7/Eb | Db | Gb6 | Db/F | Gb6 | Db7/Ab | Bbsus4 Bbm |"
          " Ebm9 | Ebm7 | Ebm9 | Ebm7 | Ab9 | Adim7 | Gb/Bb | Ebm/Ab | Gb/Db | Ebm7 | Db/F / Dbm6/Fb | Ab7sus4/Eb / Ab7 | Db Fm Fb/Ab | Db Fm Fb/Ab | Db |",
          "rq Ab5h F5q. | -e Eb5 F5 Eb5h. | -e Db5 Eb5 Db5e. F5q. Db5e. | -e C5 Db5 C5h. | -e Bb4 C5 Bb4 Eb5 Bb4 Ab4 Bb4 Ab4 |"
          "- Gb4 Ab4 Gb4q. F4 | -e F4 Gb4 F4 Bb4 F4 Eb4 F4 Eb4 | - Db4 Eb4 Db4q. C4 | re Ab3q Ab5q. F5 | -e Eb5 F5 Eb5h. | -e Db5 Eb5 Ab5q. F5 |"
          "-e Eb5 F5 Eb5q. Db5 | -e Db5 Eb5 Bb5e. Ab5q. F4e. | F5e Eb5 F5 Eb5e. Db5q. re. | r F6q -s Eb6e Eb6 Eb6 Db6 Db6 |"
          "Db6 C6 C6 C6e. Db6 Bb5q. | re. F6q -s Gb6e F6 Eb6 F6 Eb6 | Db6 Eb6 Db6 C6:7 Eb6st Db6e. Bb5q. | -e. Gb5 Ab5 C6 Bb5 Gb5 |"
          "re Gb5 Gb5 Gb5 Gb5 Ab5 Gb5q. | re. Gb5 Ab5 Db6 Bb5 Gb4 | re Gb5 Gb5 Gb5 Gb5 Ab5 Gb5q. | re. Gb5 Ab5 Eb6 Db6 Bb4 |"
          "re Bb5 Bb5 Bb5 Bb5 C6 Bb5 Db6 Eb6 | Ab6h. Ab6q. | Ab6h. Ab5q. | Ab4h. Cb5q Db5e | Ab4h. Cb5q Ab4e | Db5q Eb5e F5q. Db5q F5e",
          "re F4w | Gb4 -e | F4w -e | Eb4w -e | Db4h. C4q. | Bb3h. A3q. | Ab3h. Gb3q. | F3h. Eb3e. Ab2 | Db2e rw | Gb2h. rq. | F2h. rq. |"
          "Gb2h. rq. | Ab2w -e | Bb2h. rq. | Eb1h. rq. | rw re | Eb1h. rq. | rw re | Ab1h. rq. | A1h. rq. | Bb1h. rq. | Ab1h. rq. | Db2h. rq. |"
          "Eb2h. rq. | rw re | rw re | Db2q. F2 Ab2 | Db2 F2 Ab2 | Db2s rw rs",
          "re Ab4w | A4 -e | Ab4w -e | Gb4w -e | [Eb4 Gb4]h. [Eb4 Gb4]q. | [Db4 Eb4]h. [C4 Eb4]q. | [Bb3 Db4]w -e | [Ab3 Bb3]h. [Gb3 Ab3]q. |"
          "re F3q F5q. Db5 | -e [Gb3 Bb3 Db4 Gb4 Bb4]w | re [F3 Ab3 Ab4]q rh. | rw re | r [F3 Cb4 Ab4]q Bb4e. Ab4q. re. | re Eb4q. -s Db4h -s |"
          "Eb2h. rq. | rw re | [Eb2 Bb2]h. rq. | rw re | Ab2h. rq. | A2h. rq. | Bb2h. re. Gb3 | Ab2h. rq. | Db3h. re. Bb3 | Eb3h. rq. | rw re |"
          "rw re | rs Ab2 Db3 F3 Ab3 Db4 r C3 F3 Ab3 C4 re Fb3s Ab3 Cb4 re | rs Ab2 Db3 F3 Ab3 Db4 r C3 F3 Ab3 C4 re Fb3s Ab3 Cb4 re |"
          "rs Ab2 Db3 F3 Ab3 Db4 re. Db4s Ab3 F3 Ab3 F3 Db3 Ab2 Db3 Ab2 ;"
          "rq F5h Db5q. | -e C5 Db5 C5h. | -e Bb4 C5 Bb4h. | -e Ab4 Bb4 Ab4h. | rw re | rw re | rw re | rw re | rq [F4 Ab4]h. -e | Db3w -e |"
          "Db3h. rq. | Db3w -e | rq. [Cb4 Db4 F4]h rq | re [F3 Bb3 F4 Bb4]w | r re | rw re | rw re |"
          "rq. [C4 Gb4 Bb4]e. [Db4 Gb4 Bb4 Db5 Bb5] [Bb4 Gb5]q. | -e. r [C4 Eb4]q. [Eb4 Gb4] |"
          "re [Gb3 C4 Eb4 Gb4 C5 Eb5] [Gb3 C4 Eb4 Gb4 C5 Eb5] [Gb3 C4 Eb4 Gb4 C5 Eb5] [Gb3 C4 Eb4 Gb4 C5 Eb5] [Ab3 C4 Eb4 Ab4 C5 Eb5] [Gb3 C4 Eb4 Gb4 C5 Eb5]q. |"
          "re. [Bb3 Db4 Db5]q. [Db4 Db5]e. [Db4 Gb4 Gb5]q. | rh re [Ab3 C4 F4 Ab4 C5 F5] rq. | re. [Bb3 Db4 Bb4 Db5]h -s [Db4 Db5]e. r |"
          "re [Bb3 Db4 Gb4 Bb4 Gb5] [Bb3 Db4 Gb4 Bb4 Gb5] [Bb3 Db4 Gb4 Bb4 Gb5] [Bb3 Db4 Gb4 Bb4 Gb5] [C4 Eb4 Ab4 C5 Ab5] [Bb3 Db4 Gb4 Bb4 Gb5] rq |"
          "rw re | rh. [Ab3 Eb4 Gb4 Ab4 C5 Eb5]q.~ | F4h. Ab4q Fb4s Ab4 | F4h. Ab4q rs Fb4 | F4q Ab4e F4s Ab4 F4 re. F4q re ;"
          "rw re | rw re | rw re | rw re | rw re | rw re | rw re | rw re | rw re | rw re | r Db4 Eb4 [Db4 F4 Ab4 Db5]q. [Ab3 Db4 F4 Db5] |"
          "re [Gb3 Bb3 Db4 Gb4 Bb4]w | re Db4 Eb4 F5h. | rw re |"
          "re. [F4 Gb4 Bb4 F5 Bb5]q -s [Eb4 Gb4 Bb4 Eb5 Bb5]e [Eb4 Gb4 Bb4 Eb5 Bb5] [Eb4 Gb4 Bb4 Eb5 Bb5] [Db4 Gb4 Bb4 Db5 Bb5] [Db4 Gb4 Bb4 Db5 Bb5] |"
          "[Db4 Gb4 Bb4 Db5 Bb5] [C4 Gb4 Bb4 C5 Gb5 Bb5] [C4 Gb4 Bb4 C5 Gb5 Bb5] [C4 Gb4 Bb4 C5 Gb5 Bb5]e. [Db4 Gb4 Bb4 Db5 Bb5] [Bb3 Db4 Gb4 Bb4 Gb5]q. |"
          "re. [F4 Gb4 Bb4 F5 Bb5]q -s [Gb4 Bb4 Eb5 Gb5 Bb5]e [F4 Gb4 Bb4 F5 Bb5] [Eb4 Gb4 Bb4 Eb5 Bb5] [F4 Gb4 Bb4 F5 Bb5] [Eb4 Gb4 Bb4 Eb5 Bb5] |"
          "[Db4 Gb4 Bb4 Db5 Bb5] [Eb4 Gb4 Bb4 Eb5 Bb5] [Db4 Gb4 Bb4 Db5 Bb5] Bb5:7 r:11 [Bb3 Eb4 Gb4]q. |"
          "re. [Gb3 Gb4] [Ab3 Ab4 Eb5] C5 [Bb3 Bb4 Gb5] [Gb3 Gb4] | rw re | re. [Gb3 Gb4] [Ab3 Ab4] r [Bb3 Bb4] r |"
          "re [Gb3 Bb3 Eb4 Gb4 Bb4 Eb5] [Gb3 Bb3 Eb4 Gb4 Bb4 Eb5] [Gb3 Bb3 Eb4 Gb4 Bb4 Eb5] [Gb3 Bb3 Eb4 Gb4 Bb4 Eb5] r [Gb3 Bb3 Eb4 Gb4 Bb4 Eb5]q. |"
          "re. [Gb3 Gb4] [Ab3 Ab4] [Eb4 Eb5] [Gb4 Bb4 Gb5 Bb5]q. | rh. re [Db4 Gb4 Bb4 Db5 Bb5] [Eb4 Gb4 Bb4 Eb5 Bb5] |"
          "[F4 Ab4 Db5 F5 Ab5 Db6]h.~ [Fb4 Ab4 Bb4 Db5 Fb5 Ab5 Db6]q.~ | [Eb4 Gb4 Ab4 Db5 Eb5 Ab5 Db6]h.~ rq. | rw re | rw re | rq. Db5 rq Db5e" },

        { "debussy-reverie", "Rêverie (début)", "Claude Debussy (1862–1918)",
          G::Romantic, "F", Major, { 4, 4 }, 76, A::block, "",
          "Un balancement de croches qui évite la tonique pendant huit mesures ; la mélodie entre comme en songe, puis revient en octaves.",
          "| Gm/Bb | Gm/Bb | Gm/Bb | Gm/Bb | Gm/Bb | Gm/Bb | F/A | Edim/G | F6 | F6 | Dm9 | Dm7 Gm7 | Dm9 | Dm7 Gm7 | C9 | C9 F | Fmaj7 Dm |"
          " Gm7 C7 | F9 | F9 | F9 | F9 | Bb | Bb | Bbmaj7 | Bb | G9b5 | G9 | G9b5 | G9 | G9 | G9 | C | C |",
          "rw | r | G5h D5 | -q E5e F5 G5q E5e D5 | E5qt C5 E5 D5h | - Bb4q D5 | E5 F5 C5h | - G4 | A4w | - | A5h E5 | -q C5e E5 D5q Bb4e G4 |"
          "A5h E5 | -e r C5 E5 D5q Bb4e G4 | G5h D5 | -q Bb4e D5 C5q A4e G4 | A4q E4e A4 F4q D4e F4 | D4h C4q. re | C6h G5 |"
          "-q A5e Bb5 C6q A5e G5 | A5qt F5 A5 G5h | - Eb5q G5 | A5 Bb5 F5h | - A5q Bb5 | C6 D6 A5h | - Bb5q D6 | F6h Db6 | rq D5e E5 F5q F5e A5 |"
          "F6h Db6 | rq D5e E5 F5q F5e A5 | F5q D4e E4 F4q F4e A4 | F4h D4 | D4q C4 C5h | C5e E5 G5 C6 G5 E5 C5 G4",
          "Bb3w | Bb3 | Bb3 | Bb3 | Bb3 | Bb3 | A3 | G3 | F2 | F2 | D2 | -h G2e rq. | D2w | -h G2e rq. | C2w | -h F2 | F2 D2 | G2 C2 | F1w |"
          "-h r | F1w | -h r | Bb1w | -h Bb2e rq. | Bb1w | -h Bb2e rq. | G1w | G2e rh. re | G1w | G2h r | G2 r | G2 r | C2w | r",
          "re C4 D4 G4q D4e C4 Bb3 | r C4 D4 G4q D4e C4 Bb3 | r C4 D4 G4q D4e C4 Bb3 | r C4 D4 G4q D4e C4 Bb3 | r C4 D4 G4q D4e C4 Bb3 |"
          "r C4 D4 G4q D4e C4 Bb3 | r Bb3 C4 F4q C4e Bb3 A3 | r A3 Bb3 E4q Bb3e A3 G3 | r C3h. -e | r C3h. -e | r A2h. -e | -h -e D3 G3 r |"
          "r A2 D3 F3 rh | re F3 rq. D3e G3 r | r G2 rh. | rh re C3 rq | re E3 A3 E3 D3 r F3 D3 | r F3 G3 rq G2e rq | C5h G4 | -q r C5 r |"
          "A4qt F4 A4 [G4 Eb5]h | - C5 | D5 r | r D5 | F5w | -h Bb4q D5 | [F5 Db6]h r | rw | [F5 Db6]h r | rw | r | r | r | r ;"
          "rw | r | r | r | r | r | r | r | rq A3e F4 D4 A3 C4 F4 | rq A3e F4 D4 A3 C4 F4 | rq D3e F3 A3 C4 E4 C4 | A3 F3 A3 C4 rq. Bb3e |"
          "rh A3e C4 E4 C4 | A3 r A3 C4 rq. Bb3e | rq E3e G3 Bb3 D4 E4 D4 | Bb3 D4 Bb3 G3 rq F3e A3 | rq C4 re A3 A3q |"
          "rq. [G3 Bb3]e rq E3e [G3 Bb3] | Eb5w | - | -h r | r G3e Eb3 C3 F2 | r F2 Bb2 D3 F3 Bb3 D4 F4 | D4 Bb3 F3 D3 r F2 Bb1 F2 |"
          "r F2 Bb2 D3 F3 Bb3 D4 F4 | D4 Bb3 F3 D3 r F2 r F2 | r G2 Db3 F3 A3 Db4 F4 A4 | r D3 F3 A3 D4 A3 F3 D3 | r G2 Db3 F3 A3 Db4 F4 A4 |"
          "r D3 F3 A3 D4 A3 F3 D3 | r D3 F3 A3 D4 A3 F3 D3 | r D3 F3 A3 B3 A3 G3 F3 | B3q r [E4 G4]h | rw ;"
          "rw | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | r | re F2 C3 Eb3 G3 A3 C4 Eb4 |"
          "G4 Eb4 [C4 A4] [A3 Bb4] G3 Eb3 [C3 A4] [F2 G4] | r F2 C3 Eb3 G3 A3 C4 Eb4 | G4 Eb4 C4 A3 Eb4q G4 | A4 Bb4 [F4 D5]h | - A4q Bb4 |"
          "C5 D5 [A4 D5]h | - D5 | r Db5 | rq A4h. | rh Db5 | rq A4h. | A4q rh. | rw | re G2 C3 E3 G3 C4 E4 G4 | rw" },

        { "ravel-pavane", "Pavane pour une infante défunte (thème)", "Maurice Ravel (1875–1937)",
          G::Romantic, "G", Major, { 4, 4 }, 54, A::block, "",
          "Une mélodie modale, portée par des accords de septième et de neuvième qui coulent les uns dans les autres.",
          "| G Cmaj7 | Bm/D Em | Cmaj7 Am7 | D7 G | Cmaj7 F#m7b5 | Bm Bm F#m7b5 Gmaj7 | Bm/D Bm | Am9 | D9 | Em/G Em/G Em7 D7/F# | Em7 Em7 E9 D7 | Bm |",
          "G4h -e A4 F#4 E4 | D4q E4e F#4 F#4 E4 E4q | B4h -e C5 A4 G4 | F#4q G4e A4q B4e G4 F#4 | E4q F#4e G4q A4e F#4 E4 | F#4h re A4 F#4 E4 |"
          "F#4 r B4h B4q | B4h -e A4 D5 B4 | B4q A4 G4 A4 | E4h -e D4 G4 F#4 | E4 r B4q F#4 E4 | F#4h r",
          "rq G2e r C2 r E3 r | D2 r B2 r E2 r D3 r | rq G3e r A2 r G3 r | D3 r C4 r G2 r F#3 r | C3 r B3 r F#2 r E3 r | B2 rq. F#2q G2e r |"
          "D3h B1 | A1q B3q. re D4 r | B3q F#3 B3 A3 | G3 r E2e r G2 r | E2q r E2 D2 | B1h F#3e rq.",
          "B3e D4 B3 D4 B3 E4 B3 r | F#3 B3 F#3 B3 G3 B3 G3 B3 | C4 E4 C4 E4 C4 E4 C4 E4 | C4 D4 r D4 B3 D4 B3 D4 | B3 C4 r C4 A3 C4 A3 C4 |"
          "F#3 B3 D4 B3 r [C4 E4] [B3 D4] [A2 F#3 C4] | B3 D4 rh. | re E4 G4 E4 C4 [A3 E4] G4 [B3 E4] | C4 [F#3 E4] r E4 C4 E4 r E4 |"
          "r B3 E4 B4 rh | [B4 E5]e B3 D4 E4 rq C4et B3 A3 | rh B3e [B3 D4] [D4 F#4] [F#4 B4] ;"
          "rw | r | r | r | r | r | r | r | re [D2 A2]h. -e | rh E3e [D2 D3 C5 D5] G3 [F#2 F#3 C5 D5] | E3q r [B2 G#3 D4] [A2 F#3] |"
          "[F#2 D3 F#3 B3]h r" },

        { "ravel-menuet-tombeau", "Menuet (Le Tombeau de Couperin, début)", "Maurice Ravel (1875–1937)",
          G::Romantic, "G", Major, { 3, 4 }, 92, A::block, "",
          "Une forme ancienne et des accords de septième et de neuvième ; la phrase finit par surprise sur si majeur. D'après l'orchestration de Ravel.",
          "| Gmaj7/F# Em7 G/D | C Em7/B Am9 | Bm/D D9 / | G | Am Am7/D F#m7b5/C | Em/B Em Em7/D | F#m Em/G A7 | B |",
          "D5:1 E5st D5e. C5e D5 D5q | G4q. A4e B4q | A4e. G4:1 A4st G4e E4 F#4q | G4 r A4 | C5q. B4e A4q | E5 D5e E5 B4q |"
          "A4e. rs B4e. rs G4e. rs | F#4h.",
          "F#4q E4 D4e. rs | C4q B3 A3 | D3 A3h | G2q rh | A3q D3 C4 | B3 E3 D4 | F#3e. rs G3e. rs A3q | B3 rh",
          "B4e. rs [G4 B4]q [G4 B4] | D4 D4 [C4 E4 G4] | [B3 D4 F#4] [C4 E4]h | [D3 B3 D4]h. | r | r | r | rq F#4 B4 ;"
          "G4q rh | E4q. F#4e rq | rh. | rq D3 [D4 F#4] | E4h F#4q | G4h. | [C#4 F#4]q [B3 E4] C#4 | D#4h." },

        { "ravel-prelude-tombeau", "Prélude (Le Tombeau de Couperin, début)", "Maurice Ravel (1875–1937)",
          G::Romantic, "E", Minor, { 12, 16 }, 92, A::block, "",
          "Un mouvement perpétuel sur cinq notes, à la manière des clavecinistes, avec des ornements joués sur le temps. D'après l'orchestration de Ravel.",
          "| Em7 | D9sus4 | Em7 | D9sus4 | Am9 Bm7 | Am11 Bm7 | Em9 B9sus4 | Em9 B9sus4 | Em9 A7 | B9 | B9 | B9 | B9 |",
          "A4s G4 D4 E4 G4 B4 A4 G4 D4 E4 G4 B4 | A4:1 B4 A4 G4s A4q A4:1 B4 A4 G4s A4q | A4s G4 D4 E4 G4 B4 A4 G4 D4 E4 G4 B4 |"
          "A4:1 B4 A4 G4s A4q A4:1 B4 A4 G4s A4q | C5s B4 C5 A4 B4 C5 D5 C5 D5 B4 D5 F#5 | E5 D5 E5 C5 D5 E5 F#5 E5 F#5 D5 F#5 A5 |"
          "F#5 G5 E5 D5 E5 B4 A4e B4 C#5 | F#5s G5 E5 D5 E5 B4 A4e B4 C#5 | F#5s G5 E5 D5 E5 B4 B4 D5 A4 A4 B4 E4 |"
          "F#4:1 G4 F#4st E4 F#4q F#4:1 G4 F#4st E4 F#4q | F#4s E4 B3 C#4 E4 A4 F#4 E4 B3 C#4 E4 A4 |"
          "F#4:1 G4 F#4st E4 F#4e r F#4:1 G4 F#4st E4 F#4e. rs | F#4 E4 B3 C#4 E4 A4 F#4 E4 B3 C#4 E4 A4",
          "E4e. r E4q. | D4s rq rs D4 rq rs | E4q. E4 | D4s rq rs D4 rq rs | A4e. r B4q. | A4 B4 | D5e. r B3s rq rs | D5e. r B3s rq rs |"
          "D5 rh re. | B3s rq rs B3 rq rs | B3e. r B3 r | B3s rq rs B3 rq rs | B3e. r B3 r",
          "rh. | rs C4 G3 A3 C4 E4 r C4 G3 A3 C4 E4 | rh. | rs C4 G3 A3 C4 E4 r C4 G3 A3 C4 E4 | G4q. F#4 | G4 D4 | E4 rs C#4 E4 F#4 A4 B4 |"
          "re. G4 F#4q. | E4 D4e. C#4 | E4s [A3 C#4 D#4] D#4e. C#4s D#4e. re C#4s | rh. | D#4e. re C#4s D#4e. re C#4s | rh. ;"
          "rh. | r | r | r | r | r | re. G4 F#4q. | E4 rs C#4 E4 F#4 A4 B4 | re. G4q. F#4e. | - rh rs | rh. | r | r ;"
          "rh. | r | r | r | r | r | r | r | r | D#4e. r E4s r D#4e. rs | D#4e. r D#4 r | E4s r D#4e. rs E4 r D#4e. rs | D#4e. r D#4 r ;"
          "rh. | r | r | r | r | r | r | r | r | re E3s F#3 A3 re [A3 C#4 D#4]s E3 F#3 A3 r | rh. |"
          "rs [A3 C#4] E3 F#3 A3 re [A3 C#4]s E3 F#3 A3 r | rh." },

        { "ravel-quartet", "Quatuor à cordes (premier thème)", "Maurice Ravel (1875–1937)",
          G::Romantic, "F", Major, { 4, 4 }, 120, A::block, "",
          "Les quatre voix montent ensemble : les accords glissent en parallèle et la couleur modale remplace les cadences.",
          "| F C7/G Am7 Bb | C7 Bb/D Em7b5 Bbmaj7/F | Gm7 Am7 Gm7/Bb C7 | Bbmaj7/D C7/E Bbmaj7/F C7/E |"
          " Db/Eb Eb Dbmaj7 Eb7/Db | Dbmaj7/C Eb7/Bb Bbm7/Ab Bbm7/F | Bb9/F Fm7/Eb Fm7/C Fm7/Ab | Bb7/Ab Ab Gm / |",
          "A4q G4e A4 E4q D4 | A4e F4 C5 E5 D5h | F5q E5e A5 G5q F5e E5 | D5 A5 C6h. | Eb6q Bb5e Eb6 F5q Eb5 | Ab5e Db5 Db5 F5 Bb4q Ab4 |"
          "Ab4e C5 F4q Ab4e C5 F4q | -e D4 Eb4 F4 G4q r",
          "F2q G2 A2 Bb2 | C3 D3 E3 F3 | G3 A3 Bb3 C4 | D4 E4 F4 E4 | Eb4h Db4 | C4q Bb3 Ab3 F3 | - Eb3 C3 Ab2 | Ab2h G2",
          "A3q Bb3 [G3 C4] F3 | E4 F4 G4 A4 | Bb4 C5 [F4 D5] [Bb4 E5] | F5 G5 D5e A5 G5q | F5 rh. | r Bb3q | - [Ab3 C4] [F3 Eb4] [Eb3 C4] |"
          "[D3 Bb3] [C3 Ab3] D3 G3 ;"
          "C3h r | Bb3w | D4h r | Bb4w | Db5e Ab4 [G4 Eb5]q [Ab4 C5] [G4 Bb4] | [F4 Ab4] [Eb4 G4] [Db4 F4] Db4 | D4 rh. | rh Bb3" },

        { "ravel-habanera", "Vocalise-étude en forme de habanera (début)", "Maurice Ravel (1875–1937)",
          G::Romantic, "F", Minor, { 2, 4 }, 40, A::block, "",
          "Le rythme de habanera ne quitte jamais la même note, do, pendant que les harmonies changent au-dessus.",
          "| C7 | C7 | C9 Ab13/C | C9 Ab13/C | C9 C7 | C7 | Ab7/C | Ab7/C |"
          " Ab7/C | Ab7/C | Ab7/C | Ab7/C | C9 Ab13/C | C9 Ab13/C | C9 C7 | C7 |",
          "rh | r | r | r | r | r | Eb5st F5:1 Eb5q Eb5:1 F5st Eb5e | -q. Ab4st Bb4:1 C5 D5st | Eb5 F5:1 Eb5q -s D5st Eb5 D5 |"
          "C5 D5 C5 Bb4 C5 Bb4 Ab4 Bb4 Ab4 Gb4 Ab4 Gb4 | Eb4et F4 Gb4 Bb4e Ab4 | Eb4et F4 Gb4 Bb4e Ab4s Bb4:1 r Ab4 | C4h | r | r | r",
          "C4e. rq rs | C4e. rq rs | C4e. rq rs | C4e. rq rs | C4e. rq rs | C4e. rq rs | C4e. rq rs | C4e. rq rs | C4e. rq rs | C4e. rq rs |"
          "C4e. rq rs | C4e. rq rs | re. C4s rq | re. C4s rq | re. C4s rq | re. C4s rq",
          "re. C5s C6e C5 | re. C5s C6e C5 | [Bb4 D5 G5]et [C5 E5 Ab5] [Bb4 D5 G5] [Ab4 C5 F5 C6]e r |"
          "[Bb4 D5 G5]et [C5 E5 Ab5] [Bb4 D5 G5] [Ab4 C5 F5 C6]e r | [Bb4 D5 G5]et r:5 C5s C6e r | rq C6e r | re. C5s C6e C5 | re. C5s C6e r |"
          "rq [C5 Gb5 Ab5 C6] | r C6e r | rh | r | r | r | r | [C6 C7]q r ;"
          "rh | r | re. C5s re [Gb4 Bb4 C5 Eb5] | re. C5s re [Gb4 Bb4 C5 Eb5] | ret [E4 G4 C5] r:10 C5e | re. C5s re C5 | [Gb4 Ab4 C5]h |"
          "r:14 D5st Bb4 re | re. [Gb4 Ab4]s rq | rh | rq Gb4e [Eb4 C5] | rq Gb4e [Eb4 C5] | rh | r | rq. C4e | rq. C4e ;"
          "rh | r | r | r | r | r | r | rq rs C5st r:1 C5e | rq. C5e | re. C5s re C5 | re. C5 re | re. C5 re |"
          "[G4 Bb4 D5 G5 D6 G6]et [Ab4 C5 E5 Ab5 E6 Ab6] [G4 Bb4 D5 G5 D6 G6] [F4 Ab4 C5 F5 C6 F6]e [C4 Eb4 Gb4 Bb4 Eb5 Bb5 Eb6] |"
          "[G4 Bb4 D5 G5 D6 G6]et [Ab4 C5 E5 Ab5 E6 Ab6] [G4 Bb4 D5 G5 D6 G6] [F4 Ab4 C5 F5 C6 F6]e [C4 Eb4 Gb4 Bb4 Eb5 Bb5 Eb6] |"
          "[G4 Bb4 D5 G5 D6 G6]et [E4 C5 G5 C6] r C5e r | rq C5e r" },

        { "ravel-bolero", "Boléro (premier thème)", "Maurice Ravel (1875–1937)",
          G::Romantic, "C", Major, { 3, 4 }, 72, A::block, "Boléro",
          "Une seule harmonie, une caisse claire obstinée et une longue mélodie qui ne reprend jamais son souffle au même endroit.",
          "| C | C | C | C | C | C | C | C | C | C | C | C | C | C | C | C | C | C | C | C |",
          "rh. | r | C5q. B4s C5 D5 C5 B4 A4 | C5e C5s A4 C5q. B4s C5 | A4 G4 E4 F4 G4h | -s F4 E4 D4 E4 F4 G4 A4 G4q |"
          "- -s A4 B4 A4 G4 F4 E4 D4 | E4 D4 C4q C4s D4 E4e F4 | D4q G4h | - -e r | D5q. -s C5 B4 A4 B4 C5 | D5 C5 B4e. C5s B4 A4 C5 B4 A4 F4 |"
          "-e F4s F4 F4 r A4 r C5 A4 B4 G4 | F4e F4s F4 F4 r A4 r B4 G4 A4 F4 | D4e D4s C4 D4q. D4s D4 | D4 r F4 r A4 F4 G4 E4 D4e D4s C4 |"
          "D4q. D4s C4 D4e E4s F4 | G4h -s F4 E4 D4 | C4q rh | rh.",
          "C3q G3 G2 | C3 G3 G2e G2 | C3q G3 G2 | C3 G3 G2e G2 | C3q G3 G2 | C3 G3 G2e G2 | C3q G3 G2 | C3 G3 G2e G2 | C3q G3 G2 | C3 G3 G2e G2 |"
          "C3q G3 G2 | C3 G3 G2e G2 | C3q G3 G2 | C3 G3 G2e G2 | C3q G3 G2 | C3 G3 G2e G2 | C3q G3 G2 | C3 G3 G2e G2 | C3q G3 G2 | C3 G3 G2e G2",
          "G3q G4 G3 | G3 G4 G3e G3 | G3q G4 G3 | G3 G4 G3e G3 | G3q r G3 | G3 G4 G3e G3 | G3q G4 G3 | G3 G4 G3e G3 | G3q r G3 | G3 G4 G3e G3 |"
          "G3q G4 G3 | G3 G4 G3e G3 | G3q G4 G3 | G3 G4 G3e G3 | G3q G4 G3 | G3 G4 G3e G3 | G3q G4 G3 | G3 G4 G3e G3 | G3q G4 G3 | G3 G4 G3e G3" },

        // ---- Ragtime ----------------------------------------------------------

        { "joplin-maple-leaf-rag", "Maple Leaf Rag (premier thème)", "Scott Joplin (1868–1917)",
          G::Ragtime, "Ab", Major, { 2, 4 }, 84, A::block, "",
          "La main droite, syncopée, joue par groupes de trois doubles croches contre une basse régulière.",
          "| Ab | Eb7/Bb | Ab | Eb7/Bb | Fb Eb | Fb Eb | Abm | Abm | Ddim7 | Ab/Eb | Fb Ab/Eb | Ab/Eb Eb7 Ab / | Ddim7 | Ab/Eb | Fb Ab/Eb | Ab/Eb Eb7 Ab / |",
          "rs Ab4 Eb5 Ab4 C5 Eb5e G4s | Eb5 G4 Bb4 Eb5q -s | r Ab4 Eb5 Ab4 C5 Eb5e G4s | Eb5 G4 Bb4 Eb5e. rs Eb5 | r Ab4 Cb5 Fb5 r Eb5 r Eb5 |"
          "r Ab4 Cb5 Fb5 r Eb5 re | rh | rs Ab4 Cb5 Ab5 r Ab5 Cb6 Ab6 | Ab6e Ab6 Ab6 Ab6s Ab6 | - Eb6 F6 C6 Eb6 F6e Ab5s | - Bb5 Cb6 Ab5 Bb5 C6e Ab5s |"
          "C6 Ab5 Bb5e Ab5 rs Ab5 | -e Ab5 Ab5 Ab5s Ab5 | - Eb5 F5 C5 Eb5 F5e Ab4s | - Bb4 Cb5 Ab4 Bb4 C5e Ab4s | C5 Ab4 Bb4e Ab4 r",
          "Ab2e Eb3 Eb3 A2 | Bb2 Eb3 Eb3 Eb2 | Ab2 Eb3 Eb3 A2 | Bb2 Eb3 Eb3 Eb2 | Fb2q Eb2e Eb2 | Fb2q Eb2e r | Ab1s Ab2 Cb3 Ab3 Ab2 Ab3 Cb4 Ab4 |"
          "Ab3e r Ab4 r | D4 D4 D4 D4 | Eb4 Eb4 Eb4 Eb4 | Fb4 Fb4 Eb4 Eb4 | Eb4 Eb4 Ab4 r | D3 D3 D3 D3 | Eb3 Eb3 Eb3 Eb3 | Fb3 Fb3 Eb3 Eb3 |"
          "Eb3 Eb3 Ab3 Eb2",
          "Ab3e Eb4s re Eb4 rs | Eb4 re Eb4q -s | re Eb4s re Eb4 rs | Eb4 re Eb4e. rs Eb4 | re. Fb4s r Eb4 r Eb4 | re. Fb4s r Eb4 re | rh | r |"
          "[F4 Ab4 Cb5 Ab5]e [F4 Ab4 Cb5 Ab5] [F4 Ab4 Cb5 Ab5] Ab5s Ab5 | - rq Ab5e Fb5s | - r Fb5 re Eb5 rs | Eb5 re. [C5 Eb5]e r |"
          "[F3 Ab3 Cb4] [F3 Ab3 Cb4 Ab4] [F3 Ab3 Cb4 Ab4] [F3 Ab3 Cb4] | [Ab3 C4] [Ab3 C4] [Ab3 C4] [Ab3 C4] | [Ab3 Cb4] [Ab3 Cb4] [Ab3 C4] [Ab3 C4] |"
          "[Ab3 C4] [G3 Db4 Eb4] r Eb3 ;"
          "re [Ab3 C4] [Ab3 C4] A3 | Bb3 [G3 Db4] [G3 Db4] Eb3 | Ab3 [Ab3 C4] [Ab3 C4] A3 | Bb3 [G3 Db4] [G3 Db4] Eb3 | Fb3q Eb3e Eb3 |"
          "Fb3q Eb3e r | rh | r | rq. [F4 Ab4 Cb5]e | [Ab4 C5] [Ab4 C5] [Ab4 C5] [Ab4 C5] | [Ab4 Cb5] [Ab4 Cb5] [Ab4 C5] [Ab4 C5] |"
          "[Ab4 C5] [G4 Db5 Eb5] re. Ab4s | -e rq Ab4s Ab4 | - r Ab4 re Ab4 Fb4s | - r Fb4 re Eb4 rs | Eb4 re. [C4 Eb4]e r" },

        { "joplin-entertainer", "The Entertainer (premier thème)", "Scott Joplin (1868–1917)",
          G::Ragtime, "C", Major, { 2, 4 }, 72, A::block, "",
          "Questions dans le grave, réponses dans l'aigu ; à la fin, IV puis iv mineur ramènent à la tonique.",
          "| C | C C7 | F C/E | C/G G7 | C | C C7 | F C/E | D7 | G | C C7 | F C/E | C/G G7 | C | C C7/Bb | F/A Fm/Ab | C/G G7 | C |",
          "rq. D4s D#4 | E4 C5e E4s C5e E4s C5 | -q -s C6 D6 D#6 | E6 C6 D6 E6e B5s D6e | C6q. D4s D#4 | E4 C5e E4s C5e E4s C5 | -q. A5s G5 |"
          "F#5 A5 C6 E6e D6s C6 A5 | D6q. D4s D#4 | E4 C5e E4s C5e E4s C5 | -q -s C6 D6 D#6 | E6 C6 D6 E6e B5s D6e | C6q. C6s D6 |"
          "E6 C6 D6 E6e C6s D6 C6 | E6 C6 D6 E6e C6s D6 C6 | E6 C6 D6 E6e B5s D6e | C6q. re",
          "rq. G3e | C3 E3 G2 G3 | F2 A3 E2 G3 | G2 E3 G2 F3 | C3 E3 E3 G3 | C3 E3 G2 G3 | F2 A3 E2 D#2 | D2 D3 D3 F#3 | G3 G2 A2 B2 |"
          "C3 E3 G2 G3 | F2 A3 E2 G3 | G2 E3 G2 F3 | C3 E3 G3 r | C3 G3 Bb2 G3 | A2 A3 Ab2 Ab3 | G2 G3 G2 G3 | C3 G2 A2 r",
          "rq. B3e | r [G3 C4] G3 [Bb3 C4] | F3 C4 E3 C4 | r [G3 C4] rq | re [G3 C4] [G3 C4] B3 | r [G3 C4] G3 [Bb3 C4] | F3 C4 E3 D#3 |"
          "D3 [F#3 A3 C4] r [A3 C4] | B3 G3 A3 B3 | r [G3 C4] G3 [Bb3 C4] | F3 C4 E3 C4 | r [G3 C4] rq | re [G3 C4] [C4 E4] r |"
          "C4 [C4 E4] Bb3 [C4 E4] | A3 [C4 F4] Ab3 [C4 F4] | G3 [C4 E4] rq | [G3 C4]e G3 A3 r ;"
          "rh | r | rq rs [C5 E5] [D5 F5] [D#5 F#5] | [E5 G5] [C5 E5] [D5 F5] [E5 G5]e [B4 D5]s [G3 B3 D5 F5]e | [C5 E5]q. re | rh |"
          "rq. [A4 C5]s [G4 C5] | [F#4 C5] A4 C5 E5e D5s C5 A4 | [D5 F5]q. re | rh | rq rs [C5 E5] [D5 F5] [D#5 F#5] |"
          "[E5 G5] [C5 E5] [D5 F5] [E5 G5]e [B4 D5]s [G3 B3 D5 F5]e | [C5 E5]q. C5s D5 | E5 C5 D5 E5e C5s D5 C5 | E5 C5 D5 E5e C5s D5 C5 |"
          "[E5 G5] [C5 E5] [D5 F5] [E5 G5]e [B4 D5]s [B3 D5 F5]e | [C5 E5]q. re" },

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
    /** Ticks of "q.", "et", "s", ":1"...; 0 when it is not a value. */
    int valueTicks (std::string_view value) noexcept
    {
        if (value.empty())
            return 0;
        int ticks = 0;
        if (value.front() == ':')
        {
            for (const char c : value.substr (1))
            {
                if (std::isdigit (static_cast<unsigned char> (c)) == 0 || ticks > 99)
                    return 0;
                ticks = 10 * ticks + (c - '0');
            }
            return ticks;
        }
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
    std::size_t readNote (std::string_view token, SpelledNote& note)
    {
        if (token.empty() || token.front() < 'A' || token.front() > 'G')
            return 0;
        note.pitch = { letterAt (token.front() - 'C'), 0 };
        std::size_t i = 1;
        for (; i < token.size() && i < 3 && (token[i] == '#' || token[i] == 'b'); ++i)
            note.pitch.alter += token[i] == '#' ? 1 : -1;
        if (i >= token.size() || std::isdigit (static_cast<unsigned char> (token[i])) == 0)
            return 0;
        note.octave = token[i] - '0'; // Cb5 is the B under C5
        return i + 1;
    }

    /** Reads "Bb4" or "[E4,G4,C5]" at the start of `token`, in the same way. */
    std::size_t readNotes (std::string_view token, std::vector<SpelledNote>& notes)
    {
        const bool group = token.front() == '[';
        std::size_t i = group ? 1 : 0;
        do
        {
            while (group && i < token.size() && token[i] == ',')
                ++i;
            SpelledNote note;
            const auto read = readNote (token.substr (std::min (i, token.size())), note);
            if (read == 0)
            {
                notes.clear();
                return 0;
            }
            notes.push_back (note);
            i += read;
        }
        while (group && i < token.size() && token[i] != ']');
        if (group && i >= token.size())
            notes.clear(); // never closed
        return notes.empty() ? 0 : i + (group ? 1 : 0);
    }
} // namespace

int libraryNoteIn (const SpelledNote& note, int divisions) noexcept
{
    const int octave = note.octave + 1;
    for (int l = 0; l < kNumLetters; ++l)
        if (noteIn ({ { letterAt (l), 0 }, note.octave }, divisions) != octave * divisions + edo::fromSemitones (naturalPitchClass (letterAt (l)), divisions))
            return note.midi() / kDefaultDivisions * divisions + edo::fromSemitones (mod12 (note.midi()), divisions);
    return noteIn (note, divisions);
}

LibraryLine parseLibraryLine (std::string_view text, const TimeSignature& meter)
{
    LibraryLine line;
    std::string spaced;
    bool inGroup = false; // a group is a single token: "[E4,G4,C5]q"
    for (const char c : text)
    {
        inGroup = c == '[' || (inGroup && c != ']');
        if (c == '|')
            spaced += " | ";
        else
            spaced += inGroup && c == ' ' ? ',' : c;
    }

    std::istringstream tokens (spaced);
    std::string token;
    int ticks = kTicksPerQuarter, bar = 1, barStart = 0;
    std::size_t struck = 0; // notes of the last group, that a tie goes on with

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
        std::vector<SpelledNote> notes;
        const std::size_t read = rest || tie ? 1 : readNotes (token, notes);
        auto value = std::string_view (token).substr (read);
        auto gesture = ChordGesture::together;
        if (! value.empty() && ! rest && ! tie && (value.back() == '~' || value.back() == '%'))
        {
            gesture = value.back() == '~' ? ChordGesture::rolled : ChordGesture::tremolo;
            value.remove_suffix (1);
        }
        const int newTicks = value.empty() ? ticks : valueTicks (value);
        if (read == 0 || newTicks == 0 || (tie && struck == 0))
        {
            line.errors.push_back ("bar " + std::to_string (bar) + ": " + token);
            continue;
        }

        ticks = newTicks;
        if (tie)
            for (auto n = line.notes.end() - static_cast<std::ptrdiff_t> (struck); n != line.notes.end(); ++n)
                n->length += ticks;
        else
            struck = notes.size();
        for (const auto& note : notes)
            line.notes.push_back ({ note.midi(), line.ticks, ticks, gesture, note });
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

LibraryLine libraryTexture (const LibraryPiece& piece)
{
    LibraryLine all;
    if (piece.texture == "-")
        return all;
    std::istringstream lines (piece.texture);
    for (std::string text; std::getline (lines, text, ';');)
    {
        auto line = parseLibraryLine (text, piece.meter);
        if (all.ticks != 0 && line.ticks != all.ticks)
            all.errors.push_back (std::to_string (line.ticks) + " ticks instead of " + std::to_string (all.ticks));
        all.ticks = std::max (all.ticks, line.ticks);
        all.notes.insert (all.notes.end(), line.notes.begin(), line.notes.end());
        all.errors.insert (all.errors.end(), line.errors.begin(), line.errors.end());
    }
    std::stable_sort (all.notes.begin(), all.notes.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    return all;
}

std::vector<LibraryVoicing> libraryVoicings (const LibraryPiece& piece)
{
    std::vector<LibraryVoicing> voicings;
    if (piece.texture.empty())
        return voicings;

    const auto texture = libraryTexture (piece).notes;
    int start = 0;
    for (const auto& chord : libraryChords (piece).chords)
    {
        const int end = start + chord.ticks;
        LibraryVoicing v;
        for (const auto& n : texture)
            if (n.start < end && n.end() > start)
                v.written.push_back (n.written);
        std::stable_sort (v.written.begin(), v.written.end(), [] (const auto& a, const auto& b) { return a.midi() < b.midi(); });
        v.written.erase (std::unique (v.written.begin(), v.written.end(), [] (const auto& a, const auto& b) { return a.midi() == b.midi(); }), v.written.end());
        for (const auto& n : v.written)
            v.notes.push_back (n.midi());

        for (const auto& n : texture)
        {
            if (n.start < start || n.start >= end)
                continue;
            const auto index = std::lower_bound (v.notes.begin(), v.notes.end(), n.note) - v.notes.begin();
            const auto bit = std::uint32_t { 1 } << index;
            const auto same = std::find_if (v.strokes.begin(), v.strokes.end(),
                                            [&] (const ChordStroke& s) { return s.start == n.start - start && s.length == n.length && s.gesture == n.gesture; });
            if (same != v.strokes.end())
                same->notes |= bit;
            else
                v.strokes.push_back ({ n.start - start, n.length, bit, n.gesture });
        }
        voicings.push_back (std::move (v));
        start = end;
    }
    return voicings;
}

} // namespace mbox::theory
