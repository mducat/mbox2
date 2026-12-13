#include "mbox/theory/SpeciesCounterpoint.h"

#include "mbox/theory/NoteNaming.h"
#include "mbox/theory/PitchClass.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <random>

namespace mbox::theory
{

// -- Names ----------------------------------------------------------------------

std::string speciesName (Species s)
{
    switch (s)
    {
        case Species::first:  return "1re esp\xC3\xA8" "ce";
        case Species::second: return "2e esp\xC3\xA8" "ce";
        case Species::third:  return "3e esp\xC3\xA8" "ce";
        case Species::fourth: return "4e esp\xC3\xA8" "ce";
        case Species::fifth:  return "5e esp\xC3\xA8" "ce";
    }
    return {};
}

std::string speciesSummary (Species s)
{
    switch (s)
    {
        case Species::first:
            return "Note contre note : une ronde par mesure, uniquement des consonances "
                   "(tierces, sixtes, quintes, octaves), mouvement contraire de pr\xC3\xA9" "f\xC3\xA9rence.";
        case Species::second:
            return "Deux blanches par mesure : la premi\xC3\xA8re est consonante, la seconde peut \xC3\xAAtre "
                   "une note de passage dissonante (entre deux notes conjointes, dans le m\xC3\xAAme sens).";
        case Species::third:
            return "Quatre noires par mesure : la premi\xC3\xA8re est consonante, les autres peuvent \xC3\xAAtre des "
                   "notes de passage, des broderies ou une cambiata.";
        case Species::fourth:
            return "Syncopes : des blanches li\xC3\xA9" "es par-dessus la barre de mesure. La note li\xC3\xA9" "e peut \xC3\xAAtre "
                   "une dissonance (retard) qui se r\xC3\xA9sout en descendant d'un degr\xC3\xA9 : 7-6, 4-3 (2-3 \xC3\xA0 la basse).";
        case Species::fifth:
            return "Contrepoint fleuri : un m\xC3\xA9lange libre des quatre esp\xC3\xA8" "ces (blanches, noires, syncopes), "
                   "avec des paires de croches conjointes sur les temps faibles.";
    }
    return {};
}

std::string_view counterpointModeName (CounterpointMode m) noexcept
{
    switch (m)
    {
        case CounterpointMode::dorian:     return "Dorien";
        case CounterpointMode::phrygian:   return "Phrygien";
        case CounterpointMode::lydian:     return "Lydien";
        case CounterpointMode::mixolydian: return "Mixolydien";
        case CounterpointMode::aeolian:    return "\xC3\x89olien";
        case CounterpointMode::ionian:     return "Ionien";
    }
    return {};
}

int modeFinalLetter (CounterpointMode m) noexcept
{
    switch (m)
    {
        case CounterpointMode::dorian:     return 1;
        case CounterpointMode::phrygian:   return 2;
        case CounterpointMode::lydian:     return 3;
        case CounterpointMode::mixolydian: return 4;
        case CounterpointMode::aeolian:    return 5;
        case CounterpointMode::ionian:     return 0;
    }
    return 1;
}

CounterpointMode modeOfFinal (int letter) noexcept
{
    switch (modN (letter, 7))
    {
        case 0:  return CounterpointMode::ionian;
        case 1:  return CounterpointMode::dorian;
        case 2:  return CounterpointMode::phrygian;
        case 3:  return CounterpointMode::lydian;
        case 4:  return CounterpointMode::mixolydian;
        default: return CounterpointMode::aeolian;
    }
}

// -- Pitches and intervals ------------------------------------------------------------

namespace
{
    // Line of fifths of the natural notes C D E F G A B.
    constexpr std::array<int, 7> kLetterFifths { 0, 2, 4, -1, 1, 3, 5 };
} // namespace

int CpPitch::lineOfFifths() const noexcept
{
    return kLetterFifths[static_cast<std::size_t> (letter())] + 7 * alter;
}

int CpPitch::noteNumber (int divisions) const noexcept
{
    const int n = clampDivisions (divisions);
    const int fifth = edo::fifth (n);
    const int chroma = 7 * fifth - 4 * n; // the sharp: 1 step of 12 and 19-TET, 2 of 31-TET
    const int step = modN (kLetterFifths[static_cast<std::size_t> (letter())] * fifth, n);
    return (octave() + 1) * n + step + alter * chroma;
}

std::string CpPitch::name() const
{
    std::string s = letterName (letter());
    for (int i = 0; i < alter; ++i)  s += '#';
    for (int i = 0; i < -alter; ++i) s += 'b';
    return s + std::to_string (octave());
}

bool CpInterval::isPerfect() const noexcept
{
    return isUnisonOrOctave() || isFifth();
}

bool CpInterval::isConsonant() const noexcept
{
    if (isPerfect())
        return true;
    const int s = simple();
    return (s == 2 && (fifths == 4 || fifths == -3)) || (s == 5 && (fifths == 3 || fifths == -4));
}

bool CpInterval::isTritone() const noexcept
{
    const int s = simple();
    return (s == 3 && fifths == 6) || (s == 4 && fifths == -6);
}

std::string CpInterval::name() const
{
    static const std::array<const char*, 15> numbers {
        "unisson", "seconde", "tierce", "quarte", "quinte", "sixte", "septi\xC3\xA8me", "octave",
        "neuvi\xC3\xA8me", "dixi\xC3\xA8me", "onzi\xC3\xA8me", "douzi\xC3\xA8me", "treizi\xC3\xA8me",
        "quatorzi\xC3\xA8me", "double octave"
    };
    std::string base = generic < static_cast<int> (numbers.size()) ? numbers[static_cast<std::size_t> (generic)]
                                                                    : std::to_string (generic + 1) + "e";
    const int s = simple();
    const bool perfectKind = s == 0 || s == 3 || s == 4;
    std::string quality;
    if (perfectKind)
    {
        const int ref = s == 0 ? 0 : (s == 3 ? -1 : 1);
        const int d = fifths - ref;
        if (d == 0)       quality = generic == 0 ? "" : "juste";
        else if (d == 7)  quality = generic == 0 ? "augment\xC3\xA9" : "augment\xC3\xA9" "e";
        else if (d == -7) quality = generic == 0 ? "diminu\xC3\xA9" : "diminu\xC3\xA9" "e";
        else              quality = "alt\xC3\xA9r\xC3\xA9" "e";
    }
    else
    {
        static const std::array<int, 7> major { 0, 2, 4, 0, 0, 3, 5 };
        const int d = fifths - major[static_cast<std::size_t> (s)];
        if (d == 0)        quality = "majeure";
        else if (d == -7)  quality = "mineure";
        else if (d == 7)   quality = "augment\xC3\xA9" "e";
        else if (d == -14) quality = "diminu\xC3\xA9" "e";
        else               quality = "alt\xC3\xA9r\xC3\xA9" "e";
    }
    if (! quality.empty())
        base += " " + quality;
    if (isTritone())
        base += " (triton)";
    return base;
}

bool isAbove (const CpPitch& a, const CpPitch& b) noexcept
{
    return a.diatonic != b.diatonic ? a.diatonic > b.diatonic : a.alter > b.alter;
}

CpInterval intervalBetween (const CpPitch& a, const CpPitch& b) noexcept
{
    const auto& low = isAbove (a, b) ? b : a;
    const auto& high = isAbove (a, b) ? a : b;
    return { high.diatonic - low.diatonic, high.lineOfFifths() - low.lineOfFifths() };
}

// -- Cantus firmi -----------------------------------------------------------------------

const std::vector<CantusFirmus>& classicCantusFirmi()
{
    // Fux, Gradus ad Parnassum (1725): the cantus firmus of each mode.
    constexpr int C = 0, D = 1, E = 2, F = 3, G = 4, A = 5, B = 6;
    auto line = [] (std::initializer_list<std::pair<int, int>> notes)
    {
        std::vector<CpPitch> v;
        for (const auto& [letter, octave] : notes)
            v.push_back (cpPitch (letter, octave));
        return v;
    };
    static const std::vector<CantusFirmus> list {
        { "Fux : dorien (r\xC3\xA9)", CounterpointMode::dorian,
          line ({ { D, 4 }, { F, 4 }, { E, 4 }, { D, 4 }, { G, 4 }, { F, 4 }, { A, 4 }, { G, 4 }, { F, 4 }, { E, 4 }, { D, 4 } }) },
        { "Fux : phrygien (mi)", CounterpointMode::phrygian,
          line ({ { E, 4 }, { C, 4 }, { D, 4 }, { C, 4 }, { A, 3 }, { A, 4 }, { G, 4 }, { E, 4 }, { F, 4 }, { E, 4 } }) },
        { "Fux : lydien (fa)", CounterpointMode::lydian,
          line ({ { F, 4 }, { G, 4 }, { A, 4 }, { F, 4 }, { D, 4 }, { E, 4 }, { F, 4 }, { C, 5 }, { A, 4 }, { F, 4 }, { G, 4 }, { F, 4 } }) },
        { "Fux : mixolydien (sol)", CounterpointMode::mixolydian,
          line ({ { G, 3 }, { C, 4 }, { B, 3 }, { G, 3 }, { C, 4 }, { E, 4 }, { D, 4 }, { G, 4 }, { E, 4 }, { C, 4 }, { D, 4 }, { B, 3 }, { A, 3 }, { G, 3 } }) },
        { "Fux : \xC3\xA9olien (la)", CounterpointMode::aeolian,
          line ({ { A, 3 }, { C, 4 }, { B, 3 }, { D, 4 }, { C, 4 }, { E, 4 }, { F, 4 }, { E, 4 }, { D, 4 }, { C, 4 }, { B, 3 }, { A, 3 } }) },
        { "Fux : ionien (do)", CounterpointMode::ionian,
          line ({ { C, 4 }, { E, 4 }, { F, 4 }, { G, 4 }, { E, 4 }, { A, 4 }, { G, 4 }, { E, 4 }, { F, 4 }, { E, 4 }, { D, 4 }, { C, 4 } }) },
    };
    return list;
}

// -- Checking ---------------------------------------------------------------------------

namespace
{
    struct RawIssue
    {
        CpRule rule;
        CpSeverity severity;
        int bar;
        std::vector<int> notes;
        bool cantus;
        int extra; // rule-specific (suspension figure, size of a run...)
    };

    int sign (int v) noexcept { return (v > 0) - (v < 0); }

    /** Signed motion from a to b in staff positions (alteration breaks the tie). */
    int direction (const CpPitch& a, const CpPitch& b) noexcept
    {
        if (a.diatonic != b.diatonic)
            return sign (b.diatonic - a.diatonic);
        return sign (b.alter - a.alter);
    }

    bool isStep (const CpPitch& a, const CpPitch& b) noexcept
    {
        const auto iv = intervalBetween (a, b);
        return iv.generic == 1 && (iv.fifths == 2 || iv.fifths == -5);
    }

    bool isSemitoneStep (const CpPitch& a, const CpPitch& b) noexcept
    {
        const auto iv = intervalBetween (a, b);
        return iv.generic == 1 && iv.fifths == -5;
    }

    /** Leading tone of the mode needs a sharp (all but Phrygian, Lydian, Ionian). */
    bool needsRaisedLeadingTone (CounterpointMode m) noexcept
    {
        return m == CounterpointMode::dorian || m == CounterpointMode::mixolydian || m == CounterpointMode::aeolian;
    }

    bool allowsBFlat (CounterpointMode m) noexcept
    {
        return m == CounterpointMode::dorian || m == CounterpointMode::lydian;
    }

    class Checker
    {
    public:
        Checker (const CounterpointExercise& e, const std::vector<CpNote>& l, bool c, std::vector<RawIssue>* o)
            : ex (e), line (l), complete (c), out (o),
              bars (static_cast<int> (e.cantus.size())), total (bars * kCpTicksPerBar)
        {
            sounding.assign (static_cast<std::size_t> (std::max (total, 0)), -1);
            for (int i = 0; i < static_cast<int> (line.size()); ++i)
                for (int t = std::max (0, line[(size_t) i].start); t < std::min (total, line[(size_t) i].end()); ++t)
                    sounding[(size_t) t] = i;
            lineEnd = line.empty() ? 0 : line.back().end();
        }

        void run()
        {
            if (bars < 2 || line.empty())
            {
                if (complete && bars > 0)
                    add (CpRule::incomplete, CpSeverity::error, 0, {});
                return;
            }
            checkRhythm();
            checkStartAndEnd();
            checkHarmony();
            checkMotion();
            checkMelody();
            checkMode();
        }

        int errors = 0, warnings = 0;

    private:
        const CounterpointExercise& ex;
        const std::vector<CpNote>& line;
        const bool complete;
        std::vector<RawIssue>* out;
        const int bars, total;
        std::vector<int> sounding; // note index sounding at each tick, -1 for none
        int lineEnd = 0;

        int count() const noexcept { return static_cast<int> (line.size()); }
        const CpNote& note (int i) const { return line[(size_t) i]; }
        const CpPitch& cf (int bar) const { return ex.cantus[(size_t) std::clamp (bar, 0, bars - 1)]; }
        static int barOf (int tick) noexcept { return tick / kCpTicksPerBar; }
        static int posOf (int tick) noexcept { return tick % kCpTicksPerBar; }
        int soundingAt (int tick) const { return tick >= 0 && tick < total ? sounding[(size_t) tick] : -1; }
        bool hasNext (int i) const { return i + 1 < count(); }

        CpInterval vertical (int i, int bar) const { return intervalBetween (note (i).pitch, cf (bar)); }

        /** The counterpoint note is the upper voice against the cantus of `bar`. */
        bool cpUpper (int i, int bar) const
        {
            const auto& p = note (i).pitch;
            return isAbove (p, cf (bar)) || (p == cf (bar) && ex.above);
        }

        void add (CpRule rule, CpSeverity severity, int bar, std::initializer_list<int> notes, bool cantus = false, int extra = 0)
        {
            (severity == CpSeverity::error ? errors : warnings)++;
            if (out != nullptr)
                out->push_back ({ rule, severity, bar, std::vector<int> (notes), cantus, extra });
        }

        // -- Rhythm --------------------------------------------------------------

        void checkRhythm()
        {
            const auto sp = ex.species;
            const int first = note (0).start;
            const bool startOk = first == 0
                              || (sp != Species::first && first == kCpTicksPerBar / 2)
                              || ((sp == Species::third || sp == Species::fifth) && first == 2);
            if (! startOk)
                add (CpRule::rhythm, CpSeverity::error, barOf (first), { 0 });

            for (int i = 0; i < count(); ++i)
            {
                const auto& n = note (i);
                if (i > 0 && n.start != note (i - 1).end())
                {
                    add (CpRule::rhythm, CpSeverity::error, barOf (n.start), { i });
                    continue;
                }
                if (n.end() > total || n.length <= 0)
                {
                    add (CpRule::rhythm, CpSeverity::error, barOf (n.start), { i });
                    continue;
                }
                const int bar = barOf (n.start), pos = posOf (n.start);
                const bool lastBar = bar == bars - 1;
                if (lastBar)
                {
                    if (pos != 0 || n.length != kCpTicksPerBar)
                        add (CpRule::rhythm, CpSeverity::error, bar, { i });
                    continue;
                }
                const bool crosses = n.end() > (bar + 1) * kCpTicksPerBar;
                bool ok = true;
                switch (sp)
                {
                    case Species::first:
                        ok = pos == 0 && n.length == 8;
                        break;
                    case Species::second:
                        ok = (pos == 0 || pos == 4) && n.length == 4;
                        break;
                    case Species::third:
                        ok = pos % 2 == 0 && (n.length == 2 || (bar == bars - 2 && n.length == 4 && pos % 4 == 0));
                        break;
                    case Species::fourth:
                        if (pos == 4 && n.length == 8)
                            ok = true;
                        else if ((pos == 4 || pos == 0) && n.length == 4)
                        {
                            ok = true;
                            // A half that is not tied over the bar line, but for the resolution of the cadence.
                            if (! (pos == 4 && bar == bars - 2) && ! (i == 0 && pos == 0))
                                add (CpRule::brokenSyncopation, CpSeverity::warning, bar, { i });
                        }
                        else
                            ok = false;
                        break;
                    case Species::fifth:
                        ok = n.length == 1 || n.length == 2 || n.length == 4 || n.length == 6 || n.length == 8;
                        if (ok && crosses && ! (pos == 4 && n.length >= 6))
                            add (CpRule::badTie, CpSeverity::warning, bar, { i });
                        else if (ok && ! crosses && n.length == 4 && pos % 4 != 0)
                            add (CpRule::badTie, CpSeverity::warning, bar, { i }); // half on the weak quarter: a syncope inside the bar
                        else if (ok && n.length == 8 && ! crosses)
                            add (CpRule::monotonousRhythm, CpSeverity::warning, bar, { i });
                        break;
                }
                if (! ok)
                    add (CpRule::rhythm, CpSeverity::error, bar, { i });
            }

            if (sp == Species::fifth)
                checkFifthSpeciesRhythm();

            if (complete && lineEnd < total)
                add (CpRule::incomplete, CpSeverity::error, barOf (lineEnd), {});
        }

        void checkFifthSpeciesRhythm()
        {
            // Eighths: a stepwise pair on beat 2 or 4 (ticks 2-3, 6-7).
            for (int i = 0; i < count(); ++i)
            {
                const auto& n = note (i);
                if (n.length != 1)
                    continue;
                const int pos = posOf (n.start);
                if (pos == 2 || pos == 6)
                {
                    const bool pair = hasNext (i) && note (i + 1).length == 1;
                    if (! pair)
                    {
                        if (hasNext (i) || complete)
                            add (CpRule::badEighths, CpSeverity::warning, barOf (n.start), { i });
                        continue;
                    }
                    const bool inStep = i == 0 || isStep (note (i - 1).pitch, n.pitch);
                    const bool pairStep = isStep (n.pitch, note (i + 1).pitch);
                    const bool outStep = ! hasNext (i + 1) || isStep (note (i + 1).pitch, note (i + 2).pitch);
                    if (! (inStep && pairStep && outStep))
                        add (CpRule::badEighths, CpSeverity::warning, barOf (n.start), { i, i + 1 });
                }
                else if (pos != 3 && pos != 7)
                    add (CpRule::badEighths, CpSeverity::warning, barOf (n.start), { i });
            }

            // The same rhythm three bars in a row.
            std::vector<std::vector<int>> patterns ((size_t) bars);
            for (int i = 0; i < count(); ++i)
                patterns[(size_t) barOf (note (i).start)].push_back (posOf (note (i).start) * 16 + std::min (note (i).length, 15));
            for (int b = 2; b < bars - 1; ++b)
            {
                if (! complete && (b + 1) * kCpTicksPerBar > lineEnd)
                    break;
                const auto& p = patterns[(size_t) b];
                if (! p.empty() && p == patterns[(size_t) b - 1] && p == patterns[(size_t) b - 2]
                    && (b < 3 || patterns[(size_t) b - 3] != p))
                    add (CpRule::monotonousRhythm, CpSeverity::warning, b, {});
            }
        }

        // -- Start, end, cadence -------------------------------------------------------

        void checkStartAndEnd()
        {
            // First interval: a perfect consonance; under the cantus, no fifth (it would set another final).
            {
                const int bar = barOf (note (0).start);
                const auto iv = vertical (0, bar);
                const bool upper = cpUpper (0, bar);
                const bool ok = iv.isUnisonOrOctave() || (iv.isFifth() && upper);
                if (! ok)
                    add (CpRule::badStart, CpSeverity::error, bar, { 0 }, true);
            }

            // Cadence: the note before the last bar against the penultimate cantus note.
            const int lastStart = (bars - 1) * kCpTicksPerBar;
            const int pen = soundingAt (lastStart - 1);
            const int fin = soundingAt (lastStart);
            if (pen >= 0 && lineEnd >= lastStart && pen != fin)
            {
                const auto& cfPen = cf (bars - 2);
                const auto& cfFin = cf (bars - 1);
                if (isStep (cfPen, cfFin))
                {
                    const auto iv = intervalBetween (note (pen).pitch, cfPen);
                    const bool upper = cpUpper (pen, bars - 2);
                    // Upper voice on the sixth expanding to the octave, or the third contracting to the unison:
                    // cp above with the cantus going down (or cp below with it going up) gives a major sixth...
                    const bool sixth = iv.simple() == 5 && iv.fifths == 3;
                    const bool third = iv.simple() == 2 && iv.fifths == -3;
                    const int cfDir = direction (cfPen, cfFin);
                    const bool expanding = (upper && cfDir < 0) || (! upper && cfDir > 0);
                    bool ok = expanding ? sixth : third;
                    if (fin >= 0)
                    {
                        const auto& a = note (pen).pitch;
                        const auto& b = note (fin).pitch;
                        ok = ok && isStep (a, b) && direction (a, b) == -cfDir
                               && (isSemitoneStep (a, b) || isSemitoneStep (cfPen, cfFin));
                    }
                    if (! ok)
                        add (CpRule::cadence, CpSeverity::error, bars - 2, { pen }, true, expanding ? 6 : 3);
                }
            }

            if (complete && fin >= 0 && note (fin).start == lastStart)
            {
                const auto iv = vertical (fin, bars - 1);
                if (! iv.isUnisonOrOctave())
                    add (CpRule::badEnding, CpSeverity::error, bars - 1, { fin }, true);
            }
        }

        // -- Vertical intervals ----------------------------------------------------------------

        bool isPassing (int i) const
        {
            if (i == 0 || ! hasNext (i))
                return false;
            const auto& a = note (i - 1).pitch;
            const auto& p = note (i).pitch;
            const auto& b = note (i + 1).pitch;
            return isStep (a, p) && isStep (p, b) && direction (a, p) == direction (p, b);
        }

        bool isNeighbour (int i) const
        {
            if (i == 0 || ! hasNext (i))
                return false;
            const auto& a = note (i - 1).pitch;
            const auto& p = note (i).pitch;
            const auto& b = note (i + 1).pitch;
            return isStep (a, p) && isStep (p, b) && a == b;
        }

        /** Nota cambiata: step down to the dissonance, leap of a third down, step up. */
        bool isCambiata (int i) const
        {
            if (i == 0 || ! hasNext (i) || note (i).length != 2)
                return false;
            const auto& a = note (i - 1).pitch;
            const auto& p = note (i).pitch;
            const auto& b = note (i + 1).pitch;
            if (! (isStep (a, p) && direction (a, p) < 0 && b.diatonic == p.diatonic - 2))
                return false;
            if (i + 2 >= count())
                return ! complete;
            const auto& c = note (i + 2).pitch;
            return isStep (b, c) && direction (b, c) > 0;
        }

        /** Double neighbour: X, step, leap of a third over X, back to X. */
        bool isDoubleNeighbour (int i) const
        {
            auto figure = [this] (int first) -> bool
            {
                if (first < 0 || first + 3 >= count())
                    return false;
                const auto& x = note (first).pitch;
                const auto& p = note (first + 1).pitch;
                const auto& q = note (first + 2).pitch;
                return isStep (x, p) && isStep (x, q) && direction (x, p) == -direction (x, q)
                    && note (first + 3).pitch == x;
            };
            return note (i).length == 2 && (figure (i - 1) || figure (i - 2));
        }

        void checkHarmony()
        {
            const auto sp = ex.species;
            int imperfectRun = 0, imperfectKind = -1, runStartBar = 0;

            for (int i = 0; i < count(); ++i)
            {
                const auto& n = note (i);
                const int bar = barOf (n.start), pos = posOf (n.start);
                if (bar >= bars)
                    break;
                const auto iv = vertical (i, bar);
                const bool upper = cpUpper (i, bar);

                // Voice crossing and spacing.
                if (upper != ex.above && ! (n.pitch == cf (bar)))
                    add (CpRule::voiceCrossing, CpSeverity::warning, bar, { i }, true);
                if (iv.generic > 11)
                    add (CpRule::wideSpacing, CpSeverity::warning, bar, { i }, true);

                // Unison inside the exercise (allowed at both ends, and on weak beats).
                if (iv.generic == 0 && iv.fifths == 0 && pos == 0 && i != 0 && bar != bars - 1)
                    add (CpRule::unison, CpSeverity::warning, bar, { i }, true);

                if (! iv.isConsonant())
                {
                    if (sp == Species::first)
                        add (CpRule::harmonicDissonance, CpSeverity::error, bar, { i }, true);
                    else if (pos == 0)
                        add (CpRule::strongBeatDissonance, CpSeverity::error, bar, { i }, true);
                    else if (sp == Species::fourth)
                        add (CpRule::harmonicDissonance, CpSeverity::error, bar, { i }, true); // the note after the bar line must be consonant
                    else if (! hasNext (i) && ! complete)
                        ; // the next note decides
                    else
                    {
                        bool ok = isPassing (i);
                        // Neighbours, cambiata, double neighbours: quarters only (a dissonant half is a passing note).
                        if (sp == Species::third || (sp == Species::fifth && n.length == 2))
                            ok = ok || isNeighbour (i) || isCambiata (i) || isDoubleNeighbour (i);
                        if (sp == Species::fifth && n.length == 1)
                            ok = isPassing (i) || isNeighbour (i);
                        if (sp == Species::fifth && n.length >= 4 && pos == 4)
                            ok = ok && n.end() <= (bar + 1) * kCpTicksPerBar; // a dissonant half tied over: not a preparation
                        if (! ok)
                            add (CpRule::unresolvedDissonance, CpSeverity::error, bar, { i }, true);
                    }
                }

                // Over the bar line: a syncope (tied note) against the next cantus note.
                const int nextBar = bar + 1;
                if (nextBar < bars && n.end() > nextBar * kCpTicksPerBar)
                    checkSuspension (i, nextBar);

                // Parallel thirds / sixths on the downbeats.
                for (int b = bar; b < bars && b * kCpTicksPerBar < n.end(); ++b)
                {
                    if (b * kCpTicksPerBar < n.start)
                        continue;
                    const auto v = vertical (i, b);
                    const int kind = v.isConsonant() && ! v.isPerfect() ? v.simple() : -1;
                    if (kind >= 0 && kind == imperfectKind)
                        ++imperfectRun;
                    else
                    {
                        imperfectKind = kind;
                        imperfectRun = kind >= 0 ? 1 : 0;
                        runStartBar = b;
                    }
                    if (imperfectRun == 4)
                        add (CpRule::parallelImperfects, CpSeverity::warning, runStartBar, {}, false, kind);
                }
            }
        }

        void checkSuspension (int i, int bar)
        {
            const auto iv = vertical (i, bar);
            if (iv.isConsonant())
                return;
            const bool upper = cpUpper (i, bar);
            const int s = iv.simple();

            // The resolution: a step down, on the next note (or after one ornamental quarter, 5th species).
            int res = -1;
            if (hasNext (i))
            {
                const auto& p = note (i).pitch;
                auto resolves = [&] (int j)
                {
                    return j < count() && barOf (note (j).start) == bar && isStep (p, note (j).pitch)
                        && direction (p, note (j).pitch) < 0;
                };
                if (resolves (i + 1))
                    res = i + 1;
                else if (ex.species == Species::fifth && note (i + 1).length <= 2 && resolves (i + 2) && posOf (note (i + 2).start) <= 4)
                    res = i + 2;
                else if (ex.species == Species::fifth && note (i + 1).length <= 2 && i + 2 >= count() && ! complete)
                    return; // the ornament is being written
            }
            else if (! complete)
                return;

            if (res < 0)
            {
                add (CpRule::badSuspension, CpSeverity::error, bar, { i }, true);
                return;
            }
            if (! intervalBetween (note (res).pitch, cf (bar)).isConsonant())
            {
                add (CpRule::badSuspension, CpSeverity::error, bar, { i, res }, true);
                return;
            }
            // Figures: upper voice 7-6, 4-3, 9-8 good, 2-1 forbidden; lower voice 2-3, 9-10 good, 4-5 weak, 7-8 forbidden.
            if (upper && s == 1 && iv.generic == 1)
                add (CpRule::forbiddenSuspension, CpSeverity::error, bar, { i, res }, true, 21);
            else if (! upper && s == 6)
                add (CpRule::forbiddenSuspension, CpSeverity::error, bar, { i, res }, true, 78);
            else if (! upper && s == 3)
                add (CpRule::weakSuspension, CpSeverity::warning, bar, { i, res }, true, 45);
        }

        // -- Motion between the voices ---------------------------------------------------------

        void checkMotion()
        {
            const auto sp = ex.species;
            for (int b = 1; b < bars; ++b)
            {
                const int t = b * kCpTicksPerBar;
                const int now = soundingAt (t);
                const int before = soundingAt (t - 1);
                if (now < 0 || before < 0)
                    continue;
                const auto& cfA = cf (b - 1);
                const auto& cfB = cf (b);
                const auto vA = intervalBetween (note (before).pitch, cfA);
                const auto vB = intervalBetween (note (now).pitch, cfB);
                const int cpDir = now == before ? 0 : direction (note (before).pitch, note (now).pitch);
                const int cfDir = direction (cfA, cfB);

                if (cpDir != 0 && cfDir != 0 && vB.isPerfect())
                {
                    const bool sameKind = (vA.isFifth() && vB.isFifth()) || (vA.isUnisonOrOctave() && vB.isUnisonOrOctave());
                    if (sameKind)
                    {
                        if (cpDir == cfDir)
                            add (vB.isFifth() ? CpRule::parallelFifths : CpRule::parallelOctaves, CpSeverity::error, b, { before, now }, true);
                        else
                            add (CpRule::contraryPerfect, CpSeverity::error, b, { before, now }, true, vB.isFifth() ? 5 : 8);
                    }
                    else if (cpDir == cfDir)
                    {
                        // Hidden fifth / octave: worse when the upper voice leaps.
                        const bool cpIsUpper = cpUpper (now, b);
                        const auto& ua = cpIsUpper ? note (before).pitch : cfA;
                        const auto& ub = cpIsUpper ? note (now).pitch : cfB;
                        const bool upperLeaps = std::abs (ub.diatonic - ua.diatonic) > 1;
                        add (CpRule::hiddenPerfect, upperLeaps ? CpSeverity::error : CpSeverity::warning, b,
                             { before, now }, true, vB.isFifth() ? 5 : 8);
                    }
                }

                // Perfect consonances on successive downbeats (2nd, 3rd, 5th species), the notes being attacked there.
                if (sp == Species::second || sp == Species::third || sp == Species::fifth)
                {
                    const int prevDown = soundingAt (t - kCpTicksPerBar);
                    if (prevDown >= 0 && prevDown != before && note (prevDown).start == t - kCpTicksPerBar && note (now).start == t)
                    {
                        const auto v1 = intervalBetween (note (prevDown).pitch, cfA);
                        const bool same = (v1.isFifth() && vB.isFifth()) || (v1.isUnisonOrOctave() && vB.isUnisonOrOctave());
                        if (same && ! (note (prevDown).pitch == note (now).pitch) && cfDir != 0)
                        {
                            bool bigLeap = false;
                            for (int j = prevDown + 1; j <= now; ++j)
                                bigLeap = bigLeap || std::abs (note (j).pitch.diatonic - note (j - 1).pitch.diatonic) >= 3;
                            const auto severity = sp == Species::second && ! bigLeap ? CpSeverity::error : CpSeverity::warning;
                            add (CpRule::strongBeatParallels, severity, b, { prevDown, now }, true, vB.isFifth() ? 5 : 8);
                        }
                    }
                }

                // 4th species: perfect consonances on successive upbeats (the resolutions: 9-8, 9-8...).
                if (sp == Species::fourth || sp == Species::fifth)
                {
                    const int up1 = soundingAt (t - 4);
                    const int up2 = soundingAt (t + 4);
                    if (up1 >= 0 && up2 >= 0 && up1 != up2 && note (up1).start == t - 4 && note (up2).start == t + 4
                        && ! (note (up1).pitch == note (up2).pitch) && direction (cfA, cfB) != 0)
                    {
                        const auto v1 = intervalBetween (note (up1).pitch, cfA);
                        const auto v2 = intervalBetween (note (up2).pitch, cfB);
                        const bool same = (v1.isFifth() && v2.isFifth()) || (v1.isUnisonOrOctave() && v2.isUnisonOrOctave());
                        if (same && sp == Species::fourth)
                            add (CpRule::strongBeatParallels, CpSeverity::error, b, { up1, up2 }, true, v2.isFifth() ? 5 : 8);
                    }
                }
            }
        }

        // -- Melody -------------------------------------------------------------------------------

        void checkMelody()
        {
            const auto sp = ex.species;
            for (int i = 1; i < count(); ++i)
            {
                const auto& a = note (i - 1).pitch;
                const auto& b = note (i).pitch;
                const int bar = barOf (note (i).start);
                const auto iv = intervalBetween (a, b);
                const int dir = direction (a, b);
                const int g = iv.generic;

                if (a == b)
                {
                    const auto sev = (sp == Species::first || sp == Species::fourth) ? CpSeverity::warning : CpSeverity::error;
                    add (CpRule::repeatedNote, sev, bar, { i - 1, i });
                    continue;
                }

                bool forbidden = false, sixth = false;
                switch (g)
                {
                    case 0:  forbidden = true; break; // chromatic semitone
                    case 1:  forbidden = ! (iv.fifths == 2 || iv.fifths == -5); break;
                    case 2:  forbidden = ! (iv.fifths == 4 || iv.fifths == -3); break;
                    case 3:  forbidden = iv.fifths != -1; break;
                    case 4:  forbidden = iv.fifths != 1; break;
                    case 5:
                        if (iv.fifths == -4)      sixth = dir < 0;
                        else if (iv.fifths == 3)  sixth = true;
                        else                      forbidden = true;
                        break;
                    case 7:  forbidden = iv.fifths != 0; break;
                    default: forbidden = true; break; // sevenths, beyond the octave
                }
                if (forbidden)
                    add (CpRule::forbiddenLeap, CpSeverity::error, bar, { i - 1, i });
                else if (sixth)
                    add (CpRule::sixthLeap, CpSeverity::warning, bar, { i - 1, i });

                // A leap of a fifth or more: change direction afterwards.
                if (g >= 4 && hasNext (i))
                {
                    const int nextDir = direction (b, note (i + 1).pitch);
                    if (nextDir == dir || nextDir == 0)
                        add (CpRule::unrecoveredLeap, CpSeverity::warning, bar, { i - 1, i, i + 1 });
                }

                // Two leaps in the same direction.
                if (i >= 2 && g >= 2)
                {
                    const auto& z = note (i - 2).pitch;
                    const int g0 = std::abs (a.diatonic - z.diatonic);
                    if (g0 >= 2 && direction (z, a) == dir)
                    {
                        const int span = std::abs (b.diatonic - z.diatonic);
                        if (span > 7)
                            add (CpRule::consecutiveLeaps, CpSeverity::error, bar, { i - 2, i - 1, i });
                        else if (g0 >= 3 && g >= 3)
                            add (CpRule::consecutiveLeaps, CpSeverity::warning, bar, { i - 2, i - 1, i });
                    }
                }
            }

            // Tritone outlined between two turning points.
            std::vector<int> turns { 0 };
            for (int i = 1; i + 1 < count(); ++i)
            {
                const int d1 = direction (note (i - 1).pitch, note (i).pitch);
                const int d2 = direction (note (i).pitch, note (i + 1).pitch);
                if (d1 != 0 && d2 != 0 && d1 != d2)
                    turns.push_back (i);
            }
            if (complete && count() > 1)
                turns.push_back (count() - 1);
            for (std::size_t k = 1; k < turns.size(); ++k)
            {
                const int i0 = turns[k - 1], i1 = turns[k];
                if (i1 - i0 >= 2 && intervalBetween (note (i0).pitch, note (i1).pitch).isTritone())
                    add (CpRule::outlinedTritone, CpSeverity::warning, barOf (note (i1).start), { i0, i1 });
            }

            // Range and climax.
            int lo = 0, hi = 0;
            for (int i = 1; i < count(); ++i)
            {
                if (isAbove (note (i).pitch, note (hi).pitch)) hi = i;
                if (isAbove (note (lo).pitch, note (i).pitch)) lo = i;
            }
            if (note (hi).pitch.diatonic - note (lo).pitch.diatonic > 9)
                add (CpRule::wideRange, CpSeverity::warning, barOf (note (hi).start), { lo, hi });

            if (complete && count() >= 6)
            {
                const auto& climax = ex.above ? note (hi).pitch : note (lo).pitch;
                int last = -2, occurrences = 0, second = -1;
                for (int i = 0; i < count(); ++i)
                    if (note (i).pitch == climax)
                    {
                        if (i != last + 1)
                        {
                            ++occurrences;
                            if (occurrences == 2)
                                second = i;
                        }
                        last = i;
                    }
                if (occurrences > 1 && second >= 0)
                    add (CpRule::repeatedClimax, CpSeverity::warning, barOf (note (second).start), { ex.above ? hi : lo, second });
            }
        }

        // -- Mode --------------------------------------------------------------------------------

        void checkMode()
        {
            const int finalLetter = modeFinalLetter (ex.mode);
            const int leading = modN (finalLetter - 1, 7);
            for (int i = 0; i < count(); ++i)
            {
                const auto& p = note (i).pitch;
                if (p.alter == 0)
                    continue;
                const int bar = barOf (note (i).start);
                const bool leadingTone = p.letter() == leading && p.alter == 1 && needsRaisedLeadingTone (ex.mode)
                                      && bar >= bars - 3;
                const bool bFlat = p.letter() == 6 && p.alter == -1 && allowsBFlat (ex.mode);
                if (! leadingTone && ! bFlat)
                    add (CpRule::foreignNote, CpSeverity::warning, bar, { i });
            }
        }

    };

    // -- Text ---------------------------------------------------------------------------------

    std::string ruleTitle (CpRule r, int extra)
    {
        switch (r)
        {
            case CpRule::rhythm:               return "Valeurs incorrectes";
            case CpRule::incomplete:           return "Contrepoint incomplet";
            case CpRule::badStart:             return "D\xC3\xA9" "but incorrect";
            case CpRule::badEnding:            return "Fin incorrecte";
            case CpRule::cadence:              return "Cadence incorrecte";
            case CpRule::harmonicDissonance:   return "Dissonance";
            case CpRule::strongBeatDissonance: return "Dissonance sur le temps fort";
            case CpRule::unresolvedDissonance: return "Dissonance mal trait\xC3\xA9" "e";
            case CpRule::badSuspension:        return "Retard mal r\xC3\xA9solu";
            case CpRule::forbiddenSuspension:  return extra == 21 ? "Retard 2-1" : "Retard 7-8 \xC3\xA0 la basse";
            case CpRule::weakSuspension:       return "Retard 4-5 \xC3\xA0 la basse";
            case CpRule::parallelFifths:       return "Quintes parall\xC3\xA8les";
            case CpRule::parallelOctaves:      return "Octaves parall\xC3\xA8les";
            case CpRule::contraryPerfect:      return extra == 5 ? "Quintes par mouvement contraire" : "Octaves par mouvement contraire";
            case CpRule::strongBeatParallels:  return extra == 5 ? "Quintes sur des temps successifs" : "Octaves sur des temps successifs";
            case CpRule::hiddenPerfect:        return extra == 5 ? "Quinte directe" : "Octave directe";
            case CpRule::unison:               return "Unisson";
            case CpRule::voiceCrossing:        return "Croisement des voix";
            case CpRule::wideSpacing:          return "Voix trop \xC3\xA9" "cart\xC3\xA9" "es";
            case CpRule::parallelImperfects:   return extra == 2 ? "Trop de tierces parall\xC3\xA8les" : "Trop de sixtes parall\xC3\xA8les";
            case CpRule::repeatedNote:         return "Note r\xC3\xA9p\xC3\xA9t\xC3\xA9" "e";
            case CpRule::forbiddenLeap:        return "Intervalle m\xC3\xA9lodique interdit";
            case CpRule::sixthLeap:            return "Saut de sixte";
            case CpRule::unrecoveredLeap:      return "Saut non compens\xC3\xA9";
            case CpRule::consecutiveLeaps:     return "Sauts successifs";
            case CpRule::outlinedTritone:      return "Triton contourn\xC3\xA9";
            case CpRule::repeatedClimax:       return "Point culminant r\xC3\xA9p\xC3\xA9t\xC3\xA9";
            case CpRule::wideRange:            return "Ambitus trop large";
            case CpRule::foreignNote:          return "Note \xC3\xA9trang\xC3\xA8re au mode";
            case CpRule::brokenSyncopation:    return "Syncope rompue";
            case CpRule::badTie:               return "Liaison ou syncope maladroite";
            case CpRule::badEighths:           return "Croches mal plac\xC3\xA9" "es";
            case CpRule::monotonousRhythm:     return "Rythme monotone";
        }
        return {};
    }

    std::string ruleExplanation (CpRule r, Species sp, bool above, int extra)
    {
        switch (r)
        {
            case CpRule::rhythm:
                switch (sp)
                {
                    case Species::first:  return "En 1re esp\xC3\xA8" "ce, une ronde par mesure, sans silence.";
                    case Species::second: return "En 2e esp\xC3\xA8" "ce, deux blanches par mesure (un demi-soupir possible au d\xC3\xA9" "but), une ronde \xC3\xA0 la fin.";
                    case Species::third:  return "En 3e esp\xC3\xA8" "ce, quatre noires par mesure, une ronde \xC3\xA0 la fin.";
                    case Species::fourth: return "En 4e esp\xC3\xA8" "ce, un demi-soupir puis des blanches li\xC3\xA9" "es par-dessus la barre ; une ronde \xC3\xA0 la fin.";
                    case Species::fifth:  return "En 5e esp\xC3\xA8" "ce : rondes, blanches, noires et croches, sans silence au milieu, une ronde \xC3\xA0 la fin.";
                }
                return {};
            case CpRule::incomplete:
                return "Chaque mesure du cantus doit recevoir des notes, jusqu'\xC3\xA0 la ronde finale.";
            case CpRule::badStart:
                return above ? "On commence sur une consonance parfaite : unisson, quinte ou octave."
                             : "Sous le cantus, on commence \xC3\xA0 l'unisson ou \xC3\xA0 l'octave : une quinte en dessous ferait entendre une autre finale.";
            case CpRule::badEnding:
                return "On finit \xC3\xA0 l'unisson ou \xC3\xA0 l'octave, sur la finale du mode.";
            case CpRule::cadence:
                return std::string ("Avant la fin, les voix vont en mouvement contraire et conjoint vers la finale : ")
                     + (extra == 6 ? "une sixte majeure qui s'ouvre sur l'octave" : "une tierce mineure qui se resserre sur l'unisson")
                     + ". L'une des voix monte d'un demi-ton : en dorien, mixolydien et \xC3\xA9olien, il faut hausser la sensible (do#, fa#, sol#).";
            case CpRule::harmonicDissonance:
                return sp == Species::fourth
                    ? "En 4e esp\xC3\xA8" "ce, la note attaqu\xC3\xA9" "e sur le temps faible (la pr\xC3\xA9paration ou la r\xC3\xA9solution) doit \xC3\xAAtre consonante."
                    : "En 1re esp\xC3\xA8" "ce, seules les consonances sont permises : tierces, sixtes, quintes et octaves (la quarte est une dissonance \xC3\xA0 deux voix).";
            case CpRule::strongBeatDissonance:
                return "Le premier temps de la mesure doit \xC3\xAAtre consonant ; seule une note li\xC3\xA9" "e (un retard) peut y \xC3\xAAtre dissonante.";
            case CpRule::unresolvedDissonance:
                return sp == Species::second
                    ? "En 2e esp\xC3\xA8" "ce, une dissonance n'est possible que comme note de passage : atteinte et quitt\xC3\xA9" "e par degr\xC3\xA9 conjoint, dans le m\xC3\xAAme sens."
                    : "Une dissonance doit \xC3\xAAtre une note de passage, une broderie (on revient \xC3\xA0 la note de d\xC3\xA9part), une double broderie ou une cambiata (on descend d'un degr\xC3\xA9, on saute une tierce plus bas, puis on remonte).";
            case CpRule::badSuspension:
                return "Une dissonance li\xC3\xA9" "e (retard) se r\xC3\xA9sout en descendant d'un degr\xC3\xA9 sur une consonance, sur le temps suivant.";
            case CpRule::forbiddenSuspension:
                return extra == 21
                    ? "Le retard de la seconde qui se r\xC3\xA9sout sur l'unisson (2-1) est interdit : la r\xC3\xA9solution se perd dans l'unisson. Pr\xC3\xA9" "f\xC3\xA9rer 7-6 ou 4-3."
                    : "\xC3\x80 la basse, la septi\xC3\xA8me qui se r\xC3\xA9sout sur l'octave (7-8) est interdite : la r\xC3\xA9solution fait entendre une octave. Pr\xC3\xA9" "f\xC3\xA9rer 2-3 ou 9-10.";
            case CpRule::weakSuspension:
                return "\xC3\x80 la basse, la quarte r\xC3\xA9solue sur la quinte (4-5) est faible : la r\xC3\xA9solution est une consonance parfaite. Pr\xC3\xA9" "f\xC3\xA9rer 2-3.";
            case CpRule::parallelFifths:
                return "Deux quintes de suite par mouvement direct : les voix perdent leur ind\xC3\xA9pendance. Changer l'une des notes, ou prendre le mouvement contraire vers une consonance imparfaite.";
            case CpRule::parallelOctaves:
                return "Deux octaves (ou unissons) de suite par mouvement direct : les deux voix n'en font plus qu'une.";
            case CpRule::contraryPerfect:
                return "Deux consonances parfaites de m\xC3\xAAme nature par mouvement contraire restent des quintes ou des octaves cons\xC3\xA9" "cutives : interdit en contrepoint strict.";
            case CpRule::strongBeatParallels:
                return sp == Species::fourth
                    ? "Les r\xC3\xA9solutions des syncopes forment des consonances parfaites successives (par ex. 9-8, 9-8) : ce sont des octaves ou des quintes parall\xC3\xA8les \xC3\xA0 peine d\xC3\xA9guis\xC3\xA9" "es."
                    : "Des quintes ou octaves sur deux premiers temps successifs s'entendent comme des parall\xC3\xA8les ; la note interm\xC3\xA9" "diaire ne les cache que si elle saute d'une quarte ou plus.";
            case CpRule::hiddenPerfect:
                return "Une quinte ou une octave atteinte par mouvement direct (les deux voix dans le m\xC3\xAAme sens) ; c'est une faute quand la voix sup\xC3\xA9rieure saute, une maladresse quand elle va par degr\xC3\xA9.";
            case CpRule::unison:
                return "L'unisson n'est permis qu'au d\xC3\xA9" "but et \xC3\xA0 la fin : au milieu, les deux voix se confondent.";
            case CpRule::voiceCrossing:
                return above ? "Le contrepoint passe sous le cantus." : "Le contrepoint passe au-dessus du cantus.";
            case CpRule::wideSpacing:
                return "Plus d'une douzi\xC3\xA8me entre les voix : elles ne s'entendent plus ensemble.";
            case CpRule::parallelImperfects:
                return "Plus de trois tierces ou sixtes parall\xC3\xA8les de suite : les voix perdent leur ind\xC3\xA9pendance. Varier avec du mouvement contraire.";
            case CpRule::repeatedNote:
                return sp == Species::first || sp == Species::fourth
                    ? "Une note r\xC3\xA9p\xC3\xA9t\xC3\xA9" "e casse l'\xC3\xA9lan de la ligne : \xC3\xA0 \xC3\xA9viter."
                    : "Dans cette esp\xC3\xA8" "ce, on ne r\xC3\xA9p\xC3\xA8te pas une note : la ligne doit avancer.";
            case CpRule::forbiddenLeap:
                return "Intervalles m\xC3\xA9lodiques interdits : augment\xC3\xA9s et diminu\xC3\xA9s (triton, seconde augment\xC3\xA9" "e), septi\xC3\xA8mes, sauts de plus d'une octave, demi-ton chromatique.";
            case CpRule::sixthLeap:
                return "Seule la sixte mineure ascendante est d'usage ; la sixte majeure et la sixte descendante sont \xC3\xA0 \xC3\xA9viter.";
            case CpRule::unrecoveredLeap:
                return "Apr\xC3\xA8s un saut d'une quinte ou plus, la ligne repart dans l'autre sens, de pr\xC3\xA9" "f\xC3\xA9rence par degr\xC3\xA9 conjoint.";
            case CpRule::consecutiveLeaps:
                return "Deux grands sauts dans le m\xC3\xAAme sens d\xC3\xA9s\xC3\xA9quilibrent la ligne ; au-del\xC3\xA0 de l'octave, c'est une faute. Deux tierces (un arp\xC3\xA8ge d'accord) passent.";
            case CpRule::outlinedTritone:
                return "Entre deux sommets de la ligne, on entend un triton (fa-si) : \xC3\xA9viter ce contour, ou adoucir avec si b.";
            case CpRule::repeatedClimax:
                return "Une belle ligne a un seul point culminant ; le reprendre affaiblit la courbe.";
            case CpRule::wideRange:
                return "Le contrepoint d\xC3\xA9passe une dixi\xC3\xA8me : garder une tessiture chantable.";
            case CpRule::foreignNote:
                return "Le contrepoint reste dans le mode : seules la sensible hauss\xC3\xA9" "e \xC3\xA0 la cadence et le si b (en dorien et lydien) sont admis.";
            case CpRule::brokenSyncopation:
                return "En 4e esp\xC3\xA8" "ce, chaque blanche est li\xC3\xA9" "e \xC3\xA0 la suivante par-dessus la barre ; une rupture est permise quand on ne peut pas faire autrement.";
            case CpRule::badTie:
                return "On lie une valeur longue \xC3\xA0 une valeur \xC3\xA9gale ou plus courte (blanche li\xC3\xA9" "e \xC3\xA0 une noire), pas l'inverse ; une blanche se place sur un temps fort.";
            case CpRule::badEighths:
                return "Les croches vont par deux, sur la seconde moiti\xC3\xA9 d'un temps faible, atteintes et quitt\xC3\xA9" "es par degr\xC3\xA9 conjoint.";
            case CpRule::monotonousRhythm:
                return "Le contrepoint fleuri varie les valeurs : \xC3\xA9viter de r\xC3\xA9p\xC3\xA9ter le m\xC3\xAAme rythme (ou une ronde au milieu).";
        }
        return {};
    }

    std::string describe (const CounterpointExercise& ex, const std::vector<CpNote>& line, const RawIssue& raw)
    {
        std::string s = "mesure " + std::to_string (raw.bar + 1);
        if (raw.notes.empty())
            return s;
        s += " : ";
        const int bars = static_cast<int> (ex.cantus.size());
        for (std::size_t k = 0; k < raw.notes.size(); ++k)
        {
            const int i = raw.notes[k];
            if (i < 0 || i >= static_cast<int> (line.size()))
                continue;
            const auto& n = line[(size_t) i];
            if (k > 0)
                s += " \xE2\x86\x92 ";
            s += n.pitch.name();
            if (raw.cantus)
            {
                // Against the cantus note under it (for a tied note: the bar of the issue).
                int bar = std::clamp (n.start / kCpTicksPerBar, 0, bars - 1);
                if (n.end() > raw.bar * kCpTicksPerBar && n.start < raw.bar * kCpTicksPerBar && raw.rule != CpRule::strongBeatParallels)
                    bar = raw.bar;
                const auto& c = ex.cantus[(size_t) bar];
                s += " / " + c.name() + " (" + intervalBetween (n.pitch, c).name() + ")";
            }
        }
        return s;
    }

    std::vector<RawIssue> analyse (const CounterpointExercise& ex, const std::vector<CpNote>& line, bool complete,
                                   int* errors = nullptr, int* warnings = nullptr)
    {
        std::vector<RawIssue> raw;
        Checker c (ex, line, complete, &raw);
        c.run();
        if (errors) *errors = c.errors;
        if (warnings) *warnings = c.warnings;
        return raw;
    }
} // namespace

std::vector<CpIssue> checkCounterpoint (const CounterpointExercise& ex, const std::vector<CpNote>& line, bool complete)
{
    auto raw = analyse (ex, line, complete);
    std::stable_sort (raw.begin(), raw.end(), [] (const RawIssue& a, const RawIssue& b) { return a.bar < b.bar; });
    std::vector<CpIssue> issues;
    issues.reserve (raw.size());
    for (const auto& r : raw)
        issues.push_back ({ r.rule, r.severity, r.bar, r.notes, r.cantus, ruleTitle (r.rule, r.extra),
                            describe (ex, line, r), ruleExplanation (r.rule, ex.species, ex.above, r.extra) });
    return issues;
}

std::pair<int, int> countCounterpointIssues (const CounterpointExercise& ex, const std::vector<CpNote>& line, bool complete)
{
    Checker c (ex, line, complete, nullptr);
    c.run();
    return { c.errors, c.warnings };
}

int counterpointMark (const std::vector<CpIssue>& issues) noexcept
{
    int mark = 20;
    for (const auto& i : issues)
        mark -= i.severity == CpSeverity::error ? 3 : 1;
    return std::max (mark, 0);
}

std::pair<int, int> counterpointRange (const CounterpointExercise& ex)
{
    if (ex.cantus.empty())
        return { 28, 38 };
    int lo = ex.cantus.front().diatonic, hi = lo;
    for (const auto& p : ex.cantus)
    {
        lo = std::min (lo, p.diatonic);
        hi = std::max (hi, p.diatonic);
    }
    return ex.above ? std::pair { lo, hi + 9 } : std::pair { lo - 9, hi };
}

// -- Writing --------------------------------------------------------------------------------

namespace
{
    std::vector<int> lengthsAt (Species sp, int tick, int bars)
    {
        const int bar = tick / kCpTicksPerBar, pos = tick % kCpTicksPerBar;
        if (bar >= bars)
            return {};
        if (bar == bars - 1)
            return { kCpTicksPerBar - pos };
        switch (sp)
        {
            case Species::first:  return { kCpTicksPerBar - pos };
            case Species::second: return { 4 - pos % 4 };
            case Species::third:
                if (pos % 2 != 0) return { 1 };
                return bar == bars - 2 && pos % 4 == 0 ? std::vector<int> { 2, 4 } : std::vector<int> { 2 };
            case Species::fourth:
                if (pos == 4) return bar <= bars - 3 ? std::vector<int> { 8, 4 } : std::vector<int> { 4 };
                if (pos == 0) return { 4 };
                return { 4 - pos % 4 };
            case Species::fifth:
                switch (pos)
                {
                    case 0:  return { 4, 2 };
                    case 4:  return bar <= bars - 3 ? std::vector<int> { 4, 8, 2, 6 } : std::vector<int> { 4, 2 };
                    case 2:
                    case 6:  return { 2, 1 };
                    default: return { 1 };
                }
        }
        return {};
    }

    std::vector<CpPitch> candidatePitches (const CounterpointExercise& ex, int tick)
    {
        const auto [lo, hi] = counterpointRange (ex);
        const int bars = static_cast<int> (ex.cantus.size());
        const int bar = tick / kCpTicksPerBar;
        std::vector<CpPitch> v;
        for (int d = lo; d <= hi; ++d)
            v.push_back ({ d, 0 });
        const int leading = modN (modeFinalLetter (ex.mode) - 1, 7);
        if (needsRaisedLeadingTone (ex.mode) && bar >= bars - 3 && bar < bars - 1)
            for (int d = lo; d <= hi; ++d)
                if (modN (d, 7) == leading)
                    v.push_back ({ d, 1 });
        if (allowsBFlat (ex.mode))
            for (int d = lo; d <= hi; ++d)
                if (modN (d, 7) == 6)
                    v.push_back ({ d, -1 });
        return v;
    }

    class Writer
    {
    public:
        Writer (const CounterpointExercise& e, int variant)
            : ex (e), rng (static_cast<unsigned> (variant) * 2654435761u + 12345u),
              bars (static_cast<int> (e.cantus.size())), total (bars * kCpTicksPerBar)
        {
        }

        std::vector<CpNote> write (int startTick)
        {
            for (budget = 0; budget <= 6; ++budget)
            {
                nodes = 0;
                line.clear();
                if (search (startTick))
                    return line;
            }
            return {};
        }

    private:
        const CounterpointExercise& ex;
        std::mt19937 rng;
        const int bars, total;
        std::vector<CpNote> line;
        int budget = 0;
        long nodes = 0;
        static constexpr long kMaxNodes = 8000;

        bool search (int tick)
        {
            if (tick >= total)
            {
                const auto [errors, warnings] = countCounterpointIssues (ex, line, true);
                return errors == 0 && warnings <= budget;
            }
            auto lengths = lengthsAt (ex.species, tick, bars);
            if (ex.species == Species::fifth && lengths.size() > 1)
            {
                // Weighted shuffle: keep the usual values first more often.
                std::vector<std::pair<double, int>> keyed;
                for (std::size_t k = 0; k < lengths.size(); ++k)
                {
                    const double w = 1.0 / static_cast<double> (k + 1);
                    keyed.push_back ({ -std::pow (std::uniform_real_distribution<double> (0.0, 1.0) (rng), 1.0 / w), lengths[k] });
                }
                std::sort (keyed.begin(), keyed.end());
                for (std::size_t k = 0; k < lengths.size(); ++k)
                    lengths[k] = keyed[k].second;
            }
            for (const int len : lengths)
            {
                auto pitches = candidatePitches (ex, tick);
                const CpPitch* prev = line.empty() ? nullptr : &line.back().pitch;
                const int bar = tick / kCpTicksPerBar;
                const auto& cfNow = ex.cantus[(size_t) std::min (bar, bars - 1)];
                std::vector<std::pair<double, CpPitch>> ordered;
                for (const auto& p : pitches)
                {
                    double cost = std::uniform_real_distribution<double> (0.0, 1.8) (rng);
                    if (prev != nullptr)
                    {
                        const int g = std::abs (p.diatonic - prev->diatonic);
                        cost += g == 1 ? 0.0 : (g == 2 ? 1.0 : (g == 0 ? 3.0 : 1.5 + 0.5 * g));
                    }
                    else
                        cost += std::abs (p.diatonic - cfNow.diatonic - (ex.above ? 7 : -7)) * 0.3;
                    if (p.alter == -1)
                        cost += 1.5;
                    // Imperfect consonances on the downbeat are nicer; voices within a tenth sound together.
                    const auto iv = intervalBetween (p, cfNow);
                    cost += 0.4 * std::max (0, iv.generic - 9);
                    if (tick % kCpTicksPerBar == 0 && ! iv.isPerfect() && iv.isConsonant())
                        cost -= 0.5;
                    ordered.push_back ({ cost, p });
                }
                std::sort (ordered.begin(), ordered.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });

                for (const auto& [cost, p] : ordered)
                {
                    if (++nodes > kMaxNodes)
                        return false;
                    line.push_back ({ p, tick, len });
                    const auto [errors, warnings] = countCounterpointIssues (ex, line, false);
                    if (errors == 0 && warnings <= budget && search (tick + len))
                        return true;
                    line.pop_back();
                    if (nodes > kMaxNodes)
                        return false;
                }
            }
            return false;
        }
    };
} // namespace

std::vector<int> counterpointLengthsAt (const CounterpointExercise& ex, int tick)
{
    return lengthsAt (ex.species, tick, static_cast<int> (ex.cantus.size()));
}

std::vector<int> nextCounterpointLengths (const CounterpointExercise& ex, const std::vector<CpNote>& line, int startTick)
{
    return counterpointLengthsAt (ex, line.empty() ? startTick : line.back().end());
}

std::vector<CpPitch> possibleNextPitches (const CounterpointExercise& ex, const std::vector<CpNote>& line, int length,
                                          int startTick)
{
    const int tick = line.empty() ? startTick : line.back().end();
    const int total = static_cast<int> (ex.cantus.size()) * kCpTicksPerBar;
    std::vector<CpPitch> result;
    if (tick >= total || length <= 0 || ex.cantus.size() < 2)
        return result;
    auto trial = line;
    trial.push_back ({ {}, tick, std::min (length, total - tick) });
    const bool last = trial.back().end() >= total;
    for (const auto& p : candidatePitches (ex, tick))
    {
        trial.back().pitch = p;
        if (countCounterpointIssues (ex, trial, last).first == 0)
            result.push_back (p);
    }
    std::sort (result.begin(), result.end(), [] (const CpPitch& a, const CpPitch& b) { return isAbove (b, a); });
    return result;
}

std::vector<CpNote> writeCounterpoint (const CounterpointExercise& ex, int variant)
{
    if (ex.cantus.size() < 2)
        return {};
    // A half-bar rest first in the 4th species (the syncopes start on the weak beat), sometimes in the 2nd and 5th.
    int start = 0;
    if (ex.species == Species::fourth)
        start = kCpTicksPerBar / 2;
    else if ((ex.species == Species::second || ex.species == Species::fifth) && variant % 2 == 1)
        start = kCpTicksPerBar / 2;

    for (int attempt = 0; attempt < 6; ++attempt)
    {
        Writer w (ex, variant + attempt * 7919);
        if (auto line = w.write (start); ! line.empty())
            return line;
        if (ex.species != Species::fourth && attempt == 2)
            start = 0;
    }
    return {};
}

} // namespace mbox::theory
