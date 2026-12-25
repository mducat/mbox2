#pragma once

#include "mbox/instrument/GuitarVoicing.h"
#include "mbox/theory/Chord.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace mbox::instrument
{

/**
    A chord to play on a fretted instrument. Pitch classes are steps of the
    board's temperament.
*/
struct FrettingRequest
{
    std::vector<int> classes;
    std::optional<int> bass;    // class of the lowest note
    std::vector<int> droppable; // classes that can be left out when the hand cannot reach them all, the first ones first
    std::vector<int> chosen;    // shape picked by the user (a fret per string), empty = automatic
    std::vector<int> written;   // notes on the staff (pitches of the board): the automatic shape plays them, or the closest ones it can; empty = the easiest shapes
    std::vector<std::pair<int, std::string>> degrees; // name of each class in the chord: "1", "b3", "5", "b7", "9"...

    /** "b3" for a class of the chord, empty for another one. */
    std::string degreeOf (int pitchClass, int stepsPerOctave) const;
};

/**
    The request for a chord as voiced by `notes` (note numbers of the chord's
    tuning): its tones and the ones the voicing adds, without the tones the
    user left out (`omitted`, steps above the root), over the voicing's bass.
    The perfect fifth can be dropped first, then the 11th, the 9th and the
    root, when theory::chordTones says the chord is still heard without them.
*/
FrettingRequest frettingRequest (const theory::Chord& chord, const std::vector<int>& notes,
                                 const std::vector<int>& omitted = {}, std::vector<int> chosen = {});

/** A playable shape for a request. */
struct FrettedChord
{
    GuitarVoicing voicing;
    std::vector<int> dropped; // classes left out
    bool bassKept = true;     // false: the asked bass is not the lowest note
    bool chosen = false;      // picked by the user
    int distance = 0;         // from the written notes of the request (writtenDistance), 0 without any

    friend bool operator== (const FrettedChord&, const FrettedChord&) = default;
};

/**
    How far played pitches are from the written ones: 0 = the same notes. Notes
    left out, added or moved to another octave count, the outer voices more
    than the inner ones. The whole chord played an octave away (a ukulele under
    a piano part) counts less than its notes scattered over other octaves.
*/
int writtenDistance (std::vector<int> played, std::vector<int> written, int stepsPerOctave);

/**
    The shapes that play a request, best first. Every tone and the asked bass
    when a hand can do it; else, in this order, shapes with a muted string in
    the middle, without the droppable tones, and over another bass. A shape
    that only mutes strings of a better one is left out. On a re-entrant
    instrument (the ukulele) any chord tone can be the lowest note.

    With `request.written`, the closest shapes to these notes come first,
    whatever their position, muted strings and droppable tones; the asked bass
    is still kept when it can be.
*/
std::vector<FrettedChord> frettedShapes (const Fretboard& board, const FrettingRequest& request, std::size_t maxShapes = 24);

/** Whether the shape picked by the user still plays the chord (its notes, its tuning or its instrument may have changed). Its fingers are not checked: a tablature may use the thumb, or let an arpeggio ring. */
bool chosenShapeFits (const Fretboard& board, const FrettingRequest& request);

/**
    A shape for every chord of a progression: the one picked by the user when
    it still fits, else one of the best ones close to the previous position of
    the hand (with `written` notes: among the closest
    shapes to them only, the easiest path of the hand over the progression). Empty for a chord nobody can play on this instrument.
*/
std::vector<std::optional<FrettedChord>> fretProgression (const Fretboard& board, const std::vector<FrettingRequest>& requests);

} // namespace mbox::instrument
