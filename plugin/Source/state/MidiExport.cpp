#include "MidiExport.h"

#include "Localisation.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mbox::midiexport
{

namespace
{
    constexpr int ppq = 960;

    double ticks (double beats) { return juce::jmax (0.0, std::round (beats * ppq)); }

    juce::MidiMessage toJuce (const midi::Message& m, double time)
    {
        return juce::MidiMessage (m.data(), static_cast<int> (m.size()), time);
    }
} // namespace

juce::MidiFile build (const Song& song, bool* approximated)
{
    // A track through the microtonal encoder: its setup at the start, then the
    // notes in time order (releases before attacks at the same tick).
    // True when some note is off its pitch.
    auto encodeMicrotonal = [] (juce::MidiMessageSequence& seq, const Track& track, const Song& s, int channel)
    {
        auto settings = s.output;
        settings.channel = channel;
        midi::MicrotonalEncoder encoder (settings, s.tuning);

        struct Event { std::int64_t tick; bool on; int note; int velocity; };
        std::vector<Event> events;
        for (const auto& n : track.notes)
        {
            const double on = ticks (n.start);
            const double off = juce::jmax (on + 1.0, ticks (n.end) - 1.0);
            events.push_back ({ static_cast<std::int64_t> (on), true, n.note, juce::jlimit (1, 127, juce::roundToInt (n.velocity * 127.0f)) });
            events.push_back ({ static_cast<std::int64_t> (off), false, n.note, 0 });
        }
        std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
        {
            return a.tick < b.tick || (a.tick == b.tick && ! a.on && b.on);
        });

        if (settings.mode == midi::OutputMode::mappedKeys)
            seq.addEvent (juce::MidiMessage::textMetaEvent (1, midi::kMappedKeysMarker), 0.0);
        for (const auto& m : encoder.start())
            seq.addEvent (toJuce (m, 0.0));
        for (const auto& e : events)
            for (const auto& m : e.on ? encoder.noteOn (e.note, e.velocity) : encoder.noteOff (e.note))
                seq.addEvent (toJuce (m, static_cast<double> (e.tick)));
        return encoder.approximated();
    };

    const theory::Tuning twelve = theory::Tuning().withConcertA (song.tuning.concertA());
    const bool isTwelve = song.tuning.divisions() == 12;
    bool moved = false;

    auto toMidi = [&] (int note)
    {
        if (isTwelve)
            return juce::jlimit (0, 127, note);
        double cents = 0.0;
        const int n = twelve.nearestNote (song.tuning.frequencyOf (note), &cents);
        if (std::abs (cents) > 1.0)
            moved = true;
        return juce::jlimit (0, 127, n);
    };

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (ppq);

    const auto filled = std::count_if (song.tracks.begin(), song.tracks.end(), [] (const Track& t) { return ! t.notes.empty(); });
    const bool merged = song.compact && filled == 1;

    juce::MidiMessageSequence conductor;
    if (song.title.isNotEmpty() && ! merged)
        conductor.addEvent (juce::MidiMessage::textMetaEvent (3, song.title), 0.0);
    const auto addTempo = [&conductor] (double bpm, double beat)
    {
        conductor.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / (bpm > 0.0 ? bpm : 120.0))), ticks (beat));
    };
    addTempo (song.tempoBpm, 0.0);
    for (const auto& change : song.tempoChanges)
        addTempo (change.tempoBpm, change.beat);
    conductor.addEvent (juce::MidiMessage::timeSignatureMetaEvent (song.numerator, song.denominator), 0.0);
    if (! merged)
        midi.addTrack (conductor);

    for (const auto& track : song.tracks)
    {
        if (track.notes.empty())
            continue;
        const int channel = juce::jlimit (1, 16, track.channel);
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, track.name), 0.0);
        if (merged)
            seq.addSequence (conductor, 0.0);

        if (! track.midiNotes && song.output.mode != midi::OutputMode::nearest12)
        {
            if (encodeMicrotonal (seq, track, song, channel))
                moved = true;
            seq.updateMatchedPairs();
            midi.addTrack (seq);
            continue;
        }

        for (const auto& n : track.notes)
        {
            const auto note = track.midiNotes ? juce::jlimit (0, 127, n.note) : toMidi (n.note);
            const double on = ticks (n.start);
            // Released a tick early, so that a repeated note never overlaps itself.
            const double off = juce::jmax (on + 1.0, ticks (n.end) - 1.0);
            seq.addEvent (juce::MidiMessage::noteOn (channel, note, juce::jlimit (0.0f, 1.0f, n.velocity)), on);
            seq.addEvent (juce::MidiMessage::noteOff (channel, note), off);
        }
        seq.updateMatchedPairs();
        midi.addTrack (seq);
    }

    if (approximated != nullptr)
        *approximated = moved;
    return midi;
}

juce::String exportRemark (const midi::OutputSettings& output, const theory::Tuning& tuning, bool approximated)
{
    if (output.mode == midi::OutputMode::nearest12)
        return approximated ? loc (" (notes arrondies en 12-TET)") : juce::String();
    if (tuning.isTwelveTet() && output.mode != midi::OutputMode::mappedKeys)
        return {};
    auto text = loc (", encodé en {0}", midi::modeName (output.mode));
    if (approximated)
        text << loc (" (notes hors de portée approchées)");
    return text;
}

bool write (const juce::MidiFile& midi, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && midi.writeTo (out);
}

juce::File withMidiExtension (juce::File file)
{
    if (file != juce::File() && ! file.hasFileExtension ("mid;midi"))
        file = file.withFileExtension ("mid");
    return file;
}

} // namespace mbox::midiexport
