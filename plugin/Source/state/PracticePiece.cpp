#include "PracticePiece.h"

#include <algorithm>
#include <cmath>

namespace mbox
{

int PracticePiece::barAt (double seconds) const noexcept
{
    const auto next = std::upper_bound (bars.begin(), bars.end(), seconds + theory::practice::kTogether);
    return std::clamp (static_cast<int> (next - bars.begin()) - 1, 0, std::max (0, numBars() - 1));
}

PracticePiece practicePieceOf (const AppState& state)
{
    namespace practice = theory::practice;
    PracticePiece piece;
    const auto performance = performComposition (state);
    if (performance.steps.empty())
        return piece;

    const theory::Tuning keyboard; // 12-TET
    std::vector<practice::Note> notes;
    for (const auto& e : performance.events)
    {
        const double start = performance.secondsAt (e.start), end = performance.secondsAt (e.start + e.length);
        // The piano of the "Rythmes" tab plays the chords; its drums and its guitar are not for the pianist.
        if (e.drum || (e.instrument && *e.instrument != sound::Instrument::piano))
        {
            piece.backing.push_back ({ start, end - start, e.notes, e.cents, e.velocity, e.strumUp, e.instrument, e.drum });
            continue;
        }
        const auto struck = inStrikingOrder (e.notes, e.cents, false);
        const double roll = rollSecondsBetween (e.rollCount, end - start);
        for (std::size_t i = 0; i < struck.notes.size(); ++i)
        {
            practice::Note n;
            n.pitch = struck.notes[i];
            n.key = keyboard.convertNote (n.pitch, state.getTuning());
            n.start = start;
            n.end = end;
            n.part = e.part == PerformedEvent::Part::melody ? practice::Part::melody
                   : e.part == PerformedEvent::Part::bass   ? practice::Part::bass
                                                            : practice::Part::chords;
            n.rollDelay = roll * (e.rollFrom + static_cast<double> (i));
            n.velocity = e.velocity;
            n.cents = struck.cents[i];
            notes.push_back (n);
        }
    }
    piece.notes = practice::prepare (std::move (notes));
    std::stable_sort (piece.backing.begin(), piece.backing.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });

    const auto& meter = state.getTimeSignature();
    const double quarters = performance.quarters();
    const auto grid = [&] (int ticks)
    {
        std::vector<double> times;
        for (int i = 0; i * ticks < quarters * theory::kTicksPerQuarter - 0.5; ++i)
            times.push_back (performance.secondsAt (static_cast<double> (i) * ticks / theory::kTicksPerQuarter));
        return times;
    };
    piece.bars = grid (meter.barTicks());
    piece.bars.push_back (performance.secondsAt (quarters));
    piece.beats = grid (meter.beatTicks());
    return piece;
}

} // namespace mbox
