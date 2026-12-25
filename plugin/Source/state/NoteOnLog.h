#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace mbox
{

/**
    The last keys struck on the MIDI input, with the time of each one.

    The held notes (MusicBox2Processor::getHeldNotes) only say what is down when
    the UI looks; this log keeps every key, however short, and when it was
    struck. The audio thread writes, any number of readers each follow it with
    their own cursor: nobody consumes the notes of the others.
*/
class NoteOnLog
{
public:
    struct NoteOn
    {
        int note = 0;
        double timeMs = 0.0; // clock of juce::Time::getMillisecondCounterHiRes
    };

    /** Audio thread. */
    void push (int note, double timeMs) noexcept
    {
        const auto n = count.load (std::memory_order_relaxed);
        // Hundredths of a millisecond above the 7 bits of the note.
        const auto time = static_cast<std::uint64_t> (timeMs > 0.0 ? timeMs * 100.0 : 0.0);
        slots[n % kSize].store ((time << 7) | static_cast<std::uint64_t> (note & 127), std::memory_order_relaxed);
        count.store (n + 1, std::memory_order_release);
    }

    /** Position of the next key: a cursor that starts from now. */
    std::uint32_t end() const noexcept { return count.load (std::memory_order_acquire); }

    /** Keys struck since `cursor`, which moves to the end. Only the last kSize / 2 ones after a long pause. */
    std::vector<NoteOn> readFrom (std::uint32_t& cursor) const
    {
        const auto last = end();
        if (last - cursor > kSize / 2)
            cursor = last - kSize / 2;
        std::vector<NoteOn> out;
        for (; cursor != last; ++cursor)
        {
            const auto packed = slots[cursor % kSize].load (std::memory_order_relaxed);
            out.push_back ({ static_cast<int> (packed & 127), static_cast<double> (packed >> 7) / 100.0 });
        }
        return out;
    }

private:
    static constexpr std::uint32_t kSize = 256; // power of two: the index may wrap around
    std::array<std::atomic<std::uint64_t>, kSize> slots {};
    std::atomic<std::uint32_t> count { 0 };
};

} // namespace mbox
