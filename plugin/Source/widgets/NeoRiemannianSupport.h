#pragma once

#include "Widget.h"

#include <mbox/theory/NeoRiemannian.h>

#include <array>
#include <optional>
#include <vector>

namespace mbox
{

/**
    Shared by the Tonnetz and the 3D chord space: colours of P, L, R and the
    "current" triad the transformations start from.
*/
namespace plr
{
    inline constexpr std::array<theory::neo::Op, 3> kOps { theory::neo::Op::P, theory::neo::Op::L, theory::neo::Op::R };

    juce::Colour colourOf (theory::neo::Op);

    /** The triad P, L and R apply to, with the notes it is voiced on. */
    struct CurrentTriad
    {
        theory::neo::Triad triad;
        std::vector<int> notes;       // note numbers of the current tuning
        bool fromProgression = false; // the selected progression chord (nothing is sounding)
    };

    /** The sounding notes when they form a major/minor triad, else the selected progression chord if it is one. */
    std::optional<CurrentTriad> currentTriad (const AppState&);

    /** `notes` with the one voice moved by `op` (every octave of that pitch class), so the voicing stays put. */
    std::vector<int> transformedNotes (const std::vector<int>& notes, const theory::neo::Triad&, theory::neo::Op);

    /** Root-position voicing of a triad around the middle of the keyboard. */
    std::vector<int> closeVoicing (const AppState&, const theory::neo::Triad&);

    /** Chord symbol in the current note naming. */
    juce::String symbolOf (const theory::neo::Triad&);

    /** "P : Cm (mi -> mib)" style description of a move, for the UI. */
    juce::String describeMove (theory::neo::Op, const theory::neo::Triad& from);
} // namespace plr

} // namespace mbox
