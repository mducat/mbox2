#include "mbox/theory/UpperStructures.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace mbox::theory
{

namespace
{
    int semitoneOf (int steps, int divisions)
    {
        return static_cast<int> (std::lround (modN (steps, divisions) * 12.0 / divisions)) % 12;
    }

    using Semitones = std::array<bool, 12>;

    Semitones semitonesOf (const Chord& chord)
    {
        Semitones has {};
        for (const int s : chord.steps())
            has[static_cast<std::size_t> (semitoneOf (s, chord.divisions()))] = true;
        return has;
    }

    bool isDominant (const Semitones& has) { return has[4] && has[10]; }

    /** The tensions a chord bears without changing its function (semitones above the root). */
    std::vector<int> availableTensions (const Semitones& has)
    {
        if (isDominant (has))
            return has[8] ? std::vector<int> { 1, 2, 3, 6 } : std::vector<int> { 1, 2, 3, 6, 8, 9 };
        if (has[4])
            return has[8] ? std::vector<int> { 2, 6, 11 } : std::vector<int> { 2, 6, 9 };
        if (has[3] && has[6])
            return has[10] ? std::vector<int> { 2, 5, 8 } : std::vector<int> { 2, 5, 8, 11 };
        if (has[3])
            return { 2, 5, 9 };
        if (has[5])
            return { 2, 9, 10 }; // sus4: F over G is G9sus4
        return {};
    }

    /** The seventh chord a triad stands for once a structure is stacked on it. */
    Chord withSeventh (const Chord& chord, const ChordScaleContext& context)
    {
        const auto& q = chord.quality();
        if (&q == &chords::major)
            return Chord (chord.root(), context.target ? chords::dominant7 : chords::major7);
        if (&q == &chords::minor)
            return Chord (chord.root(), chords::minor7);
        return chord;
    }

    /** Degree of a note over the chord: "3", "b7", "#11", "13"... */
    std::string degreeLabel (int semitone, const Semitones& has)
    {
        const auto at = static_cast<std::size_t> (semitone);
        switch (semitone)
        {
            case 0:  return "1";
            case 1:  return "b9";
            case 2:  return has[at] && ! has[3] && ! has[4] ? "2" : "9";
            case 3:  return has[4] ? "#9" : "b3";
            case 4:  return "3";
            case 5:  return has[at] ? "4" : "11";
            case 6:  return has[at] ? "b5" : "#11";
            case 7:  return "5";
            case 8:  return has[at] ? "#5" : "b13";
            case 9:  return ! has[at] ? "13" : has[6] ? "bb7" : "6";
            case 10: return "b7";
            default: return "7";
        }
    }

    /** "G13(b9)": the chord's name once the added tensions are in. */
    std::string extendedSuffix (const Chord& chord, const Semitones& has, const std::vector<int>& added)
    {
        const auto adds = [&] (int s) { return std::find (added.begin(), added.end(), s) != added.end(); };
        const std::string plain (chord.quality().symbol);
        std::vector<std::string> alterations;
        std::string base = plain;

        const bool sharpFifth = has[4] && has[8], flatFifth = has[3] && has[6];
        const bool sixth = has[9] && ! flatFifth;
        const bool suspended = has[5] && ! has[3] && ! has[4];

        if (suspended)
        {
            // The added seventh names the chord: 7sus4, 9sus4, 13sus4.
            if (adds (10))
                return std::string (adds (9) ? "13" : adds (2) ? "9" : "7") + "sus4";
            for (const int s : added)
                alterations.push_back (degreeLabel (s, has));
        }
        else if (sharpFifth || flatFifth)
        {
            if (sharpFifth && has[10])
                base = "7", alterations.push_back ("#5");
            else if (sharpFifth && adds (11))
                base = "maj7", alterations.push_back ("#5");
            for (const int s : { 1, 2, 3, 5, 6, 8, 11 })
                if (adds (s) && ! (s == 11 && sharpFifth))
                    alterations.push_back (s == 11 ? "maj7" : degreeLabel (s, has));
        }
        else if (sixth)
        {
            base = plain + (adds (2) ? "/9" : "");
            for (const int s : { 5, 6 })
                if (adds (s))
                    alterations.push_back (degreeLabel (s, has));
        }
        else
        {
            // The highest natural tension takes the place of the 7.
            const char* number = adds (9) ? "13" : adds (5) && has[3] ? "11" : adds (2) ? "9" : "7";
            if (const auto seven = base.find ('7'); seven != std::string::npos)
                base.replace (seven, 1, number);
            for (const int s : { 1, 3, 6, 8 })
                if (adds (s))
                    alterations.push_back (degreeLabel (s, has));
        }

        if (alterations.empty())
            return base;
        std::string list;
        for (const auto& a : alterations)
            list += (list.empty() ? "" : ",") + a;
        return base + "(" + list + ")";
    }

    // -- Spelling --------------------------------------------------------------

    SpelledPitchClass spellRoot (const Chord& chord, const Key& key)
    {
        const auto pc = chord.root().convertedTo (kDefaultDivisions);
        const auto spelled = SpelledKey::fromPitchClass (key.tonic.convertedTo (kDefaultDivisions), key.mode == Mode::Minor).spellDegree (pc);
        // A double accidental has no place in a chord symbol: G, not Fx.
        return std::abs (spelled.alter) > 1 ? SpelledKey::fromPitchClass (pc, false).tonic : spelled;
    }

    // -- N-TET -------------------------------------------------------------------

    /**
        The triad `semitone`s above the chord root, on the step where the notes
        it shares with the chord are the chord's own steps; nothing when the
        tuning has no such step.
    */
    std::optional<Chord> placeTriad (const Chord& chord, const Semitones& has, int semitone, const ChordQuality& quality)
    {
        const int n = chord.divisions();
        const int nearest = edo::fromSemitones (semitone, n);
        const auto own = chord.pitchClasses();
        for (const int offset : { 0, -1, 1, -2, 2 })
        {
            const int step = nearest + offset;
            if (semitoneOf (step, n) != semitone)
                continue;
            const Chord triad (chord.root().transposed (step), quality);
            bool fits = true;
            const auto steps = triad.steps();
            for (std::size_t i = 0; i < steps.size(); ++i)
            {
                const int semi = (semitone + quality.intervals[i]) % 12;
                const auto pc = triad.root().transposed (steps[i]);
                if (has[static_cast<std::size_t> (semi)] != own.contains (pc))
                    fits = false;
            }
            if (fits)
                return triad;
        }
        return std::nullopt;
    }

    // -- Voicing -----------------------------------------------------------------

    int scaled (int midi, int divisions) { return static_cast<int> (std::lround (midi * divisions / 12.0)); }

    /** Lowest note of class `pc` at or above `from`. */
    int atOrAbove (PitchClass pc, int from)
    {
        return from + modN (pc.value() - from, pc.divisions());
    }

    int bassFor (const Chord& chord, std::optional<int> wanted)
    {
        const int n = chord.divisions();
        if (wanted && chord.pitchClasses().contains (PitchClass::fromNote (*wanted, n)))
        {
            // Low enough for a left hand and a triad above it.
            int bass = *wanted;
            while (bass > scaled (57, n))
                bass -= n;
            return bass;
        }
        return atOrAbove (chord.root(), scaled (43, n));
    }

    /** "/B" when the bass is not the root. */
    std::string slashBass (const Chord& chord, const SpelledPitchClass& root, int bass)
    {
        const auto steps = chord.steps();
        const auto names = spellChord (Chord (root.pitchClass(), chord.quality()), root);
        for (std::size_t i = 1; i < steps.size() && i < names.size(); ++i)
            if (chord.root().transposed (steps[i]) == PitchClass::fromNote (bass, chord.divisions()))
                return "/" + names[i].name();
        return {};
    }

    /** Bass and left hand: `classes` stacked in the order given, kept out of the mud. */
    std::vector<int> leftHand (int bass, const std::vector<PitchClass>& classes, int lowest)
    {
        std::vector<int> notes { bass };
        for (const auto pc : classes)
            notes.push_back (atOrAbove (pc, std::max (notes.back() + 1, lowest)));
        return notes;
    }

    std::vector<std::vector<int>> stack (const std::vector<int>& left, const Chord& triad)
    {
        const int n = triad.divisions();
        // Clear of the left hand, and in the register where close triads ring.
        const int from = std::max (left.back() + 1, scaled (60, n));
        std::vector<PitchClass> classes;
        for (const int s : triad.steps())
            classes.push_back (triad.root().transposed (s));

        std::vector<std::vector<int>> out;
        for (std::size_t r = 0; r < classes.size(); ++r)
        {
            auto notes = left;
            for (std::size_t k = 0; k < classes.size(); ++k)
                notes.push_back (atOrAbove (classes[(r + k) % classes.size()], k == 0 ? from : notes.back() + 1));
            out.push_back (std::move (notes));
        }
        std::sort (out.begin(), out.end(), [] (const auto& a, const auto& b) { return a.back() < b.back(); });
        return out;
    }

    /**
        The chord under the triad, as low as it stays clear: the bass, then the
        other notes in close position from D3. `complete` keeps the perfect
        fifth of a seventh chord.
    */
    std::vector<int> lowerHand (const Chord& chord, const Semitones& has, int bass, bool complete)
    {
        const int n = chord.divisions();
        const auto bassClass = PitchClass::fromNote (bass, n);
        const bool dropFifth = ! complete && has[7] && chord.steps().size() >= 4;
        std::vector<PitchClass> classes;
        for (const int s : chord.steps())
        {
            const auto pc = chord.root().transposed (s);
            if (pc != bassClass && ! (dropFifth && semitoneOf (s, n) == 7))
                classes.push_back (pc);
        }
        // Each rotation; the one that stays lowest leaves the most room above.
        std::vector<int> best;
        const int lowest = std::max (bass + 1, scaled (50, n));
        for (std::size_t r = 0; r < classes.size(); ++r)
        {
            auto rotated = classes;
            std::rotate (rotated.begin(), rotated.begin() + static_cast<std::ptrdiff_t> (r), rotated.end());
            auto notes = leftHand (bass, rotated, lowest);
            if (best.empty() || notes.back() < best.back())
                best = std::move (notes);
        }
        return best.empty() ? std::vector<int> { bass } : best;
    }

    // -- Common to both ------------------------------------------------------------

    std::vector<StackedTone> tonesOf (const Chord& chord, const Semitones& has, const Chord& triad,
                                      const std::vector<SpelledPitchClass>& names, int semitone, const Scale& reference)
    {
        std::vector<StackedTone> out;
        const auto own = chord.pitchClasses();
        const auto steps = triad.steps();
        for (std::size_t i = 0; i < steps.size(); ++i)
        {
            StackedTone t;
            t.pitch = triad.root().transposed (steps[i]);
            t.semitones = (semitone + triad.quality().intervals[i]) % 12;
            t.label = degreeLabel (t.semitones, has);
            t.name = names[i].name();
            t.chordTone = own.contains (t.pitch);
            t.outsideKey = ! t.chordTone && ! reference.contains (t.pitch);
            out.push_back (std::move (t));
        }
        return out;
    }

    bool rubsMelody (const std::vector<StackedTone>& tones, const ChordScaleContext& context, int divisions)
    {
        for (const auto& m : context.melody)
        {
            const auto note = m.convertedTo (divisions);
            for (const auto& t : tones)
            {
                if (t.chordTone || t.pitch == note)
                    continue;
                const double cents = 1200.0 * t.pitch.intervalTo (note) / divisions;
                if (cents < 150.0 || cents > 1050.0)
                    return true;
            }
        }
        return false;
    }

    std::string triadName (const std::vector<SpelledPitchClass>& names, const ChordQuality& quality)
    {
        return names.front().name() + (&quality == &chords::minor ? "m" : &quality == &chords::augmented ? "+" : "");
    }

    void sortByScore (std::vector<StackedChord>& list)
    {
        std::stable_sort (list.begin(), list.end(), [] (const auto& a, const auto& b) { return a.score > b.score; });
    }

    /** What each triad brings to a dominant seventh, by its distance from the root. */
    const char* dominantHint (int semitone, const ChordQuality& quality)
    {
        if (&quality == &chords::major)
            switch (semitone)
            {
                case 2: return tr ("couleur lydienne, claire et ouverte");
                case 3: return tr ("le son blues : #9 contre la tierce majeure");
                case 6: return tr ("la triade de la substitution tritonique");
                case 8: return tr ("dominante altérée, idéale vers un accord mineur");
                case 9: return tr ("la 13 brillante sur la b9 sombre, couleur diminuée");
                default: break;
            }
        if (&quality == &chords::minor)
            switch (semitone)
            {
                case 0: return tr ("blues sobre : la #9 seule");
                case 1: return tr ("b9 et b13 autour de la tierce, très tendu");
                case 3: return tr ("#9 et #11 : altéré sans b9");
                case 6: return tr ("trois tensions d'un coup, couleur diminuée");
                case 7: return tr ("la 9 toute simple");
                case 9: return tr ("la 13 toute simple");
                default: break;
            }
        if (&quality == &chords::augmented)
            return tr ("couleur par tons, flottante");
        return nullptr;
    }

    struct Hint
    {
        const char* summary;
        const char* reason;
    };

    /** Polychords with a name or a colour of their own. */
    std::optional<Hint> polychordHint (int semitone, const ChordQuality& upper, const Semitones& has)
    {
        if (&upper != &chords::major || ! has[4] || ! has[7])
            return std::nullopt;
        switch (semitone)
        {
            case 2: return Hint { tr ("couleur lydienne"), tr ("Deux accords majeurs à distance de ton : couleur lydienne, avec 9, #11 et 13") };
            case 6: return Hint { tr ("accord de Pétrouchka"), tr ("Deux accords majeurs à distance de triton : l'accord de Pétrouchka (Stravinsky)") };
            case 9:
                if (! has[11])
                    return Hint { tr ("accord d'Elektra"), tr ("Un accord majeur une sixte majeure plus haut : l'accord d'Elektra (Strauss)") };
                break;
            default: break;
        }
        return std::nullopt;
    }
} // namespace

std::vector<SpelledPitchClass> spellUpperTriad (const Chord& triad, const SpelledPitchClass& lowerRoot)
{
    std::vector<SpelledPitchClass> best;
    std::pair<int, int> bestCost { std::numeric_limits<int>::max(), 0 };
    for (int l = 0; l < kNumLetters; ++l)
    {
        const auto candidate = SpelledPitchClass::withLetter (letterAt (l), triad.root());
        if (std::abs (candidate.alter) > 1)
            continue;
        auto tones = spellChord (triad, candidate);
        int accidentals = 0;
        for (const auto& t : tones)
            accidentals += std::abs (t.alter);
        // Ties: the closest to the chord below.
        const std::pair cost { accidentals, std::abs (candidate.lineOfFifths() - lowerRoot.lineOfFifths()) };
        if (cost < bestCost)
            bestCost = cost, best = std::move (tones);
    }
    return best;
}

std::string StackedChord::toneLabels() const
{
    std::string s;
    for (const auto& t : tones)
        s += (s.empty() ? "" : ", ") + t.label;
    return s;
}

std::vector<StackedChord> upperStructures (const Chord& original, const ChordScaleContext& context, std::optional<int> bassNote)
{
    const auto chord = withSeventh (original, context);
    const auto has = semitonesOf (chord);
    const auto tensions = availableTensions (has);
    if (tensions.empty())
        return {};

    const int n = chord.divisions();
    const auto root = spellRoot (chord, context.key);
    const auto reference = contextScale (context, n);
    const bool dominant = isDominant (has);
    // A dominant that resolves may leave the key: that is what altered tensions are for.
    const double outsideCost = dominant && context.target ? 0.12 : context.explained ? 0.45 : 0.15;
    const auto scales = chordScales (chord, context, 64);
    const int bass = bassFor (chord, bassNote);
    const auto left = lowerHand (chord, has, bass, false);
    const auto slash = slashBass (chord, root, bass);
    const auto lowerName = root.name() + std::string (chord.quality().symbol) + slash;

    std::vector<StackedChord> out;
    std::vector<PitchClassSet> seen;
    for (const auto* quality : { &chords::major, &chords::minor, &chords::augmented })
        for (int semitone = 0; semitone < 12; ++semitone)
        {
            std::vector<int> added;
            bool allowed = true;
            for (const int i : quality->intervals)
            {
                const int s = (semitone + i) % 12;
                if (has[static_cast<std::size_t> (s)])
                    continue;
                if (std::find (tensions.begin(), tensions.end(), s) == tensions.end())
                    allowed = false;
                added.push_back (s);
            }
            if (! allowed || added.empty())
                continue;
            const auto triad = placeTriad (chord, has, semitone, *quality);
            if (! triad || std::find (seen.begin(), seen.end(), triad->pitchClasses()) != seen.end())
                continue;
            seen.push_back (triad->pitchClasses());

            const auto names = spellUpperTriad (Chord (root.pitchClass().transposed (semitone), *quality), root);
            StackedChord s { StackKind::UpperStructure, chord, *triad, triadName (names, *quality), lowerName, {}, {}, {}, {}, {}, 0.0, 0.0, false, {}, {} };
            s.symbol = root.name() + extendedSuffix (chord, has, added) + slash;
            s.tones = tonesOf (chord, has, *triad, names, semitone, reference);
            s.melodyClash = rubsMelody (s.tones, context, n);
            s.voicings = stack (left, *triad);
            for (const int step : chord.steps())
                if (semitoneOf (step, n) == 7)
                {
                    const auto fifth = chord.root().transposed (step);
                    const auto& v = s.voicings.front();
                    if (std::none_of (v.begin(), v.end(), [&] (int note) { return PitchClass::fromNote (note, n) == fifth; }))
                        s.omitted.push_back (step);
                }

            for (const auto& scale : scales)
                if (scale.notes.size() <= 8 // a chromatic-like scale holds anything and says nothing
                    && std::all_of (s.tones.begin(), s.tones.end(), [&] (const StackedTone& t) { return scale.scale.contains (t.pitch); }))
                {
                    s.scaleName = scale.name;
                    break;
                }

            int outside = 0, altered = 0;
            for (const auto& t : s.tones)
            {
                outside += t.outsideKey ? 1 : 0;
                altered += ! t.chordTone && (t.semitones == 1 || t.semitones == 3 || t.semitones == 6 || t.semitones == 8) ? 1 : 0;
            }
            s.tension = std::min (1.0, 0.15 * static_cast<double> (added.size()) + 0.2 * altered);
            s.score = 0.55 + 0.15 * static_cast<double> (added.size()) - outsideCost * outside
                    - (quality == &chords::augmented ? 0.2 : 0.0) - (s.melodyClash ? 0.6 : 0.0);

            const char* hint = dominant ? dominantHint (semitone, *quality) : nullptr;
            s.summary = hint != nullptr ? hint : "";
            s.reason = trf ("{0} apporte {1}{2}", s.upperName, s.toneLabels(), hint != nullptr ? std::string (tr (" : ")) + hint : std::string());
            if (outside == 0)
                s.reason += tr (". Reste dans la tonalité");
            if (s.melodyClash)
                s.reason += tr (". Frotte contre la mélodie");
            out.push_back (std::move (s));
        }

    for (auto& s : out)
        s.score = std::clamp (s.score, 0.05, 1.0);
    sortByScore (out);
    return out;
}

std::vector<StackedChord> polychords (const Chord& chord, const ChordScaleContext& context, std::optional<int> bassNote)
{
    const int n = chord.divisions();
    const auto has = semitonesOf (chord);
    const auto own = chord.pitchClasses();
    const auto root = spellRoot (chord, context.key);
    const auto reference = contextScale (context, n);

    const int bass = bassFor (chord, bassNote);
    const auto left = lowerHand (chord, has, bass, true);
    const auto lowerName = root.name() + std::string (chord.quality().symbol) + slashBass (chord, root, bass);

    std::vector<StackedChord> out;
    for (const auto* quality : { &chords::major, &chords::minor })
        for (int semitone = 0; semitone < 12; ++semitone)
        {
            const auto triad = placeTriad (chord, has, semitone, *quality);
            if (! triad)
                continue;
            const auto classes = triad->pitchClasses().toVector();
            if (std::all_of (classes.begin(), classes.end(), [&] (PitchClass pc) { return own.contains (pc); }))
                continue;

            const auto names = spellUpperTriad (Chord (root.pitchClass().transposed (semitone), *quality), root);
            StackedChord s { StackKind::Polychord, chord, *triad, triadName (names, *quality), lowerName, {}, {}, {}, {}, {}, 0.0, 0.0, false, {}, {} };
            s.symbol = s.upperName + "|" + lowerName;
            s.tones = tonesOf (chord, has, *triad, names, semitone, reference);
            s.melodyClash = rubsMelody (s.tones, context, n);
            s.voicings = stack (left, *triad);

            // Harshness: half steps, then tritones, between the two chords.
            double harshness = 0.0;
            int shared = 0, outside = 0;
            for (const auto& t : s.tones)
            {
                shared += t.chordTone ? 1 : 0;
                outside += t.outsideKey ? 1 : 0;
                if (t.chordTone)
                    continue;
                for (int below = 0; below < 12; ++below)
                    if (has[static_cast<std::size_t> (below)])
                    {
                        const int d = std::abs (t.semitones - below), ic = std::min (d, 12 - d);
                        harshness += ic == 1 ? 1.0 : ic == 6 ? 0.4 : 0.0;
                    }
            }
            s.tension = std::min (1.0, (harshness + 0.25 * (3 - shared)) / 5.0);
            s.score = std::clamp (1.0 - 0.85 * s.tension - 0.03 * outside - (s.melodyClash ? 0.3 : 0.0), 0.05, 1.0);

            const auto hint = polychordHint (semitone, *quality, has).value_or (
                shared == 0   ? Hint { tr ("aucune note commune"), tr ("Aucune note commune : les deux accords s'entendent séparément") }
                : shared == 1 ? Hint { tr ("une note commune"), tr ("Une note commune relie les deux accords") }
                              : Hint { tr ("deux notes communes"), tr ("Deux notes communes : les accords se fondent l'un dans l'autre") });
            s.summary = hint.summary;
            s.reason = hint.reason;
            if (s.melodyClash)
                s.reason += tr (". Frotte contre la mélodie");
            out.push_back (std::move (s));
        }
    sortByScore (out);
    return out;
}

int smoothestVoicing (const StackedChord& stacked, const std::vector<int>& previous)
{
    int best = 0;
    if (previous.empty())
        return best;
    for (std::size_t i = 1; i < stacked.voicings.size(); ++i)
        if (std::abs (stacked.voicings[i].back() - previous.back())
            < std::abs (stacked.voicings[static_cast<std::size_t> (best)].back() - previous.back()))
            best = static_cast<int> (i);
    return best;
}

std::optional<Chord> upperTriadOf (const Chord& chord, const std::vector<int>& notes)
{
    if (notes.size() < 5)
        return std::nullopt;
    const int n = chord.divisions();
    auto sorted = notes;
    std::sort (sorted.begin(), sorted.end());
    const std::vector<int> top (sorted.end() - 3, sorted.end()), below (sorted.begin(), sorted.end() - 3);

    const auto own = chord.pitchClasses();
    const auto lower = PitchClassSet::fromNotes (below, n), upper = PitchClassSet::fromNotes (top, n);
    for (const auto pc : lower.toVector())
        if (! own.contains (pc))
            return std::nullopt;
    const auto steps = chord.steps();
    if (steps.size() < 3 || ! lower.contains (chord.root().transposed (steps[1])))
        return std::nullopt;
    const auto classes = upper.toVector();
    if (std::all_of (classes.begin(), classes.end(), [&] (PitchClass pc) { return own.contains (pc); }))
        return std::nullopt;

    for (const auto& candidate : identifyChords (upper, PitchClass::fromNote (top.front(), n)))
        if (const auto* q = &candidate.quality(); q == &chords::major || q == &chords::minor || q == &chords::augmented)
            return candidate;
    return std::nullopt;
}

} // namespace mbox::theory
