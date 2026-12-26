#include "mbox/theory/EarTraining.h"
#include "mbox/i18n/Translation.h"

#include "mbox/theory/Chord.h"
#include "mbox/theory/Modes.h"
#include "mbox/theory/Scale.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>

namespace mbox::theory::ear
{

namespace
{
    double centsOf (int steps, int divisions) { return 1200.0 * steps / divisions; }

    std::string capitalised (std::string s)
    {
        if (! s.empty() && s[0] >= 'a' && s[0] <= 'z')
            s[0] = static_cast<char> (s[0] - 'a' + 'A');
        return s;
    }

    std::string centsText (double cents)
    {
        return std::to_string (static_cast<int> (std::lround (cents))) + " ¢";
    }

    std::string stepsText (int steps)
    {
        return trf ("{0} pas", std::to_string (steps));
    }

    void addUnique (std::vector<int>& list, int value)
    {
        if (std::find (list.begin(), list.end(), value) == list.end())
            list.push_back (value);
    }

    /** Steps of the 12-TET intervals `semitones`, realised in N divisions (closest steps, duplicates dropped). */
    std::vector<int> stepsOfSemitones (std::initializer_list<int> semitones, int divisions)
    {
        std::vector<int> out;
        for (const int s : semitones)
        {
            const int steps = s == 12 ? divisions : edo::fromSemitones (s, divisions);
            if (steps > 0)
                addUnique (out, steps);
        }
        return out;
    }

    /** Every step closest to a multiple of a quarter tone (50 cents), up to the octave: what the microtonal level asks. */
    std::vector<int> quarterToneSteps (int divisions)
    {
        std::vector<int> out;
        for (int q = 1; q <= 24; ++q)
        {
            const int steps = q == 24 ? divisions : edo::stepsFromCents (q * 50.0, divisions);
            if (steps > 0 && steps <= divisions)
                addUnique (out, steps);
        }
        return out;
    }

    // -- Intervals ----------------------------------------------------------------------------------

    std::vector<int> intervalSteps (int divisions, int level)
    {
        std::vector<int> steps;
        if (level <= 1)
            steps = stepsOfSemitones ({ 4, 5, 7, 12 }, divisions);
        else if (level == 2)
            steps = stepsOfSemitones ({ 2, 3, 4, 5, 7, 8, 9, 12 }, divisions);
        else
            steps = stepsOfSemitones ({ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 }, divisions);

        if (level >= 4)
            for (const int s : quarterToneSteps (divisions))
                addUnique (steps, s);

        // Tiny tunings (5-TET...) merge intervals: never fewer than two answers.
        for (int s = 1; static_cast<int> (steps.size()) < 2 && s <= divisions; ++s)
            addUnique (steps, s);

        std::sort (steps.begin(), steps.end());
        return steps;
    }

    Answer intervalAnswer (int steps, int divisions)
    {
        Answer a;
        a.id = "i" + std::to_string (steps);
        a.label = capitalised (intervalName (steps, divisions));
        const std::string code = steps == divisions ? std::string ("8") : modes::intervalLabel (steps, divisions);
        a.detail = code + " · " + stepsText (steps) + " · " + centsText (centsOf (steps, divisions));
        a.steps = { steps };
        return a;
    }

    // -- Chords -------------------------------------------------------------------------------------

    struct ChordDef
    {
        const char* id;
        const char* label;
        const char* symbol;
        std::vector<double> cents; // above the root
        std::vector<int> degrees;  // degree of each note (0 = root, 2 = third...), to spell it ("b5", not "#4")
    };

    /** Position on the chain of fifths of a 12-TET interval as a chord tone (b5 = -6 fifths, not #4 = +6). */
    int fifthsOf (int semitones, int degree)
    {
        switch (semitones)
        {
            case 0:  return 0;
            case 2:  return 2;
            case 3:  return -3;
            case 4:  return 4;
            case 5:  return -1;
            case 6:  return degree == 3 ? 6 : -6;
            case 7:  return 1;
            case 8:  return degree == 5 ? -4 : 8;
            case 9:  return degree == 6 ? -9 : 3;
            case 10: return -2;
            case 11: return 5;
            default: return 0;
        }
    }

    const std::vector<ChordDef>& chordDefs()
    {
        static const std::vector<ChordDef> defs {
            // Level 1
            { "major",      "Majeur",               "",       { 0, 400, 700 }, { 0, 2, 4 } },
            { "minor",      "Mineur",               "m",      { 0, 300, 700 }, { 0, 2, 4 } },
            // Level 2
            { "dim",        "Diminué",              "dim",    { 0, 300, 600 }, { 0, 2, 4 } },
            { "aug",        "Augmenté",             "aug",    { 0, 400, 800 }, { 0, 2, 4 } },
            // Level 3
            { "sus2",       "Sus2",                 "sus2",   { 0, 200, 700 }, { 0, 1, 4 } },
            { "sus4",       "Sus4",                 "sus4",   { 0, 500, 700 }, { 0, 3, 4 } },
            { "dom7",       "Septième de dominante", "7",     { 0, 400, 700, 1000 }, { 0, 2, 4, 6 } },
            { "maj7",       "Septième majeure",     "maj7",   { 0, 400, 700, 1100 }, { 0, 2, 4, 6 } },
            { "min7",       "Mineur 7",             "m7",     { 0, 300, 700, 1000 }, { 0, 2, 4, 6 } },
            { "halfdim7",   "Demi-diminué",         "m7b5",   { 0, 300, 600, 1000 }, { 0, 2, 4, 6 } },
            { "dim7",       "Septième diminuée",    "dim7",   { 0, 300, 600, 900 }, { 0, 2, 4, 6 } },
            { "minmaj7",    "Mineur majeur 7",      "mMaj7",  { 0, 300, 700, 1100 }, { 0, 2, 4, 6 } },
            // Level 4: microtonal (only where the tuning has these steps)
            { "neutral",    "Neutre",               "n",      { 0, 350, 700 }, { 0, 2, 4 } },
            { "subminor",   "Sous-mineur (6:7:9)",  "",       { 0, 266.9, 702 }, { 0, 2, 4 } },
            { "supermajor", "Sur-majeur (7:9)",     "",       { 0, 435.1, 702 }, { 0, 2, 4 } },
            { "harm7",      "Septième harmonique (4:5:6:7)", "", { 0, 386.3, 702, 968.8 }, { 0, 2, 4, 6 } },
        };
        return defs;
    }

    std::vector<int> chordStepsIn (const ChordDef& def, int divisions)
    {
        // Chords of whole semitones are spelled on the tuning's chain of fifths when it has a usable one
        // (the 19-TET diminished fifth is 10 steps, 632 cents, not the augmented fourth 9 steps): that is
        // how meantone tunings play them. Elsewhere, and for the microtonal chords, the closest steps.
        std::vector<int> steps;
        // Usable = meantone-like (fifth no wider than 12-TET's): elsewhere (22, 41, 53-TET) the chain of fifths
        // gives Pythagorean thirds, and the closest steps are the 5/4 the tuning is chosen for.
        const int fifth = edo::fifth (divisions);
        bool byFifths = centsOf (fifth, divisions) <= 700.0 + 1e-6;
        for (std::size_t k = 0; byFifths && k < def.cents.size(); ++k)
        {
            const double c = def.cents[k];
            const int semis = static_cast<int> (std::lround (c / 100.0));
            if (std::abs (c - semis * 100.0) > 1e-6)
            {
                byFifths = false;
                break;
            }
            int st = modN (fifthsOf (semis, def.degrees[k]) * fifth, divisions);
            if (! steps.empty())
                while (st <= steps.back())
                    st += divisions;
            if (std::abs (centsOf (st, divisions) - c) > 60.0)
            {
                byFifths = false;
                break;
            }
            steps.push_back (st);
        }
        if (byFifths)
            return steps;

        steps.clear();
        for (const double c : def.cents)
            steps.push_back (edo::stepsFromCents (c, divisions));
        return steps;
    }

    bool validChord (const std::vector<int>& steps)
    {
        for (std::size_t i = 1; i < steps.size(); ++i)
            if (steps[i] <= steps[i - 1])
                return false;
        return true;
    }

    std::vector<Answer> chordAnswers (int divisions, int level)
    {
        const std::array<std::size_t, 4> ends { 2, 4, 12, 16 };
        const std::size_t end = ends[static_cast<std::size_t> (std::clamp (level, 1, 4) - 1)];
        std::vector<Answer> out;
        std::set<std::vector<int>> seen;
        const auto& defs = chordDefs();
        for (std::size_t i = 0; i < end && i < defs.size(); ++i)
        {
            auto steps = chordStepsIn (defs[i], divisions);
            if (! validChord (steps) || ! seen.insert (steps).second)
                continue; // merged with another quality in this tuning
            if (i >= 12)
            {
                // A microtonal chord must not be a 12-TET third in disguise (19-TET's neutral third is its major third).
                const int minorThird = edo::fromSemitones (3, divisions), majorThird = edo::fromSemitones (4, divisions);
                if (steps[1] == minorThird || steps[1] == majorThird)
                {
                    if (defs[i].cents.size() < 4 || steps[3] == edo::fromSemitones (10, divisions))
                        continue;
                }
            }
            Answer a;
            a.id = std::string ("c:") + defs[i].id;
            a.label = tr (defs[i].label);
            std::string labels;
            for (std::size_t k = 0; k < steps.size(); ++k)
                labels += (k ? " " : "") + (k == 0 ? std::string ("1") : modes::intervalLabel (steps[k], divisions, defs[i].degrees[k]));
            a.detail = labels;
            if (*defs[i].symbol)
                a.detail = std::string (defs[i].symbol) + " · " + labels;
            a.steps = steps;
            out.push_back (std::move (a));
        }
        return out;
    }

    // -- Degrees ------------------------------------------------------------------------------------

    const std::array<const char*, 7> kDegreeNames { "tonique", "sus-tonique", "médiante", "sous-dominante",
                                                    "dominante", "sus-dominante", "sensible" };

    std::vector<int> keySteps (int divisions, bool minor)
    {
        return (minor ? scales::naturalMinor : scales::major).stepsIn (divisions);
    }

    std::vector<int> chordScaleSteps (int divisions, bool minor)
    {
        // Harmonic minor for the chords: the dominant is major, it leads to the tonic.
        return (minor ? scales::harmonicMinor : scales::major).stepsIn (divisions);
    }

    /** Degree answers. Levels 1-2 are diatonic (by degree, `steps` depend on the mode); 3-4 chromatic (by steps). */
    std::vector<Answer> degreeAnswers (int divisions, int level, bool minor)
    {
        std::vector<Answer> out;
        if (level <= 2)
        {
            const auto steps = keySteps (divisions, minor);
            const std::vector<int> indices = level <= 1 ? std::vector<int> { 0, 2, 4 } : std::vector<int> { 0, 1, 2, 3, 4, 5, 6 };
            for (const int d : indices)
            {
                Answer a;
                a.id = "d" + std::to_string (d + 1);
                const std::string name = (d == 6 && minor) ? std::string (tr ("sous-tonique")) : std::string (tr (kDegreeNames[static_cast<std::size_t> (d)]));
                a.label = std::to_string (d + 1) + " (" + name + ")";
                const int s = steps[static_cast<std::size_t> (d)];
                a.detail = modes::intervalLabel (s, divisions, d) + " · " + stepsText (s) + " · " + centsText (centsOf (s, divisions));
                a.steps = { s };
                out.push_back (std::move (a));
            }
            return out;
        }

        std::vector<int> steps = stepsOfSemitones ({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, divisions);
        if (std::find (steps.begin(), steps.end(), 0) == steps.end())
            steps.insert (steps.begin(), 0);
        if (level >= 4)
            for (const int s : quarterToneSteps (divisions))
                if (s < divisions)
                    addUnique (steps, s);
        std::sort (steps.begin(), steps.end());
        for (const int s : steps)
        {
            Answer a;
            a.id = "s" + std::to_string (s);
            a.label = s == 0 ? std::string ("1") : modes::intervalLabel (s, divisions);
            a.detail = (s == 0 ? std::string (tr ("tonique")) : intervalName (s, divisions)) + " · " + stepsText (s) + " · "
                     + centsText (centsOf (s, divisions));
            a.steps = { s };
            out.push_back (std::move (a));
        }
        return out;
    }

    // -- Cadences -----------------------------------------------------------------------------------

    struct CadenceDef
    {
        Cadence cadence;
        const char* id;
        const char* label;
        const char* detail;
        std::vector<std::pair<int, int>> chords; // (degree index, bass index)
        const char* major;                       // roman numerals, major key
        const char* minor;                       // roman numerals, minor key
    };

    const std::vector<CadenceDef>& cadenceDefs()
    {
        static const std::vector<CadenceDef> defs {
            { Cadence::perfect,   "perfect",   "Parfaite",     "V → I, repos conclusif",       { { 0, 0 }, { 3, 0 }, { 4, 0 }, { 0, 0 } }, "I IV V I",  "i iv V i" },
            { Cadence::half,      "half",      "Demi-cadence", "… → V, suspensive",            { { 0, 0 }, { 5, 0 }, { 3, 0 }, { 4, 0 } }, "I vi IV V", "i VI iv V" },
            { Cadence::plagal,    "plagal",    "Plagale",      "IV → I, « amen »",             { { 0, 0 }, { 5, 0 }, { 3, 0 }, { 0, 0 } }, "I vi IV I", "i VI iv i" },
            { Cadence::deceptive, "deceptive", "Rompue",       "V → vi, attente déçue",        { { 0, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 } }, "I IV V vi", "i iv V VI" },
            { Cadence::imperfect, "imperfect", "Imparfaite",   "V → I6, tonique renversée",    { { 0, 0 }, { 3, 0 }, { 4, 0 }, { 0, 1 } }, "I IV V I6", "i iv V i6" },
            { Cadence::phrygian,  "phrygian",  "Phrygienne",   "iv6 → V en mineur",            { { 0, 0 }, { 5, 0 }, { 3, 1 }, { 4, 0 } }, "i VI iv6 V", "i VI iv6 V" },
        };
        return defs;
    }

    const CadenceDef& cadenceDef (Cadence c)
    {
        for (const auto& d : cadenceDefs())
            if (d.cadence == c)
                return d;
        return cadenceDefs().front();
    }

    std::vector<Answer> cadenceAnswers (int level)
    {
        const std::array<std::size_t, 3> ends { 2, 4, 6 };
        const std::size_t end = ends[static_cast<std::size_t> (std::clamp (level, 1, 3) - 1)];
        std::vector<Answer> out;
        for (std::size_t i = 0; i < end; ++i)
        {
            const auto& d = cadenceDefs()[i];
            Answer a;
            a.id = std::string ("k:") + d.id;
            a.label = tr (d.label);
            a.detail = tr (d.detail);
            a.cadence = d.cadence;
            out.push_back (std::move (a));
        }
        return out;
    }

    /** Triad on a degree of a 7-note scale, as steps above the tonic (going past the octave if needed). */
    std::vector<int> triadOn (const std::vector<int>& scale, int degree, int divisions)
    {
        std::vector<int> out;
        for (int k = 0; k < 3; ++k)
        {
            const int d = degree + 2 * k;
            out.push_back (scale[static_cast<std::size_t> (d % 7)] + divisions * (d / 7));
        }
        return out;
    }

    std::vector<std::vector<int>> cadenceChords (Cadence c, int tonicNote, bool minor, int divisions)
    {
        if (c == Cadence::phrygian)
            minor = true;
        const auto scale = chordScaleSteps (divisions, minor);
        std::vector<std::pair<std::vector<int>, int>> chords;
        for (const auto& [degree, bass] : cadenceDef (c).chords)
            chords.push_back ({ triadOn (scale, degree, divisions), bass });
        return voiceChords (chords, tonicNote, divisions);
    }

    std::vector<Sound> keyContext (int tonicNote, bool minor, int divisions)
    {
        const auto scale = chordScaleSteps (divisions, minor);
        std::vector<std::pair<std::vector<int>, int>> chords;
        for (const int degree : { 0, 3, 4, 0 })
            chords.push_back ({ triadOn (scale, degree, divisions), 0 });
        const auto voiced = voiceChords (chords, tonicNote, divisions);
        std::vector<Sound> out;
        for (std::size_t i = 0; i < voiced.size(); ++i)
            out.push_back ({ voiced[i], static_cast<double> (i), i + 1 == voiced.size() ? 1.5 : 1.0 });
        return out;
    }

    // -- Sounds -------------------------------------------------------------------------------------

    std::vector<Sound> buildSounds (const Question& q, const Answer& a)
    {
        const int n = q.divisions;
        std::vector<Sound> out;
        switch (q.exercise)
        {
            case Exercise::interval:
            {
                const int s = a.steps.empty() ? 0 : a.steps[0];
                const int low = q.root, high = q.root + s;
                if (q.direction == Direction::harmonic)
                    out.push_back ({ { low, high }, 0.0, 2.0 });
                else if (q.direction == Direction::descending)
                {
                    out.push_back ({ { high }, 0.0, 1.0 });
                    out.push_back ({ { low }, 1.0, 1.5 });
                }
                else
                {
                    out.push_back ({ { low }, 0.0, 1.0 });
                    out.push_back ({ { high }, 1.0, 1.5 });
                }
                break;
            }
            case Exercise::chord:
            {
                std::vector<int> notes;
                for (const int s : a.steps)
                    notes.push_back (q.root + s);
                const int inversion = std::min (q.inversion, static_cast<int> (notes.size()) - 1);
                for (int i = 0; i < inversion; ++i)
                    notes[static_cast<std::size_t> (i)] += n;
                std::sort (notes.begin(), notes.end());
                double t = 0.0;
                if (q.arpeggiate)
                {
                    for (std::size_t i = 0; i < notes.size(); ++i)
                        out.push_back ({ { notes[i] }, 0.5 * static_cast<double> (i), 0.5 * static_cast<double> (notes.size() - i) });
                    t = 0.5 * static_cast<double> (notes.size()) + 0.25;
                }
                out.push_back ({ notes, t, 2.5 });
                break;
            }
            case Exercise::degree:
                out.push_back ({ { q.root + (a.steps.empty() ? 0 : a.steps[0]) }, 0.0, 2.0 });
                break;
            case Exercise::cadence:
            {
                const auto chords = cadenceChords (a.cadence, q.root, q.minor, n);
                for (std::size_t i = 0; i < chords.size(); ++i)
                    out.push_back ({ chords[i], static_cast<double> (i), i + 1 == chords.size() ? 2.0 : 1.0 });
                break;
            }
        }
        return out;
    }

    int pickWeighted (const std::vector<Answer>& pool, std::mt19937& rng, const Stats* stats, const std::string& previousId)
    {
        std::vector<double> weights;
        for (const auto& a : pool)
        {
            double w = stats != nullptr ? stats->weight (a.id) : 1.0;
            if (pool.size() > 2 && a.id == previousId)
                w = 0.0;
            weights.push_back (w);
        }
        if (std::all_of (weights.begin(), weights.end(), [] (double w) { return w <= 0.0; }))
            std::fill (weights.begin(), weights.end(), 1.0);
        std::discrete_distribution<int> dist (weights.begin(), weights.end());
        return dist (rng);
    }

    int randomInt (std::mt19937& rng, int lo, int hi)
    {
        if (hi < lo)
            return lo;
        return std::uniform_int_distribution<int> (lo, hi) (rng);
    }

    /**
        A random note in [lo, hi] among the 12 usual pitch classes realised in the tuning (C, C#, D... at
        their closest steps), so that roots read simply in N-TET too; any note when none fits.
    */
    int randomRoot (std::mt19937& rng, int lo, int hi, int divisions)
    {
        std::vector<int> candidates;
        for (int note = lo; note <= hi; ++note)
            for (int semis = 0; semis < 12; ++semis)
                if (modN (note, divisions) == edo::fromSemitones (semis, divisions))
                {
                    candidates.push_back (note);
                    break;
                }
        if (candidates.empty())
            return randomInt (rng, lo, hi);
        return candidates[static_cast<std::size_t> (randomInt (rng, 0, static_cast<int> (candidates.size()) - 1))];
    }

    /** Tonic note near middle C (the octave from a fifth below it to a fourth above). */
    int tonicNoteOf (int tonicStep, int divisions)
    {
        const int middleC = 5 * divisions;
        const int v = modN (tonicStep, divisions);
        return middleC + v - (v > edo::fromSemitones (5, divisions) ? divisions : 0);
    }
} // namespace

// -- Stats ------------------------------------------------------------------------------------------

void Stats::record (const std::string& correctId, const std::string& chosenId)
{
    auto& e = entries[correctId];
    ++e.attempts;
    ++totalCount;
    if (correctId == chosenId)
    {
        ++e.correct;
        ++correctCount;
        best = std::max (best, ++currentStreak);
    }
    else
    {
        currentStreak = 0;
        ++mistakes[{ correctId, chosenId }];
    }
}

void Stats::reset()
{
    *this = Stats {};
}

Stats::Entry Stats::entry (const std::string& id) const
{
    const auto it = entries.find (id);
    return it == entries.end() ? Entry {} : it->second;
}

double Stats::weight (const std::string& id) const
{
    const auto e = entry (id);
    const double errorRate = (e.attempts - e.correct + 1.0) / (e.attempts + 2.0);
    return 1.0 + 4.0 * errorRate;
}

std::vector<std::pair<std::pair<std::string, std::string>, int>> Stats::confusions (int maxCount) const
{
    std::vector<std::pair<std::pair<std::string, std::string>, int>> out (mistakes.begin(), mistakes.end());
    std::stable_sort (out.begin(), out.end(), [] (const auto& a, const auto& b) { return a.second > b.second; });
    if (static_cast<int> (out.size()) > maxCount)
        out.resize (static_cast<std::size_t> (std::max (0, maxCount)));
    return out;
}

// -- Questions --------------------------------------------------------------------------------------

double Question::contextBeats() const
{
    double end = 0.0;
    for (const auto& s : context)
        end = std::max (end, s.start + s.length);
    return context.empty() ? 0.0 : end + 0.5;
}

std::string exerciseName (Exercise e)
{
    switch (e)
    {
        case Exercise::interval: return tr ("Intervalles");
        case Exercise::chord:    return tr ("Accords");
        case Exercise::degree:   return tr ("Degrés");
        case Exercise::cadence:  return tr ("Cadences");
    }
    return {};
}

std::string levelName (int level)
{
    switch (level)
    {
        case 1:  return tr ("Débutant");
        case 2:  return tr ("Intermédiaire");
        case 3:  return tr ("Avancé");
        default: return tr ("Microtonal");
    }
}

int levelCount (Exercise e, int divisions)
{
    divisions = clampDivisions (divisions);
    if (e == Exercise::cadence || divisions == 12)
        return 3;
    return answersFor (e, divisions, 4).size() > answersFor (e, divisions, 3).size() ? 4 : 3;
}

std::vector<Answer> answersFor (Exercise e, int divisions, int level)
{
    divisions = clampDivisions (divisions);
    level = std::clamp (level, 1, 4);
    switch (e)
    {
        case Exercise::interval:
        {
            std::vector<Answer> out;
            for (const int s : intervalSteps (divisions, level))
                out.push_back (intervalAnswer (s, divisions));
            // Tunings off the chain of fifths (22-TET...) can spell two steps alike: tell them apart by their size.
            std::vector<std::string> labels;
            for (const auto& a : out)
                labels.push_back (a.label);
            for (auto& a : out)
                if (std::count (labels.begin(), labels.end(), a.label) > 1)
                    a.label += " (" + centsText (centsOf (a.steps[0], divisions)) + ")";
            return out;
        }
        case Exercise::chord:   return chordAnswers (divisions, level);
        case Exercise::degree:  return degreeAnswers (divisions, level, false);
        case Exercise::cadence: return cadenceAnswers (level);
    }
    return {};
}

Question makeQuestion (const Settings& settings, std::mt19937& rng, const Stats* stats, const std::string& previousId)
{
    Question q;
    q.exercise = settings.exercise;
    q.divisions = clampDivisions (settings.divisions);
    const int n = q.divisions;
    const int middleC = 5 * n;
    const int level = std::clamp (settings.level, 1, levelCount (settings.exercise, n));

    q.minor = settings.minor;
    int tonicStep = settings.tonic.convertedTo (n).value();
    if (settings.randomKey)
    {
        tonicStep = modN (randomRoot (rng, 0, n - 1, n), n);
        q.minor = randomInt (rng, 0, 1) == 1;
    }

    q.choices = settings.exercise == Exercise::degree ? degreeAnswers (n, level, q.minor)
                                                      : answersFor (settings.exercise, n, level);
    if (q.choices.empty())
        return q;
    q.correct = pickWeighted (q.choices, rng, stats, previousId);
    const Answer& a = q.choices[static_cast<std::size_t> (q.correct)];

    switch (settings.exercise)
    {
        case Exercise::interval:
        {
            q.direction = settings.direction;
            if (q.direction == Direction::mixed)
                q.direction = static_cast<Direction> (randomInt (rng, 0, 2));
            const int s = a.steps[0];
            q.root = randomRoot (rng, middleC - n, std::max (middleC - n, middleC + n - s), n);
            break;
        }
        case Exercise::chord:
        {
            q.arpeggiate = settings.arpeggiate;
            q.root = randomRoot (rng, middleC - n / 2, middleC + n / 3, n);
            q.inversion = settings.inversions ? randomInt (rng, 0, static_cast<int> (a.steps.size()) - 1) : 0;
            break;
        }
        case Exercise::degree:
            q.root = tonicNoteOf (tonicStep, n);
            q.context = keyContext (q.root, q.minor, n);
            break;
        case Exercise::cadence:
            q.root = tonicNoteOf (tonicStep, n);
            break;
    }

    q.sounds = buildSounds (q, a);
    return q;
}

std::vector<Sound> soundsFor (const Question& q, int choiceIndex)
{
    if (choiceIndex < 0 || choiceIndex >= static_cast<int> (q.choices.size()))
        return {};
    return buildSounds (q, q.choices[static_cast<std::size_t> (choiceIndex)]);
}

std::string cadenceNumerals (Cadence c, bool minor)
{
    const auto& d = cadenceDef (c);
    std::string out;
    for (const char* p = (minor || c == Cadence::phrygian) ? d.minor : d.major; *p != 0; ++p)
        out += *p == ' ' ? std::string (" – ") : std::string (1, *p);
    return out;
}

// -- Interval names ---------------------------------------------------------------------------------

std::string intervalName (int steps, int divisions)
{
    divisions = clampDivisions (divisions);
    if (steps == 0)
        return tr ("unisson");
    if (steps == divisions)
        return tr ("octave");
    if (steps > divisions)
        return trf ("{0} + octave", intervalName (steps - divisions, divisions));
    if (steps < 0)
        return intervalName (-steps, divisions);

    const double cents = centsOf (steps, divisions);
    if (divisions % 12 == 0 && std::abs (cents - 600.0) < 1.0)
        return tr ("triton");

    const std::string label = modes::intervalLabel (steps, divisions);

    // Split "½b3-29¢" into accidentals "½b", degree 3 and the rest "-29¢".
    std::size_t digit = 0;
    while (digit < label.size() && ! (label[digit] >= '1' && label[digit] <= '9'))
        ++digit;
    if (digit >= label.size())
        return label;
    const std::string acc = label.substr (0, digit);
    const int degree = label[digit] - '0';
    std::string rest = label.substr (digit + 1);

    static const std::array<const char*, 8> ordinals { "unisson", "seconde", "tierce", "quarte",
                                                       "quinte", "sixte", "septième", "octave" };
    if (degree < 1 || degree > 8)
        return label;

    const std::string half = "½";
    std::string quality;
    const bool perfect = degree == 1 || degree == 4 || degree == 5 || degree == 8;
    if (degree == 1)
    {
        if (acc == half + "#")
            return trf ("quart de ton{0}", rest.empty() ? std::string() : " (" + rest + ")");
        if (acc == "#")
            return trf ("unisson augmenté{0}", rest.empty() ? std::string() : " (" + rest + ")");
        return label;
    }
    if (perfect)
    {
        if (acc.empty())             quality = tr ("juste");
        else if (acc == "b")         quality = tr ("diminuée");
        else if (acc == "#")         quality = tr ("augmentée");
        else if (acc == "bb")        quality = tr ("sous-diminuée");
        else if (acc == "##")        quality = tr ("sur-augmentée");
        else if (acc == half + "b")  quality = tr ("juste basse");
        else if (acc == half + "#")  quality = tr ("juste haute");
        else return label;
    }
    else
    {
        if (acc.empty())             quality = tr ("majeure");
        else if (acc == "b")         quality = tr ("mineure");
        else if (acc == half + "b")  quality = tr ("neutre");
        else if (acc == "#")         quality = tr ("augmentée");
        else if (acc == "bb")        quality = tr ("diminuée");
        else if (acc == half + "#")  quality = tr ("sur-majeure");
        else if (acc == "b" + half + "b" || acc == half + "bb") quality = tr ("sous-mineure");
        else return label;
    }
    std::string name = trf ("{0} {1}@@intervalle", tr (ordinals[static_cast<std::size_t> (degree - 1)]), quality); // "major third" in English
    if (! rest.empty())
        name += " (" + rest + ")";
    return name;
}

// -- Voicing ----------------------------------------------------------------------------------------

std::vector<std::vector<int>> voiceChords (const std::vector<std::pair<std::vector<int>, int>>& chords,
                                           int tonicNote, int divisions)
{
    const int n = clampDivisions (divisions);
    const int middleC = 5 * n;
    std::vector<std::vector<int>> out;
    int previousBass = middleC - n + n / 4;
    std::vector<int> previousUpper;

    for (const auto& [steps, bassIndex] : chords)
    {
        if (steps.empty())
        {
            out.push_back ({});
            continue;
        }
        std::vector<int> pcs;
        for (const int s : steps)
            addUnique (pcs, modN (tonicNote + s, n));
        const int bassPc = modN (tonicNote + steps[static_cast<std::size_t> (std::clamp (bassIndex, 0, static_cast<int> (steps.size()) - 1))], n);

        // Bass: the closest to the previous one, from about an octave and a half below middle C up to a fourth below it.
        int bass = previousBass;
        int bestDistance = std::numeric_limits<int>::max();
        for (int note = middleC - 2 * n; note < middleC; ++note)
        {
            if (modN (note, n) != bassPc || note < middleC - n - n / 2 || note > middleC - n / 4)
                continue;
            const int d = std::abs (note - previousBass);
            if (d < bestDistance)
            {
                bestDistance = d;
                bass = note;
            }
        }

        // Upper voices: every close position starting around middle C, the one moving least.
        std::vector<int> bestUpper;
        double bestCost = std::numeric_limits<double>::max();
        for (int start = middleC - n / 2; start <= middleC + n / 2; ++start)
        {
            if (std::find (pcs.begin(), pcs.end(), modN (start, n)) == pcs.end() || start <= bass)
                continue;
            std::vector<int> others;
            for (const int pc : pcs)
                if (pc != modN (start, n))
                    others.push_back (pc);
            std::sort (others.begin(), others.end(), [&] (int a, int b) { return modN (a - start, n) < modN (b - start, n); });
            std::vector<int> upper { start };
            for (const int pc : others)
                upper.push_back (start + modN (pc - start, n));

            double cost = 0.0;
            if (previousUpper.size() == upper.size())
                for (std::size_t i = 0; i < upper.size(); ++i)
                    cost += std::abs (upper[i] - previousUpper[i]);
            else
            {
                double mean = 0.0;
                for (const int u : upper)
                    mean += u;
                mean /= static_cast<double> (upper.size());
                cost = std::abs (mean - (middleC + n / 3.0));
            }
            if (cost < bestCost - 1e-9)
            {
                bestCost = cost;
                bestUpper = upper;
            }
        }

        std::vector<int> chord { bass };
        chord.insert (chord.end(), bestUpper.begin(), bestUpper.end());
        std::sort (chord.begin(), chord.end());
        out.push_back (chord);
        previousBass = bass;
        previousUpper = bestUpper;
    }
    return out;
}

} // namespace mbox::theory::ear
