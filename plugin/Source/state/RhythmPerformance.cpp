#include "RhythmPerformance.h"

#include <algorithm>
#include <cmath>

namespace mbox
{

double rhythmLoopQuarters (const AppState& state, bool followChords)
{
    const double bar = juce::jmax (0.25, state.getRhythm().meter.quarterNotes());
    const auto& progression = state.getProgression();
    if (! followChords || progression.empty())
        return bar;
    double total = 0.0;
    for (const auto& c : progression)
        total += c.beats();
    return std::ceil (total / bar - 1.0e-9) * bar;
}

std::vector<int> rhythmChordAt (const AppState& state, bool followChords, double quarter, int* chordIndex)
{
    const auto& progression = state.getProgression();
    const int N = state.getDivisions();
    int index = -1;

    if (followChords && ! progression.empty())
    {
        const double pos = std::fmod (juce::jmax (0.0, quarter), rhythmLoopQuarters (state, true));
        double t = 0.0;
        index = static_cast<int> (progression.size()) - 1;
        for (std::size_t i = 0; i < progression.size(); ++i)
        {
            t += progression[i].beats();
            if (pos < t - 1.0e-9)
            {
                index = static_cast<int> (i);
                break;
            }
        }
    }
    else if (state.getSelectedChordIndex() >= 0)
    {
        index = state.getSelectedChordIndex();
    }

    if (chordIndex != nullptr)
        *chordIndex = index;

    if (juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
    {
        const auto& c = progression[static_cast<std::size_t> (index)];
        auto notes = c.notes;
        notes.insert (notes.begin(), 3 * N + c.chord.root().value()); // root in the bass, first
        return notes;
    }

    // Tonic triad of the key.
    const auto& key = state.getKey();
    std::vector<int> notes { 3 * N + key.degree (0).value() };
    int prev = -1;
    for (const int d : { 0, 2, 4 })
    {
        int n = 5 * N + key.degree (d).value();
        while (n <= prev)
            n += N;
        notes.push_back (n);
        prev = n;
    }
    return notes;
}

std::vector<sound::SequenceEvent> performRhythmHit (const AppState& state, bool followChords, const rhythm::Voice& v, double quarter, float velocity)
{
    using Kind = rhythm::VoiceSound::Kind;
    std::vector<sound::SequenceEvent> events;
    const auto add = [&] (int note, float level, double delaySeconds)
    {
        sound::SequenceEvent e;
        e.delaySeconds = delaySeconds;
        e.note.instrument = v.sound.guitar ? sound::Instrument::guitar : sound::Instrument::piano;
        e.note.frequencyHz = state.getTuning().frequencyOf (note);
        e.note.velocity = juce::jlimit (0.0f, 1.0f, level);
        events.push_back (e);
    };

    switch (v.sound.kind)
    {
        case Kind::drum:
        {
            sound::SequenceEvent e;
            e.note.instrument = sound::Instrument::drum;
            e.note.drum = v.sound.drum;
            e.note.velocity = juce::jlimit (0.0f, 1.0f, velocity);
            events.push_back (e);
            break;
        }
        case Kind::note:
            add (v.sound.note, velocity * 0.9f, 0.0);
            break;
        case Kind::chordRoot:
            if (const auto notes = rhythmChordAt (state, followChords, quarter); ! notes.empty())
                add (notes.front(), velocity * 0.95f, 0.0);
            break;
        case Kind::chord:
        {
            auto notes = rhythmChordAt (state, followChords, quarter);
            if (notes.size() > 1)
                notes.erase (notes.begin()); // the voicing, without the bass root
            for (std::size_t i = 0; i < notes.size(); ++i)
                add (notes[i], velocity * (0.75f - 0.03f * static_cast<float> (i)), v.sound.guitar ? 0.012 * static_cast<double> (i) : 0.0);
            break;
        }
    }
    return events;
}

double rhythmHitQuarters (const rhythm::Section& section, const rhythm::Hit& h)
{
    const auto& v = section.voices[static_cast<std::size_t> (h.voice)];
    int gap = 1;
    const int n = v.steps();
    while (gap < n && ! rhythm::isOnset (v.pattern[static_cast<std::size_t> ((h.step + gap) % n)]))
        ++gap;
    return juce::jmax (0.25, section.meter.quarterNotes()) * gap / n;
}

sound::Sequence performRhythmLoop (const AppState& state, bool followChords)
{
    const auto& section = state.getRhythm();
    sound::Sequence s;
    s.length = rhythmLoopQuarters (state, followChords);
    s.loop = true;

    const double bar = juce::jmax (0.25, section.meter.quarterNotes());
    const auto hits = rhythm::barHits (section);
    for (int b = 0; b * bar < s.length - 1.0e-9; ++b)
        for (const auto& h : hits)
        {
            const double start = b * bar + h.time;
            for (auto& e : performRhythmHit (state, followChords, section.voices[static_cast<std::size_t> (h.voice)], start, h.velocity))
            {
                e.start = start;
                e.length = rhythmHitQuarters (section, h) * 0.92;
                s.events.push_back (e);
            }
        }
    s.sort();
    return s;
}

} // namespace mbox
