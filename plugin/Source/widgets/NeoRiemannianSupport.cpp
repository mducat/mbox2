#include "NeoRiemannianSupport.h"

#include <algorithm>

namespace mbox::plr
{

namespace neo = theory::neo;

juce::Colour colourOf (neo::Op op)
{
    switch (op)
    {
        case neo::Op::P: return juce::Colour (0xfff06292); // pink
        case neo::Op::L: return juce::Colour (0xff26c6da); // cyan
        case neo::Op::R: return juce::Colour (0xffd4e157); // lime
    }
    return colours::text;
}

std::optional<CurrentTriad> currentTriad (const AppState& state)
{
    if (const auto t = neo::triadOf (state.getActivePitchClasses()))
        return CurrentTriad { *t, state.getActiveNotes(), false };

    if (const auto* selected = state.getSelectedChord())
        if (const auto t = neo::triadOf (selected->chord.pitchClasses()))
            return CurrentTriad { *t, selected->notes, true };

    return std::nullopt;
}

std::vector<int> transformedNotes (const std::vector<int>& notes, const neo::Triad& triad, neo::Op op)
{
    const int n = triad.divisions();
    const auto move = neo::motion (op, triad);
    auto out = notes;
    for (auto& note : out)
        if (theory::modN (note, n) == move.from.value())
            note += move.steps;
    std::sort (out.begin(), out.end());
    out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}

std::vector<int> closeVoicing (const AppState& state, const neo::Triad& triad)
{
    const auto& tuning = state.getTuning();
    const int n = triad.divisions();
    std::vector<int> out;
    for (const auto pc : triad.notes())
    {
        int note = tuning.noteOf (pc, 4);
        while (! out.empty() && note <= out.back())
            note += n;
        out.push_back (note);
    }
    return out;
}

juce::String symbolOf (const neo::Triad& triad)
{
    return juce::String::fromUTF8 (triad.symbol().c_str());
}

juce::String describeMove (neo::Op op, const neo::Triad& from)
{
    const auto to = neo::apply (op, from);
    const auto m = neo::motion (op, from);
    juce::String s;
    s << juce::String::charToString (static_cast<juce::juce_wchar> (neo::letter (op))) << loc (" : ") << symbolOf (to)
      << "  (" << juce::String::fromUTF8 (m.from.name().c_str()) << juce::String::fromUTF8 (" \xe2\x86\x92 ")
      << juce::String::fromUTF8 (m.to.name().c_str()) << ", " << (m.steps > 0 ? "+" : "") << m.steps << ")";
    return s;
}

} // namespace mbox::plr
