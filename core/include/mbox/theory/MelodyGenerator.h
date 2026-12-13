#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Meter.h"
#include "mbox/theory/Scale.h"
#include "mbox/theory/Tension.h"

#include <utility>
#include <vector>

/**
    Melody generator: writes a singable melody over the chords of the
    composition, with a chosen contour (arc, rise, fall...), rhythmic density
    and amount of leaps, and optionally following the tension curve (the
    melody climbs, gets denser and more dissonant where the curve is high,
    and calms down where it releases).

    Unlike the counter-melody of LineWriter (one note per chord or a regular
    beat), the melody has a real rhythm: rhythmic cells chosen bar by bar
    from the density, a motif repeated in the phrase (bars 1-2-1'-cadence),
    a long note at every phrase end (a breath after it) and a final tonic.
    Pitches are the cheapest path through the notes of the key and the chord
    tones (dynamic programming over note pairs, so the three-note rules are
    exact): above the voicings of the chords, no parallel fifths or octaves
    with their voices at the chord changes, chord tones on strong beats, passing and neighbour notes on weak
    ones, appoggiaturas when the tension is high, steps preferred, leaps
    recovered by a step back, no augmented or seventh leaps, the leading tone
    rising, the register following the contour. A second pass rewards the
    repeated bars for echoing the intervals of their model (tonal sequences).

    Everything counts in steps of `key.divisions()`, so it works in any N-TET.
    No JUCE dependency.
*/
namespace mbox::theory
{

/** Overall shape of the melody, from its start to its end. */
enum class MelodyContour
{
    arc,      // rises to a climax at 2/3, comes down to the end
    rising,   // keeps rising
    falling,  // starts high, comes down
    valley,   // dips in the middle, rises again
    waves,    // one arc per phrase
    free      // stays around the middle of the range
};

const char* melodyContourName (MelodyContour contour) noexcept; // "Arc", "Montée"... (French)

inline constexpr MelodyContour kMelodyContours[] = { MelodyContour::arc, MelodyContour::rising, MelodyContour::falling,
                                                     MelodyContour::valley, MelodyContour::waves, MelodyContour::free };

/** One chord of the grid, as the generator sees it. */
struct MelodyChord
{
    Chord chord;
    int ticks = 4 * kTicksPerQuarter; // duration
    std::vector<int> notes;           // voicing, note numbers of the tuning (may be empty): the melody stays above it,
                                      // without parallel fifths / octaves with its voices at the chord changes
};

/** One generated note. */
struct GeneratedMelodyNote
{
    int note = 0;          // note number of the tuning (octave * N + step; MIDI in 12-TET)
    int chordIndex = 0;    // into the chords given
    int start = 0;         // ticks from the start of that chord
    int length = kTicksPerQuarter;
    bool chordTone = true; // false: passing / neighbour note, appoggiatura

    int end() const noexcept { return start + length; }
    friend bool operator== (const GeneratedMelodyNote&, const GeneratedMelodyNote&) = default;
};

struct MelodySettings
{
    MelodyContour contour = MelodyContour::arc;

    /** 0 = long notes (half notes, whole notes), 1 = running eighths and sixteenths. */
    double density = 0.5;

    /** 0 = stepwise (conjunct), 1 = many leaps (arpeggios, sixths, octaves). */
    double leaps = 0.3;

    /** Range as note numbers (inclusive); both 0 = defaultMelodyRange(). */
    int low = 0, high = 0;

    /** Repeat the rhythm (and the shape) of the first bars in each phrase. */
    bool repeatMotif = true;

    /** Bars per phrase (cadence and breath at the end of each). */
    int phraseBars = 4;

    /**
        Target tension, one value per quarter beat from the start of the
        composition (TensionCurve). Not empty: the register follows it (blended
        with the contour), and the density and the dissonance rise with it.
    */
    TensionCurve tension;

    /** Where the first chord starts in the composition (ticks): bar lines and the tension curve count from 0. */
    int startTick = 0;

    /** End on the tonic (else on a tone of the last chord). */
    bool endOnTonic = true;

    /** 0 = the best melody; another value gives another good melody (same value, same melody). */
    int variant = 0;
};

/** Default range for N divisions: C4-A5 (a soprano / a singer, above the chords). */
std::pair<int, int> defaultMelodyRange (int divisions);

/**
    Writes a melody over `chords` in `key` (and its N-TET), cut into bars by
    `meter`. Notes never cross a chord change (a chord change starts a note),
    are sorted, and do not overlap; silences (breaths) are gaps.
*/
std::vector<GeneratedMelodyNote> generateMelody (const std::vector<MelodyChord>& chords, const Scale& key,
                                                 const TimeSignature& meter, const MelodySettings& settings);

/** A few numbers to describe a melody. */
struct MelodyStats
{
    int notes = 0;
    int ambitusSteps = 0;      // highest - lowest, in steps
    double chordToneShare = 0; // 0..1
    double stepShare = 0;      // share of intervals of at most a whole tone
    int climax = -1;           // index of the (first) highest note
};

MelodyStats melodyStats (const std::vector<GeneratedMelodyNote>& melody, int divisions);

} // namespace mbox::theory
