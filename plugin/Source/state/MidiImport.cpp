#include "MidiImport.h"

#include <mbox/analysis/Transcription.h>
#include <mbox/theory/Voicing.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace mbox::midiimport
{

namespace
{
    constexpr int kDrumChannel = 10;
    constexpr double kBendRangeSemitones = 2.0; // General MIDI default

    enum class Role { none, melody, bass };

    Role roleOfTrackName (juce::String name)
    {
        name = name.toLowerCase();
        for (const char* word : { "basse", "bass", "contrebasse", "basso" })
            if (name.contains (word))
                return Role::bass;
        for (const char* word : { "melod", "m\xc3\xa9lod", "lead", "chant", "voix", "voice", "vocal", "solo", "theme", "th\xc3\xa8me" })
            if (name.contains (juce::String::fromUTF8 (word)))
                return Role::melody;
        return Role::none;
    }

    std::optional<theory::Mode> modeOf (const theory::Scale& key)
    {
        const auto* type = &key.type();
        if (type == &theory::scales::major)
            return theory::Mode::Major;
        if (type == &theory::scales::naturalMinor || type == &theory::scales::harmonicMinor || type == &theory::scales::melodicMinor)
            return theory::Mode::Minor;
        return std::nullopt;
    }

    /** A voicing over the bass that moves the least from the previous chord (as the audio import). */
    std::vector<int> voicingFor (const analysis::ImportedChord& c, const theory::Tuning& tuning, const std::vector<int>& previous)
    {
        const int bassNote = tuning.noteOf (c.bass.value_or (c.chord.root()), 3);
        const auto voicings = theory::keyboardVoicings (c.chord, bassNote);
        auto fallback = c.chord.voicing (tuning.noteOf (c.chord.root(), 4));
        fallback.insert (fallback.begin(), bassNote);
        std::sort (fallback.begin(), fallback.end());
        fallback.erase (std::unique (fallback.begin(), fallback.end()), fallback.end());
        if (voicings.empty())
            return fallback;
        const int best = theory::closestVoicingIndex (voicings, previous.empty() ? fallback : previous);
        return voicings[static_cast<std::size_t> (juce::jmax (0, best))];
    }
} // namespace

int beatsPerBar (int numerator, int denominator)
{
    if (numerator <= 0 || denominator <= 0 || (numerator * 4) % denominator != 0)
        return 4;
    const int beats = numerator * 4 / denominator;
    return juce::isPositiveAndBelow (beats, 9) && beats > 0 ? beats : 4;
}

FileContent read (const juce::File& file, const theory::Tuning& tuning)
{
    FileContent content;
    juce::FileInputStream stream (file);
    juce::MidiFile midi;
    if (! stream.openedOk() || ! midi.readFrom (stream))
    {
        content.error = juce::String::fromUTF8 ("Impossible de lire ") + file.getFileName() + juce::String::fromUTF8 (" (fichier MIDI invalide ?)");
        return content;
    }

    // Times in quarter notes: ticks per quarter note, or (SMPTE files) seconds at 120 BPM.
    const short format = midi.getTimeFormat();
    double ticksPerBeat = format > 0 ? format : 0.0;
    if (format <= 0)
    {
        midi.convertTimestampTicksToSeconds();
        ticksPerBeat = 0.0;
    }
    auto beatOf = [&] (double timestamp) { return ticksPerBeat > 0.0 ? timestamp / ticksPerBeat : timestamp * 2.0; };

    // Conductor information: the first tempo and time signature, wherever they are.
    {
        juce::MidiMessageSequence tempos, signatures;
        midi.findAllTempoEvents (tempos);
        midi.findAllTimeSigEvents (signatures);
        if (tempos.getNumEvents() > 0)
        {
            const double secondsPerQuarter = tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote();
            if (secondsPerQuarter > 0.0)
                content.tempoBpm = 60.0 / secondsPerQuarter;
        }
        if (signatures.getNumEvents() > 0)
            signatures.getEventPointer (0)->message.getTimeSignatureInfo (content.numerator, content.denominator);
    }

    const theory::Tuning twelve = theory::Tuning().withConcertA (tuning.concertA());
    std::map<int, Role> roles; // part -> role from the track name
    std::vector<int> parts;

    for (int t = 0; t < midi.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence track (*midi.getTrack (t));
        track.updateMatchedPairs();

        Role role = Role::none;
        std::array<double, 17> bend {}; // current pitch bend of each channel, in semitones

        for (int i = 0; i < track.getNumEvents(); ++i)
        {
            const auto* event = track.getEventPointer (i);
            const auto& m = event->message;
            if (m.isTrackNameEvent())
                role = roleOfTrackName (m.getTextFromTextMetaEvent());
            else if (m.isPitchWheel())
                bend[static_cast<std::size_t> (m.getChannel())] = (m.getPitchWheelValue() - 8192) / 8192.0 * kBendRangeSemitones;

            if (! m.isNoteOn() || m.getChannel() == kDrumChannel)
                continue;

            const double start = beatOf (m.getTimeStamp());
            const double end = event->noteOffObject != nullptr ? beatOf (event->noteOffObject->message.getTimeStamp()) : start + 1.0;
            if (end <= start)
                continue;

            // 12-TET note (+ pitch bend) -> closest note of the tuning.
            const double semitones = bend[static_cast<std::size_t> (m.getChannel())];
            const double hz = twelve.frequencyOf (m.getNoteNumber()) * std::pow (2.0, semitones / 12.0);
            double cents = 0.0;
            const int note = tuning.nearestNote (hz, &cents);
            if (std::abs (cents) > 5.0)
                content.approximated = true;

            const int part = t * 16 + m.getChannel() - 1;
            content.notes.push_back ({ start, end, note, part });
            if (std::find (parts.begin(), parts.end(), part) == parts.end())
            {
                parts.push_back (part);
                roles[part] = role;
            }
        }
    }
    content.numParts = static_cast<int> (parts.size());

    // Named roles, only when exactly one part has the role (a piano named "Basse" with two hands is no bass).
    auto single = [&] (Role r) -> std::optional<int>
    {
        std::optional<int> found;
        for (const auto& [part, role] : roles)
            if (role == r)
            {
                if (found)
                    return std::nullopt;
                found = part;
            }
        return found;
    };
    content.melodyPart = single (Role::melody);
    content.bassPart = single (Role::bass);
    return content;
}

Summary apply (AppState& state, const analysis::ScoreImport& score, const ApplyOptions& options)
{
    Summary summary;
    if (score.chords.empty() || score.divisions != state.getDivisions())
        return summary;

    if (options.applyKey)
        state.setKey (score.keyTonic, score.keyMode == theory::Mode::Major ? theory::scales::major : theory::scales::naturalMinor);
    if (options.replace)
        state.clearProgression();

    const auto& tuning = state.getTuning();
    const auto mode = modeOf (state.getKey());
    const bool flats = theory::Key { state.getKey().tonic().convertedTo (theory::kDefaultDivisions), mode.value_or (theory::Mode::Major) }.prefersFlats();
    const int first = static_cast<int> (state.getProgression().size());

    std::vector<ProgressionChord> chords;
    std::vector<int> previous;
    for (const auto& c : score.chords)
    {
        auto notes = c.notes.empty() ? voicingFor (c, tuning, previous) : c.notes;
        previous = notes;
        auto symbol = c.chord.symbol (flats);
        if (c.bass && *c.bass != c.chord.root())
            symbol += "/" + c.bass->name (flats);
        const auto degree = mode ? analysis::romanNumeral (c.chord, c.bass, state.getKey().tonic(), *mode) : std::string();
        chords.push_back ({ c.chord, std::move (notes), degree, symbol,
                            juce::jlimit (ProgressionChord::kMinTicks, ProgressionChord::kMaxTicks, c.beats * ProgressionChord::kTicksPerQuarter) });
    }
    state.appendChords (std::move (chords));
    summary.chords = static_cast<int> (score.chords.size());
    summary.bars = score.totalBeats / juce::jmax (1, score.beatsPerBar);

    if (options.lines)
    {
        // Chord boundaries in ticks from the origin.
        std::vector<int> chordStart;
        for (const auto& c : score.chords)
            chordStart.push_back (c.startBeat * WrittenNote::kTicksPerBeat);
        const int endTick = score.totalBeats * WrittenNote::kTicksPerBeat;

        auto toWritten = [&] (const std::vector<analysis::ImportedLineNote>& line)
        {
            // Quantised to eighth notes, monophonic, split where the chords change.
            std::vector<std::pair<int, int>> spans; // start, end ticks
            std::vector<int> pitches;
            for (const auto& n : line)
            {
                constexpr int eighth = WrittenNote::kTicksPerBeat / 2;
                int s = juce::roundToInt (n.start * 2.0) * eighth;
                int e = juce::jmax (s + eighth, juce::roundToInt (n.end * 2.0) * eighth);
                e = juce::jmin (e, endTick);
                if (s >= e)
                    continue;
                if (! spans.empty() && spans.back().first == s)
                {
                    spans.back().second = e; // two notes on one eighth: the later one wins
                    pitches.back() = n.note;
                    continue;
                }
                if (! spans.empty())
                    spans.back().second = juce::jmin (spans.back().second, s);
                spans.emplace_back (s, e);
                pitches.push_back (n.note);
            }

            std::vector<WrittenNote> written;
            for (std::size_t i = 0; i < spans.size(); ++i)
            {
                auto [s, e] = spans[i];
                while (s < e)
                {
                    const auto it = std::upper_bound (chordStart.begin(), chordStart.end(), s);
                    const auto c = static_cast<std::size_t> (std::max<std::ptrdiff_t> (0, it - chordStart.begin() - 1));
                    const int chordEnd = c + 1 < chordStart.size() ? chordStart[c + 1] : endTick;
                    const int piece = juce::jmin (e, chordEnd) - s;
                    if (piece <= 0)
                        break;
                    written.push_back ({ pitches[i], first + static_cast<int> (c), s - chordStart[c], piece });
                    s += piece;
                }
            }
            return written;
        };

        auto writeLine = [&] (WrittenVoice voice, const std::vector<analysis::ImportedLineNote>& line, int& count)
        {
            auto notes = toWritten (line);
            count = static_cast<int> (notes.size());
            if (notes.empty())
                return;
            auto all = options.replace ? std::vector<WrittenNote>() : state.getWrittenLine (voice);
            all.insert (all.end(), notes.begin(), notes.end());
            state.setWrittenLine (voice, std::move (all));
            auto settings = voice == WrittenVoice::bass ? state.getBassLine() : state.getCounterLine();
            settings.enabled = settings.written = true;
            voice == WrittenVoice::bass ? state.setBassLine (settings) : state.setCounterLine (settings);
        };
        writeLine (WrittenVoice::melody, score.melody, summary.melodyNotes);
        writeLine (WrittenVoice::bass, score.bass, summary.bassNotes);
    }

    state.setSelectedChordIndex (first);
    return summary;
}

} // namespace mbox::midiimport
