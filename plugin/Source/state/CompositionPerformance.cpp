#include "CompositionPerformance.h"

#include "CompositionLines.h"

#include <mbox/rhythm/Rhythm.h>
#include <mbox/theory/Accompaniment.h>
#include <mbox/theory/Form.h>

#include <algorithm>
#include <cmath>

namespace mbox
{

CompositionPerformance performComposition (const AppState& state, int firstStep)
{
    CompositionPerformance result;
    const auto& progression = state.getProgression();
    if (progression.empty())
        return result;

    constexpr double tick = 1.0 / WrittenNote::kTicksPerBeat;
    const auto order = theory::playOrder (state.getSections(), static_cast<int> (progression.size()));

    // The lines, grouped by the chord their notes start in (timed from its start).
    struct LineNote { theory::MotifNote note; float velocity; };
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
                linesByChord[c].push_back ({ n, line == &lines.bass ? 0.8f : 0.75f });
            }
        }
    }

    // The voices of the "Rythmes" tab, when sent to the composition: an "accords" voice replaces the accompaniment.
    const auto& rhythmSection = state.getRhythm();
    const bool withRhythm = rhythmSection.withComposition;
    bool rhythmComps = false;
    for (int v = 0; withRhythm && v < static_cast<int> (rhythmSection.voices.size()); ++v)
        rhythmComps = rhythmComps || (rhythmSection.isAudible (v)
                                      && rhythmSection.voices[static_cast<std::size_t> (v)].sound.kind == rhythm::VoiceSound::Kind::chord);
    std::vector<rhythm::ChordSpan> spans;

    double start = 0.0;
    for (std::size_t step = static_cast<std::size_t> (std::max (0, firstStep)); step < order.size(); ++step)
    {
        const auto i = static_cast<std::size_t> (order[step]);
        const auto& chord = progression[i];
        // The "basse" voices of the rhythm tab play the root in the low octave (C2-B2 in 12-TET).
        spans.push_back ({ start, chord.beats(), chord.notes, 3 * state.getDivisions() + chord.chord.root().value() });

        if (! rhythmComps)
            for (auto& e : theory::realiseAccompaniment (chord.notes, chord.beats(), state.getAccompaniment(), state.getDivisions()))
                result.events.push_back ({ start + e.start, e.length * 0.97, std::move (e.notes), e.velocity, e.upStroke, {}, {} });
        for (const auto& [n, velocity] : linesByChord[i])
            result.events.push_back ({ start + n.start * tick, n.length * tick * 0.95, { n.note }, velocity, false, {}, {} });

        start += chord.beats();
        result.steps.push_back ({ static_cast<int> (i), start });
    }

    if (withRhythm)
        for (auto& e : rhythm::realise (rhythmSection, start, spans))
        {
            if (e.isDrum)
                result.events.push_back ({ e.start, e.length, {}, e.velocity, false, {}, e.drum });
            else
                result.events.push_back ({ e.start, e.length * 0.95, e.notes, e.velocity * (e.notes.size() > 1 ? 0.7f : 0.9f), false,
                                           e.guitar ? sound::Instrument::guitar : sound::Instrument::piano, {} });
        }
    return result;
}

std::vector<sound::NoteEvent> toNoteEvents (const CompositionPerformance& performance, const theory::Tuning& tuning,
                                            sound::Instrument chosen, double secondsPerQuarter, double sampleRate)
{
    std::vector<sound::NoteEvent> events;
    for (const auto& e : performance.events)
    {
        const double start = e.start * secondsPerQuarter;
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

        auto notes = e.notes;
        std::sort (notes.begin(), notes.end());
        if (e.strumUp)
            std::reverse (notes.begin(), notes.end()); // the strings are struck in this order
        std::vector<double> hz;
        for (const int n : notes)
            hz.push_back (tuning.frequencyOf (n));
        const auto chord = sound::chordEvents (hz, e.instrument.value_or (chosen), e.velocity, start, e.length * secondsPerQuarter, sampleRate);
        events.insert (events.end(), chord.begin(), chord.end());
    }
    return events;
}

} // namespace mbox
