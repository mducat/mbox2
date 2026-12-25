#include "StateFormat.h"

#include <mbox/theory/Meter.h>

#include <array>

namespace mbox::stateformat
{

namespace
{
    const juce::Identifier kFormat { "format" };

    /** 0 -> 1: before the time signatures, the length of a chord was a number of quarter notes. */
    void chordLengthsInTicks (juce::ValueTree& state)
    {
        for (auto chord : state.getChildWithName ("AppState").getChildWithName ("Progression"))
        {
            if (! chord.hasProperty ("ticks"))
                chord.setProperty ("ticks", static_cast<int> (chord.getProperty ("beats", 4)) * theory::kTicksPerQuarter, nullptr);
            chord.removeProperty ("beats", nullptr);
        }
    }

    using Step = void (*) (juce::ValueTree&);

    // steps[n] turns the format n into the format n + 1.
    constexpr std::array<Step, kCurrent> steps { chordLengthsInTicks };
} // namespace

void stamp (juce::ValueTree& state) { state.setProperty (kFormat, kCurrent, nullptr); }

int formatOf (const juce::ValueTree& state) { return juce::jmax (0, static_cast<int> (state.getProperty (kFormat, 0))); }

bool isTooRecent (const juce::ValueTree& state) { return formatOf (state) > kCurrent; }

juce::ValueTree upgraded (const juce::ValueTree& state)
{
    auto result = state.createCopy();
    for (int format = formatOf (state); format < kCurrent; ++format)
        steps[static_cast<std::size_t> (format)] (result);
    if (! isTooRecent (result))
        stamp (result);
    return result;
}

} // namespace mbox::stateformat
