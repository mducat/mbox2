#pragma once

#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Time grid of the composition: durations are counted in ticks, 12 per
    quarter note, so that every usual value is a whole number of ticks:

        breve 96, whole 48, half 24, quarter 12, eighth 6, sixteenth 3,
        and the triplets: half 16, quarter 8, eighth 4, sixteenth 2.
*/
inline constexpr int kTicksPerQuarter = 12;

/**
    A time signature: `numerator` units of a 1/`denominator` note per bar
    (denominator 2, 4, 8 or 16).

    Simple meters count the unit (3/4: three quarter-note beats). Compound
    meters (6/8, 9/8, 12/8, 6/4...) group the units by three: the beat is the
    dotted unit (6/8: two dotted-quarter beats).
*/
struct TimeSignature
{
    int numerator = 4;
    int denominator = 4;

    /** 6/8, 9/8, 12/8, 6/4, 6/16...: a numerator multiple of 3 above 3, the beat is a dotted unit. */
    bool isCompound() const noexcept { return numerator > 3 && numerator % 3 == 0 && denominator >= 4; }

    /** Ticks of the unit (the 1/denominator note): 12 for a quarter. */
    int unitTicks() const noexcept;

    /** Ticks of a whole bar. */
    int barTicks() const noexcept { return numerator * unitTicks(); }

    /** Ticks of a beat: the unit, or the dotted unit in a compound meter. */
    int beatTicks() const noexcept { return isCompound() ? 3 * unitTicks() : unitTicks(); }

    int beatsPerBar() const noexcept { return barTicks() / beatTicks(); }

    /** 1..32 over 2, 4, 8 or 16. */
    bool isValid() const noexcept;

    /** "6/8". */
    std::string text() const;

    /** Parses "6/8" (spaces allowed); 4/4 if it does not read as a valid signature. */
    static TimeSignature fromText (const std::string& text);

    friend bool operator== (const TimeSignature&, const TimeSignature&) = default;
};

/** The signatures offered by the editor: 2/4, 3/4, 4/4, 5/4, 2/2, 3/8, 6/8, 9/8, 12/8, 5/8, 7/8. */
const std::vector<TimeSignature>& commonTimeSignatures();

/** A value that can be written with one note (or rest) symbol. */
struct NoteValue
{
    int ticks = kTicksPerQuarter; // total duration
    int base = kTicksPerQuarter;  // undotted value it is drawn with: 96, 48, 24, 12, 6 or 3
    int dots = 0;                 // 0 or 1
    bool triplet = false;         // 2/3 of `base` (written under a "3")

    friend bool operator== (const NoteValue&, const NoteValue&) = default;
};

/**
    The single symbol for a duration in ticks: plain (96, 48, 24, 12, 6, 3),
    dotted (72, 36, 18, 9) or triplet (32, 16, 8, 4, 2). Plain is preferred,
    then dotted. Returns a value with ticks 0 when there is none.
*/
NoteValue noteValueOf (int ticks) noexcept;

/** French name of a written value: "noire", "croche pointée", "croche de triolet"; empty if none. UTF-8. */
std::string noteValueName (int ticks);

/**
    Splits a sound (or a silence) lasting `length` ticks from `start` (ticks
    from the start of the first bar) into values that can each be written with
    one symbol, the way it is engraved: cut at every bar line, then into as few
    symbols as possible, each starting on the grid of its own value (or of the
    beat) when it can. The pieces are tied (rests are simply written in a row).
    Returns the lengths of the pieces, in order; their sum is `length`.
*/
std::vector<NoteValue> splitDuration (int start, int length, const TimeSignature& meter);

} // namespace mbox::theory
