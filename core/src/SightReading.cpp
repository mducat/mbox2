#include "mbox/theory/SightReading.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace mbox::theory::reading
{

namespace
{
    constexpr int kQuarter = 12;

    int clampLevel (int level) noexcept { return std::clamp (level, 1, kNumLevels); }

    template <typename T>
    T byLevel (int level, const T (&values)[kNumLevels]) noexcept
    {
        return values[clampLevel (level) - 1];
    }

    int randomInt (std::mt19937& rng, int low, int high) { return std::uniform_int_distribution<int> (low, high) (rng); }
    bool chance (std::mt19937& rng, double p) { return std::bernoulli_distribution (p) (rng); }

    int pick (std::mt19937& rng, const std::vector<double>& weights)
    {
        return std::discrete_distribution<int> (weights.begin(), weights.end()) (rng);
    }

    //==========================================================================
    // Keys

    SpelledPitchClass onLineOfFifths (int position)
    {
        static constexpr Letter order[] { Letter::F, Letter::C, Letter::G, Letter::D, Letter::A, Letter::E, Letter::B };
        const int shifted = position + 1; // F = 0
        const int letter = modN (shifted, kNumLetters);
        return { order[letter], (shifted - letter) / kNumLetters };
    }

    SpelledKey randomKey (int level, std::mt19937& rng)
    {
        const int most = byLevel (level, { 0, 1, 3, 5, 7 });
        const int fifths = randomInt (rng, -most, most);
        const int mode = level >= 3 && chance (rng, 0.35) ? -3 : 0;
        return { onLineOfFifths (fifths - mode), mode };
    }

    /** The note at a staff position, as the key signature reads it. */
    SpelledNote inKey (int diatonicIndex, const KeySignature& signature)
    {
        const auto letter = letterAt (diatonicIndex);
        return { { letter, signature.alterationOf (letter) }, (diatonicIndex - static_cast<int> (letter)) / kNumLetters };
    }

    /** Degree (0 = tonic) of a staff position. */
    int degreeOf (int diatonicIndex, const SpelledKey& key)
    {
        return modN (diatonicIndex - static_cast<int> (key.tonic.letter), kNumLetters);
    }

    /** Alterations a level may write: no double accidentals nor E#, B#, Cb, Fb before the last level. */
    bool readable (const SpelledPitchClass& p, int level)
    {
        if (level >= kNumLevels)
            return std::abs (p.alter) <= 2;
        const bool whiteSharp = p.alter == 1 && (p.letter == Letter::E || p.letter == Letter::B);
        const bool whiteFlat = p.alter == -1 && (p.letter == Letter::C || p.letter == Letter::F);
        return std::abs (p.alter) <= 1 && ! whiteSharp && ! whiteFlat;
    }

    double accidentalChance (int level) { return byLevel (level, { 0.0, 0.0, 0.0, 0.16, 0.25 }); }

    void alterAtRandom (SpelledNote& note, int level, std::mt19937& rng)
    {
        auto altered = note.pitch;
        altered.alter += chance (rng, 0.5) ? 1 : -1;
        if (readable (altered, level))
            note.pitch = altered;
    }

    //==========================================================================
    // Pitches

    /** A line wandering over a staff: mostly steps, leaps up to what the level allows. */
    class Walk
    {
    public:
        Walk (std::pair<int, int> range, int largestLeap, const SpelledKey& k, const ear::Stats* s)
            : low (range.first), high (range.second), leap (largestLeap), key (k), stats (s) {}

        int next (std::mt19937& rng)
        {
            std::vector<double> weights;
            for (int p = low; p <= high; ++p)
                weights.push_back (weightOf (p));
            const int chosen = low + pick (rng, weights);
            beforeLast = last;
            last = chosen;
            return chosen;
        }

        /** The tonic closest to the last note: where a line ends. */
        int cadence() const
        {
            const int from = last.value_or ((low + high) / 2);
            int best = from, distance = 1000;
            for (int p = low; p <= high; ++p)
                if (degreeOf (p, key) == 0 && std::abs (p - from) < distance)
                {
                    best = p;
                    distance = std::abs (p - from);
                }
            return best;
        }

    private:
        double weightOf (int p) const
        {
            const double missed = stats != nullptr ? stats->weight (positionId (p)) : 1.0;
            if (! last)
            {
                const int degree = degreeOf (p, key);
                return missed * (degree == 0 || degree == 2 || degree == 4 ? 1.0 : 0.05);
            }
            const int move = p - *last, size = std::abs (move);
            if (size > leap)
                return 0.0;
            double w = size == 0 ? 0.12 : size == 1 ? 1.0 : size == 2 ? 0.6 : 0.9 / size;
            if (beforeLast)
            {
                const int previous = *last - *beforeLast;
                if (previous == 0 && move == 0)
                    return 0.0; // never three times the same note
                if (std::abs (previous) >= 3 && previous * move > 0)
                    w *= 0.15;  // a leap is balanced by a move the other way
            }
            return w * missed;
        }

        int low, high, leap;
        SpelledKey key;
        const ear::Stats* stats;
        std::optional<int> last, beforeLast;
    };

    int largestLeap (int level) { return byLevel (level, { 2, 3, 4, 7, 9 }); }

    /**
        Notes for a line of positions: read in the key, with the leading tone
        of a minor key raised when it goes up to the tonic (from level 3), and
        chromatic alterations from level 4.
    */
    std::vector<SpelledNote> spellLine (const std::vector<int>& positions, const SpelledKey& key, int level, std::mt19937& rng)
    {
        const auto signature = key.signature();
        std::vector<SpelledNote> notes;
        for (std::size_t i = 0; i < positions.size(); ++i)
        {
            auto note = inKey (positions[i], signature);
            const bool last = i + 1 == positions.size();
            if (key.isMinor() && level >= 3 && ! last && degreeOf (positions[i], key) == 6 && positions[i + 1] == positions[i] + 1)
                ++note.pitch.alter;
            else if (! last && chance (rng, accidentalChance (level)))
                alterAtRandom (note, level, rng);
            notes.push_back (note);
        }
        return notes;
    }

    /** One walk per staff; on two staves the hand changes every `group` notes at most. */
    std::vector<std::pair<int, int>> wander (const Score& score, int level, int count, int group,
                                             const ear::Stats* stats, std::mt19937& rng)
    {
        std::vector<Walk> walks;
        for (const auto clef : score.staves)
            walks.emplace_back (rangeOf (clef, level), largestLeap (level), score.key, stats);

        std::vector<std::pair<int, int>> out; // (staff, position)
        int staff = 0;
        for (int i = 0; i < count; ++i)
        {
            if (i % group == 0)
                staff = randomInt (rng, 0, static_cast<int> (walks.size()) - 1);
            auto& walk = walks[static_cast<std::size_t> (staff)];
            out.emplace_back (staff, i + 1 == count ? walk.cadence() : walk.next (rng));
        }
        return out;
    }

    //==========================================================================
    // Exercises at one's own pace

    void fillNotes (Score& score, int level, const ear::Stats* stats, std::mt19937& rng)
    {
        const int count = score.lengthTicks() / kQuarter;
        const auto line = wander (score, level, count, 4, stats, rng);
        std::vector<int> positions;
        for (const auto& [staff, position] : line)
            positions.push_back (position);
        const auto notes = spellLine (positions, score.key, level, rng);
        for (int i = 0; i < count; ++i)
        {
            Event e;
            e.start = i * kQuarter;
            e.length = kQuarter;
            e.staff = line[static_cast<std::size_t> (i)].first;
            e.notes = { notes[static_cast<std::size_t> (i)] };
            score.events.push_back (std::move (e));
        }
    }

    Event halfNote (int index, int staff)
    {
        Event e;
        e.start = index * 2 * kQuarter;
        e.length = 2 * kQuarter;
        e.staff = staff;
        return e;
    }

    void fillIntervals (Score& score, int level, std::mt19937& rng)
    {
        const auto signature = score.key.signature();
        const int widest = byLevel (level, { 4, 5, 7, 7, 9 }); // a fifth .. a tenth
        const int count = score.lengthTicks() / (2 * kQuarter);
        std::pair<int, int> previous { -1, -1 };
        for (int i = 0; i < count; ++i)
        {
            auto e = halfNote (i, randomInt (rng, 0, static_cast<int> (score.staves.size()) - 1));
            const auto [low, high] = rangeOf (score.staves[static_cast<std::size_t> (e.staff)], level);
            std::pair<int, int> pair;
            do
            {
                const int size = randomInt (rng, 1, std::min (widest, high - low));
                const int bottom = randomInt (rng, low, high - size);
                pair = { bottom, bottom + size };
            } while (pair == previous);
            previous = pair;

            e.notes = { inKey (pair.first, signature), inKey (pair.second, signature) };
            if (chance (rng, 1.5 * accidentalChance (level)))
            {
                auto altered = e.notes;
                alterAtRandom (altered[static_cast<std::size_t> (randomInt (rng, 0, 1))], level, rng);
                if (altered[0].midi() < altered[1].midi())
                    e.notes = altered;
            }
            score.events.push_back (std::move (e));
        }
    }

    void fillChords (Score& score, int level, std::mt19937& rng)
    {
        const auto signature = score.key.signature();
        const int count = score.lengthTicks() / (2 * kQuarter);
        int previousDegree = -1;
        for (int i = 0; i < count; ++i)
        {
            auto e = halfNote (i, randomInt (rng, 0, static_cast<int> (score.staves.size()) - 1));

            // Common degrees first; the line ends on the tonic chord.
            int degree = 0;
            if (i + 1 < count)
            {
                std::vector<double> weights { 3.0, 2.0, level >= 2 ? 1.0 : 0.0, 3.0, 3.0, 2.0, level >= 3 ? 1.0 : 0.0 };
                if (previousDegree >= 0)
                    weights[static_cast<std::size_t> (previousDegree)] = 0.0;
                degree = pick (rng, weights);
            }
            previousDegree = degree;

            const bool seventh = level >= 4 && i + 1 < count && chance (rng, level >= 5 ? 0.65 : 0.45);
            const int numNotes = seventh ? 4 : 3;
            const int inversion = level >= 3 ? randomInt (rng, 0, numNotes - 1) : 0;

            // Steps above the root, the lowest ones moved up an octave by the inversion.
            std::vector<std::pair<int, int>> tones; // (steps above the root, which chord tone)
            for (int k = 0; k < numNotes; ++k)
                tones.emplace_back (2 * k + (k < inversion ? kNumLetters : 0), k);
            std::sort (tones.begin(), tones.end());

            auto [low, high] = rangeOf (score.staves[static_cast<std::size_t> (e.staff)], level);
            high = std::max (high, low + 11); // the five notes of level 1 are too narrow for a chord
            std::vector<int> roots;
            for (int root = low - kNumLetters; root <= high; ++root)
                if (degreeOf (root, score.key) == degree && root + tones.front().first >= low && root + tones.back().first <= high)
                    roots.push_back (root);
            if (roots.empty())
                continue;
            const int root = roots[static_cast<std::size_t> (randomInt (rng, 0, static_cast<int> (roots.size()) - 1))];

            for (const auto& [steps, tone] : tones)
                e.notes.push_back (inKey (root + steps, signature));

            // A raised third makes a dominant: V in minor (level 3), secondary dominants (level 4).
            const auto noteOf = [&] (int tone) -> SpelledNote&
            {
                const auto it = std::find_if (tones.begin(), tones.end(), [&] (const auto& t) { return t.second == tone; });
                return e.notes[static_cast<std::size_t> (it - tones.begin())];
            };
            const auto semitones = [&] (int tone) { return mod12 (noteOf (tone).midi() - noteOf (0).midi()); };
            if (semitones (1) == 3 && semitones (2) == 7)
            {
                const bool dominantOfMinor = score.key.isMinor() && degree == 4 && level >= 3;
                const bool secondary = i + 1 < count && chance (rng, 1.5 * accidentalChance (level));
                auto raised = noteOf (1).pitch;
                ++raised.alter;
                if ((dominantOfMinor || secondary) && (readable (raised, level) || dominantOfMinor))
                    noteOf (1).pitch = raised;
            }
            score.events.push_back (std::move (e));
        }
    }

    //==========================================================================
    // Rhythm

    /** A rhythmic figure; negative lengths are rests. */
    struct Cell
    {
        int level;
        int beats;
        std::vector<int> lengths;
        bool downbeatOnly = false; // only at the beginning of a bar
    };

    const std::vector<Cell>& cells()
    {
        static const std::vector<Cell> list {
            { 1, 1, { 12 } },
            { 1, 1, { 12 } },
            { 1, 2, { 24 } },
            { 1, 4, { 48 }, true },
            { 2, 1, { 6, 6 } },
            { 2, 1, { 6, 6 } },
            { 2, 1, { -12 } },
            { 2, 3, { 36 }, true },
            { 3, 2, { 18, 6 } },
            { 3, 2, { 18, 6 } },
            { 3, 1, { -6, 6 } },
            { 4, 1, { 3, 3, 3, 3 } },
            { 4, 1, { 6, 3, 3 } },
            { 4, 1, { 3, 3, 6 } },
            { 4, 2, { 6, 12, 6 } },
            { 5, 1, { 9, 3 } },
            { 5, 1, { 3, 6, 3 } },
            { 5, 1, { 4, 4, 4 } },
            { 5, 1, { 4, 4, 4 } },
        };
        return list;
    }

    void fillRhythm (Score& score, int level, std::mt19937& rng)
    {
        const int beats = score.meter.beatsPerBar();
        const int total = score.bars * beats;
        const int finalBeats = beats == 3 ? 3 : 2; // the last note is long
        int beam = 0;
        for (int beat = 0; beat < total;)
        {
            const int inBar = beat % beats;
            const int left = std::min (beats - inBar, total - finalBeats - beat);
            Cell cell { 1, finalBeats, { finalBeats * kQuarter } };
            if (left > 0)
            {
                std::vector<double> weights;
                for (const auto& c : cells())
                {
                    const bool fits = c.level <= level && c.beats <= left && (! c.downbeatOnly || inBar == 0)
                                      && (c.beats != 2 || beats == 3 || inBar % 2 == 0)
                                      && (c.lengths.front() > 0 || beat > 0); // never starts with a rest
                    // The figures a level brings are the ones to practise.
                    const double w = c.level == level ? 2.0 : c.level == level - 1 ? 1.0 : 0.5;
                    weights.push_back (fits ? w * (c.downbeatOnly ? 0.4 : 1.0) : 0.0);
                }
                cell = cells()[static_cast<std::size_t> (pick (rng, weights))];
            }

            int tick = beat * kQuarter;
            const auto shortNote = [] (int length) { return length > 0 && length < kQuarter; };
            for (std::size_t i = 0; i < cell.lengths.size(); ++i)
            {
                const int length = cell.lengths[i];
                Event e;
                e.start = tick;
                e.length = std::abs (length);
                e.triplet = length == 4;
                const bool joinsPrevious = i > 0 && shortNote (cell.lengths[i - 1]);
                const bool joinsNext = i + 1 < cell.lengths.size() && shortNote (cell.lengths[i + 1]);
                if (shortNote (length) && (joinsPrevious || joinsNext))
                    e.beam = beam;
                if (length > 0)
                    e.notes = { SpelledNote { { Letter::B, 0 }, 4 } }; // middle line, replaced in a melody
                tick += e.length;
                score.events.push_back (std::move (e));
            }
            ++beam;
            beat += cell.beats;
        }
    }

    /** Pitches on a rhythm: easier than the level's own, as there is the beat to keep too. */
    int melodyPitchLevel (int level) { return std::max (1, level - 1); }

    void fillMelody (Score& score, int level, std::mt19937& rng)
    {
        fillRhythm (score, level, rng);
        const int pitchLevel = melodyPitchLevel (level);
        std::vector<Walk> walks;
        for (const auto clef : score.staves)
            walks.emplace_back (rangeOf (clef, pitchLevel), std::min (4, largestLeap (pitchLevel)), score.key, nullptr);

        // On two staves the hand only changes at a bar line.
        std::vector<int> staffOfBar;
        for (int b = 0; b < score.bars; ++b)
            staffOfBar.push_back (randomInt (rng, 0, static_cast<int> (walks.size()) - 1));

        std::vector<int> positions;
        std::vector<Event*> sounding;
        for (auto& e : score.events)
        {
            e.staff = staffOfBar[static_cast<std::size_t> (e.start / score.meter.barTicks())];
            if (e.isRest())
                continue;
            auto& walk = walks[static_cast<std::size_t> (e.staff)];
            positions.push_back (e.end() == score.lengthTicks() ? walk.cadence() : walk.next (rng));
            sounding.push_back (&e);
        }
        const auto notes = spellLine (positions, score.key, pitchLevel, rng);
        for (std::size_t i = 0; i < sounding.size(); ++i)
            sounding[i]->notes = { notes[i] };
    }

    //==========================================================================
    bool sameKey (int played, int written, bool exactOctave)
    {
        return exactOctave ? played == written : mod12 (played) == mod12 (written);
    }

    std::string pitchText (int level)
    {
        return byLevel<const char*> (level, {
            tr ("cinq notes voisines à partir du do, sans altération, par degrés conjoints et tierces"),
            tr ("toute la portée, sauts jusqu'à la quarte, armures jusqu'à 1 altération"),
            tr ("une ligne supplémentaire, sauts jusqu'à la quinte, armures jusqu'à 3 altérations, tonalités mineures avec leur sensible"),
            tr ("deux lignes supplémentaires, sauts jusqu'à l'octave, armures jusqu'à 5 altérations, dièses et bémols accidentels"),
            tr ("trois lignes supplémentaires, grands sauts, toutes les armures, altérations nombreuses, parfois doubles") });
    }

    std::string rhythmText (int level)
    {
        return byLevel<const char*> (level, {
            tr ("rondes, blanches et noires, à 4/4"),
            tr ("croches, soupirs et blanches pointées, à 4/4 ou 3/4"),
            tr ("noires pointées, demi-soupirs et contretemps"),
            tr ("doubles croches et syncopes"),
            tr ("triolets, croches pointées et doubles croches décalées") });
    }
} // namespace

//==============================================================================
int Score::numNotes() const noexcept
{
    return static_cast<int> (std::count_if (events.begin(), events.end(), [] (const Event& e) { return ! e.isRest(); }));
}

bool isTimed (Exercise e) noexcept { return e == Exercise::rhythm || e == Exercise::melody; }

int bottomLine (Clef clef) noexcept
{
    const auto index = [] (Letter letter, int octave) { return octave * kNumLetters + static_cast<int> (letter); };
    switch (clef)
    {
        case Clef::bass:  return index (Letter::G, 2);
        case Clef::alto:  return index (Letter::F, 3);
        case Clef::tenor: return index (Letter::D, 3);
        case Clef::treble:
        case Clef::grand:
        case Clef::mixed: break;
    }
    return index (Letter::E, 4);
}

std::pair<int, int> rangeOf (Clef clef, int level) noexcept
{
    const int bottom = bottomLine (clef);
    if (clampLevel (level) == 1)
    {
        // Five notes from the lowest C that needs at most one ledger line.
        int c = bottom - 2;
        while (c % kNumLetters != 0)
            ++c;
        return { c, c + 4 };
    }
    // Around the staff (0 .. 8): one more ledger line on each side per level.
    const int outside = byLevel (level, { 0, 1, 3, 5, 7 });
    return { bottom - outside, bottom + 8 + outside };
}

std::string positionId (int diatonicIndex) { return "p" + std::to_string (diatonicIndex); }

Score makeScore (const Settings& settings, std::mt19937& rng, const ear::Stats* stats)
{
    const int level = clampLevel (settings.level);
    Score score;
    score.exercise = settings.exercise;

    switch (settings.clef)
    {
        case Clef::grand:
            score.staves = { Clef::treble, Clef::bass };
            break;
        case Clef::mixed:
        {
            static constexpr Clef single[] { Clef::treble, Clef::bass, Clef::alto, Clef::tenor };
            score.staves = { single[randomInt (rng, 0, 3)] };
            break;
        }
        case Clef::treble:
        case Clef::bass:
        case Clef::alto:
        case Clef::tenor:
            score.staves = { settings.clef };
            break;
    }

    const int pitchLevel = settings.exercise == Exercise::melody ? melodyPitchLevel (level) : level;
    score.key = settings.key ? *settings.key : randomKey (pitchLevel, rng);
    if (isTimed (settings.exercise) && level >= 2 && chance (rng, 0.35))
        score.meter = TimeSignature { 3, 4 };

    switch (settings.exercise)
    {
        case Exercise::notes:     fillNotes (score, level, stats, rng); break;
        case Exercise::intervals: fillIntervals (score, level, rng); break;
        case Exercise::chords:    fillChords (score, level, rng); break;
        case Exercise::melody:    fillMelody (score, level, rng); break;
        case Exercise::rhythm:
            score.staves = { Clef::treble };
            score.key = {};
            fillRhythm (score, level, rng);
            break;
    }
    writeAccidentals (score);
    return score;
}

void writeAccidentals (Score& score)
{
    const auto signature = score.key.signature();
    std::map<std::pair<int, int>, int> inForce; // (staff, position) -> alteration, for the current bar
    int bar = 0;
    for (auto& e : score.events)
    {
        if (const int b = e.start / score.meter.barTicks(); b != bar)
        {
            bar = b;
            inForce.clear();
        }
        e.printed.assign (e.notes.size(), std::nullopt);
        for (std::size_t i = 0; i < e.notes.size(); ++i)
        {
            const auto& note = e.notes[i];
            const std::pair<int, int> place { e.staff, note.diatonicIndex() };
            const auto it = inForce.find (place);
            const int expected = it != inForce.end() ? it->second : signature.alterationOf (note.pitch.letter);
            if (note.pitch.alter != expected)
                e.printed[i] = note.pitch.alter;
            inForce[place] = note.pitch.alter;
        }
    }
}

//==============================================================================
std::string exerciseName (Exercise e)
{
    switch (e)
    {
        case Exercise::notes:     return tr ("Notes");
        case Exercise::intervals: return tr ("Intervalles");
        case Exercise::chords:    return tr ("Accords");
        case Exercise::rhythm:    return tr ("Rythme");
        case Exercise::melody:    return tr ("Mélodie");
    }
    return {};
}

std::string exerciseDescription (Exercise e)
{
    switch (e)
    {
        case Exercise::notes:
            return tr ("Une ligne de notes à jouer à ton rythme : la suivante attend que tu aies trouvé la bonne touche. Les notes souvent ratées "
                       "reviennent plus souvent.");
        case Exercise::intervals:
            return tr ("Deux notes superposées à jouer, ensemble ou l'une après l'autre. Apprend à lire l'écart entre les notes plutôt que chaque "
                       "nom.");
        case Exercise::chords:
            return tr ("Des accords à jouer, notes ensemble ou une par une. Apprend à reconnaître leur forme sur la portée.");
        case Exercise::rhythm:
            return tr ("Le rythme seul, au métronome : n'importe quelle touche convient, c'est le moment où tu joues qui compte.");
        case Exercise::melody:
            return tr ("Une mélodie à jouer en mesure, au métronome : la bonne note au bon moment. Les hauteurs sont un cran plus faciles que dans « "
                       "Notes ».");
    }
    return {};
}

std::string levelName (int level)
{
    return byLevel<const char*> (level, { tr ("Débutant"), tr ("Facile"), tr ("Intermédiaire"), tr ("Avancé"), tr ("Expert") });
}

std::string levelDescription (Exercise e, int level)
{
    switch (e)
    {
        case Exercise::notes:
            return trf ("Notes : {0}.", pitchText (level));
        case Exercise::intervals:
            return trf ("Intervalles : {0}.", byLevel<const char*> (level, {
                tr ("de la seconde à la quinte, sur cinq notes à partir du do, sans altération"),
                tr ("jusqu'à la sixte, sur toute la portée, armures jusqu'à 1 altération"),
                tr ("jusqu'à l'octave, une ligne supplémentaire, armures jusqu'à 3 altérations"),
                tr ("jusqu'à l'octave, deux lignes supplémentaires, dièses et bémols accidentels"),
                tr ("jusqu'à la dixième, trois lignes supplémentaires, toutes les armures") }));
        case Exercise::chords:
            return trf ("Accords : {0}.", byLevel<const char*> (level, {
                tr ("accords de trois notes en do majeur, à l'état fondamental (tierces empilées)"),
                tr ("accords de trois notes à l'état fondamental, armures jusqu'à 1 altération"),
                tr ("accords de trois notes et leurs renversements, armures jusqu'à 3 altérations"),
                tr ("accords de septième et renversements, dominantes secondaires, armures jusqu'à 5 altérations"),
                tr ("surtout des accords de septième renversés, toutes les armures, altérations nombreuses") }));
        case Exercise::rhythm:
            return trf ("Rythme : {0}{1}", rhythmText (level), level > 1 ? tr (", en plus des niveaux précédents.") : ".");
        case Exercise::melody:
            return trf ("Rythme : {0}. Notes : {1}.", rhythmText (level), pitchText (melodyPitchLevel (level)));
    }
    return {};
}

std::string clefName (Clef c)
{
    switch (c)
    {
        case Clef::treble: return tr ("Clé de sol");
        case Clef::bass:   return tr ("Clé de fa");
        case Clef::grand:  return tr ("Piano (sol + fa)");
        case Clef::alto:   return tr ("Clé d'ut 3");
        case Clef::tenor:  return tr ("Clé d'ut 4");
        case Clef::mixed:  return tr ("Clés mélangées");
    }
    return {};
}

std::string clefDescription (Clef c)
{
    switch (c)
    {
        case Clef::treble: return tr ("La clé s'enroule sur la 2e ligne : c'est le sol au-dessus du do central. Main droite du piano, violon, flûte, guitare, chant.");
        case Clef::bass:   return tr ("Les deux points encadrent la 4e ligne : c'est le fa sous le do central. Main gauche du piano, basse, violoncelle, basson.");
        case Clef::grand:  return tr ("Les deux portées du piano, clé de sol en haut et clé de fa en bas : la lecture passe de l'une à l'autre.");
        case Clef::alto:   return tr ("Le centre de la clé marque la 3e ligne : c'est le do central. Clé de l'alto.");
        case Clef::tenor:  return tr ("Le centre de la clé marque la 4e ligne : c'est le do central. Aigu du violoncelle, du basson et du trombone.");
        case Clef::mixed:  return tr ("Une clé tirée au sort à chaque partition, parmi sol, fa, ut 3 et ut 4. Pour s'entraîner à changer de clé.");
    }
    return {};
}

//==============================================================================
StepRun::StepRun (const Score& score, bool exactOctave)
    : events (score.events), wrong (score.events.size(), 0), exact (exactOctave)
{
    skipRests();
}

void StepRun::skipRests()
{
    while (! finished() && events[static_cast<std::size_t> (index)].isRest())
        ++index;
    struck.assign (finished() ? 0 : events[static_cast<std::size_t> (index)].notes.size(), false);
    wrongKey.reset();
}

StepRun::Outcome StepRun::play (int midiNote)
{
    Outcome out;
    if (finished())
        return out;

    const auto& notes = events[static_cast<std::size_t> (index)].notes;
    bool belongs = false;
    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        if (! sameKey (midiNote, notes[i].midi(), exact))
            continue;
        belongs = true;
        if (! struck[i])
        {
            struck[i] = true;
            break;
        }
    }
    if (! belongs)
    {
        ++wrong[static_cast<std::size_t> (index)];
        wrongKey = midiNote;
        out.mistake = true;
        return out;
    }
    if (std::all_of (struck.begin(), struck.end(), [] (bool b) { return b; }))
    {
        ++index;
        skipRests();
        out.eventDone = true;
        out.finished = finished();
    }
    return out;
}

bool StepRun::isStruck (int noteIndex) const
{
    return noteIndex >= 0 && noteIndex < static_cast<int> (struck.size()) && struck[static_cast<std::size_t> (noteIndex)];
}

int StepRun::correctCount() const noexcept
{
    int count = 0;
    for (int i = 0; i < index; ++i)
        if (! events[static_cast<std::size_t> (i)].isRest() && wrong[static_cast<std::size_t> (i)] == 0)
            ++count;
    return count;
}

//==============================================================================
TimedRun::TimedRun (const Score& score, double windowTicks, bool exactOctave)
    : events (score.events), results (score.events.size()), window (windowTicks), exact (exactOctave), anyPitch (score.anyPitch())
{
}

int TimedRun::play (int midiNote, double tick)
{
    advance (tick);
    int best = -1;
    bool bestMatches = false;
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        const auto& e = events[i];
        const double distance = std::abs (tick - e.start);
        if (e.isRest() || results[i].verdict != Verdict::pending || distance > window)
            continue;
        const bool matches = anyPitch || std::any_of (e.notes.begin(), e.notes.end(),
                                                      [&] (const SpelledNote& n) { return sameKey (midiNote, n.midi(), exact); });
        const bool closer = best < 0 || distance < std::abs (tick - events[static_cast<std::size_t> (best)].start);
        if (matches == bestMatches ? closer : matches)
        {
            best = static_cast<int> (i);
            bestMatches = matches;
        }
    }
    if (best < 0)
    {
        ++extras;
        return -1;
    }
    auto& r = results[static_cast<std::size_t> (best)];
    r.verdict = bestMatches ? Verdict::correct : Verdict::wrongNote;
    r.offset = tick - events[static_cast<std::size_t> (best)].start;
    return best;
}

void TimedRun::advance (double tick)
{
    for (std::size_t i = 0; i < events.size(); ++i)
        if (! events[i].isRest() && results[i].verdict == Verdict::pending && tick > events[i].start + window)
            results[i].verdict = Verdict::missed;
}

int TimedRun::correctCount() const noexcept
{
    return static_cast<int> (std::count_if (results.begin(), results.end(), [] (const Result& r) { return r.verdict == Verdict::correct; }));
}

double TimedRun::meanOffset() const noexcept
{
    double sum = 0.0;
    int count = 0;
    for (const auto& r : results)
        if (r.verdict == Verdict::correct)
        {
            sum += r.offset;
            ++count;
        }
    return count > 0 ? sum / count : 0.0;
}

} // namespace mbox::theory::reading
