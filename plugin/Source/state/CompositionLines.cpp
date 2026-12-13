#include "CompositionLines.h"

#include <algorithm>
#include <numeric>

namespace mbox
{

ShownLines computeShownLines (const AppState& state)
{
    ShownLines result;
    const auto& bassSettings = state.getBassLine();
    const auto& counterSettings = state.getCounterLine();
    if (! bassSettings.enabled && ! counterSettings.enabled)
        return result;

    const auto& progression = state.getProgression();
    const int n = state.getDivisions();

    // The line writer counts in whole "beats": the beat of the time signature (a dotted quarter in 6/8),
    // or a shorter common unit when a chord does not last a whole number of beats.
    int tpb = state.getTimeSignature().beatTicks();
    for (const auto& pc : progression)
        tpb = std::gcd (tpb, pc.ticks);
    tpb = std::max (1, tpb);
    std::vector<theory::LineChord> chords;
    for (const auto& pc : progression)
        chords.push_back ({ pc.chord, pc.notes, std::max (1, pc.ticks / tpb) });

    const auto written = [&] (WrittenVoice voice)
    {
        std::vector<ShownLineNote> shown;
        for (const auto& w : state.getWrittenLine (voice))
            shown.push_back ({ w, progression[static_cast<std::size_t> (w.chordIndex)].chord.pitchClasses().contains (theory::PitchClass::fromNote (w.note, n)) });
        return shown;
    };
    // A line on the beat grid of the line writer, to write another line against it.
    const auto onBeats = [tpb] (const std::vector<ShownLineNote>& line)
    {
        std::vector<theory::LineNote> notes;
        for (const auto& s : line)
        {
            const int beat = s.note.start / tpb;
            notes.push_back ({ s.note.note, s.note.chordIndex, beat, std::max (1, (s.note.end() + tpb - 1) / tpb - beat), s.chordTone });
        }
        return notes;
    };
    const auto generated = [&] (theory::LineRole role, const GeneratedLineSettings& settings, const std::vector<ShownLineNote>& against)
    {
        std::vector<ShownLineNote> shown;
        for (const auto& l : theory::writeLine (chords, state.getKey(), { role, settings.rhythm, settings.variant }, onBeats (against)))
            shown.push_back ({ { l.note, l.chordIndex, l.beat * tpb, l.beats * tpb }, l.chordTone });
        return shown;
    };

    // Lines written by hand first, then the generated ones against them; the bass
    // before the counter-melody, which is written against it.
    if (bassSettings.enabled && bassSettings.written)
        result.bass = written (WrittenVoice::bass);
    if (counterSettings.enabled && counterSettings.written)
        result.melody = written (WrittenVoice::melody);
    if (bassSettings.enabled && ! bassSettings.written)
        result.bass = generated (theory::LineRole::bass, bassSettings, result.melody);
    if (counterSettings.enabled && ! counterSettings.written)
        result.melody = generated (theory::LineRole::counterMelody, counterSettings, result.bass);
    return result;
}

theory::Motif lineAsMotif (const std::vector<WrittenNote>& line, const std::vector<int>& chordStarts)
{
    theory::Motif heard;
    bool tiedFromPrevious = false;
    for (const auto& w : line)
    {
        if (w.chordIndex < 0 || w.chordIndex >= static_cast<int> (chordStarts.size()) - 1)
            continue;
        const int start = chordStarts[static_cast<std::size_t> (w.chordIndex)] + w.start;
        if (tiedFromPrevious && ! heard.empty() && heard.back().note == w.note && heard.back().end() == start)
            heard.back().length += w.length;
        else
            heard.push_back ({ w.note, start, w.length });
        tiedFromPrevious = w.tie;
    }
    return heard;
}

std::vector<WrittenNote> motifAsLine (const theory::Motif& notes, const std::vector<int>& chordStarts, int* dropped)
{
    std::vector<WrittenNote> line;
    int lost = 0;
    if (chordStarts.size() < 2)
    {
        if (dropped != nullptr)
            *dropped = static_cast<int> (notes.size());
        return line;
    }
    const int total = chordStarts.back();
    for (const auto& n : notes)
    {
        if (n.start >= total || n.start < 0)
        {
            ++lost;
            continue;
        }
        for (int t = n.start, e = std::min (n.end(), total); t < e;)
        {
            const auto chord = static_cast<int> (std::upper_bound (chordStarts.begin(), chordStarts.end(), t) - chordStarts.begin()) - 1;
            const int pieceEnd = std::min (e, chordStarts[static_cast<std::size_t> (chord) + 1]);
            line.push_back ({ n.note, chord, t - chordStarts[static_cast<std::size_t> (chord)], pieceEnd - t, pieceEnd < e });
            t = pieceEnd;
        }
    }
    if (dropped != nullptr)
        *dropped = lost;
    return line;
}

void commitWrittenLine (AppState& state, WrittenVoice voice, std::vector<WrittenNote> notes)
{
    const bool bass = voice == WrittenVoice::bass;
    state.setWrittenLine (voice, std::move (notes));
    auto settings = bass ? state.getBassLine() : state.getCounterLine();
    if (! settings.enabled || ! settings.written)
    {
        settings.enabled = settings.written = true;
        bass ? state.setBassLine (settings) : state.setCounterLine (settings);
    }
}

} // namespace mbox
