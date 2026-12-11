#include "MidiExport.h"

#include <cmath>

namespace mbox::midiexport
{

juce::MidiFile build (const Song& song, bool* approximated)
{
    constexpr int ppq = 960;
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
    auto ticks = [] (double beats) { return juce::jmax (0.0, std::round (beats * ppq)); };

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (ppq);

    juce::MidiMessageSequence conductor;
    if (song.title.isNotEmpty())
        conductor.addEvent (juce::MidiMessage::textMetaEvent (3, song.title), 0.0);
    const double tempo = song.tempoBpm > 0.0 ? song.tempoBpm : 120.0;
    conductor.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / tempo)), 0.0);
    conductor.addEvent (juce::MidiMessage::timeSignatureMetaEvent (song.numerator, song.denominator), 0.0);
    midi.addTrack (conductor);

    for (const auto& track : song.tracks)
    {
        if (track.notes.empty())
            continue;
        const int channel = juce::jlimit (1, 16, track.channel);
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, track.name), 0.0);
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
