#include "CompositionPerformance.h"

#include "CompositionLines.h"

#include <mbox/rhythm/Rhythm.h>
#include <mbox/theory/Accompaniment.h>
#include <mbox/theory/Form.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace mbox
{

std::vector<theory::ji::ChordIntonation> intoneComposition (const AppState& state)
{
    const auto& progression = state.getProgression();
    std::vector<theory::ji::IntonedInput> chords;
    for (const int i : theory::playOrder (state.getSections(), static_cast<int> (progression.size())))
    {
        const auto& chord = progression[static_cast<std::size_t> (i)];
        // A root of the voicing, or a low one when it is left out.
        const auto isRoot = [&] (int note) { return theory::PitchClass::fromNote (note, state.getDivisions()) == chord.chord.root(); };
        const auto root = std::find_if (chord.notes.begin(), chord.notes.end(), isRoot);
        chords.push_back ({ chord.notes, root != chord.notes.end() ? *root : state.getTuning().noteOf (chord.chord.root(), 2) });
    }
    return theory::ji::adaptProgression (state.getTuning(), chords, state.getIntonation().primeLimit, state.getIntonation().anchor);
}

theory::ji::ChordIntonation intoneChord (const AppState& state, int chord)
{
    const auto order = theory::playOrder (state.getSections(), static_cast<int> (state.getProgression().size()));
    const auto step = std::find (order.begin(), order.end(), chord);
    return step != order.end() ? intoneComposition (state)[static_cast<std::size_t> (step - order.begin())] : theory::ji::ChordIntonation {};
}

std::vector<double> centsForNotes (const theory::Tuning& tuning, const theory::ji::ChordIntonation& intonation, const std::vector<int>& notes)
{
    std::vector<double> cents;
    for (const int note : notes)
        cents.push_back (theory::ji::centsFor (tuning, intonation, note));
    return cents;
}

std::vector<theory::AccompanimentEvent> accompanimentOf (const AppState& state, const ProgressionChord& chord, std::optional<double> tempo)
{
    const double tremoloStep = theory::tremoloStepFor (tempo.value_or (state.getTempo()));
    if (chord.gesture == theory::ChordGesture::tremolo)
        return theory::realiseTremolo (chord.notes, 0.0, chord.beats(), tremoloStep);

    auto events = state.getAccompaniment() == theory::AccompanimentStyle::written && chord.strokes
                    ? theory::realiseStrokes (chord.notes, chord.beats(), *chord.strokes, tremoloStep)
                    : theory::realiseAccompaniment (chord.notes, chord.beats(), state.getAccompaniment(), state.getDivisions(), tremoloStep);
    if (chord.gesture == theory::ChordGesture::rolled)
        for (auto& e : events)
            e.rolled = true;
    return events;
}

double CompositionPerformance::secondsAt (double quarter) const noexcept
{
    double seconds = 0.0, from = 0.0, perQuarter = 1.0;
    for (const auto& s : steps)
    {
        perQuarter = 60.0 / s.tempo;
        if (quarter <= s.end)
            break;
        seconds += (s.end - from) * perQuarter;
        from = s.end;
    }
    return seconds + (quarter - from) * perQuarter;
}

void CompositionPerformance::setTempo (double quartersPerMinute) noexcept
{
    for (auto& s : steps)
        s.tempo = quartersPerMinute;
}

void CompositionPerformance::scaleTempo (double factor) noexcept
{
    for (auto& s : steps)
        s.tempo *= factor;
}

namespace
{
    /** What is struck with a rolled chord (from `first` on) takes its place in the roll: the bass before it, the melody after it. */
    void joinRolls (std::vector<PerformedEvent>& events, std::size_t first)
    {
        const auto together = [] (const PerformedEvent& a, const PerformedEvent& b) { return std::abs (a.start - b.start) < 1.0e-6; };
        for (std::size_t i = first; i < events.size(); ++i)
        {
            if (events[i].rollCount == 0 || events[i].rollFrom != 0)
                continue;
            std::vector<int> all;
            bool grouped = false; // by an earlier event of the same roll
            for (std::size_t j = first; j < events.size(); ++j)
                if (together (events[i], events[j]))
                {
                    grouped = grouped || (j < i && events[j].rollCount > 0);
                    all.insert (all.end(), events[j].notes.begin(), events[j].notes.end());
                }
            if (grouped)
                continue;
            std::sort (all.begin(), all.end());
            for (std::size_t j = first; j < events.size(); ++j)
                if (together (events[i], events[j]) && ! events[j].notes.empty())
                {
                    const int lowest = *std::min_element (events[j].notes.begin(), events[j].notes.end());
                    events[j].rollFrom = static_cast<int> (std::lower_bound (all.begin(), all.end(), lowest) - all.begin());
                    events[j].rollCount = static_cast<int> (all.size());
                }
        }
    }
} // namespace

namespace
{
    /** An "accords" voice of the "Rythmes" tab replaces the accompaniment. */
    bool rhythmPlaysChords (const AppState& state)
    {
        const auto& section = state.getRhythm();
        for (int v = 0; section.withComposition && v < static_cast<int> (section.voices.size()); ++v)
            if (section.isAudible (v) && section.voices[static_cast<std::size_t> (v)].sound.kind == rhythm::VoiceSound::Kind::chord)
                return true;
        return false;
    }
} // namespace

CompositionPerformance performComposition (const AppState& state, int firstStep)
{
    CompositionPerformance result;
    const auto& progression = state.getProgression();
    if (progression.empty())
        return result;

    constexpr double tick = 1.0 / WrittenNote::kTicksPerBeat;
    const auto order = theory::playOrder (state.getSections(), static_cast<int> (progression.size()));

    // The lines, grouped by the chord their notes start in (timed from its start).
    struct LineNote { theory::MotifNote note; float velocity; PerformedEvent::Part part; };
    const auto starts = state.chordStartTicks();
    std::vector<std::vector<LineNote>> linesByChord (progression.size());
    const auto lines = computeShownLines (state);
    for (const auto* line : { &lines.bass, &lines.melody })
    {
        std::vector<WrittenNote> written;
        for (const auto& s : *line)
            written.push_back (s.note);
        for (auto n : lineAsMotif (written, starts))
        {
            const auto c = static_cast<std::size_t> (std::upper_bound (starts.begin(), starts.end(), n.start) - starts.begin() - 1);
            if (c < progression.size())
            {
                n.start -= starts[c];
                const bool isBass = line == &lines.bass;
                linesByChord[c].push_back ({ n, isBass ? 0.8f : 0.75f, isBass ? PerformedEvent::Part::bass : PerformedEvent::Part::melody });
            }
        }
    }

    // The voices of the "Rythmes" tab, when sent to the composition: an "accords" voice replaces the accompaniment.
    const auto& rhythmSection = state.getRhythm();
    const bool withRhythm = rhythmSection.withComposition;
    const bool rhythmComps = rhythmPlaysChords (state);
    std::vector<rhythm::ChordSpan> spans;

    const auto tempos = state.chordTempos();
    double start = 0.0;
    for (std::size_t step = static_cast<std::size_t> (std::max (0, firstStep)); step < order.size(); ++step)
    {
        const auto i = static_cast<std::size_t> (order[step]);
        const auto& chord = progression[i];
        const auto firstOfChord = result.events.size();
        // The "basse" voices of the rhythm tab play the root in the low octave (C2-B2 in 12-TET).
        spans.push_back ({ start, chord.beats(), chord.notes, 3 * state.getDivisions() + chord.chord.root().value() });

        if (! rhythmComps)
            for (auto& e : accompanimentOf (state, chord, tempos[i]))
            {
                PerformedEvent struck { start + e.start, e.length * 0.97, std::move (e.notes), e.velocity, e.upStroke, {}, {} };
                struck.rollCount = e.rolled ? static_cast<int> (struck.notes.size()) : 0;
                result.events.push_back (std::move (struck));
            }
        for (const auto& [n, velocity, part] : linesByChord[i])
        {
            PerformedEvent sung { start + n.start * tick, n.length * tick * 0.95, { n.note }, velocity, false, {}, {} };
            sung.part = part;
            result.events.push_back (std::move (sung));
        }
        joinRolls (result.events, firstOfChord);

        start += chord.beats();
        result.steps.push_back ({ static_cast<int> (i), start, tempos[i] });
    }

    if (withRhythm)
        for (auto& e : rhythm::realise (rhythmSection, start, spans))
        {
            if (e.isDrum)
                result.events.push_back ({ e.start, e.length, {}, e.velocity, false, {}, e.drum });
            else
                result.events.push_back ({ e.start, e.length * 0.95, e.notes, e.velocity * (e.notes.size() > 1 ? 0.7f : 0.9f), false,
                                           e.guitar ? sound::Instrument::guitar : sound::Instrument::piano, {} });
            result.events.back().part = PerformedEvent::Part::rhythm;
        }

    // Every note is tuned to the chord it starts on.
    const auto intonation = intoneComposition (state);
    for (auto& e : result.events)
    {
        const auto step = std::upper_bound (result.steps.begin(), result.steps.end(), e.start + 1.0e-6,
                                            [] (double t, const PerformedStep& s) { return t < s.end; });
        const auto index = static_cast<std::size_t> (std::max (0, firstStep)) + static_cast<std::size_t> (step - result.steps.begin());
        if (! e.drum && index < intonation.size())
            e.cents = centsForNotes (state.getTuning(), intonation[index], e.notes);
    }
    return result;
}

theory::ChordGesture shownGesture (const AppState& state, const ProgressionChord& chord)
{
    using theory::ChordGesture;
    if (chord.gesture != ChordGesture::together)
        return chord.gesture;
    switch (state.getAccompaniment())
    {
        case theory::AccompanimentStyle::rolled:  return ChordGesture::rolled;
        case theory::AccompanimentStyle::tremolo: return ChordGesture::tremolo;
        case theory::AccompanimentStyle::written:
            if (chord.strokes)
                for (const auto& s : *chord.strokes)
                    if (s.start == 0 && s.gesture != ChordGesture::together)
                        return s.gesture;
            break;
        default: break;
    }
    return ChordGesture::together;
}

std::vector<theory::StruckChord> shownStrokes (const AppState& state, const ProgressionChord& chord)
{
    using theory::AccompanimentStyle;
    using theory::ChordGesture;
    const auto style = state.getAccompaniment();
    auto notes = chord.notes;
    std::sort (notes.begin(), notes.end());

    std::vector<theory::StruckChord> result;
    if (chord.gesture == ChordGesture::tremolo || style == AccompanimentStyle::block || style == AccompanimentStyle::rolled
        || style == AccompanimentStyle::tremolo || (style == AccompanimentStyle::written && ! chord.strokes) || rhythmPlaysChords (state))
    {
        result.push_back ({ 0, chord.ticks, std::move (notes), shownGesture (state, chord) });
        return result;
    }

    if (style == AccompanimentStyle::written)
    {
        for (const auto& s : *chord.strokes)
        {
            if (s.start >= chord.ticks)
                continue;
            theory::StruckChord p { s.start, s.length, {}, chord.gesture != ChordGesture::together ? chord.gesture : s.gesture };
            for (std::size_t i = 0; i < notes.size(); ++i)
                if (s.notes == 0 || (i < 32 && (s.notes >> i & 1u) != 0))
                    p.notes.push_back (notes[i]);
            result.push_back (std::move (p));
        }
        return result;
    }

    // Notes played a little short are written full.
    constexpr int kSixteenth = theory::kTicksPerQuarter / 4;
    for (auto& e : accompanimentOf (state, chord))
        result.push_back ({ static_cast<int> (std::lround (e.start * theory::kTicksPerQuarter)),
                            std::max (1, static_cast<int> (std::ceil (e.length * 4.0 - 0.01))) * kSixteenth, std::move (e.notes),
                            e.rolled ? ChordGesture::rolled : ChordGesture::together });
    if (style == AccompanimentStyle::arpeggioUp || style == AccompanimentStyle::arpeggioUpDown)
        for (std::size_t i = 0; i + 1 < result.size(); ++i)
            result[i].length = std::max (1, result[i + 1].start - result[i].start);
    return result;
}

double rollSecondsBetween (int rollCount, double lengthSeconds) noexcept
{
    return rollCount > 0 ? std::min ({ 0.045, 0.36 / rollCount, 0.5 * lengthSeconds / rollCount }) : 0.0;
}

StruckNotes inStrikingOrder (const std::vector<int>& notes, const std::vector<double>& cents, bool strumUp)
{
    std::vector<std::pair<int, double>> pairs;
    for (std::size_t i = 0; i < notes.size(); ++i)
        pairs.emplace_back (notes[i], i < cents.size() ? cents[i] : 0.0);
    std::sort (pairs.begin(), pairs.end());
    if (strumUp)
        std::reverse (pairs.begin(), pairs.end());

    StruckNotes struck;
    for (const auto& [note, c] : pairs)
    {
        struck.notes.push_back (note);
        struck.cents.push_back (c);
    }
    return struck;
}

std::vector<sound::NoteEvent> toNoteEvents (const CompositionPerformance& performance, const theory::Tuning& tuning,
                                            sound::Instrument chosen, double sampleRate)
{
    std::vector<sound::NoteEvent> events;
    for (const auto& e : performance.events)
    {
        const double start = performance.secondsAt (e.start);
        if (e.drum)
        {
            sound::NoteEvent hit;
            hit.instrument = sound::Instrument::drum;
            hit.drum = *e.drum;
            hit.velocity = std::clamp (e.velocity, 0.0f, 1.0f);
            hit.startSample = static_cast<std::int64_t> (std::llround (start * sampleRate));
            events.push_back (hit);
            continue;
        }

        const auto struck = inStrikingOrder (e.notes, e.cents, e.strumUp);
        std::vector<double> hz;
        for (const int n : struck.notes)
            hz.push_back (tuning.frequencyOf (n));
        const double length = performance.secondsAt (e.start + e.length) - start;
        const double roll = rollSecondsBetween (e.rollCount, length);
        const auto chord = sound::chordEvents (hz, e.instrument.value_or (chosen), e.velocity, start + e.rollFrom * roll,
                                               length - e.rollFrom * roll, sampleRate,
                                               e.rollCount > 0 ? roll : 0.018, struck.cents, e.rollCount > 0);
        events.insert (events.end(), chord.begin(), chord.end());
    }
    return events;
}

} // namespace mbox
