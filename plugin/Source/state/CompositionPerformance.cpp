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

std::vector<theory::AccompanimentEvent> accompanimentOf (const AppState& state, const ProgressionChord& chord)
{
    if (state.getAccompaniment() == theory::AccompanimentStyle::written && chord.strokes)
        return theory::realiseStrokes (chord.notes, chord.beats(), *chord.strokes);
    return theory::realiseAccompaniment (chord.notes, chord.beats(), state.getAccompaniment(), state.getDivisions());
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

    const auto tempos = state.chordTempos();
    double start = 0.0;
    for (std::size_t step = static_cast<std::size_t> (std::max (0, firstStep)); step < order.size(); ++step)
    {
        const auto i = static_cast<std::size_t> (order[step]);
        const auto& chord = progression[i];
        // The "basse" voices of the rhythm tab play the root in the low octave (C2-B2 in 12-TET).
        spans.push_back ({ start, chord.beats(), chord.notes, 3 * state.getDivisions() + chord.chord.root().value() });

        if (! rhythmComps)
            for (auto& e : accompanimentOf (state, chord))
                result.events.push_back ({ start + e.start, e.length * 0.97, std::move (e.notes), e.velocity, e.upStroke, {}, {} });
        for (const auto& [n, velocity] : linesByChord[i])
            result.events.push_back ({ start + n.start * tick, n.length * tick * 0.95, { n.note }, velocity, false, {}, {} });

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
        const auto chord = sound::chordEvents (hz, e.instrument.value_or (chosen), e.velocity, start, performance.secondsAt (e.start + e.length) - start, sampleRate,
                                               0.018, struck.cents);
        events.insert (events.end(), chord.begin(), chord.end());
    }
    return events;
}

} // namespace mbox
