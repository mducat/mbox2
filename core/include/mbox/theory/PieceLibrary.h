#pragma once

#include "mbox/theory/Accompaniment.h"
#include "mbox/theory/ChordSymbol.h"
#include "mbox/theory/Harmony.h"
#include "mbox/theory/Meter.h"
#include "mbox/theory/Spelling.h"

#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    A library of short pieces to hear, study and rework: the themes of
    well-known works, each with its melody, chords, bass and tempo, and small
    original pieces showing the habits of a style.

    Rights: the app is public, so a work belongs here only when it is in the
    public domain (every author dead for more than 70 years, or a traditional
    tune without a known author), written out here rather than copied from
    a modern edition. A genre whose famous pieces are still protected (bossa
    nova, funk, pop...) is covered by original pieces, PieceGenre::Style, which
    are not presented as known works.
*/

enum class PieceGenre
{
    Baroque,
    Classical,
    Romantic,    // and the turn of the 20th century
    Ragtime,
    Traditional, // folk songs, dances and hymns
    Style        // original pieces "in the style of"
};

inline constexpr PieceGenre kPieceGenres[] { PieceGenre::Baroque, PieceGenre::Classical, PieceGenre::Romantic,
                                             PieceGenre::Ragtime, PieceGenre::Traditional, PieceGenre::Style };

/** In the current language: "Baroque", "Chants et traditions"... */
const char* genreName (PieceGenre genre) noexcept;

struct LibraryPiece
{
    std::string id;          // "bach-prelude-c": stable, for tests
    std::string title;       // French, translated when shown
    std::string author;      // "Johann Sebastian Bach (1685–1750)"; French when it is not a name
    PieceGenre genre = PieceGenre::Baroque;
    std::string tonic;       // English name, "Bb"
    Mode mode = Mode::Major;
    TimeSignature meter;
    int tempo = 100;         // beats of the time signature per minute (dotted quarters in 6/8, dotted halves in 6/4)
    AccompanimentStyle accompaniment = AccompanimentStyle::block;
    std::string groove;      // name of a rhythm::Groove played along, empty for none
    std::string description; // French: what there is to hear in it

    std::string chords;      // with bar lines, English names (see parseChordProgression)
    std::string melody;      // see parseLibraryLine; as long as the chords
    std::string bass;

    /**
        The other notes, as the composer placed them: chords "[B3 D4 F#4]h" and
        inner voices, in lines played together and separated by ";" (see
        parseLibraryLine). "-" when the melody and the bass are the whole piece.
        Empty when there is no original to follow: the chords are then voiced by
        the app and played in the `accompaniment` style.
    */
    std::string texture {};
};

/** The whole library, by genre. */
const std::vector<LibraryPiece>& pieceLibrary();

/** nullptr if there is none. */
const LibraryPiece* findLibraryPiece (std::string_view id);

/** A note of a line, in ticks from the start of the piece. */
struct LibraryNote
{
    int note = 60; // MIDI, 12-TET
    int start = 0;
    int length = kTicksPerQuarter;
    ChordGesture gesture = ChordGesture::together; // the same for the notes struck together
    SpelledNote written {};                        // `note` as the text spells it: C# and Db differ in 31-TET (see libraryNoteIn)

    int end() const noexcept { return start + length; }

    /** The same sound in 12-TET, whatever the spelling. */
    friend bool operator== (const LibraryNote& a, const LibraryNote& b)
    {
        return a.note == b.note && a.start == b.start && a.length == b.length && a.gesture == b.gesture;
    }
};

/** The original voicing of a chord, and when its notes are struck. */
struct LibraryVoicing
{
    std::vector<int> notes; // MIDI, 12-TET, ascending: every note of the texture heard during the chord
    std::vector<SpelledNote> written; // the same notes, spelled
    std::vector<ChordStroke> strokes;
};

/**
    A written note of a piece as a note number of an N-TET: MIDI in 12. Spelled
    notes (C# and Db) are told apart where the tuning's chain of fifths has the
    natural notes on their closest steps (19, 31...); elsewhere, the closest step.
*/
int libraryNoteIn (const SpelledNote& note, int divisions) noexcept;

/** A line read from text; `errors` is empty when it is well written. */
struct LibraryLine
{
    std::vector<LibraryNote> notes;
    int ticks = 0; // rests included
    std::vector<std::string> errors;
};

/**
    Reads a line written in short: "rq. A4e | C5q D5e E5e. F5s E5e".

    A note is its name and octave (C4 = 60), a rest is "r", and "-" goes on with
    the note before it (a tie). Then the value, kept until the next one written:
    w h q e s (whole to sixteenth), with "." (dotted) or "t" (triplet), or a
    number of ticks for what these don't write, ornaments above all: "C5:1".
    Notes struck together are in brackets: "[E4 G4 C5]q"; "~" after the value
    rolls them (the wavy line of a score) and "%" plays them in a tremolo:
    "[E4 G4 C5]q~". Bar lines are checked against `meter`.
*/
LibraryLine parseLibraryLine (std::string_view text, const TimeSignature& meter);

/** The chords of a piece, each with its duration (never 0), in the current note naming. */
ParsedProgression libraryChords (const LibraryPiece& piece);

/** The lines of the texture put together, in the order they are struck. */
LibraryLine libraryTexture (const LibraryPiece& piece);

/** The texture cut chord by chord, one entry for each of libraryChords; empty when the piece has no texture. */
std::vector<LibraryVoicing> libraryVoicings (const LibraryPiece& piece);

} // namespace mbox::theory
