#include "CompositionMidi.h"

#include "CompositionLines.h"
#include "CompositionPerformance.h"

#include <mbox/rhythm/Rhythm.h>
#include <mbox/sound/Percussion.h>

#include <utility>
#include <vector>

namespace mbox
{

juce::String partName (CompositionPart part)
{
    switch (part)
    {
        case CompositionPart::chords: return loc ("Accords");
        case CompositionPart::melody: return loc ("Melodie");
        case CompositionPart::bass:   return loc ("Basse");
        case CompositionPart::all:    break;
    }
    return loc ("Composition");
}

double quartersPerMinute (const AppState& state, double beatsPerMinute)
{
    return beatsPerMinute * state.getTimeSignature().beatTicks() / WrittenNote::kTicksPerBeat;
}

midiexport::Song compositionSong (const AppState& state, std::optional<double> oneTempo, CompositionPart part)
{
    const auto& progression = state.getProgression();
    const auto wants = [part] (CompositionPart p) { return part == CompositionPart::all || part == p; };

    midiexport::Song song;
    song.title = part == CompositionPart::all ? loc ("Music Box 2 - composition") : loc ("Music Box 2 - {0}", partName (part));
    const auto tempos = oneTempo ? std::vector<double> (progression.size(), *oneTempo) : state.chordTempos();
    song.tempoBpm = ! tempos.empty() ? tempos.front() : state.getTempo();
    double changeBeat = 0.0;
    for (std::size_t i = 0; i < progression.size(); ++i)
    {
        if (i > 0 && ! juce::approximatelyEqual (tempos[i], tempos[i - 1]))
            song.tempoChanges.push_back ({ changeBeat, tempos[i] });
        changeBeat += progression[i].beats();
    }
    song.tuning = state.getTuning();
    song.numerator = state.getTimeSignature().numerator;
    song.denominator = state.getTimeSignature().denominator;

    midiexport::Track chords { partName (CompositionPart::chords), 1, {} }, melody { partName (CompositionPart::melody), 2, {} },
                      bass { partName (CompositionPart::bass), 3, {} };

    if (wants (CompositionPart::chords))
    {
        double beat = 0.0;
        for (std::size_t i = 0; i < progression.size(); ++i)
        {
            const auto& c = progression[i];
            // Held chords, easier to rework; but the rhythm written for a piece, the rolls and the tremolos are a part of it.
            if ((state.getAccompaniment() == theory::AccompanimentStyle::written && c.strokes) || c.gesture != theory::ChordGesture::together)
                for (const auto& e : accompanimentOf (state, c, tempos[i]))
                {
                    const double beatSeconds = 60.0 / juce::jmax (1.0, tempos[i]);
                    const double roll = e.rolled ? rollSecondsBetween (static_cast<int> (e.notes.size()), e.length * beatSeconds) / beatSeconds : 0.0;
                    for (std::size_t k = 0; k < e.notes.size(); ++k)
                        chords.notes.push_back ({ e.notes[k], beat + e.start + static_cast<double> (k) * roll, beat + e.start + e.length, 0.6f });
                }
            else
                for (const int note : c.notes)
                    chords.notes.push_back ({ note, beat, beat + c.beats(), 0.6f });
            beat += c.beats();
        }
    }

    const auto lines = computeShownLines (state);
    const auto starts = state.chordStartTicks();
    auto addLine = [&] (const std::vector<ShownLineNote>& shown, midiexport::Track& track, float velocity)
    {
        std::vector<WrittenNote> notes;
        for (const auto& s : shown)
            notes.push_back (s.note);
        constexpr double tickBeats = 1.0 / WrittenNote::kTicksPerBeat;
        for (const auto& n : lineAsMotif (notes, starts)) // tied notes joined
            track.notes.push_back ({ n.note, n.start * tickBeats, n.end() * tickBeats, velocity });
    };
    if (wants (CompositionPart::melody))
        addLine (lines.melody, melody, 0.8f);
    if (wants (CompositionPart::bass))
        addLine (lines.bass, bass, 0.75f);
    song.tracks = { std::move (chords), std::move (melody), std::move (bass) };

    // Voices of the "Rythmes" tab sent to the composition: drums on channel 10 (General MIDI), one track per pitched voice.
    if (const auto& section = state.getRhythm(); part == CompositionPart::all && section.withComposition)
    {
        std::vector<rhythm::ChordSpan> spans;
        double beat = 0.0;
        for (const auto& c : progression)
        {
            // The "basse" voices play the root in the low octave, as in performComposition.
            spans.push_back ({ beat, c.beats(), c.notes, 3 * state.getDivisions() + c.chord.root().value() });
            beat += c.beats();
        }
        midiexport::Track drums { loc ("Percussions"), 10, {}, true };
        std::vector<midiexport::Track> pitched (section.voices.size());
        int channel = 4;
        for (std::size_t v = 0; v < section.voices.size(); ++v)
        {
            pitched[v].name = loc (section.voices[v].name);
            pitched[v].channel = juce::jmin (16, channel);
            if (section.voices[v].sound.kind != rhythm::VoiceSound::Kind::drum && ++channel == 10)
                ++channel;
        }
        for (const auto& e : rhythm::realise (section, beat, spans))
        {
            if (e.isDrum)
                drums.notes.push_back ({ sound::generalMidiNote (e.drum), e.start, e.start + e.length, e.velocity });
            else
                for (const int n : e.notes)
                    pitched[static_cast<std::size_t> (e.voice)].notes.push_back ({ n, e.start, e.start + e.length, e.velocity * 0.85f });
        }
        song.tracks.push_back (std::move (drums));
        for (auto& t : pitched)
            song.tracks.push_back (std::move (t));
    }
    return song;
}

} // namespace mbox
