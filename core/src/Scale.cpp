#include "mbox/theory/Scale.h"
#include "mbox/i18n/Translation.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <deque>
#include <string>

namespace mbox::theory
{

namespace
{
    /** Generated modes are labelled "<parent>, mode <number>" (see scales::modeOf): the two parts, or nothing. */
    struct ModeLabel
    {
        std::string_view parent, number;
    };

    std::optional<ModeLabel> modeLabel (const ScaleType& type) noexcept
    {
        constexpr std::string_view separator = ", mode ";
        const auto at = type.label.rfind (separator);
        if (at == std::string_view::npos)
            return std::nullopt;
        return ModeLabel { type.label.substr (0, at), type.label.substr (at + separator.size()) };
    }
} // namespace

std::string ScaleType::displayName() const
{
    if (const auto mode = modeLabel (*this))
        return trf ("{0}, mode {1}", tr (mode->parent), mode->number);
    return tr (label.empty() ? name : label);
}

std::string ScaleType::displayDescription() const
{
    if (const auto mode = modeLabel (*this))
        return trf ("Mode {0} de la gamme {1} : les mêmes notes, lues à partir de son degré {2}.", mode->number, tr (mode->parent), mode->number);
    return tr (description);
}

namespace scales
{
    namespace
    {
        constexpr std::array kMajor          { 0, 2, 4, 5, 7, 9, 11 };
        constexpr std::array kNaturalMinor   { 0, 2, 3, 5, 7, 8, 10 };
        constexpr std::array kHarmonicMinor  { 0, 2, 3, 5, 7, 8, 11 };
        constexpr std::array kMelodicMinor   { 0, 2, 3, 5, 7, 9, 11 };
        constexpr std::array kDorian         { 0, 2, 3, 5, 7, 9, 10 };
        constexpr std::array kPhrygian       { 0, 1, 3, 5, 7, 8, 10 };
        constexpr std::array kLydian         { 0, 2, 4, 6, 7, 9, 11 };
        constexpr std::array kMixolydian     { 0, 2, 4, 5, 7, 9, 10 };
        constexpr std::array kLocrian        { 0, 1, 3, 5, 6, 8, 10 };
        constexpr std::array kMajorPent      { 0, 2, 4, 7, 9 };
        constexpr std::array kMinorPent      { 0, 3, 5, 7, 10 };
        constexpr std::array kBlues          { 0, 3, 5, 6, 7, 10 };
        constexpr std::array kChromatic      { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };

        constexpr std::array kDorianFlat2     { 0, 1, 3, 5, 7, 9, 10 };
        constexpr std::array kLydianAugmented { 0, 2, 4, 6, 8, 9, 11 };
        constexpr std::array kLydianDominant  { 0, 2, 4, 6, 7, 9, 10 };
        constexpr std::array kMixolydianFlat6 { 0, 2, 4, 5, 7, 8, 10 };
        constexpr std::array kLocrianNat2     { 0, 2, 3, 5, 6, 8, 10 };
        constexpr std::array kAltered         { 0, 1, 3, 4, 6, 8, 10 };

        constexpr std::array kLocrianNat6     { 0, 1, 3, 5, 6, 9, 10 };
        constexpr std::array kIonianAugmented { 0, 2, 4, 5, 8, 9, 11 };
        constexpr std::array kDorianSharp4    { 0, 2, 3, 6, 7, 9, 10 };
        constexpr std::array kPhrygianDom     { 0, 1, 4, 5, 7, 8, 10 };
        constexpr std::array kLydianSharp2    { 0, 3, 4, 6, 7, 9, 11 };
        constexpr std::array kSuperLocrian    { 0, 1, 3, 4, 6, 8, 9 };

        constexpr std::array kHarmonicMajor   { 0, 2, 4, 5, 7, 8, 11 };
        constexpr std::array kDoubleHarmonic  { 0, 1, 4, 5, 7, 8, 11 };
        constexpr std::array kHungarianMinor  { 0, 2, 3, 6, 7, 8, 11 };
        constexpr std::array kNeapolitanMinor { 0, 1, 3, 5, 7, 8, 11 };
        constexpr std::array kNeapolitanMajor { 0, 1, 3, 5, 7, 9, 11 };

        constexpr std::array kMajorBlues      { 0, 2, 3, 4, 7, 9 };
        constexpr std::array kSuspendedPent   { 0, 2, 5, 7, 10 };
        constexpr std::array kHirajoshi       { 0, 2, 3, 7, 8 };
        constexpr std::array kInSen           { 0, 1, 5, 7, 10 };

        constexpr std::array kWholeTone       { 0, 2, 4, 6, 8, 10 };
        constexpr std::array kDimHalfWhole    { 0, 1, 3, 4, 6, 7, 9, 10 };
        constexpr std::array kDimWholeHalf    { 0, 2, 3, 5, 6, 8, 9, 11 };
        constexpr std::array kAugmented       { 0, 3, 4, 7, 8, 11 };

        // Quarter tones (24-TET): 7 = neutral third, 3 = three-quarter tone...
        constexpr std::array kRast            { 0, 4, 7, 10, 14, 18, 21 };
        constexpr std::array kBayati          { 0, 3, 6, 10, 14, 16, 20 };
        constexpr std::array kSaba            { 0, 3, 6, 8, 14, 16, 20 };
        constexpr std::array kSikah           { 0, 3, 7, 10, 14, 17, 21 };

        // 19-TET (steps of 63.2 cents). Fifth = 11, major third = 6, minor third = 5.
        constexpr std::array kMeantone12_19   { 0, 1, 3, 5, 6, 8, 9, 11, 12, 14, 16, 17 }; // Eb..G# on the chain of fifths
        constexpr std::array kKleismic19      { 0, 1, 5, 6, 10, 11, 15 };                  // generator 5 (minor third)
        constexpr std::array kSensi19         { 0, 2, 4, 7, 9, 11, 14, 16 };               // generator 7 (supermajor third)
        constexpr std::array kNegri19         { 0, 3, 5, 7, 9, 11, 13, 15, 17 };           // generator 2
        constexpr std::array kSemaphore19     { 0, 1, 4, 5, 8, 11, 12, 15, 16 };           // generator 4 (semi-fourth)
        constexpr std::array kMagic19         { 0, 4, 5, 6, 10, 11, 12, 16, 17, 18 };      // generator 6 (major third)
        constexpr std::array kGodzilla19      { 0, 3, 7, 11, 15 };                         // generator 4, 5 notes

        // 31-TET (steps of 38.7 cents). Fifth = 18, major third = 10, neutral third = 9, harmonic seventh = 25.
        constexpr std::array kMohajira31      { 0, 5, 9, 14, 18, 23, 27 };                 // generator 9 (neutral third)
        constexpr std::array kOrwell31        { 0, 4, 7, 11, 14, 18, 21, 25, 28 };         // generator 7 (7/6)
        constexpr std::array kMiracle31       { 0, 3, 6, 9, 12, 15, 18, 21, 24, 27 };      // generator 3 (secor, 16/15)
        constexpr std::array kHarmonic31      { 0, 5, 10, 14, 18, 22, 25, 28 };            // harmonics 8..15
        constexpr std::array kSubminor31      { 0, 5, 7, 13, 18, 20, 25 };                 // 9/8 7/6 4/3 3/2 14/9 7/4
    } // namespace

    const ScaleType major           { "Major",            kMajor,         12, "Majeur (ionien)",  "major-modes",
                                      "Mode I du majeur. Le plus stable : triton entre 4 et 7, sensible qui monte vers la tonique." };
    const ScaleType dorian          { "Dorian",           kDorian,        12, "Dorien",           "major-modes",
                                      "Mineur à sixte majeure (6 caractéristique). Mineur lumineux du jazz modal, du funk et de la musique celtique." };
    const ScaleType phrygian        { "Phrygian",         kPhrygian,      12, "Phrygien",         "major-modes",
                                      "Mineur à seconde mineure (b2 caractéristique). Couleur sombre et espagnole, très utilisé en metal." };
    const ScaleType lydian          { "Lydian",           kLydian,        12, "Lydien",           "major-modes",
                                      "Majeur à quarte augmentée (#4 caractéristique). Le plus lumineux des modes, son « flottant » des musiques de film." };
    const ScaleType mixolydian      { "Mixolydian",       kMixolydian,    12, "Mixolydien",       "major-modes",
                                      "Majeur à septième mineure (b7 caractéristique). Le mode du blues-rock et des accords de dominante." };
    const ScaleType naturalMinor    { "Natural Minor",    kNaturalMinor,  12, "Mineur naturel (éolien)", "major-modes",
                                      "Mode VI du majeur : le relatif mineur, sans sensible." };
    const ScaleType locrian         { "Locrian",          kLocrian,       12, "Locrien",          "major-modes",
                                      "Quinte diminuée (b5) : la tonique porte un accord diminué. Le plus sombre et le plus instable des modes." };

    const ScaleType melodicMinor    { "Melodic Minor",    kMelodicMinor,  12, "Mineur mélodique", "melodic-minor",
                                      "Mineur à 6 et 7 majeures (forme ascendante). Le « mineur jazz », parent des modes ci-dessous." };
    const ScaleType dorianFlat2     { "Dorian b2",        kDorianFlat2,   12, "Dorien b2",        "melodic-minor",
                                      "Mode II du mineur mélodique : phrygien à sixte majeure." };
    const ScaleType lydianAugmented { "Lydian Augmented", kLydianAugmented, 12, "Lydien augmenté", "melodic-minor",
                                      "Mode III du mineur mélodique : lydien à quinte augmentée, pour les accords maj7(#5)." };
    const ScaleType lydianDominant  { "Lydian Dominant",  kLydianDominant, 12, "Lydien dominant", "melodic-minor",
                                      "Mode IV du mineur mélodique : #4 et b7. Pour le 7(#11) ; proche de la série harmonique." };
    const ScaleType mixolydianFlat6 { "Mixolydian b6",    kMixolydianFlat6, 12, "Mixolydien b6",  "melodic-minor",
                                      "Mode V du mineur mélodique : majeur en bas, mineur en haut." };
    const ScaleType locrianNatural2 { "Locrian #2",       kLocrianNat2,   12, "Locrien #2",       "melodic-minor",
                                      "Mode VI du mineur mélodique : pour l'accord demi-diminué (m7b5) avec une neuvième juste." };
    const ScaleType altered         { "Altered",          kAltered,       12, "Altéré (super-locrien)", "melodic-minor",
                                      "Mode VII du mineur mélodique : toutes les tensions altérées (b9 #9 #11 b13) sur un accord de dominante." };

    const ScaleType harmonicMinor   { "Harmonic Minor",   kHarmonicMinor, 12, "Mineur harmonique", "harmonic-minor",
                                      "Mineur avec sensible (7 majeure) : seconde augmentée entre b6 et 7, accord V majeur." };
    const ScaleType locrianNatural6 { "Locrian n6",       kLocrianNat6,   12, "Locrien 6",        "harmonic-minor",
                                      "Mode II du mineur harmonique : locrien à sixte majeure." };
    const ScaleType ionianAugmented { "Ionian #5",        kIonianAugmented, 12, "Ionien augmenté", "harmonic-minor",
                                      "Mode III du mineur harmonique : majeur à quinte augmentée." };
    const ScaleType dorianSharp4    { "Dorian #4",        kDorianSharp4,  12, "Dorien #4 (roumain)", "harmonic-minor",
                                      "Mode IV du mineur harmonique : couleur des musiques d'Europe de l'Est et klezmer." };
    const ScaleType phrygianDominant{ "Phrygian Dominant", kPhrygianDom,  12, "Phrygien dominant (hijaz)", "harmonic-minor",
                                      "Mode V du mineur harmonique : b2 et tierce majeure. Le maqam hijaz, le flamenco, la dominante d'un mineur." };
    const ScaleType lydianSharp2    { "Lydian #2",        kLydianSharp2,  12, "Lydien #2",        "harmonic-minor",
                                      "Mode VI du mineur harmonique : seconde augmentée et quarte augmentée." };
    const ScaleType superLocrian    { "Super Locrian bb7", kSuperLocrian, 12, "Super-locrien bb7", "harmonic-minor",
                                      "Mode VII du mineur harmonique : la gamme de l'accord diminué (dim7) sur la sensible." };

    const ScaleType harmonicMajor   { "Harmonic Major",   kHarmonicMajor, 12, "Majeur harmonique", "other-heptatonic",
                                      "Majeur à sixte mineure : accord iv mineur dans une tonalité majeure." };
    const ScaleType doubleHarmonic  { "Double Harmonic",  kDoubleHarmonic, 12, "Double harmonique (byzantin)", "other-heptatonic",
                                      "Deux secondes augmentées (b2-3 et b6-7). Le maqam hijaz kar, très orientalisant." };
    const ScaleType hungarianMinor  { "Hungarian Minor",  kHungarianMinor, 12, "Mineur hongrois (tzigane)", "other-heptatonic",
                                      "Mineur harmonique à quarte augmentée : deux secondes augmentées." };
    const ScaleType neapolitanMinor { "Neapolitan Minor", kNeapolitanMinor, 12, "Napolitain mineur", "other-heptatonic",
                                      "Mineur harmonique à seconde mineure." };
    const ScaleType neapolitanMajor { "Neapolitan Major", kNeapolitanMajor, 12, "Napolitain majeur", "other-heptatonic",
                                      "Mineur mélodique à seconde mineure." };

    const ScaleType majorPentatonic { "Major Pentatonic", kMajorPent,     12, "Pentatonique majeure", "pentatonic",
                                      "Le majeur sans ses demi-tons (sans 4 ni 7) : aucune note ne « frotte »." };
    const ScaleType minorPentatonic { "Minor Pentatonic", kMinorPent,     12, "Pentatonique mineure", "pentatonic",
                                      "Le mineur sans 2 ni b6 : la base du blues et du rock." };
    const ScaleType suspendedPentatonic { "Suspended Pentatonic", kSuspendedPent, 12, "Pentatonique suspendue", "pentatonic",
                                      "Ni tierce majeure ni mineure : mode II de la pentatonique, ambiguë et ouverte." };
    const ScaleType hirajoshi       { "Hirajoshi",        kHirajoshi,     12, "Hirajoshi", "pentatonic",
                                      "Pentatonique japonaise à demi-tons (2-b3 et 5-b6)." };
    const ScaleType inSen           { "In Sen",           kInSen,         12, "In sen", "pentatonic",
                                      "Pentatonique japonaise sombre, b2 et b7, sans tierce." };
    const ScaleType blues           { "Blues",            kBlues,         12, "Blues (mineur)", "pentatonic",
                                      "Pentatonique mineure plus la « blue note » b5." };
    const ScaleType majorBlues      { "Major Blues",      kMajorBlues,    12, "Blues majeur", "pentatonic",
                                      "Pentatonique majeure plus la blue note b3, qui glisse vers la tierce majeure." };

    const ScaleType wholeTone       { "Whole Tone",       kWholeTone,     12, "Par tons", "symmetric",
                                      "Six tons égaux : aucun centre tonal, que des accords augmentés. Debussy." };
    const ScaleType diminishedHalfWhole { "Diminished (half-whole)", kDimHalfWhole, 12, "Diminuée demi-ton/ton", "symmetric",
                                      "Octatonique : alterne demi-ton et ton. Pour une dominante 7(b9) ; trois transpositions seulement." };
    const ScaleType diminishedWholeHalf { "Diminished (whole-half)", kDimWholeHalf, 12, "Diminuée ton/demi-ton", "symmetric",
                                      "Octatonique : alterne ton et demi-ton. La gamme de l'accord dim7." };
    const ScaleType augmentedScale  { "Augmented",        kAugmented,     12, "Augmentée", "symmetric",
                                      "Deux accords augmentés imbriqués : alterne tierce mineure et demi-ton." };
    const ScaleType chromatic       { "Chromatic",        kChromatic,     12, "Chromatique", "symmetric",
                                      "Toutes les notes de la division." };

    const ScaleType rast            { "Rast",             kRast,          24, "Rast", "maqam",
                                      "Maqam fondamental : tierce et septième neutres (entre majeures et mineures). Joli en 24, 31 et 17-TET." };
    const ScaleType bayati          { "Bayati",           kBayati,        24, "Bayati", "maqam",
                                      "Seconde neutre (trois quarts de ton) puis tierce mineure : le maqam le plus joué au Moyen-Orient." };
    const ScaleType saba            { "Saba",             kSaba,          24, "Saba", "maqam",
                                      "Bayati avec une quarte diminuée : maqam de la tristesse." };
    const ScaleType sikah           { "Sikah",            kSikah,         24, "Sikah", "maqam",
                                      "Commence sur une note à trois quarts de ton : tierce neutre, tonique « entre deux notes »." };

    const ScaleType meantone12in19  { "Meantone 12 (19-TET)", kMeantone12_19, 19, "Mésotonique 12 notes", "edo19",
                                      "Le clavier à 12 touches tiré du 19-TET (de mib à sol#) : tierces presque pures, do# et réb distincts." };
    const ScaleType kleismic19      { "Kleismic (19-TET)", kKleismic19,   19, "Kleismique [7]", "edo19",
                                      "Chaîne de tierces mineures (5 pas, quasi 6/5 pur) : accords majeurs et mineurs très purs, mais sans quinte entre la plupart des degrés." };
    const ScaleType sensi19         { "Sensi (19-TET)",   kSensi19,       19, "Sensi [8]", "edo19",
                                      "Chaîne de tierces sur-majeures (7 pas, 442 cents). Huit notes inouïes en 12-TET." };
    const ScaleType negri19         { "Negri (19-TET)",   kNegri19,       19, "Négri [9]", "edo19",
                                      "Pas de 2 (126 cents, un peu plus qu'un demi-ton) presque égaux : une échelle « presque chromatique » à 9 notes." };
    const ScaleType semaphore19     { "Semaphore (19-TET)", kSemaphore19, 19, "Sémaphore [9]", "edo19",
                                      "Chaîne de demi-quartes (4 pas, proche de 8/7) : alterne petits et grands pas." };
    const ScaleType magic19         { "Magic (19-TET)",   kMagic19,       19, "Magique [10]", "edo19",
                                      "Chaîne de tierces majeures pures (6 pas) : 5/4 empilées, quinte comprise." };
    const ScaleType godzilla19      { "Godzilla (19-TET)", kGodzilla19,   19, "Godzilla [5]", "edo19",
                                      "Pentatonique de demi-quartes : quatre pas presque égaux de 253 cents (~ 7/6 et 8/7)." };

    const ScaleType mohajira31      { "Mohajira (31-TET)", kMohajira31,   31, "Mohajira (diatonique neutre)", "edo31",
                                      "Chaîne de tierces neutres (9 pas) : une gamme à 7 notes proche du maqam rast, où toutes les tierces sont neutres ou presque." };
    const ScaleType orwell31        { "Orwell (31-TET)",  kOrwell31,      31, "Orwell [9]", "edo31",
                                      "Chaîne de tierces sous-mineures 7/6 (7 pas) : accords septimaux purs, couleur sombre et douce." };
    const ScaleType miracle31       { "Miracle (31-TET)", kMiracle31,     31, "Miracle [10]", "edo31",
                                      "Chaîne de « secors » (3 pas, ~ 16/15) : dix notes presque égales qui contiennent beaucoup d'accords purs jusqu'à la limite 11." };
    const ScaleType harmonic31      { "Harmonic 8-15 (31-TET)", kHarmonic31, 31, "Harmoniques 8 à 15", "edo31",
                                      "Les harmoniques 8 à 15 d'une fondamentale : tierce pure, onzième harmonique (11/8) et septième harmonique (7/4)." };
    const ScaleType subminor31      { "Septimal Minor (31-TET)", kSubminor31, 31, "Mineur septimal", "edo31",
                                      "Mineur à tierce 7/6, sixte 14/9 et septième 7/4 : un mineur plus doux et plus sombre que le mineur naturel." };

    std::span<const ScaleType* const> all()
    {
        static const std::array list {
            &major, &dorian, &phrygian, &lydian, &mixolydian, &naturalMinor, &locrian,
            &melodicMinor, &dorianFlat2, &lydianAugmented, &lydianDominant, &mixolydianFlat6, &locrianNatural2, &altered,
            &harmonicMinor, &locrianNatural6, &ionianAugmented, &dorianSharp4, &phrygianDominant, &lydianSharp2, &superLocrian,
            &harmonicMajor, &doubleHarmonic, &hungarianMinor, &neapolitanMinor, &neapolitanMajor,
            &majorPentatonic, &minorPentatonic, &suspendedPentatonic, &hirajoshi, &inSen, &blues, &majorBlues,
            &wholeTone, &diminishedHalfWhole, &diminishedWholeHalf, &augmentedScale, &chromatic,
            &rast, &bayati, &saba, &sikah,
            &meantone12in19, &kleismic19, &sensi19, &negri19, &semaphore19, &magic19, &godzilla19,
            &mohajira31, &orwell31, &miracle31, &harmonic31, &subminor31,
        };
        return list;
    }

    std::span<const ScaleFamily> families()
    {
        static const std::array<ScaleFamily, 9> list { {
            { "major-modes",      "Modes du majeur",
              "Les sept rotations de la gamme majeure, de la plus lumineuse (lydien) à la plus sombre (locrien)." },
            { "melodic-minor",    "Modes du mineur mélodique",
              "Les rotations du mineur mélodique : les gammes des accords altérés du jazz." },
            { "harmonic-minor",   "Modes du mineur harmonique",
              "Les rotations du mineur harmonique, toutes avec une seconde augmentée." },
            { "other-heptatonic", "Autres gammes à 7 notes", "" },
            { "pentatonic",       "Pentatoniques et blues", "" },
            { "symmetric",        "Gammes symétriques",
              "Gammes qui se reproduisent par transposition : peu de transpositions distinctes, pas de centre tonal fixe." },
            { "maqam",            "Maqamat (quarts de ton)",
              "Gammes arabes et turques à intervalles neutres : en 24-TET, et bien approchées en 17- et 31-TET." },
            { "edo19",            "Gammes du 19-TET",
              "Gammes construites en empilant un même intervalle du 19-TET (MOS) : elles n'existent pas en 12-TET." },
            { "edo31",            "Gammes du 31-TET",
              "Gammes du 31-TET qui exploitent ses intervalles neutres et septimaux (7/4, 7/6, 11/8)." },
        } };
        return list;
    }

    const ScaleFamily* familyOf (const ScaleType& type)
    {
        for (const auto& f : families())
            if (f.id == type.family)
                return &f;
        return nullptr;
    }

    std::vector<int> rotated (const std::vector<int>& steps, int by, int divisions)
    {
        std::vector<int> out;
        const int n = static_cast<int> (steps.size());
        if (n == 0)
            return out;
        by = modN (by, n);
        out.reserve (steps.size());
        const int base = steps[static_cast<std::size_t> (by)];
        for (int i = 0; i < n; ++i)
            out.push_back (modN (steps[static_cast<std::size_t> ((by + i) % n)] - base, divisions));
        return out;
    }

    namespace
    {
        /** Modes of the built-in types that no built-in type names, created once with stable addresses. */
        struct GeneratedMode
        {
            const ScaleType* parent = nullptr;
            int rotation = 0;
            std::string name, label, description;
            std::vector<int> intervals;
            ScaleType type;
        };

        std::vector<int> nativeSteps (const ScaleType& t) { return { t.intervals.begin(), t.intervals.end() }; }

        const ScaleType* findBuiltIn (const std::vector<int>& steps, int divisions)
        {
            for (const auto* t : all())
                if (t->divisions == divisions && nativeSteps (*t) == steps)
                    return t;
            return nullptr;
        }

        const std::deque<GeneratedMode>& generatedModes()
        {
            // Filled in place once (thread-safe static init): the elements never move.
            static std::deque<GeneratedMode> list;
            static const bool filled = []
            {
                for (const auto* t : all())
                {
                    const auto steps = nativeSteps (*t);
                    for (int r = 1; r < t->size(); ++r)
                    {
                        auto rot = rotated (steps, r, t->divisions);
                        if (findBuiltIn (rot, t->divisions) != nullptr)
                            continue;
                        if (std::any_of (list.begin(), list.end(), [&] (const GeneratedMode& g)
                                         { return g.type.divisions == t->divisions && g.intervals == rot; }))
                            continue;

                        auto& g = list.emplace_back();
                        g.parent = t;
                        g.rotation = r;
                        g.name = std::string (t->name) + " mode " + std::to_string (r + 1);
                        g.label = std::string (t->label.empty() ? t->name : t->label) + ", mode " + std::to_string (r + 1); // in French, like the others: see displayName
                        g.description = "Mode " + std::to_string (r + 1);
                        g.intervals = std::move (rot);
                        g.type = ScaleType { g.name, g.intervals, t->divisions, g.label, t->family, g.description };
                    }
                }
                return true;
            }();
            (void) filled;
            return list;
        }
    } // namespace

    const ScaleType& modeOf (const ScaleType& type, int rotation)
    {
        const int n = type.size();
        if (n == 0 || modN (rotation, n) == 0)
            return type;

        const auto rot = rotated (nativeSteps (type), rotation, type.divisions);
        if (const auto* t = findBuiltIn (rot, type.divisions))
            return *t;
        for (const auto& g : generatedModes())
            if (g.type.divisions == type.divisions && g.intervals == rot)
                return g.type;
        return type; // not reached for built-in types
    }

    const ScaleType& parentOf (const ScaleType& type)
    {
        const auto steps = nativeSteps (type);
        for (const auto* t : all())
        {
            if (t->divisions != type.divisions || t->size() != type.size())
                continue;
            for (int r = 0; r < t->size(); ++r)
                if (rotated (nativeSteps (*t), r, t->divisions) == steps)
                    return *t;
        }
        return type;
    }

    const ScaleType* findByName (std::string_view name)
    {
        for (const auto* t : all())
            if (t->name == name)
                return t;
        for (const auto& g : generatedModes())
            if (g.type.name == name)
                return &g.type;
        return nullptr;
    }

    bool usableIn (const ScaleType& type, int divisions)
    {
        divisions = clampDivisions (divisions);
        if (type.divisions == kDefaultDivisions || type.divisions == divisions || divisions % type.divisions == 0)
            return true;

        const auto steps = type.stepsIn (divisions);
        for (std::size_t i = 1; i < steps.size(); ++i)
            if (steps[i] <= steps[i - 1])
                return false;
        if (! steps.empty() && steps.back() >= divisions)
            return false;

        for (std::size_t i = 0; i < steps.size(); ++i)
        {
            const double native = 1200.0 * type.intervals[i] / type.divisions;
            const double here = 1200.0 * steps[i] / divisions;
            if (std::abs (native - here) > 18.0)
                return false;
        }
        return true;
    }

    std::vector<const ScaleType*> availableIn (int divisions)
    {
        std::vector<const ScaleType*> out;
        for (const auto* t : all())
            if (usableIn (*t, divisions))
                out.push_back (t);
        return out;
    }

    const ScaleType* findBySteps (const std::vector<int>& steps, int divisions, std::string_view preferredFamily)
    {
        const ScaleType* found = nullptr;
        for (const auto* t : all())
        {
            if (t->size() != static_cast<int> (steps.size()) || ! usableIn (*t, divisions) || t->stepsIn (divisions) != steps)
                continue;
            if (t->family == preferredFamily)
                return t;
            if (found == nullptr)
                found = t;
        }
        if (found == nullptr)
            for (const auto& g : generatedModes())
                if (g.type.size() == static_cast<int> (steps.size()) && usableIn (g.type, divisions) && g.type.stepsIn (divisions) == steps)
                    return &g.type;
        return found;
    }
} // namespace scales

std::vector<int> ScaleType::stepsIn (int targetDivisions) const
{
    std::vector<int> out;
    out.reserve (intervals.size());
    for (const int i : intervals)
        out.push_back (edo::convert (i, divisions, targetDivisions));
    return out;
}

PitchClass Scale::degree (int index) const noexcept
{
    const int n = numDegrees();
    const int wrapped = ((index % n) + n) % n;
    return root.transposed (edo::convert (scaleType->intervals[static_cast<std::size_t> (wrapped)],
                                          scaleType->divisions, divisions()));
}

PitchClassSet Scale::pitchClasses() const noexcept
{
    auto s = PitchClassSet::withDivisions (divisions());
    for (const int i : scaleType->intervals)
        s.insert (root.transposed (edo::convert (i, scaleType->divisions, divisions())));
    return s;
}

int Scale::quantize (int note) const noexcept
{
    const auto set = pitchClasses();
    if (set.empty())
        return note;

    const int d = divisions();
    for (int delta = 0; delta <= d / 2; ++delta)
    {
        if (set.contains (PitchClass::fromNote (note - delta, d))) return note - delta;
        if (set.contains (PitchClass::fromNote (note + delta, d))) return note + delta;
    }
    return note;
}

std::string Scale::name (bool preferFlats) const
{
    return root.name (preferFlats) + " " + std::string (scaleType->name);
}

} // namespace mbox::theory
