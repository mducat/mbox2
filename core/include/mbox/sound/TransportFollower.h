#pragma once

#include <mbox/sound/Instruments.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

/**
    Plays a list of notes locked to an external transport (the DAW): its
    tempo, its position, its loops and jumps. No JUCE dependency; nothing
    allocates while following, so it can run on the audio thread.
*/
namespace mbox::sound
{

/** One note of a Sequence, placed in quarter notes: its time in samples depends on the transport's tempo. */
struct SequenceEvent
{
    double start = 0.0;         // quarter notes from the start of the sequence
    double length = 0.0;        // quarter notes; <= 0 = let it ring out
    double delaySeconds = 0.0;  // added to the start whatever the tempo (strum between two strings)
    NoteEvent note;             // startSample and lengthSamples are filled in by the follower
};

struct Sequence
{
    std::vector<SequenceEvent> events; // sorted by start (see sort())
    double length = 0.0;               // quarter notes
    double origin = 0.0;               // position of the transport where the sequence starts, quarter notes
    bool loop = false;                 // repeated for ever from `origin`, otherwise played once

    void sort()
    {
        std::stable_sort (events.begin(), events.end(), [] (const SequenceEvent& a, const SequenceEvent& b) { return a.start < b.start; });
    }

    /** Position in the sequence of a position of the transport, or -1 outside of it. */
    double localPosition (double transportQuarter) const noexcept
    {
        const double p = transportQuarter - origin;
        if (p < 0.0 || ! (length > 0.0) || (p >= length && ! loop))
            return -1.0;
        return loop ? std::fmod (p, length) : p;
    }
};

/** What the host says about one audio block. */
struct TransportBlock
{
    bool playing = false;
    double position = 0.0; // quarter notes, at the first sample of the block
    double bpm = 120.0;    // quarter notes per minute
    bool looping = false;  // loopStart / loopEnd are valid
    double loopStart = 0.0, loopEnd = 0.0; // quarter notes
};

/**
    Turns the blocks of a transport into notes. Successive blocks are followed
    without gap or overlap even when the host rounds its position; a larger
    difference is a jump (the user moved the cursor, the song looped).
*/
class TransportFollower
{
public:
    /** Largest rounding error of the host's position; beyond, it is a jump. */
    static constexpr double kToleranceSeconds = 0.010;

    /** Forgets the transport: the next playing block is a start. */
    void reset() noexcept { running = false; }

    bool isRunning() const noexcept { return running; }

    /**
        Follows one block. `cut()` is called, before any note, when what
        sounds must be silenced: the transport starts, stops or jumps.
        `emit (NoteEvent)` receives each note starting in the block, with
        startSample counted from the start of the block.

        `sequence` may be nullptr for a block (being replaced by another
        thread): its notes come with the next block.
    */
    template <typename Cut, typename Emit>
    void process (const TransportBlock& block, const Sequence* sequence, double sampleRate, int numSamples, Cut&& cut, Emit&& emit)
    {
        if (! block.playing || ! (block.bpm > 0.0) || ! (sampleRate > 0.0))
        {
            if (running)
                cut();
            running = false;
            return;
        }
        if (numSamples <= 0)
            return;

        const double perSample = block.bpm / (60.0 * sampleRate);
        // Windows of notes are cut half a sample early: a note belongs to the block its nearest sample is in,
        // so rounding errors never play the note at the end of a block (or of a loop) one block early.
        const double half = 0.5 * perSample;
        const double tolerance = kToleranceSeconds * block.bpm / 60.0;
        if (! running || std::abs (block.position - expected) > tolerance)
        {
            cut();
            running = true;
            done = block.position - half;
        }

        const double end = block.position + perSample * numSamples;
        // A loop ending inside the block: play up to its end, then from its start.
        const double loopLength = block.loopEnd - block.loopStart;
        const bool wraps = block.looping && loopLength > perSample * numSamples
                        && block.position < block.loopEnd && end > block.loopEnd + 1.0e-9;
        expected = wraps ? end - loopLength : end;

        if (sequence == nullptr)
        {
            if (wraps)
                done = block.loopStart - half; // the end of the loop is lost, not played late over its start
            return;
        }

        const double cutAt = block.looping && block.position < block.loopEnd ? block.loopEnd : 0.0;
        if (wraps)
        {
            window (*sequence, done, block.loopEnd - half, block.position, perSample, sampleRate, cutAt, emit);
            window (*sequence, block.loopStart - half, expected - half, block.position - loopLength, perSample, sampleRate, cutAt, emit);
            done = expected - half;
        }
        else if (end - half > done)
        {
            window (*sequence, done, end - half, block.position, perSample, sampleRate, cutAt, emit);
            done = end - half;
        }
    }

private:
    /** Emits the notes starting in [from, to) of the transport; `blockStart` is the position of sample 0. */
    template <typename Emit>
    static void window (const Sequence& s, double from, double to, double blockStart, double perSample, double sampleRate,
                        double cutAt, Emit& emit)
    {
        if (s.events.empty() || ! (s.length > 0.0))
            return;

        const auto first = std::max<std::int64_t> (0, static_cast<std::int64_t> (std::floor ((from - s.origin) / s.length)));
        for (auto turn = first; turn == 0 || s.loop; ++turn)
        {
            const double base = s.origin + static_cast<double> (turn) * s.length;
            if (base >= to)
                break;
            auto it = std::lower_bound (s.events.begin(), s.events.end(), from,
                                        [base] (const SequenceEvent& e, double t) { return base + e.start < t; });
            for (; it != s.events.end() && it->start < s.length && base + it->start < to; ++it)
            {
                const double at = base + it->start;
                auto note = it->note;
                const auto delay = static_cast<std::int64_t> (std::llround (it->delaySeconds * sampleRate));
                note.startSample = std::max<std::int64_t> (0, std::llround ((at - blockStart) / perSample)) + delay;
                note.lengthSamples = 0;
                if (it->length > 0.0)
                {
                    // A note held at the end of the host's loop stops there.
                    const double noteEnd = cutAt > at ? std::min (at + it->length, cutAt) : at + it->length;
                    note.lengthSamples = std::max<std::int64_t> (1, std::llround ((noteEnd - at) / perSample) - delay);
                }
                emit (note);
            }
        }
    }

    bool running = false;
    double expected = 0.0; // position of the next block if nothing happens
    double done = 0.0;     // notes starting before this position have been emitted
};

} // namespace mbox::sound
