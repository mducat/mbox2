#include "mbox/theory/Schenker.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace mbox::theory
{

const char* noteRoleAbbreviation (NoteRole role) noexcept
{
    switch (role)
    {
        case NoteRole::passing:      return tr ("np");
        case NoteRole::neighbour:    return tr ("br");
        case NoteRole::appoggiatura: return tr ("app");
        case NoteRole::suspension:   return tr ("ret");
        case NoteRole::anticipation: return tr ("ant");
        case NoteRole::escape:       return tr ("éch");
        case NoteRole::arpeggiation: return tr ("arp");
        case NoteRole::repetition:   return tr ("rép");
        case NoteRole::other:        return "?";
        case NoteRole::urlinie:
        case NoteRole::structural:
        case NoteRole::ascent:       break;
    }
    return "";
}

const char* noteRoleName (NoteRole role) noexcept
{
    switch (role)
    {
        case NoteRole::urlinie:      return tr ("ligne fondamentale");
        case NoteRole::structural:   return tr ("note structurelle");
        case NoteRole::ascent:       return tr ("montée initiale");
        case NoteRole::arpeggiation: return tr ("arpègement");
        case NoteRole::repetition:   return tr ("répétition");
        case NoteRole::passing:      return tr ("note de passage");
        case NoteRole::neighbour:    return tr ("broderie");
        case NoteRole::appoggiatura: return tr ("appoggiature");
        case NoteRole::suspension:   return tr ("retard");
        case NoteRole::anticipation: return tr ("anticipation");
        case NoteRole::escape:       return tr ("échappée");
        case NoteRole::other:        return tr ("note étrangère");
    }
    return "";
}

std::string noteRolePluralName (NoteRole role, int count)
{
    switch (role)
    {
        case NoteRole::urlinie:      return trf ("lignes fondamentales", count);
        case NoteRole::structural:   return trf ("notes structurelles", count);
        case NoteRole::ascent:       return trf ("montées initiales", count);
        case NoteRole::arpeggiation: return trf ("arpègements", count);
        case NoteRole::repetition:   return trf ("répétitions", count);
        case NoteRole::passing:      return trf ("notes de passage", count);
        case NoteRole::neighbour:    return trf ("broderies", count);
        case NoteRole::appoggiatura: return trf ("appoggiatures", count);
        case NoteRole::suspension:   return trf ("retards", count);
        case NoteRole::anticipation: return trf ("anticipations", count);
        case NoteRole::escape:       return trf ("échappées", count);
        case NoteRole::other:        return trf ("notes étrangères", count);
    }
    return {};
}

const char* linearProgressionName (int span) noexcept
{
    switch (span)
    {
        case 3: return tr ("Terzzug");
        case 4: return tr ("Quartzug");
        case 5: return tr ("Quintzug");
        case 6: return tr ("Sextzug");
        case 7: return tr ("Septzug");
        case 8: return tr ("Oktavzug");
        default: return "Zug";
    }
}

namespace
{
    constexpr double kEpsilon = 1.0e-6;
    constexpr double kBeatsPerBar = 4.0;

    int floorDiv (int a, int b) noexcept { return a >= 0 ? a / b : -((-a + b - 1) / b); }

    class Reader
    {
    public:
        Reader (const std::vector<ReductionNote>& m, const std::vector<ReductionChord>& c, const Scale& k)
            : melody (m), chords (c), key (k), divisions (k.divisions()), steps (k.steps())
        {
            for (std::size_t i = 0; i < melody.size(); ++i)
                chordOf.push_back (chordAt (melody[i]));
        }

        const std::vector<ReductionNote>& melody;
        const std::vector<ReductionChord>& chords;
        const Scale& key;
        const int divisions;
        const std::vector<int> steps;
        std::vector<int> chordOf;

        int size() const noexcept { return static_cast<int> (melody.size()); }
        const ReductionNote& note (int i) const { return melody[static_cast<std::size_t> (i)]; }
        int chordIndex (int i) const { return chordOf[static_cast<std::size_t> (i)]; }

        int chordAt (const ReductionNote& n) const
        {
            if (n.chord >= 0 && n.chord < static_cast<int> (chords.size()))
                return n.chord;
            for (std::size_t c = 0; c < chords.size(); ++c)
                if (n.start + kEpsilon >= chords[c].start && n.start < chords[c].start + chords[c].beats - kEpsilon)
                    return static_cast<int> (c);
            return chords.empty() ? -1 : static_cast<int> (chords.size()) - 1;
        }

        double cents (int interval) const noexcept { return 1200.0 * interval / divisions; }

        /** Up to a whole tone (a 31-TET diesis is a step too). */
        bool isStep (int interval) const noexcept { return interval != 0 && std::abs (cents (interval)) <= 250.0; }
        bool isLeap (int interval) const noexcept { return std::abs (cents (interval)) > 250.0; }

        /** Scale degree 1..k of a note, 0 when it is outside the key. */
        int degreeOf (int noteNumber) const noexcept
        {
            const auto pc = PitchClass::fromNote (noteNumber, divisions);
            for (int d = 0; d < key.numDegrees(); ++d)
                if (key.degree (d) == pc)
                    return d + 1;
            return 0;
        }

        /** Position on the scale's ladder (octave * k + degree index); a chromatic note takes the degree under it. */
        int ladder (int noteNumber) const noexcept
        {
            const int k = static_cast<int> (steps.size());
            const int rel = noteNumber - key.tonic().value();
            const int octave = floorDiv (rel, divisions);
            const int step = rel - octave * divisions;
            int index = 0;
            for (int d = 0; d < k; ++d)
                if (steps[static_cast<std::size_t> (d)] <= step)
                    index = d;
            return octave * k + index;
        }

        int chordRootDegree (int c) const noexcept
        {
            if (c < 0 || c >= static_cast<int> (chords.size()))
                return 0;
            return degreeOf (chords[static_cast<std::size_t> (c)].chord.root().value());
        }

        bool isTonicChord (int c) const noexcept { return chordRootDegree (c) == 1; }

        bool isDominantChord (int c) const noexcept
        {
            const int d = chordRootDegree (c);
            if (d == 5)
                return true;
            if (d == 7 && c >= 0)
            {
                // vii°, viiø7, vii°7: a dominant without its root.
                const auto& q = chords[static_cast<std::size_t> (c)].chord.quality();
                return &q == &chords::diminished || &q == &chords::halfDiminished7 || &q == &chords::diminished7;
            }
            return false;
        }

        bool isPredominantChord (int c) const noexcept
        {
            const int d = chordRootDegree (c);
            return d == 2 || d == 4;
        }

        bool isChordTone (int i) const
        {
            const int c = chordIndex (i);
            if (c < 0)
                return false;
            return chords[static_cast<std::size_t> (c)].chord.pitchClasses().contains (PitchClass::fromNote (note (i).note, divisions));
        }

        bool startsChord (int i) const
        {
            const int c = chordIndex (i);
            return c >= 0 && std::abs (note (i).start - chords[static_cast<std::size_t> (c)].start) < kEpsilon;
        }

        /** 3 on the downbeat, 2 on beat 3, 1 on the other beats, 0 off the beat; +1 when the harmony changes with it. */
        double metricWeight (int i) const
        {
            const double position = std::fmod (note (i).start, kBeatsPerBar);
            double w = 0.0;
            if (std::abs (position) < kEpsilon || std::abs (position - kBeatsPerBar) < kEpsilon)
                w = 3.0;
            else if (std::abs (position - 2.0) < kEpsilon)
                w = 2.0;
            else if (std::abs (position - std::round (position)) < kEpsilon)
                w = 1.0;
            return w + (startsChord (i) ? 1.0 : 0.0);
        }

        double durationWeight (int i) const
        {
            return std::clamp (std::log2 (std::max (0.25, note (i).beats)) + 1.0, 0.0, 2.5);
        }

        /** How much a note looks like a structural note on its own. */
        double weight (int i) const { return (isChordTone (i) ? 3.0 : -4.0) + metricWeight (i) + durationWeight (i); }

        /** Previous / next note of the line, unless a long silence separates them. */
        int previous (int i) const
        {
            if (i <= 0)
                return -1;
            const auto& p = note (i - 1);
            return note (i).start - (p.start + p.beats) < 1.0 + kEpsilon ? i - 1 : -1;
        }

        int next (int i) const
        {
            if (i + 1 >= size())
                return -1;
            const auto& n = note (i);
            return note (i + 1).start - (n.start + n.beats) < 1.0 + kEpsilon ? i + 1 : -1;
        }
    };

    // -- Foreground: what every note does -------------------------------------

    void classifyNotes (const Reader& r, std::vector<ReducedNote>& out)
    {
        for (int i = 0; i < r.size(); ++i)
        {
            auto& n = out[static_cast<std::size_t> (i)];
            n.chord = r.chordIndex (i);
            n.chordTone = r.isChordTone (i);
            n.degree = r.degreeOf (r.note (i).note);

            const int p = r.previous (i), q = r.next (i);
            const int in = p >= 0 ? r.note (i).note - r.note (p).note : 0;
            const int outInterval = q >= 0 ? r.note (q).note - r.note (i).note : 0;
            const bool accented = r.startsChord (i) || r.metricWeight (i) >= 2.0;

            if (n.chordTone)
            {
                if (p >= 0 && in == 0 && r.chordIndex (p) == n.chord && r.isChordTone (p))
                {
                    n.role = NoteRole::repetition;
                    n.prolongs = p;
                }
                else
                {
                    n.role = NoteRole::structural; // refined by the middleground
                }
                continue;
            }

            const bool nextIsChordTone = q >= 0 && r.isChordTone (q);
            const bool sameWay = (in > 0) == (outInterval > 0);

            if (p >= 0 && in == 0 && r.chordIndex (p) != n.chord && r.isChordTone (p) && q >= 0 && r.isStep (outInterval) && nextIsChordTone)
            {
                n.role = NoteRole::suspension;
                n.prolongs = q;
            }
            else if (p >= 0 && q >= 0 && r.isStep (in) && r.isStep (outInterval) && sameWay)
            {
                n.role = NoteRole::passing;
                n.prolongs = p;
            }
            else if (p >= 0 && q >= 0 && r.isStep (in) && r.isStep (outInterval))
            {
                n.role = NoteRole::neighbour;
                n.prolongs = p;
            }
            else if (q >= 0 && outInterval == 0 && r.chordIndex (q) != n.chord && nextIsChordTone)
            {
                n.role = NoteRole::anticipation;
                n.prolongs = q;
            }
            else if (q >= 0 && r.isStep (outInterval) && nextIsChordTone)
            {
                // Reached by leap (or after a silence), resolved by step.
                n.role = accented ? NoteRole::appoggiatura : NoteRole::neighbour;
                n.prolongs = q;
            }
            else if (p >= 0 && q >= 0 && r.isStep (in) && r.isLeap (outInterval) && ! sameWay)
            {
                n.role = NoteRole::escape;
                n.prolongs = p;
            }
            else
            {
                n.role = NoteRole::other;
            }
        }
    }

    // -- Background: the Urlinie ----------------------------------------------

    struct LineChoice
    {
        std::vector<int> notes;
        double score = -std::numeric_limits<double>::infinity();
    };

    /**
        Best stepwise descent from ^head down to ^last (1, or 2 for an
        interruption): dynamic programming over the notes, degree by degree.
    */
    LineChoice bestLine (const Reader& r, const std::vector<ReducedNote>& roles, int head, int last)
    {
        const int count = r.size();
        const int numChords = static_cast<int> (r.chords.size());
        const double totalBeats = r.chords.empty() ? 1.0 : r.chords.back().start + r.chords.back().beats;
        constexpr double kNone = -std::numeric_limits<double>::infinity();

        const auto degreeFor = [] (int urDegree) { return (urDegree - 1) % 7 + 1; };

        const auto noteScore = [&] (int i, int urDegree)
        {
            double s = r.weight (i);
            const auto role = roles[static_cast<std::size_t> (i)].role;
            if (role != NoteRole::structural)
                s -= 2.0; // an ornament or a repetition is a poor structural note
            const int c = r.chordIndex (i);
            if (urDegree == head)
            {
                // The head tone sounds over the tonic, early.
                s += r.isTonicChord (c) ? 3.0 : 0.0;
                s += r.note (i).start < 0.34 * totalBeats ? 2.0 : 0.0;
            }
            if (urDegree == 2)
                s += r.isDominantChord (c) ? 4.0 : -1.0;
            if (urDegree == 1)
            {
                s += c == numChords - 1 ? 5.0 : 0.0;
                s += r.isTonicChord (c) ? 2.0 : -2.0;
                s -= 1.5 * static_cast<double> (numChords - 1 - c);
            }
            if (urDegree == last && last == 2)
            {
                // An interruption ends the piece (or the phrase) on the dominant.
                s += c == numChords - 1 ? 5.0 : -1.5 * static_cast<double> (numChords - 1 - c);
            }
            return s;
        };

        // score[d][i]: best line from the head down to ^d, ^d being note i.
        std::vector<std::vector<double>> score (static_cast<std::size_t> (head + 1), std::vector<double> (static_cast<std::size_t> (count), kNone));
        std::vector<std::vector<int>> from (static_cast<std::size_t> (head + 1), std::vector<int> (static_cast<std::size_t> (count), -1));

        for (int i = 0; i < count; ++i)
            if (r.degreeOf (r.note (i).note) == degreeFor (head))
                score[static_cast<std::size_t> (head)][static_cast<std::size_t> (i)] = noteScore (i, head);

        for (int d = head - 1; d >= last; --d)
        {
            for (int i = 0; i < count; ++i)
            {
                if (r.degreeOf (r.note (i).note) != degreeFor (d))
                    continue;
                double best = kNone;
                int bestFrom = -1;
                for (int j = 0; j < i; ++j)
                {
                    const double before = score[static_cast<std::size_t> (d + 1)][static_cast<std::size_t> (j)];
                    if (before == kNone || r.note (j).start >= r.note (i).start - kEpsilon)
                        continue;
                    // One degree lower, in the same register (an octave away costs).
                    const int fall = r.ladder (r.note (j).note) - r.ladder (r.note (i).note);
                    double registerCost = 0.0;
                    if (fall == 1)
                        registerCost = 0.0;
                    else if (fall == 8 || fall == -6)
                        registerCost = 4.0;
                    else
                        continue;
                    if (before - registerCost > best)
                    {
                        best = before - registerCost;
                        bestFrom = j;
                    }
                }
                if (bestFrom >= 0)
                {
                    score[static_cast<std::size_t> (d)][static_cast<std::size_t> (i)] = best + noteScore (i, d);
                    from[static_cast<std::size_t> (d)][static_cast<std::size_t> (i)] = bestFrom;
                }
            }
        }

        LineChoice choice;
        for (int i = 0; i < count; ++i)
        {
            const double s = score[static_cast<std::size_t> (last)][static_cast<std::size_t> (i)];
            if (s == kNone || s <= choice.score)
                continue;
            choice.score = s;
            choice.notes.clear();
            for (int d = last, k = i; k >= 0 && d <= head; ++d)
            {
                choice.notes.push_back (k);
                k = from[static_cast<std::size_t> (d)][static_cast<std::size_t> (k)];
            }
            std::reverse (choice.notes.begin(), choice.notes.end());
        }
        return choice;
    }

    std::optional<Urlinie> findUrlinie (const Reader& r, const std::vector<ReducedNote>& roles)
    {
        if (r.key.numDegrees() != 7 || r.size() < 2 || r.chords.empty())
            return std::nullopt;

        // Every note counts for what it adds over a plain chord tone on a beat, so a
        // longer line wins when its notes are good ones; the simplest line breaks ties.
        std::optional<Urlinie> best;
        double bestScore = -std::numeric_limits<double>::infinity();
        const auto consider = [&] (int head, int last, double prior)
        {
            const auto line = bestLine (r, roles, head, last);
            if (line.notes.empty())
                return;
            constexpr double kPlainNote = 7.0;
            const double total = line.score - kPlainNote * static_cast<double> (line.notes.size()) + prior;
            if (total > bestScore)
            {
                bestScore = total;
                best = Urlinie { head, line.notes, last == 2 };
            }
        };
        consider (3, 1, 1.5);
        consider (5, 1, 0.0);
        consider (8, 1, -1.5);

        // An interruption only when the piece stops on the dominant.
        if (! best && r.isDominantChord (static_cast<int> (r.chords.size()) - 1))
        {
            consider (3, 2, 1.5);
            consider (5, 2, 0.0);
        }
        return best;
    }

    /** Notes rising by step to the head tone from below (Anstieg), in order. */
    std::vector<int> findAscent (const Reader& r, const std::vector<ReducedNote>& roles, int headNote)
    {
        std::vector<int> ascent;
        int target = r.ladder (r.note (headNote).note) - 1;
        for (int j = headNote - 1; j >= 0; --j)
        {
            const int position = r.ladder (r.note (j).note);
            if (position > r.ladder (r.note (headNote).note))
                break; // the line went above the head tone: not an ascent to it
            const auto role = roles[static_cast<std::size_t> (j)].role;
            if (position == target && r.degreeOf (r.note (j).note) != 0
                && (role == NoteRole::structural || role == NoteRole::passing))
            {
                ascent.push_back (j);
                --target;
            }
        }
        std::reverse (ascent.begin(), ascent.end());
        if (ascent.size() < 2)
            return {};
        // It starts from a note of the tonic triad (^1, ^3 or ^5).
        const int first = r.degreeOf (r.note (ascent.front()).note);
        if (first != 1 && first != 3 && first != 5)
            return {};
        return ascent;
    }

    // -- Bass arpeggiation ----------------------------------------------------

    Bassbrechung findBassbrechung (const Reader& r, const std::optional<Urlinie>& line)
    {
        Bassbrechung b;
        const int numChords = static_cast<int> (r.chords.size());
        if (numChords == 0)
            return b;

        if (r.isTonicChord (numChords - 1))
            b.closingTonic = numChords - 1;
        const int end = b.closingTonic >= 0 ? b.closingTonic : numChords;

        // The dominant under ^2 when there is one, else the last dominant before the end.
        if (line && line->notes.size() >= 2)
        {
            const int second = line->interrupted ? line->notes.back() : line->notes[line->notes.size() - 2];
            if (const int c = r.chordIndex (second); r.isDominantChord (c) && c < end + (line->interrupted ? 1 : 0))
                b.dominant = c;
        }
        if (b.dominant < 0)
            for (int c = end - 1; c >= 0; --c)
                if (r.isDominantChord (c))
                {
                    b.dominant = c;
                    break;
                }
        if (b.dominant < 0 && b.closingTonic < 0 && r.isDominantChord (numChords - 1))
            b.dominant = numChords - 1;

        const int before = b.dominant >= 0 ? b.dominant : end;
        for (int c = 0; c < before; ++c)
            if (r.isTonicChord (c))
            {
                b.openingTonic = c;
                break;
            }
        if (b.dominant >= 0)
            for (int c = b.dominant - 1; c > b.openingTonic; --c)
            {
                if (r.isPredominantChord (c))
                {
                    b.predominant = c;
                    break;
                }
                if (! r.isDominantChord (c))
                    break; // only right before the dominant (its prolongation included)
            }
        return b;
    }

    // -- Middleground ---------------------------------------------------------

    void chooseStructuralNotes (const Reader& r, std::vector<ReducedNote>& notes)
    {
        // One structural note per harmony, or per half bar when the harmony lasts a bar or more.
        struct Slot { int chord; double start, end; };
        std::vector<Slot> slots;
        for (std::size_t c = 0; c < r.chords.size(); ++c)
        {
            const auto& chord = r.chords[c];
            const double length = chord.beats >= 4.0 - kEpsilon ? 2.0 : chord.beats;
            for (double t = chord.start; t < chord.start + chord.beats - kEpsilon; t += length)
                slots.push_back ({ static_cast<int> (c), t, std::min (t + length, chord.start + chord.beats) });
        }

        for (const auto& slot : slots)
        {
            std::vector<int> members;
            for (int i = 0; i < r.size(); ++i)
                if (r.chordIndex (i) == slot.chord && r.note (i).start + kEpsilon >= slot.start && r.note (i).start < slot.end - kEpsilon)
                    members.push_back (i);

            int main = -1;
            for (const int i : members)
            {
                const auto role = notes[static_cast<std::size_t> (i)].role;
                if (role == NoteRole::urlinie || role == NoteRole::ascent)
                {
                    main = i;
                    break;
                }
            }
            if (main < 0)
            {
                double best = -std::numeric_limits<double>::infinity();
                for (const int i : members)
                    if (notes[static_cast<std::size_t> (i)].role == NoteRole::structural && r.weight (i) > best + kEpsilon)
                    {
                        best = r.weight (i);
                        main = i;
                    }
            }

            for (const int i : members)
            {
                auto& n = notes[static_cast<std::size_t> (i)];
                if (i == main)
                {
                    if (n.role == NoteRole::structural)
                        n.level = ReductionLevel::middleground;
                    continue;
                }
                if (n.role != NoteRole::structural)
                    continue;

                // Another chord tone: it moves within the harmony.
                const int p = r.previous (i), q = r.next (i);
                const int in = p >= 0 ? r.note (i).note - r.note (p).note : 0;
                const int out = q >= 0 ? r.note (q).note - r.note (i).note : 0;
                if (main < 0)
                {
                    n.level = ReductionLevel::middleground; // nothing stronger in this harmony
                    continue;
                }
                if (p >= 0 && q >= 0 && r.isStep (in) && r.isStep (out))
                    n.role = (in > 0) == (out > 0) ? NoteRole::passing : NoteRole::neighbour;
                else
                    n.role = NoteRole::arpeggiation;
                n.level = ReductionLevel::foreground;
                n.prolongs = main;
            }
        }
    }

    /** The structural note each ornament ultimately belongs to. */
    void resolveProlongations (std::vector<ReducedNote>& notes)
    {
        for (auto& n : notes)
        {
            int target = n.prolongs;
            for (int guard = 0; target >= 0 && guard < static_cast<int> (notes.size()); ++guard)
            {
                const auto& t = notes[static_cast<std::size_t> (target)];
                if (t.level != ReductionLevel::foreground || t.prolongs < 0)
                    break;
                target = t.prolongs;
            }
            n.prolongs = target;
        }
    }

    // -- Linear progressions --------------------------------------------------

    void addProgressions (const Reader& r, const std::vector<ReducedNote>& notes, const std::vector<int>& sequence,
                          bool consecutive, std::vector<LinearProgression>& out)
    {
        const auto structural = [&] (int i) { return notes[static_cast<std::size_t> (i)].level != ReductionLevel::foreground; };
        const auto isUrlinie = [&] (int i)
        {
            const auto role = notes[static_cast<std::size_t> (i)].role;
            return role == NoteRole::urlinie || role == NoteRole::ascent;
        };

        std::size_t a = 0;
        while (a + 1 < sequence.size())
        {
            // A run moving by step in one direction.
            std::size_t b = a;
            int direction = 0;
            while (b + 1 < sequence.size())
            {
                const int i = sequence[b], j = sequence[b + 1];
                const int move = consecutive ? r.note (j).note - r.note (i).note : r.ladder (r.note (j).note) - r.ladder (r.note (i).note);
                const bool step = consecutive ? r.isStep (move) && r.next (i) == j : std::abs (move) == 1;
                const int dir = move > 0 ? 1 : -1;
                if (! step || (direction != 0 && dir != direction))
                    break;
                direction = dir;
                ++b;
            }

            // Its longest stretch between two structural notes of the key.
            bool found = false;
            for (std::size_t first = a; first < b && ! found; ++first)
            {
                if (! structural (sequence[first]) || r.degreeOf (r.note (sequence[first]).note) == 0)
                    continue;
                for (std::size_t last = b; last > first + 1 && ! found; --last)
                {
                    const int i = sequence[first], j = sequence[last];
                    if (! structural (j) || r.degreeOf (r.note (j).note) == 0)
                        continue;
                    const int span = std::abs (r.ladder (r.note (j).note) - r.ladder (r.note (i).note)) + 1;
                    if (span < 3)
                        continue;
                    LinearProgression p;
                    p.notes.assign (sequence.begin() + static_cast<std::ptrdiff_t> (first), sequence.begin() + static_cast<std::ptrdiff_t> (last) + 1);
                    p.span = span;
                    p.descending = direction < 0;
                    // The Urlinie and the initial ascent are not reported again.
                    if (std::all_of (p.notes.begin(), p.notes.end(), isUrlinie))
                        continue;
                    // Nor a line already inside a longer one.
                    const bool inside = std::any_of (out.begin(), out.end(), [&] (const LinearProgression& o)
                    {
                        return std::all_of (p.notes.begin(), p.notes.end(), [&] (int k) { return std::find (o.notes.begin(), o.notes.end(), k) != o.notes.end(); });
                    });
                    if (! inside)
                    {
                        // Drop the shorter lines this one contains.
                        out.erase (std::remove_if (out.begin(), out.end(), [&] (const LinearProgression& o)
                        {
                            return std::all_of (o.notes.begin(), o.notes.end(), [&] (int k) { return std::find (p.notes.begin(), p.notes.end(), k) != p.notes.end(); });
                        }), out.end());
                        out.push_back (std::move (p));
                    }
                    a = last;
                    found = true;
                }
            }
            if (! found)
                a = std::max (a + 1, b);
        }
    }

    std::string caret (int degree) { return "^" + std::to_string (degree); }
} // namespace

SchenkerAnalysis analyseSchenker (const std::vector<ReductionNote>& melody,
                                  const std::vector<ReductionChord>& chords,
                                  const Scale& key,
                                  const std::vector<ReductionNote>& bassLine)
{
    SchenkerAnalysis a;
    const Reader r (melody, chords, key);
    a.notes.resize (melody.size());
    if (melody.empty())
        return a;

    classifyNotes (r, a.notes);

    a.urlinie = findUrlinie (r, a.notes);
    if (a.urlinie)
    {
        const int count = static_cast<int> (a.urlinie->notes.size());
        for (int k = 0; k < count; ++k)
        {
            auto& n = a.notes[static_cast<std::size_t> (a.urlinie->notes[static_cast<std::size_t> (k)])];
            n.role = NoteRole::urlinie;
            n.level = ReductionLevel::background;
            n.urlinieDegree = a.urlinie->head - k;
            n.prolongs = -1;
        }
        a.ascent = findAscent (r, a.notes, a.urlinie->notes.front());
        for (const int i : a.ascent)
        {
            auto& n = a.notes[static_cast<std::size_t> (i)];
            n.role = NoteRole::ascent;
            n.level = ReductionLevel::middleground;
            n.prolongs = -1;
        }
    }

    chooseStructuralNotes (r, a.notes);
    resolveProlongations (a.notes);

    a.bass = findBassbrechung (r, a.urlinie);
    for (const int c : { a.bass.openingTonic, a.bass.dominant, a.bass.closingTonic })
    {
        int found = -1;
        if (c >= 0 && ! bassLine.empty())
        {
            const auto& chord = chords[static_cast<std::size_t> (c)];
            for (std::size_t i = 0; i < bassLine.size() && found < 0; ++i)
            {
                const auto& n = bassLine[i];
                const bool inChord = n.chord >= 0 ? n.chord == c
                                                  : n.start + kEpsilon >= chord.start && n.start < chord.start + chord.beats - kEpsilon;
                if (inChord)
                    found = static_cast<int> (i);
            }
        }
        a.bassNotes.push_back (found);
    }

    // Linear progressions: on the surface (consecutive notes), then between the structural notes.
    std::vector<int> all, structural;
    for (int i = 0; i < r.size(); ++i)
    {
        all.push_back (i);
        if (a.notes[static_cast<std::size_t> (i)].level != ReductionLevel::foreground)
            structural.push_back (i);
    }
    addProgressions (r, a.notes, all, true, a.progressions);
    addProgressions (r, a.notes, structural, false, a.progressions);
    std::sort (a.progressions.begin(), a.progressions.end(), [] (const auto& x, const auto& y) { return x.notes.front() < y.notes.front(); });

    // Is the Ursatz complete?
    const auto& b = a.bass;
    if (a.urlinie && ! a.urlinie->interrupted && b.complete())
    {
        const auto& line = a.urlinie->notes;
        const int second = r.chordIndex (line[line.size() - 2]);
        const int first = r.chordIndex (line.back());
        a.ursatzComplete = second == b.dominant && first == b.closingTonic;
    }

    // Remarks.
    auto& remarks = a.remarks;
    if (key.numDegrees() != 7)
        remarks.push_back (tr ("La ligne fondamentale demande une gamme à 7 degrés (majeur, mineur, modes) : seules les notes structurelles et les ornements "
                               "sont analysés."));
    else if (! a.urlinie)
        remarks.push_back (tr ("Pas de ligne fondamentale : la mélodie ne descend pas par degrés conjoints de ^3, ^5 ou ^8 jusqu'à la tonique."));
    else if (a.urlinie->interrupted)
        remarks.push_back (tr ("Interruption (Unterbrechung) : la ligne s'arrête sur ^2 au-dessus de la dominante, une demi-cadence qui appelle une reprise."));

    if (b.closingTonic < 0)
        remarks.push_back (tr ("La progression ne finit pas sur l'accord de tonique : la basse ne se referme pas."));
    if (b.dominant < 0)
        remarks.push_back (tr ("Pas de dominante avant la fin : l'arpègement de la basse I–V–I est incomplet."));
    if (b.openingTonic < 0 && b.dominant >= 0)
        remarks.push_back (tr ("Pas d'accord de tonique avant la dominante : la basse ne part pas de I."));

    if (a.urlinie && ! a.urlinie->interrupted && b.complete() && ! a.ursatzComplete)
    {
        const auto& line = a.urlinie->notes;
        if (r.chordIndex (line[line.size() - 2]) != b.dominant)
            remarks.push_back (tr ("Le ^2 de la ligne n'est pas soutenu par la dominante structurelle."));
        if (r.chordIndex (line.back()) != b.closingTonic)
            remarks.push_back (tr ("Le ^1 de la ligne n'arrive pas sur l'accord de tonique final."));
    }
    if (a.ursatzComplete)
    {
        std::string degrees;
        for (int d = a.urlinie->head; d >= 1; --d)
            degrees += (degrees.empty() ? "" : "\xe2\x80\x93") + caret (d);
        remarks.insert (remarks.begin(), trf ("Structure fondamentale complète : {0} sur I–V–I.", degrees));
    }
    return a;
}

} // namespace mbox::theory
