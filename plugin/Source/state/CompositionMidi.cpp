#include "CompositionMidi.h"

#include "CompositionLines.h"

#include <mbox/sound/Percussion.h>

#include <utility>
#include <vector>

namespace mbox
{

juce::String partName (CompositionPart part)
{
    switch (part)
    {
        case CompositionPart::chords: return "Accords";
        case CompositionPart::melody: return "Melodie";
        case CompositionPart::bass:   return "Basse";
        case CompositionPart::all:    break;
    }
    return "Composition";
}

double quartersPerMinute (const AppState& state, double beatsPerMinute)
{
    return beatsPerMinute * state.getTimeSignature().beatTicks() / WrittenNote::kTicksPerBeat;
}

rhythm::ChordSpan rhythmSpan (const AppState& state, const ProgressionChord& c, double startQuarters)
{
    // The "basse" voices of the rhythm tab play the root in the low octave (C2-B2 in 12-TET).
    const int n = state.getDivisions();
    return { startQuarters, c.beats(), c.notes, 3 * n + c.chord.root().value() };
}

midiexport::Song compositionSong (const AppState& state, double beatsPerMinute, CompositionPart part)
{
    const auto& progression = state.getProgression();
    const auto wants = [part] (CompositionPart p) { return part == CompositionPart::all || part == p; };

    midiexport::Song song;
    song.title = part == CompositionPart::all ? juce::String ("Music Box 2 - composition") : "Music Box 2 - " + partName (part);
    song.tempoBpm = quartersPerMinute (state, beatsPerMinute);
    song.tuning = state.getTuning();
    song.numerator = state.getTimeSignature().numerator;
    song.denominator = state.getTimeSignature().denominator;

    midiexport::Track chords { partName (CompositionPart::chords), 1, {} }, melody { partName (CompositionPart::melody), 2, {} },
                      bass { partName (CompositionPart::bass), 3, {} };

    if (wants (CompositionPart::chords))
    {
        double beat = 0.0;
        for (const auto& c : progression)
        {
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
            spans.push_back (rhythmSpan (state, c, beat));
            beat += c.beats();
        }
        midiexport::Track drums { "Percussions", 10, {}, true };
        std::vector<midiexport::Track> pitched (section.voices.size());
        int channel = 4;
        for (std::size_t v = 0; v < section.voices.size(); ++v)
        {
            pitched[v].name = juce::String::fromUTF8 (section.voices[v].name.c_str());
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
